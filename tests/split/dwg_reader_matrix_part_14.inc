#line 26404 "tests/dwg_reader_matrix_tests.cpp"
namespace {
void testJournalledSharedCompoundChildrenForType(TestContext& t, bool insert) {
    constexpr std::uint32_t record = 0x940u, block = 0x941u,
        a = 0x942u, va = 0x943u, sa = 0x944u, b = 0x945u,
        vb = 0x946u, sb = 0x947u, c = 0x948u, vc = 0x949u,
        sc = 0x94au, line = 0x94bu, endBlock = 0x94cu;
    for (const bool model : {false, true}) {
        for (const bool sharedSequence : {false, true}) {
            for (const bool bFirst : {false, true}) {
              for (const bool childrenFirst : {false, true}) {
                const std::uint32_t owner = model ? DRW::NoHandle : record;
                JournalBlockWriter begin, finish;
                begin.handle = block;
                begin.parentHandle = owner;
                begin.name = model ? "*Model_Space" : "SHARED_COMPOUND_CHILD";
                begin.color = DRW::ColorByLayer;
                begin.setLayer(0x12u);
                finish.handle = endBlock;
                finish.parentHandle = owner;
                finish.color = DRW::ColorByLayer;
                finish.setLayer(0x12u);
                finish.name = "";
                finish.setIsEnd(true);
                const auto parentFrame = [owner, insert](std::uint32_t parent,
                    std::uint32_t childHandle, std::uint32_t sequence) {
                    if (insert) {
                        JournalInsertWriter value;
                        value.handle = parent;
                        value.parentHandle = owner;
                        value.setType();
                        dwgHandle ref;
                        ref.ref = childHandle;
                        value.attribHandles.push_back(ref);
                        value.seqendH.ref = sequence;
                        return journalFrame(value);
                    }
                    JournalEntityWriter<DRW_Polyline> value;
                    value.handle = parent;
                    value.parentHandle = owner;
                    DRW_Vertex child;
                    child.handle = childHandle;
                    child.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
                    value.addVertex(child);
                    value.setDwgSeqEndHandle(sequence);
                    return journalFrame(value);
                };
                const auto childFrame = [insert](std::uint32_t handle, std::uint32_t parent) {
                    if (insert) {
                        JournalEntityWriter<DRW_Attrib> value;
                        value.handle = handle;
                        value.parentHandle = parent;
                        value.text = "value";
                        value.tag = "TAG";
                        value.height = 1.0;
                        return journalFrame(value);
                    }
                    JournalEntityWriter<DRW_Vertex> value;
                    value.handle = handle;
                    value.parentHandle = parent;
                    value.basePoint = DRW_Coord(1, 2, 0);
                    value.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
                    return journalFrame(value);
                };
                const auto sequence = [](std::uint32_t handle, std::uint32_t parent) {
                    JournalEntityWriter<DRW_SeqEnd> value;
                    value.handle = handle;
                    value.parentHandle = parent;
                    return journalFrame(value);
                };
                JournalEntityWriter<DRW_Line> lineWriter;
                lineWriter.handle = line;
                lineWriter.parentHandle = owner;
                lineWriter.basePoint = DRW_Coord(1, 2, 0);
                lineWriter.secPoint = DRW_Coord(3, 4, 0);
                std::vector<JournalFrame> frames{{record, {0u}}, {block, journalFrame(begin)},
                    {a, parentFrame(a, va, sa)}, {va, childFrame(va, a)}, {sa, sequence(sa, a)},
                    {b, parentFrame(b, sharedSequence ? vb : va, sharedSequence ? sa : sb)}};
                std::vector<std::uint32_t> rejected{a, va, sa, b};
                if (sharedSequence) {
                    frames.push_back({vb, childFrame(vb, b)});
                    rejected.push_back(vb);
                } else {
                    frames.push_back({sb, sequence(sb, b)});
                    rejected.push_back(sb);
                }
                frames.push_back({c, parentFrame(c, vc, sc)});
                frames.push_back({vc, childFrame(vc, c)});
                frames.push_back({sc, sequence(sc, c)});
                frames.push_back({line, journalFrame(lineWriter)});
                frames.push_back({endBlock, journalFrame(finish)});
                std::vector<std::uint32_t> order;
                const auto appendGroup = [&](std::uint32_t parent,
                                             std::vector<std::uint32_t> children) {
                    if (!childrenFirst) order.push_back(parent);
                    order.insert(order.end(), children.begin(), children.end());
                    if (childrenFirst) order.push_back(parent);
                };
                const auto appendA = [&] { appendGroup(a, {va, sa}); };
                const auto appendB = [&] { appendGroup(b, {sharedSequence ? vb : sb}); };
                if (childrenFirst) {
                    if (bFirst) { appendB(); appendA(); }
                    else { appendA(); appendB(); }
                    appendGroup(c, {vc, sc});
                } else {
                    order = bFirst ? std::vector<std::uint32_t>{b, a, c}
                                   : std::vector<std::uint32_t>{a, b, c};
                    for (const auto handle : {va, sa, sharedSequence ? vb : sb, vc, sc})
                        order.push_back(handle);
                }
                order.push_back(line);
                std::vector<std::uint8_t> bytes;
                auto map = journalHandleMap(frames, bytes);
                JournalIsolationReader reader;
                JournalIsolationSink sink, sweep;
                const bool read = !map.empty() && reader.run(bytes, map, record, block,
                    endBlock, begin.name, order, true, sink, sweep);
                const std::string kind = insert ? "insert" : "polyline";
                std::vector<std::string> expected{"block"};
                if (model) expected.push_back("endBlock");
                if (insert && !bFirst) expected.push_back(kind);
                expected.push_back(kind);
                expected.push_back("line");
                if (!model) expected.push_back("endBlock");
                std::vector<std::uint32_t> parents{c};
                std::vector<std::uint32_t> accepted{c, vc, sc, line};
                if (insert && !bFirst) {
                    rejected = {b, sharedSequence ? vb : sb};
                    parents.insert(parents.begin(), a);
                    accepted.insert(accepted.end(), {a, va, sa});
                }
                const bool matches = read && sink.callbacks == expected && sink.parents == parents
                    && sink.childCounts == std::vector<std::size_t>(parents.size(), 1u)
                    && sink.lines == std::vector<std::uint32_t>{line} && sink.reachabilities == 0u
                    && sweep.callbacks.empty() && reader.publishedExactly(rejected, accepted);
                t.expect(matches, std::string(insert ? "INSERT" : "POLYLINE")
                    + (model ? " model" : " named") + (sharedSequence ? " sequence" : " child")
                    + (bFirst ? " B first" : " A first")
                    + (childrenFirst ? " children first" : " parents first"));
              }
            }
        }
    }
}
void testJournalledSharedCompoundChildren(TestContext& t) {
    testJournalledSharedCompoundChildrenForType(t, false);
    testJournalledSharedCompoundChildrenForType(t, true);
}
void testJournalledUndeclaredInsertChild(TestContext& t) {
    constexpr std::uint32_t record = 0x960u, block = 0x961u, parent = 0x962u,
        attribute = 0x963u, extra = 0x964u, sequence = 0x965u,
        line = 0x966u, endBlock = 0x967u;
    for (const bool extraSequence : {false, true}) {
      for (const bool model : {false, true}) {
        for (const bool childrenFirst : {false, true}) {
            const std::uint32_t owner = model ? DRW::NoHandle : record;
            JournalBlockWriter begin, finish;
            begin.handle = block;
            begin.parentHandle = owner;
            begin.name = model ? "*Model_Space" : "UNDECLARED_ATTRIBUTE";
            begin.color = DRW::ColorByLayer;
            begin.setLayer(0x12u);
            finish.handle = endBlock;
            finish.parentHandle = owner;
            finish.color = DRW::ColorByLayer;
            finish.setLayer(0x12u);
            finish.name = "";
            finish.setIsEnd(true);
            JournalInsertWriter insert;
            insert.handle = parent;
            insert.parentHandle = owner;
            insert.setType();
            dwgHandle ref;
            ref.ref = attribute;
            insert.attribHandles.push_back(ref);
            insert.seqendH.ref = sequence;
            const auto makeAttribute = [](std::uint32_t handle, std::uint32_t ownerHandle) {
                JournalEntityWriter<DRW_Attrib> value;
                value.handle = handle;
                value.parentHandle = ownerHandle;
                value.text = "value";
                value.tag = "TAG";
                value.height = 1.0;
                return journalFrame(value);
            };
            JournalEntityWriter<DRW_SeqEnd> seq;
            seq.handle = sequence;
            seq.parentHandle = parent;
            JournalEntityWriter<DRW_SeqEnd> extraSeq;
            extraSeq.handle = extra;
            extraSeq.parentHandle = parent;
            JournalEntityWriter<DRW_Line> lineWriter;
            lineWriter.handle = line;
            lineWriter.parentHandle = owner;
            lineWriter.basePoint = DRW_Coord(1, 2, 0);
            lineWriter.secPoint = DRW_Coord(3, 4, 0);
            const std::vector<JournalFrame> frames{{record, {0u}}, {block, journalFrame(begin)},
                {parent, journalFrame(insert)}, {attribute, makeAttribute(attribute, parent)},
                {extra, extraSequence ? journalFrame(extraSeq) : makeAttribute(extra, parent)},
                {sequence, journalFrame(seq)},
                {line, journalFrame(lineWriter)}, {endBlock, journalFrame(finish)}};
            const std::vector<std::uint32_t> order = childrenFirst
                ? std::vector<std::uint32_t>{attribute, sequence, parent, line}
                : std::vector<std::uint32_t>{parent, line};
            std::vector<std::uint8_t> bytes;
            auto map = journalHandleMap(frames, bytes);
            JournalIsolationReader reader;
            JournalIsolationSink sink, sweep;
            const bool read = !map.empty() && reader.run(bytes, map, record, block,
                endBlock, begin.name, order, true, sink, sweep, false, true,
                extraSequence ? 0u : 1u);
            std::vector<std::string> expected{"block"};
            if (model) expected.push_back("endBlock");
            expected.push_back("insert");
            expected.push_back("line");
            if (!model) expected.push_back("endBlock");
            const std::string label = extraSequence ? "undeclared SEQEND" : "undeclared ATTRIB";
            t.expect(read, label + " leaves a contained sweep failure and no staged state");
            t.expect(sink.callbacks == expected && sweep.callbacks.empty(),
                label + " preserves callback order");
            t.expect(sink.parents == std::vector<std::uint32_t>{parent}
                && sink.childCounts == std::vector<std::size_t>{1u}
                && sink.insertAttributes == std::vector<std::uint32_t>{attribute}
                && sink.lines == std::vector<std::uint32_t>{line},
                label + " preserves the declared attribute and independent LINE");
            t.expect(reader.quarantinedWithoutPublication(extra),
                label + " is quarantined without publication");
            t.expect(reader.publishedExactly({extra}, {parent, attribute, sequence, line}),
                label + " preserves the declared frame receipts");
        }
      }
    }
}

void testJournalledInsertForeignEntity(TestContext& t) {
    constexpr std::uint32_t record = 0x950u, block = 0x951u, parent = 0x952u,
        attribute = 0x953u, sequence = 0x954u, line = 0x955u, endBlock = 0x956u;
    for (const bool model : {false, true}) {
        for (const bool foreignSequence : {false, true}) {
          for (const bool lineFirst : {false, true}) {
            const std::uint32_t owner = model ? DRW::NoHandle : record;
            JournalBlockWriter begin, finish;
            begin.handle = block;
            begin.parentHandle = owner;
            begin.name = model ? "*Model_Space" : "FOREIGN_INSERT_CHILD";
            begin.color = DRW::ColorByLayer;
            begin.setLayer(0x12u);
            finish.handle = endBlock;
            finish.parentHandle = owner;
            finish.color = DRW::ColorByLayer;
            finish.setLayer(0x12u);
            finish.name = "";
            finish.setIsEnd(true);
            JournalInsertWriter insert;
            insert.handle = parent;
            insert.parentHandle = owner;
            insert.setType();
            dwgHandle ref;
            ref.ref = foreignSequence ? attribute : line;
            insert.attribHandles.push_back(ref);
            insert.seqendH.ref = foreignSequence ? line : sequence;
            JournalEntityWriter<DRW_Attrib> attr;
            attr.handle = attribute;
            attr.parentHandle = parent;
            attr.text = "value";
            attr.tag = "TAG";
            attr.height = 1.0;
            JournalEntityWriter<DRW_SeqEnd> seq;
            seq.handle = sequence;
            seq.parentHandle = parent;
            JournalEntityWriter<DRW_Line> lineWriter;
            lineWriter.handle = line;
            lineWriter.parentHandle = owner;
            lineWriter.basePoint = DRW_Coord(1, 2, 0);
            lineWriter.secPoint = DRW_Coord(3, 4, 0);
            const auto child = foreignSequence ? attribute : sequence;
            std::vector<JournalFrame> frames{{record, {0u}}, {block, journalFrame(begin)},
                {parent, journalFrame(insert)}};
            frames.push_back({child, foreignSequence ? journalFrame(attr) : journalFrame(seq)});
            frames.push_back({line, journalFrame(lineWriter)});
            frames.push_back({endBlock, journalFrame(finish)});
            std::vector<std::uint8_t> bytes;
            auto map = journalHandleMap(frames, bytes);
            JournalIsolationReader reader;
            JournalIsolationSink sink, sweep;
            const std::vector<std::uint32_t> order = lineFirst
                ? std::vector<std::uint32_t>{line, parent, child}
                : std::vector<std::uint32_t>{parent, child, line};
            const bool read = !map.empty() && reader.run(bytes, map, record, block,
                endBlock, begin.name, order, true, sink, sweep);
            const std::vector<std::string> expected = model
                ? std::vector<std::string>{"block", "endBlock", "line"}
                : std::vector<std::string>{"block", "line", "endBlock"};
            t.expect(read && sink.callbacks == expected && sink.parents.empty()
                && sink.lines == std::vector<std::uint32_t>{line} && sweep.callbacks.empty()
                && reader.publishedExactly({parent, child}, {line}),
                foreignSequence ? "INSERT sequence cannot consume LINE" : "INSERT attribute cannot consume LINE");
          }
        }
    }
}
void testJournalledCompoundSelfReference(TestContext& t) {
    constexpr std::uint32_t record = 0x930u, block = 0x931u, before = 0x932u,
        parent = 0x933u, child = 0x934u, sequence = 0x935u,
        other = 0x936u, otherSequence = 0x937u, after = 0x938u,
        endBlock = 0x939u;
    for (const bool insert : {false, true}) {
        for (const bool model : {false, true}) {
            for (const bool selfSequence : {false, true}) {
                for (const bool shared : {false, true}) {
                    if (insert && shared)
                        continue;
                    const std::uint32_t owner = model ? DRW::NoHandle : record;
                    JournalBlockWriter begin, finish;
                    begin.handle = block;
                    begin.parentHandle = owner;
                    begin.name = model ? "*Model_Space" : "SELF_REFERENCE";
                    begin.color = DRW::ColorByLayer;
                    begin.setLayer(0x12u);
                    finish.handle = endBlock;
                    finish.parentHandle = owner;
                    finish.color = DRW::ColorByLayer;
                    finish.setLayer(0x12u);
                    finish.name = "";
                    finish.setIsEnd(true);
                    const auto lineFrame = [owner](std::uint32_t handle) {
                        JournalEntityWriter<DRW_Line> value;
                        value.handle = handle;
                        value.parentHandle = owner;
                        value.basePoint = DRW_Coord(1, 2, 0);
                        value.secPoint = DRW_Coord(3, 4, 0);
                        return journalFrame(value);
                    };
                    const auto parentFrame = [insert, owner](std::uint32_t handle,
                        const std::vector<std::uint32_t>& children, std::uint32_t seq) {
                        if (insert) {
                            JournalInsertWriter value;
                            value.handle = handle;
                            value.parentHandle = owner;
                            value.setType();
                            for (const auto h : children) {
                                dwgHandle ref;
                                ref.ref = h;
                                value.attribHandles.push_back(ref);
                            }
                            value.seqendH.ref = seq;
                            return journalFrame(value);
                        }
                        JournalEntityWriter<DRW_Polyline> value;
                        value.handle = handle;
                        value.parentHandle = owner;
                        for (const auto h : children) {
                            DRW_Vertex vertex;
                            vertex.handle = h;
                            vertex.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
                            value.addVertex(vertex);
                        }
                        value.setDwgSeqEndHandle(seq);
                        return journalFrame(value);
                    };
                    std::vector<JournalFrame> frames{{record, {0u}},
                        {block, journalFrame(begin)}, {before, lineFrame(before)},
                        {parent, parentFrame(parent, selfSequence
                            ? std::vector<std::uint32_t>{child}
                            : std::vector<std::uint32_t>{child, parent},
                            selfSequence ? parent : sequence)}};
                    if (insert) {
                        JournalEntityWriter<DRW_Attrib> value;
                        value.handle = child;
                        value.parentHandle = parent;
                        value.text = "value";
                        value.tag = "TAG";
                        value.height = 1.0;
                        frames.push_back({child, journalFrame(value)});
                    } else {
                        JournalEntityWriter<DRW_Vertex> value;
                        value.handle = child;
                        value.parentHandle = parent;
                        value.basePoint = DRW_Coord(1, 2, 0);
                        value.setDwgSubtype(DRW_Vertex::DwgSubtype::Vertex2D);
                        frames.push_back({child, journalFrame(value)});
                    }
                    const auto seqFrame = [](std::uint32_t handle, std::uint32_t ownerHandle) {
                        JournalEntityWriter<DRW_SeqEnd> value;
                        value.handle = handle;
                        value.parentHandle = ownerHandle;
                        return journalFrame(value);
                    };
                    std::vector<std::uint32_t> order{before, parent, child};
                    std::vector<std::uint32_t> rejected{parent, child};
                    if (!selfSequence) {
                        frames.push_back({sequence, seqFrame(sequence, parent)});
                        order.push_back(sequence);
                        rejected.push_back(sequence);
                    }
                    if (shared) {
                        frames.push_back({other, parentFrame(other, {child}, otherSequence)});
                        frames.push_back({otherSequence, seqFrame(otherSequence, other)});
                        order.push_back(other);
                        order.push_back(otherSequence);
                        rejected.push_back(other);
                        rejected.push_back(otherSequence);
                    }
                    frames.push_back({after, lineFrame(after)});
                    frames.push_back({endBlock, journalFrame(finish)});
                    order.push_back(after);
                    std::vector<std::uint8_t> bytes;
                    auto map = journalHandleMap(frames, bytes);
                    JournalIsolationReader reader;
                    JournalIsolationSink sink, sweep;
                    if (!map.empty())
                        (void)reader.run(bytes, map, record, block, endBlock,
                            begin.name, order, true, sink, sweep, true);
                    const std::string label = std::string(insert ? "INSERT" : "POLYLINE")
                        + (model ? " model" : " named")
                        + (selfSequence ? " self SEQEND" : " self child")
                        + (shared ? " shared" : "");
                    t.expect(!map.empty() && !reader.blocksResult && sink.callbacks.empty()
                        && reader.publishedExactly(rejected, {}),
                        label + " fails structurally without publishing the block");
                }
            }
        }
    }
}
int runR2007PageCrcDiagnostic(const std::string& path,
                              const std::string& sectionName,
                              std::uint64_t pageId) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        std::cerr << "cannot open AC1021 sample: " << path << '\n';
        return 2;
    }
    std::vector<std::uint8_t> fileBytes(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    if (fileBytes.empty()) {
        std::cerr << "empty AC1021 sample: " << path << '\n';
        return 2;
    }

    R21DataPageDecodeProbe reader(fileBytes);
    if (!reader.readSections()) {
        std::cerr << "failed to parse AC1021 file/section maps\n";
        return 2;
    }
    const dwgSectionInfo* section = reader.findSection(sectionName);
    if (section == nullptr) {
        std::cerr << "section not found: " << sectionName << '\n';
        return 2;
    }
    const auto pageIt = section->pages.find(static_cast<std::uint32_t>(pageId));
    if (pageIt == section->pages.end()) {
        std::cerr << "page not found: " << pageId << '\n';
        return 2;
    }
    const dwgPageInfo& page = pageIt->second;
    if (page.address > fileBytes.size()
        || page.size > fileBytes.size() - static_cast<std::size_t>(page.address)
        || page.cSize > page.size) {
        std::cerr << "invalid selected page bounds\n";
        return 2;
    }

    std::uint64_t alignedSize = 0u;
    if (!dwgSafety::alignUp8(page.cSize, alignedSize)) {
        std::cerr << "invalid page compressed-size alignment\n";
        return 2;
    }
    std::uint64_t chunksNumerator = 0u;
    if (!dwgSafety::add(alignedSize, 250u, chunksNumerator)) {
        std::cerr << "invalid page RS block count\n";
        return 2;
    }
    const std::uint64_t chunks64 = chunksNumerator / 251u;
    if (chunks64 == 0u
        || chunks64 > std::numeric_limits<std::uint32_t>::max()) {
        std::cerr << "invalid page RS block count\n";
        return 2;
    }

    const auto rawBegin = fileBytes.begin()
        + static_cast<std::ptrdiff_t>(page.address);
    std::vector<std::uint8_t> rawPage(
        rawBegin, rawBegin + static_cast<std::ptrdiff_t>(page.size));
    std::vector<std::uint8_t> rsDecoded(page.size, 0u);
    const bool rsDecodedOk = section->compressed == 1u
        ? dwgRSCodec::decode251(rawPage.data(), rsDecoded.data(),
                                static_cast<std::uint32_t>(chunks64))
        : section->compressed == 4u
            ? dwgRSCodec::decode251I(rawPage.data(), rsDecoded.data(),
                                     static_cast<std::uint32_t>(chunks64))
            : false;
    const std::vector<std::uint8_t> sourceRulePayload = section->compressed == 4u
        ? r2007DeinterleaveReference(
              rawPage.data(), rawPage.size(),
              static_cast<std::uint32_t>(chunks64), 251u)
        : std::vector<std::uint8_t>();
    std::size_t differingPayloadBytes = 0u;
    std::size_t firstDifferingPayloadByte = 0u;
    if (sourceRulePayload.size() >= page.cSize && rsDecodedOk) {
        for (std::size_t index = 0u;
             index < static_cast<std::size_t>(page.cSize); ++index) {
            if (sourceRulePayload[index] != rsDecoded[index]) {
                if (differingPayloadBytes == 0u)
                    firstDifferingPayloadByte = index;
                ++differingPayloadBytes;
            }
        }
    }

    // The tablet sample's decoded R2007 CrcSeed is zero. Recompute the two
    // candidate payload CRCs with the test-local bitwise implementation,
    // rather than relying on dwgUtil's table-based helper.
    const std::uint64_t crcSeed = r2007UpdateSeed1Reference(0u, page.cSize);
    const std::uint64_t rawCrc = r2007CrcBitwiseReference(
        crcSeed, rawPage.data(), static_cast<std::size_t>(page.cSize), true);
    const std::uint64_t rsCrc = rsDecodedOk
        ? r2007CrcBitwiseReference(
              crcSeed, rsDecoded.data(), static_cast<std::size_t>(page.cSize),
              true)
        : 0u;
    const std::uint64_t rsNormalCrc = rsDecodedOk
        ? r2007CrcBitwiseReference(
              crcSeed, rsDecoded.data(), static_cast<std::size_t>(page.cSize),
              false)
        : 0u;
    const std::uint64_t sourceRuleCrc = sourceRulePayload.size() >= page.cSize
        ? r2007CrcBitwiseReference(
              crcSeed, sourceRulePayload.data(),
              static_cast<std::size_t>(page.cSize), true)
        : 0u;

    std::cout << std::hex << std::setfill('0');
    std::cout << "SECTION name=" << section->name << " id=0x"
              << section->Id << " encoding=0x" << section->compressed
              << " encrypted=0x" << section->encrypted << " size=0x"
              << section->size << " maxSize=0x" << section->maxSize << '\n';
    std::cout << "PAGE id=0x" << page.Id << " address=0x" << page.address
              << " extent=0x" << page.size << " dataSize=0x"
              << page.dataSize << " startOffset=0x" << page.startOffset
              << " cSize=0x" << page.cSize << " uSize=0x" << page.uSize
              << " checksum=0x" << page.checksum << " crc=0x" << page.crc
              << '\n';
    std::cout << "CRC seedInput=0x0 seedAfterUpdate=0x" << crcSeed
              << " rawCandidate=0x" << rawCrc
              << " rsDecode=" << (rsDecodedOk ? "ok" : "failed")
              << " rsMirroredCandidate=0x" << rsCrc
              << " rsNormalCandidate=0x" << rsNormalCrc << '\n';
    std::cout << "SOURCE_RULE deinterleave="
              << (sourceRulePayload.size() >= page.cSize ? "ok" : "failed")
              << " matchesRsDecoder="
              << (rsDecodedOk && sourceRulePayload.size() >= page.cSize
                      && differingPayloadBytes == 0u ? "true" : "false")
              << " differingBytes=" << std::dec << differingPayloadBytes
              << " firstDifferingByte=";
    if (differingPayloadBytes == 0u) {
        std::cout << "none";
    } else {
        std::cout << "0x" << std::hex << firstDifferingPayloadByte;
    }
    std::cout << " mirroredCandidate=0x" << std::hex << sourceRuleCrc << '\n';

    if (section->size == 0u
        || section->size > std::numeric_limits<std::size_t>::max()) {
        std::cerr << "invalid selected section size\n";
        return 2;
    }
    std::vector<std::uint8_t> decoded(
        static_cast<std::size_t>(section->size), 0u);
    const bool parseSucceeded = reader.decode(*section, decoded.data());
    std::cout << "parseDataPage=" << (parseSucceeded ? "ok" : "failed")
              << '\n';
    if (parseSucceeded && page.uSize <= decoded.size()) {
        const auto logicalChecksum = dwgUtil::checksum21(
            0u, decoded.data(), page.uSize);
        std::cout << "logicalChecksum=0x" << logicalChecksum
                  << " storedChecksum=0x" << page.checksum << '\n';
    }
    for (const auto& diagnostic : reader.diagnostics()) {
        if (diagnostic.phase != DwgIntegrityPhase::DataPage
            || (diagnostic.kind != DwgIntegrityCheckKind::DataPageCrc
                && diagnostic.kind
                    != DwgIntegrityCheckKind::DataPageChecksum))
            continue;
        std::cout << "DIAGNOSTIC kind="
                  << static_cast<unsigned>(diagnostic.kind)
                  << " page=0x" << diagnostic.pageId << " offset=0x"
                  << diagnostic.fileOffset << " expected=0x"
                  << diagnostic.expected << " observed=0x"
                  << diagnostic.observed << '\n';
    }
    return 0;
}

struct R2007PageMapSystemDescriptor {
    std::uint64_t fileSize{0u};
    std::uint64_t pageId{0u};
    std::uint64_t pageOffset{0u};
    std::uint64_t compressedSize{0u};
    std::uint64_t uncompressedSize{0u};
    std::uint64_t correctionFactor{0u};
    std::uint64_t seedEncoded{0u};
    std::uint64_t seed{0u};
    std::uint64_t compressedCrc{0u};
    std::uint64_t uncompressedCrc{0u};
};

bool decodeR2007PageMapSystemDescriptor(
    const std::vector<std::uint8_t>& fileBytes,
    R2007PageMapSystemDescriptor& descriptor) {
    constexpr std::size_t fileHeaderOffset = 0x80u;
    constexpr std::size_t rawFileHeaderSize = 0x2fdu;
    constexpr std::size_t decodedFileHeaderSize = 0x2cdu;
    constexpr std::size_t fileHeaderDataSize = 0x110u;
    constexpr std::size_t fileHeaderPrefixSize = 32u;
    if (fileBytes.size() < fileHeaderOffset + rawFileHeaderSize)
        return false;

    const auto rawHeaderBegin =
        fileBytes.begin() + static_cast<std::ptrdiff_t>(fileHeaderOffset);
    std::vector<std::uint8_t> rawHeader(
        rawHeaderBegin,
        rawHeaderBegin + static_cast<std::ptrdiff_t>(rawFileHeaderSize));
    std::vector<std::uint8_t> decodedHeader(decodedFileHeaderSize, 0u);
    if (!dwgRSCodec::decode239I(rawHeader.data(), decodedHeader.data(), 3u))
        return false;
    dwgBuffer headerBuffer(decodedHeader.data(), decodedHeader.size());
    (void)headerBuffer.getRawLong64();
    (void)headerBuffer.getRawLong64();
    (void)headerBuffer.getRawLong64();
    const std::int32_t compressedHeaderSize = headerBuffer.getRawLong32();
    (void)headerBuffer.getRawLong32();
    if (!headerBuffer.isGood()
        || compressedHeaderSize == (std::numeric_limits<std::int32_t>::min)())
        return false;

    std::vector<std::uint8_t> fileHeaderData(fileHeaderDataSize, 0u);
    if (compressedHeaderSize > 0) {
        const auto compressedSize =
            static_cast<std::uint64_t>(compressedHeaderSize);
        if (compressedSize > decodedHeader.size() - fileHeaderPrefixSize)
            return false;
        dwgCompressor compressor;
        if (!compressor.decompress21(
                decodedHeader.data() + fileHeaderPrefixSize,
                fileHeaderData.data(), compressedSize, fileHeaderData.size()))
            return false;
    } else {
        const auto uncompressedSize = static_cast<std::uint64_t>(
            -static_cast<std::int64_t>(compressedHeaderSize));
        if (uncompressedSize != fileHeaderDataSize
            || uncompressedSize > decodedHeader.size() - fileHeaderPrefixSize)
            return false;
        std::copy_n(decodedHeader.data() + fileHeaderPrefixSize,
                    fileHeaderData.size(), fileHeaderData.begin());
    }

    dwgBuffer dataBuffer(fileHeaderData.data(), fileHeaderData.size());
    (void)dataBuffer.getRawLong64();
    descriptor.fileSize = dataBuffer.getRawLong64();
    descriptor.compressedCrc = dataBuffer.getRawLong64();
    descriptor.correctionFactor = dataBuffer.getRawLong64();
    descriptor.seedEncoded = dataBuffer.getRawLong64();
    (void)dataBuffer.getRawLong64();
    (void)dataBuffer.getRawLong64();
    descriptor.pageOffset = dataBuffer.getRawLong64();
    descriptor.pageId = dataBuffer.getRawLong64();
    (void)dataBuffer.getRawLong64();
    descriptor.compressedSize = dataBuffer.getRawLong64();
    descriptor.uncompressedSize = dataBuffer.getRawLong64();
    (void)dataBuffer.getRawLong64();
    (void)dataBuffer.getRawLong64();
    (void)dataBuffer.getRawLong64();
    (void)dataBuffer.getRawLong64();
    descriptor.uncompressedCrc = dataBuffer.getRawLong64();
    if (!dataBuffer.isGood())
        return false;
    descriptor.seed = r2007DecodeCrcSeedReference(descriptor.seedEncoded);
    return descriptor.fileSize == fileBytes.size()
        && descriptor.pageId != 0u && descriptor.compressedSize != 0u
        && descriptor.uncompressedSize != 0u
        && descriptor.correctionFactor != 0u;
}

int runR2007SystemPageCrcDiagnostic(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        std::cerr << "cannot open AC1021 sample: " << path << '\n';
        return 2;
    }
    std::vector<std::uint8_t> fileBytes(
        (std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    if (fileBytes.empty()) {
        std::cerr << "empty AC1021 sample: " << path << '\n';
        return 2;
    }

    R2007PageMapSystemDescriptor descriptor;
    if (!decodeR2007PageMapSystemDescriptor(fileBytes, descriptor)) {
        std::cerr << "failed to independently extract R2007 page-map header fields\n";
        return 2;
    }
    if (descriptor.seed != dwgUtil::decodeCrcSeed(descriptor.seedEncoded)) {
        std::cerr << "test-local and production CRC seed decoders disagree\n";
        return 2;
    }
    if (descriptor.uncompressedSize > 128ULL * 1024ULL * 1024ULL
        || descriptor.uncompressedSize
            > std::numeric_limits<std::size_t>::max()) {
        std::cerr << "R2007 system page exceeds diagnostic output limit\n";
        return 2;
    }

    std::uint64_t alignedSize = 0u;
    std::uint64_t scaledSize = 0u;
    std::uint64_t chunkNumerator = 0u;
    if (!dwgSafety::alignUp8(descriptor.compressedSize, alignedSize)
        || !dwgSafety::multiply(alignedSize, descriptor.correctionFactor,
                                scaledSize)
        || !dwgSafety::add(scaledSize, 238u, chunkNumerator)) {
        std::cerr << "invalid R2007 system page block geometry\n";
        return 2;
    }
    const std::uint64_t chunks64 = chunkNumerator / 239u;
    std::uint64_t encodedSize = 0u;
    std::uint64_t offset = 0u;
    if (chunks64 == 0u
        || chunks64 > std::numeric_limits<std::uint32_t>::max()
        || !dwgSafety::multiply(chunks64, 255u, encodedSize)
        || !dwgSafety::add(0x480u, descriptor.pageOffset, offset)
        || !dwgSafety::range(offset, encodedSize, fileBytes.size())
        || descriptor.compressedSize > chunks64 * 239u) {
        std::cerr << "R2007 system page bounds or size declarations are invalid\n";
        return 2;
    }

    const auto rawBegin = fileBytes.begin() + static_cast<std::ptrdiff_t>(offset);
    std::vector<std::uint8_t> rawPage(
        rawBegin, rawBegin + static_cast<std::ptrdiff_t>(encodedSize));
    std::vector<std::uint8_t> rsDecoded(
        static_cast<std::size_t>(chunks64) * 239u, 0u);
    const bool rsDecodedOk = dwgRSCodec::decode239I(
        rawPage.data(), rsDecoded.data(), static_cast<std::uint32_t>(chunks64));
    const std::vector<std::uint8_t> sourceRulePayload =
        r2007DeinterleaveReference(
            rawPage.data(), rawPage.size(),
            static_cast<std::uint32_t>(chunks64), 239u);
    std::size_t differingPayloadBytes = 0u;
    std::size_t firstDifferingPayloadByte = 0u;
    if (sourceRulePayload.size() >= descriptor.compressedSize && rsDecodedOk) {
        for (std::size_t index = 0u;
             index < static_cast<std::size_t>(descriptor.compressedSize);
             ++index) {
            if (sourceRulePayload[index] != rsDecoded[index]) {
                if (differingPayloadBytes == 0u)
                    firstDifferingPayloadByte = index;
                ++differingPayloadBytes;
            }
        }
    }

    R21DataPageDecodeProbe reader(fileBytes);
    if (!reader.readSections()) {
        std::cerr << "failed to parse AC1021 file/section maps\n";
        return 2;
    }
    const std::size_t firstDiagnostic = reader.diagnostics().size();
    std::vector<std::uint8_t> uncompressed(
        static_cast<std::size_t>(descriptor.uncompressedSize), 0u);
    const bool parseSucceeded = reader.decodePageMapSystemPage(
        descriptor.compressedSize, descriptor.uncompressedSize,
        descriptor.correctionFactor, offset, descriptor.seed,
        descriptor.compressedCrc, descriptor.uncompressedCrc, uncompressed);

    const auto compressedSeed = r2007UpdateSeed1Reference(
        descriptor.seed, descriptor.compressedSize);
    const auto uncompressedSeed = r2007UpdateSeed1Reference(
        descriptor.seed, descriptor.uncompressedSize);
    const std::uint64_t compressedCrc = sourceRulePayload.size()
            >= descriptor.compressedSize
        ? r2007CrcBitwiseReference(
              compressedSeed, sourceRulePayload.data(),
              static_cast<std::size_t>(descriptor.compressedSize), true)
        : 0u;
    const std::uint64_t uncompressedCrc = parseSucceeded
        ? r2007CrcBitwiseReference(
              uncompressedSeed, uncompressed.data(), uncompressed.size(), true)
        : 0u;

    std::cout << std::hex << std::setfill('0');
    std::cout << "SYSTEM_PAGE kind=page-map id=0x" << descriptor.pageId
              << " address=0x" << offset << " encodedSize=0x" << encodedSize
              << " compressedSize=0x" << descriptor.compressedSize
              << " uncompressedSize=0x" << descriptor.uncompressedSize
              << " correctionFactor=0x" << descriptor.correctionFactor
              << " seedEncoded=0x" << descriptor.seedEncoded
              << " decodedSeed=0x" << descriptor.seed
              << " seedDecoderMatch=true\n";
    std::cout << "SYSTEM_CRC compressedSeed=0x" << compressedSeed
              << " computedCompressed=0x" << compressedCrc
              << " storedCompressed=0x" << descriptor.compressedCrc
              << " uncompressedSeed=0x" << uncompressedSeed
              << " computedUncompressed=0x" << uncompressedCrc
              << " storedUncompressed=0x" << descriptor.uncompressedCrc
              << " rsDecode=" << (rsDecodedOk ? "ok" : "failed")
              << " sourceRule="
              << (sourceRulePayload.size() >= descriptor.compressedSize
                      ? "ok" : "failed")
              << " matchesRsDecoder="
              << (rsDecodedOk && sourceRulePayload.size()
                      >= descriptor.compressedSize
                      && differingPayloadBytes == 0u ? "true" : "false")
              << " differingBytes=" << std::dec << differingPayloadBytes
              << " firstDifferingByte=";
    if (differingPayloadBytes == 0u)
        std::cout << "none";
    else
        std::cout << "0x" << std::hex << firstDifferingPayloadByte;
    std::cout << std::hex;
    std::cout << " parseSysPage=" << (parseSucceeded ? "ok" : "failed")
              << '\n';
    for (std::size_t index = firstDiagnostic;
         index < reader.diagnostics().size(); ++index) {
        const auto& diagnostic = reader.diagnostics()[index];
        if (diagnostic.phase != DwgIntegrityPhase::PageMap
            || (diagnostic.kind != DwgIntegrityCheckKind::SystemPageCrc
                && diagnostic.kind
                    != DwgIntegrityCheckKind::SystemPageUncompressedCrc))
            continue;
        std::cout << "DIAGNOSTIC kind="
                  << static_cast<unsigned>(diagnostic.kind)
                  << " expected=0x" << diagnostic.expected
                  << " observed=0x" << diagnostic.observed << '\n';
    }
    return 0;
}

int runDwgReadSample(const std::string& path,
                     std::size_t expectedObjectParseFailures = 0u,
                     std::size_t expectedUntypedLoftFrames = 0u,
                     std::size_t expectedUntypedRevolveFrames = 0u) {
    dx_data data;
    dx_iface interface;
    const bool imported = interface.fileImport(path, &data, false);
    dx_iface::reportDwgReadOutcome(std::cerr, data.dwgReadOutcome);
    const dx_dwgReadOutcome& outcome = data.dwgReadOutcome;
    const DwgReadObservations& observations = outcome.observations;
    std::size_t untypedAcShFrames = 0u;
    std::size_t untypedLoftFrames = 0u;
    std::size_t untypedRevolveFrames = 0u;
    for (const DRW_UnsupportedObject& raw : data.acdsHistoryDwgFrames) {
        const bool acshFrame = raw.m_recordName.rfind("ACSH_", 0u) == 0u
            || raw.m_className.rfind("AcDbSh", 0u) == 0u;
        if (!acshFrame)
            continue;
        const auto typed = std::find_if(
            data.acshHistoryObjects.cbegin(), data.acshHistoryObjects.cend(),
            [&raw](const DRW_AcShHistoryObject& object) {
                return object.handle == raw.m_handle;
            });
        if (typed != data.acshHistoryObjects.cend())
            continue;
        ++untypedAcShFrames;
        const bool knownAcShClass =
            (raw.m_recordName == "ACSH_REVOLVE_CLASS"
             && raw.m_className == "AcDbShRevolve")
            || (raw.m_recordName == "ACSH_LOFT_CLASS"
                && raw.m_className == "AcDbShLoft");
        if (raw.m_version != DRW::AC1024 || raw.m_isEntity
            || !raw.m_isCustomClass || !raw.m_hasClassDefinition
            || !knownAcShClass || raw.m_rawBytes.empty()
            || raw.m_objectSize != raw.m_rawBytes.size()
            || raw.m_bodyBitSize > raw.m_objectSize * 8u) {
            std::cerr << "DWG sample has an unqualified raw-only AcSh frame: handle="
                      << raw.m_handle << " record=" << raw.m_recordName
                      << " class=" << raw.m_className << '\n';
            return 1;
        }
        if (raw.m_recordName == "ACSH_LOFT_CLASS")
            ++untypedLoftFrames;
        else
            ++untypedRevolveFrames;
    }
    const bool expectedRawOnlyAcShProfile =
        expectedObjectParseFailures != 0u
        && expectedUntypedLoftFrames + expectedUntypedRevolveFrames
            == expectedObjectParseFailures
        && expectedObjectParseFailures == untypedAcShFrames
        && expectedUntypedLoftFrames == untypedLoftFrames
        && expectedUntypedRevolveFrames == untypedRevolveFrames
        && observations.objectParseFailures == expectedObjectParseFailures
        && observations.frames.status
            == DRW_DwgFrameCoverageStatus::FinalizedComplete
        && observations.frames.dispositions[static_cast<std::size_t>(
               DRW_DwgFrameDisposition::Failed)] == 0u
        && !data.acdsHistoryDwgFrameCaptureFailed;
    if (!imported || data.sourceFormat != dx_source_format::DWG
        || !outcome.attempted || !outcome.operationSucceeded
        || outcome.error != DRW::BAD_NONE
        || observations.entityParseFailures != 0u
        || observations.objectParseFailures != expectedObjectParseFailures
        || (expectedObjectParseFailures == 0u
            && (expectedUntypedLoftFrames != 0u
                || expectedUntypedRevolveFrames != 0u))
        || (expectedObjectParseFailures != 0u
            && !expectedRawOnlyAcShProfile)) {
        std::cerr << "DWG sample read probe failed: import=" << imported
                  << " format=" << static_cast<unsigned>(data.sourceFormat)
                  << " attempted=" << outcome.attempted
                  << " operationSucceeded=" << outcome.operationSucceeded
                  << " error=" << static_cast<int>(outcome.error)
                  << " entityParseFailures="
                  << observations.entityParseFailures
                  << " objectParseFailures="
                  << observations.objectParseFailures << '\n';
        return 1;
    }
    if (expectedObjectParseFailures == 0u) {
        std::cout << "DWG sample read probe: PASS\n";
    } else {
        std::cout << "DWG sample read probe: PASS ("
                  << expectedObjectParseFailures
                  << " qualified AC1024 AcSh frames retained raw-only (Loft="
                  << untypedLoftFrames << ", Revolve="
                  << untypedRevolveFrames << "); "
                     "typed failures visible; source frame coverage complete)\n";
    }
    return 0;
}

int runCustomObjectsAc1024Sample(const std::string& path) {
    std::ifstream sample(path, std::ios::binary);
    char version[6] = {};
    if (!sample.read(version, sizeof(version))
        || std::string(version, sizeof(version)) != "AC1024") {
        std::cerr << "BLOCKLOOKUPACTION sample is not AC1024\n";
        return 1;
    }
    AssociativeObjectRecordingSink sink;
    dx_data& data = sink.data;
    const bool imported = sink.fileImport(path, &data, false);
    const auto object = std::find_if(
        data.dynamicBlockObjects.cbegin(), data.dynamicBlockObjects.cend(),
        [](const DRW_DynamicBlockObject& item) {
            return item.handle == 559u
                && item.m_recordName == "BLOCKLOOKUPACTION";
        });
    const bool columnsMatch = object != data.dynamicBlockObjects.cend()
        && object->m_lookupConnectionCodes.size() == 7u
        && object->m_lookupConnectionNames.size() == 7u
        && object->m_lookupEntryFlags282.size() == 7u
        && object->m_lookupEntryFlags281.size() == 7u
        && std::all_of(
            object->m_lookupConnectionCodes.cbegin(),
            object->m_lookupConnectionCodes.cend(),
            [](const std::vector<std::int32_t>& codes) {
                return codes.size() == 3u;
            })
        && std::all_of(
            object->m_lookupConnectionNames.cbegin(),
            object->m_lookupConnectionNames.cend(),
            [](const std::vector<UTF8STRING>& names) {
                return names.size() == 2u;
            });
    const auto manager = std::find_if(
        sink.associativeObjects.cbegin(), sink.associativeObjects.cend(),
        [](const DRW_AssociativeObject& item) {
            return item.handle == 363u
                && item.m_recordName == "ACDBPERSSUBENTMANAGER";
        });
    const auto managerRaw = std::find_if(
        sink.rawObjects.cbegin(), sink.rawObjects.cend(),
        [](const DRW_UnsupportedObject& item) {
            return item.m_handle == 363u
                && item.m_recordName == "ACDBPERSSUBENTMANAGER";
        });
    const bool managerPrefixMatches =
        manager != sink.associativeObjects.cend()
        && manager->m_classVersion == 2u
        && manager->m_persistentUnknown0 == 0u
        && manager->m_persistentUnknown2 == 2u
        && manager->m_persistentAssocStepCount == 2u
        && manager->m_persistentAssocSubentityCount == 0u
        && manager->m_persistentSteps.size() == 2u
        && manager->m_persistentSteps[0] == 1u
        && manager->m_persistentSteps[1] == 2u
        && manager->m_persistentSubentityIds.empty()
        && manager->parentHandle == 0xCu
        && manager->reactorHandles == std::vector<std::uint32_t>{0xCu}
        && manager->m_prefixStatuses.size() == 1u
        && manager->m_prefixStatuses.front().m_kind
            == DRW_AssociativePrefixStatus::Kind::AcDbAssocActionBody
        && manager->m_prefixStatuses.front().m_startBit == 47u
        && manager->m_prefixStatuses.front().m_bitSize == 64u
        && manager->m_prefixStatuses.front().m_status
            == DRW_AssociativePrefixStatus::ParseStatus::Partial
        && manager->m_prefixStatuses.front().m_decodedValueCount == 2u
        && manager->m_prefixStatuses.front().m_decodedCountValue == -1
        && manager->m_prefixStatuses.front().m_sourceAssumption.find(
            "AC1024") != UTF8STRING::npos
        && managerRaw != sink.rawObjects.cend()
        && managerRaw->m_version == DRW::AC1024
        && managerRaw->m_objectType == 515
        && managerRaw->m_recordName == "ACDBPERSSUBENTMANAGER"
        && managerRaw->m_className == "AcDbPersSubentManager"
        && managerRaw->m_isCustomClass
        && managerRaw->m_hasClassDefinition
        && !managerRaw->m_typedPayloadValidated
        && managerRaw->m_rawBytes.size() == 18u
        && managerRaw->m_objectSize == managerRaw->m_rawBytes.size()
        && managerRaw->m_bodyBitSize > 0u
        && managerRaw->m_bodyBitSize <= managerRaw->m_objectSize * 8u;
    if (!imported || data.sourceFormat != dx_source_format::DWG
        || data.dwgReadOutcome.observations.objectParseFailures != 0u
        || object == data.dynamicBlockObjects.cend()
        || object->m_kind != DRW_DynamicBlockObject::Kind::LookupAction
        || !object->m_bodyFullyDecoded
        || object->m_lookupRowCount != 41
        || object->m_lookupColumnCount != 7
        || object->m_lookupExpressions.size() != 287u
        || !columnsMatch || !managerPrefixMatches) {
        std::cerr << "AC1024 custom-object profiles failed: import="
                  << imported << " dynamicObjects="
                  << data.dynamicBlockObjects.size()
                  << " associativeObjects=" << sink.associativeObjects.size()
                  << " objectParseFailures="
                  << data.dwgReadOutcome.observations.objectParseFailures;
        if (object != data.dynamicBlockObjects.cend()) {
            std::cerr << " bodyFullyDecoded=" << object->m_bodyFullyDecoded
                      << " rows=" << object->m_lookupRowCount
                      << " columns=" << object->m_lookupColumnCount
                      << " expressions=" << object->m_lookupExpressions.size()
                      << " columnRecords="
                      << object->m_lookupConnectionCodes.size();
        }
        if (manager != sink.associativeObjects.cend()) {
            std::cerr << " managerSteps="
                      << manager->m_persistentSteps.size()
                      << " unknown=" << manager->m_persistentUnknown0
                      << '/' << manager->m_persistentUnknown2
                      << " assocCounts=" << manager->m_persistentAssocStepCount
                      << '/' << manager->m_persistentAssocSubentityCount
                      << " managerPrefixStatuses="
                      << manager->m_prefixStatuses.size();
            if (!manager->m_prefixStatuses.empty()) {
                const DRW_AssociativePrefixStatus& status =
                    manager->m_prefixStatuses.front();
                std::cerr << " span=" << status.m_startBit << '+' << status.m_bitSize
                          << " values=" << status.m_decodedValueCount
                          << " count=" << status.m_decodedCountValue
                          << " assumption=" << status.m_sourceAssumption;
            }
            std::cerr << " owner=" << manager->parentHandle
                      << " reactors=" << manager->reactorHandles.size();
            for (const std::uint32_t reactor : manager->reactorHandles)
                std::cerr << ',' << reactor;
        }
        if (managerRaw != sink.rawObjects.cend())
            std::cerr << " managerRawValidated="
                      << managerRaw->m_typedPayloadValidated
                      << " managerRawBytes=" << managerRaw->m_rawBytes.size()
                      << " managerRawObjectSize=" << managerRaw->m_objectSize
                      << " managerRawBodyBits=" << managerRaw->m_bodyBitSize
                      << " managerRawType=" << managerRaw->m_objectType
                      << " managerRawClass=" << managerRaw->m_className;
        std::cerr << '\n';
        return 1;
    }
    std::cout << "AC1024 custom-object profiles: PASS BLOCKLOOKUPACTION="
                 "41x7/287 expressions; PERSUBENTMGR=partial steps [1,2]"
                 " raw-only objectParseFailures=0\n";
    return 0;
}

int runAcShOpaqueFrameCapture(const std::string& path) {
    dx_data data;
    dx_iface interface;
    const bool imported = interface.fileImport(path, &data, false);
    dx_iface::reportDwgReadOutcome(std::cerr, data.dwgReadOutcome);
    const dx_dwgReadOutcome& outcome = data.dwgReadOutcome;
    const DwgReadObservations& observations = outcome.observations;
    const std::array<std::uint32_t, 3> expectedHandles{{1706u, 1747u, 1788u}};
    std::size_t expectedParseFailures = 0u;
    for (const std::uint32_t handle : expectedHandles) {
        const auto raw = std::find_if(
            data.acdsHistoryDwgFrames.cbegin(),
            data.acdsHistoryDwgFrames.cend(),
            [handle](const DRW_UnsupportedObject& frame) {
                return frame.m_handle == handle;
            });
        if (raw == data.acdsHistoryDwgFrames.cend()) {
            std::cerr << "ACSH revolve raw frame was not retained for handle "
                      << handle << '\n';
            return 1;
        }
        if (raw->m_version != DRW::AC1024
            || raw->m_recordName != "ACSH_REVOLVE_CLASS"
            || raw->m_className != "AcDbShRevolve"
            || raw->m_rawBytes.empty()
            || raw->m_objectSize != raw->m_rawBytes.size()
            || raw->m_bodyBitSize != 34u) {
            std::cerr << "ACSH revolve raw frame metadata disagreed for handle "
                      << handle << " (bytes=" << raw->m_rawBytes.size()
                      << ", objectSize=" << raw->m_objectSize
                      << ", handleBits=" << raw->m_bodyBitSize << ")\n";
            return 1;
        }
        const auto typed = std::find_if(
            data.acshHistoryObjects.cbegin(), data.acshHistoryObjects.cend(),
            [handle](const DRW_AcShHistoryObject& object) {
                return object.handle == handle;
            });
        if (typed == data.acshHistoryObjects.cend())
            ++expectedParseFailures;
    }
    if (!imported || data.sourceFormat != dx_source_format::DWG
        || !outcome.attempted || !outcome.operationSucceeded
        || outcome.error != DRW::BAD_NONE
        || observations.entityParseFailures != 0u
        || observations.objectParseFailures != expectedParseFailures
        || data.acdsHistoryDwgFrameCaptureFailed) {
        std::cerr << "ACSH raw-frame probe disagreed with typed disposition: "
                  << "import=" << imported
                  << " objectParseFailures=" << observations.objectParseFailures
                  << " expected=" << expectedParseFailures << '\n';
        return 1;
    }
    std::cout << "ACSH revolve opaque-frame retention: PASS (typed failures="
              << expectedParseFailures << ")\n";
    return 0;
}

int runAcShFailedFrameRetention(const std::string& path) {
    dx_data data;
    dx_iface interface;
    const bool imported = interface.fileImport(path, &data, false);
    const dx_dwgReadOutcome& outcome = data.dwgReadOutcome;
    const DwgReadObservations& observations = outcome.observations;
    const auto startsWith = [](const std::string& value,
                               const char* prefix) {
        return value.rfind(prefix, 0u) == 0u;
    };
    std::size_t untypedAcShFrames = 0u;
    for (const DRW_UnsupportedObject& raw : data.acdsHistoryDwgFrames) {
        if (!startsWith(raw.m_recordName, "ACSH_")
            && !startsWith(raw.m_className, "AcDbSh"))
            continue;
        const auto typed = std::find_if(
            data.acshHistoryObjects.cbegin(), data.acshHistoryObjects.cend(),
            [&raw](const DRW_AcShHistoryObject& object) {
                return object.handle == raw.m_handle;
            });
        if (typed != data.acshHistoryObjects.cend())
            continue;
        ++untypedAcShFrames;
        const bool qualifiedAcshClass =
            (raw.m_recordName == "ACSH_REVOLVE_CLASS"
             && raw.m_className == "AcDbShRevolve")
            || (raw.m_recordName == "ACSH_LOFT_CLASS"
                && raw.m_className == "AcDbShLoft");
        if (raw.m_isEntity || !raw.m_isCustomClass
            || !raw.m_hasClassDefinition || raw.m_version != DRW::AC1024
            || !qualifiedAcshClass
            || raw.m_rawBytes.empty()
            || raw.m_objectSize != raw.m_rawBytes.size()
            || raw.m_bodyBitSize > raw.m_objectSize * 8u) {
            std::cerr << "Malformed retained ACSH frame for handle "
                      << raw.m_handle << " record=" << raw.m_recordName
                      << " class=" << raw.m_className << '\n';
            return 1;
        }
    }
    if (!imported || data.sourceFormat != dx_source_format::DWG
        || !outcome.attempted || !outcome.operationSucceeded
        || outcome.error != DRW::BAD_NONE
        || observations.entityParseFailures != 0u
        || observations.objectParseFailures != 3u
        || untypedAcShFrames != observations.objectParseFailures
        || observations.frames.status
            != DRW_DwgFrameCoverageStatus::FinalizedComplete
        || observations.frames.dispositions[static_cast<std::size_t>(
               DRW_DwgFrameDisposition::Failed)] != 0u
        || data.acdsHistoryDwgFrameCaptureFailed) {
        std::cerr << "ACSH raw recovery did not publish a complete frame "
                  << "disposition: import=" << imported
                  << " objectParseFailures="
                  << observations.objectParseFailures
                  << " untypedAcShFrames=" << untypedAcShFrames
                  << " frameStatus="
                  << static_cast<unsigned>(observations.frames.status) << '\n';
        dx_iface::reportDwgReadOutcome(std::cerr, outcome);
        return 1;
    }
    std::cout << "ACSH opaque recovery: PASS (frames="
              << untypedAcShFrames
              << ", typed parse failures remain visible, source frame "
                 "coverage complete)\n";
    return 0;
}

int runAssociativeRawCarrierRetention(const std::string& path) {
    AssociativeObjectRecordingSink sink;
    const bool imported = sink.fileImport(path, &sink.data, false);
    const dx_dwgReadOutcome& outcome = sink.data.dwgReadOutcome;
    const DwgReadObservations& observations = outcome.observations;
    struct ExpectedCarrier {
        std::uint32_t handle;
        std::uint32_t type;
        bool typedPayloadValidated;
    };
    const std::array<ExpectedCarrier, 2> expected{{
        {559u, 528u, false}, // decoded BLOCKLOOKUPACTION; raw remains unvalidated
        {363u, 515u, false} // partial PERSUBENTMGR prefix
    }};
    for (const auto& item : expected) {
        const auto raw = std::find_if(
            sink.rawObjects.cbegin(), sink.rawObjects.cend(),
            [&item](const DRW_UnsupportedObject& object) {
                return object.m_handle == item.handle
                    && object.m_objectType == static_cast<int>(item.type);
            });
        if (raw == sink.rawObjects.cend()) {
            std::cerr << "Associative-family raw frame was not retained for "
                      << "handle " << item.handle << " type " << item.type
                      << '\n';
            return 1;
        }
        if (raw->m_version != DRW::AC1024 || raw->m_isEntity
            || !raw->m_isCustomClass || !raw->m_hasClassDefinition
            || raw->m_typedPayloadValidated != item.typedPayloadValidated
            || raw->m_recordName.empty()
            || raw->m_className.empty() || raw->m_rawBytes.empty()
            || raw->m_objectSize != raw->m_rawBytes.size()
            || raw->m_bodyBitSize > raw->m_objectSize * 8u) {
            std::cerr << "Malformed associative-family raw frame for handle "
                      << item.handle << " type " << item.type
                      << " record=" << raw->m_recordName
                      << " class=" << raw->m_className << '\n';
            return 1;
        }
    }

    if (!imported || sink.data.sourceFormat != dx_source_format::DWG
        || !outcome.attempted || !outcome.operationSucceeded
        || outcome.error != DRW::BAD_NONE
        || observations.entityParseFailures != 0u
        || observations.objectParseFailures != 0u) {
        std::cerr << "Associative raw-carrier retention changed the sample "
                  << "read disposition: import=" << imported
                  << " objectParseFailures="
                  << observations.objectParseFailures
                  << " expected=0\n";
        dx_iface::reportDwgReadOutcome(std::cerr, outcome);
        return 1;
    }
    std::cout << "Associative custom-object carriers: PASS (complete lookup-action "
                 "typed; manager prefix partial/raw-only; parse failures=0)\n";
    return 0;
}

}  // namespace

static std::optional<int> dispatchReaderMatrixFirst(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--header-legacy-witness") {
        TestContext focused;
        testLegacyHeaderSource(focused, argv[2]);
        std::cout << "Legacy HEADER source and retry: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--header-section-bounds") {
        TestContext focused;
        testHeaderSectionBounds(focused);
        testHeaderVersionEnvelopes(focused);
        std::cout << "HEADER section boundaries and retry: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--layer-index-reference-dispatch") {
        TestContext focused;
        testLayerIndexReferenceDispatch(focused);
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--idbuffer-reference-dispatch") {
        TestContext focused;
        testIdBufferReferenceDispatch(focused);
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--group-member-role-dispatch") {
        TestContext focused;
        testGroupMemberRoleDispatch(focused);
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--r14-render-raw") {
        TestContext focused;
        testR14RenderRawRetention(focused);
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--header-packed-flags") {
        TestContext focused;
        testHeaderPackedFlags(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--header-current-mechanical") {
        TestContext focused;
        testPhysicalMechanicalHeaderCurrentReferences(focused, argv[2]);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--bounded-eed-application-chunks") {
        TestContext focused;
        testBoundedEedApplicationChunks(focused);
        std::cout << "Bounded EED application chunks: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 3 && std::string(argv[1]) == "--persistent-manager-source-prefix")
        return runPersistentManagerSourcePrefix(argv[2]);
    if (argc == 2
        && std::string(argv[1]) == "--persistent-manager-incomplete-body-tail") {
        TestContext focused;
        testPersistentManagerIncompleteBodyTail(focused);
        std::cout << "PERSUBENTMGR incomplete body-tail validation: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--persistent-manager-prefix-dispatch") {
        TestContext focused;
        testPersistentManagerPrefixDispatch(focused);
        testAc1018PersubentManagerBodyRemainsUnvalidated(focused);
        testAc1015PersubentManagerBoundedPartialPrefix(focused);
        testAc1018TableObjectsRetainOnlyValidatedRawFrames(focused);
        testAc1018DataTableRetainsOnlyValidatedRawFrames(focused);
        std::cout << "Persistent manager bounded-prefix dispatch: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--associative-constraint-group-generated") {
        TestContext focused;
        testAssociativeConstraintGroupGenerated(focused);
        std::cout << "Generated AC1024 associative constraint-group profile: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--associative-network-action-index-generated") {
        TestContext focused;
        testAssociativeNetworkActionIndexGenerated(focused);
        testAc1024AssociativeNetworkActionHandleRolesGenerated(focused);
        std::cout << "Generated AC1024 associative network action indexes: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--constraint-group-ac1032-candidate-generated") {
        TestContext focused;
        testAc1032ConstraintGroupCandidateGenerated(focused);
        std::cout << "Generated AC1032 constraint-group candidate: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--assocnetwork-ac1032-candidate-generated") {
        TestContext focused;
        testAc1032AssociativeNetworkCandidateGenerated(focused);
        std::cout << "Generated AC1032 associative-network candidate fields: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--assocnetwork-ac1032-multi-action-generated") {
        TestContext focused;
        testAc1032AssociativeNetworkMultiActionGenerated(focused);
        testAc1032AssociativeNetworkHandleRoleGuard(focused);
        std::cout << "Generated AC1032 associative-network multi-action profile: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--associative-variable-generated") {
        TestContext focused;
        testAssociativeVariableGenerated(focused);
        std::cout << "Generated AC1024 associative variable body: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-malformed-count-dispatch") {
        TestContext focused;
        testTableStyleMalformedCountDoesNotBlockFollowingObject(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--r2018-auxheader-trailer") {
        TestContext focused;
        testR2018AuxHeaderTrailer(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 3
        && std::string(argv[1]) == "--acsh-opaque-frame-capture")
        return runAcShOpaqueFrameCapture(argv[2]);
    if (argc == 3
        && std::string(argv[1]) == "--acsh-failed-frame-retention")
        return runAcShFailedFrameRetention(argv[2]);
    if (argc == 3
        && std::string(argv[1]) == "--associative-custom-object-raw-retention")
        return runAssociativeRawCarrierRetention(argv[2]);
    if (argc == 3 && std::string(argv[1]) == "--read-dwg-sample")
        return runDwgReadSample(argv[2]);
    if (argc == 4 && std::string(argv[1]) == "--read-dwg-sample") {
        try {
            const std::size_t expectedFailures =
                static_cast<std::size_t>(std::stoull(argv[3]));
            return runDwgReadSample(argv[2], expectedFailures);
        } catch (const std::exception& error) {
            std::cerr << "invalid expected DWG object parse failure count: "
                      << error.what() << '\n';
            return 2;
        }
    }
    if (argc == 6 && std::string(argv[1]) == "--read-dwg-sample") {
        try {
            const std::size_t expectedFailures =
                static_cast<std::size_t>(std::stoull(argv[3]));
            const std::size_t expectedLoftFrames =
                static_cast<std::size_t>(std::stoull(argv[4]));
            const std::size_t expectedRevolveFrames =
                static_cast<std::size_t>(std::stoull(argv[5]));
            return runDwgReadSample(argv[2], expectedFailures,
                                    expectedLoftFrames,
                                    expectedRevolveFrames);
        } catch (const std::exception& error) {
            std::cerr << "invalid expected DWG AcSh disposition count: "
                      << error.what() << '\n';
            return 2;
        }
    }
    if (argc == 3
        && std::string(argv[1]) == "--custom-objects-ac1024-sample")
        return runCustomObjectsAc1024Sample(argv[2]);
    if (argc == 3
        && std::string(argv[1]) == "--r2007-system-page-crc-diagnostic") {
        return runR2007SystemPageCrcDiagnostic(argv[2]);
    }
    if (argc == 5
        && std::string(argv[1]) == "--r2007-page-crc-diagnostic") {
        try {
            const auto pageId = std::stoull(argv[4], nullptr, 0);
            return runR2007PageCrcDiagnostic(argv[2], argv[3], pageId);
        } catch (const std::exception& error) {
            std::cerr << "invalid page id: " << error.what() << '\n';
            return 2;
        }
    }
    if (argc == 2 && std::string(argv[1]) == "--r2007-crc-literal-vectors") {
        TestContext focused;
        testR2007CrcLiteralVectors(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--r2007-class-string-footer") {
        TestContext focused;
        testR2007ClassStringFooter(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--acdb-placeholder-class-dispatch") {
        TestContext focused;
        testAcDbPlaceholderClassDispatch(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--r2007-data-page-profiles") {
        TestContext focused;
        testR2007DataPageProfiles(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--r2007-section-map-page-extent") {
        TestContext focused;
        testR2007SectionMapPageExtent(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--r2004-data-page-logical-tail") {
        TestContext focused;
        testR2004DataPageLogicalTail(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--r2004-system-page-physical-extent") {
        TestContext focused;
        testR2004SystemPagePhysicalExtent(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    return std::nullopt;
}

static std::optional<int> dispatchReaderMatrixSecond(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--header-reference-roles") {
        TestContext focused;
        testHeaderReferenceRoles(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ac1027-common-entity-handle-roles") {
        TestContext focused;
        testAc1027CommonEntityHandleOrder(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--header-current-references") {
        TestContext focused;
        testHeaderCurrentReferences(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--r2004-system-terminators") {
        TestContext focused;
        testR2004SystemTerminators(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--header-writer-sealing") {
        TestContext focused;
        testHeaderWriters(focused);
        testHeaderWriterSealingFailures(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--header-date-time-validation") {
        TestContext focused;
        testHeaderDateTimeEncoding(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--header-version-envelopes") {
        TestContext focused;
        testHeaderVersionEnvelopes(focused);
        testHeaderCompatibilityProfile(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--template-fields") {
        TestContext focused;
        testTemplateFields(focused);
        testTemplateDescriptionCallback(focused);
        std::cout << "DWG Template field controls: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--journalled-compound-isolation") {
        TestContext focused;
        testJournalledCompoundIsolation(focused);
        testJournalledCompoundSelfReference(focused);
        testJournalledSharedCompoundChildren(focused);
        testJournalledInsertForeignEntity(focused);
        testJournalledUndeclaredInsertChild(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--polyline-staging-growth") {
        TestContext focused;
        testBoundedPolylineStagingGrowth(focused);
        testPolylineStageRollbackTranscript(focused);
        testLocatedPolylineCallbackPublication(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--insert-staging-index") {
        TestContext focused;
        testInsertAttributeStagingIndex(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--block-record-xref-index") {
        TestContext focused;
        testBlockRecordXrefIndexRetention(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--block-record-body-handle-roles") {
        TestContext focused;
        testBlockRecordBodyHandleRoles(focused);
        testBlockRecordReachabilityComparison(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--residual-entity-sweep") {
        TestContext focused;
        testResidualDwgEntitySweep(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--malformed-eed-following-entity") {
        TestContext focused;
        testMalformedEedEntityDoesNotBlockFollowingEntity(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mixed-missing-block-ownership") {
        TestContext focused;
        testMixedMissingBlockOwnership(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--orphan-entity-sweep-recovery") {
        TestContext focused;
        testOrphanEntitySweepRecovery(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--erased-block-record-table-recovery") {
        TestContext focused;
        testErasedBlockRecordTableRecovery(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--staged-frame-custody") {
        TestContext focused;
        testStagedFrameCustody(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--erased-insert-target") {
        TestContext focused;
        testErasedInsertTarget(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--control-handle-slots") {
        TestContext focused;
        testDwgControlPreservesDeclaredHandleSlots(focused);
        testLtypeControlMemberRoleDiagnostics(focused);
        testBlockControlNullMemberDiagnostic(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ac1015-ltype-count") {
        TestContext focused;
        testAc1015LtypeControlCountBoundary(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--appid-control-count") {
        TestContext focused;
        testAppIdControlCountBoundary(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--ucs-control-count") {
        TestContext focused;
        testUcsControlCountBoundary(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--space-block-delimiter-owner") {
        TestContext focused;
        testLegacyLayoutBlockChains(focused);
        testSpaceBlockDelimiterOwner(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--entity-space-from-block-record") {
        TestContext focused;
        testEntitySpaceFromBlockRecord(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--acds-modeler-move-callback") {
        TestContext focused;
        testOwnedUnsupportedObjectJournalEvent(focused);
        testModelerBlockRecordDispatch(focused);
        testModelerAcDsBlobPageChain(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--acds-dataindex-order") {
        TestContext focused;
        testModelerAcDsDataIndexOrder(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--proxy-subentity-marker-journal") {
        TestContext focused;
        testProxySubentityMarkerJournalEvent(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--modeler-relative-history") {
        TestContext focused;
        testModelerRelativeHistoryDisposition(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--acds-record-dispositions") {
        TestContext focused;
        testModelerUnclassifiedHandleTail(focused);
        testModelerAcDsRecordDispositions(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--acds-overlapping-record-headers") {
        TestContext focused;
        testModelerAcDsOverlappingRecordHeaders(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--legacy-layout-block-chains") {
        TestContext focused;
        testLegacyLayoutBlockChains(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--proxy-entity-dispatch") {
        TestContext focused;
        testProxyEntityDispatch(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--viewport-object-frames") {
        TestContext focused;
        testViewportObjectFrameSerialization(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--viewport-handles-section") {
        TestContext focused;
        testFileLevelViewportHandlesSection(focused);
        testFileLevelVportHandlesSectionR2004<dwgWriter18>(
            focused, DRW::AC1018, "AC1018");
        testFileLevelVportHandlesSectionR2004<dwgWriter27>(
            focused, DRW::AC1027, "AC1027");
        testFileLevelVportHandlesSectionR2004<dwgWriter32>(
            focused, DRW::AC1032, "AC1032");
        testFileLevelViewportHandlesSectionModern(focused);
        testFileLevelViewportHandlesSectionR21(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--r11-unsupported-markers") {
        TestContext focused;
        testR11UnsupportedMarkersFailClosed(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--r11-paper-space-projection") {
        TestContext focused;
        testR11PaperSpaceProjection(focused);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 3
        && std::string(argv[1]) == "--write-r11-paper-space-control") {
        TestContext focused;
        testR11PaperSpaceProjection(focused, argv[2]);
        std::cout << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }

    return std::nullopt;
}


int main(int argc, char** argv) {
    if (const auto result = dispatchReaderMatrixFirst(argc, argv))
        return *result;
    if (const auto result = dispatchReaderMatrixSecond(argc, argv))
        return *result;

    TestContext context;
#ifdef _WIN32
    const auto trace = [](const char* name) { std::cerr << "DWG matrix: " << name << '\n'; };
#else
    const auto trace = [](const char*) {};
#endif
    testR2007CrcLiteralVectors(context);
    testDisjointRangeIndex(context);
    testBoundedPolylineStagingGrowth(context);
    testJournalledCompoundIsolation(context);
    testJournalledCompoundSelfReference(context);
    testJournalledSharedCompoundChildren(context);
    testJournalledInsertForeignEntity(context);
    testJournalledUndeclaredInsertChild(context);
    testResidualDwgEntitySweep(context);
    testPolylineStageRollbackTranscript(context);
    testLocatedPolylineCallbackPublication(context);
    testInsertAttributeStagingIndex(context);
    testProxyEntityDispatch(context);
    testViewportObjectFrameSerialization(context);
    testFileLevelViewportHandlesSection(context);
    testFileLevelVportHandlesSectionR2004<dwgWriter18>(
        context, DRW::AC1018, "AC1018");
    testFileLevelVportHandlesSectionR2004<dwgWriter27>(
        context, DRW::AC1027, "AC1027");
    testFileLevelVportHandlesSectionR2004<dwgWriter32>(
        context, DRW::AC1032, "AC1032");
    testFileLevelViewportHandlesSectionModern(context);
    testFileLevelViewportHandlesSectionR21(context);
    testExactUnknownSectionNames(context);
    testR2004DataPageLogicalTail(context);
    testR2004SystemPagePhysicalExtent(context);
    testAcDbPlaceholderClassDispatch(context);
    testR2007DataPageProfiles(context);
    testR2007SectionMapPageExtent(context);
    testR2004SectionMapPublication(context);
    testR2004SystemTerminators(context);
    testModelerBlockRecordDispatch(context);
    testBackgroundClassDispatch(context);
    testLayerIndexReferenceDispatch(context);
    testIdBufferReferenceDispatch(context);
    testGroupMemberRoleDispatch(context);
    testR14RenderRawRetention(context);
    testBlockRecordXrefIndexRetention(context);
    testBlockRecordReachabilityComparison(context);
    testLegacyLayoutBlockChains(context);
    testModelerBlockWalkRejectsBadOwnership(context);
    testOrphanEntitySweepRecovery(context);
    testSpaceBlockDelimiterOwner(context);
    testEntitySpaceFromBlockRecord(context);
    testErasedBlockRecordTableRecovery(context);
    testAppIdControlCountBoundary(context);
    testUcsControlCountBoundary(context);
    testMixedMissingBlockOwnership(context);
    testBoundedEedApplicationChunks(context);
    testMalformedEedEntityDoesNotBlockFollowingEntity(context);
    testModelerInsertTargetResolution(context);
    testErasedInsertTarget(context);
    testStagedFrameCustody(context);
    testModelerAcDsBodyDispatch(context);
    testModelerAcDsRegionDispatch(context);
    testModelerUnclassifiedHandleTail(context);
    testModelerRelativeHistoryDisposition(context);
    testModelerAcDsRecordDispositions(context);
    testModelerAcDsOverlappingRecordHeaders(context);
    testModelerAcDsDataIndexOrder(context);
    testModelerAcDsBlobPageChain(context);
    testBoundedFork(context);
    testHeaderSectionBounds(context);
    testHeaderDateTimeEncoding(context);
    testHeaderVersionEnvelopes(context);
    trace("named-object dictionary");
    testDwgNodReference(context);
    trace("header compatibility");
    testHeaderCompatibilityProfile(context);
    trace("AC1027 entity handle order");
    testAc1027CommonEntityHandleOrder(context);
    trace("tracked header read");
    testTrackedHeaderRead(context);
    trace("public header read");
    testHeaderPublicRead(context);
    trace("header reference roles");
    testHeaderReferenceRoles(context);
    trace("header current references");
    testHeaderCurrentReferences(context);
    trace("header writers");
    testHeaderWriters(context);
    trace("header writer sealing");
    testHeaderWriterSealingFailures(context);
    trace("operation admission");
    testDwgOperationAdmission(context);
    trace("version dispatch");
    testVersionDispatch(context);
    trace("legacy reader controls");
    testR140RepeatFailsClosed(context);
    trace("R11 unsupported markers");
    testR11UnsupportedMarkersFailClosed(context);
    trace("R140 header bounds");
    testR140HeaderBounds(context);
    trace("R140 load");
    testR140LoadFailsClosed(context);
    trace("R140 shape");
    testR140ShapeFailsClosed(context);
    trace("R140 endrep");
    testR140EndrepFailsClosed(context);
    trace("buffer rejection");
    testReadBufferRejection(context);
    trace("section names");
    testSectionNameMatrix(context);
    trace("UTF16 section names");
    testSectionNameUtf16Framing(context);
    trace("R2007 class footer");
    testR2007ClassStringFooter(context);
    trace("template fields");
    testTemplateFields(context);
    trace("template description");
    testTemplateDescriptionCallback(context);
    trace("template public matrix");
    testTemplatePublicMatrix(context);
    trace("template publication");
    testTemplateFilePublication(context);
    if (context.failures != 0) {
        std::cerr << context.failures << " DWG reader matrix assertion(s) failed\n";
        return 1;
    }
    std::cout << "DWG reader matrix tests: PASS\n";
    return 0;
}
