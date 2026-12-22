#line 18973 "tests/hardening_tests.cpp"
namespace {
void testDxfModelerTextChunkBorrow(TestContext& t) {
    const std::string payload(520u, 'A');
    const std::string exactBoundaryPayload = std::string(253u, 'A')
        + "^BC";
    const std::string caretSplitPayload = std::string(254u, 'A')
        + "^B";
    const std::vector<std::pair<int, std::string>> expected = {
        {1, std::string(255u, 'A')},
        {3, std::string(255u, 'A')},
        {3, std::string(10u, 'A')},
        {1, "SURFACE^ raw"},
        {1, std::string(253u, 'A') + "^ "},
        {3, "BC"},
        {1, std::string(254u, 'A')},
        {3, "^ B"}
    };
    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW codec(nullptr);
        codec.version = DRW::AC1024;
        codec.binFile = binary;
        codec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        codec.writer->setVersion("AC1024", true);

        DRW_PlaneSurface surface;
        surface.handle = 0x702u;
        surface.modelerFormatVersion = 1;
        surface.rawAcisData.assign(payload.begin(), payload.end());
        const bool wroteSurface = codec.writeSurface(&surface);

        const std::string rawSurfacePayload = "SURFACE^ raw";
        DRW_PlaneSurface rawCaretSurface;
        rawCaretSurface.handle = 0x703u;
        rawCaretSurface.modelerFormatVersion = 1;
        rawCaretSurface.rawAcisData.assign(rawSurfacePayload.begin(),
                                           rawSurfacePayload.end());
        const bool wroteRawCaretSurface = wroteSurface
            && codec.writeSurface(&rawCaretSurface);

        DRW_ModelerGeometry exactBoundary(DRW::E3DSOLID);
        exactBoundary.handle = 0x704u;
        exactBoundary.m_modelerVersion = 1;
        exactBoundary.m_rawBytes.assign(exactBoundaryPayload.begin(),
                                        exactBoundaryPayload.end());
        exactBoundary.m_dxfPayloadChunks.emplace_back(
            1, 0, exactBoundaryPayload.size());
        const bool wroteExactBoundary = wroteRawCaretSurface
            && codec.writeModelerGeometry(&exactBoundary);

        DRW_ModelerGeometry caretSplit(DRW::E3DSOLID);
        caretSplit.handle = 0x705u;
        caretSplit.m_modelerVersion = 1;
        caretSplit.m_rawBytes.assign(caretSplitPayload.begin(),
                                     caretSplitPayload.end());
        caretSplit.m_dxfPayloadChunks.emplace_back(
            1, 0, caretSplitPayload.size());
        const bool wroteCaretSplit = wroteExactBoundary
            && codec.writeModelerGeometry(&caretSplit);
        const bool wroteSentinel = wroteCaretSplit
            && codec.writer->writeString(0, "FOLLOWING");

        std::istringstream input(output.str(),
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1024", true);
        std::vector<std::pair<int, std::string>> actual;
        bool sawSentinel = false;
        int code = 0;
        while (reader->readRec(&code)) {
            const std::string value = reader->getRawValue();
            if (code == 1 || code == 3)
                actual.emplace_back(code, value);
            if (code == 0 && value == "FOLLOWING") {
                sawSentinel = true;
                break;
            }
        }
        t.expect(wroteSurface && wroteRawCaretSurface && wroteExactBoundary
                     && wroteCaretSplit
                     && wroteSentinel && actual == expected
                     && sawSentinel
                     && std::string(surface.rawAcisData.begin(),
                                    surface.rawAcisData.end()) == payload
                     && std::string(rawCaretSurface.rawAcisData.begin(),
                                    rawCaretSurface.rawAcisData.end())
                         == rawSurfacePayload
                     && std::string(exactBoundary.m_rawBytes.begin(),
                                    exactBoundary.m_rawBytes.end())
                         == exactBoundaryPayload
                     && std::string(caretSplit.m_rawBytes.begin(),
                                    caretSplit.m_rawBytes.end())
                         == caretSplitPayload,
                 "modeler SAT text stack buffer preserves escaped caret boundaries while SURFACE raw caret bytes and following record remain exact");

        // Narrow qualified-source metadata exercises the same chunk buffer
        // through the legacy SAT-v1 transform, which can itself produce '^'.
        const std::string satV1Text = std::string(127u, 'A') + " A";
        const std::vector<std::uint8_t> satV1Payload(
            satV1Text.begin(), satV1Text.end());
        DRW_ModelerGeometry satV1(DRW::E3DSOLID);
        satV1.handle = 0x706u;
        satV1.m_modelerVersion = 1;
        satV1.m_dwgSourceVersion = DRW::AC1015;
        satV1.m_objectSize = static_cast<std::uint32_t>(satV1Payload.size());
        satV1.m_hasModelerData = true;
        satV1.m_dwgAcisPayload = satV1Payload;
        DRW_ModelerPayloadRange satRange;
        satRange.m_kind = DRW_ModelerPayloadRange::Kind::Sat;
        satRange.m_section = DRW_ModelerPayloadRange::Section::Body;
        satRange.m_length = satV1Payload.size();
        satRange.m_declaredByteSize = satV1Payload.size();
        satRange.m_consistency = DRW_ModelerPayloadRange::Consistency::Exact;
        satRange.m_confidence =
            DRW_ModelerPayloadRange::Confidence::DeclaredSize;
        satV1.m_payloadRanges.push_back(satRange);

        std::ostringstream satV1Output(std::ios::out | std::ios::binary);
        dxfRW satV1Codec(nullptr);
        satV1Codec.version = DRW::AC1015;
        satV1Codec.binFile = binary;
        satV1Codec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&satV1Output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&satV1Output));
        satV1Codec.writer->setVersion("AC1015", true);
        const bool wroteSatV1 = satV1Codec.writeModelerGeometry(&satV1);
        const bool wroteSatV1Sentinel = wroteSatV1
            && satV1Codec.writer->writeString(0, "FOLLOWING");

        std::istringstream satV1Input(satV1Output.str(),
                                     std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> satV1Reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&satV1Input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&satV1Input));
        satV1Reader->setVersion("AC1015", true);
        std::string satV1FirstChunk;
        std::vector<std::pair<int, std::string>> satV1Actual;
        bool sawSatV1Sentinel = false;
        while (satV1Reader->readRec(&code)) {
            const std::string value = satV1Reader->getRawValue();
            if (code == 1 || code == 3) {
                satV1Actual.emplace_back(code, value);
                if (code == 1)
                    satV1FirstChunk = value;
            }
            if (code == 0 && value == "FOLLOWING") {
                sawSatV1Sentinel = true;
                break;
            }
        }
        const std::string expectedSatV1FirstChunk = []() {
            std::string value;
            for (std::size_t i = 0; i < 127u; ++i)
                value += "^ ";
            return value;
        }();
        t.expect(wroteSatV1 && wroteSatV1Sentinel
                     && satV1Actual == std::vector<std::pair<int, std::string>>({
                         {1, expectedSatV1FirstChunk + " "}, {3, "^ "}})
                     && satV1FirstChunk.size() == 255u
                     && sawSatV1Sentinel
                     && satV1.m_dwgAcisPayload == satV1Payload,
                 "SAT-v1 continuation preserves caret pairs and starts at a token boundary");

        const auto encodeSatLine = [&](const std::string& text) {
            DRW_ModelerGeometry entity = satV1;
            entity.m_dwgAcisPayload.assign(text.begin(), text.end());
            entity.m_objectSize = static_cast<std::uint32_t>(text.size());
            entity.m_payloadRanges[0].m_length = text.size();
            entity.m_payloadRanges[0].m_declaredByteSize = text.size();
            std::ostringstream stream(std::ios::out | std::ios::binary);
            dxfRW candidate(nullptr);
            candidate.version = DRW::AC1015;
            candidate.binFile = binary;
            candidate.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
            candidate.writer->setVersion("AC1015", true);
            const bool written = candidate.writeModelerGeometry(&entity);
            std::istringstream input(stream.str(), std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion("AC1015", true);
            std::vector<std::string> values;
            int recordCode = 0;
            while (reader->readRec(&recordCode)) {
                if (recordCode == 1 || recordCode == 3)
                    values.push_back(reader->getRawValue());
            }
            return std::make_pair(written, values);
        };
        const std::string lengthString = std::string(124u, 'A')
            + " @7 a b c d Z";
        const auto stringResult = encodeSatLine(lengthString);
        const auto decodeSatValues = [](const std::vector<std::string>& values) {
            std::string decoded;
            for (const std::string& value : values) {
                for (std::size_t i = 0; i < value.size(); ++i) {
                    unsigned char c = static_cast<unsigned char>(value[i]);
                    if (c == '^' && i + 1u < value.size() && value[i + 1u] == ' ')
                        ++i;
                    if (c > 0x20u)
                        c = static_cast<unsigned char>(0x9Fu - c);
                    decoded.push_back(static_cast<char>(c));
                }
            }
            return decoded;
        };
        t.expect(stringResult.first && stringResult.second.size() == 2u
                     && stringResult.second[0].size() == 249u
                     && decodeSatValues(stringResult.second) == lengthString,
                 "SAT-v1 length-prefixed string stays in one continuation and reconstructs exactly");
        const std::string bareLengthString = std::string(124u, 'A')
            + " 7 a b c d Z";
        const auto bareResult = encodeSatLine(bareLengthString);
        t.expect(bareResult.first && bareResult.second.size() == 2u
                     && bareResult.second[0].size() == 249u
                     && decodeSatValues(bareResult.second) == bareLengthString,
                 "SAT-v1 keeps a bare length-prefixed string in one continuation");
        const std::string markerInString = std::string(124u, 'A')
            + " @10 a @99999 z Q";
        const auto nestedResult = encodeSatLine(markerInString);
        t.expect(nestedResult.first && nestedResult.second.size() == 2u
                     && nestedResult.second[0].size() == 249u
                     && decodeSatValues(nestedResult.second) == markerInString,
                 "SAT-v1 treats an apparent marker inside counted text as data");
        t.expect(encodeSatLine("400 0 1 0\n11 Scheme AIDE 11 ACIS 4.0 NT").first
                     && !encodeSatLine("400 0 1 0\n" + bareLengthString).first
                     && encodeSatLine("106 0 1 0\n" + bareLengthString).first,
                 "SAT-v1 refuses a split product header while older body lines remain eligible");
        t.expect(!encodeSatLine(std::string(128u, 'A')).first
                     && !encodeSatLine("@9 short").first,
                 "SAT-v1 refuses an unsplittable token and a truncated length-prefixed string");
    }
}

void testDxfBinaryChunkStackBuffer(TestContext& t) {
    static const char hex[] = "0123456789ABCDEF";
    std::vector<std::uint8_t> payload(300u);
    for (std::size_t i = 0; i < payload.size(); ++i)
        payload[i] = static_cast<std::uint8_t>((i * 37u + 19u) & 0xFFu);

    std::vector<std::string> expectedChunks;
    for (std::size_t off = 0; off < payload.size(); off += 127u) {
        const std::size_t count = std::min<std::size_t>(127u, payload.size() - off);
        std::string expected;
        expected.reserve(count * 2u);
        for (std::size_t i = 0; i < count; ++i) {
            const std::uint8_t byte = payload[off + i];
            expected.push_back(hex[byte >> 4u]);
            expected.push_back(hex[byte & 0x0Fu]);
        }
        expectedChunks.push_back(std::move(expected));
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW codec(nullptr);
        codec.version = DRW::AC1024;
        codec.binFile = binary;
        codec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        codec.writer->setVersion("AC1024", true);

        DRW_RevolvedSurface surface;
        surface.handle = 0x703u;
        surface.id = 17u;
        surface.dxfBinaryData = payload;
        const bool wroteSurface = codec.writeSurface(&surface);
        const bool wroteSentinel = wroteSurface
            && codec.writer->writeString(0, "FOLLOWING");

        std::istringstream input(output.str(),
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1024", true);
        std::vector<std::string> actualChunks;
        std::vector<int> declaredCounts;
        bool sawSentinel = false;
        int code = 0;
        while (reader->readRec(&code)) {
            if (code == 310)
                actualChunks.push_back(reader->getString());
            if (code == 90)
                declaredCounts.push_back(reader->getInt32());
            if (code == 0 && reader->getRawValue() == "FOLLOWING") {
                sawSentinel = true;
                break;
            }
        }
        t.expect(wroteSurface && wroteSentinel
                     && actualChunks == expectedChunks
                     && declaredCounts == std::vector<int>({17, 300})
                     && sawSentinel && surface.dxfBinaryData == payload,
                 "binary group-310 vector chunks preserve exact 127/127/46-byte framing, payload, and following record");
    }
}

void testDxfAcdsQualificationHexView(TestContext& t) {
    static constexpr char hexDigits[] = "0123456789ABCDEF";
    const std::vector<std::uint8_t> payload = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i',
        'l', 'e', 0x28u, 0x55u, 0x00u, 0x00u,
        0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    std::string hex;
    for (const std::uint8_t byte : payload) {
        hex.push_back(hexDigits[byte >> 4u]);
        hex.push_back(hexDigits[byte & 0x0Fu]);
    }

    DRW_RawDxfSection qualified;
    qualified.m_name = "ACDSDATA";
    qualified.m_version = DRW::AC1027;
    qualified.m_groups.emplace_back(0, "ACDSRECORD");
    qualified.m_groups.emplace_back(90, 1);
    qualified.m_groups.emplace_back(2, "AcDbDs::ID");
    qualified.m_groups.emplace_back(320, "A01");
    qualified.m_groups.emplace_back(2, "ASM_Data");
    qualified.m_groups.emplace_back(94, static_cast<int>(payload.size()));
    qualified.m_groups.emplace_back(310, hex);

    DRW_RawDxfSection malformed = qualified;
    malformed.m_groups.back() = DRW_Variant(310, hex.substr(0, hex.size() - 1u)
        + "G");
    auto shortPayload = payload;
    shortPayload.pop_back();
    DRW_RawDxfSection shortSection = qualified;
    shortSection.m_groups[5] = DRW_Variant(94, static_cast<int>(shortPayload.size()));
    shortSection.m_groups[6] = DRW_Variant(310, hex.substr(0, hex.size() - 2u));

    for (const bool binary : {false, true}) {
        const auto writeQualified = [&](const DRW_RawDxfSection& section,
                                        const std::vector<std::uint8_t>& carrier,
                                        bool expected) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = DRW::AC1027;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion("AC1027", true);
            codec.setRawDxfSections({section});

            DRW_ModelerGeometry modeler(DRW::E3DSOLID);
            modeler.handle = 0xA01u;
            modeler.m_dwgSourceVersion = DRW::AC1027;
            modeler.m_modelerVersion = 2;
            modeler.m_hasModelerData = true;
            modeler.m_isEmpty = false;
            modeler.setHasDataStorageBinaryData(true);
            modeler.hasDataStorageRecord = true;
            modeler.dataStorageHandle = modeler.handle;
            modeler.dataStorageHandleKey = "A01";
            modeler.dataStorageData = carrier;
            // This fixture authors the DXF shell explicitly; physical DWG
            // shell values still require independent source qualification.
            modeler.m_hasDxfModelerFlag = true;
            modeler.m_dxfModelerFlag = false;
            modeler.m_hasDxfModelerUid = true;
            modeler.m_dxfModelerUid = "{00000000-0000-0000-0000-000000000000}";

            const bool wroteModeler = codec.writeModelerGeometry(&modeler);
            const bool wroteSentinel = wroteModeler
                && codec.writer->writeString(0, "FOLLOWING");
            t.expect(wroteModeler == expected
                         && codec.m_writeError != expected
                         && (expected ? wroteSentinel : output.str().empty())
                         && modeler.dataStorageData == carrier,
                     expected
                         ? "ACDS group-310 string view qualifies exact SAB bytes"
                         : "malformed ACDS group-310 hex fails before publication");
        };

        writeQualified(qualified, payload, true);
        writeQualified(malformed, payload, false);
        writeQualified(shortSection, shortPayload, false);
    }
}

void testDxfOleBinaryChunkStackBuffer(TestContext& t) {
    static const char hex[] = "0123456789ABCDEF";
    std::vector<std::uint8_t> payload(300u);
    for (std::size_t i = 0; i < payload.size(); ++i)
        payload[i] = static_cast<std::uint8_t>((i * 53u + 7u) & 0xFFu);

    std::vector<std::string> expectedChunks;
    for (std::size_t off = 0; off < payload.size(); off += 127u) {
        const std::size_t count = std::min<std::size_t>(127u, payload.size() - off);
        std::string expected;
        expected.reserve(count * 2u);
        for (std::size_t i = 0; i < count; ++i) {
            const std::uint8_t byte = payload[off + i];
            expected.push_back(hex[byte >> 4u]);
            expected.push_back(hex[byte & 0x0Fu]);
        }
        expectedChunks.push_back(std::move(expected));
    }

    for (const bool oleFrame : {false, true}) {
        for (const bool binary : {false, true}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = DRW::AC1024;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion("AC1024", true);

            DRW_Ole2Frame ole2;
            DRW_OleFrame ole;
            ole2.handle = ole.handle = 0x704u;
            ole2.m_payloadBytes = ole.m_payloadBytes = payload;
            const bool wroteEntity = oleFrame
                ? codec.writeOleFrame(&ole)
                : codec.writeOle2Frame(&ole2);
            const bool wroteSentinel = wroteEntity
                && codec.writer->writeString(0, "FOLLOWING");

            std::istringstream input(output.str(),
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion("AC1024", true);
            std::vector<std::string> actualChunks;
            std::vector<int> declaredCounts;
            bool sawOleTrailer = false;
            bool sawSentinel = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 310)
                    actualChunks.push_back(reader->getString());
                if (code == 90)
                    declaredCounts.push_back(reader->getInt32());
                if (code == 1 && reader->getString() == "OLE")
                    sawOleTrailer = true;
                if (code == 0 && reader->getRawValue() == "FOLLOWING") {
                    sawSentinel = true;
                    break;
                }
            }
            t.expect(wroteEntity && wroteSentinel
                         && actualChunks == expectedChunks
                         && declaredCounts == std::vector<int>({300})
                         && sawOleTrailer && sawSentinel
                         && (oleFrame ? ole.m_payloadBytes : ole2.m_payloadBytes)
                                == payload,
                     "OLE2FRAME/OLEFRAME group-310 stack chunks preserve exact framing, trailer, payload, and following record");
        }
    }
}

void testDxfRawSectionWriterCommonPath(TestContext& t) {
    std::ostringstream output;
    dxfRW codec(nullptr);
    codec.version = DRW::AC1027;
    codec.writer = std::make_unique<dxfWriterAscii>(&output);

    DRW_RawDxfSection section;
    section.m_name = "X-OPAQUE";
    section.m_version = DRW::AC1027;
    section.m_hasRawValues = true;
    section.m_groups.emplace_back(0, "RAWREC");
    section.m_groups.emplace_back(1, "payload");
    section.m_rawValues = {"RAWREC", "payload"};

    const bool wrote = codec.writeRawDxfSection(section);
    t.expect(wrote && !codec.m_writeError
                 && output.str().find("X-OPAQUE") != std::string::npos
                 && output.str().find("RAWREC") != std::string::npos
                 && output.str().find("payload") != std::string::npos,
             "common raw-section replay validates and streams without a mutable section clone");
    t.expect(section.m_name == "X-OPAQUE"
                 && section.m_groups.size() == 2u
                 && section.m_groups[0].c_str() != nullptr
                 && std::string(section.m_groups[0].c_str()) == "RAWREC"
                 && section.m_groups[1].c_str() != nullptr
                 && std::string(section.m_groups[1].c_str()) == "payload"
                 && section.m_rawValues.size() == 2u
                 && section.m_rawValues[0] == "RAWREC"
                 && section.m_rawValues[1] == "payload",
             "common raw-section write leaves caller-owned typed and source-spelling vectors unchanged");

    DRW_RawDxfSection transferredSection;
    transferredSection.m_name = "X-TRANSFERRED";
    transferredSection.m_groups.emplace_back(0, "TRANSFERRED_RECORD");
    transferredSection.m_groups.emplace_back(1, "transferred payload");
    std::vector<DRW_RawDxfSection> transferredSections;
    transferredSections.push_back(std::move(transferredSection));
    const DRW_Variant* transferredGroupStorage =
        transferredSections.front().m_groups.data();
    dxfRW transferCodec(nullptr);
    const bool adopted = transferCodec.adoptRawDxfSectionsForWrite(
        std::move(transferredSections));
    std::vector<DRW_RawDxfSection> returnedSections;
    transferCodec.returnAdoptedRawDxfSections(returnedSections);
    t.expect(adopted && transferredSections.empty()
                 && returnedSections.size() == 1u
                 && returnedSections.front().m_groups.data()
                     == transferredGroupStorage
                 && returnedSections.front().m_groups.size() == 2u,
             "synchronous raw-section transfer and restoration preserve nested group storage without copying");

    std::ostringstream binaryOutput(std::ios::out | std::ios::binary);
    dxfRW binaryCodec(nullptr);
    binaryCodec.version = DRW::AC1027;
    binaryCodec.binFile = true;
    binaryCodec.writer = std::make_unique<dxfWriterBinary>(&binaryOutput);
    DRW_RawDxfSection binarySection;
    binarySection.m_name = "X-BINARY";
    binarySection.m_version = DRW::AC1027;
    binarySection.m_hasRawValues = true;
    binarySection.m_groups.emplace_back(0, "BINREC");
    binarySection.m_groups.emplace_back(1, u8"Résumé");
    // Binary output uses the typed carrier; retaining these source values
    // verifies that bypassing rawValues does not mutate the input model.
    binarySection.m_rawValues = {"BINREC", u8"Résumé"};
    t.expect(binaryCodec.writeRawDxfSection(binarySection)
                 && !binaryCodec.m_writeError,
             "binary raw-section route synchronously writes typed string views");
    std::istringstream binaryInput(binaryOutput.str(),
                                   std::ios::in | std::ios::binary);
    dxfReaderBinary binaryReader(&binaryInput);
    binaryReader.setVersion("AC1027", true);
    std::vector<std::pair<int, std::string>> binaryRecords;
    int binaryCode = 0;
    while (binaryReader.readRec(&binaryCode))
        binaryRecords.emplace_back(binaryCode, binaryReader.getRawValue());
    t.expect(binaryRecords.size() == 5u
                 && binaryRecords[0] == std::make_pair(0, std::string("SECTION"))
                 && binaryRecords[1] == std::make_pair(2, std::string("X-BINARY"))
                 && binaryRecords[2] == std::make_pair(0, std::string("BINREC"))
                 && binaryRecords[3] == std::make_pair(1, std::string(u8"Résumé"))
                 && binaryRecords[4] == std::make_pair(0, std::string("ENDSEC")),
             "binary raw-section typed string emission preserves exact record bytes and order");
    t.expect(binarySection.m_groups.size() == 2u
                 && std::string(binarySection.m_groups[1].c_str()) == u8"Résumé"
                 && binarySection.m_rawValues[1] == u8"Résumé",
             "binary typed-string emission leaves caller carrier values unchanged");

    std::ostringstream acdsOutput;
    dxfRW acdsCodec(nullptr);
    acdsCodec.version = DRW::AC1027;
    acdsCodec.writer = std::make_unique<dxfWriterAscii>(&acdsOutput);
    DRW_RawDxfSection acds;
    acds.m_name = "ACDSDATA";
    acds.m_version = DRW::AC1027;
    acds.m_groups.emplace_back(0, "ACDSSCHEMA");
    acds.m_groups.emplace_back(1, "schema-only");
    t.expect(acdsCodec.writeRawDxfSection(acds)
                 && acdsOutput.str().find("schema-only") != std::string::npos
                 && acds.m_groups.size() == 2u
                 && acds.m_groups[1].c_str() != nullptr
                 && std::string(acds.m_groups[1].c_str()) == "schema-only",
             "ACDSDATA without an ASM_Data owner record streams without a remap copy");

    acdsCodec.m_writingContext.modelerSourceHandleToMintedMap.emplace(
        0xA1u, 0xB2u);
    acdsCodec.m_writingContext.modelerSourceHandleToMintedMap.emplace(
        0xC3u, 0xD4u);
    DRW_RawDxfSection acdsWithOwner;
    acdsWithOwner.m_name = "ACDSDATA";
    acdsWithOwner.m_version = DRW::AC1027;
    acdsWithOwner.m_hasRawValues = true;
    acdsWithOwner.m_groups.emplace_back(0, "ACDSRECORD");
    acdsWithOwner.m_groups.emplace_back(2, "AcDbDs::ID");
    acdsWithOwner.m_groups.emplace_back(320, "A1");
    acdsWithOwner.m_groups.emplace_back(2, "ASM_Data");
    acdsWithOwner.m_groups.emplace_back(0, "ACDSRECORD");
    acdsWithOwner.m_groups.emplace_back(2, "AcDbDs::ID");
    acdsWithOwner.m_groups.emplace_back(320, "C3");
    acdsWithOwner.m_groups.emplace_back(2, "ASM_Data");
    acdsWithOwner.m_rawValues = {
        "ACDSRECORD", "AcDbDs::ID", "A1", "ASM_Data",
        "ACDSRECORD", "AcDbDs::ID", "C3", "ASM_Data"};
    t.expect(acdsCodec.writeRawDxfSection(acdsWithOwner)
                 && acdsOutput.str().find("B2") != std::string::npos
                 && acdsOutput.str().find("D4") != std::string::npos
                 && acdsWithOwner.m_groups[2].c_str() != nullptr
                 && std::string(acdsWithOwner.m_groups[2].c_str()) == "A1"
                 && acdsWithOwner.m_groups[6].c_str() != nullptr
                 && std::string(acdsWithOwner.m_groups[6].c_str()) == "C3"
                 && acdsWithOwner.m_rawValues[2] == "A1"
                 && acdsWithOwner.m_rawValues[6] == "C3",
             "ACDSDATA emits multiple remapped ASM_Data owner overlays without cloning or mutating the caller carrier");

    std::ostringstream missingOwnerMapOutput;
    dxfRW missingOwnerMapCodec(nullptr);
    missingOwnerMapCodec.version = DRW::AC1027;
    missingOwnerMapCodec.writer =
        std::make_unique<dxfWriterAscii>(&missingOwnerMapOutput);
    t.expect(!missingOwnerMapCodec.writeRawDxfSection(acdsWithOwner)
                 && missingOwnerMapOutput.str().empty()
                 && acdsWithOwner.m_groups[2].c_str() != nullptr
                 && std::string(acdsWithOwner.m_groups[2].c_str()) == "A1"
                 && acdsWithOwner.m_rawValues[2] == "A1",
             "ACDSDATA refuses an unresolved overlay before output and preserves caller data");

    std::ostringstream malformedOutput;
    dxfRW malformedCodec(nullptr);
    malformedCodec.version = DRW::AC1027;
    malformedCodec.writer = std::make_unique<dxfWriterAscii>(&malformedOutput);
    DRW_RawDxfSection duplicateAsmData;
    duplicateAsmData.m_name = "ACDSDATA";
    duplicateAsmData.m_version = DRW::AC1027;
    duplicateAsmData.m_groups.emplace_back(0, "ACDSRECORD");
    duplicateAsmData.m_groups.emplace_back(2, "AcDbDs::ID");
    duplicateAsmData.m_groups.emplace_back(320, "A1");
    duplicateAsmData.m_groups.emplace_back(2, "ASM_Data");
    duplicateAsmData.m_groups.emplace_back(2, "ASM_Data");
    t.expect(!malformedCodec.writeRawDxfSection(duplicateAsmData)
                 && duplicateAsmData.m_groups.size() == 5u
                 && duplicateAsmData.m_groups[2].c_str() != nullptr
                 && std::string(duplicateAsmData.m_groups[2].c_str()) == "A1"
                 && malformedOutput.str().empty(),
             "ACDSDATA marker candidate still fails closed on duplicate ASM_Data without mutating or publishing input");

    const std::string binaryHex(254u, 'A');
    for (const bool binary : {false, true}) {
        DRW_RawDxfSection binaryDataSection;
        binaryDataSection.m_name = "X-BYTES";
        binaryDataSection.m_version = DRW::AC1027;
        binaryDataSection.m_hasRawValues = true;
        binaryDataSection.m_groups.emplace_back(0, "BYTES");
        binaryDataSection.m_groups.emplace_back(1004, binaryHex);
        binaryDataSection.m_rawValues = {"BYTES", binaryHex};

        std::ostringstream bytesOutput(std::ios::out | std::ios::binary);
        dxfRW bytesCodec(nullptr);
        bytesCodec.version = DRW::AC1027;
        bytesCodec.binFile = binary;
        bytesCodec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytesOutput))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytesOutput));
        bytesCodec.writer->setVersion("AC1027", true);
        const bool wroteBytes = bytesCodec.writeRawDxfSection(binaryDataSection);

        std::istringstream bytesInput(bytesOutput.str(),
                                      std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> bytesReader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&bytesInput))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&bytesInput));
        bytesReader->setVersion("AC1027", true);
        bool foundExactHex = false;
        int bytesCode = 0;
        while (bytesReader->readRec(&bytesCode)) {
            const std::string value = bytesReader->getRawValue();
            if (bytesCode == 1004)
                foundExactHex = value == binaryHex;
        }
        t.expect(wroteBytes && !bytesCodec.m_writeError && foundExactHex
                     && binaryDataSection.m_groups.size() == 2u
                     && std::string(binaryDataSection.m_groups[1].c_str())
                         == binaryHex,
                 "raw DXF binary hex group validates as a source view and preserves 127 bytes in ASCII/Binary output");

        DRW_RawDxfSection invalidBytesSection = binaryDataSection;
        const std::string invalidHex = std::string(253u, 'A') + "G";
        invalidBytesSection.m_groups[1] = DRW_Variant(1004, invalidHex);
        invalidBytesSection.m_rawValues[1] = invalidHex;
        std::ostringstream invalidBytesOutput(std::ios::out | std::ios::binary);
        dxfRW invalidBytesCodec(nullptr);
        invalidBytesCodec.version = DRW::AC1027;
        invalidBytesCodec.binFile = binary;
        invalidBytesCodec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&invalidBytesOutput))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&invalidBytesOutput));
        invalidBytesCodec.writer->setVersion("AC1027", true);
        t.expect(!invalidBytesCodec.writeRawDxfSection(invalidBytesSection)
                     && invalidBytesCodec.m_writeError
                     && invalidBytesOutput.str().empty(),
                 "raw DXF binary hex validation still rejects a bad digit before output");
    }
}

void testDxfHeaderCommentRetentionBudget(TestContext& t) {
    const std::string plainDrawing = admissionDrawing();
    const std::string source = "999\nalpha\n999\nbeta\n" + plainDrawing;
    std::string content = source;
    dxfRW codec(nullptr);
    AdmissionInterface rejected;
    rejected.codec = &codec;
    codec.setDxfReadRetainedByteBudget(source.size() + 38u);
    t.expect(!codec.readAscii(&rejected, false, content)
                 && rejected.lines.empty()
                 && codec.header.getComments() == "alpha"
                 && codec.getLastDiagnostic().cause
                        == DRW::OperationCause::ResourceLimit
                 && codec.getLastDiagnostic().code
                        == "dxf-retained-byte-budget",
             "aggregate comment retention rejects before copying the over-budget second comment");

    codec.setDxfReadRetainedByteBudget(source.size() + 58u);
    content = source;
    AdmissionInterface exact;
    exact.codec = &codec;
    t.expect(codec.readAscii(&exact, false, content)
                 && exact.lines.size() == 2u
                 && codec.header.getComments() == "alpha\nbeta",
             "exact aggregate retention admits pre-SECTION comments and inserts one charged newline");

    const auto commentBudget = codec.m_activeDxfReadRetainedBudget;
    codec.setDxfReadRetainedByteBudget(plainDrawing.size() + 4096u);
    content = plainDrawing;
    AdmissionInterface reset;
    reset.codec = &codec;
    t.expect(codec.readAscii(&reset, false, content)
                 && reset.lines.size() == 2u
                 && codec.header.getComments().empty()
                 && commentBudget->used() == 0u,
             "the next read releases prior header-comment retention and starts from a fresh budget");
}

void testDxfTokenFacadeBudget(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-token-budget-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    const std::string filename = path.string();
    for (const int era : {0, 1, 2}) {
        for (const bool comments : {false, true}) {
            const std::string value(17, 'x');
            std::string content = "0\nSECTION\n2\nLOCAL\n";
            content += comments ? "999\n" : "1\n";
            content += value + "\n0\nENDSEC\n0\nEOF";
            std::string wire = content;
            if (era != 0) {
                wire = "AutoCAD Binary DXF\r\n";
                wire += static_cast<char>(26); wire += '\0';
                const auto pair = [era, &wire](int code, const std::string& text) {
                    if (era == 1 && code >= 255) {
                        wire += static_cast<char>(255);
                        wire += static_cast<char>(code & 255);
                        wire += static_cast<char>(code >> 8);
                    } else {
                        wire += static_cast<char>(code & 255);
                        if (era == 2) wire += static_cast<char>(code >> 8);
                    }
                    wire += text; wire += '\0';
                };
                pair(0, "SECTION"); pair(2, "LOCAL"); pair(comments ? 999 : 1, value);
                pair(0, "ENDSEC"); pair(0, "EOF");
            }
            { std::ofstream output(path, std::ios::binary); output.write(wire.data(), static_cast<std::streamsize>(wire.size())); }
            dxfRW reader(filename.c_str());
            t.expect(reader.dxfReadTokenByteBudget() == DRW::kDefaultDxfReadTokenByteBudget,
                     "facade has the documented one-MiB token acquisition default");
            reader.setDxfReadTokenByteBudget(16);
            FuzzInterface rejected;
            t.expect(!reader.read(&rejected, false)
                         && reader.getError() == DRW::BAD_CODE_PARSED
                         && reader.getLastDiagnostic().cause == DRW::OperationCause::ResourceLimit
                         && reader.getLastDiagnostic().code == "dxf-token-byte-budget"
                         && rejected.rawSectionCount == 0,
                     "file readers and ignored comments reject overlong tokens before raw-section publication");
            t.expect(!reader.read(nullptr, false)
                         && reader.getLastDiagnostic().cause == DRW::OperationCause::InvalidArgument,
                     "new early argument failure cannot reuse a previous reader token diagnostic");
            reader.setDxfReadTokenByteBudget(17);
            FuzzInterface raised;
            t.expect(reader.read(&raised, false) && raised.rawSectionCount == 1
                         && reader.getLastDiagnostic().cause == DRW::OperationCause::None,
                     "raising the token cap permits a fresh file-backed read in each era");
            FuzzInterface memoryRejected;
            reader.setDxfReadTokenByteBudget(16);
            t.expect(!reader.readAscii(&memoryRejected, false, content)
                         && reader.getLastDiagnostic().code == "dxf-token-byte-budget",
                     "memory ASCII applies a configured cap after a binary file read");
            reader.setDxfReadTokenByteBudget(17);
            FuzzInterface memoryRaised;
            t.expect(reader.readAscii(&memoryRaised, false, content)
                         && memoryRaised.rawSectionCount == 1,
                     "memory ASCII fresh reset/raised cap preserves final newline-less EOF");
        }
    }
    const std::string crlf = "0\r\nSECTION\r\n2\r\nLOCAL\r\n1\r\n12345678\r\n0\r\nENDSEC\r\n0\r\nEOF";
    { std::ofstream output(path, std::ios::binary); output.write(crlf.data(), static_cast<std::streamsize>(crlf.size())); }
    dxfRW crlfReader(filename.c_str());
    crlfReader.setDxfReadTokenByteBudget(8);
    FuzzInterface crlfRejected;
    t.expect(!crlfReader.read(&crlfRejected, false)
                 && crlfReader.getLastDiagnostic().code == "dxf-token-byte-budget",
             "file-backed ASCII counts CR before LF, including on text-translating platforms");
    crlfReader.setDxfReadTokenByteBudget(9);
    FuzzInterface crlfRaised;
    t.expect(crlfReader.read(&crlfRaised, false) && crlfRaised.rawSectionCount == 1,
             "raising the physical CRLF cap retains normal ASCII normalization");
    // A normal entity parser reports a stage fallback after its failed token;
    // the acquisition cause must already own the first diagnostic.
    std::string entity = "0\nSECTION\n2\nENTITIES\n0\nTEXT\n5\nA0\n1\n"
        + std::string(17, 'x') + "\n0\nLINE\n5\nA1\n10\n0\n20\n0\n11\n1\n21\n1\n0\nENDSEC\n0\nEOF\n";
    dxfRW typed(nullptr);
    typed.setDxfReadTokenByteBudget(16);
    class EntitySink final : public FuzzInterface {
    public:
        void addLine(const DRW_Line&) override { ++entities; }
        void addText(const DRW_Text&) override { ++entities; }
        std::size_t entities{0};
    } sink;
    t.expect(!typed.readAscii(&sink, false, entity)
                 && typed.getLastDiagnostic().cause == DRW::OperationCause::ResourceLimit
                 && typed.getLastDiagnostic().code == "dxf-token-byte-budget"
                 && sink.entities == 0,
             "typed parse fallback preserves token ResourceLimit and publishes no later LINE");
    typed.setError(DRW::BAD_UNKNOWN);
    t.expect(typed.getLastDiagnostic().code == "dxf-token-byte-budget",
             "later generic errors do not replace the first token acquisition diagnostic");

    std::string repeated = "0\nSECTION\n2\nLOCAL\n";
    for (int index = 0; index < 20; ++index) repeated += "1\n12345678\n";
    repeated += "0\nENDSEC\n0\nEOF\n";
    typed.setDxfReadTokenByteBudget(8);
    FuzzInterface repeatedSink;
    t.expect(typed.readAscii(&repeatedSink, false, repeated) && repeatedSink.rawSectionCount == 1,
             "one-token byte ceiling is not a cumulative acquisition or retention budget");

    std::string composed = "0\nSECTION\n2\nENTITIES\n"
        "0\nLINE\n10\n1\n20\n2\n11\n3\n21\n4\n"
        "0\nTEXT\n10\n0\n20\n0\n40\n1\n1\n" + std::string(17, 'x')
        + "\n0\nLINE\n10\n5\n20\n6\n11\n7\n21\n8\n"
          "0\nENDSEC\n0\nEOF\n";
    for (int nested = 0; nested < 3; ++nested) {
        dxfRW codec(filename.c_str());
        codec.setDxfReadTokenByteBudget(16);
        AdmissionInterface outer;
        int attempts = 0;
        outer.callback = [&]() {
            ++attempts;
            const auto reader = codec.reader.get();
            const auto diagnostic = codec.getLastDiagnostic();
            t.expect(codec.m_readTokenBudgetActive
                         && codec.m_readInputByteBudgetActive
                         && codec.m_wholeOperationActive,
                     "first LINE callback observes the current token/input budgets armed");
            FuzzInterface rejected;
            std::string content = admissionDrawing();
            const bool accepted = nested == 0 ? codec.readAscii(&rejected, false, content)
                : nested == 1 ? codec.read(&rejected, false)
                              : codec.write(&rejected, DRW::AC1024, false);
            t.expect(!accepted && codec.reader.get() == reader
                         && codec.m_readTokenBudgetActive && codec.m_wholeOperationActive
                         && codec.m_readInputByteBudgetActive
                         && sameAdmissionDiagnostic(codec.getLastDiagnostic(), diagnostic),
                     "rejected nested read/readAscii/write leaves outer token/input budget generations armed");
        };
        t.expect(!codec.readAscii(&outer, false, composed) && attempts == 1
                     && outer.lines.size() == 1 && outer.lines[0].basePoint.x == 1
                     && codec.getError() == DRW::BAD_CODE_PARSED
                     && codec.getLastDiagnostic().cause == DRW::OperationCause::ResourceLimit
                     && codec.getLastDiagnostic().code == "dxf-token-byte-budget"
                     && !codec.m_readTokenBudgetActive
                     && !codec.m_readInputByteBudgetActive
                     && !codec.m_wholeOperationActive,
                 "outer exhaustion after nested rejection retains its cause and no later LINE");
        codec.setDxfReadTokenByteBudget(17);
        AdmissionInterface retry;
        t.expect(codec.readAscii(&retry, false, composed) && retry.lines.size() == 2
                     && retry.lines.back().secPoint.y == 8
                     && codec.getLastDiagnostic().cause == DRW::OperationCause::None,
                 "raised-budget retry follows nested rejection and outer overflow");
    }

    { std::ofstream output(path, std::ios::binary); output << composed; }
    for (const bool fileBacked : {false, true}) {
        dxfRW codec(filename.c_str());
        codec.setDxfReadTokenByteBudget(16);
        AdmissionInterface throwing;
        throwing.callback = [&]() {
            t.expect(codec.reader != nullptr && codec.m_readTokenBudgetActive
                         && codec.m_readInputByteBudgetActive
                         && codec.m_wholeOperationActive,
                     "actual throwing callback observes an owned reader and armed operation");
            throw std::runtime_error("token-budget callback interruption");
        };
        bool caught = false;
        try {
            if (fileBacked) (void)codec.read(&throwing, false);
            else (void)codec.readAscii(&throwing, false, composed);
        } catch (const std::runtime_error&) { caught = true; }
        const auto retained = codec.reader.get();
        t.expect(caught && throwing.lines.size() == 1 && retained != nullptr
                     && !codec.m_readTokenBudgetActive
                     && !codec.m_readInputByteBudgetActive
                     && !codec.m_wholeOperationActive,
                 "actual file/memory callback throw retains its reader but disarms both operation flags");
        t.expect(!codec.readAscii(nullptr, false, composed) && codec.reader.get() == retained
                     && codec.getLastDiagnostic().cause == DRW::OperationCause::InvalidArgument
                     && !codec.m_readTokenBudgetActive
                     && !codec.m_readInputByteBudgetActive
                     && !codec.m_wholeOperationActive,
                 "early next rejection owns its diagnostic without dereferencing the interrupted stream");
        codec.setDxfReadTokenByteBudget(17);
        AdmissionInterface retry;
        t.expect(codec.readAscii(&retry, false, composed) && retry.lines.size() == 2
                     && codec.getLastDiagnostic().cause == DRW::OperationCause::None
                     && !codec.m_readTokenBudgetActive
                     && !codec.m_readInputByteBudgetActive
                     && !codec.m_wholeOperationActive,
                 "raised-budget fresh reader recovers after a real throw and early rejection");
    }

    // Model an interrupted operation that retained its failed owned reader.
    // An early next rejection must not borrow that reader's acquisition flag.
    std::istringstream staleInput("1\nlong-value\n");
    dxfRW stale(nullptr);
    stale.reader = std::make_unique<dxfReaderAscii>(&staleInput);
    stale.reader->setTokenByteBudget(2);
    int code = 0;
    t.expect(!stale.reader->readRec(&code) && stale.reader->tokenByteBudgetExceeded(),
             "interrupted-reader token diagnostic control is nonvacuous");
    stale.m_readTokenBudgetActive = true;
    t.expect(!stale.readAscii(nullptr, false, entity)
                 && stale.reader->tokenByteBudgetExceeded()
                 && stale.getLastDiagnostic().cause == DRW::OperationCause::InvalidArgument
                 && !stale.m_readTokenBudgetActive,
             "early next rejection is bound to its operation, not a stale reader token flag");
}

class ExposedDwgReader15 final : public dwgReader15 {
public:
    ExposedDwgReader15(std::unique_ptr<dwgBuffer> buffer, dwgRW* parent)
        : dwgReader15(std::move(buffer), parent) {}

    using dwgReader::readDwgHandles;

    void setObjectBudget(std::size_t budget) noexcept {
        m_readObjectBudget = budget;
    }

    std::size_t readObjectCount() const noexcept {
        return m_readObjectCount;
    }

    bool readHandleMap(std::uint64_t size) {
        return readDwgHandles(
            fileBuf.get(), 0, size,
            (std::numeric_limits<std::uint64_t>::max)(),
            DwgIntegrityAddressSpace::None, -1);
    }
};

class ExposedDwgReader27 final : public dwgReader27 {
public:
    ExposedDwgReader27(std::unique_ptr<dwgBuffer> buffer, dwgRW* parent)
        : dwgReader27(std::move(buffer), parent) {}

    using dwgReader::linkDataStorage;
    using dwgReader::finalizeDataStorageLinks;

    void setFormatVersion(DRW::Version value) noexcept { version = value; }

    void appendDataStorageSection(DRW_DataStorageSection section) {
        m_dataStorageSections.push_back(std::move(section));
    }

    std::size_t linkFailures() const noexcept {
        return m_dataStorageLinkFailures;
    }

    std::size_t linkedRecordCount() const noexcept {
        return m_dataStorageLinkedRecords.size();
    }
};

DRW_DataStorageRecord makeDataStorageTestRecord(
    std::uint64_t handle, const UTF8STRING& handleKey,
    std::vector<std::uint8_t> payload) {
    DRW_DataStorageRecord record;
    record.handle = handle;
    record.handleKey = handleKey;
    record.segmentIndex = 3;
    record.schemaIndex = 5;
    record.payload = std::move(payload);
    static constexpr std::uint8_t signature[] = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i',
        'l', 'e'};
    record.hasPayloadMarker = record.payload.size() >= sizeof(signature)
        && std::equal(std::begin(signature), std::end(signature),
                      record.payload.begin());
    record.payloadMarkerOffset = 0u;
    record.payloadMarkerLength = record.hasPayloadMarker
        ? static_cast<std::uint32_t>(sizeof(signature)) : 0u;
    if (record.hasPayloadMarker)
        record.payloadMarkerSection = "AcDb:AcDsPrototype_1b";
    return record;
}

DRW_DataStorageSection makeDataStorageTestSection(
    std::vector<DRW_DataStorageRecord> records) {
    DRW_DataStorageSection section;
    section.m_version = DRW::AC1027;
    for (DRW_DataStorageRecord& record : records) {
        const std::size_t index = section.records.size();
        section.recordIndexByHandle.emplace(record.handle, index);
        section.recordIndexByHandleKey.emplace(record.handleKey, index);
        section.records.push_back(std::move(record));
    }
    return section;
}

std::vector<std::uint8_t> makeSabTestPayload(bool hasSignature = true) {
    static constexpr std::uint8_t signature[] = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i',
        'l', 'e'};
    std::vector<std::uint8_t> payload;
    if (hasSignature)
        payload.assign(std::begin(signature), std::end(signature));
    payload.insert(payload.end(), {0xFC, 0x53, 0x00, 0x00});
    return payload;
}

std::vector<std::uint8_t> makeAsmTestPayload() {
    static constexpr std::uint8_t signature[] = {
        'A', 'S', 'M', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e',
        '4'};
    std::vector<std::uint8_t> payload(std::begin(signature),
                                      std::end(signature));
    payload.insert(payload.end(), {0xFC, 0x53, 0x00, 0x00});
    return payload;
}

std::vector<std::uint8_t> makeDwgHandleMapVector() {
    // One data group (size=4, handle/location deltas 1/1) followed by the
    // empty terminator group. CRCs cover each size/data span and are computed
    // from the same in-memory bytes the reader receives.
    std::vector<std::uint8_t> bytes {
        0, 4, 1, 1, 0, 0,
        0, 2, 0, 0};
    dwgBuffer buffer(bytes.data(), bytes.size());
    const std::uint16_t dataCrc = buffer.crc8(0xc0c1, 0, 4);
    const std::uint16_t terminatorCrc = buffer.crc8(0xc0c1, 6, 8);
    bytes[4] = static_cast<std::uint8_t>(dataCrc >> 8);
    bytes[5] = static_cast<std::uint8_t>(dataCrc);
    bytes[8] = static_cast<std::uint8_t>(terminatorCrc >> 8);
    bytes[9] = static_cast<std::uint8_t>(terminatorCrc);
    return bytes;
}

void testDwgAggregateObjectBudget(TestContext& t) {
    std::vector<std::uint8_t> bytes = makeDwgHandleMapVector();
    dwgRW owner(nullptr);
    owner.setDwgReadObjectBudget(0u);
    ExposedDwgReader15 limited(
        std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
        &owner);
    t.expect(!limited.readHandleMap(bytes.size())
                 && limited.readObjectBudgetExceeded()
                 && limited.ObjectMap.empty()
                 && limited.readObjectCount() == 0u,
             "DWG aggregate budget refuses before publishing a partial handle map");

    dwgRW retryOwner(nullptr);
    retryOwner.setDwgReadObjectBudget(1u);
    ExposedDwgReader15 retry(
        std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
        &retryOwner);
    t.expect(retry.readHandleMap(bytes.size())
                 && retry.ObjectMap.size() == 1u
                 && !retry.readObjectBudgetExceeded(),
             "DWG object budget permits a bounded valid handle map");
}

void testDwgModelerDataStorageLinking(TestContext& t) {
    std::vector<std::uint8_t> backing{0};
    const std::vector<std::uint8_t> sab = makeSabTestPayload();

    dwgRW validOwner(nullptr);
    ExposedDwgReader27 validReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &validOwner);
    validReader.setFormatVersion(DRW::AC1027);
    validReader.appendDataStorageSection(makeDataStorageTestSection(
        {makeDataStorageTestRecord(0x6Fu, "6F", sab)}));
    DRW_ModelerGeometry validModeler(DRW::E3DSOLID);
    validModeler.handle = 0x6Fu;
    validModeler.setHasDataStorageBinaryData(true);
    validModeler.dataStorageHandle = 0x6Fu;
    validModeler.dataStorageHandleKey = "6F";
    validModeler.m_isEmpty = true;
    validModeler.m_modelerVersion = 168;
    validModeler.m_rawBytes = {0xA5u};
    validModeler.m_dwgAcisPayload = {0x5Au};
    validReader.linkDataStorage(validModeler);
    t.expect(validModeler.hasDataStorageRecord
                 && validModeler.dataStorageData == sab
                 && validModeler.dataStorageSegmentIndex == 3u
                 && validModeler.dataStorageSchemaIndex == 5u
                 && validModeler.hasDataStoragePayloadMarker
                 && validModeler.m_modelerVersion == 2
                 && !validModeler.m_isEmpty
                 && validModeler.m_rawBytes == std::vector<std::uint8_t>{0xA5u}
                 && validModeler.m_dwgAcisPayload
                        == std::vector<std::uint8_t>{0x5Au}
                 && validReader.linkFailures() == 0u
                 && validReader.linkedRecordCount() == 1u,
             "unique AC1027 SAB record links without replacing frame carriers");
    validReader.linkDataStorage(validModeler);
    t.expect(validReader.linkFailures() == 0u
                 && validReader.linkedRecordCount() == 1u,
             "replaying the same DataStorage link is idempotent");

    dwgRW fallbackOwner(nullptr);
    ExposedDwgReader27 fallbackReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &fallbackOwner);
    fallbackReader.setFormatVersion(DRW::AC1027);
    fallbackReader.appendDataStorageSection(makeDataStorageTestSection(
        {makeDataStorageTestRecord(0x71u, "71", sab)}));
    DRW_ModelerGeometry fallbackModeler(DRW::E3DSOLID);
    fallbackModeler.handle = 0x71u;
    fallbackModeler.setHasDataStorageBinaryData(true);
    fallbackModeler.m_modelerVersion = 168;
    fallbackReader.linkDataStorage(fallbackModeler);
    t.expect(fallbackModeler.hasDataStorageRecord
                 && fallbackModeler.dataStorageHandle == 0x71u
                 && fallbackModeler.dataStorageHandleKey == "71"
                 && fallbackModeler.dataStorageData == sab
                 && fallbackModeler.m_modelerVersion == 2
                 && fallbackReader.linkFailures() == 0u,
             "entity-handle fallback links one uniquely keyed AcDs record");

    dwgRW orderOwner(nullptr);
    ExposedDwgReader27 orderReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &orderOwner);
    orderReader.setFormatVersion(DRW::AC1027);
    std::vector<std::uint8_t> firstPayload = sab;
    firstPayload.push_back(0x11u);
    std::vector<std::uint8_t> secondPayload = sab;
    secondPayload.push_back(0x22u);
    orderReader.appendDataStorageSection(makeDataStorageTestSection(
        {makeDataStorageTestRecord(0x70u, "70", secondPayload),
         makeDataStorageTestRecord(0x10u, "10", sab),
         makeDataStorageTestRecord(0x90u, "90", firstPayload)}));
    orderReader.m_dataStorageSections.front().records[0].segmentIndex = 7u;
    orderReader.m_dataStorageSections.front().records[0].schemaIndex = 4u;
    orderReader.m_dataStorageSections.front().records[1].segmentIndex = 2u;
    orderReader.m_dataStorageSections.front().records[1].schemaIndex = 8u;
    orderReader.m_dataStorageSections.front().records[2].segmentIndex = 5u;
    orderReader.m_dataStorageSections.front().records[2].schemaIndex = 1u;

    // Record order (70, 10, 90), sorted handle order (10, 70, 90), and
    // owner traversal order (90, 10, 70) are all distinct. The three bodies
    // are intentionally owned by model space and two different block records.
    DRW_ModelerGeometry nestedBody(DRW::BODY);
    nestedBody.handle = 0x70u;
    nestedBody.parentHandle = 0xC00u;
    // ODA v5.4.1 does not establish the external AcDs modeler-version
    // normalization for BODY. Keep the carrier association, but prove that
    // linking it does not silently promote it to a qualified SAB modeler.
    nestedBody.m_isEmpty = true;
    nestedBody.m_modelerVersion = 168;
    nestedBody.setHasDataStorageBinaryData(true);
    nestedBody.dataStorageHandle = 0x70u;
    nestedBody.dataStorageHandleKey = "70";
    DRW_ModelerGeometry modelSpaceBody(DRW::REGION);
    modelSpaceBody.handle = 0x10u;
    modelSpaceBody.parentHandle = 0xA00u;
    modelSpaceBody.setHasDataStorageBinaryData(true);
    modelSpaceBody.dataStorageHandle = 0x10u;
    modelSpaceBody.dataStorageHandleKey = "10";
    DRW_ModelerGeometry rootBlockBody(DRW::E3DSOLID);
    rootBlockBody.handle = 0x90u;
    rootBlockBody.parentHandle = 0xB00u;
    rootBlockBody.setHasDataStorageBinaryData(true);
    rootBlockBody.dataStorageHandle = 0x90u;
    rootBlockBody.dataStorageHandleKey = "90";

    orderReader.linkDataStorage(rootBlockBody);
    orderReader.linkDataStorage(modelSpaceBody);
    orderReader.linkDataStorage(nestedBody);
    orderReader.finalizeDataStorageLinks();
    t.expect(nestedBody.hasDataStorageRecord
                 && nestedBody.dataStorageData == secondPayload
                 && nestedBody.dataStorageSegmentIndex == 7u
                 && nestedBody.dataStorageSchemaIndex == 4u
                 && nestedBody.m_modelerVersion == 168
                 && nestedBody.m_isEmpty
                 && nestedBody.parentHandle == 0xC00u
                 && modelSpaceBody.hasDataStorageRecord
                 && modelSpaceBody.dataStorageData == sab
                 && modelSpaceBody.dataStorageSegmentIndex == 2u
                 && modelSpaceBody.dataStorageSchemaIndex == 8u
                 && modelSpaceBody.m_modelerVersion == 2
                 && !modelSpaceBody.m_isEmpty
                 && modelSpaceBody.parentHandle == 0xA00u
                 && rootBlockBody.hasDataStorageRecord
                 && rootBlockBody.dataStorageData == firstPayload
                 && rootBlockBody.dataStorageSegmentIndex == 5u
                 && rootBlockBody.dataStorageSchemaIndex == 1u
                 && rootBlockBody.m_modelerVersion == 2
                 && !rootBlockBody.m_isEmpty
                 && rootBlockBody.parentHandle == 0xB00u
                 && orderReader.linkFailures() == 0u
                 && orderReader.linkedRecordCount() == 3u
                 && orderReader.m_dataStorageOrphanRecords == 0u,
             "AcDs bodies bind by handle across distinct block owners and record orders");

    dwgRW mismatchOwner(nullptr);
    ExposedDwgReader27 mismatchReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &mismatchOwner);
    mismatchReader.setFormatVersion(DRW::AC1027);
    mismatchReader.appendDataStorageSection(makeDataStorageTestSection(
        {makeDataStorageTestRecord(0xA1u, "A1", sab),
         makeDataStorageTestRecord(0xA2u, "A2", sab)}));
    DRW_ModelerGeometry mismatchModeler(DRW::E3DSOLID);
    mismatchModeler.handle = 0xA1u;
    mismatchModeler.setHasDataStorageBinaryData(true);
    mismatchModeler.dataStorageHandle = 0xA1u;
    mismatchModeler.dataStorageHandleKey = "A2";
    mismatchModeler.m_modelerVersion = 168;
    mismatchReader.linkDataStorage(mismatchModeler);
    t.expect(!mismatchModeler.hasDataStorageRecord
                 && mismatchModeler.dataStorageData.empty()
                 && mismatchModeler.m_modelerVersion == 168
                 && mismatchReader.linkFailures() == 1u
                 && mismatchReader.linkedRecordCount() == 0u,
             "disagreeing explicit DataStorage handle views never fall back");

    dwgRW ambiguousOwner(nullptr);
    ExposedDwgReader27 ambiguousReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &ambiguousOwner);
    ambiguousReader.setFormatVersion(DRW::AC1027);
    const DRW_DataStorageRecord duplicateRecord =
        makeDataStorageTestRecord(0xB1u, "B1", sab);
    ambiguousReader.appendDataStorageSection(
        makeDataStorageTestSection({duplicateRecord}));
    ambiguousReader.appendDataStorageSection(
        makeDataStorageTestSection({duplicateRecord}));
    DRW_ModelerGeometry ambiguousModeler(DRW::E3DSOLID);
    ambiguousModeler.handle = 0xB1u;
    ambiguousModeler.setHasDataStorageBinaryData(true);
    ambiguousModeler.dataStorageHandle = 0xB1u;
    ambiguousModeler.dataStorageHandleKey = "B1";
    ambiguousModeler.m_modelerVersion = 168;
    ambiguousReader.linkDataStorage(ambiguousModeler);
    t.expect(!ambiguousModeler.hasDataStorageRecord
                 && ambiguousModeler.dataStorageData.empty()
                 && ambiguousModeler.m_modelerVersion == 168
                 && ambiguousReader.linkFailures() == 1u
                 && ambiguousReader.linkedRecordCount() == 0u,
             "duplicate matching DataStorage sections are rejected atomically");

    dwgRW malformedOwner(nullptr);
    ExposedDwgReader27 malformedReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &malformedOwner);
    malformedReader.setFormatVersion(DRW::AC1027);
    malformedReader.appendDataStorageSection(makeDataStorageTestSection(
        {makeDataStorageTestRecord(0xC1u, "C1",
                                   makeSabTestPayload(false))}));
    DRW_ModelerGeometry malformedModeler(DRW::E3DSOLID);
    malformedModeler.handle = 0xC1u;
    malformedModeler.setHasDataStorageBinaryData(true);
    malformedModeler.dataStorageHandle = 0xC1u;
    malformedModeler.dataStorageHandleKey = "C1";
    malformedModeler.m_modelerVersion = 168;
    malformedReader.linkDataStorage(malformedModeler);
    t.expect(malformedModeler.hasDataStorageRecord
                 && malformedModeler.dataStorageData
                        == makeSabTestPayload(false)
                 && !malformedModeler.hasDataStoragePayloadMarker
                 && malformedModeler.m_modelerVersion == 168
                 && malformedReader.linkFailures() == 0u,
             "non-SAB AcDs record stays opaque and cannot normalize its version");

    dwgRW asmOwner(nullptr);
    ExposedDwgReader27 asmReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &asmOwner);
    asmReader.setFormatVersion(DRW::AC1027);
    const std::vector<std::uint8_t> asmPayload = makeAsmTestPayload();
    asmReader.appendDataStorageSection(makeDataStorageTestSection(
        {makeDataStorageTestRecord(0xC2u, "C2", asmPayload)}));
    DRW_ModelerGeometry asmModeler(DRW::E3DSOLID);
    asmModeler.handle = 0xC2u;
    asmModeler.setHasDataStorageBinaryData(true);
    asmModeler.dataStorageHandle = 0xC2u;
    asmModeler.dataStorageHandleKey = "C2";
    asmModeler.m_modelerVersion = 168;
    asmReader.linkDataStorage(asmModeler);
    t.expect(asmModeler.hasDataStorageRecord
                 && asmModeler.dataStorageData == asmPayload
                 && !asmModeler.hasDataStoragePayloadMarker
                 && asmModeler.m_modelerVersion == 168
                 && asmReader.linkFailures() == 0u,
             "ASM BinaryFile4 is retained but cannot promote the ACIS carrier version");

    dwgRW versionOwner(nullptr);
    ExposedDwgReader27 versionReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &versionOwner);
    versionReader.setFormatVersion(DRW::AC1027);
    DRW_DataStorageSection laterVersion = makeDataStorageTestSection(
        {makeDataStorageTestRecord(0xD1u, "D1", sab)});
    laterVersion.m_version = DRW::AC1032;
    versionReader.appendDataStorageSection(std::move(laterVersion));
    DRW_ModelerGeometry versionModeler(DRW::E3DSOLID);
    versionModeler.handle = 0xD1u;
    versionModeler.setHasDataStorageBinaryData(true);
    versionModeler.dataStorageHandle = 0xD1u;
    versionModeler.dataStorageHandleKey = "D1";
    versionModeler.m_modelerVersion = 168;
    versionReader.linkDataStorage(versionModeler);
    versionReader.finalizeDataStorageLinks();
    t.expect(!versionModeler.hasDataStorageRecord
                 && versionModeler.dataStorageData.empty()
                 && versionModeler.m_modelerVersion == 168
                 && versionReader.linkFailures() == 1u
                 && versionReader.m_dataStorageOrphanRecords == 1u
                 && versionReader.m_dataStorageSections[0].orphanRecordCount
                        == 1u,
             "wrong-version DataStorage remains unlinked and is reported orphaned");

    std::vector<std::uint8_t> keyOnlyPayload = sab;
    keyOnlyPayload.push_back(0xD3u);
    std::vector<std::uint8_t> handleOnlyPayload = sab;
    handleOnlyPayload.push_back(0xD4u);
    dwgRW singleIdentityOwner(nullptr);
    ExposedDwgReader27 singleIdentityReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &singleIdentityOwner);
    singleIdentityReader.setFormatVersion(DRW::AC1027);
    singleIdentityReader.appendDataStorageSection(makeDataStorageTestSection(
        {makeDataStorageTestRecord(0xD2u, "D2", sab),
         makeDataStorageTestRecord(0xD3u, "D3", keyOnlyPayload),
         makeDataStorageTestRecord(0xD4u, "D4", handleOnlyPayload)}));

    DRW_ModelerGeometry keyOnlyModeler(DRW::E3DSOLID);
    keyOnlyModeler.handle = 0xD2u;
    keyOnlyModeler.setHasDataStorageBinaryData(true);
    keyOnlyModeler.dataStorageHandle = DRW::NoHandle;
    keyOnlyModeler.dataStorageHandleKey = "D3";
    singleIdentityReader.linkDataStorage(keyOnlyModeler);
    t.expect(keyOnlyModeler.hasDataStorageRecord
                 && keyOnlyModeler.dataStorageHandle == 0xD3u
                 && keyOnlyModeler.dataStorageHandleKey == "D3"
                 && keyOnlyModeler.dataStorageData == keyOnlyPayload,
             "explicit DataStorage handle key resolves without a numeric view or entity-handle fallback");

    DRW_ModelerGeometry handleOnlyModeler(DRW::E3DSOLID);
    handleOnlyModeler.handle = 0xD2u;
    handleOnlyModeler.setHasDataStorageBinaryData(true);
    handleOnlyModeler.dataStorageHandle = 0xD4u;
    handleOnlyModeler.dataStorageHandleKey.clear();
    singleIdentityReader.linkDataStorage(handleOnlyModeler);
    t.expect(handleOnlyModeler.hasDataStorageRecord
                 && handleOnlyModeler.dataStorageHandle == 0xD4u
                 && handleOnlyModeler.dataStorageHandleKey == "D4"
                 && handleOnlyModeler.dataStorageData == handleOnlyPayload
                 && singleIdentityReader.linkFailures() == 0u
                 && singleIdentityReader.linkedRecordCount() == 2u,
             "explicit numeric DataStorage handle resolves without a lexical view or entity-handle fallback");

    DRW_ModelerGeometry missingKeyModeler(DRW::E3DSOLID);
    missingKeyModeler.handle = 0xD2u;
    missingKeyModeler.setHasDataStorageBinaryData(true);
    missingKeyModeler.dataStorageHandle = DRW::NoHandle;
    missingKeyModeler.dataStorageHandleKey = "D5";
    singleIdentityReader.linkDataStorage(missingKeyModeler);
    DRW_ModelerGeometry missingHandleModeler(DRW::E3DSOLID);
    missingHandleModeler.handle = 0xD2u;
    missingHandleModeler.setHasDataStorageBinaryData(true);
    missingHandleModeler.dataStorageHandle = 0xD5u;
    missingHandleModeler.dataStorageHandleKey.clear();
    singleIdentityReader.linkDataStorage(missingHandleModeler);
    singleIdentityReader.finalizeDataStorageLinks();
    t.expect(!missingKeyModeler.hasDataStorageRecord
                 && missingKeyModeler.dataStorageData.empty()
                 && !missingHandleModeler.hasDataStorageRecord
                 && missingHandleModeler.dataStorageData.empty()
                 && singleIdentityReader.linkFailures() == 2u
                 && singleIdentityReader.linkedRecordCount() == 2u
                 && singleIdentityReader.m_dataStorageOrphanRecords == 1u,
             "missing explicit DataStorage identity views never fall back to the entity handle");

    dwgRW unversionedOwner(nullptr);
    ExposedDwgReader27 unversionedReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &unversionedOwner);
    unversionedReader.setFormatVersion(DRW::AC1027);
    DRW_DataStorageSection unversionedSection = makeDataStorageTestSection(
        {makeDataStorageTestRecord(0xD6u, "D6", sab)});
    unversionedSection.m_version = DRW::UNKNOWNV;
    unversionedReader.appendDataStorageSection(std::move(unversionedSection));
    DRW_ModelerGeometry unversionedModeler(DRW::REGION);
    unversionedModeler.handle = 0xD5u;
    unversionedModeler.setHasDataStorageBinaryData(true);
    unversionedModeler.dataStorageHandle = 0xD6u;
    unversionedModeler.dataStorageHandleKey = "D6";
    unversionedReader.linkDataStorage(unversionedModeler);
    unversionedReader.finalizeDataStorageLinks();
    t.expect(unversionedModeler.hasDataStorageRecord
                 && unversionedModeler.dataStorageHandle == 0xD6u
                 && unversionedModeler.dataStorageData == sab
                 && unversionedReader.linkFailures() == 0u
                 && unversionedReader.linkedRecordCount() == 1u
                 && unversionedReader.m_dataStorageOrphanRecords == 0u,
             "unknown-version DataStorage section still requires an exact owner identity");

    dwgRW preAc1027Owner(nullptr);
    ExposedDwgReader27 preAc1027Reader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &preAc1027Owner);
    preAc1027Reader.setFormatVersion(DRW::AC1024);
    preAc1027Reader.appendDataStorageSection(makeDataStorageTestSection(
        {makeDataStorageTestRecord(0xD7u, "D7", sab)}));
    DRW_ModelerGeometry preAc1027Modeler(DRW::E3DSOLID);
    preAc1027Modeler.handle = 0xD8u;
    preAc1027Modeler.setHasDataStorageBinaryData(true);
    preAc1027Modeler.dataStorageHandle = 0xD7u;
    preAc1027Modeler.dataStorageHandleKey = "D7";
    preAc1027Reader.linkDataStorage(preAc1027Modeler);
    preAc1027Reader.finalizeDataStorageLinks();
    t.expect(!preAc1027Modeler.hasDataStorageRecord
                 && preAc1027Modeler.dataStorageData.empty()
                 && preAc1027Reader.linkFailures() == 0u
                 && preAc1027Reader.linkedRecordCount() == 0u
                 && preAc1027Reader.m_dataStorageOrphanRecords == 1u,
             "AC1024 reader does not link AC1027 DataStorage records");

    dwgRW unadvertisedOwner(nullptr);
    ExposedDwgReader27 unadvertisedReader(
        std::make_unique<dwgBuffer>(backing.data(), backing.size()),
        &unadvertisedOwner);
    unadvertisedReader.setFormatVersion(DRW::AC1027);
    unadvertisedReader.appendDataStorageSection(makeDataStorageTestSection(
        {makeDataStorageTestRecord(0xD9u, "D9", sab)}));
    DRW_ModelerGeometry unadvertisedModeler(DRW::E3DSOLID);
    unadvertisedModeler.handle = 0xDAu;
    unadvertisedModeler.dataStorageHandle = 0xD9u;
    unadvertisedModeler.dataStorageHandleKey = "D9";
    unadvertisedReader.linkDataStorage(unadvertisedModeler);
    unadvertisedReader.finalizeDataStorageLinks();
    t.expect(!unadvertisedModeler.hasDataStorageRecord
                 && unadvertisedModeler.dataStorageData.empty()
                 && unadvertisedReader.linkFailures() == 0u
                 && unadvertisedReader.linkedRecordCount() == 0u
                 && unadvertisedReader.m_dataStorageOrphanRecords == 1u,
             "unadvertised DataStorage handle fields do not claim an out-of-line record");
}

void testAcshActionBodyExactSpan(TestContext& t) {
    using Status = DRW_AssociativePrefixStatus::ParseStatus;
    t.expect(DRW_AssociativePrefixStatus::fromBoundedBody(true, 128u, 128u)
                 == Status::Complete,
             "ACSH action body is complete at its exact bounded end");
    t.expect(DRW_AssociativePrefixStatus::fromBoundedBody(true, 127u, 128u)
                 == Status::Partial,
             "ACSH action body with an unparsed bounded suffix remains partial");
    t.expect(DRW_AssociativePrefixStatus::fromBoundedBody(true, 129u, 128u)
                 == Status::Partial,
             "ACSH action body cannot be complete after exceeding its bound");
    t.expect(DRW_AssociativePrefixStatus::fromBoundedBody(false, 128u, 128u)
                 == Status::Partial,
             "ACSH action body decode failure remains partial at the bound");

    const auto makeBody = [](bool suffix, std::int32_t profileBits,
                             std::int32_t declaredProfileBits = 5,
                             std::int32_t profileType = 77,
                             bool useEmbeddedPolyline = false,
                             const std::vector<std::uint8_t>& polylineBytes = {},
                             std::uint32_t polylineBitSize = 0) {
        dwgBufferW writer;
        writer.putBitLong(33);
        writer.putBitLong(29);
        writer.put3BitDouble(DRW_Coord(0.0, 0.0, 1.0));
        writer.putBitDouble(0.25);
        writer.putBitDouble(1.5);
        writer.putBitDouble(2.5);
        writer.putBitDouble(0.75);
        writer.putBitDouble(1.0);
        writer.putBitDouble(-0.5);
        writer.putBoolBit(true);
        writer.putBitShort(2);
        writer.putBitShort(3);
        writer.putBoolBit(true);
        writer.putBoolBit(false);
        writer.putBoolBit(true);
        writer.putBoolBit(true);
        writer.put3BitDouble(DRW_Coord(1.0, 1.0, 1.0));
        writer.putBoolBit(false);
        for (unsigned i = 0; i < 16; ++i)
            writer.putBitDouble(i == 0 || i == 5 || i == 10 || i == 15
                                    ? 1.0 : 0.0);
        for (unsigned i = 0; i < 16; ++i)
            writer.putBitDouble(i == 0 || i == 5 || i == 10 || i == 15
                                    ? 1.0 : 0.0);
        writer.putBitLong(profileType);
        if (profileType == 15 || profileType == 16) {
            // The qualified codec uses a distinct modeler-wire-body form;
            // this control checks that it remains bounded opaque data.
            writer.putBoolBit(false);
            writer.putBitShort(2);
            writer.putRawChar8(0xA5u);
        } else {
            writer.putBitLong(useEmbeddedPolyline
                ? static_cast<std::int32_t>(polylineBitSize)
                : declaredProfileBits);
            if (useEmbeddedPolyline) {
                for (std::uint32_t i = 0; i < polylineBitSize; ++i) {
                    const bool value =
                        (polylineBytes[i / 8u]
                            & (1u << (7u - i % 8u))) != 0u;
                    writer.putBoolBit(value);
                }
            } else {
                for (std::int32_t i = 0; i < profileBits; ++i)
                    writer.putBoolBit((i % 2) == 0);
            }
            writer.putBitLong(0);
            if (suffix)
                writer.putBoolBit(false);
        }
        const std::uint32_t endBit = static_cast<std::uint32_t>(
            writer.size() * 8u - (writer.bitPos() == 0u
                ? 0u : 8u - writer.bitPos()));
        return std::make_pair(writer.data(), endBit);
    };
    const auto validBody = makeBody(true, 5);
    dwgBuffer validBuffer(validBody.first.data(), validBody.first.size());
    DRW_AcShHistoryObject::SweepActionBodyCapture capture;
    std::uint64_t parsedEnd = 0;
    const bool validRead = DRW_AcShHistoryTestAccess::parseSweepActionBody(
        DRW::AC1027, validBuffer, validBody.second, capture, parsedEnd);
    t.expect(validRead && parsedEnd == validBody.second
                 && validBuffer.getPosition() * 8u + validBuffer.getBitPos()
                     == validBody.second
                 && capture.m_operationMajor == 33
                 && capture.m_operationMinor == 29
                 && capture.m_direction.z == 1.0
                 && capture.m_scalars[0] == 0.25
                 && capture.m_scalars[4] == 1.0
                 && capture.m_solid
                 && capture.m_alignOption == 2
                 && capture.m_miterOption == 3
                 && capture.m_profileType == 77
                 && capture.m_profileBitSize == 5u
                 && capture.m_profileBits == std::vector<std::uint8_t>{0xA8u}
                 && capture.m_pathType == 0
                 && capture.m_bodyStartBit == 0u
                 && capture.m_bodyBitSize == validBody.second
                 && capture.m_bodyBits == validBody.first
                 && capture.m_opaqueTailBitSize == 1u
                 && capture.m_opaqueTailBits == std::vector<std::uint8_t>{0x00u}
                 && !capture.m_structuralFieldsComplete
                 && !capture.m_exactBodyEnd,
             "ACSH Sweep candidate fields parse transactionally and retain the opaque one-bit suffix");

    dwgBufferW embeddedWriter;
    embeddedWriter.putBitShort(0x073Fu);
    embeddedWriter.putBitDouble(0.5);
    embeddedWriter.putBitDouble(2.0);
    embeddedWriter.putBitDouble(0.0);
    embeddedWriter.put3BitDouble(DRW_Coord(0.0, 0.0, 1.0));
    embeddedWriter.putBitLong(2);
    embeddedWriter.putBitLong(1);
    embeddedWriter.putBitLong(2);
    embeddedWriter.putBitLong(1);
    embeddedWriter.putRawDouble(1.0);
    embeddedWriter.putRawDouble(2.0);
    embeddedWriter.putRawDouble(3.0);
    embeddedWriter.putRawDouble(4.0);
    embeddedWriter.putBitDouble(0.25);
    embeddedWriter.putBitLong(101);
    embeddedWriter.putBitLong(102);
    embeddedWriter.putBitDouble(0.75);
    embeddedWriter.putBitDouble(1.25);
    const std::uint32_t embeddedPolylineBits = static_cast<std::uint32_t>(
        embeddedWriter.size() * 8u - (embeddedWriter.bitPos() == 0u
            ? 0u : 8u - embeddedWriter.bitPos()));
    const auto embeddedPolylineBody = makeBody(
        false, 0, 0, 77, true, embeddedWriter.data(), embeddedPolylineBits);
    dwgBuffer embeddedPolylineBuffer(embeddedPolylineBody.first.data(),
                                     embeddedPolylineBody.first.size());
    DRW_AcShHistoryObject::SweepActionBodyCapture embeddedPolylineCapture;
    std::uint64_t embeddedPolylineEnd = 0;
    const bool embeddedPolylineRead =
        DRW_AcShHistoryTestAccess::parseSweepActionBody(
            DRW::AC1027, embeddedPolylineBuffer, embeddedPolylineBody.second,
            embeddedPolylineCapture, embeddedPolylineEnd);
    const auto& embeddedPolyline =
        embeddedPolylineCapture.m_profilePolyline;
    t.expect(embeddedPolylineRead
                 && embeddedPolylineEnd == embeddedPolylineBody.second
                 && embeddedPolyline.m_fieldsParsed
                 && embeddedPolyline.m_spanCaptured
                 && embeddedPolyline.m_flags == 0x073Fu
                 && embeddedPolyline.m_constantWidth == 0.5
                 && embeddedPolyline.m_elevation == 2.0
                 && embeddedPolyline.m_thickness == 0.0
                 && embeddedPolyline.m_normal.z == 1.0
                 && embeddedPolyline.m_vertices.size() == 2u
                 && embeddedPolyline.m_vertices[0].m_x == 1.0
                 && embeddedPolyline.m_vertices[0].m_y == 2.0
                 && embeddedPolyline.m_vertices[0].m_bulge == 0.25
                 && embeddedPolyline.m_vertices[0].m_vertexId == 101
                 && embeddedPolyline.m_vertices[0].m_startWidth == 0.75
                 && embeddedPolyline.m_vertices[0].m_endWidth == 1.25
                 && embeddedPolyline.m_vertices[1].m_x == 3.0
                 && embeddedPolyline.m_vertices[1].m_y == 4.0
                 && embeddedPolyline.m_vertices[1].m_vertexId == 102,
             "type-77 embedded LWPOLYLINE fields decode within the declared bit span");

    dwgBufferW malformedPolylineWriter;
    malformedPolylineWriter.putBitShort(0x0800u);
    malformedPolylineWriter.putRawChar8(0xA5u);
    const std::uint32_t malformedPolylineBits = static_cast<std::uint32_t>(
        malformedPolylineWriter.size() * 8u
        - (malformedPolylineWriter.bitPos() == 0u
            ? 0u : 8u - malformedPolylineWriter.bitPos()));
    const auto malformedPolylineBody = makeBody(
        false, 0, 0, 77, true,
        malformedPolylineWriter.data(), malformedPolylineBits);
    dwgBuffer malformedPolylineBuffer(malformedPolylineBody.first.data(),
                                      malformedPolylineBody.first.size());
    DRW_AcShHistoryObject::SweepActionBodyCapture malformedPolylineCapture;
    std::uint64_t malformedPolylineEnd = 0;
    const bool malformedPolylineRead =
        DRW_AcShHistoryTestAccess::parseSweepActionBody(
            DRW::AC1027, malformedPolylineBuffer,
            malformedPolylineBody.second, malformedPolylineCapture,
            malformedPolylineEnd);
    t.expect(malformedPolylineRead
                 && malformedPolylineEnd == malformedPolylineBody.second
                 && malformedPolylineCapture.m_exactBodyEnd
                 && malformedPolylineCapture.m_profileBits
                    == malformedPolylineWriter.data()
                 && malformedPolylineCapture.m_profilePolyline.m_vertices.empty()
                 && !malformedPolylineCapture.m_profilePolyline.m_fieldsParsed,
             "invalid embedded LWPOLYLINE flags retain exact raw payload without losing the bounded Sweep body");

    const auto specialProfileBody = makeBody(false, 0, 0, 15);
    dwgBuffer specialProfileBuffer(specialProfileBody.first.data(),
                                   specialProfileBody.first.size());
    DRW_AcShHistoryObject::SweepActionBodyCapture specialProfileCapture;
    std::uint64_t specialProfileEnd = 0;
    const bool specialProfileRead =
        DRW_AcShHistoryTestAccess::parseSweepActionBody(
            DRW::AC1027, specialProfileBuffer, specialProfileBody.second,
            specialProfileCapture, specialProfileEnd);
    t.expect(specialProfileRead
                 && specialProfileEnd == specialProfileBody.second
                 && specialProfileCapture.m_profileType == 15
                 && specialProfileCapture.m_bodyBits == specialProfileBody.first
                 && specialProfileCapture.m_opaqueTailBitSize > 0u
                 && !specialProfileCapture.m_structuralFieldsComplete
                 && !specialProfileCapture.m_exactBodyEnd,
             "unqualified polyline modeler-body profile is retained as bounded opaque tail");

    const auto exactBody = makeBody(false, 5);
    dwgBuffer exactBuffer(exactBody.first.data(), exactBody.first.size());
    DRW_AcShHistoryObject::SweepActionBodyCapture exactCapture;
    std::uint64_t exactEnd = 0;
    const bool exactRead = DRW_AcShHistoryTestAccess::parseSweepActionBody(
        DRW::AC1027, exactBuffer, exactBody.second, exactCapture, exactEnd);
    t.expect(exactRead && exactEnd == exactBody.second
                 && exactCapture.m_structuralFieldsComplete
                 && exactCapture.m_exactBodyEnd
                 && exactCapture.m_bodyBitSize == exactBody.second
                 && exactCapture.m_bodyBits == exactBody.first
                 && exactCapture.m_opaqueTailBitSize == 0u,
             "ACSH Sweep action body is complete only when all framed fields end at the exact bound");

    const auto truncatedBody = makeBody(false, 6, 6);
    dwgBuffer retryBuffer(truncatedBody.first.data(), truncatedBody.first.size());
    DRW_AcShHistoryObject::SweepActionBodyCapture retryCapture;
    retryCapture.m_operationMajor = 999;
    std::uint64_t retryEnd = 999;
    const bool truncatedRead = DRW_AcShHistoryTestAccess::parseSweepActionBody(
        DRW::AC1027, retryBuffer, truncatedBody.second - 1u,
        retryCapture, retryEnd);
    t.expect(!truncatedRead && retryCapture.m_operationMajor == 999
                 && retryEnd == 999u && retryBuffer.getPosition() == 0u
                 && retryBuffer.getBitPos() == 0u,
             "truncated ACSH Sweep entity body leaves caller state and cursor unchanged");
    const bool correctedRead = DRW_AcShHistoryTestAccess::parseSweepActionBody(
        DRW::AC1027, retryBuffer, truncatedBody.second,
        retryCapture, retryEnd);
    t.expect(correctedRead && retryCapture.m_profileBitSize == 6u
                 && retryEnd == truncatedBody.second,
             "corrected ACSH Sweep body parses on the same buffer after truncation refusal");

    const auto overBudgetBody = makeBody(false, 0, 134217729);
    dwgBuffer overBudgetBuffer(overBudgetBody.first.data(),
                               overBudgetBody.first.size());
    DRW_AcShHistoryObject::SweepActionBodyCapture overBudgetCapture;
    std::uint64_t overBudgetEnd = 0;
    const bool overBudgetRead =
        DRW_AcShHistoryTestAccess::parseSweepActionBody(
            DRW::AC1027, overBudgetBuffer, overBudgetBody.second,
            overBudgetCapture, overBudgetEnd);
    t.expect(!overBudgetRead && overBudgetEnd == 0u
                 && overBudgetBuffer.getPosition() == 0u
                 && overBudgetBuffer.getBitPos() == 0u,
             "oversized ACSH Sweep embedded bit count is rejected without cursor movement");
}

void testDwgModelerHistoryHandleField(TestContext& t) {
    const auto read = [](const std::vector<std::uint8_t>& bytes,
                         std::uint64_t endBit, bool& present,
                         dwgHandle& field, DRW_DwgSubrecordRange& span,
                         std::unique_ptr<dwgBuffer>& buffer) {
        buffer = std::make_unique<dwgBuffer>(bytes.data(), bytes.size());
        return DwgModelerHistoryFieldTestAccess::parse(
            DRW::AC1027, *buffer, endBit, present, field, span);
    };

    bool present = false;
    dwgHandle field;
    DRW_DwgSubrecordRange span;
    std::unique_ptr<dwgBuffer> buffer;
    const std::vector<std::uint8_t> nullField{0x30u};
    const bool nullRead = read(nullField, 8u, present, field, span, buffer);
    t.expect(nullRead && present && field.rawCode == DRW::DwgHardOwnership
                 && field.code == DRW::DwgHardOwnership && field.size == 0u
                 && field.ref64 == 0u && span.m_startBit == 0u
                 && span.m_bitSize == 8u && span.m_version == DRW::AC1027
                 && span.m_count == 1u && span.m_parseComplete,
             "AC1027 null History ID retains its encoded role and exact H span");

    const std::vector<std::uint8_t> nonNullField{0x32u, 0x02u, 0xE4u};
    const bool nonNullRead = read(nonNullField, 24u, present, field, span,
                                  buffer);
    t.expect(nonNullRead && present
                 && field.rawCode == DRW::DwgHardOwnership
                 && field.size == 2u && field.ref64 == 0x2E4u
                 && span.m_bitSize == 24u,
             "AC1027 non-null History ID retains its full encoded value");

    const std::vector<std::uint8_t> otherRole{0x52u, 0x02u, 0xE4u};
    const bool otherRoleRead = read(otherRole, 24u, present, field, span,
                                    buffer);
    t.expect(otherRoleRead && present && field.rawCode == DRW::DwgHardPointer
                 && field.ref64 == 0x2E4u,
             "History ID parser preserves an alternate wire role without guessing semantics");

    const bool truncatedRead = read(nullField, 7u, present, field, span,
                                    buffer);
    t.expect(!truncatedRead && !present && field.rawCode == 0u
                 && field.ref64 == 0u && !span.m_parseComplete
                 && buffer->isGood()
                 && buffer->getPosition() == 0u && buffer->getBitPos() == 0u,
             "partial History ID H is rejected without advancing the source cursor");

    const bool retriedRead = read(nonNullField, 24u, present, field, span,
                                  buffer);
    t.expect(retriedRead && present && field.rawCode == DRW::DwgHardOwnership
                 && field.ref64 == 0x2E4u && span.m_bitSize == 24u,
             "corrected History ID H succeeds after partial-field refusal");

    const std::vector<std::uint8_t> emptyTail{0u};
    const bool absentRead = read(emptyTail, 0u, present, field, span,
                                 buffer);
    t.expect(absentRead && !present && field.rawCode == 0u
                 && !span.m_parseComplete,
             "bounded empty History ID tail remains distinct from truncation");
}

class ExposedMLeader final : public DRW_MLeader {
public:
    using DRW_MLeader::parseCode;
    void resetForTest() { resetDwgState(); }
};

void testDxfMLeaderEntityTextOwnerBudget(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const bool blockLabels : {false, true}) {
            const std::string records =
                generatedMLeaderEntityTextBudgetWire(binary, blockLabels);
            t.expect(!records.empty(),
                     "generated ASCII/Binary MLEADER text records are writable");
            if (records.empty())
                continue;

            const std::string retainedText = blockLabels
                ? std::string(128u, 'L') + std::string(256u, 'F')
                : std::string(256u, 'C');
            const auto valuesMatch = [blockLabels](const ExposedMLeader& value,
                                                    bool final) {
                if (blockLabels) {
                    return value.blockLabels.size() == 2u
                        && value.blockLabels[0].labelText
                            == std::string(128u, 'L')
                        && value.blockLabels[1].labelText
                            == (final ? std::string(256u, 'F')
                                      : std::string("OLD-LAST"));
                }
                return value.context.textLabel
                    == (final ? std::string(256u, 'C')
                              : std::string("OLD-CONTEXT"));
            };
            const auto parseRecords = [binary, &records, &valuesMatch](
                std::size_t limit, ExposedMLeader* output,
                std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
                std::istringstream input(records,
                                         std::ios::in | std::ios::binary);
                std::unique_ptr<dxfReader> reader = binary
                    ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                    : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
                auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
                reader->setRetainedByteBudget(budget);
                ExposedMLeader parsed;
                bool ok = true;
                int code = 0;
                while (reader->readRec(&code)) {
                    if (!parsed.parseCode(code, reader)) {
                        ok = false;
                        break;
                    }
                }
                ok = ok && !budget->exceeded();
                if (output != nullptr)
                    *output = parsed;
                if (outputBudget != nullptr)
                    *outputBudget = budget;
                return ok;
            };

            std::size_t low = 0u;
            std::size_t high = records.size() * 16u + 4096u;
            while (low < high) {
                const std::size_t middle = low + (high - low) / 2u;
                if (parseRecords(middle, nullptr, nullptr))
                    high = middle;
                else
                    low = middle + 1u;
            }
            const std::size_t exactCap = low;
            ExposedMLeader admitted;
            std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
            const bool exact = parseRecords(exactCap, &admitted,
                                            &admittedBudget);
            t.expect(exact && admittedBudget != nullptr
                         && valuesMatch(admitted, true)
                         && admittedBudget->used() == retainedText.size()
                         && !admittedBudget->exceeded(),
                     "MLEADER nested text replacements retain only final logical values at the measured exact cap");
            if (exact) {
                ExposedMLeader copied(admitted);
                ExposedMLeader assigned;
                assigned = admitted;
                admitted.resetForTest();
                t.expect(admittedBudget->used() == retainedText.size()
                             && valuesMatch(copied, true)
                             && valuesMatch(assigned, true),
                         "MLEADER nested text lease survives copy, assignment, and source reset");
                copied.resetForTest();
                ExposedMLeader moved(std::move(assigned));
                assigned.resetForTest();
                ExposedMLeader moveAssigned;
                moveAssigned = std::move(moved);
                moved.resetForTest();
                t.expect(admittedBudget->used() == retainedText.size()
                             && valuesMatch(moveAssigned, true),
                         "MLEADER nested text lease transfers through move operations");
                moveAssigned.resetForTest();
                t.expect(admittedBudget->used() == 0u,
                         "final MLEADER reset releases all nested text charges");
            }

            ExposedMLeader rejected;
            std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
            const bool under = exactCap != 0u
                && !parseRecords(exactCap - 1u, &rejected, &rejectedBudget);
            const std::size_t priorBytes = blockLabels
                ? 128u + std::string("OLD-LAST").size()
                : std::string("OLD-CONTEXT").size();
            t.expect(under && rejectedBudget != nullptr
                         && rejectedBudget->exceeded()
                         && valuesMatch(rejected, false)
                         && rejectedBudget->used() == priorBytes,
                     "one-byte-under MLEADER nested text admission preserves the prior values and retained-byte charge");
            if (rejectedBudget != nullptr) {
                rejected.resetForTest();
                t.expect(rejectedBudget->used() == 0u,
                         "rejected MLEADER nested text reset releases surviving charges");
            }
        }
    }
}

void testDxfMLeaderTextCallbackBudget(TestContext& t) {
    class Capture final : public FuzzInterface {
    public:
        void addMLeader(const DRW_MLeader *value) override {
            events.emplace_back("MLEADER");
            if (value != nullptr) {
                if (value->context.hasTextContents)
                    nestedTextValues.push_back(value->context.textLabel);
                for (const DRW_MLeader::BlockLabelEntry& entry :
                     value->blockLabels)
                    nestedTextValues.push_back(entry.labelText);
            }
        }

        void addLine(const DRW_Line& value) override {
            events.emplace_back("LINE");
            lineHandles.push_back(value.handle);
            lineStarts.push_back(value.basePoint);
            lineEnds.push_back(value.secPoint);
        }

        std::vector<std::string> events;
        std::vector<std::string> nestedTextValues;
        std::vector<std::uint32_t> lineHandles;
        std::vector<DRW_Coord> lineStarts;
        std::vector<DRW_Coord> lineEnds;
    };

    for (const bool binary : {false, true}) {
        for (const bool blockLabels : {false, true}) {
        const std::string textLabel(512u, 'M');
        const std::vector<std::string> expectedTextValues = blockLabels
            ? std::vector<std::string>{std::string(128u, 'L'), textLabel}
            : std::vector<std::string>{textLabel};
        const std::string drawing =
            generatedMLeaderTextCallbackBudgetDrawing(binary, blockLabels);
        t.expect(!drawing.empty(),
                 "generated ASCII/Binary MLEADER nested-text callback drawing is writable");
        if (drawing.empty())
            continue;

        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const auto directory = std::filesystem::temp_directory_path()
            / ("libdxfrw-mleader-text-callback-budget-"
               + std::to_string(nonce));
        std::error_code filesystemError;
        if (!std::filesystem::create_directory(directory, filesystemError)
            || filesystemError) {
            t.expect(false,
                     "create isolated temporary directory for MLEADER callback budget");
            continue;
        }
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove_all(path, error);
            }
        } cleanup{directory};

        const auto path = directory / (binary
            ? (blockLabels ? "mleader-block-binary.dxf" : "mleader-text-binary.dxf")
            : (blockLabels ? "mleader-block-ascii.dxf" : "mleader-text-ascii.dxf"));
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "generated MLEADER callback drawing uses disposable storage");
        }

        const std::string filename = path.string();
        const auto callbacksMatch = [&expectedTextValues](
                const Capture& capture) {
            return capture.events == std::vector<std::string>{"MLEADER", "LINE"}
                && capture.nestedTextValues == expectedTextValues
                && capture.lineHandles.size() == 1u
                && capture.lineHandles.front() != 0u
                && capture.lineStarts.size() == 1u
                && capture.lineEnds.size() == 1u
                && capture.lineStarts.front().x == 3.0
                && capture.lineStarts.front().y == 4.0
                && capture.lineStarts.front().z == 5.0
                && capture.lineEnds.front().x == 6.0
                && capture.lineEnds.front().y == 7.0
                && capture.lineEnds.front().z == 8.0;
        };
        const auto fullReadSucceeds = [&](std::size_t limit) {
            dxfRW codec(filename.c_str());
            codec.setDxfReadRetainedByteBudget(limit);
            Capture capture;
            return codec.read(&capture, false) && callbacksMatch(capture);
        };

        std::size_t low = 0u;
        std::size_t high = drawing.size() * 16u + 4096u;
        const bool ampleRead = fullReadSucceeds(high);
        t.expect(ampleRead,
                 "full MLEADER/LINE drawing succeeds with ample retained-byte budget");
        if (!ampleRead)
            continue;

        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;
        t.expect(exactCap > textLabel.size() && fullReadSucceeds(exactCap),
                 "MLEADER nested-text callback is admitted at the measured exact retained-byte peak");
        if (exactCap == 0u)
            continue;

        dxfRW codec(filename.c_str());
        Capture capture;
        codec.setDxfReadRetainedByteBudget(exactCap - 1u);
        const bool refused = !codec.read(&capture, false);
        const bool noEntityCallbacks = capture.events.empty()
            && capture.nestedTextValues.empty()
            && capture.lineHandles.empty();
        const bool resourceDiagnostic = codec.getLastDiagnostic().cause
                == DRW::OperationCause::ResourceLimit
            && codec.getLastDiagnostic().code == "dxf-retained-byte-budget";

        codec.setDxfReadRetainedByteBudget(exactCap);
        const bool retried = codec.read(&capture, false);
        t.expect(refused && noEntityCallbacks,
                 "one-byte-under MLEADER text budget refuses before MLEADER or following LINE callbacks");
        t.expect(resourceDiagnostic,
                 "MLEADER callback refusal reports retained-byte ResourceLimit");
        t.expect(retried && callbacksMatch(capture),
                 "same-facade exact-budget retry publishes nested-text MLEADER then the following LINE with expected values");
        }
    }
}
}
