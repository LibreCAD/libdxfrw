#line 4210 "tests/gbk_codepage_tests.cpp"
namespace {
void testConverterDxfReadOutcome(TestContext& t) {
    using Kind = dx_dxfCodePageKind;
    using Issue = DRW_DxfTextIssue;
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-dxf-import-outcome-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directory);
    const auto writeInput = [&](const std::string& name, const std::string& bytes) {
        const auto path = directory / name;
        std::ofstream output(path, std::ios::binary);
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!output) throw std::runtime_error("authored outcome input could not be written");
        return path;
    };
    struct Row { const char* page; bool modern; std::string bytes; Kind kind; };
    const Row rows[] = {
        {"ANSI_1252", false, "plain", Kind::Canonical},
        {"CP1252", false, "\xE9", Kind::ExactAlias},
        {"ISO8859-4", false, "L\xA1R", Kind::CompatibilityAlias},
        {"CP866", false, "\x80", Kind::Unavailable},
        {"local-unknown", false, "plain", Kind::Unknown},
        {"local-unknown", true, "\xC3\xA9", Kind::Unknown},
        {nullptr, false, "\xE9", Kind::Unspecified},
        {"", false, "\xE9", Kind::Unknown},
        {"ANSI_1252", true, "\x80", Kind::Canonical}
    };
    std::size_t handoffs = 0;
    for (const auto& row : rows) for (bool pageFirst : {false, true})
        for (bool binary : {false, true}) {
        const auto bytes = makeTextObservationDrawing(row.page, row.modern, pageFirst, binary, row.bytes);
        const auto path = writeInput(std::to_string(handoffs) + ".dxf", bytes);
        dx_data reference;
        PreparedDxInterface referenceSink;
        referenceSink.attach(&reference);
        dxfRW reader(path.string().c_str());
        const bool direct = reader.read(&referenceSink, false);
        dx_dxfReadOutcome owned;
        {
            dx_data data;
            dx_iface adapter;
            const bool imported = adapter.fileImport(path.string(), &data, false);
            owned = data.dxfReadOutcome;
            const bool correct = imported == direct && data.sourceFormat == dx_source_format::DXF
                         && !data.dwgReadOutcome.attempted && owned.attempted
                         && owned.readReturned && !owned.readThrew && owned.operationSucceeded
                         && owned.sourceVersion == reader.getSourceVersion()
                         && owned.codecVersion == reader.getVersion() && owned.error == reader.getError()
                         && owned.diagnosticAvailable && !owned.diagnosticCaptureFailed
                         && sameReadDiagnostic(owned.diagnostic, reader.getLastDiagnostic())
                         && sameTextObservations(owned.observations, reader.getTextReadObservations())
                         && owned.headerDelivered && owned.hasCodePageDeclaration == (row.page != nullptr)
                         && owned.finalDeclarationKind == row.kind
                         && dxfPrefixMatches(owned.finalDeclaration, row.page == nullptr ? "" : row.page)
                         && dxfPrefixMatches(owned.finalDeclarationSelection,
                             row.page == nullptr ? "" : row.kind == Kind::CompatibilityAlias ? "ANSI_1257" : "ANSI_1252")
                         && dxfPrefixMatches(owned.finalNormalizedCodePage, headerString(data.headerC, "$DWGCODEPAGE"));
            t.expect(correct,
                     "converter owns exact DXF outcomes without altering ASCII/binary/metadata-order reads");
            if (!correct) std::cerr << "Outcome handoff row=" << handoffs
                << " page=" << (row.page == nullptr ? "<absent>" : row.page)
                << " kind=" << static_cast<int>(owned.finalDeclarationKind)
                << " expectedKind=" << static_cast<int>(row.kind)
                << " declared=" << owned.hasCodePageDeclaration
                << " normalized=" << headerString(data.headerC, "$DWGCODEPAGE") << '\n';
        }
        t.expect(owned.readReturned && sameTextObservations(owned.observations, reader.getTextReadObservations()),
                 "copied converter outcome survives both facade and model destruction");
        ++handoffs;
    }

    std::size_t versionControls = 0;
    for (const char* version : {"", "AC9999", "AC1018", "AC1032"}) {
        std::string bytes = "0\nSECTION\n2\nHEADER\n";
        if (*version != '\0') bytes += std::string("9\n$ACADVER\n1\n") + version + '\n';
        bytes += "0\nENDSEC\n0\nEOF\n";
        const auto path = writeInput("version-" + std::to_string(versionControls) + ".dxf", bytes);
        dx_data data;
        dx_iface adapter;
        const auto accepted = std::string_view(version) == "AC1018" ? DRW::AC1018
            : std::string_view(version) == "AC1032" ? DRW::AC1032 : DRW::UNKNOWNV;
        const auto codecVersion = std::string_view(version) == "AC9999" ? DRW::UNKNOWNV
            : accepted == DRW::AC1018 ? DRW::AC1015 : DRW::AC1021;
        const bool imported = adapter.fileImport(path.string(), &data, false);
        const bool correct = imported
                     && data.dxfReadOutcome.sourceVersion == accepted
                     && data.dxfReadOutcome.codecVersion == codecVersion;
        t.expect(correct,
                 "accepted source revision remains separate from default/folded codec revision");
        if (!correct) std::cerr << "Version control=" << version << " accepted="
            << data.dxfReadOutcome.sourceVersion << " codec=" << data.dxfReadOutcome.codecVersion << '\n';
        ++versionControls;
    }
    {
        const auto path = writeInput("version-repeated.dxf",
            "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1021\n9\n$ACADVER\n1\nAC1009\n0\nENDSEC\n0\nEOF\n");
        dx_data data;
        dx_iface adapter;
        t.expect(adapter.fileImport(path.string(), &data, false)
                     && data.dxfReadOutcome.sourceVersion == DRW::AC1021
                     && headerString(data.headerC, "$ACADVER") == "AC1009",
                 "last raw lower-revision spelling cannot masquerade as accepted source authority");
        ++versionControls;
    }

    const auto lossy = makeTextObservationDrawing("ISO8859-4", false, false, false, "L\xA1R");
    const auto clean = makeTextObservationDrawing("ANSI_1252", false, false, false, "plain");
    const auto lossyPath = writeInput("lossy.dxf", lossy);
    const auto cleanPath = writeInput("clean.dxf", clean);
    dx_data reused;
    dx_iface adapter;
    t.expect(adapter.fileImport(lossyPath.string(), &reused, false), "outcome reuse starts with lossy source");
    const auto saved = reused.dxfReadOutcome;
    auto invalid = lossy;
    const auto at = invalid.find("\nB\n");
    if (at != std::string::npos) invalid.replace(at + 1, 1, "INVALID_HANDLE");
    const auto invalidPath = writeInput("later-invalid.dxf", invalid);
    t.expect(at != std::string::npos && !adapter.fileImport(invalidPath.string(), &reused, false)
                 && reused.dxfReadOutcome.readReturned && !reused.dxfReadOutcome.operationSucceeded
                 && reused.dxfReadOutcome.sourceVersion == DRW::AC1015
                 && reused.dxfReadOutcome.error != DRW::BAD_NONE
                 && reused.dxfReadOutcome.diagnostic.failed()
                 && reused.dxfReadOutcome.observations.issueMask == saved.observations.issueMask,
             "failed read retains accepted revision, primary diagnostic and earlier decode loss separately");
    t.expect(!adapter.fileImport((directory / "missing.dxf").string(), &reused, false)
                 && reused.dxfReadOutcome.attempted && reused.dxfReadOutcome.readReturned
                 && reused.dxfReadOutcome.sourceVersion == DRW::UNKNOWNV
                 && reused.dxfReadOutcome.error == DRW::BAD_OPEN
                 && !reused.dxfReadOutcome.headerDelivered
                 && !reused.dxfReadOutcome.hasCodePageDeclaration
                 && reused.dxfReadOutcome.finalDeclaration.sourceBytes == 0
                 && reused.dxfReadOutcome.observations.semanticDecodeCalls == 0,
             "open failure resets evidence rather than inheriting the reused model's old HEADER");
    const auto earlyPath = writeInput("early-invalid.dxf", "not-a-group\nvalue\n");
    t.expect(!adapter.fileImport(earlyPath.string(), &reused, false)
                 && reused.dxfReadOutcome.readReturned && !reused.dxfReadOutcome.readThrew
                 && reused.dxfReadOutcome.sourceVersion == DRW::UNKNOWNV
                 && !reused.dxfReadOutcome.headerDelivered
                 && reused.dxfReadOutcome.diagnosticAvailable
                 && reused.dxfReadOutcome.diagnostic.failed(),
             "early parser failure retains its diagnostic without stale header/revision evidence");
    t.expect(adapter.fileImport(cleanPath.string(), &reused, false)
                 && !reused.dxfReadOutcome.observations.hasIssues()
                 && saved.observations.hasIssues(),
             "corrected reuse clears the next outcome without changing copied prior evidence");
    t.expect(!adapter.fileImport((directory / "invalid.ext").string(), &reused, false)
                 && !reused.dxfReadOutcome.attempted && !reused.dwgReadOutcome.attempted
                 && reused.sourceFormat == dx_source_format::Unknown,
             "invalid-extension attempts clear both import outcome envelopes");
    const auto dwgPath = writeInput("local-truncated.dwg", "AC1027");
    t.expect(!adapter.fileImport(dwgPath.string(), &reused, false)
                 && !reused.dxfReadOutcome.attempted && reused.dwgReadOutcome.attempted
                 && reused.sourceFormat == dx_source_format::DWG,
             "changed-format read resets DXF evidence without changing DWG outcomes");

    auto capped = makeCodePageDiagnosticDrawing("ISO8859-4", false, false, false, 20);
    const auto cappedAt = capped.find("ascii-control");
    if (cappedAt != std::string::npos) capped.replace(cappedAt, 13, "\xA1");
    const auto cappedPath = writeInput("capped.dxf", capped);
    dx_data cappedData;
    t.expect(adapter.fileImport(cappedPath.string(), &cappedData, false)
                 && cappedData.dxfReadOutcome.diagnostic.secondary.size() == 16
                 && cappedData.dxfReadOutcome.observations.hasIssues(),
             "a full diagnostic advisory cap cannot erase converter source-loss state");
    const auto largePage = std::string(4096, 'x') + "-distinct-suffix";
    const auto longPath = writeInput("long-page.dxf",
        makeTextObservationDrawing(largePage.c_str(), false, false, false, "plain"));
    dx_data longData;
    t.expect(adapter.fileImport(longPath.string(), &longData, false)
                 && dxfPrefixMatches(longData.dxfReadOutcome.finalDeclaration, largePage)
                 && longData.dxfReadOutcome.finalDeclaration.truncated
                 && longData.headerC.dxfCodePageDeclaration() == largePage
                 && longData.dxfReadOutcome.finalDeclarationKind == Kind::Unknown,
             "bounded prefix retains total length/truncation while HEADER owns the full declaration");
    const std::string changed =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n9\n$DWGCODEPAGE\n3\nISO8859-4\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n0\nTEXT\n5\nA\n8\n0\n10\n0\n20\n0\n40\n1\n1\n\xA1\n0\nENDSEC\n"
        "0\nSECTION\n2\nHEADER\n9\n$DWGCODEPAGE\n3\nANSI_1252\n0\nENDSEC\n0\nEOF\n";
    const auto changedPath = writeInput("changed-metadata.dxf", changed);
    dx_data changedData;
    t.expect(adapter.fileImport(changedPath.string(), &changedData, false)
                 && changedData.dxfReadOutcome.finalDeclarationKind == Kind::Canonical
                 && dxfPrefixMatches(changedData.dxfReadOutcome.finalDeclaration, "ANSI_1252")
                 && changedData.dxfReadOutcome.observations.issueCount(Issue::DiscardedSource) == 1,
             "last canonical metadata does not relabel or erase earlier semantic loss");

    class ThrowingImport final : public dx_iface {
    public:
        bool headerThrow{false}, allocationFailure{false}, enabled{true};
        void addHeader(const DRW_Header* value) override {
            if (headerThrow) throw 71;
            dx_iface::addHeader(value);
        }
        void addText(const DRW_Text& value) override {
            if (enabled) {
                failImportObservationAllocations = allocationFailure;
                throw 73;
            }
            dx_iface::addText(value);
        }
    };
    for (int mode = 0; mode < 3; ++mode) {
        dx_data data;
        data.sourceVersion = DRW::AC1032;
        ThrowingImport throwing;
        throwing.headerThrow = mode == 0;
        throwing.allocationFailure = mode == 2;
        bool caughtOriginal = false;
        try { (void)throwing.fileImport(lossyPath.string(), &data, false); }
        catch (int sentinel) { failImportObservationAllocations = false; caughtOriginal = sentinel == (mode == 0 ? 71 : 73); }
        catch (...) { failImportObservationAllocations = false; }
        failImportObservationAllocations = false;
        const auto& outcome = data.dxfReadOutcome;
        const bool unwindEvidence = caughtOriginal && outcome.attempted && outcome.readThrew && !outcome.readReturned
            && !outcome.operationSucceeded && outcome.sourceVersion == DRW::UNKNOWNV
            && data.sourceVersion == DRW::AC1032 && outcome.headerDelivered == (mode != 0)
            && outcome.observations.hasIssues() == (mode != 0)
            && outcome.diagnosticAvailable == (mode != 2)
            && outcome.diagnosticCaptureFailed == (mode == 2);
        t.expect(unwindEvidence,
                 "RAII unwind retains prefix evidence without inventing a version or replacing the original exception");
        if (mode != 2)
            t.expect(outcome.diagnostic.secondary.size() == 1,
                     "throwing read preserves already recorded secondary advisories without synthesizing a primary failure");
        throwing.headerThrow = throwing.allocationFailure = throwing.enabled = false;
        dx_data retry;
        t.expect(throwing.fileImport(cleanPath.string(), &retry, false)
                     && retry.dxfReadOutcome.readReturned && !retry.dxfReadOutcome.readThrew
                     && !retry.dxfReadOutcome.observations.hasIssues()
                     && retry.dxfReadOutcome.diagnosticAvailable
                     && !retry.dxfReadOutcome.diagnosticCaptureFailed,
                 "same adapter recovers after callback/diagnostic-copy exceptions with fresh evidence");
    }
    std::cout << "Converter DXF outcome: handoffs=" << handoffs
              << ", version controls=" << versionControls
              << ", reuse/context controls=10, exception/retry pairs=3\n";
    if (t.failures == 0) std::filesystem::remove_all(directory);
    else std::cerr << "Converter DXF outcome evidence: " << directory << '\n';
}

void testConsumedTextProfiles(TestContext& t) {
    using Profile = DRW::DxfTextSourceProfile;
    using Mapping = DRW::DxfCodePagePolicy;
    using Status = dx_dxfSourceTextStatus;
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-consumed-profiles-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directory);
    const auto writeBytes = [](const std::filesystem::path& path, const std::string& bytes) {
        std::ofstream file(path, std::ios::binary); file.write(bytes.data(), bytes.size());
        if (!file) throw std::runtime_error("authored profile input could not be written");
    };
    const auto partitioned = [](const DRW_DxfTextReadObservations& value) {
        std::uint64_t total = 0; std::uint64_t mask = 0;
        for (std::size_t i = 0; i < value.sourceProfileCalls.size(); ++i) {
            const auto calls = value.sourceProfileCalls[i];
            if (calls > (std::numeric_limits<std::uint64_t>::max)() - total) return false;
            total += calls;
            if (calls) mask |= DRW::dxfTextSourceProfileMask(static_cast<Profile>(i));
        }
        return total == value.semanticDecodeCalls && mask == value.sourceProfileMask
            && value.profileCount(Profile::NoProfile) == 0;
    };
    struct Row { const char* page; const char* bytes; const char* expected; Profile profile; };
    // Independent literal anchors from the existing canonical codec controls,
    // not expected strings manufactured through a production converter.
    const Row rows[] = {
        {"ANSI_874", "\xA1", "\xE0\xB8\x81", Profile::Windows874},
        {"ANSI_932", "\x82\xA0", "\xE3\x81\x82", Profile::Windows932},
        {"ANSI_936", "\xD6\xD0", "\xE4\xB8\xAD", Profile::Windows936},
        {"ANSI_949", "\xB0\xA1", "\xEA\xB0\x80", Profile::Windows949},
        {"ANSI_950", "\xA4\xA4", "\xE4\xB8\xAD", Profile::Windows950},
        {"ANSI_1250", "\xA5", "\xC4\x84", Profile::Windows1250},
        {"ANSI_1251", "\xC0", "\xD0\x90", Profile::Windows1251},
        {"ANSI_1252", "\xE9", "\xC3\xA9", Profile::Windows1252},
        {"ANSI_1253", "\xC1", "\xCE\x91", Profile::Windows1253},
        {"ANSI_1254", "\xD0", "\xC4\x9E", Profile::Windows1254},
        {"ANSI_1255", "\xE0", "\xD7\x90", Profile::Windows1255},
        {"ANSI_1256", "\xC7", "\xD8\xA7", Profile::Windows1256},
        {"ANSI_1257", "\xC0", "\xC4\x84", Profile::Windows1257},
        {"ANSI_1258", "\xD5", "\xC6\xA0", Profile::Windows1258},
        {"MACINTOSH", "\x80", "\xC3\x84", Profile::MacRoman},
        {"ISO8859-2", "\x80", "\xC2\x80", Profile::Iso8859_2},
        {"ISO8859-3", "\xA1", "\xC4\xA6", Profile::Iso8859_3},
        {"ISO8859-5", "\xA1", "\xD0\x81", Profile::Iso8859_5},
        {"ISO8859-6", "\xAC", "\xD8\x8C", Profile::Iso8859_6},
        {"ISO8859-7", "\xC1", "\xCE\x91", Profile::Iso8859_7},
        {"ISO8859-8", "\xE0", "\xD7\x90", Profile::Iso8859_8},
        {"ISO8859-9", "\xD0", "\xC4\x9E", Profile::Iso8859_9},
        {"ISO8859-10", "\xA1", "\xC4\x84", Profile::Iso8859_10},
        {"ISO8859-11", "\xA1", "\xE0\xB8\x81", Profile::Iso8859_11},
        {"ISO8859-13", "\xA1", "\xE2\x80\x9D", Profile::Iso8859_13},
        {"ISO8859-14", "\xA1", "\xE1\xB8\x82", Profile::Iso8859_14},
        {"ISO8859-15", "\xA4", "\xE2\x82\xAC", Profile::Iso8859_15}
    };
    std::size_t handoffs = 0, exports = 0;
    for (const auto& row : rows) for (bool binary : {false,true}) {
        const auto input = directory / (std::to_string(handoffs) + ".dxf");
        const std::string expected = std::string("L") + row.expected + "Z";
        writeBytes(input, makeTextObservationDrawing(row.page, false, false, binary,
                                                    std::string("L") + row.bytes + "Z"));
        dx_data data; dx_iface adapter;
        const bool read = adapter.fileImport(input.string(), &data, false, Mapping::ExactNamed);
        const auto& observations = data.dxfReadOutcome.observations;
        const auto* text = data.mBlock->ent.empty() ? nullptr : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        const auto admission = dx_iface::admitDxfSourceText(data).status;
        const auto expectedAdmission = row.profile == Profile::MacRoman
                || row.profile == Profile::Iso8859_2
                || row.profile == Profile::Iso8859_3
                || row.profile == Profile::Iso8859_5
                || row.profile == Profile::Iso8859_6
                || row.profile == Profile::Iso8859_7
                || row.profile == Profile::Iso8859_8
                || row.profile == Profile::Iso8859_9
                || row.profile == Profile::Iso8859_10
                || row.profile == Profile::Iso8859_11
                || row.profile == Profile::Iso8859_13
                || row.profile == Profile::Iso8859_14
                || row.profile == Profile::Iso8859_15
            ? Status::UnsupportedProfile : Status::Admitted;
        t.expect(read && text && text->text == expected && partitioned(observations)
                     && observations.profileCount(row.profile) == 1 && !observations.hasIssues()
                     && data.headerC.dxfCodePageDeclaration() == row.page
                     && admission == expectedAdmission,
                 "exact bytes retain actual per-consumption identity and profile-specific support gating");
        if (row.profile == Profile::Windows932
            || row.profile == Profile::Windows949
            || row.profile == Profile::Windows1252)
            for (const auto target : {DRW::AC1018,DRW::AC1021}) {
            const auto output = directory / ("first-" + std::to_string(handoffs) + "-" + std::to_string(target) + ".dxf");
            t.expect(adapter.fileExport(output.string(), target, binary, &data, false, false,
                                         dx_dxfSourceTextPolicy::RequireValidSource, DRW::DxfTextWritePolicy::RequireLossless),
                     "profile-admitted exact input composes with explicit strict source and target output");
            if (row.profile == Profile::Windows949 && target == DRW::AC1018
                && !binary) {
                std::ifstream exportedInput(output, std::ios::binary);
                const std::string exportedBytes(
                    (std::istreambuf_iterator<char>(exportedInput)),
                    std::istreambuf_iterator<char>());
                const std::string expectedLegacyText = std::string("1\nL")
                    + makeMalformedBytes({0xB0, 0xA1}) + "Z\n";
                t.expect(exportedInput.good() || exportedInput.eof(),
                         "CP949 AC1018 output can be reopened as bytes");
                t.expect(exportedBytes.find("1\nAC1018\n") != std::string::npos
                             && exportedBytes.find("3\nANSI_949\n")
                                    != std::string::npos
                             && exportedBytes.find(expectedLegacyText)
                                    != std::string::npos,
                         "CP949 AC1018 output declares ANSI_949 and emits the exact B0 A1 legacy payload");
            }
            dx_data first; dx_iface next;
            t.expect(next.fileImport(output.string(), &first, false), "profile output first default read succeeds");
            const auto secondPath = directory / ("second-" + std::to_string(handoffs) + "-" + std::to_string(target) + ".dxf");
            t.expect(next.fileExport(secondPath.string(), target, binary, &first, false, false,
                                     dx_dxfSourceTextPolicy::RequireValidSource, DRW::DxfTextWritePolicy::RequireLossless),
                     "profile output second strict conversion succeeds");
            dx_data second;
            const bool thirdRead = next.fileImport(secondPath.string(), &second, false);
            const auto* finalText = second.mBlock->ent.empty() ? nullptr : dynamic_cast<const DRW_Text*>(second.mBlock->ent.front());
            const auto* line = second.mBlock->ent.empty() ? nullptr : dynamic_cast<const DRW_Line*>(second.mBlock->ent.back());
            t.expect(thirdRead && finalText && finalText->text == expected && line && line->eType == DRW::LINE
                         && line->basePoint.z == 3 && line->secPoint.z == 6 && second.mBlock->ent.size() == 2,
                     "profile-admitted repeated conversion retains literal Unicode and following nonzero-Z LINE");
            exports += 2;
        }
        ++handoffs;
    }
    std::size_t undefinedIso3Routes = 0;
    for (bool binary : {false, true}) {
        const auto input = directory / (binary ? "iso8859-3-undefined-binary.dxf"
                                               : "iso8859-3-undefined-ascii.dxf");
        std::string sourceText("L");
        sourceText.push_back(static_cast<char>(0xA5)); // undefined in ISO-8859-3
        sourceText += "Z";
        writeBytes(input, makeTextObservationDrawing("ISO8859-3", false, false,
                                                      binary, sourceText));
        dx_data data;
        dx_iface adapter;
        const bool read = adapter.fileImport(input.string(), &data, false,
                                              Mapping::ExactNamed);
        const auto& observations = data.dxfReadOutcome.observations;
        const auto* text = data.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        t.expect(read && text && text->text == "LZ"
                     && observations.profileCount(Profile::Iso8859_3) == 1
                     && observations.issueCount(DRW::DxfTextIssue::UndefinedByteSequence) > 0
                     && observations.issueCount(DRW::DxfTextIssue::DiscardedSource) > 0
                     && dx_iface::admitDxfSourceText(data).status == Status::ObservedIssues,
                 "ASCII/Binary DXF import observes and refuses support admission for undefined ISO-8859-3 bytes");
        ++undefinedIso3Routes;
    }
    std::size_t undefinedIso6Routes = 0;
    for (bool binary : {false, true}) {
        const auto input = directory / (binary ? "iso8859-6-undefined-binary.dxf"
                                               : "iso8859-6-undefined-ascii.dxf");
        std::string sourceText("L");
        sourceText.push_back(static_cast<char>(0xA1)); // undefined in ISO-8859-6
        sourceText += "Z";
        writeBytes(input, makeTextObservationDrawing("ISO8859-6", false, false,
                                                      binary, sourceText));
        dx_data data;
        dx_iface adapter;
        const bool read = adapter.fileImport(input.string(), &data, false,
                                              Mapping::ExactNamed);
        const auto& observations = data.dxfReadOutcome.observations;
        const auto* text = data.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        t.expect(read && text && text->text == "LZ"
                     && observations.profileCount(Profile::Iso8859_6) == 1
                     && observations.issueCount(DRW::DxfTextIssue::UndefinedByteSequence) > 0
                     && observations.issueCount(DRW::DxfTextIssue::DiscardedSource) > 0
                     && dx_iface::admitDxfSourceText(data).status == Status::ObservedIssues,
                 "ASCII/Binary DXF import observes and refuses support admission for undefined ISO-8859-6 bytes");
        ++undefinedIso6Routes;
    }
    std::size_t undefinedIso7Routes = 0;
    for (bool binary : {false, true}) {
        const auto input = directory / (binary ? "iso8859-7-undefined-binary.dxf"
                                               : "iso8859-7-undefined-ascii.dxf");
        std::string sourceText("L");
        sourceText.push_back(static_cast<char>(0xAE)); // undefined in ISO-8859-7
        sourceText += "Z";
        writeBytes(input, makeTextObservationDrawing("ISO8859-7", false, false,
                                                      binary, sourceText));
        dx_data data;
        dx_iface adapter;
        const bool read = adapter.fileImport(input.string(), &data, false,
                                              Mapping::ExactNamed);
        const auto& observations = data.dxfReadOutcome.observations;
        const auto* text = data.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        t.expect(read && text && text->text == "LZ"
                     && observations.profileCount(Profile::Iso8859_7) == 1
                     && observations.issueCount(DRW::DxfTextIssue::UndefinedByteSequence) > 0
                     && observations.issueCount(DRW::DxfTextIssue::DiscardedSource) > 0
                     && dx_iface::admitDxfSourceText(data).status == Status::ObservedIssues,
                 "ASCII/Binary DXF import observes and refuses support admission for undefined ISO-8859-7 bytes");
        ++undefinedIso7Routes;
    }
    std::size_t undefinedIso8Routes = 0;
    for (bool binary : {false, true}) {
        const auto input = directory / (binary ? "iso8859-8-undefined-binary.dxf"
                                               : "iso8859-8-undefined-ascii.dxf");
        std::string sourceText("L");
        sourceText.push_back(static_cast<char>(0xA1)); // undefined in ISO-8859-8
        sourceText += "Z";
        writeBytes(input, makeTextObservationDrawing("ISO8859-8", false, false,
                                                      binary, sourceText));
        dx_data data;
        dx_iface adapter;
        const bool read = adapter.fileImport(input.string(), &data, false,
                                              Mapping::ExactNamed);
        const auto& observations = data.dxfReadOutcome.observations;
        const auto* text = data.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        t.expect(read && text && text->text == "LZ"
                     && observations.profileCount(Profile::Iso8859_8) == 1
                     && observations.issueCount(DRW::DxfTextIssue::UndefinedByteSequence) > 0
                     && observations.issueCount(DRW::DxfTextIssue::DiscardedSource) > 0
                     && dx_iface::admitDxfSourceText(data).status == Status::ObservedIssues,
                 "ASCII/Binary DXF import observes and refuses support admission for undefined ISO-8859-8 bytes");
        ++undefinedIso8Routes;
    }
    std::size_t undefinedIso11Routes = 0;
    for (bool binary : {false, true}) {
        const auto input = directory / (binary ? "iso8859-11-undefined-binary.dxf"
                                               : "iso8859-11-undefined-ascii.dxf");
        std::string sourceText("L");
        sourceText.push_back(static_cast<char>(0xDB)); // undefined in ISO-8859-11
        sourceText += "Z";
        writeBytes(input, makeTextObservationDrawing("ISO8859-11", false, false,
                                                      binary, sourceText));
        dx_data data;
        dx_iface adapter;
        const bool read = adapter.fileImport(input.string(), &data, false,
                                              Mapping::ExactNamed);
        const auto& observations = data.dxfReadOutcome.observations;
        const auto* text = data.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        t.expect(read && text && text->text == "LZ"
                     && observations.profileCount(Profile::Iso8859_11) == 1
                     && observations.issueCount(DRW::DxfTextIssue::UndefinedByteSequence) > 0
                     && observations.issueCount(DRW::DxfTextIssue::DiscardedSource) > 0
                     && dx_iface::admitDxfSourceText(data).status == Status::ObservedIssues,
                 "ASCII/Binary DXF import observes and refuses source admission for undefined ISO-8859-11 bytes");
        ++undefinedIso11Routes;
    }
    // An ASCII legacy field and later modern non-ASCII text have intersecting
    // old counters, but neither actually consumed a noncanonical byte profile.
    for (bool isoBytes : {false,true}) {
        auto bytes = makeTextObservationDrawing("ISO8859-4", false, false, false, isoBytes ? "L\xA1Z" : "plain");
        bytes.resize(bytes.rfind("0\nEOF\n"));
        bytes += "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1021\n9\n$DWGCODEPAGE\n3\nANSI_1252\n0\nENDSEC\n"
                 "0\nSECTION\n2\nENTITIES\n0\nTEXT\n5\nC\n8\n0\n10\n0\n20\n0\n40\n1\n1\n\xC3\xA9\n0\nENDSEC\n0\nEOF\n";
        const auto path = directory / (isoBytes ? "mixed-iso.dxf" : "mixed-independent.dxf"); writeBytes(path, bytes);
        dx_data data; dx_iface adapter;
        t.expect(adapter.fileImport(path.string(), &data, false, Mapping::ExactNamed)
                     && data.dxfReadOutcome.observations.exactNamedDecodeCalls > 0
                     && data.dxfReadOutcome.observations.nonAsciiDecodeCalls > 0
                     && partitioned(data.dxfReadOutcome.observations)
                     && data.dxfReadOutcome.observations.profileCount(Profile::ModernUtf8) > 0
                     && (data.dxfReadOutcome.observations.profileCount(Profile::Iso8859_4) > 0) == isoBytes
                     && !data.dxfReadOutcome.observations.hasIssues()
                     && dx_iface::admitDxfSourceText(data).status == (isoBytes ? Status::UnsupportedProfile : Status::Admitted),
                 "actual cumulative profiles distinguish decoder-independent mixed versions from earlier ISO bytes despite identical old counter intersections");
    }
    {
        auto bytes = makeTextObservationDrawing("ANSI_1251", false, false, false, "\xC0");
        bytes.resize(bytes.rfind("0\nEOF\n"));
        bytes += "0\nSECTION\n2\nHEADER\n9\n$DWGCODEPAGE\n3\nANSI_1252\n0\nENDSEC\n"
                 "0\nSECTION\n2\nENTITIES\n0\nTEXT\n5\nC\n8\n0\n10\n0\n20\n0\n40\n1\n1\n\xE9\n0\nENDSEC\n0\nEOF\n";
        const auto path = directory / "two-windows.dxf"; writeBytes(path, bytes);
        dx_data data; dx_iface adapter;
        t.expect(adapter.fileImport(path.string(), &data, false, Mapping::ExactNamed)
                     && data.dxfReadOutcome.observations.profileCount(Profile::Windows1251) == 1
                     && data.dxfReadOutcome.observations.profileCount(Profile::Windows1252) == 1
                     && partitioned(data.dxfReadOutcome.observations)
                     && dx_iface::admitDxfSourceText(data).status == Status::Admitted,
                 "two consumed Windows profiles remain distinct beyond final HEADER normalization");
        const auto saved = data.dxfReadOutcome.observations;
        for (int mode = 0; mode < 6; ++mode) {
            auto& value = data.dxfReadOutcome.observations; value = saved;
            if (mode == 0) value.sourceProfileCalls = {};
            if (mode == 1) value.sourceProfileMask |= std::uint64_t{1} << 63;
            if (mode == 2) {
                ++value.sourceProfileCalls[0]; ++value.semanticDecodeCalls;
                value.sourceProfileMask |= DRW::dxfTextSourceProfileMask(Profile::NoProfile);
            }
            if (mode == 3) {
                value.sourceProfileCalls[0] = value.sourceProfileCalls[1] = (std::numeric_limits<std::uint64_t>::max)();
            }
            if (mode == 4) value.counterSaturated = true;
            if (mode == 5) ++value.semanticDecodeCalls;
            t.expect(dx_iface::admitDxfSourceText(data).status == Status::EvidenceUnavailable,
                     "missing/unknown/inconsistent/overflowed/saturated profile facts cannot authorize exact source conversion");
        }
        data.dxfReadOutcome.observations = saved;
        t.expect(dx_iface::admitDxfSourceText(data).admitted(), "restored source facts admit without changing the original owned snapshot");
    }
    {
        const auto path = directory / "latin1-unqualified-profile.dxf";
        writeBytes(path, makeTextObservationDrawing("LATIN1", false, false, false, "L\x80Z"));
        dx_data data;
        dx_iface adapter;
        const bool imported = adapter.fileImport(path.string(), &data, false, Mapping::ExactNamed);
        const auto* text = data.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        t.expect(imported && text && text->text == "L\xC2\x80Z"
                     && data.dxfReadOutcome.observations.profileCount(Profile::Iso8859_1) == 1
                     && dx_iface::admitDxfSourceText(data).status == Status::UnsupportedProfile,
                 "exact Latin-1 is decoded and identified but remains outside strict producer-profile admission");
    }
    for (const auto mapping : {Mapping::Compatible, Mapping::ExactNamed}) {
        auto bytes = makeTextObservationDrawing("ISO8859-4", false, false, false, "\xA2");
        dx_data data; PreparedDxInterface sink; sink.attach(&data); dxfRW reader("profile-memory.dxf");
        reader.setDxfCodePagePolicy(mapping);
        t.expect(reader.readAscii(&sink, false, bytes)
                     && reader.getTextReadObservations().profileCount(mapping == Mapping::ExactNamed ? Profile::Iso8859_4 : Profile::Windows1257) == 1,
                 "effective consumed decoder is distinct from the requested ISO family under Compatible versus ExactNamed");
    }
    for (const char* page : {"UTF8","UTF16"}) for (bool modern : {false,true}) {
        const bool utf16 = std::string_view(page) == "UTF16";
        auto bytes = makeTextObservationDrawing(page, modern, false, false, !modern && utf16 ? "AB" : "\xC3\xA9");
        dx_data data; PreparedDxInterface sink; sink.attach(&data); dxfRW reader("unicode-profile-memory.dxf");
        reader.setDxfCodePagePolicy(Mapping::ExactNamed);
        const bool read = reader.readAscii(&sink, false, bytes);
        const auto observations = reader.getTextReadObservations();
        const auto expected = modern ? Profile::ModernUtf8 : utf16 ? Profile::LegacyUtf16 : Profile::NonModernUtf8;
        t.expect(read && partitioned(observations) && observations.profileCount(expected) > 0
                     && observations.hasIssues() == !modern,
                 "actual reader records distinct legacy Unicode and modern inert-metadata profiles without admitting unsupported interpretation");
    }
    {
        DRW_TextCodec codec; codec.setVersion(DRW::AC1015, true);
        codec.setCodePage("ANSI_1252", true); codec.setDxfTextEncoding(DRW::DxfTextEncoding::LegacyLibreCadUtf8);
        (void)codec.toUtf8("\xC3\xA9");
        t.expect(codec.dxfSourceProfile("\xC3\xA9") == Profile::RecoveredLegacyUtf8, "explicit recovery has its own effective profile");
        codec.setDxfTextEncoding(DRW::DxfTextEncoding::Declared); codec.setCodePage("UTF16", true);
        (void)codec.toUtf8("AB");
        t.expect(codec.dxfSourceProfile("AB") == Profile::LegacyUtf16, "TU-like ASCII bytes are not decoder-independent ASCII DXF");
        codec.setCodePage("UTF8", true); (void)codec.toUtf8("\xC3\xA9");
        t.expect(codec.dxfSourceProfile("\xC3\xA9") == Profile::NonModernUtf8, "legacy UTF8 pass-through is not a modern source profile");
        DRW_DxfTextReadObservations value;
        value.sourceProfileCalls[static_cast<std::size_t>(Profile::Iso8859_4)] = (std::numeric_limits<std::uint64_t>::max)();
        DRW_TextDecodeObservation one; one.sourceProfile = Profile::Iso8859_4;
        dxfReader::appendTextReadObservation(value, one, 1, 0, false);
        t.expect(value.counterSaturated && value.profileCount(Profile::Iso8859_4) == (std::numeric_limits<std::uint64_t>::max)()
                     && value.sourceProfileMask == DRW::dxfTextSourceProfileMask(Profile::Iso8859_4),
                 "profile counters saturate without rollover and keep their observed identity bit");
        DRW_DxfTextReadObservations invalid; one.sourceProfile = static_cast<Profile>(255);
        dxfReader::appendTextReadObservation(invalid, one, 1, 0, false);
        t.expect(invalid.profileCount(Profile::NoProfile) == 1 && invalid.profileCount(static_cast<Profile>(255)) == 0
                     && DRW::dxfTextSourceProfileMask(static_cast<Profile>(255)) == 0,
                 "invalid profile enums record missing evidence without unsafe mask shifts or indexing");
    }
    std::cout << "Consumed DXF profiles: canonical handoffs=" << handoffs
              << ", undefined ISO-8859-3 routes=" << undefinedIso3Routes
              << ", undefined ISO-8859-6 routes=" << undefinedIso6Routes
              << ", undefined ISO-8859-7 routes=" << undefinedIso7Routes
              << ", undefined ISO-8859-8 routes=" << undefinedIso8Routes
              << ", undefined ISO-8859-11 routes=" << undefinedIso11Routes
              << ", strict two-pass exports=" << exports
              << "; mixed/cumulative/effective/recovery/Unicode controls, 6 evidence mutations and saturation/invalid-enum checks pass\n";
    if (t.failures == 0) std::filesystem::remove_all(directory);
    else std::cerr << "Consumed profile evidence: " << directory << '\n';
}

void testExactCodePageImport(TestContext& t) {
    using Mapping = DRW::DxfCodePagePolicy;
    using Source = dx_dxfSourceTextPolicy;
    using Status = dx_dxfSourceTextStatus;
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-exact-import-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directory);
    const auto writeBytes = [](const std::filesystem::path& path, const std::string& bytes) {
        std::ofstream file(path, std::ios::binary); file.write(bytes.data(), bytes.size());
        if (!file) throw std::runtime_error("authored exact import could not be written");
    };
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), {});
    };
    const auto hasTextAndLine = [](const dx_data& data, const std::string& expected) {
        if (data.mBlock->ent.size() != 2) return false;
        const auto* text = dynamic_cast<const DRW_Text*>(data.mBlock->ent.front());
        const auto* line = dynamic_cast<const DRW_Line*>(data.mBlock->ent.back());
        return text && text->text == expected && line && line->eType == DRW::LINE
            && line->basePoint.x == 1 && line->basePoint.y == 2 && line->basePoint.z == 3
            && line->secPoint.x == 4 && line->secPoint.y == 5 && line->secPoint.z == 6;
    };
    const std::string expected = "L\xC4\x84Z";
    std::size_t handoffs = 0, publications = 0, refusals = 0;
    for (const char* page : {"ISO8859-4", "ISO-8859-4"})
        for (bool modern : {false,true}) for (bool binary : {false,true}) {
        const auto input = directory / ("source-" + std::to_string(handoffs) + ".dxf");
        writeBytes(input, makeTextObservationDrawing(page, modern, false, binary,
                                                    modern ? expected : "L\xA1Z"));
        dx_data data; dx_iface adapter;
        t.expect(adapter.fileImport(input.string(), &data, false, Mapping::ExactNamed)
                     && hasTextAndLine(data, expected)
                     && data.dxfReadOutcome.requestedCodePagePolicy == Mapping::ExactNamed
                     && data.dxfReadOutcome.observations.codePagePolicy == Mapping::ExactNamed
                     && !data.dxfReadOutcome.observations.hasIssues()
                     && (data.dxfReadOutcome.observations.exactNamedDecodeCalls > 0) == !modern
                     && data.headerC.dxfCodePageDeclaration() == page,
                 "explicit adapter input policy reaches typed ASCII/binary legacy/modern text and owned outcomes");
        const auto retained = data.dxfReadOutcome;
        t.expect(dx_iface::admitDxfSourceText(data).status == (modern ? Status::Admitted : Status::UnsupportedProfile),
                 "exact mapping does not itself admit a new high-byte conversion profile; modern metadata stays inert");
        const auto output = directory / ("first-" + std::to_string(handoffs) + ".dxf");
        const auto target = modern ? DRW::AC1018 : DRW::AC1021;
        if (!modern) {
            for (bool sentinel : {false,true}) {
                if (sentinel) writeBytes(output, "preserved-destination");
                t.expect(!adapter.fileExport(output.string(), target, binary, &data, false, false,
                                             Source::RequireValidSource, DRW::DxfTextWritePolicy::RequireLossless)
                             && adapter.sourceTextAdmission().status == Status::UnsupportedProfile
                             && (sentinel ? readBytes(output) == "preserved-destination" : !std::filesystem::exists(output))
                             && sameTextObservations(retained.observations, data.dxfReadOutcome.observations),
                         "unqualified exact high-byte source refuses before destination creation/replacement or evidence mutation");
                ++refusals;
            }
        }
        // Explicit Compatible source admission is a caller choice, not producer
        // qualification. Target transport still checks every required scalar.
        t.expect(adapter.fileExport(output.string(), target, binary, &data, false, false,
                                   modern ? Source::RequireValidSource : Source::Compatible,
                                   DRW::DxfTextWritePolicy::RequireLossless),
                 "explicit compatible import export retains exact scalars under separate lossless target policy");
        dx_data first; dx_iface next;
        t.expect(next.fileImport(output.string(), &first, false) && hasTextAndLine(first, expected)
                     && first.dxfReadOutcome.requestedCodePagePolicy == Mapping::Compatible
                     && first.dxfReadOutcome.observations.codePagePolicy == Mapping::Compatible,
                 "first actual output reimports under unchanged default input mapping");
        const auto secondOutput = directory / ("second-" + std::to_string(handoffs) + ".dxf");
        t.expect(next.fileExport(secondOutput.string(), target, binary, &first, false, false,
                                Source::RequireValidSource, DRW::DxfTextWritePolicy::RequireLossless),
                 "normalized actual output composes with existing source and target admission");
        dx_data second;
        t.expect(next.fileImport(secondOutput.string(), &second, false) && hasTextAndLine(second, expected)
                     && data.dxfReadOutcome.requestedCodePagePolicy == Mapping::ExactNamed
                     && sameTextObservations(retained.observations, data.dxfReadOutcome.observations),
                 "two exports and third read preserve semantic text/LINE and the original owned evidence");
        publications += 2;
        ++handoffs;
    }
    const auto good = directory / "retry.dxf";
    writeBytes(good, makeTextObservationDrawing("ISO8859-4", false, false, false, "L\xA1Z"));
    dx_data reused; dx_iface adapter;
    t.expect(adapter.fileImport(good.string(), &reused, false, Mapping::ExactNamed), "reuse starts with exact input");
    const auto saved = reused.dxfReadOutcome;
    auto invalid = makeTextObservationDrawing("ISO8859-4", false, false, false, "L\xA1Z");
    const auto handleAt = invalid.find("\nB\n");
    t.expect(handleAt != std::string::npos, "authored late failure has its distinct LINE handle");
    if (handleAt != std::string::npos) invalid.replace(handleAt + 1, 1, "INVALID_HANDLE");
    const auto invalidPath = directory / "late-invalid.dxf"; writeBytes(invalidPath, invalid);
    t.expect(!adapter.fileImport(invalidPath.string(), &reused, false, Mapping::ExactNamed)
                 && reused.dxfReadOutcome.readReturned && !reused.dxfReadOutcome.operationSucceeded
                 && reused.dxfReadOutcome.requestedCodePagePolicy == Mapping::ExactNamed
                 && reused.dxfReadOutcome.observations.codePagePolicy == Mapping::ExactNamed
                 && reused.dxfReadOutcome.observations.exactNamedDecodeCalls > 0
                 && dx_iface::admitDxfSourceText(reused).status == Status::ImportNotSuccessful,
             "late returned failure retains applied exact prefix without authorizing conversion");
    t.expect(!adapter.fileImport((directory / "missing.dxf").string(), &reused, false, Mapping::ExactNamed)
                 && reused.dxfReadOutcome.readReturned && reused.dxfReadOutcome.error == DRW::BAD_OPEN
                 && reused.dxfReadOutcome.requestedCodePagePolicy == Mapping::ExactNamed
                 && reused.dxfReadOutcome.observations.codePagePolicy == Mapping::ExactNamed
                 && reused.dxfReadOutcome.observations.semanticDecodeCalls == 0,
             "early returned failure owns requested/applied policy without stale events");
    t.expect(adapter.fileImport(good.string(), &reused, false)
                 && reused.dxfReadOutcome.requestedCodePagePolicy == Mapping::Compatible
                 && reused.dxfReadOutcome.observations.codePagePolicy == Mapping::Compatible
                 && reused.dxfReadOutcome.observations.hasIssues() && !saved.observations.hasIssues(),
             "defaulted next import resets policies and observations without changing the copied exact outcome");
    t.expect(!adapter.fileImport((directory / "invalid.ext").string(), &reused, false, Mapping::ExactNamed)
                 && !reused.dxfReadOutcome.attempted
                 && reused.dxfReadOutcome.requestedCodePagePolicy == Mapping::Compatible,
             "non-DXF attempt resets the DXF-specific request rather than fabricating an applied policy");
    for (bool asciiOnly : {false,true}) {
        const auto path = directory / (asciiOnly ? "ascii-independent.dxf" : "unavailable.dxf");
        writeBytes(path, makeTextObservationDrawing("EUC-JP", false, false, false,
                                                   asciiOnly ? "L\\U+0104Z" : "L\xA1Z"));
        dx_data data;
        t.expect(adapter.fileImport(path.string(), &data, false, Mapping::ExactNamed)
                     && dx_iface::admitDxfSourceText(data).status == (asciiOnly ? Status::Admitted : Status::ObservedIssues)
                     && data.dxfReadOutcome.observations.profileCount(DRW::DxfTextSourceProfile::UnavailableNamed) == (asciiOnly ? 0u : 1u)
                     && data.dxfReadOutcome.observations.unavailableNamedDecodeCalls == (asciiOnly ? 0u : 1u),
                 "unknown-family ASCII escapes remain independent while unavailable high bytes are observed/refused");
    }
    {
        auto bytes = makeTextObservationDrawing("ISO8859-4", false, false, false, "L\xA1Z");
        bytes.resize(bytes.rfind("0\nEOF\n"));
        bytes += "0\nSECTION\n2\nHEADER\n9\n$DWGCODEPAGE\n3\nANSI_1252\n0\nENDSEC\n0\nEOF\n";
        const auto path = directory / "later-canonical.dxf"; writeBytes(path, bytes);
        dx_data data;
        t.expect(adapter.fileImport(path.string(), &data, false, Mapping::ExactNamed)
                     && data.headerC.dxfCodePageDeclaration() == "ANSI_1252"
                     && !data.dxfReadOutcome.observations.hasIssues()
                     && dx_iface::admitDxfSourceText(data).status == Status::UnsupportedProfile,
                 "later canonical metadata cannot qualify earlier exact high-byte consumption");
        data.dxfReadOutcome.requestedCodePagePolicy = Mapping::Compatible;
        t.expect(dx_iface::admitDxfSourceText(data).status == Status::EvidenceUnavailable,
                 "request/applied policy disagreement is unavailable evidence, not a clean source");
        data.dxfReadOutcome.requestedCodePagePolicy = data.dxfReadOutcome.observations.codePagePolicy = static_cast<Mapping>(255);
        t.expect(dx_iface::admitDxfSourceText(data).status == Status::EvidenceUnavailable,
                 "unknown input-policy enum values cannot authorize complete conversion");
    }
    class ChangingImport final : public dx_iface {
    public:
        explicit ChangingImport(Mapping& request) : request(request) {}
        void addText(const DRW_Text& value) override {
            request = Mapping::Compatible;
            if (throwNow) { failImportObservationAllocations = failCopy; throw 79; }
            dx_iface::addText(value);
        }
        Mapping& request;
        bool throwNow{false}, failCopy{false};
    };
    for (int mode = 0; mode < 3; ++mode) {
        Mapping request = Mapping::ExactNamed; ChangingImport changing(request);
        changing.throwNow = mode != 0; changing.failCopy = mode == 2;
        dx_data data; bool returned = false, caught = false;
        try { returned = changing.fileImport(good.string(), &data, false, request); }
        catch (int sentinel) { failImportObservationAllocations = false; caught = sentinel == 79; }
        catch (...) { failImportObservationAllocations = false; }
        failImportObservationAllocations = false;
        const auto& outcome = data.dxfReadOutcome;
        t.expect((mode == 0 ? returned && !caught : !returned && caught)
                     && request == Mapping::Compatible && outcome.readThrew == (mode != 0)
                     && outcome.requestedCodePagePolicy == Mapping::ExactNamed
                     && outcome.observations.codePagePolicy == Mapping::ExactNamed
                     && outcome.observations.exactNamedDecodeCalls > 0 && !outcome.observations.hasIssues()
                     && outcome.diagnosticAvailable == (mode != 2)
                     && outcome.diagnosticCaptureFailed == (mode == 2),
                 "copied requested policy and applied observations survive callback mutation/throw/diagnostic-copy failure");
        changing.throwNow = changing.failCopy = false;
        dx_data retry;
        t.expect(changing.fileImport(good.string(), &retry, false)
                     && retry.dxfReadOutcome.requestedCodePagePolicy == Mapping::Compatible
                     && retry.dxfReadOutcome.observations.codePagePolicy == Mapping::Compatible,
                 "same adapter corrected retry uses the default rather than a stale explicit policy");
    }
    std::cout << "Exact adapter input: handoffs=" << handoffs << ", two-pass exports=" << publications
              << ", atomic strict-source refusals=" << refusals
              << "; reuse/unavailable/ASCII/cumulative/profile-evidence and 3 callback/retry controls pass\n";
    if (t.failures == 0) std::filesystem::remove_all(directory);
    else std::cerr << "Exact import evidence: " << directory << '\n';
}

void testDxfSourceTextAdmission(TestContext& t) {
    using Status = dx_dxfSourceTextStatus;
    using Policy = dx_dxfSourceTextPolicy;
    using Issue = DRW_DxfTextIssue;
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-source-text-admission-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directory);
    const auto writeBytes = [](const std::filesystem::path& path, const std::string& bytes) {
        std::ofstream file(path, std::ios::binary);
        file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!file) throw std::runtime_error("source-admission scratch write failed");
    };
    struct Row { const char* page; bool modern; std::string bytes; bool admitted; };
    const Row rows[] = {
        {"ANSI_1252", false, "L\xE9R", true},
        {"CP1252", false, "L\xE9R", true},
        {"ISO8859-8", false, "L\xE0R", false},
        {"ISO8859-9", false, "L\xD0R", false},
        {"ISO8859-10", false, "L\xA1R", false},
        {"ISO8859-7", false, "L\xA1R", false},
        {"ISO8859-6", false, "L\xACR", false},
        {"ISO8859-6", false, "L\xA1R", false},
        {"ISO8859-4", false, "L\xA1R", false},
        {"ISO8859-4", false, "plain", true},
        {"local-unknown", false, "\\U+0410", true},
        {"local-unknown", false, "plain", true},
        {"local-unknown", false, "\xE9", false},
        {"CP866", false, "\x80", false},
        {"ANSI_1252", false, "\x81", false},
        {"ANSI_932", false, "\x82", false},
        {"ANSI_1252", false, "\\M+48861", false},
        {"ANSI_1252", false, "\\M+193FA", true},
        {"UTF8", false, "plain", false},
        {"UTF16", false, "AB", false},
        {nullptr, false, "\xE9", false},
        {nullptr, false, "plain", true},
        {"local-unknown", true, "\xC3\xA9", true},
        {"UTF16", true, "\xC3\xA9", true},
        {"ANSI_1252", true, "\x80", false},
        {"ANSI_1252", true, "\\U+D800", false}
    };
    std::size_t cases = 0;
    dx_iface exporter;
    for (const auto& row : rows) for (bool binary : {false, true}) {
        const auto path = directory / (std::to_string(cases) + ".dxf");
        const auto output = directory / ("output-" + std::to_string(cases) + ".dxf");
        writeBytes(path, makeTextObservationDrawing(row.page, row.modern, false, binary, row.bytes));
        dx_data data;
        dx_iface importer;
        t.expect(importer.fileImport(path.string(), &data, false),
                 "source admission does not change tolerant import success");
        const auto result = dx_iface::admitDxfSourceText(data);
        t.expect(result.admitted() == row.admitted,
                 "explicit source policy separates corruption/ambiguous decoding from inert metadata and valid transports");
        const auto observations = data.dxfReadOutcome.observations;
        const auto legacyError = data.dxfReadOutcome.error;
        const std::string sentinel = "source-admission destination sentinel\n";
        if (!row.admitted) writeBytes(output, sentinel);
        const bool written = exporter.fileExport(output.string(), DRW::AC1021, binary,
            &data, false, true, Policy::RequireValidSource);
        t.expect(written == row.admitted
                     && exporter.sourceTextAdmission().status == result.status
                     && sameTextObservations(observations, data.dxfReadOutcome.observations)
                     && data.dxfReadOutcome.error == legacyError,
                 "source gate runs independently of owners and cannot mutate the import evidence");
        if (!row.admitted) {
            std::ifstream existing(output, std::ios::binary);
            const std::string actual((std::istreambuf_iterator<char>(existing)), {});
            t.expect(actual == sentinel, "source refusal leaves an existing destination unchanged");
            const auto absent = directory / ("absent-" + std::to_string(cases) + ".dxf");
            t.expect(!exporter.fileExport(absent.string(), DRW::AC1021, binary,
                         &data, false, false, Policy::RequireValidSource)
                         && !std::filesystem::exists(absent),
                     "source refusal precedes any output creation even with tolerant owner policy");
            t.expect(exporter.fileExport(output.string(), DRW::AC1021, binary, &data, false)
                         && exporter.sourceTextAdmission().status == Status::NotChecked,
                     "ordinary adapter export remains compatible and does not silently opt into source refusal");
        }
        ++cases;
    }
    // The source-profile observation is reader-only; DWG's valid TU codec is
    // not reclassified. This even-length ASCII pair decodes to a valid scalar
    // under UTF16, so malformed-byte checks alone cannot close the profile gate.
    std::istringstream input("1\nAB\n");
    dxfReaderAscii profile(&input);
    profile.setVersion("AC1015", true);
    profile.setCodePage("UTF16");
    int code = 0;
    t.expect(profile.readRec(&code) && profile.getUtf8String() == "\xE4\x89\x81"
                 && profile.textReadObservations().issueMask == DRW::dxfTextIssueMask(Issue::UnsupportedEncodingProfile),
             "valid-scalar UTF16 interpretation still records its unsupported DXF source profile");
    dx_data synthetic;
    synthetic.sourceFormat = dx_source_format::DXF;
    auto& outcome = synthetic.dxfReadOutcome;
    outcome.attempted = outcome.readReturned = outcome.operationSucceeded = true;
    outcome.diagnosticAvailable = true;
    outcome.diagnostic.operation = DRW::OperationKind::Read;
    const auto cleanOutcome = outcome;
    t.expect(dx_iface::admitDxfSourceText(synthetic).admitted(),
             "unknown revision with decoder-independent text does not invent a required charset");
    outcome.diagnosticCaptureFailed = true;
    t.expect(dx_iface::admitDxfSourceText(synthetic).status == Status::EvidenceUnavailable,
             "failed diagnostic capture cannot count as clean evidence");
    outcome.diagnosticCaptureFailed = false;
    outcome.readThrew = true;
    t.expect(dx_iface::admitDxfSourceText(synthetic).status == Status::ImportNotSuccessful,
             "a throwing read is not admitted even if a caller leaves success set");
    outcome.readThrew = false;
    outcome.observations.counterSaturated = true;
    t.expect(dx_iface::admitDxfSourceText(synthetic).status == Status::EvidenceUnavailable,
             "saturated evidence does not masquerade as an empty clean mask");
    outcome.observations.counterSaturated = false;
    outcome.observations.nonAsciiDecodeCalls = 1;
    t.expect(dx_iface::admitDxfSourceText(synthetic).status == Status::UnknownRevision,
             "raw nonASCII requires an accepted revision even without an observed decoder error");
    synthetic.sourceFormat = dx_source_format::DWG;
    t.expect(dx_iface::admitDxfSourceText(synthetic).status == Status::NotApplicable,
             "the DXF source gate does not invent DWG text qualification");
    synthetic.sourceFormat = dx_source_format::Unknown;
    t.expect(dx_iface::admitDxfSourceText(synthetic).status == Status::EvidenceUnavailable,
             "an explicitly strict source export requires an actual import route");
    synthetic.sourceFormat = dx_source_format::DXF;
    for (int fault = 0; fault < 10; ++fault) {
        outcome = cleanOutcome;
        Status expected = Status::ImportNotSuccessful;
        switch (fault) {
        case 0: outcome.attempted = false; break;
        case 1: outcome.readReturned = false; break;
        case 2: outcome.operationSucceeded = false; break;
        case 3: outcome.error = DRW::BAD_READ_ENTITIES; break;
        case 4: outcome.diagnosticAvailable = false; expected = Status::EvidenceUnavailable; break;
        case 5: outcome.diagnostic.operation = DRW::OperationKind::Write; expected = Status::EvidenceUnavailable; break;
        case 6: outcome.diagnostic.cause = DRW::OperationCause::ReadFailure; break;
        case 7:
            outcome.headerDelivered = outcome.hasCodePageDeclaration = true;
            expected = Status::EvidenceUnavailable;
            break;
        case 8:
            outcome.diagnostic.secondary.resize(DRW_OperationDiagnostic::MaxSecondaryEntries + 1);
            expected = Status::EvidenceUnavailable;
            break;
        case 9: outcome.observations.issueMask = 0x80000000u; expected = Status::ObservedIssues; break;
        }
        t.expect(dx_iface::admitDxfSourceText(synthetic).status == expected,
                 "contradictory, unavailable or future unknown evidence cannot be silently admitted");
    }
    std::cout << "DXF source admission: handoffs=" << cases << ", profile controls=1, envelope controls=17\n";
    if (t.failures == 0) std::filesystem::remove_all(directory);
    else std::cerr << "Source admission evidence: " << directory << '\n';
}

void testDxfAsciiCaretEscapes(TestContext& t) {
    struct Row { std::string semantic; std::string wire; };
    const Row rows[] = {
        {std::string(1, '\x07'), "^G"},
        {std::string(1, '\x1B'), "^["},
        {std::string(1, '\x09'), "^I"},
        {std::string(1, '\x1F'), "^_"},
        {std::string(1, '\x7F'), "^?"},
        {"^", "^ "},
        {"^^G", "^ ^ G"}
    };
    std::size_t cases = 0;
    for (const auto& row : rows) {
        for (const auto version : {DRW::AC1018, DRW::AC1021}) {
            for (const int code : {1, 1000}) {
                for (bool strict : {false, true}) {
                    std::ostringstream output;
                    dxfWriterAscii writer(&output);
                    writer.setVersion(version == DRW::AC1021 ? "AC1021" : "AC1018", true);
                    writer.setCodePage("ANSI_1252");
                    if (strict)
                        writer.setTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
                    const bool exported = writer.writeUtf8String(code, row.semantic)
                        && writer.writeString(0, "LINE")
                        && writer.writeUtf8String(1, "following")
                        && writer.writeString(0, "EOF");
                    t.expect(exported && !writer.hasWriteError(),
                             "ASCII caret/control text exports with strict and compatible policies");

                    std::istringstream input(output.str());
                    dxfReaderAscii reader(&input);
                    reader.setVersion(version == DRW::AC1021 ? "AC1021" : "AC1018", true);
                    reader.setCodePage("ANSI_1252");
                    int readCode = 0;
                    t.expect(reader.readRec(&readCode) && readCode == code
                                 && reader.getRawValue() == row.wire
                                 && reader.getUtf8String() == row.semantic,
                             "ASCII caret spelling decodes once while physical spelling remains available");
                    t.expect(reader.readRec(&readCode) && readCode == 0
                                 && reader.getRawValue() == "LINE"
                                 && reader.readRec(&readCode) && readCode == 1
                                 && reader.getUtf8String() == "following"
                                 && reader.readRec(&readCode) && readCode == 0
                                 && reader.getRawValue() == "EOF"
                                 && !reader.readRec(&readCode),
                             "caret expansion preserves following-record framing and EOF");
                    ++cases;
                }
            }
        }
    }

    {
        std::ostringstream output;
        dxfWriterAscii writer(&output);
        writer.setVersion("AC1021", true);
        writer.setCodePage("ANSI_1252");
        t.expect(writer.writeRawString(1, "^G") && output.str().find("\n^G\n") != std::string::npos,
                 "opaque raw-string output preserves its exact caret spelling");
        std::istringstream input(output.str());
        dxfReaderAscii reader(&input);
        reader.setVersion("AC1021", true);
        reader.setCodePage("ANSI_1252");
        int code = 0;
        t.expect(reader.readRec(&code) && code == 1
                     && reader.getString() == "^G"
                     && reader.getRawValue() == "^G",
                 "raw value access remains byte-preserving beside the semantic caret getter");
    }
    {
        std::ostringstream output;
        dxfWriterAscii writer(&output);
        writer.setVersion("AC1021", true);
        const std::string symbol = std::string("sym^") + '\x07';
        t.expect(writer.writeUtf8Caps(2, symbol)
                     && output.str().find("SYM^ ^G") != std::string::npos,
                 "uppercase symbol fast path still caret-encodes semantic controls");
    }
    {
        std::ostringstream output;
        dxfWriterAscii writer(&output);
        writer.setVersion("AC1021", true);
        writer.setCodePage("ANSI_1252");
        t.expect(!writer.writeUtf8String(1, std::string("before\0after", 12u))
                     && output.str().empty(),
                 "NUL remains refused before ASCII group bytes are published");
    }
    {
        std::ostringstream output;
        dxfWriterAscii writer(&output);
        writer.setVersion("AC1018", true);
        writer.setCodePage("ANSI_932");
        const std::string source{"\x81^G", 3u};
        const std::string expected = [&]() {
            DRW_TextCodec codec;
            codec.setVersion("AC1018", true);
            codec.setCodePage("ANSI_932", true);
            return codec.toUtf8(source);
        }();
        t.expect(writer.writeRawString(1, source),
                 "generated DBCS trail-byte caret control is admitted as raw input");
        std::istringstream input(output.str());
        dxfReaderAscii reader(&input);
        reader.setVersion("AC1018", true);
        reader.setCodePage("ANSI_932");
        int code = 0;
        t.expect(reader.readRec(&code) && code == 1
                     && reader.getUtf8String() == expected,
                 "DBCS trail byte equal to caret is not decoded as an ASCII caret escape");
    }
    {
        std::ostringstream output(std::ios::binary);
        dxfWriterBinary writer(&output);
        writer.setVersion("AC1021", true);
        writer.setCodePage("ANSI_1252");
        const std::string semantic = std::string("^") + '\x07' + '\x1B';
        t.expect(writer.writeUtf8String(1, semantic),
                 "Binary-DXF control text writes without ASCII caret transformation");
        std::istringstream input(output.str(), std::ios::binary);
        dxfReaderBinary reader(&input);
        reader.setVersion("AC1021", true);
        reader.setCodePage("ANSI_1252");
        int code = 0;
        t.expect(reader.readRec(&code) && code == 1
                     && reader.getRawValue() == semantic
                     && reader.getUtf8String() == semantic,
                 "Binary-DXF caret and control bytes remain unchanged on readback");
    }
    {
        const std::string semantic = std::string(249u, 'A') + '\x07' + "tail";
        for (bool binary : {false, true}) {
            std::ostringstream output(std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion("AC1021", true);
            writer->setCodePage("ANSI_1252");
            t.expect(writer->writeUtf8MTextChunks(semantic, 3, 1, 250u, 250u),
                     "caret pair participates atomically in the existing MTEXT chunker");
            std::istringstream input(output.str(), std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion("AC1021", true);
            reader->setCodePage("ANSI_1252");
            std::vector<std::pair<int, std::string>> chunks;
            std::string decoded;
            int code = 0;
            while (reader->readRec(&code)) {
                chunks.emplace_back(code, reader->getRawValue());
                decoded += reader->getUtf8String();
            }
            const bool asciiChunks = !binary && chunks.size() == 2u
                && chunks[0].first == 3 && chunks[0].second == std::string(249u, 'A')
                && chunks[1].first == 1 && chunks[1].second == "^Gtail";
            const bool binaryChunks = binary && chunks.size() == 2u
                && chunks[0].first == 3
                && chunks[0].second == std::string(249u, 'A') + '\x07'
                && chunks[1].first == 1 && chunks[1].second == "tail";
            t.expect((asciiChunks || binaryChunks) && decoded == semantic,
                     "MTEXT group-3 boundary never splits ASCII caret syntax and Binary-DXF stays unchanged");
        }
    }
    {
        std::istringstream input("1\n^z^@\n");
        dxfReaderAscii reader(&input);
        reader.setVersion("AC1021", true);
        reader.setCodePage("ANSI_1252");
        int code = 0;
        t.expect(reader.readRec(&code) && code == 1
                     && reader.getUtf8String() == "^z^@"
                     && (reader.textReadObservations().issueMask
                         & DRW::dxfTextIssueMask(DRW::DxfTextIssue::UnrepresentedEscape)) != 0u,
                 "unknown caret text remains literal and the refused NUL escape is observed");
    }
    std::cout << "ASCII DXF caret/control transport cases: " << cases << '\n';
}

template <typename WireRow, std::size_t N>
std::size_t verifyTargetTextWireRows(TestContext& t, const WireRow (&rows)[N]) {
    using Policy = DRW::DxfTextWritePolicy;
    std::size_t wireCases = 0;
    for (const auto& row : rows) for (bool modern : {false, true}) for (bool binary : {false, true}) {
        std::ostringstream output(std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        writer->setVersion(modern ? "AC1021" : "AC1018", true);
        writer->setCodePage(row.page);
        writer->setTextWritePolicy(Policy::RequireLossless);
        const auto original = row.semantic;
        const auto encoded = writer->fromUtf8String(row.semantic);
        t.expect(encoded == (modern ? row.modern : row.legacy)
                     && writer->writeUtf8String(1, row.semantic) && !writer->hasWriteError()
                     && row.semantic == original,
                 "literal scalar/wire anchors constrain strict transport without changing caller text");
        std::istringstream input(output.str(), std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion(modern ? "AC1021" : "AC1018", true);
        reader->setCodePage(row.page);
        int code = 0;
        t.expect(reader->readRec(&code) && code == 1 && reader->getRawValue() == encoded
                     && reader->getUtf8String() == row.semantic,
                 "strict semantic quoting is one-pass callback-idempotent in both framings");
        ++wireCases;
    }
    return wireCases;
}

void testTargetTextTransport(TestContext& t) {
    using Policy = DRW::DxfTextWritePolicy;
    using Failure = dxfWriter::TextFailure;
    struct WireRow { const char* page; std::string semantic, legacy, modern; };
    const WireRow rows[] = {
        {"ANSI_1252", "plain?", "plain?", "plain?"},
        {"ANSI_1252", "\xC3\xA9", "\xE9", "\xC3\xA9"},
        {"ANSI_1252", "\xD0\x90", "\\U+0410", "\xD0\x90"},
        {"ANSI_932", "\xE6\x97\xA5", "\x93\xFA", "\xE6\x97\xA5"},
        {"ANSI_950", "\xE4\xB8\xAD", "\xA4\xA4", "\xE4\xB8\xAD"},
        {"ANSI_1252", "\xEF\xBF\xBD", "\\U+FFFD", "\xEF\xBF\xBD"},
        {"ANSI_1252", "prefix\\U+0041suffix", "prefix\\U+005CU+0041suffix", "prefix\\U+005CU+0041suffix"},
        {"ANSI_1252", "\\M+193FA", "\\U+005CM+193FA", "\\U+005CM+193FA"},
        {"ANSI_1252", "\\U+\\M+", "\\U+005CU+\\U+005CM+", "\\U+005CU+\\U+005CM+"},
        {"ANSI_1252", "C:\\ordinary\\path\\P{\\fArial;A}\\S1/2;", "C:\\ordinary\\path\\P{\\fArial;A}\\S1/2;", "C:\\ordinary\\path\\P{\\fArial;A}\\S1/2;"}
    };
    const std::size_t wireCases = verifyTargetTextWireRows(t, rows);

    // LibreDWG #1412 describes an unterminated C helper after quoting C0 and
    // MIF text. Exercise the analogous transformations with length-bearing
    // C++ strings, then require the following record to remain independently
    // readable with no bytes absorbed into the first value.
    const std::string transformedControl = std::string("prefix") + '\x07'
        + "\\M+193FA" + '\x01' + "suffix";
    for (const char* version : {"AC1018", "AC1032"}) {
        for (const bool binary : {false, true}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion(version, true);
            writer->setCodePage("ANSI_1252");
            writer->setTextWritePolicy(Policy::RequireLossless);
            std::string expectedWire = "prefix";
            if (binary)
                expectedWire.push_back('\x07');
            else
                expectedWire += "^G";
            expectedWire += "\\U+005CM+193FA";
            if (binary)
                expectedWire.push_back('\x01');
            else
                expectedWire += "^A";
            expectedWire += "suffix";

            const std::string encoded = writer->fromUtf8String(
                transformedControl);
            const bool wrote = writer->writeUtf8String(
                    1, transformedControl)
                && writer->writeUtf8String(2, "FOLLOWING_SENTINEL")
                && !writer->hasWriteError();
            std::istringstream input(output.str(), std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion(version, true);
            reader->setCodePage("ANSI_1252");
            int code = 0;
            const bool firstRead = reader->readRec(&code) && code == 1;
            const std::string firstRaw = firstRead ? reader->getRawValue()
                                                   : std::string{};
            const std::string firstText = firstRead ? reader->getUtf8String()
                                                    : std::string{};
            const bool secondRead = reader->readRec(&code) && code == 2
                && reader->getRawValue() == "FOLLOWING_SENTINEL";
            t.expect(encoded == expectedWire && wrote && firstRead
                         && firstRaw == expectedWire
                         && firstText == transformedControl && secondRead
                         && !reader->readRec(&code),
                     "C0/MIF-transformed text has exact length and preserves the following DXF record");
        }
    }
    std::size_t rejectionCases = 0;
    for (const std::string bad : {"\x80", "\xC0\xAF", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xE2\x82"})
        for (bool modern : {false, true}) {
        std::ostringstream output;
        dxfWriterAscii writer(&output);
        writer.setVersion(modern ? "AC1021" : "AC1018", true);
        writer.setTextWritePolicy(Policy::RequireLossless);
        {
            DxfWriterRecordScope scope(writer);
            t.expect(!writer.writeUtf8String(1, bad), "invalid UTF8 fails before any semantic field bytes");
        }
        t.expect(output.str().empty() && writer.hasWriteError()
                     && writer.textFailure() == Failure::InvalidUtf8
                     && !writer.writeUtf8String(1, "later valid"),
                 "record rollback cannot clear an admitted operation's sticky text failure");
        ++rejectionCases;
    }
    for (bool binary : {false, true}) {
        for (bool modern : {false, true}) {
            std::ostringstream output(std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion(modern ? "AC1021" : "AC1018", true);
            writer->setTextWritePolicy(Policy::RequireLossless);
            const bool written = writer->writeUtf8String(1, "\xF0\x9F\x98\x80");
            t.expect(written == modern && (modern || (output.str().empty() && writer->textFailure() == Failure::TargetLoss)),
                     "supplementary scalars remain UTF8 in modern targets and cannot become a legacy question mark");
            ++rejectionCases;
        }
    }
    std::size_t chunkCases = 0;
    for (const auto& row : rows) for (bool modern : {false, true}) for (bool binary : {false, true}) {
        const auto source = std::string(248, 'A') + row.semantic + "\\Ptail";
        std::ostringstream output(std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        writer->setVersion(modern ? "AC1021" : "AC1018", true);
        writer->setCodePage(row.page);
        writer->setTextWritePolicy(Policy::RequireLossless);
        t.expect(writer->writeUtf8Chunks(source, 3, 1, 250), "whole semantic chunk preflight succeeds");
        std::istringstream input(output.str(), std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion(modern ? "AC1021" : "AC1018", true);
        reader->setCodePage(row.page);
        std::string decoded;
        int code = 0, last = 0;
        while (reader->readRec(&code)) {
            t.expect((code == 3 || code == 1) && last != 1 && reader->getRawValue().size() <= 250,
                     "encoded chunks preserve field order and byte ceiling");
            decoded += reader->getUtf8String();
            last = code;
        }
        t.expect(last == 1 && decoded == source,
                 "CIF/MIF quotes and UTF8/DBCS scalar atoms are never split across physical chunks");
        ++chunkCases;
    }
    std::size_t preflightFailureCases = 0;
    for (bool binary : {false, true}) {
        const std::string semantic = std::string("A") + "\xE6\x97\xA5";
        std::ostringstream strictOutput(std::ios::binary);
        std::unique_ptr<dxfWriter> strictWriter = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&strictOutput))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&strictOutput));
        strictWriter->setVersion("AC1018", true);
        strictWriter->setCodePage("ANSI_932");
        strictWriter->setTextWritePolicy(Policy::RequireLossless);
        t.expect(!strictWriter->writeUtf8Chunks(semantic, 3, 1, 1)
                     && strictOutput.str().empty()
                     && strictWriter->textFailure() == Failure::TargetLoss,
                 "strict chunk range preflight emits no earlier fields on a later oversized scalar");

        std::ostringstream compatibleOutput(std::ios::binary);
        std::unique_ptr<dxfWriter> compatibleWriter = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&compatibleOutput))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&compatibleOutput));
        compatibleWriter->setVersion("AC1018", true);
        compatibleWriter->setCodePage("ANSI_932");
        t.expect(!compatibleWriter->writeUtf8MTextChunks(semantic, 3, 1, 1, 10)
                     && compatibleOutput.str().empty()
                     && compatibleWriter->hasWriteError(),
                 "compatible MTEXT range preflight emits no earlier fields on an oversized scalar");
        preflightFailureCases += 2u;
    }
    std::size_t emptyChunkCases = 0;
    std::size_t shortFinalChunkCases = 0;
    for (bool binary : {false, true}) {
        std::ostringstream emptyChunkOutput(std::ios::binary);
        std::unique_ptr<dxfWriter> emptyChunkWriter = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&emptyChunkOutput))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&emptyChunkOutput));
        emptyChunkWriter->setVersion("AC1021", true);
        emptyChunkWriter->setTextWritePolicy(Policy::RequireLossless);
        t.expect(emptyChunkWriter->writeUtf8Chunks("", 3, 1, 250),
                 "strict empty chunk emits its explicit final field");
        {
            std::istringstream input(emptyChunkOutput.str(), std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            int code = 0;
            t.expect(reader->readRec(&code) && code == 1
                         && reader->getRawValue().empty()
                         && !reader->readRec(&code),
                     "strict empty chunk remains one empty group-1 value");
        }
        ++emptyChunkCases;

        for (bool strict : {false, true}) {
            std::ostringstream output(std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion("AC1021", true);
            if (strict) writer->setTextWritePolicy(Policy::RequireLossless);
            t.expect(writer->writeUtf8MTextChunks("", 3, 1, 250, 250),
                     "empty strict/compatible MTEXT emits its explicit final field");
            std::istringstream input(output.str(), std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            int code = 0;
            t.expect(reader->readRec(&code) && code == 1
                         && reader->getRawValue().empty()
                         && !reader->readRec(&code),
                     "empty strict/compatible MTEXT remains one empty group-1 value");
            ++emptyChunkCases;
        }

        const std::string fullContinuation(500, 'A');
        for (bool strict : {false, true}) {
            std::ostringstream output(std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion("AC1021", true);
            if (strict) writer->setTextWritePolicy(Policy::RequireLossless);
            t.expect(writer->writeUtf8MTextChunks(fullContinuation, 3, 1,
                                                  1000, 250),
                     "strict/compatible MTEXT accepts exact full continuation boundary");
            std::istringstream input(output.str(), std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            std::vector<std::pair<int, std::string>> chunks;
            std::string decoded;
            int code = 0;
            while (reader->readRec(&code)) {
                chunks.emplace_back(code, reader->getRawValue());
                decoded += reader->getUtf8String();
            }
            t.expect(chunks.size() == 3
                         && chunks[0].first == 3 && chunks[0].second.size() == 250
                         && chunks[1].first == 3 && chunks[1].second.size() == 249
                         && chunks[2].first == 1 && chunks[2].second == "A"
                         && decoded == fullContinuation,
                     "strict/compatible MTEXT keeps short final scalar and group order");
            ++shortFinalChunkCases;
        }
    }
    std::size_t framingCases = 0;
    for (bool binary : {false, true}) {
        for (const std::string& text : {std::string("A\0B", 3), std::string("A\nB")}) {
            std::ostringstream output(std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion("AC1021", true); writer->setTextWritePolicy(Policy::RequireLossless);
            const bool eligible = binary && text.find('\0') == std::string::npos;
            t.expect(writer->writeUtf8String(1, text) == eligible
                         && (eligible || (output.str().empty() && writer->textFailure() == Failure::UnsafeRecordText)),
                     "semantic framing preserves binary newline but never publishes NUL/ASCII pair injection");
            ++framingCases;
        }
    }
    for (const char* page : {"UTF8", "UTF16"}) {
        std::ostringstream output;
        dxfWriterAscii writer(&output);
        writer.setVersion("AC1018", true); writer.setCodePage(page);
        writer.setTextWritePolicy(Policy::RequireLossless);
        t.expect(!writer.writeUtf8String(1, "plain") && output.str().empty()
                     && writer.textFailure() == Failure::UnsupportedProfile,
                 "a canonical/exact Unicode name cannot admit an unsupported legacy target profile");
    }
    std::size_t compatibleMTextCases = 0;
    for (bool binary : {false, true}) {
        for (bool modern : {false, true}) {
            const std::string semantic =
                std::string(249, 'A') + "\xE6\x97\xA5" + "Z\\Ptail";
            std::ostringstream output(std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion(modern ? "AC1021" : "AC1018", true);
            writer->setCodePage("ANSI_932");
            t.expect(writer->writeUtf8MTextChunks(semantic, 3, 1, 250, 250)
                         && !writer->hasWriteError(),
                     "compatible MTEXT chunking preserves DBCS/UTF8 boundaries and ASCII controls");
            std::istringstream input(output.str(), std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion(modern ? "AC1021" : "AC1018", true);
            reader->setCodePage("ANSI_932");
            int code = 0;
            std::vector<std::pair<int, std::string>> chunks;
            std::string decoded;
            while (reader->readRec(&code)) {
                chunks.emplace_back(code, reader->getRawValue());
                decoded += reader->getUtf8String();
            }
            const std::string expectedEncodedTail = modern
                ? "\xE6\x97\xA5Z\\Ptail" : "\x93\xFAZ\\Ptail";
            t.expect(chunks.size() == 2 && chunks[0].first == 3
                         && chunks[0].second == std::string(249, 'A')
                         && chunks[1].first == 1
                         && chunks[1].second == expectedEncodedTail
                         && decoded == semantic,
                     "compatible ASCII/Binary MTEXT preserves target bytes, chunk order and semantic text");
            ++compatibleMTextCases;
        }
    }
    std::size_t borrowedViewCases = 0;
    for (bool binary : {false, true}) {
        std::string source = "prefixcapturedsuffix";
        const std::string_view borrowed(source.data() + 6, 8);
        std::ostringstream output(std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        const bool written = writer->writeString(1, borrowed);
        source.assign(source.size(), 'x');
        const std::string bytes = output.str();
        const bool emittedBorrowedValue = binary
            ? bytes.find(std::string("captured\0", 9)) != std::string::npos
            : bytes.find("captured\n") != std::string::npos;
        t.expect(written && emittedBorrowedValue
                     && bytes.find("xxxxxxxx") == std::string::npos,
                 "ASCII/Binary raw sinks consume borrowed string views synchronously");
        ++borrowedViewCases;
    }
    std::size_t uppercaseCapsFastPathCases = 0;
    for (bool binary : {false, true}) {
        for (bool modern : {false, true}) {
            const std::string source = "ALREADY_UPPER_09_.Z";
            std::ostringstream fastOutput(std::ios::binary), rawOutput(std::ios::binary);
            std::unique_ptr<dxfWriter> fastWriter = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&fastOutput))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&fastOutput));
            std::unique_ptr<dxfWriter> rawWriter = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&rawOutput))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&rawOutput));
            fastWriter->setVersion(modern ? "AC1021" : "AC1018", true);
            rawWriter->setVersion(modern ? "AC1021" : "AC1018", true);
            fastWriter->setCodePage("ANSI_932");
            rawWriter->setCodePage("ANSI_932");
            t.expect(fastWriter->writeUtf8Caps(2, source)
                         && rawWriter->writeString(2, source)
                         && fastOutput.str() == rawOutput.str()
                         && source == "ALREADY_UPPER_09_.Z",
                     "already-uppercase ASCII symbols use the raw sink without changing bytes or caller text");
            ++uppercaseCapsFastPathCases;
        }
    }
    {
        // Preserve the old conversion path for a configured UTF-16 codec even
        // when the symbol itself happens to be plain uppercase ASCII.
        const std::string source = "ALREADY_UPPER";
        std::ostringstream capsOutput, utf16Output;
        dxfWriterAscii capsWriter(&capsOutput), utf16Writer(&utf16Output);
        capsWriter.setVersion("AC1018", true);
        utf16Writer.setVersion("AC1018", true);
        capsWriter.setCodePage("UTF-16");
        utf16Writer.setCodePage("UTF-16");
        t.expect(capsWriter.writeUtf8Caps(2, source)
                     && utf16Writer.writeUtf8String(2, source)
                     && capsOutput.str() == utf16Output.str(),
                 "UTF-16 output retains the established codec conversion path");
        ++uppercaseCapsFastPathCases;
    }
    {
        std::ostringstream output;
        dxfWriterAscii writer(&output);
        writer.setVersion("AC1009", true); writer.setTextWritePolicy(Policy::RequireLossless);
        const std::string sourceName = "name\\u+0041";
        t.expect(writer.writeUtf8Caps(2, sourceName)
                     && output.str().find("NAME\\U+005CU+0041") != std::string::npos,
                 "R12 ASCII-capitalized symbols quote escape-looking slashes after case policy");
        t.expect(sourceName == "name\\u+0041",
                 "ASCII symbol capitalization does not mutate caller-owned source text");
        std::ostringstream raw;
        dxfWriterAscii carrier(&raw);
        carrier.setVersion("AC1021", true); carrier.setTextWritePolicy(Policy::RequireLossless);
        t.expect(carrier.writeString(1, "\\U+0041") && raw.str().find("\\U+0041") != std::string::npos
                     && raw.str().find("\\U+005C") == std::string::npos,
                 "explicit raw carrier emission never quotes semantic-looking source bytes");
    }
    std::cout << "Target text units: wire=" << wireCases << ", rejection/modern controls=" << rejectionCases
              << ", chunks=" << chunkCases << ", framing=" << framingCases
              << ", chunk-preflight-failures=" << preflightFailureCases
              << ", empty-chunks=" << emptyChunkCases
              << ", short-final=" << shortFinalChunkCases
              << ", compatible-MTEXT=" << compatibleMTextCases
              << ", borrowed-view=" << borrowedViewCases
              << ", uppercase-caps-fast-path=" << uppercaseCapsFastPathCases
              << ", profile/caps/raw=4\n";
}

std::size_t testTargetTextSourceBoundCifHandoffs(
        TestContext& t, const std::filesystem::path& directory) {
    using Policy = DRW::DxfTextWritePolicy;
    struct CifHandoffRow {
        const char* rawSource;
        const char* semantic;
        const char* legacyOutput;
        const char* modernOutput;
    };
    const CifHandoffRow cifRows[] = {
        {"prefix\\U+005CU+0041suffix", "prefix\\U+0041suffix",
         "prefix\\U+005CU+0041suffix", "prefix\\U+005CU+0041suffix"},
        {"prefix\\U+0041suffix", "prefixAsuffix", "prefixAsuffix", "prefixAsuffix"},
        {"x\\U+005CU+0041\\U+4E2DZ", "x\\U+0041\xE4\xB8\xADZ",
         "x\\U+005CU+0041\\U+4E2DZ", "x\\U+005CU+0041\xE4\xB8\xADZ"},
        {"C:\\ordinary\\path\\P{\\fArial;A}\\S1/2;",
         "C:\\ordinary\\path\\P{\\fArial;A}\\S1/2;",
         "C:\\ordinary\\path\\P{\\fArial;A}\\S1/2;",
         "C:\\ordinary\\path\\P{\\fArial;A}\\S1/2;"}
    };
    struct PhysicalTextObservation {
        bool found{false};
        std::string raw;
        std::string semantic;
    };
    const auto observeText = [](const std::filesystem::path& path, bool modern,
                                bool binary) {
        PhysicalTextObservation result;
        std::ifstream input(path, std::ios::binary);
        if (!input) return result;
        if (binary) {
            static constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
            std::string actual(sizeof(signature) - 1, '\0');
            input.read(actual.data(), static_cast<std::streamsize>(actual.size()));
            if (!input || actual != std::string(signature, sizeof(signature) - 1))
                return result;
        }
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion(modern ? "AC1021" : "AC1018", true);
        reader->setCodePage("ANSI_1252");
        bool inText = false;
        int code = 0;
        while (reader->readRec(&code)) {
            // For ordinary string groups, getString() returns the physical
            // carrier value without semantic CIF decoding. getRawValue() is
            // reserved for the opaque/raw-tag companion path.
            const std::string value = reader->getString();
            if (code == 0) {
                if (value == "TEXT" || value == "MTEXT") {
                    inText = true;
                    continue;
                }
                if (inText) break;
            }
            if (inText && code == 1) {
                result.found = true;
                result.raw = value;
                result.semantic = reader->getUtf8String();
                break;
            }
        }
        return result;
    };
    std::size_t sourceBoundHandoffs = 0;
    for (const auto& row : cifRows) for (bool mtext : {false, true})
        for (bool modern : {false, true}) for (bool binary : {false, true}) {
        const auto stem = "cif-source-" + std::to_string(sourceBoundHandoffs);
        const auto sourcePath = directory / (stem + "-input.dxf");
        {
            std::ofstream bytes(sourcePath, std::ios::binary);
            if (!bytes) {
                t.expect(false, "could not create source-authored CIF handoff control");
                continue;
            }
            if (binary) {
                static constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
                bytes.write(signature, sizeof(signature) - 1);
            }
            std::unique_ptr<dxfWriter> sourceWriter = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
            sourceWriter->setVersion(modern ? "AC1021" : "AC1018", true);
            sourceWriter->setCodePage("ANSI_1252");
            const char* version = modern ? "AC1021" : "AC1018";
            const char* entity = mtext ? "MTEXT" : "TEXT";
            const bool sourceWritten =
                sourceWriter->writeString(0, "SECTION")
                && sourceWriter->writeString(2, "HEADER")
                && sourceWriter->writeString(9, "$ACADVER")
                && sourceWriter->writeString(1, version)
                && sourceWriter->writeString(9, "$DWGCODEPAGE")
                && sourceWriter->writeString(3, "ANSI_1252")
                && sourceWriter->writeString(0, "ENDSEC")
                && sourceWriter->writeString(0, "SECTION")
                && sourceWriter->writeString(2, "ENTITIES")
                && sourceWriter->writeString(0, entity)
                // A is reserved by the writer's fixed output graph; use a
                // source handle that can be preserved by both TEXT and MTEXT.
                && sourceWriter->writeString(5, "A0")
                && sourceWriter->writeString(100, "AcDbEntity")
                && sourceWriter->writeString(8, "0")
                && sourceWriter->writeString(100, mtext ? "AcDbMText" : "AcDbText")
                && sourceWriter->writeDouble(10, 1)
                && sourceWriter->writeDouble(20, 2)
                && sourceWriter->writeDouble(30, 0)
                && sourceWriter->writeDouble(40, 1)
                && sourceWriter->writeString(1, row.rawSource)
                && sourceWriter->writeString(0, "LINE")
                && sourceWriter->writeString(5, "B")
                && sourceWriter->writeString(8, "0")
                && sourceWriter->writeDouble(10, 34)
                && sourceWriter->writeDouble(20, 35)
                && sourceWriter->writeDouble(30, 36)
                && sourceWriter->writeDouble(11, 37)
                && sourceWriter->writeDouble(21, 38)
                && sourceWriter->writeDouble(31, 39)
                && sourceWriter->writeString(0, "ENDSEC")
                && sourceWriter->writeString(0, "EOF");
            t.expect(sourceWritten, "source raw carrier is authored without semantic CIF escaping");
        }
        auto current = std::make_unique<dx_data>();
        dx_iface sourceImporter;
        const bool sourceRead = sourceImporter.fileImport(sourcePath.string(), current.get(), false);
        const DRW_Text* sourceText = nullptr;
        bool sourceLine = false;
        if (current->mBlock != nullptr) for (const auto* candidate : current->mBlock->ent) {
            if (const auto* text = dynamic_cast<const DRW_Text*>(candidate)) sourceText = text;
            if (candidate != nullptr && candidate->eType == DRW::LINE) sourceLine = true;
        }
        const auto sourceObservation = observeText(sourcePath, modern, binary);
        const bool sourceMatches = sourceRead && sourceText != nullptr
            && sourceText->text == row.semantic && sourceLine
            && sourceObservation.found && sourceObservation.raw == row.rawSource
            && sourceObservation.semantic == row.semantic;
        if (!sourceMatches)
            std::cerr << "CIF source mismatch: case=" << sourceBoundHandoffs
                      << " type=" << (mtext ? "MTEXT" : "TEXT")
                      << " modern=" << modern << " binary=" << binary
                      << " raw=" << sourceObservation.raw
                      << " semantic=" << sourceObservation.semantic << '\n';
        t.expect(sourceMatches,
                 "physical CIF carrier and public TEXT/MTEXT callback are distinct, expected layers");
        if (!sourceRead || sourceText == nullptr || sourceText->text != row.semantic) {
            ++sourceBoundHandoffs;
            continue;
        }
        for (int pass = 0; pass < 2; ++pass) {
            const auto outputPath = directory / (stem + "-pass-" + std::to_string(pass) + ".dxf");
            PreparedDxInterface adapter; adapter.attach(current.get());
            dxfRW output(outputPath.string().c_str()); adapter.attachWriter(&output);
            output.setDxfTextWritePolicy(Policy::RequireLossless);
            const auto version = modern ? DRW::AC1021 : DRW::AC1018;
            const bool written = output.write(&adapter, version, binary);
            const auto expectedRaw = modern ? row.modernOutput : row.legacyOutput;
            const auto observation = written ? observeText(outputPath, modern, binary)
                                             : PhysicalTextObservation{};
            auto next = std::make_unique<dx_data>();
            dx_iface readback;
            const bool imported = written && readback.fileImport(outputPath.string(), next.get(), false);
            const DRW_Text* readbackText = nullptr;
            bool readbackLine = false;
            if (next->mBlock != nullptr) for (const auto* candidate : next->mBlock->ent) {
                if (const auto* text = dynamic_cast<const DRW_Text*>(candidate)) readbackText = text;
                if (candidate != nullptr && candidate->eType == DRW::LINE) readbackLine = true;
            }
            const bool handoffMatches = written && observation.found
                && observation.raw == expectedRaw && observation.semantic == row.semantic
                && imported && readbackText != nullptr
                && readbackText->text == row.semantic && readbackLine;
            if (!handoffMatches)
                std::cerr << "CIF handoff mismatch: case=" << sourceBoundHandoffs
                          << " pass=" << pass << " type=" << (mtext ? "MTEXT" : "TEXT")
                          << " modern=" << modern << " binary=" << binary
                          << " written=" << written << " imported=" << imported
                          << " raw=" << observation.raw
                          << " expected-raw=" << expectedRaw
                          << " semantic=" << observation.semantic
                          << " callback=" << (readbackText != nullptr ? readbackText->text : "<missing>")
                          << '\n';
            t.expect(handoffMatches,
                     "successive adapter handoff preserves raw/semantic CIF layers and following LINE");
            if (!written || !imported || readbackText == nullptr) break;
            current = std::move(next);
        }
        ++sourceBoundHandoffs;
    }
    return sourceBoundHandoffs;
}

void testTargetTextFacade(TestContext& t) {
    using Policy = DRW::DxfTextWritePolicy;
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-target-text-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(directory);
    const auto bytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const std::string sentinel = "target transport destination sentinel\n";
    const auto makeData = [](int field, const std::string& payload) {
        auto data = std::make_unique<dx_data>();
        data->headerC.addStr("$DWGCODEPAGE", "ANSI_1252", 3);
        auto* line = new DRW_Line();
        line->basePoint = {34, 35, 36}; line->secPoint = {37, 38, 39};
        data->mBlock->ent.push_back(line);
        if (field == 0 || field == 1) {
            DRW_Text* text = field == 0 ? new DRW_Text() : new DRW_MText();
            text->height = 1; text->text = payload;
            data->mBlock->ent.push_front(text);
        } else if (field == 2) {
            DRW_Layer layer; layer.name = payload; data->layers.push_back(layer);
        } else if (field == 3) {
            data->headerC.addStr("$DIMPOST", payload, 1);
        } else if (field == 4 || field == 5) {
            auto* block = new dx_ifaceBlock(); block->name = field == 4 ? payload : "TARGET";
            data->blocks.push_back(block);
            auto* insert = new DRW_Insert(); insert->name = block->name;
            if (field == 5) {
                auto attribute = std::make_shared<DRW_Attrib>();
                attribute->tag = "TAG"; attribute->height = 1; attribute->text = payload;
                insert->attlist.push_back(attribute);
            }
            data->mBlock->ent.push_front(insert);
        } else if (field == 6) {
            line->extData.push_back(std::make_shared<DRW_Variant>(1001, std::string("ACAD")));
            line->extData.push_back(std::make_shared<DRW_Variant>(1000, payload));
        } else {
            std::list<DRW_Variant> group;
            group.emplace_back(102, std::string("AUTHORED_APP"));
            group.emplace_back(1, payload); group.emplace_back(102, std::string("}"));
            line->appData.push_back(std::move(group));
        }
        return data;
    };
    std::size_t cases = 0;
    for (int field = 0; field < 8; ++field) for (bool modern : {false, true}) for (bool binary : {false, true}) {
        const auto path = directory / (std::to_string(cases) + ".dxf");
        auto data = makeData(field, field == 7 ? "\xC3\xA9" : "\x80");
        PreparedDxInterface adapter; adapter.attach(data.get());
        dxfRW codec(path.string().c_str()); adapter.attachWriter(&codec);
        t.expect(codec.dxfTextWritePolicy() == Policy::Compatible,
                 "ordinary facade writer default remains compatible");
        codec.setDxfTextWritePolicy(Policy::RequireLossless);
        { std::ofstream output(path, std::ios::binary); output << sentinel; }
        const auto version = modern ? DRW::AC1021 : DRW::AC1018;
        const auto firstHandle = data->mBlock->ent.front()->handle;
        const auto lastHandle = data->mBlock->ent.back()->handle;
        t.expect(!codec.write(&adapter, version, binary) && bytes(path) == sentinel
                     && codec.getError() != DRW::BAD_NONE && codec.getLastDiagnostic().failed()
                     && data->mBlock->ent.front()->handle == firstHandle
                     && data->mBlock->ent.back()->handle == lastHandle,
                 "target refusal preserves destination and publishes a primary failure for every required owner");
        if (field == 0 || field == 1) static_cast<DRW_Text*>(data->mBlock->ent.front())->text = "corrected";
        else if (field == 2) data->layers.front().name = "corrected";
        else if (field == 3) data->headerC.addStr("$DIMPOST", "corrected", 1);
        else if (field == 4) {
            data->blocks.front()->name = "corrected";
            static_cast<DRW_Insert*>(data->mBlock->ent.front())->name = "corrected";
        } else if (field == 5) static_cast<DRW_Insert*>(data->mBlock->ent.front())->attlist.front()->text = "corrected";
        else if (field == 6) data->mBlock->ent.back()->extData.back()->addString(1000, "corrected");
        else {
            auto value = data->mBlock->ent.back()->appData.front().begin();
            (++value)->addString(1, "corrected");
        }
        t.expect(codec.write(&adapter, version, binary) && bytes(path) != sentinel,
                 "same facade and corrected same model clear target failure and publish the retry");
        ++cases;
    }
    std::size_t idempotence = 0;
    for (int field : {0, 1}) for (bool modern : {false, true}) for (bool binary : {false, true}) {
        const auto path = directory / ("semantic-" + std::to_string(idempotence) + ".dxf");
        const auto source = std::string(248, 'A') + "\\U+0041\\M+193FA\\P{\\fArial;" + "\xE4\xB8\xAD" + "}\\S1/2;";
        auto data = makeData(field, source);
        PreparedDxInterface adapter; adapter.attach(data.get());
        dxfRW codec(path.string().c_str()); adapter.attachWriter(&codec);
        codec.setDxfTextWritePolicy(Policy::RequireLossless);
        const auto version = modern ? DRW::AC1021 : DRW::AC1018;
        for (int pass = 0; pass < 2; ++pass) {
            t.expect(codec.write(&adapter, version, binary), "strict valid literal text exports");
            dx_data read; dx_iface importer;
            const bool imported = importer.fileImport(path.string(), &read, false);
            const auto* text = read.mBlock->ent.empty() ? nullptr : dynamic_cast<const DRW_Text*>(read.mBlock->ent.front());
            t.expect(imported && text != nullptr && text->text == source,
                     "valid literal backslashes and MTEXT formatting survive repeated callback export/read");
        }
        ++idempotence;
    }
    {
        const auto path = directory / "ascii-caret-public-text.dxf";
        const std::string semantic = std::string("caret ^ and BEL ") + '\x07' + " end";
        auto data = makeData(0, semantic);
        PreparedDxInterface adapter;
        adapter.attach(data.get());
        dxfRW codec(path.string().c_str());
        adapter.attachWriter(&codec);
        t.expect(codec.write(&adapter, DRW::AC1021, false),
                 "public ASCII DXF export routes semantic TEXT through caret encoding");
        const std::string wire = bytes(path);
        t.expect(wire.find("caret ^  and BEL ^G end") != std::string::npos
                     && wire.find(std::string(1, '\x07')) == std::string::npos,
                 "public ASCII output contains printable caret wire bytes, not the control scalar");
        dx_data imported;
        dx_iface importer;
        const bool read = importer.fileImport(path.string(), &imported, false);
        const auto* text = imported.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Text*>(imported.mBlock->ent.front());
        t.expect(read && text != nullptr && text->text == semantic,
                 "public ASCII TEXT import restores the exact semantic control/caret string");
    }
    {
        const auto path = directory / "ascii-caret-public-xdata.dxf";
        const std::string semantic = std::string("XDATA ") + '\x1B' + " ^ tail";
        auto data = makeData(6, semantic);
        PreparedDxInterface adapter;
        adapter.attach(data.get());
        dxfRW codec(path.string().c_str());
        adapter.attachWriter(&codec);
        const bool exported = codec.write(&adapter, DRW::AC1018, false);
        t.expect(exported,
                 "public legacy ASCII DXF export routes typed XDATA text through caret encoding");
        const std::string wire = bytes(path);
        dx_data imported;
        dx_iface importer;
        const bool read = importer.fileImport(path.string(), &imported, false);
        const auto* line = imported.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Line*>(imported.mBlock->ent.back());
        const bool hasXdata = line != nullptr
            && line->extData.size() >= 2u
            && line->extData.back()->code() == 1000
            && line->extData.back()->type() == DRW_Variant::STRING
            && std::string(line->extData.back()->c_str()) == semantic;
        t.expect(read && wire.find("XDATA ^[ ^  tail") != std::string::npos
                     && wire.find(std::string(1, '\x1B')) == std::string::npos
                     && hasXdata,
                 "public ASCII XDATA control escape restores semantic bytes without disturbing the owner");
    }
    {
        const auto path = directory / "ascii-caret-xdata-expanded-limit.dxf";
        const std::string sentinel = "caret-expanded-length sentinel\n";
        { std::ofstream existing(path, std::ios::binary); existing << sentinel; }
        auto data = makeData(6, std::string(254u, 'X') + '^');
        PreparedDxInterface adapter;
        adapter.attach(data.get());
        dxfRW codec(path.string().c_str());
        adapter.attachWriter(&codec);
        const bool exported = codec.write(&adapter, DRW::AC1021, false);
        t.expect(!exported && bytes(path) == sentinel
                     && codec.getLastDiagnostic().code == "xdata-text-length",
                 "caret expansion is included in the XDATA group-byte preflight before publication");
    }
    {
        const auto path = directory / "ascii-caret-public-attrib.dxf";
        const std::string semantic = std::string("ATTRIB ^ ") + '\x1B' + " tail";
        auto data = makeData(5, semantic);
        PreparedDxInterface adapter;
        adapter.attach(data.get());
        dxfRW codec(path.string().c_str());
        adapter.attachWriter(&codec);
        const bool exported = codec.write(&adapter, DRW::AC1021, false);
        dx_data imported;
        dx_iface importer;
        const bool read = exported
            && importer.fileImport(path.string(), &imported, false);
        const auto* insert = imported.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Insert*>(imported.mBlock->ent.front());
        const bool hasAttribute = insert != nullptr && !insert->attlist.empty()
            && insert->attlist.front()->text == semantic;
        t.expect(exported && read && hasAttribute,
                 "public nested ATTRIB caret/control text survives ASCII export and import");
    }
    {
        const auto path = directory / "ascii-caret-public-attdef.dxf";
        const std::string semantic = std::string("ATTDEF ^ ") + '\x07' + " tail";
        auto data = std::make_unique<dx_data>();
        auto* attdef = new DRW_Attdef();
        attdef->height = 1.0;
        attdef->tag = "TAG";
        attdef->prompt = "Prompt";
        attdef->style = "Standard";
        attdef->text = semantic;
        data->mBlock->ent.push_back(attdef);
        PreparedDxInterface adapter;
        adapter.attach(data.get());
        dxfRW codec(path.string().c_str());
        adapter.attachWriter(&codec);
        const bool exported = codec.write(&adapter, DRW::AC1021, false);
        dx_data imported;
        dx_iface importer;
        const bool read = exported
            && importer.fileImport(path.string(), &imported, false);
        const auto* importedAttdef = imported.mBlock->ent.empty() ? nullptr
            : dynamic_cast<const DRW_Attdef*>(imported.mBlock->ent.front());
        t.expect(exported && read && importedAttdef != nullptr
                     && importedAttdef->text == semantic,
                 "public ATTDEF caret/control text survives ASCII export and import");
    }
    const std::size_t sourceBoundHandoffs =
        testTargetTextSourceBoundCifHandoffs(t, directory);
    for (bool binary : {false, true}) {
        dx_data data;
        const auto path = directory / (binary ? "geo-binary.dxf" : "geo-ascii.dxf");
        dxfRW codec(path.string().c_str());
        class GeoSink final : public dx_iface {
        public:
            GeoSink(dx_data& data, dxfRW& codec) : codec(codec) {
                cData = &data; currentBlock = data.mBlock; dxfW = &codec;
                geo.m_version = 2;
            }
            void writeObjects() override { wrote = codec.writeGeoData(&geo); }
            void addGeoData(const DRW_GeoData& value) override { observed = value.m_coordinateSystemDefinition; }
            dxfRW& codec; DRW_GeoData geo; bool wrote{false}; std::string observed;
        } sink(data, codec);
        const auto definition = std::string(254, 'A') + "\xE4\xB8\xAD" + "\\U+0041";
        sink.geo.m_coordinateSystemDefinition = definition;
        codec.setDxfTextWritePolicy(Policy::RequireLossless);
        t.expect(codec.write(&sink, DRW::AC1024, binary) && sink.wrote
                     && codec.read(&sink, false) && sink.observed == definition,
                 "GEODATA strict255-byte chunks preserve a boundary Unicode scalar and literal escape");
    }
    {
        auto data = makeData(0, "\x80");
        const auto path = directory / "callback-policy.dxf";
        dxfRW codec(path.string().c_str());
        class PolicySink final : public dx_iface {
        public:
            PolicySink(dx_data& data, dxfRW& codec) : codec(codec) { cData = &data; currentBlock = data.mBlock; dxfW = &codec; }
            void writeEntities() override {
                codec.setDxfTextWritePolicy(Policy::Compatible);
                dx_iface::writeEntities();
            }
            dxfRW& codec;
        } sink(*data, codec);
        codec.setDxfTextWritePolicy(Policy::RequireLossless);
        t.expect(!codec.write(&sink, DRW::AC1021, false)
                     && codec.getLastDiagnostic().code == "dxf-text-invalid-utf8"
                     && codec.dxfTextWritePolicy() == Policy::Compatible
                     && codec.write(&sink, DRW::AC1021, false),
                 "callback policy changes affect the next operation, never the admitted strict writer");
    }
    for (bool modern : {false, true}) for (bool binary : {false, true}) {
        auto data = makeData(7, "ascii raw control");
        auto& group = data->mBlock->ent.back()->appData.front();
        auto close = std::prev(group.end());
        group.emplace(close, 1000, std::string("\xD0\x90"));
        group.emplace(close, 310, std::string("C6D096"));
        group.emplace(close, 320, std::string("ABCDEF"));
        const auto path = directory / (std::string("mixed-roles-") + (modern ? "modern" : "legacy") + (binary ? "binary" : "ascii") + ".dxf");
        PreparedDxInterface sink; sink.attach(data.get());
        dxfRW codec(path.string().c_str()); sink.attachWriter(&codec);
        codec.setDxfTextWritePolicy(Policy::RequireLossless);
        const bool written = codec.write(&sink, modern ? DRW::AC1021 : DRW::AC1018, binary);
        dx_data read; dx_iface importer;
        const bool imported = written && importer.fileImport(path.string(), &read, false);
        bool scalar = false, handle = false, chunk = false;
        if (imported && !read.mBlock->ent.empty()) for (const auto& values : read.mBlock->ent.back()->appData)
            for (const auto& value : values) {
                if (value.type() != DRW_Variant::STRING) continue;
                const auto text = std::string(value.c_str());
                if (value.code() == 1000) scalar = text == "\xD0\x90";
                if (value.code() == 320) handle = text == "ABCDEF";
                if (value.code() == 310) chunk = text == "C6D096";
            }
        t.expect(imported && scalar && handle && chunk,
                 "1000-in102 is encoded once while opaque ASCII, binary hex and arbitrary handles retain their roles");
    }
    std::cout << "Target text facade: owner refusals/same-model retries=" << cases
              << ", repeated literal routes=" << idempotence << ", source-bound CIF handoffs=" << sourceBoundHandoffs
              << ", GEODATA controls=2, snapshot control=1, mixed-role controls=4\n";
    if (t.failures == 0) std::filesystem::remove_all(directory);
    else std::cerr << "Target transport evidence: " << directory << '\n';
}

void writeTargetDwgControl(TestContext& t, const std::filesystem::path& path) {
    // Optional locally authored whole-DWG witness, not an external/native oracle.
    dwgRW writer(path.string().c_str());
    class Source final : public dx_iface {
    public:
        explicit Source(dwgRW& writer) : writer(writer) {
            cData = &data; currentBlock = data.mBlock;
            text.height = 1; text.basePoint = {1, 2, 3};
            text.text = "DWG \xF0\x9F\x98\x80 literal\\U+0041";
            line.basePoint = {34, 35, 36}; line.secPoint = {37, 38, 39};
        }
        void writeHeader(DRW_Header& header) override { header.addStr("$DWGCODEPAGE", "ANSI_1252", 3); }
        void writeEntities() override { wrote = writer.writeText(&text) && writer.writeLine(&line); }
        void writeBlocks() override {} void writeBlockRecords() override {}
        void writeLTypes() override {} void writeLayers() override {} void writeTextstyles() override {}
        void writeVports() override {} void writeDimstyles() override {} void writeAppId() override {} void writeObjects() override {}
        void writeViews() override {} void writeUCSs() override {}
        dx_data data; dwgRW& writer; DRW_Text text; DRW_Line line; bool wrote{false};
    } source(writer);
    t.expect(writer.write(&source, DRW::AC1027, true) && source.wrote,
             "authored DWG source writes required TEXT/LINE without a skip");
    dx_data data; dx_iface reader;
    const bool read = reader.fileImport(path.string(), &data, false);
    bool matched = false;
    for (const auto* entity : data.mBlock->ent) {
        const auto* text = dynamic_cast<const DRW_Text*>(entity);
        if (text != nullptr && text->text == source.text.text) matched = true;
    }
    t.expect(read && matched && data.mBlock->ent.size() == 2,
             "authored whole-DWG witness reaches target admission with the intended semantic text");
    std::cout << "Authored target DWG witness: " << (t.failures == 0 ? "PASS" : "FAIL") << '\n';
}
}
