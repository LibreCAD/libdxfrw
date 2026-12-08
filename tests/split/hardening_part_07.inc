#line 13014 "tests/hardening_tests.cpp"
namespace {
void testDxfScaleUnitDomain(TestContext& t) {
    const auto parseUnit = [](ExposedScale& scale, int code, double value,
                              bool binary) {
        std::ostringstream encoded(std::ios::out | std::ios::binary);
        if (binary || std::isfinite(value)) {
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&encoded))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&encoded));
            writer->setVersion("AC1027", true);
            if (!writer->writeDouble(code, value) || writer->hasWriteError())
                return false;
        } else {
            encoded << code << '\n'
                    << (std::isnan(value) ? "nan" : "inf") << '\n';
        }

        std::istringstream input(encoded.str(),
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1027", true);
        int parsedCode = 0;
        return reader->readRec(&parsedCode) && parsedCode == code
            && scale.parseCode(parsedCode, reader);
    };
    const auto unitValue = [](const ExposedScale& scale, int code) {
        return code == 140 ? scale.paperUnits : scale.drawingUnits;
    };

    for (const bool binary : {false, true}) {
        for (const int code : {140, 141}) {
            ExposedScale valid;
            t.expect(parseUnit(valid, code, 0.25, binary)
                         && unitValue(valid, code) == 0.25,
                     "SCALE accepts positive finite unit values in ASCII/Binary DXF");

            for (const double value : {0.0, -1.0}) {
                ExposedScale invalid;
                const double prior = code == 140 ? 2.0 : 3.0;
                if (code == 140)
                    invalid.paperUnits = prior;
                else
                    invalid.drawingUnits = prior;
                t.expect(!parseUnit(invalid, code, value, binary)
                             && unitValue(invalid, code) == prior,
                         "SCALE rejects zero/negative units without changing typed state");
            }
            if (!binary) {
                for (const double value : {
                         std::numeric_limits<double>::quiet_NaN(),
                         std::numeric_limits<double>::infinity()}) {
                    ExposedScale invalid;
                    const double prior = code == 140 ? 2.0 : 3.0;
                    if (code == 140)
                        invalid.paperUnits = prior;
                    else
                        invalid.drawingUnits = prior;
                    t.expect(!parseUnit(invalid, code, value, false)
                                 && unitValue(invalid, code) == prior,
                             "SCALE rejects non-finite units without changing typed state");
                }
            }
        }

        const auto writeScaleWithUnit = [binary](int code, double value) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = DRW::AC1027;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion("AC1027", true);
            DRW_Scale scale;
            scale.handle = 0x520u;
            scale.name = "1:48";
            scale.paperUnits = 1.0;
            scale.drawingUnits = 48.0;
            if (code == 140)
                scale.paperUnits = value;
            else
                scale.drawingUnits = value;
            const bool written = codec.writeScale(&scale);
            return std::make_pair(written, output.str());
        };
        const auto readBackScale = [binary](const std::string& content,
                                             DRW_Scale& output) {
            std::istringstream input(content,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion("AC1027", true);
            ExposedScale parsed;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!parsed.parseCode(code, reader))
                    return false;
            }
            output = parsed;
            return true;
        };

        for (const int code : {140, 141}) {
            const double validValue = code == 140 ? 0.25 : 24.0;
            const auto valid = writeScaleWithUnit(code, validValue);
            DRW_Scale readback;
            const bool read = valid.first
                && readBackScale(valid.second, readback);
            t.expect(read && readback.paperUnits == (code == 140 ? validValue : 1.0)
                         && readback.drawingUnits
                             == (code == 141 ? validValue : 48.0),
                     "SCALE writer output reads back with both annotation units");
            for (const double value : {
                     0.0, -1.0,
                     std::numeric_limits<double>::quiet_NaN(),
                     std::numeric_limits<double>::infinity()}) {
                const auto invalid = writeScaleWithUnit(code, value);
                t.expect(!invalid.first && invalid.second.empty(),
                         "SCALE writer refuses invalid annotation units before output");
            }
        }
    }
}

void testDxfScaleFlagOutputGuard(TestContext& t) {
    for (const bool binary : {false, true}) {
        std::ostringstream encoded(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> fieldWriter = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&encoded))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&encoded));
        fieldWriter->setVersion("AC1027", true);
        t.expect(fieldWriter->writeInt16(70, 1)
                     && !fieldWriter->hasWriteError(),
                 "generated SCALE group-70 input is available");
        fieldWriter.reset();
        std::istringstream fieldInput(encoded.str(),
                                      std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> fieldReader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&fieldInput))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&fieldInput));
        fieldReader->setVersion("AC1027", true);
        ExposedScale parsed;
        int code = 0;
        t.expect(fieldReader->readRec(&code) && code == 70
                     && parsed.parseCode(code, fieldReader)
                     && parsed.flag == 1,
                 "SCALE reader retains unknown nonzero group 70 in ASCII/Binary DXF");

        const auto writeScaleWithFlag = [binary](std::uint16_t flag) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = DRW::AC1027;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion("AC1027", true);
            DRW_Scale scale;
            scale.handle = 0x521u;
            scale.name = "1:48";
            scale.flag = flag;
            scale.paperUnits = 1.0;
            scale.drawingUnits = 48.0;
            const bool written = codec.writeScale(&scale);
            return std::make_pair(written, output.str());
        };
        const auto validOutput = writeScaleWithFlag(0);
        ExposedScale readback;
        bool readbackOk = validOutput.first && !validOutput.second.empty();
        if (readbackOk) {
            std::istringstream outputInput(validOutput.second,
                                           std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> outputReader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&outputInput))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&outputInput));
            outputReader->setVersion("AC1027", true);
            int outputCode = 0;
            while (outputReader->readRec(&outputCode)) {
                if (!readback.parseCode(outputCode, outputReader)) {
                    readbackOk = false;
                    break;
                }
            }
        }
        t.expect(readbackOk && readback.flag == 0,
                 "SCALE writer's group-70 zero value survives ASCII/Binary readback");
        const auto unknownOutput = writeScaleWithFlag(1);
        t.expect(!unknownOutput.first && unknownOutput.second.empty(),
                 "SCALE writer refuses a nonzero unknown group 70 before output");
    }
}

void testDxfPointCloudDefFilenameOwnerBudget(TestContext& t) {
    const std::string oldFilename = "old-pointcloud.pts";
    const std::string sourceFilename(256u, 'P');
    const std::string sentinelFilename = "SENTINEL_POINTCLOUD.pts";

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedPointCloudDefNameBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated POINTCLOUDDEFINITION filename records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_PointCloudDef* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedPointCloudDef definition;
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

        ExposedPointCloudDef admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.m_sourceFilename == sourceFilename
                     && admittedBudget->used() == sourceFilename.size(),
                 "POINTCLOUDDEFINITION filename replacement retains only current logical bytes");
        if (exact) {
            DRW_PointCloudDef copied(admitted);
            DRW_PointCloudDef assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == sourceFilename.size()
                         && copied.m_sourceFilename == sourceFilename
                         && assigned.m_sourceFilename == sourceFilename,
                     "POINTCLOUDDEFINITION filename lease survives copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == sourceFilename.size(),
                     "assigned POINTCLOUDDEFINITION keeps the filename charge after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final POINTCLOUDDEFINITION reset releases its filename charge");
        }

        ExposedPointCloudDef rejected;
        std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
        const bool under = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &rejected,
                             &rejectedBudget);
        t.expect(under && rejectedBudget != nullptr
                     && rejectedBudget->exceeded()
                     && rejected.m_sourceFilename == oldFilename
                     && rejectedBudget->used() == oldFilename.size(),
                 "one-byte-under POINTCLOUDDEFINITION filename replacement preserves prior value and charge");
        if (rejectedBudget != nullptr) {
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected POINTCLOUDDEFINITION reset releases its prior filename charge");
        }

        const std::string drawing =
            generatedPointCloudDefNameBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated POINTCLOUDDEFINITION OBJECTS drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-pointclouddef-name-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary POINTCLOUDDEFINITION OBJECTS source uses temporary storage");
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
            PointCloudDefBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].m_sourceFilename == sourceFilename
                && capture.values[1].m_sourceFilename == sentinelFilename;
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
        PointCloudDefBudgetCapture capture;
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
                 "under-cap POINTCLOUDDEFINITION input is refused before callbacks");
        t.expect(resourceDiagnostic,
                 "POINTCLOUDDEFINITION retained-byte refusal reports its resource diagnostic");
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].m_sourceFilename == sourceFilename
                     && capture.values[1].m_sourceFilename == sentinelFilename,
                 "same-facade exact-budget retry recovers POINTCLOUDDEFINITION and sentinel");
    }
}

void testDxfPointCloudExNameOwnerBudget(TestContext& t) {
    const std::string name(256u, 'N');
    const std::string intensityScheme(257u, 'I');
    const std::string currentScheme(258u, 'C');
    const std::string classificationScheme(259u, 'K');
    const std::size_t retainedTextBytes = name.size()
        + intensityScheme.size() + currentScheme.size()
        + classificationScheme.size();
    const std::size_t expectedOwnerBytes = retainedTextBytes + 1u; // layer "0"

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedPointCloudExNameBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated POINTCLOUDEX text records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_PointCloudEx* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedPointCloudEx pointCloud;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!pointCloud.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && pointCloud.finalizeDxf()
                && !budget->exceeded();
            if (output != nullptr)
                *output = pointCloud;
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

        ExposedPointCloudEx admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr,
                 "POINTCLOUDEX generated text streams parse at the measured cap");
        t.expect(admitted.name == name
                     && admitted.intensityColorScheme == intensityScheme
                     && admitted.currentColorScheme == currentScheme
                     && admitted.classificationColorScheme
                            == classificationScheme,
                 "POINTCLOUDEX name and color-scheme fields are retained");
        t.expect(admittedBudget != nullptr
                     && admittedBudget->used() == expectedOwnerBytes,
                 "POINTCLOUDEX fields charge exact retained logical bytes");
        if (exact) {
            ExposedPointCloudEx copied(admitted);
            ExposedPointCloudEx assigned;
            assigned = admitted;
            admitted.resetDwgState();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.name == name
                         && assigned.classificationColorScheme
                                == classificationScheme,
                     "POINTCLOUDEX text lease survives copy/assignment and source reset");
            copied.resetDwgState();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned POINTCLOUDEX keeps its shared text charge");
            assigned.resetDwgState();
            t.expect(admittedBudget->used() == 0u,
                     "final POINTCLOUDEX reset releases text ownership");
        }

        ExposedPointCloudEx underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded(),
                 "one-byte-under POINTCLOUDEX text budget refuses the generated record stream");
        if (underBudgetLedger != nullptr) {
            underBudget.resetDwgState();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected POINTCLOUDEX parser releases retained text charges on reset");
        }

        const std::string drawing =
            generatedPointCloudExNameBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated POINTCLOUDEX entities drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-pointcloudex-name-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary POINTCLOUDEX drawing uses temporary storage");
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
            PointCloudExNameBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.pointClouds.size() == 1u
                && capture.lines.size() == 1u
                && capture.pointClouds.front().name == name
                && capture.pointClouds.front().classificationColorScheme
                    == classificationScheme
                && capture.lines.front().basePoint.x == 1.0
                && capture.lines.front().secPoint.z == 6.0;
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
        PointCloudExNameBudgetCapture capture;
        codec.setDxfReadRetainedByteBudget(facadeExactCap - 1u);
        bool refused = false;
        if (binary) {
            refused = !codec.read(&capture, false);
        } else {
            std::string content = drawing;
            refused = !codec.readAscii(&capture, false, content);
        }
        const bool withheld = capture.pointClouds.empty()
            && capture.lines.empty();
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
        t.expect(refused && withheld,
                 "under-cap POINTCLOUDEX input is refused before entity and sentinel callbacks");
        t.expect(resourceDiagnostic,
                 "POINTCLOUDEX retained-byte refusal reports its resource diagnostic");
        t.expect(retried && capture.pointClouds.size() == 1u
                     && capture.lines.size() == 1u
                     && capture.pointClouds.front().name == name
                     && capture.pointClouds.front().intensityColorScheme
                            == intensityScheme
                     && capture.pointClouds.front().currentColorScheme
                            == currentScheme
                     && capture.pointClouds.front().classificationColorScheme
                            == classificationScheme
                     && capture.lines.front().basePoint.x == 1.0
                     && capture.lines.front().secPoint.z == 6.0,
                 "same-facade exact-budget retry publishes POINTCLOUDEX and LINE sentinel");
    }
}

void testDxfPointCloudTextOwnerBudget(TestContext& t) {
    const std::string filename(256u, 'F');
    const std::string sourceA(257u, 'A');
    const std::string sourceB(258u, 'B');
    const std::string ucsName(259u, 'U');
    const std::size_t expectedOwnerBytes = filename.size() + sourceA.size()
        + sourceB.size() + ucsName.size() + 1u; // inherited layer "0"

    for (const bool binary : {false, true}) {
        const std::string records = generatedPointCloudNameBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated POINTCLOUD text records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_PointCloud* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedPointCloud pointCloud;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!pointCloud.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && pointCloud.finalizeDxf()
                && !budget->exceeded();
            if (output != nullptr)
                *output = pointCloud;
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

        ExposedPointCloud admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admitted.savedFilename == filename
                     && admitted.sourceFiles.size() == 2u
                     && admitted.sourceFiles[0] == sourceA
                     && admitted.sourceFiles[1] == sourceB
                     && admitted.ucsName == ucsName,
                 "POINTCLOUD retains filename, bounded source-file list, and UCS name");
        t.expect(admittedBudget != nullptr
                     && admittedBudget->used() == expectedOwnerBytes,
                 "POINTCLOUD strings charge exact retained logical bytes");
        if (exact) {
            ExposedPointCloud copied(admitted);
            ExposedPointCloud assigned;
            assigned = admitted;
            admitted.resetDwgState();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.sourceFiles.size() == 2u
                         && assigned.ucsName == ucsName,
                     "POINTCLOUD aggregate text lease survives copy/assignment and source reset");
            copied.resetDwgState();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned POINTCLOUD keeps its shared text charge");
            assigned.resetDwgState();
            t.expect(admittedBudget->used() == 0u,
                     "final POINTCLOUD reset releases text ownership");
        }

        ExposedPointCloud underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded(),
                 "one-byte-under POINTCLOUD aggregate text budget refuses the record stream");
        if (underBudgetLedger != nullptr) {
            underBudget.resetDwgState();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected POINTCLOUD parse releases text ownership on reset");
        }
    }
}

void testDxfPointCloudColorMapSchemeOwnerBudget(TestContext& t) {
    const std::string intensity(100u, 'I');
    const std::string elevation(101u, 'E');
    const std::string classification(102u, 'C');
    const std::string rampA(103u, 'A');
    const std::string rampB(104u, 'B');
    const std::string classRamp(105u, 'K');
    const std::size_t expectedOwnerBytes = intensity.size() + elevation.size()
        + classification.size() + rampA.size() + rampB.size()
        + classRamp.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedPointCloudColorMapSchemeOwnerWire(binary);
        t.expect(!records.empty(),
                 "generated POINTCLOUDCOLORMAP scheme records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_PointCloudColorMap* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedPointCloudColorMap colorMap;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!colorMap.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = colorMap;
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

        ExposedPointCloudColorMap admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admitted.m_defaultIntensityColorScheme == intensity
                     && admitted.m_defaultElevationColorScheme == elevation
                     && admitted.m_defaultClassificationColorScheme
                            == classification
                     && admitted.m_colorRamps.size() == 1u
                     && admitted.m_colorRamps.front().m_colorSchemes.size()
                            == 2u
                     && admitted.m_colorRamps.front().m_colorSchemes[0] == rampA
                     && admitted.m_colorRamps.front().m_colorSchemes[1] == rampB
                     && admitted.m_classificationColorRamps.size() == 1u
                     && admitted.m_classificationColorRamps.front()
                            .m_colorSchemes.front() == classRamp,
                 "POINTCLOUDCOLORMAP retains default and both ramp scheme families");
        t.expect(admittedBudget != nullptr
                     && admittedBudget->used() == expectedOwnerBytes,
                 "POINTCLOUDCOLORMAP scheme strings charge exact logical bytes");
        if (exact) {
            ExposedPointCloudColorMap copied(admitted);
            ExposedPointCloudColorMap assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.m_colorRamps.front().m_colorSchemes[1]
                                == rampB
                         && assigned.m_classificationColorRamps.front()
                                .m_colorSchemes.front() == classRamp,
                     "POINTCLOUDCOLORMAP text lease survives copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned POINTCLOUDCOLORMAP keeps all scheme charges");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final POINTCLOUDCOLORMAP reset releases scheme ownership");
        }

        ExposedPointCloudColorMap underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded(),
                 "one-byte-under POINTCLOUDCOLORMAP scheme budget refuses the stream");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected POINTCLOUDCOLORMAP parse releases partial ownership on reset");
        }
    }
}

void testDxfLayerTextOwnerBudget(TestContext& t) {
    class LayerParseProbe final : public DRW_Layer {
    public:
        using DRW_Layer::parseCode;
    };

    const std::string layerName = "LAYERA";
    const std::string oldLineType = "OLD";
    const std::string lineType = "NEWLINETYPE";
    const std::string plotStyle = "1A";
    const std::string material = "2B";
    const std::size_t expectedOwnerBytes = layerName.size() + lineType.size()
        + plotStyle.size() + material.size();
    const std::size_t replacementPeakBytes = expectedOwnerBytes
        + oldLineType.size();
    const std::size_t priorOwnerBytes = layerName.size() + oldLineType.size()
        + plotStyle.size() + material.size();

    for (const bool binary : {false, true}) {
        const std::string records = generatedLayerTextOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated LAYER text-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_Layer* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget,
            bool* outputTokensTransferred) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            LayerParseProbe layer;
            bool parsed = true;
            bool tokensTransferred = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!layer.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
                if ((code == DRW::dxfCode::PLOTSTYLE || code == 347)
                    && !reader->getStringView().empty())
                    tokensTransferred = false;
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = layer;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            if (outputTokensTransferred != nullptr)
                *outputTokensTransferred = tokensTransferred;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        LayerParseProbe admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        bool admittedTokensTransferred = false;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget,
                                        &admittedTokensTransferred);
        t.expect(exact && admitted.name == layerName
                     && admitted.lineType == lineType
                     && admitted.handlePlotS == plotStyle
                     && admitted.handleMaterialS == material,
                 "LAYER retains its name, replacement linetype, plotstyle, and material handle");
        t.expect(admittedTokensTransferred,
                 "LAYER transfers plotstyle and material handle tokens from the reader in ASCII/Binary DXF");
        t.expect(exactCap >= replacementPeakBytes
                     && admittedBudget != nullptr
                     && admittedBudget->used() == expectedOwnerBytes,
                 "LAYER owner counters charge live text while admission covers the replacement peak");
        if (exact) {
            LayerParseProbe copied(admitted);
            LayerParseProbe assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.lineType == lineType
                         && assigned.handleMaterialS == material,
                     "LAYER parsed text lease survives copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned LAYER keeps its shared text charge");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final LAYER reset releases all parsed text owners");
        }

        LayerParseProbe underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger, nullptr);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudget.name == layerName
                     && underBudget.lineType == oldLineType
                     && underBudget.handlePlotS == plotStyle
                     && underBudget.handleMaterialS == material
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under LAYER replacement preserves the prior linetype and all live text charges");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected LAYER parse releases prior text charges on reset");
        }
    }
}

void testDxfTableStyleNameOwnerBudget(TestContext& t) {
    class TableStyleParseProbe final : public DRW_TableStyle {
    public:
        using DRW_TableStyle::parseCode;
    };

    const std::string oldName = "OLD";
    const std::string newName = "TABLESTYLE_NAME_REPLACEMENT";
    const std::size_t replacementPeakBytes = oldName.size() + newName.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedTableStyleNameOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated TABLESTYLE name-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_TableStyle* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            TableStyleParseProbe tableStyle;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!tableStyle.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = tableStyle;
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

        TableStyleParseProbe admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admitted.name == newName
                     && admittedBudget != nullptr
                     && admittedBudget->used() == newName.size(),
                 "TABLESTYLE replacement retains only the current name charge");
        t.expect(exactCap >= replacementPeakBytes,
                 "TABLESTYLE reader admission covers old and replacement-name peak");
        if (exact) {
            TableStyleParseProbe copied(admitted);
            TableStyleParseProbe assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == newName.size()
                         && copied.name == newName
                         && assigned.name == newName,
                     "TABLESTYLE name lease survives copy/assignment after source reset");
            copied.reset();
            t.expect(admittedBudget->used() == newName.size(),
                     "assigned TABLESTYLE retains the shared name charge");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final TABLESTYLE reset releases its name charge");
        }

        TableStyleParseProbe underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudget.name == oldName
                     && underBudgetLedger->used() == oldName.size(),
                 "one-byte-under TABLESTYLE replacement preserves the old name and charge");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected TABLESTYLE parse releases its old name on reset");
        }
    }
}

void testDxfDictionaryVarValueOwnerBudget(TestContext& t) {
    class DictionaryVarParseProbe final : public DRW_DictionaryVar {
    public:
        using DRW_DictionaryVar::parseCode;
    };

    const std::string oldValue = "OLD";
    const std::string newValue = "DICTIONARYVAR_VALUE_REPLACEMENT";
    const std::size_t replacementPeakBytes = oldValue.size() + newValue.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedDictionaryVarValueOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated DICTIONARYVAR value-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_DictionaryVar* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            DictionaryVarParseProbe dictionaryVar;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!dictionaryVar.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = dictionaryVar;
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

        DictionaryVarParseProbe admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admitted.m_value == newValue
                     && admittedBudget != nullptr
                     && admittedBudget->used() == newValue.size(),
                 "DICTIONARYVAR replacement retains only the live value charge");
        t.expect(exactCap >= replacementPeakBytes,
                 "DICTIONARYVAR reader admission covers old and replacement-value peak");
        if (exact) {
            DictionaryVarParseProbe copied(admitted);
            DictionaryVarParseProbe assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == newValue.size()
                         && copied.m_value == newValue
                         && assigned.m_value == newValue,
                     "DICTIONARYVAR value lease survives copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == newValue.size(),
                     "assigned DICTIONARYVAR retains the shared value charge");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final DICTIONARYVAR reset releases its value charge");
        }

        DictionaryVarParseProbe underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudget.m_value == oldValue
                     && underBudgetLedger->used() == oldValue.size(),
                 "one-byte-under DICTIONARYVAR replacement preserves the old value and charge");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected DICTIONARYVAR parse releases the old value on reset");
        }
    }
}

void testDxfDictionaryEntryNameOwnerBudget(TestContext& t) {
    class DictionaryParseProbe final : public DRW_Dictionary {
    public:
        using DRW_Dictionary::parseCode;
    };

    const std::string firstName = "A";
    const std::string secondName = "B2";
    const std::string lastName(128u, 'N');
    const std::size_t priorOwnerBytes = firstName.size() + secondName.size();
    const std::size_t expectedOwnerBytes = priorOwnerBytes + lastName.size();
    const std::size_t ownerPeakBytes = expectedOwnerBytes;

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedDictionaryEntryNameOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated DICTIONARY entry-name records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_Dictionary* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            DictionaryParseProbe dictionary;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!dictionary.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && dictionary.hasCompleteDxfEntries()
                && !budget->exceeded();
            if (output != nullptr)
                *output = dictionary;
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

        DictionaryParseProbe admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admitted.m_entries.size() == 3u
                     && admitted.m_entries[0].m_name == firstName
                     && admitted.m_entries[0].m_handle == 0xA1u
                     && admitted.m_entries[0].m_dxfHandleCode
                            == DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
                     && admitted.m_entries[1].m_name == secondName
                     && admitted.m_entries[1].m_handle == 0xA2u
                     && admitted.m_entries[1].m_dxfHandleCode
                            == DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                     && admitted.m_entries[2].m_name == lastName
                     && admitted.m_entries[2].m_handle == 0xA3u,
                 "DICTIONARY transfers pending names into ordered soft/hard-owned entries");
        t.expect(exactCap >= ownerPeakBytes && admittedBudget != nullptr
                     && admittedBudget->used() == expectedOwnerBytes,
                 "DICTIONARY entry-name aggregation charges each live key exactly once");
        if (exact) {
            DictionaryParseProbe copied(admitted);
            DictionaryParseProbe assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.m_entries.size() == 3u
                         && assigned.m_entries.back().m_name == lastName,
                     "DICTIONARY entry-name leases survive copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned DICTIONARY keeps all entry-name charges");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final DICTIONARY reset releases the aggregate name lease");
        }

        DictionaryParseProbe underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudget.m_entries.size() == 2u
                     && underBudget.m_entries[0].m_name == firstName
                     && underBudget.m_entries[1].m_name == secondName
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under DICTIONARY name budget refuses before publishing the final key");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected DICTIONARY parse releases retained entry names on reset");
        }
    }
}

void testDxfLayerIndexEntryNameOwnerBudget(TestContext& t) {
    class LayerIndexParseProbe final : public DRW_LayerIndex {
    public:
        using DRW_LayerIndex::parseCode;
    };

    const std::string firstName = "A";
    const std::string secondName = "B2";
    const std::string lastName(128u, 'L');
    const std::size_t priorOwnerBytes = firstName.size() + secondName.size();
    const std::size_t expectedOwnerBytes = priorOwnerBytes + lastName.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedLayerIndexEntryNameOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated LAYER_INDEX entry-name records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_LayerIndex* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            LayerIndexParseProbe layerIndex;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!layerIndex.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && layerIndex.finalizeDxf()
                && !budget->exceeded();
            if (output != nullptr)
                *output = layerIndex;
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

        LayerIndexParseProbe admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admitted.entries.size() == 3u
                     && admitted.entries[0].indexLong == 1
                     && admitted.entries[0].name == firstName
                     && admitted.entries[0].entryHandle == 0xB1u
                     && admitted.entries[1].indexLong == 2
                     && admitted.entries[1].name == secondName
                     && admitted.entries[1].entryHandle == 0xB2u
                     && admitted.entries[2].indexLong == 3
                     && admitted.entries[2].name == lastName
                     && admitted.entries[2].entryHandle == 0xB3u,
                 "LAYER_INDEX transfers each pending name into its ordered indexed handle entry");
        t.expect(exactCap >= expectedOwnerBytes && admittedBudget != nullptr
                     && admittedBudget->used() == expectedOwnerBytes,
                 "LAYER_INDEX name owners charge each live entry exactly once");
        if (exact) {
            LayerIndexParseProbe copied(admitted);
            LayerIndexParseProbe assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.entries.size() == 3u
                         && assigned.entries.back().name == lastName,
                     "LAYER_INDEX name leases survive copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned LAYER_INDEX retains the aggregate name charge");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final LAYER_INDEX reset releases all entry-name charges");
        }

        LayerIndexParseProbe underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudget.entries.size() == 2u
                     && underBudget.entries[0].name == firstName
                     && underBudget.entries[1].name == secondName
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under LAYER_INDEX name budget refuses before the last entry is published");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected LAYER_INDEX parse releases prior entry-name charges on reset");
        }
    }
}

void testDxfRenderSettingsTextOwnerBudget(TestContext& t) {
    class RenderSettingsParseProbe final : public DRW_RenderSettings {
    public:
        using DRW_RenderSettings::parseCode;
    };

    const std::string name(64u, 'N');
    const std::string image(80u, 'I');
    const std::string description(96u, 'D');
    const std::size_t expectedOwnerBytes = 2u
        * (name.size() + image.size() + description.size());
    const std::size_t priorOwnerBytes = 2u * (name.size() + image.size());
    const std::size_t finalPeakBytes = expectedOwnerBytes
        + description.size(); // current reader value plus retained aliases

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedRenderSettingsTextOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated RENDERSETTINGS text-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_RenderSettings* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            RenderSettingsParseProbe settings;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!settings.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            if (parsed && !budget->exceeded())
                settings.finalize();
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = settings;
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

        RenderSettingsParseProbe admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admitted.m_strings.size() == 3u
                     && admitted.m_strings[0] == name
                     && admitted.m_strings[1] == image
                     && admitted.m_strings[2] == description
                     && admitted.m_name == name
                     && admitted.m_environmentImageFilename == image
                     && admitted.m_description == description,
                 "RENDERSETTINGS preserves positional strings and their named projections");
        t.expect(exactCap >= finalPeakBytes && admittedBudget != nullptr
                     && admittedBudget->used() == expectedOwnerBytes,
                 "RENDERSETTINGS charges both raw positional strings and live named projections");
        if (exact) {
            RenderSettingsParseProbe copied(admitted);
            RenderSettingsParseProbe assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.m_environmentImageFilename == image
                         && assigned.m_description == description,
                     "RENDERSETTINGS text owners survive copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned RENDERSETTINGS keeps all retained text charges");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final RENDERSETTINGS reset releases vector and projection owners");
        }

        RenderSettingsParseProbe underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudget.m_strings.size() == 2u
                     && underBudget.m_strings[0] == name
                     && underBudget.m_strings[1] == image
                     && underBudget.m_name == name
                     && underBudget.m_environmentImageFilename == image
                     && underBudget.m_description.empty()
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under RENDERSETTINGS admission rolls back the unpublishable third string");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected RENDERSETTINGS parse releases positional and named string charges on reset");
        }
    }
}

void testDxfViewportTextOwnerBudget(TestContext& t) {
    class ViewportParseProbe final : public DRW_Viewport {
    public:
        using DRW_Viewport::parseCode;
        using DRW_Viewport::resetDwgState;
    };

    const std::string style(128u, 'S');
    const std::string ambientColor(200u, 'C');
    const std::size_t expectedOwnerBytes = style.size() + ambientColor.size();

    for (const bool binary : {false, true}) {
        const std::string records = generatedViewportTextOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated VIEWPORT text-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_Viewport* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ViewportParseProbe viewport;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!viewport.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = viewport;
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

        ViewportParseProbe admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admitted.styleSheet == style
                     && admitted.ambientColorName == ambientColor,
                 "VIEWPORT retains the replacement style sheet and final ambient color name");
        t.expect(exactCap >= expectedOwnerBytes + ambientColor.size()
                     && admittedBudget != nullptr
                     && admittedBudget->used() == expectedOwnerBytes,
                 "VIEWPORT owner lease charges only live strings after color-code replacement");
        if (exact) {
            ViewportParseProbe copied(admitted);
            ViewportParseProbe assigned;
            assigned = admitted;
            admitted.resetDwgState();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.styleSheet == style
                         && assigned.ambientColorName == ambientColor,
                     "VIEWPORT text leases survive copy/assignment and source reset");
            copied.resetDwgState();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned VIEWPORT keeps the style/name lease");
            assigned.resetDwgState();
            t.expect(admittedBudget->used() == 0u,
                     "final VIEWPORT reset releases both retained text owners");
        }

        ViewportParseProbe underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudget.styleSheet == style
                     && underBudget.ambientColorName == "TEMP"
                     && underBudgetLedger->used() == style.size() + 4u,
                 "one-byte-under VIEWPORT color-name admission preserves the live style and prior color name");
        if (underBudgetLedger != nullptr) {
            underBudget.resetDwgState();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected VIEWPORT parse releases style and ambient-name charges on reset");
        }
    }
}

void testDxfLayerFilterNameOwnerBudget(TestContext& t) {
    class LayerFilterParseProbe final : public DRW_LayerFilter {
    public:
        using DRW_LayerFilter::parseCode;
    };

    const std::string firstName = "LayerA";
    const std::string secondName(64u, 'F');
    const std::size_t expectedOwnerBytes = firstName.size() + secondName.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedLayerFilterNameOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated LAYERFILTER name-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_LayerFilter* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            LayerFilterParseProbe filter;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!filter.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = filter;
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

        LayerFilterParseProbe admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admitted.m_names.size() == 2u
                     && admitted.m_names[0] == firstName
                     && admitted.m_names[1] == secondName
                     && admitted.m_nameCount == 2u
                     && admittedBudget != nullptr
                     && admittedBudget->used() == expectedOwnerBytes,
                 "LAYERFILTER names and count are retained under the aggregate owner budget");
        if (exact) {
            LayerFilterParseProbe copied(admitted);
            LayerFilterParseProbe assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.m_names[1] == secondName
                         && assigned.m_nameCount == 2u,
                     "LAYERFILTER name lease survives copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned LAYERFILTER keeps both name charges");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final LAYERFILTER reset releases all name owners");
        }

        LayerFilterParseProbe underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudget.m_names.size() == 1u
                     && underBudget.m_names.front() == firstName
                     && underBudget.m_nameCount == 1u
                     && underBudgetLedger->used() == firstName.size(),
                 "one-byte-under LAYERFILTER growth rejects the second name and preserves the first");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected LAYERFILTER parse releases retained names on reset");
        }
    }
}

void testDxfLightListNameOwnerBudget(TestContext& t) {
    class LightListParseProbe final : public DRW_LightList {
    public:
        using DRW_LightList::parseCode;
    };

    const std::string firstName = "LightA";
    const std::string secondName = "LightB";
    const std::string lastName(128u, 'L');
    const std::size_t priorOwnerBytes = firstName.size() + secondName.size();
    const std::size_t expectedOwnerBytes = priorOwnerBytes + lastName.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedLightListNameOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated LIGHTLIST name-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_LightList* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            LightListParseProbe lightList;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!lightList.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = lightList;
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

        LightListParseProbe admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admitted.m_lightCount == 3u
                     && admitted.m_lights.size() == 3u
                     && admitted.m_lights[0].m_handle == 0xA1u
                     && admitted.m_lights[0].m_name == firstName
                     && admitted.m_lights[1].m_handle == 0xA2u
                     && admitted.m_lights[1].m_name == secondName
                     && admitted.m_lights[2].m_handle == 0xA3u
                     && admitted.m_lights[2].m_name == lastName
                     && admittedBudget != nullptr
                     && admittedBudget->used() == expectedOwnerBytes,
                 "LIGHTLIST retains each named handle entry exactly once and in order");
        if (exact) {
            LightListParseProbe copied(admitted);
            LightListParseProbe assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.m_lights.size() == 3u
                         && assigned.m_lights.back().m_name == lastName,
                     "LIGHTLIST name lease survives copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned LIGHTLIST keeps all named-entry charges");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final LIGHTLIST reset releases its name lease");
        }

        LightListParseProbe underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudget.m_lights.size() == 2u
                     && underBudget.m_lights[0].m_name == firstName
                     && underBudget.m_lights[1].m_name == secondName
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under LIGHTLIST admission refuses before publishing the final named light");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected LIGHTLIST parse releases prior names on reset");
        }
    }
}

void testDxfDimensionAssociationXrefTextOwnerBudget(TestContext& t) {
    const std::string className = "AcDbOsnapPointRef";
    const std::string xrefText(160u, 'X');
    const std::string intersectionXrefText(128u, 'I');
    const std::string secondXrefText(96u, 'Y');
    const std::size_t priorOwnerBytes = className.size() + xrefText.size()
        + intersectionXrefText.size() + className.size();
    const std::size_t expectedOwnerBytes = priorOwnerBytes
        + secondXrefText.size();

    for (const bool binary : {false, true}) {
        {
            std::ostringstream orphanWire(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> orphanWriter = binary
                ? std::unique_ptr<dxfWriter>(
                      new dxfWriterBinary(&orphanWire))
                : std::unique_ptr<dxfWriter>(
                      new dxfWriterAscii(&orphanWire));
            const bool orphanWritable =
                orphanWriter->writeString(100, "AcDbDimAssoc")
                && orphanWriter->writeString(301, "ORPHAN-XREF")
                && orphanWriter->writeString(1, "AcDbOsnapPointRef")
                && orphanWriter->writeInt16(72, 1)
                && orphanWriter->writeString(331, "B1")
                && orphanWriter->writeString(301, "ATTACHED-XREF");
            t.expect(orphanWritable,
                     "generated orphan DIMASSOC XREF controls are writable");
            if (orphanWritable) {
                const std::string orphanRecords = orphanWire.str();
                std::istringstream input(orphanRecords,
                                         std::ios::in | std::ios::binary);
                std::unique_ptr<dxfReader> reader = binary
                    ? std::unique_ptr<dxfReader>(
                          new dxfReaderBinary(&input))
                    : std::unique_ptr<dxfReader>(
                          new dxfReaderAscii(&input));
                auto budget = std::make_shared<DxfReadRetainedBudget>(256u);
                reader->setRetainedByteBudget(budget);
                ExposedDimensionAssociation association;
                bool parsed = true;
                int code = 0;
                while (reader->readRec(&code)) {
                    if (!association.parseCode(code, reader)) {
                        parsed = false;
                        break;
                    }
                }
                t.expect(parsed && association.m_hasUnrepresentableDetail
                             && association.m_osnapRefs.size() == 1u
                             && association.m_osnapRefs[0].m_className
                                 == className
                             && association.m_osnapRefs[0]
                                    .m_xrefObjectHandleString
                                 == "ATTACHED-XREF"
                             && budget->used()
                                 == className.size()
                                     + std::string("ATTACHED-XREF").size(),
                         "orphan XREF is discarded without desynchronizing the following owned reference in ASCII/Binary DXF");
            }
        }

        const std::string records =
            generatedDimensionAssociationXrefTextOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated DIMASSOC XREF text-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_DimensionAssociation* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedDimensionAssociation association;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!association.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = association;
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

        ExposedDimensionAssociation admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        const bool retained = exact && admittedBudget != nullptr
            && admitted.m_osnapRefs.size() == 2u
            && admitted.m_hasUnrepresentableDetail
            && admitted.m_osnapRefs[0].m_className == className
            && admitted.m_osnapRefs[0].m_xrefObjectHandleString == xrefText
            && admitted.m_osnapRefs[0].m_intersectionXrefObjectHandleString
                == intersectionXrefText
            && admitted.m_osnapRefs[1].m_className == className
            && admitted.m_osnapRefs[1].m_xrefObjectHandleString
                == secondXrefText
            && admittedBudget->used() == expectedOwnerBytes;
        t.expect(retained,
                 "DIMASSOC charges each live class/XREF string once, replacing duplicate XREF text");
        if (retained) {
            ExposedDimensionAssociation copied(admitted);
            ExposedDimensionAssociation assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.m_osnapRefs[0].m_xrefObjectHandleString
                             == xrefText
                         && assigned.m_osnapRefs[1].m_xrefObjectHandleString
                             == secondXrefText,
                     "DIMASSOC XREF text leases survive copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned DIMASSOC keeps all retained XREF text charges");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final DIMASSOC reset releases all class/XREF text owners");
        }

        ExposedDimensionAssociation underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        const bool refusedReplacement = underBudget.m_osnapRefs.size() == 1u
            && underBudget.m_osnapRefs[0].m_xrefObjectHandleString
                == "XREF_OLD"
            && underBudgetLedger != nullptr
            && underBudgetLedger->used()
                == className.size() + std::string("XREF_OLD").size();
        const bool refusedFinalString = underBudget.m_osnapRefs.size() == 2u
            && underBudget.m_osnapRefs[0].m_xrefObjectHandleString == xrefText
            && underBudget.m_osnapRefs[0]
                   .m_intersectionXrefObjectHandleString
                == intersectionXrefText
            && underBudget.m_osnapRefs[1].m_xrefObjectHandleString.empty()
            && underBudgetLedger != nullptr
            && underBudgetLedger->used() == priorOwnerBytes;
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && (refusedReplacement || refusedFinalString),
                 "one-byte-under DIMASSOC budget refuses atomically at an XREF string boundary");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected DIMASSOC parse releases prior class/XREF text owners on reset");
        }
    }
}
}
