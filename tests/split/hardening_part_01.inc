#line 1919 "tests/hardening_tests.cpp"
namespace {
void testDxfMeasurementHeaderDomain(TestContext& t) {
    const auto makeWriter = [](bool binary, std::ostream* output) {
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(output));
        writer->setVersion("AC1027", true);
        return writer;
    };
    const auto emitHeader = [](const std::unique_ptr<dxfWriter>& writer,
                               DRW_Header& header) {
        DxfWriterRecordScope record(*writer);
        header.write(writer, DRW::AC1027);
        return !writer->hasWriteError() && record.commit();
    };
    const auto readMeasurement = [](const std::string& bytes, bool binary,
                                     bool& found, int& value) {
        found = false;
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        bool expectingValue = false;
        int code = 0;
        while (reader->readRec(&code)) {
            if (expectingValue) {
                if (code != 70)
                    return false;
                value = reader->getInt32();
                found = true;
                return true;
            }
            if (code == 9)
                expectingValue = reader->getString() == "$MEASUREMENT";
        }
        return true;
    };

    for (const bool binary : {false, true}) {
        for (const int validValue : {0, 1}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
            DRW_Header header;
            header.addInt("$MEASUREMENT", validValue, 70);
            bool found = false;
            int parsedValue = -1;
            t.expect(emitHeader(writer, header)
                         && readMeasurement(output.str(), binary, found,
                                            parsedValue)
                         && found && parsedValue == validValue,
                     "MEASUREMENT imperial/metric values round-trip in ASCII/Binary DXF");
        }

        std::ostringstream absentOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> absentWriter = makeWriter(
            binary, &absentOutput);
        DRW_Header absent;
        bool absentFound = true;
        int absentValue = -1;
        t.expect(emitHeader(absentWriter, absent)
                     && readMeasurement(absentOutput.str(), binary,
                                        absentFound, absentValue)
                     && !absentFound,
                 "absent MEASUREMENT remains absent and is not inferred from INSUNITS");

        for (const int invalidValue : {-1, 2, 4,
                                       (std::numeric_limits<int>::max)()}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
            DRW_Header header;
            header.addInt("$MEASUREMENT", invalidValue, 70);
            t.expect(!emitHeader(writer, header) && output.str().empty(),
                     "out-of-domain MEASUREMENT value is atomically refused");
        }

        const auto refuses = [&](DRW_Header& header) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
            return !emitHeader(writer, header) && output.str().empty();
        };
        DRW_Header wrongType;
        wrongType.addStr("$MEASUREMENT", "1", 1);
        t.expect(refuses(wrongType),
                 "MEASUREMENT wrong variant type is refused");
        DRW_Header wrongGroup;
        wrongGroup.addInt("$MEASUREMENT", 1, 90);
        t.expect(refuses(wrongGroup),
                 "MEASUREMENT wrong group code is refused");
        DRW_Header duplicateAliases;
        duplicateAliases.addInt("$MEASUREMENT", 0, 70);
        duplicateAliases.addInt("MEASUREMENT", 1, 70);
        t.expect(refuses(duplicateAliases),
                 "MEASUREMENT dollar/bare aliases are refused together");
        DRW_Header lowercaseAlias;
        lowercaseAlias.addInt("$measurement", 1, 70);
        t.expect(refuses(lowercaseAlias),
                 "case-folded MEASUREMENT alias cannot duplicate the canonical field");

        std::ostringstream source(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> sourceWriter = makeWriter(binary, &source);
        t.expect(sourceWriter->writeString(9, "$MEASUREMENT")
                     && sourceWriter->writeInt16(70, 4),
                 "out-of-domain MEASUREMENT source is encoded");
        std::istringstream sourceInput(source.str(),
                                       std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> sourceReader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&sourceInput))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&sourceInput));
        sourceReader->setVersion("AC1027", true);
        ExposedHeader parsedHeader;
        int code = 0;
        bool parsedOk = true;
        while (sourceReader->readRec(&code))
            parsedOk = parsedHeader.parseCode(code, sourceReader) && parsedOk;
        const auto parsedValue = parsedHeader.vars.find("$MEASUREMENT");
        t.expect(parsedOk && parsedValue != parsedHeader.vars.end()
                     && parsedValue->second != nullptr
                     && parsedValue->second->type() == DRW_Variant::INTEGER
                     && parsedValue->second->content.i == 4,
                 "DXF input preserves unsupported MEASUREMENT for diagnosis");

        std::ostringstream retryOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> retryWriter = makeWriter(
            binary, &retryOutput);
        DRW_Header invalidRetry;
        invalidRetry.addInt("$MEASUREMENT", 2, 70);
        t.expect(!emitHeader(retryWriter, invalidRetry)
                     && retryOutput.str().empty()
                     && !retryWriter->hasWriteError(),
                 "invalid MEASUREMENT rolls back the HEADER writer transaction");
        DRW_Header correctedRetry;
        correctedRetry.addInt("$MEASUREMENT", 1, 70);
        bool retryFound = false;
        int retryValue = -1;
        t.expect(emitHeader(retryWriter, correctedRetry)
                     && readMeasurement(retryOutput.str(), binary,
                                        retryFound, retryValue)
                     && retryFound && retryValue == 1,
                 "same writer accepts corrected MEASUREMENT after rollback");
    }
}

void testDxfUcsBaseHeaderFields(TestContext& t) {
    const auto makeWriter = [](bool binary, std::ostream* output) {
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(output));
        writer->setVersion("AC1027", true);
        return writer;
    };
    const auto emitHeader = [](const std::unique_ptr<dxfWriter>& writer,
                               DRW_Header& header) {
        DxfWriterRecordScope record(*writer);
        header.write(writer, DRW::AC1027);
        return !writer->hasWriteError() && record.commit();
    };
    const auto readHeaderString = [](const std::string& bytes, bool binary,
                                     const std::string& variable,
                                     std::string& value) {
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        bool expectingValue = false;
        int code = 0;
        while (reader->readRec(&code)) {
            if (expectingValue) {
                if (code != 2)
                    return false;
                value = reader->getString();
                return true;
            }
            if (code == 9)
                expectingValue = reader->getString() == variable;
        }
        return false;
    };

    for (const bool binary : {false, true}) {
        DRW_Header valid;
        valid.addStr("$UCSBASE", "ORTHO-BASE", 2);
        valid.addStr("$PUCSBASE", "PAPER-BASE", 2);
        std::ostringstream validOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> validWriter = makeWriter(binary, &validOutput);
        std::string modelBase;
        std::string paperBase;
        t.expect(emitHeader(validWriter, valid)
                     && readHeaderString(validOutput.str(), binary,
                                         "$UCSBASE", modelBase)
                     && modelBase == "ORTHO-BASE"
                     && readHeaderString(validOutput.str(), binary,
                                         "$PUCSBASE", paperBase)
                     && paperBase == "PAPER-BASE",
                 "UCSBASE and PUCSBASE group-2 names round-trip in ASCII/Binary DXF");

        DRW_Header defaults;
        std::ostringstream defaultOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> defaultWriter = makeWriter(binary, &defaultOutput);
        t.expect(emitHeader(defaultWriter, defaults)
                     && readHeaderString(defaultOutput.str(), binary,
                                         "$UCSBASE", modelBase)
                     && modelBase.empty()
                     && readHeaderString(defaultOutput.str(), binary,
                                         "$PUCSBASE", paperBase)
                     && paperBase.empty(),
                 "absent UCS base names retain the documented empty-string defaults");

        const auto refuses = [&](DRW_Header& header) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
            return !emitHeader(writer, header) && output.str().empty();
        };
        for (const std::string name : {"$UCSBASE", "$PUCSBASE"}) {
            DRW_Header wrongType;
            wrongType.addInt(name, 1, 70);
            t.expect(refuses(wrongType),
                     name + " wrong value type is refused");
            DRW_Header wrongGroup;
            wrongGroup.addStr(name, "BASE", 1);
            t.expect(refuses(wrongGroup),
                     name + " wrong group code is refused");
            DRW_Header duplicateAlias;
            duplicateAlias.addStr(name, "BASE-A", 2);
            duplicateAlias.addStr(name.substr(1u), "BASE-B", 2);
            t.expect(refuses(duplicateAlias),
                     name + " duplicate dollar/bare aliases are refused");
            DRW_Header foldedAlias;
            foldedAlias.addStr(name == "$UCSBASE" ? "$ucsbase" : "$pucsbase",
                               "BASE", 2);
            t.expect(refuses(foldedAlias),
                     name + " case-folded key is refused instead of defaulted");
        }

        std::ostringstream malformedSource(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> sourceWriter = makeWriter(binary, &malformedSource);
        const bool sourceWritten = sourceWriter->writeString(9, "$UCSBASE")
            && sourceWriter->writeInt16(70, 4);
        std::istringstream sourceInput(malformedSource.str(),
                                       std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> sourceReader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&sourceInput))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&sourceInput));
        sourceReader->setVersion("AC1027", true);
        ExposedHeader parsed;
        bool parsedOk = sourceWritten;
        int code = 0;
        while (sourceReader->readRec(&code))
            parsedOk = parsed.parseCode(code, sourceReader) && parsedOk;
        const auto retained = parsed.vars.find("$UCSBASE");
        t.expect(parsedOk && retained != parsed.vars.end()
                     && retained->second != nullptr
                     && retained->second->type() == DRW_Variant::INTEGER
                     && retained->second->content.i == 4
                     && !parsed.canWriteDxfUcsBaseVariables(),
                 "tolerant HEADER input retains malformed UCS base values for diagnosis");

        std::ostringstream retryOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> retryWriter = makeWriter(binary, &retryOutput);
        DRW_Header invalidRetry;
        invalidRetry.addInt("$UCSBASE", 4, 70);
        t.expect(!emitHeader(retryWriter, invalidRetry)
                     && retryOutput.str().empty()
                     && !retryWriter->hasWriteError(),
                 "invalid UCS base HEADER rolls back atomically");
        DRW_Header corrected;
        corrected.addStr("$UCSBASE", "ORTHO-BASE", 2);
        corrected.addStr("$PUCSBASE", "PAPER-BASE", 2);
        t.expect(emitHeader(retryWriter, corrected)
                     && readHeaderString(retryOutput.str(), binary,
                                         "$UCSBASE", modelBase)
                     && modelBase == "ORTHO-BASE"
                     && readHeaderString(retryOutput.str(), binary,
                                         "$PUCSBASE", paperBase)
                     && paperBase == "PAPER-BASE",
                 "same ASCII/Binary writer accepts corrected UCS base strings after refusal");
    }
}

void testDxfInsunitsHeaderDomain(TestContext& t) {
    const auto makeWriter = [](bool binary, std::ostream* output,
                               const char* version = "AC1027") {
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(output));
        writer->setVersion(version, true);
        return writer;
    };
    const auto emitHeader = [](const std::unique_ptr<dxfWriter>& writer,
                               DRW_Header& header, DRW::Version target) {
        DxfWriterRecordScope record(*writer);
        header.write(writer, target);
        return !writer->hasWriteError() && record.commit();
    };
    const auto readInsunits = [](const std::string& bytes, bool binary,
                                 bool& found, int& value) {
        found = false;
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        bool expectingValue = false;
        int code = 0;
        while (reader->readRec(&code)) {
            if (expectingValue) {
                if (code != 70)
                    return false;
                value = reader->getInt32();
                found = true;
                return true;
            }
            if (code == 9)
                expectingValue = reader->getString() == "$INSUNITS";
        }
        return true;
    };

    for (const bool binary : {false, true}) {
        for (int validValue = 0; validValue < DRW_Header::UnitCount;
             ++validValue) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
            DRW_Header header;
            header.addInt("$INSUNITS", validValue, 70);
            bool found = false;
            int parsedValue = -1;
            t.expect(emitHeader(writer, header, DRW::AC1027)
                         && readInsunits(output.str(), binary, found, parsedValue)
                         && found && parsedValue == validValue,
                     "documented INSUNITS values 0-24 round-trip in ASCII/Binary DXF");
        }

        std::ostringstream absentOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> absentWriter = makeWriter(
            binary, &absentOutput);
        DRW_Header absent;
        bool absentFound = true;
        int absentValue = -1;
        t.expect(emitHeader(absentWriter, absent, DRW::AC1027)
                     && readInsunits(absentOutput.str(), binary,
                                    absentFound, absentValue)
                     && !absentFound,
                 "absent INSUNITS remains absent in ASCII/Binary DXF");

        for (const int invalidValue : {-1, 25,
                                       (std::numeric_limits<int>::max)()}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
            DRW_Header header;
            header.addInt("$INSUNITS", invalidValue, 70);
            t.expect(!emitHeader(writer, header, DRW::AC1027)
                         && output.str().empty(),
                     "out-of-domain INSUNITS is atomically refused");
        }

        const auto refuses = [&](DRW_Header& header) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
            return !emitHeader(writer, header, DRW::AC1027)
                && output.str().empty();
        };
        DRW_Header wrongType;
        wrongType.addStr("$INSUNITS", "4", 1);
        t.expect(refuses(wrongType), "INSUNITS wrong variant type is refused");
        DRW_Header wrongGroup;
        wrongGroup.addInt("$INSUNITS", 4, 90);
        t.expect(refuses(wrongGroup), "INSUNITS wrong group code is refused");
        DRW_Header duplicateAliases;
        duplicateAliases.addInt("$INSUNITS", 4, 70);
        duplicateAliases.addInt("INSUNITS", 4, 70);
        t.expect(refuses(duplicateAliases),
                 "INSUNITS dollar/bare aliases are refused together");
        DRW_Header lowercaseAlias;
        lowercaseAlias.addInt("$insunits", 4, 70);
        t.expect(refuses(lowercaseAlias),
                 "case-folded INSUNITS alias cannot bypass canonical spelling");
        DRW_Header customMap;
        customMap.addCustomVar("$INSUNITS", "4", 70);
        t.expect(refuses(customMap),
                 "INSUNITS placed in custom variables is refused");

        std::ostringstream source(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> sourceWriter = makeWriter(binary, &source);
        t.expect(sourceWriter->writeString(9, "$INSUNITS")
                     && sourceWriter->writeInt16(70, 25),
                 "unsupported INSUNITS source control is encoded");
        std::istringstream sourceInput(source.str(),
                                       std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> sourceReader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&sourceInput))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&sourceInput));
        sourceReader->setVersion("AC1027", true);
        ExposedHeader parsedHeader;
        int code = 0;
        bool parsedOk = true;
        while (sourceReader->readRec(&code))
            parsedOk = parsedHeader.parseCode(code, sourceReader) && parsedOk;
        const auto parsedValue = parsedHeader.vars.find("$INSUNITS");
        t.expect(parsedOk && parsedValue != parsedHeader.vars.end()
                     && parsedValue->second != nullptr
                     && parsedValue->second->type() == DRW_Variant::INTEGER
                     && parsedValue->second->code() == 70
                     && parsedValue->second->content.i == 25,
                 "DXF input retains unsupported INSUNITS for diagnosis");

        std::ostringstream retryOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> retryWriter = makeWriter(
            binary, &retryOutput);
        DRW_Header invalidRetry;
        invalidRetry.addInt("$INSUNITS", 25, 70);
        t.expect(!emitHeader(retryWriter, invalidRetry, DRW::AC1027)
                     && retryOutput.str().empty()
                     && !retryWriter->hasWriteError(),
                 "invalid INSUNITS rolls back the HEADER writer transaction");
        DRW_Header correctedRetry;
        correctedRetry.addInt("$INSUNITS", 24, 70);
        bool retryFound = false;
        int retryValue = -1;
        t.expect(emitHeader(retryWriter, correctedRetry, DRW::AC1027)
                     && readInsunits(retryOutput.str(), binary,
                                    retryFound, retryValue)
                     && retryFound && retryValue == 24,
                 "same writer accepts corrected INSUNITS after rollback");

        std::ostringstream oldOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> oldWriter = makeWriter(
            binary, &oldOutput, "AC1014");
        DRW_Header unsupportedTarget;
        unsupportedTarget.addInt("$INSUNITS", 4, 70);
        t.expect(!emitHeader(oldWriter, unsupportedTarget, DRW::AC1014)
                     && oldOutput.str().empty(),
                 "INSUNITS is refused rather than dropped on pre-2000 DXF targets");
    }

    static_assert(DRW_Header::USSurveyFoot == 21
                      && DRW_Header::USSurveyInch == 22
                      && DRW_Header::USSurveyYard == 23
                      && DRW_Header::USSurveyMile == 24
                      && DRW_Header::UnitCount == 25,
                  "INSUNITS survey units complete the public enum through 24");
    for (const int imperialUnit : {
             DRW_Header::Units::USSurveyFoot,
             DRW_Header::Units::USSurveyInch,
             DRW_Header::Units::USSurveyYard,
             DRW_Header::Units::USSurveyMile}) {
        t.expect(DRW_Header::measurement(imperialUnit)
                     == DRW_Header::Units::English,
                 "US survey INSUNITS values retain English measurement classification");
    }

    constexpr std::array<DRW::Version, 6> dwgVersions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032
    }};
    for (const DRW::Version version : dwgVersions) {
        for (const int validValue : {0, 20, 21, 24}) {
            ExposedHeader header;
            header.addInt("$INSUNITS", validValue, 70);
            dwgBufferW data, handles, strings;
            t.expect(header.encodeDwg(version, &data, &handles, &strings),
                     "DWG HEADER encoder accepts documented INSUNITS values");
        }
        for (const int invalidValue : {-1, 25}) {
            ExposedHeader header;
            header.addInt("$INSUNITS", invalidValue, 70);
            dwgBufferW data, handles, strings;
            t.expect(!header.encodeDwg(version, &data, &handles, &strings)
                         && data.bitCount() == 0u
                         && handles.bitCount() == 0u
                         && strings.bitCount() == 0u,
                     "DWG HEADER refuses unsupported INSUNITS before emitting bytes");
        }
    }
}

struct DxfIntegerHeaderDomain {
    const char* name;
    int groupCode;
    std::vector<int> validValues;
    std::vector<int> invalidValues;
};

void testDxfIntegerHeaderDomains(
        TestContext& t, const std::vector<DxfIntegerHeaderDomain>& domains) {
    const auto makeWriter = [](bool binary, std::ostream* output) {
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(output));
        writer->setVersion("AC1027", true);
        return writer;
    };
    const auto emitHeader = [](const std::unique_ptr<dxfWriter>& writer,
                               DRW_Header& header) {
        DxfWriterRecordScope record(*writer);
        header.write(writer, DRW::AC1027);
        return !writer->hasWriteError() && record.commit();
    };
    const auto readValue = [](const std::string& bytes, bool binary,
                              const char* name, int expectedCode,
                              bool& found, int& value) {
        found = false;
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        bool expectingValue = false;
        int code = 0;
        while (reader->readRec(&code)) {
            if (expectingValue) {
                if (code != expectedCode)
                    return false;
                value = reader->getInt32();
                found = true;
                return true;
            }
            if (code == 9)
                expectingValue = reader->getString() == name;
        }
        return true;
    };

    for (const bool binary : {false, true}) {
        for (const DxfIntegerHeaderDomain& domain : domains) {
            for (const int validValue : domain.validValues) {
                std::ostringstream output(std::ios::out | std::ios::binary);
                std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
                DRW_Header header;
                header.addInt(domain.name, validValue, domain.groupCode);
                bool found = false;
                int parsedValue = 0;
                t.expect(emitHeader(writer, header)
                             && readValue(output.str(), binary, domain.name,
                                          domain.groupCode, found, parsedValue)
                             && found && parsedValue == validValue,
                         std::string(domain.name)
                             + " documented values round-trip in ASCII/Binary DXF");
            }
            for (const int invalidValue : domain.invalidValues) {
                std::ostringstream output(std::ios::out | std::ios::binary);
                std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
                DRW_Header header;
                header.addInt(domain.name, invalidValue, domain.groupCode);
                t.expect(!emitHeader(writer, header) && output.str().empty(),
                         std::string(domain.name)
                             + " refuses an out-of-domain value atomically");
            }

            const auto refuses = [&](DRW_Header& header) {
                std::ostringstream output(std::ios::out | std::ios::binary);
                std::unique_ptr<dxfWriter> writer = makeWriter(binary, &output);
                return !emitHeader(writer, header) && output.str().empty();
            };
            DRW_Header wrongType;
            wrongType.addStr(domain.name, "1", 1);
            t.expect(refuses(wrongType),
                     std::string(domain.name) + " refuses a wrong variant type");
            DRW_Header wrongGroup;
            wrongGroup.addInt(domain.name, domain.validValues.front(),
                              domain.groupCode + 1);
            t.expect(refuses(wrongGroup),
                     std::string(domain.name) + " refuses a wrong group code");
            DRW_Header aliases;
            aliases.addInt(domain.name, domain.validValues.front(),
                           domain.groupCode);
            const std::string bareName(domain.name + 1);
            aliases.addInt(bareName, domain.validValues.front(), domain.groupCode);
            t.expect(refuses(aliases),
                     std::string(domain.name) + " refuses dollar/bare aliases together");

            std::ostringstream retryOutput(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> retryWriter = makeWriter(
                binary, &retryOutput);
            DRW_Header invalidRetry;
            invalidRetry.addInt(domain.name, domain.invalidValues.front(),
                                domain.groupCode);
            t.expect(!emitHeader(retryWriter, invalidRetry)
                         && retryOutput.str().empty()
                         && !retryWriter->hasWriteError(),
                     std::string(domain.name)
                         + " failure restores the writer for a corrected retry");
            DRW_Header correctedRetry;
            correctedRetry.addInt(domain.name, domain.validValues.front(),
                                  domain.groupCode);
            t.expect(emitHeader(retryWriter, correctedRetry),
                     std::string(domain.name) + " corrected value retries on same writer");
        }
    }

    for (const DxfIntegerHeaderDomain& domain : domains) {
        const int invalidValue = domain.invalidValues.front();
        std::ostringstream source(std::ios::out | std::ios::binary);
        source << "9\n" << domain.name << '\n'
               << domain.groupCode << '\n' << invalidValue << '\n';
        std::istringstream input(source.str(), std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        ExposedHeader parsed;
        int code = 0;
        bool read = true;
        while (reader->readRec(&code))
            read = parsed.parseCode(code, reader) && read;
        const auto stored = parsed.vars.find(domain.name);
        t.expect(read && stored != parsed.vars.end() && stored->second != nullptr
                     && stored->second->type() == DRW_Variant::INTEGER
                     && stored->second->content.i == invalidValue,
                 std::string(domain.name)
                     + " tolerant input retains its unsupported integer value");
    }
}

void testDxfLineweightHeaderDomains(TestContext& t) {
    const std::vector<DxfIntegerHeaderDomain> domains{
        {"$CELWEIGHT", 370,
         {-3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50,
          53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211},
         {-4, 1, 6, 212}},
        {"$ENDCAPS", 280, {0, 1, 2, 3}, {-1, 4}},
        {"$JOINSTYLE", 280, {0, 1, 2, 3}, {-1, 4}},
        {"$LWDISPLAY", 290, {0, 1}, {-1, 2}},
        {"$XEDIT", 290, {0, 1}, {-1, 2}}
    };
    testDxfIntegerHeaderDomains(t, domains);
}

void testDxfOrientationAttributeHeaderDomains(TestContext& t) {
    const std::vector<DxfIntegerHeaderDomain> domains{
        {"$ANGDIR", 70, {0, 1}, {-1, 2}},
        {"$ATTMODE", 70, {0, 1, 2}, {-1, 3}},
        {"$MIRRTEXT", 70, {0, 1}, {-1, 2}}
    };
    testDxfIntegerHeaderDomains(t, domains);
}

void testDxfAttributePromptHeaderDomains(TestContext& t) {
    struct Domain {
        const char* name;
    };
    const Domain domains[] = {{"$ATTDIA"}, {"$ATTREQ"}};
    const auto makeWriter = [](const char* version, std::ostream* output) {
        std::unique_ptr<dxfWriter> writer(new dxfWriterAscii(output));
        writer->setVersion(version, true);
        return writer;
    };
    const auto emitHeader = [](const std::unique_ptr<dxfWriter>& writer,
                               DRW_Header& header, DRW::Version version) {
        DxfWriterRecordScope record(*writer);
        header.write(writer, version);
        return !writer->hasWriteError() && record.commit();
    };
    const auto readValue = [](const std::string& bytes, const char* name,
                              bool& found, int& value) {
        found = false;
        std::istringstream input(bytes, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        reader->setVersion("AC1009", true);
        bool expectingValue = false;
        int code = 0;
        while (reader->readRec(&code)) {
            if (expectingValue) {
                if (code != 70)
                    return false;
                value = reader->getInt32();
                found = true;
                return true;
            }
            if (code == 9)
                expectingValue = reader->getString() == name;
        }
        return true;
    };

    for (const Domain& domain : domains) {
        for (const int validValue : {0, 1}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter("AC1009", &output);
            DRW_Header header;
            header.addInt(domain.name, validValue, 70);
            bool found = false;
            int parsedValue = 0;
            t.expect(emitHeader(writer, header, DRW::AC1009)
                         && readValue(output.str(), domain.name, found, parsedValue)
                         && found && parsedValue == validValue,
                     std::string(domain.name)
                         + " documented legacy value round-trips in AC1009 ASCII DXF");
        }

        for (const int invalidValue : {-1, 2}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter("AC1009", &output);
            DRW_Header header;
            header.addInt(domain.name, invalidValue, 70);
            t.expect(!emitHeader(writer, header, DRW::AC1009)
                         && output.str().empty(),
                     std::string(domain.name)
                         + " refuses an out-of-domain legacy value atomically");
        }

        const auto refuses = [&](DRW_Header& header) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter("AC1009", &output);
            return !emitHeader(writer, header, DRW::AC1009) && output.str().empty();
        };
        DRW_Header wrongType;
        wrongType.addStr(domain.name, "1", 1);
        t.expect(refuses(wrongType),
                 std::string(domain.name) + " refuses a wrong variant type");
        DRW_Header wrongGroup;
        wrongGroup.addInt(domain.name, 1, 71);
        t.expect(refuses(wrongGroup),
                 std::string(domain.name) + " refuses a wrong group code");
        DRW_Header aliases;
        aliases.addInt(domain.name, 1, 70);
        aliases.addInt(domain.name + 1, 1, 70);
        t.expect(refuses(aliases),
                 std::string(domain.name)
                     + " refuses dollar/bare aliases together");

        std::ostringstream retryOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> retryWriter = makeWriter("AC1009", &retryOutput);
        DRW_Header invalidRetry;
        invalidRetry.addInt(domain.name, 2, 70);
        t.expect(!emitHeader(retryWriter, invalidRetry, DRW::AC1009)
                     && retryOutput.str().empty() && !retryWriter->hasWriteError(),
                 std::string(domain.name)
                     + " failure restores the writer for corrected retry");
        DRW_Header correctedRetry;
        correctedRetry.addInt(domain.name, 1, 70);
        t.expect(emitHeader(retryWriter, correctedRetry, DRW::AC1009),
                 std::string(domain.name)
                     + " corrected value retries on the same writer");

        std::ostringstream source;
        source << "9\n" << domain.name << "\n70\n2\n";
        std::istringstream input(source.str());
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        reader->setVersion("AC1009", true);
        ExposedHeader parsed;
        int code = 0;
        bool read = true;
        while (reader->readRec(&code))
            read = parsed.parseCode(code, reader) && read;
        const auto stored = parsed.vars.find(domain.name);
        t.expect(read && stored != parsed.vars.end() && stored->second != nullptr
                     && stored->second->type() == DRW_Variant::INTEGER
                     && stored->second->code() == 70
                     && stored->second->content.i == 2,
                 std::string(domain.name)
                     + " tolerant input retains unsupported integer values");

        for (const char* modernVersion : {"AC1012", "AC1014", "AC1027"}) {
            const DRW::Version target =
                std::string(modernVersion) == "AC1012" ? DRW::AC1012
                : std::string(modernVersion) == "AC1014" ? DRW::AC1014
                                                          : DRW::AC1027;
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = makeWriter(modernVersion, &output);
            DRW_Header header;
            header.addInt(domain.name, 2, 70);
            t.expect(emitHeader(writer, header, target)
                         && output.str().find(domain.name) == std::string::npos,
                     std::string(domain.name)
                         + " is not rejected or emitted when target omits it");
        }
    }
}

void testDxfMeshCreaseValueDomains(TestContext& t) {
    ExposedMesh valid;
    valid.handle = 0xA100u;
    valid.version = 2;
    valid.subdivisionLevel = 2;
    valid.vertices = {{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0},
                      {0.0, 1.0, 0.0}};
    valid.faces = {{0, 1, 2}};
    valid.edges = {{0, 1}, {1, 2}, {2, 0}};
    valid.creases = {-1.0, 0.0, 0.5};

    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW codec(nullptr);
        codec.version = DRW::AC1027;
        codec.binFile = binary;
        codec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        codec.writer->setVersion("AC1027", true);
        DRW_Mesh validOutput = valid;
        t.expect(codec.writeMesh(&validOutput) && !output.str().empty(),
                 "MESH writer accepts -1, zero, and positive crease values");
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW codec(nullptr);
        codec.version = DRW::AC1027;
        codec.binFile = binary;
        codec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        codec.writer->setVersion("AC1027", true);
        DRW_Mesh unrepresentable = valid;
        unrepresentable.unknown = 1;
        const bool refused = !codec.writeMesh(&unrepresentable)
            && output.str().empty();
        t.expect(refused,
                 "MESH ASCII/Binary writers refuse DWG-only tail flags without DXF fields");

        // Direct dxfRW record writes keep their error sticky by contract. A
        // corrected model is therefore retried with a fresh writer instance.
        unrepresentable.unknown = 0;
        std::ostringstream retryOutput(std::ios::out | std::ios::binary);
        dxfRW retryCodec(nullptr);
        retryCodec.version = DRW::AC1027;
        retryCodec.binFile = binary;
        retryCodec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&retryOutput))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&retryOutput));
        retryCodec.writer->setVersion("AC1027", true);
        const bool retried = retryCodec.writeMesh(&unrepresentable)
            && !retryOutput.str().empty();
        t.expect(retried,
                 "MESH corrected model writes with a fresh ASCII/Binary writer");

        DRW_Mesh unrepresentedSubdivVertices = valid;
        unrepresentedSubdivVertices.subdivVertices = {
            DRW_Coord{2.0, 3.0, 4.0}};
        std::ostringstream subdivOutput(std::ios::out | std::ios::binary);
        dxfRW subdivCodec(nullptr);
        subdivCodec.version = DRW::AC1027;
        subdivCodec.binFile = binary;
        subdivCodec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&subdivOutput))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&subdivOutput));
        subdivCodec.writer->setVersion("AC1027", true);
        t.expect(!subdivCodec.writeMesh(&unrepresentedSubdivVertices)
                     && subdivOutput.str().empty(),
                 "MESH ASCII/Binary writers refuse unmapped subdivVertices atomically");

        unrepresentedSubdivVertices.subdivVertices.clear();
        std::ostringstream subdivRetryOutput(std::ios::out | std::ios::binary);
        dxfRW subdivRetryCodec(nullptr);
        subdivRetryCodec.version = DRW::AC1027;
        subdivRetryCodec.binFile = binary;
        subdivRetryCodec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&subdivRetryOutput))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&subdivRetryOutput));
        subdivRetryCodec.writer->setVersion("AC1027", true);
        t.expect(subdivRetryCodec.writeMesh(&unrepresentedSubdivVertices)
                     && !subdivRetryOutput.str().empty(),
                 "MESH corrected subdivVertices model writes with a fresh DXF writer");
    }

    const auto makeRecords = [](const std::vector<double>& creases) {
        std::ostringstream records;
        records << "100\nAcDbSubDMesh\n71\n2\n72\n0\n91\n2\n"
                   "92\n3\n"
                   "10\n0\n20\n0\n30\n0\n"
                   "10\n1\n20\n0\n30\n0\n"
                   "10\n0\n20\n1\n30\n0\n"
                   "93\n4\n90\n3\n90\n0\n90\n1\n90\n2\n"
                   "94\n3\n90\n0\n90\n1\n90\n1\n90\n2\n90\n2\n90\n0\n"
               << "95\n" << creases.size() << '\n';
        for (double crease : creases)
            records << "140\n" << crease << '\n';
        records << "90\n0\n";
        return records.str();
    };

    ExposedMesh parsed;
    t.expect(parseDxfRecords(parsed, makeRecords(valid.creases))
                 && parsed.creases == valid.creases,
             "MESH parser accepts and retains documented crease values");

    ExposedMesh prefixCreases;
    t.expect(parseDxfRecords(prefixCreases, makeRecords({0.25}))
                 && prefixCreases.edges == valid.edges
                 && prefixCreases.creases == std::vector<double>{0.25},
             "MESH parser retains a shorter edge-order crease prefix");
    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW codec(nullptr);
        codec.version = DRW::AC1027;
        codec.binFile = binary;
        codec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        codec.writer->setVersion("AC1027", true);
        DRW_Mesh prefixOutput = valid;
        prefixOutput.creases = {0.25};
        t.expect(codec.writeMesh(&prefixOutput) && !output.str().empty(),
                 "MESH ASCII/Binary writers retain a shorter edge-order crease prefix");
    }

    const std::vector<double> excessCreases = {0.0, 0.25, 0.5, 0.75};
    ExposedMesh excessInput;
    t.expect(!parseDxfRecords(excessInput, makeRecords(excessCreases)),
             "MESH parser rejects more edge creases than level-0 edges");

    ExposedMesh excessOutput = valid;
    excessOutput.creases = excessCreases;
    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW codec(nullptr);
        codec.version = DRW::AC1027;
        codec.binFile = binary;
        codec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        codec.writer->setVersion("AC1027", true);
        t.expect(!codec.writeMesh(&excessOutput) && output.str().empty(),
                 "MESH ASCII/Binary writers refuse excess edge creases atomically");
    }

    for (const double invalidValue : {-2.0, -0.5,
                                      -std::numeric_limits<double>::denorm_min()}) {
        ExposedMesh invalidOutput = valid;
        invalidOutput.creases[1] = invalidValue;
        for (const bool binary : {false, true}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = DRW::AC1027;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion("AC1027", true);
            t.expect(!codec.writeMesh(&invalidOutput) && output.str().empty(),
                     "MESH DXF writer rejects negative crease values except -1");
        }

        ExposedMesh invalidInput;
        t.expect(!parseDxfRecords(invalidInput, makeRecords({-1.0, invalidValue, 0.5})),
                 "MESH DXF parser rejects invalid negative crease values");
    }

    for (const DRW::Version version : {DRW::AC1015, DRW::AC1018,
                                       DRW::AC1021, DRW::AC1024,
                                       DRW::AC1027, DRW::AC1032}) {
        ExposedMesh invalid = valid;
        invalid.creases[2] = -0.5;
        dwgBufferW data, handles, strings;
        t.expect(!invalid.encodeDwg(version, &data, 0, &strings, &handles)
                     && data.bitCount() == 0u
                     && handles.bitCount() == 0u
                     && strings.bitCount() == 0u,
                 "DWG MESH writer rejects invalid crease values before emission");

        ExposedMesh excess = valid;
        excess.creases = excessCreases;
        dwgBufferW excessData, excessHandles, excessStrings;
        t.expect(!excess.encodeDwg(version, &excessData, 0,
                                   &excessStrings, &excessHandles)
                     && excessData.bitCount() == 0u
                     && excessHandles.bitCount() == 0u
                     && excessStrings.bitCount() == 0u,
                 "DWG MESH writer refuses excess edge creases before emission");

        for (std::int32_t flags = 0; flags <= 3; ++flags) {
            ExposedMesh flagged = valid;
            flagged.unknown = flags;
            dwgBufferW tailData, tailHandles, tailStrings;
            const bool encoded = flagged.encodeDwg(
                version, &tailData, 0, &tailStrings, &tailHandles);
            const auto readBit = [&tailData](std::uint64_t offset) {
                const std::size_t byte = static_cast<std::size_t>(offset / 8u);
                const unsigned bit = 7u - static_cast<unsigned>(offset & 7u);
                return static_cast<std::uint8_t>(
                    (tailData.data()[byte] >> bit) & 1u);
            };
            const bool supportedProfile = flags <= 1;
            t.expect(supportedProfile
                         ? encoded && tailData.bitCount() >= 2u
                             && readBit(tailData.bitCount() - 2u) == 1u
                             && readBit(tailData.bitCount() - 1u) == 0u
                         : !encoded && tailData.bitCount() == 0u
                             && tailHandles.bitCount() == 0u
                             && tailStrings.bitCount() == 0u,
                     supportedProfile
                         ? "DWG MESH writer emits the canonical cross-reader 10 tail"
                         : "DWG MESH writer refuses unqualified trailing-bit patterns atomically");
        }
        ExposedMesh invalidFlags = valid;
        invalidFlags.unknown = 4;
        dwgBufferW invalidData, invalidHandles, invalidStrings;
        t.expect(!invalidFlags.encodeDwg(version, &invalidData, 0,
                                         &invalidStrings, &invalidHandles)
                     && invalidData.bitCount() == 0u
                     && invalidHandles.bitCount() == 0u
                     && invalidStrings.bitCount() == 0u,
                 "DWG MESH writer rejects bits outside the two-field mask");

        ExposedMesh unrepresentedSubdivVertices = valid;
        unrepresentedSubdivVertices.subdivVertices = {
            DRW_Coord{2.0, 3.0, 4.0}};
        dwgBufferW subdivData, subdivHandles, subdivStrings;
        t.expect(!unrepresentedSubdivVertices.encodeDwg(
                         version, &subdivData, 0, &subdivStrings,
                         &subdivHandles)
                     && subdivData.bitCount() == 0u
                     && subdivHandles.bitCount() == 0u
                     && subdivStrings.bitCount() == 0u,
                 "DWG MESH writer refuses unmapped subdivVertices atomically");
        unrepresentedSubdivVertices.subdivVertices.clear();
        t.expect(unrepresentedSubdivVertices.encodeDwg(
                         version, &subdivData, 0, &subdivStrings,
                         &subdivHandles)
                     && subdivData.bitCount() > 0u,
                 "DWG MESH corrected subdivVertices model retries on the same streams");
    }
}

void testLeaderAdvisoryCountState(TestContext& t) {
    ExposedLeader source;
    t.expect(parseDxfRecords(source, "76\n99\n10\n1\n20\n2\n30\n3\n10\n4\n20\n6\n30\n0\n")
                 && source.vertnum == 99 && source.vertexlist.size() == 2u && source.validateDxf(),
             "LEADER declared count is advisory and retains its public source value");
    ExposedLeader copied(source), assigned;
    assigned = source;
    ExposedLeader moved(std::move(copied)), moveAssigned;
    moveAssigned = std::move(assigned);
    for (auto* value : {&moved, &moveAssigned}) {
        t.expect(value->vertnum == 99 && value->vertexlist.size() == 2u && value->validateDxf()
                     && value->vertexlist.front() != source.vertexlist.front(),
                 "LEADER copy/move preserves advisory count and owns independent geometry");
        t.expect(parseDxfRecords(*value, "20\n999\n") && value->vertexlist.back()->y == 6,
                 "copied LEADER has no live source parser cursor");
    }
    ExposedLeader bounded;
    bounded.vertexlist.assign(5000u, std::make_shared<DRW_Coord>(1, 2, 3));
    t.expect(!parseDxfRecords(bounded, "10\n4\n") && bounded.vertexlist.size() == 5000u
                 && bounded.vertexlist.back()->x == 1,
             "LEADER rejects actual vertex cap before allocating/appending another point");
    bounded.resetDwgState();
    t.expect(bounded.vertnum == 0 && bounded.vertexlist.empty()
                 && parseDxfRecords(bounded, "76\n0\n10\n1\n20\n2\n30\n3\n")
                 && bounded.vertexlist.size() == 1u && bounded.validateDxf(),
             "LEADER reset reuses parser without introducing a new minimum-vertex rule");
    t.expect(parseDxfRecords(bounded, "73\n9\n") && !bounded.validateDxf(),
             "advisory LEADER count does not bypass existing field validation");
}
}
