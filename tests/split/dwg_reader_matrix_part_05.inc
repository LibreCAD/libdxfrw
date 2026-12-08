#line 9741 "tests/dwg_reader_matrix_tests.cpp"
namespace {
void testModelerUnclassifiedHandleTail(TestContext& t) {
    constexpr std::uint32_t first = 0xA30u, corrected = 0xA31u;
    constexpr std::uint32_t following = 0xA32u, owner = 0x730u;
    for (const auto type : {DRW::REGION, DRW::BODY}) {
        const auto objectType = type == DRW::REGION ? 37u : 39u;
        for (const int mode : {0, 1, 2, 3, 4}) {
            std::ofstream output;
            DRW_Header header;
            ModelerDispatchFrameWriter writer(&output, &header);
            const bool built = writer.encodeAcDsModeler(type, objectType, first, owner, {}, mode)
                && writer.encodeAcDsModeler(type, objectType, corrected, owner)
                && writer.encodeLine(following, owner);
            t.expect(built && writer.objectOffsets().size() == 3u,
                     "REGION/BODY tail and following frames build");
            if (!built || writer.objectOffsets().size() != 3u) continue;
            auto bytes = writer.buffer();
            dwgRW parent("");
            ProxyEntityDispatchReader<dwgReader27> reader(bytes, &parent, DRW::AC1027);
            ModelerTailDispatchSink sink;
            const auto& offsets = writer.objectOffsets();
            bool failed = false;
            const bool firstRead = reader.readFrame(bytes, objectType, first, offsets[0].second, sink, &failed);
            const bool rawOnly = mode != 0;
            t.expect(firstRead && !failed && sink.rawEntityCallbacks.size() == 1u
                         && sink.modeler.size() == (rawOnly ? 0u : 1u)
                         && reader.incompleteEntities() == (rawOnly ? 1u : 0u),
                     "unclassified tail is delivered raw only and reported");
            if (!sink.rawEntityCallbacks.empty()) {
                const auto& raw = sink.rawEntityCallbacks.front();
                dwgBuffer stream(bytes.data(), bytes.size());
                DwgObjectFrame original;
                const bool readOriginal = original.readAt(stream, DRW::AC1027, offsets[0].second);
                t.expect(readOriginal && raw.m_rawBytes == original.body()
                             && raw.m_handle == first && raw.m_objectType == objectType
                             && (!rawOnly || (raw.m_recordName.empty() && !raw.m_typedPayloadValidated)),
                         "raw callback retains exact unqualified source frame");
            }
            const bool retry = reader.readFrame(bytes, objectType, corrected, offsets[1].second, sink, &failed);
            const bool lineRead = reader.readFrame(bytes, 19u, following, offsets[2].second, sink, &failed);
            t.expect(retry && lineRead && !failed && !sink.modeler.empty()
                         && sink.modeler.back().entity.handle == corrected
                         && !sink.modeler.back().entity.m_hasDwgHistoryHandleField
                         && sink.modeler.back().entity.m_dwgHistoryHandleFieldSpan.m_bitSize == 0u
                         && sink.lines.size() == 1u && sink.lines.front().handle == following,
                     "same-reader clean retry and following LINE remain readable");
        }
    }

    std::ofstream output;
    DRW_Header header;
    ModelerDispatchFrameWriter writer(&output, &header);
    if (!writer.encodeAcDsModeler(DRW::REGION, 37u, first, owner, {}, 1)) {
        t.expect(false, "journaled REGION tail frame builds");
        return;
    }
    auto bytes = writer.buffer();
    const auto offset = writer.objectOffsets().front().second;
    for (const bool coverage : {false, true}) {
        dwgRW parent("");
        ProxyEntityDispatchReader<dwgReader27> reader(bytes, &parent, DRW::AC1027);
        ModelerTailDispatchSink sink;
        t.expect(reader.journalFrame(bytes, 37u, first, offset, sink, false, coverage)
                     && reader.incompleteEntities() == 0u && sink.rawEntityCallbacks.empty(),
                 "discarded journal does not report or deliver skipped entity");
        sink.throwRaw = true;
        t.expect(!reader.journalFrame(bytes, 37u, first, offset, sink, true, coverage)
                     && reader.incompleteEntities() == 0u,
                 "raw callback failure does not count a committed loss");
        sink.throwRaw = false;
        if (coverage) {
            sink.throwPublication = true;
            t.expect(!reader.journalFrame(bytes, 37u, first, offset, sink, true, true)
                         && reader.incompleteEntities() == 0u,
                     "publication callback failure does not count a committed loss");
            sink.throwPublication = false;
            ModelerTailDispatchSink correlated;
            const bool published = reader.journalFrame(
                bytes, 37u, first, offset, correlated, true, true);
            t.expect(published && reader.incompleteEntities() == 1u
                         && correlated.rawEntityCallbacks.size() == 1u
                         && correlated.publications.size() == 1u
                         && correlated.publications[0].m_carrier
                             == DRW_DwgFramePublication::Carrier::Raw
                         && correlated.publications[0].m_recordName
                             == correlated.rawEntityCallbacks[0].m_recordName,
                     "committed raw frame and publication share their identity");
        }
        sink.legacyNoop = true;
        t.expect(reader.journalFrame(bytes, 37u, first, offset, sink, true, coverage,
                                     !coverage)
                     && reader.incompleteEntities() == (coverage ? 2u : 1u)
                     && sink.modeler.empty(),
                 "legacy no-op raw callback and repeated receipt report one skipped entity");
    }
    std::ofstream solidOutput;
    DRW_Header solidHeader;
    ModelerDispatchFrameWriter solidWriter(&solidOutput, &solidHeader);
    const bool solidBuilt = solidWriter.encodeAcDsModeler(
        DRW::E3DSOLID, 38u, first, owner, {}, 1);
    t.expect(solidBuilt, "3DSOLID typed-history control builds");
    if (solidBuilt) {
        auto solidBytes = solidWriter.buffer();
        dwgRW parent("");
        ProxyEntityDispatchReader<dwgReader27> reader(solidBytes, &parent, DRW::AC1027);
        ModelerTailDispatchSink sink;
        t.expect(reader.readFrame(solidBytes, 38u, first,
                                  solidWriter.objectOffsets().front().second, sink)
                     && reader.incompleteEntities() == 0u && sink.modeler.size() == 1u
                     && sink.modeler.front().entity.m_hasDwgHistoryHandleField
                     && sink.modeler.front().entity.m_historyHandle == 0xCAFEu,
                 "3DSOLID retains existing typed history behavior");
    }
    for (const auto version : {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
      for (const int mode : {5, 6, 7, 8, 9}) {
        std::ofstream widthOutput;
        DRW_Header widthHeader;
        ModelerDispatchFrameWriter widthWriter(&widthOutput, &widthHeader, version);
        const bool built = widthWriter.encodeAcDsModeler(
                DRW::E3DSOLID, 38u, first, owner, {}, mode)
            && widthWriter.encodeAcDsModeler(DRW::E3DSOLID, 38u, corrected, owner, {}, 1)
            && widthWriter.encodeLine(following, owner);
        t.expect(built && widthWriter.objectOffsets().size() == 3u,
                 "3DSOLID history-width frames build");
        if (!built || widthWriter.objectOffsets().size() != 3u) continue;
        auto widthBytes = widthWriter.buffer();
        const auto& offsets = widthWriter.objectOffsets();
        dwgRW widthParent("");
        ProxyEntityDispatchReader<dwgReader27> widthReader(
            widthBytes, &widthParent, version);
        ModelerTailDispatchSink widthSink;
        bool frameFailure = false;
        const bool read = widthReader.readFrame(widthBytes, 38u, first,
                                                offsets[0].second, widthSink, &frameFailure);
        const bool representable = mode >= 7;
        const std::uint32_t expected = mode == 9 ? 0u : mode == 8 ? UINT32_MAX : 0xCAFEu;
        t.expect(read == representable
                     && widthSink.modeler.size() == (representable ? 1u : 0u)
                     && widthSink.rawEntityCallbacks.size() == (representable ? 1u : 0u)
                     && (!representable
                         || (widthSink.modeler.front().entity.m_historyHandle == expected
                             && widthSink.modeler.front().entity.m_dwgHistoryHandleField.ref64 == expected)),
                 "3DSOLID only publishes representable history identity");
        const auto directRead = [&](ModelerHistoryDirectProbe& direct,
                                    std::uint32_t offset) {
            dwgBuffer envelope(widthBytes.data(), widthBytes.size());
            DwgObjectFrame frame;
            if (!frame.readAt(envelope, version, offset)) return false;
            dwgBuffer body(frame.body().data(), frame.body().size());
            if (body.getObjType(version) != 38) return false;
            body.resetPosition();
            return direct.parseDwg(version, &body, frame.bodyBitSize());
        };
        ModelerHistoryDirectProbe direct;
        direct.m_historyHandle = 123u;
        const bool directParsed = directRead(direct, offsets[0].second);
        t.expect(directParsed == representable
                     && (representable ? direct.m_historyHandle == expected
                         : direct.m_historyHandle == 0u && !direct.m_hasDwgHistoryHandleField),
                 "direct modeler parse resets a rejected wide history reference");
        t.expect(directRead(direct, offsets[1].second)
                     && direct.m_historyHandle == 0xCAFEu,
                 "same modeler retries after history-width refusal");
        const bool retry = widthReader.readFrame(widthBytes, 38u, corrected,
                                                 offsets[1].second, widthSink, &frameFailure);
        const bool lineRead = widthReader.readFrame(widthBytes, 19u, following,
                                                    offsets[2].second, widthSink, &frameFailure);
        t.expect(retry && lineRead && !frameFailure && !widthSink.modeler.empty()
                     && widthSink.modeler.back().entity.m_historyHandle == 0xCAFEu
                     && widthSink.lines.size() == 1u,
                 "3DSOLID width failure leaves corrected and following frames readable");
    }
    }
    std::ofstream blockOutput;
    DRW_Header blockHeader;
    ModelerDispatchFrameWriter blockWriter(&blockOutput, &blockHeader);
    const bool blockBuilt = blockWriter.encodeAcDsModeler(
        DRW::REGION, 37u, first, owner, {}, 1)
        && blockWriter.encodeLine(following, owner);
    t.expect(blockBuilt, "block-scoped REGION and LINE frames build");
    if (blockBuilt) {
        for (const int failure : {0, 1, 2}) {
            auto source = blockWriter.buffer();
            dwgRW parent("");
            ModelerDispatchReader reader(
                std::make_unique<dwgBuffer>(source.data(), source.size()), &parent);
            reader.setFormatVersion(DRW::AC1027);
            auto blockOwner = std::make_unique<DRW_Block_Record>();
            DRW_Block_Record* block = blockOwner.get();
            block->handle = owner; block->name = "MODELERTAIL";
            DwgBlockOwnershipTestAccess::setEntityHandles(*block, {first, following});
            reader.blockRecordmap.emplace(owner, block);
            (void)blockOwner.release();
            const auto& offsets = blockWriter.objectOffsets();
            reader.ObjectMap.emplace(first, objHandle(37u, first, offsets[0].second));
            reader.ObjectMap.emplace(following, objHandle(19u, following, offsets[1].second));
            ModelerTailDispatchSink sink;
            sink.throwRaw = failure == 1;
            sink.throwLine = failure == 2;
            dwgBuffer input(source.data(), source.size());
            const bool walked = reader.walkBlockRecordEntities(block, &input, sink, owner, owner);
            // A failed callback also contributes the walker's existing
            // failed-record count; a published REGION contributes one more.
            t.expect(walked == (failure == 0)
                         && reader.entityParseFailures() == (failure == 2 ? 2u : 1u)
                         && sink.modeler.empty(),
                     "block journal counts published loss and separate callback failures");
        }
    }
}

void testModelerRelativeHistoryDisposition(TestContext& t) {
    constexpr std::uint32_t first = 0xA30u, corrected = 0xA31u;
    constexpr std::uint32_t following = 0xA32u, owner = 0x730u;
    // This framed generator owns the R2010+ layout. R2007 uses the separate
    // inline-modeler fixture in dwg_local_roundtrip_tests.cpp.
    for (const auto version : {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const int mode : {2, 10, 11, 12, 13, 14, 15, 16, 17, 18}) {
            const std::string label = " version=" + std::to_string(version)
                                      + " mode=" + std::to_string(mode);
            std::ofstream output;
            DRW_Header header;
            ModelerDispatchFrameWriter writer(&output, &header, version);
            const bool built = writer.encodeAcDsModeler(
                    DRW::E3DSOLID, 38u, first, owner, {}, mode)
                && writer.encodeAcDsModeler(
                    DRW::E3DSOLID, 38u, corrected, owner, {}, 1)
                && writer.encodeLine(following, owner);
            t.expect(built && writer.objectOffsets().size() == 3u,
                     "relative history and following frames build" + label);
            if (!built || writer.objectOffsets().size() != 3u)
                continue;
            auto bytes = writer.buffer();
            const auto& offsets = writer.objectOffsets();
            dwgRW parent("");
            ProxyEntityDispatchReader<dwgReader27> reader(bytes, &parent, version);
            ModelerTailDispatchSink sink;
            bool frameFailure = false;
            const bool read = reader.readFrame(bytes, 38u, first,
                                               offsets[0].second, sink, &frameFailure);
            t.expect(!read && sink.modeler.empty() && sink.rawEntityCallbacks.empty(),
                     "relative history is not published as absolute or null" + label);

            const auto directRead = [&](ModelerHistoryDirectProbe& direct,
                                        std::uint32_t offset) {
                dwgBuffer envelope(bytes.data(), bytes.size());
                DwgObjectFrame frame;
                if (!frame.readAt(envelope, version, offset)) return false;
                dwgBuffer body(frame.body().data(), frame.body().size());
                if (body.getObjType(version) != 38) return false;
                body.resetPosition();
                return direct.parseDwg(version, &body, frame.bodyBitSize());
            };
            ModelerHistoryDirectProbe direct;
            direct.m_historyHandle = 123u;
            const bool directParsed = directRead(direct, offsets[0].second);
            t.expect(!directParsed && direct.m_historyHandle == 0u
                         && !direct.m_hasDwgHistoryHandleField
                         && !direct.m_dwgHistoryHandleFieldSpan.m_parseComplete
                         && direct.m_dwgHistoryHandleFieldSpan.m_bitSize == 0u,
                     "relative history failure resets the modeler" + label);
            t.expect(directRead(direct, offsets[1].second)
                         && direct.m_historyHandle == 0xCAFEu,
                     "corrected history succeeds on the same modeler" + label);
            frameFailure = false;
            const bool retry = reader.readFrame(bytes, 38u, corrected,
                                                offsets[1].second, sink, &frameFailure);
            const bool lineRead = reader.readFrame(bytes, 19u, following,
                                                   offsets[2].second, sink, &frameFailure);
            t.expect(retry && lineRead && !frameFailure && !sink.modeler.empty()
                         && sink.modeler.back().entity.m_historyHandle == 0xCAFEu
                         && sink.lines.size() == 1u && sink.lines.front().handle == following,
                     "same-reader corrected history and following LINE succeed" + label);
        }
        for (const int mode : {1, 9, 19}) {
            std::ofstream output;
            DRW_Header header;
            ModelerDispatchFrameWriter writer(&output, &header, version);
            const bool built = writer.encodeAcDsModeler(
                DRW::E3DSOLID, 38u, first, owner, {}, mode);
            t.expect(built && writer.objectOffsets().size() == 1u,
                     "absolute and typed-null history control builds");
            if (!built || writer.objectOffsets().size() != 1u)
                continue;
            auto bytes = writer.buffer();
            dwgRW parent("");
            ProxyEntityDispatchReader<dwgReader27> reader(bytes, &parent, version);
            ModelerTailDispatchSink sink;
            const bool read = reader.readFrame(bytes, 38u, first,
                                               writer.objectOffsets()[0].second, sink);
            t.expect(read && sink.modeler.size() == 1u
                         && sink.rawEntityCallbacks.size() == 1u
                         && sink.modeler[0].entity.m_hasDwgHistoryHandleField
                         && sink.modeler[0].entity.m_historyHandle
                              == (mode == 1 ? 0xCAFEu : 0u),
                     "absolute and typed-null history remain readable");
        }
    }
}

void testModelerAcDsRecordDispositions(TestContext& t) {
    constexpr std::uint32_t blockHandle = 0x740u;
    constexpr std::uint32_t missingRecordSolid = 0xA40u;
    constexpr std::uint32_t wrongHandleSolid = 0xA41u;
    constexpr std::uint32_t duplicateRecordSolid = 0xA42u;
    static constexpr std::uint8_t signature[] = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e'};
    std::vector<std::uint8_t> firstPayload(std::begin(signature),
                                          std::end(signature));
    firstPayload.insert(firstPayload.end(), {0x21u, 0x43u});
    std::vector<std::uint8_t> secondPayload(std::begin(signature),
                                           std::end(signature));
    secondPayload.insert(secondPayload.end(), {0x54u, 0x76u});
    std::vector<std::uint8_t> thirdPayload(std::begin(signature),
                                          std::end(signature));
    thirdPayload.insert(thirdPayload.end(), {0x87u, 0x65u});

    struct WalkResult {
        bool captured;
        bool walked;
        std::size_t callbacks;
        std::uint32_t callbackHandle;
        std::uint32_t callbackOwner;
        bool hasDataStorage;
        bool hasLinkedRecord;
        std::uint16_t modelerVersion;
        std::vector<std::uint8_t> linkedPayload;
        std::size_t parsedRecords;
        std::size_t linkFailures;
        std::size_t orphans;
    };
    const auto runWalk = [=](std::uint32_t solidHandle,
                             const std::vector<AcDsTestRecord>& records) {
        std::ofstream output;
        DRW_Header header;
        ModelerDispatchFrameWriter writer(&output, &header);
        if (!writer.encodeAcDsSolid(solidHandle, blockHandle))
            return WalkResult{false, false, 0u, DRW::NoHandle,
                              DRW::NoHandle, false, false, 0u, {}, 0u, 0u, 0u};

        std::vector<std::uint8_t> sourceBytes = writer.buffer();
        const std::vector<std::uint8_t> rawSection =
            makeInlineAcDsSection(records);
        if (rawSection.empty())
            return WalkResult{false, false, 0u, DRW::NoHandle,
                              DRW::NoHandle, false, false, 0u, {}, 0u, 0u, 0u};

        dwgRW parent("");
        auto blockOwner = std::make_unique<DRW_Block_Record>();
        DRW_Block_Record* block = blockOwner.get();
        block->handle = blockHandle;
        block->name = "ACDS_DISPOSITION_TEST";
        DwgBlockOwnershipTestAccess::setEntityHandles(*block, {solidHandle});
        ModelerDispatchReader reader(
            std::unique_ptr<dwgBuffer>(new dwgBuffer(
                sourceBytes.data(), sourceBytes.size())),
            &parent);
        reader.setFormatVersion(DRW::AC1027);
        reader.blockRecordmap.emplace(blockHandle, block);
        (void)blockOwner.release(); // reader owns block-record values.
        reader.ObjectMap.emplace(solidHandle,
                                 objHandle(38u, solidHandle, 0u));
        reader.setPrototypeSectionData(rawSection);
        const bool captured = reader.captureDataStorageSection();
        if (!captured) {
            reader.finalizeDataStorage();
            return WalkResult{false, false, 0u, DRW::NoHandle,
                              DRW::NoHandle, false, false, 0u, {},
                              reader.parsedDataStorageRecords(),
                              reader.dataStorageLinkFailures(),
                              reader.dataStorageOrphans()};
        }

        dwgBuffer objectStream(sourceBytes.data(), sourceBytes.size());
        ModelerDispatchSink sink;
        sink.activeWalkOwner = blockHandle;
        const bool walked = reader.walkBlockRecordEntities(
            block, &objectStream, sink, blockHandle, blockHandle);
        reader.finalizeDataStorage();
        WalkResult result{captured, walked, sink.modeler.size(),
                          DRW::NoHandle, DRW::NoHandle, false, false, 0u,
                          {}, reader.parsedDataStorageRecords(),
                          reader.dataStorageLinkFailures(),
                          reader.dataStorageOrphans()};
        if (!sink.modeler.empty()) {
            const ModelerDispatchSink::OwnedSolid& solid =
                sink.modeler.front();
            result.callbackHandle = solid.entity.handle;
            result.callbackOwner = solid.walkOwner;
            result.hasDataStorage = solid.entity.hasDataStorageBinaryData();
            result.hasLinkedRecord = solid.entity.hasDataStorageRecord;
            result.modelerVersion = solid.entity.m_modelerVersion;
            result.linkedPayload = solid.entity.dataStorageData;
        }
        return result;
    };

    const WalkResult missing = runWalk(missingRecordSolid, {});
    const WalkResult wrongHandle = runWalk(
        wrongHandleSolid, {{wrongHandleSolid + 1u, firstPayload}});
    const WalkResult duplicate = runWalk(
        duplicateRecordSolid, {{duplicateRecordSolid, firstPayload},
                               {duplicateRecordSolid, secondPayload},
                               {duplicateRecordSolid, thirdPayload}});
    t.expect(missing.captured && missing.walked && missing.callbacks == 1u
                 && missing.callbackHandle == missingRecordSolid
                 && missing.callbackOwner == blockHandle
                 && missing.hasDataStorage && !missing.hasLinkedRecord
                 && missing.modelerVersion == 168u
                 && missing.linkedPayload.empty()
                 && missing.parsedRecords == 0u
                 && missing.linkFailures == 1u && missing.orphans == 0u,
             "missing AcDs record stays explicit while the typed solid callback survives");
    t.expect(wrongHandle.captured && wrongHandle.walked
                 && wrongHandle.callbacks == 1u
                 && wrongHandle.callbackHandle == wrongHandleSolid
                 && wrongHandle.hasDataStorage && !wrongHandle.hasLinkedRecord
                 && wrongHandle.modelerVersion == 168u
                 && wrongHandle.linkedPayload.empty()
                 && wrongHandle.parsedRecords == 1u
                 && wrongHandle.linkFailures == 1u && wrongHandle.orphans == 1u,
             "wrong-handle AcDs record is not attached and is reported orphaned");
    t.expect(duplicate.captured && duplicate.walked
                 && duplicate.callbacks == 1u
                 && duplicate.callbackHandle == duplicateRecordSolid
                 && duplicate.hasDataStorage && duplicate.hasLinkedRecord
                 && duplicate.modelerVersion == 2u
                 && duplicate.linkedPayload == thirdPayload
                 && duplicate.parsedRecords == 3u
                 && duplicate.linkFailures == 0u && duplicate.orphans == 2u,
             "three duplicate AcDs records keep the deterministic preferred payload and expose the others as orphans");

    const std::vector<std::uint8_t> duplicateSectionBytes =
        makeInlineAcDsSection({{duplicateRecordSolid, firstPayload},
                               {duplicateRecordSolid, secondPayload},
                               {duplicateRecordSolid, thirdPayload}});
    const DRW_DataStorageSection duplicateSection = DRW_parseDataStorage(
        duplicateSectionBytes, DRW::AC1027);
    const auto duplicateDiagnostic = std::find_if(
        duplicateSection.diagnostics.cbegin(),
        duplicateSection.diagnostics.cend(),
        [](const DRW_DataStorageDiagnostic& diagnostic) {
            return diagnostic.code == "datastorage-duplicate-record-handle";
        });
    const auto duplicateIndexes = duplicateSection.recordIndexesByHandle.find(
        duplicateRecordSolid);
    const auto duplicateKeyIndexes =
        duplicateSection.recordIndexesByHandleKey.find("A42");
    const DRW_DataStorageRecord* preferredDuplicate =
        duplicateSection.findRecordByHandle(duplicateRecordSolid);
    t.expect(duplicateSection.records.size() == 3u
                 && duplicateSection.duplicateRecordHandleKeys
                        == std::vector<UTF8STRING>{"A42"}
                 && duplicateIndexes
                        != duplicateSection.recordIndexesByHandle.end()
                 && duplicateIndexes->second
                        == std::vector<std::size_t>{0u, 1u, 2u}
                 && duplicateKeyIndexes
                        != duplicateSection.recordIndexesByHandleKey.end()
                 && duplicateKeyIndexes->second
                        == std::vector<std::size_t>{0u, 1u, 2u}
                 && preferredDuplicate == &duplicateSection.records[2]
                 && duplicateDiagnostic != duplicateSection.diagnostics.cend()
                 && duplicateDiagnostic->message.find("selected record 2")
                        != std::string::npos
                 && duplicateDiagnostic->handle == duplicateRecordSolid
                 && duplicateDiagnostic->hasHandle
                 && duplicateDiagnostic->offset
                        == duplicateSection.records[2].recordOffset
                 && duplicateDiagnostic->hasOffset,
             "three-record duplicate index diagnostic reports the final preferred record and preserves every source index");
}

void testModelerAcDsOverlappingRecordHeaders(TestContext& t) {
    constexpr std::uint32_t firstHandle = 0xA60u;
    constexpr std::uint32_t secondHandle = 0xA61u;
    constexpr std::uint32_t followingHandle = 0xA62u;
    const auto payload = [](std::uint8_t marker) {
        static constexpr std::uint8_t signature[] = {
            'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i',
            'l', 'e'};
        std::vector<std::uint8_t> bytes(std::begin(signature),
                                        std::end(signature));
        bytes.push_back(marker);
        return bytes;
    };
    const std::vector<std::uint8_t> firstPayload = payload(0x10u);
    const std::vector<std::uint8_t> secondPayload = payload(0x20u);
    const std::vector<std::uint8_t> followingPayload = payload(0x30u);
    std::vector<std::uint8_t> sectionBytes = makeInlineAcDsSection({
        {firstHandle, firstPayload},
        {secondHandle, secondPayload},
        {followingHandle, followingPayload}});
    t.expect(!sectionBytes.empty(),
             "three independent AC1027 data records are generated for the overlapping-header control");
    if (sectionBytes.empty())
        return;

    // The second DataIndex row now points one byte into the first fixed-size
    // 20-byte record header. The third row and header remain independently
    // bounded and valid.
    constexpr std::size_t dataIndexOffset = 192u;
    constexpr std::size_t dataIndexEntriesOffset = dataIndexOffset + 56u;
    const auto putU32 = [&sectionBytes](std::size_t offset,
                                        std::uint32_t value) {
        for (unsigned byte = 0; byte < 4u; ++byte) {
            sectionBytes[offset + byte] =
                static_cast<std::uint8_t>(value >> (byte * 8u));
        }
    };
    putU32(dataIndexEntriesOffset + 12u + 4u, 1u);

    const DRW_DataStorageSection parsed = DRW_parseDataStorage(
        sectionBytes, DRW::AC1027);
    const std::size_t overlapDiagnostics = static_cast<std::size_t>(
        std::count_if(parsed.diagnostics.cbegin(), parsed.diagnostics.cend(),
            [](const DRW_DataStorageDiagnostic& diagnostic) {
                return diagnostic.code
                    == "datastorage-record-header-overlap";
            }));
    const DRW_DataStorageRecord* following =
        parsed.findRecordByHandle(followingHandle);
    t.expect(!parsed.structurallyValid && !parsed.replayAllowed
                 && overlapDiagnostics >= 2u
                 && parsed.findRecordByHandle(firstHandle) == nullptr
                 && parsed.findRecordByHandle(secondHandle) == nullptr
                 && following != nullptr
                 && following->payload == followingPayload,
             "partially overlapping 20-byte DataIndex record headers are refused while an independent following record remains readable");
}

void testModelerAcDsDataIndexOrder(TestContext& t) {
    constexpr std::uint32_t blockHandle = 0x750u;
    constexpr std::uint32_t lineSentinelHandle = 0xA55u;
    const std::vector<std::uint32_t> callbackOrder {
        0xA54u, 0xA53u, 0xA52u, 0xA51u};
    const auto makePayload = [](const char* signature, std::uint8_t marker) {
        const std::string prefix(signature);
        std::vector<std::uint8_t> payload(prefix.begin(), prefix.end());
        payload.push_back(marker);
        return payload;
    };
    const std::map<std::uint32_t, std::vector<std::uint8_t>> payloadByHandle {
        {0xA51u, makePayload("ACIS BinaryFile", 0x51u)},
        {0xA52u, makePayload("ASM BinaryFile4", 0x52u)},
        {0xA53u, makePayload("ACIS BinaryFile", 0x53u)},
        {0xA54u, makePayload("ASM BinaryFile4", 0x54u)}};
    // The directory rows, physical record stream, numeric handle order, and
    // entity callback order are four distinct permutations.
    const std::vector<AcDsTestRecord> physicalRecords {
        {0xA52u, payloadByHandle.at(0xA52u)},
        {0xA54u, payloadByHandle.at(0xA54u)},
        {0xA51u, payloadByHandle.at(0xA51u)},
        {0xA53u, payloadByHandle.at(0xA53u)}};
    const std::vector<std::size_t> dataIndexOrder {3u, 2u, 0u, 1u};

    std::ofstream output;
    DRW_Header header;
    ModelerDispatchFrameWriter writer(&output, &header);
    bool generated = true;
    for (std::uint32_t handle : callbackOrder)
        generated = generated && writer.encodeAcDsSolid(handle, blockHandle);
    generated = generated
        && writer.encodeLine(lineSentinelHandle, blockHandle);
    t.expect(generated,
             "four source-authored AC1027 modeler frames and a following LINE are generated");
    if (!generated)
        return;

    const std::vector<std::uint8_t> baseSection =
        makeInlineAcDsSection(physicalRecords, dataIndexOrder);
    const std::vector<std::uint8_t> rawSection =
        addStaleSecondaryAcDsSegmentIndexWithOrphanData(baseSection);
    t.expect(!rawSection.empty(),
             "four-record AcDs section with a stale secondary segidx is generated in memory");
    if (rawSection.empty())
        return;

    const DRW_DataStorageSection staleIndexParsed = DRW_parseDataStorage(
        rawSection, DRW::AC1027);
    t.expect(staleIndexParsed.structurallyValid
                 && staleIndexParsed.replayAllowed
                 && staleIndexParsed.segments.size() == 4u
                 && staleIndexParsed.records.size() == physicalRecords.size()
                 && staleIndexParsed.findRecordByHandle(0xA50u) == nullptr,
             "live segidx remains fully readable when its first row names a stale secondary index");

    std::vector<std::uint8_t> oversizedIndex = rawSection;
    const auto putU32 = [](std::vector<std::uint8_t>& bytes,
                           std::size_t offset, std::uint32_t value) {
        for (unsigned index = 0; index < 4u; ++index)
            bytes[offset + index] = static_cast<std::uint8_t>(value >> (index * 8u));
    };
    const auto readU32 = [](const std::vector<std::uint8_t>& bytes,
                            std::size_t offset) {
        return static_cast<std::uint32_t>(bytes[offset])
            | (static_cast<std::uint32_t>(bytes[offset + 1u]) << 8u)
            | (static_cast<std::uint32_t>(bytes[offset + 2u]) << 16u)
            | (static_cast<std::uint32_t>(bytes[offset + 3u]) << 24u);
    };

    std::vector<std::uint8_t> duplicateDataIndexRow = rawSection;
    const auto dataIndexSegment = std::find_if(
        staleIndexParsed.segments.cbegin(), staleIndexParsed.segments.cend(),
        [](const DRW_DataStorageSegment& segment) {
            return segment.kind == DRW_DataStorageSegmentKind::DataIndex;
        });
    bool duplicateRowControlBuilt =
        dataIndexSegment != staleIndexParsed.segments.cend();
    if (duplicateRowControlBuilt) {
        const std::size_t firstRow = static_cast<std::size_t>(
            dataIndexSegment->offset
            + DRW_DataStorageConst::SEGMENT_HEADER_SIZE + 8u);
        const std::size_t secondRow =
            firstRow + DRW_DataStorageConst::DATA_INDEX_ENTRY_SIZE;
        if (firstRow > duplicateDataIndexRow.size()
            || duplicateDataIndexRow.size() - firstRow
                   < 2u * DRW_DataStorageConst::DATA_INDEX_ENTRY_SIZE) {
            duplicateRowControlBuilt = false;
        } else {
            std::copy_n(duplicateDataIndexRow.cbegin()
                            + static_cast<std::ptrdiff_t>(firstRow),
                        DRW_DataStorageConst::DATA_INDEX_ENTRY_SIZE,
                        duplicateDataIndexRow.begin()
                            + static_cast<std::ptrdiff_t>(secondRow));
        }
    }
    t.expect(duplicateRowControlBuilt,
             "a generated duplicate DataIndex target control is in bounds");
    if (duplicateRowControlBuilt) {
        const DRW_DataStorageSection duplicateIndexParsed =
            DRW_parseDataStorage(duplicateDataIndexRow, DRW::AC1027);
        const auto duplicateIndexDiagnostic = std::find_if(
            duplicateIndexParsed.diagnostics.cbegin(),
            duplicateIndexParsed.diagnostics.cend(),
            [](const DRW_DataStorageDiagnostic& diagnostic) {
                return diagnostic.code
                    == "datastorage-duplicate-data-index-entry";
            });
        t.expect(!duplicateIndexParsed.structurallyValid
                     && !duplicateIndexParsed.replayAllowed
                     && duplicateIndexDiagnostic
                            != duplicateIndexParsed.diagnostics.cend()
                     && duplicateIndexParsed.dataIndexEntries.size()
                            + 1u == staleIndexParsed.dataIndexEntries.size()
                     && duplicateIndexParsed.records.size() + 1u
                            == staleIndexParsed.records.size(),
                 "duplicate DataIndex record locations are diagnosed and cannot be replayed");
    }

    if (duplicateRowControlBuilt) {
        const std::size_t firstRow = static_cast<std::size_t>(
            dataIndexSegment->offset
            + DRW_DataStorageConst::SEGMENT_HEADER_SIZE + 8u);
        const std::size_t secondRow =
            firstRow + DRW_DataStorageConst::DATA_INDEX_ENTRY_SIZE;
        std::vector<std::uint8_t> duplicateTargetDifferentSchema = rawSection;
        std::copy_n(duplicateTargetDifferentSchema.cbegin()
                        + static_cast<std::ptrdiff_t>(firstRow),
                    DRW_DataStorageConst::DATA_INDEX_ENTRY_SIZE,
                    duplicateTargetDifferentSchema.begin()
                        + static_cast<std::ptrdiff_t>(secondRow));
        putU32(duplicateTargetDifferentSchema, secondRow + 8u,
               readU32(duplicateTargetDifferentSchema, firstRow + 8u) + 1u);
        const DRW_DataStorageSection differentSchemaIndexParsed =
            DRW_parseDataStorage(duplicateTargetDifferentSchema, DRW::AC1027);
        const bool differentSchemaDuplicateDiagnosed = std::any_of(
            differentSchemaIndexParsed.diagnostics.cbegin(),
            differentSchemaIndexParsed.diagnostics.cend(),
            [](const DRW_DataStorageDiagnostic& diagnostic) {
                return diagnostic.code
                    == "datastorage-duplicate-data-index-entry";
            });
        t.expect(differentSchemaDuplicateDiagnosed
                     && !differentSchemaIndexParsed.structurallyValid
                     && !differentSchemaIndexParsed.replayAllowed
                     && differentSchemaIndexParsed.dataIndexEntries.size()
                            + 1u == staleIndexParsed.dataIndexEntries.size()
                     && differentSchemaIndexParsed.records.size() + 1u
                            == staleIndexParsed.records.size(),
                 "a repeated physical DataIndex target remains ambiguous even when its schema index differs");
    }

    const auto recordSegment = std::find_if(
        staleIndexParsed.segments.cbegin(), staleIndexParsed.segments.cend(),
        [](const DRW_DataStorageSegment& segment) {
            return segment.kind == DRW_DataStorageSegmentKind::Data;
        });
    std::vector<const DRW_DataStorageRecord*> recordsByPayloadOffset;
    if (recordSegment != staleIndexParsed.segments.cend()) {
        for (const DRW_DataStorageRecord& record : staleIndexParsed.records) {
            if (record.segmentIndex == recordSegment->index)
                recordsByPayloadOffset.push_back(&record);
        }
        std::sort(recordsByPayloadOffset.begin(), recordsByPayloadOffset.end(),
                  [](const DRW_DataStorageRecord* lhs,
                     const DRW_DataStorageRecord* rhs) {
                      return lhs->recordLocalOffset < rhs->recordLocalOffset;
                  });
    }
    const bool malformedBoundaryControlBuilt =
        recordsByPayloadOffset.size() >= 3u
        && recordsByPayloadOffset[1]->recordLocalOffset
               > recordsByPayloadOffset[0]->recordLocalOffset + 3u;
    t.expect(malformedBoundaryControlBuilt,
             "a generated malformed-entry boundary control is in bounds");
    if (malformedBoundaryControlBuilt) {
        const DRW_DataStorageRecord& predecessor =
            *recordsByPayloadOffset[0];
        const DRW_DataStorageRecord& malformed =
            *recordsByPayloadOffset[1];
        const DRW_DataStorageRecord& suffix = *recordsByPayloadOffset[2];
        const std::uint32_t nextRecordDistance =
            malformed.recordLocalOffset - predecessor.recordLocalOffset;
        const std::size_t malformedHeaderOffset = static_cast<std::size_t>(
            recordSegment->offset
            + DRW_DataStorageConst::SEGMENT_HEADER_SIZE
            + malformed.localOffset);
        std::vector<std::uint8_t> malformedHeaderBoundary = rawSection;
        putU32(malformedHeaderBoundary,
               static_cast<std::size_t>(predecessor.recordOffset),
               nextRecordDistance - 3u);
        putU32(malformedHeaderBoundary, malformedHeaderOffset,
               DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE - 1u);

        const DRW_DataStorageSection rejectedMalformedBoundary =
            DRW_parseDataStorage(malformedHeaderBoundary, DRW::AC1027);
        bool predecessorBoundaryDiagnostic = false;
        bool malformedHeaderDiagnostic = false;
        for (const DRW_DataStorageDiagnostic& diagnostic :
             rejectedMalformedBoundary.diagnostics) {
            predecessorBoundaryDiagnostic = predecessorBoundaryDiagnostic
                || (diagnostic.code
                        == "datastorage-record-payload-out-of-record"
                    && diagnostic.handle == predecessor.handle);
            malformedHeaderDiagnostic = malformedHeaderDiagnostic
                || (diagnostic.code == "datastorage-record-entry-invalid"
                    && diagnostic.handle == malformed.handle);
        }
        const DRW_DataStorageRecord* retainedSuffix =
            rejectedMalformedBoundary.findRecordByHandle(suffix.handle);
        t.expect(!rejectedMalformedBoundary.structurallyValid
                     && !rejectedMalformedBoundary.replayAllowed
                     && predecessorBoundaryDiagnostic
                     && malformedHeaderDiagnostic
                     && rejectedMalformedBoundary.findRecordByHandle(
                            predecessor.handle) == nullptr
                     && rejectedMalformedBoundary.findRecordByHandle(
                            malformed.handle) == nullptr
                     && retainedSuffix != nullptr
                     && retainedSuffix->payload == suffix.payload,
                 "an undersized indexed record header still bounds its predecessor and leaves a following valid record readable");
    }

    putU32(oversizedIndex, 32u, 8u);
    const DRW_DataStorageSection boundedIndex = DRW_parseDataStorage(
        oversizedIndex, DRW::AC1027);
    const bool countWasCapped = std::any_of(
        boundedIndex.diagnostics.begin(), boundedIndex.diagnostics.end(),
        [](const DRW_DataStorageDiagnostic& diagnostic) {
            return diagnostic.code == "datastorage-count-capped";
        });
    t.expect(countWasCapped && !boundedIndex.structurallyValid
                 && !boundedIndex.replayAllowed
                 && boundedIndex.segments.size() == 6u,
             "oversized live segidx count is capped by its own extent despite a stale row-zero reference");

    std::vector<std::uint8_t> invalidExtent = rawSection;
    const std::size_t segmentIndexOffset = readU32(rawSection, 24u);
    putU32(invalidExtent, segmentIndexOffset + 16u,
           std::numeric_limits<std::uint32_t>::max());
    const DRW_DataStorageSection invalidExtentParsed = DRW_parseDataStorage(
        invalidExtent, DRW::AC1027);
    const bool invalidExtentDiagnosed = std::any_of(
        invalidExtentParsed.diagnostics.begin(),
        invalidExtentParsed.diagnostics.end(),
        [](const DRW_DataStorageDiagnostic& diagnostic) {
            return diagnostic.code == "datastorage-segment-index-size-invalid";
        });
    t.expect(invalidExtentDiagnosed
                 && !invalidExtentParsed.structurallyValid
                 && !invalidExtentParsed.replayAllowed
                 && invalidExtentParsed.segments.empty(),
             "out-of-bounds live segidx extent fails closed before reading directory rows");

    std::vector<std::uint8_t> sourceBytes = writer.buffer();
    dwgRW parent("");
    auto blockOwner = std::make_unique<DRW_Block_Record>();
    DRW_Block_Record* block = blockOwner.get();
    block->handle = blockHandle;
    block->name = "ACDS_INDEX_ORDER_TEST";
    std::vector<std::uint32_t> entityOrder = callbackOrder;
    entityOrder.push_back(lineSentinelHandle);
    DwgBlockOwnershipTestAccess::setEntityHandles(*block, entityOrder);
    ModelerDispatchReader reader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(
            sourceBytes.data(), sourceBytes.size())),
        &parent);
    reader.setFormatVersion(DRW::AC1027);
    reader.blockRecordmap.emplace(blockHandle, block);
    (void)blockOwner.release(); // reader owns block-record values.
    for (const auto& object : writer.objectOffsets()) {
        const std::uint32_t objectType = object.first == lineSentinelHandle
            ? 19u : 38u;
        reader.ObjectMap.emplace(
            object.first, objHandle(objectType, object.first, object.second));
    }
    reader.setPrototypeSectionData(rawSection);
    const bool captured = reader.captureDataStorageSection();
    t.expect(captured && reader.rawDataStorageSections() == 1u
                 && reader.parsedDataStorageRecords() == callbackOrder.size()
                 && reader.rawDataStorageSectionEquals(rawSection),
             "reordered DataIndex rows retain exact raw section and all typed records");
    if (!captured)
        return;

    dwgBuffer objectStream(sourceBytes.data(), sourceBytes.size());
    AcDsOrderDispatchSink sink;
    sink.activeWalkOwner = blockHandle;
    const bool walked = reader.walkBlockRecordEntities(
        block, &objectStream, sink, blockHandle, blockHandle);
    reader.finalizeDataStorage();

    bool linksMatch = walked && sink.modeler.size() == callbackOrder.size();
    const auto handleKey = [](std::uint32_t handle) {
        std::ostringstream text;
        text << std::uppercase << std::hex << handle;
        return text.str();
    };
    if (linksMatch) {
        for (std::size_t index = 0; index < callbackOrder.size(); ++index) {
            const auto& modeler = sink.modeler[index];
            const std::uint32_t expectedHandle = callbackOrder[index];
            const auto expectedPayload = payloadByHandle.find(expectedHandle);
            if (expectedPayload == payloadByHandle.end()
                || modeler.walkOwner != blockHandle
                || modeler.entity.handle != expectedHandle
                || !modeler.entity.hasDataStorageRecord
                || modeler.entity.dataStorageHandle != expectedHandle
                || modeler.entity.dataStorageHandleKey
                       != handleKey(expectedHandle)
                || modeler.entity.dataStorageData != expectedPayload->second) {
                linksMatch = false;
                break;
            }
        }
    }
    if (!linksMatch) {
        std::cerr << "AcDs DataIndex order diagnostic: walked=" << walked
                  << " callbacks=" << sink.modeler.size()
                  << " linkFailures=" << reader.dataStorageLinkFailures()
                  << " orphans=" << reader.dataStorageOrphans() << '\n';
        for (const auto& modeler : sink.modeler) {
            std::cerr << "  handle=" << std::hex << modeler.entity.handle
                      << " linked=" << modeler.entity.hasDataStorageRecord
                      << " linkedHandle=" << modeler.entity.dataStorageHandle
                      << " payloadBytes=" << std::dec
                      << modeler.entity.dataStorageData.size() << '\n';
        }
    }
    t.expect(linksMatch,
             "DataIndex handle/offset links beat physical, numeric, and callback ordering");
    t.expect(reader.dataStorageLinkFailures() == 0u
                 && reader.dataStorageOrphans() == 0u,
             "all reordered AcDs records resolve exactly once without orphans");
    const bool lineSentinelMatch = walked && sink.lines.size() == 1u
        && sink.lines.front().handle == lineSentinelHandle
        && sink.lines.front().basePoint.x == 71.0
        && sink.lines.front().basePoint.y == 83.0
        && sink.lines.front().secPoint.x == 97.0
        && sink.lines.front().secPoint.y == 101.0;
    t.expect(lineSentinelMatch,
             "alternate ASM/ACIS DataStorage records preserve the following LINE");

    dwgRW ambiguousParent("");
    auto ambiguousBlockOwner = std::make_unique<DRW_Block_Record>();
    DRW_Block_Record* ambiguousBlock = ambiguousBlockOwner.get();
    ambiguousBlock->handle = blockHandle;
    ambiguousBlock->name = "ACDS_AMBIGUOUS_INDEX_TEST";
    DwgBlockOwnershipTestAccess::setEntityHandles(*ambiguousBlock, entityOrder);
    ModelerDispatchReader ambiguousReader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(
            sourceBytes.data(), sourceBytes.size())),
        &ambiguousParent);
    ambiguousReader.setFormatVersion(DRW::AC1027);
    ambiguousReader.blockRecordmap.emplace(blockHandle, ambiguousBlock);
    (void)ambiguousBlockOwner.release();
    for (const auto& object : writer.objectOffsets()) {
        const std::uint32_t objectType = object.first == lineSentinelHandle
            ? 19u : 38u;
        ambiguousReader.ObjectMap.emplace(
            object.first, objHandle(objectType, object.first, object.second));
    }
    ambiguousReader.setPrototypeSectionData(duplicateDataIndexRow);
    const bool ambiguousCaptured =
        ambiguousReader.captureDataStorageSection();
    const bool noAmbiguousPublication = !ambiguousCaptured
        && ambiguousReader.rawDataStorageSections() == 0u
        && ambiguousReader.parsedDataStorageRecords() == 0u
        && !ambiguousReader.rawDataStorageSectionEquals(duplicateDataIndexRow);
    t.expect(noAmbiguousPublication,
             "structurally ambiguous DataIndex refuses atomic raw/typed section publication before the entity walk");
    ambiguousReader.setPrototypeSectionData(rawSection);
    const bool repairedCapture = ambiguousReader.captureDataStorageSection();
    t.expect(repairedCapture
                 && ambiguousReader.rawDataStorageSectionEquals(rawSection)
                 && ambiguousReader.parsedDataStorageRecords()
                        == callbackOrder.size(),
             "valid DataIndex section captures cleanly after the ambiguous capture refusal on the same reader");
}

void testModelerAcDsBlobPageChain(TestContext& t) {
    constexpr std::uint32_t blockHandle = 0x760u;
    constexpr std::uint32_t solidHandle = 0xA80u;
    const AcDsBlobTestSection generated = makeTwoPageAcDsSection(solidHandle);
    t.expect(!generated.bytes.empty() && !generated.payload.empty(),
             "source-authored two-page Blob01 AcDs chain is generated in memory");
    if (generated.bytes.empty() || generated.payload.empty())
        return;

    std::ofstream output;
    DRW_Header header;
    ModelerDispatchFrameWriter writer(&output, &header);
    const bool frameGenerated = writer.encodeAcDsSolid(
        solidHandle, blockHandle, {0x5A5u});
    t.expect(frameGenerated,
             "modeler frame for two-page AcDs linkage is generated in memory");
    if (!frameGenerated)
        return;
    std::vector<std::uint8_t> sourceBytes = writer.buffer();

    dwgRW parent("");
    struct ReaderFixture {
        std::unique_ptr<ModelerDispatchReader> reader;
        DRW_Block_Record* block = nullptr;
    };
    const auto makeReader = [&](const std::vector<std::uint8_t>& sectionBytes) {
        ReaderFixture fixture;
        fixture.reader.reset(new ModelerDispatchReader(
            std::unique_ptr<dwgBuffer>(new dwgBuffer(
                sourceBytes.data(), sourceBytes.size())),
            &parent));
        fixture.reader->setFormatVersion(DRW::AC1027);
        auto blockOwner = std::make_unique<DRW_Block_Record>();
        fixture.block = blockOwner.get();
        fixture.block->handle = blockHandle;
        fixture.block->name = "ACDS_BLOB_PAGE_CHAIN_TEST";
        DwgBlockOwnershipTestAccess::setEntityHandles(
            *fixture.block, {solidHandle});
        fixture.reader->blockRecordmap.emplace(blockHandle, fixture.block);
        (void)blockOwner.release(); // Reader owns block-record values.
        fixture.reader->ObjectMap.emplace(
            solidHandle, objHandle(38u, solidHandle,
                                   writer.modelerObjectOffset(solidHandle)));
        fixture.reader->setPrototypeSectionData(sectionBytes);
        return fixture;
    };

    ReaderFixture valid = makeReader(generated.bytes);
    const bool captured = valid.reader->captureDataStorageSection();
    const DRW_DataStorageRecord* record =
        valid.reader->parsedDataStorageRecord(solidHandle);
    const bool pageMetadataMatches = record != nullptr
        && record->isBlobReference
        && record->blobTotalByteLength == generated.payload.size()
        && record->blobPageCount == 2u
        && record->blobPageByteSize
               == generated.firstPageByteLength
        && record->blobLastPageByteSize == generated.secondPageByteLength
        && record->blobPages.size() == 2u
        && record->blobPages[0].segmentIndex == 4u
        && record->blobPages[0].byteLength
               == generated.firstPageByteLength
        && record->blobPages[1].segmentIndex == 3u
        && record->blobPages[1].byteLength == generated.secondPageByteLength
        && record->blobPayloadRetained
        && record->payload == generated.payload;
    if (!captured || !pageMetadataMatches) {
        std::cerr << "AcDs Blob01 chain diagnostic: captured=" << captured
                  << " raw=" << valid.reader->rawDataStorageSections()
                  << " records=" << valid.reader->parsedDataStorageRecords()
                  << " record=" << (record != nullptr);
        if (record != nullptr) {
            std::cerr << " blob=" << record->isBlobReference
                      << " handle=" << record->handle
                      << " segment=" << record->segmentIndex
                      << " local=" << record->localOffset
                      << " recordLocal=" << record->recordLocalOffset
                      << " entrySize=" << record->entrySize
                      << " dataSize=" << record->dataByteLength
                      << " recordOffset=" << record->recordOffset
                      << " dataOffset=" << record->dataOffset
                      << " total=" << record->blobTotalByteLength
                      << " pages=" << record->blobPageCount
                      << " pageSize=" << record->blobPageByteSize
                      << " lastPage=" << record->blobLastPageByteSize
                      << " retained=" << record->blobPayloadRetained
                      << " payload=" << record->payload.size();
        }
        std::cerr << '\n';
    }
    t.expect(captured && valid.reader->rawDataStorageSections() == 1u
                 && valid.reader->parsedDataStorageRecords() == 1u
                 && valid.reader->rawDataStorageSectionEquals(generated.bytes)
                 && pageMetadataMatches,
             "out-of-physical-order Blob01 pages assemble from validated descriptor order");
    if (!captured || !pageMetadataMatches)
        return;

    dwgBuffer objectStream(sourceBytes.data(), sourceBytes.size());
    ModelerDispatchSink sink;
    sink.activeWalkOwner = blockHandle;
    const bool walked = valid.reader->walkBlockRecordEntities(
        valid.block, &objectStream, sink, blockHandle, blockHandle);
    valid.reader->finalizeDataStorage();
    const bool linked = walked && sink.modeler.size() == 1u
        && sink.modelerMoveCallbacks == 1u
        && sink.rawEntityCallbacks.size() == 1u
        && sink.modeler.front().entity.handle == solidHandle
        && sink.modeler.front().entity.hasDataStorageRecord
        && sink.modeler.front().entity.dataStorageData == generated.payload
        && sink.modeler.front().entity.reactorHandles
               == std::vector<std::uint32_t>{0x5A5u}
        && sink.rawEntityCallbacks.front().m_handle == solidHandle
        && sink.rawEntityCallbacks.front().m_hasDataStorage
        && sink.rawEntityCallbacks.front().m_parentHandle == blockHandle
        && sink.rawEntityCallbacks.front().m_reactorHandles
               == std::vector<std::uint32_t>{0x5A5u}
        && !sink.rawEntityCallbacks.front().m_rawBytes.empty();
    t.expect(linked && valid.reader->dataStorageLinkFailures() == 0u
                 && valid.reader->dataStorageOrphans() == 0u,
             "assembled Blob01 bytes link to their owning modeler entity without loss");

    const AcDsBlobTestSection thresholdGenerated = makeTwoPageAcDsSection(
        solidHandle,
        DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE, 1u);
    const DRW_DataStorageSection thresholdParsed = DRW_parseDataStorage(
        thresholdGenerated.bytes, DRW::AC1027);
    const DRW_DataStorageRecord* thresholdRecord =
        thresholdParsed.findRecordByHandle(solidHandle);
    t.expect(thresholdParsed.structurallyValid && thresholdRecord != nullptr
                 && thresholdRecord->isBlobReference
                 && thresholdRecord->blobTotalByteLength
                        == DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE + 1u
                 && thresholdRecord->blobPages.size() == 2u
                 && thresholdRecord->blobPages[0].byteLength
                        == DRW_DataStorageConst::DATA_RECORD_INLINE_MAX_SIZE
                 && thresholdRecord->blobPages[1].byteLength == 1u
                 && thresholdRecord->payload == thresholdGenerated.payload,
             "first payload byte above the direct-record limit uses Blob01 pages");

    const AcDsBlobTestSection onePageAtCap = makeTwoPageAcDsSection(
        solidHandle, DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE, 0u);
    const DRW_DataStorageSection onePageParsed = DRW_parseDataStorage(
        onePageAtCap.bytes, DRW::AC1027);
    const DRW_DataStorageRecord* onePageRecord =
        onePageParsed.findRecordByHandle(solidHandle);
    t.expect(onePageParsed.structurallyValid && onePageRecord != nullptr
                 && onePageRecord->isBlobReference
                 && onePageRecord->blobTotalByteLength
                        == DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE
                 && onePageRecord->blobPageCount == 1u
                 && onePageRecord->blobPages.size() == 1u
                 && onePageRecord->blobPages.front().byteLength
                        == DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE
                 && onePageRecord->payload == onePageAtCap.payload,
             "one-page Blob01 accepts the exact page-size cap");

    const AcDsBlobTestSection twoPagesOverCap = makeTwoPageAcDsSection(
        solidHandle, DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE, 1u);
    const DRW_DataStorageSection twoPagesParsed = DRW_parseDataStorage(
        twoPagesOverCap.bytes, DRW::AC1027);
    const DRW_DataStorageRecord* twoPagesRecord =
        twoPagesParsed.findRecordByHandle(solidHandle);
    t.expect(twoPagesParsed.structurallyValid && twoPagesRecord != nullptr
                 && twoPagesRecord->blobPageCount == 2u
                 && twoPagesRecord->blobTotalByteLength
                        == DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE + 1u
                 && twoPagesRecord->blobPages.size() == 2u
                 && twoPagesRecord->blobPages[0].byteLength
                        == DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE
                 && twoPagesRecord->blobPages[1].byteLength == 1u
                 && twoPagesRecord->payload == twoPagesOverCap.payload,
             "Blob01 rolls into a second page immediately above the page-size cap");

    const auto putU32 = [](std::vector<std::uint8_t>& bytes,
                           std::size_t offset, std::uint32_t value) {
        for (unsigned index = 0; index < 4u; ++index)
            bytes[offset + index] = static_cast<std::uint8_t>(
                value >> (index * 8u));
    };
    const auto putU64 = [&putU32](std::vector<std::uint8_t>& bytes,
                                  std::size_t offset, std::uint64_t value) {
        putU32(bytes, offset, static_cast<std::uint32_t>(value));
        putU32(bytes, offset + 4u, static_cast<std::uint32_t>(value >> 32u));
    };
    struct Mutation {
        const char* name;
        std::size_t offset;
        std::uint64_t value;
        bool wide;
    };
    const std::array<Mutation, 4> malformedCases {{
        {"missing page segment", generated.secondPageReferenceOffset, 99u, false},
        {"duplicate page ordinal", generated.secondPageHeaderOffset + 16u, 0u, false},
        {"incorrect page start offset", generated.secondPageHeaderOffset + 8u, 0u, true},
        {"mismatched page reference length", generated.secondPageReferenceOffset + 4u, 47u, false}}};
    for (const Mutation& mutation : malformedCases) {
        std::vector<std::uint8_t> malformed = generated.bytes;
        if (mutation.wide)
            putU64(malformed, mutation.offset, mutation.value);
        else
            putU32(malformed, mutation.offset,
                   static_cast<std::uint32_t>(mutation.value));
        ReaderFixture invalid = makeReader(malformed);
        const bool invalidAccepted =
            invalid.reader->captureDataStorageSection();
        t.expect(!invalidAccepted
                     && invalid.reader->rawDataStorageSections() == 0u
                     && invalid.reader->parsedDataStorageRecords() == 0u
                     && invalid.reader->parsedDataStorageRecord(solidHandle)
                            == nullptr,
                 std::string("malformed Blob01 chain is rejected atomically: ")
                     + mutation.name);
    }
}

void testOwnedUnsupportedObjectJournalEvent(TestContext& t) {
    dwgRW parent("");
    std::vector<std::uint8_t> inputBytes{0u};
    auto readerBuffer = std::unique_ptr<dwgBuffer>(
        new dwgBuffer(inputBytes.data(), inputBytes.size()));
    ModelerDispatchReader reader(std::move(readerBuffer), &parent);

    DRW_UnsupportedObject raw;
    raw.m_isEntity = true;
    raw.m_handle = 0xC01u;
    raw.m_rawBytes.assign(256u * 1024u, 0xA5u);
    const std::uint8_t* expectedFrame = raw.m_rawBytes.data();
    const std::size_t expectedFrameSize = raw.m_rawBytes.size();

    ModelerDispatchSink sink;
    sink.expectedRawEntityFrame = expectedFrame;
    sink.expectedRawEntityFrameSize = expectedFrameSize;
    bool firstDelivered = false;
    const bool secondDelivered = reader.replayOwnedUnsupportedObjectTwice(
        std::move(raw), sink, firstDelivered);
    t.expect(firstDelivered && !secondDelivered && raw.m_rawBytes.empty()
                 && sink.rawEntityFrameMatchesExpected
                 && sink.rawEntityCallbacks.size() == 1u
                 && sink.rawEntityCallbacks.front().m_rawBytes.size()
                        == expectedFrameSize,
             "raw entity journal event forwards to the legacy callback once without copying its frame");

    DRW_UnsupportedObject moveRaw;
    moveRaw.m_isEntity = true;
    moveRaw.m_handle = 0xC02u;
    moveRaw.m_rawBytes.assign(256u * 1024u, 0x5Au);
    const std::uint8_t* expectedMoveFrame = moveRaw.m_rawBytes.data();
    const std::size_t expectedMoveFrameSize = moveRaw.m_rawBytes.size();
    MoveAwareUnsupportedObjectSink moveSink;
    moveSink.expectedRawEntityFrame = expectedMoveFrame;
    moveSink.expectedRawEntityFrameSize = expectedMoveFrameSize;
    bool firstMoveDelivered = false;
    const bool secondMoveDelivered = reader.replayOwnedUnsupportedObjectTwice(
        std::move(moveRaw), moveSink, firstMoveDelivered);
    t.expect(firstMoveDelivered && !secondMoveDelivered
                 && moveRaw.m_rawBytes.empty()
                 && moveSink.rawEntityFrameMatchesExpected
                 && moveSink.rawEntityMoveCallbacks.size() == 1u
                 && moveSink.rawEntityMoveCallbacks.front().m_handle == 0xC02u
                 && moveSink.rawEntityMoveCallbacks.front().m_rawBytes.size()
                        == expectedMoveFrameSize
                 && moveSink.rawEntityMoveCallbacks.front().m_rawBytes.data()
                        == expectedMoveFrame
                 && moveSink.rawEntityMoveCallbacks.front().m_rawBytes.front()
                        == 0x5Au
                 && moveSink.rawEntityMoveCallbacks.front().m_rawBytes.back()
                        == 0x5Au,
             "move-aware raw-object callback retains the event allocation exactly once");
}

void testProxySubentityMarkerJournalEvent(TestContext& t) {
    class MarkerEventCapture final : public dx_iface {
    public:
        bool addProxySubentityMarker(std::uint32_t host,
                                    std::uint32_t marker) override {
            events.emplace_back(host, marker);
            return true;
        }
        std::vector<std::pair<std::uint32_t, std::uint32_t>> events;
    };

    dwgRW parent("");
    std::vector<std::uint8_t> inputBytes{0u};
    auto readerBuffer = std::unique_ptr<dwgBuffer>(
        new dwgBuffer(inputBytes.data(), inputBytes.size()));
    ModelerDispatchReader reader(std::move(readerBuffer), &parent);
    MarkerEventCapture capture;
    const bool replayed = reader.replayProxySubentityMarkerSequence(
        0x2856Eu, {0x1234u, 0x5678u}, capture);
    t.expect(replayed
                 && capture.events
                        == std::vector<std::pair<std::uint32_t,
                                                 std::uint32_t>>{
                               {0x2856Eu, 0x1234u},
                               {0x2856Eu, 0x5678u}},
             "proxy marker journal preserves source host and marker order");
}

void testR2004DataPageLogicalTail(TestContext& t) {
    constexpr std::uint32_t sectionId = 7u;
    constexpr std::uint64_t firstPageAddress = 0x100u;
    constexpr std::uint64_t secondPageAddress = 0x140u;
    constexpr std::uint64_t pageCapacity = 64u;
    const std::array<std::uint8_t, 7> firstLiterals{{
        'A', 'B', 'C', 'D', 'E', 'F', 'G'}};
    const std::array<std::uint8_t, 7> secondLiterals{{
        'W', 'X', 'Y', 'Z', '1', '2', '3'}};
    const auto firstExpected = expectedR2004PageOutput(firstLiterals);
    const auto secondExpected = expectedR2004PageOutput(secondLiterals);
    const auto makeFile = [firstPageAddress, secondPageAddress, sectionId,
                           pageCapacity, firstLiterals, secondLiterals]() {
        std::vector<std::uint8_t> bytes(0x180u, 0xccu);
        const auto first = makeR2004DataPageVector(
            firstPageAddress, sectionId, 0u, firstLiterals);
        const auto second = makeR2004DataPageVector(
            secondPageAddress, sectionId,
            static_cast<std::uint32_t>(pageCapacity), secondLiterals);
        std::copy(first.begin(), first.end(),
                  bytes.begin() + static_cast<std::ptrdiff_t>(firstPageAddress));
        std::copy(second.begin(), second.end(),
                  bytes.begin() + static_cast<std::ptrdiff_t>(secondPageAddress));
        return bytes;
    };
    const auto makeSection = [sectionId, pageCapacity, firstPageAddress,
                              secondPageAddress](std::uint64_t logicalSize) {
        dwgSectionInfo section;
        section.Id = static_cast<std::int32_t>(sectionId);
        section.name = "AcDb:AcDbObjects";
        section.compressed = 2u;
        section.maxSize = pageCapacity;
        section.size = logicalSize;
        dwgPageInfo first(1u, firstPageAddress, pageCapacity);
        first.dataSize = 12u;
        first.startOffset = 0u;
        dwgPageInfo second(2u, secondPageAddress, pageCapacity);
        second.dataSize = 12u;
        second.startOffset = pageCapacity;
        section.pages.emplace(1u, first);
        section.pages.emplace(2u, second);
        section.pageCount = section.pages.size();
        return section;
    };

    std::vector<std::uint8_t> bytes = makeFile();
    const std::vector<std::uint8_t> validBytes = bytes;
    DataPageDecodeProbe reader(bytes);
    dwgSectionInfo shortTailSection = makeSection(65u);
    std::unique_ptr<std::uint8_t[]> decoded(new std::uint8_t[4u]);
    std::fill_n(decoded.get(), 4u, std::uint8_t{0x5au});
    std::uint8_t* const priorDecoded = decoded.get();
    std::uint64_t logicalSize = 777u;

    // Corrupt a stored literal without resealing the checksum. The parser must
    // leave its caller's previously-published result intact on a later-page
    // failure, and the same production reader must accept the repaired bytes.
    bytes[static_cast<std::size_t>(secondPageAddress) + 33u] ^= 0x01u;
    const bool malformedRejected = !reader.decode(
        shortTailSection, decoded, logicalSize);
    const bool outputPreserved = decoded.get() == priorDecoded
        && logicalSize == 777u
        && std::all_of(decoded.get(), decoded.get() + 4u,
                       [](std::uint8_t value) { return value == 0x5au; });
    const bool checksumReported = std::any_of(
        reader.diagnostics().begin(), reader.diagnostics().end(),
        [](const DwgIntegrityDiagnostic& diagnostic) {
            return diagnostic.phase == DwgIntegrityPhase::DataPage
                && diagnostic.kind == DwgIntegrityCheckKind::DataPageChecksum;
        });
    t.expect(malformedRejected && outputPreserved && checksumReported,
             "production R2004 page decode keeps the prior section on checksum failure");

    std::copy(validBytes.begin(), validBytes.end(), bytes.begin());
    const bool shortTailDecoded = reader.decode(
        shortTailSection, decoded, logicalSize);
    bool shortTailMatches = shortTailDecoded && logicalSize == 65u
        && decoded[64u] == secondExpected[0];
    if (shortTailDecoded) {
        for (std::size_t index = 0; index < pageCapacity; ++index)
            shortTailMatches = shortTailMatches
                && decoded[index] == firstExpected[index];
    }
    t.expect(shortTailMatches,
             "production R2004 decode publishes only the one-byte logical prefix of a full final page");

    // Two written pages account for 128 bytes, while the declared section is
    // 129 bytes. The final all-zero page is omitted and must remain zero in the
    // checked rounded section allocation rather than being mistaken for EOF.
    dwgSectionInfo omittedZeroTailSection = makeSection(129u);
    std::unique_ptr<std::uint8_t[]> omittedZeroTail;
    std::uint64_t omittedLogicalSize = 0u;
    std::uint64_t expectedCapacity = 0u;
    const bool expectedCapacityValid = dwgSafety::sectionBufferCapacity(
        omittedZeroTailSection.size, omittedZeroTailSection.pages.size(),
        pageCapacity, expectedCapacity);
    const bool omittedZeroTailDecoded = reader.decode(
        omittedZeroTailSection, omittedZeroTail, omittedLogicalSize);
    bool omittedPagesMatch = omittedZeroTailDecoded
        && omittedLogicalSize == 129u && expectedCapacityValid
        && expectedCapacity == 192u && omittedZeroTail[128u] == 0u;
    if (omittedZeroTailDecoded) {
        for (std::size_t index = 0; index < pageCapacity; ++index) {
            omittedPagesMatch = omittedPagesMatch
                && omittedZeroTail[index] == firstExpected[index]
                && omittedZeroTail[pageCapacity + index] == secondExpected[index];
        }
    }
    t.expect(omittedPagesMatch,
             "production R2004 decode covers declared size beyond written-page estimate and preserves omitted zero tail");
}

void testR2004SystemPagePhysicalExtent(TestContext& t) {
    const std::vector<std::uint8_t> expected{
        0x31u, 0x42u, 0x53u, 0x64u, 0x75u, 0x86u, 0x97u, 0xa8u, 0xb9u};
    const std::vector<std::uint8_t> page = encodeR2004SystemPage(
        0x41630e3bu, expected);
    std::uint32_t pageType = 0u;
    std::uint32_t declaredSize = 0u;
    std::uint32_t compressedSize = 0u;
    std::uint32_t compressionType = 0u;
    const bool generated = !page.empty()
        && readLe32(page, 0u, pageType)
        && readLe32(page, 4u, declaredSize)
        && readLe32(page, 8u, compressedSize)
        && readLe32(page, 12u, compressionType)
        && pageType == 0x41630e3bu
        && declaredSize == expected.size()
        && compressionType == 2u
        && compressedSize != 0u
        && page.size() == 20u + compressedSize;
    t.expect(generated,
             "ODA R2004 system-page layout control encodes a checksummed compressed payload");
    if (!generated)
        return;

    R2004SystemPageDecodeProbe reader(page);
    std::vector<std::uint8_t> decoded(expected.size(), 0x5au);
    const bool truncatedRejected = !reader.decode(
        page, page.size() - 1u, decoded);
    const bool priorOutputPreserved = std::all_of(
        decoded.begin(), decoded.end(),
        [](std::uint8_t value) { return value == 0x5au; });
    const bool physicalRangeReported = std::any_of(
        reader.diagnostics().begin(), reader.diagnostics().end(),
        [](const DwgIntegrityDiagnostic& diagnostic) {
            return diagnostic.phase == DwgIntegrityPhase::PageMap
                && diagnostic.kind == DwgIntegrityCheckKind::PageRange
                && diagnostic.severity == DwgIntegritySeverity::Error
                && diagnostic.offsetSpace
                    == DwgIntegrityAddressSpace::PhysicalFile
                && diagnostic.hasPageId && diagnostic.pageId == 1u
                && diagnostic.hasFileOffset && diagnostic.fileOffset == 0u;
        });
    t.expect(truncatedRejected && priorOutputPreserved
                 && physicalRangeReported,
             "R2004 system-page parser refuses a payload clipped by one byte before publishing output");

    const bool correctedRetry = reader.decode(page, page.size(), decoded)
        && decoded == expected;
    t.expect(correctedRetry,
             "same R2004 reader accepts the complete system page after a truncated-page refusal");
}

void testR2007CrcLiteralVectors(TestContext& t) {
    struct CrcVector {
        std::size_t size;
        std::uint64_t mirrored;
        std::uint64_t normal;
    };
    static constexpr std::array<CrcVector, 10> vectors {{
        {0u, 0x0000000000000000ULL, 0xffffffffffffffffULL},
        {1u, 0x0000000000000000ULL, 0xffffffffffffffffULL},
        {2u, 0x7ad870c830358979ULL, 0xbd0f1e145615c96cULL},
        {3u, 0x7c597e6d13d6cd9bULL, 0xd51b1643ffa54dd0ULL},
        {4u, 0x7f2c53757a0706b7ULL, 0x50f47eaca94df860ULL},
        {5u, 0x9da22f6e10ade5bbULL, 0x9b895620f7b29de7ULL},
        {6u, 0x8c88d81dcba78edbULL, 0xddd932f6d0d8fb9dULL},
        {7u, 0x269a47788330ed56ULL, 0x5c7b616af77a7afeULL},
        {8u, 0xfbedb39c6c14d211ULL, 0x5bcf3d8b641c9387ULL},
        {9u, 0xac038ef44cf30c5fULL, 0x2ee8359452a5cd8dULL}
    }};
    static constexpr std::array<std::uint8_t, 9> bytes {{
        0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u
    }};

    // Literal basis rows from ODA v5.4.1 §5.12.2, not generated by the
    // production or test-local polynomial code. These span the byte table.
    static constexpr std::array<std::pair<std::uint8_t, std::uint64_t>, 8> odaBasis {{
        {1u, 0x7ad870c830358979ULL}, {2u, 0xf5b0e190606b12f2ULL},
        {4u, 0xc038e5739841b68fULL}, {8u, 0xab28ecb46814fe75ULL},
        {16u, 0x7d08ff3b88be6f81ULL}, {32u, 0xfa11fe77117cdf02ULL},
        {64u, 0xdf7adabd7a6e2d6fULL}, {128u, 0x95ac9329ac4bc9b5ULL}
    }};
    for (const auto& row : odaBasis) {
        const std::uint8_t byte = row.first;
        t.expect(dwgUtil::crc64Mirrored(0u, &byte, 1u) == row.second,
                 "mirrored CRC matches ODA table basis byte "
                     + std::to_string(byte));
    }

    for (const auto& vector : vectors) {
        const auto expectedMirrored = r2007CrcBitwiseReference(
            0u, bytes.data(), vector.size, true);
        const auto expectedNormal = r2007CrcBitwiseReference(
            0u, bytes.data(), vector.size, false);
        t.expect(expectedMirrored == vector.mirrored,
                 "ODA literal mirrored CRC vector length "
                     + std::to_string(vector.size));
        t.expect(expectedNormal == vector.normal,
                 "ODA literal normal CRC vector length "
                     + std::to_string(vector.size));
        t.expect(dwgUtil::crc64Mirrored(0u, bytes.data(), vector.size)
                     == vector.mirrored,
                 "production mirrored CRC matches literal length "
                     + std::to_string(vector.size));
        t.expect(dwgUtil::crc64Normal(0u, bytes.data(), vector.size)
                     == vector.normal,
                 "production normal CRC matches literal length "
                     + std::to_string(vector.size));
    }

    struct SeedVector {
        std::uint64_t seed;
        std::uint64_t size;
        std::uint64_t expected;
    };
    static constexpr std::array<SeedVector, 5> seedVectors {{
        {0u, 0u, 0xe1d87185ffd9613cULL},
        {0u, 1u, 0x37dc097cffd61d3fULL},
        {0u, 8u, 0x91f5313dffbf4154ULL},
        {0x123456789abcdef0ULL, 0u, 0x40230a1108083e0cULL},
        {0x123456789abcdef0ULL, 300u, 0x0c19200904349190ULL}
    }};
    for (const auto& vector : seedVectors) {
        t.expect(r2007UpdateSeed1Reference(vector.seed, vector.size)
                     == vector.expected,
                 "independent ODA UpdateSeed1 recurrence length "
                     + std::to_string(vector.size));
        t.expect(dwgUtil::updateSeed1(vector.seed, vector.size)
                     == vector.expected,
                 "ODA UpdateSeed1 literal vector length "
                     + std::to_string(vector.size));
    }
}

void testR2007DataPageProfiles(TestContext& t) {
    const auto align32 = [](std::uint64_t value, std::uint64_t& aligned) {
        std::uint64_t adjusted = 0;
        if (!dwgSafety::add(value, 31u, adjusted))
            return false;
        aligned = adjusted & ~std::uint64_t{31u};
        return true;
    };
    const auto makePattern = [](std::size_t size, std::uint8_t seed) {
        std::vector<std::uint8_t> data(size);
        for (std::size_t i = 0; i < size; ++i)
            data[i] = static_cast<std::uint8_t>(seed + i * 37u + (i >> 2u));
        return data;
    };
    const auto makeRawPage = [&](const std::vector<std::uint8_t>& payload) {
        std::uint64_t physicalSize = 0;
        const bool aligned = align32(payload.size(), physicalSize);
        if (!aligned || physicalSize > std::numeric_limits<std::size_t>::max())
            return std::vector<std::uint8_t>{};
        std::vector<std::uint8_t> page(
            static_cast<std::size_t>(physicalSize), 0u);
        std::copy(payload.begin(), payload.end(), page.begin());
        return page;
    };
    const auto makeRsPage = [&](const std::vector<std::uint8_t>& payload,
                                std::uint64_t encoding) {
        std::vector<std::uint8_t> page;
        std::uint64_t alignedSize = 0;
        std::uint64_t numerator = 0;
        std::uint64_t blockCount = 0;
        std::uint64_t paddedSize = 0;
        std::uint64_t encodedSize = 0;
        std::uint64_t physicalSize = 0;
        if (payload.empty()
            || !dwgSafety::alignUp8(payload.size(), alignedSize)
            || !dwgSafety::add(alignedSize, 250u, numerator))
            return page;
        blockCount = numerator / 251u;
        if (blockCount == 0
            || !dwgSafety::multiply(blockCount, 251u, paddedSize)
            || !dwgSafety::multiply(blockCount, 255u, encodedSize)
            || !align32(encodedSize, physicalSize)
            || paddedSize > std::numeric_limits<std::size_t>::max()
            || encodedSize > std::numeric_limits<std::size_t>::max()
            || physicalSize > std::numeric_limits<std::size_t>::max())
            return page;
        std::vector<std::uint8_t> padded(
            static_cast<std::size_t>(paddedSize), 0u);
        std::copy(payload.begin(), payload.end(), padded.begin());
        page.resize(static_cast<std::size_t>(physicalSize), 0u);
        const bool encoded = encoding == 1u
            ? dwgRSCodec::encode251(padded.data(), page.data(),
                                    static_cast<std::uint32_t>(blockCount))
            : encoding == 4u
                ? dwgRSCodec::encode251I(
                      padded.data(), page.data(),
                      static_cast<std::uint32_t>(blockCount))
                : false;
        if (!encoded)
            page.clear();
        return page;
    };
    const auto setChecksums = [](dwgPageInfo& page,
                                 const std::vector<std::uint8_t>& compressed,
                                 const std::vector<std::uint8_t>& logical) {
        page.crc = dwgUtil::crc64Mirrored(
            dwgUtil::updateSeed1(0u, compressed.size()), compressed.data(),
            compressed.size());
        page.checksum = dwgUtil::checksum21(0u, logical.data(),
                                            logical.size());
    };
    const auto copyPage = [](std::vector<std::uint8_t>& file,
                             std::uint64_t address,
                             const std::vector<std::uint8_t>& page) {
        if (address > file.size()
            || page.size() > file.size() - static_cast<std::size_t>(address))
            return false;
        std::copy(page.begin(), page.end(),
                  file.begin() + static_cast<std::ptrdiff_t>(address));
        return true;
    };

    constexpr std::uint64_t firstAddress = 0x100u;
    const std::vector<std::uint8_t> firstLogical = makePattern(300u, 0x19u);
    const std::vector<std::uint8_t> secondLogical = makePattern(300u, 0x83u);
    const std::vector<std::uint8_t> rawPage = makeRawPage(firstLogical);
    t.expect(!rawPage.empty(), "AC1021 verbatim page vector is generated");
    if (rawPage.empty())
        return;

    for (const std::uint64_t encoding : {1u, 4u}) {
        const std::vector<std::uint8_t> encodedSecond =
            makeRsPage(secondLogical, encoding);
        t.expect(!encodedSecond.empty(),
                 "AC1021 RS page vector is generated for section encoding "+
                     std::to_string(encoding));
        if (encodedSecond.empty())
            continue;
        const std::uint64_t secondAddress = firstAddress + rawPage.size();
        std::vector<std::uint8_t> file(
            static_cast<std::size_t>(secondAddress + encodedSecond.size()),
            0xccu);
        const bool pagesCopied = copyPage(file, firstAddress, rawPage)
            && copyPage(file, secondAddress, encodedSecond);
        t.expect(pagesCopied,
                 "AC1021 raw and RS page bytes fit their generated file");
        if (!pagesCopied)
            continue;

        dwgSectionInfo section;
        section.Id = 4;
        section.name = "AcDb:AcDbObjects";
        section.compressed = encoding;
        section.maxSize = firstLogical.size();
        section.size = firstLogical.size() + secondLogical.size();
        dwgPageInfo raw(1u, firstAddress, rawPage.size());
        raw.dataSize = rawPage.size();
        raw.startOffset = 0u;
        raw.cSize = firstLogical.size();
        raw.uSize = firstLogical.size();
        setChecksums(raw, firstLogical, firstLogical);
        dwgPageInfo rs(2u, secondAddress, encodedSecond.size());
        rs.dataSize = encodedSecond.size();
        rs.startOffset = firstLogical.size();
        rs.cSize = secondLogical.size();
        rs.uSize = secondLogical.size();
        setChecksums(rs, secondLogical, secondLogical);
        section.pages.emplace(raw.Id, raw);
        section.pages.emplace(rs.Id, rs);
        section.pageCount = section.pages.size();

        R21DataPageDecodeProbe reader(file);
        std::vector<std::uint8_t> decoded(
            static_cast<std::size_t>(section.size), 0xa5u);
        const bool accepted = reader.decode(section, decoded.data());
        bool exact = accepted;
        if (accepted) {
            exact = std::equal(firstLogical.begin(), firstLogical.end(),
                               decoded.begin())
                && std::equal(secondLogical.begin(), secondLogical.end(),
                              decoded.begin() + static_cast<std::ptrdiff_t>(
                                  firstLogical.size()));
        }
        t.expect(exact,
                 "AC1021 decoder distinguishes verbatim and RS-stored pages, preserves bytes and alignment (encoding "+
                     std::to_string(encoding)+")");
        t.expect(reader.diagnostics().empty(),
                 "valid AC1021 stored-page profiles have no integrity warnings (encoding "+
                     std::to_string(encoding)+")");
    }

    std::vector<std::uint8_t> paddedRawPage = rawPage;
    paddedRawPage.resize(rawPage.size() + 96u, 0xe7u);
    constexpr std::uint64_t paddedRawAddress = 0x100u;
    std::vector<std::uint8_t> paddedRawFile(
        static_cast<std::size_t>(paddedRawAddress + paddedRawPage.size()),
        0xccu);
    const bool paddedRawCopied = copyPage(
        paddedRawFile, paddedRawAddress, paddedRawPage);
    t.expect(paddedRawCopied,
             "AC1021 verbatim page with additional 32-byte padding is generated");
    if (paddedRawCopied) {
        dwgSectionInfo section;
        section.Id = 4;
        section.name = "AcDb:AppInfo";
        section.compressed = 1u;
        section.maxSize = firstLogical.size();
        section.size = firstLogical.size();
        dwgPageInfo page(1u, paddedRawAddress, paddedRawPage.size());
        page.dataSize = paddedRawPage.size();
        page.startOffset = 0u;
        page.cSize = firstLogical.size();
        page.uSize = firstLogical.size();
        setChecksums(page, firstLogical, firstLogical);
        page.crc ^= 1u;
        section.pages.emplace(page.Id, page);
        section.pageCount = section.pages.size();
        R21DataPageDecodeProbe reader(paddedRawFile);
        std::vector<std::uint8_t> decoded(firstLogical.size(), 0xa5u);
        const bool accepted = reader.decode(section, decoded.data());
        const bool crcWarning = reader.diagnostics().size() == 1u
            && reader.diagnostics().front().kind
                == DwgIntegrityCheckKind::DataPageCrc
            && reader.diagnostics().front().severity
                == DwgIntegritySeverity::Warning;
        t.expect(accepted && decoded == firstLogical
                     && crcWarning,
                 "AC1021 verbatim page with physical tail padding follows its page profile and reports a CRC mismatch without corrupting payload bytes");

        dwgSectionInfo noCrcSection = section;
        noCrcSection.pages.at(page.Id).crc = 0u;
        R21DataPageDecodeProbe noCrcReader(paddedRawFile);
        std::vector<std::uint8_t> noCrcOutput(firstLogical.size(), 0xa5u);
        const bool noCrcAccepted = noCrcReader.decode(
            noCrcSection, noCrcOutput.data());
        t.expect(noCrcAccepted && noCrcOutput == firstLogical
                     && noCrcReader.diagnostics().empty(),
                 "AC1021 unambiguous verbatim profile does not require a CRC field for transform classification");
    }

    const std::vector<std::uint8_t> compressedLogical{
        'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H',
        'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'};
    const std::vector<std::uint8_t> compressed{
        0x00u, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 0x87u, 0x00u};
    std::array<std::uint8_t, 16> directCompressedOutput{};
    dwgCompressor compressor;
    const bool compressedVectorValid = compressor.decompress21(
        compressed.data(), directCompressedOutput.data(), compressed.size(),
        directCompressedOutput.size())
        && std::equal(compressedLogical.begin(), compressedLogical.end(),
                      directCompressedOutput.begin());
    t.expect(compressedVectorValid,
             "source-authored AC1021 compressed-page stream expands to its fixed logical bytes");
    if (compressedVectorValid) {
        const std::vector<std::uint8_t> encoded = makeRsPage(compressed, 4u);
        constexpr std::uint64_t address = 0x100u;
        std::vector<std::uint8_t> file(
            static_cast<std::size_t>(address + encoded.size()), 0xccu);
        const bool copied = !encoded.empty() && copyPage(file, address, encoded);
        t.expect(copied, "AC1021 compressed RS page vector is generated");
        if (copied) {
            dwgSectionInfo section;
            section.Id = 4;
            section.name = "AcDb:AcDbObjects";
            section.compressed = 4u;
            section.maxSize = compressedLogical.size();
            section.size = compressedLogical.size();
            dwgPageInfo page(1u, address, encoded.size());
            page.dataSize = encoded.size();
            page.startOffset = 0u;
            page.cSize = compressed.size();
            page.uSize = compressedLogical.size();
            setChecksums(page, compressed, compressedLogical);
            section.pages.emplace(page.Id, page);
            section.pageCount = section.pages.size();
            R21DataPageDecodeProbe reader(file);
            std::vector<std::uint8_t> decoded(compressedLogical.size(), 0xa5u);
            const bool decodedPage = reader.decode(section, decoded.data());
            t.expect(decodedPage
                         && std::equal(compressedLogical.begin(),
                                       compressedLogical.end(), decoded.begin())
                         && reader.diagnostics().empty(),
                     "AC1021 decoder RS-decodes before LZ77 decompression and matches fixed logical bytes");
        }

        const std::vector<std::uint8_t> verbatimCompressed =
            makeRawPage(compressed);
        constexpr std::uint64_t verbatimAddress = 0x100u;
        std::vector<std::uint8_t> verbatimFile(
            static_cast<std::size_t>(verbatimAddress + verbatimCompressed.size()),
            0xccu);
        const bool verbatimCopied = !verbatimCompressed.empty()
            && copyPage(verbatimFile, verbatimAddress, verbatimCompressed);
        t.expect(verbatimCopied,
                 "AC1021 unencoded compressed-page negative vector is generated");
        if (verbatimCopied) {
            dwgSectionInfo section;
            section.Id = 4;
            section.name = "AcDb:AcDbObjects";
            section.compressed = 4u;
            section.maxSize = compressedLogical.size();
            section.size = compressedLogical.size();
            dwgPageInfo page(1u, verbatimAddress, verbatimCompressed.size());
            page.dataSize = verbatimCompressed.size();
            page.startOffset = 0u;
            page.cSize = compressed.size();
            page.uSize = compressedLogical.size();
            setChecksums(page, compressed, compressedLogical);
            section.pages.emplace(page.Id, page);
            section.pageCount = section.pages.size();
            R21DataPageDecodeProbe reader(verbatimFile);
            std::vector<std::uint8_t> output(compressedLogical.size(), 0x5au);
            const bool rejected = !reader.decode(section, output.data());
            const bool outputUnchanged = std::all_of(
                output.begin(), output.end(),
                [](std::uint8_t value) { return value == 0x5au; });
            const bool geometryDiagnostic = std::any_of(
                reader.diagnostics().begin(), reader.diagnostics().end(),
                [](const DwgIntegrityDiagnostic& diagnostic) {
                    return diagnostic.phase == DwgIntegrityPhase::DataPage
                        && diagnostic.kind == DwgIntegrityCheckKind::PageGeometry;
                });
            t.expect(rejected && outputUnchanged && geometryDiagnostic,
                     "AC1021 compressed page without its independent RS transform fails closed");
        }
    }

    // cSize=237 collides geometrically: align32(cSize) and align32(RS(cSize))
    // are both 256 bytes.  Compression is nevertheless followed by RS per
    // ODA §5.4, so a mismatching CRC is a warning, not a transform selector.
    std::vector<std::uint8_t> compressedCollision(237u, 0u);
    compressedCollision[0] = 0u;
    for (std::size_t i = 0u; i < 8u; ++i)
        compressedCollision[i + 1u] = static_cast<std::uint8_t>('A' + i);
    for (std::size_t i = 0u; i < 29u; ++i) {
        compressedCollision[9u + i * 2u] = 0x87u;
        compressedCollision[10u + i * 2u] = 0u;
    }
    std::vector<std::uint8_t> compressedCollisionLogical(248u, 0u);
    for (std::size_t i = 0u; i < 240u; ++i)
        compressedCollisionLogical[i] = static_cast<std::uint8_t>('A' + i % 8u);
    std::vector<std::uint8_t> decodedCollisionLogical(248u, 0u);
    dwgCompressor collisionCompressor;
    const bool collisionStreamValid = collisionCompressor.decompress21(
        compressedCollision.data(), decodedCollisionLogical.data(),
        compressedCollision.size(), decodedCollisionLogical.size())
        && decodedCollisionLogical == compressedCollisionLogical;
    t.expect(collisionStreamValid,
             "generated AC1021 compressed collision stream has the declared logical size");
    const std::vector<std::uint8_t> encodedCollision =
        makeRsPage(compressedCollision, 4u);
    constexpr std::uint64_t compressedCollisionAddress = 0x100u;
    std::vector<std::uint8_t> compressedCollisionFile(
        static_cast<std::size_t>(compressedCollisionAddress
                                 + encodedCollision.size()), 0xccu);
    const bool compressedCollisionCopied = collisionStreamValid
        && !encodedCollision.empty()
        && copyPage(compressedCollisionFile, compressedCollisionAddress,
                    encodedCollision);
    t.expect(compressedCollisionCopied,
             "AC1021 compressed page with colliding raw/RS extent is generated");
    if (compressedCollisionCopied) {
        dwgSectionInfo section;
        section.Id = 4u;
        section.name = "AcDb:AcDbObjects";
        section.compressed = 4u;
        section.maxSize = compressedCollisionLogical.size();
        section.size = compressedCollisionLogical.size();
        dwgPageInfo page(1u, compressedCollisionAddress,
                         encodedCollision.size());
        page.dataSize = encodedCollision.size();
        page.startOffset = 0u;
        page.cSize = compressedCollision.size();
        page.uSize = compressedCollisionLogical.size();
        setChecksums(page, compressedCollision, compressedCollisionLogical);
        page.crc ^= 1u;
        section.pages.emplace(page.Id, page);
        section.pageCount = section.pages.size();

        R21DataPageDecodeProbe reader(compressedCollisionFile);
        std::vector<std::uint8_t> decoded(compressedCollisionLogical.size(),
                                          0x5au);
        const bool accepted = reader.decode(section, decoded.data());
        const bool crcWarning = reader.diagnostics().size() == 1u
            && reader.diagnostics().front().kind
                == DwgIntegrityCheckKind::DataPageCrc
            && reader.diagnostics().front().severity
                == DwgIntegritySeverity::Warning;
        t.expect(accepted && decoded == compressedCollisionLogical
                     && crcWarning,
                 "AC1021 compressed extent collision selects mandatory RS before advisory CRC validation");
    }

    constexpr std::uint64_t ambiguousAddress = 0x100u;
    constexpr std::uint64_t retryAddress = 0x300u;
    const std::vector<std::uint8_t> ambiguousLogical = makePattern(232u, 0x37u);
    const std::vector<std::uint8_t> retryLogical = makePattern(300u, 0xd1u);
    const std::vector<std::uint8_t> ambiguousPage = makeRawPage(ambiguousLogical);
    const std::vector<std::uint8_t> retryPage = makeRawPage(retryLogical);
    std::vector<std::uint8_t> retryFile(0x500u, 0xccu);
    const bool retryBytesCopied = !ambiguousPage.empty() && !retryPage.empty()
        && copyPage(retryFile, ambiguousAddress, ambiguousPage)
        && copyPage(retryFile, retryAddress, retryPage);
    t.expect(retryBytesCopied,
             "ambiguous and retry AC1021 pages fit the generated file");
    if (!retryBytesCopied)
        return;

    dwgSectionInfo ambiguousSection;
    ambiguousSection.Id = 4;
    ambiguousSection.name = "AcDb:AcDbObjects";
    ambiguousSection.compressed = 1u;
    ambiguousSection.maxSize = ambiguousLogical.size();
    ambiguousSection.size = ambiguousLogical.size();
    dwgPageInfo ambiguous(1u, ambiguousAddress, ambiguousPage.size());
    ambiguous.dataSize = ambiguousPage.size();
    ambiguous.startOffset = 0u;
    ambiguous.cSize = ambiguousLogical.size();
    ambiguous.uSize = ambiguousLogical.size();
    setChecksums(ambiguous, ambiguousLogical, ambiguousLogical);
    ambiguousSection.pages.emplace(ambiguous.Id, ambiguous);
    ambiguousSection.pageCount = ambiguousSection.pages.size();

    R21DataPageDecodeProbe retryReader(retryFile);
    std::vector<std::uint8_t> collisionOutput(ambiguousLogical.size(), 0x5au);
    const bool collisionAccepted =
        retryReader.decode(ambiguousSection, collisionOutput.data());
    t.expect(collisionAccepted && collisionOutput == ambiguousLogical
                 && retryReader.diagnostics().empty(),
             "AC1021 raw/RS page-size collision is resolved by the matching CRC and identical prefix");

    dwgSectionInfo noCrcSection = ambiguousSection;
    noCrcSection.pages.at(ambiguous.Id).crc = 0u;
    std::vector<std::uint8_t> priorOutput(ambiguousLogical.size(), 0x5au);
    const bool ambiguousRejected = !retryReader.decode(
        noCrcSection, priorOutput.data());
    const bool priorOutputPreserved = std::all_of(
        priorOutput.begin(), priorOutput.end(),
        [](std::uint8_t value) { return value == 0x5au; });
    const bool geometryDiagnostic = std::any_of(
        retryReader.diagnostics().begin(), retryReader.diagnostics().end(),
        [](const DwgIntegrityDiagnostic& diagnostic) {
            return diagnostic.phase == DwgIntegrityPhase::DataPage
                && diagnostic.kind == DwgIntegrityCheckKind::PageGeometry;
        });
    t.expect(ambiguousRejected && priorOutputPreserved && geometryDiagnostic,
             "AC1021 ambiguous page without CRC evidence fails closed without publishing bytes");

    const std::vector<std::uint8_t> ambiguousRsPage =
        makeRsPage(ambiguousLogical, 1u);
    constexpr std::uint64_t ambiguousRsAddress = 0x200u;
    const bool ambiguousRsCopied = !ambiguousRsPage.empty()
        && copyPage(retryFile, ambiguousRsAddress, ambiguousRsPage);
    t.expect(ambiguousRsCopied,
             "AC1021 RS page with colliding raw extent is generated");
    if (ambiguousRsCopied) {
        dwgSectionInfo ambiguousRsSection;
        ambiguousRsSection.Id = 4;
        ambiguousRsSection.name = "AcDb:AcDbObjects";
        ambiguousRsSection.compressed = 1u;
        ambiguousRsSection.maxSize = ambiguousLogical.size();
        ambiguousRsSection.size = ambiguousLogical.size();
        dwgPageInfo ambiguousRs(3u, ambiguousRsAddress,
                                ambiguousRsPage.size());
        ambiguousRs.dataSize = ambiguousRsPage.size();
        ambiguousRs.startOffset = 0u;
        ambiguousRs.cSize = ambiguousLogical.size();
        ambiguousRs.uSize = ambiguousLogical.size();
        setChecksums(ambiguousRs, ambiguousLogical, ambiguousLogical);
        ambiguousRsSection.pages.emplace(ambiguousRs.Id, ambiguousRs);
        ambiguousRsSection.pageCount = ambiguousRsSection.pages.size();
        std::vector<std::uint8_t> ambiguousRsOutput(
            ambiguousLogical.size(), 0u);
        const bool ambiguousRsAccepted = retryReader.decode(
            ambiguousRsSection, ambiguousRsOutput.data());
        t.expect(ambiguousRsAccepted
                     && ambiguousRsOutput == ambiguousLogical,
                 "AC1021 RS/raw page-size collision is resolved by an RS-valid equal payload prefix");
    }

    dwgSectionInfo retrySection;
    retrySection.Id = 4;
    retrySection.name = "AcDb:AcDbObjects";
    retrySection.compressed = 1u;
    retrySection.maxSize = retryLogical.size();
    retrySection.size = retryLogical.size();
    dwgPageInfo retry(2u, retryAddress, retryPage.size());
    retry.dataSize = retryPage.size();
    retry.startOffset = 0u;
    retry.cSize = retryLogical.size();
    retry.uSize = retryLogical.size();
    setChecksums(retry, retryLogical, retryLogical);
    retrySection.pages.emplace(retry.Id, retry);
    retrySection.pageCount = retrySection.pages.size();
    std::vector<std::uint8_t> retryOutput(retryLogical.size(), 0u);
    const bool retryAccepted = retryReader.decode(retrySection, retryOutput.data());
    t.expect(retryAccepted && retryOutput == retryLogical,
             "same AC1021 reader accepts a valid profile after ambiguous-page refusal");
}

bool readR2007TestU64(const std::vector<std::uint8_t>& bytes,
                      std::size_t offset, std::uint64_t& value) {
    if (offset > bytes.size() || bytes.size() - offset < 8u)
        return false;
    value = 0u;
    for (unsigned int index = 0u; index < 8u; ++index)
        value |= static_cast<std::uint64_t>(bytes[offset + index])
            << (index * 8u);
    return true;
}

bool writeR2007TestU64(std::vector<std::uint8_t>& bytes,
                       std::size_t offset, std::uint64_t value) {
    if (offset > bytes.size() || bytes.size() - offset < 8u)
        return false;
    for (unsigned int index = 0u; index < 8u; ++index)
        bytes[offset + index] =
            static_cast<std::uint8_t>(value >> (index * 8u));
    return true;
}

struct R2007TestMapHeader {
    std::vector<std::uint8_t> decodedRs;
    std::vector<std::uint8_t> data;
    std::uint64_t fileSize{0u};
    std::uint64_t pageMapOffset{0u};
    std::uint64_t pageMapId{0u};
    std::uint64_t pageMapCompressedSize{0u};
    std::uint64_t pageMapUncompressedSize{0u};
    std::uint64_t pageMapCount{0u};
    std::uint64_t pageMapMaxId{0u};
    std::uint64_t pageMapCrcSeedEncoded{0u};
    std::uint64_t pageMapCrcCompressed{0u};
    std::uint64_t pageMapCrcUncompressed{0u};
    std::uint64_t pageMapCorrectionFactor{0u};
    std::uint64_t sectionMapId{0u};
    std::uint64_t sectionMapCompressedSize{0u};
    std::uint64_t sectionMapUncompressedSize{0u};
    std::uint64_t sectionMapCrcSeedEncoded{0u};
    std::uint64_t sectionMapCrcCompressed{0u};
    std::uint64_t sectionMapCrcUncompressed{0u};
    std::uint64_t sectionMapCorrectionFactor{0u};
};

bool decodeR2007TestMapHeader(const std::vector<std::uint8_t>& file,
                              R2007TestMapHeader& header) {
    constexpr std::size_t fileHeaderOffset = 0x80u;
    constexpr std::size_t encodedHeaderSize = 0x2fdu;
    constexpr std::size_t decodedHeaderSize = 3u * 239u;
    constexpr std::size_t headerDataSize = 0x110u;
    constexpr std::size_t headerDataOffset = 32u;
    if (file.size() < fileHeaderOffset + encodedHeaderSize)
        return false;

    header.decodedRs.assign(decodedHeaderSize, 0u);
    std::vector<std::uint8_t> encodedHeader(
        file.begin() + static_cast<std::ptrdiff_t>(fileHeaderOffset),
        file.begin() + static_cast<std::ptrdiff_t>(
            fileHeaderOffset + encodedHeaderSize));
    if (!dwgRSCodec::decode239I(
            encodedHeader.data(), header.decodedRs.data(), 3u))
        return false;
    std::uint32_t encodedDataSize = 0u;
    if (!readLe32(header.decodedRs, 24u, encodedDataSize)
        || static_cast<std::int32_t>(encodedDataSize)
            != -static_cast<std::int32_t>(headerDataSize))
        return false;
    header.data.assign(
        header.decodedRs.begin() + static_cast<std::ptrdiff_t>(headerDataOffset),
        header.decodedRs.begin()
            + static_cast<std::ptrdiff_t>(headerDataOffset + headerDataSize));

    return readR2007TestU64(header.data, 8u, header.fileSize)
        && readR2007TestU64(header.data, 24u,
                            header.pageMapCorrectionFactor)
        && readR2007TestU64(header.data, 32u,
                            header.pageMapCrcSeedEncoded)
        && readR2007TestU64(header.data, 56u, header.pageMapOffset)
        && readR2007TestU64(header.data, 64u, header.pageMapId)
        && readR2007TestU64(header.data, 80u,
                            header.pageMapCompressedSize)
        && readR2007TestU64(header.data, 88u,
                            header.pageMapUncompressedSize)
        && readR2007TestU64(header.data, 96u, header.pageMapCount)
        && readR2007TestU64(header.data, 104u, header.pageMapMaxId)
        && readR2007TestU64(header.data, 128u,
                            header.pageMapCrcUncompressed)
        && readR2007TestU64(header.data, 16u,
                            header.pageMapCrcCompressed)
        && readR2007TestU64(header.data, 168u,
                            header.sectionMapCrcUncompressed)
        && readR2007TestU64(header.data, 176u,
                            header.sectionMapCompressedSize)
        && readR2007TestU64(header.data, 192u, header.sectionMapId)
        && readR2007TestU64(header.data, 200u,
                            header.sectionMapUncompressedSize)
        && readR2007TestU64(header.data, 208u,
                            header.sectionMapCrcCompressed)
        && readR2007TestU64(header.data, 216u,
                            header.sectionMapCorrectionFactor)
        && readR2007TestU64(header.data, 224u,
                            header.sectionMapCrcSeedEncoded);
}
}
