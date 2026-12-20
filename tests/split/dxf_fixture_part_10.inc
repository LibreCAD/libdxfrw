namespace {
void testSortEntsKeyRoles(TestContext& t) {
    class SortInterface final : public dx_iface {
    public:
        void prepareWrite(dxfRW& writer, DRW::Version version) {
            writer.setRootDictEntries({{"RESEARCH_SORT_KEYS", "600"}});
            std::map<std::uint32_t, std::uint32_t> remap{{0x601u, 0x701u},
                {0x602u, 0x702u}, {0x603u, 0x703u}};
            if (!plannedOwner)
                remap.emplace(0x500u, 0x1Fu);
            if (explicitReference) {
                remap.emplace(0xA001u, 0xA001u);
                remap.emplace(0xDEADu, 0xA001u);
            }
            writer.setHandleRemap(remap);
            writer.reserveHandle(0x703u);
            std::vector<DRW_RawDxfSection> sections;
            if (sectionControl) {
                // Namespace-only raw-section control, not a CAD draw-order
                // graph. Its following non-SORTENTSTABLE record must restore
                // normal group-5 translation even with the same marker text.
                DRW_RawDxfSection section;
                section.m_name = "SORT_KEY_SCOPE_CONTROL";
                section.m_version = version;
                section.m_groups = {{0, std::string("SORTENTSTABLE")},
                    {5, std::string("602")}, {330, std::string("600")},
                    {100, std::string("AcDbSortentsTable")}, {330, std::string("500")},
                    {331, std::string("A000")}, {5, std::string("601")},
                    {0, std::string("RESEARCH_OTHER")}, {5, std::string("603")},
                    {330, std::string("601")}, {100, std::string("AcDbSortentsTable")},
                    {5, std::string("601")}};
                sections.push_back(std::move(section));
            }
            writer.setRawDxfSections(std::move(sections));
        }
        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
        }
        void writeEntities() override {
            dxfW->markSourceHandleAmbiguous(0xABCu);
            for (int i = 0; i != 2; ++i) {
                const int index = reverse ? 1 - i : i;
                const std::uint32_t source = 0xA000u + static_cast<std::uint32_t>(index);
                if (sourceMap) {
                    DRW_Line line;
                    line.handle = source;
                    line.basePoint = DRW_Coord(index + 1, 0, 0);
                    line.secPoint = DRW_Coord(index + 1, 1, 0);
                    entitiesWritten = dxfW->writeLine(&line) && entitiesWritten;
                } else {
                    // A real no-source-map control, with already-target-bound
                    // entity identities rather than dangling 331 references.
                    DRW_RawDxfObject line;
                    line.name = "LINE";
                    line.handle = source;
                    line.groups = {{5, dxfW->toHexStrHandle(source)},
                        {330, std::string("1F")}, {100, std::string("AcDbEntity")},
                        {8, std::string("0")}, {100, std::string("AcDbLine")},
                        {10, double(index + 1)}, {20, 0.0}, {30, 0.0},
                        {11, double(index + 1)}, {21, 1.0}, {31, 0.0}};
                    entitiesWritten = dxfW->writeRawDxfObject(&line) && entitiesWritten;
                }
            }
        }
        void writeObjects() override {
            DRW_Dictionary owner;
            owner.handle = 0x600u;
            owner.parentHandle = 0xCu;
            owner.hardOwner = 1;
            owner.m_entries.push_back({"ACAD_SORTENTS", 0x601u});
            dictionaryWritten = dxfW->writeDictionary(&owner);
            before = dxfW->highWaterHandle();
            result = rawRoute ? dxfW->writeRawDxfObject(&raw)
                              : dxfW->writeSortEntsTable(&sort);
            after = dxfW->highWaterHandle();
        }
        DRW_SortEntsTable sort;
        DRW_RawDxfObject raw;
        bool rawRoute{false}, reverse{false}, sourceMap{true}, sectionControl{false};
        bool plannedOwner{false};
        bool explicitReference{false};
        bool result{false}, entitiesWritten{true}, dictionaryWritten{false};
        std::uint32_t before{0}, after{0};
    } adapter;
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-sort-keys-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    const std::string filename = path.string();
    const std::vector<std::array<std::string, 2>> controls{
        {"0000a000", "1000"}, {"a000", "a001"}, {"601", "500"},
        {"dead", "dead"}, {"0", "10"}, {"ffffffff", "1000"},
        {"abc", "1000"}, {"100000001", "a000"}};
    const auto hex = [](const std::string& text) {
        std::uint64_t value = 0;
        std::from_chars(text.data(), text.data() + text.size(), value, 16);
        return value;
    };
    for (const DRW::Version version : {DRW::AC1018, DRW::AC1024}) {
        for (const bool binary : {false, true}) {
            for (const bool rawRoute : {false, true}) {
                for (const bool reverse : {false, true}) {
                    for (const bool sourceMap : {false, true}) {
                        for (const auto& keys : controls) {
                            const bool wide = hex(keys[0]) > std::numeric_limits<std::uint32_t>::max();
                            if (wide && !rawRoute)
                                continue; // 7T: the typed API still has a 32-bit boundary.
                            dx_data source;
                            adapter.cData = &source;
                            adapter.currentBlock = source.mBlock;
                            adapter.rawRoute = rawRoute;
                            adapter.reverse = reverse;
                            adapter.sourceMap = sourceMap;
                            adapter.sectionControl = rawRoute && reverse && sourceMap
                                && keys[0] == "0000a000";
                            adapter.plannedOwner = keys[0] == "601";
                            adapter.explicitReference = false;
                            adapter.entitiesWritten = true;
                            adapter.sort.reset();
                            adapter.sort.handle = 0x601u;
                            adapter.sort.parentHandle = 0x600u;
                            adapter.sort.m_blockOwnerHandle = 0x500u;
                            adapter.sort.m_entityHandles = {0xA000u, 0xA001u};
                            adapter.sort.m_sortHandles = {static_cast<std::uint32_t>(hex(keys[0])),
                                                         static_cast<std::uint32_t>(hex(keys[1]))};
                            adapter.raw = DRW_RawDxfObject{};
                            adapter.raw.name = "SORTENTSTABLE";
                            adapter.raw.handle = 0x601u;
                            adapter.raw.m_version = version;
                            adapter.raw.groups = {{5, std::string("0601")},
                                {330, std::string("600")}, {100, std::string("AcDbSortentsTable")},
                                {330, std::string("0500")}, {331, std::string("0000a000")},
                                {5, keys[0]}, {331, std::string("0000a001")}, {5, keys[1]}};
                            adapter.raw.hasRawValues = !binary;
                            if (!binary) {
                                for (const auto& group : adapter.raw.groups)
                                    adapter.raw.rawValues.emplace_back(group.c_str());
                            }
                            const auto rawBefore = adapter.raw.groups;
                            const auto rawValuesBefore = adapter.raw.rawValues;
                            const auto entitiesBefore = adapter.sort.m_entityHandles;
                            const auto keysBefore = adapter.sort.m_sortHandles;
                            dxfRW writer(filename.c_str());
                            if (adapter.plannedOwner) {
                                DRW_Block_Record block;
                                block.handle = 0x500u;
                                block.name = "*Model_Space";
                                writer.setSourceBlockRecords({block});
                            }
                            adapter.dxfW = &writer;
                            adapter.prepareWrite(writer, version);
                            t.expect(writer.write(&adapter, version, binary) && adapter.result
                                         && adapter.entitiesWritten && adapter.dictionaryWritten,
                                     "SORTENTSTABLE zero/shared/colliding/ambiguous-value keys write");
                            std::vector<TableOwnerRecord> records;
                            t.expect(readTableOwnerRecords(path, binary, records, false, wide),
                                     "SORTENTSTABLE literal framing reaches EOF, including raw wide keys");
                            const auto record = std::find_if(records.begin(), records.end(),
                                [](const auto& value) { return value.kind == "SORTENTSTABLE"; });
                            t.expect(record != records.end(), "actual SORTENTSTABLE record is emitted");
                            if (record != records.end()) {
                                bool body = false;
                                std::vector<std::string> emittedKeys, emittedEntities;
                                for (const auto& tag : record->groups) {
                                    if (tag == std::make_pair(100, std::string("AcDbSortentsTable")))
                                        body = true;
                                    else if (body && tag.first == 5)
                                        emittedKeys.push_back(tag.second);
                                    else if (body && tag.first == 331)
                                        emittedEntities.push_back(tag.second);
                                    else if (body && tag.first == 330)
                                        t.expect(hex(tag.second) == 0x1Fu,
                                                 "SORTENTSTABLE block owner remains an actual translated reference");
                                }
                                t.expect(groupValue(record->groups, 5) == "701"
                                             && emittedKeys.size() == 2 && emittedEntities.size() == 2,
                                         "header identity remaps independently of complete body key pairs");
                                for (std::size_t i = 0; i < 2 && i < emittedKeys.size()
                                     && i < emittedEntities.size(); ++i) {
                                    t.expect(hex(emittedKeys[i]) == hex(keys[i])
                                                 && (!rawRoute || emittedKeys[i] == keys[i]),
                                             "numeric sort keys retain values and raw lexemes without identity translation");
                                    t.expect(hex(emittedEntities[i]) == writer.remapEntityHandle(
                                                 0xA000u + static_cast<std::uint32_t>(i)),
                                             "entity references resolve after either source map insertion order");
                                }
                            }
                            if (adapter.sectionControl) {
                                const auto scoped = std::find_if(records.begin(), records.end(),
                                    [](const auto& value) {
                                        return value.kind == "SORTENTSTABLE"
                                            && groupValue(value.groups, 5) == "702";
                                    });
                                const auto next = std::find_if(records.begin(), records.end(),
                                    [](const auto& value) { return value.kind == "RESEARCH_OTHER"; });
                                t.expect(scoped != records.end()
                                             && scoped->groups.back() == std::make_pair(5, std::string("601"))
                                             && next != records.end() && groupValue(next->groups, 5) == "703"
                                             && next->groups.back() == std::make_pair(5, std::string("701")),
                                         "raw record boundaries reset the narrowly scoped sort-key exception");
                            }
                            t.expect(adapter.sort.handle == 0x601u
                                         && adapter.sort.m_blockOwnerHandle == 0x500u
                                         && adapter.sort.m_entityHandles == entitiesBefore
                                         && adapter.sort.m_sortHandles == keysBefore
                                         && adapter.raw.groups.size() == rawBefore.size()
                                         && adapter.raw.rawValues == rawValuesBefore
                                         && std::string(adapter.raw.groups[5].c_str()) == keys[0],
                                     "SORTENTSTABLE emission does not mutate caller identities or key arrays");
                            adapter.dxfW = nullptr;
                        }
                    }
                }
            }
        }
    }
    // Complete effective redraw order relative to unlisted entities is not
    // asserted here: their implicit identity keys still need the 7G.3 planner.
    for (const bool rawRoute : {false, true}) {
        for (const bool binary : {false, true}) {
            for (const int failure : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}) {
                dx_data source;
                adapter.cData = &source;
                adapter.currentBlock = source.mBlock;
                adapter.rawRoute = rawRoute;
                adapter.reverse = false;
                adapter.sourceMap = true;
                adapter.sectionControl = false;
                adapter.plannedOwner = false;
                adapter.explicitReference = false;
                adapter.sort.reset();
                adapter.sort.handle = 0x601u;
                adapter.sort.parentHandle = 0x600u;
                adapter.sort.m_blockOwnerHandle = 0x500u;
                adapter.sort.m_entityHandles = {0xA000u,
                    failure == 1 || failure == 3 || failure == 5 || failure == 8 ? 0xDEADu
                    : failure == 2 || failure == 4 ? 0xABCu : failure == 10 ? 0u : 0xA001u};
                if (failure == 6 || failure == 7 || failure == 9)
                    adapter.sort.handle = 0;
                adapter.sort.m_sortHandles = failure == 0 ? std::vector<std::uint32_t>{0xABCu}
                                                        : std::vector<std::uint32_t>{0xABCu, 0u};
                adapter.raw = DRW_RawDxfObject{};
                adapter.raw.name = "SORTENTSTABLE";
                adapter.raw.handle = 0x601u;
                adapter.raw.m_version = DRW::AC1024;
                adapter.raw.groups = {{5, std::string("601")}, {330, std::string("600")},
                    {100, std::string("AcDbSortentsTable")}, {330, std::string("500")},
                    {331, std::string("A000")}}; // incomplete pair
                if (failure == 1)
                    adapter.raw.groups.push_back({331, std::string("A001")}); // duplicate pending entity
                else if (failure == 2)
                    adapter.raw.groups.push_back({5, std::string("not-a-handle")});
                else if (failure >= 3) {
                    adapter.raw.groups.push_back({5, std::string("abc")});
                    adapter.raw.groups.push_back({331, std::string("A001")});
                    adapter.raw.groups.push_back({5, std::string("0")});
                    if (failure == 3 || failure == 4 || failure == 5 || failure == 10)
                        adapter.raw.groups[4] = DRW_Variant(331,
                            std::string(failure == 3 ? "DEAD" : failure == 4 ? "ABC"
                                : failure == 10 ? "0" : "100000001"));
                    else if (failure == 6)
                        adapter.raw.groups[0] = DRW_Variant(5, std::string("0"));
                    else if (failure == 7)
                        adapter.raw.groups.erase(adapter.raw.groups.begin());
                    else if (failure == 8) {
                        adapter.raw.groups.resize(5);
                        adapter.raw.groups.push_back({100, std::string("OtherSubclass")});
                        adapter.raw.groups.push_back({5, std::string("601")});
                    } else {
                        adapter.raw.groups.erase(adapter.raw.groups.begin());
                        adapter.raw.groups.insert(adapter.raw.groups.begin(), {
                            {102, std::string("{IDENTITY_NOT_HERE")},
                            {5, std::string("601")}, {102, std::string("}")}});
                    }
                }
                { std::ofstream original(path, std::ios::binary); original << "sort destination unchanged\n"; }
                dxfRW writer(filename.c_str());
                adapter.dxfW = &writer;
                adapter.prepareWrite(writer, DRW::AC1024);
                const auto callerEntities = adapter.sort.m_entityHandles;
                const auto callerKeys = adapter.sort.m_sortHandles;
                const auto callerHandle = adapter.sort.handle;
                const auto rawProjection = [](const DRW_RawDxfObject& raw) {
                    std::vector<std::pair<int, std::string>> values;
                    for (const auto& group : raw.groups)
                        values.emplace_back(group.code(), group.c_str());
                    return values;
                };
                const auto callerRaw = rawProjection(adapter.raw);
                t.expect(!writer.write(&adapter, DRW::AC1024, binary) && !adapter.result
                             && adapter.before == adapter.after
                             && adapter.sort.m_entityHandles == callerEntities
                             && adapter.sort.m_sortHandles == callerKeys
                             && adapter.sort.handle == callerHandle
                             && rawProjection(adapter.raw) == callerRaw,
                         "invalid SORTENTSTABLE pairs/references reject before allocator/caller mutation");
                std::ifstream preserved(path, std::ios::binary);
                t.expect(std::string(std::istreambuf_iterator<char>(preserved), {})
                             == "sort destination unchanged\n",
                         "invalid SORTENTSTABLE leaves the destination byte-identical");
                preserved.close();
                adapter.sort.handle = 0x601u;
                adapter.sort.m_entityHandles = {0xA000u, 0xA001u};
                adapter.sort.m_sortHandles = {0xABCu, 0u};
                adapter.raw.groups = {{5, std::string("601")}, {330, std::string("600")},
                    {100, std::string("AcDbSortentsTable")}, {330, std::string("500")},
                    {331, std::string("A000")}, {5, std::string("abc")},
                    {331, std::string("A001")}, {5, std::string("0")}};
                t.expect(writer.write(&adapter, DRW::AC1024, binary) && adapter.result,
                         "correcting only invalid SORTENTSTABLE fields permits same-writer retry");
                adapter.dxfW = nullptr;
            }
        }
    }
    for (const bool binary : {false, true}) {
        for (const int transport : {0, 1, 2, 3}) {
            dx_data source;
            adapter.cData = &source;
            adapter.currentBlock = source.mBlock;
            adapter.rawRoute = true;
            adapter.reverse = false;
            adapter.sourceMap = transport >= 2;
            adapter.sectionControl = false;
            adapter.plannedOwner = transport == 3;
            adapter.explicitReference = transport == 2;
            adapter.raw = DRW_RawDxfObject{};
            adapter.raw.name = "SORTENTSTABLE";
            adapter.raw.handle = 0x601u;
            adapter.raw.m_version = DRW::AC1024;
            adapter.raw.groups = {{5, std::string("601")}, {330, std::string("600")},
                {100, std::string("AcDbSortentsTable")}, {330, std::string("500")},
                {331, std::string(transport == 1 ? "100000001" : transport == 3 ? "A000" : "DEAD")},
                {5, std::string("601")}};
            if (transport == 3) {
                adapter.raw.groups.insert(adapter.raw.groups.end(), {
                    {102, std::string("{BODY_APP")}, {5, std::string("601")},
                    {330, std::string("500")}, {331, std::string("DEAD")},
                    {100, std::string("OtherSubclass")}, {102, std::string("}")},
                    {331, std::string("A001")}, {5, std::string("601")},
                    {100, std::string("OtherSubclass")}, {5, std::string("601")},
                    {330, std::string("500")}, {331, std::string("DEAD")}});
            }
            dxfRW writer(filename.c_str());
            if (adapter.plannedOwner) {
                DRW_Block_Record block;
                block.handle = 0x500u;
                block.name = "*Model_Space";
                writer.setSourceBlockRecords({block});
            }
            adapter.dxfW = &writer;
            adapter.prepareWrite(writer, DRW::AC1024);
            t.expect(writer.write(&adapter, DRW::AC1024, binary) && adapter.result,
                     "explicit bindings and deliberate no-map raw32/wide transport remain available");
            std::vector<TableOwnerRecord> records;
            t.expect(readTableOwnerRecords(path, binary, records, false, true),
                     "raw namespace boundary controls retain literal framing");
            const auto record = std::find_if(records.begin(), records.end(),
                [](const auto& value) { return value.kind == "SORTENTSTABLE"; });
            t.expect(record != records.end(), "raw namespace boundary record is emitted");
            if (record != records.end()) {
                std::vector<std::string> references, keys, owners;
                for (const auto& group : record->groups) {
                    if (group.first == 331) references.push_back(group.second);
                    if (group.first == 5) keys.push_back(group.second);
                    if (group.first == 330) owners.push_back(group.second);
                }
                if (transport < 2) {
                    t.expect(references == std::vector<std::string>{transport == 1 ? "100000001" : "DEAD"},
                             "no-map unresolved and wide entity references are raw transport only, not resolution evidence");
                } else if (transport == 2) {
                    t.expect(references.size() == 1 && hex(references.front()) == writer.remapEntityHandle(0xA001u),
                             "an explicit actual-entity binding is accepted during source identity remapping");
                } else {
                    const bool boundedBody =
                        // Only the first value is self; the second/fourth are
                        // sort keys and the third is opaque application data.
                        // The later foreign subclass retains its existing
                        // structural transport policy, not a new self claim.
                        keys == std::vector<std::string>{"701", "601", "601", "601", "701"}
                        && owners == std::vector<std::string>{"600", "1F", "500", "500"}
                        && references.size() == 4 && references[1] == "DEAD"
                        && references[3] == "DEAD"
                        && hex(references[0]) == writer.remapEntityHandle(0xA000u)
                        && hex(references[2]) == writer.remapEntityHandle(0xA001u);
                    t.expect(boundedBody,
                             "102 group-5 payload stays literal while later100/body keys/owner roles remain narrowly bounded");
                }
            }
            adapter.dxfW = nullptr;
        }
    }
}

void testSortEntsCarrierAgreement(TestContext& t) {
    class AgreementInterface final : public dx_iface {
    public:
        void prepareWrite(dxfRW& writer) {
            writer.setHandleRemap({{0x601u, 0x701u}, {0x500u, 0x1Fu}});
            if (!sectionRoute)
                writer.setRootDictEntries({{"RESEARCH_SORT", "600"}});
            writer.setRawDxfSections(sectionRoute
                ? std::vector<DRW_RawDxfSection>{section}
                : std::vector<DRW_RawDxfSection>{});
        }
        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
        }
        void writeEntities() override {
            DRW_RawDxfObject line;
            line.name = "LINE";
            line.handle = 0xA000u;
            line.groups = {{5, std::string("A000")}, {330, std::string("1F")},
                {100, std::string("AcDbEntity")}, {8, std::string("0")},
                {100, std::string("AcDbLine")}, {10, 1.0}, {20, 0.0}, {30, 0.0},
                {11, 2.0}, {21, 0.0}, {31, 0.0}};
            // A legitimate active map with no numeric change must not let a
            // different raw 331 spelling evade actual-reference preflight.
            sourceWritten = dxfW->writeRawDxfObject(&line)
                && dxfW->bindSourceEntityHandle(0xA000u, 0xA000u);
        }
        void writeObjects() override {
            if (sectionRoute)
                return; // Namespace controls, not a reciprocal CAD graph.
            DRW_Dictionary dictionary;
            dictionary.handle = 0x600u;
            dictionary.parentHandle = 0xCu;
            dictionary.hardOwner = 1;
            dictionary.m_entries.push_back({"ACAD_SORTENTS", 0x601u});
            ownerWritten = dxfW->writeDictionary(&dictionary);
            before = dxfW->highWaterHandle();
            leafWritten = dxfW->writeRawDxfObject(&raw);
            after = dxfW->highWaterHandle();
        }
        DRW_RawDxfObject raw;
        DRW_RawDxfSection section;
        bool sectionRoute{false}, sourceWritten{false}, ownerWritten{false}, leafWritten{false};
        std::uint32_t before{0}, after{0};
    } adapter;
    const std::vector<DRW_Variant> groups{{5, std::string("601")}, {330, std::string("600")},
        {102, std::string("{HEADER_APP")}, {330, std::string("600")}, {102, std::string("}")},
        {100, std::string("AcDbSortentsTable")}, {330, std::string("1F")},
        {331, std::string("A000")}, {5, std::string("601")},
        {102, std::string("{BODY_APP")}, {330, std::string("600")}, {331, std::string("DEAD")},
        {5, std::string("601")}, {100, std::string("OtherSubclass")}, {102, std::string("}")},
        {100, std::string("OtherSubclass")}, {5, std::string("601")},
        {330, std::string("500")}, {331, std::string("DEAD")}};
    const auto spellings = [](const std::vector<DRW_Variant>& values) {
        std::vector<UTF8STRING> result;
        for (const auto& value : values) {
            std::string text = value.c_str();
            if (value.code() == 5 || value.code() == 330 || value.code() == 331) {
                for (char& ch : text) if (ch >= 'A' && ch <= 'F') ch += 'a' - 'A';
                text = "00" + text;
            }
            result.push_back(std::move(text));
        }
        return result;
    };
    const auto projection = [](const std::vector<DRW_Variant>& values) {
        std::vector<std::pair<int, std::string>> result;
        for (const auto& value : values) result.emplace_back(value.code(), value.c_str());
        return result;
    };
    std::vector<DRW_Variant> sectionGroups{{0, std::string("RESEARCH_BEFORE")},
        {5, std::string("DEAD")}, {100, std::string("OtherSubclass")}, {331, std::string("DEAD")},
        {0, std::string("SORTENTSTABLE")}};
    sectionGroups.insert(sectionGroups.end(), groups.begin(), groups.end());
    const std::size_t following = sectionGroups.size();
    sectionGroups.insert(sectionGroups.end(), {{0, std::string("RESEARCH_AFTER")},
        {5, std::string("DEAE")}, {100, std::string("OtherSubclass")}, {331, std::string("DEAE")}});
    auto sectionValues = spellings(sectionGroups);
    sectionValues[0] = "RESEARCH_BEFORE_RAW";
    sectionValues[1] = sectionValues[3] = "BEEF";
    sectionValues[2] = "AcDbSortentsTable";
    sectionValues[following + 1] = sectionValues[following + 3] = "BEEE";
    sectionValues[following + 2] = "AcDbSortentsTable";
    const auto path = std::filesystem::temp_directory_path() / ("libdxfrw-sort-agreement-"
        + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    const std::string filename = path.string();
    for (const bool binary : {false, true}) {
        for (int control = 0; control != 15; ++control) {
            dx_data source;
            adapter.cData = &source;
            adapter.currentBlock = source.mBlock;
            adapter.sectionRoute = control >= 11;
            adapter.raw = DRW_RawDxfObject{};
            adapter.raw.name = "SORTENTSTABLE";
            adapter.raw.handle = 0x601u;
            adapter.raw.m_version = DRW::AC1024;
            adapter.raw.groups = groups;
            adapter.raw.rawValues = spellings(groups);
            adapter.raw.hasRawValues = true;
            adapter.section = DRW_RawDxfSection{};
            adapter.section.m_name = "SORT_AGREEMENT_CONTROL";
            adapter.section.m_version = DRW::AC1024;
            adapter.section.m_groups = sectionGroups;
            adapter.section.m_rawValues = sectionValues;
            adapter.section.m_hasRawValues = true;
            switch (control) {
            case 1: adapter.raw.rawValues[0] = "602"; break;
            case 2: adapter.raw.rawValues[1] = "DEAD"; break;
            case 3: adapter.raw.rawValues[6] = "500"; break;
            case 4: adapter.raw.rawValues[7] = "DEAD"; break;
            case 5: adapter.raw.rawValues[8] = "DEAD"; break;
            case 6: adapter.raw.rawValues[5] = "OtherSubclass"; break;
            case 7: adapter.raw.groups[5] = DRW_Variant(100, std::string("OtherSubclass")); break;
            case 8: adapter.raw.rawValues[9] = "{OTHER_APP"; break;
            case 9: adapter.raw.rawValues[10] = "DEAD"; break;
            case 10: adapter.raw.rawValues[15] = "AcDbSortentsTable"; break;
            case 12: adapter.section.m_rawValues[4] = "RESEARCH_OTHER"; break;
            case 13: adapter.section.m_groups[4] = DRW_Variant(0, std::string("RESEARCH_OTHER")); break;
            case 14: adapter.section.m_rawValues[following] = "RESEARCH_AFTER_RAW"; break;
            default: break;
            }
            const auto callerGroups = projection(adapter.raw.groups);
            const auto callerValues = adapter.raw.rawValues;
            const auto callerSection = projection(adapter.section.m_groups);
            const auto callerSectionValues = adapter.section.m_rawValues;
            { std::ofstream original(path, std::ios::binary); original << "carrier destination preserved\n"; }
            dxfRW writer(filename.c_str());
            adapter.dxfW = &writer;
            adapter.prepareWrite(writer);
            const bool expected = binary ? control != 7 : control == 0 || control == 11;
            const bool wrote = writer.write(&adapter, DRW::AC1024, binary);
            t.expect(wrote == expected && adapter.sourceWritten,
                     "known SORT carrier disagreement rejects; binary rawValues remain inactive");
            t.expect(projection(adapter.raw.groups) == callerGroups && adapter.raw.rawValues == callerValues
                         && projection(adapter.section.m_groups) == callerSection
                         && adapter.section.m_rawValues == callerSectionValues,
                     "SORT agreement preflight preserves both caller representations");
            if (!expected) {
                if (!adapter.sectionRoute)
                    t.expect(!adapter.leafWritten && adapter.ownerWritten && adapter.before == adapter.after,
                             "SORT disagreement rejects without leaf allocator mutation");
                std::ifstream preserved(path, std::ios::binary);
                t.expect(std::string(std::istreambuf_iterator<char>(preserved), {})
                             == "carrier destination preserved\n",
                         "SORT disagreement preserves the existing destination");
                preserved.close();
                adapter.raw.groups = groups;
                adapter.raw.rawValues = spellings(groups);
                adapter.section.m_groups = sectionGroups;
                adapter.section.m_rawValues = sectionValues;
                adapter.prepareWrite(writer);
                t.expect(writer.write(&adapter, DRW::AC1024, binary),
                         "correcting only inconsistent SORT fields permits same-writer retry");
            }
            std::vector<TableOwnerRecord> records;
            t.expect(readTableOwnerRecords(path, binary, records), "SORT agreement controls retain literal framing");
            const auto record = std::find_if(records.begin(), records.end(),
                [](const auto& value) { return value.kind == "SORTENTSTABLE"; });
            if (!(binary && control == 13)) {
                t.expect(record != records.end() && groupValue(record->groups, 5) == "701",
                         "SORT header identity follows ordinary remapping");
                if (record != records.end()) {
                    const auto body = std::find(record->groups.begin(), record->groups.end(),
                        std::make_pair(100, std::string("AcDbSortentsTable")));
                    t.expect(body != record->groups.end() && std::distance(body, record->groups.end()) >= 4
                                 && *(body + 1) == std::make_pair(330, binary ? std::string("1F") : std::string("001f"))
                                 && *(body + 2) == std::make_pair(331, binary ? std::string("A000") : std::string("00a000"))
                                 && *(body + 3) == std::make_pair(5, binary ? std::string("601") : std::string("00601")),
                             "equivalent numeric spellings retain actual references and opaque sort keys");
                }
            }
            if (adapter.sectionRoute) {
                const auto next = std::find_if(records.begin(), records.end(),
                    [](const auto& value) { return value.kind == "RESEARCH_AFTER"; });
                t.expect(next != records.end() && groupValue(next->groups, 5) == (binary ? "DEAE" : "BEEE"),
                         "leaving known SORT resets agreement without tightening unrelated raw fields");
                const auto before = std::find_if(records.begin(), records.end(), [binary](const auto& value) {
                    return value.kind == (binary ? "RESEARCH_BEFORE" : "RESEARCH_BEFORE_RAW");
                });
                t.expect(before != records.end() && groupValue(before->groups, 5) == (binary ? "DEAD" : "BEEF"),
                         "unrelated raw record/marker spellings before SORT retain their existing policy");
            }
            adapter.dxfW = nullptr;
        }
    }
}

void testPlotCustomDpiAdmission(TestContext& t) {
    class PlotInterface final : public dx_iface {
    public:
        void writeEntities() override {
            // Ordinary geometry remains in ENTITIES, not smuggled into
            // OBJECTS as a purported next-record framing control.
            for (const double x : {12.0, 34.0}) {
                DRW_Line line;
                line.basePoint = DRW_Coord(x, 2, 3);
                line.secPoint = DRW_Coord(x + 1, 4, 5);
                geometryWritten = dxfW->writeLine(&line) && geometryWritten;
            }
        }

        void writeObjects() override {
            // A source-identified leaf can be linked through the dictionary.
            // An anonymous leaf has no known target until it has been emitted;
            // leave it unlinked instead of guessing from the high-water mark.
            if (!dxfW->reserveHandle(0x900u))
                return;
            emittedHandle = inputHandle;
            DRW_Dictionary dictionary;
            dictionary.handle = 0x900u;
            dictionary.parentHandle = 0xCu;
            dictionary.hardOwner = 1;
            if (inputHandle != 0u)
                dictionary.m_entries.push_back({"DPI_CONTROL", emittedHandle});
            dictionaryWritten = dxfW->writeDictionary(&dictionary);
            before = dxfW->highWaterHandle();
            objectWritten = layoutObject ? dxfW->writeLayout(&layout)
                                         : dxfW->writePlotSettings(&plot);
            after = dxfW->highWaterHandle();
        }

        DRW_PlotSettings plot;
        DRW_Layout layout;
        bool layoutObject{false};
        std::uint32_t inputHandle{0}, emittedHandle{0}, before{0}, after{0};
        bool objectWritten{false}, dictionaryWritten{false}, geometryWritten{true};
    } adapter;

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-plot-dpi-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{path};
    const std::string filename = path.string();
    const auto configure = [&t](auto& entry, int resolution, int dpi,
                                std::uint32_t handle) {
        entry.reset();
        entry.handle = handle;
        entry.parentHandle = 0x900u;
        entry.name = "DPI_CONTROL";
        entry.shadePlotResLevel = resolution;
        entry.shadePlotCustomDPI = dpi;
        entry.reactorHandles = {0x900u};
        entry.appData.push_back({{102, std::string("{DPI_META")},
            {1, std::string("caller-plot-metadata")}, {102, std::string("}")}});
        t.expect(entry.addExtData(std::make_unique<DRW_Variant>(
                     1001, std::string("DPI_APP")))
                     && entry.addExtData(std::make_unique<DRW_Variant>(
                         1000, std::string("trailing-dpi-metadata"))),
                 "plot DPI control registers its common metadata");
    };

    for (const DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1024}) {
        for (const bool binary : {false, true}) {
            for (const bool layoutObject : {false, true}) {
                for (const int resolution : {2, 5}) {
                    for (const int dpi : {-1, 0, 99, 100, 32767, 32768}) {
                        for (const std::uint32_t handle : {0u, 0xA000u}) {
                            dx_data source;
                            DRW_AppId app;
                            app.name = "DPI_APP";
                            source.appIds.push_back(app);
                            adapter.cData = &source;
                            adapter.currentBlock = source.mBlock;
                            adapter.layoutObject = layoutObject;
                            adapter.inputHandle = handle;
                            adapter.objectWritten = false;
                            adapter.dictionaryWritten = false;
                            adapter.geometryWritten = true;
                            configure(adapter.plot, resolution, dpi, handle);
                            configure(adapter.layout, resolution, dpi, handle);
                            adapter.layout.paperSpaceBlockRecordHandle.ref = 0x1Eu;
                            const bool emitted = version > DRW::AC1015;
                            const bool rejected = emitted && resolution == 5
                                && (dpi < 100 || dpi > 32767);
                            {
                                std::ofstream original(path, std::ios::binary);
                                original << "existing plot destination\n";
                            }
                            dxfRW writer(filename.c_str());
                            adapter.dxfW = &writer;
                            writer.setRootDictEntries({
                                {layoutObject ? "ACAD_LAYOUT" : "ACAD_PLOTSETTINGS", "900"}});
                            const bool written = writer.write(&adapter, version, binary);
                            t.expect(written == !rejected && adapter.objectWritten == !rejected
                                         && adapter.geometryWritten && adapter.dictionaryWritten,
                                     "only emitted Custom DPI outside 100..32767 rejects");
                            const auto unchanged = [handle, resolution](const auto& entry, int expectedDpi) {
                                return entry.handle == handle && entry.parentHandle == 0x900u
                                    && entry.shadePlotResLevel == resolution
                                    && entry.shadePlotCustomDPI == expectedDpi
                                    && entry.name == "DPI_CONTROL"
                                    && entry.reactorHandles == std::vector<std::uint32_t>{0x900u}
                                    && entry.appData.size() == 1 && entry.appData.front().size() == 3
                                    && entry.extData.size() == 2 && entry.extData[1] != nullptr
                                    && entry.extData[1]->c_str() != nullptr
                                    && std::string(entry.extData[1]->c_str()) == "trailing-dpi-metadata";
                            };
                            t.expect(unchanged(adapter.plot, dpi) && unchanged(adapter.layout, dpi),
                                     "plot admission never modifies caller identity, fields or carriers");
                            int expectedDpi = dpi;
                            if (rejected) {
                                t.expect(adapter.before == adapter.after,
                                         "invalid Custom DPI cannot reserve or allocate a leaf handle");
                                std::ifstream preserved(path, std::ios::binary);
                                t.expect(std::string(std::istreambuf_iterator<char>(preserved), {})
                                             == "existing plot destination\n",
                                         "invalid Custom DPI leaves the existing destination byte-identical");
                                preserved.close();
                                adapter.plot.shadePlotCustomDPI = 100;
                                adapter.layout.shadePlotCustomDPI = 100;
                                expectedDpi = 100;
                                t.expect(writer.write(&adapter, version, binary) && adapter.objectWritten,
                                         "correcting only DPI permits exact same-writer same-model retry");
                                t.expect(unchanged(adapter.plot, 100) && unchanged(adapter.layout, 100),
                                         "corrected retry retains caller identity and common metadata");
                            }
                            adapter.dxfW = nullptr;

                            std::vector<TableOwnerRecord> records;
                            t.expect(readTableOwnerRecords(path, binary, records),
                                     "literal plot DPI record framing reaches the final EOF");
                            const std::string kind = layoutObject ? "LAYOUT" : "PLOTSETTINGS";
                            const auto record = std::find_if(records.begin(), records.end(),
                                [&kind](const auto& value) { return value.kind == kind; });
                            t.expect(record != records.end(), "accepted plot DPI writes its actual typed record");
                            // Inactive 32768 is deliberately NOT a valid-format or
                            // semantic-parity positive: preserve 7X's existing
                            // unsigned-bit-pattern policy without imposing the
                            // Custom minimum on inactive metadata.
                            const int wireDpi = binary && expectedDpi == 32768 ? -32768 : expectedDpi;
                            if (record != records.end()) {
                                if (handle == 0u) {
                                    try {
                                        adapter.emittedHandle = static_cast<std::uint32_t>(
                                            std::stoul(groupValue(record->groups, 5), nullptr, 16));
                                    } catch (const std::exception&) {
                                        adapter.emittedHandle = 0u;
                                    }
                                    t.expect(adapter.emittedHandle != 0u,
                                             "anonymous plot output has an emitted handle");
                                }
                                t.expect(emitted
                                    ? groupValue(record->groups, 77) == std::to_string(resolution)
                                        && groupValue(record->groups, 78) == std::to_string(wireDpi)
                                    : !hasGroup(record->groups, 77) && !hasGroup(record->groups, 78),
                                    "literal active fields obey emitted-version policy; inactive overflow is legacy counterevidence");
                                t.expect(groupValue(record->groups, 5) == writer.toHexStrHandle(adapter.emittedHandle)
                                             && groupValue(record->groups, 1001) == "DPI_APP"
                                             && groupValue(record->groups, 1000) == "trailing-dpi-metadata"
                                             && hasGroup(record->groups, 102),
                                         "accepted plot DPI retains identity and trailing common carriers");
                            }

                            FixtureInterface reader;
                            dx_data decoded;
                            t.expect(reader.fileImport(filename, &decoded, false),
                                     "accepted plot DPI reads through public document callbacks");
                            const auto verify = [&t, emitted, resolution, wireDpi, &adapter](const auto& values) {
                                t.expect(values.size() == 1, "plot DPI callback is delivered exactly once");
                                if (values.size() != 1)
                                    return;
                                const auto& value = values.front();
                                t.expect(value.shadePlotResLevel == (emitted ? resolution : 0)
                                             && value.shadePlotCustomDPI == (emitted ? wireDpi : 0)
                                             && value.handle == adapter.emittedHandle
                                             && value.parentHandle == 0x900u
                                             && value.reactorHandles == std::vector<std::uint32_t>{0x900u}
                                             && value.extData.size() == 2,
                                         "public plot callback preserves stored values, owner and common metadata");
                            };
                            if (layoutObject)
                                verify(reader.layouts);
                            else
                                verify(reader.plotSettings);
                            const auto owner = std::find_if(reader.dictionaries.begin(), reader.dictionaries.end(),
                                [](const auto& value) { return value.handle == 0x900u; });
                            t.expect(owner != reader.dictionaries.end() && owner->parentHandle == 0xCu
                                         && (handle == 0u ? owner->m_entries.empty()
                                             : owner->m_entries.size() == 1
                                                 && owner->m_entries.front().m_handle == adapter.emittedHandle),
                                     "plot DPI control keeps its defined dictionary and known edge");
                            t.expect(decoded.mBlock->ent.size() == 2
                                         && decoded.mBlock->ent.back()->eType == DRW::LINE
                                         && static_cast<const DRW_Line*>(decoded.mBlock->ent.back())->basePoint.x == 34,
                                     "plot DPI admission preserves the suffix LINE's actual geometry");
                        }
                    }
                }
            }
        }
    }

    // Typed writer admission is not reader validation. Feed stored group
    // values directly to the existing DXF parsers, including invalid active
    // API values, to protect tolerant import from an accidental shared guard.
    class PlotParser final : public DRW_PlotSettings {
    public:
        using DRW_PlotSettings::parseCode;
    };
    class LayoutParser final : public DRW_Layout {
    public:
        using DRW_Layout::parseCode;
    };
    for (const bool binary : {false, true}) {
        for (const int resolution : {2, 5}) {
            for (const int dpi : {-1, 0, 99, 100, 32767, 32768}) {
                std::ostringstream bytes;
                std::unique_ptr<dxfWriter> tags;
                if (binary)
                    tags = std::make_unique<dxfWriterBinary>(&bytes);
                else
                    tags = std::make_unique<dxfWriterAscii>(&bytes);
                t.expect(tags->writeString(100, "AcDbPlotSettings")
                             && tags->writeInt16(77, resolution)
                             && tags->writeInt16(78, dpi),
                         "stored plot DPI control encodes literal DXF fields");
                std::istringstream input(bytes.str());
                std::unique_ptr<dxfReader> reader;
                if (binary)
                    reader = std::make_unique<dxfReaderBinary>(&input);
                else
                    reader = std::make_unique<dxfReaderAscii>(&input);
                PlotParser plot;
                LayoutParser layout;
                int code = 0;
                int count = 0;
                while (reader->readRec(&code)) {
                    t.expect(plot.parseCode(code, reader) && layout.parseCode(code, reader),
                             "DXF plot and layout import stay tolerant of stored active/inactive DPI");
                    ++count;
                }
                const int storedDpi = binary && dpi == 32768 ? -32768 : dpi;
                t.expect(count == 3 && plot.shadePlotResLevel == resolution
                             && layout.shadePlotResLevel == resolution
                             && plot.shadePlotCustomDPI == storedDpi
                             && layout.shadePlotCustomDPI == storedDpi,
                         "DXF parsers retain stored DPI instead of clamping, defaulting or discarding");
            }
        }
    }
}

std::vector<std::string> tableRecordOwners(const TableOwnerRecord& record) {
    std::vector<std::string> owners;
    int appDepth = 0;
    for (const auto& group : record.groups) {
        if (group.first == 102) {
            if (!group.second.empty() && group.second.front() == '{')
                ++appDepth;
            else if (group.second == "}" && appDepth > 0)
                --appDepth;
        } else if (group.first == 330 && appDepth == 0) {
            owners.push_back(group.second);
        }
    }
    return owners;
}

void testTableRecordOwners(TestContext& t) {
    const TableOwnerRecord scopedControl{
        "STYLE", {{330, "3"}, {102, "{ACAD_REACTORS"}, {330, "2"},
                  {330, "0"}, {102, "}"}}};
    t.expect(tableRecordOwners(scopedControl)
                 == std::vector<std::string>{"3"},
             "table owner extraction excludes application pointers and nulls");
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch()
                           .count();
    const std::array<DRW::Version, 4> versions{
        DRW::AC1014, DRW::AC1015, DRW::AC1021, DRW::AC1032};
    for (const DRW::Version version : versions) {
        for (const bool binary : {false, true}) {
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-table-owners-" + std::to_string(nonce) + "-"
                   + std::to_string(static_cast<int>(version))
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    std::error_code error;
                    std::filesystem::remove(path, error);
                }
            } cleanup{path};
            const bool written = generateTableOwnerDxf(path, version, binary);
            t.expect(written, "table owner sentinel writes from scratch");
            if (!written)
                continue;
            std::vector<TableOwnerRecord> records;
            const bool decoded = readTableOwnerRecords(path, binary, records);
            t.expect(decoded, "table owner raw framing reaches EOF");
            if (!decoded)
                continue;
            std::map<std::string, std::string> tableHandles;
            std::map<std::string, std::size_t> recordCounts;
            std::string table;
            for (const auto& record : records) {
                if (record.kind == "TABLE") {
                    table = groupValue(record.groups, 2);
                    tableHandles[table] = groupValue(record.groups, 5);
                    t.expect(!tableHandles[table].empty(),
                             "each emitted table has an identity");
                    const auto owners = tableRecordOwners(record);
                    t.expect(version == DRW::AC1014
                                 ? (owners.empty()
                                    || owners == std::vector<std::string>{"0"})
                                 : owners == std::vector<std::string>{"0"},
                             "TABLE control root is null, not an entry owner");
                } else if (record.kind == "ENDTAB") {
                    table.clear();
                } else if (!table.empty() && record.kind == table) {
                    ++recordCounts[table];
                    const auto owners = tableRecordOwners(record);
                    // Existing R14 output omits owners for BLOCK_RECORD and
                    // APPID. Keep that version policy in
                    // this narrow correction; every emitted owner must agree.
                    const bool legacyOwnerOmitted = version == DRW::AC1014
                        && (table == "BLOCK_RECORD" || table == "APPID");
                    t.expect(legacyOwnerOmitted
                                 ? owners.empty()
                                 : owners == std::vector<std::string>{
                                       tableHandles[table]},
                             "table record owner equals its emitted TABLE");
                    const int selfCode = table == "DIMSTYLE" ? 105 : 5;
                    t.expect(!groupValue(record.groups, selfCode).empty(),
                             "table entry uses its correct self handle code");
                    if (table == "STYLE"
                        && groupValue(record.groups, 2) == "OWNER_STYLE") {
                        t.expect(std::find(record.groups.begin(),
                                           record.groups.end(),
                                           std::make_pair(330,
                                                          std::string("12")))
                                     != record.groups.end(),
                                 "STYLE reactor remains distinct from its owner");
                    }
                }
            }
            t.expect(tableHandles.size() == 9 && recordCounts.size() == 9,
                     "owner matrix covers every emitted table family");
            const std::map<std::string, std::size_t> expectedCounts{
                {"VPORT", 2}, {"LTYPE", 4}, {"LAYER", 2}, {"STYLE", 2},
                {"VIEW", 1}, {"UCS", 1}, {"APPID", 2}, {"DIMSTYLE", 2},
                {"BLOCK_RECORD", 3}};
            t.expect(recordCounts == expectedCounts,
                     "custom and default table records are all retained");
        }
    }
}

std::string groupValue(const std::vector<std::pair<int, std::string>>& groups,
                       int code) {
    for (const auto& group : groups) {
        if (group.first == code)
            return group.second;
    }
    return {};
}

const DRW_Text* findText(const dx_data& data) {
    if (data.mBlock == nullptr)
        return nullptr;
    for (const DRW_Entity* entity : data.mBlock->ent) {
        if (entity != nullptr && entity->eType == DRW::TEXT)
            return static_cast<const DRW_Text*>(entity);
    }
    return nullptr;
}

void testBig5(TestContext& t) {
    FixtureInterface interface_;
    dx_data data;
    t.expect(importFixture("big5_traditional.dxf", interface_, data),
             "Big5 fixture imports");
    const DRW_Layer* layer = findNonDefaultLayer(data);
    t.expect(layer != nullptr && layer->name ==
                 "\xE5\x9C\x96\xE5\xB1\xA4",
             "Big5 layer name decodes to UTF-8");
    const DRW_Text* text = findText(data);
    t.expect(text != nullptr && text->text ==
                 "\xE4\xB8\xAD\xE6\x96\x87\xE6\xB8\xAC\xE8\xA9\xA6",
             "Big5 text decodes to UTF-8");
}

void testBig5Hkscs(TestContext& t) {
    FixtureInterface interface_;
    dx_data data;
    t.expect(importFixture("big5_hkscs.dxf", interface_, data),
             "Big5-HKSCS fixture imports");
    const DRW_Layer* layer = findNonDefaultLayer(data);
    t.expect(layer != nullptr && layer->name ==
                 "\xE9\xBE\x98\xE4\x92\x91",
             "Big5-HKSCS layer name decodes to UTF-8");
    const DRW_Text* text = findText(data);
    t.expect(text != nullptr && text->text ==
                 "\xC3\x8A\xCC\x84\xE4\x92\x91\xF0\xA0\x80\xA1",
             "Big5-HKSCS pair and supplementary text decode to UTF-8");
}

void testUhc(TestContext& t) {
    FixtureInterface interface_;
    dx_data data;
    t.expect(importFixture("uhc_korean.dxf", interface_, data),
             "UHC fixture imports");
    const DRW_Layer* layer = findNonDefaultLayer(data);
    t.expect(layer != nullptr && layer->name ==
                 "\xEB\x8F\x84\xEB\xA9\xB4",
             "UHC layer name decodes to UTF-8");
    const DRW_Text* text = findText(data);
    t.expect(text != nullptr && text->text ==
                 "\xED\x95\x9C\xEA\xB8\x80\xEB\x8F\x84\xEB\xA9\xB4",
             "UHC text decodes to UTF-8");
}

void testBlockPreview(TestContext& t) {
    FixtureInterface interface_;
    dx_data data;
    t.expect(importFixture("block_record_preview_r2007.dxf", interface_, data),
             "BLOCK_RECORD preview fixture imports");
    bool found = false;
    for (const dx_ifaceBlock* block : data.blocks) {
        if (block != nullptr && block->name == "PREVIEW_BLOCK")
            found = true;
    }
    t.expect(found, "BLOCK_RECORD preview retains the named block");
}

void testBlockRecordXdata(TestContext& t) {
    std::ifstream input(fixturePath("block_record_preview_r2007.dxf"));
    const std::string marker = "2\nPREVIEW_BLOCK\n";
    const std::string xdata = "1001\nQCAD\n1000\nCAMTOOLPATH\n";
    std::string contents((std::istreambuf_iterator<char>(input)),
                         std::istreambuf_iterator<char>());
    const std::size_t markerPosition = contents.find(marker);
    t.expect(markerPosition != std::string::npos,
             "BLOCK_RECORD XDATA test locates its source record");
    if (markerPosition == std::string::npos)
        return;
    contents.insert(markerPosition, xdata);

    FixtureInterface interface_;
    dx_data data;
    t.expect(importTemporaryDxf("block-record-xdata-test", contents,
                                interface_, data),
             "BLOCK_RECORD XDATA fixture imports");

    const DRW_Block_Record* record = nullptr;
    for (const DRW_Block_Record& candidate : interface_.blockRecords) {
        if (candidate.name == "PREVIEW_BLOCK") {
            record = &candidate;
            break;
        }
    }
    bool foundApplication = false;
    bool foundText = false;
    if (record != nullptr) {
        for (const DRW_Variant* value : record->extData) {
            if (value == nullptr)
                continue;
            if (value->code() == 1001 && value->type() == DRW_Variant::STRING)
                foundApplication = std::string(value->c_str()) == "QCAD";
            if (value->code() == 1000 && value->type() == DRW_Variant::STRING)
                foundText = std::string(value->c_str()) == "CAMTOOLPATH";
        }
    }
    t.expect(record != nullptr,
             "BLOCK_RECORD XDATA publishes the named table entry");
    t.expect(foundApplication && foundText,
             "BLOCK_RECORD XDATA preserves application and text items");
}

bool expectedBlockRecordXdata(
        const DRW_Block_Record& record) {
    if (record.extData.size() != 5u)
        return false;
    const auto isString = [&record](std::size_t index, int code,
                                    const char* expected) {
        const DRW_Variant* value = record.extData[index];
        return value != nullptr && value->code() == code
            && value->type() == DRW_Variant::STRING
            && value->content.s != nullptr
            && *value->content.s == expected;
    };
    const DRW_Variant* reference = record.extData[2];
    const DRW_Variant* point = record.extData[4];
    return isString(0, 1001, "QCAD")
        && isString(1, 1000, "CAMTOOLPATH")
        && reference != nullptr && reference->code() == 1005
        && reference->type() == DRW_Variant::STRING
        && reference->content.s != nullptr
        && isString(3, 1001, "LIBDXFRW_TEST")
        && point != nullptr && point->code() == 1010
        && point->type() == DRW_Variant::COORD
        && point->content.v != nullptr
        && point->content.v->x == 1.0
        && point->content.v->y == 2.0
        && point->content.v->z == 3.0;
}

bool addBlockRecordXdataRoundTripControls(std::string& contents) {
    const auto replaceOnce = [&contents](const std::string& needle,
                                         const std::string& replacement) {
        const std::size_t position = contents.find(needle);
        if (position == std::string::npos)
            return false;
        contents.replace(position, needle.size(), replacement);
        return true;
    };
    const std::string appIdTable =
        "0\nTABLE\n2\nAPPID\n5\n9\n330\n0\n"
        "100\nAcDbSymbolTable\n70\n2\n"
        "0\nAPPID\n5\nB1\n330\n9\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbRegAppTableRecord\n"
        "2\nQCAD\n70\n0\n"
        "0\nAPPID\n5\nB2\n330\n9\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbRegAppTableRecord\n"
        "2\nLIBDXFRW_TEST\n70\n0\n0\nENDTAB\n";
    const std::string sentinelRecord =
        "0\nBLOCK_RECORD\n5\nA4\n330\n1\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbBlockTableRecord\n"
        "2\nSENTINEL_BLOCK\n70\n0\n280\n1\n281\n0\n";
    const std::string sentinelBlock =
        "0\nBLOCK\n5\nA5\n330\nA4\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbBlockBegin\n2\nSENTINEL_BLOCK\n70\n0\n"
        "10\n0.0\n20\n0.0\n3\nSENTINEL_BLOCK\n1\n\n"
        "0\nLINE\n5\nA6\n330\nA4\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbLine\n10\n11.0\n20\n12.0\n30\n0.0\n"
        "11\n13.0\n21\n14.0\n31\n0.0\n"
        "0\nENDBLK\n5\nA7\n330\nA4\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbBlockEnd\n";

    return replaceOnce(
               "2\nPREVIEW_BLOCK\n70\n7\n",
               "2\nPREVIEW_BLOCK\n"
               "1001\nQCAD\n1000\nCAMTOOLPATH\n"
               "1005\nA8\n"
               "1001\nLIBDXFRW_TEST\n"
               "1010\n1.0\n1020\n2.0\n1030\n3.0\n70\n7\n")
        && replaceOnce("2\nBLOCK_RECORD\n70\n1\n0\nBLOCK_RECORD\n",
                       "2\nBLOCK_RECORD\n70\n2\n0\nBLOCK_RECORD\n")
        && replaceOnce("310\nDE\n0\nENDTAB\n",
                       "310\nDE\n" + sentinelRecord + "0\nENDTAB\n")
        && replaceOnce("0\nENDTAB\n0\nENDSEC\n0\nSECTION\n2\nBLOCKS\n",
                       "0\nENDTAB\n" + appIdTable
                       + "0\nENDSEC\n0\nSECTION\n2\nBLOCKS\n")
        && replaceOnce("0\nENDBLK\n5\nA3\n330\nA1\n",
                       "0\nLINE\n5\nA8\n330\nA1\n"
                       "100\nAcDbEntity\n8\n0\n100\nAcDbLine\n"
                       "10\n1.0\n20\n2.0\n30\n0.0\n"
                       "11\n3.0\n21\n4.0\n31\n0.0\n"
                       "0\nENDBLK\n5\nA3\n330\nA1\n")
        && replaceOnce("0\nENDSEC\n0\nEOF\n",
                       sentinelBlock + "0\nENDSEC\n0\nEOF\n");
}

void testBlockRecordXdataRoundTrip(TestContext& t) {
    std::ifstream fixture(fixturePath("block_record_preview_r2007.dxf"),
                          std::ios::binary);
    std::string source((std::istreambuf_iterator<char>(fixture)),
                       std::istreambuf_iterator<char>());
    t.expect(fixture.good() || fixture.eof(),
             "BLOCK_RECORD XDATA round-trip seed fixture is readable");
    const bool controlsGenerated =
        addBlockRecordXdataRoundTripControls(source);
    t.expect(controlsGenerated,
             "BLOCK_RECORD XDATA round-trip controls are generated");
    if (!controlsGenerated)
        return;

    const std::string suffix = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const std::filesystem::path temporaryDirectory =
        std::filesystem::temp_directory_path();
    const std::filesystem::path inputPath = temporaryDirectory
        / ("libdxfrw-block-record-xdata-input-" + suffix + ".dxf");
    {
        std::ofstream output(inputPath, std::ios::binary | std::ios::trunc);
        output << source;
        t.expect(output.good(),
                 "generated BLOCK_RECORD XDATA source is written locally");
    }
    std::error_code removeError;
    for (const bool binary : {false, true}) {
        dx_data inputData;
        dx_iface inputAdapter;
        const bool imported = inputAdapter.fileImport(inputPath.string(),
                                                       &inputData, false);
        t.expect(imported,
                 binary
                     ? "binary-output source imports through the concrete adapter"
                     : "ASCII-output source imports through the concrete adapter");
        if (!imported)
            continue;
        const auto sourceRecord = std::find_if(
            inputData.blockRecords.begin(), inputData.blockRecords.end(),
            [](const DRW_Block_Record& record) {
                return record.name == "PREVIEW_BLOCK";
            });
        t.expect(sourceRecord != inputData.blockRecords.end()
                     && expectedBlockRecordXdata(*sourceRecord),
                 "source BLOCK_RECORD retains ordered XDATA groups and numeric tuple");
        if (sourceRecord != inputData.blockRecords.end()
            && sourceRecord->extData.size() == 5u) {
            std::uint32_t sourceReference = 0;
            const DRW_Variant* reference = sourceRecord->extData[2];
            const std::string* text = reference != nullptr
                && reference->type() == DRW_Variant::STRING
                ? reference->content.s : nullptr;
            const auto parsed = text != nullptr
                ? std::from_chars(text->data(), text->data() + text->size(),
                                  sourceReference, 16)
                : std::from_chars_result{};
            t.expect(text != nullptr && parsed.ec == std::errc{}
                         && parsed.ptr == text->data() + text->size()
                         && sourceReference == 0xA8u,
                     "source BLOCK_RECORD XDATA handle targets the block LINE");
        }

        const std::filesystem::path outputPath = temporaryDirectory
            / ("libdxfrw-block-record-xdata-output-" + suffix
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        dx_iface exporter;
        dxfRW reusableWriter(outputPath.string().c_str());
        exporter.dxfW = &reusableWriter;
        exporter.cData = &inputData;
        exporter.currentBlock = inputData.mBlock;
        reusableWriter.setSourceBlockRecords(inputData.blockRecords, true);
        const auto missingAppId = std::find_if(
            inputData.appIds.begin(), inputData.appIds.end(),
            [](const DRW_AppId& appId) {
                return appId.name == "LIBDXFRW_TEST";
            });
        t.expect(missingAppId != inputData.appIds.end(),
                 "generated XDATA APPID exists before negative dependency control");
        if (missingAppId != inputData.appIds.end()) {
            const DRW_AppId savedAppId = *missingAppId;
            const auto insertionPoint = inputData.appIds.erase(missingAppId);
            {
                std::ofstream sentinel(outputPath,
                                       std::ios::binary | std::ios::trunc);
                sentinel << "block-record-xdata-sentinel";
            }
            const bool rejected = reusableWriter.write(
                &exporter, DRW::AC1021, binary);
            std::ifstream preserved(outputPath, std::ios::binary);
            const std::string preservedContents(
                (std::istreambuf_iterator<char>(preserved)),
                std::istreambuf_iterator<char>());
            t.expect(!rejected
                         && preservedContents == "block-record-xdata-sentinel",
                     "missing BLOCK_RECORD XDATA APPID preserves destination");
            inputData.appIds.insert(insertionPoint, savedAppId);
        }
        const bool exported = reusableWriter.write(
            &exporter, DRW::AC1021, binary);
        t.expect(exported,
                 binary ? "Binary DXF XDATA output succeeds after same-writer retry"
                        : "ASCII DXF XDATA output succeeds after same-writer retry");
        if (!exported) {
            const DRW_OperationDiagnostic diagnostic =
                reusableWriter.getLastDiagnostic();
            std::cerr << "BLOCK_RECORD XDATA retry diagnostic: binary="
                      << binary << " code=" << diagnostic.code
                      << " message=" << diagnostic.message
                      << " sourceHandle=" << diagnostic.handle
                      << " hasHandle=" << diagnostic.hasHandle << '\n';
            for (const DRW_OperationDiagnosticEntry& entry :
                 diagnostic.secondary) {
                std::cerr << "  secondary code=" << entry.code
                          << " message=" << entry.message << '\n';
            }
            std::filesystem::remove(outputPath, removeError);
            continue;
        }

        dx_data outputData;
        dx_iface outputAdapter;
        const bool outputImported = outputAdapter.fileImport(
            outputPath.string(), &outputData, false);
        t.expect(outputImported,
                 binary ? "Binary XDATA output reads back"
                        : "ASCII XDATA output reads back");
        if (outputImported) {
            const auto outputRecord = std::find_if(
                outputData.blockRecords.begin(), outputData.blockRecords.end(),
                [](const DRW_Block_Record& record) {
                    return record.name == "PREVIEW_BLOCK";
                });
            const auto sentinelRecord = std::find_if(
                outputData.blockRecords.begin(), outputData.blockRecords.end(),
                [](const DRW_Block_Record& record) {
                    return record.name == "SENTINEL_BLOCK";
                });
            const auto blockHasLine = [](const dx_ifaceBlock* block,
                                         double expectedX) {
                return block != nullptr
                    && std::any_of(block->ent.begin(), block->ent.end(),
                        [expectedX](const DRW_Entity* entity) {
                            const auto* line =
                                dynamic_cast<const DRW_Line*>(entity);
                            return line != nullptr
                                && line->basePoint.x == expectedX;
                        });
            };
            const auto previewBlock = std::find_if(
                outputData.blocks.begin(), outputData.blocks.end(),
                [](const dx_ifaceBlock* block) {
                    return block != nullptr
                        && block->name == "PREVIEW_BLOCK";
                });
            const auto sentinelBlock = std::find_if(
                outputData.blocks.begin(), outputData.blocks.end(),
                [](const dx_ifaceBlock* block) {
                    return block != nullptr
                        && block->name == "SENTINEL_BLOCK";
                });
            const auto previewLineHandle = [&]() {
                if (previewBlock == outputData.blocks.end())
                    return std::uint32_t{0};
                for (const DRW_Entity* entity : (*previewBlock)->ent) {
                    const auto* line = dynamic_cast<const DRW_Line*>(entity);
                    if (line != nullptr && line->basePoint.x == 1.0)
                        return line->handle;
                }
                return std::uint32_t{0};
            }();
            bool xdataReferenceMatchesLine = false;
            if (outputRecord != outputData.blockRecords.end()
                && outputRecord->extData.size() == 5u) {
                const DRW_Variant* reference = outputRecord->extData[2];
                const std::string* text = reference != nullptr
                    && reference->type() == DRW_Variant::STRING
                    ? reference->content.s : nullptr;
                std::uint32_t emittedReference = 0;
                if (text != nullptr) {
                    const auto parsed = std::from_chars(
                        text->data(), text->data() + text->size(),
                        emittedReference, 16);
                    xdataReferenceMatchesLine = parsed.ec == std::errc{}
                        && parsed.ptr == text->data() + text->size()
                        && previewLineHandle != 0
                        && emittedReference == previewLineHandle;
                }
                if (!xdataReferenceMatchesLine) {
                    std::cerr << "BLOCK_RECORD XDATA code-1005: binary="
                              << binary << " value="
                              << (text != nullptr ? *text : "<missing>")
                              << " parsed=" << emittedReference
                              << " line=" << previewLineHandle << '\n';
                }
            }
            t.expect(outputRecord != outputData.blockRecords.end()
                         && expectedBlockRecordXdata(*outputRecord),
                     binary
                         ? "Binary output preserves XDATA order on PREVIEW_BLOCK's BLOCK_RECORD"
                         : "ASCII output preserves XDATA order on PREVIEW_BLOCK's BLOCK_RECORD");
            t.expect(xdataReferenceMatchesLine,
                     "BLOCK_RECORD XDATA code-1005 follows the emitted block LINE identity");
            t.expect(sentinelRecord != outputData.blockRecords.end()
                         && sentinelRecord->extData.empty(),
                     "following BLOCK_RECORD sentinel remains free of migrated XDATA");
            t.expect(blockHasLine(previewBlock == outputData.blocks.end()
                                      ? nullptr : *previewBlock, 1.0)
                         && blockHasLine(sentinelBlock == outputData.blocks.end()
                                      ? nullptr : *sentinelBlock, 11.0),
                     "block-body and following-block LINE sentinels survive output");
        }
        std::filesystem::remove(outputPath, removeError);
    }
    std::filesystem::remove(inputPath, removeError);
}

struct XrefBlockWireSnapshot {
    bool found{false};
    std::string flags;
    std::string unloaded;
    std::string layer;
    std::string lineType;
    std::string color;
    std::string trueColor;
    std::string colorName;
    std::string lineWeight;
    double lineTypeScale{1.0};
    bool visible{true};
    std::string transparency;
    std::string shadow;
    bool appDataInBaseScope{false};
    bool appDataAfterHandleAndOwner{false};
    std::vector<std::pair<int, std::string>> appData;
    std::string path;
    bool descriptionPresent{false};
    std::string description;
    std::vector<std::pair<int, std::string>> xdata;
    std::string followingRecord;
};

bool readXrefBlockWireSnapshot(const std::filesystem::path& path, bool binary,
                               XrefBlockWireSnapshot& snapshot) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    if (binary) {
        input.seekg(22, std::ios::beg);
        if (!input)
            return false;
    }
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    reader->setVersion("AC1021", true);

    bool inBlock = false;
    bool targetBlock = false;
    bool blockEntitySubclassSeen = false;
    bool blockBeginSubclassSeen = false;
    bool blockHandleSeen = false;
    bool blockOwnerSeen = false;
    bool currentBlockAppDataInBaseScope = false;
    double currentBlockLineTypeScale = 1.0;
    bool currentBlockVisible = true;
    int currentBlockShadow = 0;
    std::string currentBlockLineWeight;
    std::string currentBlockTransparency;
    std::string currentBlockLayer;
    std::string currentBlockLineType;
    std::string currentBlockColor;
    std::string currentBlockColorName;
    std::vector<std::pair<int, std::string>> currentBlockAppData;
    int code = 0;
    while (reader->readRec(&code)) {
        if (inBlock && targetBlock && code == 1070) {
            snapshot.xdata.emplace_back(
                code, std::to_string(reader->getInt32()));
            continue;
        }
        if (code == 70 && inBlock && targetBlock) {
            snapshot.flags = std::to_string(reader->getInt32());
            continue;
        }
        if (code == 71 && inBlock && targetBlock) {
            snapshot.unloaded = std::to_string(reader->getInt32());
            continue;
        }
        if (code == 62 && inBlock) {
            currentBlockColor = std::to_string(reader->getInt32());
            if (targetBlock)
                snapshot.color = currentBlockColor;
            continue;
        }
        if (code == 420 && inBlock) {
            snapshot.trueColor = std::to_string(reader->getInt32());
            continue;
        }
        if (code == 48 && inBlock) {
            currentBlockLineTypeScale = reader->getDouble();
            continue;
        }
        if (code == 60 && inBlock) {
            currentBlockVisible = (reader->getInt32() & 1) == 0;
            continue;
        }
        if (code == 284 && inBlock) {
            currentBlockShadow = reader->getInt32();
            continue;
        }
        if (code == 370 && inBlock) {
            currentBlockLineWeight = std::to_string(reader->getInt32());
            continue;
        }
        if (code == 440 && inBlock) {
            currentBlockTransparency = std::to_string(reader->getInt32());
            continue;
        }
        const std::string value = reader->getRawValue();
        if (code == 0) {
            if (targetBlock) {
                snapshot.found = true;
                snapshot.followingRecord = value;
                return true;
            }
            inBlock = value == "BLOCK";
            targetBlock = false;
            blockEntitySubclassSeen = false;
            blockBeginSubclassSeen = false;
            blockHandleSeen = false;
            blockOwnerSeen = false;
            currentBlockAppDataInBaseScope = false;
            currentBlockLineTypeScale = 1.0;
            currentBlockVisible = true;
            currentBlockShadow = 0;
            currentBlockLineWeight.clear();
            currentBlockTransparency.clear();
            currentBlockLayer.clear();
            currentBlockLineType.clear();
            currentBlockColor.clear();
            currentBlockColorName.clear();
            currentBlockAppData.clear();
        } else if (inBlock) {
            if (!targetBlock && code == 5)
                blockHandleSeen = true;
            if (!targetBlock && code == 330)
                blockOwnerSeen = true;
            if (code == 8)
                currentBlockLayer = value;
            if (code == 6)
                currentBlockLineType = value;
            if (code == 430)
                currentBlockColorName = value;
            if (code == 100 && value == "AcDbEntity")
                blockEntitySubclassSeen = true;
            if (code == 100 && value == "AcDbBlockBegin")
                blockBeginSubclassSeen = true;
            if (!targetBlock && code == 102
                && currentBlockAppData.empty()) {
                currentBlockAppDataInBaseScope = !blockEntitySubclassSeen
                    && !blockBeginSubclassSeen;
            }
            if (!targetBlock && (code == 102 || code == 1000))
                currentBlockAppData.emplace_back(code, value);
            if (code == 2 && value == "XREF_TEST") {
                targetBlock = true;
                snapshot.layer = currentBlockLayer;
                snapshot.lineType = currentBlockLineType;
                snapshot.color = currentBlockColor;
                snapshot.colorName = currentBlockColorName;
                snapshot.lineTypeScale = currentBlockLineTypeScale;
                snapshot.visible = currentBlockVisible;
                snapshot.shadow = std::to_string(currentBlockShadow);
                snapshot.lineWeight = currentBlockLineWeight;
                snapshot.transparency = currentBlockTransparency;
                snapshot.appDataInBaseScope =
                    currentBlockAppDataInBaseScope;
                snapshot.appDataAfterHandleAndOwner = blockHandleSeen
                    && blockOwnerSeen;
                snapshot.appData = currentBlockAppData;
            } else if (targetBlock && code == 1) {
                snapshot.path = value;
            } else if (targetBlock && code == 4) {
                snapshot.descriptionPresent = true;
                snapshot.description = value;
            } else if (targetBlock && code >= 1000 && code <= 1071) {
                snapshot.xdata.emplace_back(code, value);
            }
        }
    }
    return false;
}

bool writeMaterialRawCaptureControl(const std::filesystem::path& path,
                                    bool binary,
                                    bool invalidDiffuseProjection,
                                    bool omitLuminanceDelimiter,
                                    int diffuseMapperValueCount,
                                    int specularFault,
                                    int specularMapFault,
                                    int specularMapperValueCount,
                                    int reflectionFault,
                                    int reflectionMapperValueCount,
                                    int opacityFault,
                                    int opacityMapperValueCount,
                                    int bumpFault,
                                    int bumpMapperValueCount,
                                    int refractionFault,
                                    int refractionMapperValueCount,
                                    int normalFault,
                                    int normalMapperValueCount,
                                    bool addGenProcTail,
                                    int specularMethodCode = 76);
}
