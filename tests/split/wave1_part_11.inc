#line 22178 "tests/wave1_tests.cpp"
namespace {
void testHatchGradientStopColorProfiles(TestContext& t) {
    // Keep the per-stop ACI/RGB grammar separate from MPOLYGON's top-level
    // group 63. The raw tag sequence is checked before semantic parsing so a
    // parser/writer pair cannot agree on the wrong stop association.
    DRW_Hatch perStopColors;
    perStopColors.isGradient = 1;
    perStopColors.gradName = "LINEAR";
    perStopColors.gradColors = {{0.0, -1, 255}, {1.0, 0x00A600, 0}};
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = binary;
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);
        const bool written = writer.writeHatch(&perStopColors)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        const std::array<std::string, 4> expectedStopTags {{
            "463:0x0p+0", "63:255", "463:0x1p+0", "421:42496"}};
        const auto sequence = std::search(tags.cbegin(), tags.cend(),
            expectedStopTags.cbegin(), expectedStopTags.cend());
        t.expect(written && ended && sequence != tags.cend(),
                 "ASCII/binary HATCH keeps per-stop ACI 63 and truecolor 421 scoped and ordered");

        std::stringstream input(output.str());
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        class TestableHatch final : public DRW_Hatch {
        public:
            using DRW_Hatch::parseCode;
        } parsed;
        int code = 0;
        bool parseOk = true;
        bool foundEnd = false;
        while (reader->readRec(&code)) {
            if (code == 0 && reader->getString() == "WIRE_END") {
                foundEnd = true;
                break;
            }
            if (code == 0 && reader->getString() == "HATCH")
                continue;
            parseOk = parsed.parseCode(code, reader) && parseOk;
        }
        t.expect(parseOk && foundEnd && parsed.gradColors.size() == 2u
                     && parsed.gradColors[0].value == 0.0
                     && parsed.gradColors[0].aciColor == 255
                     && parsed.gradColors[0].rgb == -1
                     && parsed.gradColors[1].value == 1.0
                     && parsed.gradColors[1].aciColor == 0
                     && parsed.gradColors[1].rgb == 0x00A600,
                 "ASCII/binary HATCH parser associates group 63/421 values with their gradient stops");
    }

    DRW_Hatch byLayerByBlockColors;
    byLayerByBlockColors.isGradient = 1;
    byLayerByBlockColors.gradName = "LINEAR";
    byLayerByBlockColors.gradColors = {
        {0.0, -1, 256, 0xC0u}, {1.0, -1, 0, 0xC1u}};
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = binary;
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);
        const bool written = writer.writeHatch(&byLayerByBlockColors)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        const std::array<std::string, 4> expectedStopTags {{
            "463:0x0p+0", "63:256", "463:0x1p+0", "63:0"}};
        const auto sequence = std::search(tags.cbegin(), tags.cend(),
            expectedStopTags.cbegin(), expectedStopTags.cend());
        t.expect(written && ended && sequence != tags.cend(),
                 "ASCII/binary HATCH preserves gradient ByLayer/ByBlock as ACI 256/0");

        std::stringstream input(output.str());
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        class TestableHatch final : public DRW_Hatch {
        public:
            using DRW_Hatch::parseCode;
        } parsed;
        int code = 0;
        bool parseOk = true;
        bool foundEnd = false;
        while (reader->readRec(&code)) {
            if (code == 0 && reader->getString() == "WIRE_END") {
                foundEnd = true;
                break;
            }
            if (code == 0 && reader->getString() == "HATCH")
                continue;
            parseOk = parsed.parseCode(code, reader) && parseOk;
        }
        t.expect(parseOk && foundEnd && parsed.gradColors.size() == 2u
                     && parsed.gradColors[0].aciColor == 256
                     && parsed.gradColors[0].colorMethod == 0xC0u
                     && parsed.gradColors[1].aciColor == 0
                     && parsed.gradColors[1].colorMethod == 0xC1u,
                 "ASCII/binary HATCH parser retains gradient ByLayer/ByBlock methods");
    }

    DRW_MPolygon byLayerByBlockMPolygon;
    byLayerByBlockMPolygon.dxfVersion = 1;
    byLayerByBlockMPolygon.name = "SOLID";
    byLayerByBlockMPolygon.solid = 1;
    byLayerByBlockMPolygon.fillColorAci = 4;
    byLayerByBlockMPolygon.xDirX = 1.0;
    byLayerByBlockMPolygon.xDirY = 0.0;
    byLayerByBlockMPolygon.isGradient = 1;
    byLayerByBlockMPolygon.gradName = "LINEAR";
    byLayerByBlockMPolygon.gradColors = {
        {0.0, -1, 256, 0xC0u}, {1.0, -1, 0, 0xC1u}};
    auto mpolygonLoop = std::make_shared<DRW_HatchLoop>(2);
    auto mpolygonBoundary = std::make_shared<DRW_LWPolyline>();
    mpolygonBoundary->flags = 1;
    mpolygonBoundary->addVertex(DRW_Vertex2D(0.0, 0.0, 0.0));
    mpolygonBoundary->addVertex(DRW_Vertex2D(1.0, 0.0, 0.0));
    mpolygonBoundary->addVertex(DRW_Vertex2D(1.0, 1.0, 0.0));
    mpolygonBoundary->addVertex(DRW_Vertex2D(0.0, 1.0, 0.0));
    mpolygonLoop->objlist.push_back(mpolygonBoundary);
    mpolygonLoop->update();
    byLayerByBlockMPolygon.appendLoop(mpolygonLoop);
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = binary;
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);
        const bool written = writer.writeMPolygon(&byLayerByBlockMPolygon)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        const std::array<std::string, 4> expectedStopTags {{
            "463:0x0p+0", "63:256", "463:0x1p+0", "63:0"}};
        const auto sequence = std::search(tags.cbegin(), tags.cend(),
            expectedStopTags.cbegin(), expectedStopTags.cend());
        t.expect(written && ended && sequence != tags.cend(),
                 "ASCII/binary MPOLYGON preserves gradient ByLayer/ByBlock values");

        std::stringstream input(output.str());
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        class TestableMPolygon final : public DRW_MPolygon {
        public:
            using DRW_MPolygon::parseCode;
            using DRW_MPolygon::validateDxf;
        } parsed;
        int code = 0;
        bool parseOk = true;
        bool foundEnd = false;
        while (reader->readRec(&code)) {
            if (code == 0 && reader->getString() == "WIRE_END") {
                foundEnd = true;
                break;
            }
            if (code == 0 && reader->getString() == "MPOLYGON")
                continue;
            parseOk = parsed.parseCode(code, reader) && parseOk;
        }
        t.expect(parseOk && foundEnd && parsed.validateDxf()
                     && parsed.fillColorAci == 4
                     && parsed.gradColors.size() == 2u
                     && parsed.gradColors[0].aciColor == 256
                     && parsed.gradColors[0].colorMethod == 0xC0u
                     && parsed.gradColors[1].aciColor == 0
                     && parsed.gradColors[1].colorMethod == 0xC1u,
                 "ASCII/binary MPOLYGON parser preserves fill and gradient color methods");
    }

}

void testHatchValidationGuardsInactiveGradientStops(TestContext& t) {
    dxfRW owner("");
    owner.version = DRW::AC1027;
    DRW_Hatch hatch;
    hatch.name = "SOLID";
    hatch.gradName = "\x01stale-gradient";
    DRW_Hatch::GradientStop inactiveStop;
    inactiveStop.value = 0.5;
    inactiveStop.rgb = 0x112233;
    inactiveStop.colorMethod = 0xC2u;
    hatch.gradColors.push_back(inactiveStop);
    const DRW_Hatch hatchWithInactiveStops = hatch;
    t.expect(!owner.validateHatchPayload(&hatch),
             "solid HATCH refuses inactive color stops with no DXF representation");
    hatch.gradColors.clear();
    t.expect(owner.validateHatchPayload(&hatch),
             "solid HATCH admits representable inactive companion metadata");

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = binary;
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);
        DRW_Hatch attempt = hatchWithInactiveStops;
        t.expect(!writer.writeHatch(&attempt) && output.str().empty(),
                 "ASCII/Binary HATCH refuses solid fill with color stops atomically");
        attempt.gradColors.clear();
        const bool retried = writer.writeHatch(&attempt)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        (void)numericWireProjection(output.str(), binary, ended);
        t.expect(retried && ended,
                 "ASCII/Binary HATCH retries after clearing unrepresentable stops");

        DRW_MPolygon invalidPolygon;
        invalidPolygon.gradColors.push_back(inactiveStop);
        std::ostringstream polygonOutput;
        dxfRW polygonWriter("");
        polygonWriter.version = DRW::AC1027;
        polygonWriter.binFile = binary;
        if (binary)
            polygonWriter.writer = std::make_unique<dxfWriterBinary>(
                &polygonOutput);
        else
            polygonWriter.writer = std::make_unique<dxfWriterAscii>(
                &polygonOutput);
        t.expect(!polygonWriter.writeMPolygon(&invalidPolygon)
                     && polygonOutput.str().empty(),
                 "ASCII/Binary MPOLYGON refuses solid fill with color stops atomically");
        invalidPolygon.gradColors.clear();
        const bool polygonRetried = polygonWriter.writeMPolygon(&invalidPolygon)
            && polygonWriter.writer->writeString(0, "WIRE_END");
        bool polygonEnded = false;
        (void)numericWireProjection(polygonOutput.str(), binary, polygonEnded);
        t.expect(polygonRetried && polygonEnded,
                 "ASCII/Binary MPOLYGON retries after clearing unrepresentable stops");
    }

    hatch.isGradient = 1;
    t.expect(!owner.validateHatchPayload(&hatch),
             "active gradient still validates gradient carriers");

    DRW_Hatch mappedGradient;
    mappedGradient.isGradient = 1;
    mappedGradient.gradName = "LINEAR";
    DRW_Hatch::GradientStop firstStop;
    firstStop.value = 0.0;
    firstStop.rgb = 0x112233;
    DRW_Hatch::GradientStop secondStop;
    secondStop.value = 1.0;
    secondStop.rgb = 0x445566;
    mappedGradient.gradColors = {firstStop, secondStop};
    t.expect(owner.validateHatchPayload(&mappedGradient),
             "DXF gradient with supported color fields remains writable");
    mappedGradient.gradColors.front().colorName = "gradient-entry";
    mappedGradient.gradColors.front().colorBookName = "gradient-book";

    for (const bool binary : {false, true}) {
        std::ostringstream legacyHatchOutput;
        dxfRW legacyHatchWriter("");
        legacyHatchWriter.version = DRW::AC1015;
        legacyHatchWriter.binFile = binary;
        if (binary)
            legacyHatchWriter.writer =
                std::make_unique<dxfWriterBinary>(&legacyHatchOutput);
        else
            legacyHatchWriter.writer =
                std::make_unique<dxfWriterAscii>(&legacyHatchOutput);
        t.expect(!legacyHatchWriter.writeHatch(&mappedGradient)
                     && legacyHatchOutput.str().empty(),
                 "ASCII/binary R2000 HATCH rejects R2004+ gradient transactionally");

        DRW_MPolygon legacyGradient;
        legacyGradient.isGradient = 1;
        legacyGradient.gradName = "LINEAR";
        legacyGradient.gradColors = mappedGradient.gradColors;
        std::ostringstream legacyMPolygonOutput;
        dxfRW legacyMPolygonWriter("");
        legacyMPolygonWriter.version = DRW::AC1015;
        legacyMPolygonWriter.binFile = binary;
        if (binary)
            legacyMPolygonWriter.writer =
                std::make_unique<dxfWriterBinary>(&legacyMPolygonOutput);
        else
            legacyMPolygonWriter.writer =
                std::make_unique<dxfWriterAscii>(&legacyMPolygonOutput);
        t.expect(!legacyMPolygonWriter.writeMPolygon(&legacyGradient)
                     && legacyMPolygonOutput.str().empty(),
                 "ASCII/binary R2000 MPOLYGON rejects R2004+ gradient transactionally");

        std::ostringstream hatchOutput;
        dxfRW hatchWriter("");
        hatchWriter.version = DRW::AC1018;
        hatchWriter.binFile = binary;
        if (binary)
            hatchWriter.writer = std::make_unique<dxfWriterBinary>(&hatchOutput);
        else
            hatchWriter.writer = std::make_unique<dxfWriterAscii>(&hatchOutput);
        const bool hatchWritten = hatchWriter.writeHatch(&mappedGradient)
            && hatchWriter.writer->writeString(0, "WIRE_END");
        bool hatchEnded = false;
        const auto hatchTags = numericWireProjection(
            hatchOutput.str(), binary, hatchEnded);
        t.expect(hatchWritten && hatchEnded
                     && std::find(hatchTags.begin(), hatchTags.end(),
                                  "432:gradient-entry") != hatchTags.end()
                     && std::find(hatchTags.begin(), hatchTags.end(),
                                  "433:gradient-book") != hatchTags.end()
                     && std::none_of(hatchTags.begin(), hatchTags.end(),
                                     [](const std::string& tag) {
                                         return tag.rfind("431:", 0) == 0;
                                     }),
                 "ASCII/binary HATCH writes string color names without group-431 integer");

        DRW_Hatch unsupportedMethod = mappedGradient;
        unsupportedMethod.gradColors.back().colorMethod = 7;
        std::ostringstream rejectedOutput;
        dxfRW rejectingWriter("");
        rejectingWriter.version = DRW::AC1027;
        rejectingWriter.binFile = binary;
        if (binary)
            rejectingWriter.writer =
                std::make_unique<dxfWriterBinary>(&rejectedOutput);
        else
            rejectingWriter.writer =
                std::make_unique<dxfWriterAscii>(&rejectedOutput);
        t.expect(!rejectingWriter.writeHatch(&unsupportedMethod)
                     && rejectedOutput.str().empty(),
                 "ASCII/binary HATCH rejects unmapped DWG color method transactionally");

        DRW_MPolygon unsupportedMPolygon;
        unsupportedMPolygon.isGradient = 1;
        unsupportedMPolygon.gradName = "LINEAR";
        unsupportedMPolygon.gradColors = unsupportedMethod.gradColors;
        std::ostringstream rejectedMPolygonOutput;
        dxfRW rejectingMPolygonWriter("");
        rejectingMPolygonWriter.version = DRW::AC1027;
        rejectingMPolygonWriter.binFile = binary;
        if (binary)
            rejectingMPolygonWriter.writer =
                std::make_unique<dxfWriterBinary>(&rejectedMPolygonOutput);
        else
            rejectingMPolygonWriter.writer =
                std::make_unique<dxfWriterAscii>(&rejectedMPolygonOutput);
        t.expect(!rejectingMPolygonWriter.writeMPolygon(&unsupportedMPolygon)
                     && rejectedMPolygonOutput.str().empty(),
                 "ASCII/binary MPOLYGON shares unmapped-method refusal");

        std::ostringstream encoded;
        if (binary) {
            dxfWriterBinary output(&encoded);
            t.expect(output.writeDouble(463, 0.25)
                         && output.writeUtf8String(431, "7")
                         && output.writeUtf8String(432, "gradient-entry"),
                     "binary gradient string control is encoded");
        } else {
            dxfWriterAscii output(&encoded);
            t.expect(output.writeDouble(463, 0.25)
                         && output.writeUtf8String(431, "7")
                         && output.writeUtf8String(432, "gradient-entry"),
                     "ASCII gradient string control is encoded");
        }
        std::stringstream input(encoded.str());
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        class TestableHatch final : public DRW_Hatch {
        public:
            using DRW_Hatch::parseCode;
            using DRW_Hatch::validateDxf;
        };
        TestableHatch parsed;
        int code = 0;
        while (reader->readRec(&code)) {
            if (code == 431)
                t.expect(reader->type == dxfReader::STRING,
                         "DXF gradient group 431 is read as a string");
            t.expect(parsed.parseCode(code, reader),
                     "DXF gradient string fields parse without type mismatch");
        }
        t.expect(parsed.gradColors.size() == 1
                     && parsed.gradColors.front().value == 0.25
                     && parsed.gradColors.front().colorMethod == 0
                     && parsed.gradColors.front().colorName == "gradient-entry",
                 "unmapped group 431 is ignored without corrupting later gradient fields");
    }

    testHatchGradientStopColorProfiles(t);

    DRW_Hatch invalidElevation;
    invalidElevation.basePoint = DRW_Coord{1.0, 0.0, 7.0};
    t.expect(!owner.validateHatchPayload(&invalidElevation),
             "HATCH writer rejects nonzero OCS elevation X instead of dropping it");
    invalidElevation.basePoint = DRW_Coord{0.0, 1.0, 7.0};
    t.expect(!owner.validateHatchPayload(&invalidElevation),
             "HATCH writer rejects nonzero OCS elevation Y instead of dropping it");
    invalidElevation.basePoint = DRW_Coord{0.0, 0.0, 7.0};
    invalidElevation.extPoint = DRW_Coord{0.0, 0.0, 0.0};
    t.expect(!owner.validateHatchPayload(&invalidElevation),
             "HATCH writer rejects zero extrusion direction without an OCS frame");
    DRW_MPolygon invalidMPolygon;
    invalidMPolygon.extPoint = DRW_Coord{0.0, 0.0, 0.0};
    t.expect(!owner.validateHatchPayload(&invalidMPolygon),
             "MPOLYGON writer shares HATCH zero-extrusion validation");

    const auto configureBoundary = [](auto& entity, std::uint32_t handle) {
        auto loop = std::make_shared<DRW_HatchLoop>(2);
        loop->objlist.push_back(std::make_shared<DRW_LWPolyline>());
        loop->m_boundaryHandles.push_back(handle);
        entity.looplist.push_back(std::move(loop));
    };
    using BoundaryWriter = std::function<bool(dxfRW&, std::uint32_t)>;
    const std::vector<std::pair<const char*, BoundaryWriter>> writers{
        {"HATCH", [&configureBoundary](dxfRW& writer, std::uint32_t handle) {
             DRW_Hatch entity;
             configureBoundary(entity, handle);
             return writer.writeHatch(&entity);
         }},
        {"MPOLYGON", [&configureBoundary](dxfRW& writer,
                                           std::uint32_t handle) {
             DRW_MPolygon entity;
             configureBoundary(entity, handle);
             return writer.writeMPolygon(&entity);
         }}};
    const std::uint32_t sourceBoundary = 0x6F0u;
    const std::uint32_t outputBoundary = 0x6F1u;
    for (const bool binary : {false, true}) {
        for (const auto& item : writers) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1027;
            writer.binFile = binary;
            writer.setHandleRemap({{sourceBoundary, outputBoundary}});
            if (binary)
                writer.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                writer.writer = std::make_unique<dxfWriterAscii>(&output);
            const bool written = item.second(writer, sourceBoundary)
                && writer.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(output.str(), binary, ended);
            const std::string expected = "330:6F1";
            t.expect(written && ended
                         && std::find(tags.begin(), tags.end(), expected)
                                != tags.end(),
                     (std::string("ASCII/Binary ") + item.first
                         + " boundary pointer uses its remapped output ID")
                         .c_str());

            for (const std::uint32_t mapped : {
                     0u, static_cast<std::uint32_t>(DRW::NoHandle)}) {
                std::ostringstream rejectedOutput;
                dxfRW rejectedWriter("");
                rejectedWriter.version = DRW::AC1027;
                rejectedWriter.binFile = binary;
                rejectedWriter.setHandleRemap({{sourceBoundary, mapped}});
                if (binary)
                    rejectedWriter.writer =
                        std::make_unique<dxfWriterBinary>(&rejectedOutput);
                else
                    rejectedWriter.writer =
                        std::make_unique<dxfWriterAscii>(&rejectedOutput);
                t.expect(!item.second(rejectedWriter, sourceBoundary)
                             && rejectedOutput.str().empty(),
                         (std::string("ASCII/Binary ") + item.first
                             + " rejects invalid boundary remap atomically")
                             .c_str());
            }

            std::ostringstream invalidSourceOutput;
            dxfRW invalidSourceWriter("");
            invalidSourceWriter.version = DRW::AC1027;
            invalidSourceWriter.binFile = binary;
            if (binary)
                invalidSourceWriter.writer =
                    std::make_unique<dxfWriterBinary>(&invalidSourceOutput);
            else
                invalidSourceWriter.writer =
                    std::make_unique<dxfWriterAscii>(&invalidSourceOutput);
            t.expect(!item.second(invalidSourceWriter, DRW::NoHandle)
                         && invalidSourceOutput.str().empty(),
                     (std::string("ASCII/Binary ") + item.first
                         + " rejects NoHandle boundary source atomically")
                         .c_str());
        }
    }
}

void testHatchGradientDxfGrammar(TestContext& t) {
    enum class Kind { Integer, Double, String };
    struct Tag {
        int code;
        Kind kind;
        int integer;
        double real;
        std::string text;
    };
    const auto i = [](int code, int value) {
        return Tag{code, Kind::Integer, value, 0.0, std::string{}};
    };
    const auto d = [](int code, double value) {
        return Tag{code, Kind::Double, 0, value, std::string{}};
    };
    const auto s = [](int code, const std::string& value) {
        return Tag{code, Kind::String, 0, 0.0, value};
    };
    const auto twoColorGradient = [&]() {
        return std::vector<Tag>{
            i(450, 1), i(451, 0), i(452, 0), i(453, 2),
            d(460, 0.25), d(461, 0.5), d(462, 1.5),
            d(463, 0.0), i(421, 0x112233),
            d(463, 1.0), i(421, 0x445566), s(470, "LINEAR")};
    };
    const auto appendSentinel = [&s](std::vector<Tag>& tags) {
        tags.push_back(s(0, "EOF"));
    };
    const auto parse = [&](const std::vector<Tag>& tags, bool binary,
                           std::string* parsedGradientName = nullptr) {
        std::ostringstream encoded;
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&encoded))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&encoded));
        for (const Tag& tag : tags) {
            bool written = false;
            switch (tag.kind) {
            case Kind::Integer:
                written = writer->writeInt32(tag.code, tag.integer);
                break;
            case Kind::Double:
                written = writer->writeDouble(tag.code, tag.real);
                break;
            case Kind::String:
                written = writer->writeUtf8String(tag.code, tag.text);
                break;
            }
            if (!written)
                return false;
        }
        std::stringstream input(encoded.str());
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        class TestableHatch final : public DRW_Hatch {
        public:
            using DRW_Hatch::parseCode;
            using DRW_Hatch::validateDxf;
        };
        TestableHatch hatch;
        bool sawSentinel = false;
        int code = 0;
        while (reader->readRec(&code)) {
            if (code == 0) {
                sawSentinel = reader->getString() == "EOF";
                continue;
            }
            if (!hatch.parseCode(code, reader))
                return false;
        }
        const bool valid = sawSentinel && hatch.validateDxf();
        if (valid && parsedGradientName != nullptr)
            *parsedGradientName = hatch.gradName;
        return valid;
    };

    dxfRW writerOwner("");
    writerOwner.version = DRW::AC1027;
    DRW_Hatch apiTwoColor;
    apiTwoColor.isGradient = 1;
    apiTwoColor.gradName = "LINEAR";
    apiTwoColor.gradColors = {
        DRW_Hatch::GradientStop{0.0, 0x112233, 0, 0, "", ""},
        DRW_Hatch::GradientStop{1.0, 0x445566, 0, 0, "", ""}};
    t.expect(writerOwner.validateHatchPayload(&apiTwoColor),
             "API HATCH accepts the documented two-color gradient grammar");
    DRW_Hatch apiSingleColor = apiTwoColor;
    apiSingleColor.singleColor = 1;
    apiSingleColor.gradTint = 0.5;
    t.expect(writerOwner.validateHatchPayload(&apiSingleColor),
             "API HATCH accepts single-color gradient tint in range");
    apiSingleColor.gradTint = 1.01;
    t.expect(!writerOwner.validateHatchPayload(&apiSingleColor),
             "API HATCH rejects out-of-range active single-color tint");
    apiSingleColor = apiTwoColor;
    apiSingleColor.gradColors.pop_back();
    t.expect(!writerOwner.validateHatchPayload(&apiSingleColor),
             "API HATCH rejects a gradient with fewer than two color stops");

    const std::vector<Tag> solidBlock{
        i(450, 0), i(451, 99), i(452, 77), i(453, 0),
        d(460, -5.0), d(461, 4.0), d(462, 3.0), s(470, "ignored-solid")};
    for (const bool binary : {false, true}) {
        std::vector<Tag> validTwoColor = twoColorGradient();
        appendSentinel(validTwoColor);
        t.expect(parse(validTwoColor, binary),
                 "ASCII/binary HATCH accepts complete two-color gradient block");

        std::vector<Tag> validSingleColor = twoColorGradient();
        for (Tag& tag : validSingleColor) {
            if (tag.code == 452)
                tag.integer = 1;
            else if (tag.code == 462)
                tag.real = 0.5;
        }
        appendSentinel(validSingleColor);
        t.expect(parse(validSingleColor, binary),
                 "ASCII/binary HATCH accepts complete single-color tint block");

        std::vector<Tag> validSolid = solidBlock;
        appendSentinel(validSolid);
        t.expect(parse(validSolid, binary),
                 "ASCII/binary solid HATCH ignores present gradient companion values");

        for (const int orphanCode : {451, 452, 453, 460, 461, 462, 463, 470}) {
            std::vector<Tag> orphan;
            switch (orphanCode) {
            case 460: case 461: case 462: case 463:
                orphan.push_back(d(orphanCode, 0.0));
                break;
            case 470:
                orphan.push_back(s(orphanCode, "LINEAR"));
                break;
            default:
                orphan.push_back(i(orphanCode, 0));
                break;
            }
            appendSentinel(orphan);
            t.expect(!parse(orphan, binary),
                     "ASCII/binary HATCH rejects orphan gradient companion");
        }

        for (const int missingCode : {451, 452, 453, 460, 461, 462, 470}) {
            std::vector<Tag> missing = twoColorGradient();
            const auto found = std::find_if(missing.begin(), missing.end(),
                [missingCode](const Tag& tag) {
                    return tag.code == missingCode;
                });
            if (found != missing.end())
                missing.erase(found);
            appendSentinel(missing);
            t.expect(!parse(missing, binary),
                     "ASCII/binary HATCH rejects missing mandatory gradient companion");
        }

        for (const int duplicateCode : {450, 451, 452, 453, 460, 461, 462}) {
            std::vector<Tag> duplicate = twoColorGradient();
            const auto found = std::find_if(duplicate.begin(), duplicate.end(),
                [duplicateCode](const Tag& tag) {
                    return tag.code == duplicateCode;
                });
            if (found != duplicate.end())
                duplicate.push_back(*found);
            appendSentinel(duplicate);
            t.expect(!parse(duplicate, binary),
                     "ASCII/binary HATCH rejects duplicate singleton gradient group");
        }

        std::vector<Tag> repeatedGradientName = twoColorGradient();
        repeatedGradientName.push_back(s(470, "LINEAR-OVERRIDE"));
        appendSentinel(repeatedGradientName);
        std::string parsedGradientName;
        t.expect(parse(repeatedGradientName, binary, &parsedGradientName)
                     && parsedGradientName == "LINEAR-OVERRIDE",
                 "ASCII/binary HATCH keeps last-value-wins for repeated gradient name");

        for (const int invalidCount : {0, 1, 3}) {
            std::vector<Tag> wrongCount = twoColorGradient();
            wrongCount.erase(std::remove_if(wrongCount.begin(), wrongCount.end(),
                [](const Tag& tag) { return tag.code == 463 || tag.code == 421; }),
                wrongCount.end());
            for (Tag& tag : wrongCount) {
                if (tag.code == 453)
                    tag.integer = invalidCount;
            }
            for (int stop = 0; stop < invalidCount; ++stop) {
                wrongCount.push_back(d(463, invalidCount == 1
                    ? 0.0 : static_cast<double>(stop)
                        / static_cast<double>(invalidCount - 1)));
                wrongCount.push_back(i(421, 0x112233 + stop));
            }
            appendSentinel(wrongCount);
            t.expect(!parse(wrongCount, binary),
                     "ASCII/binary HATCH rejects gradient stop counts other than two");
        }

        std::vector<Tag> reversedStops = twoColorGradient();
        for (Tag& tag : reversedStops) {
            if (tag.code == 463 && tag.real == 0.0)
                tag.real = 1.0;
            else if (tag.code == 463 && tag.real == 1.0)
                tag.real = 0.0;
        }
        appendSentinel(reversedStops);
        t.expect(!parse(reversedStops, binary),
                 "ASCII/binary HATCH requires ordered gradient endpoint roles");

        for (const double tint : {-0.01, 1.01}) {
            std::vector<Tag> invalidTint = twoColorGradient();
            for (Tag& tag : invalidTint) {
                if (tag.code == 452)
                    tag.integer = 1;
                else if (tag.code == 462)
                    tag.real = tint;
            }
            appendSentinel(invalidTint);
            t.expect(!parse(invalidTint, binary),
                     "ASCII/binary HATCH bounds tint only for single-color mode");
        }

        std::vector<Tag> invalidMode = twoColorGradient();
        for (Tag& tag : invalidMode) {
            if (tag.code == 452)
                tag.integer = 2;
        }
        appendSentinel(invalidMode);
        t.expect(!parse(invalidMode, binary),
                 "ASCII/binary HATCH rejects undefined gradient color mode");
    }
}

void testFixedSpaceBlockClassification(TestContext& t) {
    dx_ifaceBlock model;
    model.name = "*Model_Space";
    dx_ifaceBlock paper;
    paper.name = "*Paper_Space";
    dx_ifaceBlock custom;
    custom.name = "CUSTOM_BLOCK";
    t.expect(dx_iface::isFixedSpaceBlock(&model)
                 && dx_iface::isFixedSpaceBlock(&paper)
                 && !dx_iface::isFixedSpaceBlock(&custom)
                 && !dx_iface::isFixedSpaceBlock(nullptr),
             "adapter classifies only canonical fixed-space blocks");
}

struct R2007FooterVector {
    std::vector<std::uint8_t> bytes;
    std::uint64_t endBit {0};
};

R2007FooterVector r2007StringFooter(std::size_t stringSize,
                                    bool extendedSize) {
    dwgBufferW writer;
    std::vector<std::uint8_t> strings(stringSize, 0);
    for (std::size_t i = 0; i < stringSize; ++i)
        strings[i] = static_cast<std::uint8_t>(0x40u + (i & 0x3Fu));
    writer.putBytes(strings.data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        writer.putBit(0);
    const std::uint64_t stringBitSize =
        static_cast<std::uint64_t>(stringSize) * 8u + 7u;
    if (extendedSize) {
        const std::uint16_t high = static_cast<std::uint16_t>(stringBitSize >> 15u);
        writer.putRawShort16(high);
    }
    writer.putRawShort16(static_cast<std::uint16_t>(
        (stringBitSize & 0x7FFFu) | (extendedSize ? 0x8000u : 0u)));
    writer.putBit(1);
    return {writer.data(), writer.bitCount()};
}

void testR2007StringFooterBounds(TestContext& t) {
    const auto ordinary = r2007StringFooter(7u, false);
    dwgBuffer ordinaryBuffer(const_cast<std::uint8_t*>(ordinary.bytes.data()),
                             ordinary.bytes.size());
    std::uint64_t startBit = 0;
    std::uint64_t endBit = 0;
    const bool ordinaryOk = ordinaryBuffer.getR2007StringStreamBounds(
        ordinary.endBit, startBit, endBit);
    t.expect(ordinaryOk
                 && startBit == 0u && endBit == 7u * 8u + 7u,
             "R2007 string footer ordinary bounds");

    const auto extended = r2007StringFooter(32768u, true);
    dwgBuffer extendedBuffer(const_cast<std::uint8_t*>(extended.bytes.data()),
                             extended.bytes.size());
    const bool extendedOk = extendedBuffer.getR2007StringStreamBounds(
        extended.endBit, startBit, endBit);
    t.expect(extendedOk
                 && startBit == 0u && endBit == 32768u * 8u + 7u,
             "R2007 string footer high-bit bounds");
    t.expect(extendedBuffer.seekR2007StringStream(extended.endBit)
                 && extendedBuffer.getPosition() == 0u
                 && extendedBuffer.getBitPos() == 0u
                 && extendedBuffer.getRawChar8() == 0x40u,
             "R2007 string footer seeks to stream start");

    dwgBufferW absentWriter;
    for (int bit = 0; bit < 7; ++bit)
        absentWriter.putBit(0);
    absentWriter.putRawShort16(0);
    absentWriter.putBit(0);
    const R2007FooterVector absent{absentWriter.data(), absentWriter.bitCount()};
    dwgBuffer absentBuffer(const_cast<std::uint8_t*>(absent.bytes.data()),
                           absent.bytes.size());
    const bool absentOk = absentBuffer.getR2007StringStreamBounds(
        absent.endBit, startBit, endBit);
    t.expect(absentOk
                 && startBit == absent.endBit && endBit == absent.endBit,
             "R2007 string footer absent stream");

    const auto truncated = std::vector<std::uint8_t>{0x80u, 0x80u};
    dwgBuffer truncatedBuffer(const_cast<std::uint8_t*>(truncated.data()),
                              truncated.size());
    t.expect(!truncatedBuffer.getR2007StringStreamBounds(
                  16u, startBit, endBit),
             "R2007 string footer rejects truncated extension");
}

void testDecompressor(TestContext& t) {
    constexpr std::uint32_t literalCount = 0x8000u;
    std::vector<std::uint8_t> compressed = literalRunHeader(literalCount);
    for (std::uint32_t i = 0; i < literalCount; ++i)
        compressed.push_back(static_cast<std::uint8_t>(i & 0xFFu));
    compressed.push_back(0x18);
    compressed.push_back(0x05);
    compressed.push_back(0x00);
    compressed.push_back(0x00);
    compressed.push_back(0x11);
    std::vector<std::uint8_t> output(0x8100, 0xCC);
    dwgCompressor compressor;
    t.expect(compressor.decompress18(compressed.data(), output.data(),
                                     compressed.size(), output.size()),
             "R2004 decompressor extended copy");
    t.expect(compressor.decompressedBytes() == literalCount + 14u,
             "R2004 decompressor output count");
    bool copied = true;
    for (std::uint32_t i = 0; i < 14; ++i)
        copied = copied && output[literalCount + i] == static_cast<std::uint8_t>(i);
    t.expect(copied, "R2004 decompressor back-reference bytes");

    // A literal's declared length must be present in the input, unless only
    // a prefix is requested by the caller's output window (ODA v5.4.1 4.7).
    const std::array<std::uint8_t, 4> missingFirst{{0x01u, 'A', 'B', 'C'}};
    const std::array<std::uint8_t, 5> completeFirst{{0x01u, 'A', 'B', 'C', 'D'}};
    const std::array<std::uint8_t, 6> terminatedFirst{{0x01u, 'A', 'B', 'C', 'D', 0x11u}};
    std::array<std::uint8_t, 8> literalOutput{};
    literalOutput.fill(0xccu);
    t.expect(!compressor.decompress18(missingFirst.data(), literalOutput.data(),
                                      missingFirst.size(), 4u)
                 && compressor.decompressedBytes() == 0u,
             "R2004 incomplete initial literal is rejected before zero fill");
    t.expect(compressor.decompress18(completeFirst.data(), literalOutput.data(),
                                     completeFirst.size(), literalOutput.size())
                 && compressor.decompressedBytes() == 4u
                 && std::equal(literalOutput.begin(), literalOutput.begin() + 4,
                               completeFirst.begin() + 1),
             "R2004 decoder retries successfully and accepts a complete implicit input end");
    t.expect(compressor.decompress18(terminatedFirst.data(), literalOutput.data(),
                                     terminatedFirst.size(), literalOutput.size())
                 && compressor.decompressedBytes() == 4u,
             "R2004 decoder accepts an explicit terminator after a literal run");
    const std::array<std::uint8_t, 3> prefix{{0x01u, 'A', 'B'}};
    t.expect(compressor.decompress18(prefix.data(), literalOutput.data(), prefix.size(), 2u)
                 && compressor.decompressedBytes() == 2u
                 && literalOutput[0] == 'A' && literalOutput[1] == 'B',
             "R2004 decoder accepts an output-bounded literal prefix");
    const std::array<std::uint8_t, 6> missingOffset{{0x01u, 'A', 'B', 'C', 'D', 0x40u}};
    t.expect(!compressor.decompress18(missingOffset.data(), literalOutput.data(),
                                      missingOffset.size(), literalOutput.size()),
             "R2004 incomplete backreference offset is rejected");
    const std::array<std::uint8_t, 7> terminalReference{{0x01u, 'A', 'B', 'C', 'D', 0x40u, 0x00u}};
    const std::array<std::uint8_t, 7> expectedReference{{'A', 'B', 'C', 'D', 'D', 'D', 'D'}};
    t.expect(compressor.decompress18(terminalReference.data(), literalOutput.data(),
                                     terminalReference.size(), expectedReference.size())
                 && compressor.decompressedBytes() == expectedReference.size()
                 && std::equal(expectedReference.begin(), expectedReference.end(),
                               literalOutput.begin()),
             "R2004 reference ending at offset bytes may fill the output window");
    t.expect(compressor.decompress18(terminalReference.data(), literalOutput.data(),
                                     terminalReference.size(), literalOutput.size())
                 && compressor.decompressedBytes() == expectedReference.size(),
             "R2004 reference ending at offset bytes may be an implicit input end");
    const std::array<std::uint8_t, 7> missingTrailing{{0x01u, 'A', 'B', 'C', 'D', 0x41u, 0x00u}};
    const std::array<std::uint8_t, 8> completeTrailing{{0x01u, 'A', 'B', 'C', 'D', 0x41u, 0x00u, 'E'}};
    t.expect(!compressor.decompress18(missingTrailing.data(), literalOutput.data(),
                                      missingTrailing.size(), literalOutput.size()),
             "R2004 incomplete post-backreference literal is rejected");
    const std::array<std::uint8_t, 8> expectedTrailing{{'A', 'B', 'C', 'D', 'D', 'D', 'D', 'E'}};
    t.expect(compressor.decompress18(completeTrailing.data(), literalOutput.data(),
                                     completeTrailing.size(), literalOutput.size())
                 && compressor.decompressedBytes() == literalOutput.size()
                 && literalOutput == expectedTrailing,
             "R2004 post-backreference literal succeeds on retry");

    std::uint8_t oneByte = 0;
    t.expect(!compressor.decompress18(&oneByte, output.data(), 1, output.size()),
             "R2004 decompressor rejects short input");
    t.expect(!compressor.decompress18(nullptr, output.data(), 8, output.size()),
             "R2004 decompressor rejects null input");

    // The R2004 long-copy token stores its extended length in an unbounded
    // run of 0x00 continuation bytes. A 32-bit addition of the token's fixed
    // bias used to wrap this logically huge copy to 31 bytes, even though the
    // output window has room for the full clipped copy.
    constexpr std::uint32_t zeroLengthExtensions = 16843008u;
    constexpr std::uint32_t longCopyPrefixSize = 18u;
    std::vector<std::uint8_t> longCopy{0x0Fu}; // 15 + 3 literal bytes
    for (std::uint32_t i = 0; i < longCopyPrefixSize; ++i)
        longCopy.push_back(static_cast<std::uint8_t>('A' + (i % 3u)));
    longCopy.push_back(0x20u);
    longCopy.insert(longCopy.end(), zeroLengthExtensions, 0x00u);
    longCopy.push_back(0xFEu);
    longCopy.push_back(0x00u); // back-reference offset low bits
    longCopy.push_back(0x00u); // back-reference offset high bits
    longCopy.push_back(0x11u); // end marker, also terminates the next length probe
    std::array<std::uint8_t, 64> longCopyOutput{};
    dwgCompressor longCopyCompressor;
    const bool acceptedLongCopy = longCopyCompressor.decompress18(
        longCopy.data(), longCopyOutput.data(), longCopy.size(),
        longCopyOutput.size());
    t.expect(acceptedLongCopy,
             "R2004 extended copy token is structurally accepted");
    t.expect(longCopyCompressor.decompressedBytes() == longCopyOutput.size(),
             "R2004 extended copy length is clipped to the full output window");
    t.expect(std::equal(longCopyOutput.begin(),
                        longCopyOutput.begin() + longCopyPrefixSize,
                        longCopy.begin() + 1)
                 && std::all_of(longCopyOutput.begin() + longCopyPrefixSize,
                                longCopyOutput.end(),
                                [](std::uint8_t value) { return value == 'C'; }),
             "R2004 extended copy output preserves prefix and repeated byte");

    std::vector<std::uint8_t> longLiteral{0x00u};
    longLiteral.insert(longLiteral.end(), zeroLengthExtensions, 0x00u);
    longLiteral.push_back(0xFEu);
    std::array<std::uint8_t, 64> expectedLongLiteral{};
    for (std::size_t i = 0; i < expectedLongLiteral.size(); ++i)
        expectedLongLiteral[i] = static_cast<std::uint8_t>(i);
    expectedLongLiteral[16] = 0x11u;
    longLiteral.insert(longLiteral.end(), expectedLongLiteral.begin(),
                       expectedLongLiteral.end());
    std::array<std::uint8_t, 64> longLiteralOutput{};
    dwgCompressor longLiteralCompressor;
    const bool acceptedLongLiteral = longLiteralCompressor.decompress18(
        longLiteral.data(), longLiteralOutput.data(), longLiteral.size(),
        longLiteralOutput.size());
    t.expect(acceptedLongLiteral
                 && longLiteralCompressor.decompressedBytes()
                        == longLiteralOutput.size()
                 && longLiteralOutput == expectedLongLiteral,
             "R2004 extended literal length does not wrap before output-window clipping");

    const std::uint64_t onePastUInt32 =
        static_cast<std::uint64_t>(std::numeric_limits<std::uint32_t>::max())
        + 1u;
    const std::uint64_t oversized18Input =
        onePastUInt32 + compressed.size();
    std::fill(output.begin(), output.end(), 0xCCu);
    const bool acceptedOversized18Input = compressor.decompress18(
        compressed.data(), output.data(), oversized18Input, output.size());
    t.expect(!acceptedOversized18Input
                 && compressor.decompressedBytes() == 0u
                 && std::all_of(output.begin(), output.end(),
                                [](std::uint8_t value) { return value == 0xCCu; }),
             "R2004 decompressor rejects input sizes wider than its 32-bit cursor before writing output");

    std::fill(output.begin(), output.end(), 0xCCu);
    const std::uint64_t oversized18Output = onePastUInt32 + output.size();
    const bool acceptedOversized18Output = compressor.decompress18(
        compressed.data(), output.data(), compressed.size(),
        oversized18Output);
    t.expect(!acceptedOversized18Output
                 && compressor.decompressedBytes() == 0u
                 && std::all_of(output.begin(), output.end(),
                                [](std::uint8_t value) { return value == 0xCCu; }),
             "R2004 decompressor rejects output windows wider than its 32-bit cursor before writing output");
    t.expect(compressor.decompress18(compressed.data(), output.data(),
                                     compressed.size(), output.size())
                 && compressor.decompressedBytes() == literalCount + 14u,
             "R2004 decompressor accepts a valid retry after oversized-size refusal");

    const std::vector<std::uint8_t> compressed21{
        0x00u, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 0x87u, 0x00u};
    const std::array<std::uint8_t, 16> expected21{
        'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H',
        'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'};
    std::array<std::uint8_t, 16> output21{};
    t.expect(compressor.decompress21(compressed21.data(), output21.data(),
                                     compressed21.size(), output21.size())
                 && output21 == expected21,
             "R2007 decompressor accepts the bounded literal/back-reference control");

    output21.fill(0xCCu);
    const bool acceptedOversized21Input = compressor.decompress21(
        compressed21.data(), output21.data(),
        onePastUInt32 + compressed21.size(), output21.size());
    t.expect(!acceptedOversized21Input
                 && compressor.decompressedBytes() == 0u
                 && std::all_of(output21.begin(), output21.end(),
                                [](std::uint8_t value) { return value == 0xCCu; }),
             "R2007 decompressor rejects input sizes wider than its 32-bit cursor before writing output");

    output21.fill(0xCCu);
    const bool acceptedOversized21Output = compressor.decompress21(
        compressed21.data(), output21.data(), compressed21.size(),
        onePastUInt32 + output21.size());
    t.expect(!acceptedOversized21Output
                 && compressor.decompressedBytes() == 0u
                 && std::all_of(output21.begin(), output21.end(),
                                [](std::uint8_t value) { return value == 0xCCu; }),
             "R2007 decompressor rejects output windows wider than its 32-bit cursor before writing output");
    t.expect(compressor.decompress21(compressed21.data(), output21.data(),
                                     compressed21.size(), output21.size())
                 && output21 == expected21,
             "R2007 decompressor accepts a valid retry after oversized-size refusal");
}

void testTypedAppDataNumericWireKinds(TestContext& t) {
    const std::list<DRW_Variant> group{
        {102, std::string("{APP_NUMERIC")}, {70, 7}, {280, 2}, {290, 1},
        {90, 70001}, {160, std::int64_t(1099511627777LL)}, {40, 1.25},
        {1, std::string("AFTER")}, {102, std::string("}")}};
    const std::vector<std::string> expected{
        "102:{APP_NUMERIC", "70:7", "280:2", "290:1", "90:70001",
        "160:1099511627777", "40:0x1.4p+0", "1:AFTER", "102:}",
        "0:WIRE_END"};
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1032;
        owner.binFile = binary;
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);
        t.expect(owner.writeAppData({group})
                     && owner.writer->writeString(0, "WIRE_END"),
                 "typed application data numeric sentinel writes");
        bool ended = false;
        t.expect(numericWireProjection(output.str(), binary, ended) == expected
                     && ended,
                 "typed appData has complete ordered assigned-width tags");
    }

    // The existing I16 writer also accepts unsigned flag bit patterns. Test
    // their literal representations explicitly, not by normalizing every
    // signed semantic field in the general projection.
    for (const int value : {-32768, 32767, 32768, 65535}) {
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            if (binary)
                owner.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                owner.writer = std::make_unique<dxfWriterAscii>(&output);
            const std::list<DRW_Variant> flags{
                {102, std::string("{APP_FLAGS")}, {70, value},
                {1, std::string("AFTER_FLAGS")}, {102, std::string("}")}};
            t.expect(owner.writeAppData({flags})
                         && owner.writer->writeString(0, "WIRE_END"),
                     "application I16 flag bit pattern remains representable");
            const int wireValue = binary && value > 32767 ? value - 65536 : value;
            bool ended = false;
            const std::vector<std::string> literal{
                "102:{APP_FLAGS", "70:" + std::to_string(wireValue),
                "1:AFTER_FLAGS", "102:}", "0:WIRE_END"};
            t.expect(numericWireProjection(output.str(), binary, ended) == literal
                         && ended,
                     "I16 flag encoding retains signed/unsigned wire bits exactly");
        }
    }

    const std::vector<DRW_Variant> invalid{
        {70, -32769}, {70, 65536}, {280, 65536}, {290, -1}, {290, 2},
        {160, 7}, {90, std::int64_t(70001)}, {70, std::string("7")},
        {40, 7}, {70, 1.25}, {0, std::string("LINE")},
        {-1, std::string("outside")}, {1072, std::string("outside")}};
    for (const auto& value : invalid) {
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            if (binary)
                owner.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                owner.writer = std::make_unique<dxfWriterAscii>(&output);
            const std::list<DRW_Variant> bad{
                {102, std::string("{APP_BAD")}, value,
                {102, std::string("}")}};
            t.expect(!owner.writeAppData({group, bad}) && output.str().empty(),
                     "appData validates every kind/range before any group opener");
        }
    }
    for (const bool binary : {false, true}) {
        for (const bool legacy : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.setDxfCompatibilityProfile(legacy
                ? dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy
                : dxfRW::DxfCompatibilityProfile::StandaloneSafe);
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            if (binary)
                owner.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                owner.writer = std::make_unique<dxfWriterAscii>(&output);
            const int value = legacy ? 1 : 2;
            const int numericCode = legacy ? 260 : 270;
            const std::list<DRW_Variant> compatible{
                {102, std::string("{APP_PROFILE")}, {numericCode, value},
                {1, std::string("AFTER_PROFILE")}, {102, std::string("}")}};
            t.expect(owner.writeAppData({compatible})
                         && owner.writer->writeString(0, "WIRE_END"),
                     "typed appData retains explicit compatibility profile");
            bool ended = false;
            const std::vector<std::string> literal{
                "102:{APP_PROFILE", std::to_string(numericCode) + ":" + std::to_string(value),
                "1:AFTER_PROFILE", "102:}", "0:WIRE_END"};
            t.expect(numericWireProjection(output.str(), binary, ended,
                         legacy ? DxfClassifierProfile::LibreCadMasterLegacy
                                : DxfClassifierProfile::StandaloneSafe) == literal
                         && ended,
                     "profile-specific appData width preserves following tags");
        }
    }

    const std::list<DRW_Variant> unknownString{
        {102, std::string("{APP_UNKNOWN")},
        {482, std::string("opaque-extension-value")},
        {102, std::string("}")}};
    std::ostringstream asciiUnknownOutput;
    dxfRW asciiUnknownOwner("");
    asciiUnknownOwner.version = DRW::AC1032;
    asciiUnknownOwner.binFile = false;
    asciiUnknownOwner.writer =
        std::make_unique<dxfWriterAscii>(&asciiUnknownOutput);
    const bool asciiUnknownWritten =
        asciiUnknownOwner.writeAppData({unknownString})
        && asciiUnknownOwner.writer->writeString(0, "WIRE_END");
    const std::string expectedAsciiUnknown =
        "102\n{APP_UNKNOWN\n482\nopaque-extension-value\n102\n}\n"
        "  0\nWIRE_END\n";
    t.expect(asciiUnknownWritten
                 && asciiUnknownOutput.str() == expectedAsciiUnknown,
             "validated unknown ASCII appData string uses explicit raw replay and preserves the following record");

    std::ostringstream binaryUnknownOutput;
    dxfRW binaryUnknownOwner("");
    binaryUnknownOwner.version = DRW::AC1032;
    binaryUnknownOwner.binFile = true;
    binaryUnknownOwner.writer =
        std::make_unique<dxfWriterBinary>(&binaryUnknownOutput);
    t.expect(!binaryUnknownOwner.writeAppData({unknownString})
                 && binaryUnknownOutput.str().empty(),
             "unknown appData string remains refused for binary DXF before emission");
}

void testDynamicDimstyleNumericWireKinds(TestContext& t) {
    // Group 90 is DIMARCSYM, whose supported semantic values are 0..2.
    for (const int value : {0, 1, 2}) {
        expectTypedNumericWire(t, [value](dxfRW& writer) {
            DRW_Dimstyle style;
            style.name = "DYNAMIC_WIRE";
            style.dimtxsty.clear();
            style.add("WIRE90", 90, value);
            style.add("FOLLOWING_I16", 371, 25);
            style.add("FOLLOWING_BOOL", 295, 1);
            return writer.writeDimstyle(&style);
        }, {"90:" + std::to_string(value), "371:25", "295:1"},
           "dynamic DIMSTYLE I32 preserves values and following fields");
    }
    for (const int value : {std::numeric_limits<int>::min(), -32769,
                            65536, 70001, std::numeric_limits<int>::max()}) {
        expectTypedNumericRangeRejected(t, [value](dxfRW& writer) {
            DRW_Dimstyle style;
            style.add("WIRE90", 90, value);
            return writer.writeDimstyle(&style);
        });
    }
    for (const int value : {-32768, 32767}) {
        expectTypedNumericWire(t, [value](dxfRW& writer) {
            DRW_Dimstyle style;
            style.name = "DYNAMIC_I16";
            style.dimtxsty.clear();
            style.add("WIRE371", 371, value);
            return writer.writeDimstyle(&style);
        }, {"371:" + std::to_string(value)},
           "dynamic DIMSTYLE I16 retains the signed range");
    }
    for (const int value : {-32769, 65536}) {
        expectTypedNumericRangeRejected(t, [value](dxfRW& writer) {
            DRW_Dimstyle style;
            style.add("WIRE371", 371, value);
            return writer.writeDimstyle(&style);
        });
    }
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1015; // Keep the existing R2007 group-90 gate.
        owner.binFile = binary;
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);
        DRW_Dimstyle style;
        style.dimtxsty.clear();
        style.add("WIRE90", 90, 0);
        t.expect(owner.writeDimstyle(&style)
                     && owner.writer->writeString(0, "WIRE_END"),
                 "pre-R2007 DIMSTYLE keeps existing inactive-variable policy");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        t.expect(ended && std::none_of(tags.begin(), tags.end(),
                     [](const auto& tag) { return tag.rfind("90:", 0) == 0; }),
                 "pre-R2007 dynamic DIMSTYLE does not emit group 90");
        std::ostringstream refusedOutput;
        dxfRW refused("");
        refused.version = DRW::AC1015;
        refused.binFile = binary;
        if (binary)
            refused.writer = std::make_unique<dxfWriterBinary>(&refusedOutput);
        else
            refused.writer = std::make_unique<dxfWriterAscii>(&refusedOutput);
        DRW_Dimstyle nondefault;
        nondefault.dimtxsty.clear();
        nondefault.add("WIRE90", 90, 1);
        t.expect(!refused.writeDimstyle(&nondefault) && refusedOutput.str().empty(),
                 "pre-R2007 DIMSTYLE refuses a nondefault DIMARCSYM without loss");
    }
    expectTypedNumericRangeRejected(t, [](dxfRW& writer) {
        DRW_Dimstyle style;
        style.add("WIRE90", 90, std::string("70001"));
        return writer.writeDimstyle(&style);
    });
}

void testDimensionUnassignedDirectGroups(TestContext& t) {
    struct DirectGroup {
        int code;
        const char* value;
    };
    constexpr DirectGroup groups[] = {
        {80, "180"}, {81, "181"}, {82, "182"}, {83, "183"}, {84, "184"}
    };
    class DimensionParserProbe final : public DRW_DimAligned {
    public:
        bool parseRecordCode(int code,
                             const std::unique_ptr<dxfReader>& reader) {
            return DRW_Dimension::parseCode(code, reader);
        }
    };

    for (const bool binary : {false, true}) {
        std::ostringstream encoded(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer;
        const DxfClassifierProfile profile = binary
            ? DxfClassifierProfile::LibreCadMasterLegacy
            : DxfClassifierProfile::StandaloneSafe;
        if (binary)
            writer = std::make_unique<dxfWriterBinary>(&encoded);
        else
            writer = std::make_unique<dxfWriterAscii>(&encoded);
        writer->setClassifierProfile(profile);

        bool written = writer->writeInt16(71, 2);
        for (const DirectGroup& group : groups)
            written = (binary
                           ? writer->writeString(group.code, group.value)
                           : writer->writeRawString(group.code, group.value))
                && written;
        written = writer->writeString(0, "WIRE_END") && written;
        t.expect(written,
                 "generated DIMENSION raw/legacy controls serialize the unassigned tags");

        std::istringstream encodedInput(
            encoded.str(), std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader;
        if (binary)
            reader = std::make_unique<dxfReaderBinary>(&encodedInput);
        else
            reader = std::make_unique<dxfReaderAscii>(&encodedInput);
        reader->setClassifierProfile(profile);

        DimensionParserProbe dimension;
        int code = -1;
        bool readAlign = reader->readRec(&code) && code == 71;
        if (readAlign)
            readAlign = dimension.parseRecordCode(code, reader)
                && dimension.align == 2;
        t.expect(readAlign,
                 "valid preceding DIMENSION integer establishes stale-cache control");

        bool directGroupsRead = true;
        for (const DirectGroup& group : groups) {
            const bool read = reader->readRec(&code) && code == group.code;
            t.expect(read,
                     "unassigned DIMENSION group is read with classified framing");
            if (!read) {
                directGroupsRead = false;
                break;
            }
            const bool stringValue = reader->getString() == group.value;
            const bool parsed = dimension.parseRecordCode(code, reader);
            directGroupsRead = directGroupsRead && stringValue && parsed;
        }
        t.expect(directGroupsRead,
                 "unassigned DIMENSION group strings follow the unknown-tag path");
        t.expect(dimension.tolZero == 0 && dimension.altTolDecimals == 0
                     && dimension.altZero == 0 && dimension.altTolZero == 0
                     && dimension.textMove == 0,
                 "unassigned string tags do not reuse stale integers as DSTYLE values");

        const bool sentinelRead = reader->readRec(&code) && code == 0
            && reader->getString() == "WIRE_END";
        t.expect(sentinelRead,
                 "following DIMENSION record sentinel remains aligned");
        t.expect(!reader->readRec(&code),
                 "generated DIMENSION control ends after its sentinel");
    }
}

void testDimensionDstyleWriterMappings(TestContext& t) {
    using Setter = void (*)(DRW_Dimension&);
    struct Field {
        int formerGroupCode;
        int variable;
        bool realValue;
        Setter set;
    };
    const Field fields[] = {
        {43, 47, true, [](DRW_Dimension& d) { d.tolPlus = 1.0; }},
        {44, 48, true, [](DRW_Dimension& d) { d.tolMinus = 1.0; }},
        {76, 71, false, [](DRW_Dimension& d) { d.genTol = true; }},
        {77, 72, false, [](DRW_Dimension& d) { d.limGen = true; }},
        {45, 146, true, [](DRW_Dimension& d) { d.tolScale = 1.0; }},
        {78, 272, false, [](DRW_Dimension& d) { d.tolDecimals = 1; }},
        {81, 274, false, [](DRW_Dimension& d) { d.altTolDecimals = 1; }},
        {84, 279, false, [](DRW_Dimension& d) { d.textMove = 1; }},
        {79, 283, false, [](DRW_Dimension& d) { d.tolAlign = 1; }},
        {80, 284, false, [](DRW_Dimension& d) { d.tolZero = 1; }},
        {82, 285, false, [](DRW_Dimension& d) { d.altZero = 1; }},
        {83, 286, false, [](DRW_Dimension& d) { d.altTolZero = 1; }}
    };

    for (const bool binary : {false, true}) {
        for (const Field& field : fields) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));

            DRW_DimAligned dimension;
            dimension.handle = 0x550u;
            field.set(dimension);
            t.expect(owner.writeDimension(&dimension)
                         && owner.writer->writeString(0, "WIRE_END"),
                     "typed DIMENSION override writes as ACAD/DSTYLE");
            bool ended = false;
            const auto tags = numericWireProjection(output.str(), binary, ended);
            const std::vector<std::string> expected = {
                "1001:ACAD", "1000:DSTYLE", "1002:{",
                "1070:" + std::to_string(field.variable),
                field.realValue ? "1040:0x1p+0" : "1070:1", "1002:}"
            };
            t.expect(ended
                         && std::search(tags.begin(), tags.end(),
                                        expected.begin(), expected.end())
                            != tags.end(),
                     "DIMENSION override emits its canonical variable and typed value");
            const std::set<int> obsoleteGroups = {
                43, 44, 45, 76, 77, 78, 79, 80, 81, 82, 83, 84
            };
            t.expect(ended
                         && std::none_of(tags.begin(), tags.end(),
                             [&obsoleteGroups](const std::string& tag) {
                                 const auto colon = tag.find(':');
                                 if (colon == std::string::npos)
                                     return false;
                                 return obsoleteGroups.count(
                                     std::stoi(tag.substr(0, colon))) != 0u;
                             }),
                     "canonical DSTYLE output omits noncanonical direct groups");
        }
    }

    std::ostringstream mergedOutput;
    dxfRW mergedOwner("");
    mergedOwner.version = DRW::AC1032;
    mergedOwner.writer = std::make_unique<dxfWriterAscii>(&mergedOutput);
    DRW_DimAligned merged;
    merged.handle = 0x551u;
    merged.tolPlus = 0.75;
    merged.extData = {
        std::make_shared<DRW_Variant>(1001, std::string("ACAD")),
        std::make_shared<DRW_Variant>(1000, std::string("DSTYLE")),
        std::make_shared<DRW_Variant>(1002, std::string("{")),
        std::make_shared<DRW_Variant>(1070, std::int32_t(999)),
        std::make_shared<DRW_Variant>(1040, 42.0),
        std::make_shared<DRW_Variant>(1070, std::int32_t(47)),
        std::make_shared<DRW_Variant>(1040, 0.25),
        std::make_shared<DRW_Variant>(1070, std::int32_t(285)),
        std::make_shared<DRW_Variant>(1070, std::int32_t(0)),
        std::make_shared<DRW_Variant>(1002, std::string("}"))
    };
    const bool mergedWritten = mergedOwner.writeDimension(&merged)
        && mergedOwner.writer->writeString(0, "WIRE_END");
    bool mergedEnded = false;
    const auto mergedTags = numericWireProjection(
        mergedOutput.str(), false, mergedEnded);
    const std::vector<std::string> mergedExpected = {
        "1001:ACAD", "1000:DSTYLE", "1002:{", "1070:999",
        "1040:0x1.5p+5", "1070:47", "1040:0x1.8p-1",
        "1070:285", "1070:0", "1002:}"
    };
    t.expect(mergedWritten && mergedEnded
                 && std::search(mergedTags.begin(), mergedTags.end(),
                                mergedExpected.begin(), mergedExpected.end())
                    != mergedTags.end(),
             "DSTYLE writer updates typed override and preserves zero/unknown raw pairs");

    std::ostringstream acadMergeOutput;
    dxfRW acadMergeOwner("");
    acadMergeOwner.version = DRW::AC1032;
    acadMergeOwner.writer = std::make_unique<dxfWriterAscii>(&acadMergeOutput);
    DRW_DimAligned acadMerge;
    acadMerge.handle = 0x554u;
    acadMerge.tolMinus = 0.5;
    acadMerge.extData = {
        std::make_shared<DRW_Variant>(1001, std::string("ACAD")),
        std::make_shared<DRW_Variant>(1000, std::string("OTHER_ACAD_DATA"))
    };
    const bool acadMergeWritten = acadMergeOwner.writeDimension(&acadMerge)
        && acadMergeOwner.writer->writeString(0, "WIRE_END");
    bool acadMergeEnded = false;
    const auto acadMergeTags = numericWireProjection(
        acadMergeOutput.str(), false, acadMergeEnded);
    const std::vector<std::string> acadMergeExpected = {
        "1001:ACAD", "1000:OTHER_ACAD_DATA", "1000:DSTYLE", "1002:{",
        "1070:48", "1040:0x1p-1", "1002:}"
    };
    t.expect(acadMergeWritten && acadMergeEnded
                 && std::search(acadMergeTags.begin(), acadMergeTags.end(),
                                acadMergeExpected.begin(), acadMergeExpected.end())
                    != acadMergeTags.end(),
             "new DSTYLE subsection merges into an existing ACAD app group");

    std::ostringstream malformedOutput;
    const std::string prefix = "PRESERVE_DIMENSION_OUTPUT";
    malformedOutput << prefix;
    dxfRW malformedOwner("");
    malformedOwner.version = DRW::AC1032;
    malformedOwner.writer = std::make_unique<dxfWriterAscii>(&malformedOutput);
    DRW_DimAligned malformed;
    malformed.handle = 0x552u;
    malformed.tolPlus = 1.0;
    malformed.extData = {
        std::make_shared<DRW_Variant>(1001, std::string("ACAD")),
        std::make_shared<DRW_Variant>(1000, std::string("DSTYLE")),
        std::make_shared<DRW_Variant>(1002, std::string("{")),
        std::make_shared<DRW_Variant>(1070, std::int32_t(47)),
        std::make_shared<DRW_Variant>(1070, std::int32_t(2)),
        std::make_shared<DRW_Variant>(1002, std::string("}"))
    };
    t.expect(!malformedOwner.writeDimension(&malformed)
                 && malformedOwner.m_writeError
                 && malformedOutput.str() == prefix,
             "malformed retained DSTYLE is refused before entity output");

    const Setter invalidValues[] = {
        [](DRW_Dimension& d) { d.tolPlus = -0.25; },
        [](DRW_Dimension& d) { d.tolDecimals = 9; }
    };
    for (const bool binary : {false, true}) {
        for (const Setter setInvalid : invalidValues) {
            std::ostringstream invalidOutput;
            invalidOutput << prefix;
            dxfRW invalidOwner("");
            invalidOwner.version = DRW::AC1032;
            invalidOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&invalidOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&invalidOutput));
            DRW_DimAligned invalid;
            invalid.handle = 0x553u;
            setInvalid(invalid);
            t.expect(!invalidOwner.writeDimension(&invalid)
                         && invalidOwner.m_writeError
                         && invalidOutput.str() == prefix,
                     "out-of-range typed DSTYLE value is refused before output");
        }
    }
}

void testDimensionPictureBlockStrictNameAdmission(TestContext& t) {
    // Empty styles isolate picture-BLOCK checks from strict DIMSTYLE lookup.
    const auto makeDimension = [](int kind) -> std::unique_ptr<DRW_Dimension> {
        std::unique_ptr<DRW_Dimension> dimension;
        if (kind == 1)
            dimension = std::make_unique<DRW_DimArc>();
        else if (kind == 2)
            dimension = std::make_unique<DRW_DimLargeRadial>();
        else
            dimension = std::make_unique<DRW_DimAligned>();
        dimension->setStyle("Standard");
        return dimension;
    };
    class PictureBlockInterface final : public dx_iface {
    public:
        PictureBlockInterface() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }

        void bind(dxfRW& owner) { dxfW = &owner; }

        void addGeometryBlock(const std::string& name) {
            auto block = std::make_unique<dx_ifaceBlock>();
            block->name = name;
            block->handle = nextHandle++;
            auto line = std::make_unique<DRW_Line>();
            line->handle = nextHandle++;
            line->basePoint = DRW_Coord(1.0, 2.0, 0.0);
            line->secPoint = DRW_Coord(3.0, 4.0, 0.0);
            block->ent.push_back(line.release());
            storage.blocks.push_back(block.release());
        }

        void addDimensionBlock(const std::string& ownerName,
                               const std::string& pictureName) {
            auto block = std::make_unique<dx_ifaceBlock>();
            block->name = ownerName;
            block->handle = nextHandle++;
            auto dimension = std::make_unique<DRW_DimAligned>();
            dimension->handle = nextHandle++;
            dimension->setStyle("Standard");
            dimension->setName(pictureName);
            block->ent.push_back(dimension.release());
            storage.blocks.push_back(block.release());
        }

        dx_data storage;

    private:
        std::uint32_t nextHandle {0x5A0u};
    };
    const std::string prefix = "KEEP_DIMENSION_PREFIX";

    for (const bool binary : {false, true}) {
        for (int kind = 0; kind != 3; ++kind) {
            std::ostringstream output;
            output << prefix;
            dxfRW strictOwner("");
            strictOwner.version = DRW::AC1032;
            strictOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            strictOwner.setSourceBlockRecords({}, true);
            auto dimension = makeDimension(kind);
            dimension->handle = 0x580u + static_cast<std::uint32_t>(kind);
            dimension->setName("*D_MISSING");
            t.expect(!strictOwner.writeDimension(dimension.get())
                         && strictOwner.m_writeError
                         && strictOwner.getLastDiagnostic().code
                             == "unresolved-dimension-picture-block"
                         && output.str() == prefix,
                     "strict DXF conversion rejects a missing named picture BLOCK_RECORD before output");
        }

        std::ostringstream registeredOutput;
        dxfRW registeredOwner("");
        registeredOwner.version = DRW::AC1032;
        registeredOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&registeredOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&registeredOutput));
        registeredOwner.setSourceBlockRecords({}, true);
        const bool blockRecordPlanned =
            registeredOwner.writeBlockRecord("*D_REGISTERED");
        DRW_DimAligned registered;
        registered.handle = 0x584u;
        registered.setName("*D_REGISTERED");
        t.expect(blockRecordPlanned
                     && registeredOwner.writeDimension(&registered),
                 "strict DXF conversion admits a picture name present in the planned BLOCK_RECORD index");

        std::ostringstream legacyOutput;
        dxfRW legacyOwner("");
        legacyOwner.version = DRW::AC1032;
        legacyOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&legacyOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&legacyOutput));
        DRW_DimAligned legacy;
        legacy.handle = 0x585u;
        legacy.setName("*D_UNRESOLVED_LEGACY");
        t.expect(legacyOwner.writeDimension(&legacy),
                 "standalone DXF writer keeps legacy behavior for unresolved picture names");

        std::ostringstream emptyNameOutput;
        dxfRW emptyNameOwner("");
        emptyNameOwner.version = DRW::AC1032;
        emptyNameOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&emptyNameOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&emptyNameOutput));
        emptyNameOwner.setSourceBlockRecords({}, true);
        DRW_DimAligned emptyName;
        emptyName.handle = 0x586u;
        t.expect(emptyNameOwner.writeDimension(&emptyName),
                 "strict DXF conversion leaves empty-name dimensions unclassified rather than assuming an ordinary picture block");

        std::ostringstream unresolvedHandleOutput;
        unresolvedHandleOutput << prefix;
        dxfRW unresolvedHandleOwner("");
        unresolvedHandleOwner.version = DRW::AC1032;
        unresolvedHandleOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&unresolvedHandleOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&unresolvedHandleOutput));
        unresolvedHandleOwner.setSourceBlockRecords({}, true);
        class ExposedDimAligned final : public DRW_DimAligned {
        public:
            void setPictureBlockHandle(std::uint32_t handle) {
                blockH.ref = handle;
            }
        } unresolvedHandle;
        unresolvedHandle.handle = 0x587u;
        unresolvedHandle.setPictureBlockHandle(0x1234u);
        t.expect(!unresolvedHandleOwner.writeDimension(&unresolvedHandle)
                     && unresolvedHandleOwner.m_writeError
                     && unresolvedHandleOwner.getLastDiagnostic().code
                         == "unresolved-dimension-picture-block"
                     && unresolvedHandleOutput.str() == prefix,
                 "strict DXF conversion refuses a DWG picture-block handle without a resolved group-2 name before output");

        const auto configureOwner = [binary](dxfRW& owner,
                                              std::ostringstream& output,
                                              PictureBlockInterface& adapter) {
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            owner.setSourceBlockRecords({}, true);
            owner.iface = &adapter;
            adapter.bind(owner);
            return owner.writeTables();
        };

        for (int kind = 0; kind != 3; ++kind) {
            std::ostringstream missingBodyOutput;
            missingBodyOutput << prefix;
            PictureBlockInterface missingBodyAdapter;
            dxfRW missingBodyOwner("");
            const bool missingTables = configureOwner(
                missingBodyOwner, missingBodyOutput, missingBodyAdapter);
            const bool missingBodyPlanned = missingTables
                &&
                missingBodyOwner.writeBlockRecord("*D_NO_BODY");
            const bool emptyBlockSection = missingBodyOwner.writeBlocks();
            const std::string beforeMissingDimension =
                missingBodyOutput.str();
            auto missingBodyDimension = makeDimension(kind);
            missingBodyDimension->handle =
                0x590u + static_cast<std::uint32_t>(kind);
            missingBodyDimension->setName("*D_NO_BODY");
            const bool missingBodyRejected =
                !missingBodyOwner.writeDimension(missingBodyDimension.get());
            t.expect(missingBodyPlanned && emptyBlockSection
                         && missingBodyRejected
                         && missingBodyOwner.getLastDiagnostic().code
                             == "incomplete-dimension-picture-block"
                         && missingBodyOutput.str() == beforeMissingDimension,
                     "strict conversion refuses a planned DIMENSION picture name without an emitted body for every supported dimension writer");
        }

        for (int kind = 0; kind != 3; ++kind) {
            std::ostringstream completeBodyOutput;
            completeBodyOutput << prefix;
            PictureBlockInterface completeBodyAdapter;
            completeBodyAdapter.addGeometryBlock("*D_COMPLETE");
            dxfRW completeBodyOwner("");
            const bool completeBodyPlanned = configureOwner(
                completeBodyOwner, completeBodyOutput, completeBodyAdapter);
            const bool completeRecordPlanned = completeBodyPlanned
                && completeBodyOwner.writeBlockRecord("*D_COMPLETE");
            const bool completeBlockSection = completeBodyOwner.writeBlocks();
            auto completeBodyDimension = makeDimension(kind);
            completeBodyDimension->handle =
                0x593u + static_cast<std::uint32_t>(kind);
            completeBodyDimension->setName("*D_COMPLETE");
            const bool completeDimensionWritten =
                completeBodyOwner.writeDimension(completeBodyDimension.get());
            t.expect(completeRecordPlanned && completeBlockSection
                         && completeBodyOwner.m_emittedDxfBlockBodyNames.count(
                                "*D_COMPLETE") == 1u
                         && completeDimensionWritten,
                     "strict conversion admits each DIMENSION writer when its planned picture BLOCK body was emitted and closed");
        }

        std::ostringstream forwardOutput;
        forwardOutput << prefix;
        PictureBlockInterface forwardAdapter;
        forwardAdapter.addDimensionBlock("*D_OWNER", "*D_FORWARD");
        forwardAdapter.addGeometryBlock("*D_FORWARD");
        dxfRW forwardOwner("");
        const bool forwardRecordsPlanned = configureOwner(
            forwardOwner, forwardOutput, forwardAdapter);
        const bool forwardRecordsRegistered = forwardRecordsPlanned
            && forwardOwner.writeBlockRecord("*D_OWNER")
            && forwardOwner.writeBlockRecord("*D_FORWARD");
        const bool forwardBlockSection = forwardOwner.writeBlocks();
        DRW_DimAligned forwardModelDimension;
        forwardModelDimension.handle = 0x592u;
        forwardModelDimension.setStyle("Standard");
        forwardModelDimension.setName("*D_FORWARD");
        const bool forwardDimensionWritten =
            forwardOwner.writeDimension(&forwardModelDimension);
        t.expect(forwardRecordsRegistered && forwardBlockSection
                     && forwardOwner.m_emittedDxfBlockBodyNames.count(
                            "*D_OWNER") == 1u
                     && forwardOwner.m_emittedDxfBlockBodyNames.count(
                            "*D_FORWARD") == 1u
                     && forwardDimensionWritten,
                 "strict conversion defers a forward picture reference inside BLOCKS until its later body is emitted");

        std::ostringstream unresolvedForwardOutput;
        unresolvedForwardOutput << prefix;
        PictureBlockInterface unresolvedForwardAdapter;
        unresolvedForwardAdapter.addDimensionBlock("*D_OWNER", "*D_ABSENT");
        dxfRW unresolvedForwardOwner("");
        const bool unresolvedForwardPlanned = configureOwner(
            unresolvedForwardOwner, unresolvedForwardOutput,
            unresolvedForwardAdapter);
        const bool unresolvedForwardRegistered = unresolvedForwardPlanned
            && unresolvedForwardOwner.writeBlockRecord("*D_OWNER")
            && unresolvedForwardOwner.writeBlockRecord("*D_ABSENT");
        const std::string beforeUnresolvedBlocks = unresolvedForwardOutput.str();
        const bool unresolvedForwardRejected =
            !unresolvedForwardOwner.writeBlocks();
        t.expect(unresolvedForwardRegistered
                     && unresolvedForwardRejected
                     && unresolvedForwardOwner.getLastDiagnostic().code
                         == "incomplete-dimension-picture-block"
                     && unresolvedForwardOutput.str() == beforeUnresolvedBlocks
                     && unresolvedForwardOwner.m_emittedDxfBlockBodyNames.empty()
                     && unresolvedForwardOwner.m_pendingDxfDimensionPictureBlocks.empty(),
                 "strict conversion atomically rejects a BLOCKS forward picture reference whose target body is absent");
    }
}

void testDynamicConstraintDimensionDxfProfile(TestContext& t) {
    constexpr const char* legacyLayer = "*LayerNameForDynamicConstraint";
    constexpr const char* canonicalLayer = "*ADSK_CONSTRAINTS";
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1024;
        owner.binFile = binary;
        owner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));

        DRW_Layer constraintLayer;
        constraintLayer.handle = 0x710u;
        constraintLayer.name = legacyLayer;
        DRW_Layer constraintAlias;
        constraintAlias.name = canonicalLayer;
        DRW_Dimension constraint;
        constraint.handle = 0x711u;
        constraint.layer = legacyLayer;
        constraint.setText("BOLTHOLE=1\"");
        DRW_Dimension ordinary;
        ordinary.handle = 0x712u;
        ordinary.setName("*D_ORDINARY");

        const bool wrote = owner.writeLayer(&constraintLayer)
            && owner.writeLayer(&constraintAlias)
            && owner.writeDimension(&constraint)
            && owner.writeDimension(&ordinary)
            && owner.writer->writeString(0, "WIRE_END");
        t.expect(wrote, "dynamic constraint and ordinary DIMENSION records serialize");
        if (!wrote)
            continue;

        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        t.expect(ended
                     && std::find(tags.begin(), tags.end(),
                                  std::string("2:") + legacyLayer)
                         != tags.end()
                     && std::find(tags.begin(), tags.end(),
                                  std::string("2:") + canonicalLayer)
                         != tags.end(),
                 "legacy and canonical constraint layers coexist for preserved source references");

        std::vector<std::vector<std::string>> dimensions;
        for (std::size_t index = 0; index < tags.size(); ++index) {
            if (tags[index] != "0:DIMENSION")
                continue;
            std::vector<std::string> record;
            for (++index; index < tags.size() && tags[index].rfind("0:", 0) != 0;
                 ++index)
                record.push_back(tags[index]);
            dimensions.push_back(std::move(record));
            if (index < tags.size())
                --index;
        }
        const auto hasTag = [](const std::vector<std::string>& record,
                               const std::string& tag) {
            return std::find(record.begin(), record.end(), tag) != record.end();
        };
        t.expect(dimensions.size() == 2u
                     && !hasTag(dimensions[0], "2:*D_ORDINARY")
                     && !std::any_of(dimensions[0].begin(), dimensions[0].end(),
                         [](const std::string& tag) {
                             return tag.rfind("2:", 0) == 0
                                 || tag.rfind("70:", 0) == 0;
                         })
                     && hasTag(dimensions[0], "8:*ADSK_CONSTRAINTS")
                     && hasTag(dimensions[0], "1:BOLTHOLE=1\"")
                     && hasTag(dimensions[1], "2:*D_ORDINARY")
                     && std::any_of(dimensions[1].begin(), dimensions[1].end(),
                         [](const std::string& tag) {
                             return tag.rfind("70:", 0) == 0;
                         }),
                 "dynamic constraint omits geometry/type groups while ordinary DIMENSION keeps its standard profile");
    }
}

void testHandlesAndHeader(TestContext& t) {
    HandleAllocator allocator;
    allocator.seedReserved();
    t.expect(allocator.next() == 0x30u, "handle allocator first generated handle");
    allocator.reserve(0x31u);
    t.expect(allocator.next() == 0x32u, "handle allocator skips reservation");
    t.expect(allocator.current() == 0x33u, "handle allocator high-water mark");

    DRW_Header header;
    header.setHandSeed(0x12345678u);
    dwgBufferW data;
    t.expect(DwgHandseedTestAccess::encode(header, DRW::AC1015, &data, &data),
             "DWG header encoder accepts R2000 defaults");
    t.expect(!data.data().empty(), "DWG header encoder emits bytes");
    t.expect(header.dwgHandseedBitOffset() != DRW_Header::kInvalidDwgHandseedBitOffset,
             "DWG header records HANDSEED patch offset");
    t.expect(header.dwgHandseedBitOffset() < data.bitCount(),
             "DWG HANDSEED patch offset is within output");

    RScodec invalidField(0x96, 0, 8);
    t.expect(!invalidField.isOkey() && invalidField.decode(nullptr) == -1,
             "RS codec invalid configuration fails closed");
}

void testHeaderMaintenanceWidths(TestContext& t) {
    class HeaderProbe final : public DRW_Header {
    public:
        using DRW_Header::parseCode;
    };
    struct Control {
        const char* version;
        DRW::Version target;
        int code;
        int value;
        bool present;
    };
    const Control controls[] = {
        {"AC1032", DRW::AC1032, 90, 70001, true},
        {"AC1032", DRW::AC1032, 90, 0, true},
        {"AC1032", DRW::AC1032, 90, 2147483647, true},
        {"AC1032", DRW::AC1032, 90, 0, false},
        {"AC1027", DRW::AC1027, 70, 12345, true},
        {"AC1027", DRW::AC1027, 70, 0, true},
        {"AC1027", DRW::AC1027, 70, 0, false},
    };
    for (bool binary : {false, true}) {
        for (const Control& control : controls) {
            std::ostringstream source;
            std::unique_ptr<dxfWriter> sourceWriter;
            if (binary)
                sourceWriter = std::make_unique<dxfWriterBinary>(&source);
            else
                sourceWriter = std::make_unique<dxfWriterAscii>(&source);
            sourceWriter->setVersion(control.version, true);
            sourceWriter->writeString(9, "$ACADVER");
            sourceWriter->writeString(1, control.version);
            if (control.present) {
                sourceWriter->writeString(9, "$ACADMAINTVER");
                if (control.code == 90)
                    sourceWriter->writeInt32(90, control.value);
                else
                    sourceWriter->writeInt16(70, control.value);
            }
            t.expect(!sourceWriter->hasWriteError(),
                     "literal header-width control encodes");
            std::istringstream input(source.str());
            std::unique_ptr<dxfReader> reader;
            if (binary)
                reader = std::make_unique<dxfReaderBinary>(&input);
            else
                reader = std::make_unique<dxfReaderAscii>(&input);
            HeaderProbe parsed;
            int code = 0;
            while (reader->readRec(&code))
                t.expect(parsed.parseCode(code, reader),
                         "header-width control parses");
            const auto found = parsed.vars.find("$ACADMAINTVER");
            if (control.present) {
                t.expect(found != parsed.vars.end() && found->second != nullptr
                             && found->second->type() == DRW_Variant::INTEGER
                             && found->second->code() == control.code
                             && found->second->i_val() == control.value,
                         "header retains source integer width and full value");
            } else {
                t.expect(found == parsed.vars.end(),
                         "absent maintenance variable stays absent on read");
            }
            DRW_Header copied(parsed);
            const auto copiedValue = copied.vars.find("$ACADMAINTVER");
            if (control.present)
                t.expect(copiedValue != copied.vars.end()
                             && copiedValue->second != found->second
                             && copiedValue->second->i_val() == control.value,
                         "header copy owns an independent full-width value");

            std::ostringstream destination;
            std::unique_ptr<dxfWriter> writer;
            if (binary)
                writer = std::make_unique<dxfWriterBinary>(&destination);
            else
                writer = std::make_unique<dxfWriterAscii>(&destination);
            copied.write(writer, control.target);
            t.expect(!writer->hasWriteError(),
                     "maintenance header output is representable");
            std::istringstream output(destination.str());
            if (binary)
                reader = std::make_unique<dxfReaderBinary>(&output);
            else
                reader = std::make_unique<dxfReaderAscii>(&output);
            std::string name;
            bool maintenanceSeen = false;
            while (reader->readRec(&code)) {
                if (code == 9)
                    name = reader->getString();
                else if (name == "$ACADMAINTVER") {
                    maintenanceSeen = true;
                    t.expect(code == control.code
                                 && reader->getInt32() == control.value,
                             "serialized maintenance code/value matches target width");
                }
            }
            t.expect(maintenanceSeen,
                     "writer retains existing zero default for absent maintenance");
            static_cast<DRW_Header&>(parsed) = DRW_Header{};
            t.expect(parsed.vars.count("$ACADMAINTVER") == 0,
                     "reset header assignment clears prior integer state");
        }
    }
}

}  // namespace
