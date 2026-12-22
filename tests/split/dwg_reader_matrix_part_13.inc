#line 24387 "tests/dwg_reader_matrix_tests.cpp"
namespace {
void testHeaderCurrentReferences(TestContext& t) {
    testHeaderSourceCurrentReferenceFailures(t);
    testHeaderCurrentReferencesForVersion<dwgWriter15>(t, "AC1015");
    testHeaderCurrentReferencesForVersion<dwgWriter18>(t, "AC1018");
    testHeaderCurrentReferencesForVersion<dwgWriter21>(t, "AC1021");
    testHeaderCurrentReferencesForVersion<dwgWriter24>(t, "AC1024");
    testHeaderCurrentReferencesForVersion<dwgWriter27>(t, "AC1027");
    testHeaderCurrentReferencesForVersion<dwgWriter32>(t, "AC1032");

    // Every failure must precede any HEADER mutation; repairing the caller's
    // value must make the same writer succeed and reseal its CRC.
    for (int failure = 0; failure != 25; ++failure) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        if (failure == 0) header.addStr("$CLAYER", "missing", 8);
        if (failure == 1) header.addStr("$CLAYER", "wrong-kind", 8);
        if (failure == 2) header.addInt("$CLAYER", 0, 8);
        if (failure == 3) {
            header.addStr("$CLAYER", "0", 8);
            header.addStr("CLAYER", "0", 8);
        }
        if (failure == 4) header.addStr("$CLAYER", "0", 7);
        if (failure == 5) header.addStr("$clayer", "0", 8);
        if (failure == 6) header.addStr("$DIMTXSTY", "missing", 7);
        if (failure == 7) header.addStr("$DIMTXSTY", "0", 7);
        if (failure == 8) header.addStr("$DIMTXSTY", "STANDARD", 8);
        if (failure == 9) {
            header.addStr("$DIMTXSTY", "STANDARD", 7);
            header.addStr("DIMTXSTY", "STANDARD", 7);
        }
        if (failure == 10) header.addStr("$dimtxsty", "STANDARD", 7);
        const std::array<const char*, 4> arrowKeys{{"$DIMLDRBLK", "$DIMBLK", "$DIMBLK1", "$DIMBLK2"}};
        const std::array<const char*, 3> dimLineKeys{{"$DIMLTYPE", "$DIMLTEX1", "$DIMLTEX2"}};
        if (failure >= 11 && failure <= 14) header.addStr(arrowKeys[failure - 11], "missing-block", 1);
        const std::array<const char*, 6> ucsKeys{{"$PUCSNAME", "$PUCSORTHOREF", "$PUCSBASE", "$UCSNAME", "$UCSORTHOREF", "$UCSBASE"}};
        if (failure >= 15 && failure <= 17) header.addStr(dimLineKeys[failure - 15], "missing-type", 6);
        if (failure >= 18 && failure <= 23) header.addStr(ucsKeys[failure - 18], "missing-ucs", 2);
        if (failure == 24) header.addStr("$CMLSTYLE", "missing-mline", 2);
        dwgWriter21 writer(&stream, &header);
        const bool prepared = writer.prepareDwgClassManifest() && writer.writeFileHeaderStub()
            && writer.writeDwgHeader() && writer.writeDwgClasses();
        t.expect(prepared, "current-reference negative profile prepared");
        if (!prepared) continue;
        if (failure == 1) {
            DRW_Textstyle wrong; wrong.name = "wrong-kind";
            t.expect(writer.addTextstyle(wrong) != 0u, "wrong-kind target registered");
        }
        if (!writer.writeDwgObjects() || !writer.emitDeferredBlockControl()) {
            t.expect(false, "current-reference negative profile tables emitted");
            continue;
        }
        const auto before = writer.buffer();
        const auto seed = header.getHandSeed();
        t.expect(!writer.finalizeHeaderHandseed() && writer.buffer() == before
                     && header.getHandSeed() == seed && output.str().empty(),
                 "unresolved or ambiguous current reference refuses without mutation");
        if (failure == 3) {
            auto it = header.vars.find("CLAYER");
            if (it != header.vars.end()) { delete it->second; header.vars.erase(it); }
        }
        if (failure == 5) {
            auto it = header.vars.find("$clayer");
            if (it != header.vars.end()) { delete it->second; header.vars.erase(it); }
        }
        if (failure == 9 || failure == 10) {
            const auto key = failure == 9 ? "DIMTXSTY" : "$dimtxsty";
            auto it = header.vars.find(key);
            if (it != header.vars.end()) { delete it->second; header.vars.erase(it); }
        }
        if (failure >= 6 && failure <= 10) header.addStr("$DIMTXSTY", "STANDARD", 7);
        if (failure >= 11 && failure <= 14) header.addStr(arrowKeys[failure - 11], "", 1);
        if (failure >= 15 && failure <= 17) header.addStr(dimLineKeys[failure - 15], "BYLAYER", 6);
        if (failure >= 18 && failure <= 23) header.addStr(ucsKeys[failure - 18], "", 2);
        if (failure == 24) header.addStr("$CMLSTYLE", "", 2);
        header.addStr("$CLAYER", "0", 8);
        t.expect(writer.finalizeHeaderHandseed()
                     && readHeaderReferenceBits(writer.buffer(),
                            DwgHeaderCurrentTestAccess::offsets(writer)[0]) == 0x12u,
                 "corrected current reference retries on same writer");
    }

    for (int failure = 0; failure != 6; ++failure) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header; header.addStr("$CMLSTYLE", "GraphStyle", 2);
        dwgWriter21 writer(&stream, &header);
        bool prepared = writer.prepareDwgClassManifest() && writer.writeFileHeaderStub()
            && writer.writeDwgHeader() && writer.writeDwgClasses();
        if (failure != 0)
            prepared = prepared && writer.registerDwgNamedObjectDictionaryEntry("ACAD_MLINESTYLE", 0x7100u);
        prepared = prepared && writer.writeDwgObjects();
        if (failure != 0 && failure != 1) {
            DRW_Dictionary dictionary; dictionary.handle = 0x7100u;
            dictionary.parentHandle = failure == 4 ? 0x7102u : DRW::DwgNamedObjectsDictionaryHandle;
            dictionary.m_entries.push_back({failure == 2 ? "OtherStyle" : "GraphStyle",
                                            failure == 3 ? 0x7102u : 0x7101u});
            prepared = prepared && writer.writeDictionary(dictionary);
        }
        DRW_MLineStyle style; style.handle = 0x7101u;
        style.parentHandle = failure == 5 ? 0x7102u : 0x7100u; style.name = "GraphStyle";
        DRW_MLineElement element; element.offset = 0.5; element.color = 256;
        style.elements.push_back(element);
        prepared = prepared && writer.writeMLineStyle(style) && writer.emitDeferredBlockControl();
        t.expect(prepared, "invalid current multiline style graph prepared");
        if (!prepared) continue;
        const auto before = writer.buffer();
        t.expect(!writer.finalizeHeaderHandseed() && writer.buffer() == before && output.str().empty(),
                 "invalid current multiline style graph refuses before mutation");
        header.addStr("$CMLSTYLE", "", 2);
        t.expect(writer.finalizeHeaderHandseed(),
                 "clearing invalid current multiline style allows same-writer retry");
    }

    for (const auto* key : {"$DIMLTYPE", "$DIMLTEX1", "$DIMLTEX2"}) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        header.addStr(key, "BYLAYER", 6);
        dwgWriter18 writer(&stream, &header);
        const bool prepared = writer.prepareDwgClassManifest() && writer.writeFileHeaderStub()
            && writer.writeDwgHeader() && writer.writeDwgClasses()
            && writer.writeDwgObjects() && writer.emitDeferredBlockControl();
        t.expect(prepared, "pre-R2007 dimension linetype version control prepared");
        if (!prepared) continue;
        const auto before = writer.buffer();
        t.expect(!writer.finalizeHeaderHandseed() && writer.buffer() == before,
                 "pre-R2007 nonempty dimension linetype refuses without mutation");
        header.addStr(key, "", 6);
        t.expect(writer.finalizeHeaderHandseed(),
                 "clearing the unsupported dimension linetype allows retry");
    }

    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-current-header-"
           + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())
           + ".dwg");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove(path, ignored); }
    } cleanup{path};
    {
        std::ofstream existing(path, std::ios::binary);
        existing << "existing output sentinel";
    }
    dwgRW writer(path.string().c_str());
    HeaderCurrentWriteAdapter adapter(writer);
    const bool refused = !writer.write(&adapter, DRW::AC1021, true);
    std::ifstream existing(path, std::ios::binary);
    const std::string retained((std::istreambuf_iterator<char>(existing)), {});
    existing.close();
    t.expect(refused && retained == "existing output sentinel",
             "missing current layer preserves an existing DWG destination");
    adapter.includeLayer = true;
    t.expect(writer.write(&adapter, DRW::AC1021, true) && adapter.wrote,
             "adding the missing layer lets the same DWG writer retry");
    std::ifstream published(path, std::ios::binary);
    const std::vector<std::uint8_t> file((std::istreambuf_iterator<char>(published)), {});
    published.close();
    HeaderPublicationSink sink;
    dwgRW reader("");
    t.expect(!file.empty() && reader.readBuffer(file.data(), file.size(), &sink, false)
                 && sink.headers == 1u && sink.lines == 1u,
             "corrected same-writer retry publishes a readable DWG");
    {
        std::ofstream existingStyle(path, std::ios::binary | std::ios::trunc);
        existingStyle << "existing output sentinel";
    }
    dwgRW dimensionWriter(path.string().c_str());
    HeaderCurrentWriteAdapter dimensionAdapter(dimensionWriter);
    dimensionAdapter.dimension = true;
    dimensionAdapter.includeLayer = true;
    const bool styleRefused = !dimensionWriter.write(&dimensionAdapter, DRW::AC1021, true);
    std::ifstream existingStyle(path, std::ios::binary);
    const std::string retainedStyle((std::istreambuf_iterator<char>(existingStyle)), {});
    existingStyle.close();
    t.expect(styleRefused && retainedStyle == "existing output sentinel",
             "missing dimension text style preserves an existing DWG destination");
    dimensionAdapter.includeStyle = true;
    t.expect(dimensionWriter.write(&dimensionAdapter, DRW::AC1021, true)
                 && dimensionAdapter.wrote,
             "adding dimension text style lets the same DWG writer retry");
    std::ifstream publishedStyle(path, std::ios::binary);
    const std::vector<std::uint8_t> styleFile((std::istreambuf_iterator<char>(publishedStyle)), {});
    publishedStyle.close();
    HeaderPublicationSink styleSink;
    dwgRW styleReader("");
    t.expect(!styleFile.empty()
                 && styleReader.readBuffer(styleFile.data(), styleFile.size(), &styleSink, false)
                 && styleSink.dimensionTextStyle == "selected-style",
             "dimension text style retry publishes the selected STYLE");
    {
        std::ofstream existingArrow(path, std::ios::binary | std::ios::trunc);
        existingArrow << "existing output sentinel";
    }
    dwgRW arrowWriter(path.string().c_str());
    HeaderCurrentWriteAdapter arrowAdapter(arrowWriter);
    arrowAdapter.arrow = true;
    arrowAdapter.includeLayer = true;
    const bool arrowRefused = !arrowWriter.write(&arrowAdapter, DRW::AC1021, true);
    std::ifstream existingArrow(path, std::ios::binary);
    const std::string retainedArrow((std::istreambuf_iterator<char>(existingArrow)), {});
    existingArrow.close();
    t.expect(arrowRefused && retainedArrow == "existing output sentinel",
             "missing dimension arrow block preserves an existing DWG destination");
    arrowAdapter.includeBlock = true;
    t.expect(arrowWriter.write(&arrowAdapter, DRW::AC1021, true) && arrowAdapter.wrote,
             "adding the dimension arrow block lets the same DWG writer retry");
    std::ifstream publishedArrow(path, std::ios::binary);
    const std::vector<std::uint8_t> arrowFile((std::istreambuf_iterator<char>(publishedArrow)), {});
    publishedArrow.close();
    HeaderPublicationSink arrowSink;
    dwgRW arrowReader("");
    t.expect(!arrowFile.empty()
                 && arrowReader.readBuffer(arrowFile.data(), arrowFile.size(), &arrowSink, false)
                 && arrowSink.dimensionArrows[1] == "selected-block",
             "dimension arrow retry publishes the selected BLOCK_RECORD");
    {
        std::ofstream existingType(path, std::ios::binary | std::ios::trunc);
        existingType << "existing output sentinel";
    }
    dwgRW typeWriter(path.string().c_str());
    HeaderCurrentWriteAdapter typeAdapter(typeWriter);
    typeAdapter.dimLine = true;
    typeAdapter.includeLayer = true;
    const bool typeRefused = !typeWriter.write(&typeAdapter, DRW::AC1021, true);
    std::ifstream existingType(path, std::ios::binary);
    const std::string retainedType((std::istreambuf_iterator<char>(existingType)), {});
    existingType.close();
    t.expect(typeRefused && retainedType == "existing output sentinel",
             "missing dimension linetype preserves an existing DWG destination");
    typeAdapter.includeType = true;
    t.expect(typeWriter.write(&typeAdapter, DRW::AC1021, true) && typeAdapter.wrote,
             "adding the dimension linetype lets the same DWG writer retry");
    std::ifstream publishedType(path, std::ios::binary);
    const std::vector<std::uint8_t> typeFile((std::istreambuf_iterator<char>(publishedType)), {});
    publishedType.close();
    HeaderPublicationSink typeSink;
    dwgRW typeReader("");
    t.expect(!typeFile.empty()
                 && typeReader.readBuffer(typeFile.data(), typeFile.size(), &typeSink, false)
                 && typeSink.dimensionLineTypes[0] == "selected-type",
             "dimension linetype retry publishes the selected LTYPE");
    {
        std::ofstream existingUcs(path, std::ios::binary | std::ios::trunc);
        existingUcs << "existing output sentinel";
    }
    dwgRW ucsWriter(path.string().c_str());
    HeaderCurrentWriteAdapter ucsAdapter(ucsWriter);
    ucsAdapter.useUcs = true;
    ucsAdapter.includeLayer = true;
    const bool ucsRefused = !ucsWriter.write(&ucsAdapter, DRW::AC1021, true);
    std::ifstream existingUcs(path, std::ios::binary);
    const std::string retainedUcs((std::istreambuf_iterator<char>(existingUcs)), {});
    existingUcs.close();
    t.expect(ucsRefused && retainedUcs == "existing output sentinel",
             "missing HEADER UCS preserves an existing DWG destination");
    ucsAdapter.includeUcs = true;
    t.expect(ucsWriter.write(&ucsAdapter, DRW::AC1021, true) && ucsAdapter.wrote,
             "adding the HEADER UCS lets the same DWG writer retry");
    std::ifstream publishedUcs(path, std::ios::binary);
    const std::vector<std::uint8_t> ucsFile((std::istreambuf_iterator<char>(publishedUcs)), {});
    publishedUcs.close();
    HeaderPublicationSink ucsSink;
    dwgRW ucsReader("");
    t.expect(!ucsFile.empty()
                 && ucsReader.readBuffer(ucsFile.data(), ucsFile.size(), &ucsSink, false)
                 && ucsSink.headerUcs[3] == "selected-ucs",
             "HEADER UCS retry publishes the selected UCS");
    {
        std::ofstream existingMLine(path, std::ios::binary | std::ios::trunc);
        existingMLine << "existing output sentinel";
    }
    dwgRW mlineWriter(path.string().c_str());
    HeaderCurrentWriteAdapter mlineAdapter(mlineWriter);
    t.expect(mlineWriter.reserveHandle(0x7201u), "reserve selected MLINESTYLE identity");
    mlineAdapter.useMLine = true;
    mlineAdapter.includeLayer = true;
    const bool mlineRefused = !mlineWriter.write(&mlineAdapter, DRW::AC1021, true);
    std::ifstream existingMLine(path, std::ios::binary);
    const std::string retainedMLine((std::istreambuf_iterator<char>(existingMLine)), {});
    existingMLine.close();
    t.expect(mlineRefused && retainedMLine == "existing output sentinel",
             "missing current MLINESTYLE preserves an existing DWG destination");
    mlineAdapter.includeMLine = true;
    t.expect(mlineWriter.write(&mlineAdapter, DRW::AC1021, true) && mlineAdapter.wrote,
             "adding the rooted MLINESTYLE lets the same DWG writer retry");
    std::ifstream publishedMLine(path, std::ios::binary);
    const std::vector<std::uint8_t> mlineFile((std::istreambuf_iterator<char>(publishedMLine)), {});
    HeaderPublicationSink mlineSink;
    dwgRW mlineReader("");
    t.expect(!mlineFile.empty()
                 && mlineReader.readBuffer(mlineFile.data(), mlineFile.size(), &mlineSink, false)
                 && mlineSink.currentMLineStyle == "selected-mline",
             "current MLINESTYLE retry publishes the selected style");
}

// Optional local physical-producer regression; the caller supplies the
// separately held mechanical_example-imperial.dwg, never a vendored fixture.
void testPhysicalMechanicalHeaderCurrentReferences(TestContext& t,
                                                    const char* path) {
    HeaderPublicationSink sink;
    dwgRW reader(path);
    const bool read = reader.read(&sink, false);
    const std::array<std::string, 4> expected{{"0", "Notes", "ByLayer", "MEP"}};
    t.expect(read && sink.headers == 1u && sink.currentNames == expected,
             "physical AC1024 mechanical HEADER retains source current names");
    const auto diagnostics = reader.getIntegrityDiagnostics();
    t.expect(std::none_of(diagnostics.begin(), diagnostics.end(), [](const auto& d) {
        return d.kind == DwgIntegrityCheckKind::HeaderCurrentLayerReference
            || d.kind == DwgIntegrityCheckKind::HeaderCurrentTextStyleReference
            || d.kind == DwgIntegrityCheckKind::HeaderCurrentLineTypeReference
            || d.kind == DwgIntegrityCheckKind::HeaderCurrentDimensionStyleReference;
    }), "physical AC1024 mechanical current references need no ambiguity/error diagnostics");
}

void testHeaderWriterSealingFailures(TestContext& t) {
    std::stringbuf output(std::ios::out | std::ios::binary);
    std::ofstream stream;
    static_cast<std::ostream&>(stream).rdbuf(&output);
    DRW_Header header;
    FullHeaderWriterProbe writer(&stream, &header);
    const bool prepared = writer.prepareDwgClassManifest() && writer.writeFileHeaderStub()
        && writer.writeDwgHeader() && writer.writeDwgClasses()
        && writer.writeDwgObjects() && writer.emitDeferredBlockControl();
    t.expect(prepared, "writer sealing negative controls have valid preceding records");
    if (!prepared) return;
    const auto valid = writer.sealingState();
    t.expect(valid.patch % 8u != 0u, "actual HEADER HANDSEED patch is unaligned");
    for (const std::string name : {"missing-range", "outside-range", "short-range",
            "long-range", "declared-max", "declared-short", "begin-sentinel",
            "end-sentinel", "patch-prefix", "patch-crc-bit", "invalid-data-origin"}) {
        writer.corruptSealing(name);
        const auto corrupted = writer.buffer();
        const auto priorSeed = header.getHandSeed();
        t.expect(!writer.finalizeHeaderHandseed() && writer.buffer() == corrupted
                     && header.getHandSeed() == priorSeed && output.str().empty(),
                 "invalid HEADER sealing rejects before any mutation/publication: " + name);
        t.expect(writer.restoreSealing(valid) && writer.finalizeHeaderHandseed(),
                 "corrected internal HEADER range can be retried: " + name);
        const auto crc = valid.offset + valid.size - 18u;
        const auto stored = std::uint16_t(writer.buffer()[crc])
            | (std::uint16_t(writer.buffer()[crc + 1u]) << 8u);
        t.expect(stored == headerTestCrc(writer.buffer(), valid.offset + 16u, crc),
                 "successful retry reseals the independently checked HEADER: " + name);
    }
}

void testHeaderPublicRead(TestContext& t) {
    // The legacy writer takes an ofstream; its ostream buffer can be owned
    // memory, so complete-file controls need no fixture file or filesystem.
    std::stringbuf output(std::ios::out | std::ios::binary);
    std::ofstream stream;
    static_cast<std::ostream&>(stream).rdbuf(&output);
    DRW_Header source;
    FullHeaderWriterProbe writer(&stream, &source);
    auto phase = [&t](bool result, const std::string& name) {
        t.expect(result, "complete AC1015 memory writer phase: " + name);
        return result;
    };
    const bool generated = phase(writer.prepareDwgClassManifest(), "class manifest")
        && phase(writer.writeFileHeaderStub(), "file header")
        && phase(writer.writeDwgHeader(), "HEADER")
        && phase(writer.writeDwgClasses(), "CLASSES")
        && phase(writer.writeDwgObjects(), "objects")
        && phase(writer.emitDeferredBlockControl(), "block control")
        && phase(writer.finalizeHeaderHandseed(), "header HANDSEED")
        && phase(writer.writeDwgHandles(), "handles")
        && phase(writer.writeSecondHeader(), "second header")
        && phase(writer.finalize(), "finalize");
    t.expect(generated, "complete from-scratch AC1015 source writes to an owned memory stream");
    if (!generated) return;
    const auto data = output.str();
    std::vector<std::uint8_t> original(data.begin(), data.end());
    const auto headerStart = writer.headerAddress();
    const auto classesStart = writer.classesAddress();
    const auto count = std::uint32_t(original[headerStart + 16u])
        | (std::uint32_t(original[headerStart + 17u]) << 8u)
        | (std::uint32_t(original[headerStart + 18u]) << 16u)
        | (std::uint32_t(original[headerStart + 19u]) << 24u);
    const auto crc = headerStart + 20u + count;
    const auto writerStoredCrc = std::uint16_t(original[crc])
        | (std::uint16_t(original[crc + 1u]) << 8u);
    const auto correctedCrc = headerTestCrc(original, headerStart + 16u, crc);
    HeaderPublicationSink unmodifiedSink;
    dwgRW unmodifiedReader("");
    const bool unmodifiedAccepted = unmodifiedReader.readBuffer(
        original.data(), original.size(), &unmodifiedSink, false);
    const auto unmodifiedDiagnostics = unmodifiedReader.getIntegrityDiagnostics();
    const auto unmodifiedWarnings = std::count_if(
        unmodifiedDiagnostics.begin(), unmodifiedDiagnostics.end(), [](const auto& entry) {
            return entry.kind == DwgIntegrityCheckKind::HeaderSectionCrc;
        });
    t.expect(unmodifiedAccepted && unmodifiedSink.headers == 1u
                 && unmodifiedWarnings == (writerStoredCrc == correctedCrc ? 0 : 1),
             "unmodified writer output retains checksum-warning compatibility");
    // Keep the reader mutation controls independent of writer sealing. This
    // test-only normalization cannot qualify production writer integrity;
    // testHeaderWriters checks the unmodified production CRC independently.
    original[crc] = static_cast<std::uint8_t>(correctedCrc);
    original[crc + 1u] = static_cast<std::uint8_t>(correctedCrc >> 8u);
    dwgRW reader("");
    for (const std::string name : {"valid", "crc", "end-and-classes", "valid-again"}) {
        auto bytes = original;
        if (name == "crc") bytes[crc] ^= 1u;
        if (name == "end-and-classes") {
            bytes[crc + 2u] ^= 1u;
            std::fill(bytes.begin() + classesStart + 16u,
                      bytes.begin() + classesStart + 20u, 0xFFu);
        }
        HeaderPublicationSink sink;
        const bool accepted = reader.readBuffer(bytes.data(), bytes.size(), &sink, false);
        const bool structural = name == "end-and-classes";
        t.expect(accepted == !structural && sink.headers == (structural ? 0u : 1u),
                 "public HEADER success/publication boundary: " + name
                     + " (error=" + std::to_string(reader.getError())
                     + ", callbacks=" + std::to_string(sink.headers) + ")");
        t.expect(reader.getError() == (structural ? DRW::BAD_READ_HEADER : DRW::BAD_NONE),
                 "public first HEADER error remains sticky and resets on reuse: " + name);
        const auto diagnostics = reader.getIntegrityDiagnostics();
        const auto warnings = std::count_if(diagnostics.begin(), diagnostics.end(), [](const auto& entry) {
            return entry.kind == DwgIntegrityCheckKind::HeaderSectionCrc;
        });
        t.expect(warnings == (name == "crc" ? 1 : 0),
                 "public HEADER diagnostics reset between read operations: " + name);
    }

    // The R2000 CLASSES CRC is a warning with a physical-file address.
    // Corrupt only its stored checksum and check the published diagnostic.
    auto badClasses = original;
    const auto classesSize = std::uint32_t(badClasses[classesStart + 16u])
        | (std::uint32_t(badClasses[classesStart + 17u]) << 8u)
        | (std::uint32_t(badClasses[classesStart + 18u]) << 16u)
        | (std::uint32_t(badClasses[classesStart + 19u]) << 24u);
    const auto classesCrc = classesStart + 20u + classesSize;
    if (classesCrc + 1u >= badClasses.size()) {
        t.expect(false, "AC1015 CLASSES CRC fixture bounds");
        return;
    }
    const auto calculated = headerTestCrc(badClasses, classesStart + 16u, classesCrc);
    const auto stored = static_cast<std::uint16_t>(calculated ^ 1u);
    badClasses[classesCrc] = static_cast<std::uint8_t>(stored);
    badClasses[classesCrc + 1u] = static_cast<std::uint8_t>(stored >> 8u);
    HeaderPublicationSink sink;
    const bool accepted = reader.readBuffer(badClasses.data(), badClasses.size(), &sink, false);
    const auto diagnostics = reader.getIntegrityDiagnostics();
    const auto match = std::find_if(diagnostics.begin(), diagnostics.end(), [](const auto& d) {
        return d.kind == DwgIntegrityCheckKind::ClassesCrc;
    });
    t.expect(accepted && sink.headers == 1u && match != diagnostics.end()
                 && match->severity == DwgIntegritySeverity::Warning
                 && match->offsetSpace == DwgIntegrityAddressSpace::PhysicalFile
                 && match->hasFileOffset && match->fileOffset == classesStart + 16u
                 && match->sectionName == "AcDb:Classes"
                 && match->hasExpected && match->expected == stored
                 && match->hasObserved && match->observed == calculated,
             "AC1015 CLASSES CRC warning retains physical offset and values");
}

void testVersionDispatch(TestContext& t) {
    struct ReaderCase {
        const char* magic;
        DRW::Version version;
    };
    const std::vector<ReaderCase> cases {
        {"AC1.40", DRW::AC14},
        {"AC2.10", DRW::AC210},
        {"AC1003", DRW::AC1003},
        {"AC1004", DRW::AC1004},
        {"AC1006", DRW::AC1006},
        {"AC1009", DRW::AC1009},
        {"AC1012", DRW::AC1012},
        {"AC1014", DRW::AC1014},
        {"AC1015", DRW::AC1015},
        {"AC1018", DRW::AC1018},
        {"AC1021", DRW::AC1021},
        {"AC1024", DRW::AC1024},
        {"AC1027", DRW::AC1027},
        {"AC1032", DRW::AC1032},
    };

    dwgRW owner("");
    dx_iface interface_;
    dx_data data;
    interface_.cData = &data;
    interface_.currentBlock = data.mBlock;
    for (const ReaderCase& test : cases) {
        std::array<std::uint8_t, 6> bytes {};
        std::memcpy(bytes.data(), test.magic, bytes.size());
        const bool opened = owner.readBuffer(bytes.data(), bytes.size(),
                                             &interface_, false);
        const std::string label = std::string("DWG dispatch ") + test.magic;
        t.expect(owner.getVersion() == test.version,
                 label + " sniffs expected version before body rejection");
        t.expect(!opened, label + " rejects synthetic body after dispatch");
    }

    std::array<std::uint8_t, 6> unsupported {
        {'B', 'A', 'D', '0', '0', '0'}
    };
    t.expect(!owner.readBuffer(unsupported.data(), unsupported.size(),
                               &interface_, false)
                 && owner.getError() == DRW::BAD_VERSION,
             "DWG dispatch rejects unknown AC magic with BAD_VERSION");

    std::array<std::uint8_t, 5> truncated {};
    t.expect(!owner.readBuffer(truncated.data(), truncated.size(),
                               &interface_, false)
                 && owner.getError() == DRW::BAD_UNKNOWN,
             "DWG dispatch rejects truncated version header");
}

void testR140RepeatFailsClosed(TestContext& t) {
    class PointSink final : public dx_iface {
    public:
        PointSink() {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void addPoint(const DRW_Point& value) override {
            points.push_back(value);
        }

        dx_data data;
        std::vector<DRW_Point> points;
    } sink;

    const auto makeDrawing = [](bool includeRepeat) {
        constexpr std::size_t entityStart = 0x202u;
        std::vector<std::uint8_t> bytes(entityStart, 0u);
        std::memcpy(bytes.data(), "AC1.40", 6u);
        const auto appendU16 = [&bytes](std::uint16_t value) {
            bytes.push_back(static_cast<std::uint8_t>(value));
            bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
        };
        const auto appendU32At = [&bytes](std::size_t offset,
                                          std::uint32_t value) {
            for (unsigned byte = 0; byte < 4u; ++byte)
                bytes[offset + byte] =
                    static_cast<std::uint8_t>(value >> (byte * 8u));
        };
        const auto appendDouble = [&bytes](double value) {
            static_assert(sizeof(double) == sizeof(std::uint64_t),
                          "R1.40 test vectors require 64-bit doubles");
            std::uint64_t bits = 0;
            std::memcpy(&bits, &value, sizeof(bits));
            for (unsigned byte = 0; byte < 8u; ++byte)
                bytes.push_back(
                    static_cast<std::uint8_t>(bits >> (byte * 8u)));
        };
        const auto appendPoint = [&](double x, double y) {
            appendU16(2u); // T_POINT
            appendU16(0u); // palette layer index
            appendDouble(x);
            appendDouble(y);
        };

        appendPoint(1.0, 2.0);
        if (includeRepeat) {
            appendU16(5u); // T_REPEAT, empty structural marker
            appendU16(0u);
            appendPoint(3.0, 4.0); // seed member; must not complete silently
            appendU16(6u); // T_ENDREP
            appendU16(0u);
            appendU16(3u); // columns
            appendU16(2u); // rows
            appendDouble(7.0);
            appendDouble(11.0);
            appendPoint(13.0, 17.0); // following-record sentinel
        } else {
            appendPoint(13.0, 17.0);
        }
        appendU32At(0x24u, static_cast<std::uint32_t>(bytes.size()));
        return bytes;
    };

    const std::vector<std::uint8_t> repeated = makeDrawing(true);
    dwgRW reader("");
    const bool repeatAccepted = reader.readBuffer(
        repeated.data(), repeated.size(), &sink, false);
    const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
    t.expect(!repeatAccepted && reader.getError() == DRW::BAD_READ_ENTITIES,
             "AC1.40 REPEAT refuses a seed-only successful read");
    t.expect(diagnostic.failed()
                 && diagnostic.phase == DRW::OperationPhase::Entities
                 && diagnostic.cause == DRW::OperationCause::ValidationFailure
                 && diagnostic.code == "unsupported-legacy-repeat"
                 && diagnostic.hasOffset && diagnostic.offset == 0x216u,
             "AC1.40 REPEAT reports a bounded semantic-loss diagnostic");
    t.expect(sink.points.size() == 1u
                 && sink.points.front().basePoint.x == 1.0
                 && sink.points.front().basePoint.y == 2.0,
             "AC1.40 REPEAT does not publish its seed as a complete array");

    const auto inputPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-ac1_40-repeat-" + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count())
           + ".dwg");
    {
        std::ofstream output(inputPath, std::ios::binary);
        output.write(reinterpret_cast<const char*>(repeated.data()),
                     static_cast<std::streamsize>(repeated.size()));
        t.expect(output.good(), "generated AC1.40 repeat control writes to scratch");
    }
    dx_iface importer;
    dx_data imported;
    std::ostringstream readDiagnostics;
    bool importAccepted = true;
    {
        class CerrCapture {
        public:
            explicit CerrCapture(std::ostream& stream)
                : previous(std::cerr.rdbuf(stream.rdbuf())) {}
            ~CerrCapture() { std::cerr.rdbuf(previous); }
        private:
            std::streambuf* previous;
        } capture(readDiagnostics);
        importAccepted = importer.fileImport(inputPath.u8string(), &imported,
                                             false);
    }
    std::error_code removeError;
    std::filesystem::remove(inputPath, removeError);
    t.expect(!importAccepted
                 && imported.dwgReadOutcome.error == DRW::BAD_READ_ENTITIES
                 && readDiagnostics.str().find("DWG conversion incomplete: ")
                        != std::string::npos
                 && readDiagnostics.str().find("unsupported-legacy-repeat")
                        != std::string::npos,
             "adapter exposes the human-readable incomplete-conversion reason");

    sink.points.clear();
    const std::vector<std::uint8_t> ordinary = makeDrawing(false);
    const bool ordinaryAccepted = reader.readBuffer(
        ordinary.data(), ordinary.size(), &sink, false);
    t.expect(ordinaryAccepted && reader.getError() == DRW::BAD_NONE
                 && sink.points.size() == 2u
                 && sink.points[0].basePoint.x == 1.0
                 && sink.points[1].basePoint.x == 13.0
                 && !reader.getLastDiagnostic().failed(),
             "AC1.40 non-repeat conversion succeeds after the fail-closed case");
}

void testR11UnsupportedMarkersFailClosed(TestContext& t) {
    class PointSink final : public dx_iface {
    public:
        PointSink() {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void addPoint(const DRW_Point& value) override {
            points.push_back(value);
        }
        void addBlock(const DRW_Block& value) override {
            blocks.push_back(value);
            dx_iface::addBlock(value);
        }

        dx_data data;
        std::vector<DRW_Point> points;
        std::vector<DRW_Block> blocks;
    };

    const auto makeDrawing = [](const char *magic, std::uint16_t headerVars,
                                std::uint8_t markerType) {
        constexpr std::size_t entityStart = 0x600u;
        std::vector<std::uint8_t> bytes(entityStart, 0u);
        std::memcpy(bytes.data(), magic, 6u);
        const auto writeU16At = [&bytes](std::size_t offset,
                                         std::uint16_t value) {
            bytes[offset] = static_cast<std::uint8_t>(value);
            bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
        };
        const auto writeU32At = [&bytes](std::size_t offset,
                                         std::uint32_t value) {
            for (unsigned byte = 0; byte < 4u; ++byte)
                bytes[offset + byte] = static_cast<std::uint8_t>(
                    value >> (byte * 8u));
        };
        const auto appendU16 = [&bytes](std::uint16_t value) {
            bytes.push_back(static_cast<std::uint8_t>(value));
            bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
        };
        const auto appendDouble = [&bytes](double value) {
            static_assert(sizeof(double) == sizeof(std::uint64_t),
                          "pre-R13 test vectors require 64-bit doubles");
            std::uint64_t bits = 0;
            std::memcpy(&bits, &value, sizeof(bits));
            for (unsigned byte = 0; byte < 8u; ++byte)
                bytes.push_back(static_cast<std::uint8_t>(
                    bits >> (byte * 8u)));
        };
        const auto appendMarker = [&](std::uint8_t type) {
            bytes.push_back(type);
            bytes.push_back(0u); // flags
            appendU16(8u);       // common entity header only
            appendU16(0u);       // layer index
            appendU16(0u);       // optional-field flags
        };
        const auto appendBlockSentinel = [&]() {
            bytes.push_back(12u); // R11 T_BLOCK
            bytes.push_back(0u);  // flags
            appendU16(24u);       // header + common fields + base point
            appendU16(0u);        // layer index
            appendU16(0u);        // no optional block strings
            appendDouble(4.0);    // block base point (2RD)
            appendDouble(9.0);
            bytes.push_back(13u); // R11 T_ENDBLK
            bytes.push_back(0u);
            appendU16(8u);
            appendU16(0u);
            appendU16(0u);
        };

        writeU16At(0x11u, headerVars);
        writeU32At(0x14u, static_cast<std::uint32_t>(entityStart));
        if (markerType != 0u)
            appendMarker(markerType);
        appendBlockSentinel(); // must not be reached after a refused marker
        writeU32At(0x18u, static_cast<std::uint32_t>(bytes.size()));
        return bytes;
    };

    const std::array<std::uint8_t, 3> markerTypes {{5u, 6u, 10u}};
    const std::array<const char *, 3> markerCodes {{
        "unsupported-r11-repeat", "unsupported-r11-endrep",
        "unsupported-r11-load"}};
    const std::array<const char *, 2> magics {{"AC1006", "AC1009"}};
    const std::array<std::uint16_t, 2> headerVars {{158u, 205u}};

    for (std::size_t version = 0; version < magics.size(); ++version) {
        for (std::size_t marker = 0; marker < markerTypes.size(); ++marker) {
            PointSink sink;
            dwgRW reader("");
            const std::vector<std::uint8_t> marked = makeDrawing(
                magics[version], headerVars[version], markerTypes[marker]);
            const bool accepted = reader.readBuffer(
                marked.data(), marked.size(), &sink, false);
            const DRW_OperationDiagnostic diagnostic =
                reader.getLastDiagnostic();
            t.expect(!accepted && reader.getError() == DRW::BAD_READ_ENTITIES,
                     std::string(magics[version]) + " marker "
                         + std::to_string(markerTypes[marker])
                         + " refuses a potentially lossy conversion");
            t.expect(diagnostic.failed()
                         && diagnostic.phase == DRW::OperationPhase::Entities
                         && diagnostic.cause
                                == DRW::OperationCause::ValidationFailure
                         && diagnostic.code == markerCodes[marker]
                         && diagnostic.hasOffset
                         && diagnostic.offset == 0x600u,
                     std::string(magics[version]) + " marker diagnostic identifies "
                         + markerCodes[marker] + " and its record offset");
            t.expect(sink.points.empty() && sink.blocks.empty(),
                     std::string(magics[version]) + " refuses before publishing "
                         "the following block sentinel");

            sink.points.clear();
            const std::vector<std::uint8_t> ordinary = makeDrawing(
                magics[version], headerVars[version], 0u);
            const bool retryAccepted = reader.readBuffer(
                ordinary.data(), ordinary.size(), &sink, false);
            t.expect(retryAccepted && reader.getError() == DRW::BAD_NONE
                         && sink.points.empty() && sink.blocks.size() == 1u
                         && sink.blocks.front().basePoint.x == 4.0
                         && sink.blocks.front().basePoint.y == 9.0
                         && !reader.getLastDiagnostic().failed(),
                     std::string(magics[version]) + " marker-free sentinel retry succeeds "
                         "on the same reader");
        }
    }
}

void testR11PaperSpaceProjection(TestContext& t,
                                 const std::string& generatedInputPath = {}) {
    class PointSink final : public dx_iface {
    public:
        PointSink() {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void addPoint(const DRW_Point& value) override {
            points.push_back(value);
            dx_iface::addPoint(value);
        }

        dx_data data;
        std::vector<DRW_Point> points;
    };

    const auto makeDrawing = []() {
        constexpr std::size_t entityStart = 0x600u;
        std::vector<std::uint8_t> bytes(entityStart, 0u);
        std::memcpy(bytes.data(), "AC1009", 6u);
        const auto writeU16At = [&bytes](std::size_t offset,
                                         std::uint16_t value) {
            bytes[offset] = static_cast<std::uint8_t>(value);
            bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
        };
        const auto writeU32At = [&bytes](std::size_t offset,
                                         std::uint32_t value) {
            for (unsigned byte = 0; byte < 4u; ++byte)
                bytes[offset + byte] = static_cast<std::uint8_t>(
                    value >> (byte * 8u));
        };
        const auto appendU16 = [&bytes](std::uint16_t value) {
            bytes.push_back(static_cast<std::uint8_t>(value));
            bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
        };
        const auto appendDouble = [&bytes](double value) {
            static_assert(sizeof(double) == sizeof(std::uint64_t),
                          "pre-R13 test vectors require 64-bit doubles");
            std::uint64_t bits = 0;
            std::memcpy(&bits, &value, sizeof(bits));
            for (unsigned byte = 0; byte < 8u; ++byte)
                bytes.push_back(static_cast<std::uint8_t>(
                    bits >> (byte * 8u)));
        };
        const auto appendPoint = [&](bool paperSpace, double x) {
            const std::uint8_t flags = paperSpace ? 0x40u : 0u;
            const std::uint16_t size = static_cast<std::uint16_t>(
                4u + 2u + 2u + (paperSpace ? 1u : 0u) + 3u * 8u);
            bytes.push_back(2u); // R11 T_POINT
            bytes.push_back(flags);
            appendU16(size);
            appendU16(0u); // layer index
            appendU16(0u); // optional-field flags
            if (paperSpace)
                bytes.push_back(0u); // extra_r11: no EED or viewport
            appendDouble(x);
            appendDouble(x + 10.0);
            appendDouble(x + 20.0);
        };

        writeU16At(0x11u, 205u); // AC1009 header variable size
        writeU32At(0x14u, static_cast<std::uint32_t>(entityStart));
        appendPoint(true, 1.0);
        appendPoint(false, 2.0);
        appendPoint(false, 3.0); // alignment sentinel after extended record
        writeU32At(0x18u, static_cast<std::uint32_t>(bytes.size()));
        return bytes;
    };

    const std::vector<std::uint8_t> drawing = makeDrawing();
    if (!generatedInputPath.empty()) {
        std::ofstream output(generatedInputPath, std::ios::binary);
        if (output.good()) {
            output.write(reinterpret_cast<const char*>(drawing.data()),
                         static_cast<std::streamsize>(drawing.size()));
        }
        t.expect(output.good(),
                 "generated AC1009 paper-space DWG control writes to scratch");
    }
    PointSink sink;
    dwgRW reader("");
    const bool accepted = reader.readBuffer(
        drawing.data(), drawing.size(), &sink, false);
    t.expect(accepted && reader.getError() == DRW::BAD_NONE,
             "generated AC1009 paper-space control reads successfully");
    t.expect(sink.points.size() == 3u,
             "AC1009 extended paper-space header preserves following points");
    if (sink.points.size() == 3u) {
        t.expect(sink.points[0].basePoint.x == 1.0
                     && sink.points[0].basePoint.y == 11.0
                     && sink.points[0].basePoint.z == 21.0
                     && sink.points[0].space == DRW::PaperSpace,
                 "AC1009 HAS_PSPACE projects the point as paper space");
        t.expect(sink.points[1].basePoint.x == 2.0
                     && sink.points[1].space == DRW::ModelSpace,
                 "AC1009 point without HAS_PSPACE remains model space");
        t.expect(sink.points[2].basePoint.x == 3.0
                     && sink.points[2].basePoint.y == 13.0
                     && sink.points[2].basePoint.z == 23.0
                     && sink.points[2].space == DRW::ModelSpace,
                 "AC1009 point after extension-byte record remains aligned");
    }
    t.expect(sink.data.mBlock != nullptr
                 && sink.data.mBlock->ent.size() == 3u
                 && sink.data.mBlock->ent.front()->space == DRW::PaperSpace,
             "2D adapter retains the projected space classification");

    const auto outputPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-r11-paper-space-" + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count())
           + ".dxf");
    // This deliberately minimal DWG has a zero-filled header, including an
    // invalid LTSCALE. Use a fresh DXF header to isolate point-space projection.
    // The CLI control still receives the original generated DWG unchanged.
    sink.data.headerC = DRW_Header{};
    const bool exported = sink.fileExport(outputPath.string(), DRW::AC1009,
                                           false, &sink.data, false);
    t.expect(exported,
             "generated AC1009 paper-space control exports through the 2D adapter");
    if (exported) {
        std::ifstream input(outputPath, std::ios::binary);
        const bool opened = input.good();
        std::size_t pointRecords = 0u;
        std::size_t paperSpaceMarkers = 0u;
        std::string previousLine;
        std::string line;
        while (std::getline(input, line)) {
            const std::size_t first = line.find_first_not_of(" \t\r");
            if (first == std::string::npos) {
                line.clear();
            } else {
                line = line.substr(first,
                    line.find_last_not_of(" \t\r") - first + 1u);
            }
            if (previousLine == "0" && line == "POINT")
                ++pointRecords;
            if (previousLine == "67" && line == "1")
                ++paperSpaceMarkers;
            previousLine = line;
        }
        t.expect(opened && pointRecords == 3u,
                 "AC1009 DXF output retains all generated point records");
        t.expect(opened && paperSpaceMarkers == 1u,
                 "AC1009 DXF output emits group 67 for the paper-space point");

        PointSink roundTrip;
        const std::string outputName = outputPath.string();
        dxfRW outputReader(outputName.c_str());
        const bool reopened = outputReader.read(&roundTrip, false);
        t.expect(reopened && roundTrip.points.size() == 3u
                     && roundTrip.points[0].basePoint.x == 1.0
                     && roundTrip.points[0].space == DRW::PaperSpace
                     && roundTrip.points[1].basePoint.x == 2.0
                     && roundTrip.points[1].space == DRW::ModelSpace
                     && roundTrip.points[2].basePoint.x == 3.0
                     && roundTrip.points[2].space == DRW::ModelSpace,
                 "AC1009 DXF reopen preserves exact model/paper point membership");
    }
    std::error_code removeError;
    std::filesystem::remove(outputPath, removeError);
}

void testR140HeaderBounds(TestContext& t) {
    class PointSink final : public dx_iface {
    public:
        PointSink() {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void addPoint(const DRW_Point& value) override {
            points.push_back(value);
        }

        dx_data data;
        std::vector<DRW_Point> points;
    } sink;

    constexpr std::size_t entityStart = 0x202u;
    const auto makeHeader = [](std::size_t physicalSize,
                               std::uint32_t declaredEnd) {
        std::vector<std::uint8_t> bytes(physicalSize, 0u);
        if (bytes.size() >= 6u)
            std::memcpy(bytes.data(), "AC1.40", 6u);
        if (bytes.size() >= 0x28u) {
            for (unsigned byte = 0; byte < 4u; ++byte)
                bytes[0x24u + byte] = static_cast<std::uint8_t>(
                    declaredEnd >> (byte * 8u));
        }
        return bytes;
    };
    const auto writeU16 = [](std::vector<std::uint8_t>& bytes,
                             std::size_t offset, std::uint16_t value) {
        bytes[offset] = static_cast<std::uint8_t>(value);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
    };
    const auto writeDouble = [](std::vector<std::uint8_t>& bytes,
                                std::size_t offset, double value) {
        static_assert(sizeof(double) == sizeof(std::uint64_t),
                      "R1.40 test vectors require 64-bit doubles");
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        for (unsigned byte = 0; byte < 8u; ++byte)
            bytes[offset + byte] = static_cast<std::uint8_t>(
                bits >> (byte * 8u));
    };

    dwgRW reader("");
    const auto expectHeaderFailure = [&](const std::vector<std::uint8_t>& bytes,
                                         const std::string& label) {
        sink.points.clear();
        const bool accepted = reader.readBuffer(
            bytes.data(), bytes.size(), &sink, false);
        t.expect(!accepted && reader.getError() == DRW::BAD_READ_FILE_HEADER,
                 label + " rejects at the file-header stage");
        t.expect(sink.points.empty(), label + " invokes no entity callbacks");
    };

    const std::vector<std::uint8_t> belowStart = makeHeader(entityStart,
        static_cast<std::uint32_t>(entityStart - 1u));
    expectHeaderFailure(belowStart, "AC1.40 declared end below entity start");

    const std::vector<std::uint8_t> beyondPhysical = makeHeader(entityStart,
        static_cast<std::uint32_t>(entityStart + 1u));
    expectHeaderFailure(beyondPhysical,
                        "AC1.40 declared end beyond physical input");

    // Same short-file boundary class as the published upstream lead, but
    // generated independently: no external bytes or payload are reused.
    const std::vector<std::uint8_t> shortPhysical = makeHeader(
        496u, static_cast<std::uint32_t>(entityStart + 1u));
    expectHeaderFailure(shortPhysical,
                        "AC1.40 physical input shorter than entity start");

    std::vector<std::uint8_t> truncatedRecordHeader = makeHeader(
        entityStart + 1u, static_cast<std::uint32_t>(entityStart + 1u));
    truncatedRecordHeader[entityStart] = 2u; // partial T_POINT RS
    sink.points.clear();
    t.expect(!reader.readBuffer(truncatedRecordHeader.data(),
                                truncatedRecordHeader.size(), &sink, false)
                 && reader.getError() == DRW::BAD_READ_ENTITIES
                 && sink.points.empty(),
             "AC1.40 partial entity header fails within its declared span");

    std::vector<std::uint8_t> truncatedPointBody = makeHeader(
        entityStart + 4u, static_cast<std::uint32_t>(entityStart + 4u));
    writeU16(truncatedPointBody, entityStart, 2u); // T_POINT
    writeU16(truncatedPointBody, entityStart + 2u, 0u); // layer
    sink.points.clear();
    t.expect(!reader.readBuffer(truncatedPointBody.data(),
                                truncatedPointBody.size(), &sink, false)
                 && reader.getError() == DRW::BAD_READ_ENTITIES
                 && sink.points.empty(),
             "AC1.40 truncated point body is rejected before callback");

    std::vector<std::uint8_t> exactEmpty = makeHeader(
        entityStart, static_cast<std::uint32_t>(entityStart));
    sink.points.clear();
    t.expect(reader.readBuffer(exactEmpty.data(), exactEmpty.size(), &sink, false)
                 && reader.getError() == DRW::BAD_NONE && sink.points.empty(),
             "AC1.40 exact lower-bound empty stream succeeds after failures");

    constexpr std::size_t pointRecordSize = 20u;
    const std::size_t twoPointEnd = entityStart + 2u * pointRecordSize;
    std::vector<std::uint8_t> twoPoints = makeHeader(
        twoPointEnd, static_cast<std::uint32_t>(twoPointEnd));
    const auto writePoint = [&](std::size_t offset, double x, double y) {
        writeU16(twoPoints, offset, 2u); // T_POINT
        writeU16(twoPoints, offset + 2u, 0u); // layer
        writeDouble(twoPoints, offset + 4u, x);
        writeDouble(twoPoints, offset + 12u, y);
    };
    writePoint(entityStart, 1.0, 2.0);
    writePoint(entityStart + pointRecordSize, 13.0, 17.0);
    sink.points.clear();
    t.expect(reader.readBuffer(twoPoints.data(), twoPoints.size(), &sink, false)
                 && reader.getError() == DRW::BAD_NONE
                 && sink.points.size() == 2u
                 && sink.points[0].basePoint.x == 1.0
                 && sink.points[0].basePoint.y == 2.0
                 && sink.points[1].basePoint.x == 13.0
                 && sink.points[1].basePoint.y == 17.0,
             "AC1.40 exact-end records advance and preserve following sentinel");
}

void testR140LoadFailsClosed(TestContext& t) {
    class PointSink final : public dx_iface {
    public:
        PointSink() {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void addPoint(const DRW_Point& value) override {
            points.push_back(value);
        }

        dx_data data;
        std::vector<DRW_Point> points;
    } sink;

    constexpr std::size_t entityStart = 0x202u;
    const auto makeDrawing = [=](bool includeLoad) {
        std::vector<std::uint8_t> bytes(entityStart, 0u);
        std::memcpy(bytes.data(), "AC1.40", 6u);
        const auto appendU16 = [&bytes](std::uint16_t value) {
            bytes.push_back(static_cast<std::uint8_t>(value));
            bytes.push_back(static_cast<std::uint8_t>(value >> 8u));
        };
        const auto appendU32At = [&bytes](std::size_t offset,
                                          std::uint32_t value) {
            for (unsigned byte = 0; byte < 4u; ++byte)
                bytes[offset + byte] = static_cast<std::uint8_t>(
                    value >> (byte * 8u));
        };
        const auto appendDouble = [&bytes](double value) {
            static_assert(sizeof(double) == sizeof(std::uint64_t),
                          "R1.40 test vectors require 64-bit doubles");
            std::uint64_t bits = 0;
            std::memcpy(&bits, &value, sizeof(bits));
            for (unsigned byte = 0; byte < 8u; ++byte)
                bytes.push_back(static_cast<std::uint8_t>(
                    bits >> (byte * 8u)));
        };
        const auto appendPoint = [&](double x, double y) {
            appendU16(2u); // T_POINT
            appendU16(0u); // palette layer index
            appendDouble(x);
            appendDouble(y);
        };

        if (includeLoad) {
            appendU16(10u); // T_LOAD; conversion stops at this marker
            appendU16(0u);  // palette layer index
            appendU16(4u);  // bounded source-authored TV payload
            bytes.insert(bytes.end(), {'S', 'H', 'X', '1'});
            appendPoint(5.0, 7.0); // must not be reported after LOAD
        } else {
            appendPoint(5.0, 7.0);
        }
        appendU32At(0x24u, static_cast<std::uint32_t>(bytes.size()));
        return bytes;
    };

    const std::vector<std::uint8_t> withLoad = makeDrawing(true);
    dwgRW reader("");
    const bool accepted = reader.readBuffer(
        withLoad.data(), withLoad.size(), &sink, false);
    const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
    t.expect(!accepted && reader.getError() == DRW::BAD_READ_ENTITIES,
             "AC1.40 LOAD does not report an unresolved resource as success");
    t.expect(diagnostic.failed()
                 && diagnostic.phase == DRW::OperationPhase::Entities
                 && diagnostic.cause == DRW::OperationCause::ValidationFailure
                 && diagnostic.code == "unsupported-legacy-load"
                 && diagnostic.hasOffset && diagnostic.offset == entityStart,
             "AC1.40 LOAD reports its source offset and unsupported reason");
    t.expect(sink.points.empty(),
             "AC1.40 LOAD refuses before publishing following geometry");

    const std::vector<std::uint8_t> ordinary = makeDrawing(false);
    const bool retryAccepted = reader.readBuffer(
        ordinary.data(), ordinary.size(), &sink, false);
    t.expect(retryAccepted && reader.getError() == DRW::BAD_NONE
                 && sink.points.size() == 1u
                 && sink.points.front().basePoint.x == 5.0
                 && sink.points.front().basePoint.y == 7.0
                 && !reader.getLastDiagnostic().failed(),
             "AC1.40 ordinary stream succeeds after LOAD refusal");
}

void testR140ShapeFailsClosed(TestContext& t) {
    class ShapeSink final : public dx_iface {
    public:
        ShapeSink() {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void addPoint(const DRW_Point& value) override {
            points.push_back(value);
        }
        void addShape(const DRW_Shape& value) override {
            shapes.push_back(value);
        }

        dx_data data;
        std::vector<DRW_Point> points;
        std::vector<DRW_Shape> shapes;
    } sink;

    constexpr std::size_t entityStart = 0x202u;
    std::vector<std::uint8_t> withShape(entityStart, 0u);
    std::memcpy(withShape.data(), "AC1.40", 6u);
    const auto appendU16 = [&withShape](std::uint16_t value) {
        withShape.push_back(static_cast<std::uint8_t>(value));
        withShape.push_back(static_cast<std::uint8_t>(value >> 8u));
    };
    const auto appendDouble = [&withShape](double value) {
        static_assert(sizeof(double) == sizeof(std::uint64_t),
                      "R1.40 test vectors require 64-bit doubles");
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        for (unsigned byte = 0; byte < 8u; ++byte)
            withShape.push_back(
                static_cast<std::uint8_t>(bits >> (byte * 8u)));
    };
    const auto appendPoint = [&appendU16, &appendDouble](double x, double y) {
        appendU16(2u); // T_POINT
        appendU16(0u); // palette layer index
        appendDouble(x);
        appendDouble(y);
    };

    appendU16(4u); // T_SHAPE
    appendU16(0u); // palette layer index
    appendDouble(1.0); // insertion point x
    appendDouble(2.0); // insertion point y
    appendDouble(3.0); // scale
    appendDouble(0.25); // rotation
    appendU16(7u); // glyph index; no external identity is available here
    appendPoint(13.0, 17.0); // following geometry must not be reported
    const std::uint32_t declaredEnd =
        static_cast<std::uint32_t>(withShape.size());
    for (unsigned byte = 0; byte < 4u; ++byte)
        withShape[0x24u + byte] = static_cast<std::uint8_t>(
            declaredEnd >> (byte * 8u));

    dwgRW reader("");
    const bool accepted = reader.readBuffer(
        withShape.data(), withShape.size(), &sink, false);
    const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
    t.expect(!accepted && reader.getError() == DRW::BAD_READ_ENTITIES,
             "AC1.40 SHAPE does not publish an unresolved glyph index");
    t.expect(diagnostic.failed()
                 && diagnostic.phase == DRW::OperationPhase::Entities
                 && diagnostic.cause == DRW::OperationCause::ValidationFailure
                 && diagnostic.code == "unsupported-legacy-shape"
                 && diagnostic.hasOffset && diagnostic.offset == entityStart,
             "AC1.40 SHAPE reports its source offset and unresolved identity");
    t.expect(sink.shapes.empty() && sink.points.empty(),
             "AC1.40 SHAPE refuses before publishing shape or later geometry");

    std::vector<std::uint8_t> ordinary(entityStart, 0u);
    std::memcpy(ordinary.data(), "AC1.40", 6u);
    const auto appendOrdinaryU16 = [&ordinary](std::uint16_t value) {
        ordinary.push_back(static_cast<std::uint8_t>(value));
        ordinary.push_back(static_cast<std::uint8_t>(value >> 8u));
    };
    const auto appendOrdinaryDouble = [&ordinary](double value) {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        for (unsigned byte = 0; byte < 8u; ++byte)
            ordinary.push_back(
                static_cast<std::uint8_t>(bits >> (byte * 8u)));
    };
    appendOrdinaryU16(2u); // T_POINT
    appendOrdinaryU16(0u); // palette layer index
    appendOrdinaryDouble(5.0);
    appendOrdinaryDouble(7.0);
    const auto ordinaryEnd = static_cast<std::uint32_t>(ordinary.size());
    for (unsigned byte = 0; byte < 4u; ++byte)
        ordinary[0x24u + byte] = static_cast<std::uint8_t>(
            ordinaryEnd >> (byte * 8u));
    sink.points.clear();
    const bool retryAccepted = reader.readBuffer(
        ordinary.data(), ordinary.size(), &sink, false);
    t.expect(retryAccepted && reader.getError() == DRW::BAD_NONE
                 && sink.shapes.empty() && sink.points.size() == 1u
                 && sink.points.front().basePoint.x == 5.0
                 && sink.points.front().basePoint.y == 7.0
                 && !reader.getLastDiagnostic().failed(),
             "AC1.40 ordinary stream succeeds after SHAPE refusal");
}

void testR140EndrepFailsClosed(TestContext& t) {
    class PointSink final : public dx_iface {
    public:
        PointSink() {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void addPoint(const DRW_Point& value) override {
            points.push_back(value);
        }

        dx_data data;
        std::vector<DRW_Point> points;
    } sink;

    constexpr std::size_t entityStart = 0x202u;
    std::vector<std::uint8_t> withEndrep(entityStart, 0u);
    std::memcpy(withEndrep.data(), "AC1.40", 6u);
    const auto appendU16 = [&withEndrep](std::uint16_t value) {
        withEndrep.push_back(static_cast<std::uint8_t>(value));
        withEndrep.push_back(static_cast<std::uint8_t>(value >> 8u));
    };
    const auto appendDouble = [&withEndrep](double value) {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        for (unsigned byte = 0; byte < 8u; ++byte)
            withEndrep.push_back(
                static_cast<std::uint8_t>(bits >> (byte * 8u)));
    };

    appendU16(6u); // T_ENDREP without a preceding T_REPEAT
    appendU16(0u); // palette layer index
    appendU16(3u); // unresolved column count
    appendU16(2u); // unresolved row count
    appendDouble(7.0); // unresolved column spacing
    appendDouble(11.0); // unresolved row spacing
    appendU16(2u); // following T_POINT sentinel
    appendU16(0u); // palette layer index
    appendDouble(13.0);
    appendDouble(17.0);
    const auto declaredEnd = static_cast<std::uint32_t>(withEndrep.size());
    for (unsigned byte = 0; byte < 4u; ++byte)
        withEndrep[0x24u + byte] = static_cast<std::uint8_t>(
            declaredEnd >> (byte * 8u));

    dwgRW reader("");
    const bool accepted = reader.readBuffer(
        withEndrep.data(), withEndrep.size(), &sink, false);
    const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
    t.expect(!accepted && reader.getError() == DRW::BAD_READ_ENTITIES,
             "AC1.40 ENDREP does not silently discard unresolved array metadata");
    t.expect(diagnostic.failed()
                 && diagnostic.phase == DRW::OperationPhase::Entities
                 && diagnostic.cause == DRW::OperationCause::ValidationFailure
                 && diagnostic.code == "unsupported-legacy-endrep"
                 && diagnostic.hasOffset && diagnostic.offset == entityStart,
             "AC1.40 ENDREP reports its source offset and unsupported semantics");
    t.expect(sink.points.empty(),
             "AC1.40 ENDREP refusal prevents following sentinel geometry");

    std::vector<std::uint8_t> ordinary(entityStart, 0u);
    std::memcpy(ordinary.data(), "AC1.40", 6u);
    const auto appendOrdinaryU16 = [&ordinary](std::uint16_t value) {
        ordinary.push_back(static_cast<std::uint8_t>(value));
        ordinary.push_back(static_cast<std::uint8_t>(value >> 8u));
    };
    const auto appendOrdinaryDouble = [&ordinary](double value) {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        for (unsigned byte = 0; byte < 8u; ++byte)
            ordinary.push_back(
                static_cast<std::uint8_t>(bits >> (byte * 8u)));
    };
    appendOrdinaryU16(2u); // T_POINT
    appendOrdinaryU16(0u); // palette layer index
    appendOrdinaryDouble(5.0);
    appendOrdinaryDouble(7.0);
    const auto ordinaryEnd = static_cast<std::uint32_t>(ordinary.size());
    for (unsigned byte = 0; byte < 4u; ++byte)
        ordinary[0x24u + byte] = static_cast<std::uint8_t>(
            ordinaryEnd >> (byte * 8u));
    const bool retryAccepted = reader.readBuffer(
        ordinary.data(), ordinary.size(), &sink, false);
    t.expect(retryAccepted && reader.getError() == DRW::BAD_NONE
                 && sink.points.size() == 1u
                 && sink.points.front().basePoint.x == 5.0
                 && sink.points.front().basePoint.y == 7.0
                 && !reader.getLastDiagnostic().failed(),
             "AC1.40 ordinary stream succeeds after ENDREP refusal");
}

void testReadBufferRejection(TestContext& t) {
    dwgRW owner("");
    std::array<std::uint8_t, 6> unknown {
        {'B', 'A', 'D', '0', '0', '0'}
    };
    t.expect(!owner.readBuffer(unknown.data(), unknown.size(), nullptr, false)
                 && owner.getError() == DRW::BAD_UNKNOWN,
             "public readBuffer rejects null interface before format parsing");

    std::array<std::uint8_t, 5> shortHeader {};
    t.expect(!owner.readBuffer(shortHeader.data(), shortHeader.size(), nullptr, false)
                 && owner.getError() == DRW::BAD_UNKNOWN,
             "public readBuffer rejects null interface for short input");
    t.expect(!owner.readBuffer(nullptr, 6, nullptr, false)
                 && owner.getError() == DRW::BAD_UNKNOWN,
             "public readBuffer rejects null input without crashing");
}

void testSectionNameMatrix(TestContext& t) {
    struct SectionCase {
        const char* name;
        secEnum::DWGSection section;
    };
    const std::vector<SectionCase> cases {
        {"AcDb:Header", secEnum::HEADER},
        {"AcDb:Classes", secEnum::CLASSES},
        {"AcDb:Handles", secEnum::HANDLES},
        {"AcDb:AcDbObjects", secEnum::OBJECTS},
        {"AcDb:Preview", secEnum::PREVIEW},
        {"AcDb:SummaryInfo", secEnum::SUMARYINFO},
        {"AcDb:RevHistory", secEnum::REVHISTORY},
        {"AcDb:AppInfo", secEnum::APPINFO},
        {"AcDb:AppInfoHistory", secEnum::APPINFOHISTORY},
        {"AcDb:ObjFreeSpace", secEnum::OBJFREESPACE},
        {"AcDb:Template", secEnum::TEMPLATE},
        {"AcDb:FileDepList", secEnum::FILEDEP},
        {"AcDb:Security", secEnum::SECURITY},
        {"AcDb:AuxHeader", secEnum::AUXHEADER},
        {"AcDb:Signature", secEnum::SIGNATURE},
        {"AcDb:VBAProject", secEnum::VBAPROY},
        {"AcDb:AcDsPrototype_1b", secEnum::PROTOTYPE},
    };
    for (const SectionCase& test : cases) {
        t.expect(secEnum::getEnum(test.name) == test.section,
                 std::string("section matrix maps ") + test.name);
    }
    t.expect(secEnum::getEnum("AcDb:Unknown") == secEnum::UNKNOWNS,
             "section matrix keeps unknown names explicit");
    t.expect(secEnum::getEnum("") == secEnum::UNKNOWNS,
             "section matrix keeps empty names unsupported");
}

void testSectionNameUtf16Framing(TestContext& t) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1021, false);

    // SectionNameLength is a byte count.  A one-code-unit name must be
    // accepted, and the following byte must remain untouched for the next
    // section-map field.
    std::vector<std::uint8_t> oneUnit {'A', 0, 0x7f};
    dwgBuffer oneUnitBuffer(oneUnit.data(), oneUnit.size(), &codec);
    t.expect(oneUnitBuffer.getUCSStr(2) == "A",
             "section-name framing accepts one UTF-16 code unit");
    t.expect(oneUnitBuffer.getPosition() == 2
                 && oneUnitBuffer.getRawChar8() == 0x7f,
             "section-name framing preserves the following byte");

    // Some section-map producers include a declared UTF-16 NUL code unit in
    // the byte count.  Normalize that declared unit without consuming the
    // next field.
    std::vector<std::uint8_t> declaredNull {'A', 0, 0, 0, 0x6b};
    dwgBuffer declaredNullBuffer(declaredNull.data(), declaredNull.size(),
                                  &codec);
    t.expect(declaredNullBuffer.getUCSStr(4) == "A",
             "section-name framing strips a declared UTF-16 NUL");
    t.expect(declaredNullBuffer.getPosition() == 4
                 && declaredNullBuffer.getRawChar8() == 0x6b,
             "declared UTF-16 NUL normalization preserves alignment");

    std::vector<std::uint8_t> malformed {'A', 0, 0x7f};
    dwgBuffer malformedBuffer(malformed.data(), malformed.size(), &codec);
    t.expect(malformedBuffer.getUCSStr(3).empty()
                 && malformedBuffer.getPosition() == 0,
             "section-name framing rejects an odd byte length");
}

template<class Reader>
class ClassHeaderPhysicalProbe final : public Reader {
public:
    ClassHeaderPhysicalProbe(std::vector<std::uint8_t>& bytes, DRW::Version v)
        : Reader(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()), nullptr) {
        this->version = v;
        this->decoder.setVersion(v, false);
        this->appMaintenanceVersion = bytes.size() > 18u ? bytes[18u] : 0u;
    }
    bool decode(std::vector<std::uint8_t>& logical) {
        if (!this->readFileHeader()) return false;
        const auto found = this->sections.find(secEnum::CLASSES);
        if (found == this->sections.end()
            || found->second.size > std::numeric_limits<std::size_t>::max())
            return false;
        const auto size = static_cast<std::size_t>(found->second.size);
        if constexpr (std::is_base_of<dwgReader21, Reader>::value) {
            logical.assign(size, 0u);
            return !logical.empty() && this->parseDataPage(found->second, logical.data());
        } else {
            std::unique_ptr<std::uint8_t[]> data;
            std::uint64_t decodedSize = 0u;
            if (!this->parseDataPage(found->second, data, decodedSize)
                || !data || decodedSize < size)
                return false;
            logical.assign(data.get(), data.get() + size);
            return true;
        }
    }
    bool decodedClassesDiagnostic() {
        dwgSectionInfo section;
        section.Id = 17;
        section.name = "AcDb:Classes";
        const auto previous = this->m_classesCrcMismatch;
        const auto count = this->m_integrityDiagnostics.size();
        this->reportDwgClassesCrcMismatch(section, 0x1234u, 0x5678u, false);
        if (this->m_classesCrcMismatch != previous + 1u
            || this->m_integrityDiagnostics.size() != count + 1u)
            return false;
        const auto& d = this->m_integrityDiagnostics.back();
        return d.kind == DwgIntegrityCheckKind::ClassesCrc
            && d.severity == DwgIntegritySeverity::Warning
            && d.offsetSpace == DwgIntegrityAddressSpace::DecodedBuffer
            && d.sectionDescriptorId == section.Id && d.sectionName == section.name
            && !d.hasFileOffset && d.hasExpected && d.expected == 0x1234u
            && d.hasObserved && d.observed == 0x5678u;
    }
    bool classStringsMatch(std::uint32_t classNumber,
                           const DRW_Class& expected) const {
        const auto found = this->classesmap.find(classNumber);
        return found != this->classesmap.end() && found->second != nullptr
            && found->second->appName == expected.appName
            && found->second->className == expected.className
            && found->second->recName == expected.recName;
    }
};

template<class Writer, class Reader>
void testClassHeaderTrueFlag(TestContext& t, DRW::Version version,
                             std::size_t prefixBytes, const char* label) {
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
    t.expect(generated, std::string(label) + " CLASSES physical file generated");
    if (!generated) return;
    const std::string raw = output.str();
    std::vector<std::uint8_t> bytes(raw.begin(), raw.end());
    ClassHeaderPhysicalProbe<Reader> reader(bytes, version);
    std::vector<std::uint8_t> classes;
    const bool decoded = reader.decode(classes) && classes.size() > prefixBytes;
    t.expect(decoded, std::string(label) + " physical CLASSES section decoded");
    if (!decoded) return;
    dwgBuffer body(classes.data() + prefixBytes, classes.size() - prefixBytes);
    const auto maximum = body.getBitShort();
    const auto firstRc = body.getRawChar8();
    const auto secondRc = body.getRawChar8();
    const auto flag = body.getBit();
    const auto firstClass = body.getBitShort();
    t.expect(body.isGood() && maximum >= 500u && firstRc == 0u && secondRc == 0u
                 && flag == 1u && firstClass == 500u,
             std::string(label) + " physical CLASSES true bit and following class are aligned");
    t.expect(reader.readDwgClasses(),
             std::string(label) + " existing reader accepts the corrected physical section");
    t.expect(reader.decodedClassesDiagnostic(),
             std::string(label) + " decoded CLASSES warning retains values without a file offset");
}

class Ac1024LongClassWriter final : public dwgWriter24 {
public:
    using dwgWriter24::dwgWriter24;

    bool addClass(const DwgClassDefinition& definition) {
        return registerDwgClass(definition);
    }
};

void testAc1024PhysicalHighBitClassStringFooter(TestContext& t) {
    std::stringbuf output(std::ios::out | std::ios::binary);
    std::ofstream stream;
    static_cast<std::ostream&>(stream).rdbuf(&output);
    DRW_Header header;
    Ac1024LongClassWriter writer(&stream, &header);

    DwgClassDefinition definition;
    definition.m_classNum = 600;
    definition.m_proxyFlag = 0x401;
    definition.m_appName.assign(2048u, 'A');
    definition.m_className.assign(2048u, 'B');
    definition.m_recordName.assign(2048u, 'C');
    definition.m_entityFlagRaw = 0x1F3;
    const bool registered = writer.addClass(definition);
    const bool generated = registered && writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects()
        && writer.emitDeferredBlockControl() && writer.finalizeHeaderHandseed()
        && writer.writeDwgHandles() && writer.writeSecondHeader()
        && writer.finalize();
    t.expect(generated,
             "AC1024 high-bit CLASSES source generated in memory");
    if (!generated)
        return;

    const std::string raw = output.str();
    std::vector<std::uint8_t> bytes(raw.begin(), raw.end());
    ClassHeaderPhysicalProbe<dwgReader24> reader(bytes, DRW::AC1024);
    std::vector<std::uint8_t> classes;
    const bool decoded = reader.decode(classes) && classes.size() > 28u;
    t.expect(decoded, "AC1024 high-bit CLASSES section decoded");
    if (!decoded)
        return;

    dwgBuffer sectionHeader(classes.data(), classes.size());
    const bool headerPositioned = sectionHeader.setPosition(16u);
    const std::uint32_t classDataSize = sectionHeader.getRawLong32();
    const std::uint32_t classDataBits = sectionHeader.getRawLong32();
    std::uint64_t stringStartBit = 0u;
    std::uint64_t stringSizeBits = 0u;
    dwgBuffer sectionFooter(classes.data(), classes.size());
    const bool extendedFooter = headerPositioned && sectionHeader.isGood()
        && classDataSize != 0u
        && readDwgClassStringFooter(sectionFooter,
                                    static_cast<std::uint64_t>(classDataBits) + 159u,
                                    stringStartBit, stringSizeBits)
        && stringSizeBits > 0x7FFFu;
    t.expect(extendedFooter,
             "AC1024 physical CLASSES stream sets and decodes the high-size extension");

    const std::uint64_t footerEndBit =
        static_cast<std::uint64_t>(classDataBits) + 159u;
    dwgBuffer footerFlagProbe(classes.data(), classes.size());
    const bool footerFlagPositioned =
        footerFlagProbe.setPosition(footerEndBit >> 3);
    footerFlagProbe.setBitPos(static_cast<std::uint8_t>(footerEndBit & 7u));
    const bool footerFlag = footerFlagProbe.getBit() != 0u;
    t.expect(footerFlagPositioned && footerFlagProbe.isGood() && footerFlag,
             "AC1024 nonempty physical CLASSES stream sets its footer presence bit");

    const bool parsed = reader.readDwgClasses();
    t.expect(parsed, "AC1024 reader parses the complete high-bit CLASSES section");
    DRW_Class expectedClass;
    expectedClass.appName = definition.m_appName;
    expectedClass.className = definition.m_className;
    expectedClass.recName = definition.m_recordName;
    t.expect(parsed && reader.classStringsMatch(definition.m_classNum,
                                                 expectedClass),
             "AC1024 reader recovers all long class strings after the high-bit footer");
}

void testClassHeaderTrueFlags(TestContext& t) {
    testClassHeaderTrueFlag<dwgWriter18, dwgReader18>(t, DRW::AC1018, 20u, "AC1018");
    testClassHeaderTrueFlag<dwgWriter21, dwgReader21>(t, DRW::AC1021, 24u, "AC1021");
    testClassHeaderTrueFlag<dwgWriter24, dwgReader24>(t, DRW::AC1024, 24u, "AC1024");
    testClassHeaderTrueFlag<dwgWriter27, dwgReader27>(t, DRW::AC1027, 28u, "AC1027");
    testClassHeaderTrueFlag<dwgWriter32, dwgReader32>(t, DRW::AC1032, 28u, "AC1032");
}

void testR2007ClassStringFooter(TestContext& t) {
    testClassHeaderTrueFlags(t);
    testAc1024PhysicalHighBitClassStringFooter(t);
    // The AC1024 RTM class footer uses the high-bit extension when the UTF-16
    // string stream exceeds 0x7fff bits. Keep this vector local and synthetic:
    // it exercises the wire arithmetic without retaining a drawing fixture.
    constexpr std::uint64_t footerEndBit = 40800;
    constexpr std::uint64_t highSize = 1;
    constexpr std::uint64_t lowSize = 0x8001;
    constexpr std::uint64_t expectedSize = (highSize << 15) | 1;
    constexpr std::uint64_t expectedStart = footerEndBit - 32 - expectedSize;
    std::vector<std::uint8_t> bytes(5200, 0);
    bytes[footerEndBit / 8 - 4] = static_cast<std::uint8_t>(highSize);
    bytes[footerEndBit / 8 - 3] = 0;
    bytes[footerEndBit / 8 - 2] = static_cast<std::uint8_t>(lowSize & 0xff);
    bytes[footerEndBit / 8 - 1] = static_cast<std::uint8_t>(lowSize >> 8);
    bytes[footerEndBit / 8] = 0x80u;
    dwgBuffer buffer(bytes.data(), bytes.size());
    std::uint64_t start = 0;
    std::uint64_t size = 0;
    t.expect(readDwgClassStringFooter(buffer, footerEndBit, start, size),
             "AC1024 class footer accepts high-bit string-size extension");
    t.expect(start == expectedStart && size == expectedSize,
             "AC1024 class footer reconstructs extended string bounds");
    t.expect(buffer.getPosition() == expectedStart / 8
                 && buffer.getBitPos() == expectedStart % 8,
             "AC1024 class footer leaves cursor at string start");

    // The non-extended form is the same bit-relative calculation with only
    // the low size word. Keep this separate from the extension case so a
    // false high-bit read cannot pass by matching the extended vector.
    constexpr std::uint64_t shortFooterEndBit = 192;
    constexpr std::uint64_t shortStringSize = 37;
    constexpr std::uint64_t expectedShortStart =
        shortFooterEndBit - 16 - shortStringSize;
    dwgBufferW shortEncoded;
    for (std::uint64_t bit = 0; bit < shortFooterEndBit - 16; ++bit)
        shortEncoded.putBit(0);
    shortEncoded.putRawShort16(static_cast<std::uint16_t>(shortStringSize));
    shortEncoded.putBit(1);
    const std::vector<std::uint8_t> shortBytes = shortEncoded.data();
    dwgBuffer shortBuffer(shortBytes.data(), shortBytes.size());
    std::uint64_t shortStart = 0;
    std::uint64_t shortSize = 0;
    t.expect(readDwgClassStringFooter(shortBuffer, shortFooterEndBit,
                                      shortStart, shortSize)
                 && shortStart == expectedShortStart
                 && shortSize == shortStringSize
                 && shortBuffer.getPosition() == expectedShortStart / 8
                 && shortBuffer.getBitPos() == expectedShortStart % 8,
             "R2007 class footer decodes the unextended bit-sized string stream");

    std::vector<std::uint8_t> malformed(5200, 0);
    malformed[footerEndBit / 8 - 4] = 0xff;
    malformed[footerEndBit / 8 - 3] = 0xff;
    malformed[footerEndBit / 8 - 2] = 0xff;
    malformed[footerEndBit / 8 - 1] = 0xff;
    malformed[footerEndBit / 8] = 0x80u;
    dwgBuffer bad(malformed.data(), malformed.size());
    bad.setPosition(10);
    bad.setBitPos(3);
    constexpr std::uint64_t unchangedStart = 0x1234;
    constexpr std::uint64_t unchangedSize = 0x5678;
    start = unchangedStart;
    size = unchangedSize;
    t.expect(!readDwgClassStringFooter(bad, footerEndBit, start, size),
             "AC1024 class footer rejects an overlong string-size extension");
    t.expect(bad.getPosition() == 10 && bad.getBitPos() == 3
                 && start == unchangedStart && size == unchangedSize,
             "malformed class footer preserves the caller cursor and outputs");

    // A flagged low word at the end of the available buffer has no room for
    // its high-size word. Refusal must remain atomic for both cursor and
    // output values.
    dwgBufferW truncatedEncoded;
    for (std::uint64_t bit = 0; bit < 15; ++bit)
        truncatedEncoded.putBit(0);
    truncatedEncoded.putRawShort16(0x8001);
    truncatedEncoded.putBit(1);
    const std::vector<std::uint8_t> truncatedBytes = truncatedEncoded.data();
    dwgBuffer truncated(truncatedBytes.data(), truncatedBytes.size());
    truncated.setPosition(1);
    truncated.setBitPos(2);
    start = unchangedStart;
    size = unchangedSize;
    t.expect(!readDwgClassStringFooter(truncated, 31, start, size)
                 && truncated.getPosition() == 1
                 && truncated.getBitPos() == 2
                 && start == unchangedStart && size == unchangedSize,
             "truncated extended class footer refuses atomically");

    std::uint64_t outOfRangeStart = unchangedStart;
    std::uint64_t outOfRangeSize = unchangedSize;
    dwgBuffer outOfRange(shortBytes.data(), shortBytes.size());
    outOfRange.setPosition(2);
    outOfRange.setBitPos(5);
    const bool rejectedOutOfRange = !readDwgClassStringFooter(
        outOfRange, static_cast<std::uint64_t>(shortBytes.size()) * 8,
        outOfRangeStart, outOfRangeSize);
    t.expect(rejectedOutOfRange && outOfRange.getPosition() == 2
                 && outOfRange.getBitPos() == 5
                 && outOfRangeStart == unchangedStart
                 && outOfRangeSize == unchangedSize,
             "out-of-range class footer preserves the caller cursor and outputs");

    // The footer offsets are bit positions, not byte indexes. Exercise every
    // possible trailing bit offset so the high-size word, low-size word, and
    // terminal bit remain correctly framed when the class-data end is not
    // byte-aligned.
    for (std::uint64_t bitOffset = 1; bitOffset < 8; ++bitOffset) {
        const std::uint64_t unalignedFooterEndBit = footerEndBit + bitOffset;
        dwgBufferW encoded;
        for (std::uint64_t bit = 0; bit < unalignedFooterEndBit - 32; ++bit)
            encoded.putBit(0);
        encoded.putRawShort16(static_cast<std::uint16_t>(highSize));
        encoded.putRawShort16(static_cast<std::uint16_t>(lowSize));
        encoded.putBit(1);
        const std::vector<std::uint8_t> unalignedBytes = encoded.data();

        dwgBuffer unaligned(unalignedBytes.data(), unalignedBytes.size());
        std::uint64_t unalignedStart = 0;
        std::uint64_t unalignedSize = 0;
        const std::uint64_t expectedUnalignedStart =
            unalignedFooterEndBit - 32 - expectedSize;
        const bool parsed = readDwgClassStringFooter(
            unaligned, unalignedFooterEndBit, unalignedStart, unalignedSize);
        t.expect(parsed && unalignedStart == expectedUnalignedStart
                     && unalignedSize == expectedSize
                     && unaligned.getPosition() == expectedUnalignedStart / 8
                     && unaligned.getBitPos() == expectedUnalignedStart % 8,
                 "AC1024 class footer preserves extended bounds at bit offset "
                     + std::to_string(bitOffset));
    }
}

void testAcDbPlaceholderClassDispatch(TestContext& t) {
    const auto parseClass = [](const std::string& recordName,
                               const std::string& className,
                               DRW_Class& result) {
        constexpr DRW::Version version = DRW::AC1015;
        dwgBufferW data;
        dwgBufferW strings;
        data.putBitShort(501u); // File-local class ordinal from the DWG.
        data.putBitShort(0u);   // Proxy capabilities.
        strings.putVariableText(version, "test-app");
        strings.putVariableText(version, className);
        strings.putVariableText(version, recordName);
        data.putBit(false); // was-a-proxy flag.
        data.putBitShort(0x1F3u); // OBJECT class.
        const auto dataBytes = data.data();
        const auto stringBytes = strings.data();
        dwgBuffer dataInput(dataBytes.data(), dataBytes.size());
        dwgBuffer stringInput(stringBytes.data(), stringBytes.size());
        return result.parseDwg(version, &dataInput, &stringInput)
            && dataInput.isGood() && stringInput.isGood();
    };

    DRW_Class placeholder;
    const bool parsedPlaceholder = parseClass(
        "ACDBPLACEHOLDER", "AcDbPlaceHolder", placeholder);
    t.expect(parsedPlaceholder && placeholder.classNum == 501u
                 && placeholder.dwgType == dwgObjType::ACDBPLACEHOLDER,
             "the built-in AcDbPlaceHolder class resolves to fixed DWG type 80 without using its file-local ordinal");

    DRW_Class unrelated;
    const bool parsedUnrelated = parseClass(
        "ACDBPLACEHOLDER", "AcDbUnrelated", unrelated);
    t.expect(parsedUnrelated && unrelated.dwgType == 0,
             "a mismatched C++ class name does not receive the placeholder parser");
}

class TemplateProbe final : public dwgReader15 {
public:
    explicit TemplateProbe(DRW::Version target, dwgRW* parent = nullptr)
        : dwgReader15(nullptr, parent) { version = target; }
    void setTemplateByteCodePage(const std::string& codePage) {
        decoder.setByteCodePage(codePage);
        m_sourceCodePage.recognized = true;
    }
    using dwgReader::decodeDwgTemplate;
    using dwgReader::missingDwgTemplate;
    const std::vector<DwgIntegrityDiagnostic>& diagnostics() const {
        return m_integrityDiagnostics;
    }
};

void testTemplateFields(TestContext& t) {
    for (auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                          DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (std::uint8_t value : {0, 1}) {
            const std::array<std::uint8_t, 6> padded{{0, 0, value, 0, 0x7f, 0x6a}};
            std::uint16_t measurement = 99;
            t.expect(dwgTemplate::decode(padded.data(), 4, version, measurement)
                         == dwgTemplate::DecodeResult::Valid
                         && measurement == value,
                     "Template consumes logical bytes, not page padding");
            t.expect(dwgTemplate::decode(padded.data(), padded.size(), version,
                                         measurement)
                         == dwgTemplate::DecodeResult::Malformed,
                     "Template does not scan trailing page bytes for a value");
            if (version >= DRW::AC1021) {
                const std::array<std::uint8_t, 5> canonicalNul{{1, 0, 0, value, 0}};
                t.expect(dwgTemplate::decode(canonicalNul.data(), canonicalNul.size(),
                                             version, measurement)
                             == dwgTemplate::DecodeResult::Valid
                             && measurement == value,
                         "modern canonical one-byte NUL description uses ODA byte count");
                const std::array<std::uint8_t, 6> oldEmpty{{1, 0, 0, 0, value, 0}};
                t.expect(dwgTemplate::decode(oldEmpty.data(), oldEmpty.size(),
                                             version, measurement)
                             == dwgTemplate::DecodeResult::Valid
                             && measurement == value,
                         "modern one-unit UTF16 NUL Template remains compatible");
            }
        }
        TemplateProbe missing(version);
        t.expect(missing.missingDwgTemplate(), "missing Template remains compatible");
        t.expect(version < DRW::AC1018 ? missing.diagnostics().empty()
                     : missing.diagnostics().size() == 1
                         && missing.diagnostics()[0].kind
                             == DwgIntegrityCheckKind::TemplateMissing
                         && missing.diagnostics()[0].severity
                             == DwgIntegritySeverity::Warning,
                 "mandatory modern Template absence has a bounded named warning");
        std::vector<std::uint8_t> maximumDescription(0x7fffu + 4u, 'A');
        maximumDescription[0] = 0xff;
        maximumDescription[1] = 0x7f;
        maximumDescription[maximumDescription.size() - 2] = 1;
        maximumDescription.back() = 0;
        std::uint16_t maximumMeasurement = 99;
        t.expect(dwgTemplate::decode(maximumDescription.data(),
                                     maximumDescription.size(), version,
                                     maximumMeasurement)
                     == dwgTemplate::DecodeResult::DescriptionPresent
                     && maximumMeasurement == 1,
                 "Template accepts and bounds the largest signed byte-count description");
    }
    for (const std::vector<std::uint8_t>& bytes : {
             std::vector<std::uint8_t>{}, {0, 0}, {0, 0, 1}, {0, 0, 2, 0},
             {0xff, 0xff, 0, 0}, {0, 0x80, 0, 0},
             {4, 0, 'A', 0, 1, 0}, {1, 0, 0, 0, 1}, {1, 0, 0, 0, 2, 0}}) {
        TemplateProbe reader(DRW::AC1024);
        DRW_Header header;
        t.expect(!reader.decodeDwgTemplate(header, bytes.data(), bytes.size(), 5)
                     && header.vars.empty()
                     && reader.diagnostics().back().kind
                         == DwgIntegrityCheckKind::TemplateMalformed,
                 "malformed Template publishes no partial header variable");
    }
    const std::array<std::uint8_t, 7> legacyDescription{{3, 0, 'A', 'B', 'C', 1, 0}};
    std::uint16_t measurement = 99;
    for (auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                          DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        measurement = 99;
        t.expect(dwgTemplate::decode(legacyDescription.data(), legacyDescription.size(),
                                     version, measurement)
                     == dwgTemplate::DecodeResult::DescriptionPresent
                     && measurement == 1,
                 "all versions use the specified Template description byte count and retain measurement");
    }
    TemplateProbe modern(DRW::AC1024);
    DRW_Header header;
    const std::array<std::uint8_t, 6> describedModern{{2, 0, 'A', 'B', 1, 0}};
    t.expect(modern.decodeDwgTemplate(header, describedModern.data(),
                                      describedModern.size(), 5)
                 && header.vars.count("MEASUREMENT") == 1
                 && header.vars.at("MEASUREMENT")->i_val() == 1
                 && modern.diagnostics().back().kind
                     == DwgIntegrityCheckKind::TemplateDescriptionUnsupported
                 && modern.diagnostics().back().severity
                     == DwgIntegritySeverity::Warning,
             "well-framed modern description warns while independently publishing measurement");
    TemplateProbe modernTu16(DRW::AC1024);
    DRW_Header unknownDescriptionHeader;
    const std::array<std::uint8_t, 8> modernTu16Description{{
        2, 0, 'A', 0, 'B', 0, 1, 0}};
    t.expect(modernTu16.decodeDwgTemplate(
                 unknownDescriptionHeader, modernTu16Description.data(),
                 modernTu16Description.size(), 5)
                 && unknownDescriptionHeader.vars.empty()
                 && modernTu16.diagnostics().back().kind
                     == DwgIntegrityCheckKind::TemplateDescriptionUnsupported
                 && modernTu16.diagnostics().back().severity
                     == DwgIntegritySeverity::Warning,
             "modern TU16-shaped description stays tolerant without guessing measurement");
}

class TemplateSink final : public dx_iface {
public:
    TemplateSink() { cData = &data; currentBlock = data.mBlock; }
    void addHeader(const DRW_Header* header) override {
        ++headers;
        for (const auto& field : header->vars) {
            if (field.first == "MEASUREMENT") measurement = field.second->i_val();
            if (field.first == "INSUNITS") units = field.second->i_val();
        }
    }
    void addLine(const DRW_Line& line) override {
        if (line.basePoint.x == 11 && line.secPoint.z == 29) ++lines;
    }
    void addDwgTemplateDescription(const std::string& description) override {
        ++templateDescriptionCount;
        templateDescription = description;
    }
    dx_data data;
    int headers = 0, measurement = -9, units = -9, lines = 0;
    int templateDescriptionCount = 0;
    std::string templateDescription;
};

void testTemplateDescriptionCallback(TestContext& t) {
    dwgRW parent("template-description-callback.dwg");
    TemplateSink sink;
    DwgTemplateTestAccess::setInterface(parent, &sink);
    TemplateProbe reader(DRW::AC1018, &parent);
    reader.setTemplateByteCodePage("ANSI_1252");
    const std::array<std::uint8_t, 9> description{{
        5, 0, 'c', 'a', 'f', 0xe9, 0, 1, 0}};
    DRW_Header header;
    t.expect(reader.decodeDwgTemplate(header, description.data(),
                                      description.size(), 5)
                 && header.vars.count("MEASUREMENT") == 1
                 && header.vars.at("MEASUREMENT")->i_val() == 1
                 && sink.templateDescriptionCount == 1
                 && sink.templateDescription == "caf\xc3\xa9"
                 && reader.diagnostics().size() == 1
                 && reader.diagnostics().back().kind
                     == DwgIntegrityCheckKind::TemplateDescriptionUnsupported,
             "ODA byte-count Template description decodes by source codepage and reaches the optional DWG callback");
    TemplateProbe unknownCodePage(DRW::AC1018, &parent);
    DRW_Header unknownCodePageHeader;
    t.expect(unknownCodePage.decodeDwgTemplate(
                 unknownCodePageHeader, description.data(),
                 description.size(), 5)
                 && unknownCodePageHeader.vars.count("MEASUREMENT") == 1
                 && sink.templateDescriptionCount == 1,
             "non-ASCII Template bytes with an unrecognized source codepage remain readable without publishing mojibake");
}

template<class Writer>
void testTemplatePublication(TestContext& t, dwgRW& reader, int measurement) {
    std::stringbuf bytes(std::ios::out | std::ios::binary);
    std::ofstream output;
    static_cast<std::ostream&>(output).rdbuf(&bytes);
    DRW_Header header;
    header.addInt("$MEASUREMENT", measurement, 70);
    const int units = measurement == 0 ? 4 : 1;
    header.addInt("$INSUNITS", units, 70);
    Writer writer(&output, &header);
    DRW_Line line;
    line.basePoint = {11, 13, 17}; line.secPoint = {19, 23, 29};
    const bool written = writer.prepareDwgClassManifest()
        && writer.writeFileHeaderStub() && writer.writeDwgHeader()
        && writer.writeDwgClasses() && writer.writeDwgObjects()
        && writer.encodeEntity(&line) && writer.emitDeferredBlockControl()
        && writer.finalizeHeaderHandseed() && writer.writeDwgHandles()
        && writer.writeSecondHeader() && writer.finalize();
    t.expect(written, "Template six-target memory writer completes");
    if (!written) return;
    const auto encoded = bytes.str();
    std::vector<std::uint8_t> source(encoded.begin(), encoded.end());
    const auto before = source;
    TemplateSink sink;
    t.expect(reader.readBuffer(source.data(), source.size(), &sink, false)
                 && sink.headers == 1 && sink.measurement == measurement
                 && sink.units == units && sink.lines == 1 && source == before,
             "one public header publishes Template measurement independent of units");
    if (std::is_same<Writer, dwgWriter15>::value) {
        // The Template locator is record4 in this locally generated file.
        std::size_t at = 0;
        for (unsigned i = 0; i < source[21]; ++i) {
            const std::size_t record = 25 + 9u * i;
            if (source[record] != 4) continue;
            at = static_cast<std::size_t>(source[record + 1])
                | static_cast<std::size_t>(source[record + 2]) << 8
                | static_cast<std::size_t>(source[record + 3]) << 16
                | static_cast<std::size_t>(source[record + 4]) << 24;
        }
        t.expect(at != 0 && at + 4 <= source.size(), "legacy Template locator is present");
        if (at != 0 && at + 4 <= source.size()) {
            source[at + 2] = 2;
            TemplateSink invalid;
            t.expect(!reader.readBuffer(source.data(), source.size(), &invalid, false)
                         && reader.getError() == DRW::BAD_READ_HEADER
                         && invalid.headers == 0 && invalid.lines == 0,
                     "invalid Template fails Header before public callback");
            TemplateSink retry;
            t.expect(reader.readBuffer(before.data(), before.size(), &retry, false)
                         && retry.measurement == measurement && retry.headers == 1,
                     "same public reader recovers without stale Template state");
            source = before;
            const unsigned count = source[21];
            for (unsigned i = 0; i < count; ++i) {
                const std::size_t record = 25 + 9u * i;
                if (source[record] == 4)
                    std::fill(source.begin() + record + 1,
                              source.begin() + record + 9, 0);
            }
            const std::size_t crcOffset = 25 + 9u * count;
            dwgBuffer crcBuffer(source.data(), source.size());
            const std::uint16_t seeds[] = {0, 0, 0, 0xa598, 0x8101, 0x3cc4, 0x8461};
            const auto crc = static_cast<std::uint16_t>(
                crcBuffer.crc8(0, 0, static_cast<std::int32_t>(crcOffset))
                ^ seeds[count]);
            source[crcOffset] = static_cast<std::uint8_t>(crc);
            source[crcOffset + 1] = static_cast<std::uint8_t>(crc >> 8);
            TemplateSink absent;
            t.expect(reader.readBuffer(source.data(), source.size(), &absent, false)
                         && absent.headers == 1 && absent.measurement == -9,
                     "absent optional legacy Template cannot reuse prior measurement");
        }
    }
}

void testTemplateFilePublication(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-template-" + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(directory)) {
        t.expect(false, "Template test scratch directory creation");
        return;
    }
    const auto path = directory / "destination.dwg";
    for (auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                          DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (int value : {-1, 2, (std::numeric_limits<int>::max)()}) {
            { std::ofstream existing(path, std::ios::binary); existing << "sentinel"; }
            TemplateSink source;
            source.data.headerC.addInt("$MEASUREMENT", value, 70);
            dwgRW writer(path.string().c_str());
            t.expect(!writer.write(&source, version, true)
                         && source.data.headerC.vars.at("$MEASUREMENT")->i_val() == value,
                     "invalid explicit measurement does not mutate caller header");
            std::ifstream unchanged(path, std::ios::binary);
            const std::string preserved((std::istreambuf_iterator<char>(unchanged)),
                                         std::istreambuf_iterator<char>());
            t.expect(preserved == "sentinel", "invalid Template preserves destination file");
            unchanged.close();
            source.data.headerC.addInt("$MEASUREMENT", 1, 70);
            t.expect(writer.write(&source, version, true),
                     "corrected public writer retries and publishes");
            TemplateSink result;
            dwgRW reader(path.string().c_str());
            t.expect(reader.read(&result, false) && result.headers == 1
                         && result.measurement == 1,
                     "file reader publishes corrected Template measurement");
        }
    }
    std::filesystem::remove(path);
    std::filesystem::remove(directory);
}

void testTemplatePublicMatrix(TestContext& t) {
    dwgRW reader("");
    for (int measurement : {0, 1}) {
        testTemplatePublication<dwgWriter15>(t, reader, measurement);
        testTemplatePublication<dwgWriter18>(t, reader, measurement);
        testTemplatePublication<dwgWriter21>(t, reader, measurement);
        testTemplatePublication<dwgWriter24>(t, reader, measurement);
        testTemplatePublication<dwgWriter27>(t, reader, measurement);
        testTemplatePublication<dwgWriter32>(t, reader, measurement);
    }
}
}
