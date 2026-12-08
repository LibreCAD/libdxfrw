#line 22870 "tests/hardening_tests.cpp"
namespace {
void testDxfSunStudyTextOwnerBudget(TestContext& t) {
    const std::string setupName(32u, 'S');
    const std::string description(64u, 'D');
    const std::string sheetSetName(128u, 'T');
    const std::string sheetSubsetName(256u, 'U');
    const std::size_t expectedRetainedBytes = setupName.size()
        + description.size() + sheetSetName.size() + sheetSubsetName.size();

    for (const bool binary : {false, true}) {
        const std::string records = generatedSunStudyTextBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated SUNSTUDY text-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary, &records](
            std::size_t limit, DRW_SunStudy* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(records,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedSunStudy study;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!study.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            if (output != nullptr)
                *output = study;
            reader.reset();
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed && !budget->exceeded();
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        t.expect(parseRecords(high, nullptr, nullptr),
                 "SUNSTUDY text-owner parser succeeds with ample budget");
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactPeak = low;
        ExposedSunStudy admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(exactPeak, &admitted,
                                        &admittedBudget);
        t.expect(exact && exactPeak > expectedRetainedBytes
                     && admittedBudget != nullptr
                     && admitted.m_setupName == setupName
                     && admitted.m_description == description
                     && admitted.m_sheetSetName == sheetSetName
                     && admitted.m_sheetSubsetName == sheetSubsetName
                     && admittedBudget->used() == expectedRetainedBytes,
                 "SUNSTUDY four text fields remain charged after reader teardown at the exact peak");
        if (exact) {
            DRW_SunStudy copied(admitted);
            DRW_SunStudy assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedRetainedBytes
                         && copied.m_setupName == setupName
                         && copied.m_description == description
                         && assigned.m_sheetSetName == sheetSetName
                         && assigned.m_sheetSubsetName == sheetSubsetName,
                     "SUNSTUDY text lease survives copy, assignment, and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedRetainedBytes,
                     "assigned SUNSTUDY retains all four text charges after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final SUNSTUDY reset releases all four retained text charges");
        }

        ExposedSunStudy rejected;
        std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
        const bool under = exactPeak != 0u
            && !parseRecords(exactPeak - 1u, &rejected, &rejectedBudget);
        const std::size_t preservedBytes = setupName.size()
            + description.size() + sheetSetName.size()
            + std::string("OLD_SUBSET").size();
        t.expect(under && rejectedBudget != nullptr
                     && rejectedBudget->exceeded()
                     && rejected.m_setupName == setupName
                     && rejected.m_description == description
                     && rejected.m_sheetSetName == sheetSetName
                     && rejected.m_sheetSubsetName == "OLD_SUBSET"
                     && rejectedBudget->used() == preservedBytes,
                 "one-byte-under SUNSTUDY subset replacement preserves the prior value and all live charges");
        if (rejectedBudget != nullptr) {
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected SUNSTUDY reset releases retained text charges");
        }

        const std::string drawing =
            generatedSunStudyTextBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated SUNSTUDY OBJECTS drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-sunstudy-text-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary SUNSTUDY source uses temporary storage");
            output.close();
        }
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                if (!path.empty()) {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            }
        } cleanup{binaryPath};

        const auto fullReadSucceeds = [&](std::size_t limit) {
            const std::string filename = binaryPath.string();
            dxfRW codec(binary ? filename.c_str() : nullptr);
            codec.setDxfReadRetainedByteBudget(limit);
            SunStudyBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].m_setupName == setupName
                && capture.values[0].m_description == description
                && capture.values[0].m_sheetSetName == sheetSetName
                && capture.values[0].m_sheetSubsetName == sheetSubsetName
                && capture.values[1].m_setupName == "SENTINEL_SUNSTUDY";
        };
        low = 0u;
        high = drawing.size() * 16u + 4096u;
        t.expect(fullReadSucceeds(high),
                 "SUNSTUDY OBJECTS input succeeds with ample budget");
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t facadeExactCap = low;
        t.expect(facadeExactCap > 0u,
                 "SUNSTUDY full-read exact budget is measurable");
        if (facadeExactCap == 0u)
            continue;

        const std::string filename = binaryPath.string();
        dxfRW codec(binary ? filename.c_str() : nullptr);
        SunStudyBudgetCapture capture;
        codec.setDxfReadRetainedByteBudget(facadeExactCap - 1u);
        bool refused = false;
        if (binary) {
            refused = !codec.read(&capture, false);
        } else {
            std::string content = drawing;
            refused = !codec.readAscii(&capture, false, content);
        }
        const std::size_t callbacksAfterRefusal = capture.values.size();
        const bool resourceDiagnostic = codec.getLastDiagnostic().cause
                == DRW::OperationCause::ResourceLimit
            && codec.getLastDiagnostic().code == "dxf-retained-byte-budget";
        codec.setDxfReadRetainedByteBudget(facadeExactCap);
        bool retried = false;
        if (binary) {
            retried = codec.read(&capture, false);
        } else {
            std::string content = drawing;
            retried = codec.readAscii(&capture, false, content);
        }
        t.expect(refused && callbacksAfterRefusal == 0u,
                 "one-byte-under SUNSTUDY input is refused before object callbacks");
        t.expect(resourceDiagnostic,
                 "SUNSTUDY retained-text refusal reports its resource diagnostic");
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].m_setupName == setupName
                     && capture.values[0].m_sheetSubsetName == sheetSubsetName
                     && capture.values[1].m_setupName == "SENTINEL_SUNSTUDY",
                 "same-facade exact-budget retry recovers SUNSTUDY and following object sentinel");
    }
}

template <typename Parsed, typename Owner>
void testDxfAmbientColorNameOwnerBudgetForType(
        TestContext& t, bool binary, UTF8STRING Owner::*field,
        const char* ownerName) {
    const std::string records = generatedAmbientColorNameOwnerRecords(binary);
    const std::string ambientName(256u, 'C');
    const auto fieldValue = [field](const Parsed& value)
        -> const UTF8STRING& { return value.*field; };
    const auto expect = [&t, ownerName](bool condition, const char* detail) {
        const std::string label = std::string(ownerName) + " " + detail;
        t.expect(condition, label.c_str());
    };
    expect(!records.empty(), "generated ambient-name records are writable");
    if (records.empty())
        return;

    const auto parseRecords = [&](std::size_t limit, Parsed* output,
                                  std::shared_ptr<DxfReadRetainedBudget>*
                                      outputBudget) {
        std::istringstream input(records, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        reader->setRetainedByteBudget(budget);
        Parsed parsed;
        bool ok = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!parsed.parseCode(code, reader)) {
                ok = false;
                break;
            }
        }
        if (output != nullptr)
            *output = parsed;
        reader.reset();
        if (outputBudget != nullptr)
            *outputBudget = budget;
        return ok && !budget->exceeded();
    };

    std::size_t low = 0u;
    std::size_t high = records.size() * 16u + 4096u;
    expect(parseRecords(high, nullptr, nullptr),
           "ambient-name parser succeeds with ample budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (parseRecords(middle, nullptr, nullptr))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    Parsed admitted;
    std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
    const bool exact = parseRecords(exactPeak, &admitted, &admittedBudget);
    expect(exact && exactPeak > ambientName.size()
               && admittedBudget != nullptr
               && fieldValue(admitted) == ambientName
               && admittedBudget->used() == ambientName.size(),
           "ambient color-book name stays charged after reader teardown");
    if (exact) {
        Parsed copied(admitted);
        Parsed assigned;
        assigned = admitted;
        admitted.reset();
        expect(admittedBudget->used() == ambientName.size()
                   && fieldValue(copied) == ambientName
                   && fieldValue(assigned) == ambientName,
               "ambient-name lease survives copy, assignment, and source reset");
        copied.reset();
        expect(admittedBudget->used() == ambientName.size(),
               "assigned ambient name retains its charge after sibling reset");
        assigned.reset();
        expect(admittedBudget->used() == 0u,
               "final reset releases the ambient-name charge");
    }

    Parsed rejected;
    std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
    const bool under = exactPeak != 0u
        && !parseRecords(exactPeak - 1u, &rejected, &rejectedBudget);
    expect(under && rejectedBudget != nullptr
               && rejectedBudget->exceeded()
               && fieldValue(rejected) == "OLD_AMBIENT"
               && rejectedBudget->used() == std::string("OLD_AMBIENT").size(),
           "one-byte-under replacement preserves its prior name and lease");
    if (rejectedBudget != nullptr) {
        rejected.reset();
        expect(rejectedBudget->used() == 0u,
               "reset releases the preserved ambient-name charge");
    }
}

void testDxfVportViewAmbientColorNameOwnerBudget(TestContext& t) {
    for (const bool binary : {false, true}) {
        testDxfAmbientColorNameOwnerBudgetForType<ExposedVport>(
            t, binary, &DRW_Vport::ambientColorName, "VPORT");
        testDxfAmbientColorNameOwnerBudgetForType<ExposedView>(
            t, binary, &DRW_View::m_ambientColorName, "VIEW");
    }
}

void testDxfVportViewAmbientNameCallbackBudget(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const bool viewTable : {false, true}) {
            const std::string drawing =
                generatedVportViewAmbientNameDrawing(binary, viewTable);
            const char* const tableName = viewTable ? "VIEW" : "VPORT";
            const auto expect = [&t, binary, tableName](
                    bool condition, const char* detail) {
                const std::string label = std::string(tableName)
                    + (binary ? " binary " : " ASCII ") + detail;
                t.expect(condition, label.c_str());
            };
            expect(!drawing.empty(),
                   "generated callback-boundary drawing is writable");
            if (drawing.empty())
                continue;

            std::filesystem::path binaryPath;
            if (binary) {
                const auto nonce = std::chrono::steady_clock::now()
                    .time_since_epoch().count();
                binaryPath = std::filesystem::temp_directory_path()
                    / ("libdxfrw-vport-view-ambient-name-"
                       + std::to_string(nonce) + ".dxf");
                std::ofstream output(binaryPath,
                                     std::ios::binary | std::ios::trunc);
                output.write(drawing.data(),
                             static_cast<std::streamsize>(drawing.size()));
                expect(output.good(), "temporary binary source is written");
                output.close();
            }
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    if (!path.empty()) {
                        std::error_code ignored;
                        std::filesystem::remove(path, ignored);
                    }
                }
            } cleanup{binaryPath};

            const auto read = [&](dxfRW& codec,
                                  VportViewAmbientNameCapture& capture) {
                if (binary)
                    return codec.read(&capture, false);
                std::string content = drawing;
                return codec.readAscii(&capture, false, content);
            };
            const auto hasExpectedRecords = [&] (
                    const VportViewAmbientNameCapture& capture) {
                if (viewTable) {
                    return capture.vports.empty() && capture.views.size() == 2u
                        && capture.views[0].name == "TARGET_VIEW"
                        && capture.views[0].m_ambientColorName
                            == std::string(256u, 'W')
                        && capture.views[1].name == "SENTINEL_VIEW"
                        && capture.views[1].m_ambientColorName
                            == "FOLLOWING_AMBIENT_SENTINEL";
                }
                return capture.views.empty() && capture.vports.size() == 2u
                    && capture.vports[0].name == "TARGET_VPORT"
                    && capture.vports[0].ambientColorName
                        == std::string(256u, 'C')
                    && capture.vports[1].name == "SENTINEL_VPORT"
                    && capture.vports[1].ambientColorName
                        == "FOLLOWING_AMBIENT_SENTINEL";
            };
            const auto fullReadSucceeds = [&](std::size_t limit) {
                const std::string filename = binaryPath.string();
                dxfRW codec(binary ? filename.c_str() : nullptr);
                codec.setDxfReadRetainedByteBudget(limit);
                VportViewAmbientNameCapture capture;
                return read(codec, capture) && hasExpectedRecords(capture);
            };

            std::size_t low = 0u;
            std::size_t high = drawing.size() * 16u + 4096u;
            expect(fullReadSucceeds(high),
                   "full TABLES read succeeds with ample budget");
            while (low < high) {
                const std::size_t middle = low + (high - low) / 2u;
                if (fullReadSucceeds(middle))
                    high = middle;
                else
                    low = middle + 1u;
            }
            const std::size_t exactCap = low;
            expect(exactCap > 0u,
                   "full TABLES read has a measurable exact budget");
            if (exactCap == 0u)
                continue;

            const std::string filename = binaryPath.string();
            dxfRW codec(binary ? filename.c_str() : nullptr);
            VportViewAmbientNameCapture capture;
            codec.setDxfReadRetainedByteBudget(exactCap - 1u);
            const bool refused = !read(codec, capture);
            const std::size_t callbacksAfterRefusal = capture.vports.size()
                + capture.views.size();
            const bool resourceDiagnostic = codec.getLastDiagnostic().cause
                    == DRW::OperationCause::ResourceLimit
                && codec.getLastDiagnostic().code == "dxf-retained-byte-budget";
            codec.setDxfReadRetainedByteBudget(exactCap);
            const bool retried = read(codec, capture);
            expect(refused && callbacksAfterRefusal == 0u,
                   "one-byte-under refusal precedes TABLE callback publication");
            expect(resourceDiagnostic,
                   "retained-text refusal reports the resource diagnostic");
            expect(retried && hasExpectedRecords(capture),
                   "same-facade exact-cap retry publishes both rows and the following sentinel");
        }
    }
}

void testDxfOle2FrameClientCallbackBudget(TestContext& t) {
    for (const bool binary : {false, true}) {
        const std::string drawing =
            generatedOle2FrameClientCallbackDrawing(binary);
        const std::string client(256u, 'C');
        const auto expect = [&t, binary](bool condition, const char* detail) {
            const std::string label = std::string(binary ? "OLE2FRAME binary "
                                                         : "OLE2FRAME ASCII ")
                + detail;
            t.expect(condition, label.c_str());
        };
        expect(!drawing.empty(), "generated callback drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-ole2frame-client-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            expect(output.good(), "temporary binary source is written");
            output.close();
        }
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                if (!path.empty()) {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            }
        } cleanup{binaryPath};

        const auto read = [&](dxfRW& codec,
                              Ole2FrameClientCallbackCapture& capture) {
            if (binary)
                return codec.read(&capture, false);
            std::string content = drawing;
            return codec.readAscii(&capture, false, content);
        };
        const auto hasExpectedCallbacks = [&] (
                const Ole2FrameClientCallbackCapture& capture) {
            return capture.events == std::vector<std::string>{"OLE2FRAME", "LINE"}
                && capture.frames.size() == 1u
                && capture.frames.front().m_oleClient == client
                && capture.frames.front().m_payloadBytes.empty();
        };
        const auto fullReadSucceeds = [&](std::size_t limit) {
            const std::string filename = binaryPath.string();
            dxfRW codec(binary ? filename.c_str() : nullptr);
            codec.setDxfReadRetainedByteBudget(limit);
            Ole2FrameClientCallbackCapture capture;
            return read(codec, capture) && hasExpectedCallbacks(capture);
        };

        std::size_t low = 0u;
        std::size_t high = drawing.size() * 16u + 4096u;
        expect(fullReadSucceeds(high),
               "full ENTITIES read succeeds with ample budget");
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;
        expect(exactCap > client.size(),
               "full ENTITIES read has a measurable exact budget");
        if (exactCap <= client.size())
            continue;

        const std::string filename = binaryPath.string();
        dxfRW codec(binary ? filename.c_str() : nullptr);
        Ole2FrameClientCallbackCapture capture;
        codec.setDxfReadRetainedByteBudget(exactCap - 1u);
        const bool refused = !read(codec, capture);
        const bool callbacksSuppressed = capture.events.empty()
            && capture.frames.empty();
        const bool resourceDiagnostic = codec.getLastDiagnostic().cause
                == DRW::OperationCause::ResourceLimit
            && codec.getLastDiagnostic().code == "dxf-retained-byte-budget";
        codec.setDxfReadRetainedByteBudget(exactCap);
        const bool retried = read(codec, capture);
        expect(refused && callbacksSuppressed,
               "one-byte-under refusal precedes OLE2FRAME and LINE callbacks");
        expect(resourceDiagnostic,
               "retained-text refusal reports the resource diagnostic");
        expect(retried && hasExpectedCallbacks(capture),
               "same-facade exact-cap retry publishes OLE2FRAME and following LINE");
    }
}

class ExposedSurface final : public DRW_Surface {
public:
    using DRW_Surface::parseCode;
};

void testMLeaderParserStateCopyIsolation(TestContext& t) {
    std::stringstream records("300\nCONTEXT_DATA{\n302\nLEADER{\n");
    std::unique_ptr<dxfReader> reader =
        std::make_unique<dxfReaderAscii>(&records);
    ExposedMLeader partial;
    int code = 0;
    bool parseOk = true;
    while (reader->readRec(&code)) {
        if (code == 0)
            continue;
        parseOk = partial.parseCode(code, reader) && parseOk;
    }
    t.expect(parseOk && !partial.isDxfContextClosed()
                 && partial.context.roots.size() == 1u,
             "MULTILEADER partial parse records an open context state");

    ExposedMLeader copied(partial);
    t.expect(copied.isDxfContextClosed()
                 && copied.context.roots.size() == 1u,
             "MULTILEADER copy resets transient context state");

    ExposedMLeader assigned;
    assigned = partial;
    t.expect(assigned.isDxfContextClosed()
                 && assigned.context.roots.size() == 1u,
             "MULTILEADER assignment resets transient context state");

    copied.context.roots.front().connectionPoint.x = 42.0;
    t.expect(partial.context.roots.front().connectionPoint.x != 42.0,
             "MULTILEADER copy keeps context graph value ownership isolated");

    ExposedMLeader toleranceContentType;
    t.expect(parseDxfRecords(toleranceContentType, "172\n3\n")
                 && toleranceContentType.styleContentType == 3u,
             "MULTILEADER parser retains representable TOLERANCE content type");
    ExposedMLeader unknownContentType;
    t.expect(parseDxfRecords(unknownContentType, "172\n4\n")
                 && unknownContentType.styleContentType == 4u,
             "MULTILEADER parser preserves unknown representable content type for fail-closed output");
    for (const char* invalid : {"-1"}) {
        ExposedMLeader outOfRangeContentType;
        const std::string records = std::string("172\n") + invalid + "\n";
        t.expect(!parseDxfRecords(outOfRangeContentType, records),
                 "MULTILEADER parser rejects out-of-range entity group 172 without narrowing");
        ExposedMLeader outOfRangeFlowDirection;
        const std::string contextRecords =
            std::string("300\nCONTEXT_DATA{\n172\n") + invalid
            + "\n301\n}\n";
        t.expect(!parseDxfRecords(outOfRangeFlowDirection, contextRecords),
                 "MULTILEADER parser rejects out-of-range context group 172 without narrowing");
    }
    std::stringstream oversizedFlowDirectionRecords("172\n65536\n0\nEOF\n");
    dxfReaderAscii oversizedFlowDirectionReader(&oversizedFlowDirectionRecords);
    int oversizedFlowDirectionCode = 0;
    t.expect(!oversizedFlowDirectionReader.readRec(&oversizedFlowDirectionCode)
                 && oversizedFlowDirectionCode == 172
                 && oversizedFlowDirectionRecords.good(),
             "DXF reader rejects group 172 values wider than its 16-bit wire field");
    ExposedMLeader flowDirection;
    t.expect(parseDxfRecords(flowDirection,
                             "300\nCONTEXT_DATA{\n172\n6\n301\n}\n")
                 && flowDirection.context.flowDirection == 6u
                 && flowDirection.isDxfContextClosed(),
             "MULTILEADER context group 172 remains scoped as text flow direction");
}

void testMTextOrientationState(TestContext& t) {
    ExposedMText text;
    t.expect(parseDxfRecords(text,
        "11\n0\n21\n1\n31\n0\n50\n30\n101\nEmbedded Object\n"
        "70\n1\n10\n1\n20\n0\n30\n0\n11\n2\n21\n3\n31\n0\n"
        "40\n10\n41\n20\n42\n30\n43\n40\n44\n5\n45\n1\n"
        "71\n2\n72\n3\n46\n2\n46\n18\n46\n24\n73\n0\n74\n0\n"),
        "MTEXT orientation and redundant-context parser control succeeds");
    text.updateAngle();
    t.expect(text.angle == 30 && text.secPoint.y == 1
                 && text.m_r2018XAxisDir.x == 1
                 && text.m_r2018ColumnHeights
                        == std::vector<double>({2.0, 18.0, 24.0}),
             "MTEXT column direction/heights remain separate from main orientation");

    ExposedMText unknownColumnField;
    t.expect(!parseDxfRecords(unknownColumnField,
        "11\n0\n21\n1\n31\n0\n50\n30\n101\nEmbedded Object\n"
        "50\n2\n"),
        "MTEXT embedded-column parser rejects an unrecognized nested group");
    unknownColumnField.updateAngle();
    t.expect(unknownColumnField.angle == 30
                 && unknownColumnField.secPoint.y == 1,
             "rejected embedded-column field cannot override main orientation");

    ExposedMText copied(text), assigned;
    assigned = text;
    ExposedMText moved(std::move(copied)), moveAssigned;
    moveAssigned = std::move(assigned);
    for (auto* value : {&moved, &moveAssigned}) {
        t.expect(parseDxfRecords(*value, "50\n15\n"), "copied MTEXT accepts new main orientation");
        value->updateAngle();
        t.expect(value->angle == 15 && value->secPoint.y == 1,
                 "MTEXT copy/move resets transient redundant-column parser scope");
    }
    text.resetDwgState();
    t.expect(parseDxfRecords(text, "11\n0\n21\n-1\n31\n0\n"),
             "MTEXT reset accepts a fresh vector orientation");
    text.updateAngle();
    t.expect(text.angle == -90 && text.secPoint.y == -1 && text.m_r2018XAxisDir.x == 0,
             "MTEXT reset clears prior orientation/cache/context state");
}

void testDimensionParserStateCopyIsolation(TestContext& t) {
    static_assert(std::is_copy_constructible<DRW_DimArc>::value,
                  "DRW_DimArc copy contract");
    static_assert(std::is_move_constructible<DRW_DimArc>::value,
                  "DRW_DimArc move contract");
    static_assert(std::is_copy_constructible<DRW_DimLargeRadial>::value,
                  "DRW_DimLargeRadial copy contract");
    static_assert(std::is_move_constructible<DRW_DimLargeRadial>::value,
                  "DRW_DimLargeRadial move contract");

    ExposedDimArc arc;
    t.expect(parseDxfRecords(arc,
                             "100\nAcDbArcDimension\n40\n1.25\n41\n2.5\n"
                             "70\n1\n71\n0\n17\n9\n"),
             "DIMARC partial subclass parse succeeds");
    t.expect(arc.isPartial && !arc.hasLeader && arc.arcSymbol == 0,
             "DIMARC subclass flags are distinct from public arcSymbol");
    // arcSymbol remains caller-owned display state, not DXF70 partial state.
    arc.arcSymbol = 3;
    ExposedDimArc copiedArc(arc);
    ExposedDimArc assignedArc;
    assignedArc = arc;
    t.expect(copiedArc.arcStartAngle == 1.25
                 && copiedArc.arcEndAngle == 2.5
                 && copiedArc.arcSymbol == 3 && copiedArc.isPartial && !copiedArc.hasLeader
                 && copiedArc.leaderPt2.x == 9.0
                 && assignedArc.arcStartAngle == 1.25
                 && assignedArc.arcEndAngle == 2.5
                 && assignedArc.arcSymbol == 3 && assignedArc.isPartial && !assignedArc.hasLeader,
             "DIMARC copy and assignment preserve persisted arc state");
    ExposedDimArc movedArc(std::move(assignedArc));
    ExposedDimArc moveAssignedArc;
    moveAssignedArc = std::move(movedArc);
    t.expect(moveAssignedArc.arcSymbol == 3 && moveAssignedArc.isPartial
                 && !moveAssignedArc.hasLeader && moveAssignedArc.leaderPt2.x == 9.0,
             "DIMARC move preserves independent flags and public arcSymbol");
    for (int partialFlag : {0, 1}) {
        for (int leaderFlag : {0, 1}) {
            ExposedDimArc flags;
            const auto records = "100\nAcDbArcDimension\n70\n"
                + std::to_string(partialFlag) + "\n71\n" + std::to_string(leaderFlag) + "\n";
            t.expect(parseDxfRecords(flags, records)
                         && flags.isPartial == (partialFlag != 0)
                         && flags.hasLeader == (leaderFlag != 0) && flags.arcSymbol == 0,
                     "DIMARC literal Boolean flag combinations preserve independent meaning");
        }
    }
    ExposedDimArc tolerantFlags;
    t.expect(parseDxfRecords(tolerantFlags,
                 "100\nAcDbArcDimension\n70\n3\n71\n-2\n")
                 && tolerantFlags.isPartial && tolerantFlags.hasLeader
                 && tolerantFlags.arcSymbol == 0,
             "DIMARC retains deliberate nonzero-Boolean read compatibility");
    std::stringstream arcRecords("40\n8.0\n");
    std::unique_ptr<dxfReader> arcReader =
        std::make_unique<dxfReaderAscii>(&arcRecords);
    int code = 0;
    while (arcReader->readRec(&code))
        copiedArc.parseCode(code, arcReader);
    t.expect(copiedArc.arcStartAngle == 1.25,
             "DIMARC copy resets transient subclass routing");

    ExposedDimLargeRadial radial;
    t.expect(parseDxfRecords(radial,
                             "100\nAcDbRadialDimensionLarge\n13\n3\n"
                             "14\n4\n15\n5\n40\n6.5\n"),
             "LARGE_RADIAL partial subclass parse succeeds");
    ExposedDimLargeRadial copiedRadial(radial);
    ExposedDimLargeRadial assignedRadial;
    assignedRadial = radial;
    t.expect(copiedRadial.getChordPoint().x == 3.0
                 && copiedRadial.overrideCenterPoint.x == 4.0
                 && copiedRadial.jogPoint.x == 5.0
                 && copiedRadial.jogAngle == 6.5
                 && assignedRadial.overrideCenterPoint.x == 4.0
                 && assignedRadial.jogPoint.x == 5.0
                 && assignedRadial.jogAngle == 6.5,
             "LARGE_RADIAL copy and assignment preserve persisted jog state");
    std::stringstream radialRecords("15\n11.0\n40\n12.0\n");
    std::unique_ptr<dxfReader> radialReader =
        std::make_unique<dxfReaderAscii>(&radialRecords);
    while (radialReader->readRec(&code))
        copiedRadial.parseCode(code, radialReader);
    t.expect(copiedRadial.jogPoint.x == 5.0
                 && copiedRadial.jogAngle == 6.5,
             "LARGE_RADIAL copy resets transient subclass routing");
}

void testDimensionAssociationUnsupportedDetailGuard(TestContext& t) {
    struct UnsupportedField {
        int code;
        const char* value;
    };
    const std::vector<UnsupportedField> fields = {
        // Unknown future AcDbDimAssoc body fields are also loss-guarded.
        {77, "9"},
    };
    for (const UnsupportedField& field : fields) {
        ExposedDimensionAssociation association;
        const std::string records =
            "100\nAcDbDimAssoc\n90\n1\n1\nAcDbOsnapPointRef\n"
            "72\n0\n331\nB1\n"
            + std::to_string(field.code) + "\n" + field.value + "\n";
        t.expect(parseDxfRecords(association, records)
                     && association.m_osnapRefs.size() == 1u
                     && association.m_osnapRefs.front().m_objectHandle == 0xB1u
                     && association.m_hasUnrepresentableDetail,
                 "DIMASSOC unmodeled DXF subfield marks typed output unsafe");
    }

    ExposedDimensionAssociation retainedXdata;
    t.expect(parseDxfRecords(retainedXdata,
                 "100\nAcDbDimAssoc\n1001\nASSOC_META\n"
                 "1000\nretained-value\n")
                 && !retainedXdata.m_hasUnrepresentableDetail
                 && retainedXdata.extData.size() == 2u,
             "DIMASSOC modeled table-entry XDATA stays eligible for typed output");

    ExposedDimensionAssociation unknownOsnapClass;
    t.expect(parseDxfRecords(unknownOsnapClass,
                 "100\nAcDbDimAssoc\n90\n1\n1\nAcDbOsnapCurveRef\n"
                 "72\n0\n331\nB1\n")
                 && unknownOsnapClass.m_hasUnrepresentableDetail,
             "DIMASSOC unknown osnap reference class is loss-guarded");

    ExposedDimensionAssociation unknownSubclass;
    t.expect(parseDxfRecords(unknownSubclass,
                 "100\nAcDbDimAssoc\n100\nAcDbDimAssocFuture\n")
                 && unknownSubclass.m_hasUnrepresentableDetail,
             "DIMASSOC unknown post-body subclass is loss-guarded");

    for (const char* orphanField : {
             "72\n0\n", "331\nB1\n", "74\n2\n", "92\n8\n",
             "332\nC1\n", "301\nXREF_A1\n", "302\nXREF_B2\n"}) {
        ExposedDimensionAssociation orphan;
        const std::string records = std::string("100\nAcDbDimAssoc\n")
            + orphanField;
        t.expect(parseDxfRecords(orphan, records)
                     && orphan.m_hasUnrepresentableDetail,
                 "DIMASSOC orphan osnap field is loss-guarded");
    }

    for (const char* duplicateXrefFields : {
             "301\nXREF_A1\n301\nXREF_A1\n",
             "302\nXREF_B2\n302\nXREF_B2\n"}) {
        ExposedDimensionAssociation duplicateXrefString;
        const std::string records =
            std::string("100\nAcDbDimAssoc\n90\n1\n"
                        "1\nAcDbOsnapPointRef\n72\n1\n331\nB1\n")
            + duplicateXrefFields;
        t.expect(parseDxfRecords(duplicateXrefString, records)
                     && duplicateXrefString.m_hasUnrepresentableDetail,
                 "DIMASSOC duplicate XREF handle strings remain typed-write-guarded");
    }

    for (const char* duplicateBodyFields : {
             "330\nA1\n330\nA2\n", "90\n1\n90\n0\n",
             "70\n0\n70\n1\n", "71\n0\n71\n1\n"}) {
        ExposedDimensionAssociation duplicate;
        const std::string records = std::string("100\nAcDbDimAssoc\n")
            + duplicateBodyFields;
        const bool parsed = parseDxfRecords(duplicate, records);
        duplicate.handle = 0xA0u;
        std::ostringstream output;
        output << "sentinel";
        dxfRW writer("");
        writer.version = DRW::AC1032;
        writer.writer = std::make_unique<dxfWriterAscii>(&output);
        t.expect(parsed && duplicate.m_hasUnrepresentableDetail
                     && !writer.writeDimensionAssociation(&duplicate)
                     && output.str() == "sentinel",
                 "DIMASSOC duplicate singleton body field refuses lossy typed output");
    }

    ExposedDimensionAssociation singletons;
    t.expect(parseDxfRecords(singletons,
                 "100\nAcDbDimAssoc\n330\nA1\n90\n0\n70\n1\n71\n1\n")
                 && !singletons.m_hasUnrepresentableDetail,
             "DIMASSOC distinct singleton body fields remain representable");
    singletons.reset();
    t.expect(parseDxfRecords(singletons,
                 "100\nAcDbDimAssoc\n330\nA2\n90\n0\n70\n0\n71\n0\n")
                 && !singletons.m_hasUnrepresentableDetail,
             "DIMASSOC reset clears singleton occurrence state");

    ExposedDimensionAssociation parsedDetail;
    const bool parsed = parseDxfRecords(parsedDetail,
        "100\nAcDbDimAssoc\n90\n1\n1\nAcDbOsnapPointRef\n"
        "72\n0\n331\nB1\n77\n9\n");
    parsedDetail.handle = 0xA0u;
    parsedDetail.m_associativityFlags = 1u;
    std::ostringstream output;
    output << "sentinel";
    dxfRW writer("");
    writer.version = DRW::AC1032;
    writer.writer = std::make_unique<dxfWriterAscii>(&output);
    t.expect(parsed && parsedDetail.m_hasUnrepresentableDetail
                 && !writer.writeDimensionAssociation(&parsedDetail)
                 && output.str() == "sentinel",
             "DIMASSOC typed writer refuses unknown details before publication");
}

void testDimensionAssociationDocumentedScalarFields(TestContext& t) {
    const std::string source =
        "100\nAcDbDimAssoc\n90\n1\n1\nAcDbOsnapPointRef\n"
        "72\n1\n331\nB1\n73\n2\n91\n1048576\n40\n0.375\n"
        "10\n1.25\n20\n-2.5\n30\n3.75\n75\n1\n";
    ExposedDimensionAssociation parsed;
    const bool parseOk = parseDxfRecords(parsed, source);
    parsed.handle = 0x201u;
    parsed.m_dimensionHandle = 0x220u;
    parsed.m_associativityFlags = 1u;
    const bool parsedFields = parseOk && !parsed.m_hasUnrepresentableDetail
        && parsed.m_osnapRefs.size() == 1u
        && parsed.m_osnapRefs.front().m_objectOsnapType == 1u
        && parsed.m_osnapRefs.front().m_objectHandle == 0xB1u
        && parsed.m_osnapRefs.front().m_hasSubentType
        && parsed.m_osnapRefs.front().m_subentType == 2
        && parsed.m_osnapRefs.front().m_hasGsMarker
        && parsed.m_osnapRefs.front().m_gsMarker == 1048576
        && parsed.m_osnapRefs.front().m_hasNearParameter
        && parsed.m_osnapRefs.front().m_nearParameter == 0.375
        && parsed.m_osnapRefs.front().m_hasOsnapPoint
        && parsed.m_osnapRefs.front().m_osnapPoint.x == 1.25
        && parsed.m_osnapRefs.front().m_osnapPoint.y == -2.5
        && parsed.m_osnapRefs.front().m_osnapPoint.z == 3.75
        && parsed.m_osnapRefs.front().m_hasLastPointRef
        && parsed.m_osnapRefs.front().m_lastPointRef == 1;
    t.expect(parsedFields,
             "DIMASSOC retains documented main-object osnap scalar and point fields");
    if (!parsedFields)
        return;

    ExposedDimensionAssociation copied(parsed);
    ExposedDimensionAssociation assigned;
    assigned = parsed;
    const auto sameRef = [](const DRW_DimensionAssociationOsnapRef& lhs,
                            const DRW_DimensionAssociationOsnapRef& rhs) {
        return lhs.m_className == rhs.m_className
            && lhs.m_objectOsnapType == rhs.m_objectOsnapType
            && lhs.m_objectHandle == rhs.m_objectHandle
            && lhs.m_hasSubentType == rhs.m_hasSubentType
            && lhs.m_subentType == rhs.m_subentType
            && lhs.m_hasGsMarker == rhs.m_hasGsMarker
            && lhs.m_gsMarker == rhs.m_gsMarker
            && lhs.m_hasNearParameter == rhs.m_hasNearParameter
            && lhs.m_nearParameter == rhs.m_nearParameter
            && lhs.m_hasOsnapPoint == rhs.m_hasOsnapPoint
            && lhs.m_osnapPoint.x == rhs.m_osnapPoint.x
            && lhs.m_osnapPoint.y == rhs.m_osnapPoint.y
            && lhs.m_osnapPoint.z == rhs.m_osnapPoint.z
            && lhs.m_hasLastPointRef == rhs.m_hasLastPointRef
            && lhs.m_lastPointRef == rhs.m_lastPointRef
            && lhs.m_hasIntersectionObjectHandle
                == rhs.m_hasIntersectionObjectHandle
            && lhs.m_intersectionObjectHandle
                == rhs.m_intersectionObjectHandle
            && lhs.m_hasIntersectionSubentType
                == rhs.m_hasIntersectionSubentType
            && lhs.m_intersectionSubentType
                == rhs.m_intersectionSubentType
            && lhs.m_hasIntersectionGsMarker
                == rhs.m_hasIntersectionGsMarker
            && lhs.m_intersectionGsMarker == rhs.m_intersectionGsMarker
            && lhs.m_hasXrefObjectHandleString
                == rhs.m_hasXrefObjectHandleString
            && lhs.m_xrefObjectHandleString == rhs.m_xrefObjectHandleString
            && lhs.m_hasIntersectionXrefObjectHandleString
                == rhs.m_hasIntersectionXrefObjectHandleString
            && lhs.m_intersectionXrefObjectHandleString
                == rhs.m_intersectionXrefObjectHandleString;
    };
    t.expect(copied.m_osnapRefs.size() == parsed.m_osnapRefs.size()
                 && assigned.m_osnapRefs.size() == parsed.m_osnapRefs.size()
                 && sameRef(copied.m_osnapRefs.front(),
                            parsed.m_osnapRefs.front())
                 && sameRef(assigned.m_osnapRefs.front(),
                            parsed.m_osnapRefs.front()),
             "DIMASSOC osnap detail survives copy and assignment");

    const auto parseOutput = [&t, &sameRef](
        const std::string& bytes, bool binary,
        const DRW_DimensionAssociationOsnapRef& expectedRef) {
        std::istringstream input(bytes);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
        ExposedDimensionAssociation roundTrip;
        bool bodyStarted = false;
        bool ok = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!bodyStarted) {
                if (code == 100) {
                    bodyStarted = true;
                    ok = roundTrip.parseCode(code, reader) && ok;
                } else {
                    reader->getString();
                }
                continue;
            }
            ok = roundTrip.parseCode(code, reader) && ok;
        }
        const bool matches = ok && bodyStarted
            && !roundTrip.m_hasUnrepresentableDetail
            && roundTrip.m_osnapRefs.size() == 1u
            && sameRef(roundTrip.m_osnapRefs.front(), expectedRef);
        t.expect(matches,
                 binary ? "Binary DIMASSOC documented detail writes and reads back"
                         : "ASCII DIMASSOC documented detail writes and reads back");
    };

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1032;
        writer.binFile = binary;
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        t.expect(writer.writeDimensionAssociation(&copied),
                 "DIMASSOC typed writer accepts fully represented scalar detail");
        parseOutput(output.str(), binary, copied.m_osnapRefs.front());
    }

    const std::string intersectionSource =
        "100\nAcDbDimAssoc\n90\n1\n1\nAcDbOsnapPointRef\n"
        "72\n6\n331\nB1\n73\n2\n91\n1048576\n40\n0.375\n"
        "301\nXREF_A1\n10\n1.25\n20\n-2.5\n30\n3.75\n"
        "332\nC1\n74\n3\n92\n2097152\n302\nXREF_B2\n75\n1\n";
    ExposedDimensionAssociation intersection;
    const bool parsedIntersection =
        parseDxfRecords(intersection, intersectionSource);
    intersection.handle = 0x210u;
    intersection.m_associativityFlags = 1u;
    const bool hasIntersection = parsedIntersection
        && !intersection.m_hasUnrepresentableDetail
        && intersection.m_osnapRefs.size() == 1u
        && intersection.m_osnapRefs.front().m_objectOsnapType == 6u
        && intersection.m_osnapRefs.front().m_hasIntersectionObjectHandle
        && intersection.m_osnapRefs.front().m_intersectionObjectHandle == 0xC1u
        && intersection.m_osnapRefs.front().m_hasIntersectionSubentType
        && intersection.m_osnapRefs.front().m_intersectionSubentType == 3
        && intersection.m_osnapRefs.front().m_hasIntersectionGsMarker
        && intersection.m_osnapRefs.front().m_intersectionGsMarker == 2097152
        && intersection.m_osnapRefs.front().m_hasXrefObjectHandleString
        && intersection.m_osnapRefs.front().m_xrefObjectHandleString == "XREF_A1"
        && intersection.m_osnapRefs.front().m_hasIntersectionXrefObjectHandleString
        && intersection.m_osnapRefs.front().m_intersectionXrefObjectHandleString
            == "XREF_B2";
    t.expect(hasIntersection,
             "DIMASSOC intersection osnap retains its second geometry edge and attributes");
    if (hasIntersection) {
        ExposedDimensionAssociation intersectionCopy(intersection);
        ExposedDimensionAssociation intersectionAssigned;
        intersectionAssigned = intersection;
        t.expect(sameRef(intersectionCopy.m_osnapRefs.front(),
                         intersection.m_osnapRefs.front())
                     && sameRef(intersectionAssigned.m_osnapRefs.front(),
                                intersection.m_osnapRefs.front()),
                 "DIMASSOC intersection detail survives copy and assignment");
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1032;
            writer.binFile = binary;
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            t.expect(writer.writeDimensionAssociation(&intersectionCopy),
                     "DIMASSOC intersection details write to ASCII/Binary DXF");
            parseOutput(output.str(), binary,
                        intersectionCopy.m_osnapRefs.front());
        }
        ExposedDimensionAssociation apparentIntersection(intersectionCopy);
        apparentIntersection.m_osnapRefs.front().m_objectOsnapType = 11u;
        std::ostringstream apparentOutput;
        dxfRW apparentWriter("");
        apparentWriter.version = DRW::AC1032;
        apparentWriter.writer =
            std::make_unique<dxfWriterAscii>(&apparentOutput);
        t.expect(apparentWriter.writeDimensionAssociation(&apparentIntersection),
                 "DIMASSOC apparent-intersection type 11 retains its second edge");
        parseOutput(apparentOutput.str(), false,
                    apparentIntersection.m_osnapRefs.front());
        dwgBufferW dwgIntersectionBody, dwgIntersectionStrings,
            dwgIntersectionHandles;
        t.expect(intersection.encodeDwg(
                     DRW::AC1021, &dwgIntersectionBody,
                     &dwgIntersectionStrings, &dwgIntersectionHandles)
                     && dwgIntersectionBody.size() > 0u
                     && dwgIntersectionStrings.size() > 0u
                     && dwgIntersectionHandles.size() > 0u,
                 "DIMASSOC modeled intersection profile enters DWG output");
    }

    dwgBufferW dwgBody, dwgStrings, dwgHandles;
    t.expect(parsed.encodeDwg(DRW::AC1021, &dwgBody, &dwgStrings,
                              &dwgHandles)
                 && dwgBody.size() > 0u && dwgStrings.size() > 0u
                 && dwgHandles.size() > 0u,
             "DIMASSOC modeled main-object fields enter the bounded DWG profile");

    ExposedDimensionAssociation xrefOnly;
    xrefOnly.m_associativityFlags = 1u;
    DRW_DimensionAssociationOsnapRef xrefOnlyRef;
    xrefOnlyRef.m_className = "AcDbOsnapPointRef";
    xrefOnlyRef.m_objectOsnapType = 1u;
    xrefOnlyRef.m_objectHandle = 0xB1u;
    xrefOnlyRef.m_hasXrefObjectHandleString = true;
    xrefOnlyRef.m_xrefObjectHandleString = "XREF_A1";
    xrefOnly.m_osnapRefs.push_back(xrefOnlyRef);
    dwgBufferW dwgXrefBody, dwgXrefStrings, dwgXrefHandles;
    t.expect(xrefOnly.encodeDwg(DRW::AC1021, &dwgXrefBody,
                                &dwgXrefStrings, &dwgXrefHandles)
                 && dwgXrefBody.size() > 0u
                 && dwgXrefStrings.size() > 0u
                 && dwgXrefHandles.size() > 0u,
             "DIMASSOC modeled XREF path enters DWG output");

    ExposedDimensionAssociation partialPoint;
    t.expect(parseDxfRecords(partialPoint,
                 "100\nAcDbDimAssoc\n90\n1\n"
                 "1\nAcDbOsnapPointRef\n72\n1\n331\nB1\n"
                 "10\n1.0\n"),
             "DIMASSOC partial point remains tolerant-readable");
    partialPoint.handle = 0x202u;
    partialPoint.m_associativityFlags = 1u;
    std::ostringstream refusedOutput;
    refusedOutput << "sentinel";
    dxfRW refusingWriter("");
    refusingWriter.version = DRW::AC1032;
    refusingWriter.writer = std::make_unique<dxfWriterAscii>(&refusedOutput);
    t.expect(!refusingWriter.writeDimensionAssociation(&partialPoint)
                 && refusedOutput.str() == "sentinel",
             "DIMASSOC incomplete WCS point tuple fails before publication");

    ExposedDimensionAssociation intersectionType;
    t.expect(parseDxfRecords(intersectionType,
                 "100\nAcDbDimAssoc\n90\n1\n"
                 "1\nAcDbOsnapPointRef\n72\n6\n331\nB1\n")
                 && !intersectionType.m_hasUnrepresentableDetail,
             "DIMASSOC intersection type is retained while typed output checks edge completeness");
    intersectionType.handle = 0x211u;
    intersectionType.m_associativityFlags = 1u;
    std::ostringstream incompleteIntersectionOutput;
    incompleteIntersectionOutput << "sentinel";
    dxfRW incompleteIntersectionWriter("");
    incompleteIntersectionWriter.version = DRW::AC1032;
    incompleteIntersectionWriter.writer =
        std::make_unique<dxfWriterAscii>(&incompleteIntersectionOutput);
    t.expect(!incompleteIntersectionWriter.writeDimensionAssociation(
                 &intersectionType)
                 && incompleteIntersectionOutput.str() == "sentinel",
             "DIMASSOC intersection type without group 332 fails before publication");

    DRW_DimensionAssociation missingMainGeometry;
    missingMainGeometry.handle = 0x212u;
    missingMainGeometry.m_associativityFlags = 1u;
    DRW_DimensionAssociationOsnapRef missingMainRef;
    missingMainRef.m_className = "AcDbOsnapPointRef";
    missingMainRef.m_hasObjectOsnapType = true;
    missingMainRef.m_objectOsnapType = 6u;
    missingMainRef.m_hasIntersectionObjectHandle = true;
    missingMainRef.m_intersectionObjectHandle = 0xC1u;
    missingMainGeometry.m_osnapRefs.push_back(missingMainRef);
    std::ostringstream missingMainOutput;
    missingMainOutput << "sentinel";
    dxfRW missingMainWriter("");
    missingMainWriter.version = DRW::AC1032;
    missingMainWriter.writer =
        std::make_unique<dxfWriterAscii>(&missingMainOutput);
    t.expect(!missingMainWriter.writeDimensionAssociation(&missingMainGeometry)
                 && missingMainOutput.str() == "sentinel",
             "DIMASSOC intersection type requires both geometry handles");
}

void testDxfProxyGraphicsStayOutOfAcis(TestContext& t) {
    const std::vector<std::uint8_t> expectedAcis {'A', 'C', 'I', 'S'};
    const std::string modelerRecords =
        "92\n2\n310\nAABB\n"
        "100\nAcDbModelerGeometry\n70\n1\n310\n41434953\n";
    for (DRW::ETYPE type : {DRW::E3DSOLID, DRW::REGION, DRW::BODY}) {
        ExposedModelerGeometry modeler(type);
        t.expect(parseDxfRecords(modeler, modelerRecords)
                     && modeler.numProxyGraph == 2
                     && modeler.proxyGraphics == std::string("\xAA\xBB", 2)
                     && modeler.m_modelerVersion == 1
                     && modeler.m_rawBytes == expectedAcis,
                 "MODELER_GEOMETRY keeps proxy graphics out of ACIS payload");
    }

    for (const char* countCode : {"92", "160"}) {
        ExposedSurface surface;
        const std::string records = std::string(countCode)
            + "\n2\n310\nAABB\n"
              "100\nAcDbModelerGeometry\n70\n1\n310\n41434953\n"
              "100\nAcDbSurface\n71\n4\n72\n5\n";
        t.expect(parseDxfRecords(surface, records)
                     && surface.numProxyGraph == 2
                     && surface.proxyGraphics == std::string("\xAA\xBB", 2)
                     && surface.modelerFormatVersion == 1
                     && surface.uIsolines == 4 && surface.vIsolines == 5
                     && surface.rawAcisData == expectedAcis,
                 "SURFACE keeps proxy graphics out of ACIS payload");
    }

    const auto readAscii = [&t](std::string content,
                                FuzzInterface& capture) {
        dxfRW reader("");
        t.expect(reader.readAscii(&capture, true, content),
                 "DXF façade accepts proxy/ACIS in-memory records");
    };
    for (const char* name : {"3DSOLID", "REGION", "BODY"}) {
        FuzzInterface capture;
        const std::string content =
            std::string("0\nSECTION\n2\nENTITIES\n0\n") + name
            + "\n5\n710\n330\n1F\n100\nAcDbEntity\n8\n0\n"
              "92\n2\n310\nAABB\n"
              "100\nAcDbModelerGeometry\n70\n1\n310\n41434953\n"
              "0\nENDSEC\n0\nEOF\n";
        readAscii(content, capture);
        t.expect(capture.modelerGeometryCount == 1u
                     && capture.lastModelerGeometry.numProxyGraph == 2
                     && capture.lastModelerGeometry.proxyGraphics
                            == std::string("\xAA\xBB", 2)
                     && capture.lastModelerGeometry.m_rawBytes == expectedAcis,
                 "DXF façade keeps modeler proxy graphics out of ACIS payload");
    }
    for (const char* countCode : {"92", "160"}) {
        FuzzInterface capture;
        const std::string content =
            std::string("0\nSECTION\n2\nENTITIES\n0\nPLANESURFACE\n"
                        "5\n700\n330\n1F\n100\nAcDbEntity\n8\n0\n")
            + countCode
            + "\n2\n310\nAABB\n100\nAcDbModelerGeometry\n70\n1\n"
              "310\n41434953\n100\nAcDbSurface\n71\n4\n72\n5\n"
              "0\nENDSEC\n0\nEOF\n";
        readAscii(content, capture);
        t.expect(capture.surfaceCount == 1u
                     && capture.lastSurface.numProxyGraph == 2
                     && capture.lastSurface.proxyGraphics
                            == std::string("\xAA\xBB", 2)
                     && capture.lastSurface.modelerFormatVersion == 1
                     && capture.lastSurface.uIsolines == 4
                     && capture.lastSurface.vIsolines == 5
                     && capture.lastSurface.rawAcisData == expectedAcis,
                 "DXF façade keeps surface proxy graphics out of ACIS payload");
    }
}

void testDxfThreeCornerFaceFallback(TestContext& t) {
    const std::string facePrefix =
        "0\nSECTION\n2\nENTITIES\n0\n3DFACE\n5\n701\n8\n0\n"
        "10\n1\n20\n2\n30\n3\n"
        "11\n4\n21\n5\n31\n6\n"
        "12\n7\n22\n8\n32\n9\n";
    const std::string suffix = "70\n15\n0\nENDSEC\n0\nEOF\n";

    dxfRW validReader("");
    FuzzInterface validCapture;
    std::string validContent = facePrefix + suffix;
    t.expect(validReader.readAscii(&validCapture, false, validContent)
                 && validCapture.faceCount == 1u
                 && validCapture.last3dFace.fourPoint.x == 7.0
                 && validCapture.last3dFace.fourPoint.y == 8.0
                 && validCapture.last3dFace.fourPoint.z == 9.0
                 && validCapture.last3dFace.invisibleflag
                        == DRW_3Dface::AllEdges,
             "DXF 3DFACE without corner four duplicates corner three");

    for (int edgeFlags = DRW_3Dface::NoEdge;
         edgeFlags <= DRW_3Dface::AllEdges; ++edgeFlags) {
        dxfRW flagsReader("");
        FuzzInterface flagsCapture;
        std::string flagsContent = facePrefix + "70\n"
            + std::to_string(edgeFlags) + "\n0\nENDSEC\n0\nEOF\n";
        t.expect(flagsReader.readAscii(&flagsCapture, false, flagsContent)
                     && flagsCapture.faceCount == 1u
                     && flagsCapture.last3dFace.invisibleflag == edgeFlags,
                 "DXF 3DFACE accepts each documented edge-flag combination");
    }

    dxfRW malformedReader("");
    FuzzInterface malformedCapture;
    std::string malformedContent = facePrefix + "13\n10\n" + suffix;
    t.expect(!malformedReader.readAscii(&malformedCapture, false,
                                        malformedContent)
                 && malformedCapture.faceCount == 0u,
             "DXF 3DFACE rejects a half-present fourth corner");

    for (const int invalidFlags : {-1, 16, 31}) {
        dxfRW invalidFlagsReader("");
        FuzzInterface invalidFlagsCapture;
        std::string invalidFlagsContent = facePrefix + "70\n"
            + std::to_string(invalidFlags) + "\n0\nENDSEC\n0\nEOF\n";
        t.expect(!invalidFlagsReader.readAscii(&invalidFlagsCapture, false,
                                               invalidFlagsContent)
                     && invalidFlagsCapture.faceCount == 0u,
                 "DXF 3DFACE rejects invisible-edge bits outside mask 0x0F");
    }
}

void testDxfSplinePointComponentOrder(TestContext& t) {
    class SplineCapture final : public FuzzInterface {
    public:
        void addSpline(const DRW_Spline* value) override {
            if (value != nullptr)
                splines.push_back(*value);
        }
        void addLine(const DRW_Line& value) override {
            ++lineCount;
            line = value;
        }

        std::vector<DRW_Spline> splines;
        std::size_t lineCount = 0;
        DRW_Line line;
    };

    const auto emitInput = [](dxfWriter& writer) {
        const auto text = [&writer](int code, const char* value) {
            return writer.writeString(code, value);
        };
        const auto shortInteger = [&writer](int code, int value) {
            return writer.writeInt16(code, value);
        };
        const auto real = [&writer](int code, double value) {
            return writer.writeDouble(code, value);
        };
        const auto beginSpline = [&text, &shortInteger, &real](
            const char* handle, int controlCount, int fitCount) {
            return text(0, "SPLINE") && text(5, handle)
                && text(100, "AcDbEntity") && text(8, "0")
                && text(100, "AcDbSpline") && shortInteger(70, 0)
                && shortInteger(71, 2)
                && shortInteger(72, controlCount == 0 ? 0 : 6)
                && shortInteger(73, controlCount)
                && shortInteger(74, fitCount)
                && real(42, 0.0000001) && real(43, 0.0000001)
                && real(44, 0.0000001);
        };

        bool ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "ENTITIES")
            && beginSpline("7A1", 3, 0);
        if (!ok)
            return false;
        for (double knot : {0.0, 0.0, 0.0, 1.0, 1.0, 1.0})
            ok = ok && real(40, knot);
        // The three component arrays are valid but deliberately not in the
        // conventional X/Y/Z sequence.
        for (double y : {2.0, 5.0, 8.0})
            ok = ok && real(20, y);
        for (double z : {3.0, 6.0, 9.0})
            ok = ok && real(30, z);
        for (double x : {1.0, 4.0, 7.0})
            ok = ok && real(10, x);

        ok = ok && beginSpline("7A2", 0, 3);
        // Fit-point arrays use their own 11/21/31 occurrence ordinals.
        for (double y : {12.0, 15.0, 18.0})
            ok = ok && real(21, y);
        for (double z : {13.0, 16.0, 19.0})
            ok = ok && real(31, z);
        for (double x : {11.0, 14.0, 17.0})
            ok = ok && real(11, x);

        return ok && text(0, "LINE") && text(5, "7A3")
            && text(8, "0") && real(10, 10.0) && real(20, 20.0)
            && real(30, 30.0) && real(11, 40.0) && real(21, 50.0)
            && real(31, 60.0) && text(0, "ENDSEC")
            && text(0, "EOF");
    };
    const auto pointListMatches = [](
        const std::vector<std::shared_ptr<DRW_Coord>>& points,
        const std::array<std::array<double, 3>, 3>& expected) {
        if (points.size() != expected.size())
            return false;
        for (std::size_t index = 0; index < expected.size(); ++index) {
            if (points[index] == nullptr
                || points[index]->x != expected[index][0]
                || points[index]->y != expected[index][1]
                || points[index]->z != expected[index][2])
                return false;
        }
        return true;
    };
    const std::array<std::array<double, 3>, 3> expectedControlPoints{{
        {{1.0, 2.0, 3.0}}, {{4.0, 5.0, 6.0}}, {{7.0, 8.0, 9.0}}
    }};
    const std::array<std::array<double, 3>, 3> expectedFitPoints{{
        {{11.0, 12.0, 13.0}}, {{14.0, 15.0, 16.0}}, {{17.0, 18.0, 19.0}}
    }};
    const auto captureMatches = [&](const SplineCapture& capture) {
        return capture.splines.size() == 2u
            && pointListMatches(capture.splines[0].controllist,
                                expectedControlPoints)
            && capture.splines[0].fitlist.empty()
            && capture.splines[1].controllist.empty()
            && pointListMatches(capture.splines[1].fitlist,
                                expectedFitPoints)
            && capture.lineCount == 1u
            && capture.line.basePoint.x == 10.0
            && capture.line.basePoint.y == 20.0
            && capture.line.basePoint.z == 30.0
            && capture.line.secPoint.x == 40.0
            && capture.line.secPoint.y == 50.0
            && capture.line.secPoint.z == 60.0;
    };

    std::ostringstream asciiBytes;
    dxfWriterAscii asciiWriter(&asciiBytes);
    asciiWriter.setVersion("AC1027", true);
    const bool asciiWritten = emitInput(asciiWriter);
    std::string asciiContent = asciiBytes.str();
    dxfRW asciiReader("");
    SplineCapture asciiCapture;
    const bool asciiRead = asciiWritten
        && asciiReader.readAscii(&asciiCapture, false, asciiContent);
    if (!asciiRead || !captureMatches(asciiCapture)) {
        std::cerr << "SPLINE ASCII diagnostic: written=" << asciiWritten
                  << " read=" << asciiRead << " splines="
                  << asciiCapture.splines.size() << " lines="
                  << asciiCapture.lineCount;
        for (const DRW_Spline& spline : asciiCapture.splines)
            std::cerr << " controls=" << spline.controllist.size()
                      << " fits=" << spline.fitlist.size();
        std::cerr << '\n';
    }
    t.expect(asciiRead && captureMatches(asciiCapture),
             "ASCII DXF SPLINE control/fit components ignore legal group-code order");

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::filesystem::path binaryPath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-spline-component-order-" + std::to_string(nonce)
           + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{binaryPath};
    std::ostringstream binaryBytes(std::ios::out | std::ios::binary);
    binaryBytes << "AutoCAD Binary DXF\r\n";
    binaryBytes.put(static_cast<char>(26));
    binaryBytes.put('\0');
    dxfWriterBinary binaryWriter(&binaryBytes);
    binaryWriter.setVersion("AC1027", true);
    const bool binaryWritten = emitInput(binaryWriter);
    const std::string binaryContent = binaryBytes.str();
    {
        std::ofstream output(binaryPath, std::ios::binary);
        output.write(binaryContent.data(),
                     static_cast<std::streamsize>(binaryContent.size()));
    }
    const std::string binaryFilename = binaryPath.string();
    dxfRW binaryReader(binaryFilename.c_str());
    SplineCapture binaryCapture;
    const bool binaryRead = binaryWritten && binaryReader.read(
        &binaryCapture, false);
    if (!binaryRead || !captureMatches(binaryCapture)) {
        std::cerr << "SPLINE Binary diagnostic: written=" << binaryWritten
                  << " read=" << binaryRead << " splines="
                  << binaryCapture.splines.size() << " lines="
                  << binaryCapture.lineCount;
        for (const DRW_Spline& spline : binaryCapture.splines)
            std::cerr << " controls=" << spline.controllist.size()
                      << " fits=" << spline.fitlist.size();
        std::cerr << '\n';
    }
    t.expect(binaryRead && captureMatches(binaryCapture),
             "Binary DXF SPLINE control/fit components ignore legal group-code order and preserve following LINE");
}

void testDxfSolidTraceCornerMapping(TestContext& t) {
    const std::string sectionStart = "0\nSECTION\n2\nENTITIES\n";
    const std::string sectionEnd = "0\nENDSEC\n0\nEOF\n";
    const std::string solidPrefix =
        sectionStart + "0\nSOLID\n5\n702\n8\n0\n"
        "10\n1\n20\n2\n30\n3\n"
        "11\n4\n21\n5\n31\n6\n"
        "12\n7\n22\n8\n32\n9\n";

    dxfRW threeCornerReader("");
    FuzzInterface threeCornerCapture;
    std::string threeCornerContent = solidPrefix + sectionEnd;
    t.expect(threeCornerReader.readAscii(&threeCornerCapture, false,
                                         threeCornerContent)
                 && threeCornerCapture.solidCount == 1u
                 && threeCornerCapture.lastSolid.thirdPoint.x == 7.0
                 && threeCornerCapture.lastSolid.thirdPoint.y == 8.0
                 && threeCornerCapture.lastSolid.thirdPoint.z == 9.0
                 && threeCornerCapture.lastSolid.fourPoint.x == 7.0
                 && threeCornerCapture.lastSolid.fourPoint.y == 8.0
                 && threeCornerCapture.lastSolid.fourPoint.z == 9.0,
             "DXF three-corner SOLID duplicates corner three as corner four");

    const std::string fourCornerSolid = solidPrefix
        + "13\n10\n23\n11\n33\n12\n" + sectionEnd;
    dxfRW solidReader("");
    FuzzInterface solidCapture;
    std::string solidContent = fourCornerSolid;
    t.expect(solidReader.readAscii(&solidCapture, false, solidContent)
                 && solidCapture.solidCount == 1u
                 && solidCapture.lastSolid.basePoint.x == 1.0
                 && solidCapture.lastSolid.secPoint.y == 5.0
                 && solidCapture.lastSolid.thirdPoint.z == 9.0
                 && solidCapture.lastSolid.fourPoint.x == 10.0
                 && solidCapture.lastSolid.fourPoint.y == 11.0
                 && solidCapture.lastSolid.fourPoint.z == 12.0,
             "DXF SOLID keeps numbered corner groups in their indexed fields");

    const std::string traceRecord = sectionStart
        + "0\nTRACE\n5\n703\n8\n0\n"
        "10\n1\n20\n2\n30\n3\n"
        "11\n4\n21\n5\n31\n6\n"
        "12\n7\n22\n8\n32\n9\n"
        "13\n10\n23\n11\n33\n12\n"
        "39\n2.5\n210\n0\n220\n0\n230\n-1\n" + sectionEnd;
    dxfRW traceRawReader("");
    FuzzInterface traceRawCapture;
    std::string traceRawContent = traceRecord;
    t.expect(traceRawReader.readAscii(&traceRawCapture, false,
                                      traceRawContent)
                 && traceRawCapture.traceCount == 1u
                 && traceRawCapture.lastTrace.basePoint.x == 1.0
                 && traceRawCapture.lastTrace.basePoint.y == 2.0
                 && traceRawCapture.lastTrace.basePoint.z == 3.0
                 && traceRawCapture.lastTrace.fourPoint.x == 10.0
                 && traceRawCapture.lastTrace.fourPoint.y == 11.0
                 && traceRawCapture.lastTrace.fourPoint.z == 12.0
                 && traceRawCapture.lastTrace.thickness == 2.5
                 && traceRawCapture.lastTrace.extPoint.z == -1.0,
             "DXF TRACE ext=false preserves indexed OCS corners and extrusion");

    dxfRW traceWcsReader("");
    FuzzInterface traceWcsCapture;
    std::string traceWcsContent = traceRecord;
    t.expect(traceWcsReader.readAscii(&traceWcsCapture, true,
                                      traceWcsContent)
                 && traceWcsCapture.traceCount == 1u
                 && traceWcsCapture.lastTrace.basePoint.x == -1.0
                 && traceWcsCapture.lastTrace.basePoint.y == 2.0
                 && traceWcsCapture.lastTrace.basePoint.z == -3.0
                 && traceWcsCapture.lastTrace.fourPoint.x == -10.0
                 && traceWcsCapture.lastTrace.fourPoint.y == 11.0
                 && traceWcsCapture.lastTrace.fourPoint.z == -12.0
                 && traceWcsCapture.lastTrace.extPoint.z == -1.0,
             "DXF TRACE ext=true applies the negative-normal OCS basis once");

    dxfRW malformedSolidReader("");
    FuzzInterface malformedSolidCapture;
    std::string malformedSolidContent = solidPrefix + "13\n10\n" + sectionEnd;
    t.expect(!malformedSolidReader.readAscii(&malformedSolidCapture, false,
                                             malformedSolidContent)
                 && malformedSolidCapture.solidCount == 0u,
             "DXF SOLID rejects a half-present fourth corner before callback");
}

void testDxfEllipseCoordinatesAreWcs(TestContext& t) {
    const std::string content =
        "0\nSECTION\n2\nENTITIES\n0\nELLIPSE\n5\n704\n8\n0\n"
        "10\n2\n20\n3\n30\n4\n"
        "11\n5\n21\n6\n31\n0\n"
        "40\n0.5\n41\n0.25\n42\n2.5\n"
        "210\n0\n220\n0\n230\n-1\n"
        "0\nENDSEC\n0\nEOF\n";
    const auto preservesWcsEllipse = [&content](bool applyExt) {
        dxfRW reader("");
        FuzzInterface capture;
        std::string input = content;
        return reader.readAscii(&capture, applyExt, input)
            && capture.ellipseCount == 1u
            && capture.lastEllipse.basePoint.x == 2.0
            && capture.lastEllipse.basePoint.y == 3.0
            && capture.lastEllipse.basePoint.z == 4.0
            && capture.lastEllipse.secPoint.x == 5.0
            && capture.lastEllipse.secPoint.y == 6.0
            && capture.lastEllipse.secPoint.z == 0.0
            && capture.lastEllipse.extPoint.x == 0.0
            && capture.lastEllipse.extPoint.y == 0.0
            && capture.lastEllipse.extPoint.z == -1.0
            && capture.lastEllipse.ratio == 0.5
            && capture.lastEllipse.staparam == 0.25
            && capture.lastEllipse.endparam == 2.5;
    };
    t.expect(preservesWcsEllipse(false),
             "DXF ELLIPSE ext=false preserves WCS center and major axis");
    t.expect(preservesWcsEllipse(true),
             "DXF ELLIPSE ext=true does not transform WCS coordinates twice");
}

void testDxfArcCircleRequireExtrusionDirection(TestContext& t) {
    const std::string sectionStart = "0\nSECTION\n2\nENTITIES\n0\n";
    const std::string sectionEnd = "0\nENDSEC\n0\nEOF\n";
    const auto entityRecords = [&](bool arc, const std::string& normal,
                                   const char* radius = "2.5") {
        std::string records = sectionStart + (arc ? "ARC\n" : "CIRCLE\n")
            + "5\n705\n8\n0\n10\n2\n20\n3\n30\n4\n40\n"
            + radius + "\n";
        if (arc)
            records += "50\n15\n51\n75\n";
        records += normal + sectionEnd;
        return records;
    };

    for (bool arc : {false, true}) {
        for (bool applyExt : {false, true}) {
            for (const auto& invalidNormal : {
                     std::pair<const char*, const char*>{
                         "210\n0\n220\n0\n230\n0\n", "zero"},
                     {"210\nnan\n220\n0\n230\n1\n", "non-finite"}}) {
                FuzzInterface capture;
                dxfRW reader("");
                std::string malformed = entityRecords(arc, invalidNormal.first);
                const bool read = reader.readAscii(&capture, applyExt, malformed);
                t.expect(!read && capture.arcCount == 0u
                             && capture.circleCount == 0u,
                         arc ? "DXF ARC rejects an invalid extrusion direction before callback"
                         : "DXF CIRCLE rejects an invalid extrusion direction before callback");
            }

            for (const auto& invalidRadius : {
                     std::pair<const char*, const char*>{"0", "zero"},
                     {"-2.5", "negative"}, {"nan", "non-finite"}}) {
                FuzzInterface capture;
                dxfRW reader("");
                std::string malformed =
                    entityRecords(arc, "", invalidRadius.first);
                const bool read = reader.readAscii(&capture, applyExt, malformed);
                t.expect(!read && capture.arcCount == 0u
                             && capture.circleCount == 0u,
                         arc ? "DXF ARC rejects a nonpositive or non-finite radius before callback"
                             : "DXF CIRCLE rejects a nonpositive or non-finite radius before callback");
            }
        }

        for (bool applyExt : {false, true}) {
            FuzzInterface capture;
            dxfRW reader("");
            std::string valid = entityRecords(arc, "");
            const bool read = reader.readAscii(&capture, applyExt, valid);
            bool fieldsMatch = false;
            if (arc) {
                fieldsMatch = capture.arcCount == 1u
                    && capture.circleCount == 0u
                    && capture.lastArc.extPoint.x == 0.0
                    && capture.lastArc.extPoint.y == 0.0
                    && capture.lastArc.extPoint.z == 1.0
                    && capture.lastArc.basePoint.x == 2.0
                    && capture.lastArc.basePoint.y == 3.0
                    && capture.lastArc.basePoint.z == 4.0
                    && capture.lastArc.radious == 2.5
                    && capture.lastArc.staangle == 15.0 / ARAD
                    && capture.lastArc.endangle == 75.0 / ARAD;
            } else {
                fieldsMatch = capture.circleCount == 1u
                    && capture.arcCount == 0u
                    && capture.lastCircle.extPoint.x == 0.0
                    && capture.lastCircle.extPoint.y == 0.0
                    && capture.lastCircle.extPoint.z == 1.0
                    && capture.lastCircle.basePoint.x == 2.0
                    && capture.lastCircle.basePoint.y == 3.0
                    && capture.lastCircle.basePoint.z == 4.0
                    && capture.lastCircle.radious == 2.5;
            }
            t.expect(read && fieldsMatch,
                     arc ? "DXF ARC accepts omitted default extrusion"
                         : "DXF CIRCLE accepts omitted default extrusion");
        }

        for (bool applyExt : {false, true}) {
            FuzzInterface capture;
            dxfRW reader("");
            std::string valid = entityRecords(
                arc, "210\n0.6\n220\n0\n230\n0.8\n");
            const bool read = reader.readAscii(&capture, applyExt, valid);
            const DRW_Coord expectedCenter = applyExt
                ? DRW_Coord(0.0, 2.0, 5.0)
                : DRW_Coord(2.0, 3.0, 4.0);
            bool fieldsMatch = false;
            if (arc) {
                fieldsMatch = capture.arcCount == 1u
                    && capture.circleCount == 0u
                    && capture.lastArc.extPoint.x == 0.6
                    && capture.lastArc.extPoint.y == 0.0
                    && capture.lastArc.extPoint.z == 0.8
                    && std::abs(capture.lastArc.basePoint.x
                                - expectedCenter.x) < 1.0e-12
                    && std::abs(capture.lastArc.basePoint.y
                                - expectedCenter.y) < 1.0e-12
                    && std::abs(capture.lastArc.basePoint.z
                                - expectedCenter.z) < 1.0e-12
                    && capture.lastArc.staangle == 15.0 / ARAD
                    && capture.lastArc.endangle == 75.0 / ARAD;
            } else {
                fieldsMatch = capture.circleCount == 1u
                    && capture.arcCount == 0u
                    && capture.lastCircle.extPoint.x == 0.6
                    && capture.lastCircle.extPoint.y == 0.0
                    && capture.lastCircle.extPoint.z == 0.8
                    && std::abs(capture.lastCircle.basePoint.x
                                - expectedCenter.x) < 1.0e-12
                    && std::abs(capture.lastCircle.basePoint.y
                                - expectedCenter.y) < 1.0e-12
                    && std::abs(capture.lastCircle.basePoint.z
                                - expectedCenter.z) < 1.0e-12;
            }
            t.expect(read && fieldsMatch,
                     arc ? "DXF ARC retains a valid oblique OCS direction"
                         : "DXF CIRCLE retains a valid oblique OCS direction");
        }
    }

    const auto writerRejectsInvalidNormal = [](bool binary, bool arc,
                                                bool nonfinite) {
        std::ostringstream output(std::ios::binary);
        dxfRW owner("");
        owner.version = DRW::AC1015;
        owner.binFile = binary;
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);

        DRW_Circle circle;
        circle.basePoint = DRW_Coord(2.0, 3.0, 4.0);
        circle.radious = 2.5;
        circle.extPoint = nonfinite
            ? DRW_Coord(std::numeric_limits<double>::quiet_NaN(), 0.0, 1.0)
            : DRW_Coord(0.0, 0.0, 0.0);
        if (!arc)
            return !owner.writeCircle(&circle) && output.str().empty();

        DRW_Arc value;
        value.basePoint = circle.basePoint;
        value.radious = circle.radious;
        value.extPoint = circle.extPoint;
        value.staangle = 15.0 / ARAD;
        value.endangle = 75.0 / ARAD;
        return !owner.writeArc(&value) && output.str().empty();
    };
    for (bool binary : {false, true}) {
        for (bool nonfinite : {false, true}) {
            t.expect(writerRejectsInvalidNormal(binary, false, nonfinite),
                     binary ? "binary DXF writer rejects invalid-normal CIRCLE atomically"
                            : "ASCII DXF writer rejects invalid-normal CIRCLE atomically");
            t.expect(writerRejectsInvalidNormal(binary, true, nonfinite),
                     binary ? "binary DXF writer rejects invalid-normal ARC atomically"
                            : "ASCII DXF writer rejects invalid-normal ARC atomically");
        }
    }

    const auto writerRejectsInvalidRadius = [](DRW::Version version,
                                                bool binary, bool arc,
                                                double radius) {
        std::ostringstream output(std::ios::binary);
        dxfRW owner("");
        owner.version = version;
        owner.binFile = binary;
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);

        DRW_Circle circle;
        circle.basePoint = DRW_Coord(2.0, 3.0, 4.0);
        circle.radious = radius;
        if (!arc)
            return !owner.writeCircle(&circle) && output.str().empty();

        DRW_Arc value;
        value.basePoint = circle.basePoint;
        value.radious = circle.radious;
        value.staangle = 15.0 / ARAD;
        value.endangle = 75.0 / ARAD;
        return !owner.writeArc(&value) && output.str().empty();
    };
    const std::vector<double> invalidRadii = {
        0.0, -2.5, std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity()};
    for (DRW::Version version : {DRW::AC1015, DRW::AC1009}) {
        for (bool binary : {false, true}) {
            if (version == DRW::AC1009 && binary)
                continue;
            for (double radius : invalidRadii) {
                t.expect(writerRejectsInvalidRadius(
                             version, binary, false, radius),
                         binary ? "binary DXF writer rejects invalid CIRCLE radius before record output"
                                : "ASCII DXF writer rejects invalid CIRCLE radius before record output");
                t.expect(writerRejectsInvalidRadius(
                             version, binary, true, radius),
                         binary ? "binary DXF writer rejects invalid ARC radius before record output"
                                : "ASCII DXF writer rejects invalid ARC radius before record output");
            }
        }
    }
}
}
