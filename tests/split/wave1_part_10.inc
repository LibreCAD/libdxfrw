#line 20211 "tests/wave1_tests.cpp"
namespace {
void testDxfRawSectionEmptyPayload(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_EMPTY_SECTION_PAYLOAD";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "SECTION"}, {2, section.m_name}, {0, "ENDSEC"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section accepts an empty payload");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual == expected,
             "DXF ASCII empty section emits only framing records");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfSection(binarySection),
             "DXF binary raw section accepts an empty payload");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    std::vector<std::pair<int, std::string>> binaryActual;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryActual.emplace_back(binaryCode, binaryReader.getString());
    t.expect(binaryActual == expected,
             "DXF binary empty section emits only framing records");
}

void testDxfRawSectionCommentPreservation(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_COMMENTS";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(999, std::string("before comment")),
                        DRW_Variant(1000, std::string("payload")),
                        DRW_Variant(999, std::string("after COMMENT"))};
    section.m_rawValues = {"before comment", "payload", "after COMMENT"};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "SECTION"}, {2, section.m_name}, {999, "before comment"},
        {1000, "payload"}, {999, "after COMMENT"}, {0, "ENDSEC"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section writes comments around payload");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual == expected,
             "DXF ASCII raw section preserves code-999 comments and framing");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(!binaryWriter.writeRawDxfSection(binarySection)
                 && binaryOutput.str().empty(),
             "DXF binary raw section rejects code-999 comments transactionally");
}

void testDxfRawSectionCommentReadPolicy(TestContext& t) {
    const std::string content =
        "0\nSECTION\n2\nLOCAL_COMMENT_READ\n"
        "999\nbefore comment\n1000\npayload\n999\nafter COMMENT\n"
        "0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface interface_;
    dxfRW reader("");
    std::string input = content;
    t.expect(reader.readAscii(&interface_, false, input)
                 && interface_.sections.size() == 1,
             "DXF ASCII raw section reads through code-999 comments");
    if (interface_.sections.size() == 1) {
        const DRW_RawDxfSection& captured = interface_.sections.front();
        t.expect(captured.m_groups.size() == 1
                     && captured.m_groups.front().code() == 1000
                     && std::string(captured.m_groups.front().c_str()) == "payload"
                     && captured.m_rawValues.size() == 1
                     && captured.m_rawValues.front() == "payload",
                 "DXF ASCII raw section filters comments but retains payload");
    }
}

void testDxfRawSectionCaseInsensitiveEndsec(TestContext& t) {
    const std::string asciiSource =
        "0\nSECTION\n2\nLOCAL_ENDSEC_CASE\n1000\npayload\n"
        "0\neNdSeC\n0\nEOF\n";
    ProfileProbeInterface asciiInterface;
    dxfRW asciiReader("");
    asciiReader.binFile = false;
    std::stringstream asciiInput(asciiSource);
    asciiReader.reader = std::make_unique<dxfReaderAscii>(&asciiInput);
    asciiReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    asciiReader.iface = &asciiInterface;
    asciiReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(asciiReader.processDxf()
                 && asciiInterface.sections.size() == 1
                 && asciiInterface.sections.front().m_name == "LOCAL_ENDSEC_CASE"
                 && asciiInterface.sections.front().m_groups.size() == 1
                 && asciiInterface.sections.front().m_groups.front().code() == 1000,
             "DXF ASCII raw section accepts mixed-case ENDSEC");

    std::ostringstream binarySource;
    dxfWriterBinary binarySourceWriter(&binarySource);
    binarySourceWriter.writeString(0, "SECTION");
    binarySourceWriter.writeString(2, "LOCAL_ENDSEC_CASE");
    binarySourceWriter.writeString(1000, "payload");
    binarySourceWriter.writeString(0, "eNdSeC");
    binarySourceWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(binaryReader.processDxf()
                 && binaryInterface.sections.size() == 1
                 && binaryInterface.sections.front().m_name == "LOCAL_ENDSEC_CASE"
                 && binaryInterface.sections.front().m_groups.size() == 1
                 && binaryInterface.sections.front().m_groups.front().code() == 1000,
             "DXF binary raw section accepts mixed-case ENDSEC");
}

void testDxfRawSectionCaseInsensitiveSection(TestContext& t) {
    const std::string asciiSource =
        "0\nsEcTiOn\n2\nLOCAL_SECTION_CASE\n1000\npayload\n"
        "0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface asciiInterface;
    dxfRW asciiReader("");
    asciiReader.binFile = false;
    std::stringstream asciiInput(asciiSource);
    asciiReader.reader = std::make_unique<dxfReaderAscii>(&asciiInput);
    asciiReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    asciiReader.iface = &asciiInterface;
    asciiReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(asciiReader.processDxf()
                 && asciiInterface.sections.size() == 1
                 && asciiInterface.sections.front().m_name == "LOCAL_SECTION_CASE"
                 && asciiInterface.sections.front().m_groups.size() == 1
                 && asciiInterface.sections.front().m_groups.front().code() == 1000,
             "DXF ASCII raw section accepts mixed-case SECTION");

    std::ostringstream binarySource;
    dxfWriterBinary binarySourceWriter(&binarySource);
    binarySourceWriter.writeString(0, "sEcTiOn");
    binarySourceWriter.writeString(2, "LOCAL_SECTION_CASE");
    binarySourceWriter.writeString(1000, "payload");
    binarySourceWriter.writeString(0, "ENDSEC");
    binarySourceWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(binaryReader.processDxf()
                 && binaryInterface.sections.size() == 1
                 && binaryInterface.sections.front().m_name == "LOCAL_SECTION_CASE"
                 && binaryInterface.sections.front().m_groups.size() == 1
                 && binaryInterface.sections.front().m_groups.front().code() == 1000,
             "DXF binary raw section accepts mixed-case SECTION");
}

void testDxfRawSectionCaseInsensitiveEof(TestContext& t) {
    const std::string asciiSource =
        "0\nSECTION\n2\nLOCAL_EOF_CASE\n1000\npayload\n"
        "0\nENDSEC\n0\neOf\n";
    ProfileProbeInterface asciiInterface;
    dxfRW asciiReader("");
    asciiReader.binFile = false;
    std::stringstream asciiInput(asciiSource);
    asciiReader.reader = std::make_unique<dxfReaderAscii>(&asciiInput);
    asciiReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    asciiReader.iface = &asciiInterface;
    asciiReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(asciiReader.processDxf()
                 && asciiInterface.sections.size() == 1
                 && asciiInterface.sections.front().m_name == "LOCAL_EOF_CASE"
                 && asciiInterface.sections.front().m_groups.size() == 1,
             "DXF ASCII raw section accepts mixed-case EOF");

    std::ostringstream binarySource;
    dxfWriterBinary binarySourceWriter(&binarySource);
    binarySourceWriter.writeString(0, "SECTION");
    binarySourceWriter.writeString(2, "LOCAL_EOF_CASE");
    binarySourceWriter.writeString(1000, "payload");
    binarySourceWriter.writeString(0, "ENDSEC");
    binarySourceWriter.writeString(0, "eOf");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(binaryReader.processDxf()
                 && binaryInterface.sections.size() == 1
                 && binaryInterface.sections.front().m_name == "LOCAL_EOF_CASE"
                 && binaryInterface.sections.front().m_groups.size() == 1,
             "DXF binary raw section accepts mixed-case EOF");
}

void testDxfRawSectionFinalEofWithoutNewline(TestContext& t) {
    const std::string content =
        "0\nSECTION\n2\nLOCAL_FINAL_EOF\n1000\npayload\n"
        "0\nENDSEC\n0\nEOF";
    ProfileProbeInterface interface_;
    dxfRW reader("");
    std::string input = content;
    t.expect(reader.readAscii(&interface_, false, input)
                 && interface_.sections.size() == 1
                 && interface_.sections.front().m_name == "LOCAL_FINAL_EOF"
                 && interface_.sections.front().m_groups.size() == 1
                 && interface_.sections.front().m_groups.front().code() == 1000,
             "DXF ASCII raw section accepts EOF without trailing newline");
}

void testDxfRawSectionMissingEof(TestContext& t) {
    const std::string asciiSource =
        "0\nSECTION\n2\nLOCAL_MISSING_EOF\n1000\npayload\n"
        "0\nENDSEC\n";
    ProfileProbeInterface asciiInterface;
    dxfRW asciiReader("");
    asciiReader.binFile = false;
    std::stringstream asciiInput(asciiSource);
    asciiReader.reader = std::make_unique<dxfReaderAscii>(&asciiInput);
    asciiReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    asciiReader.iface = &asciiInterface;
    asciiReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!asciiReader.processDxf()
                 && asciiReader.getError() == DRW::BAD_UNKNOWN
                 && asciiInterface.sections.size() == 1,
             "DXF ASCII raw section rejects a missing EOF marker");

    std::ostringstream binarySource;
    dxfWriterBinary binarySourceWriter(&binarySource);
    binarySourceWriter.writeString(0, "SECTION");
    binarySourceWriter.writeString(2, "LOCAL_MISSING_EOF");
    binarySourceWriter.writeString(1000, "payload");
    binarySourceWriter.writeString(0, "ENDSEC");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!binaryReader.processDxf()
                 && binaryReader.getError() == DRW::BAD_UNKNOWN
                 && binaryInterface.sections.size() == 1,
             "DXF binary raw section rejects a missing EOF marker");
}

void testDxfRawSectionMissingEndsec(TestContext& t) {
    const std::string asciiSource =
        "0\nSECTION\n2\nLOCAL_MISSING_ENDSEC\n1000\npayload\n";
    ProfileProbeInterface asciiInterface;
    dxfRW asciiReader("");
    asciiReader.binFile = false;
    std::stringstream asciiInput(asciiSource);
    asciiReader.reader = std::make_unique<dxfReaderAscii>(&asciiInput);
    asciiReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    asciiReader.iface = &asciiInterface;
    asciiReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!asciiReader.processDxf()
                 && asciiReader.getError() == DRW::BAD_READ_SECTION
                 && asciiInterface.sections.empty(),
             "DXF ASCII raw section rejects a missing ENDSEC marker");

    std::ostringstream binarySource;
    dxfWriterBinary binarySourceWriter(&binarySource);
    binarySourceWriter.writeString(0, "SECTION");
    binarySourceWriter.writeString(2, "LOCAL_MISSING_ENDSEC");
    binarySourceWriter.writeString(1000, "payload");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!binaryReader.processDxf()
                 && binaryReader.getError() == DRW::BAD_READ_SECTION
                 && binaryInterface.sections.empty(),
             "DXF binary raw section rejects a missing ENDSEC marker");
}

void testDxfRawSectionEmptyNameRead(TestContext& t) {
    const std::string asciiSource =
        "0\nSECTION\n2\n\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface asciiInterface;
    dxfRW asciiReader("");
    asciiReader.binFile = false;
    std::stringstream asciiInput(asciiSource);
    asciiReader.reader = std::make_unique<dxfReaderAscii>(&asciiInput);
    asciiReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    asciiReader.iface = &asciiInterface;
    asciiReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!asciiReader.processDxf()
                 && asciiReader.getError() == DRW::BAD_READ_SECTION
                 && asciiInterface.sections.empty(),
             "DXF ASCII raw section rejects an empty section name");

    std::ostringstream binarySource;
    dxfWriterBinary binarySourceWriter(&binarySource);
    binarySourceWriter.writeString(0, "SECTION");
    binarySourceWriter.writeString(2, "");
    binarySourceWriter.writeString(0, "ENDSEC");
    binarySourceWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!binaryReader.processDxf()
                 && binaryReader.getError() == DRW::BAD_READ_SECTION
                 && binaryInterface.sections.empty(),
             "DXF binary raw section rejects an empty section name");
}

void testDxfRawSectionRecordBoundaries(TestContext& t) {
    const std::string asciiSource =
        "0\nSECTION\n2\nLOCAL_RECORD_BOUNDARIES\n"
        "0\nREC_A\n1000\npayload A\n0\nREC_B\n1000\npayload B\n"
        "0\nENDSEC\n0\nEOF\n";
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "REC_A"}, {1000, "payload A"}, {0, "REC_B"},
        {1000, "payload B"}};
    ProfileProbeInterface asciiInterface;
    dxfRW asciiReader("");
    asciiReader.binFile = false;
    std::stringstream asciiInput(asciiSource);
    asciiReader.reader = std::make_unique<dxfReaderAscii>(&asciiInput);
    asciiReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    asciiReader.iface = &asciiInterface;
    asciiReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(asciiReader.processDxf()
                 && asciiInterface.sections.size() == 1,
             "DXF ASCII raw section reads code-0 record boundaries");
    if (asciiInterface.sections.size() == 1) {
        const DRW_RawDxfSection& section = asciiInterface.sections.front();
        std::vector<std::pair<int, std::string>> actual;
        for (std::size_t i = 0; i < section.m_groups.size(); ++i)
            actual.emplace_back(section.m_groups[i].code(),
                                section.m_groups[i].c_str());
        t.expect(actual == expected,
                 "DXF ASCII raw section preserves record-boundary order");
    }

    std::ostringstream binarySource;
    dxfWriterBinary binarySourceWriter(&binarySource);
    binarySourceWriter.writeString(0, "SECTION");
    binarySourceWriter.writeString(2, "LOCAL_RECORD_BOUNDARIES");
    binarySourceWriter.writeString(0, "REC_A");
    binarySourceWriter.writeString(1000, "payload A");
    binarySourceWriter.writeString(0, "REC_B");
    binarySourceWriter.writeString(1000, "payload B");
    binarySourceWriter.writeString(0, "ENDSEC");
    binarySourceWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(binaryReader.processDxf()
                 && binaryInterface.sections.size() == 1,
             "DXF binary raw section reads code-0 record boundaries");
    if (binaryInterface.sections.size() == 1) {
        const DRW_RawDxfSection& section = binaryInterface.sections.front();
        std::vector<std::pair<int, std::string>> actual;
        for (const DRW_Variant& group : section.m_groups)
            actual.emplace_back(group.code(), group.c_str());
        t.expect(actual == expected,
                 "DXF binary raw section preserves record-boundary order");
    }
}

void testDxfRawSectionRecordBoundaryReplay(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_BOUNDARY_REPLAY";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(0, std::string("REC_A")),
                        DRW_Variant(1000, std::string("payload A")),
                        DRW_Variant(0, std::string("REC_B")),
                        DRW_Variant(1000, std::string("payload B"))};
    section.m_rawValues = {"REC_A", "payload A", "REC_B", "payload B"};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "SECTION"}, {2, section.m_name}, {0, "REC_A"},
        {1000, "payload A"}, {0, "REC_B"}, {1000, "payload B"},
        {0, "ENDSEC"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section replays record boundaries");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual == expected,
             "DXF ASCII raw section boundary replay preserves exact framing");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfSection(binarySection),
             "DXF binary raw section replays record boundaries");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    std::vector<std::pair<int, std::string>> binaryActual;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryActual.emplace_back(binaryCode, binaryReader.getString());
    t.expect(binaryActual == expected,
             "DXF binary raw section boundary replay preserves exact framing");
}

void testDxfRawSectionEndsecTerminator(TestContext& t) {
    const std::string asciiSource =
        "0\nSECTION\n2\nLOCAL_ENDSEC_BOUNDARY\n"
        "0\nREC_A\n1000\npayload A\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface asciiInterface;
    dxfRW asciiReader("");
    asciiReader.binFile = false;
    std::stringstream asciiInput(asciiSource);
    asciiReader.reader = std::make_unique<dxfReaderAscii>(&asciiInput);
    asciiReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    asciiReader.iface = &asciiInterface;
    asciiReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(asciiReader.processDxf()
                 && asciiInterface.sections.size() == 1,
             "DXF ASCII raw section terminates on ENDSEC");
    if (asciiInterface.sections.size() == 1) {
        const DRW_RawDxfSection& section = asciiInterface.sections.front();
        t.expect(section.m_groups.size() == 2
                     && section.m_groups[0].code() == 0
                     && std::string(section.m_groups[0].c_str()) == "REC_A"
                     && section.m_groups[1].code() == 1000,
                 "DXF ASCII raw section excludes structural ENDSEC");
    }

    std::ostringstream binarySource;
    dxfWriterBinary binarySourceWriter(&binarySource);
    binarySourceWriter.writeString(0, "SECTION");
    binarySourceWriter.writeString(2, "LOCAL_ENDSEC_BOUNDARY");
    binarySourceWriter.writeString(0, "REC_A");
    binarySourceWriter.writeString(1000, "payload A");
    binarySourceWriter.writeString(0, "ENDSEC");
    binarySourceWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(binaryReader.processDxf()
                 && binaryInterface.sections.size() == 1,
             "DXF binary raw section terminates on ENDSEC");
    if (binaryInterface.sections.size() == 1) {
        const DRW_RawDxfSection& section = binaryInterface.sections.front();
        t.expect(section.m_groups.size() == 2
                     && section.m_groups[0].code() == 0
                     && std::string(section.m_groups[0].c_str()) == "REC_A"
                     && section.m_groups[1].code() == 1000,
                 "DXF binary raw section excludes structural ENDSEC");
    }
}

void testDxfRawSectionGroupCodeBounds(TestContext& t) {
    const std::vector<int> invalidCodes = {-1, 1072};
    for (const int code : invalidCodes) {
        DRW_RawDxfSection section;
        section.m_name = "LOCAL_GROUP_CODE_BOUNDS";
        section.m_version = DRW::AC1027;
        section.m_hasRawValues = true;
        section.m_groups = {DRW_Variant(code, std::string("payload"))};
        section.m_rawValues = {"payload"};

        std::ostringstream asciiOutput;
        dxfRW asciiWriter("");
        asciiWriter.version = DRW::AC1027;
        asciiWriter.binFile = false;
        asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
        t.expect(!asciiWriter.writeRawDxfSection(section)
                     && asciiOutput.str().empty(),
                 "DXF ASCII raw section rejects out-of-range group codes");

        DRW_RawDxfSection binarySection = section;
        binarySection.m_hasRawValues = false;
        binarySection.m_rawValues.clear();
        std::ostringstream binaryOutput;
        dxfRW binaryWriter("");
        binaryWriter.version = DRW::AC1027;
        binaryWriter.binFile = true;
        binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
        t.expect(!binaryWriter.writeRawDxfSection(binarySection)
                     && binaryOutput.str().empty(),
             "DXF binary raw section rejects out-of-range group codes");
    }
}

void testDxfRawSectionAggregateLimit(TestContext& t) {
    const auto makeSection = [](std::size_t pairCount, bool hasRawValues) {
        DRW_RawDxfSection section;
        section.m_name = "LOCAL_SECTION_AGGREGATE";
        section.m_version = DRW::AC1027;
        section.m_hasRawValues = hasRawValues;
        section.m_groups.reserve(pairCount);
        if (hasRawValues)
            section.m_rawValues.reserve(pairCount);
        for (std::size_t i = 0; i < pairCount; ++i) {
            section.m_groups.emplace_back(1000, std::string("payload"));
            if (hasRawValues)
                section.m_rawValues.emplace_back("payload");
        }
        return section;
    };
    constexpr std::size_t maxPairs = DRW::kMaxDxfApplicationGroupPairs;

    DRW_RawDxfSection asciiBoundary = makeSection(maxPairs, true);
    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiBoundary.m_groups.size() == maxPairs
                 && asciiWriter.writeRawDxfSection(asciiBoundary)
                 && !asciiOutput.str().empty(),
             "DXF ASCII raw section aggregate limit is accepted");

    DRW_RawDxfSection binaryBoundary = makeSection(maxPairs, false);
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryBoundary.m_groups.size() == maxPairs
                 && binaryWriter.writeRawDxfSection(binaryBoundary)
                 && !binaryOutput.str().empty(),
             "DXF binary raw section aggregate limit is accepted");

    DRW_RawDxfSection asciiOver = makeSection(maxPairs + 1u, true);
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfSection(asciiOver)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII raw section over-limit aggregate rejects transactionally");

    DRW_RawDxfSection binaryOver = makeSection(maxPairs + 1u, false);
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfSection(binaryOver)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary raw section over-limit aggregate rejects transactionally");
}

void testDxfRawSectionDepthLimit(TestContext& t) {
    const auto makeSection = [](std::size_t depth, bool hasRawValues) {
        DRW_RawDxfSection section;
        section.m_name = "LOCAL_SECTION_DEPTH";
        section.m_version = DRW::AC1027;
        section.m_hasRawValues = hasRawValues;
        section.m_groups.reserve(depth * 2u);
        if (hasRawValues)
            section.m_rawValues.reserve(depth * 2u);
        for (std::size_t i = 0; i < depth; ++i) {
            section.m_groups.emplace_back(102, std::string("{DEPTH"));
            if (hasRawValues)
                section.m_rawValues.emplace_back("{DEPTH");
        }
        for (std::size_t i = 0; i < depth; ++i) {
            section.m_groups.emplace_back(102, std::string("}"));
            if (hasRawValues)
                section.m_rawValues.emplace_back("}");
        }
        return section;
    };
    constexpr std::size_t maxDepth = DRW::kMaxDxfApplicationGroupNesting;

    DRW_RawDxfSection asciiBoundary = makeSection(maxDepth, true);
    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfSection(asciiBoundary)
                 && !asciiOutput.str().empty(),
             "DXF ASCII raw section maximum application-group depth is accepted");

    DRW_RawDxfSection binaryBoundary = makeSection(maxDepth, false);
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfSection(binaryBoundary)
                 && !binaryOutput.str().empty(),
             "DXF binary raw section maximum application-group depth is accepted");

    DRW_RawDxfSection asciiOver = makeSection(maxDepth + 1u, true);
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfSection(asciiOver)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII raw section over-depth rejects transactionally");

    DRW_RawDxfSection binaryOver = makeSection(maxDepth + 1u, false);
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfSection(binaryOver)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary raw section over-depth rejects transactionally");
}

void testDxfRawSectionApplicationGroupValidMarker(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_VALID_MARKER";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(102, std::string("{VALID_GROUP")),
                        DRW_Variant(1000, std::string("payload")),
                        DRW_Variant(102, std::string("}"))};
    section.m_rawValues = {"{VALID_GROUP", "payload", "}"};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "SECTION"}, {2, section.m_name}, {102, "{VALID_GROUP"},
        {1000, "payload"}, {102, "}"}, {0, "ENDSEC"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section accepts valid application-group markers");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual == expected,
             "DXF ASCII raw section replays valid application-group markers");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfSection(binarySection),
             "DXF binary raw section accepts valid application-group markers");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    std::vector<std::pair<int, std::string>> binaryActual;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryActual.emplace_back(binaryCode, binaryReader.getString());
    t.expect(binaryActual == expected,
             "DXF binary raw section replays valid application-group markers");
}

void testDxfRawSectionApplicationGroupMarker(TestContext& t) {
    const std::vector<std::string> invalidMarkers = {"{", "NOT_A_MARKER"};
    for (const std::string& marker : invalidMarkers) {
        DRW_RawDxfSection section;
        section.m_name = "LOCAL_SECTION_MARKER";
        section.m_version = DRW::AC1027;
        section.m_hasRawValues = true;
        section.m_groups = {DRW_Variant(102, marker)};
        section.m_rawValues = {marker};

        std::ostringstream asciiOutput;
        dxfRW asciiWriter("");
        asciiWriter.version = DRW::AC1027;
        asciiWriter.binFile = false;
        asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
        t.expect(!asciiWriter.writeRawDxfSection(section)
                     && asciiOutput.str().empty(),
                 "DXF ASCII raw section invalid marker rejects transactionally");

        DRW_RawDxfSection binarySection = section;
        binarySection.m_hasRawValues = false;
        binarySection.m_rawValues.clear();
        std::ostringstream binaryOutput;
        dxfRW binaryWriter("");
        binaryWriter.version = DRW::AC1027;
        binaryWriter.binFile = true;
        binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
        t.expect(!binaryWriter.writeRawDxfSection(binarySection)
                     && binaryOutput.str().empty(),
                 "DXF binary raw section invalid marker rejects transactionally");
    }
}

void testDxfRawSectionWriterPreflight(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_PREFLIGHT";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(1000, std::string("payload"))};
    section.m_rawValues = {"payload"};

    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    t.expect(!asciiWriter.writeRawDxfSection(section)
                 && asciiWriter.m_writeError && asciiWriter.writer == nullptr,
             "DXF ASCII raw section rejects a missing writer during preflight");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    t.expect(!binaryWriter.writeRawDxfSection(binarySection)
                 && binaryWriter.m_writeError && binaryWriter.writer == nullptr,
             "DXF binary raw section rejects a missing writer during preflight");
}

void testDxfRawSectionWriterStickyError(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_STICKY_ERROR";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(1000, std::string("payload"))};
    section.m_rawValues = {"payload"};

    std::ostringstream output;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&output);
    asciiWriter.writer->markWriteError();
    t.expect(!asciiWriter.writeRawDxfSection(section)
                 && asciiWriter.writer->hasWriteError()
                 && output.str().empty(),
             "DXF ASCII raw section rejects a pre-existing writer error without appending");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    binaryWriter.writer->markWriteError();
    t.expect(!binaryWriter.writeRawDxfSection(binarySection)
                 && binaryWriter.writer->hasWriteError()
                 && binaryOutput.str().empty(),
             "DXF binary raw section rejects a pre-existing writer error without appending");
}

void testDxfOperationShortWriteFailure(TestContext& t) {
    class ShortWriteInterface final : public dx_iface {
    public:
        ShortWriteInterface() : rejectedOutput(&rejecting) {
            cData = &storage;
            currentBlock = storage.mBlock;
            poly.handle = 0xB100u;
            poly.addVertex(DRW_Vertex(1, 2, 0, 0));
            poly.addVertex(DRW_Vertex(3, 4, 0, 0));
            poly.vertlist[0]->handle = 0xB101u;
            poly.vertlist[1]->handle = 0xB102u;
            late.handle = 0xB200u;
            late.secPoint = DRW_Coord(7, 8, 9);
        }
        void writeEntities() override {
            // This callback-local prefix is dead before the later short write.
            emitPrefix();
            std::ostream* original = dxfW->writer->stream();
            if (reject)
                dxfW->writer->setStream(&rejectedOutput);
            polyResult = dxfW->writePolyline(&poly);
            const auto before = dxfW->highWaterHandle();
            lateResult = dxfW->writeLine(&late);
            lateAllocated = dxfW->highWaterHandle() != before;
            dxfW->writer->setStream(original);
        }
        void emitPrefix() {
            DRW_Line prefix;
            prefix.handle = 0xA100u;
            prefix.secPoint = DRW_Coord(4, 5, 6);
            prefixResult = dxfW->writeLine(&prefix);
        }
        dx_data storage;
        RejectingStreambuf rejecting;
        std::ostream rejectedOutput;
        DRW_Polyline poly;
        DRW_Line late;
        bool reject {true}, prefixResult {false}, polyResult {false};
        bool lateResult {false}, lateAllocated {false};
    };
    const auto output = std::filesystem::temp_directory_path()
        / ("libdxfrw-short-write-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{output};
    const std::string fileName = output.string();
    for (const bool binary : {false, true}) {
        { std::ofstream original(output); original << "short write sentinel\n"; }
        ShortWriteInterface adapter;
        dxfRW codec(fileName.c_str());
        adapter.dxfW = &codec;
        codec.setDxfWriteRecordInventoryEnabled(true, 4096u);
        t.expect(!codec.write(&adapter, DRW::AC1027, binary)
                     && adapter.prefixResult && !adapter.polyResult
                     && !adapter.lateResult && !adapter.lateAllocated
                     && codec.dxfWriteRecordHandleCount(0xA100u) == 0u,
                 "actual short append stops all later emission after a successful stack-local prefix");
        std::ifstream preserved(output, std::ios::binary);
        t.expect(std::string(std::istreambuf_iterator<char>(preserved), {}) == "short write sentinel\n"
                     && adapter.poly.handle == 0xB100u
                     && adapter.poly.vertlist[0]->handle == 0xB101u
                     && adapter.poly.vertlist[1]->handle == 0xB102u
                     && adapter.late.handle == 0xB200u,
                 "short append rolls back its compound caller state and preserves the destination/suffix");
        t.expect(codec.getWritingContext()->sourceHandleToMintedMap.empty()
                     && codec.getWritingContext()->writtenSourceEntityHandles.empty()
                     && codec.getLastDiagnostic().code == "emit-failure",
                 "short-write failure discards derived maps without undoing expired prefix records");
        preserved.close();
        adapter.reject = false;
        t.expect(codec.write(&adapter, DRW::AC1027, binary)
                     && adapter.polyResult && adapter.lateResult,
                 "same writer and unchanged failed compound recover after the sink is corrected");
        adapter.dxfW = nullptr;
    }
}

void testDxfRawSectionAppendFailure(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_APPEND_FAILURE";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(1000, std::string("payload"))};
    section.m_rawValues = {"payload"};

    RejectingStreambuf asciiBuffer;
    std::ostream asciiSink(&asciiBuffer);
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiSink);
    t.expect(!asciiWriter.writeRawDxfSection(section)
                 && asciiWriter.m_writeError
                 && asciiWriter.writer->hasWriteError()
                 && asciiBuffer.acceptedBytes() == 0,
             "DXF ASCII raw section rolls back a failed append");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    RejectingStreambuf binaryBuffer;
    std::ostream binarySink(&binaryBuffer);
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binarySink);
    t.expect(!binaryWriter.writeRawDxfSection(binarySection)
                 && binaryWriter.m_writeError
                 && binaryWriter.writer->hasWriteError()
                 && binaryBuffer.acceptedBytes() == 0,
             "DXF binary raw section rolls back a failed append");
}

void testDxfRawObjectAppendFailure(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_APPEND_FAILURE";
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A")),
                     DRW_Variant(1000, std::string("payload"))};
    object.rawValues = {"1A", "payload"};

    RejectingStreambuf asciiBuffer;
    std::ostream asciiSink(&asciiBuffer);
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiSink);
    t.expect(!asciiWriter.writeRawDxfObject(&object)
                 && asciiWriter.m_writeError
                 && asciiWriter.writer->hasWriteError()
                 && asciiBuffer.acceptedBytes() == 0,
             "DXF ASCII raw object rolls back a failed append");

    DRW_RawDxfObject binaryObject = object;
    binaryObject.hasRawValues = false;
    binaryObject.rawValues.clear();
    RejectingStreambuf binaryBuffer;
    std::ostream binarySink(&binaryBuffer);
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binarySink);
    t.expect(!binaryWriter.writeRawDxfObject(&binaryObject)
                 && binaryWriter.m_writeError
                 && binaryWriter.writer->hasWriteError()
                 && binaryBuffer.acceptedBytes() == 0,
             "DXF binary raw object rolls back a failed append");
}

void testDxfRawObjectWriterPreflight(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_PREFLIGHT";
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A")),
                     DRW_Variant(1000, std::string("payload"))};
    object.rawValues = {"1A", "payload"};

    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    t.expect(!asciiWriter.writeRawDxfObject(&object)
                 && asciiWriter.m_writeError && asciiWriter.writer == nullptr,
             "DXF ASCII raw object rejects a missing writer during preflight");

    DRW_RawDxfObject binaryObject = object;
    binaryObject.hasRawValues = false;
    binaryObject.rawValues.clear();
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    t.expect(!binaryWriter.writeRawDxfObject(&binaryObject)
                 && binaryWriter.m_writeError && binaryWriter.writer == nullptr,
             "DXF binary raw object rejects a missing writer during preflight");
}

void testDxfRawObjectVersionCompatibility(TestContext& t) {
    const std::vector<DRW::Version> accepted = {
        DRW::AC1027, DRW::UNKNOWNV};
    for (const DRW::Version taggedVersion : accepted) {
        DRW_RawDxfObject object;
        object.name = "LOCAL_RAW_VERSION_ACCEPTED";
        object.m_version = taggedVersion;
        object.hasRawValues = true;
        object.groups = {DRW_Variant(5, std::string("1A")),
                         DRW_Variant(1000, std::string("payload"))};
        object.rawValues = {"1A", "payload"};

        std::ostringstream asciiOutput;
        dxfRW asciiWriter("");
        asciiWriter.version = DRW::AC1027;
        asciiWriter.binFile = false;
        asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
        t.expect(asciiWriter.writeRawDxfObject(&object)
                     && !asciiOutput.str().empty(),
                 "DXF ASCII raw object accepts matching and unknown versions");

        DRW_RawDxfObject binaryObject = object;
        binaryObject.hasRawValues = false;
        binaryObject.rawValues.clear();
        std::ostringstream binaryOutput;
        dxfRW binaryWriter("");
        binaryWriter.version = DRW::AC1027;
        binaryWriter.binFile = true;
        binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
        t.expect(binaryWriter.writeRawDxfObject(&binaryObject)
                     && !binaryOutput.str().empty(),
                 "DXF binary raw object accepts matching and unknown versions");
    }

    DRW_RawDxfObject mismatched;
    mismatched.name = "LOCAL_RAW_VERSION_MISMATCH";
    mismatched.m_version = DRW::AC1024;
    mismatched.hasRawValues = true;
    mismatched.groups = {DRW_Variant(5, std::string("1A")),
                         DRW_Variant(1000, std::string("payload"))};
    mismatched.rawValues = {"1A", "payload"};

    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&mismatched)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII raw object rejects a mismatched version transactionally");

    DRW_RawDxfObject mismatchedBinary = mismatched;
    mismatchedBinary.hasRawValues = false;
    mismatchedBinary.rawValues.clear();
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&mismatchedBinary)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary raw object rejects a mismatched version transactionally");
}

void testDxfRawObjectEmptyPayload(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_EMPTY_PAYLOAD";
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A"))};
    object.rawValues = {"1A"};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, object.name}, {5, "1A"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII raw object accepts a self-handle-only payload");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual == expected,
             "DXF ASCII raw object emits only name and handle framing");

    DRW_RawDxfObject binaryObject = object;
    binaryObject.hasRawValues = false;
    binaryObject.rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfObject(&binaryObject),
             "DXF binary raw object accepts a self-handle-only payload");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    std::vector<std::pair<int, std::string>> binaryActual;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryActual.emplace_back(binaryCode, binaryReader.getString());
    t.expect(binaryActual == expected,
             "DXF binary raw object emits only name and handle framing");
}

void testDxfRawObjectAggregateLimit(TestContext& t) {
    const auto makeObject = [](std::size_t pairCount, bool hasRawValues) {
        DRW_RawDxfObject object;
        object.name = "LOCAL_RAW_AGGREGATE_LIMIT";
        object.m_version = DRW::AC1027;
        object.hasRawValues = hasRawValues;
        object.groups.reserve(pairCount);
        if (hasRawValues)
            object.rawValues.reserve(pairCount);
        object.groups.emplace_back(5, std::string("1A"));
        if (hasRawValues)
            object.rawValues.emplace_back("1A");
        for (std::size_t i = 1; i < pairCount; ++i) {
            object.groups.emplace_back(1000, std::string("payload"));
            if (hasRawValues)
                object.rawValues.emplace_back("payload");
        }
        return object;
    };
    constexpr std::size_t maxPairs = DRW::kMaxDxfApplicationGroupPairs;

    DRW_RawDxfObject asciiBoundary = makeObject(maxPairs, true);
    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfObject(&asciiBoundary)
                 && !asciiOutput.str().empty(),
             "DXF ASCII raw object accepts the aggregate-pair boundary");

    DRW_RawDxfObject binaryBoundary = makeObject(maxPairs, false);
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfObject(&binaryBoundary)
                 && !binaryOutput.str().empty(),
             "DXF binary raw object accepts the aggregate-pair boundary");

    DRW_RawDxfObject asciiOver = makeObject(maxPairs + 1u, true);
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&asciiOver)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII raw object rejects an over-limit aggregate transactionally");

    DRW_RawDxfObject binaryOver = makeObject(maxPairs + 1u, false);
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&binaryOver)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary raw object rejects an over-limit aggregate transactionally");
}

void testDxfRawObjectApplicationGroupDepth(TestContext& t) {
    const auto makeObject = [](std::size_t depth, bool hasRawValues) {
        DRW_RawDxfObject object;
        object.name = "LOCAL_RAW_DEPTH_LIMIT";
        object.m_version = DRW::AC1027;
        object.hasRawValues = hasRawValues;
        object.groups.reserve(1u + depth * 2u);
        if (hasRawValues)
            object.rawValues.reserve(1u + depth * 2u);
        object.groups.emplace_back(5, std::string("1A"));
        if (hasRawValues)
            object.rawValues.emplace_back("1A");
        for (std::size_t i = 0; i < depth; ++i) {
            object.groups.emplace_back(102, std::string("{DEPTH"));
            if (hasRawValues)
                object.rawValues.emplace_back("{DEPTH");
        }
        for (std::size_t i = 0; i < depth; ++i) {
            object.groups.emplace_back(102, std::string("}"));
            if (hasRawValues)
                object.rawValues.emplace_back("}");
        }
        return object;
    };
    constexpr std::size_t maxDepth = DRW::kMaxDxfApplicationGroupNesting;

    DRW_RawDxfObject asciiBoundary = makeObject(maxDepth, true);
    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfObject(&asciiBoundary)
                 && !asciiOutput.str().empty(),
             "DXF ASCII raw object accepts the application-group depth boundary");

    DRW_RawDxfObject binaryBoundary = makeObject(maxDepth, false);
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfObject(&binaryBoundary)
                 && !binaryOutput.str().empty(),
             "DXF binary raw object accepts the application-group depth boundary");

    DRW_RawDxfObject asciiOver = makeObject(maxDepth + 1u, true);
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&asciiOver)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII raw object rejects over-depth transactionally");

    DRW_RawDxfObject binaryOver = makeObject(maxDepth + 1u, false);
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&binaryOver)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary raw object rejects over-depth transactionally");
}

void testDxfRawObjectApplicationGroupMarker(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_MARKER";
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A")),
                     DRW_Variant(102, std::string("{VALID_GROUP")),
                     DRW_Variant(1000, std::string("payload")),
                     DRW_Variant(102, std::string("}"))};
    object.rawValues = {"1A", "{VALID_GROUP", "payload", "}"};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, object.name}, {5, "1A"}, {102, "{VALID_GROUP"},
        {1000, "payload"}, {102, "}"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII raw object accepts valid application-group markers");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual == expected,
             "DXF ASCII raw object replays valid application-group markers");

    DRW_RawDxfObject binaryObject = object;
    binaryObject.hasRawValues = false;
    binaryObject.rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfObject(&binaryObject),
             "DXF binary raw object accepts valid application-group markers");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    std::vector<std::pair<int, std::string>> binaryActual;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryActual.emplace_back(binaryCode, binaryReader.getString());
    t.expect(binaryActual == expected,
             "DXF binary raw object replays valid application-group markers");

    const std::vector<std::string> invalidMarkers = {"{", "NOT_A_MARKER"};
    for (const std::string& marker : invalidMarkers) {
        DRW_RawDxfObject malformed = object;
        malformed.groups[1] = DRW_Variant(102, marker);
        malformed.rawValues[1] = marker;
        std::ostringstream rejectedAsciiOutput;
        dxfRW rejectingAsciiWriter("");
        rejectingAsciiWriter.version = DRW::AC1027;
        rejectingAsciiWriter.binFile = false;
        rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
            &rejectedAsciiOutput);
        t.expect(!rejectingAsciiWriter.writeRawDxfObject(&malformed)
                     && rejectedAsciiOutput.str().empty(),
                 "DXF ASCII raw object rejects malformed application marker");

        DRW_RawDxfObject malformedBinary = malformed;
        malformedBinary.hasRawValues = false;
        malformedBinary.rawValues.clear();
        std::ostringstream rejectedBinaryOutput;
        dxfRW rejectingBinaryWriter("");
        rejectingBinaryWriter.version = DRW::AC1027;
        rejectingBinaryWriter.binFile = true;
        rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
            &rejectedBinaryOutput);
        t.expect(!rejectingBinaryWriter.writeRawDxfObject(&malformedBinary)
                     && rejectedBinaryOutput.str().empty(),
                 "DXF binary raw object rejects malformed application marker");
    }
}

void testDxfRawObjectApplicationGroupReferenceMatrix(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_REFERENCE_MATRIX";
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {
        DRW_Variant(5, std::string("1A")),
        DRW_Variant(102, std::string("{REFERENCE_MATRIX")),
        DRW_Variant(320, std::string("2A")),
        DRW_Variant(330, std::string("3A")),
        DRW_Variant(350, std::string("4A")),
        DRW_Variant(390, std::string("5A")),
        DRW_Variant(399, std::string("6A")),
        DRW_Variant(480, std::string("1A")),
        DRW_Variant(481, std::string("2A")),
        DRW_Variant(102, std::string("}"))};
    object.rawValues = {"1A", "{REFERENCE_MATRIX", "2A", "3A", "4A",
                        "5A", "6A", "1A", "2A", "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {
        {0x1Au, 0x3Au}, {0x2Au, 0x4Au}, {0x3Au, 0x5Au},
        {0x4Au, 0x6Au}, {0x5Au, 0x7Au}, {0x6Au, 0x8Au}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, object.name}, {5, "3A"}, {102, "{REFERENCE_MATRIX"},
        {320, "2A"}, {330, "5A"}, {350, "6A"}, {390, "7A"},
        {399, "8A"}, {480, "3A"}, {481, "4A"}, {102, "}"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII raw object remaps every handle-reference code family");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual == expected,
             "DXF ASCII raw object reference-code matrix preserves framing");

    DRW_RawDxfObject binaryObject = object;
    binaryObject.hasRawValues = false;
    binaryObject.rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    binaryWriter.setHandleRemap(remap);
    t.expect(binaryWriter.writeRawDxfObject(&binaryObject),
             "DXF binary raw object remaps every handle-reference code family");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    std::vector<std::pair<int, std::string>> binaryActual;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryActual.emplace_back(binaryCode, binaryReader.getString());
    t.expect(binaryActual == expected,
             "DXF binary raw object reference-code matrix preserves framing");
}

void testDxfRawObjectApplicationGroupChunkCodeMatrix(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_CHUNK_CODES";
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups.emplace_back(5, std::string("1A"));
    object.rawValues.emplace_back("1A");
    object.groups.emplace_back(102, std::string("{CHUNK_CODES"));
    object.rawValues.emplace_back("{CHUNK_CODES");
    for (int code = 310; code <= 319; ++code) {
        const std::string value = (code & 1) == 0 ? "A1B2" : "C3D4";
        object.groups.emplace_back(code, value);
        object.rawValues.emplace_back(value);
    }
    object.groups.emplace_back(1004, std::string("01020304"));
    object.rawValues.emplace_back("01020304");
    object.groups.emplace_back(102, std::string("}"));
    object.rawValues.emplace_back("}");

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII raw object replays every binary chunk code");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual.size() == object.groups.size() + 1u
                 && asciiActual[0] == std::make_pair(0, object.name)
                 && asciiActual[1] == std::make_pair(5, std::string("1A")),
             "DXF ASCII raw object preserves chunk-code framing");

    DRW_RawDxfObject binaryObject = object;
    binaryObject.hasRawValues = false;
    binaryObject.rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfObject(&binaryObject),
             "DXF binary raw object replays every binary chunk code");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    std::vector<std::pair<int, std::string>> binaryActual;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryActual.emplace_back(binaryCode, binaryReader.getString());
    t.expect(binaryActual.size() == object.groups.size() + 1u
                 && binaryActual[0] == std::make_pair(0, object.name)
                 && binaryActual[1] == std::make_pair(5, std::string("1A")),
             "DXF binary raw object preserves chunk-code framing");

    DRW_RawDxfObject malformedAscii = object;
    malformedAscii.groups[5] = DRW_Variant(313, std::string("ABC"));
    malformedAscii.rawValues[5] = "ABC";
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&malformedAscii)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII malformed raw-object chunk rejects transactionally");

    DRW_RawDxfObject malformedBinary = binaryObject;
    malformedBinary.groups[5] = DRW_Variant(313, std::string("GG"));
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&malformedBinary)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary malformed raw-object chunk rejects transactionally");
}

void testDxfRawObjectApplicationGroupChunkSize(TestContext& t) {
    const auto makeObject = [](std::size_t byteCount, bool hasRawValues) {
        DRW_RawDxfObject object;
        object.name = "LOCAL_RAW_CHUNK_SIZE";
        object.m_version = DRW::AC1027;
        object.hasRawValues = hasRawValues;
        const std::string chunk(byteCount * 2u, 'A');
        object.groups = {DRW_Variant(5, std::string("1A")),
                         DRW_Variant(310, chunk)};
        if (hasRawValues)
            object.rawValues = {"1A", chunk};
        return object;
    };
    constexpr std::size_t maxChunkBytes = 127u;

    DRW_RawDxfObject asciiBoundary = makeObject(maxChunkBytes, true);
    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfObject(&asciiBoundary)
                 && !asciiOutput.str().empty(),
             "DXF ASCII raw object accepts the 127-byte chunk boundary");

    DRW_RawDxfObject binaryBoundary = makeObject(maxChunkBytes, false);
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfObject(&binaryBoundary)
                 && !binaryOutput.str().empty(),
             "DXF binary raw object accepts the 127-byte chunk boundary");

    DRW_RawDxfObject asciiOver = makeObject(maxChunkBytes + 1u, true);
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&asciiOver)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII raw object rejects a 128-byte chunk transactionally");

    DRW_RawDxfObject binaryOver = makeObject(maxChunkBytes + 1u, false);
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&binaryOver)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary raw object rejects a 128-byte chunk transactionally");
}

void testDxfRawObjectRawValueCardinality(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_VALUES";
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A")),
                     DRW_Variant(1000, std::string("payload"))};
    object.rawValues = {"1A", "payload"};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfObject(&object)
                 && !asciiOutput.str().empty(),
             "DXF ASCII raw object accepts matching raw-value cardinality");

    DRW_RawDxfObject missing = object;
    missing.rawValues.pop_back();
    std::ostringstream missingOutput;
    dxfRW missingWriter("");
    missingWriter.version = DRW::AC1027;
    missingWriter.binFile = false;
    missingWriter.writer = std::make_unique<dxfWriterAscii>(&missingOutput);
    t.expect(!missingWriter.writeRawDxfObject(&missing)
                 && missingOutput.str().empty(),
             "DXF ASCII raw object rejects missing raw-value spelling");

    DRW_RawDxfObject extra = object;
    extra.rawValues.emplace_back("EXTRA");
    std::ostringstream extraOutput;
    dxfRW extraWriter("");
    extraWriter.version = DRW::AC1027;
    extraWriter.binFile = false;
    extraWriter.writer = std::make_unique<dxfWriterAscii>(&extraOutput);
    t.expect(!extraWriter.writeRawDxfObject(&extra)
                 && extraOutput.str().empty(),
             "DXF ASCII raw object rejects extra raw-value spelling");

    DRW_RawDxfObject binaryObject = object;
    binaryObject.hasRawValues = false;
    binaryObject.rawValues.assign(binaryObject.groups.size(), UTF8STRING());
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfObject(&binaryObject)
                 && !binaryOutput.str().empty(),
             "DXF binary raw object accepts empty raw-value placeholders");
}

void testDxfRawObjectRemapChain(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_REMAP_CHAIN";
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("2A")),
                     DRW_Variant(330, std::string("3A"))};
    object.rawValues = {"2A", "3A"};
    const std::map<std::uint32_t, std::uint32_t> remap = {
        {0x2Au, 0x3Au}, {0x3Au, 0x4Au}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, object.name}, {5, "3A"}, {330, "4A"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII raw object applies one remap step per handle");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual == expected,
             "DXF ASCII raw object preserves one-step remap semantics");

    DRW_RawDxfObject binaryObject = object;
    binaryObject.hasRawValues = false;
    binaryObject.rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    binaryWriter.setHandleRemap(remap);
    t.expect(binaryWriter.writeRawDxfObject(&binaryObject),
             "DXF binary raw object applies one remap step per handle");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    std::vector<std::pair<int, std::string>> binaryActual;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryActual.emplace_back(binaryCode, binaryReader.getString());
    t.expect(binaryActual == expected,
             "DXF binary raw object preserves one-step remap semantics");
}

void testDxfRawObjectWideHandleReplay(TestContext& t) {
    const std::string wideSelf = "123456789ABCDEF0";
    const std::string wideOwner = "FEDCBA9876543210";
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_WIDE_HANDLE";
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, wideSelf), DRW_Variant(330, wideOwner)};
    object.rawValues = {wideSelf, wideOwner};
    const std::map<std::uint32_t, std::uint32_t> narrowRemap = {
        {0x1Au, 0x2Au}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, object.name}, {5, wideSelf}, {330, wideOwner}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(narrowRemap);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII raw object accepts wide handle lexemes");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    asciiReader.setAllowWideHandleLexemes(true);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual == expected,
             "DXF ASCII raw object preserves wide handles beyond remap width");

    DRW_RawDxfObject binaryObject = object;
    binaryObject.hasRawValues = false;
    binaryObject.rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    binaryWriter.setHandleRemap(narrowRemap);
    t.expect(binaryWriter.writeRawDxfObject(&binaryObject),
             "DXF binary raw object accepts wide handle lexemes");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.setAllowWideHandleLexemes(true);
    std::vector<std::pair<int, std::string>> binaryActual;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryActual.emplace_back(binaryCode, binaryReader.getString());
    t.expect(binaryActual == expected,
             "DXF binary raw object preserves wide handles beyond remap width");
}

void testDxfRawObjectMalformedHandle(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_BAD_HANDLE";
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A")),
                     DRW_Variant(330, std::string("2A")),
                     DRW_Variant(340, std::string("3A"))};
    object.rawValues = {"1A", "2A", "3A"};

    const std::vector<std::pair<std::size_t, std::string>> malformed = {
        {0u, "not-hex"}, {1u, "owner?"}, {2u, "reference?"}};
    for (const auto& item : malformed) {
        DRW_RawDxfObject asciiObject = object;
        asciiObject.groups[item.first] = DRW_Variant(
            asciiObject.groups[item.first].code(), item.second);
        asciiObject.rawValues[item.first] = item.second;
        std::ostringstream rejectedAsciiOutput;
        dxfRW rejectingAsciiWriter("");
        rejectingAsciiWriter.version = DRW::AC1027;
        rejectingAsciiWriter.binFile = false;
        rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
            &rejectedAsciiOutput);
        t.expect(!rejectingAsciiWriter.writeRawDxfObject(&asciiObject)
                     && rejectingAsciiWriter.m_writeError
                     && rejectedAsciiOutput.str().empty(),
                 "DXF ASCII malformed raw-object handle rejects transactionally");

        DRW_RawDxfObject binaryObject = asciiObject;
        binaryObject.hasRawValues = false;
        binaryObject.rawValues.clear();
        std::ostringstream rejectedBinaryOutput;
        dxfRW rejectingBinaryWriter("");
        rejectingBinaryWriter.version = DRW::AC1027;
        rejectingBinaryWriter.binFile = true;
        rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
            &rejectedBinaryOutput);
        t.expect(!rejectingBinaryWriter.writeRawDxfObject(&binaryObject)
                     && rejectingBinaryWriter.m_writeError
                     && rejectedBinaryOutput.str().empty(),
                 "DXF binary malformed raw-object handle rejects transactionally");
    }
}

void testDxfRawSectionApplicationGroupReferenceMatrix(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_REFERENCE_MATRIX";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {
        DRW_Variant(102, std::string("{SECTION_REFERENCE_MATRIX")),
        DRW_Variant(320, std::string("2A")),
        DRW_Variant(330, std::string("3A")),
        DRW_Variant(350, std::string("4A")),
        DRW_Variant(390, std::string("5A")),
        DRW_Variant(399, std::string("6A")),
        DRW_Variant(480, std::string("1A")),
        DRW_Variant(481, std::string("2A")),
        DRW_Variant(102, std::string("}"))};
    section.m_rawValues = {"{SECTION_REFERENCE_MATRIX", "2A", "3A", "4A",
                           "5A", "6A", "1A", "2A", "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {
        {0x1Au, 0x3Au}, {0x2Au, 0x4Au}, {0x3Au, 0x5Au},
        {0x4Au, 0x6Au}, {0x5Au, 0x7Au}, {0x6Au, 0x8Au}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "SECTION"},
        {2, "LOCAL_SECTION_REFERENCE_MATRIX"},
        {102, "{SECTION_REFERENCE_MATRIX"},
        {320, "2A"},
        {330, "5A"},
        {350, "6A"},
        {390, "7A"},
        {399, "8A"},
        {480, "3A"},
        {481, "4A"},
        {102, "}"},
        {0, "ENDSEC"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section remaps every handle-reference code family");
    int code = 0;
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    bool asciiShape = true;
    for (const auto& item : expected) {
        if (!asciiReader.readRec(&code) || code != item.first
            || asciiReader.getString() != item.second) {
            asciiShape = false;
            break;
        }
    }
    t.expect(asciiShape,
             "DXF ASCII raw section reference-code matrix preserves framing");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    binaryWriter.setHandleRemap(remap);
    t.expect(binaryWriter.writeRawDxfSection(binarySection),
             "DXF binary raw section remaps every handle-reference code family");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    bool binaryShape = true;
    for (const auto& item : expected) {
        if (!binaryReader.readRec(&code) || code != item.first
            || binaryReader.getString() != item.second) {
            binaryShape = false;
            break;
        }
    }
    t.expect(binaryShape,
             "DXF binary raw section reference-code matrix preserves framing");
}

void testDxfArbitraryHandlePayloads(TestContext& t) {
    // Autodesk's 320-329 values are carried as-is, even if they happen to
    // equal a remapped source handle. Pointer/owner codes still translate.
    std::vector<DRW_Variant> payload;
    std::vector<std::pair<int, std::string>> expected;
    for (int code = 320; code <= 329; ++code) {
        payload.emplace_back(code, std::string("14"));
        expected.emplace_back(code, "14");
    }
    payload.emplace_back(320, std::string("DEAD"));
    payload.emplace_back(329, std::string("FEDCBA9876543210"));
    expected.emplace_back(320, "DEAD");
    expected.emplace_back(329, "FEDCBA9876543210");
    for (const int code : {330, 340, 350, 360, 390, 480}) {
        payload.emplace_back(code, std::string("14"));
        expected.emplace_back(code, "200");
    }
    const auto handles = [](const std::string& bytes, bool binary,
                            bool xrecordBody) {
        std::stringstream records(bytes);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&records))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&records));
        reader->setAllowWideHandleLexemes(true);
        std::vector<std::pair<int, std::string>> result;
        bool inBody = !xrecordBody;
        int code = 0;
        while (reader->readRec(&code)) {
            if (xrecordBody && code == 100
                && reader->getString() == "AcDbXrecord")
                inBody = true;
            if (inBody && ((code >= 320 && code <= 369)
                           || code == 390 || code == 480 || code == 1005))
                result.emplace_back(code, reader->getString());
        }
        return result;
    };
    for (const bool binary : {false, true}) {
        for (int route = 0; route < 4; ++route) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1027;
            writer.binFile = binary;
            if (binary)
                writer.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                writer.writer = std::make_unique<dxfWriterAscii>(&output);
            writer.setHandleRemap({{0x14u, 0x200u}});
            bool written = false;
            auto routeExpected = expected;
            if (route == 0) {
                DRW_RawDxfObject object;
                object.name = "LOCAL_ARBITRARY_HANDLES";
                object.m_version = DRW::AC1027;
                object.groups.emplace_back(5, std::string("70"));
                object.groups.insert(object.groups.end(), payload.begin(),
                                     payload.end());
                written = writer.writeRawDxfObject(&object);
            } else if (route == 1) {
                std::list<DRW_Variant> group;
                group.emplace_back(102, std::string("{LOCAL_HANDLES"));
                group.insert(group.end(), payload.begin(), payload.end());
                group.emplace_back(102, std::string("}"));
                written = writer.writeAppData({group});
            } else if (route == 2) {
                // The wider 390/480 roles remain covered by raw/app/section
                // routes. They are outside XRECORD's application envelope:
                // assert refusal of the original mixed payload separately.
                std::ostringstream invalidOutput;
                dxfRW invalidWriter("");
                invalidWriter.version = DRW::AC1027;
                invalidWriter.binFile = binary;
                if (binary) invalidWriter.writer = std::make_unique<dxfWriterBinary>(&invalidOutput);
                else invalidWriter.writer = std::make_unique<dxfWriterAscii>(&invalidOutput);
                DRW_XRecord invalidRecord;
                invalidRecord.handle = 0x70u;
                invalidRecord.m_dataEntries = payload;
                t.expect(!invalidWriter.writeXRecord(&invalidRecord) && invalidOutput.str().empty(),
                         "wide handle roles cannot masquerade as XRECORD application data");
                DRW_XRecord record;
                record.handle = 0x70u;
                record.m_dataEntries.assign(payload.begin(), payload.end() - 2);
                routeExpected.resize(expected.size() - 2u);
                written = writer.writeXRecord(&record);
            } else {
                DRW_RawDxfSection section;
                section.m_name = "LOCAL_ARBITRARY_HANDLES";
                section.m_version = DRW::AC1027;
                section.m_groups = payload;
                written = writer.writeRawDxfSection(section);
            }
            t.expect(written && handles(output.str(), binary, route == 2)
                                    == routeExpected,
                     "arbitrary handles survive raw/app/XRECORD/section replay while references remap");
        }
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = binary;
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);
        writer.setHandleRemap({{0x14u, 0x200u}});
        DRW_Variant app(1001, std::string("LOCAL_HANDLES"));
        DRW_Variant reference(1005, std::string("14"));
        t.expect(writer.writeExtData(
                     std::vector<DRW_Variant*>{&app, &reference})
                     && handles(output.str(), binary, false)
                        == std::vector<std::pair<int, std::string>>{{1005, "200"}},
                 "XDATA handle follows reference remapping within its application group");
    }
}

void testRawCapture(TestContext& t) {
    std::stringstream records("260\n2147483647\n482\n3.14\n1004\nAB\n");
    dxfRW owner("");
    owner.binFile = false;
    owner.reader = std::make_unique<dxfReaderAscii>(&records);
    DRW_RawDxfObject object;
    int code = 0;
    while (owner.reader->readRec(&code))
        t.expect(owner.captureRawGroup(object, code),
                 "raw DXF capture accepts canonical group kind");
    t.expect(object.groups.size() == 3 && object.rawValues.size() == 3
                 && object.hasRawValues,
             "raw DXF capture retains parallel source spellings");
    if (object.groups.size() == 3 && object.rawValues.size() == 3) {
        t.expect(object.groups[0].type() == DRW_Variant::STRING
                     && object.groups[0].c_str() != nullptr
                     && object.groups[0].c_str() == std::string("2147483647"),
                 "raw DXF capture stores unknown code 260 as its source string");
        t.expect(object.groups[1].type() == DRW_Variant::STRING
                     && object.groups[1].c_str() != nullptr
                     && object.groups[1].c_str() == std::string("3.14")
                     && object.rawValues[1] == "3.14",
                 "raw DXF capture preserves unknown source spelling");
        t.expect(object.groups[2].type() == DRW_Variant::STRING
                     && object.rawValues[2] == "AB",
                 "raw DXF capture preserves binary chunk text");
    }
}
}
