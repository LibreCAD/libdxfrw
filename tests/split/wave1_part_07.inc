#line 14280 "tests/wave1_tests.cpp"
namespace {
enum class StandardObjectIdentityFault { None, LateFailure, DuplicateDictionary, DuplicateXRecord,
    DuplicateGroup, EntityCollision, PlannedEntity, PlannedTable,
    MissingMember, DictionaryAppend, XRecordAppend, Throw, FinalizeReject,
    GroupEntityCollision, GroupPlannedEntity, GroupPlannedTable,
    GroupRedirect, LateGroupChange, SharedGroupDestination, FixedGroupDestination,
    LateNamedDictionaryChange };
class StandardObjectIdentityWriter final : public dx_iface {
public:
    StandardObjectIdentityWriter() {
        cData = &storage;
        currentBlock = storage.mBlock;
        dictionary.handle = 0xA500u;
        dictionary.parentHandle = 0xCu;
        dictionary.m_entries = {{"VALUE", 0xA502u}};
        xrecord.handle = 0xA502u;
        xrecord.parentHandle = 0xA500u;
        xrecord.m_values.emplace_back(1, "source-object-identity");
    }
    void writeEntities() override {
        plannedObjectsUnpublished = dxfW->getWritingContext() != nullptr
            && dxfW->getWritingContext()->sourceHandleToWrittenObjectMap.empty()
            && !dxfW->dxfWriteSourceObjectHasIdentity(
                0xA503u, dxfW->remapObjectHandle(0xA503u), "GROUP", "OBJECTS");
        if (fault == StandardObjectIdentityFault::GroupPlannedEntity)
            (void)dxfW->preallocateEntityHandle(0xA503u);
        if (fault == StandardObjectIdentityFault::GroupPlannedTable)
            (void)dxfW->preallocateTableRecordHandle(0xA503u);
        if (fault == StandardObjectIdentityFault::GroupRedirect)
            dxfW->setHandleRemap({{0xA500u, 0xA510u}, {0xA501u, 0xA511u},
                                 {0xA502u, 0xA512u}, {0xA503u, 0xB503u}});
        if (fault == StandardObjectIdentityFault::LateGroupChange) {
            DRW_Group replacement;
            replacement.name = "LATE_REPLACEMENT";
            dxfW->setGroups({replacement});
        }
        if (fault == StandardObjectIdentityFault::LateNamedDictionaryChange) {
            DRW_Dictionary replacement;
            replacement.handle = dxfW->remapObjectHandle(0xA503u);
            dxfW->setNamedDictObjects({replacement});
        }
        if (fault == StandardObjectIdentityFault::PlannedEntity)
            (void)dxfW->preallocateEntityHandle(dictionary.handle);
        if (fault == StandardObjectIdentityFault::PlannedTable)
            (void)dxfW->preallocateTableRecordHandle(xrecord.handle);
        DRW_Line line;
        line.handle = fault == StandardObjectIdentityFault::GroupEntityCollision ? 0xA503u : 0xA100u;
        line.secPoint = DRW_Coord(1, 2, 3);
        if (referenceGroups)
            line.reactorHandles = {0xA503u};
        if (secondaryGroup)
            line.reactorHandles.push_back(0xA504u);
        (void)dxfW->writeLine(&line);
    }
    void writeObjects() override {
        callbacksEntered = true;
        auto* context = dxfW->getWritingContext();
        // Generated named dictionaries and GROUP records have already
        // serialized into the enclosing, still-uncommitted OBJECTS scope.
        stagedObjectsObserved = context != nullptr
            && context->sourceHandleToWrittenObjectMap.count(0xA501u) == 1u
            && (anonymousGroup
                || context->sourceHandleToWrittenObjectMap.count(0xA503u) == 1u);
        closedBeforeFinalize = !dxfW->dxfWriteSourceObjectHasIdentity(
            0xA501u, 0xA511u, "DICTIONARY", "OBJECTS");
        const auto appendFails = [this](bool dict) {
            RejectingStreambuf rejected;
            std::ostream sink(&rejected);
            std::ostream* parent = dxfW->writer->stream();
            dxfW->writer->setStream(&sink);
            const bool wrote = dict ? dxfW->writeDictionary(&dictionary)
                                    : dxfW->writeXRecord(&xrecord);
            dxfW->writer->setStream(parent);
            const auto* result = dxfW->getWritingContext();
            innerAppendRolledBack = !wrote && result != nullptr
                && result->sourceHandleToWrittenObjectMap.count(
                    dict ? dictionary.handle : xrecord.handle) == 0u
                && result->sourceHandleToWrittenObjectMap.count(0xA501u) == 1u;
        };
        if (fault == StandardObjectIdentityFault::DictionaryAppend) {
            appendFails(true);
            return;
        }
        if (!dxfW->writeDictionary(&dictionary))
            return;
        if (fault == StandardObjectIdentityFault::DuplicateDictionary) {
            (void)dxfW->writeDictionary(&dictionary);
            return;
        }
        if (fault == StandardObjectIdentityFault::XRecordAppend) {
            appendFails(false);
            return;
        }
        if (!dxfW->writeXRecord(&xrecord))
            return;
        if (fault == StandardObjectIdentityFault::DuplicateXRecord) {
            (void)dxfW->writeXRecord(&xrecord);
            return;
        }
        if (fault == StandardObjectIdentityFault::Throw)
            throw 17;
        if (fault == StandardObjectIdentityFault::LateFailure) {
            DRW_XRecord invalid;
            invalid.handle = 0xA599u;
            invalid.m_cloning = 6;
            (void)dxfW->writeXRecord(&invalid);
        }
    }
    bool finalizeDxfWrite() override {
        const auto* context = dxfW->getWritingContext();
        if (context == nullptr || dxfW->writer == nullptr)
            return false;
        inventory.clear();
        for (const auto& row : dxfW->writer->emittedRecords()) {
            const auto* record = dxfW->writer->recordInventoryName(row.recordName);
            const auto* section = dxfW->writer->recordInventoryName(row.sectionName);
            if (record == nullptr || section == nullptr ||
                row.handle > UINT32_MAX || row.ownerHandle > UINT32_MAX)
                return false;
            inventory.push_back({static_cast<std::uint32_t>(row.handle), *record, *section,
                                 static_cast<std::uint32_t>(row.ownerHandle), row.hasOwnerHandle});
        }
        const auto primary = context->sourceHandleToWrittenObjectMap.find(0xA503u);
        const auto group = std::find_if(inventory.begin(), inventory.end(),
            [this, context, primary](const auto& row) {
                return row.recordName == "GROUP" && (anonymousGroup
                    || (primary != context->sourceHandleToWrittenObjectMap.end()
                        && row.handle == primary->second));
            });
        if (group == inventory.end())
            return false;
        const auto valid = [this](std::uint32_t source, std::uint32_t emitted,
                                  const char* type, std::uint32_t owner) {
            return dxfW->dxfWriteSourceObjectHasIdentity(source, emitted, type, "OBJECTS")
                && (targetVersion <= DRW::AC1014
                    || dxfW->dxfWriteSourceObjectHasIdentity(source, emitted, type, "OBJECTS", owner))
                && !dxfW->dxfWriteSourceObjectHasIdentity(source, emitted, type, "ENTITIES")
                && !dxfW->dxfWriteSourceObjectHasIdentity(source, emitted + 1u, type, "OBJECTS")
                && !dxfW->dxfWriteSourceObjectHasIdentity(source, emitted, "LINE", "OBJECTS")
                && (targetVersion <= DRW::AC1014
                    || !dxfW->dxfWriteSourceObjectHasIdentity(source, emitted, type, "OBJECTS", 0xFFFFu));
        };
        identitiesObserved = valid(0xA500u, 0xA510u, "DICTIONARY", 0xCu)
            && valid(0xA501u, 0xA511u, "DICTIONARY", 0xCu)
            && valid(0xA502u, expectedXRecordHandle, "XRECORD", 0xA510u)
            && (anonymousGroup
                ? !dxfW->dxfWriteSourceObjectHasIdentity(0u, group->handle, "GROUP", "OBJECTS")
                : valid(0xA503u, group->handle, "GROUP", 0xDu))
            && !dxfW->dxfWriteSourceObjectHasIdentity(0xA5FFu, 0xA510u, "DICTIONARY", "OBJECTS")
            && !dxfW->dxfWriteSourceObjectHasIdentity(0xA100u, group->handle, "GROUP", "OBJECTS")
            && (nodSource == 0u
                ? !dxfW->dxfWriteSourceObjectHasIdentity(0xCu, 0xCu, "DICTIONARY", "OBJECTS")
                : valid(nodSource, 0xCu, "DICTIONARY", 0u))
            && (groupDictionarySource == 0u
                || valid(groupDictionarySource, 0xDu, "DICTIONARY", 0xCu))
            && (!secondaryGroup
                || (context->sourceHandleToWrittenObjectMap.count(0xA504u) == 1u
                    && valid(0xA504u, context->sourceHandleToWrittenObjectMap.at(0xA504u),
                             "GROUP", 0xDu)))
            && context->sourceHandleToWrittenObjectMap.size()
                == (anonymousGroup ? 3u : 4u) + (nodSource != 0u ? 1u : 0u)
                    + (groupDictionarySource != 0u ? 1u : 0u) + (secondaryGroup ? 1u : 0u);
        return plannedObjectsUnpublished && stagedObjectsObserved && closedBeforeFinalize && identitiesObserved
            && fault != StandardObjectIdentityFault::FinalizeReject;
    }
    dx_data storage;
    DRW_Dictionary dictionary;
    DRW_XRecord xrecord;
    StandardObjectIdentityFault fault{StandardObjectIdentityFault::None};
    DRW::Version targetVersion{DRW::AC1032};
    bool anonymousGroup{false};
    bool referenceGroups{false};
    bool secondaryGroup{false};
    std::uint32_t nodSource{0u};
    std::uint32_t groupDictionarySource{0u};
    std::uint32_t expectedXRecordHandle{0xA512u};
    bool callbacksEntered{false};
    bool plannedObjectsUnpublished{false};
    bool stagedObjectsObserved{false};
    bool closedBeforeFinalize{false};
    bool innerAppendRolledBack{false};
    bool identitiesObserved{false};
    std::vector<TestDxfRecordIdentity> inventory;
};

void testDxfStandardObjectIdentities(TestContext& t) {
    HandleAllocator planned;
    planned.reserve(0x40u);
    planned.reserveForWrite(0xA512u);
    planned.reserveForWrite(0xA512u);
    t.expect(planned.next() == 0x41u && planned.current() == 0xA513u
                 && !planned.isExplicitlyReserved(0xA512u),
             "per-write destination reservation is idempotent and disjoint from allocation");
    planned.resetGenerated();
    t.expect(planned.next() == 0x41u && planned.isExplicitlyReserved(0x40u),
             "per-write destinations expire without dropping caller-owned reservations");
    HandleAllocator exhausted;
    bool overflow = false;
    try { exhausted.reserveForWrite((std::numeric_limits<std::uint32_t>::max)()); }
    catch (const std::overflow_error&) { overflow = true; }
    t.expect(overflow && exhausted.next() == 0x30u,
             "unrepresentable destination reservation fails before changing allocator state");
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-standard-object-identities-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    if (std::filesystem::exists(path)) {
        t.expect(false, "source-object identity scratch path unexpectedly exists");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code ignored; std::filesystem::remove(path, ignored); }
    } cleanup{path};
    for (const bool binary : {false, true}) {
      for (const auto version : {DRW::AC1014, DRW::AC1015, DRW::AC1018,
              DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
       for (const auto fault : {StandardObjectIdentityFault::None, StandardObjectIdentityFault::LateFailure, StandardObjectIdentityFault::DuplicateDictionary,
               StandardObjectIdentityFault::DuplicateXRecord, StandardObjectIdentityFault::DuplicateGroup, StandardObjectIdentityFault::EntityCollision,
               StandardObjectIdentityFault::PlannedEntity, StandardObjectIdentityFault::PlannedTable, StandardObjectIdentityFault::MissingMember,
               StandardObjectIdentityFault::DictionaryAppend, StandardObjectIdentityFault::XRecordAppend, StandardObjectIdentityFault::Throw, StandardObjectIdentityFault::FinalizeReject,
               StandardObjectIdentityFault::GroupEntityCollision, StandardObjectIdentityFault::GroupPlannedEntity, StandardObjectIdentityFault::GroupPlannedTable,
               StandardObjectIdentityFault::GroupRedirect, StandardObjectIdentityFault::LateGroupChange, StandardObjectIdentityFault::SharedGroupDestination,
               StandardObjectIdentityFault::FixedGroupDestination, StandardObjectIdentityFault::LateNamedDictionaryChange}) {
        if (version != DRW::AC1021 && fault != StandardObjectIdentityFault::None)
            continue; // run the full fault/retry matrix once per encoding
        StandardObjectIdentityWriter source;
        source.fault = fault;
        source.targetVersion = version;
        if (fault == StandardObjectIdentityFault::EntityCollision) source.dictionary.handle = 0xA100u;
        dxfRW codec(path.string().c_str());
        source.dxfW = &codec;
        codec.setDxfWriteRecordInventoryEnabled(true, 4096u);
        codec.setHandleRemap({{0xA500u, 0xA510u}, {0xA501u, 0xA511u}, {0xA502u, 0xA512u}});
        if (fault == StandardObjectIdentityFault::SharedGroupDestination || fault == StandardObjectIdentityFault::FixedGroupDestination)
            codec.setHandleRemap({{0xA500u, 0xA510u}, {0xA501u, 0xA511u},
                                 {0xA502u, 0xA512u},
                                 {0xA503u, fault == StandardObjectIdentityFault::FixedGroupDestination ? 0xCu : 0xA512u}});
        DRW_Dictionary named;
        named.handle = 0xA501u;
        named.parentHandle = 0xCu;
        codec.setNamedDictObjects({named});
        codec.setRootDictEntries({{"DIRECT", "A510"}, {"NAMED", "A511"}});
        DRW_Group group;
        group.handle = 0xA503u;
        group.name = "IDENTITY_GROUP";
        group.m_entityHandles = {0xA100u};
        if (fault == StandardObjectIdentityFault::MissingMember) group.m_entityHandles.push_back(0xA199u);
        auto groups = std::vector<DRW_Group>{group};
        if (fault == StandardObjectIdentityFault::DuplicateGroup) {
            group.name = "SECOND_IDENTITY_GROUP";
            groups.push_back(group);
        }
        codec.setGroups(groups);
        const std::string sentinel = "STANDARD_OBJECT_IDENTITY_SENTINEL\n";
        { std::ofstream prior(path, std::ios::binary); prior << sentinel; }
        const bool written = codec.write(&source, version, binary);
        if (fault != StandardObjectIdentityFault::None) {
            std::ifstream prior(path, std::ios::binary);
            const std::string bytes(std::istreambuf_iterator<char>(prior), {});
            const auto* context = codec.getWritingContext();
            t.expect(!written && bytes == sentinel && context != nullptr
                         && context->sourceHandleToWrittenObjectMap.empty()
                         && codec.m_plannedDxfGroupSourceHandles.empty()
                         && codec.m_plannedDxfGroupHandles.empty()
                         && !codec.m_dxfGroupPlanFrozen,
                     "source-object failure rolls back OBJECTS bindings and preserves destination");
            if (fault == StandardObjectIdentityFault::DictionaryAppend || fault == StandardObjectIdentityFault::XRecordAppend)
                t.expect(source.innerAppendRolledBack,
                         "inner append failure retracts its object binding before outer rollback");
            source.fault = StandardObjectIdentityFault::None;
            source.dictionary.handle = 0xA500u;
            codec.setHandleRemap({{0xA500u, 0xA510u}, {0xA501u, 0xA511u},
                                  {0xA502u, 0xA512u}});
            groups.resize(1u);
            groups.front().m_entityHandles = {0xA100u};
            codec.setGroups(groups);
            source.callbacksEntered = source.identitiesObserved = false;
            source.stagedObjectsObserved = source.closedBeforeFinalize = false;
        }
        const bool retried = fault == StandardObjectIdentityFault::None ? written : codec.write(&source, version, binary);
        std::vector<TestDxfRecordIdentity> actual;
        const bool readBack = retried && readPublishedDxfRecordInventory(path, binary, actual);
        const bool sameInventory = readBack && sameTestDxfRecordInventory(source.inventory, actual);
        if (!retried || !source.identitiesObserved || !sameInventory) {
            const auto diagnostic = codec.getLastDiagnostic();
            std::cerr << "standard identity version=" << static_cast<int>(version)
                      << " binary=" << binary << " fault=" << static_cast<int>(fault)
                      << " retry=" << retried << " staged=" << source.stagedObjectsObserved
                      << " identities=" << source.identitiesObserved << " readBack=" << readBack
                      << " inventory=" << sameInventory << " diagnostic=" << diagnostic.code << '\n';
        }
        t.expect(retried && source.callbacksEntered && source.identitiesObserved
                     && sameInventory
                     && !codec.dxfWriteSourceObjectHasIdentity(0xA500u, 0xA510u, "DICTIONARY", "OBJECTS"),
                 "source-object identities match actual ASCII/Binary records and close after finalization");
       }
      }
      // Legacy callers may author a GROUP without a source handle. It still
      // serializes, but no source identity is invented for that record.
      StandardObjectIdentityWriter source;
      source.anonymousGroup = true;
      source.targetVersion = DRW::AC1032;
      dxfRW codec(path.string().c_str()); source.dxfW = &codec;
      codec.setDxfWriteRecordInventoryEnabled(true);
      codec.setHandleRemap({{0xA500u, 0xA510u}, {0xA501u, 0xA511u}, {0xA502u, 0xA512u}});
      DRW_Dictionary named; named.handle = 0xA501u; named.parentHandle = 0xCu;
      codec.setNamedDictObjects({named});
      DRW_Group group; group.name = "AUTHORED_GROUP"; group.m_entityHandles = {0xA100u};
      codec.setGroups({group});
      t.expect(codec.write(&source, DRW::AC1032, binary) && source.identitiesObserved,
               "authored zero-source GROUP preserves its existing route without an invented binding");
      for (int aliasMode = 0; aliasMode < 3; ++aliasMode) {
        StandardObjectIdentityWriter aliased;
        aliased.nodSource = aliasMode == 1 ? 0xCu : 0xA5F0u;
        aliased.groupDictionarySource = aliasMode == 1 ? 0xDu
            : aliasMode == 2 ? 0u : 0xA5F1u;
        dxfRW aliasedCodec(path.string().c_str()); aliased.dxfW = &aliasedCodec;
        aliasedCodec.setDxfWriteRecordInventoryEnabled(true);
        t.expect(!aliasedCodec.setGeneratedDictionarySourceHandles(0u, 0xA5F1u)
                     && !aliasedCodec.setGeneratedDictionarySourceHandles(0xA5F0u, 0xA5F0u)
                     && aliasedCodec.setGeneratedDictionarySourceHandles(
                         aliased.nodSource, aliased.groupDictionarySource),
                 "generated dictionary source declarations reject shared/unrooted identities");
        aliasedCodec.setNamedDictObjects({named});
        group.handle = 0xA503u;
        aliasedCodec.setGroups({group});
        std::map<std::uint32_t, std::uint32_t> remap{{0xA500u, 0xA510u},
            {0xA501u, 0xA511u}, {0xA502u, 0xA512u}, {0xA5F0u, 0xCu}, {0xA5F1u, 0xDu}};
        if (aliasMode == 0) {
            auto wrong = remap; wrong[0xA5F0u] = 0xA5F2u;
            aliasedCodec.setHandleRemap(std::move(wrong));
            const std::string sentinel = "GENERATED_DICTIONARY_ALIAS_SENTINEL";
            { std::ofstream prior(path, std::ios::binary); prior << sentinel; }
            const bool refused = !aliasedCodec.write(&aliased, DRW::AC1032, binary);
            std::ifstream prior(path, std::ios::binary);
            const std::string retained(std::istreambuf_iterator<char>(prior), {});
            t.expect(refused && retained == sentinel
                         && aliasedCodec.getWritingContext()->sourceHandleToWrittenObjectMap.empty(),
                     "a declaration with the wrong final root mapping refuses atomically");
        }
        aliasedCodec.setHandleRemap(remap);
        const bool wrote = aliasedCodec.write(&aliased, DRW::AC1032, binary);
        std::vector<TestDxfRecordIdentity> actual;
        t.expect(wrote && aliased.identitiesObserved
                     && readPublishedDxfRecordInventory(path, binary, actual)
                     && sameTestDxfRecordInventory(aliased.inventory, actual),
                 "generic/canonical/root-only aliases bind only actual C/D records with fresh retry");
        if (aliasMode == 0 && wrote) {
            const auto emitted = aliasedCodec.getWritingContext()->sourceHandleToWrittenObjectMap.find(0xA503u);
            t.expect(emitted != aliasedCodec.getWritingContext()->sourceHandleToWrittenObjectMap.end()
                         && emitted->second < 0xA5F2u,
                     "a failed temporary remap destination does not leak into the next write allocator");
        }
      }
      StandardObjectIdentityWriter high;
      high.expectedXRecordHandle = (std::numeric_limits<std::uint32_t>::max)() - 1u;
      dxfRW highCodec(path.string().c_str()); high.dxfW = &highCodec;
      highCodec.setDxfWriteRecordInventoryEnabled(true);
      highCodec.setHandleRemap({{0xA500u, 0xA510u}, {0xA501u, 0xA511u},
                               {0xA502u, high.expectedXRecordHandle}});
      highCodec.setNamedDictObjects({named});
      highCodec.setGroups({group});
      std::vector<TestDxfRecordIdentity> highActual;
      t.expect(highCodec.write(&high, DRW::AC1032, binary) && high.identitiesObserved
                   && highCodec.highWaterHandle() == (std::numeric_limits<std::uint32_t>::max)()
                   && readPublishedDxfRecordInventory(path, binary, highActual)
                   && sameTestDxfRecordInventory(high.inventory, highActual),
               "high remap destination preserves low allocation space and exact final identities/HANDSEED");
      for (const auto referenceVersion : {DRW::AC1014, DRW::AC1015, DRW::AC1018,
              DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
       for (const bool explicitGroupTargets : {false, true}) {
      StandardObjectIdentityWriter referenced;
      referenced.targetVersion = referenceVersion;
      referenced.referenceGroups = true;
      referenced.secondaryGroup = true;
      referenced.dictionary.m_entries.push_back({"BACKWARD_GROUP", 0xA503u});
      referenced.dictionary.m_entries.push_back({"BACKWARD_GROUP_2", 0xA504u});
      referenced.xrecord.m_values.emplace_back(340, std::string("A503"));
      referenced.xrecord.m_values.emplace_back(341, std::string("A504"));
      dxfRW references(path.string().c_str()); referenced.dxfW = &references;
      references.setDxfWriteRecordInventoryEnabled(true);
      std::map<std::uint32_t, std::uint32_t> referenceRemap{
          {0xA500u, 0xA510u}, {0xA501u, 0xA511u}, {0xA502u, 0xA512u}};
      if (explicitGroupTargets) {
          referenceRemap.emplace(0xA503u, 0xA513u);
          referenceRemap.emplace(0xA504u, 0xA514u);
      }
      references.setHandleRemap(referenceRemap);
      named.m_entries = {{"FORWARD_GROUP", 0xA503u}, {"FORWARD_GROUP_2", 0xA504u}};
      references.setNamedDictObjects({named});
      references.setRootDictEntries({{"DIRECT", "A510"}, {"NAMED", "A511"}});
      DRW_Group first = group;
      first.reactorHandles = {0xA504u};
      first.appData.push_back({{102, std::string("{ACAD_REACTORS")},
                               {330, std::string("A504")}, {102, std::string("}")}});
      DRW_Group second = group;
      second.handle = 0xA504u;
      second.name = "SECOND_REFERENCED_GROUP";
      second.reactorHandles = {0xA503u};
      references.setGroups(explicitGroupTargets ? std::vector<DRW_Group>{second, first}
                                                : std::vector<DRW_Group>{first, second});
      const bool referenceOutput = references.write(&referenced, referenceVersion, binary);
      dx_iface reader;
      dx_data imported;
      const bool referenceReadback = referenceOutput
          && reader.fileImport(path.string(), &imported, false);
      std::vector<TestDxfRecordIdentity> referenceInventory;
      const bool referenceInventoryMatches = referenceOutput
          && readPublishedDxfRecordInventory(path, binary, referenceInventory)
          && sameTestDxfRecordInventory(referenced.inventory, referenceInventory);
      const auto primaryBinding = references.getWritingContext()->sourceHandleToWrittenObjectMap.find(0xA503u);
      const auto secondaryBinding = references.getWritingContext()->sourceHandleToWrittenObjectMap.find(0xA504u);
      const auto& bindings = references.getWritingContext()->sourceHandleToWrittenObjectMap;
      const std::uint32_t primaryHandle = primaryBinding == bindings.end() ? 0u : primaryBinding->second;
      const std::uint32_t secondaryHandle = secondaryBinding == bindings.end() ? 0u : secondaryBinding->second;
      const auto primaryReadback = std::find_if(imported.groups.begin(), imported.groups.end(),
          [primaryHandle](const auto& value) { return value.handle == primaryHandle; });
      const auto secondaryReadback = std::find_if(imported.groups.begin(), imported.groups.end(),
          [secondaryHandle](const auto& value) { return value.handle == secondaryHandle; });
      const auto namedReadback = std::find_if(imported.dictionaries.begin(),
          imported.dictionaries.end(), [](const auto& value) { return value.handle == 0xA511u; });
      const auto directReadback = std::find_if(imported.dictionaries.begin(),
          imported.dictionaries.end(), [](const auto& value) { return value.handle == 0xA510u; });
      const auto xrecordReadback = std::find_if(imported.xRecords.begin(),
          imported.xRecords.end(), [](const auto& value) { return value.handle == 0xA512u; });
      const bool referencesMatch = referenceReadback && referenceInventoryMatches
          && primaryHandle != 0 && secondaryHandle != 0
          && primaryHandle != secondaryHandle
          && imported.mBlock->ent.size() == 1u
          && imported.mBlock->ent.front()->reactorHandles
              == std::vector<std::uint32_t>{primaryHandle, secondaryHandle}
          && namedReadback != imported.dictionaries.end() && namedReadback->m_entries.size() == 2u
          && namedReadback->m_entries.front().m_handle == primaryHandle
          && namedReadback->m_entries.back().m_handle == secondaryHandle
          && directReadback != imported.dictionaries.end() && directReadback->m_entries.size() == 3u
          && directReadback->m_entries[1].m_handle == primaryHandle
          && directReadback->m_entries.back().m_handle == secondaryHandle
          && primaryReadback != imported.groups.end() && secondaryReadback != imported.groups.end()
          && primaryReadback->reactorHandles == std::vector<std::uint32_t>{secondaryHandle}
          && secondaryReadback->reactorHandles == std::vector<std::uint32_t>{primaryHandle}
          && primaryReadback->m_entityHandles
              == std::vector<std::uint32_t>{imported.mBlock->ent.front()->handle}
          && secondaryReadback->m_entityHandles == primaryReadback->m_entityHandles
          && xrecordReadback != imported.xRecords.end() && xrecordReadback->m_dataEntries.size() == 3u
          && xrecordReadback->m_dataEntries[1].code() == 340
          && xrecordReadback->m_dataEntries.back().code() == 341
          && xrecordReadback->m_dataEntries.front().type() == DRW_Variant::STRING
          && std::string(xrecordReadback->m_dataEntries.front().c_str()) == "source-object-identity"
          && xrecordReadback->m_handleValues
              == std::vector<std::pair<int, std::uint32_t>>{{340, primaryHandle}, {341, secondaryHandle}};
      if (!referencesMatch) {
          std::cerr << "GROUP refs version=" << static_cast<int>(referenceVersion)
                    << " explicit=" << explicitGroupTargets << " binary=" << binary << " wrote=" << referenceOutput
                    << " read=" << referenceReadback << " entities=" << imported.mBlock->ent.size()
                    << " group=" << primaryHandle << ',' << secondaryHandle
                    << " staged=" << referenced.stagedObjectsObserved
                    << " identity=" << referenced.identitiesObserved
                    << " diagnostic=" << references.getLastDiagnostic().message
                    << " named=" << (namedReadback == imported.dictionaries.end() ? 0u : namedReadback->m_entries.size())
                    << " direct=" << (directReadback == imported.dictionaries.end() ? 0u : directReadback->m_entries.size())
                    << " xrecord=" << (xrecordReadback == imported.xRecords.end() ? 0u : xrecordReadback->m_dataEntries.size()) << '\n';
          if (!imported.mBlock->ent.empty()) {
              for (const auto target : imported.mBlock->ent.front()->reactorHandles)
                  std::cerr << " reactor=" << target;
          }
          if (namedReadback != imported.dictionaries.end())
              for (const auto& entry : namedReadback->m_entries) std::cerr << " named=" << entry.m_handle;
          if (directReadback != imported.dictionaries.end())
              for (const auto& entry : directReadback->m_entries) std::cerr << " direct=" << entry.m_handle;
          if (xrecordReadback != imported.xRecords.end())
              for (const auto& value : xrecordReadback->m_dataEntries)
                  if (value.type() == DRW_Variant::STRING) std::cerr << " xvalue=" << value.code() << ':' << value.c_str();
          std::cerr << '\n';
      }
      t.expect(referencesMatch,
               "entity reactors and forward/backward dictionary/XRECORD GROUP references use final identities");
       }
      }
    }
}

void testGeneratedDictionarySourceMetadata(TestContext& t) {
    using Edge = DRW_Dictionary::Entry::DxfHandleCode;
    class Source final : public dx_iface {
    public:
        Source() {
            cData = &storage;
            currentBlock = storage.mBlock;
            DRW_AppId app; app.name = "DICT_META";
            storage.appIds.push_back(app);
        }
        void writeEntities() override {
            DRW_Line line; line.handle = 0xA100u; line.secPoint.x = 1.0;
            (void)dxfW->writeLine(&line);
            if (lateMetadata)
                (void)dxfW->setGeneratedDictionarySourceRecords(nullptr, nullptr);
            if (lateRootEntries)
                dxfW->setRootDictEntries({{"REPLACED", "A510"}});
        }
        void writeObjects() override {
            if (rootOnly)
                return;
            DRW_XRecord value;
            value.handle = 0xA502u; value.parentHandle = 0xA5F0u;
            value.m_values.emplace_back(1, std::string("root-value"));
            value.m_values.emplace_back(90, 314);
            (void)dxfW->writeXRecord(&value);
            for (const auto pair : {std::pair<std::uint32_t, std::uint32_t>{0xA506u, 0xA5F0u},
                                     {0xA508u, 0xA5F1u}}) {
                DRW_Dictionary extension;
                extension.handle = pair.first; extension.parentHandle = pair.second;
                (void)dxfW->writeDictionary(&extension);
            }
            if (lateFailure) {
                DRW_XRecord invalid; invalid.handle = 0xA5FFu; invalid.m_cloning = 6;
                (void)dxfW->writeXRecord(&invalid);
            }
        }
        bool finalizeDxfWrite() override {
            identities = dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA5F0u, 0xCu, "DICTIONARY", "OBJECTS", 0u)
                && dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA5F1u, 0xDu, "DICTIONARY", "OBJECTS", 0xCu);
            if (rootOnly)
                identities = dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA5F0u, 0xCu, "DICTIONARY", "OBJECTS", 0u);
            return identities;
        }
        dx_data storage;
        bool lateMetadata{false}, lateRootEntries{false}, lateFailure{false}, identities{false}, rootOnly{false};
    };
    const auto rootSource = [] {
        auto root = std::make_unique<DRW_Dictionary>();
        root->handle = 0xA5F0u; root->hardOwner = 1; root->cloning = 2;
        root->xDictHandle = 0xA506u;
        root->reactorHandles = {0xA5F1u};
        root->appData.push_back({{102, std::string("{ROOT_META")}, {1, std::string("source-root")},
                                {320, std::string("DEADBEEF")}, {102, std::string("}")}});
        (void)root->addExtData(std::make_unique<DRW_Variant>(1001, std::string("DICT_META")));
        (void)root->addExtData(std::make_unique<DRW_Variant>(1000, std::string("root-eed-caf\xC3\xA9")));
        root->m_entries = {{"DIRECT_XREC", 0xA502u, Edge::SoftOwner},
                          {"acad_group", 0xA5F1u, Edge::HardOwner},
                          {"CUSTOM_\xC3\x89", 0xA500u, Edge::SoftOwner},
                          {"UNSELECTED", 0u, Edge::SoftOwner}};
        return root;
    };
    const auto groupSource = [] {
        auto groups = std::make_unique<DRW_Dictionary>();
        groups->handle = 0xA5F1u; groups->parentHandle = 0xA5F0u;
        groups->hardOwner = 0; groups->cloning = 3;
        groups->xDictHandle = 0xA508u;
        groups->reactorHandles = {0xA5F0u};
        groups->appData.push_back({{102, std::string("{ACAD_REACTORS")},
                                  {330, std::string("A5F0")}, {102, std::string("}")}});
        (void)groups->addExtData(std::make_unique<DRW_Variant>(1001, std::string("DICT_META")));
        (void)groups->addExtData(std::make_unique<DRW_Variant>(1000, std::string("group-eed")));
        groups->m_entries = {{"SECOND", 0xA504u, Edge::HardOwner},
                            {"FIRST", 0xA503u, Edge::SoftOwner}};
        return groups;
    };
    const auto path = std::filesystem::temp_directory_path() / ("libdxfrw-source-dictionaries-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    if (std::filesystem::exists(path)) { t.expect(false, "dictionary scratch path exists"); return; }
    struct Cleanup { std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    for (const bool binary : {false, true}) {
      for (const auto version : {DRW::AC1014, DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                 DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
       for (int fault = 0; fault < 9; ++fault) {
        if (fault != 0 && version != DRW::AC1021) continue;
        Source source;
        dxfRW codec(path.string().c_str()); source.dxfW = &codec;
        codec.setDxfWriteRecordInventoryEnabled(true);
        codec.setHandleRemap({{0xA5F0u, 0xCu}, {0xA5F1u, 0xDu}, {0xA500u, 0xA510u},
                             {0xA502u, 0xA512u}, {0xA506u, 0xA516u}, {0xA508u, 0xA518u}});
        DRW_Dictionary named; named.handle = 0xA500u; named.parentHandle = 0xA5F0u;
        codec.setNamedDictObjects({named});
        // Reverse requested root order deliberately; retained source keys have
        // their own order, spelling and hard/soft ownership roles.
        codec.setRootDictEntries({{"CUSTOM_\xC3\x89", "A510"}, {"DIRECT_XREC", "A512"}});
        DRW_Group first; first.handle = 0xA503u; first.name = "FIRST";
        first.m_entityHandles = {0xA100u};
        DRW_Group second = first; second.handle = 0xA504u; second.name = "SECOND";
        codec.setGroups({first, second});
        auto root = rootSource(); auto groups = groupSource();
        if (fault == 1) groups->m_entries.pop_back();
        if (fault == 2) groups->m_entries.front().m_name = "RENAMED";
        if (fault == 3) groups->m_entries.front().m_dxfHandleCode = static_cast<Edge>(351);
        if (fault == 4) source.lateMetadata = true;
        if (fault == 5) source.lateFailure = true;
        if (fault == 6) codec.setRootDictEntries({{"CUSTOM_\xC3\x89", "A511"}, {"DIRECT_XREC", "A512"}});
        if (fault == 7) (void)root->addExtData(std::make_unique<DRW_Variant>(1070, 70001));
        if (fault == 8) source.lateRootEntries = true;
        const bool admitted = codec.setGeneratedDictionarySourceRecords(std::move(root), std::move(groups));
        t.expect(admitted == (fault != 3),
                 "source dictionary setup owns a bounded snapshot and rejects invalid edge roles");
        const std::string sentinel = "GENERATED_DICTIONARY_METADATA_SENTINEL";
        { std::ofstream previous(path, std::ios::binary); previous << sentinel; }
        bool wrote = admitted && codec.write(&source, version, binary);
        if (fault != 0) {
            std::ifstream previous(path, std::ios::binary);
            t.expect(!wrote && std::string(std::istreambuf_iterator<char>(previous), {}) == sentinel
                         && codec.getWritingContext()->sourceHandleToWrittenObjectMap.empty(),
                     "metadata/membership/callback failure retracts generated identities and preserves output");
            previous.close();
            source.lateMetadata = source.lateRootEntries = source.lateFailure = false;
            codec.setRootDictEntries({{"CUSTOM_\xC3\x89", "A510"}, {"DIRECT_XREC", "A512"}});
            t.expect(codec.setGeneratedDictionarySourceRecords(rootSource(), groupSource()),
                     "failed write permits corrected owned source metadata");
            wrote = codec.write(&source, version, binary);
        }
        dx_iface reader; dx_data decoded;
        const bool read = wrote && source.identities && reader.fileImport(path.string(), &decoded, false);
        const auto groupDictionary = std::find_if(decoded.dictionaries.begin(), decoded.dictionaries.end(),
            [](const auto& value) { return value.handle == 0xDu; });
        const auto rootValue = std::find_if(decoded.xRecords.begin(), decoded.xRecords.end(),
            [](const auto& value) { return value.handle == 0xA512u; });
        const auto common = [](const DRW_Dictionary& value, std::uint32_t reactor,
                               std::uint32_t extension, const char* text) {
            return value.reactorHandles == std::vector<std::uint32_t>{reactor}
                && value.xDictHandle == extension && value.extData.size() == 2u
                && value.extData.back()->type() == DRW_Variant::STRING
                && std::string(value.extData.back()->c_str()) == text;
        };
        const auto& bindings = codec.getWritingContext()->sourceHandleToWrittenObjectMap;
        const auto rawMetadata = std::find_if(decoded.namedObjectDictionary.appData.begin(),
            decoded.namedObjectDictionary.appData.end(), [](const auto& group) {
                return !group.empty() && group.front().type() == DRW_Variant::STRING
                    && std::string(group.front().c_str()) == "ROOT_META";
            });
        bool rawMetadataMatches = rawMetadata != decoded.namedObjectDictionary.appData.end()
            && rawMetadata->size() == 4u;
        if (rawMetadataMatches) {
            auto value = std::next(rawMetadata->begin());
            rawMetadataMatches = value->code() == 1 && value->type() == DRW_Variant::STRING
                && std::string(value->c_str()) == "source-root";
            ++value;
            rawMetadataMatches = rawMetadataMatches && value->code() == 320
                && value->type() == DRW_Variant::STRING && std::string(value->c_str()) == "DEADBEEF";
        }
        const auto& rootEntries = decoded.namedObjectDictionary.m_entries;
        const auto plotDictionary = std::find_if(
            decoded.dictionaryWithDefaults.begin(), decoded.dictionaryWithDefaults.end(),
            [&rootEntries](const DRW_DictionaryWithDefault& dictionary) {
                return rootEntries.size() == 4u && dictionary.handle == rootEntries[3].m_handle;
            });
        const bool plotGraph = version <= DRW::AC1014 ? rootEntries.size() == 3u
            : rootEntries.size() == 4u && rootEntries[3].m_name == "ACAD_PLOTSTYLENAME"
                && rootEntries[3].m_dxfHandleCode == Edge::SoftOwner
                && plotDictionary != decoded.dictionaryWithDefaults.end()
                && plotDictionary->parentHandle == 0xCu
                && plotDictionary->m_defaultEntryHandle != 0u
                && plotDictionary->m_entries.size() == 1u
                && plotDictionary->m_entries[0].m_name == "Normal"
                && plotDictionary->m_entries[0].m_handle == plotDictionary->m_defaultEntryHandle;
        const bool retained = read && decoded.hasNamedObjectDictionary
            && rootValue != decoded.xRecords.end() && rootValue->parentHandle == 0xCu
            && rootValue->m_dataEntries.size() == 2u
            && rootValue->m_dataEntries[0].code() == 1
            && rootValue->m_dataEntries[0].type() == DRW_Variant::STRING
            && std::string(rootValue->m_dataEntries[0].c_str()) == "root-value"
            && rootValue->m_dataEntries[1].code() == 90
            && rootValue->m_dataEntries[1].type() == DRW_Variant::INTEGER
            && rootValue->m_dataEntries[1].i_val() == 314
            && decoded.namedObjectDictionary.parentHandle == 0
            && decoded.namedObjectDictionary.hardOwner == 1 && decoded.namedObjectDictionary.cloning == 2
            && common(decoded.namedObjectDictionary, 0xDu, 0xA516u, "root-eed-caf\xC3\xA9")
            && rawMetadataMatches
            && plotGraph
            && decoded.namedObjectDictionary.m_entries[0].m_name == "DIRECT_XREC"
            && decoded.namedObjectDictionary.m_entries[0].m_handle == 0xA512u
            && decoded.namedObjectDictionary.m_entries[0].m_dxfHandleCode == Edge::SoftOwner
            && decoded.namedObjectDictionary.m_entries[1].m_name == "acad_group"
            && decoded.namedObjectDictionary.m_entries[1].m_handle == 0xDu
            && decoded.namedObjectDictionary.m_entries[1].m_dxfHandleCode == Edge::HardOwner
            && decoded.namedObjectDictionary.m_entries[2].m_name == "CUSTOM_\xC3\x89"
            && groupDictionary != decoded.dictionaries.end() && groupDictionary->parentHandle == 0xCu
            && groupDictionary->hardOwner == 0 && groupDictionary->cloning == 3
            && common(*groupDictionary, 0xCu, 0xA518u, "group-eed")
            && groupDictionary->m_entries.size() == 2u
            && groupDictionary->m_entries[0].m_name == "SECOND"
            && bindings.count(0xA504u) == 1u
            && groupDictionary->m_entries[0].m_handle == bindings.at(0xA504u)
            && groupDictionary->m_entries[0].m_dxfHandleCode == Edge::HardOwner
            && groupDictionary->m_entries[1].m_name == "FIRST"
            && bindings.count(0xA503u) == 1u
            && groupDictionary->m_entries[1].m_handle == bindings.at(0xA503u)
            && groupDictionary->m_entries[1].m_dxfHandleCode == Edge::SoftOwner;
        if (!retained) std::cerr << "dictionary metadata version=" << static_cast<int>(version)
            << " binary=" << binary << " fault=" << fault << " wrote=" << wrote
            << " read=" << read << " diagnostic=" << codec.getLastDiagnostic().message << '\n';
        t.expect(retained, "C/D metadata, original key order/edge roles and EED survive actual readback");
       }
      }
    }
    dxfRW bounded("");
    auto empty = std::make_unique<DRW_Dictionary>(); empty->handle = 0xA5F0u;
    t.expect(bounded.setGeneratedDictionarySourceRecords(std::move(empty), nullptr, sizeof(DRW_Dictionary)),
             "exact visible source metadata byte boundary is admitted");
    const auto retainedAlias = bounded.m_generatedNodSourceHandle;
    empty = std::make_unique<DRW_Dictionary>(); empty->handle = 0xA5F2u;
    t.expect(!bounded.setGeneratedDictionarySourceRecords(std::move(empty), nullptr, sizeof(DRW_Dictionary) - 1u)
                 && bounded.m_generatedNodSourceHandle == retainedAlias
                 && !bounded.setGeneratedDictionarySourceHandles(0xA5F2u, 0u),
             "one-byte overflow and alias relabel refuse without replacing accepted metadata");
    for (int invalid = 0; invalid < 7; ++invalid) {
        auto root = rootSource(); auto groups = groupSource();
        if (invalid == 0) root->parentHandle = 1u;
        if (invalid == 1) groups->parentHandle = 1u;
        if (invalid == 2) groups->handle = root->handle;
        if (invalid == 3) root->m_entries[1].m_handle = 1u;
        if (invalid == 4) root->m_entries.push_back(root->m_entries.front());
        if (invalid == 5) root->countCap = DRW_DictionaryCountCap{};
        if (invalid == 6) root->setDwgCommonObjectState(0, 0, true);
        t.expect(!bounded.setGeneratedDictionarySourceRecords(std::move(root), std::move(groups))
                     && bounded.m_generatedNodSourceHandle == retainedAlias,
                 "invalid/ambiguous/incomplete/unmapped common source metadata preserves prior setup");
    }
    empty = std::make_unique<DRW_Dictionary>(); empty->handle = 0xA5F2u;
    empty->reactorHandles.resize(DRW_TableEntry::kMaxExtendedDataItems + 1u, 0xA500u);
    t.expect(!bounded.setGeneratedDictionarySourceRecords(std::move(empty), nullptr)
                 && bounded.m_generatedNodSourceHandle == retainedAlias
                 && !bounded.setGeneratedDictionarySourceRecords(nullptr, nullptr, 64u * 1024u * 1024u + 1u)
                 && bounded.m_generatedNodSourceHandle == retainedAlias,
             "aggregate common-item overflow and an enlarged hard-byte cap cannot replace accepted metadata");
    t.expect(bounded.setGeneratedDictionarySourceRecords(nullptr, nullptr)
                 && bounded.m_generatedNodSourceHandle == 0u,
             "explicit reset clears owned generated metadata and aliases");
    // New source-preservation setup cannot silently disappear in a target
    // whose writer never visits the OBJECTS section.
    Source unsupported;
    unsupported.rootOnly = true;
    dxfRW legacy(path.string().c_str()); unsupported.dxfW = &legacy;
    legacy.setDxfWriteRecordInventoryEnabled(true);
    legacy.setHandleRemap({{0xA5F0u, 0xCu}});
    auto rootOnly = std::make_unique<DRW_Dictionary>(); rootOnly->handle = 0xA5F0u;
    t.expect(legacy.setGeneratedDictionarySourceRecords(std::move(rootOnly), nullptr),
             "root-only source setup is independent of eventual target selection");
    { std::ofstream previous(path); previous << "LEGACY_DICTIONARY_SENTINEL"; }
    t.expect(!legacy.write(&unsupported, DRW::AC1009, false)
                 && legacy.getLastDiagnostic().code == "generated-dictionary-target-profile",
             "non-OBJECTS target refuses source metadata instead of silently discarding it");
    std::ifstream previous(path);
    t.expect(std::string(std::istreambuf_iterator<char>(previous), {}) == "LEGACY_DICTIONARY_SENTINEL",
             "unsupported dictionary target leaves destination intact");
    previous.close();
    t.expect(legacy.write(&unsupported, DRW::AC1032, false) && unsupported.identities,
             "same codec recovers from unsupported target with root-only metadata and generated empty D");
}

void testDxfWriterEmittedHandleInventory(TestContext& t) {
    std::vector<std::uint64_t> asciiHandles;
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        writer->setRecordInventoryEnabled(true, 8u);

        bool wrote = writer->writeString(0, "SECTION")
            && writer->writeString(2, "HEADER")
            && writer->writeString(9, "$HANDSEED")
            && writer->writeString(5, "F000")
            && writer->writeString(0, "ENDSEC")
            && writer->writeString(0, "SECTION")
            && writer->writeString(2, "ENTITIES");
        {
            DxfWriterRecordScope line(*writer);
            wrote = wrote && writer->writeString(0, "LINE")
                && writer->writeString(5, "A");
            bool rolledBackOwner = false;
            {
                DxfWriterRecordScope owner(*writer);
                rolledBackOwner = writer->writeString(102, "{ACAD_REACTORS")
                    && writer->writeString(330, "2F");
            }
            wrote = wrote && rolledBackOwner
                && writer->writeString(102, "{ACAD_REACTORS")
                && writer->writeString(330, "3F")
                && writer->writeString(102, "}")
                && writer->writeString(330, "1F")
                && line.commit();
        }
        {
            DxfWriterRecordScope rolledBack(*writer);
            wrote = wrote && writer->writeString(0, "CIRCLE")
                && writer->writeString(5, "B");
            {
                DxfWriterRecordScope nested(*writer);
                wrote = wrote && writer->writeString(0, "POINT")
                    && writer->writeString(5, "C")
                    && nested.commit();
            }
            // Deliberately leave the enclosing scope uncommitted. The nested
            // commit must roll back with its parent, both in bytes and ledger.
        }
        wrote = wrote && writer->writeString(0, "ENDSEC")
            && writer->writeString(0, "SECTION")
            && writer->writeString(2, "TABLES");
        {
            DxfWriterRecordScope dimstyle(*writer);
            wrote = wrote && writer->writeString(0, "DIMSTYLE")
                && writer->writeString(105, "2B")
                && dimstyle.commit();
        }
        wrote = wrote && writer->writeString(0, "ENDSEC")
            && writer->writeString(0, "SECTION")
            && writer->writeString(2, "OBJECTS")
            && writer->writeString(0, "XRECORD")
            && writer->writeString(5, "3B")
            && writer->writeString(100, "AcDbXrecord")
            && writer->writeString(330, "4B")
            && writer->writeString(0, "ENDSEC")
            && writer->writeString(0, "EOF")
            && writer->writeString(0, "WIRE_END");

        const bool inventoryFinalized = writer->finalizeRecordInventory();
        const std::vector<std::uint64_t> handles =
            writer->emittedRecordHandles();
        t.expect(wrote && inventoryFinalized
                     && handles == std::vector<std::uint64_t>{0xAu, 0x2Bu, 0x3Bu}
                     && writer->recordHandleHasIdentity(
                         0xAu, "line", "entities")
                     && writer->recordHandleHasIdentity(
                         0x2Bu, "DIMSTYLE", "TABLES"),
                 "DXF record inventory tracks normalized type/section and rolled-back handles");
        t.expect(writer->recordHandleHasOwner(0xAu, 0x1Fu)
                     && !writer->recordHandleHasOwner(0xAu, 0x2Fu)
                     && !writer->recordHandleHasOwner(0xAu, 0x3Fu)
                     && !writer->recordHandleHasOwner(0x3Bu, 0x4Bu),
                 "DXF owner inventory skips reactors/body handles and restores application depth on rollback");
        if (binary)
            t.expect(handles == asciiHandles,
                     "ASCII and binary writer handle inventories agree");
        else
            asciiHandles = handles;

        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        t.expect(ended, "DXF handle inventory test output remains framed");
        t.expect(std::find(tags.begin(), tags.end(), "5:A") != tags.end()
                     && std::find(tags.begin(), tags.end(), "105:2B") != tags.end()
                     && std::find(tags.begin(), tags.end(), "0:CIRCLE") == tags.end()
                     && std::find(tags.begin(), tags.end(), "0:POINT") == tags.end(),
                 "DXF handle inventory matches committed output bytes");
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterAscii>(&output));
        writer->setRecordInventoryEnabled(true, 8u);
        bool wrote = writer->writeString(0, "SECTION")
            && writer->writeString(2, "ENTITIES")
            && writer->writeString(0, "LINE")
            && writer->writeString(5, "100000000");
        {
            DxfWriterRecordScope owner(*writer);
            wrote = wrote && writer->writeString(330, "100000002");
        }
        wrote = wrote && writer->writeString(330, "100000001")
            && writer->writeString(0, "POINT")
            && writer->writeString(5, "FFFFFFFFFFFFFFFF")
            && writer->writeString(0, "ENDSEC")
            && writer->finalizeRecordInventory();
        t.expect(wrote
                     && writer->recordHandleCount(UINT64_C(0x100000000)) == 1u
                     && writer->recordHandleHasOwner(UINT64_C(0x100000000),
                                                     UINT64_C(0x100000001))
                     && !writer->recordHandleHasOwner(UINT64_C(0x100000000),
                                                      UINT64_C(0x100000002))
                     && writer->largestEmittedRecordHandle() == UINT64_MAX
                     && writer->hasWideRecordOwner(),
                 "DXF inventory preserves wide identities and rollback owners");

        // Exercise the public query against a wide owner too. Production
        // publication of wide owners remains deliberately refused.
        dxfRW queryProbe("unused.dxf");
        queryProbe.writer = std::move(writer);
        queryProbe.m_dxfWriteAttemptActive = true;
        t.expect(queryProbe.dxfWriteRecordHandleCount64(UINT64_C(0x100000000)) == 1u
                     && queryProbe.dxfWriteRecordHasIdentity64(UINT64_C(0x100000000), "LINE", "ENTITIES")
                     && queryProbe.dxfWriteRecordHasOwner64(UINT64_C(0x100000000), UINT64_C(0x100000001))
                     && !queryProbe.dxfWriteRecordHasOwner64(UINT64_C(0x100000000), UINT64_C(1))
                     && !queryProbe.dxfWriteRecordHasIdentity64(UINT64_C(0x200000000), "LINE", "ENTITIES"),
                 "DXF public inventory queries retain full self and owner identities");
        queryProbe.m_writeError = true;
        t.expect(queryProbe.dxfWriteRecordHandleCount64(UINT64_C(0x100000000)) == 0u
                     && !queryProbe.dxfWriteRecordHasIdentity64(UINT64_C(0x100000000), "LINE", "ENTITIES")
                     && !queryProbe.dxfWriteRecordHasOwner64(UINT64_C(0x100000000), UINT64_C(0x100000001)),
                 "DXF wide inventory queries refuse a failed write");
        writer = std::move(queryProbe.writer);
        queryProbe.m_dxfWriteAttemptActive = false;

        std::ostringstream ownersOutput;
        std::unique_ptr<dxfWriter> owners = binary
            ? std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterBinary>(&ownersOutput))
            : std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterAscii>(&ownersOutput));
        owners->setRecordInventoryEnabled(true, 8u);
        bool ownerWrote = owners->writeString(0, "SECTION")
            && owners->writeString(2, "ENTITIES")
            && owners->writeString(0, "LINE")
            && owners->writeString(5, "100000010")
            && owners->writeString(330, "10");
        bool rejectedDuplicate = false;
        {
            DxfWriterRecordScope duplicateOwner(*owners);
            ownerWrote = ownerWrote && owners->writeString(330, "10");
            rejectedDuplicate = !owners->recordHandleHasOwner(
                UINT64_C(0x100000010), 0x10u);
        }
        const bool restoredOwner = owners->recordHandleHasOwner(
            UINT64_C(0x100000010), 0x10u);
        ownerWrote = ownerWrote && owners->writeString(102, "{ACAD_REACTORS")
            && owners->writeString(330, "100000099")
            && owners->writeString(102, "}")
            && owners->writeString(100, "AcDbEntity")
            && owners->writeString(330, "100000098")
            && owners->writeString(0, "POINT")
            && owners->writeString(5, "100000011")
            && owners->writeString(330, "11")
            && owners->writeString(330, "11")
            && owners->writeString(100, "AcDbEntity")
            && owners->writeString(0, "CIRCLE")
            && owners->writeString(5, "100000012")
            && owners->writeString(330, "12")
            && owners->writeString(330, "100000013")
            && owners->writeString(100, "AcDbEntity")
            && owners->writeString(0, "ENDSEC")
            && owners->finalizeRecordInventory();
        t.expect(ownerWrote && rejectedDuplicate && restoredOwner
                     && owners->recordHandleHasOwner(UINT64_C(0x100000010), 0x10u)
                     && !owners->recordHandleHasOwner(UINT64_C(0x100000011), 0x11u)
                     && !owners->recordHandleHasOwner(UINT64_C(0x100000012), 0x12u)
                     && !owners->recordHandleHasOwner(UINT64_C(0x100000012), UINT64_C(0x100000013))
                     && owners->hasWideRecordOwner(),
                 "DXF owner inventory rejects duplicate common owners, ignores reactor/body references, and rolls back ambiguity");
        queryProbe.writer = std::move(owners);
        queryProbe.m_writeError = false;
        queryProbe.m_dxfWriteAttemptActive = true;
        t.expect(queryProbe.dxfWriteRecordHasOwner64(UINT64_C(0x100000010), 0x10u)
                     && !queryProbe.dxfWriteRecordHasOwner64(UINT64_C(0x100000011), 0x11u)
                     && !queryProbe.dxfWriteRecordHasOwner64(UINT64_C(0x100000012), UINT64_C(0x100000013)),
                 "DXF public wide-owner query refuses ambiguous common-header roles");
        owners = std::move(queryProbe.writer);
        queryProbe.m_dxfWriteAttemptActive = false;

        std::ostringstream duplicates;
        std::unique_ptr<dxfWriter> duplicate = binary
            ? std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterBinary>(&duplicates))
            : std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterAscii>(&duplicates));
        duplicate->setRecordInventoryEnabled(true, 4u);
        const bool duplicateWritten = duplicate->writeString(0, "SECTION")
            && duplicate->writeString(2, "ENTITIES")
            && duplicate->writeString(0, "LINE")
            && duplicate->writeString(5, "100000000")
            && duplicate->writeString(0, "POINT")
            && duplicate->writeString(5, "0000000100000000");
        queryProbe.writer = std::move(duplicate);
        queryProbe.m_writeError = false;
        queryProbe.m_dxfWriteAttemptActive = true;
        t.expect(queryProbe.dxfWriteRecordHandleCount64(UINT64_C(0x100000000)) == 2u
                     && !queryProbe.dxfWriteRecordHasIdentity64(UINT64_C(0x100000000), "LINE", "ENTITIES")
                     && !queryProbe.dxfWriteRecordHasOwner64(UINT64_C(0x100000000), UINT64_C(1)),
                 "DXF wide inventory identity rejects duplicate numeric handles before finalization");
        duplicate = std::move(queryProbe.writer);
        queryProbe.m_dxfWriteAttemptActive = false;
        t.expect(duplicateWritten && !duplicate->finalizeRecordInventory(),
                 "DXF inventory detects equivalent wide handle spellings");
    }

    std::ostringstream limitedOutput;
    dxfWriterAscii limitedWriter(&limitedOutput);
    limitedWriter.setRecordInventoryEnabled(true, 1u);
    bool withinLimit = false;
    {
        DxfWriterRecordScope line(limitedWriter);
        withinLimit = limitedWriter.writeString(0, "LINE")
            && limitedWriter.writeString(5, "1") && line.commit();
    }
    {
        DxfWriterRecordScope circle(limitedWriter);
        (void)limitedWriter.writeString(0, "CIRCLE");
        (void)limitedWriter.writeString(5, "2");
    }
    t.expect(withinLimit && limitedWriter.hasWriteError()
                 && limitedWriter.emittedRecordHandles()
                        == std::vector<std::uint64_t>{1u},
             "DXF handle inventory limit stays sticky across scope rollback");

    std::ostringstream duplicateOutput;
    dxfWriterAscii duplicateWriter(&duplicateOutput);
    duplicateWriter.setRecordInventoryEnabled(true, 4u);
    const bool wroteDuplicates = duplicateWriter.writeString(0, "SECTION")
        && duplicateWriter.writeString(2, "ENTITIES")
        && duplicateWriter.writeString(0, "LINE")
        && duplicateWriter.writeString(5, "1")
        && duplicateWriter.writeString(0, "CIRCLE")
        && duplicateWriter.writeString(5, "1");
    t.expect(wroteDuplicates && !duplicateWriter.finalizeRecordInventory()
                 && duplicateWriter.hasWriteError(),
             "DXF record inventory rejects duplicate emitted handles");

    class FinalizeInventoryInterface final : public dx_iface {
    public:
        FinalizeInventoryInterface() {
            cData = &storage;
            currentBlock = storage.mBlock;
            auto line = std::make_unique<DRW_Line>();
            line->handle = 0xA100u;
            line->basePoint = DRW_Coord(1, 2, 3);
            line->secPoint = DRW_Coord(4, 5, 6);
            storage.mBlock->ent.push_back(line.release());

            auto block = std::make_unique<dx_ifaceBlock>();
            block->name = "InventoryBlock";
            block->handle = 0xA200u;
            block->parentHandle = 0xA210u;
            auto blockLine = std::make_unique<DRW_Line>();
            blockLine->handle = 0xA101u;
            blockLine->parentHandle = DRW::NoHandle;
            blockLine->basePoint = DRW_Coord(10, 20, 30);
            blockLine->secPoint = DRW_Coord(40, 50, 60);
            block->ent.push_back(blockLine.release());
            storage.blocks.push_back(block.release());
            DRW_Block_Record blockRecord;
            blockRecord.handle = 0xA210u;
            blockRecord.name = "InventoryBlock";
            storage.blockRecords.push_back(blockRecord);

            field.handle = 0xA400u;
            field.parentHandle = 0xCu;
            field.m_childHandles = {0xA402u};
            field.m_objectHandles = {0xA300u};
            fieldList.handle = 0xA401u;
            fieldList.parentHandle = 0xCu;
            fieldList.m_fieldHandles = {0xA400u, 0xA402u};
            fieldChild.handle = 0xA402u;
            fieldChild.parentHandle = 0xA400u;
        }
        void writeObjects() override {
            dx_iface::writeObjects();
            DRW_RawDxfObject raw;
            raw.name = "XRECORD";
            raw.handle = 0xA300u;
            raw.parentHandle = 0xCu;
            raw.m_version = DRW::AC1027;
            raw.groups = {
                DRW_Variant(5, std::string("A300")),
                DRW_Variant(330, std::string("C")),
                DRW_Variant(100, std::string("AcDbXrecord")),
                DRW_Variant(1, std::string("inventory-raw-object"))};
            rawObjectEmitted = dxfW != nullptr
                && dxfW->writeRawDxfObject(&raw);
            fieldListEmitted = rawObjectEmitted && dxfW != nullptr
                && dxfW->writeFieldList(&fieldList);
            fieldEmitted = fieldListEmitted && dxfW != nullptr
                && dxfW->writeField(&field);
            if (failAfterFirstField) {
                DRW_Field invalidChild = fieldChild;
                invalidChild.m_childHandles.resize(
                    DRW_Field::kMaxItems + 1u, fieldChild.handle);
                if (dxfW != nullptr)
                    (void)dxfW->writeField(&invalidChild);
                return;
            }
            fieldChildEmitted = fieldEmitted && dxfW != nullptr
                && dxfW->writeField(&fieldChild);
            if (wideMode != 0 && dxfW != nullptr) {
                DRW_RawDxfObject wide;
                wide.name = "XRECORD";
                wide.m_version = DRW::AC1027;
                wide.groups = {
                    DRW_Variant(5, std::string(wideMode == 1 || wideMode == 6 ? "100000000"
                                               : wideMode == 3 ? "FFFFFFFFFFFFFFFF"
                                               : wideMode == 4 ? "FFFFFFFF" : "A500")),
                    DRW_Variant(330, std::string(wideMode == 2 ? "100000000" : "C")),
                    DRW_Variant(100, std::string("AcDbXrecord"))};
                if (wideMode == 5)
                    wide.groups.emplace_back(340, std::string("100000000"));
                wideRecordEmitted = dxfW->writeRawDxfObject(&wide);
                if (wideMode == 6 && wideRecordEmitted) {
                    wide.groups.front() = DRW_Variant(5, std::string("0000000100000000"));
                    wideRecordEmitted = dxfW->writeRawDxfObject(&wide);
                }
            }
        }
        bool finalizeDxfWrite() override {
            if (wideMode == 1) {
                wideQueriesObserved = dxfW != nullptr
                    && dxfW->dxfWriteRecordHandleCount64(UINT64_C(0x100000000)) == 1u
                    && dxfW->dxfWriteRecordHandleCount64(UINT64_C(0x200000000)) == 0u
                    && dxfW->dxfWriteRecordHasIdentity64(UINT64_C(0x100000000), "XRECORD", "OBJECTS")
                    && !dxfW->dxfWriteRecordHasIdentity64(UINT64_C(0x100000000), "LINE", "OBJECTS")
                    && !dxfW->dxfWriteRecordHasIdentity64(UINT64_C(0x100000000), "XRECORD", "ENTITIES")
                    && dxfW->dxfWriteRecordHasOwner64(UINT64_C(0x100000000), UINT64_C(0xC))
                    && !dxfW->dxfWriteRecordHasOwner64(UINT64_C(0x100000000), UINT64_C(0x10000000C))
                    && !dxfW->dxfWriteRecordHasOwner64(UINT64_C(0x200000000), UINT64_C(0xC));
                return wideRecordEmitted && wideQueriesObserved;
            }
            if (wideMode == 4)
                return wideRecordEmitted;
            const auto* context = dxfW != nullptr
                ? dxfW->getWritingContext() : nullptr;
            bool lineWasEmitted = false;
            bool blockLineOwnerMatches = false;
            bool inventoryCaptured = false;
            const bool rawRoutesObserved = dxfW != nullptr
                && rawObjectEmitted
                && dxfW->dxfWriteRecordHasIdentity(
                    0xA300u, "XRECORD", "OBJECTS")
                && dxfW->dxfWriteRecordHasOwner(0xA300u, 0xCu)
                && dxfW->dxfWriteRecordHasIdentity(
                    0xA301u, "RAW_INVENTORY_RECORD",
                    "LOCAL_RAW_INVENTORY")
                && dxfW->dxfWriteRecordHasOwner(0xA301u, 0xCu);
            const bool fieldObjectIdentitiesObserved = dxfW != nullptr
                && fieldListEmitted && fieldEmitted && fieldChildEmitted
                && dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA400u, 0xA410u, "FIELD", "OBJECTS", 0xCu)
                && dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA402u, 0xA412u, "FIELD", "OBJECTS", 0xA410u)
                && dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA401u, 0xA411u, "FIELDLIST", "OBJECTS", 0xCu);
            const bool missingSourceRejected = dxfW != nullptr
                && !dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA499u, 0xA410u, "FIELD", "OBJECTS");
            const bool wrongHandleRejected = dxfW != nullptr
                && !dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA400u, 0xA411u, "FIELD", "OBJECTS");
            const bool wrongTypeRejected = dxfW != nullptr
                && !dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA400u, 0xA410u, "XRECORD", "OBJECTS");
            const bool wrongSectionRejected = dxfW != nullptr
                && !dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA400u, 0xA410u, "FIELD", "ENTITIES");
            const bool wrongOwnerRejected = dxfW != nullptr
                && !dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA402u, 0xA412u, "FIELD", "OBJECTS", 0xCu);
            const bool fieldObjectIdentityNegativesRejected =
                missingSourceRejected && wrongHandleRejected
                && wrongTypeRejected && wrongSectionRejected
                && wrongOwnerRejected;
            if (dxfW != nullptr && dxfW->writer != nullptr) {
                const auto& emitted = dxfW->writer->emittedRecords();
                inventory.clear();
                inventory.reserve(emitted.size());
                inventoryCaptured = true;
                for (const auto& identity : emitted) {
                    const std::string* recordName =
                        dxfW->writer->recordInventoryName(identity.recordName);
                    const std::string* sectionName =
                        dxfW->writer->recordInventoryName(identity.sectionName);
                    if (recordName == nullptr || sectionName == nullptr) {
                        inventoryCaptured = false;
                        inventory.clear();
                        break;
                    }
                    if (identity.handle > UINT32_MAX || identity.ownerHandle > UINT32_MAX) {
                        inventoryCaptured = false;
                        inventory.clear();
                        break;
                    }
                    inventory.push_back(
                        {static_cast<std::uint32_t>(identity.handle), *recordName, *sectionName,
                         static_cast<std::uint32_t>(identity.ownerHandle), identity.hasOwnerHandle});
                }
            }
            const auto modelLine = std::find_if(
                inventory.begin(), inventory.end(), [](const auto& identity) {
                    return identity.handle != 0
                        && identity.recordName == "LINE"
                        && identity.sectionName == "ENTITIES"
                        && identity.hasOwnerHandle
                        && identity.ownerHandle
                            == DRW::DxfModelSpaceBlockRecordHandle;
                });
            const std::uint32_t blockOwner = dxfW != nullptr
                ? dxfW->getBlockRecordHandleToWrite("InventoryBlock")
                : DRW::NoHandle;
            const auto blockLine = std::find_if(
                inventory.begin(), inventory.end(), [&](const auto& identity) {
                    return identity.handle != 0
                        && identity.recordName == "LINE"
                        && identity.sectionName == "BLOCKS"
                        && identity.hasOwnerHandle
                        && identity.ownerHandle == blockOwner;
                });
            modelLineEmittedHandle = modelLine != inventory.end()
                ? modelLine->handle : 0u;
            lineWasEmitted = dxfW != nullptr
                && modelLine != inventory.end()
                && dxfW->dxfWriteRecordHasIdentity(
                    modelLine->handle, "LINE", "ENTITIES")
                && dxfW->dxfWriteRecordHasOwner(
                    modelLine->handle,
                    DRW::DxfModelSpaceBlockRecordHandle);
            blockLineOwnerMatches = dxfW != nullptr
                && blockOwner != DRW::NoHandle
                && blockLine != inventory.end()
                && dxfW->dxfWriteRecordHasIdentity(
                    blockLine->handle, "LINE", "BLOCKS")
                && dxfW->dxfWriteRecordHasOwner(blockLine->handle, blockOwner);
            const bool entitySourceRejected = dxfW != nullptr
                && modelLineEmittedHandle != 0
                && !dxfW->dxfWriteSourceObjectHasIdentity(
                    0xA100u, modelLineEmittedHandle, "LINE", "ENTITIES");
            identityNegativesRejected = fieldObjectIdentityNegativesRejected
                && entitySourceRejected;
            modelSpaceIdentityValid = lineWasEmitted;
            blockOwnedIdentityValid = blockLineOwnerMatches;
            inventorySnapshotCaptured = inventoryCaptured;
            sawRecords = dxfW != nullptr && context != nullptr
                && dxfW->dxfWriteRecordHandleCount(0x20u) == 1u
                && dxfW->dxfWriteRecordHasIdentity(
                    0x20u, "BLOCK", "BLOCKS")
                && lineWasEmitted && blockLineOwnerMatches
                && entitySourceRejected
                && inventoryCaptured && rawRoutesObserved
                && fieldObjectIdentitiesObserved
                && fieldObjectIdentityNegativesRejected;
            return sawRecords;
        }
        dx_data storage;
        DRW_Field field;
        DRW_Field fieldChild;
        DRW_FieldList fieldList;
        bool sawRecords {false};
        bool modelSpaceIdentityValid {false};
        bool blockOwnedIdentityValid {false};
        bool identityNegativesRejected {false};
        bool inventorySnapshotCaptured {false};
        bool rawObjectEmitted {false};
        bool fieldListEmitted {false};
        bool fieldEmitted {false};
        bool fieldChildEmitted {false};
        bool failAfterFirstField {true};
        int wideMode {0};
        bool wideRecordEmitted {false};
        bool wideQueriesObserved {false};
        std::uint32_t modelLineEmittedHandle {0};
        std::vector<TestDxfRecordIdentity> inventory;
    };
    const auto outputPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-record-inventory-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count())
            + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove(path, ignored);
        }
    } cleanup{outputPath};
    for (const bool binary : {false, true}) {
        FinalizeInventoryInterface interface_;
        const std::string outputName = outputPath.string();
        dxfRW codec(outputName.c_str());
        interface_.dxfW = &codec;
        codec.setDxfWriteRecordInventoryEnabled(true, 4096u);
        codec.setHandleRemap({
            {0xA400u, 0xA410u}, {0xA401u, 0xA411u},
            {0xA402u, 0xA412u}});
        DRW_RawDxfSection rawSection;
        rawSection.m_name = "LOCAL_RAW_INVENTORY";
        rawSection.m_version = DRW::AC1027;
        rawSection.m_groups = {
            DRW_Variant(0, std::string("RAW_INVENTORY_RECORD")),
            DRW_Variant(5, std::string("A301")),
            DRW_Variant(330, std::string("C")),
            DRW_Variant(1, std::string("inventory-raw-section"))};
        codec.setRawDxfSections({rawSection});
        const bool reserved = codec.reserveHandle(0xA300u)
            && codec.reserveHandle(0xA301u);
        const std::string destinationSentinel = "field-object-rollback-sentinel\n";
        {
            std::ofstream existing(outputPath,
                                   std::ios::binary | std::ios::trunc);
            existing.write(destinationSentinel.data(),
                           static_cast<std::streamsize>(destinationSentinel.size()));
        }
        const bool failedAfterObjectRecords = reserved
            && !codec.write(&interface_, DRW::AC1027, binary);
        std::ifstream rollbackInput(outputPath, std::ios::binary);
        const std::string retainedDestination = std::string(
            std::istreambuf_iterator<char>(rollbackInput),
            std::istreambuf_iterator<char>());
        const DRW_WritingContext* failedContext = codec.getWritingContext();
        const bool objectBindingsRolledBack = failedContext != nullptr
            && failedContext->sourceHandleToWrittenObjectMap.empty();
        interface_.failAfterFirstField = false;
        for (const int mode : {1, 2, 3, 4, 5, 6}) {
            {
                std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
                existing << destinationSentinel;
            }
            interface_.wideMode = mode;
            interface_.wideRecordEmitted = false;
            const bool wideWritten = codec.write(&interface_, DRW::AC1027, binary);
            const auto diagnostic = codec.getLastDiagnostic();
            std::ifstream output(outputPath, std::ios::binary);
            const std::string bytes(std::istreambuf_iterator<char>(output), {});
            if (mode == 1 || mode == 4) {
                const std::string expectedSeed = mode == 1
                    ? "0000000100000001" : "0000000100000000";
                t.expect(wideWritten && interface_.wideRecordEmitted &&
                             bytes.find(expectedSeed) != std::string::npos,
                         "DXF wide self identity writes an above-maximum HANDSEED");
                if (mode == 1)
                    t.expect(interface_.wideQueriesObserved &&
                                 codec.dxfWriteRecordHandleCount64(UINT64_C(0x100000000)) == 0u &&
                                 !codec.dxfWriteRecordHasIdentity64(UINT64_C(0x100000000), "XRECORD", "OBJECTS") &&
                                 !codec.dxfWriteRecordHasOwner64(UINT64_C(0x100000000), UINT64_C(0xC)),
                             "DXF 64-bit identity queries are exact and expire after publication");
                if (mode == 1 && wideWritten) {
                    if (const char* prefix = std::getenv("LIBDXFRW_KEEP_WIDE_SEED_OUTPUT")) {
                        const std::filesystem::path copy = std::string(prefix)
                            + (binary ? "-binary.dxf" : "-ascii.dxf");
                        std::filesystem::copy_file(outputPath, copy,
                            std::filesystem::copy_options::overwrite_existing);
                    }
                }
            } else if (mode == 2 || mode == 5) {
                t.expect(!wideWritten && !interface_.wideRecordEmitted &&
                             bytes == destinationSentinel,
                         "DXF unqualified wide relationship preserves the destination");
            } else if (mode == 6) {
                t.expect(!wideWritten && interface_.wideRecordEmitted &&
                             bytes == destinationSentinel &&
                             diagnostic.message.find("inventory finalization") != std::string::npos,
                         "DXF duplicate numeric wide identity preserves the destination");
            } else {
                t.expect(!wideWritten && interface_.wideRecordEmitted &&
                             bytes == destinationSentinel &&
                             diagnostic.message.find("$HANDSEED backpatch") != std::string::npos,
                         "DXF exhausted wide seed preserves the destination");
            }
        }
        interface_.wideMode = 0;
        const bool written = reserved
            && codec.write(&interface_, DRW::AC1027, binary);
        if (!written) {
            const DRW_OperationDiagnostic diagnostic = codec.getLastDiagnostic();
            std::cerr << "record inventory writer rejected: " << diagnostic.code
                      << ": " << diagnostic.message << '\n';
        }
        std::vector<TestDxfRecordIdentity> parsedInventory;
        const bool parsed = readPublishedDxfRecordInventory(
            outputPath, binary, parsedInventory);
        if (parsed && !sameTestDxfRecordInventory(
                          interface_.inventory, parsedInventory)) {
            std::cerr << "record inventory mismatch (" << (binary ? "binary" : "ascii")
                      << ") captured=" << interface_.inventory.size()
                      << " parsed=" << parsedInventory.size() << '\n';
            for (std::size_t i = 0;
                 i < std::min(interface_.inventory.size(), parsedInventory.size());
                 ++i) {
                const auto& expected = interface_.inventory[i];
                const auto& actual = parsedInventory[i];
                if (expected.hasOwnerHandle != actual.hasOwnerHandle
                    || expected.ownerHandle != actual.ownerHandle) {
                    std::cerr << "  handle=" << expected.handle
                              << " expected-owner=" << expected.ownerHandle
                              << '/' << expected.hasOwnerHandle
                              << " actual-owner=" << actual.ownerHandle
                              << '/' << actual.hasOwnerHandle << '\n';
                    break;
                }
            }
        }
        t.expect(written && interface_.sawRecords
                     && interface_.modelLineEmittedHandle != 0
                     && !codec.dxfWriteSourceObjectHasIdentity(
                         0xA400u, 0xA410u, "FIELD", "OBJECTS"),
                 "DXF object identity query closes after finalization");
        t.expect(failedAfterObjectRecords
                     && retainedDestination == destinationSentinel
                     && objectBindingsRolledBack,
                 "DXF FIELD object bindings roll back with failed OBJECTS output and preserve destination");
        t.expect(interface_.modelSpaceIdentityValid
                     && interface_.blockOwnedIdentityValid,
                 "DXF emitted LINE inventory checks model and named-block owners");
        t.expect(interface_.identityNegativesRejected
                     && interface_.inventorySnapshotCaptured,
                 "DXF object identity query rejects wrong source, handle, type, section, owner, and entity inputs");
        t.expect(parsed && sameTestDxfRecordInventory(
                              interface_.inventory, parsedInventory),
                 "DXF ASCII/binary emitted identity inventory matches exact published bytes");
        std::ifstream publishedInput(outputPath, std::ios::binary);
        const std::string publishedBytes = std::string(
            std::istreambuf_iterator<char>(publishedInput),
            std::istreambuf_iterator<char>());
        std::string wireBytes = publishedBytes;
        bool binaryHeaderStripped = !binary;
        if (binary) {
            std::string binaryHeader = "AutoCAD Binary DXF\r\n";
            binaryHeader.push_back(static_cast<char>(0x1A));
            binaryHeader.push_back('\0');
            binaryHeaderStripped = wireBytes.compare(
                0, binaryHeader.size(), binaryHeader) == 0;
            if (binaryHeaderStripped)
                wireBytes.erase(0, binaryHeader.size());
        }
        bool hasWireEnd = false;
        const std::vector<std::string> publishedTags = numericWireProjection(
            wireBytes, binary, hasWireEnd);
        const bool fieldEdgesClosed = binaryHeaderStripped
            && !publishedTags.empty()
            && std::count(publishedTags.begin(), publishedTags.end(),
                          "330:A410") == 2
            && std::count(publishedTags.begin(), publishedTags.end(),
                          "330:A412") == 1
            && std::count(publishedTags.begin(), publishedTags.end(),
                          "360:A412") == 1
            && std::count(publishedTags.begin(), publishedTags.end(),
                          "331:A300") == 1
            && std::none_of(publishedTags.begin(), publishedTags.end(),
                [](const std::string& tag) {
                    return tag == "330:A400" || tag == "330:A402"
                        || tag == "360:A402";
                });
        t.expect(fieldEdgesClosed,
                 "DXF FIELD/FIELDLIST references resolve once to emitted remapped objects");
    }

    class LegacyWideInterface final : public dx_iface {
    public:
        LegacyWideInterface() { cData = &storage; currentBlock = storage.mBlock; }
        void writeEntities() override {
            DRW_RawDxfObject raw;
            raw.name = "LOCAL_WIDE_ENTITY";
            raw.m_version = DRW::AC1009;
            raw.groups = {DRW_Variant(5, std::string(wide ? "100000000" : "A500"))};
            emitted = dxfW != nullptr && dxfW->writeRawDxfObject(&raw);
        }
        dx_data storage;
        bool wide {true};
        bool emitted {false};
    };
    for (const bool binary : {false, true}) {
        LegacyWideInterface legacy;
        const std::string outputName = outputPath.string();
        dxfRW codec(outputName.c_str());
        legacy.dxfW = &codec;
        codec.setDxfWriteRecordInventoryEnabled(false, 4096u);
        const std::string sentinel = "legacy-wide-inventory-sentinel\n";
        {
            std::ofstream existing(outputPath, std::ios::binary | std::ios::trunc);
            existing << sentinel;
        }
        const bool refused = !codec.write(&legacy, DRW::AC1009, binary);
        std::ifstream retained(outputPath, std::ios::binary);
        const std::string bytes(std::istreambuf_iterator<char>(retained), {});
        retained.close();
        legacy.wide = false;
        const bool retried = codec.write(&legacy, DRW::AC1009, binary);
        t.expect(refused && bytes == sentinel && retried && legacy.emitted,
                 "DXF legacy output without inventory refuses wide identity and retries");
    }
}

void testDxfWriterControlCharacterFraming(TestContext& t) {
    const std::string controlText = "before\r\nmiddle\nafter\r";

    std::ostringstream asciiBytes;
    dxfWriterAscii asciiWriter(&asciiBytes);
    asciiWriter.setRecordInventoryEnabled(true, 8u);
    bool asciiStarted = asciiWriter.writeString(0, "SECTION")
        && asciiWriter.writeString(2, "ENTITIES");
    bool asciiRejectedAndRolledBack = false;
    {
        DxfWriterRecordScope textRecord(asciiWriter);
        const bool textStarted = asciiWriter.writeString(0, "TEXT")
            && asciiWriter.writeString(5, "10");
        const bool rejectedValue = textStarted
            && !asciiWriter.writeString(1, controlText);
        asciiRejectedAndRolledBack = rejectedValue && !textRecord.commit();
    }
    bool asciiFollowingRecord = false;
    {
        DxfWriterRecordScope lineRecord(asciiWriter);
        asciiFollowingRecord = asciiWriter.writeString(0, "LINE")
            && asciiWriter.writeString(5, "11")
            && asciiWriter.writeString(1, "FOLLOWING_RECORD")
            && lineRecord.commit();
    }
    const bool asciiEnded = asciiWriter.writeString(0, "ENDSEC")
        && asciiWriter.writeString(0, "WIRE_END");
    const bool asciiInventoryFinalized =
        asciiWriter.finalizeRecordInventory();
    bool asciiFramed = false;
    const std::vector<std::string> asciiTags = numericWireProjection(
        asciiBytes.str(), false, asciiFramed);
    const std::string asciiWire = asciiBytes.str();
    t.expect(asciiStarted && asciiRejectedAndRolledBack,
             "ASCII CR/LF text refusal rolls back its staged record");
    t.expect(asciiFollowingRecord && asciiEnded && asciiFramed,
             "ASCII CR/LF refusal preserves following record framing");
    t.expect(asciiInventoryFinalized && !asciiWriter.hasWriteError()
                 && asciiWriter.recordHandleCount(0x10u) == 0u
                 && asciiWriter.recordHandleHasIdentity(
                     0x11u, "LINE", "ENTITIES"),
             "ASCII CR/LF refusal rolls back emitted-record identity");
    t.expect(std::find(asciiTags.begin(), asciiTags.end(), "0:TEXT")
                     == asciiTags.end()
                 && std::find(asciiTags.begin(), asciiTags.end(), "0:LINE")
                     != asciiTags.end()
                 && std::find(asciiTags.begin(), asciiTags.end(),
                              "1:FOLLOWING_RECORD") != asciiTags.end(),
             "ASCII CR/LF refusal removes the partial record and retains the sentinel");
    const std::size_t asciiLinePosition = asciiWire.find("LINE\n");
    t.expect(asciiWire.find("TEXT") == std::string::npos
                 && asciiLinePosition != std::string::npos
                 && asciiWire.find("FOLLOWING_RECORD\n", asciiLinePosition)
                     != std::string::npos,
             "ASCII physical bytes contain no rolled-back TEXT value and retain the next record");

    std::ostringstream binaryBytes;
    dxfWriterBinary binaryWriter(&binaryBytes);
    binaryWriter.setRecordInventoryEnabled(true, 8u);
    bool binaryWrote = binaryWriter.writeString(0, "SECTION")
        && binaryWriter.writeString(2, "ENTITIES")
        && binaryWriter.writeString(0, "TEXT")
        && binaryWriter.writeString(5, "10")
        && binaryWriter.writeString(1, controlText)
        && binaryWriter.writeString(0, "LINE")
        && binaryWriter.writeString(5, "11")
        && binaryWriter.writeString(1, "FOLLOWING_RECORD")
        && binaryWriter.writeString(0, "ENDSEC")
        && binaryWriter.writeString(0, "WIRE_END");
    const bool binaryInventoryFinalized =
        binaryWriter.finalizeRecordInventory();
    bool binaryFramed = false;
    const std::vector<std::string> binaryTags = numericWireProjection(
        binaryBytes.str(), true, binaryFramed);
    const std::string binaryWire = binaryBytes.str();
    t.expect(binaryWrote && binaryFramed,
             "binary DXF CR/LF values retain following-record framing");
    t.expect(binaryInventoryFinalized
                 && binaryWriter.recordHandleHasIdentity(
                     0x10u, "TEXT", "ENTITIES")
                 && binaryWriter.recordHandleHasIdentity(
                     0x11u, "LINE", "ENTITIES"),
             "binary DXF CR/LF values preserve emitted-record identity");
    t.expect(std::find(binaryTags.begin(), binaryTags.end(),
                       "1:" + controlText) != binaryTags.end()
                 && std::find(binaryTags.begin(), binaryTags.end(),
                              "1:FOLLOWING_RECORD") != binaryTags.end(),
             "binary DXF preserves CR/LF as NUL-delimited value data");
    std::string binaryPhysicalSequence(1, static_cast<char>(1));
    binaryPhysicalSequence.push_back('\0');
    binaryPhysicalSequence += controlText;
    binaryPhysicalSequence.push_back('\0');
    binaryPhysicalSequence.push_back('\0');
    binaryPhysicalSequence.push_back('\0');
    binaryPhysicalSequence += "LINE";
    binaryPhysicalSequence.push_back('\0');
    t.expect(binaryWire.find(binaryPhysicalSequence) != std::string::npos,
             "binary physical bytes terminate the CR/LF value before the next group-code byte");

    dx_data data;
    auto text = std::make_unique<DRW_Text>();
    text->text = controlText;
    text->height = 1.0;
    data.mBlock->ent.push_back(text.release());
    auto line = std::make_unique<DRW_Line>();
    line->basePoint = DRW_Coord(1.0, 2.0, 3.0);
    line->secPoint = DRW_Coord(4.0, 5.0, 6.0);
    data.mBlock->ent.push_back(line.release());

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-control-text-refusal-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel = "pre-existing-destination";
        {
            std::ofstream existing(path, std::ios::binary | std::ios::trunc);
            existing.write(sentinel.data(),
                           static_cast<std::streamsize>(sentinel.size()));
        }
        dx_iface adapter;
        const bool exported = adapter.fileExport(
            path.string(), DRW::AC1021, binary, &data, false);
        dx_iface importer;
        dx_data decoded;
        const bool imported = exported && importer.fileImport(path.string(), &decoded, false);
        bool sawText = false, sawFollowingLine = false;
        if (imported) {
            for (const DRW_Entity* entity : decoded.mBlock->ent) {
                if (const auto* importedText = dynamic_cast<const DRW_Text*>(entity))
                    sawText = importedText->text == controlText;
                else if (sawText && dynamic_cast<const DRW_Line*>(entity))
                    sawFollowingLine = true;
            }
        }
        t.expect(imported && sawText && sawFollowingLine,
                 binary
                     ? "typed binary export round-trips control text and the following entity"
                     : "typed ASCII export round-trips control text and the following entity");
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }
}
}
