#line 21008 "tests/hardening_tests.cpp"
namespace {
void testDxfBackgroundTextOwnerBudget(TestContext& t) {
    class BackgroundParseProbe final : public DRW_Background {
    public:
        using DRW_Background::parseCode;
    };

    struct TextField {
        DRW_Background::Kind kind;
        int code;
        const char* oldValue;
        char finalCharacter;
        const char* description;
    };
    const std::array<TextField, 2> fields{{
        {DRW_Background::Ibl, 1, "OLD-IBL", 'I', "IBL name"},
        {DRW_Background::Image, 300, "OLD-IMAGE", 'F', "image file name"}
    }};

    for (const bool binary : {false, true}) {
        for (const TextField& field : fields) {
            const std::string finalValue(512u, field.finalCharacter);
            std::ostringstream wire(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&wire))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&wire));
            const bool generated = writer->writeString(field.code,
                                                       field.oldValue)
                && writer->writeString(field.code, finalValue);
            writer.reset();
            const std::string source = generated ? wire.str() : std::string{};
            t.expect(!source.empty(),
                     std::string("generated ") + (binary ? "Binary " : "ASCII ")
                         + field.description + " owner records are writable");
            if (source.empty())
                continue;

            const auto parseRecords = [binary, &field, &source, &finalValue](
                    std::size_t limit,
                    BackgroundParseProbe* output,
                    std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
                std::istringstream input(source,
                                         std::ios::in | std::ios::binary);
                std::unique_ptr<dxfReader> reader = binary
                    ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                    : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
                auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
                reader->setRetainedByteBudget(budget);
                BackgroundParseProbe parsed;
                parsed.m_kind = field.kind;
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
                return ok
                    && (field.kind == DRW_Background::Ibl
                            ? parsed.m_iblName == finalValue
                            : parsed.m_fileName == finalValue);
            };

            std::size_t low = 0u;
            std::size_t high = source.size() * 16u + 4096u;
            while (low < high) {
                const std::size_t middle = low + (high - low) / 2u;
                if (parseRecords(middle, nullptr, nullptr))
                    high = middle;
                else
                    low = middle + 1u;
            }
            const std::size_t exactCap = low;
            std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
            bool exact = false;
            {
                BackgroundParseProbe admitted;
                exact = parseRecords(exactCap, &admitted, &admittedBudget);
                t.expect(exact && admittedBudget != nullptr
                             && admittedBudget->used() == finalValue.size(),
                         std::string("Background ") + field.description
                             + " retains exactly its final value at the measured cap");

                if (exact) {
                    BackgroundParseProbe copied(admitted);
                    BackgroundParseProbe assigned;
                    assigned = admitted;
                    t.expect(admittedBudget->used() == finalValue.size()
                                 && (field.kind == DRW_Background::Ibl
                                         ? copied.m_iblName == finalValue
                                             && assigned.m_iblName == finalValue
                                         : copied.m_fileName == finalValue
                                             && assigned.m_fileName == finalValue),
                             std::string("Background ") + field.description
                                 + " lease survives copy construction and assignment");
                }
            }
            t.expect(admittedBudget != nullptr
                         && admittedBudget->used() == 0u,
                     std::string("Background ") + field.description
                         + " copies release the final retained charge at teardown");

            std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
            const std::size_t oldBytes = std::string(field.oldValue).size();
            {
                BackgroundParseProbe rejected;
                const bool under = exactCap != 0u
                    && !parseRecords(exactCap - 1u, &rejected,
                                     &rejectedBudget);
                const std::string& priorValue = field.kind == DRW_Background::Ibl
                    ? rejected.m_iblName : rejected.m_fileName;
                t.expect(under && rejectedBudget != nullptr
                             && rejectedBudget->exceeded()
                             && rejectedBudget->used() == oldBytes
                             && priorValue == field.oldValue,
                         std::string("one-byte-under Background ")
                             + field.description
                             + " budget preserves the previous value and charge");
            }
            t.expect(rejectedBudget != nullptr
                         && rejectedBudget->used() == 0u,
                     std::string("rejected Background ") + field.description
                         + " lease releases its prior value at teardown");
        }
    }
}

void testDxfMPolygonFillColorCallbackBudget(TestContext& t) {
    class Capture final : public FuzzInterface {
    public:
        void addMPolygon(const DRW_MPolygon* value) override {
            events.emplace_back("MPOLYGON");
            if (value != nullptr)
                fillColorNames.push_back(value->fillColorName);
        }

        void addLine(const DRW_Line& value) override {
            events.emplace_back("LINE");
            lineHandles.push_back(value.handle);
            lineStarts.push_back(value.basePoint);
            lineEnds.push_back(value.secPoint);
        }

        std::vector<std::string> events;
        std::vector<std::string> fillColorNames;
        std::vector<std::uint32_t> lineHandles;
        std::vector<DRW_Coord> lineStarts;
        std::vector<DRW_Coord> lineEnds;
    };

    for (const bool binary : {false, true}) {
        const std::string fillColorName(512u, 'P');
        const std::string drawing =
            generatedMPolygonFillColorCallbackBudgetDrawing(binary);
        t.expect(!drawing.empty(),
                 "generated ASCII/Binary MPOLYGON fill-name callback drawing is writable");
        if (drawing.empty())
            continue;

        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const auto directory = std::filesystem::temp_directory_path()
            / ("libdxfrw-mpolygon-fill-callback-budget-"
               + std::to_string(nonce));
        std::error_code filesystemError;
        if (!std::filesystem::create_directory(directory, filesystemError)
            || filesystemError) {
            t.expect(false,
                     "create isolated temporary directory for MPOLYGON callback budget");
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
            ? "mpolygon-binary.dxf" : "mpolygon-ascii.dxf");
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "generated MPOLYGON callback drawing uses disposable storage");
        }

        const auto callbacksMatch = [&fillColorName](const Capture& capture) {
            return capture.events == std::vector<std::string>{"MPOLYGON", "LINE"}
                && capture.fillColorNames == std::vector<std::string>{fillColorName}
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
            dxfRW codec(path.string().c_str());
            codec.setDxfReadRetainedByteBudget(limit);
            Capture capture;
            return codec.read(&capture, false) && callbacksMatch(capture);
        };

        std::size_t low = 0u;
        std::size_t high = drawing.size() * 16u + 4096u;
        const bool ampleRead = fullReadSucceeds(high);
        t.expect(ampleRead,
                 "full MPOLYGON/LINE drawing succeeds with ample retained-byte budget");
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
        t.expect(exactCap > fillColorName.size()
                     && fullReadSucceeds(exactCap),
                 "MPOLYGON fill-name callback is admitted at the measured exact retained-byte peak");
        if (exactCap == 0u)
            continue;

        dxfRW codec(path.string().c_str());
        Capture capture;
        codec.setDxfReadRetainedByteBudget(exactCap - 1u);
        const bool refused = !codec.read(&capture, false);
        const bool noEntityCallbacks = capture.events.empty()
            && capture.fillColorNames.empty()
            && capture.lineHandles.empty();
        const bool resourceDiagnostic = codec.getLastDiagnostic().cause
                == DRW::OperationCause::ResourceLimit
            && codec.getLastDiagnostic().code == "dxf-retained-byte-budget";

        codec.setDxfReadRetainedByteBudget(exactCap);
        const bool retried = codec.read(&capture, false);
        t.expect(refused && noEntityCallbacks,
                 "one-byte-under MPOLYGON fill-name budget refuses before MPOLYGON or following LINE callbacks");
        t.expect(resourceDiagnostic,
                 "MPOLYGON callback refusal reports retained-byte ResourceLimit");
        t.expect(retried && callbacksMatch(capture),
                 "same-facade exact-budget retry publishes MPOLYGON then following LINE with exact fill name and coordinates");
    }
}

class ExposedDimArc final : public DRW_DimArc {
public:
    using DRW_DimArc::parseCode;
};

class ExposedDimLargeRadial final : public DRW_DimLargeRadial {
public:
    using DRW_DimLargeRadial::parseCode;
};

class ExposedModelerGeometry final : public DRW_ModelerGeometry {
public:
    using DRW_ModelerGeometry::DRW_ModelerGeometry;
    using DRW_ModelerGeometry::parseCode;
    using DRW_ModelerGeometry::resetDwgState;
    std::size_t retainedBytes() const noexcept {
        return DxfAcisCarrierTestAccess::retainedBytes(*this);
    }
};

void testDxfModelerTextDirectAppend(TestContext& t) {
    const std::string wire = "1\nLEFT^ RIGHT\n3\nCONT\n1\nEND\n";
    std::istringstream input(wire);
    std::unique_ptr<dxfReader> reader =
        std::make_unique<dxfReaderAscii>(&input);
    auto budget = std::make_shared<DxfReadRetainedBudget>(4096u);
    reader->setRetainedByteBudget(budget);
    ExposedModelerGeometry model(DRW::E3DSOLID);
    bool parsed = true;
    int code = 0;
    while (reader->readRec(&code)) {
        if (!model.parseCode(code, reader)) {
            parsed = false;
            break;
        }
    }

    const std::vector<std::uint8_t> expected{
        'L', 'E', 'F', 'T', '^', 'R', 'I', 'G', 'H', 'T',
        'C', 'O', 'N', 'T', '\n', 'E', 'N', 'D'};
    const bool chunksMatch = model.m_dxfPayloadChunks.size() == 3u
        && model.m_dxfPayloadChunks[0].m_groupCode == 1
        && model.m_dxfPayloadChunks[0].m_offset == 0u
        && model.m_dxfPayloadChunks[0].m_length == 10u
        && model.m_dxfPayloadChunks[1].m_groupCode == 3
        && model.m_dxfPayloadChunks[1].m_offset == 10u
        && model.m_dxfPayloadChunks[1].m_length == 4u
        && model.m_dxfPayloadChunks[2].m_groupCode == 1
        && model.m_dxfPayloadChunks[2].m_offset == 15u
        && model.m_dxfPayloadChunks[2].m_length == 3u;
    t.expect(parsed && model.m_rawBytes == expected && chunksMatch
                 && model.retainedBytes() == expected.size(),
             "modeler text chunks decode escaped carets directly into retained bytes with exact offsets and lease size");
}

void testDxfGroup310DirectDecode(TestContext& t) {
    static constexpr char hexDigits[] = "0123456789ABCDEF";
    std::vector<std::uint8_t> payload(300u);
    for (std::size_t i = 0; i < payload.size(); ++i)
        payload[i] = static_cast<std::uint8_t>((i * 29u + 7u) & 0xFFu);

    const auto makeDxf = [](bool binary,
                            const std::function<bool(dxfWriter&)>& writeBody) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        writer->setVersion("AC1024", true);
        if (!writeBody(*writer) || !writer->writeString(0, "FOLLOWING"))
            return std::string{};
        return output.str();
    };
    const auto writeHexChunks = [&](dxfWriter& writer,
                                    const std::vector<std::uint8_t>& bytes) {
        for (std::size_t offset = 0; offset < bytes.size(); offset += 127u) {
            const std::size_t count = std::min<std::size_t>(127u,
                                                            bytes.size() - offset);
            std::string hex;
            hex.reserve(count * 2u);
            for (std::size_t index = 0; index < count; ++index) {
                const std::uint8_t byte = bytes[offset + index];
                hex.push_back(hexDigits[byte >> 4u]);
                hex.push_back(hexDigits[byte & 0x0Fu]);
            }
            if (!writer.writeString(310, hex))
                return false;
        }
        return true;
    };
    const auto writeHexChunk = [&](dxfWriter& writer,
                                   std::initializer_list<std::uint8_t> bytes) {
        std::string hex;
        hex.reserve(bytes.size() * 2u);
        for (const std::uint8_t byte : bytes) {
            hex.push_back(hexDigits[byte >> 4u]);
            hex.push_back(hexDigits[byte & 0x0Fu]);
        }
        return writer.writeString(310, hex);
    };

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "Binary" : "ASCII";

        const std::string ole2Input = makeDxf(binary, [&](dxfWriter& writer) {
            return writer.writeString(100, "AcDbOle2Frame")
                && writer.writeInt32(90, static_cast<int>(payload.size()))
                && writeHexChunks(writer, payload);
        });
        ExposedOle2Frame ole2;
        const bool ole2Parsed = !ole2Input.empty()
            && parseGeneratedDxfUntilFollowing(ole2, ole2Input, binary);
        t.expect(ole2Parsed && ole2.m_payloadBytes == payload
                     && ole2.m_payloadPresent && !ole2.m_payloadTooLarge,
                 encoding + " OLE2FRAME decodes group-310 chunks directly into its retained payload");

        const std::string oleInput = makeDxf(binary, [&](dxfWriter& writer) {
            return writer.writeString(100, "AcDbOleFrame")
                && writer.writeInt32(90, static_cast<int>(payload.size()))
                && writeHexChunks(writer, payload);
        });
        ExposedOleFrame ole;
        const bool oleParsed = !oleInput.empty()
            && parseGeneratedDxfUntilFollowing(ole, oleInput, binary);
        t.expect(oleParsed && ole.m_payloadBytes == payload
                     && ole.m_payloadPresent && !ole.m_payloadTooLarge,
                 encoding + " OLEFRAME decodes group-310 chunks directly into its retained payload");

        const std::string xrecordInput = makeDxf(binary, [&](dxfWriter& writer) {
            return writer.writeString(100, "AcDbXrecord")
                && writeHexChunks(writer, payload);
        });
        ExposedXRecord xrecord;
        const bool xrecordParsed = !xrecordInput.empty()
            && parseGeneratedDxfUntilFollowing(xrecord, xrecordInput, binary);
        std::vector<std::uint8_t> xrecordCompatibilityBytes;
        std::vector<std::uint8_t> xrecordOrderedBytes;
        bool xrecordViewsValid = xrecord.m_values.size() == 3u
            && xrecord.m_dataEntries.size() == 3u;
        for (std::size_t index = 0; index < xrecord.m_values.size(); ++index) {
            const DRW_Variant& compatibility = xrecord.m_values[index];
            const DRW_Variant& ordered = xrecord.m_dataEntries[index];
            xrecordViewsValid = xrecordViewsValid
                && compatibility.code() == 310
                && compatibility.type() == DRW_Variant::BINARY
                && compatibility.binary() != nullptr
                && ordered.code() == 310
                && ordered.type() == DRW_Variant::BINARY
                && ordered.binary() != nullptr;
            if (compatibility.binary() != nullptr)
                xrecordCompatibilityBytes.insert(
                    xrecordCompatibilityBytes.end(),
                    compatibility.binary()->begin(),
                    compatibility.binary()->end());
            if (ordered.binary() != nullptr)
                xrecordOrderedBytes.insert(xrecordOrderedBytes.end(),
                                           ordered.binary()->begin(),
                                           ordered.binary()->end());
        }
        t.expect(xrecordParsed && xrecordViewsValid
                     && xrecordCompatibilityBytes == payload
                     && xrecordOrderedBytes == payload,
                 encoding + " XRECORD decodes borrowed group-310 text into matching compatibility and ordered payload views");

        const std::string extrudedInput = makeDxf(binary, [&](dxfWriter& writer) {
            return writer.writeString(100, "AcDbExtrudedSurface")
                && writer.writeInt32(90, 31)
                && writer.writeInt32(90, static_cast<int>(payload.size()))
                && writeHexChunks(writer, payload);
        });
        ExposedExtrudedSurface extruded;
        const bool extrudedParsed = !extrudedInput.empty()
            && parseGeneratedDxfUntilFollowing(extruded, extrudedInput, binary);
        t.expect(extrudedParsed && extruded.dxfBinaryData == payload
                     && extruded.finalizeDxf(),
                 encoding + " EXTRUDEDSURFACE decodes declared group-310 payload directly");

        const std::string revolvedInput = makeDxf(binary, [&](dxfWriter& writer) {
            return writer.writeString(100, "AcDbRevolvedSurface")
                && writer.writeInt32(90, 41)
                && writer.writeInt32(90, static_cast<int>(payload.size()))
                && writeHexChunks(writer, payload);
        });
        ExposedRevolvedSurface revolved;
        const bool revolvedParsed = !revolvedInput.empty()
            && parseGeneratedDxfUntilFollowing(revolved, revolvedInput, binary);
        t.expect(revolvedParsed && revolved.dxfBinaryData == payload
                     && revolved.finalizeDxf(),
                 encoding + " REVOLVEDSURFACE decodes declared group-310 payload directly");

        const std::vector<std::uint8_t> pathPayload{0xA5u, 0x5Au};
        const std::string sweptInput = makeDxf(binary, [&](dxfWriter& writer) {
            return writer.writeString(100, "AcDbSweptSurface")
                && writer.writeInt32(90, 51)
                && writer.writeInt32(90, static_cast<int>(payload.size()))
                && writeHexChunks(writer, payload)
                && writer.writeInt32(90, 52)
                && writer.writeInt32(90,
                                     static_cast<int>(pathPayload.size()))
                && writeHexChunks(writer, pathPayload);
        });
        ExposedSweptSurface swept;
        const bool sweptParsed = !sweptInput.empty()
            && parseGeneratedDxfUntilFollowing(swept, sweptInput, binary);
        t.expect(sweptParsed && swept.sweepData == payload
                     && swept.pathData == pathPayload && swept.finalizeDxf(),
                 encoding + " SWEPTSURFACE routes direct group-310 decode into the declared sweep/path payloads");

        const std::int32_t largeSurfaceId = static_cast<std::int32_t>(
            DRW::kMaxDxfBinaryPayloadBytes + 1u);
        const std::string extrudedLargeIdInput = makeDxf(
            binary, [&](dxfWriter& writer) {
                return writer.writeString(100, "AcDbExtrudedSurface")
                    && writer.writeInt32(90, largeSurfaceId)
                    && writer.writeInt32(90, 0);
            });
        ExposedExtrudedSurface extrudedLargeId;
        const bool extrudedLargeIdParsed = !extrudedLargeIdInput.empty()
            && parseGeneratedDxfUntilFollowing(
                extrudedLargeId, extrudedLargeIdInput, binary);
        t.expect(extrudedLargeIdParsed
                     && extrudedLargeId.classId
                         == static_cast<std::uint32_t>(largeSurfaceId)
                     && extrudedLargeId.finalizeDxf(),
                 encoding + " EXTRUDEDSURFACE accepts a 32-bit class ID above the binary-payload limit");

        const std::string revolvedLargeIdInput = makeDxf(
            binary, [&](dxfWriter& writer) {
                return writer.writeString(100, "AcDbRevolvedSurface")
                    && writer.writeInt32(90, largeSurfaceId)
                    && writer.writeInt32(90, 0);
            });
        ExposedRevolvedSurface revolvedLargeId;
        const bool revolvedLargeIdParsed = !revolvedLargeIdInput.empty()
            && parseGeneratedDxfUntilFollowing(
                revolvedLargeId, revolvedLargeIdInput, binary);
        t.expect(revolvedLargeIdParsed
                     && revolvedLargeId.id
                         == static_cast<std::uint32_t>(largeSurfaceId)
                     && revolvedLargeId.finalizeDxf(),
                 encoding + " REVOLVEDSURFACE retains the full entity-ID domain");

        const std::string sweptLargeIdsInput = makeDxf(
            binary, [&](dxfWriter& writer) {
                return writer.writeString(100, "AcDbSweptSurface")
                    && writer.writeInt32(90, largeSurfaceId)
                    && writer.writeInt32(90, 0)
                    && writer.writeInt32(90, largeSurfaceId + 1)
                    && writer.writeInt32(90, 0);
            });
        ExposedSweptSurface sweptLargeIds;
        const bool sweptLargeIdsParsed = !sweptLargeIdsInput.empty()
            && parseGeneratedDxfUntilFollowing(
                sweptLargeIds, sweptLargeIdsInput, binary);
        t.expect(sweptLargeIdsParsed
                     && sweptLargeIds.sweepEntityId
                         == static_cast<std::uint32_t>(largeSurfaceId)
                     && sweptLargeIds.pathEntityId
                         == static_cast<std::uint32_t>(largeSurfaceId + 1)
                     && sweptLargeIds.finalizeDxf(),
                 encoding + " SWEPTSURFACE accepts full-width sweep/path IDs above the binary-payload limit");

        const std::string oversizedExtrudedSizeInput = makeDxf(
            binary, [&](dxfWriter& writer) {
                return writer.writeString(100, "AcDbExtrudedSurface")
                    && writer.writeInt32(90, 1)
                    && writer.writeInt32(90, largeSurfaceId);
            });
        ExposedExtrudedSurface oversizedExtrudedSize;
        t.expect(!oversizedExtrudedSizeInput.empty()
                     && !parseGeneratedDxfUntilFollowing(
                         oversizedExtrudedSize,
                         oversizedExtrudedSizeInput, binary),
                 encoding + " EXTRUDEDSURFACE still bounds its declared binary payload size");

        const std::string oversizedSweptSweepSizeInput = makeDxf(
            binary, [&](dxfWriter& writer) {
                return writer.writeString(100, "AcDbSweptSurface")
                    && writer.writeInt32(90, 1)
                    && writer.writeInt32(90, largeSurfaceId);
            });
        ExposedSweptSurface oversizedSweptSweepSize;
        t.expect(!oversizedSweptSweepSizeInput.empty()
                     && !parseGeneratedDxfUntilFollowing(
                         oversizedSweptSweepSize,
                         oversizedSweptSweepSizeInput, binary),
                 encoding + " SWEPTSURFACE still bounds its declared sweep payload size");

        const std::string oversizedSweptPathSizeInput = makeDxf(
            binary, [&](dxfWriter& writer) {
                return writer.writeString(100, "AcDbSweptSurface")
                    && writer.writeInt32(90, 1)
                    && writer.writeInt32(90, 0)
                    && writer.writeInt32(90, 2)
                    && writer.writeInt32(90, largeSurfaceId);
            });
        ExposedSweptSurface oversizedSweptPathSize;
        t.expect(!oversizedSweptPathSizeInput.empty()
                     && !parseGeneratedDxfUntilFollowing(
                         oversizedSweptPathSize,
                         oversizedSweptPathSizeInput, binary),
                 encoding + " SWEPTSURFACE still bounds its declared path payload size");

        const std::string loftedInput = makeDxf(binary, [&](dxfWriter& writer) {
            return writer.writeString(100, "AcDbLoftedSurface")
                && writer.writeInt32(90, 7)
                && writeHexChunks(writer, payload);
        });
        ExposedLoftedSurface lofted;
        const bool loftedParsed = !loftedInput.empty()
            && parseGeneratedDxfUntilFollowing(lofted, loftedInput, binary);
        std::vector<std::uint8_t> loftedPayload;
        bool loftedVariantsValid = lofted.dxfReferenceData.size() == 4u
            && lofted.dxfReferenceData[0].code() == 90
            && lofted.dxfReferenceData[0].i_val() == 7;
        for (std::size_t index = 1;
             index < lofted.dxfReferenceData.size(); ++index) {
            const DRW_Variant& variant = lofted.dxfReferenceData[index];
            loftedVariantsValid = loftedVariantsValid && variant.code() == 310
                && variant.type() == DRW_Variant::BINARY
                && variant.binary() != nullptr;
            if (variant.binary() != nullptr)
                loftedPayload.insert(loftedPayload.end(),
                                     variant.binary()->begin(),
                                     variant.binary()->end());
        }
        t.expect(loftedParsed && loftedVariantsValid
                     && loftedPayload == payload && lofted.finalizeDxf(),
                 encoding + " LOFTEDSURFACE decodes borrowed group-310 text into moved variant-owned payloads");

        const std::string extrudedOverrun = makeDxf(
            binary, [&](dxfWriter& writer) {
                return writer.writeString(100, "AcDbExtrudedSurface")
                    && writer.writeInt32(90, 31)
                    && writer.writeInt32(90, 1)
                    && writeHexChunk(writer, {0xA5u})
                    && writeHexChunk(writer, {0x5Au});
            });
        ExposedExtrudedSurface rejectedExtruded;
        t.expect(!extrudedOverrun.empty()
                     && !parseGeneratedDxfUntilFollowing(
                         rejectedExtruded, extrudedOverrun, binary)
                     && rejectedExtruded.dxfBinaryData
                         == std::vector<std::uint8_t>{0xA5u},
                 encoding + " EXTRUDEDSURFACE preserves its accepted prefix when a later group-310 chunk exceeds the declared size");

        const std::string revolvedOverrun = makeDxf(
            binary, [&](dxfWriter& writer) {
                return writer.writeString(100, "AcDbRevolvedSurface")
                    && writer.writeInt32(90, 41)
                    && writer.writeInt32(90, 1)
                    && writeHexChunk(writer, {0xA5u})
                    && writeHexChunk(writer, {0x5Au});
            });
        ExposedRevolvedSurface rejectedRevolved;
        t.expect(!revolvedOverrun.empty()
                     && !parseGeneratedDxfUntilFollowing(
                         rejectedRevolved, revolvedOverrun, binary)
                     && rejectedRevolved.dxfBinaryData
                         == std::vector<std::uint8_t>{0xA5u},
                 encoding + " REVOLVEDSURFACE preserves its accepted prefix when a later group-310 chunk exceeds the declared size");

        const std::string sweptOverrun = makeDxf(binary, [&](dxfWriter& writer) {
            return writer.writeString(100, "AcDbSweptSurface")
                && writer.writeInt32(90, 51)
                && writer.writeInt32(90, 1)
                && writeHexChunk(writer, {0xA5u})
                && writeHexChunk(writer, {0x5Au});
        });
        ExposedSweptSurface rejectedSwept;
        t.expect(!sweptOverrun.empty()
                     && !parseGeneratedDxfUntilFollowing(
                         rejectedSwept, sweptOverrun, binary)
                     && rejectedSwept.sweepData
                         == std::vector<std::uint8_t>{0xA5u}
                     && rejectedSwept.pathData.empty(),
                 encoding + " SWEPTSURFACE preserves its accepted sweep prefix when a later group-310 chunk exceeds the declared size");
    }
}

void testDxfModelerUidOwnerBudget(TestContext& t) {
    const std::string source = "2\nOLD\n2\nUID-123\n";
    const auto acceptsAtLimit = [&source](std::size_t limit) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        ExposedModelerGeometry modeler(DRW::E3DSOLID);
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!modeler.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        return parsed && modeler.m_hasDxfModelerUid
            && modeler.m_dxfModelerUid == "UID-123"
            && budget->used() == 7u && !budget->exceeded();
    };

    std::size_t low = 0u;
    std::size_t high = 4096u;
    t.expect(acceptsAtLimit(high),
             "modeler UID replacement succeeds with ample retained-byte budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (acceptsAtLimit(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    t.expect(exactPeak > 0u && acceptsAtLimit(exactPeak),
             "modeler UID replacement establishes its minimum admitted budget");

    {
        std::ostringstream wire(std::ios::out | std::ios::binary);
        dxfWriterBinary writer(&wire);
        const bool writable = writer.writeString(2, "OLD")
            && writer.writeString(2, "UID-123");
        t.expect(writable,
                 "generated Binary modeler UID owner records are writable");
        if (writable) {
            const std::string binarySource = wire.str();
            auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
            ExposedModelerGeometry modeler(DRW::E3DSOLID);
            bool parsed = true;
            bool tokensTransferred = true;
            {
                std::istringstream input(binarySource,
                                         std::ios::in | std::ios::binary);
                std::unique_ptr<dxfReader> reader =
                    std::make_unique<dxfReaderBinary>(&input);
                reader->setRetainedByteBudget(budget);
                int code = 0;
                while (reader->readRec(&code)) {
                    if (!modeler.parseCode(code, reader)) {
                        parsed = false;
                        break;
                    }
                    if (code == 2 && !reader->getStringView().empty())
                        tokensTransferred = false;
                }
            }
            t.expect(parsed && tokensTransferred
                         && modeler.m_hasDxfModelerUid
                         && modeler.m_dxfModelerUid == "UID-123"
                         && budget->used() == 7u && !budget->exceeded(),
                     "Binary modeler UID transfer preserves value, consumes tokens, and fits the measured ASCII budget");
        }
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
        ExposedModelerGeometry modeler(DRW::E3DSOLID);
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!modeler.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && modeler.m_hasDxfModelerUid
                     && modeler.m_dxfModelerUid == "UID-123"
                     && budget->used() == 7u,
                 "modeler UID replacement succeeds at the minimum admitted budget");
        ExposedModelerGeometry copy(modeler);
        ExposedModelerGeometry assigned(DRW::E3DSOLID);
        assigned = modeler;
        modeler.resetDwgState();
        t.expect(budget->used() == 7u && copy.m_hasDxfModelerUid
                     && assigned.m_hasDxfModelerUid
                     && copy.m_dxfModelerUid == "UID-123"
                     && assigned.m_dxfModelerUid == "UID-123",
                 "modeler UID lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 7u,
                 "assigned modeler keeps the UID charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final modeler reset releases the UID lease");
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak - 1u);
        ExposedModelerGeometry modeler(DRW::E3DSOLID);
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!modeler.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded()
                     && modeler.m_hasDxfModelerUid
                     && modeler.m_dxfModelerUid == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under UID replacement preserves the prior value and charge");
        modeler.resetDwgState();
        t.expect(budget->used() == 0u && !modeler.m_hasDxfModelerUid
                     && modeler.m_dxfModelerUid.empty(),
                 "modeler reset clears and releases the UID owner");
    }
}

void testDxfSectionObjectNameOwnerBudget(TestContext& t) {
    const std::string source =
        "100\nAcDbSection\n1\nOLD\n"
        "100\nAcDbSection\n1\nSEC-123\n";
    const auto acceptsAtLimit = [&source](std::size_t limit) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        ExposedSectionObject section;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!section.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        return parsed && section.m_name == "SEC-123"
            && budget->used() == 7u && !budget->exceeded();
    };

    std::size_t low = 0u;
    std::size_t high = 4096u;
    t.expect(acceptsAtLimit(high),
             "SECTIONOBJECT name replacement succeeds with ample retained-byte budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (acceptsAtLimit(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    t.expect(exactPeak > 0u && acceptsAtLimit(exactPeak),
             "SECTIONOBJECT name replacement establishes its minimum admitted budget");

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
        ExposedSectionObject section;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!section.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && section.m_name == "SEC-123"
                     && budget->used() == 7u,
                 "SECTIONOBJECT name replacement succeeds at the minimum admitted budget");
        ExposedSectionObject copy(section);
        ExposedSectionObject assigned;
        assigned = section;
        section.resetDwgState();
        t.expect(budget->used() == 7u && copy.m_name == "SEC-123"
                     && assigned.m_name == "SEC-123",
                 "SECTIONOBJECT name lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 7u,
                 "assigned SECTIONOBJECT keeps the name charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final SECTIONOBJECT reset releases the name lease");
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak - 1u);
        ExposedSectionObject section;
        std::size_t recordsRead = 0u;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                ++recordsRead;
                if (!section.parseCode(code, reader)) {
                    break;
                }
            }
        }
        t.expect(recordsRead < 4u && budget->exceeded()
                     && section.m_name == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under SECTIONOBJECT budget stops before replacing the prior name");
        section.resetDwgState();
        t.expect(budget->used() == 0u && section.m_name.empty(),
                 "rejected SECTIONOBJECT name replacement releases its lease on reset");
    }
}

void testSectionObjectIndicatorColorDxfGroups(TestContext& t) {
    ExposedSectionObject canonical;
    t.expect(parseDxfRecords(canonical,
                             "100\nAcDbSection\n63\n231\n")
                 && canonical.m_indicatorColor == 231u,
             "SECTIONOBJECT parses documented indicator-color group 63");

    ExposedSectionObject legacy;
    t.expect(parseDxfRecords(legacy,
                             "100\nAcDbSection\n62\n230\n")
                 && legacy.m_indicatorColor == 230u,
             "SECTIONOBJECT accepts the former libdxfrw group-62 spelling");
}

void testDxfShapeStyleNameOwnerBudget(TestContext& t) {
    const std::string source = "2\nOLD\n2\nGLYPH1\n";
    const auto acceptsAtLimit = [&source](std::size_t limit) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        ExposedShape shape;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!shape.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        return parsed && shape.m_styleName == "GLYPH1"
            && budget->used() == 6u && !budget->exceeded();
    };

    std::size_t low = 0u;
    std::size_t high = 4096u;
    t.expect(acceptsAtLimit(high),
             "SHAPE style-name replacement succeeds with ample retained-byte budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (acceptsAtLimit(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    t.expect(exactPeak > 0u && acceptsAtLimit(exactPeak),
             "SHAPE style-name replacement establishes its minimum admitted budget");

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
        ExposedShape shape;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!shape.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && shape.m_styleName == "GLYPH1"
                     && budget->used() == 6u,
                 "SHAPE style-name replacement succeeds at the minimum admitted budget");
        ExposedShape copy(shape);
        ExposedShape assigned;
        assigned = shape;
        shape.resetDwgState();
        t.expect(budget->used() == 6u && copy.m_styleName == "GLYPH1"
                     && assigned.m_styleName == "GLYPH1",
                 "SHAPE style-name lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 6u,
                 "assigned SHAPE keeps its style-name charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u && assigned.m_styleName.empty(),
                 "final SHAPE reset clears and releases the style-name owner");
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak - 1u);
        ExposedShape shape;
        std::size_t recordsRead = 0u;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                ++recordsRead;
                if (!shape.parseCode(code, reader))
                    break;
            }
        }
        t.expect(recordsRead < 4u && budget->exceeded()
                     && shape.m_styleName == "OLD" && budget->used() == 3u,
                 "one-byte-under SHAPE budget stops before replacing the prior style name");
        shape.resetDwgState();
        t.expect(budget->used() == 0u && shape.m_styleName.empty(),
                 "rejected SHAPE style-name replacement releases its owner on reset");
    }

    class ShapeCapture final : public FuzzInterface {
    public:
        void addShape(const DRW_Shape& value) override {
            ++count;
            styleName = value.m_styleName;
        }

        std::size_t count {0};
        std::string styleName;
    } capture;
    std::string drawing =
        "0\nSECTION\n2\nENTITIES\n"
        "0\nSHAPE\n2\nGLYPH1\n10\n1\n20\n2\n40\n3\n"
        "0\nENDSEC\n0\nEOF\n";
    dxfRW codec(nullptr);
    const bool read = codec.readAscii(&capture, false, drawing);
    t.expect(read && capture.count == 1u && capture.styleName == "GLYPH1",
             "SHAPE callback retains the decoded style name after required-field validation");
    t.expect(codec.getTextReadObservations().semanticDecodeCalls == 1u,
             "SHAPE style-name validation reuses its decoded value without a duplicate semantic decode");
}

void testDxfGeoPositionMarkerNotesOwnerBudget(TestContext& t) {
    const std::string source = "1\nOLD\n1\nNOTES\n";
    const auto acceptsAtLimit = [&source](std::size_t limit) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        ExposedGeoPositionMarker marker;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!marker.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        return parsed && marker.m_notes == "NOTES"
            && budget->used() == 5u && !budget->exceeded();
    };

    std::size_t low = 0u;
    std::size_t high = 4096u;
    t.expect(acceptsAtLimit(high),
             "GEOPOSITIONMARKER notes replacement succeeds with ample retained-byte budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (acceptsAtLimit(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    t.expect(exactPeak > 0u && acceptsAtLimit(exactPeak),
             "GEOPOSITIONMARKER notes replacement establishes its minimum admitted budget");

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
        ExposedGeoPositionMarker marker;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!marker.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && marker.m_notes == "NOTES" && budget->used() == 5u,
                 "GEOPOSITIONMARKER notes replacement succeeds at the minimum admitted budget");
        ExposedGeoPositionMarker copy(marker);
        ExposedGeoPositionMarker assigned;
        assigned = marker;
        marker.resetDwgState();
        t.expect(budget->used() == 5u && copy.m_notes == "NOTES"
                     && assigned.m_notes == "NOTES",
                 "GEOPOSITIONMARKER notes lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 5u,
                 "assigned GEOPOSITIONMARKER keeps notes charge after sibling reset");
        ExposedGeoPositionMarker moved(std::move(assigned));
        assigned.resetDwgState();
        t.expect(budget->used() == 5u && moved.m_notes == "NOTES",
                 "GEOPOSITIONMARKER move construction transfers the notes lease");
        ExposedGeoPositionMarker moveAssigned;
        moveAssigned = std::move(moved);
        moved.resetDwgState();
        t.expect(budget->used() == 5u && moveAssigned.m_notes == "NOTES",
                 "GEOPOSITIONMARKER move assignment transfers the notes lease");
        moveAssigned.resetDwgState();
        t.expect(budget->used() == 0u && moveAssigned.m_notes.empty(),
                 "final GEOPOSITIONMARKER reset clears notes and releases the owner lease");
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak - 1u);
        ExposedGeoPositionMarker marker;
        std::size_t recordsRead = 0u;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                ++recordsRead;
                if (!marker.parseCode(code, reader))
                    break;
            }
        }
        t.expect(recordsRead < 4u && budget->exceeded()
                     && marker.m_notes == "OLD" && budget->used() == 3u,
                 "one-byte-under GEOPOSITIONMARKER budget stops before replacing prior notes");
        marker.resetDwgState();
        t.expect(budget->used() == 0u && marker.m_notes.empty(),
                 "rejected GEOPOSITIONMARKER notes replacement releases its surviving lease on reset");
    }
}

void testDxfMTextBackgroundColorNameOwnerBudget(TestContext& t) {
    class MTextParseProbe final : public DRW_MText {
    public:
        using DRW_MText::parseCode;
        using DRW_MText::resetDwgState;
    };
    const std::string source = "431\nOLD\n431\nCOLOR-NAME\n";
    const auto acceptsAtLimit = [&source](std::size_t limit) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        MTextParseProbe text;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!text.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        return parsed && text.m_backgroundColorName == "COLOR-NAME"
            && budget->used() == 10u && !budget->exceeded();
    };

    std::size_t low = 0u;
    std::size_t high = 4096u;
    t.expect(acceptsAtLimit(high),
             "MTEXT background color-name replacement succeeds with ample retained-byte budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (acceptsAtLimit(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    t.expect(exactPeak > 0u && acceptsAtLimit(exactPeak),
             "MTEXT background color-name replacement establishes its minimum admitted budget");

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
        MTextParseProbe text;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!text.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && text.m_backgroundColorName == "COLOR-NAME"
                     && budget->used() == 10u,
                 "MTEXT background color-name replacement succeeds at the minimum admitted budget");
        MTextParseProbe copy(text);
        MTextParseProbe assigned;
        assigned = text;
        text.resetDwgState();
        t.expect(budget->used() == 10u
                     && copy.m_backgroundColorName == "COLOR-NAME"
                     && assigned.m_backgroundColorName == "COLOR-NAME",
                 "MTEXT background color-name lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 10u,
                 "assigned MTEXT keeps the background color-name charge after sibling reset");
        MTextParseProbe moved(std::move(assigned));
        assigned.resetDwgState();
        t.expect(budget->used() == 10u
                     && moved.m_backgroundColorName == "COLOR-NAME",
                 "MTEXT move construction transfers the background color-name lease");
        MTextParseProbe moveAssigned;
        moveAssigned = std::move(moved);
        moved.resetDwgState();
        t.expect(budget->used() == 10u
                     && moveAssigned.m_backgroundColorName == "COLOR-NAME",
                 "MTEXT move assignment transfers the background color-name lease");
        moveAssigned.resetDwgState();
        t.expect(budget->used() == 0u
                     && moveAssigned.m_backgroundColorName.empty(),
                 "final MTEXT reset clears and releases the background color-name owner");
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak - 1u);
        MTextParseProbe text;
        std::size_t recordsRead = 0u;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                ++recordsRead;
                if (!text.parseCode(code, reader))
                    break;
            }
        }
        t.expect(recordsRead < 4u && budget->exceeded()
                     && text.m_backgroundColorName == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under MTEXT budget stops before replacing the prior background color name");
        text.resetDwgState();
        t.expect(budget->used() == 0u && text.m_backgroundColorName.empty(),
                 "rejected MTEXT replacement releases its surviving owner on reset");
    }
}

void testDxfHatchTextOwnerBudget(TestContext& t) {
    class HatchParseProbe final : public DRW_Hatch {
    public:
        using DRW_Hatch::parseCode;
        using DRW_Hatch::resetDwgState;
    };
    const std::string source =
        "2\nOLD\n2\nANSI31\n470\nOLD\n470\nLINEAR\n";
    const auto acceptsAtLimit = [&source](std::size_t limit) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        HatchParseProbe hatch;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!hatch.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        return parsed && hatch.name == "ANSI31"
            && hatch.gradName == "LINEAR"
            && budget->used() == 12u && !budget->exceeded();
    };

    std::size_t low = 0u;
    std::size_t high = 4096u;
    t.expect(acceptsAtLimit(high),
             "HATCH pattern and gradient-name replacements succeed with ample budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (acceptsAtLimit(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    t.expect(exactPeak > 0u && acceptsAtLimit(exactPeak),
             "HATCH retained text replacements establish their minimum admitted budget");

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
        HatchParseProbe hatch;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!hatch.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && hatch.name == "ANSI31" && hatch.gradName == "LINEAR"
                     && budget->used() == 12u,
                 "HATCH pattern and gradient names succeed at their minimum admitted budget");
        HatchParseProbe copy(hatch);
        HatchParseProbe assigned;
        assigned = hatch;
        hatch.resetDwgState();
        t.expect(budget->used() == 12u && copy.name == "ANSI31"
                     && copy.gradName == "LINEAR"
                     && assigned.name == "ANSI31"
                     && assigned.gradName == "LINEAR",
                 "HATCH text leases survive copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 12u,
                 "assigned HATCH keeps both text charges after sibling reset");
        HatchParseProbe moved(std::move(assigned));
        assigned.resetDwgState();
        t.expect(budget->used() == 12u && moved.name == "ANSI31"
                     && moved.gradName == "LINEAR",
                 "HATCH move construction transfers both text leases");
        HatchParseProbe moveAssigned;
        moveAssigned = std::move(moved);
        moved.resetDwgState();
        t.expect(budget->used() == 12u && moveAssigned.name == "ANSI31"
                     && moveAssigned.gradName == "LINEAR",
                 "HATCH move assignment transfers both text leases");
        moveAssigned.resetDwgState();
        t.expect(budget->used() == 0u && moveAssigned.name.empty()
                     && moveAssigned.gradName.empty(),
                 "final HATCH reset clears and releases both text owners");
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak - 1u);
        HatchParseProbe hatch;
        std::size_t recordsRead = 0u;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                ++recordsRead;
                if (!hatch.parseCode(code, reader))
                    break;
            }
        }
        t.expect(recordsRead == 4u && budget->exceeded()
                     && hatch.name == "ANSI31" && hatch.gradName == "OLD"
                     && budget->used() == 9u,
                 "one-byte-under HATCH budget preserves the prior gradient name and charge");
        hatch.resetDwgState();
        t.expect(budget->used() == 0u && hatch.name.empty()
                     && hatch.gradName.empty(),
                 "rejected HATCH replacement releases all surviving text on reset");
    }
}

void testDxfMPolygonFillColorNameOwnerBudget(TestContext& t) {
    class MPolygonParseProbe final : public DRW_MPolygon {
    public:
        using DRW_MPolygon::parseCode;
        using DRW_MPolygon::resetDwgState;
    };
    const std::string source =
        "430\nOLD\n430\nMPOLYGON-FILL-COLOR-NAME\n";
    const auto acceptsAtLimit = [&source](std::size_t limit) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        MPolygonParseProbe polygon;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!polygon.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        return parsed
            && polygon.fillColorName == "MPOLYGON-FILL-COLOR-NAME"
            && budget->used() == sizeof("MPOLYGON-FILL-COLOR-NAME") - 1u
            && !budget->exceeded();
    };

    std::size_t low = 0u;
    std::size_t high = 4096u;
    t.expect(acceptsAtLimit(high),
             "MPOLYGON fill color name parses with ample retained-byte budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (acceptsAtLimit(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    t.expect(exactPeak > sizeof("MPOLYGON-FILL-COLOR-NAME") - 1u
                 && acceptsAtLimit(exactPeak),
             "MPOLYGON fill-name replacement admits its measured transient peak");

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
        MPolygonParseProbe polygon;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!polygon.parseCode(code, reader))
                    break;
            }
        }
        const std::size_t retainedBytes =
            sizeof("MPOLYGON-FILL-COLOR-NAME") - 1u;
        t.expect(polygon.fillColorName == "MPOLYGON-FILL-COLOR-NAME"
                     && budget->used() == retainedBytes,
                 "MPOLYGON fill-name lease survives reader teardown");
        MPolygonParseProbe copy(polygon);
        MPolygonParseProbe assigned;
        assigned = polygon;
        polygon.resetDwgState();
        t.expect(budget->used() == retainedBytes
                     && copy.fillColorName == "MPOLYGON-FILL-COLOR-NAME"
                     && assigned.fillColorName == "MPOLYGON-FILL-COLOR-NAME",
                 "MPOLYGON fill-name lease survives copy and assignment");
        copy.resetDwgState();
        MPolygonParseProbe moved(std::move(assigned));
        assigned.resetDwgState();
        MPolygonParseProbe moveAssigned;
        moveAssigned = std::move(moved);
        moved.resetDwgState();
        t.expect(budget->used() == retainedBytes
                     && moveAssigned.fillColorName
                         == "MPOLYGON-FILL-COLOR-NAME",
                 "MPOLYGON fill-name lease transfers through move operations");
        moveAssigned.resetDwgState();
        t.expect(budget->used() == 0u && moveAssigned.fillColorName.empty(),
                 "final MPOLYGON reset releases its retained fill-name charge");
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak - 1u);
        MPolygonParseProbe polygon;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!polygon.parseCode(code, reader))
                    break;
            }
        }
        t.expect(budget->exceeded()
                     && polygon.fillColorName == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under MPOLYGON fill-name budget preserves prior value and charge");
        polygon.resetDwgState();
        t.expect(budget->used() == 0u && polygon.fillColorName.empty(),
                 "rejected MPOLYGON replacement releases its surviving owner on reset");
    }
}

void testDxfInsertBlockNameOwnerBudget(TestContext& t) {
    class InsertParseProbe final : public DRW_Insert {
    public:
        using DRW_Insert::parseCode;
        using DRW_Insert::resetDwgState;
    };
    const std::string source = "2\nOLD\n2\nBLOCK_REFERENCE_TARGET\n";
    const auto acceptsAtLimit = [&source](std::size_t limit) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        InsertParseProbe insert;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!insert.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        return parsed && insert.name == "BLOCK_REFERENCE_TARGET"
            && budget->used() == sizeof("BLOCK_REFERENCE_TARGET") - 1u
            && !budget->exceeded();
    };

    std::size_t low = 0u;
    std::size_t high = 4096u;
    t.expect(acceptsAtLimit(high),
             "INSERT block name parses with ample retained-byte budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (acceptsAtLimit(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    t.expect(exactPeak > sizeof("BLOCK_REFERENCE_TARGET") - 1u
                 && acceptsAtLimit(exactPeak),
             "INSERT block-name replacement admits its measured transient peak");

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
        InsertParseProbe insert;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!insert.parseCode(code, reader))
                    break;
            }
        }
        const std::size_t retainedBytes =
            sizeof("BLOCK_REFERENCE_TARGET") - 1u;
        t.expect(insert.name == "BLOCK_REFERENCE_TARGET"
                     && budget->used() == retainedBytes,
                 "INSERT name lease survives reader teardown");
        InsertParseProbe copy(insert);
        InsertParseProbe assigned;
        assigned = insert;
        insert.resetDwgState();
        t.expect(budget->used() == retainedBytes
                     && copy.name == "BLOCK_REFERENCE_TARGET"
                     && assigned.name == "BLOCK_REFERENCE_TARGET",
                 "INSERT name lease survives copy and assignment");
        copy.resetDwgState();
        InsertParseProbe moved(std::move(assigned));
        assigned.resetDwgState();
        InsertParseProbe moveAssigned;
        moveAssigned = std::move(moved);
        moved.resetDwgState();
        t.expect(budget->used() == retainedBytes
                     && moveAssigned.name == "BLOCK_REFERENCE_TARGET",
                 "INSERT name lease transfers through move operations");
        moveAssigned.resetDwgState();
        t.expect(budget->used() == 0u && moveAssigned.name.empty(),
                 "final INSERT reset releases its retained block-name charge");
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak - 1u);
        InsertParseProbe insert;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!insert.parseCode(code, reader))
                    break;
            }
        }
        t.expect(budget->exceeded() && insert.name == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under INSERT name budget preserves prior value and charge");
        insert.resetDwgState();
        t.expect(budget->used() == 0u && insert.name.empty(),
                 "rejected INSERT replacement releases its surviving owner on reset");
    }
}

std::string generatedInsertNameCallbackBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1027", true);
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };

    const std::string blockName = "BLOCK_TARGET_" + std::string(512u, 'I');
    bool ok = text(0, "SECTION") && text(2, "HEADER")
        && text(9, "$ACADVER") && text(1, "AC1027")
        && text(0, "ENDSEC") && text(0, "SECTION")
        && text(2, "ENTITIES")
        && text(0, "INSERT") && text(5, "A1")
        && text(100, "AcDbEntity") && text(8, "0")
        && text(100, "AcDbBlockReference") && text(2, blockName)
        && real(10, 1.0) && real(20, 2.0) && real(30, 0.0)
        && text(0, "LINE") && text(5, "A2")
        && text(100, "AcDbEntity") && text(8, "0")
        && text(100, "AcDbLine") && real(10, 3.0) && real(20, 4.0)
        && real(11, 5.0) && real(21, 6.0)
        && text(0, "ENDSEC") && text(0, "EOF");
    const bool writeSucceeded = ok && !writer->hasWriteError();
    writer.reset();
    return writeSucceeded ? stream.str() : std::string{};
}

void testDxfInsertBlockNameCallbackBudget(TestContext& t) {
    class Capture final : public FuzzInterface {
    public:
        void addInsert(const DRW_Insert& value) override {
            events.emplace_back("INSERT");
            names.push_back(value.name);
            insertionPoints.push_back(value.basePoint);
        }

        void addLine(const DRW_Line& value) override {
            events.emplace_back("LINE");
            lineHandles.push_back(value.handle);
        }

        std::vector<std::string> events;
        std::vector<std::string> names;
        std::vector<DRW_Coord> insertionPoints;
        std::vector<std::uint32_t> lineHandles;
    };

    const std::string blockName = "BLOCK_TARGET_" + std::string(512u, 'I');
    for (const bool binary : {false, true}) {
        const std::string drawing =
            generatedInsertNameCallbackBudgetWire(binary);
        t.expect(!drawing.empty(),
                 "generated INSERT callback-budget drawing is writable");
        if (drawing.empty())
            continue;

        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const auto directory = std::filesystem::temp_directory_path()
            / ("libdxfrw-insert-name-callback-budget-"
               + std::to_string(nonce));
        std::error_code filesystemError;
        if (!std::filesystem::create_directory(directory, filesystemError)
            || filesystemError) {
            t.expect(false,
                     "create isolated temporary directory for INSERT callback budget");
            continue;
        }
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove_all(path, error);
            }
        } cleanup{directory};

        const auto path = directory / (binary ? "insert-binary.dxf"
                                              : "insert-ascii.dxf");
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "generated INSERT callback-budget bytes use disposable storage");
        }

        const std::string filename = path.string();
        const auto fullReadSucceeds = [&](std::size_t limit) {
            dxfRW codec(filename.c_str());
            codec.setDxfReadRetainedByteBudget(limit);
            Capture capture;
            return codec.read(&capture, false)
                && capture.events == std::vector<std::string>{"INSERT", "LINE"}
                && capture.names == std::vector<std::string>{blockName}
                && capture.insertionPoints.size() == 1u
                && capture.insertionPoints.front().x == 1.0
                && capture.insertionPoints.front().y == 2.0
                && capture.lineHandles == std::vector<std::uint32_t>{0xA2u};
        };

        std::size_t low = 0u;
        std::size_t high = drawing.size() * 16u + 4096u;
        t.expect(fullReadSucceeds(high),
                 "INSERT ENTITIES drawing succeeds with ample retained-byte budget");
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;
        t.expect(exactCap > blockName.size() && fullReadSucceeds(exactCap),
                 "INSERT callback path admits at its measured exact retained-byte peak");
        if (exactCap == 0u)
            continue;

        dxfRW codec(filename.c_str());
        Capture capture;
        codec.setDxfReadRetainedByteBudget(exactCap - 1u);
        const bool refused = !codec.read(&capture, false);
        const bool noEntityCallbacks = capture.events.empty()
            && capture.names.empty() && capture.lineHandles.empty();
        const bool resourceDiagnostic = codec.getLastDiagnostic().cause
                == DRW::OperationCause::ResourceLimit
            && codec.getLastDiagnostic().code == "dxf-retained-byte-budget";

        codec.setDxfReadRetainedByteBudget(exactCap);
        const bool retried = codec.read(&capture, false);
        t.expect(refused && noEntityCallbacks,
                 "one-byte-under INSERT name budget refuses before INSERT or following LINE callbacks");
        t.expect(resourceDiagnostic,
                 "INSERT name callback refusal reports retained-byte ResourceLimit");
        t.expect(retried
                     && capture.events
                         == std::vector<std::string>{"INSERT", "LINE"}
                     && capture.names == std::vector<std::string>{blockName}
                     && capture.insertionPoints.size() == 1u
                     && capture.insertionPoints.front().x == 1.0
                     && capture.insertionPoints.front().y == 2.0
                     && capture.lineHandles
                         == std::vector<std::uint32_t>{0xA2u},
                 "same-facade exact-budget retry publishes INSERT then following LINE");
    }
}

void testDxfHatchGradientStopTextOwnerBudget(TestContext& t) {
    class HatchParseProbe final : public DRW_Hatch {
    public:
        using DRW_Hatch::parseCode;
        using DRW_Hatch::resetDwgState;
    };
    const std::string source =
        "2\nANSI31\n470\nLINEAR\n453\n1\n463\n0.5\n"
        "432\nOLDNAME\n432\nCOLORNAME\n"
        "433\nOLDBOOK\n433\nBOOKNAME\n";
    const auto parsesAtLimit = [&source](std::size_t limit,
                                         std::size_t expectedBytes,
                                         HatchParseProbe* parsedHatch = nullptr,
                                         std::size_t* recordsRead = nullptr) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        HatchParseProbe localHatch;
        HatchParseProbe& hatch = parsedHatch != nullptr
            ? *parsedHatch : localHatch;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        std::size_t count = 0u;
        int code = 0;
        while (reader->readRec(&code)) {
            ++count;
            if (!hatch.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        if (recordsRead != nullptr)
            *recordsRead = count;
        if (!parsed || hatch.gradColors.size() != 1u
            || hatch.gradColors[0].colorName != "COLORNAME"
            || hatch.gradColors[0].colorBookName != "BOOKNAME"
            || budget->used() != expectedBytes || budget->exceeded())
            return false;
        return true;
    };

    constexpr std::size_t expectedRetainedBytes =
        sizeof("ANSI31") - 1u + sizeof("LINEAR") - 1u
        + sizeof("COLORNAME") - 1u + sizeof("BOOKNAME") - 1u;
    std::size_t low = 0u;
    std::size_t high = 4096u;
    t.expect(parsesAtLimit(high, expectedRetainedBytes),
             "HATCH gradient stop color/book names parse with ample retained-byte budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (parsesAtLimit(middle, expectedRetainedBytes))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    t.expect(exactPeak > expectedRetainedBytes
                 && parsesAtLimit(exactPeak, expectedRetainedBytes),
             "HATCH gradient stop names establish an exact retained-byte peak");

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
        HatchParseProbe hatch;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!hatch.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        reader.reset();
        t.expect(parsed && hatch.gradColors.size() == 1u
                     && hatch.gradColors[0].colorName == "COLORNAME"
                     && hatch.gradColors[0].colorBookName == "BOOKNAME"
                     && budget->used() == expectedRetainedBytes,
                 "HATCH gradient stop names remain charged after reader teardown");
        if (hatch.gradColors.size() == 1u) {
            HatchParseProbe copy(hatch);
            HatchParseProbe assigned;
            assigned = hatch;
            hatch.resetDwgState();
            t.expect(budget->used() == expectedRetainedBytes
                         && copy.gradColors[0].colorName == "COLORNAME"
                         && copy.gradColors[0].colorBookName == "BOOKNAME"
                         && assigned.gradColors[0].colorName == "COLORNAME"
                         && assigned.gradColors[0].colorBookName == "BOOKNAME",
                     "HATCH gradient stop lease survives copy and assignment");
            copy.resetDwgState();
            HatchParseProbe moved(std::move(assigned));
            assigned.resetDwgState();
            HatchParseProbe moveAssigned;
            moveAssigned = std::move(moved);
            moved.resetDwgState();
            t.expect(budget->used() == expectedRetainedBytes
                         && moveAssigned.gradColors.size() == 1u,
                     "HATCH gradient stop lease transfers through move operations");
            moveAssigned.resetDwgState();
            t.expect(budget->used() == 0u,
                     "final HATCH reset releases gradient stop names");
        }
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak - 1u);
        HatchParseProbe hatch;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        std::size_t recordsRead = 0u;
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            ++recordsRead;
            if (!hatch.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        reader.reset();
        t.expect(!parsed && recordsRead == 8u && budget->exceeded()
                     && hatch.gradColors.size() == 1u
                     && hatch.gradColors[0].colorName == "COLORNAME"
                     && hatch.gradColors[0].colorBookName == "OLDBOOK"
                     && budget->used()
                         == expectedRetainedBytes - (sizeof("BOOKNAME") - 1u)
                            + (sizeof("OLDBOOK") - 1u),
                 "one-byte-under HATCH budget preserves the old stop book name and charge");
        hatch.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected HATCH gradient stop replacement releases on reset");
    }
}
}
