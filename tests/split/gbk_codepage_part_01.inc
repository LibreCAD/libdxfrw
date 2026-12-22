#line 2073 "tests/gbk_codepage_tests.cpp"
namespace {
void testTextDecodeObservations(TestContext& t) {
    static_assert(std::is_trivially_copyable<DRW_DxfTextReadObservations>::value,
                  "text observations must remain fixed-size owned values");
    using Issue = DRW_DxfTextIssue;
    struct Row {
        const char* page;
        bool modern;
        std::string bytes, expected;
        std::uint32_t issues;
    };
    const Row rows[] = {
        {"ANSI_1252", false, "L\xE9R", "L\xC3\xA9R", 0},
        {"ANSI_1252", false, "L\x81R", "LR", textIssueMask({Issue::UndefinedByteSequence, Issue::DiscardedSource})},
        {"ISO8859-4", false, "L\xA1R", "LR", textIssueMask({Issue::CompatibilityCodePage, Issue::UndefinedByteSequence, Issue::DiscardedSource})},
        {"ISO8859-5", false, "L\xB0R", "L\xC2\xB0R", textIssueMask({Issue::CompatibilityCodePage})},
        {"CP866", false, "L\x80R", "L\xE2\x82\xACR", textIssueMask({Issue::UnavailableCodePage})},
        {"local-unknown", false, "L\x80R", "L\xE2\x82\xACR", textIssueMask({Issue::UnknownCodePage})},
        {nullptr, false, "L\xE9R", "L\xC3\xA9R", textIssueMask({Issue::UnspecifiedCodePage})},
        {"ISO8859-4", false, "plain", "plain", 0},
        {"local-unknown", false, "\\U+0410", "\xD0\x90", 0},
        {"ANSI_1252", false, "\\U+0000", "\\U+0000", textIssueMask({Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\U+ZZZZ", "\\U+ZZZZ", textIssueMask({Issue::MalformedEscape, Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\U+12G4", "\\U+12G4", textIssueMask({Issue::MalformedEscape, Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\U+    ", "\\U+    ", textIssueMask({Issue::MalformedEscape, Issue::UnrepresentedEscape})},
        {"ANSI_936", false, "\\U+12G4", "\\U+12G4", textIssueMask({Issue::MalformedEscape, Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\U+D800", "\\U+D800", textIssueMask({Issue::InvalidUnicodeOutput, Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\U+DFFF", "\\U+DFFF", textIssueMask({Issue::InvalidUnicodeOutput, Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\U+D83D\\U+DE00", "\\U+D83D\\U+DE00", textIssueMask({Issue::InvalidUnicodeOutput, Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\U+12", "\\U+12", textIssueMask({Issue::MalformedEscape, Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\U+0041B", "AB", 0},
        {"ANSI_1252", false, "\\U+0041\\U+0042", "AB", 0},
        {"ANSI_932", false, "ordinary \\path", "ordinary \\path", 0},
        {"ANSI_1252", false, "A\\U+0042\\M+182A0Z", "AB\xE3\x81\x82Z", 0},
        {"ANSI_932", false, "A\\U+0042\\M+182A0Z", "AB\xE3\x81\x82Z", 0},
        {"ANSI_936", false, "A\\U+0042\\M+182A0Z", "AB\xE3\x81\x82Z", 0},
        {"ANSI_949", false, "A\\U+0042\\M+182A0Z", "AB\xE3\x81\x82Z", 0},
        {"ANSI_950", false, "A\\U+0042\\M+182A0Z", "AB\xE3\x81\x82Z", 0},
        {"ANSI_1252", false, "\\M+48861", "\\M+48861", textIssueMask({Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\M+193FG", "\\M+193FG", textIssueMask({Issue::MalformedEscape, Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\M+10080", "\\M+10080", textIssueMask({Issue::MalformedEscape, Issue::UnrepresentedEscape})},
        {"local-unknown", false, "\\M+182A0", "\xE3\x81\x82", 0},
        {"ANSI_932", false, "L\x82", "L\xE3\x83\xBB", textIssueMask({Issue::UndefinedByteSequence, Issue::ReplacedSource})},
        {"ANSI_936", false, "L\x81", "L?", textIssueMask({Issue::UndefinedByteSequence, Issue::ReplacedSource})},
        {"ANSI_950", false, "\x88\x62", "\xC3\x8A\xCC\x84", 0},
        {"ANSI_932", false, "?", "?", 0},
        {"ANSI_1252", false, "", "", 0},
        {"ANSI_1252", false, "\\M+1FFFF", "\xE3\x83\xBB", textIssueMask({Issue::UndefinedByteSequence, Issue::ReplacedSource})},
        {"ANSI_1252", true, "\xEF\xBF\xBD", "\xEF\xBF\xBD", 0},
        {"local-unknown", true, "\xC3\xA9", "\xC3\xA9", 0},
        {"CP866", true, "\xF0\x9F\x98\x80", "\xF0\x9F\x98\x80", 0},
        {"ANSI_1252", true, "\xC0\x80", "\xC0\x80", textIssueMask({Issue::InvalidUtf8, Issue::InvalidUnicodeOutput})},
        {"ANSI_1252", true, "\xED\xA0\x80", "\xED\xA0\x80", textIssueMask({Issue::InvalidUtf8, Issue::InvalidUnicodeOutput})},
        {"ANSI_1252", true, "\xF4\x90\x80\x80", "\xF4\x90\x80\x80", textIssueMask({Issue::InvalidUtf8, Issue::InvalidUnicodeOutput})},
        {"ANSI_1252", true, "L\x80R", "L\x80R", textIssueMask({Issue::InvalidUtf8, Issue::InvalidUnicodeOutput})},
        {"ANSI_1252", true, "L\xE2", "L\xE2", textIssueMask({Issue::InvalidUtf8, Issue::InvalidUnicodeOutput})},
        {"ANSI_1252", true, "\\M+48861", "\\M+48861", textIssueMask({Issue::UnrepresentedEscape})},
    };
    std::size_t cases = 0;
    for (const auto& row : rows) {
        DRW_TextCodec codec;
        codec.setVersion(row.modern ? DRW::AC1024 : DRW::AC1015, true);
        if (row.page != nullptr) codec.setCodePage(row.page, true);
        const auto decoded = codec.toUtf8(row.bytes);
        const auto observed = codec.lastDecodeObservation();
        t.expect(decoded == row.expected && observed.issues == row.issues
                     && codec.accumulatedDecodeIssues() == row.issues
                     && observed.legacyBytes == !row.modern,
                 "source observation preserves old decoder output and reports only evidenced events");
        if (decoded != row.expected || observed.issues != row.issues)
            std::cerr << "Observation row " << cases << " issues=" << observed.issues
                      << " expected=" << row.issues << '\n';
        t.expect(codec.toUtf8("clean") == "clean" && codec.lastDecodeObservation().issues == 0
                     && codec.accumulatedDecodeIssues() == row.issues
                     && !codec.lastDecodeObservation().nonAsciiBytes,
                 "next conversion resets per-value events without inventing loss from result characters");
        codec.resetAccumulatedDecodeIssues();
        t.expect(codec.accumulatedDecodeIssues() == 0u
                     && codec.toUtf8("clean") == "clean" && codec.accumulatedDecodeIssues() == 0u,
                 "explicit source-frame reset isolates the next decode envelope");
        ++cases;
    }
    for (const char* page : {"ANSI_1252", "ANSI_932", "ANSI_936", "ANSI_949", "ANSI_950"}) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1015, true);
        codec.setCodePage(page, true);
        const auto decoded = codec.toUtf8("^A^ ^?^@^Z", true);
        t.expect(decoded == std::string("\x01^\x7F^@\x1A", 6)
                     && codec.lastDecodeObservation().issues == textIssueMask({Issue::UnrepresentedEscape}),
                 "legacy code pages preserve caret control values and unrepresented NUL");
    }
    DRW_TextCodec utf16;
    utf16.setVersion(DRW::AC1024, false);
    const std::pair<std::string, std::uint32_t> utf16Rows[] = {
        {std::string("\x3D\xD8\0\xDE", 4), 0},
        {std::string("\0\xD8", 2), textIssueMask({Issue::MalformedUtf16, Issue::ReplacedSource})},
        {std::string("\xFD\xFF", 2), 0},
        {"A", textIssueMask({Issue::MalformedUtf16, Issue::DiscardedSource})}
    };
    std::uint32_t accumulatedUtf16Issues = 0u;
    for (const auto& row : utf16Rows) {
        (void)utf16.toUtf8(row.first);
        accumulatedUtf16Issues |= row.second;
        t.expect(utf16.lastDecodeObservation().issues == row.second
                     && utf16.accumulatedDecodeIssues() == accumulatedUtf16Issues
                     && !utf16.lastDecodeObservation().legacyBytes,
                 "UTF16 malformed units are observed separately from valid replacement scalars");
    }
    DRW_TextCodec recovery;
    recovery.setVersion(DRW::AC1015, true);
    recovery.setCodePage("ANSI_1252", true);
    recovery.setDxfTextEncoding(DRW::DxfTextEncoding::LegacyLibreCadUtf8);
    t.expect(recovery.toUtf8("\xC3\xA9") == "\xC3\xA9"
                 && recovery.lastDecodeObservation().recovery
                 && !recovery.lastDecodeObservation().legacyBytes
                 && recovery.lastDecodeObservation().issues == 0,
             "explicit recovery observes its actual UTF8 path rather than unused legacy mapping");
    DRW_TextCodec other;
    (void)other.toUtf8("\x80");
    const auto prior = other.lastDecodeObservation();
    other.swap(recovery);
    DRW_TextCodec moved(std::move(recovery));
    t.expect(moved.lastDecodeObservation().issues == prior.issues
                 && moved.accumulatedDecodeIssues() == prior.issues
                 && other.accumulatedDecodeIssues() == 0u
                 && other.lastDecodeObservation().recovery,
             "last-value snapshots swap/move with their codec state without borrowing");
    DRW_TextCodec mixed;
    mixed.setVersion(DRW::AC1021, false);
    mixed.setByteCodePage("ANSI_1252");
    (void)mixed.toUtf8(std::string("\0\xD8", 2));
    const auto unicodeIssues = textIssueMask({Issue::MalformedUtf16, Issue::ReplacedSource});
    t.expect(mixed.toUtf8CP8("clean") == "clean" && mixed.lastDecodeObservation().issues == 0u
                 && mixed.accumulatedDecodeIssues() == unicodeIssues,
             "clean byte-channel decode cannot erase a prior UTF16 issue");
    (void)mixed.toUtf8CP8("\x81");
    t.expect(mixed.accumulatedDecodeIssues() == (unicodeIssues
                 | textIssueMask({Issue::UndefinedByteSequence, Issue::DiscardedSource})),
             "primary and byte-channel losses share one bounded issue envelope");
    mixed.resetAccumulatedDecodeIssues();
    t.expect(mixed.accumulatedDecodeIssues() == 0u && mixed.lastDecodeObservation().issues != 0u,
             "aggregate reset does not rewrite the last-value observation");
    DRW_TextCodec unprofiled;
    t.expect(unprofiled.toUtf8CP8("\xE9") == "\xE9"
                 && unprofiled.lastDecodeObservation().issues == 0u
                 && unprofiled.accumulatedDecodeIssues() == textIssueMask({Issue::UnsupportedEncodingProfile}),
             "unprofiled CP8 preserves tolerant output but cannot certify its high bytes");
    DRW_TextCodec exact;
    exact.setVersion(DRW::AC1018, true);
    exact.setCodePage("ANSI_1252", true);
    exact.setDxfCodePagePolicy(DRW::DxfCodePagePolicy::ExactNamed);
    (void)exact.toUtf8("\x81");
    t.expect(exact.accumulatedDecodeIssues() == textIssueMask({Issue::UndefinedByteSequence, Issue::DiscardedSource})
                 && exact.toUtf8("clean") == "clean" && exact.accumulatedDecodeIssues() != 0u,
             "exact named decoder early-return path also contributes to the aggregate");
    std::cout << "Text decoder observations: literal rows=" << cases << ", UTF16 controls=4\n";
}

void testDwgLegacyTextNormalization(TestContext& t) {
    struct Row { std::string bytes, expected; bool collapsed; };
    const Row rows[] = {
        {"", "", false}, {"A", "A", false}, {std::string("A\0", 2), "A", false},
        {std::string("A\0\0", 3), "A", true}, {std::string("A\0B", 3), std::string("A\0B", 3), false},
        {std::string("A\0B\0", 4), std::string("A\0B", 3), false},
        {std::string("A\0B\0\0", 5), std::string("A\0B", 3), true}
    };
    unsigned cells = 0u;
    for (const auto version : {DRW::AC1014, DRW::AC1015, DRW::AC1018}) for (const auto& row : rows) {
      for (unsigned route = 0u; route < 3u; ++route) {
        dwgBufferW encoded;
        encoded.putBitShort(static_cast<std::uint16_t>(row.bytes.size()));
        encoded.putBytes(reinterpret_cast<const std::uint8_t*>(row.bytes.data()), row.bytes.size());
        const auto boundary = encoded.bitCount();
        encoded.putRawShort16(0xA55Au);
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        codec.setCodePage("ANSI_1252", false);
        codec.setByteCodePage("ANSI_936");
        dwgBuffer buffer(encoded.data().data(), encoded.data().size(), &codec);
        const auto value = route == 0u ? buffer.getCP8Text()
            : route == 1u ? buffer.getVariableText(version, false) : buffer.getENCText();
        const auto expectedIssues = row.collapsed
            ? DRW::dxfTextIssueMask(DRW::DxfTextIssue::DiscardedSource) : 0u;
        t.expect(value == row.expected && buffer.getPosition() * 8u + buffer.getBitPos() == boundary
                     && buffer.getRawShort16() == 0xA55Au && buffer.isGood()
                     && codec.accumulatedDecodeIssues() == expectedIssues,
                 "legacy T/TV/CP8 retains its previous string/cursor while observing repeated terminal-NUL collapse");
        t.expect(codec.toUtf8("clean") == "clean" && codec.lastDecodeObservation().issues == 0u
                     && codec.accumulatedDecodeIssues() == expectedIssues,
                 "a clean decode cannot erase a legacy boundary normalization issue");
        ++cells;
      }
    }
    std::cout << "Legacy text normalization cells=" << cells << '\n';
}

void testDwgEedTextProvenance(TestContext& t) {
    using Issue = DRW::DxfTextIssue;
    const auto discarded = textIssueMask({Issue::UndefinedByteSequence, Issue::DiscardedSource});
    const auto replaced = textIssueMask({Issue::UndefinedByteSequence, Issue::ReplacedSource});
    const auto unknown = textIssueMask({Issue::UnknownCodePage});
    const auto alias = textIssueMask({Issue::CompatibilityCodePage});
    const auto invalidUtf8 = textIssueMask({Issue::InvalidUtf8, Issue::InvalidUnicodeOutput});
    for (const auto version : {DRW::AC1012, DRW::AC1014}) {
        DRW_TextCodec file;
        file.setVersion(version, false);
        const std::string utf8 = "caf\xC3\xA9 \xE2\x82\xAC\xE6\xBC\xA2";
        t.expect(decodeEedString(45u, utf8, &file, version) == utf8
                     && file.accumulatedDecodeIssues() == 0u,
                 "observed legacy EED codepage 45 retains valid UTF-8 without changing the file codec");
        file.resetAccumulatedDecodeIssues();
        const std::string malformed("\xC3\x28", 2);
        t.expect(decodeEedString(45u, malformed, &file, version) == malformed
                     && file.accumulatedDecodeIssues() == invalidUtf8,
                 "legacy EED codepage 45 observes malformed UTF-8 without certifying it");
        file.resetAccumulatedDecodeIssues();
        t.expect(decodeEedString(45u, "plain", &file, DRW::AC1015) == "plain"
                     && file.accumulatedDecodeIssues() == unknown,
                 "unqualified EED revisions keep codepage 45 unknown");
    }
    struct Row { std::uint16_t page; std::string raw, expected; std::uint32_t issues; };
    const Row rows[] = {
        {30u, "L\x81R", "LR", discarded}, {30u, "LR", "LR", 0u}, {30u, "", "", 0u},
        {30u, "L\xE9R", "L\xC3\xA9R", 0u},
        {39u, "L\x81", "L?", replaced}, {39u, "L?", "L?", 0u},
        {39u, "\xD6\xD0", "\xE4\xB8\xAD", 0u},
        {31u, "\xD6\xD0", "\xE4\xB8\xAD", alias}, {31u, "plain", "plain", alias}, {31u, "", "", alias},
        {999u, "L\xE9R", "L\xC3\xA9R", unknown}, {0u, "plain", "plain", unknown},
        {255u, "", "", unknown}, {1252u, "plain", "plain", unknown},
        {29u, "\xCF", "\xD0\x9F", 0u}, {38u, "L\x82", "L\xE3\x83\xBB", replaced},
        {38u, "?", "?", 0u}, {999u, "", "", unknown}
    };
    for (const auto& row : rows) {
        DRW_TextCodec file;
        file.setVersion(DRW::AC1018, false);
        file.setCodePage("ANSI_1252", false);
        file.setByteCodePage("ANSI_936");
        (void)file.toUtf8("prior");
        const auto byteSelection = file.byteCodePageSelection();
        const auto actual = decodeEedString(row.page, row.raw, &file);
        t.expect(actual == row.expected && file.accumulatedDecodeIssues() == row.issues
                     && file.getCodePage() == "ANSI_1252"
                     && file.byteCodePageSelection().kind == byteSelection.kind
                     && file.byteCodePageSelection().selectedName == byteSelection.selectedName,
                 "per-value EED conversion retains tolerant text and file codecs while contributing source-profile/loss issues");
        t.expect(file.toUtf8("clean") == "clean" && file.lastDecodeObservation().issues == 0u
                     && file.accumulatedDecodeIssues() == row.issues,
                 "later clean file text cannot hide an earlier EED issue");
        file.resetAccumulatedDecodeIssues();
        t.expect(decodeEedString(30u, "next", &file) == "next" && file.accumulatedDecodeIssues() == 0u,
                 "explicit frame reset isolates the following EED text");
    }
    DRW_TextCodec file;
    file.setVersion(DRW::AC1018, false);
    file.setCodePage("ANSI_1252", false);
    (void)file.toUtf8("\x81");
    const auto last = file.lastDecodeObservation();
    file.resetAccumulatedDecodeIssues();
    t.expect(decodeEedString(30u, "clean", &file) == "clean"
                 && file.accumulatedDecodeIssues() == 0u && file.lastDecodeObservation().issues == last.issues,
             "merging subordinate EED events does not reuse a stale primary snapshot");
    (void)decodeEedString(999u, "plain", &file);
    (void)decodeEedString(39u, "\x81", &file);
    t.expect(file.accumulatedDecodeIssues() == (unknown | replaced),
             "independent per-value EED profiles contribute to the same bounded source envelope");
    t.expect(decodeEedString(30u, "L\x81R", nullptr) == "LR"
                 && decodeEedString(999u, "\xE9", nullptr) == "\xE9",
             "legacy EED helper without an observation sink retains its existing result");

    // ODA section28: Unicode EED is counted in complete UTF16 code units.
    // This decoder already refuses malformed units rather than replacing
    // them. Retain that distinction and its all-or-nothing chunk publication.
    struct UnicodeRow { std::vector<std::uint8_t> bytes; std::uint16_t units; bool valid; std::string text; };
    const UnicodeRow unicode[] = {
        {{0xFDu, 0xFFu}, 1u, true, "\xEF\xBF\xBD"},
        {{0x3Du, 0xD8u, 0u, 0xDEu}, 2u, true, "\xF0\x9F\x98\x80"},
        {{0u, 0u}, 1u, true, std::string(1u, '\0')},
        {{0u, 0xD8u}, 1u, false, ""}, {{0u, 0xDCu}, 1u, false, ""},
        {{'A'}, 1u, false, ""}
    };
    for (const auto& row : unicode) {
        dwgBufferW item;
        item.putRawChar8(0u);
        item.putRawShort16(row.units);
        item.putBytes(row.bytes.data(), row.bytes.size());
        dwgBufferW encoded;
        encoded.putBitShort(static_cast<std::uint16_t>(item.data().size()));
        dwgHandle app; app.code = 5u; app.ref = 0x123u;
        encoded.putHandle(app);
        encoded.putBytes(item.data().data(), item.data().size());
        encoded.putBitShort(0u);
        encoded.putRawLong32(0x13579BDFu);
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer buffer(encoded.data().data(), encoded.data().size(), &codec);
        std::vector<DwgEedChunk> chunks(1u);
        chunks.front().appHandle = 0xDEADu;
        const bool read = readDwgEed(DRW::AC1021, buffer, chunks);
        t.expect(read == row.valid, "Unicode EED still distinguishes valid replacement/astral/NUL scalars from malformed units");
        if (read) {
            t.expect(chunks.size() == 1u && chunks[0].appHandle == 0x123u && chunks[0].items.size() == 1u
                         && chunks[0].items[0].content.s && *chunks[0].items[0].content.s == row.text
                         && buffer.getRawLong32() == 0x13579BDFu && codec.accumulatedDecodeIssues() == 0u,
                     "valid Unicode EED preserves exact text and the following field without inventing replacement loss");
        } else {
            t.expect(chunks.size() == 1u && chunks[0].appHandle == 0xDEADu && chunks[0].items.empty(),
                     "malformed Unicode EED publishes no partial replacement for the caller's prior chunks");
        }
    }
    std::cout << "DWG per-value EED provenance rows=18 Unicode structural controls=6\n";
}

void testAppIdNameSource(TestContext& t) {
    using Issue = DRW::DxfTextIssue;
    const auto lost = textIssueMask({Issue::UndefinedByteSequence, Issue::DiscardedSource});
    const auto unicodeLoss = textIssueMask({Issue::MalformedUtf16, Issue::ReplacedSource});
    unsigned cells = 0u;
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                              DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
      const bool modern = version > DRW::AC1018;
      for (unsigned row = 0u; row < 4u; ++row) {
        const std::string clean = modern ? appid_test::unicodeBytes("AB") : "AB";
        const std::string raw = row == 0u ? clean : modern
            ? appid_test::unicodeBytes("A") + std::string("\0\xD8", 2) + appid_test::unicodeBytes("B")
            : "A\x81" "B";
        const auto expectedIssues = row == 0u ? 0u : modern ? unicodeLoss : lost;
        const std::string expected = row == 0u || !modern ? "AB" : "A\xEF\xBF\xBD" "B";
        const auto encoded = appid_test::frame(version, raw);
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        codec.setByteCodePage("ANSI_1252");
        if (!modern) codec.setCodePage("ANSI_1252", false);
        if (row >= 2u) codec.mergeDecodeIssues(expectedIssues);
        const auto prior = codec.accumulatedDecodeIssues();
        dwgBuffer body(encoded.bytes.data(), encoded.bytes.size(), row == 3u ? nullptr : &codec);
        appid_test::Probe parsed;
        const bool read = parsed.parseDwg(version, &body, encoded.handleBits);
        t.expect(read && body.isGood() && parsed.hasDwgNameSource()
                     && parsed.hasUnchangedDwgSourceName()
                     && parsed.dwgNameSourceRetainedBytes() > parsed.name.size()
                     && (row == 3u || (parsed.name == expected
                         && parsed.dwgNameDecodeIssues() == expectedIssues
                         && parsed.hasBoundDwgNameProfile(version, modern ? "UTF-16" : "ANSI_1252")
                         && codec.accumulatedDecodeIssues() == (prior | expectedIssues)))
                     && (row != 3u || !parsed.hasBoundDwgNameProfile(version, modern ? "UTF-16" : "ANSI_1252")),
                 "APPID retains immutable name bytes/profile and isolated issues, including a repeated prior issue");
        DRW_AppId copy(parsed), assigned;
        assigned = parsed;
        t.expect(copy.sameDwgNameSource(parsed) && assigned.sameDwgNameSource(parsed),
                 "APPID copies share exact private source evidence without relying on editable fields");
        copy.name += "edited";
        assigned.handle += 1u;
        t.expect(!copy.hasUnchangedDwgSourceName() && !assigned.hasUnchangedDwgSourceName()
                     && parsed.hasUnchangedDwgSourceName(),
                 "public APPID name/handle edits do not refresh immutable source evidence");
        copy.reset();
        t.expect(!copy.hasDwgNameSource() && copy.dwgNameSourceRetainedBytes() == 0u,
                 "APPID reset releases its source owner without changing another copy");
        std::vector<std::uint8_t> truncated(encoded.bytes.begin(), encoded.bytes.begin() + 1u);
        dwgBuffer bad(truncated.data(), truncated.size(), &codec);
        t.expect(!parsed.parseDwg(version, &bad, encoded.handleBits)
                     && !parsed.hasDwgNameSource() && parsed.name.empty(),
                 "failed APPID reuse publishes no stale name/source observation");
        ++cells;
      }
    }
    DRW_AppId a, b;
    t.expect(appid_test::parse(DRW::AC1018, "A\x81" "B", "ANSI_1252", a)
                 && appid_test::parse(DRW::AC1018, "AB", "ANSI_1252", b)
                 && a.name == b.name && !a.sameDwgNameSource(b),
             "equal decoded APPID names do not equate different source bytes/issues");
    for (const auto version : {DRW::AC1018, DRW::AC1021}) {
        const bool modern = version > DRW::AC1018;
        const auto first = modern ? appid_test::unicodeBytes("A") + std::string("\0\xD8", 2)
                                  : std::string("A\x81", 2);
        const auto second = modern ? appid_test::unicodeBytes("A") + std::string("\0\xDC", 2)
                                   : std::string("A\x81\x81", 3);
        t.expect(appid_test::parse(version, first, "ANSI_1252", a)
                     && appid_test::parse(version, second, "ANSI_1252", b)
                     && a.name == b.name && a.dwgNameDecodeIssues() == b.dwgNameDecodeIssues()
                     && a.hasUnchangedDwgSourceName() && b.hasUnchangedDwgSourceName()
                     && !a.sameDwgNameSource(b),
                 "owned APPID source bytes distinguish equal decoded names with identical issue masks after input destruction");
    }
    t.expect(appid_test::parse(DRW::AC1018, "APP", "ANSI_1252", a)
                 && appid_test::parse(DRW::AC1018, std::string("APP\0", 4), "ANSI_1252", b)
                 && a.name == b.name && a.dwgNameDecodeIssues() == 0u && b.dwgNameDecodeIssues() == 0u
                 && !a.sameDwgNameSource(b),
             "ordinary single-terminator normalization does not erase exact APPID source-field identity");
    for (const auto* page : {"NOT_A_DWG_PAGE", "LATIN1"}) for (const auto* text : {"", "APP"}) {
        const auto issue = DRW::dxfTextIssueMask(std::string(page) == "LATIN1"
            ? Issue::CompatibilityCodePage : Issue::UnknownCodePage);
        t.expect(appid_test::parse(DRW::AC1018, text, page, a)
                     && a.name == text && a.dwgNameDecodeIssues() == issue,
                 "empty and ASCII APPID names retain unknown/aliased legacy profile observations");
    }
    for (const auto version : {DRW::AC1018, DRW::AC1021}) {
        const auto frame = appid_test::frame(version, version > DRW::AC1018 ? appid_test::unicodeBytes("APP") : "APP");
        DRW_TextCodec codec; codec.setVersion(version, false);
        if (version <= DRW::AC1018) codec.setCodePage("ANSI_1252", false);
        codec.mergeDecodeIssues(lost);
        dwgBuffer body(frame.bytes.data(), frame.bytes.size(), &codec);
        appid_test::Probe parsed;
        t.expect(parsed.parseDwg(version, &body, frame.handleBits)
                     && parsed.dwgNameDecodeIssues() == 0u
                     && codec.accumulatedDecodeIssues() == lost,
                 "clean APPID name evidence is isolated from prior common-field loss without erasing it globally");
        t.expect(appid_test::parse(version, version > DRW::AC1018 ? appid_test::unicodeBytes("APP") : "APP",
                                  "ANSI_1252", a, 0x123u, 68u)
                     && !a.hasBoundDwgNameProfile(version, version > DRW::AC1018 ? "UTF-16" : "ANSI_1252"),
                 "tolerant name parsing under another fixed table type cannot qualify an APPID source profile");
    }
    for (const auto version : {DRW::AC1021, DRW::AC1032}) {
        t.expect(appid_test::parse(version, appid_test::unicodeBytes("ABCD"), "ANSI_1252", a, 0x123u, 67u, true)
                     && a.name == "AB" && a.dwgNameDecodeIssues() == 0u
                     && !a.hasBoundDwgNameProfile(version, "UTF-16"),
                 "a speculative byte-length mode cannot qualify a partially consumed counted TU name with clean decoded text");
    }
    std::cout << "APPID name-source cells=" << cells << " equal-output controls=4 profile controls=4 prior-issue controls=2 wrong-type controls=2 counted-width controls=2\n";
}

void testLayerNameSource(TestContext& t) {
    using Issue = DRW::DxfTextIssue;
    unsigned cells = 0u;
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                              DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
      const bool modern = version > DRW::AC1018;
      for (unsigned row = 0u; row < 4u; ++row) {
        const auto issues = row == 0u ? 0u : modern
            ? textIssueMask({Issue::MalformedUtf16, Issue::ReplacedSource})
            : textIssueMask({Issue::UndefinedByteSequence, Issue::DiscardedSource});
        const std::string raw = row == 0u ? modern ? appid_test::unicodeBytes("AB") : "AB"
            : modern ? appid_test::unicodeBytes("A") + std::string("\0\xD8", 2) + appid_test::unicodeBytes("B")
            : "A\x81" "B";
        const std::string expected = row == 0u || !modern ? "AB" : "A\xEF\xBF\xBD" "B";
        const auto encoded = layer_test::frame(version, raw);
        DRW_TextCodec codec; codec.setVersion(version, false); codec.setByteCodePage("ANSI_1252");
        if (!modern) codec.setCodePage("ANSI_1252", false);
        if (row >= 2u) codec.mergeDecodeIssues(issues);
        dwgBuffer body(encoded.bytes.data(), encoded.bytes.size(), row == 3u ? nullptr : &codec);
        layer_test::Probe parsed;
        t.expect(parsed.parseDwg(version, &body, encoded.handleBits) && body.isGood()
                     && parsed.hasUnchangedDwgSourceName() && parsed.dwgNameSourceRetainedBytes() > 0u
                     && (row == 3u || (parsed.name == expected && parsed.dwgNameDecodeIssues() == issues
                         && codec.accumulatedDecodeIssues() == issues
                         && parsed.hasBoundDwgNameProfile(version, modern ? "UTF-16" : "ANSI_1252")))
                     && (row != 3u || !parsed.hasBoundDwgNameProfile(version, modern ? "UTF-16" : "ANSI_1252")),
                 "LAYER name source isolates exact raw/profile issues without changing tolerant text or following fields");
        DRW_Layer copy(parsed), assigned; assigned = parsed;
        t.expect(copy.sameDwgNameSource(parsed) && assigned.sameDwgNameSource(parsed), "LAYER copies retain exact immutable name ownership");
        copy.name += "EDIT"; assigned.handle += 1u;
        t.expect(!copy.hasUnchangedDwgSourceName() && !assigned.hasUnchangedDwgSourceName(), "LAYER name/handle edits do not refresh source evidence");
        copy.reset();
        t.expect(!copy.hasDwgNameSource(), "LAYER reset releases private name evidence");
        const std::uint8_t shortFrame[] = {0u};
        dwgBuffer bad(shortFrame, sizeof(shortFrame), &codec);
        t.expect(!parsed.parseDwg(version, &bad, encoded.handleBits) && !parsed.hasDwgNameSource(), "failed LAYER reuse clears its source owner");
        ++cells;
      }
    }
    for (const auto version : {DRW::AC1018, DRW::AC1021}) {
        const bool modern = version > DRW::AC1018;
        const auto clean = modern ? appid_test::unicodeBytes("AB") : "AB";
        const auto badColor = modern ? std::string("\0\xD8", 2) : std::string("C\x81", 2);
        const auto encoded = layer_test::frame(version, clean, 0x234u, 51u, badColor);
        DRW_TextCodec codec; codec.setVersion(version, false); codec.setByteCodePage("ANSI_1252");
        if (!modern) codec.setCodePage("ANSI_1252", false);
        dwgBuffer body(encoded.bytes.data(), encoded.bytes.size(), &codec);
        layer_test::Probe parsed;
        t.expect(parsed.parseDwg(version, &body, encoded.handleBits) && parsed.name == "AB"
                     && parsed.dwgNameDecodeIssues() == 0u && codec.accumulatedDecodeIssues() != 0u,
                 "later CMC name loss remains globally observed without contaminating the independent layer-name field");
    }
    DRW_Layer a, b;
    t.expect(layer_test::parse(DRW::AC1018, "A\x81" "B", "ANSI_1252", a)
                 && layer_test::parse(DRW::AC1018, "A\x81\x81" "B", "ANSI_1252", b)
                 && a.name == b.name && a.dwgNameDecodeIssues() == b.dwgNameDecodeIssues()
                 && !a.sameDwgNameSource(b), "equal LAYER names and issue masks do not equate different source bits");
    for (const auto* page : {"NOT_A_PAGE", "LATIN1"}) for (const auto* text : {"", "AB"}) {
        t.expect(layer_test::parse(DRW::AC1018, text, page, a)
                     && a.dwgNameDecodeIssues() == DRW::dxfTextIssueMask(std::string(page) == "LATIN1"
                         ? Issue::CompatibilityCodePage : Issue::UnknownCodePage),
                 "empty/ASCII LAYER names keep declared legacy profile uncertainty");
    }
    for (const auto version : {DRW::AC1021, DRW::AC1032}) {
        t.expect(layer_test::parse(version, appid_test::unicodeBytes("ABCD"), "ANSI_1252", a, 0x234u, 51u, true)
                     && a.name == "AB" && !a.hasBoundDwgNameProfile(version, "UTF-16"), "partial counted LAYER name does not qualify as a full TU field");
        t.expect(layer_test::parse(version, appid_test::unicodeBytes("AB"), "ANSI_1252", a, 0x234u, 52u)
                     && !a.hasBoundDwgNameProfile(version, "UTF-16"), "another table type cannot qualify a LAYER name");
    }
    std::cout << "LAYER name-source cells=" << cells << " CMC isolation=2 equal-issue raw identity=1 profile=4 counted-width=2 wrong-type=2\n";
}

void testXRecordPerValueCodePage(TestContext& t) {
    using Issue = DRW::DxfTextIssue;
    const auto lost = textIssueMask({Issue::DiscardedSource});
    const auto undefined = textIssueMask({Issue::UndefinedByteSequence, Issue::DiscardedSource});
    const auto replaced = textIssueMask({Issue::UndefinedByteSequence, Issue::ReplacedSource});
    const auto unknown = textIssueMask({Issue::UnknownCodePage});
    const auto alias = textIssueMask({Issue::CompatibilityCodePage});
    struct Row {
        const char* filePage;
        std::uint8_t page;
        std::string raw, expected;
        std::uint32_t issues;
    };
    const Row rows[] = {
        {"ANSI_1252", 39u, "\xD6\xD0", "\xE4\xB8\xAD", 0u},
        {"ANSI_936", 30u, "\xE9", "\xC3\xA9", 0u},
        {"ANSI_1252", 29u, "\xCF", "\xD0\x9F", 0u},
        {"ANSI_1252", 30u, "L\x81R", "LR", undefined},
        {"ANSI_1252", 30u, "LR", "LR", 0u},
        {"ANSI_1252", 39u, "L\x81", "L?", replaced},
        {"ANSI_1252", 39u, "L?", "L?", 0u},
        {"ANSI_1252", 38u, "L\x82", "L\xE3\x83\xBB", replaced},
        {"ANSI_1252", 31u, "\xD6\xD0", "\xE4\xB8\xAD", alias},
        {"ANSI_1252", 31u, "plain", "plain", alias},
        {"ANSI_1252", 31u, "", "", alias},
        {"ANSI_1252", 255u, "\xE9", "\xC3\xA9", unknown},
        {"ANSI_1252", 255u, "plain", "plain", unknown},
        {"ANSI_1252", 255u, "", "", unknown},
        {"ANSI_1252", 0u, "\xE9", "\xC3\xA9", 0u},
        {"ANSI_936", 0u, "\xD6\xD0", "\xE4\xB8\xAD", 0u},
        {"ANSI_1252", 0u, "", "", 0u},
        {"ANSI_1252", 0u, std::string("A\0", 2), "A", lost},
        {"ANSI_1252", 30u, std::string("A\0\0", 3), "A", lost},
        {"ANSI_1252", 39u, std::string("A\0B", 3), std::string("A\0B", 3), 0u},
        {"ANSI_1252", 255u, std::string("A\0", 2), "A", unknown | lost}
    };
    unsigned count = 0u;
    for (const auto& row : rows) {
        // Independently authored application pairs retain the established RS
        // count, not common EED's RC count/two-byte codepage framing. The
        // R13/R14 count boundaries are separately bound to ODA producer controls.
        dwgBufferW payload;
        payload.putRawShort16(1u);
        payload.putRawShort16(static_cast<std::uint16_t>(row.raw.size()));
        payload.putRawChar8(row.page);
        payload.putBytes(reinterpret_cast<const std::uint8_t*>(row.raw.data()), row.raw.size());
        payload.putRawShort16(2u);
        payload.putRawShort16(5u);
        payload.putRawChar8(0u);
        const std::string clean = "clean";
        payload.putBytes(reinterpret_cast<const std::uint8_t*>(clean.data()), clean.size());
        payload.putRawShort16(70u);
        payload.putRawShort16(0x1357u);
        const auto bytes = xrecord_test::frameWithData(DRW::AC1018, payload.data());
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1018, false);
        codec.setCodePage(row.filePage, false);
        codec.setByteCodePage("ANSI_932");
        const auto bytePage = codec.byteCodePageSelection();
        dwgBuffer body(bytes.data(), bytes.size(), &codec);
        xrecord_test::CodecProbe parsed;
        const bool read = parsed.parseDwg(DRW::AC1018, &body);
        t.expect(read && body.isGood() && parsed.m_dataEntries.size() == 3u
                     && parsed.m_dataEntries[0].content.s && *parsed.m_dataEntries[0].content.s == row.expected
                     && parsed.m_dataEntries[1].content.s && *parsed.m_dataEntries[1].content.s == "clean"
                     && parsed.m_dataEntries[2].content.i == 0x1357 && parsed.parentHandle == 0xCu
                     && codec.accumulatedDecodeIssues() == row.issues
                     && codec.lastDecodeObservation().issues == 0u
                     && codec.getCodePage() == row.filePage
                     && codec.byteCodePageSelection().selectedName == bytePage.selectedName,
                 "XRECORD per-value codepage/text issues survive a clean following field without changing file profiles");
        codec.resetAccumulatedDecodeIssues();
        const auto next = xrecord_test::frame(DRW::AC1018, false);
        dwgBuffer nextBody(next.data(), next.size(), &codec);
        t.expect(parsed.parseDwg(DRW::AC1018, &nextBody) && nextBody.isGood()
                     && codec.accumulatedDecodeIssues() == 0u,
                 "resetting the frame observation isolates the next XRECORD");
        dwgBufferW malformed;
        malformed.putRawShort16(1u);
        malformed.putRawShort16(0xFFFFu);
        malformed.putRawChar8(row.page);
        const auto bad = xrecord_test::frameWithData(DRW::AC1018, malformed.data());
        dwgBuffer badBody(bad.data(), bad.size(), &codec);
        t.expect(!parsed.parseDwg(DRW::AC1018, &badBody) && parsed.m_dataEntries.empty()
                     && parsed.m_values.empty(),
                 "oversized counted text cannot borrow following common handles or retain prior XRECORD values");
        ++count;
    }
    // ODA-produced R13/R14 XRECORDs prove the legacy RS length boundary:
    // 255 is FF 00, while 256 is 00 01, followed by the RC page 45.
    const auto legacyFrame = [](DRW::Version version, std::uint16_t length,
                                std::uint16_t declared) {
        dwgBufferW payload;
        payload.putRawShort16(1u);
        payload.putRawShort16(declared);
        payload.putRawChar8(45u);
        const std::string text(length, 'A');
        payload.putBytes(reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
        payload.putRawShort16(90u);
        payload.putRawLong32(length);
        dwgBufferW frame;
        frame.putObjType(version, 515u);
        dwgHandle own; own.ref = 0x35u; frame.putHandle(own);
        frame.putBitShort(0u); // EED terminator
        const auto sizeOffset = frame.bitCount();
        frame.putRawLong32(0u);
        frame.putBitLong(1); // one reactor
        frame.putBitLong(static_cast<std::int32_t>(payload.data().size()));
        frame.putBytes(payload.data().data(), payload.data().size());
        const auto bodyBits = static_cast<std::uint32_t>(frame.bitCount());
        const std::uint8_t sizeBytes[] = {
            static_cast<std::uint8_t>(bodyBits), static_cast<std::uint8_t>(bodyBits >> 8),
            static_cast<std::uint8_t>(bodyBits >> 16), static_cast<std::uint8_t>(bodyBits >> 24)};
        frame.patchRawBytesAtBit(sizeOffset, sizeBytes, sizeof(sizeBytes));
        dwgHandle owner; owner.code = DRW::DwgSoftPointer; owner.ref = 0x30u;
        frame.putHandle(owner); frame.putHandle(owner);
        dwgHandle extension; extension.code = DRW::DwgHardOwnership;
        frame.putHandle(extension); frame.alignToByte();
        return frame.data();
    };
    for (const auto version : {DRW::AC1012, DRW::AC1014}) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        codec.setCodePage("ANSI_1252", false);
        xrecord_test::CodecProbe parsed;
        for (const std::uint16_t length : {1u, 254u, 255u, 256u, 300u}) {
            const auto good = legacyFrame(version, length, length);
            const auto bad = legacyFrame(version, length, 0xffffu);
            dwgBuffer failed(bad.data(), bad.size(), &codec);
            t.expect(!parsed.parseDwg(version, &failed) && parsed.m_values.empty()
                         && parsed.m_dataEntries.empty(),
                     "legacy XRECORD overlong count refuses and clears previous values");
            dwgBuffer body(good.data(), good.size(), &codec);
            const bool read = parsed.parseDwg(version, &body);
            t.expect(read && body.isGood() && parsed.m_dataEntries.size() == 2u
                         && parsed.m_dataEntries[0].type() == DRW_Variant::STRING
                         && parsed.m_dataEntries[0].content.s
                         && *parsed.m_dataEntries[0].content.s == std::string(length, 'A')
                         && parsed.m_dataEntries[1].code() == 90
                         && parsed.m_dataEntries[1].i_val() == length
                         && parsed.parentHandle == 0x30u && parsed.reactorHandles.size() == 1u
                         && parsed.reactorHandles[0] == 0x30u,
                     "legacy XRECORD 16-bit string length retains following value and handles on retry");
        }
    }
    unsigned noSink = 0u;
    for (const auto page : {0u, 30u, 39u, 255u}) {
        const std::string raw = page == 39u ? "\xD6\xD0" : "\xE9";
        const std::string expected = page == 39u ? "\xE4\xB8\xAD" : page == 30u ? "\xC3\xA9" : raw;
        dwgBufferW payload;
        payload.putRawShort16(1u);
        payload.putRawShort16(static_cast<std::uint16_t>(raw.size()));
        payload.putRawChar8(static_cast<std::uint8_t>(page));
        payload.putBytes(reinterpret_cast<const std::uint8_t*>(raw.data()), raw.size());
        const auto bytes = xrecord_test::frameWithData(DRW::AC1018, payload.data());
        dwgBuffer body(bytes.data(), bytes.size(), nullptr);
        xrecord_test::CodecProbe parsed;
        t.expect(parsed.parseDwg(DRW::AC1018, &body) && body.isGood()
                     && parsed.m_dataEntries.size() == 1u && parsed.m_dataEntries[0].content.s
                     && *parsed.m_dataEntries[0].content.s == expected,
                 "known application codepages decode without a sink while default/unknown pages retain raw fallback");
        ++noSink;
    }
    std::cout << "XRECORD application-codepage rows=" << count
              << " malformed/reset controls=" << count << " no-sink controls=" << noSink << '\n';
}

void testDwgTextDecodeBoundaries(TestContext& t) {
    using Issue = DRW::DxfTextIssue;
    const auto lost = textIssueMask({Issue::DiscardedSource});
    const auto replaced = textIssueMask({Issue::MalformedUtf16, Issue::ReplacedSource});
    struct Row {
        std::vector<std::uint16_t> units;
        std::string expected;
        std::uint32_t issues;
    };
    const Row rows[] = {
        {{}, "", 0u}, {{'A'}, "A", 0u}, {{'A', 0u}, "A", 0u},
        {{'A', 0u, 0u}, "A", lost}, {{'A', 0u, 'B'}, "AB", lost},
        {{0xD800u, 0u}, "\xEF\xBF\xBD", replaced},
        {{0xFFFDu, 0u}, "\xEF\xBF\xBD", 0u},
        {{0xD83Du, 0xDE00u, 0u}, "\xF0\x9F\x98\x80", 0u},
        {{0xD800u, 'A', 0u}, "\xEF\xBF\xBD" "A", replaced}
    };
    for (const auto& row : rows) {
        dwgBufferW encoded;
        encoded.putBitShort(static_cast<std::uint16_t>(row.units.size()));
        for (const auto unit : row.units) encoded.putRawShort16(unit);
        const auto boundary = encoded.bitCount();
        encoded.putVariableText(DRW::AC1021, "clean");
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer buffer(encoded.data().data(), encoded.data().size(), &codec);
        const auto value = buffer.getVariableText(DRW::AC1021, false);
        t.expect(buffer.isGood() && value == row.expected
                     && buffer.getPosition() * 8u + buffer.getBitPos() == boundary
                     && codec.accumulatedDecodeIssues() == row.issues,
                 "framed TU removes one terminator without masking embedded/repeated NUL or surrogate loss");
        t.expect(buffer.getVariableText(DRW::AC1021, false) == "clean"
                     && codec.lastDecodeObservation().issues == 0u
                     && codec.accumulatedDecodeIssues() == row.issues,
                 "next correctly framed TU preserves the prior source issue envelope");
    }
    for (const bool included : {false, true}) {
        dwgBufferW encoded;
        encoded.putBitShort(included ? 2u : 1u);
        encoded.putRawShort16('A');
        encoded.putRawShort16(0u);
        const auto boundary = encoded.bitCount();
        encoded.putVariableText(DRW::AC1021, "next");
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer buffer(encoded.data().data(), encoded.data().size(), &codec);
        t.expect(buffer.getVariableText(DRW::AC1021, true) == "A"
                     && buffer.getPosition() * 8u + buffer.getBitPos() == boundary
                     && buffer.getVariableText(DRW::AC1021, false) == "next"
                     && codec.accumulatedDecodeIssues() == 0u && buffer.isGood(),
                 "included or separately appended TU terminator keeps its original cursor contract");
    }
    std::cout << "DWG framed text-boundary cells=11\n";
}

void testTextObservationReaderRoles(TestContext& t) {
    using Issue = DRW_DxfTextIssue;
    const int codes[] = {0, 5, 9, 100, 102, 105, 310, 330, 999, 1002, 1005, 1, 1000, 1001, 1003, 430};
    std::size_t cases = 0;
    for (int code : codes) {
        const bool semantic = code == 1 || code == 1000 || code == 1001 || code == 1003 || code == 430;
        const bool handle = isDxfHandleCode(code);
        const std::string value = handle ? "A" : code == 310 ? "81" : "\x81";
        std::istringstream input(std::to_string(code) + "\n" + value + "\n");
        std::unique_ptr<dxfReader> reader = std::make_unique<dxfReaderAscii>(&input);
        reader->setVersion("AC1015", true);
        reader->setCodePage("ANSI_1252");
        reader->setSemanticStringMode(true);
        int actualCode = 0;
        const bool read = reader->readRec(&actualCode);
        if (read) {
            const std::string raw = reader->getRawValue();
            // Exercise semantic-code dispatch and the explicit UTF8 getter;
            // observations count calls, not deduplicated physical records.
            (void)reader->getString();
            (void)reader->getUtf8String();
            const auto observed = reader->textReadObservations();
            t.expect(reader->getRawValue() == raw
                         && (observed.semanticDecodeCalls != 0u) == semantic
                         && (observed.issueCount(Issue::UndefinedByteSequence) != 0u) == semantic,
                     "semantic getters exclude controls/binary/handles and never rewrite raw carrier bytes");
            if (semantic)
                t.expect(observed.hasFirstRecord && observed.firstRecord == 1
                             && observed.hasFirstValueEndOffset
                             && observed.firstValueEndOffset == std::to_string(code).size() + value.size() + 2u,
                         "physical context records the exact value end, not an invented offending byte");
        }
        t.expect(read && actualCode == code, "reader-role control reads its intended physical record");
        ++cases;
    }
    DRW_DxfTextReadObservations saturated;
    const auto maximum = (std::numeric_limits<std::uint64_t>::max)();
    saturated.semanticDecodeCalls = saturated.nonAsciiDecodeCalls = maximum;
    saturated.legacyByteDecodeCalls = saturated.recoveryDecodeCalls = maximum;
    saturated.issueDecodeCalls = maximum;
    saturated.issueCalls[static_cast<std::size_t>(Issue::UnknownCodePage)] = maximum;
    DRW_TextDecodeObservation value;
    value.nonAsciiBytes = value.legacyBytes = value.recovery = true;
    value.issues = textIssueMask({Issue::UnknownCodePage});
    dxfReader::appendTextReadObservation(saturated, value, 1, 17, true);
    dxfReader::appendTextReadObservation(saturated, {}, 2, 99, false);
    t.expect(saturated.counterSaturated && saturated.semanticDecodeCalls == maximum
                 && saturated.issueCount(Issue::UnknownCodePage) == maximum
                 && saturated.firstGroupCode == 1 && saturated.firstRecord == 17
                 && saturated.hasFirstRecord && saturated.firstIssueMask == value.issues
                 && saturated.issueCount(Issue::Count) == 0,
             "fixed counters saturate without wrapping or replacing first issue context");
    std::cout << "Text observation reader roles: cases=" << cases << ", saturation controls=1\n";
}

std::string makeTextObservationDrawing(const char* page, bool modern,
                                        bool pageFirst, bool binary,
                                        const std::string& payload) {
    auto bytes = makeCodePageDiagnosticDrawing(page, modern, pageFirst, binary);
    const std::string original = modern ? "\xC3\xA9\xE4\xB8\xAD" : "ascii-control";
    const auto at = bytes.find(original);
    if (at == std::string::npos) throw std::runtime_error("authored TEXT payload not found");
    bytes.replace(at, original.size(), payload);
    return bytes;
}

void testExactIso8859_6(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-6.TXT mapping.
    // Zero marks one of the 45 undefined upper-half byte positions.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x0000, 0x0000, 0x0000, 0x00A4, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x060C, 0x00AD, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x061B, 0x0000, 0x0000, 0x0000, 0x061F,
        0x0000, 0x0621, 0x0622, 0x0623, 0x0624, 0x0625, 0x0626, 0x0627,
        0x0628, 0x0629, 0x062A, 0x062B, 0x062C, 0x062D, 0x062E, 0x062F,
        0x0630, 0x0631, 0x0632, 0x0633, 0x0634, 0x0635, 0x0636, 0x0637,
        0x0638, 0x0639, 0x063A, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0640, 0x0641, 0x0642, 0x0643, 0x0644, 0x0645, 0x0646, 0x0647,
        0x0648, 0x0649, 0x064A, 0x064B, 0x064C, 0x064D, 0x064E, 0x064F,
        0x0650, 0x0651, 0x0652, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-6 mapping spans every upper byte");

    using Policy = DRW_CodePageMappingPolicy;
    using Status = DRW_CodePageMappingStatus;
    using Issue = DRW_DxfTextIssue;
    const char* aliases[] = {
        "ISO8859-6", "ISO-8859-6", "iso8859-6", "iso-8859-6"
    };
    constexpr std::uint32_t undefinedIssues =
        DRW::dxfTextIssueMask(Issue::UndefinedByteSequence)
        | DRW::dxfTextIssueMask(Issue::DiscardedSource);
    std::size_t definedPairs = 0;
    std::size_t undefinedPairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, Policy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status == Status::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-6"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-6"
                     && converter != nullptr,
                 "exact ISO-8859-6 spellings resolve to the distinct Arabic decoder");
        if (!converter) continue;

        std::string allBytes;
        std::string expected;
        std::string definedBytes;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            allBytes += wire;
            const int scalar = upper[byte - 0x80u];
            if (scalar == 0) {
                t.expect(converter->toUtf8(wire).empty()
                             && converter->decodeObservation().issues == undefinedIssues
                             && converter->decodeObservation().nonAsciiBytes
                             && converter->decodeObservation().legacyBytes,
                         "undefined ISO-8859-6 bytes are discarded and reported");
                ++undefinedPairs;
                continue;
            }
            const auto utf8 = unicodeScalarExpectedUtf8(scalar);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every defined ISO-8859-6 byte decodes and inverse-encodes exactly");
            expected += utf8;
            definedBytes += wire;
            ++definedPairs;
        }
        t.expect(converter->toUtf8(allBytes) == expected
                     && converter->decodeObservation().issues == undefinedIssues
                     && converter->decodeObservation().nonAsciiBytes
                     && converter->fromUtf8(expected) == definedBytes,
                 "mixed ISO-8859-6 batch preserves order while discarding only undefined bytes");
    }
    t.expect(definedPairs == 4u * 83u && undefinedPairs == 4u * 45u,
             "all exact ISO-8859-6 spellings cover all 128 upper-half byte positions");

    DRW_TextCodec compactCompatible;
    compactCompatible.setVersion(DRW::AC1015, true);
    compactCompatible.setCodePage("ISO8859-6", true);
    DRW_TextCodec hyphenatedCompatible;
    hyphenatedCompatible.setVersion(DRW::AC1015, true);
    hyphenatedCompatible.setCodePage("ISO-8859-6", true);
    t.expect(compactCompatible.getCodePage() == "ANSI_1256"
                 && hyphenatedCompatible.getCodePage() == "ANSI_1252"
                 && compactCompatible.toUtf8("\xA1") == "\xD8\x8C"
                 && hyphenatedCompatible.toUtf8("\xA1") == "\xC2\xA1",
             "Compatible ISO-8859-6 spellings retain their distinct Windows-1256/1252 fallbacks");
}

void testExactIso8859_7(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-7.TXT mapping.
    // The 2003 profile has three undefined upper-half positions.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x2018, 0x2019, 0x00A3, 0x20AC, 0x20AF, 0x00A6, 0x00A7,
        0x00A8, 0x00A9, 0x037A, 0x00AB, 0x00AC, 0x00AD, 0x0000, 0x2015,
        0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x0384, 0x0385, 0x0386, 0x00B7,
        0x0388, 0x0389, 0x038A, 0x00BB, 0x038C, 0x00BD, 0x038E, 0x038F,
        0x0390, 0x0391, 0x0392, 0x0393, 0x0394, 0x0395, 0x0396, 0x0397,
        0x0398, 0x0399, 0x039A, 0x039B, 0x039C, 0x039D, 0x039E, 0x039F,
        0x03A0, 0x03A1, 0x0000, 0x03A3, 0x03A4, 0x03A5, 0x03A6, 0x03A7,
        0x03A8, 0x03A9, 0x03AA, 0x03AB, 0x03AC, 0x03AD, 0x03AE, 0x03AF,
        0x03B0, 0x03B1, 0x03B2, 0x03B3, 0x03B4, 0x03B5, 0x03B6, 0x03B7,
        0x03B8, 0x03B9, 0x03BA, 0x03BB, 0x03BC, 0x03BD, 0x03BE, 0x03BF,
        0x03C0, 0x03C1, 0x03C2, 0x03C3, 0x03C4, 0x03C5, 0x03C6, 0x03C7,
        0x03C8, 0x03C9, 0x03CA, 0x03CB, 0x03CC, 0x03CD, 0x03CE, 0x0000
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-7 mapping spans every upper byte");

    using Policy = DRW_CodePageMappingPolicy;
    using Status = DRW_CodePageMappingStatus;
    using Issue = DRW::DxfTextIssue;
    constexpr std::uint32_t undefinedIssues =
        DRW::dxfTextIssueMask(Issue::UndefinedByteSequence)
        | DRW::dxfTextIssueMask(Issue::DiscardedSource);
    const char* aliases[] = {
        "ISO8859-7", "ISO-8859-7", "iso8859-7", "iso-8859-7"
    };
    std::size_t definedPairs = 0;
    std::size_t undefinedPairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, Policy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status == Status::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-7"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-7"
                     && converter != nullptr,
                 "exact ISO-8859-7 spellings resolve to the distinct Greek decoder");
        if (!converter) continue;

        std::string allBytes;
        std::string expected;
        std::string definedBytes;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            allBytes += wire;
            const int scalar = upper[byte - 0x80u];
            if (scalar == 0) {
                t.expect(converter->toUtf8(wire).empty()
                             && converter->decodeObservation().issues == undefinedIssues
                             && converter->decodeObservation().nonAsciiBytes
                             && converter->decodeObservation().legacyBytes,
                         "undefined ISO-8859-7 bytes are discarded and reported");
                ++undefinedPairs;
                continue;
            }
            const auto utf8 = unicodeScalarExpectedUtf8(scalar);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every defined ISO-8859-7 byte decodes and inverse-encodes exactly");
            expected += utf8;
            definedBytes += wire;
            ++definedPairs;
        }
        t.expect(converter->toUtf8(allBytes) == expected
                     && converter->decodeObservation().issues == undefinedIssues
                     && converter->decodeObservation().nonAsciiBytes
                     && converter->fromUtf8(expected) == definedBytes,
                 "mixed ISO-8859-7 batch preserves order while discarding only undefined bytes");
    }
    t.expect(definedPairs == 4u * 125u && undefinedPairs == 4u * 3u,
             "all exact ISO-8859-7 spellings cover all 128 upper-half byte positions");

    DRW_TextCodec compactCompatible;
    compactCompatible.setVersion(DRW::AC1015, true);
    compactCompatible.setCodePage("ISO8859-7", true);
    DRW_TextCodec hyphenatedCompatible;
    hyphenatedCompatible.setVersion(DRW::AC1015, true);
    hyphenatedCompatible.setCodePage("ISO-8859-7", true);
    t.expect(compactCompatible.getCodePage() == "ANSI_1253"
                 && hyphenatedCompatible.getCodePage() == "ANSI_1252"
                 && compactCompatible.toUtf8("\xA1") == "\xCE\x85"
                 && hyphenatedCompatible.toUtf8("\xA1") == "\xC2\xA1",
             "Compatible ISO-8859-7 spellings retain their Windows-1253/1252 fallbacks");
}

void testExactIso8859_8(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-8.TXT mapping.
    // Zero marks one of the 36 undefined upper-half byte positions.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x0000, 0x00A2, 0x00A3, 0x00A4, 0x00A5, 0x00A6, 0x00A7,
        0x00A8, 0x00A9, 0x00D7, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00AF,
        0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x00B6, 0x00B7,
        0x00B8, 0x00B9, 0x00F7, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
        0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x2017,
        0x05D0, 0x05D1, 0x05D2, 0x05D3, 0x05D4, 0x05D5, 0x05D6, 0x05D7,
        0x05D8, 0x05D9, 0x05DA, 0x05DB, 0x05DC, 0x05DD, 0x05DE, 0x05DF,
        0x05E0, 0x05E1, 0x05E2, 0x05E3, 0x05E4, 0x05E5, 0x05E6, 0x05E7,
        0x05E8, 0x05E9, 0x05EA, 0x0000, 0x0000, 0x200E, 0x200F, 0x0000
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-8 mapping spans every upper byte");

    using Policy = DRW_CodePageMappingPolicy;
    using Status = DRW_CodePageMappingStatus;
    using Issue = DRW::DxfTextIssue;
    constexpr std::uint32_t undefinedIssues =
        DRW::dxfTextIssueMask(Issue::UndefinedByteSequence)
        | DRW::dxfTextIssueMask(Issue::DiscardedSource);
    const char* aliases[] = {
        "ISO8859-8", "ISO-8859-8", "iso8859-8", "iso-8859-8"
    };
    std::size_t definedPairs = 0;
    std::size_t undefinedPairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, Policy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status == Status::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-8"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-8"
                     && converter != nullptr,
                 "exact ISO-8859-8 spellings resolve to the distinct Hebrew decoder");
        if (!converter) continue;

        std::string allBytes;
        std::string expected;
        std::string definedBytes;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            allBytes += wire;
            const int scalar = upper[byte - 0x80u];
            if (scalar == 0) {
                t.expect(converter->toUtf8(wire).empty()
                             && converter->decodeObservation().issues == undefinedIssues
                             && converter->decodeObservation().nonAsciiBytes
                             && converter->decodeObservation().legacyBytes,
                         "undefined ISO-8859-8 bytes are discarded and reported");
                ++undefinedPairs;
                continue;
            }
            const auto utf8 = unicodeScalarExpectedUtf8(scalar);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every defined ISO-8859-8 byte decodes and inverse-encodes exactly");
            expected += utf8;
            definedBytes += wire;
            ++definedPairs;
        }
        t.expect(converter->toUtf8(allBytes) == expected
                     && converter->decodeObservation().issues == undefinedIssues
                     && converter->decodeObservation().nonAsciiBytes
                     && converter->fromUtf8(expected) == definedBytes,
                 "mixed ISO-8859-8 batch preserves order while discarding only undefined bytes");
    }
    t.expect(definedPairs == 4u * 92u && undefinedPairs == 4u * 36u,
             "all exact ISO-8859-8 spellings cover all 128 upper-half byte positions");

    DRW_TextCodec compactCompatible;
    compactCompatible.setVersion(DRW::AC1015, true);
    compactCompatible.setCodePage("ISO8859-8", true);
    DRW_TextCodec hyphenatedCompatible;
    hyphenatedCompatible.setVersion(DRW::AC1015, true);
    hyphenatedCompatible.setCodePage("ISO-8859-8", true);
    t.expect(compactCompatible.getCodePage() == "ANSI_1255"
                 && hyphenatedCompatible.getCodePage() == "ANSI_1252"
                 && compactCompatible.toUtf8("\xE0") == "\xD7\x90"
                 && hyphenatedCompatible.toUtf8("\xE0") == "\xC3\xA0",
             "Compatible ISO-8859-8 spellings retain their Windows-1255/1252 fallbacks");
}

void testExactIso8859_9(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-9.TXT mapping.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x00A1, 0x00A2, 0x00A3, 0x00A4, 0x00A5, 0x00A6, 0x00A7,
        0x00A8, 0x00A9, 0x00AA, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00AF,
        0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x00B6, 0x00B7,
        0x00B8, 0x00B9, 0x00BA, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x00BF,
        0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x00C7,
        0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
        0x011E, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x00D7,
        0x00D8, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x0130, 0x015E, 0x00DF,
        0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7,
        0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
        0x011F, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x00F7,
        0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x0131, 0x015F, 0x00FF
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-9 mapping spans every upper byte");

    using Policy = DRW_CodePageMappingPolicy;
    using Status = DRW_CodePageMappingStatus;
    const char* aliases[] = {
        "ISO8859-9", "ISO-8859-9", "iso8859-9", "iso-8859-9"
    };
    std::size_t definedPairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, Policy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status == Status::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-9"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-9"
                     && converter != nullptr,
                 "exact ISO-8859-9 spellings resolve to the distinct Turkish decoder");
        if (!converter) continue;

        std::string allBytes;
        std::string expected;
        std::string definedBytes;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            allBytes += wire;
            const int scalar = upper[byte - 0x80u];
            const auto utf8 = unicodeScalarExpectedUtf8(scalar);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every defined ISO-8859-9 byte decodes and inverse-encodes exactly");
            expected += utf8;
            definedBytes += wire;
            ++definedPairs;
        }
        t.expect(converter->toUtf8(allBytes) == expected
                     && converter->decodeObservation().issues == 0
                     && converter->decodeObservation().nonAsciiBytes
                     && converter->fromUtf8(expected) == definedBytes,
                 "mixed ISO-8859-9 batch preserves every upper-half byte in order");
    }
    t.expect(definedPairs == 4u * 128u,
             "all exact ISO-8859-9 spellings cover all 128 upper-half byte positions");

    DRW_TextCodec compactCompatible;
    compactCompatible.setVersion(DRW::AC1015, true);
    compactCompatible.setCodePage("ISO8859-9", true);
    DRW_TextCodec hyphenatedCompatible;
    hyphenatedCompatible.setVersion(DRW::AC1015, true);
    hyphenatedCompatible.setCodePage("ISO-8859-9", true);
    t.expect(compactCompatible.getCodePage() == "ANSI_1254"
                 && hyphenatedCompatible.getCodePage() == "ANSI_1252"
                 && compactCompatible.toUtf8("\x80") == "\xE2\x82\xAC"
                 && hyphenatedCompatible.toUtf8("\xD0") == "\xC3\x90",
             "Compatible ISO-8859-9 spellings retain their Windows-1254/1252 fallbacks");
}

void testExactIso8859_10(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-10.TXT mapping.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x0104, 0x0112, 0x0122, 0x012A, 0x0128, 0x0136, 0x00A7,
        0x013B, 0x0110, 0x0160, 0x0166, 0x017D, 0x00AD, 0x016A, 0x014A,
        0x00B0, 0x0105, 0x0113, 0x0123, 0x012B, 0x0129, 0x0137, 0x00B7,
        0x013C, 0x0111, 0x0161, 0x0167, 0x017E, 0x2015, 0x016B, 0x014B,
        0x0100, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x012E,
        0x010C, 0x00C9, 0x0118, 0x00CB, 0x0116, 0x00CD, 0x00CE, 0x00CF,
        0x00D0, 0x0145, 0x014C, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x0168,
        0x00D8, 0x0172, 0x00DA, 0x00DB, 0x00DC, 0x00DD, 0x00DE, 0x00DF,
        0x0101, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x012F,
        0x010D, 0x00E9, 0x0119, 0x00EB, 0x0117, 0x00ED, 0x00EE, 0x00EF,
        0x00F0, 0x0146, 0x014D, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x0169,
        0x00F8, 0x0173, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x00FE, 0x0138
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-10 mapping spans every upper byte");

    using Policy = DRW_CodePageMappingPolicy;
    using Status = DRW_CodePageMappingStatus;
    const char* aliases[] = {
        "ISO8859-10", "ISO-8859-10", "iso8859-10", "iso-8859-10"
    };
    std::size_t definedPairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, Policy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status == Status::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-10"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-10"
                     && converter != nullptr,
                 "exact ISO-8859-10 spellings resolve to the distinct Nordic decoder");
        if (!converter) continue;

        std::string allBytes;
        std::string expected;
        std::string definedBytes;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            allBytes += wire;
            const auto utf8 = unicodeScalarExpectedUtf8(upper[byte - 0x80u]);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every defined ISO-8859-10 byte decodes and inverse-encodes exactly");
            expected += utf8;
            definedBytes += wire;
            ++definedPairs;
        }
        t.expect(converter->toUtf8(allBytes) == expected
                     && converter->decodeObservation().issues == 0
                     && converter->decodeObservation().nonAsciiBytes
                     && converter->fromUtf8(expected) == definedBytes,
                 "mixed ISO-8859-10 batch preserves every upper-half byte in order");
    }
    t.expect(definedPairs == 4u * 128u,
             "all exact ISO-8859-10 spellings cover all 128 upper-half byte positions");

    DRW_TextCodec compactCompatible;
    compactCompatible.setVersion(DRW::AC1015, true);
    compactCompatible.setCodePage("ISO8859-10", true);
    DRW_TextCodec hyphenatedCompatible;
    hyphenatedCompatible.setVersion(DRW::AC1015, true);
    hyphenatedCompatible.setCodePage("ISO-8859-10", true);
    t.expect(compactCompatible.getCodePage() == "ANSI_1257"
                 && hyphenatedCompatible.getCodePage() == "ANSI_1252"
                 && compactCompatible.toUtf8("\x80") == "\xE2\x82\xAC"
                 && hyphenatedCompatible.toUtf8("\xA1") == "\xC2\xA1",
             "Compatible ISO-8859-10 spellings retain their Windows-1257/1252 fallbacks");
}

void testExactIso8859_11(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-11.TXT mapping.
    // Zero marks one of the eight undefined upper-half byte positions.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x0E01, 0x0E02, 0x0E03, 0x0E04, 0x0E05, 0x0E06, 0x0E07,
        0x0E08, 0x0E09, 0x0E0A, 0x0E0B, 0x0E0C, 0x0E0D, 0x0E0E, 0x0E0F,
        0x0E10, 0x0E11, 0x0E12, 0x0E13, 0x0E14, 0x0E15, 0x0E16, 0x0E17,
        0x0E18, 0x0E19, 0x0E1A, 0x0E1B, 0x0E1C, 0x0E1D, 0x0E1E, 0x0E1F,
        0x0E20, 0x0E21, 0x0E22, 0x0E23, 0x0E24, 0x0E25, 0x0E26, 0x0E27,
        0x0E28, 0x0E29, 0x0E2A, 0x0E2B, 0x0E2C, 0x0E2D, 0x0E2E, 0x0E2F,
        0x0E30, 0x0E31, 0x0E32, 0x0E33, 0x0E34, 0x0E35, 0x0E36, 0x0E37,
        0x0E38, 0x0E39, 0x0E3A, 0x0000, 0x0000, 0x0000, 0x0000, 0x0E3F,
        0x0E40, 0x0E41, 0x0E42, 0x0E43, 0x0E44, 0x0E45, 0x0E46, 0x0E47,
        0x0E48, 0x0E49, 0x0E4A, 0x0E4B, 0x0E4C, 0x0E4D, 0x0E4E, 0x0E4F,
        0x0E50, 0x0E51, 0x0E52, 0x0E53, 0x0E54, 0x0E55, 0x0E56, 0x0E57,
        0x0E58, 0x0E59, 0x0E5A, 0x0E5B, 0x0000, 0x0000, 0x0000, 0x0000
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-11 mapping spans every upper byte");

    using Policy = DRW_CodePageMappingPolicy;
    using Status = DRW_CodePageMappingStatus;
    using Issue = DRW::DxfTextIssue;
    constexpr std::uint32_t undefinedIssues =
        DRW::dxfTextIssueMask(Issue::UndefinedByteSequence)
        | DRW::dxfTextIssueMask(Issue::DiscardedSource);
    const char* aliases[] = {"ISO8859-11", "iso8859-11"};
    std::size_t definedPairs = 0;
    std::size_t undefinedPairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, Policy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status == Status::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-11"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-11"
                     && converter != nullptr,
                 "exact ISO-8859-11 spellings resolve to the distinct Thai decoder");
        if (!converter) continue;

        std::string allBytes;
        std::string expected;
        std::string definedBytes;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            allBytes += wire;
            const int scalar = upper[byte - 0x80u];
            if (scalar == 0) {
                t.expect(converter->toUtf8(wire).empty()
                             && converter->decodeObservation().issues == undefinedIssues
                             && converter->decodeObservation().nonAsciiBytes
                             && converter->decodeObservation().legacyBytes,
                         "undefined ISO-8859-11 bytes are discarded and reported");
                ++undefinedPairs;
                continue;
            }
            const auto utf8 = unicodeScalarExpectedUtf8(scalar);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every defined ISO-8859-11 byte decodes and inverse-encodes exactly");
            expected += utf8;
            definedBytes += wire;
            ++definedPairs;
        }
        t.expect(converter->toUtf8(allBytes) == expected
                     && converter->decodeObservation().issues == undefinedIssues
                     && converter->decodeObservation().nonAsciiBytes
                     && converter->fromUtf8(expected) == definedBytes,
                 "mixed ISO-8859-11 batch preserves Thai text and discards only undefined bytes");
    }
    t.expect(definedPairs == 2u * 120u && undefinedPairs == 2u * 8u,
             "both exact ISO-8859-11 spellings cover all 128 upper-half byte positions");

    DRW_TextCodec compatible;
    compatible.setVersion(DRW::AC1015, true);
    compatible.setCodePage("ISO8859-11", true);
    t.expect(compatible.getCodePage() == "ANSI_874"
                 && compatible.toUtf8("\x80") == "\xE2\x82\xAC",
             "Compatible ISO8859-11 retains its historical Windows-874 fallback");
}

void testExactIso8859_13(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-13.TXT mapping.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x201D, 0x00A2, 0x00A3, 0x00A4, 0x201E, 0x00A6, 0x00A7,
        0x00D8, 0x00A9, 0x0156, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00C6,
        0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x201C, 0x00B5, 0x00B6, 0x00B7,
        0x00F8, 0x00B9, 0x0157, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x00E6,
        0x0104, 0x012E, 0x0100, 0x0106, 0x00C4, 0x00C5, 0x0118, 0x0112,
        0x010C, 0x00C9, 0x0179, 0x0116, 0x0122, 0x0136, 0x012A, 0x013B,
        0x0160, 0x0143, 0x0145, 0x00D3, 0x014C, 0x00D5, 0x00D6, 0x00D7,
        0x0172, 0x0141, 0x015A, 0x016A, 0x00DC, 0x017B, 0x017D, 0x00DF,
        0x0105, 0x012F, 0x0101, 0x0107, 0x00E4, 0x00E5, 0x0119, 0x0113,
        0x010D, 0x00E9, 0x017A, 0x0117, 0x0123, 0x0137, 0x012B, 0x013C,
        0x0161, 0x0144, 0x0146, 0x00F3, 0x014D, 0x00F5, 0x00F6, 0x00F7,
        0x0173, 0x0142, 0x015B, 0x016B, 0x00FC, 0x017C, 0x017E, 0x2019
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-13 mapping spans every upper byte");

    using Policy = DRW_CodePageMappingPolicy;
    using Status = DRW_CodePageMappingStatus;
    const char* aliases[] = {
        "ISO8859-13", "iso8859-13", "ISO-8859-13", "iso-8859-13"
    };
    std::size_t definedPairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, Policy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status == Status::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-13"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-13"
                     && converter != nullptr,
                 "exact ISO-8859-13 spellings resolve to the distinct Baltic decoder");
        if (!converter) continue;

        std::string allBytes;
        std::string expected;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            allBytes += wire;
            const auto utf8 = unicodeScalarExpectedUtf8(upper[byte - 0x80u]);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every defined ISO-8859-13 byte decodes and inverse-encodes exactly");
            expected += utf8;
            ++definedPairs;
        }
        t.expect(converter->toUtf8(allBytes) == expected
                     && converter->decodeObservation().issues == 0
                     && converter->decodeObservation().nonAsciiBytes
                     && converter->fromUtf8(expected) == allBytes,
                 "mixed ISO-8859-13 batch preserves all C1, punctuation and Baltic letters");
    }
    t.expect(definedPairs == 4u * 128u,
             "all exact ISO-8859-13 spellings cover all 128 upper-half byte positions");

    DRW_TextCodec compactCompatible;
    compactCompatible.setVersion(DRW::AC1015, true);
    compactCompatible.setCodePage("ISO8859-13", true);
    DRW_TextCodec hyphenatedCompatible;
    hyphenatedCompatible.setVersion(DRW::AC1015, true);
    hyphenatedCompatible.setCodePage("ISO-8859-13", true);
    t.expect(compactCompatible.getCodePage() == "ANSI_1257"
                 && hyphenatedCompatible.getCodePage() == "ANSI_1252"
                 && compactCompatible.toUtf8("\xA1").empty()
                 && hyphenatedCompatible.toUtf8("\xA1") == "\xC2\xA1",
             "Compatible ISO-8859-13 spellings retain their Windows-1257/1252 fallbacks");
}

void testExactIso8859_14(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-14.TXT mapping.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x1E02, 0x1E03, 0x00A3, 0x010A, 0x010B, 0x1E0A, 0x00A7,
        0x1E80, 0x00A9, 0x1E82, 0x1E0B, 0x1EF2, 0x00AD, 0x00AE, 0x0178,
        0x1E1E, 0x1E1F, 0x0120, 0x0121, 0x1E40, 0x1E41, 0x00B6, 0x1E56,
        0x1E81, 0x1E57, 0x1E83, 0x1E60, 0x1EF3, 0x1E84, 0x1E85, 0x1E61,
        0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x00C7,
        0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
        0x0174, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x1E6A,
        0x00D8, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x00DD, 0x0176, 0x00DF,
        0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7,
        0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
        0x0175, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x1E6B,
        0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x0177, 0x00FF
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-14 mapping spans every upper byte");

    using Policy = DRW_CodePageMappingPolicy;
    using Status = DRW_CodePageMappingStatus;
    const char* aliases[] = {"ISO8859-14", "iso8859-14"};
    std::size_t definedPairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, Policy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status == Status::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-14"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-14"
                     && converter != nullptr,
                 "exact ISO-8859-14 spellings resolve to the distinct Celtic decoder");
        if (!converter) continue;

        std::string allBytes;
        std::string expected;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            allBytes += wire;
            const auto utf8 = unicodeScalarExpectedUtf8(upper[byte - 0x80u]);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every defined ISO-8859-14 byte decodes and inverse-encodes exactly");
            expected += utf8;
            ++definedPairs;
        }
        t.expect(converter->toUtf8(allBytes) == expected
                     && converter->decodeObservation().issues == 0
                     && converter->decodeObservation().nonAsciiBytes
                     && converter->fromUtf8(expected) == allBytes,
                 "mixed ISO-8859-14 batch preserves C1 controls and Celtic letters");
    }
    t.expect(definedPairs == 2u * 128u,
             "both exact ISO-8859-14 spellings cover all 128 upper-half byte positions");

    DRW_TextCodec compatible;
    compatible.setVersion(DRW::AC1015, true);
    compatible.setCodePage("ISO8859-14", true);
    t.expect(compatible.getCodePage() == "ANSI_1252"
                 && compatible.toUtf8("\xA1") == "\xC2\xA1",
             "Compatible ISO8859-14 retains its historical Windows-1252 fallback");
}

void testExactIso8859_15(TestContext& t) {
    // Independent transcription of Unicode's ISO8859/8859-15.TXT mapping.
    static constexpr int upper[] = {
        0x0080, 0x0081, 0x0082, 0x0083, 0x0084, 0x0085, 0x0086, 0x0087,
        0x0088, 0x0089, 0x008A, 0x008B, 0x008C, 0x008D, 0x008E, 0x008F,
        0x0090, 0x0091, 0x0092, 0x0093, 0x0094, 0x0095, 0x0096, 0x0097,
        0x0098, 0x0099, 0x009A, 0x009B, 0x009C, 0x009D, 0x009E, 0x009F,
        0x00A0, 0x00A1, 0x00A2, 0x00A3, 0x20AC, 0x00A5, 0x0160, 0x00A7,
        0x0161, 0x00A9, 0x00AA, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00AF,
        0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x017D, 0x00B5, 0x00B6, 0x00B7,
        0x017E, 0x00B9, 0x00BA, 0x00BB, 0x0152, 0x0153, 0x0178, 0x00BF,
        0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x00C7,
        0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
        0x00D0, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x00D7,
        0x00D8, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x00DD, 0x00DE, 0x00DF,
        0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7,
        0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
        0x00F0, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x00F7,
        0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x00FE, 0x00FF
    };
    static_assert(sizeof(upper) / sizeof(upper[0]) == 128,
                  "ISO-8859-15 mapping spans every upper byte");

    using Policy = DRW_CodePageMappingPolicy;
    using Status = DRW_CodePageMappingStatus;
    const char* aliases[] = {
        "ISO8859-15", "iso8859-15", "ISO-8859-15", "iso-8859-15"
    };
    std::size_t definedPairs = 0;
    for (const char* name : aliases) {
        const auto resolution = DRW_TextCodec::resolveCodePage(
            name, Policy::ExactNamed);
        auto converter = DRW_TextCodec::createExactCodePageConverter(name);
        t.expect(resolution.status == Status::ExactImplementationAvailable
                     && resolution.requestedName != nullptr
                     && std::string(resolution.requestedName) == "ISO8859-15"
                     && resolution.decoderName != nullptr
                     && std::string(resolution.decoderName) == "ISO8859-15"
                     && converter != nullptr,
                 "exact ISO-8859-15 spellings resolve to the distinct Latin-9 decoder");
        if (!converter) continue;

        std::string allBytes;
        std::string expected;
        for (unsigned int byte = 0x80u; byte <= 0xFFu; ++byte) {
            const std::string wire(
                1u, static_cast<char>(static_cast<unsigned char>(byte)));
            allBytes += wire;
            const auto utf8 = unicodeScalarExpectedUtf8(upper[byte - 0x80u]);
            t.expect(converter->toUtf8(wire) == utf8
                         && converter->decodeObservation().issues == 0
                         && converter->decodeObservation().nonAsciiBytes
                         && converter->decodeObservation().legacyBytes
                         && converter->fromUtf8(utf8) == wire,
                     "every defined ISO-8859-15 byte decodes and inverse-encodes exactly");
            expected += utf8;
            ++definedPairs;
        }
        t.expect(converter->toUtf8(allBytes) == expected
                     && converter->decodeObservation().issues == 0
                     && converter->decodeObservation().nonAsciiBytes
                     && converter->fromUtf8(expected) == allBytes,
                 "mixed ISO-8859-15 batch preserves C1 controls and Latin-9 replacements");
    }
    t.expect(definedPairs == 4u * 128u,
             "all exact ISO-8859-15 spellings cover all 128 upper-half byte positions");

    for (const char* name : {"ISO8859-15", "ISO-8859-15"}) {
        DRW_TextCodec compatible;
        compatible.setVersion(DRW::AC1015, true);
        compatible.setCodePage(name, true);
        t.expect(compatible.getCodePage() == "ANSI_1252"
                     && compatible.toUtf8("\xA4") == "\xC2\xA4",
                 "Compatible ISO-8859-15 spellings retain their Windows-1252 fallback");
    }
}

bool sameTextObservations(const DRW_DxfTextReadObservations& a,
                          const DRW_DxfTextReadObservations& b) {
    return a.codePagePolicy == b.codePagePolicy
        && a.sourceProfileMask == b.sourceProfileMask
        && a.sourceProfileCalls == b.sourceProfileCalls
        && a.exactNamedDecodeCalls == b.exactNamedDecodeCalls
        && a.unavailableNamedDecodeCalls == b.unavailableNamedDecodeCalls
        && a.semanticDecodeCalls == b.semanticDecodeCalls
        && a.nonAsciiDecodeCalls == b.nonAsciiDecodeCalls
        && a.legacyByteDecodeCalls == b.legacyByteDecodeCalls
        && a.recoveryDecodeCalls == b.recoveryDecodeCalls
        && a.issueDecodeCalls == b.issueDecodeCalls && a.issueCalls == b.issueCalls
        && a.issueMask == b.issueMask && a.firstIssueMask == b.firstIssueMask
        && a.firstGroupCode == b.firstGroupCode && a.firstRecord == b.firstRecord
        && a.firstValueEndOffset == b.firstValueEndOffset
        && a.hasFirstValueEndOffset == b.hasFirstValueEndOffset
        && a.hasFirstRecord == b.hasFirstRecord && a.counterSaturated == b.counterSaturated;
}

void testDeclaredUtf8Policy(TestContext& t) {
    using Policy = DRW::DxfCodePagePolicy;
    using Issue = DRW::DxfTextIssue;
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-declared-utf8-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    const std::string payload = "L\xC3\xA9Z";
    std::size_t cases = 0;
    for (const char* page : {"UTF-8", "UTF8", "UTF8-BIT", "ANSI_1252", "LATIN1", "unknown-local", static_cast<const char*>(nullptr)})
      for (bool modern : {false, true}) for (bool pageFirst : {false, true})
        for (bool binary : {false, true}) {
            const auto bytes = makeTextObservationDrawing(page, modern, pageFirst, binary, payload);
            { std::ofstream file(path, std::ios::binary | std::ios::trunc); file.write(bytes.data(), bytes.size()); }
            const bool utf8Declaration = page != nullptr
                && (std::string_view(page) == "UTF-8"
                    || std::string_view(page) == "UTF8" || std::string_view(page) == "UTF8-BIT");
            const auto read = [&](Policy policy, std::string& text,
                                  DRW::DxfTextReadObservations& observations) {
                dx_data data;
                PreparedDxInterface sink;
                sink.attach(&data);
                dxfRW reader(path.string().c_str());
                reader.setDxfCodePagePolicy(policy);
                if (!reader.read(&sink, false) || data.mBlock->ent.empty()) return false;
                const auto* value = dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
                if (value == nullptr) return false;
                text = value->text;
                observations = reader.getTextReadObservations();
                if (!binary) {
                    dx_data memoryData;
                    PreparedDxInterface memorySink;
                    memorySink.attach(&memoryData);
                    std::string memoryBytes = bytes;
                    if (!reader.readAscii(&memorySink, false, memoryBytes)
                        || memoryData.mBlock->ent.empty()) return false;
                    const auto* memoryValue = dynamic_cast<const DRW_Text*>(memoryData.mBlock->ent.front());
                    if (memoryValue == nullptr || memoryValue->text != text) return false;
                }
                return page != nullptr ? data.headerC.dxfCodePageDeclaration() == page
                                       : !data.headerC.hasDxfCodePageDeclaration();
            };
            std::string actual, compatible, exact;
            DRW::DxfTextReadObservations observed, ignored, exactObserved;
            const bool ok = read(Policy::DeclaredUtf8, actual, observed)
                && read(Policy::Compatible, compatible, ignored)
                && read(Policy::ExactNamed, exact, exactObserved);
            t.expect(ok && observed.codePagePolicy == Policy::DeclaredUtf8
                         && actual == (utf8Declaration ? exact : compatible),
                     "scoped UTF8 policy selects exact UTF8 only for its explicit aliases");
            if (!utf8Declaration) {
                ignored.codePagePolicy = Policy::DeclaredUtf8;
                t.expect(sameTextObservations(observed, ignored),
                         "other declarations keep Compatible observations and fallback");
            }
            if (utf8Declaration) {
                t.expect(actual == payload
                             && (observed.issueCount(Issue::UnsupportedEncodingProfile) > 0) == !modern,
                         "scoped UTF8 decodes the value and preserves legacy-profile diagnostics");
            }
            ++cases;
        }
    // A malformed sequence follows the existing exact decoder's treatment;
    // this option must not silently switch to the legacy single-byte page.
    for (const std::string& input : {std::string("\xC3", 1), std::string("\xFF", 1)}) {
        DRW_TextCodec scoped, exact;
        scoped.setVersion(DRW::AC1015, true);
        exact.setVersion(DRW::AC1015, true);
        scoped.setDxfCodePagePolicy(Policy::DeclaredUtf8);
        exact.setDxfCodePagePolicy(Policy::ExactNamed);
        scoped.setCodePage("UTF-8", true);
        exact.setCodePage("UTF-8", true);
        scoped.reapplyCodePage("ANSI_1252", true);
        exact.reapplyCodePage("ANSI_1252", true);
        const auto actual = scoped.toUtf8(input);
        const auto expected = exact.toUtf8(input);
        t.expect(actual == expected
                     && scoped.lastDecodeObservation().issues == exact.lastDecodeObservation().issues,
                 "scoped UTF8 preserves the exact decoder's malformed-input behavior");
    }
    for (const char* page : {"UTF-8", "ANSI_1252"}) {
        const auto bytes = makeTextObservationDrawing(page, false, false, false, payload);
        { std::ofstream file(path, std::ios::binary | std::ios::trunc); file.write(bytes.data(), bytes.size()); }
        dx_data data;
        dx_iface importer;
        const bool read = importer.fileImport(path.string(), &data, false, Policy::DeclaredUtf8);
        t.expect(read && dx_iface::admitDxfSourceText(data).status
                             == dx_dxfSourceTextStatus::EvidenceUnavailable,
                 "strict source admission does not promote the new policy");
    }
    std::error_code error;
    std::filesystem::remove(path, error);
    std::cout << "Scoped declared UTF8 controls: " << cases << "\n";
}

void testExactCodePageReader(TestContext& t) {
    using Policy = DRW::DxfCodePagePolicy;
    using Issue = DRW::DxfTextIssue;
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-exact-reader-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directory);
    const std::string expected = "L\xC4\x84\xC4\xB8\xCB\x99Z";
    std::size_t handoffs = 0;
    for (const char* page : {"ISO8859-4", "iso-8859-4"}) for (bool modern : {false, true})
        for (bool pageFirst : {false, true}) for (int route = 0; route < 3; ++route) {
        auto bytes = makeTextObservationDrawing(page, modern, pageFirst, route == 2,
            modern ? expected : "L\xA1\xA2\xFFZ");
        // A raw semantic HEADER field precedes both declarations and must be
        // decoded only after version/page discovery, not through a default.
        std::ostringstream prefix(std::ios::binary), field(std::ios::binary);
        std::unique_ptr<dxfWriter> prefixWriter = route == 2
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&prefix))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&prefix));
        std::unique_ptr<dxfWriter> fieldWriter = route == 2
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&field))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&field));
        prefixWriter->writeString(0, "SECTION"); prefixWriter->writeString(2, "HEADER");
        fieldWriter->writeString(9, "$DIMPOST");
        fieldWriter->writeString(1, modern ? "HDR\xC4\x84Z" : "HDR\xA1Z");
        const auto headerAt = bytes.find(prefix.str());
        t.expect(headerAt != std::string::npos, "authored HEADER prefix is present before inserting its deferred text");
        if (headerAt != std::string::npos) bytes.insert(headerAt + prefix.str().size(), field.str());
        const auto path = directory / (std::to_string(handoffs) + ".dxf");
        if (route != 0) { std::ofstream file(path, std::ios::binary); file.write(bytes.data(), bytes.size()); }
        dx_data data; PreparedDxInterface sink; sink.attach(&data);
        dxfRW reader(path.string().c_str());
        t.expect(reader.dxfCodePagePolicy() == Policy::Compatible, "ordinary facade input mapping default stays compatible");
        reader.setDxfCodePagePolicy(Policy::ExactNamed);
        const bool read = route == 0 ? reader.readAscii(&sink, false, bytes) : reader.read(&sink, false);
        const auto* text = data.mBlock->ent.empty() ? nullptr : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        const auto* line = data.mBlock->ent.empty() ? nullptr : dynamic_cast<const DRW_Line*>(data.mBlock->ent.back());
        const auto seen = reader.getTextReadObservations();
        const auto normalized = std::string_view(page) == "ISO8859-4" ? "ANSI_1257" : "ANSI_1252";
        t.expect(read && text && text->text == expected && line && line->eType == DRW::LINE
                     && line->basePoint.x == 1 && line->basePoint.y == 2 && line->basePoint.z == 3
                     && line->secPoint.x == 4 && line->secPoint.y == 5 && line->secPoint.z == 6
                     && data.mBlock->ent.size() == 2 && seen.codePagePolicy == Policy::ExactNamed
                     && !seen.hasIssues() && (seen.exactNamedDecodeCalls > 0) == !modern
                     && seen.unavailableNamedDecodeCalls == 0
                     && data.headerC.dxfCodePageDeclaration() == page
                     && headerString(data.headerC, "$DIMPOST") == "HDR\xC4\x84Z"
                     && headerString(data.headerC, "$DWGCODEPAGE") == normalized,
                 "exact input reaches typed callbacks across HEADER order/file/memory/binary while modern UTF8 and source history remain distinct");
        ++handoffs;
    }
    std::size_t latin1Routes = 0;
    for (bool binary : {false, true}) {
        auto bytes = makeTextObservationDrawing("LATIN1", false, false, binary, "L\x80Z");
        const auto path = directory / (binary ? "latin1-binary.dxf" : "latin1-ascii.dxf");
        if (binary) {
            std::ofstream file(path, std::ios::binary);
            file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        }
        dx_data data;
        PreparedDxInterface sink;
        sink.attach(&data);
        dxfRW reader(path.string().c_str());
        reader.setDxfCodePagePolicy(Policy::ExactNamed);
        const bool read = binary ? reader.read(&sink, false) : reader.readAscii(&sink, false, bytes);
        const auto* text = data.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        const auto observed = reader.getTextReadObservations();
        t.expect(read && text && text->text == "L\xC2\x80Z"
                     && data.mBlock->ent.size() == 2 && observed.exactNamedDecodeCalls > 0
                     && observed.profileCount(DRW::DxfTextSourceProfile::Iso8859_1) > 0
                     && !observed.hasIssues()
                     && data.headerC.dxfCodePageDeclaration() == "LATIN1"
                     && headerString(data.headerC, "$DWGCODEPAGE") == "ANSI_1252",
                 "exact Latin-1 reaches ASCII/binary DXF callbacks without changing compatible HEADER normalization");
        ++latin1Routes;
    }
    t.expect(latin1Routes == 2u, "exact Latin-1 controls cover both DXF encodings");
    std::size_t mtextRoutes = 0;
    for (const char* page : {"ISO8859-4", "ISO-8859-4"}) for (bool binary : {false,true}) {
        auto bytes = makeTextObservationDrawing(page, false, false, binary, "L\xA1\xA2\xFFZ");
        const auto marker = bytes.find("TEXT");
        t.expect(marker != std::string::npos, "authored entity token is present before making the MTEXT control");
        if (marker != std::string::npos) bytes.replace(marker, 4, "MTEXT");
        const auto path = directory / ("mtext-" + std::to_string(mtextRoutes) + ".dxf");
        { std::ofstream file(path,std::ios::binary); file.write(bytes.data(),bytes.size()); }
        dx_data data; PreparedDxInterface sink; sink.attach(&data); dxfRW reader(path.string().c_str());
        reader.setDxfCodePagePolicy(Policy::ExactNamed);
        const bool read = reader.read(&sink,false);
        const auto* text = data.mBlock->ent.empty() ? nullptr : dynamic_cast<const DRW_MText*>(data.mBlock->ent.front());
        t.expect(read && text && text->text == expected && !reader.getTextReadObservations().hasIssues()
                     && reader.getTextReadObservations().exactNamedDecodeCalls > 0 && data.mBlock->ent.size() == 2,
                 "assembled MTEXT uses the original exact mapping once in both file framings");
        ++mtextRoutes;
    }
    std::size_t unsupported = 0;
    const std::string unknownPage = std::string("ANSI_1252") + '\x81';
    for (const std::string& page : {std::string("EUC-JP"), unknownPage})
        for (bool binary : {false, true}) {
        const auto path = directory / ("unavailable-" + std::to_string(unsupported) + ".dxf");
        const auto bytes = makeTextObservationDrawing(page.c_str(), false, false, binary, "L\xA1\\U+0041Z");
        { std::ofstream file(path, std::ios::binary); file.write(bytes.data(), bytes.size()); }
        dx_data data; PreparedDxInterface sink; sink.attach(&data); dxfRW reader(path.string().c_str());
        reader.setDxfCodePagePolicy(Policy::ExactNamed);
        const bool read = reader.read(&sink, false);
        const auto* text = data.mBlock->ent.empty() ? nullptr : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        const auto seen = reader.getTextReadObservations();
        t.expect(read && text && text->text == "L\xEF\xBF\xBD\\U+0041Z"
                     && seen.issueCount(Issue::UnavailableCodePage) > 0
                     && seen.issueCount(Issue::ReplacedSource) > 0 && seen.unavailableNamedDecodeCalls > 0
                     && data.headerC.dxfCodePageDeclaration() == page,
                 "unavailable exact mappings replace and observe high bytes without guessing or metadata-prefix collapse");
        ++unsupported;
    }
    for (const char* page : {"UTF8", "UTF16"}) for (bool modern : {false,true}) {
        const bool utf16 = std::string_view(page) == "UTF16";
        auto bytes = makeTextObservationDrawing(page, modern, false, false,
            !modern && utf16 ? "AB" : "\xC3\xA9");
        dx_data data; PreparedDxInterface sink; sink.attach(&data);
        dxfRW reader((directory / "unicode-profile.dxf").string().c_str());
        reader.setDxfCodePagePolicy(Policy::ExactNamed);
        t.expect(reader.readAscii(&sink, false, bytes)
                     && (reader.getTextReadObservations().issueCount(Issue::UnsupportedEncodingProfile) > 0) == !modern,
                 "an available Unicode decoder does not admit a legacy Unicode wire profile; modern metadata remains inert");
    }
    auto good = makeTextObservationDrawing("ISO8859-4", false, true, false, "L\xA1Z");
    {
        dx_data data; dxfRW reader((directory / "snapshot.dxf").string().c_str());
        class ChangingSink final : public dx_iface {
        public:
            explicit ChangingSink(dxfRW& reader) : reader(reader) {}
            void attach(dx_data* data) { cData = data; currentBlock = data->mBlock; }
            void attachWriter(dxfRW* writer) { dxfW = writer; }
            void addText(const DRW_Text& value) override {
                reader.setDxfCodePagePolicy(Policy::Compatible);
                dx_iface::addText(value);
            }
            dxfRW& reader;
        } sink(reader);
        sink.attach(&data); reader.setDxfCodePagePolicy(Policy::ExactNamed);
        t.expect(reader.readAscii(&sink, false, good), "exact snapshot callback read succeeds");
        const auto retained = reader.getTextReadObservations();
        const auto* first = dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        t.expect(first && first->text == "L\xC4\x84Z" && retained.codePagePolicy == Policy::ExactNamed
                     && reader.dxfCodePagePolicy() == Policy::Compatible && retained.exactNamedDecodeCalls > 0,
                 "callback policy mutation does not alter the admitted reader or its owned policy snapshot");
        t.expect(!reader.readAscii(nullptr, false, good)
                     && sameTextObservations(retained, reader.getTextReadObservations()),
                 "rejected null-interface memory reads preserve the previous policy snapshot");
        sink.attachWriter(&reader);
        t.expect(reader.write(&sink, DRW::AC1018, false)
                     && sameTextObservations(retained, reader.getTextReadObservations()),
                 "input mapping policy does not alter writer policy or the retained read observations");
        sink.attachWriter(nullptr);
        dx_data next; sink.attach(&next);
        t.expect(reader.readAscii(&sink, false, good)
                     && reader.getTextReadObservations().codePagePolicy == Policy::Compatible
                     && reader.getTextReadObservations().exactNamedDecodeCalls == 0
                     && reader.getTextReadObservations().hasIssues() && !retained.hasIssues(),
                 "next admitted read uses the changed policy while copied previous evidence remains exact");
    }
    {
        auto first = makeTextObservationDrawing("EUC-JP", false, false, false, "\xA1");
        auto second = makeTextObservationDrawing("ISO8859-4", false, false, false, "\xA1");
        for (const auto& pair : {std::pair<std::string,std::string>{"\nA\n","\nC\n"}, {"\nB\n","\nD\n"}}) {
            const auto at = second.find(pair.first); if (at != std::string::npos) second.replace(at, pair.first.size(), pair.second);
        }
        first.resize(first.rfind("0\nEOF\n")); first += second;
        dx_data data; PreparedDxInterface sink; sink.attach(&data);
        dxfRW reader((directory / "cumulative.dxf").string().c_str()); reader.setDxfCodePagePolicy(Policy::ExactNamed);
        t.expect(reader.readAscii(&sink, false, first)
                     && reader.getTextReadObservations().unavailableNamedDecodeCalls > 0
                     && reader.getTextReadObservations().exactNamedDecodeCalls > 0
                     && reader.getTextReadObservations().hasIssues()
                     && data.headerC.dxfCodePageDeclaration() == "ISO8859-4" && data.mBlock->ent.size() == 4,
                 "later exact metadata cannot wash earlier unavailable decoding out of cumulative evidence");
    }
    {
        auto invalid = good; const auto at = invalid.find("\nB\n");
        t.expect(at != std::string::npos, "late-failure source has its distinct LINE handle");
        if (at != std::string::npos) invalid.replace(at + 1, 1, "INVALID_HANDLE");
        dxfRW reader((directory / "retry.dxf").string().c_str()); reader.setDxfCodePagePolicy(Policy::ExactNamed);
        dx_data bad, fresh; PreparedDxInterface sink; sink.attach(&bad);
        t.expect(!reader.readAscii(&sink, false, invalid) && reader.getTextReadObservations().exactNamedDecodeCalls > 0,
                 "late record failure retains completed exact-prefix observations");
        sink.attach(&fresh);
        t.expect(reader.readAscii(&sink, false, good) && !reader.getTextReadObservations().hasIssues(),
                 "same facade corrected retry resets observations and still uses the explicit mapping policy");
    }
    {
        DRW_TextCodec codec; codec.setDxfCodePagePolicy(Policy::ExactNamed);
        codec.setDxfTextEncoding(DRW::DxfTextEncoding::LegacyLibreCadUtf8);
        codec.setCodePage("ISO-8859-4", true); codec.setVersion(DRW::AC1015, true); codec.reapplyCodePage("ANSI_1252", true);
        t.expect(codec.toUtf8("\xA1") == "\xC4\x84" && codec.lastDecodeObservation().exactNamedMapping
                     && !codec.lastDecodeObservation().recovery && codec.fromUtf8("\xC4\x84") == "\\U+0104",
                 "original exact ISO mapping survives normalized reapplication and cannot become CP1252 recovery/output encoding");
        codec.setCodePage("CP1252", true);
        t.expect(codec.toUtf8("\xC3\xA9") == "\xC3\xA9" && codec.lastDecodeObservation().recovery,
                 "explicit input-only recovery remains available for an actual CP1252 mapping");
        codec.setCodePage("EUC-JP", true);
        t.expect(codec.toUtf8("\\U+0104Z") == "\xC4\x84Z" && codec.lastDecodeObservation().issues == 0,
                 "decoder-independent ASCII and represented CIF do not require an unavailable byte mapping");
        DRW_TextCodec other; other.setCodePage("ISO8859-4", true); other.setVersion(DRW::AC1015, true);
        codec.swap(other);
        t.expect(other.dxfCodePagePolicy() == Policy::ExactNamed && other.toUtf8("\xA1") == "\xEF\xBF\xBD",
                 "swap transfers exact policy and unavailable resolution with their codec state");
        DRW_TextCodec moved(std::move(other));
        t.expect(moved.toUtf8("\xA1") == "\xEF\xBF\xBD" && moved.lastDecodeObservation().unavailableNamedMapping,
                 "move retains exact policy state without borrowing declaration bytes");
        moved.setVersion(DRW::AC1015, false); moved.setCodePage("ISO8859-4", false);
        t.expect(moved.toUtf8("\xA1").empty() && !moved.lastDecodeObservation().exactNamedMapping,
                 "DXF input mapping policy does not change a DWG byte-codec channel");
    }
    {
        dxfRW missing((directory / "never-created.dxf").string().c_str());
        missing.setDxfCodePagePolicy(Policy::ExactNamed);
        dx_data data; PreparedDxInterface sink; sink.attach(&data);
        t.expect(!missing.read(&sink, false) && missing.getTextReadObservations().codePagePolicy == Policy::ExactNamed
                     && missing.getTextReadObservations().semanticDecodeCalls == 0,
                 "admitted early file failure records its requested policy without inventing decode events");
        DRW_DxfTextReadObservations oldPrefix {1,2,3,4,5};
        t.expect(oldPrefix.semanticDecodeCalls == 1 && oldPrefix.nonAsciiDecodeCalls == 2
                     && oldPrefix.legacyByteDecodeCalls == 3 && oldPrefix.recoveryDecodeCalls == 4
                     && oldPrefix.issueDecodeCalls == 5 && oldPrefix.exactNamedDecodeCalls == 0
                     && oldPrefix.codePagePolicy == Policy::Compatible,
                 "appended observation fields preserve the original aggregate initialization prefix");
        DRW_DxfTextReadObservations saturated;
        saturated.exactNamedDecodeCalls = saturated.unavailableNamedDecodeCalls = (std::numeric_limits<std::uint64_t>::max)();
        DRW_TextDecodeObservation value; value.exactNamedMapping = value.unavailableNamedMapping = true;
        dxfReader::appendTextReadObservation(saturated, value, 1, 0, false);
        t.expect(saturated.counterSaturated && saturated.exactNamedDecodeCalls == (std::numeric_limits<std::uint64_t>::max)()
                     && saturated.unavailableNamedDecodeCalls == (std::numeric_limits<std::uint64_t>::max)(),
                 "new mapping observation counters saturate without rollover or clearing existing evidence");
    }
    std::cout << "Exact reader policy: handoffs=" << handoffs << ", MTEXT routes=" << mtextRoutes << ", unavailable routes=" << unsupported
              << ", Unicode profile controls=4; callback/write/reuse/cumulative/failure/recovery/move/saturation controls pass\n";
    if (t.failures == 0) std::filesystem::remove_all(directory);
    else std::cerr << "Exact reader evidence: " << directory << '\n';
}

void testTextObservationHandoff(TestContext& t) {
    using Issue = DRW_DxfTextIssue;
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-text-observations-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directory);
    struct Row {
        const char* page;
        bool modern;
        std::string bytes, expected;
        std::uint32_t issues;
    };
    const Row rows[] = {
        {"ISO8859-4", false, "L\xA1R", "LR", textIssueMask({Issue::CompatibilityCodePage, Issue::UndefinedByteSequence, Issue::DiscardedSource})},
        {"local-unknown", false, "plain", "plain", 0},
        {"local-unknown", false, "\\U+0410", "\xD0\x90", 0},
        {"CP866", false, "\x80", "\xE2\x82\xAC", textIssueMask({Issue::UnavailableCodePage})},
        {"ANSI_1252", false, "L\x81R", "LR", textIssueMask({Issue::UndefinedByteSequence, Issue::DiscardedSource})},
        {"local-unknown", true, "\xC3\xA9", "\xC3\xA9", 0},
        {"ANSI_1252", true, "L\x80R", "L\x80R", textIssueMask({Issue::InvalidUtf8, Issue::InvalidUnicodeOutput})},
        {"ANSI_1252", false, "\\M+48861", "\\M+48861", textIssueMask({Issue::UnrepresentedEscape})},
        {"ANSI_1252", false, "\\U+12G4", "\\U+12G4", textIssueMask({Issue::MalformedEscape, Issue::UnrepresentedEscape})},
        {"ANSI_1252", true, "\\U+D800", "\\U+D800", textIssueMask({Issue::InvalidUnicodeOutput, Issue::UnrepresentedEscape})},
        {"ANSI_932", false, "L\x82", "L\xE3\x83\xBB", textIssueMask({Issue::UndefinedByteSequence, Issue::ReplacedSource})},
        {"ANSI_1252", true, "\\U+D800", "\\U+D800", textIssueMask({Issue::InvalidUnicodeOutput, Issue::UnrepresentedEscape})},
        {"UTF8", false, "\xC3\xA9", "\xC3\x83\xC2\xA9", textIssueMask({Issue::ReappliedCodePage})},
        {nullptr, false, "\xE9", "\xC3\xA9", textIssueMask({Issue::UnspecifiedCodePage})},
        {"ISO8859-4", false, "plain", "plain", 0},
        {"local-\x81", false, "plain", "plain", 0}
    };
    std::size_t cases = 0;
    for (const auto& row : rows) for (bool pageFirst : {false, true})
        for (int route = 0; route < 3; ++route) {
        auto bytes = makeTextObservationDrawing(row.page, row.modern, pageFirst, route == 2, row.bytes);
        const auto path = directory / (std::to_string(cases) + ".dxf");
        if (route != 0) {
            std::ofstream output(path, std::ios::binary);
            output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        }
        dx_data data;
        PreparedDxInterface sink;
        sink.attach(&data);
        DRW_DxfTextReadObservations observed;
        bool read = false;
        {
            dxfRW facade(path.string().c_str());
            read = route == 0 ? facade.readAscii(&sink, false, bytes) : facade.read(&sink, false);
            observed = facade.getTextReadObservations();
            t.expect(facade.getError() == DRW::BAD_NONE && !facade.getLastDiagnostic().failed(),
                     "text observations do not change the tolerant primary read result");
        }
        const auto* text = data.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        bool correct = read && text != nullptr && text->text == row.expected
            && data.mBlock->ent.size() == 2 && observed.issueMask == row.issues
            && observed.issueDecodeCalls == (row.issues != 0 ? 1u : 0u)
            && observed.semanticDecodeCalls != 0 && !observed.counterSaturated;
        if (row.issues != 0)
            correct = correct && observed.firstGroupCode == 1 && observed.hasFirstRecord
                && observed.firstRecord != 0 && observed.firstIssueMask == row.issues
                && observed.hasFirstValueEndOffset && observed.firstValueEndOffset != 0
                && observed.firstValueEndOffset <= bytes.size();
        for (std::size_t i = 0; i < observed.issueCalls.size(); ++i)
            correct = correct && observed.issueCalls[i] == ((row.issues & (1u << i)) != 0 ? 1u : 0u);
        t.expect(correct, "owned facade snapshot preserves source issues across metadata order/memory/ASCII/binary");
        if (!correct) std::cerr << "Handoff row " << cases << " issues=" << observed.issueMask
                                << " expected=" << row.issues << '\n';
        ++cases;
    }

    auto bad = makeTextObservationDrawing("ISO8859-4", false, false, false, "L\xA1R");
    auto clean = makeTextObservationDrawing("ANSI_1252", false, false, false, "plain");
    dxfRW reusable((directory / "write-preserves-snapshot.dxf").string().c_str());
    dx_data data;
    PreparedDxInterface sink;
    sink.attach(&data);
    t.expect(reusable.readAscii(&sink, false, bad), "lifecycle starts with observed lossy source");
    const auto retained = reusable.getTextReadObservations();
    t.expect(!reusable.readAscii(nullptr, false, clean)
                 && sameTextObservations(retained, reusable.getTextReadObservations()),
             "readAscii null-interface rejection preserves the last source snapshot");
    sink.attachWriter(&reusable);
    t.expect(reusable.write(&sink, DRW::AC1024, false)
                 && sameTextObservations(retained, reusable.getTextReadObservations()),
             "write preserves last-read observations without adding a text-loss policy");
    sink.attachWriter(nullptr);
    dx_data fresh;
    sink.attach(&fresh);
    t.expect(reusable.readAscii(&sink, false, clean)
                 && !reusable.getTextReadObservations().hasIssues() && retained.hasIssues(),
             "next admitted read resets observations without changing a copied snapshot");
    const auto at = bad.find("\nB\n");
    auto invalid = bad;
    if (at != std::string::npos) invalid.replace(at + 1, 1, "INVALID_HANDLE");
    dx_data partial;
    sink.attach(&partial);
    t.expect(at != std::string::npos && !reusable.readAscii(&sink, false, invalid)
                 && reusable.getTextReadObservations().issueMask == retained.issueMask,
             "later primary record failure keeps earlier source-loss observations");
    t.expect(!reusable.read(nullptr, false)
                 && reusable.getTextReadObservations().semanticDecodeCalls == 0,
             "admitted file read clears source observations even on early argument failure");

    class LiveSink final : public dx_iface {
    public:
        LiveSink(dx_data& data, dxfRW& facade, std::string& nested)
            : codec(facade), content(nested) { cData = &data; currentBlock = data.mBlock; }
        void addText(const DRW_Text& value) override {
            during = codec.getTextReadObservations();
            nestedRejected = !codec.readAscii(this, false, content)
                && !codec.write(this, DRW::AC1024, false)
                && sameTextObservations(during, codec.getTextReadObservations());
            if (throwNow) throw std::runtime_error("authored observation callback failure");
            dx_iface::addText(value);
        }
        dxfRW& codec;
        std::string& content;
        DRW_DxfTextReadObservations during;
        bool nestedRejected {false}, throwNow {false};
    };
    dx_data liveData;
    LiveSink live(liveData, reusable, clean);
    t.expect(reusable.readAscii(&live, false, bad) && live.nestedRejected
                 && live.during.issueMask == retained.issueMask
                 && reusable.getTextReadObservations().issueMask == retained.issueMask,
             "callback snapshots and rejected nested operations preserve active read observations");
    live.throwNow = true;
    bool threw = false;
    try { (void)reusable.readAscii(&live, false, bad); }
    catch (const std::runtime_error&) { threw = true; }
    t.expect(threw && reusable.getTextReadObservations().issueMask == retained.issueMask,
             "scope unwind retains completed decode observations after a throwing callback");
    dx_data afterThrow;
    sink.attach(&afterThrow);
    t.expect(reusable.readAscii(&sink, false, clean) && !reusable.getTextReadObservations().hasIssues(),
             "corrected same-facade read resets after callback exception");

    // Deferred HEADER values are decoded after metadata discovery. Their
    // original physical positions are unavailable; never label ENDSEC as it.
    std::string deferred = "0\nSECTION\n2\nHEADER\n9\n$CLAYER\n8\nL\x81R\n"
        "9\n$ACADVER\n1\nAC1015\n9\n$DWGCODEPAGE\n3\nANSI_1252\n"
        "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nLINE\n5\nA\n8\n0\n"
        "10\n1\n20\n2\n11\n3\n21\n4\n0\nENDSEC\n0\nEOF\n";
    dx_data headerData;
    sink.attach(&headerData);
    t.expect(reusable.readAscii(&sink, false, deferred)
                 && reusable.getTextReadObservations().firstGroupCode == 8
                 && !reusable.getTextReadObservations().hasFirstRecord
                 && reusable.getTextReadObservations().firstRecord == 0
                 && !reusable.getTextReadObservations().hasFirstValueEndOffset
                 && reusable.getTextReadObservations().firstValueEndOffset == 0,
             "deferred HEADER context retains field code without fabricating a physical record");
    std::string changedMetadata =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n"
        "9\n$DWGCODEPAGE\n3\nISO8859-4\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n0\nTEXT\n5\nA\n8\n0\n"
        "10\n0\n20\n0\n40\n1\n1\n\xA1\n0\nENDSEC\n"
        "0\nSECTION\n2\nHEADER\n9\n$DWGCODEPAGE\n3\nANSI_1252\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n0\nTEXT\n5\nB\n8\n0\n"
        "10\n1\n20\n1\n40\n1\n1\nplain\n0\nENDSEC\n0\nEOF\n";
    dx_data changedData;
    sink.attach(&changedData);
    t.expect(reusable.readAscii(&sink, false, changedMetadata)
                 && headerString(changedData.headerC, "$DWGCODEPAGE") == "ANSI_1252"
                 && reusable.getTextReadObservations().issueMask == retained.issueMask
                 && reusable.getTextReadObservations().issueDecodeCalls == 1,
             "later canonical metadata and clean text cannot erase an earlier source-loss event");
    auto capped = makeCodePageDiagnosticDrawing("ISO8859-4", false, false, false, 20);
    const std::string oldPayload = "ascii-control";
    const auto cappedAt = capped.find(oldPayload);
    if (cappedAt != std::string::npos) capped.replace(cappedAt, oldPayload.size(), "\xA1");
    dx_data cappedData;
    sink.attach(&cappedData);
    t.expect(cappedAt != std::string::npos && reusable.readAscii(&sink, false, capped)
                 && reusable.getLastDiagnostic().secondary.size() == DRW_OperationDiagnostic::MaxSecondaryEntries
                 && reusable.getTextReadObservations().issueMask == retained.issueMask,
             "source-loss observations survive a full bounded diagnostic advisory list");
    reusable.setDxfTextEncoding(DRW::DxfTextEncoding::LegacyLibreCadUtf8);
    auto recovered = makeTextObservationDrawing("ANSI_1252", false, false, false, "\xC3\xA9");
    dx_data recoveredData;
    sink.attach(&recoveredData);
    t.expect(reusable.readAscii(&sink, false, recovered)
                 && !reusable.getTextReadObservations().hasIssues()
                 && reusable.getTextReadObservations().recoveryDecodeCalls != 0
                 && reusable.getTextReadObservations().legacyByteDecodeCalls == 0,
             "facade recovery observations describe the actual opt-in UTF8 path");
    const auto throwingPath = directory / "throwing-file-read.dxf";
    {
        std::ofstream output(throwingPath, std::ios::binary);
        output.write(bad.data(), static_cast<std::streamsize>(bad.size()));
    }
    DRW_DxfTextReadObservations fileUnwind;
    {
        dxfRW fileCodec(throwingPath.string().c_str());
        dx_data fileData;
        LiveSink fileSink(fileData, fileCodec, clean);
        fileSink.throwNow = true;
        bool fileThrew = false;
        try { (void)fileCodec.read(&fileSink, false); }
        catch (const std::runtime_error&) { fileThrew = true; }
        fileUnwind = fileCodec.getTextReadObservations();
        t.expect(fileThrew && fileUnwind.issueMask == retained.issueMask,
                 "file callback unwind snapshots observations without touching the destroyed stream");
    }
    dxfRW missing((directory / "not-created.dxf").string().c_str());
    dx_data missingData;
    sink.attach(&missingData);
    t.expect(missing.readAscii(&sink, false, bad) && !missing.read(&sink, false)
                 && missing.getTextReadObservations().semanticDecodeCalls == 0
                 && fileUnwind.issueMask == retained.issueMask,
             "file open failure resets new observations while destroyed-facade copies remain valid");
    std::cout << "Text observation facade handoffs=" << cases << ", lifecycle/context controls=15\n";
    if (t.failures == 0) std::filesystem::remove_all(directory);
    else std::cerr << "Text observation evidence: " << directory << '\n';
}

bool sameReadDiagnostic(const DRW_OperationDiagnostic& a,
                        const DRW_OperationDiagnostic& b) {
    if (a.operation != b.operation || a.phase != b.phase || a.cause != b.cause
        || a.code != b.code || a.message != b.message || a.offset != b.offset
        || a.handle != b.handle || a.hasOffset != b.hasOffset || a.hasHandle != b.hasHandle
        || a.secondary.size() != b.secondary.size()) return false;
    for (std::size_t i = 0; i < a.secondary.size(); ++i) {
        const auto& x = a.secondary[i];
        const auto& y = b.secondary[i];
        if (x.phase != y.phase || x.cause != y.cause || x.code != y.code
            || x.message != y.message || x.offset != y.offset || x.handle != y.handle
            || x.hasOffset != y.hasOffset || x.hasHandle != y.hasHandle) return false;
    }
    return true;
}

bool dxfPrefixMatches(const dx_dxfTextPrefix& prefix, std::string_view expected) {
    const auto retained = std::min(expected.size(), prefix.bytes.size());
    return prefix.sourceBytes == expected.size() && prefix.length == retained
        && prefix.truncated == (retained != expected.size())
        && std::equal(expected.begin(), expected.begin() + retained, prefix.bytes.begin());
}
}
