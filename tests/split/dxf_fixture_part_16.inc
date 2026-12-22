namespace {
void testDxfWriteBlockRemapPhase(TestContext& t) {
    constexpr std::uint32_t sourceBlockRecord = 0xA200u;
    constexpr std::uint32_t dictionaryHandle = 0xB100u;
    constexpr std::uint32_t callerOverride = 0xC100u;
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-block-remap-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};

    class BlockRemapWriter final : public dx_iface {
    public:
        void writeBlockRecords() override {
            precollected = dxfW->writeBlockRecord("MappedBlock");
            if (registerTooEarly)
                dxfW->addDxfWriteHandleRemap(sourceHandle, 0x555u);
        }

        void writeBlocks() override {
            const auto target = dxfW->getBlockRecordHandleToWrite("MappedBlock");
            targetHandle = target;
            beforeRegistration = dxfW->remapHandle(sourceHandle);
            if (registerMapping) {
                const std::uint32_t source = invalidSource ? 0u : sourceHandle;
                const std::uint32_t emitted = invalidTarget ? 0u : target;
                dxfW->addDxfWriteHandleRemap(source, emitted);
                if (duplicate)
                    dxfW->addDxfWriteHandleRemap(sourceHandle, target);
                if (conflict)
                    dxfW->addDxfWriteHandleRemap(sourceHandle, target + 1u);
            }
            afterRegistration = dxfW->remapHandle(sourceHandle);
            DRW_Block block;
            block.name = "MappedBlock";
            blockWritten = dxfW->writeBlock(&block);
            if (failAfterRegistration)
                (void)dxfW->writeLine(nullptr);
            if (throwAfterRegistration)
                throw std::runtime_error("block-remap callback failure");
        }

        void writeEntities() override {}
        bool finalizeDxfWrite() override { return true; }

        std::uint32_t sourceHandle{0xA200u};
        bool registerMapping{true};
        bool registerTooEarly{false};
        bool duplicate{false};
        bool conflict{false};
        bool invalidSource{false};
        bool invalidTarget{false};
        bool failAfterRegistration{false};
        bool throwAfterRegistration{false};
        bool precollected{false};
        bool blockWritten{false};
        std::uint32_t targetHandle{DRW::NoHandle};
        std::uint32_t beforeRegistration{0};
        std::uint32_t afterRegistration{0};
    };

    const auto dictionary = [=]() {
        DRW_Dictionary value;
        value.handle = dictionaryHandle;
        value.parentHandle = static_cast<int>(sourceBlockRecord);
        return value;
    };
    const auto ownerOfDictionary = [&path](const std::string& handle) {
        std::ifstream input(path, std::ios::binary);
        dxfReaderAscii reader(&input);
        int code = 0;
        bool inDictionary = false;
        bool matchingHandle = false;
        while (reader.readRec(&code)) {
            const std::string value = reader.getRawValue();
            if (code == 0) {
                inDictionary = value == "DICTIONARY";
                matchingHandle = false;
            } else if (inDictionary && code == 5) {
                matchingHandle = value == handle;
            } else if (inDictionary && matchingHandle && code == 330) {
                return value;
            }
        }
        return std::string{};
    };
    const auto configure = [&dictionary](dxfRW& codec) {
        codec.setNamedDictObjects({dictionary()});
    };

    dxfRW codec(path.string().c_str());
    configure(codec);
    dx_data data;
    BlockRemapWriter adapter;
    adapter.cData = &data;
    adapter.currentBlock = data.mBlock;
    adapter.dxfW = &codec;
    adapter.duplicate = true;
    const bool firstWrite = codec.write(&adapter, DRW::AC1024, false);
    t.expect(firstWrite && adapter.precollected && adapter.blockWritten
                 && adapter.targetHandle != DRW::NoHandle
                 && adapter.beforeRegistration == sourceBlockRecord
                 && adapter.afterRegistration == adapter.targetHandle
                 && codec.remapHandle(sourceBlockRecord) == adapter.targetHandle
                 && ownerOfDictionary(codec.toHexStrHandle(dictionaryHandle))
                        == codec.toHexStrHandle(adapter.targetHandle),
             "derived block remap is accepted after BLOCK_RECORD precollection and rewrites object owners");

    adapter.registerMapping = false;
    const bool nextWrite = codec.write(&adapter, DRW::AC1024, false);
    t.expect(nextWrite && adapter.beforeRegistration == sourceBlockRecord
                 && adapter.afterRegistration == sourceBlockRecord
                 && ownerOfDictionary(codec.toHexStrHandle(dictionaryHandle))
                        == codec.toHexStrHandle(sourceBlockRecord),
             "a new write clears prior derived mappings while preserving caller setup");

    adapter.registerMapping = true;
    adapter.failAfterRegistration = true;
    const bool failedWrite = codec.write(&adapter, DRW::AC1024, false);
    t.expect(!failedWrite
                 && codec.remapHandle(sourceBlockRecord) == sourceBlockRecord,
             "failed block emission discards its derived handle remaps");
    adapter.failAfterRegistration = false;
    const bool retryWrite = codec.write(&adapter, DRW::AC1024, false);
    t.expect(retryWrite && adapter.beforeRegistration == sourceBlockRecord
                 && adapter.afterRegistration == adapter.targetHandle,
             "same-writer retry starts with a clean derived-remap generation");

    adapter.conflict = true;
    const bool conflictWrite = codec.write(&adapter, DRW::AC1024, false);
    t.expect(!conflictWrite
                 && codec.remapHandle(sourceBlockRecord) == sourceBlockRecord,
             "conflicting duplicate derived mappings reject transactionally");
    adapter.conflict = false;
    adapter.registerTooEarly = true;
    const bool earlyWrite = codec.write(&adapter, DRW::AC1024, false);
    t.expect(!earlyWrite,
             "writeBlockRecords cannot register BLOCK_RECORD handle remaps before writeBlocks");
    adapter.registerTooEarly = false;
    adapter.invalidSource = true;
    t.expect(!codec.write(&adapter, DRW::AC1024, false),
             "null source handle cannot be registered as a block remap");
    adapter.invalidSource = false;
    adapter.invalidTarget = true;
    t.expect(!codec.write(&adapter, DRW::AC1024, false),
             "null emitted handle cannot be registered as a block remap");
    adapter.invalidTarget = false;
    const bool recoveredWrite = codec.write(&adapter, DRW::AC1024, false);
    t.expect(recoveredWrite,
             "phase rejection does not poison a subsequent valid write");

    dxfRW explicitCodec(path.string().c_str());
    configure(explicitCodec);
    explicitCodec.setHandleRemap({{sourceBlockRecord, callerOverride}});
    dx_data explicitData;
    BlockRemapWriter explicitAdapter;
    explicitAdapter.cData = &explicitData;
    explicitAdapter.currentBlock = explicitData.mBlock;
    explicitAdapter.dxfW = &explicitCodec;
    const bool explicitWrite = explicitCodec.write(
        &explicitAdapter, DRW::AC1024, false);
    t.expect(explicitWrite && explicitAdapter.targetHandle != callerOverride
                 && explicitAdapter.afterRegistration == callerOverride
                 && explicitCodec.remapHandle(sourceBlockRecord) == callerOverride
                 && ownerOfDictionary(explicitCodec.toHexStrHandle(dictionaryHandle))
                        == explicitCodec.toHexStrHandle(callerOverride),
             "caller-supplied remap wins a collision with derived BLOCK_RECORD identity");
    explicitAdapter.registerMapping = false;
    const bool explicitRetry = explicitCodec.write(
        &explicitAdapter, DRW::AC1024, false);
    t.expect(explicitRetry
                 && explicitAdapter.beforeRegistration == callerOverride
                 && explicitCodec.remapHandle(sourceBlockRecord) == callerOverride
                 && ownerOfDictionary(explicitCodec.toHexStrHandle(dictionaryHandle))
                        == explicitCodec.toHexStrHandle(callerOverride),
             "caller remaps persist across writes independently of derived-map reset");

    dxfRW throwingCodec(path.string().c_str());
    configure(throwingCodec);
    dx_data throwingData;
    BlockRemapWriter throwingAdapter;
    throwingAdapter.cData = &throwingData;
    throwingAdapter.currentBlock = throwingData.mBlock;
    throwingAdapter.dxfW = &throwingCodec;
    throwingAdapter.throwAfterRegistration = true;
    t.expect(!throwingCodec.write(&throwingAdapter, DRW::AC1024, false)
                 && throwingCodec.remapHandle(sourceBlockRecord)
                        == sourceBlockRecord,
             "callback exception releases the phase guard and derived map");
    throwingAdapter.throwAfterRegistration = false;
    t.expect(throwingCodec.write(&throwingAdapter, DRW::AC1024, false),
             "same writer recovers after a throwing remap callback");
}

void testDxfWriteLeftOutReporting(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-left-out-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};

    class OmissionAdapter final : public dx_iface {
    public:
        void writeEntities() override {
            if (!emitUnsupported)
                return;
            (void)dxfW->writeLight(&light);
            (void)dxfW->writeLight(&light);
            (void)dxfW->writeMPolygon(&polygon);
        }

        bool emitUnsupported {true};
        DRW_Light light;
        DRW_MPolygon polygon;
    };

    {
        std::ofstream previous(path, std::ios::binary | std::ios::trunc);
        previous << "previous published drawing\n";
    }

    dxfRW codec(path.string().c_str());
    dx_data data;
    OmissionAdapter adapter;
    adapter.cData = &data;
    adapter.currentBlock = data.mBlock;
    adapter.dxfW = &codec;

    t.expect(!codec.writeLight(nullptr) && codec.leftOut().empty(),
             "a rejected direct writer call outside an admitted attempt is not reported as an omission");
    const bool rejected = !codec.write(&adapter, DRW::AC1009, false);
    const auto& report = codec.leftOut();
    const auto light = report.find("LIGHT (not in this DXF version)");
    const auto mp = report.find("MPOLYGON (not in this DXF version)");
    t.expect(rejected && report.size() == 2
                 && light != report.end() && light->second == 2
                 && mp != report.end() && mp->second == 1,
             "strict target rejection reports each encountered omission by record and count");
    {
        std::ifstream previous(path, std::ios::binary);
        t.expect(std::string(std::istreambuf_iterator<char>(previous), {})
                     == "previous published drawing\n",
                 "omission diagnostics do not publish a lossy or partial destination");
    }

    const auto* reportAddress = &report;
    adapter.emitUnsupported = false;
    t.expect(codec.write(&adapter, DRW::AC1015, false)
                 && reportAddress == &codec.leftOut() && report.empty(),
             "the borrowed report object remains stable and resets on the next admitted write");

    adapter.emitUnsupported = true;
    t.expect(!codec.write(&adapter, DRW::AC1009, false) && report.size() == 2,
             "a later failed attempt publishes only its own observed omissions");
    t.expect(!codec.write(&adapter, DRW::UNKNOWNV, false) && report.empty(),
             "an early rejected attempt clears stale omission counts");
}

using TextEncoding = DRW::DxfTextEncoding;

void testDxfTextEncodingCodecs(TestContext& t) {
    const std::string source = u8"café";
    const std::string declared = u8"cafÃ©";
    const std::string escaped = source + "\\U+4E2D\\M+5D6D0";
    for (const DRW::Version version : {DRW::UNKNOWNV, DRW::AC1004,
            DRW::AC1006, DRW::AC1009, DRW::AC1012, DRW::AC1014,
            DRW::AC1015, DRW::AC1018, DRW::AC1021, DRW::AC1024,
            DRW::AC1027, DRW::AC1032}) {
        for (const std::string page : {"", "ANSI_1252", "ANSI_1251", "ANSI_936"}) {
            for (const bool dxf : {false, true}) {
                DRW_TextCodec ordinary;
                DRW_TextCodec recovery;
                recovery.setDxfTextEncoding(TextEncoding::LegacyLibreCadUtf8);
                ordinary.setVersion(version, dxf);
                recovery.setVersion(version, dxf);
                if (!page.empty()) {
                    ordinary.setCodePage(page, dxf);
                    recovery.setCodePage(page, dxf);
                }
                const bool eligible = dxf && version >= DRW::AC1006
                    && version <= DRW::AC1018
                    && (page.empty() || page == "ANSI_1252");
                const std::string ordinaryValue = ordinary.toUtf8(escaped);
                t.expect(recovery.toUtf8(escaped)
                             == (eligible ? source + u8"中中" : ordinaryValue),
                         "recovery applies only to known legacy default/1252 DXF, not DWG or other pages");
                if (eligible)
                    t.expect(ordinaryValue == declared + u8"中中",
                             "Declared remains actual CP1252, visibly distinct from opt-in recovery");
                t.expect(recovery.getSourceVersion() == ordinary.getSourceVersion()
                             && recovery.hasSourceVersion() == ordinary.hasSourceVersion()
                             && recovery.getCodePage() == ordinary.getCodePage()
                             && recovery.fromUtf8(source) == ordinary.fromUtf8(source),
                         "input mode leaves source metadata and output conversion unchanged");
            }
        }
    }

    DRW_TextCodec recovery;
    recovery.setDxfTextEncoding(TextEncoding::LegacyLibreCadUtf8);
    recovery.setCodePage("ANSI_1251", true);
    recovery.setVersion(DRW::AC1018, true);
    t.expect(recovery.toUtf8(source) == declared,
             "internal version default cannot enable recovery after explicit non-1252 page");
    recovery.setCodePage("ANSI_1252", true);
    t.expect(recovery.toUtf8(source) == source,
             "later explicit 1252 declaration enables recovery again");
    DRW_TextCodec ordinary;
    ordinary.setVersion(DRW::AC1018, true);
    ordinary.swap(recovery);
    t.expect(ordinary.toUtf8(source) == source && recovery.toUtf8(source) == declared,
             "codec swap carries mode and eligibility together");
    DRW_TextCodec moved(std::move(ordinary));
    t.expect(moved.toUtf8(source) == source,
             "codec move preserves mode and eligibility");
}

class TextEncodingCapture final : public dx_iface {
public:
    DRW_Header value;
    std::vector<std::string> texts;
    std::vector<std::pair<int, std::string>> xdataText;
    std::vector<std::string> appIds;
    std::vector<DRW_RawDxfObject> raw;
    dxfRW* facade {nullptr};
    bool switchAtHeader {false};
    bool throwAtText {false};
    bool nested {false};
    bool nestedPreserved {true};
    bool nestedResult {true};
    unsigned nestedCalls {0};

    void addHeader(const DRW_Header* header) override {
        value = *header;
        if (switchAtHeader)
            facade->setDxfTextEncoding(TextEncoding::Declared);
    }
    void addText(const DRW_Text& text) override {
        texts.push_back(text.text);
        for (const auto& value : text.extData) {
            if (value != nullptr && (value->code() == 1000 || value->code() == 1003)
                && value->type() == DRW_Variant::STRING)
                xdataText.emplace_back(value->code(), value->c_str());
        }
        if (nested) {
            ++nestedCalls;
            const auto before = facade->getLastDiagnostic();
            const auto beforeError = facade->getError();
            std::string invalid("not a DXF");
            nestedResult = facade->readAscii(nullptr, false, invalid);
            const auto after = facade->getLastDiagnostic();
            nestedPreserved = nestedPreserved && before.operation == after.operation
                && before.phase == after.phase && before.cause == after.cause
                && before.code == after.code && before.message == after.message
                && before.offset == after.offset && before.handle == after.handle
                && before.hasOffset == after.hasOffset && before.hasHandle == after.hasHandle
                && before.secondary.size() == after.secondary.size()
                && beforeError == facade->getError();
        }
        if (throwAtText) {
            facade->setDxfTextEncoding(TextEncoding::LegacyLibreCadUtf8);
            throw std::runtime_error("text-mode callback sentinel");
        }
    }
    void addRawDxfEntity(const DRW_RawDxfObject& entity) override {
        raw.push_back(entity);
    }
    void addAppId(const DRW_AppId& app) override { appIds.push_back(app.name); }
};

std::string textEncodingBytes(unsigned route,
    const std::vector<std::pair<int, std::string>>& metadata,
    const std::string& source) {
    std::ostringstream bytes;
    if (route >= 2)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer;
    if (route == 3)
        writer = std::make_unique<dxfWriterBinaryR12>(&bytes);
    else if (route == 2)
        writer = std::make_unique<dxfWriterBinary>(&bytes);
    else
        writer = std::make_unique<dxfWriterAscii>(&bytes);
    writer->writeString(0, "SECTION");
    writer->writeString(2, "HEADER");
    // Deliberately before all metadata: deferred HEADER interpretation must
    // use the same input mode and final metadata as later typed TEXT.
    writer->writeString(9, "$CLAYER");
    writer->writeString(8, source);
    for (const auto& field : metadata)
        writer->writeString(field.first, field.second);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "TABLES");
    writer->writeString(0, "TABLE");
    writer->writeString(2, "APPID");
    writer->writeString(5, "C0");
    writer->writeString(330, "0");
    writer->writeString(100, "AcDbSymbolTable");
    writer->writeInt16(70, 2);
    unsigned appHandle = 0xC1u;
    for (const char* app : {"TEXT_MODE_TYPED", "TEXT_MODE_RAW"}) {
        writer->writeString(0, "APPID");
        writer->writeString(5, appHandle++ == 0xC1u ? "C1" : "C2");
        writer->writeString(330, "C0");
        writer->writeString(100, "AcDbSymbolTableRecord");
        writer->writeString(100, "AcDbRegAppTableRecord");
        writer->writeString(2, app);
        writer->writeInt16(70, 0);
    }
    writer->writeString(0, "ENDTAB");
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "ENTITIES");
    for (const char* handle : {"A0", "A1"}) {
        writer->writeString(0, "TEXT");
        writer->writeString(5, handle);
        writer->writeString(8, "0");
        writer->writeDouble(10, 1.0);
        writer->writeDouble(20, 2.0);
        writer->writeDouble(40, 2.5);
        writer->writeString(1, source);
        writer->writeString(1001, "TEXT_MODE_TYPED");
        writer->writeString(1000, source);
        writer->writeString(1003, source);
    }
    writer->writeString(0, "LOCAL_ENCODING_RAW");
    writer->writeString(5, "B0");
    writer->writeString(1001, "TEXT_MODE_RAW");
    writer->writeString(1000, source);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return bytes.str();
}

bool readTextEncodingBytes(dxfRW& reader, TextEncodingCapture& capture,
    unsigned route, std::string bytes, const std::filesystem::path& path) {
    capture.facade = &reader;
    if (route == 0)
        return reader.readAscii(&capture, false, bytes);
    { std::ofstream output(path, std::ios::binary); output << bytes; }
    return reader.read(&capture, false);
}

void testDxfTextEncodingReads(TestContext& t) {
    struct EncodingCase {
        std::vector<std::pair<int, std::string>> metadata;
        std::string declared;
        bool eligible;
        DRW::Version version;
        std::string page;
    };
    const std::string source = u8"café";
    const std::string declared = u8"cafÃ©";
    DRW_TextCodec cyrillic;
    cyrillic.setCodePage("ANSI_1251", true);
    const std::string cp1251 = cyrillic.toUtf8(source);
    const std::vector<EncodingCase> cases{
        {{{9, "$ACADVER"}, {1, "AC1018"}}, declared, true, DRW::AC1018, ""},
        {{{9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}, {9, "$ACADVER"}, {1, "AC1018"}},
         declared, true, DRW::AC1018, "ANSI_1252"},
        {{{9, "$ACADVER"}, {1, "AC1018"}, {9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}},
         declared, true, DRW::AC1018, "ANSI_1252"},
        {{{9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}, {9, "$ACADVER"}, {1, "AC1018"}},
         cp1251, false, DRW::AC1018, "ANSI_1251"},
        {{{9, "$ACADVER"}, {1, "AC1018"}, {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}},
         cp1251, false, DRW::AC1018, "ANSI_1251"},
        {{{9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}, {9, "$DWGCODEPAGE"}, {3, "ANSI_1252"},
          {9, "$ACADVER"}, {1, "AC1018"}}, declared, true, DRW::AC1018, "ANSI_1252"},
        {{{9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}, {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"},
          {9, "$ACADVER"}, {1, "AC1018"}}, cp1251, false, DRW::AC1018, "ANSI_1251"},
        {{{9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}, {9, "$ACADVER"}, {1, "AC1021"}},
         source, false, DRW::AC1021, "ANSI_1251"},
        {{{9, "$ACADVER"}, {1, "AC1009"}}, declared, true, DRW::AC1009, ""},
        {{{9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}, {9, "$ACADVER"}, {1, "AC1009"}},
         cp1251, false, DRW::AC1009, "ANSI_1251"},
        {{{9, "$ACADVER"}, {1, "AC1021"}, {9, "$ACADVER"}, {1, "AC1009"},
          {9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}}, source, false, DRW::AC1021, "ANSI_1252"},
        {{{9, "$ACADVER"}, {1, "AC1018"}, {9, "$ACADVER"}, {1, "AC9999"},
          {9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}}, declared, true, DRW::AC1018, "ANSI_1252"},
        {{{9, "$ACADVER"}, {1, "AC1004"}, {9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}},
         declared, false, DRW::AC1004, "ANSI_1252"},
        {{{9, "$ACADVER"}, {1, "AC9999"}, {9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}},
         declared, false, DRW::UNKNOWNV, "ANSI_1252"},
        {{{9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}},
         declared, false, DRW::UNKNOWNV, "ANSI_1252"}};
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-text-encoding-" + std::to_string(nonce) + ".dxf");
    for (unsigned route = 0; route != 4; ++route) {
        for (const auto& item : cases) {
            const std::string bytes = textEncodingBytes(route, item.metadata, source);
            // Fresh facade proves default Declared; same facade then proves
            // persistence and explicit switching in both directions.
            dxfRW reader(path.string().c_str());
            for (unsigned mode = 0; mode != 4; ++mode) {
                if (mode != 0)
                    reader.setDxfTextEncoding(mode <= 2
                        ? TextEncoding::LegacyLibreCadUtf8 : TextEncoding::Declared);
                TextEncodingCapture capture;
                const std::string expected = mode == 1 || mode == 2
                    ? (item.eligible ? source : item.declared) : item.declared;
                const bool read = readTextEncodingBytes(reader, capture, route, bytes, path);
                t.expect(read && capture.texts == std::vector<std::string>(2, expected)
                             && headerStringIs(capture.value, "$CLAYER", expected),
                         "all four reader routes snapshot persistent input mode and finalize HEADER consistently");
                t.expect(capture.xdataText == std::vector<std::pair<int, std::string>>{
                             {1000, expected}, {1003, expected},
                             {1000, expected}, {1003, expected}},
                         "typed XDATA semantic getter uses the same mode exactly once with exact count/order");
                t.expect(capture.appIds == std::vector<std::string>{"TEXT_MODE_TYPED", "TEXT_MODE_RAW"},
                         "typed and raw XDATA applications are explicitly registered in source tables");
                t.expect(capture.value.dxfSourceVersion() == item.version
                             && (item.page.empty()
                                 ? capture.value.vars.count("$DWGCODEPAGE") == 0
                                 : headerStringIs(capture.value, "$DWGCODEPAGE", item.page)),
                         "mode does not rewrite source version or codepage metadata");
                bool retained = capture.raw.size() == 1;
                if (retained) {
                    bool found = false;
                    for (std::size_t index = 0; index < capture.raw.front().groups.size(); ++index) {
                        const auto& group = capture.raw.front().groups[index];
                        if (group.code() == 1000) {
                            found = std::string(group.c_str()) == source;
                            if (route < 2)
                                found = found && capture.raw.front().rawValues[index] == source;
                        }
                    }
                    retained = found;
                }
                t.expect(retained, "input recovery never transcodes opaque raw carrier bytes");
            }
        }
    }
    std::error_code error;
    std::filesystem::remove(path, error);
}

void testDxfTextEncodingLifecycle(TestContext& t) {
    const std::string source = u8"café";
    const std::string declared = u8"cafÃ©";
    const std::vector<std::pair<int, std::string>> metadata{
        {9, "$ACADVER"}, {1, "AC1018"}, {9, "$DWGCODEPAGE"}, {3, "ANSI_1252"}};
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-text-mode-lifecycle-" + std::to_string(nonce) + ".dxf");
    for (unsigned route = 0; route != 4; ++route) {
        const std::string bytes = textEncodingBytes(route, metadata, source);
        dxfRW reader(path.string().c_str());
        reader.setDxfTextEncoding(TextEncoding::LegacyLibreCadUtf8);
        TextEncodingCapture first;
        first.switchAtHeader = true;
        first.nested = true;
        t.expect(readTextEncodingBytes(reader, first, route, bytes, path)
                     && first.texts == std::vector<std::string>(2, source)
                     && first.nestedCalls == 2 && !first.nestedResult && first.nestedPreserved,
                 "callback mode change and rejected nested read cannot reconfigure active reader");
        TextEncodingCapture next;
        t.expect(readTextEncodingBytes(reader, next, route, bytes, path)
                     && next.texts == std::vector<std::string>(2, declared),
                 "callback setter persists for next admitted read");
        TextEncodingCapture throwing;
        throwing.throwAtText = true;
        bool caught = false;
        try {
            readTextEncodingBytes(reader, throwing, route, bytes, path);
        } catch (const std::runtime_error& error) {
            caught = std::string(error.what()) == "text-mode callback sentinel";
        }
        t.expect(caught && throwing.texts == std::vector<std::string>{declared},
                 "callback exception propagates while preserving requested next-read mode");
        std::string invalid("invalid DXF");
        t.expect(!reader.readAscii(nullptr, false, invalid),
                 "early failed read after exception cannot erase requested input mode");
        TextEncodingCapture failed;
        t.expect(!readTextEncodingBytes(reader, failed, route, "invalid DXF", path),
                 "ordinary failed read cannot erase requested input mode");
        TextEncodingCapture recovered;
        t.expect(readTextEncodingBytes(reader, recovered, route, bytes, path)
                     && recovered.texts == std::vector<std::string>(2, source),
                 "same facade recovers after throwing and failed reads with persistent selected mode");
    }
    std::error_code error;
    std::filesystem::remove(path, error);
}

void testDxfTextEncodingExportIsolation(TestContext& t) {
    class EncodingWriter final : public dx_iface {
    public:
        dxfRW* facade {nullptr};
        DRW_Text text;
        bool emitted {false};
        bool configureDuringWrite {false};
        bool finalizeDxfWrite() override {
            if (configureDuringWrite)
                facade->setDxfTextEncoding(TextEncoding::LegacyLibreCadUtf8);
            return true;
        }
        void writeHeader(DRW_Header& header) override {
            header.addStr("$DWGCODEPAGE", "ANSI_1252", 3);
            if (configureDuringWrite)
                facade->setDxfTextEncoding(TextEncoding::Declared);
        }
        void writeEntities() override { emitted = facade->writeText(&text); }
    } adapter;
    adapter.text.text = u8"café";
    adapter.text.height = 1;
    dx_data data;
    adapter.cData = &data;
    adapter.currentBlock = data.mBlock;
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-text-mode-export-" + std::to_string(nonce) + ".dxf");
    dxfRW facade(path.string().c_str());
    adapter.facade = &facade;
    adapter.dxfW = &facade;
    for (const bool binary : {false, true}) {
      for (const bool configure : {false, true}) {
        adapter.configureDuringWrite = configure;
        for (const auto mode : {TextEncoding::Declared, TextEncoding::LegacyLibreCadUtf8}) {
            facade.setDxfTextEncoding(mode);
            t.expect(facade.write(&adapter, DRW::AC1018, binary) && adapter.emitted,
                     "input mode and callback/finalizer setters never alter export encoding");
            std::ifstream stream(path, std::ios::binary);
            if (binary) stream.seekg(22);
            std::unique_ptr<dxfReader> tags = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
            int code = 0;
            bool text = false;
            while (tags->readRec(&code)) {
                if (code == 1 && tags->getRawValue() == std::string("caf\xE9"))
                    text = true;
            }
            t.expect(text && adapter.text.text == u8"café",
                     "export emits declared CP1252 bytes without mutating caller semantic text");
            tags.reset();
            stream.close();
            TextEncodingCapture next;
            const std::string expected = configure
                || mode == TextEncoding::LegacyLibreCadUtf8 ? u8"café" : u8"cafÃ©";
            t.expect(readTextEncodingBytes(facade, next, 0,
                         textEncodingBytes(0, {{9, "$ACADVER"}, {1, "AC1018"}}, u8"café"), path)
                         && next.texts == std::vector<std::string>(2, expected),
                     "write finalizer configures only a subsequent read");
        }
      }
    }
    std::error_code error;
    std::filesystem::remove(path, error);
}

void testXdataTextWritePolicy(TestContext& t) {
    struct TextPolicyCase {
        int code;
        std::string value;
        bool legacy;
        bool modern;
    };
    std::string e127, e128, cjk36, cjk37;
    for (int i = 0; i < 128; ++i) e128 += u8"é";
    e127 = e128.substr(0, 254) + "A";
    for (int i = 0; i < 37; ++i) cjk37 += u8"一";
    cjk36 = cjk37.substr(0, 108);
    const std::vector<TextPolicyCase> cases{
        {1000, std::string(255, 'x'), true, true},
        {1000, std::string(256, 'x'), false, false},
        {1000, e127, true, true}, {1000, e128, true, false},
        {1000, cjk36, true, true}, {1000, cjk37, false, true},
        {1001, std::string(31, 'A'), true, true},
        {1001, std::string(32, 'A'), false, false},
        {1000, u8"😀", false, true}, {1003, u8"😀", false, true},
        {1000, "ordinary backslash \\path", true, true},
        // Literal CIF-looking semantic text cannot round-trip under the
        // current escape contract. Reject that typed route observably rather
        // than silently reinterpret it; PAR-85/7AR owns the eventual policy.
        {1000, "literal \\U+0041", false, false},
        {1000, std::string("\xE9"), false, false},
        {1000, std::string("\xED\xA0\x80"), false, false},
        {1000, std::string("\xC0\xAF"), false, false},
        {1000, std::string("\xE2\x82"), false, false}};
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    unsigned index = 0;
    for (const auto& item : cases) {
        for (const bool modern : {false, true}) {
            for (const bool binary : {false, true}) {
                for (const bool table : {false, true}) {
                    dx_data data;
                    DRW_AppId app;
                    app.name = item.code == 1001 ? item.value : "STRINGS";
                    data.appIds.push_back(app);
                    const DRW_Variant application(1001, app.name);
                    const DRW_Variant value(item.code, item.value);
                    if (table) {
                        DRW_Layer layer;
                        layer.name = "XDATA_TEXT";
                        t.expect(layer.addExtData(std::make_unique<DRW_Variant>(application)),
                                 "table text policy installs application");
                        if (item.code != 1001)
                            t.expect(layer.addExtData(std::make_unique<DRW_Variant>(value)),
                                     "table text policy installs text");
                        data.layers.push_back(layer);
                    } else {
                        auto line = std::make_unique<DRW_Line>();
                        line->secPoint.x = 1;
                        line->extData.push_back(std::make_shared<DRW_Variant>(application));
                        if (item.code != 1001)
                            line->extData.push_back(std::make_shared<DRW_Variant>(value));
                        data.mBlock->ent.push_back(line.release());
                    }
                    const auto path = std::filesystem::temp_directory_path()
                        / ("libdxfrw-xdata-text-policy-" + std::to_string(nonce)
                           + "-" + std::to_string(index++) + ".dxf");
                    const std::string sentinel("original destination\n");
                    { std::ofstream stream(path, std::ios::binary); stream << sentinel; }
                    FixtureInterface interface_;
                    const bool written = interface_.fileExport(path.string(),
                        modern ? DRW::AC1021 : DRW::AC1018, binary, &data, false);
                    const bool wanted = modern ? item.modern : item.legacy;
                    t.expect(written == wanted,
                             "XDATA text policy uses scalar validity/loss and encoded-byte limits");
                    const DRW_Variant* retained = table ? data.layers.front().extData.back()
                        : data.mBlock->ent.front()->extData.back().get();
                    t.expect(retained != nullptr && std::string(retained->c_str()) == item.value,
                             "text validation does not mutate caller XDATA on success/rejection");
                    if (!wanted) {
                        std::ifstream stream(path, std::ios::binary);
                        const std::string actual((std::istreambuf_iterator<char>(stream)), {});
                        t.expect(actual == sentinel,
                                 "rejected XDATA text preserves existing destination transactionally");
                    }
                    std::error_code error;
                    std::filesystem::remove(path, error);
                }
            }
        }
    }
}

void testXdataBinaryChunkBoundary(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    unsigned caseIndex = 0;
    for (const std::size_t byteCount : {126u, 127u, 128u}) {
        std::vector<std::uint8_t> payload;
        payload.reserve(byteCount);
        std::string expectedHex;
        static constexpr char hexDigits[] = "0123456789ABCDEF";
        for (std::size_t i = 0; i < byteCount; ++i) {
            const std::uint8_t byte = static_cast<std::uint8_t>((i * 37u + 11u) & 0xffu);
            payload.push_back(byte);
            expectedHex.push_back(hexDigits[(byte >> 4) & 0x0fu]);
            expectedHex.push_back(hexDigits[byte & 0x0fu]);
        }
        std::vector<std::string> expectedChunks;
        constexpr std::size_t hexChunkLength = 2u * 127u;
        for (std::size_t offset = 0; offset < expectedHex.size();
             offset += hexChunkLength) {
            expectedChunks.push_back(expectedHex.substr(offset, hexChunkLength));
        }

        for (const bool hexString : {false, true}) {
          for (const bool binary : {false, true}) {
            dx_data data;
            DRW_AppId app;
            app.name = "APP_BIN";
            data.appIds.push_back(app);

            auto line = std::make_unique<DRW_Line>();
            line->basePoint = DRW_Coord(1.25, 2.0, 0.0);
            line->secPoint = DRW_Coord(2.25, 3.0, 0.0);
            line->extData.push_back(
                std::make_shared<DRW_Variant>(1001, app.name));
            if (hexString) {
                line->extData.push_back(
                    std::make_shared<DRW_Variant>(1004, expectedHex));
            } else {
                line->extData.push_back(
                    std::make_shared<DRW_Variant>(1004, payload));
            }
            data.mBlock->ent.push_back(line.release());

            auto followingLine = std::make_unique<DRW_Line>();
            followingLine->basePoint = DRW_Coord(9.25, 8.0, 0.0);
            followingLine->secPoint = DRW_Coord(10.25, 9.0, 0.0);
            data.mBlock->ent.push_back(followingLine.release());

            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-xdata-binary-chunks-" + std::to_string(nonce)
                   + "-" + std::to_string(caseIndex++) + ".dxf");
            FixtureInterface exporter;
            const bool written = exporter.fileExport(
                path.string(), DRW::AC1021, binary, &data, false);
            t.expect(written,
                     "XDATA binary payload at the chunk boundary exports in ASCII and binary DXF");

            std::vector<std::vector<std::string>> wireChunks;
            if (written) {
                std::ifstream stream(path, std::ios::binary);
                if (binary)
                    stream.seekg(22);
                std::unique_ptr<dxfReader> reader = binary
                    ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
                    : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
                std::string record;
                int currentLine = -1;
                int code = 0;
                while (reader->readRec(&code)) {
                    if (code == 0) {
                        record = reader->getString();
                        if (record == "LINE") {
                            wireChunks.emplace_back();
                            currentLine = static_cast<int>(wireChunks.size() - 1u);
                        } else {
                            currentLine = -1;
                        }
                    } else if (code == 1004 && currentLine >= 0) {
                        wireChunks[static_cast<std::size_t>(currentLine)]
                            .push_back(reader->getString());
                    }
                }
            }
            t.expect(wireChunks.size() == 2u
                         && wireChunks[0] == expectedChunks
                         && wireChunks[1].empty(),
                     "1004 chunks obey the 127-byte maximum and leave the following LINE aligned");

            dx_data readback;
            FixtureInterface importer;
            const bool imported = written
                && importer.fileImport(path.string(), &readback, false);
            std::vector<const DRW_Line*> lines;
            if (readback.mBlock != nullptr) {
                for (const DRW_Entity* entity : readback.mBlock->ent) {
                    const auto* candidate = dynamic_cast<const DRW_Line*>(entity);
                    if (candidate != nullptr)
                        lines.push_back(candidate);
                }
            }
            t.expect(imported && lines.size() == 2u
                         && lines[0]->basePoint.x == 1.25
                         && lines[1]->basePoint.x == 9.25,
                     "XDATA chunk readback preserves the following LINE entity");
            if (imported && lines.size() == 2u) {
                std::vector<std::string> readbackChunks;
                bool appIdFirst = !lines[0]->extData.empty()
                    && lines[0]->extData.front() != nullptr
                    && lines[0]->extData.front()->code() == 1001
                    && lines[0]->extData.front()->c_str() == app.name;
                for (const auto& value : lines[0]->extData) {
                    if (value != nullptr && value->code() == 1004
                        && value->type() == DRW_Variant::STRING
                        && value->content.s != nullptr) {
                        readbackChunks.push_back(*value->content.s);
                    }
                }
                t.expect(appIdFirst && readbackChunks == expectedChunks
                             && lines[1]->extData.empty(),
                         "1004 ASCII/binary readback preserves chunk order and exact bytes");
            }
            std::error_code error;
            std::filesystem::remove(path, error);
          }
        }
    }
}

void testRawClassEntity(TestContext& t) {
    FixtureInterface interface_;
    dx_data data;
    t.expect(importFixture("classes_raw_entity_r2007.dxf", interface_, data),
             "raw custom-class fixture imports");
    t.expect(interface_.classes.size() == 1,
             "raw custom-class fixture publishes one class");
    t.expect(interface_.rawEntities.size() == 1
                 && interface_.rawEntities.front().name == "WEIRDENT"
                 && interface_.rawEntities.front().handle == 0x7Au,
             "raw custom-class fixture preserves entity identity");
}

void testEed(TestContext& t) {
    FixtureInterface interface_;
    dx_data data;
    t.expect(importFixture("eed_binary_r2007.dxf", interface_, data),
             "EED fixture imports");
    const DRW_Point* point = nullptr;
    if (data.mBlock != nullptr) {
        for (const DRW_Entity* entity : data.mBlock->ent) {
            if (entity != nullptr && entity->eType == DRW::POINT)
                point = static_cast<const DRW_Point*>(entity);
        }
    }
    bool sawApplication = false;
    bool sawBinary = false;
    if (point != nullptr) {
        for (const auto& value : point->extData) {
            if (value == nullptr)
                continue;
            sawApplication = sawApplication || value->code() == 1001;
            sawBinary = sawBinary || value->code() == 1004;
        }
    }
    t.expect(point != nullptr && sawApplication && sawBinary,
             "EED fixture preserves application and binary items");
}

void testRawObjectLineBreaks(TestContext& t) {
    class Writer final : public dx_iface {
    public:
        DRW_RawDxfObject object;
        bool wrote = false;
        void writeObjects() override { wrote = dxfW->writeRawDxfObject(&object); }
    };
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-raw-line-break-" + std::to_string(stamp)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        Writer writer;
        writer.object.name = "ACME_THING";
        writer.object.handle = 0x91u;
        writer.object.groups = {{5, std::string("91")},
                                {100, std::string("AcmeThing")},
                                {1, std::string("first\nsecond\rthird")}};
        dx_data data;
        const bool written = writer.fileExport(path.string(), DRW::AC1021, binary, &data, false);
        t.expect(written && writer.wrote, "raw object line breaks write safely");
        if (written && writer.wrote) {
            if (binary) {
                FixtureInterface capture;
                dx_data imported;
                const bool read = capture.fileImport(path.string(), &imported, false);
                const auto found = std::find_if(capture.rawObjects.begin(), capture.rawObjects.end(),
                    [](const DRW_RawDxfObject& obj) { return obj.name == "ACME_THING"; });
                t.expect(read && found != capture.rawObjects.end()
                         && found->groups.size() == 3u
                         && std::string(found->groups[2].c_str()) == "first\nsecond\rthird",
                         "binary raw strings preserve line breaks");
            } else {
                std::ifstream input(path, std::ios::binary);
                const std::string bytes((std::istreambuf_iterator<char>(input)),
                                        std::istreambuf_iterator<char>());
                t.expect(bytes.find("\nfirst^Jsecond^Mthird\n") != std::string::npos,
                         "ASCII raw strings encode line breaks as caret codes");
            }
        }
        std::error_code error;
        std::filesystem::remove(path, error);
    }
}

void testRawControls(TestContext& t) {
    testRawObjectLineBreaks(t);
    FixtureInterface interface_;
    interface_.captureSparseMaterialRaw = true;
    dx_data data;
    const bool imported = importFixture("raw_control_groups_r2007.dxf", interface_, data);
    t.expect(imported,
             "raw control-group fixture imports");
    t.expect(interface_.dictionaries.size() == 2,
             "raw control-group fixture publishes dictionary records");
    t.expect(interface_.materials.size() == 2,
             "raw control-group fixture publishes material records");
    t.expect(interface_.xrecords.size() == 1,
             "raw control-group fixture publishes xrecord record");
    if (!imported) return;
    const auto material = std::find_if(interface_.materials.begin(), interface_.materials.end(),
        [](const DRW_Material& value) { return value.handle == 0x90u; });
    const auto raw = std::find_if(interface_.rawObjects.begin(), interface_.rawObjects.end(),
        [](const DRW_RawDxfObject& value) { return value.name == "MATERIAL" && value.handle == 0x90u; });
    t.expect(material != interface_.materials.end() && material->m_hasChannelFlags
                 && material->m_channelFlags == 7 && material->parentHandle == 0xCu,
             "minimal sparse material publishes its channel flags and common owner");
    if (material != interface_.materials.end()) {
        t.expect(material->requiresRawDxfMaterialReplay(),
                 "minimal sparse material remains explicitly raw-only for typed output");
        struct MaterialEncodeProbe : DRW_Material {
            explicit MaterialEncodeProbe(const DRW_Material& source) : DRW_Material(source) {}
            using DRW_Material::encodeDwg;
        } probe(*material);
        for (const auto version : {DRW::AC1018, DRW::AC1027}) {
            dwgBufferW body;
            t.expect(!probe.encodeDwg(version, &body) && body.data().empty(),
                     "minimal sparse material refuses typed DWG output without mutation");
        }
    }
    if (raw != interface_.rawObjects.end()) {
        const auto countCode = [&raw](int code) {
            return std::count_if(raw->groups.begin(), raw->groups.end(),
                                 [code](const DRW_Variant& value) { return value.code() == code; });
        };
        t.expect(countCode(102) == 8 && countCode(481) == 1 && countCode(94) == 1,
                 "sparse material retains nested application, reactor, dictionary and channel groups");
    } else {
        t.expect(false, "sparse material publishes its raw source carrier");
    }

    std::ifstream source(fixturePath("raw_control_groups_r2007.dxf"), std::ios::binary);
    const std::string original{std::istreambuf_iterator<char>(source), {}};
    std::string altered = original;
    const std::string terminal = "\n94\n7\n0\n";
    const auto position = altered.find(terminal);
    t.expect(position != std::string::npos, "sparse material test locates its terminal flag");
    if (position == std::string::npos) return;
    altered.replace(position, terminal.size(), "\n94\n7\n90\n1\n0\n");
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-sparse-material-retry-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    if (material != interface_.materials.end()) {
        class DirectMaterialWriter final : public dx_iface {
        public:
            DirectMaterialWriter(dxfRW& output, const DRW_Material& source)
                : codec(output), value(source) {
                dxfW = &codec; cData = &data; currentBlock = data.mBlock;
            }
            void writeObjects() override { accepted = codec.writeMaterial(&value); }
            bool finalizeDxfWrite() override { return accepted; }
            dxfRW& codec;
            dx_data data;
            DRW_Material value;
            bool accepted = false;
        };
        for (const bool binary : {false, true}) {
            const std::string sentinel = "prior sparse material destination\n";
            { std::ofstream file(path, std::ios::binary | std::ios::trunc); file << sentinel; }
            dxfRW writer(path.string().c_str());
            DirectMaterialWriter adapter(writer, *material);
            const bool written = writer.write(&adapter, DRW::AC1021, binary);
            std::ifstream file(path, std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(file), {}};
            t.expect(!written && !adapter.accepted && bytes == sentinel
                         && adapter.value.requiresRawDxfMaterialReplay()
                         && adapter.value.m_channelFlags == 7,
                     "minimal sparse material refuses typed DXF output atomically");
        }
    }
    { std::ofstream file(path, std::ios::binary); file << altered; }
    dxfRW codec(path.string().c_str());
    FixtureInterface rejected;
    rejected.captureSparseMaterialRaw = true;
    dx_data rejectedData;
    rejected.attach(&rejectedData);
    t.expect(!codec.read(&rejected, false) && rejected.materials.empty(),
             "nonterminal sparse channel flag refuses before material publication");
    { std::ofstream file(path, std::ios::binary | std::ios::trunc); file << original; }
    FixtureInterface retried;
    retried.captureSparseMaterialRaw = true;
    dx_data retriedData;
    retried.attach(&retriedData);
    t.expect(codec.read(&retried, false) && retried.materials.size() == 2u
                 && retried.materials.front().m_channelFlags == 7,
             "same reader retries the corrected sparse material source");

    for (const bool binary : {false, true}) {
        const auto generate = [binary](bool trailingField) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            if (binary) output.write("AutoCAD Binary DXF\r\n\032\0", 22);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            bool ok = writer->writeString(0, "SECTION") && writer->writeString(2, "HEADER")
                && writer->writeString(9, "$ACADVER") && writer->writeString(1, "AC1021")
                && writer->writeString(0, "ENDSEC") && writer->writeString(0, "SECTION")
                && writer->writeString(2, "OBJECTS") && writer->writeString(0, "MATERIAL")
                && writer->writeString(5, "90") && writer->writeString(330, "C")
                && writer->writeString(102, "{GENERATED") && writer->writeString(1, "value")
                && writer->writeString(102, "}") && writer->writeString(100, "AcDbMaterial")
                && writer->writeString(1, "GENERATED") && writer->writeInt32(94, 7);
            if (trailingField) ok = writer->writeInt32(90, 1) && ok;
            ok = writer->writeString(0, "ENDSEC") && writer->writeString(0, "EOF") && ok;
            return ok ? output.str() : std::string{};
        };
        const std::string badBytes = generate(true), goodBytes = generate(false);
        t.expect(!badBytes.empty() && !goodBytes.empty(), "generated sparse material wire is available");
        if (badBytes.empty() || goodBytes.empty()) continue;
        { std::ofstream file(path, std::ios::binary | std::ios::trunc); file << badBytes; }
        dxfRW generatedCodec(path.string().c_str());
        FixtureInterface bad;
        bad.captureSparseMaterialRaw = true;
        dx_data badData;
        bad.attach(&badData);
        t.expect(!generatedCodec.read(&bad, false) && bad.materials.empty(),
                 "generated sparse material with a trailing field refuses before callback");
        { std::ofstream file(path, std::ios::binary | std::ios::trunc); file << goodBytes; }
        FixtureInterface good;
        good.captureSparseMaterialRaw = true;
        dx_data goodData;
        good.attach(&goodData);
        t.expect(generatedCodec.read(&good, false) && good.materials.size() == 1u
                     && good.materials.front().m_hasChannelFlags
                     && good.materials.front().m_channelFlags == 7
                     && good.materials.front().requiresRawDxfMaterialReplay()
                     && good.rawObjects.size() == 1u,
                 "generated ASCII/binary sparse material retries with typed and raw callbacks");
    }
}

bool writeMaterialColorValue(dxfWriter& writer, int code,
                             std::uint32_t value, bool binary) {
    if (!binary)
        return writer.writeRawString(code, std::to_string(value));
    static_assert(sizeof(int) == sizeof(std::uint32_t),
                  "DXF binary test writer requires 32-bit int");
    const std::uint32_t signedMax = static_cast<std::uint32_t>(
        std::numeric_limits<int>::max());
    const int signedValue = value <= signedMax
        ? static_cast<int>(value)
        : -1 - static_cast<int>(
            (std::numeric_limits<std::uint32_t>::max)() - value);
    return writer.writeInt32(code, signedValue);
}

bool replaceAsciiDxfGroupValue(const std::filesystem::path& path, int code,
                               const std::string& replacement,
                               std::size_t occurrence =
                                   (std::numeric_limits<std::size_t>::max)()) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    std::string contents((std::istreambuf_iterator<char>(input)),
                         std::istreambuf_iterator<char>());
    const std::string codeText = std::to_string(code);
    std::size_t matchCount = 0u;
    std::size_t targetValueStart = std::string::npos;
    std::size_t targetValueLength = 0u;
    std::size_t lineStart = 0u;
    while (lineStart < contents.size()) {
        const std::size_t codeEnd = contents.find('\n', lineStart);
        if (codeEnd == std::string::npos)
            break;
        std::size_t codeStart = lineStart;
        std::size_t codeLength = codeEnd - codeStart;
        while (codeLength > 0u && contents[codeStart] == ' ') {
            ++codeStart;
            --codeLength;
        }
        while (codeLength > 0u
               && (contents[codeStart + codeLength - 1u] == '\r'
                   || contents[codeStart + codeLength - 1u] == ' '))
            --codeLength;
        const bool isTargetCode = codeLength == codeText.size()
            && contents.compare(codeStart, codeLength, codeText) == 0;
        const std::size_t valueStart = codeEnd + 1u;
        const std::size_t valueEnd = contents.find('\n', valueStart);
        if (valueEnd == std::string::npos)
            break;
        std::size_t valueTokenStart = valueStart;
        std::size_t valueLength = valueEnd - valueTokenStart;
        while (valueLength > 0u && contents[valueTokenStart] == ' ') {
            ++valueTokenStart;
            --valueLength;
        }
        while (valueLength > 0u
               && (contents[valueTokenStart + valueLength - 1u] == '\r'
                   || contents[valueTokenStart + valueLength - 1u] == ' '))
            --valueLength;
        if (isTargetCode) {
            if (occurrence == (std::numeric_limits<std::size_t>::max)()
                || matchCount == occurrence) {
                targetValueStart = valueTokenStart;
                targetValueLength = valueLength;
            }
            ++matchCount;
        }
        lineStart = valueEnd + 1u;
    }
    if ((occurrence == (std::numeric_limits<std::size_t>::max)()
            && matchCount != 1u)
        || (occurrence != (std::numeric_limits<std::size_t>::max)()
            && matchCount <= occurrence))
        return false;
    contents.replace(targetValueStart, targetValueLength, replacement);
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    return output
        && static_cast<bool>(output.write(contents.data(),
                                          static_cast<std::streamsize>(
                                              contents.size())))
        && output.good();
}

bool writeMaterialRawCaptureControl(const std::filesystem::path& path,
                                    bool binary,
                                    bool invalidDiffuseProjection = false,
                                    bool omitLuminanceDelimiter = false,
                                    int diffuseMapperValueCount = 16,
                                    int specularFault = 0,
                                    int specularMapFault = 0,
                                    int specularMapperValueCount = 16,
                                    int reflectionFault = 0,
                                    int reflectionMapperValueCount = 16,
                                    int opacityFault = 0,
                                    int opacityMapperValueCount = 16,
                                    int bumpFault = 0,
                                    int bumpMapperValueCount = 16,
                                    int refractionFault = 0,
                                    int refractionMapperValueCount = 16,
                                    int normalFault = 0,
                                    int normalMapperValueCount = 16,
                                    bool addGenProcTail = false,
                                    int specularMethodCode) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1027", true);
    bool written = writer->writeString(0, "SECTION")
        && writer->writeString(2, "HEADER")
        && writer->writeString(9, "$ACADVER")
        && writer->writeString(1, "AC1027")
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "OBJECTS")
        && writer->writeString(0, "DICTIONARY")
        && writer->writeString(5, "C")
        && writer->writeString(330, "0")
        && writer->writeString(100, "AcDbDictionary")
        && writer->writeInt16(280, 1)
        && writer->writeInt16(281, 1)
        && writer->writeString(3, "ACAD_MATERIAL")
        && writer->writeString(350, "1")
        && writer->writeString(0, "DICTIONARY")
        && writer->writeString(5, "1")
        && writer->writeString(330, "C")
        && writer->writeString(100, "AcDbDictionary")
        && writer->writeInt16(280, 1)
        && writer->writeInt16(281, 1)
        && writer->writeString(3, "Paint")
        && writer->writeString(350, "2")
        && writer->writeString(0, "MATERIAL")
        && writer->writeString(5, "2")
        && writer->writeString(330, "1")
        && writer->writeString(100, "AcDbMaterial")
        && writer->writeString(1, "Paint")
        && writer->writeString(2, "Generated material")
        && writer->writeInt16(70, 1)
        && writer->writeDouble(40, 0.8)
        && writeMaterialColorValue(*writer, 90, 0xFFFFFFFFu, binary)
        && writer->writeInt16(71, 1)
        && writer->writeDouble(41, 0.6)
        && writeMaterialColorValue(*writer, 91, 0x80000001u, binary)
        && writer->writeDouble(42, 0.25)
        && writer->writeInt16(72, 1)
        && writer->writeString(3, "diffuse-map.png")
        && writer->writeInt16(73, invalidDiffuseProjection ? 5 : 2)
        && writer->writeInt16(74, 3)
        && writer->writeInt16(75, 3);
    for (int index = 0; written && index < diffuseMapperValueCount; ++index)
        written = writer->writeDouble(43, 100.0 + index);
    if (written) {
        written = writer->writeDouble(44, 0.65)
            && writer->writeInt16(specularMethodCode, specularFault == 1 ? 2 : 1)
            && writer->writeDouble(45, specularFault == 2 ? 1.1 : 0.8);
        if (written)
            written = writeMaterialColorValue(*writer, 92, 0xFEDCBA98u,
                                              binary);
    }
    written = written
        && writer->writeDouble(46, 0.45)
        && writer->writeInt16(77, specularMapFault == 1 ? 2 : 1)
        && writer->writeString(4, "specular-map.hdr")
        && writer->writeInt16(78, specularMapFault == 2 ? 5 : 3)
        && writer->writeInt16(79, specularMapFault == 3 ? 4 : 2)
        && writer->writeInt16(170, specularMapFault == 4 ? 8 : 6);
    for (int index = 0; written && index < specularMapperValueCount; ++index)
        written = writer->writeDouble(47, 300.0 + index);
    written = written
        && writer->writeDouble(48, 0.35)
        && writer->writeInt16(171, reflectionFault == 1 ? 2 : 1)
        && writer->writeString(6, "reflection-map.exr")
        && writer->writeInt16(172, reflectionFault == 2 ? 5 : 2)
        && writer->writeInt16(173, reflectionFault == 3 ? 4 : 3)
        && writer->writeInt16(174, reflectionFault == 4 ? 8 : 6);
    for (int index = 0; written && index < reflectionMapperValueCount; ++index)
        written = writer->writeDouble(49, 500.0 + index);
    written = written
        && writer->writeDouble(140, 0.7)
        && writer->writeDouble(141, 0.4)
        && writer->writeInt16(175, opacityFault == 1 ? 2 : 1)
        && writer->writeString(7, "opacity-map.png")
        && writer->writeInt16(176, opacityFault == 2 ? 5 : 3)
        && writer->writeInt16(177, opacityFault == 3 ? 4 : 2)
        && writer->writeInt16(178, opacityFault == 4 ? 8 : 5);
    for (int index = 0; written && index < opacityMapperValueCount; ++index)
        written = writer->writeDouble(142, 700.0 + index);
    written = written
        && writer->writeDouble(143, 0.5)
        && writer->writeInt16(179, bumpFault == 1 ? 2 : 1)
        && writer->writeString(8, "bump-map.png")
        && writer->writeInt16(270, bumpFault == 2 ? 5 : 2)
        && writer->writeInt16(271, bumpFault == 3 ? 4 : 3)
        && writer->writeInt16(272, bumpFault == 4 ? 8 : 6);
    for (int index = 0; written && index < bumpMapperValueCount; ++index)
        written = writer->writeDouble(144, 900.0 + index);
    written = written
        && writer->writeDouble(145, 1.33)
        && writer->writeDouble(146, 0.45)
        && writer->writeInt16(273, refractionFault == 1 ? 2 : 1)
        && writer->writeString(9, "refraction-map.exr")
        && writer->writeInt16(274, refractionFault == 2 ? 5 : 3)
        && writer->writeInt16(275, refractionFault == 3 ? 4 : 2)
        && writer->writeInt16(276, refractionFault == 4 ? 8 : 5);
    for (int index = 0; written && index < refractionMapperValueCount; ++index)
        written = writer->writeDouble(147, 1100.0 + index);
    written = written
        && writer->writeDouble(460, 0.6)
        && writer->writeDouble(461, 0.7)
        && writer->writeDouble(462, 0.8)
        && writer->writeDouble(463, 0.9)
        && writer->writeBool(290, true);
    if (written && !omitLuminanceDelimiter)
        written = writer->writeDouble(464, 0.2)
            && writer->writeInt16(270, 3)
            && writer->writeInt16(271, 2);
    written = written
        && writer->writeDouble(465, 0.5)
        && writer->writeInt16(273, 0)
        && writer->writeDouble(42, 0.75)
        && writer->writeInt16(72, normalFault == 1 ? 2 : 0)
        && writer->writeString(3, "normal-map.png")
        && writer->writeInt16(73, normalFault == 2 ? 5 : 4)
        && writer->writeInt16(74, normalFault == 3 ? 4 : 2)
        && writer->writeInt16(75, normalFault == 4 ? 8 : 4);
    for (int index = 0; written && index < normalMapperValueCount; ++index)
        written = writer->writeDouble(43, 200.0 + index);
    if (written && addGenProcTail)
        written = writer->writeBool(293, true)
            && writer->writeInt16(272, 2)
            && writer->writeInt16(273, 3)
            && writer->writeString(300, "generic-procedure")
            && writer->writeBool(291, true)
            && writer->writeInt16(271, 123)
            && writer->writeDouble(469, 0.875)
            && writer->writeString(301, "generic procedure text")
            && writer->writeInt16(62, 5)
            && writer->writeInt32(420, 0x00112233)
            && writer->writeString(430, "GeneratedBook$Azure")
            && writer->writeBool(292, true)
            && writer->writeInt16(270, 4)
            && writer->writeDouble(148, 0.33)
            && writer->writeInt32(90, 123456789)
            && writer->writeDouble(468, 0.77)
            && writer->writeInt32(93, 17)
            && writer->writeInt32(94, 0x00102030);
    written = written
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "200")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(11, 3.0)
        && writer->writeDouble(21, 4.0)
        && writer->writeString(347, "2")
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF");
    output.flush();
    return written && !writer->hasWriteError() && output.good();
}

bool writeMaterialGenProcCaptureControl(
        const std::filesystem::path& path, bool binary) {
    return writeMaterialRawCaptureControl(
        path, binary, false, false, 16, 0, 0, 16, 0, 16, 0, 16, 0, 16,
        0, 16, 0, 16, true);
}

bool readDxfObjectsRecordOrder(
        const std::filesystem::path& path, bool binary,
        std::vector<DxfObjectsRecordOrderEntry>& records) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    if (binary)
        input.seekg(22);
    if (!input)
        return false;

    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    const std::size_t noRecord = std::numeric_limits<std::size_t>::max();
    std::size_t currentRecord = noRecord;
    bool sectionNamePending = false;
    bool inObjects = false;
    bool sawObjects = false;
    bool sawObjectsEnd = false;
    bool sawEof = false;
    int appDataDepth = 0;
    int code = 0;
    while (reader->readRec(&code)) {
        if (sectionNamePending) {
            if (code != 2)
                return false;
            inObjects = reader->getString() == "OBJECTS";
            sawObjects = sawObjects || inObjects;
            sectionNamePending = false;
            currentRecord = noRecord;
            continue;
        }
        if (code == 0) {
            const std::string recordType = reader->getString();
            if (recordType == "SECTION") {
                sectionNamePending = true;
                currentRecord = noRecord;
                reader->setMaterialUnsignedColorValues(false);
                continue;
            }
            if (recordType == "ENDSEC") {
                sawObjectsEnd = sawObjectsEnd || inObjects;
                inObjects = false;
                currentRecord = noRecord;
                reader->setMaterialUnsignedColorValues(false);
                continue;
            }
            if (recordType == "EOF") {
                sawEof = true;
                reader->setMaterialUnsignedColorValues(false);
                break;
            }
            currentRecord = noRecord;
            if (inObjects) {
                records.push_back({});
                records.back().type = recordType;
                currentRecord = records.size() - 1u;
                appDataDepth = 0;
                reader->setMaterialUnsignedColorValues(
                    recordType == "MATERIAL");
            }
            continue;
        }
        if (!inObjects || currentRecord == noRecord)
            continue;
        DxfObjectsRecordOrderEntry& current = records[currentRecord];
        if (code == 5) {
            if (current.hasHandle)
                return false;
            current.handle = reader->getHandleString();
            current.hasHandle = true;
        } else if (code == 102) {
            const std::string marker = reader->getString();
            if (!marker.empty() && marker.front() == '{') {
                ++appDataDepth;
            } else if (!marker.empty() && marker.front() == '}') {
                if (appDataDepth == 0)
                    return false;
                --appDataDepth;
            }
        } else if (code == 330 && appDataDepth == 0
                   && !current.hasOwner) {
            // 330 inside an APPDATA control group may be a reactor, not the
            // object's owner. Only a top-level 330 establishes ownership.
            current.owner = reader->getHandleString();
            current.hasOwner = true;
        }
    }
    return sawObjects && sawObjectsEnd && sawEof && !sectionNamePending
        && !inObjects && !input.bad();
}

void testMaterialColorLexemes(TestContext& t, bool strict = false) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-material-color-lexemes-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "fresh MATERIAL color test directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } cleanup{directory};
    const auto bytes = [](const std::filesystem::path& path) {
        std::ifstream stream(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    const auto captureMatches = [](const dx_data& data, int code,
                                   std::uint32_t expected,
                                   const std::string* lexeme) {
        if (data.materials.size() != 1u || data.rawMaterialObjects.size() != 1u)
            return false;
        const auto& material = data.materials.front();
        if (material.m_ambientColorValue != (code == 90 ? expected : 0xFFFFFFFFu)
            || material.m_diffuseColorValue != (code == 91 ? expected : 0x80000001u)
            || material.m_specularColorValue != (code == 92 ? expected : 0xFEDCBA98u))
            return false;
        const auto& raw = data.rawMaterialObjects.front();
        std::size_t count = 0u;
        for (std::size_t index = 0u; index < raw.groups.size(); ++index) {
            const auto& group = raw.groups[index];
            if (group.code() != code)
                continue;
            ++count;
            if (group.type() != DRW_Variant::INTEGER64
                || group.i64_val() != static_cast<std::int64_t>(expected)
                || (lexeme != nullptr && (!raw.hasRawValues
                    || raw.rawValues.size() != raw.groups.size()
                    || raw.rawValues[index] != *lexeme)))
                return false;
        }
        return count == 1u;
    };
    struct Value { std::string spelling; std::uint32_t bits; };
    const std::array<Value, 9> values{{
        {"-2147483648", 0x80000000u}, {"-1", 0xFFFFFFFFu},
        {"-1027297396", static_cast<std::uint32_t>(-1027297396LL)},
        {"0", 0u}, {"2147483647", 0x7FFFFFFFu},
        {"2147483648", 0x80000000u}, {"4294967295", 0xFFFFFFFFu},
        {" \t+04294967295 \t", 0xFFFFFFFFu}, {"-0", 0u}
    }};
    const std::vector<std::string> invalid{
        "-2147483649", "4294967296", "9223372036854775808",
        "-9223372036854775809", "1trailing", "1.0", "1e0", "0x1",
        "", "+-1", "++1", std::string("1\0trailing", 10)
    };
    const auto source = directory / "source.dxf";
    const auto output = directory / "output.dxf";
    const auto replay = directory / "replay.dxf";
    unsigned positives = 0u, replays = 0u, importRefusals = 0u, retries = 0u;
    unsigned outputRefusals = 0u, outputRetries = 0u, strictReplayRefusals = 0u;
    for (const auto version : {DRW::AC1027, DRW::AC1032}) {
        const std::string revision = version == DRW::AC1027 ? "AC1027" : "AC1032";
        for (const int code : {90, 91, 92}) {
            for (const auto& value : values) {
                const bool written = writeMaterialRawCaptureControl(source, false)
                    && replaceAsciiDxfGroupValue(source, 1, revision, 0u)
                    && replaceAsciiDxfGroupValue(source, code, value.spelling);
                dx_iface importer;
                dx_data data;
                const bool imported = written && importer.fileImport(source.string(), &data, false);
                t.expect(imported && captureMatches(data, code, value.bits, &value.spelling),
                         "signed/unsigned MATERIAL source preserves typed bits, raw bits and exact spelling");
                if (!imported)
                    continue;
                const auto original = bytes(source);
                for (const bool binary : {false, true}) {
                    dx_iface exporter, reader, reexporter, rereader;
                    dx_data readback, second;
                    const bool exported = exporter.fileExport(output.string(), version, binary, &data, false, strict);
                    const bool read = exported && reader.fileImport(output.string(), &readback, false);
                    t.expect(read && captureMatches(readback, code, value.bits,
                                                   binary ? nullptr : &value.spelling),
                             "MATERIAL ASCII/binary output preserves color bits and ASCII raw spelling");
                    if (!read)
                        std::cerr << "MATERIAL color failure revision=" << revision
                                  << " code=" << code << " binary=" << binary
                                  << " spelling=[" << value.spelling << "] exported=" << exported << '\n';
                    if (!read)
                        continue;
                    ++positives;
                    const auto first = bytes(output);
                    if (strict) {
                        // The standalone writer adds a default plot graph. This
                        // one-material drawing is outside the strict replay profile.
                        std::uint32_t plotTarget = 0u;
                        bool plotPresent = false;
                        t.expect(readback.layers.size() == 1u
                                     && readback.layers.front().getDxfPlotStyleHandle(plotTarget, plotPresent)
                                     && plotPresent && plotTarget != 0u
                                     && readback.dictionaryWithDefaults.size() == 1u
                                     && readback.dictionaryWithDefaults.front().m_defaultEntryHandle == plotTarget
                                     && readback.rawPlaceholders.size() == 1u
                                     && readback.rawPlaceholders.front().handle == plotTarget,
                                 "MATERIAL projection includes the generated default plot graph");
                        const std::string sentinel = "MATERIAL_PLOT_REPLAY_DESTINATION\n";
                        {
                            std::ofstream stream(replay, std::ios::binary);
                            t.expect(static_cast<bool>(stream << sentinel), "strict MATERIAL replay sentinel is written");
                        }
                        std::ostringstream diagnostics;
                        bool strictReplay = false;
                        {
                            struct Redirect {
                                std::streambuf* old;
                                ~Redirect() { std::cerr.rdbuf(old); }
                            } redirect{std::cerr.rdbuf(diagnostics.rdbuf())};
                            strictReplay = reexporter.fileExport(replay.string(), version, !binary, &readback, false, true);
                        }
                        const bool refused = !strictReplay && bytes(replay) == sentinel
                            && bytes(output) == first && bytes(source) == original
                            && captureMatches(readback, code, value.bits, binary ? nullptr : &value.spelling)
                            && diagnostics.str().find("DXF export preflight failed: LAYER plot-style carrier capture incomplete, unsupported, or over budget")
                                != std::string::npos;
                        t.expect(refused, "strict MATERIAL replay refuses an unqualified plot graph and preserves both files");
                        if (refused)
                            ++strictReplayRefusals;
                    }
                    const bool reexported = reexporter.fileExport(replay.string(), version, !binary, &readback, false);
                    const bool roundtripped = reexported && rereader.fileImport(replay.string(), &second, false)
                        && captureMatches(second, code, value.bits, nullptr)
                        && bytes(output) == first && bytes(source) == original
                        && captureMatches(data, code, value.bits, &value.spelling);
                    t.expect(roundtripped, "actual imported MATERIAL compatible opposite-encoding replay preserves color and source state");
                    if (roundtripped)
                        ++replays;
                }
            }
            for (const auto& spelling : invalid) {
                const bool written = writeMaterialRawCaptureControl(source, false)
                    && replaceAsciiDxfGroupValue(source, 1, revision, 0u)
                    && replaceAsciiDxfGroupValue(source, code, spelling);
                dx_iface importer;
                dx_data rejected;
                const auto original = bytes(source);
                t.expect(written && !importer.fileImport(source.string(), &rejected, false)
                             && rejected.materials.empty() && rejected.rawMaterialObjects.empty()
                             && bytes(source) == original,
                         "invalid MATERIAL color rejects before typed/raw publication without editing source");
                ++importRefusals;
                dx_data corrected;
                t.expect(replaceAsciiDxfGroupValue(source, code, "-1")
                             && importer.fileImport(source.string(), &corrected, false)
                             && captureMatches(corrected, code, 0xFFFFFFFFu, nullptr),
                         "same importer accepts corrected signed color after numeric rejection");
                ++retries;
            }
            // Exercise rollback and same-facade recovery on an actual import,
            // not just a hand-built raw object detached from its source receipt.
            const bool written = writeMaterialRawCaptureControl(source, false)
                && replaceAsciiDxfGroupValue(source, 1, revision, 0u)
                && replaceAsciiDxfGroupValue(source, code, "-1");
            dx_iface importer, exporter;
            dx_data data;
            const bool imported = written && importer.fileImport(source.string(), &data, false);
            t.expect(imported, "fault-control source imports with signed color");
            if (!imported || data.rawMaterialObjects.size() != 1u)
                continue;
            auto& raw = data.rawMaterialObjects.front();
            const auto found = std::find_if(raw.groups.begin(), raw.groups.end(),
                [code](const DRW_Variant& group) { return group.code() == code; });
            if (found == raw.groups.end() || raw.rawValues.size() != raw.groups.size()) {
                t.expect(false, "fault-control raw color slot is present");
                continue;
            }
            const auto index = static_cast<std::size_t>(found - raw.groups.begin());
            const std::string savedSpelling = raw.rawValues[index];
            const DRW_Variant savedGroup = raw.groups[index];
            const auto original = bytes(source);
            const std::string sentinel = "MATERIAL_COLOR_OUTPUT_MUST_STAY_UNCHANGED\n";
            const auto refuseThenRetry = [&](bool binary, bool editGroup,
                                             const std::string& spelling,
                                             std::int64_t bits) {
                { std::ofstream stream(output, std::ios::binary); stream << sentinel; }
                if (editGroup)
                    raw.groups[index] = DRW_Variant(code, bits);
                else
                    raw.rawValues[index] = spelling;
                t.expect(!exporter.fileExport(output.string(), version, binary, &data, false, strict)
                             && bytes(output) == sentinel && bytes(source) == original,
                         "invalid raw color output is atomic and leaves source bytes unchanged");
                ++outputRefusals;
                raw.groups[index] = savedGroup;
                raw.rawValues[index] = savedSpelling;
                dx_iface reader;
                dx_data actual;
                t.expect(exporter.fileExport(output.string(), version, binary, &data, false, strict)
                             && reader.fileImport(output.string(), &actual, false)
                             && captureMatches(actual, code, 0xFFFFFFFFu,
                                               binary ? nullptr : &savedSpelling)
                             && captureMatches(data, code, 0xFFFFFFFFu, &savedSpelling),
                         "restored raw color retries on the same exporter with actual readback");
                ++outputRetries;
            };
            for (const auto& spelling : invalid)
                refuseThenRetry(false, false, spelling, 0);
            for (const auto bits : {std::int64_t(-1), std::int64_t(4294967296LL)})
                for (const bool binary : {false, true})
                    refuseThenRetry(binary, true, {}, bits);
        }
    }
    // The MATERIAL exception must not widen ordinary groups or remain enabled
    // after the caller restores its previous reader mode.
    for (const int code : {90, 91, 92, 93, 420}) {
        std::istringstream stream(std::to_string(code) + "\n4294967295\n");
        dxfReaderAscii reader(&stream);
        int actual = 0;
        t.expect(!reader.readRec(&actual), "ordinary int32 group still rejects unsigned-only spelling");
    }
    std::istringstream stream("90\n-1\n93\n4294967295\n");
    dxfReaderAscii reader(&stream);
    int code = 0;
    const bool previous = reader.setMaterialUnsignedColorValues(true);
    t.expect(!previous && reader.readRec(&code) && code == 90 && reader.getUInt32() == 0xFFFFFFFFu,
             "scoped MATERIAL reader exposes exact signed-decimal uint32 bits");
    reader.setMaterialUnsignedColorValues(previous);
    t.expect(!reader.materialUnsignedColorValuesEnabled() && !reader.readRec(&code),
             "restoring reader mode retains ordinary numeric bounds");
    std::istringstream unrelated("93\n4294967295\n");
    dxfReaderAscii unrelatedReader(&unrelated);
    unrelatedReader.setMaterialUnsignedColorValues(true);
    t.expect(!unrelatedReader.readRec(&code), "even enabled MATERIAL mode leaves unrelated int32 groups signed-only");
    // Independent staged-section tokenization must accept valid decimal signs
    // in unrelated records without loosening handle grammar or integer bounds.
    for (const auto& value : values) {
        std::int64_t number = 0;
        const bool read = dx_raster_output::integer(value.spelling, number);
        t.expect(read && static_cast<std::uint32_t>(number) == value.bits,
                 "independent observer agrees on valid signed/unsigned decimal color bits");
    }
    for (const auto* spelling : {"+", "+-1", "++1", "+ 1", "+1x", "9223372036854775808"}) {
        std::int64_t number = 0;
        t.expect(!dx_raster_output::integer(spelling, number),
                 "independent observer rejects malformed decimal signs and overflow");
    }
    std::uint32_t handle = 0;
    t.expect(!dx_raster_output::integer("+FACE", handle, 16)
                 && !dx_raster_output::integer("-1", handle, 16),
             "independent observer does not permit decimal sign syntax on hex handles");
    t.expect(positives == 108u && replays == 108u && importRefusals == 72u && retries == 72u
                 && outputRefusals == 96u && outputRetries == 96u
                 && strictReplayRefusals == (strict ? 108u : 0u),
             "all MATERIAL spelling/revision/encoding/refusal/retry cells execute");
    std::cout << "MATERIAL color controls: " << positives << " projections/"
              << replays << " reexports/" << importRefusals << " import refusals/"
              << retries << " corrected import retries/" << outputRefusals
              << " output refusals/" << outputRetries << " corrected output readbacks/"
              << strictReplayRefusals << " strict plot-graph replay refusals\n";
}

namespace materialConsumerControls {
using Tags=std::vector<std::pair<int,std::string>>;using A=DxIfaceMaterialReferenceTestAccess;
Tags tags(const std::filesystem::path& path,bool binary=false){
    Tags result;if(!binary){std::ifstream file(path,std::ios::binary);std::string code,value;while(std::getline(file,code)&&std::getline(file,value)){if(!value.empty()&&value.back()=='\r')value.pop_back();result.emplace_back(std::stoi(code),value);}return result;}
    std::ifstream file(path,std::ios::binary);file.seekg(22);dxfReaderBinary reader(&file);reader.setVersion("AC1027",true);int code=0;while(reader.readRec(&code))result.emplace_back(code,reader.getRawValue());return result;
}
bool write(const std::filesystem::path& path,const Tags& fields,bool binary,const std::string& version){
    std::ofstream file(path,std::ios::binary);if(binary)file.write("AutoCAD Binary DXF\r\n\x1a\0",22);
    std::unique_ptr<dxfWriter> writer=binary?std::unique_ptr<dxfWriter>(new dxfWriterBinary(&file)):std::unique_ptr<dxfWriter>(new dxfWriterAscii(&file));writer->setVersion(version,true);
    for(const auto& field:fields){bool good=false;const auto code=field.first;const auto& text=field.second;
        switch(dxfValueKindForCode(code)){
        case DxfValueKind::Str:good=writer->writeString(code,text);break;
        case DxfValueKind::Bin:good=writer->writeString(code,text);break;
        case DxfValueKind::I16:good=writer->writeInt16(code,std::stoi(text));break;
        case DxfValueKind::I32:{const auto number=std::stoll(text);if(number<INT32_MIN||number>UINT32_MAX)return false;
            const auto bits=static_cast<std::uint32_t>(number);std::int32_t value=0;std::memcpy(&value,&bits,sizeof(value));good=number>INT32_MAX?writeMaterialColorValue(*writer,code,bits,binary):writer->writeInt32(code,value);break;}
        case DxfValueKind::I64:good=writer->writeInt64(code,std::stoll(text));break;
        case DxfValueKind::Dbl:{std::istringstream input(text);input.imbue(std::locale::classic());double value=0;input>>value;good=!input.fail()&&writer->writeDouble(code,value);break;}
        case DxfValueKind::Bln:good=writer->writeBool(code,std::stoi(text)!=0);break;
        default:return false;}
        if(!good)return false;
    }
    return file.good()&&!writer->hasWriteError();
}
Tags recipe(const std::filesystem::path& dir,const std::string& version,bool coupled){
    const auto seed=dir/"seed.dxf";if(!writeMaterialRawCaptureControl(seed,false))throw std::runtime_error("material seed failed");auto result=tags(seed);
    for(std::size_t i=0u;i+1u<result.size();++i)if(result[i]==std::make_pair(0,std::string("SECTION"))&&result[i+1u]==std::make_pair(2,std::string("ENTITIES"))){auto end=i+2u;while(end<result.size()&&result[end]!=std::make_pair(0,std::string("ENDSEC")))++end;result.erase(result.begin()+static_cast<std::ptrdiff_t>(i),result.begin()+static_cast<std::ptrdiff_t>(end+1u));break;}
    std::size_t first=0u,end=0u;for(std::size_t i=0u;i<result.size();++i)if(result[i]==std::make_pair(0,std::string("MATERIAL"))){first=i;end=i+1u;while(result[end].first!=0)++end;break;}
    if(!first)throw std::runtime_error("material seed body missing");Tags second(result.begin()+static_cast<std::ptrdiff_t>(first),result.begin()+static_cast<std::ptrdiff_t>(end));
    for(auto& field:second){if(field.first==5)field.second="3";if(field.first==1&&field.second=="Paint")field.second="OtherPaint";}
    result.insert(result.begin()+static_cast<std::ptrdiff_t>(end),second.begin(),second.end());
    result.insert(result.begin()+static_cast<std::ptrdiff_t>(first),{{3,"OtherPaint"},{350,"3"}});
    for(auto& field:result)if(field.first==1&&field.second=="AC1027")field.second=version;
    if(coupled){const auto style=dir/"style-seed.dxf";if(!writeVisualStyleRetentionControl(style,false,true,"701"))throw std::runtime_error("style seed failed");const auto source=tags(style);
        Tags body;bool selected=false;for(std::size_t i=0u;i<source.size();++i){if(source[i]==std::make_pair(0,std::string("DICTIONARY"))&&i+1u<source.size()&&source[i+1u].second=="700")selected=true;
            if(selected){if(source[i]==std::make_pair(0,std::string("ENDSEC")))break;auto field=source[i];if(field.first==330&&field.second=="B0")field.second="C";body.push_back(std::move(field));}}
        auto rootEnd=std::find(result.begin(),result.end(),std::make_pair(5,std::string("1")))-1;
        result.insert(rootEnd,{{3,"ACAD_VISUALSTYLE"},{350,"700"}});result.insert(result.end()-2,body.begin(),body.end());}
    return result;
}
std::string hex(std::uint32_t value){std::ostringstream out;out<<std::uppercase<<std::hex<<value;return out.str();}
dx_ifaceBlock* block(dx_data& data){for(auto* value:data.blocks)if(value&&value->name=="MaterialBlock")return value;throw std::runtime_error("missing material block");}
void models(dx_data& data,bool anonymous,bool coupled){
    std::uint32_t next=0xE801u;const auto full=coupled?data.visualStyles.front().handle:0u;
    const auto identify=[&](DRW_Entity* value){value->handle=anonymous?0u:next++;value->material=2u;value->fullVisualStyleHandle=full;};
    auto* named=new dx_ifaceBlock;named->name="MaterialBlock";named->handle=0xE700u;named->parentHandle=0xE701u;named->material=2u;named->fullVisualStyleHandle=full;
    named->hasEndBlockData=true;named->endBlockData.setIsEnd(true);named->endBlockData.handle=0xE702u;named->endBlockData.parentHandle=0xE701u;named->endBlockData.material=3u;named->endBlockData.fullVisualStyleHandle=full;data.blocks.push_back(named);
    DRW_Block_Record record;record.name="MaterialBlock";record.handle=0xE701u;data.blockRecords.push_back(record);
    auto* line=new DRW_Line;line->basePoint=DRW_Coord(1,2,3);line->secPoint=DRW_Coord(4,5,6);identify(line);data.mBlock->ent.push_back(line);
    auto* three=new DRW_3DLine;three->basePoint=DRW_Coord(2,3,4);three->secPoint=DRW_Coord(5,6,7);identify(three);data.mBlock->ent.push_back(three);
    auto* poly=new DRW_Polyline;identify(poly);for(unsigned i=0u;i<2u;++i){auto child=std::make_shared<DRW_Vertex>();child->basePoint=DRW_Coord(i,i,0);identify(child.get());poly->vertlist.push_back(child);}poly->seqEndEntity=std::make_shared<DRW_SeqEnd>();identify(poly->seqEndEntity.get());data.mBlock->ent.push_back(poly);
    auto* insert=new DRW_Insert;identify(insert);insert->name="MaterialBlock";auto child=std::make_shared<DRW_Attrib>();child->tag="A";child->text="authored";child->height=1;identify(child.get());insert->attlist.push_back(child);insert->seqEndEntity=std::make_shared<DRW_SeqEnd>();identify(insert->seqEndEntity.get());data.mBlock->ent.push_back(insert);
    auto* point=new DRW_Point;point->basePoint=DRW_Coord(2,3,4);identify(point);named->ent.push_back(point);
    dx_ifaceRawEntityEvent raw;raw.typedEntityIndex=0u;raw.record.name="AUTHORED_MATERIAL_CARRIER";raw.record.handle=0xE8F0u;raw.record.parentHandle=DRW::DxfModelSpaceBlockRecordHandle;raw.record.m_version=data.sourceVersion;
    raw.record.groups={DRW_Variant(5,UTF8STRING("E8F0")),DRW_Variant(330,UTF8STRING("1F")),DRW_Variant(100,UTF8STRING("AcDbEntity")),DRW_Variant(8,UTF8STRING("0")),DRW_Variant(347,UTF8STRING("2"))};
    if(coupled)raw.record.groups.emplace_back(348,hex(full));raw.record.groups.emplace_back(100,UTF8STRING("AuthoredMaterialCarrier"));raw.record.groups.emplace_back(1,UTF8STRING("authored body"));data.mBlock->rawEntities.push_back(std::move(raw));
}
struct Wire {int code;std::string text;std::size_t begin,value,end;};
std::vector<Wire> binaryWire(std::istream& file) {
    std::vector<Wire> fields;
    file.seekg(22);
    dxfReaderBinary reader(&file);
    reader.setVersion("AC1027",true);
    int code=0;
    auto begin=static_cast<std::size_t>(file.tellg());
    while(reader.readRec(&code)) {
        const auto end=static_cast<std::size_t>(file.tellg());
        fields.push_back({code,reader.getRawValue(),begin,begin+2u,end});
        begin=end;
    }
    return fields;
}
std::vector<Wire> wire(const std::filesystem::path& path,bool binary){
    std::ifstream file(path,std::ios::binary);
    if(binary)return binaryWire(file);
    std::vector<Wire> fields;
    std::string code,text;
    for(;;) {
        const auto begin=static_cast<std::size_t>(file.tellg());
        if(!std::getline(file,code))break;
        const auto value=static_cast<std::size_t>(file.tellg());
        if(!std::getline(file,text))break;
        if(!text.empty()&&text.back()=='\r')text.pop_back();
        fields.push_back({std::stoi(code),text,begin,value,static_cast<std::size_t>(file.tellg())});
    }
    return fields;
}
struct Record {std::string name,id,owner,material,full,label;unsigned materialFields=0u;};
std::vector<Record> records(const std::vector<Wire>& fields){std::vector<Record> result;std::string scope;unsigned depth=0;
    for(const auto& field:fields){if(field.code==0){result.push_back({field.text,{},{},{},{},{},0u});scope.clear();continue;}if(result.empty())continue;
        if(field.code==102){if(field.text=="}")--depth;else ++depth;continue;}if(depth)continue;auto& row=result.back();
        if(field.code==100){scope=field.text;continue;}if(field.code==5&&scope.empty())row.id=field.text;if(field.code==330&&scope.empty())row.owner=field.text;
        if(field.code==347&&scope=="AcDbEntity"){row.material=field.text;++row.materialFields;}if(field.code==348&&scope=="AcDbEntity")row.full=field.text;
        if((field.code==1&&scope=="AcDbMaterial")||(field.code==2&&scope=="AcDbVisualStyle"))row.label=field.text;}
    return result;}
bool proof(const std::vector<Wire>& fields,bool coupled,std::size_t& count,bool rebound=false){const auto rows=records(fields);std::map<std::string,const Record*> ids;std::string first,second,style;
    for(const auto& row:rows)if(!row.id.empty()){if(!ids.emplace(row.id,&row).second)return false;if(row.name=="MATERIAL"){if(row.label=="Paint")first=row.id;if(row.label=="OtherPaint")second=row.id;}if(row.name=="VISUALSTYLE")style=row.id;}
    if(first.empty()||second.empty()||first==second||(coupled&&style.empty()))return false;unsigned seen=0u,children=0u,markers=0u,threes=0u;
    for(const auto& row:rows)if(!row.material.empty()&&row.material!="0"){
        const auto expected=row.name=="ENDBLK"||(rebound&&row.name=="LINE")?second:first;if(row.materialFields!=1u||row.material!=expected||row.id.empty())return false;
        const auto owner=ids.find(row.owner),provider=ids.find(row.material);if(owner==ids.end()||provider==ids.end()||provider->second->name!="MATERIAL")return false;
        const auto dictionary=ids.find(provider->second->owner);if(dictionary==ids.end()||dictionary->second->name!="DICTIONARY")return false;
        if(row.name=="VERTEX"||row.name=="ATTRIB"||row.name=="SEQEND"){if(owner->second->name!="INSERT"&&owner->second->name!="POLYLINE")return false;const auto root=ids.find(owner->second->owner);if(root==ids.end()||root->second->name!="BLOCK_RECORD")return false;++children;}
        else if(owner->second->name!="BLOCK_RECORD")return false;
        if(coupled){if(row.full!=style)return false;count+=2u;}
        if(row.name=="BLOCK"||row.name=="ENDBLK")++markers;if(row.name=="3DLINE")++threes;++seen;count+=5u;}
    return seen==13u&&children==5u&&markers==2u&&threes==1u;
}
void sentinel(const std::filesystem::path& path){std::ofstream file(path,std::ios::binary);file<<"KEEP_MATERIAL_CONSUMER";}
bool kept(const std::filesystem::path& path){std::ifstream file(path,std::ios::binary);return std::string((std::istreambuf_iterator<char>(file)),{})=="KEEP_MATERIAL_CONSUMER";}
struct EditingWriter:dx_iface{
    unsigned phase=0u,what=0u;bool active=true;long allocation=-1;std::pair<std::size_t,std::size_t> size;
    void change(){
        if(what==0u)cData->mBlock->ent.front()->material=3u;
        if(what==1u)dynamic_cast<DRW_Polyline*>(*std::next(cData->mBlock->ent.begin(),2))->vertlist.front()->material=3u;
        if(what==2u)block(*cData)->material=3u;
        if(what==3u)block(*cData)->endBlockData.material=2u;
        if(what==4u)for(auto& field:cData->mBlock->rawEntities.front().record.groups)if(field.code()==347)field=DRW_Variant(347,UTF8STRING("3"));
        if(what==5u)cData->materials.front().parentHandle=0xEBADu;
        if(what==6u)cData->mBlock->ent.front()->material=0u;
        if(what==7u)cData->sourceFormat=dx_source_format::DWG;
    }
    void writeHeader(DRW_Header& header)override{dx_iface::writeHeader(header);size=A::size(*this);if(active&&phase==0u)change();}
    void writeEntities()override{if(active&&phase==1u){const auto old=cData->mBlock->ent.front()->material;change();dx_iface::writeEntities();cData->mBlock->ent.front()->material=old;}else{dx_iface::writeEntities();if(active&&phase==2u)change();}}
    bool finalizeDxfWrite()override{if(active&&phase==3u)change();if(allocation>=0){MaterialAllocationFailure injection(allocation);if(!A::finalize(*this))return false;}return dx_iface::finalizeDxfWrite();}
};
struct ExtraWriter:dx_iface{bool invalid=false;void writeEntities()override{dx_iface::writeEntities();DRW_Line extra;extra.material=invalid?0xEBADu:2u;extra.secPoint=DRW_Coord(1,2,3);dxfW->writeLine(&extra);}};
struct FastWriter:dx_iface{bool invalid=false,observed=false;void writeEntities()override{observed=A::inactive(*this);if(invalid)cData->mBlock->ent.front()->material=0xEBADu;dx_iface::writeEntities();}};
struct ProviderEditing:dx_iface{bool active=true;void writeObjects()override{
    if(!active){dx_iface::writeObjects();return;}auto& raw=cData->rawMaterialObjects.front();const auto saved=raw;
    for(auto& field:raw.groups)if(field.code()==40){field=DRW_Variant(40,.25);break;}raw.hasRawValues=false;raw.rawValues.clear();dx_iface::writeObjects();raw=saved;
}};
struct ReplayWriter:dx_iface{
    std::filesystem::path previous;bool binary=false;std::size_t mutations=0u;
    bool finalizeDxfWrite()override{
        const auto fields=wire(previous,binary);std::ifstream file(previous,std::ios::binary);const std::string bytes((std::istreambuf_iterator<char>(file)),{});
        for(const std::string section:{"BLOCKS","ENTITIES"}){std::size_t begin=0,end=0;
            for(std::size_t i=0;i+1u<fields.size();++i)if(fields[i].text=="SECTION"&&fields[i+1u].text==section){begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;}
            if(end<=begin)return false;const auto body=bytes.substr(begin,end-begin);dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
            if(!A::replay(*this,view,section))return false;bool selected=false;std::string scope;
            for(std::size_t i=0;i<fields.size();++i){const auto& field=fields[i];if(field.begin<begin||field.begin>=end)continue;
                if(field.code==0){selected=false;scope.clear();for(auto j=i+1u;j<fields.size()&&fields[j].code!=0;++j)if(fields[j].code==347){selected=true;break;}}
                if(field.code==100)scope=field.text;
                if(!selected||(field.code!=0&&field.code!=5&&field.code!=330&&!(field.code==347&&scope=="AcDbEntity")))continue;
                auto changed=body;auto offset=field.value-begin;if(binary)changed.at(offset)^=1;else{while(changed.at(offset)==' '||changed.at(offset)=='\t')++offset;changed.at(offset)=changed.at(offset)=='F'?'E':'F';}
                auto bad=view;bad.bytes=changed;if(A::replay(*this,bad,section)||!A::replay(*this,view,section))return false;++mutations;
            }
        }return dx_iface::finalizeDxfWrite();
    }
};
bool run(const std::filesystem::path& dir){
    const auto input=dir/"input.dxf",output=dir/"output.dxf";std::size_t profiles=0u,fields=0u,readbacks=0u,callbacks=0u,retries=0u,limits=0u,refusals=0u,mutations=0u,reached=0u,unreached=0u,corrected=0u,extras=0u,fast=0u,body=0u,rawRefusals=0u,tolerant=0u;
    const auto fail=[&](int line){std::cerr<<"Material binding line="<<line<<" profiles="<<profiles<<" callbacks="<<callbacks<<'\n';return false;};
    for(const std::string version:{"AC1021","AC1024","AC1027","AC1032"})for(bool inputBinary:{false,true})for(bool binary:{false,true})for(bool coupled:{false,true})for(bool anonymous:{false,true}){
        const auto v=version=="AC1021"?DRW::AC1021:version=="AC1024"?DRW::AC1024:version=="AC1032"?DRW::AC1032:DRW::AC1027;
        dx_iface writer;dx_data data;if(!write(input,recipe(dir,version,coupled),inputBinary,version)||!writer.fileImport(input.string(),&data,false))return fail(__LINE__);models(data,anonymous,coupled);
        if(!writer.fileExport(output.string(),v,binary,&data,false)||!proof(wire(output,binary),coupled,fields))return fail(__LINE__);
        dx_iface reader;dx_data reopened;if(!reader.fileImport(output.string(),&reopened,false)||reopened.materials.size()!=2u)return fail(__LINE__);
        unsigned materialEntities=0u;for(const auto* value:reopened.mBlock->ent)if(value->material)++materialEntities;
        if(materialEntities!=4u||block(reopened)->endBlockData.material==0u)return fail(__LINE__);++readbacks;++profiles;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<4u;++phase)for(unsigned what=0u;what<8u;++what){
        if(phase==1u&&what!=0u)continue;EditingWriter writer;writer.phase=phase;writer.what=what;dx_data data;
        if(!write(input,recipe(dir,"AC1027",true),binary,"AC1027")||!writer.fileImport(input.string(),&data,false))return fail(__LINE__);models(data,false,true);
        const auto owner=data.materials.front().parentHandle;sentinel(output);if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++callbacks;
        writer.active=false;data.sourceFormat=dx_source_format::DXF;data.mBlock->ent.front()->material=2u;dynamic_cast<DRW_Polyline*>(*std::next(data.mBlock->ent.begin(),2))->vertlist.front()->material=2u;
        block(data)->material=2u;block(data)->endBlockData.material=3u;data.materials.front().parentHandle=owner;
        for(auto& field:data.mBlock->rawEntities.front().record.groups)if(field.code()==347)field=DRW_Variant(347,UTF8STRING("2"));
        if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;
    }
    for(bool binary:{false,true}){
        EditingWriter writer;writer.active=false;dx_data data;if(!write(input,recipe(dir,"AC1027",true),binary,"AC1027")||!writer.fileImport(input.string(),&data,false))return fail(__LINE__);models(data,false,true);
        if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||writer.size.first!=13u)return fail(__LINE__);const auto exact=writer.size;
        for(bool recordLimit:{false,true}){A::limit(writer,exact.first-(recordLimit?1u:0u),exact.second-(recordLimit?0u:1u));sentinel(output);
            if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++limits;A::limit(writer,exact.first,exact.second);
            if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;}
        for(const auto target:{0xEBADu,0x701u}){data.mBlock->ent.front()->material=target;sentinel(output);if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++refusals;data.mBlock->ent.front()->material=2u;if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;}
        data.mBlock->ent.front()->material=3u;std::size_t selected=0u;if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!proof(wire(output,binary),true,selected,true))return fail(__LINE__);data.mBlock->ent.front()->material=2u;
        unsigned untouched=0u;for(long offset=0;offset<1024&&untouched<2u;++offset){writer.allocation=offset;const auto before=materialFailedAllocations;sentinel(output);const bool ok=writer.fileExport(output.string(),DRW::AC1027,binary,&data,false);
            if(materialFailedAllocations!=before){if(ok||!kept(output))return fail(__LINE__);++reached;untouched=0u;}else{if(!ok)return fail(__LINE__);++unreached;++untouched;}
            writer.allocation=-1;if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++corrected;}if(untouched!=2u)return fail(__LINE__);
        ExtraWriter extra;if(!extra.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++extras;extra.invalid=true;sentinel(output);
        if(extra.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++refusals;extra.invalid=false;if(!extra.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;
        for(unsigned fault=0u;fault<4u;++fault){auto& raw=data.mBlock->rawEntities.front().record;const auto saved=raw;
            if(fault==0u)raw.groups.emplace_back(349,UTF8STRING("2"));
            if(fault==1u){raw.groups.emplace_back(100,UTF8STRING("ForeignSubclass"));raw.groups.emplace_back(347,UTF8STRING("2"));}
            if(fault==2u){raw.groups.emplace_back(100,UTF8STRING("AcDbEntity"));raw.groups.emplace_back(347,UTF8STRING("2"));}
            if(fault==3u){raw.groups.emplace_back(102,UTF8STRING("{AUTHORED"));raw.groups.emplace_back(347,UTF8STRING("2"));raw.groups.emplace_back(102,UTF8STRING("}"));}
            sentinel(output);if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++refusals;++rawRefusals;
            raw=saved;if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;}
        FastWriter plain;dx_data ordinary;const Tags empty{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,"AC1027"},{0,"ENDSEC"},{0,"EOF"}};
        if(!write(input,empty,binary,"AC1027")||!plain.fileImport(input.string(),&ordinary,false))return fail(__LINE__);auto* line=new DRW_Line;line->handle=0xE801u;line->secPoint=DRW_Coord(1,2,3);ordinary.mBlock->ent.push_back(line);
        if(!plain.fileExport(output.string(),DRW::AC1027,binary,&ordinary,false)||!plain.observed)return fail(__LINE__);++fast;plain.invalid=true;sentinel(output);
        if(plain.fileExport(output.string(),DRW::AC1027,binary,&ordinary,false)||!kept(output))return fail(__LINE__);++refusals;plain.invalid=false;line->material=0u;if(!plain.fileExport(output.string(),DRW::AC1027,binary,&ordinary,false))return fail(__LINE__);++retries;
        ProviderEditing provider;dx_data providerData;
        if(!write(input,recipe(dir,"AC1027",false),binary,"AC1027")||!provider.fileImport(input.string(),&providerData,false))return fail(__LINE__);sentinel(output);
        if(provider.fileExport(output.string(),DRW::AC1027,binary,&providerData,false)||!kept(output))return fail(__LINE__);++body;++refusals;
        provider.active=false;if(!provider.fileExport(output.string(),DRW::AC1027,binary,&providerData,false))return fail(__LINE__);++retries;
        dx_iface bodyReader;dx_data bodyReadback;if(!bodyReader.fileImport(output.string(),&bodyReadback,false)||bodyReadback.materials.size()!=2u||bodyReadback.materials.front().m_ambientColorFactor!=.8)return fail(__LINE__);
        providerData.namedObjectDictionary.m_entries.push_back({"UNSUPPORTED_MATERIAL_TEST",0xEBADu});
        if(!provider.fileExport(output.string(),DRW::AC1027,binary,&providerData,false))return fail(__LINE__);
        dx_iface tolerantReader;dx_data tolerantData;if(!tolerantReader.fileImport(output.string(),&tolerantData,false)||tolerantData.materials.size()!=2u
            ||std::any_of(tolerantData.namedObjectDictionary.m_entries.begin(),tolerantData.namedObjectDictionary.m_entries.end(),[](const auto& entry){return entry.m_name=="UNSUPPORTED_MATERIAL_TEST";}))return fail(__LINE__);++tolerant;
        const auto previous=dir/(binary?"captured-binary.dxf":"captured-ascii.dxf");if(!writer.fileExport(previous.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        ReplayWriter replay;replay.previous=previous;replay.binary=binary;if(!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);mutations+=replay.mutations;
    }
    std::cout<<"Material consumer profiles="<<profiles<<"; independent fields="<<fields<<"; readbacks="<<readbacks<<"; callback rollbacks="<<callbacks<<"; corrected retries="<<retries<<"; exact/one-under limits="<<limits
        <<"; invalid target rollbacks="<<refusals<<"; staged field refusals="<<mutations<<"; reached finalizer faults="<<reached<<"; unreached offsets="<<unreached<<"; corrected finalizations="<<corrected<<"; extra rooted profiles="<<extras<<"; inactive2D profiles="<<fast<<"; raw provider body rollbacks="<<body<<"; unqualified raw rollbacks="<<rawRefusals<<"; tolerant root profiles="<<tolerant<<'\n';
    return profiles==64u&&readbacks==64u&&callbacks==50u&&retries==72u&&limits==4u&&refusals==18u&&mutations==104u&&reached&&unreached==4u&&corrected==reached+unreached&&extras==2u&&fast==2u&&body==2u&&rawRefusals==8u&&tolerant==2u;
}
}
void testMaterialConsumerBindings(TestContext& t){
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-material-bindings-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(dir);
    struct Cleanup{std::filesystem::path path;~Cleanup(){std::error_code error;std::filesystem::remove_all(path,error);}}cleanup{dir};
    const bool passed=materialConsumerControls::run(dir);if(!passed){std::cerr<<"Material evidence: "<<dir<<'\n';cleanup.path.clear();}
    t.expect(passed,"common material consumer bindings and failure/retry controls");
}

namespace layerMaterialControls {
using namespace materialConsumerControls;
Tags recipe(const std::filesystem::path& dir,const std::string& version){
    auto source=materialConsumerControls::recipe(dir,version,false);
    Tags tables{{0,"SECTION"},{2,"TABLES"},{0,"TABLE"},{2,"LAYER"},{5,"2E"},{330,"0"},{100,"AcDbSymbolTable"},{70,"4"}};
    for(const auto& item:std::vector<std::array<std::string,3>>{{"0","50","2"},{"Paint_Ω","4","3"},{"Null","E300","0"},{"Absent","E301",""}}){
        tables.insert(tables.end(),{{0,"LAYER"},{5,item[1]},{330,"2E"},{100,"AcDbSymbolTableRecord"},{100,"AcDbLayerTableRecord"},{2,item[0]},{70,"0"},{62,"7"},{6,"CONTINUOUS"}});
        if(!item[2].empty())tables.emplace_back(347,item[2]);
    }
    tables.insert(tables.end(),{{0,"ENDTAB"},{0,"ENDSEC"}});
    auto insert=std::find(source.begin(),source.end(),std::make_pair(2,std::string("OBJECTS")))-1;
    source.insert(insert,tables.begin(),tables.end());return source;
}
DRW_Layer& find(dx_data& data,const std::string& name){
    for(auto& layer:data.layers)if(layer.name==name)return layer;throw std::runtime_error("missing layer");
}
bool proof(const std::vector<Wire>& fields,std::size_t& checks,bool projected=false,bool rebound=false){
    struct Row {std::string type,id,owner,name,material;unsigned count=0u;};std::vector<Row> rows;std::string scope;unsigned depth=0u;
    for(const auto& tag:fields){
        if(tag.code==0){rows.push_back({tag.text,{},{},{},{},0u});scope.clear();continue;}
        if(rows.empty())continue;if(tag.code==102){if(tag.text=="}")--depth;else ++depth;continue;}if(depth)continue;
        auto& row=rows.back();if(tag.code==100){scope=tag.text;continue;}
        if(tag.code==5&&scope.empty())row.id=tag.text;if(tag.code==330&&scope.empty())row.owner=tag.text;
        if((scope=="AcDbLayerTableRecord"&&tag.code==2)||(scope=="AcDbMaterial"&&tag.code==1))row.name=tag.text;
        if(scope=="AcDbLayerTableRecord"&&tag.code==347){row.material=tag.text;++row.count;}
    }
    std::map<std::string,const Row*> ids;std::string paint,other;
    for(const auto& row:rows)if(!row.id.empty()){
        if(!ids.emplace(row.id,&row).second)return false;
        if(row.type=="MATERIAL"){if(row.name=="Paint")paint=row.id;if(row.name=="OtherPaint")other=row.id;}
    }
    unsigned seen=0u;for(const auto& row:rows)if(row.type=="LAYER"){
        const auto expected=row.name=="0"?(rebound?other:paint):row.name=="Paint_Ω"?other:std::string("0");
        const auto wanted=projected||row.name=="Absent"?0u:1u;
        if(row.owner!="2"||row.id.empty()||row.count!=wanted||(wanted&&row.material!=expected))return false;
        if(row.name=="0"&&row.id!="10")return false;
        if(wanted&&row.material!="0"){
            if(row.material=="2"||row.material=="3")return false;
            const auto target=ids.find(row.material);if(target==ids.end()||target->second->type!="MATERIAL")return false;
            const auto owner=ids.find(target->second->owner);if(owner==ids.end()||owner->second->type!="DICTIONARY")return false;checks+=3u;
        }
        checks+=4u;++seen;
    }
    return seen==4u;
}
bool readback(const std::filesystem::path& output,bool projected=false,bool rebound=false){
    dx_iface reader;dx_data data;if(!reader.fileImport(output.string(),&data,false)||data.layers.size()!=4u||data.materials.size()!=2u)return false;
    std::uint32_t paint=0u,other=0u;for(const auto& material:data.materials){if(material.m_name=="Paint")paint=material.handle;if(material.m_name=="OtherPaint")other=material.handle;}
    for(const auto& layer:data.layers){std::uint32_t target=0u;bool present=false;if(!layer.getDxfMaterialHandle(target,present))return false;
        const bool wanted=!projected&&layer.name!="Absent";
        const auto expected=layer.name=="0"?(rebound?other:paint):layer.name=="Paint_Ω"?other:0u;
        if(present!=wanted||target!=(wanted?expected:0u))return false;}
    return true;
}
struct Editing:dx_iface {
    unsigned phase=0u;bool active=true,copyOnly=false,fast=false;unsigned copyFault=0u;std::function<void()> change;
    std::pair<std::size_t,std::size_t> size;
    void writeHeader(DRW_Header& header)override{dx_iface::writeHeader(header);size=A::layerSize(*this);fast=A::layerInactive(*this);if(active&&phase==0u)change();}
    void writeLayers()override{
        if(active&&phase==1u){if(copyOnly){for(auto layer:cData->layers){if(copyFault==0u&&layer.name=="0")layer.handleMaterialS="3";if(copyFault==1u&&layer.name=="Null")layer.handleMaterialS.clear();if(copyFault==2u&&layer.name=="Absent")layer.handleMaterialS="0";dxfW->writeLayer(&layer);}return;}change();}
        dx_iface::writeLayers();
    }
    void writeBlocks()override{if(active&&phase==2u)change();dx_iface::writeBlocks();}
    void writeEntities()override{dx_iface::writeEntities();if(active&&phase==3u)change();}
    bool finalizeDxfWrite()override{if(active&&phase==4u)change();return dx_iface::finalizeDxfWrite();}
};
struct Extra:dx_iface {
    bool invalid=false;
    void writeLayers()override{dx_iface::writeLayers();DRW_Layer layer;layer.name="Generated";layer.handle=0xEF17u;layer.handleMaterialS=invalid?"EBAD":"2";dxfW->writeLayer(&layer);}
};
struct Replay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t mutations=0u,reached=0u,unreached=0u;
    bool finalizeDxfWrite()override{
        const auto fail=[&](int line){std::cerr<<"Layer replay line="<<line<<" mutations="<<mutations<<" faults="<<reached<<" unreached="<<unreached<<'\n';return false;};
        const auto fields=wire(previous,binary);std::ifstream file(previous,std::ios::binary);const std::string bytes((std::istreambuf_iterator<char>(file)),{});
        std::size_t begin=0u,end=0u;for(std::size_t i=0u;i+1u<fields.size();++i)if(fields[i].text=="SECTION"&&fields[i+1u].text=="TABLES"){
            begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;}
        if(end<=begin)return fail(__LINE__);const auto body=bytes.substr(begin,end-begin);
        dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        if(!A::layerReplay(*this,view))return fail(__LINE__);bool selected=false;std::string scope;
        for(const auto& field:fields){if(field.begin<begin||field.begin>=end)continue;
            if(field.code==0){selected=field.text=="LAYER";scope.clear();}if(field.code==100)scope=field.text;
            if(!selected||(field.code!=0&&field.code!=5&&field.code!=330&&field.code!=2&&field.code!=347&&field.code!=100))continue;
            auto changed=body;auto offset=field.value-begin;if(binary)changed.at(offset)^=1;else{while(changed.at(offset)==' '||changed.at(offset)=='\t')++offset;changed.at(offset)=changed.at(offset)=='F'?'E':'F';}
            auto bad=view;bad.bytes=changed;if(A::layerReplay(*this,bad)||!A::layerReplay(*this,view))return fail(__LINE__);++mutations;
        }
        for(const auto& field:fields)if(field.begin>=begin&&field.begin<end&&field.code==347){
            for(unsigned mode=0u;mode<3u;++mode){auto changed=body;const auto offset=field.begin-begin;const auto original=body.substr(offset,field.end-field.begin);
                if(mode==0u)changed.erase(offset,field.end-field.begin);
                if(mode==1u)changed.insert(offset,original);
                if(mode==2u){std::string open,close;if(binary){open=std::string("\x66\0{AUTHORED\0",12);close=std::string("\x66\0}\0",4);}else{open="102\n{AUTHORED\n";close="102\n}\n";}changed.replace(offset,field.end-field.begin,open+original+close);}
                auto bad=view;bad.bytes=changed;if(A::layerReplay(*this,bad)||!A::layerReplay(*this,view))return fail(__LINE__);++mutations;
            }
        }
        unsigned untouched=0u;for(long offset=0;offset<256&&untouched<2u;++offset){const auto before=materialFailedAllocations;const bool good=A::layerReplay(*this,view,offset);
            if(materialFailedAllocations!=before){if(good)return fail(__LINE__);++reached;untouched=0u;}else{if(!good)return fail(__LINE__);++unreached;++untouched;}
            if(!A::layerReplay(*this,view))return fail(__LINE__);
        }
        return untouched==2u&&dx_iface::finalizeDxfWrite();
    }
};
bool run(const std::filesystem::path& dir){
    const auto input=dir/"input.dxf",output=dir/"output.dxf";
    std::size_t profiles=0u,fields=0u,readbacks=0u,callbacks=0u,retries=0u,limits=0u,invalid=0u,mutations=0u,reached=0u,unreached=0u,fast=0u,projections=0u;
    const auto fail=[&](int line){std::cerr<<"Layer binding line="<<line<<" profiles="<<profiles<<" callbacks="<<callbacks<<" mutations="<<mutations<<'\n';return false;};
    for(const std::string version:{"AC1021","AC1024","AC1027","AC1032"})for(bool inputBinary:{false,true})for(bool binary:{false,true})for(bool anonymous:{false,true}){
        const auto v=version=="AC1021"?DRW::AC1021:version=="AC1024"?DRW::AC1024:version=="AC1032"?DRW::AC1032:DRW::AC1027;
        dx_iface writer;dx_data data;if(!write(input,recipe(dir,version),inputBinary,version)||!writer.fileImport(input.string(),&data,false))return fail(__LINE__);
        if(anonymous)for(auto& layer:data.layers)layer.handle=0u;
        if(!writer.fileExport(output.string(),v,binary,&data,false)||!proof(wire(output,binary),fields)||!readback(output))return fail(__LINE__);++profiles;++readbacks;
    }
    for(bool binary:{false,true})for(unsigned phase=0u;phase<5u;++phase)for(unsigned what=0u;what<9u;++what){
        if(phase==1u&&what>0u)continue;
        Editing writer;writer.phase=phase;dx_data data;if(!write(input,recipe(dir,"AC1027"),binary,"AC1027")||!writer.fileImport(input.string(),&data,false))return fail(__LINE__);
        auto& zero=find(data,"0");const auto saved=zero;auto& absent=find(data,"Absent");const auto oldAbsent=absent;const auto owner=data.materials.front().parentHandle;const auto generation=data.importGeneration;
        writer.change=[&]{if(what==0u)zero.handleMaterialS="3";if(what==1u)zero.handleMaterialS.clear();if(what==2u)zero.handle=0xEF00u;if(what==3u)zero.name="Changed";if(what==4u)zero.parentHandle=0xEF00u;
            if(what==5u)absent.handleMaterialS="2";if(what==6u)data.materials.front().parentHandle=0xEF00u;if(what==7u)++data.importGeneration;if(what==8u)data.sourceFormat=dx_source_format::DWG;};
        sentinel(output);if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++callbacks;
        writer.active=false;zero=saved;absent=oldAbsent;data.materials.front().parentHandle=owner;data.importGeneration=generation;data.sourceFormat=dx_source_format::DXF;
        if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!readback(output))return fail(__LINE__);++retries;
    }
    for(bool binary:{false,true}){
        Editing writer;writer.active=false;dx_data data;if(!write(input,recipe(dir,"AC1027"),binary,"AC1027")||!writer.fileImport(input.string(),&data,false))return fail(__LINE__);
        if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);const auto exact=writer.size;if(exact.first!=4u)return fail(__LINE__);
        for(bool rows:{false,true}){A::layerLimit(writer,exact.first-(rows?1u:0u),exact.second-(rows?0u:1u));sentinel(output);
            if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++limits;A::layerLimit(writer,exact.first,exact.second);
            if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;}
        auto& zero=find(data,"0");for(const auto* bad:{"EBAD","E301","100000000","+2"," 2","2 ","0x2","FFFFFFFF","00000000000000002"}){
            zero.handleMaterialS=bad;sentinel(output);if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++invalid;
            zero.handleMaterialS="2";if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;
        }
        writer.active=true;writer.phase=1u;writer.copyOnly=true;
        for(unsigned fault=0u;fault<3u;++fault){writer.copyFault=fault;sentinel(output);
            if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++callbacks;writer.active=false;
            if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;writer.active=true;}
        writer.active=false;
        Extra extra;if(!extra.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        dx_iface extraReader;dx_data extraData;if(!extraReader.fileImport(output.string(),&extraData,false)||extraData.layers.size()!=5u)return fail(__LINE__);
        std::uint32_t generated=0u;bool generatedPresent=false;if(!find(extraData,"Generated").getDxfMaterialHandle(generated,generatedPresent)||!generatedPresent||generated!=extraData.materials.front().handle)return fail(__LINE__);
        extra.invalid=true;sentinel(output);if(extra.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++invalid;
        extra.invalid=false;if(!extra.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;
        zero.handleMaterialS="0000000000000003";zero.materialHandle.ref=3u;zero.materialHandle.ref64=3u;
        if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!proof(wire(output,binary),fields,false,true)||!readback(output,false,true))return fail(__LINE__);
        zero.handleMaterialS.clear();if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!readback(output,false,true))return fail(__LINE__);
        for(unsigned alias=0u;alias<3u;++alias){zero.handleMaterialS=alias==0u?"2":"3";zero.materialHandle.ref=3u;zero.materialHandle.ref64=alias==1u?0x100000003ull:alias==2u?2u:3u;sentinel(output);
            if(writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!kept(output))return fail(__LINE__);++invalid;}
        zero.handleMaterialS="2";zero.materialHandle=dwgHandle{};if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);++retries;
        for(auto& layer:data.layers)layer.handle=DRW::NoHandle;
        if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false)||!readback(output))return fail(__LINE__);
        const auto previous=dir/(binary?"captured-binary.dxf":"captured-ascii.dxf");if(!writer.fileExport(previous.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        Replay replay;replay.previous=previous;replay.binary=binary;
        if(!replay.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);mutations+=replay.mutations;reached+=replay.reached;unreached+=replay.unreached;
        Editing plain;plain.active=false;dx_data ordinary;Tags empty{{0,"SECTION"},{2,"HEADER"},{9,"$ACADVER"},{1,"AC1027"},{0,"ENDSEC"},{0,"EOF"}};
        if(!write(input,empty,binary,"AC1027")||!plain.fileImport(input.string(),&ordinary,false))return fail(__LINE__);DRW_Layer layer;layer.name="0";ordinary.layers.push_back(layer);
        if(!plain.fileExport(output.string(),DRW::AC1027,binary,&ordinary,false)||!plain.fast||plain.size.first)return fail(__LINE__);++fast;
        plain.active=true;plain.change=[&]{ordinary.layers.front().handleMaterialS="2";};sentinel(output);
        if(plain.fileExport(output.string(),DRW::AC1027,binary,&ordinary,false)||!kept(output))return fail(__LINE__);++callbacks;plain.active=false;ordinary.layers.front().handleMaterialS.clear();
        if(!plain.fileExport(output.string(),DRW::AC1027,binary,&ordinary,false))return fail(__LINE__);++retries;
        // Exercise the existing non-DXF projection using authored models, not a
        // native DWG receipt: it must omit rather than introduce dangling IDs.
        data.sourceFormat=dx_source_format::Unknown;data.materials.clear();data.rawMaterialObjects.clear();data.hasNamedObjectDictionary=false;data.dictionaries.clear();
        if(!writer.fileExport(output.string(),DRW::AC1027,binary,&data,false))return fail(__LINE__);
        for(const auto& tag:wire(output,binary))if(tag.code==347)return fail(__LINE__);if(find(data,"0").handleMaterialS!="2")return fail(__LINE__);++projections;
    }
    // The low-level codec keeps caller graph responsibility, but refuses a
    // supplied material on pre-R2007 targets, including explicit null.
    for(bool binary:{false,true})for(const auto v:{DRW::AC1009,DRW::AC1014,DRW::AC1015,DRW::AC1018}){
        struct Legacy:dx_iface {void writeLayers()override{DRW_Layer layer;layer.name="0";layer.handleMaterialS="0";dxfW->writeLayer(&layer);}} writer;
        dx_data data;sentinel(output);if(writer.fileExport(output.string(),v,binary,&data,false)||!kept(output))return fail(__LINE__);++invalid;
    }
    std::cout<<"Layer material profiles="<<profiles<<"; independent fields="<<fields<<"; readbacks="<<readbacks<<"; callback rollbacks="<<callbacks<<"; corrected retries="<<retries<<"; exact/one-under limits="<<limits
        <<"; invalid pointer refusals="<<invalid<<"; staged field refusals="<<mutations<<"; reached inspector faults="<<reached<<"; unreached offsets="<<unreached<<"; inactive2D profiles="<<fast<<"; legacy projection models="<<projections<<'\n';
    return profiles==32u&&readbacks==32u&&callbacks==82u&&retries==108u&&limits==4u&&invalid==34u&&mutations>0u&&reached>0u&&unreached==4u&&fast==2u&&projections==2u;
}
}
void testLayerMaterialBindings(TestContext& t){
    const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-layer-material-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));std::filesystem::create_directory(dir);
    const bool passed=layerMaterialControls::run(dir);if(passed){std::error_code error;std::filesystem::remove_all(dir,error);}else std::cerr<<"Layer material evidence: "<<dir<<'\n';
    t.expect(passed,"LAYER material output, closure and failure recovery");
}

namespace materialBodyControls {
using namespace materialConsumerControls;
using A=DxIfaceMaterialReferenceTestAccess;
struct Editing:dx_iface {
    bool active=true;unsigned phase=0u;std::function<void()> change;
    void writeHeader(DRW_Header& header)override{dx_iface::writeHeader(header);if(active&&phase==0u)change();}
    void writeEntities()override{dx_iface::writeEntities();if(active&&phase==1u)change();}
    void writeObjects()override{if(active&&phase==2u)change();dx_iface::writeObjects();}
    bool finalizeDxfWrite()override{if(active&&phase==3u)change();return dx_iface::finalizeDxfWrite();}
};
struct OutputReplay:dx_iface {
    std::filesystem::path previous;bool binary=false;std::size_t corruptions=0u;
    bool finalizeDxfWrite()override {
        const auto fields=wire(previous,binary);std::ifstream input(previous,std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(input)),{});std::size_t begin=0u,end=0u;
        for(std::size_t i=0;i+1u<fields.size();++i)if(fields[i].text=="SECTION"&&fields[i+1u].text=="OBJECTS") {
            begin=fields[i+1u].end;for(auto j=i+2u;j<fields.size();++j)if(fields[j].code==0&&fields[j].text=="ENDSEC"){end=fields[j].begin;break;}break;
        }
        if(end<=begin)return false;const auto body=bytes.substr(begin,end-begin);
        dxfRW::DxfObjectsWriteView view{body,DRW::AC1027,binary,"UTF-8",dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        if(!A::materialReplay(*this,view))return false;
        bool material=false;
        for(const auto& field:fields) {
            if(field.code==0)material=field.text=="MATERIAL";
            if(!material||field.begin<begin||field.begin>=end||field.code==0)continue;
            auto changed=body;auto offset=field.value-begin;
            if(binary)changed.at(offset)^=1;
            else {while(changed.at(offset)==' '||changed.at(offset)=='\t')++offset;changed.at(offset)=changed.at(offset)=='F'?'E':'F';}
            auto bad=view;bad.bytes=changed;
            if(A::materialReplay(*this,bad)||!A::materialReplay(*this,view))return false;++corruptions;
        }
        return dx_iface::finalizeDxfWrite();
    }
};
using Edit=std::pair<const char*,std::function<void(DRW_Material&)>>;
}
}
