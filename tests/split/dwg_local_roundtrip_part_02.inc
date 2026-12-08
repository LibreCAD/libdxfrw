namespace {
class DwgGroupDictionaryProbe final : public dx_iface {
public:
    enum class Scenario {
        Empty,
        Valid,
        DirectNodAlias,
        DirectNodAliasBeforeGroup,
        DuplicateKey,
        UnregisteredFrame,
        MissingFrame,
        DuplicateEmission,
        WrongParent,
        MissingMember,
        ManyGroups,
        EmptyDescription,
        RootedXrecord,
        RootedXrecordEed,
        GroupMetadata,
    };

    DwgGroupDictionaryProbe(dwgRW* writer, Scenario scenario, bool withLayerRef = false,
                           std::string layerRefName = "ROOTED_LAYER_REF")
        : writer_(writer), scenario_(scenario), withLayerRef_(withLayerRef), layerRefName_(std::move(layerRefName)) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {
        if (writer_ == nullptr || scenario_ == Scenario::Empty
            || scenario_ == Scenario::UnregisteredFrame)
            return;
        if (scenario_ == Scenario::ManyGroups) {
            registeredManyGroups_ = true;
            for (std::uint32_t index = 0; index < kManyGroupCount; ++index) {
                if (!writer_->registerDwgGroupDictionaryEntry(
                        manyGroupName(index), kGroupHandle + index)) {
                    registeredManyGroups_ = false;
                    break;
                }
            }
            return;
        }
        if (scenario_ == Scenario::DirectNodAliasBeforeGroup) {
            acceptedDirectNodAliasBeforeGroup_ =
                writer_->registerDwgNamedObjectDictionaryEntry(
                    "FAST_GROUP_KEY", kGroupHandle);
            rejectedGroupAfterDirectNodAlias_ =
                acceptedDirectNodAliasBeforeGroup_
                && !writer_->registerDwgGroupDictionaryEntry(
                    "FAST_GROUP_KEY", kGroupHandle);
            return;
        }
        registeredGroup_ = writer_->registerDwgGroupDictionaryEntry(
            "FAST_GROUP_KEY", kGroupHandle);
        if (scenario_ == Scenario::RootedXrecord || scenario_ == Scenario::RootedXrecordEed
            || scenario_ == Scenario::GroupMetadata)
            registeredRootedXrecord_ = writer_->registerDwgNamedObjectDictionaryEntry(
                "FAST_XRECORD_KEY", kFollowingHandle);
        if (scenario_ == Scenario::DirectNodAlias) {
            rejectedDirectNodAlias_ = registeredGroup_
                && !writer_->registerDwgNamedObjectDictionaryEntry(
                    "FAST_GROUP_KEY", kGroupHandle);
        } else if (scenario_ == Scenario::DuplicateKey) {
            rejectedDuplicateKey_ = registeredGroup_
                && !writer_->registerDwgGroupDictionaryEntry(
                    "fast_group_key", kSecondGroupHandle);
        }
    }
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeLTypes() override {}
    void writeLayers() override {
        if (withLayerRef_ && scenario_ == Scenario::RootedXrecordEed) {
            DRW_Layer layer; layer.name = layerRefName_;
            if (writer_) (void)writer_->addLayer(&layer);
        }
    }
    void writeTextstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void collectDwgAppIds() override {
        if (scenario_ != Scenario::RootedXrecordEed && scenario_ != Scenario::GroupMetadata) return;
        DRW_AppId app;
        app.name = "ROOTED_XRECORD_APP";
        registeredEedApp_ = writer_ && writer_->addAppId(&app);
    }
    void writeAppId() override {}
    void writeEntities() override {
        if (writer_ == nullptr)
            return;
        line_.handle = kLineHandle;
        line_.basePoint = DRW_Coord(1.0, 2.0, 3.0);
        line_.secPoint = DRW_Coord(4.0, 5.0, 6.0);
        wroteLine_ = writer_->writeLine(&line_);
        secondLine_.handle = kSecondLineHandle;
        secondLine_.basePoint = DRW_Coord(-1.0, -2.0, -3.0);
        secondLine_.secPoint = DRW_Coord(-4.0, -5.0, -6.0);
        wroteSecondLine_ = writer_->writeLine(&secondLine_);
    }
    void writeObjects() override {
        if (writer_ == nullptr || scenario_ == Scenario::Empty
            || scenario_ == Scenario::MissingFrame)
            return;

        if (scenario_ == Scenario::ManyGroups) {
            for (std::uint32_t index = 0; index < kManyGroupCount; ++index) {
                DRW_Group group;
                group.handle = kGroupHandle + index;
                group.parentHandle = DRW::DwgAcadGroupDictionaryHandle;
                group.name = manyGroupName(index);
                group.m_entityHandles = {kLineHandle, kSecondLineHandle};
                if (!registeredManyGroups_ || !writer_->writeGroup(&group))
                    return;
                ++manyGroupsWritten_;
            }
            return;
        }

        DRW_Group group;
        group.handle = kGroupHandle;
        group.parentHandle = scenario_ == Scenario::WrongParent
            ? DRW::DwgNamedObjectsDictionaryHandle
            : DRW::DwgAcadGroupDictionaryHandle;
        group.name = "FAST_GROUP_KEY";
        group.m_description = scenario_ == Scenario::EmptyDescription
            ? "" : "GROUP_DESCRIPTION_IS_DISTINCT";
        group.m_entityHandles = {kLineHandle,
            scenario_ == Scenario::MissingMember
                ? kMissingMemberHandle : kSecondLineHandle};
        if (scenario_ == Scenario::GroupMetadata) {
            group.xDictHandle = kExtensionDictionaryHandle;
            group.reactorHandles = {kFollowingHandle};
            (void)group.addExtData(std::make_unique<DRW_Variant>(1001, std::string("ROOTED_XRECORD_APP")));
            (void)group.addExtData(std::make_unique<DRW_Variant>(1000, std::string("GROUP_caf\xC3\xA9_METADATA")));
        }
        if (scenario_ == Scenario::UnregisteredFrame) {
            firstGroupWrite_ = writer_->writeGroup(&group);
            return;
        }
        firstGroupWrite_ = registeredGroup_ && writer_->writeGroup(&group);
        if (scenario_ == Scenario::DuplicateEmission && firstGroupWrite_)
            rejectedDuplicateEmission_ = !writer_->writeGroup(&group);
        if (firstGroupWrite_) {
            DRW_XRecord following;
            following.handle = kFollowingHandle;
            following.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            following.m_values.emplace_back(
                1, UTF8STRING("GROUP_FOLLOWING_SENTINEL"));
            if (scenario_ == Scenario::RootedXrecord || scenario_ == Scenario::RootedXrecordEed
                || scenario_ == Scenario::GroupMetadata) {
                following.m_values.clear();
                following.m_dataEntries = {DRW_Variant(1, "ROOTED_caf\xC3\xA9_VALUE"),
                    DRW_Variant(90, 77), DRW_Variant(330, std::uint64_t(kGroupHandle)),
                    DRW_Variant(320, std::uint64_t(0xBEEFu)),
                    DRW_Variant(310, std::vector<std::uint8_t>{0x13u, 0xA5u}),
                    DRW_Variant(10, DRW_Coord(1.25, 2.5, 3.75)),
                    DRW_Variant(160, std::int64_t(1234567890123LL))};
                if (scenario_ == Scenario::RootedXrecordEed) {
                    for (const auto& value : std::vector<DRW_Variant>{
                            {1001, std::string("ROOTED_XRECORD_APP")},
                            {1000, std::string("ROOTED_caf\xC3\xA9_EED")},
                            {1002, std::string("{")}, {1070, 17}, {1002, std::string("}")},
                            {1004, std::vector<std::uint8_t>{0x13u, 0xA5u}},
                            {1011, DRW_Coord(7.0, 8.0, 9.0)}})
                        (void)following.addExtData(std::make_unique<DRW_Variant>(value));
                    if (withLayerRef_) {
                        auto reference = std::make_unique<DRW_Variant>(1003, layerRefName_);
                        reference->setLayerRefName(layerRefName_);
                        (void)following.addExtData(std::move(reference));
                    }
                }
            }
            wroteFollowing_ = writer_->writeXRecord(&following);
            if (scenario_ == Scenario::GroupMetadata) {
                DRW_Dictionary extension;
                extension.handle = kExtensionDictionaryHandle;
                extension.parentHandle = kGroupHandle;
                extension.m_entries = {{"GROUP_EXTENSION_VALUE", kExtensionValueHandle}};
                wroteGroupExtension_ = writer_->writeDictionary(&extension);
                DRW_XRecord child;
                child.handle = kExtensionValueHandle;
                child.parentHandle = kExtensionDictionaryHandle;
                child.m_dataEntries = {DRW_Variant(1, std::string("GROUP_EXTENSION_CHILD")),
                    DRW_Variant(330, std::uint64_t(kGroupHandle))};
                wroteGroupExtension_ = wroteGroupExtension_ && writer_->writeXRecord(&child);
            }
        }
    }
    bool finalizeDwgWrite() override {
        return (scenario_ != Scenario::RootedXrecord && scenario_ != Scenario::RootedXrecordEed
                && scenario_ != Scenario::GroupMetadata)
            || (registeredRootedXrecord_ && wroteFollowing_
                && (scenario_ != Scenario::GroupMetadata || (wroteGroupExtension_ && registeredEedApp_))
                && (scenario_ != Scenario::RootedXrecordEed || registeredEedApp_));
    }
    bool finalizeDwgWriteStructure() override { return true; }

    void addNamedObjectDictionary(const DRW_Dictionary& dictionary) override {
        rootDictionaryFlag_ = dictionary.extensionDictionaryFlag();
        rootDictionaryExtension_ = dictionary.xDictHandle;
        dx_iface::addNamedObjectDictionary(dictionary);
    }
    void addDictionary(const DRW_Dictionary& dictionary) override {
        if (dictionary.handle == DRW::DwgAcadGroupDictionaryHandle) {
            groupDictionaryFlag_ = dictionary.extensionDictionaryFlag();
            groupDictionaryExtension_ = dictionary.xDictHandle;
            const std::size_t expectedCount = scenario_ == Scenario::Empty
                ? 0u : scenario_ == Scenario::ManyGroups
                    ? kManyGroupCount : 1u;
            bool entriesMatch = dictionary.m_entries.size() == expectedCount;
            if (entriesMatch && scenario_ == Scenario::ManyGroups) {
                for (std::uint32_t index = 0;
                     index < kManyGroupCount; ++index) {
                    const DRW_Dictionary::Entry& entry =
                        dictionary.m_entries[index];
                    if (entry.m_name != manyGroupName(index)
                        || entry.m_handle != kGroupHandle + index) {
                        entriesMatch = false;
                        break;
                    }
                }
            } else if (entriesMatch && scenario_ != Scenario::Empty) {
                entriesMatch = dictionary.m_entries.front().m_name
                        == "FAST_GROUP_KEY"
                    && dictionary.m_entries.front().m_handle == kGroupHandle;
            }
            groupDictionarySeen_ =
                dictionary.parentHandle
                    == DRW::DwgNamedObjectsDictionaryHandle
                && dictionary.hasCompleteDwgEntries()
                && entriesMatch;
        }
        dx_iface::addDictionary(dictionary);
    }
    void addGroup(const DRW_Group& group) override {
        if (scenario_ == Scenario::ManyGroups) {
            const std::size_t index = manyGroupsSeenCount_++;
            manyGroupsValid_ = manyGroupsValid_
                && index < kManyGroupCount
                && group.handle == kGroupHandle + index
                && group.parentHandle == DRW::DwgAcadGroupDictionaryHandle
                && group.name.empty() && group.m_description.empty()
                && group.m_entityHandles == std::vector<std::uint32_t>{
                    kLineHandle, kSecondLineHandle};
        } else {
            groupSeen_ = group.handle == kGroupHandle
            && group.parentHandle == DRW::DwgAcadGroupDictionaryHandle
            && group.name.empty()
            && group.m_description == (scenario_ == Scenario::EmptyDescription
                ? "" : "GROUP_DESCRIPTION_IS_DISTINCT")
            && group.m_selectable && !group.m_isUnnamed
            && group.m_entityHandles == std::vector<std::uint32_t>{
                kLineHandle, kSecondLineHandle};
        }
        dx_iface::addGroup(group);
    }
    void addXRecord(const DRW_XRecord& record) override {
        if (record.handle == kFollowingHandle) {
            followingSeen_ = record.parentHandle
                    == DRW::DwgNamedObjectsDictionaryHandle
                && record.m_values.size() == 1u
                && record.m_values.front().code() == 1
                && record.m_values.front().c_str() != nullptr
                && std::string(record.m_values.front().c_str())
                    == "GROUP_FOLLOWING_SENTINEL";
        }
        dx_iface::addXRecord(record);
    }

    bool registeredGroup() const { return registeredGroup_; }
    bool rejectedDirectNodAlias() const { return rejectedDirectNodAlias_; }
    bool rejectedGroupAfterDirectNodAlias() const {
        return acceptedDirectNodAliasBeforeGroup_
            && rejectedGroupAfterDirectNodAlias_;
    }
    bool rejectedDuplicateKey() const { return rejectedDuplicateKey_; }
    bool rejectedDuplicateEmission() const { return rejectedDuplicateEmission_; }
    bool firstGroupWrite() const { return firstGroupWrite_; }
    bool wroteLine() const { return wroteLine_; }
    bool wroteSecondLine() const { return wroteSecondLine_; }
    bool wroteFollowing() const { return wroteFollowing_; }
    bool groupDictionarySeen() const { return groupDictionarySeen_; }
    bool generatedDictionaryExtensionsMatch(DRW::Version version) const {
        const int expected = version >= DRW::AC1018 ? 1 : 0;
        return rootDictionaryFlag_ == expected && groupDictionaryFlag_ == expected
            && rootDictionaryExtension_ == 0u && groupDictionaryExtension_ == 0u;
    }
    bool groupSeen() const { return groupSeen_; }
    bool followingSeen() const { return followingSeen_; }
    bool manyGroupsWritten() const {
        return registeredManyGroups_ && manyGroupsWritten_ == kManyGroupCount;
    }
    bool manyGroupsSeen() const {
        return manyGroupsValid_ && manyGroupsSeenCount_ == kManyGroupCount;
    }

    static constexpr std::uint32_t kLineHandle = 0x500u;
    static constexpr std::uint32_t kSecondLineHandle = 0x501u;
    static constexpr std::uint32_t kGroupHandle = 0x600u;
    static constexpr std::uint32_t kSecondGroupHandle = 0x601u;
    static constexpr std::uint32_t kFollowingHandle = 0x700u;
    static constexpr std::uint32_t kExtensionDictionaryHandle = 0x702u;
    static constexpr std::uint32_t kExtensionValueHandle = 0x703u;
    static constexpr std::uint32_t kMissingMemberHandle = 0xDEADu;
    static constexpr std::uint32_t kManyGroupCount = 128u;

    static std::string manyGroupName(std::uint32_t index) {
        return "FAST_GROUP_" + std::to_string(index);
    }

private:
    dwgRW* writer_ {nullptr};
    Scenario scenario_;
    bool withLayerRef_{false};
    std::string layerRefName_;
    bool registeredGroup_ {false};
    bool registeredRootedXrecord_ {false};
    bool registeredEedApp_ {false};
    bool rejectedDirectNodAlias_ {false};
    bool acceptedDirectNodAliasBeforeGroup_ {false};
    bool rejectedGroupAfterDirectNodAlias_ {false};
    bool rejectedDuplicateKey_ {false};
    bool rejectedDuplicateEmission_ {false};
    bool firstGroupWrite_ {false};
    bool wroteLine_ {false};
    bool wroteSecondLine_ {false};
    bool wroteFollowing_ {false};
    bool wroteGroupExtension_ {false};
    bool groupDictionarySeen_ {false};
    int rootDictionaryFlag_ {-1};
    int groupDictionaryFlag_ {-1};
    std::uint32_t rootDictionaryExtension_ {0};
    std::uint32_t groupDictionaryExtension_ {0};
    bool groupSeen_ {false};
    bool followingSeen_ {false};
    bool registeredManyGroups_ {false};
    bool manyGroupsValid_ {true};
    std::size_t manyGroupsWritten_ {0};
    std::size_t manyGroupsSeenCount_ {0};
    DRW_Line line_;
    DRW_Line secondLine_;
    dx_data data_;
};

class GroupIdentityFaultAdapter final : public dx_iface {
public:
    enum class Fault { None, Name, Owner, DuplicateRoot, DictionaryTarget, DuplicateKey };
    explicit GroupIdentityFaultAdapter(Fault fault) : fault_(fault) {}
    void clearFault() { fault_ = Fault::None; }
    void addGroup(const DRW_Group& source) override {
        DRW_Group group = source;
        if (fault_ == Fault::Name)
            group.name = "NOT_THE_DICTIONARY_KEY";
        if (fault_ == Fault::Owner)
            group.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        dx_iface::addGroup(group);
    }
    void addNamedObjectDictionary(const DRW_Dictionary& source) override {
        DRW_Dictionary dictionary = source;
        if (fault_ == Fault::DuplicateRoot) {
            const auto root = std::find_if(dictionary.m_entries.begin(), dictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) { return entry.m_name == "ACAD_GROUP"; });
            if (root != dictionary.m_entries.end()) {
                const auto duplicate = *root;
                dictionary.m_entries.push_back(duplicate);
            }
        }
        dx_iface::addNamedObjectDictionary(dictionary);
    }
    void addDictionary(const DRW_Dictionary& source) override {
        DRW_Dictionary dictionary = source;
        if (dictionary.handle == DRW::DwgAcadGroupDictionaryHandle
            && !dictionary.m_entries.empty()) {
            if (fault_ == Fault::DictionaryTarget)
                dictionary.m_entries.front().m_handle = DwgGroupDictionaryProbe::kSecondGroupHandle;
            if (fault_ == Fault::DuplicateKey) {
                auto duplicate = dictionary.m_entries.front();
                duplicate.m_name = "fast_group_key";
                dictionary.m_entries.push_back(std::move(duplicate));
            }
        }
        dx_iface::addDictionary(dictionary);
    }
private:
    Fault fault_;
};

class DwgGroupObjectIdentityExportProbe final : public dx_iface {
public:
    bool finalizeDxfWrite() override {
        if (!dx_iface::finalizeDxfWrite() || dxfW == nullptr)
            return false;
        const auto* context = dxfW->getWritingContext();
        if (context == nullptr)
            return false;
        const auto group = context->sourceHandleToWrittenObjectMap.find(
            DwgGroupDictionaryProbe::kGroupHandle);
        checked = group != context->sourceHandleToWrittenObjectMap.end()
            && dxfW->dxfWriteSourceObjectHasIdentity(
                DRW::DwgNamedObjectsDictionaryHandle, 0xCu, "DICTIONARY", "OBJECTS")
            && dxfW->dxfWriteRecordHasOwner(0xCu, 0u)
            && dxfW->dxfWriteSourceObjectHasIdentity(
                DRW::DwgAcadGroupDictionaryHandle, 0xDu, "DICTIONARY", "OBJECTS", 0xCu)
            && dxfW->dxfWriteSourceObjectHasIdentity(
                DwgGroupDictionaryProbe::kGroupHandle, group->second, "GROUP", "OBJECTS", 0xDu)
            && context->sourceHandleToWrittenObjectMap.count(
                DwgGroupDictionaryProbe::kFollowingHandle) == 0u;
        return checked;
    }
    bool checked{false};
};

class StandardDwgCaptureFaultAdapter final : public dx_iface {
public:
    enum class Fault { None, MissingPublication, MissingMembership,
                       DuplicateRaw, WrongSource, Description, MemberOrder,
                       CommonOwner, DictionaryKey, DictionaryFlags,
                       XRecordValue, MissingTyped, CorruptRaw };
    explicit StandardDwgCaptureFaultAdapter(Fault fault) : fault_(fault) {}
    void clearFault() { fault_ = Fault::None; }
    void addUnsupportedObject(const DRW_UnsupportedObject& source) override {
        if (source.m_handle == DwgGroupDictionaryProbe::kGroupHandle
            && fault_ == Fault::CorruptRaw) {
            auto corrupt = source;
            corrupt.m_rawBytes.pop_back();
            --corrupt.m_objectSize;
            dx_iface::addUnsupportedObject(corrupt);
            return;
        }
        dx_iface::addUnsupportedObject(source);
        if (source.m_handle == DwgGroupDictionaryProbe::kGroupHandle
            && fault_ == Fault::DuplicateRaw)
            dx_iface::addUnsupportedObject(source);
    }
    void addGroup(const DRW_Group& source) override {
        if (fault_ == Fault::MissingTyped)
            return;
        auto changed = source;
        if (fault_ == Fault::Description) changed.m_description += "changed";
        if (fault_ == Fault::MemberOrder)
            std::reverse(changed.m_entityHandles.begin(), changed.m_entityHandles.end());
        if (fault_ == Fault::CommonOwner) ++changed.parentHandle;
        dx_iface::addGroup(changed);
    }
    void addDictionary(const DRW_Dictionary& source) override {
        auto changed = source;
        if (fault_ == Fault::DictionaryKey && !changed.m_entries.empty())
            changed.m_entries.front().m_name += "changed";
        if (fault_ == Fault::DictionaryFlags) ++changed.cloning;
        dx_iface::addDictionary(changed);
    }
    void addXRecord(const DRW_XRecord& source) override {
        auto changed = source;
        if (fault_ == Fault::XRecordValue && !changed.m_values.empty())
            changed.m_values.front().addString(1, "changed");
        dx_iface::addXRecord(changed);
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& source) override {
        if (source.m_handle != DwgGroupDictionaryProbe::kGroupHandle) {
            dx_iface::addDwgFramePublication(source);
            return;
        }
        if (fault_ == Fault::MissingPublication)
            return;
        auto receipt = source;
        if (fault_ == Fault::WrongSource)
            ++receipt.m_sourceMapOrdinal;
        dx_iface::addDwgFramePublication(receipt);
    }
    void addDwgGroupMembership(const DRW_DwgGroupMembership& source) override {
        if (source.m_groupHandle == DwgGroupDictionaryProbe::kGroupHandle
            && fault_ == Fault::MissingMembership)
            return;
        dx_iface::addDwgGroupMembership(source);
    }
private:
    Fault fault_;
};

int runDwgGroupSourceIdentity(const std::string& path) {
    class Probe final : public dx_iface {
    public:
        void addUnsupportedObject(const DRW_UnsupportedObject& object) override {
            ++rawTypes[object.m_objectType];
            dx_iface::addUnsupportedObject(object);
        }
        std::map<int, std::size_t> rawTypes;
    } reader;
    dx_data data;
    if (!reader.fileImport(path, &data, false) || data.groups.empty()
        || data.groupCaptureFailed || data.groupNameResolutionFailed
        || data.hasStandardDwgObjectCaptureFailure()
        || data.hasStandardDwgObjectPayloadFailure()
        || !data.hasNamedObjectDictionary)
        return 1;
    for (const auto& group : data.groups) {
        const auto dictionary = std::find_if(data.dictionaries.begin(), data.dictionaries.end(),
            [&group](const DRW_Dictionary& value) { return value.handle == group.parentHandle; });
        if (dictionary == data.dictionaries.end() || !dictionary->hasCompleteDwgEntries()
            || dictionary->parentHandle != data.namedObjectDictionary.handle
            || std::count_if(dictionary->m_entries.begin(), dictionary->m_entries.end(),
                [&group](const DRW_Dictionary::Entry& entry) {
                    return entry.m_handle == group.handle && entry.m_name == group.name;
                }) != 1)
            return 1;
        std::cout << "GROUP identity handle=" << std::hex << group.handle << std::dec
                  << " name=" << std::quoted(group.name)
                  << " description=" << std::quoted(group.m_description)
                  << " members=" << group.m_entityHandles.size()
                  << " unnamed=" << group.m_isUnnamed << '\n';
    }
    for (const auto& type : reader.rawTypes)
        std::cout << "Raw companion type=" << type.first << " count=" << type.second << '\n';
    std::cout << "Standard-object source capture frames="
              << data.dwgReadOutcome.standardObjectFramesCaptured
              << " sourceReceiptsMatched="
              << data.dwgReadOutcome.standardObjectSourceReceiptsMatched
              << " typedPayloadsMatched="
              << data.dwgReadOutcome.standardObjectTypedPayloadsMatched
              << " opaquePayloadsMatched="
              << data.dwgReadOutcome.standardObjectOpaquePayloadsMatched
              << " otherOpaqueFramesRetainedForCorrelation="
              << data.dwgReadOutcome.opaqueFramesRetainedByAdapter << '\n';
    std::cout << "GROUP source identity: PASS; complete DWG conversion remains separately gated\n";
    return 0;
}

enum class LayoutDictionaryFault {
    None,
    NonreciprocalAssociation,
    DuplicateName,
    DuplicateTarget,
    MissingEntry,
};

class LayoutPlotDpiProbe final : public dx_iface {
public:
    LayoutPlotDpiProbe(dwgRW* writer, std::int32_t shadePlotResLevel,
                       std::int32_t shadePlotCustomDPI,
                       LayoutDictionaryFault dictionaryFault)
        : LayoutPlotDpiProbe(
              writer, shadePlotResLevel, shadePlotCustomDPI, 0,
              dictionaryFault
                  == LayoutDictionaryFault::NonreciprocalAssociation,
              DRW::AC1024, false, 0, {}, {}, 0, 0, 0, 0, {}, {}, {},
              dictionaryFault) {}

    LayoutPlotDpiProbe(dwgRW* writer, std::int32_t shadePlotResLevel,
                       std::int32_t shadePlotCustomDPI,
                       std::uint32_t expectedPaperSpaceBlockRecordHandle = 0,
                       bool mismatchLayoutOwner = false,
                       DRW::Version version = DRW::AC1024,
                       bool nonDefaultCurrentPaperLayout = false,
                       std::uint32_t expectedSecondPaperSpaceBlockRecordHandle = 0,
                       std::array<std::uint32_t, 2> expectedLayoutViewports = {},
                       std::array<std::uint32_t, 2> expectedSecondLayoutViewports = {},
                       std::uint32_t expectedInsertHandle = 0,
                       std::uint32_t expectedAttribHandle = 0,
                       std::uint32_t expectedSeqEndHandle = 0,
                       std::uint32_t expectedInsertTargetBlockHandle = 0,
                       DRW::DwgBlockWriteResult expectedBlockWriteResult = {},
                       std::array<std::uint32_t, 2>
                           expectedCanonicalPaperSpaceViewports = {},
                       std::vector<std::uint32_t>
                           expectedCanonicalPaperSpaceEntityHandles = {},
                       LayoutDictionaryFault dictionaryFault =
                           LayoutDictionaryFault::None,
                       bool includeLegacyViewportFrames = false,
                       bool includePaperSpaceCompoundInsert = false)
        : writer_(writer), shadePlotResLevel_(shadePlotResLevel),
          shadePlotCustomDPI_(shadePlotCustomDPI),
          paperSpaceBlockRecordHandle_(
              expectedPaperSpaceBlockRecordHandle),
          secondPaperSpaceBlockRecordHandle_(
              expectedSecondPaperSpaceBlockRecordHandle),
          expectedLayoutViewports_(expectedLayoutViewports),
          expectedSecondLayoutViewports_(expectedSecondLayoutViewports),
          expectedCanonicalPaperSpaceViewports_(
              expectedCanonicalPaperSpaceViewports),
          expectedCanonicalPaperSpaceEntityHandles_(
              std::move(expectedCanonicalPaperSpaceEntityHandles)),
          expectedInsertHandle_(expectedInsertHandle),
          expectedAttribHandle_(expectedAttribHandle),
          expectedSeqEndHandle_(expectedSeqEndHandle),
          expectedInsertTargetBlockHandle_(expectedInsertTargetBlockHandle),
          expectedBlockWriteResult_(expectedBlockWriteResult),
          mismatchLayoutOwner_(mismatchLayoutOwner), version_(version),
          nonDefaultCurrentPaperLayout_(nonDefaultCurrentPaperLayout),
          dictionaryFault_(dictionaryFault),
          includeLegacyViewportFrames_(includeLegacyViewportFrames),
          includePaperSpaceCompoundInsert_(
              includePaperSpaceCompoundInsert) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }

    void writeDwgClasses() override {
        if (writer_ != nullptr) {
            registeredLayoutDictionary_ =
                writer_->registerDwgNamedObjectDictionaryEntry(
                    "ACAD_LAYOUT", kLayoutDictionaryHandle);
            registeredFollowingObject_ =
                writer_->registerDwgNamedObjectDictionaryEntry(
                    "LOCAL_LAYOUT_FOLLOWING", kFollowingObjectHandle);
        }
    }

    void writeBlocks() override {
        if (writer_ == nullptr)
            return;

        nestedTargetBlockRecordHandle_ = writer_->defineBlock(
            "LOCAL_LAYOUT_NESTED_TARGET", DRW_Coord(), 0);
        if (nestedTargetBlockRecordHandle_ == 0
            || !writer_->beginBlockContent(
                nestedTargetBlockRecordHandle_)) {
            fail();
            return;
        }
        DRW_Line nestedTargetMarker;
        nestedTargetMarker.basePoint = DRW_Coord(3000.0, 300.0, 0.0);
        nestedTargetMarker.secPoint = DRW_Coord(3001.0, 301.0, 0.0);
        const bool wroteNestedTargetMarker =
            writer_->writeLine(&nestedTargetMarker);
        nestedTargetMarkerHandle_ = nestedTargetMarker.handle;
        const bool endedNestedTarget = writer_->endBlockContent();
        if (!wroteNestedTargetMarker || nestedTargetMarkerHandle_ == 0
            || !endedNestedTarget) {
            fail();
            return;
        }

        insertTargetBlockRecordHandle_ = writer_->defineBlock(
            "LOCAL_LAYOUT_INSERT_TARGET", DRW_Coord(), 0);
        if (insertTargetBlockRecordHandle_ == 0) {
            fail();
            return;
        }
        if (!writer_->beginBlockContent(insertTargetBlockRecordHandle_)) {
            fail();
            return;
        }
        DRW_Line insertTargetMarker;
        insertTargetMarker.basePoint = DRW_Coord(3100.0, 310.0, 0.0);
        insertTargetMarker.secPoint = DRW_Coord(3101.0, 311.0, 0.0);
        const bool wroteInsertTargetMarker =
            writer_->writeLine(&insertTargetMarker);
        insertTargetMarkerHandle_ = insertTargetMarker.handle;
        DRW_Insert nestedInsert;
        nestedInsert.name = "LOCAL_LAYOUT_NESTED_TARGET";
        nestedInsert.basePoint = DRW_Coord(3105.0, 315.0, 0.0);
        nestedInsert.blockRecH.ref = nestedTargetBlockRecordHandle_;
        nestedInsert.parentHandle = DRW::NoHandle;
        nestedInsert.seqendH.code = 1u;
        nestedInsert.seqendH.size = 1u;
        auto nestedAttribute = std::make_shared<DRW_Attrib>();
        nestedAttribute->tag = "NESTED_BLOCK_INSERT_TAG";
        nestedAttribute->text = "NESTED_BLOCK_INSERT_VALUE";
        nestedAttribute->basePoint = DRW_Coord(3106.0, 316.0, 0.0);
        nestedAttribute->height = 2.5;
        nestedAttribute->parentHandle = DRW::NoHandle;
        nestedAttribute->space = DRW::ModelSpace;
        nestedInsert.attlist.push_back(nestedAttribute);
        const bool wroteNestedInsert = writer_->writeInsert(&nestedInsert)
            && nestedInsert.handle != 0u && nestedAttribute->handle != 0u
            && nestedInsert.seqendH.ref != 0u;
        if (wroteNestedInsert) {
            nestedInsertHandle_ = nestedInsert.handle;
            nestedAttribHandle_ = nestedAttribute->handle;
            nestedSeqEndHandle_ = nestedInsert.seqendH.ref;
        }
        const bool endedInsertTarget = writer_->endBlockContent();
        if (!wroteInsertTargetMarker || !wroteNestedInsert
            || !endedInsertTarget) {
            fail();
            return;
        }

        DRW_Block_Record secondRecord;
        secondRecord.name = "*Paper_Space19";
        secondRecord.layoutHandle = kSecondLayoutHandle;
        secondPaperSpaceBlockRecordHandle_ =
            writer_->defineBlock(secondRecord);
        if (secondPaperSpaceBlockRecordHandle_ == 0) {
            fail();
            return;
        }
        if (!writePaperLayoutContent(
                secondPaperSpaceBlockRecordHandle_, 1907.0, 190.0,
                "SECOND_LAYOUT_TEXT", secondLayoutViewports_,
                secondLayoutEntityHandles_,
                includePaperSpaceCompoundInsert_)) {
            fail();
            return;
        }

        DRW_Block_Record record;
        record.name = "*Paper_Space7";
        record.layoutHandle = nonDefaultCurrentPaperLayout_
            ? kDefaultLayoutHandle : kLayoutHandle;
        paperSpaceBlockRecordHandle_ = writer_->defineBlock(record);
        if (paperSpaceBlockRecordHandle_ == 0) {
            fail();
            return;
        }
        if (!writePaperLayoutContent(
                paperSpaceBlockRecordHandle_, 707.0, 70.0,
                nonDefaultCurrentPaperLayout_
                    ? "DEFAULT_LAYOUT_TEXT" : "DPI_LAYOUT_TEXT",
                layoutViewports_,
                layoutEntityHandles_)) {
            fail();
            return;
        }
        wroteLayoutEntity_ = true;
        wroteSecondLayoutEntity_ = true;
    }

    void writeEntities() override {
        if (writer_ == nullptr)
            return;

        DRW_Insert insert;
        insert.name = "LOCAL_LAYOUT_INSERT_TARGET";
        insert.basePoint = DRW_Coord(3210.0, 321.0, 0.0);
        insert.blockRecH.ref = insertTargetBlockRecordHandle_;
        insert.parentHandle = DRW::NoHandle;
        insert.seqendH.code = 1u;
        insert.seqendH.size = 1u;
        auto attribute = std::make_shared<DRW_Attrib>();
        attribute->tag = "LAYOUT_INSERT_TAG";
        attribute->text = "MODEL_SPACE_ATTRIBUTE";
        attribute->basePoint = DRW_Coord(3211.0, 322.0, 0.0);
        attribute->height = 2.5;
        attribute->parentHandle = DRW::NoHandle;
        attribute->space = DRW::ModelSpace;
        insert.attlist.push_back(attribute);
        wroteInsert_ = writer_->writeInsert(&insert);
        if (wroteInsert_) {
            insertHandle_ = insert.handle;
            attribHandle_ = attribute->handle;
            seqEndHandle_ = insert.seqendH.ref;
        } else {
            fail();
            return;
        }

        if (nonDefaultCurrentPaperLayout_
            && !writeCanonicalPaperLayoutContent()) {
            fail();
        }
    }

    void writeObjects() override {
        if (writer_ == nullptr || !registeredLayoutDictionary_)
            return;

        DRW_Dictionary layouts;
        layouts.handle = kLayoutDictionaryHandle;
        layouts.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        layouts.cloning = 1;
        layouts.hardOwner = 1;
        layouts.m_entries = {
            {"Layout1", kDefaultLayoutHandle},
            {"LOCAL_LAYOUT_SECOND", kSecondLayoutHandle},
            {"LOCAL_LAYOUT_DPI", kLayoutHandle},
        };
        if (dictionaryFault_ == LayoutDictionaryFault::DuplicateName)
            layouts.m_entries[1].m_name = "Layout1";
        else if (dictionaryFault_ == LayoutDictionaryFault::DuplicateTarget)
            layouts.m_entries[1].m_handle = kLayoutHandle;
        else if (dictionaryFault_ == LayoutDictionaryFault::MissingEntry)
            layouts.m_entries.pop_back();
        wroteLayoutDictionary_ = writer_->writeDictionary(&layouts);

        DRW_Layout defaultLayout;
        defaultLayout.handle = kDefaultLayoutHandle;
        defaultLayout.parentHandle = kLayoutDictionaryHandle;
        defaultLayout.name = "Layout1";
        defaultLayout.tabOrder = 0;
        defaultLayout.layoutFlags = 1;
        defaultLayout.paperSpaceBlockRecordHandle.ref =
            nonDefaultCurrentPaperLayout_
                ? paperSpaceBlockRecordHandle_
                : DRW::DwgPaperSpaceBlockRecordHandle;
        if (nonDefaultCurrentPaperLayout_)
            setLayoutViewportReferences(defaultLayout, layoutViewports_);
        wroteDefaultLayout_ = writer_->writeLayout(&defaultLayout);

        DRW_Layout layout;
        layout.handle = kLayoutHandle;
        layout.parentHandle = kLayoutDictionaryHandle;
        layout.name = "LOCAL_LAYOUT_DPI";
        layout.tabOrder = 1;
        layout.layoutFlags = 1;
        layout.paperSpaceBlockRecordHandle.ref = nonDefaultCurrentPaperLayout_
            ? DRW::DwgPaperSpaceBlockRecordHandle
            : (mismatchLayoutOwner_ ? paperSpaceBlockRecordHandle_ + 1u
                                    : paperSpaceBlockRecordHandle_);
        setLayoutViewportReferences(
            layout, nonDefaultCurrentPaperLayout_
                ? canonicalPaperSpaceViewports_ : layoutViewports_);
        layout.shadePlotMode = 1;
        layout.shadePlotResLevel = shadePlotResLevel_;
        layout.shadePlotCustomDPI = shadePlotCustomDPI_;
        wroteLayout_ = writer_->writeLayout(&layout);

        DRW_Layout secondLayout;
        secondLayout.handle = kSecondLayoutHandle;
        secondLayout.parentHandle = kLayoutDictionaryHandle;
        secondLayout.name = "LOCAL_LAYOUT_SECOND";
        secondLayout.tabOrder = 2;
        secondLayout.layoutFlags = 1;
        secondLayout.paperSpaceBlockRecordHandle.ref =
            secondPaperSpaceBlockRecordHandle_;
        setLayoutViewportReferences(secondLayout, secondLayoutViewports_);
        wroteSecondLayout_ = writer_->writeLayout(&secondLayout);

        DRW_XRecord following;
        following.handle = kFollowingObjectHandle;
        following.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        following.m_values.emplace_back(
            1, UTF8STRING("LOCAL_LAYOUT_FOLLOWING_SENTINEL"));
        wroteFollowingObject_ = writer_->writeXRecord(&following);
    }

    bool finalizeDwgWriteStructure() override {
        writerBlockOwnerGraphValid_ = writerBlockOwnersMatch();
        return writerBlockOwnerGraphValid_;
    }

    void addBlockRecord(const DRW_Block_Record& record) override {
        dx_iface::addBlockRecord(record);
        if (writer_ != nullptr)
            return;

        const auto expected = std::find_if(
            expectedBlockWriteResult_.blockRecords.cbegin(),
            expectedBlockWriteResult_.blockRecords.cend(),
            [&record](const DRW::DwgBlockWriteRecord& candidate) {
                return candidate.blockRecordHandle == record.handle;
            });
        if (expected == expectedBlockWriteResult_.blockRecords.cend()
            || !visitedBlockRecordHandles_.insert(record.handle).second) {
            readBlockRecordOwnershipGraph_ = false;
            return;
        }

        const auto delimiters =
            DwgBlockOwnershipTestAccess::blockDelimiters(record);
        bool membersMatch = record.insertHandles == expected->insertHandles;
        if (version_ <= DRW::AC1015) {
            const auto actualChain =
                DwgBlockOwnershipTestAccess::legacyEntityChain(record);
            const std::uint32_t expectedFirst =
                expected->entityHandles.empty()
                    ? DRW::NoHandle : expected->entityHandles.front();
            const std::uint32_t expectedLast =
                expected->entityHandles.empty()
                    ? DRW::NoHandle : expected->entityHandles.back();
            membersMatch = membersMatch
                && record.entityMapCount() == 0u
                && actualChain.first == expectedFirst
                && actualChain.second == expectedLast;
        } else {
            const std::vector<std::uint32_t> actualOwnedEntities =
                DwgBlockOwnershipTestAccess::ownedEntityHandles(record);
            membersMatch = membersMatch
                && record.entityMapCount() == expected->entityHandles.size()
                && actualOwnedEntities == expected->entityHandles;
        }

        std::uint32_t expectedLayoutHandle = 0;
        if (record.handle == DRW::DwgPaperSpaceBlockRecordHandle) {
            expectedLayoutHandle = nonDefaultCurrentPaperLayout_
                ? kLayoutHandle : kDefaultLayoutHandle;
        } else if (record.handle == secondPaperSpaceBlockRecordHandle_) {
            expectedLayoutHandle = kSecondLayoutHandle;
        } else if (record.handle == paperSpaceBlockRecordHandle_) {
            expectedLayoutHandle = nonDefaultCurrentPaperLayout_
                ? kDefaultLayoutHandle : kLayoutHandle;
        }
        const bool recordMatches = membersMatch
            && delimiters.first == expected->blockHandle
            && delimiters.second == expected->endBlockHandle
            && record.layoutHandle == expectedLayoutHandle;
        if (!recordMatches) {
            std::cerr << "parsed BLOCK_RECORD ownership differs from writer "
                         "ledger: handle=" << record.handle
                      << " version=" << static_cast<int>(version_) << '\n';
        }
        readBlockRecordOwnershipGraph_ =
            readBlockRecordOwnershipGraph_ && recordMatches;
    }

    void addNamedObjectDictionary(const DRW_Dictionary& dictionary) override {
        if (dictionary.handle != DRW::DwgNamedObjectsDictionaryHandle)
            return;
        ++namedObjectDictionaryCallbacks_;
        for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
            if (entry.m_name == "ACAD_LAYOUT"
                && entry.m_handle == kLayoutDictionaryHandle)
                readRootLayoutEntry_ = true;
            if (entry.m_name == "LOCAL_LAYOUT_FOLLOWING"
                && entry.m_handle == kFollowingObjectHandle)
                readFollowingRootEntry_ = true;
        }
    }

    void addDictionary(const DRW_Dictionary& dictionary) override {
        if (dictionary.handle != kLayoutDictionaryHandle)
            return;
        readLayoutDictionary_ = dictionary.parentHandle
                == DRW::DwgNamedObjectsDictionaryHandle
            && dictionary.m_entries.size() == 3u
            && dictionary.m_entries[0].m_name == "Layout1"
            && dictionary.m_entries[0].m_handle == kDefaultLayoutHandle
            && dictionary.m_entries[1].m_name == "LOCAL_LAYOUT_SECOND"
            && dictionary.m_entries[1].m_handle == kSecondLayoutHandle
            && dictionary.m_entries[2].m_name == "LOCAL_LAYOUT_DPI"
            && dictionary.m_entries[2].m_handle == kLayoutHandle;
    }

    void addLayout(const DRW_Layout& layout) override {
        if (layout.handle == kDefaultLayoutHandle) {
            readDefaultLayout_ = layout.name == "Layout1"
                && layout.parentHandle == kLayoutDictionaryHandle
                && layout.paperSpaceBlockRecordHandle.ref
                    == (nonDefaultCurrentPaperLayout_
                            ? paperSpaceBlockRecordHandle_
                            : DRW::DwgPaperSpaceBlockRecordHandle)
                && (!nonDefaultCurrentPaperLayout_
                    || version_ < DRW::AC1018
                    || (layout.lastActiveViewportHandle.ref
                            == expectedLayoutViewports_[0]
                        && viewportReferencesMatch(
                            layout, expectedLayoutViewports_)));
        } else if (layout.handle == kSecondLayoutHandle) {
            readSecondLayout_ = layout.name == "LOCAL_LAYOUT_SECOND"
                && layout.parentHandle == kLayoutDictionaryHandle
                && layout.paperSpaceBlockRecordHandle.ref
                    == secondPaperSpaceBlockRecordHandle_
                && (version_ < DRW::AC1018
                    || (layout.lastActiveViewportHandle.ref
                            == expectedSecondLayoutViewports_[0]
                        && viewportReferencesMatch(
                            layout, expectedSecondLayoutViewports_)));
        } else if (layout.handle == kLayoutHandle) {
            readLayout_ = layout.name == "LOCAL_LAYOUT_DPI"
                && layout.parentHandle == kLayoutDictionaryHandle
                && layout.paperSpaceBlockRecordHandle.ref
                    == (nonDefaultCurrentPaperLayout_
                            ? DRW::DwgPaperSpaceBlockRecordHandle
                            : paperSpaceBlockRecordHandle_)
                && (version_ < DRW::AC1018
                    || (layout.lastActiveViewportHandle.ref
                            == (nonDefaultCurrentPaperLayout_
                                    ? expectedCanonicalPaperSpaceViewports_[0]
                                    : expectedLayoutViewports_[0])
                        && viewportReferencesMatch(
                            layout, nonDefaultCurrentPaperLayout_
                                ? expectedCanonicalPaperSpaceViewports_
                                : expectedLayoutViewports_)))
                && (version_ < DRW::AC1018
                    || (layout.shadePlotMode == 1
                        && layout.shadePlotResLevel == shadePlotResLevel_
                        && layout.shadePlotCustomDPI == shadePlotCustomDPI_));
        }
    }

    void addXRecord(const DRW_XRecord& xrecord) override {
        if (xrecord.handle == kFollowingObjectHandle)
            readFollowingObject_ = xrecord.parentHandle
                    == DRW::DwgNamedObjectsDictionaryHandle
                && xrecord.m_values.size() == 1u
                && xrecord.m_values.front().code() == 1
                && xrecord.m_values.front().type() == DRW_Variant::STRING
                && xrecord.m_values.front().content.s != nullptr
                && *xrecord.m_values.front().content.s
                    == "LOCAL_LAYOUT_FOLLOWING_SENTINEL";
    }

    bool writeComplete() const {
        return registeredLayoutDictionary_ && registeredFollowingObject_
            && wroteLayoutDictionary_
            && paperSpaceBlockRecordHandle_ != 0
            && secondPaperSpaceBlockRecordHandle_ != 0
            && insertTargetBlockRecordHandle_ != 0
            && nestedTargetBlockRecordHandle_ != 0
            && nestedTargetMarkerHandle_ != 0 && nestedInsertHandle_ != 0
            && nestedAttribHandle_ != 0 && nestedSeqEndHandle_ != 0
            && wroteLayoutEntity_ && wroteSecondLayoutEntity_ && wroteInsert_
            && (version_ < DRW::AC1018
                || (layoutViewports_[0] != 0 && layoutViewports_[1] != 0
                    && secondLayoutViewports_[0] != 0
                    && secondLayoutViewports_[1] != 0
                    && (!nonDefaultCurrentPaperLayout_
                        || (canonicalPaperSpaceViewports_[0] != 0
                            && canonicalPaperSpaceViewports_[1] != 0))))
            && insertHandle_ != 0 && attribHandle_ != 0 && seqEndHandle_ != 0
            && wroteDefaultLayout_ && wroteSecondLayout_ && wroteLayout_
            && wroteFollowingObject_ && writerBlockOwnerGraphValid_;
    }

    std::uint32_t paperSpaceBlockRecordHandle() const noexcept {
        return paperSpaceBlockRecordHandle_;
    }

    std::uint32_t secondPaperSpaceBlockRecordHandle() const noexcept {
        return secondPaperSpaceBlockRecordHandle_;
    }

    std::array<std::uint32_t, 2> layoutViewports() const noexcept {
        return layoutViewports_;
    }

    std::array<std::uint32_t, 2> secondLayoutViewports() const noexcept {
        return secondLayoutViewports_;
    }

    std::array<std::uint32_t, 2> canonicalPaperSpaceViewports() const noexcept {
        return canonicalPaperSpaceViewports_;
    }

    std::size_t capturedViewportFrameCount() const noexcept {
        return viewportFrameCount_;
    }

    const std::vector<std::uint32_t>& canonicalPaperSpaceEntityHandles() const
            noexcept {
        return canonicalPaperSpaceEntityHandles_;
    }

    std::uint32_t insertHandle() const noexcept { return insertHandle_; }
    std::uint32_t attribHandle() const noexcept { return attribHandle_; }
    std::uint32_t seqEndHandle() const noexcept { return seqEndHandle_; }
    std::uint32_t insertTargetBlockRecordHandle() const noexcept {
        return insertTargetBlockRecordHandle_;
    }

    DRW::DwgBlockWriteResult emittedBlockWriteResult() const {
        return emittedBlockWriteResult_;
    }

    bool readComplete() const {
        const std::size_t expectedPaperLayoutEntityCount =
            version_ >= DRW::AC1018 || includeLegacyViewportFrames_ ? 4u : 2u;
        const std::size_t expectedSecondLayoutEntityCount =
            expectedPaperLayoutEntityCount
            + (includePaperSpaceCompoundInsert_ ? 1u : 0u);
        const auto record = std::find_if(
            data_.blockRecords.cbegin(), data_.blockRecords.cend(),
            [this](const DRW_Block_Record& candidate) {
                return candidate.name == "*Paper_Space7"
                    && candidate.layoutHandle
                        == (nonDefaultCurrentPaperLayout_
                                ? kDefaultLayoutHandle : kLayoutHandle);
            });
        const auto secondRecord = std::find_if(
            data_.blockRecords.cbegin(), data_.blockRecords.cend(),
            [](const DRW_Block_Record& candidate) {
                return candidate.name == "*Paper_Space19"
                    && candidate.layoutHandle == kSecondLayoutHandle;
            });
        const auto block = std::find_if(
            data_.blocks.cbegin(), data_.blocks.cend(),
            [expectedPaperLayoutEntityCount](
                    const dx_ifaceBlock* candidate) {
                return candidate != nullptr
                    && candidate->name == "*Paper_Space7"
                    && candidate->ent.size()
                        == expectedPaperLayoutEntityCount;
            });
        const auto secondBlock = std::find_if(
            data_.blocks.cbegin(), data_.blocks.cend(),
            [expectedSecondLayoutEntityCount](
                    const dx_ifaceBlock* candidate) {
                return candidate != nullptr
                    && candidate->name == "*Paper_Space19"
                    && candidate->ent.size()
                        == expectedSecondLayoutEntityCount;
            });
        const auto blockHasContent = [this](
                const dx_ifaceBlock* candidate, double markerX,
                double markerY, const char* textValue,
                const std::array<std::uint32_t, 2>& viewports,
                bool expectCompoundInsert) {
            if (candidate == nullptr)
                return false;
            const DRW_Line* marker = nullptr;
            const DRW_Text* text = nullptr;
            const DRW_Insert* compoundInsert = nullptr;
            std::vector<std::uint32_t> foundViewportHandles;
            for (const DRW_Entity* entity : candidate->ent) {
                if (entity == nullptr)
                    return false;
                if (entity->eType == DRW::LINE) {
                    marker = dynamic_cast<const DRW_Line*>(entity);
                } else if (entity->eType == DRW::TEXT) {
                    text = dynamic_cast<const DRW_Text*>(entity);
                } else if (entity->eType == DRW::VIEWPORT) {
                    const auto* viewport =
                        dynamic_cast<const DRW_Viewport*>(entity);
                    if (viewport == nullptr)
                        return false;
                    foundViewportHandles.push_back(viewport->handle);
                } else if (entity->eType == DRW::INSERT) {
                    if (compoundInsert != nullptr)
                        return false;
                    compoundInsert =
                        dynamic_cast<const DRW_Insert*>(entity);
                    if (compoundInsert == nullptr)
                        return false;
                } else {
                    return false;
                }
            }
            return marker != nullptr && text != nullptr
                && marker->basePoint.x == markerX
                && marker->secPoint.y == markerY + 1.0
                && text->text == textValue
                && (expectCompoundInsert
                    ? compoundInsert != nullptr
                        && compoundInsert->name
                            == "LOCAL_LAYOUT_INSERT_TARGET"
                        && compoundInsert->blockRecH.ref
                            == expectedInsertTargetBlockHandle_
                        && compoundInsert->attlist.size() == 1u
                        && compoundInsert->attlist.front() != nullptr
                        && compoundInsert->attlist.front()->handle != 0u
                        && compoundInsert->attlist.front()->tag
                            == "PAPER_LAYOUT_INSERT_TAG"
                        && compoundInsert->attlist.front()->text
                            == "PAPER_LAYOUT_INSERT_VALUE"
                        && compoundInsert->seqendH.ref != 0u
                    : compoundInsert == nullptr)
                && (version_ < DRW::AC1018 && !includeLegacyViewportFrames_
                    ? foundViewportHandles.empty()
                    : foundViewportHandles.size() == 2u
                        && std::find(foundViewportHandles.cbegin(),
                                     foundViewportHandles.cend(),
                                     viewports[0])
                               != foundViewportHandles.cend()
                        && std::find(foundViewportHandles.cbegin(),
                                     foundViewportHandles.cend(),
                                     viewports[1])
                               != foundViewportHandles.cend());
        };
        const auto ordinaryBlock = std::find_if(
            data_.blocks.cbegin(), data_.blocks.cend(),
            [](const dx_ifaceBlock* candidate) {
                return candidate != nullptr
                    && candidate->name == "LOCAL_LAYOUT_INSERT_TARGET"
                    && candidate->ent.size() == 2u
                    && candidate->ent.front() != nullptr
                    && candidate->ent.front()->eType == DRW::LINE;
            });
        const auto* ordinaryMarker = ordinaryBlock == data_.blocks.cend()
            ? nullptr : dynamic_cast<const DRW_Line*>(
                (*ordinaryBlock)->ent.front());
        const auto nestedBlock = std::find_if(
            data_.blocks.cbegin(), data_.blocks.cend(),
            [](const dx_ifaceBlock* candidate) {
                return candidate != nullptr
                    && candidate->name == "LOCAL_LAYOUT_NESTED_TARGET"
                    && candidate->ent.size() == 1u
                    && candidate->ent.front() != nullptr
                    && candidate->ent.front()->eType == DRW::LINE;
            });
        const auto* nestedTargetMarker = nestedBlock == data_.blocks.cend()
            ? nullptr : dynamic_cast<const DRW_Line*>(
                (*nestedBlock)->ent.front());
        const DRW_Insert* nestedInsert = nullptr;
        if (ordinaryBlock != data_.blocks.cend()) {
            const auto entity = std::find_if(
                (*ordinaryBlock)->ent.cbegin(), (*ordinaryBlock)->ent.cend(),
                [](const DRW_Entity* candidate) {
                    return candidate != nullptr
                        && candidate->eType == DRW::INSERT;
                });
            if (entity != (*ordinaryBlock)->ent.cend())
                nestedInsert = dynamic_cast<const DRW_Insert*>(*entity);
        }
        const auto nestedTargetRecord = std::find_if(
            data_.blockRecords.cbegin(), data_.blockRecords.cend(),
            [nestedInsert](const DRW_Block_Record& candidate) {
                return nestedInsert != nullptr
                    && candidate.name == "LOCAL_LAYOUT_NESTED_TARGET"
                    && candidate.handle == nestedInsert->blockRecH.ref
                    && candidate.layoutHandle == 0;
            });
        const bool nestedCompoundContentMatches =
            nestedInsert != nullptr && nestedTargetRecord != data_.blockRecords.cend()
            && nestedInsert->name == "LOCAL_LAYOUT_NESTED_TARGET"
            && nestedInsert->attlist.size() == 1u
            && nestedInsert->attlist.front() != nullptr
            && nestedInsert->attlist.front()->handle != 0u
            && nestedInsert->attlist.front()->tag
                == "NESTED_BLOCK_INSERT_TAG"
            && nestedInsert->attlist.front()->text
                == "NESTED_BLOCK_INSERT_VALUE"
            && nestedInsert->seqendH.ref != 0u;
        bool canonicalPaperContentMatches = !nonDefaultCurrentPaperLayout_;
        if (nonDefaultCurrentPaperLayout_ && data_.mBlock != nullptr) {
            std::vector<const DRW_Entity*> paperEntities;
            for (const DRW_Entity* entity : data_.mBlock->ent) {
                if (entity != nullptr && entity->space == DRW::PaperSpace)
                    paperEntities.push_back(entity);
            }
            const auto hasExpectedPaperEntity =
                [&paperEntities](std::uint32_t handle, DRW::ETYPE type) {
                    return std::count_if(
                        paperEntities.cbegin(), paperEntities.cend(),
                        [handle, type](const DRW_Entity* entity) {
                            return entity->handle == handle
                                && entity->eType == type;
                        }) == 1;
                };
            const DRW_Line* currentMarker = nullptr;
            const DRW_Text* currentText = nullptr;
            std::vector<std::uint32_t> currentViewportHandles;
            for (const DRW_Entity* entity : paperEntities) {
                if (entity->eType == DRW::LINE) {
                    currentMarker = dynamic_cast<const DRW_Line*>(entity);
                } else if (entity->eType == DRW::TEXT) {
                    currentText = dynamic_cast<const DRW_Text*>(entity);
                } else if (entity->eType == DRW::VIEWPORT) {
                    currentViewportHandles.push_back(entity->handle);
                }
            }
            canonicalPaperContentMatches =
                paperEntities.size()
                    == expectedCanonicalPaperSpaceEntityHandles_.size()
                && expectedCanonicalPaperSpaceEntityHandles_.size()
                    == expectedPaperLayoutEntityCount
                && hasExpectedPaperEntity(
                    expectedCanonicalPaperSpaceEntityHandles_.at(0),
                    DRW::LINE)
                && hasExpectedPaperEntity(
                    expectedCanonicalPaperSpaceEntityHandles_.at(1),
                    DRW::TEXT)
                && currentMarker != nullptr
                && currentMarker->basePoint.x == 1707.0
                && currentMarker->secPoint.y == 171.0
                && currentText != nullptr
                && currentText->text == "NONDEFAULT_CURRENT_LAYOUT_TEXT"
                && (version_ < DRW::AC1018 && !includeLegacyViewportFrames_
                    ? currentViewportHandles.empty()
                    : currentViewportHandles.size() == 2u
                        && hasExpectedPaperEntity(
                            expectedCanonicalPaperSpaceViewports_[0],
                            DRW::VIEWPORT)
                        && hasExpectedPaperEntity(
                            expectedCanonicalPaperSpaceViewports_[1],
                            DRW::VIEWPORT)
                        && std::find(currentViewportHandles.cbegin(),
                                     currentViewportHandles.cend(),
                                     expectedCanonicalPaperSpaceViewports_[0])
                               != currentViewportHandles.cend()
                        && std::find(currentViewportHandles.cbegin(),
                                     currentViewportHandles.cend(),
                                     expectedCanonicalPaperSpaceViewports_[1])
                               != currentViewportHandles.cend());
        }
        const DRW_Insert* insert = nullptr;
        if (data_.mBlock != nullptr) {
            const auto entity = std::find_if(
                data_.mBlock->ent.cbegin(), data_.mBlock->ent.cend(),
                [](const DRW_Entity* candidate) {
                    return candidate != nullptr
                        && candidate->eType == DRW::INSERT;
                });
            if (entity != data_.mBlock->ent.cend())
                insert = dynamic_cast<const DRW_Insert*>(*entity);
        }
        const auto targetRecord = std::find_if(
            data_.blockRecords.cbegin(), data_.blockRecords.cend(),
            [this](const DRW_Block_Record& candidate) {
                return candidate.name == "LOCAL_LAYOUT_INSERT_TARGET"
                    && candidate.handle == expectedInsertTargetBlockHandle_
                    && candidate.layoutHandle == 0;
            });
        const bool firstLayoutContentMatches =
            block != data_.blocks.cend()
            && blockHasContent(
                *block, 707.0, 70.0,
                nonDefaultCurrentPaperLayout_
                    ? "DEFAULT_LAYOUT_TEXT" : "DPI_LAYOUT_TEXT",
                expectedLayoutViewports_, false);
        const bool secondLayoutContentMatches =
            secondBlock != data_.blocks.cend()
            && blockHasContent(*secondBlock, 1907.0, 190.0,
                               "SECOND_LAYOUT_TEXT",
                               expectedSecondLayoutViewports_,
                               includePaperSpaceCompoundInsert_);
        const bool complete = namedObjectDictionaryCallbacks_ == 1u
            && readRootLayoutEntry_ && readLayoutDictionary_
            && readFollowingRootEntry_ && readDefaultLayout_
            && readSecondLayout_ && readLayout_
            && readBlockRecordOwnershipGraph_
            && visitedBlockRecordHandles_.size()
                == expectedBlockWriteResult_.blockRecords.size()
            && readFollowingObject_ && record != data_.blockRecords.cend()
            && secondRecord != data_.blockRecords.cend()
            && firstLayoutContentMatches
            && secondLayoutContentMatches
            && canonicalPaperContentMatches
            && ordinaryBlock != data_.blocks.cend()
            && ordinaryMarker != nullptr
            && ordinaryMarker->basePoint.x == 3100.0
            && ordinaryMarker->secPoint.y == 311.0
            && nestedBlock != data_.blocks.cend()
            && nestedTargetMarker != nullptr
            && nestedTargetMarker->basePoint.x == 3000.0
            && nestedTargetMarker->secPoint.y == 301.0
            && nestedCompoundContentMatches
            && targetRecord != data_.blockRecords.cend()
            && insert != nullptr
            && insert->handle == expectedInsertHandle_
            && insert->blockRecH.ref == expectedInsertTargetBlockHandle_
            && insert->name == "LOCAL_LAYOUT_INSERT_TARGET"
            && insert->attlist.size() == 1u
            && insert->attlist.front() != nullptr
            && insert->attlist.front()->handle == expectedAttribHandle_
            && insert->attlist.front()->tag == "LAYOUT_INSERT_TAG"
            && insert->attlist.front()->text == "MODEL_SPACE_ATTRIBUTE"
            && insert->seqendH.ref == expectedSeqEndHandle_;
        if (!complete && nonDefaultCurrentPaperLayout_) {
            std::cerr << "nondefault current paper readback components: "
                      << "root=" << readRootLayoutEntry_
                      << " dictionary=" << readLayoutDictionary_
                      << " default=" << readDefaultLayout_
                      << " second=" << readSecondLayout_
                      << " named=" << readLayout_
                      << " owners=" << readBlockRecordOwnershipGraph_
                      << " first-content=" << firstLayoutContentMatches
                      << " second-content=" << secondLayoutContentMatches
                      << " canonical-content="
                      << canonicalPaperContentMatches
                      << " following=" << readFollowingObject_ << '\n';
            if (nonDefaultCurrentPaperLayout_ && !canonicalPaperContentMatches) {
                std::cerr << "canonical paper expected handles:";
                for (const std::uint32_t handle
                     : expectedCanonicalPaperSpaceEntityHandles_)
                    std::cerr << ' ' << handle;
                std::cerr << " viewports="
                          << expectedCanonicalPaperSpaceViewports_[0] << ','
                          << expectedCanonicalPaperSpaceViewports_[1]
                          << " main entities="
                          << (data_.mBlock == nullptr
                                  ? 0u : data_.mBlock->ent.size()) << '\n';
                if (data_.mBlock != nullptr) {
                    for (const DRW_Entity* entity : data_.mBlock->ent) {
                        if (entity != nullptr)
                            std::cerr << " main entity handle=" << entity->handle
                                      << " type="
                                      << static_cast<int>(entity->eType)
                                      << " space=" << entity->space << '\n';
                    }
                }
            }
        }
        return complete;
    }

    void fail() {
        wroteLayoutEntity_ = false;
        writer_->markDwgWriteFailure();
    }

private:
    bool writerBlockOwnersMatch() {
        if (writer_ == nullptr || insertTargetMarkerHandle_ == 0) {
            std::cerr << "layout owner ledger missing writer/target marker: writer="
                      << (writer_ != nullptr)
                      << " marker=" << insertTargetMarkerHandle_ << '\n';
            return false;
        }
        DRW::DwgBlockWriteResult result;
        if (!writer_->getEmittedDwgBlockWriteResult(result)
            || result.blockControlHandle != DRW::DwgBlockControlHandle) {
            std::cerr << "layout owner ledger unavailable or has wrong control handle\n";
            return false;
        }
        emittedBlockWriteResult_ = result;

        const auto findRecord = [&result](std::uint32_t blockRecordHandle)
                -> const DRW::DwgBlockWriteRecord* {
            if (std::count_if(
                    result.blockRecords.cbegin(), result.blockRecords.cend(),
                    [blockRecordHandle](
                            const DRW::DwgBlockWriteRecord& record) {
                        return record.blockRecordHandle == blockRecordHandle;
                    }) != 1u)
                return nullptr;
            const auto it = std::find_if(
                result.blockRecords.cbegin(), result.blockRecords.cend(),
                [blockRecordHandle](const DRW::DwgBlockWriteRecord& record) {
                    return record.blockRecordHandle == blockRecordHandle;
                });
            return it == result.blockRecords.cend() ? nullptr : &*it;
        };
        const auto hasEmittedBlockEntity = [&result](std::uint32_t handle) {
            return std::binary_search(result.blockEntityHandles.cbegin(),
                                      result.blockEntityHandles.cend(), handle);
        };
        const auto exactOwner = [&](std::uint32_t blockRecordHandle,
                                    std::vector<std::uint32_t> expected,
                                    const std::vector<std::uint32_t>&
                                        expectedInserts) {
            const DRW::DwgBlockWriteRecord* record =
                findRecord(blockRecordHandle);
            if (record == nullptr) {
                std::cerr << "layout owner ledger missing block record "
                          << blockRecordHandle << '\n';
                return false;
            }
            if (version_ <= DRW::AC1015)
                std::sort(expected.begin(), expected.end());
            if (record->entityHandles != expected
                || record->insertHandles != expectedInserts
                || record->blockHandle == 0 || record->endBlockHandle == 0
                || !hasEmittedBlockEntity(record->blockHandle)
                || !hasEmittedBlockEntity(record->endBlockHandle)) {
                std::cerr << "layout owner ledger mismatch for block record "
                          << blockRecordHandle << ": actual=";
                for (const std::uint32_t handle : record->entityHandles)
                    std::cerr << ' ' << handle;
                std::cerr << " expected=";
                for (const std::uint32_t handle : expected)
                    std::cerr << ' ' << handle;
                std::cerr << " inserts=";
                for (const std::uint32_t handle : record->insertHandles)
                    std::cerr << ' ' << handle;
                std::cerr << " expected-inserts=";
                for (const std::uint32_t handle : expectedInserts)
                    std::cerr << ' ' << handle;
                std::cerr << " block=" << record->blockHandle
                          << " end=" << record->endBlockHandle << '\n';
                return false;
            }
            return true;
        };

        std::vector<std::uint32_t> targetInsertHandles;
        if (includePaperSpaceCompoundInsert_) {
            if (paperSpaceInsertHandle_ == 0u
                || paperSpaceAttribHandle_ == 0u
                || paperSpaceSeqEndHandle_ == 0u)
                return false;
            targetInsertHandles.push_back(paperSpaceInsertHandle_);
        }
        targetInsertHandles.push_back(insertHandle_);
        return exactOwner(nestedTargetBlockRecordHandle_,
                          {nestedTargetMarkerHandle_}, {nestedInsertHandle_})
            && exactOwner(insertTargetBlockRecordHandle_,
                          {insertTargetMarkerHandle_, nestedInsertHandle_,
                           nestedAttribHandle_, nestedSeqEndHandle_},
                          targetInsertHandles)
            && exactOwner(secondPaperSpaceBlockRecordHandle_,
                          secondLayoutEntityHandles_, {})
            && exactOwner(paperSpaceBlockRecordHandle_, layoutEntityHandles_,
                          {})
            && exactOwner(DRW::DwgPaperSpaceBlockRecordHandle,
                          canonicalPaperSpaceEntityHandles_, {})
            && exactOwner(DRW::DwgModelSpaceBlockRecordHandle,
                          {insertHandle_, attribHandle_, seqEndHandle_}, {});
    }

    bool writeCanonicalPaperLayoutContent() {
        DRW_Line marker;
        marker.basePoint = DRW_Coord(1707.0, 170.0, 0.0);
        marker.secPoint = DRW_Coord(1708.0, 171.0, 0.0);
        marker.space = DRW::PaperSpace;
        if (!writer_->writeLine(&marker) || marker.handle == 0)
            return false;
        canonicalPaperSpaceEntityHandles_.push_back(marker.handle);

        DRW_Text text;
        text.basePoint = DRW_Coord(1709.0, 172.0, 0.0);
        text.height = 2.5;
        text.text = "NONDEFAULT_CURRENT_LAYOUT_TEXT";
        text.space = DRW::PaperSpace;
        if (!writer_->writeText(&text) || text.handle == 0)
            return false;
        canonicalPaperSpaceEntityHandles_.push_back(text.handle);

        if (version_ >= DRW::AC1018 || includeLegacyViewportFrames_) {
            for (int index = 0; index < 2; ++index) {
                DRW_Viewport viewport;
                viewport.basePoint = DRW_Coord(
                    1717.0 + index, 180.0, 0.0);
                viewport.space = DRW::PaperSpace;
                if (!writer_->writeViewport(&viewport)
                    || viewport.handle == 0)
                    return false;
                canonicalPaperSpaceEntityHandles_.push_back(
                    viewport.handle);
                canonicalPaperSpaceViewports_[
                    static_cast<std::size_t>(index)] = viewport.handle;
            }
        }
        return true;
    }

    bool writePaperLayoutContent(
            std::uint32_t blockRecordHandle, double markerX, double markerY,
            const char* textValue,
            std::array<std::uint32_t, 2>& viewportHandles,
            std::vector<std::uint32_t>& entityHandles,
            bool includeCompoundInsert = false) {
        if (!writer_->beginBlockContent(blockRecordHandle))
            return false;
        DRW_Line marker;
        marker.basePoint = DRW_Coord(markerX, markerY, 0.0);
        marker.secPoint = DRW_Coord(markerX + 1.0, markerY + 1.0, 0.0);
        const bool wroteLine = writer_->writeLine(&marker);
        if (wroteLine && marker.handle != 0)
            entityHandles.push_back(marker.handle);

        DRW_Text text;
        text.basePoint = DRW_Coord(markerX + 2.0, markerY + 2.0, 0.0);
        text.height = 2.5;
        text.text = textValue;
        const bool wroteText = writer_->writeText(&text);
        if (wroteText && text.handle != 0)
            entityHandles.push_back(text.handle);

        bool wroteViewports = true;
        if (version_ >= DRW::AC1018 || includeLegacyViewportFrames_) {
            for (int index = 0; index < 2; ++index) {
                DRW_Viewport viewport;
                viewport.basePoint = DRW_Coord(
                    markerX + 10.0 + index, markerY + 10.0, 0.0);
                viewport.space = DRW::PaperSpace;
                const bool wroteViewport =
                    writer_->writeViewport(&viewport);
                wroteViewports = wroteViewport && viewport.handle != 0
                    && wroteViewports;
                if (wroteViewport && viewport.handle != 0)
                    entityHandles.push_back(viewport.handle);
                viewportHandles[static_cast<std::size_t>(index)] =
                    viewport.handle;
                if (includeLegacyViewportFrames_) {
                    DRW::DwgObjectFrameReceipt frame;
                    const bool captured = wroteViewport
                        && writer_->getLastDwgObjectFrame(frame)
                        && frame.valid && frame.version == version_
                        && frame.classNumber == 34
                        && frame.objectHandle == viewport.handle
                        && frame.dataBitSize != 0;
                    const std::size_t ownerMatches = captured
                        ? static_cast<std::size_t>(std::count_if(
                            frame.occurrences.cbegin(),
                            frame.occurrences.cend(),
                            [blockRecordHandle](
                                    const DRW::DwgObjectHandleOccurrence& occurrence) {
                                return occurrence.token.code == 4
                                    && occurrence.token.reference
                                        == blockRecordHandle;
                            }))
                        : 0u;
                    if (ownerMatches != 1u) {
                        std::cerr << "AC1015 VIEWPORT writer frame mismatch: handle="
                                  << viewport.handle << " type="
                                  << frame.classNumber << " owner="
                                  << blockRecordHandle << " matches="
                                  << ownerMatches << '\n';
                        return false;
                    }
                    ++viewportFrameCount_;
                }
            }
        }
        bool wroteCompoundInsert = true;
        if (includeCompoundInsert) {
            DRW_Insert insert;
            insert.name = "LOCAL_LAYOUT_INSERT_TARGET";
            insert.basePoint = DRW_Coord(markerX + 20.0, markerY + 20.0, 0.0);
            insert.blockRecH.ref = insertTargetBlockRecordHandle_;
            insert.parentHandle = DRW::NoHandle;
            insert.space = DRW::PaperSpace;
            insert.seqendH.code = 1u;
            insert.seqendH.size = 1u;
            auto attribute = std::make_shared<DRW_Attrib>();
            attribute->tag = "PAPER_LAYOUT_INSERT_TAG";
            attribute->text = "PAPER_LAYOUT_INSERT_VALUE";
            attribute->basePoint = DRW_Coord(markerX + 21.0,
                                              markerY + 21.0, 0.0);
            attribute->height = 2.5;
            attribute->parentHandle = DRW::NoHandle;
            attribute->space = DRW::PaperSpace;
            insert.attlist.push_back(attribute);
            wroteCompoundInsert = writer_->writeInsert(&insert)
                && insert.handle != 0u && attribute->handle != 0u
                && insert.seqendH.ref != 0u;
            if (wroteCompoundInsert) {
                paperSpaceInsertHandle_ = insert.handle;
                paperSpaceAttribHandle_ = attribute->handle;
                paperSpaceSeqEndHandle_ = insert.seqendH.ref;
                entityHandles.push_back(insert.handle);
                entityHandles.push_back(attribute->handle);
                entityHandles.push_back(insert.seqendH.ref);
            }
        }
        const bool ended = writer_->endBlockContent();
        return wroteLine && wroteText && wroteViewports
            && wroteCompoundInsert && ended;
    }

    void setLayoutViewportReferences(
            DRW_Layout& layout,
            const std::array<std::uint32_t, 2>& viewportHandles) const {
        if (version_ >= DRW::AC1018) {
            layout.lastActiveViewportHandle.ref = viewportHandles[0];
            layout.viewportCount = 2;
            layout.viewportHandles.assign(viewportHandles.cbegin(),
                                           viewportHandles.cend());
        }
    }

    bool viewportReferencesMatch(
            const DRW_Layout& layout,
            const std::array<std::uint32_t, 2>& expected) const {
        if (version_ < DRW::AC1018)
            return layout.viewportCount == 0
                && layout.viewportHandles.empty();
        return layout.viewportCount == 2
            && layout.viewportHandles.size() == 2u
            && layout.viewportHandles[0] == expected[0]
            && layout.viewportHandles[1] == expected[1];
    }

    static constexpr std::uint32_t kLayoutDictionaryHandle = 0xA610u;
    static constexpr std::uint32_t kDefaultLayoutHandle = 0xA680u;
    static constexpr std::uint32_t kSecondLayoutHandle = 0xA690u;
    static constexpr std::uint32_t kLayoutHandle = 0xA700u;
    static constexpr std::uint32_t kFollowingObjectHandle = 0xA720u;

    dwgRW* writer_;
    std::int32_t shadePlotResLevel_;
    std::int32_t shadePlotCustomDPI_;
    std::uint32_t paperSpaceBlockRecordHandle_ {0};
    std::uint32_t secondPaperSpaceBlockRecordHandle_ {0};
    std::uint32_t insertTargetBlockRecordHandle_ {0};
    std::uint32_t insertTargetMarkerHandle_ {0};
    std::uint32_t nestedTargetBlockRecordHandle_ {0};
    std::uint32_t nestedTargetMarkerHandle_ {0};
    std::uint32_t nestedInsertHandle_ {0};
    std::uint32_t nestedAttribHandle_ {0};
    std::uint32_t nestedSeqEndHandle_ {0};
    std::array<std::uint32_t, 2> layoutViewports_ {{0u, 0u}};
    std::array<std::uint32_t, 2> secondLayoutViewports_ {{0u, 0u}};
    std::vector<std::uint32_t> layoutEntityHandles_;
    std::vector<std::uint32_t> secondLayoutEntityHandles_;
    std::array<std::uint32_t, 2> expectedLayoutViewports_ {{0u, 0u}};
    std::array<std::uint32_t, 2> expectedSecondLayoutViewports_ {{0u, 0u}};
    std::array<std::uint32_t, 2> canonicalPaperSpaceViewports_ {{0u, 0u}};
    std::array<std::uint32_t, 2>
        expectedCanonicalPaperSpaceViewports_ {{0u, 0u}};
    std::vector<std::uint32_t>
        expectedCanonicalPaperSpaceEntityHandles_;
    std::vector<std::uint32_t> canonicalPaperSpaceEntityHandles_;
    std::uint32_t insertHandle_ {0};
    std::uint32_t attribHandle_ {0};
    std::uint32_t seqEndHandle_ {0};
    std::uint32_t expectedInsertHandle_ {0};
    std::uint32_t expectedAttribHandle_ {0};
    std::uint32_t expectedSeqEndHandle_ {0};
    std::uint32_t expectedInsertTargetBlockHandle_ {0};
    DRW::DwgBlockWriteResult expectedBlockWriteResult_;
    DRW::DwgBlockWriteResult emittedBlockWriteResult_;
    std::unordered_set<std::uint32_t> visitedBlockRecordHandles_;
    bool registeredLayoutDictionary_ {false};
    bool registeredFollowingObject_ {false};
    bool wroteLayoutDictionary_ {false};
    bool wroteLayoutEntity_ {false};
    bool wroteSecondLayoutEntity_ {false};
    bool wroteInsert_ {false};
    bool mismatchLayoutOwner_ {false};
    bool wroteDefaultLayout_ {false};
    bool wroteSecondLayout_ {false};
    bool wroteLayout_ {false};
    bool wroteFollowingObject_ {false};
    bool writerBlockOwnerGraphValid_ {false};
    bool readBlockRecordOwnershipGraph_ {true};
    std::size_t namedObjectDictionaryCallbacks_ {0};
    bool readRootLayoutEntry_ {false};
    bool readFollowingRootEntry_ {false};
    bool readLayoutDictionary_ {false};
    bool readDefaultLayout_ {false};
    bool readSecondLayout_ {false};
    bool readLayout_ {false};
    bool readFollowingObject_ {false};
    DRW::Version version_ {DRW::AC1024};
    bool nonDefaultCurrentPaperLayout_ {false};
    LayoutDictionaryFault dictionaryFault_ {LayoutDictionaryFault::None};
    bool includeLegacyViewportFrames_ {false};
    bool includePaperSpaceCompoundInsert_ {false};
    std::uint32_t paperSpaceInsertHandle_ {0};
    std::uint32_t paperSpaceAttribHandle_ {0};
    std::uint32_t paperSpaceSeqEndHandle_ {0};
    std::size_t viewportFrameCount_ {0};
    dx_data data_;
};

bool runLayoutPlotDpiReadControls(
        const std::filesystem::path& directory) {
    const std::uint64_t nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const struct Case {
        DRW::Version version;
        std::int32_t shadePlotResLevel;
        std::int32_t shadePlotCustomDPI;
        bool nonDefaultCurrentPaperLayout;
        bool includePaperSpaceCompoundInsert;
        const char* label;
    } cases[] = {
        {DRW::AC1015, 0, 0, false, true, "R2000-layout-owner"},
        {DRW::AC1018, 2, 0, false, true, "R2004-layout-compound-owner"},
        {DRW::AC1021, 2, 0, false, true, "R2007-layout-compound-owner"},
        {DRW::AC1024, 2, 0, false, true,
         "inactive-paper-layout-compound-insert"},
        {DRW::AC1027, 2, 0, false, true, "R2013-layout-compound-owner"},
        {DRW::AC1032, 2, 0, false, true, "R2018-layout-compound-owner"},
        {DRW::AC1024, 5, 300, false, false, "active-custom"},
        {DRW::AC1024, 5, 300, true, false,
         "nondefault-current-paper"},
    };

    bool passed = true;
    for (const Case& test : cases) {
        const std::filesystem::path path = directory
            / (std::string("libdxfrw-layout-plot-dpi-") + test.label + "-"
               + std::to_string(nonce) + ".dwg");
        dwgRW writer(path.string().c_str());
        LayoutPlotDpiProbe source(&writer, test.shadePlotResLevel,
                                  test.shadePlotCustomDPI, 0, false,
                                  test.version,
                                  test.nonDefaultCurrentPaperLayout, 0, {},
                                  {}, 0, 0, 0, 0, {}, {}, {},
                                  LayoutDictionaryFault::None, false,
                                  test.includePaperSpaceCompoundInsert);
        const bool wrote = writer.write(&source, test.version, true)
            && source.writeComplete();
        if (!wrote) {
            const DRW_OperationDiagnostic diagnostic =
                writer.getLastDiagnostic();
            std::cerr << "layout owner-ledger write diagnostic: "
                      << diagnostic.code << ": " << diagnostic.message
                      << " error=" << static_cast<int>(writer.getError())
                      << '\n';
        }

        dwgRW reader(path.string().c_str());
        LayoutPlotDpiProbe sink(nullptr, test.shadePlotResLevel,
                                test.shadePlotCustomDPI,
                                source.paperSpaceBlockRecordHandle(), false,
                                test.version,
                                test.nonDefaultCurrentPaperLayout,
                                source.secondPaperSpaceBlockRecordHandle(),
                                source.layoutViewports(),
                                source.secondLayoutViewports(),
                                source.insertHandle(), source.attribHandle(),
                                source.seqEndHandle(),
                                source.insertTargetBlockRecordHandle(),
                                source.emittedBlockWriteResult(),
                                source.canonicalPaperSpaceViewports(),
                                source.canonicalPaperSpaceEntityHandles(),
                                LayoutDictionaryFault::None, false,
                                test.includePaperSpaceCompoundInsert);
        const bool read = wrote && reader.read(&sink, false)
            && sink.readComplete();
        if (!read)
            std::cerr << "AC1024 LAYOUT plot-DPI " << test.label
                      << " failed: write=" << wrote
                      << " reader-error=" << reader.getError()
                      << '\n';
        passed = read && passed;
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }

    const std::filesystem::path legacyViewportPath = directory
        / (std::string("libdxfrw-layout-legacy-viewport-frame-")
           + std::to_string(nonce) + ".dwg");
    {
        dwgRW writer(legacyViewportPath.string().c_str());
        LayoutPlotDpiProbe source(
            &writer, 0, 0, 0, false, DRW::AC1015, true, 0, {}, {},
            0, 0, 0, 0, {}, {}, {}, LayoutDictionaryFault::None, true);
        const bool wrote = writer.write(&source, DRW::AC1015, true)
            && source.writeComplete()
            && source.capturedViewportFrameCount() == 4u;
        if (!wrote) {
            const DRW_OperationDiagnostic diagnostic =
                writer.getLastDiagnostic();
            std::cerr << "AC1015 VIEWPORT writer-frame control failed: "
                      << diagnostic.code << ": " << diagnostic.message
                      << " error=" << static_cast<int>(writer.getError())
                      << " frames=" << source.capturedViewportFrameCount()
                      << '\n';
        }
        dwgRW reader(legacyViewportPath.string().c_str());
        LayoutPlotDpiProbe sink(
            nullptr, 0, 0, source.paperSpaceBlockRecordHandle(), false,
            DRW::AC1015, true, source.secondPaperSpaceBlockRecordHandle(),
            source.layoutViewports(), source.secondLayoutViewports(),
            source.insertHandle(), source.attribHandle(),
            source.seqEndHandle(), source.insertTargetBlockRecordHandle(),
            source.emittedBlockWriteResult(),
            source.canonicalPaperSpaceViewports(),
            source.canonicalPaperSpaceEntityHandles(),
            LayoutDictionaryFault::None, true);
        const bool read = wrote && reader.read(&sink, false)
            && sink.readComplete();
        if (!read) {
            const DRW_OperationDiagnostic diagnostic =
                reader.getLastDiagnostic();
            std::cerr << "AC1015 VIEWPORT graph readback failed: "
                      << diagnostic.code << ": " << diagnostic.message
                      << " error=" << reader.getError()
                      << " object-parse-failures="
                      << reader.getObjectParseFailures() << '\n';
        }
        passed = read && passed;
    }
    std::error_code ignored;
    std::filesystem::remove(legacyViewportPath, ignored);
    return passed;
}

bool runLayoutAssociationAtomicRefusal(
        const std::filesystem::path& directory) {
    const std::uint64_t nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    struct Case {
        LayoutDictionaryFault fault;
        const char* label;
    };
    const Case cases[] = {
        {LayoutDictionaryFault::NonreciprocalAssociation, "nonreciprocal"},
        {LayoutDictionaryFault::DuplicateName, "duplicate-name"},
        {LayoutDictionaryFault::DuplicateTarget, "duplicate-target"},
        {LayoutDictionaryFault::MissingEntry, "missing-entry"},
    };

    bool allPassed = true;
    for (const Case& test : cases) {
        const std::filesystem::path output = directory
            / (std::string("libdxfrw-layout-association-atomic-")
               + test.label + "-" + std::to_string(nonce) + ".dwg");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            }
        } cleanup{output};

        const std::string sentinel =
            std::string("preserve malformed layout graph: ")
            + test.label + "\n";
        {
            std::ofstream previous(output, std::ios::binary | std::ios::trunc);
            previous << sentinel;
            if (!previous)
                return false;
        }
        const auto readOutput = [&output]() {
            std::ifstream input(output, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>{input},
                               std::istreambuf_iterator<char>{});
        };

        dwgRW writer(output.string().c_str());
        LayoutPlotDpiProbe malformed(&writer, 2, 0, test.fault);
        const bool refused = !writer.write(&malformed, DRW::AC1024, true);
        const bool preserved = readOutput() == sentinel;

        LayoutPlotDpiProbe corrected(&writer, 2, 0);
        const bool retried = writer.write(&corrected, DRW::AC1024, true)
            && corrected.writeComplete();
        dwgRW reader(output.string().c_str());
        LayoutPlotDpiProbe sink(nullptr, 2, 0,
                                corrected.paperSpaceBlockRecordHandle(), false,
                                DRW::AC1024, false,
                                corrected.secondPaperSpaceBlockRecordHandle(),
                                corrected.layoutViewports(),
                                corrected.secondLayoutViewports(),
                                corrected.insertHandle(),
                                corrected.attribHandle(),
                                corrected.seqEndHandle(),
                                corrected.insertTargetBlockRecordHandle(),
                                corrected.emittedBlockWriteResult());
        const bool readable = retried && reader.read(&sink, false)
            && sink.readComplete();
        const bool passed = refused && preserved && readable;
        if (!passed)
            std::cerr << "malformed layout graph transaction failed for "
                      << test.label << ": refused=" << refused
                      << " preserved=" << preserved
                      << " retried=" << retried
                      << " readable=" << readable << '\n';
        allPassed = passed && allPassed;
    }
    return allPassed;
}

bool runHeaderDateTimePublicationTest(
        const std::filesystem::path& directory) {
    const std::uint64_t nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const std::filesystem::path output = directory
        / ("libdxfrw-header-date-time-" + std::to_string(nonce) + ".dwg");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{output};

    const std::string sentinel = "preserve invalid HEADER date destination\n";
    {
        std::ofstream previous(output, std::ios::binary | std::ios::trunc);
        previous << sentinel;
        if (!previous)
            return false;
    }

    dwgRW writer(output.string().c_str());
    LocalDwgDateTimeInterface source(std::numeric_limits<double>::max());
    const bool rejected = !writer.write(&source, DRW::AC1027, true);
    const DRW_OperationDiagnostic refusalDiagnostic =
        writer.getLastDiagnostic();
    const auto readOutput = [&output]() {
        std::ifstream input(output, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>{input},
                           std::istreambuf_iterator<char>{});
    };
    const bool preserved = readOutput() == sentinel;

    source.setDateTime(2451545.5);
    const bool retry = writer.write(&source, DRW::AC1027, true);
    const std::string bytes = readOutput();
    const bool validDwg = retry && bytes.size() > 6u
        && bytes.compare(0u, 6u, "AC1027") == 0;
    const bool stageDiagnostic =
        refusalDiagnostic.phase == DRW::OperationPhase::Emit
        && refusalDiagnostic.cause == DRW::OperationCause::WriteFailure
        && refusalDiagnostic.code == "dwg-header";
    if (!rejected || !preserved || !validDwg || !stageDiagnostic) {
        const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
        std::cerr << "HEADER date/time refusal/publication failed: rejected="
                  << rejected << " preserved=" << preserved
                  << " retry=" << retry << " validDwg=" << validDwg
                  << " stageDiagnostic=" << stageDiagnostic
                  << " error=" << static_cast<int>(writer.getError())
                  << " diagnostic=" << diagnostic.code
                  << " message=" << diagnostic.message << '\n';
    }
    return rejected && preserved && validDwg && stageDiagnostic;
}

bool runHeaderCmColorMetadataRoundTrip(
        const std::filesystem::path& directory) {
    const std::uint64_t nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const std::filesystem::path output = directory
        / ("libdxfrw-header-cmc-" + std::to_string(nonce) + ".dwg");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{output};

    bool refusalControls = true;
    for (int invalidMode = 1; invalidMode <= 2; ++invalidMode) {
        const std::filesystem::path refusalOutput = directory
            / ("libdxfrw-header-cmc-refusal-" + std::to_string(nonce)
               + "-" + std::to_string(invalidMode) + ".dwg");
        struct RefusalCleanup {
            std::filesystem::path path;
            ~RefusalCleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } refusalCleanup{refusalOutput};
        const std::string sentinel =
            "preserve invalid HEADER CMC destination\n";
        {
            std::ofstream previous(refusalOutput,
                                   std::ios::binary | std::ios::trunc);
            previous << sentinel;
            if (!previous)
                return false;
        }
        const auto readRefusalOutput = [&refusalOutput]() {
            std::ifstream input(refusalOutput, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>{input},
                               std::istreambuf_iterator<char>{});
        };
        dwgRW refusalWriter(refusalOutput.string().c_str());
        LocalDwgHeaderCmColorInterface invalidSource(true, invalidMode);
        const bool refused = !refusalWriter.write(
            &invalidSource, DRW::AC1024, true);
        const bool preserved = readRefusalOutput() == sentinel;
        LocalDwgHeaderCmColorInterface correctedSource(true);
        const bool retry = refusalWriter.write(
            &correctedSource, DRW::AC1024, true);
        const std::string retriedBytes = readRefusalOutput();
        const bool validRetry = retry && retriedBytes.size() > 6u
            && retriedBytes.compare(0u, 6u, "AC1024") == 0;
        const bool passed = refused && preserved && validRetry;
        if (!passed)
            std::cerr << "HEADER CMC refusal/retry mode " << invalidMode
                      << " failed: refused=" << refused
                      << " destinationPreserved=" << preserved
                      << " validRetry=" << validRetry << '\n';
        refusalControls = passed && refusalControls;
    }

    dwgRW writer(output.string().c_str());
    LocalDwgHeaderCmColorInterface source(true);
    const bool written = writer.write(&source, DRW::AC1024, true);
    dwgRW reader(output.string().c_str());
    LocalDwgHeaderCmColorInterface sink(false);
    const bool read = written && reader.read(&sink, false);
    if (!written || !read) {
        const DRW_OperationDiagnostic diagnostic = !written
            ? writer.getLastDiagnostic() : reader.getLastDiagnostic();
        std::cerr << "HEADER CMC metadata round trip failed: write="
                  << written << " read=" << read
                  << " error=" << static_cast<int>(
                      !written ? writer.getError() : reader.getError())
                  << " diagnostic=" << diagnostic.code
                  << " message=" << diagnostic.message << '\n';
        return false;
    }

    struct ExpectedColor {
        const char* key;
        std::int32_t scalar;
        std::uint8_t method;
        std::int32_t rgb24;
        const char* colorName;
        const char* bookName;
    };
    constexpr std::array<ExpectedColor, 6> expected{{
        {"CECOLOR", 256, 0xC2u, 0x123456, "accent", "sample-book"},
        {"DIMCLRD", 0, 0xC1u, -1, "", ""},
        {"DIMCLRE", 42, 0xC3u, -1, "", ""},
        {"DIMCLRT", 256, 0xC2u, 0x654321, "", ""},
        {"DIMTFILLCLR", 256, 0xC0u, -1, "by-layer", ""},
        {"INTERFERECOLOR", 9, 0xC3u, -1, "", ""},
    }};
    const auto matches = [&expected](const DRW_Header& header) {
        for (const ExpectedColor& item : expected) {
            const auto found = header.vars.find(item.key);
            if (found == header.vars.end() || found->second == nullptr
                || found->second->type() != DRW_Variant::INTEGER
                || found->second->i_val() != item.scalar)
                return false;
            const DRW_DwgCmColor* color =
                found->second->dwgCmColorValue();
            if (color == nullptr || color->method != item.method
                || color->flags != static_cast<std::uint8_t>(
                    (item.colorName[0] == '\0' ? 0u : 1u)
                    | (item.bookName[0] == '\0' ? 0u : 2u))
                || color->index != 0 || color->rgb24 != item.rgb24
                || color->hasRgbColor != (item.rgb24 >= 0)
                || color->colorName != item.colorName
                || color->bookName != item.bookName
                || color->sourceVersion != DRW::AC1024)
                return false;
        }
        return true;
    };

    const DRW_Header& parsed = sink.capturedHeader();
    DRW_Header copied(parsed);
    DRW_Header assigned;
    assigned = parsed;
    const bool metadataPreserved = matches(parsed) && matches(copied)
        && matches(assigned);
    if (!metadataPreserved)
        std::cerr << "HEADER CMC metadata or DRW_Header copy semantics were lost\n";
    return metadataPreserved && refusalControls;
}

bool expect(bool value, const char* label, int& failures) {
    if (value)
        return true;
    ++failures;
    std::cerr << "FAIL: " << label << '\n';
    return false;
}
}
