#line 6998 "tests/hardening_tests.cpp"
namespace {
bool sameAdmissionDiagnostic(const DRW_OperationDiagnostic& a,
                             const DRW_OperationDiagnostic& b) {
    if (a.operation != b.operation || a.phase != b.phase || a.cause != b.cause
        || a.code != b.code || a.message != b.message || a.offset != b.offset
        || a.handle != b.handle || a.hasOffset != b.hasOffset
        || a.hasHandle != b.hasHandle || a.secondary.size() != b.secondary.size())
        return false;
    for (std::size_t i = 0; i < a.secondary.size(); ++i) {
        const auto& x = a.secondary[i];
        const auto& y = b.secondary[i];
        if (x.phase != y.phase || x.cause != y.cause || x.code != y.code
            || x.message != y.message || x.offset != y.offset || x.handle != y.handle
            || x.hasOffset != y.hasOffset || x.hasHandle != y.hasHandle)
            return false;
    }
    return true;
}

void testDxfOperationAdmission(TestContext& t) {
    const auto root = std::filesystem::temp_directory_path()
        / ("libdxfrw-admission-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directory(root, ec)) {
        t.expect(false, "admission scratch directory is exclusive");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup {root};
    const auto path = root / "drawing.dxf";
    const std::string filename = path.u8string();
    const auto putSource = [&]() {
        std::ofstream output(path, std::ios::binary);
        output << admissionDrawing();
        return output.good();
    };
    const auto bytes = [&]() {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };

    // Every whole-operation entry must reject before changing even diagnostics
    // or a writer's already-successful prefix. These are synchronous API tests,
    // not malformed-file or general concurrency/qualification controls.
    for (int outer = 0; outer < 3; ++outer) {
        for (int nested = 0; nested < 3; ++nested) {
            for (const bool binary : {false, true}) {
                t.expect(putSource(), "admission source is generated locally");
                if (outer == 1 && binary) {
                    dxfRW generator(filename.c_str());
                    AdmissionInterface source;
                    source.codec = &generator;
                    t.expect(generator.write(&source, DRW::AC1024, true)
                        && source.recordWrites,
                        "file-read admission has an actual binary source control");
                }
                dxfRW codec(filename.c_str());
                AdmissionInterface sink;
                sink.codec = &codec;
                int attempts = 0;
                sink.callback = [&]() {
                    ++attempts;
                    const auto diagnostic = codec.getLastDiagnostic();
                    const auto error = codec.getError();
                    const auto version = codec.getVersion();
                    const auto reader = codec.reader.get();
                    const auto writer = codec.writer.get();
                    const auto iface = codec.iface;
                    const auto next = codec.nextentity;
                    const auto headerVars = codec.header.vars;
                    const auto handles = codec.m_writingContext.sourceHandleToMintedMap;
                    const auto blocks = codec.blockMap;
                    const auto styles = codec.textStyleMap;
                    const auto highWater = codec.highWaterHandle();
                    const auto current = codec.currHandle;
                    const bool format = codec.binFile;
                    const bool extrusion = codec.applyExt;
                    const bool pending = codec.m_hasPendingEntityBoundary;
                    const bool writeFailed = codec.m_writeError;
                    const std::string destination = bytes();
                    FuzzInterface rejected;
                    std::string content = admissionDrawing();
                    const bool accepted = nested == 0
                        ? codec.readAscii(&rejected, true, content)
                        : nested == 1 ? codec.read(&rejected, true)
                                      : codec.write(&rejected, DRW::AC1015, !binary);
                    t.expect(!accepted, "same-instance whole operation rejects");
                    t.expect(!codec.readAscii(nullptr, true, content)
                        && !codec.read(nullptr, true)
                        && !codec.write(nullptr, DRW::UNKNOWNV, !binary),
                        "nested admission precedes argument/version validation");
                    t.expect(codec.reader.get() == reader && codec.writer.get() == writer
                        && codec.iface == iface && codec.getError() == error
                        && codec.getVersion() == version && codec.binFile == format
                        && codec.applyExt == extrusion
                        && codec.m_hasPendingEntityBoundary == pending
                        && codec.m_writeError == writeFailed
                        && codec.nextentity == next && codec.header.vars == headerVars
                        && codec.m_writingContext.sourceHandleToMintedMap == handles
                        && codec.blockMap == blocks && codec.textStyleMap == styles
                        && codec.highWaterHandle() == highWater && codec.currHandle == current
                        && sameAdmissionDiagnostic(codec.getLastDiagnostic(), diagnostic),
                        "nested rejection preserves outer cursors, identity maps and diagnostics");
                    t.expect(bytes() == destination,
                        "nested rejection does not publish over the destination");
                    dxfRW other("");
                    AdmissionInterface otherSink;
                    t.expect(other.readAscii(&otherSink, false, content)
                        && otherSink.lines.size() == 2u,
                        "different-instance operation is allowed within callback");
                };
                std::string content = admissionDrawing();
                const bool ok = outer == 0 ? codec.readAscii(&sink, false, content)
                    : outer == 1 ? codec.read(&sink, false)
                                 : codec.write(&sink, DRW::AC1024, binary);
                t.expect(ok && attempts == 1 && sink.recordWrites
                    && codec.getError() == DRW::BAD_NONE,
                    "outer operation completes after rejected nesting");
                sink.callback = {};
                sink.lines.clear();
                t.expect(codec.read(&sink, false) && sink.lines.size() == 2u
                    && sink.lines[0].basePoint.x == 1 && sink.lines[1].secPoint.z == 12,
                    "ASCII/binary destination and sequential file read preserve both LINEs");
            }
        }
    }

    dxfRW codec(filename.c_str());
    AdmissionInterface sink;
    sink.codec = &codec;
    std::string content = admissionDrawing();
    t.expect(!codec.readAscii(nullptr, false, content), "early invalid read rejects");
    t.expect(codec.readAscii(&sink, false, content), "early failure releases admission");
    t.expect(!codec.write(&sink, DRW::UNKNOWNV, false), "early invalid write rejects");
    t.expect(codec.write(&sink, DRW::AC1024, false), "valid write follows early failure");
    sink.callback = []() { throw std::runtime_error("admission read callback"); };
    sink.lines.clear();
    bool caught = false;
    try {
        (void)codec.readAscii(&sink, false, content);
    } catch (const std::runtime_error&) {
        caught = true;
    }
    t.expect(caught, "read callback exception retains existing propagation policy");
    sink.callback = {};
    sink.lines.clear();
    t.expect(codec.readAscii(&sink, false, content) && sink.lines.size() == 2u,
        "read callback exception releases admission for reuse");
    const auto previous = bytes();
    sink.callback = []() { throw std::runtime_error("admission write callback"); };
    t.expect(!codec.write(&sink, DRW::AC1024, false)
        && codec.getLastDiagnostic().cause == DRW::OperationCause::CallbackException
        && bytes() == previous,
        "write callback exception preserves classification and atomic destination");
    sink.callback = {};
    t.expect(codec.write(&sink, DRW::AC1024, true),
        "write callback exception releases admission for reuse");
}

void testCheckedArithmetic(TestContext& t) {
    std::uint64_t result = 0;
    t.expect(dwgSafety::add(1, 2, result) && result == 3,
             "checked add accepts ordinary values");
    t.expect(!dwgSafety::add((std::numeric_limits<std::uint64_t>::max)(), 1,
                             result),
             "checked add rejects overflow");
    t.expect(dwgSafety::multiply(3, 7, result) && result == 21,
             "checked multiply accepts ordinary values");
    t.expect(!dwgSafety::multiply((std::numeric_limits<std::uint64_t>::max)(),
                                  2, result),
             "checked multiply rejects overflow");
    const std::uint64_t maxByteOffset =
        (std::numeric_limits<std::uint64_t>::max)() / 8u;
    t.expect(dwgSafety::bitPosition(maxByteOffset, 7u, result)
                 && result == (std::numeric_limits<std::uint64_t>::max)(),
             "checked byte/bit position accepts its maximum representable value");
    t.expect(!dwgSafety::bitPosition(maxByteOffset + 1u, 0u, result)
                 && !dwgSafety::bitPosition(0u, 8u, result),
             "checked byte/bit position rejects multiplication overflow and invalid bit offsets");
    t.expect(dwgSafety::range(4, 6, 10) && !dwgSafety::range(5, 6, 10),
             "checked range enforces end bound");
    t.expect(dwgSafety::alignUp8(9, result) && result == 16,
             "checked alignment rounds up");
    t.expect(!dwgSafety::alignUp8((std::numeric_limits<std::uint64_t>::max)(),
                                  result),
             "checked alignment rejects overflow");

    t.expect(dwgSafety::validReactorCount(0)
                 && dwgSafety::validReactorCount(
                        static_cast<std::int32_t>(dwgSafety::MaxReactorCount))
                 && !dwgSafety::validReactorCount(-1)
                 && !dwgSafety::validReactorCount(
                        static_cast<std::int32_t>(dwgSafety::MaxReactorCount + 1u)),
             "reactor budget accepts only bounded nonnegative counts");
    t.expect(dwgSafety::validOwnedObjectCount(1, 2)
                 && !dwgSafety::validOwnedObjectCount(2, 2)
                 && !dwgSafety::validOwnedObjectCount(1, 0),
             "owned-object budget accounts for remaining bytes");
    t.expect(dwgSafety::sectionBufferCapacity(65, 2, 64, result)
                 && result == 128,
             "section capacity combines logical and written pages");
    t.expect(!dwgSafety::sectionBufferCapacity(
                  (std::numeric_limits<std::uint64_t>::max)(), 1, 64, result),
             "section capacity rejects size overflow");
}

class CountingPrinter final : public DRW::DebugPrinter {
public:
    explicit CountingPrinter(int& destructions) : m_destructions(destructions) {}
    ~CountingPrinter() override { ++m_destructions; }

private:
    int& m_destructions;
};

void testNullAndOwnershipContracts(TestContext& t) {
    bool constructed = true;
    try {
        dxfRW dxf(nullptr);
        dwgRW dwg(nullptr);
        t.expect(!dxf.write(nullptr, DRW::AC1015, false)
                     && dxf.getError() == DRW::BAD_UNKNOWN,
                 "DXF null interface is invalid argument");
        t.expect(!dwg.write(nullptr, DRW::AC1015, false)
                     && dwg.getError() == DRW::BAD_UNKNOWN,
                 "DWG null interface is invalid argument");
        t.expect(!dwg.read(nullptr, false) && dwg.getError() == DRW::BAD_UNKNOWN,
                 "DWG null read interface is invalid argument");
        t.expect(!dwg.readBuffer(nullptr, 0, nullptr, false)
                     && dwg.getError() == DRW::BAD_UNKNOWN,
                 "DWG null buffer/interface is invalid argument");
        t.expect(!dxf.write(nullptr, DRW::UNKNOWNV, false)
                     && dxf.getError() == DRW::BAD_VERSION,
                 "DXF unsupported version precedes null interface");
        t.expect(!dwg.write(nullptr, DRW::UNKNOWNV, false)
                     && dwg.getError() == DRW::BAD_VERSION,
                 "DWG unsupported version precedes null interface");
    } catch (...) {
        constructed = false;
    }
    t.expect(constructed, "null filename constructors do not throw");

    int destructions = 0;
    DRW::setCustomDebugPrinter(new CountingPrinter(destructions));
    DRW::setCustomDebugPrinter(nullptr);
    t.expect(destructions == 1,
             "replacing a custom debug printer destroys the owned instance");
    DRW::setCustomDebugPrinter(new CountingPrinter(destructions));
    DRW::setCustomDebugPrinter(nullptr);
    t.expect(destructions == 2,
             "null debug printer restores a usable default");
}

void testMalformedInMemoryInputs(TestContext& t) {
    std::uint32_t state = 0x13579BDFu;
#ifdef LIBDXFRW_LONG_FUZZ
    constexpr std::size_t iterations = 8192;
#else
    constexpr std::size_t iterations = 256;
#endif
    for (std::size_t iteration = 0; iteration < iterations; ++iteration) {
        const std::size_t length = iteration % 97;
        std::vector<std::uint8_t> bytes(length);
        for (std::uint8_t& value : bytes) {
            state = state * 1664525u + 1013904223u;
            value = static_cast<std::uint8_t>(state >> 24);
        }

        try {
            const std::string proxy(reinterpret_cast<const char*>(bytes.data()),
                                    bytes.size());
            const DRW_ProxyGraphicDecodeResult inspected =
                DRW_ProxyGraphicDecoder::inspect(proxy);
            t.expect(inspected.consumedByteCount <= bytes.size(),
                     "proxy inspection stays within input");

            DRW_SabData sab;
            t.expect(!drw_parseSab(bytes.data(), bytes.size(), sab),
                     "random SAB vector fails closed");

            const DRW_DataStorageSection storage =
                DRW_parseDataStorage(bytes.data(), bytes.size(), DRW::AC1027);
            t.expect(storage.sectionByteLength == bytes.size(),
                     "DataStorage reports bounded input length");
        } catch (...) {
            t.expect(false, "malformed in-memory vector does not throw");
        }
    }

    DRW_SabData nullSab;
    t.expect(!drw_parseSab(nullptr, 0, nullSab),
             "null SAB input fails closed");
    const DRW_DataStorageSection nullStorage =
        DRW_parseDataStorage(nullptr, 0, DRW::UNKNOWNV);
    t.expect(nullStorage.parseFailed && !nullStorage.diagnostics.empty(),
             "null DataStorage input yields a bounded diagnostic");
}

void testDxfReadFuzzSmoke(TestContext& t) {
#ifdef LIBDXFRW_LONG_FUZZ
    // The opt-in target expands the same deterministic generators for a
    // longer local campaign. It remains bounded and payload-free; the default
    // hardening target below stays small enough for the fast inner loop.
    constexpr std::size_t iterations = 65536;
    constexpr std::size_t maxLength = 1024;
#else
    // Keep this deterministic and bounded: it is an inner-loop safety lane,
    // not a substitute for the scheduled long external fuzz campaign.
    constexpr std::size_t iterations = 2048;
    constexpr std::size_t maxLength = 384;
#endif
    const std::string skeleton =
        "0\nSECTION\n2\nHEADER\n0\nENDSEC\n0\nSECTION\n"
        "2\nENTITIES\n0\nENDSEC\n0\nEOF\n";
    std::uint32_t state = 0xC001D00Du;
    for (std::size_t iteration = 0; iteration < iterations; ++iteration) {
        std::string content;
        if (iteration % 4 == 0) {
            content = skeleton;
            const std::size_t extra = iteration % 97;
            content.reserve(content.size() + extra);
            for (std::size_t index = 0; index < extra; ++index) {
                state = state * 1664525u + 1013904223u;
                content.push_back(static_cast<char>(' ' + (state % 95u)));
                if ((index % 7u) == 6u)
                    content.push_back('\n');
            }
        } else {
            const std::size_t length = (iteration * 37u) % maxLength;
            content.reserve(length);
            for (std::size_t index = 0; index < length; ++index) {
                state = state * 1664525u + 1013904223u;
                const std::uint8_t byte = static_cast<std::uint8_t>(state >> 24);
                // Mix arbitrary bytes with line-oriented delimiters so both
                // lexical and group-code recovery paths are exercised.
                content.push_back((index % 11u == 0u)
                                      ? '\n'
                                      : static_cast<char>(byte));
            }
        }

        FuzzInterface interface_;
        dxfRW reader(nullptr);
        try {
            (void)reader.readAscii(&interface_, false, content);
        } catch (...) {
            t.expect(false, "DXF parser fuzz input does not throw");
        }
    }
}

void testDwgReadFuzzSmoke(TestContext& t) {
    // Exercise the public in-memory DWG entry point as well.  Each vector is
    // discarded immediately; the lane is deliberately bounded so it remains
    // suitable for the fast inner loop and sanitizer jobs.
#ifdef LIBDXFRW_LONG_FUZZ
    constexpr std::size_t iterations = 16384;
    constexpr std::size_t maxLength = 512;
#else
    constexpr std::size_t iterations = 512;
    constexpr std::size_t maxLength = 256;
#endif
    constexpr std::array<std::array<std::uint8_t, 6>, 6> magics {{
        {{'A', 'C', '1', '0', '1', '5'}},
        {{'A', 'C', '1', '0', '1', '8'}},
        {{'A', 'C', '1', '0', '2', '1'}},
        {{'A', 'C', '1', '0', '2', '4'}},
        {{'A', 'C', '1', '0', '2', '7'}},
        {{'A', 'C', '1', '0', '3', '2'}},
    }};
    std::uint32_t state = 0xD06F00D5u;
    for (std::size_t iteration = 0; iteration < iterations; ++iteration) {
        const std::size_t length = 6u + ((iteration * 29u) % (maxLength - 5u));
        std::vector<std::uint8_t> bytes(length);
        const auto& magic = magics[iteration % magics.size()];
        std::copy(magic.begin(), magic.end(), bytes.begin());
        for (std::size_t index = 6; index < bytes.size(); ++index) {
            state = state * 1664525u + 1013904223u;
            bytes[index] = static_cast<std::uint8_t>(state >> 24);
        }
        // A few vectors retain a valid header but contain an all-zero tail;
        // this reaches different short-page and offset checks than arbitrary
        // bytes while remaining independent of any real drawing.
        if ((iteration % 8u) == 0u)
            std::fill(bytes.begin() + 6, bytes.end(), 0u);

        FuzzInterface interface_;
        dwgRW reader(nullptr);
        try {
            (void)reader.readBuffer(bytes.data(), bytes.size(), &interface_,
                                    false);
        } catch (...) {
            t.expect(false, "DWG parser fuzz input does not throw");
        }
    }
}

void testDxfReadAsciiResetsFormatState(TestContext& t) {
    std::string content =
        "0\nSECTION\n2\nLOCAL_REUSE\n260\n2147483647\n"
        "0\nENDSEC\n0\nEOF\n";
    FuzzInterface interface_;
    dxfRW reader(nullptr);
    reader.setBinary(true);
    t.expect(reader.readAscii(&interface_, false, content),
             "ASCII read remains usable after binary mode state");
    t.expect(interface_.rawSectionCount == 1u && interface_.rawSectionHasValues,
             "ASCII raw capture retains source values after binary reuse");
}

// Regression coverage for LibreCAD/libdxfrw#87: the old parser loop tested
// the original opener instead of each newly-read record, so its body never
// consumed an entity's 102 application-group payload.
void testEntityApplicationGroups(TestContext& t) {
    ExposedPoint point;
    const std::string nestedRecords =
        "102\n{CUSTOM_CONTROL\n"
        "1\nfixture payload\n"
        "102\n{NESTED\n"
        "481\nA\n"
        "102\n}\n"
        "102\n}\n"
        "10\n1.25\n20\n-2.5\n";
    const bool parsed = parseDxfRecords(point, nestedRecords);
    t.expect(parsed && point.appData.size() == 1u
                 && point.appData.front().size() == 6u
                 && point.basePoint.x == 1.25
                 && point.basePoint.y == -2.5,
             "entity parser consumes a nested DXF 102 application group");

    if (parsed && point.appData.size() == 1u) {
        const int expectedCodes[] = {102, 1, 102, 481, 102, 102};
        const char* expectedValues[] = {
            "CUSTOM_CONTROL", "fixture payload", "{NESTED", "A", "}", "}"};
        const auto& group = point.appData.front();
        std::size_t index = 0;
        bool shape = group.size() == 6u;
        for (const DRW_Variant& value : group) {
            if (index >= 6u || value.code() != expectedCodes[index]
                || value.type() != DRW_Variant::STRING
                || std::string(value.c_str()) != expectedValues[index]) {
                shape = false;
                break;
            }
            ++index;
        }
        t.expect(shape && index == 6u,
                 "entity application-group payload and markers retain order");
    }

    ExposedPoint reactors;
    const bool reactorsParsed = parseDxfRecords(
        reactors,
        "102\n{ACAD_REACTORS\n330\n80\n330\n81\n102\n}\n");
    t.expect(reactorsParsed && reactors.appData.size() == 1u
                 && reactors.reactorHandles.size() == 2u
                 && reactors.reactorHandles[0] == 0x80u
                 && reactors.reactorHandles[1] == 0x81u,
             "entity parser extracts ACAD_REACTORS handles from application data");

    ExposedPoint malformed;
    t.expect(!parseDxfRecords(malformed,
                              "102\n{UNTERMINATED\n1\npayload\n")
                 && malformed.appData.empty(),
             "entity parser rejects unterminated application groups transactionally");
}

void testDxfReadResetsHeaderState(TestContext& t) {
    std::string first =
        "999\nfirst-read-comment\n0\nSECTION\n2\nHEADER\n"
        "9\n$HANDSEED\n1\nAB\n0\nENDSEC\n0\nEOF\n";
    std::string second =
        "0\nSECTION\n2\nHEADER\n0\nENDSEC\n0\nEOF\n";
    dxfRW reader(nullptr);
    FuzzInterface firstInterface;
    FuzzInterface secondInterface;
    t.expect(reader.readAscii(&firstInterface, false, first),
             "first ASCII read establishes header state");
    t.expect(reader.readAscii(&secondInterface, false, second),
             "second ASCII read remains usable after header state");
    t.expect(firstInterface.headerCount == 1u
                 && firstInterface.headerComments == "first-read-comment",
             "first read publishes its own header comment");
    t.expect(secondInterface.headerCount == 1u
                 && secondInterface.headerComments.empty(),
             "second read does not inherit prior header comments");
}

void testDwgReadResetsVersionState(TestContext& t) {
    const std::array<std::uint8_t, 6> recognizedMagic {{
        'A', 'C', '1', '0', '2', '7'}};
    const std::array<std::uint8_t, 5> tooShort {{
        'A', 'C', '1', '0', '2'}};
    FuzzInterface interface_;
    dwgRW reader(nullptr);
    t.expect(!reader.readBuffer(recognizedMagic.data(), recognizedMagic.size(),
                                &interface_, false)
                 && reader.getVersion() == DRW::AC1027,
             "recognized DWG magic is retained for the failed parse");
    t.expect(!reader.readBuffer(tooShort.data(), tooShort.size(), &interface_,
                                false)
                 && reader.getVersion() == DRW::UNKNOWNV
                 && reader.getCodePage().empty(),
             "invalid DWG read does not expose stale version or code page");
}

void testDxfAggregateRecordBudget(TestContext& t) {
    std::string content =
        "0\nSECTION\n2\nLOCAL_BUDGET\n0\nENDSEC\n0\nEOF\n";
    FuzzInterface interface_;
    dxfRW reader(nullptr);
    reader.setDxfReadRecordBudget(3u);
    t.expect(!reader.readAscii(&interface_, false, content)
                 && reader.getError() == DRW::BAD_CODE_PARSED,
             "DXF aggregate record budget rejects an exhausted stream");
    const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
    t.expect(diagnostic.cause == DRW::OperationCause::ResourceLimit
                 && diagnostic.code == "dxf-record-budget",
             "DXF budget exhaustion exposes a resource diagnostic");

    std::string commentContent =
        "0\nSECTION\n2\nLOCAL_BUDGET\n0\nENDSEC\n"
        "999\nignored-after-section\n0\nEOF\n";
    dxfRW commentReader(nullptr);
    commentReader.setDxfReadRecordBudget(4u);
    FuzzInterface commentInterface;
    t.expect(!commentReader.readAscii(&commentInterface, false, commentContent)
                 && commentReader.getLastDiagnostic().cause
                        == DRW::OperationCause::ResourceLimit,
             "ignored DXF comments consume the aggregate record budget");

    std::string retry = content;
    reader.setDxfReadRecordBudget(16u);
    FuzzInterface retryInterface;
    t.expect(reader.readAscii(&retryInterface, false, retry)
                 && retryInterface.rawSectionCount == 1u
                 && reader.getError() == DRW::BAD_NONE
                 && reader.getLastDiagnostic().cause == DRW::OperationCause::None,
             "raising the DXF budget permits a clean same-facade retry");
}

void testRepeatedDxfRecordRobustness(TestContext& t) {
    constexpr std::size_t stressCount = 20000u;
    enum class Profile {
        Comments,
        Xdata,
        Wipeout,
        WipeoutRestartedCount,
        ImageClipOverLimit,
        WipeoutClipOverLimit,
        MLineValid,
        MLineLateCountMismatch,
        MLineDuplicateCount
    };

    class Capture final : public FuzzInterface {
    public:
        void addLine(const DRW_Line& line) override {
            lineHandles.push_back(line.handle);
            std::vector<std::pair<int, std::string>> values;
            values.reserve(line.extData.size());
            for (const auto& item : line.extData) {
                if (item != nullptr && item->type() == DRW_Variant::STRING)
                    values.emplace_back(item->code(), item->c_str());
            }
            xdataByLine.push_back(std::move(values));
        }
        void addWipeout(const DRW_Wipeout* value) override {
            ++wipeoutCount;
            wipeoutVertices = value != nullptr ? value->clipPath.size() : 0u;
        }
        void addImage(const DRW_Image* value) override {
            ++imageCount;
            imageVertices = value != nullptr ? value->clipPath.size() : 0u;
        }
        void addMLine(const DRW_MLine* value) override {
            ++mlineCount;
            mlineVertices = value != nullptr ? value->vertlist.size() : 0u;
        }

        std::vector<std::uint32_t> lineHandles;
        std::vector<std::vector<std::pair<int, std::string>>> xdataByLine;
        std::size_t wipeoutCount{0};
        std::size_t wipeoutVertices{0};
        std::size_t imageCount{0};
        std::size_t imageVertices{0};
        std::size_t mlineCount{0};
        std::size_t mlineVertices{0};
    };

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-repeated-dxf-records-" + std::to_string(nonce));
    std::error_code filesystemError;
    if (!std::filesystem::create_directory(directory, filesystemError)
        || filesystemError) {
        t.expect(false, "create isolated temporary directory for repeated DXF controls");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    const auto writeControl = [](const std::filesystem::path& path,
                                 bool binary, Profile profile) {
        std::ofstream output(path, std::ios::binary);
        if (!output)
            return false;
        if (binary)
            output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        writer->setVersion("AC1027", true);
        bool success = true;
        const auto string = [&writer, &success](int code, const std::string& value) {
            const bool written = writer->writeString(code, value);
            success = written && success;
        };
        const auto integer16 = [&writer, &success](int code, std::int16_t value) {
            const bool written = writer->writeInt16(code, value);
            success = written && success;
        };
        const auto integer32 = [&writer, &success](int code, std::int32_t value) {
            const bool written = writer->writeInt32(code, value);
            success = written && success;
        };
        const auto real = [&writer, &success](int code, double value) {
            const bool written = writer->writeDouble(code, value);
            success = written && success;
        };
        const auto boolean = [&writer, &success](int code, bool value) {
            const bool written = writer->writeBool(code, value);
            success = written && success;
        };
        const auto line = [&string, &real](const std::string& handle, double x) {
            string(0, "LINE"); string(5, handle);
            string(100, "AcDbEntity"); string(8, "0");
            string(100, "AcDbLine");
            real(10, x); real(20, x + 1.0);
            real(11, x + 2.0); real(21, x + 3.0);
        };
        const auto wipeout = [&string, &integer16, &integer32, &real, &boolean]() {
            string(0, "WIPEOUT"); string(5, "B0");
            string(100, "AcDbEntity"); string(8, "0");
            string(100, "AcDbWipeout"); integer32(90, 0);
            real(10, 0.0); real(20, 0.0); real(30, 0.0);
            real(11, 1.0); real(21, 0.0); real(31, 0.0);
            real(12, 0.0); real(22, 1.0); real(32, 0.0);
            real(13, 1.0); real(23, 1.0);
            string(340, "0"); integer16(70, 0);
            integer16(280, 0); integer16(281, 50);
            integer16(282, 50); integer16(283, 0);
            string(360, "0"); integer16(71, 2); integer32(91, 3);
            real(14, 0.0); real(24, 0.0);
            real(14, 1.0); real(24, 0.0);
            real(14, 0.0); real(24, 1.0);
            boolean(290, false);
        };
        const auto overLimitClipEntity = [&string, &integer16, &integer32, &real](
                bool wipeoutEntity) {
            string(0, wipeoutEntity ? "WIPEOUT" : "IMAGE");
            string(5, wipeoutEntity ? "B1" : "B2");
            string(100, "AcDbEntity"); string(8, "0");
            string(100, wipeoutEntity ? "AcDbWipeout" : "AcDbRasterImage");
            integer32(90, 0);
            real(10, 0.0); real(20, 0.0); real(30, 0.0);
            real(11, 1.0); real(21, 0.0); real(31, 0.0);
            real(12, 0.0); real(22, 1.0); real(32, 0.0);
            real(13, 1.0); real(23, 1.0);
            string(340, "0"); integer16(70, 0);
            integer16(280, 0); integer16(281, 50);
            integer16(282, 50); integer16(283, 0);
            string(360, "0"); integer16(71, 2);
            // Deliberately omit group 91: the parser must enforce the same
            // per-entity cap while appending repeated group-14/24 vertices.
            for (std::size_t i = 0; i <= DRW_Image::kMaxClipVertices; ++i) {
                real(14, static_cast<double>(i));
                real(24, static_cast<double>(i % 2u));
            }
        };
        const auto mline = [&string, &integer16, &real](Profile shape) {
            string(0, "MLINE"); string(5, "B0");
            string(100, "AcDbEntity"); string(8, "0");
            string(100, "AcDbMline");
            real(10, 0.0); real(20, 0.0); real(30, 0.0);
            real(210, 0.0); real(220, 0.0); real(230, 1.0);
            real(40, 1.0); integer16(70, 0); integer16(71, 0);
            integer16(72, 1);
            const bool countBeforeVertex = shape != Profile::MLineLateCountMismatch;
            if (countBeforeVertex)
                integer16(73, 1);
            real(11, 1.0); real(21, 0.0); real(31, 0.0);
            real(12, 1.0); real(22, 0.0); real(32, 0.0);
            real(13, 0.0); real(23, 1.0); real(33, 0.0);
            integer16(74, 1); real(41, 0.5); integer16(75, 0);
            if (shape == Profile::MLineLateCountMismatch)
                integer16(73, 2);
            else if (shape == Profile::MLineDuplicateCount)
                integer16(73, 2);
        };

        string(0, "SECTION"); string(2, "HEADER");
        string(9, "$ACADVER"); string(1, "AC1027"); string(0, "ENDSEC");
        string(0, "SECTION"); string(2, "ENTITIES");
        line("A1", 1.0);
        if (profile == Profile::Comments) {
            for (std::size_t i = 0; i < stressCount; ++i)
                string(999, "repeated-comment");
            line("A2", 2.0);
        } else if (profile == Profile::Xdata) {
            for (std::size_t i = 0; i < stressCount; ++i) {
                string(1001, "APP" + std::to_string(i));
                string(1000, std::to_string(i));
            }
            line("A2", 2.0);
        } else if (profile == Profile::Wipeout
                   || profile == Profile::WipeoutRestartedCount) {
            wipeout();
            if (profile == Profile::WipeoutRestartedCount) {
                for (std::size_t i = 0; i < stressCount; ++i)
                    integer32(91, 0);
            }
            line("A2", 2.0);
        } else if (profile == Profile::ImageClipOverLimit
                   || profile == Profile::WipeoutClipOverLimit) {
            overLimitClipEntity(profile == Profile::WipeoutClipOverLimit);
            line("A2", 2.0);
        } else {
            mline(profile);
            line("A2", 2.0);
        }
        string(0, "ENDSEC"); string(0, "EOF");
        success = success && !writer->hasWriteError();
        writer.reset();
        output.flush();
        return success && output.good();
    };

    for (const bool binary : {false, true}) {
        const auto path = directory / (binary ? "repeated-binary.dxf" : "repeated-ascii.dxf");
        const std::string filename = path.string();
        dxfRW reader(filename.c_str());

        if (!binary) {
            Capture commentCapture;
            const bool commentsWritten = writeControl(path, binary, Profile::Comments);
            const bool commentsRead = commentsWritten && reader.read(&commentCapture, false);
            const bool commentsPassed = commentsRead
                && commentCapture.lineHandles == std::vector<std::uint32_t>{0xA1u, 0xA2u}
                && commentCapture.xdataByLine.size() == 2u;
            const std::string commentMessage =
                "long ASCII post-SECTION comment run remains iterative and preserves both LINE callbacks (written="
                + std::to_string(commentsWritten)
                + ", read=" + std::to_string(commentsRead)
                + ", error=" + std::to_string(static_cast<int>(reader.getError()))
                + ", lines=" + std::to_string(commentCapture.lineHandles.size()) + ")";
            t.expect(commentsPassed, commentMessage.c_str());
        }

        Capture xdataCapture;
        t.expect(writeControl(path, binary, Profile::Xdata)
                     && reader.read(&xdataCapture, false)
                     && xdataCapture.lineHandles == std::vector<std::uint32_t>{0xA1u, 0xA2u}
                     && xdataCapture.xdataByLine.size() == 2u
                     && xdataCapture.xdataByLine.front().size() == stressCount * 2u,
                 "long XDATA application run preserves exact item count and following LINE");
        bool orderedXdata = xdataCapture.xdataByLine.size() == 2u
            && xdataCapture.xdataByLine.front().size() == stressCount * 2u;
        for (std::size_t i = 0; orderedXdata && i < stressCount; ++i) {
            const auto& app = xdataCapture.xdataByLine.front()[i * 2u];
            const auto& value = xdataCapture.xdataByLine.front()[i * 2u + 1u];
            const std::string expected = std::to_string(i);
            orderedXdata = app.first == 1001 && app.second == "APP" + expected
                && value.first == 1000 && value.second == expected;
        }
        t.expect(orderedXdata,
                 "long XDATA application run preserves every ordered app/value pair");

        for (const Profile malformedProfile : {
                 Profile::MLineLateCountMismatch,
                 Profile::MLineDuplicateCount}) {
            Capture malformedMline;
            const bool written = writeControl(path, binary, malformedProfile);
            const bool accepted = written && reader.read(&malformedMline, false);
            t.expect(written && !accepted
                         && reader.getError() == DRW::BAD_CODE_PARSED
                         && malformedMline.lineHandles
                             == std::vector<std::uint32_t>{0xA1u}
                         && malformedMline.mlineCount == 0u,
                     malformedProfile == Profile::MLineLateCountMismatch
                         ? "late MLINE line-count mismatch is rejected before callback"
                         : "repeated MLINE line count after allocated parameters is rejected before callback");
        }

        Capture validMline;
        const bool validMlineWritten =
            writeControl(path, binary, Profile::MLineValid);
        const bool validMlineRead = validMlineWritten
            && reader.read(&validMline, false);
        t.expect(validMlineRead
                     && validMline.lineHandles
                         == std::vector<std::uint32_t>{0xA1u, 0xA2u}
                     && validMline.mlineCount == 1u
                     && validMline.mlineVertices == 1u,
                 "same reader retries a valid MLINE and preserves the following LINE sentinel");

        Capture malformedWipeout;
        t.expect(writeControl(path, binary, Profile::WipeoutRestartedCount)
                     && !reader.read(&malformedWipeout, false)
                     && reader.getError() == DRW::BAD_CODE_PARSED
                     && malformedWipeout.lineHandles == std::vector<std::uint32_t>{0xA1u}
                     && malformedWipeout.wipeoutCount == 0u,
                 "restarted WIPEOUT clip counts fail boundedly before partial callback");

        for (const Profile overLimitProfile : {
                 Profile::ImageClipOverLimit,
                 Profile::WipeoutClipOverLimit}) {
            Capture overLimit;
            const bool written = writeControl(path, binary, overLimitProfile);
            const bool accepted = written && reader.read(&overLimit, false);
            const bool imageEntity =
                overLimitProfile == Profile::ImageClipOverLimit;
            t.expect(written && !accepted
                         && reader.getError() == DRW::BAD_CODE_PARSED
                         && overLimit.lineHandles
                             == std::vector<std::uint32_t>{0xA1u}
                         && overLimit.imageCount == 0u
                         && overLimit.wipeoutCount == 0u,
                     imageEntity
                         ? "IMAGE clipping rejects an over-limit vertex run before callback"
                         : "WIPEOUT clipping rejects an over-limit vertex run before callback");
        }

        Capture retry;
        t.expect(writeControl(path, binary, Profile::Wipeout)
                     && reader.read(&retry, false)
                     && retry.lineHandles == std::vector<std::uint32_t>{0xA1u, 0xA2u}
                     && retry.wipeoutCount == 1u && retry.wipeoutVertices == 3u,
                 "same reader retries a valid WIPEOUT and preserves the following LINE");
    }
}

// No get area: every logical extraction/lookahead crosses these hooks, so a
// rejected token cannot hide an unlimited drain behind a buffered test input.
class TokenCountingBuffer final : public std::streambuf {
public:
    explicit TokenCountingBuffer(std::string bytes, bool throwAtEnd = false)
        : bytes_(std::move(bytes)), throwAtEnd_(throwAtEnd) {}
    std::size_t consumed{0}, furthestLookahead{0};
protected:
    int_type underflow() override {
        furthestLookahead = std::max(furthestLookahead, consumed);
        if (consumed == bytes_.size()) {
            if (throwAtEnd_)
                throw std::runtime_error("intentional token I/O failure");
            return traits_type::eof();
        }
        return traits_type::to_int_type(bytes_[consumed]);
    }
    int_type uflow() override {
        const int_type value = underflow();
        if (!traits_type::eq_int_type(value, traits_type::eof()))
            ++consumed;
        return value;
    }
private:
    std::string bytes_;
    bool throwAtEnd_;
};

void testDxfTokenByteBudget(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const bool pointerOverload : {false, true}) {
            for (const std::size_t length : {0u, 7u, 8u, 9u}) {
                for (const bool terminated : {false, true}) {
                    const std::string value(length, 'x');
                    std::string payload = value;
                    if (terminated) payload += binary ? '\0' : '\n';
                    TokenCountingBuffer buffer(payload);
                    std::istream input(&buffer);
                    std::unique_ptr<dxfReader> reader = binary
                        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
                    reader->setTokenByteBudget(8);
                    std::string text;
                    const bool result = binary
                        ? (pointerOverload
                            ? static_cast<dxfReaderBinary&>(*reader).readString(&text)
                            : static_cast<dxfReaderBinary&>(*reader).readString())
                        : (pointerOverload
                            ? static_cast<dxfReaderAscii&>(*reader).readString(&text)
                            : static_cast<dxfReaderAscii&>(*reader).readString());
                    const bool expected = length <= 8 && (terminated || (!binary && length != 0));
                    t.expect(result == expected
                                 && reader->tokenByteBudgetExceeded() == (length > 8),
                             "token delimiter/EOF/exact-cap precede overflow in both string overloads");
                    if (expected)
                        t.expect(reader->getRawValue() == value
                                     && (!pointerOverload || text == value),
                                 "bounded string acquisition preserves exact admitted bytes");
                    t.expect(buffer.consumed == (length > 8 ? 8 : payload.size())
                                 && buffer.furthestLookahead <= (length > 8 ? 8 : payload.size()),
                             "token overflow does not consume the excess byte or drain its remainder");
                }
            }
        }
    }
    // Check the fixed scratch boundary, including a zero byte inside an ASCII
    // token: gcount, not a C-string length, defines what was acquired.
    for (const std::size_t length : {4095u, 4096u, 4097u}) {
        std::string value(length, 'x');
        value[1] = '\0';
        std::istringstream input(value + "\n");
        dxfReaderAscii reader(&input);
        reader.setTokenByteBudget(4096);
        std::string text;
        const bool result = reader.readString(&text);
        t.expect(result == (length <= 4096)
                     && reader.tokenByteBudgetExceeded() == (length > 4096)
                     && (!result || text == value),
                 "chunk boundaries and embedded ASCII NUL obey raw byte lengths");
    }
    for (const bool binary : {false, true}) {
        for (const std::size_t length : {4097u, 4098u}) {
            const std::string value(length, 'x');
            TokenCountingBuffer buffer(value + (binary ? '\0' : '\n'));
            std::istream input(&buffer);
            dxfReaderAscii ascii(&input);
            dxfReaderBinary bytes(&input);
            ascii.setTokenByteBudget(4097);
            bytes.setTokenByteBudget(4097);
            std::string text = "previous";
            const bool result = binary ? bytes.readString(&text) : ascii.readString(&text);
            t.expect(result == (length == 4097)
                         && (result ? text == value : text.empty())
                         && (binary ? bytes.tokenByteBudgetExceeded() : ascii.tokenByteBudgetExceeded()) == !result
                         && buffer.consumed == (result ? 4098u : 4097u)
                         && buffer.furthestLookahead <= buffer.consumed,
                     "successful two-chunk token at cap4097 and adjacent overflow are bounded");
        }
    }
    for (const bool binary : {false, true}) {
        for (const bool empty : {false, true}) {
            std::string payload = empty ? std::string{} : "x";
            payload += binary ? '\0' : '\n';
            TokenCountingBuffer buffer(payload);
            std::istream input(&buffer);
            std::string text;
            dxfReaderAscii ascii(&input);
            dxfReaderBinary bytes(&input);
            ascii.setTokenByteBudget(0);
            bytes.setTokenByteBudget(0);
            const bool result = binary ? bytes.readString(&text) : ascii.readString(&text);
            t.expect(result == empty && buffer.consumed == (empty ? 1u : 0u)
                         && (binary ? bytes.tokenByteBudgetExceeded() : ascii.tokenByteBudgetExceeded()) == !empty,
                     "zero token cap admits only an empty delimited value");
        }
    }
    for (const std::size_t length : {7u, 8u}) {
        std::istringstream input(std::string(length, 'x') + "\r\n");
        dxfReaderAscii reader(&input);
        reader.setTokenByteBudget(8);
        std::string text;
        t.expect(reader.readString(&text) == (length == 7)
                     && reader.tokenByteBudgetExceeded() == (length == 8)
                     && (length != 7 || text == std::string(7, 'x')),
                 "ASCII terminal CR consumes raw budget before normalization");
    }
    for (const int era : {0, 1, 2}) {
        for (const bool oversizedCode : {false, true}) {
            if (era != 0 && oversizedCode)
                continue; // Binary group codes are fixed-width, not tokens.
            std::string payload;
            if (era == 0)
                payload = oversizedCode ? "        1\nvalue\n" : "1\n" + std::string(64, 'x') + "\n0\nEOF\n";
            else {
                payload += '\1';
                if (era == 2) payload += '\0';
                payload += std::string(64, 'x');
                payload += '\0';
            }
            TokenCountingBuffer buffer(payload);
            std::istream input(&buffer);
            std::unique_ptr<dxfReader> reader;
            if (era == 0) reader = std::make_unique<dxfReaderAscii>(&input);
            else if (era == 1) reader = std::make_unique<dxfReaderBinaryR12>(&input);
            else reader = std::make_unique<dxfReaderBinary>(&input);
            reader->setTokenByteBudget(8);
            int code = -1;
            t.expect(!reader->readRec(&code) && reader->tokenByteBudgetExceeded()
                         && reader->type == dxfReader::INVALID && reader->getRawValue().empty()
                         && reader->getString().empty(),
                     "overlong code/value invalidates the record in ASCII and both binary eras");
            const std::size_t prefix = era == 0 ? (oversizedCode ? 0u : 2u) : static_cast<std::size_t>(era);
            const auto stopped = buffer.consumed;
            t.expect(stopped == prefix + 8 && !reader->readRec(&code)
                         && buffer.consumed == stopped && buffer.furthestLookahead <= stopped,
                     "a latched token failure prevents later record acquisition");
        }
    }
    for (const bool throws : {false, true}) {
        TokenCountingBuffer buffer("abc", true);
        std::istream input(&buffer);
        if (throws) input.exceptions(std::ios::badbit);
        dxfReaderAscii reader(&input);
        reader.setTokenByteBudget(3);
        std::string text;
        bool escaped = false, result = true;
        try { result = reader.readString(&text); }
        catch (const std::runtime_error&) { escaped = true; }
        t.expect(escaped == throws && (escaped || !result) && input.bad()
                     && !reader.tokenByteBudgetExceeded(),
                 "I/O failure at the cap retains stream exception-mask behavior, not ResourceLimit");
    }
    // Normative mask policy, independently of the STL's getline: failed text
    // is empty; zero-byte nonthrowing I/O failure adds failbit. badbit-mask
    // rethrows the original streambuf exception before that additional flag.
    for (const bool binary : {false, true}) {
        for (const std::size_t length : {0u, 1u, 3u}) {
            for (const auto mask : {std::ios::goodbit, std::ios::failbit,
                                    std::ios::badbit, std::ios::eofbit}) {
                TokenCountingBuffer buffer(std::string(length, 'x'), true);
                std::istream input(&buffer);
                input.exceptions(mask);
                dxfReaderAscii ascii(&input);
                dxfReaderBinary bytes(&input);
                ascii.setTokenByteBudget(64);
                bytes.setTokenByteBudget(64);
                std::string text = "previous";
                int thrown = 0;
                bool result = true;
                try { result = binary ? bytes.readString(&text) : ascii.readString(&text); }
                catch (const std::ios_base::failure&) { thrown = 1; }
                catch (const std::runtime_error&) { thrown = 2; }
                const bool zeroFail = length == 0 && mask != std::ios::badbit;
                const auto expectedState = std::ios::badbit
                    | (zeroFail ? std::ios::failbit : std::ios::goodbit);
                const int expectedThrow = mask == std::ios::badbit ? 2
                    : zeroFail && mask == std::ios::failbit ? 1 : 0;
                t.expect(thrown == expectedThrow && (thrown != 0 || !result)
                             && input.rdstate() == expectedState && text.empty()
                             && buffer.consumed == length && buffer.furthestLookahead == length
                             && !(binary ? bytes.tokenByteBudgetExceeded() : ascii.tokenByteBudgetExceeded()),
                         "zero/nonzero I/O masks preserve original exceptions and never ResourceLimit or failed text");
            }
        }
    }
    for (const int code : {10, 70, 90, 160, 290, 550}) {
        const std::string payload = std::to_string(code) + "\n000000001\n";
        for (const std::size_t cap : {8u, 9u}) {
            std::istringstream input(payload);
            dxfReaderAscii reader(&input);
            reader.setTokenByteBudget(cap);
            int actual = 0;
            const bool result = reader.readRec(&actual);
            t.expect(result == (cap == 9) && reader.tokenByteBudgetExceeded() == (cap == 8)
                         && (!result || (actual == code && reader.getRawValue() == "000000001")),
                     "numeric ASCII overloads and unknown codes share the same token cap");
        }
    }
    for (const bool binary : {false, true}) {
        for (const bool empty : {false, true}) {
            for (const auto mask : {std::ios::eofbit, std::ios::failbit}) {
                std::istringstream input(empty ? "" : "abc");
                input.exceptions(mask);
                std::string text;
                dxfReaderAscii ascii(&input);
                dxfReaderBinary bytes(&input);
                ascii.setTokenByteBudget(3);
                bytes.setTokenByteBudget(3);
                bool escaped = false, result = true;
                try { result = binary ? bytes.readString(&text) : ascii.readString(&text); }
                catch (const std::ios_base::failure&) { escaped = true; }
                const bool expectedThrow = mask == std::ios::eofbit || empty;
                t.expect(escaped == expectedThrow
                             && (escaped || result == (!binary && !empty))
                             && input.rdstate() == (std::ios::eofbit
                                 | (empty ? std::ios::failbit : std::ios::goodbit))
                             && (!escaped && result ? text == "abc" : text.empty())
                             && !(binary ? bytes.tokenByteBudgetExceeded() : ascii.tokenByteBudgetExceeded()),
                         "EOF exception masks and binary missing-NUL rejection retain getline policy");
            }
        }
    }
}

void testDxfInputByteBudget(TestContext& t) {
    TokenCountingBuffer zeroBuffer("x\n");
    std::istream zeroInput(&zeroBuffer);
    dxfReaderAscii zeroBudget(&zeroInput);
    zeroBudget.setInputByteBudget(0);
    t.expect(!zeroBudget.readString()
                 && zeroBudget.inputByteBudgetExceeded()
                 && zeroBudget.inputByteCount() == 0u
                 && zeroBuffer.consumed == 0u,
             "zero aggregate input budget rejects before consuming the first byte");

    const std::string asciiRecord = "70\n-4\n";
    for (const std::size_t budget : {5u, 6u, 7u}) {
        TokenCountingBuffer buffer(asciiRecord);
        std::istream input(&buffer);
        dxfReaderAscii reader(&input);
        reader.setInputByteBudget(budget);
        int code = 0;
        const bool parsed = reader.readRec(&code);
        const bool expected = budget >= asciiRecord.size();
        const std::size_t consumed = expected ? asciiRecord.size() : budget;
        t.expect(parsed == expected
                     && reader.inputByteCount() == consumed
                     && reader.inputByteBudgetExceeded() == !expected
                     && buffer.consumed == consumed
                     && (!parsed || (code == 70 && reader.getInt32() == -4)),
                 "ASCII input budget counts code/value delimiters and stops before an over-budget byte");
    }

    const std::string commentInput = "999\ncomment\n0\nSECTION\n";
    TokenCountingBuffer commentBuffer(commentInput);
    std::istream commentStream(&commentBuffer);
    dxfReaderAscii comments(&commentStream);
    comments.setIgnoreComments(true);
    comments.setInputByteBudget(12);
    int code = 0;
    t.expect(!comments.readRec(&code)
                 && comments.inputByteBudgetExceeded()
                 && comments.inputByteCount() == 12u
                 && comments.recordCount() == 2u
                 && commentBuffer.consumed == 12u,
             "ignored comments consume cumulative input bytes without draining or parsing the next record");

    const std::string binaryR13 = {static_cast<char>(70), 0,
                                   static_cast<char>(0xFC), static_cast<char>(0xFF)};
    for (const std::size_t budget : {3u, 4u, 5u}) {
        std::istringstream input(binaryR13);
        dxfReaderBinary reader(&input);
        reader.setInputByteBudget(budget);
        int parsedCode = 0;
        const bool parsed = reader.readRec(&parsedCode);
        const bool expected = budget >= binaryR13.size();
        t.expect(parsed == expected
                     && reader.inputByteCount() == (expected ? binaryR13.size() : 2u)
                     && reader.inputByteBudgetExceeded() == !expected
                     && (!parsed || (parsedCode == 70 && reader.getInt32() == -4)),
                 "binary R13 input budget counts code/payload widths and refuses an over-budget field before consuming it");
    }

    const std::string binaryR12 = {static_cast<char>(70),
                                   static_cast<char>(0xFC), static_cast<char>(0xFF)};
    std::istringstream r12Input(binaryR12);
    dxfReaderBinaryR12 r12(&r12Input);
    r12.setInputByteBudget(binaryR12.size());
    int r12Code = 0;
    t.expect(r12.readRec(&r12Code) && r12Code == 70 && r12.getInt32() == -4
                 && r12.inputByteCount() == binaryR12.size(),
             "binary R12 input budget counts the one-byte code and fixed-width value");

    const std::string binaryR12Extended = {
        static_cast<char>(255), static_cast<char>(0xE8), static_cast<char>(0x03),
        'x', '\0'};
    std::istringstream extendedInput(binaryR12Extended);
    dxfReaderBinaryR12 extended(&extendedInput);
    extended.setInputByteBudget(binaryR12Extended.size() - 1u);
    int extendedCode = 0;
    t.expect(!extended.readRec(&extendedCode)
                 && extended.inputByteBudgetExceeded()
                 && extended.inputByteCount() == binaryR12Extended.size() - 1u,
             "binary R12 extended group code and string NUL count once, with no excess byte consumed");

    const std::string binaryChunk = {
        static_cast<char>(54), 1, 2, static_cast<char>(0xAB), static_cast<char>(0xCD)};
    std::istringstream chunkInput(binaryChunk);
    dxfReaderBinary chunkReader(&chunkInput);
    chunkReader.setInputByteBudget(binaryChunk.size());
    int chunkCode = 0;
    t.expect(chunkReader.readRec(&chunkCode) && chunkCode == 310
                 && chunkReader.getString() == "ABCD"
                 && chunkReader.inputByteCount() == binaryChunk.size(),
             "binary chunk input budget includes the group code, length byte and payload");

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-input-budget-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    const std::string filename = path.string();
    for (const int era : {0, 1, 2}) {
        std::string wire = "0\nSECTION\n2\nLOCAL\n0\nENDSEC\n0\nEOF\n";
        if (era != 0) {
            wire = "AutoCAD Binary DXF\r\n";
            wire += static_cast<char>(26);
            wire += '\0';
            const auto appendRecord = [era, &wire](int groupCode,
                                                    const std::string& value) {
                if (era == 1 && groupCode >= 255) {
                    wire += static_cast<char>(255);
                    wire += static_cast<char>(groupCode & 255);
                    wire += static_cast<char>(groupCode >> 8);
                } else {
                    wire += static_cast<char>(groupCode & 255);
                    if (era == 2)
                        wire += static_cast<char>(groupCode >> 8);
                }
                wire += value;
                wire += '\0';
            };
            appendRecord(0, "SECTION");
            appendRecord(2, "LOCAL");
            appendRecord(0, "ENDSEC");
            appendRecord(0, "EOF");
        }
        {
            std::ofstream output(path, std::ios::binary);
            output.write(wire.data(), static_cast<std::streamsize>(wire.size()));
        }
        dxfRW codec(filename.c_str());
        t.expect(codec.dxfReadInputByteBudget()
                     == DRW::kDefaultDxfReadInputByteBudget,
                 "facade publishes the declared one-GiB aggregate input default");
        codec.setDxfReadInputByteBudget(wire.size() - 1u);
        FuzzInterface rejected;
        t.expect(!codec.read(&rejected, false)
                     && codec.getError() == DRW::BAD_CODE_PARSED
                     && codec.getLastDiagnostic().cause == DRW::OperationCause::ResourceLimit
                     && codec.getLastDiagnostic().code == "dxf-input-byte-budget",
                 "file-backed ASCII/binary readers report aggregate input exhaustion distinctly");
        for (const std::size_t budget : {wire.size(), wire.size() + 1u}) {
            codec.setDxfReadInputByteBudget(budget);
            FuzzInterface accepted;
            t.expect(codec.read(&accepted, false)
                         && codec.getError() == DRW::BAD_NONE
                         && codec.getLastDiagnostic().cause == DRW::OperationCause::None,
                     "exact/raised input budgets clear failure state on same-facade retry across ASCII/R12/R13 DXF");
        }
    }

    std::string memoryAscii = "0\nSECTION\n2\nLOCAL\n0\nENDSEC\n0\nEOF\n";
    dxfRW memoryCodec(nullptr);
    memoryCodec.setDxfReadInputByteBudget(memoryAscii.size());
    FuzzInterface memoryAccepted;
    t.expect(memoryCodec.readAscii(&memoryAccepted, false, memoryAscii),
             "in-memory ASCII input is charged through its generated reader as well");
    memoryCodec.setDxfReadInputByteBudget(memoryAscii.size() - 1u);
    FuzzInterface memoryRejected;
    t.expect(!memoryCodec.readAscii(&memoryRejected, false, memoryAscii)
                 && memoryCodec.getLastDiagnostic().code == "dxf-input-byte-budget",
             "in-memory ASCII shares the cumulative acquisition budget and diagnostic");
}

void testDxfOwnedSnapshotBudget(TestContext& t) {
    const std::string source = admissionDrawing();
    std::string content = source;
    dxfRW codec(nullptr);
    t.expect(codec.dxfReadRetainedByteBudget()
                     == DRW::kDefaultDxfReadRetainedByteBudget,
             "facade publishes the aggregate retained-byte default");
    codec.setDxfReadRetainedByteBudget(source.size() - 1u);
    AdmissionInterface rejected;
    rejected.codec = &codec;
    t.expect(!codec.readAscii(&rejected, false, content)
                 && rejected.lines.empty()
                 && codec.getError() == DRW::BAD_CODE_PARSED
                 && codec.getLastDiagnostic().cause
                        == DRW::OperationCause::ResourceLimit
                 && codec.getLastDiagnostic().code
                        == "dxf-retained-byte-budget"
                 && !codec.m_readInputByteBudgetActive,
             "snapshot cap rejects before stream copy and before any callback");

    codec.setDxfReadRetainedByteBudget(source.size() + 48u);
    content = source;
    AdmissionInterface isolated;
    isolated.codec = &codec;
    isolated.callback = [&content]() { content = "0\nEOF\n"; };
    t.expect(codec.readAscii(&isolated, false, content)
                 && isolated.lines.size() == 2u
                 && isolated.lines[0].basePoint.x == 1.0
                 && isolated.lines[1].basePoint.x == 7.0
                 && content == "0\nEOF\n",
             "exact instrumented snapshot/token budget preserves callback-time source mutation isolation");

    dxfRW interrupted(nullptr);
    interrupted.setDxfReadRetainedByteBudget(source.size() + 48u);
    content = source;
    AdmissionInterface throwing;
    throwing.codec = &interrupted;
    throwing.callback = []() { throw std::runtime_error("snapshot callback throw"); };
    bool caught = false;
    try {
        (void)interrupted.readAscii(&throwing, false, content);
    } catch (const std::runtime_error&) {
        caught = true;
    }
    dxfReader* const staleReader = interrupted.reader.get();
    const auto staleBudget = staleReader != nullptr
        ? staleReader->retainedByteBudget()
        : std::shared_ptr<DxfReadRetainedBudget>{};
    t.expect(caught && throwing.lines.size() == 1u && staleReader != nullptr
                 && staleBudget != nullptr && staleBudget->used() > 0u
                 && !interrupted.m_readInputByteBudgetActive,
             "throwing callback releases the snapshot lease but retains and charges stale reader text safely");

    interrupted.setDxfReadRetainedByteBudget(source.size() - 1u);
    AdmissionInterface staleRejected;
    staleRejected.codec = &interrupted;
    t.expect(!interrupted.readAscii(&staleRejected, false, content)
                 && interrupted.reader.get() == staleReader
                 && staleRejected.lines.empty()
                 && interrupted.getLastDiagnostic().code
                        == "dxf-retained-byte-budget",
             "snapshot rejection does not dereference or replace an interrupted operation's reader");
    interrupted.setDxfReadRetainedByteBudget(source.size() + 48u);
    AdmissionInterface retry;
    retry.codec = &interrupted;
    t.expect(interrupted.readAscii(&retry, false, content)
                 && retry.lines.size() == 2u
                 && staleBudget->used() == 0u
                 && interrupted.getLastDiagnostic().cause
                        == DRW::OperationCause::None,
             "raising the retained budget recovers the same facade after snapshot rejection");
}

void testDxfReaderRecordTextBudget(TestContext& t) {
    const std::string ascii = "1\nabcdefgh\n1\nz\n";
    {
        std::istringstream input(ascii);
        dxfReaderAscii reader(&input);
        auto budget = std::make_shared<DxfReadRetainedBudget>(48u);
        reader.setRetainedByteBudget(budget);
        int code = 0;
        const bool first = reader.readRec(&code);
        const std::size_t firstUsed = budget->used();
        const bool second = reader.readRec(&code);
        const std::size_t secondUsed = budget->used();
        const bool eof = !reader.readRec(&code);
        t.expect(first && firstUsed == 48u && second && secondUsed == 6u
                     && eof && budget->used() == 0u,
                 "ASCII strData/rawData and worst-case decoded output are charged together and released at the next record");
    }
    {
        std::istringstream input(ascii);
        dxfReaderAscii reader(&input);
        auto budget = std::make_shared<DxfReadRetainedBudget>(47u);
        reader.setRetainedByteBudget(budget);
        int code = 0;
        t.expect(!reader.readRec(&code) && budget->exceeded()
                     && budget->used() == 0u,
                 "ASCII decoded-output headroom is rejected before parser use and partial token charge rolls back");
    }
    {
        std::istringstream input("1\nx\r\n");
        dxfReaderAscii reader(&input);
        auto budget = std::make_shared<DxfReadRetainedBudget>(6u);
        reader.setRetainedByteBudget(budget);
        int code = 0;
        t.expect(reader.readRec(&code) && code == 1
                     && reader.getString() == "x" && budget->used() == 6u,
                 "terminal CR is charged as input but excluded from normalized text and decoded-output retention");
    }
    {
        std::istringstream input("70\n1234\n70\n2\n");
        dxfReaderAscii reader(&input);
        auto budget = std::make_shared<DxfReadRetainedBudget>(8u);
        reader.setRetainedByteBudget(budget);
        int code = 0;
        const bool first = reader.readRec(&code);
        const std::size_t firstUsed = budget->used();
        const bool second = reader.readRec(&code);
        const std::size_t secondUsed = budget->used();
        const bool eof = !reader.readRec(&code);
        t.expect(first && firstUsed == 8u && second && secondUsed == 2u
                     && eof && budget->used() == 0u,
                 "typed ASCII numeric lexical text and raw spelling copy share and release the record budget");
    }
    const std::string binaryChunk = {
        static_cast<char>(54), 1, 2, static_cast<char>(0xAB),
        static_cast<char>(0xCD)};
    {
        std::istringstream input(binaryChunk);
        dxfReaderBinary reader(&input);
        auto budget = std::make_shared<DxfReadRetainedBudget>(12u);
        reader.setRetainedByteBudget(budget);
        int code = 0;
        const bool parsed = reader.readRec(&code);
        t.expect(parsed && code == 310 && reader.getString() == "ABCD"
                     && budget->used() == 12u,
                 "binary chunk hex expansion, raw spelling, and returned string copy share the retained-byte budget");
    }
    {
        const std::string big5 = {
            '1', '\n', static_cast<char>(0x88), static_cast<char>(0x62), '\n'};
        std::istringstream input(big5);
        dxfReaderAscii reader(&input);
        reader.setCodePage("ANSI_950");
        auto budget = std::make_shared<DxfReadRetainedBudget>(12u);
        reader.setRetainedByteBudget(budget);
        int code = 0;
        const bool parsed = reader.readRec(&code);
        const std::string decoded = parsed ? reader.getUtf8String() : std::string{};
        t.expect(parsed && code == 1 && decoded.size() == 4u
                     && budget->used() == 12u,
                 "Big5-HKSCS two-scalar decoding fits the reserved UTF-8 output headroom");
    }
    {
        std::istringstream input(binaryChunk);
        dxfReaderBinary reader(&input);
        auto budget = std::make_shared<DxfReadRetainedBudget>(11u);
        reader.setRetainedByteBudget(budget);
        int code = 0;
        t.expect(!reader.readRec(&code) && budget->exceeded()
                     && budget->used() == 0u,
                 "binary returned-string overage releases the decoded hex/raw charge on record rejection");
    }
}

void testDxfMTextAssemblyBudget(TestContext& t) {
    class MTextParseProbe final : public DRW_MText {
    public:
        using DRW_MText::parseCode;
    };

    const std::string inputText = "3\nab\n3\ncd\n1\nef\n";
    auto budget = std::make_shared<DxfReadRetainedBudget>(48u);
    bool parsed = true;
    bool textMatches = false;
    std::size_t retainedAfterEof = 0u;
    {
        std::istringstream input(inputText);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        MTextParseProbe entity;
        int code = 0;
        for (const int expected : {3, 3, 1}) {
            parsed = reader->readRec(&code) && code == expected
                && entity.parseCode(code, reader);
            if (!parsed)
                break;
        }
        const std::size_t assembledUsed = budget->used();
        const bool eof = !reader->readRec(&code);
        textMatches = entity.text == "abcdef";
        retainedAfterEof = budget->used();
        parsed = parsed && assembledUsed == 18u && eof;
    }
    t.expect(parsed && textMatches && retainedAfterEof == 6u
                 && budget->used() == 0u,
             "MTEXT repeated chunks retain decoded logical text through record invalidation and release the lease with the value");
    {
        std::istringstream input(inputText);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        auto budget = std::make_shared<DxfReadRetainedBudget>(47u);
        reader->setRetainedByteBudget(budget);
        MTextParseProbe entity;
        int code = 0;
        bool prefix = true;
        for (const int expected : {3, 3})
            prefix = prefix && reader->readRec(&code) && code == expected
                && entity.parseCode(code, reader);
        const bool group1 = reader->readRec(&code) && code == 1;
        const bool admitted = group1 && entity.parseCode(code, reader);
        t.expect(prefix && group1 && !admitted && budget->exceeded()
                     && entity.text == "abcd",
                 "MTEXT conversion input/output headroom rejects before appending an over-budget final group");
    }
}

void testDxfMTextBorrowedChunkView(TestContext& t) {
    class MTextParseProbe final : public DRW_MText {
    public:
        using DRW_MText::parseCode;
    };

    const std::string first(200u, 'a');
    const std::string second(180u, 'b');
    const std::string final(220u, 'c');
    const std::string expected = first + second + final;

    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        const bool wrote = writer->writeString(3, first)
            && writer->writeString(3, second)
            && writer->writeString(1, final)
            && writer->writeString(0, "FOLLOWING");
        writer.reset();

        auto budget = std::make_shared<DxfReadRetainedBudget>(16384u);
        bool parsed = wrote;
        bool textMatches = false;
        bool followingRecordMatches = false;
        std::size_t retainedWithOwner = 0u;
        {
            MTextParseProbe entity;
            {
                std::istringstream input(output.str(),
                                         std::ios::in | std::ios::binary);
                std::unique_ptr<dxfReader> reader = binary
                    ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                    : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
                reader->setRetainedByteBudget(budget);
                int code = 0;
                for (const int expectedCode : {3, 3, 1}) {
                    const bool read = reader->readRec(&code);
                    const bool accepted = read && code == expectedCode
                        && entity.parseCode(code, reader);
                    parsed = parsed && accepted;
                    if (!accepted)
                        break;
                }
                textMatches = entity.text == expected;
                const bool readFollowing = reader->readRec(&code);
                followingRecordMatches = readFollowing && code == 0
                    && reader->getRawValue() == "FOLLOWING";
                parsed = parsed && followingRecordMatches;
            }
            retainedWithOwner = budget->used();
        }
        t.expect(parsed && textMatches && retainedWithOwner == expected.size()
                     && budget->used() == 0u,
                 std::string(binary ? "Binary" : "ASCII")
                     + " MTEXT appends borrowed group-3/group-1 chunks before the next record replaces the reader view and releases ownership cleanly");
    }
}

void testMTextOrientationState(TestContext& t);
void testEmbeddedAttributeTextRouting(TestContext& t);
void testEmbeddedAttributeDefinitionTextRouting(TestContext& t);

template <typename Parser>
void exerciseLongCopiedMarkerRoute(
    TestContext& t, const std::string& longUnknownMarker, const char* route,
    Parser& parser, const char* knownSubclass, bool binary) {
    std::ostringstream output(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    const bool wrote = writer->writeString(100, longUnknownMarker)
        && writer->writeString(100, knownSubclass)
        && writer->writeString(100, longUnknownMarker)
        && writer->writeString(0, "FOLLOWING");
    writer.reset();

    std::istringstream input(output.str(), std::ios::in | std::ios::binary);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    bool parsed = wrote;
    int code = 0;
    for (int i = 0; i < 3 && parsed; ++i)
        parsed = reader->readRec(&code) && code == 100
            && parser.parseCode(code, reader);
    const bool following = reader->readRec(&code) && code == 0
        && reader->getRawValue() == "FOLLOWING";
    t.expect(parsed && following,
             std::string(binary ? "Binary " : "ASCII ") + route
                 + " routes long subclass markers and preserves the following record");
}

template <typename Parser>
void exerciseLongMLeaderContextMarker(
    TestContext& t, const std::string& longUnknownMarker, Parser& parser,
    const char* route, const std::vector<std::pair<int, const char*>>& prefix,
    int markerCode, bool binary) {
    std::ostringstream output(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    bool wrote = true;
    for (const auto& item : prefix)
        wrote = wrote && writer->writeString(item.first, item.second);
    wrote = wrote && writer->writeString(markerCode, longUnknownMarker)
        && writer->writeString(0, "FOLLOWING");
    writer.reset();

    std::istringstream input(output.str(), std::ios::in | std::ios::binary);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    bool prefixParsed = wrote;
    int code = 0;
    for (const auto& item : prefix) {
        prefixParsed = prefixParsed && reader->readRec(&code)
            && code == item.first && parser.parseCode(code, reader);
    }
    const bool markerRead = prefixParsed && reader->readRec(&code)
        && code == markerCode;
    const bool rejected = markerRead && !parser.parseCode(code, reader);
    const bool following = rejected && reader->readRec(&code)
        && code == 0 && reader->getRawValue() == "FOLLOWING";
    t.expect(wrote && prefixParsed && markerRead && rejected && following,
             std::string(binary ? "Binary " : "ASCII ") + route
                 + " rejects a long nested marker and preserves the following record");
}

void testDxfBorrowedSubclassMarkers(TestContext& t) {
    class AttribParseProbe final : public DRW_Attrib {
    public:
        using DRW_Attrib::parseCode;
    };
    class MTextParseProbe final : public DRW_MText {
    public:
        using DRW_MText::parseCode;
    };
    class Ole2FrameParseProbe final : public DRW_Ole2Frame {
    public:
        using DRW_Ole2Frame::parseCode;
    };
    class OleFrameParseProbe final : public DRW_OleFrame {
    public:
        using DRW_OleFrame::parseCode;
    };
    class TableParseProbe final : public DRW_Table {
    public:
        using DRW_Table::parseCode;
    };
    class NavisworksModelParseProbe final : public DRW_NavisworksModel {
    public:
        using DRW_NavisworksModel::parseCode;
    };
    class MLeaderParseProbe final : public DRW_MLeader {
    public:
        using DRW_MLeader::parseCode;
    };
    class DimensionAssociationParseProbe final
        : public DRW_DimensionAssociation {
    public:
        using DRW_DimensionAssociation::parseCode;
    };
    class DimLargeRadialParseProbe final : public DRW_DimLargeRadial {
    public:
        using DRW_DimLargeRadial::parseCode;
    };
    class DimArcParseProbe final : public DRW_DimArc {
    public:
        using DRW_DimArc::parseCode;
    };
    class XRecordParseProbe final : public DRW_XRecord {
    public:
        using DRW_XRecord::parseCode;
    };
    class EvaluationGraphParseProbe final : public DRW_EvaluationGraph {
    public:
        using DRW_EvaluationGraph::parseCode;
    };
    class SortEntsTableParseProbe final : public DRW_SortEntsTable {
    public:
        using DRW_SortEntsTable::parseCode;
    };
    class AssociativeObjectParseProbe final : public DRW_AssociativeObject {
    public:
        using DRW_AssociativeObject::parseCode;
    };
    class VisualStyleParseProbe final : public DRW_VisualStyle {
    public:
        using DRW_VisualStyle::parseCode;
    };
    class MeshParseProbe final : public DRW_Mesh {
    public:
        using DRW_Mesh::parseCode;
    };
    class PointCloudParseProbe final : public DRW_PointCloud {
    public:
        using DRW_PointCloud::parseCode;
    };
    class PointCloudExParseProbe final : public DRW_PointCloudEx {
    public:
        using DRW_PointCloudEx::parseCode;
    };

    const std::string longUnknownMarker(32u * 1024u, 'x');
    const auto exerciseCopiedMarkerRoute = [&](const char* route,
                                                auto& parser,
                                                const char* knownSubclass,
                                                bool binary) {
        exerciseLongCopiedMarkerRoute(
            t, longUnknownMarker, route, parser, knownSubclass, binary);
    };

    const auto exerciseMLeaderContextMarker = [&] (
        const char* route,
        const std::vector<std::pair<int, const char*>>& prefix,
        int markerCode, bool binary) {
        MLeaderParseProbe parser;
        exerciseLongMLeaderContextMarker(
            t, longUnknownMarker, parser, route, prefix, markerCode, binary);
    };

    for (const bool binary : {false, true}) {
        {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            const bool wrote = writer->writeString(100, longUnknownMarker)
                && writer->writeString(101, longUnknownMarker)
                && writer->writeString(0, "FOLLOWING");
            writer.reset();

            std::istringstream input(output.str(),
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            AttribParseProbe attribute;
            int code = 0;
            const bool firstMarker = reader->readRec(&code) && code == 100
                && attribute.parseCode(code, reader);
            const bool secondMarker = reader->readRec(&code) && code == 101
                && attribute.parseCode(code, reader);
            const bool following = reader->readRec(&code) && code == 0
                && reader->getRawValue() == "FOLLOWING";
            t.expect(wrote && firstMarker && secondMarker && following
                         && attribute.mtext == nullptr,
                     std::string(binary ? "Binary" : "ASCII")
                         + " ATTRIB consumes long unknown subclass markers without creating embedded MTEXT or losing the next record");
        }
        {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            const bool wrote = writer->writeString(101, longUnknownMarker)
                && writer->writeString(0, "FOLLOWING");
            writer.reset();

            std::istringstream input(output.str(),
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            MTextParseProbe mtext;
            int code = 0;
            const bool marker = reader->readRec(&code) && code == 101
                && mtext.parseCode(code, reader);
            const bool following = reader->readRec(&code) && code == 0
                && reader->getRawValue() == "FOLLOWING";
            t.expect(wrote && marker && following,
                     std::string(binary ? "Binary" : "ASCII")
                         + " standalone MTEXT consumes a long unknown embedded-object marker without misrouting the next record");
        }

        Ole2FrameParseProbe ole2Frame;
        exerciseCopiedMarkerRoute("OLE2FRAME", ole2Frame,
                                  "AcDbOle2Frame", binary);
        OleFrameParseProbe oleFrame;
        exerciseCopiedMarkerRoute("OLEFRAME", oleFrame,
                                  "AcDbOleFrame", binary);
        TableParseProbe table;
        exerciseCopiedMarkerRoute("TABLE", table, "AcDbTable", binary);
        ExposedHelix helix;
        exerciseCopiedMarkerRoute("HELIX", helix, "AcDbHelix", binary);
        NavisworksModelParseProbe navisworks;
        exerciseCopiedMarkerRoute("NAVISWORKS MODEL", navisworks,
                                  "AcDbNavisworksModel", binary);
        MLeaderParseProbe mleader;
        exerciseCopiedMarkerRoute("MLEADER", mleader, "AcDbMLeader", binary);
        exerciseMLeaderContextMarker("MLEADER CONTEXT_DATA opener", {}, 300,
                                     binary);
        exerciseMLeaderContextMarker(
            "MLEADER CONTEXT_DATA closer", {{300, "CONTEXT_DATA{"}}, 301,
            binary);
        exerciseMLeaderContextMarker(
            "MLEADER LEADER opener", {{300, "CONTEXT_DATA{"}}, 302,
            binary);
        exerciseMLeaderContextMarker(
            "MLEADER LEADER closer",
            {{300, "CONTEXT_DATA{"}, {302, "LEADER{"}}, 303, binary);
        exerciseMLeaderContextMarker(
            "MLEADER LEADER_LINE opener",
            {{300, "CONTEXT_DATA{"}, {302, "LEADER{"}}, 304, binary);
        exerciseMLeaderContextMarker(
            "MLEADER LEADER_LINE closer",
            {{300, "CONTEXT_DATA{"}, {302, "LEADER{"},
             {304, "LEADER_LINE{"}}, 305, binary);
        DimensionAssociationParseProbe dimAssoc;
        exerciseCopiedMarkerRoute("DIMASSOC", dimAssoc,
                                  "AcDbDimAssoc", binary);
        DimLargeRadialParseProbe largeRadial;
        exerciseCopiedMarkerRoute("DIMENSION LARGE RADIAL", largeRadial,
                                  "AcDbRadialDimensionLarge", binary);
        DimArcParseProbe arcDimension;
        exerciseCopiedMarkerRoute("DIMENSION ARC", arcDimension,
                                  "AcDbArcDimension", binary);
        XRecordParseProbe xrecord;
        exerciseCopiedMarkerRoute("XRECORD", xrecord,
                                  "AcDbXrecord", binary);
        EvaluationGraphParseProbe evaluationGraph;
        exerciseCopiedMarkerRoute("EVALUATION GRAPH", evaluationGraph,
                                  "AcDbEvalGraph", binary);
        SortEntsTableParseProbe sortEntsTable;
        exerciseCopiedMarkerRoute("SORTENTS TABLE", sortEntsTable,
                                  "AcDbSortentsTable", binary);
        AssociativeObjectParseProbe associativeObject;
        exerciseCopiedMarkerRoute("PERSUBENTMGR", associativeObject,
                                  "AcDbPersSubentManager", binary);
        VisualStyleParseProbe visualStyle;
        exerciseCopiedMarkerRoute("VISUALSTYLE", visualStyle,
                                  "AcDbVisualStyle", binary);
        MeshParseProbe mesh;
        exerciseCopiedMarkerRoute("MESH", mesh, "AcDbSubDMesh", binary);
        PointCloudParseProbe pointCloud;
        exerciseCopiedMarkerRoute("POINTCLOUD", pointCloud,
                                  "AcDbPointCloud", binary);
        PointCloudExParseProbe pointCloudEx;
        exerciseCopiedMarkerRoute("POINTCLOUDEX", pointCloudEx,
                                  "AcDbPointCloud", binary);
        ExposedSectionObject sectionObject;
        exerciseCopiedMarkerRoute("SECTIONOBJECT", sectionObject,
                                  "AcDbSection", binary);
        ExposedLightList lightList;
        exerciseCopiedMarkerRoute("LIGHTLIST", lightList,
                                  "AcDbLightList", binary);
        ExposedDataLink dataLink;
        exerciseCopiedMarkerRoute("DATALINK", dataLink,
                                  "AcDbDataLink", binary);
        ExposedGeoMapImage geoMapImage;
        exerciseCopiedMarkerRoute("GEOMAPIMAGE", geoMapImage,
                                  "AcDbGeomapImage", binary);
        ExposedGeoData geoData;
        exerciseCopiedMarkerRoute("GEODATA", geoData,
                                  "AcDbGeoData", binary);
        ExposedBreakData breakData;
        exerciseCopiedMarkerRoute("BREAKDATA", breakData,
                                  "AcDbBreakData", binary);
        ExposedLayout layout;
        exerciseCopiedMarkerRoute("LAYOUT", layout,
                                  "AcDbLayout", binary);
        ExposedIdBuffer idBuffer;
        exerciseCopiedMarkerRoute("IDBUFFER", idBuffer,
                                  "AcDbIdBuffer", binary);

    }

    class BlockEndCapture final : public FuzzInterface {
    public:
        void addBlockEnd(const DRW_Block&) override { ++blockEndCount; }
        std::size_t blockEndCount {0u};
    } blockEndCapture;
    std::ostringstream blockOutput(std::ios::out | std::ios::binary);
    dxfWriterAscii blockWriter(&blockOutput);
    const bool wroteBlock = blockWriter.writeString(0, "SECTION")
        && blockWriter.writeString(2, "BLOCKS")
        && blockWriter.writeString(0, "BLOCK")
        && blockWriter.writeString(2, "MARKER_TEST")
        && blockWriter.writeInt16(70, 0)
        && blockWriter.writeString(0, "ENDBLK")
        && blockWriter.writeString(100, "AcDbEntity")
        && blockWriter.writeString(100, longUnknownMarker)
        && blockWriter.writeString(0, "ENDSEC")
        && blockWriter.writeString(0, "EOF");
    std::string blockInput = blockOutput.str();
    dxfRW blockReader("");
    const bool blockRead = blockReader.readAscii(
        &blockEndCapture, false, blockInput);
    t.expect(wroteBlock && !blockRead && blockEndCapture.blockEndCount == 0u,
             "ASCII ENDBLK rejects a long unknown subclass marker before publishing the footer");

    class AppIdCapture final : public FuzzInterface {
    public:
        void addAppId(const DRW_AppId&) override { ++appIdCount; }
        std::size_t appIdCount {0u};
    } appIdCapture;
    std::ostringstream tableOutput(std::ios::out | std::ios::binary);
    dxfWriterAscii tableWriter(&tableOutput);
    const bool wroteTable = tableWriter.writeString(0, "SECTION")
        && tableWriter.writeString(2, "TABLES")
        && tableWriter.writeString(0, "TABLE")
        && tableWriter.writeString(2, "APPID")
        && tableWriter.writeInt16(70, 0)
        && tableWriter.writeString(0, longUnknownMarker)
        && tableWriter.writeString(0, "ENDTAB")
        && tableWriter.writeString(0, "ENDSEC")
        && tableWriter.writeString(0, "EOF");
    std::string tableInput = tableOutput.str();
    dxfRW tableReader("");
    const bool tableRead = tableReader.readAscii(
        &appIdCapture, false, tableInput);
    t.expect(wroteTable && !tableRead && appIdCapture.appIdCount == 0u,
             "ASCII APPID table rejects a long unknown record name before publishing rows");

    class FieldListCapture final : public FuzzInterface {
    public:
        void addFieldList(const DRW_FieldList&) override { ++fieldListCount; }
        std::size_t fieldListCount {0u};
    };
    const auto exerciseFieldListMarker = [&](bool binary) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        if (binary) {
            output << "AutoCAD Binary DXF\r\n";
            output.put(static_cast<char>(26));
            output.put('\0');
        }
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        writer->setVersion("AC1027", true);
        const bool wrote = writer->writeString(0, "SECTION")
            && writer->writeString(2, "HEADER")
            && writer->writeString(9, "$ACADVER")
            && writer->writeString(1, "AC1027")
            && writer->writeString(0, "ENDSEC")
            && writer->writeString(0, "SECTION")
            && writer->writeString(2, "OBJECTS")
            && writer->writeString(0, "FIELDLIST")
            && writer->writeString(5, "71")
            && writer->writeString(330, "C")
            && writer->writeString(100, "AcDbObject")
            && writer->writeString(100, longUnknownMarker)
            && writer->writeInt32(90, 1)
            && writer->writeString(330, "50")
            && writer->writeString(100, "AcDbFieldList")
            && writer->writeString(0, "ENDSEC")
            && writer->writeString(0, "EOF");
        writer.reset();

        FieldListCapture capture;
        bool read = false;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                                   .time_since_epoch().count();
            const std::filesystem::path path =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-fieldlist-marker-" + std::to_string(nonce)
                   + ".dxf");
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    std::error_code error;
                    std::filesystem::remove(path, error);
                }
            } cleanup{path};
            const std::string bytes = output.str();
            {
                std::ofstream file(path, std::ios::binary);
                if (!file)
                    return false;
                file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
                if (!file.good())
                    return false;
            }
            const std::string filename = path.string();
            dxfRW reader(filename.c_str());
            read = wrote && reader.read(&capture, false);
        } else {
            std::string bytes = output.str();
            dxfRW reader("");
            read = wrote && reader.readAscii(&capture, false, bytes);
        }
        const bool rejectedBeforePublication =
            wrote && !read && capture.fieldListCount == 0u;
        t.expect(rejectedBeforePublication,
                 std::string(binary ? "Binary" : "ASCII")
                     + " FIELDLIST rejects a long unknown subclass marker before publication");
        return rejectedBeforePublication;
    };
    const bool asciiFieldListMarker = exerciseFieldListMarker(false);
    const bool binaryFieldListMarker = exerciseFieldListMarker(true);
    t.expect(asciiFieldListMarker && binaryFieldListMarker,
             "generated ASCII and Binary FIELDLIST marker controls both execute");

    testMTextOrientationState(t);
    testEmbeddedAttributeTextRouting(t);
    testEmbeddedAttributeDefinitionTextRouting(t);
}

void testDxfMTextDecodeWorkBudget(TestContext& t) {
    class MTextCapture final : public FuzzInterface {
    public:
        void addMText(const DRW_MText& value) override {
            ++count;
            text = value.text;
        }

        std::size_t count {0u};
        std::string text;
    };

    const std::string groupedPrefix =
        "0\nSECTION\n2\nENTITIES\n0\nMTEXT\n10\n0\n20\n0\n40\n1\n"
        "3\nab\n3\ncd\n1\nef\n0\nENDSEC\n0\nEOF\n";
    dxfRW exact(nullptr);
    t.expect(exact.dxfReadDecodeWorkBudget()
                 == 1024u * 1024u * 1024u,
             "facade publishes the documented decode-work default");
    exact.setDxfReadDecodeWorkBudget(6u);
    MTextCapture admitted;
    std::string input = groupedPrefix;
    t.expect(exact.readAscii(&admitted, false, input)
                 && admitted.count == 1u && admitted.text == "abcdef",
             "group-3 assembly followed by group 1 succeeds at six visited prefix bytes");

    dxfRW under(nullptr);
    under.setDxfReadDecodeWorkBudget(5u);
    MTextCapture rejected;
    input = groupedPrefix;
    t.expect(!under.readAscii(&rejected, false, input)
                 && rejected.count == 0u
                 && under.getLastDiagnostic().cause
                        == DRW::OperationCause::ResourceLimit
                 && under.getLastDiagnostic().code == "dxf-decode-work-budget",
             "one-under MTEXT prefix visitation rejects before callback with a work-specific diagnostic");
    under.setDxfReadDecodeWorkBudget(6u);
    MTextCapture retry;
    input = groupedPrefix;
    t.expect(under.readAscii(&retry, false, input)
                 && retry.count == 1u && retry.text == "abcdef",
             "raising decode-work admission starts a fresh same-facade reader budget");

    const std::string repeatedGroup1 =
        "0\nSECTION\n2\nENTITIES\n0\nMTEXT\n10\n0\n20\n0\n40\n1\n"
        "3\na\n1\nb\n1\nc\n0\nENDSEC\n0\nEOF\n";
    dxfRW repeated(nullptr);
    repeated.setDxfReadDecodeWorkBudget(5u);
    MTextCapture repeatedAdmitted;
    input = repeatedGroup1;
    t.expect(repeated.readAscii(&repeatedAdmitted, false, input)
                 && repeatedAdmitted.count == 1u
                 && repeatedAdmitted.text == "abc",
             "repeated group-1 input retains its current append/convert grammar at exact cumulative work");

    dxfRW repeatedUnder(nullptr);
    repeatedUnder.setDxfReadDecodeWorkBudget(4u);
    MTextCapture repeatedRejected;
    input = repeatedGroup1;
    t.expect(!repeatedUnder.readAscii(&repeatedRejected, false, input)
                 && repeatedRejected.count == 0u
                 && repeatedUnder.getLastDiagnostic().code
                        == "dxf-decode-work-budget",
             "repeated group-1 prefix revisits accumulate and stop before publication when over budget");

    std::istringstream directInput("3\nab\n3\ncd\n1\nef\n");
    std::unique_ptr<dxfReader> directReader =
        std::make_unique<dxfReaderAscii>(&directInput);
    directReader->setDecodeWorkBudget(6u);
    ExposedMText directEntity;
    int code = 0;
    bool parsed = true;
    for (const int expected : {3, 3, 1})
        parsed = parsed && directReader->readRec(&code) && code == expected
            && directEntity.parseCode(code, directReader);
    t.expect(parsed && directReader->decodeWorkCount() == 6u,
             "direct MTEXT reader exposes the deterministic six-byte decode-work counter");
}
}
