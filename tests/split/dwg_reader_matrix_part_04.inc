#line 7853 "tests/dwg_reader_matrix_tests.cpp"
namespace {
void testModelerBlockWalkRejectsBadOwnership(TestContext& t) {
    constexpr std::uint32_t blockHandle = 0x600u;
    constexpr std::uint32_t wrongOwnerHandle = 0x601u;
    constexpr std::uint32_t solidHandle = 0xA00u;
    constexpr std::uint32_t wrongOwnerSolidHandle = 0xA01u;
    constexpr std::uint32_t missingSolidHandle = 0xA02u;
    std::ofstream output;
    DRW_Header header;
    ModelerDispatchFrameWriter validWriter(&output, &header);
    ModelerDispatchFrameWriter wrongOwnerWriter(&output, &header);
    const bool generated = validWriter.encodeEmptySolid(solidHandle, blockHandle)
        && wrongOwnerWriter.encodeEmptySolid(wrongOwnerSolidHandle,
                                             wrongOwnerHandle);
    t.expect(generated, "in-memory AC1027 ownership-failure frames are generated");
    if (!generated)
        return;

    struct WalkResult {
        bool walked;
        std::size_t callbacks;
        bool handleMismatch;
        bool ownerMismatch;
    };
    const auto runWalk = [](const std::vector<std::uint8_t>& bytes,
                            std::uint32_t mappedHandle,
                            std::uint32_t blockHandle,
                            std::vector<std::uint32_t> ownership,
                            bool seedObject) {
        std::vector<std::uint8_t> sourceBytes = bytes;
        dwgRW parent("");
        auto blockOwner = std::make_unique<DRW_Block_Record>();
        DRW_Block_Record* block = blockOwner.get();
        block->handle = blockHandle;
        block->name = "BAD_OWNERSHIP_TEST";
        DwgBlockOwnershipTestAccess::setEntityHandles(*block,
                                                     std::move(ownership));
        ModelerDispatchReader reader(
            std::unique_ptr<dwgBuffer>(new dwgBuffer(
                sourceBytes.data(), sourceBytes.size())),
            &parent);
        reader.setFormatVersion(DRW::AC1027);
        reader.blockRecordmap.emplace(blockHandle, block);
        (void)blockOwner.release(); // dwgReader owns blockRecordmap values.
        if (seedObject) {
            reader.ObjectMap.emplace(mappedHandle,
                                     objHandle(38u, mappedHandle, 0u));
        }
        dwgBuffer objectStream(sourceBytes.data(), sourceBytes.size());
        ModelerDispatchSink sink;
        const bool walked = reader.walkBlockRecordEntities(
            block, &objectStream, sink, blockHandle, blockHandle);
        bool handleMismatch = false;
        bool ownerMismatch = false;
        for (const auto& failure : reader.entityFailures()) {
            if (failure.handle != mappedHandle)
                continue;
            handleMismatch = failure.handleMismatch;
            ownerMismatch = failure.ownerMismatch;
            break;
        }
        return WalkResult{walked, sink.modeler.size(), handleMismatch,
                          ownerMismatch};
    };

    const WalkResult duplicate = runWalk(
        validWriter.buffer(), solidHandle, blockHandle,
        {solidHandle, solidHandle}, true);
    const WalkResult missing = runWalk(
        validWriter.buffer(), missingSolidHandle, blockHandle,
        {missingSolidHandle}, false);
    const WalkResult wrongOwner = runWalk(
        wrongOwnerWriter.buffer(), wrongOwnerSolidHandle, blockHandle,
        {wrongOwnerSolidHandle}, true);
    t.expect(!duplicate.walked && duplicate.callbacks == 0u,
             "duplicate BLOCK_RECORD entity handle is rejected before callback");
    t.expect(missing.walked && missing.callbacks == 0u,
             "missing BLOCK_RECORD entity frame is skipped without failing the block walk");
    t.expect(!wrongOwner.walked && wrongOwner.callbacks == 0u,
             "entity whose encoded owner differs from BLOCK_RECORD is quarantined");
    t.expect(!wrongOwner.handleMismatch && wrongOwner.ownerMismatch,
             "entity failure trace distinguishes an encoded owner mismatch from a handle mismatch");
}

void testOrphanEntitySweepRecovery(TestContext& t) {
    constexpr std::uint32_t orphanHandle = 0xA10u;
    constexpr std::uint32_t validHandle = 0xA11u;
    constexpr std::uint32_t missingOwner = 0x770u;
    std::ofstream output;
    DRW_Header header;
    ModelerDispatchFrameWriter writer(&output, &header);
    const bool generated = writer.encodeEmptySolid(orphanHandle, missingOwner)
        && writer.encodeEmptySolid(validHandle, DRW::NoHandle);
    t.expect(generated,
             "generated AC1027 modeler frames cover an orphan and a valid peer");
    if (!generated)
        return;

    std::vector<std::uint8_t> bytes = writer.buffer();
    dwgRW parent("");
    ModelerDispatchReader reader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(bytes.data(), bytes.size())),
        &parent);
    reader.setFormatVersion(DRW::AC1027);
    bool mappedAll = true;
    for (const auto& frame : writer.objectOffsets()) {
        mappedAll = reader.ObjectMap.emplace(
            frame.first, objHandle(38u, frame.first, frame.second)).second
            && mappedAll;
    }
    t.expect(mappedAll && reader.ObjectMap.size() == 2u,
             "generated entity frames enter the sweep map exactly once");
    if (!mappedAll)
        return;

    ModelerDispatchSink sink;
    const bool read = reader.readEntities(sink);
    t.expect(!read && reader.entitySweepContained()
                 && reader.orphanedEntityRejections() == 1u
                 && reader.entityParseFailures() == 1u,
             "one missing-owner rejection is reported as contained after the sweep");
    t.expect(sink.modeler.size() == 1u
                 && sink.modeler.front().entity.handle == validHandle,
             "orphan rejection does not block publication of the valid peer");
    t.expect(reader.entityFailures().size() == 1u
                 && reader.entityFailures().front().handle == orphanHandle
                 && reader.entityFailures().front().missingOwnerRecordHandle
                        == missingOwner
                 && !reader.entityFailures().front().ownerMismatch,
             "orphan trace distinguishes a missing owner record from a mismatched parsed owner");

    std::vector<DwgIntegrityDiagnostic> orphanDiagnostics;
    for (const DwgIntegrityDiagnostic& diagnostic :
         reader.integrityDiagnostics()) {
        if (diagnostic.kind
            == DwgIntegrityCheckKind::EntityOwnerRecordMissing)
            orphanDiagnostics.push_back(diagnostic);
    }
    t.expect(orphanDiagnostics.size() == 1u
                 && orphanDiagnostics.front().severity
                     == DwgIntegritySeverity::Warning
                 && orphanDiagnostics.front().phase
                     == DwgIntegrityPhase::ObjectFrame
                 && orphanDiagnostics.front().logicalHandle == orphanHandle
                 && orphanDiagnostics.front().hasLogicalHandle
                 && orphanDiagnostics.front().expected == missingOwner
                 && orphanDiagnostics.front().hasExpected,
             "orphan diagnostic identifies its frame and missing owner");

    constexpr std::uint32_t insertHandle = 0xA12u;
    constexpr std::uint32_t erasedBlockRecord = 0x9030u;
    ModelerDispatchFrameWriter insertWriter(&output, &header);
    const bool insertGenerated = insertWriter.encodeInsert(
        insertHandle, DRW::NoHandle, erasedBlockRecord);
    t.expect(insertGenerated,
             "generated AC1027 INSERT references the erased block record");
    if (!insertGenerated)
        return;
    bytes = insertWriter.buffer();
    ModelerDispatchReader insertReader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(bytes.data(), bytes.size())),
        &parent);
    insertReader.setFormatVersion(DRW::AC1027);
    insertReader.m_danglingBlockRecords.insert(erasedBlockRecord);
    insertReader.ObjectMap.emplace(insertHandle,
                                   objHandle(7u, insertHandle, 0u));
    ModelerDispatchSink insertSink;
    const bool insertRead = insertReader.readEntities(insertSink);
    t.expect(!insertRead && !insertReader.entitySweepContained()
                 && insertReader.orphanedEntityRejections() == 0u
                 && insertSink.inserts.empty(),
             "INSERT to an erased BLOCK_RECORD fails without being classified as a recoverable orphan");
    const auto erasedReference = std::find_if(
        insertReader.integrityDiagnostics().cbegin(),
        insertReader.integrityDiagnostics().cend(),
        [](const DwgIntegrityDiagnostic& diagnostic) {
            return diagnostic.kind
                == DwgIntegrityCheckKind::EntityBlockRecordErased;
        });
    t.expect(erasedReference != insertReader.integrityDiagnostics().cend()
                 && erasedReference->severity == DwgIntegritySeverity::Error
                 && erasedReference->logicalHandle == insertHandle
                 && erasedReference->hasLogicalHandle
                 && erasedReference->expected == erasedBlockRecord
                 && erasedReference->hasExpected,
             "erased block reference error identifies the INSERT and missing target");
}

void testSpaceBlockDelimiterOwner(TestContext& t) {
    constexpr std::uint32_t blockRecordHandle = 0x680u;
    constexpr std::uint32_t blockHandle = 0x681u;
    constexpr std::uint32_t endBlockHandle = 0x682u;
    constexpr const char* blockName = "*PAPER_SPACE0";
    std::ofstream output;
    DRW_Header header;
    ModelerDispatchFrameWriter writer(&output, &header);
    const bool generated = writer.encodeBlockDelimiter(
            blockHandle, blockRecordHandle, blockName, false)
        && writer.encodeBlockDelimiter(
            endBlockHandle, blockRecordHandle, blockName, true);
    t.expect(generated,
             "generated AC1027 paper-space delimiters encode their BLOCK_RECORD owner");
    if (!generated)
        return;

    std::vector<std::uint8_t> bytes = writer.buffer();
    dwgRW parent("");
    ModelerDispatchReader reader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(bytes.data(), bytes.size())),
        &parent);
    reader.setFormatVersion(DRW::AC1027);
    auto record = std::make_unique<DRW_Block_Record>();
    record->handle = blockRecordHandle;
    record->name = "*PAPER_SPACE";
    DwgBlockOwnershipTestAccess::setDelimiters(
        *record, blockHandle, endBlockHandle);
    DRW_Block_Record* const recordPointer = record.get();
    const bool recordAdded = reader.blockRecordmap.emplace(
        blockRecordHandle, recordPointer).second;
    t.expect(recordAdded,
             "generated paper-space BLOCK_RECORD metadata is installed once");
    if (!recordAdded)
        return;
    (void)record.release(); // dwgReader owns blockRecordmap values.

    for (const auto& frame : writer.objectOffsets()) {
        const std::uint32_t type = frame.first == blockHandle ? 4u : 5u;
        reader.ObjectMap.emplace(frame.first,
                                 objHandle(type, frame.first, frame.second));
    }
    BlockPreflightSink sink;
    const bool complete = reader.readBlocks(bytes, sink);
    t.expect(complete,
             "readDwgBlocks accepts a paper-space delimiter owned by its BLOCK_RECORD");
    t.expect(sink.blockRecords == std::vector<std::uint32_t>{blockRecordHandle}
                 && sink.blocks == std::vector<std::string>{blockName}
                 && sink.endBlocks == 1u && sink.blockEnds.size() == 1u
                 && sink.blockEnds.front().handle == endBlockHandle
                 && sink.blockEnds.front().parentHandle == blockRecordHandle,
             "owner-bearing paper-space delimiters publish their exact ENDBLK callback before scope close");
}

void testEntitySpaceFromBlockRecord(TestContext& t) {
    constexpr std::uint32_t modelRecordHandle = 0x710u;
    constexpr std::uint32_t paperRecordHandle = 0x711u;
    constexpr std::uint32_t paper0RecordHandle = 0x712u;
    constexpr std::uint32_t namedRecordHandle = 0x713u;

    ModelerDispatchReader reader(nullptr, nullptr);
    const auto addRecord = [&reader](std::uint32_t handle,
                                    const char *name) {
        auto record = std::make_unique<DRW_Block_Record>();
        record->handle = handle;
        record->name = name;
        DRW_Block_Record *const recordPointer = record.get();
        if (!reader.blockRecordmap.emplace(handle, recordPointer).second)
            return false;
        (void)record.release(); // dwgReader owns blockRecordmap values.
        return true;
    };

    const bool recordsAdded =
        addRecord(modelRecordHandle, "*MODEL_SPACE") &&
        addRecord(paperRecordHandle, "*Paper_Space") &&
        addRecord(paper0RecordHandle, "*PAPER_SPACE0") &&
        addRecord(namedRecordHandle, "PaperContent");
    t.expect(recordsAdded,
             "model, paper, numbered paper, and named block records are installed");
    if (!recordsAdded)
        return;

    DRW_Line paperEntity;
    paperEntity.parentHandle = paperRecordHandle;
    paperEntity.space = DRW::ModelSpace; // DWG entmode=0 default.
    reader.normalizeSpaceForTest(paperEntity, paperRecordHandle);
    t.expect(paperEntity.space == DRW::PaperSpace,
             "owner-validated *PAPER_SPACE scope corrects the default model-space flag");

    DRW_Line numberedPaperEntity;
    numberedPaperEntity.parentHandle = DRW::NoHandle;
    numberedPaperEntity.space = DRW::ModelSpace;
    reader.normalizeSpaceForTest(numberedPaperEntity, paper0RecordHandle, true);
    t.expect(numberedPaperEntity.space == DRW::PaperSpace,
             "ownerless *PAPER_SPACE<n> scope projects to paper space");

    DRW_Line modelEntity;
    modelEntity.parentHandle = modelRecordHandle;
    modelEntity.space = DRW::PaperSpace;
    reader.normalizeSpaceForTest(modelEntity, modelRecordHandle);
    t.expect(modelEntity.space == DRW::ModelSpace,
             "model-space BLOCK_RECORD name canonicalizes its entity space");

    DRW_Line wrongOwnerEntity;
    wrongOwnerEntity.parentHandle = namedRecordHandle;
    wrongOwnerEntity.space = DRW::ModelSpace;
    reader.normalizeSpaceForTest(wrongOwnerEntity, paperRecordHandle);
    t.expect(wrongOwnerEntity.space == DRW::ModelSpace,
             "space normalization does not cross a mismatched entity owner");

    DRW_Line namedBlockEntity;
    namedBlockEntity.parentHandle = namedRecordHandle;
    namedBlockEntity.space = DRW::PaperSpace;
    reader.normalizeSpaceForTest(namedBlockEntity, namedRecordHandle);
    t.expect(namedBlockEntity.space == DRW::PaperSpace,
             "ordinary named-block space values are left untouched");

    DRW_Vertex compoundChild;
    compoundChild.parentHandle = paperRecordHandle;
    compoundChild.space = DRW::ModelSpace;
    reader.normalizeSpaceForTest(compoundChild, paperRecordHandle);
    t.expect(compoundChild.space == DRW::ModelSpace,
             "compound VERTEX children are not classified as block-level entities");

    DRW_Insert insert;
    insert.space = DRW::PaperSpace;
    DRW_Attrib attribute;
    attribute.space = DRW::ModelSpace;
    reader.inheritSpaceForTest(attribute, insert);
    t.expect(attribute.space == DRW::PaperSpace,
             "validated INSERT space is inherited by its ATTRIB child");

    DRW_Polyline polyline;
    polyline.space = DRW::PaperSpace;
    DRW_Vertex polylineVertex;
    polylineVertex.space = DRW::ModelSpace;
    reader.inheritSpaceForTest(polylineVertex, polyline);
    t.expect(polylineVertex.space == DRW::PaperSpace,
             "validated POLYLINE space is inherited by its VERTEX child");

    DRW_Line unrelatedParent;
    unrelatedParent.space = DRW::PaperSpace;
    DRW_Attrib unrelatedChild;
    unrelatedChild.space = DRW::ModelSpace;
    reader.inheritSpaceForTest(unrelatedChild, unrelatedParent);
    t.expect(unrelatedChild.space == DRW::ModelSpace,
             "space inheritance is restricted to supported compound pairs");
}

class TableControlRecoveryReader final : public dwgReader15 {
public:
    explicit TableControlRecoveryReader(std::vector<std::uint8_t>& bytes)
        : dwgReader15(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
                      nullptr) {
        version = DRW::AC1015;
        decoder.setVersion(version, false);
    }

    bool readTables(DRW_Header& header, std::vector<std::uint8_t>& bytes) {
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        return dwgReader::readDwgTables(header, &input);
    }

    bool parseControlFrame(const std::vector<std::uint8_t>& bytes,
                           DRW_ObjControl& control) {
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        DwgObjectFrame frame;
        if (!frame.readAt(input, DRW::AC1015, 0u))
            return false;
        dwgBuffer body(frame.body().data(), frame.body().size(), &decoder);
        return control.parseDwg(DRW::AC1015, &body, frame.bodyBitSize())
            && body.isGood();
    }

    bool parseLtypeControlBody(const std::vector<std::uint8_t>& bytes,
                               DRW_ObjControl& control) {
        dwgBuffer body(bytes.data(), bytes.size(), &decoder);
        return control.parseDwg(DRW::AC1015, &body, 0u) && body.isGood();
    }

    void recordLtypeControlRoles(const objHandle& source,
                                 const DRW_ObjControl& control) {
        recordLtypeControlMemberRoleError(
            source, control, DwgIntegrityAddressSpace::DecodedBuffer);
    }

    void recordBlockControlRoles(const objHandle& source,
                                 const DRW_ObjControl& control) {
        recordBlockControlMemberRoleError(
            source, control, DwgIntegrityAddressSpace::DecodedBuffer);
    }

    bool readTrackedAc1015Header(
        DRW_Header& header,
        std::map<std::int16_t, std::uint32_t>& controlHandles) {
        if (!readFileHeader() || !readDwgHeader(header)
            || !readDwgClasses() || !readDwgHandles())
            return false;
        for (const auto& object : ObjectMap) {
            DwgObjectFrame frame;
            if (!frame.readAt(*fileBuf, version, object.second.loc))
                return false;
            dwgBuffer body(frame.body().data(), frame.body().size(), &decoder);
            const auto type = static_cast<std::int16_t>(
                body.getObjType(version));
            switch (type) {
            case DRW::DwgLTypeControlObjectType:
            case DRW::DwgLayerControlObjectType:
            case DRW::DwgStyleControlObjectType:
            case DRW::DwgDimStyleControlObjectType:
            case DRW::DwgVPortControlObjectType:
            case DRW::DwgBlockControlObjectType:
            case DRW::DwgAppIdControlObjectType:
            case DRW::DwgViewControlObjectType:
            case DRW::DwgUcsControlObjectType:
                if (!body.isGood()
                    || !controlHandles.emplace(type, object.first).second)
                    return false;
                break;
            default:
                break;
            }
        }
        return controlHandles.size() == 9u;
    }

    const std::vector<DwgIntegrityDiagnostic>& diagnostics() const {
        return m_integrityDiagnostics;
    }

    std::size_t danglingBlockRecords() const {
        return m_danglingBlockRecords.size();
    }

    bool tablesEmpty() const {
        return ltypemap.empty() && layermap.empty() && stylemap.empty()
            && dimstylemap.empty() && vportmap.empty()
            && blockRecordmap.empty() && appIdmap.empty()
            && viewmap.empty() && ucsmap.empty();
    }
};

struct GeneratedTableControls {
    using Listed = std::map<std::int16_t, std::vector<std::uint32_t>>;
    DRW_Header header;
    std::vector<std::uint8_t> bytes;
    std::vector<objHandle> objects;

    static dwgHandle handle(std::uint32_t reference) {
        dwgHandle result;
        result.code = DRW::DwgNullReference;
        result.ref = reference;
        result.ref64 = reference;
        for (std::uint32_t remaining = reference; remaining != 0u;
             remaining >>= 8u)
            ++result.size;
        return result;
    }

    static bool usesBitShort(std::int16_t type) {
        return type == DRW::DwgLTypeControlObjectType
            || type == DRW::DwgUcsControlObjectType
            || type == DRW::DwgVPortControlObjectType
            || type == DRW::DwgDimStyleControlObjectType;
    }

    static bool hasPhantoms(std::int16_t type) {
        return type == DRW::DwgBlockControlObjectType
            || type == DRW::DwgLTypeControlObjectType;
    }

    static std::vector<std::uint8_t> makeFrame(
        std::int16_t type, std::uint32_t controlHandle,
        const std::vector<std::uint32_t>& entries,
        const std::vector<std::uint32_t>& phantoms) {
        dwgBufferW body;
        body.putObjType(DRW::AC1015, static_cast<std::uint16_t>(type));
        body.putRawLong32(0u); // R2000 object size: inline handle stream.
        body.putHandle(handle(controlHandle));
        body.putBitShort(0u); // No EED.
        body.putBitLong(0); // No reactors.
        if (usesBitShort(type))
            body.putBitShort(static_cast<std::uint16_t>(entries.size()));
        else
            body.putBitLong(static_cast<std::int32_t>(entries.size()));
        if (type == DRW::DwgDimStyleControlObjectType)
            body.putRawChar8(0u); // Unknown hard-handle counter.
        body.putHandle(handle(0u)); // Null control handle.
        body.putHandle(handle(0u)); // Null extension dictionary.
        for (const std::uint32_t entry : entries)
            body.putHandle(handle(entry));
        if (hasPhantoms(type)) {
            for (const std::uint32_t phantom : phantoms)
                body.putHandle(handle(phantom));
        }
        body.alignToByte();

        dwgBufferW frame;
        frame.putModularShort(static_cast<std::int32_t>(body.size()));
        frame.putBytes(body.data().data(), body.size());
        frame.putRawShort16(frame.crc16(0xC0C1u, 0u, frame.size()));
        return frame.data();
    }

    explicit GeneratedTableControls(
        const DRW_Header& sourceHeader,
        const std::map<std::int16_t, std::uint32_t>& controls,
        const Listed& listed = Listed(),
        std::vector<std::uint32_t> blockPhantoms = {0u, 0u})
        : header(sourceHeader) {
        for (const auto& entry : controls) {
            const std::int16_t type = entry.first;
            const std::uint32_t controlHandle = entry.second;
            const auto listedEntries = listed.find(type);
            const std::vector<std::uint32_t> entriesForControl =
                listedEntries == listed.end()
                    ? std::vector<std::uint32_t>()
                    : listedEntries->second;
            const std::vector<std::uint32_t> phantomsForControl =
                type == DRW::DwgBlockControlObjectType
                    ? blockPhantoms
                    : std::vector<std::uint32_t>{0u, 0u};
            const auto frame = makeFrame(type, controlHandle,
                                         entriesForControl,
                                         phantomsForControl);
            if (frame.empty())
                continue;
            objects.emplace_back(static_cast<std::uint32_t>(type),
                                 controlHandle,
                                 static_cast<std::uint32_t>(bytes.size()));
            bytes.insert(bytes.end(), frame.cbegin(), frame.cend());
        }
    }

    bool install(TableControlRecoveryReader& reader) const {
        for (const objHandle& object : objects) {
            if (!reader.ObjectMap.emplace(object.handle, object).second)
                return false;
        }
        return true;
    }
};

void testDwgControlPreservesDeclaredHandleSlots(TestContext& t) {
    std::vector<std::uint32_t> entries;
    entries.reserve(54u);
    for (std::uint32_t index = 0u; index < 54u; ++index) {
        entries.push_back(index >= 44u && index <= 48u
                              ? 0u
                              : 0xA000u + index);
    }
    const std::vector<std::uint8_t> frame = GeneratedTableControls::makeFrame(
        DRW::DwgLayerControlObjectType, 0x9000u, entries, {});
    std::vector<std::uint8_t> emptyInput;
    TableControlRecoveryReader reader(emptyInput);
    DRW_ObjControl control;
    const bool parsed = reader.parseControlFrame(frame, control);

    std::vector<std::uint32_t> nonNullHandles;
    for (const std::uint32_t handle : entries) {
        if (handle != 0u)
            nonNullHandles.push_back(handle);
    }
    const std::vector<std::uint32_t> parsedHandles(
        control.handlesList.begin(), control.handlesList.end());
    const bool nullRolesPreserved = control.orderedHandleRoles.size() == entries.size()
        && std::all_of(control.orderedHandleRoles.begin(),
                       control.orderedHandleRoles.end(),
                       [](std::uint8_t role) {
                           return role == DRW::DwgNullReference;
                       });
    t.expect(parsed && control.orderedHandleSlots == entries,
             "LAYER_CONTROL preserves null references at their declared table indices");
    t.expect(nullRolesPreserved,
             "DRW_ObjControl retains raw roles for null slots as well as non-null entries");
    t.expect(parsedHandles == nonNullHandles
                 && control.phantomHandles.empty(),
             "generic table ownership handles remain compact and null slots do not become references");
}

std::vector<std::uint8_t> makeAc1015LtypeCountBody(
    std::uint16_t count, bool legacyShort, int corruption = 0,
    bool forceLong = false);

void testLtypeControlMemberRoleDiagnostics(TestContext& t) {
    std::vector<std::uint8_t> emptyInput;
    TableControlRecoveryReader reader(emptyInput);
    const auto validBody = makeAc1015LtypeCountBody(1u, false);
    DRW_ObjControl valid;
    const bool parsedValid = reader.parseLtypeControlBody(validBody, valid);
    t.expect(parsedValid && valid.orderedHandleSlots.size() == 3u
                 && valid.orderedHandleRoles.size() == 3u
                 && valid.orderedHandleRoles[0] == DRW::DwgSoftOwnership
                 && valid.orderedHandleRoles[1] == DRW::DwgHardOwnership
                 && valid.orderedHandleRoles[2] == DRW::DwgHardOwnership,
             "LTYPE_CONTROL retains source roles for counted and phantom members");
    const objHandle source(DRW::DwgLTypeControlObjectType,
                           DRW::DwgLtypeControlHandle, 0x1234u);
    if (parsedValid)
        reader.recordLtypeControlRoles(source, valid);
    t.expect(reader.diagnostics().empty(),
             "correct LTYPE_CONTROL source roles do not produce an integrity error");

    for (const auto& missingCase :
         std::array<std::pair<int, std::uint8_t>, 2>{
             std::make_pair(7, DRW::DwgSoftOwnership),
             std::make_pair(8, DRW::DwgHardOwnership)}) {
        auto missingBody = makeAc1015LtypeCountBody(1u, false,
                                                   missingCase.first);
        DRW_ObjControl missing;
        TableControlRecoveryReader missingReader(emptyInput);
        const bool parsedMissing =
            missingReader.parseLtypeControlBody(missingBody, missing);
        if (parsedMissing)
            missingReader.recordLtypeControlRoles(source, missing);
        const auto& missingDiagnostics = missingReader.diagnostics();
        const auto nullMember = std::find_if(
            missingDiagnostics.begin(), missingDiagnostics.end(),
            [](const DwgIntegrityDiagnostic& diagnostic) {
                return diagnostic.kind
                    == DwgIntegrityCheckKind::TableControlNullMember;
            });
        const std::size_t missingIndex = missingCase.first == 7 ? 0u : 2u;
        const DwgIntegritySeverity expectedSeverity = missingIndex == 0u
            ? DwgIntegritySeverity::Warning : DwgIntegritySeverity::Error;
        t.expect(parsedMissing && missing.orderedHandleSlots.size() == 3u
                     && missing.orderedHandleSlots[missingIndex] == 0u
                     && nullMember != missingDiagnostics.end()
                     && nullMember->severity == expectedSeverity
                     && nullMember->phase == DwgIntegrityPhase::SectionParser
                     && nullMember->logicalHandle == source.handle
                     && nullMember->hasLogicalHandle
                     && nullMember->fileOffset == source.loc
                     && nullMember->hasFileOffset
                     && nullMember->expected == missingCase.second
                     && nullMember->observed == missingCase.second
                     && nullMember->hasExpected && nullMember->hasObserved,
                 "ODA null counted LTYPE slot warns; required phantom remains strict-fatal");
    }

    auto wrongRoleBody = makeAc1015LtypeCountBody(1u, false, 6);
    DRW_ObjControl wrongRole;
    const bool parsedWrongRole =
        reader.parseLtypeControlBody(wrongRoleBody, wrongRole);
    t.expect(parsedWrongRole && wrongRole.orderedHandleRoles.size() == 3u
                 && wrongRole.orderedHandleRoles[0] == DRW::DwgHardOwnership,
             "tolerant LTYPE_CONTROL parsing preserves an unexpected member role");
    if (parsedWrongRole)
        reader.recordLtypeControlRoles(source, wrongRole);
    const auto& diagnostics = reader.diagnostics();
    t.expect(diagnostics.size() == 1u
                 && diagnostics.front().severity == DwgIntegritySeverity::Error
                 && diagnostics.front().phase == DwgIntegrityPhase::SectionParser
                 && diagnostics.front().kind
                     == DwgIntegrityCheckKind::TableControlHandleRole
                 && diagnostics.front().logicalHandle
                     == wrongRole.orderedHandleSlots.front()
                 && diagnostics.front().hasLogicalHandle
                 && diagnostics.front().fileOffset == source.loc
                 && diagnostics.front().hasFileOffset
                 && diagnostics.front().expected == DRW::DwgSoftOwnership
                 && diagnostics.front().observed == DRW::DwgHardOwnership
                 && diagnostics.front().hasExpected
                 && diagnostics.front().hasObserved,
             "wrong source member role is an anchored Error for strict consumers");

    const auto samplePath = std::filesystem::path(
        LIBDXFRW_READER_FIXTURE_DIR) / "ordinary_enc_AC1015.dwg";
    std::ifstream sampleInput(samplePath, std::ios::binary);
    std::vector<std::uint8_t> sampleBytes(
        (std::istreambuf_iterator<char>(sampleInput)),
        std::istreambuf_iterator<char>());
    TableControlRecoveryReader headerReader(sampleBytes);
    DRW_Header sourceHeader;
    std::map<std::int16_t, std::uint32_t> controlHandles;
    const bool sourceReady = sampleInput.is_open() && !sampleBytes.empty()
        && headerReader.readTrackedAc1015Header(sourceHeader, controlHandles);
    t.expect(sourceReady,
             "tracked AC1015 source supplies control handles for integration coverage");
    if (!sourceReady)
        return;

    GeneratedTableControls generated(
        sourceHeader, controlHandles,
        {{DRW::DwgLTypeControlObjectType, {0x9030u}}},
        {0x9040u, 0x9041u});
    TableControlRecoveryReader sourceGraph(generated.bytes);
    const bool installed = generated.install(sourceGraph);
    const bool read = installed
        && sourceGraph.readTables(generated.header, generated.bytes);
    const auto sourceRoleError = std::find_if(
        sourceGraph.diagnostics().begin(), sourceGraph.diagnostics().end(),
        [](const DwgIntegrityDiagnostic& diagnostic) {
            return diagnostic.kind
                == DwgIntegrityCheckKind::TableControlHandleRole;
        });
    t.expect(installed && !read
                 && sourceRoleError != sourceGraph.diagnostics().end()
                 && sourceRoleError->severity == DwgIntegritySeverity::Error
                 && sourceRoleError->logicalHandle == 0x9030u
                 && sourceRoleError->expected == DRW::DwgSoftOwnership
                 && sourceRoleError->observed == DRW::DwgNullReference,
             "table traversal records a source role Error before missing-target recovery");
}

void testBlockControlNullMemberDiagnostic(TestContext& t) {
    std::vector<std::uint8_t> emptyInput;
    TableControlRecoveryReader reader(emptyInput);
    const objHandle source(DRW::DwgBlockControlObjectType,
                           DRW::DwgBlockControlHandle, 0x1234u);

    DRW_ObjControl nullMember;
    nullMember.orderedHandleSlots = {0u, 0x127u, 0xFF1u, 0x11A4u,
                                     0x2u, 0xCu};
    nullMember.orderedHandleRoles = {
        DRW::DwgSoftOwnership, DRW::DwgSoftOwnership,
        DRW::DwgSoftOwnership, DRW::DwgSoftOwnership,
        DRW::DwgHardOwnership, DRW::DwgHardOwnership};
    reader.recordBlockControlRoles(source, nullMember);
    const auto& nullDiagnostics = reader.diagnostics();
    t.expect(nullDiagnostics.size() == 1u
                 && nullDiagnostics.front().kind
                     == DwgIntegrityCheckKind::TableControlNullMember
                 && nullDiagnostics.front().severity == DwgIntegritySeverity::Warning
                 && nullDiagnostics.front().phase == DwgIntegrityPhase::SectionParser
                 && nullDiagnostics.front().logicalHandle == source.handle
                 && nullDiagnostics.front().hasLogicalHandle
                 && nullDiagnostics.front().fileOffset == source.loc
                 && nullDiagnostics.front().hasFileOffset
                 && nullDiagnostics.front().expected == DRW::DwgSoftOwnership
                 && nullDiagnostics.front().observed == DRW::DwgSoftOwnership
                 && nullDiagnostics.front().hasExpected
                 && nullDiagnostics.front().hasObserved,
             "null counted BLOCK_CONTROL member is a warning, separate from a role mismatch");

    DRW_ObjControl missingPhantom;
    missingPhantom.orderedHandleSlots = {0u, 0xFF1u, 0u, 0xCu};
    missingPhantom.orderedHandleRoles = {
        DRW::DwgSoftOwnership, DRW::DwgSoftOwnership,
        DRW::DwgHardOwnership, DRW::DwgHardOwnership};
    TableControlRecoveryReader phantomReader(emptyInput);
    phantomReader.recordBlockControlRoles(source, missingPhantom);
    const auto& phantomDiagnostics = phantomReader.diagnostics();
    t.expect(phantomDiagnostics.size() == 2u
                 && phantomDiagnostics.front().kind
                     == DwgIntegrityCheckKind::TableControlNullMember
                 && phantomDiagnostics.front().severity
                     == DwgIntegritySeverity::Warning
                 && phantomDiagnostics.back().kind
                     == DwgIntegrityCheckKind::TableControlNullMember
                 && phantomDiagnostics.back().severity == DwgIntegritySeverity::Error
                 && phantomDiagnostics.back().expected == DRW::DwgHardOwnership
                 && phantomDiagnostics.back().observed == DRW::DwgHardOwnership,
             "null BLOCK_CONTROL model/paper-space phantom remains strict-fatal");

    DRW_ObjControl wrongRole;
    wrongRole.orderedHandleSlots = {0x127u, 0x2u, 0xCu};
    wrongRole.orderedHandleRoles = {
        DRW::DwgHardOwnership, DRW::DwgHardOwnership,
        DRW::DwgHardOwnership};
    TableControlRecoveryReader wrongRoleReader(emptyInput);
    wrongRoleReader.recordBlockControlRoles(source, wrongRole);
    const auto& roleDiagnostics = wrongRoleReader.diagnostics();
    t.expect(roleDiagnostics.size() == 1u
                 && roleDiagnostics.front().kind
                     == DwgIntegrityCheckKind::TableControlHandleRole
                 && roleDiagnostics.front().logicalHandle == 0x127u
                 && roleDiagnostics.front().hasLogicalHandle
                 && roleDiagnostics.front().expected == DRW::DwgSoftOwnership
                 && roleDiagnostics.front().observed == DRW::DwgHardOwnership,
             "non-null BLOCK_CONTROL member with a wrong role remains a role diagnostic");
}

std::vector<std::uint8_t> makeAc1015LtypeCountBody(
    std::uint16_t count, bool legacyShort, int corruption, bool forceLong) {
    auto h = [](std::uint8_t code, std::uint32_t ref) {
        dwgHandle value;
        value.code = code;
        value.ref = ref;
        value.ref64 = ref;
        for (std::uint32_t n = ref; n != 0u; n >>= 8u) ++value.size;
        return value;
    };
    dwgBufferW body;
    body.putObjType(DRW::AC1015, DRW::DwgLTypeControlObjectType);
    body.putRawLong32(0);
    body.putHandle(h(0, DRW::DwgLtypeControlHandle));
    body.putBitShort(0);
    body.putBitLong(0);
    if (legacyShort) body.putBitShort(count);
    else if (forceLong) { body.put2Bits(0); body.putRawLong32(count); }
    else body.putBitLong(count);
    if (corruption == 5) body.putBit(0); // Unexpected data before the handle stream.
    const auto dataBits = static_cast<std::uint32_t>(body.bitCount());
    body.patchRawLong32AtBit(10, corruption == 4 ? dataBits - 16u : dataBits);
    body.putHandle(h(corruption == 1 ? 0 : DRW::DwgSoftPointer, 0));
    body.putHandle(h(DRW::DwgHardOwnership, 0));
    for (std::uint32_t i = 0; i < static_cast<std::uint32_t>(count) + 2u; ++i) {
        std::uint32_t ref = i == 0u ? DRW::DwgLtypeContinuousHandle
            : (i < count ? 0x1000u + i
                         : (i == count ? DRW::DwgLtypeByLayerHandle
                                       : DRW::DwgLtypeByBlockHandle));
        if ((corruption == 7 && i == 0u)
            || (corruption == 8 && i == count + 1u))
            ref = 0u;
        if (corruption == 2 && i == 0u) ref = DRW::DwgLtypeByLayerHandle;
        if (corruption == 3 && i == 3u) ref = DRW::DwgLtypeContinuousHandle;
        const auto role = corruption == 6 && i == 0u
            ? DRW::DwgHardOwnership
            : (i < count ? DRW::DwgSoftOwnership
                         : DRW::DwgHardOwnership);
        body.putHandle(h(role, ref));
    }
    body.alignToByte();
    return body.data();
}

void testAc1015LtypeControlCountBoundary(TestContext& t) {
    DRW_TextCodec decoder;
    decoder.setVersion(DRW::AC1015, false);
    for (const std::uint16_t count : {255u, 256u, 257u}) {
        t.expect(DwgBlockRecordXrefWireTestAccess::ac1015LtypeCount(count),
                 "AC1015 writer emits BL count and aligned following handles: "
                     + std::to_string(count));
        for (const bool legacy : {false, true}) {
            auto bytes = makeAc1015LtypeCountBody(count, legacy);
            dwgBuffer input(bytes.data(), bytes.size(), &decoder);
            DRW_ObjControl control;
            const bool ok = control.parseDwg(DRW::AC1015, &input, 0);
            t.expect(ok && control.orderedHandleSlots.size() == static_cast<std::size_t>(count) + 2u
                         && control.orderedHandleSlots.front() == DRW::DwgLtypeContinuousHandle
                         && control.orderedHandleSlots[count] == DRW::DwgLtypeByLayerHandle
                         && control.orderedHandleSlots[count + 1u] == DRW::DwgLtypeByBlockHandle,
                     std::string("AC1015 LTYPE_CONTROL ") + (legacy ? "old BS " : "spec BL ")
                         + std::to_string(count) + " preserves following handles");
        }
    }
    for (const int corruption : {1, 2, 3, 4}) {
        auto bad = makeAc1015LtypeCountBody(257, true, corruption);
        dwgBuffer invalid(bad.data(), bad.size(), &decoder);
        DRW_ObjControl control;
        const bool rejected = !control.parseDwg(DRW::AC1015, &invalid, 0);
        auto good = makeAc1015LtypeCountBody(257, false);
        dwgBuffer retry(good.data(), good.size(), &decoder);
        t.expect(rejected && control.parseDwg(DRW::AC1015, &retry, 0)
                     && control.orderedHandleSlots.size() == 259u,
                 "invalid legacy count tail or boundary fails and same control retries");
    }
    for (const std::uint16_t count : {0u, 1u, 255u}) {
        auto bytes = makeAc1015LtypeCountBody(count, false, 0, true);
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        DRW_ObjControl control;
        t.expect(control.parseDwg(DRW::AC1015, &input, 0)
                     && control.orderedHandleSlots.size() == static_cast<std::size_t>(count) + 2u,
                 "bounded noncanonical BL count is accepted: " + std::to_string(count));
    }
    for (const std::uint16_t count : {0u, 1u, 255u}) {
        auto bytes = makeAc1015LtypeCountBody(count, false, 5);
        dwgBuffer invalid(bytes.data(), bytes.size(), &decoder);
        DRW_ObjControl control;
        const bool rejected = !control.parseDwg(DRW::AC1015, &invalid, 0);
        auto good = makeAc1015LtypeCountBody(count, false);
        dwgBuffer retry(good.data(), good.size(), &decoder);
        t.expect(rejected && control.parseDwg(DRW::AC1015, &retry, 0)
                     && control.orderedHandleSlots.size() == static_cast<std::size_t>(count) + 2u,
                 "compact BL count with body/handle gap fails and retries: " + std::to_string(count));
    }
    auto truncated = makeAc1015LtypeCountBody(257, true);
    truncated.pop_back();
    dwgBuffer invalid(truncated.data(), truncated.size(), &decoder);
    DRW_ObjControl control;
    t.expect(!control.parseDwg(DRW::AC1015, &invalid, 0),
             "truncated old BS LTYPE_CONTROL fails closed");
}

std::vector<std::uint8_t> makeLegacyControlCountBody(
    DRW::Version version, std::uint16_t count, bool legacyShort,
    std::uint16_t objectType = DRW::DwgAppIdControlObjectType) {
    auto h = [](std::uint8_t code, std::uint32_t reference) {
        dwgHandle value;
        value.code = code;
        value.ref = reference;
        value.ref64 = reference;
        for (std::uint32_t remaining = reference; remaining != 0u;
             remaining >>= 8u)
            ++value.size;
        return value;
    };

    dwgBufferW body;
    body.putObjType(version, objectType);
    auto boundary = body.bitCount();
    if (version >= DRW::AC1015)
        body.putRawLong32(0u);
    body.putHandle(h(0u, objectType == DRW::DwgUcsControlObjectType
        ? DRW::DwgUcsControlHandle : DRW::DwgAppIdControlHandle));
    body.putBitShort(0u); // Empty EED.
    if (version < DRW::AC1015) {
        boundary = body.bitCount();
        body.putRawLong32(0u); // R13/R14 place their boundary after EED.
    }
    body.putBitLong(0); // No reactors.
    if (version > DRW::AC1015)
        body.putBit(1); // No extension dictionary.
    if (legacyShort)
        body.putBitShort(count);
    else
        body.putBitLong(static_cast<std::int32_t>(count));
    if (version > DRW::AC1018)
        body.putBit(0); // No detached string stream.

    const std::uint32_t objectDataBits =
        static_cast<std::uint32_t>(body.bitCount());
    std::array<std::uint8_t, 4> encodedBoundary{};
    for (unsigned i = 0u; i < encodedBoundary.size(); ++i)
        encodedBoundary[i] = static_cast<std::uint8_t>(objectDataBits >> (8u * i));
    if (!body.patchRawBytesAtBit(boundary, encodedBoundary.data(), encodedBoundary.size()))
        return {};
    body.putHandle(h(DRW::DwgSoftPointer, 0u)); // Null control owner.
    if (version <= DRW::AC1015)
        body.putHandle(h(DRW::DwgHardOwnership, 0u));
    for (std::uint32_t index = 0; index < count; ++index)
        body.putHandle(h(DRW::DwgSoftOwnership, 0x1000u + index));
    body.alignToByte();
    return body.data();
}

struct ModernControlCountBody {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleStreamBits{0};
};

ModernControlCountBody makeModernControlCountBody(
    DRW::Version version, std::uint16_t count, bool legacyShort,
    std::uint16_t objectType = DRW::DwgAppIdControlObjectType, bool alignedFooter = true) {
    auto h = [](std::uint8_t code, std::uint32_t reference) {
        dwgHandle value;
        value.code = code;
        value.ref = reference;
        value.ref64 = reference;
        for (std::uint32_t remaining = reference; remaining != 0u;
             remaining >>= 8u)
            ++value.size;
        return value;
    };

    dwgBufferW body;
    body.putObjType(version, objectType);
    body.putHandle(h(0u, objectType == DRW::DwgUcsControlObjectType
        ? DRW::DwgUcsControlHandle : DRW::DwgAppIdControlHandle));
    body.putBitShort(0u);
    body.putBitLong(0);
    body.putBit(1); // No extension dictionary.
    if (version > DRW::AC1024)
        body.putBit(0); // No data-storage binary section.
    if (legacyShort)
        body.putBitShort(count);
    else
        body.putBitLong(static_cast<std::int32_t>(count));
    body.putBit(0); // No detached string stream.
    if (alignedFooter) {
        body.alignToByte();
        body.putRawChar8(0);
        body.putRawChar8(0);
        body.putRawChar8(0); // AC1024+ writer's zero trailer.
    }
    const std::uint32_t objectDataBits =
        static_cast<std::uint32_t>(body.bitCount());
    body.putHandle(h(DRW::DwgSoftPointer, 0u)); // Null owner.
    for (std::uint32_t index = 0; index < count; ++index)
        body.putHandle(h(DRW::DwgSoftOwnership, 0x2000u + index));
    body.alignToByte();
    const std::uint64_t totalBits = body.data().size() * 8u;
    return {body.data(), static_cast<std::uint32_t>(totalBits - objectDataBits)};
}

void testAppIdControlCountBoundary(TestContext& t) {
    DRW_TextCodec decoder;
    for (const DRW::Version version :
         {DRW::AC1015, DRW::AC1018, DRW::AC1021}) {
        decoder.setVersion(version, false);
        for (const unsigned count : {255u, 256u, 257u}) {
            for (const bool legacyShort : {false, true}) {
                const auto bytes = makeLegacyControlCountBody(
                    version, static_cast<std::uint16_t>(count), legacyShort);
                dwgBuffer input(bytes.data(), bytes.size(), &decoder);
                DRW_ObjControl control;
                const bool parsed = control.parseDwg(version, &input, 0u);
                t.expect(parsed && control.orderedHandleSlots.size() == count
                             && control.orderedHandleSlots.front() == 0x1000u
                             && control.orderedHandleSlots.back()
                                 == 0x1000u + count - 1u
                             && control.orderedHandleRoles.size() == count
                             && std::all_of(control.orderedHandleRoles.cbegin(),
                                            control.orderedHandleRoles.cend(),
                                            [](std::uint8_t role) {
                                                return role == DRW::DwgSoftOwnership;
                                            }),
                         std::string("APPID_CONTROL ")
                             + (version == DRW::AC1015 ? "AC1015 "
                                : version == DRW::AC1018 ? "AC1018 " : "AC1021 ")
                             + (legacyShort ? "bounded legacy BS "
                                            : "normative BL ")
                             + "count " + std::to_string(count)
                             + " preserves all member handles");
            }
        }
    }

    const auto truncatedBytes =
        makeLegacyControlCountBody(DRW::AC1021, 257u, false);
    std::vector<std::uint8_t> truncated = truncatedBytes;
    truncated.pop_back();
    dwgBuffer invalid(truncated.data(), truncated.size(), &decoder);
    DRW_ObjControl retryControl;
    const bool rejected = !retryControl.parseDwg(DRW::AC1021, &invalid, 0u);
    dwgBuffer retry(truncatedBytes.data(), truncatedBytes.size(), &decoder);
    t.expect(rejected && retryControl.parseDwg(DRW::AC1021, &retry, 0u)
                 && retryControl.orderedHandleSlots.size() == 257u,
             "truncated APPID_CONTROL fails closed and the same object retries");

    for (const DRW::Version version :
         {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        decoder.setVersion(version, false);
        for (const std::uint16_t count : {255u, 256u, 257u}) {
            for (const bool legacyShort : {false, true}) {
                const auto frame = makeModernControlCountBody(
                    version, count, legacyShort);
                dwgBuffer input(frame.bytes.data(), frame.bytes.size(),
                                &decoder);
                DRW_ObjControl control;
                const bool parsed = control.parseDwg(
                    version, &input, frame.handleStreamBits);
                t.expect(parsed && control.orderedHandleSlots.size() == count
                             && control.orderedHandleSlots.front() == 0x2000u
                             && control.orderedHandleSlots.back()
                                 == 0x2000u + count - 1u
                             && control.orderedHandleRoles.size() == count
                             && std::all_of(control.orderedHandleRoles.cbegin(),
                                            control.orderedHandleRoles.cend(),
                                            [](std::uint8_t role) {
                                                return role == DRW::DwgSoftOwnership;
                                            }),
                         std::string("APPID_CONTROL ")
                             + (version == DRW::AC1024 ? "AC1024 "
                                : version == DRW::AC1027 ? "AC1027 " : "AC1032 ")
                             + (legacyShort ? "bounded legacy BS "
                                            : "normative BL ")
                             + "count " + std::to_string(count)
                             + " preserves detached member handles");
            }
        }

        const auto validFrame = makeModernControlCountBody(
            version, 257u, false);
        auto truncatedBytes = validFrame.bytes;
        truncatedBytes.pop_back();
        dwgBuffer invalid(truncatedBytes.data(), truncatedBytes.size(),
                          &decoder);
        DRW_ObjControl retryControl;
        const bool rejected = !retryControl.parseDwg(
            version, &invalid, validFrame.handleStreamBits);
        dwgBuffer retry(validFrame.bytes.data(), validFrame.bytes.size(),
                        &decoder);
        t.expect(rejected && retryControl.parseDwg(
                                version, &retry,
                                validFrame.handleStreamBits)
                     && retryControl.orderedHandleSlots.size() == 257u,
                 "truncated modern APPID_CONTROL fails closed and retries");
    }
}

void testUcsControlCountBoundary(TestContext& t) {
    DRW_TextCodec decoder;
    for (const auto version : {DRW::AC1012, DRW::AC1014, DRW::AC1015,
                               DRW::AC1018, DRW::AC1021, DRW::AC1024,
                               DRW::AC1027, DRW::AC1032}) {
        decoder.setVersion(version, false);
        for (const std::uint16_t count : {0u, 255u, 256u, 257u, 513u}) {
            for (const bool legacyShort : {false, true}) {
                ModernControlCountBody frame;
                if (version < DRW::AC1024) {
                    frame.bytes = makeLegacyControlCountBody(
                        version, count, legacyShort, DRW::DwgUcsControlObjectType);
                } else {
                    frame = makeModernControlCountBody(
                        version, count, legacyShort, DRW::DwgUcsControlObjectType, legacyShort);
                }
                dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &decoder);
                DRW_ObjControl control;
                bool complete = control.parseDwg(version, &input, frame.handleStreamBits)
                    && control.handlesList.size() == count
                    && control.orderedHandleSlots.size() == count
                    && control.orderedHandleRoles.size() == count;
                const auto base = version < DRW::AC1024 ? 0x1000u : 0x2000u;
                for (std::size_t index = 0u; complete && index < count; ++index) {
                    complete = control.orderedHandleSlots[index] == base + index
                        && control.orderedHandleRoles[index] == DRW::DwgSoftOwnership;
                }
                t.expect(complete, "UCS_CONTROL " + std::to_string(version)
                    + (legacyShort ? " bounded legacy BS " : " normative BL ")
                    + std::to_string(count) + " preserves the complete ordered membership");
            }
        }
    }

    decoder.setVersion(DRW::AC1024, false);
    const auto frame = makeModernControlCountBody(
        DRW::AC1024, 256u, false, DRW::DwgUcsControlObjectType, false);
    auto wrongFlag = frame.bytes;
    const auto absentBit = wrongFlag.size() * 8u - frame.handleStreamBits - 1u;
    wrongFlag[absentBit / 8u] |= static_cast<std::uint8_t>(0x80u >> (absentBit % 8u));
    dwgBuffer invalid(wrongFlag.data(), wrongFlag.size(), &decoder);
    DRW_ObjControl control;
    const bool rejected = !control.parseDwg(DRW::AC1024, &invalid, frame.handleStreamBits)
        && control.orderedHandleSlots.empty();
    dwgBuffer retry(frame.bytes.data(), frame.bytes.size(), &decoder);
    t.expect(rejected && control.parseDwg(DRW::AC1024, &retry, frame.handleStreamBits)
        && control.orderedHandleSlots.size() == 256u,
        "UCS_CONTROL rejects an unqualified string marker and retries on corrected bytes");

    // Moving the handle stream eight bits later leaves a count that can
    // look valid under both scalar reads, but neither reaches its boundary.
    const auto ambiguousBoundary = frame.handleStreamBits - 8u;
    dwgBuffer unclassified(frame.bytes.data(), frame.bytes.size(), &decoder);
    const bool refused = !control.parseDwg(DRW::AC1024, &unclassified, ambiguousBoundary)
        && control.orderedHandleSlots.empty();
    dwgBuffer corrected(frame.bytes.data(), frame.bytes.size(), &decoder);
    t.expect(refused && control.parseDwg(DRW::AC1024, &corrected, frame.handleStreamBits)
        && control.orderedHandleSlots.size() == 256u,
        "UCS_CONTROL refuses plausible scalar readings without a discriminating boundary and retries");
}


void testErasedBlockRecordTableRecovery(TestContext& t) {
    const auto samplePath = std::filesystem::path(
        LIBDXFRW_READER_FIXTURE_DIR) / "ordinary_enc_AC1015.dwg";
    std::ifstream sampleInput(samplePath, std::ios::binary);
    const bool sampleOpened = sampleInput.is_open();
    std::vector<std::uint8_t> sampleBytes(
        (std::istreambuf_iterator<char>(sampleInput)),
        std::istreambuf_iterator<char>());
    t.expect(sampleOpened,
             "tracked AC1015 source fixture is available for its header profile");
    if (sampleBytes.empty())
        return;
    TableControlRecoveryReader sourceReader(sampleBytes);
    DRW_Header sourceHeader;
    std::map<std::int16_t, std::uint32_t> controlHandles;
    const bool sourcePrepared = sourceReader.readTrackedAc1015Header(
        sourceHeader, controlHandles);
    t.expect(sourcePrepared,
             "tracked AC1015 source header supplies the nine control handles");
    if (!sourcePrepared)
        return;

    {
        GeneratedTableControls drawing(
            sourceHeader, controlHandles,
            {{DRW::DwgBlockControlObjectType,
              {0x9030u, 0x9031u, 0x9032u}}});
        TableControlRecoveryReader reader(drawing.bytes);
        t.expect(drawing.install(reader),
                 "generated AC1015 control frames install with unique handles");
        const bool read = reader.readTables(drawing.header, drawing.bytes);
        t.expect(read && reader.danglingBlockRecords() == 3u
                     && reader.ObjectMap.empty(),
                 "BLOCK_CONTROL skips and records absent ordinary records");
        std::vector<std::pair<std::uint32_t, std::uint64_t>> reported;
        for (const DwgIntegrityDiagnostic& diagnostic : reader.diagnostics()) {
            if (diagnostic.kind
                != DwgIntegrityCheckKind::TableControlDanglingHandle)
                continue;
            t.expect(diagnostic.severity == DwgIntegritySeverity::Warning
                         && diagnostic.phase == DwgIntegrityPhase::SectionParser
                         && diagnostic.hasLogicalHandle && diagnostic.hasExpected,
                     "dangling block record diagnostic carries warning severity, phase, and links");
            reported.emplace_back(diagnostic.logicalHandle, diagnostic.expected);
        }
        const std::vector<std::pair<std::uint32_t, std::uint64_t>> expected{
            {0x9030u, controlHandles.at(DRW::DwgBlockControlObjectType)},
            {0x9031u, controlHandles.at(DRW::DwgBlockControlObjectType)},
            {0x9032u, controlHandles.at(DRW::DwgBlockControlObjectType)}};
        t.expect(reported == expected,
                 "each missing BLOCK_RECORD diagnostic identifies its control and handle");
    }

    for (const auto& scenario : {
             std::pair<const char*, std::vector<std::uint32_t>>{
                 "model space", {0x9040u, 0u}},
             {"paper space", {0u, 0x9041u}},
             {"both phantom records", {0x9040u, 0x9041u}}}) {
        GeneratedTableControls drawing(
            sourceHeader, controlHandles, {}, scenario.second);
        TableControlRecoveryReader reader(drawing.bytes);
        const bool installed = drawing.install(reader);
        const bool read = installed
            && reader.readTables(drawing.header, drawing.bytes);
        t.expect(installed && !read && reader.danglingBlockRecords() == 0u
                     && reader.tablesEmpty()
                     && reader.ObjectMap.size() == drawing.objects.size(),
                 std::string("missing ") + scenario.first
                     + " phantom record fails and rolls back the table phase");
    }

    {
        // BLOCK_CONTROL's absent record is first tolerated; the later APPID
        // control lists another absent record and must roll the whole phase
        // back while retaining the earlier warning as diagnostic evidence.
        GeneratedTableControls drawing(
            sourceHeader, controlHandles,
            {{DRW::DwgBlockControlObjectType, {0x9030u}},
             {DRW::DwgAppIdControlObjectType, {0x9001u}}});
        TableControlRecoveryReader reader(drawing.bytes);
        const bool installed = drawing.install(reader);
        const bool read = installed
            && reader.readTables(drawing.header, drawing.bytes);
        t.expect(installed && !read && reader.danglingBlockRecords() == 0u
                     && reader.tablesEmpty()
                     && reader.ObjectMap.size() == drawing.objects.size(),
                 "later non-block missing record rolls back skipped block records and consumed controls");
        std::size_t danglingWarnings = 0u;
        for (const DwgIntegrityDiagnostic& diagnostic : reader.diagnostics()) {
            if (diagnostic.kind
                == DwgIntegrityCheckKind::TableControlDanglingHandle)
                ++danglingWarnings;
        }
        t.expect(danglingWarnings == 1u,
                 "rollback retains the earlier dangling-record diagnostic");
    }
}

void testMixedMissingBlockOwnership(TestContext& t) {
    std::ofstream output;
    DRW_Header header;
    for (std::uint32_t missingPosition = 0u; missingPosition < 3u;
         ++missingPosition) {
        const std::uint32_t lowerOwner = 0x630u + missingPosition;
        const std::uint32_t lowerBase = 0xA30u + missingPosition * 0x10u;
        std::vector<std::uint32_t> lowerHandles;
        std::vector<std::uint32_t> lowerValidHandles;
        ModelerDispatchFrameWriter lowerWriter(&output, &header);
        bool lowerGenerated = true;
        for (std::uint32_t position = 0u; position < 3u; ++position) {
            const std::uint32_t handle = lowerBase + position;
            lowerHandles.push_back(handle);
            if (position == missingPosition)
                continue;
            lowerValidHandles.push_back(handle);
            lowerGenerated = lowerWriter.encodeEmptySolid(handle, lowerOwner)
                && lowerGenerated;
        }
        t.expect(lowerGenerated,
                 "generated lower walker frames cover missing position "
                     + std::to_string(missingPosition));
        if (!lowerGenerated)
            continue;

        auto lowerBytes = lowerWriter.buffer();
        dwgRW lowerParent("");
        auto lowerBlockOwner = std::make_unique<DRW_Block_Record>();
        DRW_Block_Record* lowerBlock = lowerBlockOwner.get();
        lowerBlock->handle = lowerOwner;
        lowerBlock->name = "LOWER_MIXED_OWNER";
        DwgBlockOwnershipTestAccess::setEntityHandles(*lowerBlock,
                                                      lowerHandles);
        ModelerDispatchReader lowerReader(
            std::unique_ptr<dwgBuffer>(new dwgBuffer(lowerBytes.data(),
                                                     lowerBytes.size())),
            &lowerParent);
        lowerReader.setFormatVersion(DRW::AC1027);
        lowerReader.blockRecordmap.emplace(lowerOwner, lowerBlock);
        (void)lowerBlockOwner.release(); // reader owns block-record values.
        bool lowerFramesMapped = true;
        for (const std::uint32_t handle : lowerValidHandles) {
            const auto found = std::find_if(
                lowerWriter.objectOffsets().cbegin(),
                lowerWriter.objectOffsets().cend(),
                [handle](const auto& entry) { return entry.first == handle; });
            if (found == lowerWriter.objectOffsets().cend()) {
                lowerFramesMapped = false;
                continue;
            }
            lowerReader.ObjectMap.emplace(
                handle, objHandle(38u, handle, found->second));
        }
        t.expect(lowerFramesMapped,
                 "lower walker receives exact offsets for the valid siblings");
        if (!lowerFramesMapped)
            continue;
        dwgBuffer lowerStream(lowerBytes.data(), lowerBytes.size());
        ModelerDispatchSink lowerSink;
        lowerSink.activeWalkOwner = lowerOwner;
        const bool lowerWalked = lowerReader.walkBlockRecordEntities(
            lowerBlock, &lowerStream, lowerSink, lowerOwner, lowerOwner);
        const std::uint32_t lowerMissingHandle =
            lowerHandles[missingPosition];
        const auto lowerMissingDiagnostic = std::find_if(
            lowerReader.entityFailures().cbegin(),
            lowerReader.entityFailures().cend(),
            [lowerOwner, lowerMissingHandle](const auto& diagnostic) {
                return diagnostic.handle == lowerMissingHandle
                    && diagnostic.blockRecordHandle == lowerOwner
                    && diagnostic.phase
                        == dwgReader::DwgEntityFailurePhase::BlockFinalize;
            });
        bool lowerOrderCorrect = lowerWalked
            && lowerSink.modeler.size() == lowerValidHandles.size();
        for (std::size_t index = 0u;
             lowerOrderCorrect && index < lowerValidHandles.size(); ++index) {
            lowerOrderCorrect = lowerSink.modeler[index].entity.handle
                    == lowerValidHandles[index]
                && lowerSink.modeler[index].walkOwner == lowerOwner;
        }
        t.expect(lowerOrderCorrect,
                 "lower walker skips the missing position "
                     + std::to_string(missingPosition)
                     + " and reports valid siblings in source order");
        t.expect(lowerMissingDiagnostic != lowerReader.entityFailures().cend(),
                 "lower walker records the exact missing handle and owner at position "
                     + std::to_string(missingPosition));

        const std::uint32_t badRecordHandle = 0x640u + missingPosition * 0x10u;
        const std::uint32_t badBlockHandle = badRecordHandle + 1u;
        const std::uint32_t badEndHandle = badRecordHandle + 2u;
        const std::uint32_t badBase = 0xA80u + missingPosition * 0x10u;
        const std::uint32_t badMissingSolid = badBase + missingPosition;
        const std::uint32_t goodRecordHandle = badRecordHandle + 3u;
        const std::uint32_t goodBlockHandle = badRecordHandle + 4u;
        const std::uint32_t goodEndHandle = badRecordHandle + 5u;
        const std::uint32_t goodSolid = 0xB80u + missingPosition;
        const std::string badName = "BAD_MIXED_OWNER_"
            + std::to_string(missingPosition);
        const std::string goodName = "GOOD_AFTER_BAD_"
            + std::to_string(missingPosition);
        ModelerDispatchFrameWriter blockWriter(&output, &header);
        bool blockFramesGenerated = blockWriter.encodeBlockDelimiter(
            badBlockHandle, badRecordHandle, badName, false);
        std::vector<std::uint32_t> badHandles;
        for (std::uint32_t position = 0u; position < 3u; ++position) {
            const std::uint32_t handle = badBase + position;
            badHandles.push_back(handle);
            if (position != missingPosition) {
                blockFramesGenerated = blockWriter.encodeEmptySolid(
                    handle, badRecordHandle) && blockFramesGenerated;
            }
        }
        blockFramesGenerated = blockWriter.encodeBlockDelimiter(
            badEndHandle, badRecordHandle, badName, true)
            && blockFramesGenerated;
        blockFramesGenerated = blockWriter.encodeBlockDelimiter(
            goodBlockHandle, goodRecordHandle, goodName, false)
            && blockFramesGenerated;
        blockFramesGenerated = blockWriter.encodeEmptySolid(
            goodSolid, goodRecordHandle) && blockFramesGenerated;
        blockFramesGenerated = blockWriter.encodeBlockDelimiter(
            goodEndHandle, goodRecordHandle, goodName, true)
            && blockFramesGenerated;
        t.expect(blockFramesGenerated,
                 "generated strict preflight frames cover missing position "
                     + std::to_string(missingPosition));
        if (!blockFramesGenerated)
            continue;

        auto blockBytes = blockWriter.buffer();
        dwgRW blockParent("");
        ModelerDispatchReader blockReader(
            std::unique_ptr<dwgBuffer>(new dwgBuffer(blockBytes.data(),
                                                     blockBytes.size())),
            &blockParent);
        blockReader.setFormatVersion(DRW::AC1027);
        const auto addRecord = [&blockReader](
                                  std::uint32_t handle,
                                  const std::string& name,
                                  std::uint32_t block,
                                  std::uint32_t endBlock,
                                  std::vector<std::uint32_t> entities) {
            auto record = std::make_unique<DRW_Block_Record>();
            record->handle = handle;
            record->name = name;
            DwgBlockOwnershipTestAccess::setDelimiters(*record, block,
                                                       endBlock);
            DwgBlockOwnershipTestAccess::setEntityHandles(*record,
                                                          std::move(entities));
            DRW_Block_Record* raw = record.get();
            blockReader.blockRecordmap.emplace(handle, raw);
            (void)record.release();
        };
        addRecord(badRecordHandle, badName, badBlockHandle, badEndHandle,
                  std::move(badHandles));
        addRecord(goodRecordHandle, goodName, goodBlockHandle, goodEndHandle,
                  {goodSolid});
        for (const auto& frame : blockWriter.objectOffsets()) {
            const bool isBlockDelimiter = frame.first == badBlockHandle
                || frame.first == goodBlockHandle;
            const bool isEndDelimiter = frame.first == badEndHandle
                || frame.first == goodEndHandle;
            const std::uint32_t type = isBlockDelimiter ? 4u
                : isEndDelimiter ? 5u : 38u;
            blockReader.ObjectMap.emplace(
                frame.first, objHandle(type, frame.first, frame.second));
        }
        BlockPreflightSink blockSink;
        const bool complete = blockReader.readBlocks(blockBytes, blockSink);
        const auto missingDiagnostic = std::find_if(
            blockReader.entityFailures().cbegin(),
            blockReader.entityFailures().cend(),
            [badRecordHandle, badMissingSolid](const auto& diagnostic) {
                return diagnostic.handle == badMissingSolid
                    && diagnostic.blockRecordHandle == badRecordHandle
                    && diagnostic.phase
                        == dwgReader::DwgEntityFailurePhase::BlockFinalize;
            });
        t.expect(!complete
                     && missingDiagnostic != blockReader.entityFailures().cend(),
                 "strict preflight diagnoses the exact missing handle at position "
                     + std::to_string(missingPosition));
        t.expect(blockSink.blockRecords
                         == std::vector<std::uint32_t>{goodRecordHandle}
                     && blockSink.blocks == std::vector<std::string>{goodName}
                     && blockSink.endBlocks == 1u
                     && blockSink.modeler.size() == 1u
                     && blockSink.modeler.front().entity.handle == goodSolid,
                 "strict preflight quarantines the malformed owner and publishes the next valid owner at position "
                     + std::to_string(missingPosition));
    }
}

void testBoundedEedApplicationChunks(TestContext& t) {
    const auto appendChunk = [](dwgBufferW& output, std::uint32_t appHandle,
                                const std::vector<std::uint8_t>& data) {
        if (data.empty() || data.size() >
                static_cast<std::size_t>(
                    (std::numeric_limits<std::uint16_t>::max)()))
            return false;
        output.putBitShort(static_cast<std::uint16_t>(data.size()));
        dwgHandle app;
        app.code = 5u;
        app.size = 2u;
        app.ref = appHandle;
        app.ref64 = appHandle;
        output.putHandle(app);
        output.putBytes(data.data(), data.size());
        return output.isGood();
    };
    const auto bitPosition = [](const dwgBuffer& input) {
        return input.getPosition() * 8u + input.getBitPos();
    };
    const std::vector<std::uint8_t> firstData{2u, 0u, 70u, 0x34u, 0x12u};
    const std::vector<std::uint8_t> secondData{4u, 3u, 0xAAu, 0xBBu, 0xCCu};
    constexpr std::uint32_t objectSentinel = 0x5A17C0DEu;

    dwgBufferW validWriter;
    const bool validGenerated = appendChunk(validWriter, 0x123u, firstData)
        && appendChunk(validWriter, 0x456u, secondData);
    validWriter.putBitShort(0u); // terminates the application-chunk list
    const std::uint64_t validSentinelBit = validWriter.bitCount();
    validWriter.putRawLong32(objectSentinel);
    t.expect(validGenerated && validWriter.isGood(),
             "source-authored EED vector writes two bounded application chunks");
    if (!validGenerated || !validWriter.isGood())
        return;
    auto validBytes = validWriter.data();
    dwgBuffer validInput(validBytes.data(), validBytes.size());
    std::vector<DwgEedChunk> chunks;
    const bool parsed = readDwgEed(DRW::AC1027, validInput, chunks,
                                   validWriter.bitCount());
    bool validValues = parsed && chunks.size() == 2u
        && chunks[0].appHandle == 0x123u && chunks[0].items.size() == 2u
        && chunks[0].items[0].code() == 1002
        && chunks[0].items[0].content.s != nullptr
        && *chunks[0].items[0].content.s == "{"
        && chunks[0].items[1].code() == 1070
        && chunks[0].items[1].i_val() == 0x1234
        && chunks[1].appHandle == 0x456u && chunks[1].items.size() == 1u
        && chunks[1].items[0].code() == 1004
        && chunks[1].items[0].binary() != nullptr
        && *chunks[1].items[0].binary()
            == std::vector<std::uint8_t>({0xAAu, 0xBBu, 0xCCu});
    t.expect(validValues,
             "bounded EED parser preserves exact application order and typed item values");
    t.expect(parsed && bitPosition(validInput) == validSentinelBit
                 && validInput.getRawLong32()
                        == static_cast<std::int32_t>(objectSentinel),
             "valid EED termination leaves the following object sentinel untouched");

    std::vector<DwgEedChunk> repeatedApplications(3u);
    repeatedApplications[0].appHandle = 0x123u;
    repeatedApplications[0].items.emplace_back(1070, 1);
    repeatedApplications[0].items.emplace_back(1003, std::string("LAYER_A"));
    repeatedApplications[0].layerRefs.push_back({1u, 0xAAu});
    repeatedApplications[1].appHandle = 0x456u;
    repeatedApplications[1].items.emplace_back(1000, std::string("OTHER"));
    repeatedApplications[2].appHandle = 0x123u;
    repeatedApplications[2].items.emplace_back(1070, 2);
    repeatedApplications[2].items.emplace_back(1003, std::string("LAYER_B"));
    repeatedApplications[2].layerRefs.push_back({1u, 0xBBu});
    const bool groupedApplications =
        coalesceDwgEedChunksByApp(repeatedApplications);
    t.expect(groupedApplications && repeatedApplications.size() == 2u
                 && repeatedApplications[0].appHandle == 0x123u
                 && repeatedApplications[0].items.size() == 4u
                 && repeatedApplications[0].items[0].i_val() == 1
                 && repeatedApplications[0].items[2].i_val() == 2
                 && repeatedApplications[0].layerRefs.size() == 2u
                 && repeatedApplications[0].layerRefs[0].itemIndex == 1u
                 && repeatedApplications[0].layerRefs[0].handleRef == 0xAAu
                 && repeatedApplications[0].layerRefs[1].itemIndex == 3u
                 && repeatedApplications[0].layerRefs[1].handleRef == 0xBBu
                 && repeatedApplications[1].appHandle == 0x456u
                 && repeatedApplications[1].items.size() == 1u
                 && repeatedApplications[1].items[0].content.s != nullptr
                 && *repeatedApplications[1].items[0].content.s == "OTHER",
             "repeated physical EED chunks become one ordered logical APPID group with remapped layer refs");

    const std::vector<std::uint8_t> malformedData{4u, 4u, 0x7Fu};
    const std::vector<std::uint8_t> followingData{70u, 0x78u, 0x56u};
    dwgBufferW malformedWriter;
    const bool malformedGenerated =
        appendChunk(malformedWriter, 0x123u, firstData)
        && appendChunk(malformedWriter, 0x456u, malformedData);
    const std::uint64_t followingChunkBit = malformedWriter.bitCount();
    const bool followingGenerated = appendChunk(
        malformedWriter, 0x789u, followingData);
    malformedWriter.putBitShort(0u);
    const std::uint64_t malformedSentinelBit = malformedWriter.bitCount();
    malformedWriter.putRawLong32(objectSentinel);
    t.expect(malformedGenerated && followingGenerated
                 && malformedWriter.isGood(),
             "malformed EED vector retains a valid following application and object sentinel");
    if (!malformedGenerated || !followingGenerated || !malformedWriter.isGood())
        return;

    auto malformedBytes = malformedWriter.data();
    dwgBuffer malformedInput(malformedBytes.data(), malformedBytes.size());
    DwgEedChunk prior;
    prior.appHandle = 0x999u;
    prior.items.emplace_back(1070, 77);
    std::vector<DwgEedChunk> unchanged{prior};
    const bool rejected = !readDwgEed(
        DRW::AC1027, malformedInput, unchanged, malformedWriter.bitCount());
    t.expect(rejected && unchanged.size() == 1u
                 && unchanged[0].appHandle == 0x999u
                 && unchanged[0].items.size() == 1u
                 && unchanged[0].items[0].i_val() == 77
                 && bitPosition(malformedInput) == followingChunkBit,
             "overlong variable item is refused within its app span without partial EED publication or consuming the next chunk");

    dwgBuffer followingInput(malformedBytes.data(), malformedBytes.size());
    const bool bytePositioned =
        followingInput.setPosition(followingChunkBit / 8u);
    if (bytePositioned) {
        followingInput.setBitPos(
            static_cast<std::uint8_t>(followingChunkBit & 7u));
    }
    const bool positioned = bytePositioned && followingInput.isGood()
        && bitPosition(followingInput) == followingChunkBit;
    std::vector<DwgEedChunk> followingChunks;
    const bool followingParsed = positioned && readDwgEed(
        DRW::AC1027, followingInput, followingChunks,
        malformedWriter.bitCount());
    const bool followingValue = followingParsed
        && followingChunks.size() == 1u
        && followingChunks[0].appHandle == 0x789u
        && followingChunks[0].items.size() == 1u
        && followingChunks[0].items[0].code() == 1070
        && followingChunks[0].items[0].i_val() == 0x5678;
    t.expect(followingValue
                 && bitPosition(followingInput) == malformedSentinelBit
                 && followingInput.getRawLong32()
                        == static_cast<std::int32_t>(objectSentinel),
             "the untouched next EED chunk and following object sentinel remain independently readable after refusal");
}

void testMalformedEedEntityDoesNotBlockFollowingEntity(TestContext& t) {
    constexpr std::uint32_t badRecordHandle = 0x660u;
    constexpr std::uint32_t badBlockHandle = 0x661u;
    constexpr std::uint32_t badEndBlockHandle = 0x662u;
    constexpr std::uint32_t malformedLineHandle = 0xA60u;
    constexpr std::uint32_t goodRecordHandle = 0x670u;
    constexpr std::uint32_t goodBlockHandle = 0x671u;
    constexpr std::uint32_t goodEndBlockHandle = 0x672u;
    constexpr std::uint32_t followingLineHandle = 0xA61u;
    std::ofstream output;
    DRW_Header header;
    ModelerDispatchFrameWriter writer(&output, &header);
    const bool generated =
        writer.encodeBlockDelimiter(badBlockHandle, badRecordHandle,
                                    "EED_MALFORMED", false)
        && writer.encodeLineWithEed(malformedLineHandle, badRecordHandle,
                                    true)
        && writer.encodeBlockDelimiter(badEndBlockHandle, badRecordHandle,
                                       "EED_MALFORMED", true)
        && writer.encodeBlockDelimiter(goodBlockHandle, goodRecordHandle,
                                       "EED_RECOVERY", false)
        && writer.encodeLineWithEed(followingLineHandle, goodRecordHandle,
                                    false)
        && writer.encodeBlockDelimiter(goodEndBlockHandle, goodRecordHandle,
                                       "EED_RECOVERY", true);
    t.expect(generated,
             "in-memory AC1027 writer frames a malformed-EED block and a separate following valid block");
    if (!generated)
        return;

    auto bytes = writer.buffer();
    dwgRW parent("");
    ModelerDispatchReader reader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(bytes.data(), bytes.size())),
        &parent);
    reader.setFormatVersion(DRW::AC1027);
    const auto addRecord = [&reader](std::uint32_t handle,
                                     const std::string& name,
                                     std::uint32_t block,
                                     std::uint32_t endBlock,
                                     std::uint32_t entity) {
        auto record = std::make_unique<DRW_Block_Record>();
        record->handle = handle;
        record->name = name;
        DwgBlockOwnershipTestAccess::setDelimiters(
            *record, block, endBlock);
        DwgBlockOwnershipTestAccess::setEntityHandles(*record, {entity});
        reader.blockRecordmap.emplace(handle, record.get());
        (void)record.release();
    };
    addRecord(badRecordHandle, "EED_MALFORMED", badBlockHandle,
              badEndBlockHandle, malformedLineHandle);
    addRecord(goodRecordHandle, "EED_RECOVERY", goodBlockHandle,
              goodEndBlockHandle, followingLineHandle);
    for (const auto& frame : writer.objectOffsets()) {
        const std::uint32_t type =
            frame.first == badBlockHandle || frame.first == goodBlockHandle
                ? 4u
            : frame.first == badEndBlockHandle ||
                      frame.first == goodEndBlockHandle
                ? 5u
                : 19u;
        reader.ObjectMap.emplace(
            frame.first, objHandle(type, frame.first, frame.second));
    }

    BlockPreflightSink sink;
    const bool read = reader.readBlocks(bytes, sink);
    const auto malformedDiagnostic = std::find_if(
        reader.entityFailures().cbegin(), reader.entityFailures().cend(),
        [malformedLineHandle, badRecordHandle](const auto& diagnostic) {
            return diagnostic.handle == malformedLineHandle
                && diagnostic.blockRecordHandle == badRecordHandle
                && diagnostic.phase == dwgReader::DwgEntityFailurePhase::TypedBody;
        });
    t.expect(!read && malformedDiagnostic != reader.entityFailures().cend(),
             "bounded EED failure is attributed to the malformed block without confusing it with the separate valid block");
    t.expect(sink.blockRecords == std::vector<std::uint32_t>{goodRecordHandle}
                 && sink.blocks == std::vector<std::string>{"EED_RECOVERY"}
                 && sink.endBlocks == 1u
                 && sink.lines == std::vector<std::uint32_t>{followingLineHandle},
             "malformed entity publishes no partial LINE callback and the separate following block is still processed");
}

class FrameCustodyTestReader final : public dwgReader21 {
public:
    using dwgReader::DwgFrameMapLease;
    using dwgReader::DwgStagedFrame;
    using dwgReader::abandonStagedFrame;
    using dwgReader::detachDwgSourceFrame;
    using dwgReader::markDwgFrameOutcome;
    using dwgReader::readDwgHandles;
    using dwgReader::restoreStagedFrame;
    using dwgReader::stageCurrentEntityFrame;
    using dwgReader::stageDetachedDwgSourceFrame;
    using dwgReader::validateStagedFrame;

    FrameCustodyTestReader()
        : dwgReader21(std::make_unique<dwgBuffer>(nullptr, 0u), nullptr) {
        version = DRW::AC1021;
    }
};

void testStagedFrameCustody(TestContext& t) {
    constexpr std::uint32_t handle = 0xB10u;
    for (unsigned scenario = 0u; scenario < 4u; ++scenario) {
        std::vector<std::uint8_t> bytes;
        auto map = journalHandleMap({{handle, {0u}}}, bytes);
        dwgBuffer mapBuffer(map.data(), map.size());
        FrameCustodyTestReader reader;
        const bool indexed = !map.empty() && reader.readDwgHandles(
            &mapBuffer, 0u, map.size(), bytes.size());
        t.expect(indexed, "frame custody indexes the source map");
        if (!indexed)
            continue;
        const auto it = reader.ObjectMap.find(handle);
        t.expect(it != reader.ObjectMap.end(), "frame custody finds its source");
        if (it == reader.ObjectMap.end())
            continue;
        const auto object = it->second;
        FrameCustodyTestReader::DwgFrameMapLease lease;
        const bool detached = reader.detachDwgSourceFrame(reader.ObjectMap, it, lease)
            && reader.stageDetachedDwgSourceFrame(lease);
        t.expect(detached, "frame custody detaches and stages its source");
        if (!detached)
            continue;
        FrameCustodyTestReader::DwgStagedFrame frame;
        frame.lease.emplace(std::move(lease));
        DRW_DwgFramePublication publication;
        publication.m_handle = handle;
        publication.m_sourceOffset = object.loc;
        publication.m_sourceMapOrdinal = object.sourceOrdinal;
        publication.m_sourceOffsetSpace = object.sourceOffsetSpace;
        publication.m_hasSourceLocation = true;
        if (scenario == 3u) {
            t.expect(!reader.validateStagedFrame(frame)
                && reader.abandonStagedFrame(frame) && !frame.hasDetachedLease()
                && reader.ObjectMap.empty()
                && reader.m_dwgSourceFrameLedger.front().m_disposition
                    == DRW_DwgFrameDisposition::Quarantined,
                "receiptless frame is invalid and can be quarantined");
            continue;
        }
        const bool staged = reader.stageCurrentEntityFrame(frame, publication);
        t.expect(staged && reader.validateStagedFrame(frame)
            && !reader.stageCurrentEntityFrame(frame, publication)
            && reader.validateStagedFrame(frame),
            "duplicate publication cannot replace the staged receipt");
        if (!staged)
            continue;
        if (scenario == 0u) {
            t.expect(reader.restoreStagedFrame(frame) && !frame.hasDetachedLease()
                && reader.ObjectMap.count(handle) == 1u
                && reader.m_dwgSourceFrameLedger.front().m_disposition
                    == DRW_DwgFrameDisposition::Pending,
                "restoring staged custody returns the source and pending ledger");
        } else {
            const bool failed = scenario != 2u || reader.markDwgFrameOutcome(
                handle, DRW_DwgFrameDisposition::Failed,
                DRW_DwgFrameCoverageReason::CallbackException);
            const bool abandoned = failed && reader.abandonStagedFrame(frame);
            const auto& entry = reader.m_dwgSourceFrameLedger.front();
            t.expect(abandoned && !frame.hasDetachedLease() && reader.ObjectMap.empty()
                && entry.m_publicationCount == 0u
                && entry.m_disposition == (scenario == 2u ? DRW_DwgFrameDisposition::Failed
                                                         : DRW_DwgFrameDisposition::Quarantined)
                && (scenario != 2u || entry.m_reason == DRW_DwgFrameCoverageReason::CallbackException),
                "abandoning custody preserves callback failure or quarantines the frame");
        }
    }
}

void testErasedInsertTarget(TestContext& t) {
    static constexpr std::uint32_t owner = 0x700u, insert = 0xB00u;
    constexpr std::uint32_t erased = 0x600u, live = 0x601u;
    for (const auto version : {DRW::AC1018, DRW::AC1021, DRW::AC1024,
                               DRW::AC1027, DRW::AC1032}) {
        for (const bool missing : {false, true}) {
            std::ofstream output;
            DRW_Header header;
            ModelerDispatchFrameWriter writer(&output, &header, version);
            const auto target = missing ? erased : live;
            std::vector<std::uint8_t> encoded;
            if (version == DRW::AC1018) {
                JournalInsertWriter source;
                source.handle = insert;
                source.parentHandle = DRW::NoHandle;
                source.setType();
                source.blockRecH.ref = target;
                encoded = journalFrame(source);
            } else if (writer.encodeInsert(insert, DRW::NoHandle, target)) {
                encoded = writer.buffer();
            }
            const bool generated = !encoded.empty();
            t.expect(generated, "erased INSERT control encodes");
            if (!generated)
                continue;
            for (const bool blockWalk : {false, true}) {
                std::vector<std::uint8_t> bytes;
                const auto map = journalHandleMap({{insert, encoded}}, bytes);
                dwgRW parent("");
                ModelerDispatchReader reader(std::make_unique<dwgBuffer>(
                    bytes.data(), bytes.size()), &parent);
                reader.setFormatVersion(version);
                auto targetRecord = std::make_unique<DRW_Block_Record>();
                targetRecord->handle = live;
                targetRecord->name = "PLACED";
                reader.blockRecordmap.emplace(live, targetRecord.get());
                (void)targetRecord.release();
                reader.m_danglingBlockRecords.insert(erased);
                auto mapBytes = map;
                dwgBuffer mapBuffer(mapBytes.data(), mapBytes.size());
                const bool indexed = !map.empty() && reader.readDwgHandles(
                    &mapBuffer, 0u, mapBytes.size(), bytes.size());
                t.expect(indexed, "erased INSERT control indexes its source frame");
                if (!indexed)
                    continue;
                dwgBuffer input(bytes.data(), bytes.size());
                ModelerDispatchSink sink;
                DRW_Block_Record record;
                record.handle = owner;
                record.name = "*Model_Space";
                DwgBlockOwnershipTestAccess::setEntityHandles(record, {insert});
                const bool read = blockWalk
                    ? reader.walkBlockRecordEntities(&record, &input, sink)
                    : reader.readDwgEntities(sink, &input);
                const auto& diagnostics = reader.integrityDiagnostics();
                const auto found = std::find_if(diagnostics.cbegin(), diagnostics.cend(),
                    [](const DwgIntegrityDiagnostic& d) {
                        return d.kind == DwgIntegrityCheckKind::EntityBlockRecordErased;
                    });
                const auto& ledger = reader.m_dwgSourceFrameLedger;
                const auto frame = std::find_if(ledger.cbegin(), ledger.cend(),
                    [](const DRW_DwgFrameCoverageEntry& e) { return e.m_handle == insert; });
                if (missing) {
                    t.expect(!read && !reader.entitySweepContained() && sink.inserts.empty()
                        && reader.orphanedEntityRejections() == 0u
                        && found != diagnostics.cend()
                        && found->severity == DwgIntegritySeverity::Error
                        && found->hasLogicalHandle && found->logicalHandle == insert
                        && found->hasFileOffset && found->fileOffset == 0u
                        && found->hasExpected && found->expected == erased
                        && frame != ledger.cend() && frame->m_publicationCount == 0u
                        && frame->m_disposition == DRW_DwgFrameDisposition::Failed,
                        "erased INSERT fails with its target and source identified");
                } else {
                    t.expect(read && sink.inserts.size() == 1u
                        && sink.inserts.front().entity.name == "PLACED"
                        && sink.inserts.front().entity.blockRecH.ref == live
                        && found == diagnostics.cend() && frame != ledger.cend()
                        && frame->m_publicationCount == 1u
                        && frame->m_disposition == DRW_DwgFrameDisposition::Published,
                        "live INSERT publishes its resolved target once");
                }
            }
        }
    }
}

void testModelerInsertTargetResolution(TestContext& t) {
    constexpr std::uint32_t modelSpaceHandle = 0x700u;
    constexpr std::uint32_t insertHandle = 0xB00u;
    constexpr std::uint32_t resolvedTargetHandle = 0x710u;
    constexpr std::uint32_t missingTargetHandle = 0x7FFu;

    struct InsertWalkResult {
        bool walked;
        std::size_t callbacks;
        std::uint32_t targetHandle;
        std::string targetName;
    };
    const auto runWalk = [=](std::uint32_t targetHandle, bool registerTarget) {
        std::ofstream output;
        DRW_Header header;
        ModelerDispatchFrameWriter writer(&output, &header);
        const bool generated = writer.encodeInsert(insertHandle,
                                                   modelSpaceHandle,
                                                   targetHandle);
        if (!generated)
            return InsertWalkResult{false, 0u, DRW::NoHandle, std::string()};

        std::vector<std::uint8_t> sourceBytes = writer.buffer();
        dwgRW parent("");
        auto modelSpaceOwner = std::make_unique<DRW_Block_Record>();
        DRW_Block_Record* modelSpace = modelSpaceOwner.get();
        modelSpace->handle = modelSpaceHandle;
        modelSpace->name = "*Model_Space";
        DwgBlockOwnershipTestAccess::setEntityHandles(*modelSpace,
                                                     {insertHandle});
        ModelerDispatchReader reader(
            std::unique_ptr<dwgBuffer>(new dwgBuffer(
                sourceBytes.data(), sourceBytes.size())),
            &parent);
        reader.setFormatVersion(DRW::AC1027);
        reader.blockRecordmap.emplace(modelSpaceHandle, modelSpace);
        (void)modelSpaceOwner.release(); // reader owns block-record values.
        if (registerTarget) {
            auto targetOwner = std::make_unique<DRW_Block_Record>();
            targetOwner->handle = resolvedTargetHandle;
            targetOwner->name = "RESOLVED_TARGET";
            reader.blockRecordmap.emplace(resolvedTargetHandle,
                                           targetOwner.get());
            (void)targetOwner.release();
        }
        reader.ObjectMap.emplace(insertHandle,
                                 objHandle(7u, insertHandle, 0u));

        dwgBuffer objectStream(sourceBytes.data(), sourceBytes.size());
        ModelerDispatchSink sink;
        sink.activeWalkOwner = modelSpaceHandle;
        const bool walked = reader.walkBlockRecordEntities(
            modelSpace, &objectStream, sink, modelSpaceHandle,
            modelSpaceHandle);
        if (sink.inserts.empty())
            return InsertWalkResult{walked, 0u, DRW::NoHandle, std::string()};
        const DRW_Insert& insert = sink.inserts.front().entity;
        return InsertWalkResult{walked, sink.inserts.size(),
                                insert.blockRecH.ref, insert.name};
    };

    const InsertWalkResult resolved = runWalk(resolvedTargetHandle, true);
    const InsertWalkResult missing = runWalk(missingTargetHandle, false);
    t.expect(resolved.walked && resolved.callbacks == 1u
                 && resolved.targetHandle == resolvedTargetHandle
                 && resolved.targetName == "RESOLVED_TARGET",
             "INSERT target handle resolves to the matching registered block name");
    t.expect(missing.walked && missing.callbacks == 1u
                 && missing.targetHandle == missingTargetHandle
                 && missing.targetName.empty(),
             "unresolved INSERT target preserves its handle and leaves the name empty");
}

void testModelerAcDsBodyDispatch(TestContext& t) {
    constexpr std::uint32_t blockHandle = 0x720u;
    constexpr std::uint32_t solidHandle = 0xA20u;
    static constexpr std::uint8_t signature[] = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e'};
    // Marker-only association bytes, deliberately not a valid SAB body.
    std::vector<std::uint8_t> payload(std::begin(signature),
                                      std::end(signature));
    payload.insert(payload.end(), {0xA5u, 0x5Au});

    std::ofstream output;
    DRW_Header header;
    ModelerDispatchFrameWriter writer(&output, &header);
    const bool generated = writer.encodeAcDsSolid(solidHandle, blockHandle);
    t.expect(generated,
             "in-memory AC1027 nonempty modeler shell and AcDs payload are generated");
    if (!generated)
        return;

    const std::vector<std::uint8_t> rawSection = makeInlineAcDsSection(
        {{solidHandle, payload}});
    t.expect(!rawSection.empty(),
             "source-authored one-record AcDs section is generated in memory");
    if (rawSection.empty())
        return;

    std::vector<std::uint8_t> sourceBytes = writer.buffer();
    dwgRW parent("");
    auto blockOwner = std::make_unique<DRW_Block_Record>();
    DRW_Block_Record* block = blockOwner.get();
    block->handle = blockHandle;
    block->name = "ACDS_SOLID_TEST";
    DwgBlockOwnershipTestAccess::setEntityHandles(*block, {solidHandle});
    ModelerDispatchReader reader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(
            sourceBytes.data(), sourceBytes.size())),
        &parent);
    reader.setFormatVersion(DRW::AC1027);
    reader.blockRecordmap.emplace(blockHandle, block);
    (void)blockOwner.release(); // reader owns block-record values.
    reader.ObjectMap.emplace(solidHandle, objHandle(38u, solidHandle, 0u));
    reader.setPrototypeSectionData(rawSection);
    const bool captured = reader.captureDataStorageSection();
    t.expect(captured && reader.rawDataStorageSections() == 1u
                 && reader.parsedDataStorageRecords() == 1u
                 && reader.rawDataStorageSectionEquals(rawSection),
             "generated AcDs bytes pass through raw page capture and typed indexing");
    if (!captured)
        return;

    dwgBuffer objectStream(sourceBytes.data(), sourceBytes.size());
    ModelerDispatchSink sink;
    sink.activeWalkOwner = blockHandle;
    const bool walked = reader.walkBlockRecordEntities(
        block, &objectStream, sink, blockHandle, blockHandle);
    reader.finalizeDataStorage();

    bool carrierMatches = walked && sink.modeler.size() == 1u;
    if (carrierMatches) {
        const ModelerDispatchSink::OwnedSolid& solid = sink.modeler.front();
        carrierMatches = solid.walkOwner == blockHandle
            && solid.entity.handle == solidHandle
            && solid.entity.parentHandle == blockHandle
            && solid.entity.eType == DRW::E3DSOLID
            && solid.entity.hasDataStorageBinaryData()
            && solid.entity.m_hasModelerData
            && !solid.entity.m_isEmpty
            && solid.entity.m_modelerVersion == 2u
            && solid.entity.hasDataStorageRecord
            && solid.entity.dataStorageHandle == solidHandle
            && solid.entity.dataStorageHandleKey == "A20"
            && solid.entity.dataStorageData == payload
            && solid.entity.m_dwgAcisPayload.empty()
            && !solid.entity.m_rawBytes.empty()
            && sink.rawEntityCallbacks.size() == 1u
            && sink.rawEntityCallbacks.front().m_rawBytes ==
                   solid.entity.m_rawBytes;
    }
    t.expect(carrierMatches,
             "3DSOLID callback retains owner, full frame, and exact linked AcDs bytes separately");
    t.expect(reader.dataStorageLinkFailures() == 0u
                 && reader.dataStorageOrphans() == 0u,
             "dispatched solid consumes exactly one generated AcDs record");
}

void testModelerAcDsRegionDispatch(TestContext& t) {
    constexpr std::uint32_t blockHandle = 0x730u;
    constexpr std::uint32_t regionHandle = 0xA30u;
    static constexpr std::uint8_t signature[] = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e'};
    // Marker-only association bytes, deliberately not a valid SAB body.
    std::vector<std::uint8_t> payload(std::begin(signature),
                                      std::end(signature));
    payload.insert(payload.end(), {0x31u, 0x73u});

    std::ofstream output;
    DRW_Header header;
    ModelerDispatchFrameWriter writer(&output, &header);
    const bool generated = writer.encodeAcDsRegion(regionHandle, blockHandle);
    t.expect(generated,
             "in-memory AC1027 REGION shell and AcDs record are generated");
    if (!generated)
        return;
    const std::vector<std::uint8_t> rawSection = makeInlineAcDsSection(
        {{regionHandle, payload}});
    t.expect(!rawSection.empty(),
             "source-authored REGION AcDs section is generated in memory");
    if (rawSection.empty())
        return;

    std::vector<std::uint8_t> sourceBytes = writer.buffer();
    dwgRW parent("");
    auto blockOwner = std::make_unique<DRW_Block_Record>();
    DRW_Block_Record* block = blockOwner.get();
    block->handle = blockHandle;
    block->name = "ACDS_REGION_TEST";
    DwgBlockOwnershipTestAccess::setEntityHandles(*block, {regionHandle});
    ModelerDispatchReader reader(
        std::unique_ptr<dwgBuffer>(new dwgBuffer(
            sourceBytes.data(), sourceBytes.size())),
        &parent);
    reader.setFormatVersion(DRW::AC1027);
    reader.blockRecordmap.emplace(blockHandle, block);
    (void)blockOwner.release(); // reader owns block-record values.
    reader.ObjectMap.emplace(regionHandle, objHandle(37u, regionHandle, 0u));
    reader.setPrototypeSectionData(rawSection);
    const bool captured = reader.captureDataStorageSection();
    t.expect(captured && reader.rawDataStorageSections() == 1u
                 && reader.parsedDataStorageRecords() == 1u
                 && reader.rawDataStorageSectionEquals(rawSection),
             "REGION AcDs bytes pass through raw page capture and typed indexing");
    if (!captured)
        return;

    dwgBuffer objectStream(sourceBytes.data(), sourceBytes.size());
    ModelerDispatchSink sink;
    sink.activeWalkOwner = blockHandle;
    const bool walked = reader.walkBlockRecordEntities(
        block, &objectStream, sink, blockHandle, blockHandle);
    reader.finalizeDataStorage();

    bool carrierMatches = walked && sink.modeler.size() == 1u;
    if (carrierMatches) {
        const ModelerDispatchSink::OwnedSolid& region = sink.modeler.front();
        carrierMatches = region.walkOwner == blockHandle
            && region.entity.handle == regionHandle
            && region.entity.parentHandle == blockHandle
            && region.entity.eType == DRW::REGION
            && region.entity.hasDataStorageBinaryData()
            && region.entity.m_hasModelerData
            && !region.entity.m_isEmpty
            && region.entity.m_modelerVersion == 2u
            && region.entity.hasDataStorageRecord
            && region.entity.dataStorageHandle == regionHandle
            && region.entity.dataStorageHandleKey == "A30"
            && region.entity.dataStorageData == payload
            && region.entity.m_dwgAcisPayload.empty()
            && !region.entity.m_rawBytes.empty()
            && sink.rawEntityCallbacks.size() == 1u
            && sink.rawEntityCallbacks.front().m_rawBytes ==
                   region.entity.m_rawBytes;
    }
    t.expect(carrierMatches,
             "REGION callback retains owner, full frame, and exact linked AcDs bytes separately");
    t.expect(reader.dataStorageLinkFailures() == 0u
                 && reader.dataStorageOrphans() == 0u,
             "dispatched REGION consumes exactly one generated AcDs record");
}
}
