namespace {
void testLinetypeExtensionGraphRoundTrip(
    TestContext& t, const std::filesystem::path* generatedOutput = nullptr,
    DRW::Version version = DRW::AC1014, bool binary = false) {
    dx_data source;
    DRW_AppId application;
    application.name = "LOCAL_HANDLE_APP";
    source.appIds.push_back(application);
    const std::array<std::string, 3> names = {
        "ByBlock", "ByLayer", "Continuous"};
    const std::array<std::uint32_t, 3> lineHandles = {
        0x101u, 0x102u, 0x103u};
    const std::array<std::uint32_t, 3> dictionaryHandles = {
        0x14u, 0x202u, 0x203u};
    const std::array<std::uint32_t, 3> recordHandles = {
        0x15u, 0x302u, 0x303u};
    for (std::size_t i = 0; i < names.size(); ++i) {
        DRW_LType lineType;
        lineType.handle = lineHandles[i];
        lineType.name = names[i];
        lineType.xDictHandle = dictionaryHandles[i];
        lineType.appData.push_back({{102, std::string("{SCOPE_TEST")},
                                   {1, names[i]}, {330, std::string("0")},
                                   {102, std::string("}")}});
        t.expect(lineType.addExtData(std::make_unique<DRW_Variant>(
                     1001, std::string("LOCAL_HANDLE_APP")))
                     && lineType.addExtData(std::make_unique<DRW_Variant>(
                         1000, std::string("trailing"))),
                 "canonical linetype retains registered trailing XDATA");
        source.lineTypes.push_back(lineType);

        DRW_Dictionary dictionary;
        dictionary.handle = dictionaryHandles[i];
        dictionary.parentHandle = lineHandles[i];
        dictionary.hardOwner = i == 0 ? 1 : 0;
        dictionary.cloning = 1;
        DRW_Dictionary::Entry entry;
        entry.m_name = "ACAD_XREC_ROUNDTRIP";
        entry.m_handle = recordHandles[i];
        dictionary.m_entries.push_back(entry);
        if (i == 0) {
            t.expect(dictionary.addExtData(std::make_unique<DRW_Variant>(
                         1001, std::string("LOCAL_HANDLE_APP"))),
                     "extension dictionary begins registered XDATA application");
            auto xdataReference = std::make_unique<DRW_Variant>(
                1005, std::string("15"));
            t.expect(dictionary.addExtData(std::move(xdataReference)),
                     "extension dictionary accepts a typed XDATA handle");
        }
        source.dictionaries.push_back(dictionary);

        DRW_XRecord record;
        record.handle = recordHandles[i];
        record.parentHandle = dictionaryHandles[i];
        record.reactorHandles.push_back(dictionaryHandles[i]);
        record.m_dataEntries.emplace_back(102, std::string("EXTNAMES"));
        record.m_dataEntries.emplace_back(1, names[i]);
        record.m_dataEntries.emplace_back(2, names[i]);
        record.m_dataEntries.emplace_back(320, std::string("DEAD"));
        record.m_dataEntries.emplace_back(329, std::string("14"));
        source.xRecords.push_back(record);
    }
    auto line = std::make_unique<DRW_Line>();
    line->basePoint = DRW_Coord(1, 2, 3);
    line->secPoint = DRW_Coord(4, 6, 8);
    line->appData.push_back({{102, std::string("{SCOPE_TEST")},
                             {1, std::string("alpha")},
                             {330, std::string("0")},
                             {102, std::string("}")}});
    line->extData.push_back(std::make_shared<DRW_Variant>(
        1001, std::string("LOCAL_HANDLE_APP")));
    line->extData.push_back(std::make_shared<DRW_Variant>(
        1000, std::string("trailing")));
    source.mBlock->ent.push_back(line.release());

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch()
                           .count();
    const std::filesystem::path output = generatedOutput != nullptr
        ? *generatedOutput : std::filesystem::temp_directory_path()
            / ("libdxfrw-ltype-extension-" + std::to_string(nonce) + ".dxf");
    struct OutputCleanup {
        std::filesystem::path path;
        bool remove;
        ~OutputCleanup() {
            std::error_code error;
            if (remove)
                std::filesystem::remove(path, error);
        }
    } cleanup{output, generatedOutput == nullptr};

    dx_iface writerInterface;
    t.expect(writerInterface.fileExport(output.string(), version, binary,
                                        &source, false),
             "writer exports the canonical linetype extension graph");
    if (generatedOutput != nullptr || !std::filesystem::exists(output))
        return;

    FixtureInterface readerInterface;
    dx_data roundTrip;
    t.expect(readerInterface.fileImport(output.string(), &roundTrip, false),
             "R14 extension graph output reads through the public DXF path");
    t.expect(roundTrip.sourceVersion == DRW::AC1014,
             "R14 extension graph output keeps AC1014 version");
    for (std::size_t i = 0; i < names.size(); ++i) {
        const DRW_LType* lineType = nullptr;
        for (const DRW_LType& candidate : roundTrip.lineTypes) {
            if (candidate.name == names[i])
                lineType = &candidate;
        }
        t.expect(lineType != nullptr,
                 "canonical mandatory linetype survives R14 readback");
        if (lineType == nullptr)
            continue;
        const std::uint32_t outputDictionary = lineType->xDictHandle;
        t.expect(outputDictionary != 0
                     && (i == 0 ? outputDictionary != dictionaryHandles[i]
                                : outputDictionary == dictionaryHandles[i]),
                 "extension dictionary link applies only necessary remapping");

        const DRW_Dictionary* dictionary = nullptr;
        // FixtureInterface intercepts typed object callbacks for focused
        // inspection instead of forwarding them into dx_data.
        for (const DRW_Dictionary& candidate : readerInterface.dictionaries) {
            if (candidate.handle == outputDictionary)
                dictionary = &candidate;
        }
        t.expect(dictionary != nullptr,
                 "linetype extension dictionary object is emitted");
        if (dictionary == nullptr)
            continue;
        t.expect(dictionary->parentHandle == lineType->handle
                     && dictionary->m_entries.size() == 1
                     && dictionary->hardOwner == (i == 0 ? 1 : 0),
                 "extension dictionary owner, membership, and hard-owner flag survive");

        const DRW_XRecord* record = nullptr;
        for (const DRW_XRecord& candidate : readerInterface.xrecords) {
            if (!dictionary->m_entries.empty()
                && candidate.handle == dictionary->m_entries.front().m_handle)
                record = &candidate;
        }
        t.expect(record != nullptr,
                 "dictionary entry resolves to an emitted XRECORD");
        if (record == nullptr)
            continue;
        t.expect(record->parentHandle == dictionary->handle
                     && record->reactorHandles.size() == 1
                     && record->reactorHandles.front() == dictionary->handle,
                 "XRECORD owner and reactor references survive");
        t.expect(record->m_dataEntries.size() == 5
                     && record->m_dataEntries[0].code() == 102
                     && record->m_dataEntries[0].c_str() != nullptr
                     && std::string(record->m_dataEntries[0].c_str()) == "EXTNAMES"
                     && record->m_dataEntries[1].c_str() != nullptr
                     && std::string(record->m_dataEntries[1].c_str()) == names[i]
                     && record->m_dataEntries[2].c_str() != nullptr
                     && std::string(record->m_dataEntries[2].c_str()) == names[i],
                 "ordered XRECORD extension names survive R14 readback");
        if (record->m_dataEntries.size() == 5) {
            t.expect(record->m_dataEntries[3].code() == 320
                         && record->m_dataEntries[3].i64_val() == 0xDEAD
                         && record->m_dataEntries[4].code() == 329
                         && record->m_dataEntries[4].i64_val() == 0x14,
                     "arbitrary XRECORD handles need no closure target and ignore collisions");
        }
        if (i == 0) {
            std::uint32_t xdataHandle = 0;
            bool xdataHandleMatchesRecord = false;
            if (dictionary->extData.size() == 2
                && dictionary->extData[0] != nullptr
                && dictionary->extData[0]->code() == 1001
                && dictionary->extData[1] != nullptr
                && dictionary->extData[1]->c_str() != nullptr) {
                const char* value = dictionary->extData[1]->c_str();
                const char* end = value
                    + std::char_traits<char>::length(value);
                const auto parsed = std::from_chars(value, end, xdataHandle, 16);
                xdataHandleMatchesRecord = parsed.ec == std::errc{}
                    && parsed.ptr == end && xdataHandle == record->handle;
            }
            t.expect(xdataHandleMatchesRecord,
                     "XDATA handle follows the remapped XRECORD handle");
        }
    }
}

void testCanonicalLinetypeCommonScope(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const DRW::Version version : {DRW::AC1014, DRW::AC1015,
                                       DRW::AC1021, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-common-scope-" + std::to_string(nonce) + "-"
                   + std::to_string(static_cast<int>(version))
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    std::error_code error;
                    std::filesystem::remove(path, error);
                }
            } cleanup{path};
            testLinetypeExtensionGraphRoundTrip(t, &path, version, binary);
            std::vector<TableOwnerRecord> records;
            t.expect(readTableOwnerRecords(path, binary, records),
                     "canonical common-scope raw framing reaches EOF");
            int selected = 0;
            for (const auto& record : records) {
                if (record.kind != "LTYPE" && record.kind != "LINE")
                    continue;
                ++selected;
                const auto firstSubclass = std::find_if(
                    record.groups.begin(), record.groups.end(),
                    [](const auto& tag) { return tag.first == 100; });
                const auto app = std::find(record.groups.begin(), record.groups.end(),
                    std::make_pair(102, std::string("{SCOPE_TEST")));
                t.expect(app != record.groups.end() && app < firstSubclass,
                         "canonical linetype/LINE application data is in base scope");
                const auto xdata = std::find(record.groups.begin(), record.groups.end(),
                    std::make_pair(1001, std::string("LOCAL_HANDLE_APP")));
                t.expect(xdata != record.groups.end() && xdata > firstSubclass
                             && record.groups.end() - xdata == 2
                             && (xdata + 1)->first == 1000
                             && (xdata + 1)->second == "trailing",
                         "canonical linetype/LINE XDATA remains trailing");
                if (record.kind == "LTYPE") {
                    const auto xdict = std::find(record.groups.begin(), record.groups.end(),
                        std::make_pair(102, std::string("{ACAD_XDICTIONARY")));
                    t.expect(xdict != record.groups.end() && xdict < firstSubclass,
                             "mandatory linetype extension dictionary precedes subclasses");
                }
            }
            t.expect(selected == 4,
                     "common-scope graph covers all three mandatory linetypes and LINE");
        }
    }
}

std::vector<std::uint8_t> typedObjectCommonBinaryPayload() {
    std::vector<std::uint8_t> payload(300u);
    for (std::size_t i = 0; i < payload.size(); ++i)
        payload[i] = static_cast<std::uint8_t>((i * 29u + 17u) & 0xFFu);
    return payload;
}

bool generateTypedObjectCommonGraphs(const std::filesystem::path& output,
                                     DRW::Version version, bool binary) {
    class CommonObjectInterface final : public dx_iface {
    public:
        bool emitted{true};
        void prepareWrite(dxfRW& writer) {
            writer.setRootDictEntries({{"COMMON_SCALE", "800"},
                                       {"COMMON_VARIABLE", "810"}});
            // Explicit caller-provided translations, not automatic source
            // identity planning or qualification of the converter's closure.
            writer.setHandleRemap({{0x1110u, 0x800u}, {0x2110u, 0x802u},
                                   {0x1111u, 0x810u}, {0x2111u, 0x812u}});
        }
        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
        }
        void writeObjects() override {
            for (int branch = 0; branch < 2; ++branch) {
                const std::uint32_t root = branch == 0 ? 0x800u : 0x810u;
                DRW_Dictionary dictionary;
                dictionary.handle = root;
                dictionary.parentHandle = 0xCu;
                dictionary.hardOwner = 1;
                dictionary.m_entries.push_back({"LEAF", root + 1u});
                emitted = dxfW->writeDictionary(&dictionary) && emitted;

                const auto common = [branch, root](auto& leaf) {
                    leaf.handle = root + 1u;
                    leaf.parentHandle = root;
                    leaf.name = "COMMON_LEAF";
                    leaf.reactorHandles = {0x1110u + static_cast<std::uint32_t>(branch)};
                    leaf.xDictHandle = 0x2110u + static_cast<std::uint32_t>(branch);
                    leaf.appData.push_back({{102, std::string("{OBJECT_META")},
                        {1, std::string("alpha")}, {70, 7},
                        {330, branch == 0 ? std::string("1110") : std::string("1111")},
                        {320, std::string("DEAD")}, {102, std::string("}")}});
                    if (branch == 1) {
                        leaf.appData.push_back({{102, std::string("ACAD_REACTORS")},
                            {330, std::string("1111")}, {102, std::string("}")}});
                        leaf.appData.push_back({{102, std::string("ACAD_XDICTIONARY")},
                            {360, std::string("2111")}, {102, std::string("}")}});
                    }
                    return leaf.addExtData(std::make_unique<DRW_Variant>(
                               1001, std::string("OBJECT_META_APP")))
                        && leaf.addExtData(std::make_unique<DRW_Variant>(
                               1000, std::string("trailing")));
                };
                if (branch == 0) {
                    DRW_Scale leaf;
                    leaf.paperUnits = 2.0;
                    leaf.drawingUnits = 5.0;
                    emitted = common(leaf) && dxfW->writeScale(&leaf) && emitted;
                } else {
                    DRW_DictionaryVar leaf;
                    leaf.m_value = "COMMON_VALUE";
                    emitted = common(leaf) && dxfW->writeDictionaryVar(&leaf) && emitted;
                }
                DRW_Dictionary extension;
                extension.handle = root + 2u;
                extension.parentHandle = root + 1u;
                extension.hardOwner = 1;
                extension.m_entries.push_back({"SENTINEL", root + 3u});
                emitted = dxfW->writeDictionary(&extension) && emitted;
                DRW_XRecord record;
                record.handle = root + 3u;
                record.parentHandle = root + 2u;
                record.m_cloning = 1;
                record.m_dataEntries = {{102, std::string("EXTNAMES")},
                    {1, std::string("ordered-body")}};
                record.m_dataEntries.emplace_back(
                    310, typedObjectCommonBinaryPayload());
                record.m_dataEntries.emplace_back(320, std::string("DEAD"));
                emitted = dxfW->writeXRecord(&record) && emitted;
            }
        }
    } interface_;
    dxfRW writer(output.string().c_str());
    dx_data source;
    interface_.dxfW = &writer;
    interface_.cData = &source;
    interface_.currentBlock = source.mBlock;
    interface_.prepareWrite(writer);
    DRW_AppId application;
    application.name = "OBJECT_META_APP";
    source.appIds.push_back(application);
    for (const char* kind : {"SCALE", "DICTIONARYVAR"}) {
        DRW_Class definition;
        if (!dxfRW::dxfClassForRecordName(kind, definition))
            return false;
        definition.instanceCount = 1;
        source.dxfClasses.push_back(definition);
    }
    return writer.write(&interface_, version, binary)
        && interface_.emitted;
}

void testTypedObjectCommonGraphs(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-object-common-" + std::to_string(nonce) + "-"
                   + std::to_string(static_cast<int>(version))
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    std::error_code error;
                    std::filesystem::remove(path, error);
                }
            } cleanup{path};
            t.expect(generateTypedObjectCommonGraphs(path, version, binary),
                     "two explicitly mapped common-object graphs export");
            FixtureInterface reader;
            dx_data readback;
            t.expect(reader.fileImport(path.string(), &readback, false),
                     "closed common-object graphs read through public callbacks");
            t.expect(reader.scales.size() == 1 && reader.dictionaryVars.size() == 1,
                     "both graph leaves reach their typed callbacks exactly once");
            const auto checkLeaf = [&t, &reader](const auto& leaf, std::uint32_t root) {
                t.expect(leaf.handle == root + 1u && leaf.parentHandle == root
                             && leaf.reactorHandles == std::vector<std::uint32_t>{root}
                             && leaf.xDictHandle == root + 2u && leaf.appData.size() == 3,
                         "common metadata carries translated existing identities once");
                t.expect(leaf.extData.size() == 2 && leaf.extData[0]->code() == 1001
                             && leaf.extData[1]->code() == 1000
                             && std::string(leaf.extData[1]->c_str()) == "trailing",
                         "closed graph leaf preserves trailing registered XDATA");
                const auto extension = std::find_if(reader.dictionaries.begin(),
                    reader.dictionaries.end(), [root](const auto& d) { return d.handle == root + 2u; });
                t.expect(extension != reader.dictionaries.end()
                             && extension->parentHandle == leaf.handle
                             && extension->m_entries.size() == 1
                             && extension->m_entries.front().m_handle == root + 3u,
                         "leaf extension resolves to its owned dictionary and child");
                const auto record = std::find_if(reader.xrecords.begin(), reader.xrecords.end(),
                    [root](const auto& r) { return r.handle == root + 3u; });
                const std::vector<std::uint8_t> expectedBinary =
                    typedObjectCommonBinaryPayload();
                std::vector<std::uint8_t> actualBinary;
                bool binaryChunksMatch = record != reader.xrecords.end()
                    && record->m_dataEntries.size() == 6u;
                if (binaryChunksMatch) {
                    for (std::size_t i = 2; i <= 4; ++i) {
                        const DRW_Variant& chunk = record->m_dataEntries[i];
                        const std::vector<std::uint8_t>* bytes = chunk.binary();
                        if (chunk.code() != 310
                            || chunk.type() != DRW_Variant::BINARY
                            || bytes == nullptr
                            || bytes->size() != (i == 4u ? 46u : 127u)) {
                            binaryChunksMatch = false;
                            break;
                        }
                        actualBinary.insert(actualBinary.end(),
                                            bytes->begin(), bytes->end());
                    }
                    binaryChunksMatch = binaryChunksMatch
                        && actualBinary == expectedBinary;
                }
                t.expect(record != reader.xrecords.end() && record->parentHandle == root + 2u
                             && record->m_dataEntries.size() == 6
                             && record->m_dataEntries[0].code() == 102
                             && record->m_dataEntries[1].code() == 1
                             && binaryChunksMatch
                             && record->m_dataEntries[5].code() == 320,
                         "closed graph preserves XRECORD binary chunk order, payload, and following arbitrary handle");
            };
            if (reader.scales.size() == 1)
                checkLeaf(reader.scales.front(), 0x800u);
            if (reader.dictionaryVars.size() == 1)
                checkLeaf(reader.dictionaryVars.front(), 0x810u);
        }
    }
}

void testTypedDataLinkWriter(TestContext& t) {
    class TypedDataLinkWriter final : public dx_iface {
    public:
        DRW_DataLink dataLink;
        bool emitted {false};

        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
            dxfW->setHandleRemap({{0x700u, 0x1700u},
                                  {0x701u, 0x1701u}});
        }

        void writeObjects() override {
            emitted = dxfW != nullptr && dxfW->writeDataLink(&dataLink);
        }
    };

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-datalink-writer-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{path};

        TypedDataLinkWriter writer;
        writer.dataLink.handle = 0x700u;
        writer.dataLink.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        writer.dataLink.m_dataAdapter = "EXCEL";
        writer.dataLink.m_description = "typed data link";
        writer.dataLink.m_tooltip = "typed tooltip";
        writer.dataLink.m_connectionString = "inert://generated-control.xlsx";
        writer.dataLink.m_option = 7;
        writer.dataLink.m_updateOption = 511;
        writer.dataLink.m_value92 = -3;
        writer.dataLink.m_year = 2026;
        writer.dataLink.m_month = 10;
        writer.dataLink.m_day = 30;
        writer.dataLink.m_hour = 23;
        writer.dataLink.m_minute = 59;
        writer.dataLink.m_seconds = 1;
        writer.dataLink.m_milliseconds = 250;
        writer.dataLink.m_pathOption = 3;
        writer.dataLink.m_value93 = 19;
        writer.dataLink.m_updateStatus = "ready";
        writer.dataLink.m_customDataCount = 2;
        writer.dataLink.m_customData.push_back(
            {0x701u, "generated custom target"});

        const std::string sentinel = "preserve destination on refusal";
        {
            std::ofstream output(path, std::ios::binary);
            output.write(sentinel.data(),
                         static_cast<std::streamsize>(sentinel.size()));
        }
        dx_data source;
        const bool refused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream preservedInput(path, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        t.expect(refused && preserved == sentinel,
                 "DATALINK count mismatch refuses atomically and preserves the destination");

        writer.dataLink.m_customDataCount = 1;
        const bool exported = writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        FixtureInterface reader;
        dx_data readback;
        const bool imported = exported
            && reader.fileImport(path.string(), &readback, false);
        t.expect(exported && writer.emitted && imported
                     && readback.dataLinks.size() == 1u,
                 "typed DATALINK writer exports and reads back through the public callback");
        if (readback.dataLinks.size() == 1u) {
            const DRW_DataLink& value = readback.dataLinks.front();
            t.expect(value.handle == 0x1700u
                         && value.parentHandle
                             == DRW::DwgNamedObjectsDictionaryHandle
                         && value.m_dataAdapter == "EXCEL"
                         && value.m_description == "typed data link"
                         && value.m_tooltip == "typed tooltip"
                         && value.m_connectionString
                             == "inert://generated-control.xlsx"
                         && value.m_option == 7 && value.m_updateOption == 511
                         && value.m_value92 == -3 && value.m_year == 2026
                         && value.m_month == 10 && value.m_day == 30
                         && value.m_hour == 23 && value.m_minute == 59
                         && value.m_seconds == 1 && value.m_milliseconds == 250
                         && value.m_pathOption == 3 && value.m_value93 == 19
                         && value.m_updateStatus == "ready"
                         && value.m_customDataCount == 1
                         && value.m_customData.size() == 1u
                         && value.m_customData.front().m_targetHandle == 0x1701u
                         && value.m_customData.front().m_text
                             == "generated custom target",
                     "DATALINK fields, owner, and remapped custom target round-trip exactly");
        }
    }
}

void populateTableContentBlockGrid(
        dx_data& source, const std::array<std::uint32_t, 2>& blockRecordHandles,
        std::uint32_t attributeDefinitionHandle,
        const std::array<std::string, 2>& blockNames) {
    for (std::size_t index = 0; index < blockNames.size(); ++index) {
        DRW_Block_Record record;
        record.handle = blockRecordHandles[index];
        record.parentHandle = 0x1u;
        record.name = blockNames[index];
        source.blockRecords.push_back(record);

        auto* block = new dx_ifaceBlock();
        block->handle = static_cast<std::uint32_t>(0x820u + index);
        block->parentHandle = record.handle;
        block->name = record.name;
        if (index == 0u) {
            auto* definition = new DRW_Attdef();
            definition->handle = attributeDefinitionHandle;
            definition->parentHandle = record.handle;
            definition->tag = "GRID_BLOCK_A_TAG";
            definition->text = "grid block default";
            block->ent.push_back(definition);
        }
        source.blocks.push_back(block);
    }

    DRW_TableContentObject table;
    table.handle = 0x830u;
    table.m_parseComplete = true;
    table.m_semanticContentComplete = true;
    table.m_content.m_name = "block content grid";
    table.m_content.m_description =
        "block-backed cells with a mixed scalar prefix and attribute";
    table.m_content.m_columns.resize(2u);
    table.m_content.m_columns[0].m_name = "Left";
    table.m_content.m_columns[1].m_name = "Right";
    table.m_content.m_rows.resize(2u);
    for (DRW_TableRow& row : table.m_content.m_rows)
        row.m_cells.resize(2u);
    const auto setBlockCell = [&table](std::size_t row,
            std::size_t column, std::uint32_t blockRecord) {
        DRW_TableCellContent content;
        content.m_type = 4;
        content.m_handle = blockRecord;
        table.m_content.m_rows[row].m_cells[column].m_contents.push_back(
            std::move(content));
    };
    const auto setTextCell = [&table](std::size_t row,
            std::size_t column, const std::string& text) {
        DRW_TableCellContent content;
        content.m_type = 1;
        content.m_text = text;
        content.m_value.m_dataType = 4;
        content.m_value.m_value.addString(1, text);
        table.m_content.m_rows[row].m_cells[column].m_contents.push_back(
            std::move(content));
    };
    setTextCell(0u, 0u, "scalar before block content");
    setBlockCell(0u, 0u, blockRecordHandles[0]);
    DRW_TableCellAttribute gridAttribute;
    gridAttribute.m_attdefHandle = attributeDefinitionHandle;
    gridAttribute.m_index = 1;
    gridAttribute.m_text = "grid block attribute";
    gridAttribute.m_contentIndex = 1u;
    table.m_content.m_rows[0].m_cells[0].m_attributes.push_back(
        gridAttribute);
    setTextCell(0u, 1u, "scalar between blocks");
    setTextCell(1u, 0u, "second row scalar");
    setBlockCell(1u, 1u, blockRecordHandles[1]);
    source.tableContents.push_back(std::move(table));

    DRW_TableContentObject repeatedBlockTable;
    repeatedBlockTable.handle = 0x832u;
    repeatedBlockTable.m_parseComplete = true;
    repeatedBlockTable.m_semanticContentComplete = true;
    repeatedBlockTable.m_content.m_name =
        "repeated block content cell";
    repeatedBlockTable.m_content.m_description =
        "two identical block references followed by a string";
    repeatedBlockTable.m_content.m_columns.resize(2u);
    repeatedBlockTable.m_content.m_columns[0].m_name = "Blocks";
    repeatedBlockTable.m_content.m_columns[1].m_name = "Scalar";
    repeatedBlockTable.m_content.m_rows.resize(1u);
    repeatedBlockTable.m_content.m_rows[0].m_cells.resize(2u);
    DRW_TableCell& repeatedBlockCell =
        repeatedBlockTable.m_content.m_rows[0].m_cells[0];
    for (std::size_t index = 0u; index < 2u; ++index) {
        DRW_TableCellContent blockContent;
        blockContent.m_type = 4;
        blockContent.m_handle = blockRecordHandles[0];
        repeatedBlockCell.m_contents.push_back(std::move(blockContent));
    }
    DRW_TableCellContent repeatedBlockText;
    repeatedBlockText.m_type = 1;
    repeatedBlockText.m_text = "Cell with 2 blocks";
    repeatedBlockText.m_value.m_dataType = 4;
    repeatedBlockText.m_value.m_value.addString(
        1, repeatedBlockText.m_text);
    repeatedBlockCell.m_contents.push_back(std::move(repeatedBlockText));
    DRW_TableCell& repeatedScalarCell =
        repeatedBlockTable.m_content.m_rows[0].m_cells[1];
    DRW_TableCellContent repeatedScalar;
    repeatedScalar.m_type = 1;
    repeatedScalar.m_text = "plain peer cell";
    repeatedScalar.m_value.m_dataType = 4;
    repeatedScalar.m_value.m_value.addString(1, repeatedScalar.m_text);
    repeatedScalarCell.m_contents.push_back(std::move(repeatedScalar));
    source.tableContents.push_back(std::move(repeatedBlockTable));

}

template <typename IntegerFieldEquals, typename HandleFieldValue>
bool verifyRepeatedTableContentBlockWire(
        const std::vector<std::pair<int, std::string>>& outputFields,
        const DRW_TableContentObject* emittedRepeatedBlockTable,
        const std::array<std::uint32_t, 2>& emittedBlockRecords,
        const IntegerFieldEquals& integerFieldEquals,
        const HandleFieldValue& handleFieldValue) {
    bool exactRepeatedBlockContentWire = false;
    if (emittedRepeatedBlockTable != nullptr) {
        std::size_t repeatedBegin = outputFields.size();
        std::size_t repeatedEnd = outputFields.size();
        for (std::size_t index = 0u; index + 1u < outputFields.size();
             ++index) {
            if (outputFields[index]
                    != std::make_pair(0, std::string("TABLECONTENT")))
                continue;
            std::uint32_t candidateHandle = 0u;
            if (!handleFieldValue(outputFields, index + 1u, 5,
                    candidateHandle)
                || candidateHandle != emittedRepeatedBlockTable->handle)
                continue;
            repeatedBegin = index + 1u;
            repeatedEnd = repeatedBegin;
            while (repeatedEnd < outputFields.size()
                && outputFields[repeatedEnd].first != 0)
                ++repeatedEnd;
            break;
        }
        std::vector<std::uint32_t> repeatedWireTargets;
        std::size_t repeatedScalarCount = 0u;
        bool exactRepeatedBlockContentCount = false;
        exactRepeatedBlockContentWire = repeatedBegin < repeatedEnd;
        if (exactRepeatedBlockContentWire) {
            for (std::size_t index = repeatedBegin;
                 index + 1u < repeatedEnd; ++index) {
                if (outputFields[index]
                        != std::make_pair(1,
                            std::string(
                                "LINKEDTABLEDATACELL_BEGIN")))
                    continue;
                for (std::size_t member = index + 1u;
                     member < repeatedEnd; ++member) {
                    if (outputFields[member]
                        == std::make_pair(302,
                            std::string("CONTENT")))
                        break;
                    if (outputFields[member].first == 95) {
                        exactRepeatedBlockContentCount =
                            integerFieldEquals(outputFields[member],
                                95, 3);
                        break;
                    }
                }
                break;
            }
            std::size_t contentCount = 0u;
            for (std::size_t index = repeatedBegin;
                 index + 2u < repeatedEnd; ++index) {
                if (outputFields[index]
                        != std::make_pair(302,
                            std::string("CONTENT"))
                    || outputFields[index + 1u]
                        != std::make_pair(1,
                            std::string("CELLCONTENT_BEGIN")))
                    continue;
                ++contentCount;
                if (!integerFieldEquals(outputFields[index + 2u],
                        90, contentCount < 3u ? 4 : 1)) {
                    exactRepeatedBlockContentWire = false;
                    break;
                }
                if (contentCount < 3u) {
                    std::uint32_t target = 0u;
                    if (index + 4u >= repeatedEnd
                        || !handleFieldValue(outputFields, index + 3u,
                            340, target)
                        || !integerFieldEquals(outputFields[index + 4u],
                            91, 0)) {
                        exactRepeatedBlockContentWire = false;
                        break;
                    }
                    repeatedWireTargets.push_back(target);
                } else {
                    const std::string expectedText = contentCount == 3u
                        ? "Cell with 2 blocks" : "plain peer cell";
                    bool foundExpectedText = false;
                    for (std::size_t member = index + 3u;
                         member < repeatedEnd
                            && outputFields[member]
                                != std::make_pair(302,
                                    std::string("CONTENT"));
                         ++member) {
                        foundExpectedText = foundExpectedText
                            || outputFields[member]
                                == std::make_pair(1,
                                    expectedText);
                    }
                    if (!foundExpectedText) {
                        exactRepeatedBlockContentWire = false;
                        break;
                    }
                    ++repeatedScalarCount;
                }
            }
            exactRepeatedBlockContentWire =
                exactRepeatedBlockContentWire
                && exactRepeatedBlockContentCount
                && contentCount == 4u
                && repeatedScalarCount == 2u
                && repeatedWireTargets.size() == 2u
                && repeatedWireTargets[0] == emittedBlockRecords[0]
                && repeatedWireTargets[1] == emittedBlockRecords[0];
        }
    }

    return exactRepeatedBlockContentWire;
}

void testTableContentMultiCellBlockReferences(TestContext& t) {
    const auto integerFieldEquals = [](
            const std::pair<int, std::string>& field,
            int code, long long expected) {
        if (field.first != code)
            return false;
        try {
            std::size_t parsed = 0u;
            const long long value = std::stoll(field.second, &parsed, 10);
            return parsed == field.second.size() && value == expected;
        } catch (...) {
            return false;
        }
    };
    const auto handleFieldValue = [](
            const std::vector<std::pair<int, std::string>>& fields,
            std::size_t index, int code, std::uint32_t& value) {
        if (index >= fields.size() || fields[index].first != code)
            return false;
        try {
            std::size_t parsed = 0u;
            const unsigned long result = std::stoul(
                fields[index].second, &parsed, 16);
            if (parsed != fields[index].second.size()
                || result > std::numeric_limits<std::uint32_t>::max())
                return false;
            value = static_cast<std::uint32_t>(result);
            return true;
        } catch (...) {
            return false;
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-tablecontent-block-grid-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{path};

        dx_data source;
        const std::array<std::uint32_t, 2> blockRecordHandles = {
            0x810u, 0x811u};
        const std::uint32_t attributeDefinitionHandle = 0x840u;
        const std::array<std::string, 2> blockNames = {
            "TABLE_GRID_BLOCK_A", "TABLE_GRID_BLOCK_B"};
        populateTableContentBlockGrid(
            source, blockRecordHandles, attributeDefinitionHandle, blockNames);

        const std::string sentinel = "table block-grid sentinel\n";
        const auto readFileBytes = [](const std::filesystem::path& file) {
            std::ifstream input(file, std::ios::binary);
            return std::string((std::istreambuf_iterator<char>(input)),
                               std::istreambuf_iterator<char>());
        };
        {
            std::ofstream output(path, std::ios::binary);
            output << sentinel;
        }
        dx_iface writer;
        DRW_TableCell& firstBlockCell = source.tableContents.front()
            .m_content.m_rows[0].m_cells[0];
        DRW_TableCellContent& firstBlockContent =
            firstBlockCell.m_contents.back();
        firstBlockContent.m_handle = 0x7FFFu;
        const bool missingBlockRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        const std::string missingPreserved = readFileBytes(path);
        firstBlockContent.m_handle = blockRecordHandles[0];

        DRW_TableCellContent& secondRepeatedBlockContent =
            source.tableContents.back().m_content.m_rows[0]
                .m_cells[0].m_contents[1];
        secondRepeatedBlockContent.m_handle = 0x7FFEu;
        const bool missingRepeatedBlockRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        const std::string missingRepeatedPreserved = readFileBytes(path);
        secondRepeatedBlockContent.m_handle = blockRecordHandles[0];

        const std::uint32_t originalOwner = source.blocks.front()->parentHandle;
        source.blocks.front()->parentHandle = blockRecordHandles[1];
        const bool wrongOwnerRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        const std::string wrongOwnerPreserved = readFileBytes(path);
        source.blocks.front()->parentHandle = originalOwner;

        DRW_TableCellAttribute& firstBlockAttribute =
            firstBlockCell.m_attributes.front();
        firstBlockAttribute.m_attdefHandle = 0x7FFFu;
        const bool missingAttdefRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        const std::string missingAttdefPreserved = readFileBytes(path);
        firstBlockAttribute.m_attdefHandle = attributeDefinitionHandle;

        DRW_Attdef* sourceAttributeDefinition = nullptr;
        for (DRW_Entity* entity : source.blocks.front()->ent) {
            auto* definition = dynamic_cast<DRW_Attdef*>(entity);
            if (definition != nullptr
                && definition->handle == attributeDefinitionHandle)
                sourceAttributeDefinition = definition;
        }
        const std::uint32_t originalAttributeOwner =
            sourceAttributeDefinition == nullptr
                ? 0u : sourceAttributeDefinition->parentHandle;
        if (sourceAttributeDefinition != nullptr)
            sourceAttributeDefinition->parentHandle = blockRecordHandles[1];
        const bool wrongAttdefOwnerRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        const std::string wrongAttdefOwnerPreserved = readFileBytes(path);
        if (sourceAttributeDefinition != nullptr)
            sourceAttributeDefinition->parentHandle = originalAttributeOwner;

        const bool exported = writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);

        FixtureInterface reader;
        dx_data readback;
        const bool imported = exported
            && reader.fileImport(path.string(), &readback, false);
        const auto outputFields = materialBodyControls::physicalTags(path, binary);
        const DRW_TableContentObject* emittedTable = nullptr;
        const DRW_TableContentObject* emittedRepeatedBlockTable = nullptr;
        for (const DRW_TableContentObject& candidate : readback.tableContents) {
            if (candidate.m_content.m_name == "block content grid")
                emittedTable = &candidate;
            if (candidate.m_content.m_name
                == "repeated block content cell")
                emittedRepeatedBlockTable = &candidate;
        }
        std::array<std::uint32_t, 2> emittedBlockRecords = {};
        std::array<std::uint32_t, 2> emittedAttributeDefinitions = {};
        std::array<bool, 2> emittedBlocks = {};
        for (std::size_t index = 0; index < blockNames.size(); ++index) {
            std::size_t recordCount = 0u;
            for (std::size_t fieldIndex = 0u;
                 fieldIndex < outputFields.size(); ++fieldIndex) {
                if (outputFields[fieldIndex]
                    != std::make_pair(0, std::string("BLOCK_RECORD")))
                    continue;
                std::size_t end = fieldIndex + 1u;
                while (end < outputFields.size()
                    && outputFields[end].first != 0)
                    ++end;
                bool matchingName = false;
                std::uint32_t candidateHandle = 0u;
                for (std::size_t member = fieldIndex + 1u; member < end;
                     ++member) {
                    matchingName = matchingName
                        || outputFields[member]
                            == std::make_pair(2, blockNames[index]);
                    if (outputFields[member].first == 5)
                        handleFieldValue(outputFields, member, 5,
                                         candidateHandle);
                }
                if (!matchingName || candidateHandle == 0u)
                    continue;
                emittedBlockRecords[index] = candidateHandle;
                ++recordCount;
            }
            std::size_t blockCount = 0u;
            for (const dx_ifaceBlock* block : readback.blocks) {
                if (block == nullptr || block->name != blockNames[index])
                    continue;
                emittedBlocks[index] = block->parentHandle
                    == emittedBlockRecords[index];
                for (const DRW_Entity* entity : block->ent) {
                    const auto* definition =
                        dynamic_cast<const DRW_Attdef*>(entity);
                    if (definition != nullptr
                        && definition->tag == "GRID_BLOCK_A_TAG")
                        emittedAttributeDefinitions[index] =
                            definition->handle;
                }
                ++blockCount;
            }
            t.expect(recordCount == 1u && blockCount == 1u
                         && emittedBlocks[index]
                         && (index == 0u
                             ? emittedAttributeDefinitions[index] != 0u
                             : emittedAttributeDefinitions[index] == 0u),
                     "TABLECONTENT block-cell target has one emitted BLOCK_RECORD and owned BLOCK");
        }

        std::vector<std::uint32_t> wireBlockTargets;
        std::size_t tableBegin = outputFields.size();
        std::size_t tableEnd = outputFields.size();
        if (emittedTable != nullptr) {
            for (std::size_t index = 0u; index + 1u < outputFields.size();
                 ++index) {
                if (outputFields[index]
                        != std::make_pair(0, std::string("TABLECONTENT")))
                    continue;
                std::uint32_t candidateHandle = 0u;
                if (!handleFieldValue(outputFields, index + 1u, 5,
                        candidateHandle)
                    || candidateHandle != emittedTable->handle)
                    continue;
                tableBegin = index + 1u;
                tableEnd = tableBegin;
                while (tableEnd < outputFields.size()
                    && outputFields[tableEnd].first != 0)
                    ++tableEnd;
                break;
            }
        }
        bool exactBlockContentWire = tableBegin < tableEnd;
        if (exactBlockContentWire) {
            for (std::size_t index = tableBegin; index + 5u < tableEnd;
                 ++index) {
                if (outputFields[index]
                        != std::make_pair(302, std::string("CONTENT"))
                    || outputFields[index + 1u]
                        != std::make_pair(1,
                            std::string("CELLCONTENT_BEGIN"))
                    || !integerFieldEquals(outputFields[index + 2u], 90, 4))
                    continue;
                std::uint32_t target = 0u;
                if (!handleFieldValue(outputFields, index + 3u, 340, target)
                    || outputFields[index + 4u].first != 91) {
                    exactBlockContentWire = false;
                    break;
                }
                if (!integerFieldEquals(outputFields[index + 4u], 91,
                        target == emittedBlockRecords[0] ? 1 : 0)) {
                    exactBlockContentWire = false;
                    break;
                }
                if (target == emittedBlockRecords[0]) {
                    std::uint32_t attdefTarget = 0u;
                    exactBlockContentWire = index + 8u < tableEnd
                        && handleFieldValue(outputFields, index + 5u, 330,
                            attdefTarget)
                        && attdefTarget == emittedAttributeDefinitions[0]
                        && outputFields[index + 6u]
                            == std::make_pair(301,
                                std::string("grid block attribute"))
                        && integerFieldEquals(outputFields[index + 7u],
                            92, 1)
                        && outputFields[index + 8u]
                            == std::make_pair(309,
                                std::string("CELLCONTENT_END"));
                } else if (target == emittedBlockRecords[1]) {
                    exactBlockContentWire = outputFields[index + 5u]
                        == std::make_pair(309,
                            std::string("CELLCONTENT_END"));
                } else {
                    exactBlockContentWire = false;
                }
                if (!exactBlockContentWire)
                    break;
                wireBlockTargets.push_back(target);
            }
        }
        exactBlockContentWire = exactBlockContentWire
            && wireBlockTargets.size() == 2u
            && wireBlockTargets[0] == emittedBlockRecords[0]
            && wireBlockTargets[1] == emittedBlockRecords[1];

        const bool exactRepeatedBlockContentWire =
            verifyRepeatedTableContentBlockWire(
                outputFields, emittedRepeatedBlockTable, emittedBlockRecords,
                integerFieldEquals, handleFieldValue);

        bool typedGridReadback = false;
        if (emittedTable != nullptr && emittedBlocks[0] && emittedBlocks[1]
            && emittedTable->m_content.m_rows.size() == 2u
            && emittedTable->m_content.m_columns.size() == 2u) {
            const DRW_TableCell& firstBlockCell =
                emittedTable->m_content.m_rows[0].m_cells[0];
            const DRW_TableCell& secondBlockCell =
                emittedTable->m_content.m_rows[1].m_cells[1];
            const DRW_TableCell& firstScalarCell =
                emittedTable->m_content.m_rows[0].m_cells[1];
            const DRW_TableCell& secondScalarCell =
                emittedTable->m_content.m_rows[1].m_cells[0];
            typedGridReadback = firstBlockCell.m_contents.size() == 2u
                && firstBlockCell.m_contents.front().m_type == 1
                && firstBlockCell.m_contents.front().m_text
                    == "scalar before block content"
                && firstBlockCell.m_contents.back().m_type == 4
                && firstBlockCell.m_contents.back().m_handle
                    == emittedBlockRecords[0]
                && firstBlockCell.m_attributes.size() == 1u
                && firstBlockCell.m_attributes.front().m_attdefHandle
                    == emittedAttributeDefinitions[0]
                && firstBlockCell.m_attributes.front().m_contentIndex == 1u
                && firstBlockCell.m_attributes.front().m_index == 1
                && firstBlockCell.m_attributes.front().m_text
                    == "grid block attribute"
                && secondBlockCell.m_contents.size() == 1u
                && secondBlockCell.m_contents.front().m_type == 4
                && secondBlockCell.m_contents.front().m_handle
                    == emittedBlockRecords[1]
                && secondBlockCell.m_attributes.empty()
                && firstScalarCell.m_contents.size() == 1u
                && firstScalarCell.m_contents.front().m_text
                    == "scalar between blocks"
                && secondScalarCell.m_contents.size() == 1u
                && secondScalarCell.m_contents.front().m_text
                    == "second row scalar";
        }
        bool typedRepeatedBlockReadback = false;
        if (emittedRepeatedBlockTable != nullptr
            && emittedBlockRecords[0] != 0u
            && emittedRepeatedBlockTable->m_content.m_rows.size() == 1u
            && emittedRepeatedBlockTable->m_content.m_columns.size() == 2u) {
            const DRW_TableRow& repeatedRow =
                emittedRepeatedBlockTable->m_content.m_rows.front();
            if (repeatedRow.m_cells.size() == 2u) {
                const DRW_TableCell& repeatedCell = repeatedRow.m_cells[0];
                const DRW_TableCell& scalarCell = repeatedRow.m_cells[1];
                typedRepeatedBlockReadback =
                    repeatedCell.m_contents.size() == 3u
                    && repeatedCell.m_attributes.empty()
                    && repeatedCell.m_contents[0].m_type == 4
                    && repeatedCell.m_contents[0].m_handle
                        == emittedBlockRecords[0]
                    && repeatedCell.m_contents[1].m_type == 4
                    && repeatedCell.m_contents[1].m_handle
                        == emittedBlockRecords[0]
                    && repeatedCell.m_contents[2].m_type == 1
                    && repeatedCell.m_contents[2].m_text
                        == "Cell with 2 blocks"
                    && scalarCell.m_contents.size() == 1u
                    && scalarCell.m_contents.front().m_type == 1
                    && scalarCell.m_contents.front().m_text
                        == "plain peer cell";
            }
        }
        t.expect(missingBlockRefused && missingPreserved == sentinel
                     && wrongOwnerRefused
                     && wrongOwnerPreserved == sentinel
                     && missingAttdefRefused
                     && missingAttdefPreserved == sentinel
                     && wrongAttdefOwnerRefused
                     && wrongAttdefOwnerPreserved == sentinel,
                 "TABLECONTENT block-grid reference and ATTDEF failures preserve the destination");
        t.expect(missingRepeatedBlockRefused
                     && missingRepeatedPreserved == sentinel,
                 "TABLECONTENT repeated-block missing target refuses before replacing output");
        t.expect(exported && imported,
                 binary ? "binary TABLECONTENT block grids export and read back"
                        : "ASCII TABLECONTENT block grids export and read back");
        t.expect(exactBlockContentWire && typedGridReadback,
                 "TABLECONTENT attributed block grid preserves exact wire references and typed readback");
        t.expect(exactRepeatedBlockContentWire,
                 binary
                     ? "binary TABLECONTENT repeated-block cell preserves exact wire order"
                     : "ASCII TABLECONTENT repeated-block cell preserves exact wire order");
        t.expect(typedRepeatedBlockReadback,
                 "TABLECONTENT repeated-block cell preserves typed readback");
    }
}
}
