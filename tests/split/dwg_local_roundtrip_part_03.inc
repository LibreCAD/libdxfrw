namespace {
bool runDwgGroupDictionaryControls(
    const std::filesystem::path& parent) {
    using Scenario = DwgGroupDictionaryProbe::Scenario;
    const auto scratch = parent / ("libdxfrw-group-dictionary-"
        + std::to_string(std::chrono::steady_clock::now()
                             .time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error) || error)
        return false;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{scratch};

    struct Case {
        Scenario scenario;
        const char* file;
        const char* label;
        bool succeeds;
    };
    const std::array<Case, 12> cases{{
        {Scenario::Empty, "empty.dwg", "zero-GROUP dictionary", true},
        {Scenario::Valid, "valid.dwg", "one-GROUP graph and following sentinel", true},
        {Scenario::EmptyDescription, "empty-description.dwg", "named GROUP with empty description", true},
        {Scenario::ManyGroups, "many-groups.dwg", "ordered 128-GROUP dictionary and frames", true},
        {Scenario::DirectNodAlias, "direct-nod-alias.dwg", "direct NOD alias", false},
        {Scenario::DirectNodAliasBeforeGroup, "direct-nod-alias-first.dwg", "direct NOD alias registered first", false},
        {Scenario::DuplicateKey, "duplicate-key.dwg", "case-folded duplicate GROUP key", false},
        {Scenario::UnregisteredFrame, "unregistered-frame.dwg", "unregistered GROUP frame", false},
        {Scenario::MissingFrame, "missing-frame.dwg", "registered GROUP without frame", false},
        {Scenario::DuplicateEmission, "duplicate-emission.dwg", "duplicate GROUP frame", false},
        {Scenario::WrongParent, "wrong-parent.dwg", "wrong GROUP owner", false},
        {Scenario::MissingMember, "missing-member.dwg", "missing GROUP member", false},
    }};

    const std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    int failures = 0;
    for (const DRW::Version version : versions) {
      for (const Case& test : cases) {
        if (!test.succeeds && version != DRW::AC1024)
            continue;
        const std::filesystem::path output = scratch
            / (std::string(test.file) + "-"
               + std::to_string(static_cast<int>(version)) + ".dwg");
        dwgRW writer(output.string().c_str());
        DwgGroupDictionaryProbe source(&writer, test.scenario);
        const bool writeOk = writer.write(&source, version, true);
        expect(writeOk == test.succeeds, test.label, failures);

        if (test.scenario == Scenario::DirectNodAlias)
            expect(source.registeredGroup() && source.rejectedDirectNodAlias(),
                   "GROUP handle cannot be registered directly under NOD", failures);
        else if (test.scenario == Scenario::DirectNodAliasBeforeGroup)
            expect(source.rejectedGroupAfterDirectNodAlias(),
                   "GROUP registration rejects an earlier direct-NOD alias", failures);
        else if (test.scenario == Scenario::DuplicateKey)
            expect(source.registeredGroup() && source.rejectedDuplicateKey(),
                   "GROUP dictionary rejects case-folded duplicate keys", failures);
        else if (test.scenario == Scenario::UnregisteredFrame)
            expect(!source.registeredGroup() && !source.firstGroupWrite(),
                   "GROUP writer refuses an unregistered frame", failures);
        else if (test.scenario == Scenario::MissingFrame)
            expect(source.registeredGroup() && !source.firstGroupWrite(),
                   "final writer validation refuses a registered missing frame", failures);
        else if (test.scenario == Scenario::DuplicateEmission)
            expect(source.registeredGroup() && source.firstGroupWrite()
                       && source.rejectedDuplicateEmission(),
                   "GROUP writer refuses duplicate frame emission", failures);
        else if (test.scenario == Scenario::WrongParent
                 || test.scenario == Scenario::MissingMember)
            expect(source.registeredGroup() && !source.firstGroupWrite(),
                   test.label, failures);

        if (!test.succeeds) {
            if (test.scenario == Scenario::MissingFrame) {
                std::error_code statusError;
                const bool present = std::filesystem::exists(output, statusError);
                const auto outputSize = present && !statusError
                    ? std::filesystem::file_size(output, statusError) : 0u;
                expect(!statusError && outputSize == 0u,
                       "failed GROUP graph publishes no DWG bytes", failures);
                DwgGroupDictionaryProbe retry(&writer, Scenario::Valid);
                const bool retried = writer.write(&retry, version, true);
                DwgGroupDictionaryProbe retryReader(nullptr, Scenario::Valid);
                dwgRW readRetry(output.string().c_str());
                const bool readRetried = retried && readRetry.read(&retryReader, false);
                expect(readRetried && retryReader.groupDictionarySeen()
                           && retryReader.generatedDictionaryExtensionsMatch(version)
                           && retryReader.groupSeen() && retryReader.followingSeen(),
                       "same writer retries after GROUP failure with correct dictionary flags and following objects", failures);
            }
            continue;
        }
        expect(source.wroteLine() && source.wroteSecondLine(),
               "generated GROUP control emits both ordered member entities",
               failures);
        if (test.scenario == Scenario::Valid || test.scenario == Scenario::EmptyDescription)
            expect(source.firstGroupWrite() && source.wroteFollowing(),
                   "generated GROUP and following object both emit", failures);
        if (test.scenario == Scenario::ManyGroups)
            expect(source.manyGroupsWritten(),
                   "generated GROUP writer emits all 128 registered frames in order",
                   failures);

        dwgRW reader(output.string().c_str());
        DwgGroupDictionaryProbe destination(nullptr, test.scenario);
        const bool readOk = reader.read(&destination, false);
        expect(readOk && destination.groupDictionarySeen(),
               test.label, failures);
        expect(readOk && destination.generatedDictionaryExtensionsMatch(version),
               "generated NOD and GROUP dictionaries encode missing extension state", failures);
        if (test.scenario == Scenario::Valid || test.scenario == Scenario::EmptyDescription) {
            expect(destination.groupSeen() && destination.followingSeen(),
                   "reader preserves GROUP description separately from dictionary key, owner, flags, members and sentinel",
                   failures);
        } else if (test.scenario == Scenario::ManyGroups) {
            expect(destination.manyGroupsSeen(),
                   "reader preserves all 128 GROUP handles, names, owners, members, and callback order",
                   failures);
            dx_data importedMany;
            dx_iface manyReader;
            bool manyMatch = manyReader.fileImport(output.string(), &importedMany, false)
                && !importedMany.groupCaptureFailed && !importedMany.groupNameResolutionFailed
                && importedMany.groups.size() == DwgGroupDictionaryProbe::kManyGroupCount;
            std::size_t index = 0;
            for (const auto& group : importedMany.groups) {
                manyMatch = manyMatch
                    && group.name == DwgGroupDictionaryProbe::manyGroupName(static_cast<std::uint32_t>(index))
                    && group.m_description.empty()
                    && group.parentHandle == DRW::DwgAcadGroupDictionaryHandle
                    && group.m_entityHandles == std::vector<std::uint32_t>{
                        DwgGroupDictionaryProbe::kLineHandle, DwgGroupDictionaryProbe::kSecondLineHandle};
                ++index;
            }
            expect(manyMatch, "Facade resolves all 128 dictionary keys without inventing GROUP descriptions", failures);
            expect(!importedMany.hasStandardDwgObjectCaptureFailure()
                       && !importedMany.hasStandardDwgObjectPayloadFailure()
                       && importedMany.dwgReadOutcome.standardObjectFramesCaptured == 130u
                       && importedMany.dwgReadOutcome.standardObjectSourceReceiptsMatched == 130u
                       && importedMany.dwgReadOutcome.standardObjectTypedPayloadsMatched == 130u,
                   "All 128 GROUP sources and their two dictionary frames have bounded matching receipts",
                   failures);
        }
        if (test.scenario == Scenario::Valid || test.scenario == Scenario::EmptyDescription) {
            const std::string expectedDescription = test.scenario == Scenario::EmptyDescription
                ? "" : "GROUP_DESCRIPTION_IS_DISTINCT";
            const auto graphMatches = [&expectedDescription](const dx_data& data) {
                if (data.groups.size() != 1u || data.groupCaptureFailed
                    || data.groupNameResolutionFailed || !data.hasNamedObjectDictionary)
                    return false;
                const auto& group = data.groups.front();
                if (group.name != "FAST_GROUP_KEY" || group.m_description != expectedDescription
                    || group.m_isUnnamed || !group.m_selectable
                    || group.m_entityHandles.size() != 2u || data.mBlock->ent.size() != 2u)
                    return false;
                auto entity = data.mBlock->ent.begin();
                for (const auto handle : group.m_entityHandles) {
                    if (entity == data.mBlock->ent.end() || (*entity)->handle != handle)
                        return false;
                    ++entity;
                }
                const auto root = std::find_if(data.namedObjectDictionary.m_entries.begin(),
                    data.namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) { return entry.m_name == "ACAD_GROUP"; });
                if (root == data.namedObjectDictionary.m_entries.end())
                    return false;
                const auto dictionary = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
                    [&root](const DRW_Dictionary& value) { return value.handle == root->m_handle; });
                return dictionary != data.dictionaries.end()
                    && dictionary->parentHandle == data.namedObjectDictionary.handle
                    && dictionary->handle == group.parentHandle
                    && dictionary->m_entries.size() == 1u
                    && dictionary->m_entries.front().m_name == group.name
                    && dictionary->m_entries.front().m_handle == group.handle;
            };
            dx_data imported;
            dx_iface importer;
            const bool importedOk = importer.fileImport(output.string(), &imported, false);
            expect(!imported.hasStandardDwgObjectCaptureFailure()
                       && !imported.hasStandardDwgObjectPayloadFailure()
                       && imported.dwgReadOutcome.standardObjectFramesCaptured == 4u
                       && imported.dwgReadOutcome.standardObjectSourceReceiptsMatched == 4u
                       && imported.dwgReadOutcome.standardObjectTypedPayloadsMatched == 4u
                       && imported.dwgReadOutcome.standardObjectOpaquePayloadsMatched == 0u,
                   "DICTIONARY/GROUP/XRECORD raw frames retain source-bound publication and membership receipts",
                   failures);
            expect(importedOk && graphMatches(imported),
                   "DWG facade resolves dictionary identity while retaining independent GROUP description",
                   failures);
            if (!importedOk || !graphMatches(imported))
                continue;
            for (const bool binary : {false, true}) {
                const auto dxf = scratch / (output.filename().string()
                    + (binary ? "-binary.dxf" : "-ascii.dxf"));
                DwgGroupObjectIdentityExportProbe exporter;
                // Four companions correlate to typed payloads, but complete
                // output handoff remains unqualified: the following XRECORD
                // is orphaned. Identity evidence must not waive output policy.
                // Test that refusal first, then the existing explicit bounded
                // partial route; the latter proves this GROUP projection only.
                const std::string sentinel = "GROUP_STRICT_DESTINATION_UNCHANGED";
                { std::ofstream prior(dxf, std::ios::binary); prior << sentinel; }
                const bool strictRefused = !exporter.fileExport(dxf.string(), DRW::AC1032,
                    binary, &imported, false, true);
                std::ifstream retained(dxf, std::ios::binary);
                const std::string retainedBytes((std::istreambuf_iterator<char>(retained)),
                                                 std::istreambuf_iterator<char>());
                retained.close();
                expect(imported.dwgReadOutcome.opaqueViewCallbacks
                           > imported.dwgReadOutcome.opaqueFramesRetainedByAdapter
                           && strictRefused && retainedBytes == sentinel,
                       "Incomplete generic raw capture keeps strict conversion refused without replacing destination",
                       failures);
                if (version == DRW::AC1027) {
                    const bool partialRefused = !exporter.fileExport(
                        dxf.string(), DRW::AC1032, binary, &imported, false, true,
                        dx_dxfSourceTextPolicy::Compatible,
                        DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible,
                        dx_dwgReadCompletenessPolicy::AllowPartial);
                    std::ifstream partialRetained(dxf, std::ios::binary);
                    const std::string partialBytes(
                        (std::istreambuf_iterator<char>(partialRetained)),
                        std::istreambuf_iterator<char>());
                    expect(partialRefused && partialBytes == sentinel,
                           "AC1027 source-reference guard remains atomic in explicit partial mode",
                           failures);
                    expect(graphMatches(imported),
                           "AC1027 GROUP refusal leaves the source graph unchanged", failures);
                    continue;
                }
                const bool exported = exporter.fileExport(dxf.string(), DRW::AC1032,
                    binary, &imported, false, true, dx_dxfSourceTextPolicy::Compatible,
                    DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible,
                    dx_dwgReadCompletenessPolicy::AllowPartial);
                expect(exported && exporter.checked,
                       "Explicit partial GROUP projection verifies actual NOD/dictionary/GROUP identities and no orphan XRECORD emission",
                       failures);
                expect(graphMatches(imported), "GROUP export preserves the source graph for a subsequent encoding", failures);
                if (!exported) {
                    std::cerr << "GROUP projection version=" << static_cast<int>(version)
                              << " binary=" << binary << " sourceMemberHandles=";
                    for (const auto handle : imported.groups.front().m_entityHandles)
                        std::cerr << handle << ',';
                    std::cerr << " sourceEntityHandles=";
                    for (const auto* entity : imported.mBlock->ent)
                        std::cerr << entity->handle << ',';
                    std::cerr << '\n';
                }
                if (!exported)
                    continue;
                dx_data roundtrip;
                dx_iface dxfReader;
                expect(dxfReader.fileImport(dxf.string(), &roundtrip, false)
                           && graphMatches(roundtrip),
                       "DWG-to-DXF preserves dictionary key, description, flags and ordered member edges",
                       failures);
            }
            if (version == DRW::AC1021 && test.scenario == Scenario::Valid) {
                using Fault = GroupIdentityFaultAdapter::Fault;
                const std::array<Fault, 5> faults{{Fault::Name, Fault::Owner,
                    Fault::DuplicateRoot, Fault::DictionaryTarget, Fault::DuplicateKey}};
                for (const auto fault : faults) {
                    for (const bool binary : {false, true}) {
                        GroupIdentityFaultAdapter faulted(fault);
                        dx_data invalid;
                        expect(faulted.fileImport(output.string(), &invalid, false)
                                   && invalid.groupNameResolutionFailed,
                               "Invalid DWG GROUP identity is diagnosed after a bounded read", failures);
                        const auto rejected = scratch / ("invalid-group-"
                            + std::to_string(static_cast<int>(fault))
                            + (binary ? "-binary.dxf" : "-ascii.dxf"));
                        const std::string sentinel = "GROUP_IDENTITY_REFUSAL_SENTINEL";
                        { std::ofstream prior(rejected, std::ios::binary); prior << sentinel; }
                        dx_iface exporter;
                        for (const auto policy : {dx_dwgReadCompletenessPolicy::RequireComplete,
                                                  dx_dwgReadCompletenessPolicy::AllowPartial}) {
                            const bool refused = !exporter.fileExport(rejected.string(), DRW::AC1032,
                                binary, &invalid, false, true, dx_dxfSourceTextPolicy::Compatible,
                                DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible, policy);
                            std::ifstream prior(rejected, std::ios::binary);
                            const std::string bytes((std::istreambuf_iterator<char>(prior)),
                                                     std::istreambuf_iterator<char>());
                            expect(refused && bytes == sentinel,
                                   "Complete and explicit-partial modes both refuse ambiguous GROUP graphs atomically",
                                   failures);
                        }
                        faulted.clearFault();
                        dx_data corrected;
                        expect(faulted.fileImport(output.string(), &corrected, false)
                                   && graphMatches(corrected),
                               "Same adapter accepts a corrected fresh-data DWG retry", failures);
                        const bool written = exporter.fileExport(rejected.string(), DRW::AC1032,
                            binary, &corrected, false, true, dx_dxfSourceTextPolicy::Compatible,
                            DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible,
                            dx_dwgReadCompletenessPolicy::AllowPartial);
                        dx_data retry;
                        dx_iface retryReader;
                        expect(written && graphMatches(corrected)
                                   && retryReader.fileImport(rejected.string(), &retry, false)
                                   && graphMatches(retry),
                               "Corrected GROUP retry preserves source identity and full GROUP DXF projection", failures);
                    }
                }
                using CaptureFault = StandardDwgCaptureFaultAdapter::Fault;
                for (const auto fault : {CaptureFault::MissingPublication,
                        CaptureFault::MissingMembership, CaptureFault::DuplicateRaw,
                        CaptureFault::WrongSource, CaptureFault::Description,
                        CaptureFault::MemberOrder, CaptureFault::CommonOwner,
                        CaptureFault::DictionaryKey, CaptureFault::DictionaryFlags,
                        CaptureFault::XRecordValue, CaptureFault::MissingTyped,
                        CaptureFault::CorruptRaw}) {
                    for (const bool binary : {false, true}) {
                        StandardDwgCaptureFaultAdapter faulted(fault);
                        dx_data invalid;
                        expect(faulted.fileImport(output.string(), &invalid, false)
                                   && (invalid.hasStandardDwgObjectCaptureFailure()
                                       || invalid.hasStandardDwgObjectPayloadFailure())
                                   && (fault <= CaptureFault::WrongSource
                                       ? invalid.hasStandardDwgObjectCaptureFailure()
                                       : invalid.hasStandardDwgObjectPayloadFailure()),
                               "Source callback faults and raw/typed divergence fail their distinct validation lanes",
                               failures);
                        const auto rejected = scratch / ("invalid-source-capture-"
                            + std::to_string(static_cast<int>(fault))
                            + (binary ? "-binary.dxf" : "-ascii.dxf"));
                        const std::string sentinel = "STANDARD_DWG_SOURCE_CAPTURE_REFUSAL";
                        { std::ofstream prior(rejected, std::ios::binary); prior << sentinel; }
                        dx_iface exporter;
                        for (const auto policy : {dx_dwgReadCompletenessPolicy::RequireComplete,
                                                  dx_dwgReadCompletenessPolicy::AllowPartial}) {
                            const bool refused = !exporter.fileExport(rejected.string(), DRW::AC1032,
                                binary, &invalid, false, true, dx_dxfSourceTextPolicy::Compatible,
                                DRW::DxfTextWritePolicy::Compatible,
                                dx_dxfProxyGraphicsPolicy::Compatible, policy);
                            std::ifstream prior(rejected, std::ios::binary);
                            const std::string bytes((std::istreambuf_iterator<char>(prior)),
                                                     std::istreambuf_iterator<char>());
                            expect(refused && bytes == sentinel,
                                   "Incomplete standard-object source capture refuses both policies without replacing destination",
                                   failures);
                        }
                        faulted.clearFault();
                        dx_data corrected;
                        expect(faulted.fileImport(output.string(), &corrected, false)
                                   && !corrected.hasStandardDwgObjectCaptureFailure()
                                   && !corrected.hasStandardDwgObjectPayloadFailure()
                                   && corrected.dwgReadOutcome.standardObjectSourceReceiptsMatched == 4u
                                   && corrected.dwgReadOutcome.standardObjectTypedPayloadsMatched == 4u
                                   && graphMatches(corrected),
                               "Same adapter with fresh data recovers complete source capture after callback faults",
                               failures);
                        const bool written = exporter.fileExport(rejected.string(), DRW::AC1032,
                            binary, &corrected, false, true, dx_dxfSourceTextPolicy::Compatible,
                            DRW::DxfTextWritePolicy::Compatible,
                            dx_dxfProxyGraphicsPolicy::Compatible,
                            dx_dwgReadCompletenessPolicy::AllowPartial);
                        dx_data retry;
                        dx_iface retryReader;
                        expect(written && retryReader.fileImport(rejected.string(), &retry, false)
                                   && graphMatches(corrected) && graphMatches(retry),
                               "Corrected source-capture retry retains the existing explicit-partial GROUP projection",
                               failures);
                    }
                }
            }
        }
      }
    }
    return failures == 0;
}

bool runStandardDwgSourceBaselineControls(const std::filesystem::path& parent) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const auto scratch = parent / ("libdxfrw-source-baseline-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error) || error)
        return false;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{scratch};
    const auto sourcePath = scratch / "source.dwg";
    dwgRW codec(sourcePath.string().c_str());
    DwgGroupDictionaryProbe source(&codec, DwgGroupDictionaryProbe::Scenario::Valid);
    if (!codec.write(&source, DRW::AC1021, true))
        return false;
    dx_data data;
    dx_iface importer;
    if (!importer.fileImport(sourcePath.string(), &data, false)
        || data.groups.size() != 1u || data.dictionaries.size() != 1u
        || data.xRecords.size() != 1u || !Access::unchanged(importer))
        return false;
    const auto nod = data.namedObjectDictionary;
    const auto dictionary = data.dictionaries.front();
    const auto group = data.groups.front();
    const auto xrecord = data.xRecords.front();
    const auto restore = [&]() {
        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary = nod;
        data.dictionaries.clear(); data.dictionaries.push_back(dictionary);
        data.groups.clear(); data.groups.push_back(group);
        data.xRecords.clear(); data.xRecords.push_back(xrecord);
    };
    const std::vector<std::function<void()>> edits{
        [&]() { data.hasNamedObjectDictionary = false; },
        [&]() { ++data.namedObjectDictionary.handle; },
        [&]() { ++data.namedObjectDictionary.cloning; },
        [&]() { data.namedObjectDictionary.m_entries.clear(); },
        [&]() { data.namedObjectDictionary.m_entries.front().m_name += "_EDIT"; },
        [&]() { ++data.namedObjectDictionary.m_entries.front().m_handle; },
        [&]() { data.namedObjectDictionary.m_entries.front().m_dxfHandleCode
            = DRW_Dictionary::Entry::DxfHandleCode::HardOwner; },
        [&]() { data.dictionaries.clear(); },
        [&]() { data.dictionaries.push_back(dictionary); },
        [&]() { ++data.dictionaries.front().parentHandle; },
        [&]() { ++data.dictionaries.front().hardOwner; },
        [&]() { data.dictionaries.front().m_entries.front().m_name = "RENAMED"; },
        [&]() { data.dictionaries.front().m_entries.front().m_handle = 0u; },
        [&]() { data.groups.clear(); },
        [&]() { data.groups.push_back(group); },
        [&]() { data.groups.front().name = "RENAMED_GROUP"; },
        [&]() { data.groups.front().m_description = "CHANGED_DESCRIPTION"; },
        [&]() { data.groups.front().m_selectable ^= 1; },
        [&]() { data.groups.front().m_isUnnamed ^= 1; },
        [&]() { data.groups.front().m_entityHandles.pop_back(); },
        [&]() { std::reverse(data.groups.front().m_entityHandles.begin(),
                            data.groups.front().m_entityHandles.end()); },
        [&]() { data.xRecords.clear(); },
        [&]() { data.xRecords.push_back(xrecord); },
        [&]() { data.xRecords.front().m_values.front().addString(1, "CHANGED_VALUE"); },
        [&]() { data.xRecords.front().m_dataEntries.front().addString(1, "CHANGED_VALUE"); },
        [&]() { data.groups.front().appData.push_back({DRW_Variant(1000, "EXTRA")}); },
        [&]() { data.groups.front().extData.push_back(new DRW_Variant(1000, "EXTRA")); },
        [&]() { data.groups.front().reactorHandles.push_back(0x123u); },
        [&]() { data.groups.front().xDictHandle = 0x123u; },
    };
    int failures = 0;
    for (const auto& edit : edits) {
        restore(); edit();
        expect(!Access::unchanged(importer) && !data.hasStandardDwgObjectPayloadFailure(),
               "Current-model edit/deletion/alias cannot reuse source evidence or poison corrected retry", failures);
        restore();
        expect(Access::unchanged(importer), "Restored source values recover admission without recapture", failures);
    }
    class LateEdit final : public dx_iface {
    public:
        bool edit{false};
        bool called{false};
        void writeObjects() override {
            dx_iface::writeObjects();
            called = true;
            if (edit)
                cData->xRecords.front().m_values.front().addString(1, "LATE_EDIT");
        }
    } exporter;
    const auto write = [&](const std::filesystem::path& output, bool binary) {
        return exporter.fileExport(output.string(), DRW::AC1032, binary, &data, false, true,
            dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
    };
    for (const bool binary : {false, true}) {
        const auto output = scratch / (binary ? "binary.dxf" : "ascii.dxf");
        const std::string sentinel = "SOURCE_BASELINE_DESTINATION_UNCHANGED";
        { std::ofstream prior(output, std::ios::binary); prior << sentinel; }
        restore();
        data.xRecords.front().m_values.front().addString(1, "EARLY_EDIT");
        exporter.called = false;
        const bool early = write(output, binary);
        expect(!early && !exporter.called, "Changed source refuses before output callbacks", failures);
        restore();
        exporter.edit = true;
        const bool late = write(output, binary);
        std::ifstream prior(output, std::ios::binary);
        const std::string retained((std::istreambuf_iterator<char>(prior)), std::istreambuf_iterator<char>());
        prior.close();
        expect(!late && exporter.called && retained == sentinel && Access::output(exporter, 0u, false),
               "Late source mutation vetoes atomic publication and preserves destination", failures);
        restore();
        exporter.edit = false;
        expect(write(output, binary) && Access::unchanged(importer)
                   && Access::output(exporter, 3u, true)
                   && data.dwgReadOutcome.opaqueFramesRetainedByAdapter == 0u,
               "Same-adapter retry restores borrowed GROUP state without qualifying strict retention", failures);
    }
    std::cout << "Standard DWG source baseline edits=" << edits.size()
              << " encoding/refusal/retry cells=2\n";
    return failures == 0;
}

bool runStandardDwgGroupMetadataControls(const std::filesystem::path& parent) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    using Source = DwgGroupDictionaryProbe;
    const auto scratch = parent / ("libdxfrw-group-metadata-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error) || error) return false;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } cleanup{scratch};
    int failures = 0;
    unsigned cells = 0, graphRefusals = 0, outputRefusals = 0, resourceRefusals = 0;
    class Exporter final : public dx_iface {
    public:
        unsigned fault{0};
        bool injected{false};
        bool finalizeDxfWrite() override {
            if (fault != 0u) {
                injected = Access::redirectExtensionProof(*this, Source::kGroupHandle, fault);
                if (!injected) return false;
            }
            return dx_iface::finalizeDxfWrite();
        }
    };
    for (const auto version : {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        const auto native = scratch / (std::to_string(static_cast<int>(version)) + ".dwg");
        dwgRW writer(native.string().c_str());
        Source author(&writer, Source::Scenario::GroupMetadata);
        dx_data data;
        dx_iface importer;
        Exporter exporter;
        if (!expect(writer.write(&author, version, true)
                && importer.fileImport(native.string(), &data, false)
                && data.groups.size() == 1u && data.dictionaries.size() == 2u
                && data.xRecords.size() == 2u
                && data.dwgReadOutcome.standardObjectTypedPayloadsMatched == 6u,
                "Native GROUP common metadata and populated extension closure correlate to six source frames", failures)) continue;
        const auto& source = data.groups.front();
        expect(source.xDictHandle == Source::kExtensionDictionaryHandle
                   && source.reactorHandles == std::vector<std::uint32_t>{Source::kFollowingHandle}
                   && source.extData.size() == 2u && source.extData[1]->content.s
                   && *source.extData[1]->content.s == "GROUP_caf\xC3\xA9_METADATA"
                   && Access::unchanged(importer),
               "Source GROUP retains extension and reactor identities without synthesized defaults", failures);
        if (version == DRW::AC1021) {
            const auto originalGroup = data.groups.front();
            const auto originalDictionaries = data.dictionaries;
            const std::vector<std::function<void()>> edits{
                [&]() { data.groups.front().xDictHandle = Source::kFollowingHandle; },
                [&]() { data.groups.front().xDictHandle = 0xDEADu; },
                [&]() { data.dictionaries.back().parentHandle = data.namedObjectDictionary.handle; },
                [&]() { data.dictionaries.push_back(data.dictionaries.back()); },
                [&]() { data.groups.front().reactorHandles = {0xDEADu}; },
                [&]() { data.groups.front().reactorHandles = {0u}; },
            };
            for (const auto& edit : edits) {
                edit();
                expect(!Access::prepare(importer, data),
                       "GROUP graph refuses wrong-kind/missing/nonreciprocal/ambiguous extension or bad reactor", failures);
                ++graphRefusals;
                data.groups.front() = originalGroup;
                data.dictionaries = originalDictionaries;
                expect(Access::prepare(importer, data) && Access::unchanged(importer),
                       "Corrected same-adapter GROUP graph retry preserves its immutable native sources", failures);
            }
            const auto observed = importer.extensionGraphStats();
            dx_iface::ExtensionGraphLimits exact;
            exact.maxNodes = observed.visitedNodes;
            exact.maxEdges = observed.examinedEdges;
            exact.maxStagedHandles = observed.stagedHandles;
            exact.maxSourceRecords = observed.sourceRecords;
            exact.maxXRecordPayloadSlots = observed.inspectedXRecordPayloadSlots;
            using Limits = dx_iface::ExtensionGraphLimits;
            for (const auto member : {&Limits::maxNodes, &Limits::maxEdges,
                    &Limits::maxStagedHandles, &Limits::maxSourceRecords,
                    &Limits::maxXRecordPayloadSlots}) {
                if (!expect(exact.*member != 0u, "Generated GROUP graph exercises each resource dimension", failures)) continue;
                auto below = exact;
                --(below.*member);
                importer.setExtensionGraphLimits(below);
                expect(!Access::prepare(importer, data),
                       "GROUP metadata traversal refuses one-below observed resource allowance", failures);
                ++resourceRefusals;
                importer.setExtensionGraphLimits(exact);
                expect(Access::prepare(importer, data) && Access::unchanged(importer),
                       "Exact GROUP graph allowance permits corrected retry without refreshing source models", failures);
            }
            importer.setExtensionGraphLimits({});
        }
        for (const auto target : {DRW::AC1018, DRW::AC1032}) for (const bool binary : {false, true}) {
            const auto output = scratch / ("output-" + std::to_string(cells++) + ".dxf");
            if (version == DRW::AC1027 || target < version) {
                const std::string sentinel = "UNSUPPORTED_GROUP_PROFILE_SENTINEL";
                { std::ofstream prior(output, std::ios::binary); prior << sentinel; }
                const bool refused = !exporter.fileExport(
                    output.string(), target, binary, &data, false, true,
                    dx_dxfSourceTextPolicy::Compatible,
                    DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible,
                    dx_dwgReadCompletenessPolicy::AllowPartial);
                std::ifstream retained(output, std::ios::binary);
                const std::string bytes((std::istreambuf_iterator<char>(retained)),
                                         std::istreambuf_iterator<char>());
                expect(refused && bytes == sentinel,
                       "Unqualified AC1027 or down-version GROUP metadata export refuses atomically",
                       failures);
                ++outputRefusals;
                continue;
            }
            const bool wrote = exporter.fileExport(output.string(), target, binary, &data, false, true,
                dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
            if (!expect(wrote && Access::output(exporter, 6u, true),
                    "GROUP extension/reactor/EED metadata reaches six finalized output facts", failures)) continue;
            dx_data readback;
            dx_iface reader;
            if (!expect(reader.fileImport(output.string(), &readback, false)
                    && readback.groups.size() == 1u && readback.xRecords.size() == 2u,
                    "Native GROUP metadata reaches public ASCII/Binary DXF readback", failures)) continue;
            const auto& group = readback.groups.front();
            const auto extension = std::find_if(readback.dictionaries.begin(), readback.dictionaries.end(),
                [&](const DRW_Dictionary& value) { return value.handle == group.xDictHandle; });
            const auto child = std::find_if(readback.xRecords.begin(), readback.xRecords.end(),
                [&](const DRW_XRecord& value) { return value.parentHandle == group.xDictHandle; });
            const auto reactor = std::find_if(readback.namedObjectDictionary.m_entries.begin(),
                readback.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) { return entry.m_name == "FAST_XRECORD_KEY"; });
            expect(group.xDictHandle != 0u && extension != readback.dictionaries.end()
                       && extension->parentHandle == group.handle && extension->m_entries.size() == 1u
                       && child != readback.xRecords.end() && child->m_dataEntries.size() == 2u
                       && extension->m_entries.front().m_name == "GROUP_EXTENSION_VALUE"
                       && extension->m_entries.front().m_handle == child->handle
                       && child->m_dataEntries.front().content.s
                       && *child->m_dataEntries.front().content.s == "GROUP_EXTENSION_CHILD"
                       && child->m_dataEntries.back().code() == 330
                       && child->m_dataEntries.back().i64_val() == group.handle
                       && reactor != readback.namedObjectDictionary.m_entries.end()
                       && group.reactorHandles == std::vector<std::uint32_t>{reactor->m_handle}
                       && group.extData.size() == 2u && group.extData[0]->content.s && group.extData[1]->content.s
                       && *group.extData[0]->content.s == "ROOTED_XRECORD_APP"
                       && *group.extData[1]->content.s == "GROUP_caf\xC3\xA9_METADATA"
                       && group.m_description == source.m_description
                       && group.name == source.name && group.m_entityHandles.size() == 2u
                       && Access::unchanged(importer)
                       && data.dwgReadOutcome.opaqueFramesRetainedByAdapter == 0u,
                   "GROUP xDictionary remains a reciprocal DICTIONARY and reactor maps to its actual emitted source", failures);
            if (version == DRW::AC1021 && target == DRW::AC1032) {
                for (unsigned fault = 1u; fault <= 3u; ++fault) {
                    exporter.fault = fault;
                    exporter.injected = false;
                    const auto attempt = [&]() {
                        return exporter.fileExport(output.string(), target, binary, &data, false, true,
                            dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                            dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
                    };
                    expect(attempt() && exporter.injected && Access::output(exporter, 5u, true),
                           "A common extension proof cannot use a missing target, existing XRECORD, or wrong-owner DICTIONARY", failures);
                    ++outputRefusals;
                    exporter.fault = 0u;
                    expect(attempt() && Access::output(exporter, 6u, true) && Access::unchanged(importer),
                           "Restored per-attempt extension evidence recovers six facts without recapturing sources", failures);
                }
            }
        }
    }
    std::cout << "Native GROUP extension/reactor source/output cells=" << cells
              << " graph refusals=" << graphRefusals << " output evidence refusals=" << outputRefusals
              << " resource refusals=" << resourceRefusals << '\n';
    return failures == 0;
}

std::pair<unsigned, unsigned> runRootedTableNameOutputControls(
        const std::filesystem::path& scratch, dx_data& data, bool binary, int& failures,
        const std::string& sourceName = "ROOTED_LAYER_REF", const std::string& unicodeAlias = {}) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const auto layer = std::find_if(data.layers.begin(), data.layers.end(),
        [&](const DRW_Layer& row) { return row.name == sourceName; });
    if (!expect(layer != data.layers.end(), "Native layer name dependency exists", failures)) return {};
    class TableWireFault final : public dx_iface {
    public:
        void writeLayers() override {
            for (auto& original : cData->layers) {
                if (original.name != sourceName) { (void)dxfW->writeLayer(&original); continue; }
                if (fault >= 1u && fault <= 6u) edited = true;
                if (fault == 6u) continue;
                auto row = original;
                if (fault == 1u) row.name = "CHANGED_LAYER_WIRE";
                if (fault == 2u) row.handle = 0xA999u;
                if (fault == 3u) row.handle = 0u;
                if (fault == 7u) row.color = 3u;
                (void)dxfW->writeLayer(&row);
                if (fault == 4u || fault == 5u || fault == 18u) {
                    row.handle = 0u;
                    if (fault == 5u) for (char& byte : row.name)
                        if (byte >= 'A' && byte <= 'Z') byte = static_cast<char>(byte + ('a' - 'A'));
                    if (fault == 18u) row.name = unicodeAlias;
                    (void)dxfW->writeLayer(&row);
                }
            }
            if (fault >= 12u && fault <= 15u) edited = Access::rewriteLayerWire(*this, layerSource, fault);
            Access::seedNameBytes(*this, seed);
        }
        void writeAppId() override {
            for (const auto& original : cData->appIds) {
                auto row = original;
                if (row.name == "ROOTED_XRECORD_APP") {
                    if (fault == 8u) row.handle = 0u;
                    if (fault == 9u) row.handle = 0xA998u;
                    if (fault == 10u) row.name = "CHANGED_APPID_WIRE";
                }
                (void)dxfW->writeAppId(&row);
                if (fault == 11u && row.name == "ROOTED_XRECORD_APP") (void)dxfW->writeAppId(&row);
            }
        }
        bool finalizeDxfWrite() override {
            if (fault == 16u || fault == 17u) edited = Access::corruptNameProof(*this, fault == 17u);
            return dx_iface::finalizeDxfWrite();
        }
        unsigned fault{0u}; std::uint32_t layerSource{0u};
        std::string sourceName, unicodeAlias;
        std::size_t seed{0u}; bool edited{false};
    } wire;
    wire.layerSource = layer->handle;
    wire.sourceName = sourceName; wire.unicodeAlias = unicodeAlias;
    const auto output = scratch / (binary ? "table-wire-binary.dxf" : "table-wire-ascii.dxf");
    const auto write = [&]() {
        return wire.fileExport(output.string(), DRW::AC1032, binary, &data, false, true,
            dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
            dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
    };
    unsigned cases = 0u;
    for (unsigned fault = 0u; fault <= (unicodeAlias.empty() ? 17u : 18u); ++fault) {
        wire.fault = fault; wire.edited = false;
        const std::string old = "TABLE_WIRE_INVALID_DESTINATION_UNCHANGED";
        { std::ofstream previous(output, std::ios::binary); previous << old; }
        const bool layerIdentityRefusal = (fault >= 1u && fault <= 6u)
            || (fault >= 12u && fault <= 15u);
        std::ostringstream diagnostics;
        bool result = false;
        {
            struct RestoreCerr {
                std::streambuf* previous;
                ~RestoreCerr() { std::cerr.rdbuf(previous); }
            } restore{std::cerr.rdbuf(diagnostics.rdbuf())};
            result = write();
        }
        const bool refused = layerIdentityRefusal || fault == 10u || fault == 11u;
        const bool full = fault == 0u || fault == 7u;
        const bool valid = result == !refused && Access::output(wire, refused ? 0u : full ? 4u : 3u, !refused)
            && (fault < 12u || fault > 17u || wire.edited)
            && (!layerIdentityRefusal || (wire.edited
                && diagnostics.str().find("LTYPE_CONTROL emitted table-row identity and reference closure")
                    != std::string::npos))
            && Access::unchanged(wire);
        if (!valid) std::cerr << "TABLES source/output fault=" << fault << " binary=" << binary
                             << " result=" << result << " edited=" << wire.edited << '\n';
        expect(valid, "Actual TABLES name/type/owner/identity and late proof faults cannot borrow unchanged sources", failures);
        if (refused) {
            std::ifstream previous(output, std::ios::binary);
            const std::string retained((std::istreambuf_iterator<char>(previous)), std::istreambuf_iterator<char>());
            expect(retained == old && Access::nameProofs(wire) == 0u,
                   "Rejected table identity clears name candidates and preserves destination", failures);
        }
        wire.fault = 0u;
        expect(write() && Access::output(wire, 4u, true) && Access::nameProofs(wire) == 2u,
               "Same-adapter retry clears failed/unqualified TABLES observations and restores exact tuple evidence", failures);
        ++cases;
    }
    const auto needed = Access::outputBytes(wire);
    expect(needed > 0u && needed < dx_iface::StandardDwgObjectCaptureMaxRetainedBytes,
           "Measured combined name/index/object proof owner charge is bounded", failures);
    wire.seed = dx_iface::StandardDwgObjectCaptureMaxRetainedBytes - needed;
    expect(write() && Access::output(wire, 4u, true), "Exact shared TABLES/OBJECTS proof-byte allowance admits", failures);
    ++wire.seed;
    { std::ofstream previous(output, std::ios::binary); previous << "TABLE_PROOF_BUDGET_UNCHANGED"; }
    expect(!write() && Access::nameProofs(wire) == 0u && Access::output(wire, 0u, false),
           "One-byte-below shared TABLES/OBJECTS proof allowance refuses and clears candidates", failures);
    { std::ifstream previous(output, std::ios::binary);
      const std::string retained((std::istreambuf_iterator<char>(previous)), std::istreambuf_iterator<char>());
      expect(retained == "TABLE_PROOF_BUDGET_UNCHANGED", "Proof-budget refusal preserves old destination", failures); }
    wire.seed = 0u;
    expect(write() && Access::output(wire, 4u, true), "Proof-budget refusal permits corrected same-adapter retry", failures);
    if (!unicodeAlias.empty()) {
        dx_data readback; dx_iface reader;
        bool found = false;
        if (reader.fileImport(output.string(), &readback, false) && readback.xRecords.size() == 1u) {
            for (const auto& value : readback.xRecords.front().extData)
                if (value && value->code() == 1003 && value->content.s && *value->content.s == sourceName) found = true;
        }
        expect(found && std::any_of(readback.layers.begin(), readback.layers.end(),
            [&](const DRW_Layer& value) { return value.name == sourceName; }),
            "Unicode native DWG-to-DXF public readback retains exact source spelling and actual layer", failures);
    }
    return {cases, 2u};
}

bool runRootedStandardDwgOutputProofControls(const std::filesystem::path& parent,
                                            bool withEed = false, bool withLayerRef = false) {
    using Access = DxIfaceStandardDwgCaptureTestAccess;
    const auto scratch = parent / ("libdxfrw-rooted-source-output-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(scratch, error) || error) return false;
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
    } cleanup{scratch};
    int failures = 0;
    unsigned cells = 0;
    unsigned appIdRefusalRetries = 0u;
    unsigned tableWireControls = 0u, tableBudgetControls = 0u, unicodeRefusals = 0u;
    for (const auto sourceVersion : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
            DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        const auto sourcePath = scratch / ("source-" + std::to_string(static_cast<int>(sourceVersion)) + ".dwg");
        dwgRW codec(sourcePath.string().c_str());
        DwgGroupDictionaryProbe author(&codec, withEed
            ? DwgGroupDictionaryProbe::Scenario::RootedXrecordEed
            : DwgGroupDictionaryProbe::Scenario::RootedXrecord, withLayerRef);
        if (!expect(codec.write(&author, sourceVersion, true), "Rooted native DWG generator writes complete source graph", failures)) continue;
        dx_data data;
        dx_iface importer;
        if (!expect(importer.fileImport(sourcePath.string(), &data, false)
                && !data.hasStandardDwgObjectCaptureFailure() && !data.hasStandardDwgObjectPayloadFailure()
                && data.xRecords.size() == 1u && data.groups.size() == 1u
                && data.dwgReadOutcome.standardObjectTypedPayloadsMatched == 4u,
                "Rooted native NOD/dictionary/GROUP/XRECORD frames correlate", failures)) continue;
        const auto sourceXrecordHandle = data.xRecords.front().handle;
        const auto sourceGroupHandle = data.groups.front().handle;
        const auto rooted = std::find_if(data.namedObjectDictionary.m_entries.begin(), data.namedObjectDictionary.m_entries.end(),
            [&](const auto& entry) { return entry.m_name == "FAST_XRECORD_KEY" && entry.m_handle == sourceXrecordHandle; });
        expect(rooted != data.namedObjectDictionary.m_entries.end()
                   && data.xRecords.front().parentHandle == data.namedObjectDictionary.handle
                   && data.xRecords.front().m_dataEntries.size() == 7u,
               "Native XRECORD has genuine NOD membership, owner and ordered source values", failures);
        expect(data.xRecords.front().extData.size() == (withEed ? withLayerRef ? 8u : 7u : 0u),
               "Native source common EED is owned separately from the seven application values", failures);
        dx_iface exporter;
        const auto targets = withLayerRef
            ? std::vector<DRW::Version>{DRW::AC1014, DRW::AC1015, DRW::AC1018, DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}
            : std::vector<DRW::Version>{DRW::AC1018, DRW::AC1032};
        for (const auto target : targets) for (const bool binary : {false, true}) {
            const auto output = scratch / ("output-" + std::to_string(cells++) + ".dxf");
            const std::string sentinel = "ROOTED_STRICT_GATE_STAYS_CLOSED";
            { std::ofstream prior(output, std::ios::binary); prior << sentinel; }
            const bool strict = exporter.fileExport(output.string(), target, binary, &data, false, true);
            std::ifstream retained(output, std::ios::binary);
            const std::string oldBytes((std::istreambuf_iterator<char>(retained)), std::istreambuf_iterator<char>());
            retained.close();
            // The generated direct-root graph also passes independent ASCII and
            // binary tag/readback checks for these three AC1018 target cells.
            // This is bounded test evidence, not native consumer qualification.
            const bool modernSource = sourceVersion == DRW::AC1021
                || sourceVersion == DRW::AC1024
                || sourceVersion == DRW::AC1032;
            const bool independentlyReadAc1018 = !withLayerRef && modernSource
                && target == DRW::AC1018;
            const bool independentlyReadLayerEed = withEed && withLayerRef && modernSource
                && target >= DRW::AC1015 && target <= DRW::AC1027;
            const bool legacyHeaderRefusal = withLayerRef && sourceVersion <= DRW::AC1018
                && target == DRW::AC1014;
            if (legacyHeaderRefusal)
                expect(!data.headerC.canWriteDxfInsunits(target),
                       "Source INSUNITS is not representable in the older HEADER", failures);
            const bool supportedStrictProfile = modernSource
                && (target == DRW::AC1032 || independentlyReadAc1018
                    || independentlyReadLayerEed);
            if (supportedStrictProfile) {
                expect(strict && Access::output(exporter, 4u, true),
                       "Selected generated rooted profile passes default strict output gate", failures);
            } else {
                expect(!strict && oldBytes == sentinel
                           && Access::output(exporter, 0u, false),
                       "Unqualified rooted profile preserves destination under default strict gate", failures);
            }
            std::ifstream beforePartial(output, std::ios::binary);
            const std::string bytesBeforePartial(
                (std::istreambuf_iterator<char>(beforePartial)),
                std::istreambuf_iterator<char>());
            beforePartial.close();
            const bool wrote = exporter.fileExport(output.string(), target, binary, &data, false, true,
                dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
            // Modern frames also close the actual TABLES name/identity tuple;
            // this is still not whole-layer/CMC or import-retention evidence.
            const bool supportedPartialProfile =
                (sourceVersion <= DRW::AC1018 && !legacyHeaderRefusal)
                || (sourceVersion > DRW::AC1018
                    && sourceVersion != DRW::AC1027
                    && (target >= sourceVersion || independentlyReadAc1018
                        || independentlyReadLayerEed));
            const std::size_t matched = sourceVersion == DRW::AC1015 ? 2u
                : sourceVersion > DRW::AC1018 ? 4u : 0u;
            if (supportedPartialProfile) {
                if (!expect(wrote && Access::output(exporter, matched, true),
                        "Bounded rooted profile output proves every admitted source frame", failures)) continue;
            } else {
                std::ifstream afterPartial(output, std::ios::binary);
                const std::string retainedBytes(
                    (std::istreambuf_iterator<char>(afterPartial)),
                    std::istreambuf_iterator<char>());
                afterPartial.close();
                expect(!wrote && retainedBytes == bytesBeforePartial
                           && Access::output(exporter, 0u, false),
                       "Unsupported source/target profile refuses without replacing prior output", failures);
                continue;
            }
            if (sourceVersion == DRW::AC1021 && target == DRW::AC1032) {
                // Evidence-fault injection, not a malformed external drawing:
                // identical modeled output must not launder known source loss.
                const auto textOutput = scratch / (binary ? "text-issue-binary.dxf" : "text-issue-ascii.dxf");
                Access::injectTextIssues(data, sourceXrecordHandle,
                    DRW::dxfTextIssueMask(DRW::DxfTextIssue::ReplacedSource));
                expect(exporter.fileExport(textOutput.string(), target, binary, &data, false, true,
                        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial)
                           && Access::output(exporter, 3u, true),
                       "Actual byte/model equality does not qualify a source frame with observed text loss", failures);
                Access::injectTextIssues(data, sourceXrecordHandle, 0u);
                expect(exporter.fileExport(textOutput.string(), target, binary, &data, false, true,
                        dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                        dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial)
                           && Access::output(exporter, 4u, true),
                       "Restored source evidence permits a clean same-adapter modeled-proof retry", failures);
            }
            if (withLayerRef && sourceVersion == DRW::AC1021 && target == DRW::AC1032) {
                expect(Access::nameProofs(exporter) == 2u, "Layer route binds exactly APPID and LAYER source-name tuples", failures);
                const auto controls = runRootedTableNameOutputControls(scratch, data, binary, failures);
                tableWireControls += controls.first; tableBudgetControls += controls.second;
            }
            if (withEed && target == DRW::AC1032) {
                const auto exerciseRows = [&](auto& rows, const char* sourceName) {
                    using Record = typename std::decay_t<decltype(rows)>::value_type;
                    const auto originalRows = rows;
                    const auto dependencyOutput = scratch / (binary ? "appid-edit-binary.dxf" : "appid-edit-ascii.dxf");
                    for (unsigned edit = 0u; edit < 4u; ++edit) {
                        rows = originalRows;
                        const auto app = std::find_if(rows.begin(), rows.end(),
                            [&](const Record& value) { return value.name == sourceName; });
                        if (!expect(app != rows.end() && app->hasDwgNameSource()
                                && app->hasUnchangedDwgSourceName(),
                                "Native name dependency supplies real immutable source-name evidence", failures)) break;
                        if (edit == 0u) app->name += "_EDIT";
                        if (edit == 1u) { Record replacement; replacement.handle = app->handle;
                            replacement.name = app->name; *app = replacement; }
                        if (edit == 2u) rows.erase(app);
                        if (edit == 3u) rows.push_back(*app);
                        { std::ofstream previous(dependencyOutput, std::ios::binary); previous << sentinel; }
                        const bool changed = exporter.fileExport(dependencyOutput.string(), target, binary, &data, false, true,
                            dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                            dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
                        std::ifstream previous(dependencyOutput, std::ios::binary);
                        const std::string retainedBytes((std::istreambuf_iterator<char>(previous)), std::istreambuf_iterator<char>());
                        previous.close();
                        expect(!changed && retainedBytes == sentinel && Access::output(exporter, 0u, false)
                                   && !data.hasStandardDwgObjectPayloadFailure(),
                               "name dependency-only change refuses actual export atomically without poisoning import evidence", failures);
                        rows = originalRows;
                        expect(exporter.fileExport(dependencyOutput.string(), target, binary, &data, false, true,
                                dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                                dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial)
                                   && Access::output(exporter, matched, true),
                               "Restoring original name dependency values and provenance permits same-adapter output retry", failures);
                        ++appIdRefusalRetries;
                    }
                    rows = originalRows;
                    if (sourceVersion == DRW::AC1021) {
                        class LateNameEdit final : public dx_iface {
                        public:
                            LateNameEdit(std::list<Record>& sourceRows, const char* sourceName)
                                : m_rows(&sourceRows), m_name(sourceName) {}
                            std::list<Record>* m_rows;
                            const char* m_name;
                            bool editNext{true};
                            bool didEdit{false};
                            void writeObjects() override {
                                if (editNext) {
                                    editNext = false;
                                    for (auto& app : *m_rows)
                                        if (app.name == m_name) { app.name += "_LATE"; didEdit = true; }
                                }
                                dx_iface::writeObjects();
                            }
                        } late(rows, sourceName);
                        { std::ofstream previous(dependencyOutput, std::ios::binary); previous << sentinel; }
                        const bool changed = late.fileExport(dependencyOutput.string(), target, binary, &data, false, true,
                            dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                            dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial);
                        std::ifstream previous(dependencyOutput, std::ios::binary);
                        const std::string retainedBytes((std::istreambuf_iterator<char>(previous)), std::istreambuf_iterator<char>());
                        previous.close();
                        expect(late.didEdit && !changed && retainedBytes == sentinel && Access::output(late, 0u, false),
                               "Late name dependency edit after TABLES serialization retracts tentative output and preserves the destination", failures);
                        rows = originalRows;
                        expect(late.fileExport(dependencyOutput.string(), target, binary, &data, false, true,
                                dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                                dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial)
                                   && Access::output(late, matched, true),
                               "Late name dependency failure permits a corrected same-adapter publication retry", failures);
                        ++appIdRefusalRetries;
                    }
                };
                if (withLayerRef) exerciseRows(data.layers, "ROOTED_LAYER_REF");
                else exerciseRows(data.appIds, "ROOTED_XRECORD_APP");
            }
            dx_data readback;
            dx_iface reader;
            if (!expect(reader.fileImport(output.string(), &readback, false)
                    && readback.xRecords.size() == 1u && readback.groups.size() == 1u,
                    "Rooted native XRECORD reaches public ASCII/Binary DXF readback", failures)) continue;
            const auto& xrecord = readback.xRecords.front();
            const auto& entries = xrecord.m_dataEntries;
            if (withEed) {
                const auto& values = xrecord.extData;
                expect(values.size() == (withLayerRef ? 8u : 7u) && values[0]->code() == 1001
                           && *values[0]->content.s == "ROOTED_XRECORD_APP"
                           && values[1]->code() == 1000 && *values[1]->content.s == "ROOTED_caf\xC3\xA9_EED"
                           && values[2]->code() == 1002 && *values[2]->content.s == "{"
                           && values[3]->code() == 1070 && values[3]->i_val() == 17
                           && values[4]->code() == 1002 && *values[4]->content.s == "}"
                           && values[5]->code() == 1004 && *values[5]->content.s == "13A5"
                           && values[6]->code() == 1011 && values[6]->coord()
                           && values[6]->coord()->x == 7.0 && values[6]->coord()->y == 8.0 && values[6]->coord()->z == 9.0,
                       "Native common EED preserves APPID/text/control/integer/binary/XYZ without becoming XRECORD application payload", failures);
                if (withLayerRef) {
                    const bool layerMatched = expect(values.size() == 8u && values[7]->code() == 1003 && values[7]->content.s
                               && *values[7]->content.s == "ROOTED_LAYER_REF"
                               && values[7]->rawDwgLayerReference() == 0u
                               && !values[7]->canReplayDwgRawLayerReference(sourceVersion)
                               && std::any_of(readback.layers.begin(), readback.layers.end(),
                                   [](const DRW_Layer& layer) { return layer.name == "ROOTED_LAYER_REF"; }),
                           "Native layer reference reaches its exact named DXF layer without raw replay or a whole-layer semantic claim", failures);
                    if (!layerMatched) {
                        std::cerr << "Layer-reference source=" << static_cast<int>(sourceVersion)
                                  << " target=" << static_cast<int>(target) << " binary=" << binary
                                  << " value=" << (values.size() == 8u && values[7]->content.s ? *values[7]->content.s : "<missing>")
                                  << " raw=" << (values.size() == 8u ? values[7]->rawDwgLayerReference() : 0u) << '\n';
                        for (const auto& layer : data.layers) std::cerr << "source layer=" << layer.name << '\n';
                        for (const auto& layer : readback.layers) std::cerr << "readback layer=" << layer.name << '\n';
                    }
                }
            }
            const auto edge = std::find_if(readback.namedObjectDictionary.m_entries.begin(), readback.namedObjectDictionary.m_entries.end(),
                [&](const auto& entry) { return entry.m_name == "FAST_XRECORD_KEY" && entry.m_handle == xrecord.handle; });
            expect(edge != readback.namedObjectDictionary.m_entries.end()
                       && xrecord.parentHandle == readback.namedObjectDictionary.handle && entries.size() == 7u,
                   "Actual rooted output preserves NOD key/target and reciprocal owner", failures);
            if (entries.size() == 7u) {
                const bool valuesMatch = expect(entries[0].code() == 1 && entries[0].type() == DRW_Variant::STRING
                           && *entries[0].content.s == "ROOTED_caf\xC3\xA9_VALUE"
                           && entries[1].code() == 90 && entries[1].i_val() == 77
                           && entries[2].code() == 330 && entries[2].i64_val() == readback.groups.front().handle
                           && entries[3].code() == 320 && entries[3].i64_val() == 0xBEEF
                           && entries[4].code() == 310 && *entries[4].binary() == std::vector<std::uint8_t>({0x13u, 0xA5u})
                           && entries[5].code() == 10 && entries[5].coord()->x == 1.25
                           && entries[5].coord()->y == 2.5 && entries[5].coord()->z == 3.75
                           && entries[6].code() == 160 && entries[6].i64_val() == 1234567890123LL,
                       "Rooted native source retains ordered text/integer/translated/arbitrary/binary/XYZ/int64 values", failures);
                if (!valuesMatch) {
                    std::cerr << "Source version=" << static_cast<int>(sourceVersion)
                              << " target=" << static_cast<int>(target) << " binary=" << binary << '\n';
                    for (const auto& value : entries) {
                        std::cerr << "actual code=" << value.code() << " type=" << value.type();
                        if (value.type() == DRW_Variant::STRING) std::cerr << " text=" << *value.content.s;
                        if (value.type() == DRW_Variant::INTEGER) std::cerr << " int=" << value.i_val();
                        if (value.type() == DRW_Variant::INTEGER64) std::cerr << " int64=" << value.i64_val();
                        std::cerr << '\n';
                    }
                    std::cerr << "source text=" << *data.xRecords.front().m_dataEntries.front().content.s << '\n';
                }
            }
            expect(data.xRecords.front().handle == sourceXrecordHandle && data.groups.front().handle == sourceGroupHandle
                       && Access::unchanged(importer) && data.dwgReadOutcome.opaqueFramesRetainedByAdapter == 0u,
                   "Published per-record proof neither mutates source identities nor promotes import completeness", failures);
        }
    }
    if (withLayerRef) {
        const std::string name = u8"ROOTED_\u212A_\u00C6_\u00DF_\u03A3";
        const auto source = scratch / "unicode-layer.dwg";
        dwgRW codec(source.string().c_str());
        DwgGroupDictionaryProbe author(&codec, DwgGroupDictionaryProbe::Scenario::RootedXrecordEed, true, name);
        dx_data data; dx_iface importer;
        if (expect(codec.write(&author, DRW::AC1021, true) && importer.fileImport(source.string(), &data, false),
                   "Locally authored Unicode layer-reference source imports with real name-field evidence", failures)) {
            const auto zero = std::find_if(data.layers.begin(), data.layers.end(),
                [](const DRW_Layer& layer) { return layer.name == "0"; });
            const auto unicode = std::find_if(data.layers.begin(), data.layers.end(),
                [&](const DRW_Layer& layer) { return layer.name == name; });
            const auto& integrity = data.dwgReadOutcome.observations.integrity;
            const auto end = integrity.rows.begin()
                + std::min(integrity.retained, integrity.rows.size());
            expect(zero != data.layers.end() && unicode != data.layers.end()
                    && zero->handle != unicode->handle
                    && std::any_of(integrity.rows.begin(), end, [&](const auto& item) {
                        return item.kind == DwgIntegrityCheckKind::HeaderCurrentLayerReference
                            && item.severity == DwgIntegritySeverity::Error
                            && item.hasLogicalHandle && item.logicalHandle == zero->handle;
                    }),
                   "Unicode layer leaves current-layer name uniqueness unqualified", failures);
            dx_iface exporter;
            for (const bool binary : {false, true}) {
                const auto output = scratch / (binary ? "unicode-binary.dxf" : "unicode-ascii.dxf");
                for (const auto policy : {dx_dwgReadCompletenessPolicy::Legacy,
                                          dx_dwgReadCompletenessPolicy::AllowPartial}) {
                    const std::string sentinel = "UNICODE_LAYER_IDENTITY_UNQUALIFIED";
                    { std::ofstream prior(output, std::ios::binary); prior << sentinel; }
                    const bool wrote = exporter.fileExport(output.string(), DRW::AC1032, binary,
                        &data, false, true, dx_dxfSourceTextPolicy::Compatible,
                        DRW::DxfTextWritePolicy::Compatible, dx_dxfProxyGraphicsPolicy::Compatible,
                        policy);
                    std::ifstream prior(output, std::ios::binary);
                    const std::string retained((std::istreambuf_iterator<char>(prior)), {});
                    expect(!wrote && retained == sentinel && Access::output(exporter, 0u, false),
                           "Unqualified Unicode layer refuses without replacing the destination", failures);
                    ++unicodeRefusals;
                }
            }
            std::cout << "Unicode alias, staged TABLES proof and proof-budget controls "
                         "not run: current-layer identity is unqualified\n";
        }
    }
    // Reuse one decoder across a larger rooted membership graph rather than
    // reconstructing its version/codepage machinery for every GROUP.
    if (!withEed) {
    const auto manyPath = scratch / "many.dwg";
    dwgRW manyCodec(manyPath.string().c_str());
    DwgGroupDictionaryProbe manyAuthor(&manyCodec, DwgGroupDictionaryProbe::Scenario::ManyGroups);
    dx_data many;
    dx_iface manyImporter, manyExporter;
    if (expect(manyCodec.write(&manyAuthor, DRW::AC1021, true)
            && manyImporter.fileImport(manyPath.string(), &many, false),
            "128-GROUP source generator/import succeeds", failures)) {
        for (const bool binary : {false, true}) {
            const auto output = scratch / (binary ? "many-binary.dxf" : "many-ascii.dxf");
            expect(manyExporter.fileExport(output.string(), DRW::AC1032, binary, &many, false, true,
                    dx_dxfSourceTextPolicy::Compatible, DRW::DxfTextWritePolicy::Compatible,
                    dx_dxfProxyGraphicsPolicy::Compatible, dx_dwgReadCompletenessPolicy::AllowPartial)
                       && Access::output(manyExporter, DwgGroupDictionaryProbe::kManyGroupCount + 2u, true),
                   "All 128 GROUPs and their dictionaries receive actual ordered field/edge proof", failures);
        }
    }
    }
    std::cout << "Rooted native standard-object source/output cells=" << cells
              << " common-EED=" << withEed << " large-graph cells=" << (withEed ? 0 : 2)
              << (withLayerRef ? " LAYER refusal/retries=" : " APPID refusal/retries=") << appIdRefusalRetries
              << " TABLES wire/retry controls=" << tableWireControls << " shared proof-budget controls=" << tableBudgetControls
              << " Unicode integrity refusals=" << unicodeRefusals << '\n';
    return failures == 0;
}

class MeshOverrideFailureInterface final : public dx_iface {
public:
    explicit MeshOverrideFailureInterface(dwgRW* writer) : writer_(writer) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {
        registered_ = writer_ != nullptr
            && writer_->registerDwgEntityClassInstance(
                DRW_Mesh::kDwgClassNum, kHandle);
    }
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        DRW_Mesh mesh;
        mesh.handle = kHandle;
        mesh.version = 2;
        mesh.subdivisionLevel = 1;
        mesh.vertices = {
            DRW_Coord(1.0, 2.0, 3.0), DRW_Coord(4.0, 2.0, 3.0),
            DRW_Coord(4.0, 5.0, 3.0), DRW_Coord(1.0, 5.0, 3.0)
        };
        mesh.faces = {{0, 1, 2, 3}};
        mesh.propertyOverrides = {{4, {0, 2}}, {7, {1}}};
        const std::uint32_t sourceHandle = mesh.handle;
        const bool encoded = writer_ != nullptr && writer_->writeMesh(&mesh);
        refused_ = registered_ && !encoded;
        callerHandlePreserved_ = mesh.handle == sourceHandle;
    }
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeObjects() override {}
    void writeAppId() override {}

    bool registered() const noexcept { return registered_; }
    bool refused() const noexcept { return refused_; }
    bool callerHandlePreserved() const noexcept {
        return callerHandlePreserved_;
    }

private:
    static constexpr std::uint32_t kHandle = 0xF702u;
    dwgRW* writer_ {nullptr};
    bool registered_ {false};
    bool refused_ {false};
    bool callerHandlePreserved_ {false};
    dx_data data_;
};

bool runDwgMeshOverrideRefusal(const std::filesystem::path& directory) {
    const std::uint64_t nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const std::filesystem::path output = directory
        / ("libdxfrw-mesh-override-refusal-" + std::to_string(nonce) + ".dwg");
    const std::string sentinel = "preserve destination on unsupported MESH override\n";
    {
        std::ofstream previous(output, std::ios::binary | std::ios::trunc);
        previous << sentinel;
        if (!previous)
            return false;
    }

    dwgRW writer(output.string().c_str());
    MeshOverrideFailureInterface source(&writer);
    const bool writeOk = writer.write(&source, DRW::AC1024, true);
    std::ifstream previous(output, std::ios::binary);
    const std::string after((std::istreambuf_iterator<char>{previous}),
                            std::istreambuf_iterator<char>{});
    const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
    const bool valid = !writeOk && source.registered() && source.refused()
        && source.callerHandlePreserved() && after == sentinel
        && diagnostic.phase == DRW::OperationPhase::Validation
        && diagnostic.cause == DRW::OperationCause::ValidationFailure
        && diagnostic.code == "unsupported-mesh-property-overrides"
        && diagnostic.hasHandle && diagnostic.handle == 0xF702u;
    previous.close();
    std::error_code ec;
    std::filesystem::remove(output, ec);
    return valid;
}

class DwgTableWriteRefusalInterface final : public dx_iface {
public:
    explicit DwgTableWriteRefusalInterface(dwgRW* writer) : writer_(writer) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        if (writer_ == nullptr)
            return;

        DRW_Table table;
        table.handle = kTableHandle;
        table.parentHandle = DRW::NoHandle;
        table.blockRecH.ref = DRW::DwgModelSpaceBlockRecordHandle;
        table.name = "LOCAL_TABLE_DISPLAY";
        table.m_hasSemanticContent = true;
        table.m_semanticContentComplete = true;
        table.m_content.m_name = "LOCAL_TABLE_CONTENT";
        table.m_content.m_columns.emplace_back();
        DRW_TableRow row;
        DRW_TableCell cell;
        cell.m_type = 1;
        DRW_TableCellContent content;
        content.m_type = 1;
        content.m_text = "LOCAL_TABLE_CELL_SENTINEL";
        cell.m_contents.push_back(content);
        row.m_cells.push_back(cell);
        table.m_content.m_rows.push_back(row);

        const std::uint32_t tableHandleBefore = table.handle;
        tableRefused_ = !writer_->writeTable(&table);
        tableStatePreserved_ = table.handle == tableHandleBefore
            && table.eType == DRW::TABLE
            && table.m_semanticContentComplete
            && table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u
            && table.m_content.m_rows.front().m_cells.front().m_contents.size() == 1u
            && table.m_content.m_rows.front().m_cells.front().m_contents.front().m_text
                   == "LOCAL_TABLE_CELL_SENTINEL";

        // Ordinary INSERT and a following LINE must remain writable even
        // after the required TABLE refusal has latched the whole-save error.
        DRW_Insert insert;
        insert.handle = kInsertHandle;
        insert.parentHandle = DRW::NoHandle;
        insert.blockRecH.ref = DRW::DwgModelSpaceBlockRecordHandle;
        insert.name = "LOCAL_INSERT_CONTROL";
        insert.basePoint = DRW_Coord(10.0, 20.0, 0.0);
        insertWritten_ = writer_->writeInsert(&insert)
            && insert.handle == kInsertHandle;

        DRW_Line sentinel;
        sentinel.handle = kSentinelHandle;
        sentinel.parentHandle = DRW::NoHandle;
        sentinel.basePoint = DRW_Coord(101.0, 202.0, 0.0);
        sentinel.secPoint = DRW_Coord(303.0, 404.0, 0.0);
        sentinelWritten_ = writer_->writeLine(&sentinel)
            && sentinel.handle == kSentinelHandle;
    }
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeObjects() override {}
    void writeAppId() override {}

    bool tableRefused() const noexcept { return tableRefused_; }
    bool tableStatePreserved() const noexcept { return tableStatePreserved_; }
    bool insertWritten() const noexcept { return insertWritten_; }
    bool sentinelWritten() const noexcept { return sentinelWritten_; }

private:
    static constexpr std::uint32_t kTableHandle = 0xF703u;
    static constexpr std::uint32_t kInsertHandle = 0xF704u;
    static constexpr std::uint32_t kSentinelHandle = 0xF705u;
    dwgRW* writer_ {nullptr};
    bool tableRefused_ {false};
    bool tableStatePreserved_ {false};
    bool insertWritten_ {false};
    bool sentinelWritten_ {false};
    dx_data data_;
};

bool runDwgTableWriterRefusal(const std::filesystem::path& directory) {
    constexpr std::array<DRW::Version, 6> versions {{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032
    }};
    const std::string sentinel =
        "preserve destination on unsupported DWG TABLE\n";
    for (const DRW::Version version : versions) {
        DRW_Table directTable;
        directTable.handle = 0xF706u;
        directTable.m_hasSemanticContent = true;
        directTable.m_semanticContentComplete = true;
        dwgBufferW entityBuffer;
        dwgBufferW stringBuffer;
        dwgBufferW handleBuffer;
        entityBuffer.putRawChar8(0xA1u);
        stringBuffer.putRawChar8(0xB2u);
        handleBuffer.putRawChar8(0xC3u);
        const auto entityBytesBefore = entityBuffer.data();
        const auto stringBytesBefore = stringBuffer.data();
        const auto handleBytesBefore = handleBuffer.data();
        const bool directEncoded = directTable.encodeDwg(
            version, &entityBuffer, 0, &stringBuffer, &handleBuffer);
        if (directEncoded || directTable.handle != 0xF706u
            || directTable.eType != DRW::TABLE
            || !directTable.m_semanticContentComplete
            || entityBuffer.data() != entityBytesBefore
            || stringBuffer.data() != stringBytesBefore
            || handleBuffer.data() != handleBytesBefore
            || !entityBuffer.isGood() || !stringBuffer.isGood()
            || !handleBuffer.isGood()) {
            std::cerr << "Direct DWG TABLE encoder did not refuse without mutation for version "
                      << static_cast<int>(version) << '\n';
            return false;
        }

        const std::filesystem::path output = directory
            / ("libdxfrw-table-writer-refusal-"
               + std::to_string(static_cast<int>(version)) + ".dwg");
        {
            std::ofstream previous(output, std::ios::binary | std::ios::trunc);
            previous << sentinel;
            if (!previous)
                return false;
        }

        dwgRW writer(output.string().c_str());
        DwgTableWriteRefusalInterface source(&writer);
        const bool writeOk = writer.write(&source, version, true);
        std::ifstream previous(output, std::ios::binary);
        const std::string after((std::istreambuf_iterator<char>{previous}),
                                std::istreambuf_iterator<char>{});
        const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
        const dwgRW::WriteSkipCounters skips = writer.getWriteSkipCounters();
        const bool valid = !writeOk && writer.hasDwgWriteFailure()
            && source.tableRefused() && source.tableStatePreserved()
            && source.insertWritten() && source.sentinelWritten()
            && writer.getSuccessfulEntityWriteCount() == 2u
            && skips.entityWrites == 1u && after == sentinel
            && diagnostic.phase == DRW::OperationPhase::Validation
            && diagnostic.cause == DRW::OperationCause::ValidationFailure
            && diagnostic.code == "unsupported-table-dwg-profile"
            && diagnostic.hasHandle && diagnostic.handle == 0xF703u;
        previous.close();
        std::error_code ec;
        std::filesystem::remove(output, ec);
        if (!valid) {
            std::cerr << "DWG TABLE refusal failed for version "
                      << static_cast<int>(version) << '\n';
            return false;
        }
    }
    return true;
}

bool runWipeoutVariablesDwgDomainRefusal() {
    DRW_Header header;
    dwgWriter15 writer(nullptr, &header);
    for (const std::uint16_t displayFrame : {2u, 0xFFFFu}) {
        DRW_WipeoutVariables variables;
        variables.handle = 0xB602u;
        variables.parentHandle = 0xA601u;
        variables.m_displayFrame = displayFrame;
        const std::uint32_t originalHandle = variables.handle;
        if (writer.writeWipeoutVariables(variables)
            || variables.handle != originalHandle
            || variables.m_displayFrame != displayFrame) {
            std::cerr << "DWG WIPEOUTVARIABLES invalid display-frame admission failed\n";
            return false;
        }
    }
    return true;
}

bool runRasterVariablesDwgDomainRefusal() {
    DRW_Header header;
    const auto refuses = [&header](int classVersion, int imageFrame,
                                   int imageQuality, int units) {
        dwgWriter15 writer(nullptr, &header);
        DRW_RasterVariables variables;
        variables.handle = 0xB500u;
        variables.parentHandle = 0xA601u;
        variables.m_classVersion = classVersion;
        variables.m_imageFrame = imageFrame;
        variables.m_imageQuality = imageQuality;
        variables.m_units = units;
        return !writer.writeRasterVariables(variables)
            && variables.handle == 0xB500u
            && variables.m_classVersion == classVersion
            && variables.m_imageFrame == imageFrame
            && variables.m_imageQuality == imageQuality
            && variables.m_units == units;
    };
    const bool passed = refuses(11, 0, 0, 0)
        && refuses(1, 2, 0, 0)
        && refuses(1, 0, 2, 0)
        && refuses(1, 0, 0, 9);
    if (!passed)
        std::cerr << "DWG RASTERVARIABLES invalid scalar admission failed\n";
    return passed;
}

std::vector<std::uint8_t> makeLocalSabPayload(
    std::uint32_t pointIndex = 0u, double x = 1.0, double y = 2.0,
    double z = 3.0) {
    std::vector<std::uint8_t> bytes;
    const auto putInt = [&bytes](std::int32_t value) {
        const auto* raw = reinterpret_cast<const std::uint8_t*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(value));
    };
    const auto putDouble = [&bytes](double value) {
        const auto* raw = reinterpret_cast<const std::uint8_t*>(&value);
        bytes.insert(bytes.end(), raw, raw + sizeof(value));
    };
    const auto putString = [&bytes](int tag, const std::string& value) {
        bytes.push_back(static_cast<std::uint8_t>(tag));
        bytes.push_back(static_cast<std::uint8_t>(value.size()));
        bytes.insert(bytes.end(), value.begin(), value.end());
    };
    const auto putVec = [&putDouble](double x, double y, double z) {
        putDouble(x);
        putDouble(y);
        putDouble(z);
    };
    const auto putRecordType = [&putString, &bytes, &putInt](
            const std::string& type, std::int32_t attributePointer,
            std::int32_t entityId) {
        putString(DRW_SabTag::EntityType, type);
        bytes.push_back(DRW_SabTag::Pointer);
        putInt(attributePointer);
        bytes.push_back(DRW_SabTag::Int);
        putInt(entityId);
    };
    const std::string signature = "ACIS BinaryFile";
    bytes.insert(bytes.end(), signature.begin(), signature.end());
    putInt(21800); // reviewed SAB profile used by the local decoder lane
    putInt(3); // point, vertex, and end marker
    putInt(2); // geometric entities; terminal marker is not an entity
    putInt(0); // flags
    putString(DRW_SabTag::Str, "LOCAL_PRODUCT");
    putString(DRW_SabTag::Str, "LOCAL_ACIS");
    putString(DRW_SabTag::Str, "LOCAL_DATE");
    bytes.push_back(DRW_SabTag::Double);
    putDouble(1.0);
    bytes.push_back(DRW_SabTag::Double);
    putDouble(1.0e-6);
    bytes.push_back(DRW_SabTag::Double);
    putDouble(1.0e-6);
    putRecordType("point", -1, 101);
    bytes.push_back(DRW_SabTag::LocationVec);
    putVec(x, y, z);
    bytes.push_back(DRW_SabTag::RecordEnd);
    putRecordType("vertex", -1, 202);
    bytes.push_back(DRW_SabTag::Pointer);
    putInt(static_cast<std::int32_t>(pointIndex));
    bytes.push_back(DRW_SabTag::RecordEnd);
    putString(DRW_SabTag::EntityType, "End-of-ACIS-data");
    bytes.push_back(DRW_SabTag::RecordEnd);
    return bytes;
}

bool runAcisSabFastCheck() {
    const std::vector<std::uint8_t> payload = makeLocalSabPayload();
    DRW_SabData sab;
    const bool parsed = drw_parseSab(payload.data(), payload.size(), sab);
    if (!parsed
        || sab.header.signature != "ACIS BinaryFile"
        || sab.header.version != 21800
        || sab.header.numRecords != 3
        || sab.records.size() != 3
        || sab.records[0].type != "point"
        || sab.records[1].type != "vertex"
        || sab.records.back().type != "End-of-ACIS-data") {
        return false;
    }
    const DRW_AcisModel model = drw_buildAcisModel(sab);
    if (model.nodes.size() != 3 || model.nodesOfType("point").size() != 1
        || model.nodesOfType("vertex").size() != 1)
        return false;
    DRW_AcisBrep wireframe;
    const bool decoded = drw_decodeAcisWireframe(payload, wireframe);
    if (!decoded || wireframe.vertices.size() != 1
        || !wireframe.vertices.front().valid
        || wireframe.vertices.front().point.x != 1.0
        || wireframe.vertices.front().point.y != 2.0
        || wireframe.vertices.front().point.z != 3.0
        || !wireframe.hasBBox
        || wireframe.bboxMin.x != 1.0 || wireframe.bboxMin.y != 2.0
        || wireframe.bboxMin.z != 3.0 || wireframe.bboxMax.x != 1.0
        || wireframe.bboxMax.y != 2.0 || wireframe.bboxMax.z != 3.0)
        return false;

    const auto unresolvedReferenceIsVisible = [](std::uint32_t pointIndex) {
        const std::vector<std::uint8_t> unresolved =
            makeLocalSabPayload(pointIndex);
        DRW_SabData unresolvedSab;
        if (!drw_parseSab(unresolved.data(), unresolved.size(), unresolvedSab))
            return false;
        const DRW_AcisModel unresolvedModel = drw_buildAcisModel(unresolvedSab);
        DRW_AcisBrep unresolvedWireframe;
        DRW_AcisProjectionReport report;
        return drw_extractAcisWireframeWithReport(
                   unresolvedModel, unresolvedWireframe, report)
            && unresolvedWireframe.vertices.size() == 1u
            && !unresolvedWireframe.vertices.front().valid
            && !unresolvedWireframe.hasBBox
            && report.verticesWithoutResolvedPoint == 1u;
    };
    if (!unresolvedReferenceIsVisible(1u) // points at a vertex, not a point
        || !unresolvedReferenceIsVisible(99u)) // outside the record table
        return false;

    for (double nonFinite : {std::numeric_limits<double>::quiet_NaN(),
                             std::numeric_limits<double>::infinity()}) {
        DRW_AcisBrep rejectedProjection;
        if (drw_decodeAcisWireframe(
                makeLocalSabPayload(0u, nonFinite, 2.0, 3.0),
                rejectedProjection)
            || !rejectedProjection.empty())
            return false;
    }

    std::vector<std::uint8_t> truncated(payload.begin(), payload.end() - 5);
    DRW_SabData rejected;
    const bool rejectedOk = !drw_parseSab(truncated.data(), truncated.size(), rejected);
    return rejectedOk;
}

bool runDxfModelerCarrierRoundTrip(DRW::Version version,
                                   const std::vector<std::uint8_t>& payload,
                                   const char* suffix, bool binary) {
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / (std::string("libdxfrw-modeler-") + suffix + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);
    dx_data source;
    auto* modeler = new DRW_ModelerGeometry(DRW::E3DSOLID);
    modeler->handle = 0xFC00u;
    modeler->m_modelerVersion = 7;
    modeler->m_rawBytes = payload;
    source.mBlock->ent.push_back(modeler);
    auto* followingLine = new DRW_Line();
    followingLine->basePoint = DRW_Coord(932.0, -7.0, 2.5);
    followingLine->secPoint = DRW_Coord(945.0, -6.0, 3.5);
    source.mBlock->ent.push_back(followingLine);
    dx_iface exporter;
    const bool exportOk = exporter.fileExport(output.string(), version, binary,
                                               &source, false);
    if (!exportOk) {
        std::filesystem::remove(output, ec);
        return false;
    }
    dx_data imported;
    dx_iface importer;
    const bool importOk = importer.fileImport(output.string(), &imported, false);
    if (!importOk) {
        std::filesystem::remove(output, ec);
        return false;
    }
    bool carrierFound = false;
    bool followingLineFound = false;
    std::vector<std::uint8_t> expectedPayload = payload;
    expectedPayload.push_back('\n');
    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity == nullptr)
            continue;
        if (entity->eType == DRW::E3DSOLID) {
            const auto* decoded =
                static_cast<const DRW_ModelerGeometry*>(entity);
            const std::size_t expectedChunkCount =
                (payload.size() + 254u) / 255u;
            bool chunksValid = !decoded->m_dxfPayloadChunks.empty()
                && decoded->m_dxfPayloadChunks.size() == expectedChunkCount;
            std::size_t expectedOffset = 0;
            std::size_t chunkIndex = 0;
            for (const DRW_ModelerPayloadChunk& chunk :
                 decoded->m_dxfPayloadChunks) {
                const bool textGroup = chunk.m_groupCode == 1
                    || chunk.m_groupCode == 3;
                const std::size_t expectedChunkLength =
                    expectedOffset <= payload.size()
                        ? std::min<std::size_t>(255u,
                                                payload.size() - expectedOffset)
                        : 0u;
                chunksValid = chunksValid && chunk.m_offset == expectedOffset
                    && chunk.m_offset <= decoded->m_rawBytes.size()
                    && chunk.m_length
                        <= decoded->m_rawBytes.size() - chunk.m_offset
                    && chunk.m_length != 0 && chunk.m_length <= 255u
                    && chunk.m_length == expectedChunkLength
                    && chunk.m_groupCode == (chunkIndex == 0 ? 1 : 3)
                    && textGroup;
                expectedOffset += chunk.m_length;
                ++chunkIndex;
            }
            const bool carrierObserved = decoded->modelerPayloadStatus()
                == DRW_ModelerGeometry::PayloadStatus::CarrierBytesPresent;
            carrierFound = chunksValid && carrierObserved
                && expectedOffset + 1 == decoded->m_rawBytes.size()
                && decoded->m_rawBytes.back() == '\n'
                && decoded->handle != 0
                && decoded->m_modelerVersion == 7
                && decoded->m_rawBytes == expectedPayload;
        } else if (entity->eType == DRW::LINE) {
            const auto* decoded = static_cast<const DRW_Line*>(entity);
            followingLineFound = carrierFound
                && decoded->basePoint.x == 932.0
                && decoded->basePoint.y == -7.0
                && decoded->basePoint.z == 2.5
                && decoded->secPoint.x == 945.0
                && decoded->secPoint.y == -6.0
                && decoded->secPoint.z == 3.5;
        }
    }
    std::filesystem::remove(output, ec);
    return carrierFound && followingLineFound;
}

std::vector<std::uint8_t> makeLongTextModelerCarrier(
    std::size_t size = 511u) {
    std::vector<std::uint8_t> payload(size, 'A');
    const std::string finalPayloadSentinel = "FINAL-PAYLOAD";
    if (payload.size() < finalPayloadSentinel.size())
        return {};
    const std::size_t markerOffset = payload.size() - finalPayloadSentinel.size();
    for (std::size_t i = 0; i < finalPayloadSentinel.size(); ++i)
        payload[markerOffset + i] =
            static_cast<std::uint8_t>(finalPayloadSentinel[i]);
    return payload;
}

bool runDxfModelerTextChunkBoundaryMatrix() {
    // These sizes straddle both the first and second 255-byte boundaries.
    // They characterize preservation only: token-aware/native cut policy
    // remains an independent qualification question.
    constexpr std::array<std::size_t, 6> payloadSizes {{
        254u, 255u, 256u, 509u, 510u, 511u
    }};
    for (const std::size_t size : payloadSizes) {
        const std::vector<std::uint8_t> payload =
            makeLongTextModelerCarrier(size);
        const std::string sizeLabel = std::to_string(size);

        // Keep whitespace and token-boundary controls separate so one cannot
        // overwrite the other. No expected native placement policy is chosen.
        std::vector<std::uint8_t> whitespacePayload = payload;
        for (const std::size_t offset : {253u, 254u, 255u, 508u, 509u, 510u}) {
            if (offset < whitespacePayload.size())
                whitespacePayload[offset] = ' ';
        }
        std::vector<std::uint8_t> tokenPayload = payload;
        constexpr std::string_view token = "TOKEN";
        for (const std::size_t tokenStart : {252u, 507u}) {
            if (tokenStart < tokenPayload.size()) {
                const std::size_t tokenLength = std::min(
                    token.size(), tokenPayload.size() - tokenStart);
                std::copy_n(token.begin(), tokenLength,
                            tokenPayload.begin() + tokenStart);
            }
        }

        if (!runDxfModelerCarrierRoundTrip(
                DRW::AC1018, payload,
                ("boundary-ascii-" + sizeLabel).c_str(), false)
            || !runDxfModelerCarrierRoundTrip(
                DRW::AC1021, payload,
                ("boundary-binary-" + sizeLabel).c_str(), true)
            || !runDxfModelerCarrierRoundTrip(
                DRW::AC1018, whitespacePayload,
                ("boundary-whitespace-ascii-" + sizeLabel).c_str(), false)
            || !runDxfModelerCarrierRoundTrip(
                DRW::AC1021, whitespacePayload,
                ("boundary-whitespace-binary-" + sizeLabel).c_str(), true)
            || !runDxfModelerCarrierRoundTrip(
                DRW::AC1018, tokenPayload,
                ("boundary-token-ascii-" + sizeLabel).c_str(), false)
            || !runDxfModelerCarrierRoundTrip(
                DRW::AC1021, tokenPayload,
                ("boundary-token-binary-" + sizeLabel).c_str(), true))
            return false;
    }
    return true;
}

struct DxfModelerCarrierSnapshot {
    DRW::ETYPE type {DRW::UNKNOWN};
    std::uint32_t handle {0};
    std::vector<std::uint8_t> payload;
};

bool readDxfModelerCarrierSnapshots(
        const std::filesystem::path& path,
        std::vector<DxfModelerCarrierSnapshot>& snapshots,
        bool& wholeFileRead) {
    if (!std::filesystem::is_regular_file(path))
        return false;

    dx_data data;
    dx_iface iface;
    const bool imported = iface.fileImport(path.string(), &data, false);
    wholeFileRead = imported;
    const dx_dxfReadOutcome& outcome = data.dxfReadOutcome;
    // Keep an OBJECTS-stage partial result visible for diagnostics, but the
    // caller must never count it as a full-file binary-DXF positive.
    const bool entitiesWereReached = imported
        || (outcome.readReturned && outcome.error == DRW::BAD_READ_OBJECTS);
    if (!entitiesWereReached || data.sourceFormat != dx_source_format::DXF
        || (!imported && (!outcome.headerDelivered
            || data.headerC.dxfSourceVersion() != DRW::AC1024))
        || (imported && data.sourceVersion != DRW::AC1024)) {
        std::cerr << "DXF modeler input admission failed: " << path
                  << " imported=" << imported
                  << " read=" << outcome.readReturned
                  << " operation=" << outcome.operationSucceeded
                  << " version=" << static_cast<int>(data.sourceVersion)
                  << " header-version="
                  << static_cast<int>(data.headerC.dxfSourceVersion())
                  << " format=" << static_cast<int>(data.sourceFormat)
                  << " error=" << static_cast<int>(outcome.error) << '\n';
        return false;
    }

    std::size_t entityCount = 0;
    std::size_t modelerCount = 0;
    const auto captureBlock = [&snapshots, &entityCount, &modelerCount](
                                  const dx_ifaceBlock* block) {
        if (block == nullptr)
            return true;
        for (const DRW_Entity* entity : block->ent) {
            ++entityCount;
            const auto* modeler = dynamic_cast<const DRW_ModelerGeometry*>(entity);
            if (modeler == nullptr)
                continue;
            ++modelerCount;
            if (modeler->modelerPayloadStatus()
                    != DRW_ModelerGeometry::PayloadStatus::CarrierBytesPresent
                || modeler->m_rawBytes.empty()
                || modeler->m_rawBytes.back() != '\n'
                || modeler->m_dxfPayloadChunks.empty()) {
                std::cerr << "incomplete modeler payload handle="
                          << modeler->handle << " status="
                          << modeler->modelerPayloadStatusName()
                          << " bytes=" << modeler->m_rawBytes.size()
                          << " chunks=" << modeler->m_dxfPayloadChunks.size()
                          << '\n';
                return false;
            }

            std::size_t expectedOffset = 0;
            for (std::size_t index = 0;
                 index < modeler->m_dxfPayloadChunks.size(); ++index) {
                const DRW_ModelerPayloadChunk& chunk =
                    modeler->m_dxfPayloadChunks[index];
                if (index != 0 && chunk.m_groupCode == 1u)
                    ++expectedOffset;
                if ((chunk.m_groupCode != 1 && chunk.m_groupCode != 3)
                    || chunk.m_length == 0 || chunk.m_length > 255u
                    || chunk.m_offset != expectedOffset
                    || chunk.m_offset > modeler->m_rawBytes.size()
                    || chunk.m_length
                        > modeler->m_rawBytes.size() - chunk.m_offset)
                {
                    std::cerr << "invalid modeler chunk handle="
                              << modeler->handle << " index=" << index
                              << " group=" << chunk.m_groupCode
                              << " offset=" << chunk.m_offset
                              << " length=" << chunk.m_length << '\n';
                    return false;
                }
                expectedOffset = chunk.m_offset + chunk.m_length;
            }
            if (expectedOffset + 1u != modeler->m_rawBytes.size())
                return false;

            DxfModelerCarrierSnapshot snapshot;
            snapshot.type = modeler->eType;
            snapshot.handle = modeler->handle;
            snapshot.payload.assign(modeler->m_rawBytes.begin(),
                                    modeler->m_rawBytes.end() - 1);
            snapshots.push_back(std::move(snapshot));
        }
        return true;
    };

    if (!captureBlock(data.mBlock))
        return false;
    for (const dx_ifaceBlock* block : data.blocks) {
        if (!captureBlock(block))
            return false;
    }
    if (snapshots.empty())
        std::cerr << "no typed modeler entities in DXF: entities="
                  << entityCount << " modelers=" << modelerCount << '\n';
    else if (!imported)
        std::cerr << "partial DXF carrier capture only; later OBJECTS stage "
                     "failed with error "
                  << static_cast<int>(outcome.error)
                  << "; this is not a whole-file positive\n";
    return !snapshots.empty();
}

bool runDxfModelerBinaryEncodingDiagnostic(
        const std::filesystem::path& asciiPath,
        const std::filesystem::path& binaryPath) {
    std::vector<DxfModelerCarrierSnapshot> asciiSnapshots;
    std::vector<DxfModelerCarrierSnapshot> binarySnapshots;
    bool asciiWholeFileRead = false;
    bool binaryWholeFileRead = false;
    if (!readDxfModelerCarrierSnapshots(asciiPath, asciiSnapshots,
                                        asciiWholeFileRead)
        || !readDxfModelerCarrierSnapshots(binaryPath, binarySnapshots,
                                           binaryWholeFileRead)
        || asciiSnapshots.size() != binarySnapshots.size()) {
        std::cerr << "modeler carrier read failed or record counts differ: ASCII="
                  << asciiSnapshots.size() << " Binary="
                  << binarySnapshots.size() << '\n';
        return false;
    }

    std::size_t payloadBytes = 0;
    for (std::size_t index = 0; index < asciiSnapshots.size(); ++index) {
        const DxfModelerCarrierSnapshot& ascii = asciiSnapshots[index];
        const DxfModelerCarrierSnapshot& binary = binarySnapshots[index];
        if (ascii.type != binary.type || ascii.handle != binary.handle
            || ascii.payload != binary.payload) {
            std::size_t mismatch = 0;
            const std::size_t commonSize = std::min(
                ascii.payload.size(), binary.payload.size());
            while (mismatch < commonSize
                   && ascii.payload[mismatch] == binary.payload[mismatch])
                ++mismatch;
            const int asciiByte = mismatch < ascii.payload.size()
                ? ascii.payload[mismatch] : -1;
            const int binaryByte = mismatch < binary.payload.size()
                ? binary.payload[mismatch] : -1;
            std::cerr << "ASCII/Binary modeler payload mismatch at record "
                      << index << " handle=" << ascii.handle << '/'
                      << binary.handle << " bytes=" << ascii.payload.size()
                      << '/' << binary.payload.size() << " first-difference="
                      << mismatch << " byte-values=" << asciiByte << '/'
                      << binaryByte << '\n';
            return false;
        }
        if (ascii.payload.size()
            > std::numeric_limits<std::size_t>::max() - payloadBytes)
            return false;
        payloadBytes += ascii.payload.size();
    }

    if (!asciiWholeFileRead || !binaryWholeFileRead) {
        std::cerr << "modeler carrier bytes matched, but full-file DXF parse "
                     "did not complete: ASCII=" << asciiWholeFileRead
                  << " Binary=" << binaryWholeFileRead
                  << "; no interoperability positive\n";
        return false;
    }

    std::cout << "full-file ASCII/Binary DXF modeler carrier comparison: "
              << binarySnapshots.size() << " matched carriers, "
              << payloadBytes << " exact payload bytes, AC1024\n";
    return true;
}

bool runDxfModelerEnvelopeRoundTrip(
    bool binary, const std::filesystem::path& directory, bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory
        / ("libdxfrw-ac1027-modeler-envelope-" + encoding + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    dx_data source;
    auto* historyTarget = new DRW_ModelerGeometry(DRW::E3DSOLID);
    historyTarget->handle = 0xFC10u;
    historyTarget->m_hasDxfModelerFlag = true;
    historyTarget->m_dxfModelerFlag = false;
    historyTarget->m_hasDxfModelerUid = true;
    historyTarget->m_dxfModelerUid =
        "{00000000-0000-0000-0000-000000000000}";
    source.mBlock->ent.push_back(historyTarget);

    auto* solid = new DRW_ModelerGeometry(DRW::E3DSOLID);
    solid->handle = 0xFC11u;
    solid->m_hasDxfModelerFlag = true;
    solid->m_dxfModelerFlag = true;
    solid->m_hasDxfModelerUid = true;
    solid->m_dxfModelerUid =
        "{1a113328-eb6d-d44d-824d-78b33668f9e7}";
    solid->m_historyHandle = historyTarget->handle;
    source.mBlock->ent.push_back(solid);

    dx_iface exporter;
    if (!exporter.fileExport(output.string(), DRW::AC1027, binary,
                             &source, false)) {
        std::filesystem::remove(output, ec);
        return false;
    }

    bool omitsLegacyVersion = true;
    if (!binary) {
        std::ifstream input(output);
        std::string codeLine;
        std::string valueLine;
        std::string section;
        std::string currentRecord;
        bool waitingForSectionName = false;
        bool foundModeler = false;
        bool foundVersionGroup = false;
        const auto trim = [](std::string& value) {
            const std::size_t first = value.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) {
                value.clear();
                return;
            }
            const std::size_t last = value.find_last_not_of(" \t\r\n");
            value = value.substr(first, last - first + 1);
        };
        while (std::getline(input, codeLine)
               && std::getline(input, valueLine)) {
            trim(codeLine);
            trim(valueLine);
            if (waitingForSectionName && codeLine == "2") {
                section = valueLine;
                waitingForSectionName = false;
                continue;
            }
            if (codeLine == "0" && valueLine == "SECTION") {
                waitingForSectionName = true;
                currentRecord.clear();
                continue;
            }
            if (codeLine == "0" && valueLine == "ENDSEC") {
                section.clear();
                currentRecord.clear();
                continue;
            }
            if (codeLine == "0")
                currentRecord = valueLine;
            if (section == "ENTITIES" && currentRecord == "3DSOLID") {
                foundModeler = true;
                if (codeLine == "70")
                    foundVersionGroup = true;
            }
        }
        omitsLegacyVersion = input.eof() && foundModeler
            && !foundVersionGroup;
    }

    dx_data imported;
    dx_iface importer;
    const bool importOk = importer.fileImport(output.string(), &imported,
                                               false);
    const DRW_ModelerGeometry* importedTarget = nullptr;
    const DRW_ModelerGeometry* importedSolid = nullptr;
    if (importOk) {
        for (const DRW_Entity* entity : imported.mBlock->ent) {
            if (entity == nullptr || entity->eType != DRW::E3DSOLID)
                continue;
            const auto* modeler =
                static_cast<const DRW_ModelerGeometry*>(entity);
            if (importedTarget == nullptr)
                importedTarget = modeler;
            else if (importedSolid == nullptr)
                importedSolid = modeler;
        }
    }
    const bool result = importOk && omitsLegacyVersion
        && importedTarget != nullptr && importedSolid != nullptr
        && importedTarget->handle != 0xFC10u
        && importedTarget->m_hasDxfModelerFlag
        && !importedTarget->m_dxfModelerFlag
        && importedTarget->m_hasDxfModelerUid
        && importedTarget->m_dxfModelerUid
            == "{00000000-0000-0000-0000-000000000000}"
        && importedSolid->handle != 0xFC11u
        && importedSolid->m_hasDxfModelerFlag
        && importedSolid->m_dxfModelerFlag
        && importedSolid->m_hasDxfModelerUid
        && importedSolid->m_dxfModelerUid
            == "{1a113328-eb6d-d44d-824d-78b33668f9e7}"
        && importedSolid->m_historyHandle == importedTarget->handle;
    if (!keepOutput || !result)
        std::filesystem::remove(output, ec);
    return result;
}

DRW_RawDxfSection makeLocalAcdsDataSection(
    const std::string& modelerHandle, bool includeOwnerHandle = true,
    bool duplicateOwnerHandle = false) {
    DRW_RawDxfSection section;
    section.m_name = "ACDSDATA";
    section.m_version = DRW::AC1027;
    section.m_groups.emplace_back(0, "ACDSSCHEMA");
    section.m_groups.emplace_back(90, static_cast<std::int32_t>(7));
    section.m_groups.emplace_back(1, "LocalGeneratedSchema");
    section.m_groups.emplace_back(0, "ACDSRECORD");
    section.m_groups.emplace_back(90, static_cast<std::int32_t>(9));
    section.m_groups.emplace_back(2, "AcDbDs::ID");
    section.m_groups.emplace_back(280, static_cast<std::int32_t>(10));
    if (includeOwnerHandle)
        section.m_groups.emplace_back(320, modelerHandle);
    if (duplicateOwnerHandle)
        section.m_groups.emplace_back(320, modelerHandle);
    section.m_groups.emplace_back(2, "ASM_Data");
    section.m_groups.emplace_back(280, static_cast<std::int32_t>(15));
    section.m_groups.emplace_back(94, static_cast<std::int32_t>(4));
    section.m_groups.emplace_back(310, std::string("41434453"));
    section.m_groups.emplace_back(0, "ACDSRECORD");
    section.m_groups.emplace_back(90, static_cast<std::int32_t>(10));
    section.m_groups.emplace_back(2, "OpaqueRecord");
    section.m_groups.emplace_back(320, std::string("FC21"));
    return section;
}

DRW_DataStorageSection makeLocalDataStorageSection(
    std::uint32_t handle, const std::vector<std::uint8_t>& payload,
    DRW::Version version = DRW::AC1027) {
    DRW_DataStorageSection section;
    section.m_name = "AcDb:AcDsPrototype_1b";
    section.m_version = version;
    section.payloadsRetained = true;
    section.schemaCount = 6;
    const std::array<const char*, 7> schemaPropertyNames = {
        "AcDbDs::ID", "Thumbnail_Data", "ASM_Data",
        "AcDbDs::TreatedAsObjectData", "AcDbDs::Legacy",
        "AcDs:Indexable", "AcDbDs::HandleAttribute"};
    section.schemaPropertyNameCount =
        static_cast<std::uint32_t>(schemaPropertyNames.size());
    for (const char* name : schemaPropertyNames)
        section.schemaPropertyNames.emplace_back(name);
    for (std::uint32_t index = 0; index < 6u; ++index) {
        DRW_DataStorageSchema schema;
        schema.index = index;
        const auto property = [](std::uint32_t nameIndex, const char* name,
                                 std::uint32_t type, std::uint32_t flags,
                                 std::uint16_t valueCount,
                                 std::vector<std::vector<std::uint8_t>> values) {
            DRW_DataStorageSchemaProperty result;
            result.nameIndex = nameIndex;
            result.name = name;
            result.type = type;
            result.flags = flags;
            result.valueCount = valueCount;
            result.values = std::move(values);
            return result;
        };
        switch (index) {
        case 0:
            schema.indexes = {4u, 5u};
            schema.properties.push_back(property(
                0u, schemaPropertyNames[0], 10u, 0u, 2u,
                {{6u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
                 {7u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}}));
            schema.properties.push_back(property(
                1u, schemaPropertyNames[1], 15u, 0u, 0u, {}));
            break;
        case 1:
            schema.indexes = {0u, 1u};
            schema.properties.push_back(property(
                0u, schemaPropertyNames[0], 10u, 0u, 2u,
                {{2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
                 {3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}}));
            schema.properties.push_back(property(
                2u, schemaPropertyNames[2], 15u, 0u, 0u, {}));
            break;
        case 2:
            schema.properties.push_back(property(
                3u, schemaPropertyNames[3], 1u, 0u, 0u, {}));
            break;
        case 3:
            schema.properties.push_back(property(
                4u, schemaPropertyNames[4], 1u, 0u, 0u, {}));
            break;
        case 4:
            schema.properties.push_back(property(
                5u, schemaPropertyNames[5], 1u, 0u, 0u, {}));
            break;
        case 5:
            schema.properties.push_back(property(
                6u, schemaPropertyNames[6], 7u, 8u, 1u, {{0u}}));
            break;
        }
        section.schemas.push_back(std::move(schema));
    }
    DRW_DataStorageRecord record;
    record.handle = handle;
    char handleText[9] = {};
    std::snprintf(handleText, sizeof(handleText), "%X", handle);
    record.handleKey = handleText;
    record.isHandleSafe = true;
    record.schemaIndex = 1;
    record.dataByteLength = static_cast<std::uint32_t>(payload.size());
    record.payload = payload;
    record.hasPayloadMarker = true;
    record.payloadMarkerOffset = 0;
    record.payloadMarkerLength = 15;
    record.payloadMarkerSection = "datastore";
    section.records.push_back(std::move(record));
    return section;
}

std::vector<std::uint8_t> makeLocalEmptyRecordAcDsBytes() {
    constexpr std::size_t headerSize = 56u;
    constexpr std::size_t segmentOffset = headerSize;
    constexpr std::size_t segmentSize = 64u;
    std::vector<std::uint8_t> bytes(headerSize + segmentSize, 0u);
    const auto putU16 = [&bytes](std::size_t offset, std::uint16_t value) {
        bytes[offset] = static_cast<std::uint8_t>(value);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
    };
    const auto putU32 = [&bytes](std::size_t offset, std::uint32_t value) {
        for (unsigned byte = 0; byte < 4u; ++byte)
            bytes[offset + byte] = static_cast<std::uint8_t>(value >> (byte * 8u));
    };
    const auto putU64 = [&putU32](std::size_t offset, std::uint64_t value) {
        putU32(offset, static_cast<std::uint32_t>(value));
        putU32(offset + 4u, static_cast<std::uint32_t>(value >> 32u));
    };
    putU32(4u, static_cast<std::uint32_t>(headerSize));
    putU32(12u, 1u);
    putU32(20u, 1u);
    putU32(24u, static_cast<std::uint32_t>(segmentOffset));
    putU32(32u, 1u);
    putU32(36u, UINT32_MAX);
    putU32(40u, UINT32_MAX);
    putU32(44u, UINT32_MAX);
    putU32(48u, UINT32_MAX);
    putU32(52u, static_cast<std::uint32_t>(bytes.size()));

    putU16(segmentOffset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
    const std::array<char, 6> segmentName{{'s', 'e', 'g', 'i', 'd', 'x'}};
    for (std::size_t byte = 0; byte < segmentName.size(); ++byte)
        bytes[segmentOffset + 2u + byte] =
            static_cast<std::uint8_t>(segmentName[byte]);
    putU32(segmentOffset + 8u, 0u);
    putU32(segmentOffset + 16u, static_cast<std::uint32_t>(segmentSize));
    putU32(segmentOffset + 24u, 1u);
    std::fill(bytes.begin() + static_cast<std::ptrdiff_t>(segmentOffset + 40u),
              bytes.begin() + static_cast<std::ptrdiff_t>(segmentOffset + 48u),
              0x55u);
    putU64(segmentOffset + 48u, segmentOffset);
    putU32(segmentOffset + 56u, static_cast<std::uint32_t>(segmentSize));
    return bytes;
}

struct LocalDataStorageWireRecord {
    std::uint32_t handle = 0;
    std::uint32_t schemaIndex = 0;
    std::vector<std::uint8_t> payload;
};
}
