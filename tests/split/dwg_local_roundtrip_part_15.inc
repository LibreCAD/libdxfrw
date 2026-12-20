namespace {
bool runIssue1410CrossCodecRoundTrip() {
    const auto scratch = std::filesystem::temp_directory_path()
        / ("libdxfrw-issue-1410-cross-codec-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error))
        return false;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{scratch};

    for (const DRW::Version version : {DRW::AC1024, DRW::AC1032}) {
        const std::string suffix = version == DRW::AC1024 ? "ac1024" : "ac1032";
        const auto dxfPath = scratch / (suffix + ".dxf");
        const auto dwgPath = scratch / (suffix + ".dwg");
        if (!writeIssue1410DxfInput(dxfPath, version)) {
            std::cerr << suffix << ": generated DXF source write failed\n";
            return false;
        }
        dx_data source;
        dx_iface dxfReader;
        const bool imported =
            dxfReader.fileImport(dxfPath.string(), &source, false);
        const bool sourceMatches = imported
            && issue1410ModelMatches(source, version, false);
        if (!sourceMatches) {
            std::cerr << suffix << ": DXF import/source assertions failed (import="
                      << imported << ", error="
                      << static_cast<int>(source.dxfReadOutcome.error) << ")\n";
            return false;
        }

        if (version == DRW::AC1032) {
            for (const bool instance : {false, true}) {
                DRW_MText* nested = nullptr;
                if (instance) {
                    for (auto* entity : source.mBlock->ent) {
                        auto* insert = dynamic_cast<DRW_Insert*>(entity);
                        if (insert != nullptr && !insert->attlist.empty())
                            nested = insert->attlist.front()->mtext.get();
                    }
                } else {
                    for (auto* block : source.blocks) if (block != nullptr) {
                        for (auto* entity : block->ent) {
                            auto* definition = dynamic_cast<DRW_Attdef*>(entity);
                            if (definition != nullptr) nested = definition->mtext.get();
                        }
                    }
                }
                if (nested == nullptr) return false;
                const auto rejectedPath = scratch / (instance ? "invalid-attrib.dwg" : "invalid-attdef.dwg");
                dwgRW retryWriter(rejectedPath.string().c_str());
                const auto originalRgb = nested->m_backgroundColorTrue;
                nested->m_backgroundColorTrue = 0x01000000;
                Issue1410DwgWriter absent(retryWriter, source);
                const bool absentAccepted = retryWriter.write(&absent, version, false);
                const bool absentPublished = std::filesystem::exists(rejectedPath);
                const std::string sentinel = "scratch-authored existing destination";
                {
                    std::ofstream stream(rejectedPath, std::ios::binary);
                    stream << sentinel;
                    if (!stream.good()) return false;
                }
                Issue1410DwgWriter existing(retryWriter, source);
                const bool existingAccepted = retryWriter.write(&existing, version, false);
                nested->m_backgroundColorTrue = originalRgb;
                std::ifstream preserved(rejectedPath, std::ios::binary);
                const std::string contents((std::istreambuf_iterator<char>(preserved)),
                                           std::istreambuf_iterator<char>());
                preserved.close();
                if (absentAccepted || absentPublished || absent.succeeded() || existingAccepted || existing.succeeded()
                    || contents != sentinel) {
                    std::cerr << "invalid nested RGB was not refused atomically\n";
                    return false;
                }
                Issue1410DwgWriter corrected(retryWriter, source);
                dx_data retryData;
                dx_iface retryReader;
                if (!retryWriter.write(&corrected, version, false) || !corrected.succeeded()
                    || !retryReader.fileImport(rejectedPath.string(), &retryData, false)
                    || !issue1410ModelMatches(retryData, version, true)
                    || !issue1410ModelMatches(source, version, false)) {
                    std::cerr << "corrected nested RGB same-facade retry/readback failed\n";
                    return false;
                }
            }
        }

        dwgRW writer(dwgPath.string().c_str());
        Issue1410DwgWriter adapter(writer, source);
        if (!writer.write(&adapter, version, false) || !adapter.succeeded()) {
            const auto diagnostic=writer.getLastDiagnostic();
            std::cerr << suffix << ": DWG write failed (error "
                      << static_cast<int>(writer.getError()) << ", "
                      << diagnostic.code << ": " << diagnostic.message << ")\n";
            return false;
        }
        dx_data readback;
        dx_iface dwgReader;
        const bool readbackImported =
            dwgReader.fileImport(dwgPath.string(), &readback, false);
        const bool readbackMatches = readbackImported
            && issue1410ModelMatches(readback, version, true);
        if (!readbackMatches) {
            std::cerr << suffix << ": DWG readback assertions failed (import="
                      << readbackImported << ", error="
                      << static_cast<int>(readback.dwgReadOutcome.error) << ")\n";
            return false;
        }
    }
    return true;
}

class XrefMetadataDwgWriter final : public dx_iface {
public:
    XrefMetadataDwgWriter(dwgRW& writer, DRW_Block_Record record,
                          bool emitFollowingBlock,
                          bool emitXrefInsert = false,
                          std::uint32_t expectedInsertHandle = 0xA123u,
                          std::uint32_t emittedInsertHandle = 0xA123u)
        : writer_(writer), record_(std::move(record)),
          emitFollowingBlock_(emitFollowingBlock),
          emitXrefInsert_(emitXrefInsert),
          expectedInsertHandle_(expectedInsertHandle),
          emittedInsertHandle_(emittedInsertHandle) {
        if (emitXrefInsert_)
            record_.insertHandles = {expectedInsertHandle_};
    }

    bool succeeded() const noexcept { return succeeded_; }
    bool rejectedXrefContentScope() const noexcept {
        return rejectedXrefContentScope_;
    }
    std::uint32_t xrefRecordHandle() const noexcept {
        return xrefRecordHandle_;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void writeBlockRecords() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeAppId() override {}
    void writeEntities() override {
        if (!emitXrefInsert_)
            return;
        DRW_Insert insert;
        insert.handle = emittedInsertHandle_;
        insert.name = record_.name;
        insert.blockRecH.ref = xrefRecordHandle_;
        if (!writer_.writeInsert(&insert))
            fail();
    }
    void writeObjects() override {}

    void writeBlocks() override {
        xrefRecordHandle_ = writer_.defineBlock(record_);
        if (xrefRecordHandle_ == 0) {
            fail();
            return;
        }
        rejectedXrefContentScope_ =
            !writer_.beginBlockContent(xrefRecordHandle_);
        if (!emitFollowingBlock_)
            return;
        const std::uint32_t following = writer_.defineBlock(
            "FOLLOWING_BLOCK", DRW_Coord(0.0, 0.0, 0.0));
        if (following == 0 || !writer_.beginBlockContent(following)) {
            fail();
            return;
        }
        DRW_Line line;
        line.basePoint = DRW_Coord(10.0, 20.0, 0.0);
        line.secPoint = DRW_Coord(30.0, 40.0, 0.0);
        if (!writer_.writeLine(&line) || !writer_.endBlockContent())
            fail();
    }

private:
    void fail() {
        succeeded_ = false;
        writer_.markDwgWriteFailure();
    }

    dwgRW& writer_;
    DRW_Block_Record record_;
    bool emitFollowingBlock_ {true};
    bool emitXrefInsert_ {false};
    std::uint32_t expectedInsertHandle_ {0xA123u};
    std::uint32_t emittedInsertHandle_ {0xA123u};
    bool succeeded_ {true};
    bool rejectedXrefContentScope_ {false};
    std::uint32_t xrefRecordHandle_ {0};
};

DRW_Block_Record generatedXrefBlockRecord(DRW::Version version,
                                           bool overlaid, bool loaded = true) {
    DRW_Block_Record record;
    record.name = "GENERATED_XREF";
    record.basePoint = DRW_Coord(4.0, 5.0, 6.0);
    record.flags = 4 | 16 | 32 | (overlaid ? 8 : 0);
    record.xrefUnloaded = !loaded;
    if (version <= DRW::AC1018)
        record.flags |= 64;
    if (version == DRW::AC1015)
        record.xrefPath.clear();
    else
        record.xrefPath = "refs/generated-source.dwg";
    record.xrefIndex = version <= DRW::AC1018
        ? (version == DRW::AC1015 ? 41 : 32768) : -1;
    record.description = "generated XREF metadata";
    record.previewData = {0xA5u, 0x5Au};
    if (version > DRW::AC1018) {
        record.insUnits = 4;
        record.canExplode = false;
        record.blockScaling = 2;
    }
    return record;
}

class IndependentDwgBitCursor {
public:
    explicit IndependentDwgBitCursor(
        const std::vector<std::uint8_t>& bytes,
        std::size_t limitBitOffset = (std::numeric_limits<std::size_t>::max)())
        : bytes_(bytes),
          limitBitOffset_(std::min(
              limitBitOffset, bytes.size() * std::size_t{8})) {}

    bool good() const noexcept { return good_; }
    std::size_t bitOffset() const noexcept { return bitOffset_; }
    std::size_t limitBitOffset() const noexcept { return limitBitOffset_; }

    bool seekBits(std::size_t position) {
        if (position > limitBitOffset_) {
            good_ = false;
            return false;
        }
        bitOffset_ = position;
        return true;
    }

    std::uint64_t bits(unsigned count) {
        if (count > 64u || bitOffset_ > limitBitOffset_
            || count > limitBitOffset_ - bitOffset_) {
            good_ = false;
            return 0;
        }
        std::uint64_t value = 0;
        for (unsigned index = 0; index < count; ++index) {
            const std::size_t byteIndex = bitOffset_ / 8u;
            const unsigned shift = 7u
                - static_cast<unsigned>(bitOffset_ % 8u);
            value = (value << 1u)
                | ((bytes_[byteIndex] >> shift) & 1u);
            ++bitOffset_;
        }
        return value;
    }

    std::uint8_t byte() {
        return static_cast<std::uint8_t>(bits(8u));
    }

    std::uint16_t rawShort() {
        const std::uint16_t low = byte();
        const std::uint16_t high = byte();
        return static_cast<std::uint16_t>(low | (high << 8u));
    }

    std::uint32_t rawLong() {
        const std::uint32_t low = rawShort();
        const std::uint32_t high = rawShort();
        return low | (high << 16u);
    }

    std::uint16_t bitShort() {
        const auto form = static_cast<std::uint8_t>(bits(2u));
        if (form == 0u)
            return rawShort();
        if (form == 1u)
            return byte();
        return form == 2u ? 0u : 256u;
    }

    std::uint32_t bitLong() {
        const auto form = static_cast<std::uint8_t>(bits(2u));
        if (form == 0u)
            return rawLong();
        if (form == 1u)
            return byte();
        if (form == 2u)
            return 0u;
        good_ = false;
        return 0u;
    }

    bool skipBitShort() {
        (void)bitShort();
        return good_;
    }

    bool skipBitLong() {
        (void)bitLong();
        return good_;
    }

    bool skipBitDouble() {
        const auto form = static_cast<std::uint8_t>(bits(2u));
        if (form == 0u)
            (void)bits(64u);
        else if (form == 3u)
            good_ = false;
        return good_;
    }

    bool skipRawDouble() {
        (void)bits(64u);
        return good_;
    }

    bool skip3BitDouble() {
        return skipBitDouble() && skipBitDouble() && skipBitDouble();
    }

    std::uint16_t objectType(DRW::Version version) {
        if (version <= DRW::AC1021)
            return bitShort();
        const auto form = static_cast<std::uint8_t>(bits(2u));
        if (form == 0u)
            return byte();
        if (form == 1u)
            return static_cast<std::uint16_t>(0x01F0u + byte());
        if (form == 2u)
            return rawShort();
        good_ = false;
        return 0u;
    }

    bool skipHandle() {
        const std::uint8_t header = byte();
        const unsigned size = header & 0x0Fu;
        if (size > 8u) {
            good_ = false;
            return false;
        }
        (void)bits(size * 8u);
        return good_;
    }

    bool skipLegacyText(const std::string& expected) {
        const std::uint16_t size = bitShort();
        if (size != expected.size() + 1u) {
            good_ = false;
            return false;
        }
        for (std::size_t index = 0; index < size; ++index) {
            const std::uint8_t value = byte();
            const std::uint8_t expectedByte = index == expected.size()
                ? 0u : static_cast<std::uint8_t>(expected[index]);
            if (value != expectedByte)
                good_ = false;
        }
        return good_;
    }

    bool skipUnicodeText(const std::string& expected) {
        const std::uint16_t size = bitShort();
        const std::size_t expectedUnits = expected.empty()
            ? 0u : expected.size() + 1u;
        if (!good_ || size != expectedUnits) {
            good_ = false;
            return false;
        }
        for (std::size_t index = 0; index < expectedUnits; ++index) {
            const std::uint16_t unit = static_cast<std::uint16_t>(byte())
                | static_cast<std::uint16_t>(byte() << 8u);
            const std::uint16_t expectedUnit = index == expected.size()
                ? 0u : static_cast<std::uint8_t>(expected[index]);
            if (unit != expectedUnit)
                good_ = false;
        }
        return good_;
    }

    bool r2007StringStreamBounds(std::size_t endBitOffset,
                                 std::size_t& startBitOffset,
                                 std::size_t& stringBitSize) {
        startBitOffset = 0u;
        stringBitSize = 0u;
        if (endBitOffset > limitBitOffset_ || endBitOffset < 17u
            || !seekBits(endBitOffset - 1u))
            return false;
        const bool hasStrings = bits(1u) != 0u;
        if (!good_)
            return false;
        if (!hasStrings) {
            startBitOffset = endBitOffset;
            return true;
        }

        if (!seekBits(endBitOffset - 17u))
            return false;
        std::uint64_t encodedSize = rawShort();
        std::size_t sizeEndBit = endBitOffset - 1u;
        if ((encodedSize & 0x8000u) != 0u) {
            if (endBitOffset < 33u
                || !seekBits(endBitOffset - 33u))
                return false;
            const std::uint64_t highSize = rawShort();
            if (!good_)
                return false;
            encodedSize = (encodedSize & 0x7FFFu) | (highSize << 15u);
            sizeEndBit = endBitOffset - 17u;
        }
        if (!good_ || encodedSize == 0u || sizeEndBit < 16u
            || encodedSize > sizeEndBit - 16u)
            return false;
        const std::size_t encodedBits =
            static_cast<std::size_t>(encodedSize);
        startBitOffset = sizeEndBit - 16u - encodedBits;
        // The declared bit range includes trailing pad bits;
        // its start is a bit position, not necessarily a byte boundary.
        // Owning callers consume their exact strings, then verify bounded
        // zero padding. Do not infer a fixed separator from generated frames.
        stringBitSize = encodedBits;
        return true;
    }

    bool skipStringPadding(std::size_t startBit, bool byteSizedCarrier) {
        if (!good_ || bitOffset_ < startBit || bitOffset_ > limitBitOffset_)
            return false;
        // Generated frames carry the string buffer in whole bytes, then
        // align the combined stream before its footer. Bound both phases
        // exactly, rather than accepting an arbitrary 14-bit allowance.
        const std::size_t carrierPadding = byteSizedCarrier
            ? (8u - ((bitOffset_ - startBit) & 7u)) & 7u : 0u;
        const std::size_t footerPadding = byteSizedCarrier
            ? (7u - (startBit & 7u)) & 7u
            : (7u - (bitOffset_ & 7u)) & 7u;
        if (limitBitOffset_ - bitOffset_ != carrierPadding + footerPadding)
            return false;
        while (bitOffset_ < limitBitOffset_) {
            if (bits(1u) != 0u || !good_)
                return false;
        }
        return true;
    }

private:
    const std::vector<std::uint8_t>& bytes_;
    std::size_t bitOffset_ {0};
    std::size_t limitBitOffset_ {0};
    bool good_ {true};
};

bool independentR2007StringFooterControls() {
    // Hand-pack the specification's bit fields, without dwgBufferW or the
    // production footer assembler/locator. Exercise every start-bit residue
    // and both the ordinary and extended (16+15-bit) size forms.
    for (const bool extended : {false, true}) {
     for (const bool byteSizedCarrier : {false, true}) {
      for (std::size_t residue = 0u; residue < 8u; ++residue) {
        std::vector<std::uint8_t> bytes;
        std::size_t bitCount = 0u;
        const auto put = [&](std::uint64_t value, unsigned count) {
            for (unsigned bit = count; bit != 0u; --bit) {
                if ((bitCount & 7u) == 0u)
                    bytes.push_back(0u);
                bytes.back() |= static_cast<std::uint8_t>(
                    ((value >> (bit - 1u)) & 1u)
                    << (7u - (bitCount & 7u)));
                ++bitCount;
            }
        };
        const auto shortWord = [&](std::uint16_t value) {
            put(value & 0xFFu, 8u);
            put(value >> 8u, 8u);
        };
        for (std::size_t bit = 0u; bit < 80u + residue; ++bit)
            put(0u, 1u);
        const std::size_t start = bitCount;
        const std::string text(extended ? 2050u : 1u, 'A');
        const auto units = static_cast<std::uint16_t>(text.size() + 1u);
        put(extended ? 0u : 1u, 2u);
        if (extended)
            shortWord(units);
        else
            put(units, 8u);
        for (const unsigned char unit : text)
            shortWord(unit);
        shortWord(0u);
        const auto textEnd = bitCount;
        if (byteSizedCarrier) {
            while (((bitCount - start) & 7u) != 0u)
                put(0u, 1u);
        }
        while ((bitCount & 7u) != 7u)
            put(0u, 1u);
        const auto encodedSize = bitCount - start;
        if (extended != (encodedSize > 0x7FFFu))
            return false;
        const auto footerStart = bitCount;
        if (extended)
            shortWord(static_cast<std::uint16_t>(encodedSize >> 15u));
        shortWord(static_cast<std::uint16_t>(
            (extended ? 0x8000u : 0u) | (encodedSize & 0x7FFFu)));
        put(1u, 1u);
        const auto matches = [&](const std::vector<std::uint8_t>& source,
                                 std::size_t end) {
            IndependentDwgBitCursor footer(source, end);
            std::size_t observedStart = 0u;
            std::size_t observedSize = 0u;
            if (!footer.r2007StringStreamBounds(end, observedStart, observedSize)
                || observedStart != start || observedSize != encodedSize)
                return false;
            IndependentDwgBitCursor strings(source, observedStart + observedSize);
            if (!strings.seekBits(observedStart)
                || !strings.skipUnicodeText(text))
                return false;
            return strings.skipStringPadding(observedStart, byteSizedCarrier);
        };
        const auto corruptBit = [](std::vector<std::uint8_t>& source,
                                   std::size_t bit) {
            source[bit / 8u] ^= static_cast<std::uint8_t>(
                1u << (7u - (bit & 7u)));
        };
        if ((bitCount & 7u) != 0u || !matches(bytes, bitCount))
            return false;
        auto corrupt = bytes;
        corruptBit(corrupt, start + 20u);
        if (matches(corrupt, bitCount))
            return false;
        corrupt = bytes;
        corruptBit(corrupt, footerStart);
        if (matches(corrupt, bitCount) || matches(bytes, bitCount - 1u))
            return false;
        if (textEnd != footerStart) {
            corrupt = bytes;
            corruptBit(corrupt, textEnd);
            if (matches(corrupt, bitCount))
                return false;
        }
      }
     }
    }
    return true;
}

bool independentSerializedHandleOccurrenceMatches(
        DRW::Version version, const std::vector<std::uint8_t>& frameBytes,
        const DRW::DwgObjectFrameReceipt& receipt,
        const DRW::DwgObjectHandleOccurrence& occurrence);

bool independentLayoutViewportCountMatches(
        DRW::Version version, const std::vector<std::uint8_t>& frameBytes,
        std::size_t prefixBytes, std::uint64_t frameBodyBytes,
        std::uint64_t handleBits, const DRW_Layout& expectedLayout) {
    if (prefixBytes > frameBytes.size()
        || frameBodyBytes > frameBytes.size() - prefixBytes
        || frameBodyBytes > std::numeric_limits<std::size_t>::max())
        return false;

    const auto bodyBegin = frameBytes.begin()
        + static_cast<std::ptrdiff_t>(prefixBytes);
    std::vector<std::uint8_t> serializedBody(
        bodyBegin, bodyBegin + static_cast<std::ptrdiff_t>(frameBodyBytes));
    IndependentDwgBitCursor headerCursor(serializedBody);
    if (headerCursor.objectType(version) != 82u || !headerCursor.good())
        return false;

    std::uint64_t dataBitSize = 0u;
    if (version > DRW::AC1014 && version < DRW::AC1024) {
        dataBitSize = headerCursor.rawLong();
        if (!headerCursor.good())
            return false;
    } else {
        if (handleBits == 0u || (handleBits & 7u) != 0u
            || handleBits / 8u > frameBodyBytes)
            return false;
        dataBitSize = (frameBodyBytes - handleBits / 8u) * 8u;
    }
    if (dataBitSize == 0u
        || dataBitSize > static_cast<std::uint64_t>(serializedBody.size()) * 8u
        || (version >= DRW::AC1021 && (dataBitSize & 7u) != 0u))
        return false;

    std::size_t bodyFieldLimit = static_cast<std::size_t>(dataBitSize);
    std::size_t stringStartBit = 0u;
    std::size_t stringEndBit = 0u;
    if (version >= DRW::AC1021) {
        IndependentDwgBitCursor footerCursor(serializedBody,
                                              bodyFieldLimit);
        std::size_t stringBitSize = 0u;
        if (!footerCursor.r2007StringStreamBounds(
                bodyFieldLimit, stringStartBit, stringBitSize)
            || !footerCursor.good() || stringBitSize == 0u
            || stringStartBit > bodyFieldLimit
            || stringBitSize > bodyFieldLimit - stringStartBit)
            return false;
        bodyFieldLimit = stringStartBit;
        stringEndBit = stringStartBit + stringBitSize;
    }

    IndependentDwgBitCursor dataCursor(serializedBody, bodyFieldLimit);
    if (dataCursor.objectType(version) != 82u || !dataCursor.good())
        return false;
    if (version > DRW::AC1014 && version < DRW::AC1024) {
        const std::uint32_t encodedDataBitSize = dataCursor.rawLong();
        if (!dataCursor.good() || encodedDataBitSize != dataBitSize)
            return false;
    }
    if (!dataCursor.skipHandle() || dataCursor.bitShort() != 0u
        || dataCursor.bitLong() != 0u)
        return false;
    if (version > DRW::AC1015 && dataCursor.bits(1u) != 0u)
        return false;  // xdictionary flag
    if (version > DRW::AC1024 && dataCursor.bits(1u) != 0u)
        return false;  // AC1027+ binary data flag

    IndependentDwgBitCursor stringCursor(serializedBody, stringEndBit);
    if (!stringCursor.seekBits(stringStartBit))
        return false;
    const auto skipText = [&](const std::string& expected) {
        return version > DRW::AC1018
            ? stringCursor.skipUnicodeText(expected)
            : dataCursor.skipLegacyText(expected);
    };
    if (!skipText(expectedLayout.pageSetupName)
        || !skipText(expectedLayout.printerConfig)
        || !dataCursor.skipBitShort())
        return false;
    for (int index = 0; index < 6; ++index) {
        if (!dataCursor.skipBitDouble())
            return false;
    }
    if (!skipText(expectedLayout.paperSize)
        || !dataCursor.skipBitDouble() || !dataCursor.skipBitDouble()
        || !dataCursor.skipBitShort() || !dataCursor.skipBitShort()
        || !dataCursor.skipBitShort())
        return false;
    for (int index = 0; index < 4; ++index) {
        if (!dataCursor.skipBitDouble())
            return false;
    }
    if (version >= DRW::AC1012 && version <= DRW::AC1015
        && !skipText(expectedLayout.plotViewName))
        return false;
    if (!dataCursor.skipBitDouble() || !dataCursor.skipBitDouble()
        || !skipText(expectedLayout.currentStyleSheet)
        || !dataCursor.skipBitShort() || !dataCursor.skipBitDouble()
        || !dataCursor.skipBitDouble() || !dataCursor.skipBitDouble())
        return false;
    if (version >= DRW::AC1018) {
        for (int index = 0; index < 3; ++index) {
            if (!dataCursor.skipBitShort())
                return false;
        }
    }
    if (!skipText(expectedLayout.name) || !dataCursor.skipBitLong()
        || !dataCursor.skipBitShort() || !dataCursor.skip3BitDouble())
        return false;
    for (int index = 0; index < 4; ++index) {
        if (!dataCursor.skipRawDouble())
            return false;
    }
    if (!dataCursor.skip3BitDouble() || !dataCursor.skip3BitDouble()
        || !dataCursor.skip3BitDouble() || !dataCursor.skipBitDouble()
        || !dataCursor.skipBitShort() || !dataCursor.skip3BitDouble()
        || !dataCursor.skip3BitDouble())
        return false;

    if (version >= DRW::AC1018) {
        const std::uint32_t parsedCount = dataCursor.bitLong();
        if (!dataCursor.good()
            || parsedCount != static_cast<std::uint32_t>(
                                  expectedLayout.viewportCount))
            return false;
    } else if (expectedLayout.viewportCount != 0) {
        return false;
    }

    // The source uses a BL count for the generated R2004+ profile. ODA
    // v5.4.1 labels the field RL; this generated-byte cursor verifies only
    // our current writer's stream placement and deliberately does not settle
    // that external byte-spec discrepancy.
    const std::size_t expectedDataEnd = version >= DRW::AC1021
        ? bodyFieldLimit : static_cast<std::size_t>(dataBitSize);
    if (!dataCursor.good() || dataCursor.bitOffset() > expectedDataEnd
        || expectedDataEnd - dataCursor.bitOffset() > 7u)
        return false;
    while (dataCursor.bitOffset() < expectedDataEnd) {
        if (dataCursor.bits(1u) != 0u || !dataCursor.good())
            return false;
    }

    if (version > DRW::AC1018) {
        // The object writer appends logical string bits directly, followed
        // only by combined-stream footer alignment; there is no byte-rounded
        // string carrier between those two portions.
        if (!stringCursor.skipStringPadding(stringStartBit, false))
            return false;
    }
    return dataCursor.good() && stringCursor.good();
}

bool independentLayoutDictionaryEntriesMatch(
        DRW::Version version,
        const DwgBlockRecordXrefWireTestAccess::LayoutDictionaryFrameProbe& probe,
        const std::vector<std::pair<std::string, std::uint32_t>>& expectedEntries) {
    const auto fail = [version](const char* stage) {
        std::cerr << "PAR-144 ACAD_LAYOUT dictionary walk failed for version "
                  << static_cast<int>(version) << " at " << stage << '\n';
        return false;
    };
    const std::vector<std::uint8_t>& frameBytes = probe.frame.bytes;
    const DRW::DwgObjectFrameReceipt& receipt = probe.receipt;
    if (!receipt.valid || receipt.version != version
        || receipt.objectHandle != probe.dictionaryHandle
        || probe.dictionaryHandle == 0u
        || probe.entries.size() != expectedEntries.size()
        || frameBytes.empty())
        return fail("receipt/input");

    dwgBuffer framePrefix(
        const_cast<std::uint8_t*>(frameBytes.data()), frameBytes.size());
    const std::int32_t bodyLengthSigned = framePrefix.getModularShort();
    std::uint64_t encodedHandleBits = 0u;
    if (version >= DRW::AC1024)
        encodedHandleBits = framePrefix.getUModularChar();
    const std::uint64_t prefixBytes = framePrefix.getPosition();
    if (!framePrefix.isGood() || bodyLengthSigned <= 0
        || prefixBytes == 0u || prefixBytes > frameBytes.size())
        return fail("frame prefix");

    const std::uint64_t bodyLength =
        static_cast<std::uint64_t>(bodyLengthSigned);
    std::uint64_t handleBytes = 0u;
    if (version >= DRW::AC1021) {
        if ((receipt.handleBitSize & 7u) != 0u)
            return fail("handle length alignment");
        handleBytes = version >= DRW::AC1024
            ? encodedHandleBits / 8u : receipt.handleBitSize / 8u;
        if (version >= DRW::AC1024
            && encodedHandleBits != receipt.handleBitSize)
            return fail("encoded handle length");
    }
    if (handleBytes > bodyLength
        || bodyLength > frameBytes.size() - prefixBytes
        || frameBytes.size() - prefixBytes - bodyLength != 2u)
        return fail("frame bounds");
    const std::uint64_t dataBytes = bodyLength - handleBytes;
    if (receipt.dataBitSize != dataBytes * 8u
        || receipt.handleBitSize != handleBytes * 8u)
        return fail("receipt stream sizes");

    const std::uint64_t crcOffset = prefixBytes + bodyLength;
    dwgBuffer crcReader(
        const_cast<std::uint8_t*>(frameBytes.data() + crcOffset), 2u);
    dwgBuffer framePayload(
        const_cast<std::uint8_t*>(frameBytes.data()),
        static_cast<std::size_t>(crcOffset));
    const std::uint16_t storedCrc = crcReader.getRawShort16();
    const std::uint16_t computedCrc = framePayload.crc8(
        0xC0C1u, 0, static_cast<std::int32_t>(crcOffset));
    if (!crcReader.isGood() || !framePayload.isGood()
        || storedCrc != computedCrc)
        return fail("frame CRC");

    const auto bodyBegin = frameBytes.begin()
        + static_cast<std::ptrdiff_t>(prefixBytes);
    const std::vector<std::uint8_t> serializedBody(
        bodyBegin,
        bodyBegin + static_cast<std::ptrdiff_t>(dataBytes));
    IndependentDwgBitCursor headerCursor(serializedBody);
    if (headerCursor.objectType(version) != DRW_Dictionary::kDwgFixedType
        || !headerCursor.good())
        return fail("object type");

    std::uint64_t dataBitSize = dataBytes * 8u;
    if (version > DRW::AC1014 && version < DRW::AC1024) {
        dataBitSize = headerCursor.rawLong();
        if (!headerCursor.good() || dataBitSize == 0u
            || dataBitSize > dataBytes * 8u)
            return fail("legacy object data size");
    }
    std::size_t bodyFieldLimit = static_cast<std::size_t>(dataBitSize);
    std::size_t stringStartBit = 0u;
    std::size_t stringEndBit = 0u;
    if (version >= DRW::AC1021) {
        IndependentDwgBitCursor footerCursor(
            serializedBody, bodyFieldLimit);
        std::size_t stringBitSize = 0u;
        if (!footerCursor.r2007StringStreamBounds(
                bodyFieldLimit, stringStartBit, stringBitSize)
            || !footerCursor.good() || stringBitSize == 0u
            || stringStartBit > bodyFieldLimit
            || stringBitSize > bodyFieldLimit - stringStartBit)
            return fail("R2007 string footer");
        bodyFieldLimit = stringStartBit;
        stringEndBit = stringStartBit + stringBitSize;
    }

    IndependentDwgBitCursor dataCursor(serializedBody, bodyFieldLimit);
    if (dataCursor.objectType(version) != DRW_Dictionary::kDwgFixedType
        || !dataCursor.good())
        return fail("object type/data cursor");
    if (version > DRW::AC1014 && version < DRW::AC1024
        && dataCursor.rawLong() != dataBitSize)
        return fail("object data size cursor");
    if (!dataCursor.skipHandle() || dataCursor.bitShort() != 0u
        || dataCursor.bitLong() != 0u)
        return fail("common object prefix");
    if (version > DRW::AC1015 && dataCursor.bits(1u) != 0u)
        return fail("xdictionary flag");
    if (version > DRW::AC1024 && dataCursor.bits(1u) != 0u)
        return fail("binary data flag");

    const std::uint32_t entryCount = dataCursor.bitLong();
    if (!dataCursor.good() || entryCount != expectedEntries.size())
        return fail("entry count");
    if (version > DRW::AC1014
        && (dataCursor.bitShort() != 1u || dataCursor.byte() != 0u))
        return fail("dictionary flags");

    IndependentDwgBitCursor stringCursor(serializedBody, stringEndBit);
    if (!stringCursor.seekBits(stringStartBit))
        return fail("R2007 string start");
    for (const auto& entry : expectedEntries) {
        const bool textMatches = version > DRW::AC1018
            ? stringCursor.skipUnicodeText(entry.first)
            : dataCursor.skipLegacyText(entry.first);
        if (!textMatches)
            return fail("serialized entry name");
    }

    const auto boundedPadding = [&fail](IndependentDwgBitCursor& cursor) {
        if (!cursor.good() || cursor.bitOffset() > cursor.limitBitOffset()
            || cursor.limitBitOffset() - cursor.bitOffset() > 7u) {
            std::cerr << "dictionary cursor offset=" << cursor.bitOffset()
                      << " limit=" << cursor.limitBitOffset() << '\n';
            return fail("entry stream padding");
        }
        while (cursor.bitOffset() < cursor.limitBitOffset()) {
            if (cursor.bits(1u) != 0u || !cursor.good())
                return fail("nonzero entry stream padding");
        }
        return cursor.good();
    };
    if (!boundedPadding(dataCursor)
        || (version >= DRW::AC1021
            && !stringCursor.skipStringPadding(stringStartBit, false)))
        return fail("entry stream padding");

    std::vector<std::uint32_t> observedChildren;
    std::size_t parentCount = 0u, extensionCount = 0u;
    for (const DRW::DwgObjectHandleOccurrence& occurrence
         : receipt.occurrences) {
        if (occurrence.objectHandle != probe.dictionaryHandle)
            return fail("non-dictionary handle occurrence");
        if (occurrence.token.reference == 0u) {
            if (occurrence.token.code != DRW::DwgHardOwnership || parentCount != 1u
                || !observedChildren.empty()
                || !independentSerializedHandleOccurrenceMatches(
                    version, frameBytes, receipt, occurrence))
                return fail("extension dictionary null role");
            ++extensionCount;
            continue;
        }
        if (occurrence.token.code == DRW::DwgNullReference
            && occurrence.token.reference == probe.dictionaryHandle)
            continue;
        if (occurrence.token.reference
            == DRW::DwgNamedObjectsDictionaryHandle) {
            if (occurrence.token.code != DRW::DwgSoftPointer
                || !independentSerializedHandleOccurrenceMatches(
                    version, frameBytes, receipt, occurrence))
                return fail("parent dictionary handle");
            ++parentCount;
            continue;
        }
        const auto expected = std::find_if(
            expectedEntries.cbegin(), expectedEntries.cend(),
            [&occurrence](const auto& entry) {
                return entry.second == occurrence.token.reference;
            });
        if (expected == expectedEntries.cend())
            return fail("unexpected child handle");
        if (occurrence.token.code != DRW::DwgSoftOwnership
            || !independentSerializedHandleOccurrenceMatches(
                version, frameBytes, receipt, occurrence))
            return fail("child handle token");
        observedChildren.push_back(
            static_cast<std::uint32_t>(occurrence.token.reference));
    }

    std::vector<std::uint32_t> expectedChildren;
    expectedChildren.reserve(expectedEntries.size());
    for (const auto& entry : expectedEntries)
        expectedChildren.push_back(entry.second);
    if (parentCount != 1u || extensionCount != 1u
        || observedChildren != expectedChildren)
        return fail("parent/child membership order");
    return true;
}

std::unique_ptr<dwgWriter> makeBlockRecordWireProbe(
    DRW::Version version, DRW_Header& header) {
    switch (version) {
    case DRW::AC1015:
        return std::unique_ptr<dwgWriter>(
            new dwgWriter15(nullptr, &header));
    case DRW::AC1018:
        return std::unique_ptr<dwgWriter>(
            new dwgWriter18(nullptr, &header));
    case DRW::AC1021:
        return std::unique_ptr<dwgWriter>(
            new dwgWriter21(nullptr, &header));
    case DRW::AC1024:
        return std::unique_ptr<dwgWriter>(
            new dwgWriter24(nullptr, &header));
    case DRW::AC1027:
        return std::unique_ptr<dwgWriter>(
            new dwgWriter27(nullptr, &header));
    case DRW::AC1032:
        return std::unique_ptr<dwgWriter>(
            new dwgWriter32(nullptr, &header));
    default:
        return {};
    }
}

bool independentBlockRecordXrefBitsMatch(
    DRW::Version version, const DRW_Block_Record& record) {
    DRW_Header header;
    std::unique_ptr<dwgWriter> probe =
        makeBlockRecordWireProbe(version, header);
    auto* concrete = dynamic_cast<dwgWriter15*>(probe.get());
    if (concrete == nullptr)
        return false;

    DwgBlockRecordWriteMetadata metadata;
    metadata.flags = record.flags;
    metadata.xrefUnloaded = record.xrefUnloaded;
    metadata.xrefIndex = record.xrefIndex;
    metadata.xrefPath = record.xrefPath;
    metadata.description = record.description;
    metadata.previewData = record.previewData;
    metadata.canExplode = record.canExplode;
    metadata.blockScaling = record.blockScaling;

    std::vector<std::uint8_t> body;
    if (!DwgBlockRecordXrefWireTestAccess::emitAndCapture(
            *concrete, 0x200u, record.name, record.basePoint,
            record.insUnits, metadata, body))
        return false;

    IndependentDwgBitCursor cursor(body);
    const std::uint16_t objectType = cursor.objectType(version);
    if (objectType != DRW::DwgBlockRecordObjectType) {
        std::cerr << "wire walk type " << objectType << '\n';
        return false;
    }
    if (version > DRW::AC1014 && version < DRW::AC1024)
        (void)cursor.rawLong(); // Object-data size in bits.
    if (!cursor.skipHandle() || cursor.bitShort() != 0u
        || cursor.bitLong() != 0u) {
        std::cerr << "wire walk common preamble\n";
        return false;
    }
    if (version > DRW::AC1015 && cursor.bits(1u) != 0u) {
        std::cerr << "wire walk xdict\n";
        return false;
    }
    if (version > DRW::AC1024 && cursor.bits(1u) != 0u) {
        std::cerr << "wire walk binary flag\n";
        return false;
    }
    if (version <= DRW::AC1018
        && !cursor.skipLegacyText(record.name)) {
        std::cerr << "wire walk name mismatch\n";
        return false;
    }

    bool xrefReference = false;
    std::uint16_t encodedXrefIndex = 0;
    bool xrefDependent = false;
    std::uint16_t resolved = 0;
    if (version > DRW::AC1018) {
        resolved = cursor.bitShort();
    } else {
        xrefReference = cursor.bits(1u) != 0u;
        encodedXrefIndex = cursor.bitShort();
        xrefDependent = cursor.bits(1u) != 0u;
    }
    const bool anonymous = cursor.bits(1u) != 0u;
    const bool hasAttributes = cursor.bits(1u) != 0u;
    const bool isXref = cursor.bits(1u) != 0u;
    const bool overlaid = cursor.bits(1u) != 0u;
    const bool wireUnloaded = version > DRW::AC1014
        ? cursor.bits(1u) != 0u : false;
    const bool expectedUnloaded = (record.flags & 4) != 0
        && record.xrefUnloaded;

    const bool matches = cursor.good()
        && (version > DRW::AC1018
                ? resolved == ((record.flags & 16) != 0 ? 256u : 0u)
                : xrefReference == ((record.flags & 64) != 0)
                    && encodedXrefIndex == (record.xrefIndex >= 0
                        ? static_cast<std::uint16_t>(record.xrefIndex + 1)
                        : 0u)
                    && xrefDependent == ((record.flags & 16) != 0))
        && anonymous == ((record.flags & 1) != 0)
        && hasAttributes == ((record.flags & 2) != 0)
        && isXref == ((record.flags & 4) != 0)
        && overlaid == ((record.flags & 8) != 0)
        && wireUnloaded == expectedUnloaded;
    if (!matches) {
        std::cerr << "wire walk fields version=" << static_cast<int>(version)
                  << " ref=" << xrefReference
                  << " index=" << encodedXrefIndex
                  << " dep=" << xrefDependent << " resolved=" << resolved
                  << " anon=" << anonymous << " attr=" << hasAttributes
                  << " xref=" << isXref << " overlay=" << overlaid
                  << " unloaded=" << wireUnloaded << " expectedIndex="
                  << (record.xrefIndex >= 0 ? record.xrefIndex + 1 : 0)
                  << " flags=" << record.flags << '\n';
    }
    return matches;
}

bool independentSerializedHandleOccurrenceMatches(
        DRW::Version version, const std::vector<std::uint8_t>& frameBytes,
        const DRW::DwgObjectFrameReceipt& receipt,
        const DRW::DwgObjectHandleOccurrence& occurrence) {
    dwgBuffer prefix(const_cast<std::uint8_t*>(frameBytes.data()),
                     frameBytes.size());
    const std::int32_t bodyLengthSigned = prefix.getModularShort();
    std::uint64_t encodedHandleBits = 0u;
    if (version >= DRW::AC1024)
        encodedHandleBits = prefix.getUModularChar();
    const std::uint64_t prefixBytes = prefix.getPosition();
    if (!prefix.isGood() || bodyLengthSigned <= 0 || prefixBytes == 0u)
        return false;

    const std::uint64_t bodyLength =
        static_cast<std::uint64_t>(bodyLengthSigned);
    std::uint64_t dataBytes = bodyLength;
    std::uint64_t handleBytes = 0u;
    if (version >= DRW::AC1021) {
        if ((receipt.handleBitSize & 7u) != 0u)
            return false;
        handleBytes = version >= DRW::AC1024
            ? encodedHandleBits / 8u : receipt.handleBitSize / 8u;
        if (version >= DRW::AC1024
            && encodedHandleBits != receipt.handleBitSize)
            return false;
        if (handleBytes > bodyLength)
            return false;
        dataBytes -= handleBytes;
    } else if (receipt.handleBitSize != 0u) {
        return false;
    }

    if (prefixBytes > frameBytes.size()
        || bodyLength > frameBytes.size() - prefixBytes
        || frameBytes.size() - prefixBytes - bodyLength != 2u)
        return false;
    const std::uint64_t crcOffset = prefixBytes + bodyLength;
    dwgBuffer crcReader(
        const_cast<std::uint8_t*>(frameBytes.data() + crcOffset), 2u);
    dwgBuffer framePayload(
        const_cast<std::uint8_t*>(frameBytes.data()),
        static_cast<std::size_t>(crcOffset));
    const std::uint16_t storedCrc = crcReader.getRawShort16();
    const std::uint16_t computedCrc = framePayload.crc8(
        0xC0C1u, 0, static_cast<std::int32_t>(crcOffset));
    if (!crcReader.isGood() || !framePayload.isGood()
        || storedCrc != computedCrc)
        return false;

    const bool handlesAreDetached = version >= DRW::AC1021;
    const DRW::DwgObjectSerializedSegment expectedSegment =
        handlesAreDetached
            && occurrence.stream == DRW::DwgObjectHandleStream::Handles
        ? DRW::DwgObjectSerializedSegment::Handles
        : DRW::DwgObjectSerializedSegment::Data;
    if (occurrence.serializedSegment != expectedSegment)
        return false;
    const bool handleSegment = expectedSegment
        == DRW::DwgObjectSerializedSegment::Handles;
    const std::uint64_t segmentBytes = handleSegment ? handleBytes : dataBytes;
    if (occurrence.token.endBit < occurrence.token.startBit
        || occurrence.token.endBit > segmentBytes * 8u
        || occurrence.token.startBit >= segmentBytes * 8u)
        return false;
    const std::uint8_t* segmentData = frameBytes.data() + prefixBytes
        + (handleSegment ? dataBytes : 0u);
    dwgBuffer tokenReader(
        const_cast<std::uint8_t*>(segmentData), segmentBytes);
    if (!tokenReader.setPosition(occurrence.token.startBit / 8u))
        return false;
    tokenReader.setBitPos(static_cast<std::uint8_t>(
        occurrence.token.startBit & 7u));
    const dwgHandle decoded = tokenReader.getHandle();
    const std::uint64_t decodedEndBit = tokenReader.getPosition() * 8u
        + tokenReader.getBitPos();
    return tokenReader.isGood()
        && decoded.code == occurrence.token.code
        && decoded.ref64 == occurrence.token.reference
        && decodedEndBit == occurrence.token.endBit;
}

bool independentBlockRecordLayoutHandleMatches(DRW::Version version) {
    DRW_Header header;
    std::unique_ptr<dwgWriter> probe =
        makeBlockRecordWireProbe(version, header);
    auto* concrete = dynamic_cast<dwgWriter15*>(probe.get());
    if (concrete == nullptr)
        return false;

    constexpr std::uint32_t blockRecordHandle = 0xA700u;
    constexpr std::uint32_t layoutHandle = 0xA701u;
    DwgBlockRecordWriteMetadata metadata;
    std::vector<std::uint8_t> frameBytes;
    DRW::DwgObjectFrameReceipt receipt;
    if (!DwgBlockRecordXrefWireTestAccess::emitBlockRecordAndCaptureFrame(
            *concrete, blockRecordHandle, "*Paper_Space7", DRW_Coord(), 0,
            metadata, {}, layoutHandle, frameBytes, receipt))
        return false;

    const DRW::DwgObjectHandleOccurrence* layoutReference = nullptr;
    std::size_t layoutReferenceCount = 0u;
    for (const DRW::DwgObjectHandleOccurrence& occurrence : receipt.occurrences) {
        if (occurrence.objectHandle == blockRecordHandle
            && occurrence.token.code == DRW::DwgHardPointer
            && occurrence.token.reference == layoutHandle) {
            layoutReference = &occurrence;
            ++layoutReferenceCount;
        }
    }
    if (layoutReferenceCount != 1u || layoutReference == nullptr)
        return false;

    const bool bytesMatch = independentSerializedHandleOccurrenceMatches(
        version, frameBytes, receipt, *layoutReference);
    if (!bytesMatch) {
        std::cerr << "BLOCK_RECORD layout handle bytes mismatch for version "
                  << static_cast<int>(version) << '\n';
        return false;
    }
    if (receipt.objectHandle != blockRecordHandle
        || receipt.version != version) {
        std::cerr << "BLOCK_RECORD layout frame receipt mismatch for version "
                  << static_cast<int>(version) << '\n';
        return false;
    }
    return true;
}

bool independentBlockRecordOwnedEntityHandlesMatch(DRW::Version version) {
    const auto fail = [version](const char* stage) {
        std::cerr << "BLOCK_RECORD owned-entity wire walk failed for version "
                  << static_cast<int>(version) << " at " << stage << '\n';
        return false;
    };
    DRW_Header header;
    std::unique_ptr<dwgWriter> probe =
        makeBlockRecordWireProbe(version, header);
    auto* concrete = dynamic_cast<dwgWriter15*>(probe.get());
    if (concrete == nullptr)
        return false;

    DwgBlockRecordXrefWireTestAccess::OwnedBlockFrameProbe emitted;
    if (!DwgBlockRecordXrefWireTestAccess::emitOwnedBlockFrameProbe(
            *concrete, emitted))
        return fail("writer-generated probe");

    const std::uint8_t expectedOwnerCode = version <= DRW::AC1015
        ? DRW::DwgSoftPointer : DRW::DwgHardOwnership;
    for (std::size_t index = 0; index < emitted.entityHandles.size(); ++index) {
        const std::uint32_t entityHandle = emitted.entityHandles[index];
        const DRW::DwgObjectFrameReceipt& entityReceipt =
            emitted.entityReceipts[index];
        const auto owner = std::find_if(
            entityReceipt.occurrences.cbegin(), entityReceipt.occurrences.cend(),
            [entityHandle, &emitted](
                    const DRW::DwgObjectHandleOccurrence& occurrence) {
                return occurrence.objectHandle == entityHandle
                    && occurrence.token.code == DRW::DwgSoftPointer
                    && occurrence.token.reference == emitted.blockRecordHandle;
            });
        const auto ownHandle = std::find_if(
            entityReceipt.occurrences.cbegin(), entityReceipt.occurrences.cend(),
            [entityHandle](
                    const DRW::DwgObjectHandleOccurrence& occurrence) {
                return occurrence.objectHandle == entityHandle
                    && occurrence.token.code == DRW::DwgNullReference
                    && occurrence.token.reference == entityHandle;
            });
        if (owner == entityReceipt.occurrences.cend()
            || ownHandle == entityReceipt.occurrences.cend()
            || std::count_if(entityReceipt.occurrences.cbegin(),
                             entityReceipt.occurrences.cend(),
                [entityHandle, &emitted](
                        const DRW::DwgObjectHandleOccurrence& occurrence) {
                    return occurrence.objectHandle == entityHandle
                        && occurrence.token.code == DRW::DwgSoftPointer
                        && occurrence.token.reference
                               == emitted.blockRecordHandle;
                }) != 1
            || std::count_if(entityReceipt.occurrences.cbegin(),
                             entityReceipt.occurrences.cend(),
                [entityHandle](
                        const DRW::DwgObjectHandleOccurrence& occurrence) {
                    return occurrence.objectHandle == entityHandle
                        && occurrence.token.code == DRW::DwgNullReference
                        && occurrence.token.reference == entityHandle;
                }) != 1
            || !independentSerializedHandleOccurrenceMatches(
                version, emitted.entityFrames[index].bytes,
                entityReceipt, *owner)
            || !independentSerializedHandleOccurrenceMatches(
                version, emitted.entityFrames[index].bytes,
                entityReceipt, *ownHandle))
            return fail("member owner/self handle bytes");
    }

    std::vector<std::uint32_t> observedEntityHandles;
    for (const DRW::DwgObjectHandleOccurrence& occurrence
         : emitted.blockRecordReceipt.occurrences) {
        if (occurrence.objectHandle != emitted.blockRecordHandle
            || std::find(emitted.entityHandles.cbegin(),
                         emitted.entityHandles.cend(),
                         occurrence.token.reference)
                   == emitted.entityHandles.cend())
            continue;
        if (occurrence.token.code != expectedOwnerCode
            || !independentSerializedHandleOccurrenceMatches(
                version, emitted.blockRecordFrame.bytes,
                emitted.blockRecordReceipt, occurrence))
            return fail("BLOCK_RECORD child-reference bytes");
        observedEntityHandles.push_back(
            static_cast<std::uint32_t>(occurrence.token.reference));
    }
    if (observedEntityHandles.size() != emitted.entityHandles.size()
        || !std::equal(observedEntityHandles.cbegin(),
                       observedEntityHandles.cend(),
                       emitted.entityHandles.cbegin()))
        return fail("child-reference order/identity");

    if (version > DRW::AC1015) {
        const std::vector<std::uint8_t>& frameBytes =
            emitted.blockRecordFrame.bytes;
        const DRW::DwgObjectFrameReceipt& receipt =
            emitted.blockRecordReceipt;
        dwgBuffer prefix(const_cast<std::uint8_t*>(frameBytes.data()),
                         frameBytes.size());
        const std::int32_t bodyLengthSigned = prefix.getModularShort();
        std::uint64_t encodedHandleBits = 0u;
        if (version >= DRW::AC1024)
            encodedHandleBits = prefix.getUModularChar();
        const std::uint64_t prefixBytes = prefix.getPosition();
        if (!prefix.isGood() || bodyLengthSigned <= 0
            || prefixBytes > frameBytes.size())
            return fail("modern count frame prefix");

        const std::uint64_t bodyLength =
            static_cast<std::uint64_t>(bodyLengthSigned);
        std::uint64_t handleBytes = 0u;
        if (version >= DRW::AC1021) {
            if ((receipt.handleBitSize & 7u) != 0u)
                return false;
            handleBytes = version >= DRW::AC1024
                ? encodedHandleBits / 8u : receipt.handleBitSize / 8u;
            if (version >= DRW::AC1024
                && encodedHandleBits != receipt.handleBitSize)
                return false;
        }
        if (handleBytes > bodyLength
            || bodyLength > frameBytes.size() - prefixBytes
            || frameBytes.size() - prefixBytes - bodyLength != 2u)
            return fail("modern count frame bounds");
        const std::uint64_t dataBytes = bodyLength - handleBytes;
        const auto dataBegin = frameBytes.cbegin()
            + static_cast<std::ptrdiff_t>(prefixBytes);
        const std::vector<std::uint8_t> serializedData(
            dataBegin, dataBegin + static_cast<std::ptrdiff_t>(dataBytes));
        IndependentDwgBitCursor cursor(serializedData);
        if (cursor.objectType(version) != DRW::DwgBlockRecordObjectType)
            return fail("modern count object type");
        if (version > DRW::AC1014 && version < DRW::AC1024)
            (void)cursor.rawLong(); // R2000/R2004 object-size stub.
        if (!cursor.skipHandle() || cursor.bitShort() != 0u
            || cursor.bitLong() != 0u)
            return fail("modern count common prefix");
        if (version > DRW::AC1015 && cursor.bits(1u) != 0u)
            return false;
        if (version > DRW::AC1024 && cursor.bits(1u) != 0u)
            return false;
        if (version <= DRW::AC1018
            && !cursor.skipLegacyText("PAR144_OWNER_LIST"))
            return fail("modern count block name");
        if (version > DRW::AC1018) {
            (void)cursor.bitShort(); // R2007+ resolved xref state.
        } else {
            (void)cursor.bits(1u);   // XREF reference.
            (void)cursor.bitShort(); // XREF index.
            (void)cursor.bits(1u);   // XREF dependent.
        }
        (void)cursor.bits(1u); // anonymous
        (void)cursor.bits(1u); // has attribute definitions
        const bool isXref = cursor.bits(1u) != 0u;
        const bool overlaid = cursor.bits(1u) != 0u;
        if (version > DRW::AC1014)
            (void)cursor.bits(1u); // unloaded XREF
        if (!cursor.good() || isXref || overlaid
            || cursor.bitLong() != emitted.entityHandles.size()
            || !cursor.good()) {
            std::cerr << "BLOCK_RECORD owned-object count mismatch for version "
                      << static_cast<int>(version) << '\n';
            return fail("modern count value");
        }
    }

    if (version == DRW::AC1015) {
        for (std::size_t index = 0; index < emitted.entityFrames.size(); ++index) {
            const auto& frame = emitted.entityFrames[index];
            dwgBuffer prefix(
                const_cast<std::uint8_t*>(frame.bytes.data()),
                frame.bytes.size());
            const std::int32_t frameBodyBytes = prefix.getModularShort();
            const std::size_t framePrefixBytes = prefix.getPosition();
            if (!prefix.isGood() || frameBodyBytes <= 0
                || framePrefixBytes >= frame.bytes.size()
                || !prefix.setPosition(framePrefixBytes))
                return fail("AC1015 entity frame prefix");
            const std::uint16_t objectType = prefix.getObjType(version);
            (void)prefix.getRawLong32(); // R2000 object-size placeholder.
            const dwgHandle ownHandle = prefix.getHandle();
            const std::uint16_t eedSize = prefix.getBitShort();
            const bool hasProxyGraphics = prefix.getBit();
            const std::uint8_t entityMode = prefix.get2Bits();
            const std::int32_t reactorCount = prefix.getBitLong();
            const bool noPrevNextLinks = prefix.getBit() != 0u;
            if (!prefix.isGood() || objectType != 19u
                || ownHandle.code != DRW::DwgNullReference
                || ownHandle.ref != emitted.entityHandles[index]
                || eedSize != 0u || hasProxyGraphics || entityMode != 0u
                || reactorCount != 0 || !noPrevNextLinks) {
                std::cerr << "AC1015 common prefix values: good="
                          << prefix.isGood() << " type=" << objectType
                          << " ownCode=" << static_cast<int>(ownHandle.code)
                          << " own=" << ownHandle.ref << " expected="
                          << emitted.entityHandles[index] << " eed=" << eedSize
                          << " proxy=" << hasProxyGraphics << " mode="
                          << static_cast<unsigned int>(entityMode)
                          << " reactors=" << reactorCount << " noLinks="
                          << noPrevNextLinks << '\n';
                return fail("AC1015 no-links entity common prefix");
            }
        }
    }

    const auto mapPosition = [&emitted](std::uint32_t handle) {
        return std::find_if(
            emitted.objectMap.cbegin(), emitted.objectMap.cend(),
            [handle](const std::pair<std::uint32_t, std::uint32_t>& entry) {
                return entry.first == handle;
            });
    };
    const auto firstPosition = mapPosition(emitted.entityHandles[0]);
    const auto secondPosition = mapPosition(emitted.entityHandles[1]);
    const auto blockRecordPosition = mapPosition(emitted.blockRecordHandle);
    const auto followingPosition = mapPosition(emitted.followingEntityHandle);
    const std::size_t mapSize = emitted.objectMap.size();
    if (firstPosition == emitted.objectMap.cend()
        || secondPosition == emitted.objectMap.cend()
        || blockRecordPosition == emitted.objectMap.cend()
        || followingPosition == emitted.objectMap.cend()
        || std::next(firstPosition) != secondPosition
        || std::next(secondPosition) != blockRecordPosition
        || std::next(blockRecordPosition) != followingPosition
        || emitted.entityFrames[0].endOffset != secondPosition->second
        || emitted.entityFrames[1].endOffset != blockRecordPosition->second
        || emitted.blockRecordFrame.endOffset != followingPosition->second
        || emitted.entityFrames[0].offset >= emitted.entityFrames[1].offset
        || emitted.entityFrames[1].offset >= emitted.blockRecordFrame.offset
        || emitted.blockRecordFrame.offset >= emitted.followingEntityFrame.offset
        || mapSize < 6u
        || emitted.blockRecordReceipt.objectHandle
               != emitted.blockRecordHandle
        || emitted.blockRecordReceipt.version != version
        || emitted.followingEntityReceipt.objectHandle
               != emitted.followingEntityHandle
        || emitted.followingEntityReceipt.version != version)
        return fail("adjacent frame identity and alignment");

    return true;
}

bool independentLayoutNullHandlesMatch(DRW::Version version, bool missing) {
    DRW_Header header;
    auto probe = makeBlockRecordWireProbe(version, header);
    auto* writer = dynamic_cast<dwgWriter15*>(probe.get());
    struct Layout : DRW_Layout { using DRW_Layout::encodeDwg; } layout;
    layout.handle = 0xA700u;
    layout.parentHandle = 0xA604u;
    layout.name = "Sheet";
    layout.paperSpaceBlockRecordHandle.ref = DRW::DwgPaperSpaceBlockRecordHandle;
    layout.setDwgCommonObjectState(0, missing ? 1 : 0, false);
    std::vector<std::uint8_t> bytes;
    DRW::DwgObjectFrameReceipt frame;
    dwgBufferW body, strings, handles;
    if (!writer || !DwgBlockRecordXrefWireTestAccess::emitLayoutAndCapture(
            *writer, layout, bytes, frame)
        || !layout.encodeDwg(version, &body, &strings, &handles))
        return false;

    // The file frame also includes the object's own handle before its refs.
    const auto& raw = handles.handleOccurrences();
    std::size_t i = 0;
    const auto match = [&](std::uint8_t role, std::uint32_t ref = 0u) {
        if (i >= raw.size() || i + 1u >= frame.occurrences.size())
            return false;
        const auto& standalone = raw[i];
        const auto& encoded = frame.occurrences[++i];
        return standalone.reference == ref && standalone.code == (ref ? role : 0u)
            && encoded.token.reference == ref && encoded.token.code == role
            && independentSerializedHandleOccurrenceMatches(version, bytes, frame, encoded);
    };
    return match(DRW::DwgSoftPointer, layout.parentHandle)
        && (missing || match(DRW::DwgHardOwnership))
        && (version < DRW::AC1018 || match(DRW::DwgHardPointer))
        && (version < DRW::AC1021 || match(DRW::DwgSoftPointer))
        && match(DRW::DwgSoftPointer, DRW::DwgPaperSpaceBlockRecordHandle)
        && match(DRW::DwgSoftPointer) && match(DRW::DwgHardPointer)
        && match(DRW::DwgHardPointer) && i == raw.size()
        && i + 1u == frame.occurrences.size();
}

bool independentLayoutViewportHandlesMatch(DRW::Version version) {
    DRW_Header header;
    std::unique_ptr<dwgWriter> probe =
        makeBlockRecordWireProbe(version, header);
    auto* concrete = dynamic_cast<dwgWriter15*>(probe.get());
    if (concrete == nullptr)
        return false;

    constexpr std::uint32_t layoutHandle = 0xA720u;
    constexpr std::uint32_t parentHandle = 0xA721u;
    constexpr std::uint32_t plotViewHandle = 0xA722u;
    constexpr std::uint32_t shadePlotHandle = 0xA723u;
    constexpr std::uint32_t baseUcsHandle = 0xA726u;
    constexpr std::uint32_t namedUcsHandle = 0xA727u;

    DRW_Layout layout;
    layout.handle = layoutHandle;
    layout.parentHandle = parentHandle;
    layout.pageSetupName = "PAR144_PAGE_SETUP";
    layout.printerConfig = "PAR144_PRINTER";
    layout.paperSize = "PAR144_PAPER";
    layout.plotViewName = "PAR144_PLOT_VIEW";
    layout.currentStyleSheet = "PAR144_STYLE_SHEET";
    layout.name = "PAR144_LAYOUT_VIEWPORTS";
    layout.plotViewHandle.ref = plotViewHandle;
    layout.shadePlotHandle.ref = shadePlotHandle;
    layout.baseUcsHandle.ref = baseUcsHandle;
    layout.namedUcsHandle.ref = namedUcsHandle;

    DwgBlockRecordXrefWireTestAccess::LayoutViewportFrameProbe emitted;
    if (!DwgBlockRecordXrefWireTestAccess::emitLayoutViewportFrameProbe(
            *concrete, layout, emitted)) {
        std::cerr << "LAYOUT actual viewport-frame probe failed for version "
                  << static_cast<int>(version) << '\n';
        return false;
    }
    const std::vector<std::uint8_t>& frameBytes = emitted.layoutFrame.bytes;
    const DRW::DwgObjectFrameReceipt& receipt = emitted.layoutReceipt;

    const std::uint8_t* frameStart = frameBytes.data();
    dwgBuffer framePrefix(const_cast<std::uint8_t*>(frameStart),
                          frameBytes.size());
    const std::int32_t bodyLengthSigned = framePrefix.getModularShort();
    std::uint64_t handleBits = 0u;
    if (version >= DRW::AC1024)
        handleBits = framePrefix.getUModularChar();
    const std::uint64_t prefixBytes = framePrefix.getPosition();
    if (!framePrefix.isGood() || bodyLengthSigned <= 0 || prefixBytes == 0u)
        return false;

    const std::uint64_t bodyLength =
        static_cast<std::uint64_t>(bodyLengthSigned);
    std::uint64_t dataBytes = bodyLength;
    std::uint64_t handleBytes = 0u;
    if (version >= DRW::AC1021) {
        handleBytes = version >= DRW::AC1024
            ? handleBits / 8u : receipt.handleBitSize / 8u;
        if (version >= DRW::AC1024
            && ((handleBits & 7u) != 0u
                || handleBits != receipt.handleBitSize))
            return false;
        if (version == DRW::AC1021
            && (receipt.handleBitSize & 7u) != 0u)
            return false;
        if (handleBytes > bodyLength)
            return false;
        dataBytes -= handleBytes;
    }
    const std::uint64_t crcOffset = prefixBytes + bodyLength;
    if (crcOffset + 2u != frameBytes.size()
        || prefixBytes > frameBytes.size()
        || bodyLength > frameBytes.size() - prefixBytes - 2u)
        return false;
    if (version <= DRW::AC1018
        ? receipt.dataBitSize != bodyLength * 8u
            || receipt.handleBitSize != 0u
        : receipt.dataBitSize != dataBytes * 8u
            || receipt.handleBitSize != handleBytes * 8u) {
        std::cerr << "LAYOUT data/handle receipt mismatch for version "
                  << static_cast<int>(version) << '\n';
        return false;
    }

    dwgBuffer storedCrcReader(
        const_cast<std::uint8_t*>(frameBytes.data() + crcOffset), 2u);
    const std::uint16_t storedCrc = storedCrcReader.getRawShort16();
    dwgBuffer framePayload(
        const_cast<std::uint8_t*>(frameBytes.data()),
        static_cast<std::size_t>(crcOffset));
    const std::uint16_t computedCrc = framePayload.crc8(
        0xC0C1u, 0, static_cast<std::int32_t>(crcOffset));
    if (!storedCrcReader.isGood() || !framePayload.isGood()
        || storedCrc != computedCrc)
        return false;

    if (!independentLayoutViewportCountMatches(
            version, frameBytes, static_cast<std::size_t>(prefixBytes),
            bodyLength, receipt.handleBitSize, layout)) {
        std::cerr << "LAYOUT independent DATA cursor mismatch for version "
                  << static_cast<int>(version) << '\n';
        return false;
    }

    const std::uint8_t expectedOwnerCode = version <= DRW::AC1015
        ? DRW::DwgSoftPointer : DRW::DwgHardOwnership;
    for (std::size_t index = 0; index < emitted.viewportHandles.size();
         ++index) {
        const std::uint32_t viewportHandle = emitted.viewportHandles[index];
        const DRW::DwgObjectFrameReceipt& viewportReceipt =
            emitted.viewportReceipts[index];
        const auto owner = std::find_if(
            viewportReceipt.occurrences.cbegin(),
            viewportReceipt.occurrences.cend(),
            [viewportHandle, &emitted](
                    const DRW::DwgObjectHandleOccurrence& occurrence) {
                return occurrence.objectHandle == viewportHandle
                    && occurrence.token.code == DRW::DwgSoftPointer
                    && occurrence.token.reference
                           == emitted.blockRecordHandle;
            });
        const auto ownHandle = std::find_if(
            viewportReceipt.occurrences.cbegin(),
            viewportReceipt.occurrences.cend(),
            [viewportHandle](
                    const DRW::DwgObjectHandleOccurrence& occurrence) {
                return occurrence.objectHandle == viewportHandle
                    && occurrence.token.code == DRW::DwgNullReference
                    && occurrence.token.reference == viewportHandle;
            });
        if (owner == viewportReceipt.occurrences.cend()
            || ownHandle == viewportReceipt.occurrences.cend()
            || !independentSerializedHandleOccurrenceMatches(
                version, emitted.viewportFrames[index].bytes,
                viewportReceipt, *owner)
            || !independentSerializedHandleOccurrenceMatches(
                version, emitted.viewportFrames[index].bytes,
                viewportReceipt, *ownHandle)) {
            std::cerr << "LAYOUT viewport owner/self frame mismatch for version "
                      << static_cast<int>(version) << " index=" << index
                      << '\n';
            return false;
        }
    }

    std::vector<std::uint32_t> observedOwnedViewports;
    for (const DRW::DwgObjectHandleOccurrence& occurrence
         : emitted.blockRecordReceipt.occurrences) {
        if (occurrence.objectHandle != emitted.blockRecordHandle
            || std::find(emitted.viewportHandles.cbegin(),
                         emitted.viewportHandles.cend(),
                         occurrence.token.reference)
                   == emitted.viewportHandles.cend())
            continue;
        if (occurrence.token.code != expectedOwnerCode
            || !independentSerializedHandleOccurrenceMatches(
                version, emitted.blockRecordFrame.bytes,
                emitted.blockRecordReceipt, occurrence))
            return false;
        observedOwnedViewports.push_back(
            static_cast<std::uint32_t>(occurrence.token.reference));
    }
    if (observedOwnedViewports.size() != emitted.viewportHandles.size()
        || !std::equal(observedOwnedViewports.cbegin(),
                       observedOwnedViewports.cend(),
                       emitted.viewportHandles.cbegin()))
        return false;

    using ExpectedReference = std::pair<std::uint32_t, std::uint8_t>;
    std::vector<ExpectedReference> expectedReferences;
    if (version >= DRW::AC1018)
        expectedReferences.emplace_back(plotViewHandle,
                                        DRW::DwgHardPointer);
    if (version > DRW::AC1018)
        expectedReferences.emplace_back(shadePlotHandle,
                                        DRW::DwgSoftPointer);
    expectedReferences.emplace_back(emitted.blockRecordHandle,
                                    DRW::DwgSoftPointer);
    expectedReferences.emplace_back(emitted.viewportHandles.back(),
                                    DRW::DwgSoftPointer);
    expectedReferences.emplace_back(baseUcsHandle, DRW::DwgHardPointer);
    expectedReferences.emplace_back(namedUcsHandle, DRW::DwgHardPointer);
    if (version >= DRW::AC1018) {
        for (std::uint32_t viewportHandle : emitted.viewportHandles)
            expectedReferences.emplace_back(viewportHandle,
                                            DRW::DwgSoftPointer);
    }

    std::vector<ExpectedReference> observedReferences;
    bool segmentsMatchVersion = true;
    bool tokensMatchBytes = true;
    for (const DRW::DwgObjectHandleOccurrence& occurrence
         : receipt.occurrences) {
        const bool handlesAreDetached = version >= DRW::AC1021;
        const DRW::DwgObjectSerializedSegment expectedSegment =
            handlesAreDetached
                && occurrence.stream == DRW::DwgObjectHandleStream::Handles
            ? DRW::DwgObjectSerializedSegment::Handles
            : DRW::DwgObjectSerializedSegment::Data;
        segmentsMatchVersion = segmentsMatchVersion
            && occurrence.serializedSegment == expectedSegment;
        const bool handleSegment = occurrence.serializedSegment
            == DRW::DwgObjectSerializedSegment::Handles;
        const std::uint64_t segmentBytes = handleSegment
            ? handleBytes : dataBytes;
        const std::uint8_t* segmentData = frameBytes.data() + prefixBytes
            + (handleSegment ? dataBytes : 0u);
        const bool tokenBounded = occurrence.objectHandle == layoutHandle
            && occurrence.token.endBit >= occurrence.token.startBit
            && occurrence.token.endBit <= segmentBytes * 8u
            && occurrence.token.startBit < segmentBytes * 8u;
        if (!tokenBounded) {
            tokensMatchBytes = false;
            continue;
        }
        dwgBuffer tokenReader(
            const_cast<std::uint8_t*>(segmentData), segmentBytes);
        const bool positioned = tokenReader.setPosition(
            occurrence.token.startBit / 8u);
        tokenReader.setBitPos(static_cast<std::uint8_t>(
            occurrence.token.startBit & 7u));
        const dwgHandle decoded = positioned ? tokenReader.getHandle()
                                             : dwgHandle{};
        const std::uint64_t decodedEndBit = tokenReader.getPosition() * 8u
            + tokenReader.getBitPos();
        tokensMatchBytes = tokensMatchBytes && positioned
            && tokenReader.isGood()
            && decoded.code == occurrence.token.code
            && decoded.ref64 == occurrence.token.reference
            && decodedEndBit == occurrence.token.endBit;

        const auto expected = std::find_if(
            expectedReferences.cbegin(), expectedReferences.cend(),
            [&occurrence](const ExpectedReference& reference) {
                return reference.first == occurrence.token.reference;
            });
        if (expected != expectedReferences.cend())
            observedReferences.emplace_back(
                static_cast<std::uint32_t>(occurrence.token.reference),
                occurrence.token.code);
    }

    const bool referenceOrderMatches =
        observedReferences == expectedReferences;
    const auto mapPosition = [&emitted](std::uint32_t handle) {
        return std::find_if(
            emitted.objectMap.cbegin(), emitted.objectMap.cend(),
            [handle](const std::pair<std::uint32_t, std::uint32_t>& entry) {
                return entry.first == handle;
            });
    };
    const auto firstViewportPosition =
        mapPosition(emitted.viewportHandles[0]);
    const auto secondViewportPosition =
        mapPosition(emitted.viewportHandles[1]);
    const auto blockRecordPosition = mapPosition(emitted.blockRecordHandle);
    const auto layoutPosition = mapPosition(layoutHandle);
    const auto followingPosition = mapPosition(emitted.followingEntityHandle);
    const bool framesAlign = firstViewportPosition != emitted.objectMap.cend()
        && secondViewportPosition != emitted.objectMap.cend()
        && blockRecordPosition != emitted.objectMap.cend()
        && layoutPosition != emitted.objectMap.cend()
        && followingPosition != emitted.objectMap.cend()
        && std::next(firstViewportPosition) == secondViewportPosition
        && std::next(secondViewportPosition) == blockRecordPosition
        && std::next(blockRecordPosition) == layoutPosition
        && std::next(layoutPosition) == followingPosition
        && emitted.viewportFrames[0].endOffset == secondViewportPosition->second
        && emitted.viewportFrames[1].endOffset == blockRecordPosition->second
        && emitted.blockRecordFrame.endOffset == layoutPosition->second
        && emitted.layoutFrame.endOffset == followingPosition->second;
    if (!(receipt.objectHandle == layoutHandle && receipt.version == version
          && receipt.classNumber == 82u && segmentsMatchVersion
          && tokensMatchBytes && referenceOrderMatches && framesAlign)) {
        std::cerr << "LAYOUT viewport/reference tail mismatch for version "
                  << static_cast<int>(version) << " (refs="
                  << observedReferences.size() << "/"
                  << expectedReferences.size() << ", segments="
                  << segmentsMatchVersion << ", tokens=" << tokensMatchBytes
                  << ", frames=" << framesAlign << ")\n";
        return false;
    }
    return true;
}

bool independentTwoLayoutViewportFramesMatch(DRW::Version version) {
    DRW_Header header;
    std::unique_ptr<dwgWriter> probe =
        makeBlockRecordWireProbe(version, header);
    auto* concrete = dynamic_cast<dwgWriter15*>(probe.get());
    if (concrete == nullptr)
        return false;

    constexpr std::uint32_t layoutDictionaryHandle = 0xA710u;

    DRW_Layout firstLayout;
    firstLayout.handle = 0xA720u;
    firstLayout.parentHandle = layoutDictionaryHandle;
    firstLayout.name = "PAR144_LAYOUT_FIRST";
    firstLayout.plotViewHandle.ref = 0xA722u;
    firstLayout.shadePlotHandle.ref = 0xA723u;
    firstLayout.baseUcsHandle.ref = 0xA726u;
    firstLayout.namedUcsHandle.ref = 0xA727u;
    DwgBlockRecordXrefWireTestAccess::LayoutViewportFrameProbe first;
    if (!DwgBlockRecordXrefWireTestAccess::emitLayoutViewportFrameProbe(
            *concrete, firstLayout, first))
        return false;

    DRW_Layout secondLayout;
    secondLayout.handle = 0xA740u;
    secondLayout.parentHandle = layoutDictionaryHandle;
    secondLayout.name = "PAR144_LAYOUT_SECOND";
    secondLayout.plotViewHandle.ref = 0xA742u;
    secondLayout.shadePlotHandle.ref = 0xA743u;
    secondLayout.baseUcsHandle.ref = 0xA746u;
    secondLayout.namedUcsHandle.ref = 0xA747u;
    DwgBlockRecordXrefWireTestAccess::LayoutViewportFrameProbe second;
    if (!DwgBlockRecordXrefWireTestAccess::emitLayoutViewportFrameProbe(
            *concrete, secondLayout, second))
        return false;

    DRW_Dictionary layoutDictionary;
    layoutDictionary.handle = layoutDictionaryHandle;
    layoutDictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
    layoutDictionary.cloning = 1;
    layoutDictionary.hardOwner = 0;
    layoutDictionary.m_entries = {
        {firstLayout.name, firstLayout.handle},
        {secondLayout.name, secondLayout.handle}};
    DwgBlockRecordXrefWireTestAccess::LayoutDictionaryFrameProbe dictionary;
    if (!DwgBlockRecordXrefWireTestAccess::emitLayoutDictionaryFrameProbe(
            *concrete, layoutDictionary, dictionary))
        return false;

    if (first.blockRecordHandle == second.blockRecordHandle
        || first.layoutFrame.offset >= second.viewportFrames[0].offset
        || first.viewportHandles[0] == second.viewportHandles[0]
        || first.viewportHandles[1] == second.viewportHandles[1])
        return false;

    const std::vector<std::pair<std::string, std::uint32_t>> expectedDictionaryEntries{
        {firstLayout.name, firstLayout.handle},
        {secondLayout.name, secondLayout.handle}};
    if (dictionary.entries.size() != expectedDictionaryEntries.size()
        || !std::equal(dictionary.entries.cbegin(), dictionary.entries.cend(),
            expectedDictionaryEntries.cbegin(),
            [](const DRW::DwgNamedObjectDictionaryEntry& actual,
               const std::pair<std::string, std::uint32_t>& expected) {
                return actual.name == expected.first
                    && actual.childHandle == expected.second;
            })
        || !independentLayoutDictionaryEntriesMatch(
            version, dictionary, expectedDictionaryEntries)) {
        std::cerr << "PAR-144 ACAD_LAYOUT dictionary bytes/membership mismatch for version "
                  << static_cast<int>(version) << '\n';
        return false;
    }

    const auto dictionaryMapPosition = std::find_if(
        dictionary.objectMap.cbegin(), dictionary.objectMap.cend(),
        [layoutDictionaryHandle](
                const std::pair<std::uint32_t, std::uint32_t>& entry) {
            return entry.first == layoutDictionaryHandle;
        });
    const auto dictionaryFollowingMapPosition = std::find_if(
        dictionary.objectMap.cbegin(), dictionary.objectMap.cend(),
        [&dictionary](
                const std::pair<std::uint32_t, std::uint32_t>& entry) {
            return entry.first == dictionary.followingEntityHandle;
        });
    const auto secondFollowingMapPosition = std::find_if(
        dictionary.objectMap.cbegin(), dictionary.objectMap.cend(),
        [&second](const std::pair<std::uint32_t, std::uint32_t>& entry) {
            return entry.first == second.followingEntityHandle;
        });
    if (dictionaryMapPosition == dictionary.objectMap.cend()
        || dictionaryFollowingMapPosition == dictionary.objectMap.cend()
        || secondFollowingMapPosition == dictionary.objectMap.cend()
        || std::next(secondFollowingMapPosition) != dictionaryMapPosition
        || std::next(dictionaryMapPosition) != dictionaryFollowingMapPosition
        || second.followingEntityFrame.endOffset
               != dictionaryMapPosition->second
        || dictionary.frame.endOffset
               != dictionaryFollowingMapPosition->second) {
        std::cerr << "PAR-144 ACAD_LAYOUT dictionary frame adjacency mismatch for version "
                  << static_cast<int>(version) << '\n';
        return false;
    }

    using Reference = std::pair<std::uint32_t, std::uint8_t>;
    const std::uint8_t expectedOwnerCode = version <= DRW::AC1015
        ? DRW::DwgSoftPointer : DRW::DwgHardOwnership;
    const auto validateGroup = [version, expectedOwnerCode,
                                layoutDictionaryHandle](
            const DRW_Layout& layout,
            const DwgBlockRecordXrefWireTestAccess::LayoutViewportFrameProbe& group,
            const DwgBlockRecordXrefWireTestAccess::LayoutViewportFrameProbe& other) {
        const auto fail = [version, &layout](const char* stage) {
            std::cerr << "PAR-144 multi-layout byte closure failed for version "
                      << static_cast<int>(version) << " layout=" << layout.name
                      << " at " << stage << '\n';
            return false;
        };
        const std::uint32_t layoutHandle =
            group.layoutReceipt.objectHandle;
        const std::uint32_t otherLayoutHandle =
            other.layoutReceipt.objectHandle;
        const std::size_t dictionaryParentCount = static_cast<std::size_t>(
            std::count_if(group.layoutReceipt.occurrences.cbegin(),
                          group.layoutReceipt.occurrences.cend(),
                [layoutHandle, layoutDictionaryHandle](
                        const DRW::DwgObjectHandleOccurrence& occurrence) {
                    return occurrence.objectHandle == layoutHandle
                        && occurrence.token.code == DRW::DwgSoftPointer
                        && occurrence.token.reference
                               == layoutDictionaryHandle;
                }));
        const auto dictionaryParent = std::find_if(
            group.layoutReceipt.occurrences.cbegin(),
            group.layoutReceipt.occurrences.cend(),
            [layoutHandle, layoutDictionaryHandle](
                    const DRW::DwgObjectHandleOccurrence& occurrence) {
                return occurrence.objectHandle == layoutHandle
                    && occurrence.token.code == DRW::DwgSoftPointer
                    && occurrence.token.reference == layoutDictionaryHandle;
            });
        if (dictionaryParentCount != 1u
            || dictionaryParent
                   == group.layoutReceipt.occurrences.cend()
            || !independentSerializedHandleOccurrenceMatches(
                version, group.layoutFrame.bytes, group.layoutReceipt,
                *dictionaryParent))
            return fail("LAYOUT parent dictionary token");
        std::unordered_set<std::uint32_t> ownHandles{
            group.blockRecordHandle, layoutHandle,
            group.viewportHandles[0], group.viewportHandles[1]};
        std::unordered_set<std::uint32_t> otherHandles{
            other.blockRecordHandle, otherLayoutHandle,
            other.viewportHandles[0], other.viewportHandles[1]};
        for (std::size_t index = 0; index < group.viewportHandles.size();
             ++index) {
            const std::uint32_t viewportHandle = group.viewportHandles[index];
            const DRW::DwgObjectFrameReceipt& receipt =
                group.viewportReceipts[index];
            const auto owner = std::find_if(
                receipt.occurrences.cbegin(), receipt.occurrences.cend(),
                [viewportHandle, &group](
                        const DRW::DwgObjectHandleOccurrence& occurrence) {
                    return occurrence.objectHandle == viewportHandle
                        && occurrence.token.code == DRW::DwgSoftPointer
                        && occurrence.token.reference
                               == group.blockRecordHandle;
                });
            const auto self = std::find_if(
                receipt.occurrences.cbegin(), receipt.occurrences.cend(),
                [viewportHandle](
                        const DRW::DwgObjectHandleOccurrence& occurrence) {
                    return occurrence.objectHandle == viewportHandle
                        && occurrence.token.code == DRW::DwgNullReference
                        && occurrence.token.reference == viewportHandle;
                });
            if (owner == receipt.occurrences.cend()
                || self == receipt.occurrences.cend()
                || std::count_if(receipt.occurrences.cbegin(),
                                 receipt.occurrences.cend(),
                    [viewportHandle, &group](
                            const DRW::DwgObjectHandleOccurrence& occurrence) {
                        return occurrence.objectHandle == viewportHandle
                            && occurrence.token.code == DRW::DwgSoftPointer
                            && occurrence.token.reference
                                   == group.blockRecordHandle;
                    }) != 1
                || !independentSerializedHandleOccurrenceMatches(
                    version, group.viewportFrames[index].bytes, receipt,
                    *owner)
                || !independentSerializedHandleOccurrenceMatches(
                    version, group.viewportFrames[index].bytes, receipt,
                    *self))
                return fail("viewport owner/self frame");
        }

        std::vector<std::uint32_t> blockOwnedViewports;
        std::size_t layoutAssociationCount = 0u;
        for (const DRW::DwgObjectHandleOccurrence& occurrence
             : group.blockRecordReceipt.occurrences) {
            if (otherHandles.count(static_cast<std::uint32_t>(
                    occurrence.token.reference)) != 0u)
                return fail("cross-layout block-owner reference");
            if (occurrence.token.reference == layoutHandle) {
                if (occurrence.token.code != DRW::DwgHardPointer
                    || !independentSerializedHandleOccurrenceMatches(
                        version, group.blockRecordFrame.bytes,
                        group.blockRecordReceipt, occurrence))
                    return fail("reciprocal LAYOUT association token");
                ++layoutAssociationCount;
                continue;
            }
            if (ownHandles.count(static_cast<std::uint32_t>(
                    occurrence.token.reference)) == 0u
                || occurrence.token.reference == group.blockRecordHandle)
                continue;
            if (occurrence.token.code != expectedOwnerCode
                || !independentSerializedHandleOccurrenceMatches(
                    version, group.blockRecordFrame.bytes,
                    group.blockRecordReceipt, occurrence))
                return fail("BLOCK_RECORD owned-frame token");
            blockOwnedViewports.push_back(
                static_cast<std::uint32_t>(occurrence.token.reference));
        }
        if (blockOwnedViewports.size() != group.viewportHandles.size()
            || !std::equal(blockOwnedViewports.cbegin(),
                           blockOwnedViewports.cend(),
                           group.viewportHandles.cbegin()))
            return fail("BLOCK_RECORD member identity/order");
        if (layoutAssociationCount != 1u)
            return fail("reciprocal LAYOUT association cardinality");

        std::vector<Reference> expectedReferences{
            {group.blockRecordHandle, DRW::DwgSoftPointer},
            {group.viewportHandles[1], DRW::DwgSoftPointer}};
        if (version >= DRW::AC1018) {
            expectedReferences.emplace_back(
                group.viewportHandles[0], DRW::DwgSoftPointer);
            expectedReferences.emplace_back(
                group.viewportHandles[1], DRW::DwgSoftPointer);
        }
        std::vector<Reference> observedReferences;
        for (const DRW::DwgObjectHandleOccurrence& occurrence
             : group.layoutReceipt.occurrences) {
            const std::uint32_t reference = static_cast<std::uint32_t>(
                occurrence.token.reference);
            if (otherHandles.count(reference) != 0u)
                return fail("cross-layout LAYOUT reference");
            if (reference == layoutHandle)
                continue; // The common object self-handle is not a graph edge.
            if (ownHandles.count(reference) == 0u)
                continue;
            observedReferences.emplace_back(reference,
                                             occurrence.token.code);
            if (!independentSerializedHandleOccurrenceMatches(
                    version, group.layoutFrame.bytes,
                    group.layoutReceipt, occurrence))
                return fail("LAYOUT actual-frame reference token");
        }
        if (observedReferences != expectedReferences)
            return fail("LAYOUT owner/viewport reference order");

        const auto mapPosition = [&group](std::uint32_t handle) {
            return std::find_if(
                group.objectMap.cbegin(), group.objectMap.cend(),
                [handle](const std::pair<std::uint32_t, std::uint32_t>& entry) {
                    return entry.first == handle;
                });
        };
        const auto firstViewport = mapPosition(group.viewportHandles[0]);
        const auto secondViewport = mapPosition(group.viewportHandles[1]);
        const auto blockRecord = mapPosition(group.blockRecordHandle);
        const auto layoutPosition = mapPosition(layoutHandle);
        const auto sentinel = mapPosition(group.followingEntityHandle);
        if (firstViewport == group.objectMap.cend()
            || secondViewport == group.objectMap.cend()
            || blockRecord == group.objectMap.cend()
            || layoutPosition == group.objectMap.cend()
            || sentinel == group.objectMap.cend()
            || std::next(firstViewport) != secondViewport
            || std::next(secondViewport) != blockRecord
            || std::next(blockRecord) != layoutPosition
            || std::next(layoutPosition) != sentinel
            || group.viewportFrames[0].endOffset != secondViewport->second
            || group.viewportFrames[1].endOffset != blockRecord->second
            || group.blockRecordFrame.endOffset != layoutPosition->second
            || group.layoutFrame.endOffset != sentinel->second)
            return fail("group frame adjacency/sentinel");
        return true;
    };

    return validateGroup(firstLayout, first, second)
        && validateGroup(secondLayout, second, first);
}

bool runBlockRecordLayoutAssociationControls() {
    if (!independentR2007StringFooterControls()) {
        std::cerr << "hand-packed R2007 independent string-footer controls failed\n";
        return false;
    }
    const std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    return std::all_of(versions.cbegin(), versions.cend(),
        [](DRW::Version version) {
            DRW_Header header;
            auto probe = makeBlockRecordWireProbe(version, header);
            auto* writer = dynamic_cast<dwgWriter15*>(probe.get());
            return writer != nullptr
                && DwgBlockRecordXrefWireTestAccess::
                    acceptsBlockRecordLayoutAssociation(*writer)
                && independentBlockRecordLayoutHandleMatches(version)
                && independentBlockRecordOwnedEntityHandlesMatch(version)
                && independentLayoutNullHandlesMatch(version, false)
                && (version < DRW::AC1018 || independentLayoutNullHandlesMatch(version, true))
                && independentLayoutViewportHandlesMatch(version)
                && independentTwoLayoutViewportFramesMatch(version);
        });
}

class XrefInsertCaptureReader final : public dx_iface {
public:
    std::vector<DRW_Insert> inserts;

    void addInsert(const DRW_Insert& data) override {
        inserts.push_back(data);
        dx_iface::addInsert(data);
    }
};
}
