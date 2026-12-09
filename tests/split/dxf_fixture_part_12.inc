namespace {
std::string dxfHeaderCustomPropertyInput(
        bool binary, DRW::Version version,
        const std::vector<DxfHeaderPropertyEvent>& events) {
    const char* versionName = dxfCustomPropertyVersionName(version);
    if (versionName == nullptr)
        return {};
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion(versionName, true);
    bool written = writer->writeString(0, "SECTION")
        && writer->writeString(2, "HEADER")
        && writer->writeString(9, "$ACADVER")
        && writer->writeString(1, versionName);
    for (const DxfHeaderPropertyEvent& event : events) {
        if (event.first == 9)
            written = writer->writeString(9, event.second) && written;
        else if (event.first == 1)
            written = writer->writeUtf8String(1, event.second) && written;
        else
            return {};
    }
    written = writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF") && written;
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

std::string dxfHeaderCustomPropertyOutput(bool binary, DRW::Version version,
                                          DRW_Header& header) {
    const char* versionName = dxfCustomPropertyVersionName(version);
    if (versionName == nullptr)
        return {};
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion(versionName, true);
    bool written = writer->writeString(0, "SECTION");
    header.write(writer, version);
    written = written && !writer->hasWriteError()
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF");
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

bool readDxfHeaderCustomPropertyEvents(
        const std::string& bytes, bool binary,
        std::vector<DxfHeaderPropertyEvent>& events) {
    if (binary && bytes.size() < 22u)
        return false;
    std::istringstream input(bytes, std::ios::in | std::ios::binary);
    if (binary)
        input.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    bool awaitingSectionName = false;
    bool inHeader = false;
    std::string variable;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string record = reader->getString();
            variable.clear();
            if (record == "SECTION")
                awaitingSectionName = true;
            else if (record == "ENDSEC")
                inHeader = false;
            continue;
        }
        if (awaitingSectionName && code == 2) {
            inHeader = reader->getString() == "HEADER";
            awaitingSectionName = false;
            continue;
        }
        if (!inHeader)
            continue;
        if (code == 9) {
            variable = reader->getString();
            if (variable == "$LASTSAVEDBY"
                || variable == "$CUSTOMPROPERTYTAG"
                || variable == "$CUSTOMPROPERTY")
                events.emplace_back(9, variable);
            continue;
        }
        if (variable.empty())
            continue;
        if (code == 1) {
            const bool retained = variable == "$LASTSAVEDBY"
                || variable == "$CUSTOMPROPERTYTAG"
                || variable == "$CUSTOMPROPERTY";
            const std::string value = reader->getUtf8String();
            if (retained)
                events.emplace_back(1, value);
            variable.clear();
        } else {
            variable.clear();
        }
    }
    return !awaitingSectionName && !inHeader;
}

bool dxfHeaderCustomPropertiesMatch(
        const DRW_Header& header,
        const std::vector<std::pair<std::string, std::string>>& expected) {
    return header.customProperties == expected;
}

void testDxfHeaderCustomPropertyRoundTrip(TestContext& t) {
    const std::vector<std::pair<std::string, std::string>> expectedProperties{
        {"FirstKey", "alpha"}, {"SecondKey", "beta"},
        {"FirstKey", "duplicate-key-value"}, {"EmptyValue", ""},
        {"", "empty-tag"}, {"Unicode-Ж", "Καλημέρα 世界"}
    };
    std::vector<DxfHeaderPropertyEvent> sourceEvents{
        {9, "$LASTSAVEDBY"}, {1, "source-writer"}
    };
    for (const auto& property : expectedProperties) {
        sourceEvents.emplace_back(9, "$CUSTOMPROPERTYTAG");
        sourceEvents.emplace_back(1, property.first);
        sourceEvents.emplace_back(9, "$CUSTOMPROPERTY");
        sourceEvents.emplace_back(1, property.second);
    }

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::string mode = binary ? "binary" : "ASCII";
        const std::string sourceBytes = dxfHeaderCustomPropertyInput(
            binary, DRW::AC1021, sourceEvents);
        HeaderOrderCapture sourceCapture;
        std::vector<DxfHeaderPropertyEvent> sourceWire;
        const bool sourceRead = !sourceBytes.empty()
            && readDxfHeaderCustomPropertyEvents(sourceBytes, binary, sourceWire)
            && readHeaderOrderFile(sourceBytes, sourceCapture);
        t.expect(sourceRead && sourceWire == sourceEvents
                     && sourceCapture.headerCount == 1
                     && sourceCapture.lines.size() == 1
                     && dxfHeaderCustomPropertiesMatch(
                         sourceCapture.value, expectedProperties),
                 (mode + " R2007 HEADER retains ordered custom-property pairs")
                     .c_str());

        DRW_Header copied(sourceCapture.value);
        DRW_Header assigned;
        assigned = copied;
        DRW_Header moved(std::move(assigned));
        t.expect(dxfHeaderCustomPropertiesMatch(copied, expectedProperties)
                     && dxfHeaderCustomPropertiesMatch(moved, expectedProperties)
                     && moved.canWriteDxfCustomProperties(DRW::AC1018)
                     && !moved.canWriteDxfCustomProperties(DRW::AC1015),
                 (mode + " HEADER copy/move preserves order and target gate")
                     .c_str());

        DRW_Header cleared(moved);
        cleared.clearDxfCustomProperties();
        t.expect(cleared.customProperties.empty()
                     && cleared.canWriteDxfCustomProperties(DRW::AC1015),
                 (mode + " explicit clear resets custom-property admission")
                     .c_str());

        for (const DRW::Version target : {DRW::AC1018, DRW::AC1021}) {
            DRW_Header outputHeader(copied);
            const std::string outputBytes = dxfHeaderCustomPropertyOutput(
                binary, target, outputHeader);
            std::vector<DxfHeaderPropertyEvent> outputWire;
            HeaderOrderCapture outputCapture;
            const std::vector<DxfHeaderPropertyEvent> expectedWire{
                {9, "$LASTSAVEDBY"}, {1, "source-writer"}
            };
            std::vector<DxfHeaderPropertyEvent> expectedOutputWire = expectedWire;
            expectedOutputWire.insert(expectedOutputWire.end(),
                                      sourceEvents.begin() + 2,
                                      sourceEvents.end());
            const bool outputRead = !outputBytes.empty()
                && readDxfHeaderCustomPropertyEvents(
                    outputBytes, binary, outputWire)
                && readHeaderOrderFile(outputBytes, outputCapture);
            t.expect(outputRead && outputWire == expectedOutputWire
                         && outputCapture.lines.size() == 1
                         && dxfHeaderCustomPropertiesMatch(
                             outputCapture.value, expectedProperties),
                     (mode + " ASCII/Binary writer retains exact ordered pair stream")
                         .c_str());
        }

        const auto sourcePath = std::filesystem::temp_directory_path()
            / ("libdxfrw-header-custom-properties-" + std::to_string(nonce)
               + (binary ? "-binary-source.dxf" : "-ascii-source.dxf"));
        {
            std::ofstream output(sourcePath, std::ios::binary);
            output.write(sourceBytes.data(),
                         static_cast<std::streamsize>(sourceBytes.size()));
        }
        FixtureInterface importer;
        dx_data imported;
        const bool adapterRead = importer.fileImport(
            sourcePath.u8string(), &imported, false);
        t.expect(adapterRead
                     && dxfHeaderCustomPropertiesMatch(
                         imported.headerC, expectedProperties),
                 (mode + " adapter import snapshot retains all custom pairs")
                     .c_str());
        for (const bool outputBinary : {false, true}) {
            const auto outputPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-header-custom-properties-"
                   + std::to_string(nonce)
                   + (outputBinary ? "-binary-output.dxf"
                                   : "-ascii-output.dxf"));
            FixtureInterface exporter;
            const bool exported = adapterRead && exporter.fileExport(
                outputPath.u8string(), DRW::AC1021, outputBinary,
                &imported, false);
            std::vector<DxfHeaderPropertyEvent> outputWire;
            std::ifstream input(outputPath, std::ios::binary);
            const std::string outputBytes{
                std::istreambuf_iterator<char>(input),
                std::istreambuf_iterator<char>()};
            FixtureInterface outputImporter;
            dx_data outputData;
            const bool outputRead = exported && !outputBytes.empty()
                && outputImporter.fileImport(
                    outputPath.u8string(), &outputData, false);
            t.expect(exported && !outputBytes.empty()
                         && readDxfHeaderCustomPropertyEvents(
                             outputBytes, outputBinary, outputWire)
                         && outputRead
                         && dxfHeaderCustomPropertiesMatch(
                             outputData.headerC, expectedProperties)
                         && outputData.mBlock != nullptr
                         && !outputData.mBlock->ent.empty(),
                     (mode + " adapter import/copy/export preserves properties")
                         .c_str());
            std::error_code error;
            std::filesystem::remove(outputPath, error);
        }

        const auto downgradePath = std::filesystem::temp_directory_path()
            / ("libdxfrw-header-custom-properties-"
               + std::to_string(nonce) + "-downgrade.dxf");
        {
            std::ofstream sentinel(downgradePath, std::ios::binary);
            sentinel << "KEEP CUSTOM PROPERTY DESTINATION";
        }
        FixtureInterface downgrade;
        const bool downgraded = downgrade.fileExport(
            downgradePath.u8string(), DRW::AC1015, binary, &imported, false);
        std::ifstream sentinelInput(downgradePath, std::ios::binary);
        const std::string sentinelBytes{
            std::istreambuf_iterator<char>(sentinelInput),
            std::istreambuf_iterator<char>()};
        t.expect(!downgraded
                     && sentinelBytes == "KEEP CUSTOM PROPERTY DESTINATION",
                 (mode + " downlevel export refuses without replacing destination")
                     .c_str());
        std::error_code error;
        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(downgradePath, error);
    }

    const std::array<std::vector<DxfHeaderPropertyEvent>, 3> malformedInputs{{
        {{9, "$CUSTOMPROPERTYTAG"}, {1, "orphan-tag"},
         {9, "$CLAYER"}, {1, "0"}},
        {{9, "$CUSTOMPROPERTY"}, {1, "orphan-value"}},
        {{9, "$CUSTOMPROPERTYTAG"}, {1, "first-tag"},
         {9, "$CUSTOMPROPERTYTAG"}, {1, "second-tag"},
         {9, "$CUSTOMPROPERTY"}, {1, "value"}}
    }};
    for (std::size_t index = 0; index < malformedInputs.size(); ++index) {
        for (const bool binary : {false, true}) {
            const std::string malformedBytes = dxfHeaderCustomPropertyInput(
                binary, DRW::AC1021, malformedInputs[index]);
            HeaderOrderCapture malformedCapture;
            const bool read = !malformedBytes.empty()
                && readHeaderOrderFile(malformedBytes, malformedCapture);
            t.expect(read && malformedCapture.lines.size() == 1
                         && !malformedCapture.value.canWriteDxfCustomProperties(
                             DRW::AC1021),
                     "mismatched custom-property grammar stays readable but is not writable");
            DRW_Header repaired(malformedCapture.value);
            repaired.clearDxfCustomProperties();
            repaired.addCustomProperty("REPAIRED", "value");
            t.expect(repaired.canWriteDxfCustomProperties(DRW::AC1021),
                     "explicit replacement repairs malformed custom-property state");
        }
    }
}

const char* dxfRequiredVersionsVersionName(DRW::Version version) {
    switch (version) {
    case DRW::AC1027: return "AC1027";
    case DRW::AC1032: return "AC1032";
    default: return nullptr;
    }
}

std::string dxfHeaderRequiredVersionsInput(
        bool binary, DRW::Version version, bool present,
        std::int64_t value, bool duplicate = false, bool wrongCode = false,
        bool repeatedValue = false) {
    const char* versionName = dxfRequiredVersionsVersionName(version);
    if (versionName == nullptr)
        return {};
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion(versionName, true);
    bool written = writer->writeString(0, "SECTION")
        && writer->writeString(2, "HEADER")
        && writer->writeString(9, "$ACADVER")
        && writer->writeString(1, versionName);
    if (present) {
        const auto writeRequiredVersions = [&]() {
            return writer->writeString(9, "$REQUIREDVERSIONS")
                && (wrongCode
                    ? writer->writeInt16(70, static_cast<std::int16_t>(value))
                    : writer->writeInt64(160, value));
        };
        written = writeRequiredVersions() && written;
        if (duplicate)
            written = writeRequiredVersions() && written;
        if (repeatedValue && !wrongCode)
            written = writer->writeInt64(160, value) && written;
    }
    written = writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF") && written;
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

std::string dxfHeaderRequiredVersionsOutput(bool binary, DRW::Version version,
                                           DRW_Header& header) {
    const char* versionName = dxfRequiredVersionsVersionName(version);
    if (versionName == nullptr)
        return {};
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion(versionName, true);
    bool written = writer->writeString(0, "SECTION");
    header.write(writer, version);
    written = written && !writer->hasWriteError()
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF");
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

bool readDxfHeaderRequiredVersionsWire(
        const std::string& bytes, bool binary,
        std::vector<std::int64_t>& values) {
    if (binary && bytes.size() < 22u)
        return false;
    std::istringstream input(bytes, std::ios::in | std::ios::binary);
    if (binary)
        input.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    bool awaitingSectionName = false;
    bool inHeader = false;
    std::string variable;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string record = reader->getString();
            variable.clear();
            if (record == "SECTION")
                awaitingSectionName = true;
            else if (record == "ENDSEC")
                inHeader = false;
            continue;
        }
        if (awaitingSectionName && code == 2) {
            inHeader = reader->getString() == "HEADER";
            awaitingSectionName = false;
            continue;
        }
        if (!inHeader)
            continue;
        if (code == 9) {
            variable = reader->getString();
            continue;
        }
        if (variable != "$REQUIREDVERSIONS")
            continue;
        if (code != 160)
            return false;
        values.push_back(reader->getInt64());
        variable.clear();
    }
    return !awaitingSectionName && !inHeader;
}

bool dxfHeaderRequiredVersionsMatch(const DRW_Header& header,
                                    bool present, std::int64_t expected) {
    const auto value = header.vars.find("$REQUIREDVERSIONS");
    if (!present)
        return value == header.vars.end();
    return value != header.vars.end() && value->second != nullptr
        && value->second->type() == DRW_Variant::INTEGER64
        && value->second->code() == 160
        && value->second->i64_val() == expected;
}

void testDxfHeaderRequiredVersions(TestContext& t) {
    const std::array<std::int64_t, 3> values{{
        0,
        INT64_C(0x0123456789ABCDEF),
        (std::numeric_limits<std::int64_t>::min)()
    }};
    for (const bool binary : {false, true}) {
        const std::string mode = binary ? "Binary" : "ASCII";
        for (const DRW::Version sourceVersion : {DRW::AC1027, DRW::AC1032}) {
            for (const std::int64_t value : values) {
                const std::string sourceBytes = dxfHeaderRequiredVersionsInput(
                    binary, sourceVersion, true, value);
                HeaderOrderCapture sourceCapture;
                std::vector<std::int64_t> sourceWire;
                const bool sourceRead = !sourceBytes.empty()
                    && readDxfHeaderRequiredVersionsWire(
                        sourceBytes, binary, sourceWire)
                    && readHeaderOrderFile(sourceBytes, sourceCapture);
                t.expect(sourceRead && sourceWire == std::vector<std::int64_t>{value}
                             && sourceCapture.lines.size() == 1
                             && dxfHeaderRequiredVersionsMatch(
                                 sourceCapture.value, true, value),
                         (mode + " "
                          + dxfRequiredVersionsVersionName(sourceVersion)
                          + " parses exact group-160 int64 and following LINE")
                             .c_str());

                DRW_Header copied(sourceCapture.value);
                DRW_Header assigned;
                assigned = copied;
                DRW_Header moved(std::move(assigned));
                t.expect(dxfHeaderRequiredVersionsMatch(copied, true, value)
                             && dxfHeaderRequiredVersionsMatch(moved, true, value)
                             && moved.canWriteDxfRequiredVersions(DRW::AC1027)
                             && !moved.canWriteDxfRequiredVersions(DRW::AC1024),
                         (mode + " REQUIREDVERSIONS copy/move and target gate")
                             .c_str());

                for (const DRW::Version targetVersion :
                     {DRW::AC1027, DRW::AC1032}) {
                    DRW_Header outputHeader(moved);
                    const std::string outputBytes =
                        dxfHeaderRequiredVersionsOutput(
                            binary, targetVersion, outputHeader);
                    HeaderOrderCapture outputCapture;
                    std::vector<std::int64_t> outputWire;
                    const bool outputRead = !outputBytes.empty()
                        && readDxfHeaderRequiredVersionsWire(
                            outputBytes, binary, outputWire)
                        && readHeaderOrderFile(outputBytes, outputCapture);
                    t.expect(outputRead
                                 && outputWire == std::vector<std::int64_t>{value}
                                 && outputCapture.lines.size() == 1
                                 && dxfHeaderRequiredVersionsMatch(
                                     outputCapture.value, true, value),
                             (mode + " REQUIREDVERSIONS group-160 exact output/readback")
                                 .c_str());
                }
            }
        }

        const std::string absentBytes = dxfHeaderRequiredVersionsInput(
            binary, DRW::AC1027, false, 0);
        HeaderOrderCapture absentCapture;
        std::vector<std::int64_t> absentWire;
        const bool absentRead = !absentBytes.empty()
            && readDxfHeaderRequiredVersionsWire(
                absentBytes, binary, absentWire)
            && readHeaderOrderFile(absentBytes, absentCapture);
        DRW_Header absentOutputHeader(absentCapture.value);
        const std::string absentOutputBytes = absentRead
            ? dxfHeaderRequiredVersionsOutput(
                binary, DRW::AC1032, absentOutputHeader)
            : std::string{};
        std::vector<std::int64_t> absentOutputWire;
        const bool absentOutputRead = !absentOutputBytes.empty()
            && readDxfHeaderRequiredVersionsWire(
                absentOutputBytes, binary, absentOutputWire);
        t.expect(absentRead && absentWire.empty()
                     && absentCapture.lines.size() == 1
                     && dxfHeaderRequiredVersionsMatch(
                         absentCapture.value, false, 0)
                     && absentCapture.value.canWriteDxfRequiredVersions(
                         DRW::AC1024)
                     && absentOutputRead && absentOutputWire.empty(),
                 (mode + " preserves absent REQUIREDVERSIONS without synthesis")
                     .c_str());

        for (int malformedKind = 0; malformedKind < 3; ++malformedKind) {
            const bool duplicateVariable = malformedKind == 1;
            const bool wrongCode = malformedKind == 0;
            const bool repeatedValue = malformedKind == 2;
            const std::string malformedBytes = dxfHeaderRequiredVersionsInput(
                binary, DRW::AC1032, true, 7, duplicateVariable, wrongCode,
                repeatedValue);
            HeaderOrderCapture malformedCapture;
            const bool malformedRead = !malformedBytes.empty()
                && readHeaderOrderFile(malformedBytes, malformedCapture);
            t.expect(malformedRead && malformedCapture.lines.size() == 1
                         && !malformedCapture.value.canWriteDxfRequiredVersions(
                             DRW::AC1032),
                     (mode + " malformed REQUIREDVERSIONS shape is readable but not writable")
                         .c_str());
            DRW_Header malformedCopy(malformedCapture.value);
            DRW_Header malformedMoved(std::move(malformedCopy));
            t.expect(!malformedMoved.canWriteDxfRequiredVersions(
                         DRW::AC1032),
                     (mode + " malformed REQUIREDVERSIONS state survives copy/move")
                         .c_str());
            malformedCapture.value.clearDxfRequiredVersions();
            malformedCapture.value.addInt64("$REQUIREDVERSIONS", 7, 160);
            t.expect(malformedCapture.value.canWriteDxfRequiredVersions(
                         DRW::AC1032),
                     (mode + " explicit REQUIREDVERSIONS replacement repairs malformed state")
                         .c_str());
        }

        const std::string downgradeSourceBytes =
            dxfHeaderRequiredVersionsInput(binary, DRW::AC1027, true, 1);
        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const auto sourcePath = std::filesystem::temp_directory_path()
            / ("libdxfrw-required-versions-" + std::to_string(nonce)
               + (binary ? "-binary-source.dxf" : "-ascii-source.dxf"));
        const auto destinationPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-required-versions-" + std::to_string(nonce)
               + (binary ? "-binary-downlevel.dxf" : "-ascii-downlevel.dxf"));
        {
            std::ofstream output(sourcePath, std::ios::binary);
            output.write(downgradeSourceBytes.data(),
                         static_cast<std::streamsize>(
                             downgradeSourceBytes.size()));
        }
        {
            std::ofstream sentinel(destinationPath, std::ios::binary);
            sentinel << "KEEP REQUIREDVERSIONS DESTINATION";
        }
        FixtureInterface importer;
        dx_data imported;
        const bool importedOk = importer.fileImport(
            sourcePath.u8string(), &imported, false);
        FixtureInterface exporter;
        const bool downgraded = importedOk && exporter.fileExport(
            destinationPath.u8string(), DRW::AC1024, binary,
            &imported, false);
        std::ifstream sentinelInput(destinationPath, std::ios::binary);
        const std::string sentinelBytes{
            std::istreambuf_iterator<char>(sentinelInput),
            std::istreambuf_iterator<char>()};
        t.expect(importedOk && !downgraded
                     && sentinelBytes == "KEEP REQUIREDVERSIONS DESTINATION",
                 (mode + " adapter refuses pre-R2013 downgrade before destination publication")
                     .c_str());
        std::error_code error;
        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(destinationPath, error);
    }
}

std::string dxfHeaderPlotStyleIdInput(bool binary, const std::string* handle,
                                     bool duplicate = false,
                                     bool wrongCode = false,
                                     bool repeatedValue = false) {
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion("AC1024", true);
    bool written = writer->writeString(0, "SECTION")
        && writer->writeString(2, "HEADER")
        && writer->writeString(9, "$ACADVER")
        && writer->writeString(1, "AC1024")
        && writer->writeString(9, "$CEPSNTYPE")
        && writer->writeInt16(380, 0);
    if (handle != nullptr) {
        const auto writePlotStyleId = [&]() {
            return writer->writeString(9, "$CEPSNID")
                && (wrongCode ? writer->writeString(1, *handle)
                              : writer->writeString(390, *handle));
        };
        written = writePlotStyleId() && written;
        if (duplicate)
            written = writePlotStyleId() && written;
        if (repeatedValue && !wrongCode)
            written = writer->writeString(390, *handle) && written;
    }
    written = writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF") && written;
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

std::string dxfHeaderRepeatedGroupsInput(bool binary, bool duplicateVariable,
                                         bool repeatedGroup) {
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion("AC1024", true);
    bool written = writer->writeString(0, "SECTION")
        && writer->writeString(2, "HEADER")
        && writer->writeString(9, "$ACADVER")
        && writer->writeString(1, "AC1024")
        && writer->writeString(9, "$USERI1")
        && writer->writeInt16(70, 7);
    if (repeatedGroup)
        written = writer->writeInt16(70, 8) && written;
    if (duplicateVariable) {
        written = writer->writeString(9, "$USERI1")
            && writer->writeInt16(70, 8) && written;
    }
    written = writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF") && written;
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

std::string dxfHeaderUnknownVariablesInput(bool binary,
                                           bool compound = false,
                                           const char* pointer = nullptr,
                                           bool coordinate = false) {
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion("AC1024", true);
    bool written = writer->writeString(0, "SECTION")
        && writer->writeString(2, "HEADER")
        && writer->writeString(9, "$ACADVER")
        && writer->writeString(1, "AC1024")
        && writer->writeString(9, "$VENDOR_INT")
        && writer->writeInt32(90, 123456)
        && writer->writeString(9, "$VENDOR_REAL")
        && writer->writeDouble(40, 12.5)
        && writer->writeString(9, "$VENDOR_TEXT")
        && writer->writeUtf8String(1, "café")
        && writer->writeString(9, "$VENDOR_I16")
        && writer->writeInt16(70, 321)
        && writer->writeString(9, "$VENDOR_I16_MIN")
        && writer->writeInt16(70, (std::numeric_limits<std::int16_t>::min)())
        && writer->writeString(9, "$VENDOR_I16_RAWBITS")
        && writer->writeInt16(70,
            (std::numeric_limits<std::uint16_t>::max)())
        && writer->writeString(9, "$VENDOR_I64")
        && writer->writeInt64(160, INT64_C(1234567890123))
        && writer->writeString(9, "$VENDOR_BOOL")
        && writer->writeBool(290, true)
        && writer->writeString(9, "$VENDOR_BINARY")
        && writer->writeString(310, "A1B2C3")
        && writer->writeString(9, "$VENDOR_ARBITRARY")
        && writer->writeString(320, "A0")
        && writer->writeString(9, "$VENDOR_NULLREF")
        && writer->writeString(330, pointer == nullptr ? "0" : pointer);
    if (compound) {
        written = writer->writeString(9, "$VENDOR_COMPOUND")
            && writer->writeInt16(70, 7)
            && writer->writeDouble(40, 2.5) && written;
    }
    if (coordinate) {
        written = writer->writeString(9, "$VENDOR_COORD")
            && writer->writeDouble(10, 1.25) && written;
    }
    written = writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF") && written;
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

std::string dxfHeaderUnknownVariablesOutput(bool binary,
                                            DRW_Header& header) {
    if (!header.canWriteDxfUnknownHeaderVariables())
        return {};
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion("AC1024", true);
    bool written = writer->writeString(0, "SECTION");
    header.write(writer, DRW::AC1024);
    written = written && !writer->hasWriteError()
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF");
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

bool dxfHeaderUnknownStringIs(const DRW_Header& header, const char* key,
                              int code, const std::string& expected) {
    const auto found = header.vars.find(key);
    return found != header.vars.end() && found->second != nullptr
        && found->second->type() == DRW_Variant::STRING
        && found->second->code() == code
        && *found->second->content.s == expected;
}

bool dxfHeaderUnknownIntIs(const DRW_Header& header, const char* key,
                           int code, int expected) {
    const auto found = header.vars.find(key);
    return found != header.vars.end() && found->second != nullptr
        && found->second->type() == DRW_Variant::INTEGER
        && found->second->code() == code
        && found->second->i_val() == expected;
}

bool dxfHeaderUnknownInt64Is(const DRW_Header& header, const char* key,
                             int code, std::int64_t expected) {
    const auto found = header.vars.find(key);
    return found != header.vars.end() && found->second != nullptr
        && found->second->type() == DRW_Variant::INTEGER64
        && found->second->code() == code
        && found->second->i64_val() == expected;
}

bool dxfHeaderUnknownDoubleIs(const DRW_Header& header, const char* key,
                              int code, double expected) {
    const auto found = header.vars.find(key);
    return found != header.vars.end() && found->second != nullptr
        && found->second->type() == DRW_Variant::DOUBLE
        && found->second->code() == code
        && found->second->d_val() == expected;
}

bool dxfHeaderIntValueMatches(const DRW_Header& header, const char* key,
                              std::int32_t expected) {
    const auto found = header.vars.find(key);
    return found != header.vars.end() && found->second != nullptr
        && found->second->type() == DRW_Variant::INTEGER
        && found->second->code() == 70
        && found->second->i_val() == expected;
}

std::string dxfHeaderPlotStyleIdOutput(bool binary, DRW_Header& header) {
    if (!header.canWriteDxfPlotStyleId(DRW::AC1024))
        return {};
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion("AC1024", true);
    bool written = writer->writeString(0, "SECTION");
    header.write(writer, DRW::AC1024);
    written = written && !writer->hasWriteError()
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF");
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

bool dxfHeaderPlotStyleIdMatches(const DRW_Header& header, bool expectedPresent,
                                 std::uint64_t expectedHandle) {
    std::uint64_t handle = 0;
    bool present = false;
    return header.getDxfPlotStyleIdHandle(handle, present)
        && present == expectedPresent
        && (!present || handle == expectedHandle);
}

void testDxfHeaderPlotStyleId(TestContext& t) {
    for (const bool binary : {false, true}) {
        const std::string mode = binary ? "Binary" : "ASCII";
        const std::string nullHandle = "0000000000000000";
        const std::string sourceBytes =
            dxfHeaderPlotStyleIdInput(binary, &nullHandle);
        HeaderOrderCapture sourceCapture;
        const bool sourceRead = !sourceBytes.empty()
            && readHeaderOrderFile(sourceBytes, sourceCapture);
        t.expect(sourceRead && sourceCapture.lines.size() == 1
                     && dxfHeaderPlotStyleIdMatches(
                         sourceCapture.value, true, 0)
                     && sourceCapture.value.canWriteDxfPlotStyleId(
                         DRW::AC1024)
                     && !sourceCapture.value.canWriteDxfPlotStyleId(
                         DRW::AC1014),
                 (mode + " parses explicit null CEPSNID and following LINE")
                     .c_str());

        DRW_Header copied(sourceCapture.value);
        DRW_Header assigned;
        assigned = copied;
        DRW_Header moved(std::move(assigned));
        t.expect(dxfHeaderPlotStyleIdMatches(copied, true, 0)
                     && dxfHeaderPlotStyleIdMatches(moved, true, 0)
                     && moved.canWriteDxfPlotStyleId(DRW::AC1024),
                 (mode + " CEPSNID state survives copy and move").c_str());

        const std::string outputBytes =
            dxfHeaderPlotStyleIdOutput(binary, moved);
        HeaderOrderCapture outputCapture;
        const bool outputRead = !outputBytes.empty()
            && readHeaderOrderFile(outputBytes, outputCapture);
        t.expect(outputRead && outputCapture.lines.size() == 1
                     && dxfHeaderPlotStyleIdMatches(
                         outputCapture.value, true, 0),
                 (mode + " writes and reads back explicit null CEPSNID")
                     .c_str());

        const std::string absentBytes =
            dxfHeaderPlotStyleIdInput(binary, nullptr);
        HeaderOrderCapture absentCapture;
        const bool absentRead = !absentBytes.empty()
            && readHeaderOrderFile(absentBytes, absentCapture);
        const std::string absentOutputBytes = absentRead
            ? dxfHeaderPlotStyleIdOutput(binary, absentCapture.value)
            : std::string{};
        HeaderOrderCapture absentOutputCapture;
        const bool absentOutputRead = !absentOutputBytes.empty()
            && readHeaderOrderFile(absentOutputBytes, absentOutputCapture);
        t.expect(absentOutputRead && absentCapture.lines.size() == 1
                     && absentOutputCapture.lines.size() == 1
                     && dxfHeaderPlotStyleIdMatches(
                         absentOutputCapture.value, false, 0),
                 (mode + " preserves absent CEPSNID without synthesis")
                     .c_str());

        const std::string nonNullHandle = "A5";
        const std::string nonNullBytes =
            dxfHeaderPlotStyleIdInput(binary, &nonNullHandle);
        HeaderOrderCapture nonNullCapture;
        const bool nonNullRead = !nonNullBytes.empty()
            && readHeaderOrderFile(nonNullBytes, nonNullCapture);
        t.expect(nonNullRead && nonNullCapture.lines.size() == 1
                     && dxfHeaderPlotStyleIdMatches(
                         nonNullCapture.value, true, 0xA5u)
                     && nonNullCapture.value.canWriteDxfPlotStyleId(
                         DRW::AC1024),
                 (mode + " retains a valid non-null CEPSNID for graph-aware adapters")
                     .c_str());
        const std::string nonNullOutputBytes =
            dxfHeaderPlotStyleIdOutput(binary, nonNullCapture.value);
        HeaderOrderCapture nonNullOutputCapture;
        const bool nonNullOutputRead = !nonNullOutputBytes.empty()
            && readHeaderOrderFile(nonNullOutputBytes,
                                   nonNullOutputCapture);
        t.expect(nonNullOutputRead && nonNullOutputCapture.lines.size() == 1
                     && dxfHeaderPlotStyleIdMatches(
                         nonNullOutputCapture.value, true, 0xA5u),
                 (mode + " low-level HEADER writer retains non-null handle")
                     .c_str());

        for (int malformedKind = 0; malformedKind < 3; ++malformedKind) {
            const bool duplicate = malformedKind == 0;
            const bool wrongCode = malformedKind == 1;
            const bool repeatedValue = malformedKind == 2;
            const std::string malformedBytes = dxfHeaderPlotStyleIdInput(
                binary, &nullHandle, duplicate, wrongCode, repeatedValue);
            HeaderOrderCapture malformedCapture;
            const bool malformedRead = !malformedBytes.empty()
                && readHeaderOrderFile(malformedBytes, malformedCapture);
            t.expect(malformedRead && malformedCapture.lines.size() == 1
                         && !malformedCapture.value.canWriteDxfPlotStyleId(
                             DRW::AC1024),
                     (mode + " malformed CEPSNID grammar is readable but not writable")
                         .c_str());
            DRW_Header repaired(malformedCapture.value);
            repaired.clearDxfPlotStyleId();
            repaired.addStr("$CEPSNID", "0", 390);
            t.expect(repaired.canWriteDxfPlotStyleId(DRW::AC1024),
                     (mode + " explicit CEPSNID replacement repairs malformed state")
                         .c_str());
        }

        for (const std::string& malformedHandle :
             {std::string{}, std::string("G1"),
              std::string("10000000000000000")}) {
            const std::string malformedBytes =
                dxfHeaderPlotStyleIdInput(binary, &malformedHandle);
            HeaderOrderCapture malformedCapture;
            const bool malformedRead = !malformedBytes.empty()
                && readHeaderOrderFile(malformedBytes, malformedCapture);
            t.expect(!malformedRead,
                     (mode + " invalid CEPSNID handle lexeme is rejected")
                         .c_str());
        }

        for (const std::string& malformedHandle :
             {std::string{}, std::string("G1"),
              std::string("10000000000000000")}) {
            DRW_Header malformedModel;
            malformedModel.addStr("$CEPSNID", malformedHandle, 390);
            t.expect(!malformedModel.canWriteDxfPlotStyleId(DRW::AC1024),
                     (mode + " caller-provided invalid CEPSNID is refused")
                         .c_str());
            malformedModel.clearDxfPlotStyleId();
            malformedModel.addStr("$CEPSNID", "0", 390);
            t.expect(malformedModel.canWriteDxfPlotStyleId(DRW::AC1024),
                     (mode + " invalid caller CEPSNID can be explicitly repaired")
                         .c_str());
        }

        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const auto sourcePath = std::filesystem::temp_directory_path()
            / ("libdxfrw-header-cepsnid-" + std::to_string(nonce)
               + (binary ? "-binary-source.dxf" : "-ascii-source.dxf"));
        const auto destinationPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-header-cepsnid-" + std::to_string(nonce)
               + (binary ? "-binary-output.dxf" : "-ascii-output.dxf"));
        {
            std::ofstream output(sourcePath, std::ios::binary);
            output.write(nonNullBytes.data(),
                         static_cast<std::streamsize>(nonNullBytes.size()));
        }
        {
            std::ofstream sentinel(destinationPath, std::ios::binary);
            sentinel << "KEEP CEPSNID DESTINATION";
        }
        FixtureInterface importer;
        dx_data imported;
        const bool importedOk = importer.fileImport(
            sourcePath.u8string(), &imported, false);
        FixtureInterface exporter;
        const bool exported = importedOk && exporter.fileExport(
            destinationPath.u8string(), DRW::AC1024, binary,
            &imported, false);
        std::ifstream sentinelInput(destinationPath, std::ios::binary);
        const std::string sentinelBytes{
            std::istreambuf_iterator<char>(sentinelInput),
            std::istreambuf_iterator<char>()};
        t.expect(importedOk && !exported
                     && sentinelBytes == "KEEP CEPSNID DESTINATION",
                 (mode + " adapter refuses unclosed CEPSNID before publication")
                     .c_str());
        std::error_code error;
        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(destinationPath, error);
    }
}

void testDxfHeaderRepeatedGroups(TestContext& t) {
    for (const bool binary : {false, true}) {
        const std::string mode = binary ? "Binary" : "ASCII";
        const std::string uniqueBytes =
            dxfHeaderRepeatedGroupsInput(binary, false, false);
        HeaderOrderCapture uniqueCapture;
        const bool uniqueRead = !uniqueBytes.empty()
            && readHeaderOrderFile(uniqueBytes, uniqueCapture);
        t.expect(uniqueRead && uniqueCapture.lines.size() == 1
                     && dxfHeaderIntValueMatches(
                         uniqueCapture.value, "$USERI1", 7)
                     && uniqueCapture.value.canWriteDxfHeaderStructure(),
                 (mode + " unique HEADER variable remains writable")
                     .c_str());

        for (const auto& malformedKind : {std::string("duplicate variable"),
                                          std::string("repeated group")}) {
            const bool duplicateVariable = malformedKind == "duplicate variable";
            const std::string malformedBytes = dxfHeaderRepeatedGroupsInput(
                binary, duplicateVariable, !duplicateVariable);
            HeaderOrderCapture malformedCapture;
            const bool malformedRead = !malformedBytes.empty()
                && readHeaderOrderFile(malformedBytes, malformedCapture);
            t.expect(malformedRead && malformedCapture.lines.size() == 1
                         && dxfHeaderIntValueMatches(
                             malformedCapture.value, "$USERI1", 8)
                         && !malformedCapture.value.canWriteDxfHeaderStructure(),
                     (mode + " repeated HEADER " + malformedKind
                      + " is readable but not writable")
                         .c_str());

            DRW_Header copied(malformedCapture.value);
            DRW_Header moved(std::move(copied));
            t.expect(!moved.canWriteDxfHeaderStructure(),
                     (mode + " repeated-group refusal survives copy and move")
                         .c_str());
            t.expect(dxfHeaderPlotStyleIdOutput(binary, moved).empty(),
                     (mode + " direct HEADER writer refuses repeated groups")
                         .c_str());

            moved.addInt("$USERI1", 8, 70);
            moved.clearDxfHeaderStructureError();
            const std::string repairedBytes =
                dxfHeaderPlotStyleIdOutput(binary, moved);
            HeaderOrderCapture repairedCapture;
            t.expect(!repairedBytes.empty()
                         && readHeaderOrderFile(repairedBytes, repairedCapture)
                         && dxfHeaderIntValueMatches(
                             repairedCapture.value, "$USERI1", 8)
                         && repairedCapture.value.canWriteDxfHeaderStructure(),
                     (mode + " explicit value replacement repairs repeated groups")
                         .c_str());
        }

        const std::string malformedBytes =
            dxfHeaderRepeatedGroupsInput(binary, true, false);
        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const auto sourcePath = std::filesystem::temp_directory_path()
            / ("libdxfrw-header-repeat-" + std::to_string(nonce)
               + (binary ? "-binary-source.dxf" : "-ascii-source.dxf"));
        const auto destinationPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-header-repeat-" + std::to_string(nonce)
               + (binary ? "-binary-output.dxf" : "-ascii-output.dxf"));
        {
            std::ofstream output(sourcePath, std::ios::binary);
            output.write(malformedBytes.data(),
                         static_cast<std::streamsize>(malformedBytes.size()));
        }
        {
            std::ofstream sentinel(destinationPath, std::ios::binary);
            sentinel << "KEEP REPEATED HEADER DESTINATION";
        }
        FixtureInterface importer;
        dx_data imported;
        const bool importedOk = importer.fileImport(
            sourcePath.u8string(), &imported, false);
        FixtureInterface exporter;
        const bool refused = importedOk && !exporter.fileExport(
            destinationPath.u8string(), DRW::AC1024, binary,
            &imported, false);
        std::ifstream sentinelInput(destinationPath, std::ios::binary);
        const std::string sentinelBytes{
            std::istreambuf_iterator<char>(sentinelInput),
            std::istreambuf_iterator<char>()};
        t.expect(importedOk && refused
                     && !imported.headerC.canWriteDxfHeaderStructure()
                     && sentinelBytes == "KEEP REPEATED HEADER DESTINATION",
                 (mode + " adapter refuses repeated HEADER data before publication")
                     .c_str());

        imported.headerC.addInt("$USERI1", 8, 70);
        imported.headerC.clearDxfHeaderStructureError();
        const bool repairedExport = importedOk && exporter.fileExport(
            destinationPath.u8string(), DRW::AC1024, binary,
            &imported, false);
        std::ifstream repairedInput(destinationPath, std::ios::binary);
        const std::string repairedOutput{
            std::istreambuf_iterator<char>(repairedInput),
            std::istreambuf_iterator<char>()};
        FixtureInterface verifier;
        dx_data adapterReadback;
        const bool readbackOk = repairedExport && !repairedOutput.empty()
            && verifier.fileImport(destinationPath.u8string(),
                                  &adapterReadback, false);
        t.expect(readbackOk
                     && dxfHeaderIntValueMatches(
                         adapterReadback.headerC, "$USERI1", 8),
                 (mode + " same-adapter retry succeeds after explicit repair")
                     .c_str());
        std::error_code error;
        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(destinationPath, error);
    }
}

void testDxfHeaderUnknownVariables(TestContext& t) {
    t.expect(DRW_Header::isDxfCanonicalVariableName("$ACADVER")
                 && DRW_Header::isDxfCanonicalVariableName("ACADVER")
                 && DRW_Header::isDxfCanonicalVariableName("$HANDSEED")
                 && !DRW_Header::isDxfCanonicalVariableName("$VENDOR_TEXT")
                 && !DRW_Header::isDxfCanonicalVariableName("$acadver")
                 && !DRW_Header::isDxfCanonicalVariableName("$$ACADVER")
                 && !DRW_Header::isDxfCanonicalVariableName(""),
             "public canonical HEADER name query follows the shared inventory");
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::string mode = binary ? "Binary" : "ASCII";
        const std::string sourceBytes =
            dxfHeaderUnknownVariablesInput(binary);
        HeaderOrderCapture sourceCapture;
        const bool read = !sourceBytes.empty()
            && readHeaderOrderFile(sourceBytes, sourceCapture);
        const bool sourceValues = read && sourceCapture.lines.size() == 1
            && dxfHeaderUnknownIntIs(sourceCapture.value,
                                     "$VENDOR_INT", 90, 123456)
            && dxfHeaderUnknownDoubleIs(sourceCapture.value,
                                        "$VENDOR_REAL", 40, 12.5)
            && dxfHeaderUnknownStringIs(sourceCapture.value,
                                        "$VENDOR_TEXT", 1, "café")
            && dxfHeaderUnknownIntIs(sourceCapture.value,
                                     "$VENDOR_I16", 70, 321)
            && dxfHeaderUnknownIntIs(sourceCapture.value,
                                     "$VENDOR_I16_MIN", 70,
                                     (std::numeric_limits<std::int16_t>::min)())
            && dxfHeaderUnknownIntIs(sourceCapture.value,
                                     "$VENDOR_I16_RAWBITS", 70,
                                     binary ? -1
                                         : (std::numeric_limits<std::uint16_t>::max)())
            && dxfHeaderUnknownInt64Is(sourceCapture.value,
                                       "$VENDOR_I64", 160,
                                       INT64_C(1234567890123))
            && dxfHeaderUnknownIntIs(sourceCapture.value,
                                     "$VENDOR_BOOL", 290, 1)
            && dxfHeaderUnknownStringIs(sourceCapture.value,
                                        "$VENDOR_BINARY", 310, "A1B2C3")
            && dxfHeaderUnknownStringIs(sourceCapture.value,
                                        "$VENDOR_ARBITRARY", 320, "A0")
            && dxfHeaderUnknownStringIs(sourceCapture.value,
                                        "$VENDOR_NULLREF", 330, "0");
        t.expect(sourceValues
                     && sourceCapture.value.canWriteDxfHeaderStructure()
                     && sourceCapture.value.canWriteDxfUnknownHeaderVariables(),
                 (mode + " scalar unknown HEADER variables are retained by type")
                     .c_str());
        HeaderOrderCapture overBudgetCapture;
        t.expect(!readHeaderOrderFile(sourceBytes, overBudgetCapture, 0u),
                 (mode + " unknown HEADER names respect retained-byte budget")
                     .c_str());

        DRW_Header copied(sourceCapture.value);
        DRW_Header assigned;
        assigned = copied;
        DRW_Header moved(std::move(assigned));
        t.expect(dxfHeaderUnknownIntIs(moved, "$VENDOR_INT", 90, 123456)
                     && dxfHeaderUnknownStringIs(
                         moved, "$VENDOR_TEXT", 1, "café")
                     && moved.canWriteDxfUnknownHeaderVariables(),
                 (mode + " unknown HEADER values survive copy/assignment/move")
                     .c_str());

        const std::string outputBytes =
            dxfHeaderUnknownVariablesOutput(binary, moved);
        const std::string repeatedOutputBytes =
            dxfHeaderUnknownVariablesOutput(binary, moved);
        HeaderOrderCapture outputCapture;
        const bool outputRead = !outputBytes.empty()
            && readHeaderOrderFile(outputBytes, outputCapture);
        t.expect(outputRead && outputBytes == repeatedOutputBytes
                     && outputCapture.lines.size() == 1
                     && dxfHeaderUnknownIntIs(outputCapture.value,
                                              "$VENDOR_INT", 90, 123456)
                     && dxfHeaderUnknownDoubleIs(outputCapture.value,
                                                 "$VENDOR_REAL", 40, 12.5)
                     && dxfHeaderUnknownStringIs(outputCapture.value,
                                                 "$VENDOR_TEXT", 1, "café")
                     && dxfHeaderUnknownIntIs(outputCapture.value,
                                              "$VENDOR_I16", 70, 321)
                     && dxfHeaderUnknownIntIs(outputCapture.value,
                                              "$VENDOR_I16_MIN", 70,
                                              (std::numeric_limits<std::int16_t>::min)())
                     && dxfHeaderUnknownIntIs(outputCapture.value,
                                              "$VENDOR_I16_RAWBITS", 70,
                                              binary ? -1
                                                  : (std::numeric_limits<std::uint16_t>::max)())
                     && dxfHeaderUnknownInt64Is(
                         outputCapture.value, "$VENDOR_I64", 160,
                         INT64_C(1234567890123))
                     && dxfHeaderUnknownIntIs(outputCapture.value,
                                              "$VENDOR_BOOL", 290, 1)
                     && dxfHeaderUnknownStringIs(outputCapture.value,
                                                 "$VENDOR_BINARY", 310,
                                                 "A1B2C3")
                     && dxfHeaderUnknownStringIs(outputCapture.value,
                                                 "$VENDOR_ARBITRARY", 320,
                                                 "A0")
                     && dxfHeaderUnknownStringIs(outputCapture.value,
                                                 "$VENDOR_NULLREF", 330, "0"),
                 (mode + " unknown HEADER scalar values round-trip")
                     .c_str());
        DRW_Header customValueHeader(sourceCapture.value);
        customValueHeader.addCustomVar(
            "LOCAL_VENDOR", "caller-owned", 1);
        const std::string customValueBytes =
            dxfHeaderUnknownVariablesOutput(binary, customValueHeader);
        HeaderOrderCapture customValueCapture;
        t.expect(!customValueBytes.empty()
                     && readHeaderOrderFile(customValueBytes,
                                            customValueCapture)
                     && dxfHeaderUnknownStringIs(
                         customValueCapture.value, "$LOCAL_VENDOR", 1,
                         "caller-owned"),
                 (mode + " caller customVars are emitted as HEADER values")
                     .c_str());

        for (const auto& malformed : {
                 dxfHeaderUnknownVariablesInput(binary, true),
                 dxfHeaderUnknownVariablesInput(binary, false, "A0"),
                 dxfHeaderUnknownVariablesInput(binary, false, nullptr, true)}) {
            HeaderOrderCapture malformedCapture;
            const bool malformedRead = !malformed.empty()
                && readHeaderOrderFile(malformed, malformedCapture);
            t.expect(malformedRead && malformedCapture.lines.size() == 1
                         && !malformedCapture.value
                                .canWriteDxfUnknownHeaderVariables(),
                     (mode + " unknown compound/unsafe reference shape fails closed")
                         .c_str());
            t.expect(dxfHeaderUnknownVariablesOutput(
                         binary, malformedCapture.value).empty(),
                     (mode + " direct writer refuses unsupported unknown shape")
                         .c_str());
        }

        DRW_Header canonicalAlias;
        canonicalAlias.addCustomVar("$clayer", "shadow", 1);
        t.expect(!canonicalAlias.canWriteDxfUnknownHeaderVariables(),
                 (mode + " case-variant canonical name cannot shadow writer field")
                     .c_str());
        DRW_Header collision(sourceCapture.value);
        collision.addCustomVar("vendor_int", "shadow", 1);
        t.expect(!collision.canWriteDxfUnknownHeaderVariables(),
                 (mode + " dollar/bare aliases cannot emit duplicate names")
                     .c_str());
        DRW_Header malformedHandle;
        malformedHandle.addStr("$VENDOR_HANDLE", "not-hex", 330);
        t.expect(!malformedHandle.canWriteDxfUnknownHeaderVariables(),
                 (mode + " malformed unknown handle spelling is refused")
                     .c_str());
        DRW_Header outOfRangeInt16;
        outOfRangeInt16.addInt("$VENDOR_I16", 65536, 70);
        t.expect(!outOfRangeInt16.canWriteDxfUnknownHeaderVariables(),
                 (mode + " out-of-range unknown Int16 is refused in preflight")
                     .c_str());
        DRW_Header belowRangeInt16;
        belowRangeInt16.addInt("$VENDOR_I16", -32769, 70);
        t.expect(!belowRangeInt16.canWriteDxfUnknownHeaderVariables(),
                 (mode + " below-range unknown Int16 is refused in preflight")
                     .c_str());
        DRW_Header lineBreakValue;
        lineBreakValue.addStr("$VENDOR_TEXT", "first\nsecond", 1);
        t.expect(!lineBreakValue.canWriteDxfUnknownHeaderVariables(),
                 (mode + " unknown string cannot inject DXF record lines")
                     .c_str());

        const auto sourcePath = std::filesystem::temp_directory_path()
            / ("libdxfrw-header-unknown-" + std::to_string(nonce)
               + (binary ? "-binary-source.dxf" : "-ascii-source.dxf"));
        const auto destinationPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-header-unknown-" + std::to_string(nonce)
               + (binary ? "-binary-output.dxf" : "-ascii-output.dxf"));
        {
            std::ofstream output(sourcePath, std::ios::binary);
            output.write(sourceBytes.data(),
                         static_cast<std::streamsize>(sourceBytes.size()));
        }
        FixtureInterface importer;
        dx_data imported;
        const bool adapterRead = importer.fileImport(
            sourcePath.u8string(), &imported, false);
        FixtureInterface exporter;
        const bool adapterWritten = adapterRead && exporter.fileExport(
            destinationPath.u8string(), DRW::AC1024, binary,
            &imported, false);
        FixtureInterface verifier;
        dx_data importedAgain;
        const bool adapterReadback = adapterWritten
            && verifier.fileImport(destinationPath.u8string(),
                                   &importedAgain, false);
        t.expect(adapterReadback
                     && dxfHeaderUnknownIntIs(importedAgain.headerC,
                                              "$VENDOR_INT", 90, 123456)
                     && dxfHeaderUnknownStringIs(
                         importedAgain.headerC, "$VENDOR_TEXT", 1, "café"),
                 (mode + " adapter import/export retains unknown scalar values")
                     .c_str());

        const std::string unsafePointerBytes =
            dxfHeaderUnknownVariablesInput(binary, false, "A0");
        {
            std::ofstream output(sourcePath, std::ios::binary);
            output.write(unsafePointerBytes.data(),
                         static_cast<std::streamsize>(unsafePointerBytes.size()));
        }
        {
            std::ofstream sentinel(destinationPath, std::ios::binary);
            sentinel << "KEEP UNKNOWN HEADER DESTINATION";
        }
        FixtureInterface unsafeImporter;
        dx_data unsafeData;
        const bool unsafeRead = unsafeImporter.fileImport(
            sourcePath.u8string(), &unsafeData, false);
        FixtureInterface unsafeExporter;
        const bool unsafeWritten = unsafeRead && unsafeExporter.fileExport(
            destinationPath.u8string(), DRW::AC1024, binary,
            &unsafeData, false);
        std::ifstream sentinelInput(destinationPath, std::ios::binary);
        const std::string sentinelBytes{
            std::istreambuf_iterator<char>(sentinelInput),
            std::istreambuf_iterator<char>()};
        t.expect(unsafeRead && !unsafeWritten
                     && sentinelBytes == "KEEP UNKNOWN HEADER DESTINATION",
                 (mode + " adapter refuses unknown non-null refs before publication")
                     .c_str());
        std::error_code error;
        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(destinationPath, error);
    }
}

template <typename MakeSource, typename OutputPath, typename ReadBytes>
void verifyUcsOrthographicRefusalProfiles(
    TestContext& t, const DRW_UCS& sourceUcs,
    const dx_data& nonzero79Data, const MakeSource& makeSource,
    const OutputPath& outputPath, const ReadBytes& readBytes) {
    const auto expectRefused = [&](const char* label, DRW::Version version,
                                   const DRW_UCS& ucs) {
        const auto path = outputPath(label);
        const std::string sentinel = "keep prior UCS destination";
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output << sentinel;
        }
        FixtureInterface writer;
        dx_data source = makeSource(ucs);
        const bool written = writer.fileExport(
            path.string(), version, false, &source, false);
        t.expect(!written && readBytes(path) == sentinel, label);
    };
    DRW_UCS legacyOnly = sourceUcs;
    legacyOnly.name = "LEGACY_ONLY_ORIGIN";
    legacyOnly.orthographicOptions.clear();
    legacyOnly.orthoOrigin = DRW_Coord{1.0, 2.0, 3.0};
    legacyOnly.orthoType = 0;
    expectRefused("legacy-only UCS point without an option type preserves destination",
                  DRW::AC1027, legacyOnly);

    DRW_UCS conflictingMirror = sourceUcs;
    conflictingMirror.name = "CONFLICTING_UCS_MIRROR";
    conflictingMirror.orthoOrigin = DRW_Coord{9.0, 8.0, 7.0};
    expectRefused("conflicting UCS compatibility mirror preserves destination",
                  DRW::AC1027, conflictingMirror);
    expectRefused("older UCS target refuses unrepresentable option tuples atomically",
                  DRW::AC1014, sourceUcs);
    DRW_UCS unresolvedScalar79 = sourceUcs;
    unresolvedScalar79.name = "UNRESOLVED_SCALAR_79";
    unresolvedScalar79.orthoType = 2;
    expectRefused("unresolved nonzero UCS scalar 79 preserves destination",
                  DRW::AC1027, unresolvedScalar79);
    if (nonzero79Data.ucsList.size() == 1u)
        expectRefused(
            "parsed nonzero UCS scalar 79 refuses ambiguous re-export atomically",
            DRW::AC1027, nonzero79Data.ucsList.front());
    DRW_UCS unresolvedBase = sourceUcs;
    unresolvedBase.name = "UNRESOLVED_BASE_UCS";
    unresolvedBase.baseUcsHandle.ref = 0x703u;
    expectRefused("unresolved UCS base handle preserves destination",
                  DRW::AC1027, unresolvedBase);

    DRW_UCS tooMany = sourceUcs;
    tooMany.name = "TOO_MANY_UCS_OPTIONS";
    tooMany.orthographicOptions.assign(
        DRW_UCS::kMaxOrthographicOptions + 1u,
        DRW_UCSOrthoPoint{1, DRW_Coord{0.0, 0.0, 0.0}});
    tooMany.orthoOrigin = DRW_Coord{0.0, 0.0, 0.0};
    expectRefused("UCS orthographic option cap preserves destination",
                  DRW::AC1027, tooMany);
    DRW_UCS nonFiniteOption = sourceUcs;
    nonFiniteOption.name = "NONFINITE_UCS_OPTION";
    nonFiniteOption.orthographicOptions[1].point.x =
        std::numeric_limits<double>::quiet_NaN();
    expectRefused("non-finite UCS option refuses before destination replacement",
                  DRW::AC1027, nonFiniteOption);
}

void testUcsOrthographicOptions(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    std::vector<std::filesystem::path> outputs;
    struct Cleanup {
        std::vector<std::filesystem::path>& paths;
        ~Cleanup() {
            std::error_code error;
            for (const auto& path : paths)
                std::filesystem::remove(path, error);
        }
    } cleanup{outputs};
    const auto outputPath = [&outputs, nonce](const char* suffix) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-ucs-orthographic-" + std::to_string(nonce)
               + "-" + suffix + ".dxf");
        outputs.push_back(path);
        return path;
    };
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>{input},
                           std::istreambuf_iterator<char>{});
    };
    const auto makeSource = [](const DRW_UCS& ucs) {
        dx_data source;
        source.ucsList.push_back(ucs);
        return source;
    };
    DRW_UCS sourceUcs;
    sourceUcs.handle = 0x701u;
    sourceUcs.name = "ORTHO_OPTIONS";
    sourceUcs.orthoType = 0; // DXF group 79; distinct from each group 71.
    sourceUcs.orthographicOptions = {
        {5, DRW_Coord{1.25, 2.5, 3.75}},
        {2, DRW_Coord{-4.0, 5.5, 6.25}},
        {6, DRW_Coord{0.0, 0.0, 0.0}}
    };
    sourceUcs.orthoOrigin = sourceUcs.orthographicOptions.front().point;

    std::string asciiBytes;
    for (const bool binary : {false, true}) {
        const std::string mode = binary ? "binary" : "ascii";
        const auto path = outputPath(mode.c_str());
        FixtureInterface exporter;
        dx_data source = makeSource(sourceUcs);
        const bool written = exporter.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        const std::string bytes = readBytes(path);
        t.expect(written && !bytes.empty(),
                 ("UCS orthographic options export in " + mode).c_str());
        if (!binary)
            asciiBytes = bytes;

        FixtureInterface importer;
        dx_data imported;
        const bool read = written
            && importer.fileImport(path.string(), &imported, false);
        const auto found = std::find_if(
            imported.ucsList.begin(), imported.ucsList.end(),
            [](const DRW_UCS& value) {
                return value.name == "ORTHO_OPTIONS";
            });
        const bool valuesMatch = found != imported.ucsList.end()
            && found->orthoType == 0
            && found->orthographicOptions.size() == 3u
            && found->orthographicOptions[0].type == 5
            && found->orthographicOptions[0].point.x == 1.25
            && found->orthographicOptions[0].point.y == 2.5
            && found->orthographicOptions[0].point.z == 3.75
            && found->orthographicOptions[1].type == 2
            && found->orthographicOptions[1].point.x == -4.0
            && found->orthographicOptions[1].point.y == 5.5
            && found->orthographicOptions[1].point.z == 6.25
            && found->orthographicOptions[2].type == 6
            && found->orthographicOptions[2].point.x == 0.0
            && found->orthographicOptions[2].point.y == 0.0
            && found->orthographicOptions[2].point.z == 0.0
            && found->orthoOrigin.x == 1.25
            && found->orthoOrigin.y == 2.5
            && found->orthoOrigin.z == 3.75;
        t.expect(read && valuesMatch,
                 ("UCS option tuples, scalar 79, and first-point compatibility projection round-trip in "
                  + mode).c_str());
        if (found != imported.ucsList.end()) {
            DRW_UCS copied = *found;
            t.expect(copied.orthographicOptions.size()
                         == found->orthographicOptions.size()
                         && copied.orthographicOptions[0].type
                                == found->orthographicOptions[0].type
                         && copied.orthographicOptions[0].point.x
                                == found->orthographicOptions[0].point.x
                         && copied.orthographicOptions[0].point.y
                                == found->orthographicOptions[0].point.y
                         && copied.orthographicOptions[0].point.z
                                == found->orthographicOptions[0].point.z,
                     "UCS copy preserves repeated orthographic options");
            copied.reset();
            t.expect(copied.orthographicOptions.empty()
                         && copied.orthoOrigin.x == 0.0
                         && copied.orthoOrigin.y == 0.0
                         && copied.orthoOrigin.z == 0.0,
                     "UCS reset clears options and legacy projection");
        }
    }

    const auto ucsRecord = [](const std::string& bytes) {
        const std::size_t start = bytes.find("0\nUCS\n");
        if (start == std::string::npos)
            return std::string{};
        const std::size_t end = bytes.find("0\nENDTAB\n", start);
        return end == std::string::npos
            ? std::string{} : bytes.substr(start, end - start);
    };
    const std::string asciiUcs = ucsRecord(asciiBytes);
    const auto trimLine = [](const std::string& line) {
        const std::size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos)
            return std::string{};
        const std::size_t last = line.find_last_not_of(" \t\r");
        return line.substr(first, last - first + 1u);
    };
    struct AsciiTag {
        std::string code;
        std::string value;
        std::size_t codeStart;
        std::size_t valueStart;
        std::size_t afterValue;
    };
    const auto scanTags = [&trimLine](const std::string& bytes,
                                      std::size_t start,
                                      std::size_t end) {
        std::vector<AsciiTag> tags;
        if (start == std::string::npos || end == std::string::npos
            || start >= end)
            return tags;
        std::size_t position = start;
        while (position < end) {
            const std::size_t codeEnd = bytes.find('\n', position);
            if (codeEnd == std::string::npos || codeEnd >= end)
                break;
            const std::size_t valueStart = codeEnd + 1u;
            const std::size_t valueEnd = bytes.find('\n', valueStart);
            if (valueEnd == std::string::npos || valueEnd >= end)
                break;
            tags.push_back(AsciiTag{
                trimLine(bytes.substr(position, codeEnd - position)),
                trimLine(bytes.substr(valueStart, valueEnd - valueStart)),
                position, valueStart, valueEnd + 1u});
            position = valueEnd + 1u;
        }
        return tags;
    };
    const auto findTag = [](const std::vector<AsciiTag>& tags,
                            const std::string& code,
                            const std::string& value) {
        for (std::size_t index = 0; index < tags.size(); ++index) {
            if (tags[index].code == code && tags[index].value == value)
                return index;
        }
        return tags.size();
    };
    const auto recordBounds = [](const std::string& bytes) {
        const std::size_t start = bytes.find("0\nUCS\n");
        const std::size_t end = start == std::string::npos
            ? std::string::npos : bytes.find("0\nENDTAB\n", start);
        return std::make_pair(start, end);
    };
    const auto asciiBounds = recordBounds(asciiBytes);
    const std::vector<AsciiTag> asciiTags =
        scanTags(asciiBytes, asciiBounds.first, asciiBounds.second);
    const std::size_t scalar79Index = findTag(asciiTags, "79", "0");
    const std::size_t firstOptionIndex = findTag(asciiTags, "71", "5");
    const std::vector<std::pair<std::string, std::string>> firstOption{
        {"71", "5"}, {"13", "1.25"}, {"23", "2.5"}, {"33", "3.75"}};
    const std::vector<std::pair<std::string, std::string>> secondOption{
        {"71", "2"}, {"13", "-4"}, {"23", "5.5"}, {"33", "6.25"}};
    const auto hasSequence = [](const std::vector<AsciiTag>& tags,
                                std::size_t start,
                                const std::vector<std::pair<std::string,
                                                            std::string>>& sequence) {
        if (start == tags.size() || sequence.size() > tags.size() - start)
            return false;
        for (std::size_t offset = 0; offset < sequence.size(); ++offset) {
            if (tags[start + offset].code != sequence[offset].first
                || tags[start + offset].value != sequence[offset].second)
                return false;
        }
        return true;
    };
    const std::size_t secondOptionIndex = findTag(asciiTags, "71", "2");
    t.expect(!asciiUcs.empty() && scalar79Index < firstOptionIndex
                 && hasSequence(asciiTags, firstOptionIndex, firstOption)
                 && hasSequence(asciiTags, secondOptionIndex, secondOption),
             "UCS writer emits group 79 separately and preserves ordered 71/13/23/33 tuples");

    // Group 79 may occur before or after the repeated option tuples. Move the
    // generated scalar to the end of this UCS record to exercise the latter.
    std::string scalarAfterInput = asciiBytes;
    const auto scalarBounds = recordBounds(scalarAfterInput);
    const std::vector<AsciiTag> scalarTags = scanTags(
        scalarAfterInput, scalarBounds.first, scalarBounds.second);
    const std::size_t scalarIndex = findTag(scalarTags, "79", "0");
    bool movedScalar = scalarIndex != scalarTags.size();
    if (movedScalar) {
        const AsciiTag& tag = scalarTags[scalarIndex];
        const std::string scalar = scalarAfterInput.substr(
            tag.codeStart, tag.afterValue - tag.codeStart);
        scalarAfterInput.erase(tag.codeStart, tag.afterValue - tag.codeStart);
        const std::size_t newEnd = scalarAfterInput.find(
            "0\nENDTAB\n", scalarBounds.first);
        movedScalar = newEnd != std::string::npos;
        if (movedScalar)
            scalarAfterInput.insert(newEnd, scalar);
    }
    FixtureInterface scalarAfterImporter;
    dx_data scalarAfterData;
    const bool scalarAfterRead = movedScalar
        && importTemporaryDxf(
            ("ucs-79-after-" + std::to_string(nonce)).c_str(),
            scalarAfterInput, scalarAfterImporter, scalarAfterData);
    t.expect(scalarAfterRead && scalarAfterData.ucsList.size() == 1u
                 && scalarAfterData.ucsList.front().orthoType == 0
                 && scalarAfterData.ucsList.front().orthographicOptions.size() == 3u,
             "UCS scalar group 79 after options does not overwrite option types");

    // Every documented option is a selector plus a complete XYZ point.
    // Missing components and duplicate coordinates must not publish a UCS.
    for (const std::pair<std::string, std::string>& component : {
             std::make_pair(std::string("13"), std::string("1.25")),
             std::make_pair(std::string("23"), std::string("2.5")),
             std::make_pair(std::string("33"), std::string("3.75"))}) {
        std::string incompleteInput = asciiBytes;
        const auto bounds = recordBounds(incompleteInput);
        const std::vector<AsciiTag> tags = scanTags(
            incompleteInput, bounds.first, bounds.second);
        const std::size_t optionIndex = findTag(tags, "71", "5");
        std::size_t componentIndex = tags.size();
        if (optionIndex != tags.size()) {
            for (std::size_t index = optionIndex + 1u;
                 index < tags.size() && tags[index].code != "71"; ++index) {
                if (tags[index].code == component.first
                    && tags[index].value == component.second) {
                    componentIndex = index;
                    break;
                }
            }
        }
        const bool removedComponent = componentIndex != tags.size();
        if (removedComponent) {
            const AsciiTag& tag = tags[componentIndex];
            incompleteInput.erase(tag.codeStart,
                                  tag.afterValue - tag.codeStart);
        }
        FixtureInterface incompleteImporter;
        dx_data incompleteData;
        const bool incompleteRead = removedComponent
            && importTemporaryDxf(
                ("ucs-incomplete-option-" + std::to_string(nonce) + "-"
                 + component.first).c_str(),
                incompleteInput, incompleteImporter, incompleteData);
        t.expect(!incompleteRead && incompleteData.ucsList.empty(),
                 "partial UCS orthographic XYZ tuple refuses before callback");
    }

    std::string duplicateInput = asciiBytes;
    const auto duplicateBounds = recordBounds(duplicateInput);
    const std::vector<AsciiTag> duplicateTags = scanTags(
        duplicateInput, duplicateBounds.first, duplicateBounds.second);
    const std::size_t firstXIndex = findTag(duplicateTags, "13", "1.25");
    const bool insertedDuplicate = firstXIndex != duplicateTags.size();
    if (insertedDuplicate)
        duplicateInput.insert(duplicateTags[firstXIndex].afterValue, "13\n9\n");
    FixtureInterface duplicateImporter;
    dx_data duplicateData;
    const bool duplicateRead = insertedDuplicate
        && importTemporaryDxf(
            ("ucs-duplicate-option-coordinate-" + std::to_string(nonce)).c_str(),
            duplicateInput, duplicateImporter, duplicateData);
    t.expect(!duplicateRead && duplicateData.ucsList.empty(),
             "duplicate UCS option coordinate refuses without partial UCS publication");

    std::string coordinateWithoutSelector = asciiBytes;
    const auto unpairedBounds = recordBounds(coordinateWithoutSelector);
    const std::vector<AsciiTag> unpairedTags = scanTags(
        coordinateWithoutSelector, unpairedBounds.first, unpairedBounds.second);
    const std::size_t selectorIndex = findTag(unpairedTags, "71", "5");
    const bool removedSelector = selectorIndex != unpairedTags.size();
    if (removedSelector)
        coordinateWithoutSelector.erase(
            unpairedTags[selectorIndex].codeStart,
            unpairedTags[selectorIndex].afterValue
                - unpairedTags[selectorIndex].codeStart);
    FixtureInterface unpairedCoordinateImporter;
    dx_data unpairedCoordinateData;
    const bool unpairedCoordinateRead = removedSelector
        && importTemporaryDxf(
            ("ucs-coordinate-without-selector-" + std::to_string(nonce)).c_str(),
            coordinateWithoutSelector, unpairedCoordinateImporter,
            unpairedCoordinateData);
    t.expect(!unpairedCoordinateRead && unpairedCoordinateData.ucsList.empty(),
             "UCS orthographic point without selector refuses before callback");

    for (const char* invalidType : {"0", "7", "32768"}) {
        std::string invalidTypeInput = asciiBytes;
        const auto typeBounds = recordBounds(invalidTypeInput);
        const std::vector<AsciiTag> typeTags = scanTags(
            invalidTypeInput, typeBounds.first, typeBounds.second);
        const std::size_t typeIndex = findTag(typeTags, "71", "5");
        const bool changedType = typeIndex != typeTags.size();
        if (changedType)
            invalidTypeInput.replace(
                typeTags[typeIndex].valueStart,
                typeTags[typeIndex].afterValue - typeTags[typeIndex].valueStart - 1u,
                invalidType);
        FixtureInterface invalidTypeImporter;
        dx_data invalidTypeData;
        const bool invalidTypeRead = changedType
            && importTemporaryDxf(
                ("ucs-invalid-type-" + std::to_string(nonce) + "-"
                 + invalidType).c_str(),
                invalidTypeInput, invalidTypeImporter, invalidTypeData);
        t.expect(!invalidTypeRead && invalidTypeData.ucsList.empty(),
                 "unsupported UCS orthographic selector refuses before callback");
    }

    std::string nonFiniteInput = asciiBytes;
    const auto nonFiniteBounds = recordBounds(nonFiniteInput);
    const std::vector<AsciiTag> finiteTags = scanTags(
        nonFiniteInput, nonFiniteBounds.first, nonFiniteBounds.second);
    const std::size_t finiteXIndex = findTag(finiteTags, "13", "1.25");
    const bool changedCoordinate = finiteXIndex != finiteTags.size();
    if (changedCoordinate)
        nonFiniteInput.replace(
            finiteTags[finiteXIndex].valueStart,
            finiteTags[finiteXIndex].afterValue
                - finiteTags[finiteXIndex].valueStart - 1u,
            "nan");
    FixtureInterface nonFiniteImporter;
    dx_data nonFiniteData;
    const bool nonFiniteRead = changedCoordinate
        && importTemporaryDxf(
            ("ucs-nonfinite-coordinate-" + std::to_string(nonce)).c_str(),
            nonFiniteInput, nonFiniteImporter, nonFiniteData);
    t.expect(!nonFiniteRead && nonFiniteData.ucsList.empty(),
             "non-finite UCS option coordinate refuses before callback");

    std::string nonzero79Input = asciiBytes;
    const auto nonzero79Bounds = recordBounds(nonzero79Input);
    const std::vector<AsciiTag> nonzero79Tags = scanTags(
        nonzero79Input, nonzero79Bounds.first, nonzero79Bounds.second);
    const std::size_t zero79Index = findTag(nonzero79Tags, "79", "0");
    const bool changed79 = zero79Index != nonzero79Tags.size();
    if (changed79)
        nonzero79Input.replace(
            nonzero79Tags[zero79Index].valueStart,
            nonzero79Tags[zero79Index].afterValue
                - nonzero79Tags[zero79Index].valueStart - 1u,
            "2");
    FixtureInterface nonzero79Importer;
    dx_data nonzero79Data;
    const bool nonzero79Read = changed79
        && importTemporaryDxf(
            ("ucs-nonzero-79-" + std::to_string(nonce)).c_str(),
            nonzero79Input, nonzero79Importer, nonzero79Data);
    t.expect(nonzero79Read && nonzero79Data.ucsList.size() == 1u
                 && nonzero79Data.ucsList.front().orthoType == 2
                 && nonzero79Data.ucsList.front().orthographicOptions.size() == 3u,
             "nonzero UCS scalar 79 remains distinct from repeated option selectors");

    DRW_UCS noOptions;
    noOptions.handle = 0x702u;
    noOptions.name = "NO_ORTHO_OPTIONS";
    const auto noOptionsPath = outputPath("no-options");
    FixtureInterface noOptionsWriter;
    dx_data noOptionsData = makeSource(noOptions);
    const bool noOptionsWritten = noOptionsWriter.fileExport(
        noOptionsPath.string(), DRW::AC1027, false, &noOptionsData, false);
    const std::string noOptionsRecord = ucsRecord(readBytes(noOptionsPath));
    t.expect(noOptionsWritten && !noOptionsRecord.empty()
                 && noOptionsRecord.find("71\n") == std::string::npos
                 && noOptionsRecord.find("13\n") == std::string::npos
                 && noOptionsRecord.find("23\n") == std::string::npos
                 && noOptionsRecord.find("33\n") == std::string::npos,
             "UCS with no option vector emits no unpaired orthographic point");

    verifyUcsOrthographicRefusalProfiles(
        t, sourceUcs, nonzero79Data, makeSource, outputPath,
        readBytes);
}

class CapturedLinearDimension : public DRW_DimLinear {
public:
    explicit CapturedLinearDimension(const DRW_DimLinear& value)
        : DRW_DimLinear(value) {}

    DRW_Coord auxiliaryPoint15() const { return getPt5(); }
};

class LegacyDimensionOrderCapture final : public dx_iface {
public:
    LegacyDimensionOrderCapture() {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    std::vector<CapturedLinearDimension> dimensions;
    std::vector<DRW_Line> lines;

    void addDimLinear(const DRW_DimLinear* value) override {
        if (value != nullptr)
            dimensions.emplace_back(*value);
    }

    void addLine(const DRW_Line& value) override {
        lines.push_back(value);
    }

private:
    dx_data data_;
};

std::string legacyDimensionOrderInput(bool pointsBeforeType) {
    std::ostringstream bytes;
    const auto tag = [&bytes](int code, const char* value) {
        bytes << code << '\n' << value << '\n';
    };
    const auto dimensionPoints = [&tag]() {
        tag(13, "13.25"); tag(23, "23.5"); tag(33, "33.75");
        tag(14, "14.25"); tag(24, "24.5"); tag(34, "34.75");
        tag(15, "15.25"); tag(25, "25.5"); tag(35, "35.75");
    };

    tag(0, "SECTION"); tag(2, "HEADER");
    tag(9, "$ACADVER"); tag(1, "AC1009");
    tag(0, "ENDSEC");
    tag(0, "SECTION"); tag(2, "ENTITIES");
    tag(0, "DIMENSION"); tag(8, "0"); tag(2, "*D1");
    tag(3, "STANDARD");
    if (pointsBeforeType)
        dimensionPoints();
    tag(70, "0");
    if (!pointsBeforeType)
        dimensionPoints();
    tag(0, "LINE"); tag(8, "0");
    tag(10, "101"); tag(20, "102"); tag(30, "103");
    tag(11, "104"); tag(21, "105"); tag(31, "106");
    tag(0, "ENDSEC"); tag(0, "EOF");
    return bytes.str();
}

void testLegacyDimensionPointOrder(TestContext& t) {
    for (const bool pointsBeforeType : {true, false}) {
        LegacyDimensionOrderCapture capture;
        dxfRW reader(nullptr);
        std::string input = legacyDimensionOrderInput(pointsBeforeType);
        const bool read = reader.readAscii(&capture, false, input);
        const std::string order = pointsBeforeType ? "before" : "after";
        t.expect(read && capture.dimensions.size() == 1,
                 ("AC1009 DIMENSION with points " + order
                  + " group70 dispatches as linear").c_str());
        t.expect(read && capture.dimensions.size() == 1
                     && capture.dimensions.front().type == 0
                     && capture.dimensions.front().getDef1Point().x == 13.25
                     && capture.dimensions.front().getDef1Point().y == 23.5
                     && capture.dimensions.front().getDef1Point().z == 33.75
                     && capture.dimensions.front().getDef2Point().x == 14.25
                     && capture.dimensions.front().getDef2Point().y == 24.5
                     && capture.dimensions.front().getDef2Point().z == 34.75
                     && capture.dimensions.front().auxiliaryPoint15().x == 15.25
                     && capture.dimensions.front().auxiliaryPoint15().y == 25.5
                     && capture.dimensions.front().auxiliaryPoint15().z == 35.75,
                 ("AC1009 DIMENSION retains reordered 13/14/15 coordinates "
                  + order + " group70").c_str());
        t.expect(read && capture.lines.size() == 1
                     && capture.lines.front().basePoint.x == 101.0
                     && capture.lines.front().basePoint.z == 103.0
                     && capture.lines.front().secPoint.x == 104.0
                     && capture.lines.front().secPoint.z == 106.0,
                 ("AC1009 DIMENSION group order preserves following LINE "
                  + order + " group70").c_str());
    }
}

enum class DimensionDstyleControlMode {
    Valid,
    DuplicateKnownVariable,
    WrongKnownValueType,
    WrongMarkerGroupCode
};

std::string dimensionDstyleInput(bool binary,
                                 DimensionDstyleControlMode mode) {
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion("AC1024", true);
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
    string(9, "$ACADVER"); string(1, "AC1024");
    string(0, "ENDSEC");
    string(0, "SECTION"); string(2, "ENTITIES");
    string(0, "DIMENSION"); string(8, "0"); string(2, "*D1");
    string(3, "STANDARD"); integer(70, 0);
    // Legacy direct groups are deliberately different. A valid canonical
    // DSTYLE override wins; an invalid subsection leaves these values intact.
    number(43, 9.0); number(44, 8.0); number(45, 7.0);
    integer(76, 0); integer(77, 0); integer(78, 1);
    integer(79, 0);
    string(1001, "ACAD");
    string(mode == DimensionDstyleControlMode::WrongMarkerGroupCode
               ? 1003 : 1000,
           "DSTYLE");
    string(1002, "{");
    if (mode == DimensionDstyleControlMode::Valid) {
        integer(1070, 999); number(1040, 42.0); // retained unknown pair
        integer(1070, 47); number(1040, 0.25);
        integer(1070, 48); number(1040, 0.5);
        integer(1070, 71); integer(1070, 1);
        integer(1070, 72); integer(1070, 1);
        integer(1070, 146); number(1040, 1.75);
        integer(1070, 272); integer(1070, 4);
        integer(1070, 274); integer(1070, 3);
        integer(1070, 279); integer(1070, 2);
        integer(1070, 283); integer(1070, 1);
        integer(1070, 284); integer(1070, 5);
        integer(1070, 285); integer(1070, 6);
        integer(1070, 286); integer(1070, 7);
    } else if (mode == DimensionDstyleControlMode::DuplicateKnownVariable) {
        integer(1070, 47); number(1040, 0.25);
        integer(1070, 47); number(1040, 0.75);
    } else if (mode == DimensionDstyleControlMode::WrongKnownValueType) {
        integer(1070, 47); integer(1070, 2); // 47 requires a real (1040)
    } else {
        integer(1070, 47); number(1040, 0.25);
    }
    string(1002, "}");
    string(0, "LINE"); string(8, "0");
    number(10, 101.0); number(20, 102.0); number(30, 103.0);
    number(11, 104.0); number(21, 105.0); number(31, 106.0);
    string(0, "ENDSEC"); string(0, "EOF");
    return bytes.str();
}

bool dstyleRawSequenceMatches(
    const DRW_Dimension& dimension, DimensionDstyleControlMode mode) {
    std::vector<int> expected{1001, 1000, 1002};
    if (mode == DimensionDstyleControlMode::WrongMarkerGroupCode)
        expected[1] = 1003;
    if (mode == DimensionDstyleControlMode::Valid) {
        expected.insert(expected.end(), {1070, 1040});
        for (int i = 0; i < 12; ++i)
            expected.insert(expected.end(), {1070, i == 0 || i == 1
                || i == 4 ? 1040 : 1070});
    } else if (mode == DimensionDstyleControlMode::DuplicateKnownVariable) {
        expected.insert(expected.end(), {1070, 1040, 1070, 1040});
    } else if (mode == DimensionDstyleControlMode::WrongKnownValueType) {
        expected.insert(expected.end(), {1070, 1070});
    } else {
        expected.insert(expected.end(), {1070, 1040});
    }
    expected.push_back(1002);
    if (dimension.extData.size() != expected.size())
        return false;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (dimension.extData[i] == nullptr
            || dimension.extData[i]->code() != expected[i])
            return false;
    }
    const auto stringAt = [&dimension](std::size_t index,
                                       const char* value) {
        return index < dimension.extData.size()
            && dimension.extData[index] != nullptr
            && dimension.extData[index]->type() == DRW_Variant::STRING
            && dimension.extData[index]->content.s != nullptr
            && *dimension.extData[index]->content.s == value;
    };
    if (!stringAt(0, "ACAD") || !stringAt(1, "DSTYLE")
        || !stringAt(2, "{")
        || !stringAt(dimension.extData.size() - 1u, "}"))
        return false;

    const auto integerAt = [&dimension](std::size_t index, int expected) {
        return index < dimension.extData.size()
            && dimension.extData[index] != nullptr
            && dimension.extData[index]->type() == DRW_Variant::INTEGER
            && dimension.extData[index]->i_val() == expected;
    };
    const auto realAt = [&dimension](std::size_t index, double expected) {
        return index < dimension.extData.size()
            && dimension.extData[index] != nullptr
            && dimension.extData[index]->type() == DRW_Variant::DOUBLE
            && dimension.extData[index]->d_val() == expected;
    };
    if (mode == DimensionDstyleControlMode::Valid) {
        const std::array<std::pair<std::size_t, double>, 4> realValues = {{
            {4u, 42.0}, {6u, 0.25}, {8u, 0.5}, {14u, 1.75}
        }};
        const std::array<std::pair<std::size_t, int>, 22> integerValues = {{
            {3u, 999}, {5u, 47}, {7u, 48}, {9u, 71}, {10u, 1},
            {11u, 72}, {12u, 1}, {13u, 146}, {15u, 272}, {16u, 4},
            {17u, 274}, {18u, 3}, {19u, 279}, {20u, 2}, {21u, 283},
            {22u, 1}, {23u, 284}, {24u, 5}, {25u, 285}, {26u, 6},
            {27u, 286}, {28u, 7}
        }};
        for (const auto& value : integerValues) {
            if (!integerAt(value.first, value.second))
                return false;
        }
        for (const auto& value : realValues) {
            if (!realAt(value.first, value.second))
                return false;
        }
        return true;
    }
    if (mode == DimensionDstyleControlMode::DuplicateKnownVariable) {
        return integerAt(3u, 47) && realAt(4u, 0.25)
            && integerAt(5u, 47) && realAt(6u, 0.75);
    }
    if (mode == DimensionDstyleControlMode::WrongMarkerGroupCode)
        return integerAt(3u, 47) && realAt(4u, 0.25);
    return integerAt(3u, 47) && integerAt(4u, 2);
}

void testDimensionDstyleRead(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        for (const DimensionDstyleControlMode mode : {
                 DimensionDstyleControlMode::Valid,
                 DimensionDstyleControlMode::DuplicateKnownVariable,
                 DimensionDstyleControlMode::WrongKnownValueType,
                 DimensionDstyleControlMode::WrongMarkerGroupCode}) {
            const std::string suffix = binary ? "binary" : "ascii";
            const std::string profile =
                mode == DimensionDstyleControlMode::Valid ? "valid"
                : mode == DimensionDstyleControlMode::DuplicateKnownVariable
                    ? "duplicate"
                : mode == DimensionDstyleControlMode::WrongKnownValueType
                    ? "wrong-type" : "wrong-marker-code";
            const std::filesystem::path path =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-dstyle-" + std::to_string(nonce) + "-"
                   + suffix + "-" + profile + ".dxf");
            const std::string input = dimensionDstyleInput(binary, mode);
            {
                std::ofstream output(path, std::ios::binary);
                output.write(input.data(),
                             static_cast<std::streamsize>(input.size()));
            }
            LegacyDimensionOrderCapture capture;
            dxfRW reader(path.string().c_str());
            const bool read = reader.read(&capture, false);
            std::error_code cleanupError;
            std::filesystem::remove(path, cleanupError);

            const std::string prefix = binary ? "Binary" : "ASCII";
            t.expect(read && capture.dimensions.size() == 1u,
                     (prefix + " DSTYLE control parses one DIMENSION: "
                      + profile).c_str());
            t.expect(read && capture.lines.size() == 1u
                         && capture.lines.front().basePoint.x == 101.0
                         && capture.lines.front().basePoint.z == 103.0
                         && capture.lines.front().secPoint.x == 104.0
                         && capture.lines.front().secPoint.z == 106.0,
                     (prefix + " DSTYLE parse preserves following LINE: "
                      + profile).c_str());
            if (!read || capture.dimensions.size() != 1u)
                continue;

            const CapturedLinearDimension& dimension =
                capture.dimensions.front();
            t.expect(dstyleRawSequenceMatches(dimension, mode),
                     (prefix + " DSTYLE keeps ordered raw XDATA intact: "
                      + profile).c_str());
            t.expect(DxfDimensionDstyleTestAccess::matches(
                         dimension,
                         mode == DimensionDstyleControlMode::Valid),
                     mode == DimensionDstyleControlMode::Valid
                         ? (prefix + " DSTYLE projects all modeled overrides "
                            "over legacy direct groups").c_str()
                         : (prefix + " malformed DSTYLE is atomic and leaves "
                            "legacy fields intact").c_str());
        }
    }
}
}
