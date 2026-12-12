#line 6235 "tests/gbk_codepage_tests.cpp"
namespace {
void testDwgTvTuModernDxfCharacterization(TestContext& t) {
    struct SourceObservation {
        std::vector<std::uint8_t> wire;
        std::string typed;
        std::uint8_t sentinel {0};
        bool valid {false};
    };
    const auto captureSource = [](DRW::Version version,
                                  const std::string& value) {
        SourceObservation result;
        DRW_TextCodec writerCodec;
        writerCodec.setVersion(version, false);
        if (version <= DRW::AC1018)
            writerCodec.setCodePage("ANSI_1252", false);
        dwgBufferW writer(&writerCodec);
        writer.putVariableText(version, value);
        writer.putRawChar8(0xA7u);
        result.wire = writer.data();
        if (!writer.isGood() || result.wire.empty())
            return result;

        DRW_TextCodec readerCodec;
        readerCodec.setVersion(version, false);
        if (version <= DRW::AC1018)
            readerCodec.setCodePage("ANSI_1252", false);
        dwgBuffer reader(result.wire.data(), result.wire.size(), &readerCodec);
        result.typed = reader.getVariableText(version);
        result.sentinel = reader.getRawChar8();
        result.valid = reader.isGood();
        return result;
    };
    const auto hex = [](const std::vector<std::uint8_t>& bytes) {
        static constexpr char digits[] = "0123456789ABCDEF";
        std::string result;
        result.reserve(bytes.size() * 2u);
        for (std::uint8_t byte : bytes) {
            result.push_back(digits[byte >> 4]);
            result.push_back(digits[byte & 0x0Fu]);
        }
        return result;
    };
    const auto hexString = [&hex](const std::string& value) {
        std::vector<std::uint8_t> bytes(value.begin(), value.end());
        return hex(bytes);
    };
    struct WireOracle {
        std::vector<std::uint8_t> bytes;
        unsigned bitPosition {0};

        void bit(bool value) {
            if (bitPosition == 0)
                bytes.push_back(0);
            if (value)
                bytes.back() = static_cast<std::uint8_t>(bytes.back()
                    | static_cast<std::uint8_t>(1u << (7u - bitPosition)));
            bitPosition = (bitPosition + 1u) & 7u;
        }

        void rawByte(std::uint8_t value) {
            if (bitPosition == 0) {
                bytes.push_back(value);
                return;
            }
            bytes.back() = static_cast<std::uint8_t>(bytes.back()
                | static_cast<std::uint8_t>(value >> bitPosition));
            bytes.push_back(static_cast<std::uint8_t>(
                value << (8u - bitPosition)));
        }

        void bitShort(std::uint16_t value) {
            if (value < 256u) {
                bit(false);
                bit(true);
                rawByte(static_cast<std::uint8_t>(value));
            } else {
                bit(false);
                bit(false);
                rawByte(static_cast<std::uint8_t>(value & 0xFFu));
                rawByte(static_cast<std::uint8_t>(value >> 8));
            }
        }
    };
    struct Row {
        const char* name;
        std::string source;
        std::string expectedTvPayload;
        std::string expectedTv;
        std::string expectedTu;
        std::string expectedTvDxfRaw;
        std::string expectedTuDxfRaw;
    };
    const Row rows[] = {
        {"bmp-scalar", "prefix \xCE\xA9 suffix",
         "prefix \\U+03A9 suffix", "prefix \xCE\xA9 suffix",
         "prefix \xCE\xA9 suffix", "prefix \xCE\xA9 suffix",
         "prefix \xCE\xA9 suffix"},
        {"literal-cif", "literal \\U+0041 suffix",
         "literal \\U+0041 suffix", "literal A suffix",
         "literal \\U+0041 suffix", "literal A suffix",
         "literal \\U+005CU+0041 suffix"},
        {"lone-surrogate-escape", "literal \\U+D800 suffix",
         "literal \\U+D800 suffix", "literal \\U+D800 suffix",
         "literal \\U+D800 suffix", "literal \\U+005CU+D800 suffix",
         "literal \\U+005CU+D800 suffix"}
    };
    const auto expectedWire = [](DRW::Version version, const Row& row) {
        WireOracle oracle;
        if (version <= DRW::AC1018) {
            std::string payload = row.expectedTvPayload;
            payload.push_back('\0');
            oracle.bitShort(static_cast<std::uint16_t>(payload.size()));
            for (unsigned char value : payload)
                oracle.rawByte(value);
        } else {
            std::vector<std::uint16_t> units;
            for (std::size_t i = 0; i < row.source.size();) {
                const unsigned char first =
                    static_cast<unsigned char>(row.source[i]);
                if (first == 0xCEu && i + 1 < row.source.size()
                    && static_cast<unsigned char>(row.source[i + 1]) == 0xA9u) {
                    units.push_back(0x03A9u);
                    i += 2;
                } else if (first < 0x80u) {
                    units.push_back(first);
                    ++i;
                } else {
                    return std::vector<std::uint8_t>{};
                }
            }
            units.push_back(0);
            oracle.bitShort(static_cast<std::uint16_t>(units.size()));
            for (std::uint16_t unit : units) {
                oracle.rawByte(static_cast<std::uint8_t>(unit & 0xFFu));
                oracle.rawByte(static_cast<std::uint8_t>(unit >> 8));
            }
        }
        oracle.rawByte(0xA7u);
        return oracle.bytes;
    };

    std::size_t cases = 0;
    for (const Row& row : rows) {
        const SourceObservation tv = captureSource(DRW::AC1018, row.source);
        const SourceObservation tu = captureSource(DRW::AC1021, row.source);
        const bool sourcePaths = tv.valid && tu.valid
            && tv.sentinel == 0xA7u && tu.sentinel == 0xA7u
            && tv.typed == row.expectedTv && tu.typed == row.expectedTu
            && tv.wire == expectedWire(DRW::AC1018, row)
            && tu.wire == expectedWire(DRW::AC1021, row);
        t.expect(sourcePaths,
                 "generated DWG TV and TU paths retain typed value and following wire sentinel");

        const auto writeModernTarget = [](const std::string& value,
                                          std::string& bytes,
                                          std::string& firstRaw,
                                          std::string& firstTyped) {
            std::ostringstream output(std::ios::binary);
            dxfWriterAscii writer(&output);
            writer.setVersion("AC1027", true);
            writer.setTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
            const bool encoded = writer.writeUtf8String(1, value)
                && writer.writeUtf8String(2, "AFTER-TEXT");
            bytes = output.str();
            if (!encoded || writer.hasWriteError())
                return false;
            std::istringstream input(bytes, std::ios::binary);
            dxfReaderAscii reader(&input);
            reader.setVersion("AC1027", true);
            int code = 0;
            if (!reader.readRec(&code) || code != 1)
                return false;
            firstRaw = reader.getRawValue();
            firstTyped = reader.getUtf8String();
            return reader.readRec(&code) && code == 2
                && reader.getRawValue() == "AFTER-TEXT"
                && reader.getUtf8String() == "AFTER-TEXT";
        };

        std::string tvBytes, tvRaw, tvTyped;
        std::string tuBytes, tuRaw, tuTyped;
        const bool tvOutput = writeModernTarget(tv.typed, tvBytes, tvRaw, tvTyped);
        const bool tuOutput = writeModernTarget(tu.typed, tuBytes, tuRaw, tuTyped);
        const bool targetMatches = tvOutput && tuOutput
            && tvRaw == row.expectedTvDxfRaw && tvTyped == tv.typed
            && tuRaw == row.expectedTuDxfRaw && tuTyped == tu.typed
            && tvBytes.find(row.expectedTvDxfRaw) != std::string::npos
            && tuBytes.find(row.expectedTuDxfRaw) != std::string::npos;
        t.expect(targetMatches,
                 "modern DXF raw bytes and decoded values remain separately observable, with next group intact");
        if (!targetMatches) {
            std::cerr << "TV/TU target detail " << row.name
                      << ": tvOutput=" << tvOutput << " tuOutput=" << tuOutput
                      << " tvRaw=" << hexString(tvRaw)
                      << " tvTyped=" << hexString(tvTyped)
                      << " tuRaw=" << hexString(tuRaw)
                      << " tuTyped=" << hexString(tuTyped)
                      << " tvExpectedRaw=" << hexString(row.expectedTvDxfRaw)
                      << " tuExpectedRaw=" << hexString(row.expectedTuDxfRaw)
                      << " expectedTv=" << hexString(row.expectedTv)
                      << " expectedTu=" << hexString(row.expectedTu)
                      << '\n';
        }

        std::cout << "DWG TV/TU characterization " << row.name
                  << ": TV-wire=" << hex(tv.wire)
                  << " TV-typed=" << tv.typed
                  << " TU-wire=" << hex(tu.wire)
                  << " TU-typed=" << tu.typed
                  << " target=" << (tvOutput && tuOutput ? "PASS" : "FAIL")
                  << '\n';
        ++cases;
    }
    std::cout << "Generated DWG TV/TU → AC1027 DXF characterization: "
              << cases << " rows; observational only, not an escape-policy ruling\n";
}

template<typename Row, typename Cleanup>
bool verifyTvTuXRecordTarget(TestContext& t, const Row& row,
                             const std::filesystem::path& targetPath,
                             Cleanup& cleanup, dx_data& xrecordProjection,
                             const char* xrecordDictionaryName,
                             const char* xrecordRootName,
                             const char* xrecordFollowingValue, bool binary) {
    const std::string suffix = binary ? "-xrecord-binary.dxf"
                                      : "-xrecord-ascii.dxf";
    const auto outputPath = targetPath.parent_path()
        / (targetPath.stem().string() + suffix);
    cleanup.paths.push_back(outputPath);
    dx_iface xrecordExporter;
    const bool written = xrecordExporter.fileExport(
        outputPath.string(), DRW::AC1027, binary, &xrecordProjection,
        false, true, dx_dxfSourceTextPolicy::Compatible,
        DRW::DxfTextWritePolicy::RequireLossless);

    std::string rawValue, rawFollowing;
    bool terminalEof = false;
    bool targetVersion = false;
    bool binaryHeaderValid = !binary;
    if (written) {
        std::ifstream file(outputPath, std::ios::binary);
        const std::string bytes(
            (std::istreambuf_iterator<char>(file)),
            std::istreambuf_iterator<char>());
        std::istringstream input(bytes, std::ios::binary);
        if (binary) {
            const std::string binaryMagic(
                "AutoCAD Binary DXF\r\n\x1a\0", 22u);
            binaryHeaderValid = bytes.size() >= binaryMagic.size()
                && bytes.compare(0, binaryMagic.size(), binaryMagic) == 0;
            if (binaryHeaderValid)
                input.seekg(static_cast<std::streamoff>(binaryMagic.size()),
                            std::ios::beg);
        }
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        int code = 0;
        std::string objectName;
        bool expectVersion = false;
        while (reader->readRec(&code)) {
            if (expectVersion) {
                targetVersion = code == 1
                    && reader->getRawValue() == "AC1027";
                expectVersion = false;
            }
            if (code == 9 && reader->getRawValue() == "$ACADVER")
                expectVersion = true;
            if (code == 0) {
                objectName = reader->getString();
                if (objectName == "EOF") {
                    const std::streampos eofPosition = input.tellg();
                    terminalEof = eofPosition != std::streampos(-1)
                        && static_cast<std::streamoff>(eofPosition)
                            == static_cast<std::streamoff>(bytes.size());
                    break;
                }
            } else if (objectName == "XRECORD" && code == 1) {
                rawValue = reader->getRawValue();
            } else if (objectName == "XRECORD" && code == 2) {
                rawFollowing = reader->getRawValue();
            }
        }
        terminalEof = terminalEof && binaryHeaderValid;
        if (!binary)
            targetVersion = targetVersion
                && validateAsciiDxfStructure(bytes);
    }

    dx_data reopened;
    dx_iface xrecordImporter;
    const bool readBack = written && xrecordImporter.fileImport(
        outputPath.string(), &reopened, false);
    std::string typedValue;
    std::uint32_t emittedDictionaryHandle = 0;
    if (reopened.hasNamedObjectDictionary) {
        for (const DRW_Dictionary::Entry& entry :
             reopened.namedObjectDictionary.m_entries) {
            if (entry.m_name == xrecordDictionaryName)
                emittedDictionaryHandle = entry.m_handle;
        }
    }
    std::uint32_t emittedRecordHandle = 0;
    for (const DRW_Dictionary& dictionary : reopened.dictionaries) {
        if (dictionary.handle != emittedDictionaryHandle
            || dictionary.parentHandle
                != reopened.namedObjectDictionary.handle)
            continue;
        for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
            if (entry.m_name == xrecordRootName)
                emittedRecordHandle = entry.m_handle;
        }
    }
    bool graphClosed = false;
    if (reopened.xRecords.size() == 1u
        && reopened.xRecords.front().handle == emittedRecordHandle
        && emittedRecordHandle != 0
        && reopened.xRecords.front().parentHandle
            == emittedDictionaryHandle
        && reopened.xRecords.front().m_dataEntries.size() == 2u
        && reopened.xRecords.front().m_dataEntries[0].code() == 1
        && reopened.xRecords.front().m_dataEntries[0].type()
            == DRW_Variant::STRING
        && reopened.xRecords.front().m_dataEntries[0].content.s != nullptr
        && reopened.xRecords.front().m_dataEntries[1].code() == 2
        && reopened.xRecords.front().m_dataEntries[1].type()
            == DRW_Variant::STRING
        && reopened.xRecords.front().m_dataEntries[1].content.s != nullptr
        && *reopened.xRecords.front().m_dataEntries[1].content.s
            == xrecordFollowingValue) {
        typedValue =
            *reopened.xRecords.front().m_dataEntries[0].content.s;
        graphClosed = true;
    }
    const bool complete = readBack && terminalEof && targetVersion
        && rawValue == row.expectedXRecordRaw
        && rawFollowing == xrecordFollowingValue
        && typedValue == row.expectedXRecord && graphClosed;
    t.expect(complete,
             binary
                 ? "generated TV/TU XRECORD retains exact AC1027 Binary DXF bytes, semantic value, owner graph, and following value"
                 : "generated TV/TU XRECORD retains exact AC1027 ASCII DXF bytes, semantic value, owner graph, and following value");
    if (!complete) {
        std::cerr << "TV/TU XRECORD target detail " << row.label
                  << (binary ? " Binary" : " ASCII")
                  << ": written=" << written << " read=" << readBack
                  << " eof=" << terminalEof << " version=" << targetVersion
                  << " raw=[" << rawValue << "] typed=[" << typedValue
                  << "] graph=" << graphClosed
                  << " following=[" << rawFollowing << "]\n";
    }
    return complete;
}

template<typename Row, typename Cleanup>
void verifyTvTuEntityTarget(TestContext& t, const Row& row,
                            const std::filesystem::path& targetPath,
                            Cleanup& cleanup, dx_data& xrecordProjection,
                            const char* xrecordDictionaryName,
                            const char* xrecordRootName,
                            const char* xrecordFollowingValue,
                            bool readExpected, bool exported) {
    std::ifstream targetInput(targetPath, std::ios::binary);
    const std::string targetBytes(
        (std::istreambuf_iterator<char>(targetInput)),
        std::istreambuf_iterator<char>());
    std::istringstream physicalInput(targetBytes);
    std::string currentEntity;
    std::string targetTextRaw, targetMTextRaw;
    std::string targetXRecordRaw;
    std::string targetXRecordFollowingRaw;
    std::vector<std::string> entityOrder;
    bool targetEof = false;
    bool sawAcadver = false;
    bool expectAcadverValue = false;
    double lineX = 0.0, lineY = 0.0, lineZ = 0.0;
    double endX = 0.0, endY = 0.0, endZ = 0.0;
    std::string codeLine, valueLine;
    while (std::getline(physicalInput, codeLine)
           && std::getline(physicalInput, valueLine)) {
        if (!codeLine.empty() && codeLine.back() == '\r')
            codeLine.pop_back();
        if (!valueLine.empty() && valueLine.back() == '\r')
            valueLine.pop_back();
        const auto first = codeLine.find_first_not_of(" \t");
        const auto last = codeLine.find_last_not_of(" \t");
        if (first == std::string::npos)
            break;
        const std::string_view codeText(codeLine.data() + first,
                                         last - first + 1u);
        int code = 0;
        const auto parsed = std::from_chars(codeText.data(),
            codeText.data() + codeText.size(), code);
        if (parsed.ec != std::errc{}
            || parsed.ptr != codeText.data() + codeText.size())
            break;

        if (expectAcadverValue) {
            sawAcadver = code == 1 && valueLine == "AC1027";
            expectAcadverValue = false;
        }
        if (code == 9 && valueLine == "$ACADVER")
            expectAcadverValue = true;
        if (code == 0) {
            currentEntity = valueLine;
            if (currentEntity == "EOF") {
                targetEof = true;
                break;
            }
            if (currentEntity == "TEXT" || currentEntity == "MTEXT"
                || currentEntity == "LINE")
                entityOrder.push_back(currentEntity);
        } else if (currentEntity == "TEXT" && code == 1) {
            targetTextRaw = valueLine;
        } else if (currentEntity == "MTEXT" && (code == 3 || code == 1)) {
            targetMTextRaw += valueLine;
        } else if (currentEntity == "XRECORD" && code == 1) {
            targetXRecordRaw = valueLine;
        } else if (currentEntity == "XRECORD" && code == 2) {
            targetXRecordFollowingRaw = valueLine;
        } else if (currentEntity == "LINE") {
            const auto numeric = [&valueLine]() {
                try {
                    return std::stod(valueLine);
                } catch (...) {
                    return std::numeric_limits<double>::quiet_NaN();
                }
            };
            if (code == 10) lineX = numeric();
            if (code == 20) lineY = numeric();
            if (code == 30) lineZ = numeric();
            if (code == 11) endX = numeric();
            if (code == 21) endY = numeric();
            if (code == 31) endZ = numeric();
        }
    }
    dx_data targetData;
    dx_iface targetImporter;
    const bool targetRead = targetImporter.fileImport(
        targetPath.string(), &targetData, false);
    std::string targetText, targetMText;
    std::string targetXRecord;
    bool targetXRecordGraph = false;
    std::uint32_t targetXRecordDictionaryHandle = 0;
    if (targetData.hasNamedObjectDictionary) {
        for (const DRW_Dictionary::Entry& entry :
             targetData.namedObjectDictionary.m_entries) {
            if (entry.m_name == xrecordDictionaryName)
                targetXRecordDictionaryHandle = entry.m_handle;
        }
    }
    std::uint32_t targetXRecordHandle = 0;
    for (const DRW_Dictionary& dictionary : targetData.dictionaries) {
        if (dictionary.handle != targetXRecordDictionaryHandle
            || dictionary.parentHandle
                != targetData.namedObjectDictionary.handle)
            continue;
        for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
            if (entry.m_name == xrecordRootName)
                targetXRecordHandle = entry.m_handle;
        }
    }
    if (targetData.xRecords.size() == 1u
        && targetData.xRecords.front().handle == targetXRecordHandle
        && targetData.xRecords.front().handle != 0
        && targetData.xRecords.front().parentHandle
            == targetXRecordDictionaryHandle
        && targetData.xRecords.front().m_dataEntries.size() == 2u
        && targetData.xRecords.front().m_dataEntries[0].code() == 1
        && targetData.xRecords.front().m_dataEntries[0].type()
            == DRW_Variant::STRING
        && targetData.xRecords.front().m_dataEntries[0].content.s != nullptr
        && targetData.xRecords.front().m_dataEntries[1].code() == 2
        && targetData.xRecords.front().m_dataEntries[1].type()
            == DRW_Variant::STRING
        && targetData.xRecords.front().m_dataEntries[1].content.s != nullptr
        && *targetData.xRecords.front().m_dataEntries[1].content.s
            == xrecordFollowingValue) {
        targetXRecord = *targetData.xRecords.front().m_dataEntries[0].content.s;
        targetXRecordGraph = true;
    }
    bool targetLine = false;
    if (targetData.mBlock != nullptr) {
        for (const DRW_Entity* entity : targetData.mBlock->ent) {
            if (entity->eType == DRW::MTEXT) {
                const auto* value = dynamic_cast<const DRW_MText*>(entity);
                if (value != nullptr)
                    targetMText = value->text;
            } else if (entity->eType == DRW::TEXT) {
                const auto* value = dynamic_cast<const DRW_Text*>(entity);
                if (value != nullptr)
                    targetText = value->text;
            }
            if (const auto* value = dynamic_cast<const DRW_Line*>(entity))
                targetLine = value->basePoint.x == 34.0
                    && value->basePoint.y == 35.0
                    && value->basePoint.z == 36.0
                    && value->secPoint.x == 37.0
                    && value->secPoint.y == 38.0
                    && value->secPoint.z == 39.0;
        }
    }
    const bool expectedOrder = entityOrder.size() >= 3
        && entityOrder[0] == "TEXT" && entityOrder[1] == "MTEXT"
        && entityOrder[2] == "LINE";
    const bool expectedRawAndSemantic = targetTextRaw == row.expectedTextRaw
        && targetMTextRaw == row.expectedMTextRaw
        && targetRead && targetData.mBlock != nullptr
        && targetText == row.expectedText && targetMText == row.expectedMText
        && targetLine && targetData.mBlock->ent.size() == 3;
    const bool targetComplete = targetEof
        && sawAcadver && validateAsciiDxfStructure(targetBytes)
        && expectedOrder && expectedRawAndSemantic
        && lineX == 34.0 && lineY == 35.0 && lineZ == 36.0
        && endX == 37.0 && endY == 38.0 && endZ == 39.0;
    t.expect(targetComplete,
             "target DXF contains exact physical text, typed values, AC1027 header, EOF, and following LINE geometry");
    if (!targetComplete) {
        std::cerr << "TV/TU entity target detail " << row.label
                  << ": eof=" << targetEof
                  << " version=" << sawAcadver << " targetRead=" << targetRead
                  << " order=" << expectedOrder
                  << " textRaw=[" << targetTextRaw << "] text=[" << targetText
                  << "] mtextRaw=[" << targetMTextRaw << "] mtext=[" << targetMText
                  << "] line=" << lineX << ',' << lineY << ',' << lineZ
                  << " -> " << endX << ',' << endY << ',' << endZ
                  << " lineRead=" << targetLine
                  << " xrecordRaw=[" << targetXRecordRaw << "] xrecord=["
                  << targetXRecord << "] xrecordGraph=" << targetXRecordGraph
                  << " expectedTextRaw=[" << row.expectedTextRaw
                  << "] expectedMtextRaw=[" << row.expectedMTextRaw
                  << "] expectedXRecordRaw=[" << row.expectedXRecordRaw
                  << "] bytes=" << targetBytes.size() << '\n';
    }
    std::cout << "Generated DWG entity TV/TU integration " << row.label
              << ": read=" << readExpected << " export=" << exported
              << " output=" << (targetComplete ? "PASS" : "FAIL") << '\n';

    const bool xrecordAsciiComplete = verifyTvTuXRecordTarget(
        t, row, targetPath, cleanup, xrecordProjection, xrecordDictionaryName,
        xrecordRootName, xrecordFollowingValue, false);
    const bool xrecordBinaryComplete = verifyTvTuXRecordTarget(
        t, row, targetPath, cleanup, xrecordProjection, xrecordDictionaryName,
        xrecordRootName, xrecordFollowingValue, true);
    std::cout << "Generated DWG XRECORD TV/TU integration " << row.label
              << ": ASCII=" << xrecordAsciiComplete
              << " Binary=" << xrecordBinaryComplete << '\n';
}

void testDwgTvTuEntityIntegration(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    struct Cleanup {
        std::vector<std::filesystem::path> paths;
        ~Cleanup() {
            std::error_code ignored;
            for (const auto& path : paths)
                std::filesystem::remove(path, ignored);
        }
    } cleanup;
    const std::string textSource = "TEXT \\U+0041 \xCE\xA9";
    const std::string mtextSource = "MTEXT \\U+0041 \xCE\xA9";
    struct VersionRow {
        DRW::Version version;
        const char* label;
        std::string expectedText;
        std::string expectedMText;
        std::string expectedTextRaw;
        std::string expectedMTextRaw;
        std::string expectedXRecord;
        std::string expectedXRecordRaw;
    };
    const VersionRow rows[] = {
        {DRW::AC1018, "AC1018-TV", "TEXT A \xCE\xA9", "MTEXT A \xCE\xA9",
         "TEXT A \xCE\xA9", "MTEXT A \xCE\xA9",
         "XRECORD A", "XRECORD A"},
        {DRW::AC1021, "AC1021-TU", textSource, mtextSource,
         "TEXT \\U+005CU+0041 \xCE\xA9",
         "MTEXT \\U+005CU+0041 \xCE\xA9",
         "XRECORD \\U+0041",
         "XRECORD \\U+005CU+0041"}
    };
    constexpr const char* xrecordRootName = "LOCAL_TV_TU_XRECORD";
    constexpr const char* xrecordDictionaryName = "LOCAL_TV_TU_TEXT";
    constexpr const char* xrecordFollowingValue = "AFTER-XRECORD";
    constexpr const char* xrecordSource = "XRECORD \\U+0041";

    // Legacy XRECORD text rejects literal CIF prefixes until a safe
    // interoperable spelling exists; a corrected value must still encode.
    struct LegacyXRecordProbe : DRW_XRecord {
        using DRW_XRecord::encodeDwg;
    } legacyProbe;
    legacyProbe.m_dataEntries.emplace_back(1, UTF8STRING(xrecordSource));
    dwgBufferW legacyBody;
    dwgBufferW legacyHandles;
    const bool literalRefused = !legacyProbe.encodeDwg(
        DRW::AC1018, &legacyBody, nullptr, &legacyHandles)
        && legacyBody.bitCount() == 0u && legacyHandles.bitCount() == 0u;
    legacyProbe.m_dataEntries.clear();
    legacyProbe.m_dataEntries.emplace_back(1, UTF8STRING("XRECORD A"));
    const bool correctedEncoded = legacyProbe.encodeDwg(
        DRW::AC1018, &legacyBody, nullptr, &legacyHandles);
    t.expect(literalRefused && correctedEncoded,
             "legacy XRECORD refuses literal CIF and accepts a corrected value");

    for (const VersionRow& row : rows) {
        const std::string stem = "libdxfrw-tv-tu-entity-"
            + std::to_string(nonce) + "-"
            + std::to_string(static_cast<int>(row.version));
        const auto sourcePath = std::filesystem::temp_directory_path()
            / (stem + ".dwg");
        const auto targetPath = std::filesystem::temp_directory_path()
            / (stem + ".dxf");
        cleanup.paths.push_back(sourcePath);
        cleanup.paths.push_back(targetPath);

        dwgRW writer(sourcePath.string().c_str());
        class Source final : public dx_iface {
        public:
            explicit Source(dwgRW& writer) : writer(writer) {
                cData = &data;
                currentBlock = data.mBlock;
                text.height = 1.0;
                text.text = "TEXT \\U+0041 \xCE\xA9";
                mtext.height = 1.0;
                mtext.widthscale = 24.0;
                mtext.basePoint = {4.0, 5.0, 0.0};
                mtext.secPoint = {1.0, 0.0, 0.0};
                mtext.text = "MTEXT \\U+0041 \xCE\xA9";
                line.basePoint = {34.0, 35.0, 36.0};
                line.secPoint = {37.0, 38.0, 39.0};
            }
            void writeDwgClasses() override {
                xrecordDictionaryHandle = writer.allocNextHandle();
                xrecordHandle = writer.allocNextHandle();
                registeredXRecordDictionary = xrecordDictionaryHandle != 0
                    && xrecordHandle != 0
                    && writer.registerDwgNamedObjectDictionaryEntry(
                        "LOCAL_TV_TU_TEXT", xrecordDictionaryHandle);
            }
            void writeHeader(DRW_Header& header) override {
                header.addStr("$DWGCODEPAGE", "ANSI_1252", 3);
            }
            void writeEntities() override {
                wrote = writer.writeText(&text)
                    && writer.writeMText(&mtext)
                    && writer.writeLine(&line);
            }
            void writeBlocks() override {}
            void writeBlockRecords() override {}
            void writeLTypes() override {}
            void writeLayers() override {}
            void writeTextstyles() override {}
            void writeVports() override {}
            void writeDimstyles() override {}
            void writeAppId() override {}
            void writeObjects() override {
                if (!registeredXRecordDictionary)
                    return;
                DRW_Dictionary dictionary;
                dictionary.handle = xrecordDictionaryHandle;
                dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
                dictionary.cloning = 1;
                dictionary.hardOwner = 1;
                dictionary.m_entries.push_back(
                    {"LOCAL_TV_TU_XRECORD", xrecordHandle});
                wroteXRecordDictionary = writer.writeDictionary(&dictionary);
                if (!wroteXRecordDictionary)
                    return;
                DRW_XRecord record;
                record.handle = xrecordHandle;
                record.parentHandle = dictionary.handle;
                // Legacy XRECORD cannot safely quote a literal CIF prefix.
                record.m_dataEntries.emplace_back(1, UTF8STRING(
                    writer.getVersion() <= DRW::AC1018 ? "XRECORD A" : xrecordSource));
                record.m_dataEntries.emplace_back(
                    2, UTF8STRING(xrecordFollowingValue));
                xrecordRawReplayAdmitted =
                    record.canReplayDwgRawData(writer.getVersion());
                wroteXRecord = writer.writeXRecord(&record);
            }
            void writeViews() override {}
            void writeUCSs() override {}

            dx_data data;
            dwgRW& writer;
            DRW_Text text;
            DRW_MText mtext;
            DRW_Line line;
            std::uint32_t xrecordDictionaryHandle {0};
            std::uint32_t xrecordHandle {0};
            bool registeredXRecordDictionary {false};
            bool wroteXRecordDictionary {false};
            bool xrecordRawReplayAdmitted {false};
            bool wroteXRecord {false};
            bool wrote {false};
        } source(writer);
        const bool wrote = writer.write(&source, row.version, true)
            && source.wrote && source.wroteXRecordDictionary
            && source.wroteXRecord;
        t.expect(wrote,
                 "locally generated source DWG writes TEXT, MTEXT, LINE, and a rooted XRECORD");
        if (!wrote) {
            const auto skipped = writer.getWriteSkipCounters();
            std::cerr << "TV/TU source writer detail " << row.label
                      << ": registered=" << source.registeredXRecordDictionary
                      << " dictionary=" << source.wroteXRecordDictionary
                      << " rawAdmitted=" << source.xrecordRawReplayAdmitted
                      << " xrecord=" << source.wroteXRecord
                      << " entities=" << source.wrote
                      << " error=" << writer.getError()
                      << " skippedObjects=" << skipped.objectWrites << '\n';
        }
        if (!wrote)
            continue;

        dx_data imported;
        dx_iface importer;
        const bool readSource = importer.fileImport(sourcePath.string(),
                                                     &imported, false);
        std::string readText, readMText;
        std::string readXRecord;
        bool sourceXRecordRooted = false;
        if (imported.hasNamedObjectDictionary) {
            for (const DRW_Dictionary::Entry& entry :
                 imported.namedObjectDictionary.m_entries) {
                sourceXRecordRooted = sourceXRecordRooted
                    || (entry.m_name == xrecordDictionaryName
                        && entry.m_handle == source.xrecordDictionaryHandle);
            }
        }
        bool sourceXRecordOwned = false;
        for (const DRW_Dictionary& dictionary : imported.dictionaries) {
            if (dictionary.handle != source.xrecordDictionaryHandle
                || dictionary.parentHandle
                    != imported.namedObjectDictionary.handle)
                continue;
            for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
                sourceXRecordOwned = sourceXRecordOwned
                    || (entry.m_name == xrecordRootName
                        && entry.m_handle == source.xrecordHandle);
            }
        }
        if (imported.xRecords.size() == 1u
            && imported.xRecords.front().handle == source.xrecordHandle
            && imported.xRecords.front().parentHandle
                == source.xrecordDictionaryHandle
            && imported.xRecords.front().m_dataEntries.size() == 2u
            && imported.xRecords.front().m_dataEntries[0].code() == 1
            && imported.xRecords.front().m_dataEntries[0].type()
                == DRW_Variant::STRING
            && imported.xRecords.front().m_dataEntries[0].content.s != nullptr
            && imported.xRecords.front().m_dataEntries[1].code() == 2
            && imported.xRecords.front().m_dataEntries[1].type()
                == DRW_Variant::STRING
            && imported.xRecords.front().m_dataEntries[1].content.s != nullptr
            && *imported.xRecords.front().m_dataEntries[1].content.s
                == xrecordFollowingValue)
            readXRecord = *imported.xRecords.front().m_dataEntries[0].content.s;
        bool readLine = false;
        if (imported.mBlock != nullptr) {
            for (const DRW_Entity* entity : imported.mBlock->ent) {
                if (entity->eType == DRW::MTEXT) {
                    const auto* value = dynamic_cast<const DRW_MText*>(entity);
                    if (value != nullptr)
                        readMText = value->text;
                } else if (entity->eType == DRW::TEXT) {
                    const auto* value = dynamic_cast<const DRW_Text*>(entity);
                    if (value != nullptr)
                        readText = value->text;
                }
                if (const auto* value = dynamic_cast<const DRW_Line*>(entity))
                    readLine = value->basePoint.x == 34.0
                        && value->basePoint.y == 35.0
                        && value->basePoint.z == 36.0
                        && value->secPoint.x == 37.0
                        && value->secPoint.y == 38.0
                        && value->secPoint.z == 39.0;
            }
        }
        const bool readExpected = readSource && imported.mBlock != nullptr
            && imported.mBlock->ent.size() == 3
            && readText == row.expectedText
            && readMText == row.expectedMText && readLine
            && sourceXRecordRooted && sourceXRecordOwned
            && readXRecord == row.expectedXRecord;
        t.expect(readExpected,
                 "whole generated source DWG exposes version-specific TEXT/MTEXT/XRECORD values, rooted ownership, and following sentinels");
        if (!readExpected) {
            std::cerr << "TV/TU entity source detail " << row.label
                      << ": read=" << readSource
                      << " count=" << (imported.mBlock == nullptr
                             ? 0u : imported.mBlock->ent.size())
                      << " text=[" << readText << "] mtext=[" << readMText
                      << "] line=" << readLine
                      << " xrecord=[" << readXRecord << "] root="
                      << sourceXRecordRooted << " owner=" << sourceXRecordOwned
                      << " expectedText=[" << row.expectedText
                      << "] expectedMtext=[" << row.expectedMText
                      << "] expectedXRecord=[" << row.expectedXRecord << "]\n";
            continue;
        }

        // Isolate the already-read XRECORD owner graph for the writer route.
        // The generated whole DWG also contains unrelated opaque view frames,
        // so its original read receipt correctly does not qualify as a strict-
        // complete conversion input. This projection tests only the typed
        // value and its rooted dictionary→XRECORD graph.
        dx_data xrecordProjection;
        xrecordProjection.sourceFormat = dx_source_format::DWG;
        xrecordProjection.sourceVersion = row.version;
        xrecordProjection.hasNamedObjectDictionary = true;
        xrecordProjection.namedObjectDictionary = imported.namedObjectDictionary;
        xrecordProjection.namedObjectDictionary.m_entries.erase(
            std::remove_if(
                xrecordProjection.namedObjectDictionary.m_entries.begin(),
                xrecordProjection.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name != xrecordDictionaryName;
                }),
            xrecordProjection.namedObjectDictionary.m_entries.end());
        for (const DRW_Dictionary& dictionary : imported.dictionaries) {
            if (dictionary.handle == source.xrecordDictionaryHandle)
                xrecordProjection.dictionaries.push_back(dictionary);
        }
        for (const DRW_XRecord& record : imported.xRecords) {
            if (record.handle == source.xrecordHandle)
                xrecordProjection.xRecords.push_back(record);
        }

        dx_iface exporter;
        const bool exported = exporter.fileExport(
            targetPath.string(), DRW::AC1027, false, &imported, false, false,
            dx_dxfSourceTextPolicy::RequireValidSource,
            DRW::DxfTextWritePolicy::RequireLossless);
        t.expect(exported,
                 "generated DWG text entities export to strict AC1027 ASCII DXF");
        if (!exported)
            continue;

        verifyTvTuEntityTarget(t, row, targetPath, cleanup, xrecordProjection,
                               xrecordDictionaryName, xrecordRootName,
                               xrecordFollowingValue, readExpected, exported);
    }
}

void verifyTargetDxfControl(TestContext& t, const std::filesystem::path& path) {
    dx_data data; dx_iface reader;
    const bool read = reader.fileImport(path.string(), &data, false);
    bool text = false, line = false;
    for (const auto* entity : data.mBlock->ent) {
        const auto* value = dynamic_cast<const DRW_Text*>(entity);
        if (value != nullptr) text = value->text == "DWG \xF0\x9F\x98\x80 literal\\U+0041";
        const auto* geometry = dynamic_cast<const DRW_Line*>(entity);
        if (geometry != nullptr && entity->eType == DRW::LINE)
            line = geometry->basePoint.x == 34 && geometry->basePoint.y == 35 && geometry->basePoint.z == 36
                && geometry->secPoint.x == 37 && geometry->secPoint.y == 38 && geometry->secPoint.z == 39;
    }
    t.expect(read && text && line && data.mBlock->ent.size() == 2,
             "DWG-derived DXF retains exact supplementary/literal semantic text and a distinct following LINE");
    std::cout << "Target DXF witness: " << (t.failures == 0 ? "PASS" : "FAIL") << '\n';
}

void testMalformedUtf8(TestContext& t) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1015, false);
    codec.setCodePage("ANSI_936", false);

    t.expect(codec.fromUtf8(makeMalformedBytes({0xE4, 0x41})) == "?A",
             "truncated UTF-8 emits one replacement and preserves ASCII");
    t.expect(codec.fromUtf8(makeMalformedBytes({0xE4, 0xB8, 0x41}))
                 == "??A",
             "invalid continuation does not swallow the next character");
    t.expect(codec.fromUtf8(makeMalformedBytes({0xC0, 0xAF, 0x42}))
                 == "??B",
             "overlong UTF-8 is rejected byte-by-byte");
    t.expect(codec.fromUtf8(makeMalformedBytes({0xED, 0xA0, 0x80, 0x43}))
                 == "???C",
             "UTF-8 surrogate encoding is rejected byte-by-byte");
    t.expect(codec.fromUtf8(makeMalformedBytes({0xF4, 0x90, 0x80, 0x80,
                                                 0x44}))
                 == "????D",
             "out-of-range UTF-8 is rejected byte-by-byte");
}

void testReaderSourceState(TestContext& t) {
    std::vector<std::uint8_t> storage(64, 0);
    dwgReader21 reader(std::make_unique<dwgBuffer>(storage.data(), storage.size()),
                       nullptr);
    DwgCodePageTestAccess::setVersion(reader, DRW::AC1021);
    t.expect(DwgCodePageTestAccess::record(reader, 31, true, false),
             "AC1021 source codepage records successfully");
    t.expect(DwgCodePageTestAccess::hasField(reader)
                 && DwgCodePageTestAccess::recognized(reader)
                 && DwgCodePageTestAccess::sourceName(reader) == "ANSI_936"
                 && DwgCodePageTestAccess::sourceId(reader) == 31,
             "AC1021 preserves source id and canonical name");
    t.expect(DwgCodePageTestAccess::primaryCodePage(reader) == "UTF-16",
             "AC1021 keeps UTF-16 as primary codec");
    t.expect(DwgCodePageTestAccess::decodeByteText(
                 reader, makeMalformedBytes({0xD6, 0xD0})) == "中",
             "AC1021 decodes byte fields through secondary codec");

    t.expect(DwgCodePageTestAccess::record(reader, 999, true, false),
             "unknown source codepage is non-fatal");
    t.expect(DwgCodePageTestAccess::hasField(reader)
                 && !DwgCodePageTestAccess::recognized(reader)
                 && DwgCodePageTestAccess::sourceName(reader).empty()
                 && DwgCodePageTestAccess::sourceId(reader) == 999
                 && DwgCodePageTestAccess::primaryCodePage(reader) == "UTF-16",
             "unknown id retains diagnostics without changing UTF-16");
    t.expect(DwgCodePageTestAccess::decodeByteText(
                 reader, makeMalformedBytes({0xD6, 0xD0}))
                 == makeMalformedBytes({0xD6, 0xD0}),
             "unknown id clears the previous byte-codec claim");

    t.expect(DwgCodePageTestAccess::record(reader, 0, false, false),
             "absent source codepage is non-fatal");
    t.expect(!DwgCodePageTestAccess::hasField(reader)
                 && DwgCodePageTestAccess::sourceName(reader).empty(),
             "absent source codepage has no claim");

    dwgReader18 legacy(std::make_unique<dwgBuffer>(storage.data(), storage.size()),
                       nullptr);
    DwgCodePageTestAccess::setVersion(legacy, DRW::AC1018);
    t.expect(DwgCodePageTestAccess::record(legacy, 39, true, true),
             "AC1018 source codepage records successfully");
    t.expect(DwgCodePageTestAccess::primaryCodePage(legacy) == "ANSI_936"
                 && DwgCodePageTestAccess::decodeByteText(
                        legacy, makeMalformedBytes({0xD6, 0xD0})) == "中",
             "AC1018 uses CP936 as primary byte codec");
    t.expect(DwgCodePageTestAccess::record(legacy, 999, true, true),
             "AC1018 unknown source codepage is non-fatal");
    t.expect(DwgCodePageTestAccess::primaryCodePage(legacy) == "ANSI_1252"
                 && DwgCodePageTestAccess::decodeByteText(
                        legacy, makeMalformedBytes({0xD6, 0xD0}))
                        == makeMalformedBytes({0xD6, 0xD0}),
             "AC1018 unknown id restores conservative byte decoding");

    dwgReader15 r15(std::make_unique<dwgBuffer>(storage.data(), storage.size()),
                    nullptr);
    DwgCodePageTestAccess::setVersion(r15, DRW::AC1015);
    t.expect(DwgCodePageTestAccess::record(r15, 31, true, true)
                 && DwgCodePageTestAccess::primaryCodePage(r15) == "ANSI_936"
                 && DwgCodePageTestAccess::sourceName(r15) == "ANSI_936",
             "AC1015 uses the shared CP936 source-state route");
    t.expect(DwgCodePageTestAccess::record(r15, 0, false, true)
                 && !DwgCodePageTestAccess::recognized(r15)
                 && DwgCodePageTestAccess::primaryCodePage(r15) == "ANSI_1252",
             "AC1015 absent codepage resets to the conservative default");

    auto put16 = [](std::vector<std::uint8_t>& bytes, std::size_t offset,
                    std::uint16_t value) {
        bytes[offset] = static_cast<std::uint8_t>(value & 0xffu);
        bytes[offset + 1] = static_cast<std::uint8_t>(value >> 8u);
    };
    auto put32 = [](std::vector<std::uint8_t>& bytes, std::size_t offset,
                    std::uint32_t value) {
        for (unsigned shift = 0; shift < 32; shift += 8)
            bytes[offset + shift / 8] =
                static_cast<std::uint8_t>((value >> shift) & 0xffu);
    };
    auto checkPreR13CodePage = [&](const char* magic,
                                   bool expectSourceClaim) {
        std::vector<std::uint8_t> preR13(0x600, 0);
        for (std::size_t i = 0; i < 6; ++i)
            preR13[i] = static_cast<std::uint8_t>(magic[i]);
        put16(preR13, 0x11, 130);
        put32(preR13, 0x14, 0x500);
        put32(preR13, 0x18, 0x500);
        put16(preR13, 0x3f9, 31);
        dwgReaderR11 preReader(
            std::make_unique<dwgBuffer>(preR13.data(), preR13.size()), nullptr);
        const bool metadataOk = preReader.readMetaData();
        const bool headerOk = metadataOk && preReader.readFileHeader();
        t.expect(headerOk
                     && DwgCodePageTestAccess::recognized(preReader)
                            == expectSourceClaim,
                 expectSourceClaim
                     ? "AC1009 publishes its validated fixed codepage"
                     : "pre-R10 fixed-header codepage remains non-promoting");
        if (headerOk && expectSourceClaim)
            t.expect(DwgCodePageTestAccess::sourceName(preReader) == "ANSI_936",
                     "AC1009 fixed codepage resolves through the shared table");
    };
    checkPreR13CodePage("AC1009", true);
    checkPreR13CodePage("AC1003", false);
}

void testDxfWriters(TestContext& t) {
    std::ostringstream ascii;
    dxfWriterAscii asciiWriter(&ascii);
    asciiWriter.setCodePage("ANSI_936");
    t.expect(asciiWriter.writeUtf8String(1, "中文A"),
             "ASCII writer encodes CP936 text");
    t.expect(ascii.str().find(makeMalformedBytes({0xD6, 0xD0, 0xCE, 0xC4,
                                                   0x41})) != std::string::npos,
             "ASCII writer emits exact CP936 bytes");
    t.expect(!asciiWriter.writeUtf8String(1, std::string("A\0B", 3))
                 && asciiWriter.hasWriteError(),
             "ASCII writer rejects embedded NUL");

    std::ostringstream binary(std::ios::binary);
    dxfWriterBinary binaryWriter(&binary);
    binaryWriter.setCodePage("ANSI_936");
    t.expect(binaryWriter.writeUtf8String(1, "中文A"),
             "binary writer encodes CP936 text");
    t.expect(binary.str().find(makeMalformedBytes({0xD6, 0xD0, 0xCE, 0xC4,
                                                    0x41, 0x00}))
                 != std::string::npos,
             "binary writer emits exact CP936 bytes and terminator");
    t.expect(!binaryWriter.writeUtf8String(1, std::string("A\0B", 3))
                 && binaryWriter.hasWriteError(),
             "binary writer rejects embedded NUL");

    DRW_Header header;
    header.addStr("$DWGCODEPAGE", "ANSI_1252", 3);
    header.addStr("$DWGCODEPAGE", "ANSI_936", 3);
    t.expect(headerString(header, "$DWGCODEPAGE") == "ANSI_936",
             "duplicate DWG codepage header is replaced deterministically");
}

bool writeCodepageMLineSeed(const std::filesystem::path& path) {
    std::ofstream output(path, std::ios::binary);
    if (!output)
        return false;

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1018, true);
    codec.setCodePage("ANSI_936", false);
    const std::string encodedStyle = codec.fromUtf8("中文线型");
    if (encodedStyle.empty())
        return false;

    dxfWriterAscii writer(&output);
    writer.setVersion("AC1018", true);
    writer.writeString(0, "SECTION");
    writer.writeString(2, "HEADER");
    writer.writeString(9, "$ACADVER");
    writer.writeString(1, "AC1018");
    writer.writeString(9, "$DWGCODEPAGE");
    writer.writeString(3, "ANSI_936");
    writer.writeString(9, "$CMLSTYLE");
    writer.writeString(2, encodedStyle);
    writer.writeString(0, "ENDSEC");
    writer.writeString(0, "SECTION");
    writer.writeString(2, "TABLES");
    writer.writeString(0, "TABLE");
    writer.writeString(2, "BLOCK_RECORD");
    writer.writeString(5, "20");
    writer.writeString(330, "0");
    writer.writeString(100, "AcDbSymbolTable");
    writer.writeInt16(70, 2);
    for (const auto& record : std::array<std::pair<const char*, const char*>, 2>{{
             {"1F", "*Model_Space"}, {"1E", "*Paper_Space"}}}) {
        writer.writeString(0, "BLOCK_RECORD");
        writer.writeString(5, record.first);
        writer.writeString(330, "20");
        writer.writeString(100, "AcDbSymbolTableRecord");
        writer.writeString(100, "AcDbBlockTableRecord");
        writer.writeString(2, record.second);
        writer.writeInt16(70, 0);
    }
    writer.writeString(0, "ENDTAB");
    writer.writeString(0, "ENDSEC");
    writer.writeString(0, "SECTION");
    writer.writeString(2, "ENTITIES");
    writer.writeString(0, "MLINE");
    writer.writeString(5, "40");
    writer.writeString(330, "1F");
    writer.writeString(100, "AcDbEntity");
    writer.writeString(8, "0");
    writer.writeString(100, "AcDbMline");
    writer.writeString(2, encodedStyle);
    writer.writeString(340, "1C");
    writer.writeDouble(40, 1.0);
    writer.writeInt16(70, 1);
    writer.writeInt16(71, 1);
    writer.writeInt16(72, 0);
    writer.writeInt16(73, 1);
    writer.writeDouble(10, 10.0);
    writer.writeDouble(20, 11.0);
    writer.writeDouble(30, 0.0);
    writer.writeString(0, "ENDSEC");
    writer.writeString(0, "SECTION");
    writer.writeString(2, "OBJECTS");
    writer.writeString(0, "DICTIONARY");
    writer.writeString(5, "C");
    writer.writeString(330, "0");
    writer.writeString(100, "AcDbDictionary");
    writer.writeInt16(280, 1);
    writer.writeInt16(281, 1);
    writer.writeString(3, "ACAD_MLINESTYLE");
    writer.writeString(350, "A");
    writer.writeString(0, "DICTIONARY");
    writer.writeString(5, "A");
    writer.writeString(330, "C");
    writer.writeString(100, "AcDbDictionary");
    writer.writeInt16(280, 1);
    writer.writeInt16(281, 1);
    writer.writeString(3, encodedStyle);
    writer.writeString(350, "1C");
    writer.writeString(0, "MLINESTYLE");
    writer.writeString(5, "1C");
    writer.writeString(330, "A");
    writer.writeString(100, "AcDbMlineStyle");
    writer.writeString(2, encodedStyle);
    writer.writeInt16(70, 0);
    writer.writeString(3, "generated codepage MLINESTYLE");
    writer.writeInt16(62, 256);
    writer.writeDouble(51, 0.0);
    writer.writeDouble(52, 0.0);
    writer.writeInt16(71, 1);
    writer.writeDouble(49, 0.5);
    writer.writeInt16(62, 0);
    writer.writeString(6, "CONTINUOUS");
    writer.writeString(0, "ENDSEC");
    writer.writeString(0, "EOF");
    return !writer.hasWriteError() && output.good();
}

void testDxfModelRoundTrip(TestContext& t) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch()
                       .count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / (std::string("libdxfrw-gbk-roundtrip-")
               + std::to_string(stamp) + (binary ? "-bin" : "-ascii")
               + ".dxf");
        std::error_code ec;
        std::filesystem::remove(path, ec);

        const std::filesystem::path seedPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-gbk-mline-seed-" + std::to_string(stamp) + ".dxf");
        struct SeedCleanup {
            std::filesystem::path path;
            ~SeedCleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } seedCleanup{seedPath};
        dx_data source;
        dx_iface seedReader;
        if (!writeCodepageMLineSeed(seedPath)
            || !seedReader.fileImport(seedPath.string(), &source, false)) {
            t.expect(false, "generated rooted CP936 MLINESTYLE imports");
            std::filesystem::remove(path, ec);
            continue;
        }
        t.expect(source.hasSingleSuccessfulNamedResourceImport()
                     && source.mLineStyles.size() == 1u
                     && source.mLineStyles.front().name == "中文线型",
                 "generated MLINESTYLE source has a valid rooted CP936 identity");
        DRW_Layer layer;
        layer.name = "中文层";
        source.layers.push_back(layer);
        DRW_AppId appId;
        appId.name = "GBKAPP";
        source.appIds.push_back(appId);
        auto* text = new DRW_Text();
        text->layer = layer.name;
        text->basePoint = DRW_Coord(1.0, 2.0, 0.0);
        text->height = 1.0;
        text->text = "中文A";
        text->style = "中文样式";
        text->colorName = "中文色";
        text->extData.push_back(std::make_shared<DRW_Variant>(
            1001, std::string("GBKAPP")));
        text->extData.push_back(std::make_shared<DRW_Variant>(
            1000, std::string("附加")));
        text->extData.push_back(std::make_shared<DRW_Variant>(
            1004, std::vector<std::uint8_t>{0xDE, 0xAD, 0xBE, 0xEF}));
        source.mBlock->ent.push_back(text);
        auto* dimension = new DRW_DimLinear();
        // Regression for issue #78: callers used the public entity enum in
        // the code-70 field.  The writer must derive the subtype from the
        // concrete DRW_DimLinear object instead of emitting that enum's low
        // nibble as a diametric dimension.
        dimension->type = DRW::DIMENSION;
        dimension->layer = layer.name;
        dimension->setDefPoint(DRW_Coord(2.0, 3.0, 0.0));
        dimension->setTextPoint(DRW_Coord(4.0, 5.0, 0.0));
        dimension->setText("中文尺寸");
        // The writer side is asserted below.  The matching reader assertion
        // remains evidence-gated with the frozen drw_entities.cpp contract.
        const std::string dimensionBlockName = "中文块";
        dimension->setName(dimensionBlockName);
        source.mBlock->ent.push_back(dimension);

        auto* mline = dynamic_cast<DRW_MLine*>(source.mBlock->ent.front());
        t.expect(mline != nullptr,
                 "generated rooted CP936 source retains its MLINE entity");
        if (mline == nullptr) {
            std::filesystem::remove(path, ec);
            continue;
        }
        mline->layer = layer.name;
        mline->scale = 1.0;
        mline->justification = 0;
        mline->basePoint = DRW_Coord(10.0, 11.0, 0.0);
        mline->extPoint = DRW_Coord(0.0, 0.0, 1.0);
        mline->openClosed = 1;
        mline->numLines = 1;
        mline->numVerts = 1;
        mline->styleName = "中文线型";
        mline->vertlist.clear();
        DRW_MLineVertex mlineVertex;
        mlineVertex.position = DRW_Coord(12.0, 13.0, 0.0);
        mlineVertex.vertexDir = DRW_Coord(1.0, 0.0, 0.0);
        mlineVertex.miterDir = DRW_Coord(0.0, 1.0, 0.0);
        mlineVertex.segParms = {{0.5}};
        mlineVertex.areaFillParms = {{0.25}};
        mline->vertlist.push_back(mlineVertex);

        auto* hatch = new DRW_Hatch();
        hatch->layer = layer.name;
        hatch->name = "中文图案";
        hatch->solid = 1;
        auto hatchLoop = std::make_shared<DRW_HatchLoop>(2);
        auto hatchBoundary = std::make_shared<DRW_LWPolyline>();
        hatchBoundary->flags = 1;
        hatchBoundary->addVertex(DRW_Vertex2D(6.0, 7.0, 0.0));
        hatchBoundary->addVertex(DRW_Vertex2D(8.0, 7.0, 0.0));
        hatchBoundary->addVertex(DRW_Vertex2D(8.0, 9.0, 0.0));
        hatchBoundary->addVertex(DRW_Vertex2D(6.0, 9.0, 0.0));
        hatchLoop->objlist.push_back(hatchBoundary);
        hatchLoop->update();
        hatch->appendLoop(hatchLoop);
        source.mBlock->ent.push_back(hatch);

        PreparedDxInterface exporter;
        exporter.attach(&source);
        const bool writeOk = exporter.fileExport(path.string(), DRW::AC1018,
                                                  binary, &source, false);
        t.expect(writeOk, binary ? "binary CP936 model export succeeds"
                                 : "ASCII CP936 model export succeeds");
        if (!writeOk) {
            std::filesystem::remove(path, ec);
            continue;
        }

        std::ifstream raw(path, std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(raw)),
                                std::istreambuf_iterator<char>());
        const std::string cp936 = makeMalformedBytes({0xD6, 0xD0, 0xCE, 0xC4});
        t.expect(bytes.find(cp936) != std::string::npos,
                 binary ? "binary output contains CP936 bytes"
                        : "ASCII output contains CP936 bytes");
        DRW_TextCodec outputCodec;
        outputCodec.setCodePage("ANSI_936", false);
        const std::string encodedDimensionBlockName =
            outputCodec.fromUtf8(dimensionBlockName);
        t.expect(bytes.find(encodedDimensionBlockName) != std::string::npos,
                 binary ? "binary output encodes dimension block name as CP936"
                        : "ASCII output encodes dimension block name as CP936");
        t.expect(bytes.find(dimensionBlockName) == std::string::npos,
                 binary ? "binary output does not leave dimension block name as UTF-8"
                        : "ASCII output does not leave dimension block name as UTF-8");
        t.expect(bytes.find("\xE4\xB8\xAD\xE6\x96\x87") == std::string::npos,
                 binary ? "binary output does not label text as UTF-8"
                        : "ASCII output does not label text as UTF-8");
        const bool validStructure = binary ? validateBinaryDxfStructure(bytes)
                                           : validateAsciiDxfStructure(bytes);
        t.expect(validStructure,
                 binary ? "binary output has valid DXF framing"
                        : "ASCII output has valid group-code framing");

        dx_data imported;
        PreparedDxInterface importer;
        importer.attach(&imported);
        const bool readOk = importer.fileImport(path.string(), &imported, false);
        t.expect(readOk, binary ? "binary CP936 model import succeeds"
                                : "ASCII CP936 model import succeeds");
        const std::string codePage = headerString(imported.headerC, "$DWGCODEPAGE");
        t.expect(codePage == "ANSI_936",
                 binary ? "binary round-trip preserves ANSI_936 header"
                        : "ASCII round-trip preserves ANSI_936 header");
        bool foundLayer = false;
        for (const DRW_Layer& candidate : imported.layers)
            foundLayer = foundLayer || candidate.name == layer.name;
        t.expect(foundLayer,
                 binary ? "binary round-trip preserves CP936 layer"
                        : "ASCII round-trip preserves CP936 layer");
        bool foundText = false;
        bool foundDimension = false;
        bool foundHatch = false;
        bool foundColorName = false;
        bool foundEedText = false;
        bool foundEedBinary = false;
        if (imported.mBlock != nullptr) {
            for (const DRW_Entity* entity : imported.mBlock->ent) {
                if (entity != nullptr && entity->eType == DRW::TEXT) {
                    const auto* value = static_cast<const DRW_Text*>(entity);
                    foundText = value->text == "中文A";
                    foundText = foundText && value->style == "中文样式";
                    foundColorName = value->colorName == "中文色";
                    for (const auto& ext : value->extData) {
                        if (ext == nullptr)
                            continue;
                        if (ext->code() == 1000
                            && ext->type() == DRW_Variant::STRING)
                            foundEedText = std::string(ext->c_str()) == "附加";
                        if (ext->code() == 1004
                            && ext->type() == DRW_Variant::STRING)
                            foundEedBinary = std::string(ext->c_str())
                                             == "DEADBEEF";
                    }
                }
                if (entity != nullptr && entity->eType == DRW::DIMLINEAR) {
                    const auto* value =
                        static_cast<const DRW_DimLinear*>(entity);
                    foundDimension = value->getText() == "中文尺寸";
                    foundDimension = foundDimension
                        && const_cast<DRW_DimLinear*>(value)->getName()
                               == dimensionBlockName;
                }
                if (entity != nullptr && entity->eType == DRW::HATCH) {
                    const auto* value = static_cast<const DRW_Hatch*>(entity);
                    foundHatch = value->name == "中文图案";
                }
            }
        }
        t.expect(foundText,
                 binary ? "binary round-trip preserves CP936 text"
                        : "ASCII round-trip preserves CP936 text");
        t.expect(foundColorName,
                 binary ? "binary round-trip preserves CP936 color name"
                        : "ASCII round-trip preserves CP936 color name");
        t.expect(foundDimension,
                 binary ? "binary round-trip preserves CP936 dimension text"
                        : "ASCII round-trip preserves CP936 dimension text");
        t.expect(foundHatch,
                 binary ? "binary round-trip preserves CP936 hatch name"
                        : "ASCII round-trip preserves CP936 hatch name");
        t.expect(importer.mlineStyleName == "中文线型",
                 binary ? "binary round-trip preserves CP936 MLINE style name"
                        : "ASCII round-trip preserves CP936 MLINE style name");
        t.expect(foundEedText,
                 binary ? "binary round-trip preserves CP936 EED text"
                        : "ASCII round-trip preserves CP936 EED text");
        t.expect(foundEedBinary,
                 binary ? "binary round-trip preserves 1004 bytes"
                        : "ASCII round-trip preserves 1004 bytes");
        std::filesystem::remove(path, ec);
    }
}

void testDimensionAdapterCopyPreservesSubtype(TestContext& t) {
    dx_data data;
    PreparedDxInterface interface_;
    interface_.attach(&data);

    DRW_DimAligned aligned;
    DRW_DimLinear linear;
    DRW_DimRadial radial;
    DRW_DimDiametric diametric;
    DRW_DimAngular angular;
    DRW_DimAngular3p angular3p;
    DRW_DimOrdinate ordinate;
    interface_.addDimAlign(&aligned);
    interface_.addDimLinear(&linear);
    interface_.addDimRadial(&radial);
    interface_.addDimDiametric(&diametric);
    interface_.addDimAngular(&angular);
    interface_.addDimAngular3P(&angular3p);
    interface_.addDimOrdinate(&ordinate);

    const std::array<DRW::ETYPE, 7> expected {{
        DRW::DIMALIGNED, DRW::DIMLINEAR, DRW::DIMRADIAL,
        DRW::DIMDIAMETRIC, DRW::DIMANGULAR, DRW::DIMANGULAR3P,
        DRW::DIMORDINATE}};
    bool preserved = data.mBlock != nullptr
                     && data.mBlock->ent.size() == expected.size();
    if (preserved) {
        std::size_t index = 0;
        for (const DRW_Entity* entity : data.mBlock->ent) {
            preserved = entity != nullptr && entity->eType == expected[index];
            if (!preserved)
                break;
            ++index;
        }
    }
    t.expect(preserved,
             "dx_iface dimension callbacks preserve concrete subtypes");
}

void testPublicDwgCodePageSnapshot(TestContext& t) {
#ifdef LIBDXFRW_DWG_FIXTURE_DIR
    const std::filesystem::path source =
        std::filesystem::path(LIBDXFRW_DWG_FIXTURE_DIR)
        / "ordinary_enc_AC1021.dwg";
#else
    const std::filesystem::path source =
        std::filesystem::path("tests/fixtures/dwg")
        / "ordinary_enc_AC1021.dwg";
#endif
    dx_data data;
    PreparedDxInterface interface_;
    interface_.attach(&data);
    dwgRW reader(source.string().c_str());
    t.expect(reader.read(&interface_, false),
             "public DWG reader accepts the eligible AC1021 fixture");
    t.expect(!data.headerC.hasDxfCodePageDeclaration(),
             "DWG HEADER does not fabricate a physical DXF declaration");
    t.expect(reader.getCodePage() == "ANSI_1252",
             "public dwgRW getter exposes the source code page after success");
    t.expect(reader.hasSourceCodePageField()
                 && reader.hasRecognizedSourceCodePage()
                 && reader.getSourceCodePageId() == 30,
             "public DWG codepage snapshot exposes recognized envelope identity");

    dwgRW unsupported("unused-unknown-codepage.dwg");
    t.expect(DwgCodePageTestAccess::capturePublicSnapshot(
                 unsupported, 999, true, true)
                 && unsupported.hasSourceCodePageField()
                 && !unsupported.hasRecognizedSourceCodePage()
                 && unsupported.getSourceCodePageId() == 999
                 && unsupported.getCodePage().empty(),
             "public DWG codepage snapshot distinguishes unsupported raw id from absence");
    t.expect(DwgCodePageTestAccess::capturePublicSnapshot(
                 unsupported, 0, false, true)
                 && !unsupported.hasSourceCodePageField()
                 && !unsupported.hasRecognizedSourceCodePage()
                 && unsupported.getSourceCodePageId() == 0
                 && unsupported.getCodePage().empty(),
             "public DWG codepage snapshot distinguishes an absent field");

    const std::array<std::uint8_t, 6> invalidDwg {{
        'A', 'C', '1', '0', '2', '7'}};
    t.expect(!reader.readBuffer(invalidDwg.data(), invalidDwg.size(),
                                &interface_, false)
                 && reader.getCodePage().empty()
                 && !reader.hasSourceCodePageField()
                 && !reader.hasRecognizedSourceCodePage()
                 && reader.getSourceCodePageId() == 0,
             "failed public DWG read clears the prior source code page");

    dx_data legacyData;
    PreparedDxInterface legacyInterface;
    legacyInterface.attach(&legacyData);
    dwgR legacy(source.string().c_str());
    t.expect(legacy.read(&legacyInterface, false),
             "deprecated dwgR wrapper accepts the eligible fixture");
    t.expect(legacy.getCodePage() == "ANSI_1252",
             "deprecated dwgR wrapper forwards source code page");
    t.expect(legacy.hasSourceCodePageField()
                 && legacy.hasRecognizedSourceCodePage()
                 && legacy.getSourceCodePageId() == 30,
             "deprecated dwgR wrapper forwards source codepage identity");
}

} // namespace

void testStandardDwgPayloadProfilesAndAllocation(TestContext& t) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    dwgBufferW value;
    value.putRawShort16(1);
    value.putRawShort16(2);
    value.putRawChar8(0);
    value.putRawChar8(0xD6u);
    value.putRawChar8(0xD0u);
    const auto bytes = xrecord_test::frameWithData(DRW::AC1018, value.data());
    const auto setup = [](dx_data& data, dx_iface& iface, std::uint64_t generation,
                          std::uint16_t codePage) {
        iface.cData = &data;
        data.sourceFormat = dx_source_format::DWG;
        data.sourceVersion = DRW::AC1018;
        data.importGeneration = generation;
        data.dwgReadOutcome = {};
        data.dwgReadOutcome.attempted = true;
        data.dwgReadOutcome.sourceVersion = DRW::AC1018;
        data.dwgReadOutcome.sourceCodePageId = codePage;
        data.dwgReadOutcome.sourceCodePageFieldPresent = true;
        data.dwgReadOutcome.sourceCodePageRecognized = true;
    };
    const auto rawFrame = [&bytes]() {
        DRW_UnsupportedObject raw;
        raw.m_objectType = 79;
        raw.m_version = DRW::AC1018;
        raw.m_handle = 0xA620u;
        raw.m_objectOffset = 100u;
        raw.m_rawBytes = bytes;
        raw.m_objectSize = static_cast<std::uint32_t>(bytes.size());
        return raw; // legacy common-link projections intentionally Unknown
    };
    const auto retainTyped = [&bytes](dx_iface& iface, std::uint16_t codePage) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1018, false);
        codec.setCodePage(dwgCodePageName(codePage), false);
        codec.setByteCodePage(dwgCodePageName(codePage));
        dwgBuffer body(bytes.data(), bytes.size(), &codec);
        xrecord_test::CodecProbe parsed;
        if (!parsed.parseDwg(DRW::AC1018, &body) || !body.isGood())
            return false;
        iface.addXRecord(parsed);
        return true;
    };
    const auto retainSource = [&rawFrame](dx_iface& iface) {
        iface.addUnsupportedObject(rawFrame());
        DRW_DwgFramePublication receipt;
        receipt.m_version = DRW::AC1018;
        receipt.m_handle = 0xA620u;
        receipt.m_sourceOffset = 100u;
        receipt.m_sourceMapOrdinal = 7u;
        receipt.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
        receipt.m_hasSourceLocation = true;
        receipt.m_encodedType = receipt.m_resolvedType = 79;
        receipt.m_xDictFlag = 1u;
        receipt.m_carrier = DRW_DwgFramePublication::Carrier::TypedAndRaw;
        iface.addDwgFramePublication(receipt);
        Access::finish(iface);
    };
    dx_data reused;
    dx_iface reader;
    setup(reused, reader, 1u, 30u);
    t.expect(retainTyped(reader, 30u), "CP1252 source XRECORD parses");
    retainSource(reader);
    reused.dwgReadOutcome.sourceCodePageId = 31u; // latest envelope is not the saved source
    Access::validate(reader);
    t.expect(!reused.hasStandardDwgObjectPayloadFailure()
                 && Access::matched(reused, 1u, 0xA620u, 30u)
                 && *reused.xRecords.front().m_values.front().content.s == "\xC3\x96\xC3\x90",
             "saved CP1252 profile survives a changed latest envelope");
    std::size_t currentModelFailures = 0u;
    bool currentModelCompleted = false;
    for (std::size_t failAt = 1u; failAt <= 32u; ++failAt) {
        standardPayloadAllocations = 0u;
        standardPayloadFailAt = failAt;
        const bool unchanged = Access::unchanged(reader);
        standardPayloadFailAt = 0u;
        if (standardPayloadAllocations < failAt) {
            currentModelCompleted = unchanged;
            break;
        }
        ++currentModelFailures;
        t.expect(!unchanged && !reused.hasStandardDwgObjectPayloadFailure()
                     && Access::unchanged(reader),
                 "current-model index allocation failure refuses without poisoning same-model retry");
    }
    t.expect(currentModelCompleted && currentModelFailures != 0u,
             "current-model allocation sweep reaches unchanged source admission");
    std::cout << "Standard DWG current-model allocation positions refused=" << currentModelFailures << '\n';
    setup(reused, reader, 2u, 31u);
    t.expect(retainTyped(reader, 31u), "CP936 source XRECORD parses");
    retainSource(reader);
    Access::validate(reader, 1u);
    t.expect(!reused.hasStandardDwgObjectCaptureFailure()
                 && !reused.hasStandardDwgObjectPayloadFailure()
                 && Access::matched(reused, 1u, 0xA620u, 30u)
                 && Access::matched(reused, 2u, 0xA620u, 31u)
                 && *reused.xRecords.back().m_values.front().content.s == "\xE4\xB8\xAD"
                 && reused.dwgReadOutcome.standardObjectTypedPayloadsMatched == 1u
                 && reused.dwgReadOutcome.opaqueFramesRetainedByAdapter == 0u,
             "same bytes and handle use distinct import generations and immutable CP1252/CP936 profiles");
    t.expect(!Access::unchanged(reader),
             "duplicate source handles across imports cannot qualify one output namespace");
    bool completed = false;
    std::size_t injected = 0u;
    for (std::size_t failAt = 1u; failAt <= 512u; ++failAt) {
        dx_data data;
        dx_iface iface;
        setup(data, iface, 1u, 31u);
        if (!retainTyped(iface, 31u)) {
            t.expect(false, "allocation control source parses before injection");
            break;
        }
        retainSource(iface);
        standardPayloadAllocations = 0u;
        standardPayloadFailAt = failAt;
        Access::validate(iface);
        standardPayloadFailAt = 0u;
        if (standardPayloadAllocations < failAt) {
            completed = !data.hasStandardDwgObjectPayloadFailure()
                && data.dwgReadOutcome.standardObjectTypedPayloadsMatched == 1u;
            break;
        }
        ++injected;
        t.expect(data.hasStandardDwgObjectPayloadFailure()
                     && data.dwgReadOutcome.standardObjectPayloadValidationFailed
                     && data.dwgReadOutcome.standardObjectTypedPayloadsMatched == 0u
                     && data.dwgReadOutcome.opaqueFramesRetainedByAdapter == 0u,
                 "each injected validation allocation failure refuses without publishing completeness");
    }
    t.expect(completed && injected != 0u,
             "allocation sweep reaches a complete fresh-data retry after all failing positions");
    dx_data failedCapture;
    dx_iface capture;
    setup(failedCapture, capture, 1u, 30u);
    const auto raw = rawFrame();
    failImportObservationAllocations = true;
    capture.addUnsupportedObject(raw);
    failImportObservationAllocations = false;
    t.expect(failedCapture.hasStandardDwgObjectCaptureFailure(),
             "forced source-copy allocation failure stays in its distinct capture lane");
    std::cout << "Standard DWG payload allocation positions refused=" << injected << '\n';
    DRW_RawDxfSection rawSection;
    rawSection.m_name = "ACDSDATA";
    rawSection.m_version = DRW::AC1027;
    rawSection.m_groups.emplace_back(0, "ACDSRECORD");
    rawSection.m_groups.emplace_back(310, std::string(256u, 'A'));
    rawSection.m_rawValues = {"ACDSRECORD", std::string(256u, 'A')};
    rawSection.m_hasRawValues = true;
    bool sectionCompleted = false;
    std::size_t sectionFailures = 0u;
    for (std::size_t failAt = 1u; failAt <= 256u; ++failAt) {
        dx_data sectionData;
        dx_iface sectionReader;
        sectionReader.cData = &sectionData;
        sectionData.sourceFormat = dx_source_format::DXF;
        sectionData.dxfReadOutcome.attempted = true;
        sectionData.importGeneration = 1u;
        standardPayloadAllocations = 0u;
        standardPayloadFailAt = failAt;
        sectionReader.addRawDxfSection(rawSection);
        standardPayloadFailAt = 0u;
        if (standardPayloadAllocations < failAt) {
            sectionCompleted = !sectionData.rawDxfSectionCaptureFailed
                && sectionData.rawDxfSections.size() == 1u
                && sectionData.hasUnchangedAcdsRawDxfSections();
            break;
        }
        ++sectionFailures;
        t.expect(sectionData.rawDxfSectionCaptureFailed && sectionData.rawDxfSections.empty()
                     && sectionData.rawDxfSectionRetainedRecords == 0u
                     && sectionData.rawDxfSectionRetainedGroups == 0u
                     && sectionData.rawDxfSectionRetainedBytes == 0u
                     && !sectionData.hasUnchangedAcdsRawDxfSections()
                     && Access::acdsBaselines(sectionData) == 0u,
                 "ACDS baseline/public-copy allocation failure leaves neither a partial carrier nor an orphan baseline");
    }
    t.expect(sectionCompleted && sectionFailures != 0u,
             "ACDS baseline allocation sweep reaches complete fresh-data capture");
    std::cout << "ACDS raw baseline allocation positions refused=" << sectionFailures << '\n';
}

// API-authored scratch input only. The structure-finalization override keeps
// this an isolated codec/adapter fault control, not native CAD qualification.
class StandardOutputAllocationAuthor final : public dx_iface {
public:
    explicit StandardOutputAllocationAuthor(dwgRW& writer) : writer_(writer) {
        cData = &data_; currentBlock = data_.mBlock;
    }
    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {
        registered_ = writer_.registerDwgGroupDictionaryEntry("ALLOC_GROUP", 0xA700u)
            && writer_.registerDwgNamedObjectDictionaryEntry("ALLOC_XRECORD", 0xA701u);
    }
    void writeEntities() override {
        DRW_Line line;
        line.handle = 0xA710u;
        line.secPoint = {1.0, 2.0, 3.0};
        wroteLine_ = writer_.writeLine(&line);
    }
    void writeObjects() override {
        DRW_Group group;
        group.handle = 0xA700u;
        group.parentHandle = DRW::DwgAcadGroupDictionaryHandle;
        group.name = "ALLOC_GROUP";
        group.m_description = "allocation group";
        group.m_entityHandles = {0xA710u};
        DRW_XRecord record;
        record.handle = 0xA701u;
        record.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        record.m_dataEntries = {{1, std::string("allocation value")},
            {330, std::uint64_t(group.handle)}, {310, std::vector<std::uint8_t>{0x13u, 0xA5u}}};
        (void)record.addExtData(std::make_unique<DRW_Variant>(1001, std::string("ACAD")));
        auto layer = std::make_unique<DRW_Variant>(1003, std::string("0"));
        layer->setLayerRefName("0");
        (void)record.addExtData(std::move(layer));
        wroteObjects_ = writer_.writeGroup(&group) && writer_.writeXRecord(&record);
    }
    bool finalizeDwgWrite() override { return registered_ && wroteLine_ && wroteObjects_; }
    bool finalizeDwgWriteStructure() override { return true; }
private:
    dwgRW& writer_;
    dx_data data_;
    bool registered_{false}, wroteLine_{false}, wroteObjects_{false};
};

class StandardOutputAllocationExporter final : public dx_iface {
public:
    StandardOutputAllocationState state;
    void writeHeader(DRW_Header& header) override {
        dx_iface::writeHeader(header);
        using Phase = StandardOutputAllocationState::Phase;
        if (state.phase == Phase::Inspection)
            DxIfaceStandardDwgCaptureTestAccess::wrapInspector(*dxfW, state);
        else if (state.phase == Phase::TableInspection)
            DxIfaceStandardDwgCaptureTestAccess::wrapTableInspector(*dxfW, state);
        else if (state.phase == Phase::GroupPlan)
            (void)DxIfaceStandardDwgCaptureTestAccess::planGroups(*dxfW, state);
    }
    void writeLayers() override {
        if (state.phase == StandardOutputAllocationState::Phase::LayerRows) {
            StandardOutputAllocationScope inject(state);
            dx_iface::writeLayers();
        } else dx_iface::writeLayers();
    }
    void writeAppId() override {
        if (state.phase == StandardOutputAllocationState::Phase::AppIdRows) {
            StandardOutputAllocationScope inject(state);
            dx_iface::writeAppId();
        } else dx_iface::writeAppId();
    }
    bool finalizeDxfWrite() override {
        if (state.phase == StandardOutputAllocationState::Phase::Finalization) {
            StandardOutputAllocationScope inject(state);
            return dx_iface::finalizeDxfWrite();
        }
        return dx_iface::finalizeDxfWrite();
    }
};

void testStandardDwgOutputAllocation(TestContext& t, bool headerOnly = false) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    using Phase = StandardOutputAllocationState::Phase;
    const auto scratch = std::filesystem::temp_directory_path()
        / ("libdxfrw-standard-output-allocation-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error) || error) {
        t.expect(false, "allocation control obtains its unique scratch directory");
        return;
    }
    struct Cleanup { std::filesystem::path path; ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(path, ignored); } } cleanup{scratch};
    const auto sourcePath = scratch / "source.dwg";
    dwgRW sourceWriter(sourcePath.string().c_str());
    StandardOutputAllocationAuthor author(sourceWriter);
    dx_data source;
    dx_iface importer;
    const bool prepared = sourceWriter.write(&author, DRW::AC1021, true)
        && importer.fileImport(sourcePath.string(), &source, false)
        && !source.hasStandardDwgObjectCaptureFailure() && !source.hasStandardDwgObjectPayloadFailure();
    t.expect(prepared, "rooted allocation source authors/imports before allocator injection");
    if (!prepared) return;
    StandardOutputAllocationExporter exporter;
    const auto output = scratch / "output.dxf";
    const auto write = [&](bool binary) {
        return exporter.fileExport(output.string(), DRW::AC1032, binary, &source, false, true,
            dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
    };
    if (headerOnly) {
        const auto savedIntegrity = source.dwgReadOutcome.observations.integrity;
        auto& integrity = source.dwgReadOutcome.observations.integrity;
        t.expect(write(false), "partial export baseline succeeds before HEADER observation");
        const bool strictBaseline = exporter.fileExport(output.string(), DRW::AC1032, false,
            &source, false, true, dx_dxfSourceTextPolicy::Compatible,
            DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible,
            dx_dwgReadCompletenessPolicy::RequireComplete);
        t.expect(strictBaseline, "strict export baseline succeeds before HEADER observation");
        if (integrity.retained >= integrity.rows.size()
            || integrity.retained != integrity.sourceRecorded) {
            t.expect(false, "HEADER observation control has ledger capacity");
            return;
        }
        auto& row = integrity.rows[integrity.retained++];
        ++integrity.sourceRecorded;
        row = {};
        row.version = source.sourceVersion;
        row.severity = DwgIntegritySeverity::Warning;
        row.kind = DwgIntegrityCheckKind::HeaderSectionUnclaimedData;
        const std::string sentinel = "PRESERVE_UNCLAIMED_HEADER_DESTINATION";
        for (const auto policy : {dx_dwgReadCompletenessPolicy::AllowPartial,
                                  dx_dwgReadCompletenessPolicy::RequireComplete}) {
            { std::ofstream previous(output, std::ios::binary | std::ios::trunc); previous << sentinel; }
            const bool rejected = !exporter.fileExport(output.string(), DRW::AC1032, false,
                &source, false, true, dx_dxfSourceTextPolicy::Compatible,
                DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible, policy);
            std::ifstream prior(output, std::ios::binary);
            const std::string retained((std::istreambuf_iterator<char>(prior)), {});
            t.expect(rejected && retained == sentinel,
                     "unclaimed HEADER refuses strict and partial output without replacing destination");
        }
        integrity = savedIntegrity;
        t.expect(write(false), "corrected HEADER observation retries on the same exporter");
        return;
    }
    for (const bool binary : {false, true}) {
        t.expect(write(binary) && Access::output(exporter, 4u, true),
                 "allocation source has four actual output facts before injection");
        for (const auto phase : {Phase::Inspection, Phase::Finalization, Phase::GroupPlan,
                Phase::TableInspection, Phase::LayerRows, Phase::AppIdRows}) {
            std::size_t refused = 0u;
            bool completed = false;
            for (std::size_t failAt = 1u; failAt <= 1024u; ++failAt) {
                const std::string sentinel = "PRESERVE_STANDARD_OUTPUT_ALLOCATION_DESTINATION";
                { std::ofstream previous(output, std::ios::binary); previous << sentinel; }
                exporter.state = {};
                exporter.state.phase = phase;
                exporter.state.failAt = failAt;
                const bool wrote = write(binary);
                standardPayloadFailAt = 0u;
                const auto measured = exporter.state.measured;
                const auto entered = exporter.state.entered;
                if (!entered) {
                    t.expect(false, "allocation sweep reached its selected production phase");
                    break;
                }
                if (measured < failAt) {
                    completed = wrote && Access::output(exporter, 4u, true);
                    break;
                }
                ++refused;
                std::ifstream previous(output, std::ios::binary);
                const std::string retained((std::istreambuf_iterator<char>(previous)), std::istreambuf_iterator<char>());
                previous.close();
                const bool refusedAtomically = !wrote && retained == sentinel && Access::output(exporter, 0u, false)
                    && Access::unchanged(importer) && !source.hasStandardDwgObjectPayloadFailure()
                    && source.dwgReadOutcome.opaqueFramesRetainedByAdapter == 0u;
                if (!refusedAtomically) {
                    std::cerr << "Standard output allocation phase=" << static_cast<int>(phase)
                              << " binary=" << binary << " failAt=" << failAt << " measured=" << measured << " wrote=" << wrote << '\n';
                    t.expect(false, "injected output-proof/finalization/GROUP-plan allocation must retract facts and preserve destination/source evidence");
                    break;
                }
                exporter.state = {};
                if (!write(binary) || !Access::output(exporter, 4u, true) || !Access::unchanged(importer)) {
                    t.expect(false, "corrected same-adapter retry restores full modeled output after allocation refusal");
                    break;
                }
            }
            exporter.state = {};
            t.expect(completed && refused != 0u,
                     "output inspection/finalization/GROUP-plan sweep reaches every allocation position and a no-fault completion");
            std::cout << "Standard output allocation phase=" << static_cast<int>(phase)
                      << " binary=" << binary << " refused=" << refused << " completed=" << completed << '\n';
        }
    }
}

void testXrecordWriterCodepage(TestContext& t) {
    struct Cell { const char* page; std::string text; std::vector<std::uint8_t> bytes; };
    const std::vector<Cell> cells{
        {"ANSI_1252", "caf\xC3\xA9", {'c', 'a', 'f', 0xE9u}},
        {"ANSI_936", "\xE4\xB8\xAD\xE6\x96\x87", {0xD6u, 0xD0u, 0xCEu, 0xC4u}},
        {"ANSI_1251", "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82", {0xCFu, 0xF0u, 0xE8u, 0xE2u, 0xE5u, 0xF2u}},
        {"ANSI_1252", std::string("a\0b", 3), {'a', 0, 'b'}}
    };
    for (const auto version : {DRW::AC1015, DRW::AC1018}) for (const auto& cell : cells) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        // Deliberately retain the default primary codec: legacy value text
        // must follow the selected *byte* profile of the containing DWG.
        codec.setByteCodePage(cell.page);
        dwgBufferW body(&codec), handles;
        xrecord_test::CodecProbe source;
        source.handle = 0xA620u; source.parentHandle = 0xCu;
        source.setDwgCommonObjectState(0, 1, false);
        source.m_dataEntries.emplace_back(1, cell.text);
        t.expect(source.encodeDwg(version, &body, nullptr, &handles), "legacy XRECORD encodes through containing codec");
        dwgBuffer readback(body.data().data(), body.data().size());
        bool exact = readback.getBitLong() == static_cast<std::int32_t>(cell.bytes.size() + 5u)
            && readback.getRawShort16() == 1u
            && readback.getRawShort16() == cell.bytes.size()
            && readback.getRawChar8() == 0u;
        for (const auto byte : cell.bytes) exact = readback.getRawChar8() == byte && exact;
        t.expect(exact && readback.isGood(), "literal legacy XRECORD bytes/count use CP1252/CP936/CP1251 and preserve embedded NUL");
    }
    std::cout << "Legacy XRECORD writer literal codepage cells=8\n";
}

void testGeneratedDictionaryMetadataAllocation(TestContext& t) {
    DRW_Dictionary prototype;
    prototype.handle = 0xA620u;
    prototype.m_entries = {{"ACAD_GROUP", 0xA621u}, {"ADDITIONAL_METADATA_SLOT", 0xA622u}};
    (void)prototype.addExtData(std::make_unique<DRW_Variant>(1001, std::string("SETUP_APP")));
    (void)prototype.addExtData(std::make_unique<DRW_Variant>(1000, std::string(128u, 'R')));
    DRW_Dictionary groupPrototype;
    groupPrototype.handle = 0xA621u;
    groupPrototype.parentHandle = prototype.handle;
    groupPrototype.appData.push_back({{102, std::string("{SETUP_METADATA")},
                                      {1, std::string(128u, 'G')}, {102, std::string("}")}});
    bool completed = false;
    std::size_t failures = 0u;
    for (std::size_t failAt = 1u; failAt <= 256u; ++failAt) {
        dxfRW writer("");
        auto previous = std::make_unique<DRW_Dictionary>();
        previous->handle = 0xA600u;
        if (!writer.setGeneratedDictionarySourceRecords(std::move(previous), nullptr)) {
            t.expect(false, "baseline dictionary metadata installs before allocation injection");
            break;
        }
        bool installed = false;
        bool threw = false;
        standardPayloadAllocations = 0u;
        standardPayloadFailAt = failAt;
        try {
            auto root = std::make_unique<DRW_Dictionary>(prototype);
            auto groups = std::make_unique<DRW_Dictionary>(groupPrototype);
            installed = writer.setGeneratedDictionarySourceRecords(std::move(root), std::move(groups));
        } catch (const std::bad_alloc&) {
            threw = true; // Caller-owned snapshot creation, before transfer.
        }
        standardPayloadFailAt = 0u;
        if (standardPayloadAllocations < failAt) {
            completed = installed && !threw
                && writer.setGeneratedDictionarySourceHandles(0xA620u, 0xA621u);
            break;
        }
        ++failures;
        t.expect(!installed && writer.setGeneratedDictionarySourceHandles(0xA600u, 0u),
                 "copy/index allocation failure leaves the prior owned dictionary setup unchanged");
        t.expect(writer.setGeneratedDictionarySourceRecords(
                     std::make_unique<DRW_Dictionary>(prototype),
                     std::make_unique<DRW_Dictionary>(groupPrototype))
                     && writer.setGeneratedDictionarySourceHandles(0xA620u, 0xA621u),
                 "same codec accepts fresh metadata after every failed allocation position");
    }
    t.expect(completed && failures != 0u,
             "dictionary ownership/copy/index allocation sweep reaches complete fresh setup");
    std::cout << "Generated dictionary metadata allocation positions refused=" << failures << '\n';
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--xrecord-writer-codepage") {
        TestContext focused;
        testXrecordWriterCodepage(focused);
        return focused.failures == 0 ? 0 : 1;
    }
    TestContext context;
    if (argc == 2 && std::string(argv[1]) == "--generated-dictionary-metadata-allocation") {
        testGeneratedDictionaryMetadataAllocation(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--standard-dwg-payload-profile-and-allocation") {
        testStandardDwgPayloadProfilesAndAllocation(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dwg-codepage-snapshot") {
        testPublicDwgCodePageSnapshot(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--consumed-text-profiles") {
        testConsumedTextProfiles(context);
        testExactCodePageImport(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--exact-codepage-import") {
        testExactCodePageImport(context);
        testConverterDxfReadOutcome(context);
        testDxfSourceTextAdmission(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--declared-utf8-policy") {
        testDeclaredUtf8Policy(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--exact-codepage-reader") {
        testExactCodePageReader(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-4") {
        testExactIso8859_4(context);
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-1") {
        testExactIso8859_1(context);
        testExactCodePageResolution(context);
        testExactCodePageReader(context);
        testConsumedTextProfiles(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--codepage-resolution") {
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--target-dwg-control") {
        writeTargetDwgControl(context, std::filesystem::u8path(argv[2]));
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--verify-target-dxf-control") {
        verifyTargetDxfControl(context, std::filesystem::u8path(argv[2]));
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dwg-tv-tu-target-matrix") {
        testDwgTvTuModernDxfCharacterization(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dwg-tv-tu-entity-integration") {
        testDwgTvTuEntityIntegration(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--target-text-transport") {
        testDxfAsciiCaretEscapes(context);
        testTargetTextTransport(context);
        testTargetTextFacade(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--source-text-admission") {
        testDxfSourceTextAdmission(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dxf-import-outcome") {
        testConverterDxfReadOutcome(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--text-read-observations") {
        testTextDecodeObservations(context);
        testTextObservationReaderRoles(context);
        testTextObservationHandoff(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--text-decode-issue-accumulation") {
        testTextDecodeObservations(context);
        testDwgTextDecodeBoundaries(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dwg-eed-text-provenance") {
        testDwgEedTextProvenance(context);
        testDwgLegacyTextNormalization(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--xrecord-per-value-codepage") {
        testXRecordPerValueCodePage(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--appid-name-source") {
        testAppIdNameSource(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--layer-name-source") {
        testLayerNameSource(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--standard-dwg-output-allocation") {
        testStandardDwgOutputAllocation(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dwg-unclaimed-header-output") {
        testStandardDwgOutputAllocation(context, true);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--codepage-provenance") {
        testCodePageProvenanceBudget(context);
        testCodePageDeclarationProvenance(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--codepage-selection") {
        testCodePageSelectionMetadata(context);
        testCodePageDiagnosticHandoff(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--codepage-policy") {
        testCodePagePolicyAnchors(context);
        testMacRomanCodePage(context);
        testExactIso8859_2(context);
        testExactIso8859_3(context);
        testExactIso8859_5(context);
        testExactIso8859_6(context);
        testExactIso8859_7(context);
        testExactIso8859_8(context);
        testExactIso8859_9(context);
        testExactIso8859_10(context);
        testExactIso8859_11(context);
        testExactIso8859_13(context);
        testExactIso8859_14(context);
        testExactIso8859_15(context);
        testExactCodePageResolution(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-2-codepage") {
        testExactIso8859_2(context);
        testExactCodePageResolution(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-3-codepage") {
        testExactIso8859_3(context);
        testExactCodePageResolution(context);
        testConsumedTextProfiles(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-5-codepage") {
        testExactIso8859_5(context);
        testExactCodePageResolution(context);
        testConsumedTextProfiles(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-6-codepage") {
        testExactIso8859_6(context);
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        testConsumedTextProfiles(context);
        testDxfSourceTextAdmission(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-7-codepage") {
        testExactIso8859_7(context);
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        testConsumedTextProfiles(context);
        testDxfSourceTextAdmission(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-8-codepage") {
        testExactIso8859_8(context);
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        testConsumedTextProfiles(context);
        testDxfSourceTextAdmission(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-9-codepage") {
        testExactIso8859_9(context);
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        testConsumedTextProfiles(context);
        testDxfSourceTextAdmission(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-10-codepage") {
        testExactIso8859_10(context);
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        testConsumedTextProfiles(context);
        testDxfSourceTextAdmission(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-11-codepage") {
        testExactIso8859_11(context);
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        testConsumedTextProfiles(context);
        testDxfSourceTextAdmission(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-13-codepage") {
        testExactIso8859_13(context);
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        testConsumedTextProfiles(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-14-codepage") {
        testExactIso8859_14(context);
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        testConsumedTextProfiles(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--iso8859-15-codepage") {
        testExactIso8859_15(context);
        testExactCodePageResolution(context);
        testCodePageSelectionMetadata(context);
        testConsumedTextProfiles(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mac-roman-codepage") {
        testMacRomanCodePage(context);
        testCodePageSelectionMetadata(context);
        testExactCodePageResolution(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--cif-policy") {
        testCifEscapePolicy(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--turkish-codepage") {
        testTurkishCodePageRoundTrip(context);
        return context.failures == 0 ? 0 : 1;
    }
    if ((argc == 2 || argc == 3) && std::string(argv[1]) == "--codepage-alias-audit") {
        const auto cases = auditNamedCodePageAliases(context, argc == 3 ? argv[2] : "");
        return cases == 0 ? 2 : context.failures == 0 ? 0 : 1;
    }
    testMifEscapePolicy(context);
    testMifLiteralModelRoundTrip(context);
    if (argc == 2 && std::string(argv[1]) == "--mif-policy") {
        std::cout << "MIF policy controls: " << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc != 1)
        return 2;
    testCodePageAliases(context);
    testCifEscapePolicy(context);
    testTurkishCodePageRoundTrip(context);
    testCodePagePolicyAnchors(context);
    testMacRomanCodePage(context);
    testExactIso8859_2(context);
    testExactIso8859_3(context);
    testExactIso8859_5(context);
    testExactIso8859_6(context);
    testExactIso8859_7(context);
    testExactIso8859_8(context);
    testExactIso8859_9(context);
    testExactIso8859_10(context);
    testExactIso8859_11(context);
    testExactIso8859_13(context);
    testExactIso8859_14(context);
    testExactIso8859_15(context);
    testCodePageSelectionMetadata(context);
    testExactCodePageResolution(context);
    testExactIso8859_4(context);
    testCodePageDiagnosticHandoff(context);
    testCodePageProvenanceBudget(context);
    testCodePageDeclarationProvenance(context);
    testTextDecodeObservations(context);
    testDwgTextDecodeBoundaries(context);
    testDwgEedTextProvenance(context);
    testDwgLegacyTextNormalization(context);
    testXRecordPerValueCodePage(context);
    testAppIdNameSource(context);
    testLayerNameSource(context);
    testTextObservationReaderRoles(context);
    testTextObservationHandoff(context);
    testExactCodePageReader(context);
    testConverterDxfReadOutcome(context);
    testExactCodePageImport(context);
    testConsumedTextProfiles(context);
    testDxfSourceTextAdmission(context);
    testDxfAsciiCaretEscapes(context);
    testTargetTextTransport(context);
    testTargetTextFacade(context);
    testMalformedUtf8(context);
    testReaderSourceState(context);
    testDxfWriters(context);
    testDxfModelRoundTrip(context);
    testDimensionAdapterCopyPreservesSubtype(context);
    testPublicDwgCodePageSnapshot(context);
    if (context.failures != 0) {
        std::cerr << context.failures
                  << " GBK/codepage assertion(s) failed\n";
        return 1;
    }
    std::cout << "GBK/codepage tests: PASS\n";
    return 0;
}
