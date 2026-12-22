#line 15595 "tests/dwg_reader_matrix_tests.cpp"
namespace {
void testAc1032AssociativeNetworkCandidateGenerated(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 0x300u;
    constexpr std::uint32_t sourceHandle = 0xA500u;
    constexpr std::uint32_t parentHandle = 0xA009u;
    constexpr std::uint32_t softActionHandle = 0xA011u;
    constexpr std::uint32_t ownedActionHandle = 0xA012u;
    constexpr std::int32_t baseActionIndex = 4;
    constexpr std::int32_t networkActionIndex = 3;

    dwgBufferW object;
    dwgBufferW handles;
    dwgBufferW strings;
    object.putObjType(DRW::AC1032, classNumber);
    object.putHandle(reference(DRW::DwgNullReference, sourceHandle));
    object.putBitShort(0); // no EED
    object.putBitLong(0); // no persistent reactors
    object.putBit(1u); // no extension dictionary
    object.putBit(0u); // no DataStorage payload
    object.putBitShort(2); // AcDbAssocAction class version
    object.putBitLong(0); // geometry status
    object.putBitLong(baseActionIndex);
    object.putBitLong(0); // maximum dependency index
    object.putBitLong(0); // no action dependencies
    object.putBitShort(0); // owned-parameter version
    object.putBitLong(0); // no owned parameters
    object.putBitShort(0); // value-parameter version
    object.putBitLong(0); // no value parameters
    object.putBitShort(0); // network version candidate
    object.putBitLong(networkActionIndex);
    object.putBitLong(2); // two action references
    object.putBit(0u); // soft action reference
    object.putBit(1u); // owned action reference
    object.putBitLong(0); // no additional owned-action list

    Frame frame;
    const bool stringStreamBuilt = appendStringStream(object, strings);
    object.alignToByte();
    frame.objectEndBit = object.bitCount();
    t.expect(stringStreamBuilt,
             "generated AC1032 associative network string stream is valid");
    if (!stringStreamBuilt)
        return;
    // The reader consumes common owner first, followed by action and network
    // references from the separate object handle stream.
    handles.putHandle(reference(DRW::DwgSoftPointer, parentHandle));
    handles.putHandle(reference(DRW::DwgSoftPointer, 0u));
    handles.putHandle(reference(DRW::DwgHardOwnership, 0u));
    handles.putHandle(reference(DRW::DwgSoftPointer, softActionHandle));
    handles.putHandle(reference(DRW::DwgHardOwnership, ownedActionHandle));
    object.putBytes(handles.data().data(), handles.data().size());
    const bool frameBuilt = object.isGood() && handles.isGood()
        && object.bitCount() >= frame.objectEndBit
        && handles.bitCount() <= std::numeric_limits<std::uint32_t>::max();
    if (frameBuilt) {
        frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
        frame.payload = object.data();
    }
    std::vector<std::uint8_t> bytes;
    const bool wrapped = frameBuilt && wrapFrame(frame, bytes);
    t.expect(wrapped,
             "AC1032 class-version-2 network frame is generated in memory");
    if (!wrapped)
        return;

    Frame shortened = frame;
    ++shortened.handleBits;
    std::vector<std::uint8_t> malformedBytes;
    const bool malformedBuilt = wrapFrame(shortened, malformedBytes);
    t.expect(malformedBuilt,
             "AC1032 network handle-boundary truncation control is generated");
    if (!malformedBuilt)
        return;

    Ac1032AssociativeNetworkDispatchReader reader(bytes, classNumber);
    PersistentManagerDispatchSink sink;
    const bool malformedRead = reader.readObjects(
        malformedBytes, {{sourceHandle, 0u, 0u}}, sink);
    // A bounded object failure is recorded locally; the OBJECTS section can
    // still be read. The malformed object must not publish a typed callback.
    const bool malformedRefused = malformedRead
        && reader.objectFailures() != 0u && sink.typed.empty();
    t.expect(malformedRefused,
             "AC1032 network handle-boundary truncation is withheld");
    if (!malformedRefused)
        std::cerr << "AC1032 malformed-boundary read=" << malformedRead
                  << " failures=" << reader.objectFailures()
                  << " typed=" << sink.typed.size() << '\n';
    sink.typed.clear();
    sink.raw.clear();
    sink.publications.clear();
    const bool read = reader.readObjects(bytes, {{sourceHandle, 0u, 0u}}, sink);
    const auto hasCompletePrefix = [](const DRW_AssociativeObject& object,
                                      DRW_AssociativePrefixStatus::Kind kind) {
        return std::count_if(object.m_prefixStatuses.begin(),
                             object.m_prefixStatuses.end(),
            [kind](const DRW_AssociativePrefixStatus& status) {
                return status.m_kind == kind
                    && status.m_status
                        == DRW_AssociativePrefixStatus::ParseStatus::Complete
                    && status.m_classVersion == 2u;
            }) == 1;
    };
    const bool parsed = read && reader.objectFailures() == 0u
        && sink.typed.size() == 1u
        && sink.typed.front().m_recordName == "ACDBASSOCNETWORK"
        && sink.typed.front().handle == sourceHandle
        && sink.typed.front().parentHandle == parentHandle
        && sink.typed.front().m_classVersion == 2u
        && sink.typed.front().m_actionIndex == baseActionIndex
        && sink.typed.front().m_networkVersion == 0
        && sink.typed.front().m_networkActionIndex == networkActionIndex
        && !sink.typed.front().m_networkFieldsParsed
        && sink.typed.front().m_actions.size() == 2u
        && !sink.typed.front().m_actions[0].m_isOwned
        && sink.typed.front().m_actions[0].m_handle == softActionHandle
        && sink.typed.front().m_actions[1].m_isOwned
        && sink.typed.front().m_actions[1].m_handle == ownedActionHandle
        && hasCompletePrefix(sink.typed.front(),
            DRW_AssociativePrefixStatus::Kind::AcDbAssocAction)
        && hasCompletePrefix(sink.typed.front(),
            DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork);
    t.expect(parsed,
             "AC1032 preserves distinct action-index candidates without qualifying network output");
    t.expect(malformedRefused && parsed,
             "AC1032 candidate parser recovers on same-reader corrected-frame retry");
    if (!parsed)
        std::cerr << "AC1032 generated network read=" << read
                  << " failures=" << reader.objectFailures()
                  << " typed=" << sink.typed.size() << '\n';
}

void testAc1024AssociativeNetworkActionHandleRolesGenerated(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 603u;
    constexpr std::uint32_t sourceHandle = 0xA330u;
    constexpr std::uint32_t parentHandle = 0xA009u;
    constexpr std::uint32_t owningNetworkHandle = 0xA010u;
    constexpr std::uint32_t softActionHandle = 0xA011u;
    constexpr std::uint32_t ownedActionHandle = 0xA012u;
    const auto buildFrame = [&](std::uint8_t softActionRole,
                                std::uint8_t ownedActionRole,
                                std::vector<std::uint8_t>& bytes) {
        dwgBufferW object;
        dwgBufferW strings;
        object.putObjType(DRW::AC1024, classNumber);
        object.putHandle(reference(DRW::DwgNullReference, sourceHandle));
        object.putBitShort(0); // no EED
        object.putBitLong(0); // no persistent reactors
        object.putBit(1u); // no extension dictionary
        object.putBitShort(1); // AcDbAssocAction class version
        object.putBitLong(0); // geometry status
        object.putBitLong(4); // base action index
        object.putBitLong(0); // maximum dependency index
        object.putBitLong(0); // no action dependencies
        object.putBitShort(0); // AcDbAssocNetwork version
        object.putBitLong(3); // network action index
        object.putBitLong(2); // two actions
        object.putBit(0u); // soft action reference
        object.putBit(1u); // owned action reference
        object.putBitLong(0); // no separate owned-action list

        Frame frame;
        if (!appendStringStream(object, strings))
            return false;
        frame.objectEndBit = object.bitCount();
        object.putHandle(reference(DRW::DwgSoftPointer, parentHandle));
        object.putHandle(reference(DRW::DwgSoftPointer,
                                   owningNetworkHandle));
        object.putHandle(reference(DRW::DwgHardOwnership, 0u));
        object.putHandle(reference(softActionRole, softActionHandle));
        object.putHandle(reference(ownedActionRole, ownedActionHandle));
        object.alignToByte();
        if (!object.isGood()
            || object.bitCount() < frame.objectEndBit
            || object.bitCount() - frame.objectEndBit
                   > std::numeric_limits<std::uint32_t>::max())
            return false;
        frame.handleBits = static_cast<std::uint32_t>(
            object.bitCount() - frame.objectEndBit);
        frame.payload = object.data();
        return wrapFrame(frame, bytes);
    };

    std::vector<std::uint8_t> validBytes;
    std::vector<std::uint8_t> wrongSoftRoleBytes;
    std::vector<std::uint8_t> wrongOwnedRoleBytes;
    const bool framesBuilt = buildFrame(DRW::DwgSoftPointer,
                                        DRW::DwgHardOwnership, validBytes)
        && buildFrame(DRW::DwgHardOwnership,
                      DRW::DwgHardOwnership, wrongSoftRoleBytes)
        && buildFrame(DRW::DwgSoftPointer,
                      DRW::DwgSoftPointer, wrongOwnedRoleBytes);
    t.expect(framesBuilt,
             "generated AC1024 network role-mutation frames are complete");
    if (!framesBuilt)
        return;

    AssociativeConstraintGroupDispatchReader reader(
        validBytes, classNumber, "ACDBASSOCNETWORK", "AcDbAssocNetwork");
    PersistentManagerDispatchSink sink;
    const auto rejectsRoleMismatch = [&](std::vector<std::uint8_t>& bytes,
                                         const char* description) {
        const bool read = reader.readObjects(
            bytes, {{sourceHandle, 0u, 0u}}, sink);
        const bool rejected = reader.objectFailures() != 0u
            && sink.typed.empty();
        t.expect(rejected, description);
        if (!rejected)
            std::cerr << description << ": read=" << read
                      << " failures=" << reader.objectFailures()
                      << " typed=" << sink.typed.size()
                      << " raw=" << sink.raw.size() << '\n';
        if (!rejected && !sink.typed.empty()) {
            const DRW_AssociativeObject& value = sink.typed.front();
            std::cerr << "  profile classVersion=" << value.m_classVersion
                      << " actions=" << value.m_actions.size();
            for (const auto& action : value.m_actions)
                std::cerr << " [owned=" << action.m_isOwned
                          << " handle=" << action.m_handle << ']';
            std::cerr << " networkParsed=" << value.m_networkFieldsParsed
                      << " prefixStatuses=" << value.m_prefixStatuses.size();
            for (const auto& status : value.m_prefixStatuses)
                std::cerr << " [kind=" << static_cast<int>(status.m_kind)
                          << " status=" << static_cast<int>(status.m_status)
                          << " bits=" << status.m_bitSize << ']';
            std::cerr << '\n';
        }
        sink.typed.clear();
        sink.raw.clear();
        sink.publications.clear();
        return rejected;
    };
    const bool wrongSoftRejected = rejectsRoleMismatch(
        wrongSoftRoleBytes,
        "AC1024 network non-owned action rejects a hard-owner wire role");
    const bool wrongOwnedRejected = rejectsRoleMismatch(
        wrongOwnedRoleBytes,
        "AC1024 network owned action rejects a soft-pointer wire role");
    const bool read = reader.readObjects(validBytes, {{sourceHandle, 0u, 0u}},
                                         sink);
    const bool parsed = read && reader.objectFailures() == 0u
        && sink.typed.size() == 1u
        && sink.typed.front().m_recordName == "ACDBASSOCNETWORK"
        && sink.typed.front().handle == sourceHandle
        && sink.typed.front().parentHandle == parentHandle
        && sink.typed.front().m_classVersion == 1u
        && sink.typed.front().m_actions.size() == 2u
        && !sink.typed.front().m_actions[0].m_isOwned
        && sink.typed.front().m_actions[0].m_handle == softActionHandle
        && sink.typed.front().m_actions[1].m_isOwned
        && sink.typed.front().m_actions[1].m_handle == ownedActionHandle
        && sink.typed.front().m_networkFieldsParsed;
    t.expect(parsed,
             "AC1024 network role parser accepts the corrected same-reader retry");
    if (!parsed)
        std::cerr << "AC1024 corrected network role frame: read=" << read
                  << " failures=" << reader.objectFailures()
                  << " typed=" << sink.typed.size()
                  << " raw=" << sink.raw.size() << '\n';
    t.expect(wrongSoftRejected && wrongOwnedRejected && parsed,
             "AC1024 network action flags remain bound to their DWG handle roles");
}

void testAc1032AssociativeNetworkMultiActionGenerated(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 0x300u;
    constexpr std::uint32_t sourceHandle = 0xA520u;
    constexpr std::uint32_t parentHandle = 0xA009u;
    constexpr std::uint32_t ownedActionListHandle = 0xA018u;
    constexpr std::int32_t baseActionIndex = 7;
    constexpr std::int32_t networkActionIndex = 3;
    const std::array<std::uint32_t, 3> actionHandles = {
        0xA015u, 0xA016u, 0xA017u};

    dwgBufferW object;
    dwgBufferW handles;
    dwgBufferW strings;
    object.putObjType(DRW::AC1032, classNumber);
    object.putHandle(reference(DRW::DwgNullReference, sourceHandle));
    object.putBitShort(0); // no EED
    object.putBitLong(0); // no persistent reactors
    object.putBit(1u); // no extension dictionary
    object.putBit(0u); // no DataStorage payload
    object.putBitShort(2); // AcDbAssocAction class version
    object.putBitLong(0); // geometry status
    object.putBitLong(baseActionIndex);
    object.putBitLong(0); // maximum dependency index
    object.putBitLong(0); // no action dependencies
    object.putBitShort(0); // owned-parameter version
    object.putBitLong(0); // no owned parameters
    object.putBitShort(0); // value-parameter version
    object.putBitLong(0); // no value parameters
    object.putBitShort(0); // network version candidate
    object.putBitLong(networkActionIndex);
    object.putBitLong(static_cast<std::int32_t>(actionHandles.size()));
    for (std::size_t i = 0u; i < actionHandles.size(); ++i)
        object.putBit((i == 1u) ? 1u : 0u);
    object.putBitLong(1); // one separately listed owned action

    Frame frame;
    const bool stringStreamBuilt = appendStringStream(object, strings);
    object.alignToByte();
    frame.objectEndBit = object.bitCount();
    t.expect(stringStreamBuilt,
             "generated AC1032 multi-action string stream is valid");
    if (!stringStreamBuilt)
        return;

    handles.putHandle(reference(DRW::DwgSoftPointer, parentHandle));
    handles.putHandle(reference(DRW::DwgSoftPointer, 0u));
    handles.putHandle(reference(DRW::DwgHardOwnership, 0u));
    for (std::size_t i = 0u; i < actionHandles.size(); ++i) {
        const std::uint8_t role = (i == 1u)
            ? DRW::DwgHardOwnership : DRW::DwgSoftPointer;
        handles.putHandle(reference(role, actionHandles[i]));
    }
    handles.putHandle(reference(DRW::DwgSoftPointer,
                                ownedActionListHandle));
    object.putBytes(handles.data().data(), handles.data().size());
    const bool frameBuilt = object.isGood() && handles.isGood()
        && object.bitCount() >= frame.objectEndBit
        && handles.bitCount() <= std::numeric_limits<std::uint32_t>::max();
    if (frameBuilt) {
        frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
        frame.payload = object.data();
    }
    std::vector<std::uint8_t> bytes;
    const bool wrapped = frameBuilt && wrapFrame(frame, bytes);
    t.expect(wrapped,
             "AC1032 multi-action network frame is generated in memory");
    if (!wrapped)
        return;

    Ac1032AssociativeNetworkDispatchReader reader(bytes, classNumber);
    PersistentManagerDispatchSink sink;
    const bool read = reader.readObjects(bytes, {{sourceHandle, 0u, 0u}}, sink);
    const auto hasCompleteNetworkPrefix = [](const DRW_AssociativeObject& value) {
        return std::count_if(value.m_prefixStatuses.begin(),
                             value.m_prefixStatuses.end(),
            [](const DRW_AssociativePrefixStatus& status) {
                return status.m_kind
                           == DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork
                    && status.m_status
                           == DRW_AssociativePrefixStatus::ParseStatus::Complete
                    && status.m_classVersion == 2u;
            }) == 1;
    };
    const bool parsed = read && reader.objectFailures() == 0u
        && sink.typed.size() == 1u
        && sink.typed.front().m_recordName == "ACDBASSOCNETWORK"
        && sink.typed.front().handle == sourceHandle
        && sink.typed.front().parentHandle == parentHandle
        && sink.typed.front().m_classVersion == 2u
        && sink.typed.front().m_actionIndex == baseActionIndex
        && sink.typed.front().m_networkVersion == 0
        && sink.typed.front().m_networkActionIndex == networkActionIndex
        && !sink.typed.front().m_networkFieldsParsed
        && sink.typed.front().m_actions.size() == actionHandles.size()
        && !sink.typed.front().m_actions[0].m_isOwned
        && sink.typed.front().m_actions[0].m_handle == actionHandles[0]
        && sink.typed.front().m_actions[1].m_isOwned
        && sink.typed.front().m_actions[1].m_handle == actionHandles[1]
        && !sink.typed.front().m_actions[2].m_isOwned
        && sink.typed.front().m_actions[2].m_handle == actionHandles[2]
        && sink.typed.front().m_ownedActions.size() == 1u
        && sink.typed.front().m_ownedActions.front() == ownedActionListHandle
        && hasCompleteNetworkPrefix(sink.typed.front());
    t.expect(parsed,
             "AC1032 three-action candidates and the separate owned-action list parse without promoting output eligibility");
    if (!parsed)
        std::cerr << "AC1032 multi-action generated read=" << read
                  << " failures=" << reader.objectFailures()
                  << " typed=" << sink.typed.size() << '\n';
}

void testAc1032AssociativeNetworkHandleRoleGuard(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 0x301u;
    constexpr std::uint32_t sourceHandle = 0xA530u;
    constexpr std::uint32_t parentHandle = 0xA009u;
    constexpr std::uint32_t actionHandle = 0xA031u;
    constexpr std::int32_t baseActionIndex = 7;
    constexpr std::int32_t networkActionIndex = 3;

    const auto buildFrame = [&](bool owned, std::uint8_t actionHandleCode,
                                std::uint8_t ownedListHandleCode,
                                std::vector<std::uint8_t>& bytes) {
        dwgBufferW object;
        dwgBufferW handles;
        dwgBufferW strings;
        object.putObjType(DRW::AC1032, classNumber);
        object.putHandle(reference(DRW::DwgNullReference, sourceHandle));
        object.putBitShort(0); // no EED
        object.putBitLong(0); // no persistent reactors
        object.putBit(1u); // no extension dictionary
        object.putBit(0u); // no DataStorage payload
        object.putBitShort(2); // AcDbAssocAction class version
        object.putBitLong(0); // geometry status
        object.putBitLong(baseActionIndex);
        object.putBitLong(0); // maximum dependency index
        object.putBitLong(0); // no action dependencies
        object.putBitShort(0); // owned-parameter version
        object.putBitLong(0); // no owned parameters
        object.putBitShort(0); // value-parameter version
        object.putBitLong(0); // no value parameters
        object.putBitShort(0); // candidate network version
        object.putBitLong(networkActionIndex);
        object.putBitLong(1); // one action
        object.putBit(owned ? 1u : 0u);
        object.putBitLong(1); // one separately listed owned action

        Frame frame;
        if (!appendStringStream(object, strings))
            return false;
        object.alignToByte();
        frame.objectEndBit = object.bitCount();
        handles.putHandle(reference(DRW::DwgSoftPointer, parentHandle));
        handles.putHandle(reference(DRW::DwgSoftPointer, 0u));
        handles.putHandle(reference(DRW::DwgHardOwnership, 0u));
        handles.putHandle(reference(actionHandleCode, actionHandle));
        handles.putHandle(reference(ownedListHandleCode, actionHandle + 1u));
        object.putBytes(handles.data().data(), handles.data().size());
        if (!object.isGood() || !handles.isGood()
            || object.bitCount() < frame.objectEndBit
            || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
            return false;
        frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
        frame.payload = object.data();
        return wrapFrame(frame, bytes);
    };

    const auto rejectsThenRetries = [&](bool owned, std::uint8_t wrongCode,
                                        std::uint8_t correctCode,
                                        std::uint8_t wrongOwnedListCode,
                                        std::uint8_t correctOwnedListCode,
                                        const char* description) {
        std::vector<std::uint8_t> wrongBytes;
        std::vector<std::uint8_t> correctBytes;
        const bool built = buildFrame(owned, wrongCode, wrongOwnedListCode,
                                      wrongBytes)
            && buildFrame(owned, correctCode, correctOwnedListCode,
                          correctBytes);
        t.expect(built, description);
        if (!built)
            return false;
        Ac1032AssociativeNetworkDispatchReader reader(wrongBytes, classNumber);
        PersistentManagerDispatchSink sink;
        reader.readObjects(wrongBytes, {{sourceHandle, 0u, 0u}}, sink);
        const bool refused = reader.objectFailures() != 0u
            && sink.typed.empty();
        t.expect(refused, description);
        sink.typed.clear();
        sink.raw.clear();
        sink.publications.clear();
        const bool read = reader.readObjects(
            correctBytes, {{sourceHandle, 0u, 0u}}, sink);
        const bool parsed = read && reader.objectFailures() == 0u
            && sink.typed.size() == 1u
            && sink.typed.front().m_classVersion == 2u
            && sink.typed.front().m_actions.size() == 1u
            && sink.typed.front().m_actions.front().m_isOwned == owned
            && sink.typed.front().m_actions.front().m_handle == actionHandle
            && sink.typed.front().m_ownedActions.size() == 1u
            && sink.typed.front().m_ownedActions.front() == actionHandle + 1u
            && !sink.typed.front().m_networkFieldsParsed;
        t.expect(parsed, description);
        return refused && parsed;
    };

    const bool softMismatch = rejectsThenRetries(
        false, DRW::DwgHardOwnership, DRW::DwgSoftPointer,
        DRW::DwgSoftPointer, DRW::DwgSoftPointer,
        "AC1032 class-version-2 non-owned network action requires soft-pointer role and retries");
    const bool ownedMismatch = rejectsThenRetries(
        true, DRW::DwgSoftPointer, DRW::DwgHardOwnership,
        DRW::DwgSoftPointer, DRW::DwgSoftPointer,
        "AC1032 class-version-2 owned network action requires hard-owner role and retries");
    const bool ownedListMismatch = rejectsThenRetries(
        false, DRW::DwgSoftPointer, DRW::DwgSoftPointer,
        DRW::DwgHardOwnership, DRW::DwgSoftPointer,
        "AC1032 class-version-2 owned-action list requires soft-pointer role and retries");
    t.expect(softMismatch && ownedMismatch && ownedListMismatch,
             "AC1032 associative-network action flags and owned-action vector bind to handle roles");
}

void testAssociativeVariableGenerated(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 757u; // DWG class type 1257
    constexpr std::uint32_t sourceHandle = 0xA400u;
    constexpr std::uint32_t parentHandle = 0xA009u;
    constexpr std::uint32_t owningNetworkHandle = 0xA010u;

    const auto makeVariable = [&](std::int32_t valueCode,
                                  std::int32_t ownedDependencyCount = 0,
                                  std::uint8_t ownedDependencyCode =
                                      DRW::DwgHardOwnership) {
        dwgBufferW object;
        dwgBufferW strings;
        object.putObjType(DRW::AC1024, classNumber);
        object.putHandle(reference(DRW::DwgNullReference, sourceHandle));
        object.putBitShort(0); // no EED
        object.putBitLong(0); // no persistent reactors
        object.putBit(1u); // no extension dictionary
        object.putBitShort(1); // AcDbAssocAction class version
        object.putBitLong(0); // geometry status
        object.putBitLong(7); // action index
        object.putBitLong(0); // maximum dependency index
        object.putBitLong(0); // no action dependencies
        object.putBitLong(2); // AcDbAssocVariable class version
        strings.putVariableText(DRW::AC1024, "BOLTHOLE");
        strings.putVariableText(DRW::AC1024, "1");
        strings.putVariableText(DRW::AC1024, "AcDbCalc:1.0");
        strings.putVariableText(DRW::AC1024, "");
        object.putBitShort(static_cast<std::int16_t>(valueCode));
        if (valueCode == 40)
            object.putBitDouble(3.5);
        else if (valueCode == 90)
            object.putBitLong(1);
        else
            object.putBitLong(0); // unconsumed, unsupported value control
        object.putBit(1u); // has_t78
        strings.putVariableText(DRW::AC1024, "");
        object.putBit(0u); // b290
        object.putBitShort(static_cast<std::int16_t>(
            ownedDependencyCount));
        if (ownedDependencyCount == 1)
            object.putBitShort(0); // observed uninterpreted suffix marker

        Frame frame;
        const bool stringsAdded = appendStringStream(object, strings);
        frame.objectEndBit = object.bitCount();
        object.putHandle(reference(DRW::DwgSoftPointer, parentHandle));
        object.putHandle(reference(
            DRW::DwgSoftPointer, owningNetworkHandle));
        object.putHandle(reference(DRW::DwgHardOwnership, 0u));
        for (std::int32_t index = 0; index < ownedDependencyCount; ++index)
            object.putHandle(reference(ownedDependencyCode,
                                       sourceHandle + 5u));
        object.alignToByte();
        const bool frameBuilt = stringsAdded && object.isGood()
            && object.bitCount() >= frame.objectEndBit
            && object.bitCount() - frame.objectEndBit
                <= std::numeric_limits<std::uint32_t>::max();
        if (frameBuilt) {
            frame.handleBits = static_cast<std::uint32_t>(
                object.bitCount() - frame.objectEndBit);
            frame.payload = object.data();
        }
        std::vector<std::uint8_t> bytes;
        return frameBuilt && wrapFrame(frame, bytes)
            ? bytes : std::vector<std::uint8_t>{};
    };

    const std::array<std::pair<std::int32_t, std::int32_t>, 3>
        variableProfiles{{{40, 0}, {90, 0}, {90, 1}}};
    for (const auto& profile : variableProfiles) {
        const std::int32_t valueCode = profile.first;
        const std::int32_t ownedDependencyCount = profile.second;
        std::vector<std::uint8_t> bytes = makeVariable(
            valueCode, ownedDependencyCount);
        AssociativeConstraintGroupDispatchReader reader(
            bytes, classNumber, "ACDBASSOCVARIABLE", "AcDbAssocVariable");
        PersistentManagerDispatchSink sink;
        const bool read = !bytes.empty()
            && reader.readObjects(bytes, {{sourceHandle, 0u, 0u}}, sink);
        const bool parsed = sink.typed.size() == 1u
            && sink.typed.front().m_recordName == "ACDBASSOCVARIABLE"
            && sink.typed.front().m_classVersion == 1u
            && sink.typed.front().m_actionIndex == 7
            && sink.typed.front().m_owningNetworkHandle
                == owningNetworkHandle
            && sink.typed.front().m_associativeVariableFieldsParsed
            && sink.typed.front().m_associativeVariableWireComplete
            && sink.typed.front().m_variableOwnedDependenciesParsed
            && sink.typed.front().m_variableOwnedDependencies.size()
                == static_cast<std::size_t>(ownedDependencyCount)
            && sink.typed.front().m_variableSuffixMarkerPresent
                == (ownedDependencyCount == 1)
            && (!sink.typed.front().m_variableSuffixMarkerPresent
                || sink.typed.front().m_variableSuffixMarker == 0)
            && sink.typed.front().m_variableClassVersion == 2
            && sink.typed.front().m_variableName == "BOLTHOLE"
            && sink.typed.front().m_variableExpression == "1"
            && sink.typed.front().m_variableEvaluator == "AcDbCalc:1.0"
            && sink.typed.front().m_variableDescription.empty()
            && sink.typed.front().m_variableHasT78
            && sink.typed.front().m_variableT78.empty()
            && !sink.typed.front().m_variableB290
            && sink.typed.front().m_variableValueParsed
            && sink.typed.front().m_variableValueCode == valueCode
            && reader.objectFailures() == 0u
            && !sink.typed.front().m_prefixStatuses.empty()
            && sink.typed.front().m_prefixStatuses.back().m_kind
                == DRW_AssociativePrefixStatus::Kind::AcDbAssocVariable
            && sink.typed.front().m_prefixStatuses.back().m_status
                == DRW_AssociativePrefixStatus::ParseStatus::Complete
            && sink.typed.front().m_prefixStatuses.back()
                   .m_decodedValueCount == 10u;
        const bool ownedDependencyMatches = parsed
            && sink.typed.front().m_prefixStatuses.back()
                   .m_decodedHandleCount
                == static_cast<std::size_t>(ownedDependencyCount)
            && sink.typed.front().m_prefixStatuses.back()
                   .m_decodedCountValue == ownedDependencyCount
            && (ownedDependencyCount == 0
                || (sink.typed.front().m_variableOwnedDependencies.front()
                        .m_isOwned
                    && sink.typed.front().m_variableOwnedDependencies.front()
                        .m_handle == sourceHandle + 5u));
        const bool payloadMatches = parsed
            && (valueCode == 40
                ? sink.typed.front().m_variableValueKind
                        == DRW_AssociativeObject::EvalVariantKind::Real
                    && sink.typed.front().m_variableValueReal == 3.5
                : sink.typed.front().m_variableValueKind
                        == DRW_AssociativeObject::EvalVariantKind::Int32
                    && sink.typed.front().m_variableValueInt32 == 1);
        t.expect(read && parsed && payloadMatches && ownedDependencyMatches,
                 valueCode == 40
                    ? "AC1024 ASSOCVARIABLE real EvalVariant and string fields decode within exact spans"
                    : ownedDependencyCount == 0
                        ? "AC1024 ASSOCVARIABLE int32 EvalVariant and empty dependency suffix decode within exact spans"
                        : "AC1024 ASSOCVARIABLE captures its hard-owned value-dependency handle and zero suffix marker");
        if (parsed) {
            DRW_AssociativeObject copied(sink.typed.front());
            DRW_AssociativeObject assigned;
            assigned = sink.typed.front();
            t.expect(copied.m_associativeVariableFieldsParsed
                         && copied.m_variableValueCode == valueCode
                         && copied.m_variableName == "BOLTHOLE"
                         && copied.m_variableOwnedDependencies.size()
                            == static_cast<std::size_t>(ownedDependencyCount)
                         && assigned.m_associativeVariableWireComplete
                         && assigned.m_variableValueCode == valueCode
                         && assigned.m_variableExpression == "1",
                     "ASSOCVARIABLE typed body survives copy construction and assignment");
        }
    }

    std::vector<std::uint8_t> unsupportedBytes = makeVariable(330);
    AssociativeConstraintGroupDispatchReader unsupportedReader(
        unsupportedBytes, classNumber, "ACDBASSOCVARIABLE",
        "AcDbAssocVariable");
    PersistentManagerDispatchSink unsupportedSink;
    const bool unsupportedRead = !unsupportedBytes.empty()
        && unsupportedReader.readObjects(
            unsupportedBytes, {{sourceHandle, 0u, 0u}}, unsupportedSink);
    t.expect(unsupportedRead && unsupportedSink.typed.size() == 1u
                 && !unsupportedSink.typed.front()
                        .m_associativeVariableWireComplete
                 && unsupportedReader.objectFailures() == 0u
                 && !unsupportedSink.typed.front().m_prefixStatuses.empty()
                 && unsupportedSink.typed.front().m_prefixStatuses.back()
                        .m_status
                    == DRW_AssociativePrefixStatus::ParseStatus::Missing,
             "unsupported ASSOCVARIABLE EvalVariant remains typed-shell-only without corrupting object dispatch");

    const auto malformedOwnedSuffix = [&](std::int32_t count,
                                          std::uint8_t handleCode) {
        std::vector<std::uint8_t> bytes = makeVariable(90, count, handleCode);
        AssociativeConstraintGroupDispatchReader reader(
            bytes, classNumber, "ACDBASSOCVARIABLE", "AcDbAssocVariable");
        PersistentManagerDispatchSink sink;
        const bool read = !bytes.empty()
            && reader.readObjects(bytes, {{sourceHandle, 0u, 0u}}, sink);
        return read && sink.typed.size() == 1u
            && sink.typed.front().m_associativeVariableFieldsParsed
            && !sink.typed.front().m_associativeVariableWireComplete
            && !sink.typed.front().m_variableOwnedDependenciesParsed
            && reader.objectFailures() == 0u;
    };
    t.expect(malformedOwnedSuffix(1, DRW::DwgSoftPointer),
             "wrong-role AC1024 variable child handle remains a partial soft-failed record");
    t.expect(malformedOwnedSuffix(2, DRW::DwgHardOwnership),
             "unwitnessed AC1024 variable child count remains a partial soft-failed record");
}
}
