#line 20428 "tests/dwg_reader_matrix_tests.cpp"
namespace {
void testAc1018TableObjectsRetainOnlyValidatedRawFrames(TestContext& t) {
    constexpr std::uint16_t tableContentClass = 700u;
    constexpr std::uint16_t tableGeometryClass = 701u;
    static constexpr std::uint32_t tableContentHandle = 0xA100u;
    static constexpr std::uint32_t tableGeometryHandle = 0xA101u;
    GeneratedAc1018OpaqueTableObject tableContent, tableGeometry;
    const bool framesBuilt = makeGeneratedAc1018OpaqueTableObject(
            tableContentClass, tableContentHandle, tableContent)
        && makeGeneratedAc1018OpaqueTableObject(
            tableGeometryClass, tableGeometryHandle, tableGeometry);
    t.expect(framesBuilt,
             "AC1018 out-of-version TABLECONTENT/TABLEGEOMETRY frames are generated in memory");
    if (!framesBuilt)
        return;

    std::vector<std::uint8_t> bytes = tableContent.frame;
    const auto tableGeometryOffset = static_cast<std::uint32_t>(bytes.size());
    bytes.insert(bytes.end(), tableGeometry.frame.begin(),
                 tableGeometry.frame.end());
    PersistentManagerDispatchReader reader(bytes, DRW::AC1018, 601u);
    reader.addClass(tableContentClass, "TABLECONTENT", "AcDbTableContent");
    reader.addClass(tableGeometryClass, "TABLEGEOMETRY", "AcDbTableGeometry");
    PersistentManagerDispatchSink sink;
    const bool read = reader.readObjects(
        bytes, tableContentHandle, tableGeometryOffset,
        tableGeometryHandle, sink);
    const auto rawContent = std::find_if(
        sink.raw.begin(), sink.raw.end(),
        [](const DRW_UnsupportedObject& item) {
            return item.m_handle == tableContentHandle;
        });
    const auto rawGeometry = std::find_if(
        sink.raw.begin(), sink.raw.end(),
        [](const DRW_UnsupportedObject& item) {
            return item.m_handle == tableGeometryHandle;
        });
    const auto contentPublication = std::find_if(
        sink.publications.begin(), sink.publications.end(),
        [](const DRW_DwgFramePublication& item) {
            return item.m_handle == tableContentHandle;
        });
    const auto geometryPublication = std::find_if(
        sink.publications.begin(), sink.publications.end(),
        [](const DRW_DwgFramePublication& item) {
            return item.m_handle == tableGeometryHandle;
        });
    const bool rawOnly = read && reader.objectFailures() == 0u
        && sink.tableContent.empty() && sink.tableGeometry.empty()
        && sink.raw.size() == 2u && sink.publications.size() == 2u
        && rawContent != sink.raw.end()
        && rawContent->m_rawBytes == tableContent.payload
        && rawContent->m_version == DRW::AC1018
        && rawContent->m_recordName == "TABLECONTENT"
        && rawContent->m_className == "AcDbTableContent"
        && !rawContent->m_typedPayloadValidated
        && rawGeometry != sink.raw.end()
        && rawGeometry->m_rawBytes == tableGeometry.payload
        && rawGeometry->m_version == DRW::AC1018
        && rawGeometry->m_recordName == "TABLEGEOMETRY"
        && rawGeometry->m_className == "AcDbTableGeometry"
        && !rawGeometry->m_typedPayloadValidated
        && contentPublication != sink.publications.end()
        && contentPublication->m_carrier
            == DRW_DwgFramePublication::Carrier::Raw
        && geometryPublication != sink.publications.end()
        && geometryPublication->m_carrier
            == DRW_DwgFramePublication::Carrier::Raw;
    t.expect(rawOnly,
             "AC1018 TABLECONTENT/TABLEGEOMETRY bodies remain opaque while validated frames and following-object recovery publish raw-only");
    if (!rawOnly) {
        std::cerr << "AC1018 table raw-only read=" << read
                  << " failures=" << reader.objectFailures()
                  << " typedContent=" << sink.tableContent.size()
                  << " typedGeometry=" << sink.tableGeometry.size()
                  << " raw=" << sink.raw.size()
                  << " publications=" << sink.publications.size() << '\n';
    }
}

void testAc1018DataTableRetainsOnlyValidatedRawFrames(TestContext& t) {
    constexpr std::uint16_t dataTableClass = 702u;
    constexpr std::uint32_t sourceHandle = 0xA102u;
    constexpr std::uint32_t nextHandle = 0xA103u;
    constexpr std::uint32_t malformedHandle = 0xA104u;
    constexpr std::uint32_t recoveryHandle = 0xA105u;
    GeneratedAc1018OpaqueTableObject source, next;
    const bool framesBuilt = makeGeneratedAc1018OpaqueTableObject(
            dataTableClass, sourceHandle, source)
        && makeGeneratedAc1018OpaqueTableObject(
            dataTableClass, nextHandle, next);
    t.expect(framesBuilt,
             "AC1018 DATATABLE body-failure frames are generated in memory");
    if (!framesBuilt)
        return;

    const auto nextOffset = static_cast<std::uint32_t>(source.frame.size());
    std::vector<std::uint8_t> bytes = source.frame;
    bytes.insert(bytes.end(), next.frame.begin(), next.frame.end());
    PersistentManagerDispatchReader reader(bytes, DRW::AC1018, 601u);
    reader.addClass(dataTableClass, "DATATABLE", "AcDbDataTable");
    PersistentManagerDispatchSink sink;
    const bool read = reader.readObjects(bytes, sourceHandle, nextOffset,
                                         nextHandle, sink);
    const auto rawSource = std::find_if(
        sink.raw.begin(), sink.raw.end(),
        [sourceHandle](const DRW_UnsupportedObject& item) {
            return item.m_handle == sourceHandle;
        });
    const auto rawNext = std::find_if(
        sink.raw.begin(), sink.raw.end(),
        [nextHandle](const DRW_UnsupportedObject& item) {
            return item.m_handle == nextHandle;
        });
    const auto sourcePublication = std::find_if(
        sink.publications.begin(), sink.publications.end(),
        [sourceHandle](const DRW_DwgFramePublication& item) {
            return item.m_handle == sourceHandle;
        });
    const auto nextPublication = std::find_if(
        sink.publications.begin(), sink.publications.end(),
        [nextHandle](const DRW_DwgFramePublication& item) {
            return item.m_handle == nextHandle;
        });
    const bool rawOnly = read && reader.objectFailures() == 0u
        && sink.dataTables.empty() && sink.raw.size() == 2u
        && sink.publications.size() == 2u
        && rawSource != sink.raw.end()
        && rawSource->m_rawBytes == source.payload
        && rawSource->m_version == DRW::AC1018
        && rawSource->m_recordName == "DATATABLE"
        && rawSource->m_className == "AcDbDataTable"
        && !rawSource->m_typedPayloadValidated
        && rawNext != sink.raw.end()
        && rawNext->m_rawBytes == next.payload
        && rawNext->m_version == DRW::AC1018
        && rawNext->m_recordName == "DATATABLE"
        && rawNext->m_className == "AcDbDataTable"
        && !rawNext->m_typedPayloadValidated
        && sourcePublication != sink.publications.end()
        && sourcePublication->m_carrier
            == DRW_DwgFramePublication::Carrier::Raw
        && nextPublication != sink.publications.end()
        && nextPublication->m_carrier
            == DRW_DwgFramePublication::Carrier::Raw;
    t.expect(rawOnly,
             "AC1018 DATATABLE variable bodies remain opaque while validated frames and following-object recovery publish raw-only");
    if (!rawOnly) {
        std::cerr << "AC1018 DATATABLE raw-only read=" << read
                  << " failures=" << reader.objectFailures()
                  << " typed=" << sink.dataTables.size()
                  << " raw=" << sink.raw.size()
                  << " publications=" << sink.publications.size() << '\n';
    }

    GeneratedAc1018OpaqueTableObject malformed, recovery;
    const bool failureFramesBuilt = makeGeneratedAc1018OpaqueTableObject(
            dataTableClass, malformedHandle, malformed, true)
        && makeGeneratedAc1018OpaqueTableObject(
            dataTableClass, recoveryHandle, recovery);
    t.expect(failureFramesBuilt,
             "AC1018 DATATABLE malformed-shell and recovery frames are generated in memory");
    if (!failureFramesBuilt)
        return;

    const auto recoveryOffset = static_cast<std::uint32_t>(
        malformed.frame.size());
    std::vector<std::uint8_t> failureBytes = malformed.frame;
    failureBytes.insert(failureBytes.end(), recovery.frame.begin(),
                        recovery.frame.end());
    PersistentManagerDispatchReader failureReader(
        failureBytes, DRW::AC1018, 601u);
    failureReader.addClass(dataTableClass, "DATATABLE", "AcDbDataTable");
    PersistentManagerDispatchSink failureSink;
    const bool failureRead = failureReader.readObjects(
        failureBytes, malformedHandle, recoveryOffset, recoveryHandle,
        failureSink);
    const auto rawMalformed = std::find_if(
        failureSink.raw.begin(), failureSink.raw.end(),
        [malformedHandle](const DRW_UnsupportedObject& item) {
            return item.m_handle == malformedHandle;
        });
    const auto rawRecovery = std::find_if(
        failureSink.raw.begin(), failureSink.raw.end(),
        [recoveryHandle](const DRW_UnsupportedObject& item) {
            return item.m_handle == recoveryHandle;
        });
    const bool malformedShellRejected = failureReader.objectFailures() == 1u
        && failureSink.dataTables.empty()
        && failureSink.raw.size() == 1u
        && rawMalformed == failureSink.raw.end()
        && rawRecovery != failureSink.raw.end()
        && rawRecovery->m_rawBytes == recovery.payload
        && !rawRecovery->m_typedPayloadValidated;
    t.expect(malformedShellRejected,
             "AC1018 DATATABLE with a truncated common shell stays a parse failure while the following independently validated frame recovers raw-only");
    if (!malformedShellRejected) {
        std::cerr << "AC1018 DATATABLE malformed-shell read=" << failureRead
                  << " failures=" << failureReader.objectFailures()
                  << " typed=" << failureSink.dataTables.size()
                  << " raw=" << failureSink.raw.size()
                  << " publications=" << failureSink.publications.size()
                  << '\n';
    }

    GeneratedAc1018OpaqueTableObject corrected;
    const bool correctedBuilt = makeGeneratedAc1018OpaqueTableObject(
        dataTableClass, malformedHandle, corrected);
    t.expect(correctedBuilt,
             "corrected AC1018 DATATABLE retry frame is generated in memory");
    if (!correctedBuilt)
        return;
    std::vector<std::uint8_t> retryBytes = corrected.frame;
    const auto retryRecoveryOffset = static_cast<std::uint32_t>(
        retryBytes.size());
    retryBytes.insert(retryBytes.end(), recovery.frame.begin(),
                      recovery.frame.end());
    PersistentManagerDispatchReader retryReader(
        retryBytes, DRW::AC1018, 601u);
    retryReader.addClass(dataTableClass, "DATATABLE", "AcDbDataTable");
    PersistentManagerDispatchSink retrySink;
    const bool retried = retryReader.readObjects(
        retryBytes, malformedHandle, retryRecoveryOffset, recoveryHandle,
        retrySink);
    const auto rawCorrected = std::find_if(
        retrySink.raw.begin(), retrySink.raw.end(),
        [malformedHandle](const DRW_UnsupportedObject& item) {
            return item.m_handle == malformedHandle;
        });
    const auto rawRetryRecovery = std::find_if(
        retrySink.raw.begin(), retrySink.raw.end(),
        [recoveryHandle](const DRW_UnsupportedObject& item) {
            return item.m_handle == recoveryHandle;
        });
    t.expect(retried && retryReader.objectFailures() == 0u
                 && retrySink.dataTables.empty()
                 && retrySink.raw.size() == 2u
                 && rawCorrected != retrySink.raw.end()
                 && rawCorrected->m_rawBytes == corrected.payload
                 && rawRetryRecovery != retrySink.raw.end()
                 && rawRetryRecovery->m_rawBytes == recovery.payload,
             "corrected AC1018 DATATABLE input retries through the validated raw-only path and preserves following-frame recovery");
}

int runPersistentManagerSourcePrefix(const std::string& path) {
    PersistentManagerDispatchSink sink(true);
    const bool read = sink.fileImport(path, &sink.data, false);
    const auto typed = std::find_if(sink.typed.begin(), sink.typed.end(),
        [](const DRW_AssociativeObject& object) { return object.handle == 0xD63u; });
    const auto raw = std::find_if(sink.raw.begin(), sink.raw.end(),
        [](const DRW_UnsupportedObject& object) { return object.m_handle == 0xD63u; });
    const auto publication = std::find_if(sink.publications.begin(), sink.publications.end(),
        [](const DRW_DwgFramePublication& value) { return value.m_handle == 0xD63u; });
    const auto& outcome = sink.data.dwgReadOutcome;
    const bool matches = read && outcome.attempted && outcome.operationSucceeded
        && outcome.sourceVersion == DRW::AC1021
        && outcome.observations.entityParseFailures == 0u
        && outcome.observations.objectParseFailures == 0u
        && typed != sink.typed.end() && raw != sink.raw.end()
        && publication != sink.publications.end()
        && typed->m_classVersion == 2u && typed->m_persistentUnknown0 == 0u
        && typed->m_persistentUnknown2 == 2u
        && typed->m_persistentAssocStepCount == 4u
        && typed->m_persistentAssocSubentityCount == 0u
        && typed->m_persistentSteps == std::vector<std::uint32_t>{3u, 4u}
        && typed->parentHandle == 0xCu
        && typed->reactorHandles == std::vector<std::uint32_t>{0xCu}
        && typed->m_prefixStatuses.size() == 1u
        && typed->m_prefixStatuses[0].m_status
             == DRW_AssociativePrefixStatus::ParseStatus::Partial
        && typed->m_prefixStatuses[0].m_decodedCountValue == -1
        && !raw->m_typedPayloadValidated && !raw->m_rawBytes.empty()
        && raw->m_recordName == "ACDBPERSSUBENTMANAGER"
        && publication->m_carrier == DRW_DwgFramePublication::Carrier::Raw;
    if (!matches) {
        std::cerr << "Pinned AC1021 persistent-manager prefix disposition mismatch\n";
        dx_iface::reportDwgReadOutcome(std::cerr, outcome);
        return 1;
    }
    std::cout << "Pinned AC1021 D63: partial eight-scalar prefix + exact raw carrier; "
                 "missing final count not inferred: PASS\n";
    dx_iface::reportDwgReadOutcome(std::cout, outcome);
    return 0;
}

class NodSink : public dx_iface {
public:
    NodSink() { cData = &data; currentBlock = data.mBlock; }
    void addDictionary(const DRW_Dictionary& object) override {
        ++dictionaries;
        dx_iface::addDictionary(object);
    }
    void addNamedObjectDictionary(const DRW_Dictionary& object) override {
        ++roots;
        dx_iface::addNamedObjectDictionary(object);
    }
    void addXRecord(const DRW_XRecord& object) override {
        ++records;
        dx_iface::addXRecord(object);
    }
    dx_data data;
    std::size_t roots{0}, dictionaries{0}, records{0};
};

class NodCommonProbe final : public DRW_Dictionary {
public:
    bool readCommon(dwgBuffer* body, dwgBuffer* strings, std::uint32_t handleBits) {
        return DRW_TableEntry::parseDwg(DRW::AC1032, body, strings, handleBits);
    }
};

bool malformNodCount(TestContext& t, std::vector<std::uint8_t>& bytes,
                     std::uint32_t offset) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1032, false);
    dwgBuffer input(bytes.data(), bytes.size(), &codec);
    DwgObjectFrame frame;
    if (!frame.readAt(input, DRW::AC1032, offset)) return false;
    dwgBuffer body(frame.body().data(), frame.body().size(), &codec);
    dwgBuffer strings = body;
    NodCommonProbe common;
    if (!common.readCommon(&body, &strings, frame.bodyBitSize())) return false;
    const auto countBit = body.getPosition() * 8u + body.getBitPos();
    if (body.getBitLong() != 2) return false;
    (void)input.setPosition(offset);
    (void)input.getModularShort();
    (void)input.getUModularChar();
    const auto bodyOffset = input.getPosition();
    const auto bit = bodyOffset * 8u + countBit + 1u;
    // BL2's01 prefix becomes00 (a raw32-bit count) inside the same frame.
    // Body bounds/CRC stay valid, but the declared dictionary body does not.
    bytes[bit / 8u] &= static_cast<std::uint8_t>(~(0x80u >> (bit & 7u)));
    const auto crcOffset = bodyOffset + frame.body().size();
    const auto crc = headerTestCrc(bytes, offset, crcOffset);
    bytes[crcOffset] = static_cast<std::uint8_t>(crc);
    bytes[crcOffset + 1u] = static_cast<std::uint8_t>(crc >> 8u);
    dwgBuffer verify(bytes.data(), bytes.size(), &codec);
    t.expect(frame.readAt(verify, DRW::AC1032, offset),
             "malformed NOD count is still an exact CRC-valid bounded object frame");
    return true;
}

void testDwgNodReference(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-nod-" + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(directory)) {
        t.expect(false, "NOD test owns a fresh scratch directory");
        return;
    }
    struct Cleanup {
        std::filesystem::path directory;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(directory, error); }
    } cleanup{directory};
    DRW_Header fresh;
    t.expect(!fresh.dwgNamedObjectDictionaryReference(), "fresh HEADER has no DWG root provenance");
    for (const auto& row : {
            std::pair<std::uint8_t, std::uint64_t>{DRW::DwgHardOwnership, 0xA000u},
            {DRW::DwgSoftOwnership, 0u}, {DRW::DwgHardPointer, 0xA000u},
            {6u, 0u}, {DRW::DwgHardOwnership, 0x10000A000ULL}}) {
        auto bytes = headerWithNodReference(t, row.first, row.second);
        if (bytes.empty()) continue;
        HeaderSectionReader reader(bytes, 0u, DRW::AC1032, 6u);
        DRW_Header parsed;
        const bool accepted = reader.readDwgHeader(parsed);
        const auto reference = parsed.dwgNamedObjectDictionaryReference();
        t.expect(accepted && reference && reference->code == row.first
                     && reference->ref64 == row.second
                     && reference->ref == static_cast<std::uint32_t>(row.second),
                 "HEADER retains complete role/null/wide NOD H without truncation or guessing");
        if (!reference) continue;
        const bool usable = row.first == DRW::DwgSoftOwnership
            || (row.first == DRW::DwgHardOwnership && row.second <= 0xFFFFFFFFu);
        t.expect(DRW_Header::isUsableDwgNamedObjectDictionaryReference(*reference) == usable
                     && reader.diagnostics().size() == (usable ? 0u : 1u),
                 "invalid NOD role/width is observable while ordinary HEADER reading stays tolerant");
        if (!usable && !reader.diagnostics().empty())
            t.expect(reader.diagnostics().back().kind
                         == DwgIntegrityCheckKind::NamedObjectDictionaryReference
                         && reader.diagnostics().back().severity == DwgIntegritySeverity::Warning
                         && !reader.diagnostics().back().hasFileOffset
                         && reader.diagnostics().back().hasObserved
                         && reader.diagnostics().back().observed
                              == (row.second > 0xFFFFFFFFu ? row.second : row.first),
                     "NOD warning uses its appended optional diagnostic category");
        if (!usable) {
            dx_data incomplete;
            incomplete.headerC = parsed;
            dx_iface converter;
            const auto destination = directory / "bad-reference.dxf";
            { std::ofstream existing(destination); existing << "NOD_SENTINEL"; }
            t.expect(!converter.fileExport(destination.string(), DRW::AC1032, false,
                                           &incomplete, false, true),
                     "strict converter refuses invalid/wide NOD source before output publication");
            std::ifstream unchanged(destination);
            const std::string content((std::istreambuf_iterator<char>(unchanged)),
                                       std::istreambuf_iterator<char>());
            t.expect(content == "NOD_SENTINEL", "invalid NOD reference preserves destination");
        }
        bytes.back() ^= 1u;
        t.expect(!reader.readDwgHeader(parsed) && !parsed.dwgNamedObjectDictionaryReference(),
                 "failed HEADER reuse clears prior NOD provenance");
        bytes.back() ^= 1u;
        t.expect(reader.readDwgHeader(parsed) && parsed.dwgNamedObjectDictionaryReference(),
                 "corrected same-reader HEADER restores NOD provenance");
        HeaderBodyProbe direct;
        static_cast<DRW_Header&>(direct) = parsed;
        t.expect(!direct.parseDwg(DRW::AC1032, nullptr, nullptr)
                     && !direct.dwgNamedObjectDictionaryReference(),
                 "null direct HEADER parse cannot retain an old NOD reference");
    }

    auto headerBytes = headerWithNodReference(t, DRW::DwgHardOwnership, 0xA000u);
    if (headerBytes.empty()) return;
    HeaderSectionReader headerReader(headerBytes, 0u, DRW::AC1032, 6u);
    DRW_Header header;
    t.expect(headerReader.readDwgHeader(header), "object-root controls have a decoded source HEADER");
    for (const std::string variant : {"valid", "missing", "wrong-type", "wrong-owner", "malformed"}) {
#ifdef _WIN32
        std::cerr << "DWG matrix: NOD variant " << variant << '\n';
#endif
        NodObjectWriter writer(nullptr, &fresh);
        DRW_Dictionary child;
        child.handle = 0x100u;
        child.parentHandle = 0xA000u;
        t.expect(writer.writeDictionary(child), "lower-handle dictionary emits before the root");
        if (variant != "missing") {
            if (variant == "wrong-type") {
                DRW_XRecord wrong;
                wrong.handle = 0xA000u;
                t.expect(writer.writeXRecord(wrong), "wrong root type stays a valid object record");
            } else {
                DRW_Dictionary root;
                root.handle = 0xA000u;
                root.parentHandle = variant == "wrong-owner" ? 0xA100u : 0u;
                root.hardOwner = 1;
                root.m_entries = {{"LOCAL_CHILD", 0x100u}, {"LOCAL_RECORD", 0xA001u}};
                t.expect(writer.writeDictionary(root), "root dictionary emits complete counted entries");
            }
        }
        DRW_XRecord suffix;
        suffix.handle = 0xA001u;
        suffix.parentHandle = 0xA000u;
        suffix.m_values.emplace_back(1, UTF8STRING("NOD_SUFFIX"));
        t.expect(writer.writeXRecord(suffix), "following XRECORD is an independent suffix control");
        auto bytes = writer.buffer();
        const auto original = bytes;
        if (variant == "malformed") {
            const auto frame = std::find_if(writer.objects().begin(), writer.objects().end(),
                [](const auto& object) { return object.first == 0xA000u; });
            const bool changed = frame != writer.objects().end()
                && malformNodCount(t, bytes, frame->second);
            t.expect(changed, "NOD negative mutates only its declared body count");
            if (!changed) continue;
        }
        NodObjectReader reader(bytes);
        reader.adoptHeader(header);
        NodSink sink;
        sink.data.headerC = header;
        const bool valid = variant == "valid";
        t.expect(reader.readObjects(bytes, writer.objects(), sink)
                     && sink.roots == (valid ? 1u : 0u)
                     && sink.records == (variant == "wrong-type" ? 2u : 1u)
                     && sink.dictionaries == (variant == "wrong-owner" ? 2u : 1u),
                 "NOD selection is typed/complete/owner-checked without dropping suffixes: " + variant);
        t.expect(reader.diagnostics().size() == (valid ? 0u : 1u),
                 "missing or inconsistent NOD remains a bounded warning: " + variant);
        if (valid) {
            for (const auto& absent : {
                    std::pair<std::uint8_t, std::uint64_t>{DRW::DwgSoftOwnership, 0u},
                    {DRW::DwgHardPointer, 0xA000u},
                    {DRW::DwgHardOwnership, 0x10000A000ULL}, {6u, 0u}}) {
                auto noRootBytes = headerWithNodReference(t, absent.first, absent.second);
                if (noRootBytes.empty()) continue;
                HeaderSectionReader noRootReader(noRootBytes, 0u, DRW::AC1032, 6u);
                DRW_Header noRootHeader;
                t.expect(noRootReader.readDwgHeader(noRootHeader),
                         "NOD selector negative has a complete source HEADER");
                reader.adoptHeader(noRootHeader);
                NodSink unrelated;
                t.expect(reader.readObjects(bytes, writer.objects(), unrelated)
                             && unrelated.roots == 0u && unrelated.dictionaries == 2u
                             && unrelated.records == 1u,
                         "null/wrong-role/wide reference never aliases the matching low32 dictionary");
            }
            reader.adoptHeader(fresh);
            NodSink noSource;
            t.expect(reader.readObjects(bytes, writer.objects(), noSource)
                         && noSource.roots == 0u && noSource.dictionaries == 2u,
                     "absent source reference never promotes an ownerless dictionary");
            class LegacyDefault final : public NodSink {
            public:
                void addNamedObjectDictionary(const DRW_Dictionary& object) override {
                    DRW_Interface::addNamedObjectDictionary(object);
                }
            } legacy;
            reader.adoptHeader(header);
            t.expect(reader.readObjects(bytes, writer.objects(), legacy)
                         && legacy.roots == 0u && legacy.dictionaries == 2u,
                     "existing optional root default calls historical addDictionary exactly once");
        } else {
            if (variant == "malformed") {
                bytes = original;
                reader.adoptHeader(header);
                NodSink retry;
                t.expect(reader.readObjects(bytes, writer.objects(), retry)
                             && retry.roots == 1u && retry.records == 1u,
                         "corrected dictionary body succeeds on the same reader");
            }
            dx_iface converter;
            const auto destination = directory / (variant + ".dxf");
            t.expect(!converter.fileExport(destination.string(), DRW::AC1032, false,
                                           &sink.data, false, true)
                         && !std::filesystem::exists(destination),
                     "missing/wrong NOD cannot publish an absent destination");
            { std::ofstream existing(destination); existing << "NOD_SENTINEL"; }
            t.expect(!converter.fileExport(destination.string(), DRW::AC1032, true,
                                           &sink.data, false, true),
                     "missing/wrong NOD refuses binary publication too");
            std::ifstream unchanged(destination);
            const std::string content((std::istreambuf_iterator<char>(unchanged)),
                                       std::istreambuf_iterator<char>());
            t.expect(content == "NOD_SENTINEL", "root refusal preserves an existing destination");
            unchanged.close();
            sink.data.dictionaries.erase(std::remove_if(sink.data.dictionaries.begin(),
                sink.data.dictionaries.end(), [](const DRW_Dictionary& object) {
                    return object.handle == 0xA000u;
                }), sink.data.dictionaries.end());
            sink.data.xRecords.erase(std::remove_if(sink.data.xRecords.begin(),
                sink.data.xRecords.end(), [](const DRW_XRecord& object) {
                    return object.handle == 0xA000u;
                }), sink.data.xRecords.end());
            auto& corrected = sink.data.namedObjectDictionary;
            corrected.handle = 0xA000u;
            corrected.parentHandle = 0u;
            corrected.hardOwner = 1;
            corrected.m_entries = {{"LOCAL_CHILD", 0x100u}, {"LOCAL_RECORD", 0xA001u}};
            sink.data.hasNamedObjectDictionary = true;
            for (const bool binary : {false, true}) {
#ifdef _WIN32
                std::cerr << "DWG matrix: NOD corrected retry binary=" << binary << '\n';
#endif
                t.expect(converter.fileExport(destination.string(), DRW::AC1032, binary,
                                              &sink.data, false, true),
                         "explicit corrected root permits same-model/converter retry");
                dx_data reopened;
                dx_iface input;
                t.expect(input.fileImport(destination.string(), &reopened, false)
                             && reopened.hasNamedObjectDictionary
                             && !reopened.headerC.dwgNamedObjectDictionaryReference()
                             && reopened.xRecords.size() == 1u
                             && sink.data.headerC.dwgNamedObjectDictionaryReference()->ref64 == 0xA000u
                             && sink.data.namedObjectDictionary.handle == 0xA000u,
                         "corrected ASCII/binary DXF preserves root/suffix and source identities");
            }
        }
    }
}

void checkHeaderVersionProfile(TestContext& t,
                               std::vector<std::uint8_t> bytes,
                               DRW::Version version, std::uint8_t maintenance,
                               bool highSizePresent, const std::string& label,
                               bool expectExcludedHighSize = false) {
    dwgBuffer view(bytes.data(), bytes.size());
    const bool positioned = view.setPosition(16u);
    const auto envelope = positioned
        ? inspectDwgHeaderEnvelope(view, version, maintenance)
        : DwgHeaderEnvelope{};
    t.expect(envelope.error == DwgHeaderEnvelopeError::None
                 && envelope.hasHighSizeWord == highSizePresent
                 && (!highSizePresent || envelope.highSizeWord == 0u)
                 && envelope.payloadEnd + 18u == bytes.size(),
             "versioned logical HEADER boundary/profile: " + label);

    HeaderSectionReader reader(bytes, 0u, version, maintenance);
    DRW_Header parsed;
    parsed.addInt("stale", 99, 70);
    const bool read = reader.readDwgHeader(parsed);
    const bool compatibility = expectExcludedHighSize
        && reader.diagnostics().size() == 1u
        && reader.diagnostics()[0].kind
            == DwgIntegrityCheckKind::HeaderSectionCompatibility
        && reader.diagnostics()[0].severity == DwgIntegritySeverity::Warning;
    t.expect(read && parsed.vars.count("LUNITS") == 1u
                 && (expectExcludedHighSize ? compatibility
                                            : reader.diagnostics().empty()),
             "versioned HEADER variables and CRC are accepted: " + label);

    auto trailing = bytes;
    trailing.push_back(0u);
    HeaderSectionReader trailingReader(trailing, 0u, version, maintenance);
    DRW_Header trailingHeader;
    if (expectExcludedHighSize) {
        t.expect(trailingReader.readDwgHeader(trailingHeader)
                     && trailingHeader.vars.count("LUNITS") == 1u
                     && trailingReader.diagnostics().size() == 2u
                     && trailingReader.diagnostics()[0].kind
                            == DwgIntegrityCheckKind::HeaderSectionCompatibility
                     && trailingReader.diagnostics()[1].kind
                            == DwgIntegrityCheckKind::HeaderSectionUnclaimedData
                     && trailingReader.diagnostics()[1].observed == trailing.size(),
                 "excluded-high-size profile diagnoses trailing bytes: " + label);
    } else {
        trailingHeader.addInt("stale", 99, 70);
        t.expect(!trailingReader.readDwgHeader(trailingHeader)
                     && trailingHeader.vars.empty()
                     && trailingReader.diagnostics().size() == 1u
                     && trailingReader.diagnostics()[0].kind
                            == DwgIntegrityCheckKind::HeaderSectionBounds,
                 "canonical HEADER profile cannot claim trailing bytes: " + label);
    }

    auto crcMutation = bytes;
    const auto crcOffset = static_cast<std::size_t>(envelope.payloadEnd);
    crcMutation[crcOffset] ^= 1u;
    HeaderSectionReader crcReader(crcMutation, 0u, version, maintenance);
    DRW_Header crcHeader;
    const bool crcRead = crcReader.readDwgHeader(crcHeader);
    const bool crcDiagnostics = expectExcludedHighSize
        ? crcReader.diagnostics().size() == 2u
            && crcReader.diagnostics()[0].kind
                == DwgIntegrityCheckKind::HeaderSectionCompatibility
            && crcReader.diagnostics()[1].kind
                == DwgIntegrityCheckKind::HeaderSectionCrc
        : crcReader.diagnostics().size() == 1u
            && crcReader.diagnostics()[0].kind
                == DwgIntegrityCheckKind::HeaderSectionCrc;
    if (expectExcludedHighSize) {
        t.expect(!crcRead && crcHeader.vars.empty()
                     && crcReader.diagnostics().size() == 1u
                     && crcReader.diagnostics()[0].kind
                            == DwgIntegrityCheckKind::HeaderSectionBounds,
                 "excluded-high-size profile requires a valid CRC: " + label);
    } else {
        t.expect(crcRead && crcDiagnostics
                     && crcReader.diagnostics().back().severity
                            == DwgIntegritySeverity::Warning,
                 "versioned HEADER CRC mismatch remains warning-only: " + label);
    }

    auto endMutation = bytes;
    endMutation[static_cast<std::size_t>(envelope.payloadEnd) + 2u] ^= 1u;
    HeaderSectionReader endReader(endMutation, 0u, version, maintenance);
    DRW_Header endHeader;
    endHeader.addInt("stale", 99, 70);
    t.expect(!endReader.readDwgHeader(endHeader) && endHeader.vars.empty()
                 && endReader.diagnostics().size() == 1u
                 && endReader.diagnostics()[0].kind
                        == DwgIntegrityCheckKind::HeaderSectionSentinel,
             "versioned HEADER end sentinel is checked before publication: " + label);
}

template<class Writer>
void checkHeaderDateTimeVersion(TestContext& t, DRW::Version version,
                                std::uint8_t maintenance,
                                const std::string& label) {
    constexpr std::array<const char*, 4> keys{{
        "TDCREATE", "TDUPDATE", "TDINDWG", "TDUSRTIMER"
    }};
    constexpr std::array<double, 4> values{{
        2451545.25, 2451545.5, 2.5, 0.125
    }};

    DRW_Header source;
    for (std::size_t index = 0; index < keys.size(); ++index)
        source.addDouble(keys[index], values[index], 40);

    source.addInt("LUNITS", 4, 70);
    source.addInt("LUPREC", 7, 70);
    source.addInt("AUNITS", 3, 70);
    source.addInt("AUPREC", 5, 70);
    source.addDouble("DIMTFAC", 1.375, 40);
    source.addDouble("DIMGAP", 0.3125, 40);

    Writer writer(nullptr, &source);
    if (!writer.writeDwgHeader()) {
        t.expect(false, "date/time HEADER writer succeeds: " + label);
        return;
    }
    std::vector<std::uint8_t> bytes = writer.buffer();
    HeaderSectionReader reader(bytes, 0u, version, maintenance);
    DRW_Header parsed;
    const bool read = reader.readDwgHeader(parsed);
    const auto& diagnostics = reader.diagnostics();
    const bool highSizeCompatibility = version == DRW::AC1027
        || version == DRW::AC1032;
    const bool expectedDiagnostics = highSizeCompatibility
        ? diagnostics.size() == 1u
            && diagnostics.front().kind == DwgIntegrityCheckKind::HeaderSectionCompatibility
            && diagnostics.front().severity == DwgIntegritySeverity::Warning
            && diagnostics.front().hasExpected && diagnostics.front().hasObserved
            && diagnostics.front().observed == diagnostics.front().expected + 4u
        : diagnostics.empty();
    t.expect(read && expectedDiagnostics,
             "date/time HEADER retains the expected envelope diagnostics: " + label);
    if (!read)
        return;

    for (const auto& field : {std::make_pair("LUNITS", 4), std::make_pair("LUPREC", 7),
                              std::make_pair("AUNITS", 3), std::make_pair("AUPREC", 5)}) {
        const auto found = parsed.vars.find(field.first);
        t.expect(found != parsed.vars.end() && found->second != nullptr
                     && found->second->type() == DRW_Variant::INTEGER
                     && found->second->i_val() == field.second,
                 "units HEADER value round-trips: " + label + " " + field.first);
    }

    for (const auto& field : {std::make_pair("DIMTFAC", 1.375),
                              std::make_pair("DIMGAP", 0.3125)}) {
        const auto found = parsed.vars.find(field.first);
        t.expect(found != parsed.vars.end() && found->second != nullptr
                     && found->second->type() == DRW_Variant::DOUBLE
                     && found->second->d_val() == field.second,
                 "dimension HEADER value round-trips: " + label + " " + field.first);
    }

    for (std::size_t index = 0; index < keys.size(); ++index) {
        std::int32_t day = 0;
        std::int32_t milliseconds = 0;
        const bool representable =
            dwgHeaderTime::split(values[index], day, milliseconds);
        const auto found = parsed.vars.find(keys[index]);
        const double expected = static_cast<double>(day)
            + static_cast<double>(milliseconds)
                / dwgHeaderTime::kMillisecondsPerDay;
        t.expect(representable && found != parsed.vars.end()
                     && found->second != nullptr
                     && found->second->type() == DRW_Variant::DOUBLE
                     && found->second->d_val() == expected,
                 "date/time value round-trips to exact millisecond pair: "
                     + label + " " + keys[index]);
    }
}

void testHeaderDateTimeEncoding(TestContext& t) {
    std::int32_t day = 77;
    std::int32_t milliseconds = 88;
    t.expect(dwgHeaderTime::split(0.0, day, milliseconds)
                 && day == 0 && milliseconds == 0,
             "zero date/time splits into the zero pair");
    t.expect(dwgHeaderTime::split(-0.25, day, milliseconds)
                 && day == -1 && milliseconds == 64800000,
             "negative representable date/time keeps floor-based day semantics");

    const double beforeMidnight = std::nextafter(
        2451546.0, -std::numeric_limits<double>::infinity());
    t.expect(dwgHeaderTime::split(beforeMidnight, day, milliseconds)
                 && day == 2451546 && milliseconds == 0,
             "nearest-millisecond rounding carries across midnight");

    const double minDay = static_cast<double>(
        (std::numeric_limits<std::int32_t>::min)());
    const double maxDay = static_cast<double>(
        (std::numeric_limits<std::int32_t>::max)());
    t.expect(dwgHeaderTime::split(minDay + 0.25, day, milliseconds)
                 && day == (std::numeric_limits<std::int32_t>::min)()
                 && milliseconds == 21600000,
             "minimum signed day is accepted when its pair is representable");
    t.expect(dwgHeaderTime::split(maxDay + 0.25, day, milliseconds)
                 && day == (std::numeric_limits<std::int32_t>::max)()
                 && milliseconds == 21600000,
             "maximum signed day is accepted when its pair is representable");

    const std::array<double, 7> invalidValues{{
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity(),
        -std::numeric_limits<double>::infinity(),
        minDay - 0.25,
        maxDay + 1.0,
        std::numeric_limits<double>::max(),
        -std::numeric_limits<double>::max()
    }};
    for (double invalid : invalidValues) {
        day = 77;
        milliseconds = 88;
        const bool accepted = dwgHeaderTime::split(invalid, day, milliseconds);
        t.expect(!accepted && day == 77 && milliseconds == 88,
                 "invalid/unrepresentable time is refused without changing outputs");
    }

    constexpr std::array<const char*, 4> dateKeys{{
        "TDCREATE", "TDUPDATE", "TDINDWG", "TDUSRTIMER"
    }};
    for (const char* key : dateKeys) {
        for (double invalid : invalidValues) {
            HeaderWriteProbe source;
            source.addDouble(key, 0.25, 40);

            dwgBufferW data;
            dwgBufferW handles;
            dwgBufferW strings;
            data.putRawChar8(0xA5u);
            handles.putRawChar8(0x5Au);
            strings.putRawChar8(0xC3u);
            const bool primed = source.encodeDwg(
                DRW::AC1024, &data, &handles, &strings);
            t.expect(primed
                         && source.dwgHandseedBitOffset()
                                != DRW_Header::kInvalidDwgHandseedBitOffset,
                     "valid HEADER encode establishes a HANDSEED locator");
            const auto dataBefore = data.data();
            const auto handlesBefore = handles.data();
            const auto stringsBefore = strings.data();
            const auto handseedOffsetBefore = source.dwgHandseedBitOffset();
            source.addDouble(key, invalid, 40);
            const bool encoded = source.encodeDwg(
                DRW::AC1024, &data, &handles, &strings);
            t.expect(!encoded && data.data() == dataBefore
                         && handles.data() == handlesBefore
                         && strings.data() == stringsBefore
                         && source.dwgHandseedBitOffset() == handseedOffsetBefore,
                     "invalid " + std::string(key)
                         + " leaves encode streams and HANDSEED locator unchanged");
        }
    }

    checkHeaderDateTimeVersion<dwgWriter15>(t, DRW::AC1015, 0u, "AC1015");
    checkHeaderDateTimeVersion<dwgWriter18>(t, DRW::AC1018, 0u, "AC1018");
    checkHeaderDateTimeVersion<dwgWriter21>(t, DRW::AC1021, 0u, "AC1021");
    checkHeaderDateTimeVersion<dwgWriter24>(t, DRW::AC1024, 3u, "AC1024");
    checkHeaderDateTimeVersion<dwgWriter27>(t, DRW::AC1027, 6u, "AC1027");
    checkHeaderDateTimeVersion<dwgWriter32>(t, DRW::AC1032, 0u, "AC1032");
}

void testHeaderVersionEnvelopes(TestContext& t) {
    checkHeaderReservedLongs(t, makeHeaderSection<dwgWriter18>(t, "AC1018 reserved BL"), DRW::AC1018, 0u);
    checkHeaderReservedLongs(t, makeHeaderSection<dwgWriter21>(t, "AC1021 reserved BL"), DRW::AC1021, 0u);
    checkHeaderReservedLongs(t, makeHeaderSection<dwgWriter24>(t, "AC1024 reserved BL"), DRW::AC1024, 3u);
    checkHeaderReservedLongs(t, makeHeaderSection<dwgWriter27>(t, "AC1027 reserved BL"), DRW::AC1027, 6u);
    checkHeaderReservedLongs(t, makeHeaderSection<dwgWriter32>(t, "AC1032 reserved BL"), DRW::AC1032, 0u);
    checkHeaderVersionProfile(t,
        makeHeaderSection<dwgWriter15>(t, "AC1015"), DRW::AC1015, 0u, false,
        "AC1015");
    checkHeaderVersionProfile(t,
        makeHeaderSection<dwgWriter18>(t, "AC1018"), DRW::AC1018, 0u, false,
        "AC1018");
    checkHeaderVersionProfile(t,
        makeHeaderSection<dwgWriter21>(t, "AC1021"), DRW::AC1021, 0u, false,
        "AC1021");

    // ACadRust AC1018 maintenance-0 sources include exactly eight zero
    // bytes after the validated inner HEADER; retain them as unclaimed data.
    auto ac1018Zeros = makeHeaderSection<dwgWriter18>(t, "AC1018 zero suffix");
    const auto ac1018ZeroTrailerEnd = ac1018Zeros.size();
    ac1018Zeros.insert(ac1018Zeros.end(), 8u, 0u);
    ac1018Zeros.back() = 1u;
    HeaderSectionReader ac1018ZeroReader(ac1018Zeros, 0u, DRW::AC1018, 0u);
    DRW_Header ac1018ZeroHeader;
    t.expect(!ac1018ZeroReader.readDwgHeader(ac1018ZeroHeader)
                 && ac1018ZeroHeader.vars.empty(),
             "AC1018 nonzero suffix refuses before header publication");
    ac1018Zeros.back() = 0u;
    const auto oldDiagnosticCount = ac1018ZeroReader.diagnostics().size();
    t.expect(ac1018ZeroReader.readDwgHeader(ac1018ZeroHeader)
                 && ac1018ZeroHeader.vars.count("LUNITS") == 1u
                 && ac1018ZeroReader.diagnostics().size() == oldDiagnosticCount + 1u
                 && ac1018ZeroReader.diagnostics().back().kind
                        == DwgIntegrityCheckKind::HeaderSectionUnclaimedData
                 && ac1018ZeroReader.diagnostics().back().severity
                        == DwgIntegritySeverity::Warning
                 && ac1018ZeroReader.diagnostics().back().offsetSpace
                        == DwgIntegrityAddressSpace::DecodedBuffer
                 && ac1018ZeroReader.diagnostics().back().hasFileOffset
                 && ac1018ZeroReader.diagnostics().back().fileOffset == ac1018ZeroTrailerEnd
                 && ac1018ZeroReader.diagnostics().back().hasExpected
                 && ac1018ZeroReader.diagnostics().back().hasObserved
                 && ac1018ZeroReader.diagnostics().back().expected == ac1018ZeroTrailerEnd
                 && ac1018ZeroReader.diagnostics().back().observed == ac1018Zeros.size(),
             "AC1018 exact zero suffix retries on same reader and remains diagnosed");

    // Two distinct ODA-authored AC1018 drawings with app maintenance 55
    // carry an exact CRC/sentinel envelope followed by 739 unknown bytes.
    // The suffix is diagnosed, not interpreted or admitted for strict output.
    auto ac1018Suffix = makeHeaderSection<dwgWriter18>(t, "AC1018 suffix");
    const std::size_t ac1018TrailerEnd = ac1018Suffix.size();
    for (std::size_t i = 0; i < 739u; ++i)
        ac1018Suffix.push_back(static_cast<std::uint8_t>(i * 31u + 7u));
    const auto ac1018Original = ac1018Suffix;
    HeaderSectionReader ac1018SuffixReader(
        ac1018Suffix, 0u, DRW::AC1018, 55u);
    DRW_Header ac1018SuffixHeader;
    t.expect(ac1018SuffixReader.readDwgHeader(ac1018SuffixHeader)
                 && ac1018SuffixHeader.vars.count("LUNITS") == 1u
                 && ac1018SuffixReader.diagnostics().size() == 1u
                 && ac1018SuffixReader.diagnostics()[0].kind
                        == DwgIntegrityCheckKind::HeaderSectionUnclaimedData
                 && ac1018SuffixReader.diagnostics()[0].expected == ac1018TrailerEnd
                 && ac1018SuffixReader.diagnostics()[0].observed == ac1018Suffix.size()
                 && ac1018Suffix == ac1018Original,
             "AC1018 maintenance-55 parses a validated HEADER and diagnoses the suffix");
    HeaderSectionReader ac1018OtherMaintenance(
        ac1018Suffix, 0u, DRW::AC1018, 54u);
    DRW_Header ac1018OtherHeader;
    t.expect(!ac1018OtherMaintenance.readDwgHeader(ac1018OtherHeader)
                 && ac1018OtherHeader.vars.empty(),
             "AC1018 suffix profile remains gated to witnessed maintenance");
    auto ac1018BadCrc = ac1018Suffix;
    ac1018BadCrc[ac1018TrailerEnd - 18u] ^= 1u;
    HeaderSectionReader ac1018BadCrcReader(
        ac1018BadCrc, 0u, DRW::AC1018, 55u);
    DRW_Header ac1018BadCrcHeader;
    t.expect(!ac1018BadCrcReader.readDwgHeader(ac1018BadCrcHeader)
                 && ac1018BadCrcHeader.vars.empty(),
             "AC1018 suffix profile refuses a mismatched envelope CRC");
    auto ac1018BadEnd = ac1018Suffix;
    ac1018BadEnd[ac1018TrailerEnd - 16u] ^= 1u;
    HeaderSectionReader ac1018BadEndReader(
        ac1018BadEnd, 0u, DRW::AC1018, 55u);
    DRW_Header ac1018BadEndHeader;
    t.expect(!ac1018BadEndReader.readDwgHeader(ac1018BadEndHeader)
                 && ac1018BadEndHeader.vars.empty(),
             "AC1018 suffix profile refuses an invalid end sentinel");

    auto ac1021 = makeHeaderSection<dwgWriter21>(t, "AC1021");
    checkHeaderVersionProfile(t, ac1021, DRW::AC1021, 6u, false,
                              "AC1021 app maintenance does not add a high-size word");

    // The ODA AC1021 maintenance-55 back-save has a verified HEADER trailer
    // followed by opaque bytes. Admit only that envelope and diagnose every
    // trailing byte; the parser must never consume the suffix as body data.
    auto ac1021Suffix = ac1021;
    const std::size_t ac1021TrailerEnd = ac1021Suffix.size();
    for (std::size_t i = 0; i < 739u; ++i)
        ac1021Suffix.push_back(static_cast<std::uint8_t>(i * 43u + 11u));
    const auto ac1021Original = ac1021Suffix;
    HeaderSectionReader ac1021SuffixReader(
        ac1021Suffix, 0u, DRW::AC1021, 55u);
    DRW_Header ac1021SuffixHeader;
    t.expect(ac1021SuffixReader.readDwgHeader(ac1021SuffixHeader)
                 && ac1021SuffixHeader.vars.count("LUNITS") == 1u
                 && ac1021SuffixReader.diagnostics().size() == 1u
                 && ac1021SuffixReader.diagnostics()[0].kind
                        == DwgIntegrityCheckKind::HeaderSectionUnclaimedData
                 && ac1021SuffixReader.diagnostics()[0].severity
                        == DwgIntegritySeverity::Warning
                 && ac1021SuffixReader.diagnostics()[0].hasExpected
                 && ac1021SuffixReader.diagnostics()[0].expected == ac1021TrailerEnd
                 && ac1021SuffixReader.diagnostics()[0].hasObserved
                 && ac1021SuffixReader.diagnostics()[0].observed == ac1021Suffix.size()
                 && ac1021Suffix == ac1021Original,
             "AC1021 maintenance-55 reads validated HEADER and diagnoses every suffix byte");
    for (const std::uint8_t otherMaintenance : {std::uint8_t{54}, std::uint8_t{56}}) {
        HeaderSectionReader reader(ac1021Suffix, 0u, DRW::AC1021, otherMaintenance);
        DRW_Header header; header.addInt("stale", 99, 70);
        t.expect(!reader.readDwgHeader(header) && header.vars.empty(),
                 "AC1021 suffix admission is restricted to witnessed maintenance 55");
    }
    auto ac1021BadCrc = ac1021Suffix;
    ac1021BadCrc[ac1021TrailerEnd - 18u] ^= 1u;
    HeaderSectionReader ac1021BadCrcReader(
        ac1021BadCrc, 0u, DRW::AC1021, 55u);
    DRW_Header ac1021BadCrcHeader;
    t.expect(!ac1021BadCrcReader.readDwgHeader(ac1021BadCrcHeader)
                 && ac1021BadCrcHeader.vars.empty(),
             "AC1021 suffix profile refuses mismatched envelope CRC");
    auto ac1021BadEnd = ac1021Suffix;
    ac1021BadEnd[ac1021TrailerEnd - 16u] ^= 1u;
    HeaderSectionReader ac1021BadEndReader(
        ac1021BadEnd, 0u, DRW::AC1021, 55u);
    DRW_Header ac1021BadEndHeader;
    t.expect(!ac1021BadEndReader.readDwgHeader(ac1021BadEndHeader)
                 && ac1021BadEndHeader.vars.empty(),
             "AC1021 suffix profile refuses invalid end sentinel");
    auto ac1021BadBegin = ac1021Suffix;
    ac1021BadBegin[0] ^= 1u;
    HeaderSectionReader ac1021BadBeginReader(
        ac1021BadBegin, 0u, DRW::AC1021, 55u);
    DRW_Header ac1021BadBeginHeader;
    t.expect(!ac1021BadBeginReader.readDwgHeader(ac1021BadBeginHeader)
                 && ac1021BadBeginHeader.vars.empty(),
             "AC1021 suffix profile refuses invalid begin sentinel");
    auto ac1021BadBitSize = ac1021Suffix;
    for (std::size_t i = 20u; i < 24u; ++i)
        ac1021BadBitSize[i] = 0xFFu;
    const std::size_t ac1021CrcOffset = ac1021TrailerEnd - 18u;
    const auto badBitSizeCrc = headerTestCrc(ac1021BadBitSize, 16u, ac1021CrcOffset);
    ac1021BadBitSize[ac1021CrcOffset] = static_cast<std::uint8_t>(badBitSizeCrc);
    ac1021BadBitSize[ac1021CrcOffset + 1u] = static_cast<std::uint8_t>(badBitSizeCrc >> 8u);
    HeaderSectionReader ac1021BadBitSizeReader(
        ac1021BadBitSize, 0u, DRW::AC1021, 55u);
    DRW_Header ac1021BadBitSizeHeader;
    t.expect(!ac1021BadBitSizeReader.readDwgHeader(ac1021BadBitSizeHeader)
                 && ac1021BadBitSizeHeader.vars.empty(),
             "CRC-valid AC1021 bad body-bit length cannot consume suffix bytes");

    auto ac1021Truncated = ac1021;
    ac1021Truncated.resize(ac1021TrailerEnd - 1u);
    HeaderSectionReader ac1021TruncatedReader(
        ac1021Truncated, 0u, DRW::AC1021, 55u);
    DRW_Header ac1021TruncatedHeader;
    t.expect(!ac1021TruncatedReader.readDwgHeader(ac1021TruncatedHeader)
                 && ac1021TruncatedHeader.vars.empty(),
             "AC1021 suffix profile rejects a truncated trailer");

    auto ac1024Low = makeHeaderSection<dwgWriter24>(t, "AC1024 MV<=3");
    checkHeaderVersionProfile(t, ac1024Low, DRW::AC1024, 3u,
                                           false, "AC1024 MV<=3");
    auto ac1024High = ac1024Low;
    setHeaderHighSizeWord(ac1024High, true);
    checkHeaderVersionProfile(t, ac1024High, DRW::AC1024, 4u,
                                           true, "AC1024 MV>3");

    auto ac1024Excluded = ac1024High;
    excludeHeaderHighSizeWordFromCount(ac1024Excluded);
    dwgBuffer ac1024ExcludedView(ac1024Excluded.data(), ac1024Excluded.size());
    const bool ac1024ExcludedPositioned = ac1024ExcludedView.setPosition(16u);
    const auto ac1024ExcludedEnvelope = ac1024ExcludedPositioned
        ? inspectDwgHeaderEnvelope(ac1024ExcludedView, DRW::AC1024, 4u)
        : DwgHeaderEnvelope{};
    t.expect(ac1024ExcludedEnvelope.error == DwgHeaderEnvelopeError::None
                 && ac1024ExcludedEnvelope.excludesHighSizeWord
                 && ac1024ExcludedEnvelope.highSizeWord == 0u
                 && ac1024ExcludedEnvelope.unclaimedBytes == 0u
                 && ac1024ExcludedEnvelope.payloadEnd + 18u
                        == ac1024Excluded.size(),
             "AC1024 MV>3 admits the exact zero-word excluded-size profile");
    HeaderSectionReader ac1024ExcludedReader(
        ac1024Excluded, 0u, DRW::AC1024, 4u);
    DRW_Header ac1024ExcludedHeader;
    t.expect(ac1024ExcludedReader.readDwgHeader(ac1024ExcludedHeader)
                 && ac1024ExcludedHeader.vars.count("LUNITS") == 1u
                 && ac1024ExcludedReader.diagnostics().size() == 1u
                 && ac1024ExcludedReader.diagnostics()[0].kind
                        == DwgIntegrityCheckKind::HeaderSectionCompatibility,
             "AC1024 excluded-size profile parses fields and records compatibility");

    auto ac1024ExcludedSuffix = ac1024Excluded;
    ac1024ExcludedSuffix.push_back(0xA5u);
    HeaderSectionReader ac1024SuffixReader(
        ac1024ExcludedSuffix, 0u, DRW::AC1024, 4u);
    DRW_Header ac1024SuffixHeader;
    ac1024SuffixHeader.addInt("stale", 99, 70);
    t.expect(!ac1024SuffixReader.readDwgHeader(ac1024SuffixHeader)
                 && ac1024SuffixHeader.vars.empty()
                 && ac1024SuffixReader.diagnostics().size() == 1u
                 && ac1024SuffixReader.diagnostics()[0].kind
                        == DwgIntegrityCheckKind::HeaderSectionBounds,
             "AC1024 excluded-size profile rejects any logical suffix");

    auto ac1024ExcludedNonzeroWord = ac1024Excluded;
    ac1024ExcludedNonzeroWord[20u] = 1u;
    const auto ac1024NonzeroCrc = headerTestCrc(
        ac1024ExcludedNonzeroWord, 16u,
        static_cast<std::size_t>(ac1024ExcludedEnvelope.payloadEnd));
    ac1024ExcludedNonzeroWord[static_cast<std::size_t>(
        ac1024ExcludedEnvelope.payloadEnd)] = static_cast<std::uint8_t>(
            ac1024NonzeroCrc);
    ac1024ExcludedNonzeroWord[static_cast<std::size_t>(
        ac1024ExcludedEnvelope.payloadEnd) + 1u] = static_cast<std::uint8_t>(
            ac1024NonzeroCrc >> 8u);
    HeaderSectionReader ac1024NonzeroReader(
        ac1024ExcludedNonzeroWord, 0u, DRW::AC1024, 4u);
    DRW_Header ac1024NonzeroHeader;
    t.expect(!ac1024NonzeroReader.readDwgHeader(ac1024NonzeroHeader)
                 && ac1024NonzeroHeader.vars.empty(),
             "AC1024 excluded-size profile rejects nonzero high word");

    auto ac1024ExcludedBadCrc = ac1024Excluded;
    ac1024ExcludedBadCrc[static_cast<std::size_t>(
        ac1024ExcludedEnvelope.payloadEnd)] ^= 1u;
    HeaderSectionReader ac1024BadCrcReader(
        ac1024ExcludedBadCrc, 0u, DRW::AC1024, 4u);
    DRW_Header ac1024BadCrcHeader;
    t.expect(!ac1024BadCrcReader.readDwgHeader(ac1024BadCrcHeader)
                 && ac1024BadCrcHeader.vars.empty(),
             "AC1024 excluded-size profile never falls back around a bad CRC");

    HeaderSectionReader ac1024OldMaintenanceReader(
        ac1024Excluded, 0u, DRW::AC1024, 3u);
    DRW_Header ac1024OldMaintenanceHeader;
    t.expect(!ac1024OldMaintenanceReader.readDwgHeader(
                 ac1024OldMaintenanceHeader)
                 && ac1024OldMaintenanceHeader.vars.empty(),
             "AC1024 excluded-size profile is gated to app maintenance >3");

    auto ac1027Excluded = makeHeaderSection<dwgWriter27>(
        t, "AC1027 excluded-word exact profile");
    dwgBuffer ac1027ExcludedView(
        ac1027Excluded.data(), ac1027Excluded.size());
    const bool ac1027ExcludedPositioned =
        ac1027ExcludedView.setPosition(16u);
    const auto ac1027ExcludedEnvelope = ac1027ExcludedPositioned
        ? inspectDwgHeaderEnvelope(
            ac1027ExcludedView, DRW::AC1027, 6u)
        : DwgHeaderEnvelope{};
    t.expect(ac1027ExcludedEnvelope.error == DwgHeaderEnvelopeError::None
                 && ac1027ExcludedEnvelope.excludesHighSizeWord
                 && ac1027ExcludedEnvelope.highSizeWord == 0u
                 && ac1027ExcludedEnvelope.unclaimedBytes == 0u
                 && ac1027ExcludedEnvelope.payloadEnd + 18u
                        == ac1027Excluded.size(),
             "AC1027 MV>3 admits exact zero-word excluded-size profile");
    HeaderSectionReader ac1027ExcludedReader(
        ac1027Excluded, 0u, DRW::AC1027, 6u);
    DRW_Header ac1027ExcludedHeader;
    t.expect(ac1027ExcludedReader.readDwgHeader(ac1027ExcludedHeader)
                 && ac1027ExcludedHeader.vars.count("LUNITS") == 1u
                 && ac1027ExcludedReader.diagnostics().size() == 1u
                 && ac1027ExcludedReader.diagnostics()[0].kind
                        == DwgIntegrityCheckKind::HeaderSectionCompatibility,
             "AC1027 MV>3 exact excluded-size profile parses with compatibility diagnostic");
    HeaderSectionReader ac1027Maintenance29Reader(
        ac1027Excluded, 0u, DRW::AC1027, 29u);
    DRW_Header ac1027Maintenance29Header;
    t.expect(ac1027Maintenance29Reader.readDwgHeader(
                 ac1027Maintenance29Header)
                 && ac1027Maintenance29Header.vars.count("LUNITS") == 1u
                 && ac1027Maintenance29Reader.diagnostics().size() == 1u
                 && ac1027Maintenance29Reader.diagnostics()[0].kind
                        == DwgIntegrityCheckKind::HeaderSectionCompatibility,
             "AC1027 maintenance-29 exact excluded-size profile is admitted");

    for (const auto& mismatch : {
             std::pair<const std::vector<std::uint8_t>*, std::uint8_t>{&ac1024High, 3u},
             {&ac1024Low, 4u}}) {
        auto mismatchBytes = *mismatch.first;
        HeaderSectionReader reader(mismatchBytes, 0u, DRW::AC1024, mismatch.second);
        DRW_Header header;
        header.addInt("stale", 99, 70);
        t.expect(!reader.readDwgHeader(header) && header.vars.empty(),
                 "AC1024 maintenance gate must match actual optional word presence");
    }

    auto ac1027High = makeHeaderSection<dwgWriter27>(t, "AC1027 MV>3");
    checkHeaderVersionProfile(t, ac1027High, DRW::AC1027, 6u,
                              true, "AC1027 MV>3", true);
    auto ac1027WithUnclaimedSuffix = ac1027High;
    std::vector<std::uint8_t> ac1027Suffix(735u);
    for (std::size_t index = 0; index < ac1027Suffix.size(); ++index)
        ac1027Suffix[index] = static_cast<std::uint8_t>(index * 37u + 0x31u);
    ac1027WithUnclaimedSuffix.insert(ac1027WithUnclaimedSuffix.end(),
                                     ac1027Suffix.begin(),
                                     ac1027Suffix.end());
    const auto ac1027WithUnclaimedSuffixOriginal =
        ac1027WithUnclaimedSuffix;
    HeaderSectionReader ac1027SuffixReader(
        ac1027WithUnclaimedSuffix, 0u, DRW::AC1027, 6u);
    DRW_Header ac1027SuffixHeader;
    t.expect(ac1027SuffixReader.readDwgHeader(ac1027SuffixHeader)
                 && ac1027SuffixHeader.vars.count("LUNITS") == 1u
                 && ac1027SuffixHeader.vars.at("LUNITS")->content.i == 4
                 && ac1027SuffixReader.diagnostics().size() == 2u
                 && ac1027SuffixReader.diagnostics()[0].kind
                        == DwgIntegrityCheckKind::HeaderSectionCompatibility
                 && ac1027SuffixReader.diagnostics()[0].severity
                        == DwgIntegritySeverity::Warning
                 && ac1027SuffixReader.diagnostics()[1].kind
                        == DwgIntegrityCheckKind::HeaderSectionUnclaimedData
                 && ac1027SuffixReader.diagnostics()[1].severity
                        == DwgIntegritySeverity::Warning
                 && ac1027SuffixReader.diagnostics()[1].hasExpected
                 && ac1027SuffixReader.diagnostics()[1].expected
                        == ac1027High.size()
                 && ac1027SuffixReader.diagnostics()[1].hasObserved
                 && ac1027SuffixReader.diagnostics()[1].observed
                        == ac1027WithUnclaimedSuffix.size()
                 && ac1027WithUnclaimedSuffix
                        == ac1027WithUnclaimedSuffixOriginal,
             "AC1027 app-maintenance-4 admits parsed HEADER plus explicit suffix warning without mutating source bytes");
    auto ac1027Low = ac1027High;
    removeExcludedHeaderHighSizeWord(ac1027Low);
    checkHeaderVersionProfile(t, ac1027Low, DRW::AC1027, 3u,
                                           false, "AC1027 MV<=3");
    auto ac1027LowWithSuffix = ac1027Low;
    ac1027LowWithSuffix.insert(ac1027LowWithSuffix.end(),
                               ac1027Suffix.begin(), ac1027Suffix.end());
    HeaderSectionReader ac1027LowSuffixReader(
        ac1027LowWithSuffix, 0u, DRW::AC1027, 3u);
    DRW_Header ac1027LowSuffixHeader;
    ac1027LowSuffixHeader.addInt("stale", 99, 70);
    t.expect(!ac1027LowSuffixReader.readDwgHeader(ac1027LowSuffixHeader)
                 && ac1027LowSuffixHeader.vars.empty(),
             "AC1027 app-maintenance<=3 does not inherit the suffix profile");
    for (const auto& mismatch : {
             std::pair<const std::vector<std::uint8_t>*, std::uint8_t>{&ac1027High, 3u},
             {&ac1027Low, 4u}}) {
        auto mismatchBytes = *mismatch.first;
        HeaderSectionReader reader(mismatchBytes, 0u, DRW::AC1027, mismatch.second);
        DRW_Header header;
        header.addInt("stale", 99, 70);
        t.expect(!reader.readDwgHeader(header) && header.vars.empty(),
                 "AC1027 maintenance gate must match actual optional word presence");
    }

    const auto ac1032 = makeHeaderSection<dwgWriter32>(t, "AC1032");
    checkHeaderVersionProfile(t, ac1032, DRW::AC1032, 0u,
                              true, "AC1032 always", true);

    // R13/R14 are separate reader15 admission profiles. This envelope-only
    // partner checks their shared on-disk sentinels/RL/CRC layout without
    // treating AC1015 body semantics as R13/R14 qualification.
    auto ac1015 = makeHeaderSection<dwgWriter15>(t, "R13/R14 envelope basis");
    for (const DRW::Version version : {DRW::AC1012, DRW::AC1014}) {
        dwgBuffer view(ac1015.data(), ac1015.size());
        const bool positioned = view.setPosition(16u);
        const auto envelope = positioned
            ? inspectDwgHeaderEnvelope(view, version, 0u)
            : DwgHeaderEnvelope{};
        t.expect(envelope.error == DwgHeaderEnvelopeError::None
                     && !envelope.hasHighSizeWord
                     && envelope.payloadEnd + 18u == ac1015.size(),
                 "R13/R14 read-only HEADER section envelope: "
                     + std::string(version == DRW::AC1012 ? "AC1012" : "AC1014"));
        auto malformed = ac1015;
        malformed.front() ^= 1u;
        HeaderSectionReader reader(malformed, 0u, version, 0u);
        DRW_Header header;
        header.addInt("stale", 99, 70);
        t.expect(!reader.readDwgHeader(header) && header.vars.empty()
                     && reader.diagnostics().size() == 1u
                     && reader.diagnostics()[0].kind
                            == DwgIntegrityCheckKind::HeaderSectionSentinel,
                 "R13/R14 malformed HEADER sentinel rejects before parse: "
                     + std::string(version == DRW::AC1012 ? "AC1012" : "AC1014"));
    }
}

void patchHeaderTestLong(std::vector<std::uint8_t>& bytes, std::size_t offset,
                         std::uint32_t value) {
    for (std::size_t i = 0; i < 4u; ++i)
        bytes.at(offset + i) = static_cast<std::uint8_t>(value >> (8u * i));
}

void sealHeaderTest(std::vector<std::uint8_t>& bytes, std::size_t crcOffset) {
    const auto crc = headerTestCrc(bytes, 16u, crcOffset);
    bytes.at(crcOffset) = static_cast<std::uint8_t>(crc);
    bytes.at(crcOffset + 1u) = static_cast<std::uint8_t>(crc >> 8u);
}

void testHeaderCompatibilityProfile(TestContext& t) {
    DRW_Header source;
    source.addInt("LUNITS", 4, 70);
    source.addStr("MENU", "header-boundary-menu", 1);
    dwgWriter32 writer(nullptr, &source);
    t.expect(writer.writeDwgHeader(), "compatible profile source generation");
    auto canonical = writer.buffer();
    const auto crcOffset = canonical.size() - 18u;
    // The writer emits the alternate excluded-high-word profile. Construct a
    // canonical envelope explicitly so the forged-trailer control below does
    // not accidentally exercise the accepted alternate-profile suffix path.
    patchHeaderTestLong(canonical, 16u,
                        static_cast<std::uint32_t>(crcOffset - 20u));
    sealHeaderTest(canonical, crcOffset);
    HeaderSectionReader canonicalReader(canonical, 0u, DRW::AC1032, 55u);
    DRW_Header canonicalHeader;
    t.expect(canonicalReader.readDwgHeader(canonicalHeader)
                 && canonicalReader.diagnostics().empty(),
             "canonical HEADER control has no compatibility or suffix warning");
    auto compatible = canonical;
    patchHeaderTestLong(compatible, 16u,
                        static_cast<std::uint32_t>(crcOffset - 24u));
    sealHeaderTest(compatible, crcOffset);
    for (const std::size_t suffix : {0u, 1u, 739u}) {
        auto bytes = compatible;
        bytes.insert(bytes.end(), suffix, 0xA5u); // Authored opaque bytes, not zero padding.
        const auto original = bytes;
        dwgBuffer view(bytes.data(), bytes.size());
        (void)view.setPosition(16u);
        const auto envelope = inspectDwgHeaderEnvelope(view, DRW::AC1032, 55u);
        t.expect(envelope.error == DwgHeaderEnvelopeError::None
                     && envelope.excludesHighSizeWord
                     && envelope.payloadEnd == crcOffset
                     && envelope.trailerEnd == compatible.size()
                     && envelope.unclaimedBytes == suffix
                     && view.getPosition() == 16u && view.isGood()
                     && bytes == original,
                 "CRC-bound compatible envelope is nonmutating, suffix=" + std::to_string(suffix));
        HeaderSectionReader reader(bytes, 0u, DRW::AC1032, 55u);
        DRW_Header header;
        t.expect(reader.readDwgHeader(header) && header.vars.count("LUNITS") == 1u
                     && header.vars.at("LUNITS")->content.i == 4
                     && header.vars.count("MENU") == 1u
                     && header.vars.at("MENU")->type() == DRW_Variant::STRING
                     && header.vars.at("MENU")->c_str() != nullptr
                     && std::string(header.vars.at("MENU")->c_str()) == "header-boundary-menu"
                     && reader.diagnostics().size() == (suffix == 0u ? 1u : 2u),
                 "compatible HEADER retains fields and explicit observations");
        if (!reader.diagnostics().empty()) {
            const auto& layout = reader.diagnostics().front();
            t.expect(layout.kind == DwgIntegrityCheckKind::HeaderSectionCompatibility
                         && layout.severity == DwgIntegritySeverity::Warning
                         && layout.offsetSpace == DwgIntegrityAddressSpace::DecodedBuffer
                         && layout.hasFileOffset && layout.fileOffset == 16u
                         && layout.hasExpected && layout.expected == crcOffset - 4u
                         && layout.hasObserved && layout.observed == crcOffset,
                     "compatible layout diagnostic binds actual CRC offsets");
        }
        if (suffix != 0u && reader.diagnostics().size() == 2u) {
            const auto& tail = reader.diagnostics().back();
            t.expect(tail.kind == DwgIntegrityCheckKind::HeaderSectionUnclaimedData
                         && tail.severity == DwgIntegritySeverity::Warning
                         && tail.hasFileOffset && tail.fileOffset == compatible.size()
                         && tail.hasExpected && tail.expected == compatible.size()
                         && tail.hasObserved && tail.observed == bytes.size(),
                     "unclaimed logical suffix is observable, not declared padding");
        }
    }
    dwgBuffer fieldProbe(compatible.data(), compatible.size());
    (void)fieldProbe.setPosition(24u);
    const auto bits = fieldProbe.getRawLong32();
    const auto endBit = 192u + std::uint64_t(bits);
    std::uint64_t stringStart = 0, stringEnd = 0;
    const bool stringsLocated = fieldProbe.getR2007StringStreamBounds(
        endBit, stringStart, stringEnd);
    t.expect(stringsLocated && stringStart < stringEnd,
             "generated nonempty string stream has independent literal bounds");
    if (stringsLocated) {
        const auto patchBit = [](std::vector<std::uint8_t>& bytes,
                                  std::uint64_t offset, bool value) {
            const auto mask = static_cast<std::uint8_t>(1u << (7u - (offset & 7u)));
            auto& byte = bytes.at(static_cast<std::size_t>(offset >> 3u));
            byte = value ? static_cast<std::uint8_t>(byte | mask)
                         : static_cast<std::uint8_t>(byte & ~mask);
        };
        for (const std::string name : {"string-length", "string-absence", "footer-length"}) {
            auto bytes = compatible;
            bytes.insert(bytes.end(), 739u, 0xA5u);
            if (name == "string-length") {
                patchBit(bytes, stringStart, false);
                patchBit(bytes, stringStart + 1u, false); // BS00 + raw 0xffff.
                for (unsigned i = 0; i < 16u; ++i)
                    patchBit(bytes, stringStart + 2u + i, true);
            } else if (name == "string-absence") {
                patchBit(bytes, endBit - 1u, false);
            } else {
                for (unsigned i = 0; i < 16u; ++i)
                    patchBit(bytes, endBit - 17u + i, true);
            }
            sealHeaderTest(bytes, crcOffset);
            HeaderSectionReader reader(bytes, 0u, DRW::AC1032, 55u);
            DRW_Header header;
            t.expect(!reader.readDwgHeader(header) && header.vars.empty(),
                     "CRC-valid string mutation cannot borrow handle/suffix bytes: " + name);
        }
    }

    for (const std::string name : {"crc", "begin", "end", "word", "short",
                                   "max", "bits-zero", "bits-max"}) {
        auto bytes = compatible;
        bytes.insert(bytes.end(), 739u, 0xA5u);
        if (name == "crc") bytes[crcOffset] ^= 1u;
        if (name == "begin") bytes[0] ^= 1u;
        if (name == "end") bytes[crcOffset + 2u] ^= 1u;
        if (name == "word") patchHeaderTestLong(bytes, 20u, 1u);
        if (name == "short") patchHeaderTestLong(bytes, 16u, 1u);
        if (name == "max") patchHeaderTestLong(bytes, 16u, 0xFFFFFFFFu);
        if (name == "bits-zero") patchHeaderTestLong(bytes, 24u, 0u);
        if (name == "bits-max") patchHeaderTestLong(bytes, 24u, 0xFFFFFFFFu);
        if (name != "crc") sealHeaderTest(bytes, crcOffset);
        HeaderSectionReader reader(bytes, 0u, DRW::AC1032, 55u);
        DRW_Header header;
        header.addInt("stale", 1, 70);
        t.expect(!reader.readDwgHeader(header) && header.vars.empty()
                     && reader.diagnostics().size() == 1u
                     && reader.diagnostics().front().severity == DwgIntegritySeverity::Error,
                 "opaque suffix cannot rescue malformed compatible body: " + name);
    }
    for (const DRW::Version version : {DRW::AC1018, DRW::AC1021}) {
        auto bytes = compatible;
        HeaderSectionReader reader(bytes, 0u, version, 55u);
        DRW_Header header;
        t.expect(!reader.readDwgHeader(header) && header.vars.empty(),
                 "AC1032 excluded-size compatibility is not extrapolated to pre-R2010 versions");
    }
    auto fakeTail = canonical;
    fakeTail.insert(fakeTail.end(), 739u, 0xA5u);
    fakeTail.insert(fakeTail.end(), compatible.end() - 18, compatible.end());
    HeaderSectionReader fakeReader(fakeTail, 0u, DRW::AC1032, 55u);
    DRW_Header fakeHeader;
    t.expect(!fakeReader.readDwgHeader(fakeHeader) && fakeHeader.vars.empty(),
             "canonical surplus and distant matching sentinel do not trigger a scan");

    // A correct alternate CRC/sentinel with abundant suffix bytes still cannot
    // supply a missing variable body, string footer or handle stream.
    std::vector<std::uint8_t> shortBody(compatible.begin(), compatible.begin() + 32u);
    patchHeaderTestLong(shortBody, 16u, 8u);
    shortBody.resize(34u);
    sealHeaderTest(shortBody, 32u);
    shortBody.insert(shortBody.end(), std::begin(dwgSentinels::HEADER_END),
                     std::end(dwgSentinels::HEADER_END));
    shortBody.insert(shortBody.end(), 739u, 0xA5u);
    HeaderSectionReader shortReader(shortBody, 0u, DRW::AC1032, 55u);
    DRW_Header shortHeader;
    t.expect(!shortReader.readDwgHeader(shortHeader) && shortHeader.vars.empty(),
             "CRC-valid truncated alternate body cannot borrow unclaimed suffix");

    auto reuseBytes = compatible;
    reuseBytes.insert(reuseBytes.end(), 739u, 0xA5u);
    HeaderSectionReader reuse(reuseBytes, 0u, DRW::AC1032, 55u);
    DRW_Header reused;
    t.expect(reuse.readDwgHeader(reused), "compatible reader first valid operation");
    reuseBytes[crcOffset] ^= 1u;
    t.expect(!reuse.readDwgHeader(reused) && reused.vars.empty(),
             "compatible reader clears state on rejected replacement");
    reuseBytes[crcOffset] ^= 1u;
    t.expect(reuse.readDwgHeader(reused) && reused.vars.count("LUNITS") == 1u,
             "compatible reader accepts corrected retry");
    HeaderSectionReader saturated(reuseBytes, 0u, DRW::AC1032, 55u);
    saturated.fillDiagnostics();
    DRW_Header saturatedHeader;
    t.expect(saturated.readDwgHeader(saturatedHeader) && saturated.dropped() == 2u,
             "compatible observations preserve bounded dropped-diagnostic accounting");
}

class FullHeaderWriterProbe final : public dwgWriter15 {
public:
    FullHeaderWriterProbe(std::ofstream* stream, DRW_Header* header)
        : dwgWriter15(stream, header) {}
    std::size_t headerAddress() const { return m_sectionOffsets.at(0); }
    std::size_t classesAddress() const { return m_sectionOffsets.at(1); }
    struct SealingState {
        std::vector<std::uint8_t> bytes;
        std::uint32_t offset, size, patch, dataStart;
    };
    SealingState sealingState() const {
        return {buffer(), m_sectionOffsets.at(0), m_sectionSizes.at(0),
                m_headerHandseedBitOffset, m_headerDataStartBit};
    }
    void corruptSealing(const std::string& name) {
        const auto start = m_sectionOffsets.at(0);
        const auto crc = start + m_sectionSizes.at(0) - 18u;
        if (name == "missing-range") m_sectionOffsets.erase(0);
        if (name == "outside-range") m_sectionOffsets[0] = 0xFFFFFFFFu;
        if (name == "short-range") m_sectionSizes[0] = 37u;
        if (name == "long-range") ++m_sectionSizes[0];
        if (name == "declared-max") m_buf.patchRawLong32(start + 16u, 0xFFFFFFFFu);
        if (name == "declared-short") m_buf.patchRawLong32(start + 16u, 1u);
        if (name == "begin-sentinel") {
            const std::uint8_t value = std::uint8_t(buffer()[start] ^ 1u);
            (void)m_buf.patchRawBytesAtBit(start * 8u, &value, 1u);
        }
        if (name == "end-sentinel") {
            const std::uint8_t value = std::uint8_t(buffer()[crc + 2u] ^ 1u);
            (void)m_buf.patchRawBytesAtBit((crc + 2u) * 8u, &value, 1u);
        }
        if (name == "patch-prefix") m_headerHandseedBitOffset = m_headerDataStartBit - 1u;
        if (name == "patch-crc-bit") m_headerHandseedBitOffset = crc * 8u - 31u;
        if (name == "invalid-data-origin") m_headerDataStartBit = crc * 8u + 1u;
    }
    bool restoreSealing(const SealingState& state) {
        m_sectionOffsets[0] = state.offset;
        m_sectionSizes[0] = state.size;
        m_headerHandseedBitOffset = state.patch;
        m_headerDataStartBit = state.dataStart;
        return m_buf.patchRawBytesAtBit(0u, state.bytes.data(), state.bytes.size());
    }
};

class HeaderPublicationSink final : public dx_iface {
public:
    HeaderPublicationSink() {
        cData = &data;
        currentBlock = data.mBlock;
    }
    void addHeader(const DRW_Header* header) override {
        ++headers;
        handseed = header->getHandSeed();
        const auto currentMLine = header->vars.find("CMLSTYLE");
        if (currentMLine != header->vars.end() && currentMLine->second != nullptr
            && currentMLine->second->type() == DRW_Variant::STRING
            && currentMLine->second->content.s != nullptr)
            currentMLineStyle = *currentMLine->second->content.s;
        const auto dimStyle = header->vars.find("DIMTXSTY");
        if (dimStyle != header->vars.end() && dimStyle->second != nullptr
            && dimStyle->second->type() == DRW_Variant::STRING
            && dimStyle->second->content.s != nullptr)
            dimensionTextStyle = *dimStyle->second->content.s;
        const std::array<const char*, 6> ucsNames{{"PUCSNAME", "PUCSORTHOREF", "PUCSBASE", "UCSNAME", "UCSORTHOREF", "UCSBASE"}};
        for (std::size_t i = 0; i < ucsNames.size(); ++i) {
            const auto found = header->vars.find(ucsNames[i]);
            if (found != header->vars.end() && found->second != nullptr
                && found->second->type() == DRW_Variant::STRING
                && found->second->content.s != nullptr)
                headerUcs[i] = *found->second->content.s;
        }
        const std::array<const char*, 3> dimTypeNames{{"DIMLTYPE", "DIMLTEX1", "DIMLTEX2"}};
        for (std::size_t i = 0; i < dimTypeNames.size(); ++i) {
            const auto found = header->vars.find(dimTypeNames[i]);
            if (found != header->vars.end() && found->second != nullptr
                && found->second->type() == DRW_Variant::STRING
                && found->second->content.s != nullptr)
                dimensionLineTypes[i] = *found->second->content.s;
        }
        const std::array<const char*, 4> arrowNames{{"DIMLDRBLK", "DIMBLK", "DIMBLK1", "DIMBLK2"}};
        for (std::size_t i = 0; i < arrowNames.size(); ++i) {
            const auto found = header->vars.find(arrowNames[i]);
            if (found != header->vars.end() && found->second != nullptr
                && found->second->type() == DRW_Variant::STRING
                && found->second->content.s != nullptr)
                dimensionArrows[i] = *found->second->content.s;
        }
        const std::array<const char*, 4> names{{"CLAYER", "TEXTSTYLE", "CELTYPE", "DIMSTYLE"}};
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto found = header->vars.find(names[i]);
            if (found != header->vars.end() && found->second != nullptr
                && found->second->type() == DRW_Variant::STRING
                && found->second->content.s != nullptr)
                currentNames[i] = *found->second->content.s;
        }
    }
    void addLine(const DRW_Line& line) override {
        ++lines;
        lineEnd = line.secPoint;
    }
    void addDimStyle(const DRW_Dimstyle& style) override {
        if (style.name == "STANDARD") {
            ++standardDimstyles;
            standardDimFlag = style.extensionDictionaryFlag();
            standardDimTextStyle = style.dimtxstyH.ref;
            standardDimTextCode = style.dimtxstyH.code;
            standardDimArrowCode = style.dimblkH.code;
            standardDimReactors = style.reactorHandles;
            standardDimXdict = style.xDictHandle;
        }
    }
    std::vector<std::uint32_t> standardDimReactors;
    std::uint32_t standardDimXdict{0};
    std::size_t standardDimstyles{0};
    std::uint8_t standardDimFlag{0};
    std::uint32_t standardDimTextStyle{0};
    std::uint8_t standardDimTextCode{0};
    std::uint8_t standardDimArrowCode{0};
    void addAppId(const DRW_AppId& appId) override {
        if (appId.name == "ACAD") {
            ++acadAppIds;
            acadAppIdFlag = appId.extensionDictionaryFlag();
        } else if (appId.name == "CUSTOM_APP") {
            ++customAppIds;
            customAppIdFlag = appId.extensionDictionaryFlag();
            customAppIdUnknown = appId.unknown71;
        }
    }
    std::size_t acadAppIds{0};
    std::size_t customAppIds{0};
    std::uint8_t acadAppIdFlag{0};
    std::uint8_t customAppIdFlag{0};
    std::uint8_t customAppIdUnknown{0};
    void addVport(const DRW_Vport& vport) override {
        if (vport.name == "*ACTIVE") {
            ++activeVports;
            activeVportFlag = vport.extensionDictionaryFlag();
            activeVportXrefCode = vport.xrefBlockHandle.code;
            activeVportNamed = vport.namedUcsHandle;
            activeVportBase = vport.baseUcsHandle;
        }
    }
    std::size_t activeVports{0};
    std::uint8_t activeVportFlag{0};
    std::uint8_t activeVportXrefCode{0};
    std::uint32_t activeVportNamed{0};
    std::uint32_t activeVportBase{0};
    void addLType(const DRW_LType& ltype) override {
        const std::array<std::string, 3> names{{"BYBLOCK", "BYLAYER", "CONTINUOUS"}};
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (ltype.name == names[i]) {
                ++ltypeCounts[i];
                ltypeFlags[i] = ltype.extensionDictionaryFlag();
                ltypeXrefCodes[i] = ltype.xrefBlockHandle.code;
                ltypeXrefRefs[i] = ltype.xrefBlockHandle.ref;
            }
        }
    }
    std::array<std::size_t, 3> ltypeCounts{};
    std::array<std::uint8_t, 3> ltypeFlags{};
    std::array<std::uint8_t, 3> ltypeXrefCodes{};
    std::array<std::uint32_t, 3> ltypeXrefRefs{};
    void addLayer(const DRW_Layer& layer) override {
        if (layer.name == "0") {
            ++layerZeroCount;
            layerZeroFlag = layer.extensionDictionaryFlag();
            layerZeroXrefCode = layer.xrefBlockHandle.code;
            layerZeroXrefRef = layer.xrefBlockHandle.ref;
            layerZeroPlotStyle = layer.plotStyleHandle;
            layerZeroMaterial = layer.materialHandle;
        }
    }
    std::size_t layerZeroCount{0};
    std::uint8_t layerZeroFlag{0};
    std::uint8_t layerZeroXrefCode{0};
    std::uint32_t layerZeroXrefRef{0};
    dwgHandle layerZeroPlotStyle;
    dwgHandle layerZeroMaterial;
    void addTextStyle(const DRW_Textstyle& style) override {
        if (style.name == "STANDARD") {
            ++standardStyles;
            standardStyleFlag = style.extensionDictionaryFlag();
            standardStyleXrefCode = style.xrefBlockHandle.code;
            standardStyleXrefRef = style.xrefBlockHandle.ref;
            standardStyleFont = style.font;
            standardStyleHandle = style.handle;
        }
    }
    std::uint32_t standardStyleHandle{0};
    std::size_t standardStyles{0};
    std::uint8_t standardStyleFlag{0};
    std::uint8_t standardStyleXrefCode{0};
    std::uint32_t standardStyleXrefRef{0};
    std::string standardStyleFont;
    std::size_t headers{0};
    std::size_t lines{0};
    std::uint32_t handseed{0};
    std::array<std::string, 4> currentNames{};
    std::string dimensionTextStyle;
    std::string currentMLineStyle;
    std::array<std::string, 4> dimensionArrows{};
    std::array<std::string, 3> dimensionLineTypes{};
    std::array<std::string, 6> headerUcs{};
    DRW_Coord lineEnd;
    dx_data data;
};

class Ac1027CommonEntityHandleProbe final : public DRW_Line {
public:
    void configure(std::uint32_t entityHandle, bool hasOwner,
                   std::int32_t reactors, bool hasColorBookHandle,
                   bool hasLinetypeHandle) {
        DRW_Entity::reset();
        handle = entityHandle;
        objSize = 0; // The generated handle stream starts at bit zero.
        ownerHandle = hasOwner;
        numReactors = reactors;
        xDictFlag = 0; // XDICTIONARY handle is present.
        ltFlags = hasLinetypeHandle ? 3u : 0u;
        setDwgAcDbColorHandle(hasColorBookHandle, 0u);
    }

    bool parseHandles(dwgBuffer& buffer, std::uint64_t handleEndBit) {
        return parseDwgEntHandle(DRW::AC1027, &buffer, true, handleEndBit);
    }
};

void testAc1027CommonEntityHandleOrder(TestContext& t) {
    struct GeneratedStream {
        std::vector<std::uint8_t> bytes;
        std::uint64_t fieldEndBit{0};
        std::uint64_t layerEndBit{0};
    };
    const auto makeStream = [](bool hasColorBookHandle,
                               bool hasLinetypeHandle,
                               std::uint8_t ownerCode = DRW::DwgSoftPointer,
                               std::uint8_t reactorCode = DRW::DwgSoftPointer,
                               std::uint8_t xDictCode = DRW::DwgHardOwnership) {
        GeneratedStream result;
        dwgBufferW writer;
        const auto appendHandle = [&writer](std::uint8_t code,
                                            std::uint32_t reference) {
            dwgHandle value;
            value.code = code;
            value.ref = reference;
            value.ref64 = reference;
            writer.putHandle(value);
        };

        // ODA v5.4.1 §20.4.2: owner, reactors, XDICTIONARY, optional
        // R2004+ color-book handle, layer, then optional linetype.
        appendHandle(ownerCode, 0x49u); // owner
        appendHandle(reactorCode, 0x47u); // reactor 1
        appendHandle(reactorCode, 0x48u); // reactor 2
        appendHandle(xDictCode, 0x45u); // XDICTIONARY
        if (hasColorBookHandle)
            appendHandle(DRW::DwgHardPointer, 0x46u); // ENC AcDbColor
        appendHandle(DRW::DwgSoftPointer, 0x42u); // layer
        result.layerEndBit = writer.bitCount();
        if (hasLinetypeHandle)
            appendHandle(DRW::DwgSoftPointer, 0x41u); // linetype
        result.fieldEndBit = writer.bitCount();
        appendHandle(DRW::DwgHardPointer, 0xCAFEu); // following-field sentinel
        result.bytes = writer.data();
        return result;
    };

    const auto valid = makeStream(true, true);
    Ac1027CommonEntityHandleProbe parsed;
    parsed.configure(0x40u, true, 2, true, true);
    dwgBuffer validBuffer(valid.bytes.data(), valid.bytes.size());
    const bool parsedValid = parsed.parseHandles(validBuffer, valid.fieldEndBit);
    const dwgHandle sentinel = validBuffer.getHandle();
    t.expect(parsedValid && parsed.parentHandle == 0x49u
                 && parsed.reactorHandles == std::vector<std::uint32_t>{0x47u, 0x48u}
                 && parsed.xDictHandle == 0x45u
                 && parsed.hasDwgAcDbColorHandle()
                 && parsed.dwgAcDbColorHandle() == 0x46u
                 && parsed.dwgLayerHandle() == 0x42u
                 && parsed.dwgLinetypeHandle() == 0x41u
                 && sentinel.code == DRW::DwgHardPointer
                 && sentinel.ref == 0xCAFEu
                 && validBuffer.numRemainingBytes() == 0,
             "AC1027 ENC/common handles follow ODA field order and preserve next-handle alignment");

    const auto noColor = makeStream(false, false);
    Ac1027CommonEntityHandleProbe parsedWithoutColor;
    parsedWithoutColor.configure(0x40u, true, 2, false, false);
    dwgBuffer noColorBuffer(noColor.bytes.data(), noColor.bytes.size());
    const bool parsedWithoutColorOk = parsedWithoutColor.parseHandles(
        noColorBuffer, noColor.fieldEndBit);
    const dwgHandle noColorSentinel = noColorBuffer.getHandle();
    t.expect(parsedWithoutColorOk
                 && !parsedWithoutColor.hasDwgAcDbColorHandle()
                 && parsedWithoutColor.xDictHandle == 0x45u
                 && parsedWithoutColor.dwgLayerHandle() == 0x42u
                 && noColorSentinel.code == DRW::DwgHardPointer
                 && noColorSentinel.ref == 0xCAFEu
                 && noColorBuffer.numRemainingBytes() == 0,
             "AC1027 absent ENC color reference does not shift common handles");

    Ac1027CommonEntityHandleProbe rejected;
    rejected.configure(0x40u, true, 2, true, true);
    rejected.parentHandle = 0xEEEEu;
    rejected.reactorHandles = {0xDDDDu};
    rejected.xDictHandle = 0xCCCCu;
    rejected.setDwgAcDbColorHandle(true, 0xBBBBu);
    rejected.setDwgLayerHandle(0xAAAAu);
    rejected.setDwgLinetypeHandle(0x9999u);
    dwgBuffer truncatedBuffer(valid.bytes.data(), valid.bytes.size());
    const bool parsedTruncated = rejected.parseHandles(
        truncatedBuffer, valid.layerEndBit);
    t.expect(!parsedTruncated && rejected.parentHandle == 0xEEEEu
                 && rejected.reactorHandles == std::vector<std::uint32_t>{0xDDDDu}
                 && rejected.xDictHandle == 0xCCCCu
                 && rejected.dwgAcDbColorHandle() == 0xBBBBu
                 && rejected.dwgLayerHandle() == 0xAAAAu
                 && rejected.dwgLinetypeHandle() == 0x9999u,
             "AC1027 truncated common handle tail fails without publishing partial roles");

    const auto rejectsRoleAndRetries = [&](const GeneratedStream& malformed,
                                           const char* label) {
        Ac1027CommonEntityHandleProbe retryable;
        retryable.configure(0x40u, true, 2, true, true);
        retryable.parentHandle = 0xEEEEu;
        retryable.reactorHandles = {0xDDDDu};
        retryable.xDictHandle = 0xCCCCu;
        retryable.setDwgAcDbColorHandle(true, 0xBBBBu);
        retryable.setDwgLayerHandle(0xAAAAu);
        retryable.setDwgLinetypeHandle(0x9999u);
        dwgBuffer malformedBuffer(malformed.bytes.data(),
                                  malformed.bytes.size());
        const bool acceptedMalformed = retryable.parseHandles(
            malformedBuffer, malformed.fieldEndBit);
        const bool preserved = retryable.parentHandle == 0xEEEEu
            && retryable.reactorHandles == std::vector<std::uint32_t>{0xDDDDu}
            && retryable.xDictHandle == 0xCCCCu
            && retryable.dwgAcDbColorHandle() == 0xBBBBu
            && retryable.dwgLayerHandle() == 0xAAAAu
            && retryable.dwgLinetypeHandle() == 0x9999u;
        dwgBuffer correctedBuffer(valid.bytes.data(), valid.bytes.size());
        const bool correctedAccepted = retryable.parseHandles(
            correctedBuffer, valid.fieldEndBit);
        t.expect(!acceptedMalformed && preserved && correctedAccepted
                     && retryable.parentHandle == 0x49u
                     && retryable.reactorHandles
                            == std::vector<std::uint32_t>{0x47u, 0x48u}
                     && retryable.xDictHandle == 0x45u,
                 label);
    };

    rejectsRoleAndRetries(makeStream(true, true, DRW::DwgHardPointer),
        "AC1027 wrong common-owner role is atomic and corrected input retries");
    rejectsRoleAndRetries(makeStream(true, true, DRW::DwgSoftPointer,
                                      DRW::DwgHardPointer),
        "AC1027 wrong common-reactor role is atomic and corrected input retries");
    rejectsRoleAndRetries(makeStream(true, true, DRW::DwgSoftPointer,
                                      DRW::DwgSoftPointer,
                                      DRW::DwgSoftPointer),
        "AC1027 wrong extension-dictionary role is atomic and corrected input retries");

    dwgBufferW nullWriter;
    const auto appendNullHandle = [&nullWriter](std::uint8_t code,
                                                 std::uint32_t reference = 0u) {
        dwgHandle value;
        value.code = code;
        value.ref = reference;
        value.ref64 = reference;
        nullWriter.putHandle(value);
    };
    appendNullHandle(0u); // owner
    appendNullHandle(0u); // reactor 1
    appendNullHandle(DRW::DwgSoftPointer); // reactor 2: role-preserving null
    appendNullHandle(0u); // XDICTIONARY
    appendNullHandle(DRW::DwgHardPointer, 0x46u); // color book
    appendNullHandle(DRW::DwgSoftPointer, 0x42u); // layer
    appendNullHandle(DRW::DwgSoftPointer, 0x41u); // linetype
    const std::uint64_t nullFieldsEndBit = nullWriter.bitCount();
    appendNullHandle(DRW::DwgHardPointer, 0xCAFEu); // sentinel
    Ac1027CommonEntityHandleProbe parsedNulls;
    parsedNulls.configure(0x40u, true, 2, true, true);
    dwgBuffer nullBuffer(nullWriter.data().data(), nullWriter.data().size());
    const bool parsedNullCommon = parsedNulls.parseHandles(
        nullBuffer, nullFieldsEndBit);
    const dwgHandle nullSentinel = nullBuffer.getHandle();
    t.expect(parsedNullCommon && parsedNulls.parentHandle == 0u
                 && parsedNulls.reactorHandles
                        == std::vector<std::uint32_t>{0u, 0u}
                 && parsedNulls.xDictHandle == 0u
                 && nullSentinel.ref == 0xCAFEu,
             "AC1027 common roles accept canonical and role-preserving null handles");
}

void testTrackedHeaderRead(TestContext& t) {
    class Sink final : public dx_iface {
    public:
        Sink() {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void addHeader(const DRW_Header* header) override {
            ++headers;
            dx_iface::addHeader(header);
            const std::array<const char*, 4> keys{{"LUNITS", "INSUNITS", "LUPREC", "DIMDEC"}};
            for (std::size_t i = 0; i < keys.size(); ++i) {
                const auto found = header->vars.find(keys[i]);
                if (found != header->vars.end() && found->second != nullptr
                    && found->second->type() == DRW_Variant::INTEGER)
                    values[i] = found->second->content.i;
            }
        }
        void addLine(const DRW_Line& line) override {
            if (line.handle == 0x32u) {
                ordinaryLineSeen = true;
                ordinaryLineReactors = line.reactorHandles;
                ordinaryLineXDictionary = line.xDictHandle;
                ordinaryLineHasColor = line.hasDwgAcDbColorHandle();
                ordinaryLineColor = line.dwgAcDbColorHandle();
                ordinaryLineLayer = line.dwgLayerHandle();
                ordinaryLineLinetype = line.dwgLinetypeHandle();
            }
            dx_iface::addLine(line);
        }
        void addText(const DRW_Text& text) override {
            rtext += dynamic_cast<const DRW_RText*>(&text) != nullptr;
            arcText += dynamic_cast<const DRW_ArcAlignedText*>(&text) != nullptr;
        }
        void addMPolygon(const DRW_MPolygon*) override { ++mpolygon; }
        void addNamedObjectDictionary(const DRW_Dictionary& dictionary) override {
            ++roots;
            dx_iface::addNamedObjectDictionary(dictionary);
        }
        std::array<int, 4> values{{-1, -1, -1, -1}};
        std::size_t headers{0};
        std::size_t roots{0};
        std::size_t rtext{0}, arcText{0}, mpolygon{0};
        bool ordinaryLineSeen{false};
        std::vector<std::uint32_t> ordinaryLineReactors;
        std::uint32_t ordinaryLineXDictionary{0};
        bool ordinaryLineHasColor{false};
        std::uint32_t ordinaryLineColor{0};
        std::uint32_t ordinaryLineLayer{0};
        std::uint32_t ordinaryLineLinetype{0};
        dx_data data;
    };
    struct Row {
        const char* name;
        std::size_t frames;
        std::array<int, 4> values;
        bool compatible;
    };
    const std::array<Row, 4> rows{{
        {"rtext_arctext.dwg", 267u, {{2, 4, 4, 2}}, true},
        {"mpolygon_solid.dwg", 95u, {{2, 0, 4, 4}}, true},
        {"large_radial.dwg", 110u, {{2, 0, 4, 4}}, true},
        {"ordinary_enc_AC1027.dwg", 26u, {{2, 0, 4, 4}}, false}
    }};
    for (const auto& row : rows) {
        const auto path = (std::filesystem::path(LIBDXFRW_READER_FIXTURE_DIR) / row.name).string();
        dwgRW reader(path.c_str());
        Sink sink;
        const bool read = reader.read(&sink, false);
        const auto observations = reader.getReadObservations();
        t.expect(read && reader.getError() == DRW::BAD_NONE && sink.headers == 1u
                     && sink.values == row.values,
                 "tracked HEADER exact public fields: " + std::string(row.name));
        t.expect(observations.frames.status == DRW_DwgFrameCoverageStatus::FinalizedComplete
                     && observations.frames.sourceFrames == row.frames,
                 "tracked physical frame accounting (not semantic qualification): " + std::string(row.name));
        const auto root = sink.data.headerC.dwgNamedObjectDictionaryReference();
        t.expect(root.has_value() && root->ref64 == (row.compatible ? 12u : 0u)
                     && sink.roots == (row.compatible ? 1u : 0u)
                     && sink.data.hasNamedObjectDictionary == row.compatible,
                 "DWG root identity follows the source HEADER, not handle/order guessing");
        if (std::string(row.name) == "ordinary_enc_AC1027.dwg") {
            t.expect(sink.ordinaryLineSeen
                         && sink.ordinaryLineReactors
                             == std::vector<std::uint32_t>{0x36u, 0x37u}
                         && sink.ordinaryLineXDictionary == 0x38u
                         && sink.ordinaryLineHasColor
                         && sink.ordinaryLineColor == 0x35u
                         && sink.ordinaryLineLayer == 0x12u
                         && sink.ordinaryLineLinetype == 0x10u,
                     "tracked AC1027 ENC handle slots map in ODA common-handle order");
        }
        if (row.compatible && root) {
            t.expect(root->code == DRW::DwgHardOwnership
                         && sink.data.namedObjectDictionary.handle == root->ref64
                         && sink.data.namedObjectDictionary.hasCompleteDwgEntries()
                         && std::none_of(sink.data.dictionaries.begin(), sink.data.dictionaries.end(),
                                [&root](const DRW_Dictionary& dictionary) {
                                    return dictionary.handle == root->ref64;
                                }),
                     "validated DWG NOD is published once on its explicit root path");
            DRW_Header copy(sink.data.headerC);
            DRW_Header moved(std::move(copy));
            DRW_Header assigned;
            assigned = moved;
            const auto movedRoot = moved.dwgNamedObjectDictionaryReference();
            const auto assignedRoot = assigned.dwgNamedObjectDictionaryReference();
            t.expect(!copy.dwgNamedObjectDictionaryReference()
                         && movedRoot && movedRoot->ref64 == root->ref64
                         && assignedRoot && assignedRoot->ref64 == root->ref64,
                     "DWG root-reference copies/moves own the captured value after HEADER delivery");
        }
        std::size_t layouts = 0, tails = 0;
        for (std::size_t i = 0; i < observations.integrity.retained; ++i) {
            const auto& diagnostic = observations.integrity.rows[i];
            layouts += diagnostic.kind == DwgIntegrityCheckKind::HeaderSectionCompatibility;
            tails += diagnostic.kind == DwgIntegrityCheckKind::HeaderSectionUnclaimedData;
        }
        t.expect(layouts == (row.compatible ? 1u : 0u)
                     && tails == (row.compatible ? 1u : 0u),
                 "tracked HEADER compatibility evidence survives facade snapshot");
        t.expect(sink.data.visualStyles.size() == (row.compatible ? 24u : 0u),
                 "tracked VISUALSTYLE source cardinality survives bounded decoding");
        for (const auto& style : sink.data.visualStyles) {
            const auto& metadata = style.m_body.m_encoding;
            t.expect(style.m_bodyDecoded && metadata.companionCount == 58u
                         && metadata.colorCount == 8u && metadata.hasSourceIsolines,
                     "tracked modern VISUALSTYLE publishes complete source metadata");
            if (style.desc == "Flat") {
                t.expect(metadata.colors[0].rawIndex == 0u
                             && metadata.colors[0].rawRgb == 0xC2FFFFFFu
                             && metadata.colors[2].rawRgb == 0xC8000000u
                             && metadata.colors[5].rawRgb == 0xC2000000u
                             && metadata.companions[51] == 0u
                             && metadata.companions[52] == 0u
                             && style.m_body.faceMonoColor == 256
                             && style.m_body.edgeObscuredColor == 256,
                         "tracked Flat style retains RGB white/black/C8 and source operation zeros");
            }
        }
        if (std::string(row.name) == "rtext_arctext.dwg")
            t.expect(sink.rtext == 1u && sink.arcText == 1u,
                     "tracked RTEXT/ARCTEXT concrete callbacks survive HEADER admission");
        if (std::string(row.name) == "mpolygon_solid.dwg")
            t.expect(sink.mpolygon == 1u, "tracked MPOLYGON callback survives HEADER admission");
    }
}

template<class Writer>
void testHeaderWriterSealing(TestContext& t, const std::string& version) {
    for (const std::uint32_t suppliedSeed : {0u, 0x12345678u}) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        header.setHandSeed(suppliedSeed);
        Writer writer(&stream, &header);
        writer.reserveHandle(0x7000u);
        const auto label = version + " seed=" + std::to_string(suppliedSeed);
        const bool prepared = writer.prepareDwgClassManifest()
            && writer.writeFileHeaderStub();
        t.expect(prepared, "HEADER writer preparation: " + label);
        if (!prepared) continue;
        const auto start = writer.buffer().size();
        if (!writer.writeDwgHeader()) {
            t.expect(false, "HEADER writer emission: " + label);
            continue;
        }
        const auto sectionSize = writer.buffer().size() - start;
        if (version != "AC1015" && version != "AC1018") {
            // ODA §9: independently walk the emitted HEADER handle stream to
            // ACAD_GROUP and its two following dictionary fields.
            const std::size_t sizeWord = start
                + (version == "AC1027" || version == "AC1032" ? 24u : 20u);
            const auto& source = writer.buffer();
            dwgBuffer headerBytes(const_cast<std::uint8_t*>(source.data()), source.size());
            const bool positioned = headerBytes.setPosition(sizeWord);
            const std::uint64_t handlesBit = sizeWord * 8u + headerBytes.getRawLong32();
            const bool handlePositioned = positioned && headerBytes.isGood()
                && headerBytes.setPosition(handlesBit / 8u);
            if (handlePositioned) headerBytes.setBitPos(handlesBit & 7u);
            for (unsigned i = 0; i < 29u && headerBytes.isGood(); ++i)
                (void)headerBytes.getHandle();
            const dwgHandle group = headerBytes.getHandle();
            const dwgHandle mline = headerBytes.getHandle();
            const dwgHandle nod = headerBytes.getHandle();
            t.expect(handlePositioned && headerBytes.isGood()
                         && group.code == DRW::DwgHardPointer
                         && group.ref == DRW::DwgAcadGroupDictionaryHandle
                         && mline.code == DRW::DwgHardPointer && mline.ref == 0u
                         && nod.code == DRW::DwgHardOwnership
                         && nod.ref == DRW::DwgNamedObjectsDictionaryHandle,
                     "HEADER links emitted GROUP dictionary with following handles aligned: " + label);
        }
        const auto crcOffset = start + sectionSize - 18u;
        const auto storedCrc = [&writer, crcOffset]() {
            return std::uint16_t(writer.buffer()[crcOffset])
                | (std::uint16_t(writer.buffer()[crcOffset + 1u]) << 8u);
        };
        t.expect(storedCrc() == headerTestCrc(writer.buffer(), start + 16u, crcOffset),
                 "initial HEADER CRC matches independent bitwise projection: " + label);
        DRW_Line line;
        line.basePoint = DRW_Coord(1, 2, 3);
        line.secPoint = DRW_Coord(4, 5, 6);
        const bool objects = writer.writeDwgClasses() && writer.writeDwgObjects()
            && writer.encodeEntity(&line) && writer.emitDeferredBlockControl();
        t.expect(objects, "HEADER writer following-record preparation: " + label);
        if (!objects) continue;
        // An unemitted reservation must also contribute to the high-water
        // seed; maxEmittedHandle+1 alone is not the complete existing policy.
        writer.reserveHandle(0x9000u);
        std::uint32_t maxHandle = 0;
        t.expect(writer.validateEmittedHandleMap(maxHandle), "HEADER writer handle map: " + label);
        const auto before = writer.buffer();
        t.expect(writer.finalizeHeaderHandseed(), "final HANDSEED patch: " + label);
        const auto finalSeed = header.getHandSeed();
        t.expect(finalSeed > maxHandle && finalSeed >= writer.highWaterHandle()
                     && (suppliedSeed == 0u || finalSeed == suppliedSeed),
                 "HANDSEED retains supplied/high-water bounds: " + label);
        t.expect(storedCrc() == headerTestCrc(writer.buffer(), start + 16u, crcOffset),
                 "final HEADER CRC matches independent bitwise projection: " + label);
        const std::size_t dataPrefix = version == "AC1015" || version == "AC1018"
            ? 20u : version == "AC1027" || version == "AC1032" ? 28u : 24u;
        const auto patchBit = (start + dataPrefix) * 8u + header.dwgHandseedBitOffset();
        const auto currentBits = DwgHeaderCurrentTestAccess::offsets(writer);
        bool otherBitsExact = before.size() == writer.buffer().size();
        for (std::size_t byte = 0; otherBitsExact && byte < before.size(); ++byte) {
            const auto changed = std::uint8_t(before[byte] ^ writer.buffer()[byte]);
            for (unsigned int bit = 0; bit < 8u; ++bit) {
                const auto at = byte * 8u + bit;
                if (at >= patchBit && at < patchBit + 32u) continue;
                if (std::any_of(currentBits.begin(), currentBits.end(),
                        [at](std::uint32_t startBit) {
                            return at >= startBit && at < startBit + 32u;
                        })) continue;
                if (byte >= crcOffset && byte < crcOffset + 2u) continue;
                if ((changed & (1u << (7u - bit))) != 0u) otherBitsExact = false;
            }
        }
        t.expect(otherBitsExact,
                 "only HEADER reference/HANDSEED bits and CRC change: " + label);
        const auto once = writer.buffer();
        t.expect(writer.finalizeHeaderHandseed() && writer.buffer() == once,
                 "HANDSEED patch/reseal is idempotent, not container finalization: " + label);
        t.expect(output.str().empty(), "HANDSEED finalization publishes no file prefix: " + label);
        const bool published = writer.writeDwgHandles() && writer.writeSecondHeader()
            && writer.finalize();
        t.expect(published, "sealed HEADER container publication: " + label);
        if (!published) continue;
        const auto file = output.str();
        std::vector<std::uint8_t> bytes(file.begin(), file.end());
        HeaderPublicationSink sink;
        dwgRW reader("");
        t.expect(reader.readBuffer(bytes.data(), bytes.size(), &sink, false)
                     && sink.headers == 1u && sink.handseed == finalSeed
                     && sink.lines == 1u && sink.lineEnd.x == 4
                     && sink.lineEnd.y == 5 && sink.lineEnd.z == 6,
                 "sealed complete file retains HEADER and following LINE: " + label);
        const auto diagnostics = reader.getIntegrityDiagnostics();
        t.expect(std::none_of(diagnostics.begin(), diagnostics.end(), [](const auto& entry) {
                     return entry.kind == DwgIntegrityCheckKind::HeaderSectionCrc;
                 }), "clean writer needs no HEADER CRC warning: " + label);
    }
}
}
