#line 12498 "tests/wave1_tests.cpp"
namespace {
void testMLeaderWriterReferenceHandleRemapping(TestContext& t) {
    const auto writeControl = [](const DRW_MLeader& source, bool binary,
                                 const std::map<std::uint32_t, std::uint32_t>& remap,
                                 std::vector<std::string>& tags,
                                 bool& ended, std::string& wire) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1021;
        writer.binFile = binary;
        writer.setHandleRemap(remap);
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        DRW_MLeader entity(source);
        const bool written = writer.writeMultiLeader(&entity)
            && writer.writer->writeString(0, "WIRE_END");
        wire = output.str();
        if (written)
            tags = numericWireProjection(wire, binary, ended);
        else {
            tags.clear();
            ended = false;
        }
        return written;
    };

    const std::map<std::uint32_t, std::uint32_t> textRemap{
        {0xA100u, 0xB100u}, {0xA101u, 0xB101u}, {0xA102u, 0xB102u},
        {0xA103u, 0xB103u}, {0xA104u, 0xB104u}, {0xA105u, 0xB105u},
        {0xA106u, 0xB106u}, {0xA107u, 0xB107u}, {0xA108u, 0xB108u}};
    DRW_MLeader text;
    text.handle = 0xA100u;
    text.parentHandle = 0xA101u;
    text.styleHandle.ref = 0xA102u;
    text.leaderLineTypeHandle.ref = 0xA103u;
    text.arrowHeadHandle.ref = 0xA104u;
    text.styleTextStyleHandle.ref = 0xA105u;
    text.styleBlockHandle.ref = 0xA106u;
    text.context.hasTextContents = true;
    text.context.contentBasePoint = DRW_Coord{7.25, -8.5, 9.75};
    text.context.textStyleHandle.ref = 0xA107u;
    DRW_MLeaderRoot textRoot;
    textRoot.connectionPoint = DRW_Coord{-11.25, 12.5, -13.75};
    textRoot.direction = DRW_Coord{0.25, -0.5, 0.75};
    textRoot.breaks.emplace_back(DRW_Coord{14.25, -15.5, 16.75},
                                 DRW_Coord{-17.25, 18.5, -19.75});
    DRW_MLeaderLeaderLine textLine;
    textLine.points.emplace_back(DRW_Coord{101.25, -202.5, 303.75});
    textLine.breaks.emplace_back(DRW_Coord{-404.25, 505.5, -606.75},
                                 DRW_Coord{707.25, -808.5, 909.75});
    textLine.lineTypeHandle.ref = 0xA108u;
    textLine.arrowHandle.ref = 0xA104u;
    textRoot.leaderLines.push_back(textLine);
    text.context.roots.push_back(textRoot);

    const auto hasCoord = [](const std::vector<std::string>& tags, int xCode,
                             const DRW_Coord& coord) {
        std::vector<std::string> expected;
        const auto add = [&expected](int code, double value) {
            std::ostringstream tag;
            tag << code << ':' << std::hexfloat << value;
            expected.push_back(tag.str());
        };
        add(xCode, coord.x);
        add(xCode + 10, coord.y);
        add(xCode + 20, coord.z);
        return std::search(tags.begin(), tags.end(), expected.begin(),
                           expected.end()) != tags.end();
    };
    const auto hasDouble = [](const std::vector<std::string>& tags, int code,
                              double value) {
        std::ostringstream expected;
        expected << code << ':' << std::hexfloat << value;
        return std::find(tags.begin(), tags.end(), expected.str())
            != tags.end();
    };

    const std::vector<std::string> expectedTextReferences{
        "340:B102", "341:B103", "342:B104",
        "343:B105", "344:B106", "340:B107", "340:B108"};
    std::vector<std::string> asciiProjection;
    for (const bool binary : {false, true}) {
        std::vector<std::string> tags;
        bool ended = false;
        std::string wire;
        const bool written = writeControl(text, binary, textRemap,
                                          tags, ended, wire);
        t.expect(written && ended,
                 "MLEADER text-reference remap keeps following-record framing");
        for (const std::string& expected : expectedTextReferences)
        {
            const std::string message =
                "MLEADER remapped text reference missing " + expected;
            t.expect(std::find(tags.begin(), tags.end(), expected) != tags.end(),
                     message.c_str());
        }
        if (!binary)
            asciiProjection = tags;
        else
            t.expect(tags == asciiProjection,
                     "MLEADER text-reference ASCII/binary output agrees");
        t.expect(std::count(tags.begin(), tags.end(), "172:2") == 1
                     && std::count(tags.begin(), tags.end(), "172:0") == 1
                     && std::find(tags.begin(), tags.end(), "290:1")
                            != tags.end()
                     && std::find(tags.begin(), tags.end(), "296:0")
                            != tags.end(),
                 "MLEADER MTEXT content type and context flags remain distinct");
        t.expect(hasCoord(tags, 10, text.context.contentBasePoint)
                     && hasCoord(tags, 10,
                                 text.context.roots.front().connectionPoint)
                     && hasCoord(tags, 11,
                                 text.context.roots.front().direction)
                     && hasCoord(tags, 12,
                         text.context.roots.front().breaks.front().first)
                     && hasCoord(tags, 13,
                         text.context.roots.front().breaks.front().second)
                     && hasCoord(tags, 10,
                         text.context.roots.front().leaderLines.front()
                             .points.front())
                     && hasCoord(tags, 11,
                         text.context.roots.front().leaderLines.front()
                             .breaks.front().first)
                     && hasCoord(tags, 12,
                         text.context.roots.front().leaderLines.front()
                             .breaks.front().second),
                 "MLEADER WCS leader and break coordinates are serialized unchanged");
    }

    const std::map<std::uint32_t, std::uint32_t> blockRemap{
        {0xA200u, 0xB200u}, {0xA201u, 0xB201u}, {0xA202u, 0xB202u},
        {0xA203u, 0xB203u}, {0xA204u, 0xB204u}, {0xA205u, 0xB205u}};
    DRW_MLeader block;
    block.handle = 0xA200u;
    block.parentHandle = 0xA201u;
    block.styleContentType = 1;
    block.styleBlockHandle.ref = 0xA202u;
    block.context.hasContentsBlock = true;
    block.context.blockTableRecordHandle.ref = 0xA203u;
    block.context.blockNormal = DRW_Coord{0.0, 0.0, 1.0};
    block.context.blockLocation = DRW_Coord{21.25, -22.5, 23.75};
    block.context.blockScale = DRW_Coord{2.0, 3.0, 4.0};
    block.context.blockRotation = 0.5;
    block.context.basePoint = DRW_Coord{-31.25, 32.5, -33.75};
    block.context.baseDirection = DRW_Coord{0.25, 0.5, -0.75};
    block.context.baseVertical = DRW_Coord{-0.125, 0.25, 1.0};
    for (std::size_t i = 0; i < block.context.blockTransform.size(); ++i)
        block.context.blockTransform[i] = static_cast<double>(i + 1u);
    DRW_MLeaderRoot blockRoot;
    DRW_MLeaderLeaderLine blockLine;
    blockLine.arrowHandle.ref = 0xA204u;
    blockRoot.leaderLines.push_back(blockLine);
    block.context.roots.push_back(blockRoot);
    DRW_MLeader::ArrowHeadEntry arrowEntry;
    arrowEntry.handle.ref = 0xA205u;
    arrowEntry.dxfIndex = 0;
    arrowEntry.hasDxfIndex = true;
    block.arrowHeads.push_back(arrowEntry);
    DRW_MLeader::BlockLabelEntry labelEntry;
    labelEntry.attDefHandle.ref = 0xA204u;
    labelEntry.labelText = "ATTR";
    block.blockLabels.push_back(labelEntry);

    for (const bool binary : {false, true}) {
        std::vector<std::string> tags;
        bool ended = false;
        std::string wire;
        const bool written = writeControl(block, binary, blockRemap,
                                          tags, ended, wire);
        t.expect(written && ended,
                 "MLEADER block-reference remap keeps following-record framing");
        t.expect(std::count(tags.begin(), tags.end(), "172:1") == 1
                     && std::find(tags.begin(), tags.end(), "290:0")
                            != tags.end()
                     && std::find(tags.begin(), tags.end(), "296:1")
                            != tags.end(),
                 "MLEADER BLOCK content type and context flags remain distinct");
        std::vector<std::string> expectedBlockTransform;
        for (const double value : block.context.blockTransform) {
            std::ostringstream tag;
            tag << "47:" << std::hexfloat << value;
            expectedBlockTransform.push_back(tag.str());
        }
        t.expect(hasCoord(tags, 14, block.context.blockNormal)
                     && hasCoord(tags, 15, block.context.blockLocation)
                     && hasCoord(tags, 16, block.context.blockScale)
                     && hasDouble(tags, 46, block.context.blockRotation)
                     && hasCoord(tags, 110, block.context.basePoint)
                     && hasCoord(tags, 111, block.context.baseDirection)
                     && hasCoord(tags, 112, block.context.baseVertical)
                     && std::search(tags.begin(), tags.end(),
                                    expectedBlockTransform.begin(),
                                    expectedBlockTransform.end())
                            != tags.end(),
                 "MLEADER block transform, content frame, and placement stay distinct");
        for (const std::string& expected : {"344:B202", "341:B203",
                                            "341:B204", "345:B205",
                                            "330:B204"}) {
            const std::string message =
                std::string("MLEADER remapped block reference missing ") + expected;
            t.expect(std::find(tags.begin(), tags.end(), expected) != tags.end(),
                     message.c_str());
        }
    }

    const std::vector<std::string> expectedResolverTextReferences{
        "340:D102", "341:D103", "342:D104", "343:D105",
        "344:D106", "340:D107", "340:D108", "341:D104"};
    std::vector<std::string> asciiResolverProjection;
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1021;
        writer.binFile = binary;
        writer.setHandleRemap(textRemap);
        std::map<std::uint32_t, std::size_t> resolverCalls;
        writer.setReferenceResolver([&resolverCalls](std::uint32_t source) {
            ++resolverCalls[source];
            return source + 0x3000u;
        });
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        DRW_MLeader entity(text);
        const bool written = writer.writeMultiLeader(&entity)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(
            output.str(), binary, ended,
            DxfClassifierProfile::StandaloneSafe);
        const bool callsOnce = resolverCalls.size() == 7u
            && std::all_of(resolverCalls.begin(), resolverCalls.end(),
                [](const auto& call) { return call.second == 1u; });
        t.expect(written && ended && callsOnce,
                 "MLEADER resolves each distinct direct reference exactly once");
        for (const std::string& expected : expectedResolverTextReferences) {
            const std::string message =
                "MLEADER direct resolver output contains " + expected;
            t.expect(std::find(tags.begin(), tags.end(), expected)
                         != tags.end(),
                     message.c_str());
        }
        t.expect(std::none_of(tags.begin(), tags.end(),
                    [](const std::string& tag) {
                        return tag.rfind("340:B", 0) == 0
                            || tag.rfind("341:B", 0) == 0
                            || tag.rfind("342:B", 0) == 0
                            || tag.rfind("343:B", 0) == 0
                            || tag.rfind("344:B", 0) == 0;
                    }),
                 "MLEADER resolver results take precedence over handle remaps");
        if (!binary)
            asciiResolverProjection = tags;
        else
            t.expect(tags == asciiResolverProjection,
                     "MLEADER resolver ASCII/Binary references agree");
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1021;
        writer.binFile = binary;
        writer.setHandleRemap(textRemap);
        writer.setReferenceResolver([](std::uint32_t source) {
            return source == 0xA103u ? 0u : source + 0x3000u;
        });
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        writer.writer->writeString(1, "PRESERVED_PREFIX");
        const std::string before = output.str();
        DRW_MLeader entity(text);
        t.expect(!writer.writeMultiLeader(&entity) && output.str() == before,
                 "unresolved MLEADER direct reference preserves destination");
    }

    const std::vector<std::string> expectedResolverBlockReferences{
        "344:D202", "341:D203", "341:D204", "345:D205", "330:D204"};
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1021;
        writer.binFile = binary;
        writer.setHandleRemap(blockRemap);
        std::map<std::uint32_t, std::size_t> resolverCalls;
        writer.setReferenceResolver([&resolverCalls](std::uint32_t source) {
            ++resolverCalls[source];
            return source + 0x3000u;
        });
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        DRW_MLeader entity(block);
        const bool written = writer.writeMultiLeader(&entity)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(
            output.str(), binary, ended,
            DxfClassifierProfile::StandaloneSafe);
        const bool callsOnce = resolverCalls.size() == 4u
            && std::all_of(resolverCalls.begin(), resolverCalls.end(),
                [](const auto& call) { return call.second == 1u; });
        t.expect(written && ended && callsOnce,
                 "MLEADER block and legacy references resolve once per source handle");
        for (const std::string& expected : expectedResolverBlockReferences) {
            const std::string message =
                "MLEADER direct block resolver output contains " + expected;
            t.expect(std::find(tags.begin(), tags.end(), expected)
                         != tags.end(),
                     message.c_str());
        }
    }

    using ReferenceMutator = std::pair<const char*,
        std::function<void(DRW_MLeader&)>>;
    const std::vector<ReferenceMutator> invalidReferences{
        {"entity style", [](DRW_MLeader& entity) {
             entity.styleHandle.ref = 0xAF01u;
         }},
        {"context text style", [](DRW_MLeader& entity) {
             entity.context.hasTextContents = true;
             entity.context.textStyleHandle.ref = 0xAF01u;
         }},
        {"context block record", [](DRW_MLeader& entity) {
             entity.context.hasContentsBlock = true;
             entity.context.blockTableRecordHandle.ref = 0xAF01u;
         }},
        {"leader-line linetype", [](DRW_MLeader& entity) {
             DRW_MLeaderRoot root;
             DRW_MLeaderLeaderLine line;
             line.lineTypeHandle.ref = 0xAF01u;
             root.leaderLines.push_back(line);
             entity.context.roots.push_back(root);
         }},
        {"leader-line arrowhead", [](DRW_MLeader& entity) {
             DRW_MLeaderRoot root;
             DRW_MLeaderLeaderLine line;
             line.arrowHandle.ref = 0xAF01u;
             root.leaderLines.push_back(line);
             entity.context.roots.push_back(root);
         }},
        {"legacy arrowhead", [](DRW_MLeader& entity) {
             DRW_MLeader::ArrowHeadEntry entry;
             entry.handle.ref = 0xAF01u;
             entry.hasDxfIndex = true;
             entry.dxfIndex = 2;
             entity.arrowHeads.push_back(entry);
         }},
        {"legacy block-label ATTDEF", [](DRW_MLeader& entity) {
             DRW_MLeader::BlockLabelEntry entry;
             entry.attDefHandle.ref = 0xAF01u;
             entity.blockLabels.push_back(entry);
         }}};
    for (const bool binary : {false, true}) {
        for (const ReferenceMutator& invalid : invalidReferences) {
            DRW_MLeader entity;
            entity.handle = 0xA300u;
            invalid.second(entity);
            std::vector<std::string> tags;
            bool ended = false;
            std::string wire;
            const bool written = writeControl(
                entity, binary, {{0xAF01u, 0u}}, tags, ended, wire);
            const std::string message = std::string("MLEADER ") + invalid.first
                + " remapped to null refuses before record publication";
            t.expect(!written && wire.empty(),
                     message.c_str());
        }
    }
}

void testFieldAndFieldListHandleRemapping(TestContext& t) {
    std::map<std::uint32_t, std::uint32_t> remap;
    const std::vector<std::uint32_t> sourceHandles = {
        0x501u, 0x502u, 0x503u, 0x504u, 0x505u, 0x506u,
        0x507u, 0x508u, 0x509u, 0x520u, 0x521u};
    const auto onceMapped = [](std::uint32_t source) {
        return source + 0xA000u;
    };
    const auto twiceMapped = [](std::uint32_t source) {
        return source + 0xE000u;
    };
    for (std::uint32_t source : sourceHandles) {
        remap.emplace(source, onceMapped(source));
        remap.emplace(onceMapped(source), twiceMapped(source));
    }
    const auto handleText = [](std::uint32_t handle) {
        std::ostringstream text;
        text << std::uppercase << std::hex << handle;
        return text.str();
    };
    const auto occurrenceCount = [](const std::vector<std::string>& tags,
                                    const std::string& expected) {
        return std::count(tags.begin(), tags.end(), expected);
    };

    std::vector<std::string> asciiProjection;
    for (const bool binary : {false, true}) {
        DRW_Field field;
        field.handle = 0x501u;
        field.parentHandle = 0x502u;
        field.reactorHandles = {0x508u};
        field.xDictHandle = 0x509u;
        field.m_childHandles = {0x503u, 0x50Bu};
        field.m_objectHandles = {0x504u, 0x505u};
        field.m_value.m_dataType = 64;
        field.m_value.m_handle = 0x506u;
        field.m_value.m_value.addInt(330, 0x506);
        DRW_Field::ChildValue childValue;
        childValue.m_key = "OBJECT_ID";
        childValue.m_value.m_dataType = 64;
        childValue.m_value.m_value.addInt(330, 0x507);
        field.m_childValues.push_back(childValue);

        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1032;
        writer.binFile = binary;
        writer.setHandleRemap(remap);
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);
        const bool wrote = writer.writeField(&field)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        t.expect(wrote && ended,
                 "FIELD handle remapping preserves following-record framing");
        for (const auto& expected : {
                 std::make_pair(5, onceMapped(0x501u)),
                 std::make_pair(330, onceMapped(0x502u)),
                 std::make_pair(360, onceMapped(0x503u)),
                 std::make_pair(360, 0x50Bu),
                 std::make_pair(331, onceMapped(0x504u)),
                 std::make_pair(331, onceMapped(0x505u)),
                 std::make_pair(330, onceMapped(0x506u)),
                 std::make_pair(330, onceMapped(0x507u)),
                 std::make_pair(330, onceMapped(0x508u)),
                 std::make_pair(360, onceMapped(0x509u))}) {
            const std::string tag = std::to_string(expected.first) + ":"
                + handleText(expected.second);
            t.expect(occurrenceCount(tags, tag) == 1,
                     "FIELD self, owner, graph, CadValue, and common handles remap once");
        }
        for (const auto& stale : {
                 std::make_pair(5, 0x501u), std::make_pair(330, 0x502u),
                 std::make_pair(360, 0x503u), std::make_pair(331, 0x504u),
                 std::make_pair(331, 0x505u), std::make_pair(330, 0x506u),
                 std::make_pair(330, 0x507u), std::make_pair(330, 0x508u),
                 std::make_pair(360, 0x509u)}) {
            const std::string tag = std::to_string(stale.first) + ":"
                + handleText(stale.second);
            t.expect(occurrenceCount(tags, tag) == 0,
                     "FIELD output contains no stale source handle at a remapped edge");
        }
        for (std::uint32_t source : sourceHandles) {
            const std::string secondStep = handleText(twiceMapped(source));
            t.expect(std::none_of(tags.begin(), tags.end(),
                         [&secondStep](const std::string& tag) {
                             return tag.size() > secondStep.size()
                                 && tag.compare(tag.size() - secondStep.size(),
                                                secondStep.size(), secondStep) == 0;
                         }),
                     "FIELD output does not apply a chained remap twice");
        }
        t.expect(field.handle == 0x501u && field.parentHandle == 0x502u
                     && field.m_childHandles == std::vector<std::uint32_t>{0x503u, 0x50Bu}
                     && field.m_objectHandles == std::vector<std::uint32_t>{0x504u, 0x505u}
                     && field.m_value.m_handle == 0x506u
                     && field.m_value.m_value.i_val() == 0x506
                     && field.m_childValues.front().m_value.m_value.i_val() == 0x507,
                 "FIELD remapping leaves the source model unchanged");
        if (!binary)
            asciiProjection = tags;
        else
            t.expect(tags == asciiProjection,
                     "FIELD ASCII and binary remapped values agree");
    }

    asciiProjection.clear();
    for (const bool binary : {false, true}) {
        DRW_FieldList fieldList;
        fieldList.handle = 0x520u;
        fieldList.parentHandle = 0x521u;
        fieldList.m_fieldHandles = {0x503u, 0x504u, 0x50Bu};

        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1032;
        writer.binFile = binary;
        writer.setHandleRemap(remap);
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);
        const bool wrote = writer.writeFieldList(&fieldList)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        t.expect(wrote && ended,
                 "FIELDLIST handle remapping preserves following-record framing");
        for (const auto& expected : {
                 std::make_pair(5, onceMapped(0x520u)),
                 std::make_pair(330, onceMapped(0x521u)),
                 std::make_pair(330, onceMapped(0x503u)),
                 std::make_pair(330, onceMapped(0x504u)),
                 std::make_pair(330, 0x50Bu)}) {
            const std::string tag = std::to_string(expected.first) + ":"
                + handleText(expected.second);
            t.expect(occurrenceCount(tags, tag) == 1,
                     "FIELDLIST self, owner, and each member remap once");
        }
        for (const auto& stale : {
                 std::make_pair(5, 0x520u), std::make_pair(330, 0x521u),
                 std::make_pair(330, 0x503u), std::make_pair(330, 0x504u)}) {
            const std::string tag = std::to_string(stale.first) + ":"
                + handleText(stale.second);
            t.expect(occurrenceCount(tags, tag) == 0,
                     "FIELDLIST output contains no stale source handle at a remapped edge");
        }
        for (std::uint32_t source : {0x520u, 0x521u, 0x503u, 0x504u}) {
            const std::string secondStep = handleText(twiceMapped(source));
            t.expect(std::none_of(tags.begin(), tags.end(),
                         [&secondStep](const std::string& tag) {
                             return tag.size() > secondStep.size()
                                 && tag.compare(tag.size() - secondStep.size(),
                                                secondStep.size(), secondStep) == 0;
                         }),
                     "FIELDLIST output does not apply a chained remap twice");
        }
        t.expect(fieldList.handle == 0x520u && fieldList.parentHandle == 0x521u
                     && fieldList.m_fieldHandles
                         == std::vector<std::uint32_t>{0x503u, 0x504u, 0x50Bu},
                 "FIELDLIST remapping leaves the source model unchanged");
        if (!binary)
            asciiProjection = tags;
        else
            t.expect(tags == asciiProjection,
                     "FIELDLIST ASCII and binary remapped values agree");
    }

    struct InvalidReferenceCase {
        const char* label;
        std::function<void(DRW_Field&, std::uint32_t)> set;
    };
    const std::vector<InvalidReferenceCase> invalidReferences{
        {"hard child", [](DRW_Field& field, std::uint32_t handle) {
             field.m_childHandles = {handle};
         }},
        {"soft object", [](DRW_Field& field, std::uint32_t handle) {
             field.m_objectHandles = {handle};
         }},
        {"root CadValue", [](DRW_Field& field, std::uint32_t handle) {
             field.m_value.m_dataType = 64;
             field.m_value.m_handle = handle;
             field.m_value.m_value.addInt(330,
                 static_cast<std::int32_t>(handle));
         }},
        {"child CadValue", [](DRW_Field& field, std::uint32_t handle) {
             DRW_Field::ChildValue child;
             child.m_key = "OBJECT_ID";
             child.m_value.m_dataType = 64;
             child.m_value.m_handle = handle;
             child.m_value.m_value.addInt(330,
                 static_cast<std::int32_t>(handle));
             field.m_childValues.push_back(child);
         }}};
    for (const bool binary : {false, true}) {
        for (const InvalidReferenceCase& invalid : invalidReferences) {
            for (const std::uint32_t mapped : {
                     0u, static_cast<std::uint32_t>(DRW::NoHandle)}) {
                DRW_Field field;
                field.handle = 0x501u;
                const std::uint32_t source = 0x530u;
                invalid.set(field, source);
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1032;
                writer.binFile = binary;
                writer.setHandleRemap({{source, mapped}});
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);
                t.expect(!writer.writeField(&field) && output.str().empty(),
                    (std::string("FIELD ") + invalid.label
                        + " refuses null/NoHandle remap before output").c_str());
            }
            DRW_Field field;
            field.handle = 0x501u;
            invalid.set(field, DRW::NoHandle);
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1032;
            writer.binFile = binary;
            if (binary)
                writer.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                writer.writer = std::make_unique<dxfWriterAscii>(&output);
            t.expect(!writer.writeField(&field) && output.str().empty(),
                (std::string("FIELD ") + invalid.label
                    + " refuses NoHandle source before output").c_str());
        }
        for (const std::uint32_t mapped : {
                 0u, static_cast<std::uint32_t>(DRW::NoHandle)}) {
            DRW_FieldList fieldList;
            fieldList.handle = 0x520u;
            fieldList.parentHandle = 0x521u;
            const std::uint32_t source = 0x530u;
            fieldList.m_fieldHandles = {source};
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1032;
            writer.binFile = binary;
            writer.setHandleRemap({{source, mapped}});
            if (binary)
                writer.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                writer.writer = std::make_unique<dxfWriterAscii>(&output);
            t.expect(!writer.writeFieldList(&fieldList) && output.str().empty(),
                "FIELDLIST refuses null/NoHandle member remap before output");
        }
        DRW_FieldList invalidFieldList;
        invalidFieldList.handle = 0x520u;
        invalidFieldList.parentHandle = 0x521u;
        invalidFieldList.m_fieldHandles = {DRW::NoHandle};
        std::ostringstream invalidFieldListOutput;
        dxfRW invalidFieldListWriter("");
        invalidFieldListWriter.version = DRW::AC1032;
        invalidFieldListWriter.binFile = binary;
        if (binary)
            invalidFieldListWriter.writer =
                std::make_unique<dxfWriterBinary>(&invalidFieldListOutput);
        else
            invalidFieldListWriter.writer =
                std::make_unique<dxfWriterAscii>(&invalidFieldListOutput);
        t.expect(!invalidFieldListWriter.writeFieldList(&invalidFieldList)
                     && invalidFieldListOutput.str().empty(),
                 "FIELDLIST refuses NoHandle source member before output");
    }
}

void testAcadFieldExtensionDictionaryWireCandidate(TestContext& t) {
    const auto hasSequence = [](const std::vector<std::string>& tags,
                                const std::vector<std::string>& expected) {
        return std::search(tags.begin(), tags.end(), expected.begin(),
                           expected.end()) != tags.end();
    };
    std::vector<std::string> asciiProjection;
    std::vector<std::string> trueFlagAsciiProjection;
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = binary;
        writer.setRootDictEntries({{"ACAD_FIELDLIST", "A740"}});
        ProfileProbeInterface outputInterface;
        writer.iface = &outputInterface;
        outputInterface.dxfW = &writer;
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);

        DRW_Line ownerEntity;
        ownerEntity.handle = 0xA700u;
        ownerEntity.xDictHandle = 0xA710u;
        ownerEntity.basePoint = DRW_Coord(1.0, 2.0, 0.0);
        ownerEntity.secPoint = DRW_Coord(3.0, 4.0, 0.0);

        DRW_Dictionary extensionDictionary;
        extensionDictionary.handle = 0xA710u;
        extensionDictionary.parentHandle = 0xA700u;
        extensionDictionary.hardOwner = 0;
        extensionDictionary.m_entries = {
            {"ACAD_FIELD", 0xA720u,
             DRW_Dictionary::Entry::DxfHandleCode::HardOwner},
            {"SIBLING", 0xA730u,
             DRW_Dictionary::Entry::DxfHandleCode::SoftOwner}};

        DRW_Field field;
        field.handle = 0xA720u;
        field.parentHandle = 0xA710u;
        field.m_evaluatorId = "AcObjProp";
        field.m_fieldCode = "FIELD_CODE";
        field.m_childHandles = {0xA721u};
        field.m_objectHandles = {0xA730u};
        field.m_value.m_dataType = 64;
        field.m_value.m_handle = 0xA730u;
        field.m_value.m_value.addInt(330, 0xA730);

        DRW_Field childField;
        childField.handle = 0xA721u;
        childField.parentHandle = 0xA720u;
        childField.m_evaluatorId = "AcObjProp";
        childField.m_fieldCode = "CHILD_FIELD";

        DRW_FieldList fieldList;
        fieldList.handle = 0xA740u;
        fieldList.m_fieldHandles = {0xA720u, 0xA721u};

        DRW_XRecord sibling;
        sibling.handle = 0xA730u;
        sibling.parentHandle = 0xA710u;

        const bool wrote = writer.writeLine(&ownerEntity)
            && writer.writeObjects()
            && writer.writeDictionary(&extensionDictionary)
            && writer.writeField(&field)
            && writer.writeField(&childField)
            && writer.writeXRecord(&sibling)
            && writer.writeFieldList(&fieldList)
            && writer.writer->writeString(0, "WIRE_END");
        const std::string wire = output.str();
        bool ended = false;
        const std::vector<std::string> tags = numericWireProjection(
            wire, binary, ended);
        t.expect(wrote && ended,
                 "ACAD_FIELD candidate direct writer emits a bounded ASCII/Binary sequence");

        t.expect(hasSequence(tags, {"102:{ACAD_XDICTIONARY", "360:A710",
                                    "102:}"}),
                 "entity extension-dictionary attachment is a distinct group-360 edge");
        t.expect(hasSequence(tags, {"0:DICTIONARY", "5:C", "330:0",
                                    "100:AcDbDictionary", "281:1",
                                    "3:ACAD_GROUP", "350:D",
                                    "3:ACAD_FIELDLIST", "350:A740"}),
                 "regenerated NOD ACAD_FIELDLIST remains a separate group-350 route");
        const auto lineRecord = std::find(tags.begin(), tags.end(), "0:LINE");
        const std::string emittedLineHandle = lineRecord != tags.end()
                && std::next(lineRecord) != tags.end()
            ? *std::next(lineRecord) : std::string{};
        const std::string dictionaryOwner = emittedLineHandle.size() > 2
                && emittedLineHandle.compare(0, 2, "5:") == 0
            ? "330:" + emittedLineHandle.substr(2) : "330:UNRESOLVED";
        const std::vector<std::string> dictionaryCandidate{
            "0:DICTIONARY", "5:A710", dictionaryOwner,
            "100:AcDbDictionary", "280:0", "281:0", "3:ACAD_FIELD",
            "360:A720", "3:SIBLING", "350:A730"};
        const bool dictionaryCandidateMatches =
            hasSequence(tags, dictionaryCandidate);
        t.expect(dictionaryCandidateMatches,
                 "flag-280-clear ACAD_FIELD candidate is 360 while sibling stays 350");
        t.expect(hasSequence(tags, {"0:FIELD", "5:A720", "330:A710",
                                    "100:AcDbField", "1:AcObjProp",
                                    "2:FIELD_CODE", "90:1", "360:A721",
                                    "97:1", "331:A730"}),
                 "FIELD child 360 and expression object 331 remain distinct");
        t.expect(hasSequence(tags, {"7:ACFD_FIELD_VALUE", "93:0", "90:64",
                                    "330:A730", "94:0"}),
                 "FIELD ID-valued cache group 330 follows its typed-value marker and remains distinct from owner/member edges");
        t.expect(hasSequence(tags, {"100:AcDbIdSet", "90:2", "330:A720",
                                    "330:A721", "100:AcDbFieldList"}),
                 "default FIELDLIST emits its declared members without a flag tag");
        t.expect(std::find(tags.begin(), tags.end(), "290:0") == tags.end(),
                 "default FIELDLIST omits false id-set flag 290");
        t.expect(std::count(tags.begin(), tags.end(), "0:FIELD") == 2
                     && std::count(tags.begin(), tags.end(), "0:XRECORD") == 1,
                 "candidate graph emits one root FIELD, one child FIELD, and sibling target");

        if (!binary)
            asciiProjection = tags;
        else
            t.expect(tags == asciiProjection,
                     "ACAD_FIELD candidate ASCII and binary projections agree");

        std::ostringstream trueFlagOutput;
        dxfRW trueFlagWriter("");
        trueFlagWriter.version = DRW::AC1027;
        trueFlagWriter.binFile = binary;
        if (binary)
            trueFlagWriter.writer = std::make_unique<dxfWriterBinary>(
                &trueFlagOutput);
        else
            trueFlagWriter.writer = std::make_unique<dxfWriterAscii>(
                &trueFlagOutput);
        DRW_FieldList trueFlagFieldList;
        trueFlagFieldList.handle = 0xA741u;
        trueFlagFieldList.m_fieldHandles = {0xA720u, 0xA721u};
        trueFlagFieldList.m_unknown = 1;
        const bool wroteTrueFlag = trueFlagWriter.writeFieldList(
                &trueFlagFieldList)
            && trueFlagWriter.writer->writeString(0, "WIRE_END");
        bool trueFlagEnded = false;
        const std::vector<std::string> trueFlagTags = numericWireProjection(
            trueFlagOutput.str(), binary, trueFlagEnded);
        t.expect(wroteTrueFlag && trueFlagEnded
                     && hasSequence(trueFlagTags,
                         {"100:AcDbIdSet", "90:2", "290:1", "330:A720",
                          "330:A721", "100:AcDbFieldList"}),
                 "true FIELDLIST id-set flag emits 290:1 before member handles");
        t.expect(std::find(trueFlagTags.begin(), trueFlagTags.end(), "290:0")
                     == trueFlagTags.end(),
                 "true FIELDLIST candidate never emits a false flag value");
        if (!binary)
            trueFlagAsciiProjection = trueFlagTags;
        else
            t.expect(trueFlagTags == trueFlagAsciiProjection,
                     "FIELDLIST true-flag ASCII and binary projections agree");

        if (!binary) {
            const std::size_t dictionaryStart = wire.find("0\nDICTIONARY\n");
            const std::size_t sentinelStart = wire.find("0\nWIRE_END\n");
            const bool splitFound = dictionaryStart != std::string::npos
                && sentinelStart != std::string::npos
                && dictionaryStart < sentinelStart;
            t.expect(splitFound,
                     "generated ASCII carrier can be placed into strict DXF sections");
            if (splitFound) {
                const std::string entityRecords = wire.substr(0, dictionaryStart);
                const std::string objectRecords = wire.substr(
                    dictionaryStart, sentinelStart - dictionaryStart);
                std::string content =
                    "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
                    "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n"
                    + entityRecords + "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
                    + objectRecords + "0\nENDSEC\n0\nEOF\n";
                ProfileProbeInterface readback;
                dxfRW reader("");
                const bool parsed = reader.readAscii(&readback, false, content);
                const auto parsedDictionary = std::find_if(
                    readback.storage.dictionaries.begin(),
                    readback.storage.dictionaries.end(),
                    [](const DRW_Dictionary& value) {
                        return value.handle == 0xA710u;
                    });
                const auto parsedField = std::find_if(
                    readback.storage.fields.begin(), readback.storage.fields.end(),
                    [](const DRW_Field& value) {
                        return value.handle == 0xA720u;
                    });
                const auto parsedChild = std::find_if(
                    readback.storage.fields.begin(), readback.storage.fields.end(),
                    [](const DRW_Field& value) {
                        return value.handle == 0xA721u;
                    });
                const DRW_Line* parsedLine = nullptr;
                if (readback.storage.mBlock != nullptr) {
                    for (const DRW_Entity* entity : readback.storage.mBlock->ent) {
                        parsedLine = dynamic_cast<const DRW_Line*>(entity);
                        if (parsedLine != nullptr)
                            break;
                    }
                }
                const auto rootFieldListEntry = std::find_if(
                    readback.storage.namedObjectDictionary.m_entries.begin(),
                    readback.storage.namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& value) {
                        return value.m_name == "ACAD_FIELDLIST";
                    });
                const auto parsedFieldList = std::find_if(
                    readback.storage.fieldLists.begin(),
                    readback.storage.fieldLists.end(),
                    [](const DRW_FieldList& value) {
                        return value.handle == 0xA740u;
                    });
                t.expect(parsed && parsedDictionary != readback.storage.dictionaries.end()
                             && parsedDictionary->handle == 0xA710u
                             && parsedDictionary->parentHandle == 0x30u
                             && parsedDictionary->m_entries.size() == 2u
                             && parsedDictionary->m_entries[0].m_name == "ACAD_FIELD"
                             && parsedDictionary->m_entries[0].m_handle == 0xA720u
                             && parsedDictionary->m_entries[0].m_dxfHandleCode
                                 == DRW_Dictionary::Entry::DxfHandleCode::HardOwner
                             && parsedDictionary->m_entries[1].m_name == "SIBLING"
                             && parsedDictionary->m_entries[1].m_handle == 0xA730u
                             && parsedDictionary->m_entries[1].m_dxfHandleCode
                                 == DRW_Dictionary::Entry::DxfHandleCode::SoftOwner,
                         "strict ASCII reread retains dictionary target, owner, and per-key edge kinds");
                t.expect(parsed && parsedField != readback.storage.fields.end()
                             && parsedField->parentHandle == 0xA710u
                             && parsedField->m_childHandles
                                 == std::vector<std::uint32_t>{0xA721u}
                             && parsedField->m_objectHandles
                                 == std::vector<std::uint32_t>{0xA730u}
                             && parsedField->m_value.m_dataType == 64
                             && parsedField->m_value.m_handle == 0xA730u
                             && parsedField->m_value.m_value.i_val() == 0xA730
                             && parsedChild != readback.storage.fields.end()
                             && parsedChild->parentHandle == 0xA720u
                             && parsedLine != nullptr
                             && parsedLine->xDictHandle == 0xA710u
                             && readback.storage.xRecords.size() == 1u
                             && readback.storage.xRecords.front().handle == 0xA730u
                             && readback.storage.hasNamedObjectDictionary
                             && rootFieldListEntry
                                 != readback.storage.namedObjectDictionary.m_entries.end()
                             && rootFieldListEntry->m_handle == 0xA740u
                             && rootFieldListEntry->m_dxfHandleCode
                                 == DRW_Dictionary::Entry::DxfHandleCode::SoftOwner
                             && parsedFieldList != readback.storage.fieldLists.end()
                             && parsedFieldList->m_fieldHandles
                                 == std::vector<std::uint32_t>{0xA720u, 0xA721u},
                         "strict ASCII reread closes extension dictionary, FIELD child/reference, and sibling target");
            }
        }
    }
}

void testSolidNonDefaultOcsTransform(TestContext& t) {
    const std::string record =
        "0\nSECTION\n2\nENTITIES\n0\nSOLID\n5\n711\n8\n0\n"
        "10\n1\n20\n2\n30\n3\n"
        "11\n4\n21\n5\n31\n6\n"
        "12\n7\n22\n8\n32\n9\n"
        "13\n10\n23\n11\n33\n12\n"
        "39\n2.5\n210\n0\n220\n1\n230\n0\n"
        "0\nENDSEC\n0\nEOF\n";
    const auto readSolid = [&record](bool applyExtrusion,
                                     DRW_Solid& solid) {
        ProfileProbeInterface capture;
        dxfRW reader("");
        std::string input = record;
        if (!reader.readAscii(&capture, applyExtrusion, input)
            || capture.storage.mBlock == nullptr)
            return false;
        const auto found = std::find_if(capture.storage.mBlock->ent.begin(),
            capture.storage.mBlock->ent.end(), [](const DRW_Entity* entity) {
                return entity != nullptr && entity->eType == DRW::SOLID;
            });
        if (found == capture.storage.mBlock->ent.end())
            return false;
        const auto* parsed = dynamic_cast<const DRW_Solid*>(*found);
        if (parsed == nullptr)
            return false;
        solid = *parsed;
        return true;
    };

    DRW_Solid ocs;
    t.expect(readSolid(false, ocs)
                 && ocs.basePoint.x == 1.0 && ocs.basePoint.y == 2.0
                 && ocs.basePoint.z == 3.0
                 && ocs.secPoint.x == 4.0 && ocs.secPoint.y == 5.0
                 && ocs.secPoint.z == 6.0
                 && ocs.thirdPoint.x == 7.0 && ocs.thirdPoint.y == 8.0
                 && ocs.thirdPoint.z == 9.0
                 && ocs.fourPoint.x == 10.0 && ocs.fourPoint.y == 11.0
                 && ocs.fourPoint.z == 12.0
                 && ocs.thickness == 2.5
                 && ocs.extPoint.x == 0.0 && ocs.extPoint.y == 1.0
                 && ocs.extPoint.z == 0.0,
             "SOLID ext=false preserves raw OCS corners, thickness, and extrusion");

    DRW_Solid wcs;
    t.expect(readSolid(true, wcs)
                 && wcs.basePoint.x == -1.0 && wcs.basePoint.y == 3.0
                 && wcs.basePoint.z == 2.0
                 && wcs.secPoint.x == -4.0 && wcs.secPoint.y == 6.0
                 && wcs.secPoint.z == 5.0
                 && wcs.thirdPoint.x == -7.0 && wcs.thirdPoint.y == 9.0
                 && wcs.thirdPoint.z == 8.0
                 && wcs.fourPoint.x == -10.0 && wcs.fourPoint.y == 12.0
                 && wcs.fourPoint.z == 11.0
                 && wcs.thickness == 2.5
                 && wcs.extPoint.x == 0.0 && wcs.extPoint.y == 1.0
                 && wcs.extPoint.z == 0.0,
             "SOLID ext=true applies the non-default OCS basis once to all corners");
}

void testFieldDxfVersionedWireProfiles(TestContext& t) {
    const auto runProfile = [&t](DRW::Version version, DRW_Field field,
                                 const std::vector<std::string>& required,
                                 const std::vector<std::string>& forbidden,
                                 const char* label) {
        std::vector<std::string> asciiProjection;
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = version;
            writer.binFile = binary;
            if (binary)
                writer.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                writer.writer = std::make_unique<dxfWriterAscii>(&output);
            const bool wrote = writer.writeField(&field)
                && writer.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const std::vector<std::string> tags = numericWireProjection(
                output.str(), binary, ended);
            t.expect(wrote && ended, label);
            for (const std::string& tag : required)
                t.expect(std::count(tags.begin(), tags.end(), tag) == 1,
                         "FIELD version profile emits each required literal once");
            for (const std::string& tag : forbidden)
                t.expect(std::find(tags.begin(), tags.end(), tag) == tags.end(),
                         "FIELD version profile omits incompatible literal");
            if (!binary)
                asciiProjection = tags;
            else
                t.expect(tags == asciiProjection,
                         "FIELD version profile ASCII/binary tags agree");
        }
    };

    DRW_Field legacy;
    legacy.handle = 0xA500u;
    legacy.parentHandle = 0x20u;
    legacy.m_evaluatorId = "AcObjProp";
    legacy.m_fieldCode = "LEGACY_FIELD_CODE";
    legacy.m_formatString = "%lu2";
    legacy.m_value.m_dataType = 2;
    legacy.m_value.m_value.addDouble(140, 1303.11);
    legacy.m_valueString = "1303.11";
    legacy.m_valueStringLength = 7;
    runProfile(DRW::AC1018, legacy,
        {"4:%lu2", "7:ACFD_FIELD_VALUE", "90:2", "301:1303.11", "98:7"},
        {"304:ACVALUE_END", "300:%lu2", "302:1303.11"},
        "legacy FIELD group-4/cache output succeeds");

    DRW_Field modern;
    modern.handle = 0xA510u;
    modern.parentHandle = 0x20u;
    modern.m_evaluatorId = "AcObjProp";
    modern.m_fieldCode = "MODERN_FIELD_CODE";
    // A legacy root format is promoted into the modern CadValue when the
    // caller supplies a typed evaluated value.
    modern.m_formatString = "%lu2";
    modern.m_value.m_dataType = 2;
    modern.m_value.m_value.addDouble(140, 598880.0);
    modern.m_value.m_valueString = "598880.00";
    modern.m_valueString = "598880.00";
    modern.m_valueStringLength = 9;
    runProfile(DRW::AC1027, modern,
        {"7:ACFD_FIELD_VALUE", "300:%lu2", "302:598880.00",
         "301:598880.00", "98:9", "304:ACVALUE_END"},
        {"4:%lu2"},
        "modern FIELD nested-value output succeeds without legacy code 4");

    modern.m_value.m_formatString = "conflicting-format";
    std::ostringstream rejected;
    dxfRW rejectingWriter("");
    rejectingWriter.version = DRW::AC1027;
    rejectingWriter.writer = std::make_unique<dxfWriterAscii>(&rejected);
    t.expect(!rejectingWriter.writeField(&modern) && rejected.str().empty(),
             "modern FIELD conflicting root/CadValue formats reject transactionally");

    DRW_Field legacyWithModernPayload = legacy;
    legacyWithModernPayload.m_value.m_formatString = "%lu2";
    std::ostringstream rejectedLegacy;
    dxfRW rejectingLegacyWriter("");
    rejectingLegacyWriter.version = DRW::AC1018;
    rejectingLegacyWriter.writer = std::make_unique<dxfWriterAscii>(
        &rejectedLegacy);
    t.expect(!rejectingLegacyWriter.writeField(&legacyWithModernPayload)
                 && rejectedLegacy.str().empty(),
             "legacy FIELD refuses unrepresentable nested CadValue strings");

    const auto expectLegacyFormatFlagsRejected =
        [&t](DRW_Field& field, const char* asciiLabel,
             const char* binaryLabel) {
            for (const bool binary : {false, true}) {
                DRW_Field attempt = field;
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1018;
                writer.binFile = binary;
                writer.writer = binary
                    ? std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterBinary>(&output))
                    : std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterAscii>(&output));
                t.expect(!writer.writeField(&attempt) && output.str().empty(),
                         binary ? binaryLabel : asciiLabel);
                attempt.m_value.m_formatFlags = 0;
                for (DRW_Field::ChildValue& child : attempt.m_childValues)
                    child.m_value.m_formatFlags = 0;
                bool retried = writer.writeField(&attempt)
                    && writer.writer->writeString(0, "WIRE_END");
                bool ended = false;
                (void)numericWireProjection(output.str(), binary, ended);
                t.expect(retried && ended,
                         binary
                             ? "legacy FIELD Binary writer retries after flag correction"
                             : "legacy FIELD ASCII writer retries after flag correction");
            }
        };

    DRW_Field legacyWithUnmappedFormatFlags = legacy;
    legacyWithUnmappedFormatFlags.m_value.m_formatFlags = 2;
    expectLegacyFormatFlagsRejected(
        legacyWithUnmappedFormatFlags,
        "legacy FIELD refuses root CadValue flags atomically in ASCII",
        "legacy FIELD refuses root CadValue flags atomically in Binary");

    DRW_Field legacyWithUnmappedChildFlags = legacy;
    DRW_Field::ChildValue legacyChild;
    legacyChild.m_key = "LEGACY_CHILD";
    legacyChild.m_value.m_formatFlags = 2;
    legacyChild.m_value.m_dataType = 2;
    legacyChild.m_value.m_value = DRW_Variant(140, 2.75);
    legacyWithUnmappedChildFlags.m_childValues.push_back(legacyChild);
    expectLegacyFormatFlagsRejected(
        legacyWithUnmappedChildFlags,
        "legacy FIELD refuses child CadValue flags atomically in ASCII",
        "legacy FIELD refuses child CadValue flags atomically in Binary");
}

void testFieldDxfVersionFloor(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const DRW::Version version : {DRW::AC1015, DRW::AC1018}) {
            {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = version;
                writer.binFile = binary;
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);

                DRW_Field field;
                field.handle = 0xB500u;
                field.parentHandle = 0x20u;
                field.m_evaluatorId = "AcObjProp";
                field.m_fieldCode = "VERSION_FLOOR_FIELD";
                const bool wroteField = writer.writeField(&field);
                const bool accepted = version >= DRW::AC1018;
                const bool wroteSentinel = accepted
                    && writer.writer->writeString(0, "WIRE_END");
                bool ended = false;
                const std::vector<std::string> tags = numericWireProjection(
                    output.str(), binary, ended);
                if (!accepted) {
                    t.expect(!wroteField && output.str().empty(),
                             "pre-R18 FIELD is rejected before emitting bytes");
                } else {
                    t.expect(wroteField && wroteSentinel && ended
                                 && std::find(tags.begin(), tags.end(),
                                              "0:FIELD") != tags.end()
                                 && std::find(tags.begin(), tags.end(),
                                              "0:WIRE_END") != tags.end(),
                             "R18 FIELD emits a bounded ASCII/Binary record");
                }
            }

            {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = version;
                writer.binFile = binary;
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);

                DRW_FieldList fieldList;
                fieldList.handle = 0xB510u;
                fieldList.parentHandle = 0xCu;
                const bool wroteFieldList = writer.writeFieldList(&fieldList);
                const bool accepted = version >= DRW::AC1018;
                const bool wroteSentinel = accepted
                    && writer.writer->writeString(0, "WIRE_END");
                bool ended = false;
                const std::vector<std::string> tags = numericWireProjection(
                    output.str(), binary, ended);
                if (!accepted) {
                    t.expect(!wroteFieldList && output.str().empty(),
                             "pre-R18 FIELDLIST is rejected before emitting bytes");
                } else {
                    t.expect(wroteFieldList && wroteSentinel && ended
                                 && std::find(tags.begin(), tags.end(),
                                              "0:FIELDLIST") != tags.end()
                                 && std::find(tags.begin(), tags.end(),
                                              "100:AcDbIdSet") != tags.end()
                                 && std::find(tags.begin(), tags.end(),
                                              "100:AcDbFieldList") != tags.end()
                                 && std::find(tags.begin(), tags.end(),
                                              "0:WIRE_END") != tags.end(),
                             "R18 FIELDLIST emits a bounded ASCII/Binary record");
                }
            }
        }
    }
}

void testFieldCadValueEmissionPreflight(TestContext& t) {
    struct InvalidPayload {
        const char* name;
        void (*apply)(DRW_Field&);
    };
    const InvalidPayload invalid[] = {
        {"empty flag with populated scalar", [](DRW_Field& field) {
             field.m_value.m_formatFlags = 1;
             field.m_value.m_dataType = 2;
             field.m_value.m_value.addDouble(140, 42.5);
         }},
        {"empty flag with object-ID target", [](DRW_Field& field) {
             field.m_value.m_formatFlags = 1;
             field.m_value.m_dataType = 64;
             field.m_value.m_handle = 0xA721u;
         }},
        {"opaque native string carrier", [](DRW_Field& field) {
             field.m_value.m_formatFlags = 4;
             field.m_value.m_dataType = 4;
             field.m_value.m_dataSize = 2u;
             field.m_value.m_rawData = {0u, 0u};
             field.m_value.m_value.addString(1, "");
         }},
        {"kGeneral without a DXF-defined type mapping", [](DRW_Field& field) {
             DRW_CadValue& value = field.m_value;
             value.m_formatFlags = 0;
             value.m_dataType = 512;
             value.m_dataSize = 4;
             value.m_rawData = {0xA1u, 0xB2u, 0xC3u, 0xD4u};
             value.m_value.addBinary(310, value.m_rawData);
             value.m_unitType = 1;
             value.m_formatString = "0.0";
             value.m_valueString = "42.5";
         }},
        {"non-finite scalar", [](DRW_Field& field) {
             field.m_value.m_dataType = 2;
             field.m_value.m_value.addDouble(
                 140, std::numeric_limits<double>::quiet_NaN());
         }},
        {"non-finite 3D coordinate", [](DRW_Field& field) {
             field.m_value.m_dataType = 32;
             field.m_value.m_dataSize = 24;
             field.m_value.m_value.addCoord(10, DRW_Coord(
                 1.0, 2.0, std::numeric_limits<double>::infinity()));
         }},
        {"null child string carrier", [](DRW_Field& field) {
             field.m_childValues.emplace_back();
             DRW_CadValue& value = field.m_childValues.back().m_value;
             value.m_dataType = 4;
             value.m_value.addString(1, "child-value");
             value.m_value.content.s = nullptr;
         }},
        {"non-finite child scalar", [](DRW_Field& field) {
             field.m_childValues.emplace_back();
             DRW_CadValue& value = field.m_childValues.back().m_value;
             value.m_dataType = 2;
             value.m_value.addDouble(
                 140, -std::numeric_limits<double>::infinity());
         }},
    };

    for (const bool binary : {false, true}) {
        for (const bool child : {false, true}) {
            DRW_Field field;
            field.handle = 0xA613u;
            field.m_evaluatorId = "ACAD";
            field.m_fieldCode = "UNIT12_CACHE";
            DRW_CadValue* value = &field.m_value;
            if (child) {
                field.m_childValues.emplace_back();
                field.m_childValues.back().m_key = "CHILD";
                value = &field.m_childValues.back().m_value;
            }
            value->m_dataType = 1;
            value->m_value.addInt(91, 42);
            value->m_unitType = 12;
            value->m_valueString = "DWG cache";
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1027;
            writer.binFile = binary;
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterAscii>(&output));
            const bool refused = !writer.writeField(&field) && output.str().empty();
            value->m_valueString.clear();
            const bool retried = writer.writeField(&field)
                && writer.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(output.str(), binary, ended);
            t.expect(refused && retried && ended
                         && std::find(tags.begin(), tags.end(), "94:12") != tags.end(),
                     "FIELD unit-12 cache loss refuses atomically and retries");
        }
        for (const InvalidPayload& control : invalid) {
            DRW_Field field;
            field.handle = 0xA600u;
            control.apply(field);
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1027;
            writer.binFile = binary;
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            const bool written = writer.writeField(&field);
            const std::string label = std::string("FIELD ") + control.name
                + (binary ? " is rejected before Binary output" : " is rejected before ASCII output");
            t.expect(!written && output.str().empty(), label.c_str());
        }
        for (int flags = 0; flags <= 3; ++flags) {
            DRW_Field field;
            field.handle = 0xA610u;
            field.m_evaluatorId = "ACAD";
            field.m_fieldCode = "CADVALUE_FLAG_TRANSPORT";
            field.m_value.m_formatFlags = flags;
            field.m_value.m_dataType = 2;
            if ((flags & 1) == 0)
                field.m_value.m_value.addDouble(140, 42.5);
            field.m_value.m_unitType = 1;
            field.m_value.m_formatString = "0.0";
            field.m_value.m_valueString = "42.5";
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1021;
            writer.binFile = binary;
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterAscii>(&output));
            const bool written = writer.writeField(&field)
                && writer.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(output.str(), binary, ended);
            const auto doubles = std::count(tags.begin(), tags.end(), "140:0x1.54p+5");
            t.expect(written && ended
                         && std::find(tags.begin(), tags.end(), "93:" + std::to_string(flags)) != tags.end()
                         && doubles == ((flags & 1) == 0 ? 1 : 0),
                     "ASCII/Binary FIELD payload follows low format flag bits");
        }

        DRW_Field checksumChild;
        checksumChild.handle = 0xA612u;
        checksumChild.m_evaluatorId = "AcExpr";
        checksumChild.m_fieldCode = "FIELD_CHECKSUM_CHILD_FLAGS2";
        DRW_Field::ChildValue checksumValue;
        checksumValue.m_key = "ACFD_FIELDTEXT_CHECKSUM";
        checksumValue.m_value.m_formatFlags = 2;
        checksumValue.m_value.m_dataType = 2;
        checksumValue.m_value.m_value = DRW_Variant(140, 42.5);
        checksumChild.m_childValues.push_back(checksumValue);
        std::ostringstream checksumChildOutput;
        dxfRW checksumChildWriter("");
        checksumChildWriter.version = DRW::AC1021;
        checksumChildWriter.binFile = binary;
        checksumChildWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&checksumChildOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&checksumChildOutput));
        const bool checksumChildWritten = checksumChildWriter.writeField(
            &checksumChild)
            && checksumChildWriter.writer->writeString(0, "WIRE_END");
        bool checksumChildEnded = false;
        const auto checksumChildTags = numericWireProjection(
            checksumChildOutput.str(), binary, checksumChildEnded);
        t.expect(checksumChildWritten && checksumChildEnded
                     && std::find(checksumChildTags.begin(),
                                  checksumChildTags.end(), "93:2")
                         != checksumChildTags.end()
                     && std::find(checksumChildTags.begin(),
                                  checksumChildTags.end(),
                                  "6:ACFD_FIELDTEXT_CHECKSUM")
                         != checksumChildTags.end()
                     && std::find(checksumChildTags.begin(),
                                  checksumChildTags.end(),
                                  "140:0x1.54p+5")
                         != checksumChildTags.end(),
                 "AC1021 ASCII/Binary FIELD checksum child writes flags=2 and its BD value");

        DRW_Field flaggedDate;
        flaggedDate.handle = 0xA611u;
        flaggedDate.m_evaluatorId = "AcVar";
        flaggedDate.m_fieldCode = "\\AcVar PlotDate";
        flaggedDate.m_value.m_formatFlags = 0x04;
        flaggedDate.m_value.m_dataType = 8;
        flaggedDate.m_value.m_dataSize = 8;
        flaggedDate.m_value.m_rawData = {
            0xD6u, 0x07u, 0x0Cu, 0x00u, 0x02u, 0x00u, 0x05u, 0x00u};
        flaggedDate.m_value.m_value.addBinary(
            310, flaggedDate.m_value.m_rawData);
        flaggedDate.m_value.m_unitType = 0;
        flaggedDate.m_value.m_formatString = "M/d/yyyy";
        flaggedDate.m_value.m_valueString = "12/5/2006";
        flaggedDate.m_valueString = "12/5/2006";
        flaggedDate.m_valueStringLength = 9;
        std::ostringstream flaggedOutput;
        dxfRW flaggedWriter("");
        flaggedWriter.version = DRW::AC1021;
        flaggedWriter.binFile = binary;
        flaggedWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&flaggedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&flaggedOutput));
        const bool flaggedWritten = flaggedWriter.writeField(&flaggedDate)
            && flaggedWriter.writer->writeString(0, "WIRE_END");
        bool flaggedEnded = false;
        const auto flaggedTags = numericWireProjection(
            flaggedOutput.str(), binary, flaggedEnded);
        const auto dateChunks = std::count_if(
            flaggedTags.begin(), flaggedTags.end(),
            [](const std::string& tag) { return tag.rfind("310:", 0) == 0; });
        t.expect(flaggedWritten && flaggedEnded
                     && std::find(flaggedTags.begin(), flaggedTags.end(),
                                  "93:4") != flaggedTags.end()
                     && std::find(flaggedTags.begin(), flaggedTags.end(),
                                  "90:8") != flaggedTags.end()
                     && std::find(flaggedTags.begin(), flaggedTags.end(),
                                  "92:8") != flaggedTags.end()
                     && dateChunks == 1,
                 binary
                     ? "Binary FIELD keeps opaque root flag 4 and type-8 date bytes"
                     : "ASCII FIELD keeps opaque root flag 4 and type-8 date bytes");
    }
}

struct TestDxfRecordIdentity {
    std::uint32_t handle {0};
    std::string recordName;
    std::string sectionName;
    std::uint32_t ownerHandle {0};
    bool hasOwnerHandle {false};
};

std::string normalizeTestDxfName(std::string name) {
    for (char& value : name) {
        const unsigned char byte = static_cast<unsigned char>(value);
        if (byte >= 'a' && byte <= 'z')
            value = static_cast<char>(byte - ('a' - 'A'));
    }
    return name;
}

bool readPublishedDxfRecordInventory(
        const std::filesystem::path& path, bool binary,
        std::vector<TestDxfRecordIdentity>& identities) {
    identities.clear();
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    if (binary) {
        std::array<char, 22> header{};
        input.read(header.data(), static_cast<std::streamsize>(header.size()));
        std::string expected = "AutoCAD Binary DXF\r\n";
        expected.push_back(static_cast<char>(0x1A));
        expected.push_back('\0');
        if (input.gcount() != static_cast<std::streamsize>(header.size())
            || std::string(header.data(), header.size()) != expected)
            return false;
    }
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(std::make_unique<dxfReaderBinary>(&input))
        : std::unique_ptr<dxfReader>(std::make_unique<dxfReaderAscii>(&input));
    std::string currentRecord;
    std::string currentSection;
    bool sectionNamePending = false;
    bool recordHandlePending = false;
    bool recordOwnerPending = false;
    std::size_t ownerApplicationDepth = 0;
    std::size_t currentRecordIndex = 0;
    bool sawEof = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string value = normalizeTestDxfName(reader->getString());
            sectionNamePending = false;
            recordOwnerPending = false;
            ownerApplicationDepth = 0;
            if (value == "SECTION") {
                recordHandlePending = false;
                currentRecord.clear();
                sectionNamePending = true;
            } else if (value == "ENDSEC") {
                recordHandlePending = false;
                currentRecord.clear();
                currentSection.clear();
            } else if (value == "EOF" || value == "ENDTAB") {
                recordHandlePending = false;
                currentRecord.clear();
                sawEof = sawEof || value == "EOF";
            } else {
                currentRecord = value;
                recordHandlePending = true;
            }
        } else if (sectionNamePending && code == 2) {
            currentSection = normalizeTestDxfName(reader->getString());
            sectionNamePending = false;
        } else if (recordHandlePending && (code == 5 || code == 105)) {
            const std::uint32_t handle = reader->getHandleString();
            if (handle == 0 || currentRecord.empty())
                return false;
            identities.push_back(
                {handle, currentRecord, currentSection});
            currentRecordIndex = identities.size() - 1u;
            recordHandlePending = false;
            recordOwnerPending = true;
        } else if (recordOwnerPending && code == 102) {
            const auto value = reader->getString();
            if (!value.empty() && value.front() == '{')
                ++ownerApplicationDepth;
            else if (value == "}" && ownerApplicationDepth != 0)
                --ownerApplicationDepth;
        } else if (recordOwnerPending && code == 100 && ownerApplicationDepth == 0) {
            recordOwnerPending = false;
        } else if (recordOwnerPending && code == 330 && ownerApplicationDepth == 0) {
            if (currentRecordIndex >= identities.size())
                return false;
            identities[currentRecordIndex].ownerHandle =
                reader->getHandleString();
            identities[currentRecordIndex].hasOwnerHandle = true;
            recordOwnerPending = false;
        }
    }
    if (!sawEof)
        return false;
    std::sort(identities.begin(), identities.end(),
        [](const TestDxfRecordIdentity& left,
           const TestDxfRecordIdentity& right) {
            if (left.handle != right.handle)
                return left.handle < right.handle;
            if (left.recordName != right.recordName)
                return left.recordName < right.recordName;
            return left.sectionName < right.sectionName;
        });
    for (std::size_t index = 1; index < identities.size(); ++index) {
        if (identities[index - 1u].handle == identities[index].handle)
            return false;
    }
    return true;
}

bool sameTestDxfRecordInventory(
        const std::vector<TestDxfRecordIdentity>& left,
        const std::vector<TestDxfRecordIdentity>& right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index) {
        if (left[index].handle != right[index].handle
            || left[index].recordName != right[index].recordName
            || left[index].sectionName != right[index].sectionName
            || left[index].hasOwnerHandle != right[index].hasOwnerHandle
            || left[index].ownerHandle != right[index].ownerHandle)
            return false;
    }
    return true;
}

void testStandardObjectWireComparison(TestContext& t) {
    using namespace dx_standard_output;
    DRW_Dictionary dictionary;
    dictionary.handle = 0xA500u; dictionary.parentHandle = 0xCu;
    dictionary.hardOwner = 0; dictionary.cloning = 0;
    dictionary.m_entries = {{"FIRST", 0xA510u, DRW_Dictionary::Entry::DxfHandleCode::SoftOwner},
        {"SECOND", 0xA511u, DRW_Dictionary::Entry::DxfHandleCode::HardOwner}};
    DRW_Group group;
    group.handle = 0xA501u; group.parentHandle = 0xA500u;
    group.m_description = "caf\xC3\xA9 group";
    group.m_entityHandles = {0xA510u, 0xA511u};
    DRW_XRecord xrecord;
    xrecord.handle = 0xA502u; xrecord.parentHandle = 0xA500u;
    xrecord.m_dataEntries = {DRW_Variant(1, "seed"), DRW_Variant(90, 77),
        DRW_Variant(330, std::uint64_t(0xA510u)), DRW_Variant(320, std::uint64_t(0xBEEFu)),
        DRW_Variant(310, std::vector<std::uint8_t>{0x13u, 0xA5u}),
        DRW_Variant(10, DRW_Coord(1.25, 2.5, 3.75))};
    for (DRW_TableEntry* source : {static_cast<DRW_TableEntry*>(&dictionary),
            static_cast<DRW_TableEntry*>(&group), static_cast<DRW_TableEntry*>(&xrecord)}) {
        source->reactorHandles = {0xA520u}; source->xDictHandle = 0xA521u;
        source->setDwgCommonObjectState(1, 0, false);
        source->setDwgCommonLinkTailValidated(true);
        source->appData = {{DRW_Variant(102, "APP_META"), DRW_Variant(1070, 7), DRW_Variant(102, "}")}};
        (void)source->addExtData(std::make_unique<DRW_Variant>(1001, "APP"));
        (void)source->addExtData(std::make_unique<DRW_Variant>(1000, "caf\xC3\xA9 value"));
        (void)source->addExtData(std::make_unique<DRW_Variant>(1005, "A510"));
        (void)source->addExtData(std::make_unique<DRW_Variant>(1004, std::vector<std::uint8_t>{0x13u, 0xA5u}));
        (void)source->addExtData(std::make_unique<DRW_Variant>(1011, DRW_Coord(7.0, 8.0, 9.0)));
    }
    auto mapper = [](std::uint32_t source, std::uint32_t& output) {
        output = source == 0u ? 0u : source + 0x10000u; return true;
    };
    const auto mapped = [](std::uint32_t source) { return source == 0u ? 0u : source + 0x10000u; };
    const auto hex = [](std::uint32_t value) { std::ostringstream result; result << std::hex << value; return result.str(); };
    unsigned cases = 0;
    for (const auto version : {DRW::AC1018, DRW::AC1032}) for (const bool binary : {false, true}) {
      for (const auto kind : {Family::Dictionary, Family::Group, Family::Xrecord}) {
       for (unsigned fault = 0; fault < 16u; ++fault) {
        const DRW_TableEntry& source = kind == Family::Dictionary ? static_cast<const DRW_TableEntry&>(dictionary)
            : kind == Family::Group ? static_cast<const DRW_TableEntry&>(group) : static_cast<const DRW_TableEntry&>(xrecord);
        std::ostringstream stream(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer;
        if (binary) writer = std::make_unique<dxfWriterBinary>(&stream);
        else writer = std::make_unique<dxfWriterAscii>(&stream);
        writer->setVersion(version == DRW::AC1018 ? "AC1018" : "AC1032", true);
        writer->setCodePage("ANSI_1252");
        writer->writeString(0, kind == Family::Dictionary ? "DICTIONARY" : kind == Family::Group ? "GROUP" : "XRECORD");
        writer->writeString(5, hex(mapped(source.handle) + (fault == 2u ? 1u : 0u)));
        writer->writeString(102, "{ACAD_REACTORS");
        writer->writeString(330, hex(mapped(source.reactorHandles.front()) + (fault == 11u ? 1u : 0u)));
        if (fault == 12u) writer->writeInt16(1070, 9);
        writer->writeString(102, "}");
        writer->writeString(102, "{ACAD_XDICTIONARY"); writer->writeString(360, hex(mapped(source.xDictHandle))); writer->writeString(102, "}");
        writer->writeString(102, "{APP_META"); writer->writeInt16(1070, fault == 13u ? 8 : 7); writer->writeString(102, "}");
        writer->writeString(330, hex(mapped(source.parentHandle) + (fault == 1u ? 1u : 0u)));
        writer->writeString(100, fault == 4u ? "WrongSubclass" : kind == Family::Dictionary ? "AcDbDictionary" : kind == Family::Group ? "AcDbGroup" : "AcDbXrecord");
        if (fault == 3u) writer->writeString(6, "unmodeled-extra");
        if (kind == Family::Dictionary) {
            if (fault != 5u) writer->writeInt16(280, 0);
            writer->writeInt16(281, 0);
            if (fault == 6u) writer->writeInt16(281, 0);
            for (unsigned index = 0; index < (fault == 9u ? 1u : 2u); ++index) {
                const auto& entry = dictionary.m_entries[fault == 10u ? 1u - index : index];
                writer->writeUtf8String(3, fault == 7u && index == 0u ? "RENAMED" : entry.m_name);
                writer->writeString(static_cast<int>(entry.m_dxfHandleCode), hex(mapped(entry.m_handle) + (fault == 8u && index == 0u ? 1u : 0u)));
            }
        } else if (kind == Family::Group) {
            writer->writeUtf8String(300, fault == 7u ? "changed" : group.m_description);
            writer->writeInt16(70, 0);
            if (fault != 5u) writer->writeInt16(71, 1);
            if (fault == 6u) writer->writeInt16(71, 1);
            for (unsigned index = 0; index < (fault == 9u ? 1u : 2u); ++index)
                writer->writeString(340, hex(mapped(group.m_entityHandles[fault == 10u ? 1u - index : index]) + (fault == 8u && index == 0u ? 1u : 0u)));
        } else {
            if (fault != 5u) writer->writeInt16(280, 0);
            if (fault == 6u) writer->writeInt16(280, 0);
            if (fault == 10u) writer->writeInt32(90, 77);
            writer->writeUtf8String(1, fault == 7u ? "changed" : "seed");
            if (fault != 10u) writer->writeInt32(90, 77);
            writer->writeString(330, hex(mapped(0xA510u) + (fault == 8u ? 1u : 0u)));
            writer->writeString(320, "BEEF");
            writer->writeString(310, fault == 14u ? "13A6" : "13A5");
            writer->writeDouble(10, 1.25); writer->writeDouble(20, 2.5);
            if (fault != 9u) writer->writeDouble(30, 3.75);
        }
        writer->writeUtf8String(1001, "APP");
        writer->writeUtf8String(1000, fault == 14u ? "changed" : "caf\xC3\xA9 value");
        writer->writeString(1005, hex(mapped(0xA510u)));
        writer->writeString(1004, "13A5");
        writer->writeDouble(1011, 7.0); writer->writeDouble(1021, 8.0); writer->writeDouble(1031, 9.0);
        auto bytes = stream.str();
        if (fault == 15u) bytes.resize(bytes.size() / 2u);
        const std::string page = writer->getCodePage();
        const dxfRW::DxfObjectsWriteView view{bytes, version, binary, page, dxfRW::DxfCompatibilityProfile::StandaloneSafe};
        Decoder decoder(view);
        bool matched = false;
        const bool scanned = inspect(view, [&](const Shape& shape, std::string_view body) {
            if (!shape.complete()) return true;
            std::vector<std::uint32_t> references;
            const auto compare = [&](const auto& actual) {
                using Record = std::decay_t<decltype(actual)>;
                const auto& original = static_cast<const Record&>(source);
                matched = equal(original, actual, mapper, references); return true;
            };
            if (kind == Family::Dictionary) return decoder.decodeRecord<DRW_Dictionary>(body, compare);
            if (kind == Family::Group) return decoder.decodeRecord<DRW_Group>(body, compare);
            return decoder.decodeRecord<DRW_XRecord>(body, compare);
        });
        if ((scanned && matched) != (fault == 0u)) {
            std::cerr << "Wire comparison kind=" << static_cast<int>(kind) << " fault=" << fault
                      << " binary=" << binary << " version=" << static_cast<int>(version) << '\n';
            t.expect(false, "Actual-byte comparison rejects changed/missing/defaulted/unmodeled fields and edges");
        }
        ++cases;
       }
      }
    }
    {
        std::vector<std::uint32_t> references;
        DRW_Variant plain(90, 7), color(plain);
        color.setDwgCmColor({});
        DRW_Variant layer(1003, "LAYER"), decodedLayer(1003, "LAYER");
        layer.setDwgRawLayerReference(0xA510u, DRW::AC1021);
        t.expect(!valueEqual(color, plain, mapper, references)
                     && !valueEqual(layer, decodedLayer, mapper, references),
                 "Unmodeled CMC and source layer-ID metadata cannot become full preservation from matching scalar/text");
        const DRW_Variant binary(1004, std::vector<std::uint8_t>{0x13u, 0xA5u});
        for (const auto text : {"13A5", "13a5", "13A6", "13A", "13AZ", "13A500", ""}) {
            const DRW_Variant physical(1004, text);
            t.expect(valueEqual(binary, physical, mapper, references)
                         == (std::string_view(text) == "13A5" || std::string_view(text) == "13a5"),
                     "EED binary comparison permits only exact byte-equivalent complete hex chunks");
        }
    }
    std::cout << "Standard OBJECTS generated wire-comparison cells=" << cases << '\n';
}

void testDxfObjectsWriteInspection(TestContext& t) {
    class Interface final : public dx_iface {
    public:
        Interface() { cData = &data; currentBlock = data.mBlock; }
        void writeHeader(DRW_Header& header) override {
            header.vars.clear();
            header.vars["$DWGCODEPAGE"] = new DRW_Variant(3, std::string("ANSI_1252"));
        }
        void writeObjects() override {
            DRW_XRecord record;
            record.handle = 0xA770u; record.parentHandle = 0xCu;
            record.m_values.emplace_back(1, "OBJECTS_INSPECTION_SENTINEL");
            (void)dxfW->writeXRecord(&record);
        }
        bool finalizeDxfWrite() override {
            if (!dx_iface::finalizeDxfWrite() || rejectFinalization) return false;
            if (writeAtFinalization) {
                DRW_Line line;
                (void)dxfW->writeLine(&line);
            }
            return true;
        }
        dx_data data;
        bool rejectFinalization{false}, writeAtFinalization{false};
    } iface;
    const auto path = std::filesystem::temp_directory_path() / ("libdxfrw-objects-inspection-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove(path, ignored); }
    } cleanup{path};
    dxfRW codec(path.string().c_str()); iface.dxfW = &codec;
    codec.setDxfWriteRecordInventoryEnabled(true);
    for (const auto version : {DRW::AC1014, DRW::AC1015, DRW::AC1018,
            DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
      for (const bool binary : {false, true}) {
        unsigned calls = 0;
        std::string staged;
        t.expect(codec.setDxfObjectsWriteInspector([&](const auto& view) {
            ++calls;
            staged.assign(view.bytes);
            unsigned dictionaries = 0, xrecords = 0;
            const bool scanned = dx_standard_output::inspect(view, [&](const auto& shape, std::string_view) {
                dictionaries += shape.kind == dx_standard_output::Family::Dictionary;
                xrecords += shape.kind == dx_standard_output::Family::Xrecord;
                return true;
            });
            return scanned && view.version == version && view.binary == binary && !view.codePage.empty()
                && view.compatibilityProfile == dxfRW::DxfCompatibilityProfile::StandaloneSafe
                && dictionaries == 2u && xrecords == 1u;
        }), "OBJECTS inspection installs before write");
        const bool wrote = codec.write(&iface, version, binary);
        std::ifstream input(path, std::ios::binary);
        const std::string published((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        input.close();
        t.expect(wrote && calls == 1u && !staged.empty() && published.find(staged) != std::string::npos,
                 "Inspector sees the exact published OBJECTS bytes and actual version/encoding profile");
      }
    }
    for (const bool binary : {false, true}) {
      for (unsigned fault = 0; fault < 6u; ++fault) {
        const std::string sentinel = "OBJECTS_INSPECTOR_DESTINATION_UNCHANGED";
        { std::ofstream previous(path, std::ios::binary); previous << sentinel; }
        unsigned calls = 0;
        iface.rejectFinalization = fault == 4u;
        iface.writeAtFinalization = fault == 5u;
        codec.setDxfObjectsWriteInspector([&](const auto&) {
            ++calls;
            if (fault == 0u) return false;
            if (fault == 1u) throw std::runtime_error("inspection failure control");
            if (fault == 2u) (void)codec.setDxfObjectsWriteInspector({});
            if (fault == 3u) { DRW_Line line; (void)codec.writeLine(&line); }
            return true;
        });
        const bool wrote = codec.write(&iface, DRW::AC1032, binary);
        std::ifstream input(path, std::ios::binary);
        const std::string retained((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        input.close();
        t.expect(!wrote && calls == 1u && retained == sentinel
                     && codec.getWritingContext()->sourceHandleToWrittenObjectMap.empty(),
                 "Inspection veto/throw/mutation or later finalization failure retracts bytes and identities");
        iface.rejectFinalization = iface.writeAtFinalization = false;
        calls = 0;
        t.expect(codec.setDxfObjectsWriteInspector([&](const auto&) { ++calls; return true; })
                     && codec.write(&iface, DRW::AC1032, binary) && calls == 1u,
                 "Same-codec retry recovers after failed inspection/publication phase");
      }
    }
    unsigned r12Calls = 0;
    dxfRW r12(path.string().c_str());
    ProfileProbeInterface r12Iface;
    r12Iface.dxfW = &r12;
    r12.setDxfObjectsWriteInspector([&](const auto&) { ++r12Calls; return true; });
    t.expect(r12.write(&r12Iface, DRW::AC1009, false) && r12Calls == 0u,
             "Targets without OBJECTS do not fabricate an inspection callback");
    codec.setDxfObjectsWriteInspector({});
    t.expect(codec.write(&iface, DRW::AC1032, false), "Empty inspector preserves ordinary authored writing");
    std::cout << "OBJECTS inspector profile cells=14 atomic refusal/retry cells=12\n";
}
}
