namespace {
void testMPolygonDegenerateCountDomain(TestContext& t) {
    struct MPolygonParseProbe final : DRW_MPolygon {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
        bool valid() const { return validateDxf(); }
    };
    const auto parseRecord = [](MPolygonParseProbe& polygon, int code,
                                const char* value) {
        const std::string record = std::to_string(code) + "\n" + value + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int parsedCode = 0;
        return reader->readRec(&parsedCode) && parsedCode == code
            && polygon.parse(parsedCode, reader);
    };

    for (const char* invalidValue : {"-1", "10001"}) {
        MPolygonParseProbe polygon;
        const bool rejected = !parseRecord(polygon, 99, invalidValue);
        const bool unchanged = polygon.degenerateLoops == 0
            && polygon.valid();
        const bool retried = parseRecord(polygon, 99, "3")
            && polygon.degenerateLoops == 3 && polygon.valid();
        t.expect(rejected && unchanged && retried,
                 "MPOLYGON group-99 invalid count preserves model state for corrected retry");
    }

    MPolygonParseProbe maximum;
    const bool maximumAccepted = parseRecord(
        maximum, 99, "10000") && maximum.degenerateLoops == 10000
        && maximum.valid();
    t.expect(maximumAccepted,
             "MPOLYGON group-99 accepts the bounded count ceiling");

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-mpolygon-degenerate-count-"
           + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{path};
    struct MPolygonWriterAdapter final : dx_iface {
        DRW_MPolygon polygon;
        bool rejectedByEntityWriter{false};
        void writeEntities() override {
            if (dxfW == nullptr || !dxfW->writeMPolygon(&polygon))
                rejectedByEntityWriter = true;
        }
    };

    const std::string previous = "previous destination bytes\n";
    {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << previous;
    }
    dxfRW codec(path.string().c_str());
    dx_data data;
    MPolygonWriterAdapter writer;
    writer.cData = &data;
    writer.currentBlock = data.mBlock;
    writer.dxfW = &codec;
    const auto destinationIsPrevious = [&path, &previous]() {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>()) == previous;
    };

    writer.polygon.degenerateLoops = -1;
    writer.rejectedByEntityWriter = false;
    const bool negativeRejected = !codec.write(&writer, DRW::AC1027, false)
        && writer.rejectedByEntityWriter && destinationIsPrevious();
    writer.polygon.degenerateLoops = 10001;
    writer.rejectedByEntityWriter = false;
    const bool overBudgetRejected = !codec.write(&writer, DRW::AC1027, false)
        && writer.rejectedByEntityWriter && destinationIsPrevious();

    writer.polygon.degenerateLoops = 3;
    writer.rejectedByEntityWriter = false;
    const bool retryWritten = codec.write(&writer, DRW::AC1027, false)
        && !writer.rejectedByEntityWriter;
    dx_data decoded;
    dx_iface importer;
    const bool imported = retryWritten
        && importer.fileImport(path.string(), &decoded, false);
    const DRW_MPolygon* decodedMPolygon = nullptr;
    if (imported && decoded.mBlock != nullptr) {
        for (const DRW_Entity* entity : decoded.mBlock->ent) {
            if (const auto* polygon = dynamic_cast<const DRW_MPolygon*>(entity))
                decodedMPolygon = polygon;
        }
    }
    t.expect(negativeRejected && overBudgetRejected && retryWritten
                 && imported && decodedMPolygon != nullptr
                 && decodedMPolygon->degenerateLoops == 3,
             "MPOLYGON typed writer rejects invalid group 99 atomically and retries with exact readback");
}

void testMPolygonAciDomain(TestContext& t) {
    struct MPolygonParseProbe final : DRW_MPolygon {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
        bool valid() const { return validateDxf(); }
    };
    const auto parseRecord = [](MPolygonParseProbe& polygon, int code,
                                const char* value) {
        const std::string record = std::to_string(code) + "\n" + value + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int parsedCode = 0;
        return reader->readRec(&parsedCode) && parsedCode == code
            && polygon.parse(parsedCode, reader);
    };

    for (const char* invalidValue : {"-1", "257"}) {
        MPolygonParseProbe polygon;
        polygon.fillColorAci = 23;
        const bool rejected = !parseRecord(polygon, 63, invalidValue);
        const bool unchanged = polygon.fillColorAci == 23 && polygon.valid();
        const bool retried = parseRecord(polygon, 63, "256")
            && polygon.fillColorAci == 256 && polygon.valid();
        t.expect(rejected && unchanged && retried,
                 "MPOLYGON invalid group-63 ACI preserves model state for corrected retry");
    }

    for (const int colorIndex : {0, 1, 255, 256}) {
        MPolygonParseProbe polygon;
        const std::string value = std::to_string(colorIndex);
        const bool accepted = parseRecord(polygon, 63, value.c_str())
            && polygon.fillColorAci == colorIndex && polygon.valid();
        const std::string label =
            "MPOLYGON group-63 ACI accepts documented index " + value;
        t.expect(accepted, label.c_str());
    }

    struct MPolygonWriterAdapter final : dx_iface {
        DRW_MPolygon polygon;
        bool rejectedByEntityWriter{false};
        void writeEntities() override {
            if (dxfW == nullptr || !dxfW->writeMPolygon(&polygon))
                rejectedByEntityWriter = true;
        }
    };
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-mpolygon-aci-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{path};
        const std::string previous = "previous destination bytes\n";
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output << previous;
        }

        dxfRW codec(path.string().c_str());
        dx_data data;
        MPolygonWriterAdapter writer;
        writer.cData = &data;
        writer.currentBlock = data.mBlock;
        writer.dxfW = &codec;
        const auto destinationIsPrevious = [&path, &previous]() {
            std::ifstream input(path, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(input),
                               std::istreambuf_iterator<char>()) == previous;
        };
        writer.polygon.fillColorAci = -1;
        writer.rejectedByEntityWriter = false;
        const bool negativeRejected = !codec.write(&writer, DRW::AC1027, binary)
            && writer.rejectedByEntityWriter && destinationIsPrevious();
        writer.polygon.fillColorAci = 257;
        writer.rejectedByEntityWriter = false;
        const bool overRangeRejected = !codec.write(&writer, DRW::AC1027, binary)
            && writer.rejectedByEntityWriter && destinationIsPrevious();

        writer.polygon.fillColorAci = 256;
        writer.rejectedByEntityWriter = false;
        const bool retryWritten = codec.write(&writer, DRW::AC1027, binary)
            && !writer.rejectedByEntityWriter;
        dx_data decoded;
        dx_iface importer;
        const bool imported = retryWritten
            && importer.fileImport(path.string(), &decoded, false);
        const DRW_MPolygon* decodedMPolygon = nullptr;
        if (imported && decoded.mBlock != nullptr) {
            for (const DRW_Entity* entity : decoded.mBlock->ent) {
                if (const auto* polygon = dynamic_cast<const DRW_MPolygon*>(entity))
                    decodedMPolygon = polygon;
            }
        }
        const std::string label =
            std::string("MPOLYGON group-63 ACI writer refusal/retry/readback (")
            + (binary ? "Binary" : "ASCII") + ")";
        t.expect(negativeRejected && overRangeRejected && retryWritten
                     && imported && decodedMPolygon != nullptr
                     && decodedMPolygon->fillColorAci == 256,
                 label.c_str());
    }
}

void testHatchGradientStopColorDomain(TestContext& t) {
    struct HatchParseProbe final : DRW_Hatch {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
        bool valid() const { return validateDxf(); }
    };
    const auto parseRecord = [](HatchParseProbe& hatch, int code,
                                const char* value) {
        const std::string record = std::to_string(code) + "\n" + value + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int parsedCode = 0;
        return reader->readRec(&parsedCode) && parsedCode == code
            && hatch.parse(parsedCode, reader);
    };
    const auto addGradientStop = [&parseRecord](HatchParseProbe& hatch) {
        return parseRecord(hatch, 463, "0.0")
            && hatch.gradColors.size() == 1u;
    };

    for (const char* invalidValue : {"-1", "16777216"}) {
        HatchParseProbe hatch;
        const bool prepared = addGradientStop(hatch);
        const bool rejected = prepared && !parseRecord(hatch, 421, invalidValue);
        const bool unchanged = hatch.gradColors.size() == 1u
            && hatch.gradColors.front().rgb == -1
            && hatch.gradColors.front().colorMethod == 0;
        const bool retried = parseRecord(hatch, 421, "16777215")
            && hatch.gradColors.size() == 1u
            && hatch.gradColors.front().rgb == 0x00FFFFFF
            && hatch.gradColors.front().colorMethod == 0xC2u;
        t.expect(rejected && unchanged && retried,
                 "HATCH gradient RGB rejects malformed group 421 without mutation and permits corrected retry");
    }
    for (const int rgb : {0, 0x00FFFFFF}) {
        HatchParseProbe hatch;
        const std::string value = std::to_string(rgb);
        const bool accepted = addGradientStop(hatch)
            && parseRecord(hatch, 421, value.c_str())
            && hatch.gradColors.front().rgb == rgb
            && hatch.gradColors.front().colorMethod == 0xC2u;
        const std::string label = "HATCH gradient RGB accepts endpoint "
            + value;
        t.expect(accepted, label.c_str());
    }

    for (const char* invalidValue : {"-1", "257"}) {
        HatchParseProbe hatch;
        const bool prepared = addGradientStop(hatch);
        const bool rejected = prepared && !parseRecord(hatch, 63, invalidValue);
        const bool unchanged = hatch.gradColors.size() == 1u
            && hatch.gradColors.front().aciColor == 0
            && hatch.gradColors.front().colorMethod == 0;
        const bool retried = parseRecord(hatch, 63, "256")
            && hatch.gradColors.size() == 1u
            && hatch.gradColors.front().aciColor == 256
            && hatch.gradColors.front().colorMethod == 0xC0u;
        t.expect(rejected && unchanged && retried,
                 "HATCH gradient ACI rejects malformed group 63 without mutation and permits corrected retry");
    }
    for (const int colorIndex : {0, 1, 255, 256}) {
        HatchParseProbe hatch;
        const std::string value = std::to_string(colorIndex);
        const bool accepted = addGradientStop(hatch)
            && parseRecord(hatch, 63, value.c_str())
            && hatch.gradColors.front().aciColor == colorIndex;
        const std::string label =
            "HATCH gradient ACI accepts documented index " + value;
        t.expect(accepted, label.c_str());
    }

    HatchParseProbe typed;
    typed.isGradient = 1;
    DRW_Hatch::GradientStop first;
    first.value = 0.0;
    DRW_Hatch::GradientStop last;
    last.value = 1.0;
    typed.gradColors = {first, last};
    const bool validTypedStops = typed.valid();
    typed.gradColors.front().rgb = 0x01000000;
    const bool invalidRgbRejected = !typed.valid();
    typed.gradColors.front().rgb = -1;
    typed.gradColors.front().aciColor = 257;
    const bool invalidAciRejected = !typed.valid();
    t.expect(validTypedStops && invalidRgbRejected && invalidAciRejected,
             "HATCH typed validation rejects out-of-domain gradient stop scalars");
}

void testMLineVectorComponentOrder(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::array<DRW_MLineVertex, 2> expectedVertices{{
        {{1.25, 2.5, 3.75}, {7.25, 8.5, 9.75}, {13.25, 14.5, 15.75},
         {{0.125}}, {{0.375}}},
        {{4.5, 5.75, 6.125}, {10.125, 11.25, 12.5}, {16.125, 17.25, 18.5},
         {{0.625}}, {{0.875}}}}};
    for (const bool binary : {false, true}) {
        const std::string format = binary ? "binary" : "ASCII";
        const std::string suffix = binary ? "-binary" : "-ascii";
        const auto pathFor = [nonce, &suffix](const char* kind) {
            return std::filesystem::temp_directory_path()
                / (std::string("libdxfrw-mline-order-")
                   + std::to_string(nonce) + suffix + "-" + kind + ".dxf");
        };
        const std::filesystem::path controlPath = pathFor("control");
        std::error_code error;
        std::filesystem::remove(controlPath, error);
        const bool generated = writeMLineVectorComponentOrderControl(
            controlPath, binary, expectedVertices);
        t.expect(generated,
                 (format + " literal MLINE component-order control is generated")
                     .c_str());

        dx_data decoded;
        dx_iface reader;
        const bool imported = generated
            && reader.fileImport(controlPath.string(), &decoded, false);
        const DRW_MLine* decodedMLine = imported && decoded.mBlock != nullptr
                && !decoded.mBlock->ent.empty()
            ? dynamic_cast<const DRW_MLine*>(decoded.mBlock->ent.front())
            : nullptr;
        bool vectorsMatch = decodedMLine != nullptr
            && decodedMLine->numVerts == expectedVertices.size()
            && decodedMLine->numLines == 1u
            && decodedMLine->vertlist.size() == expectedVertices.size();
        const auto same = [](const DRW_Coord& lhs, const DRW_Coord& rhs) {
            return lhs.x == rhs.x && lhs.y == rhs.y && lhs.z == rhs.z;
        };
        for (std::size_t index = 0; vectorsMatch
             && index < expectedVertices.size(); ++index) {
            const DRW_MLineVertex& actual = decodedMLine->vertlist[index];
            const DRW_MLineVertex& expected = expectedVertices[index];
            vectorsMatch = same(actual.position, expected.position)
                && same(actual.vertexDir, expected.vertexDir)
                && same(actual.miterDir, expected.miterDir)
                && actual.segParms == expected.segParms
                && actual.areaFillParms == expected.areaFillParms;
        }
        const DRW_Line* decodedLine = imported && decoded.mBlock != nullptr
                && decoded.mBlock->ent.size() == 2u
            ? dynamic_cast<const DRW_Line*>(decoded.mBlock->ent.back())
            : nullptr;
        t.expect(imported && vectorsMatch,
                 (format + " MLINE preserves every XYZ occurrence and parameter block")
                     .c_str());
        t.expect(decodedLine != nullptr
                     && decodedLine->basePoint.x == 31.0
                     && decodedLine->secPoint.z == 36.0,
                 (format + " MLINE permutation preserves following LINE")
                     .c_str());

        std::filesystem::remove(controlPath, error);
    }
}

void testMLineDxfAllocationFailure(TestContext& t) {
    const auto parseRecord = [](DRW_MLine& mline, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(
            new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return mline.parseCode(code, reader);
    };
    const auto completeParameterBlock = [&parseRecord](DRW_MLine& mline) {
        return parseRecord(mline, 41, "0.125")
            && parseRecord(mline, 75, "1")
            && parseRecord(mline, 42, "0.375")
            && mline.vertlist.size() == 1u
            && mline.vertlist.front().segParms.size() == 1u
            && mline.vertlist.front().areaFillParms.size() == 1u
            && mline.vertlist.front().segParms.front()
                == std::vector<double>{0.125}
            && mline.vertlist.front().areaFillParms.front()
                == std::vector<double>{0.375};
    };
    const auto completePendingParameterBlock = [&parseRecord](
            DRW_MLine& mline) {
        return parseRecord(mline, 41, "0.125")
            && parseRecord(mline, 75, "1")
            && parseRecord(mline, 42, "0.375");
    };

    {
        DRW_MLine mline;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(mline, 11, "1.25", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool retried = parseRecord(mline, 11, "1.25")
            && mline.vertlist.size() == 1u
            && mline.vertlist.front().position.x == 1.25;
        t.expect(rejected && failedOnce && retried,
                 "MLINE vector growth catches allocation failure and retries without losing the group");
    }

    for (long allocationFailure = 0; allocationFailure < 2;
         ++allocationFailure) {
        DRW_MLine mline;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(
            mline, 74, "1", allocationFailure);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool retried = parseRecord(mline, 74, "1")
            && completePendingParameterBlock(mline)
            && parseRecord(mline, 73, "1")
            && mline.vertlist.size() == 1u
            && mline.vertlist.front().segParms.front()
                == std::vector<double>{0.125}
            && mline.vertlist.front().areaFillParms.front()
                == std::vector<double>{0.375};
        if (!(rejected && failedOnce && retried))
            std::cerr << "MLINE pending allocation diagnostic offset="
                      << allocationFailure << " rejected=" << rejected
                      << " failedOnce=" << failedOnce << " retried="
                      << retried << " failures="
                      << materialFailedAllocations - failuresBefore << '\n';
        t.expect(rejected && failedOnce && retried,
                 "MLINE pending parameter allocation failure preserves retry state");
    }

    for (long allocationFailure = 0; allocationFailure < 3;
         ++allocationFailure) {
        DRW_MLine mline;
        const bool pending = parseRecord(mline, 74, "1");
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(
            mline, 73, "1", allocationFailure);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = mline.vertlist.empty() && mline.numLines == 0u;
        const bool retried = completePendingParameterBlock(mline)
            && parseRecord(mline, 73, "1")
            && mline.vertlist.size() == 1u
            && mline.vertlist.front().segParms.front()
                == std::vector<double>{0.125}
            && mline.vertlist.front().areaFillParms.front()
                == std::vector<double>{0.375};
        if (!(pending && rejected && failedOnce && rolledBack && retried))
            std::cerr << "MLINE attachment diagnostic offset="
                      << allocationFailure << " pending=" << pending
                      << " rejected=" << rejected << " failedOnce="
                      << failedOnce << " rolledBack=" << rolledBack
                      << " retried=" << retried << " failures="
                      << materialFailedAllocations - failuresBefore << '\n';
        t.expect(pending && rejected && failedOnce && rolledBack && retried,
                 "MLINE pending-block attachment rolls back and retries after allocation failure");
    }

    for (long allocationFailure = 0; allocationFailure < 4;
         ++allocationFailure) {
        DRW_MLine mline;
        const bool lineCount = parseRecord(mline, 73, "1");
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(
            mline, 74, "1", allocationFailure);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = mline.vertlist.empty();
        const bool retried = parseRecord(mline, 74, "1")
            && completeParameterBlock(mline);
        if (!(lineCount && rejected && failedOnce && rolledBack && retried))
            std::cerr << "MLINE known allocation diagnostic offset="
                      << allocationFailure << " lineCount=" << lineCount
                      << " rejected=" << rejected << " failedOnce="
                      << failedOnce << " rolledBack=" << rolledBack
                      << " retried=" << retried << " failures="
                      << materialFailedAllocations - failuresBefore << '\n';
        t.expect(lineCount && rejected && failedOnce && rolledBack && retried,
                 "MLINE known-line parameter setup is atomic across allocation failures");
    }

    {
        DRW_MLine mline;
        const bool setup = parseRecord(mline, 73, "1")
            && parseRecord(mline, 74, "1")
            && parseRecord(mline, 41, "0.125");
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(mline, 75, "1", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool retried = parseRecord(mline, 75, "1")
            && parseRecord(mline, 42, "0.375")
            && mline.vertlist.size() == 1u
            && mline.vertlist.front().areaFillParms.size() == 1u
            && mline.vertlist.front().areaFillParms.front()
                == std::vector<double>{0.375};
        if (!(setup && rejected && failedOnce && retried))
            std::cerr << "MLINE fill allocation diagnostic setup=" << setup
                      << " rejected=" << rejected << " failedOnce="
                      << failedOnce << " retried=" << retried << " failures="
                      << materialFailedAllocations - failuresBefore << '\n';
        t.expect(setup && rejected && failedOnce && retried,
                 "MLINE fill-vector allocation failure preserves the active segment for retry");
    }
}

void testHatchSplinePointComponentOrder(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::array<DRW_Coord, 2> controlPoints{{
        DRW_Coord(1.25, 2.5, 0.0), DRW_Coord(3.5, 4.75, 0.0)}};
    const std::array<DRW_Coord, 2> fitPoints{{
        DRW_Coord(5.125, 6.25, 0.0), DRW_Coord(7.5, 8.875, 0.0)}};
    for (const bool binary : {false, true}) {
        const std::string format = binary ? "binary" : "ASCII";
        const std::string suffix = binary ? "-binary" : "-ascii";
        const auto pathFor = [nonce, &suffix](const char* kind) {
            return std::filesystem::temp_directory_path()
                / ("libdxfrw-hatch-spline-order-" + std::to_string(nonce)
                   + suffix + "-" + kind + ".dxf");
        };
        const std::filesystem::path sourcePath = pathFor("source");
        const std::filesystem::path reorderedPath = pathFor("reordered");
        const std::filesystem::path malformedPath = pathFor("overcount");
        std::error_code error;
        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(reorderedPath, error);
        std::filesystem::remove(malformedPath, error);

        dx_data source;
        auto hatch = std::make_unique<DRW_Hatch>();
        hatch->name = "SOLID";
        auto loop = std::make_shared<DRW_HatchLoop>(0);
        loop->numedges = 1;
        auto spline = std::make_shared<DRW_Spline>();
        spline->degree = 1;
        spline->nknots = 4;
        spline->ncontrol = static_cast<int>(controlPoints.size());
        spline->nfit = static_cast<int>(fitPoints.size());
        spline->knotslist = {0.0, 0.0, 1.0, 1.0};
        for (const DRW_Coord& point : controlPoints)
            spline->controllist.push_back(
                std::make_shared<DRW_Coord>(point));
        for (const DRW_Coord& point : fitPoints)
            spline->fitlist.push_back(std::make_shared<DRW_Coord>(point));
        loop->objlist.push_back(spline);
        hatch->looplist.push_back(loop);
        source.mBlock->ent.push_back(hatch.release());
        auto* following = new DRW_Line;
        following->basePoint = {31.0, 32.0, 33.0};
        following->secPoint = {34.0, 35.0, 36.0};
        source.mBlock->ent.push_back(following);

        dx_iface writer;
        const bool exported = writer.fileExport(
            sourcePath.string(), DRW::AC1027, binary, &source, false);
        t.expect(exported, (format + " generated HATCH spline source exports")
                              .c_str());
        const bool reordered = exported && reorderFirstHatchSplinePointArrays(
            sourcePath, reorderedPath, binary, controlPoints.size(),
            fitPoints.size());
        t.expect(reordered,
                 (format + " HATCH spline control/fit arrays can be permuted")
                     .c_str());

        dx_data decoded;
        dx_iface reader;
        const bool imported = reordered
            && reader.fileImport(reorderedPath.string(), &decoded, false);
        const DRW_Hatch* decodedHatch = imported && decoded.mBlock != nullptr
                && !decoded.mBlock->ent.empty()
            ? dynamic_cast<const DRW_Hatch*>(decoded.mBlock->ent.front())
            : nullptr;
        const DRW_Spline* decodedSpline = decodedHatch != nullptr
                && decodedHatch->looplist.size() == 1u
                && decodedHatch->looplist.front() != nullptr
                && decodedHatch->looplist.front()->objlist.size() == 1u
            ? dynamic_cast<const DRW_Spline*>(
                decodedHatch->looplist.front()->objlist.front().get())
            : nullptr;
        const bool pointsMatch = decodedSpline != nullptr
            && decodedSpline->controllist.size() == controlPoints.size()
            && decodedSpline->fitlist.size() == fitPoints.size()
            && decodedSpline->knotslist
                == std::vector<double>{0.0, 0.0, 1.0, 1.0}
            && std::equal(controlPoints.cbegin(), controlPoints.cend(),
                          decodedSpline->controllist.cbegin(),
                [](const DRW_Coord& expected,
                   const std::shared_ptr<DRW_Coord>& actual) {
                    return actual && actual->x == expected.x
                        && actual->y == expected.y
                        && actual->z == expected.z;
                })
            && std::equal(fitPoints.cbegin(), fitPoints.cend(),
                          decodedSpline->fitlist.cbegin(),
                [](const DRW_Coord& expected,
                   const std::shared_ptr<DRW_Coord>& actual) {
                    return actual && actual->x == expected.x
                        && actual->y == expected.y
                        && actual->z == expected.z;
                });
        const DRW_Line* decodedLine = imported && decoded.mBlock != nullptr
                && decoded.mBlock->ent.size() == 2u
            ? dynamic_cast<const DRW_Line*>(decoded.mBlock->ent.back())
            : nullptr;
        t.expect(imported && pointsMatch,
                 (format + " HATCH spline retains exact ordinal control/fit points and knots")
                     .c_str());
        t.expect(decodedLine != nullptr
                     && decodedLine->basePoint.x == 31.0
                     && decodedLine->secPoint.z == 36.0,
                 (format + " HATCH spline permutation preserves following LINE")
                     .c_str());

        struct HatchCallbackProbe final : dx_iface {
            std::size_t callbacks {0};
            void addHatch(const DRW_Hatch*) override { ++callbacks; }
        };
        const bool malformedWritten = exported
            && duplicateFirstHatchSplineCoordinate(
                sourcePath, malformedPath, binary, 20);
        dx_data malformedData;
        HatchCallbackProbe malformedReader;
        const bool malformedImported = malformedWritten
            && malformedReader.fileImport(malformedPath.string(),
                                          &malformedData, false);
        t.expect(malformedWritten && !malformedImported
                     && malformedReader.callbacks == 0u,
                 (format + " HATCH excess control Y is refused before callback publication")
                     .c_str());

        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(reorderedPath, error);
        std::filesystem::remove(malformedPath, error);
    }
}

struct TableOwnerRecord {
    std::string kind;
    std::vector<std::pair<int, std::string>> groups;
};

// Decode framing only: no document reader can repair, create or re-parent the
// table records before these literal graph assertions see them.
bool readTableOwnerRecords(const std::filesystem::path& path, bool binary,
                           std::vector<TableOwnerRecord>& records,
                           bool retainCoordinatePresence = false,
                           bool allowWideHandles = false,
                           bool retainDictionaryEntries = false,
                           bool retainPolyfaceWireGroups = false,
                           DRW::Version binaryVersion = DRW::AC1021,
                           bool retainDictionaryOwnership = false,
                           bool retainXdataControls = false) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a";
        std::array<char, sizeof(signature)> actual{};
        stream.read(actual.data(), actual.size());
        if (!stream || !std::equal(actual.begin(), actual.end(), signature))
            return false;
        if (binaryVersion <= DRW::AC1009)
            reader = std::make_unique<dxfReaderBinaryR12>(&stream);
        else
            reader = std::make_unique<dxfReaderBinary>(&stream);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&stream);
    }
    reader->setAllowWideHandleLexemes(allowWideHandles);
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string kind = reader->getString();
            if (kind == "EOF")
                return true;
            records.push_back({kind, {}});
        } else if (!records.empty()) {
            if (retainPolyfaceWireGroups
                && ((records.back().kind == "POLYLINE" && code == 70)
                    || (records.back().kind == "VERTEX"
                        && (code == 70 || (code >= 71 && code <= 74))))) {
                // Keep the group-70 role flags and signed face indices from
                // the emitted record, before a document reader can normalize
                // them from the parent POLYLINE.
                records.back().groups.emplace_back(
                    code, std::to_string(reader->getInt32()));
            } else if (retainPolyfaceWireGroups && records.back().kind == "VERTEX"
                       && (code == 10 || code == 20 || code == 30)) {
                // Face records must carry an explicit zero location. Retain
                // its decoded numeric value directly from this wire scanner.
                records.back().groups.emplace_back(
                    code, std::to_string(reader->getDouble()));
            } else if (retainCoordinatePresence && (code == 30 || code == 31)) {
                // Presence only, not a numeric coordinate projection. Opt in
                // so graph-only callers keep their original field inventory.
                records.back().groups.emplace_back(code, "present");
            } else if (code == 77 || code == 78
                       || code == 281 || code == 282 || code == 283) {
                // Literal scalar values, before a document reader can supply
                // defaults or repair an object graph.
                records.back().groups.emplace_back(
                    code, std::to_string(reader->getInt32()));
            } else if (retainDictionaryOwnership
                       && (records.back().kind == "DICTIONARY"
                           || records.back().kind == "DICTIONARYWDFLT")
                       && code == 280) {
                // Preserve dictionary hard-owner flags literally; the
                // DICTIONARYWDFLT grammar must omit this field entirely.
                records.back().groups.emplace_back(
                    code, std::to_string(reader->getInt32()));
            } else if (retainXdataControls
                       && (code == 1002 || code == 1003)) {
                records.back().groups.emplace_back(code, reader->getString());
            } else if ((retainDictionaryEntries && (code == 3 || code == 350))
                || code == 1 || code == 2 || code == 5 || code == 105
                || code == 100 || code == 102 || code == 330 || code == 331 || code == 340 || code == 360
                || code == 1000 || code == 1001 || code == 1005)
                records.back().groups.emplace_back(code, reader->getString());
        }
    }
    return false;
}

bool readTableOwnerRecordsWithXdataControls(
    const std::filesystem::path& path, bool binary,
    std::vector<TableOwnerRecord>& records) {
    return readTableOwnerRecords(path, binary, records, false, false, false,
                                 false, DRW::AC1021, false, true);
}

void testDictionaryKeyAdmission(TestContext& t) {
    class DictionaryInterface final : public dx_iface {
    public:
        void attach(dx_data& data) { cData = &data; currentBlock = data.mBlock; }
        void writeEntities() override {
            if (withImage) {
                DRW_Image image;
                image.sizeu = image.sizev = 8;
                image.secPoint = {1, 0, 0};
                image.vVector = {0, 1, 0};
                imageWritten = dxfW->writeImage(&image, "dictionary-key-control.png") != nullptr;
            }
        }
        void writeObjects() override {
            ++objectCalls;
            before = dxfW->highWaterHandle();
            if (route == 0) written = dxfW->writeDictionary(&dictionary);
            else if (rawRoute) written = dxfW->writeRawDxfObject(&raw);
            else written = true;
            after = dxfW->highWaterHandle();
            if (!written) return;
            std::set<std::uint32_t> emitted;
            for (const auto& entry : dictionary.m_entries) {
                if (!emitted.insert(entry.m_handle).second) continue;
                DRW_Scale scale;
                scale.handle = entry.m_handle;
                scale.parentHandle = route == 2 ? 0xCu : dictionary.handle;
                scale.name = "target label " + std::to_string(entry.m_handle);
                written = dxfW->writeScale(&scale) && written;
            }
        }
        DRW_Dictionary dictionary;
        DRW_RawDxfObject raw;
        int route = 0, objectCalls = 0;
        bool written = false, withImage = false, imageWritten = true, rawRoute = false;
        std::uint32_t before = 0, after = 0;
    };
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-dictionary-keys-" + std::to_string(stamp) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    const auto contents = [&]() {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto entriesOf = [](const std::vector<TableOwnerRecord>& records,
                              const std::string& handle) {
        std::vector<std::pair<int, std::string>> entries;
        for (const auto& record : records) {
            if (record.kind != "DICTIONARY" || groupValue(record.groups, 5) != handle) continue;
            for (const auto& group : record.groups)
                if (group.first == 3 || group.first == 350 || group.first == 360)
                    entries.push_back(group);
        }
        return entries;
    };
    for (bool binary : {false, true}) {
        for (int route : {0, 1, 2}) {
            const int caseCount = route == 2 ? 8 : route == 0 ? 7 : 6;
            for (int kind = 0; kind != caseCount; ++kind) {
                const std::string cell = " route" + std::to_string(route) + " case" + std::to_string(kind)
                    + (binary ? " binary" : " ASCII");
                dx_data data;
                DictionaryInterface adapter;
                adapter.attach(data);
                adapter.route = route;
                adapter.dictionary.handle = 0x900u;
                adapter.dictionary.parentHandle = 0xCu;
                adapter.dictionary.hardOwner = 1;
                adapter.dictionary.m_entries = {{"Alpha", 0x901u}, {"Beta", 0x902u}};
                if (kind == 1) adapter.dictionary.m_entries[1].m_name = "Alpha";
                if (kind == 2) adapter.dictionary.m_entries[1].m_name = "aLPHa";
                if (kind == 3) adapter.dictionary.m_entries[1].m_handle = 0x901u;
                if (kind == 4) {
                    adapter.dictionary.m_entries[0].m_name = "É";
                    adapter.dictionary.m_entries[1].m_name = "é";
                }
                const int invalidOwnerKind = route == 0 ? 6 : 5;
                if (route != 2 && kind == invalidOwnerKind)
                    adapter.dictionary.hardOwner = 2;
                if (route == 2 && kind >= 5)
                    adapter.dictionary.m_entries[0].m_name = kind == 5 ? "acad_group" : "acad_image_dict";
                adapter.withImage = route == 2 && kind == 6;
                const auto original = adapter.dictionary;
                const std::string filename = path.string();
                dxfRW writer(filename.c_str());
                adapter.dxfW = &writer;
                const auto configure = [&]() {
                    std::vector<std::pair<std::string, std::string>> roots;
                    if (route == 2) {
                        for (const auto& entry : adapter.dictionary.m_entries)
                            roots.emplace_back(entry.m_name, writer.toHexStrHandle(entry.m_handle));
                    } else {
                        roots.emplace_back("DictionaryAlias", "900");
                    }
                    writer.setRootDictEntries(roots);
                    writer.setNamedDictObjects(route == 1 ? std::vector<DRW_Dictionary>{adapter.dictionary}
                                                          : std::vector<DRW_Dictionary>{});
                };
                configure();
                if (route == 0 && kind == 5)
                    writer.setHandleRemap({{0x901u, 0xA00u}, {0x902u, 0xA00u}});
                const bool invalid = kind == 1 || kind == 2 || kind == 3
                    || (route == 2 && (kind == 5 || kind == 6))
                    || (route == 0 && kind == 5)
                    || (route != 2 && kind == invalidOwnerKind);
                { std::ofstream output(path, std::ios::binary); output << "dictionary destination\n"; }
                const bool result = writer.write(&adapter, DRW::AC1027, binary);
                t.expect(result == !invalid, ("authored dictionary admission distinguishes unique/colliding keys and owning targets" + cell).c_str());
                t.expect(adapter.dictionary.handle == original.handle
                             && adapter.dictionary.parentHandle == original.parentHandle
                             && adapter.dictionary.m_entries[0].m_name == original.m_entries[0].m_name
                             && adapter.dictionary.m_entries[1].m_name == original.m_entries[1].m_name
                             && adapter.dictionary.m_entries[1].m_handle == original.m_entries[1].m_handle,
                         "dictionary admission preserves caller identities and key spelling");
                if (invalid) {
                    t.expect(contents() == "dictionary destination\n"
                                 && (route == 0 ? adapter.objectCalls == 1 && !adapter.written && adapter.before == adapter.after
                                                : adapter.objectCalls == 0),
                             "dictionary rejection precedes record/identity mutation and preserves destination");
                    adapter.dictionary.m_entries = {{"Alpha", 0x901u}, {"Beta", 0x902u}};
                    adapter.dictionary.hardOwner = 1;
                    writer.setHandleRemap({});
                    configure();
                    adapter.objectCalls = 0;
                    t.expect(writer.write(&adapter, DRW::AC1027, binary),
                             "corrected dictionary retries on the same writer without consumed identity");
                }
                if (result || invalid) {
                    std::vector<TableOwnerRecord> records;
                    t.expect(readTableOwnerRecords(path, binary, records, false, false, true,
                                                   false, DRW::AC1021, route != 2),
                             "dictionary admission output has complete literal framing");
                    const auto entries = entriesOf(records, route == 2 ? "C" : "900");
                    const auto& expected = adapter.dictionary.m_entries;
                    t.expect(entries.size() >= 4
                                 && entries[entries.size() - 4].second == expected[0].m_name
                                 && entries[entries.size() - 3].second == writer.toHexStrHandle(expected[0].m_handle)
                                 && entries[entries.size() - 2].second == expected[1].m_name
                                 && entries.back().second == writer.toHexStrHandle(expected[1].m_handle),
                             "literal dictionary output retains distinct original keys and target identities");
                    if (route != 2) {
                        const auto dictionary = std::find_if(records.begin(), records.end(),
                            [](const TableOwnerRecord& record) {
                                return record.kind == "DICTIONARY"
                                    && groupValue(record.groups, 5) == "900";
                            });
                        t.expect(dictionary != records.end()
                                     && groupValue(dictionary->groups, 280) == "1"
                                     && std::count_if(dictionary->groups.begin(), dictionary->groups.end(),
                                         [](const auto& group) { return group.first == 360; }) == 2,
                                 "authored dictionary emits hard-owner flag and hard-owned 360 edges literally");
                    }
                    FixtureInterface reader;
                    dx_data imported;
                    t.expect(reader.fileImport(path.string(), &imported, false) && reader.scales.size() == 2
                                 && reader.scales[0].name == "target label 2305"
                                 && reader.scales[1].name == "target label 2306",
                             ("dictionary keys remain independent of target object names" + cell).c_str());
                }
                adapter.dxfW = nullptr;
            }
        }
        // Raw carriers and tolerant imports retain repeated keys/targets and
        // mixed350/360 spelling; they are not authored-dictionary admission.
        for (int kind : {0, 1, 2}) {
            dx_data data;
            DictionaryInterface adapter;
            adapter.attach(data);
            adapter.route = 1;
            adapter.rawRoute = true;
            adapter.dictionary.handle = 0x900u;
            adapter.dictionary.m_entries = {{"Alias", 0x901u},
                {kind == 1 ? "Alias" : "Other", kind == 2 ? 0x901u : 0x902u}};
            adapter.raw.name = "DICTIONARY";
            adapter.raw.handle = 0x900u;
            adapter.raw.parentHandle = 0xCu;
            adapter.raw.groups = {{5, std::string("900")}, {330, std::string("C")},
                {100, std::string("AcDbDictionary")}, {280, 0}, {281, 1},
                {3, adapter.dictionary.m_entries[0].m_name}, {350, std::string("901")},
                {3, adapter.dictionary.m_entries[1].m_name},
                {360, kind == 2 ? std::string("901") : std::string("902")}};
            const std::string filename = path.string();
            dxfRW writer(filename.c_str());
            adapter.dxfW = &writer;
            writer.setRootDictEntries({{"RawAlias", "900"}});
            t.expect(writer.write(&adapter, DRW::AC1027, binary) && adapter.written,
                     "raw dictionary replay preserves malformed-but-bounded aliases without authored-key tightening");
            FixtureInterface reader;
            dx_data imported;
            t.expect(reader.fileImport(path.string(), &imported, false), "dictionary import remains tolerant of key/target aliases");
            const auto raw = std::find_if(reader.rawObjects.begin(), reader.rawObjects.end(),
                                         [](const auto& value) { return value.handle == 0x900u; });
            t.expect(raw != reader.rawObjects.end(), "named dictionary retains its raw companion");
            std::vector<TableOwnerRecord> records;
            t.expect(readTableOwnerRecords(path, binary, records, false, false, true), "raw dictionary framing reaches EOF");
            t.expect(entriesOf(records, "900") == std::vector<std::pair<int, std::string>>{
                         {3, adapter.dictionary.m_entries[0].m_name}, {350, "901"},
                         {3, adapter.dictionary.m_entries[1].m_name}, {360, kind == 2 ? "901" : "902"}},
                     "raw dictionary keys, cardinality and mixed ownership codes remain exact");
            adapter.dxfW = nullptr;
        }
        // Typed import/write retains each source edge code per key, independent
        // of flag 280 and entry order. Both source code pairs are authored in
        // memory, and the scratch output is removed by this test's cleanup.
        for (int hardOwner : {0, 1}) {
            for (bool reverseEntries : {false, true}) {
                const std::array<std::string, 2> keys = reverseEntries
                    ? std::array<std::string, 2>{{"Beta", "Alpha"}}
                    : std::array<std::string, 2>{{"Alpha", "Beta"}};
                const std::array<std::uint32_t, 2> handles = reverseEntries
                    ? std::array<std::uint32_t, 2>{{0x902u, 0x901u}}
                    : std::array<std::uint32_t, 2>{{0x901u, 0x902u}};
                const std::array<int, 2> codes = reverseEntries
                    ? std::array<int, 2>{{360, 350}}
                    : std::array<int, 2>{{350, 360}};

                dx_data sourceData;
                DictionaryInterface sourceAdapter;
                sourceAdapter.attach(sourceData);
                sourceAdapter.route = 1;
                sourceAdapter.rawRoute = true;
                sourceAdapter.dictionary.handle = 0x900u;
                sourceAdapter.dictionary.parentHandle = 0xCu;
                sourceAdapter.dictionary.hardOwner = hardOwner;
                for (std::size_t i = 0; i < keys.size(); ++i)
                    sourceAdapter.dictionary.m_entries.push_back(
                        {keys[i], handles[i]});
                sourceAdapter.raw.name = "DICTIONARY";
                sourceAdapter.raw.handle = 0x900u;
                sourceAdapter.raw.parentHandle = 0xCu;
                sourceAdapter.raw.groups = {
                    {5, std::string("900")}, {330, std::string("C")},
                    {100, std::string("AcDbDictionary")},
                    {280, hardOwner}, {281, 1}};
                for (std::size_t i = 0; i < keys.size(); ++i) {
                    sourceAdapter.raw.groups.emplace_back(3, keys[i]);
                    sourceAdapter.raw.groups.emplace_back(
                        codes[i], handles[i] == 0x901u
                            ? std::string("901") : std::string("902"));
                }

                const std::string filename = path.string();
                dxfRW sourceWriter(filename.c_str());
                sourceAdapter.dxfW = &sourceWriter;
                sourceWriter.setRootDictEntries({{"MixedAlias", "900"}});
                const bool sourceWritten =
                    sourceWriter.write(&sourceAdapter, DRW::AC1027, binary);
                t.expect(sourceWritten && sourceAdapter.written,
                    "generated mixed-code DICTIONARY source writes in ASCII/Binary");
                sourceAdapter.dxfW = nullptr;
                if (!sourceWritten)
                    continue;

                FixtureInterface sourceReader;
                dx_data imported;
                const bool importedSource =
                    sourceReader.fileImport(path.string(), &imported, false);
                const auto parsedDictionary = std::find_if(
                    sourceReader.dictionaries.begin(),
                    sourceReader.dictionaries.end(),
                    [](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == 0x900u;
                    });
                const auto parsedCode = [](int code) {
                    return code == 350
                        ? DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
                        : DRW_Dictionary::Entry::DxfHandleCode::HardOwner;
                };
                t.expect(importedSource
                             && parsedDictionary != sourceReader.dictionaries.end()
                             && parsedDictionary->hardOwner == hardOwner
                             && parsedDictionary->m_entries.size() == keys.size()
                             && parsedDictionary->m_entries[0].m_name == keys[0]
                             && parsedDictionary->m_entries[0].m_handle == handles[0]
                             && parsedDictionary->m_entries[0].m_dxfHandleCode
                                 == parsedCode(codes[0])
                             && parsedDictionary->m_entries[1].m_name == keys[1]
                             && parsedDictionary->m_entries[1].m_handle == handles[1]
                             && parsedDictionary->m_entries[1].m_dxfHandleCode
                                 == parsedCode(codes[1]),
                    "typed DICTIONARY import retains mixed per-key codes independently of flag 280");
                if (parsedDictionary == sourceReader.dictionaries.end())
                    continue;

                DRW_Dictionary copied(*parsedDictionary);
                DRW_Dictionary assigned;
                assigned = copied;
                t.expect(assigned.m_entries.size() == keys.size()
                             && assigned.m_entries[0].m_dxfHandleCode
                                 == parsedCode(codes[0])
                             && assigned.m_entries[1].m_dxfHandleCode
                                 == parsedCode(codes[1]),
                    "dictionary entry-code metadata survives copy and assignment");

                dx_data outputData;
                DictionaryInterface outputAdapter;
                outputAdapter.attach(outputData);
                outputAdapter.route = 0;
                outputAdapter.dictionary = assigned;
                dxfRW outputWriter(filename.c_str());
                outputAdapter.dxfW = &outputWriter;
                outputWriter.setRootDictEntries({{"MixedAlias", "900"}});
                const bool outputWritten =
                    outputWriter.write(&outputAdapter, DRW::AC1027, binary);
                t.expect(outputWritten && outputAdapter.written,
                    "typed mixed-code DICTIONARY rewrites in ASCII/Binary");
                outputAdapter.dxfW = nullptr;
                if (!outputWritten)
                    continue;

                std::vector<TableOwnerRecord> records;
                const bool framed = readTableOwnerRecords(
                    path, binary, records, false, false, true, false,
                    DRW::AC1021, true);
                std::vector<std::pair<int, std::string>> expected;
                for (std::size_t i = 0; i < keys.size(); ++i) {
                    expected.emplace_back(3, keys[i]);
                    expected.emplace_back(codes[i],
                        outputWriter.toHexStrHandle(handles[i]));
                }
                const auto emittedDictionary = std::find_if(
                    records.begin(), records.end(),
                    [](const TableOwnerRecord& record) {
                        return record.kind == "DICTIONARY"
                            && groupValue(record.groups, 5) == "900";
                    });
                t.expect(framed && entriesOf(records, "900") == expected
                             && emittedDictionary != records.end()
                             && groupValue(emittedDictionary->groups, 280)
                                 == std::to_string(hardOwner),
                    "literal round trip preserves keyed 350/360 pairs and flag 280");

                FixtureInterface outputReader;
                dx_data outputImported;
                const bool readback = outputReader.fileImport(
                    path.string(), &outputImported, false);
                const auto readbackDictionary = std::find_if(
                    outputReader.dictionaries.begin(),
                    outputReader.dictionaries.end(),
                    [](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == 0x900u;
                    });
                t.expect(readback && readbackDictionary
                             != outputReader.dictionaries.end()
                             && readbackDictionary->m_entries.size() == keys.size()
                             && readbackDictionary->m_entries[0].m_name == keys[0]
                             && readbackDictionary->m_entries[0].m_handle == handles[0]
                             && readbackDictionary->m_entries[0].m_dxfHandleCode
                                 == parsedCode(codes[0])
                             && readbackDictionary->m_entries[1].m_name == keys[1]
                             && readbackDictionary->m_entries[1].m_handle == handles[1]
                             && readbackDictionary->m_entries[1].m_dxfHandleCode
                                 == parsedCode(codes[1])
                             && outputReader.scales.size() == keys.size(),
                    "semantic dictionary target identity survives mixed-code output readback");

                dx_data namedOutputData;
                DictionaryInterface namedOutputAdapter;
                namedOutputAdapter.attach(namedOutputData);
                namedOutputAdapter.route = 1;
                namedOutputAdapter.dictionary = assigned;
                dxfRW namedOutputWriter(filename.c_str());
                namedOutputAdapter.dxfW = &namedOutputWriter;
                namedOutputWriter.setRootDictEntries({{"MixedAlias", "900"}});
                namedOutputWriter.setNamedDictObjects({assigned});
                const bool namedOutputWritten = namedOutputWriter.write(
                    &namedOutputAdapter, DRW::AC1027, binary);
                t.expect(namedOutputWritten && namedOutputAdapter.written,
                    "named-dictionary mixed-code output writes in ASCII/Binary");
                namedOutputAdapter.dxfW = nullptr;
                if (namedOutputWritten) {
                    std::vector<TableOwnerRecord> namedRecords;
                    const bool namedFramed = readTableOwnerRecords(
                        path, binary, namedRecords, false, false, true, false,
                        DRW::AC1021, true);
                    const auto namedDictionary = std::find_if(
                        namedRecords.begin(), namedRecords.end(),
                        [](const TableOwnerRecord& record) {
                            return record.kind == "DICTIONARY"
                                && groupValue(record.groups, 5) == "900";
                        });
                    t.expect(namedFramed
                                 && entriesOf(namedRecords, "900") == expected
                                 && namedDictionary != namedRecords.end()
                                 && groupValue(namedDictionary->groups, 280)
                                     == std::to_string(hardOwner),
                        "named-dictionary writer preserves per-key edge codes and flag 280");
                }
            }
        }
    }
}

void testDictionaryWithDefaultWriter(TestContext& t) {
    std::string sourceDxf =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nDICTIONARYWDFLT\n5\n900\n330\nC\n"
        "100\nAcDbDictionary\n281\n2\n"
        "3\nCHILD_A\n350\n901\n3\nCHILD_B\n350\n903\n"
        "100\nAcDbDictionaryWithDefault\n340\n902\n"
        "0\nENDSEC\n0\nEOF\n";
    dx_data sourceData;
    dx_iface sourceInterface;
    sourceInterface.cData = &sourceData;
    dxfRW sourceReader("dictionary-with-default-source");
    t.expect(sourceReader.readAscii(&sourceInterface, true, sourceDxf)
                 && sourceData.dictionaryWithDefaults.size() == 1u
                 && sourceData.dictionaryWithDefaults.front().hasCompleteDxfPayload(),
             "generated DICTIONARYWDFLT source has complete owned typed payload");
    if (sourceData.dictionaryWithDefaults.size() != 1u)
        return;

    class DictionaryWithDefaultWriter final : public dx_iface {
    public:
        DRW_DictionaryWithDefault value;
        DRW_AcDbPlaceholder placeholder;
        bool wrote {false};
        void writeObjects() override {
            wrote = dxfW->writeDictionaryWithDefault(&value)
                && dxfW->writeAcDbPlaceholder(&placeholder);
        }
    };

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-dictionary-with-default-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    const std::map<std::uint32_t, std::uint32_t> remap{
        {0x900u, 0xA00u}, {0x901u, 0xB00u},
        {0x902u, 0xC00u}, {0x903u, 0xB01u}};
    const std::array<DRW::Version, 3> versions{{
        DRW::AC1014, DRW::AC1015, DRW::AC1027}};

    for (const DRW::Version version : versions) {
        for (const bool binary : {false, true}) {
            DictionaryWithDefaultWriter adapter;
            adapter.value = sourceData.dictionaryWithDefaults.front();
            adapter.value.parentHandle = 0xCu;
            adapter.value.cloning = version == DRW::AC1014 ? 0 : 2;
            adapter.placeholder.handle = 0x902u;
            adapter.placeholder.parentHandle = 0x900u;
            adapter.placeholder.reactorHandles = {0x900u};
            dx_data outputData;
            adapter.cData = &outputData;
            adapter.currentBlock = outputData.mBlock;
            const std::string filename = path.string();
            dxfRW writer(filename.c_str());
            DRW_Class dictionaryClass;
            const bool foundClass = dxfRW::dxfClassForRecordName(
                "DICTIONARYWDFLT", dictionaryClass);
            DRW_Class placeholderClass;
            const bool foundPlaceholderClass = dxfRW::dxfClassForRecordName(
                "ACDBPLACEHOLDER", placeholderClass);
            dictionaryClass.instanceCount = 1;
            placeholderClass.instanceCount = 1;
            writer.setDxfClasses({dictionaryClass, placeholderClass});
            writer.setHandleRemap(remap);
            adapter.dxfW = &writer;
            const bool emitted = foundClass && foundPlaceholderClass
                && writer.write(&adapter, version, binary) && adapter.wrote;
            t.expect(emitted, "typed DICTIONARYWDFLT writes in generated ASCII/Binary profile");
            adapter.dxfW = nullptr;
            if (!emitted)
                continue;

            std::vector<TableOwnerRecord> records;
            const bool wireComplete = readTableOwnerRecords(
                path, binary, records, false, false, true, false, version, true);
            const auto record = std::find_if(records.begin(), records.end(),
                [](const TableOwnerRecord& candidate) {
                    return candidate.kind == "DICTIONARYWDFLT"
                        && groupValue(candidate.groups, 5) == "A00";
                });
            const auto placeholderRecord = std::find_if(
                records.begin(), records.end(), [](const TableOwnerRecord& candidate) {
                    return candidate.kind == "ACDBPLACEHOLDER"
                        && groupValue(candidate.groups, 5) == "C00";
                });
            t.expect(wireComplete && record != records.end()
                         && placeholderRecord != records.end(),
                     "typed DICTIONARYWDFLT wire record is framed and remapped");
            if (record == records.end() || placeholderRecord == records.end())
                continue;

            const std::vector<std::pair<int, std::string>> expectedEntries{
                {3, "CHILD_A"}, {350, "B00"},
                {3, "CHILD_B"}, {350, "B01"}};
            std::vector<std::pair<int, std::string>> actualEntries;
            for (const auto& group : record->groups)
                if (group.first == 3 || group.first == 350)
                    actualEntries.push_back(group);
            std::vector<std::string> placeholderReactorMarkers;
            std::vector<std::string> placeholder330References;
            for (const auto& group : placeholderRecord->groups) {
                if (group.first == 102)
                    placeholderReactorMarkers.push_back(group.second);
                else if (group.first == 330)
                    placeholder330References.push_back(group.second);
            }
            const auto baseSubclass = std::find(record->groups.begin(), record->groups.end(),
                std::make_pair(100, std::string("AcDbDictionary")));
            const auto defaultSubclass = std::find(record->groups.begin(), record->groups.end(),
                std::make_pair(100, std::string("AcDbDictionaryWithDefault")));
            const auto defaultPointer = std::find(record->groups.begin(), record->groups.end(),
                std::make_pair(340, std::string("C00")));
            const auto cloneFlag = std::find(record->groups.begin(), record->groups.end(),
                std::make_pair(281, std::string("2")));
            t.expect(groupValue(record->groups, 330) == "C"
                         && actualEntries == expectedEntries
                         && baseSubclass < defaultSubclass
                         && defaultSubclass < defaultPointer
                         && std::none_of(record->groups.begin(), record->groups.end(),
                             [](const auto& group) { return group.first == 280; })
                         && ((version == DRW::AC1014) == (cloneFlag == record->groups.end()))
                         && groupValue(placeholderRecord->groups, 330) == "A00"
                         && placeholderReactorMarkers
                            == std::vector<std::string>{"{ACAD_REACTORS", "}"}
                         && placeholder330References
                            == std::vector<std::string>{"A00", "A00"}
                         && std::none_of(placeholderRecord->groups.begin(),
                             placeholderRecord->groups.end(), [](const auto& group) {
                                 return group.first == 100 || group.first == 340;
                             }),
                     "wire uses 350 children, 340 default, rooted placeholder owner, and versioned fields");

            FixtureInterface rereader;
            dx_data reopened;
            const bool parsed = rereader.fileImport(path.string(), &reopened, false);
            const auto rawPlaceholder = std::find_if(
                rereader.rawObjects.begin(), rereader.rawObjects.end(),
                [](const DRW_RawDxfObject& object) {
                    return object.name == "ACDBPLACEHOLDER"
                        && object.handle == 0xC00u;
                });
            const auto customDictionary = std::find_if(
                reopened.dictionaryWithDefaults.begin(), reopened.dictionaryWithDefaults.end(),
                [](const DRW_DictionaryWithDefault& item) { return item.handle == 0xA00u; });
            const std::size_t expectedCount = version == DRW::AC1014 ? 1u : 2u;
            t.expect(parsed && reopened.dictionaryWithDefaults.size() == expectedCount
                         && customDictionary != reopened.dictionaryWithDefaults.end()
                         && customDictionary->hasCompleteDxfPayload()
                         && customDictionary->parentHandle == 0xCu
                         && customDictionary->m_entries.size() == 2u
                         && customDictionary->m_entries[0].m_handle == 0xB00u
                         && customDictionary->m_entries[1].m_handle == 0xB01u
                         && customDictionary->m_defaultEntryHandle == 0xC00u
                         && customDictionary->cloning
                             == (version == DRW::AC1014 ? 0 : 2)
                         && rawPlaceholder != rereader.rawObjects.end()
                         && rawPlaceholder->parentHandle == 0xA00u,
                     "typed WDFLT and raw placeholder preserve the remapped default edge and owner");

            dx_data adapterImported;
            dx_iface adapterReader;
            const bool adapterParsed = adapterReader.fileImport(
                path.string(), &adapterImported, false);
            const auto graphMatches = [&](const dx_data& imported) {
                if (!imported.hasSingleSuccessfulDictionaryDefaultImport()
                    || imported.dictionaryWithDefaults.size() != expectedCount
                    || imported.rawDictionaryWithDefaults.size() != expectedCount
                    || imported.rawPlaceholders.size() != expectedCount)
                    return false;
                const auto typedMatches = [&](std::uint32_t handle, std::uint32_t parent,
                                              std::uint32_t target, const char* entryName) {
                    const auto count = std::count_if(imported.dictionaryWithDefaults.begin(),
                        imported.dictionaryWithDefaults.end(), [&](const DRW_DictionaryWithDefault& item) {
                            if (item.handle != handle) return false;
                            if (item.parentHandle != parent || item.m_defaultEntryHandle != target
                                || !item.hasCompleteDxfPayload()) return false;
                            if (entryName == nullptr)
                                return item.m_entries.size() == 2u
                                    && item.m_entries[0].m_name == "CHILD_A"
                                    && item.m_entries[0].m_handle == 0xB00u
                                    && item.m_entries[1].m_name == "CHILD_B"
                                    && item.m_entries[1].m_handle == 0xB01u;
                            return item.m_entries.size() == 1u
                                && item.m_entries.front().m_name == entryName
                                && item.m_entries.front().m_handle == target;
                        });
                    return count == 1;
                };
                const auto rawMatches = [](const auto& records,
                                           std::uint32_t handle, std::uint32_t parent) {
                    return std::count_if(records.begin(), records.end(),
                        [&](const DRW_RawDxfObject& item) {
                            return item.handle == handle && item.parentHandle == parent;
                        }) == 1;
                };
                if (!typedMatches(0xA00u, 0xCu, 0xC00u, nullptr)
                    || !rawMatches(imported.rawDictionaryWithDefaults, 0xA00u, 0xCu)
                    || !rawMatches(imported.rawPlaceholders, 0xC00u, 0xA00u))
                    return false;
                if (version == DRW::AC1014) return true;
                const auto rootCount = std::count_if(
                    imported.namedObjectDictionary.m_entries.begin(),
                    imported.namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "ACAD_PLOTSTYLENAME" && entry.m_handle == 0xEu;
                    });
                return imported.hasNamedObjectDictionary
                    && imported.namedObjectDictionary.handle == 0xCu
                    && rootCount == 1
                    && typedMatches(0xEu, 0xCu, 0xFu, "Normal")
                    && rawMatches(imported.rawDictionaryWithDefaults, 0xEu, 0xCu)
                    && rawMatches(imported.rawPlaceholders, 0xFu, 0xEu);
            };
            t.expect(adapterParsed && graphMatches(adapterImported),
                     "production adapter retains the custom and generated default graphs with one-import identity evidence");
            for (const std::uint32_t dictionaryHandle : {0xA00u, 0xEu}) {
                if (dictionaryHandle == 0xEu && version == DRW::AC1014) continue;
                const auto dictionary = std::find_if(
                    adapterImported.dictionaryWithDefaults.begin(), adapterImported.dictionaryWithDefaults.end(),
                    [dictionaryHandle](const DRW_DictionaryWithDefault& item) {
                        return item.handle == dictionaryHandle;
                    });
                if (dictionary == adapterImported.dictionaryWithDefaults.end()
                    || dictionary->m_entries.empty()) {
                    t.expect(false, "selected default graph has a mutable entry for its negative control");
                    continue;
                }
                ++dictionary->m_entries.front().m_handle;
                t.expect(adapterImported.hasSingleSuccessfulDictionaryDefaultImport()
                             && !graphMatches(adapterImported),
                         "default graph check rejects a changed selected entry");
                --dictionary->m_entries.front().m_handle;
                t.expect(graphMatches(adapterImported),
                         "default graph check accepts the restored selected entry");
            }
            auto selectedPlaceholder = std::find_if(
                adapterImported.rawPlaceholders.begin(), adapterImported.rawPlaceholders.end(),
                [](const DRW_RawDxfObject& item) { return item.handle == 0xC00u; });
            if (adapterParsed && selectedPlaceholder != adapterImported.rawPlaceholders.end()) {
                ++selectedPlaceholder->parentHandle;
                t.expect(!adapterImported.hasSingleSuccessfulDictionaryDefaultImport(),
                         "default-placeholder evidence rejects mismatched source owner");
                --selectedPlaceholder->parentHandle;
                adapterImported.rawPlaceholders.push_back(*selectedPlaceholder);
                t.expect(!adapterImported.hasSingleSuccessfulDictionaryDefaultImport(),
                         "default-placeholder evidence rejects duplicate raw identity");
            }
        }
    }

    // The specialized DXF record has no group-280 carrier, and R14 has no
    // group-281 carrier. Each loss boundary must refuse atomically, then allow
    // the same writer/model to retry after its source state is corrected.
    for (const int refusal : {0, 1, 2}) {
        const std::string filename = path.string();
        dxfRW retryWriter(filename.c_str());
        DRW_Class dictionaryClass;
        const bool foundClass = dxfRW::dxfClassForRecordName(
            "DICTIONARYWDFLT", dictionaryClass);
        DRW_Class placeholderClass;
        const bool foundPlaceholderClass = dxfRW::dxfClassForRecordName(
            "ACDBPLACEHOLDER", placeholderClass);
        dictionaryClass.instanceCount = 1;
        placeholderClass.instanceCount = 1;
        retryWriter.setDxfClasses({dictionaryClass, placeholderClass});
        retryWriter.setHandleRemap(remap);
        DictionaryWithDefaultWriter retryAdapter;
        retryAdapter.value = sourceData.dictionaryWithDefaults.front();
        retryAdapter.value.parentHandle = 0xCu;
        retryAdapter.placeholder.handle = 0x902u;
        retryAdapter.placeholder.parentHandle = 0x900u;
        const DRW::Version targetVersion = refusal == 1
            ? DRW::AC1014 : DRW::AC1027;
        if (refusal == 0) {
            retryAdapter.value.hardOwner = 1;
        } else if (refusal == 1) {
            retryAdapter.value.cloning = 2;
        } else {
            retryAdapter.value.hardOwner = 0;
            retryAdapter.value.cloning = 6;
        }
        dx_data retryData;
        retryAdapter.cData = &retryData;
        retryAdapter.currentBlock = retryData.mBlock;
        retryAdapter.dxfW = &retryWriter;
        {
            std::ofstream sentinel(path, std::ios::binary | std::ios::trunc);
            sentinel << "existing destination sentinel\n";
        }
        const bool rejected = !retryWriter.write(
            &retryAdapter, targetVersion, false);
        std::ifstream sentinel(path, std::ios::binary);
        const std::string preserved(std::istreambuf_iterator<char>(sentinel), {});
        t.expect(foundClass && foundPlaceholderClass && rejected && !retryAdapter.wrote
                     && preserved == "existing destination sentinel\n",
                 refusal == 0
                     ? "DICTIONARYWDFLT refuses hard-owner state without group 280"
                     : refusal == 1
                         ? "R14 refuses non-default cloning without group 281"
                         : "DICTIONARYWDFLT refuses cloning values outside the DXF enum");
        retryAdapter.value.hardOwner = 0;
        if (refusal == 1)
            retryAdapter.value.cloning = 0;
        else if (refusal == 2)
            retryAdapter.value.cloning = 2;
        retryAdapter.wrote = false;
        t.expect(retryWriter.write(&retryAdapter, targetVersion, false)
                     && retryAdapter.wrote,
                 "corrected DICTIONARYWDFLT retries on same writer without consumed identity");
        retryAdapter.dxfW = nullptr;
    }

    const std::string placeholderPath = path.string();
    dxfRW placeholderRetryWriter(placeholderPath.c_str());
    DRW_Class dictionaryClass;
    DRW_Class placeholderClass;
    const bool foundClasses = dxfRW::dxfClassForRecordName(
        "DICTIONARYWDFLT", dictionaryClass)
        && dxfRW::dxfClassForRecordName("ACDBPLACEHOLDER", placeholderClass);
    dictionaryClass.instanceCount = 1;
    placeholderClass.instanceCount = 1;
    placeholderRetryWriter.setDxfClasses({dictionaryClass, placeholderClass});
    placeholderRetryWriter.setHandleRemap(remap);
    DictionaryWithDefaultWriter placeholderRetry;
    placeholderRetry.value = sourceData.dictionaryWithDefaults.front();
    placeholderRetry.value.parentHandle = 0xCu;
    placeholderRetry.placeholder.handle = 0x902u;
    placeholderRetry.placeholder.parentHandle = 0;
    dx_data placeholderRetryData;
    placeholderRetry.cData = &placeholderRetryData;
    placeholderRetry.currentBlock = placeholderRetryData.mBlock;
    placeholderRetry.dxfW = &placeholderRetryWriter;
    {
        std::ofstream sentinel(path, std::ios::binary | std::ios::trunc);
        sentinel << "existing destination sentinel\n";
    }
    const bool placeholderRejected = !placeholderRetryWriter.write(
        &placeholderRetry, DRW::AC1027, false);
    std::ifstream placeholderSentinel(path, std::ios::binary);
    const std::string placeholderPreserved(
        std::istreambuf_iterator<char>(placeholderSentinel), {});
    t.expect(foundClasses && placeholderRejected && !placeholderRetry.wrote
                 && placeholderPreserved == "existing destination sentinel\n",
             "ownerless PLACEHOLDER refuses transactionally after staged WDFLT parent");
    placeholderRetry.placeholder.parentHandle = 0x900u;
    placeholderRetry.wrote = false;
    t.expect(placeholderRetryWriter.write(&placeholderRetry, DRW::AC1027, false)
                 && placeholderRetry.wrote,
             "corrected placeholder owner permits same-writer WDFLT graph retry");
    placeholderRetry.dxfW = nullptr;

    dx_data syntheticDwgEvidence;
    syntheticDwgEvidence.importGeneration = 1;
    syntheticDwgEvidence.sourceFormat = dx_source_format::DWG;
    syntheticDwgEvidence.sourceVersion = DRW::AC1027;
    syntheticDwgEvidence.dwgReadOutcome.attempted = true;
    syntheticDwgEvidence.dwgReadOutcome.operationSucceeded = true;
    syntheticDwgEvidence.dwgReadOutcome.sourceVersion = DRW::AC1027;
    auto& dwgReceipt = syntheticDwgEvidence.dictionaryDefaultImport;
    dwgReceipt.generation = 1;
    dwgReceipt.sourceFormat = dx_source_format::DWG;
    dwgReceipt.sourceVersion = DRW::AC1027;
    dwgReceipt.dictionaryWithDefaultRange = {0u, 1u};
    dwgReceipt.placeholderRange = {0u, 1u};
    dwgReceipt.successful = true;
    DRW_DictionaryWithDefault typedDefault;
    typedDefault.handle = 0x900u;
    typedDefault.parentHandle = 0xCu;
    typedDefault.m_defaultEntryHandle = 0x901u;
    syntheticDwgEvidence.dictionaryWithDefaults.push_back(typedDefault);
    DRW_AcDbPlaceholder typedPlaceholder;
    typedPlaceholder.handle = 0x901u;
    typedPlaceholder.parentHandle = 0x900u;
    syntheticDwgEvidence.placeholders.push_back(typedPlaceholder);
    t.expect(syntheticDwgEvidence.hasSingleSuccessfulDictionaryDefaultImport(),
             "DWG-origin typed callbacks admit only the exact default-placeholder owner edge");
    syntheticDwgEvidence.placeholders.front().parentHandle++;
    t.expect(!syntheticDwgEvidence.hasSingleSuccessfulDictionaryDefaultImport(),
             "DWG-origin dictionary-default receipt rejects wrong placeholder owner");
}

struct ImageDefPixelSizeWireSlot {
    std::size_t begin {0};
    std::size_t end {0};
    std::vector<int> codes;
    bool foundXdataAppId {false};
    bool foundXdataString {false};
};

bool readAsciiDxfLine(const std::string& bytes, std::size_t& offset,
                      std::string_view& line) {
    if (offset >= bytes.size())
        return false;
    const std::size_t lineEnd = bytes.find('\n', offset);
    if (lineEnd == std::string::npos)
        return false;
    std::size_t contentEnd = lineEnd;
    if (contentEnd > offset && bytes[contentEnd - 1u] == '\r')
        --contentEnd;
    line = std::string_view(bytes.data() + offset, contentEnd - offset);
    offset = lineEnd + 1u;
    return true;
}

bool parseAsciiDxfGroupCode(std::string_view line, int& code) {
    std::size_t begin = 0;
    while (begin < line.size()
        && (line[begin] == ' ' || line[begin] == '\t'))
        ++begin;
    std::size_t end = line.size();
    while (end > begin
        && (line[end - 1u] == ' ' || line[end - 1u] == '\t'))
        --end;
    if (begin == end)
        return false;
    const auto parsed = std::from_chars(
        line.data() + begin, line.data() + end, code);
    return parsed.ec == std::errc{} && parsed.ptr == line.data() + end;
}

bool locateAsciiImageDefPixelSizeWireSlot(
        const std::string& bytes, ImageDefPixelSizeWireSlot& slot) {
    std::size_t offset = 0;
    std::string recordName;
    bool foundDefinition = false;
    bool foundPixelSize = false;
    while (offset < bytes.size()) {
        const std::size_t begin = offset;
        std::string_view codeLine;
        std::string_view valueLine;
        if (!readAsciiDxfLine(bytes, offset, codeLine)
            || !readAsciiDxfLine(bytes, offset, valueLine))
            return false;
        int code = 0;
        if (!parseAsciiDxfGroupCode(codeLine, code))
            return false;
        if (code == 0) {
            recordName.assign(valueLine.data(), valueLine.size());
            foundDefinition = foundDefinition || recordName == "IMAGEDEF";
            continue;
        }
        if (recordName != "IMAGEDEF")
            continue;
        if (code == 1001)
            slot.foundXdataAppId = true;
        else if (code == 1000)
            slot.foundXdataString = true;
        if (code != 12 && code != 21)
            continue;
        slot.codes.push_back(code);
        if (!foundPixelSize) {
            slot.begin = begin;
            slot.end = offset;
            foundPixelSize = true;
        }
    }
    return foundDefinition;
}

bool binaryDxfGroupHasStringValue(int code) {
    return (code >= 0 && code <= 9) || (code >= 100 && code <= 102)
        || code == 105 || (code >= 300 && code <= 309)
        || (code >= 320 && code <= 369) || (code >= 390 && code <= 399)
        || (code >= 410 && code <= 419) || (code >= 430 && code <= 439)
        || (code >= 470 && code <= 481) || code == 999
        || (code >= 1000 && code <= 1003)
        || code == 1005;
}

bool binaryDxfGroupHasDoubleValue(int code) {
    return (code >= 10 && code <= 59) || (code >= 110 && code <= 149)
        || (code >= 210 && code <= 239) || (code >= 460 && code <= 469)
        || (code >= 1010 && code <= 1059);
}

bool binaryDxfGroupHasInt16Value(int code) {
    return (code >= 60 && code <= 79) || (code >= 170 && code <= 179)
        || (code >= 270 && code <= 289) || (code >= 370 && code <= 389)
        || (code >= 400 && code <= 409) || (code >= 1060 && code <= 1070);
}

bool binaryDxfGroupHasInt32Value(int code) {
    return (code >= 90 && code <= 99) || (code >= 420 && code <= 429)
        || (code >= 440 && code <= 459) || code == 1071;
}

bool skipBinaryDxfGroupValue(const std::string& bytes, int code,
                             std::size_t& offset,
                             std::string_view& stringValue,
                             bool contextByteInteger = false) {
    if (binaryDxfGroupHasStringValue(code)) {
        const std::size_t terminator = bytes.find('\0', offset);
        if (terminator == std::string::npos)
            return false;
        stringValue = std::string_view(bytes.data() + offset,
                                       terminator - offset);
        offset = terminator + 1u;
        return true;
    }
    if (code == 310 || (code >= 310 && code <= 319) || code == 1004) {
        if (offset >= bytes.size())
            return false;
        const std::size_t length = static_cast<unsigned char>(bytes[offset]);
        ++offset;
        if (length > bytes.size() - offset)
            return false;
        offset += length;
        return true;
    }

    std::size_t length = 0;
    if (binaryDxfGroupHasDoubleValue(code)
        || (code >= 160 && code <= 169))
        length = 8u;
    else if (binaryDxfGroupHasInt16Value(code))
        length = 2u;
    else if (binaryDxfGroupHasInt32Value(code))
        length = 4u;
    else if (code >= 290 && code <= 299)
        length = 1u;
    else
        return false;
    if (contextByteInteger)
        length = 1u;
    if (length > bytes.size() - offset)
        return false;
    offset += length;
    return true;
}

bool readLegacyMTextWire(const std::string& bytes, bool binary,
                        const std::array<std::uint32_t, 3>& expectedHandles,
                        LegacyMTextWireProof& proof) {
    // Scoped literal observer for the authored R2000 four-entity fixture,
    // not a general DXF parser. Reuse only test-owned lexical/width helpers.
    proof = {};
    constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
    if (binary && (bytes.size() < 22u || bytes.compare(0, 22u, signature, 22u) != 0))
        return false;
    struct Value { int code; std::string text; double number {0.0}; };
    std::vector<Value> xdata;
    const std::array<std::string, 4> types {{"MTEXT", "LINE", "MTEXT", "MTEXT"}};
    const std::array<std::string, 4> texts {{"legacy-head", "", "legacy-2", "legacy-3"}};
    std::array<bool, 4> hasOwner {}, hasText {};
    std::array<bool, 6> hasCoordinate {};
    const std::array<int, 6> coordinates {{10, 20, 30, 11, 21, 31}};
    std::size_t offset = binary ? 22u : 0u, count = 0u, current = 4u;
    std::string section, recordName;
    bool expectSection = false, sawEntities = false, sawEof = false;
    while (offset < bytes.size()) {
        LegacyMTextWireSpan span;
        span.begin = offset;
        int code = 0;
        std::string_view value;
        if (binary) {
            if (bytes.size() - offset < 2u) return false;
            code = static_cast<unsigned char>(bytes[offset])
                | (static_cast<int>(static_cast<unsigned char>(bytes[offset + 1u])) << 8);
            offset += 2u;
            span.valueBegin = offset;
            const bool contextByteInteger = section == "OBJECTS"
                && ((recordName == "DICTIONARY"
                     && (code == 280 || code == 281))
                    || (recordName == "XRECORD"
                        && code >= 280 && code <= 289));
            if (!skipBinaryDxfGroupValue(
                    bytes, code, offset, value, contextByteInteger)) return false;
            span.valueEnd = value.empty() ? offset : span.valueBegin + value.size();
        } else {
            std::string_view codeLine;
            if (!readAsciiDxfLine(bytes, offset, codeLine)
                || !parseAsciiDxfGroupCode(codeLine, code)) return false;
            span.valueBegin = offset;
            if (!readAsciiDxfLine(bytes, offset, value)) return false;
            span.valueEnd = span.valueBegin + value.size();
        }
        span.end = offset;
        if (code == 0) {
            current = 4u;
            if (value == "SECTION") {
                recordName.clear();
                if (expectSection || !section.empty()) return false;
                expectSection = true;
            } else if (value == "ENDSEC") {
                recordName.clear();
                if (expectSection || section.empty()) return false;
                section.clear();
            } else if (value == "EOF") {
                sawEof = !expectSection && section.empty() && offset == bytes.size();
                break;
            } else if (section == "ENTITIES") {
                if (count == types.size() || value != types[count]) return false;
                recordName.assign(value);
                current = count++;
            } else {
                recordName.assign(value);
            }
            continue;
        }
        if (expectSection) {
            if (code != 2 || value.empty()) return false;
            section.assign(value);
            expectSection = false;
            if (section == "ENTITIES") {
                if (sawEntities) return false;
                sawEntities = true;
            }
            continue;
        }
        if (current == 4u) continue;
        const auto realValue = [&](double& number) {
            if (binary) {
                if (offset - span.valueBegin != 8u) return false;
                std::uint64_t bits = 0u;
                for (unsigned byte = 0; byte < 8u; ++byte)
                    bits |= static_cast<std::uint64_t>(static_cast<unsigned char>(
                        bytes[span.valueBegin + byte])) << (8u * byte);
                static_assert(sizeof(bits) == sizeof(number), "DXF binary64 required");
                std::memcpy(&number, &bits, sizeof(bits));
                return std::isfinite(number);
            }
            std::istringstream text {std::string(value)};
            text.imbue(std::locale::classic());
            text >> number;
            if (!text || !std::isfinite(number)) return false;
            text >> std::ws;
            return text.eof();
        };
        if (code == 5 || code == 330) {
            std::uint32_t handle = 0u;
            const auto parsed = std::from_chars(value.data(), value.data() + value.size(), handle, 16);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || handle == 0u)
                return false;
            if (code == 5) {
                if (proof.handles[current] != 0u) return false;
                proof.handles[current] = handle;
                proof.handleSpans[current] = span;
            } else {
                if (hasOwner[current] || handle != 0x1Fu) return false;
                hasOwner[current] = true;
            }
        } else if (code == 101 || code == 75 || code == 3) {
            return false; // No R2018 aggregation/context or text chunks here.
        } else if (code == 1) {
            if (hasText[current] || value != texts[current]) return false;
            hasText[current] = true;
            if (current == 0u) proof.headText = span;
        } else if (code >= 1000) {
            if (current != 0u || xdata.size() == 32u) return false;
            Value tag {code, {}, 0.0};
            if (code == 1000 || code == 1001 || code == 1005) {
                tag.text.assign(value);
            } else if (code == 1040) {
                if (!realValue(tag.number)) return false;
            } else if (code == 1070) {
                int integer = 0;
                if (binary) {
                    if (offset - span.valueBegin != 2u) return false;
                    integer = static_cast<unsigned char>(bytes[span.valueBegin])
                        | (static_cast<int>(static_cast<unsigned char>(bytes[span.valueBegin + 1u])) << 8);
                    if (integer >= 0x8000) integer -= 0x10000;
                } else if (!parseAsciiDxfGroupCode(value, integer)) return false;
                tag.number = integer;
            } else return false;
            proof.xdataSpans[xdata.size()] = span;
            xdata.push_back(std::move(tag));
        } else if (current == 1u) {
            const auto found = std::find(coordinates.begin(), coordinates.end(), code);
            if (found != coordinates.end()) {
                const auto index = static_cast<std::size_t>(found - coordinates.begin());
                double number = 0.0;
                if (hasCoordinate[index] || !realValue(number) || number != 71.0 + index)
                    return false;
                hasCoordinate[index] = true;
                if (index == 0u) proof.lineX = span;
            }
        }
    }
    if (!sawEof || !sawEntities || count != 4u || xdata.size() != 32u
        || !hasText[0] || !hasText[2] || !hasText[3]
        || std::find(hasOwner.begin(), hasOwner.end(), false) != hasOwner.end()
        || std::find(hasCoordinate.begin(), hasCoordinate.end(), false) != hasCoordinate.end())
        return false;
    for (std::size_t i = 0; i < proof.handles.size(); ++i) {
        if (proof.handles[i] == 0u) return false;
        for (std::size_t j = i + 1; j < proof.handles.size(); ++j)
            if (proof.handles[i] == proof.handles[j]) return false;
    }
    if (proof.handles[0] != expectedHandles[0] || proof.handles[2] != expectedHandles[1]
        || proof.handles[3] != expectedHandles[2]) return false;
    const auto hex = [](std::uint32_t handle) {
        std::ostringstream text;
        text << std::uppercase << std::hex << handle;
        return text.str();
    };
    const std::array<Value, 32> expected {{
        {1001, "ACAD"}, {1000, "ACAD_MTEXT_COLUMN_INFO_BEGIN"},
        {1070, {}, 75}, {1070, {}, 2}, {1070, {}, 79}, {1070, {}, 0},
        {1070, {}, 76}, {1070, {}, 9}, {1070, {}, 78}, {1070, {}, 1},
        {1070, {}, 48}, {1040, {}, 40}, {1070, {}, 49}, {1040, {}, 5},
        {1070, {}, 50}, {1070, {}, 3}, {1040, {}, 11}, {1040, {}, 12},
        {1040, {}, 0}, {1070, {}, 99}, {1040, {}, 3.25},
        {1000, "ACAD_MTEXT_COLUMN_INFO_END"}, {1000, "ACAD_MTEXT_COLUMNS_BEGIN"},
        {1070, {}, 47}, {1070, {}, 3}, {1005, hex(proof.handles[2])},
        {1005, hex(proof.handles[3])}, {1000, "ACAD_MTEXT_COLUMNS_END"},
        {1000, "ACAD_MTEXT_DEFINED_HEIGHT_BEGIN"}, {1070, {}, 46},
        {1040, {}, 80}, {1000, "ACAD_MTEXT_DEFINED_HEIGHT_END"}
    }};
    for (std::size_t i = 0; i < expected.size(); ++i)
        if (xdata[i].code != expected[i].code || xdata[i].text != expected[i].text
            || xdata[i].number != expected[i].number) return false;
    return true;
}

bool locateBinaryImageDefPixelSizeWireSlot(
        const std::string& bytes, ImageDefPixelSizeWireSlot& slot) {
    constexpr std::size_t binaryHeaderBytes = 22u;
    if (bytes.size() < binaryHeaderBytes
        || bytes.compare(0, binaryHeaderBytes,
            "AutoCAD Binary DXF\r\n\x1a\0", binaryHeaderBytes) != 0)
        return false;

    std::size_t offset = binaryHeaderBytes;
    std::string sectionName, recordName;
    bool expectSectionName = false;
    bool foundDefinition = false;
    bool foundPixelSize = false;
    while (offset < bytes.size()) {
        const std::size_t begin = offset;
        if (bytes.size() - offset < 2u)
            return false;
        const unsigned char first = static_cast<unsigned char>(bytes[offset]);
        // This generated control is AC1027 (R13+) Binary DXF: group codes
        // are 16-bit little-endian values, not the legacy R12 byte/escape form.
        const int code = first
            | (static_cast<int>(static_cast<unsigned char>(
                    bytes[offset + 1u])) << 8);
        offset += 2u;

        std::string_view stringValue;
        const bool contextByteInteger = sectionName == "OBJECTS"
            && ((recordName == "DICTIONARY" && (code == 280 || code == 281))
                || (recordName == "XRECORD" && code >= 280 && code <= 289));
        if (!skipBinaryDxfGroupValue(
                bytes, code, offset, stringValue, contextByteInteger))
            return false;
        if (code == 0) {
            if (stringValue == "SECTION") {
                sectionName.clear();
                recordName.clear();
                expectSectionName = true;
            } else if (stringValue == "ENDSEC") {
                sectionName.clear();
                recordName.clear();
            } else {
                recordName.assign(stringValue.data(), stringValue.size());
            }
            foundDefinition = foundDefinition || recordName == "IMAGEDEF";
            continue;
        }
        if (expectSectionName) {
            if (code != 2 || stringValue.empty()) return false;
            sectionName.assign(stringValue.data(), stringValue.size());
            expectSectionName = false;
            continue;
        }
        if (recordName != "IMAGEDEF")
            continue;
        if (code == 1001) {
            slot.foundXdataAppId = true;
        } else if (code == 1000) {
            slot.foundXdataString = true;
        }
        if (code != 12 && code != 21)
            continue;
        slot.codes.push_back(code);
        if (!foundPixelSize) {
            slot.begin = begin;
            slot.end = offset;
            foundPixelSize = true;
        }
    }
    return foundDefinition;
}

bool locateImageDefPixelSizeWireSlot(const std::string& bytes, bool binary,
                                     ImageDefPixelSizeWireSlot& slot) {
    return binary
        ? locateBinaryImageDefPixelSizeWireSlot(bytes, slot)
        : locateAsciiImageDefPixelSizeWireSlot(bytes, slot);
}

std::string imagePixelSizeDoubleBytes(double value) {
    std::uint64_t bits = 0;
    static_assert(sizeof(bits) == sizeof(value), "DXF doubles must be binary64");
    std::memcpy(&bits, &value, sizeof(bits));
    std::string bytes;
    bytes.reserve(8);
    for (unsigned int byte = 0; byte < 8; ++byte)
        bytes.push_back(static_cast<char>(bits >> (byte * 8u)));
    return bytes;
}

std::string imagePixelSizeWireGroup(int code, double value, bool binary) {
    std::string bytes;
    if (binary) {
        const auto groupCode = static_cast<std::uint16_t>(code);
        bytes.push_back(static_cast<char>(groupCode & 0xffu));
        bytes.push_back(static_cast<char>(groupCode >> 8u));
        bytes += imagePixelSizeDoubleBytes(value);
        return bytes;
    }
    const std::string codeText = std::to_string(code);
    bytes.append(codeText.size() < 3u ? 3u - codeText.size() : 0u, ' ');
    bytes += codeText;
    bytes.push_back('\n');
    bytes += std::to_string(value);
    bytes.push_back('\n');
    return bytes;
}

bool rewriteImageDefPixelSizeWireSlot(const std::filesystem::path& path,
                                      bool binary, int mode) {
    std::ifstream source(path, std::ios::binary);
    if (!source)
        return false;
    std::string bytes(std::istreambuf_iterator<char>(source), {});
    source.close();
    ImageDefPixelSizeWireSlot slot;
    if (!locateImageDefPixelSizeWireSlot(bytes, binary, slot)
        || slot.codes.size() != 1u || slot.begin >= slot.end
        || slot.end > bytes.size())
        return false;

    if (mode == 0) { // absent
        bytes.erase(slot.begin, slot.end - slot.begin);
    } else {
        std::string replacement;
        if (mode == 1) { // group 12 only
            replacement = imagePixelSizeWireGroup(12, 0.125, binary);
        } else if (mode == 2) { // group 21 only
            replacement = imagePixelSizeWireGroup(21, 0.375, binary);
        } else if (mode == 3) { // both aliases, 12 then 21
            replacement = imagePixelSizeWireGroup(12, 0.125, binary)
                + imagePixelSizeWireGroup(21, 0.375, binary);
        } else if (mode == 4) { // both aliases, 21 then 12
            replacement = imagePixelSizeWireGroup(21, 0.375, binary)
                + imagePixelSizeWireGroup(12, 0.125, binary);
        } else {
            return false;
        }
        bytes.replace(slot.begin, slot.end - slot.begin, replacement);
    }

    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return output.good();
}

void testImageDefPixelSizeCodeForms(TestContext& t) {
    class PixelSizeWriter final : public dx_iface {
    public:
        void writeEntities() override {
            image.ref = 0xD710u;
            image.sizeu = 640.0;
            image.sizev = 480.0;
            image.secPoint = {1.0, 0.0, 0.0};
            image.vVector = {0.0, 1.0, 0.0};
            written = dxfW->writeImage(
                &image, "pixel-size-wire-control.png", 7u, image.ref) != nullptr;
        }
        DRW_Image image;
        bool written {false};
    };
    class ImageSourceReader final : public dx_iface,
                                    public DRW_DxfRasterSourceHandler {
    public:
        bool wantsDxfImageSource() const override { return true; }
        void addImage(const DRW_Image* image) override {
            dx_iface::addImage(image);
            const_cast<DRW_Image*>(image)->basePoint.z += 1.0;
        }
        void addDxfImageSource(const DRW_Image& image,
                               const DRW_RawDxfObject& source) override {
            imageName = source.name;
            imageVersion = source.m_version;
            imageCaptured = source.name == "IMAGE" && source.m_version == DRW::AC1027;
            capturedImageZ = image.basePoint.z;
        }
        bool wantsDxfImageDefSource() const override { return true; }
        void linkImage(const DRW_ImageDef* definition) override {
            dx_iface::linkImage(definition);
            // The paired source callback must describe the pre-callback row.
            const_cast<DRW_ImageDef*>(definition)->vp += 1.0;
        }
        void addDxfImageDefSource(const DRW_ImageDef& definition,
                                  const DRW_RawDxfObject& source) override {
            captured = true;
            capturedVp = definition.vp;
            capturedVersion = source.m_version;
            for (const auto& group : source.groups)
                if (group.code() == 12 || group.code() == 21)
                    capturedCodes.push_back(group.code());
        }
        bool captured {false};
        bool imageCaptured {false};
        std::string imageName;
        DRW::Version imageVersion {DRW::UNKNOWNV};
        double capturedImageZ {0.0};
        double capturedVp {0.0};
        DRW::Version capturedVersion {DRW::UNKNOWNV};
        std::vector<int> capturedCodes;
    };
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch()
                           .count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-image-def-pixel-size-" + std::to_string(nonce));
    std::filesystem::create_directories(directory);
    struct Cleanup {
        std::filesystem::path directory;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(directory, ignored);
        }
    } cleanup{directory};

    const std::array<const char*, 5> names{{
        "absent", "code12", "code21", "both12then21", "both21then12"}};
    const std::array<double, 5> expectedVp{{
        0.0, 0.125, 0.375, 0.375, 0.125}};
    const std::array<std::vector<int>, 5> expectedCodes{{
        std::vector<int>{}, std::vector<int>{12}, std::vector<int>{21},
        std::vector<int>{12, 21}, std::vector<int>{21, 12}}};
    for (const bool binary : {false, true}) {
        for (int mode = 0; mode < 5; ++mode) {
            const std::string caseLabel = std::string(binary ? "binary " : "ASCII ")
                + names[static_cast<std::size_t>(mode)];
            const auto path = directory
                / (std::string(names[static_cast<std::size_t>(mode)])
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            dx_data sourceData;
            DRW_AppId imageMetadataApp;
            imageMetadataApp.name = "IMAGE_META";
            sourceData.appIds.push_back(imageMetadataApp);
            PixelSizeWriter adapter;
            adapter.cData = &sourceData;
            adapter.currentBlock = sourceData.mBlock;
            const std::string filename = path.string();
            dxfRW writer(filename.c_str());
            adapter.dxfW = &writer;
            dxfRW::ImageDefinitionPlanEntry plan;
            plan.importGeneration = 7u;
            plan.sourceHandle = 0xD710u;
            plan.definition.handle = 0xD710u;
            plan.definition.name = "pixel-size-wire-control.png";
            plan.definition.imgVersion = 2;
            plan.definition.u = 640.0;
            plan.definition.v = 480.0;
            plan.definition.up = 0.25;
            plan.definition.vp = 0.375;
            plan.definition.loaded = 1;
            plan.definition.resolution = 5;
            const bool xdataInstalled = plan.definition.addExtData(
                    std::make_unique<DRW_Variant>(
                        1001, std::string("IMAGE_META")))
                && plan.definition.addExtData(
                    std::make_unique<DRW_Variant>(
                        1000, std::string("scanner-sentinel")));
            const bool planInstalled = writer.setImageDefinitionPlan({plan});
            const bool wrote = writer.write(&adapter, DRW::AC1027, binary)
                && adapter.written && planInstalled && xdataInstalled;
            t.expect(wrote, ("generated IMAGEDEF source is writable: "
                             + caseLabel).c_str());
            adapter.dxfW = nullptr;
            if (!wrote)
                continue;
            std::ifstream initialInput(path, std::ios::binary);
            std::string initialBytes(std::istreambuf_iterator<char>(initialInput), {});
            ImageDefPixelSizeWireSlot initialSlot;
            const bool writerUsesCompatiblePixelSizeCodes =
                locateImageDefPixelSizeWireSlot(initialBytes, binary, initialSlot)
                && initialSlot.codes == std::vector<int>{21};
            t.expect(writerUsesCompatiblePixelSizeCodes,
                ("IMAGEDEF writer uses interoperable DXF pixel-size code 21: "
                 + caseLabel).c_str());
            const bool rewritten = rewriteImageDefPixelSizeWireSlot(
                path, binary, mode);
            t.expect(rewritten, ("generated IMAGEDEF code form can be rewritten: "
                                 + caseLabel).c_str());
            if (!rewritten)
                continue;
            std::ifstream rawInput(path, std::ios::binary);
            std::string rawBytes(std::istreambuf_iterator<char>(rawInput), {});
            ImageDefPixelSizeWireSlot rawSlot;
            const bool rawTagsMatch = locateImageDefPixelSizeWireSlot(
                    rawBytes, binary, rawSlot)
                && rawSlot.codes == expectedCodes[static_cast<std::size_t>(mode)]
                && rawSlot.foundXdataAppId && rawSlot.foundXdataString;
            t.expect(rawTagsMatch,
                ("pixel-size control retains literal 12/21 tags: "
                 + caseLabel + " codes="
                 + (rawSlot.codes.empty() ? std::string("none")
                    : std::to_string(rawSlot.codes.front()))) .c_str());

            dx_data parsedData;
            ImageSourceReader reader;
            const bool imported = reader.fileImport(path.string(), &parsedData,
                                                    false);
            t.expect(imported && parsedData.mBlock->ent.size() == 1u,
                ("pixel-size control reads through next-field sentinel: "
                 + caseLabel).c_str());
            if (!imported || parsedData.mBlock->ent.empty())
                continue;
            t.expect(reader.captured && reader.capturedVersion == DRW::AC1027
                     && reader.imageCaptured && reader.capturedImageZ == 0.0
                     && reader.capturedCodes == expectedCodes[static_cast<std::size_t>(mode)]
                     && reader.capturedVp == expectedVp[static_cast<std::size_t>(mode)],
                ("IMAGEDEF source callback retains the pre-callback fields: " + caseLabel
                 + " definition=" + std::to_string(reader.captured)
                 + " version=" + std::to_string(reader.capturedVersion)
                 + " image=" + std::to_string(reader.imageCaptured)
                 + " imageName=" + reader.imageName
                 + " imageVersion=" + std::to_string(reader.imageVersion)
                 + " z=" + std::to_string(reader.capturedImageZ)
                 + " vp=" + std::to_string(reader.capturedVp)
                 + " codes=" + std::to_string(reader.capturedCodes.size())).c_str());
            const auto* image = dynamic_cast<const DRW_Image*>(
                parsedData.mBlock->ent.front());
            const DRW_ImageDef* definition = image == nullptr ? nullptr
                : parsedData.findImageDefinition(parsedData.importGeneration,
                                                  image->ref);
            const bool metadataMatch = definition != nullptr
                && definition->up == 0.25
                         && definition->vp == expectedVp[static_cast<std::size_t>(mode)]
                         && definition->loaded == 1 && definition->resolution == 5
                && definition->extData.size() == 2u
                && definition->extData[0]->code() == 1001
                && definition->extData[0]->c_str() != nullptr
                && std::string(definition->extData[0]->c_str()) == "IMAGE_META"
                && definition->extData[1]->code() == 1000
                && definition->extData[1]->c_str() != nullptr
                && std::string(definition->extData[1]->c_str())
                    == "scanner-sentinel";
            t.expect(metadataMatch,
                ("12/21 parser projection/trailing scalars match: "
                 + caseLabel + " vp="
                 + (definition == nullptr ? std::string("missing")
                    : std::to_string(definition->vp))).c_str());
        }
    }
    for (const bool validFooter : {true, false}) {
        const auto path = directory / (validFooter ? "image-block.dxf" : "image-block-truncated.dxf");
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
               << "0\nSECTION\n2\nBLOCKS\n0\nBLOCK\n5\n20\n100\nAcDbEntity\n8\n0\n100\nAcDbBlockBegin\n"
               << "2\nIMAGE_BLOCK\n70\n0\n10\n0\n20\n0\n30\n0\n3\nIMAGE_BLOCK\n"
               << "0\nIMAGE\n5\n21\n100\nAcDbEntity\n8\n0\n100\nAcDbRasterImage\n"
               << "90\n0\n10\n1\n20\n2\n30\n3\n11\n1\n21\n0\n31\n0\n"
               << "12\n0\n22\n1\n32\n0\n13\n16\n23\n12\n340\n22\n";
        if (validFooter) output << "0\nENDBLK\n5\n23\n100\nAcDbEntity\n8\n0\n100\nAcDbBlockEnd\n";
        output << "0\nENDSEC\n0\nEOF\n";
        output.close();
        dx_data parsedData;
        ImageSourceReader reader;
        const bool imported = reader.fileImport(path.string(), &parsedData, false);
        t.expect(validFooter ? imported && reader.imageCaptured && reader.capturedImageZ == 3.0
                             : !imported && !reader.imageCaptured,
                 validFooter ? "IMAGE block source is staged through a valid footer"
                             : "truncated IMAGE block does not publish a source callback");
    }
}
}
