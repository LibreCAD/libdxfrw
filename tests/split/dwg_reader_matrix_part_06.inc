#line 11761 "tests/dwg_reader_matrix_tests.cpp"
namespace {
bool resealR2007TestMapHeader(std::vector<std::uint8_t>& file,
                              R2007TestMapHeader& header) {
    constexpr std::size_t fileHeaderOffset = 0x80u;
    constexpr std::size_t encodedHeaderSize = 0x2fdu;
    constexpr std::size_t decodedHeaderSize = 3u * 239u;
    constexpr std::size_t headerDataOffset = 32u;
    if (header.data.size() != 0x110u
        || header.decodedRs.size() != decodedHeaderSize
        || file.size() < fileHeaderOffset + encodedHeaderSize)
        return false;

    if (!writeR2007TestU64(header.data, 264u, 0u))
        return false;
    const std::uint64_t headerCrc = dwgUtil::crc64Normal(
        dwgUtil::updateSeed2(0u, header.data.size()), header.data.data(),
        header.data.size());
    if (!writeR2007TestU64(header.data, 264u, headerCrc))
        return false;
    std::copy(header.data.begin(), header.data.end(),
              header.decodedRs.begin()
                  + static_cast<std::ptrdiff_t>(headerDataOffset));
    const std::uint64_t payloadCrc = dwgUtil::crc64Normal(
        dwgUtil::updateSeed2(0u, header.data.size()), header.data.data(),
        header.data.size());
    if (!writeR2007TestU64(header.decodedRs, 16u, payloadCrc))
        return false;

    std::vector<std::uint8_t> encoded(encodedHeaderSize, 0u);
    if (!dwgRSCodec::encode239I(header.decodedRs.data(), encoded.data(), 3u))
        return false;
    std::copy(encoded.begin(), encoded.end(),
              file.begin() + static_cast<std::ptrdiff_t>(fileHeaderOffset));
    return true;
}

bool encodeR2007TestSystemPagePayload(
    std::vector<std::uint8_t>& file, const dwgPageInfo& page,
    std::uint64_t compressedSize, std::uint64_t correctionFactor,
    const std::vector<std::uint8_t>& payload) {
    if (payload.empty() || compressedSize != payload.size()
        || page.address > file.size() || page.size > file.size() - page.address)
        return false;
    std::uint64_t alignedSize = 0u;
    std::uint64_t repeatedDataSize = 0u;
    std::uint64_t scaledSize = 0u;
    std::uint64_t chunkNumerator = 0u;
    if (!dwgSafety::alignUp8(payload.size(), alignedSize)
        || !dwgSafety::multiply(alignedSize, correctionFactor,
                                repeatedDataSize)
        || !dwgSafety::add(repeatedDataSize, 238u, chunkNumerator))
        return false;
    scaledSize = chunkNumerator / 239u;
    if (scaledSize == 0u
        || scaledSize > std::numeric_limits<std::uint32_t>::max())
        return false;
    std::uint64_t encodedSize = 0u;
    std::uint64_t rsInputSize = 0u;
    if (!dwgSafety::multiply(scaledSize, 255u, encodedSize)
        || !dwgSafety::multiply(scaledSize, 239u, rsInputSize)
        || encodedSize > page.size
        || rsInputSize > std::numeric_limits<std::size_t>::max())
        return false;

    std::vector<std::uint8_t> alignedPayload(
        static_cast<std::size_t>(alignedSize), 0u);
    std::copy(payload.begin(), payload.end(), alignedPayload.begin());
    std::vector<std::uint8_t> rsInput(static_cast<std::size_t>(rsInputSize), 0u);
    for (std::uint64_t offset = 0u; offset < repeatedDataSize;
         offset += alignedSize) {
        std::copy(alignedPayload.begin(), alignedPayload.end(),
                  rsInput.begin() + static_cast<std::ptrdiff_t>(offset));
    }
    std::vector<std::uint8_t> encoded(static_cast<std::size_t>(encodedSize), 0u);
    if (!dwgRSCodec::encode239I(
            rsInput.data(), encoded.data(),
            static_cast<std::uint32_t>(scaledSize)))
        return false;
    std::copy(encoded.begin(), encoded.end(),
              file.begin() + static_cast<std::ptrdiff_t>(page.address));
    return true;
}

struct R2007SectionExtentMutation {
    std::uint64_t pageId{0u};
    std::uint64_t sectionSize{0u};
    std::uint64_t pageOffset{0u};
    std::uint64_t invalidUncompressedSize{0u};
};

// Inspect the actual emitted section-map bytes, not the writer's snapshot.
// ODA 5.2 defines UTF-16 name termination, capacities, and AppInfo encoding.
bool hasTerminatedR2007SectionNames(std::vector<std::uint8_t>& file) {
    R2007TestMapHeader header;
    if (!decodeR2007TestMapHeader(file, header)
        || header.fileSize != file.size())
        return false;
    R21DataPageDecodeProbe decoder(file);
    std::vector<std::uint8_t> pageMapData;
    std::uint64_t pageMapAddress = 0u;
    if (!dwgSafety::add(0x480u, header.pageMapOffset, pageMapAddress)
        || !decoder.decodePageMapSystemPage(
            header.pageMapCompressedSize, header.pageMapUncompressedSize,
            header.pageMapCorrectionFactor, pageMapAddress,
            dwgUtil::decodeCrcSeed(header.pageMapCrcSeedEncoded),
            header.pageMapCrcCompressed, header.pageMapCrcUncompressed,
            pageMapData))
        return false;
    std::unordered_map<std::uint64_t, dwgPageInfo> pageMap;
    if (!decoder.parsePageMapEntries(pageMapData.data(), pageMapData.size(),
            header.pageMapCount, header.pageMapMaxId, header.fileSize, pageMap))
        return false;
    const auto mapPage = pageMap.find(header.sectionMapId);
    if (mapPage == pageMap.end())
        return false;
    std::vector<std::uint8_t> sectionMap;
    if (!decoder.decodePageMapSystemPage(
            header.sectionMapCompressedSize, header.sectionMapUncompressedSize,
            header.sectionMapCorrectionFactor, mapPage->second.address,
            dwgUtil::decodeCrcSeed(header.sectionMapCrcSeedEncoded),
            header.sectionMapCrcCompressed, header.sectionMapCrcUncompressed,
            sectionMap, DwgIntegrityPhase::SectionMap))
        return false;
    std::size_t offset = 0u;
    std::size_t named = 0u;
    std::unordered_map<std::string, std::uint64_t> expectedCaps{
        {"AcDb:AppInfo", 0x300u}, {"AcDb:RevHistory", 0x1000u},
        {"AcDb:AcDbObjects", 0xf800u}, {"AcDb:ObjFreeSpace", 0xf800u},
        {"AcDb:Template", 0x400u}, {"AcDb:Handles", 0xf800u},
        {"AcDb:Classes", 0xf800u}, {"AcDb:AuxHeader", 0x800u},
        {"AcDb:Header", 0x800u}};
    while (offset <= sectionMap.size() && sectionMap.size() - offset >= 64u) {
        std::uint64_t nameBytes = 0u;
        std::uint64_t pageCount = 0u;
        if (!readR2007TestU64(sectionMap, offset + 32u, nameBytes)
            || !readR2007TestU64(sectionMap, offset + 56u, pageCount)
            || nameBytes > sectionMap.size() - offset - 64u)
            return false;
        if (nameBytes == 0u)
            return named != 0u && pageCount == 0u
                && expectedCaps.empty() && offset + 64u == sectionMap.size();
        if (nameBytes < 4u || (nameBytes & 1u) != 0u)
            return false;
        const std::size_t nameStart = offset + 64u;
        const std::size_t nameEnd = nameStart + static_cast<std::size_t>(nameBytes);
        if (sectionMap[nameEnd - 2u] != 0u || sectionMap[nameEnd - 1u] != 0u)
            return false;
        std::string name;
        for (std::size_t i = nameStart; i < nameEnd - 2u; i += 2u) {
            if (sectionMap[i] == 0u && sectionMap[i + 1u] == 0u)
                return false;
            if (sectionMap[i + 1u] != 0u)
                return false;
            name.push_back(static_cast<char>(sectionMap[i]));
        }
        std::uint64_t pagesSize = 0u;
        if (!dwgSafety::multiply(pageCount, 56u, pagesSize)
            || pagesSize > sectionMap.size() - nameEnd)
            return false;
        const auto expected = expectedCaps.find(name);
        if (expected != expectedCaps.end()) {
            std::uint64_t capacity = 0u;
            std::uint64_t encoding = 0u;
            if (!readR2007TestU64(sectionMap, offset + 8u, capacity)
                || !readR2007TestU64(sectionMap, offset + 48u, encoding)
                || capacity != expected->second || pageCount == 0u
                || encoding != (name == "AcDb:AppInfo" ? 1u : 4u))
                return false;
            if (name == "AcDb:AppInfo") {
                std::uint64_t uncompressed = 0u;
                std::uint64_t compressed = 0u;
                std::uint64_t pageId = 0u;
                if (pageCount != 1u
                    || file.size() < 0x30u
                    || !readR2007TestU64(sectionMap, nameEnd + 16u, pageId)
                    || !readR2007TestU64(sectionMap, nameEnd + 24u, uncompressed)
                    || !readR2007TestU64(sectionMap, nameEnd + 32u, compressed)
                    || compressed != uncompressed)
                    return false;
                const auto page = pageMap.find(pageId);
                const std::uint32_t locator = static_cast<std::uint32_t>(file[0x2cu])
                    | (static_cast<std::uint32_t>(file[0x2du]) << 8u)
                    | (static_cast<std::uint32_t>(file[0x2eu]) << 16u)
                    | (static_cast<std::uint32_t>(file[0x2fu]) << 24u);
                if (page == pageMap.end() || locator != page->second.address)
                    return false;
            }
            expectedCaps.erase(expected);
        }
        offset = nameEnd + static_cast<std::size_t>(pagesSize);
        ++named;
    }
    return false;
}

bool makeOutOfRangeR2007SectionPageExtent(
    std::vector<std::uint8_t>& file, R2007SectionExtentMutation& mutation) {
    constexpr std::uint64_t pageMapBaseOffset = 0x480u;
    R2007TestMapHeader header;
    if (!decodeR2007TestMapHeader(file, header)
        || header.fileSize != file.size())
        return false;
    R21DataPageDecodeProbe decoder(file);
    std::vector<std::uint8_t> pageMapData;
    std::uint64_t pageMapAddress = 0u;
    if (!dwgSafety::add(pageMapBaseOffset, header.pageMapOffset,
                        pageMapAddress)
        || !decoder.decodePageMapSystemPage(
            header.pageMapCompressedSize, header.pageMapUncompressedSize,
            header.pageMapCorrectionFactor, pageMapAddress,
            dwgUtil::decodeCrcSeed(header.pageMapCrcSeedEncoded),
            header.pageMapCrcCompressed, header.pageMapCrcUncompressed,
            pageMapData))
        return false;

    std::unordered_map<std::uint64_t, dwgPageInfo> pageMap;
    if (!decoder.parsePageMapEntries(
            pageMapData.data(), pageMapData.size(), header.pageMapCount,
            header.pageMapMaxId, header.fileSize, pageMap))
        return false;
    const auto sectionMapPage = pageMap.find(header.sectionMapId);
    if (sectionMapPage == pageMap.end())
        return false;

    std::vector<std::uint8_t> sectionMapData;
    if (!decoder.decodePageMapSystemPage(
            header.sectionMapCompressedSize,
            header.sectionMapUncompressedSize,
            header.sectionMapCorrectionFactor, sectionMapPage->second.address,
            dwgUtil::decodeCrcSeed(header.sectionMapCrcSeedEncoded),
            header.sectionMapCrcCompressed,
            header.sectionMapCrcUncompressed, sectionMapData,
            DwgIntegrityPhase::SectionMap))
        return false;

    std::size_t descriptorOffset = 0u;
    bool mutated = false;
    while (descriptorOffset <= sectionMapData.size()
           && sectionMapData.size() - descriptorOffset >= 64u) {
        const auto* record = sectionMapData.data() + descriptorOffset;
        if (std::all_of(record, record + 64u,
                        [](std::uint8_t byte) { return byte == 0u; }))
            break;
        std::uint64_t dataSize = 0u;
        std::uint64_t nameLength = 0u;
        std::uint64_t pageCount = 0u;
        if (!readR2007TestU64(sectionMapData, descriptorOffset, dataSize)
            || !readR2007TestU64(sectionMapData, descriptorOffset + 32u,
                                 nameLength)
            || !readR2007TestU64(sectionMapData, descriptorOffset + 56u,
                                 pageCount)
            || nameLength > sectionMapData.size() - descriptorOffset - 64u)
            return false;
        const std::uint64_t pageRecordsOffset = descriptorOffset + 64u
            + nameLength;
        std::uint64_t pageRecordsSize = 0u;
        if (!dwgSafety::multiply(pageCount, 56u, pageRecordsSize)
            || pageRecordsOffset > sectionMapData.size()
            || pageRecordsSize > sectionMapData.size() - pageRecordsOffset)
            return false;
        for (std::uint64_t pageIndex = 0u;
             pageIndex < pageCount && !mutated; ++pageIndex) {
            const std::uint64_t pageRecordOffset = pageRecordsOffset
                + pageIndex * 56u;
            std::uint64_t pageOffset = 0u;
            std::uint64_t pageId = 0u;
            if (!readR2007TestU64(sectionMapData,
                                 static_cast<std::size_t>(pageRecordOffset),
                                 pageOffset)
                || !readR2007TestU64(
                    sectionMapData,
                    static_cast<std::size_t>(pageRecordOffset + 16u), pageId)
                || pageOffset >= dataSize || dataSize == 0u)
                continue;
            const std::uint64_t invalidSize = dataSize - pageOffset + 1u;
            if (!writeR2007TestU64(
                    sectionMapData,
                    static_cast<std::size_t>(pageRecordOffset + 24u),
                    invalidSize))
                return false;
            mutation = {pageId, dataSize, pageOffset, invalidSize};
            mutated = true;
        }
        descriptorOffset = static_cast<std::size_t>(
            pageRecordsOffset + pageRecordsSize);
    }
    if (!mutated)
        return false;

    const std::uint64_t sectionMapCrc = dwgUtil::crc64Mirrored(
        dwgUtil::updateSeed1(
            dwgUtil::decodeCrcSeed(header.sectionMapCrcSeedEncoded),
            sectionMapData.size()),
        sectionMapData.data(), sectionMapData.size());
    if (!writeR2007TestU64(header.data, 168u, sectionMapCrc)
        || !writeR2007TestU64(header.data, 208u, sectionMapCrc)
        || !encodeR2007TestSystemPagePayload(
            file, sectionMapPage->second,
            header.sectionMapCompressedSize,
            header.sectionMapCorrectionFactor, sectionMapData))
        return false;
    return resealR2007TestMapHeader(file, header);
}

void testR2007SectionMapPageExtent(TestContext& t) {
    std::stringbuf streamBuffer(std::ios::out | std::ios::binary);
    std::ofstream output;
    static_cast<std::ostream&>(output).rdbuf(&streamBuffer);
    DRW_Header header;
    header.addInt("$MEASUREMENT", 1, 70);
    DRW_Line line;
    line.basePoint = {2, 3, 5};
    line.secPoint = {7, 11, 13};
    dwgWriter21 writer(&output, &header);
    const bool generated = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects()
        && writer.encodeEntity(&line) && writer.emitDeferredBlockControl()
        && writer.finalizeHeaderHandseed() && writer.writeDwgHandles()
        && writer.writeSecondHeader() && writer.finalize();
    t.expect(generated,
             "complete AC1021 section-map witness is generated in memory");
    if (!generated)
        return;

    const std::string encoded = streamBuffer.str();
    std::vector<std::uint8_t> valid(encoded.begin(), encoded.end());
    t.expect(hasTerminatedR2007SectionNames(valid),
             "AC1021 physical section map has terminated names and specified capacities/encoding");
    {
        // VBA is an allowed locally generated raw section placed before
        // AppInfo. Its addition moves AppInfo, so the locator must follow
        // the actual page map instead of using a hardcoded address.
        std::stringbuf shiftedBuffer(std::ios::out | std::ios::binary);
        std::ofstream shiftedOutput;
        static_cast<std::ostream&>(shiftedOutput).rdbuf(&shiftedBuffer);
        DRW_Header shiftedHeader;
        dwgWriter21 shiftedWriter(&shiftedOutput, &shiftedHeader);
        DRW_RawDwgSection extra;
        extra.m_name = "AcDb:VBAProject";
        extra.m_version = DRW::AC1021;
        extra.m_encoding = 4u;
        extra.m_data = {1u, 2u, 3u, 4u};
        const bool shifted = shiftedWriter.prepareDwgClassManifest()
            && shiftedWriter.writeFileHeaderStub() && shiftedWriter.writeDwgHeader()
            && shiftedWriter.writeDwgClasses() && shiftedWriter.writeDwgObjects()
            && shiftedWriter.addRawDwgSection(extra)
            && shiftedWriter.emitDeferredBlockControl()
            && shiftedWriter.finalizeHeaderHandseed() && shiftedWriter.writeDwgHandles()
            && shiftedWriter.writeSecondHeader() && shiftedWriter.finalize();
        const std::string shiftedBytes = shiftedBuffer.str();
        std::vector<std::uint8_t> shiftedFile(shiftedBytes.begin(), shiftedBytes.end());
        const auto appInfoLocator = [](const std::vector<std::uint8_t>& file) {
            return static_cast<std::uint32_t>(file[0x2cu])
                | (static_cast<std::uint32_t>(file[0x2du]) << 8u)
                | (static_cast<std::uint32_t>(file[0x2eu]) << 16u)
                | (static_cast<std::uint32_t>(file[0x2fu]) << 24u);
        };
        t.expect(shifted && shiftedFile.size() >= 0x30u
                     && hasTerminatedR2007SectionNames(shiftedFile)
                     && appInfoLocator(shiftedFile) > appInfoLocator(valid),
                 "AC1021 AppInfo locator follows a shifted physical page");
    }
    R21DataPageDecodeProbe validReader(valid);
    t.expect(validReader.readSections(),
             "generated AC1021 witness has a valid file header and section map");

    std::vector<std::uint8_t> invalid = valid;
    R2007SectionExtentMutation mutation;
    const bool changed = makeOutOfRangeR2007SectionPageExtent(invalid, mutation);
    t.expect(changed && mutation.invalidUncompressedSize
                 > mutation.sectionSize - mutation.pageOffset,
             "generated AC1021 section-map page extent crosses its declared section size");
    if (!changed)
        return;
    const std::vector<std::uint8_t> publicInvalid = invalid;

    R21DataPageDecodeProbe reader(invalid);
    const bool rejected = !reader.readSections();
    const bool exactFailure = std::any_of(
        reader.diagnostics().begin(), reader.diagnostics().end(),
        [&mutation](const DwgIntegrityDiagnostic& diagnostic) {
            return diagnostic.phase == DwgIntegrityPhase::SectionMap
                && diagnostic.kind == DwgIntegrityCheckKind::PageRange
                && diagnostic.severity == DwgIntegritySeverity::Error
                && diagnostic.hasPageId
                && diagnostic.pageId == mutation.pageId;
        });
    const bool noChecksumFailure = std::none_of(
        reader.diagnostics().begin(), reader.diagnostics().end(),
        [](const DwgIntegrityDiagnostic& diagnostic) {
            return diagnostic.kind == DwgIntegrityCheckKind::FileHeaderCrc
                || diagnostic.kind == DwgIntegrityCheckKind::SystemPageCrc
                || diagnostic.kind
                    == DwgIntegrityCheckKind::SystemPageUncompressedCrc;
        });
    t.expect(rejected && exactFailure && noChecksumFailure
                 && reader.knownSections() == 0u
                 && reader.unknownSections() == 0u,
             "out-of-range AC1021 section-map page is rejected before publishing descriptors with valid enclosing CRCs");
    std::copy(valid.begin(), valid.end(), invalid.begin());
    t.expect(reader.readSections() && reader.knownSections() > 0u
                 && reader.unknownSections() == 0u,
             "same AC1021 reader recovers after the original section map is restored");

    SectionMapSink sink;
    dwgRW publicReader("");
    const bool publicRejected = !publicReader.readBuffer(
        publicInvalid.data(), publicInvalid.size(), &sink, false);
    t.expect(publicRejected && sink.headers == 0u && sink.lines == 0u,
             "public AC1021 read refuses an out-of-range section page without callbacks");
    t.expect(publicReader.readBuffer(valid.data(), valid.size(), &sink, false)
                 && sink.headers == 1u && sink.lines == 1u
                 && sink.end.x == 7 && sink.end.y == 11 && sink.end.z == 13,
             "same public AC1021 reader accepts the corrected map and publishes the generated LINE");
}

template<class Writer>
std::vector<std::uint8_t> makeGeneratedAuxHeaderFile() {
    std::stringbuf streamBuffer(std::ios::out | std::ios::binary);
    std::ofstream output;
    static_cast<std::ostream&>(output).rdbuf(&streamBuffer);
    DRW_Header header;
    header.addInt("$MEASUREMENT", 1, 70);
    DRW_Line line;
    line.basePoint = {2, 3, 5};
    line.secPoint = {7, 11, 13};
    Writer writer(&output, &header);
    const bool generated = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects()
        && writer.encodeEntity(&line) && writer.emitDeferredBlockControl()
        && writer.finalizeHeaderHandseed() && writer.writeDwgHandles()
        && writer.writeSecondHeader() && writer.finalize();
    if (!generated)
        return {};
    const std::string encoded = streamBuffer.str();
    return std::vector<std::uint8_t>(encoded.begin(), encoded.end());
}

void testR2018AuxHeaderTrailer(TestContext& t) {
    std::vector<std::uint8_t> ac1027File =
        makeGeneratedAuxHeaderFile<dwgWriter27>();
    std::vector<std::uint8_t> ac1032File =
        makeGeneratedAuxHeaderFile<dwgWriter32>();
    t.expect(!ac1027File.empty() && !ac1032File.empty(),
             "AC1027 and AC1032 AuxHeader witnesses are generated in memory");
    if (ac1027File.empty() || ac1032File.empty())
        return;

    AuxHeaderSectionProbe<dwgReader27> ac1027Reader(ac1027File,
                                                     DRW::AC1027);
    AuxHeaderSectionProbe<dwgReader32> ac1032Reader(ac1032File,
                                                     DRW::AC1032);
    std::vector<std::uint8_t> ac1027AuxHeader;
    std::vector<std::uint8_t> ac1032AuxHeader;
    const bool ac1027Decoded = ac1027Reader.decode(ac1027AuxHeader);
    const bool ac1032Decoded = ac1032Reader.decode(ac1032AuxHeader);
    t.expect(ac1027Decoded && ac1032Decoded,
             "AC1027 and AC1032 generated AuxHeader sections decode through their versioned readers");
    if (!ac1027Decoded || !ac1032Decoded)
        return;

    const bool versionCodesMatch = ac1027AuxHeader.size() >= 5u
        && ac1032AuxHeader.size() >= 5u
        && ac1027AuxHeader[0] == 0xffu && ac1027AuxHeader[1] == 0x77u
        && ac1027AuxHeader[2] == 0x01u
        && ac1027AuxHeader[3] == 31u && ac1027AuxHeader[4] == 0u
        && ac1032AuxHeader[0] == 0xffu && ac1032AuxHeader[1] == 0x77u
        && ac1032AuxHeader[2] == 0x01u
        && ac1032AuxHeader[3] == 33u && ac1032AuxHeader[4] == 0u;
    t.expect(versionCodesMatch,
             "AuxHeader version words match ODA AC1027=31 and AC1032=33");

    const bool trailerMatches = ac1032AuxHeader.size()
            == ac1027AuxHeader.size() + 6u
        && std::all_of(ac1032AuxHeader.end() - 6,
                       ac1032AuxHeader.end(),
                       [](std::uint8_t value) { return value == 0u; });
    t.expect(trailerMatches,
             "R2018 AuxHeader appends exactly three zero int16 values after the AC1027 payload");
}

bool checkR2004TerminatedSystemPage(
        const std::vector<std::uint8_t>& file, std::size_t address,
        std::uint32_t expectedType, std::vector<std::uint8_t>& content,
        bool& oldReaderCompatible) {
    std::uint32_t type = 0u, logicalSize = 0u, compressedSize = 0u;
    std::uint32_t compression = 0u, checksum = 0u;
    if (address > file.size() || file.size() - address < 20u
        || !readLe32(file, address, type) || !readLe32(file, address + 4u, logicalSize)
        || !readLe32(file, address + 8u, compressedSize)
        || !readLe32(file, address + 12u, compression)
        || !readLe32(file, address + 16u, checksum)
        || type != expectedType || compression != 2u || logicalSize == 0u
        || logicalSize > dwgSafety::MaxBufferSize
        || compressedSize < 3u || compressedSize > file.size() - address - 20u
        || file[address + 20u + compressedSize - 1u] != 0x11u)
        return false;
    std::array<std::uint8_t, 20> header{};
    std::copy_n(file.begin() + static_cast<std::ptrdiff_t>(address), 20u,
                header.begin());
    std::fill(header.begin() + 16, header.end(), 0u);
    const auto seed = r2004PageChecksumReference(0u, header.data(), header.size());
    const auto actual = r2004PageChecksumReference(
        seed, file.data() + address + 20u, compressedSize);
    if (checksum != actual)
        return false;
    content.assign(logicalSize, 0u);
    dwgCompressor decoder;
    if (!decoder.decompress18(file.data() + address + 20u, content.data(),
                              compressedSize, logicalSize)
        || decoder.decompressedBytes() != logicalSize)
        return false;
    std::vector<std::uint8_t> restored(logicalSize, 0u);
    dwgCompressor oldReader;
    oldReaderCompatible = oldReader.decompress18(
        file.data() + address + 20u, restored.data(), compressedSize - 1u, logicalSize)
        && oldReader.decompressedBytes() == logicalSize && restored == content;
    return true;
}

template<class Writer>
void testR2004SystemTerminatorsForVersion(TestContext& t, const char* label) {
    std::stringbuf output(std::ios::out | std::ios::binary);
    std::ofstream stream;
    static_cast<std::ostream&>(stream).rdbuf(&output);
    DRW_Header header;
    Writer writer(&stream, &header);
    const bool generated = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects()
        && writer.emitDeferredBlockControl() && writer.finalizeHeaderHandseed()
        && writer.writeDwgHandles() && writer.writeSecondHeader() && writer.finalize();
    t.expect(generated, std::string(label) + " system-page witness generated");
    if (!generated) return;
    const std::string raw = output.str();
    const std::vector<std::uint8_t> file(raw.begin(), raw.end());
    if (file.size() < 0x100u) {
        t.expect(false, std::string(label) + " file-header bounds");
        return;
    }
    std::array<std::uint8_t, 0x6c> variableHeader{};
    for (std::size_t i = 0; i < variableHeader.size(); ++i)
        variableHeader[i] = file[0x80u + i] ^ static_cast<std::uint8_t>(DRW_magicNum18[i]);
    const auto read32 = [&variableHeader](std::size_t offset) {
        return static_cast<std::uint32_t>(variableHeader[offset])
            | (static_cast<std::uint32_t>(variableHeader[offset + 1u]) << 8u)
            | (static_cast<std::uint32_t>(variableHeader[offset + 2u]) << 16u)
            | (static_cast<std::uint32_t>(variableHeader[offset + 3u]) << 24u);
    };
    const std::uint64_t pageMapAddress = 0x100u + read32(0x54u)
        + (static_cast<std::uint64_t>(read32(0x58u)) << 32u);
    const std::uint32_t pageMapId = read32(0x50u);
    const std::uint32_t sectionMapId = read32(0x5cu);
    std::uint32_t physicalCompressedSize = 0u;
    if (pageMapAddress > file.size() || file.size() - pageMapAddress < 20u
        || !readLe32(file, static_cast<std::size_t>(pageMapAddress) + 8u,
                     physicalCompressedSize)) {
        t.expect(false, std::string(label) + " page-map header bounded");
        return;
    }
    std::vector<std::uint8_t> pageMap;
    bool oldReader = false;
    const bool pageMapValid = checkR2004TerminatedSystemPage(
        file, static_cast<std::size_t>(pageMapAddress), 0x41630e3bu,
        pageMap, oldReader);
    t.expect(pageMapValid, std::string(label) + " physical page map terminator, checksum and decode");
    t.expect(oldReader, std::string(label) + " page map legacy stream tolerance");
    std::vector<std::uint8_t> clipped(file.begin(), file.begin()
        + static_cast<std::ptrdiff_t>(pageMapAddress + 20u + physicalCompressedSize - 1u));
    std::vector<std::uint8_t> ignored;
    bool ignoredOldReader = false;
    t.expect(!checkR2004TerminatedSystemPage(
                 clipped, static_cast<std::size_t>(pageMapAddress), 0x41630e3bu,
                 ignored, ignoredOldReader),
             std::string(label) + " clipped page map rejected by physical bounds");
    if (!pageMapValid || pageMap.size() % 8u != 0u) return;
    std::uint64_t address = 0x100u;
    std::uint64_t sectionMapAddress = 0u;
    bool sawSelf = false;
    for (std::size_t i = 0; i < pageMap.size(); i += 8u) {
        std::uint32_t id = 0u, size = 0u;
        if (!readLe32(pageMap, i, id) || !readLe32(pageMap, i + 4u, size)
            || size > file.size() - address) {
            t.expect(false, std::string(label) + " page-map entries bounded");
            return;
        }
        if (id == pageMapId)
            sawSelf = address == pageMapAddress
                && size == 20u + physicalCompressedSize;
        if (id == sectionMapId)
            sectionMapAddress = address;
        address += size;
    }
    t.expect(sawSelf && sectionMapAddress != 0u,
             std::string(label) + " self-referential page map matches emitted page size");
    if (!sectionMapAddress) return;
    std::vector<std::uint8_t> sectionMap;
    oldReader = false;
    const bool sectionMapValid = checkR2004TerminatedSystemPage(
        file, static_cast<std::size_t>(sectionMapAddress), 0x4163003bu,
        sectionMap, oldReader);
    t.expect(sectionMapValid, std::string(label) + " physical section map terminator, checksum and decode");
    t.expect(oldReader, std::string(label) + " section map legacy stream tolerance");
    std::uint32_t sectionCompressedSize = 0u;
    if (!readLe32(file, static_cast<std::size_t>(sectionMapAddress) + 8u,
                  sectionCompressedSize) || sectionCompressedSize == 0u
        || sectionMapAddress + 20u + sectionCompressedSize > file.size()) {
        t.expect(false, std::string(label) + " section map physical size bounded");
        return;
    }
    clipped.assign(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(
        sectionMapAddress + 20u + sectionCompressedSize - 1u));
    t.expect(!checkR2004TerminatedSystemPage(
                 clipped, static_cast<std::size_t>(sectionMapAddress), 0x4163003bu,
                 ignored, ignoredOldReader),
             std::string(label) + " clipped section map rejected by physical bounds");
}

void testR2004SystemTerminators(TestContext& t) {
    testR2004SystemTerminatorsForVersion<dwgWriter18>(t, "AC1018");
    testR2004SystemTerminatorsForVersion<dwgWriter24>(t, "AC1024");
    testR2004SystemTerminatorsForVersion<dwgWriter27>(t, "AC1027");
    testR2004SystemTerminatorsForVersion<dwgWriter32>(t, "AC1032");
}

void testR2004SectionMapPublication(TestContext& t) {
    std::stringbuf streamBuffer(std::ios::out | std::ios::binary);
    std::ofstream output;
    static_cast<std::ostream&>(output).rdbuf(&streamBuffer);
    DRW_Header header;
    header.addInt("$MEASUREMENT", 1, 70);
    DRW_Line line;
    line.basePoint = {2, 3, 5};
    line.secPoint = {7, 11, 13};
    dwgWriter18 writer(&output, &header);
    const bool generated = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects()
        && writer.encodeEntity(&line) && writer.emitDeferredBlockControl()
        && writer.finalizeHeaderHandseed() && writer.writeDwgHandles()
        && writer.writeSecondHeader() && writer.finalize();
    t.expect(generated, "complete AC1018 section-map witness is generated in memory");
    if (!generated)
        return;

    const auto encoded = streamBuffer.str();
    const std::vector<std::uint8_t> valid(encoded.begin(), encoded.end());

    std::vector<std::uint8_t> overflowingOffset = valid;
    const bool offsetMutated =
        makeOverflowingR2004SectionPageMapOffset(overflowingOffset);
    t.expect(offsetMutated,
             "generated R2004 file header accepts a scratch page-map-offset mutation");
    if (offsetMutated) {
        const std::vector<std::uint8_t> publicOverflowingOffset =
            overflowingOffset;
        dwgRW offsetDiagnosticOwner("");
        SectionMapPublicationProbe offsetProbe(overflowingOffset,
                                                &offsetDiagnosticOwner);
        const bool offsetRejected = !offsetProbe.parse();
        const auto offsetDiagnostics = offsetProbe.diagnostics();
        const bool exactOffsetFailure = std::any_of(
            offsetDiagnostics.begin(), offsetDiagnostics.end(),
            [](const DwgIntegrityDiagnostic& entry) {
                return entry.phase == DwgIntegrityPhase::FileHeader
                    && entry.kind == DwgIntegrityCheckKind::PageRange
                    && entry.severity == DwgIntegritySeverity::Error;
            });
        const bool headerChecksumStayedValid = std::none_of(
            offsetDiagnostics.begin(), offsetDiagnostics.end(),
            [](const DwgIntegrityDiagnostic& entry) {
                return entry.phase == DwgIntegrityPhase::FileHeader
                    && entry.kind == DwgIntegrityCheckKind::FileHeaderCrc;
            });
        t.expect(offsetRejected && exactOffsetFailure
                     && headerChecksumStayedValid
                     && offsetProbe.knownSections() == 0u
                     && offsetProbe.unknownSections() == 0u,
                 "overflowing R2004 section-page-map offset is rejected before descriptor publication with a valid header CRC");
        std::copy(valid.begin(), valid.end(), overflowingOffset.begin());
        t.expect(offsetProbe.parse() && offsetProbe.knownSections() > 0u
                     && offsetProbe.unknownSections() == 0u,
                 "same R2004 reader retries a corrected file after page-map offset overflow refusal");

        SectionMapSink offsetSink;
        dwgRW offsetPublicReader("");
        t.expect(!offsetPublicReader.readBuffer(
                     publicOverflowingOffset.data(),
                     publicOverflowingOffset.size(),
                     &offsetSink, false)
                     && offsetSink.headers == 0u && offsetSink.lines == 0u,
                 "public R2004 read refuses an overflowing page-map offset without publishing callbacks");
        const auto publicOffsetDiagnostics =
            offsetPublicReader.getIntegrityDiagnostics();
        t.expect(std::any_of(
                     publicOffsetDiagnostics.begin(),
                     publicOffsetDiagnostics.end(),
                     [](const DwgIntegrityDiagnostic& entry) {
                         return entry.phase == DwgIntegrityPhase::FileHeader
                             && entry.kind == DwgIntegrityCheckKind::PageRange;
                     }),
                 "public read preserves the file-header page-map overflow diagnostic");
        t.expect(offsetPublicReader.readBuffer(
                     valid.data(), valid.size(), &offsetSink, false)
                     && offsetSink.headers == 1u && offsetSink.lines == 1u,
                 "same public DWG reader accepts a corrected file after page-map offset overflow refusal");
    }

    std::vector<std::uint8_t> invalid = valid;
    t.expect(makeDuplicateUnknownR2004SectionMap(invalid),
             "two generated R2004 descriptors receive an exact duplicate unknown name with a resealed DSM page");
    if (invalid == valid)
        return;
    const std::vector<std::uint8_t> publicInvalid = invalid;

    dwgRW diagnosticOwner("");
    SectionMapPublicationProbe probe(invalid, &diagnosticOwner);
    const bool rejected = !probe.parse();
    const auto diagnostics = probe.diagnostics();
    const bool exactFailure = std::any_of(
        diagnostics.begin(), diagnostics.end(), [](const DwgIntegrityDiagnostic& entry) {
            return entry.phase == DwgIntegrityPhase::SectionMap
                && entry.kind == DwgIntegrityCheckKind::SectionPageReference
                && entry.severity == DwgIntegritySeverity::Error;
        });
    const bool checksumsStayedValid = std::none_of(
        diagnostics.begin(), diagnostics.end(), [](const DwgIntegrityDiagnostic& entry) {
            return (entry.phase == DwgIntegrityPhase::FileHeader
                    && entry.kind == DwgIntegrityCheckKind::FileHeaderCrc)
                || entry.kind == DwgIntegrityCheckKind::SystemPageChecksum;
        });
    t.expect(rejected && exactFailure && checksumsStayedValid,
             "duplicate-name failure reaches the real SectionMap stage after valid envelope and checksums");
    t.expect(probe.knownSections() == 0u && probe.unknownSections() == 0u,
             "failed full-map admission publishes neither standard nor unknown section descriptors");

    std::copy(valid.begin(), valid.end(), invalid.begin());
    t.expect(probe.parse() && probe.knownSections() > 0u
                 && probe.unknownSections() == 0u,
             "the same reader instance retries a corrected full map and publishes the valid descriptors");

    SectionMapSink sink;
    dwgRW publicReader("");
    t.expect(!publicReader.readBuffer(
                 publicInvalid.data(), publicInvalid.size(), &sink, false)
                 && sink.headers == 0u && sink.lines == 0u,
             "public DWG read publishes no callbacks for a duplicate full section map");
    const auto publicDiagnostics = publicReader.getIntegrityDiagnostics();
    t.expect(std::any_of(publicDiagnostics.begin(), publicDiagnostics.end(),
                         [](const DwgIntegrityDiagnostic& entry) {
                             return entry.phase == DwgIntegrityPhase::SectionMap
                                 && entry.kind == DwgIntegrityCheckKind::SectionPageReference;
                         }),
             "public readBuffer preserves the reader-level duplicate-map diagnostic identity");
    t.expect(publicReader.readBuffer(valid.data(), valid.size(), &sink, false)
                 && sink.headers == 1u && sink.lines == 1u
                 && sink.end.x == 7 && sink.end.y == 11
                 && sink.end.z == 13,
             "public readBuffer recovers on the same facade after the corrected full map is supplied");
}

void appendAdmissionDiagnostic(std::ostream& out, const DRW_OperationDiagnostic& value) {
    out << static_cast<int>(value.operation) << ':';
    const auto append = [&out](const auto& entry) {
        out << static_cast<int>(entry.phase) << ':' << static_cast<int>(entry.cause)
            << ':' << std::quoted(entry.code) << ':' << std::quoted(entry.message)
            << ':' << entry.offset << ':' << entry.handle << ':' << entry.hasOffset
            << ':' << entry.hasHandle << ';';
    };
    append(value);
    out << value.secondary.size() << ':';
    for (const auto& entry : value.secondary) append(entry);
}

// Public snapshots plus physical prefix/suffix readback avoid a private-member
// macro or a new production test-access API at this lifecycle boundary.
std::string admissionState(dwgRW& owner) {
    std::ostringstream out;
    appendAdmissionDiagnostic(out, owner.getLastDiagnostic());
    const auto skip = owner.getWriteSkipCounters();
    out << owner.getError() << ':' << owner.getVersion() << ':' << std::quoted(owner.getCodePage())
        << ':' << owner.dwgReadObjectBudget() << ':' << owner.hasDwgWriteFailure()
        << ':' << owner.getSuccessfulEntityWriteCount() << ':' << owner.getLastSuccessfulEntityHandle()
        << ':' << skip.entityWrites << ':' << skip.tableRecordWrites << ':' << skip.objectWrites
        << ':' << skip.classRegistrations << ':' << skip.rawObjectWrites << ':' << skip.rawSectionWrites
        << ':' << skip.blockDefinitions << ':' << owner.getEntityParseFailures()
        << ':' << owner.getObjectParseFailures() << ':' << owner.getClassesCrcMismatch()
        << ':' << owner.getR2007CrcMismatch() << ':' << owner.getR2004CrcMismatch()
        << ':' << owner.getDataStorageLinkFailures() << ':' << owner.getDataStorageOrphanRecords()
        << ':' << owner.getDecodedProxyPrimitives() << ':' << owner.getIntegrityDiagnosticsDropped();
    for (const auto& diagnostic : owner.getIntegrityDiagnostics()) {
        out << '|' << diagnostic.version << ':' << static_cast<int>(diagnostic.severity)
            << ':' << static_cast<int>(diagnostic.offsetSpace) << ':' << static_cast<int>(diagnostic.phase)
            << ':' << static_cast<int>(diagnostic.kind) << ':' << diagnostic.logicalSectionId
            << ':' << diagnostic.sectionDescriptorId << ':' << std::quoted(diagnostic.sectionName)
            << ':' << diagnostic.pageId << ':' << diagnostic.fileOffset << ':' << diagnostic.logicalHandle
            << ':' << diagnostic.expected << ':' << diagnostic.observed << ':' << diagnostic.hasPageId
            << ':' << diagnostic.hasFileOffset << ':' << diagnostic.hasLogicalHandle
            << ':' << diagnostic.hasExpected << ':' << diagnostic.hasObserved;
    }
    const auto appendMap = [&out](const auto& values) {
        out << '|';
        for (const auto& entry : std::map<std::string, std::size_t>(values.begin(), values.end()))
            out << std::quoted(entry.first) << ':' << entry.second << ';';
    };
    appendMap(owner.getSkippedCustomClasses());
    appendMap(owner.getSkippedUnsupportedObjects());
    out << '|';
    for (const auto& name : owner.getLayerNameOrder()) out << std::quoted(name) << ';';
    out << '|';
    for (const auto& name : owner.getLtypeNameOrder()) out << std::quoted(name) << ';';
    std::vector<std::uint32_t> handles;
    out << '|' << owner.getEmittedDwgTableRecordHandles(handles) << ':';
    for (const auto handle : handles) out << handle << ';';
    DRW::DwgObjectFrameReceipt frame;
    out << '|' << owner.getLastDwgObjectFrame(frame) << ':' << frame.valid << ':' << frame.generation
        << ':' << frame.objectHandle << ':' << frame.version << ':' << frame.dataBitSize
        << ':' << frame.handleBitSize << ':' << frame.classNumber << ':' << frame.writerOperation
        << ':' << frame.admissionToken;
    for (const auto& occurrence : frame.occurrences) {
        out << '|' << occurrence.objectHandle << ':' << static_cast<int>(occurrence.stream)
            << ':' << static_cast<int>(occurrence.serializedSegment) << ':' << occurrence.segmentOrdinal
            << ':' << static_cast<int>(occurrence.token.code) << ':' << occurrence.token.reference
            << ':' << occurrence.token.startBit << ':' << occurrence.token.endBit;
    }
    return out.str();
}

class AdmissionInterface final : public dx_iface {
public:
    explicit AdmissionInterface(dwgRW* owner = nullptr) : codec(owner) {
        cData = &data;
        currentBlock = data.mBlock;
        layer.name = "ADMISSION_LAYER";
        app.name = "ADMISSION_APP";
        for (int i = 0; i < 2; ++i) {
            input[i].layer = layer.name;
            input[i].basePoint = {1.0 + i * 6, 2.0 + i * 6, 3.0 + i * 6};
            input[i].secPoint = {4.0 + i * 6, 5.0 + i * 6, 6.0 + i * 6};
        }
    }
    void addLine(const DRW_Line& line) override {
        lines.push_back(line);
        if (lines.size() == 1u && callback) callback();
    }
    void addHeader(const DRW_Header* value) override {
        dx_iface::addHeader(value);
        if (headerCallback) headerCallback();
    }
    void writeHeader(DRW_Header&) override {}
    void writeDwgClasses() override { ++phaseHooks; }
    void collectDwgAppIds() override { ++phaseHooks; }
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeLTypes() override {}
    void writeLayers() override { recordsOkay = codec->addLayer(&layer) && recordsOkay; }
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeObjects() override {}
    void writeAppId() override { recordsOkay = codec->addAppId(&app) && recordsOkay; }
    void writeEntities() override {
        ++writeCalls;
        const auto transaction = codec->beginDwgWriteTransaction();
        recordsOkay = transaction != 0 && recordsOkay;
        for (int i = 0; i < 2; ++i) {
            // Exercise provenance hooks without qualifying DataStorage payloads.
            recordsOkay = codec->setDwgObjectFrameProvenance(0, 0, 0) && recordsOkay;
            codec->clearDwgObjectFrameProvenance();
            recordsOkay = codec->writeLine(&input[i]) && recordsOkay;
            if (i == 0 && callback) callback();
        }
        recordsOkay = codec->commitDwgWriteTransaction(transaction) && recordsOkay;
    }
    dwgRW* codec;
    std::function<void()> callback;
    std::function<void()> headerCallback;
    std::vector<DRW_Line> lines;
    bool recordsOkay {true};
    int writeCalls {0}, phaseHooks {0};
private:
    dx_data data;
    DRW_Layer layer;
    DRW_AppId app;
    std::array<DRW_Line, 2> input;
};

bool admissionLinesMatch(const AdmissionInterface& sink) {
    return sink.lines.size() == 2u && sink.lines[0].basePoint.x == 1
        && sink.lines[0].secPoint.z == 6 && sink.lines[1].basePoint.x == 7
        && sink.lines[1].secPoint.z == 12 && sink.lines[0].layer == "ADMISSION_LAYER"
        && sink.lines[1].layer == "ADMISSION_LAYER";
}

void testDwgOperationAdmission(TestContext& t) {
    const auto root = std::filesystem::temp_directory_path()
        / ("libdxfrw-dwg-admission-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(root, error)) {
        t.expect(false, "DWG admission owns an exclusive scratch directory");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } cleanup{root};
    const auto bytes = [](const std::filesystem::path& path) {
        std::ifstream stream(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    for (const auto version : {DRW::AC1015, DRW::AC1027}) {
        const auto path = root / (std::to_string(static_cast<int>(version)) + ".dwg");
        const auto otherPath = root / "other.dwg";
        const std::string filename = path.u8string();
        dwgRW generator(filename.c_str());
        AdmissionInterface source(&generator);
        t.expect(generator.write(&source, version, true) && source.recordsOkay && source.phaseHooks == 2,
                 "DWG lifecycle source uses ordinary table, provenance and record hooks");
        const std::string original = bytes(path);
        const std::vector<std::uint8_t> buffer(original.begin(), original.end());
        const auto restore = [&](const std::filesystem::path& target) {
            std::ofstream stream(target, std::ios::binary | std::ios::trunc);
            stream.write(original.data(), static_cast<std::streamsize>(original.size()));
            return stream.good();
        };
        for (int outer = 0; outer < 3; ++outer) {
            for (int nested = 0; nested < 5; ++nested) {
                t.expect(restore(path), "DWG admission restores only its generated input");
                dwgRW owner(filename.c_str());
                AdmissionInterface sink(&owner);
                int attempts = 0;
                sink.callback = [&]() {
                    ++attempts;
                    const std::string state = admissionState(owner), destination = bytes(path);
                    AdmissionInterface rejected(&owner);
                    const bool accepted = nested == 0 ? owner.read(&rejected, true)
                        : nested == 1 ? owner.readBuffer(buffer.data(), buffer.size(), &rejected, true)
                        : nested == 2 ? owner.write(&rejected, version, false)
                        : nested == 3 ? owner.getPreview() : owner.testReader();
                    t.expect(!accepted && rejected.lines.empty() && rejected.writeCalls == 0,
                             "same DWG facade rejects each whole-operation entry before callbacks");
                    t.expect(!owner.read(nullptr, true)
                                 && !owner.readBuffer(nullptr, 6, nullptr, true)
                                 && !owner.write(nullptr, DRW::UNKNOWNV, false),
                             "DWG admission precedes nested argument and version validation");
                    t.expect(admissionState(owner) == state && bytes(path) == destination,
                             "nested DWG rejection preserves live results, diagnostics and destination");
                    t.expect(restore(otherPath), "different-facade source is independent of outer output");
                    const std::string otherName = otherPath.u8string();
                    dwgRW other(otherName.c_str());
                    AdmissionInterface independent(&other);
                    const bool otherOkay = nested == 0 ? other.read(&independent, false)
                        : nested == 2 ? other.write(&independent, version, true)
                        : nested == 1 ? other.readBuffer(buffer.data(), buffer.size(), &independent, false)
                        : nested == 3 ? other.getPreview() : other.testReader();
                    const bool otherResult = nested < 3
                        ? otherOkay && (nested == 2 ? independent.recordsOkay : admissionLinesMatch(independent))
                        : !otherOkay && other.getLastDiagnostic().operation == DRW::OperationKind::Read
                            && (nested == 3 ? other.getError() == DRW::BAD_READ_METADATA && other.getVersion() == version
                                            : other.getError() == DRW::BAD_NONE && other.getVersion() == DRW::UNKNOWNV);
                    t.expect(otherResult, "another DWG facade retains each entry's normal callback-time contract");
                    t.expect(admissionState(owner) == state && bytes(path) == destination,
                             "independent callback work does not change the outer DWG facade");
                };
                const bool okay = outer == 0 ? owner.read(&sink, false)
                    : outer == 1 ? owner.readBuffer(buffer.data(), buffer.size(), &sink, false)
                                 : owner.write(&sink, version, true);
                t.expect(okay && attempts == 1 && owner.getError() == DRW::BAD_NONE
                             && (outer == 2 ? sink.recordsOkay : admissionLinesMatch(sink)),
                         "DWG outer operation retains both records after rejected nesting");
                AdmissionInterface sequential(&owner);
                t.expect(owner.read(&sequential, false) && admissionLinesMatch(sequential),
                         "DWG operation releases admission for sequential file reuse");
            }
        }
        // Preview has no consumer callback in the current implementation.
        // Preserve its unsupported-preview result, not an invented outer matrix.
        dwgRW preview(filename.c_str());
        t.expect(!preview.getPreview() && preview.getError() == DRW::BAD_READ_METADATA,
                 "generated DWG retains the existing unsupported-preview contract");
        AdmissionInterface afterPreview(&preview);
        t.expect(preview.read(&afterPreview, false) && admissionLinesMatch(afterPreview),
                 "unsupported preview releases admission for a full read");
        dwgRW diagnosticReader(filename.c_str());
        t.expect(!diagnosticReader.testReader() && diagnosticReader.getError() == DRW::BAD_NONE,
                 "legacy diagnostic reader retains its false-without-parse-error result");
        AdmissionInterface afterDiagnostic(&diagnosticReader);
        t.expect(diagnosticReader.read(&afterDiagnostic, false) && admissionLinesMatch(afterDiagnostic),
                 "legacy diagnostic entry releases admission for a full read");

        for (int nested = 0; nested < 3; ++nested) {
            dwgR legacy(filename.c_str());
            AdmissionInterface sink;
            int attempts = 0;
            sink.callback = [&]() {
                ++attempts;
                std::ostringstream before;
                appendAdmissionDiagnostic(before, legacy.getLastDiagnostic());
                const auto errorBefore = legacy.getError();
                const auto versionBefore = legacy.getVersion();
                const auto codePage = legacy.getCodePage(), destination = bytes(path);
                AdmissionInterface rejected;
                const bool accepted = nested == 0 ? legacy.read(&rejected, true)
                    : nested == 1 ? legacy.getPreview() : legacy.testReader();
                std::ostringstream after;
                appendAdmissionDiagnostic(after, legacy.getLastDiagnostic());
                t.expect(!accepted && before.str() == after.str() && legacy.getError() == errorBefore
                             && legacy.getVersion() == versionBefore && legacy.getCodePage() == codePage
                             && bytes(path) == destination,
                         "deprecated DWG forwarding shares implementation admission exactly once");
            };
            t.expect(legacy.read(&sink, false) && attempts == 1 && admissionLinesMatch(sink),
                     "deprecated DWG facade continues its outer callbacks");
            sink.callback = {};
            sink.lines.clear();
            t.expect(legacy.read(&sink, false) && admissionLinesMatch(sink),
                     "deprecated DWG facade releases admission for sequential reuse");
        }
        dwgRW reusable(filename.c_str());
        AdmissionInterface reuse(&reusable);
        t.expect(!reusable.read(nullptr, false), "DWG null-interface read rejects");
        t.expect(reusable.read(&reuse, false), "DWG early read failure releases admission");
        t.expect(!reusable.readBuffer(nullptr, 6, &reuse, false), "DWG invalid-buffer read rejects");
        reuse.lines.clear();
        t.expect(reusable.readBuffer(buffer.data(), buffer.size(), &reuse, false) && admissionLinesMatch(reuse),
                 "DWG early buffer failure releases admission");
        t.expect(!reusable.write(&reuse, DRW::UNKNOWNV, true), "DWG unsupported write rejects");
        t.expect(reusable.write(&reuse, version, true) && reuse.recordsOkay,
                 "DWG early write failure releases admission");
        for (const bool memory : {false, true}) {
            reuse.lines.clear();
            reuse.headerCallback = []() { throw std::runtime_error("DWG header admission callback"); };
            bool caught = false;
            bool readOkay = true;
            try {
                readOkay = memory ? reusable.readBuffer(buffer.data(), buffer.size(), &reuse, false)
                                  : reusable.read(&reuse, false);
            } catch (const std::runtime_error&) { caught = true; }
            t.expect(!caught && !readOkay && reusable.getError() == DRW::BAD_READ_HEADER
                         && reusable.getLastDiagnostic().cause == DRW::OperationCause::CallbackException,
                     "DWG header callback retains existing contained-exception classification");
            reuse.headerCallback = {};
            reuse.lines.clear();
            t.expect(reusable.readBuffer(buffer.data(), buffer.size(), &reuse, false) && admissionLinesMatch(reuse),
                     "DWG read callback exception releases admission");
        }
        const std::string previous = bytes(path);
        reuse.callback = []() { throw std::runtime_error("DWG write admission callback"); };
        t.expect(!reusable.write(&reuse, version, true)
                     && reusable.getLastDiagnostic().cause == DRW::OperationCause::CallbackException
                     && bytes(path) == previous,
                 "DWG write callback failure retains classification and atomic destination");
        reuse.callback = {};
        t.expect(reusable.write(&reuse, version, true) && reuse.recordsOkay,
                 "DWG write catch releases admission for reuse");
        for (int entry = 0; entry < 3; ++entry) {
            const std::string missingName = (root / ("missing-" + std::to_string(entry) + ".dwg")).u8string();
            dwgRW missing(missingName.c_str());
            AdmissionInterface afterMissing(&missing);
            const bool opened = entry == 0 ? missing.read(&afterMissing, false)
                : entry == 1 ? missing.getPreview() : missing.testReader();
            t.expect(!opened && missing.getError() == DRW::BAD_OPEN,
                     "DWG file-backed entry preserves its missing-file failure");
            t.expect(missing.write(&afterMissing, version, true) && afterMissing.recordsOkay,
                     "DWG missing-file failure releases admission for subsequent output");
            std::error_code ignored;
            std::filesystem::remove(std::filesystem::u8path(missingName), ignored);
        }
    }
}

class HeaderSectionReader final : public dwgReader15 {
public:
    explicit HeaderSectionReader(std::vector<std::uint8_t>& bytes,
                                 std::uint32_t address = 0,
                                 DRW::Version headerVersion = DRW::AC1015,
                                 std::uint8_t appMaintenance = 0)
        : dwgReader15(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()), nullptr) {
        version = headerVersion;
        appMaintenanceVersion = appMaintenance;
        decoder.setVersion(headerVersion, false);
        dwgSectionInfo section;
        section.Id = 0;
        section.size = bytes.size() - address;
        section.address = address;
        sections.emplace(secEnum::HEADER, section);
    }
    bool readDwgHeader(DRW_Header& hdr) override {
        const auto sectionIt = sections.find(secEnum::HEADER);
        if (sectionIt == sections.end() || sectionIt->second.Id < 0)
            return false;
        const auto& section = sectionIt->second;
        if (section.size == 0 || section.size > std::numeric_limits<int>::max()
            || !dwgSafety::range(section.address, section.size, fileBuf->size())
            || !fileBuf->setPosition(section.address))
            return false;
        std::vector<std::uint8_t> data(static_cast<std::size_t>(section.size));
        if (!fileBuf->getBytes(data.data(), data.size()))
            return false;
        dwgBuffer dataBuffer(data.data(), data.size(), &decoder);
        (void)checkSentinel(&dataBuffer, secEnum::HEADER, true);
        const auto addressSpace = version == DRW::AC1015
            ? DwgIntegrityAddressSpace::PhysicalFile
            : DwgIntegrityAddressSpace::DecodedBuffer;
        if (version > DRW::AC1018) {
            dwgBuffer handleBuffer(data.data(), data.size(), &decoder);
            return dwgReader::readDwgHeader(
                hdr, &dataBuffer, &handleBuffer, addressSpace, section.Id,
                section.address);
        }
        return dwgReader::readDwgHeader(
            hdr, &dataBuffer, &dataBuffer, addressSpace, section.Id,
            section.address);
    }
    const auto& diagnostics() const { return m_integrityDiagnostics; }
    std::size_t dropped() const { return m_integrityDiagnosticsDropped; }
    void fillDiagnostics() {
        for (std::size_t i = 0; i < dwgSafety::MaxIntegrityDiagnostics; ++i)
            addIntegrityDiagnostic({});
    }
};

class HeaderBodyProbe final : public DRW_Header {
public:
    using DRW_Header::parseDwg;
};

class HeaderWriteProbe final : public DRW_Header {
public:
    using DRW_Header::encodeDwg;
};

void testHeaderReferenceRoles(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
             DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        HeaderWriteProbe header;
        DrwHeaderEncodeTestAccess::setControlHandles(header);
        dwgBufferW data;
        dwgBufferW handles;
        dwgBufferW strings;
        const bool encoded = header.encodeDwg(version, &data, &handles, &strings);
        t.expect(encoded, "HEADER handle-role fixture encodes");
        if (!encoded)
            continue;
        const auto& bytes = handles.data();
        const auto tokenMatches = [&handles, &bytes](std::uint64_t reference,
                                                     std::uint8_t expectedCode) {
            const DRW::DwgHandleWriteOccurrence* match = nullptr;
            for (const auto& occurrence : handles.handleOccurrences()) {
                if (occurrence.reference != reference)
                    continue;
                if (match != nullptr)
                    return false;
                match = &occurrence;
            }
            if (match == nullptr || match->startBit + 16u > bytes.size() * 8u)
                return false;
            std::uint16_t raw = 0u;
            for (std::uint64_t bit = match->startBit;
                 bit < match->startBit + 16u; ++bit) {
                raw = static_cast<std::uint16_t>((raw << 1u)
                    | ((bytes[bit / 8u] >> (7u - bit % 8u)) & 1u));
            }
            // These literal one-byte references yield a one-byte handle body.
            return raw == static_cast<std::uint16_t>(
                ((expectedCode << 4u) | 1u) * 256u + reference);
        };
        for (std::uint64_t ref = 0xa1u; ref <= 0xa9u; ++ref)
            t.expect(tokenMatches(ref, 3u), "HEADER table control is a hard owner");
        if (version == DRW::AC1015)
            t.expect(tokenMatches(0xaau, 3u),
                     "legacy viewport entity header control is a hard owner");
        for (const std::uint64_t ref : {0x18u, 0x17u, 0x10u, 0x0fu, 0x11u})
            t.expect(tokenMatches(ref, 5u),
                     "HEADER model/paper space and standard linetypes are hard pointers");

        // ODA 9 gives hard-pointer roles to current settings, UCS, DIM and
        // optional dictionary links. The NULL token retains that role (5.0).
        const auto& occurrences = handles.handleOccurrences();
        const auto typedNullAt = [&occurrences, &bytes](std::size_t index) {
            if (index >= occurrences.size())
                return false;
            const auto& occurrence = occurrences[index];
            if (occurrence.reference != 0u
                || occurrence.startBit + 8u > bytes.size() * 8u)
                return false;
            std::uint8_t raw = 0u;
            for (std::uint64_t bit = occurrence.startBit;
                 bit < occurrence.startBit + 8u; ++bit) {
                raw = static_cast<std::uint8_t>((raw << 1u)
                    | ((bytes[bit / 8u] >> (7u - bit % 8u)) & 1u));
            }
            return raw == 0x50u;
        };
        const std::size_t prefix = (version == DRW::AC1015 ? 1u : 0u)
            + (version > DRW::AC1018 ? 6u : 5u) // current references
            + 6u // paper/model UCS references
            + (version > DRW::AC1018 ? 8u : 5u); // DIM references
        for (std::size_t i = 0u; i < prefix; ++i)
            t.expect(typedNullAt(i),
                     "HEADER current/UCS/DIM typed hard-pointer NULL");
        std::size_t next = prefix + (version == DRW::AC1015 ? 10u : 9u);
        t.expect(typedNullAt(next++) && typedNullAt(next++),
                 "HEADER group and mline dictionary typed hard-pointer NULLs");
        ++next; // NOD is a distinct hard-owner reference.
        const std::size_t dictionaries = 3u + (version > DRW::AC1015 ? 2u : 0u)
            + (version > DRW::AC1018 ? 1u : 0u)
            + (version > DRW::AC1024 ? 1u : 0u);
        for (std::size_t i = 0u; i < dictionaries; ++i)
            t.expect(typedNullAt(next++),
                     "HEADER optional dictionary typed hard-pointer NULL");
    }
}

std::uint16_t headerTestCrc(const std::vector<std::uint8_t>& bytes,
                           std::size_t start, std::size_t end) {
    // Bit-wise CRC from ODA's reflected CRC16 table, independent of the
    // production writer/buffer checksum helpers (not a drawing oracle).
    std::uint16_t crc = 0xC0C1u;
    for (auto i = start; i < end; ++i) {
        crc ^= bytes[i];
        for (unsigned int bit = 0; bit < 8u; ++bit)
            crc = static_cast<std::uint16_t>((crc >> 1u)
                ^ ((crc & 1u) != 0u ? 0xA001u : 0u));
    }
    return crc;
}

void testBoundedFork(TestContext& t) {
    std::array<std::uint8_t, 4> bytes{{0xB5, 0x6A, 0xCC, 0xDD}};
    DRW_TextCodec codec;
    dwgBuffer parent(bytes.data(), bytes.size(), &codec);
    t.expect(parent.get3Bits() == 5u, "bounded fork source has a cached partial byte");
    auto bounded = parent.forkBounded(1u);
    t.expect(bounded.decoder == &codec && bounded.getBitPos() == 3u
                 && bounded.getPosition() == 0u && bounded.size() == 1u,
             "bounded fork preserves same-origin cursor/cache/decoder");
    unsigned int tail = 0;
    for (unsigned int i = 0; i < 5u; ++i)
        tail = (tail << 1u) | bounded.getBit();
    t.expect(tail == 21u && bounded.isGood() && bounded.getPosition() == 1u,
             "bounded fork reads remaining cached bits through its exact ceiling");
    (void)bounded.getBit();
    t.expect(!bounded.isGood() && parent.isGood() && parent.getBitPos() == 3u,
             "bounded stream exhaustion cannot read a following byte or move its parent");

    auto shared = parent.forkBounded(2u);
    auto copied = shared;
    copied.invalidate();
    t.expect(!parent.isGood() && !shared.isGood(),
             "related bounded/copy cursors intentionally share structural invalidation");
    dwgBuffer independentParent(bytes.data(), bytes.size());
    auto speculative = independentParent.forkIndependent().forkBounded(2u);
    speculative.invalidate();
    t.expect(independentParent.isGood(), "speculative independent fork isolates structural invalidation");

    auto nested = independentParent.forkBounded(2u).forkBounded(99u);
    t.expect(nested.size() == 2u && nested.getRawShort16() == 0x6AB5u,
             "nested ceilings intersect rather than expanding source access");
    t.expect(!nested.setPosition(3u) && !nested.isGood(),
             "bounded seek cannot escape the intersected ceiling");
    auto copySource = independentParent.forkBounded(2u);
    (void)copySource.get3Bits();
    auto cachedCopy = copySource;
    t.expect(cachedCopy.getBitPos() == 3u && cachedCopy.get2Bits() == 2u
                 && copySource.getBitPos() == 3u,
             "copy clones partial-byte state and cursor independently");
    auto excludedCache = copySource.forkBounded(0u);
    t.expect(!excludedCache.isGood() && excludedCache.getBit() == 0u,
             "a ceiling excluding the cached byte cannot expose its bits");
    auto mixed = independentParent.forkBounded(2u);
    (void)mixed.get3Bits();
    std::uint8_t mixedByte = 0;
    t.expect(mixed.getBytes(&mixedByte, 1u) && mixedByte == 0xABu
                 && mixed.getBitPos() == 3u && mixed.getPosition() == 1u,
             "raw byte reads preserve cached partial-byte alignment at a ceiling");
    unsigned int mixedTail = 0;
    for (unsigned int i = 0; i < 5u; ++i)
        mixedTail = (mixedTail << 1u) | mixed.getBit();
    t.expect(mixedTail == 10u && mixed.isGood(),
             "raw byte reads leave the remaining cached bits available");
    (void)mixed.getBit();
    t.expect(!mixed.isGood(), "mixed raw/bit reads cannot borrow a byte beyond the ceiling");

    std::array<std::uint8_t, 3> destination{{0xEE, 0xEE, 0xEE}};
    auto byteRead = independentParent.forkBounded(2u);
    t.expect(!byteRead.getBytes(destination.data(), destination.size())
                 && destination == std::array<std::uint8_t, 3>{{0xEE, 0xEE, 0xEE}},
             "out-of-window raw read does not expose even a partial prefix");
    auto crcRead = independentParent.forkBounded(2u);
    (void)crcRead.crc8(0xC0C1u, 0, 4);
    t.expect(!crcRead.isGood(), "CRC direct-pointer/fallback paths cannot escape a ceiling");
    auto validCrc = independentParent.forkBounded(2u);
    std::vector<std::uint8_t> prefix{bytes[0], bytes[1]};
    t.expect(validCrc.crc8(0xC0C1u, 0, 2) == headerTestCrc(prefix, 0, 2)
                 && validCrc.isGood() && validCrc.getPosition() == 0u,
             "bounded valid CRC preserves its source cursor");
    auto survivor = [&bytes]() {
        dwgBuffer temporary(bytes.data(), bytes.size());
        return temporary.forkBounded(2u);
    }();
    t.expect(survivor.getRawShort16() == 0x6AB5u && survivor.isGood(),
             "bounded fork owns its stream after parent expiry with backing storage alive");
    const std::vector<std::uint8_t> zeroCrc{{0xC1, 0xC0}};
    t.expect(headerTestCrc(zeroCrc, 0, 2) == 0u,
             "a calculated zero CRC is a real checksum value, not absence");
}

// Mutate the versioned HEADER BL prefix and independently repair its CRC.
void checkHeaderReservedLongs(TestContext& t,
                              const std::vector<std::uint8_t>& original,
                              DRW::Version version, std::uint8_t maintenance,
                              std::int32_t expectedFirst = 24) {
    t.expect(original.size() >= 38u, "generated HEADER has a section envelope");
    if (original.size() < 38u) return;
    const auto crcOffset = original.size() - 18u;
    dwgBuffer prefix(original.data(), original.size());
    prefix.setPosition(20u);
    if ((version >= DRW::AC1024 && maintenance > 3u)
        || version >= DRW::AC1032) (void)prefix.getRawLong32();
    if (version > DRW::AC1018) (void)prefix.getRawLong32();
    if (version > DRW::AC1024) (void)prefix.getBitLongLong();
    for (unsigned i = 0; i < 4u; ++i) (void)prefix.getBitDouble();
    if (version < DRW::AC1021)
        for (unsigned i = 0; i < 4u; ++i) (void)prefix.getCP8Text();
    std::array<std::uint64_t, 2> longBits{};
    std::array<std::int32_t, 2> longValues{};
    for (std::size_t i = 0; i < longBits.size(); ++i) {
        longBits[i] = prefix.getPosition() * 8u + prefix.getBitPos();
        longValues[i] = prefix.getBitLong();
    }
    const bool prefixValid = prefix.isGood() && longValues[0] == expectedFirst
        && longValues[1] == 0;
    t.expect(prefixValid, "generated HEADER prefix reaches the expected BL fields");
    if (prefixValid) {
        auto bytes = original;
        HeaderSectionReader reader(bytes, 0u, version, maintenance);
        DRW_Header parsed;
        t.expect(reader.readDwgHeader(parsed), "generated HEADER starts valid");
        for (const auto bit : longBits) {
            std::copy(original.begin(), original.end(), bytes.begin());
            for (std::uint64_t i = 0; i < 2u; ++i)
                bytes[(bit + i) / 8u] |= static_cast<std::uint8_t>(
                    0x80u >> ((bit + i) % 8u));
            const std::uint16_t crc = headerTestCrc(bytes, 16u, crcOffset);
            bytes[crcOffset] = static_cast<std::uint8_t>(crc);
            bytes[crcOffset + 1u] = static_cast<std::uint8_t>(crc >> 8u);
            t.expect(!reader.readDwgHeader(parsed) && parsed.vars.empty(),
                     "reserved HEADER BL selector refuses and clears variables");
            std::copy(original.begin(), original.end(), bytes.begin());
            t.expect(reader.readDwgHeader(parsed) && parsed.vars.count("LUNITS") == 1u,
                     "same HEADER reader accepts corrected selector on retry");
        }
    }
}

void testLegacyHeaderSource(TestContext& t, const std::string& path) {
    std::ifstream stream(std::filesystem::u8path(path), std::ios::binary);
    const std::vector<std::uint8_t> file{std::istreambuf_iterator<char>(stream),
                                         std::istreambuf_iterator<char>()};
    if (!stream.is_open() || file.size() < 25u) {
        t.expect(false, "legacy DWG source opens with a complete file header");
        return;
    }
    const std::string magic(file.begin(), file.begin() + 6);
    if (magic != "AC1012" && magic != "AC1014") {
        t.expect(false, "legacy DWG source has the expected version");
        return;
    }
    const auto u32 = [&file](std::size_t at) {
        return std::uint32_t(file[at]) | (std::uint32_t(file[at + 1u]) << 8u)
            | (std::uint32_t(file[at + 2u]) << 16u)
            | (std::uint32_t(file[at + 3u]) << 24u);
    };
    const auto count = u32(21u);
    if (count > 64u || 25u + std::uint64_t(count) * 9u > file.size()) {
        t.expect(false, "legacy DWG section locator is bounded");
        return;
    }
    std::uint32_t start = 0u, size = 0u;
    unsigned found = 0u;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto offset = 25u + i * 9u;
        if (file[offset] == 0u) {
            ++found;
            start = u32(offset + 1u);
            size = u32(offset + 5u);
        }
    }
    if (found != 1u || size < 38u || start > file.size()
        || size > file.size() - start) {
        t.expect(false, "legacy DWG has one bounded HEADER section");
        return;
    }
    const auto begin = file.begin() + static_cast<std::size_t>(start);
    const std::vector<std::uint8_t> section(begin, begin + size);
    const auto crcOffset = section.size() - 18u;
    if (headerTestCrc(section, 16u, crcOffset)
        != (section[crcOffset] | (std::uint16_t(section[crcOffset + 1u]) << 8u))) {
        t.expect(false, "legacy DWG HEADER source CRC is valid");
        return;
    }
    checkHeaderReservedLongs(t, section,
        magic == "AC1012" ? DRW::AC1012 : DRW::AC1014, 0u, 0);
}

void testHeaderSectionBounds(TestContext& t) {
    DRW_Header source;
    source.addInt("LUNITS", 4, 70);
    dwgWriter15 writer(nullptr, &source);
    t.expect(writer.writeDwgHeader(), "full AC1015 HEADER generation succeeds");
    const auto original = writer.buffer();
    const std::uint32_t declared = original[16]
        | (std::uint32_t(original[17]) << 8u)
        | (std::uint32_t(original[18]) << 16u)
        | (std::uint32_t(original[19]) << 24u);
    const std::size_t crcOffset = 20u + declared;
    t.expect(crcOffset + 18u == original.size(),
             "HEADER RL delimits the complete payload before CRC and sentinel");
    t.expect(headerTestCrc(original, 16u, crcOffset)
                 == (original[crcOffset] | (std::uint16_t(original[crcOffset + 1u]) << 8u)),
             "literal bit-wise CRC confirms the generated full HEADER span");
    checkHeaderReservedLongs(t, original, DRW::AC1015, 0u);
    for (const std::string name : {"valid", "crc-flip", "crc-zero", "end-first",
            "end-zero", "begin-first", "truncated", "declared-zero",
            "declared-short", "declared-max", "declared-large"}) {
        auto bytes = original;
        if (name == "crc-flip") bytes[crcOffset] ^= 1u;
        if (name == "crc-zero") bytes[crcOffset] = bytes[crcOffset + 1u] = 0u;
        if (name == "end-first") bytes[crcOffset + 2u] ^= 1u;
        if (name == "end-zero") std::fill(bytes.begin() + crcOffset + 2u, bytes.end(), 0u);
        if (name == "begin-first") bytes[0] ^= 1u;
        if (name == "truncated") bytes.pop_back();
        std::uint32_t count = declared;
        if (name == "declared-zero") count = 0u;
        if (name == "declared-short") count -= 1u;
        if (name == "declared-max") count = 0xFFFFFFFFu;
        if (name == "declared-large") count += 1u;
        if (name.rfind("declared-", 0u) == 0u)
            for (std::size_t i = 0u; i < 4u; ++i)
                bytes[16u + i] = static_cast<std::uint8_t>(count >> (8u * i));
        HeaderSectionReader reader(bytes);
        DRW_Header header;
        header.addInt("stale", 99, 70);
        const bool accepted = reader.readDwgHeader(header);
        const bool warning = name == "crc-flip" || name == "crc-zero";
        const bool valid = name == "valid" || warning;
        t.expect(accepted == valid, "HEADER outcome: " + name);
        if (valid) {
            const auto entry = header.vars.find("LUNITS");
            t.expect(entry != header.vars.end() && entry->second->content.i == 4,
                     "bounded HEADER retains semantic values: " + name);
            t.expect(reader.diagnostics().size() == (warning ? 1u : 0u),
                     "HEADER checksum warnings remain observable: " + name);
            if (warning && !reader.diagnostics().empty())
                t.expect(reader.diagnostics()[0].severity == DwgIntegritySeverity::Warning,
                         "HEADER checksum corruption is not a structural failure");
        } else {
            t.expect(header.vars.empty(), "failed HEADER publishes no variables: " + name);
        }
    }

    // A canonical envelope is insufficient if the body itself is truncated.
    std::vector<std::uint8_t> shortBody(original.begin(), original.begin() + 36u);
    shortBody[16] = 16u;
    shortBody[17] = shortBody[18] = shortBody[19] = 0u;
    const auto shortCrc = headerTestCrc(shortBody, 16u, shortBody.size());
    shortBody.push_back(static_cast<std::uint8_t>(shortCrc));
    shortBody.push_back(static_cast<std::uint8_t>(shortCrc >> 8u));
    shortBody.insert(shortBody.end(), std::begin(dwgSentinels::HEADER_END),
                     std::end(dwgSentinels::HEADER_END));
    HeaderSectionReader shortReader(shortBody);
    DRW_Header shortHeader;
    t.expect(!shortReader.readDwgHeader(shortHeader) && shortHeader.vars.empty()
                 && shortReader.diagnostics().size() == 1u
                 && shortReader.diagnostics()[0].kind == DwgIntegrityCheckKind::HeaderSectionBounds,
             "valid CRC/sentinel cannot let a truncated body borrow trailer bytes");

    std::vector<std::uint8_t> compact(original.begin() + 16u, original.begin() + crcOffset);
    HeaderBodyProbe body;
    dwgBuffer compactBuffer(compact.data(), compact.size());
    t.expect(body.parseDwg(DRW::AC1015, &compactBuffer, &compactBuffer)
                 && body.vars.count("LUNITS") == 1u,
             "exact compact body-only HEADER remains readable without a trailer");
    compact.pop_back();
    dwgBuffer truncatedCompact(compact.data(), compact.size());
    t.expect(!body.parseDwg(DRW::AC1015, &truncatedCompact, &truncatedCompact)
                 && body.vars.empty(), "truncated compact data cannot bypass full-section admission");

    auto reuseBytes = original;
    HeaderSectionReader reuse(reuseBytes);
    DRW_Header reused;
    t.expect(reuse.readDwgHeader(reused), "same HEADER reader starts with valid data");
    reuseBytes[crcOffset + 2u] ^= 1u;
    t.expect(!reuse.readDwgHeader(reused) && reused.vars.empty(),
             "same HEADER reader clears rejected replacement data");
    std::copy(original.begin(), original.end(), reuseBytes.begin());
    t.expect(reuse.readDwgHeader(reused) && reused.vars.count("LUNITS") == 1u,
             "same HEADER reader can reread corrected data without stale parser state");

    std::vector<std::uint8_t> prefixed(64u, 0u);
    prefixed.insert(prefixed.end(), original.begin(), original.end());
    prefixed[64u + crcOffset] ^= 1u;
    HeaderSectionReader located(prefixed, 64u);
    DRW_Header locatedHeader;
    t.expect(located.readDwgHeader(locatedHeader) && located.diagnostics().size() == 1u,
             "physical HEADER checksum warning survives a nonzero section address");
    if (!located.diagnostics().empty()) {
        const auto& diagnostic = located.diagnostics()[0];
        t.expect(diagnostic.kind == DwgIntegrityCheckKind::HeaderSectionCrc
                     && diagnostic.phase == DwgIntegrityPhase::SectionParser
                     && diagnostic.offsetSpace == DwgIntegrityAddressSpace::PhysicalFile
                     && diagnostic.logicalSectionId == secEnum::HEADER
                     && diagnostic.sectionDescriptorId == 0
                     && diagnostic.hasFileOffset && diagnostic.fileOffset == 64u + crcOffset
                     && diagnostic.hasExpected && diagnostic.hasObserved,
                 "HEADER diagnostics bind exact section/address/value presence");
    }
    HeaderSectionReader saturated(prefixed, 64u);
    saturated.fillDiagnostics();
    DRW_Header saturatedHeader;
    t.expect(saturated.readDwgHeader(saturatedHeader) && saturated.dropped() == 1u
                 && saturated.diagnostics().size() == dwgSafety::MaxIntegrityDiagnostics,
             "dropped checksum diagnostics retain warning-only read behavior");

    // Choose the low 16 mantissa bits so this real generated section's CRC is
    // zero. Solve the CRC's affine 16x16 map from the base value and its bit
    // toggles; this remains fast and avoids depending on a stale magic double
    // when the HEADER handle stream legitimately changes.
    constexpr std::uint64_t baseBits = UINT64_C(0x400d8939b2fec9f5);
    const auto generatedHeaderCrc = [](std::uint64_t bits,
                                       std::vector<std::uint8_t>& result) {
        double value = 0;
        std::memcpy(&value, &bits, sizeof value);
        DRW_Header source;
        source.addInt("LUNITS", 4, 70);
        source.addDouble("USERR1", value, 40);
        dwgWriter15 writer(nullptr, &source);
        if (!writer.writeDwgHeader()) return false;
        result = writer.buffer();
        return true;
    };
    std::vector<std::uint8_t> baseBytes;
    const bool baseGenerated = generatedHeaderCrc(baseBits, baseBytes);
    t.expect(baseGenerated, "zero-CRC base HEADER generation succeeds");
    if (!baseGenerated) return;
    const auto baseCrcOffset = baseBytes.size() - 18u;
    const std::uint16_t baseCrc = headerTestCrc(baseBytes, 16u, baseCrcOffset);
    std::array<std::uint16_t, 32> basis{};
    for (unsigned int bit = 0; bit < basis.size(); ++bit) {
        std::vector<std::uint8_t> toggled;
        const bool generated = generatedHeaderCrc(
            baseBits ^ (UINT64_C(1) << bit), toggled);
        t.expect(generated, "CRC basis HEADER generation succeeds");
        if (!generated) return;
        basis[bit] = static_cast<std::uint16_t>(
            headerTestCrc(toggled, 16u, toggled.size() - 18u) ^ baseCrc);
    }
    std::array<std::uint64_t, 16> equations{};
    for (unsigned int outputBit = 0; outputBit < equations.size(); ++outputBit) {
        for (unsigned int inputBit = 0; inputBit < basis.size(); ++inputBit)
            if ((basis[inputBit] & (1u << outputBit)) != 0u)
                equations[outputBit] |= UINT64_C(1) << inputBit;
        if ((baseCrc & (1u << outputBit)) != 0u)
            equations[outputBit] |= UINT64_C(1) << 32u;
    }
    unsigned int pivotRow = 0;
    std::array<unsigned int, 16> pivotColumns{};
    for (unsigned int column = 0; column < basis.size(); ++column) {
        unsigned int pivot = pivotRow;
        while (pivot < equations.size()
               && (equations[pivot] & (UINT64_C(1) << column)) == 0u)
            ++pivot;
        if (pivot == equations.size()) continue;
        std::swap(equations[pivotRow], equations[pivot]);
        for (unsigned int row = 0; row < equations.size(); ++row)
            if (row != pivotRow
                && (equations[row] & (UINT64_C(1) << column)) != 0u)
                equations[row] ^= equations[pivotRow];
        pivotColumns[pivotRow] = column;
        ++pivotRow;
    }
    std::uint64_t zeroBits = baseBits;
    bool solvable = true;
    for (unsigned int row = pivotRow; row < equations.size(); ++row)
        if ((equations[row] & UINT64_C(0xFFFFFFFF)) == 0u
            && (equations[row] & (UINT64_C(1) << 32u)) != 0u)
            solvable = false;
    std::uint32_t adjustment = 0;
    for (unsigned int row = 0; row < pivotRow; ++row)
        if ((equations[row] & (UINT64_C(1) << 32u)) != 0u)
            adjustment |= UINT32_C(1) << pivotColumns[row];
    zeroBits ^= adjustment;
    t.expect(solvable, "generated HEADER CRC bit map admits a zero-checksum solution");
    double zeroValue = 0;
    std::memcpy(&zeroValue, &zeroBits, sizeof zeroValue);
    DRW_Header zeroSource;
    zeroSource.addInt("LUNITS", 4, 70);
    zeroSource.addDouble("USERR1", zeroValue, 40);
    dwgWriter15 zeroWriter(nullptr, &zeroSource);
    t.expect(zeroWriter.writeDwgHeader(), "zero-CRC full HEADER generation succeeds");
    auto zeroBytes = zeroWriter.buffer();
    const auto zeroOffset = zeroBytes.size() - 18u;
    t.expect(headerTestCrc(zeroBytes, 16u, zeroOffset) == 0u
                 && zeroBytes[zeroOffset] == 0u && zeroBytes[zeroOffset + 1u] == 0u,
             "full HEADER's independently calculated and stored CRC are both zero");
    HeaderSectionReader zeroReader(zeroBytes);
    DRW_Header zeroHeader;
    t.expect(zeroReader.readDwgHeader(zeroHeader) && zeroReader.diagnostics().empty()
                 && zeroHeader.vars.count("USERR1") == 1u
                 && zeroHeader.vars.at("USERR1")->content.d == zeroValue,
             "a matching zero CRC is accepted cleanly with exact semantic data");
}

void setHeaderHighSizeWord(std::vector<std::uint8_t>& bytes, bool present) {
    const std::uint32_t oldCount = std::uint32_t(bytes[16])
        | (std::uint32_t(bytes[17]) << 8u)
        | (std::uint32_t(bytes[18]) << 16u)
        | (std::uint32_t(bytes[19]) << 24u);
    if (present) {
        bytes.insert(bytes.begin() + 20, 4u, 0u);
    } else {
        bytes.erase(bytes.begin() + 20, bytes.begin() + 24);
    }
    const std::uint32_t newCount = present ? oldCount + 4u : oldCount - 4u;
    for (std::size_t i = 0; i < 4u; ++i)
        bytes[16u + i] = static_cast<std::uint8_t>(newCount >> (i * 8u));
    const std::size_t crcOffset = 20u + newCount;
    const std::uint16_t crc = headerTestCrc(bytes, 16u, crcOffset);
    bytes[crcOffset] = static_cast<std::uint8_t>(crc);
    bytes[crcOffset + 1u] = static_cast<std::uint8_t>(crc >> 8u);
}

void excludeHeaderHighSizeWordFromCount(std::vector<std::uint8_t>& bytes) {
    const std::uint32_t oldCount = std::uint32_t(bytes.at(16u))
        | (std::uint32_t(bytes.at(17u)) << 8u)
        | (std::uint32_t(bytes.at(18u)) << 16u)
        | (std::uint32_t(bytes.at(19u)) << 24u);
    const std::uint32_t newCount = oldCount - 4u;
    for (std::size_t i = 0; i < 4u; ++i)
        bytes[16u + i] = static_cast<std::uint8_t>(newCount >> (i * 8u));
    const std::size_t crcOffset = 24u + newCount;
    const std::uint16_t crc = headerTestCrc(bytes, 16u, crcOffset);
    bytes.at(crcOffset) = static_cast<std::uint8_t>(crc);
    bytes.at(crcOffset + 1u) = static_cast<std::uint8_t>(crc >> 8u);
}

void removeExcludedHeaderHighSizeWord(std::vector<std::uint8_t>& bytes) {
    bytes.erase(bytes.begin() + 20, bytes.begin() + 24);
    const std::size_t crcOffset = bytes.size() - 18u;
    const std::uint16_t crc = headerTestCrc(bytes, 16u, crcOffset);
    bytes.at(crcOffset) = static_cast<std::uint8_t>(crc);
    bytes.at(crcOffset + 1u) = static_cast<std::uint8_t>(crc >> 8u);
}

template<class Writer>
std::vector<std::uint8_t> makeHeaderSection(TestContext& t,
                                             const std::string& label) {
    DRW_Header source;
    source.addInt("LUNITS", 4, 70);
    Writer writer(nullptr, &source);
    t.expect(writer.writeDwgHeader(), "generated HEADER section: " + label);
    return writer.buffer();
}

std::vector<std::uint8_t> headerWithNodReference(TestContext& t,
                                                std::uint8_t code,
                                                std::uint64_t value) {
    auto bytes = makeHeaderSection<dwgWriter32>(t, "NOD reference vector");
    dwgBuffer input(bytes.data(), bytes.size());
    t.expect(input.setPosition(24u), "NOD vector reaches the modern HEADER bit-size");
    const auto handlesBit = 192u + input.getRawLong32();
    t.expect(input.setPosition(handlesBit / 8u), "NOD vector reaches the handle stream");
    input.setBitPos(handlesBit & 7u);
    // ODA9: CLAYER..CMLSTYLE6, paper/model UCS3+3, DIM8,
    // controls9, ACAD_GROUP/MLINESTYLE2; the next H is NOD.
    for (int i = 0; i < 31; ++i) (void)input.getHandle();
    const auto offset = input.getPosition() * 8u + input.getBitPos();
    const auto old = input.getHandle();
    const bool located = input.isGood()
        && old.code == DRW::DwgHardOwnership
        && old.ref64 == DRW::DwgNamedObjectsDictionaryHandle;
    t.expect(located,
             "independent HEADER H walk locates the writer's emitted NOD root");
    if (!located) return {};
    std::uint8_t size = 0;
    for (auto remaining = value; remaining != 0u; remaining >>= 8u) ++size;
    std::vector<std::uint8_t> encoded{static_cast<std::uint8_t>((code << 4u) | size)};
    for (int i = size; i > 0; --i)
        encoded.push_back(static_cast<std::uint8_t>(value >> (8u * (i - 1))));
    // HEADER handle streams need not be byte aligned. Replace the complete
    // emitted NOD H while preserving every surrounding bit and stream origin.
    const auto original = bytes;
    const std::size_t oldEncodedSize = 1u + old.size;
    const std::int64_t bitDelta =
        (static_cast<std::int64_t>(encoded.size())
         - static_cast<std::int64_t>(oldEncodedSize)) * 8;
    bytes.assign(original.size() + encoded.size() - oldEncodedSize, 0u);
    const auto copyBit = [&bytes](std::size_t destination, unsigned bit) {
        bytes[destination / 8u] |= static_cast<std::uint8_t>(bit << (7u - destination % 8u));
    };
    for (std::size_t i = 0; i < offset; ++i)
        copyBit(i, (original[i / 8u] >> (7u - i % 8u)) & 1u);
    for (std::size_t i = 0; i < encoded.size() * 8u; ++i)
        copyBit(offset + i, (encoded[i / 8u] >> (7u - i % 8u)) & 1u);
    for (std::size_t i = offset + oldEncodedSize * 8u;
         i < original.size() * 8u; ++i) {
        const auto destination = static_cast<std::size_t>(
            static_cast<std::int64_t>(i) + bitDelta);
        copyBit(destination,
                (original[i / 8u] >> (7u - i % 8u)) & 1u);
    }
    const auto declared = static_cast<std::uint32_t>(bytes.size() - 38u);
    for (unsigned i = 0; i < 4; ++i)
        bytes[16u + i] = static_cast<std::uint8_t>(declared >> (8u * i));
    const auto crcOffset = bytes.size() - 18u;
    const auto crc = headerTestCrc(bytes, 16u, crcOffset);
    bytes[crcOffset] = static_cast<std::uint8_t>(crc);
    bytes[crcOffset + 1u] = static_cast<std::uint8_t>(crc >> 8u);
    return bytes;
}

class NodObjectWriter final : public dwgWriter32 {
public:
    using dwgWriter32::dwgWriter32;
    const auto& objects() const { return m_objectMap; }
};

class NodObjectReader final : public dwgReader32 {
public:
    explicit NodObjectReader(std::vector<std::uint8_t>& bytes)
        : dwgReader32(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()), nullptr) {
        version = DRW::AC1032;
        decoder.setVersion(version, false);
    }
    void adoptHeader(const DRW_Header& header) {
        m_dwgNodReference = header.dwgNamedObjectDictionaryReference();
        m_dwgNodPublished = m_dwgNodFailureReported = false;
    }
    bool readObjects(std::vector<std::uint8_t>& bytes,
                     const std::vector<std::pair<std::uint32_t, std::uint32_t>>& frames,
                     DRW_Interface& sink) {
        objObjectMap.clear();
        for (std::size_t i = 0; i < frames.size(); ++i)
            objObjectMap.emplace(frames[i].first,
                objHandle(0u, frames[i].first, frames[i].second, i));
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        return dwgReader::readDwgObjects(sink, &input);
    }
    const auto& diagnostics() const { return m_integrityDiagnostics; }
};

struct GeneratedTableStyleObject {
    std::vector<std::uint8_t> payload;
    std::uint32_t handleBits{0};
};

struct GeneratedTableContentObject {
    std::vector<std::uint8_t> payload;
    std::uint32_t handleBits{0};
    std::uint64_t bodyEndBit{0};
    std::uint64_t stringDataEndBit{0};
    std::uint64_t stringFooterEndBit{0};
    std::uint64_t handleStartBit{0};
    std::uint64_t handleEndBit{0};
    std::uint64_t objectEndBit{0};
};

bool generatedTableHandleMatches(const GeneratedTableContentObject& object,
                                 unsigned index, std::uint8_t role,
                                 std::uint32_t target) {
    dwgBuffer input(object.payload.data(), object.payload.size());
    if (!input.setPosition(object.handleStartBit / 8u)) return false;
    input.setBitPos(static_cast<std::uint8_t>(object.handleStartBit % 8u));
    dwgHandle handle;
    for (unsigned n = 0; n <= index; ++n) handle = input.getHandle();
    return input.isGood() && handle.rawCode == role && handle.ref64 == target
        && input.getPosition() * 8u + input.getBitPos() <= object.handleEndBit;
}

enum class GeneratedTableContentRoleFailure {
    None,
    ContentTextStyle,
    BorderLineType,
    CellContentReference,
    TableFieldReference
};

bool appendGeneratedBits(dwgBufferW& destination,
                         const dwgBufferW& source) {
    dwgBuffer reader(source.data().data(), source.data().size());
    for (std::uint64_t bit = 0; bit < source.bitCount(); ++bit) {
        const std::uint8_t value = reader.getBit();
        if (!reader.isGood())
            return false;
        destination.putBit(value);
    }
    return destination.isGood();
}

bool makeGeneratedR24TableStyleObject(std::uint32_t handle,
                                      std::int32_t declaredCellStyleCount,
                                      GeneratedTableStyleObject& result,
                                      std::uint8_t parentRole = DRW::DwgSoftPointer,
                                      std::uint8_t tableCellOwnerRole = DRW::DwgHardOwnership) {
    constexpr DRW::Version version = DRW::AC1032;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), body(&codec), strings(&codec), handles(&codec);

    body.putRawChar8(1u); // R24 TABLESTYLE class version.
    strings.putVariableText(version, "Generated table style");
    body.putBitLong(0); // reserved field 1.
    body.putBitLong(0); // reserved field 2.
    body.putBitLong(5); // R24 cell-style type.
    body.putBitShort(0u); // no populated cell-style data.
    body.putBitLong(4); // table-style cell-style ID.
    body.putBitLong(2); // table-style cell-style class.
    strings.putVariableText(version, "Table");
    body.putBitLong(declaredCellStyleCount);
    // Deliberately emit no repeated cell style: count 1 is the malformed
    // control; count 0 is the valid following-object sentinel.

    object.putObjType(version, DRW_TableStyle::kDwgClassNum);
    dwgHandle ownHandle;
    ownHandle.ref = handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED.
    object.putBitLong(0); // no reactors.
    object.putBit(1u); // no extension-dictionary handle.
    object.putBit(0u); // no AcDs data.
    if (!appendGeneratedBits(object, body))
        return false;
    object.alignToByte();

    strings.alignToByte();
    if (!strings.data().empty())
        object.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    const std::uint64_t stringBitSize = strings.size() * 8u + 7u;
    if (stringBitSize > std::numeric_limits<std::uint16_t>::max())
        return false;
    object.putRawShort16(static_cast<std::uint16_t>(stringBitSize));
    object.putBit(1u); // bounded R2007+ string stream.
    object.alignToByte();

    dwgHandle owner;
    // ODA 20.1: common object parent is a soft pointer. This is distinct
    // from the R24 TABLESTYLE-specific owner that follows it.
    owner.code = parentRole;
    owner.size = 2u;
    owner.ref = 0xA200u;
    owner.ref64 = owner.ref;
    handles.putHandle(owner);
    dwgHandle unknown;
    // ODA 20.4.101.2 describes this class-specific field as a hard owner.
    unknown.code = tableCellOwnerRole;
    unknown.size = 2u;
    unknown.ref = 0xA300u;
    unknown.ref64 = unknown.ref;
    handles.putHandle(unknown);
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    if (!handles.data().empty())
        object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    result.payload = object.data();
    return true;
}
}
