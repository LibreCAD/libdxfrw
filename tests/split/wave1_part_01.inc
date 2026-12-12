#line 2140 "tests/wave1_tests.cpp"
namespace {
void testPointCloudReferenceRemapping(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap({
                {0x201u, 0xA21u}, {0x202u, 0xA22u},
                {0x301u, 0xA31u}, {0x302u, 0xA32u}});
            if (useResolver) {
                owner.setReferenceResolver([](std::uint32_t source) {
                    switch (source) {
                    case 0x201u: return std::uint32_t{0xB21u};
                    case 0x202u: return std::uint32_t{0xB22u};
                    case 0x301u: return std::uint32_t{0xB31u};
                    case 0x302u: return std::uint32_t{0xB32u};
                    default: return source;
                    }
                });
            }
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_PointCloud cloud;
            cloud.classVersion = 2u;
            cloud.definitionHandle = 0x201u;
            cloud.reactorHandle = 0x202u;
            DRW_PointCloudEx cloudEx;
            cloudEx.classVersion = 3u;
            cloudEx.definitionHandle = 0x301u;
            cloudEx.reactorHandle = 0x302u;
            const bool wrote = owner.writePointCloud(&cloud)
                && owner.writePointCloudEx(&cloudEx)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote,
                     "POINTCLOUD references serialize with remapping enabled");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            struct References {
                std::uint32_t definition {0u};
                std::uint32_t reactor {0u};
            } pointCloud, pointCloudEx;
            std::string recordName;
            bool inPointCloudBody = false;
            bool ended = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    if (recordName == "WIRE_END") {
                        ended = true;
                        break;
                    }
                    inPointCloudBody = false;
                } else if (code == 100) {
                    inPointCloudBody =
                        reader->getString() == "AcDbPointCloud";
                } else if (inPointCloudBody
                           && (recordName == "POINTCLOUD"
                               || recordName == "POINTCLOUDEX")) {
                    References& refs = recordName == "POINTCLOUD"
                        ? pointCloud : pointCloudEx;
                    if (code == 330)
                        refs.definition = reader->getHandleString();
                    else if (code == 360)
                        refs.reactor = reader->getHandleString();
                }
            }
            const References expectedPointCloud = useResolver
                ? References{0xB21u, 0xB22u}
                : References{0xA21u, 0xA22u};
            const References expectedPointCloudEx = useResolver
                ? References{0xB31u, 0xB32u}
                : References{0xA31u, 0xA32u};
            t.expect(ended
                         && pointCloud.definition
                             == expectedPointCloud.definition
                         && pointCloud.reactor == expectedPointCloud.reactor
                         && pointCloudEx.definition
                             == expectedPointCloudEx.definition
                         && pointCloudEx.reactor
                             == expectedPointCloudEx.reactor,
                     useResolver
                         ? "POINTCLOUD references use final resolver handles"
                         : "POINTCLOUD references use source-handle remaps");
        }
    }
}

void testPointCloudExRequiredReferenceRefusal(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const std::uint32_t missingHandle : {0x301u, 0x302u}) {
            std::ostringstream output;
            const std::string sentinel = "POINTCLOUDEX reference sentinel";
            output << sentinel;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setReferenceResolver(
                [missingHandle](std::uint32_t source) {
                    return source == missingHandle ? 0u : source;
                });
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_PointCloudEx cloud;
            cloud.definitionHandle = 0x301u;
            cloud.reactorHandle = 0x302u;
            const bool refused = !owner.writePointCloudEx(&cloud)
                && output.str() == sentinel;
            t.expect(refused,
                     binary
                         ? "binary POINTCLOUDEX refuses a missing required definition/reactor target before output"
                         : "ASCII POINTCLOUDEX refuses a missing required definition/reactor target before output");

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.setReferenceResolver([](std::uint32_t source) {
                return source == 0x301u ? 0xB31u
                     : source == 0x302u ? 0xB32u : source;
            });
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&retryOutput));
            t.expect(retryOwner.writePointCloudEx(&cloud),
                     binary
                         ? "binary POINTCLOUDEX corrected required references write with a fresh writer"
                         : "ASCII POINTCLOUDEX corrected required references write with a fresh writer");
        }

        for (const bool missingDefinition : {false, true}) {
            std::ostringstream output;
            const std::string sentinel = "POINTCLOUDEX null-reference sentinel";
            output << sentinel;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));
            DRW_PointCloudEx cloud;
            cloud.definitionHandle = missingDefinition ? 0u : 0x301u;
            cloud.reactorHandle = missingDefinition ? 0x302u : 0u;
            const bool refused = !owner.writePointCloudEx(&cloud)
                && output.str() == sentinel;
            t.expect(refused,
                     binary
                         ? (missingDefinition
                                ? "binary POINTCLOUDEX refuses a missing source definition reference"
                                : "binary POINTCLOUDEX refuses a missing source reactor reference")
                         : (missingDefinition
                                ? "ASCII POINTCLOUDEX refuses a missing source definition reference"
                                : "ASCII POINTCLOUDEX refuses a missing source reactor reference"));
        }
    }
}

void testPointCloudDefinitionIdentityRemapping(TestContext& t) {
    constexpr std::uint32_t firstSource = 0xA21u;
    constexpr std::uint32_t firstOutput = 0xB21u;
    const std::array<const char*, 4> recordNames = {
        "POINTCLOUDDEFINITION", "POINTCLOUDDEFINITIONEX",
        "POINTCLOUDDEFREACTOR", "POINTCLOUDDEFREACTOREX"};

    class PointCloudDefProbe final : public dx_iface {
    public:
        bool wantsDxfPointCloudDefinitionSource() const override {
            return capturePhysicalSource;
        }
        void addDxfPointCloudDefinitionSource(
                const DRW_PointCloudDef& value,
                const DRW_RawDxfObject& raw,
                DRW_DxfObjectPhysicalSource::Status status,
                std::shared_ptr<const DRW_DxfObjectPhysicalSource> physical)
                override {
            sourceTyped = value;
            sourceRaw = raw;
            sourceStatus = status;
            sourcePhysical = std::move(physical);
            sourceCalled = true;
        }
        void addPointCloudDef(const DRW_PointCloudDef& value) override {
            captured = value;
            found = true;
        }

        DRW_PointCloudDef captured;
        DRW_PointCloudDef sourceTyped;
        DRW_RawDxfObject sourceRaw;
        DRW_DxfObjectPhysicalSource::Status sourceStatus{
            DRW_DxfObjectPhysicalSource::Status::NotCaptured};
        std::shared_ptr<const DRW_DxfObjectPhysicalSource> sourcePhysical;
        bool capturePhysicalSource{true};
        bool sourceCalled{false};
        bool found {false};
    };

    const auto readTyped = [&t](const std::string& bytes, bool binary,
                              const char* recordName,
                              DRW_PointCloudDef& value) {
        std::istringstream input(bytes);
        PointCloudDefProbe probe;
        dxfRW readerOwner("");
        readerOwner.binFile = binary;
        readerOwner.iface = &probe;
        readerOwner.reader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
        readerOwner.reader->setVersion("AC1032", true);
        int code = 0;
        while (readerOwner.reader->readRec(&code)) {
            if (code != 0)
                continue;
            readerOwner.nextentity = readerOwner.reader->getString();
            if (readerOwner.nextentity == recordName) {
                const bool processed = readerOwner.processPointCloudDef();
                if (processed && probe.found)
                    value = probe.captured;
                const auto physical = probe.sourcePhysical;
                t.expect(processed && probe.sourceCalled
                             && probe.sourceStatus
                                 == DRW_DxfObjectPhysicalSource::Status::Complete
                             && physical != nullptr
                             && physical->version == DRW::AC1032
                             && physical->binary == binary,
                         "point-cloud definition exposes complete physical source spans");
                if (physical != nullptr) {
                    std::size_t group = 0u;
                    bool spansMatch = true;
                    for (const auto& field : physical->fields) {
                        if (field.span.ignoredComment)
                            continue;
                        if (group >= probe.sourceRaw.groups.size()
                            || probe.sourceRaw.groups[group].code()
                                != field.code
                            || field.span.endOffset
                                <= field.span.beginOffset) {
                            spansMatch = false;
                            break;
                        }
                        ++group;
                    }
                    t.expect(spansMatch
                                 && group == probe.sourceRaw.groups.size()
                                 && probe.sourceRaw.name == recordName
                                 && probe.sourceTyped.m_kind
                                     == probe.captured.m_kind,
                             "point-cloud raw groups bind in order to physical field spans");
                }
                return processed && probe.found;
            }
        }
        return false;
    };

    for (const bool binary : {false, true}) {
        for (std::size_t kindIndex = 0; kindIndex < recordNames.size();
             ++kindIndex) {
            const std::uint32_t source = firstSource
                + static_cast<std::uint32_t>(kindIndex);
            const std::uint32_t emitted = firstOutput
                + static_cast<std::uint32_t>(kindIndex);
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap({{source, emitted}});
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            owner.writer->setRecordInventoryEnabled(true, 16u);
            const bool objectSection = owner.writer->writeString(0, "SECTION")
                && owner.writer->writeString(2, "OBJECTS");

            DRW_PointCloudDef definition;
            definition.handle = source;
            definition.parentHandle = 0xCu;
            definition.m_kind = static_cast<DRW_PointCloudDef::Kind>(kindIndex);
            definition.m_classVersion = 2;
            definition.m_sourceFilename = "survey.e57";
            definition.m_isLoaded = true;
            definition.m_pointCount = 1234567890u;
            definition.m_extentsMin = DRW_Coord{-1.0, -2.0, -3.0};
            definition.m_extentsMax = DRW_Coord{4.0, 5.0, 6.0};
            if (kindIndex == 1u)
                definition.reactorHandles.push_back(0xB77u);
            const bool wrote = objectSection
                && owner.writePointCloudDef(&definition)
                && owner.writer->writeString(0, "ENDSEC");
            const auto binding = owner.m_writingContext
                .sourceHandleToWrittenObjectMap.find(source);
            const std::string label = std::string(recordNames[kindIndex])
                + " remaps and binds its own identity";
            t.expect(wrote
                         && owner.writer->recordHandleCount(emitted) == 1u
                         && owner.writer->recordHandleHasIdentity(
                             emitted, recordNames[kindIndex], "OBJECTS")
                         && binding != owner.m_writingContext
                                            .sourceHandleToWrittenObjectMap.end()
                         && binding->second == emitted,
                     label.c_str());
            if (!wrote)
                continue;

            DRW_PointCloudDef readback;
            const bool read = readTyped(output.str(), binary,
                                        recordNames[kindIndex], readback);
            const bool payloadMatches = kindIndex >= 2u
                || (readback.m_sourceFilename == "survey.e57"
                    && readback.m_isLoaded
                    && readback.m_pointCount == 1234567890u
                    && readback.m_extentsMin.x == -1.0
                    && readback.m_extentsMax.z == 6.0
                    && (kindIndex != 1u
                        || readback.reactorHandles
                            == std::vector<std::uint32_t>{0xB77u}));
            t.expect(read && readback.handle == emitted
                         && static_cast<std::size_t>(readback.m_kind)
                                == kindIndex
                         && payloadMatches,
                     "POINTCLOUD definition variant passes typed readback");
        }
    }

    for (const bool binary : {false, true}) {
        std::ostringstream allocatedOutput;
        dxfRW allocatedOwner("");
        allocatedOwner.version = DRW::AC1032;
        allocatedOwner.binFile = binary;
        allocatedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&allocatedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&allocatedOutput));
        allocatedOwner.writer->setRecordInventoryEnabled(true, 16u);
        const bool allocatedSection = allocatedOwner.writer->writeString(
                0, "SECTION")
            && allocatedOwner.writer->writeString(2, "OBJECTS");
        DRW_PointCloudDef generated;
        const bool allocated = allocatedSection
            && allocatedOwner.writePointCloudDef(&generated)
            && allocatedOwner.writer->writeString(0, "ENDSEC");
        DRW_PointCloudDef generatedReadback;
        const bool allocatedRead = allocated
            && readTyped(allocatedOutput.str(), binary,
                         "POINTCLOUDDEFINITION", generatedReadback);
        t.expect(allocatedRead && generatedReadback.handle != 0u
                     && generatedReadback.handle != DRW::NoHandle
                     && allocatedOwner.writer->recordHandleCount(
                            generatedReadback.handle) == 1u,
                 "POINTCLOUDDEFINITION allocates and reads back a missing identity");

        std::ostringstream invalidOutput;
        dxfRW invalidOwner("");
        invalidOwner.version = DRW::AC1032;
        invalidOwner.binFile = binary;
        invalidOwner.setHandleRemap({{firstSource, 0xCu}});
        invalidOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&invalidOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&invalidOutput));
        DRW_PointCloudDef invalid;
        invalid.handle = firstSource;
        t.expect(!invalidOwner.writePointCloudDef(&invalid)
                     && invalidOutput.str().empty(),
                 "POINTCLOUDDEFINITION rejects a fixed own-identity remap atomically");

        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1032;
        failedOwner.binFile = binary;
        failedOwner.setHandleRemap({{firstSource, firstOutput}});
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&failedOutput));
        failedOwner.writer->setRecordInventoryEnabled(true, 16u);
        const bool failedSection = failedOwner.writer->writeString(0, "SECTION")
            && failedOwner.writer->writeString(2, "OBJECTS");
        const std::string beforeFailure = failedOutput.str();
        DRW_PointCloudDef malformed;
        malformed.handle = firstSource;
        malformed.extData.push_back(new DRW_Variant(
            1009, std::string("unsupported-xdata-code")));
        const bool rejected = failedSection
            && !failedOwner.writePointCloudDef(&malformed);
        t.expect(rejected && failedOutput.str() == beforeFailure
                     && failedOwner.m_writingContext
                                .sourceHandleToWrittenObjectMap.count(firstSource)
                            == 0u
                     && failedOwner.writer->recordHandleCount(firstOutput) == 0u,
                 "late POINTCLOUDDEFINITION XDATA failure rolls back bytes and identity");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap({{firstSource, firstOutput}});
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        retryOwner.writer->setRecordInventoryEnabled(true, 16u);
        const bool retrySection = retryOwner.writer->writeString(0, "SECTION")
            && retryOwner.writer->writeString(2, "OBJECTS");
        DRW_PointCloudDef corrected;
        corrected.handle = firstSource;
        const bool retryWrote = retrySection
            && retryOwner.writePointCloudDef(&corrected)
            && retryOwner.writer->writeString(0, "ENDSEC");
        DRW_PointCloudDef retryReadback;
        const bool retryRead = retryWrote
            && readTyped(retryOutput.str(), binary,
                         "POINTCLOUDDEFINITION", retryReadback);
        t.expect(rejected && retryRead && retryReadback.handle == firstOutput,
                 "corrected POINTCLOUDDEFINITION retry reads back on a fresh writer");
    }
}

void testExternalDefinitionIdentityRemapping(TestContext& t) {
    constexpr std::uint32_t navisworksSource = 0xA61u;
    constexpr std::uint32_t navisworksOutput = 0xB61u;
    constexpr std::uint32_t colorMapSource = 0xA62u;
    constexpr std::uint32_t colorMapOutput = 0xB62u;

    class ExternalDefinitionProbe final : public dx_iface {
    public:
        void addNavisworksModelDef(
            const DRW_NavisworksModelDef& value) override {
            navisworks = value;
            navisworksFound = true;
        }
        void addPointCloudColorMap(
            const DRW_PointCloudColorMap& value) override {
            colorMap = value;
            colorMapFound = true;
        }

        DRW_NavisworksModelDef navisworks;
        DRW_PointCloudColorMap colorMap;
        bool navisworksFound {false};
        bool colorMapFound {false};
    };

    const auto readNavisworks = [](const std::string& bytes, bool binary,
                                   DRW_NavisworksModelDef& value) {
        std::istringstream input(bytes);
        ExternalDefinitionProbe probe;
        dxfRW readerOwner("");
        readerOwner.binFile = binary;
        readerOwner.iface = &probe;
        readerOwner.reader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
        int code = 0;
        while (readerOwner.reader->readRec(&code)) {
            if (code != 0)
                continue;
            readerOwner.nextentity = readerOwner.reader->getString();
            if (readerOwner.nextentity == "NAVISWORKSMODELDEF") {
                const bool processed = readerOwner.processNavisworksModelDef();
                if (processed && probe.navisworksFound)
                    value = probe.navisworks;
                return processed && probe.navisworksFound;
            }
        }
        return false;
    };

    const auto readColorMap = [](const std::string& bytes, bool binary,
                                 DRW_PointCloudColorMap& value) {
        std::istringstream input(bytes);
        ExternalDefinitionProbe probe;
        dxfRW readerOwner("");
        readerOwner.binFile = binary;
        readerOwner.iface = &probe;
        readerOwner.reader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
        int code = 0;
        while (readerOwner.reader->readRec(&code)) {
            if (code != 0)
                continue;
            readerOwner.nextentity = readerOwner.reader->getString();
            if (readerOwner.nextentity == "POINTCLOUDCOLORMAP") {
                const bool processed = readerOwner.processPointCloudColorMap();
                if (processed && probe.colorMapFound)
                    value = probe.colorMap;
                return processed && probe.colorMapFound;
            }
        }
        return false;
    };

    const auto prepareNavisworks = [](DRW_NavisworksModelDef& value) {
        value.parentHandle = 0xCu;
        value.m_flags = 3;
        value.m_path = "models/site.nwd";
        value.m_status = true;
        value.m_minExtent = DRW_Coord{-1.5, -2.5, -3.5};
        value.m_maxExtent = DRW_Coord{4.5, 5.5, 6.5};
        value.m_hostDrawingVisibility = true;
    };
    const auto prepareColorMap = [](DRW_PointCloudColorMap& value) {
        value.parentHandle = 0xCu;
        value.m_classVersion = 4;
        value.m_defaultIntensityColorScheme = "intensity";
        value.m_defaultElevationColorScheme = "elevation";
        value.m_defaultClassificationColorScheme = "classification";
        value.m_colorRampCount = 1u;
        value.m_colorRamps = {{2, 2u, {"ground", "canopy"}}};
        value.m_classificationColorRampCount = 1u;
        value.m_classificationColorRamps = {{3, 1u, {"road"}}};
    };
    const auto navisworksPayloadMatches = [](const DRW_NavisworksModelDef& value) {
        return value.m_flags == 3 && value.m_path == "models/site.nwd"
            && value.m_status && value.m_hostDrawingVisibility
            && value.m_minExtent.x == -1.5 && value.m_maxExtent.z == 6.5;
    };
    const auto colorMapPayloadMatches = [](const DRW_PointCloudColorMap& value) {
        return value.m_classVersion == 4
            && value.m_defaultIntensityColorScheme == "intensity"
            && value.m_defaultElevationColorScheme == "elevation"
            && value.m_defaultClassificationColorScheme == "classification"
            && value.m_colorRampCount == 1u && value.m_colorRamps.size() == 1u
            && value.m_colorRamps.front().m_classVersion == 2
            && value.m_colorRamps.front().m_colorSchemes
                   == std::vector<UTF8STRING>{"ground", "canopy"}
            && value.m_classificationColorRampCount == 1u
            && value.m_classificationColorRamps.size() == 1u
            && value.m_classificationColorRamps.front().m_colorSchemes
                   == std::vector<UTF8STRING>{"road"};
    };

    const auto exercise = [&](const char* recordName, std::uint32_t source,
                              std::uint32_t emitted, auto makeObject,
                              auto prepare, auto writeObject, auto readObject,
                              auto payloadMatches) {
        using Object = decltype(makeObject());
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap({{source, emitted}});
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            owner.writer->setRecordInventoryEnabled(true, 16u);
            Object value = makeObject();
            value.handle = source;
            prepare(value);
            const bool wrote = owner.writer->writeString(0, "SECTION")
                && owner.writer->writeString(2, "OBJECTS")
                && writeObject(owner, value)
                && owner.writer->writeString(0, "WIRE_END");
            const auto binding = owner.m_writingContext
                .sourceHandleToWrittenObjectMap.find(source);
            const std::string label = std::string(recordName)
                + " remaps and binds its own identity";
            t.expect(wrote
                         && owner.writer->recordHandleCount(emitted) == 1u
                         && owner.writer->recordHandleHasIdentity(
                             emitted, recordName, "OBJECTS")
                         && binding != owner.m_writingContext
                                            .sourceHandleToWrittenObjectMap.end()
                         && binding->second == emitted,
                     label.c_str());
            if (!wrote)
                continue;

            Object readback = makeObject();
            const bool read = readObject(output.str(), binary, readback);
            const std::string readLabel = std::string(recordName)
                + " has typed ASCII/Binary readback";
            t.expect(read && readback.handle == emitted
                         && payloadMatches(readback),
                     readLabel.c_str());

            std::ostringstream allocatedOutput;
            dxfRW allocatedOwner("");
            allocatedOwner.version = DRW::AC1032;
            allocatedOwner.binFile = binary;
            allocatedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&allocatedOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&allocatedOutput));
            allocatedOwner.writer->setRecordInventoryEnabled(true, 16u);
            Object generated = makeObject();
            prepare(generated);
            const bool generatedWrite =
                allocatedOwner.writer->writeString(0, "SECTION")
                && allocatedOwner.writer->writeString(2, "OBJECTS")
                && writeObject(allocatedOwner, generated)
                && allocatedOwner.writer->writeString(0, "WIRE_END");
            Object generatedReadback = makeObject();
            const bool generatedRead = generatedWrite
                && readObject(allocatedOutput.str(), binary, generatedReadback);
            const std::string allocationLabel = std::string(recordName)
                + " allocates and reads back a missing identity";
            t.expect(generatedRead && generatedReadback.handle != 0u
                         && generatedReadback.handle != DRW::NoHandle
                         && allocatedOwner.writer->recordHandleCount(
                                generatedReadback.handle) == 1u,
                     allocationLabel.c_str());

            std::ostringstream invalidOutput;
            dxfRW invalidOwner("");
            invalidOwner.version = DRW::AC1032;
            invalidOwner.binFile = binary;
            invalidOwner.setHandleRemap({{source, 0xCu}});
            invalidOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&invalidOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&invalidOutput));
            Object invalid = makeObject();
            invalid.handle = source;
            prepare(invalid);
            const std::string invalidLabel = std::string(recordName)
                + " rejects a fixed identity remap atomically";
            t.expect(!writeObject(invalidOwner, invalid)
                         && invalidOutput.str().empty(),
                     invalidLabel.c_str());

            std::ostringstream failedOutput;
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.setHandleRemap({{source, emitted}});
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&failedOutput));
            failedOwner.writer->setRecordInventoryEnabled(true, 16u);
            const bool section = failedOwner.writer->writeString(0, "SECTION")
                && failedOwner.writer->writeString(2, "OBJECTS");
            const std::string beforeFailure = failedOutput.str();
            Object malformed = makeObject();
            malformed.handle = source;
            prepare(malformed);
            malformed.extData.push_back(new DRW_Variant(
                1009, std::string("unsupported-xdata-code")));
            const bool rejected = section
                && !writeObject(failedOwner, malformed);
            const std::string rollbackLabel = std::string(recordName)
                + " rolls back bytes, inventory, and source identity on XDATA failure";
            t.expect(rejected && failedOutput.str() == beforeFailure
                         && failedOwner.m_writingContext
                                    .sourceHandleToWrittenObjectMap.count(source)
                                == 0u
                         && failedOwner.writer->recordHandleCount(emitted) == 0u,
                     rollbackLabel.c_str());

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.setHandleRemap({{source, emitted}});
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&retryOutput));
            retryOwner.writer->setRecordInventoryEnabled(true, 16u);
            Object corrected = makeObject();
            corrected.handle = source;
            prepare(corrected);
            const bool retried = retryOwner.writer->writeString(0, "SECTION")
                && retryOwner.writer->writeString(2, "OBJECTS")
                && writeObject(retryOwner, corrected)
                && retryOwner.writer->writeString(0, "WIRE_END");
            Object retryReadback = makeObject();
            const bool retryRead = retried
                && readObject(retryOutput.str(), binary, retryReadback);
            const std::string retryLabel = std::string(recordName)
                + " corrected fresh-writer retry has typed readback";
            t.expect(rejected && retryRead && retryReadback.handle == emitted
                         && payloadMatches(retryReadback),
                     retryLabel.c_str());
        }
    };

    exercise("NAVISWORKSMODELDEF", navisworksSource, navisworksOutput,
        [] { return DRW_NavisworksModelDef{}; }, prepareNavisworks,
        [](dxfRW& owner, DRW_NavisworksModelDef& value) {
            return owner.writeNavisworksModelDef(&value);
        }, readNavisworks, navisworksPayloadMatches);
    exercise("POINTCLOUDCOLORMAP", colorMapSource, colorMapOutput,
        [] { return DRW_PointCloudColorMap{}; }, prepareColorMap,
        [](dxfRW& owner, DRW_PointCloudColorMap& value) {
            return owner.writePointCloudColorMap(&value);
        }, readColorMap, colorMapPayloadMatches);
}

template <typename Probe>
bool readRasterVariablesIdentityProfile(const std::string& bytes,
    bool binary, DRW_RasterVariables& value, Probe& probe) {
    std::istringstream input(bytes);
    dxfRW readerOwner("");
    readerOwner.binFile = binary;
    readerOwner.iface = &probe;
    readerOwner.reader = binary
        ? std::unique_ptr<dxfReader>(
              std::make_unique<dxfReaderBinary>(&input))
        : std::unique_ptr<dxfReader>(
              std::make_unique<dxfReaderAscii>(&input));
    int code = 0;
    while (readerOwner.reader->readRec(&code)) {
        if (code != 0)
            continue;
        readerOwner.nextentity = readerOwner.reader->getString();
        if (readerOwner.nextentity == "RASTERVARIABLES") {
            const bool processed = readerOwner.processRasterVariables();
            if (processed && probe.rasterFound)
                value = probe.raster;
            return processed && probe.rasterFound;
        }
    }
    return false;
}

void testRasterAndWipeoutVariablesIdentityRemapping(TestContext& t) {
    constexpr std::uint32_t rasterSource = 0xA71u;
    constexpr std::uint32_t rasterOutput = 0xB71u;
    constexpr std::uint32_t wipeoutSource = 0xA72u;
    constexpr std::uint32_t wipeoutOutput = 0xB72u;

    class VariablesProbe final : public dx_iface {
    public:
        void addRasterVariables(const DRW_RasterVariables& value) override {
            raster = value;
            rasterFound = true;
        }
        void addWipeoutVariables(const DRW_WipeoutVariables& value) override {
            wipeout = value;
            wipeoutFound = true;
        }
        void addRawDxfObject(const DRW_RawDxfObject& value) override {
            rawObjects.push_back(value);
        }

        DRW_RasterVariables raster;
        DRW_WipeoutVariables wipeout;
        bool rasterFound {false};
        bool wipeoutFound {false};
        std::vector<DRW_RawDxfObject> rawObjects;
    };

    const auto readRaster = [](const std::string& bytes, bool binary,
                               DRW_RasterVariables& value) {
        VariablesProbe probe;
        return readRasterVariablesIdentityProfile(bytes, binary, value, probe);
    };

    const auto readWipeout = [](const std::string& bytes, bool binary,
                                DRW_WipeoutVariables& value,
                                DRW_RawDxfObject* rawObject = nullptr) {
        std::istringstream input(bytes);
        VariablesProbe probe;
        dxfRW readerOwner("");
        readerOwner.binFile = binary;
        readerOwner.iface = &probe;
        readerOwner.reader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
        int code = 0;
        while (readerOwner.reader->readRec(&code)) {
            if (code != 0)
                continue;
            readerOwner.nextentity = readerOwner.reader->getString();
            if (readerOwner.nextentity == "WIPEOUTVARIABLES") {
                const bool processed = readerOwner.processWipeoutVariables();
                if (processed && probe.wipeoutFound) {
                    value = probe.wipeout;
                    if (rawObject != nullptr && !probe.rawObjects.empty())
                        *rawObject = probe.rawObjects.back();
                }
                return processed && probe.wipeoutFound;
            }
        }
        return false;
    };

    const auto prepareRaster = [](DRW_RasterVariables& value) {
        value.parentHandle = 0xCu;
        value.m_classVersion = 0;
        value.m_imageFrame = 1;
        value.m_imageQuality = 1;
        value.m_units = 8;
    };
    const auto prepareWipeout = [](DRW_WipeoutVariables& value) {
        value.parentHandle = 0xCu;
        value.m_classVersion = 0;
        value.m_displayFrame = 1u;
    };
    const auto rasterPayloadMatches = [](const DRW_RasterVariables& value) {
        return value.m_classVersion == 0 && value.m_imageFrame == 1
            && value.m_imageQuality == 1 && value.m_units == 8;
    };
    const auto wipeoutPayloadMatches = [](const DRW_WipeoutVariables& value) {
        return value.m_classVersion == 0 && value.m_displayFrame == 1u;
    };

    const auto exercise = [&](const char* recordName, std::uint32_t source,
                              std::uint32_t emitted, auto makeObject,
                              auto prepare, auto writeObject, auto readObject,
                              auto payloadMatches) {
        using Object = decltype(makeObject());
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap({{source, emitted}});
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            owner.writer->setRecordInventoryEnabled(true, 16u);
            Object value = makeObject();
            value.handle = source;
            prepare(value);
            const bool wrote = owner.writer->writeString(0, "SECTION")
                && owner.writer->writeString(2, "OBJECTS")
                && writeObject(owner, value)
                && owner.writer->writeString(0, "WIRE_END");
            const auto binding = owner.m_writingContext
                .sourceHandleToWrittenObjectMap.find(source);
            const std::string identityLabel = std::string(recordName)
                + " remaps and binds its own identity";
            t.expect(wrote
                         && owner.writer->recordHandleCount(emitted) == 1u
                         && owner.writer->recordHandleHasIdentity(
                             emitted, recordName, "OBJECTS")
                         && binding != owner.m_writingContext
                                            .sourceHandleToWrittenObjectMap.end()
                         && binding->second == emitted,
                     identityLabel.c_str());
            if (!wrote)
                continue;
            Object readback = makeObject();
            const bool read = readObject(output.str(), binary, readback);
            const std::string readLabel = std::string(recordName)
                + " has typed ASCII/Binary readback";
            t.expect(read && readback.handle == emitted
                         && payloadMatches(readback),
                     readLabel.c_str());

            std::ostringstream allocatedOutput;
            dxfRW allocatedOwner("");
            allocatedOwner.version = DRW::AC1032;
            allocatedOwner.binFile = binary;
            allocatedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&allocatedOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&allocatedOutput));
            allocatedOwner.writer->setRecordInventoryEnabled(true, 16u);
            Object generated = makeObject();
            prepare(generated);
            const bool generatedWrite =
                allocatedOwner.writer->writeString(0, "SECTION")
                && allocatedOwner.writer->writeString(2, "OBJECTS")
                && writeObject(allocatedOwner, generated)
                && allocatedOwner.writer->writeString(0, "WIRE_END");
            Object generatedReadback = makeObject();
            const bool generatedRead = generatedWrite
                && readObject(allocatedOutput.str(), binary, generatedReadback);
            const std::string allocationLabel = std::string(recordName)
                + " allocates and reads back a missing identity";
            t.expect(generatedRead && generatedReadback.handle != 0u
                         && generatedReadback.handle != DRW::NoHandle
                         && allocatedOwner.writer->recordHandleCount(
                                generatedReadback.handle) == 1u,
                     allocationLabel.c_str());

            std::ostringstream invalidOutput;
            dxfRW invalidOwner("");
            invalidOwner.version = DRW::AC1032;
            invalidOwner.binFile = binary;
            invalidOwner.setHandleRemap({{source, 0xCu}});
            invalidOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&invalidOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&invalidOutput));
            Object invalid = makeObject();
            invalid.handle = source;
            prepare(invalid);
            const std::string refusalLabel = std::string(recordName)
                + " rejects a fixed identity remap atomically";
            t.expect(!writeObject(invalidOwner, invalid)
                         && invalidOutput.str().empty(),
                     refusalLabel.c_str());

            std::ostringstream failedOutput;
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.setHandleRemap({{source, emitted}});
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&failedOutput));
            failedOwner.writer->setRecordInventoryEnabled(true, 16u);
            const bool section = failedOwner.writer->writeString(0, "SECTION")
                && failedOwner.writer->writeString(2, "OBJECTS");
            const std::string beforeFailure = failedOutput.str();
            Object malformed = makeObject();
            malformed.handle = source;
            prepare(malformed);
            malformed.extData.push_back(new DRW_Variant(
                1009, std::string("unsupported-xdata-code")));
            const bool rejected = section
                && !writeObject(failedOwner, malformed);
            const std::string rollbackLabel = std::string(recordName)
                + " rolls back bytes, inventory, and source identity on XDATA failure";
            t.expect(rejected && failedOutput.str() == beforeFailure
                         && failedOwner.m_writingContext
                                    .sourceHandleToWrittenObjectMap.count(source)
                                == 0u
                         && failedOwner.writer->recordHandleCount(emitted) == 0u,
                     rollbackLabel.c_str());

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.setHandleRemap({{source, emitted}});
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&retryOutput));
            retryOwner.writer->setRecordInventoryEnabled(true, 16u);
            Object corrected = makeObject();
            corrected.handle = source;
            prepare(corrected);
            const bool retried = retryOwner.writer->writeString(0, "SECTION")
                && retryOwner.writer->writeString(2, "OBJECTS")
                && writeObject(retryOwner, corrected)
                && retryOwner.writer->writeString(0, "WIRE_END");
            Object retryReadback = makeObject();
            const bool retryRead = retried
                && readObject(retryOutput.str(), binary, retryReadback);
            const std::string retryLabel = std::string(recordName)
                + " corrected fresh-writer retry has typed readback";
            t.expect(rejected && retryRead && retryReadback.handle == emitted
                         && payloadMatches(retryReadback),
                     retryLabel.c_str());
        }
    };

    exercise("RASTERVARIABLES", rasterSource, rasterOutput,
        [] { return DRW_RasterVariables{}; }, prepareRaster,
        [](dxfRW& owner, DRW_RasterVariables& value) {
            return owner.writeRasterVariables(&value);
        }, readRaster, rasterPayloadMatches);

    const std::vector<std::pair<const char*, std::function<void(DRW_RasterVariables&)>>>
        invalidRasterProfiles = {
            {"class version", [](DRW_RasterVariables& value) {
                value.m_classVersion = 1;
            }},
            {"frame below domain", [](DRW_RasterVariables& value) {
                value.m_imageFrame = -1;
            }},
            {"frame above domain", [](DRW_RasterVariables& value) {
                value.m_imageFrame = 2;
            }},
            {"quality below domain", [](DRW_RasterVariables& value) {
                value.m_imageQuality = -1;
            }},
            {"quality above domain", [](DRW_RasterVariables& value) {
                value.m_imageQuality = 2;
            }},
            {"units below domain", [](DRW_RasterVariables& value) {
                value.m_units = -1;
            }},
            {"units above domain", [](DRW_RasterVariables& value) {
                value.m_units = 9;
            }}};
    for (const bool binary : {false, true}) {
        for (const auto& invalidProfile : invalidRasterProfiles) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            owner.writer->setRecordInventoryEnabled(true, 16u);
            DRW_RasterVariables invalid;
            invalid.handle = rasterSource;
            prepareRaster(invalid);
            invalidProfile.second(invalid);
            const std::string label = std::string("RASTERVARIABLES rejects ")
                + invalidProfile.first + (binary ? " in Binary" : " in ASCII")
                + " before emitting bytes";
            const bool refused = !owner.writeRasterVariables(&invalid)
                && output.str().empty();
            prepareRaster(invalid);
            const bool retried = owner.writeRasterVariables(&invalid)
                && owner.writer->writeString(0, "WIRE_END");
            DRW_RasterVariables readback;
            const bool read = retried
                && readRaster(output.str(), binary, readback);
            const std::string retryLabel = std::string("RASTERVARIABLES ")
                + invalidProfile.first + " refusal preserves same-writer retry and readback";
            t.expect(refused, label.c_str());
            t.expect(refused && read && rasterPayloadMatches(readback)
                         && owner.writer->recordHandleCount(rasterSource) == 1u,
                     retryLabel.c_str());
        }
    }

    const std::string unsupportedRasterValues =
        "0\nRASTERVARIABLES\n5\nA71\n330\nC\n"
        "100\nAcDbRasterVariables\n90\n1\n70\n2\n71\n2\n72\n9\n"
        "0\nENDSEC\n";
    DRW_RasterVariables tolerantRaster;
    t.expect(readRaster(unsupportedRasterValues, false, tolerantRaster)
                 && tolerantRaster.m_classVersion == 1
                 && tolerantRaster.m_imageFrame == 2
                 && tolerantRaster.m_imageQuality == 2
                 && tolerantRaster.m_units == 9,
             "RASTERVARIABLES input preserves values outside the documented DXF output domain");

    exercise("WIPEOUTVARIABLES", wipeoutSource, wipeoutOutput,
        [] { return DRW_WipeoutVariables{}; }, prepareWipeout,
        [](dxfRW& owner, DRW_WipeoutVariables& value) {
            return owner.writeWipeoutVariables(&value);
        }, readWipeout, wipeoutPayloadMatches);

    const std::vector<std::pair<const char*, std::function<void(DRW_WipeoutVariables&)>>>
        invalidWipeoutProfiles = {
            {"class version", [](DRW_WipeoutVariables& value) {
                value.m_classVersion = 1;
            }},
            {"display frame", [](DRW_WipeoutVariables& value) {
                value.m_displayFrame = 2u;
            }}};
    for (const bool binary : {false, true}) {
        for (const auto& invalidProfile : invalidWipeoutProfiles) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            owner.writer->setRecordInventoryEnabled(true, 16u);
            DRW_WipeoutVariables invalid;
            invalid.handle = wipeoutSource;
            prepareWipeout(invalid);
            invalidProfile.second(invalid);
            const bool refused = !owner.writeWipeoutVariables(&invalid)
                && output.str().empty();
            prepareWipeout(invalid);
            const bool retried = owner.writeWipeoutVariables(&invalid)
                && owner.writer->writeString(0, "WIRE_END");
            DRW_WipeoutVariables readback;
            DRW_RawDxfObject raw;
            const bool read = retried
                && readWipeout(output.str(), binary, readback, &raw);
            const auto classVersion = std::find_if(
                raw.groups.begin(), raw.groups.end(),
                [](const DRW_Variant& group) { return group.code() == 90; });
            const std::string label = std::string("WIPEOUTVARIABLES ")
                + invalidProfile.first
                + " refusal preserves same-writer ASCII/Binary retry, class-version group, and readback";
            t.expect(refused && read && wipeoutPayloadMatches(readback)
                         && classVersion != raw.groups.end()
                         && classVersion->i_val() == 0
                         && owner.writer->recordHandleCount(wipeoutSource) == 1u,
                     label.c_str());
        }
    }

    const std::string unsupportedWipeoutClassVersion =
        "0\nWIPEOUTVARIABLES\n5\nA72\n330\nC\n"
        "100\nAcDbWipeoutVariables\n90\n1\n70\n1\n0\nENDSEC\n";
    DRW_WipeoutVariables tolerantWipeout;
    DRW_RawDxfObject tolerantWipeoutRaw;
    t.expect(readWipeout(unsupportedWipeoutClassVersion, false,
                         tolerantWipeout, &tolerantWipeoutRaw)
                 && tolerantWipeout.m_classVersion == 1
                 && std::any_of(tolerantWipeoutRaw.groups.begin(),
                                tolerantWipeoutRaw.groups.end(),
                                [](const DRW_Variant& group) {
                                    return group.code() == 90
                                        && group.i_val() == 1;
                                }),
             "WIPEOUTVARIABLES input retains unsupported class version for caller-visible inspection");
}

void testGeoDataIdentityRemapping(TestContext& t) {
    constexpr std::uint32_t source = 0xA81u;
    constexpr std::uint32_t emitted = 0xB81u;

    class GeoDataProbe final : public dx_iface {
    public:
        void addGeoData(const DRW_GeoData& value) override {
            captured = value;
            found = true;
        }

        DRW_GeoData captured;
        bool found {false};
    };

    const auto readTyped = [](const std::string& bytes, bool binary,
                              DRW_GeoData& value) {
        std::istringstream input(bytes);
        GeoDataProbe probe;
        dxfRW readerOwner("");
        readerOwner.binFile = binary;
        readerOwner.iface = &probe;
        readerOwner.reader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
        int code = 0;
        while (readerOwner.reader->readRec(&code)) {
            if (code != 0)
                continue;
            readerOwner.nextentity = readerOwner.reader->getString();
            if (readerOwner.nextentity == "GEODATA") {
                const bool processed = readerOwner.processGeoData();
                if (processed && probe.found)
                    value = probe.captured;
                return processed && probe.found;
            }
        }
        return false;
    };
    const auto makeGeoData = [] {
        DRW_GeoData value;
        value.parentHandle = 0xCu;
        value.m_version = 2;
        value.m_coordinatesType = 2;
        value.m_designPoint = DRW_Coord{1.25, -2.5, 3.75};
        value.m_referencePoint = DRW_Coord{4.5, 5.5, 6.5};
        value.m_coordinateSystemDefinition = "LOCAL_CS";
        return value;
    };
    const auto payloadMatches = [](const DRW_GeoData& value) {
        return value.m_version == 2 && value.m_coordinatesType == 2
            && value.m_designPoint.x == 1.25
            && value.m_designPoint.y == -2.5
            && value.m_referencePoint.z == 6.5
            && value.m_coordinateSystemDefinition == "LOCAL_CS";
    };

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1027;
        owner.binFile = binary;
        owner.setHandleRemap({{source, emitted}});
        owner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        owner.writer->setRecordInventoryEnabled(true, 16u);
        DRW_GeoData geo = makeGeoData();
        geo.handle = source;
        const bool wrote = owner.writer->writeString(0, "SECTION")
            && owner.writer->writeString(2, "OBJECTS")
            && owner.writeGeoData(&geo)
            && owner.writer->writeString(0, "WIRE_END");
        const auto binding = owner.m_writingContext
            .sourceHandleToWrittenObjectMap.find(source);
        t.expect(wrote && owner.writer->recordHandleCount(emitted) == 1u
                     && owner.writer->recordHandleHasIdentity(
                            emitted, "GEODATA", "OBJECTS")
                     && binding != owner.m_writingContext
                                        .sourceHandleToWrittenObjectMap.end()
                     && binding->second == emitted,
                 "GEODATA remaps, inventories, and binds its own identity");
        DRW_GeoData readback;
        const bool read = wrote && readTyped(output.str(), binary, readback);
        t.expect(read && readback.handle == emitted && payloadMatches(readback),
                 "GEODATA mapped identity has typed ASCII/Binary readback");

        std::ostringstream allocatedOutput;
        dxfRW allocatedOwner("");
        allocatedOwner.version = DRW::AC1027;
        allocatedOwner.binFile = binary;
        allocatedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&allocatedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&allocatedOutput));
        allocatedOwner.writer->setRecordInventoryEnabled(true, 16u);
        DRW_GeoData generated = makeGeoData();
        const bool generatedWrite =
            allocatedOwner.writer->writeString(0, "SECTION")
            && allocatedOwner.writer->writeString(2, "OBJECTS")
            && allocatedOwner.writeGeoData(&generated)
            && allocatedOwner.writer->writeString(0, "WIRE_END");
        DRW_GeoData generatedReadback;
        const bool generatedRead = generatedWrite
            && readTyped(allocatedOutput.str(), binary, generatedReadback);
        t.expect(generatedRead && generatedReadback.handle != 0u
                     && generatedReadback.handle != DRW::NoHandle
                     && allocatedOwner.writer->recordHandleCount(
                            generatedReadback.handle) == 1u
                     && payloadMatches(generatedReadback),
                 "GEODATA allocates a missing identity and reads back");

        std::ostringstream invalidOutput;
        dxfRW invalidOwner("");
        invalidOwner.version = DRW::AC1027;
        invalidOwner.binFile = binary;
        invalidOwner.setHandleRemap({{source, 0xCu}});
        invalidOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&invalidOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&invalidOutput));
        DRW_GeoData invalidIdentity = makeGeoData();
        invalidIdentity.handle = source;
        t.expect(!invalidOwner.writeGeoData(&invalidIdentity)
                     && invalidOutput.str().empty(),
                 "GEODATA fixed identity remap refusal preserves destination");

        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1027;
        failedOwner.binFile = binary;
        failedOwner.setHandleRemap({{source, emitted}});
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&failedOutput));
        failedOwner.writer->setRecordInventoryEnabled(true, 16u);
        const bool section = failedOwner.writer->writeString(0, "SECTION")
            && failedOwner.writer->writeString(2, "OBJECTS");
        const std::string beforeFailure = failedOutput.str();
        DRW_GeoData malformed = makeGeoData();
        malformed.handle = source;
        malformed.extData.push_back(new DRW_Variant(
            1009, std::string("unsupported-xdata-code")));
        const bool rejected = section && !failedOwner.writeGeoData(&malformed);
        t.expect(rejected && failedOutput.str() == beforeFailure
                     && failedOwner.m_writingContext
                                .sourceHandleToWrittenObjectMap.count(source)
                            == 0u
                     && failedOwner.writer->recordHandleCount(emitted) == 0u,
                 "GEODATA late XDATA failure rolls back bytes and identity map");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1027;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap({{source, emitted}});
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        retryOwner.writer->setRecordInventoryEnabled(true, 16u);
        DRW_GeoData corrected = makeGeoData();
        corrected.handle = source;
        const bool retried = retryOwner.writer->writeString(0, "SECTION")
            && retryOwner.writer->writeString(2, "OBJECTS")
            && retryOwner.writeGeoData(&corrected)
            && retryOwner.writer->writeString(0, "WIRE_END");
        DRW_GeoData retryReadback;
        const bool retryRead = retried
            && readTyped(retryOutput.str(), binary, retryReadback);
        t.expect(rejected && retryRead && retryReadback.handle == emitted
                     && payloadMatches(retryReadback),
                 "GEODATA corrected fresh-writer retry has typed readback");
    }
}

void testDbColorIdentityRemapping(TestContext& t) {
    constexpr std::uint32_t source = 0xA91u;
    constexpr std::uint32_t emitted = 0xB91u;

    class DbColorProbe final : public dx_iface {
    public:
        void addDbColor(const DRW_DbColor& value) override {
            captured = value;
            found = true;
        }

        DRW_DbColor captured;
        bool found {false};
    };

    const auto readTyped = [](const std::string& bytes, bool binary,
                              DRW_DbColor& value) {
        std::istringstream input(bytes);
        DbColorProbe probe;
        dxfRW readerOwner("");
        readerOwner.binFile = binary;
        readerOwner.iface = &probe;
        readerOwner.reader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
        int code = 0;
        while (readerOwner.reader->readRec(&code)) {
            if (code != 0)
                continue;
            readerOwner.nextentity = readerOwner.reader->getString();
            if (readerOwner.nextentity == "DBCOLOR") {
                const bool processed = readerOwner.processDbColor();
                if (processed && probe.found)
                    value = probe.captured;
                return processed && probe.found;
            }
        }
        return false;
    };
    const auto makeColor = [] {
        DRW_DbColor value;
        value.parentHandle = 0xCu;
        value.rgb = 0x123456;
        value.bookName = "Acme";
        value.name = "Warm Gray";
        return value;
    };
    const auto payloadMatches = [](const DRW_DbColor& value) {
        return value.rgb == 0x123456 && value.bookName == "Acme"
            && value.name == "Warm Gray";
    };
    const auto writeTyped = [](DRW_DbColor& value, bool binary,
                               std::string& bytes) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1032;
        writer.binFile = binary;
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        const bool ok = writer.writeDbColor(&value, "DBCOLOR")
            && writer.writer->writeString(0, "WIRE_END");
        bytes = output.str();
        return ok;
    };

    for (const bool binary : {false, true}) {
        // The ODA-produced color-book witness carries both the ACI fallback
        // and true color. DXF group order is not guaranteed; the true-color
        // method must survive either order, including an explicit ACI zero.
        for (const int fallback : {0, 254, 256}) {
            for (const bool aciFirst : {false, true}) {
                std::ostringstream sourceBytes;
                std::unique_ptr<dxfWriter> sourceWriter = binary
                    ? std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterBinary>(&sourceBytes))
                    : std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterAscii>(&sourceBytes));
                bool authored = sourceWriter->writeString(0, "DBCOLOR")
                    && sourceWriter->writeString(5, "A91")
                    && sourceWriter->writeString(100, "AcDbColor");
                if (aciFirst) {
                    authored = authored && sourceWriter->writeInt16(62, fallback)
                        && sourceWriter->writeInt32(420, 0xCFD0CF);
                } else {
                    authored = authored && sourceWriter->writeInt32(420, 0xCFD0CF)
                        && sourceWriter->writeInt16(62, fallback);
                }
                authored = authored && sourceWriter->writeUtf8String(
                    430, "RAL CLASSIC$RAL 7047")
                    && sourceWriter->writeString(0, "WIRE_END");
                DRW_DbColor parsed;
                const bool read = authored
                    && readTyped(sourceBytes.str(), binary, parsed);
                t.expect(read && parsed.colorMethod == 0xC2u
                             && parsed.colorIndex == fallback
                             && parsed.hasDxfColorIndex()
                             && parsed.rgb == 0xCFD0CF
                             && parsed.bookName == "RAL CLASSIC"
                             && parsed.name == "RAL 7047",
                         "DBCOLOR true color takes precedence in either DXF group order");
                DRW_DbColor copied(parsed);
                DRW_DbColor assigned;
                assigned = parsed;
                parsed.reset();
                t.expect(read && !parsed.hasDxfColorIndex()
                             && copied.hasDxfColorIndex()
                             && assigned.hasDxfColorIndex(),
                         "DBCOLOR explicit ACI presence survives copies and reset");
                copied.clearDxfColorIndexPresence();
                std::string clearedBytes;
                DRW_DbColor clearedReadback;
                t.expect(!copied.hasDxfColorIndex()
                             && assigned.hasDxfColorIndex()
                             && writeTyped(copied, binary, clearedBytes)
                             && readTyped(clearedBytes, binary, clearedReadback)
                             && !clearedReadback.hasDxfColorIndex(),
                         "DBCOLOR explicit presence can be cleared without changing its copy");
                std::string encoded;
                DRW_DbColor readback;
                const bool wrote = read && writeTyped(assigned, binary, encoded);
                const bool reread = wrote && readTyped(encoded, binary, readback);
                t.expect(reread && readback.hasDxfColorIndex()
                             && readback.colorIndex == fallback
                             && readback.colorMethod == 0xC2u
                             && readback.rgb == 0xCFD0CF
                             && readback.bookName == "RAL CLASSIC"
                             && readback.name == "RAL 7047",
                         "DBCOLOR explicit zero/nonzero ACI fallback survives output and readback");
            }
        }
        std::ostringstream aciBytes;
        std::unique_ptr<dxfWriter> aciWriter = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&aciBytes))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&aciBytes));
        const bool aciAuthored = aciWriter->writeString(0, "DBCOLOR")
            && aciWriter->writeString(5, "A91")
            && aciWriter->writeString(100, "AcDbColor")
            && aciWriter->writeInt16(62, 254)
            && aciWriter->writeString(0, "WIRE_END");
        DRW_DbColor aciOnly;
        t.expect(aciAuthored && readTyped(aciBytes.str(), binary, aciOnly)
                     && aciOnly.colorMethod == 0xC3u
                     && aciOnly.hasDxfColorIndex()
                     && aciOnly.colorIndex == 254u && aciOnly.rgb == -1,
                 "DBCOLOR ACI-only input retains the index color method");
        DRW_DbColor absent = makeColor();
        absent.handle = source;
        std::string absentBytes;
        DRW_DbColor absentReadback;
        t.expect(!absent.hasDxfColorIndex()
                     && writeTyped(absent, binary, absentBytes)
                     && readTyped(absentBytes, binary, absentReadback)
                     && !absentReadback.hasDxfColorIndex(),
                 "DBCOLOR RGB output does not invent an absent ACI fallback");
        bool rejectedInvalidIndices = true;
        for (const std::uint16_t invalid : {257u, 0xFFFFu}) {
            DRW_DbColor invalidIndex = makeColor();
            invalidIndex.handle = source;
            invalidIndex.setDxfColorIndex(invalid);
            std::string rejectedBytes;
            rejectedInvalidIndices = rejectedInvalidIndices
                && !writeTyped(invalidIndex, binary, rejectedBytes)
                && rejectedBytes.empty() && invalidIndex.hasDxfColorIndex()
                && invalidIndex.colorIndex == invalid;
        }
        DRW_DbColor correctedIndex = makeColor();
        correctedIndex.handle = source;
        correctedIndex.setDxfColorIndex(254u);
        std::string retriedBytes;
        DRW_DbColor retriedIndex;
        t.expect(rejectedInvalidIndices
                     && writeTyped(correctedIndex, binary, retriedBytes)
                     && readTyped(retriedBytes, binary, retriedIndex)
                     && retriedIndex.hasDxfColorIndex()
                     && retriedIndex.colorIndex == 254u,
                 "DBCOLOR out-of-domain ACI refusal preserves caller state for corrected retry");
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1032;
        owner.binFile = binary;
        owner.setHandleRemap({{source, emitted}});
        owner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        owner.writer->setRecordInventoryEnabled(true, 16u);
        DRW_DbColor color = makeColor();
        color.handle = source;
        const bool wrote = owner.writer->writeString(0, "SECTION")
            && owner.writer->writeString(2, "OBJECTS")
            && owner.writeDbColor(&color, "DBCOLOR")
            && owner.writer->writeString(0, "WIRE_END");
        const auto binding = owner.m_writingContext
            .sourceHandleToWrittenObjectMap.find(source);
        t.expect(wrote && owner.writer->recordHandleCount(emitted) == 1u
                     && owner.writer->recordHandleHasIdentity(
                            emitted, "DBCOLOR", "OBJECTS")
                     && binding != owner.m_writingContext
                                        .sourceHandleToWrittenObjectMap.end()
                     && binding->second == emitted,
                 "DBCOLOR remaps, inventories, and binds its own identity");
        DRW_DbColor readback;
        const bool read = wrote && readTyped(output.str(), binary, readback);
        t.expect(read && readback.handle == emitted && payloadMatches(readback),
                 "DBCOLOR mapped identity has typed ASCII/Binary readback");

        std::ostringstream allocatedOutput;
        dxfRW allocatedOwner("");
        allocatedOwner.version = DRW::AC1032;
        allocatedOwner.binFile = binary;
        allocatedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&allocatedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&allocatedOutput));
        allocatedOwner.writer->setRecordInventoryEnabled(true, 16u);
        DRW_DbColor generated = makeColor();
        const bool generatedWrite =
            allocatedOwner.writer->writeString(0, "SECTION")
            && allocatedOwner.writer->writeString(2, "OBJECTS")
            && allocatedOwner.writeDbColor(&generated, "DBCOLOR")
            && allocatedOwner.writer->writeString(0, "WIRE_END");
        DRW_DbColor generatedReadback;
        const bool generatedRead = generatedWrite
            && readTyped(allocatedOutput.str(), binary, generatedReadback);
        t.expect(generatedRead && generatedReadback.handle != 0u
                     && generatedReadback.handle != DRW::NoHandle
                     && allocatedOwner.writer->recordHandleCount(
                            generatedReadback.handle) == 1u
                     && payloadMatches(generatedReadback),
                 "DBCOLOR allocates a missing identity and reads back");

        std::ostringstream invalidOutput;
        dxfRW invalidOwner("");
        invalidOwner.version = DRW::AC1032;
        invalidOwner.binFile = binary;
        invalidOwner.setHandleRemap({{source, 0xCu}});
        invalidOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&invalidOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&invalidOutput));
        DRW_DbColor invalid = makeColor();
        invalid.handle = source;
        t.expect(!invalidOwner.writeDbColor(&invalid, "DBCOLOR")
                     && invalidOutput.str().empty(),
                 "DBCOLOR fixed identity remap refusal preserves destination");

        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1032;
        failedOwner.binFile = binary;
        failedOwner.setHandleRemap({{source, emitted}});
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&failedOutput));
        failedOwner.writer->setRecordInventoryEnabled(true, 16u);
        const bool section = failedOwner.writer->writeString(0, "SECTION")
            && failedOwner.writer->writeString(2, "OBJECTS");
        const std::string beforeFailure = failedOutput.str();
        DRW_DbColor malformed = makeColor();
        malformed.handle = source;
        malformed.extData.push_back(new DRW_Variant(
            1009, std::string("unsupported-xdata-code")));
        const bool rejected = section
            && !failedOwner.writeDbColor(&malformed, "DBCOLOR");
        t.expect(rejected && failedOutput.str() == beforeFailure
                     && failedOwner.m_writingContext
                                .sourceHandleToWrittenObjectMap.count(source)
                            == 0u
                     && failedOwner.writer->recordHandleCount(emitted) == 0u,
                 "DBCOLOR late XDATA failure rolls back bytes and identity map");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap({{source, emitted}});
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        retryOwner.writer->setRecordInventoryEnabled(true, 16u);
        DRW_DbColor corrected = makeColor();
        corrected.handle = source;
        const bool retried = retryOwner.writer->writeString(0, "SECTION")
            && retryOwner.writer->writeString(2, "OBJECTS")
            && retryOwner.writeDbColor(&corrected, "DBCOLOR")
            && retryOwner.writer->writeString(0, "WIRE_END");
        DRW_DbColor retryReadback;
        const bool retryRead = retried
            && readTyped(retryOutput.str(), binary, retryReadback);
        t.expect(rejected && retryRead && retryReadback.handle == emitted
                     && payloadMatches(retryReadback),
                 "DBCOLOR corrected fresh-writer retry has typed readback");
    }
}

void testRenderSettingsIdentityRemapping(TestContext& t) {
    constexpr std::uint32_t source = 0xAA1u;
    constexpr std::uint32_t emitted = 0xBA1u;

    class RenderSettingsProbe final : public dx_iface {
    public:
        void addRenderSettings(const DRW_RenderSettings& value) override {
            captured = value;
            found = true;
        }

        DRW_RenderSettings captured;
        bool found {false};
    };

    const auto readTyped = [](const std::string& bytes, bool binary,
                              DRW_RenderSettings& value) {
        std::istringstream input(bytes);
        RenderSettingsProbe probe;
        dxfRW readerOwner("");
        readerOwner.binFile = binary;
        readerOwner.iface = &probe;
        readerOwner.reader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
        int code = 0;
        while (readerOwner.reader->readRec(&code)) {
            if (code != 0)
                continue;
            readerOwner.nextentity = readerOwner.reader->getString();
            if (readerOwner.nextentity == "RENDERSETTINGS") {
                const bool processed = readerOwner.processRenderSettings();
                if (processed && probe.found)
                    value = probe.captured;
                return processed && probe.found;
            }
        }
        return false;
    };
    const auto makeSettings = [] {
        DRW_RenderSettings value;
        value.parentHandle = 0xCu;
        value.m_kind = DRW_RenderSettings::Settings;
        value.m_classVersion = 2;
        value.m_name = "Main Render Settings";
        return value;
    };
    const auto payloadMatches = [](const DRW_RenderSettings& value) {
        return value.m_kind == DRW_RenderSettings::Settings
            && value.m_classVersion == 2
            && value.m_name == "Main Render Settings";
    };

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1032;
        owner.binFile = binary;
        owner.setHandleRemap({{source, emitted}});
        owner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        owner.writer->setRecordInventoryEnabled(true, 16u);
        DRW_RenderSettings settings = makeSettings();
        settings.handle = source;
        const bool wrote = owner.writer->writeString(0, "SECTION")
            && owner.writer->writeString(2, "OBJECTS")
            && owner.writeRenderSettings(&settings, "RENDERSETTINGS")
            && owner.writer->writeString(0, "WIRE_END");
        const auto binding = owner.m_writingContext
            .sourceHandleToWrittenObjectMap.find(source);
        t.expect(wrote && owner.writer->recordHandleCount(emitted) == 1u
                     && owner.writer->recordHandleHasIdentity(
                            emitted, "RENDERSETTINGS", "OBJECTS")
                     && binding != owner.m_writingContext
                                        .sourceHandleToWrittenObjectMap.end()
                     && binding->second == emitted,
                 "RENDERSETTINGS remaps, inventories, and binds its identity");
        DRW_RenderSettings readback;
        const bool read = wrote && readTyped(output.str(), binary, readback);
        t.expect(read && readback.handle == emitted && payloadMatches(readback),
                 "RENDERSETTINGS mapped identity has typed ASCII/Binary readback");

        std::ostringstream allocatedOutput;
        dxfRW allocatedOwner("");
        allocatedOwner.version = DRW::AC1032;
        allocatedOwner.binFile = binary;
        allocatedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&allocatedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&allocatedOutput));
        allocatedOwner.writer->setRecordInventoryEnabled(true, 16u);
        DRW_RenderSettings generated = makeSettings();
        const bool generatedWrite =
            allocatedOwner.writer->writeString(0, "SECTION")
            && allocatedOwner.writer->writeString(2, "OBJECTS")
            && allocatedOwner.writeRenderSettings(
                   &generated, "RENDERSETTINGS")
            && allocatedOwner.writer->writeString(0, "WIRE_END");
        DRW_RenderSettings generatedReadback;
        const bool generatedRead = generatedWrite
            && readTyped(allocatedOutput.str(), binary, generatedReadback);
        t.expect(generatedRead && generatedReadback.handle != 0u
                     && generatedReadback.handle != DRW::NoHandle
                     && allocatedOwner.writer->recordHandleCount(
                            generatedReadback.handle) == 1u
                     && payloadMatches(generatedReadback),
                 "RENDERSETTINGS allocates a missing identity and reads back");

        std::ostringstream invalidOutput;
        dxfRW invalidOwner("");
        invalidOwner.version = DRW::AC1032;
        invalidOwner.binFile = binary;
        invalidOwner.setHandleRemap({{source, 0xCu}});
        invalidOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&invalidOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&invalidOutput));
        DRW_RenderSettings invalid = makeSettings();
        invalid.handle = source;
        t.expect(!invalidOwner.writeRenderSettings(
                         &invalid, "RENDERSETTINGS")
                     && invalidOutput.str().empty(),
                 "RENDERSETTINGS fixed identity refusal preserves destination");

        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1032;
        failedOwner.binFile = binary;
        failedOwner.setHandleRemap({{source, emitted}});
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&failedOutput));
        failedOwner.writer->setRecordInventoryEnabled(true, 16u);
        const bool section = failedOwner.writer->writeString(0, "SECTION")
            && failedOwner.writer->writeString(2, "OBJECTS");
        const std::string beforeFailure = failedOutput.str();
        DRW_RenderSettings malformed = makeSettings();
        malformed.handle = source;
        malformed.extData.push_back(new DRW_Variant(
            1009, std::string("unsupported-xdata-code")));
        const bool rejected = section
            && !failedOwner.writeRenderSettings(
                &malformed, "RENDERSETTINGS");
        t.expect(rejected && failedOutput.str() == beforeFailure
                     && failedOwner.m_writingContext
                                .sourceHandleToWrittenObjectMap.count(source)
                            == 0u
                     && failedOwner.writer->recordHandleCount(emitted) == 0u,
                 "RENDERSETTINGS late XDATA failure rolls back bytes and identity map");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap({{source, emitted}});
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        retryOwner.writer->setRecordInventoryEnabled(true, 16u);
        DRW_RenderSettings corrected = makeSettings();
        corrected.handle = source;
        const bool retried = retryOwner.writer->writeString(0, "SECTION")
            && retryOwner.writer->writeString(2, "OBJECTS")
            && retryOwner.writeRenderSettings(
                   &corrected, "RENDERSETTINGS")
            && retryOwner.writer->writeString(0, "WIRE_END");
        DRW_RenderSettings retryReadback;
        const bool retryRead = retried
            && readTyped(retryOutput.str(), binary, retryReadback);
        t.expect(rejected && retryRead && retryReadback.handle == emitted
                     && payloadMatches(retryReadback),
                 "RENDERSETTINGS corrected fresh-writer retry has typed readback");
    }
}

void testLTypeEquivalentLengthPreservation(TestContext& t) {
    class ExposedLType : public DRW_LType {
    public:
        using DRW_LType::update;
    } value;
    value.updateValues("ROUNDING", "", 2, 19.05, {12.7, -6.35});
    const double computed = 12.7 + 6.35;
    t.expect(computed != 19.05 && value.update() && value.length == 19.05
                 && value.update() && value.length == 19.05,
             "LTYPE preserves a one-ULP-equivalent declared length across synchronization");
    value.path[0] = 10.0;
    t.expect(value.update() && value.length == 10.0 + 6.35
                 && value.segments[0].length == 10.0,
             "LTYPE changed path recomputes total and synchronizes segments");
    value.segments[0].length = 9.0;
    t.expect(value.update() && value.length == 9.0 + 6.35 && value.path[0] == 9.0,
             "LTYPE changed segment recomputes total and synchronizes path");
    value.updateValues("MISMATCH", "", 2, 20.0, {12.7, -6.35});
    t.expect(value.update() && value.length == computed,
             "LTYPE materially inconsistent total is recomputed");
    const double smallest = std::numeric_limits<double>::denorm_min();
    value.updateValues("TINY", "", 1, 0.0, {smallest});
    t.expect(value.update() && value.length == smallest,
             "LTYPE nonzero subnormal pattern does not retain a zero total");
    value.updateValues("INVALID", "", 1, 1.0,
                       {std::numeric_limits<double>::quiet_NaN()});
    const bool refused = !value.update() && value.length == 1.0 && std::isnan(value.path[0]);
    value.path[0] = 1.0;
    t.expect(refused && value.update() && value.length == 1.0,
             "LTYPE invalid pattern leaves caller state intact and permits correction");

    class Interface final : public dx_iface {
    public:
        Interface() { cData = &data; currentBlock = data.mBlock; lineType.updateValues(
            "ROUNDING", "", 2, 19.05, {12.7, -6.35}); }
        void writeLTypes() override { written = dxfW->writeLineType(&lineType); }
        dx_data data;
        DRW_LType lineType;
        bool written{false};
    };
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path() /
            ("libdxfrw-ltype-total-retry-" + std::to_string(
                std::chrono::steady_clock::now().time_since_epoch().count()) +
             (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel = "preserve linetype destination";
        { std::ofstream output(path, std::ios::binary); output << sentinel; }
        Interface iface;
        dxfRW codec(path.string().c_str());
        iface.dxfW = &codec;
        iface.lineType.path[0] = std::numeric_limits<double>::quiet_NaN();
        const bool rejected = !codec.write(&iface, DRW::AC1027, binary);
        std::ifstream retained(path, std::ios::binary);
        const std::string bytes(std::istreambuf_iterator<char>(retained), {});
        retained.close();
        iface.lineType.path[0] = 12.7;
        const bool retried = codec.write(&iface, DRW::AC1027, binary);
        dx_iface reader;
        dx_data imported;
        const bool read = retried && reader.fileImport(path.string(), &imported, false);
        const auto record = std::find_if(imported.lineTypes.begin(), imported.lineTypes.end(),
            [](const DRW_LType& item) { return item.name == "ROUNDING"; });
        t.expect(rejected && bytes == sentinel && retried && iface.written && read
                     && record != imported.lineTypes.end() && record->length == 19.05
                     && record->path == std::vector<double>({12.7, -6.35}),
                 "LTYPE whole-file refusal preserves destination and corrected same-codec retry retains the total");
        iface.dxfW = nullptr;
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }
}

void testBlockRecordInsertReferenceRemapping(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1027;
            owner.binFile = binary;
            owner.setHandleRemap({{0xA50u, 0xB50u}});
            if (useResolver) {
                owner.setReferenceResolver([](std::uint32_t source) {
                    return source == 0xA50u ? 0xC50u : source;
                });
            }
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));

            const bool blockWritten = owner.writeBlockRecord(
                "BLKREFS_TEST", 0, {}, {0xA50u});
            DRW_Insert insert;
            insert.handle = 0xA50u;
            insert.name = "BLKREFS_TEST";
            const bool insertWritten = blockWritten
                && owner.writeInsert(&insert)
                && insert.handle == 0xA50u
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(insertWritten,
                     "BLOCK_RECORD plans INSERT identity while preserving its caller source handle");
            if (!insertWritten)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            std::uint32_t blockInsert = 0u;
            std::uint32_t insertIdentity = 0u;
            std::string recordName;
            bool ended = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    if (recordName == "WIRE_END") {
                        ended = true;
                        break;
                    }
                } else if (recordName == "BLOCK_RECORD" && code == 331) {
                    blockInsert = reader->getHandleString();
                } else if (recordName == "INSERT" && code == 5) {
                    insertIdentity = reader->getHandleString();
                }
            }
            const std::uint32_t expected = useResolver ? 0xC50u : 0xB50u;
            t.expect(ended && blockInsert == expected
                         && insertIdentity == expected
                         && owner.remapEntityHandle(0xA50u) == expected,
                     useResolver
                         ? "BLOCK_RECORD BLKREFS uses resolver identity and shares it with INSERT"
                         : "BLOCK_RECORD BLKREFS uses source remap and shares it with INSERT");
        }

        std::ostringstream rejectedOutput;
        rejectedOutput << "PRESERVED_PREFIX";
        dxfRW rejectedOwner("");
        rejectedOwner.version = DRW::AC1027;
        rejectedOwner.binFile = binary;
        rejectedOwner.setReferenceResolver([](std::uint32_t source) {
            return source == 0xA50u ? 0u : source;
        });
        rejectedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&rejectedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&rejectedOutput));
        rejectedOwner.writer->writeString(1, "PRESERVED_PREFIX");
        const std::string before = rejectedOutput.str();
        const bool refused = !rejectedOwner.writeBlockRecord(
                "BLKREFS_TEST", 0, {}, {0xA50u})
            && rejectedOutput.str() == before;
        t.expect(refused,
                 "BLOCK_RECORD refuses unresolved BLKREFS targets before publishing bytes");
    }
}

void testBlockRecordAdjacentHandleReservations(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const std::uint32_t reserved : {0x31u, 0x32u}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1027;
            owner.binFile = binary;
            owner.setHandleRemap({{0xA50u, reserved}});
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterAscii>(&output));
            owner.writer->setVersion("AC1027", true);
            owner.writer->setCodePage("ANSI_1252");
            owner.writer->setRecordInventoryEnabled(true, 16u);
            DRW_Block block;
            block.name = "RESERVED_BLOCK";
            DRW_Line line;
            line.handle = 0xA50u;
            line.secPoint.x = 1.0;
            const bool wrote = owner.preallocateEntityHandle(line.handle) == reserved
                && owner.writer->writeString(0, "SECTION")
                && owner.writer->writeString(2, "TABLES")
                && owner.writeBlockRecord(block.name)
                && owner.writer->writeString(0, "ENDSEC")
                && owner.writer->writeString(0, "SECTION")
                && owner.writer->writeString(2, "BLOCKS")
                && owner.writeBlock(&block)
                && owner.writeLine(&line)
                && owner.writeBlockEnd()
                && owner.writer->writeString(0, "ENDSEC")
                && owner.writer->writeString(0, "WIRE_END");
            const auto blockRecord = owner.blockMap.find("RESERVED_BLOCK");
            const std::uint32_t expectedRecord = reserved == 0x31u ? 0x32u : 0x33u;
            const bool inventory = wrote && owner.writer->finalizeRecordInventory();
            t.expect(inventory && blockRecord != owner.blockMap.end()
                         && blockRecord->second == expectedRecord
                         && owner.writer->recordHandleHasIdentity(
                                expectedRecord, "BLOCK_RECORD", "TABLES")
                         && owner.writer->recordHandleHasIdentity(
                                expectedRecord + 1u, "BLOCK", "BLOCKS")
                         && owner.writer->recordHandleHasIdentity(
                                expectedRecord + 2u, "ENDBLK", "BLOCKS")
                         && owner.writer->recordHandleHasIdentity(reserved, "LINE", "BLOCKS")
                         && line.handle == 0xA50u,
                     "BLOCK_RECORD skips occupied adjacent identities and preserves the source entity");
        }
    }
}

void testBlockRecordAdjacentHandleWholeFileRetry(TestContext& t) {
    class Interface final : public dx_iface {
    public:
        Interface() { cData = &data; currentBlock = data.mBlock; block.name = "COLLISION"; line.handle = 0xA50u; line.secPoint.x = 7.0; }
        void writeBlockRecords() override {
            planned = dxfW->preallocateEntityHandle(line.handle) == 0x32u
                && dxfW->writeBlockRecord(block.name);
        }
        void writeBlocks() override {
            emitted = planned && dxfW->writeBlock(&block)
                && dxfW->writeLine(&line) && dxfW->writeBlockEnd();
        }
        bool finalizeDxfWrite() override { return emitted && !reject; }
        dx_data data;
        DRW_Block block;
        DRW_Line line;
        bool planned{false}, emitted{false}, reject{true};
    };
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-block-range-retry-" + std::to_string(
                   std::chrono::steady_clock::now().time_since_epoch().count())
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string sentinel = "preserve block-range destination";
        { std::ofstream output(path, std::ios::binary); output << sentinel; }
        Interface iface;
        dxfRW codec(path.string().c_str());
        iface.dxfW = &codec;
        codec.setDxfWriteRecordInventoryEnabled(true, 4096u);
        codec.setHandleRemap({{0xA50u, 0x32u}});
        const bool refused = !codec.write(&iface, DRW::AC1027, binary);
        std::ifstream retained(path, std::ios::binary);
        const std::string bytes(std::istreambuf_iterator<char>(retained), {});
        retained.close();
        iface.reject = false;
        const bool retried = codec.write(&iface, DRW::AC1027, binary);
        dx_iface reader;
        dx_data imported;
        const bool read = retried && reader.fileImport(path.string(), &imported, false);
        bool found = false;
        if (read) {
            for (const auto *item : imported.blocks) {
                if (item == nullptr || item->name != "COLLISION") continue;
                for (const auto *entity : item->ent) {
                    if (const auto *line = dynamic_cast<const DRW_Line *>(entity))
                        found = line->secPoint.x == 7.0 && line->handle == 0x32u;
                }
            }
        }
        t.expect(refused && bytes == sentinel && iface.line.handle == 0xA50u
                     && retried && read && found,
                 "BLOCK_RECORD adjacent-handle collision preserves failed output and retries with typed readback");
        if (retried) {
            if (const char* prefix = std::getenv("LIBDXFRW_KEEP_BLOCK_RANGE_OUTPUT"))
                std::filesystem::copy_file(path, std::string(prefix) +
                    (binary ? "-binary.dxf" : "-ascii.dxf"),
                    std::filesystem::copy_options::overwrite_existing);
        }
        iface.dxfW = nullptr;
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }
}
}
