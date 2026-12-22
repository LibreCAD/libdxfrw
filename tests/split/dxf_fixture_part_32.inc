namespace {
void testRootDictEntryCountBound(TestContext& t) {
    const std::size_t overLimitCount = DRW_Dictionary::kMaxEntries + 1u;
    const std::vector<std::pair<std::string, std::string>> smallEntries{
        {"ROOT_RETRY", "A100"}};
    std::size_t exactBytes = 0u;
    const bool exactMeasured = DxfGroupSetterTestAccess::estimateRootEntries(
        smallEntries, DRW::kMaxDxfTypedTableRetainedBytes, exactBytes);
    std::size_t exactResult = 0u;
    const bool exactAccepted = exactMeasured
        && DxfGroupSetterTestAccess::estimateRootEntries(
            smallEntries, exactBytes, exactResult)
        && exactResult == exactBytes;
    std::size_t belowResult = 0u;
    const bool belowRejected = exactMeasured && exactBytes > 0u
        && !DxfGroupSetterTestAccess::estimateRootEntries(
            smallEntries, exactBytes - 1u, belowResult);
    t.expect(exactAccepted && belowRejected,
             "root dictionary entry estimator accepts exact byte budget and rejects one byte below it");

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW codec("");
        DxfGroupSetterTestAccess::configureWriter(codec, output, binary);
        const std::string sentinel = "ROOT_DICT_SETTER_DESTINATION_SENTINEL";
        output << sentinel;
        std::vector<std::pair<std::string, std::string>> oversized(
            overLimitCount);
        codec.setRootDictEntries(oversized);
        const bool rejectedBeforeCopy =
            DxfGroupSetterTestAccess::rootEntriesRejected(codec)
            && DxfGroupSetterTestAccess::rootEntriesCount(codec) == 0u;
        const bool refused = !DxfGroupSetterTestAccess::writeObjects(codec);
        t.expect(rejectedBeforeCopy && refused && output.str() == sentinel,
                 "over-limit root dictionary setter refuses before copying and preserves output");

        codec.setRootDictEntries(smallEntries);
        DxfGroupSetterTestAccess::resetWriteSession(codec);
        const bool correctedAccepted =
            !DxfGroupSetterTestAccess::rootEntriesRejected(codec)
            && DxfGroupSetterTestAccess::rootEntriesCount(codec) == 1u
            && output.str() == sentinel;
        t.expect(correctedAccepted,
                 "corrected root dictionary input clears rejection on the same codec");

        std::vector<std::pair<std::string, std::string>> exactEntries(
            DRW_Dictionary::kMaxEntries);
        codec.setRootDictEntries(std::move(exactEntries));
        const bool exactCountAccepted =
            !DxfGroupSetterTestAccess::rootEntriesRejected(codec)
            && DxfGroupSetterTestAccess::rootEntriesCount(codec)
                == DRW_Dictionary::kMaxEntries;
        t.expect(exactCountAccepted,
                 "root dictionary entry setter accepts the exact row-count ceiling");

        std::vector<std::pair<std::string, std::string>> oversizedMove(
            overLimitCount);
        codec.setRootDictEntries(std::move(oversizedMove));
        const bool rejectedMoveBeforeConsume =
            DxfGroupSetterTestAccess::rootEntriesRejected(codec)
            && DxfGroupSetterTestAccess::rootEntriesCount(codec) == 0u
            && oversizedMove.size() == overLimitCount;
        const bool refusedMove = !DxfGroupSetterTestAccess::writeObjects(codec);
        t.expect(rejectedMoveBeforeConsume && refusedMove
                     && output.str() == sentinel,
                 "over-limit root dictionary move setter preserves caller and prior state, and refuses output");

        codec.setRootDictEntries(smallEntries);
        DxfGroupSetterTestAccess::resetWriteSession(codec);
        t.expect(!DxfGroupSetterTestAccess::rootEntriesRejected(codec)
                     && DxfGroupSetterTestAccess::rootEntriesCount(codec) == 1u
                     && output.str() == sentinel,
                 "corrected root dictionary input recovers after move-setter refusal");
    }

    dxfRW allocationCodec("");
    const std::size_t failuresBefore = materialFailedAllocations;
    {
        MaterialAllocationFailure failCopy(0);
        allocationCodec.setRootDictEntries(smallEntries);
    }
    const bool allocationFailureRejected = materialFailedAllocations > failuresBefore
        && DxfGroupSetterTestAccess::rootEntriesRejected(allocationCodec)
        && DxfGroupSetterTestAccess::rootEntriesCount(allocationCodec) == 0u;
    allocationCodec.setRootDictEntries(std::move(
        std::vector<std::pair<std::string, std::string>>(smallEntries)));
    const bool allocationFailureRetry =
        !DxfGroupSetterTestAccess::rootEntriesRejected(allocationCodec)
        && DxfGroupSetterTestAccess::rootEntriesCount(allocationCodec) == 1u;
    t.expect(allocationFailureRejected && allocationFailureRetry,
             "const root dictionary copy catches allocation failure and accepts corrected retry");

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto outputPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-root-dict-setter-bound-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel = "ROOT_DICT_WRITE_SENTINEL\n";
        {
            std::ofstream seed(outputPath,
                               std::ios::binary | std::ios::trunc);
            seed << sentinel;
        }
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        dxfRW writer(outputPath.string().c_str());
        adapter.dxfW = &writer;
        std::vector<std::pair<std::string, std::string>> oversized(
            overLimitCount);
        writer.setRootDictEntries(std::move(oversized));
        const bool refused = !writer.write(&adapter, DRW::AC1027, binary);
        std::ifstream preservedInput(outputPath, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        writer.setRootDictEntries(
            std::vector<std::pair<std::string, std::string>>{});
        const bool retried = writer.write(&adapter, DRW::AC1027, binary);
        t.expect(refused && preserved == sentinel && retried,
                 binary
                     ? "binary oversized root entries preserve destination and succeed after corrected retry"
                     : "ASCII oversized root entries preserve destination and succeed after corrected retry");
        adapter.dxfW = nullptr;
        std::error_code removeError;
        std::filesystem::remove(outputPath, removeError);
    }
}

void testNamedDictObjectCountBound(TestContext& t) {
    const std::size_t overLimitCount = DRW_Dictionary::kMaxEntries + 1u;
    const std::vector<DRW_Dictionary> smallDictionaries(1u);
    std::size_t exactBytes = 0u;
    std::size_t exactItems = 0u;
    const bool exactMeasured =
        DxfGroupSetterTestAccess::estimateNamedDictObjects(
            smallDictionaries, DRW::kMaxDxfTypedTableRetainedBytes,
            exactBytes, exactItems);
    std::size_t exactByteResult = 0u;
    std::size_t exactItemResult = 0u;
    const bool exactAccepted = exactMeasured
        && DxfGroupSetterTestAccess::estimateNamedDictObjects(
            smallDictionaries, exactBytes,
            exactByteResult, exactItemResult)
        && exactByteResult == exactBytes && exactItemResult == exactItems;
    std::size_t belowByteResult = 0u;
    std::size_t belowItemResult = 0u;
    const bool belowByteRejected = exactMeasured && exactBytes > 0u
        && !DxfGroupSetterTestAccess::estimateNamedDictObjects(
            smallDictionaries, exactBytes - 1u,
            belowByteResult, belowItemResult);

    const std::size_t maxItems = DRW::kMaxDxfTypedTableItems;
    const auto makeDictionaryRows = [](std::size_t totalEntries) {
        std::vector<DRW_Dictionary> result(5u);
        for (DRW_Dictionary& dictionary : result) {
            const std::size_t count = std::min(
                totalEntries, DRW_Dictionary::kMaxEntries);
            dictionary.m_entries.resize(count);
            totalEntries -= count;
        }
        return result;
    };
    auto exactNested = makeDictionaryRows((maxItems - 10u) / 2u);
    std::size_t exactNestedBytes = 0u;
    std::size_t exactNestedItems = 0u;
    const bool exactNestedMeasured =
        DxfGroupSetterTestAccess::estimateNamedDictObjects(
            exactNested, DRW::kMaxDxfTypedTableRetainedBytes,
            exactNestedBytes, exactNestedItems)
        && exactNestedItems == maxItems;
    auto overNested = makeDictionaryRows((maxItems - 10u) / 2u + 1u);
    std::size_t overNestedBytes = 0u;
    std::size_t overNestedItems = 0u;
    const bool overNestedMeasured =
        !DxfGroupSetterTestAccess::estimateNamedDictObjects(
            overNested, DRW::kMaxDxfTypedTableRetainedBytes,
            overNestedBytes, overNestedItems);
    t.expect(exactAccepted && belowByteRejected
                 && exactNestedMeasured && overNestedMeasured,
             "named dictionary estimator accepts exact byte/item boundaries and rejects one byte or one entry beyond them");

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW codec("");
        DxfGroupSetterTestAccess::configureWriter(codec, output, binary);
        const std::string sentinel = "NAMED_DICT_SETTER_DESTINATION_SENTINEL";
        output << sentinel;
        std::vector<DRW_Dictionary> oversized(overLimitCount);
        codec.setNamedDictObjects(oversized);
        const bool rejectedBeforeCopy =
            DxfGroupSetterTestAccess::namedDictObjectsRejected(codec)
            && DxfGroupSetterTestAccess::namedDictObjectsCount(codec) == 0u;
        const bool refused = !DxfGroupSetterTestAccess::writeObjects(codec);
        t.expect(rejectedBeforeCopy && refused && output.str() == sentinel,
                 "over-limit named dictionary setter refuses before copying and preserves output");

        const std::vector<DRW_Dictionary> corrected(1u);
        codec.setNamedDictObjects(corrected);
        DxfGroupSetterTestAccess::resetWriteSession(codec);
        t.expect(!DxfGroupSetterTestAccess::namedDictObjectsRejected(codec)
                     && DxfGroupSetterTestAccess::namedDictObjectsCount(codec) == 1u
                     && output.str() == sentinel,
                 "corrected named dictionary setter input clears rejection on the same codec");

        auto exactInput = makeDictionaryRows((maxItems - 10u) / 2u);
        codec.setNamedDictObjects(std::move(exactInput));
        const bool exactNestedAccepted =
            !DxfGroupSetterTestAccess::namedDictObjectsRejected(codec)
            && DxfGroupSetterTestAccess::namedDictObjectsCount(codec) == 5u;
        t.expect(exactNestedAccepted,
                 "named dictionary setter accepts exact aggregate entry-work ceiling");

        auto overNestedInput = makeDictionaryRows((maxItems - 10u) / 2u + 1u);
        codec.setNamedDictObjects(overNestedInput);
        const bool nestedRejectedBeforeCopy =
            DxfGroupSetterTestAccess::namedDictObjectsRejected(codec)
            && DxfGroupSetterTestAccess::namedDictObjectsCount(codec) == 0u
            && overNestedInput.size() == 5u;
        t.expect(nestedRejectedBeforeCopy,
                 "aggregate nested-entry overflow is rejected before copying and clears stale objects");

        std::vector<DRW_Dictionary> oversizedMove(overLimitCount);
        codec.setNamedDictObjects(std::move(oversizedMove));
        const bool rejectedMoveBeforeConsume =
            DxfGroupSetterTestAccess::namedDictObjectsRejected(codec)
            && DxfGroupSetterTestAccess::namedDictObjectsCount(codec) == 0u
            && oversizedMove.size() == overLimitCount;
        const bool refusedMove = !DxfGroupSetterTestAccess::writeObjects(codec);
        t.expect(rejectedMoveBeforeConsume && refusedMove
                     && output.str() == sentinel,
                 "over-limit named dictionary move setter preserves caller and prior state, and refuses output");

        codec.setNamedDictObjects(corrected);
        DxfGroupSetterTestAccess::resetWriteSession(codec);
        t.expect(!DxfGroupSetterTestAccess::namedDictObjectsRejected(codec)
                     && DxfGroupSetterTestAccess::namedDictObjectsCount(codec) == 1u
                     && output.str() == sentinel,
                 "corrected named dictionary input recovers after move-setter refusal");
    }

    dxfRW allocationCodec("");
    const std::size_t failuresBefore = materialFailedAllocations;
    {
        MaterialAllocationFailure failCopy(0);
        allocationCodec.setNamedDictObjects(smallDictionaries);
    }
    const bool allocationFailureRejected =
        materialFailedAllocations > failuresBefore
        && DxfGroupSetterTestAccess::namedDictObjectsRejected(allocationCodec)
        && DxfGroupSetterTestAccess::namedDictObjectsCount(allocationCodec) == 0u;
    allocationCodec.setNamedDictObjects(
        std::vector<DRW_Dictionary>(smallDictionaries));
    const bool allocationFailureRetry =
        !DxfGroupSetterTestAccess::namedDictObjectsRejected(allocationCodec)
        && DxfGroupSetterTestAccess::namedDictObjectsCount(allocationCodec) == 1u;
    t.expect(allocationFailureRejected && allocationFailureRetry,
             "const named dictionary copy catches allocation failure and accepts corrected retry");

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto outputPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-named-dict-setter-bound-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel = "NAMED_DICT_WRITE_SENTINEL\n";
        {
            std::ofstream seed(outputPath,
                               std::ios::binary | std::ios::trunc);
            seed << sentinel;
        }
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        dxfRW writer(outputPath.string().c_str());
        adapter.dxfW = &writer;
        writer.setNamedDictObjects(std::move(overNested));
        const bool refused = !writer.write(&adapter, DRW::AC1027, binary);
        std::ifstream preservedInput(outputPath, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        writer.setNamedDictObjects(std::vector<DRW_Dictionary>{});
        const bool retried = writer.write(&adapter, DRW::AC1027, binary);
        t.expect(refused && preserved == sentinel && retried,
                 binary
                     ? "binary nested dictionary overflow preserves destination and succeeds after corrected retry"
                     : "ASCII nested dictionary overflow preserves destination and succeeds after corrected retry");
        adapter.dxfW = nullptr;
        std::error_code removeError;
        std::filesystem::remove(outputPath, removeError);
    }
}

void testDxfClassCountBound(TestContext& t) {
    const std::size_t overLimitCount =
        DxfGroupSetterTestAccess::maxClassEntries() + 1u;
    DRW_Class classValue;
    classValue.recName = "BOUND_CLASS_OBJECT";
    classValue.className = "BoundClassObject";
    classValue.appName = "libdxfrw tests";
    const std::vector<DRW_Class> corrected{classValue};
    std::size_t exactBytes = 0u;
    const bool exactMeasured = DxfGroupSetterTestAccess::estimateClasses(
        corrected, DRW::kMaxDxfBinaryPayloadBytes, exactBytes);
    std::size_t exactResult = 0u;
    const bool exactAccepted = exactMeasured
        && DxfGroupSetterTestAccess::estimateClasses(
            corrected, exactBytes, exactResult)
        && exactResult == exactBytes;
    std::size_t belowResult = 0u;
    const bool belowRejected = exactMeasured && exactBytes > 0u
        && !DxfGroupSetterTestAccess::estimateClasses(
            corrected, exactBytes - 1u, belowResult);
    t.expect(exactAccepted && belowRejected,
             "DXF CLASS metadata estimator accepts exact byte budget and rejects one byte below it");

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW codec("");
        DxfGroupSetterTestAccess::configureWriter(codec, output, binary);
        const std::string sentinel = "DXF_CLASSES_SETTER_DESTINATION_SENTINEL";
        output << sentinel;
        std::vector<DRW_Class> oversized(overLimitCount);
        codec.setDxfClasses(oversized);
        const bool rejectedBeforeCopy =
            DxfGroupSetterTestAccess::classesRejected(codec)
            && DxfGroupSetterTestAccess::classesCount(codec) == 0u;
        const bool refused =
            !DxfGroupSetterTestAccess::preflightClasses(codec);
        t.expect(rejectedBeforeCopy && refused && output.str() == sentinel,
                 "over-limit DXF CLASS setter refuses before copying and preserves output");

        codec.setDxfClasses(corrected);
        DxfGroupSetterTestAccess::resetWriteSession(codec);
        const bool correctedAccepted =
            !DxfGroupSetterTestAccess::classesRejected(codec)
            && DxfGroupSetterTestAccess::classesCount(codec) == 1u
            && DxfGroupSetterTestAccess::preflightClasses(codec);
        t.expect(correctedAccepted && output.str() == sentinel,
                 "corrected DXF CLASS setter input clears rejection on the same codec");

        DxfGroupSetterTestAccess::resetWriteSession(codec);
        std::vector<DRW_Class> oversizedMove(overLimitCount);
        codec.setDxfClasses(std::move(oversizedMove));
        const bool rejectedMoveBeforeConsume =
            DxfGroupSetterTestAccess::classesRejected(codec)
            && DxfGroupSetterTestAccess::classesCount(codec) == 0u
            && oversizedMove.size() == overLimitCount;
        const bool refusedMove =
            !DxfGroupSetterTestAccess::preflightClasses(codec);
        t.expect(rejectedMoveBeforeConsume && refusedMove
                     && output.str() == sentinel,
                 "over-limit DXF CLASS move setter preserves caller and prior state, and refuses preflight");

        codec.setDxfClasses(corrected);
        DxfGroupSetterTestAccess::resetWriteSession(codec);
        const bool retry =
            !DxfGroupSetterTestAccess::classesRejected(codec)
            && DxfGroupSetterTestAccess::preflightClasses(codec);
        t.expect(retry && output.str() == sentinel,
                 "corrected DXF CLASS input recovers after move-setter refusal");
    }

    dxfRW allocationCodec("");
    const std::size_t failuresBefore = materialFailedAllocations;
    {
        MaterialAllocationFailure failCopy(0);
        allocationCodec.setDxfClasses(corrected);
    }
    const bool allocationFailureRejected = materialFailedAllocations > failuresBefore
        && DxfGroupSetterTestAccess::classesRejected(allocationCodec)
        && DxfGroupSetterTestAccess::classesCount(allocationCodec) == 0u;
    allocationCodec.setDxfClasses(std::move(
        std::vector<DRW_Class>{classValue}));
    const bool allocationFailureRetry =
        !DxfGroupSetterTestAccess::classesRejected(allocationCodec)
        && DxfGroupSetterTestAccess::classesCount(allocationCodec) == 1u;
    t.expect(allocationFailureRejected && allocationFailureRetry,
             "const DXF CLASS copy catches allocation failure and accepts corrected retry");

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-dxf-class-setter-bound-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel = "DXF_CLASS_WRITE_SENTINEL\n";
        {
            std::ofstream seed(output, std::ios::binary | std::ios::trunc);
            seed << sentinel;
        }
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        dxfRW writer(output.string().c_str());
        adapter.dxfW = &writer;
        std::vector<DRW_Class> oversized(overLimitCount);
        writer.setDxfClasses(std::move(oversized));
        const bool refused = !writer.write(&adapter, DRW::AC1027, binary);
        std::ifstream preservedInput(output, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        writer.setDxfClasses(corrected);
        const bool retried = writer.write(&adapter, DRW::AC1027, binary);
        t.expect(refused && preserved == sentinel && retried,
                 binary
                     ? "binary oversized CLASS setup preserves destination and succeeds after corrected retry"
                     : "ASCII oversized CLASS setup preserves destination and succeeds after corrected retry");
        adapter.dxfW = nullptr;
        std::error_code removeError;
        std::filesystem::remove(output, removeError);
    }
}

void testRawDxfSectionSetterBound(TestContext& t) {
    DRW_RawDxfSection section;
    section.m_name = "BOUND_RAW_SECTION";
    section.m_hasRawValues = true;
    section.m_groups.emplace_back(0, "BOUND_RECORD");
    section.m_groups.emplace_back(1, "payload");
    section.m_rawValues = {"BOUND_RECORD", "payload"};

    std::size_t exactBytes = 0u;
    const bool measured = DxfGroupSetterTestAccess::estimateRawSection(
        section, DRW::kMaxDxfRawSectionsRetainedBytes, exactBytes);
    std::size_t exactResult = 0u;
    const bool exactAccepted = measured
        && DxfGroupSetterTestAccess::estimateRawSection(
            section, exactBytes, exactResult)
        && exactResult == exactBytes;
    std::size_t underResult = 0u;
    const bool underRejected = measured && exactBytes > 0u
        && !DxfGroupSetterTestAccess::estimateRawSection(
            section, exactBytes - 1u, underResult);
    t.expect(exactAccepted && underRejected,
             "raw-section retained-byte estimator accepts the exact bound and rejects one byte below it");

    std::vector<DRW_RawDxfSection> oversized(
        DRW::kMaxDxfRawSections + 1u);
    dxfRW codec("");
    codec.setRawDxfSections(oversized);
    const bool constRejectedBeforeCopy =
        DxfGroupSetterTestAccess::rawSectionsRejected(codec)
        && DxfGroupSetterTestAccess::rawSectionsCount(codec) == 0u
        && !DxfGroupSetterTestAccess::preflightRawSections(codec);
    t.expect(constRejectedBeforeCopy,
             "over-limit const raw-section setter refuses before copying");

    codec.setRawDxfSections(std::vector<DRW_RawDxfSection>{section});
    const bool correctedAccepted =
        !DxfGroupSetterTestAccess::rawSectionsRejected(codec)
        && DxfGroupSetterTestAccess::rawSectionsCount(codec) == 1u
        && DxfGroupSetterTestAccess::preflightRawSections(codec);
    t.expect(correctedAccepted,
             "corrected raw-section input clears rejection on the same codec");

    std::vector<DRW_RawDxfSection> oversizedMove(
        DRW::kMaxDxfRawSections + 1u);
    codec.setRawDxfSections(std::move(oversizedMove));
    const bool moveRejectedWithoutConsumption =
        DxfGroupSetterTestAccess::rawSectionsRejected(codec)
        && DxfGroupSetterTestAccess::rawSectionsCount(codec) == 0u
        && oversizedMove.size() == DRW::kMaxDxfRawSections + 1u;
    t.expect(moveRejectedWithoutConsumption,
             "over-limit move raw-section setter preserves caller input and clears stale replay state");

    std::vector<DRW_RawDxfSection> oversizedAdoption(
        DRW::kMaxDxfRawSections + 1u);
    const bool adopted = codec.adoptRawDxfSectionsForWrite(
        std::move(oversizedAdoption));
    t.expect(!adopted && oversizedAdoption.size()
                 == DRW::kMaxDxfRawSections + 1u
                 && DxfGroupSetterTestAccess::rawSectionsRejected(codec)
                 && DxfGroupSetterTestAccess::rawSectionsCount(codec) == 0u,
             "over-limit adoption preserves caller input and refuses stale replay data");

    codec.setRawDxfSections(std::vector<DRW_RawDxfSection>{section});
    std::vector<DRW_RawDxfSection> returned;
    const bool validAdopted = codec.adoptRawDxfSectionsForWrite(
        std::vector<DRW_RawDxfSection>{section});
    codec.returnAdoptedRawDxfSections(returned);
    t.expect(validAdopted && returned.size() == 1u
                 && returned.front().m_name == section.m_name
                 && !DxfGroupSetterTestAccess::rawSectionsRejected(codec)
                 && DxfGroupSetterTestAccess::rawSectionsCount(codec) == 0u,
             "valid raw-section adoption and return retain the bounded payload");
}

void testResolvedWriteReferenceSetterBounds(TestContext& t) {
    const std::size_t overLimitCount =
        DxfGroupSetterTestAccess::maxResolvedWriteReferences() + 1u;
    std::vector<std::uint32_t> oversizedHandles(overLimitCount, 0xA100u);
    std::vector<std::uint32_t> exactHandles(
        overLimitCount - 1u, 0xA101u);
    std::vector<std::pair<std::uint32_t, std::int32_t>> oversizedBaseIds(
        overLimitCount, {0xA200u, 3});

    dxfRW codec("");
    codec.setResolvedTableStyleHandles(oversizedHandles);
    codec.setResolvedBackgroundHandles(oversizedHandles);
    const bool twoRejectsAndClearStale =
        DxfGroupSetterTestAccess::resolvedWriteInputRejectedMask(codec) != 0u
        && DxfGroupSetterTestAccess::resolvedTableStyleHandleCount(codec) == 0u
        && DxfGroupSetterTestAccess::resolvedBackgroundHandleCount(codec) == 0u;
    codec.setResolvedTableStyleHandles(exactHandles);
    const bool independentRejectionSurvives =
        DxfGroupSetterTestAccess::resolvedWriteInputRejectedMask(codec) != 0u
        && DxfGroupSetterTestAccess::resolvedTableStyleHandleCount(codec)
            == exactHandles.size();
    codec.setResolvedBackgroundHandles({0xA102u});
    const bool correctedHandleInputsAccepted =
        DxfGroupSetterTestAccess::resolvedWriteInputRejectedMask(codec) == 0u
        && DxfGroupSetterTestAccess::resolvedBackgroundHandleCount(codec) == 1u;
    t.expect(twoRejectsAndClearStale && independentRejectionSurvives
                 && correctedHandleInputsAccepted,
             "bounded handle-list setters reject before copying and track independent correction state");

    codec.setResolvedTableStyleBaseIds(oversizedBaseIds);
    const bool baseIdsRejected =
        DxfGroupSetterTestAccess::resolvedWriteInputRejectedMask(codec) != 0u
        && DxfGroupSetterTestAccess::resolvedTableStyleBaseIdCount(codec) == 0u;
    codec.setResolvedTableStyleBaseIds(
        std::vector<std::pair<std::uint32_t, std::int32_t>>{{0xA200u, 3}});
    const bool baseIdsCorrected =
        DxfGroupSetterTestAccess::resolvedWriteInputRejectedMask(codec) == 0u
        && DxfGroupSetterTestAccess::resolvedTableStyleBaseIdCount(codec) == 1u;

    std::vector<std::uint32_t> oversizedMove(overLimitCount, 0xA300u);
    codec.setResolvedSunHandles(std::move(oversizedMove));
    const bool sunMoveRejectedWithoutConsumption =
        DxfGroupSetterTestAccess::resolvedWriteInputRejectedMask(codec) != 0u
        && DxfGroupSetterTestAccess::resolvedSunHandleCount(codec) == 0u
        && oversizedMove.size() == overLimitCount;
    codec.setResolvedSunHandles({0xA301u});
    const bool sunCorrected =
        DxfGroupSetterTestAccess::resolvedWriteInputRejectedMask(codec) == 0u
        && DxfGroupSetterTestAccess::resolvedSunHandleCount(codec) == 1u;
    t.expect(baseIdsRejected && baseIdsCorrected
                 && sunMoveRejectedWithoutConsumption && sunCorrected,
             "base-style and SUN proof setters preserve move input and accept corrected same-codec retries");
}

void testDxfHandleRemapSetterBound(TestContext& t) {
    const std::size_t maxEntries =
        DxfGroupSetterTestAccess::maxDxfHandleRemapEntries();
    std::map<std::uint32_t, std::uint32_t> remap;
    for (std::size_t index = 0u; index <= maxEntries; ++index) {
        const auto source = static_cast<std::uint32_t>(0x10000000u + index);
        const auto target = static_cast<std::uint32_t>(0x20000000u + index);
        remap.emplace(source, target);
    }

    dxfRW codec("");
    codec.setHandleRemap(remap);
    const bool constRejectedBeforeCopy =
        DxfGroupSetterTestAccess::dxfHandleRemapRejected(codec)
        && DxfGroupSetterTestAccess::dxfHandleRemapCount(codec) == 0u
        && remap.size() == maxEntries + 1u;
    t.expect(constRejectedBeforeCopy,
             "over-limit const handle-remap setter refuses before copying");

    remap.erase(std::prev(remap.end()));
    codec.setHandleRemap(remap);
    const bool exactLimitAccepted =
        !DxfGroupSetterTestAccess::dxfHandleRemapRejected(codec)
        && DxfGroupSetterTestAccess::dxfHandleRemapCount(codec) == maxEntries;
    t.expect(exactLimitAccepted,
             "handle-remap setter accepts the exact entry ceiling after correction");

    remap.emplace(0x30000000u, 0x30000001u);
    codec.setHandleRemap(std::move(remap));
    const bool moveRejectedWithoutConsumption =
        DxfGroupSetterTestAccess::dxfHandleRemapRejected(codec)
        && DxfGroupSetterTestAccess::dxfHandleRemapCount(codec) == 0u
        && remap.size() == maxEntries + 1u;
    codec.setHandleRemap(
        std::map<std::uint32_t, std::uint32_t>{{0xA400u, 0xA401u}});
    const bool correctedRetry =
        !DxfGroupSetterTestAccess::dxfHandleRemapRejected(codec)
        && DxfGroupSetterTestAccess::dxfHandleRemapCount(codec) == 1u;
    t.expect(moveRejectedWithoutConsumption && correctedRetry,
             "over-limit move remap preserves caller data and corrected setter retry clears rejection");
}

void testDxfSourceTableMetadataSetterBounds(TestContext& t) {
    const std::size_t maxItems =
        DxfGroupSetterTestAccess::maxDxfSourceTableItems();
    DRW_Block_Record exactBlock;
    exactBlock.previewData.resize(maxItems - 4u);
    std::vector<DRW_Block_Record> exactBlocks;
    exactBlocks.push_back(std::move(exactBlock));
    std::size_t blockBytes = 0u;
    std::size_t blockItems = 0u;
    const bool exactBlockMeasured =
        DxfGroupSetterTestAccess::estimateSourceBlockRecords(
            exactBlocks, blockBytes, blockItems)
        && blockItems == maxItems;
    dxfRW codec("");
    codec.setSourceBlockRecords(std::move(exactBlocks), true);
    const bool exactBlockAccepted = exactBlockMeasured
        && !DxfGroupSetterTestAccess::sourceBlockRecordsRejected(codec)
        && DxfGroupSetterTestAccess::sourceBlockRecordsCount(codec) == 1u;
    t.expect(exactBlockAccepted,
             "source BLOCK_RECORD setup accepts the exact aggregate item ceiling");

    DRW_Block_Record oversizedBlock;
    oversizedBlock.previewData.resize(maxItems - 3u);
    std::vector<DRW_Block_Record> oversizedBlocks;
    oversizedBlocks.push_back(std::move(oversizedBlock));
    codec.setSourceBlockRecords(oversizedBlocks, true);
    const bool blockRejectedBeforeCopy =
        DxfGroupSetterTestAccess::sourceBlockRecordsRejected(codec)
        && DxfGroupSetterTestAccess::sourceBlockRecordsCount(codec) == 0u
        && oversizedBlocks.size() == 1u;
    t.expect(blockRejectedBeforeCopy,
             "over-limit const BLOCK_RECORD setup clears stale data before copying");

    std::vector<DRW_Block_Record> oversizedBlockMove;
    oversizedBlockMove.push_back(std::move(oversizedBlocks.front()));
    codec.setSourceBlockRecords(std::move(oversizedBlockMove), true);
    const bool blockMovePreserved =
        DxfGroupSetterTestAccess::sourceBlockRecordsRejected(codec)
        && DxfGroupSetterTestAccess::sourceBlockRecordsCount(codec) == 0u
        && oversizedBlockMove.size() == 1u
        && oversizedBlockMove.front().previewData.size() == maxItems - 3u;
    codec.setSourceBlockRecords(std::vector<DRW_Block_Record>{}, true);
    const bool blockRetry =
        !DxfGroupSetterTestAccess::sourceBlockRecordsRejected(codec)
        && DxfGroupSetterTestAccess::sourceBlockRecordsCount(codec) == 0u;
    t.expect(blockMovePreserved && blockRetry,
             "over-limit move BLOCK_RECORD setup preserves input and corrected retry clears rejection");

    DRW_LType exactLineType;
    exactLineType.path.resize(maxItems - 3u);
    std::vector<DRW_LType> exactLineTypes;
    exactLineTypes.push_back(std::move(exactLineType));
    std::size_t lineTypeBytes = 0u;
    std::size_t lineTypeItems = 0u;
    const bool exactLineTypeMeasured =
        DxfGroupSetterTestAccess::estimateCanonicalLineTypes(
            exactLineTypes, lineTypeBytes, lineTypeItems)
        && lineTypeItems == maxItems;
    codec.setCanonicalLineTypeMetadata(std::move(exactLineTypes));
    const bool exactLineTypeAccepted = exactLineTypeMeasured
        && !DxfGroupSetterTestAccess::canonicalLineTypesRejected(codec)
        && DxfGroupSetterTestAccess::canonicalLineTypesCount(codec) == 1u;
    t.expect(exactLineTypeAccepted,
             "canonical LTYPE metadata accepts the exact aggregate item ceiling");

    DRW_LType oversizedLineType;
    oversizedLineType.path.resize(maxItems - 2u);
    std::vector<DRW_LType> oversizedLineTypes;
    oversizedLineTypes.push_back(std::move(oversizedLineType));
    codec.setCanonicalLineTypeMetadata(oversizedLineTypes);
    const bool lineTypeRejectedBeforeCopy =
        DxfGroupSetterTestAccess::canonicalLineTypesRejected(codec)
        && DxfGroupSetterTestAccess::canonicalLineTypesCount(codec) == 0u
        && oversizedLineTypes.size() == 1u;
    std::vector<DRW_LType> oversizedLineTypeMove;
    oversizedLineTypeMove.push_back(std::move(oversizedLineTypes.front()));
    codec.setCanonicalLineTypeMetadata(std::move(oversizedLineTypeMove));
    const bool lineTypeMovePreserved =
        DxfGroupSetterTestAccess::canonicalLineTypesRejected(codec)
        && DxfGroupSetterTestAccess::canonicalLineTypesCount(codec) == 0u
        && oversizedLineTypeMove.size() == 1u
        && oversizedLineTypeMove.front().path.size() == maxItems - 2u;
    codec.setCanonicalLineTypeMetadata(std::vector<DRW_LType>{});
    const bool lineTypeRetry =
        !DxfGroupSetterTestAccess::canonicalLineTypesRejected(codec)
        && DxfGroupSetterTestAccess::canonicalLineTypesCount(codec) == 0u;
    t.expect(lineTypeRejectedBeforeCopy && lineTypeMovePreserved && lineTypeRetry,
             "over-limit canonical LTYPE setup preserves move input and corrected retry clears rejection");

    std::vector<DRW_LType> allocationInput(1u);
    const std::size_t failuresBefore = materialFailedAllocations;
    {
        MaterialAllocationFailure failCopy(0);
        codec.setCanonicalLineTypeMetadata(allocationInput);
    }
    const bool allocationFailureRejected =
        materialFailedAllocations > failuresBefore
        && DxfGroupSetterTestAccess::canonicalLineTypesRejected(codec)
        && DxfGroupSetterTestAccess::canonicalLineTypesCount(codec) == 0u;
    codec.setCanonicalLineTypeMetadata(std::move(allocationInput));
    const bool allocationRetry =
        !DxfGroupSetterTestAccess::canonicalLineTypesRejected(codec)
        && DxfGroupSetterTestAccess::canonicalLineTypesCount(codec) == 1u;
    t.expect(allocationFailureRejected && allocationRetry,
             "const canonical LTYPE copy catches allocation failure and accepts corrected retry");

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-source-table-setter-bound-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel = "source table metadata sentinel\n";
        {
            std::ofstream seed(output, std::ios::binary | std::ios::trunc);
            seed << sentinel;
        }
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        dxfRW writer(output.string().c_str());
        adapter.dxfW = &writer;
        DRW_Block_Record outputBlock;
        outputBlock.previewData.resize(maxItems - 3u);
        writer.setSourceBlockRecords(
            std::vector<DRW_Block_Record>{std::move(outputBlock)}, true);
        DRW_LType outputLineType;
        outputLineType.path.resize(maxItems - 2u);
        writer.setCanonicalLineTypeMetadata(
            std::vector<DRW_LType>{std::move(outputLineType)});
        const bool refused = !writer.write(&adapter, DRW::AC1027, binary);
        std::ifstream preservedInput(output, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        const bool destinationPreserved = refused && preserved == sentinel;

        writer.setSourceBlockRecords(std::vector<DRW_Block_Record>{}, true);
        const bool secondRefusal =
            !writer.write(&adapter, DRW::AC1027, binary);
        std::ifstream secondPreservedInput(output, std::ios::binary);
        const std::string secondPreserved(
            (std::istreambuf_iterator<char>(secondPreservedInput)),
            std::istreambuf_iterator<char>());
        const bool independentGuard = secondRefusal
            && secondPreserved == sentinel;
        writer.setCanonicalLineTypeMetadata(std::vector<DRW_LType>{});
        const bool retried = writer.write(&adapter, DRW::AC1027, binary);
        t.expect(destinationPreserved && independentGuard && retried,
                 binary
                     ? "binary source table metadata bounds preserve destination and support corrected same-writer retry"
                     : "ASCII source table metadata bounds preserve destination and support corrected same-writer retry");
        adapter.dxfW = nullptr;
        std::error_code removeError;
        std::filesystem::remove(output, removeError);
    }
}

void populateLegacyEllipseCarriers(dx_data& data, bool includeControls = true) {
    DRW_AppId app;
    app.name = "ELLIPSE_APP";
    data.appIds.push_back(app);
    DRW_Layer layer;
    layer.name = "ELLIPSE_META";
    data.layers.push_back(layer);
    const auto metadata = [](DRW_Entity& entity, const std::string& label,
                             const char* reference) {
        entity.layer = "ELLIPSE_META";
        entity.lineType = "CONTINUOUS";
        entity.extData.push_back(std::make_shared<DRW_Variant>(1001, "ELLIPSE_APP"));
        entity.extData.push_back(std::make_shared<DRW_Variant>(1000, label));
        entity.extData.push_back(std::make_shared<DRW_Variant>(1011, DRW_Coord(7, 8, 9)));
        entity.extData.push_back(std::make_shared<DRW_Variant>(1070, -7));
        entity.extData.push_back(std::make_shared<DRW_Variant>(1000, "ordered-tail"));
        entity.extData.push_back(std::make_shared<DRW_Variant>(1005, reference));
    };
    for (const bool paper : {false, true}) {
        auto* ellipse = new DRW_Ellipse;
        ellipse->handle = paper ? 0xA300u : 0xA200u;
        ellipse->space = paper ? DRW::PaperSpace : DRW::ModelSpace;
        ellipse->basePoint = paper ? DRW_Coord(110, 120, 130) : DRW_Coord(10, 20, 30);
        ellipse->secPoint = DRW_Coord(4, 0, 0);
        ellipse->extPoint = DRW_Coord(0, 0.6, 0.8);
        ellipse->ratio = 0.5;
        ellipse->staparam = paper ? 0.25 : 0;
        ellipse->endparam = paper ? 1.75 : 2 * std::acos(-1.0);
        ellipse->color = paper ? 4 : 3;
        metadata(*ellipse, paper ? "ellipse-paper" : "ellipse-model", paper ? "A300" : "A200");
        data.mBlock->ent.push_back(ellipse);
        if (includeControls) {
            auto* control = new DRW_Polyline;
            ellipse->toPolyline(control, 128);
            control->space = ellipse->space;
            control->handle = paper ? 0xA301u : 0xA201u;
            metadata(*control, paper ? "control-paper" : "control-model", paper ? "A301" : "A201");
            data.mBlock->ent.push_back(control);
        }
    }
    auto* next = new DRW_Line;
    next->handle = 0xA400u;
    next->secPoint = DRW_Coord(1, 2, 3);
    metadata(*next, "next-record", "A200");
    data.mBlock->ent.push_back(next);
}

bool verifyLegacyEllipseCarriers(const std::filesystem::path& path, bool includeControls = true) {
    dx_data decoded;
    dx_iface adapter;
    adapter.cData = &decoded;
    adapter.currentBlock = decoded.mBlock;
    const std::string fileName = path.string();
    dxfRW codec(fileName.c_str());
    const std::vector<const char*> labels = includeControls
        ? std::vector<const char*>{"ellipse-model", "control-model", "ellipse-paper", "control-paper", "next-record"}
        : std::vector<const char*>{"ellipse-model", "ellipse-paper", "next-record"};
    if (!codec.read(&adapter, false) || codec.getVersion() != DRW::AC1009
        || decoded.mBlock->ent.size() != labels.size())
        return false;
    std::uint32_t modelEllipseHandle = 0;
    auto current = decoded.mBlock->ent.cbegin();
    for (std::size_t index = 0; index < labels.size(); ++index) {
        const DRW_Entity* entity = *current++;
        if (!entity || entity->layer != "ELLIPSE_META" || entity->lineType != "CONTINUOUS"
            || entity->extData.size() != 6u)
            return false;
        const auto& xdata = entity->extData;
        const std::array<int, 6> codes{{1001, 1000, 1011, 1070, 1000, 1005}};
        for (std::size_t field = 0; field < codes.size(); ++field) {
            if (!xdata[field] || xdata[field]->code() != codes[field]) return false;
        }
        if (std::string(xdata[0]->c_str()) != "ELLIPSE_APP"
            || std::string(xdata[1]->c_str()) != labels[index]
            || xdata[2]->type() != DRW_Variant::COORD
            || xdata[2]->content.v->x != 7 || xdata[2]->content.v->y != 8
            || xdata[2]->content.v->z != 9 || xdata[3]->i_val() != -7
            || std::string(xdata[4]->c_str()) != "ordered-tail")
            return false;
        std::uint32_t reference = 0;
        const std::string handle = xdata[5]->c_str();
        const auto parsed = std::from_chars(handle.data(), handle.data() + handle.size(), reference, 16);
        if (parsed.ec != std::errc{} || parsed.ptr != handle.data() + handle.size()) return false;
        if (index == 0) modelEllipseHandle = entity->handle;
        const bool next = index + 1u == labels.size();
        if (reference != (next ? modelEllipseHandle : entity->handle)) return false;
        if (next) {
            if (entity->eType != DRW::LINE) return false;
            continue;
        }
        const bool paper = std::string(labels[index]).find("-paper") != std::string::npos;
        const auto* poly = dynamic_cast<const DRW_Polyline*>(entity);
        if (!poly || poly->space != (paper ? DRW::PaperSpace : DRW::ModelSpace)
            || poly->color != (paper ? 4 : 3)
            || poly->flags != (paper ? 8 : 9)
            || poly->vertlist.size() != (paper ? 32u : 128u)
            || poly->vertlist.front()->basePoint.z == 0)
            return false;
    }
    // Read literal R12 framing separately, without document re-parenting.
    std::ifstream stream(path, std::ios::binary);
    char prefix[22]{};
    stream.read(prefix, sizeof(prefix));
    const bool binary = std::string(prefix, sizeof(prefix)) == std::string("AutoCAD Binary DXF\r\n\032\0", 22);
    stream.clear();
    stream.seekg(binary ? 22 : 0);
    std::unique_ptr<dxfReader> tags;
    if (binary) tags = std::make_unique<dxfReaderBinaryR12>(&stream);
    else tags = std::make_unique<dxfReaderAscii>(&stream);
    bool poly = false;
    std::size_t parent = 0, paperFlags = 0, xdataParents = 0;
    int code = 0;
    while (tags->readRec(&code)) {
        if (code == 0) {
            const std::string kind = tags->getString();
            if (kind == "EOF") return parent == labels.size() - 1u
                && paperFlags == (includeControls ? 2u : 1u) && xdataParents == parent;
            if (kind == "ELLIPSE") return false;
            poly = kind == "POLYLINE";
            if (poly) ++parent;
        } else if (poly && code == 67) {
            if (tags->getInt32() != 1 || parent < (includeControls ? 3u : 2u)) return false;
            ++paperFlags;
        } else if (poly && code == 1001) {
            if (tags->getString() != "ELLIPSE_APP") return false;
            ++xdataParents;
        }
    }
    return false;
}

bool generateLegacyEllipseCarriers(const std::filesystem::path& path, bool binary) {
    dx_data source;
    populateLegacyEllipseCarriers(source);
    dx_iface adapter;
    adapter.cData = &source;
    adapter.currentBlock = source.mBlock;
    dxfRW codec(path.string().c_str());
    adapter.dxfW = &codec;
    // The direct codec controls above prove AC1018 ELLIPSE lowering into R12
    // POLYLINE carriers. Keep this process-level check focused on CLI import
    // and re-export of those R12 carriers; a generated AC1018 DIMSTYLE has
    // independent downgrade requirements outside this control.
    const bool written = codec.write(&adapter, DRW::AC1009, binary);
    adapter.dxfW = nullptr;
    return written;
}

void testLegacyEllipseCarrierTransfer(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto output = std::filesystem::temp_directory_path()
        / ("libdxfrw-r12-ellipse-carriers-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{output};
    for (const bool binary : {false, true}) {
        dx_data source;
        populateLegacyEllipseCarriers(source);
        auto* ellipse = static_cast<DRW_Ellipse*>(source.mBlock->ent.front());
        const DRW_Ellipse before(*ellipse);
        dx_iface adapter;
        adapter.cData = &source;
        adapter.currentBlock = source.mBlock;
        const std::string filename = output.string();
        dxfRW codec(filename.c_str());
        adapter.dxfW = &codec;
        t.expect(codec.write(&adapter, DRW::AC1009, binary), "R12 derived ellipse carrier export succeeds");
        t.expect(verifyLegacyEllipseCarriers(output), "R12 ellipse and ordinary POLYLINE retain space, ordered XDATA and identities");
        t.expect(ellipse->handle == before.handle && ellipse->eType == DRW::ELLIPSE
                     && ellipse->basePoint.z == before.basePoint.z && ellipse->secPoint.x == before.secPoint.x
                     && ellipse->extPoint.y == before.extPoint.y && ellipse->ratio == before.ratio
                     && ellipse->extData.size() == before.extData.size()
                     && std::string(ellipse->extData.back()->c_str()) == "A200",
                 "successful legacy derivation keeps the original ellipse caller state");
        t.expect(codec.remapEntityHandle(0xA200u) != 0xA200u,
                 "R12 derived parent captures the original ellipse source identity");
        adapter.dxfW = nullptr;

        for (int unsupported = 0; unsupported < 15; ++unsupported) {
            dx_data bad;
            // Keep rollback/reuse scoped to derived parents. Unrelated ordinary
            // POLYLINE caller-state rollback is a separate file-level issue.
            populateLegacyEllipseCarriers(bad, false);
            auto* invalid = static_cast<DRW_Ellipse*>(bad.mBlock->ent.front());
            const DRW_Ellipse clean(*invalid);
            switch (unsupported) {
            case 0: invalid->appData.push_back({{102, std::string("{META")}, {102, std::string("}")}}); break;
            case 1: invalid->reactorHandles = {0xDEADu}; break;
            case 2: invalid->xDictHandle = 0xBEEFu; break;
            case 3: invalid->numProxyGraph = 5; invalid->proxyGraphics = "stale"; break;
            case 4: invalid->material = 0x123u; break;
            case 5: invalid->plotStyle = 0x124; break;
            case 6: invalid->fullVisualStyleHandle = 0x125u; break;
            case 7: invalid->faceVisualStyleHandle = 0x126u; break;
            case 8: invalid->edgeVisualStyleHandle = 0x127u; break;
            case 9: invalid->shadowHandle = 0x128u; break;
            case 10: invalid->hasDataStorageRecord = true; invalid->dataStorageData = {1, 2}; break;
            case 11: invalid->setHasDataStorageBinaryData(true); break;
            case 12: invalid->proxyGraphics = "stale"; break;
            case 13: invalid->setDwgAcDbColorHandle(true, 0x129u); break;
            case 14: invalid->dataStorageHandleKey = "orphan"; invalid->dataStorageData = {3, 4}; break;
            }
            { std::ofstream previous(output); previous << "ellipse destination\n"; }
            dx_iface rejecting;
            rejecting.cData = &bad;
            rejecting.currentBlock = bad.mBlock;
            dxfRW retry(filename.c_str());
            rejecting.dxfW = &retry;
            t.expect(!retry.write(&rejecting, DRW::AC1009, binary), "R12 ellipse rejects unsupported carriers/resources explicitly");
            t.expect(retry.getLastDiagnostic().code == "ellipse-r12-carrier",
                     "unsupported ellipse carrier has a bounded observable diagnostic");
            std::ifstream bytes(output, std::ios::binary);
            t.expect(std::string(std::istreambuf_iterator<char>(bytes), {}) == "ellipse destination\n"
                         && invalid->handle == clean.handle && invalid->ratio == clean.ratio
                         && retry.remapEntityHandle(clean.handle) == clean.handle,
                     "rejected R12 derivation preserves destination, caller identity and source map");
            bytes.close();
            *invalid = clean;
            t.expect(retry.write(&rejecting, DRW::AC1009, binary) && verifyLegacyEllipseCarriers(output, false),
                     "same writer succeeds after removing only the unsupported carrier");
            rejecting.dxfW = nullptr;
        }
        dx_data bad;
        populateLegacyEllipseCarriers(bad, false);
        auto* invalid = static_cast<DRW_Ellipse*>(bad.mBlock->ent.front());
        invalid->extData[3] = std::make_shared<DRW_Variant>(1070, 70001);
        { std::ofstream previous(output); previous << "ellipse metadata destination\n"; }
        dx_iface rejecting;
        rejecting.cData = &bad;
        rejecting.currentBlock = bad.mBlock;
        dxfRW retry(filename.c_str());
        rejecting.dxfW = &retry;
        t.expect(!retry.write(&rejecting, DRW::AC1009, binary), "late derived ellipse XDATA error rejects atomically");
        std::ifstream bytes(output, std::ios::binary);
        t.expect(std::string(std::istreambuf_iterator<char>(bytes), {}) == "ellipse metadata destination\n"
                     && invalid->handle == 0xA200u && invalid->extData[3]->i_val() == 70001
                     && retry.remapEntityHandle(0xA200u) == 0xA200u,
                 "derived parent metadata failure rolls back identity and preserves caller/destination");
        bytes.close();
        invalid->extData[3] = std::make_shared<DRW_Variant>(1070, -7);
        t.expect(retry.write(&rejecting, DRW::AC1009, binary) && verifyLegacyEllipseCarriers(output, false),
                 "R12 derivation supports failed-then-valid metadata reuse");
        rejecting.dxfW = nullptr;
    }
}

// RAY/XLINE directions are WCS vectors, not second points. Their DXF fields
// must be unit vectors even when callers supply finite non-unit magnitudes.
void testInfiniteLineDirections(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto output = std::filesystem::temp_directory_path()
        / ("libdxfrw-directions-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{output};
    const std::string filename = output.string();
    const auto contents = [&output]() {
        std::ifstream stream(output, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    class DirectionInterface final : public dx_iface {
    public:
        explicit DirectionInterface(dx_data& data, bool xline) : isXline(xline) {
            cData = &data;
            currentBlock = data.mBlock;
            ray.basePoint = xLine.basePoint = {11, 12, 13};
            ray.layer = xLine.layer = "0";
            suffix.basePoint = {21, 22, 23};
            suffix.secPoint = {31, 32, 33};
            suffix.handle = 0xA200u;
        }
        DRW_Line& entity() { return isXline ? static_cast<DRW_Line&>(xLine) : ray; }
        void writeEntities() override {
            callbackVisited = true;
            before = dxfW->highWaterHandle();
            recordWritten = isXline ? dxfW->writeXline(&xLine) : dxfW->writeRay(&ray);
            after = dxfW->highWaterHandle();
            suffixWritten = dxfW->writeLine(&suffix);
            afterSuffix = dxfW->highWaterHandle();
        }
        DRW_Ray ray;
        DRW_Xline xLine;
        DRW_Line suffix;
        bool isXline, callbackVisited {false}, recordWritten {false}, suffixWritten {false};
        std::uint32_t before {0}, after {0}, afterSuffix {0};
    };
    const double maximum = (std::numeric_limits<double>::max)();
    const double denormal = std::numeric_limits<double>::denorm_min();
    const double tiny = (std::numeric_limits<double>::min)();
    const double inv3 = 1.0 / std::sqrt(3.0);
    const double inv21 = 1.0 / std::sqrt(21.0);
    const double inv5 = 1.0 / std::sqrt(5.0);
    struct DirectionCase { DRW_Coord input, expected; };
    // Analytic expected vectors avoid overflow-prone peer factory normalization.
    const DirectionCase positives[] = {
        {{3, 4, 0}, {.6, .8, 0}}, {{0, .6, .8}, {0, .6, .8}},
        {{maximum, maximum, maximum}, {inv3, inv3, inv3}},
        {{denormal, 0, 0}, {1, 0, 0}},
        {{denormal, -denormal, denormal}, {inv3, -inv3, inv3}},
        {{maximum, -maximum / 2, maximum / 4}, {4 * inv21, -2 * inv21, inv21}},
        {{-2, 0, 0}, {-1, 0, 0}}, {{-0.0, 0, -1}, {-0.0, 0, -1}},
        {{maximum, 0, 0}, {1, 0, 0}}, {{0, 0, denormal}, {0, 0, 1}},
        {{1, 0, 0}, {1, 0, 0}}, {{tiny, tiny / 2, 0}, {2 * inv5, inv5, 0}}
    };
    const auto equalComponent = [](double actual, double expected) {
        return (std::isnan(actual) && std::isnan(expected))
            || (actual == expected && (actual != 0 || std::signbit(actual) == std::signbit(expected)));
    };
    const auto unchangedDirection = [&equalComponent](const DRW_Coord& actual, const DRW_Coord& input) {
        return equalComponent(actual.x, input.x) && equalComponent(actual.y, input.y)
            && equalComponent(actual.z, input.z);
    };
    const auto verifyOutput = [&t, &output](bool xline, const DRW_Coord& expected,
                                          double anchorZ, bool binary) {
        dx_data data;
        FixtureInterface reader;
        t.expect(reader.fileImport(output.string(), &data, false), "direction output imports normally");
        t.expect(data.mBlock->ent.size() == 2u, "direction record and following LINE are both retained");
        if (data.mBlock->ent.size() != 2u) return;
        const auto* direction = dynamic_cast<const DRW_Line*>(data.mBlock->ent.front());
        const auto* suffix = dynamic_cast<const DRW_Line*>(data.mBlock->ent.back());
        t.expect(direction && direction->eType == (xline ? DRW::XLINE : DRW::RAY)
                     && direction->basePoint.x == 11 && direction->basePoint.y == 12
                     && direction->basePoint.z == anchorZ,
                 "direction record preserves its WCS anchor and entity type");
        if (direction) {
            const DRW_Coord& actual = direction->secPoint;
            t.expect(std::isfinite(actual.x) && std::isfinite(actual.y) && std::isfinite(actual.z)
                         && std::abs(actual.x - expected.x) < 2e-14
                         && std::abs(actual.y - expected.y) < 2e-14
                         && std::abs(actual.z - expected.z) < 2e-14
                         && std::abs(actual.x * actual.x + actual.y * actual.y
                                     + actual.z * actual.z - 1) < 4e-14,
                     "finite accepted direction serializes to its analytic signed unit vector");
        }
        t.expect(suffix && suffix->eType == DRW::LINE && suffix->basePoint.x == 21
                     && suffix->secPoint.z == 33, "following LINE coordinates are not normalized");
        std::vector<TableOwnerRecord> records;
        t.expect(readTableOwnerRecords(output, binary, records, true),
                 "direction output frames through EOF with literal coordinate presence retained");
        const auto record = std::find_if(records.begin(), records.end(), [xline](const auto& item) {
            return item.kind == (xline ? "XLINE" : "RAY");
        });
        const bool writesZ = anchorZ != 0 || expected.z != 0;
        t.expect(record != records.end() && hasGroup(record->groups, 30) == writesZ
                     && hasGroup(record->groups, 31) == writesZ,
                 "planar zero-Z omission and nonplanar explicit-Z positive use actual raw tags");
    };
    for (const DRW::Version version : {DRW::AC1015, DRW::AC1024, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            for (const bool xline : {false, true}) {
                for (const auto& value : positives) {
                    dx_data data;
                    DirectionInterface adapter(data, xline);
                    adapter.entity().secPoint = value.input;
                    const double anchorZ = value.input.z == 0 ? 0 : 13;
                    adapter.entity().basePoint.z = anchorZ;
                    adapter.entity().handle = 0xA100u;
                    dxfRW writer(filename.c_str());
                    adapter.dxfW = &writer;
                    t.expect(writer.write(&adapter, version, binary) && adapter.callbackVisited && adapter.recordWritten
                                 && adapter.suffixWritten,
                             "finite nonzero API direction writes across DXF revisions and encodings");
                    t.expect(unchangedDirection(adapter.entity().secPoint, value.input)
                                 && adapter.entity().basePoint.x == 11 && adapter.entity().basePoint.z == anchorZ
                                 && adapter.entity().layer == "0",
                             "normalization never edits caller geometry or metadata");
                    adapter.dxfW = nullptr;
                    verifyOutput(xline, value.expected, anchorZ, binary);
                }
            }
        }
    }
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    const DRW_Coord negatives[] = {
        {0, 0, 0}, {-0.0, 0, -0.0}, {nan, 1, 2}, {1, nan, 2}, {1, 2, nan},
        {inf, 1, 2}, {1, -inf, 2}, {1, 2, inf}
    };
    for (const bool binary : {false, true}) {
        for (const bool xline : {false, true}) {
            // Keep tolerant reading separate from the stricter writer contract.
            // Author tags directly so the writer under test cannot sanitize them.
            {
                std::ofstream stream(output, std::ios::binary | std::ios::trunc);
                if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
                std::unique_ptr<dxfWriter> tags;
                if (binary) tags = std::make_unique<dxfWriterBinary>(&stream);
                else tags = std::make_unique<dxfWriterAscii>(&stream);
                tags->setVersion("AC1024", true);
                tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
                tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1024");
                tags->writeString(0, "ENDSEC"); tags->writeString(0, "SECTION");
                tags->writeString(2, "ENTITIES"); tags->writeString(0, xline ? "XLINE" : "RAY");
                tags->writeString(8, "0"); tags->writeDouble(10, 11); tags->writeDouble(20, 12);
                tags->writeDouble(30, 13); tags->writeDouble(11, 0); tags->writeDouble(21, 0);
                tags->writeDouble(31, 0); tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
                t.expect(!tags->hasWriteError(), "literal zero direction control writes its raw tags");
            }
            dx_data tolerantData;
            FixtureInterface tolerantReader;
            t.expect(tolerantReader.fileImport(output.string(), &tolerantData, false)
                         && tolerantData.mBlock->ent.size() == 1u,
                     "existing tolerant reader still accepts a literal zero direction");
            if (!tolerantData.mBlock->ent.empty()) {
                const auto* direction = dynamic_cast<const DRW_Line*>(tolerantData.mBlock->ent.front());
                t.expect(direction && direction->eType == (xline ? DRW::XLINE : DRW::RAY)
                             && direction->secPoint.x == 0 && direction->secPoint.y == 0 && direction->secPoint.z == 0,
                         "tolerant reading preserves the literal zero rather than inventing a direction");
            }
            for (const std::uint32_t handle : {0u, 0xA100u}) {
                for (const DRW_Coord& input : negatives) {
                    dx_data data;
                    DirectionInterface adapter(data, xline);
                    adapter.entity().secPoint = input;
                    adapter.entity().handle = handle;
                    dxfRW writer(filename.c_str());
                    adapter.dxfW = &writer;
                    t.expect(writer.reserveHandle(0xD000u), "direction test reserves an allocator control");
                    writer.setHandleRemap({{0xE100u, 0xE101u}});
                    { std::ofstream original(output, std::ios::binary); original << "direction destination\n"; }
                    t.expect(!writer.write(&adapter, DRW::AC1024, binary) && adapter.callbackVisited && !adapter.recordWritten
                                 && !adapter.suffixWritten,
                             "zero and nonfinite directions reject and latch suffix writes");
                    t.expect(adapter.before > 0 && adapter.before == adapter.after && adapter.after == adapter.afterSuffix
                                 && adapter.entity().handle == handle && adapter.suffix.handle == 0xA200u
                                 && unchangedDirection(adapter.entity().secPoint, input),
                             "direction rejection precedes identity allocation and caller mutation");
                    t.expect(contents() == "direction destination\n"
                                 && writer.remapHandle(0xE100u) == 0xE101u
                                 && writer.getWritingContext()->sourceHandleToMintedMap.empty()
                                 && writer.getWritingContext()->writtenSourceEntityHandles.empty(),
                             "direction rejection preserves destination and persistent remaps without derived maps");
                    adapter.entity().secPoint = {3, 4, 0};
                    t.expect(writer.write(&adapter, DRW::AC1024, binary) && adapter.recordWritten
                                 && adapter.suffixWritten,
                             "correcting only direction permits same-writer same-model retry");
                    t.expect(unchangedDirection(adapter.entity().secPoint, {3, 4, 0}),
                             "retry normalization retains caller nonunit direction");
                    adapter.dxfW = nullptr;
                    verifyOutput(xline, {.6, .8, 0}, 13, binary);
                }
            }
        }
    }
}

void testAsciiOnlySymbolCasing(TestContext& t) {
    // Two-, three- and four-byte UTF-8 sequences must reach the codec intact.
    const std::string suffix = "_\xC2\xA2_\xC3\xA9_\xCE\xA9_\xE2\x82\xAC_\xE4\xB8\xAD_\xF0\x9F\x98\x80";
    const std::string input = "abcdefghijklmnopqrstuvwxyz_09_.Z" + suffix;
    const std::string expected = "ABCDEFGHIJKLMNOPQRSTUVWXYZ_09_.Z" + suffix;
    for (const bool binary : {false, true}) {
        for (const char* version : {"AC1009", "AC1021"}) {
            std::ostringstream actualBytes, expectedBytes;
            std::unique_ptr<dxfWriter> actual, reference;
            if (binary) {
                actual = std::make_unique<dxfWriterBinary>(&actualBytes);
                reference = std::make_unique<dxfWriterBinary>(&expectedBytes);
            } else {
                actual = std::make_unique<dxfWriterAscii>(&actualBytes);
                reference = std::make_unique<dxfWriterAscii>(&expectedBytes);
            }
            actual->setVersion(version, true);
            reference->setVersion(version, true);
            t.expect(actual->writeUtf8Caps(2, input)
                         && reference->writeUtf8String(2, expected)
                         && actualBytes.str() == expectedBytes.str(),
                     "legacy caps changes only ASCII before either target codec");
            t.expect(input == "abcdefghijklmnopqrstuvwxyz_09_.Z" + suffix,
                     "UTF-8 capitalization never edits the caller's string");
            if (std::string(version) == "AC1021")
                t.expect(actualBytes.str().find(expected) != std::string::npos,
                         "modern output contains the exact valid UTF-8 byte sequence");
        }
    }
    std::ostringstream hexBytes;
    dxfWriterBinary hex(&hexBytes);
    const std::string hexExpected("\x36\x01\x08\xAB\xCD\xEF\x01\x23\x45\x67\x89", 11);
    t.expect(hex.writeString(310, "abcdef0123456789")
                 && hexBytes.str() == hexExpected,
             "binary hex digits retain deterministic ASCII case acceptance");
    std::string lowerKeywords =
        "0\nsection\n2\nheader\n9\n$ACADVER\n1\nAC1021\n0\nendsec\n"
        "0\nsection\n2\nentities\n0\nline\n8\n0\n10\n1\n20\n2\n"
        "11\n3\n21\n4\n0\nendsec\n0\neof\n";
    const std::string originalKeywords(lowerKeywords);
    FixtureInterface keywordReader;
    dx_data keywordData;
    keywordReader.attach(&keywordData);
    dxfRW keywordCodec("unused-ascii-casing.dxf");
    t.expect(keywordCodec.readAscii(&keywordReader, false, lowerKeywords)
                 && keywordData.mBlock->ent.size() == 1
                 && keywordData.mBlock->ent.front()->eType == DRW::LINE
                 && lowerKeywords == originalKeywords,
             "ASCII keyword comparison and entity dispatch ignore process CTYPE");

    class CasingInterface final : public dx_iface {
    public:
        void writeEntities() override {
            const std::string lower = "\xC3\xA9", upper = "\xC3\x89";
            const auto firstStyle = dxfW->getTextStyleHandle("MIX_" + lower);
            const auto secondStyle = dxfW->getTextStyleHandle("MIX_" + upper);
            const auto firstBlock = dxfW->getBlockRecordHandleToWrite("MIX_" + lower);
            const auto secondBlock = dxfW->getBlockRecordHandleToWrite("MIX_" + upper);
            lookups = firstStyle != 0 && secondStyle != 0 && firstStyle != secondStyle
                && firstBlock != 0 && secondBlock != 0 && firstBlock != secondBlock;
            DRW_Text text;
            text.text = "case sentinel";
            text.style = "MIX_" + lower;
            text.height = 1.0;
            DRW_Insert insert;
            insert.name = "MIX_" + upper;
            writes = dxfW->writeText(&text) && dxfW->writeInsert(&insert);
            sourceStrings = text.style == "MIX_" + lower && insert.name == "MIX_" + upper;
        }
        bool lookups {false};
        bool writes {false};
        bool sourceStrings {false};
    };
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-ascii-casing-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        dx_data data;
        DRW_LType canonicalLineType;
        canonicalLineType.name = "continuous";
        data.lineTypes.push_back(canonicalLineType);
        for (const char* ending : {"\xC3\xA9", "\xC3\x89"}) {
            DRW_Textstyle style;
            style.name = std::string("mix_") + ending;
            style.font = "CustomFont.ttf";
            data.textStyles.push_back(style);
            auto block = std::make_unique<dx_ifaceBlock>();
            block->name = style.name;
            data.blocks.push_back(block.release());
        }
        CasingInterface adapter;
        t.expect(adapter.fileExport(path.string(), DRW::AC1021, binary, &data, false)
                     && adapter.lookups && adapter.writes && adapter.sourceStrings,
                 "typed STYLE/BLOCK lookups fold ASCII without merging non-ASCII names");
        auto block = data.blocks.begin();
        for (const DRW_Textstyle& style : data.textStyles) {
            t.expect(style.name == (*block)->name && style.name.substr(0, 4) == "mix_"
                         && style.font == "CustomFont.ttf",
                     "typed writer retains source symbol and modern font spelling");
            ++block;
        }
        FixtureInterface reader;
        dx_data imported;
        t.expect(reader.fileImport(path.string(), &imported, false),
                 "mixed-case UTF-8 typed output reads without recovery");
        std::size_t found = 0;
        for (const DRW_Textstyle& style : imported.textStyles) {
            if (style.name == "mix_\xC3\xA9" || style.name == "mix_\xC3\x89") {
                ++found;
                t.expect(style.font == "CustomFont.ttf",
                         "modern STYLE filename keeps its original case");
            }
        }
        t.expect(found == 2, "distinct non-ASCII source names survive typed round trip");
        std::size_t continuous = 0;
        for (const DRW_LType& item : imported.lineTypes) {
            if (item.name == "Continuous" || item.name == "CONTINUOUS" || item.name == "continuous")
                ++continuous;
        }
        t.expect(continuous == 1 && data.lineTypes.front().name == "continuous",
                 "default LTYPE comparison does not duplicate or rename the source record");
        std::error_code error;
        std::filesystem::remove(path, error);

        dx_data legacy;
        DRW_Textstyle style;
        style.name = "MixStyle";
        style.font = "CustomFont.ttf";
        style.bigFont = "BigFont.shx";
        legacy.textStyles.push_back(style);
        FixtureInterface legacyWriter;
        t.expect(legacyWriter.fileExport(path.string(), DRW::AC1009, binary, &legacy, false),
                 "R12 STYLE capitalization compatibility control writes");
        FixtureInterface legacyReader;
        dx_data legacyRead;
        t.expect(legacyReader.fileImport(path.string(), &legacyRead, false),
                 "R12 STYLE capitalization compatibility control reads");
        bool legacyFound = false;
        for (const DRW_Textstyle& item : legacyRead.textStyles) {
            if (item.name == "MIXSTYLE")
                legacyFound = item.font == "CUSTOMFONT.TTF" && item.bigFont == "BIGFONT.SHX";
        }
        t.expect(legacyFound && legacy.textStyles.front().name == "MixStyle"
                     && legacy.textStyles.front().font == "CustomFont.ttf"
                     && legacy.textStyles.front().bigFont == "BigFont.shx",
                 "R12 paths keep legacy ASCII caps without mutating caller fields");
        std::filesystem::remove(path, error);
    }
}

void testDxfConsumerFinalization(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-finalize-" + std::to_string(nonce));
    std::filesystem::create_directory(directory);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
    } cleanup{directory};
    const auto contents = [](const std::filesystem::path& path) {
        std::ifstream stream(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    const auto temporaryCount = [](const std::filesystem::path& path) {
        std::size_t count = 0;
        for (const auto& entry : std::filesystem::directory_iterator(path))
            if (entry.path().filename().string().find(".libdxfrw-") != std::string::npos)
                ++count;
        return count;
    };
    class FinalizeInterface final : public dx_iface {
    public:
        enum class Mode {
            Accept, Reject, StandardThrow, UnknownThrow, LateRecord, Allocate,
            Reserve, Ambiguous, Classes, RawSections, RootEntries, NamedDicts,
            Groups, Remap, SourceBlocks, CanonicalLTypes, Bind, Nested, NestedLateSetup
        };
        FinalizeInterface(dx_data& data, TestContext& context)
            : test(context) {
            cData = &data;
            currentBlock = data.mBlock;
        }
        void writeEntities() override {
            // The finalizer runs after this borrowed record has expired. It
            // must never restore it during rejection/exception cleanup.
            {
                DRW_Line prefix;
                prefix.handle = 0xB100u;
                prefix.parentHandle = unresolvedOwner ? 0xDEADu : 0;
                prefix.secPoint = {1, 2, 3};
                prefixResult = dxfW->writeLine(&prefix);
                test.expect(prefix.handle == 0xB100u,
                            "successful prefix retains its caller source handle");
                prefixHandle = dxfW->remapEntityHandle(0xB100u);
            }
            prefixExpired = true;
            if (earlyFailure)
                test.expect(!dxfW->writeLine(nullptr), "early invalid record latches write failure");
        }
        bool finalizeDxfWrite() override {
            ++calls;
            test.expect(prefixExpired && prefixResult
                            && dxfW->remapEntityHandle(0xB100u) == prefixHandle,
                        "finalizer inspects completed results after stack-local prefix expiry");
            if (!finalPath.empty()) {
                std::ifstream destination(finalPath, std::ios::binary);
                const std::string bytes(std::istreambuf_iterator<char>(destination), {});
                test.expect(std::filesystem::exists(finalPath) == destinationExisted
                                && (!destinationExisted || bytes == "finalize sentinel\n"),
                            "consumer finalization precedes destination publication");
                const std::string prefix = finalPath.filename().string() + ".libdxfrw-";
                std::size_t pending = 0;
                for (const auto& entry : std::filesystem::directory_iterator(finalPath.parent_path())) {
                    if (entry.path().filename().string().find(prefix) != 0) continue;
                    ++pending;
                    FixtureInterface reader;
                    dx_data decoded;
                    reader.attach(&decoded);
                    const std::string pendingName = entry.path().string();
                    dxfRW pendingReader(pendingName.c_str());
                    test.expect(pendingReader.read(&reader, false)
                                    && decoded.mBlock->ent.size() == 1u,
                                "consumer sees a flushed complete readable temporary before commit");
                }
                test.expect(pending == 1, "finalization owns exactly one unpublished temporary");
            }
            const auto before = dxfW->highWaterHandle();
            switch (mode) {
            case Mode::Reject: return false;
            case Mode::StandardThrow: throw std::runtime_error("finalize standard exception");
            case Mode::UnknownThrow: throw 7;
            case Mode::LateRecord: {
                DRW_Line late;
                late.handle = 0xB200u;
                test.expect(!dxfW->writeLine(&late) && late.handle == 0xB200u,
                            "finalizer rejects record emission without caller mutation");
                break;
            }
            case Mode::Allocate:
                test.expect(dxfW->allocHandle() == 0, "finalizer cannot advance HANDSEED by allocating");
                break;
            case Mode::Reserve:
                test.expect(!dxfW->reserveHandle((std::numeric_limits<std::uint32_t>::max)()),
                            "finalizer rejects even an overflowing reservation before generation mutation");
                break;
            case Mode::Ambiguous: {
                const auto count = dxfW->getWritingContext()->ambiguousSourceHandles.size();
                dxfW->markSourceHandleAmbiguous(0xB100u);
                test.expect(dxfW->getWritingContext()->ambiguousSourceHandles.size() == count
                                && dxfW->remapEntityHandle(0xB100u) == prefixHandle,
                            "finalizer cannot mark an emitted source identity ambiguous");
                break;
            }
            case Mode::Classes: {
                DRW_Class value;
                test.expect(dxfRW::dxfClassForRecordName("SUN", value), "known CLASS control exists");
                dxfW->setDxfClasses({value});
                break;
            }
            case Mode::RawSections: {
                DRW_RawDxfSection value;
                value.m_name = "FINALIZE_SECTION";
                value.m_version = DRW::AC1027;
                value.m_groups = {{0, std::string("FINALIZE_RECORD")}};
                dxfW->setRawDxfSections({value});
                break;
            }
            case Mode::RootEntries: dxfW->setRootDictEntries({{"FINALIZE_DICT", "F100"}}); break;
            case Mode::NamedDicts: {
                DRW_Dictionary value;
                value.handle = 0xF100u;
                value.parentHandle = 0xCu;
                dxfW->setNamedDictObjects({value});
                break;
            }
            case Mode::Groups: {
                DRW_Group value;
                value.name = "FINALIZE_GROUP";
                value.m_entityHandles = {0xB100u};
                dxfW->setGroups({value});
                break;
            }
            case Mode::Remap:
                dxfW->setHandleRemap({{0xE100u, 0xE102u}});
                test.expect(dxfW->remapHandle(0xE100u) == 0xE101u,
                            "finalizer leaves caller's explicit remaps unchanged");
                break;
            case Mode::SourceBlocks: {
                DRW_Block_Record value;
                value.handle = 0xF200u;
                value.name = "FINALIZE_BLOCK";
                dxfW->setSourceBlockRecords({value}, true);
                break;
            }
            case Mode::CanonicalLTypes: {
                DRW_LType value;
                value.name = "CONTINUOUS";
                value.desc = "late metadata";
                dxfW->setCanonicalLineTypeMetadata({value});
                break;
            }
            case Mode::Bind:
                test.expect(dxfW->preallocateEntityHandle(0xB200u) == 0
                                && !dxfW->bindSourceEntityHandle(0xB200u, 0xF300u),
                            "finalizer cannot preallocate or bind a source entity");
                break;
            case Mode::Nested:
            case Mode::NestedLateSetup: {
                const auto diagnostic = dxfW->getLastDiagnostic();
                std::string content = "0\nEOF\n";
                test.expect(!dxfW->write(this, DRW::AC1027, false)
                                && !dxfW->read(this, false)
                                && !dxfW->readAscii(this, false, content)
                                && dxfW->getError() == DRW::BAD_NONE
                                && dxfW->getLastDiagnostic().code == diagnostic.code,
                            "same-facade nested whole operations cannot disturb finalization");
                dx_data otherData;
                FinalizeInterface other(otherData, test);
                dxfRW otherWriter(otherFile.c_str());
                other.dxfW = &otherWriter;
                test.expect(otherWriter.write(&other, DRW::AC1027, false) && other.calls == 1,
                            "a different facade may complete inside finalization");
                other.dxfW = nullptr;
                if (mode == Mode::NestedLateSetup)
                    test.expect(dxfW->allocHandle() == 0,
                                "rejected nested operations cannot reopen the finalization phase");
                break;
            }
            case Mode::Accept: break;
            }
            test.expect(dxfW->highWaterHandle() == before,
                        "finalizer never advances completed output's handle high-water mark");
            return true; // A forbidden mutation must still veto publication.
        }
        TestContext& test;
        Mode mode {Mode::Accept};
        int calls {0};
        bool earlyFailure {false}, unresolvedOwner {false};
        bool prefixResult {false}, prefixExpired {false};
        std::uint32_t prefixHandle {0};
        std::string otherFile;
        std::filesystem::path finalPath;
        bool destinationExisted {false};
    };
    using Mode = FinalizeInterface::Mode;
    const auto prepare = [&t](dxfRW& writer) {
        t.expect(writer.reserveHandle(0xE200u), "between-operation reservation is still accepted");
        writer.setHandleRemap({{0xE100u, 0xE101u}});
    };
    const auto emptyResults = [](dxfRW& writer) {
        const auto& state = *writer.getWritingContext();
        return state.sourceHandleToMintedMap.empty() && state.writtenSourceEntityHandles.empty()
            && state.ambiguousSourceHandles.empty() && state.lineTypesMap.empty();
    };
    const auto target = directory / "finalize.dxf";
    const std::string filename = target.string();
    for (const auto version : {DRW::AC1009, DRW::AC1027}) {
        for (const bool binary : {false, true}) {
            for (const bool existing : {false, true}) {
                for (const auto mode : {Mode::Accept, Mode::Reject, Mode::StandardThrow,
                                        Mode::UnknownThrow, Mode::LateRecord, Mode::Nested,
                                        Mode::NestedLateSetup}) {
                    std::error_code error;
                    std::filesystem::remove(target, error);
                    if (existing) { std::ofstream seed(target, std::ios::binary); seed << "finalize sentinel\n"; }
                    dx_data data;
                    FinalizeInterface adapter(data, t);
                    adapter.mode = mode;
                    adapter.finalPath = target;
                    adapter.destinationExisted = existing;
                    adapter.otherFile = (directory / "nested.dxf").string();
                    dxfRW writer(filename.c_str());
                    adapter.dxfW = &writer;
                    prepare(writer);
                    const bool accepted = mode == Mode::Accept || mode == Mode::Nested;
                    t.expect(writer.write(&adapter, version, binary) == accepted && adapter.calls == 1,
                             "DXF finalizer runs exactly once across revisions and encodings");
                    if (!accepted) {
                        const auto diagnostic = writer.getLastDiagnostic();
                        const bool throwing = mode == Mode::StandardThrow || mode == Mode::UnknownThrow;
                        t.expect(writer.getError() == DRW::BAD_OPEN && emptyResults(writer)
                                     && diagnostic.phase == DRW::OperationPhase::Callback
                                     && diagnostic.cause == (throwing ? DRW::OperationCause::CallbackException
                                                                      : DRW::OperationCause::WriteFailure)
                                     && diagnostic.code == (throwing ? "callback-exception" : "dxf-finalize-rejected"),
                                 "veto/exception keeps the first structured cause and clears derived identities");
                        t.expect(existing ? contents(target) == "finalize sentinel\n"
                                          : !std::filesystem::exists(target),
                                 "consumer rejection preserves every destination byte or creates no destination");
                        adapter.mode = Mode::Accept;
                        adapter.finalPath.clear(); // Retry has its own already-checked pre-commit boundary.
                        prepare(writer);
                        t.expect(writer.write(&adapter, version, binary) && adapter.calls == 2
                                     && writer.getError() == DRW::BAD_NONE,
                                 "same writer retries from pristine stack-local source identities after finalization failure");
                    }
                    t.expect(temporaryCount(directory) == 0, "finalization leaves no transaction temporary");
                    adapter.dxfW = nullptr;
                }
            }
            // Existing adapters inherit the no-op acceptance callback.
            dx_data legacyData;
            FixtureInterface legacy;
            legacy.attach(&legacyData);
            dxfRW writer(filename.c_str());
            legacy.dxfW = &writer;
            t.expect(writer.write(&legacy, version, binary), "adapter without finalizer override retains old behavior");
            legacy.dxfW = nullptr;
            dx_data earlyData;
            FinalizeInterface early(earlyData, t);
            early.earlyFailure = true;
            dxfRW earlyWriter(filename.c_str());
            early.dxfW = &earlyWriter;
            t.expect(!earlyWriter.write(&early, version, binary) && early.calls == 0,
                     "R12 and modern earlier record failures invoke no finalizer");
            early.dxfW = nullptr;
        }
    }
    for (const bool binary : {false, true}) {
        for (const auto mode : {Mode::Allocate, Mode::Reserve, Mode::Ambiguous, Mode::Classes,
                                Mode::RawSections, Mode::RootEntries, Mode::NamedDicts, Mode::Groups,
                                Mode::Remap, Mode::SourceBlocks, Mode::CanonicalLTypes, Mode::Bind}) {
            dx_data data;
            FinalizeInterface adapter(data, t);
            adapter.mode = mode;
            dxfRW writer(filename.c_str());
            adapter.dxfW = &writer;
            prepare(writer);
            { std::ofstream seed(target, std::ios::binary); seed << "setup sentinel\n"; }
            t.expect(!writer.write(&adapter, DRW::AC1027, binary) && adapter.calls == 1
                         && writer.getLastDiagnostic().code == "dxf-finalize-rejected"
                         && contents(target) == "setup sentinel\n" && emptyResults(writer),
                     "each finalizer-only setup mutation latches rejection even when callback returns true");
            adapter.mode = Mode::Accept;
            prepare(writer);
            t.expect(writer.write(&adapter, DRW::AC1027, binary) && adapter.calls == 2,
                     "forbidden finalizer setup does not poison retry or reservation generations");
            const std::string retried = contents(target);
            dx_data freshData;
            FinalizeInterface fresh(freshData, t);
            dxfRW freshWriter(filename.c_str());
            fresh.dxfW = &freshWriter;
            prepare(freshWriter);
            t.expect(freshWriter.write(&fresh, DRW::AC1027, binary) && contents(target) == retried,
                     "rejected finalizer registrations leave pristine retry byte-identical to fresh writer");
            fresh.dxfW = nullptr;
            adapter.dxfW = nullptr;
            t.expect(temporaryCount(directory) == 0, "late setup rejection/retry cleans its temporary");
        }
        for (const bool structured : {false, true}) {
            dx_data data;
            FinalizeInterface adapter(data, t);
            adapter.earlyFailure = !structured;
            adapter.unresolvedOwner = structured;
            dxfRW writer(filename.c_str());
            adapter.dxfW = &writer;
            if (structured) writer.setSourceBlockRecords({}, true);
            t.expect(!writer.write(&adapter, DRW::AC1027, binary) && adapter.calls == 0,
                     "earlier emission failure never invokes consumer finalization");
            if (structured)
                t.expect(writer.getLastDiagnostic().code == "unresolved-block-owner",
                         "skipping finalization preserves the first earlier diagnostic");
            adapter.dxfW = nullptr;
        }
        const auto commitTarget = directory / "destination-directory";
        std::filesystem::create_directory(commitTarget);
        dx_data data;
        FinalizeInterface adapter(data, t);
        const std::string commitName = commitTarget.string();
        dxfRW writer(commitName.c_str());
        adapter.dxfW = &writer;
        t.expect(!writer.write(&adapter, DRW::AC1027, binary) && adapter.calls == 1
                     && writer.getLastDiagnostic().phase == DRW::OperationPhase::Commit
                     && writer.getLastDiagnostic().code == "commit-failure" && emptyResults(writer)
                     && std::filesystem::is_directory(commitTarget) && temporaryCount(directory) == 0,
                 "consumer acceptance does not override a later publication failure");
        std::error_code error;
        t.expect(std::filesystem::remove(commitTarget, error), "commit-failure test removes only its empty blocker");
        prepare(writer);
        t.expect(writer.write(&adapter, DRW::AC1027, binary) && adapter.calls == 2
                     && writer.getError() == DRW::BAD_NONE && temporaryCount(directory) == 0,
                 "same writer recovers after accepted finalization and failed publication");
        std::filesystem::remove(commitTarget, error);
        adapter.dxfW = nullptr;
    }
}

// The operation owns emitted identities, not the lifetime of borrowed callback
// records. A failed operation must not publish suffix mutations or its maps.
void testDxfWriteAttemptFailure(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-write-attempt-" + std::to_string(nonce));
    std::filesystem::create_directory(directory);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
    } cleanup{directory};
    const auto output = directory / "attempt.dxf";
    const std::string fileName = output.string();
    const auto contents = [](const std::filesystem::path& path) {
        std::ifstream stream(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(stream), {});
    };
    const auto emptyResults = [](dxfRW& codec) {
        const auto& context = *codec.getWritingContext();
        return context.lineTypesMap.empty()
            && context.sourceHandleToMintedMap.empty()
            && context.modelerSourceHandleToMintedMap.empty()
            && context.writtenSourceEntityHandles.empty()
            && context.ambiguousSourceHandles.empty()
            && codec.getTextStyleHandle("STANDARD") == DRW::NoHandle
            && codec.getBlockRecordHandleToWrite("ATTEMPT_BLOCK") == DRW::NoHandle;
    };
    class AttemptInterface final : public dx_iface {
    public:
        explicit AttemptInterface(dx_data& data) {
            cData = &data;
            currentBlock = data.mBlock;
            bad.text = "prefix";
            bad.m_backgroundColorName = "unsafe\nname";
            line.handle = 0xB200u;
            line.secPoint = DRW_Coord(1, 2, 3);
            poly.handle = 0xB100u;
            poly.addVertex(DRW_Vertex(1, 2, 0, 0));
            poly.addVertex(DRW_Vertex(3, 4, 0, 0));
            poly.vertlist[0]->handle = 0xB101u;
            poly.vertlist[1]->handle = 0xB102u;
            poly.extData.push_back(std::make_shared<DRW_Variant>(1001, "ATTEMPT_APP"));
            poly.extData.push_back(std::make_shared<DRW_Variant>(1005, "B100"));
            insert.handle = 0xB300u;
            insert.name = "ATTEMPT_BLOCK";
            auto attribute = std::make_shared<DRW_Attrib>();
            attribute->handle = 0xB301u;
            attribute->tag = "CHILD";
            attribute->text = "child";
            attribute->height = 1;
            insert.attlist.push_back(attribute);
            layer.name = "ATTEMPT_LAYER";
            layer.handle = 0xB400u;
            sun.handle = 0xB500u;
            raw.name = "ATTEMPT_RAW";
            raw.groups.emplace_back(5, std::string("B600"));
            raw.groups.emplace_back(1, std::string("raw payload"));
        }

        void ephemeralPrefix() {
            DRW_Line temporary;
            temporary.handle = 0xC100u;
            temporary.secPoint = DRW_Coord(4, 5, 6);
            prefixResult = dxfW->writeLine(&temporary);
            DRW_Image image;
            image.handle = 0xC200u;
            image.secPoint = DRW_Coord(1, 0, 0);
            image.vVector = DRW_Coord(0, 1, 0);
            image.sizeu = image.sizev = 1;
            prefixResult = (dxfW->writeImage(&image, "attempt-image.png") != nullptr)
                && prefixResult;
        }

        void writeEntities() override {
            if (ephemeral) {
                ephemeralPrefix(); // both temporary records are now dead
                if (structuredFailure) {
                    DRW_Line unresolved;
                    unresolved.parentHandle = 0xFFFFu;
                    unresolved.secPoint = DRW_Coord(9, 8, 7);
                    badResult = dxfW->writeLine(&unresolved);
                    throw std::runtime_error("failure after a structured first cause");
                }
                if (throwAfterPrefix)
                    throw std::runtime_error("intentional callback failure");
            } else if (successfulPrefix) {
                prefixResult = dxfW->writePolyline(&poly);
            }
            if (!successfulOnly)
                badResult = dxfW->writeMText(&bad);
            if (ephemeral || successfulPrefix)
                return;
            beforeSuffix = dxfW->highWaterHandle();
            switch (suffix) {
            case 0: suffixResult = dxfW->writePolyline(&poly); break;
            case 1: suffixResult = dxfW->writeLine(&line); break;
            case 2: suffixResult = dxfW->writeInsert(&insert); break;
            case 3: suffixResult = dxfW->writeLayer(&layer); break;
            case 4: suffixResult = dxfW->writeRawDxfObject(&raw); break;
            case 5: suffixResult = dxfW->writeSun(&sun); break;
            case 6: suffixResult = dxfW->writeBlockRecord("LATE_BLOCK"); break;
            }
            afterSuffix = dxfW->highWaterHandle();
            if (!badResult && !successfulOnly) {
                plannedAfterFailure = dxfW->preallocateEntityHandle(0xD100u);
                boundAfterFailure = dxfW->bindSourceEntityHandle(0xD200u, 0xD201u);
            }
        }

        void writeBlockRecords() override {
            dx_iface::writeBlockRecords();
            if (badBlockPlanning)
                dxfW->writeBlockRecord("ATTEMPT_BLOCK"); // duplicate while outer state scope is live
        }

        DRW_MText bad;
        DRW_Line line;
        DRW_Polyline poly;
        DRW_Insert insert;
        DRW_Layer layer;
        DRW_Sun sun;
        DRW_RawDxfObject raw;
        int suffix {0};
        bool successfulPrefix {false}, successfulOnly {false};
        bool ephemeral {false}, throwAfterPrefix {false}, badBlockPlanning {false};
        bool structuredFailure {false};
        bool badResult {false}, suffixResult {false}, prefixResult {false};
        bool boundAfterFailure {false};
        std::uint32_t plannedAfterFailure {0}, beforeSuffix {0}, afterSuffix {0};
    };
    const auto populate = [](dx_data& data) {
        DRW_AppId app;
        app.name = "ATTEMPT_APP";
        data.appIds.push_back(app);
        auto* block = new dx_ifaceBlock;
        block->name = "ATTEMPT_BLOCK";
        data.blocks.push_back(block);
    };
    const auto rawSelfReference = [&t, &output](bool binary) {
        std::vector<TableOwnerRecord> records;
        t.expect(readTableOwnerRecords(output, binary, records),
                 "retry raw framing reaches EOF");
        bool found = false;
        for (const auto& record : records) {
            if (record.kind != "POLYLINE") continue;
            found = true;
            t.expect(groupValue(record.groups, 5) == groupValue(record.groups, 1005),
                     "retry raw self-XDATA equals the actual emitted POLYLINE identity");
        }
        t.expect(found, "retry emits the POLYLINE control");
    };
    for (const bool binary : {false, true}) {
        for (int suffix = 0; suffix != 7; ++suffix) {
            dx_data data;
            populate(data);
            AttemptInterface adapter(data);
            adapter.suffix = suffix;
            dxfRW codec(fileName.c_str());
            adapter.dxfW = &codec;
            codec.setHandleRemap({{0xE100u, 0xE101u}});
            t.expect(codec.reserveHandle(0xE200u), "caller reservation is accepted before emission");
            if (suffix == 0) {
                DRW_Class cls;
                t.expect(dxfRW::dxfClassForRecordName("SUN", cls), "persistent class control is available");
                codec.setDxfClasses({cls});
                DRW_RawDxfSection section;
                section.m_name = "ATTEMPT_SECTION";
                section.m_version = DRW::AC1027;
                section.m_groups = {{0, std::string("ATTEMPT_RECORD")}, {1, std::string("persistent payload")}};
                codec.setRawDxfSections({section});
                DRW_Dictionary dictionary;
                dictionary.handle = 0xE300u;
                dictionary.parentHandle = 0xCu;
                codec.setNamedDictObjects({dictionary});
                codec.setRootDictEntries({{"ATTEMPT_DICTIONARY", "E300"}});
                t.expect(codec.reserveHandle(dictionary.handle), "persistent dictionary identity is reserved");
                DRW_Group group;
                group.name = "ATTEMPT_GROUP";
                group.m_entityHandles = {0xB100u};
                codec.setGroups({group});
                DRW_Block_Record model;
                model.name = "*Model_Space";
                model.handle = 0xE400u;
                codec.setSourceBlockRecords({model}, true);
                adapter.poly.parentHandle = model.handle;
            }
            { std::ofstream seed(output); seed << "attempt sentinel\n"; }
            t.expect(!codec.write(&adapter, DRW::AC1027, binary) && !adapter.badResult,
                     "rejected prefix fails the complete DXF attempt");
            t.expect(!adapter.suffixResult && adapter.beforeSuffix == adapter.afterSuffix
                         && adapter.plannedAfterFailure == 0 && !adapter.boundAfterFailure,
                     "latched facade failure stops suffix writes and identity planning before mutation");
            t.expect(adapter.poly.handle == 0xB100u
                         && adapter.poly.vertlist[0]->handle == 0xB101u
                         && adapter.poly.vertlist[1]->handle == 0xB102u
                         && adapter.line.handle == 0xB200u && adapter.insert.handle == 0xB300u
                         && adapter.insert.attlist[0]->handle == 0xB301u
                         && adapter.layer.handle == 0xB400u && adapter.layer.name == "ATTEMPT_LAYER",
                     "rejected-prefix suffix preserves caller and child identities");
            t.expect(emptyResults(codec) && codec.remapEntityHandle(0xB100u) == 0xB100u,
                     "failed attempts expose no derived identity results");
            t.expect(codec.remapHandle(0xE100u) == 0xE101u
                         && contents(output) == "attempt sentinel\n",
                     "failure preserves explicit remaps and the existing destination");
            if (suffix == 0) {
                adapter.bad.m_backgroundColorName.clear();
                t.expect(codec.write(&adapter, DRW::AC1027, binary),
                         "correcting only the rejected prefix permits same-model same-writer retry");
                const std::uint32_t emittedPolylineHandle =
                    codec.remapEntityHandle(0xB100u);
                t.expect(adapter.poly.handle == 0xB100u
                             && adapter.poly.vertlist[0]->handle == 0xB101u
                             && adapter.poly.vertlist[1]->handle == 0xB102u
                             && emittedPolylineHandle > 0xE200u,
                         "retry preserves caller identities and exposes reserved emitted handles through the map");
                rawSelfReference(binary);
                std::vector<TableOwnerRecord> persistent;
                t.expect(readTableOwnerRecords(output, binary, persistent), "retry persistent registrations frame correctly");
                bool cls = false, section = false, dictionary = false, group = false, owner = false;
                for (const auto& record : persistent) {
                    cls = cls || (record.kind == "CLASS" && groupValue(record.groups, 1) == "SUN");
                    section = section || (record.kind == "SECTION" && groupValue(record.groups, 2) == "ATTEMPT_SECTION");
                    dictionary = dictionary || (record.kind == "DICTIONARY" && groupValue(record.groups, 5) == "E300");
                    group = group || (record.kind == "GROUP" && groupValue(record.groups, 340)
                        == codec.toHexStrHandle(emittedPolylineHandle));
                    owner = owner || (record.kind == "POLYLINE" && groupValue(record.groups, 330)
                        == codec.toHexStrHandle(DRW::DxfModelSpaceBlockRecordHandle));
                }
                t.expect(cls && section && dictionary && group && owner,
                         "failed attempt retains classes/raw sections/named dictionaries/groups/source-owner registrations");
                const auto expectEarlyRejection = [&](DRW::Version version, DRW_Interface* iface,
                                                       const char* diagnostic) {
                    const std::string successfulFile = contents(output);
                    t.expect(!codec.write(iface, version, binary) && emptyResults(codec)
                                 && codec.getLastDiagnostic().code == diagnostic
                                 && contents(output) == successfulFile,
                             "pre-session rejection discards previous results but preserves first cause and output");
                };
                expectEarlyRejection(DRW::UNKNOWNV, &adapter, "unsupported-version");
                t.expect(codec.write(&adapter, DRW::AC1027, binary), "writer can recover after version rejection");
                expectEarlyRejection(DRW::AC1027, nullptr, "invalid-argument");
                t.expect(codec.write(&adapter, DRW::AC1027, binary), "writer can recover after null-interface rejection");
                t.expect(!codec.reserveHandle((std::numeric_limits<std::uint32_t>::max)()),
                         "overflowing reservation supplies an early-admission negative");
                expectEarlyRejection(DRW::AC1027, &adapter, "handle-reservation");
            }
            adapter.dxfW = nullptr;
        }
        {
            dx_data data;
            populate(data);
            AttemptInterface adapter(data);
            adapter.badBlockPlanning = true;
            dxfRW codec(fileName.c_str());
            adapter.dxfW = &codec;
            { std::ofstream seed(output); seed << "planning sentinel\n"; }
            t.expect(!codec.write(&adapter, DRW::AC1027, binary)
                         && emptyResults(codec) && contents(output) == "planning sentinel\n",
                     "failed pre-collection unwinds its state scope before session-result cleanup");
            adapter.badBlockPlanning = false;
            adapter.bad.m_backgroundColorName.clear();
            t.expect(codec.write(&adapter, DRW::AC1027, binary),
                     "same writer recovers after failed block pre-collection");
            rawSelfReference(binary);
            adapter.dxfW = nullptr;
        }
        // A successful prefix call has its own record transaction. The writer
        // preserves borrowed source identities, while the enclosing failed
        // attempt discards its derived remap results.
        for (int mode = 0; mode != 5; ++mode) {
            dx_data data;
            populate(data);
            AttemptInterface adapter(data);
            adapter.successfulPrefix = mode == 0;
            adapter.ephemeral = mode != 0;
            adapter.throwAfterPrefix = mode == 2;
            adapter.successfulOnly = mode == 3;
            adapter.structuredFailure = mode == 4;
            const auto commitTarget = directory / "destination-directory";
            if (mode == 3) std::filesystem::create_directory(commitTarget);
            const std::string target = mode == 3 ? commitTarget.string() : fileName;
            dxfRW codec(target.c_str());
            if (mode == 4)
                codec.setSourceBlockRecords({}, true);
            adapter.dxfW = &codec;
            t.expect(!codec.write(&adapter, DRW::AC1027, binary) && adapter.prefixResult,
                     "later validation/exception/publication failure follows a successful prefix");
            t.expect(emptyResults(codec), "later failure clears all derived results after callback records expire");
            if (mode == 0)
                t.expect(adapter.poly.handle == 0xB100u
                             && adapter.poly.vertlist[0]->handle == 0xB101u
                             && adapter.poly.vertlist[1]->handle == 0xB102u,
                         "successful prefix preserves caller POLYLINE and VERTEX source identities");
            if (mode >= 2)
                t.expect(codec.getLastDiagnostic().code == (mode == 2 ? "callback-exception"
                    : mode == 3 ? "commit-failure" : "unresolved-block-owner"),
                         "cleanup preserves the exception/publication first diagnostic");
            adapter.dxfW = nullptr;
        }
        dx_data pristine;
        populate(pristine);
        AttemptInterface fresh(pristine);
        fresh.bad.m_backgroundColorName.clear();
        dxfRW freshCodec(fileName.c_str());
        fresh.dxfW = &freshCodec;
        t.expect(freshCodec.write(&fresh, DRW::AC1027, binary), "pristine model fresh-writer control succeeds");
        rawSelfReference(binary);
        fresh.dxfW = nullptr;
    }
}

void appendLittleEndian32(std::string& bytes, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8)
        bytes.push_back(static_cast<char>((value >> shift) & 0xffu));
}

void appendLittleEndianDouble(std::string& bytes, double value) {
    static_assert(sizeof(double) == sizeof(std::uint64_t),
                  "proxy recipe requires 64-bit doubles");
    static_assert(std::numeric_limits<double>::is_iec559,
                  "proxy recipe requires IEEE-754 doubles");
    std::uint64_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    for (unsigned shift = 0; shift < 64; shift += 8)
        bytes.push_back(static_cast<char>((bits >> shift) & 0xffu));
}

std::string makeProxyCircleRecipe() {
    std::string bytes(8u, '\0');
    appendLittleEndian32(bytes, 64u);
    appendLittleEndian32(bytes, 2u); // OP_CIRCLE
    for (const double value : {2.0, 3.0, 4.0, 5.0, 0.0, 0.0, 1.0})
        appendLittleEndianDouble(bytes, value);
    return bytes;
}

std::string makeProxyCircleRecipeOfSize(std::size_t byteCount) {
    if (byteCount == 0u)
        return {};
    std::string bytes = makeProxyCircleRecipe();
    if (byteCount < bytes.size()
        || byteCount - 8u > std::numeric_limits<std::uint32_t>::max())
        return {};
    const std::uint32_t chunkBytes =
        static_cast<std::uint32_t>(byteCount - 8u);
    for (unsigned shift = 0; shift < 32; shift += 8)
        bytes[8u + shift / 8u] =
            static_cast<char>((chunkBytes >> shift) & 0xffu);
    bytes.resize(byteCount, static_cast<char>(0xA5));
    return bytes;
}

std::string makeProxyCircleRecipeWithControl(std::uint32_t opcode) {
    std::string bytes(8u, '\0');
    appendLittleEndian32(bytes, 12u);
    appendLittleEndian32(bytes, opcode);
    appendLittleEndian32(bytes, 0u);
    const std::string circle = makeProxyCircleRecipe();
    bytes.append(circle.data() + 8u, circle.size() - 8u);
    return bytes;
}

struct ProxyWireSnapshot {
    int countCode{0};
    std::uint64_t declaredByteCount{0};
    std::vector<std::size_t> chunkByteCounts;
    std::string payload;
    std::string nextEntity;
};

bool readProxyWireSnapshot(const std::filesystem::path& path, bool binary,
                           ProxyWireSnapshot& snapshot,
                           const std::string& firstEntityType = "LINE") {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    if (binary) {
        input.seekg(22);
        if (!input.good())
            return false;
    }
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));

    bool awaitingSectionName = false;
    bool inEntities = false;
    bool firstLineFound = false;
    bool readingFirstLine = false;
    bool firstLineEnded = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string recordName = reader->getString();
            if (readingFirstLine) {
                readingFirstLine = false;
                firstLineEnded = true;
                snapshot.nextEntity = recordName;
            }
            if (recordName == "SECTION") {
                awaitingSectionName = true;
            } else if (recordName == "ENDSEC") {
                inEntities = false;
            } else if (inEntities && !firstLineFound
                       && recordName == firstEntityType) {
                firstLineFound = true;
                readingFirstLine = true;
            }
            continue;
        }
        if (awaitingSectionName && code == 2) {
            inEntities = reader->getString() == "ENTITIES";
            awaitingSectionName = false;
            continue;
        }
        if (!readingFirstLine)
            continue;
        if (code == 92) {
            snapshot.countCode = code;
            snapshot.declaredByteCount =
                static_cast<std::uint64_t>(reader->getInt32());
        } else if (code == 160) {
            snapshot.countCode = code;
            snapshot.declaredByteCount =
                static_cast<std::uint64_t>(reader->getInt64());
        } else if (code == 310) {
            const std::string& hex = reader->getString();
            if ((hex.size() & 1u) != 0)
                return false;
            const std::size_t chunkBytes = hex.size() / 2u;
            snapshot.chunkByteCounts.push_back(chunkBytes);
            auto digit = [](char ch) -> int {
                if (ch >= '0' && ch <= '9') return ch - '0';
                if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
                if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
                return -1;
            };
            for (std::size_t i = 0; i < hex.size(); i += 2u) {
                const int high = digit(hex[i]);
                const int low = digit(hex[i + 1u]);
                if (high < 0 || low < 0)
                    return false;
                snapshot.payload.push_back(
                    static_cast<char>((high << 4) | low));
            }
        }
    }
    return firstLineFound && firstLineEnded;
}

class ProxyCircleCapture final : public DRW_ProxyGraphicSink {
public:
    std::vector<DRW_Circle> circles;
    std::size_t unexpectedCallbacks{0};

    bool addArc(const DRW_Arc&) override { return unexpected(); }
    bool addCircle(const DRW_Circle& value) override {
        circles.push_back(value);
        return true;
    }
    bool addEllipse(const DRW_Ellipse&) override { return unexpected(); }
    bool addLWPolyline(const DRW_LWPolyline&) override { return unexpected(); }
    bool addMesh(const DRW_Mesh&) override { return unexpected(); }
    bool addPolyline(const DRW_Polyline&) override { return unexpected(); }
    bool addText(const DRW_Text&) override { return unexpected(); }

private:
    bool unexpected() {
        ++unexpectedCallbacks;
        return true;
    }
};

class ProxyMLeaderCapture final : public DRW_MLeader {
public:
    bool parseRecord(int code, const std::unique_ptr<dxfReader>& reader) {
        return DRW_MLeader::parseCode(code, reader);
    }
};

class ProxyOle2FrameCapture final : public DRW_Ole2Frame {
public:
    bool parseRecord(int code, const std::unique_ptr<dxfReader>& reader) {
        return DRW_Ole2Frame::parseCode(code, reader);
    }
};

class ProxyOleFrameCapture final : public DRW_OleFrame {
public:
    bool parseRecord(int code, const std::unique_ptr<dxfReader>& reader) {
        return DRW_OleFrame::parseCode(code, reader);
    }
};

std::string readWholeFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(input),
                       std::istreambuf_iterator<char>());
}
}
