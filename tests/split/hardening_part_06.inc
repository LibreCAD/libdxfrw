#line 10990 "tests/hardening_tests.cpp"
namespace {
void testDxfLTypeRetainedTextBudget(TestContext& t) {
    const std::string description = "current linetype description";
    const std::string firstText = "first dash";
    const std::string oldFinalText = "old dash";
    const std::string longText(256u, 'X');
    const std::size_t expectedOwnerBytes = 6u + description.size()
        + firstText.size() + longText.size();

    for (const bool binary : {false, true}) {
        const std::string records = generatedLTypeBudgetWire(binary, false);
        t.expect(!records.empty(), "generated LTYPE owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](const std::string& sourceRecords,
                                           std::size_t limit,
                                           DRW_LType* output,
                                           std::shared_ptr<DxfReadRetainedBudget>*
                                               outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedLType lineType;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!lineType.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = lineType;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        DRW_LType admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.name == "DASHED"
                     && admitted.desc == description
                     && admitted.segments.size() == 2u
                     && admitted.segments[0].text == firstText
                     && admitted.segments[1].text == longText
                     && admittedBudget->used() == expectedOwnerBytes,
                 "LTYPE name, description and all dash text retain exact logical bytes after record teardown");

        if (exact) {
            DRW_LType copied(admitted);
            DRW_LType moved(std::move(copied));
            admitted.reset();
            copied.reset();
            const bool copyLifetime = admittedBudget->used()
                    == expectedOwnerBytes
                && moved.desc == description && moved.segments.size() == 2u
                && moved.segments[0].text == firstText
                && moved.segments[1].text == longText;
            moved.reset();
            t.expect(copyLifetime && admittedBudget->used() == 0u,
                     "copied/moved LTYPE retains its shared parsed-string lease until final reset");
        }

        if (exactCap != 0u) {
            DRW_LType rejected;
            std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
            const bool under = parseRecords(records, exactCap - 1u, &rejected,
                                            &rejectedBudget);
            t.expect(!under && rejectedBudget != nullptr
                         && rejectedBudget->exceeded()
                         && rejected.desc == description
                         && rejected.segments.size() == 2u
                         && rejected.segments[0].text == firstText
                         && rejected.segments[1].text == oldFinalText,
                     "one-byte-under LTYPE replacement refuses before changing the previous dash text");
        }

        const std::string resetSegmentsRecords =
            generatedLTypeBudgetWire(binary, false, true);
        DRW_LType resized;
        std::shared_ptr<DxfReadRetainedBudget> resizedBudget;
        const bool resizedParsed = parseRecords(
            resetSegmentsRecords, resetSegmentsRecords.size() * 16u + 4096u,
            &resized, &resizedBudget);
        t.expect(resizedParsed && resizedBudget != nullptr
                     && resized.desc == description
                     && resized.segments.size() == 1u
                     && resized.segments[0].text == "reset dash"
                     && resizedBudget->used() == 6u + description.size()
                         + std::string("reset dash").size(),
                 "repeated LTYPE group 73 releases superseded parsed segment-text charges");

        const std::string drawing = generatedLTypeBudgetWire(binary, true);
        t.expect(!drawing.empty(), "generated LTYPE TABLES drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-ltype-retained-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath, std::ios::binary);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(), "binary LTYPE TABLES source is written to temporary storage");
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

        const std::string ac1024Drawing = generatedLTypeBudgetWire(
            binary, true, false, 2, "AC1024");
        t.expect(!ac1024Drawing.empty(),
                 "generated AC1024 LTYPE text drawing is writable");
        if (!ac1024Drawing.empty()) {
            if (binary) {
                std::ofstream output(binaryPath,
                                    std::ios::binary | std::ios::trunc);
                output.write(ac1024Drawing.data(),
                             static_cast<std::streamsize>(
                                 ac1024Drawing.size()));
                t.expect(output.good(),
                         "generated binary AC1024 LTYPE source is written to temporary storage");
            }
            const std::string ac1024Filename = binaryPath.string();
            dxfRW ac1024Codec(
                binary ? ac1024Filename.c_str() : nullptr);
            ac1024Codec.setDxfReadRetainedByteBudget(
                ac1024Drawing.size() * 16u + 4096u);
            LTypeBudgetCapture ac1024Capture;
            bool ac1024Read = false;
            if (binary) {
                ac1024Read = ac1024Codec.read(&ac1024Capture, false);
            } else {
                std::string content = ac1024Drawing;
                ac1024Read = ac1024Codec.readAscii(
                    &ac1024Capture, false, content);
            }
            t.expect(ac1024Read && ac1024Capture.count == 2u
                         && ac1024Capture.values.size() == 2u
                         && ac1024Capture.values[0].name == "DASHED"
                         && ac1024Capture.values[0].segments.size() == 2u
                         && ac1024Capture.values[0].segments[0].text
                             == firstText
                         && ac1024Capture.values[0].segments[1].text
                             == longText
                         && ac1024Capture.values[1].name == "SENTINEL_LTYPE"
                         && ac1024Capture.values[1].desc == "following row",
                     "AC1024 ASCII/Binary text LTYPE retains exact dash text and following-row identity");
            if (binary) {
                std::ofstream output(binaryPath,
                                    std::ios::binary | std::ios::trunc);
                output.write(drawing.data(),
                             static_cast<std::streamsize>(drawing.size()));
                t.expect(output.good(),
                         "binary AC1027 LTYPE budget source is restored after AC1024 profile check");
            }
        }

        const auto fullReadSucceeds = [&](std::size_t limit) {
            const std::string filename = binaryPath.string();
            dxfRW codec(binary ? filename.c_str() : nullptr);
            codec.setDxfReadRetainedByteBudget(limit);
            LTypeBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.count == 2u
                && capture.values.size() == 2u
                && capture.values[0].desc == description
                && capture.values[0].segments.size() == 2u
                && capture.values[0].segments[0].text == firstText
                && capture.values[0].segments[1].text == longText
                && capture.values[1].name == "SENTINEL_LTYPE"
                && capture.values[1].desc == "following row";
        };
        low = 0u;
        high = drawing.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t facadeExactCap = low;

        const std::string filename = binaryPath.string();
        dxfRW codec(binary ? filename.c_str() : nullptr);
        LTypeBudgetCapture capture;
        codec.setDxfReadRetainedByteBudget(facadeExactCap - 1u);
        bool refused = false;
        if (binary) {
            refused = !codec.read(&capture, false);
        } else {
            std::string content = drawing;
            refused = !codec.readAscii(&capture, false, content);
        }
        const std::size_t callbacksAfterRefusal = capture.count;
        const bool contextUnpublished =
            codec.getReadingContext()->lineTypeNameMap.empty();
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
                 "one-byte-under LTYPE TABLES input is refused before its callback");
        t.expect(contextUnpublished,
                 "one-byte-under LTYPE name-map reservation refuses before publishing parser context");
        t.expect(resourceDiagnostic,
                 "LTYPE retained-byte refusal reports its resource diagnostic");
        t.expect(retried && capture.count == 2u
                     && capture.values.size() == 2u
                     && capture.values[0].desc == description
                     && capture.values[0].segments.size() == 2u
                     && capture.values[0].segments[1].text == longText
                     && capture.values[1].name == "SENTINEL_LTYPE",
                 "same-facade exact-budget retry recovers the LTYPE row and following-row sentinel");
        const std::string sentinelName = "SENTINEL_LTYPE";
        const std::string sentinelDescription = "following row";
        const std::size_t expectedFullRetainedBytes = expectedOwnerBytes
            + sentinelName.size() + sentinelDescription.size()
            + std::string("DASHED").size() + sentinelName.size();
        const auto retainedBudget = codec.m_activeDxfReadRetainedBudget;
        t.expect(retried && codec.getReadingContext() != nullptr
                     && codec.getReadingContext()->resolveLineTypeName(0x21)
                            == "DASHED"
                     && codec.getReadingContext()->resolveLineTypeName(0x22)
                            == sentinelName
                     && retainedBudget != nullptr
                     && retainedBudget->used() == expectedFullRetainedBytes,
                 "LTYPE staging moves rows and keeps parser-owned context-name copies charged through read completion");

        const std::string malformedDrawing =
            generatedLTypeBudgetWire(binary, true, false, 0);
        if (binary) {
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(malformedDrawing.data(),
                         static_cast<std::streamsize>(malformedDrawing.size()));
            t.expect(output.good(),
                     "malformed binary LTYPE group-scope control is generated");
        }
        dxfRW malformedCodec(binary ? filename.c_str() : nullptr);
        malformedCodec.setDxfReadRetainedByteBudget(
            malformedDrawing.size() * 16u + 4096u);
        LTypeBudgetCapture malformedCapture;
        bool malformedAccepted = false;
        if (binary) {
            malformedAccepted = malformedCodec.read(&malformedCapture, false);
        } else {
            std::string content = malformedDrawing;
            malformedAccepted = malformedCodec.readAscii(
                &malformedCapture, false, content);
        }
        t.expect(!malformedAccepted && malformedCapture.count == 0u
                     && malformedCodec.getError() == DRW::BAD_CODE_PARSED,
                 "ASCII/Binary group-9 without the 74 text flag refuses before LTYPE publication");
    }
}

void testDxfMLineStyleDescriptionOwnerBudget(TestContext& t) {
    const std::string sourceName = "MLSTYLE";
    const std::string previousDescription = "old";
    const std::string description = "retained description";
    const std::size_t expectedOwnerBytes = sourceName.size()
        + description.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedMLineStyleDescriptionBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated MLINESTYLE description records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_MLineStyle* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedMLineStyle style;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!style.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = style;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedMLineStyle admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.name == sourceName
                     && admitted.description == description
                     && admittedBudget->used() == expectedOwnerBytes,
                 "MLINESTYLE name and replaced description retain only live logical bytes at the exact cap");

        if (exact) {
            ExposedMLineStyle copied(admitted);
            ExposedMLineStyle assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.description == description
                         && assigned.description == description,
                     "MLINESTYLE description lease survives copy construction and assignment");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned MLINESTYLE keeps the description charge after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final MLINESTYLE reset releases its retained description lease");
        }

        if (exactCap != 0u) {
            ExposedMLineStyle rejected;
            std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
            const bool under = parseRecords(records, exactCap - 1u, &rejected,
                                            &rejectedBudget);
            t.expect(!under && rejectedBudget != nullptr
                         && rejectedBudget->exceeded()
                         && rejected.name == sourceName
                         && rejected.description.empty()
                         && rejectedBudget->used() == sourceName.size(),
                     "one-byte-under MLINESTYLE description admission preserves the prior name and charge");
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected MLINESTYLE description admission releases its prior lease on reset");
        }

        const std::string duplicateRecords =
            generatedMLineStyleDescriptionBudgetWire(binary, true);
        ExposedMLineStyle duplicate;
        std::shared_ptr<DxfReadRetainedBudget> duplicateBudget;
        const bool duplicateAccepted = parseRecords(
            duplicateRecords, duplicateRecords.size() * 16u + 4096u,
            &duplicate, &duplicateBudget);
        t.expect(!duplicateAccepted && duplicateBudget != nullptr
                     && !duplicateBudget->exceeded()
                     && duplicate.name == sourceName
                     && duplicate.description == previousDescription
                     && duplicateBudget->used() == sourceName.size()
                         + previousDescription.size(),
                 "duplicate MLINESTYLE description is rejected without replacing the existing value or charge");
    }
}

void testDxfMLeaderStyleTextOwnerBudget(TestContext& t) {
    const std::string styleName = "MLSTYLE";
    const std::string previousText = "old-text";
    const std::string description(128u, 'D');
    const std::string textDefault(256u, 'T');
    const std::size_t expectedOwnerBytes = styleName.size()
        + description.size() + textDefault.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedMLeaderStyleTextBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated MLEADERSTYLE text records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_MLeaderStyle* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedMLeaderStyle style;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!style.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = style;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedMLeaderStyle admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.name == styleName
                     && admitted.description == description
                     && admitted.textDefault == textDefault
                     && admittedBudget->used() == expectedOwnerBytes,
                 "MLEADERSTYLE name, description and default text retain only live logical bytes at the exact replacement-peak cap");
        if (exact) {
            DRW_MLeaderStyle copied(admitted);
            DRW_MLeaderStyle assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.description == description
                         && assigned.textDefault == textDefault,
                     "MLEADERSTYLE retained text lease survives copy construction, assignment, and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned MLEADERSTYLE keeps both text charges after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final MLEADERSTYLE reset releases its retained text lease");
        }

        ExposedMLeaderStyle rejected;
        std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
        const bool under = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &rejected,
                             &rejectedBudget);
        t.expect(under && rejectedBudget != nullptr
                     && rejectedBudget->exceeded()
                     && rejected.name == styleName
                     && rejected.description == description
                     && rejected.textDefault == previousText
                     && rejectedBudget->used() == styleName.size()
                         + description.size() + previousText.size(),
                 "one-byte-under MLEADERSTYLE default-text replacement preserves the previous value and charge");
        if (rejectedBudget != nullptr) {
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected MLEADERSTYLE reset releases its retained text lease");
        }
    }
}

void testDxfVisualStyleDescriptionOwnerBudget(TestContext& t) {
    const std::string previousDescription = "old-visual-style";
    const std::string description(256u, 'V');

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedVisualStyleDescriptionBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated VISUALSTYLE description records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_VisualStyle* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedVisualStyle style;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!style.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = style;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedVisualStyle admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.desc == description
                     && admittedBudget->used() == description.size(),
                 "VISUALSTYLE code-2/code-4 description aliases retain only the replacement value at the exact peak cap");
        if (exact) {
            DRW_VisualStyle copied(admitted);
            DRW_VisualStyle assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == description.size()
                         && copied.desc == description
                         && assigned.desc == description,
                     "VISUALSTYLE description lease survives copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == description.size(),
                     "assigned VISUALSTYLE keeps description charge after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final VISUALSTYLE reset releases retained description charge");
        }

        ExposedVisualStyle rejected;
        std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
        const bool under = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &rejected,
                             &rejectedBudget);
        t.expect(under && rejectedBudget != nullptr
                     && rejectedBudget->exceeded()
                     && rejected.desc == previousDescription
                     && rejectedBudget->used() == previousDescription.size(),
                 "one-byte-under VISUALSTYLE description replacement preserves the old value and charge");
        if (rejectedBudget != nullptr) {
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected VISUALSTYLE reset releases its previous description charge");
        }
    }
}

void testDxfGroupDescriptionOwnerBudget(TestContext& t) {
    const std::string groupName = "GROUP";
    const std::string previousDescription = "old group description";
    const std::string description(256u, 'G');

    for (const bool binary : {false, true}) {
        const std::string records = generatedGroupDescriptionBudgetWire(binary);
        t.expect(!records.empty(), "generated GROUP description records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_Group* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedGroup group;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!group.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = group;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;
        ExposedGroup admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.name == groupName
                     && admitted.m_description == description
                     && admittedBudget->used()
                         == groupName.size() + description.size(),
                 "GROUP name and replaced description retain only live logical bytes at the exact replacement-peak cap");
        if (exact) {
            DRW_Group copied(admitted);
            DRW_Group assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used()
                         == groupName.size() + description.size()
                         && copied.m_description == description
                         && assigned.m_description == description,
                     "GROUP description lease survives copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used()
                         == groupName.size() + description.size(),
                     "assigned GROUP keeps its description charge after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final GROUP reset releases retained name and description charges");
        }

        ExposedGroup rejected;
        std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
        const bool under = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &rejected,
                             &rejectedBudget);
        t.expect(under && rejectedBudget != nullptr
                     && rejectedBudget->exceeded()
                     && rejected.name == groupName
                     && rejected.m_description == previousDescription
                     && rejectedBudget->used()
                         == groupName.size() + previousDescription.size(),
                 "one-byte-under GROUP description replacement preserves the prior value and charge");
        if (rejectedBudget != nullptr) {
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected GROUP reset releases its retained text lease");
        }

        const std::string drawing =
            generatedGroupDescriptionBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated GROUP OBJECTS drawing and sentinel are writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-group-description-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary GROUP OBJECTS input is generated in temporary storage");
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
            GroupBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].handle == 0xAu
                && capture.values[0].m_description == description
                && capture.values[1].handle == 0xBu
                && capture.values[1].m_description
                    == "following description";
        };
        low = 0u;
        high = drawing.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t facadeExactCap = low;
        const std::string filename = binaryPath.string();
        dxfRW codec(binary ? filename.c_str() : nullptr);
        GroupBudgetCapture capture;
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
        t.expect(facadeExactCap != 0u && refused
                     && callbacksAfterRefusal == 0u,
                 "one-byte-under GROUP OBJECTS budget refuses before callbacks");
        t.expect(resourceDiagnostic,
                 "GROUP OBJECTS retained-byte refusal reports ResourceLimit");
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].m_description == description
                     && capture.values[1].m_description
                         == "following description",
                 "same-facade exact-budget retry publishes GROUP and following sentinel");
    }
}

void testDxfTextstyleTextOwnerBudget(TestContext& t) {
    const std::string styleName = "STANDARD";
    const std::string oldFont = "old-font";
    const std::string oldBigFont = "old-bigfont";
    const std::string font = "LiberationSans.ttf";
    const std::string bigFont(256u, 'B');
    const std::size_t expectedOwnerBytes = styleName.size()
        + font.size() + bigFont.size();

    for (const bool binary : {false, true}) {
        const std::string records = generatedTextstyleTextBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated STYLE font-name records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_Textstyle* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedTextstyle style;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!style.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = style;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedTextstyle admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.name == styleName
                     && admitted.font == font
                     && admitted.bigFont == bigFont
                     && admittedBudget->used() == expectedOwnerBytes,
                 "STYLE name, font and bigfont retain only live logical bytes at the exact cap");

        if (exact) {
            ExposedTextstyle copied(admitted);
            ExposedTextstyle assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.font == font
                         && assigned.bigFont == bigFont,
                     "STYLE font-name lease survives copy construction, assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned STYLE keeps font-name charges after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u
                         && assigned.font == "txt"
                         && assigned.bigFont.empty(),
                     "final STYLE reset releases font-name lease and restores defaults");
        }

        if (exactCap != 0u) {
            ExposedTextstyle rejected;
            std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
            const bool under = parseRecords(records, exactCap - 1u, &rejected,
                                            &rejectedBudget);
            t.expect(!under && rejectedBudget != nullptr
                         && rejectedBudget->exceeded()
                         && rejected.name == styleName
                         && rejected.font == font
                         && rejected.bigFont == oldBigFont
                         && rejectedBudget->used() == styleName.size()
                             + font.size() + oldBigFont.size(),
                     "one-byte-under STYLE bigfont replacement preserves the prior value and live charges");
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected STYLE reset releases retained font-name bytes");
        }

        const std::string drawing =
            generatedTextstyleTextBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated STYLE TABLES drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-style-font-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary STYLE TABLES source is generated in temporary storage");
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
            TextstyleBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].name == styleName
                && capture.values[0].font == font
                && capture.values[0].bigFont == bigFont
                && capture.values[1].name == "SENTINEL_STYLE"
                && capture.values[1].font == "next-font";
        };
        low = 0u;
        high = drawing.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t facadeExactCap = low;

        const std::string filename = binaryPath.string();
        dxfRW codec(binary ? filename.c_str() : nullptr);
        TextstyleBudgetCapture capture;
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
                 "one-byte-under STYLE TABLES input is refused before style callbacks");
        t.expect(resourceDiagnostic,
                 "STYLE retained-byte refusal reports its resource diagnostic");
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].font == font
                     && capture.values[0].bigFont == bigFont
                     && capture.values[1].name == "SENTINEL_STYLE",
                 "same-facade exact-budget retry recovers STYLE and following-row sentinel");
    }
}

void testDxfDimstyleTextOwnerBudget(TestContext& t) {
    const std::string longPost(256u, 'P');
    const std::size_t expectedOwnerBytes = std::string("STANDARD").size()
        + longPost.size() + std::string("alternate-post").size()
        + 5u * 2u;

    for (const bool binary : {false, true}) {
        const std::string records = generatedDimstyleTextBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated DIMSTYLE retained-text records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            ExposedDimstyle* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedDimstyle style;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!style.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = style;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedDimstyle admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.name == "STANDARD"
                     && admitted.dimpost == longPost
                     && admitted.dimapost == "alternate-post"
                     && admitted.dimblk == "2B"
                     && admitted.dimblk1 == "2C"
                     && admitted.dimblk2 == "2D"
                     && admitted.dimtxsty == "2A"
                     && admitted.dimldrblk == "2E"
                     && admittedBudget->used() == expectedOwnerBytes,
                 "DIMSTYLE prefix, arrow and style-reference text retain only final logical values at exact peak");

        if (exact) {
            ExposedDimstyle copied(admitted);
            ExposedDimstyle assigned;
            assigned = admitted;
            ExposedDimstyle moved(std::move(copied));
            ExposedDimstyle moveAssigned;
            moveAssigned = std::move(moved);
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && moveAssigned.dimpost == longPost
                         && assigned.dimldrblk == "2E"
                         && copied.dimpost.empty()
                         && copied.dimblk.empty()
                         && moved.dimpost.empty(),
                     "DIMSTYLE text lease follows copy, assignment and move construction/assignment without retaining moved-from strings");
            moved.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned DIMSTYLE keeps text charges after sibling and moved-from resets");
            moveAssigned.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "remaining DIMSTYLE copy keeps text charges after moved destination reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final DIMSTYLE reset releases all retained text owners");
        }

        std::ostringstream replacementOutput(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> replacementWriter = binary
            ? std::unique_ptr<dxfWriter>(
                  new dxfWriterBinary(&replacementOutput))
            : std::unique_ptr<dxfWriter>(
                  new dxfWriterAscii(&replacementOutput));
        const bool replacementWritten =
            replacementWriter->writeString(3, "old-post")
            && replacementWriter->writeString(3, longPost);
        replacementWriter.reset();
        const std::string replacementRecords = replacementWritten
            ? replacementOutput.str() : std::string{};
        ExposedDimstyle rejectedReplacement;
        std::shared_ptr<DxfReadRetainedBudget> replacementBudget;
        const bool replacementUnder = !parseRecords(
            replacementRecords, std::string("old-post").size()
                + longPost.size() - 1u,
            &rejectedReplacement, &replacementBudget);
        t.expect(replacementUnder && replacementBudget != nullptr
                     && replacementBudget->exceeded()
                     && rejectedReplacement.dimpost == "old-post"
                     && replacementBudget->used()
                            == std::string("old-post").size(),
                 "one-byte-under DIMSTYLE prefix replacement preserves the previous value and charge");
        rejectedReplacement.reset();
        t.expect(replacementBudget != nullptr
                     && replacementBudget->used() == 0u,
                 "rejected DIMSTYLE replacement releases its surviving lease on reset");

        const std::string drawing =
            generatedDimstyleTextBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated DIMSTYLE TABLES drawing and following sentinel are writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-dimstyle-text-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary DIMSTYLE TABLES source uses temporary storage");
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
            DimstyleBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].dimpost == longPost
                && capture.values[0].dimblk == "2B"
                && capture.values[0].dimtxsty == "2A"
                && capture.values[1].name == "SENTINEL_DIMSTYLE"
                && capture.values[1].dimpost == "sentinel-post";
        };
        low = 0u;
        high = drawing.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t facadeExactCap = low;
        t.expect(facadeExactCap != 0u && fullReadSucceeds(facadeExactCap),
                 "full DIMSTYLE read has a measured exact retained-byte cap");
        if (facadeExactCap == 0u)
            continue;

        const std::string filename = binaryPath.string();
        dxfRW codec(binary ? filename.c_str() : nullptr);
        DimstyleBudgetCapture capture;
        codec.setDxfReadRetainedByteBudget(facadeExactCap - 1u);
        bool refused = false;
        if (binary) {
            refused = !codec.read(&capture, false);
        } else {
            std::string content = drawing;
            refused = !codec.readAscii(&capture, false, content);
        }
        const bool resourceDiagnostic = codec.getLastDiagnostic().cause
                == DRW::OperationCause::ResourceLimit
            && codec.getLastDiagnostic().code == "dxf-retained-byte-budget";
        const std::size_t callbacksAfterRefusal = capture.values.size();
        codec.setDxfReadRetainedByteBudget(facadeExactCap);
        bool retried = false;
        if (binary) {
            retried = codec.read(&capture, false);
        } else {
            std::string content = drawing;
            retried = codec.readAscii(&capture, false, content);
        }
        t.expect(refused && callbacksAfterRefusal == 0u,
                 "one-byte-under DIMSTYLE TABLES budget refuses before callbacks");
        t.expect(resourceDiagnostic,
                 "DIMSTYLE retained-text refusal reports its resource diagnostic");
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].dimpost == longPost
                     && capture.values[1].name == "SENTINEL_DIMSTYLE",
                 "same-facade exact-budget retry publishes DIMSTYLE and following sentinel");
    }
}

void testDxfImageDefNameOwnerBudget(TestContext& t) {
    const std::string oldName = "old-image.png";
    const std::string imageName(256u, 'I');
    const std::string sentinelName = "sentinel-image.png";

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedImageDefNameBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated IMAGEDEF filename records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_ImageDef* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedImageDef image;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!image.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = image;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedImageDef admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.name == imageName
                     && admittedBudget->used() == imageName.size(),
                 "IMAGEDEF filename replacement retains only the live logical bytes at the exact cap");
        if (exact) {
            DRW_ImageDef copied(admitted);
            DRW_ImageDef assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == imageName.size()
                         && copied.name == imageName
                         && assigned.name == imageName,
                     "IMAGEDEF filename lease survives copy construction, assignment, and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == imageName.size(),
                     "assigned IMAGEDEF retains the filename charge after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final IMAGEDEF reset releases the retained filename lease");
        }

        if (exactCap != 0u) {
            ExposedImageDef rejected;
            std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
            const bool under = parseRecords(records, exactCap - 1u,
                                            &rejected, &rejectedBudget);
            t.expect(!under && rejectedBudget != nullptr
                         && rejectedBudget->exceeded()
                         && rejected.name == oldName
                         && rejectedBudget->used() == oldName.size(),
                     "one-byte-under IMAGEDEF filename replacement preserves its prior value and charge");
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected IMAGEDEF reset releases the prior filename charge");
        }

        const std::string drawing =
            generatedImageDefNameBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated IMAGEDEF OBJECTS drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-imagedef-name-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary IMAGEDEF OBJECTS source is generated in temporary storage");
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
            ImageDefBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].name == imageName
                && capture.values[1].name == sentinelName;
        };
        low = 0u;
        high = drawing.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t facadeExactCap = low;

        const std::string filename = binaryPath.string();
        dxfRW codec(binary ? filename.c_str() : nullptr);
        ImageDefBudgetCapture capture;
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
                 "one-byte-under IMAGEDEF OBJECTS input is refused before image callbacks");
        t.expect(resourceDiagnostic,
                 "IMAGEDEF retained-byte refusal reports its resource diagnostic");
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].name == imageName
                     && capture.values[1].name == sentinelName,
                 "same-facade exact-budget retry recovers IMAGEDEF and the following object sentinel");
    }
}

void testDxfMaterialTextOwnerBudget(TestContext& t) {
    const std::string materialName(256u, 'M');
    const std::string materialDescription(256u, 'D');
    const std::string oldSpecularMapFileName = "old-specular-map.png";
    const std::string specularMapFileName(256u, 'F');
    const std::string oldReflectionMapFileName = "old-reflection-map.exr";
    const std::string reflectionMapFileName(256u, 'R');
    const std::string oldOpacityMapFileName = "old-opacity-map.png";
    const std::string opacityMapFileName(256u, 'O');
    const std::string bumpMapFileName(256u, 'B');
    const std::string oldRefractionMapFileName = "old-refraction-map.exr";
    const std::string refractionMapFileName(256u, 'N');
    const std::string oldNormalMapFileName = "old-normal-map.png";
    const std::string normalMapFileName(256u, 'Q');
    const std::string sentinelName = "SENTINEL_MATERIAL";

    for (const bool binary : {false, true}) {
        const std::string records = generatedMaterialTextBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated MATERIAL text records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_Material* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedMaterial material;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!material.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = material;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;
        const std::size_t expectedBytes =
            materialName.size() + materialDescription.size()
            + specularMapFileName.size() + reflectionMapFileName.size()
            + opacityMapFileName.size() + bumpMapFileName.size()
            + refractionMapFileName.size() + normalMapFileName.size();

        ExposedMaterial admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.m_name == materialName
                     && admitted.m_description == materialDescription
                     && admitted.m_specularMapFileName
                            == specularMapFileName
                     && admitted.m_reflectionMapFileName
                            == reflectionMapFileName
                     && admitted.m_opacityMapFileName == opacityMapFileName
                     && admitted.m_bumpMapFileName == bumpMapFileName
                     && admitted.m_refractionMapFileName
                            == refractionMapFileName
                     && admitted.m_normalMapFileName == normalMapFileName
                     && admittedBudget->used() == expectedBytes,
                 "MATERIAL name, description, and map filename replacements retain only live logical bytes at the exact cap");
        if (exact) {
            DRW_Material copied(admitted);
            DRW_Material assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedBytes
                         && copied.m_name == materialName
                         && assigned.m_description == materialDescription
                         && copied.m_specularMapFileName
                                == specularMapFileName
                         && assigned.m_reflectionMapFileName
                                == reflectionMapFileName
                         && copied.m_opacityMapFileName == opacityMapFileName
                     && assigned.m_bumpMapFileName == bumpMapFileName
                     && copied.m_refractionMapFileName
                            == refractionMapFileName
                     && assigned.m_normalMapFileName == normalMapFileName,
                     "MATERIAL text lease survives copy construction, assignment, and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedBytes,
                     "assigned MATERIAL retains both text charges after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final MATERIAL reset releases both retained text charges");
        }

        ExposedMaterial rejected;
        std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
        const bool under = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &rejected,
                             &rejectedBudget);
        const std::size_t expectedUnderBytes =
            materialName.size() + materialDescription.size()
            + specularMapFileName.size() + reflectionMapFileName.size()
            + opacityMapFileName.size() + bumpMapFileName.size();
        const std::size_t expectedUnderBytesWithRefraction =
            expectedUnderBytes + refractionMapFileName.size()
            + oldNormalMapFileName.size();
        t.expect(under && rejectedBudget != nullptr
                     && rejectedBudget->exceeded()
                     && rejected.m_name == materialName
                     && rejected.m_description == materialDescription
                     && rejected.m_specularMapFileName
                            == specularMapFileName
                     && rejected.m_reflectionMapFileName
                            == reflectionMapFileName
                     && rejected.m_opacityMapFileName == opacityMapFileName
                     && rejected.m_bumpMapFileName == bumpMapFileName
                     && rejected.m_refractionMapFileName
                            == refractionMapFileName
                     && rejected.m_normalMapFileName == oldNormalMapFileName
                     && rejectedBudget->used() == expectedUnderBytesWithRefraction,
                 "one-byte-under MATERIAL normal-map filename replacement preserves its previous value and live charges");
        if (rejectedBudget != nullptr) {
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected MATERIAL reset releases retained text charges");
        }

        const std::string drawing = generatedMaterialTextBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated MATERIAL OBJECTS drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-material-text-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary MATERIAL OBJECTS source uses temporary storage");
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
            MaterialBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].m_name == materialName
                && capture.values[0].m_description == materialDescription
                && capture.values[1].m_name == sentinelName;
        };
        low = 0u;
        high = drawing.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t facadeExactCap = low;

        const std::string filename = binaryPath.string();
        dxfRW codec(binary ? filename.c_str() : nullptr);
        MaterialBudgetCapture capture;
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
                 "one-byte-under MATERIAL input is refused before material callbacks");
        t.expect(resourceDiagnostic,
                 "MATERIAL retained-byte refusal reports its resource diagnostic");
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].m_name == materialName
                     && capture.values[1].m_name == sentinelName,
                 "same-facade exact-budget retry recovers MATERIAL and following sentinel");
    }
}

void testDxfUnderlayDefinitionTextOwnerBudget(TestContext& t) {
    const std::string oldFilename = "old.pdf";
    const std::string oldSheet = "old sheet";
    const std::string filename(256u, 'U');
    const std::string sheetName(256u, 'S');
    const std::size_t expectedBytes = filename.size() + sheetName.size();

    for (const bool binary : {false, true}) {
        const std::string records = generatedUnderlayTextBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated UNDERLAYDEFINITION text records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_UnderlayDefinition* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedUnderlayDefinition definition;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!definition.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = definition;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;
        ExposedUnderlayDefinition admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.filename == filename
                     && admitted.sheetName == sheetName
                     && admittedBudget->used() == expectedBytes,
                 "UNDERLAYDEFINITION filename and sheet name retain only current logical bytes");
        if (exact) {
            DRW_UnderlayDefinition copied(admitted);
            DRW_UnderlayDefinition assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedBytes
                         && copied.filename == filename
                         && assigned.sheetName == sheetName,
                     "UNDERLAYDEFINITION text lease survives copy construction, assignment, and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedBytes,
                     "assigned UNDERLAYDEFINITION keeps text charges after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final UNDERLAYDEFINITION reset releases both text charges");
        }

        ExposedUnderlayDefinition rejected;
        std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
        const bool under = !parseRecords(records, exactCap - 1u, &rejected,
                                         &rejectedBudget);
        t.expect(under && rejectedBudget != nullptr
                     && rejectedBudget->exceeded()
                     && rejected.filename == filename
                     && rejected.sheetName == oldSheet
                     && rejectedBudget->used() == filename.size()
                         + oldSheet.size(),
                 "one-byte-under UNDERLAYDEFINITION replacement preserves the old sheet and live charges");
        if (rejectedBudget != nullptr) {
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected UNDERLAYDEFINITION reset releases retained text");
        }

        const std::string drawing = generatedUnderlayTextBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated UNDERLAYDEFINITION OBJECTS drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-underlay-text-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary UNDERLAYDEFINITION OBJECTS source uses temporary storage");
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
            const std::string path = binaryPath.string();
            dxfRW codec(binary ? path.c_str() : nullptr);
            codec.setDxfReadRetainedByteBudget(limit);
            UnderlayDefinitionBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].filename == filename
                && capture.values[0].sheetName == sheetName
                && capture.values[1].filename == "sentinel.pdf";
        };
        low = 0u;
        high = drawing.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t facadeExactCap = low;

        const std::string path = binaryPath.string();
        dxfRW codec(binary ? path.c_str() : nullptr);
        UnderlayDefinitionBudgetCapture capture;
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
                 "one-byte-under UNDERLAYDEFINITION input is refused before callbacks");
        t.expect(resourceDiagnostic,
                 "UNDERLAYDEFINITION retained-byte refusal reports its resource diagnostic");
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].filename == filename
                     && capture.values[1].filename == "sentinel.pdf",
                 "same-facade exact-budget retry recovers UNDERLAYDEFINITION and sentinel");
    }
}

void testDxfScaleNameOwnerBudget(TestContext& t) {
    const std::string oldName = "old-scale";
    const std::string scaleName(256u, 'S');
    const std::string sentinelName = "SENTINEL_SCALE";

    for (const bool binary : {false, true}) {
        const std::string records = generatedScaleNameBudgetWire(binary);
        t.expect(!records.empty(), "generated SCALE name records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_Scale* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedScale scale;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!scale.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = scale;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedScale admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.name == scaleName
                     && admittedBudget->used() == scaleName.size(),
                 "SCALE code-2/code-300 aliases share one live-name charge");
        if (exact) {
            ExposedScale copied(admitted);
            ExposedScale assigned;
            assigned = admitted;
            assigned.reset();
            t.expect(admittedBudget->used() == scaleName.size()
                         && copied.name == scaleName,
                     "SCALE inherited name lease survives copy/assignment lifetime");
            copied.reset();
            t.expect(admittedBudget->used() == scaleName.size(),
                     "SCALE copy keeps name lease after sibling reset");
            admitted.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final SCALE reset releases the inherited name charge");
        }

        ExposedScale rejected;
        std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
        const bool under = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &rejected,
                             &rejectedBudget);
        t.expect(under && rejectedBudget != nullptr
                     && rejectedBudget->exceeded()
                     && rejected.name == oldName
                     && rejectedBudget->used() == oldName.size(),
                 "one-byte-under SCALE alternate-code replacement preserves the base name");
        if (rejectedBudget != nullptr) {
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected SCALE reset releases its prior name charge");
        }

        const std::string drawing = generatedScaleNameBudgetWire(binary, true);
        t.expect(!drawing.empty(), "generated SCALE OBJECTS drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-scale-name-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary SCALE OBJECTS source uses temporary storage");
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
            const std::string path = binaryPath.string();
            dxfRW codec(binary ? path.c_str() : nullptr);
            codec.setDxfReadRetainedByteBudget(limit);
            ScaleNameBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].name == scaleName
                && capture.values[1].name == sentinelName;
        };
        low = 0u;
        high = drawing.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t facadeExactCap = low;

        const std::string path = binaryPath.string();
        dxfRW codec(binary ? path.c_str() : nullptr);
        ScaleNameBudgetCapture capture;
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
                 "under-cap SCALE OBJECTS input is refused before scale callbacks");
        t.expect(resourceDiagnostic,
                 "SCALE retained-byte refusal reports its resource diagnostic");
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].name == scaleName
                     && capture.values[1].name == sentinelName,
                 "same-facade exact-budget retry recovers SCALE and sentinel");
    }
}
}
