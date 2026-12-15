namespace {
void testImageCoreObjectAndReservationAllocationRetry(
        TestContext& t, const std::filesystem::path& directory) {
    // Calibrate the successful core OBJECTS path, then fail its final
    // allocation before the adapter callback. The empty run supplies the
    // common section/OBJECTS allocation count; each object-family run adds
    // either the IMAGEDEF graph or a rooted named dictionary. A last-allocation
    // failure in either run unwinds the core record scope before publication.
    class CoreObjectsAllocationWriter final : public dx_iface {
    public:
        void writeEntities() override {
            image = DRW_Image{};
            if (emitImage) {
                image.ref = 0xD820u;
                image.sizeu = 640.0;
                image.sizev = 480.0;
                image.secPoint = {1.0, 0.0, 0.0};
                image.vVector = {0.0, 1.0, 0.0};
                imageWritten = dxfW->writeImage(
                    &image, "core-objects-allocation-"
                        + std::string(96u, 'i')) != nullptr;
            }
            if (armObjectAllocation)
                materialAllocationCountdown = objectAllocationCountdown;
        }
        void writeObjects() override {
            objectsCallbackReached = true;
            remainingAllocationCountdown = materialAllocationCountdown;
            materialAllocationCountdown = -1;
            dx_iface::writeObjects();
        }

        DRW_Image image;
        bool emitImage{false};
        bool armObjectAllocation{false};
        bool imageWritten{false};
        bool objectsCallbackReached{false};
        long objectAllocationCountdown{0};
        long remainingAllocationCountdown{-1};
    };

    const auto corePath = directory / "core-image-allocation.dxf";
    const std::string coreFilename = corePath.string();
    const auto coreContents = [&corePath]() {
        std::ifstream input(corePath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto installNamedDictionary = [](dxfRW& writer) {
        using Edge = DRW_Dictionary::Entry::DxfHandleCode;
        DRW_Dictionary dictionary;
        dictionary.handle = 0xE000u;
        dictionary.parentHandle = 0xCu;
        dictionary.m_entries.push_back(
            {"GROUP_ALIAS", 0xDu, Edge::SoftOwner});
        std::vector<DRW_Dictionary> dictionaries;
        dictionaries.push_back(std::move(dictionary));
        writer.setRootDictEntries({{"TEST_DICT", "E000"}});
        writer.setNamedDictObjects(std::move(dictionaries));
    };
    const auto measureObjectAllocations = [&](bool emitImage,
                                               bool emitNamedDictionary,
                                               bool binary,
                                               long& allocations) {
        constexpr long kAllocationProbe = 1000000L;
        dx_data data;
        CoreObjectsAllocationWriter adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        adapter.emitImage = emitImage;
        adapter.armObjectAllocation = true;
        adapter.objectAllocationCountdown = kAllocationProbe;
        dxfRW writer(coreFilename.c_str());
        adapter.dxfW = &writer;
        if (emitNamedDictionary)
            installNamedDictionary(writer);
        const bool written = writer.write(&adapter, DRW::AC1027, binary);
        materialAllocationCountdown = -1;
        const bool reachedCallback = adapter.objectsCallbackReached
            && adapter.remainingAllocationCountdown > 0
            && adapter.remainingAllocationCountdown <= kAllocationProbe;
        allocations = reachedCallback
            ? kAllocationProbe - adapter.remainingAllocationCountdown : 0L;
        adapter.dxfW = nullptr;
        return written && reachedCallback
            && (!emitImage || adapter.imageWritten);
    };

    for (const bool binary : {false, true}) {
        long baselineAllocations = 0L;
        long imageAllocations = 0L;
        const bool baselineMeasured = measureObjectAllocations(
            false, false, binary, baselineAllocations);
        const bool imageMeasured = measureObjectAllocations(
            true, false, binary, imageAllocations);
        const long imageOnlyAllocations = imageAllocations
            - baselineAllocations;
        const bool calibrated = baselineMeasured && imageMeasured
            && imageOnlyAllocations > 2L && imageAllocations > 0L;
        bool everyOffsetRolledBack = calibrated;
        bool everyOffsetRetried = calibrated;
        long sweptFailures = 0L;
        for (long allocation = 0; calibrated && allocation < imageAllocations;
             ++allocation) {
            {
                std::ofstream sentinel(corePath,
                                       std::ios::binary | std::ios::trunc);
                sentinel << "core OBJECTS allocation sentinel\n";
            }
            dx_data data;
            CoreObjectsAllocationWriter adapter;
            adapter.cData = &data;
            adapter.currentBlock = data.mBlock;
            adapter.emitImage = true;
            adapter.armObjectAllocation = true;
            adapter.objectAllocationCountdown = allocation;
            dxfRW writer(coreFilename.c_str());
            adapter.dxfW = &writer;
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool failed = !writer.write(&adapter, DRW::AC1027, binary);
            materialAllocationCountdown = -1;
            const DRW_OperationDiagnostic diagnostic =
                writer.getLastDiagnostic();
            const bool allocationReported =
                (diagnostic.phase == DRW::OperationPhase::Allocation
                     && diagnostic.code == "allocation-failure")
                || (diagnostic.phase == DRW::OperationPhase::Emit
                    && diagnostic.code == "emit-failure");
            const bool rolledBack = failed && adapter.imageWritten
                && !adapter.objectsCallbackReached
                && materialFailedAllocations == failuresBefore + 1u
                && allocationReported
                && coreContents() == "core OBJECTS allocation sentinel\n"
                && writer.getWritingContext()
                    ->sourceHandleToMintedMap.empty()
                && writer.getWritingContext()
                    ->writtenSourceEntityHandles.empty();
            everyOffsetRolledBack = everyOffsetRolledBack && rolledBack;
            if (rolledBack)
                ++sweptFailures;

            adapter.armObjectAllocation = false;
            adapter.image.handle = 0u;
            adapter.imageWritten = false;
            adapter.objectsCallbackReached = false;
            const bool retried = rolledBack
                && writer.write(&adapter, DRW::AC1027, binary)
                && adapter.imageWritten && adapter.objectsCallbackReached
                && writer.getError() == DRW::BAD_NONE;
            dx_data decoded;
            dx_iface reader;
            const bool readBack = retried
                && reader.fileImport(coreFilename, &decoded, false)
                && decoded.mBlock->ent.size() == 1u;
            const auto* image = readBack
                ? dynamic_cast<const DRW_Image*>(decoded.mBlock->ent.front())
                : nullptr;
            const DRW_ImageDef* definition = image == nullptr ? nullptr
                : decoded.findImageDefinition(decoded.importGeneration,
                                              image->ref);
            everyOffsetRetried = everyOffsetRetried
                && readBack && image != nullptr && definition != nullptr
                && definition->name
                    == "core-objects-allocation-"
                        + std::string(96u, 'i');
            adapter.dxfW = nullptr;
        }
        t.expect(calibrated && everyOffsetRolledBack
                     && sweptFailures == imageAllocations,
                 binary
                     ? "binary core IMAGEDEF OBJECTS allocation sweep rolls back every staged allocation"
                     : "ASCII core IMAGEDEF OBJECTS allocation sweep rolls back every staged allocation");
        t.expect(everyOffsetRetried,
                 binary
                     ? "binary core IMAGEDEF OBJECTS allocation sweep retries every failure on the same writer and reads typed IMAGE/IMAGEDEF"
                     : "ASCII core IMAGEDEF OBJECTS allocation sweep retries every failure on the same writer and reads typed IMAGE/IMAGEDEF");

        long namedDictionaryAllocations = 0L;
        const bool namedDictionaryMeasured = measureObjectAllocations(
            false, true, binary, namedDictionaryAllocations);
        const long namedDictionaryOnlyAllocations =
            namedDictionaryAllocations - baselineAllocations;
        const bool namedDictionaryCalibrated = baselineMeasured
            && namedDictionaryMeasured
            && namedDictionaryOnlyAllocations > 2L
            && namedDictionaryAllocations > 0L;
        const auto namedPath = directory / "named-dictionary-allocation.dxf";
        const std::string namedFilename = namedPath.string();
        const auto namedContents = [&namedPath]() {
            std::ifstream input(namedPath, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(input), {});
        };
        bool everyNamedOffsetRolledBack = namedDictionaryCalibrated;
        bool everyNamedOffsetRetried = namedDictionaryCalibrated;
        long sweptNamedFailures = 0L;
        for (long allocation = 0;
             namedDictionaryCalibrated
                 && allocation < namedDictionaryAllocations;
             ++allocation) {
            {
                std::ofstream sentinel(namedPath,
                                       std::ios::binary | std::ios::trunc);
                sentinel << "named dictionary allocation sentinel\n";
            }
            dx_data namedData;
            CoreObjectsAllocationWriter namedAdapter;
            namedAdapter.cData = &namedData;
            namedAdapter.currentBlock = namedData.mBlock;
            namedAdapter.armObjectAllocation = true;
            namedAdapter.objectAllocationCountdown = allocation;
            dxfRW namedWriter(namedFilename.c_str());
            namedAdapter.dxfW = &namedWriter;
            installNamedDictionary(namedWriter);
            const std::size_t namedFailuresBefore =
                materialFailedAllocations;
            const bool namedFailed =
                !namedWriter.write(&namedAdapter, DRW::AC1027, binary);
            materialAllocationCountdown = -1;
            const DRW_OperationDiagnostic namedDiagnostic =
                namedWriter.getLastDiagnostic();
            const bool namedAllocationReported =
                (namedDiagnostic.phase == DRW::OperationPhase::Allocation
                     && namedDiagnostic.code == "allocation-failure")
                || (namedDiagnostic.phase == DRW::OperationPhase::Emit
                    && namedDiagnostic.code == "emit-failure");
            const bool namedRolledBack = namedFailed
                && !namedAdapter.objectsCallbackReached
                && materialFailedAllocations == namedFailuresBefore + 1u
                && namedAllocationReported
                && namedContents()
                    == "named dictionary allocation sentinel\n"
                && namedWriter.getWritingContext()
                    ->sourceHandleToWrittenObjectMap.empty();
            everyNamedOffsetRolledBack = everyNamedOffsetRolledBack
                && namedRolledBack;
            if (namedRolledBack)
                ++sweptNamedFailures;

            namedAdapter.armObjectAllocation = false;
            namedAdapter.objectsCallbackReached = false;
            const bool namedRetryWrite = namedRolledBack
                && namedWriter.write(&namedAdapter, DRW::AC1027, binary);
            const bool namedRetried = namedRetryWrite
                && namedAdapter.objectsCallbackReached
                && namedWriter.getError() == DRW::BAD_NONE;
            dx_data namedDecoded;
            dx_iface namedReader;
            const bool namedReadBack = namedRetried
                && namedReader.fileImport(namedFilename, &namedDecoded, false);
            const auto namedOutput = std::find_if(
                namedDecoded.dictionaries.begin(),
                namedDecoded.dictionaries.end(),
                [](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == 0xE000u
                        && dictionary.parentHandle == 0xCu
                        && dictionary.m_entries.size() == 1u
                        && dictionary.m_entries.front().m_name
                            == "GROUP_ALIAS"
                        && dictionary.m_entries.front().m_handle == 0xDu;
                });
            if (!namedRetried || !namedReadBack
                || namedOutput == namedDecoded.dictionaries.end()) {
                std::cerr << "named dictionary retry offset=" << allocation
                          << " rolledBack=" << namedRolledBack
                          << " write=" << namedRetryWrite
                          << " callback="
                          << namedAdapter.objectsCallbackReached
                          << " retryOk=" << namedRetried
                          << " readBack=" << namedReadBack
                          << " dictCount="
                          << namedDecoded.dictionaries.size()
                          << " error=" << static_cast<int>(namedWriter.getError())
                          << " phase="
                          << static_cast<int>(namedWriter.getLastDiagnostic().phase)
                          << " diagnostic="
                          << namedWriter.getLastDiagnostic().code
                          << '\n';
            }
            everyNamedOffsetRetried = everyNamedOffsetRetried
                && namedReadBack
                && namedOutput != namedDecoded.dictionaries.end();
            namedAdapter.dxfW = nullptr;
        }
        t.expect(namedDictionaryCalibrated && everyNamedOffsetRolledBack
                     && sweptNamedFailures == namedDictionaryAllocations,
                 binary
                     ? "binary core named-dictionary OBJECTS allocation sweep rolls back every staged allocation"
                     : "ASCII core named-dictionary OBJECTS allocation sweep rolls back every staged allocation");
        t.expect(everyNamedOffsetRetried,
                 binary
                     ? "binary core named-dictionary allocation sweep retries every failure on the same writer and reads typed DICTIONARY"
                     : "ASCII core named-dictionary allocation sweep retries every failure on the same writer and reads typed DICTIONARY");
    }

    const auto prewritePath = directory / "prewrite-reservation-allocation.dxf";
    dx_data prewriteData;
    dx_iface prewriteAdapter;
    prewriteAdapter.cData = &prewriteData;
    prewriteAdapter.currentBlock = prewriteData.mBlock;
    dxfRW prewriteWriter(prewritePath.string().c_str());
    prewriteAdapter.dxfW = &prewriteWriter;
    const std::size_t reservationFailuresBefore = materialFailedAllocations;
    bool reservationFailed = false;
    {
        MaterialAllocationFailure failure(0);
        reservationFailed = !prewriteWriter.reserveHandle(0xE500u);
    }
    const bool reservationCorrected = prewriteWriter.reserveHandle(0xE500u);
    const bool firstAttemptGuarded = reservationFailed && reservationCorrected
        && materialFailedAllocations == reservationFailuresBefore + 1u
        && !prewriteWriter.write(&prewriteAdapter, DRW::AC1027, false)
        && prewriteWriter.getLastDiagnostic().code == "handle-reservation";
    const bool correctedRetry = firstAttemptGuarded
        && prewriteWriter.write(&prewriteAdapter, DRW::AC1027, false)
        && prewriteWriter.isReservedHandle(0xE500u)
        && prewriteWriter.getError() == DRW::BAD_NONE;
    t.expect(correctedRetry,
             "pre-write reservation allocation failure remains guarded once and permits a later corrected writer attempt");
    prewriteAdapter.dxfW = nullptr;
}

void testImageDefinitionPlanFailureRetry(TestContext &t) {
    class PlannedImageWriter final : public dx_iface {
      public:
        void writeEntities() override {
            image.ref = 0xD720u;
            image.m_imageDefReactorHandle = 0xD721u;
            image.sizeu = 640.0;
            image.sizev = 480.0;
            image.secPoint = {1.0, 0.0, 0.0};
            image.vVector = {0.0, 1.0, 0.0};
            const auto *definition =
                dxfW->writeImage(&image, "planned-transaction.png", 9u, image.ref);
            imageWritten = definition != nullptr;
            if (definition != nullptr && !definition->reactors.empty())
                generatedReactor = static_cast<std::uint32_t>(
                    std::stoul(definition->reactors.begin()->first, nullptr, 16));
            if (induceFailure)
                suffixWritten = dxfW->writeLine(nullptr);
        }
        void writeObjects() override {
            dx_iface::writeObjects();
            if (induceObjectsAllocationFailure) {
                MaterialAllocationFailure failObjectsCallback(0);
                const std::string allocationProbe(64u, 'x');
                (void)allocationProbe;
            }
            DRW_XRecord independent;
            independent.handle = 0xD730u;
            independent.parentHandle = 0xCu;
            independent.m_values.emplace_back(
                induceObjectsFailure ? 10 : 1,
                std::string("INDEPENDENT_IMAGE_REACTOR"));
            independentWritten = dxfW->writeXRecord(&independent);
        }
        DRW_Image image;
        std::uint32_t generatedReactor{0u};
        bool induceFailure{true};
        bool induceObjectsFailure{false};
        bool induceObjectsAllocationFailure{false};
        bool imageWritten{false};
        bool suffixWritten{false};
        bool independentWritten{false};
    };

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path() /
                           ("libdxfrw-image-plan-retry-" + std::to_string(nonce));
    std::filesystem::create_directory(directory);
    struct Cleanup {
        std::filesystem::path directory;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(directory, ignored);
        }
    } cleanup{directory};
    const auto path = directory / "planned-image.dxf";
    const std::string filename = path.string();
    const auto contents = [&path]() {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    for (const bool binary : {false, true}) for (const bool omitIndependent : {false, true}) {
        {
            std::ofstream sentinel(path, std::ios::binary);
            sentinel << "image plan sentinel\n";
        }
        dx_data data;
        PlannedImageWriter adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        dxfRW writer(filename.c_str());
        adapter.dxfW = &writer;
        unsigned generatedLookups = 0u;
        writer.setHandleRemap({{0xD730u, 0xD731u}, {0xD731u, 0xD732u}});
        writer.setReferenceResolver([&](std::uint32_t source) {
            if (adapter.generatedReactor != 0u && source == adapter.generatedReactor) {
                ++generatedLookups;
                return 0xFEEEu;
            }
            return source == 0xD730u ? (omitIndependent ? 0u : 0xD731u)
                                    : source == 0xD731u ? 0xD732u : source;
        });
        dxfRW::ImageDefinitionPlanEntry plan;
        plan.importGeneration = 9u;
        plan.sourceHandle = 0xD720u;
        plan.definition.handle = plan.sourceHandle;
        plan.definition.name = "planned-transaction.png";
        plan.definition.imgVersion = 2;
        plan.definition.u = 640.0;
        plan.definition.v = 480.0;
        plan.definition.up = 0.25;
        plan.definition.vp = 0.5;
        plan.definition.loaded = 1;
        plan.definition.resolution = 5;
        plan.definition.reactorHandles = {0xD721u, 0xD730u};
        const bool planInstalled = writer.setImageDefinitionPlan({plan});
        const bool rejected = planInstalled && !writer.write(&adapter, DRW::AC1027, binary) &&
                              adapter.imageWritten && !adapter.suffixWritten;
        t.expect(rejected, "a later record failure follows a successful planned IMAGE emission");
        t.expect(
            contents() == "image plan sentinel\n" && writer.getError() == DRW::BAD_OPEN &&
                writer.getWritingContext()->sourceHandleToMintedMap.empty() &&
                writer.getWritingContext()->writtenSourceEntityHandles.empty(),
            "failed planned IMAGE graph preserves destination and clears derived identity state");

        adapter.induceFailure = false;
        adapter.induceObjectsFailure = true;
        adapter.image.handle = 0;
        adapter.imageWritten = false;
        adapter.suffixWritten = false;
        adapter.independentWritten = false;
        const bool objectsRejected =
            planInstalled && !writer.write(&adapter, DRW::AC1027, binary)
            && adapter.imageWritten && !adapter.independentWritten;
        t.expect(objectsRejected
                     && contents() == "image plan sentinel\n"
                     && writer.getWritingContext()->sourceHandleToMintedMap.empty()
                     && writer.getWritingContext()->writtenSourceEntityHandles.empty(),
                 "failed OBJECTS callback rolls back already staged IMAGEDEF records, identities, and destination bytes");

        adapter.induceObjectsFailure = false;
        adapter.induceObjectsAllocationFailure = true;
        adapter.image.handle = 0;
        adapter.imageWritten = false;
        adapter.suffixWritten = false;
        adapter.independentWritten = false;
        const std::size_t allocationFailuresBefore =
            materialFailedAllocations;
        const bool allocationRejected =
            planInstalled && !writer.write(&adapter, DRW::AC1027, binary)
            && adapter.imageWritten && !adapter.independentWritten;
        const DRW_OperationDiagnostic allocationDiagnostic =
            writer.getLastDiagnostic();
        t.expect(allocationRejected
                     && materialFailedAllocations
                         == allocationFailuresBefore + 1u
                     && allocationDiagnostic.phase
                         == DRW::OperationPhase::Allocation
                     && allocationDiagnostic.code == "allocation-failure"
                     && contents() == "image plan sentinel\n"
                     && writer.getWritingContext()->sourceHandleToMintedMap.empty()
                     && writer.getWritingContext()->writtenSourceEntityHandles.empty(),
                 "OBJECTS callback bad_alloc after IMAGEDEF staging aborts publication and clears derived identities");

        adapter.induceObjectsAllocationFailure = false;
        adapter.image.handle = 0;
        adapter.imageWritten = false;
        adapter.suffixWritten = false;
        adapter.independentWritten = false;
        const bool retried = writer.write(&adapter, DRW::AC1027, binary) && adapter.imageWritten &&
                             !adapter.suffixWritten && adapter.independentWritten &&
                             generatedLookups == 0u && writer.getError() == DRW::BAD_NONE;
        t.expect(retried,
                 "correcting the suffix condition permits same-writer planned IMAGE retry");
        dx_data decoded;
        dx_iface reader;
        const bool readBack = retried && reader.fileImport(filename, &decoded, false) &&
                              decoded.mBlock->ent.size() == 1u;
        const auto *image =
            readBack ? dynamic_cast<const DRW_Image *>(decoded.mBlock->ent.front()) : nullptr;
        const DRW_ImageDef *definition =
            image == nullptr ? nullptr
                             : decoded.findImageDefinition(decoded.importGeneration, image->ref);
        t.expect(readBack && image != nullptr && definition != nullptr &&
                     definition->name == "planned-transaction.png" && definition->u == 640.0 &&
                     definition->v == 480.0 && definition->reactorHandles.size() == (omitIndependent ? 1u : 2u) &&
                     std::count(definition->reactorHandles.begin(),
                                definition->reactorHandles.end(), 0xD731u) == (omitIndependent ? 0 : 1) &&
                     std::count(definition->reactorHandles.begin(),
                                definition->reactorHandles.end(),
                                image->m_imageDefReactorHandle) == 1 &&
                     decoded.xRecords.size() == 1u && decoded.xRecords.front().handle == 0xD731u &&
                     image->m_imageDefReactorHandle != 0,
                 "retry publishes one closed planned IMAGEDEF/reactor graph");
        adapter.dxfW = nullptr;
    }

    testImageCoreObjectAndReservationAllocationRetry(t, directory);
}

void testGeneratedGroupDictionaryObjectsAllocationRetry(TestContext& t) {
    using Edge = DRW_Dictionary::Entry::DxfHandleCode;
    constexpr std::uint32_t groupHandle = 0xD912u;
    constexpr std::uint32_t nodHandle = 0xD910u;
    constexpr std::uint32_t groupDictionaryHandle = 0xD911u;
    const std::string groupName = "GROUP_OBJECTS_ALLOCATION_SWEEP";
    class GroupObjectsWriter final : public dx_iface {
    public:
        void writeEntities() override {
            if (armObjectAllocation)
                materialAllocationCountdown = objectAllocationCountdown;
        }
        void writeObjects() override {
            objectsCallbackReached = true;
            remainingAllocationCountdown = materialAllocationCountdown;
            materialAllocationCountdown = -1;
            dx_iface::writeObjects();
        }

        bool armObjectAllocation {false};
        long objectAllocationCountdown {0L};
        long remainingAllocationCountdown {-1L};
        bool objectsCallbackReached {false};
    };
    const auto installGraph = [&](dxfRW& writer) {
        DRW_Group group;
        group.handle = groupHandle;
        group.name = groupName;
        writer.setGroups({group});
        writer.setHandleRemap({{nodHandle, 0xCu},
                               {groupDictionaryHandle, 0xDu}});

        auto nod = std::make_unique<DRW_Dictionary>();
        nod->handle = nodHandle;
        nod->m_entries.push_back(
            {"ACAD_GROUP", groupDictionaryHandle, Edge::SoftOwner});
        auto groups = std::make_unique<DRW_Dictionary>();
        groups->handle = groupDictionaryHandle;
        groups->parentHandle = nodHandle;
        groups->m_entries.push_back(
            {groupName, groupHandle, Edge::SoftOwner});
        return writer.setGeneratedDictionarySourceRecords(
            std::move(nod), std::move(groups));
    };
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-generated-group-objects-allocation-"
           + std::to_string(nonce));
    std::filesystem::create_directories(directory);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};
    const auto outputPath = directory / "group-objects.dxf";
    const std::string filename = outputPath.string();
    const auto outputBytes = [&outputPath]() {
        std::ifstream input(outputPath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto measure = [&](bool binary, long& allocations) {
        constexpr long allocationProbe = 1000000L;
        dx_data data;
        GroupObjectsWriter adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        adapter.armObjectAllocation = true;
        adapter.objectAllocationCountdown = allocationProbe;
        dxfRW writer(filename.c_str());
        adapter.dxfW = &writer;
        const bool setup = installGraph(writer);
        const bool written = setup
            && writer.write(&adapter, DRW::AC1027, binary);
        materialAllocationCountdown = -1;
        const bool measured = written && adapter.objectsCallbackReached
            && adapter.remainingAllocationCountdown > 0L
            && adapter.remainingAllocationCountdown <= allocationProbe;
        allocations = measured
            ? allocationProbe - adapter.remainingAllocationCountdown : 0L;
        adapter.dxfW = nullptr;
        return measured;
    };

    for (const bool binary : {false, true}) {
        long allocations = 0L;
        const bool calibrated = measure(binary, allocations)
            && allocations > 0L;
        bool everyOffsetRolledBack = calibrated;
        bool everyOffsetRetried = calibrated;
        long injectedFailures = 0L;
        bool retryDiagnosticPrinted = false;
        for (long allocation = 0;
             calibrated && allocation < allocations; ++allocation) {
            const std::string sentinel = "generated GROUP OBJECTS sentinel\n";
            {
                std::ofstream seed(outputPath,
                                   std::ios::binary | std::ios::trunc);
                seed << sentinel;
            }
            dx_data data;
            GroupObjectsWriter adapter;
            adapter.cData = &data;
            adapter.currentBlock = data.mBlock;
            adapter.armObjectAllocation = true;
            adapter.objectAllocationCountdown = allocation;
            dxfRW writer(filename.c_str());
            adapter.dxfW = &writer;
            const bool setup = installGraph(writer);
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool failed = setup
                && !writer.write(&adapter, DRW::AC1027, binary);
            materialAllocationCountdown = -1;
            const DRW_OperationDiagnostic diagnostic =
                writer.getLastDiagnostic();
            const bool allocationReported =
                (diagnostic.phase == DRW::OperationPhase::Allocation
                     && diagnostic.code == "allocation-failure")
                || (diagnostic.phase == DRW::OperationPhase::Emit
                    && diagnostic.code == "emit-failure");
            const bool rolledBack = failed && !adapter.objectsCallbackReached
                && materialFailedAllocations == failuresBefore + 1u
                && allocationReported && outputBytes() == sentinel
                && writer.getWritingContext()
                    ->sourceHandleToWrittenObjectMap.empty()
                && writer.getWritingContext()
                    ->sourceHandleToMintedMap.empty();
            everyOffsetRolledBack = everyOffsetRolledBack && rolledBack;
            if (rolledBack)
                ++injectedFailures;

            adapter.armObjectAllocation = false;
            adapter.objectsCallbackReached = false;
            const bool retried = rolledBack && setup
                && writer.write(&adapter, DRW::AC1027, binary)
                && adapter.objectsCallbackReached
                && writer.getError() == DRW::BAD_NONE;
            dx_data decoded;
            FixtureInterface reader;
            const bool readBack = retried
                && reader.fileImport(filename, &decoded, false);
            const auto root = std::find_if(
                reader.dictionaries.begin(), reader.dictionaries.end(),
                [](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == 0xCu
                        && std::count_if(dictionary.m_entries.begin(),
                            dictionary.m_entries.end(),
                            [](const DRW_Dictionary::Entry& entry) {
                                return entry.m_name == "ACAD_GROUP"
                                    && entry.m_handle == 0xDu;
                            }) == 1;
                });
            const auto groupDictionary = std::find_if(
                reader.dictionaries.begin(), reader.dictionaries.end(),
                [](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == 0xDu
                        && dictionary.parentHandle == 0xCu
                        && dictionary.m_entries.size() == 1u
                        && dictionary.m_entries.front().m_name
                            == "GROUP_OBJECTS_ALLOCATION_SWEEP";
                });
            const auto group = std::find_if(
                reader.groups.begin(), reader.groups.end(),
                [](const DRW_Group& value) {
                    // GROUP names are carried by their owner DICTIONARY;
                    // DRW_Group.name is not populated by this reader path.
                    return value.handle != 0u
                        && value.handle != DRW::NoHandle
                        && value.m_entityHandles.empty();
                });
            const bool rootMatched = root != reader.dictionaries.end();
            const bool groupDictionaryMatched =
                groupDictionary != reader.dictionaries.end();
            const bool groupMatched = reader.groups.size() == 1u
                && group != reader.groups.end();
            const bool entryMatched = groupDictionaryMatched && groupMatched
                && groupDictionary->m_entries.front().m_handle == group->handle;
            if (!retryDiagnosticPrinted && (!readBack || !rootMatched
                    || !groupDictionaryMatched || !groupMatched || !entryMatched)) {
                std::cerr << "Generated GROUP retry detail: encoding="
                          << (binary ? "binary" : "ASCII")
                          << " readBack=" << readBack << " root=" << rootMatched
                          << " groupDictionary=" << groupDictionaryMatched
                          << " group=" << groupMatched
                          << " entry=" << entryMatched
                          << " dictionaries=" << reader.dictionaries.size()
                          << " groups=" << reader.groups.size()
                          << " decodedDictionaries=" << decoded.dictionaries.size()
                          << " decodedGroups=" << decoded.groups.size()
                          << " rootEntries=";
                const auto rootRecord = std::find_if(
                    reader.dictionaries.begin(), reader.dictionaries.end(),
                    [](const DRW_Dictionary& dictionary) {
                        return dictionary.handle == 0xCu;
                    });
                if (rootRecord != reader.dictionaries.end())
                    for (const auto& entry : rootRecord->m_entries)
                        std::cerr << '[' << entry.m_name << '='
                                  << entry.m_handle << ']';
                std::cerr << '\n';
                retryDiagnosticPrinted = true;
            }
            everyOffsetRetried = everyOffsetRetried && readBack
                && rootMatched && groupDictionaryMatched && groupMatched
                && entryMatched;
            adapter.dxfW = nullptr;
        }
        t.expect(calibrated && everyOffsetRolledBack
                     && injectedFailures == allocations,
                 binary
                     ? "binary generated NOD/GROUP OBJECTS allocation sweep rolls back every calibrated allocation"
                     : "ASCII generated NOD/GROUP OBJECTS allocation sweep rolls back every calibrated allocation");
        t.expect(everyOffsetRetried,
                 binary
                     ? "binary generated NOD/GROUP OBJECTS allocation sweep retries each failure and reads the complete dictionary/GROUP graph"
                     : "ASCII generated NOD/GROUP OBJECTS allocation sweep retries each failure and reads the complete dictionary/GROUP graph");
    }
}

void testGeneratedImageDictionaryObjectsAllocationRetry(TestContext& t) {
    constexpr std::uint64_t importGeneration = 17u;
    constexpr std::uint32_t imageHandle = 0xD920u;
    constexpr std::uint32_t entityHandle = 0xD930u;
    constexpr std::uint32_t nodHandle = 0xD910u;
    constexpr std::uint32_t imageDictionaryHandle = 0xD911u;
    constexpr std::uint32_t imageReactorHandle = 0xD940u;
    const std::string imageName = "IMAGE_OBJECTS_ALLOCATION_SWEEP.png";
    using Edge = DRW_Dictionary::Entry::DxfHandleCode;
    class ImageObjectsWriter final : public dx_iface {
    public:
        void writeEntities() override {
            image = DRW_Image{};
            image.handle = 0xD930u;
            image.ref = 0xD920u;
            image.sizeu = 640.0;
            image.sizev = 480.0;
            image.secPoint = {1.0, 0.0, 0.0};
            image.vVector = {0.0, 1.0, 0.0};
            image.m_imageDefReactorHandle = imageReactorHandle;
            imageWritten = dxfW->writeImage(
                &image, "IMAGE_OBJECTS_ALLOCATION_SWEEP.png", 17u,
                0xD920u) != nullptr;
            if (armObjectAllocation)
                materialAllocationCountdown = objectAllocationCountdown;
        }
        void writeObjects() override {
            objectsCallbackReached = true;
            remainingAllocationCountdown = materialAllocationCountdown;
            materialAllocationCountdown = -1;
            dx_iface::writeObjects();
        }

        DRW_Image image;
        bool imageWritten {false};
        bool armObjectAllocation {false};
        long objectAllocationCountdown {0L};
        long remainingAllocationCountdown {-1L};
        bool objectsCallbackReached {false};
    };
    const auto installGraph = [&](dxfRW& writer) {
        dxfRW::ImageDefinitionPlanEntry plan;
        plan.importGeneration = importGeneration;
        plan.sourceHandle = imageHandle;
        plan.definition.handle = imageHandle;
        plan.definition.name = imageName;
        plan.definition.imgVersion = 2;
        plan.definition.u = 640.0;
        plan.definition.v = 480.0;
        plan.definition.up = 0.25;
        plan.definition.vp = 0.5;
        plan.definition.loaded = 1;
        plan.definition.resolution = 5;
        plan.definition.reactorHandles.push_back(imageReactorHandle);
        DRW_ImageDefinitionReactor reactor;
        reactor.handle = imageReactorHandle;
        reactor.parentHandle = entityHandle;
        reactor.m_classVersion = 2;
        reactor.appData = {{{102, std::string("{IMAGE_REACTOR_META")},
                            {1, std::string("selected-source-reactor")},
                            {102, std::string("}")}}};
        plan.selectedReactors.push_back(std::move(reactor));
        if (!writer.setImageDefinitionPlan({plan}))
            return false;
        auto nod = std::make_unique<DRW_Dictionary>();
        nod->handle = nodHandle;
        nod->m_entries.push_back(
            {"ACAD_IMAGE_DICT", imageDictionaryHandle, Edge::SoftOwner});
        auto images = std::make_unique<DRW_Dictionary>();
        images->handle = imageDictionaryHandle;
        images->parentHandle = nodHandle;
        images->m_entries.push_back(
            {"SOURCE_IMAGE", imageHandle, Edge::SoftOwner});
        if (!writer.setGeneratedDictionarySourceRecords(
                std::move(nod), nullptr, std::move(images), importGeneration))
            return false;
        writer.setHandleRemap({{nodHandle, 0xCu},
                               {imageDictionaryHandle, 0xEu},
                               {imageHandle, 0xFu}});
        return true;
    };
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-generated-image-objects-allocation-"
           + std::to_string(nonce));
    std::filesystem::create_directories(directory);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};
    const auto outputPath = directory / "image-objects.dxf";
    const std::string filename = outputPath.string();
    const auto outputBytes = [&outputPath]() {
        std::ifstream input(outputPath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto measure = [&](bool binary, long& allocations) {
        constexpr long allocationProbe = 1000000L;
        dx_data data;
        ImageObjectsWriter adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        adapter.armObjectAllocation = true;
        adapter.objectAllocationCountdown = allocationProbe;
        dxfRW writer(filename.c_str());
        adapter.dxfW = &writer;
        const bool setup = installGraph(writer);
        const bool written = setup
            && writer.write(&adapter, DRW::AC1027, binary);
        materialAllocationCountdown = -1;
        const bool measured = written && adapter.imageWritten
            && adapter.objectsCallbackReached
            && adapter.remainingAllocationCountdown > 0L
            && adapter.remainingAllocationCountdown <= allocationProbe;
        allocations = measured
            ? allocationProbe - adapter.remainingAllocationCountdown : 0L;
        adapter.dxfW = nullptr;
        return measured;
    };

    for (const bool binary : {false, true}) {
        long allocations = 0L;
        const bool calibrated = measure(binary, allocations)
            && allocations > 0L;
        bool everyOffsetRolledBack = calibrated;
        bool everyOffsetRetried = calibrated;
        long injectedFailures = 0L;
        for (long allocation = 0;
             calibrated && allocation < allocations; ++allocation) {
            const std::string sentinel =
                "generated IMAGE OBJECTS sentinel\n";
            {
                std::ofstream seed(outputPath,
                                   std::ios::binary | std::ios::trunc);
                seed << sentinel;
            }
            dx_data data;
            ImageObjectsWriter adapter;
            adapter.cData = &data;
            adapter.currentBlock = data.mBlock;
            adapter.armObjectAllocation = true;
            adapter.objectAllocationCountdown = allocation;
            dxfRW writer(filename.c_str());
            adapter.dxfW = &writer;
            const bool setup = installGraph(writer);
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool failed = setup
                && !writer.write(&adapter, DRW::AC1027, binary);
            materialAllocationCountdown = -1;
            const DRW_OperationDiagnostic diagnostic =
                writer.getLastDiagnostic();
            const bool allocationReported =
                (diagnostic.phase == DRW::OperationPhase::Allocation
                     && diagnostic.code == "allocation-failure")
                || (diagnostic.phase == DRW_OperationPhase::Emit
                    && diagnostic.code == "emit-failure");
            const bool rolledBack = failed && adapter.imageWritten
                && !adapter.objectsCallbackReached
                && materialFailedAllocations == failuresBefore + 1u
                && allocationReported && outputBytes() == sentinel
                && writer.getWritingContext()
                    ->sourceHandleToWrittenObjectMap.empty()
                && writer.getWritingContext()
                    ->sourceHandleToMintedMap.empty();
            everyOffsetRolledBack = everyOffsetRolledBack && rolledBack;
            if (rolledBack)
                ++injectedFailures;

            adapter.armObjectAllocation = false;
            adapter.image = DRW_Image{};
            adapter.imageWritten = false;
            adapter.objectsCallbackReached = false;
            const bool retried = rolledBack && setup
                && writer.write(&adapter, DRW::AC1027, binary)
                && adapter.imageWritten && adapter.objectsCallbackReached
                && writer.getError() == DRW::BAD_NONE;
            dx_data decoded;
            FixtureInterface reader;
            const bool readBack = retried
                && reader.fileImport(filename, &decoded, false)
                && decoded.mBlock->ent.size() == 1u;
            const auto* image = readBack
                ? dynamic_cast<const DRW_Image*>(decoded.mBlock->ent.front())
                : nullptr;
            const DRW_ImageDef* definition = image == nullptr ? nullptr
                : decoded.findImageDefinition(decoded.importGeneration,
                                              image->ref);
            const auto root = std::find_if(
                reader.dictionaries.begin(), reader.dictionaries.end(),
                [](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == 0xCu
                        && dictionary.parentHandle == 0u
                        && std::any_of(
                            dictionary.m_entries.begin(),
                            dictionary.m_entries.end(),
                            [](const DRW_Dictionary::Entry& entry) {
                                return entry.m_name == "ACAD_IMAGE_DICT"
                                    && entry.m_handle == 0xEu;
                            });
                });
            const auto imageDictionary = std::find_if(
                reader.dictionaries.begin(), reader.dictionaries.end(),
                [](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == 0xEu
                        && dictionary.parentHandle == 0xCu
                        && dictionary.m_entries.size() == 1u
                        && dictionary.m_entries.front().m_name
                            == "SOURCE_IMAGE";
                });
            const bool graphMatched = image != nullptr
                && definition != nullptr && definition->name == imageName
                && root != reader.dictionaries.end()
                && imageDictionary != reader.dictionaries.end()
                && imageDictionary->m_entries.front().m_handle == image->ref;
            const auto reactor = decoded.imageDefinitionReactors.begin();
            const bool reactorMatched = readBack
                && decoded.imageDefinitionReactors.size() == 1u
                && reactor != decoded.imageDefinitionReactors.end()
                && image != nullptr
                && reactor->second.handle == image->m_imageDefReactorHandle
                && reactor->second.parentHandle == image->handle
                && reactor->second.m_classVersion == 2
                && reactor->second.appData.size() == 1u
                && reactor->second.appData.front().size() == 3u
                && std::next(reactor->second.appData.front().begin())->c_str()
                    != nullptr
                && std::string(std::next(
                       reactor->second.appData.front().begin())->c_str())
                    == "selected-source-reactor";
            everyOffsetRetried = everyOffsetRetried && readBack && graphMatched;
            everyOffsetRetried = everyOffsetRetried && reactorMatched;
            adapter.dxfW = nullptr;
        }
        std::cout << "IMAGE OBJECTS allocations: binary=" << binary
                  << " count=" << allocations
                  << " injected=" << injectedFailures << '\n';
        t.expect(calibrated && everyOffsetRolledBack
                     && injectedFailures == allocations,
                 binary
                     ? "binary generated NOD/IMAGE OBJECTS allocation sweep rolls back every calibrated allocation"
                     : "ASCII generated NOD/IMAGE OBJECTS allocation sweep rolls back every calibrated allocation");
        t.expect(everyOffsetRetried,
                 binary
                     ? "binary generated NOD/IMAGE OBJECTS allocation sweep retries and reads the complete IMAGEDEF graph"
                     : "ASCII generated NOD/IMAGE OBJECTS allocation sweep retries and reads the complete IMAGEDEF graph");
    }
}

void testImageDefinitionPlanResourceBounds(TestContext& t) {
    const auto makePlan = [](std::uint32_t handle,
                             const std::string& name) {
        dxfRW::ImageDefinitionPlanEntry entry;
        entry.importGeneration = 7u;
        entry.sourceHandle = handle;
        entry.definition.handle = handle;
        entry.definition.name = name;
        entry.definition.imgVersion = 2;
        entry.definition.loaded = 1;
        entry.definition.resolution = 5;
        entry.definition.reactorHandles.push_back(handle + 1u);
        entry.definition.reactors.emplace(
            "A" + std::to_string(handle + 1u),
            "A" + std::to_string(handle));
        DRW_ImageDefinitionReactor reactor;
        reactor.handle = handle + 2u;
        reactor.parentHandle = handle;
        reactor.name = "IMAGE_REACTOR_META";
        reactor.m_classVersion = 2;
        entry.selectedReactors.push_back(std::move(reactor));
        return entry;
    };
    const std::vector<dxfRW::ImageDefinitionPlanEntry> smallPlan{
        makePlan(0xA100u, "image-plan-small.png")};
    std::size_t smallBytes = 0u;
    std::size_t smallItems = 0u;
    const bool smallMeasured =
        DxfGroupSetterTestAccess::estimateImageDefinitionPlan(
            smallPlan, DRW::kMaxDxfTypedTableRetainedBytes,
            smallBytes, smallItems);
    std::size_t exactSmallBytes = 0u;
    std::size_t exactSmallItems = 0u;
    const bool exactSmallAccepted = smallMeasured
        && DxfGroupSetterTestAccess::estimateImageDefinitionPlan(
            smallPlan, smallBytes, exactSmallBytes, exactSmallItems)
        && exactSmallBytes == smallBytes && exactSmallItems == smallItems;
    std::size_t belowSmallBytes = 0u;
    std::size_t belowSmallItems = 0u;
    const bool belowSmallRejected = smallMeasured && smallBytes > 0u
        && !DxfGroupSetterTestAccess::estimateImageDefinitionPlan(
            smallPlan, smallBytes - 1u,
            belowSmallBytes, belowSmallItems);

    auto exactBytePlan = makePlan(0xA200u, "image-plan-bound.png");
    std::vector<dxfRW::ImageDefinitionPlanEntry> exactBytePlans;
    exactBytePlans.push_back(std::move(exactBytePlan));
    std::size_t initialPlanBytes = 0u;
    std::size_t initialPlanItems = 0u;
    const bool initialPlanMeasured =
        DxfGroupSetterTestAccess::estimateImageDefinitionPlan(
            exactBytePlans, DRW::kMaxDxfTypedTableRetainedBytes,
            initialPlanBytes, initialPlanItems);
    bool exactBytePlanAccepted = false;
    bool overBytePlanRejected = false;
    bool overByteSetterPreservedPrior = false;
    if (initialPlanMeasured
        && initialPlanBytes < DRW::kMaxDxfTypedTableRetainedBytes) {
        const std::size_t additionalBytes =
            DRW::kMaxDxfTypedTableRetainedBytes - initialPlanBytes;
        exactBytePlans.front().definition.name.assign(
            exactBytePlans.front().definition.name.size() + additionalBytes,
            'i');
        std::size_t exactPlanBytes = 0u;
        std::size_t exactPlanItems = 0u;
        exactBytePlanAccepted =
            DxfGroupSetterTestAccess::estimateImageDefinitionPlan(
                exactBytePlans,
                DRW::kMaxDxfTypedTableRetainedBytes,
                exactPlanBytes, exactPlanItems)
            && exactPlanBytes == DRW::kMaxDxfTypedTableRetainedBytes;
        exactBytePlans.front().definition.name.push_back('i');
        std::size_t overPlanBytes = 0u;
        std::size_t overPlanItems = 0u;
        overBytePlanRejected =
            !DxfGroupSetterTestAccess::estimateImageDefinitionPlan(
                exactBytePlans,
                DRW::kMaxDxfTypedTableRetainedBytes,
                overPlanBytes, overPlanItems);
        dxfRW byteBoundCodec("");
        const bool priorInstalled =
            byteBoundCodec.setImageDefinitionPlan(smallPlan);
        const bool overRejected =
            !byteBoundCodec.setImageDefinitionPlan(exactBytePlans);
        overByteSetterPreservedPrior = priorInstalled && overRejected
            && DxfGroupSetterTestAccess::imageDefinitionPlanCount(
                   byteBoundCodec) == 1u
            && DxfGroupSetterTestAccess::hasImageDefinitionPlan(
                   byteBoundCodec, {7u, 0xA100u});
    }
    t.expect(exactSmallAccepted && belowSmallRejected
                 && exactBytePlanAccepted && overBytePlanRejected
                 && overByteSetterPreservedPrior,
             "IMAGEDEF plan estimator accepts exact byte budget and rejects one byte over before changing the active plan");

    dxfRW codec("");
    const bool priorInstalled = codec.setImageDefinitionPlan(smallPlan);
    std::vector<dxfRW::ImageDefinitionPlanEntry> constCandidate{
        makePlan(0xA300u, "image-plan-const-retry.png")};
    constCandidate.front().definition.reactorHandles.clear();
    constCandidate.front().definition.reactors.clear();
    constCandidate.front().selectedReactors.clear();
    const std::size_t constFailuresBefore = materialFailedAllocations;
    bool constAllocationFailed = false;
    {
        MaterialAllocationFailure failMapNode(0);
        constAllocationFailed =
            !codec.setImageDefinitionPlan(constCandidate);
    }
    const bool constFailurePreservedPrior = constAllocationFailed
        && materialFailedAllocations > constFailuresBefore
        && DxfGroupSetterTestAccess::imageDefinitionPlanCount(codec) == 1u
        && DxfGroupSetterTestAccess::hasImageDefinitionPlan(
            codec, {7u, 0xA100u});

    std::vector<dxfRW::ImageDefinitionPlanEntry> moveCandidate{
        makePlan(0xA400u, "image-plan-move-first.png"),
        makePlan(0xA500u, "image-plan-move-second.png")};
    for (dxfRW::ImageDefinitionPlanEntry& entry : moveCandidate) {
        entry.definition.reactorHandles.clear();
        entry.definition.reactors.clear();
        entry.selectedReactors.clear();
    }
    const std::size_t moveFailuresBefore = materialFailedAllocations;
    bool moveAllocationFailed = false;
    {
        MaterialAllocationFailure failSecondNode(1);
        moveAllocationFailed =
            !codec.setImageDefinitionPlan(std::move(moveCandidate));
    }
    const bool moveFailurePreservedInput = moveAllocationFailed
        && materialFailedAllocations > moveFailuresBefore
        && moveCandidate.size() == 2u
        && moveCandidate[0].sourceHandle == 0xA400u
        && moveCandidate[0].definition.name == "image-plan-move-first.png"
        && moveCandidate[1].sourceHandle == 0xA500u
        && moveCandidate[1].definition.name == "image-plan-move-second.png"
        && DxfGroupSetterTestAccess::imageDefinitionPlanCount(codec) == 1u
        && DxfGroupSetterTestAccess::hasImageDefinitionPlan(
            codec, {7u, 0xA100u});
    const bool moveRetry = codec.setImageDefinitionPlan(
            std::move(moveCandidate))
        && DxfGroupSetterTestAccess::imageDefinitionPlanCount(codec) == 2u
        && DxfGroupSetterTestAccess::hasImageDefinitionPlan(
            codec, {7u, 0xA400u})
        && DxfGroupSetterTestAccess::hasImageDefinitionPlan(
            codec, {7u, 0xA500u});
    const std::size_t overRecordCount =
        DRW::kMaxDxfTypedTableRecords + 1u;
    std::vector<dxfRW::ImageDefinitionPlanEntry> overCountPlan(
        overRecordCount);
    dxfRW countCodec("");
    const bool countPriorInstalled =
        countCodec.setImageDefinitionPlan(smallPlan);
    const bool constCountRefused =
        !countCodec.setImageDefinitionPlan(overCountPlan);
    const bool constCountPreserved = constCountRefused
        && overCountPlan.size() == overRecordCount
        && DxfGroupSetterTestAccess::imageDefinitionPlanCount(countCodec) == 1u
        && DxfGroupSetterTestAccess::hasImageDefinitionPlan(
            countCodec, {7u, 0xA100u});
    const bool moveCountRefused =
        !countCodec.setImageDefinitionPlan(std::move(overCountPlan));
    const bool moveCountPreserved = moveCountRefused
        && overCountPlan.size() == overRecordCount
        && DxfGroupSetterTestAccess::imageDefinitionPlanCount(countCodec) == 1u
        && DxfGroupSetterTestAccess::hasImageDefinitionPlan(
            countCodec, {7u, 0xA100u});
    t.expect(priorInstalled && constFailurePreservedPrior
                 && moveFailurePreservedInput && moveRetry,
             "IMAGEDEF plan const/move allocation failure preserves prior state and caller values until a complete allocation retry");
    t.expect(countPriorInstalled && constCountPreserved
                 && moveCountPreserved,
             "100,001-entry IMAGEDEF const/move plan setters refuse before walking or consuming the vector and preserve prior state");
}

void testImageAdjustmentAdmission(TestContext& t,
                                  const std::filesystem::path* retained = nullptr,
                                  bool retainedBinary = false) {
    class RasterInterface final : public dx_iface {
    public:
        void writeEntities() override {
            before = dxfW->highWaterHandle();
            rasterWritten = wipeout ? dxfW->writeWipeout(&mask)
                : dxfW->writeImage(&image, imageName) != nullptr;
            after = dxfW->highWaterHandle();
            suffixWritten = dxfW->writeLine(&suffix);
            afterSuffix = dxfW->highWaterHandle();
        }
        DRW_Image image;
        DRW_Wipeout mask;
        DRW_Line suffix;
        std::string imageName;
        bool wipeout{false}, rasterWritten{false}, suffixWritten{false};
        std::uint32_t before{0}, after{0}, afterSuffix{0};
    } adapter;
    class RasterReader final : public dx_iface {
    public:
        void addImage(const DRW_Image* image) override {
            if (image != nullptr) rasters.push_back(*image);
            dx_iface::addImage(image);
        }
        void addWipeout(const DRW_Wipeout* mask) override {
            if (mask != nullptr) rasters.push_back(*mask);
        }
        void addLine(const DRW_Line& line) override {
            lines.push_back(line);
            dx_iface::addLine(line);
        }
        std::vector<DRW_Image> rasters;
        std::vector<DRW_Line> lines;
    };
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-image-adjustments-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    const std::string filename = path.string();
    for (const bool binary : {false, true}) {
        for (const bool wipeout : {false, true}) {
            for (int field = 0; field != 3; ++field) {
                for (const int value : {-1, 0, 100, 101, 255, 256}) {
                    dx_data source;
                    source.headerC.addInt("$MEASUREMENT", 1, 70);
                    const auto* const headerValue = source.headerC.vars.at("$MEASUREMENT");
                    adapter.cData = &source;
                    adapter.currentBlock = source.mBlock;
                    adapter.image = DRW_Image();
                    adapter.mask = DRW_Wipeout();
                    adapter.wipeout = wipeout;
                    adapter.imageName = binary
                        ? "virtual.folder\\nested/adjustment_control"
                        : "virtual.folder\\nested/adjustment.control.png";
                    DRW_Image& raster = wipeout ? static_cast<DRW_Image&>(adapter.mask) : adapter.image;
                    raster.handle = 0xB100u;
                    raster.secPoint = {1, 0, 0};
                    raster.vVector = {0, 1, 0};
                    raster.sizeu = 4;
                    raster.sizev = 3;
                    raster.appData = {{{102, std::string("{IMAGE_CONTROL")},
                        {1, std::string("caller-metadata")}, {102, std::string("}")}}};
                    if (wipeout) raster.clipPath = {{0, 0, 0}, {4, 0, 0}, {0, 3, 0}};
                    int* adjustment = field == 0 ? &raster.brightness
                        : field == 1 ? &raster.contrast : &raster.fade;
                    *adjustment = value;
                    const DRW_Image before(raster);
                    adapter.suffix = DRW_Line();
                    adapter.suffix.handle = 0xB200u;
                    adapter.suffix.basePoint = {34, 35, 36};
                    adapter.suffix.secPoint = {37, 38, 39};
                    { std::ofstream seed(path, std::ios::binary); seed << "raster destination sentinel\n"; }
                    dxfRW writer(filename.c_str());
                    adapter.dxfW = &writer;
                    t.expect(writer.reserveHandle(0xE200u), "raster control reserves a persistent identity");
                    writer.setHandleRemap({{0xE100u, 0xE101u}});
                    const bool valid = value >= 0 && value <= 100;
                    t.expect(writer.write(&adapter, DRW::AC1027, binary) == valid
                                 && adapter.rasterWritten == valid && adapter.suffixWritten == valid,
                             "DXF IMAGE/WIPEOUT adjustments admit exactly 0..100 in both encodings");
                    const auto headerUnchanged = [&]() {
                        return source.headerC.vars.size() == 1
                            && source.headerC.vars.at("$MEASUREMENT") == headerValue
                            && headerValue->type() == DRW_Variant::INTEGER
                            && headerValue->content.i == 1;
                    };
                    t.expect(headerUnchanged() && *adjustment == value
                                 && raster.ref == before.ref && raster.m_imageDefReactorHandle == before.m_imageDefReactorHandle
                                 && raster.appData.size() == 1 && raster.appData.front().size() == 3
                                 && std::string(raster.appData.front().front().c_str()) == "{IMAGE_CONTROL"
                                 && std::string(std::next(raster.appData.front().begin())->c_str()) == "caller-metadata"
                                 && raster.clipPath.size() == before.clipPath.size(),
                             "raster admission retains caller payload/carriers and source HEADER ownership");
                    if (!valid) {
                        std::ifstream preserved(path, std::ios::binary);
                        t.expect(std::string(std::istreambuf_iterator<char>(preserved), {}) == "raster destination sentinel\n"
                                     && adapter.before == adapter.after && adapter.after == adapter.afterSuffix
                                     && raster.handle == 0xB100u && adapter.suffix.handle == 0xB200u,
                                 "rejected raster allocates no identities/reactors or suffix and preserves destination");
                        const auto* context = writer.getWritingContext();
                        t.expect(context->sourceHandleToMintedMap.empty()
                                     && context->writtenSourceEntityHandles.empty()
                                     && writer.remapHandle(0xE100u) == 0xE101u
                                     && writer.getError() == DRW::BAD_OPEN
                                     && writer.getLastDiagnostic().code == "emit-failure",
                                 "raster failure drops derived identities but preserves setup and first diagnostic");
                        preserved.close();
                        *adjustment = 0;
                        t.expect(writer.write(&adapter, DRW::AC1027, binary)
                                     && adapter.rasterWritten && adapter.suffixWritten && headerUnchanged()
                                     && writer.getError() == DRW::BAD_NONE,
                                 "correcting only adjustment permits exact same-writer same-model retry");
                    }
                    std::vector<TableOwnerRecord> records;
                    t.expect(readTableOwnerRecords(path, binary, records, false, false, true),
                             "raster scalar framing reaches EOF");
                    const auto record = std::find_if(records.begin(), records.end(), [wipeout](const auto& entry) {
                        return entry.kind == (wipeout ? "WIPEOUT" : "IMAGE");
                    });
                    t.expect(record != records.end()
                                 && groupValue(record->groups, 281) == std::to_string(raster.brightness)
                                 && groupValue(record->groups, 282) == std::to_string(raster.contrast)
                                 && groupValue(record->groups, 283) == std::to_string(raster.fade),
                             "accepted boundaries retain exact I16 adjustment tags without clamping");
                    for (const std::string kind : {"IMAGEDEF", "IMAGEDEF_REACTOR"}) {
                        t.expect(std::count_if(records.begin(), records.end(), [&kind](const auto& entry) {
                            return entry.kind == kind;
                        }) == (wipeout ? 0 : 1), "only accepted IMAGE publishes one definition and reactor");
                    }
                    if (!wipeout) {
                        const auto imageDefRecord = std::find_if(records.begin(), records.end(),
                            [](const auto& entry) { return entry.kind == "IMAGEDEF"; });
                        const std::string imageDefHandle = imageDefRecord == records.end()
                            ? std::string{} : groupValue(imageDefRecord->groups, 5);
                        const auto imageDictionary = std::find_if(records.begin(), records.end(),
                            [&imageDefHandle](const auto& entry) {
                                if (entry.kind != "DICTIONARY") return false;
                                return std::any_of(entry.groups.begin(), entry.groups.end(),
                                    [&imageDefHandle](const auto& group) {
                                        return group.first == 350 && group.second == imageDefHandle;
                                    });
                            });
                        t.expect(imageDefRecord != records.end()
                                     && imageDictionary != records.end()
                                     && groupValue(imageDictionary->groups, 3)
                                         == (binary ? "adjustment_control" : "adjustment.control"),
                                 "IMAGEDEF dictionary key strips path and final extension without changing the name");
                    }
                    RasterReader reader;
                    dx_data decoded;
                    t.expect(reader.fileImport(filename, &decoded, false) && reader.rasters.size() == 1
                                 && reader.lines.size() == 1 && reader.lines.front().basePoint.x == 34,
                             "accepted raster plus suffix LINE reaches public callbacks");
                    if (reader.rasters.size() == 1) {
                        const auto& read = reader.rasters.front();
                        t.expect(read.brightness == raster.brightness && read.contrast == raster.contrast
                                     && read.fade == raster.fade,
                                 "public DXF raster readback keeps valid stored adjustment values");
                    }
                    if (retained != nullptr && !wipeout && binary == retainedBinary && field == 2 && value == 100)
                        std::filesystem::copy_file(path, *retained, std::filesystem::copy_options::overwrite_existing);
                    adapter.dxfW = nullptr;
                }
            }
        }
    }
}

void testImageBoundaryAdmission(TestContext& t) {
    class ImageWithParsedBoundary final : public DRW_Image {
    public:
        void setParsedCount(std::int32_t count) { m_declaredClipVertexCount = count; }
    };
    class ImageWriter final : public dx_iface {
    public:
        void writeEntities() override {
            accepted = dxfW->writeImage(&image, "boundary.png") != nullptr;
        }
        ImageWithParsedBoundary image;
        bool accepted = false;
    };
    class ImageReader final : public dx_iface {
    public:
        void addImage(const DRW_Image* image) override {
            if (image) images.push_back(*image);
        }
        std::vector<DRW_Image> images;
    };
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto path = std::filesystem::temp_directory_path()
        / ("libdxfrw-image-boundary-" + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    DRW_Image defaultRectangle;
    defaultRectangle.m_clipBoundaryType = 1;
    t.expect(defaultRectangle.hasValidDxfOutputClipBoundary(),
             "IMAGE output accepts omitted default rectangle coordinates");
    for (bool binary : {false, true}) {
        // Exercise count mismatch, explicit type/cardinality mismatch and
        // an unfinished vertex through tolerant import and callback copies.
        for (int malformedProfile = 0; malformedProfile < 3; ++malformedProfile) {
            std::ofstream stream(path, std::ios::binary | std::ios::trunc);
            if (binary) stream.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
            std::unique_ptr<dxfWriter> tags = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
            tags->setVersion("AC1024", true);
            bool written = tags->writeString(0, "SECTION")
                && tags->writeString(2, "HEADER")
                && tags->writeString(9, "$ACADVER")
                && tags->writeString(1, "AC1024")
                && tags->writeString(0, "ENDSEC")
                && tags->writeString(0, "SECTION")
                && tags->writeString(2, "ENTITIES")
                && tags->writeString(0, "IMAGE")
                && tags->writeString(5, "B100")
                && tags->writeString(8, "0")
                && tags->writeString(100, "AcDbRasterImage")
                && tags->writeDouble(13, 8) && tags->writeDouble(23, 6)
                && tags->writeInt16(71, 1)
                && tags->writeInt32(91, malformedProfile == 2 ? 2 : 3)
                && tags->writeDouble(14, 1) && tags->writeDouble(24, 2)
                && tags->writeDouble(14, 3);
            if (malformedProfile != 2) written = written && tags->writeDouble(24, 4);
            if (malformedProfile == 1) written = written
                && tags->writeDouble(14, 5) && tags->writeDouble(24, 6);
            written = written && tags->writeString(0, "ENDSEC")
                && tags->writeString(0, "EOF");
            tags.reset(); stream.close();
            t.expect(written && stream.good(), "malformed IMAGE input is authored");
            ImageReader reader; dx_data decoded;
            const bool loaded = reader.fileImport(path.string(), &decoded, false);
            t.expect(loaded && reader.images.size() == 1,
                     "tolerant IMAGE import still delivers malformed boundary");
            if (loaded && reader.images.size() == 1) {
                DRW_Image copied(reader.images.front());
                t.expect(!copied.hasValidDxfOutputClipBoundary(),
                         "incomplete IMAGE source marker survives callback copies");
                dx_data data; ImageWriter adapter;
                adapter.cData = &data; adapter.currentBlock = data.mBlock;
                static_cast<DRW_Image&>(adapter.image) = copied;
                { std::ofstream seed(path, std::ios::binary | std::ios::trunc);
                  seed << "malformed source sentinel\n"; }
                const std::string filename = path.string();
                dxfRW writer(filename.c_str()); adapter.dxfW = &writer;
                const bool refused = !writer.write(&adapter, DRW::AC1024, binary);
                std::ifstream preserved(path, std::ios::binary);
                const std::string bytes{std::istreambuf_iterator<char>(preserved), {}};
                t.expect(refused && !adapter.accepted && bytes == "malformed source sentinel\n",
                         "incomplete imported IMAGE refuses output atomically");
                preserved.close();
                adapter.image.clipPath = {{1, 2}, {3, 4}};
                adapter.image.acceptCorrectedDxfClipBoundary();
                t.expect(writer.write(&adapter, DRW::AC1024, binary) && adapter.accepted,
                         "explicit IMAGE boundary correction allows same-writer retry");
                ImageReader checked; dx_data checkedData;
                const bool reloaded = checked.fileImport(filename, &checkedData, false);
                t.expect(reloaded && checked.images.size() == 1
                             && checked.images.front().hasValidClipBoundary()
                             && checked.images.front().clipPath.size() == 2,
                         "corrected imported IMAGE boundary reads back completely");
            }
        }
        // Preserve tolerant handling of omitted default fields and of a
        // producer omitting group 71 while supplying two rectangle points.
        for (int omittedProfile = 0; omittedProfile < 3; ++omittedProfile) {
            std::ofstream stream(path, std::ios::binary | std::ios::trunc);
            if (binary) stream.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
            std::unique_ptr<dxfWriter> tags = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
            tags->setVersion("AC1024", true);
            bool written = tags->writeString(0, "SECTION")
                && tags->writeString(2, "HEADER")
                && tags->writeString(9, "$ACADVER")
                && tags->writeString(1, "AC1024")
                && tags->writeString(0, "ENDSEC")
                && tags->writeString(0, "SECTION")
                && tags->writeString(2, "ENTITIES")
                && tags->writeString(0, "IMAGE")
                && tags->writeString(5, "B100")
                && tags->writeString(8, "0")
                && tags->writeString(100, "AcDbRasterImage")
                && tags->writeDouble(13, 8) && tags->writeDouble(23, 6);
            if (omittedProfile == 1) written = written && tags->writeInt16(71, 1);
            if (omittedProfile == 2)
                written = written && tags->writeInt32(91, 2)
                    && tags->writeDouble(14, 1) && tags->writeDouble(24, 2)
                    && tags->writeDouble(14, 3) && tags->writeDouble(24, 4);
            written = written && tags->writeString(0, "ENDSEC")
                && tags->writeString(0, "EOF");
            tags.reset(); stream.close();
            ImageReader reader; dx_data decoded;
            const bool loaded = written && stream.good()
                && reader.fileImport(path.string(), &decoded, false);
            t.expect(loaded && reader.images.size() == 1,
                     "IMAGE input tolerates omitted default clipping fields");
            if (!loaded || reader.images.size() != 1) continue;
            dx_data data; ImageWriter adapter;
            adapter.cData = &data; adapter.currentBlock = data.mBlock;
            static_cast<DRW_Image&>(adapter.image) = reader.images.front();
            const std::string filename = path.string();
            dxfRW writer(filename.c_str()); adapter.dxfW = &writer;
            const bool emitted = writer.write(&adapter, DRW::AC1024, binary);
            ImageReader checked; dx_data checkedData;
            const bool reloaded = emitted && checked.fileImport(filename, &checkedData, false);
            t.expect(reloaded && adapter.accepted && checked.images.size() == 1
                         && checked.images.front().m_clipBoundaryType == 1
                         && checked.images.front().clipPath.size() == 2
                         && checked.images.front().clipPath[0].x == (omittedProfile == 2 ? 1 : -0.5)
                         && checked.images.front().clipPath[1].x == (omittedProfile == 2 ? 3 : 7.5),
                     "IMAGE output retains tolerated or default rectangle vertices");
        }
        {
            dx_data data;
            ImageWriter adapter;
            adapter.cData = &data; adapter.currentBlock = data.mBlock;
            adapter.image.handle = 0xB100u;
            adapter.image.secPoint = {1, 0, 0}; adapter.image.vVector = {0, 1, 0};
            adapter.image.sizeu = 8; adapter.image.sizev = 6;
            adapter.image.m_clipBoundaryType = 1;
            const std::string filename = path.string();
            dxfRW writer(filename.c_str()); adapter.dxfW = &writer;
            const bool emitted = writer.write(&adapter, DRW::AC1024, binary);
            ImageReader reader; dx_data decoded;
            const bool loaded = emitted && reader.fileImport(filename, &decoded, false);
            t.expect(loaded && adapter.accepted && reader.images.size() == 1
                         && reader.images[0].m_clipBoundaryType == 1
                         && reader.images[0].clipPath.size() == 2
                         && reader.images[0].clipPath[0].x == -0.5
                         && reader.images[0].clipPath[1].x == 7.5
                         && reader.images[0].clipPath[1].y == 5.5,
                     "IMAGE output applies documented default rectangle corners");
        }
        for (int profile = 0; profile < 4; ++profile) {
            dx_data data;
            ImageWriter adapter;
            adapter.cData = &data; adapter.currentBlock = data.mBlock;
            adapter.image.handle = 0xB100u;
            adapter.image.secPoint = {1, 0, 0}; adapter.image.vVector = {0, 1, 0};
            adapter.image.sizeu = 8; adapter.image.sizev = 6;
            adapter.image.m_clipBoundaryType = profile == 0 || profile == 3 ? 0 : profile;
            adapter.image.clipPath = profile == 0
                ? std::vector<DRW_Coord>{{1, 2}}
                : profile == 1 ? std::vector<DRW_Coord>{{1, 2}, {3, 4}, {5, 6}}
                               : std::vector<DRW_Coord>{{1, 2}, {3, 4}};
            if (profile == 3) adapter.image.setParsedCount(2);
            { std::ofstream seed(path, std::ios::binary); seed << "boundary sentinel\n"; }
            const std::string filename = path.string();
            dxfRW writer(filename.c_str()); adapter.dxfW = &writer;
            const bool refused = !writer.write(&adapter, DRW::AC1024, binary);
            std::ifstream preserved(path, std::ios::binary);
            const std::string bytes{std::istreambuf_iterator<char>(preserved), {}};
            t.expect(refused && !adapter.accepted && bytes == "boundary sentinel\n"
                         && adapter.image.handle == 0xB100u,
                     "invalid IMAGE boundary refuses atomically without changing its source");
            preserved.close();
            adapter.image.m_clipBoundaryType = profile == 2 ? 2 : profile == 3 ? 1 : 0;
            adapter.image.clipPath = profile == 2
                ? std::vector<DRW_Coord>{{1, 2}, {3, 4}, {5, 6}}
                : std::vector<DRW_Coord>{{1, 2}, {3, 4}};
            t.expect(writer.write(&adapter, DRW::AC1024, binary) && adapter.accepted,
                     "corrected IMAGE boundary retries with the same writer");
            ImageReader reader; dx_data decoded;
            const bool loaded = reader.fileImport(filename, &decoded, false);
            t.expect(loaded && reader.images.size() == 1
                         && reader.images[0].m_clipBoundaryType == (profile == 2 ? 2 : 1)
                         && reader.images[0].clipPath.size() == adapter.image.clipPath.size()
                         && std::equal(reader.images[0].clipPath.begin(),
                                       reader.images[0].clipPath.end(),
                                       adapter.image.clipPath.begin(),
                                       [](const DRW_Coord& a, const DRW_Coord& b) {
                                           return a.x == b.x && a.y == b.y;
                                       }),
                     "corrected IMAGE boundary retains its type and vertices on readback");
        }
    }
}

std::vector<DRW_Wipeout> wipeoutPayloadControls() {
    std::vector<DRW_Wipeout> masks;
    for (const bool polygon : {false, true}) for (const bool inverted : {false, true}) {
        DRW_Wipeout mask;
        const double index = static_cast<double>(masks.size());
        mask.handle = 0xC100u + static_cast<std::uint32_t>(masks.size());
        mask.basePoint = {13 + index, 17, 19};
        mask.secPoint = {8, 1, 2}; mask.vVector = {3, 6, 4};
        mask.sizeu = 16; mask.sizev = 12; mask.m_displayProps = 7;
        mask.clip = 1; mask.brightness = 59; mask.contrast = 61; mask.fade = 7;
        mask.m_clipBoundaryType = polygon ? 2 : 1; mask.clipMode = inverted;
        mask.clipPath = polygon
            ? std::vector<DRW_Coord>{{-0.5, -0.5}, {8.5, -0.5}, {5.5, 10.5}, {-0.5, -0.5}}
            : std::vector<DRW_Coord>{{1.5, 2.5}, {9.5, 8.5}};
        mask.appData = {{{102, std::string("{MASK_METADATA")},
            {100, std::string("AcDbRasterImage")}, {1, std::string("owned application data")},
            {102, std::string("}")}}};
        mask.extData.push_back(std::make_shared<DRW_Variant>(1001, "MASK_APP"));
        mask.extData.push_back(std::make_shared<DRW_Variant>(1000, "mask " + std::to_string(masks.size())));
        masks.push_back(mask);
    }
    return masks;
}

class WipeoutPayloadWriter final : public dx_iface {
public:
    void writeEntities() override {
        before = dxfW->highWaterHandle();
        accepted = true;
        for (auto& mask : masks) accepted = dxfW->writeWipeout(&mask) && accepted;
        after = dxfW->highWaterHandle();
        if (withImage) {
            DRW_Image image;
            image.m_classVersion = 6; image.secPoint = {1, 0, 0}; image.vVector = {0, 1, 0};
            image.sizeu = 16; image.sizev = 12;
            image.clipPath = {{1.5, 2.5}, {9.5, 8.5}};
            accepted = (dxfW->writeImage(&image, "image-control.png") != nullptr) && accepted;
        }
        suffixAccepted = dxfW->writeLine(&suffix);
    }
    std::vector<DRW_Wipeout> masks {wipeoutPayloadControls()};
    DRW_Line suffix;
    bool withImage {true}, accepted {false}, suffixAccepted {false};
    std::uint32_t before {0}, after {0};
};

bool generateWipeoutPayload(const std::filesystem::path& path, bool binary) {
    dx_data data;
    DRW_AppId app; app.name = "MASK_APP"; data.appIds.push_back(app);
    WipeoutPayloadWriter sink;
    sink.suffix.basePoint = {34, 35, 36}; sink.suffix.secPoint = {37, 38, 39};
    sink.cData = &data; sink.currentBlock = data.mBlock;
    const std::string name = path.string(); dxfRW writer(name.c_str()); sink.dxfW = &writer;
    return writer.write(&sink, DRW::AC1024, binary) && sink.accepted && sink.suffixAccepted;
}

bool generateWipeoutBlockPayload(const std::filesystem::path& path, bool binary) {
    dx_data data;
    DRW_AppId app; app.name = "MASK_APP"; data.appIds.push_back(app);
    DRW_Block_Record record; record.handle = 0xC600u; record.name = "MaskBlock";
    data.blockRecords.push_back(record);
    auto* block = new dx_ifaceBlock;
    block->name = record.name; block->handle = 0xC500u; block->parentHandle = record.handle;
    data.blocks.push_back(block);
    for (auto mask : wipeoutPayloadControls()) {
        mask.parentHandle = record.handle;
        block->ent.push_back(new DRW_Wipeout(mask));
    }
    auto* inside = new DRW_Line;
    inside->basePoint = {34, 35, 36}; inside->secPoint = {37, 38, 39};
    inside->parentHandle = record.handle; block->ent.push_back(inside);
    auto* insert = new DRW_Insert; insert->name = record.name; data.mBlock->ent.push_back(insert);
    auto* outside = new DRW_Line;
    outside->basePoint = {44, 45, 46}; outside->secPoint = {47, 48, 49}; data.mBlock->ent.push_back(outside);
    dx_iface exporter;
    return exporter.fileExport(path.string(), DRW::AC1024, binary, &data, false);
}

// Physical tags before document loading/audit can repair or default values.
struct RasterPayloadTags {
    std::string kind;
    std::vector<std::string> markers;
    std::vector<int> codes;
    int classVersion {-1}, boundaryType {-1}, count {-1}, clipMode {-1};
};

bool rasterPayloadTags(const std::filesystem::path& path, bool binary,
                       std::vector<RasterPayloadTags>& records, int& definitions) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) { input.seekg(22); reader = std::make_unique<dxfReaderBinary>(&input); }
    else reader = std::make_unique<dxfReaderAscii>(&input);
    int code = 0, appDepth = 0;
    bool payload = false;
    RasterPayloadTags* current = nullptr;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string kind = reader->getString();
            if (kind == "EOF") return true;
            if (kind == "IMAGEDEF" || kind == "IMAGEDEF_REACTOR") ++definitions;
            current = nullptr; appDepth = 0; payload = false;
            if (kind == "WIPEOUT" || kind == "IMAGE") {
                records.push_back({kind, {}, {}}); current = &records.back();
            }
        } else if (current != nullptr) {
            if (code == 102) {
                const std::string value = reader->getString();
                if (!value.empty() && value.front() == '{') ++appDepth;
                else if (value == "}") --appDepth;
                continue;
            }
            if (appDepth != 0) continue;
            if (code == 100) {
                const std::string marker = reader->getString();
                if (marker != "AcDbEntity") { current->markers.push_back(marker); payload = true; }
            } else if (payload) {
                current->codes.push_back(code);
                if (code == 90) current->classVersion = reader->getInt32();
                else if (code == 71) current->boundaryType = reader->getInt32();
                else if (code == 91) current->count = reader->getInt32();
                else if (code == 290) current->clipMode = reader->getBool() ? 1 : 0;
            }
        }
    }
    return false;
}

bool sameWipeoutPayload(const DRW_Wipeout& value, const DRW_Wipeout& expected) {
    const auto sameCoord = [](const DRW_Coord& a, const DRW_Coord& b) {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    };
    if (!sameCoord(value.basePoint, expected.basePoint) || !sameCoord(value.secPoint, expected.secPoint)
        || !sameCoord(value.vVector, expected.vVector) || value.sizeu != expected.sizeu
        || value.sizev != expected.sizev || value.m_displayProps != expected.m_displayProps
        || value.clip != expected.clip || value.brightness != expected.brightness
        || value.contrast != expected.contrast || value.fade != expected.fade
        || value.m_clipBoundaryType != expected.m_clipBoundaryType || value.clipMode != expected.clipMode
        || value.clipPath.size() != expected.clipPath.size() || value.ref != 0
        || value.m_imageDefReactorHandle != 0 || value.appData.size() != expected.appData.size()
        || value.extData.size() != expected.extData.size()) return false;
    for (std::size_t i = 0; i != value.clipPath.size(); ++i)
        if (!sameCoord(value.clipPath[i], expected.clipPath[i])) return false;
    for (std::size_t i = 0; i != value.extData.size(); ++i)
        if (value.extData[i]->code() != expected.extData[i]->code()
            || std::string(value.extData[i]->c_str()) != expected.extData[i]->c_str()) return false;
    auto actualGroup = value.appData.begin();
    for (const auto& expectedGroup : expected.appData) {
        if (actualGroup->size() != expectedGroup.size()) return false;
        auto actual = actualGroup->begin();
        for (const auto& wanted : expectedGroup) {
            std::string actualText = actual->c_str(), expectedText = wanted.c_str();
            // The established model strips the opening brace from the first
            // 102 application name and the writer restores it on output.
            if (actual->code() == 102 && !actualText.empty() && actualText.front() == '{') actualText.erase(0, 1);
            if (wanted.code() == 102 && !expectedText.empty() && expectedText.front() == '{') expectedText.erase(0, 1);
            if (actual->code() != wanted.code() || actualText != expectedText) return false;
            ++actual;
        }
        ++actualGroup;
    }
    return true;
}

bool coherentRasterTags(const RasterPayloadTags& record, const DRW_Wipeout* mask) {
    const std::size_t vertices = mask != nullptr ? mask->clipPath.size() : 2;
    std::vector<int> expected {90, 10, 20, 30, 11, 21, 31, 12, 22, 32, 13, 23,
                              340, 70, 280, 281, 282, 283, 360, 71, 91};
    for (std::size_t j = 0; j != vertices; ++j) { expected.push_back(14); expected.push_back(24); }
    expected.push_back(290);
    if (mask != nullptr) { expected.push_back(1001); expected.push_back(1000); }
    return record.markers == std::vector<std::string>{mask != nullptr ? "AcDbWipeout" : "AcDbRasterImage"}
        && record.codes == expected && record.classVersion == (mask != nullptr ? 0 : 6)
        && record.boundaryType == (mask != nullptr ? mask->m_clipBoundaryType : 1)
        && record.count == int(vertices) && record.clipMode == (mask != nullptr ? int(mask->clipMode) : 0);
}

bool verifyWipeoutPayload(const std::filesystem::path& path, bool binary) {
    std::vector<RasterPayloadTags> records;
    int definitions = 0;
    if (!rasterPayloadTags(path, binary, records, definitions) || records.size() != 5 || definitions != 2)
        return false; // Only the positive IMAGE control owns a definition/reactor.
    const auto masks = wipeoutPayloadControls();
    for (std::size_t i = 0; i != records.size(); ++i) {
        if (!coherentRasterTags(records[i], i < masks.size() ? &masks[i] : nullptr)) return false;
    }
    dx_data data; dx_iface reader;
    if (!reader.fileImport(path.string(), &data, false) || data.mBlock->ent.size() != 6) return false;
    auto entity = data.mBlock->ent.begin();
    for (const auto& expected : masks) {
        const auto* mask = dynamic_cast<const DRW_Wipeout*>(*entity++);
        if (mask == nullptr || !sameWipeoutPayload(*mask, expected)) return false;
    }
    const auto* image = dynamic_cast<const DRW_Image*>(*entity++);
    const auto* suffix = dynamic_cast<const DRW_Line*>(*entity);
    return image != nullptr && image->eType == DRW::IMAGE && suffix != nullptr
        && suffix->eType == DRW::LINE && suffix->basePoint.x == 34 && suffix->secPoint.z == 39;
}

bool verifyWipeoutBlockPayload(const std::filesystem::path& path, bool binary) {
    std::vector<RasterPayloadTags> records; int definitions = 0;
    const auto masks = wipeoutPayloadControls();
    if (!rasterPayloadTags(path, binary, records, definitions) || records.size() != 4 || definitions != 0) return false;
    for (std::size_t i = 0; i != records.size(); ++i)
        if (!coherentRasterTags(records[i], &masks[i])) return false;
    dx_data data; dx_iface reader;
    if (!reader.fileImport(path.string(), &data, false) || data.mBlock->ent.size() != 2 || !data.images.empty()) return false;
    const auto block = std::find_if(data.blocks.begin(), data.blocks.end(), [](const auto* value) {
        return value->name == "MaskBlock";
    });
    const auto record = std::find_if(data.blockRecords.begin(), data.blockRecords.end(), [](const auto& value) {
        return value.name == "MaskBlock";
    });
    if (block == data.blocks.end() || record == data.blockRecords.end() || (*block)->ent.size() != 5) return false;
    auto entity = (*block)->ent.begin();
    for (const auto& expected : masks) {
        const auto* mask = dynamic_cast<const DRW_Wipeout*>(*entity++);
        if (mask == nullptr || !sameWipeoutPayload(*mask, expected) || mask->parentHandle != record->handle) return false;
    }
    const auto* inside = dynamic_cast<const DRW_Line*>(*entity);
    const auto* outside = dynamic_cast<const DRW_Line*>(data.mBlock->ent.back());
    return inside != nullptr && inside->basePoint.x == 34 && outside != nullptr && outside->basePoint.x == 44;
}

bool generateLegacyWipeoutPayload(const std::filesystem::path& path, bool binary, bool split) {
    std::ofstream output(path, std::ios::binary);
    if (!output) return false;
    std::unique_ptr<dxfWriter> writer;
    if (binary) {
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
        writer = std::make_unique<dxfWriterBinary>(&output);
    } else writer = std::make_unique<dxfWriterAscii>(&output);
    writer->setVersion("AC1024", true);
    const auto text = [&writer](int code, const std::string& value) { writer->writeString(code, value); };
    const auto integer = [&writer](int code, int value) { writer->writeInt16(code, value); };
    const auto real = [&writer](int code, double value) { writer->writeDouble(code, value); };
    const auto mask = wipeoutPayloadControls()[3];
    text(0, "SECTION"); text(2, "HEADER"); text(9, "$ACADVER"); text(1, "AC1024"); text(0, "ENDSEC");
    text(0, "SECTION"); text(2, "TABLES");
    text(0, "TABLE"); text(2, "APPID"); text(5, "C0"); text(330, "0");
    text(100, "AcDbSymbolTable"); integer(70, 1);
    text(0, "APPID"); text(5, "C1"); text(330, "C0");
    text(100, "AcDbSymbolTableRecord"); text(100, "AcDbRegAppTableRecord");
    text(2, "MASK_APP"); integer(70, 0);
    text(0, "ENDTAB"); text(0, "ENDSEC");
    text(0, "SECTION"); text(2, "ENTITIES"); text(0, "WIPEOUT"); text(5, "C103");
    text(100, "AcDbEntity"); text(8, "0");
    text(102, "{MASK_METADATA"); text(100, "AcDbRasterImage");
    text(1, "owned application data"); text(102, "}");
    text(100, "AcDbRasterImage");
    if (!split) writer->writeInt32(90, 0);
    real(10, mask.basePoint.x); real(20, mask.basePoint.y); real(30, mask.basePoint.z);
    real(11, mask.secPoint.x); real(21, mask.secPoint.y); real(31, mask.secPoint.z);
    real(12, mask.vVector.x); real(22, mask.vVector.y); real(32, mask.vVector.z);
    real(13, mask.sizeu); real(23, mask.sizev); text(340, "0"); integer(70, mask.m_displayProps);
    integer(280, mask.clip); integer(281, mask.brightness); integer(282, mask.contrast);
    integer(283, mask.fade); text(360, "0");
    if (split) { text(100, "AcDbWipeout"); writer->writeInt32(90, 0); }
    integer(71, mask.m_clipBoundaryType); writer->writeInt32(91, static_cast<std::int32_t>(mask.clipPath.size()));
    for (const auto& point : mask.clipPath) { real(14, point.x); real(24, point.y); }
    writer->writeBool(290, mask.clipMode); text(1001, "MASK_APP"); text(1000, "mask 3");
    text(0, "LINE"); text(5, "C200"); text(100, "AcDbEntity"); text(8, "0"); text(100, "AcDbLine");
    real(10, 34); real(20, 35); real(30, 36); real(11, 37); real(21, 38); real(31, 39);
    text(0, "ENDSEC"); text(0, "EOF");
    return !writer->hasWriteError() && output.good();
}

void testWipeoutSubclassPayload(TestContext& t) {
    const int initialFailures = t.failures;
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-wipeout-payload-" + std::to_string(nonce));
    std::filesystem::create_directory(directory);
    for (const bool binary : {false, true}) {
        const auto path = directory / "source.dxf";
        t.expect(generateWipeoutPayload(path, binary), "generated WIPEOUT masking payload writes");
        t.expect(verifyWipeoutPayload(path, binary),
                 "WIPEOUT owns one ordered payload with rectangle/polygon/mode/XDATA and IMAGE unchanged");
        auto input = path;
        for (int pass = 0; pass != 2; ++pass) {
            dx_data data; dx_iface converter;
            const auto output = directory / ("repeat" + std::to_string(pass) + ".dxf");
            t.expect(converter.fileImport(input.string(), &data, false)
                         && converter.fileExport(output.string(), DRW::AC1024, binary, &data, false)
                         && verifyWipeoutPayload(output, binary),
                     "two WIPEOUT conversions retain literal scope and exact pixel-space masking payload");
            input = output;
        }
        const auto blockInput = directory / "named block.dxf";
        t.expect(generateWipeoutBlockPayload(blockInput, binary) && verifyWipeoutBlockPayload(blockInput, binary),
                 "concrete WIPEOUT callback retains named BLOCK ownership outside the image-link list");
        input = blockInput;
        for (int pass = 0; pass != 2; ++pass) {
            dx_data data; dx_iface converter;
            const auto output = directory / ("block repeat" + std::to_string(pass) + ".dxf");
            t.expect(converter.fileImport(input.string(), &data, false)
                         && converter.fileExport(output.string(), DRW::AC1024, binary, &data, false)
                         && verifyWipeoutBlockPayload(output, binary),
                     "two actual adapter conversions retain BLOCK masks, raw scope, ownership and following LINE");
            input = output;
        }
        for (const bool split : {false, true}) {
            const auto legacy = directory / "legacy layout.dxf";
            const auto canonical = directory / "canonical layout.dxf";
            dx_data data; dx_iface converter;
            t.expect(generateLegacyWipeoutPayload(legacy, binary, split)
                         && converter.fileImport(legacy.string(), &data, false)
                         && data.mBlock->ent.size() == 2,
                     "documented RasterImage and old split WIPEOUT input remain readable in both encodings");
            const auto* mask = data.mBlock->ent.empty() ? nullptr
                : dynamic_cast<const DRW_Wipeout*>(data.mBlock->ent.front());
            t.expect(mask != nullptr && sameWipeoutPayload(*mask, wipeoutPayloadControls()[3]),
                     "old WIPEOUT layouts retain polygon/inversion and common application/XDATA payload");
            std::vector<RasterPayloadTags> tags; int definitions = 0;
            t.expect(converter.fileExport(canonical.string(), DRW::AC1024, binary, &data, false)
                         && rasterPayloadTags(canonical, binary, tags, definitions) && tags.size() == 1
                         && tags.front().markers == std::vector<std::string>{"AcDbWipeout"}
                         && tags.front().count == 4 && tags.front().clipMode == 1 && definitions == 0,
                     "old WIPEOUT layouts canonicalize to one complete marker without IMAGE objects");
        }
        for (const DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1021, DRW::AC1024}) {
            dx_data data; WipeoutPayloadWriter sink;
            DRW_AppId app; app.name = "MASK_APP"; data.appIds.push_back(app);
            sink.withImage = false; sink.masks = {wipeoutPayloadControls()[1]};
            sink.suffix.handle = 0xC200u;
            sink.cData = &data; sink.currentBlock = data.mBlock;
            const auto output = directory / "older target.dxf";
            { std::ofstream seed(output, std::ios::binary); seed << "mask destination sentinel\n"; }
            const std::string name = output.string(); dxfRW writer(name.c_str()); sink.dxfW = &writer;
            t.expect(writer.reserveHandle(0xE200u), "WIPEOUT version control reserves persistent identity");
            writer.setHandleRemap({{0xE100u, 0xE101u}});
            const auto original = sink.masks.front();
            const bool modern = version > DRW::AC1021;
            const bool firstWrite = writer.write(&sink, version, binary);
            if (firstWrite != modern || sink.accepted != modern
                || sink.suffixAccepted != modern) {
                const auto diagnostic = writer.getLastDiagnostic();
                std::cerr << "WIPEOUT target first-write diagnostic: version="
                          << static_cast<int>(version) << " result=" << firstWrite
                          << " accepted=" << sink.accepted << " suffix=" << sink.suffixAccepted
                          << " code=" << diagnostic.code << " message=" << diagnostic.message << '\n';
            }
            t.expect(firstWrite == modern && sink.accepted == modern
                         && sink.suffixAccepted == modern,
                     "WIPEOUT inversion follows the target-version output policy");
            if (!modern) {
                std::ifstream stream(output, std::ios::binary);
                const auto* context = writer.getWritingContext();
                t.expect(std::string(std::istreambuf_iterator<char>(stream), {}) == "mask destination sentinel\n"
                             && sink.before == sink.after && sink.masks.front().handle == original.handle
                             && sameWipeoutPayload(sink.masks.front(), original)
                             && sink.suffix.handle == 0xC200u && context->sourceHandleToMintedMap.empty()
                             && context->writtenSourceEntityHandles.empty() && writer.remapHandle(0xE100u) == 0xE101u,
                         "older inverted WIPEOUT rejection preserves caller/allocator/maps/destination");
                sink.masks.front().clipMode = false;
                const bool retry = writer.write(&sink, version, binary);
                if (!retry || !sink.accepted || !sink.suffixAccepted) {
                    const auto diagnostic = writer.getLastDiagnostic();
                    std::cerr << "WIPEOUT target retry diagnostic: version="
                              << static_cast<int>(version) << " result=" << retry
                              << " accepted=" << sink.accepted << " suffix=" << sink.suffixAccepted
                              << " code=" << diagnostic.code << " message=" << diagnostic.message << '\n';
                }
                t.expect(retry && sink.accepted && sink.suffixAccepted,
                         "same writer accepts corrected normal WIPEOUT on the older target");
                std::vector<RasterPayloadTags> tags; int definitions = 0;
                t.expect(rasterPayloadTags(output, binary, tags, definitions) && tags.size() == 1
                             && tags.front().markers == std::vector<std::string>{"AcDbWipeout"}
                             && tags.front().clipMode == -1 && definitions == 0,
                         "older normal WIPEOUT keeps coherent payload without mode or IMAGEDEF synthesis");
            }
        }
    }
    if (t.failures == initialFailures) {
        std::error_code error; std::filesystem::remove_all(directory, error);
    } else std::cerr << "WIPEOUT evidence: " << directory << '\n';
}
}
