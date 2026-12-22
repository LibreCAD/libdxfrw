#line 5863 "tests/dwg_reader_matrix_tests.cpp"
namespace {
void testFileLevelViewportHandlesSection(TestContext& t) {
    constexpr std::size_t generatedViewportCount = 1200u;
    constexpr std::uint32_t firstViewportHandle = 0x1000u;
    constexpr std::uint32_t ownerHandle = DRW_Vport::kDwgControlHandle;

    std::stringbuf streamBuffer(std::ios::out | std::ios::binary);
    std::ofstream output;
    static_cast<std::ostream&>(output).rdbuf(&streamBuffer);
    DRW_Header header;
    header.addInt("$MEASUREMENT", 1, 70);
    ViewportObjectFrameWriter<dwgWriter15> writer(&output, &header);

    bool generated = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects();
    std::vector<std::pair<std::uint32_t, std::uint32_t>> viewportFrames;
    viewportFrames.reserve(generatedViewportCount);
    std::vector<DRW::DwgObjectFrameReceipt> frameReceipts;
    frameReceipts.reserve(generatedViewportCount);

    for (std::size_t index = 0; generated
         && index < generatedViewportCount; ++index) {
        const auto handle = firstViewportHandle
            + static_cast<std::uint32_t>(index);
        generated = writer.encodeViewport(handle, ownerHandle);
        DRW::DwgObjectFrameReceipt receipt;
        const auto& objectMap = writer.objectOffsets();
        generated = generated && writer.getLastDwgObjectFrame(receipt)
            && receipt.valid && receipt.objectHandle == handle
            && receipt.version == DRW::AC1015 && receipt.classNumber == 34u
            && !objectMap.empty() && objectMap.back().first == handle;
        if (generated) {
            frameReceipts.push_back(receipt);
            viewportFrames.push_back(objectMap.back());
        }
    }

    generated = generated && writer.emitDeferredBlockControl();
    std::vector<std::pair<std::uint32_t, std::uint32_t>> expectedMap =
        writer.objectOffsets();
    std::sort(expectedMap.begin(), expectedMap.end());

    generated = generated && writer.finalizeHeaderHandseed()
        && writer.writeDwgHandles()
        && writer.writeSecondHeader() && writer.finalize();
    t.expect(generated,
             "generated AC1015 file envelope finalizes many VIEWPORT frames and HANDLES pages");
    if (!generated)
        return;

    const std::string encoded = streamBuffer.str();
    const std::vector<std::uint8_t> file(encoded.begin(), encoded.end());
    const auto readRawLongAt = [&file](std::size_t offset,
                                       std::uint32_t& value) {
        if (offset > file.size() || file.size() - offset < 4u)
            return false;
        value = static_cast<std::uint32_t>(file[offset])
            | (static_cast<std::uint32_t>(file[offset + 1u]) << 8u)
            | (static_cast<std::uint32_t>(file[offset + 2u]) << 16u)
            | (static_cast<std::uint32_t>(file[offset + 3u]) << 24u);
        return true;
    };

    std::uint32_t sectionCount = 0;
    const bool headerHasSectionCount = file.size() >= 0x19u
        && readRawLongAt(0x15u, sectionCount)
        && sectionCount <= (file.size() - 0x19u) / 9u;
    std::uint32_t handlesOffset = 0;
    std::uint32_t handlesSize = 0;
    bool foundHandlesSection = false;
    for (std::uint32_t index = 0;
         headerHasSectionCount && index < sectionCount; ++index) {
        const std::size_t locator = 0x19u
            + static_cast<std::size_t>(index) * 9u;
        if (file[locator] != 2u)
            continue;
        foundHandlesSection = readRawLongAt(locator + 1u, handlesOffset)
            && readRawLongAt(locator + 5u, handlesSize);
        break;
    }
    const bool handlesSectionBounds = headerHasSectionCount
        && foundHandlesSection && handlesSize >= 4u
        && handlesOffset <= file.size()
        && handlesSize <= file.size() - handlesOffset;
    t.expect(handlesSectionBounds,
             "finalized AC1015 section locator bounds the HANDLES byte range");
    if (!handlesSectionBounds)
        return;

    std::vector<std::pair<std::uint32_t, std::uint32_t>> wireMap;
    std::unordered_set<std::uint32_t> wireHandles;
    std::unordered_set<std::uint32_t> wireOffsets;
    const std::size_t handlesEnd = static_cast<std::size_t>(handlesOffset)
        + handlesSize;
    std::size_t cursor = handlesOffset;
    std::size_t dataPageCount = 0u;
    bool sawTerminator = false;
    bool allPageCrcsValid = true;
    bool allPageEntriesValid = true;
    while (cursor < handlesEnd && !sawTerminator) {
        const std::size_t remaining = handlesEnd - cursor;
        if (remaining < 4u) {
            allPageCrcsValid = false;
            break;
        }

        dwgBuffer pageHeader(
            const_cast<std::uint8_t*>(file.data() + cursor), remaining);
        const std::uint16_t pageSize = pageHeader.getBERawShort16();
        if (!pageHeader.isGood() || pageSize < 2u
            || static_cast<std::size_t>(pageSize) + 2u > remaining) {
            allPageCrcsValid = false;
            break;
        }

        dwgBuffer storedCrcReader(
            const_cast<std::uint8_t*>(file.data() + cursor + pageSize), 2u);
        const std::uint16_t storedCrc = storedCrcReader.getBERawShort16();
        dwgBuffer crcInput(
            const_cast<std::uint8_t*>(file.data() + cursor), pageSize);
        const std::uint16_t computedCrc =
            crcInput.crc8(0xC0C1u, 0, static_cast<std::int32_t>(pageSize));
        allPageCrcsValid = allPageCrcsValid && storedCrcReader.isGood()
            && crcInput.isGood() && storedCrc == computedCrc;

        if (pageSize == 2u) {
            sawTerminator = true;
            cursor += 4u;
            break;
        }

        ++dataPageCount;
        dwgBuffer entries(
            const_cast<std::uint8_t*>(file.data() + cursor), pageSize);
        const std::uint16_t parsedPageSize = entries.getBERawShort16();
        std::uint32_t lastHandle = 0u;
        std::int64_t lastLocation = 0;
        while (entries.isGood() && entries.getPosition() < pageSize) {
            const std::uint64_t before = entries.getPosition();
            const std::uint64_t handleDelta = entries.getUModularChar();
            const std::int64_t locationDelta = entries.getModularChar();
            const bool handleFits = handleDelta != 0u
                && handleDelta <= std::numeric_limits<std::uint32_t>::max()
                && lastHandle <= std::numeric_limits<std::uint32_t>::max()
                    - handleDelta;
            const bool locationFits =
                (locationDelta >= 0
                 && lastLocation <= std::numeric_limits<std::int64_t>::max()
                    - locationDelta)
                || (locationDelta < 0
                    && lastLocation >= std::numeric_limits<std::int64_t>::min()
                        - locationDelta);
            if (!entries.isGood() || entries.getPosition() <= before
                || !handleFits || !locationFits) {
                allPageEntriesValid = false;
                break;
            }

            lastHandle += static_cast<std::uint32_t>(handleDelta);
            lastLocation += locationDelta;
            const bool locationInFile = lastLocation >= 0
                && static_cast<std::uint64_t>(lastLocation) < handlesOffset;
            if (lastHandle == 0u || !locationInFile
                || !wireHandles.insert(lastHandle).second
                || !wireOffsets.insert(static_cast<std::uint32_t>(lastLocation)).second) {
                allPageEntriesValid = false;
                break;
            }
            wireMap.emplace_back(
                lastHandle, static_cast<std::uint32_t>(lastLocation));
        }
        allPageEntriesValid = allPageEntriesValid && entries.isGood()
            && parsedPageSize == pageSize
            && entries.getPosition() == pageSize;
        cursor += static_cast<std::size_t>(pageSize) + 2u;
    }

    t.expect(sawTerminator && cursor == handlesEnd && dataPageCount >= 2u,
             "final HANDLES section terminates exactly after multiple data pages (pages="
                 + std::to_string(dataPageCount) + ", terminator="
                 + std::to_string(sawTerminator) + ", remaining="
                 + std::to_string(handlesEnd - std::min(cursor, handlesEnd))
                 + ")");
    t.expect(allPageCrcsValid,
             "every finalized HANDLES data/terminator page has a valid big-endian CRC");
    t.expect(allPageEntriesValid && !wireMap.empty(),
             "final HANDLES pages decode unique nonzero handles and in-file offsets");

    const bool mapMatchesEmittedFrames = allPageEntriesValid
        && wireMap == expectedMap
        && wireHandles.size() == expectedMap.size()
        && wireOffsets.size() == expectedMap.size();
    t.expect(mapMatchesEmittedFrames,
             "decoded HANDLES pairs exactly match every emitted object-map frame receipt");

    std::unordered_map<std::uint32_t, std::uint32_t> expectedOffsets;
    expectedOffsets.reserve(expectedMap.size());
    bool emittedFrameReceiptsMatch = frameReceipts.size() == generatedViewportCount
        && viewportFrames.size() == generatedViewportCount;
    for (std::size_t index = 0; emittedFrameReceiptsMatch
         && index < frameReceipts.size(); ++index) {
        const DRW::DwgObjectFrameReceipt& receipt = frameReceipts[index];
        const auto& emitted = viewportFrames[index];
        emittedFrameReceiptsMatch = receipt.valid && receipt.generation != 0u
            && receipt.objectHandle == emitted.first
            && emitted.first == firstViewportHandle + index
            && expectedOffsets.emplace(emitted.first, emitted.second).second;
    }
    const bool receiptsCloseToMap = emittedFrameReceiptsMatch
        && std::all_of(viewportFrames.cbegin(), viewportFrames.cend(),
                       [&expectedOffsets](const auto& frame) {
                           const auto found = expectedOffsets.find(frame.first);
                           return found != expectedOffsets.end()
                               && found->second == frame.second;
                       });
    t.expect(receiptsCloseToMap,
             "each generated VIEWPORT receipt maps to its exact pre-finalization frame offset");

    std::vector<std::pair<std::uint32_t, std::uint32_t>> framesByOffset =
        expectedMap;
    std::sort(framesByOffset.begin(), framesByOffset.end(),
              [](const auto& left, const auto& right) {
                  return left.second < right.second;
              });
    bool allFramesBounded = true;
    std::uint32_t priorFrameEnd = 0u;
    std::unordered_map<std::uint32_t,
                       std::pair<std::size_t, std::size_t>> frameSegments;
    frameSegments.reserve(framesByOffset.size());
    for (const auto& entry : framesByOffset) {
        if (entry.second >= handlesOffset || entry.second < priorFrameEnd) {
            allFramesBounded = false;
            break;
        }
        dwgBuffer framePrefix(
            const_cast<std::uint8_t*>(file.data() + entry.second),
            handlesOffset - entry.second);
        const std::int32_t bodySizeSigned = framePrefix.getModularShort();
        const std::uint64_t prefixSize = framePrefix.getPosition();
        const std::uint64_t bytesBeforeHandles =
            static_cast<std::uint64_t>(handlesOffset - entry.second);
        if (!framePrefix.isGood() || bodySizeSigned <= 0
            || prefixSize == 0u
            || prefixSize > bytesBeforeHandles
            || bytesBeforeHandles - prefixSize < 2u
            || static_cast<std::uint64_t>(bodySizeSigned)
                > bytesBeforeHandles - prefixSize - 2u) {
            allFramesBounded = false;
            break;
        }
        const std::size_t bodyStart = static_cast<std::size_t>(entry.second)
            + static_cast<std::size_t>(prefixSize);
        const std::size_t checksumStart = static_cast<std::size_t>(entry.second)
            + static_cast<std::size_t>(prefixSize)
            + static_cast<std::size_t>(bodySizeSigned);
        dwgBuffer storedFrameCrcReader(
            const_cast<std::uint8_t*>(file.data() + checksumStart), 2u);
        const std::uint16_t storedFrameCrc =
            storedFrameCrcReader.getRawShort16();
        const std::size_t framePayloadSize = checksumStart - entry.second;
        dwgBuffer framePayload(
            const_cast<std::uint8_t*>(file.data() + entry.second),
            framePayloadSize);
        const std::uint16_t computedFrameCrc = framePayload.crc8(
            0xC0C1u, 0, static_cast<std::int32_t>(framePayloadSize));
        if (!storedFrameCrcReader.isGood() || !framePayload.isGood()
            || storedFrameCrc != computedFrameCrc) {
            allFramesBounded = false;
            break;
        }
        priorFrameEnd = static_cast<std::uint32_t>(checksumStart + 2u);
        frameSegments.emplace(
            entry.second,
            std::make_pair(bodyStart,
                           static_cast<std::size_t>(bodySizeSigned)));
    }
    t.expect(allFramesBounded,
             "every HANDLES offset lands on a nonoverlapping, CRC-valid object frame before the section");

    bool allReceiptTokensMatch = emittedFrameReceiptsMatch
        && receiptsCloseToMap;
    for (std::size_t index = 0; allReceiptTokensMatch
         && index < frameReceipts.size(); ++index) {
        const DRW::DwgObjectFrameReceipt& receipt = frameReceipts[index];
        const auto segment = frameSegments.find(viewportFrames[index].second);
        if (segment == frameSegments.end()
            || receipt.dataBitSize
                != static_cast<std::uint64_t>(segment->second.second) * 8u
            || receipt.handleBitSize != 0u
            || receipt.occurrences.empty()) {
            allReceiptTokensMatch = false;
            break;
        }

        std::size_t ownerTokenCount = 0u;
        for (const DRW::DwgObjectHandleOccurrence& occurrence
             : receipt.occurrences) {
            const bool bounded = occurrence.objectHandle
                    == receipt.objectHandle
                && occurrence.serializedSegment
                    == DRW::DwgObjectSerializedSegment::Data
                && occurrence.token.endBit >= occurrence.token.startBit
                && occurrence.token.endBit
                    <= static_cast<std::uint64_t>(segment->second.second) * 8u
                && occurrence.token.startBit
                    < static_cast<std::uint64_t>(segment->second.second) * 8u;
            if (!bounded) {
                allReceiptTokensMatch = false;
                break;
            }

            dwgBuffer tokenReader(
                const_cast<std::uint8_t*>(
                    file.data() + segment->second.first),
                segment->second.second);
            const bool positioned = tokenReader.setPosition(
                occurrence.token.startBit / 8u);
            tokenReader.setBitPos(static_cast<std::uint8_t>(
                occurrence.token.startBit & 7u));
            const dwgHandle decoded = positioned
                ? tokenReader.getHandle() : dwgHandle{};
            const std::uint64_t decodedEndBit =
                tokenReader.getPosition() * 8u + tokenReader.getBitPos();
            allReceiptTokensMatch = positioned && tokenReader.isGood()
                && decoded.code == occurrence.token.code
                && decoded.ref64 == occurrence.token.reference
                && decodedEndBit == occurrence.token.endBit;
            if (occurrence.token.code == 4u
                && occurrence.token.reference == ownerHandle)
                ++ownerTokenCount;
            if (!allReceiptTokensMatch)
                break;
        }
        allReceiptTokensMatch = allReceiptTokensMatch
            && ownerTokenCount == 1u;
    }
    t.expect(allReceiptTokensMatch,
             "each emitted VIEWPORT receipt's own/owner H tokens decode at its final frame offset");
}

void testFileLevelViewportHandlesSectionModern(TestContext& t) {
    constexpr std::size_t generatedViewportCount = 1200u;
    constexpr std::uint32_t firstViewportHandle = 0x1000u;
    constexpr std::uint32_t ownerHandle = DRW_Vport::kDwgControlHandle;

    std::stringbuf streamBuffer(std::ios::out | std::ios::binary);
    std::ofstream output;
    static_cast<std::ostream&>(output).rdbuf(&streamBuffer);
    DRW_Header header;
    header.addInt("$MEASUREMENT", 1, 70);
    ViewportObjectFrameWriter<dwgWriter24> writer(&output, &header);

    bool generated = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects();
    std::vector<std::pair<std::uint32_t, std::uint32_t>> viewportFrames;
    viewportFrames.reserve(generatedViewportCount);
    std::vector<DRW::DwgObjectFrameReceipt> frameReceipts;
    frameReceipts.reserve(generatedViewportCount);
    for (std::size_t index = 0; generated
         && index < generatedViewportCount; ++index) {
        const auto handle = firstViewportHandle
            + static_cast<std::uint32_t>(index);
        generated = writer.encodeViewport(handle, ownerHandle);
        DRW::DwgObjectFrameReceipt receipt;
        const auto& objectMap = writer.objectOffsets();
        generated = generated && writer.getLastDwgObjectFrame(receipt)
            && receipt.valid && receipt.objectHandle == handle
            && receipt.version == DRW::AC1024 && receipt.classNumber == 34u
            && !objectMap.empty() && objectMap.back().first == handle;
        if (generated) {
            frameReceipts.push_back(receipt);
            viewportFrames.push_back(objectMap.back());
        }
    }

    generated = generated && writer.emitDeferredBlockControl();
    std::uint32_t objectBaseOffset = 0u;
    generated = generated
        && writer.objectBaseOffsetForTest(objectBaseOffset);
    std::vector<std::pair<std::uint32_t, std::uint32_t>> expectedMap =
        writer.objectOffsets();
    bool offsetsAreSectionRelative = generated;
    for (auto& entry : expectedMap) {
        if (entry.second < objectBaseOffset) {
            offsetsAreSectionRelative = false;
            break;
        }
        entry.second -= objectBaseOffset;
    }
    std::sort(expectedMap.begin(), expectedMap.end());
    t.expect(offsetsAreSectionRelative,
             "generated AC1024 object map converts to bounded section-relative offsets");
    generated = generated && offsetsAreSectionRelative
        && writer.finalizeHeaderHandseed() && writer.writeDwgHandles()
        && writer.writeSecondHeader() && writer.finalize();
    t.expect(generated,
             "generated AC1024 file envelope finalizes many VIEWPORT frames and HANDLES pages");
    if (!generated)
        return;

    const std::string encoded = streamBuffer.str();
    std::vector<std::uint8_t> file(encoded.begin(), encoded.end());
    R2004SectionMapDecodeProbe reader(file);
    const bool sectionMapParsed = reader.readSections();
    t.expect(sectionMapParsed,
             "finalized AC1024 section map publishes data-section descriptors");
    if (!sectionMapParsed)
        return;
    const bool productionHandleMapParsed = reader.readDwgHandles();
    t.expect(productionHandleMapParsed,
             "AC1024 production reader accepts the finalized HANDLES section");

    const dwgSectionInfo* handlesSection =
        reader.findSection("AcDb:Handles");
    const dwgSectionInfo* objectsSection =
        reader.findSection("AcDb:AcDbObjects");
    t.expect(handlesSection != nullptr && objectsSection != nullptr,
             "finalized AC1024 map contains HANDLES and OBJECTS sections");
    if (handlesSection == nullptr || objectsSection == nullptr)
        return;

    std::unique_ptr<std::uint8_t[]> handlesData;
    std::unique_ptr<std::uint8_t[]> objectsData;
    std::uint64_t handlesSize = 0u;
    std::uint64_t objectsSize = 0u;
    const bool handlesDecoded =
        reader.decode(*handlesSection, handlesData, handlesSize);
    const bool objectsDecoded =
        reader.decode(*objectsSection, objectsData, objectsSize);
    t.expect(handlesDecoded && handlesData != nullptr && handlesSize > 0u,
             "AC1024 HANDLES logical bytes decode through the section-page path");
    t.expect(objectsDecoded && objectsData != nullptr && objectsSize > 0u,
             "AC1024 OBJECTS logical bytes decode through the section-page path");
    if (!handlesDecoded || handlesData == nullptr || handlesSize == 0u
        || !objectsDecoded || objectsData == nullptr || objectsSize == 0u
        || handlesSize > std::numeric_limits<std::size_t>::max()
        || objectsSize > std::numeric_limits<std::size_t>::max())
        return;

    std::vector<std::pair<std::uint32_t, std::uint32_t>> wireMap;
    std::unordered_set<std::uint32_t> wireHandles;
    std::unordered_set<std::uint32_t> wireOffsets;
    std::size_t cursor = 0u;
    const std::size_t handlesEnd = static_cast<std::size_t>(handlesSize);
    std::size_t dataPageCount = 0u;
    bool sawTerminator = false;
    bool allPageCrcsValid = true;
    bool allPageEntriesValid = true;
    while (cursor < handlesEnd && !sawTerminator) {
        const std::size_t remaining = handlesEnd - cursor;
        if (remaining < 4u) {
            allPageCrcsValid = false;
            break;
        }
        dwgBuffer pageHeader(handlesData.get() + cursor, remaining);
        const std::uint16_t pageSize = pageHeader.getBERawShort16();
        if (!pageHeader.isGood() || pageSize < 2u
            || static_cast<std::size_t>(pageSize) + 2u > remaining) {
            allPageCrcsValid = false;
            break;
        }
        dwgBuffer storedCrcReader(
            handlesData.get() + cursor + pageSize, 2u);
        dwgBuffer crcInput(handlesData.get() + cursor, pageSize);
        const std::uint16_t storedCrc = storedCrcReader.getBERawShort16();
        const std::uint16_t computedCrc =
            crcInput.crc8(0xC0C1u, 0, static_cast<std::int32_t>(pageSize));
        allPageCrcsValid = allPageCrcsValid && storedCrcReader.isGood()
            && crcInput.isGood() && storedCrc == computedCrc;
        if (pageSize == 2u) {
            sawTerminator = true;
            cursor += 4u;
            break;
        }

        ++dataPageCount;
        dwgBuffer entries(handlesData.get() + cursor, pageSize);
        const std::uint16_t parsedPageSize = entries.getBERawShort16();
        std::uint32_t lastHandle = 0u;
        std::int64_t lastLocation = 0;
        while (entries.isGood() && entries.getPosition() < pageSize) {
            const std::uint64_t before = entries.getPosition();
            const std::uint64_t handleDelta = entries.getUModularChar();
            const std::int64_t locationDelta = entries.getModularChar();
            const bool handleFits = handleDelta != 0u
                && handleDelta <= std::numeric_limits<std::uint32_t>::max()
                && lastHandle <= std::numeric_limits<std::uint32_t>::max()
                    - handleDelta;
            const bool locationFits =
                (locationDelta >= 0
                 && lastLocation <= std::numeric_limits<std::int64_t>::max()
                    - locationDelta)
                || (locationDelta < 0
                    && lastLocation >= std::numeric_limits<std::int64_t>::min()
                        - locationDelta);
            if (!entries.isGood() || entries.getPosition() <= before
                || !handleFits || !locationFits) {
                allPageEntriesValid = false;
                break;
            }
            lastHandle += static_cast<std::uint32_t>(handleDelta);
            lastLocation += locationDelta;
            if (lastHandle == 0u || lastLocation < 0
                || static_cast<std::uint64_t>(lastLocation) >= objectsSize
                || !wireHandles.insert(lastHandle).second
                || !wireOffsets.insert(
                    static_cast<std::uint32_t>(lastLocation)).second) {
                allPageEntriesValid = false;
                break;
            }
            wireMap.emplace_back(
                lastHandle, static_cast<std::uint32_t>(lastLocation));
        }
        allPageEntriesValid = allPageEntriesValid && entries.isGood()
            && parsedPageSize == pageSize
            && entries.getPosition() == pageSize;
        cursor += static_cast<std::size_t>(pageSize) + 2u;
    }
    t.expect(sawTerminator && cursor == handlesEnd && dataPageCount >= 2u,
             "AC1024 HANDLES logical section ends exactly after multiple CRC pages and a terminator");
    t.expect(allPageCrcsValid,
             "each decoded AC1024 HANDLES data/terminator page has a valid CRC");
    t.expect(allPageEntriesValid && wireMap == expectedMap
                 && wireHandles.size() == expectedMap.size()
                 && wireOffsets.size() == expectedMap.size(),
             "decoded AC1024 HANDLES pairs exactly match emitted section-relative object frames");
    std::vector<std::pair<std::uint32_t, std::uint32_t>> productionMap;
    productionMap.reserve(reader.ObjectMap.size());
    for (const auto& entry : reader.ObjectMap)
        productionMap.emplace_back(entry.first, entry.second.loc);
    std::sort(productionMap.begin(), productionMap.end());
    t.expect(productionHandleMapParsed && productionMap == wireMap,
             "AC1024 production HANDLES parser agrees with independent logical-section decoding");

    std::vector<std::pair<std::uint32_t, std::uint32_t>> framesByOffset =
        expectedMap;
    std::sort(framesByOffset.begin(), framesByOffset.end(),
              [](const auto& left, const auto& right) {
                  return left.second < right.second;
              });
    bool allFramesBounded = !framesByOffset.empty();
    bool sawUnalignedHandleBits = false;
    std::string frameFailureReason = allFramesBounded
        ? std::string() : "empty emitted map";
    std::uint64_t priorFrameEnd = 0u;
    std::unordered_map<std::uint32_t, std::uint64_t> frameDataBitSizes;
    frameDataBitSizes.reserve(framesByOffset.size());
    const auto validHandleBits = [](std::int32_t bodySize, std::uint64_t bits) {
        return bodySize > 0 && bits <= static_cast<std::uint64_t>(bodySize) * 8u;
    };
    t.expect(validHandleBits(9, 20u) && validHandleBits(9, 72u)
                 && !validHandleBits(9, 73u) && !validHandleBits(0, 0u),
             "AC1024 frame bounds accept unaligned handles but reject handle-bit overruns");
    for (const auto& entry : framesByOffset) {
        if (entry.second >= objectsSize || entry.second < priorFrameEnd) {
            allFramesBounded = false;
            frameFailureReason = "offset=" + std::to_string(entry.second)
                + " objectsSize=" + std::to_string(objectsSize)
                + " priorEnd=" + std::to_string(priorFrameEnd);
            break;
        }
        const std::uint64_t bytesRemaining = objectsSize - entry.second;
        dwgBuffer framePrefix(objectsData.get() + entry.second,
                              bytesRemaining);
        const std::int32_t bodySizeSigned = framePrefix.getModularShort();
        const std::uint64_t sizePrefix = framePrefix.getPosition();
        const std::uint64_t handleBits = framePrefix.getUModularChar();
        const std::uint64_t prefixSize = framePrefix.getPosition();
        if (!framePrefix.isGood() || bodySizeSigned <= 0 || prefixSize == 0u
            || prefixSize > bytesRemaining
            || !validHandleBits(bodySizeSigned, handleBits)
            || bytesRemaining - prefixSize < 2u
            || static_cast<std::uint64_t>(bodySizeSigned)
                > bytesRemaining - prefixSize - 2u) {
            allFramesBounded = false;
            frameFailureReason = "invalid frame geometry at offset="
                + std::to_string(entry.second) + " body="
                + std::to_string(bodySizeSigned) + " prefix="
                + std::to_string(prefixSize) + " sizePrefix="
                + std::to_string(sizePrefix) + " handleBits="
                + std::to_string(handleBits) + " remaining="
                + std::to_string(bytesRemaining);
            break;
        }
        sawUnalignedHandleBits = sawUnalignedHandleBits || handleBits % 8u != 0u;
        const std::uint64_t checksumOffset = entry.second + prefixSize
            + static_cast<std::uint64_t>(bodySizeSigned);
        dwgBuffer storedFrameCrcReader(
            objectsData.get() + checksumOffset, 2u);
        dwgBuffer framePayload(
            objectsData.get() + entry.second,
            prefixSize + static_cast<std::uint64_t>(bodySizeSigned));
        const std::uint16_t storedFrameCrc =
            storedFrameCrcReader.getRawShort16();
        const std::uint16_t computedFrameCrc = framePayload.crc8(
            0xC0C1u, 0,
            static_cast<std::int32_t>(prefixSize + bodySizeSigned));
        if (!storedFrameCrcReader.isGood() || !framePayload.isGood()
            || storedFrameCrc != computedFrameCrc) {
            allFramesBounded = false;
            frameFailureReason = "frame CRC mismatch at offset="
                + std::to_string(entry.second) + " stored="
                + std::to_string(storedFrameCrc) + " computed="
                + std::to_string(computedFrameCrc);
            break;
        }
        priorFrameEnd = checksumOffset + 2u;
        frameDataBitSizes.emplace(
            entry.second, static_cast<std::uint64_t>(bodySizeSigned) * 8u - handleBits);
    }
    t.expect(allFramesBounded,
             "every AC1024 HANDLES offset lands on a bounded, nonoverlapping, CRC-valid OBJECTS frame ("
                 + frameFailureReason + ")");
    t.expect(sawUnalignedHandleBits,
             "generated AC1024 OBJECTS include a frame with an unaligned handle stream");

    bool receiptsCloseToFrames = frameReceipts.size() == generatedViewportCount
        && viewportFrames.size() == generatedViewportCount;
    std::string receiptFailureReason;
    for (std::size_t index = 0; receiptsCloseToFrames
         && index < frameReceipts.size(); ++index) {
        const DRW::DwgObjectFrameReceipt& receipt = frameReceipts[index];
        const auto& emitted = viewportFrames[index];
        const auto relativeOffset = emitted.second >= objectBaseOffset
            ? emitted.second - objectBaseOffset
            : std::numeric_limits<std::uint32_t>::max();
        const auto body = frameDataBitSizes.find(relativeOffset);
        receiptsCloseToFrames = receipt.valid && receipt.generation != 0u
            && receipt.objectHandle == emitted.first
            && emitted.first == firstViewportHandle + index
            && body != frameDataBitSizes.end()
            && receipt.dataBitSize == body->second;
        if (!receiptsCloseToFrames) {
            receiptFailureReason = "receipt index=" + std::to_string(index)
                + " handle=" + std::to_string(emitted.first)
                + " offset=" + std::to_string(relativeOffset)
                + " dataBits=" + std::to_string(receipt.dataBitSize)
                + " frameDataBits="
                + (body == frameDataBitSizes.end()
                    ? std::string("missing")
                    : std::to_string(body->second));
            break;
        }
        const auto mapEntry = std::lower_bound(
            expectedMap.cbegin(), expectedMap.cend(),
            std::make_pair(emitted.first, relativeOffset));
        receiptsCloseToFrames = receiptsCloseToFrames
            && mapEntry != expectedMap.cend()
            && *mapEntry == std::make_pair(emitted.first, relativeOffset);
        if (!receiptsCloseToFrames)
            receiptFailureReason = "receipt map mismatch index="
                + std::to_string(index) + " handle="
                + std::to_string(emitted.first) + " offset="
                + std::to_string(relativeOffset);
    }
    t.expect(receiptsCloseToFrames,
             "each AC1024 VIEWPORT receipt closes to its finalized section-relative HANDLE entry and frame ("
                 + receiptFailureReason + ")");
}

template <typename WriterBase>
void testFileLevelVportHandlesSectionR2004(
    TestContext& t, DRW::Version version, const std::string& versionName) {
    constexpr std::size_t generatedVportCount = 1200u;
    std::stringbuf streamBuffer(std::ios::out | std::ios::binary);
    std::ofstream output;
    static_cast<std::ostream&>(output).rdbuf(&streamBuffer);
    DRW_Header header;
    header.addInt("$MEASUREMENT", 1, 70);
    ViewportObjectFrameWriter<WriterBase> writer(&output, &header);
    bool generated = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses();
    std::vector<std::uint32_t> generatedVportHandles;
    generatedVportHandles.reserve(generatedVportCount);
    for (std::size_t index = 0; generated && index < generatedVportCount;
         ++index) {
        DRW_Vport vport;
        vport.name = "PAR144_" + versionName + "_VPORT_"
            + std::to_string(index);
        generated = writer.addVport(vport) && vport.handle != 0u;
        if (generated)
            generatedVportHandles.push_back(vport.handle);
    }
    generated = generated && writer.writeDwgObjects()
        && writer.emitDeferredBlockControl();
    std::vector<std::uint32_t> emittedTableRecordHandles;
    std::vector<std::uint32_t> emittedTableControlHandles;
    generated = generated
        && writer.getEmittedDwgTableRecordHandles(emittedTableRecordHandles)
        && writer.getEmittedDwgTableControlHandles(emittedTableControlHandles);
    std::uint32_t objectBaseOffset = 0u;
    generated = generated
        && writer.objectBaseOffsetForTest(objectBaseOffset);
    std::vector<std::pair<std::uint32_t, std::uint32_t>> expectedMap =
        writer.objectOffsets();
    bool offsetsAreSectionRelative = generated;
    for (auto& entry : expectedMap) {
        if (entry.second < objectBaseOffset) {
            offsetsAreSectionRelative = false;
            break;
        }
        entry.second -= objectBaseOffset;
    }
    std::sort(expectedMap.begin(), expectedMap.end());
    generated = generated && offsetsAreSectionRelative
        && writer.finalizeHeaderHandseed() && writer.writeDwgHandles()
        && writer.writeSecondHeader() && writer.finalize();
    t.expect(generated,
             "generated " + versionName
                 + " file envelope finalizes many VPORT records and HANDLES pages");
    if (!generated)
        return;

    const std::string encoded = streamBuffer.str();
    std::vector<std::uint8_t> file(encoded.begin(), encoded.end());
    R2004SectionMapDecodeProbe reader(file, version);
    const bool sectionMapParsed = reader.readSections();
    t.expect(sectionMapParsed,
             "finalized " + versionName
                 + " section map publishes data-section descriptors");
    if (!sectionMapParsed)
        return;
    const dwgSectionInfo* handlesSection =
        reader.findSection("AcDb:Handles");
    const dwgSectionInfo* objectsSection =
        reader.findSection("AcDb:AcDbObjects");
    t.expect(handlesSection != nullptr && objectsSection != nullptr,
             "finalized " + versionName
                 + " map contains HANDLES and OBJECTS sections");
    if (handlesSection == nullptr || objectsSection == nullptr)
        return;

    const bool productionHandleMapParsed = reader.readDwgHandles();
    t.expect(productionHandleMapParsed,
             versionName + " production reader accepts the finalized HANDLES section");
    std::vector<std::pair<std::uint32_t, std::uint32_t>> productionMap;
    productionMap.reserve(reader.ObjectMap.size());
    for (const auto& entry : reader.ObjectMap)
        productionMap.emplace_back(entry.first, entry.second.loc);
    std::sort(productionMap.begin(), productionMap.end());
    t.expect(productionHandleMapParsed && productionMap == expectedMap,
             versionName + " production HANDLES parser exactly matches emitted section-relative object-map entries");

    std::unique_ptr<std::uint8_t[]> objectsData;
    std::uint64_t objectsSize = 0u;
    const bool objectsDecoded =
        reader.decode(*objectsSection, objectsData, objectsSize);
    t.expect(objectsDecoded && objectsData != nullptr && objectsSize > 0u,
             versionName + " OBJECTS logical bytes decode through the production R2004 data-page path");
    if (!objectsDecoded || objectsData == nullptr || objectsSize == 0u
        || objectsSize > std::numeric_limits<std::size_t>::max())
        return;

    std::vector<std::pair<std::uint32_t, std::uint32_t>> framesByOffset =
        expectedMap;
    std::sort(framesByOffset.begin(), framesByOffset.end(),
              [](const auto& left, const auto& right) {
                  return left.second < right.second;
              });
    bool allFramesBounded = !framesByOffset.empty();
    bool sawUnalignedHandleStream = false;
    std::uint64_t priorFrameEnd = 0u;
    std::unordered_map<std::uint32_t, std::size_t> frameBodySizes;
    frameBodySizes.reserve(framesByOffset.size());
    for (const auto& entry : framesByOffset) {
        if (entry.second >= objectsSize || entry.second < priorFrameEnd) {
            allFramesBounded = false;
            break;
        }
        const std::uint64_t bytesRemaining = objectsSize - entry.second;
        dwgBuffer framePrefix(objectsData.get() + entry.second,
                              bytesRemaining);
        const std::int32_t bodySize = framePrefix.getModularShort();
        const std::uint64_t handleBits = version >= DRW::AC1024
            ? framePrefix.getUModularChar() : 0u;
        sawUnalignedHandleStream |= (handleBits % 8u != 0u);
        const std::uint64_t prefixSize = framePrefix.getPosition();
        if (!framePrefix.isGood() || bodySize <= 0 || prefixSize == 0u
            || handleBits >= static_cast<std::uint64_t>(bodySize) * 8u
            || prefixSize > bytesRemaining
            || bytesRemaining - prefixSize < 2u
            || static_cast<std::uint64_t>(bodySize)
                > bytesRemaining - prefixSize - 2u) {
            allFramesBounded = false;
            break;
        }
        const std::uint64_t checksumOffset = entry.second + prefixSize
            + static_cast<std::uint64_t>(bodySize);
        dwgBuffer storedFrameCrcReader(
            objectsData.get() + checksumOffset, 2u);
        dwgBuffer framePayload(
            objectsData.get() + entry.second,
            prefixSize + static_cast<std::uint64_t>(bodySize));
        const std::uint16_t storedFrameCrc =
            storedFrameCrcReader.getRawShort16();
        const std::uint16_t computedFrameCrc = framePayload.crc8(
            0xC0C1u, 0,
            static_cast<std::int32_t>(prefixSize + bodySize));
        if (!storedFrameCrcReader.isGood() || !framePayload.isGood()
            || storedFrameCrc != computedFrameCrc) {
            allFramesBounded = false;
            break;
        }
        priorFrameEnd = checksumOffset + 2u;
        frameBodySizes.emplace(entry.second,
                               static_cast<std::size_t>(bodySize));
    }
    t.expect(allFramesBounded,
             "every " + versionName
                 + " HANDLES offset lands on a bounded, nonoverlapping, CRC-valid OBJECTS frame");
    if (version == DRW::AC1027)
        t.expect(sawUnalignedHandleStream,
                 "AC1027 frame control includes a non-byte-aligned handle stream");

    const auto ledgerHandlesMapped = [&reader](
            const std::vector<std::uint32_t>& handles) {
        return std::all_of(handles.cbegin(), handles.cend(),
                           [&reader](std::uint32_t handle) {
                               return reader.ObjectMap.find(handle)
                                   != reader.ObjectMap.end();
                           });
    };
    const bool generatedRecordsClose =
        generatedVportHandles.size() == generatedVportCount
        && ledgerHandlesMapped(generatedVportHandles)
        && ledgerHandlesMapped(emittedTableRecordHandles)
        && ledgerHandlesMapped(emittedTableControlHandles)
        && std::all_of(generatedVportHandles.cbegin(),
                       generatedVportHandles.cend(),
                       [&reader, &frameBodySizes](std::uint32_t handle) {
                           const auto mapped = reader.ObjectMap.find(handle);
                           return mapped != reader.ObjectMap.end()
                               && frameBodySizes.find(mapped->second.loc)
                                   != frameBodySizes.end();
                       });
    t.expect(generatedRecordsClose,
             "every generated " + versionName
                 + " VPORT record and public table/control ledger handle closes to a CRC-valid frame");
}

void testFileLevelViewportHandlesSectionR21(TestContext& t) {
    constexpr std::size_t generatedViewportCount = 1200u;

    std::stringbuf streamBuffer(std::ios::out | std::ios::binary);
    std::ofstream output;
    static_cast<std::ostream&>(output).rdbuf(&streamBuffer);
    DRW_Header header;
    header.addInt("$MEASUREMENT", 1, 70);
    dwgWriter21 writer(&output, &header);
    bool generated = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses();
    std::vector<std::uint32_t> generatedVportHandles;
    generatedVportHandles.reserve(generatedViewportCount);
    for (std::size_t index = 0; generated
         && index < generatedViewportCount; ++index) {
        DRW_Vport vport;
        vport.name = "PAR144_VPORT_" + std::to_string(index);
        generated = writer.addVport(vport) && vport.handle != 0u;
        if (generated)
            generatedVportHandles.push_back(vport.handle);
    }
    generated = generated && writer.writeDwgObjects()
        && writer.emitDeferredBlockControl();
    std::vector<std::uint32_t> emittedTableRecordHandles;
    std::vector<std::uint32_t> emittedTableControlHandles;
    generated = generated
        && writer.getEmittedDwgTableRecordHandles(emittedTableRecordHandles)
        && writer.getEmittedDwgTableControlHandles(emittedTableControlHandles)
        && writer.finalizeHeaderHandseed() && writer.writeDwgHandles()
        && writer.writeSecondHeader() && writer.finalize();
    t.expect(generated,
             "generated AC1021 file envelope finalizes many VPORT records and HANDLES pages");
    if (!generated)
        return;

    const std::string encoded = streamBuffer.str();
    std::vector<std::uint8_t> file(encoded.begin(), encoded.end());
    R21DataPageDecodeProbe reader(file);
    const bool sectionMapParsed = reader.readSections();
    t.expect(sectionMapParsed,
             "finalized AC1021 page maps publish data-section descriptors");
    if (!sectionMapParsed)
        return;
    const bool productionHandleMapParsed = reader.readDwgHandles();
    t.expect(productionHandleMapParsed,
             "AC1021 production reader accepts the finalized HANDLES section");
    const dwgSectionInfo* handlesSection =
        reader.findSection("AcDb:Handles");
    const dwgSectionInfo* objectsSection =
        reader.findSection("AcDb:AcDbObjects");
    t.expect(handlesSection != nullptr && objectsSection != nullptr,
             "finalized AC1021 map contains HANDLES and OBJECTS sections");
    if (handlesSection == nullptr || objectsSection == nullptr
        || handlesSection->size > std::numeric_limits<std::size_t>::max()
        || objectsSection->size > std::numeric_limits<std::size_t>::max())
        return;

    std::vector<std::uint8_t> handlesData(
        static_cast<std::size_t>(handlesSection->size), 0u);
    std::vector<std::uint8_t> objectsData(
        static_cast<std::size_t>(objectsSection->size), 0u);
    const bool handlesDecoded =
        reader.decode(*handlesSection, handlesData.data());
    const bool objectsDecoded =
        reader.decode(*objectsSection, objectsData.data());
    t.expect(handlesDecoded && objectsDecoded,
             "AC1021 HANDLES and OBJECTS pages decode through the production R2007 page path");
    if (!handlesDecoded || !objectsDecoded)
        return;

    std::vector<std::pair<std::uint32_t, std::uint32_t>> wireMap;
    std::unordered_set<std::uint32_t> wireHandles;
    std::unordered_set<std::uint32_t> wireOffsets;
    std::size_t cursor = 0u;
    std::size_t dataPageCount = 0u;
    bool sawTerminator = false;
    bool allPageCrcsValid = true;
    bool allPageEntriesValid = true;
    while (cursor < handlesData.size() && !sawTerminator) {
        const std::size_t remaining = handlesData.size() - cursor;
        if (remaining < 4u) {
            allPageCrcsValid = false;
            break;
        }
        dwgBuffer pageHeader(handlesData.data() + cursor, remaining);
        const std::uint16_t pageSize = pageHeader.getBERawShort16();
        if (!pageHeader.isGood() || pageSize < 2u
            || static_cast<std::size_t>(pageSize) + 2u > remaining) {
            allPageCrcsValid = false;
            break;
        }
        dwgBuffer storedCrcReader(handlesData.data() + cursor + pageSize, 2u);
        dwgBuffer crcInput(handlesData.data() + cursor, pageSize);
        const std::uint16_t storedCrc = storedCrcReader.getBERawShort16();
        const std::uint16_t computedCrc =
            crcInput.crc8(0xC0C1u, 0, static_cast<std::int32_t>(pageSize));
        allPageCrcsValid = allPageCrcsValid && storedCrcReader.isGood()
            && crcInput.isGood() && storedCrc == computedCrc;
        if (pageSize == 2u) {
            sawTerminator = true;
            cursor += 4u;
            break;
        }
        ++dataPageCount;
        dwgBuffer entries(handlesData.data() + cursor, pageSize);
        const std::uint16_t parsedPageSize = entries.getBERawShort16();
        std::uint32_t lastHandle = 0u;
        std::int64_t lastLocation = 0;
        while (entries.isGood() && entries.getPosition() < pageSize) {
            const std::uint64_t before = entries.getPosition();
            const std::uint64_t handleDelta = entries.getUModularChar();
            const std::int64_t locationDelta = entries.getModularChar();
            const bool handleFits = handleDelta != 0u
                && handleDelta <= std::numeric_limits<std::uint32_t>::max()
                && lastHandle <= std::numeric_limits<std::uint32_t>::max()
                    - handleDelta;
            const bool locationFits =
                (locationDelta >= 0
                 && lastLocation <= std::numeric_limits<std::int64_t>::max()
                    - locationDelta)
                || (locationDelta < 0
                    && lastLocation >= std::numeric_limits<std::int64_t>::min()
                        - locationDelta);
            if (!entries.isGood() || entries.getPosition() <= before
                || !handleFits || !locationFits) {
                allPageEntriesValid = false;
                break;
            }
            lastHandle += static_cast<std::uint32_t>(handleDelta);
            lastLocation += locationDelta;
            if (lastHandle == 0u || lastLocation < 0
                || static_cast<std::uint64_t>(lastLocation) >= objectsData.size()
                || !wireHandles.insert(lastHandle).second
                || !wireOffsets.insert(
                    static_cast<std::uint32_t>(lastLocation)).second) {
                allPageEntriesValid = false;
                break;
            }
            wireMap.emplace_back(
                lastHandle, static_cast<std::uint32_t>(lastLocation));
        }
        allPageEntriesValid = allPageEntriesValid && entries.isGood()
            && parsedPageSize == pageSize
            && entries.getPosition() == pageSize;
        cursor += static_cast<std::size_t>(pageSize) + 2u;
    }
    t.expect(sawTerminator && cursor == handlesData.size()
                 && dataPageCount >= 2u,
             "AC1021 HANDLES section ends exactly after multiple CRC pages and a terminator");
    t.expect(allPageCrcsValid,
             "each decoded AC1021 HANDLES data/terminator page has a valid CRC");
    const auto allLedgerHandlesMapped = [&wireHandles](
            const std::vector<std::uint32_t>& handles) {
        return std::all_of(handles.cbegin(), handles.cend(),
                           [&wireHandles](std::uint32_t handle) {
                               return wireHandles.find(handle)
                                   != wireHandles.end();
                           });
    };
    t.expect(allPageEntriesValid && !wireMap.empty()
                 && wireHandles.size() == wireMap.size()
                 && wireOffsets.size() == wireMap.size()
                 && allLedgerHandlesMapped(emittedTableRecordHandles)
                 && allLedgerHandlesMapped(emittedTableControlHandles)
                 && generatedVportHandles.size() == generatedViewportCount
                 && allLedgerHandlesMapped(generatedVportHandles),
             "decoded AC1021 HANDLES map uniquely resolves every emitted table/control and generated VPORT handle");
    std::vector<std::pair<std::uint32_t, std::uint32_t>> productionMap;
    productionMap.reserve(reader.ObjectMap.size());
    for (const auto& entry : reader.ObjectMap)
        productionMap.emplace_back(entry.first, entry.second.loc);
    std::sort(productionMap.begin(), productionMap.end());
    t.expect(productionHandleMapParsed && productionMap == wireMap,
             "AC1021 production HANDLES parser agrees with independent logical-section decoding");

    std::vector<std::pair<std::uint32_t, std::uint32_t>> framesByOffset =
        wireMap;
    std::sort(framesByOffset.begin(), framesByOffset.end(),
              [](const auto& left, const auto& right) {
                  return left.second < right.second;
              });
    bool allFramesBounded = !framesByOffset.empty();
    std::uint64_t priorFrameEnd = 0u;
    std::unordered_map<std::uint32_t, std::size_t> frameBodySizes;
    frameBodySizes.reserve(framesByOffset.size());
    for (const auto& entry : framesByOffset) {
        if (entry.second >= objectsData.size() || entry.second < priorFrameEnd) {
            allFramesBounded = false;
            break;
        }
        const std::uint64_t bytesRemaining = objectsData.size() - entry.second;
        dwgBuffer framePrefix(objectsData.data() + entry.second,
                              bytesRemaining);
        const std::int32_t bodySize = framePrefix.getModularShort();
        const std::uint64_t prefixSize = framePrefix.getPosition();
        if (!framePrefix.isGood() || bodySize <= 0 || prefixSize == 0u
            || prefixSize > bytesRemaining
            || bytesRemaining - prefixSize < 2u
            || static_cast<std::uint64_t>(bodySize)
                > bytesRemaining - prefixSize - 2u) {
            allFramesBounded = false;
            break;
        }
        const std::uint64_t checksumOffset = entry.second + prefixSize
            + static_cast<std::uint64_t>(bodySize);
        dwgBuffer storedFrameCrcReader(
            objectsData.data() + checksumOffset, 2u);
        dwgBuffer framePayload(
            objectsData.data() + entry.second,
            prefixSize + static_cast<std::uint64_t>(bodySize));
        const std::uint16_t storedFrameCrc =
            storedFrameCrcReader.getRawShort16();
        const std::uint16_t computedFrameCrc = framePayload.crc8(
            0xC0C1u, 0,
            static_cast<std::int32_t>(prefixSize + bodySize));
        if (!storedFrameCrcReader.isGood() || !framePayload.isGood()
            || storedFrameCrc != computedFrameCrc) {
            allFramesBounded = false;
            break;
        }
        priorFrameEnd = checksumOffset + 2u;
        frameBodySizes.emplace(entry.second,
                               static_cast<std::size_t>(bodySize));
    }
    t.expect(allFramesBounded,
             "every AC1021 HANDLES offset lands on a bounded, nonoverlapping, CRC-valid OBJECTS frame");

    const bool generatedVportsCloseToFrames =
        generatedVportHandles.size() == generatedViewportCount
        && std::all_of(generatedVportHandles.cbegin(),
                       generatedVportHandles.cend(),
                       [&wireMap, &frameBodySizes](std::uint32_t handle) {
                           const auto entry = std::find_if(
                               wireMap.cbegin(), wireMap.cend(),
                               [handle](const auto& candidate) {
                                   return candidate.first == handle;
                               });
                           return entry != wireMap.cend()
                               && frameBodySizes.find(entry->second)
                                   != frameBodySizes.end();
                       });
    t.expect(generatedVportsCloseToFrames,
             "each generated AC1021 VPORT table-record handle resolves to a finalized CRC-valid object frame");
}

void testModelerBlockRecordDispatch(TestContext& t) {
    constexpr std::uint32_t modelSpaceHandle = 0x400u;
    constexpr std::uint32_t liveBlockHandle = 0x500u;
    constexpr std::uint32_t unusedBlockHandle = 0x510u;
    constexpr std::uint32_t liveSolidHandle = 0x900u;
    constexpr std::uint32_t unusedSolidHandle = 0x901u;
    constexpr std::uint32_t insertHandle = 0x902u;
    std::ofstream output;
    DRW_Header header;
    ModelerDispatchFrameWriter liveWriter(&output, &header);
    ModelerDispatchFrameWriter unusedWriter(&output, &header);
    ModelerDispatchFrameWriter insertWriter(&output, &header);
    const bool generated =
        liveWriter.encodeEmptySolid(liveSolidHandle, liveBlockHandle)
        && unusedWriter.encodeEmptySolid(unusedSolidHandle, unusedBlockHandle)
        && insertWriter.encodeInsert(insertHandle, modelSpaceHandle,
                                     liveBlockHandle);
    t.expect(generated,
             "in-memory AC1027 writer frames two block-owned solids and one INSERT");
    if (!generated)
        return;

    std::vector<std::uint8_t> liveBytes = liveWriter.buffer();
    std::vector<std::uint8_t> unusedBytes = unusedWriter.buffer();
    std::vector<std::uint8_t> insertBytes = insertWriter.buffer();
    dwgRW parent("");
    auto makeBlock = [](std::uint32_t handle, const std::string& name,
                        std::uint32_t entityHandle) {
        auto block = std::make_unique<DRW_Block_Record>();
        block->handle = handle;
        block->name = name;
        DwgBlockOwnershipTestAccess::setEntityHandles(*block, {entityHandle});
        return block;
    };
    ModelerDispatchReader reader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(liveBytes.data(), liveBytes.size())),
        &parent);
    reader.setFormatVersion(DRW::AC1027);
    const auto registerBlock = [&reader](std::unique_ptr<DRW_Block_Record> value) {
        DRW_Block_Record* raw = value.get();
        reader.blockRecordmap.emplace(raw->handle, raw);
        (void)value.release(); // dwgReader owns and deletes blockRecordmap values.
    };
    registerBlock(makeBlock(modelSpaceHandle, "*Model_Space", insertHandle));
    registerBlock(makeBlock(liveBlockHandle, "LIVE_SOLID", liveSolidHandle));
    registerBlock(makeBlock(unusedBlockHandle, "UNUSED_SOLID", unusedSolidHandle));
    reader.ObjectMap.emplace(liveSolidHandle,
                             objHandle(38u, liveSolidHandle, 0u));
    reader.ObjectMap.emplace(unusedSolidHandle,
                             objHandle(38u, unusedSolidHandle, 0u));
    reader.ObjectMap.emplace(insertHandle, objHandle(7u, insertHandle, 0u));

    dwgBuffer liveStream(liveBytes.data(), liveBytes.size());
    dwgBuffer unusedStream(unusedBytes.data(), unusedBytes.size());
    dwgBuffer insertStream(insertBytes.data(), insertBytes.size());
    ModelerDispatchSink sink;
    sink.activeWalkOwner = modelSpaceHandle;
    const bool modelWalk = reader.walkBlockRecordEntities(
        reader.blockRecordmap.at(modelSpaceHandle), &insertStream, sink,
        modelSpaceHandle, modelSpaceHandle);
    sink.activeWalkOwner = liveBlockHandle;
    const bool liveWalk = reader.walkBlockRecordEntities(
        reader.blockRecordmap.at(liveBlockHandle), &liveStream, sink,
        liveBlockHandle, liveBlockHandle);
    sink.activeWalkOwner = unusedBlockHandle;
    const bool unusedWalk = reader.walkBlockRecordEntities(
        reader.blockRecordmap.at(unusedBlockHandle), &unusedStream, sink,
        unusedBlockHandle, unusedBlockHandle);
    t.expect(modelWalk && liveWalk && unusedWalk && sink.inserts.size() == 1u
                 && sink.modeler.size() == 2u
                 && sink.modelerMoveCallbacks == 2u
                 && sink.rawEntityCallbacks.size() == 2u,
             "AC1027 BLOCK_RECORD walks move-publish one INSERT and two stored solids");

    bool graphMatches = sink.inserts.size() == 1u && sink.modeler.size() == 2u;
    if (graphMatches) {
        const ModelerDispatchSink::OwnedInsert& insert = sink.inserts.front();
        graphMatches = insert.walkOwner == modelSpaceHandle
            && insert.entity.handle == insertHandle
            && insert.entity.parentHandle == modelSpaceHandle
            && insert.entity.blockRecH.ref == liveBlockHandle
            && insert.entity.name == "LIVE_SOLID";
        std::size_t reachableSolids = 0;
        bool liveSolidFound = false;
        bool unusedSolidStored = false;
        for (const ModelerDispatchSink::OwnedSolid& solid : sink.modeler) {
            const bool isLive = solid.entity.handle == liveSolidHandle
                && solid.walkOwner == liveBlockHandle
                && solid.entity.parentHandle == liveBlockHandle
                && solid.entity.eType == DRW::E3DSOLID
                && solid.entity.m_isEmpty
                && solid.entity.m_dwgAcisPayload.empty();
            const bool isUnused = solid.entity.handle == unusedSolidHandle
                && solid.walkOwner == unusedBlockHandle
                && solid.entity.parentHandle == unusedBlockHandle
                && solid.entity.eType == DRW::E3DSOLID
                && solid.entity.m_isEmpty
                && solid.entity.m_dwgAcisPayload.empty();
            graphMatches = graphMatches && (isLive || isUnused);
            liveSolidFound = liveSolidFound || isLive;
            unusedSolidStored = unusedSolidStored || isUnused;
            if (insert.entity.blockRecH.ref == solid.walkOwner)
                ++reachableSolids;
        }
        graphMatches = graphMatches && liveSolidFound && unusedSolidStored
            && reachableSolids == 1u;
    }
    t.expect(graphMatches,
             "INSERT reaches its named block's solid; a second block's solid stays stored but outside this reference");
}

void testBlockRecordReachabilityComparison(TestContext& t) {
    DRW_Block_Record record;
    record.handle = 0x17u;
    DwgBlockOwnershipTestAccess::setDelimiters(record, 0x1bu, 0x1cu);
    DwgBlockOwnershipTestAccess::setEntityHandles(record, {0x36u, 0x37u});
    DRW_DwgBlockReachability reach;
    reach.m_complete = true;
    reach.m_version = DRW::AC1024;
    reach.m_blockRecord.m_handle = record.handle;
    reach.m_block.m_handle = 0x1bu;
    reach.m_endBlock.m_handle = 0x1cu;
    reach.m_entities.resize(2u);
    reach.m_entities[0].m_handle = 0x36u;
    reach.m_entities[1].m_handle = 0x37u;
    t.expect(record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD matches a complete ordered modern reachability receipt");
    std::swap(reach.m_entities[0], reach.m_entities[1]);
    t.expect(!record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD rejects reordered owned entities");
    std::swap(reach.m_entities[0], reach.m_entities[1]);
    reach.m_entities.pop_back();
    t.expect(!record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD rejects missing owned entities");
    reach.m_entities.resize(2u);
    reach.m_entities[1].m_handle = 0x37u;
    ++reach.m_block.m_handle;
    t.expect(!record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD rejects a different BLOCK delimiter");
    --reach.m_block.m_handle;
    ++reach.m_endBlock.m_handle;
    t.expect(!record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD rejects a different ENDBLK delimiter");
    --reach.m_endBlock.m_handle;
    ++reach.m_blockRecord.m_handle;
    t.expect(!record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD rejects a different record identity");
    --reach.m_blockRecord.m_handle;
    reach.m_complete = false;
    t.expect(!record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD rejects an incomplete receipt");
    reach.m_complete = true;
    reach.m_version = DRW::AC1015;
    t.expect(!record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD rejects the legacy first/last-handle profile");
    reach.m_version = DRW::AC1024;
    reach.m_entities[0].m_handle = DRW::NoHandle;
    t.expect(!record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD rejects a null entity identity");
    reach.m_entities[0].m_handle = 0x36u;
    t.expect(record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD comparison remains valid after corrected retry");
    DwgBlockOwnershipTestAccess::setEntityHandles(record, {});
    reach.m_entities.clear();
    t.expect(record.matchesDwgBlockReachability(reach),
             "BLOCK_RECORD accepts a genuinely empty modern block");
}

void testBlockRecordXrefIndexRetention(TestContext& t) {
    struct Case {
        DRW::Version version;
        std::uint16_t encodedIndex;
        std::int32_t expectedIndex;
        bool overlaid;
        bool xrefUnloaded;
    };
    const std::array<Case, 3> cases{{
        {DRW::AC1015, 0u, -1, false, false},
        {DRW::AC1018, 42u, 41, true, false},
        {DRW::AC1018, 32769u, 32768, false, true},
    }};

    for (const Case& testCase : cases) {
        std::vector<std::uint8_t> bytes = makeGeneratedR2000XrefBlockRecord(
            testCase.version, testCase.encodedIndex, testCase.overlaid,
            testCase.xrefUnloaded);
        dwgBuffer buffer(bytes.data(), bytes.size());
        DRW_Block_Record record;
        const bool parsed = DwgBlockOwnershipTestAccess::parse(
            record, testCase.version, buffer);
        t.expect(parsed,
                 "generated R2000/R2004 XREF BLOCK_RECORD parses completely");
        if (!parsed)
            continue;

        const int expectedFlags = 64 | 16 | 4
            | (testCase.overlaid ? 8 : 0);
        t.expect(record.xrefIndex == testCase.expectedIndex,
                 "BLOCK_RECORD retains zero-based unsigned XREF index");
        t.expect((record.flags & (64 | 16 | 4 | 8 | 32)) == expectedFlags
                     && record.xrefUnloaded == testCase.xrefUnloaded,
                 "BLOCK_RECORD keeps DWG unload state separate from DXF resolved flags");
        t.expect(record.name == "XREF_TEST"
                     && record.xrefPath == "refs/linked.dwg"
                     && record.parentHandle == 0x10u
                     && record.xrefBlockHandle.ref == 0u
                     && record.layoutHandle == 0u,
                 "XREF parse keeps path and typed references without resolving external files");
    }
}

void testBlockRecordBodyHandleRoles(TestContext& t) {
    struct Profile {
        DRW::Version version;
        bool modernOwnedList;
        std::vector<std::string> names;
        std::vector<std::uint8_t> roles;
        std::vector<std::uint32_t> references;
    };
    const std::vector<Profile> profiles{
        {DRW::AC1015, false,
         {"blockControl", "xrefBlock", "block", "firstEntity",
          "lastEntity", "endBlock", "insert", "insert", "layout"},
         {DRW::DwgSoftPointer, DRW::DwgHardPointer,
          DRW::DwgHardOwnership, DRW::DwgSoftPointer,
          DRW::DwgSoftPointer, DRW::DwgHardOwnership,
          DRW::DwgSoftPointer, DRW::DwgSoftPointer,
          DRW::DwgHardPointer},
         {0x10u, 0u, 0x201u, 0x210u, 0x211u, 0x202u,
          0x220u, 0x221u, 0x230u}},
        {DRW::AC1018, false,
         {"blockControl", "xrefBlock", "block", "endBlock", "layout"},
         {DRW::DwgSoftPointer, DRW::DwgHardPointer,
          DRW::DwgHardOwnership, DRW::DwgHardOwnership,
          DRW::DwgHardPointer},
         {0x10u, 0u, 0x201u, 0x202u, 0u}},
        {DRW::AC1018, true,
         {"blockControl", "xrefBlock", "block", "ownedEntity",
          "ownedEntity", "endBlock", "insert", "insert", "layout"},
         {DRW::DwgSoftPointer, DRW::DwgHardPointer,
          DRW::DwgHardOwnership, DRW::DwgHardOwnership,
          DRW::DwgHardOwnership, DRW::DwgHardOwnership,
          DRW::DwgSoftPointer, DRW::DwgSoftPointer,
          DRW::DwgHardPointer},
         {0x10u, 0u, 0x201u, 0x210u, 0x211u, 0x202u,
          0x220u, 0x221u, 0x230u}},
    };

    const auto makeBytes = [](const Profile& profile, int badField) {
        if (profile.modernOwnedList)
            return makeGeneratedR2000NonXrefBlockRecord(profile.version,
                                                        badField);
        if (profile.version == DRW::AC1015 && !profile.modernOwnedList)
            return makeGeneratedR2000NonXrefBlockRecord(profile.version,
                                                        badField);
        return makeGeneratedR2000XrefBlockRecord(
            profile.version, 0u, false, false, badField);
    };
    for (const Profile& profile : profiles) {
        std::vector<std::uint8_t> bytes = makeBytes(profile, -1);
        dwgBuffer buffer(bytes.data(), bytes.size());
        DRW_Block_Record record;
        const bool parsed = DwgBlockOwnershipTestAccess::parse(
            record, profile.version, buffer);
        t.expect(parsed, profile.modernOwnedList
                             ? "generated AC1018 owned-list BLOCK_HEADER parses"
                             : profile.version == DRW::AC1015
                                   ? "generated AC1015 legacy BLOCK_HEADER parses"
                                   : "generated AC1018 XREF BLOCK_HEADER parses");
        if (!parsed)
            continue;
        const auto& spans = record.dwgHandleFieldSpans();
        t.expect(spans.size() == profile.names.size(),
                 "BLOCK_HEADER publishes every selected body handle span");
        std::uint64_t previousEnd = 0u;
        for (std::size_t i = 0; i < spans.size(); ++i) {
            const auto& span = spans[i];
            dwgBuffer sourceScan(bytes.data(), bytes.size());
            const bool seeked = sourceScan.setPosition(span.m_startBit / 8u);
            if (seeked)
                sourceScan.setBitPos(static_cast<std::uint8_t>(
                    span.m_startBit % 8u));
            const dwgHandle wire = seeked ? sourceScan.getHandle()
                                           : dwgHandle{};
            const std::uint64_t wireEnd = sourceScan.getPosition() * 8u
                + sourceScan.getBitPos();
            t.expect(span.m_name == profile.names[i]
                         && span.m_version == profile.version
                         && span.m_rawHandleCode == profile.roles[i]
                         && span.m_parseComplete
                         && span.m_bitSize > 0u
                         && (i == 0u || span.m_startBit >= previousEnd),
                     "BLOCK_HEADER span preserves field order, role, and bounds");
            t.expect(seeked && sourceScan.isGood()
                         && wire.rawCode == profile.roles[i]
                         && wire.ref == profile.references[i]
                         && wireEnd - span.m_startBit == span.m_bitSize,
                     "BLOCK_HEADER span matches independent input-wire scan");
            previousEnd = span.m_startBit + span.m_bitSize;
        }
        if (profile.modernOwnedList) {
            t.expect(record.entityMapCount() == 2u
                         && record.insertCount == 2u
                         && record.insertHandles
                                == std::vector<std::uint32_t>{0x220u, 0x221u}
                         && record.layoutHandle == 0x230u,
                     "AC1018 owned entities, INSERTs, and LAYOUT stay aligned");
        }

        std::vector<std::uint8_t> truncated = bytes;
        truncated.pop_back();
        dwgBuffer truncatedBuffer(truncated.data(), truncated.size());
        const bool truncatedParsed = DwgBlockOwnershipTestAccess::parse(
            record, profile.version, truncatedBuffer);
        t.expect(!truncatedParsed && record.dwgHandleFieldSpans().empty(),
                 "truncated final BLOCK_HEADER handle publishes no spans");
        dwgBuffer completeRetry(bytes.data(), bytes.size());
        const bool completeRetryParsed = DwgBlockOwnershipTestAccess::parse(
            record, profile.version, completeRetry);
        t.expect(completeRetryParsed
                     && record.dwgHandleFieldSpans().size()
                            == profile.names.size(),
                 "complete BLOCK_HEADER input retries after truncation");

        for (std::size_t badField = 0; badField < profile.names.size();
             ++badField) {
            std::vector<std::uint8_t> malformed = makeBytes(
                profile, static_cast<int>(badField));
            dwgBuffer malformedBuffer(malformed.data(), malformed.size());
            const bool malformedParsed = DwgBlockOwnershipTestAccess::parse(
                record, profile.version, malformedBuffer);
            t.expect(!malformedParsed
                         && record.dwgHandleFieldSpans().empty()
                         && record.layoutHandle == 0u
                         && record.insertHandles.empty(),
                     "wrong BLOCK_HEADER body role resets published state");
            dwgBuffer retryBuffer(bytes.data(), bytes.size());
            const bool retryParsed = DwgBlockOwnershipTestAccess::parse(
                record, profile.version, retryBuffer);
            t.expect(retryParsed
                         && record.dwgHandleFieldSpans().size()
                                == profile.names.size(),
                     "corrected BLOCK_HEADER body role retries on same object");
        }
    }

    for (const std::uint8_t code : {0x06u, 0x08u, 0x0Au, 0x0Cu}) {
        std::vector<std::uint8_t> relativeSoftPointer =
            makeGeneratedR2000XrefBlockRecord(DRW::AC1018, 0u, false, false,
                                               -1, code);
        dwgBuffer relativeBuffer(relativeSoftPointer.data(),
                                 relativeSoftPointer.size());
        DRW_Block_Record relativeRecord;
        const bool relativeParsed = DwgBlockOwnershipTestAccess::parse(
            relativeRecord, DRW::AC1018, relativeBuffer);
        const std::uint32_t expectedTarget =
            code == 0x06u || code == 0x0Au ? 3u : 1u;
        t.expect(relativeParsed
                     && relativeRecord.parentHandle == expectedTarget
                     && !relativeRecord.dwgHandleFieldSpans().empty()
                     && relativeRecord.dwgHandleFieldSpans().front().m_name
                            == "blockControl"
                     && relativeRecord.dwgHandleFieldSpans().front()
                            .m_rawHandleCode == code,
                 "BLOCK_HEADER accepts ODA relative soft-pointer encoding");
    }
}

template <typename MapFrames>
void testLegacyLayoutBlockChainIntegration(
        TestContext& t, std::ofstream& output, DRW_Header& header,
        const MapFrames& mapFrames) {
    constexpr std::uint32_t integratedDefaultRecord = 0x540u;
    constexpr std::uint32_t integratedSheetARecord = 0x541u;
    constexpr std::uint32_t integratedSheetBRecord = 0x542u;
    constexpr std::uint32_t integratedDefaultLayout = 0x710u;
    constexpr std::uint32_t integratedSheetALayout = 0x711u;
    constexpr std::uint32_t integratedSheetBLayout = 0x712u;
    constexpr std::uint32_t integratedDefaultBlock = 0x550u;
    constexpr std::uint32_t integratedSheetABlock = 0x551u;
    constexpr std::uint32_t integratedSheetBBlock = 0x552u;
    constexpr std::uint32_t integratedDefaultEnd = 0x560u;
    constexpr std::uint32_t integratedSheetAEnd = 0x561u;
    constexpr std::uint32_t integratedSheetBEnd = 0x562u;
    constexpr std::uint32_t integratedSheetAFirst = 0xD00u;
    constexpr std::uint32_t integratedSheetASecond = 0xD01u;
    constexpr std::uint32_t integratedSheetBFirst = 0xE00u;
    constexpr std::uint32_t integratedSentinel = 0xE01u;
    LegacyLayoutFrameWriter integratedWriter(&output, &header);
    const bool integratedGenerated =
        integratedWriter.encodeBlockDelimiter(integratedDefaultBlock,
                                              "*PAPER_SPACE", false)
        && integratedWriter.encodeBlockDelimiter(integratedDefaultEnd, "", true)
        && integratedWriter.encodeBlockDelimiter(integratedSheetABlock,
                                                 "*PAPER_SPACE0", false)
        && integratedWriter.encodeBlockDelimiter(integratedSheetAEnd, "", true)
        && integratedWriter.encodeBlockDelimiter(integratedSheetBBlock,
                                                 "*PAPER_SPACE1", false)
        && integratedWriter.encodeBlockDelimiter(integratedSheetBEnd, "", true)
        && integratedWriter.encodeOwnerlessLine(integratedSheetAFirst,
                                                DRW::PaperSpace)
        && integratedWriter.encodeOwnerlessLine(integratedSheetASecond,
                                                DRW::PaperSpace)
        && integratedWriter.encodeOwnerlessLine(integratedSheetBFirst,
                                                DRW::PaperSpace)
        && integratedWriter.encodeOwnerlessLine(integratedSentinel,
                                                DRW::PaperSpace);
    t.expect(integratedGenerated,
             "from-scratch AC1015 BLOCK/ENDBLK and paper-space frames generate for readDwgBlocks integration");
    if (integratedGenerated) {
        std::vector<std::uint8_t> integratedBytes =
            integratedWriter.m_buf.data();
        dwgRW integratedParent("");
        ModelerDispatchReader integratedReader(
            std::unique_ptr<dwgBuffer>(new dwgBuffer(
                integratedBytes.data(), integratedBytes.size())),
            &integratedParent);
        integratedReader.setFormatVersion(DRW::AC1015);
        t.expect(mapFrames(integratedReader,
                           integratedWriter.objectOffsets()),
                 "AC1015 BLOCK-scope reader receives each generated frame offset");

        const auto addIntegratedRecord = [&integratedReader](
                std::uint32_t handle, const std::string& name,
                std::uint32_t layoutHandle, std::uint32_t blockHandle,
                std::uint32_t endHandle, std::uint32_t firstHandle,
                std::uint32_t lastHandle) {
            auto record = std::make_unique<DRW_Block_Record>();
            record->handle = handle;
            record->name = name;
            record->layoutHandle = layoutHandle;
            DwgBlockOwnershipTestAccess::setDelimiters(
                *record, blockHandle, endHandle);
            DwgBlockOwnershipTestAccess::setLegacyEntityChain(
                *record, firstHandle, lastHandle);
            DRW_Block_Record* raw = record.get();
            if (!integratedReader.blockRecordmap.emplace(handle, raw).second)
                return false;
            (void)record.release();
            return true;
        };
        const bool recordsAdded =
            addIntegratedRecord(integratedDefaultRecord, "*PAPER_SPACE",
                                integratedDefaultLayout,
                                integratedDefaultBlock,
                                integratedDefaultEnd, 0u, 0u)
            && addIntegratedRecord(integratedSheetARecord, "*PAPER_SPACE0",
                                   integratedSheetALayout,
                                   integratedSheetABlock,
                                   integratedSheetAEnd,
                                   integratedSheetAFirst,
                                   integratedSheetASecond)
            && addIntegratedRecord(integratedSheetBRecord, "*PAPER_SPACE1",
                                   integratedSheetBLayout,
                                   integratedSheetBBlock,
                                   integratedSheetBEnd,
                                   integratedSheetBFirst,
                                   integratedSheetBFirst);
        t.expect(recordsAdded,
                 "AC1015 BLOCK_RECORD/layout metadata maps each generated delimiter pair and first/last chain");
        if (recordsAdded) {
            LayoutChainDispatchSink integratedSink;
            const bool integratedWalked = integratedReader.readBlocks(
                integratedBytes, integratedSink);
            std::sort(integratedSink.blockRecords.begin(),
                      integratedSink.blockRecords.end());
            std::sort(integratedSink.blocks.begin(), integratedSink.blocks.end());
            std::sort(integratedSink.lines.begin(), integratedSink.lines.end(),
                      [](const auto& lhs, const auto& rhs) {
                          return std::tie(lhs.blockRecordHandle,
                                          lhs.entityHandle)
                              < std::tie(rhs.blockRecordHandle,
                                          rhs.entityHandle);
                      });
            const std::vector<std::uint32_t> expectedRecords{
                integratedDefaultRecord, integratedSheetARecord,
                integratedSheetBRecord};
            std::vector<std::uint32_t> integratedEndHandles;
            integratedEndHandles.reserve(integratedSink.blockEnds.size());
            for (const DRW_Block& footer : integratedSink.blockEnds)
                integratedEndHandles.push_back(footer.handle);
            std::sort(integratedEndHandles.begin(),
                      integratedEndHandles.end());
            const std::vector<std::uint32_t> expectedEndHandles{
                integratedDefaultEnd, integratedSheetAEnd,
                integratedSheetBEnd};
            std::vector<std::uint32_t> sortedExpectedEndHandles =
                expectedEndHandles;
            std::sort(sortedExpectedEndHandles.begin(),
                      sortedExpectedEndHandles.end());
            const std::vector<std::string> expectedBlocks{
                "*PAPER_SPACE", "*PAPER_SPACE0", "*PAPER_SPACE1"};
            const std::array<std::uint32_t, 3> expectedIntegratedRecords{{
                integratedSheetARecord, integratedSheetARecord,
                integratedSheetBRecord}};
            const std::array<std::uint32_t, 3> expectedIntegratedLayouts{{
                integratedSheetALayout, integratedSheetALayout,
                integratedSheetBLayout}};
            const std::array<std::uint32_t, 3> expectedIntegratedEntities{{
                integratedSheetAFirst, integratedSheetASecond,
                integratedSheetBFirst}};
            bool integratedManifestMatches =
                integratedSink.lines.size() == 3u;
            for (std::size_t index = 0;
                 integratedManifestMatches && index < 3u; ++index) {
                const auto& line = integratedSink.lines[index];
                integratedManifestMatches =
                    line.blockRecordHandle == expectedIntegratedRecords[index]
                    && line.layoutHandle == expectedIntegratedLayouts[index]
                    && line.layoutName ==
                           (index < 2u ? "*PAPER_SPACE0" : "*PAPER_SPACE1")
                    && line.entityHandle == expectedIntegratedEntities[index]
                    && line.entityOwnerHandle == DRW::NoHandle
                    && line.space == DRW::PaperSpace;
            }
            t.expect(integratedWalked,
                     "readDwgBlocks accepts generated AC1015 paper-space scopes");
            t.expect(integratedSink.blockRecords == expectedRecords
                         && integratedSink.blocks == expectedBlocks
                         && integratedSink.endBlocks == 3u
                         && integratedSink.blockEnds.size() == 3u
                         && integratedEndHandles
                             == sortedExpectedEndHandles,
                     "readDwgBlocks emits each generated BLOCK_RECORD/BLOCK/ENDBLK scope");
            t.expect(integratedManifestMatches,
                     "readDwgBlocks preserves exact AC1015 line/layout identity within each paper-space scope");
            t.expect(integratedReader.ObjectMap.find(integratedSentinel)
                         != integratedReader.ObjectMap.end(),
                     "AC1015 readDwgBlocks integration leaves the unowned following sentinel untouched");
        }
    }

}

void testLegacyLayoutBlockChains(TestContext& t) {
    // Exercise the legacy firstEH..lastEH walker directly. BLOCK_RECORD and
    // layout objects are intentionally supplied as generated in-memory data;
    // this is a walker regression, not a whole-file table/object decoder test.
    constexpr std::uint32_t defaultRecordHandle = 0x500u;
    constexpr std::uint32_t sheetARecordHandle = 0x510u;
    constexpr std::uint32_t sheetBRecordHandle = 0x520u;
    constexpr std::uint32_t defaultLayoutHandle = 0x700u;
    constexpr std::uint32_t sheetALayoutHandle = 0x701u;
    constexpr std::uint32_t sheetBLayoutHandle = 0x702u;
    constexpr std::uint32_t sheetAFirst = 0xA00u;
    constexpr std::uint32_t sheetASecond = 0xA01u;
    constexpr std::uint32_t sheetBFirst = 0xB00u;
    constexpr std::uint32_t sentinelHandle = 0xB01u;

    std::ofstream output;
    DRW_Header header;
    LegacyLayoutFrameWriter legacyWriter(&output, &header);
    const bool legacyGenerated =
        legacyWriter.encodeOwnerlessLine(sheetAFirst, DRW::PaperSpace)
        && legacyWriter.encodeOwnerlessLine(sheetASecond, DRW::PaperSpace)
        && legacyWriter.encodeOwnerlessLine(sheetBFirst, DRW::PaperSpace)
        && legacyWriter.encodeOwnerlessLine(sentinelHandle,
                                            DRW::PaperSpace);
    t.expect(legacyGenerated,
             "from-scratch AC1015 paper-space entity frames are generated");
    if (!legacyGenerated)
        return;

    const std::vector<std::uint8_t> legacyBytes =
        legacyWriter.m_buf.data();
    dwgRW legacyParent("");
    ModelerDispatchReader legacyReader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(legacyBytes.data(),
                                                 legacyBytes.size())),
        &legacyParent);
    legacyReader.setFormatVersion(DRW::AC1015);
    const auto mapFrames = [](ModelerDispatchReader& reader,
                              const std::vector<std::pair<std::uint32_t,
                                                          std::uint32_t>>& frames) {
        for (const auto& frame : frames) {
            if (!reader.ObjectMap.emplace(
                    frame.first,
                    objHandle(0u, frame.first, frame.second)).second)
                return false;
        }
        return true;
    };
    t.expect(mapFrames(legacyReader, legacyWriter.objectOffsets()),
             "AC1015 reader receives the exact generated frame offsets");

    DRW_Block_Record defaultRecord;
    defaultRecord.handle = defaultRecordHandle;
    defaultRecord.name = "*PAPER_SPACE";
    defaultRecord.layoutHandle = defaultLayoutHandle;
    DwgBlockOwnershipTestAccess::setLegacyEntityChain(defaultRecord, 0u, 0u);
    DRW_Block_Record sheetARecord;
    sheetARecord.handle = sheetARecordHandle;
    sheetARecord.name = "*PAPER_SPACE0";
    sheetARecord.layoutHandle = sheetALayoutHandle;
    DwgBlockOwnershipTestAccess::setLegacyEntityChain(
        sheetARecord, sheetAFirst, sheetASecond);
    DRW_Block_Record sheetBRecord;
    sheetBRecord.handle = sheetBRecordHandle;
    sheetBRecord.name = "*PAPER_SPACE1";
    sheetBRecord.layoutHandle = sheetBLayoutHandle;
    DwgBlockOwnershipTestAccess::setLegacyEntityChain(
        sheetBRecord, sheetBFirst, sheetBFirst);

    LayoutChainDispatchSink legacySink;
    dwgBuffer legacyStream(legacyBytes.data(), legacyBytes.size());
    legacySink.beginLayout("Default", defaultLayoutHandle,
                           defaultRecordHandle);
    const bool defaultWalked = legacyReader.walkBlockRecordEntities(
        &defaultRecord, &legacyStream, legacySink, DRW::NoHandle,
        defaultRecordHandle);
    legacySink.beginLayout("Sheet A", sheetALayoutHandle,
                           sheetARecordHandle);
    const bool sheetAWalked = legacyReader.walkBlockRecordEntities(
        &sheetARecord, &legacyStream, legacySink, DRW::NoHandle,
        sheetARecordHandle);
    legacySink.beginLayout("Sheet B", sheetBLayoutHandle,
                           sheetBRecordHandle);
    const bool sheetBWalked = legacyReader.walkBlockRecordEntities(
        &sheetBRecord, &legacyStream, legacySink, DRW::NoHandle,
        sheetBRecordHandle);

    bool legacyMembershipMatches = legacySink.lines.size() == 3u;
    const std::array<std::string, 3> expectedLegacyLayouts{{
        "Sheet A", "Sheet A", "Sheet B"}};
    const std::array<std::uint32_t, 3> expectedLegacyLayoutHandles{{
        sheetALayoutHandle, sheetALayoutHandle, sheetBLayoutHandle}};
    const std::array<std::uint32_t, 3> expectedLegacyRecords{{
        sheetARecordHandle, sheetARecordHandle, sheetBRecordHandle}};
    const std::array<std::uint32_t, 3> expectedLegacyEntities{{
        sheetAFirst, sheetASecond, sheetBFirst}};
    for (std::size_t index = 0;
         legacyMembershipMatches && index < legacySink.lines.size();
         ++index) {
        const LayoutChainDispatchSink::LineMembership& line =
            legacySink.lines[index];
        legacyMembershipMatches =
            line.layoutName == expectedLegacyLayouts[index]
            && line.layoutHandle == expectedLegacyLayoutHandles[index]
            && line.blockRecordHandle == expectedLegacyRecords[index]
            && line.entityHandle == expectedLegacyEntities[index]
            && line.entityOwnerHandle == DRW::NoHandle
            && line.space == DRW::PaperSpace;
    }
    t.expect(defaultWalked && sheetAWalked && sheetBWalked
                 && legacyMembershipMatches,
             "AC1015 first/last chains preserve exact identities under each supplied paper-space record");
    t.expect(legacyReader.ObjectMap.find(sentinelHandle)
                 != legacyReader.ObjectMap.end(),
             "AC1015 singleton chain stops before its following paper-space sentinel");

    constexpr std::uint32_t insertFirst = 0xD80u;
    constexpr std::uint32_t insertNext = 0xD81u;
    constexpr std::uint32_t insertSentinel = 0xD82u;
    LegacyLayoutFrameWriter insertWriter(&output, &header);
    const bool insertGenerated =
        insertWriter.encodeOwnerlessInsert(insertFirst, DRW::PaperSpace, 0xD90u)
        && insertWriter.encodeOwnerlessLine(insertNext, DRW::PaperSpace)
        && insertWriter.encodeOwnerlessLine(insertSentinel, DRW::PaperSpace);
    t.expect(insertGenerated, "from-scratch AC1015 no-attribute INSERT chain encodes");
    if (insertGenerated) {
        const auto insertBytes = insertWriter.m_buf.data();
        dwgRW insertParent("");
        ModelerDispatchReader insertReader(
            std::unique_ptr<dwgBuffer>(new dwgBuffer(insertBytes.data(), insertBytes.size())),
            &insertParent);
        insertReader.setFormatVersion(DRW::AC1015);
        t.expect(mapFrames(insertReader, insertWriter.objectOffsets()),
                 "AC1015 INSERT chain frames enter the source map");
        DRW_Block_Record insertRecord;
        insertRecord.handle = 0x533u;
        insertRecord.name = "*PAPER_SPACE6";
        DwgBlockOwnershipTestAccess::setLegacyEntityChain(insertRecord, insertFirst, insertNext);
        LayoutChainDispatchSink insertSink;
        insertSink.beginLayout("Insert sheet", 0x707u, insertRecord.handle);
        dwgBuffer insertStream(insertBytes.data(), insertBytes.size());
        const bool walked = insertReader.walkBlockRecordEntities(
            &insertRecord, &insertStream, insertSink, DRW::NoHandle, insertRecord.handle);
        t.expect(walked && insertSink.inserts.size() == 1u
                     && insertSink.inserts[0].entity.handle == insertFirst
                     && insertSink.lines.size() == 1u
                     && insertSink.lines[0].entityHandle == insertNext
                     && insertReader.entityParseFailures() == 0u
                     && insertReader.entityFailures().empty()
                     && insertReader.ObjectMap.find(insertSentinel) != insertReader.ObjectMap.end(),
                 "AC1015 INSERT without attributes preserves the implicit following entity link");
    }

    constexpr std::uint32_t cycleFirst = 0xC10u;
    constexpr std::uint32_t cycleSecond = 0xC11u;
    constexpr std::uint32_t cycleSentinel = 0xC12u;
    LegacyLayoutFrameWriter cycleWriter(&output, &header);
    const bool cycleGenerated =
        cycleWriter.encodeOwnerlessLineWithExplicitLinks(
            cycleFirst, DRW::PaperSpace, cycleSecond, cycleSecond)
        && cycleWriter.encodeOwnerlessLineWithExplicitLinks(
            cycleSecond, DRW::PaperSpace, cycleFirst, cycleFirst)
        && cycleWriter.encodeOwnerlessLine(cycleSentinel, DRW::PaperSpace);
    t.expect(cycleGenerated,
             "from-scratch AC1015 frames encode explicit relative links that form a two-entity cycle");
    if (cycleGenerated) {
        const std::vector<std::uint8_t> cycleBytes = cycleWriter.m_buf.data();
        dwgRW cycleParent("");
        ModelerDispatchReader cycleReader(
            std::unique_ptr<dwgBuffer>(new dwgBuffer(cycleBytes.data(),
                                                     cycleBytes.size())),
            &cycleParent);
        cycleReader.setFormatVersion(DRW::AC1015);
        t.expect(mapFrames(cycleReader, cycleWriter.objectOffsets()),
                 "AC1015 cycle reader receives generated entity offsets");

        DRW_Block_Record cycleRecord;
        cycleRecord.handle = 0x531u;
        cycleRecord.name = "*PAPER_SPACE3";
        DwgBlockOwnershipTestAccess::setLegacyEntityChain(
            cycleRecord, cycleFirst, cycleSentinel);
        LayoutChainDispatchSink cycleSink;
        cycleSink.beginLayout("Cyclic sheet", 0x704u, cycleRecord.handle);
        dwgBuffer cycleStream(cycleBytes.data(), cycleBytes.size());
        const bool cycleWalked = cycleReader.walkBlockRecordEntities(
            &cycleRecord, &cycleStream, cycleSink, DRW::NoHandle,
            cycleRecord.handle);
        const bool exactCyclePrefix = cycleSink.lines.size() == 2u
            && cycleSink.lines[0].entityHandle == cycleFirst
            && cycleSink.lines[1].entityHandle == cycleSecond
            && cycleSink.lines[0].layoutName == "Cyclic sheet"
            && cycleSink.lines[1].layoutName == "Cyclic sheet"
            && cycleReader.m_entityParseFailures == 1u;
        t.expect(!cycleWalked && exactCyclePrefix,
                 "AC1015 explicit-link cycle terminates after each reachable entity and reports one bounded chain failure");
        const auto& cycleFailures = cycleReader.entityFailures();
        t.expect(cycleFailures.size() == 1u
                     && cycleFailures[0].handle == cycleFirst
                     && cycleFailures[0].blockRecordHandle == cycleRecord.handle
                     && cycleFailures[0].phase == dwgReader::DwgEntityFailurePhase::BlockFinalize,
                 "AC1015 cycle failure identifies the repeated handle and owning block");
        t.expect(cycleReader.ObjectMap.find(cycleSentinel)
                     != cycleReader.ObjectMap.end(),
                 "AC1015 explicit-link cycle leaves the following paper-space sentinel untouched");
    }

    testLegacyLayoutBlockChainIntegration(t, output, header, mapFrames);

    ProxyEntityDispatchFrameWriter<dwgWriter27> modernWriter(&output,
                                                              &header);
    const bool modernGenerated =
        modernWriter.encodeLine(sheetAFirst, sheetARecordHandle)
        && modernWriter.encodeLine(sheetASecond, sheetARecordHandle)
        && modernWriter.encodeLine(sheetBFirst, sheetBRecordHandle)
        && modernWriter.encodeLine(sentinelHandle, DRW::NoHandle);
    t.expect(modernGenerated,
             "from-scratch AC1027 explicit-owner control frames are generated");
    if (!modernGenerated)
        return;

    const std::vector<std::uint8_t> modernBytes = modernWriter.m_buf.data();
    dwgRW modernParent("");
    ModelerDispatchReader modernReader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(modernBytes.data(),
                                                 modernBytes.size())),
        &modernParent);
    modernReader.setFormatVersion(DRW::AC1027);
    t.expect(mapFrames(modernReader, modernWriter.objectOffsets()),
             "AC1027 control reader receives the exact generated frame offsets");

    DRW_Block_Record modernDefaultRecord;
    modernDefaultRecord.handle = defaultRecordHandle;
    modernDefaultRecord.name = "*PAPER_SPACE";
    modernDefaultRecord.layoutHandle = defaultLayoutHandle;
    DRW_Block_Record modernSheetARecord;
    modernSheetARecord.handle = sheetARecordHandle;
    modernSheetARecord.name = "*PAPER_SPACE0";
    modernSheetARecord.layoutHandle = sheetALayoutHandle;
    DwgBlockOwnershipTestAccess::setEntityHandles(
        modernSheetARecord, {sheetAFirst, sheetASecond});
    DRW_Block_Record modernSheetBRecord;
    modernSheetBRecord.handle = sheetBRecordHandle;
    modernSheetBRecord.name = "*PAPER_SPACE1";
    modernSheetBRecord.layoutHandle = sheetBLayoutHandle;
    DwgBlockOwnershipTestAccess::setEntityHandles(
        modernSheetBRecord, {sheetBFirst});

    LayoutChainDispatchSink modernSink;
    dwgBuffer modernStream(modernBytes.data(), modernBytes.size());
    modernSink.beginLayout("Default", defaultLayoutHandle,
                           defaultRecordHandle);
    const bool modernDefaultWalked = modernReader.walkBlockRecordEntities(
        &modernDefaultRecord, &modernStream, modernSink, DRW::NoHandle,
        defaultRecordHandle);
    modernSink.beginLayout("Sheet A", sheetALayoutHandle,
                           sheetARecordHandle);
    const bool modernSheetAWalked = modernReader.walkBlockRecordEntities(
        &modernSheetARecord, &modernStream, modernSink,
        sheetARecordHandle, sheetARecordHandle);
    modernSink.beginLayout("Sheet B", sheetBLayoutHandle,
                           sheetBRecordHandle);
    const bool modernSheetBWalked = modernReader.walkBlockRecordEntities(
        &modernSheetBRecord, &modernStream, modernSink,
        sheetBRecordHandle, sheetBRecordHandle);

    bool modernMembershipMatches = modernSink.lines.size() == 3u;
    for (std::size_t index = 0;
         modernMembershipMatches && index < modernSink.lines.size();
         ++index) {
        const LayoutChainDispatchSink::LineMembership& line =
            modernSink.lines[index];
        modernMembershipMatches =
            line.layoutName == expectedLegacyLayouts[index]
            && line.layoutHandle == expectedLegacyLayoutHandles[index]
            && line.blockRecordHandle == expectedLegacyRecords[index]
            && line.entityHandle == expectedLegacyEntities[index]
            && line.entityOwnerHandle == expectedLegacyRecords[index];
    }
    t.expect(modernDefaultWalked && modernSheetAWalked && modernSheetBWalked
                 && modernMembershipMatches,
             "AC1027 explicit-owner control normalizes to the same layout/entity manifest");
    t.expect(modernReader.ObjectMap.find(sentinelHandle)
                 != modernReader.ObjectMap.end(),
             "AC1027 explicit-owner walk leaves the following unowned sentinel untouched");

    LegacyLayoutFrameWriter missingWriter(&output, &header);
    constexpr std::uint32_t missingFirst = 0xC00u;
    constexpr std::uint32_t missingLast = 0xC02u;
    const bool missingGenerated =
        missingWriter.encodeOwnerlessLine(missingFirst, DRW::PaperSpace)
        && missingWriter.encodeOwnerlessLine(missingLast, DRW::PaperSpace);
    t.expect(missingGenerated,
             "from-scratch AC1015 frames generate a bounded missing-middle chain");
    if (!missingGenerated)
        return;

    const std::vector<std::uint8_t> missingBytes = missingWriter.m_buf.data();
    dwgRW missingParent("");
    ModelerDispatchReader missingReader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(missingBytes.data(),
                                                 missingBytes.size())),
        &missingParent);
    missingReader.setFormatVersion(DRW::AC1015);
    for (const auto& frame : missingWriter.objectOffsets()) {
        if (frame.first == missingFirst || frame.first == missingLast) {
            missingReader.ObjectMap.emplace(
                frame.first, objHandle(0u, frame.first, frame.second));
        }
    }
    DRW_Block_Record missingRecord;
    missingRecord.handle = 0x530u;
    missingRecord.name = "*PAPER_SPACE2";
    DwgBlockOwnershipTestAccess::setLegacyEntityChain(
        missingRecord, missingFirst, missingLast);
    LayoutChainDispatchSink missingSink;
    missingSink.beginLayout("Sheet with gap", 0x703u,
                            missingRecord.handle);
    dwgBuffer missingStream(missingBytes.data(), missingBytes.size());
    const bool missingWalked = missingReader.walkBlockRecordEntities(
        &missingRecord, &missingStream, missingSink, DRW::NoHandle,
        missingRecord.handle);
    t.expect(missingWalked && missingSink.lines.size() == 1u
                 && missingSink.lines.front().entityHandle == missingFirst
                 && missingReader.ObjectMap.find(missingLast)
                        != missingReader.ObjectMap.end(),
             "AC1015 missing-middle chain stops at the gap without rehoming its later sibling");
    const auto& missingFailures = missingReader.entityFailures();
    t.expect(missingReader.entityParseFailures() == 1u
                 && missingFailures.size() == 1u
                 && missingFailures[0].handle == missingFirst + 1u
                 && missingFailures[0].blockRecordHandle == missingRecord.handle
                 && missingFailures[0].phase == dwgReader::DwgEntityFailurePhase::BlockFinalize,
             "AC1015 missing chain link reports the absent handle and owning block");
    DRW_Block_Record recoveryRecord;
    recoveryRecord.handle = 0x532u;
    recoveryRecord.name = "*PAPER_SPACE5";
    DwgBlockOwnershipTestAccess::setLegacyEntityChain(
        recoveryRecord, missingLast, missingLast);
    LayoutChainDispatchSink recoverySink;
    recoverySink.beginLayout("Following sheet", 0x706u, recoveryRecord.handle);
    const bool recovered = missingReader.walkBlockRecordEntities(
        &recoveryRecord, &missingStream, recoverySink, DRW::NoHandle,
        recoveryRecord.handle);
    t.expect(recovered && recoverySink.lines.size() == 1u
                 && recoverySink.lines.front().entityHandle == missingLast
                 && missingReader.entityParseFailures() == 1u
                 && missingReader.entityFailures().size() == 1u,
             "AC1015 following valid block remains readable on the same reader after a missing link");

    // A missing first handle needs the same attribution on every reader that
    // uses the legacy first/last chain, including R13 and R14.
    for (const DRW::Version legacyVersion : {DRW::AC1012, DRW::AC1014, DRW::AC1015}) {
        std::vector<std::uint8_t> emptySource(1u, 0u);
        dwgRW parent("");
        ModelerDispatchReader reader(
            std::unique_ptr<dwgBuffer>(new dwgBuffer(emptySource.data(), emptySource.size())),
            &parent);
        reader.setFormatVersion(legacyVersion);
        DRW_Block_Record record;
        record.handle = 0x610u;
        record.name = "*PAPER_SPACE4";
        DwgBlockOwnershipTestAccess::setLegacyEntityChain(record, 0x611u, 0x612u);
        LayoutChainDispatchSink sink;
        sink.beginLayout("Missing first", 0x705u, record.handle);
        dwgBuffer stream(emptySource.data(), emptySource.size());
        const bool walked = reader.walkBlockRecordEntities(
            &record, &stream, sink, DRW::NoHandle, record.handle);
        const auto& diagnostics = reader.entityFailures();
        t.expect(walked && sink.lines.empty() && reader.entityParseFailures() == 1u
                     && diagnostics.size() == 1u && diagnostics[0].handle == 0x611u
                     && diagnostics[0].blockRecordHandle == record.handle
                     && diagnostics[0].phase == dwgReader::DwgEntityFailurePhase::BlockFinalize,
                 "R13/R14/R2000 missing first link remains a soft failure with block-scoped attribution");
    }
}
}
