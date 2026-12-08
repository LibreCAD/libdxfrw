namespace {
std::string dimensionVariableControl(bool binary, bool legacy) {
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion(legacy ? "AC1014" : "AC1015", true);
    const auto string = [&writer](int code, const char* value) {
        writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        writer->writeInt16(code, value);
    };
    const auto number = [&writer](int code, double value) {
        writer->writeDouble(code, value);
    };
    string(0, "SECTION"); string(2, "HEADER");
    string(9, "$ACADVER"); string(1, legacy ? "AC1014" : "AC1015");
    if (legacy) {
        string(9, "$DIMUNIT"); integer(70, 6);
        string(9, "$DIMFIT"); integer(70, 4);
    } else {
        // Deliberately conflicting obsolete tags verify that explicit modern
        // fields win when both representations are present.
        string(9, "$DIMUNIT"); integer(70, 1);
        string(9, "$DIMFIT"); integer(70, 0);
        string(9, "$DIMLUNIT"); integer(70, 4);
        string(9, "$DIMFRAC"); integer(70, 2);
        string(9, "$DIMATFIT"); integer(70, 3);
        string(9, "$DIMTMOVE"); integer(70, 1);
    }
    string(0, "ENDSEC");
    string(0, "SECTION"); string(2, "TABLES");
    string(0, "TABLE"); string(2, "DIMSTYLE"); integer(70, 1);
    string(0, "DIMSTYLE"); string(105, "A");
    string(2, "UPGRADE_CONTROL"); integer(70, 0);
    if (legacy) {
        integer(270, 6); integer(287, 4);
    } else {
        integer(270, 1); integer(287, 0);
        integer(276, 2); integer(277, 4);
        integer(279, 1); integer(289, 3);
    }
    string(0, "ENDTAB"); string(0, "ENDSEC");
    string(0, "SECTION"); string(2, "ENTITIES");
    string(0, "LINE"); string(5, "B"); string(8, "0");
    number(10, 1.0); number(20, 2.0); number(30, 3.0);
    number(11, 4.0); number(21, 5.0); number(31, 6.0);
    string(0, "ENDSEC"); string(0, "EOF");
    return bytes.str();
}

bool headerStringIs(const DRW_Header& header, const char* key,
                    const std::string& expected) {
    const auto found = header.vars.find(key);
    return found != header.vars.end() && found->second != nullptr
        && found->second->type() == DRW_Variant::STRING
        && *found->second->content.s == expected;
}

bool headerIntIs(const DRW_Header& header, const char* key, int expected) {
    const auto found = header.vars.find(key);
    return found != header.vars.end() && found->second != nullptr
        && found->second->type() == DRW_Variant::INTEGER
        && found->second->content.i == expected;
}

bool readHeaderOrderFile(const std::string& bytes, HeaderOrderCapture& capture,
                         std::size_t retainedByteBudget) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-header-order-" + std::to_string(nonce) + ".dxf");
    { std::ofstream output(path, std::ios::binary); output << bytes; }
    dxfRW reader(path.string().c_str());
    if (retainedByteBudget != (std::numeric_limits<std::size_t>::max)())
        reader.setDxfReadRetainedByteBudget(retainedByteBudget);
    const bool read = reader.read(&capture, false);
    std::error_code error;
    std::filesystem::remove(path, error);
    return read;
}

bool readDxfClassesWireSnapshot(
        const std::filesystem::path& path, bool binary,
        std::vector<std::pair<int, std::string>>& tags) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
        std::array<char, 22> actual{};
        stream.read(actual.data(), static_cast<std::streamsize>(actual.size()));
        if (!stream || !std::equal(actual.begin(), actual.end(), signature))
            return false;
        reader = std::make_unique<dxfReaderBinary>(&stream);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&stream);
    }

    bool expectSectionName = false;
    bool inClasses = false;
    bool foundClasses = false;
    bool endedClasses = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string record = reader->getString();
            if (record == "SECTION") {
                expectSectionName = true;
                continue;
            }
            if (inClasses) {
                if (record == "ENDSEC") {
                    endedClasses = true;
                    break;
                }
                if (record == "CLASS")
                    tags.emplace_back(0, record);
            }
            if (record == "EOF")
                break;
            continue;
        }
        if (expectSectionName && code == 2) {
            expectSectionName = false;
            inClasses = reader->getString() == "CLASSES";
            foundClasses = foundClasses || inClasses;
            continue;
        }
        if (!inClasses)
            continue;

        if (code == 90 || code == 91 || code == 280 || code == 281)
            tags.emplace_back(code, std::to_string(reader->getInt32()));
        else
            tags.emplace_back(code, reader->getUtf8String());
    }
    return foundClasses && endedClasses;
}

void testClassesWireCensus(TestContext& t) {
    class ClassShapeReader final : public dx_iface {
    public:
        bool wantsDxfClassSource() const noexcept override { return true; }
        bool wantsDxfClassShape() const noexcept override { return true; }
        void addDxfClassSource(const DRW_Class&, bool known) noexcept override {
            if (sourceCount < sourceKnown.size()) sourceKnown[sourceCount] = known;
            ++sourceCount;
        }
        void addDxfClassShape(const DRW_Class&, bool known, InstanceCountShape shape) noexcept override {
            if (shapeCount < shapeKnown.size()) {
                shapeKnown[shapeCount] = known;
                shapes[shapeCount] = shape;
            }
            ++shapeCount;
        }
        std::array<bool, 9> sourceKnown{};
        std::array<bool, 9> shapeKnown{};
        std::array<InstanceCountShape, 9> shapes{};
        std::size_t sourceCount{0}, shapeCount{0};
    };
    struct Profile {
        DRW::Version version;
        bool binary;
        const char* name;
    };
    const std::array<Profile, 8> profiles{{
        {DRW::AC1014, false, "AC1014 ASCII"},
        {DRW::AC1014, true, "AC1014 binary"},
        {DRW::AC1015, false, "AC1015 ASCII"},
        {DRW::AC1015, true, "AC1015 binary"},
        {DRW::AC1018, false, "AC1018 ASCII"},
        {DRW::AC1018, true, "AC1018 binary"},
        {DRW::AC1024, false, "AC1024 ASCII"},
        {DRW::AC1024, true, "AC1024 binary"}
    }};
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const Profile& profile : profiles) {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-classes-wire-census-" + std::to_string(nonce)
               + (profile.binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{path};

        DRW_Class definition;
        definition.recName = "ACME_OBJECT";
        definition.className = "AcDbAcmeObject";
        definition.appName = "libdxfrw-test";
        definition.proxyFlag = 0x37F;
        definition.instanceCount = 0;
        definition.wasaProxyFlag = 0;
        definition.entityFlag = 0;
        dx_data data;
        data.dxfClasses.push_back(definition);
        dx_iface interface_;
        const bool exported = interface_.fileExport(
            path.string(), profile.version, profile.binary, &data, false);
        std::vector<std::pair<int, std::string>> tags;
        const bool scanned = exported
            && readDxfClassesWireSnapshot(path, profile.binary, tags);

        std::vector<std::pair<int, std::string>> expected{
            {0, "CLASS"}, {1, "ACME_OBJECT"}, {2, "AcDbAcmeObject"},
            {3, "libdxfrw-test"}, {90, "895"}
        };
        if (profile.version > DRW::AC1015)
            expected.emplace_back(91, "0");
        expected.emplace_back(280, "0");
        expected.emplace_back(281, "0");
        // R2000+ output also owns the default plot-style dictionary and its
        // placeholder. Their CLASS rows are emitted after the caller class.
        if (profile.version >= DRW::AC1015) {
            for (const auto& entry : {std::pair<const char*, const char*>{
                    "ACDBDICTIONARYWDFLT", "AcDbDictionaryWithDefault"},
                    {"ACDBPLACEHOLDER", "AcDbPlaceHolder"}}) {
                expected.emplace_back(0, "CLASS");
                expected.emplace_back(1, entry.first);
                expected.emplace_back(2, entry.second);
                expected.emplace_back(3, "ObjectDBX Classes");
                expected.emplace_back(90, "0");
                if (profile.version > DRW::AC1015)
                    expected.emplace_back(91, "1");
                expected.emplace_back(280, "0");
                expected.emplace_back(281, "0");
            }
        }
        t.expect(scanned && tags == expected,
                 (std::string(profile.name)
                  + " emits the exact ordered CLASSES group sequence")
                     .c_str());

        if (profile.version == DRW::AC1015 || profile.version == DRW::AC1018) {
            data.dxfClasses.clear();
            for (unsigned i = 0; i < 7; ++i) {
                definition.recName = "ACME_OBJECT_" + std::to_string(i);
                definition.className = "AcDbAcmeObject" + std::to_string(i);
                data.dxfClasses.push_back(definition);
            }
            const bool manyExported = interface_.fileExport(
                path.string(), profile.version, profile.binary, &data, false);
            dx_data parsed;
            ClassShapeReader observer;
            const bool imported = manyExported && observer.fileImport(path.string(), &parsed, false);
            const auto expectedShape = profile.version == DRW::AC1015
                ? DRW_DxfClassShapeHandler::InstanceCountShape::Absent
                : DRW_DxfClassShapeHandler::InstanceCountShape::Present;
            bool observed = imported && observer.sourceCount == 9 && observer.shapeCount == 9;
            for (std::size_t i = 0; i < 8; ++i)
                observed = observed && observer.sourceKnown[i] && observer.shapeKnown[i]
                    && observer.shapes[i] == expectedShape;
            observed = observed && !observer.sourceKnown[8] && !observer.shapeKnown[8]
                && observer.shapes[8] == DRW_DxfClassShapeHandler::InstanceCountShape::Unavailable;
            t.expect(observed, (std::string(profile.name)
                + " observes eight CLASS shapes and marks the ninth unavailable").c_str());
        }
    }
    const auto unknownPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-class-unknown-shape-" + std::to_string(nonce) + ".dxf");
    {
        std::ofstream out(unknownPath);
        out << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n0\nENDSEC\n"
            << "0\nSECTION\n2\nCLASSES\n";
        for (unsigned i = 0; i < 5; ++i) {
            out << "0\nCLASS\n1\nROW" << i << "\n2\nClass" << i
                << "\n3\nObjectDBX Classes\n90\n0\n280\n0\n281\n0\n";
            if (i == 3) out << "100\nUnknownClassField\n";
        }
        out << "0\nENDSEC\n0\nEOF\n";
    }
    dx_data unknownData;
    ClassShapeReader unknownReader;
    const bool unknownImported = unknownReader.fileImport(unknownPath.string(), &unknownData, false);
    std::error_code removeError;
    std::filesystem::remove(unknownPath, removeError);
    t.expect(unknownImported && unknownReader.sourceCount == 5 && unknownReader.shapeCount == 5
             && !unknownReader.sourceKnown[3] && !unknownReader.shapeKnown[3]
             && unknownReader.sourceKnown[4] && unknownReader.shapeKnown[4]
             && unknownReader.shapes[3] == DRW_DxfClassShapeHandler::InstanceCountShape::Absent,
             "unknown group in fourth CLASS does not taint the fifth source shape");
}

void testDimstyleSubclassWireCensus(TestContext& t) {
    class DimstyleCensusInterface final : public dx_iface {
    public:
        void writeDimstyles() override {
            ++calls;
            for (std::size_t index = 0; index < callerRows.size(); ++index) {
                DRW_Dimstyle style;
                style.name = callerRows[index];
                style.dimtol = static_cast<int>(21u + index);
                style.dimtxsty = "Standard";
                results.push_back(dxfW->writeDimstyle(&style));
            }
        }

        std::vector<std::string> callerRows;
        std::vector<bool> results;
        int calls {0};
    };

    struct Profile {
        DRW::Version version;
        bool binary;
        const char* name;
    };
    const std::array<Profile, 6> profiles{{
        {DRW::AC1018, false, "AC1018 ASCII"},
        {DRW::AC1018, true, "AC1018 binary"},
        {DRW::AC1021, false, "AC1021 ASCII"},
        {DRW::AC1021, true, "AC1021 binary"},
        {DRW::AC1024, false, "AC1024 ASCII"},
        {DRW::AC1024, true, "AC1024 binary"}
    }};
    const std::array<std::vector<std::string>, 4> callerRows{{
        {}, {"CENSUS_A"}, {"CENSUS_A", "CENSUS_B"},
        {"CENSUS_A", "Standard"}
    }};
    const auto valuesFor = [](
            const std::vector<std::pair<int, std::string>>& tags, int code) {
        std::vector<std::string> values;
        for (const auto& tag : tags) {
            if (tag.first == code)
                values.push_back(tag.second);
        }
        return values;
    };

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const Profile& profile : profiles) {
        for (std::size_t count = 0; count < callerRows.size(); ++count) {
            const std::filesystem::path path =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-dimstyle-tag-census-" + std::to_string(nonce)
                   + "-" + std::to_string(count) + "-"
                   + (profile.binary ? "binary" : "ascii") + ".dxf");
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    std::error_code error;
                    std::filesystem::remove(path, error);
                }
            } cleanup{path};

            dx_data data;
            DimstyleCensusInterface interface_;
            interface_.callerRows = callerRows[count];
            const bool exported = interface_.fileExport(
                path.string(), profile.version, profile.binary, &data, false);
            DxfTableSnapshot dimstyles;
            DxfTableSnapshot textstyles;
            const bool parsed = exported
                && readDxfTableSnapshot(path, profile.binary, "DIMSTYLE",
                                        dimstyles)
                && readDxfTableSnapshot(path, profile.binary, "STYLE",
                                        textstyles);
            const std::string caseLabel = std::string(profile.name) + " "
                + std::to_string(count) + " caller DIMSTYLE rows";
            std::vector<std::string> expectedRows = callerRows[count];
            if (std::find(expectedRows.begin(), expectedRows.end(), "Standard")
                == expectedRows.end())
                expectedRows.push_back("Standard");
            t.expect(parsed && interface_.calls == 1
                         && std::all_of(interface_.results.begin(),
                                        interface_.results.end(),
                                        [](bool result) { return result; }),
                     (caseLabel + " writes once and can be scanned from wire")
                         .c_str());
            if (!parsed)
                continue;

            const std::vector<int> headerCodes = [&dimstyles]() {
                std::vector<int> result;
                for (const auto& tag : dimstyles.headerTags)
                    result.push_back(tag.first);
                return result;
            }();
            const auto headerSubclasses = valuesFor(dimstyles.headerTags, 100);
            std::vector<int> expectedHeaderCodes{2, 5, 330, 100, 70, 100, 71};
            if (profile.version == DRW::AC1024)
                expectedHeaderCodes.insert(expectedHeaderCodes.end(),
                                           expectedRows.size(), 340);
            const std::vector<std::string> expectedHeaderPointers =
                profile.version == DRW::AC1024
                    ? dimstyles.rowHandles : std::vector<std::string>{};
            t.expect(headerCodes == expectedHeaderCodes
                         && valuesFor(dimstyles.headerTags, 2)
                                == std::vector<std::string>{"DIMSTYLE"}
                         && valuesFor(dimstyles.headerTags, 70)
                                == std::vector<std::string>{
                                    std::to_string(expectedRows.size())}
                         && headerSubclasses
                                == std::vector<std::string>{
                                    "AcDbSymbolTable", "AcDbDimStyleTable"}
                         && valuesFor(dimstyles.headerTags, 71)
                                == std::vector<std::string>{
                                    profile.version == DRW::AC1024
                                        ? std::to_string(expectedRows.size())
                                        : "1"}
                         && valuesFor(dimstyles.headerTags, 340)
                                == expectedHeaderPointers,
                     (caseLabel + " emits versioned table subclass count and "
                      "AC1024 row-handle references in header order")
                         .c_str());
            t.expect(dimstyles.ended
                         && dimstyles.nextTableName == "BLOCK_RECORD"
                         && dimstyles.rowKinds.size() == expectedRows.size()
                         && dimstyles.rowNames == expectedRows
                         && dimstyles.rowHandles.size() == expectedRows.size()
                         && dimstyles.rowTags.size() == expectedRows.size(),
                     (caseLabel + " preserves callback order and Standard")
                         .c_str());
            if (dimstyles.rowTags.size() != expectedRows.size())
                continue;

            const auto standard = std::find(textstyles.rowNames.begin(),
                                            textstyles.rowNames.end(),
                                            "Standard");
            const std::size_t standardIndex = standard
                == textstyles.rowNames.end()
                ? textstyles.rowNames.size()
                : static_cast<std::size_t>(standard
                                               - textstyles.rowNames.begin());
            const bool hasStandardHandle = standardIndex
                    < textstyles.rowHandles.size()
                && !textstyles.rowHandles[standardIndex].empty();
            t.expect(hasStandardHandle,
                     (caseLabel + " has an emitted Standard STYLE handle")
                         .c_str());

            std::set<std::string> uniqueHandles;
            for (std::size_t row = 0; row < dimstyles.rowTags.size(); ++row) {
                const auto& tags = dimstyles.rowTags[row];
                const auto subclasses = valuesFor(tags, 100);
                const auto identityHandles = valuesFor(tags, 105);
                const auto tolerances = valuesFor(tags, 71);
                const auto textStyleHandles = valuesFor(tags, 340);
                const std::string& name = dimstyles.rowNames[row];
                const bool custom = name == "CENSUS_A" || name == "CENSUS_B";
                const auto callerStyle = std::find(callerRows[count].begin(),
                                                   callerRows[count].end(),
                                                   name);
                const std::string expectedTolerance =
                    callerStyle == callerRows[count].end()
                        ? "0"
                        : std::to_string(
                            21u + static_cast<std::size_t>(
                                      callerStyle - callerRows[count].begin()));
                bool valid = dimstyles.rowHandles[row].size() != 0
                    && uniqueHandles.insert(dimstyles.rowHandles[row]).second
                    && identityHandles == std::vector<std::string>{
                        dimstyles.rowHandles[row]}
                    && subclasses == std::vector<std::string>{
                        "AcDbSymbolTableRecord", "AcDbDimStyleTableRecord"}
                    && tolerances == std::vector<std::string>{expectedTolerance};
                if (custom) {
                    valid = valid && hasStandardHandle
                        && textStyleHandles
                            == std::vector<std::string>{
                                textstyles.rowHandles[standardIndex]};
                }
                t.expect(valid,
                         (caseLabel + " keeps record subclass, handle, 71 "
                          "DIMTOL and 340 STYLE reference in its own scope")
                             .c_str());
            }
        }
    }

    class DimstyleRetryInterface final : public dx_iface {
    public:
        void writeDimstyles() override {
            ++calls;
            DRW_Dimstyle first;
            first.name = "RETRY_A";
            results.push_back(dxfW->writeDimstyle(&first));
            if (failLate) {
                DRW_Dimstyle rejected;
                rejected.name = "RETRY_REJECTED";
                rejected.dimfxlon = 2;
                results.push_back(dxfW->writeDimstyle(&rejected));
            }
        }

        bool failLate {true};
        int calls {0};
        std::vector<bool> results;
    } retryInterface;

    const std::filesystem::path retryPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-dimstyle-header-retry-" + std::to_string(nonce)
           + ".dxf");
    const std::filesystem::path baselinePath = retryPath.string() + ".baseline";
    struct RetryCleanup {
        std::filesystem::path retryPath;
        std::filesystem::path baselinePath;
        ~RetryCleanup() {
            std::error_code error;
            std::filesystem::remove(retryPath, error);
            std::filesystem::remove(baselinePath, error);
        }
    } retryCleanup{retryPath, baselinePath};
    const std::string sentinel = "prior destination must survive failed write\n";
    {
        std::ofstream output(retryPath, std::ios::binary);
        output << sentinel;
    }
    dx_data retryData;
    retryInterface.cData = &retryData;
    dxfRW retryWriter(retryPath.string().c_str());
    retryInterface.dxfW = &retryWriter;
    const bool firstWriteFailed =
        !retryWriter.write(&retryInterface, DRW::AC1024, false);
    std::ifstream sentinelInput(retryPath, std::ios::binary);
    const std::string afterFailure{
        std::istreambuf_iterator<char>(sentinelInput),
        std::istreambuf_iterator<char>()};
    t.expect(firstWriteFailed && retryInterface.calls == 1
                 && retryInterface.results == std::vector<bool>{true, false}
                 && afterFailure == sentinel,
             "failed AC1024 DIMSTYLE callback rolls back the staged table and destination");

    retryInterface.failLate = false;
    retryInterface.results.clear();
    const bool retried = retryWriter.write(&retryInterface, DRW::AC1024, false);
    DxfTableSnapshot retriedDimstyles;
    const bool retryParsed = retried
        && readDxfTableSnapshot(retryPath, false, "DIMSTYLE", retriedDimstyles);
    DimstyleRetryInterface baselineInterface;
    baselineInterface.failLate = false;
    dx_data baselineData;
    baselineInterface.cData = &baselineData;
    dxfRW baselineWriter(baselinePath.string().c_str());
    baselineInterface.dxfW = &baselineWriter;
    const bool baselineWritten = baselineWriter.write(
        &baselineInterface, DRW::AC1024, false);
    DxfTableSnapshot baselineDimstyles;
    const bool baselineParsed = baselineWritten
        && readDxfTableSnapshot(baselinePath, false, "DIMSTYLE",
                                 baselineDimstyles);
    t.expect(retryParsed && retryInterface.calls == 2
                 && retryInterface.results == std::vector<bool>{true}
                 && baselineParsed
                 && retriedDimstyles.nextTableName == "BLOCK_RECORD"
                 && retriedDimstyles.rowNames
                     == std::vector<std::string>{"RETRY_A", "Standard"}
                 && retriedDimstyles.rowHandles == baselineDimstyles.rowHandles
                 && valuesFor(retriedDimstyles.headerTags, 71)
                     == std::vector<std::string>{"2"}
                 && valuesFor(retriedDimstyles.headerTags, 340)
                     == retriedDimstyles.rowHandles,
             "AC1024 DIMSTYLE retry rebuilds the count and pointers from committed rows");
}

void testHeaderMetadataOrder(TestContext& t) {
    const std::string legacy("\xC6");
    const std::string semantic("\xD0\x96");
    const std::vector<std::vector<std::pair<int, std::string>>> headers{
        {{9, "$ACADVER"}, {1, "AC1018"}, {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"},
         {9, "$CLAYER"}, {8, legacy}},
        {{9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}, {9, "$ACADVER"}, {1, "AC1018"},
         {9, "$CLAYER"}, {8, legacy}},
        {{9, "$CLAYER"}, {8, legacy}, {9, "$ACADVER"}, {1, "AC1018"},
         {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}},
        {{9, "$CLAYER"}, {8, semantic}, {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"},
         {9, "$ACADVER"}, {1, "AC1021"}},
        {{9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}, {9, "$CLAYER"}, {8, legacy},
         {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}, {9, "$ACADVER"}, {1, "AC1018"}}};
    for (bool binary : {false, true}) {
        for (std::size_t index = 0; index < headers.size(); ++index) {
            const bool modern = index == 3;
            std::string bytes = headerOrderBytes(binary, headers[index],
                modern ? semantic : legacy, modern ? "AC1021" : "AC1018");
            HeaderOrderCapture capture;
            bool read = false;
            read = readHeaderOrderFile(bytes, capture);
            t.expect(read && capture.headerCount == 1
                         && headerStringIs(capture.value, "$CLAYER", semantic)
                         && capture.texts == std::vector<std::string>{semantic},
                     "file HEADER text and later TEXT use final metadata in any valid order");
            t.expect(read && capture.lines.size() == 1
                         && capture.lines.front().basePoint.x == 4.0
                         && capture.lines.front().secPoint.z == 9.0,
                     "file HEADER metadata finalization preserves geometry");
            if (!binary) {
                HeaderOrderCapture memory;
                dxfRW reader(nullptr);
                t.expect(reader.readAscii(&memory, false, bytes)
                             && headerStringIs(memory.value, "$CLAYER", semantic)
                             && memory.texts == std::vector<std::string>{semantic},
                         "readAscii HEADER and later TEXT agree with file route");
            }
        }
    }
    for (const std::string version : {"AC1009", "AC1014"}) {
        for (bool before : {false, true}) {
            std::vector<std::pair<int, std::string>> fields{
                {9, "$ACADVER"}, {1, version}};
            const std::vector<std::pair<int, std::string>> legacyUnit{
                {9, "$DIMUNIT"}, {70, "4"}};
            fields.insert(before ? fields.begin() : fields.end(),
                          legacyUnit.begin(), legacyUnit.end());
            for (bool binary : {false, true}) {
                std::string bytes = headerOrderBytes(binary, fields, "", version);
                HeaderOrderCapture capture;
                t.expect(readHeaderOrderFile(bytes, capture)
                             && headerIntIs(capture.value, "$DIMUNIT", 4)
                             && headerIntIs(capture.value, "$DIMLUNIT", 4)
                             && capture.value.dxfSourceVersion()
                                    == (version == "AC1009" ? DRW::AC1009 : DRW::AC1014)
                             && capture.value.dxfDimunitAliasState()
                                    == DRW_Header::DxfDimunitAliasState::Derived,
                         "legacy source and derived alias are independent of HEADER order and wire encoding");
            }
        }
    }

}

void testHeaderMetadataBoundaries(TestContext& t) {
    using AliasState = DRW_Header::DxfDimunitAliasState;
    const std::string legacy("\xC6");
    const std::string semantic("\xD0\x96");
    for (bool binary : {false, true}) {
        // Every currently supported semantic HEADER string role is deferred;
        // handle390 is deliberately not a text-codepage field.
        std::vector<std::pair<int, std::string>> fields;
        const std::vector<int> codes{1, 2, 3, 6, 7, 8};
        for (int code : codes) {
            fields.emplace_back(9, "$LOCAL_TEXT_" + std::to_string(code));
            fields.emplace_back(code, legacy);
        }
        fields.insert(fields.end(), {{9, "$ACADVER"}, {1, "AC1018"},
            {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"},
            {9, "$LOCAL_HANDLE"}, {390, "A0"}});
        HeaderOrderCapture capture;
        t.expect(readHeaderOrderFile(headerOrderBytes(binary, fields), capture),
                 "all supported HEADER text roles parse with late metadata");
        for (int code : codes)
            t.expect(headerStringIs(capture.value,
                         ("$LOCAL_TEXT_" + std::to_string(code)).c_str(), semantic),
                     "each deferred semantic HEADER field decodes exactly once");
        t.expect(headerStringIs(capture.value, "$LOCAL_HANDLE", "A0"),
                 "HEADER handle spelling is not transcoded as semantic text");

        std::vector<std::pair<int, std::string>> lateMetadata{{9, "$CLAYER"}, {8, legacy}};
        for (const char* key : {"$PROJECTNAME", "$HYPERLINKBASE", "$MENU", "$STYLESHEET", "$LASTSAVEDBY"}) {
            lateMetadata.emplace_back(9, key);
            lateMetadata.emplace_back(1, std::string(230, 'x'));
        }
        lateMetadata.insert(lateMetadata.end(), {{9, "$ACADVER"}, {1, "AC1018"},
            {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}});
        HeaderOrderCapture lateCapture;
        t.expect(readHeaderOrderFile(headerOrderBytes(binary, lateMetadata, legacy), lateCapture)
                     && headerStringIs(lateCapture.value, "$CLAYER", semantic)
                     && lateCapture.texts == std::vector<std::string>{semantic},
                 "metadata beyond independent binary oracle prescan still finalizes local HEADER and TEXT");

        const std::string western("\xE9");
        HeaderOrderCapture noPage;
        t.expect(readHeaderOrderFile(headerOrderBytes(binary,
                     {{9, "$CLAYER"}, {8, western}, {9, "$ACADVER"}, {1, "AC1018"}}, western), noPage)
                     && headerStringIs(noPage.value, "$CLAYER", u8"é")
                     && noPage.texts == std::vector<std::string>{u8"é"},
                 "known legacy source without codepage keeps existing CP1252 fallback");

        // Repeated HEADER sections are invalid DXF, but historically tolerated.
        // Previously finalized strings must not be decoded a second time.
        std::string firstHeader = headerOrderBytes(binary,
            {{9, "$ACADVER"}, {1, "AC1018"}, {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"},
             {9, "$CLAYER"}, {8, legacy}});
        const std::string secondHeader = headerOrderBytes(binary,
            {{9, "$PROJECTNAME"}, {1, legacy}});
        firstHeader.resize(firstHeader.size() - (binary ? 6u : 8u));
        firstHeader += secondHeader.substr(binary ? 22u : 0u);
        HeaderOrderCapture repeated;
        t.expect(readHeaderOrderFile(firstHeader, repeated) && repeated.headerCount == 2
                     && headerStringIs(repeated.value, "$CLAYER", semantic)
                     && headerStringIs(repeated.value, "$PROJECTNAME", semantic),
                 "tolerated duplicate HEADER does not re-decode prior semantic strings");

        for (int modernValue : {0, 2, 4}) {
            for (bool modernFirst : {false, true}) {
                std::vector<std::pair<int, std::string>> units{
                    {9, "$ACADVER"}, {1, "AC1014"},
                    {9, "$DIMUNIT"}, {70, "6"}, {9, "$DIMUNIT"}, {70, "4"}};
                const std::vector<std::pair<int, std::string>> modern{
                    {9, "$DIMLUNIT"}, {70, std::to_string(modernValue)}};
                units.insert(modernFirst ? units.begin() : units.end(),
                             modern.begin(), modern.end());
                HeaderOrderCapture explicitModern;
                t.expect(readHeaderOrderFile(headerOrderBytes(binary, units, "", "AC1014"),
                                               explicitModern)
                             && headerIntIs(explicitModern.value, "$DIMUNIT", 4)
                             && headerIntIs(explicitModern.value, "$DIMLUNIT", modernValue)
                             && explicitModern.value.dxfDimunitAliasState() == AliasState::None,
                         "last legacy value is retained and explicit modern always wins including zero/default/equal alias");
            }
        }
        for (const std::string finalVersion : {"AC9999", "AC1009"}) {
            const std::vector<std::pair<int, std::string>> protectedVersion{
                {9, "$ACADVER"}, {1, "AC1021"}, {9, "$ACADVER"}, {1, finalVersion},
                {9, "$DIMUNIT"}, {70, "4"}};
            HeaderOrderCapture protectedCapture;
            t.expect(readHeaderOrderFile(headerOrderBytes(binary, protectedVersion, "", "AC1021"),
                                           protectedCapture)
                         && protectedCapture.value.dxfSourceVersion() == DRW::AC1021
                         && headerStringIs(protectedCapture.value, "$ACADVER", finalVersion)
                         && protectedCapture.value.vars.count("$DIMLUNIT") == 0,
                     "lower/unknown duplicate source declarations cannot fabricate legacy alias interpretation");
        }
        for (const std::vector<std::pair<int, std::string>>& metadata : {
                std::vector<std::pair<int, std::string>>{},
                std::vector<std::pair<int, std::string>>{{9, "$ACADVER"}, {1, "AC9999"}}}) {
            auto fieldsWithoutVersion = metadata;
            fieldsWithoutVersion.insert(fieldsWithoutVersion.end(),
                {{9, "$DIMUNIT"}, {70, "4"}, {9, "$CLAYER"}, {8, legacy},
                 {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}});
            HeaderOrderCapture unknownCapture;
            t.expect(readHeaderOrderFile(headerOrderBytes(binary, fieldsWithoutVersion), unknownCapture)
                         && unknownCapture.value.dxfSourceVersion() == DRW::UNKNOWNV
                         && unknownCapture.value.vars.count("$DIMLUNIT") == 0
                         && headerStringIs(unknownCapture.value, "$CLAYER", semantic),
                     "missing/unknown metadata preserves existing codepage fallback without guessing legacy alias");
        }
    }

    dxfRW reusable(nullptr);
    std::string complete = headerOrderBytes(false, {{9, "$CLAYER"}, {8, legacy},
        {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}, {9, "$ACADVER"}, {1, "AC1018"}});
    const std::size_t records = static_cast<std::size_t>(std::count(complete.begin(), complete.end(), '\n') / 2);
    for (std::size_t budget : {records - 1, records, records + 1}) {
        HeaderOrderCapture capture;
        std::string bytes = complete;
        reusable.setDxfReadRecordBudget(budget);
        const bool read = reusable.readAscii(&capture, false, bytes);
        t.expect(read == (budget >= records),
                 "one-pass HEADER finalization consumes each physical record exactly once");
        if (read)
            t.expect(headerStringIs(capture.value, "$CLAYER", semantic),
                     "exact record budget still produces finalized callback text");
    }
    HeaderOrderCapture partial;
    std::string truncated = "0\nSECTION\n2\nHEADER\n9\n$CLAYER\n8\n" + legacy + "\n";
    reusable.setDxfReadRecordBudget(records + 1);
    t.expect(!reusable.readAscii(&partial, false, truncated) && partial.headerCount == 0,
             "incomplete HEADER publishes no partial decoded state");
    HeaderOrderCapture retried;
    t.expect(reusable.readAscii(&retried, false, complete)
                 && headerStringIs(retried.value, "$CLAYER", semantic),
             "failed then successful read reuses no stale deferred HEADER state");
}

void testHeaderAliasProvenance(TestContext& t) {
    using AliasState = DRW_Header::DxfDimunitAliasState;
    std::string bytes = headerOrderBytes(false, {{9, "$DIMUNIT"}, {70, "4"},
        {9, "$ACADVER"}, {1, "AC1014"}}, "", "AC1014");
    HeaderOrderCapture capture;
    dxfRW reader(nullptr);
    t.expect(reader.readAscii(&capture, false, bytes), "alias provenance source imports");
    const DRW_Header original(capture.value);
    DRW_Header copied(original);
    DRW_Header assigned;
    assigned = original;
    DRW_Header moved(std::move(copied));
    DRW_Header moveAssigned;
    moveAssigned = std::move(assigned);
    for (const DRW_Header* value : std::array<const DRW_Header*, 3>{&original, &moved, &moveAssigned})
        t.expect(value->dxfSourceVersion() == DRW::AC1014
                     && value->dxfDimunitAliasState() == AliasState::Derived
                     && headerIntIs(*value, "$DIMUNIT", 4)
                     && headerIntIs(*value, "$DIMLUNIT", 4),
                 "copy/move/assignment retain source and alias provenance independently");
    t.expect(copied.dxfSourceVersion() == DRW::UNKNOWNV
                 && copied.dxfDimunitAliasState() == AliasState::None
                 && assigned.dxfSourceVersion() == DRW::UNKNOWNV,
             "moved-from header does not retain a source/alias claim");

    DRW_Header edited(original);
    edited.vars.at("$DIMUNIT")->addInt(70, 6);
    t.expect(edited.dxfDimunitAliasState() == AliasState::StaleSource,
             "direct legacy edit does not silently promote stale derived alias");
    edited = original;
    edited.addInt("$DIMUNIT", 6, 70);
    t.expect(edited.dxfDimunitAliasState() == AliasState::StaleSource,
             "helper legacy replacement invalidates source snapshot without guessing alias meaning");
    edited = original;
    delete edited.vars.at("$DIMUNIT");
    edited.vars.erase("$DIMUNIT");
    t.expect(edited.dxfDimunitAliasState() == AliasState::StaleSource,
             "removed legacy source is visible as stale derived alias");
    edited = original;
    edited.vars.at("$DIMLUNIT")->addInt(70, 2);
    t.expect(edited.dxfDimunitAliasState() == AliasState::None,
             "changed direct alias is explicit modern input");
    edited = original;
    edited.addInt("$DIMLUNIT", 4, 70);
    t.expect(edited.dxfDimunitAliasState() == AliasState::None,
             "same-value helper alias replacement explicitly asserts modern meaning");
    edited = original;
    edited.clearDxfDimunitAliasProvenance();
    t.expect(edited.dxfDimunitAliasState() == AliasState::None
                 && headerIntIs(edited, "$DIMUNIT", 4) && headerIntIs(edited, "$DIMLUNIT", 4),
             "same-value direct edit has explicit opt-in without deleting source data");
    edited = original;
    edited = DRW_Header{};
    t.expect(edited.vars.empty() && edited.dxfSourceVersion() == DRW::UNKNOWNV
                 && edited.dxfDimunitAliasState() == AliasState::None,
             "reset/from-API header carries no stale DXF provenance");
}

void testDimensionVariableMigration(TestContext& t) {
    const std::array<drwDimvarMigration::ModernDimensionUnit, 8> units{{
        {1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 0}, {4, 2}, {5, 2}, {6, 0}
    }};
    for (int legacy = 1; legacy <= 8; ++legacy) {
        const auto mapped = drwDimvarMigration::fromLegacyUnit(legacy);
        int inverse = 0;
        t.expect(mapped.linearUnit == units[static_cast<std::size_t>(legacy - 1)].linearUnit
                     && mapped.fraction == units[static_cast<std::size_t>(legacy - 1)].fraction
                     && drwDimvarMigration::toLegacyUnit(
                         mapped.linearUnit, mapped.fraction, inverse)
                     && inverse == legacy,
                 "every documented DIMUNIT split mapping has an exact inverse");
    }
    const auto unitFallback = drwDimvarMigration::fromLegacyUnit(0);
    int inverse = 0;
    t.expect(unitFallback.linearUnit == 2 && unitFallback.fraction == 0
                 && !drwDimvarMigration::toLegacyUnit(4, 1, inverse)
                 && !drwDimvarMigration::toLegacyUnit(6, 2, inverse),
             "DIMUNIT's documented fallback is distinct from unrepresentable modern tuples");

    const std::array<drwDimvarMigration::ModernDimensionFit, 6> fits{{
        {0, 0}, {1, 0}, {2, 0}, {3, 0}, {3, 1}, {3, 2}
    }};
    for (int legacy = 0; legacy <= 5; ++legacy) {
        const auto mapped = drwDimvarMigration::fromLegacyFit(legacy);
        int inverseFit = -1;
        t.expect(mapped.textArrowFit == fits[static_cast<std::size_t>(legacy)].textArrowFit
                     && mapped.textMove == fits[static_cast<std::size_t>(legacy)].textMove
                     && drwDimvarMigration::toLegacyFit(
                         mapped.textArrowFit, mapped.textMove, inverseFit)
                     && inverseFit == legacy,
                 "every documented DIMFIT split mapping has an exact inverse");
    }
    const auto fitFallback = drwDimvarMigration::fromLegacyFit(6);
    t.expect(fitFallback.textArrowFit == 3 && fitFallback.textMove == 0
                 && !drwDimvarMigration::toLegacyFit(2, 2, inverse),
             "DIMFIT's documented fallback is distinct from unrepresentable modern tuples");
    DRW_Header unrepresentableHeader;
    unrepresentableHeader.addInt("$DIMLUNIT", 4, 70);
    unrepresentableHeader.addInt("$DIMFRAC", 1, 70);
    unrepresentableHeader.addInt("$DIMATFIT", 1, 70);
    unrepresentableHeader.addInt("$DIMTMOVE", 1, 70);
    t.expect(!unrepresentableHeader.canWriteDxfDimensionVariables(DRW::AC1014),
             "HEADER downgrade rejects modern tuples with no exact legacy representation");
    DRW_Dimstyle apiStyle;
    apiStyle.dimlunit = 4;
    apiStyle.dimfrac = 2;
    apiStyle.dimatfit = 3;
    apiStyle.dimtmove = 1;
    apiStyle.setDxfDimensionSourceVersion(DRW::AC1015);
    int apiUnit = 0;
    int apiFit = 0;
    t.expect(apiStyle.resolveLegacyDxfDimensionVariables(apiUnit, apiFit)
                 && apiUnit == 6 && apiFit == 4,
             "API-created modern DIMSTYLE opts into checked legacy conversion by declaring its source revision");
    DRW_Dimstyle apiCopy(apiStyle);
    int copiedUnit = 0;
    int copiedFit = 0;
    t.expect(apiCopy.resolveLegacyDxfDimensionVariables(copiedUnit, copiedFit)
                 && copiedUnit == 6 && copiedFit == 4,
             "DIMSTYLE copy preserves source-revision conversion provenance");
    DRW_Dimstyle apiMoved(std::move(apiCopy));
    int movedUnit = 0;
    int movedFit = 0;
    t.expect(apiMoved.resolveLegacyDxfDimensionVariables(movedUnit, movedFit)
                 && movedUnit == 6 && movedFit == 4,
             "DIMSTYLE move preserves source-revision conversion provenance");
    apiMoved.reset();
    int resetUnit = 0;
    int resetFit = 0;
    t.expect(apiMoved.resolveLegacyDxfDimensionVariables(resetUnit, resetFit)
                 && resetUnit == 2 && resetFit == 3,
             "DIMSTYLE reset clears dimension migration provenance to API defaults");

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto base = std::filesystem::temp_directory_path()
        / ("libdxfrw-dimvar-" + std::to_string(nonce));
    struct Cleanup {
        std::vector<std::filesystem::path> paths;
        ~Cleanup() {
            for (const auto& path : paths) {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        }
    } cleanup;
    const auto controlLine = [](const dx_data& data) -> const DRW_Line* {
        if (data.mBlock == nullptr)
            return nullptr;
        for (const DRW_Entity* entity : data.mBlock->ent) {
            const auto* line = dynamic_cast<const DRW_Line*>(entity);
            if (line != nullptr && line->basePoint.x == 1.0
                && line->secPoint.x == 4.0)
                return line;
        }
        return nullptr;
    };

    for (const bool inputLegacy : {true, false}) {
      for (const bool inputBinary : {false, true}) {
        const auto inputPath = std::filesystem::path(
            base.string() + (inputLegacy ? "-legacy" : "-modern")
            + (inputBinary ? "-input-binary.dxf" : "-input-ascii.dxf"));
        cleanup.paths.push_back(inputPath);
        {
            std::ofstream output(inputPath, std::ios::binary);
            output << dimensionVariableControl(inputBinary, inputLegacy);
        }
        dx_data source;
        dx_iface importer;
        const bool imported = importer.fileImport(inputPath.string(), &source, false);
        const auto sourceStyle = std::find_if(
            source.dimStyles.begin(), source.dimStyles.end(),
            [](const DRW_Dimstyle& style) { return style.name == "UPGRADE_CONTROL"; });
        const DRW_Line* sourceLine = controlLine(source);
        t.expect(imported
                     && source.sourceVersion
                            == (inputLegacy ? DRW::AC1014 : DRW::AC1015)
                     && sourceStyle != source.dimStyles.end()
                     && sourceStyle->dimunit == (inputLegacy ? 6 : 1)
                     && sourceStyle->dimfit == (inputLegacy ? 4 : 0)
                     && sourceStyle->dimlunit == 4 && sourceStyle->dimfrac == 2
                     && sourceStyle->dimatfit == 3 && sourceStyle->dimtmove == 1
                     && sourceLine != nullptr && sourceLine->basePoint.y == 2.0
                     && sourceLine->basePoint.z == 3.0
                     && sourceLine->secPoint.y == 5.0
                     && sourceLine->secPoint.z == 6.0,
                 "R14 and R2000 HEADER/DIMSTYLE expose split semantics without changing following LINE geometry");
        if (!imported || sourceStyle == source.dimStyles.end())
            continue;

        for (const DRW::Version target : {DRW::AC1014, DRW::AC1015}) {
            for (const bool outputBinary : {false, true}) {
                const auto outputPath = std::filesystem::path(
                    base.string() + (inputLegacy ? "-legacy" : "-modern")
                    + "-" + std::to_string(static_cast<int>(target))
                    + (outputBinary ? "-output-binary.dxf" : "-output-ascii.dxf"));
                cleanup.paths.push_back(outputPath);
                dx_iface exporter;
                const bool written = exporter.fileExport(
                    outputPath.string(), target, outputBinary, &source, false);
                dx_data roundtrip;
                dx_iface reader;
                const bool reread = written
                    && reader.fileImport(outputPath.string(), &roundtrip, false);
                const auto roundtripStyle = std::find_if(
                    roundtrip.dimStyles.begin(), roundtrip.dimStyles.end(),
                    [](const DRW_Dimstyle& style) {
                        return style.name == "UPGRADE_CONTROL";
                    });
                const DRW_Line* roundtripLine = controlLine(roundtrip);
                const bool expectedModern = target >= DRW::AC1015;
                t.expect(reread && roundtripStyle != roundtrip.dimStyles.end()
                             && roundtripLine != nullptr
                             && roundtripLine->basePoint.x == 1.0
                             && roundtripLine->basePoint.y == 2.0
                             && roundtripLine->basePoint.z == 3.0
                             && roundtripLine->secPoint.x == 4.0
                             && roundtripLine->secPoint.y == 5.0
                             && roundtripLine->secPoint.z == 6.0
                             && (expectedModern
                                 ? roundtripStyle->dimlunit == 4
                                     && roundtripStyle->dimfrac == 2
                                     && roundtripStyle->dimatfit == 3
                                     && roundtripStyle->dimtmove == 1
                                     && headerIntIs(roundtrip.headerC, "$DIMLUNIT", 4)
                                     && headerIntIs(roundtrip.headerC, "$DIMFRAC", 2)
                                     && headerIntIs(roundtrip.headerC, "$DIMATFIT", 3)
                                     && headerIntIs(roundtrip.headerC, "$DIMTMOVE", 1)
                                 : roundtripStyle->dimunit == 6
                                     && roundtripStyle->dimfit == 4
                                     && headerIntIs(roundtrip.headerC, "$DIMUNIT", 6)
                                     && headerIntIs(roundtrip.headerC, "$DIMFIT", 4)),
                         "ASCII/binary R14/R2000 conversions preserve HEADER, DIMSTYLE, and LINE semantics");
            }
        }
        if (!inputLegacy) {
            dx_data invalid;
            invalid.headerC = source.headerC;
            invalid.dimStyles = source.dimStyles;
            invalid.sourceVersion = source.sourceVersion;
            invalid.sourceFormat = source.sourceFormat;
            const auto invalidStyle = std::find_if(
                invalid.dimStyles.begin(), invalid.dimStyles.end(),
                [](const DRW_Dimstyle& style) {
                    return style.name == "UPGRADE_CONTROL";
                });
            if (invalidStyle != invalid.dimStyles.end()) {
                invalidStyle->dimfrac = 1;
                invalidStyle->dimatfit = 1;
                invalidStyle->dimtmove = 1;
            }
            const auto rejectPath = std::filesystem::path(
                base.string() + (inputBinary ? "-bad-downgrade-binary.dxf"
                                             : "-bad-downgrade-ascii.dxf"));
            cleanup.paths.push_back(rejectPath);
            const std::string sentinel = "preserve-existing-output";
            { std::ofstream output(rejectPath, std::ios::binary); output << sentinel; }
            dx_iface rejectExporter;
            const bool rejected = !rejectExporter.fileExport(
                rejectPath.string(), DRW::AC1014, inputBinary, &invalid, false);
            std::ifstream input(rejectPath, std::ios::binary);
            const std::string retained{
                std::istreambuf_iterator<char>(input),
                std::istreambuf_iterator<char>()};
            t.expect(invalidStyle != invalid.dimStyles.end() && rejected
                         && retained == sentinel,
                     "unrepresentable DIMSTYLE downgrade fails before replacing destination bytes");
        }
      }
    }
}

void testAdapterAcceptedDxfVersion(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-accepted-source-version-" + std::to_string(nonce) + ".dxf");
    for (const bool binary : {false, true}) {
        for (const std::string last : {"AC1009", "AC9999", "AC1032"}) {
            const auto expected = last == "AC1032" ? DRW::AC1032 : DRW::AC1021;
            const std::string bytes = headerOrderBytes(binary,
                {{9, "$ACADVER"}, {1, "AC1021"}, {9, "$ACADVER"}, {1, last}},
                "source-version-control", "AC1021");
            { std::ofstream output(path, std::ios::binary); output << bytes; }
            dx_iface adapter;
            dx_data data;
            t.expect(adapter.fileImport(path.string(), &data, false)
                         && data.sourceVersion == expected
                         && data.headerC.dxfSourceVersion() == expected
                         && headerStringIs(data.headerC, "$ACADVER", last)
                         && data.mBlock->ent.size() == 2,
                     "CLI adapter uses accepted highest source version while retaining last raw metadata");
        }
        { std::ofstream output(path, std::ios::binary);
          output << headerOrderBytes(binary, {}, "absent-source-version"); }
        dx_iface adapter;
        dx_data data;
        t.expect(adapter.fileImport(path.string(), &data, false)
                     && data.headerC.dxfSourceVersion() == DRW::UNKNOWNV
                     && data.sourceVersion == DRW::AC1021,
                 "absent source declaration retains explicit reader-version fallback");
    }
    std::error_code error;
    std::filesystem::remove(path, error);
}

void testConsumerSourceVersionSnapshot(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-consumer-source-version-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    dxfRW codec(path.string().c_str());
    t.expect(codec.getSourceVersion() == DRW::UNKNOWNV,
             "new facade has no invented source declaration");
    struct VersionCase {
        const char* first;
        const char* last;
        DRW::Version source;
        DRW::Version decoded;
    };
    const VersionCase cases[]{
        {"AC1006", "", DRW::AC1006, DRW::AC1009},
        {"AC1009", "", DRW::AC1009, DRW::AC1009},
        {"AC1012", "", DRW::AC1012, DRW::AC1015},
        {"AC1014", "", DRW::AC1014, DRW::AC1015},
        {"AC1015", "", DRW::AC1015, DRW::AC1015},
        {"AC1018", "", DRW::AC1018, DRW::AC1015},
        {"AC1021", "", DRW::AC1021, DRW::AC1021},
        {"AC1024", "", DRW::AC1024, DRW::AC1021},
        {"AC1027", "", DRW::AC1027, DRW::AC1021},
        {"AC1032", "", DRW::AC1032, DRW::AC1021},
        {"AC9999", "", DRW::UNKNOWNV, DRW::UNKNOWNV},
        {"", "", DRW::UNKNOWNV, DRW::AC1021},
        // Repeats are robustness controls, not valid-file qualification.
        {"AC1024", "AC1009", DRW::AC1024, DRW::AC1021},
        {"AC1024", "AC9999", DRW::AC1024, DRW::AC1021},
        {"AC1018", "AC1032", DRW::AC1032, DRW::AC1021},
        {"AC9999", "AC1018", DRW::AC1018, DRW::AC1015}
    };
    for (const auto& item : cases) {
        std::vector<std::pair<int, std::string>> fields;
        if (*item.first != '\0')
            fields = {{9, "$ACADVER"}, {1, item.first}};
        if (*item.last != '\0') {
            fields.emplace_back(9, "$ACADVER");
            fields.emplace_back(1, item.last);
        }
        for (int entry = 0; entry != 3; ++entry) {
            // headerOrderBytes uses the R13+ binary tag width. Actual R12
            // binary writer/readback is checked with the reservation cases.
            if (entry == 2 && item.source != DRW::UNKNOWNV
                && item.source <= DRW::AC1009)
                continue;
            std::string bytes = headerOrderBytes(entry == 2, fields);
            HeaderOrderCapture capture;
            if (entry != 0) {
                std::ofstream output(path, std::ios::binary);
                output << bytes;
            }
            const bool accepted = entry == 0
                ? codec.readAscii(&capture, false, bytes)
                : codec.read(&capture, false);
            t.expect(accepted && capture.headerCount == 1
                         && capture.value.dxfSourceVersion() == item.source
                         && codec.getSourceVersion() == item.source
                         && codec.getVersion() == item.decoded,
                     "source getter retains accepted revision, not normalized codec version, on every read entry");
        }
    }
    std::string known = headerOrderBytes(false,
        {{9, "$ACADVER"}, {1, "AC1024"}}, "source-version-callback");
    HeaderOrderCapture capture;
    t.expect(codec.readAscii(&capture, false, known)
                 && codec.getSourceVersion() == DRW::AC1024,
             "known source snapshot is available after reader cleanup");
    t.expect(!codec.readAscii(nullptr, false, known)
                 && codec.getSourceVersion() == DRW::AC1024,
             "null ASCII pre-session rejection preserves the previous snapshot");
    t.expect(!codec.read(nullptr, false)
                 && codec.getSourceVersion() == DRW::UNKNOWNV,
             "admitted file read clears source before null interface rejection");
    t.expect(codec.readAscii(&capture, false, known), "source restored before open failure");
    std::error_code error;
    std::filesystem::remove(path, error);
    t.expect(!codec.read(&capture, false)
                 && codec.getError() == DRW::BAD_OPEN
                 && codec.getSourceVersion() == DRW::UNKNOWNV,
             "missing file does not expose the previous source snapshot");
    std::string beforeHeader = "not-a-group\nvalue\n";
    t.expect(!codec.readAscii(&capture, false, beforeHeader)
                 && codec.getSourceVersion() == DRW::UNKNOWNV,
             "failure before an accepted declaration reports unknown source");
    std::string afterHeader =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1024\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n0\nLINE\n10\n0\n20\n0\n11\n1\n"
        "0\nENDSEC\n0\nEOF\n"; // The LINE is invalid: required end-Y group 21 is absent.
    for (const bool file : {false, true}) {
        if (file) { std::ofstream output(path, std::ios::binary); output << afterHeader; }
        HeaderOrderCapture rejected;
        const bool accepted = file ? codec.read(&rejected, false)
            : codec.readAscii(&rejected, false, afterHeader);
        t.expect(!accepted && rejected.headerCount == 1 && rejected.lines.empty()
                     && codec.getSourceVersion() == DRW::AC1024,
                 "returned parse failure snapshots accepted source without claiming read success");
    }
    class CallbackCapture final : public dx_iface {
    public:
        CallbackCapture(dxfRW& owner, TestContext& context)
            : codec(owner), test(context) {}
        void addHeader(const DRW_Header* header) override {
            test.expect(header->dxfSourceVersion() == DRW::AC1024
                            && codec.getSourceVersion() == DRW::UNKNOWNV,
                        "HEADER knows accepted source while facade snapshot is not yet published");
        }
        void addText(const DRW_Text&) override {}
        void addLine(const DRW_Line&) override {
            ++lines;
            test.expect(codec.getSourceVersion() == DRW::UNKNOWNV,
                        "callback-time facade getter follows bundled post-parse snapshot timing");
            if (throwing)
                throw std::runtime_error("source-version callback");
            std::string nested = headerOrderBytes(false, {{9, "$ACADVER"}, {1, "AC1018"}});
            const auto error = codec.getError();
            const auto diagnostic = codec.getLastDiagnostic();
            test.expect(!codec.readAscii(this, false, nested)
                            && !codec.read(this, false)
                            && !codec.write(this, DRW::AC1018, false)
                            && codec.getSourceVersion() == DRW::UNKNOWNV
                            && codec.getError() == error
                            && codec.getLastDiagnostic().code == diagnostic.code,
                        "rejected nested operations leave the active source generation untouched");
            dxfRW other(nullptr);
            HeaderOrderCapture otherCapture;
            test.expect(other.readAscii(&otherCapture, false, nested)
                            && other.getSourceVersion() == DRW::AC1018
                            && codec.getSourceVersion() == DRW::UNKNOWNV,
                        "different facade snapshots independently during the outer callback");
        }
        dxfRW& codec;
        TestContext& test;
        bool throwing{false};
        int lines{0};
    };
    for (const bool file : {false, true}) {
        { std::ofstream output(path, std::ios::binary); output << known; }
        CallbackCapture nested(codec, t);
        t.expect((file ? codec.read(&nested, false) : codec.readAscii(&nested, false, known))
                     && nested.lines == 1 && codec.getSourceVersion() == DRW::AC1024,
                 "completed outer read publishes its source after nested rejection");
        CallbackCapture throwing(codec, t);
        throwing.throwing = true;
        bool caught = false;
        try {
            if (file) (void)codec.read(&throwing, false);
            else (void)codec.readAscii(&throwing, false, known);
        } catch (const std::runtime_error&) { caught = true; }
        t.expect(caught && throwing.lines == 1
                     && codec.getSourceVersion() == DRW::UNKNOWNV,
                 "callback exception preserves propagation but publishes no completed source snapshot");
        t.expect(!codec.readAscii(nullptr, false, known)
                     && codec.getSourceVersion() == DRW::UNKNOWNV,
                 "early rejection does not inspect an interrupted owned reader");
        HeaderOrderCapture retry;
        t.expect(codec.readAscii(&retry, false, known)
                     && retry.lines.size() == 1
                     && codec.getSourceVersion() == DRW::AC1024,
                 "same facade recovers its source snapshot after callback failure");
    }
}

void testExplicitReservationQuery(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-reservation-query-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    class ReservationWriter final : public dx_iface {
    public:
        ReservationWriter(dx_data& data, TestContext& context) : test(context) {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void writeEntities() override {
            const auto block = dxfW->getBlockRecordHandleToWrite("QueryBlock");
            test.expect(dxfW->isReservedHandle(0x10u)
                            && (modern ? (block != 0 && !dxfW->isReservedHandle(block)
                                && dxfW->isReservedHandle(block + 1)
                                && dxfW->isReservedHandle(block + 2)) : block == 0),
                        "query exposes fixed and planned BLOCK/ENDBLK handles but excludes the minted BLOCK_RECORD");
            generated = dxfW->allocHandle();
            DRW_Line line;
            line.secPoint = {1, 2, 3};
            record = dxfW->writeLine(&line);
            const auto before = dxfW->highWaterHandle();
            test.expect(generated != 0 && record
                            && !dxfW->isReservedHandle(generated)
                            && dxfW->isReservedHandle(0xD000u)
                            && !dxfW->isReservedHandle(before + 10)
                            && dxfW->highWaterHandle() == before,
                        "reservation query distinguishes explicit/generated/unreserved without advancing allocation");
            if (fail)
                (void)dxfW->writeLine(nullptr);
        }
        bool finalizeDxfWrite() override {
            ++finalizers;
            test.expect(dxfW->isReservedHandle(0xD000u)
                            && !dxfW->isReservedHandle(generated),
                        "read-only reservation query remains available during finalization");
            return true;
        }
        TestContext& test;
        bool modern{false};
        bool fail{false};
        bool record{false};
        std::uint32_t generated{0};
        int finalizers{0};
    };
    for (const auto version : {DRW::AC1009, DRW::AC1024}) {
        for (const bool binary : {false, true}) {
            dxfRW codec(path.string().c_str());
            const dxfRW& query = codec;
            t.expect(!query.isReservedHandle(0x10u) && !query.isReservedHandle(0xD000u),
                     "fresh allocator has no inferred high-water or fixed reservations");
            t.expect(codec.reserveHandle(0xD000u) && codec.reserveHandle(0xD000u),
                     "explicit reservation remains idempotent");
            const auto before = codec.highWaterHandle();
            const auto generated = codec.allocHandle();
            t.expect(query.isReservedHandle(0xD000u) && generated == before
                         && !query.isReservedHandle(generated)
                         && !query.isReservedHandle(1u),
                     "pre-write minted handles are not explicit reservations");
            t.expect(codec.reserveHandle(generated) && query.isReservedHandle(generated),
                     "an explicit reservation can promote a previously minted handle");
            std::string source = headerOrderBytes(false, {{9, "$ACADVER"}, {1, "AC1018"}});
            HeaderOrderCapture sourceCapture;
            t.expect(codec.readAscii(&sourceCapture, false, source),
                     "reservation writer has a distinct accepted source revision");
            dx_data data;
            auto* block = new dx_ifaceBlock();
            block->name = "QueryBlock";
            data.blocks.push_back(block);
            ReservationWriter adapter(data, t);
            adapter.dxfW = &codec;
            adapter.modern = version > DRW::AC1009;
            for (const bool fail : {false, true, false}) {
                adapter.fail = fail;
                const auto finalizers = adapter.finalizers;
                t.expect(codec.write(&adapter, version, binary) == !fail
                             && adapter.record
                             && adapter.finalizers == finalizers + (fail ? 0 : 1)
                             && query.isReservedHandle(0xD000u)
                             && query.isReservedHandle(generated)
                             && !query.isReservedHandle(adapter.generated)
                             && codec.getSourceVersion() == DRW::AC1018,
                         "success/failure/corrected same-writer retry preserve explicit reservations and last read source");
            }
            FixtureInterface capture;
            dx_data readback;
            capture.attach(&readback);
            dxfRW rereader(path.string().c_str());
            t.expect(rereader.read(&capture, false)
                         && rereader.getSourceVersion() == version,
                     "actual R12/modern ASCII/binary writer output retains declared source revision");
        }
    }
    dxfRW exhausted(path.string().c_str());
    const auto before = exhausted.highWaterHandle();
    const auto maximum = (std::numeric_limits<std::uint32_t>::max)();
    t.expect(!exhausted.reserveHandle(maximum)
                 && !exhausted.isReservedHandle(maximum)
                 && exhausted.highWaterHandle() == before,
             "failed reservation is not recorded or inferred from the high-water mark");
    dx_data data;
    FixtureInterface adapter;
    adapter.attach(&data);
    t.expect(!exhausted.write(&adapter, DRW::AC1024, false)
                 && !exhausted.isReservedHandle(maximum)
                 && exhausted.getSourceVersion() == DRW::UNKNOWNV,
             "reservation admission failure does not invent an explicit reservation or source version");
}

void testDxfXdataStructureValidation(TestContext& t) {
    enum class Profile {
        Valid,
        MissingAppMarker,
        UnclosedList,
        UnexpectedClose,
        DuplicateAppGroup,
        TooDeep,
        MissingRegistration,
        DuplicateTableRegistration
    };
    class XdataWriter final : public dx_iface {
    public:
        XdataWriter(dx_data& data, Profile profile) : data(data), profile(profile) {
            cData = &data;
            currentBlock = data.mBlock;
        }

        void writeAppId() override {
            dx_iface::writeAppId();
        }

        void writeBlockRecords() override {
            // This scratch writer has no source BLOCK_RECORD graph to replay.
        }

        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
        }

        // This control exercises the codec's XDATA and APPID checks directly;
        // it does not prepare dx_iface's whole-document graph transaction.
        bool finalizeDxfWrite() override { return true; }

        void writeEntities() override {
            DRW_Line line;
            line.layer = "0";
            line.secPoint = {1.0, 2.0, 0.0};
            const auto addString = [&line](int code, const std::string& value) {
                line.extData.push_back(
                    std::make_shared<DRW_Variant>(code, value));
            };
            switch (profile) {
            case Profile::Valid:
            case Profile::MissingRegistration:
            case Profile::DuplicateTableRegistration:
                addString(1001, "APP_ONE");
                addString(1002, "{");
                addString(1000, "first payload");
                addString(1002, "{");
                addString(1002, "}");
                addString(1002, "}");
                addString(1001, "APP_TWO");
                addString(1003, "0");
                addString(1005, "0");
                break;
            case Profile::MissingAppMarker:
                addString(1000, "orphaned payload");
                break;
            case Profile::UnclosedList:
                addString(1001, "APP_ONE");
                addString(1002, "{");
                addString(1000, "unterminated");
                break;
            case Profile::UnexpectedClose:
                addString(1001, "APP_ONE");
                addString(1002, "}");
                break;
            case Profile::DuplicateAppGroup:
                addString(1001, "APP_ONE");
                addString(1000, "first");
                addString(1001, "app_one");
                addString(1000, "second");
                break;
            case Profile::TooDeep:
                addString(1001, "APP_ONE");
                for (std::size_t depth = 0;
                     depth <= DRW::kMaxDxfApplicationGroupNesting; ++depth)
                    addString(1002, "{");
                for (std::size_t depth = 0;
                     depth <= DRW::kMaxDxfApplicationGroupNesting; ++depth)
                    addString(1002, "}");
                break;
            }
            written = dxfW->writeLine(&line);
        }

        dx_data& data;
        Profile profile;
        bool written {false};
    };

    const auto stamp = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::vector<Profile> profiles = {
            Profile::Valid, Profile::MissingAppMarker, Profile::UnclosedList,
            Profile::UnexpectedClose, Profile::DuplicateAppGroup,
            Profile::TooDeep, Profile::MissingRegistration,
            Profile::DuplicateTableRegistration};
        for (std::size_t index = 0; index < profiles.size(); ++index) {
            const Profile profile = profiles[index];
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-xdata-structure-" + std::to_string(stamp)
                   + (binary ? "-binary-" : "-ascii-")
                   + std::to_string(index) + ".dxf");
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    std::error_code error;
                    std::filesystem::remove(path, error);
                }
            } cleanup{path};
            const std::string sentinel = "xdata-validation-output-sentinel\n";
            {
                std::ofstream destination(path, std::ios::binary | std::ios::trunc);
                destination << sentinel;
            }

            dx_data data;
            const bool hasRegistration =
                profile != Profile::MissingRegistration;
            if (hasRegistration) {
                DRW_AppId first;
                first.name = profile == Profile::DuplicateTableRegistration
                    ? "APP_ONE" : "app_one";
                data.appIds.push_back(first);
                DRW_AppId second;
                second.name = "APP_TWO";
                data.appIds.push_back(second);
                if (profile == Profile::DuplicateTableRegistration) {
                    DRW_AppId duplicate;
                    duplicate.name = "app_one";
                    data.appIds.push_back(duplicate);
                }
            }
            XdataWriter adapter(data, profile);
            dxfRW codec(path.string().c_str());
            adapter.dxfW = &codec;
            const bool written = codec.write(
                &adapter, DRW::AC1027, binary);
            const bool expectedValid = profile == Profile::Valid;
            t.expect(written == expectedValid
                         && (expectedValid ? adapter.written : true),
                     "structured XDATA profile has expected write disposition");
            std::ifstream output(path, std::ios::binary);
            const std::string bytes{
                std::istreambuf_iterator<char>(output),
                std::istreambuf_iterator<char>()};
            if (!expectedValid) {
                t.expect(bytes == sentinel,
                         "rejected XDATA preserves existing destination bytes");
            } else {
                std::vector<TableOwnerRecord> records;
                const auto line = [&records]() -> const TableOwnerRecord* {
                    const auto found = std::find_if(
                        records.begin(), records.end(),
                        [](const TableOwnerRecord& record) {
                            return record.kind == "LINE";
                        });
                    return found == records.end() ? nullptr : &*found;
                };
                const bool parsed = readTableOwnerRecordsWithXdataControls(
                    path, binary, records);
                const TableOwnerRecord* record = parsed ? line() : nullptr;
                std::vector<std::pair<int, std::string>> emittedXdata;
                if (record != nullptr) {
                    for (const auto& group : record->groups) {
                        if (group.first >= 1000 && group.first <= 1071)
                            emittedXdata.push_back(group);
                    }
                }
                const std::vector<std::pair<int, std::string>> expected = {
                    {1001, "APP_ONE"}, {1002, "{"},
                    {1000, "first payload"}, {1002, "{"},
                    {1002, "}"}, {1002, "}"},
                    {1001, "APP_TWO"}, {1003, "0"}, {1005, "0"}};
                t.expect(record != nullptr && emittedXdata == expected,
                         "two registered XDATA groups preserve order and balanced nesting");
            }
        }
    }

    const auto retryPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-xdata-structure-retry-" + std::to_string(stamp) + ".dxf");
    struct RetryCleanup {
        std::filesystem::path path;
        ~RetryCleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } retryCleanup{retryPath};
    dx_data retryData;
    XdataWriter retryAdapter(retryData, Profile::MissingRegistration);
    dxfRW retryCodec(retryPath.string().c_str());
    retryAdapter.dxfW = &retryCodec;
    const std::string retrySentinel = "retry-sentinel\n";
    {
        std::ofstream destination(retryPath, std::ios::binary | std::ios::trunc);
        destination << retrySentinel;
    }
    std::ifstream initial(retryPath, std::ios::binary);
    const std::string initialBytes{
        std::istreambuf_iterator<char>(initial), std::istreambuf_iterator<char>()};
    t.expect(!retryCodec.write(&retryAdapter, DRW::AC1027, false),
             "missing XDATA APPID is rejected after table/entity emission");
    std::ifstream afterFailure(retryPath, std::ios::binary);
    t.expect(std::string(std::istreambuf_iterator<char>(afterFailure),
                         std::istreambuf_iterator<char>()) == initialBytes,
             "missing APPID failure leaves published destination unchanged");
    DRW_AppId first;
    first.name = "APP_ONE";
    retryData.appIds.push_back(first);
    DRW_AppId second;
    second.name = "APP_TWO";
    retryData.appIds.push_back(second);
    retryAdapter.profile = Profile::Valid;
    t.expect(retryCodec.write(&retryAdapter, DRW::AC1027, false)
                 && retryAdapter.written,
             "same writer succeeds after missing XDATA APPID is corrected");
}

void testDxfReferenceResolver(TestContext& t) {
    class ResolverInterface final : public dx_iface {
    public:
        void attach(dx_data& data) {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void writeEntities() override {
            DRW_Line direct;
            direct.layer = "RESOLVER_LAYER";
            direct.secPoint = {1, 2, 3};
            direct.reactorHandles = {0x10u, 0x20u};
            direct.xDictHandle = 0x20u;
            direct.extData.push_back(std::make_shared<DRW_Variant>(
                1001, std::string("RESOLVER_APP")));
            for (const std::string& value : {"0", "0000", "10"})
                direct.extData.push_back(
                    std::make_shared<DRW_Variant>(1005, value));
            if (includeMalformedXdata)
                direct.extData.push_back(
                    std::make_shared<DRW_Variant>(1005, "not-hex"));
            directWritten = dxfW->writeLine(&direct);

            grouped = DRW_Line{};
            grouped.layer = "RESOLVER_LAYER";
            grouped.basePoint = {4, 5, 6};
            grouped.secPoint = {7, 8, 9};
            grouped.appData.push_back({
                {102, std::string("{ACAD_REACTORS")},
                {330, std::string("10")}, {330, std::string("20")},
                {102, std::string("}")}});
            grouped.appData.push_back({
                {102, std::string("{ACAD_XDICTIONARY")},
                {360, std::string("21")}, {102, std::string("}")}});
            grouped.appData.push_back({
                {102, std::string("{FOREIGN_META")},
                {330, std::string("10")}, {102, std::string("}")}});
            groupedWritten = dxfW->writeLine(&grouped);
        }
        bool directWritten {false};
        bool groupedWritten {false};
        bool includeMalformedXdata {false};
        DRW_Line grouped;
    };

    const auto stamp = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-reference-resolver-" + std::to_string(stamp)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{path};

        dx_data data;
        DRW_AppId resolverApp;
        resolverApp.name = "RESOLVER_APP";
        data.appIds.push_back(resolverApp);
        DRW_Layer layer;
        layer.name = "RESOLVER_LAYER";
        layer.reactorHandles = {0x10u, 0x20u};
        layer.xDictHandle = 0x20u;
        data.layers.push_back(layer);
        DRW_Layer groupedLayer;
        groupedLayer.name = "RESOLVER_GROUPED_LAYER";
        groupedLayer.appData.push_back({
            {102, std::string("{ACAD_REACTORS")},
            {330, std::string("10")}, {330, std::string("20")},
            {102, std::string("}")}});
        groupedLayer.appData.push_back({
            {102, std::string("{ACAD_XDICTIONARY")},
            {360, std::string("21")}, {102, std::string("}")}});
        data.layers.push_back(groupedLayer);
        ResolverInterface adapter;
        adapter.attach(data);
        const std::string filename = path.string();
        dxfRW writer(filename.c_str());
        adapter.dxfW = &writer;

        std::map<std::uint32_t, std::size_t> calls;
        const auto firstResolver = [](std::uint32_t) { return 0x99u; };
        writer.setReferenceResolver(firstResolver);
        writer.setHandleRemap(
            {{0x10u, 0x44u}, {0x22u, 0x44u}, {0x32u, 0x55u}});
        writer.setReferenceResolver([&calls](std::uint32_t source) {
            ++calls[source];
            if (source == 0x10u) return 0x22u;
            if (source == 0x20u) return 0u;
            if (source == 0x21u) return 0x32u;
            if (source == 0x22u || source == 0x32u) return 0x33u;
            return source;
        });

        t.expect(writer.write(&adapter, DRW::AC1027, binary)
                     && adapter.directWritten && adapter.groupedWritten,
                 "reference resolver writes direct, app-data and table edges");
        std::vector<TableOwnerRecord> records;
        t.expect(readTableOwnerRecords(path, binary, records),
                 "reference resolver output has complete literal framing");
        std::vector<const TableOwnerRecord*> lines;
        const TableOwnerRecord* resolvedLayer = nullptr;
        const TableOwnerRecord* resolvedGroupedLayer = nullptr;
        for (const TableOwnerRecord& record : records) {
            if (record.kind == "LINE")
                lines.push_back(&record);
            if (record.kind == "LAYER"
                && groupValue(record.groups, 2) == "RESOLVER_LAYER")
                resolvedLayer = &record;
            if (record.kind == "LAYER"
                && groupValue(record.groups, 2) == "RESOLVER_GROUPED_LAYER")
                resolvedGroupedLayer = &record;
        }
        const auto appValues = [](const TableOwnerRecord& record,
                                  const std::string& opener, int code) {
            std::vector<std::string> values;
            bool inside = false;
            for (const auto& group : record.groups) {
                if (group.first == 102 && group.second == opener) {
                    inside = true;
                    continue;
                }
                if (inside && group.first == 102 && group.second == "}") {
                    inside = false;
                    continue;
                }
                if (inside && group.first == code)
                    values.push_back(group.second);
            }
            return values;
        };
        if (lines.size() == 2) {
            t.expect(appValues(*lines[0], "{ACAD_REACTORS", 330)
                         == std::vector<std::string>{"22"}
                         && appValues(*lines[0], "{ACAD_XDICTIONARY", 360).empty(),
                     "direct optional references map once and omit zero targets");
            t.expect(appValues(*lines[1], "{ACAD_REACTORS", 330)
                         == std::vector<std::string>{"22"}
                         && appValues(*lines[1], "{ACAD_XDICTIONARY", 360)
                             == std::vector<std::string>{"32"}
                         && appValues(*lines[1], "{FOREIGN_META", 330)
                             == std::vector<std::string>{"10"},
                     "only known 102 reference groups resolve; outputs are terminal");
            std::vector<std::string> xdata;
            for (const auto& group : lines[0]->groups)
                if (group.first == 1005)
                    xdata.push_back(group.second);
            t.expect(xdata == std::vector<std::string>{"0", "0000", "22"},
                     "XDATA retains literal zero spellings and resolves valid nonzero handles");
        } else {
            t.expect(false, "resolver sentinel contains both entity records");
        }
        t.expect(resolvedLayer != nullptr
                     && appValues(*resolvedLayer, "{ACAD_REACTORS", 330)
                         == std::vector<std::string>{"22"}
                     && appValues(*resolvedLayer, "{ACAD_XDICTIONARY", 360).empty(),
                 "table-record optional references resolve and omit absent targets");
        t.expect(resolvedGroupedLayer != nullptr
                     && appValues(*resolvedGroupedLayer, "{ACAD_REACTORS", 330)
                         == std::vector<std::string>{"22"}
                     && appValues(*resolvedGroupedLayer,
                                  "{ACAD_XDICTIONARY", 360)
                         == std::vector<std::string>{"32"},
                 "table-record known application groups resolve exactly once");
        t.expect(calls == std::map<std::uint32_t, std::size_t>{
                     {0x10u, 5u}, {0x20u, 6u}, {0x21u, 2u}},
                 "reference callbacks run once per nonzero audited reference only");

        const auto plainPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-reference-resolver-plain-" + std::to_string(stamp)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct PlainCleanup {
            std::filesystem::path path;
            ~PlainCleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } plainCleanup{plainPath};
        dx_data plainData;
        DRW_AppId plainApp;
        plainApp.name = "RESOLVER_APP";
        plainData.appIds.push_back(plainApp);
        DRW_Layer plainLayer;
        plainLayer.name = "RESOLVER_LAYER";
        plainData.layers.push_back(plainLayer);
        ResolverInterface plainAdapter;
        plainAdapter.attach(plainData);
        dxfRW plainWriter(plainPath.string().c_str());
        plainAdapter.dxfW = &plainWriter;
        plainWriter.setHandleRemap({{0x10u, 0x44u}, {0x20u, 0x55u}});
        t.expect(plainWriter.write(&plainAdapter, DRW::AC1027, binary)
                     && plainAdapter.directWritten && plainAdapter.groupedWritten,
                 "application data writes without a resolver using const source groups");
        std::vector<TableOwnerRecord> plainRecords;
        t.expect(readTableOwnerRecords(plainPath, binary, plainRecords),
                 "no-resolver application-data output has complete framing");
        std::vector<const TableOwnerRecord*> plainLines;
        for (const TableOwnerRecord& record : plainRecords)
            if (record.kind == "LINE")
                plainLines.push_back(&record);
        if (plainLines.size() == 2) {
            t.expect(appValues(*plainLines[1], "{ACAD_REACTORS", 330)
                         == std::vector<std::string>{"44", "55"}
                         && appValues(*plainLines[1], "{ACAD_XDICTIONARY", 360)
                             == std::vector<std::string>{"21"}
                         && appValues(*plainLines[1], "{FOREIGN_META", 330)
                             == std::vector<std::string>{"44"},
                     "without a resolver, ordinary handle remapping still covers known and opaque groups");
        } else {
            t.expect(false, "no-resolver sentinel contains both entity records");
        }
        const auto sourceAppValues = [](
            const std::list<DRW_Variant>& group, int code) {
            std::vector<std::string> values;
            for (const DRW_Variant& value : group) {
                if (value.code() == code
                    && value.type() == DRW_Variant::STRING
                    && value.content.s != nullptr)
                    values.push_back(*value.content.s);
            }
            return values;
        };
        t.expect(plainAdapter.grouped.appData.size() == 3
                     && sourceAppValues(plainAdapter.grouped.appData.front(), 330)
                         == std::vector<std::string>{"10", "20"}
                     && sourceAppValues(*std::next(plainAdapter.grouped.appData.begin()), 360)
                         == std::vector<std::string>{"21"}
                     && sourceAppValues(*std::prev(plainAdapter.grouped.appData.end()), 330)
                         == std::vector<std::string>{"10"},
                 "both writer paths preserve the caller's original application-data values");

        const auto opaquePath = std::filesystem::temp_directory_path()
            / ("libdxfrw-reference-resolver-opaque-" + std::to_string(stamp)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct OpaqueCleanup {
            std::filesystem::path path;
            ~OpaqueCleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } opaqueCleanup{opaquePath};
        dx_data opaqueData;
        DRW_AppId opaqueResolverApp;
        opaqueResolverApp.name = "RESOLVER_APP";
        opaqueData.appIds.push_back(opaqueResolverApp);
        ResolverInterface opaqueAdapter;
        opaqueAdapter.attach(opaqueData);
        opaqueAdapter.includeMalformedXdata = true;
        const std::string opaqueFilename = opaquePath.string();
        dxfRW opaqueWriter(opaqueFilename.c_str());
        opaqueAdapter.dxfW = &opaqueWriter;
        opaqueWriter.setReferenceResolver(
            [](std::uint32_t source) { return source; });
        const bool opaqueWritten = opaqueWriter.write(
            &opaqueAdapter, DRW::AC1027, binary);
        std::ifstream opaqueStream(opaquePath, std::ios::binary);
        const std::string opaqueBytes(
            std::istreambuf_iterator<char>(opaqueStream), {});
        t.expect(opaqueWritten
                     && opaqueBytes.find("not-hex") != std::string::npos,
                 "resolver mode preserves malformed opaque XDATA spellings verbatim");
    }

    // A resolver cannot destroy or replace itself while executing inside a
    // write. The failed attempt leaves the old callback available for retry.
    const auto mutationPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-reference-resolver-mutation-" + std::to_string(stamp)
           + ".dxf");
    struct MutationCleanup {
        std::filesystem::path path;
        ~MutationCleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } mutationCleanup{mutationPath};
    class OneEdgeInterface final : public dx_iface {
    public:
        void writeEntities() override {
            DRW_Line line;
            line.secPoint = {1, 2, 3};
            line.reactorHandles = {0x10u};
            written = dxfW->writeLine(&line);
        }
        bool written {false};
    } activeAdapter;
    dx_data activeData;
    activeAdapter.cData = &activeData;
    activeAdapter.currentBlock = activeData.mBlock;
    const std::string mutationFilename = mutationPath.string();
    dxfRW mutationWriter(mutationFilename.c_str());
    activeAdapter.dxfW = &mutationWriter;
    bool replaceDuringCallback = true;
    mutationWriter.setReferenceResolver([&](std::uint32_t source) {
        if (replaceDuringCallback)
            mutationWriter.setReferenceResolver({});
        return source == 0x10u ? 0x20u : source;
    });
    {
        std::ofstream destination(mutationPath, std::ios::binary);
        destination << "resolver mutation sentinel\n";
    }
    t.expect(!mutationWriter.write(&activeAdapter, DRW::AC1027, false),
             "attempted resolver replacement during callback rejects write");
    {
        std::ifstream destination(mutationPath, std::ios::binary);
        t.expect(std::string(std::istreambuf_iterator<char>(destination), {})
                     == "resolver mutation sentinel\n",
                 "active resolver mutation preserves the published destination");
    }
    replaceDuringCallback = false;
    t.expect(mutationWriter.write(&activeAdapter, DRW::AC1027, false)
                 && activeAdapter.written,
             "failed active-mutation attempt retries with the original resolver");
    mutationWriter.setReferenceResolver({});
    t.expect(mutationWriter.write(&activeAdapter, DRW::AC1027, false),
             "resolver may be cleared between writes");

    const auto exceptionPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-reference-resolver-exception-" + std::to_string(stamp)
           + ".dxf");
    struct ExceptionCleanup {
        std::filesystem::path path;
        ~ExceptionCleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } exceptionCleanup{exceptionPath};
    OneEdgeInterface exceptionAdapter;
    dx_data exceptionData;
    exceptionAdapter.cData = &exceptionData;
    exceptionAdapter.currentBlock = exceptionData.mBlock;
    const std::string exceptionFilename = exceptionPath.string();
    dxfRW exceptionWriter(exceptionFilename.c_str());
    exceptionAdapter.dxfW = &exceptionWriter;
    bool throwFromResolver = true;
    std::size_t oldResolverCalls = 0;
    std::size_t replacementResolverCalls = 0;
    auto ownedCapture = std::make_shared<int>(7);
    std::weak_ptr<int> observedCapture = ownedCapture;
    exceptionWriter.setReferenceResolver(
        [capture = ownedCapture, &throwFromResolver, &oldResolverCalls](
            std::uint32_t source) {
            (void)capture;
            ++oldResolverCalls;
            if (throwFromResolver)
                throw std::runtime_error("resolver sentinel");
            return source == 0x10u ? 0x20u : source;
        });
    ownedCapture.reset();
    {
        std::ofstream destination(exceptionPath, std::ios::binary);
        destination << "resolver exception sentinel\n";
    }
    t.expect(!exceptionWriter.write(&exceptionAdapter, DRW::AC1027, false)
                 && oldResolverCalls == 1u && !observedCapture.expired(),
             "throwing resolver fails transaction while codec owns its closure");
    {
        std::ifstream destination(exceptionPath, std::ios::binary);
        t.expect(std::string(std::istreambuf_iterator<char>(destination), {})
                     == "resolver exception sentinel\n",
                 "resolver exception preserves the published destination");
    }
    exceptionWriter.setReferenceResolver(
        [&replacementResolverCalls](std::uint32_t source) {
            ++replacementResolverCalls;
            return source == 0x10u ? 0x33u : source;
        });
    t.expect(observedCapture.expired(),
             "replacing a resolver releases the prior owned closure");
    t.expect(exceptionWriter.write(&exceptionAdapter, DRW::AC1027, false)
                 && replacementResolverCalls == 1u,
             "replacement resolver supports retry after callback exception");
    std::vector<TableOwnerRecord> retryRecords;
    t.expect(readTableOwnerRecords(exceptionPath, false, retryRecords),
             "resolver exception retry produces complete DXF framing");
    const auto retryLine = std::find_if(retryRecords.begin(), retryRecords.end(),
        [](const TableOwnerRecord& record) { return record.kind == "LINE"; });
    if (retryLine != retryRecords.end()) {
        bool insideReactors = false;
        std::vector<std::string> resolvedHandles;
        for (const auto& group : retryLine->groups) {
            if (group.first == 102 && group.second == "{ACAD_REACTORS")
                insideReactors = true;
            else if (insideReactors && group.first == 102 && group.second == "}")
                insideReactors = false;
            else if (insideReactors && group.first == 330)
                resolvedHandles.push_back(group.second);
        }
        t.expect(resolvedHandles == std::vector<std::string>{"33"},
                 "retry emits the replacement resolver result, not stale callback state");
    } else {
        t.expect(false, "resolver exception retry contains its LINE record");
    }

    const auto finalizePath = std::filesystem::temp_directory_path()
        / ("libdxfrw-reference-resolver-finalize-" + std::to_string(stamp)
           + ".dxf");
    struct FinalizeCleanup {
        std::filesystem::path path;
        ~FinalizeCleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } finalizeCleanup{finalizePath};
    class FinalizeResolverInterface final : public dx_iface {
    public:
        void writeEntities() override {
            DRW_Line line;
            line.secPoint = {1, 2, 3};
            line.reactorHandles = {0x10u};
            written = dxfW->writeLine(&line);
        }
        bool finalizeDxfWrite() override {
            if (attemptResolverChange)
                dxfW->setReferenceResolver({});
            return true;
        }
        bool attemptResolverChange {true};
        bool written {false};
    } finalizeAdapter;
    dx_data finalizeData;
    finalizeAdapter.cData = &finalizeData;
    finalizeAdapter.currentBlock = finalizeData.mBlock;
    const std::string finalizeFilename = finalizePath.string();
    dxfRW finalizeWriter(finalizeFilename.c_str());
    finalizeAdapter.dxfW = &finalizeWriter;
    finalizeWriter.setReferenceResolver(
        [](std::uint32_t source) { return source == 0x10u ? 0x20u : source; });
    {
        std::ofstream destination(finalizePath, std::ios::binary);
        destination << "resolver finalize sentinel\n";
    }
    t.expect(!finalizeWriter.write(&finalizeAdapter, DRW::AC1027, false),
             "resolver cannot be changed during publication finalization");
    {
        std::ifstream destination(finalizePath, std::ios::binary);
        t.expect(std::string(std::istreambuf_iterator<char>(destination), {})
                     == "resolver finalize sentinel\n",
                 "finalizer resolver mutation preserves the published destination");
    }
    finalizeAdapter.attemptResolverChange = false;
    t.expect(finalizeWriter.write(&finalizeAdapter, DRW::AC1027, false)
                 && finalizeAdapter.written,
             "finalizer mutation rejection does not prevent a later write retry");
}
}
