#line 10469 "tests/wave1_tests.cpp"
namespace {
void testCommonObjectReferenceOutputIdGuard(TestContext& t) {
    enum class Edge { Reactor, ExtensionDictionary };
    const auto writeDictionary = [](dxfRW& writer, Edge edge,
                                    std::uint32_t source) {
        DRW_Dictionary object;
        object.handle = 0x500u;
        object.parentHandle = 0x600u;
        if (edge == Edge::Reactor)
            object.reactorHandles = {source};
        else
            object.xDictHandle = source;
        return writer.writeDictionary(&object);
    };

    for (const bool binary : {false, true}) {
        for (const Edge edge : {Edge::Reactor, Edge::ExtensionDictionary}) {
            const std::uint32_t invalidSources[] = {0u};
            for (const std::uint32_t source : invalidSources) {
                if (edge == Edge::ExtensionDictionary && source == 0u)
                    continue; // zero means the optional edge is absent.
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);
                t.expect(!writeDictionary(writer, edge, source)
                             && output.str().empty(),
                         "common reactor/XDICTIONARY rejects invalid source IDs before output");
            }

            for (const std::uint32_t mapped : {0u}) {
                const std::uint32_t source = 0x1110u;
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                writer.setHandleRemap({{source, mapped}});
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);
                t.expect(!writeDictionary(writer, edge, source)
                             && output.str().empty(),
                         "common reactor/XDICTIONARY rejects invalid remap IDs before output");
            }

            const std::uint32_t source = 0x1110u;
            std::ostringstream resolverOutput;
            dxfRW resolverWriter("");
            resolverWriter.version = DRW::AC1032;
            resolverWriter.binFile = binary;
            resolverWriter.setReferenceResolver(
                [source](std::uint32_t candidate) {
                    return candidate == source ? 0u : candidate;
                });
            if (binary)
                resolverWriter.writer =
                    std::make_unique<dxfWriterBinary>(&resolverOutput);
            else
                resolverWriter.writer =
                    std::make_unique<dxfWriterAscii>(&resolverOutput);
            const bool wrote = writeDictionary(resolverWriter, edge, source);
            const bool sentinelWritten =
                resolverWriter.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(resolverOutput.str(), binary,
                                                     ended);
            const char* marker = edge == Edge::Reactor
                ? "102:{ACAD_REACTORS" : "102:{ACAD_XDICTIONARY";
            t.expect(wrote && sentinelWritten && ended,
                     "common resolver zero preserves record framing");
            t.expect(std::find(tags.begin(), tags.end(), marker) == tags.end(),
                     "common resolver zero omits the optional edge group");
        }
    }

    const auto writeRetainedGroup = [](dxfRW& writer, Edge edge,
                                       const std::string& handle) {
        DRW_Dictionary object;
        object.handle = 0x500u;
        object.parentHandle = 0x600u;
        if (edge == Edge::Reactor) {
            object.appData.push_back({
                {102, std::string("{ACAD_REACTORS")},
                {330, handle}, {102, std::string("}")}});
        } else {
            object.appData.push_back({
                {102, std::string("{ACAD_XDICTIONARY")},
                {360, handle}, {102, std::string("}")}});
        }
        return writer.writeDictionary(&object);
    };
    for (const bool binary : {false, true}) {
        for (const Edge edge : {Edge::Reactor, Edge::ExtensionDictionary}) {
            for (const std::string& source : {std::string("0")}) {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);
                const bool wrote = writeRetainedGroup(writer, edge, source);
                const std::string label = std::string("retained ACAD ")
                    + (edge == Edge::Reactor ? "REACTORS" : "XDICTIONARY")
                    + " source " + source;
                t.expect(!wrote, (label + " rejects invalid source ID").c_str());
                t.expect(output.str().empty(),
                         (label + " refusal rolls back record bytes").c_str());
            }
            for (const std::uint32_t mapped : {0u}) {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                writer.setHandleRemap({{0x1110u, mapped}});
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);
                t.expect(!writeRetainedGroup(writer, edge, "1110")
                             && output.str().empty(),
                         "retained ACAD common group rejects null/sentinel remap IDs before output");
            }

            std::ostringstream resolverOutput;
            dxfRW resolverWriter("");
            resolverWriter.version = DRW::AC1032;
            resolverWriter.binFile = binary;
            resolverWriter.setReferenceResolver([](std::uint32_t source) {
                return source == 0x1110u ? 0u : source;
            });
            if (binary)
                resolverWriter.writer =
                    std::make_unique<dxfWriterBinary>(&resolverOutput);
            else
                resolverWriter.writer =
                    std::make_unique<dxfWriterAscii>(&resolverOutput);
            const bool wrote = writeRetainedGroup(resolverWriter, edge, "1110");
            const bool sentinelWritten =
                resolverWriter.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(resolverOutput.str(), binary,
                                                     ended);
            const char* marker = edge == Edge::Reactor
                ? "102:{ACAD_REACTORS" : "102:{ACAD_XDICTIONARY";
            t.expect(wrote && sentinelWritten && ended,
                     "retained app-data resolver zero preserves record framing");
            t.expect(std::find(tags.begin(), tags.end(), marker) == tags.end(),
                     "retained app-data resolver zero omits the optional group");
        }
    }

    const auto writeEntityReference = [](dxfRW& writer, Edge edge,
                                         std::uint32_t source) {
        DRW_Line entity;
        if (edge == Edge::Reactor)
            entity.reactorHandles = {source};
        else
            entity.xDictHandle = source;
        return writer.writeLine(&entity);
    };
    for (const bool binary : {false, true}) {
        for (const Edge edge : {Edge::Reactor, Edge::ExtensionDictionary}) {
            if (edge == Edge::Reactor) {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);
                t.expect(!writeEntityReference(writer, edge, 0u)
                             && output.str().empty(),
                         "entity reactor rejects zero source ID atomically");
            }

            {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                writer.setHandleRemap({{0x1110u, 0u}});
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);
                t.expect(!writeEntityReference(writer, edge, 0x1110u)
                             && output.str().empty(),
                         "entity common reference rejects zero remap ID atomically");
            }

            {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                writer.setHandleRemap({{0x1110u, 0xA110u}});
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);
                const bool wrote =
                    writeEntityReference(writer, edge, 0x1110u);
                const bool sentinelWritten =
                    writer.writer->writeString(0, "WIRE_END");
                bool ended = false;
                const auto tags = numericWireProjection(output.str(), binary,
                                                         ended);
                const char* marker = edge == Edge::Reactor
                    ? "102:{ACAD_REACTORS" : "102:{ACAD_XDICTIONARY";
                const char* reference = edge == Edge::Reactor
                    ? "330:A110" : "360:A110";
                t.expect(wrote && sentinelWritten && ended,
                         "entity common reference mapping preserves framing");
                const auto markerAt =
                    std::find(tags.begin(), tags.end(), marker);
                t.expect(markerAt != tags.end()
                             && tags.end() - markerAt >= 2
                             && *(markerAt + 1) == reference,
                         "entity common reference emits exact remapped ID");
            }

            {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                writer.setReferenceResolver([](std::uint32_t source) {
                    return source == 0x1110u ? 0u : source;
                });
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);
                const bool wrote =
                    writeEntityReference(writer, edge, 0x1110u);
                const bool sentinelWritten =
                    writer.writer->writeString(0, "WIRE_END");
                bool ended = false;
                const auto tags = numericWireProjection(output.str(), binary,
                                                         ended);
                const char* marker = edge == Edge::Reactor
                    ? "102:{ACAD_REACTORS" : "102:{ACAD_XDICTIONARY";
                t.expect(wrote && sentinelWritten && ended,
                         "entity resolver zero preserves record framing");
                t.expect(std::find(tags.begin(), tags.end(), marker) == tags.end(),
                         "entity resolver zero omits the optional edge group");
            }
        }
    }
}

void testCommonReactorCountBound(TestContext& t) {
    constexpr std::size_t kOverLimitReactorCount = 1000001u;
    for (const bool binary : {false, true}) {
        {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1032;
            writer.binFile = binary;
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));
            DRW_Line entity;
            entity.reactorHandles.assign(kOverLimitReactorCount, 0x1110u);
            t.expect(!writer.writeLine(&entity) && output.str().empty(),
                     "entity reactors above the bounded count refuse atomically");
        }
        {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1032;
            writer.binFile = binary;
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));
            DRW_Dictionary object;
            object.handle = 0x500u;
            object.parentHandle = 0x600u;
            object.reactorHandles.assign(kOverLimitReactorCount, 0x1110u);
            t.expect(!writer.writeDictionary(&object) && output.str().empty(),
                     "table-entry reactors above the bounded count refuse atomically");
        }
    }
}

void testMlineStyleColorAdmission(TestContext& t) {
    for (const bool binary : {false, true}) {
        const auto rejectsWithoutPublication = [&](const char* label,
                                                   DRW_MLineStyle style) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1032;
            writer.binFile = binary;
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));
            style.handle = 0xA500u;
            style.parentHandle = 0xA600u;
            style.name = "CMC_STYLE";
            const std::string message = std::string(label)
                + (binary ? " binary" : " ASCII")
                + " refuses before record publication";
            t.expect(!writer.writeMLineStyle(&style) && output.str().empty(),
                     message.c_str());
        };

        DRW_MLineStyle rgbFill;
        rgbFill.fillColor = 256;
        rgbFill.fillColor24 = 0x00A600;
        rgbFill.fillColorMethod = 0xC2;
        rejectsWithoutPublication("RGB fill", rgbFill);

        DRW_MLineStyle namedBookFill;
        namedBookFill.fillColor = 104;
        namedBookFill.fillColorMethod = 0xC3;
        namedBookFill.fillColorName = "named color";
        namedBookFill.fillColorBookName = "book palette";
        rejectsWithoutPublication("named/book fill", namedBookFill);

        DRW_MLineStyle flaggedColor;
        flaggedColor.fillColor = 104;
        flaggedColor.fillColorMethod = 0xC3;
        flaggedColor.fillColorFlags = 0x80;
        rejectsWithoutPublication("unknown CMC flags", flaggedColor);

        DRW_MLineStyle rgbElement;
        DRW_MLineElement element;
        element.offset = 0.5;
        element.color = 256;
        element.color24 = 0x00A600;
        element.colorMethod = 0xC2;
        element.linetype = "CONTINUOUS";
        rgbElement.elements.push_back(element);
        rejectsWithoutPublication("RGB element", rgbElement);

        for (const double invalidAngle : {
                 std::numeric_limits<double>::quiet_NaN(),
                 std::numeric_limits<double>::infinity(),
                 -std::numeric_limits<double>::infinity()}) {
            for (const bool startAngle : {true, false}) {
                DRW_MLineStyle invalid;
                invalid.name = "NONFINITE_ANGLE";
                if (startAngle)
                    invalid.startAngle = invalidAngle;
                else
                    invalid.endAngle = invalidAngle;
                const std::string label = std::string(startAngle
                    ? "non-finite start angle " : "non-finite end angle ")
                    + (std::isnan(invalidAngle) ? "NaN"
                       : invalidAngle > 0.0 ? "+Inf" : "-Inf");
                rejectsWithoutPublication(label.c_str(), invalid);
            }
        }

        std::ostringstream finiteOutput;
        dxfRW finiteWriter("");
        finiteWriter.version = DRW::AC1032;
        finiteWriter.binFile = binary;
        finiteWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&finiteOutput))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&finiteOutput));
        DRW_MLineStyle finiteAngles;
        finiteAngles.handle = 0xA500u;
        finiteAngles.parentHandle = 0xA600u;
        finiteAngles.name = "FINITE_ANGLE";
        finiteAngles.startAngle = 1.25;
        finiteAngles.endAngle = 2.5;
        bool ended = false;
        const bool finiteAndSentinel =
            finiteWriter.writeMLineStyle(&finiteAngles)
            && finiteWriter.writer->writeString(0, "WIRE_END");
        const auto finiteTags = numericWireProjection(
            finiteOutput.str(), binary, ended);
        const auto finiteRecord = std::find(
            finiteTags.begin(), finiteTags.end(), "0:MLINESTYLE");
        const auto sentinelRecord = std::find(
            finiteTags.begin(), finiteTags.end(), "0:WIRE_END");
        t.expect(finiteAndSentinel && ended
                     && finiteRecord != finiteTags.end()
                     && sentinelRecord != finiteTags.end()
                     && finiteRecord < sentinelRecord,
                 binary
                     ? "finite MLINESTYLE and following sentinel write in binary after fresh-writer refusal controls"
                     : "finite MLINESTYLE and following sentinel write in ASCII after fresh-writer refusal controls");
    }

    std::ostringstream output;
    dxfRW writer("");
    writer.version = DRW::AC1032;
    writer.binFile = false;
    writer.writer = std::make_unique<dxfWriterAscii>(&output);
    writer.setHandleRemap({{0x500u, 0xA500u}, {0x600u, 0xA600u}});
    writer.getWritingContext()->lineTypesMap.emplace_back("CONTINUOUS", 0x800u);
    DRW_MLineStyle representable;
    representable.handle = 0x500u;
    representable.parentHandle = 0x600u;
    representable.name = "ACI_STYLE";
    DRW_MLineElement line;
    line.offset = 0.5;
    line.color = 104;
    line.linetype = "CONTINUOUS";
    representable.elements.push_back(line);
    bool ended = false;
    const bool written = writer.writeMLineStyle(&representable)
        && writer.writer->writeString(0, "WIRE_END");
    const auto tags = numericWireProjection(output.str(), false, ended);
    t.expect(written && ended
                 && std::find(tags.begin(), tags.end(), "5:A500") != tags.end()
                 && std::find(tags.begin(), tags.end(), "330:A600") != tags.end()
                 && std::find(tags.begin(), tags.end(), "62:104") != tags.end()
                 && std::find(tags.begin(), tags.end(), "6:CONTINUOUS") != tags.end(),
             "ACI MLINESTYLE output preserves remapped identity and resolved LTYPE name");
}

class MLineStyleParseProbe final : public DRW_MLineStyle {
public:
    bool parsePayload(const std::string& payload) {
        resetDxf();
        std::istringstream input(payload);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        int code = 0;
        while (reader->readRec(&code)) {
            if (!parseCode(code, reader))
                return false;
        }
        return validateDxfRecord();
    }
};

void testMLineStyleDxfDefaults(TestContext& t) {
    DRW_MLineStyle api;
    t.expect(api.startAngle==0.0&&api.endAngle==0.0,
             "MLINESTYLE API construction preserves zero-angle defaults");
    api.startAngle=25.0;api.endAngle=155.0;api.reset();
    t.expect(api.startAngle==0.0&&api.endAngle==0.0,
             "MLINESTYLE API reset keeps its zero-angle contract");
    const std::string tuple="71\n1\n49\n0.5\n62\n104\n6\nCONTINUOUS\n";
    struct Row {std::string payload;double start,end;};
    const std::vector<Row> cases{
        {tuple,90.0,90.0},{"51\n0\n"+tuple,0.0,90.0},{"52\n0\n"+tuple,90.0,0.0},
        {"51\n0\n52\n0\n"+tuple,0.0,0.0},{"52\n157.5\n"+tuple+"51\n22.5\n",22.5,157.5},
        {tuple+"51\n-0\n52\n-0\n",-0.0,-0.0}};
    MLineStyleParseProbe reused;std::size_t parsed=0u;
    for(const auto& row:cases) {
        t.expect(reused.parsePayload(row.payload)&&reused.startAngle==row.start&&reused.endAngle==row.end
                     &&std::signbit(reused.startAngle)==std::signbit(row.start)
                     &&std::signbit(reused.endAngle)==std::signbit(row.end),
                 "MLINESTYLE independent omitted/default/explicit/reordered angles survive probe reuse");++parsed;
    }
    t.expect(!reused.parsePayload("51\n12\n71\n2\n49\n0.5\n62\n104\n6\nCONTINUOUS\n")
                 &&reused.parsePayload(tuple)&&reused.startAngle==90.0&&reused.endAngle==90.0,
             "MLINESTYLE rejected partial record cannot contaminate following DXF defaults");
    std::cout<<"MLINESTYLE DXF defaults profiles="<<parsed<<"; reused omission=90/90; API constructor/reset=0/0\n";
}

void testMlineStyleDxfSchemaAdmission(TestContext& t) {
    const std::string validReordered =
        "51\n0.0\n71\n1\n49\n0.5\n6\nCONTINUOUS\n"
        "62\n104\n52\n1.5\n";
    MLineStyleParseProbe valid;
    t.expect(valid.parsePayload(validReordered)
                 && valid.elements.size() == 1u
                 && valid.elements.front().linetype == "CONTINUOUS"
                 && valid.elements.front().color == 104,
             "MLINESTYLE parser accepts legal field reorder with complete tuple");

    const std::vector<std::string> invalidPayloads {
        "49\n0.5\n62\n104\n6\nCONTINUOUS\n", // missing count
        "71\n1\n71\n1\n49\n0.5\n62\n104\n6\nCONTINUOUS\n",
        "71\n2\n49\n0.5\n62\n104\n6\nCONTINUOUS\n", // count mismatch
        "71\n1\n49\n0.5\n62\n104\n", // missing linetype
        "71\n1\n49\n0.5\n6\nCONTINUOUS\n", // missing color
        "71\n1\n49\n0.5\n62\n104\n62\n105\n6\nCONTINUOUS\n",
        "71\n1\n49\n0.5\n62\n104\n6\nCONTINUOUS\n6\nBYLAYER\n"
    };
    for (std::size_t index = 0; index < invalidPayloads.size(); ++index) {
        MLineStyleParseProbe invalid;
        t.expect(!invalid.parsePayload(invalidPayloads[index]),
                 "MLINESTYLE parser rejects missing, duplicate, or incomplete schema fields");
    }
}

void testMLineStyleReferenceHandleRemapping(TestContext& t) {
    std::vector<std::string> asciiProjection;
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
        writer.setHandleRemap({{0x500u, 0xA500u}, {0x600u, 0xA600u}});
        writer.getWritingContext()->lineTypesMap.emplace_back("CONTINUOUS", 0x800u);

        DRW_MLineStyle style;
        style.handle = 0x500u;
        style.parentHandle = 0x600u;
        style.name = "CUSTOM_MLINE";
        DRW_MLineElement namedElement;
        namedElement.linetype = "CONTINUOUS";
        style.elements.push_back(namedElement);
        DRW_MLineElement handleResolvedElement;
        handleResolvedElement.linetypeHandle = 0x800u;
        style.elements.push_back(handleResolvedElement);
        style.elements.emplace_back();  // Defaults to BYLAYER.
        DRW_MLine mline;
        mline.handle = 0x700u;
        mline.parentHandle = 0x800u;
        mline.styleName = style.name;
        mline.styleHandle = style.handle;

        const bool written = writer.writeMLineStyle(&style)
            && writer.writeMLine(&mline)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        t.expect(written && ended,
                 "MLINESTYLE reference output preserves following record framing");
        t.expect(std::count(tags.begin(), tags.end(), "0:MLINESTYLE") == 1
                     && std::count(tags.begin(), tags.end(), "0:MLINE") == 1
                     && std::count(tags.begin(), tags.end(), "5:A500") == 1
                     && std::count(tags.begin(), tags.end(), "2:CUSTOM_MLINE") == 2
                     && std::count(tags.begin(), tags.end(), "340:A500") == 1,
                 "MLINE code 340 remaps to the emitted MLINESTYLE identity");
        std::vector<std::string> emittedLineTypes;
        const auto mlineRecord = std::find(tags.begin(), tags.end(), "0:MLINE");
        std::copy_if(tags.begin(), mlineRecord,
                     std::back_inserter(emittedLineTypes),
                     [](const auto& tag) { return tag.rfind("6:", 0) == 0; });
        t.expect(emittedLineTypes
                     == std::vector<std::string>{"6:CONTINUOUS",
                                                 "6:CONTINUOUS",
                                                 "6:BYLAYER"},
                 "MLINESTYLE emits direct, handle-resolved, and default linetypes in order");
        t.expect(style.elements.size() == 3
                     && style.elements[0].linetype == "CONTINUOUS"
                     && style.elements[1].linetype.empty()
                     && style.elements[2].linetype.empty(),
                 "MLINESTYLE linetype emission leaves caller-owned names unchanged");
        if (!binary)
            asciiProjection = tags;
        else
            t.expect(tags == asciiProjection,
                     "MLINESTYLE and MLINE ASCII/binary links agree exactly");

        std::ostringstream rejectedOutput;
        dxfRW rejectingWriter("");
        rejectingWriter.version = DRW::AC1032;
        rejectingWriter.binFile = binary;
        rejectingWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&rejectedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&rejectedOutput));
        DRW_MLine invalid = mline;
        invalid.styleHandle = DRW::NoHandle;
        t.expect(!rejectingWriter.writeMLine(&invalid)
                     && rejectedOutput.str().empty(),
                 "MLINE sentinel style handle refuses before record publication");

        std::ostringstream resolvedOutput;
        dxfRW resolvedWriter("");
        resolvedWriter.version = DRW::AC1032;
        resolvedWriter.binFile = binary;
        resolvedWriter.setHandleRemap({{0x500u, 0xA500u}});
        resolvedWriter.setReferenceResolver([](std::uint32_t source) {
            return source == 0x500u ? 0xB500u : source;
        });
        resolvedWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&resolvedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&resolvedOutput));
        const bool resolved = resolvedWriter.writeMLine(&mline)
            && resolvedWriter.writer->writeString(0, "WIRE_END");
        bool resolvedEnded = false;
        const auto resolvedTags = numericWireProjection(
            resolvedOutput.str(), binary, resolvedEnded);
        t.expect(resolved && resolvedEnded
                     && std::count(resolvedTags.begin(), resolvedTags.end(),
                                   "340:B500") == 1
                     && std::count(resolvedTags.begin(), resolvedTags.end(),
                                   "340:A500") == 0,
                 "MLINE code 340 uses the final resolver identity");

        std::ostringstream missingOutput;
        dxfRW missingWriter("");
        missingWriter.version = DRW::AC1032;
        missingWriter.binFile = binary;
        missingWriter.setReferenceResolver([](std::uint32_t source) {
            return source == 0x500u ? 0u : source;
        });
        missingWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&missingOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&missingOutput));
        t.expect(!missingWriter.writeMLine(&mline)
                     && missingOutput.str().empty(),
                 "unresolved MLINESTYLE target preserves destination");

        std::ostringstream retryOutput;
        dxfRW retryWriter("");
        retryWriter.version = DRW::AC1032;
        retryWriter.binFile = binary;
        retryWriter.setReferenceResolver([](std::uint32_t source) {
            return source == 0x500u ? 0xB500u : source;
        });
        retryWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        t.expect(retryWriter.writeMLine(&mline),
                 "MLINE accepts corrected fresh-writer retry");
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1024;
        writer.binFile = binary;
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        writer.getWritingContext()->lineTypesMap.emplace_back(
            "CONTINUOUS", 0x800u);
        DRW_MLineStyle style;
        style.handle = 0xA500u;
        style.parentHandle = 0xA600u;
        style.name = "DWG_LINETYPE_SENTINELS";
        DRW_MLineElement byLayer;
        byLayer.linetypeIndex = 32767;
        style.elements.push_back(byLayer);
        DRW_MLineElement byBlock;
        byBlock.linetypeIndex = 32766;
        style.elements.push_back(byBlock);
        DRW_MLineElement continuous;
        continuous.linetypeIndex = 0;
        style.elements.push_back(continuous);
        const bool written = writer.writeMLineStyle(&style)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        std::vector<std::string> emittedLineTypes;
        std::copy_if(tags.begin(), tags.end(),
                     std::back_inserter(emittedLineTypes),
                     [](const auto& tag) { return tag.rfind("6:", 0) == 0; });
        t.expect(written && ended
                     && emittedLineTypes
                         == std::vector<std::string>{"6:BYLAYER", "6:BYBLOCK",
                                                     "6:CONTINUOUS"},
                 binary
                     ? "AC1024 MLINESTYLE DWG built-in linetype indices retain BYLAYER/BYBLOCK/CONTINUOUS in binary DXF"
                     : "AC1024 MLINESTYLE DWG built-in linetype indices retain BYLAYER/BYBLOCK/CONTINUOUS in ASCII DXF");

        std::ostringstream rejectedOutput;
        dxfRW rejectingWriter("");
        rejectingWriter.version = DRW::AC1024;
        rejectingWriter.binFile = binary;
        rejectingWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&rejectedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&rejectedOutput));
        DRW_MLineStyle unresolved = style;
        unresolved.elements[0].linetypeIndex = 7;
        t.expect(!rejectingWriter.writeMLineStyle(&unresolved)
                     && rejectedOutput.str().empty(),
                 binary
                     ? "AC1024 MLINESTYLE unknown DWG linetype index refuses before binary record publication"
                     : "AC1024 MLINESTYLE unknown DWG linetype index refuses before ASCII record publication");
    }
}

void testMLeaderStyleVersionAndHandleRemapping(TestContext& t) {
    const std::array<DRW::Version, 3> versions{
        DRW::AC1021, DRW::AC1024, DRW::AC1027};
    const std::map<std::uint32_t, std::uint32_t> remap{
        {0xA000u, 0xB000u}, {0xA001u, 0xB001u},
        {0xA002u, 0xB002u}, {0xA003u, 0xB003u},
        {0xA004u, 0xB004u}, {0xA005u, 0xB005u}};
    const auto hasCode = [](const std::vector<std::string>& tags, int code) {
        const std::string prefix = std::to_string(code) + ":";
        return std::any_of(tags.begin(), tags.end(),
            [&prefix](const std::string& tag) {
                return tag.compare(0, prefix.size(), prefix) == 0;
            });
    };

    for (const DRW::Version version : versions) {
        std::vector<std::string> asciiProjection;
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = version;
            writer.binFile = binary;
            writer.setHandleRemap(remap);
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));

            DRW_MLeaderStyle style;
            style.handle = 0xA000u;
            style.parentHandle = 0xA001u;
            style.name = "VERSIONED_MLEADERSTYLE";
            style.styleVersion = 2;
            style.textExtended = true;
            style.leaderLineTypeHandle.ref = 0xA002u;
            style.arrowHeadBlockHandle.ref = 0xA003u;
            style.textStyleHandle.ref = 0xA004u;
            style.blockHandle.ref = 0xA005u;

            const bool written = writer.writeMLeaderStyle(&style)
                && writer.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(output.str(), binary, ended);
            t.expect(written && ended,
                     "versioned MLEADERSTYLE preserves following-record framing");
            t.expect(!hasCode(tags, 2) && !hasCode(tags, 70),
                     "MLEADERSTYLE output omits table-only name and flags groups");
            for (const char* expected : {"5:B000", "330:B001", "340:B002",
                                         "341:B003", "342:B004", "343:B005"})
                t.expect(std::find(tags.begin(), tags.end(), expected) != tags.end(),
                         "MLEADERSTYLE own, owner, and typed references use remapped handles");
            t.expect(hasCode(tags, 179) == (version >= DRW::AC1024),
                     "MLEADERSTYLE group 179 follows the R2010 target floor");
            t.expect(hasCode(tags, 298) == (version >= DRW::AC1027),
                     "MLEADERSTYLE group 298 follows the R2013 target floor");
            t.expect(hasCode(tags, 271) == (version >= DRW::AC1024),
                     "MLEADERSTYLE groups 271-273 follow the R2010 target floor");
            t.expect(!hasCode(tags, 272) && !hasCode(tags, 273),
                     "MLEADERSTYLE unset vertical attachments are omitted");
            if (!binary)
                asciiProjection = tags;
            else
                t.expect(tags == asciiProjection,
                         "versioned MLEADERSTYLE ASCII/binary fields agree exactly");
        }
    }

    for (const bool binary : {false, true}) {
        for (const DRW::Version version :
             {DRW::AC1021, DRW::AC1024, DRW::AC1027}) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = version;
            writer.binFile = binary;
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            DRW_MLeaderStyle style;
            style.handle = 0xA000u;
            style.parentHandle = 0xA001u;
            style.name = "VERSIONED_VERTICAL_ATTACHMENT_MLEADERSTYLE";
            style.attachmentDirection = 1;
            style.bottomAttachment = 9;
            style.topAttachment = 10;
            const bool written = writer.writeMLeaderStyle(&style);
            if (version < DRW::AC1024) {
                t.expect(!written && output.str().empty(),
                         "AC1021 refuses nondefault R2010 MLEADERSTYLE attachment data before output");
                continue;
            }
            bool ended = false;
            const auto tags = numericWireProjection(output.str(), binary, ended);
            t.expect(written && hasCode(tags, 271)
                         && std::find(tags.begin(), tags.end(), "271:1")
                             != tags.end()
                         && std::find(tags.begin(), tags.end(), "272:9")
                             != tags.end()
                         && std::find(tags.begin(), tags.end(), "273:10")
                             != tags.end(),
                     "R2010+ MLEADERSTYLE emits exact attachment groups 271-273");
        }
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = binary;
        writer.setHandleRemap(remap);
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        DRW_MLeaderStyle style;
        style.handle = 0xA000u;
        style.parentHandle = 0xA001u;
        style.name = "VERSIONED_MLEADERSTYLE";
        style.styleVersion = 2;
        style.textExtended = true;
        style.leaderLineTypeHandle.ref = 0xA002u;
        style.textStyleHandle.ref = 0xA004u;
        const bool written = writer.writeMLeaderStyle(&style)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        t.expect(written && ended
                     && hasCode(tags, 340) && !hasCode(tags, 341)
                     && hasCode(tags, 342) && !hasCode(tags, 343),
                 "MLEADERSTYLE omits absent arrowhead and block references");

        std::ostringstream oldVersionOutput;
        dxfRW oldVersionWriter("");
        oldVersionWriter.version = DRW::AC1018;
        oldVersionWriter.binFile = binary;
        oldVersionWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&oldVersionOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&oldVersionOutput));
        t.expect(!oldVersionWriter.writeMLeaderStyle(&style)
                     && oldVersionOutput.str().empty(),
                 "MLEADERSTYLE refuses targets below its R2007 floor");
    }

    dwgHandle DRW_MLeaderStyle::* references[] = {
        &DRW_MLeaderStyle::leaderLineTypeHandle,
        &DRW_MLeaderStyle::arrowHeadBlockHandle,
        &DRW_MLeaderStyle::textStyleHandle,
        &DRW_MLeaderStyle::blockHandle};
    for (const auto reference : references) {
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1027;
            writer.binFile = binary;
            writer.setHandleRemap({{0xA002u, 0u}});
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            DRW_MLeaderStyle invalid;
            invalid.handle = 0xA000u;
            invalid.parentHandle = 0xA001u;
            invalid.name = "INVALID_MLEADERSTYLE_REFERENCE";
            (invalid.*reference).ref = 0xA002u;
            t.expect(!writer.writeMLeaderStyle(&invalid) && output.str().empty(),
                     "MLEADERSTYLE reference remapped to null refuses before publication");
        }
    }
}

void testMLeaderStyleEnumDomains(TestContext& t) {
    struct EnumField {
        std::uint16_t DRW_MLeaderStyle::*member;
        int groupCode;
        std::uint16_t minimum;
        std::uint16_t maximum;
        bool omitZero;
        const char* label;
    };
    const std::array<EnumField, 12> fields{{
        {&DRW_MLeaderStyle::contentType, 170, 0, 3, false, "content type"},
        {&DRW_MLeaderStyle::drawMLeaderOrder, 171, 0, 1, false,
            "draw multi-leader order"},
        {&DRW_MLeaderStyle::drawLeaderOrder, 172, 0, 1, false,
            "draw leader order"},
        {&DRW_MLeaderStyle::leaderType, 173, 0, 2, false, "leader type"},
        {&DRW_MLeaderStyle::leftAttachment, 174, 0, 8, false,
            "left attachment"},
        {&DRW_MLeaderStyle::textAngleType, 175, 0, 2, false,
            "text angle type"},
        {&DRW_MLeaderStyle::textAlignmentType, 176, 0, 2, false,
            "text alignment type"},
        {&DRW_MLeaderStyle::blockConnectionType, 177, 0, 1, false,
            "block content connection type"},
        {&DRW_MLeaderStyle::rightAttachment, 178, 0, 8, false,
            "right attachment"},
        {&DRW_MLeaderStyle::attachmentDirection, 271, 0, 1, false,
            "attachment direction"},
        {&DRW_MLeaderStyle::bottomAttachment, 272, 9, 10, true,
            "bottom attachment"},
        {&DRW_MLeaderStyle::topAttachment, 273, 9, 10, true,
            "top attachment"}
    }};
    const auto fileTags = [](const std::filesystem::path& path, bool binary) {
        std::ifstream input(path, std::ios::binary);
        std::string bytes((std::istreambuf_iterator<char>(input)), {});
        if (binary && bytes.size() >= 22u)
            bytes.erase(0u, 22u);
        bool ended = false;
        return numericWireProjection(bytes, binary, ended);
    };
    const auto fieldValueIs = [](const std::vector<std::string>& tags,
                                 int groupCode, int value) {
        const auto begin = std::find(tags.begin(), tags.end(), "0:MLEADERSTYLE");
        if (begin == tags.end())
            return false;
        const auto end = std::find_if(std::next(begin), tags.end(),
            [](const std::string& tag) {
                return tag.compare(0u, 2u, "0:") == 0;
            });
        const std::string expected = std::to_string(groupCode) + ":"
            + std::to_string(value);
        return std::find(std::next(begin), end, expected) != end;
    };
    const auto fieldCodeIsAbsent = [](const std::vector<std::string>& tags,
                                      int groupCode) {
        const auto begin = std::find(tags.begin(), tags.end(), "0:MLEADERSTYLE");
        if (begin == tags.end())
            return false;
        const auto end = std::find_if(std::next(begin), tags.end(),
            [](const std::string& tag) {
                return tag.compare(0u, 2u, "0:") == 0;
            });
        const std::string prefix = std::to_string(groupCode) + ":";
        return std::find_if(std::next(begin), end,
            [&prefix](const std::string& tag) {
                return tag.compare(0u, prefix.size(), prefix) == 0;
            }) == end;
    };
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-mleader-style-enum-"
            + std::to_string(std::chrono::steady_clock::now()
                .time_since_epoch().count()) + ".dxf");

    class RetryInterface final : public dx_iface {
    public:
        RetryInterface() {
            cData = &data;
            currentBlock = data.mBlock;
            style.handle = 0xA600u;
            style.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            style.name = "ENUM_DOMAIN_MLEADERSTYLE";
            style.styleVersion = 2;
        }
        void writeObjects() override {
            (void)dxfW->writeMLeaderStyle(&style);
        }
        dx_data data;
        DRW_MLeaderStyle style;
    } iface;

    unsigned refusals = 0u;
    unsigned retries = 0u;
    for (const bool binary : {false, true}) {
        for (const EnumField& field : fields) {
            const std::vector<std::uint16_t> invalidValues = field.minimum == 9
                ? std::vector<std::uint16_t>{8, 11, 65535}
                : std::vector<std::uint16_t>{
                      static_cast<std::uint16_t>(field.maximum + 1u), 65535};
            for (const std::uint16_t invalid : invalidValues) {
                iface.style.contentType = 0;
                iface.style.drawMLeaderOrder = 0;
                iface.style.drawLeaderOrder = 0;
                iface.style.leaderType = 0;
                iface.style.leftAttachment = 0;
                iface.style.rightAttachment = 0;
                iface.style.textAngleType = 0;
                iface.style.textAlignmentType = 0;
                iface.style.blockConnectionType = 0;
                iface.style.attachmentDirection = 0;
                iface.style.topAttachment = 0;
                iface.style.bottomAttachment = 0;
                iface.style.*(field.member) = invalid;
                const std::string sentinel = "KEEP_MLEADERSTYLE_DESTINATION";
                { std::ofstream out(path, std::ios::binary); out << sentinel; }
                const bool written = iface.fileExport(
                    path.string(), DRW::AC1027, binary, &iface.data, false);
                std::ifstream saved(path, std::ios::binary);
                const bool destinationPreserved =
                    std::string(std::istreambuf_iterator<char>(saved), {})
                        == sentinel;
                const std::string refusalLabel =
                    "MLEADERSTYLE rejects invalid "
                    + std::string(field.label)
                    + " without publishing or editing the model";
                t.expect(!written && destinationPreserved
                             && iface.style.*(field.member) == invalid,
                         refusalLabel.c_str());
                if (written || !destinationPreserved)
                    continue;
                ++refusals;

                int corrected = invalid == field.maximum + 1u
                    ? field.maximum : 0;
                if (field.minimum == 9)
                    corrected = invalid == 8 ? 9 : invalid == 11 ? 10 : 0;
                iface.style.*(field.member) = corrected;
                const bool retried = iface.fileExport(
                    path.string(), DRW::AC1027, binary, &iface.data, false);
                const auto tags = retried ? fileTags(path, binary)
                                          : std::vector<std::string>{};
                const bool physicalValue = retried && (corrected == 0
                    && field.omitZero
                    ? fieldCodeIsAbsent(tags, field.groupCode)
                    : fieldValueIs(tags, field.groupCode, corrected));
                const std::string retryLabel =
                    "same-adapter MLEADERSTYLE corrected enum retry emits group "
                    + std::to_string(field.groupCode);
                t.expect(retried && physicalValue,
                         retryLabel.c_str());
                if (retried && physicalValue)
                    ++retries;
            }
        }
    }
    t.expect(refusals == 52u && retries == 52u,
             "MLEADERSTYLE enum boundaries cover ASCII/binary refusal and retry");

    for (const bool binary : {false, true}) {
        iface.style.attachmentDirection = 1;
        iface.style.topAttachment = 10;
        iface.style.bottomAttachment = 9;
        const std::string sentinel = "KEEP_PRE_R2010_MLEADERSTYLE_DESTINATION";
        { std::ofstream out(path, std::ios::binary); out << sentinel; }
        const bool written = iface.fileExport(
            path.string(), DRW::AC1021, binary, &iface.data, false);
        std::ifstream saved(path, std::ios::binary);
        const bool destinationPreserved =
            std::string(std::istreambuf_iterator<char>(saved), {}) == sentinel;
        t.expect(!written && destinationPreserved
                     && iface.style.attachmentDirection == 1
                     && iface.style.topAttachment == 10
                     && iface.style.bottomAttachment == 9,
                 "AC1021 MLEADERSTYLE R2010 attachment refusal preserves destination and model");

        iface.style.attachmentDirection = 0;
        iface.style.topAttachment = 0;
        iface.style.bottomAttachment = 0;
        const bool retried = iface.fileExport(
            path.string(), DRW::AC1021, binary, &iface.data, false);
        const auto tags = retried ? fileTags(path, binary)
                                  : std::vector<std::string>{};
        t.expect(retried && fieldCodeIsAbsent(tags, 271)
                     && fieldCodeIsAbsent(tags, 272)
                     && fieldCodeIsAbsent(tags, 273),
                 "same-adapter AC1021 retry omits unset R2010 attachment groups");
    }

    for (const DRW::Version version : {DRW::AC1024, DRW::AC1027}) {
        for (const bool binary : {false, true}) {
            for (const std::uint16_t invalid : {std::uint16_t{1},
                                                std::uint16_t{3},
                                                std::uint16_t{65535}}) {
                iface.style.styleVersion = invalid;
                const std::string sentinel = "KEEP_MLEADERSTYLE_VERSION_DESTINATION";
                { std::ofstream out(path, std::ios::binary); out << sentinel; }
                const bool written = iface.fileExport(
                    path.string(), version, binary, &iface.data, false);
                std::ifstream saved(path, std::ios::binary);
                const bool destinationPreserved =
                    std::string(std::istreambuf_iterator<char>(saved), {})
                        == sentinel;
                t.expect(!written && destinationPreserved
                             && iface.style.styleVersion == invalid,
                         "MLEADERSTYLE group-179 version refusal preserves destination and model");

                iface.style.styleVersion = 2;
                const bool retried = iface.fileExport(
                    path.string(), version, binary, &iface.data, false);
                const auto tags = retried ? fileTags(path, binary)
                                          : std::vector<std::string>{};
                t.expect(retried && fieldValueIs(tags, 179, 2),
                         "same-adapter MLEADERSTYLE group-179 version retry emits 2");
            }
        }
    }

    for (const bool binary : {false, true}) {
        for (const std::uint16_t invalid : {std::uint16_t{1},
                                            std::uint16_t{3},
                                            std::uint16_t{65535}}) {
            iface.style.styleVersion = invalid;
            const std::string sentinel =
                "KEEP_PRE_R2010_MLEADERSTYLE_VERSION_DESTINATION";
            { std::ofstream out(path, std::ios::binary); out << sentinel; }
            const bool written = iface.fileExport(
                path.string(), DRW::AC1021, binary, &iface.data, false);
            std::ifstream saved(path, std::ios::binary);
            const bool destinationPreserved =
                std::string(std::istreambuf_iterator<char>(saved), {})
                    == sentinel;
            t.expect(!written && destinationPreserved
                         && iface.style.styleVersion == invalid,
                     "AC1021 refuses an unrepresentable nondefault MLEADERSTYLE version before publication");

            iface.style.styleVersion = 2;
            const bool retried = iface.fileExport(
                path.string(), DRW::AC1021, binary, &iface.data, false);
            const auto tags = retried ? fileTags(path, binary)
                                      : std::vector<std::string>{};
            t.expect(retried && fieldCodeIsAbsent(tags, 179),
                     "same-adapter AC1021 MLEADERSTYLE version retry omits group 179");
        }
    }

    constexpr std::array<std::int32_t, 4> validMaxLeaderPoints{{
        -1, 0, 2, std::numeric_limits<std::int32_t>::max()
    }};
    constexpr std::array<std::int32_t, 3> invalidMaxLeaderPoints{{
        std::numeric_limits<std::int32_t>::min(), -2, 1
    }};
    for (const DRW::Version version : {
             DRW::AC1021, DRW::AC1024, DRW::AC1027}) {
        for (const bool binary : {false, true}) {
            for (const std::int32_t maxPoints : validMaxLeaderPoints) {
                iface.style.maxLeaderPoints = maxPoints;
                const bool written = iface.fileExport(
                    path.string(), version, binary, &iface.data, false);
                const auto tags = written ? fileTags(path, binary)
                                          : std::vector<std::string>{};
                t.expect(written && fieldValueIs(tags, 90, maxPoints),
                         "MLEADERSTYLE emits each valid maximum leader-points boundary exactly");
            }

            for (const std::int32_t invalid : invalidMaxLeaderPoints) {
                iface.style.maxLeaderPoints = invalid;
                const std::string sentinel =
                    "KEEP_MLEADERSTYLE_MAX_LEADER_POINTS_DESTINATION";
                { std::ofstream out(path, std::ios::binary); out << sentinel; }
                const bool written = iface.fileExport(
                    path.string(), version, binary, &iface.data, false);
                std::ifstream saved(path, std::ios::binary);
                const bool destinationPreserved =
                    std::string(std::istreambuf_iterator<char>(saved), {})
                        == sentinel;
                t.expect(!written && destinationPreserved
                             && iface.style.maxLeaderPoints == invalid,
                         "MLEADERSTYLE refuses invalid maximum leader points without mutation");

                iface.style.maxLeaderPoints = 2;
                const bool retried = iface.fileExport(
                    path.string(), version, binary, &iface.data, false);
                const auto tags = retried ? fileTags(path, binary)
                                          : std::vector<std::string>{};
                t.expect(retried && fieldValueIs(tags, 90, 2),
                         "same-adapter MLEADERSTYLE maximum leader-points retry emits group 90");
            }
        }
    }
    iface.style.maxLeaderPoints = 0;

    constexpr std::array<std::int32_t, 27> validLineWeights{{
        -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40,
        50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211
    }};
    for (const bool binary : {false, true}) {
        for (const std::int32_t lineWeight : validLineWeights) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1027;
            writer.binFile = binary;
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            DRW_MLeaderStyle style;
            style.handle = 0xA700u;
            style.parentHandle = 0xA701u;
            style.name = "LINEWEIGHT_DOMAIN_MLEADERSTYLE";
            style.leaderLineWeight = lineWeight;
            const bool written = writer.writeMLeaderStyle(&style);
            bool ended = false;
            const auto tags = numericWireProjection(output.str(), binary, ended);
            t.expect(written
                         && std::find(tags.begin(), tags.end(),
                             "92:" + std::to_string(lineWeight)) != tags.end(),
                     "MLEADERSTYLE writes each documented DXF lineweight value");
        }
    }

    for (const bool binary : {false, true}) {
        for (const std::int32_t invalid : {1, 4, 10, 212, -4, 65535}) {
            iface.style.leaderLineWeight = invalid;
            const std::string sentinel = "KEEP_MLEADERSTYLE_LINEWEIGHT_DESTINATION";
            { std::ofstream out(path, std::ios::binary); out << sentinel; }
            const bool written = iface.fileExport(
                path.string(), DRW::AC1027, binary, &iface.data, false);
            std::ifstream saved(path, std::ios::binary);
            const bool destinationPreserved =
                std::string(std::istreambuf_iterator<char>(saved), {})
                    == sentinel;
            t.expect(!written && destinationPreserved
                         && iface.style.leaderLineWeight == invalid,
                     "MLEADERSTYLE refuses invalid lineweight before publication");

            const std::int32_t corrected = invalid == -4 ? -3 : 50;
            iface.style.leaderLineWeight = corrected;
            const bool retried = iface.fileExport(
                path.string(), DRW::AC1027, binary, &iface.data, false);
            const auto tags = retried ? fileTags(path, binary)
                                      : std::vector<std::string>{};
            t.expect(retried && fieldValueIs(tags, 92, corrected),
                     "same-adapter MLEADERSTYLE lineweight retry emits exact group 92");
        }
    }
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

void testMLeaderWriterMinimumVersion(TestContext& t) {
    std::vector<std::string> asciiProjection;
    std::vector<std::string> emptyContentAsciiProjection;
    std::vector<std::string> emptyBranchesAsciiProjection;
    for (const bool binary : {false, true}) {
        std::ostringstream rejectedOutput;
        dxfRW rejectedWriter("");
        rejectedWriter.version = DRW::AC1018;
        rejectedWriter.binFile = binary;
        rejectedWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&rejectedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&rejectedOutput));
        DRW_MLeader leader;
        leader.handle = 0xA100u;
        t.expect(!rejectedWriter.writeMultiLeader(&leader)
                     && rejectedOutput.str().empty(),
                 "MULTILEADER refuses pre-AC1021 output before record publication");

        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1021;
        writer.binFile = binary;
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        const bool written = writer.writeMultiLeader(&leader)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        const auto hasTag = [&tags](const std::string& expected) {
            return std::find(tags.begin(), tags.end(), expected) != tags.end();
        };
        t.expect(written && ended && hasTag("0:MULTILEADER")
                     && hasTag("100:AcDbMLeader") && hasTag("0:WIRE_END"),
                 "AC1021 MULTILEADER keeps record identity and following-record framing");
        if (!binary)
            asciiProjection = tags;
        else
            t.expect(tags == asciiProjection,
                     "AC1021 MULTILEADER ASCII/binary fields agree");

        std::ostringstream emptyContentOutput;
        dxfRW emptyContentWriter("");
        emptyContentWriter.version = DRW::AC1021;
        emptyContentWriter.binFile = binary;
        emptyContentWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&emptyContentOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&emptyContentOutput));
        DRW_MLeader emptyContent;
        emptyContent.styleContentType = 0;
        const bool emptyContentWritten =
            emptyContentWriter.writeMultiLeader(&emptyContent)
            && emptyContentWriter.writer->writeString(0, "WIRE_END");
        bool emptyContentEnded = false;
        const auto emptyContentTags = numericWireProjection(
            emptyContentOutput.str(), binary, emptyContentEnded);
        const auto hasEmptyContentTag = [&emptyContentTags](
                const std::string& expected) {
            return std::find(emptyContentTags.begin(), emptyContentTags.end(),
                             expected) != emptyContentTags.end();
        };
        t.expect(emptyContentWritten && emptyContentEnded
                     && hasEmptyContentTag("172:0")
                     && !hasEmptyContentTag("300:CONTEXT_DATA{")
                     && hasEmptyContentTag("0:WIRE_END"),
                 "AC1021 MULTILEADER no-content state keeps framing without a context");
        if (!binary)
            emptyContentAsciiProjection = emptyContentTags;
        else
            t.expect(emptyContentTags == emptyContentAsciiProjection,
                     "AC1021 MULTILEADER no-content ASCII/binary fields agree");

        std::ostringstream emptyBranchesOutput;
        dxfRW emptyBranchesWriter("");
        emptyBranchesWriter.version = DRW::AC1021;
        emptyBranchesWriter.binFile = binary;
        emptyBranchesWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&emptyBranchesOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&emptyBranchesOutput));
        DRW_MLeader emptyBranches;
        emptyBranches.styleContentType = 0;
        emptyBranches.context.roots.emplace_back();
        const bool emptyBranchesWritten =
            emptyBranchesWriter.writeMultiLeader(&emptyBranches)
            && emptyBranchesWriter.writer->writeString(0, "WIRE_END");
        bool emptyBranchesEnded = false;
        const auto emptyBranchesTags = numericWireProjection(
            emptyBranchesOutput.str(), binary, emptyBranchesEnded);
        t.expect(emptyBranchesWritten && emptyBranchesEnded
                     && std::find(emptyBranchesTags.begin(),
                                  emptyBranchesTags.end(),
                                  "290:0") != emptyBranchesTags.end()
                     && std::find(emptyBranchesTags.begin(),
                                  emptyBranchesTags.end(),
                                  "296:0") != emptyBranchesTags.end()
                     && std::find(emptyBranchesTags.begin(),
                                  emptyBranchesTags.end(),
                                  "302:LEADER{") != emptyBranchesTags.end()
                     && std::find(emptyBranchesTags.begin(),
                                  emptyBranchesTags.end(),
                                  "0:WIRE_END") != emptyBranchesTags.end(),
                 "MLEADER emits an empty 00 content-flag profile inside a context");
        if (!binary)
            emptyBranchesAsciiProjection = emptyBranchesTags;
        else
            t.expect(emptyBranchesTags == emptyBranchesAsciiProjection,
                     "MLEADER empty 00 context flags agree in ASCII and binary");

        for (const std::uint16_t unsupportedContentType : {
                 std::uint16_t{3}, std::uint16_t{4}}) {
            std::ostringstream unsupportedOutput;
            dxfRW unsupportedWriter("");
            unsupportedWriter.version = DRW::AC1021;
            unsupportedWriter.binFile = binary;
            unsupportedWriter.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&unsupportedOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&unsupportedOutput));
            DRW_MLeader unsupported;
            unsupported.styleContentType = unsupportedContentType;
            const bool unsupportedWritten =
                unsupportedWriter.writeMultiLeader(&unsupported);
            const std::string message = unsupportedContentType == 3u
                ? "MULTILEADER TOLERANCE content refuses before publication"
                : "unknown MULTILEADER content type refuses before publication";
            t.expect(!unsupportedWritten && unsupportedOutput.str().empty(),
                     message.c_str());
        }
    }
}

void testSunDxfCmcProjectionGuard(TestContext& t) {
    struct ValidColor {
        std::uint32_t scalar;
        bool hasSourceMethod;
        std::uint8_t method;
    };
    const std::array<ValidColor, 5> validColors{{
        {7u, false, 0u},
        {256u, true, dwgColor::BYLAYER},
        {0u, true, dwgColor::BYBLOCK},
        {42u, true, dwgColor::ACI},
        {7u, true, dwgColor::FOREGROUND}
    }};
    const auto configureWriter = [](dxfRW& writer, bool binary,
                                    std::ostringstream& output) {
        writer.version = DRW::AC1032;
        writer.binFile = binary;
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
    };
    for (const bool binary : {false, true}) {
        for (const ValidColor& item : validColors) {
            std::ostringstream output;
            dxfRW writer("");
            configureWriter(writer, binary, output);
            DRW_Sun sun;
            sun.m_color = item.scalar;
            if (item.hasSourceMethod) {
                sun.m_colorCmc.present = true;
                sun.m_colorCmc.method = item.method;
            }
            const bool wrote = writer.writeSun(&sun)
                && writer.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(output.str(), binary,
                                                      ended);
            const std::string expected = "63:" + std::to_string(item.scalar);
            t.expect(wrote && ended
                         && std::find(tags.begin(), tags.end(), expected)
                             != tags.end()
                         && std::any_of(tags.begin(), tags.end(),
                             [](const std::string& tag) {
                                 return tag.compare(0, 2, "5:") == 0
                                     && tag != "5:0";
                             })
                         && std::find(tags.begin(), tags.end(), "330:C")
                             != tags.end()
                         && std::none_of(tags.begin(), tags.end(),
                             [](const std::string& tag) {
                                 return tag.rfind("421:", 0) == 0
                                     || tag.rfind("420:", 0) == 0
                                     || tag.rfind("430:", 0) == 0;
                             }),
                     "SUN allocates identity/owner and emits faithful group 63 only");
        }

        std::ostringstream remappedOutput;
        dxfRW remappedWriter("");
        configureWriter(remappedWriter, binary, remappedOutput);
        remappedWriter.setHandleRemap(
            {{0xA500u, 0xB500u}, {0xA501u, 0xB501u}});
        DRW_Sun remappedSun;
        remappedSun.handle = 0xA500u;
        remappedSun.parentHandle = 0xA501u;
        remappedSun.m_color = 42u;
        bool remappedEnded = false;
        const bool remappedWrote = remappedWriter.writeSun(&remappedSun)
            && remappedWriter.writer->writeString(0, "WIRE_END");
        const auto remappedTags = numericWireProjection(
            remappedOutput.str(), binary, remappedEnded);
        t.expect(remappedWrote && remappedEnded
                     && std::find(remappedTags.begin(), remappedTags.end(),
                                  "0:SUN") != remappedTags.end()
                     && std::find(remappedTags.begin(), remappedTags.end(),
                                  "5:B500") != remappedTags.end()
                     && std::find(remappedTags.begin(), remappedTags.end(),
                                  "330:B501") != remappedTags.end()
                     && std::find(remappedTags.begin(), remappedTags.end(),
                                  "100:AcDbSun") != remappedTags.end()
                     && std::find(remappedTags.begin(), remappedTags.end(),
                                  "63:42") != remappedTags.end(),
                 binary
                     ? "SUN binary output binds remapped identity and owner"
                     : "SUN ASCII output binds remapped identity and owner");

        const auto refuses = [&](const char* label, DRW_Sun sun) {
            std::ostringstream output;
            dxfRW writer("");
            configureWriter(writer, binary, output);
            const std::string initial = output.str();
            t.expect(!writer.writeSun(&sun) && output.str() == initial,
                     label);
        };
        DRW_Sun rgb;
        rgb.m_color = 256u;
        rgb.m_color24 = 0x123456;
        rgb.m_colorCmc.present = true;
        rgb.m_colorCmc.method = dwgColor::RGB;
        refuses("CMC RGB without a documented SUN DXF group", rgb);

        DRW_Sun named;
        named.m_color = 7u;
        named.m_colorCmc.present = true;
        named.m_colorCmc.method = dwgColor::ACI;
        named.m_colorCmc.flags = 1u;
        named.m_colorCmc.colorName = "source-color-name";
        named.m_colorName = "source-color-name";
        refuses("CMC optional color name", named);

        DRW_Sun flaggedEmpty;
        flaggedEmpty.m_color = 7u;
        flaggedEmpty.m_colorCmc.present = true;
        flaggedEmpty.m_colorCmc.method = dwgColor::ACI;
        flaggedEmpty.m_colorCmc.flags = 1u;
        refuses("flagged-empty CMC name", flaggedEmpty);

        DRW_Sun invalidIndex;
        invalidIndex.m_color = 7u;
        invalidIndex.m_colorCmc.present = true;
        invalidIndex.m_colorCmc.method = dwgColor::ACI;
        invalidIndex.m_colorCmc.rawIndex = 1u;
        refuses("nonzero reserved CMC index", invalidIndex);

        DRW_Sun unknownFlags;
        unknownFlags.m_color = 7u;
        unknownFlags.m_colorCmc.present = true;
        unknownFlags.m_colorCmc.method = dwgColor::ACI;
        unknownFlags.m_colorCmc.flags = 0x80u;
        refuses("unknown CMC flags", unknownFlags);

        DRW_Sun unsupportedMethod;
        unsupportedMethod.m_color = 7u;
        unsupportedMethod.m_colorCmc.present = true;
        unsupportedMethod.m_colorCmc.method = 0xC4u;
        refuses("unsupported CMC method", unsupportedMethod);

        DRW_Sun nonstandardTruecolor;
        nonstandardTruecolor.m_color = 256u;
        nonstandardTruecolor.m_color24 = 0x123456;
        refuses("nonstandard group 421 truecolor extension",
                nonstandardTruecolor);

        DRW_Sun unownedName;
        unownedName.m_color = 7u;
        unownedName.m_colorName = "unmapped-name";
        refuses("unmapped name projection", unownedName);

        std::ostringstream rollbackOutput;
        rollbackOutput << "existing-output";
        dxfRW rollbackWriter("");
        configureWriter(rollbackWriter, binary, rollbackOutput);
        DRW_Sun invalidXdata;
        invalidXdata.handle = 0xA510u;
        invalidXdata.parentHandle = 0xA511u;
        invalidXdata.m_color = 7u;
        const bool addedInvalidXdata = invalidXdata.addExtData(
            std::make_unique<DRW_Variant>(999, std::int32_t{1}));
        const std::string beforeFailure = rollbackOutput.str();
        const bool refusedAndRolledBack = addedInvalidXdata
            && !rollbackWriter.writeSun(&invalidXdata)
            && rollbackOutput.str() == beforeFailure;

        std::ostringstream retryOutput;
        dxfRW retryWriter("");
        configureWriter(retryWriter, binary, retryOutput);
        DRW_Sun corrected;
        corrected.handle = 0xA510u;
        corrected.parentHandle = 0xA511u;
        corrected.m_color = 7u;
        bool retryEnded = false;
        const bool correctedRetry = retryWriter.writeSun(&corrected)
            && retryWriter.writer->writeString(0, "WIRE_END");
        const auto retryTags = numericWireProjection(
            retryOutput.str(), binary, retryEnded);
        t.expect(refusedAndRolledBack && correctedRetry && retryEnded
                     && std::find(retryTags.begin(), retryTags.end(),
                                  "5:A510") != retryTags.end()
                     && std::find(retryTags.begin(), retryTags.end(),
                                  "330:A511") != retryTags.end(),
                 binary
                     ? "SUN binary failure rolls back bytes and corrected output succeeds"
                     : "SUN ASCII failure rolls back bytes and corrected output succeeds");
    }
}

void testSectionSettingsDxfCmcProjectionGuard(TestContext& t) {
    const auto configureWriter = [](dxfRW& writer, bool binary,
                                    std::ostringstream& output) {
        writer.version = DRW::AC1032;
        writer.binFile = binary;
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
    };
    const auto makeSection = [] {
        DRW_Section section;
        section.handle = 0x204u;
        section.m_kind = DRW_Section::Settings;
        DRW_SectionTypeSettings type;
        DRW_SectionGeometrySettings geometry;
        geometry.m_color = 42;
        geometry.m_colorMethod = dwgColor::ACI;
        type.m_geometry.push_back(geometry);
        section.m_types.push_back(type);
        return section;
    };
    for (const bool binary : {false, true}) {
        {
            std::ostringstream output;
            dxfRW writer("");
            configureWriter(writer, binary, output);
            DRW_Section section = makeSection();
            const bool wrote = writer.writeSection(&section, "SECTIONSETTINGS")
                && writer.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(output.str(), binary,
                                                      ended);
            t.expect(wrote && ended
                         && std::find(tags.begin(), tags.end(), "63:42")
                             != tags.end()
                         && std::none_of(tags.begin(), tags.end(),
                             [](const std::string& tag) {
                                 return tag.rfind("62:", 0) == 0
                                     || tag.rfind("420:", 0) == 0;
                             }),
                     "SECTION_SETTINGS emits documented group-63 ACI color");
        }

        const auto refuses = [&](const char* label,
                                 const std::function<void(
                                     DRW_SectionGeometrySettings&)>& mutate) {
            std::ostringstream output;
            dxfRW writer("");
            configureWriter(writer, binary, output);
            DRW_Section section = makeSection();
            DRW_SectionGeometrySettings& geometry =
                section.m_types.front().m_geometry.front();
            mutate(geometry);
            t.expect(!writer.writeSection(&section, "SECTIONSETTINGS")
                         && output.str().empty(),
                     label);
        };
        refuses("SECTION_SETTINGS refuses CMC names without documented DXF mapping",
                [](DRW_SectionGeometrySettings& geometry) {
                    geometry.m_colorName = "source-color";
                    geometry.m_colorBookName = "palette";
                    geometry.m_colorFlags = 3u;
                });
        refuses("SECTION_SETTINGS refuses RGB without documented class-specific DXF mapping",
                [](DRW_SectionGeometrySettings& geometry) {
                    geometry.m_color = 256;
                    geometry.m_rgbColor = 0x123456;
                    geometry.m_hasRgbColor = true;
                    geometry.m_colorMethod = dwgColor::RGB;
                });
        refuses("SECTION_SETTINGS refuses flagged-empty CMC names",
                [](DRW_SectionGeometrySettings& geometry) {
                    geometry.m_colorFlags = 1u;
                });
        refuses("SECTION_SETTINGS refuses nonzero reserved CMC index",
                [](DRW_SectionGeometrySettings& geometry) {
                    geometry.m_colorRawIndex = 1u;
                });
        refuses("SECTION_SETTINGS refuses unsupported CMC methods",
                [](DRW_SectionGeometrySettings& geometry) {
                    geometry.m_colorMethod = 0xC5u;
                });
        refuses("SECTION_SETTINGS refuses method/scalar disagreement",
                [](DRW_SectionGeometrySettings& geometry) {
                    geometry.m_colorMethod = dwgColor::BYBLOCK;
                });
    }
}

void testMLeaderDxfCmcColorLossGuard(TestContext& t) {
    using ColorMutation = std::function<void(DRW_MLeader&, int, bool)>;
    const auto setMetadata = [](std::int32_t& rgb, UTF8STRING& name,
                                UTF8STRING& bookName, int kind,
                                bool enabled) {
        rgb = -1;
        name.clear();
        bookName.clear();
        if (!enabled)
            return;
        if (kind == 0)
            rgb = 0;  // Black is a valid RGB payload, not an absent sentinel.
        else if (kind == 1)
            name = "DWG_COLOR_NAME";
        else
            bookName = "DWG_COLOR_BOOK";
    };
    const std::vector<std::pair<const char*, ColorMutation>> colors = {
        {"entity leader", [setMetadata](DRW_MLeader& entity, int kind,
                                         bool enabled) {
             setMetadata(entity.leaderColorRgb, entity.leaderColorName,
                         entity.leaderColorBookName, kind, enabled);
         }},
        {"entity style text", [setMetadata](DRW_MLeader& entity, int kind,
                                             bool enabled) {
             setMetadata(entity.styleTextColorRgb, entity.styleTextColorName,
                         entity.styleTextColorBookName, kind, enabled);
         }},
        {"entity style block", [setMetadata](DRW_MLeader& entity, int kind,
                                              bool enabled) {
             setMetadata(entity.styleBlockColorRgb,
                         entity.styleBlockColorName,
                         entity.styleBlockColorBookName, kind, enabled);
         }},
        {"context text", [setMetadata](DRW_MLeader& entity, int kind,
                                       bool enabled) {
             entity.context.hasTextContents = true;
             entity.context.hasContentsBlock = false;
             setMetadata(entity.context.textColorRgb,
                         entity.context.textColorName,
                         entity.context.textColorBookName, kind, enabled);
         }},
        {"context background", [setMetadata](DRW_MLeader& entity, int kind,
                                             bool enabled) {
             entity.context.hasTextContents = true;
             entity.context.hasContentsBlock = false;
             setMetadata(entity.context.bgFillColorRgb,
                         entity.context.bgFillColorName,
                         entity.context.bgFillColorBookName, kind, enabled);
         }},
        {"context block", [setMetadata](DRW_MLeader& entity, int kind,
                                         bool enabled) {
             entity.context.hasTextContents = false;
             entity.context.hasContentsBlock = true;
             setMetadata(entity.context.blockColorRgb,
                         entity.context.blockColorName,
                         entity.context.blockColorBookName, kind, enabled);
         }},
        {"leader line", [setMetadata](DRW_MLeader& entity, int kind,
                                       bool enabled) {
             if (entity.context.roots.empty())
                 entity.context.roots.emplace_back();
             auto& lines = entity.context.roots.front().leaderLines;
             if (lines.empty())
                 lines.emplace_back();
             setMetadata(lines.front().colorRgb, lines.front().colorName,
                         lines.front().colorBookName, kind, enabled);
         }}
    };
    const std::vector<std::pair<const char*, std::function<void(DRW_MLeader&)>>>
        unrepresentableMethods = {
            {"entity leader", [](DRW_MLeader& entity) {
                 entity.leaderColor = 7;
                 entity.leaderColorDwgMethod = 0xC5u;
                 entity.leaderColorDwgMetadataPresent = true;
             }},
            {"entity style text", [](DRW_MLeader& entity) {
                 entity.styleTextColor = 7;
                 entity.styleTextColorDwgMethod = 0xC5u;
                 entity.styleTextColorDwgMetadataPresent = true;
             }},
            {"entity style block", [](DRW_MLeader& entity) {
                 entity.styleBlockColor = 7;
                 entity.styleBlockColorDwgMethod = 0xC5u;
                 entity.styleBlockColorDwgMetadataPresent = true;
             }},
            {"context text", [](DRW_MLeader& entity) {
                 entity.context.hasTextContents = true;
                 entity.context.textColor = 7;
                 entity.context.textColorDwgMethod = 0xC5u;
                 entity.context.textColorDwgMetadataPresent = true;
             }},
            {"context background", [](DRW_MLeader& entity) {
                 entity.context.hasTextContents = true;
                 entity.context.bgFillColor = 7;
                 entity.context.bgFillColorDwgMethod = 0xC5u;
                 entity.context.bgFillColorDwgMetadataPresent = true;
             }},
            {"context block", [](DRW_MLeader& entity) {
                 entity.context.hasTextContents = false;
                 entity.context.hasContentsBlock = true;
                 entity.context.blockColor = 7;
                 entity.context.blockColorDwgMethod = 0xC5u;
                 entity.context.blockColorDwgMetadataPresent = true;
             }},
            {"leader line", [](DRW_MLeader& entity) {
                 entity.context.roots.emplace_back();
                 entity.context.roots.back().leaderLines.emplace_back();
                 DRW_MLeaderLeaderLine& line =
                     entity.context.roots.back().leaderLines.back();
                 line.color = 7;
                 line.colorDwgMethod = 0xC5u;
                 line.colorDwgMetadataPresent = true;
             }}
        };
    for (const bool binary : {false, true}) {
        for (const auto& color : colors) {
            for (int metadataKind = 0; metadataKind < 3; ++metadataKind) {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                writer.writer = binary
                    ? std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterBinary>(&output))
                    : std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterAscii>(&output));
                const std::string initialOutput = output.str();
                DRW_MLeader entity;
                entity.handle = 0xA100u;
                color.second(entity, metadataKind, true);
                t.expect(!writer.writeMultiLeader(&entity)
                             && output.str() == initialOutput,
                         "MLEADER refuses unrepresented DWG CMC metadata before output");
            }
        }

        std::ostringstream scalarOutput;
        dxfRW scalarWriter("");
        scalarWriter.version = DRW::AC1032;
        scalarWriter.binFile = binary;
        scalarWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&scalarOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&scalarOutput));
        DRW_MLeader scalar;
        scalar.leaderColor = 7;
        scalar.styleTextColor = 256;
        scalar.styleBlockColor = 3;
        scalar.context.hasTextContents = true;
        scalar.context.textColor = 5;
        scalar.context.bgFillColor = 0;
        DRW_MLeaderRoot scalarRoot;
        DRW_MLeaderLeaderLine scalarLine;
        scalarLine.color = 2;
        scalarRoot.leaderLines.push_back(scalarLine);
        scalar.context.roots.push_back(scalarRoot);
        const bool scalarWritten = scalarWriter.writeMultiLeader(&scalar)
            && scalarWriter.writer->writeString(0, "WIRE_END");
        bool scalarEnded = false;
        const auto scalarTags = numericWireProjection(scalarOutput.str(),
                                                       binary, scalarEnded);
        const auto hasScalarTag = [&scalarTags](const char* expected) {
            return std::find(scalarTags.begin(), scalarTags.end(), expected)
                != scalarTags.end();
        };
        t.expect(scalarWritten && scalarEnded
                     && hasScalarTag("91:7") && hasScalarTag("92:256")
                     && hasScalarTag("93:3") && hasScalarTag("90:5")
                     && hasScalarTag("91:0") && hasScalarTag("92:2"),
                 "MLEADER scalar ACI/ByLayer/ByBlock colors retain documented groups");
        t.expect(std::none_of(scalarTags.begin(), scalarTags.end(),
                              [](const std::string& tag) {
                                  return tag.rfind("420:", 0) == 0
                                      || tag.rfind("421:", 0) == 0
                                      || tag.rfind("430:", 0) == 0
                                      || tag.rfind("431:", 0) == 0;
                              }),
                 "MLEADER does not invent generic truecolor/name extensions for class fields");

        for (const auto& method : unrepresentableMethods) {
            std::ostringstream methodOutput;
            dxfRW methodWriter("");
            methodWriter.version = DRW::AC1032;
            methodWriter.binFile = binary;
            methodWriter.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&methodOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&methodOutput));
            DRW_MLeader methodEntity = scalar;
            methodEntity.handle = 0xA101u;
            method.second(methodEntity);
            const std::string initialMethodOutput = methodOutput.str();
            t.expect(!methodWriter.writeMultiLeader(&methodEntity)
                         && methodOutput.str() == initialMethodOutput,
                     "MLEADER refuses unsupported source CMC method before DXF output");
        }

        std::ostringstream flaggedEmptyOutput;
        dxfRW flaggedEmptyWriter("");
        flaggedEmptyWriter.version = DRW::AC1032;
        flaggedEmptyWriter.binFile = binary;
        flaggedEmptyWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&flaggedEmptyOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&flaggedEmptyOutput));
        DRW_MLeader flaggedEmpty = scalar;
        flaggedEmpty.handle = 0xA102u;
        flaggedEmpty.context.roots.front().leaderLines.front()
            .colorDwgMethod = 0xC3u;
        flaggedEmpty.context.roots.front().leaderLines.front()
            .colorDwgFlags = 0x01u;
        flaggedEmpty.context.roots.front().leaderLines.front()
            .colorDwgMetadataPresent = true;
        const std::string initialFlaggedEmptyOutput = flaggedEmptyOutput.str();
        t.expect(!flaggedEmptyWriter.writeMultiLeader(&flaggedEmpty)
                     && flaggedEmptyOutput.str() == initialFlaggedEmptyOutput,
                 "MLEADER refuses source-flagged empty CMC name before DXF output");
    }
}

void testMLeaderStyleDxfCmcColorLossGuard(TestContext& t) {
    using ColorMutation = std::function<void(DRW_MLeaderStyle&, int, bool)>;
    const auto setMetadata = [](std::int32_t& rgb, UTF8STRING& name,
                                UTF8STRING& bookName, int kind,
                                bool enabled) {
        rgb = -1;
        name.clear();
        bookName.clear();
        if (!enabled)
            return;
        if (kind == 0)
            rgb = 0;
        else if (kind == 1)
            name = "DWG_COLOR_NAME";
        else
            bookName = "DWG_COLOR_BOOK";
    };
    const std::vector<ColorMutation> colors = {
        [setMetadata](DRW_MLeaderStyle& style, int kind, bool enabled) {
            setMetadata(style.leaderColorRgb, style.leaderColorName,
                        style.leaderColorBookName, kind, enabled);
        },
        [setMetadata](DRW_MLeaderStyle& style, int kind, bool enabled) {
            setMetadata(style.textColorRgb, style.textColorName,
                        style.textColorBookName, kind, enabled);
        },
        [setMetadata](DRW_MLeaderStyle& style, int kind, bool enabled) {
            setMetadata(style.blockColorRgb, style.blockColorName,
                        style.blockColorBookName, kind, enabled);
        }
    };
    for (const bool binary : {false, true}) {
        for (const ColorMutation& color : colors) {
            for (int metadataKind = 0; metadataKind < 3; ++metadataKind) {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                writer.writer = binary
                    ? std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterBinary>(&output))
                    : std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterAscii>(&output));
                const std::string initialOutput = output.str();
                DRW_MLeaderStyle style;
                style.handle = 0xA200u;
                style.name = "CMC_GUARD";
                color(style, metadataKind, true);
                t.expect(!writer.writeMLeaderStyle(&style)
                             && output.str() == initialOutput,
                         "MLEADERSTYLE refuses unrepresented DWG CMC metadata before output");
            }
        }

        struct CmcRefs {
            int* scalar;
            std::uint8_t* method;
            std::uint8_t* flags;
            std::uint16_t* reservedIndex;
            bool* metadataPresent;
        };
        const auto cmcRefs = [](DRW_MLeaderStyle& style) {
            return std::array<CmcRefs, 3>{{
                {&style.leaderColor, &style.leaderColorDwgMethod,
                 &style.leaderColorDwgFlags, &style.leaderColorDwgIndex,
                 &style.leaderColorDwgMetadataPresent},
                {&style.textColor, &style.textColorDwgMethod,
                 &style.textColorDwgFlags, &style.textColorDwgIndex,
                 &style.textColorDwgMetadataPresent},
                {&style.blockColor, &style.blockColorDwgMethod,
                 &style.blockColorDwgFlags, &style.blockColorDwgIndex,
                 &style.blockColorDwgMetadataPresent}
            }};
        };
        for (unsigned field = 0; field < 3u; ++field) {
            for (unsigned invalidKind = 0; invalidKind < 6u; ++invalidKind) {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                writer.writer = binary
                    ? std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterBinary>(&output))
                    : std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterAscii>(&output));
                const std::string initialOutput = output.str();
                DRW_MLeaderStyle style;
                style.handle = 0xA210u + field * 8u + invalidKind;
                style.name = "CMC_METHOD_GUARD";
                CmcRefs color = cmcRefs(style)[field];
                *color.metadataPresent = true;
                switch (invalidKind) {
                case 0: // Unsupported source method, projected ACI fallback.
                    *color.scalar = 7;
                    *color.method = 0xC5u;
                    break;
                case 1: // Flagged empty name has no DXF scalar projection.
                    *color.scalar = 7;
                    *color.method = 0xC3u;
                    *color.flags = 0x01u;
                    break;
                case 2:
                    *color.scalar = 7;
                    *color.method = 0xC3u;
                    *color.reservedIndex = 1u;
                    break;
                case 3:
                    *color.scalar = 256;
                    *color.method = 0xC3u;
                    break;
                case 4:
                    *color.scalar = 7;
                    *color.method = 0u;
                    break;
                case 5:
                    *color.scalar = 7;
                    *color.method = 0xC3u;
                    *color.flags = 0x80u;
                    break;
                }
                t.expect(!writer.writeMLeaderStyle(&style)
                             && output.str() == initialOutput,
                         "MLEADERSTYLE DXF refuses unsupported or malformed source CMC before output");
            }
        }

        std::ostringstream scalarOutput;
        dxfRW scalarWriter("");
        scalarWriter.version = DRW::AC1032;
        scalarWriter.binFile = binary;
        scalarWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&scalarOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&scalarOutput));
        DRW_MLeaderStyle scalar;
        scalar.handle = 0xA201u;
        scalar.name = "SCALAR_ONLY";
        scalar.leaderColor = 7;
        scalar.textColor = 256;
        scalar.blockColor = 0;
        scalar.leaderColorDwgMethod = 0xC3u;
        scalar.textColorDwgMethod = 0xC0u;
        scalar.blockColorDwgMethod = 0xC1u;
        scalar.leaderColorDwgMetadataPresent = true;
        scalar.textColorDwgMetadataPresent = true;
        scalar.blockColorDwgMetadataPresent = true;
        const bool scalarWritten = scalarWriter.writeMLeaderStyle(&scalar)
            && scalarWriter.writer->writeString(0, "WIRE_END");
        bool scalarEnded = false;
        const auto scalarTags = numericWireProjection(scalarOutput.str(),
                                                       binary, scalarEnded);
        const auto hasScalarTag = [&scalarTags](const char* expected) {
            return std::find(scalarTags.begin(), scalarTags.end(), expected)
                != scalarTags.end();
        };
        t.expect(scalarWritten && scalarEnded
                     && hasScalarTag("91:-1023410169")
                     && hasScalarTag("93:-1073741824")
                     && hasScalarTag("94:-1056964608"),
                 "MLEADERSTYLE packed C3/C0/C1 colors retain documented raw group values");
    }
}
}
