#line 18026 "tests/wave1_tests.cpp"
namespace {
void testDxfRawEntityHandleDiagnostics(TestContext& t) {
    const std::string malformedEntityRecords =
        "0\nSECTION\n2\nENTITIES\n0\nLOCAL_RAW_ENTITY\n5\n4A\n"
        "330\nnot-owner\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface interface_;
    dxfRW reader("");
    std::string input = malformedEntityRecords;
    t.expect(!reader.readAscii(&interface_, false, input)
                 && reader.getError() == DRW::BAD_READ_ENTITIES
                 && interface_.entities.empty(),
             "DXF malformed raw entity handle preserves stage and callback policy");
    const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
    t.expect(diagnostic.operation == DRW::OperationKind::Read
                 && diagnostic.phase == DRW::OperationPhase::Validation
                 && diagnostic.cause == DRW::OperationCause::ValidationFailure
                 && diagnostic.code == "invalid-handle"
                 && diagnostic.message.find("handle reference")
                        != std::string::npos,
             "DXF raw entity carries field-context handle diagnostic");

    std::ostringstream binarySource;
    dxfWriterBinary binaryWriter(&binarySource);
    binaryWriter.writeString(0, "SECTION");
    binaryWriter.writeString(2, "ENTITIES");
    binaryWriter.writeString(0, "LOCAL_BINARY_RAW_ENTITY");
    binaryWriter.writeString(5, "4A");
    binaryWriter.writeString(330, "not-owner");
    binaryWriter.writeString(0, "ENDSEC");
    binaryWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(
        DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!binaryReader.processDxf()
                 && binaryReader.getError() == DRW::BAD_READ_ENTITIES
                 && binaryInterface.entities.empty(),
             "binary malformed raw entity handle preserves stage and callback");
    const DRW_OperationDiagnostic binaryDiagnostic =
        binaryReader.getLastDiagnostic();
    t.expect(binaryDiagnostic.operation == DRW::OperationKind::Read
                 && binaryDiagnostic.phase == DRW::OperationPhase::Validation
                 && binaryDiagnostic.cause
                        == DRW::OperationCause::ValidationFailure
                 && binaryDiagnostic.code == "invalid-handle"
                 && binaryDiagnostic.message.find("handle reference")
                        != std::string::npos,
             "binary raw entity carries field-context handle diagnostic");

    const std::string duplicateEntityRecords =
        "0\nSECTION\n2\nENTITIES\n0\nLOCAL_ENTITY_FIRST\n5\n5A\n"
        "0\nLOCAL_ENTITY_SECOND\n5\n5A\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface duplicateInterface;
    dxfRW duplicateReader("");
    std::string duplicateInput = duplicateEntityRecords;
    t.expect(!duplicateReader.readAscii(&duplicateInterface, false,
                                        duplicateInput)
                 && duplicateReader.getError() == DRW::BAD_CODE_PARSED
                 && duplicateInterface.entities.size() == 1,
             "DXF raw entity duplicate preserves error and prior callback");
    const DRW_OperationDiagnostic duplicateDiagnostic =
        duplicateReader.getLastDiagnostic();
    t.expect(duplicateDiagnostic.code == "duplicate-handle"
                 && duplicateDiagnostic.hasHandle
                 && duplicateDiagnostic.handle == 0x5Au
                 && duplicateDiagnostic.message.find("self handle")
                        != std::string::npos,
             "DXF raw entity duplicate records structured handle context");

    const std::string duplicateEntitySections =
        "0\nSECTION\n2\nENTITIES\n0\nLOCAL_ENTITY_SECTION_FIRST\n5\n6A\n"
        "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n"
        "0\nLOCAL_ENTITY_SECTION_SECOND\n5\n6A\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface sectionInterface;
    dxfRW sectionReader("");
    std::string sectionInput = duplicateEntitySections;
    t.expect(!sectionReader.readAscii(&sectionInterface, false, sectionInput)
                 && sectionReader.getError() == DRW::BAD_CODE_PARSED
                 && sectionInterface.entities.size() == 1,
             "DXF raw entity duplicates remain scoped across sections");

    const std::string singleEntity =
        "0\nSECTION\n2\nENTITIES\n0\nLOCAL_ENTITY_FRESH\n5\n5A\n"
        "0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface firstSession;
    ProfileProbeInterface secondSession;
    dxfRW freshReader("");
    std::string firstInput = singleEntity;
    std::string secondInput = singleEntity;
    t.expect(freshReader.readAscii(&firstSession, false, firstInput)
                 && firstSession.entities.size() == 1,
             "DXF raw entity first session accepts the handle");
    t.expect(freshReader.readAscii(&secondSession, false, secondInput)
                 && secondSession.entities.size() == 1,
             "DXF raw entity fresh session resets handle scope");

    std::ostringstream binaryDuplicateSource;
    dxfWriterBinary binaryDuplicateWriter(&binaryDuplicateSource);
    binaryDuplicateWriter.writeString(0, "SECTION");
    binaryDuplicateWriter.writeString(2, "ENTITIES");
    binaryDuplicateWriter.writeString(0, "LOCAL_BINARY_ENTITY_FIRST");
    binaryDuplicateWriter.writeString(5, "5A");
    binaryDuplicateWriter.writeString(0, "LOCAL_BINARY_ENTITY_SECOND");
    binaryDuplicateWriter.writeString(5, "5A");
    binaryDuplicateWriter.writeString(0, "ENDSEC");
    binaryDuplicateWriter.writeString(0, "EOF");
    std::stringstream binaryDuplicateInput(binaryDuplicateSource.str());
    ProfileProbeInterface binaryDuplicateInterface;
    dxfRW binaryDuplicateReader("");
    binaryDuplicateReader.binFile = true;
    binaryDuplicateReader.reader = std::make_unique<dxfReaderBinary>(
        &binaryDuplicateInput);
    binaryDuplicateReader.reader->setClassifierProfile(
        DxfClassifierProfile::StandaloneSafe);
    binaryDuplicateReader.iface = &binaryDuplicateInterface;
    binaryDuplicateReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!binaryDuplicateReader.processDxf()
                 && binaryDuplicateReader.getError() == DRW::BAD_CODE_PARSED
                 && binaryDuplicateInterface.entities.size() == 1,
             "binary raw entity duplicate preserves prior callback");
    const DRW_OperationDiagnostic binaryDuplicateDiagnostic =
        binaryDuplicateReader.getLastDiagnostic();
    t.expect(binaryDuplicateDiagnostic.code == "duplicate-handle"
                 && binaryDuplicateDiagnostic.hasHandle
                 && binaryDuplicateDiagnostic.handle == 0x5Au,
             "binary raw entity duplicate records handle context");
}

void testDxfRawEntityWideHandleReplay(TestContext& t) {
    const std::string wideHandle = "123456789ABCDEF0";
    const std::string content =
        "0\nSECTION\n2\nENTITIES\n0\nLOCAL_WIDE_ENTITY\n5\n"
        + wideHandle + "\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface interface_;
    dxfRW reader("");
    std::string input = content;
    t.expect(reader.readAscii(&interface_, false, input)
                 && interface_.entities.size() == 1,
             "DXF raw entity captures a wide self handle");
    if (interface_.entities.size() != 1)
        return;
    const DRW_RawDxfObject& captured = interface_.entities.front();
    t.expect(captured.groups.size() == 1
                 && captured.groups.front().code() == 5
                 && captured.groups.front().type() == DRW_Variant::STRING
                 && std::string(captured.groups.front().c_str()) == wideHandle
                 && captured.rawValues.size() == 1
                 && captured.rawValues.front() == wideHandle
                 && captured.handle == 0,
             "DXF raw entity preserves wide lexeme without narrowing");

    std::ostringstream asciiReplay;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiReplay);
    DRW_RawDxfObject asciiCopy = captured;
    asciiCopy.m_version = DRW::AC1027;
    t.expect(asciiWriter.writeRawDxfObject(&asciiCopy),
             "DXF raw entity wide handle replays through ASCII");
    std::stringstream asciiRecords(asciiReplay.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    int code = 0;
    t.expect(asciiReader.readRec(&code) && code == 0
                 && asciiReader.getString() == "LOCAL_WIDE_ENTITY"
                 && asciiReader.readRec(&code) && code == 5
                 && asciiReader.getString() == wideHandle,
             "DXF ASCII replay retains the wide self-handle spelling");

    std::ostringstream binarySource;
    dxfWriterBinary binarySourceWriter(&binarySource);
    binarySourceWriter.writeString(0, "SECTION");
    binarySourceWriter.writeString(2, "ENTITIES");
    binarySourceWriter.writeString(0, "LOCAL_WIDE_ENTITY");
    binarySourceWriter.writeString(5, wideHandle);
    binarySourceWriter.writeString(0, "ENDSEC");
    binarySourceWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(
        DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(binaryReader.processDxf()
                 && binaryInterface.entities.size() == 1,
             "binary DXF raw entity captures a wide self handle");
    if (binaryInterface.entities.size() == 1) {
        const DRW_RawDxfObject& binaryCaptured = binaryInterface.entities.front();
        t.expect(binaryCaptured.groups.size() == 1
                     && binaryCaptured.groups.front().code() == 5
                     && std::string(binaryCaptured.groups.front().c_str())
                            == wideHandle
                     && binaryCaptured.handle == 0,
                 "binary DXF raw entity keeps wide handle un-narrowed");

        std::ostringstream binaryReplay;
        dxfRW binaryWriter("");
        binaryWriter.version = DRW::AC1027;
        binaryWriter.binFile = true;
        binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryReplay);
        DRW_RawDxfObject binaryCopy = binaryCaptured;
        binaryCopy.m_version = DRW::AC1027;
        t.expect(binaryWriter.writeRawDxfObject(&binaryCopy),
                 "DXF raw entity wide handle replays through binary");
        std::stringstream binaryReplayInput(binaryReplay.str());
        dxfReaderBinary binaryReplayReader(&binaryReplayInput);
        binaryReplayReader.setClassifierProfile(
            DxfClassifierProfile::StandaloneSafe);
        t.expect(binaryReplayReader.readRec(&code) && code == 0
                     && binaryReplayReader.getString() == "LOCAL_WIDE_ENTITY"
                     && binaryReplayReader.readRec(&code) && code == 5
                     && binaryReplayReader.getString() == wideHandle,
                 "DXF binary replay retains the wide self-handle spelling");
    }
}

void testDxfRawEntityHandleRemap(TestContext& t) {
    const std::string wideHandle = "123456789ABCDEF0";
    const std::string wideReference = "FEDCBA9876543210";
    DRW_RawDxfObject object;
    object.name = "LOCAL_REMAP_ENTITY";
    object.handle = 0x1Au;
    object.parentHandle = 0x2Au;
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A")),
                     DRW_Variant(330, std::string("2A")),
                     DRW_Variant(340, wideReference)};
    object.rawValues = {"1A", "2A", wideReference};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap({{0x1Au, 0x3Au}, {0x2Au, 0x4Au}});
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF raw entity remaps narrow handles through ASCII replay");
    int code = 0;
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    asciiReader.setAllowWideHandleLexemes(true);
    t.expect(asciiReader.readRec(&code) && code == 0
                 && asciiReader.readRec(&code) && code == 5
                 && asciiReader.getString() == "3A"
                 && asciiReader.readRec(&code) && code == 330
                 && asciiReader.getString() == "4A"
                 && asciiReader.readRec(&code) && code == 340
                 && asciiReader.getString() == wideReference,
             "DXF ASCII remap preserves wide reference identity verbatim");

    DRW_RawDxfObject wideObject;
    wideObject.name = "LOCAL_WIDE_REMAP_ENTITY";
    wideObject.m_version = DRW::AC1027;
    wideObject.groups = {DRW_Variant(5, wideHandle),
                         DRW_Variant(330, wideReference)};
    std::ostringstream wideOutput;
    dxfRW wideWriter("");
    wideWriter.version = DRW::AC1027;
    wideWriter.binFile = false;
    wideWriter.writer = std::make_unique<dxfWriterAscii>(&wideOutput);
    wideWriter.setHandleRemap({{0x1Au, 0x3Au}});
    t.expect(wideWriter.writeRawDxfObject(&wideObject),
             "DXF wide raw entity ignores non-representable remap keys");
    std::stringstream wideRecords(wideOutput.str());
    dxfReaderAscii wideReader(&wideRecords);
    wideReader.setAllowWideHandleLexemes(true);
    t.expect(wideReader.readRec(&code) && code == 0
                 && wideReader.readRec(&code) && code == 5
                 && wideReader.getString() == wideHandle
                 && wideReader.readRec(&code) && code == 330
                 && wideReader.getString() == wideReference,
             "DXF wide ASCII self/reference handles remain lossless");

    DRW_RawDxfObject binaryObject = object;
    binaryObject.hasRawValues = false;
    binaryObject.rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    binaryWriter.setHandleRemap({{0x1Au, 0x3Au}, {0x2Au, 0x4Au}});
    t.expect(binaryWriter.writeRawDxfObject(&binaryObject),
             "DXF raw entity remaps narrow handles through binary replay");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.setAllowWideHandleLexemes(true);
    t.expect(binaryReader.readRec(&code) && code == 0
                 && binaryReader.readRec(&code) && code == 5
                 && binaryReader.getString() == "3A"
                 && binaryReader.readRec(&code) && code == 330
                 && binaryReader.getString() == "4A"
                 && binaryReader.readRec(&code) && code == 340
                 && binaryReader.getString() == wideReference,
             "DXF binary remap preserves wide reference identity verbatim");

    DRW_RawDxfObject malformedAscii = object;
    malformedAscii.groups.push_back(
        DRW_Variant(90, std::string("not-an-int")));
    malformedAscii.rawValues.push_back("not-an-int");
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    rejectingAsciiWriter.setHandleRemap({{0x1Au, 0x3Au}, {0x2Au, 0x4Au}});
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&malformedAscii)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII remap rolls back when a trailing group is malformed");

    DRW_RawDxfObject malformedBinary = binaryObject;
    malformedBinary.groups.push_back(DRW_Variant(1004, std::string("ABC")));
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    rejectingBinaryWriter.setHandleRemap({{0x1Au, 0x3Au}, {0x2Au, 0x4Au}});
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&malformedBinary)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary remap rolls back malformed trailing chunks");
}

void testDxfRawEntityApplicationGroupRemap(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_REACTOR_REMAP_ENTITY";
    object.handle = 0x1Au;
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A")),
                     DRW_Variant(102, std::string("{ACAD_REACTORS")),
                     DRW_Variant(330, std::string("2A")),
                     DRW_Variant(102, std::string("{NESTED_REFS")),
                     DRW_Variant(340, std::string("3A")),
                     DRW_Variant(102, std::string("}")),
                     DRW_Variant(102, std::string("}"))};
    object.rawValues = {"1A", "{ACAD_REACTORS", "2A", "{NESTED_REFS",
                        "3A", "}", "}"};

    const std::map<std::uint32_t, std::uint32_t> remap = {
        {0x1Au, 0x3Au}, {0x2Au, 0x4Au}, {0x3Au, 0x5Au}};
    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF raw entity remaps nested application-group references through ASCII");

    int code = 0;
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    asciiReader.setAllowWideHandleLexemes(true);
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "LOCAL_REACTOR_REMAP_ENTITY"},
        {5, "3A"},
        {102, "{ACAD_REACTORS"},
        {330, "4A"},
        {102, "{NESTED_REFS"},
        {340, "5A"},
        {102, "}"},
        {102, "}"}};
    bool asciiShape = true;
    for (const auto& item : expected) {
        if (!asciiReader.readRec(&code) || code != item.first
            || asciiReader.getString() != item.second) {
            asciiShape = false;
            break;
        }
    }
    t.expect(asciiShape,
             "DXF ASCII replay preserves balanced nested application groups");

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
             "DXF raw entity remaps nested application-group references through binary");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.setAllowWideHandleLexemes(true);
    bool binaryShape = true;
    for (const auto& item : expected) {
        if (!binaryReader.readRec(&code) || code != item.first
            || binaryReader.getString() != item.second) {
            binaryShape = false;
            break;
        }
    }
    t.expect(binaryShape,
             "DXF binary replay preserves balanced nested application groups");

    DRW_RawDxfObject malformedAscii = object;
    malformedAscii.groups.pop_back();
    malformedAscii.rawValues.pop_back();
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    rejectingAsciiWriter.setHandleRemap(remap);
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&malformedAscii)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII nested application-group depth rejects transactionally");

    DRW_RawDxfObject malformedBinary = binaryObject;
    malformedBinary.groups.pop_back();
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    rejectingBinaryWriter.setHandleRemap(remap);
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&malformedBinary)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary nested application-group depth rejects transactionally");
}

void testDxfRawEntityApplicationGroupDepth(TestContext& t) {
    const auto makeObject = [](std::size_t depth, bool hasRawValues) {
        DRW_RawDxfObject object;
        object.name = "LOCAL_DEPTH_ENTITY";
        object.handle = 0x1Au;
        object.m_version = DRW::AC1027;
        object.hasRawValues = hasRawValues;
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
             "DXF ASCII application-group maximum depth is accepted");

    DRW_RawDxfObject binaryBoundary = makeObject(maxDepth, false);
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfObject(&binaryBoundary)
                 && !binaryOutput.str().empty(),
             "DXF binary application-group maximum depth is accepted");

    DRW_RawDxfObject asciiOver = makeObject(maxDepth + 1u, true);
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&asciiOver)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII over-limit application-group depth rejects transactionally");

    DRW_RawDxfObject binaryOver = makeObject(maxDepth + 1u, false);
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&binaryOver)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary over-limit application-group depth rejects transactionally");
}

void testDxfRawEntityApplicationGroupAggregate(TestContext& t) {
    const auto makeObject = [](std::size_t pairCount, bool hasRawValues) {
        DRW_RawDxfObject object;
        object.name = "LOCAL_AGGREGATE_ENTITY";
        object.handle = 0x1Au;
        object.m_version = DRW::AC1027;
        object.hasRawValues = hasRawValues;
        object.groups.emplace_back(5, std::string("1A"));
        if (hasRawValues)
            object.rawValues.emplace_back("1A");

        const std::size_t remaining = pairCount - 1u;
        const std::size_t markerPairs = remaining / 2u;
        for (std::size_t i = 0; i < markerPairs; ++i) {
            object.groups.emplace_back(102, std::string("{AGGREGATE"));
            object.groups.emplace_back(102, std::string("}"));
            if (hasRawValues) {
                object.rawValues.emplace_back("{AGGREGATE");
                object.rawValues.emplace_back("}");
            }
        }
        if (object.groups.size() < pairCount) {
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
    t.expect(asciiBoundary.groups.size() == maxPairs
                 && asciiWriter.writeRawDxfObject(&asciiBoundary)
                 && !asciiOutput.str().empty(),
             "DXF ASCII application-group aggregate limit is accepted");

    DRW_RawDxfObject binaryBoundary = makeObject(maxPairs, false);
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryBoundary.groups.size() == maxPairs
                 && binaryWriter.writeRawDxfObject(&binaryBoundary)
                 && !binaryOutput.str().empty(),
             "DXF binary application-group aggregate limit is accepted");

    DRW_RawDxfObject asciiOver = makeObject(maxPairs + 1u, true);
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(asciiOver.groups.size() == maxPairs + 1u
                 && !rejectingAsciiWriter.writeRawDxfObject(&asciiOver)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII over-limit application-group aggregate rejects transactionally");

    DRW_RawDxfObject binaryOver = makeObject(maxPairs + 1u, false);
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(binaryOver.groups.size() == maxPairs + 1u
                 && !rejectingBinaryWriter.writeRawDxfObject(&binaryOver)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary over-limit application-group aggregate rejects transactionally");
}

void testDxfRawEntityApplicationGroupMarker(TestContext& t) {
    const std::vector<std::string> invalidMarkers = {"{", "NOT_A_MARKER"};
    for (const std::string& marker : invalidMarkers) {
        DRW_RawDxfObject asciiObject;
        asciiObject.name = "LOCAL_MARKER_ENTITY";
        asciiObject.handle = 0x1Au;
        asciiObject.m_version = DRW::AC1027;
        asciiObject.hasRawValues = true;
        asciiObject.groups = {DRW_Variant(5, std::string("1A")),
                              DRW_Variant(102, marker)};
        asciiObject.rawValues = {"1A", marker};
        std::ostringstream asciiOutput;
        dxfRW asciiWriter("");
        asciiWriter.version = DRW::AC1027;
        asciiWriter.binFile = false;
        asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
        t.expect(!asciiWriter.writeRawDxfObject(&asciiObject)
                     && asciiOutput.str().empty(),
                 "DXF ASCII invalid application-group marker rejects transactionally");

        DRW_RawDxfObject binaryObject = asciiObject;
        binaryObject.hasRawValues = false;
        binaryObject.rawValues.clear();
        std::ostringstream binaryOutput;
        dxfRW binaryWriter("");
        binaryWriter.version = DRW::AC1027;
        binaryWriter.binFile = true;
        binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
        t.expect(!binaryWriter.writeRawDxfObject(&binaryObject)
                     && binaryOutput.str().empty(),
                 "DXF binary invalid application-group marker rejects transactionally");
    }
}

void testDxfRawEntityApplicationGroupReferenceMatrix(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_REFERENCE_MATRIX_ENTITY";
    object.handle = 0x1Au;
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
        {0, "LOCAL_REFERENCE_MATRIX_ENTITY"},
        {5, "3A"},
        {102, "{REFERENCE_MATRIX"},
        {320, "2A"},
        {330, "5A"},
        {350, "6A"},
        {390, "7A"},
        {399, "8A"},
        {480, "3A"},
        {481, "4A"},
        {102, "}"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII remaps every handle-reference code family in an application group");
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
             "DXF ASCII application-group reference-code matrix replays losslessly");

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
             "DXF binary remaps every handle-reference code family in an application group");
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
             "DXF binary application-group reference-code matrix replays losslessly");
}

void testDxfRawEntityApplicationGroupBinaryChunks(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_BINARY_GROUP_ENTITY";
    object.handle = 0x1Au;
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A")),
                     DRW_Variant(102, std::string("{BINARY_PAYLOAD")),
                     DRW_Variant(330, std::string("2A")),
                     DRW_Variant(310, std::string("ABCD")),
                     DRW_Variant(1004, std::string("0102")),
                     DRW_Variant(102, std::string("}"))};
    object.rawValues = {"1A", "{BINARY_PAYLOAD", "2A", "ABCD", "0102", "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {{0x1Au, 0x3Au},
                                                           {0x2Au, 0x4Au}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "LOCAL_BINARY_GROUP_ENTITY"},
        {5, "3A"},
        {102, "{BINARY_PAYLOAD"},
        {330, "4A"},
        {310, "ABCD"},
        {1004, "0102"},
        {102, "}"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII application-group binary chunks replay beside remapped references");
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
             "DXF ASCII application-group binary chunks preserve group structure");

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
             "DXF binary application-group binary chunks replay beside remapped references");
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
             "DXF binary application-group binary chunks preserve group structure");

    DRW_RawDxfObject malformedAscii = object;
    malformedAscii.groups[4] = DRW_Variant(1004, std::string("ABC"));
    malformedAscii.rawValues[4] = "ABC";
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    rejectingAsciiWriter.setHandleRemap(remap);
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&malformedAscii)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII malformed application-group chunk rejects transactionally");

    DRW_RawDxfObject malformedBinary = binaryObject;
    malformedBinary.groups[4] = DRW_Variant(1004, std::string("GG"));
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    rejectingBinaryWriter.setHandleRemap(remap);
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&malformedBinary)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary malformed application-group chunk rejects transactionally");
}

void testDxfRawEntityApplicationGroupChunkSize(TestContext& t) {
    const auto makeObject = [](std::size_t byteCount, bool hasRawValues) {
        DRW_RawDxfObject object;
        object.name = "LOCAL_CHUNK_SIZE_ENTITY";
        object.handle = 0x1Au;
        object.m_version = DRW::AC1027;
        object.hasRawValues = hasRawValues;
        const std::string chunk(byteCount * 2u, 'A');
        object.groups = {DRW_Variant(5, std::string("1A")),
                         DRW_Variant(102, std::string("{CHUNK_SIZE")),
                         DRW_Variant(310, chunk),
                         DRW_Variant(102, std::string("}"))};
        if (hasRawValues)
            object.rawValues = {"1A", "{CHUNK_SIZE", chunk, "}"};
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
             "DXF ASCII application-group chunk accepts the 127-byte boundary");

    DRW_RawDxfObject binaryBoundary = makeObject(maxChunkBytes, false);
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfObject(&binaryBoundary)
                 && !binaryOutput.str().empty(),
             "DXF binary application-group chunk accepts the 127-byte boundary");

    DRW_RawDxfObject asciiOver = makeObject(maxChunkBytes + 1u, true);
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&asciiOver)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII application-group chunk rejects at 128 bytes transactionally");

    DRW_RawDxfObject binaryOver = makeObject(maxChunkBytes + 1u, false);
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&binaryOver)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary application-group chunk rejects at 128 bytes transactionally");
}

void testDxfRawEntityApplicationGroupChunkCodeMatrix(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_CHUNK_CODE_MATRIX_ENTITY";
    object.handle = 0x1Au;
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups.emplace_back(5, std::string("1A"));
    object.groups.emplace_back(102, std::string("{CHUNK_CODES"));
    object.rawValues = {"1A", "{CHUNK_CODES"};
    for (int code = 310; code <= 319; ++code) {
        const std::string value = (code & 1) == 0 ? "A1B2" : "C3D4";
        object.groups.emplace_back(code, value);
        object.rawValues.emplace_back(value);
    }
    object.groups.emplace_back(1004, std::string("01020304"));
    object.rawValues.emplace_back("01020304");
    object.groups.emplace_back(102, std::string("}"));
    object.rawValues.emplace_back("}");
    const std::map<std::uint32_t, std::uint32_t> remap = {{0x1Au, 0x3Au}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII replays every application-group binary chunk code");
    int code = 0;
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    bool asciiShape = asciiReader.readRec(&code) && code == 0
        && asciiReader.getString() == object.name
        && asciiReader.readRec(&code) && code == 5
        && asciiReader.getString() == "3A"
        && asciiReader.readRec(&code) && code == 102
        && asciiReader.getString() == "{CHUNK_CODES";
    for (int expectedCode = 310; expectedCode <= 319 && asciiShape;
         ++expectedCode) {
        const std::string expectedValue = (expectedCode & 1) == 0
            ? "A1B2" : "C3D4";
        asciiShape = asciiReader.readRec(&code) && code == expectedCode
            && asciiReader.getString() == expectedValue;
    }
    asciiShape = asciiShape && asciiReader.readRec(&code) && code == 1004
        && asciiReader.getString() == "01020304"
        && asciiReader.readRec(&code) && code == 102
        && asciiReader.getString() == "}";
    t.expect(asciiShape,
             "DXF ASCII application-group binary chunk-code matrix preserves order");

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
             "DXF binary replays every application-group binary chunk code");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    bool binaryShape = binaryReader.readRec(&code) && code == 0
        && binaryReader.getString() == object.name
        && binaryReader.readRec(&code) && code == 5
        && binaryReader.getString() == "3A"
        && binaryReader.readRec(&code) && code == 102
        && binaryReader.getString() == "{CHUNK_CODES";
    for (int expectedCode = 310; expectedCode <= 319 && binaryShape;
         ++expectedCode) {
        const std::string expectedValue = (expectedCode & 1) == 0
            ? "A1B2" : "C3D4";
        binaryShape = binaryReader.readRec(&code) && code == expectedCode
            && binaryReader.getString() == expectedValue;
    }
    binaryShape = binaryShape && binaryReader.readRec(&code) && code == 1004
        && binaryReader.getString() == "01020304"
        && binaryReader.readRec(&code) && code == 102
        && binaryReader.getString() == "}";
    t.expect(binaryShape,
             "DXF binary application-group binary chunk-code matrix preserves order");

    DRW_RawDxfObject malformedAscii = object;
    malformedAscii.groups[5] = DRW_Variant(313, std::string("ABC"));
    malformedAscii.rawValues[5] = "ABC";
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    rejectingAsciiWriter.setHandleRemap(remap);
    t.expect(!rejectingAsciiWriter.writeRawDxfObject(&malformedAscii)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII malformed chunk-code matrix rejects transactionally");

    DRW_RawDxfObject malformedBinary = binaryObject;
    malformedBinary.groups[5] = DRW_Variant(313, std::string("GG"));
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    rejectingBinaryWriter.setHandleRemap(remap);
    t.expect(!rejectingBinaryWriter.writeRawDxfObject(&malformedBinary)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary malformed chunk-code matrix rejects transactionally");
}

void testDxfRawEntityApplicationGroupRawValueCardinality(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_RAW_VALUE_ENTITY";
    object.handle = 0x1Au;
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A")),
                     DRW_Variant(102, std::string("{RAW_VALUES")),
                     DRW_Variant(330, std::string("2A")),
                     DRW_Variant(102, std::string("}"))};
    object.rawValues = {"1A", "{RAW_VALUES", "2A", "}"};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfObject(&object)
                 && !asciiOutput.str().empty(),
             "DXF ASCII raw-value cardinality accepts a matching carrier");

    DRW_RawDxfObject missing = object;
    missing.rawValues.pop_back();
    std::ostringstream missingOutput;
    dxfRW missingWriter("");
    missingWriter.version = DRW::AC1027;
    missingWriter.binFile = false;
    missingWriter.writer = std::make_unique<dxfWriterAscii>(&missingOutput);
    t.expect(!missingWriter.writeRawDxfObject(&missing)
                 && missingOutput.str().empty(),
             "DXF ASCII missing raw-value spelling rejects transactionally");

    DRW_RawDxfObject extra = object;
    extra.rawValues.emplace_back("EXTRA");
    std::ostringstream extraOutput;
    dxfRW extraWriter("");
    extraWriter.version = DRW::AC1027;
    extraWriter.binFile = false;
    extraWriter.writer = std::make_unique<dxfWriterAscii>(&extraOutput);
    t.expect(!extraWriter.writeRawDxfObject(&extra)
                 && extraOutput.str().empty(),
             "DXF ASCII extra raw-value spelling rejects transactionally");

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
             "DXF binary empty raw-value placeholders remain valid");
}

void testDxfRawEntityApplicationGroupSourceSpelling(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_SPELLING_ENTITY";
    object.handle = 0x1Au;
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1a")),
                     DRW_Variant(102, std::string("{Mixed_Group")),
                     DRW_Variant(330, std::string("2b")),
                     DRW_Variant(340, std::string("3c")),
                     DRW_Variant(102, std::string("}"))};
    object.rawValues = {"1a", "{Mixed_Group", "2b", "3c", "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {{0x1Au, 0x3Au},
                                                           {0x3Cu, 0x4Cu}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "LOCAL_SPELLING_ENTITY"},
        {5, "3A"},
        {102, "{Mixed_Group"},
        {330, "2b"},
        {340, "4C"},
        {102, "}"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII remap canonicalizes only mapped handle spellings");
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
             "DXF ASCII replay preserves untouched application-group source spelling");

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
             "DXF binary remap canonicalizes only mapped handle spellings");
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
             "DXF binary replay preserves untouched application-group source spelling");
}

void testDxfRawEntityApplicationGroupRemapChain(TestContext& t) {
    DRW_RawDxfObject object;
    object.name = "LOCAL_REMAP_CHAIN_ENTITY";
    object.handle = 0x1Au;
    object.m_version = DRW::AC1027;
    object.hasRawValues = true;
    object.groups = {DRW_Variant(5, std::string("1A")),
                     DRW_Variant(102, std::string("{REMAP_CHAIN")),
                     DRW_Variant(330, std::string("2A")),
                     DRW_Variant(340, std::string("1A")),
                     DRW_Variant(102, std::string("}"))};
    object.rawValues = {"1A", "{REMAP_CHAIN", "2A", "1A", "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {
        {0x1Au, 0x2Au}, {0x2Au, 0x3Au}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "LOCAL_REMAP_CHAIN_ENTITY"},
        {5, "2A"},
        {102, "{REMAP_CHAIN"},
        {330, "3A"},
        {340, "2A"},
        {102, "}"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfObject(&object),
             "DXF ASCII application-group remap uses one-step lookup");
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
             "DXF ASCII application-group remap does not cascade destinations");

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
             "DXF binary application-group remap uses one-step lookup");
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
             "DXF binary application-group remap does not cascade destinations");
}

void testDxfRawSectionApplicationGroupRemap(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_REMAP_SECTION";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(102, std::string("{SECTION_REFS")),
                        DRW_Variant(330, std::string("2A")),
                        DRW_Variant(340, std::string("3A")),
                        DRW_Variant(102, std::string("}"))};
    section.m_rawValues = {"{SECTION_REFS", "2A", "3A", "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {{0x2Au, 0x4Au},
                                                           {0x3Au, 0x5Au}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "SECTION"},
        {2, "LOCAL_REMAP_SECTION"},
        {102, "{SECTION_REFS"},
        {330, "4A"},
        {340, "5A"},
        {102, "}"},
        {0, "ENDSEC"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section remaps nested application-group references");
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
             "DXF ASCII raw section preserves remapped application-group framing");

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
             "DXF binary raw section remaps nested application-group references");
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
             "DXF binary raw section preserves remapped application-group framing");

    DRW_RawDxfSection malformed = section;
    malformed.m_groups.pop_back();
    malformed.m_rawValues.pop_back();
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    rejectingAsciiWriter.setHandleRemap(remap);
    t.expect(!rejectingAsciiWriter.writeRawDxfSection(malformed)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII malformed section application group rejects transactionally");

    malformed.m_hasRawValues = false;
    malformed.m_rawValues.clear();
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    rejectingBinaryWriter.setHandleRemap(remap);
    t.expect(!rejectingBinaryWriter.writeRawDxfSection(malformed)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary malformed section application group rejects transactionally");
}

void testDxfRawSectionApplicationGroupSourceSpelling(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_SPELLING";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(102, std::string("{Mixed_Section")),
                        DRW_Variant(330, std::string("2b")),
                        DRW_Variant(340, std::string("3c")),
                        DRW_Variant(102, std::string("}"))};
    section.m_rawValues = {"{Mixed_Section", "2b", "3c", "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {{0x2Bu, 0x4Bu}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "SECTION"},
        {2, "LOCAL_SECTION_SPELLING"},
        {102, "{Mixed_Section"},
        {330, "4B"},
        {340, "3c"},
        {102, "}"},
        {0, "ENDSEC"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section canonicalizes only mapped handles");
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
             "DXF ASCII raw section preserves untouched source spelling");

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
             "DXF binary raw section canonicalizes only mapped handles");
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
             "DXF binary raw section preserves untouched source spelling");
}

void testDxfRawSectionApplicationGroupRawValueCardinality(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_RAW_VALUES";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(102, std::string("{RAW_SECTION")),
                        DRW_Variant(330, std::string("2A")),
                        DRW_Variant(102, std::string("}"))};
    section.m_rawValues = {"{RAW_SECTION", "2A", "}"};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfSection(section)
                 && !asciiOutput.str().empty(),
             "DXF ASCII raw section accepts matching raw-value cardinality");

    DRW_RawDxfSection missing = section;
    missing.m_rawValues.pop_back();
    std::ostringstream missingOutput;
    dxfRW missingWriter("");
    missingWriter.version = DRW::AC1027;
    missingWriter.binFile = false;
    missingWriter.writer = std::make_unique<dxfWriterAscii>(&missingOutput);
    t.expect(!missingWriter.writeRawDxfSection(missing)
                 && missingOutput.str().empty(),
             "DXF ASCII raw section rejects missing raw-value spelling");

    DRW_RawDxfSection extra = section;
    extra.m_rawValues.emplace_back("EXTRA");
    std::ostringstream extraOutput;
    dxfRW extraWriter("");
    extraWriter.version = DRW::AC1027;
    extraWriter.binFile = false;
    extraWriter.writer = std::make_unique<dxfWriterAscii>(&extraOutput);
    t.expect(!extraWriter.writeRawDxfSection(extra)
                 && extraOutput.str().empty(),
             "DXF ASCII raw section rejects extra raw-value spelling");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.assign(binarySection.m_groups.size(), UTF8STRING());
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfSection(binarySection)
                 && !binaryOutput.str().empty(),
             "DXF binary raw section accepts empty raw-value placeholders");
}

void testDxfRawSectionApplicationGroupRemapChain(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_REMAP_CHAIN";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(102, std::string("{SECTION_CHAIN")),
                        DRW_Variant(330, std::string("2A")),
                        DRW_Variant(340, std::string("3A")),
                        DRW_Variant(102, std::string("}"))};
    section.m_rawValues = {"{SECTION_CHAIN", "2A", "3A", "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {
        {0x2Au, 0x3Au}, {0x3Au, 0x4Au}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "SECTION"},
        {2, "LOCAL_SECTION_REMAP_CHAIN"},
        {102, "{SECTION_CHAIN"},
        {330, "3A"},
        {340, "4A"},
        {102, "}"},
        {0, "ENDSEC"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section remap uses one-step lookup");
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
             "DXF ASCII raw section remap does not cascade destinations");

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
             "DXF binary raw section remap uses one-step lookup");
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
             "DXF binary raw section remap does not cascade destinations");
}

void testDxfRawSectionApplicationGroupBinaryChunks(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_BINARY_GROUP";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(102, std::string("{SECTION_BINARY")),
                        DRW_Variant(330, std::string("2A")),
                        DRW_Variant(310, std::string("ABCD")),
                        DRW_Variant(1004, std::string("0102")),
                        DRW_Variant(102, std::string("}"))};
    section.m_rawValues = {"{SECTION_BINARY", "2A", "ABCD", "0102", "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {{0x2Au, 0x4Au}};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "SECTION"},
        {2, "LOCAL_SECTION_BINARY_GROUP"},
        {102, "{SECTION_BINARY"},
        {330, "4A"},
        {310, "ABCD"},
        {1004, "0102"},
        {102, "}"},
        {0, "ENDSEC"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section replays binary chunks beside remapped references");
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
             "DXF ASCII raw section preserves binary chunk framing");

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
             "DXF binary raw section replays binary chunks beside remapped references");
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
             "DXF binary raw section preserves binary chunk framing");

    DRW_RawDxfSection malformedAscii = section;
    malformedAscii.m_groups[3] = DRW_Variant(1004, std::string("ABC"));
    malformedAscii.m_rawValues[3] = "ABC";
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    rejectingAsciiWriter.setHandleRemap(remap);
    t.expect(!rejectingAsciiWriter.writeRawDxfSection(malformedAscii)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII malformed section binary chunk rejects transactionally");

    DRW_RawDxfSection malformedBinary = binarySection;
    malformedBinary.m_groups[3] = DRW_Variant(1004, std::string("GG"));
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    rejectingBinaryWriter.setHandleRemap(remap);
    t.expect(!rejectingBinaryWriter.writeRawDxfSection(malformedBinary)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary malformed section binary chunk rejects transactionally");
}

void testDxfRawSectionApplicationGroupChunkCodeMatrix(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_SECTION_CHUNK_CODES";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups.emplace_back(102, std::string("{SECTION_CHUNKS"));
    section.m_rawValues.emplace_back("{SECTION_CHUNKS");
    for (int code = 310; code <= 319; ++code) {
        const std::string value = (code & 1) == 0 ? "A1B2" : "C3D4";
        section.m_groups.emplace_back(code, value);
        section.m_rawValues.emplace_back(value);
    }
    section.m_groups.emplace_back(1004, std::string("01020304"));
    section.m_rawValues.emplace_back("01020304");
    section.m_groups.emplace_back(102, std::string("}"));
    section.m_rawValues.emplace_back("}");

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section replays every binary chunk code");
    int code = 0;
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    bool asciiShape = asciiReader.readRec(&code) && code == 0
        && asciiReader.getString() == "SECTION"
        && asciiReader.readRec(&code) && code == 2
        && asciiReader.getString() == section.m_name
        && asciiReader.readRec(&code) && code == 102
        && asciiReader.getString() == "{SECTION_CHUNKS";
    for (int expectedCode = 310; expectedCode <= 319 && asciiShape;
         ++expectedCode) {
        const std::string expectedValue = (expectedCode & 1) == 0
            ? "A1B2" : "C3D4";
        asciiShape = asciiReader.readRec(&code) && code == expectedCode
            && asciiReader.getString() == expectedValue;
    }
    asciiShape = asciiShape && asciiReader.readRec(&code) && code == 1004
        && asciiReader.getString() == "01020304"
        && asciiReader.readRec(&code) && code == 102
        && asciiReader.getString() == "}"
        && asciiReader.readRec(&code) && code == 0
        && asciiReader.getString() == "ENDSEC";
    t.expect(asciiShape,
             "DXF ASCII raw section binary chunk-code matrix preserves order");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfSection(binarySection),
             "DXF binary raw section replays every binary chunk code");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    bool binaryShape = binaryReader.readRec(&code) && code == 0
        && binaryReader.getString() == "SECTION"
        && binaryReader.readRec(&code) && code == 2
        && binaryReader.getString() == section.m_name
        && binaryReader.readRec(&code) && code == 102
        && binaryReader.getString() == "{SECTION_CHUNKS";
    for (int expectedCode = 310; expectedCode <= 319 && binaryShape;
         ++expectedCode) {
        const std::string expectedValue = (expectedCode & 1) == 0
            ? "A1B2" : "C3D4";
        binaryShape = binaryReader.readRec(&code) && code == expectedCode
            && binaryReader.getString() == expectedValue;
    }
    binaryShape = binaryShape && binaryReader.readRec(&code) && code == 1004
        && binaryReader.getString() == "01020304"
        && binaryReader.readRec(&code) && code == 102
        && binaryReader.getString() == "}"
        && binaryReader.readRec(&code) && code == 0
        && binaryReader.getString() == "ENDSEC";
    t.expect(binaryShape,
             "DXF binary raw section binary chunk-code matrix preserves order");

    DRW_RawDxfSection malformedAscii = section;
    malformedAscii.m_groups[5] = DRW_Variant(313, std::string("ABC"));
    malformedAscii.m_rawValues[5] = "ABC";
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfSection(malformedAscii)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII malformed section chunk-code matrix rejects transactionally");

    DRW_RawDxfSection malformedBinary = binarySection;
    malformedBinary.m_groups[5] = DRW_Variant(313, std::string("GG"));
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfSection(malformedBinary)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary malformed section chunk-code matrix rejects transactionally");
}

void testDxfRawSectionApplicationGroupChunkSize(TestContext& t) {
    const auto makeSection = [](std::size_t byteCount, bool hasRawValues) {
        DRW_RawDxfSection section;
        section.m_name = "LOCAL_SECTION_CHUNK_SIZE";
        section.m_version = DRW::AC1027;
        section.m_hasRawValues = hasRawValues;
        const std::string chunk(byteCount * 2u, 'A');
        section.m_groups = {DRW_Variant(102, std::string("{SECTION_SIZE")),
                            DRW_Variant(310, chunk),
                            DRW_Variant(102, std::string("}"))};
        if (hasRawValues)
            section.m_rawValues = {"{SECTION_SIZE", chunk, "}"};
        return section;
    };
    constexpr std::size_t maxChunkBytes = 127u;

    DRW_RawDxfSection asciiBoundary = makeSection(maxChunkBytes, true);
    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfSection(asciiBoundary)
                 && !asciiOutput.str().empty(),
             "DXF ASCII raw section accepts the 127-byte chunk boundary");

    DRW_RawDxfSection binaryBoundary = makeSection(maxChunkBytes, false);
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfSection(binaryBoundary)
                 && !binaryOutput.str().empty(),
             "DXF binary raw section accepts the 127-byte chunk boundary");

    DRW_RawDxfSection asciiOver = makeSection(maxChunkBytes + 1u, true);
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfSection(asciiOver)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII raw section rejects a 128-byte chunk transactionally");

    DRW_RawDxfSection binaryOver = makeSection(maxChunkBytes + 1u, false);
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfSection(binaryOver)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary raw section rejects a 128-byte chunk transactionally");
}

void testDxfRawSectionHandleDiagnostics(TestContext& t) {
    const std::string malformedSelf =
        "0\nSECTION\n2\nLOCAL_BAD_SECTION\n5\nnot-hex\n"
        "0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface selfInterface;
    dxfRW selfReader("");
    std::string selfInput = malformedSelf;
    const bool selfRead = selfReader.readAscii(&selfInterface, false, selfInput);
    t.expect(!selfRead
                 && selfReader.getError() == DRW::BAD_CODE_PARSED
                 && selfInterface.sections.empty(),
             "DXF malformed raw-section self handle preserves stage and callback policy");
    const DRW_OperationDiagnostic selfDiagnostic = selfReader.getLastDiagnostic();
    t.expect(selfDiagnostic.phase == DRW::OperationPhase::Validation
                 && selfDiagnostic.cause == DRW::OperationCause::ValidationFailure
                 && selfDiagnostic.code == "invalid-handle"
                 && selfDiagnostic.message.find("invalid self handle")
                        != std::string::npos,
             "DXF raw-section self handle records invalid-handle context");

    std::ostringstream binarySource;
    dxfWriterBinary binaryWriter(&binarySource);
    binaryWriter.writeString(0, "SECTION");
    binaryWriter.writeString(2, "LOCAL_BINARY_BAD_SECTION");
    binaryWriter.writeString(330, "not-owner");
    binaryWriter.writeString(0, "ENDSEC");
    binaryWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface ownerInterface;
    dxfRW ownerReader("");
    ownerReader.binFile = true;
    ownerReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    ownerReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    ownerReader.iface = &ownerInterface;
    ownerReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    const bool ownerRead = ownerReader.processDxf();
    t.expect(!ownerRead
                 && ownerReader.getError() == DRW::BAD_READ_SECTION
                 && ownerInterface.sections.empty(),
             "binary malformed raw-section owner handle preserves stage and callback policy");
    const DRW_OperationDiagnostic ownerDiagnostic = ownerReader.getLastDiagnostic();
    t.expect(ownerDiagnostic.phase == DRW::OperationPhase::Validation
                 && ownerDiagnostic.cause == DRW::OperationCause::ValidationFailure
                 && ownerDiagnostic.code == "invalid-handle"
                 && ownerDiagnostic.message.find("handle reference")
                        != std::string::npos,
             "binary raw-section owner handle records reference context");
}

void testDxfRawSectionHandleScope(TestContext& t) {
    const std::string duplicateRecords =
        "0\nSECTION\n2\nLOCAL_DUP_ONE\n0\nREC_A\n5\n2A\n"
        "0\nENDSEC\n0\nSECTION\n2\nLOCAL_DUP_TWO\n0\nREC_B\n5\n2A\n"
        "0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface interface_;
    dxfRW reader("");
    std::string input = duplicateRecords;
    t.expect(!reader.readAscii(&interface_, false, input)
                 && reader.getError() == DRW::BAD_CODE_PARSED
                 && interface_.sections.size() == 1,
             "DXF duplicate raw-section handles preserve the first section callback");
    const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
    t.expect(diagnostic.code == "duplicate-handle"
                 && diagnostic.hasHandle && diagnostic.handle == 0x2Au,
             "DXF duplicate raw-section handle records offending handle");

    const std::string freshRecords =
        "0\nSECTION\n2\nLOCAL_FRESH\n0\nREC_C\n5\n2A\n"
        "0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface freshInterface;
    dxfRW freshReader("");
    std::string freshInput = freshRecords;
    t.expect(freshReader.readAscii(&freshInterface, false, freshInput)
                 && freshInterface.sections.size() == 1,
             "DXF fresh raw-section read resets duplicate-handle scope");

    std::ostringstream binarySource;
    dxfWriterBinary binaryWriter(&binarySource);
    binaryWriter.writeString(0, "SECTION");
    binaryWriter.writeString(2, "LOCAL_BINARY_DUP_ONE");
    binaryWriter.writeString(0, "REC_A");
    binaryWriter.writeString(5, "2A");
    binaryWriter.writeString(0, "ENDSEC");
    binaryWriter.writeString(0, "SECTION");
    binaryWriter.writeString(2, "LOCAL_BINARY_DUP_TWO");
    binaryWriter.writeString(0, "REC_B");
    binaryWriter.writeString(5, "2A");
    binaryWriter.writeString(0, "ENDSEC");
    binaryWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!binaryReader.processDxf()
                 && binaryReader.getError() == DRW::BAD_CODE_PARSED
                 && binaryInterface.sections.size() == 1,
             "binary duplicate raw-section handles preserve the first callback");
    const DRW_OperationDiagnostic binaryDiagnostic = binaryReader.getLastDiagnostic();
    t.expect(binaryDiagnostic.code == "duplicate-handle"
                 && binaryDiagnostic.hasHandle && binaryDiagnostic.handle == 0x2Au,
             "binary duplicate raw-section handle records offending handle");
}

void testDxfRawSectionWideHandleReplay(TestContext& t) {
    const std::string wideSelf = "123456789ABCDEF0";
    const std::string wideReference = "FEDCBA9876543210";
    const std::string asciiSource =
        "0\nSECTION\n2\nLOCAL_WIDE_SECTION\n0\nRECORD\n5\n"
        + wideSelf + "\n330\n" + wideReference + "\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface interface_;
    dxfRW reader("");
    reader.binFile = false;
    std::stringstream asciiInput(asciiSource);
    reader.reader = std::make_unique<dxfReaderAscii>(&asciiInput);
    reader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    reader.reader->setAllowWideHandleLexemes(true);
    reader.iface = &interface_;
    reader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(reader.processDxf() && interface_.sections.size() == 1,
             "DXF ASCII raw section captures wide handle lexemes");
    if (interface_.sections.size() == 1) {
        const DRW_RawDxfSection& captured = interface_.sections.front();
        t.expect(captured.m_groups.size() == 3
                     && captured.m_groups[1].code() == 5
                     && std::string(captured.m_groups[1].c_str()) == wideSelf
                     && captured.m_groups[2].code() == 330
                     && std::string(captured.m_groups[2].c_str()) == wideReference,
                 "DXF ASCII raw section retains wide handle strings");
        std::ostringstream replay;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = false;
        writer.writer = std::make_unique<dxfWriterAscii>(&replay);
        t.expect(writer.writeRawDxfSection(captured)
                     && replay.str().find(wideSelf) != std::string::npos
                     && replay.str().find(wideReference) != std::string::npos,
                 "DXF ASCII raw section wide handles replay losslessly");
    }

    std::ostringstream binarySource;
    dxfWriterBinary binarySourceWriter(&binarySource);
    binarySourceWriter.writeString(0, "SECTION");
    binarySourceWriter.writeString(2, "LOCAL_WIDE_SECTION");
    binarySourceWriter.writeString(0, "RECORD");
    binarySourceWriter.writeString(5, wideSelf);
    binarySourceWriter.writeString(330, wideReference);
    binarySourceWriter.writeString(0, "ENDSEC");
    binarySourceWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.reader->setAllowWideHandleLexemes(true);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(binaryReader.processDxf() && binaryInterface.sections.size() == 1,
             "DXF binary raw section captures wide handle lexemes");
    if (binaryInterface.sections.size() == 1) {
        const DRW_RawDxfSection& captured = binaryInterface.sections.front();
        t.expect(captured.m_groups.size() == 3
                     && captured.m_groups[1].code() == 5
                     && std::string(captured.m_groups[1].c_str()) == wideSelf
                     && captured.m_groups[2].code() == 330
                     && std::string(captured.m_groups[2].c_str()) == wideReference,
                 "DXF binary raw section retains wide handle strings");
        std::ostringstream replay;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = true;
        writer.writer = std::make_unique<dxfWriterBinary>(&replay);
        DRW_RawDxfSection binaryCopy = captured;
        t.expect(writer.writeRawDxfSection(binaryCopy)
                     && !replay.str().empty(),
                 "DXF binary raw section wide handles replay losslessly");
        std::stringstream replayInput(replay.str());
        dxfReaderBinary replayReader(&replayInput);
        replayReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
        replayReader.setAllowWideHandleLexemes(true);
        int code = 0;
        bool retained = false;
        while (replayReader.readRec(&code)) {
            if ((code == 5 && replayReader.getString() == wideSelf)
                || (code == 330 && replayReader.getString() == wideReference))
                retained = true;
        }
        t.expect(retained,
                 "DXF binary raw section replay retains wide handle strings");
    }
}

void testDxfRawSectionWideHandleRemap(TestContext& t) {
    const std::string wideSelf = "123456789ABCDEF0";
    const std::string wideReference = "FEDCBA9876543210";
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_WIDE_REMAP_SECTION";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(5, wideSelf),
                        DRW_Variant(102, std::string("{WIDE_REMAP")),
                        DRW_Variant(330, wideReference),
                        DRW_Variant(102, std::string("}"))};
    section.m_rawValues = {wideSelf, "{WIDE_REMAP", wideReference, "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {{0x1Au, 0x3Au},
                                                           {0x2Au, 0x4Au}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    asciiWriter.setHandleRemap(remap);
    t.expect(asciiWriter.writeRawDxfSection(section)
                 && asciiOutput.str().find(wideSelf) != std::string::npos
                 && asciiOutput.str().find(wideReference) != std::string::npos,
             "DXF ASCII raw section wide handles ignore narrow remap keys");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    binaryWriter.setHandleRemap(remap);
    t.expect(binaryWriter.writeRawDxfSection(binarySection)
                 && !binaryOutput.str().empty(),
             "DXF binary raw section wide handles ignore narrow remap keys");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    binaryReader.setAllowWideHandleLexemes(true);
    bool retainedSelf = false;
    bool retainedReference = false;
    int code = 0;
    while (binaryReader.readRec(&code)) {
        retainedSelf = retainedSelf
            || (code == 5 && binaryReader.getString() == wideSelf);
        retainedReference = retainedReference
            || (code == 330 && binaryReader.getString() == wideReference);
    }
    t.expect(retainedSelf && retainedReference,
             "DXF binary raw section preserves wide identities under remap");
}

void testDxfRawSectionRemapRollback(TestContext& t) {
    DRW_RawDxfSection malformed;
    malformed.m_name = "LOCAL_SECTION_ROLLBACK";
    malformed.m_version = DRW::AC1027;
    malformed.m_hasRawValues = true;
    malformed.m_groups = {DRW_Variant(102, std::string("{ROLLBACK")),
                          DRW_Variant(330, std::string("2A")),
                          DRW_Variant(90, std::string("not-an-int")),
                          DRW_Variant(102, std::string("}"))};
    malformed.m_rawValues = {"{ROLLBACK", "2A", "not-an-int", "}"};
    const std::map<std::uint32_t, std::uint32_t> remap = {{0x2Au, 0x4Au}};

    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    rejectingAsciiWriter.setHandleRemap(remap);
    t.expect(!rejectingAsciiWriter.writeRawDxfSection(malformed)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII raw section remap rolls back malformed typed groups");

    DRW_RawDxfSection malformedBinary = malformed;
    malformedBinary.m_hasRawValues = false;
    malformedBinary.m_rawValues.clear();
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    rejectingBinaryWriter.setHandleRemap(remap);
    t.expect(!rejectingBinaryWriter.writeRawDxfSection(malformedBinary)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary raw section remap rolls back malformed typed groups");
}

void testDxfRawSectionReservedNames(TestContext& t) {
    const std::vector<std::string> reservedNames = {
        "", "HEADER", "header", "CLASSES", "classes", "TABLES",
        "tables", "BLOCKS", "blocks", "ENTITIES", "entities",
        "OBJECTS", "objects"};
    for (const std::string& name : reservedNames) {
        DRW_RawDxfSection section;
        section.m_name = name;
        section.m_version = DRW::AC1027;
        section.m_hasRawValues = true;
        section.m_groups = {DRW_Variant(1000, std::string("payload"))};
        section.m_rawValues = {"payload"};

        std::ostringstream asciiOutput;
        dxfRW asciiWriter("");
        asciiWriter.version = DRW::AC1027;
        asciiWriter.binFile = false;
        asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
        t.expect(!asciiWriter.writeRawDxfSection(section)
                     && asciiOutput.str().empty(),
                 "DXF ASCII raw section rejects reserved or empty names");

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
                 "DXF binary raw section rejects reserved or empty names");
    }

    DRW_RawDxfSection custom;
    custom.m_name = "LOCAL_RESERVED_NAME_CONTROL";
    custom.m_version = DRW::AC1027;
    custom.m_hasRawValues = true;
    custom.m_groups = {DRW_Variant(1000, std::string("payload"))};
    custom.m_rawValues = {"payload"};
    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfSection(custom)
                 && !asciiOutput.str().empty(),
             "DXF ASCII raw section accepts a custom name");

    DRW_RawDxfSection binarySection = custom;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfSection(binarySection)
                 && !binaryOutput.str().empty(),
             "DXF binary raw section accepts a custom name");
}

void testDxfRawSectionCustomFraming(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "LOCAL_CUSTOM_SECTION_FRAMING";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups = {DRW_Variant(1000, std::string("payload"))};
    section.m_rawValues = {"payload"};
    const std::vector<std::pair<int, std::string>> expected = {
        {0, "SECTION"}, {2, section.m_name}, {1000, "payload"},
        {0, "ENDSEC"}};

    std::ostringstream asciiOutput;
    dxfRW asciiWriter("");
    asciiWriter.version = DRW::AC1027;
    asciiWriter.binFile = false;
    asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
    t.expect(asciiWriter.writeRawDxfSection(section),
             "DXF ASCII raw section custom framing writes");
    std::stringstream asciiRecords(asciiOutput.str());
    dxfReaderAscii asciiReader(&asciiRecords);
    std::vector<std::pair<int, std::string>> asciiActual;
    int asciiCode = 0;
    while (asciiReader.readRec(&asciiCode))
        asciiActual.emplace_back(asciiCode, asciiReader.getString());
    t.expect(asciiActual == expected,
             "DXF ASCII raw section emits exact SECTION/name/payload/ENDSEC framing");

    DRW_RawDxfSection binarySection = section;
    binarySection.m_hasRawValues = false;
    binarySection.m_rawValues.clear();
    std::ostringstream binaryOutput;
    dxfRW binaryWriter("");
    binaryWriter.version = DRW::AC1027;
    binaryWriter.binFile = true;
    binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    t.expect(binaryWriter.writeRawDxfSection(binarySection),
             "DXF binary raw section custom framing writes");
    std::stringstream binaryRecords(binaryOutput.str());
    dxfReaderBinary binaryReader(&binaryRecords);
    binaryReader.setClassifierProfile(DxfClassifierProfile::StandaloneSafe);
    std::vector<std::pair<int, std::string>> binaryActual;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryActual.emplace_back(binaryCode, binaryReader.getString());
    t.expect(binaryActual == expected,
             "DXF binary raw section emits exact SECTION/name/payload/ENDSEC framing");
}

void testDxfRawSectionVersionCompatibility(TestContext& t) {
    const std::vector<DRW::Version> accepted = {
        DRW::AC1027, DRW::UNKNOWNV};
    for (const DRW::Version taggedVersion : accepted) {
        DRW_RawDxfSection section;
        section.m_name = "LOCAL_SECTION_VERSION_ACCEPTED";
        section.m_version = taggedVersion;
        section.m_hasRawValues = true;
        section.m_groups = {DRW_Variant(1000, std::string("payload"))};
        section.m_rawValues = {"payload"};

        std::ostringstream asciiOutput;
        dxfRW asciiWriter("");
        asciiWriter.version = DRW::AC1027;
        asciiWriter.binFile = false;
        asciiWriter.writer = std::make_unique<dxfWriterAscii>(&asciiOutput);
        t.expect(asciiWriter.writeRawDxfSection(section)
                     && !asciiOutput.str().empty(),
                 "DXF ASCII raw section accepts matching and unknown versions");

        DRW_RawDxfSection binarySection = section;
        binarySection.m_hasRawValues = false;
        binarySection.m_rawValues.clear();
        std::ostringstream binaryOutput;
        dxfRW binaryWriter("");
        binaryWriter.version = DRW::AC1027;
        binaryWriter.binFile = true;
        binaryWriter.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
        t.expect(binaryWriter.writeRawDxfSection(binarySection)
                     && !binaryOutput.str().empty(),
                 "DXF binary raw section accepts matching and unknown versions");
    }

    DRW_RawDxfSection mismatched;
    mismatched.m_name = "LOCAL_SECTION_VERSION_MISMATCH";
    mismatched.m_version = DRW::AC1024;
    mismatched.m_hasRawValues = true;
    mismatched.m_groups = {DRW_Variant(1000, std::string("payload"))};
    mismatched.m_rawValues = {"payload"};
    std::ostringstream rejectedAsciiOutput;
    dxfRW rejectingAsciiWriter("");
    rejectingAsciiWriter.version = DRW::AC1027;
    rejectingAsciiWriter.binFile = false;
    rejectingAsciiWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedAsciiOutput);
    t.expect(!rejectingAsciiWriter.writeRawDxfSection(mismatched)
                 && rejectedAsciiOutput.str().empty(),
             "DXF ASCII raw section rejects mismatched versions transactionally");

    DRW_RawDxfSection mismatchedBinary = mismatched;
    mismatchedBinary.m_hasRawValues = false;
    mismatchedBinary.m_rawValues.clear();
    std::ostringstream rejectedBinaryOutput;
    dxfRW rejectingBinaryWriter("");
    rejectingBinaryWriter.version = DRW::AC1027;
    rejectingBinaryWriter.binFile = true;
    rejectingBinaryWriter.writer = std::make_unique<dxfWriterBinary>(
        &rejectedBinaryOutput);
    t.expect(!rejectingBinaryWriter.writeRawDxfSection(mismatchedBinary)
                 && rejectedBinaryOutput.str().empty(),
             "DXF binary raw section rejects mismatched versions transactionally");
}
}
