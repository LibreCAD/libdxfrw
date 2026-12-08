namespace {
void testLayerViewportOverrideXRecordTransport(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-layer-vp-override-" + std::to_string(nonce));
    std::error_code filesystemError;
    std::filesystem::create_directories(directory, filesystemError);
    if (filesystemError) {
        t.expect(false, "generated layer override scratch directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    struct Profile {
        const char* key;
        const char* application;
        int valueCode;
        int value;
    };
    const std::array<Profile, 4> profiles{{
        {"ADSK_XREC_LAYER_ALPHA_OVR", "{ADSK_LYR_ALPHA_OVERRIDE", 440,
         33554661},
        {"ADSK_XREC_LAYER_COLOR_OVR", "{ADSK_LYR_COLOR_OVERRIDE", 420,
         16711680},
        {"ADSK_XREC_LAYER_LINETYPE_OVR", "{ADSK_LYR_LINETYPE_OVERRIDE",
         343, 0},
        {"ADSK_XREC_LAYER_LINEWT_OVR", "{ADSK_LYR_LINEWT_OVERRIDE", 91,
         13}}};
    const auto findEntity = [](const dx_data& data, std::uint32_t handle)
            -> const DRW_Entity* {
        const auto inBlock = [handle](const dx_ifaceBlock* block)
                -> const DRW_Entity* {
            if (block == nullptr)
                return nullptr;
            for (const DRW_Entity* entity : block->ent)
                if (entity != nullptr && entity->handle == handle)
                    return entity;
            return nullptr;
        };
        if (const DRW_Entity* entity = inBlock(data.mBlock))
            return entity;
        for (const dx_ifaceBlock* block : data.blocks)
            if (block != data.mBlock)
                if (const DRW_Entity* entity = inBlock(block))
                    return entity;
        return nullptr;
    };
    const auto findNamedEntry = [](const DRW_Dictionary& dictionary,
                                   const char* key)
            -> const DRW_Dictionary::Entry* {
        const auto found = std::find_if(dictionary.m_entries.begin(),
            dictionary.m_entries.end(), [key](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == key;
            });
        return found == dictionary.m_entries.end() ? nullptr : &*found;
    };
    const auto recordHasExpectedPayload = [&profiles](
            const DRW_XRecord& record, std::size_t profileIndex,
            std::uint32_t viewportHandle, std::uint32_t linetypeHandle,
            std::uint32_t dictionaryHandle) {
        const Profile& profile = profiles[profileIndex];
        const std::size_t expectedHandleCount = profile.valueCode == 343
            ? 2u : 1u;
        if (record.m_cloning != 1 || record.parentHandle != dictionaryHandle
            || record.reactorHandles.size() != 1u
            || record.reactorHandles.front() != dictionaryHandle
            || record.m_dataEntries.size() != 4u
            || record.m_handleValues.size() != expectedHandleCount)
            return false;
        const auto& marker = record.m_dataEntries[0];
        const auto& viewport = record.m_dataEntries[1];
        const auto& value = record.m_dataEntries[2];
        const auto& close = record.m_dataEntries[3];
        if (marker.code() != 102 || marker.type() != DRW_Variant::STRING
            || marker.c_str() == nullptr
            || std::string(marker.c_str()) != profile.application
            || viewport.code() != 335
            || viewport.type() != DRW_Variant::INTEGER64
            || viewport.i64_val() != viewportHandle
            || close.code() != 102 || close.type() != DRW_Variant::STRING
            || close.c_str() == nullptr || std::string(close.c_str()) != "}")
            return false;
        if (profile.valueCode == 343) {
            if (value.code() != 343
                || value.type() != DRW_Variant::INTEGER64
                || value.i64_val() != linetypeHandle
                || record.m_handleValues[0]
                    != std::make_pair(335, viewportHandle)
                || record.m_handleValues[1]
                    != std::make_pair(343, linetypeHandle))
                return false;
        } else if (value.code() != profile.valueCode
                   || value.type() != DRW_Variant::INTEGER
                   || value.i_val() != profile.value
                   || record.m_handleValues[0]
                       != std::make_pair(335, viewportHandle)) {
            return false;
        }
        return record.m_rawData.empty() && !record.m_rawDataValid;
    };
    const auto graphMatches = [&](const dx_data& data,
                                  std::uint8_t profileMask) {
        std::size_t expectedRecords = 0u;
        for (std::size_t index = 0; index < profiles.size(); ++index)
            if ((profileMask & (1u << index)) != 0u)
                ++expectedRecords;
        const auto layer = std::find_if(data.layers.begin(), data.layers.end(),
            [](const DRW_Layer& value) {
                return value.name == "FROZEN_TARGET";
            });
        if (layer == data.layers.end() || layer->xDictHandle == 0u)
            return false;
        const auto dictionary = std::find_if(data.dictionaries.begin(),
            data.dictionaries.end(), [&layer](const DRW_Dictionary& value) {
                return value.handle == layer->xDictHandle;
            });
        const auto linetype = std::find_if(data.lineTypes.begin(),
            data.lineTypes.end(), [](const DRW_LType& value) {
                return value.name == "OVERRIDE_LTYPE";
            });
        if (dictionary == data.dictionaries.end()
            || dictionary->parentHandle != layer->handle
            || dictionary->hardOwner != 1
            || dictionary->m_entries.size() != expectedRecords
            || data.xRecords.size() != expectedRecords
            || ((profileMask & 0x04u) != 0u
                && linetype == data.lineTypes.end()))
            return false;
        std::uint32_t viewportHandle = 0u;
        for (std::size_t index = 0; index < profiles.size(); ++index) {
            if ((profileMask & (1u << index)) == 0u)
                continue;
            const DRW_Dictionary::Entry* entry =
                findNamedEntry(*dictionary, profiles[index].key);
            if (entry == nullptr)
                return false;
            const auto record = std::find_if(data.xRecords.begin(),
                data.xRecords.end(), [entry](const DRW_XRecord& value) {
                    return value.handle == entry->m_handle;
                });
            if (record == data.xRecords.end()
                || record->m_handleValues.empty()
                || record->m_handleValues.front().first != 335)
                return false;
            viewportHandle = record->m_handleValues.front().second;
            break;
        }
        const DRW_Entity* viewportEntity = findEntity(data, viewportHandle);
        if (expectedRecords != 0u
            && (viewportEntity == nullptr
                || dynamic_cast<const DRW_Viewport*>(viewportEntity) == nullptr))
            return false;
        for (std::size_t index = 0; index < profiles.size(); ++index) {
            if ((profileMask & (1u << index)) == 0u)
                continue;
            const DRW_Dictionary::Entry* entry =
                findNamedEntry(*dictionary, profiles[index].key);
            if (entry == nullptr)
                return false;
            const auto record = std::find_if(data.xRecords.begin(),
                data.xRecords.end(), [entry](const DRW_XRecord& value) {
                    return value.handle == entry->m_handle;
                });
            if (record == data.xRecords.end()
                || !recordHasExpectedPayload(*record, index,
                    viewportHandle,
                    linetype == data.lineTypes.end() ? 0u : linetype->handle,
                    dictionary->handle))
                return false;
        }
        return true;
    };
    class DiagnosticExporter final : public dx_iface {
    public:
        DRW_OperationDiagnostic lastWriteDiagnostic;
        void writeObjects() override {
            dx_iface::writeObjects();
            if (dxfW != nullptr)
                lastWriteDiagnostic = dxfW->getLastDiagnostic();
        }
    };

    const auto readFile = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(input)),
                           std::istreambuf_iterator<char>());
    };
    // Codes 420 and 440 appear in the open-source LayerOverrides schema, but
    // Autodesk's XRECORD-specific envelope ends at 369. Preserve/read those
    // inputs and refuse standard XRECORD output until a bounded source-backed
    // compatibility profile exists.
    for (const bool binary : {false, true}) {
        const std::string cell = std::string("extended-")
            + (binary ? "binary" : "ascii");
        const auto expect = [&t, &cell](bool condition, const char* message) {
            const std::string label = cell + ": " + message;
            t.expect(condition, label.c_str());
        };
        const auto input = directory / ("input-" + cell + ".dxf");
        const auto output = directory / ("output-" + cell + ".dxf");
        const bool generated = writeLayoutGraphControl(input, binary,
            false, "703", 4, false, true, 0x0Fu);
        expect(generated,
            "four-profile Layer/VIEWPORT/LTYPE override source is written");
        if (!generated)
            return;
        dx_iface importer;
        dx_data source;
        const bool imported = importer.fileImport(input.string(), &source, false);
        expect(imported && graphMatches(source, 0x0Fu),
            "all four Layer override XRECORDs and dependencies parse in order");
        if (!imported || !graphMatches(source, 0x0Fu))
            return;
        const std::string sentinel = "LAYER_VIEWPORT_OVERRIDE_DESTINATION";
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
        }
        DiagnosticExporter exporter;
        const bool exported = exporter.fileExport(output.string(),
            DRW::AC1027, binary, &source, false);
        expect(!exported && readFile(output) == sentinel
                   && exporter.lastWriteDiagnostic.code
                       == "xrecord-application-code-domain",
            "out-of-range XRECORD group 440 is rejected atomically");
    }

    for (const std::uint8_t profileMask : {0x01u, 0x02u}) {
        for (const bool binary : {false, true}) {
            const std::string cell = std::string(profileMask == 0x01u
                ? "alpha" : "color") + (binary ? "-binary" : "-ascii");
            const auto expect = [&t, &cell](bool condition, const char* message) {
                const std::string label = cell + ": " + message;
                t.expect(condition, label.c_str());
            };
            const auto input = directory / ("input-range-" + cell + ".dxf");
            const auto output = directory / ("output-range-" + cell + ".dxf");
            const bool generated = writeLayoutGraphControl(input, binary,
                false, "703", 4, false, true, profileMask);
            expect(generated,
                "out-of-range override source is generated");
            if (!generated)
                return;
            dx_iface importer;
            dx_data source;
            const bool imported = importer.fileImport(input.string(), &source, false);
            expect(imported && graphMatches(source, profileMask),
                "out-of-range override record parses and is retained");
            if (!imported || !graphMatches(source, profileMask))
                return;
            const std::string sentinel = "LAYER_VIEWPORT_OVERRIDE_DESTINATION";
            {
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
            }
            DiagnosticExporter exporter;
            const bool exported = exporter.fileExport(output.string(),
                DRW::AC1027, binary, &source, false);
            expect(!exported && readFile(output) == sentinel
                   && exporter.lastWriteDiagnostic.code
                       == "xrecord-application-code-domain",
                "application group outside the XRECORD envelope is refused atomically");
        }
    }

    // The in-envelope group 91 lineweight and group 343 linetype references
    // exercise the generic graph writer without widening its accepted domain.
    for (const bool sourceBinary : {false, true}) {
        for (const bool outputBinary : {false, true}) {
            const std::string cell = std::string(sourceBinary ? "binary" : "ascii")
                + "-to-" + (outputBinary ? "binary" : "ascii");
            const auto expect = [&t, &cell](bool condition, const char* message) {
                const std::string label = cell + ": " + message;
                t.expect(condition, label.c_str());
            };
            const auto input = directory / ("input-standard-" + cell + ".dxf");
            const auto output = directory / ("output-standard-" + cell + ".dxf");
            const bool generated = writeLayoutGraphControl(input, sourceBinary,
                false, "703", 4, false, true, 0x0Cu);
            expect(generated,
                "standard group 91/343 Layer override source is written");
            if (!generated)
                return;

            dx_iface importer;
            dx_data source;
            const bool imported = importer.fileImport(input.string(), &source, false);
            expect(imported && graphMatches(source, 0x0Cu),
                "Layer extension dictionary, keys and standard fields parse");
            if (!imported || !graphMatches(source, 0x0Cu))
                return;

            DiagnosticExporter exporter;
            auto dictionary = std::find_if(source.dictionaries.begin(),
                source.dictionaries.end(), [](const DRW_Dictionary& value) {
                    return value.handle == 0xB3u;
                });
            if (dictionary == source.dictionaries.end()) {
                expect(false, "layer override extension dictionary is retained");
                return;
            }
            const std::uint32_t originalOwner = dictionary->parentHandle;
            const std::string sentinel = "LAYER_VIEWPORT_OVERRIDE_DESTINATION";
            {
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
            }
            dictionary->parentHandle = 0x641u;
            const bool refused = !exporter.fileExport(output.string(),
                DRW::AC1027, outputBinary, &source, false);
            dictionary->parentHandle = originalOwner;
            expect(refused && readFile(output) == sentinel,
                "wrong dictionary owner refuses without replacing destination");

            const bool exported = exporter.fileExport(output.string(),
                DRW::AC1027, outputBinary, &source, false);
            dx_iface verifier;
            dx_data readback;
            const bool reimported = exported
                && verifier.fileImport(output.string(), &readback, false);
            expect(reimported && graphMatches(readback, 0x0Cu),
                "corrected same-exporter retry remaps and reads back group 91/343 references");
            if (!reimported || !graphMatches(readback, 0x0Cu))
                return;
        }
    }
}

void testVportBackgroundAndSunFailClosed(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-vport-background-sun-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary VPORT Background/SUN directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    class DirectVportWriter final : public dx_iface {
    public:
        DRW_Vport vport;
        bool emitted {true};

        void writeVports() override {
            emitted = dxfW->writeVport(&vport);
        }
    };

    struct ReferenceCase {
        int code;
        const char* name;
    };
    const ReferenceCase cases[] = {{332, "background"}, {361, "sun"}};
    for (const bool binary : {false, true}) {
        for (const ReferenceCase& item : cases) {
            const std::string suffix = std::string(item.name)
                + (binary ? "-binary" : "-ascii");
            const auto input = directory / (suffix + ".input.dxf");
            const auto adapterOutput = directory / (suffix + ".adapter.dxf");
            const auto directOutput = directory / (suffix + ".direct.dxf");
            t.expect(writeVportShadePlotControl(
                         input, binary, false, 0, false, "0"),
                     "generated baseline VPORT record is complete");
            dx_data source;
            dx_iface reader;
            const bool imported = reader.fileImport(input.string(), &source, false);
            const bool hasVport = imported && source.VPorts.size() == 1u;
            t.expect(hasVport, "generated VPORT baseline imports for graph refusal");
            if (!hasVport)
                continue;
            if (item.code == 332)
                source.VPorts.front().backgroundHandle = 0x777u;
            else
                source.VPorts.front().m_sunHandle = 0x777u;

            const std::string adapterSentinel = "VPORT adapter sentinel";
            {
                std::ofstream existing(adapterOutput,
                    std::ios::binary | std::ios::trunc);
                existing << adapterSentinel;
            }
            dx_iface exporter;
            const bool adapterRejected = !exporter.fileExport(
                adapterOutput.string(), DRW::AC1027, binary, &source, false);
            std::ifstream adapterContentsFile(adapterOutput, std::ios::binary);
            const std::string adapterContents(
                (std::istreambuf_iterator<char>(adapterContentsFile)),
                std::istreambuf_iterator<char>());
            t.expect(adapterRejected && adapterContents == adapterSentinel,
                     binary
                         ? "binary VPORT adapter refuses unclosed Background/SUN atomically"
                         : "ASCII VPORT adapter refuses unclosed Background/SUN atomically");

            if (item.code == 332)
                source.VPorts.front().backgroundHandle = 0;
            else
                source.VPorts.front().m_sunHandle = 0;
            const bool adapterRetried = exporter.fileExport(
                adapterOutput.string(), DRW::AC1027, binary, &source, false);
            t.expect(adapterRetried,
                     binary
                         ? "binary VPORT adapter retries after clearing unsupported reference"
                         : "ASCII VPORT adapter retries after clearing unsupported reference");

            DirectVportWriter direct;
            direct.vport.name = "*ACTIVE";
            if (item.code == 332)
                direct.vport.backgroundHandle = 0x777u;
            else
                direct.vport.m_sunHandle = 0x777u;
            const std::string directSentinel = "VPORT direct sentinel";
            {
                std::ofstream existing(directOutput,
                    std::ios::binary | std::ios::trunc);
                existing << directSentinel;
            }
            dx_data empty;
            const bool directRejected = !direct.fileExport(
                directOutput.string(), DRW::AC1027, binary, &empty, false);
            std::ifstream directContentsFile(directOutput, std::ios::binary);
            const std::string directContents(
                (std::istreambuf_iterator<char>(directContentsFile)),
                std::istreambuf_iterator<char>());
            t.expect(directRejected && !direct.emitted
                         && directContents == directSentinel,
                     binary
                         ? "binary direct VPORT writer refuses unclosed Background/SUN atomically"
                         : "ASCII direct VPORT writer refuses unclosed Background/SUN atomically");

            if (item.code == 332)
                direct.vport.backgroundHandle = 0;
            else
                direct.vport.m_sunHandle = 0;
            const bool directRetried = direct.fileExport(
                directOutput.string(), DRW::AC1027, binary, &empty, false);
            t.expect(directRetried && direct.emitted,
                     binary
                         ? "binary direct VPORT writer retries after clearing unsupported reference"
                         : "ASCII direct VPORT writer retries after clearing unsupported reference");
        }
    }
}

void testVportSunOwnerGraph(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-vport-sun-owner-"
           + std::to_string(std::chrono::steady_clock::now()
                                .time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary VPORT/SUN owner-graph directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};
    class DirectRawSunWriter final : public dx_iface {
    public:
        DRW_RawDxfObject sun;
        bool emitted {true};
        bool useOwnerOverride {true};

        void writeObjects() override {
            emitted = useOwnerOverride
                ? dxfW->writeRawDxfObject(&sun, sun.parentHandle)
                : dxfW->writeRawDxfObject(&sun);
        }
    };

    for (const bool binary : {false, true}) {
        const char* encoding = binary ? "binary" : "ASCII";
        const auto input = directory / (std::string(encoding) + ".input.dxf");
        const auto output = directory / (std::string(encoding) + ".output.dxf");
        const auto directOutput = directory
            / (std::string(encoding) + ".direct-output.dxf");
        const auto directLegacyOutput = directory
            / (std::string(encoding) + ".direct-legacy-output.dxf");
        t.expect(writeVportSunControl(input, binary),
                 "generated VPORT/SUN DXF owner-graph control is complete");

        dx_data source;
        dx_iface importer;
        const bool imported = importer.fileImport(input.string(), &source, false);
        const bool retained = imported && source.sourceFormat == dx_source_format::DXF
            && source.sourceVersion == DRW::AC1027 && source.VPorts.size() == 1u
            && source.VPorts.front().handle == 0x721u
            && source.VPorts.front().m_sunHandle == 0x706u
            && source.suns.size() == 1u && source.suns.front().handle == 0x706u
            && source.suns.front().parentHandle == 0x721u
            && source.rawSunObjects.size() == 1u
            && source.rawSunObjects.front().handle == 0x706u
            && source.rawSunObjects.front().parentHandle == 0x721u;
        t.expect(retained,
                 binary
                     ? "binary VPORT/SUN parser retains the typed owner edge and raw carrier"
                     : "ASCII VPORT/SUN parser retains the typed owner edge and raw carrier");
        if (!retained)
            continue;

        DirectRawSunWriter direct;
        direct.sun = source.rawSunObjects.front();
        dx_data emptySource;
        const std::string directSentinel = "unregistered raw SUN owner";
        {
            std::ofstream existing(directOutput,
                std::ios::binary | std::ios::trunc);
            existing << directSentinel;
        }
        const bool directRefused = !direct.fileExport(
            directOutput.string(), DRW::AC1027, binary, &emptySource, false);
        std::ifstream directContentsFile(directOutput, std::ios::binary);
        const std::string directContents(
            (std::istreambuf_iterator<char>(directContentsFile)),
            std::istreambuf_iterator<char>());
        t.expect(directRefused && !direct.emitted
                     && directContents == directSentinel,
                 binary
                     ? "binary direct raw SUN owner override refuses unregistered graph atomically"
                     : "ASCII direct raw SUN owner override refuses unregistered graph atomically");

        direct.emitted = true;
        direct.useOwnerOverride = false;
        const std::string directLegacySentinel = "unregistered one-argument raw SUN";
        {
            std::ofstream existing(directLegacyOutput,
                std::ios::binary | std::ios::trunc);
            existing << directLegacySentinel;
        }
        const bool directLegacyRefused = !direct.fileExport(
            directLegacyOutput.string(), DRW::AC1027, binary, &emptySource,
            false);
        std::ifstream directLegacyContentsFile(
            directLegacyOutput, std::ios::binary);
        const std::string directLegacyContents(
            (std::istreambuf_iterator<char>(directLegacyContentsFile)),
            std::istreambuf_iterator<char>());
        t.expect(directLegacyRefused && !direct.emitted
                     && directLegacyContents == directLegacySentinel,
                 binary
                     ? "binary legacy one-argument raw SUN writer refuses atomically"
                     : "ASCII legacy one-argument raw SUN writer refuses atomically");

        dx_iface exporter;
        const bool exported = exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        t.expect(exported,
                 binary
                     ? "binary same-version VPORT/SUN owner graph exports"
                     : "ASCII same-version VPORT/SUN owner graph exports");
        if (!exported)
            continue;

        dx_data roundtrip;
        dx_iface roundtripReader;
        const bool roundtripImported = roundtripReader.fileImport(
            output.string(), &roundtrip, false);
        const bool ownerRemapped = roundtripImported
            && roundtrip.VPorts.size() == 1u && roundtrip.suns.size() == 1u
            && roundtrip.rawSunObjects.size() == 1u
            && roundtrip.VPorts.front().handle != 0x721u
            && roundtrip.VPorts.front().m_sunHandle
                == roundtrip.suns.front().handle
            && roundtrip.suns.front().parentHandle
                == roundtrip.VPorts.front().handle
            && roundtrip.rawSunObjects.front().parentHandle
                == roundtrip.VPorts.front().handle
            && roundtrip.rawSunObjects.front().handle
                == roundtrip.suns.front().handle;
        t.expect(ownerRemapped,
                 binary
                     ? "binary export remaps VPORT and raw SUN owner references together"
                     : "ASCII export remaps VPORT and raw SUN owner references together");

        const std::string sentinel = "invalid VPORT/SUN owner graph";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
        }
        source.rawSunObjects.front().parentHandle = 0x722u;
        source.suns.front().parentHandle = 0x722u;
        const bool refused = !exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        std::ifstream contentsFile(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(contentsFile)),
                                   std::istreambuf_iterator<char>());
        t.expect(refused && contents == sentinel,
                 binary
                     ? "binary mismatched SUN owner graph is refused atomically"
                     : "ASCII mismatched SUN owner graph is refused atomically");
    }
}

void testViewportSunOwnerGraph(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-viewport-sun-owner-"
           + std::to_string(std::chrono::steady_clock::now()
                                .time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary VIEWPORT/SUN owner-graph directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};
    const auto findSunViewport = [](dx_data& data) -> DRW_Viewport* {
        const auto findIn = [](std::list<DRW_Entity*>& entities)
                -> DRW_Viewport* {
            for (DRW_Entity* entity : entities) {
                auto* viewport = dynamic_cast<DRW_Viewport*>(entity);
                if (viewport != nullptr && viewport->m_sunHandle != 0)
                    return viewport;
            }
            return nullptr;
        };
        if (data.mBlock != nullptr) {
            if (DRW_Viewport* viewport = findIn(data.mBlock->ent))
                return viewport;
        }
        for (dx_ifaceBlock* block : data.blocks) {
            if (block != nullptr) {
                if (DRW_Viewport* viewport = findIn(block->ent))
                    return viewport;
            }
        }
        return nullptr;
    };

    for (const bool binary : {false, true}) {
        const char* encoding = binary ? "binary" : "ASCII";
        const auto input = directory / (std::string(encoding) + ".input.dxf");
        const auto output = directory / (std::string(encoding) + ".output.dxf");
        t.expect(writeVportSunControl(input, binary, true),
                 "generated VIEWPORT/SUN DXF owner-graph control is complete");
        dx_data source;
        dx_iface importer;
        const bool imported = importer.fileImport(input.string(), &source, false);
        DRW_Viewport* viewport = imported ? findSunViewport(source) : nullptr;
        const bool retained = imported && source.sourceFormat == dx_source_format::DXF
            && source.sourceVersion == DRW::AC1027 && viewport != nullptr
            && viewport->handle == 0x720u && viewport->m_sunHandle == 0x706u
            && source.suns.size() == 1u && source.suns.front().handle == 0x706u
            && source.suns.front().parentHandle == 0x720u
            && source.rawSunObjects.size() == 1u
            && source.rawSunObjects.front().handle == 0x706u
            && source.rawSunObjects.front().parentHandle == 0x720u;
        t.expect(retained,
                 binary
                     ? "binary VIEWPORT/SUN parser retains typed owner edge and raw carrier"
                     : "ASCII VIEWPORT/SUN parser retains typed owner edge and raw carrier");
        if (!retained)
            continue;

        dx_iface exporter;
        const bool exported = exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        t.expect(exported,
                 binary
                     ? "binary same-version VIEWPORT/SUN owner graph exports"
                     : "ASCII same-version VIEWPORT/SUN owner graph exports");
        if (!exported)
            continue;

        dx_data roundtrip;
        dx_iface roundtripReader;
        const bool roundtripImported = roundtripReader.fileImport(
            output.string(), &roundtrip, false);
        DRW_Viewport* roundtripViewport = roundtripImported
            ? findSunViewport(roundtrip) : nullptr;
        const bool ownerRemapped = roundtripViewport != nullptr
            && roundtripViewport->handle != 0x720u
            && roundtrip.suns.size() == 1u && roundtrip.rawSunObjects.size() == 1u
            && roundtripViewport->m_sunHandle == roundtrip.suns.front().handle
            && roundtrip.suns.front().parentHandle == roundtripViewport->handle
            && roundtrip.rawSunObjects.front().parentHandle
                == roundtripViewport->handle
            && roundtrip.rawSunObjects.front().handle
                == roundtrip.suns.front().handle;
        t.expect(ownerRemapped,
                 binary
                     ? "binary export remaps VIEWPORT and raw SUN owner references together"
                     : "ASCII export remaps VIEWPORT and raw SUN owner references together");

        const std::string sentinel = "invalid VIEWPORT/SUN owner graph";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
        }
        source.rawSunObjects.front().parentHandle = 0x722u;
        source.suns.front().parentHandle = 0x722u;
        const bool refused = !exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        std::ifstream contentsFile(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(contentsFile)),
                                   std::istreambuf_iterator<char>());
        t.expect(refused && contents == sentinel,
                 binary
                     ? "binary mismatched VIEWPORT/SUN owner graph is refused atomically"
                     : "ASCII mismatched VIEWPORT/SUN owner graph is refused atomically");
    }
}

void testVportShadePlotRetention(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-vport-shadeplot-"
           + std::to_string(std::chrono::steady_clock::now()
                                .time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary VPORT shade-plot directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    class DirectShadeVportWriter final : public dx_iface {
    public:
        DRW_Vport vport;
        bool emitted = false;
        void writeVports() override { emitted = dxfW->writeVport(&vport); }
    };

    for (const bool binary : {false, true}) {
        // Low-level writer transport is qualified independently of adapter
        // target-graph admission. The caller owns the emitted target.
        const auto directPath = directory / (binary ? "direct-binary.dxf"
                                                     : "direct-ascii.dxf");
        const std::string directFile = directPath.string();
        { std::ofstream seed(directPath, std::ios::binary); seed << "shade-sentinel"; }
        dx_data directData;
        DirectShadeVportWriter direct;
        direct.cData = &directData;
        direct.currentBlock = directData.mBlock;
        direct.vport.name = "*ACTIVE";
        direct.vport.hasDxfShadePlotMode = true;
        direct.vport.shadePlotMode = 2;
        direct.vport.hasDxfShadePlotHandle = true;
        direct.vport.shadePlotHandle = 0x916u;
        bool targetResolved = false;
        dxfRW codec(directFile.c_str());
        direct.dxfW = &codec;
        codec.setReferenceResolver([&targetResolved](std::uint32_t source) {
            return source == 0x916u ? (targetResolved ? 0xB16u : 0u) : source;
        });
        const bool refused = !codec.write(&direct, DRW::AC1027, binary);
        std::ifstream previous(directPath, std::ios::binary);
        const std::string prior{std::istreambuf_iterator<char>(previous), {}};
        previous.close();
        t.expect(refused && !direct.emitted && prior == "shade-sentinel",
                 "unresolved direct VPORT shade reference preserves destination");
        targetResolved = true;
        const bool retried = codec.write(&direct, DRW::AC1027, binary);
        dx_data directReadback;
        dx_iface directReader;
        const bool loaded = retried && directReader.fileImport(
            directFile, &directReadback, false);
        t.expect(loaded && direct.emitted && directReadback.VPorts.size() == 1u
                     && directReadback.VPorts.front().hasDxfShadePlotHandle
                     && directReadback.VPorts.front().shadePlotHandle == 0xB16u
                     && directReadback.VPorts.front().hasDxfShadePlotMode
                     && directReadback.VPorts.front().shadePlotMode == 2,
                 "direct VPORT shade reference retries and reads mapped identity");

        // The no-resolver path has its own handle map. An explicit zero
        // result for a nonzero target must fail and allow the map to be fixed.
        codec.setReferenceResolver({});
        codec.setHandleRemap({{0x916u, 0u}});
        { std::ofstream seed(directPath, std::ios::binary | std::ios::trunc);
          seed << "shade-remap-sentinel"; }
        direct.emitted = false;
        const bool zeroRemapRefused = !codec.write(&direct, DRW::AC1027, binary);
        std::ifstream remapPrevious(directPath, std::ios::binary);
        const std::string remapPrior{std::istreambuf_iterator<char>(remapPrevious), {}};
        remapPrevious.close();
        t.expect(zeroRemapRefused && !direct.emitted
                     && remapPrior == "shade-remap-sentinel",
                 "zero VPORT shade handle remap preserves destination");
        codec.setHandleRemap({{0x916u, 0xA16u}});
        const bool remapRetried = codec.write(&direct, DRW::AC1027, binary);
        dx_data remapReadback;
        dx_iface remapReader;
        const bool remapLoaded = remapRetried && remapReader.fileImport(
            directFile, &remapReadback, false);
        t.expect(remapLoaded && direct.emitted && remapReadback.VPorts.size() == 1u
                     && remapReadback.VPorts.front().shadePlotHandle == 0xA16u,
                 "corrected VPORT shade handle remap retries on same codec");

        for (int mode = 0; mode <= 3; ++mode) {
            const std::string suffix = (binary ? "binary" : "ascii")
                + std::string("-mode-") + std::to_string(mode);
            const auto input = directory / ("input-" + suffix + ".dxf");
            const auto output = directory / ("output-" + suffix + ".dxf");
            t.expect(writeVportShadePlotControl(
                         input, binary, true, mode, true, "0"),
                     "generated VPORT mode/null control is complete");
            dx_data source;
            dx_iface adapter;
            const bool imported = adapter.fileImport(
                input.string(), &source, false);
            const bool parsed = imported && source.VPorts.size() == 1u
                && source.VPorts.front().shadePlotMode == mode
                && source.VPorts.front().hasDxfShadePlotMode
                && source.VPorts.front().shadePlotHandle == 0
                && source.VPorts.front().hasDxfShadePlotHandle;
            const bool exported = parsed && adapter.fileExport(
                output.string(), DRW::AC1027, binary, &source, false);
            dx_data verified;
            dx_iface verifier;
            const bool reread = exported && verifier.fileImport(
                output.string(), &verified, false);
            const bool retained = reread && verified.VPorts.size() == 1u
                && verified.VPorts.front().shadePlotMode == mode
                && verified.VPorts.front().hasDxfShadePlotMode
                && verified.VPorts.front().shadePlotHandle == 0
                && verified.VPorts.front().hasDxfShadePlotHandle;
            t.expect(retained,
                     binary
                         ? "binary VPORT modes 0-3 and explicit-null code 333 round-trip"
                         : "ASCII VPORT modes 0-3 and explicit-null code 333 round-trip");
        }

        const auto absentInput = directory
            / (binary ? "absent-binary.dxf" : "absent-ascii.dxf");
        const auto absentOutput = directory
            / (binary ? "absent-output-binary.dxf" : "absent-output-ascii.dxf");
        t.expect(writeVportShadePlotControl(
                     absentInput, binary, false, 0, false, "0"),
                 "generated absent VPORT shade-plot control is complete");
        dx_data absentSource;
        dx_iface absentAdapter;
        const bool absentImported = absentAdapter.fileImport(
            absentInput.string(), &absentSource, false);
        const bool absentFields = absentImported
            && absentSource.VPorts.size() == 1u
            && !absentSource.VPorts.front().hasDxfShadePlotMode
            && !absentSource.VPorts.front().hasDxfShadePlotHandle;
        const bool absentExported = absentFields && absentAdapter.fileExport(
            absentOutput.string(), DRW::AC1027, binary, &absentSource, false);
        dx_data absentVerified;
        dx_iface absentVerifier;
        const bool absentReread = absentExported && absentVerifier.fileImport(
            absentOutput.string(), &absentVerified, false);
        t.expect(absentReread && absentVerified.VPorts.size() == 1u
                     && !absentVerified.VPorts.front().hasDxfShadePlotMode
                     && !absentVerified.VPorts.front().hasDxfShadePlotHandle,
                 binary
                     ? "binary VPORT shade-plot absence remains distinct from zero"
                     : "ASCII VPORT shade-plot absence remains distinct from zero");

        const auto checkRejectedExport = [&](const char* name,
                                             bool includeMode, int mode,
                                             bool includeHandle,
                                             const char* handle,
                                             DRW::Version targetVersion) {
            const auto input = directory / (std::string(name) + ".input.dxf");
            const auto output = directory / (std::string(name) + ".output.dxf");
            if (!writeVportShadePlotControl(input, binary, includeMode, mode,
                                             includeHandle, handle))
                return false;
            dx_data source;
            dx_iface adapter;
            if (!adapter.fileImport(input.string(), &source, false))
                return false;
            {
                std::ofstream sentinel(output,
                    std::ios::binary | std::ios::trunc);
                sentinel << "vport-shadeplot-sentinel";
            }
            const bool exported = adapter.fileExport(
                output.string(), targetVersion, binary, &source, false);
            std::ifstream contentsFile(output, std::ios::binary);
            const std::string contents(
                (std::istreambuf_iterator<char>(contentsFile)),
                std::istreambuf_iterator<char>());
            return !exported && contents == "vport-shadeplot-sentinel";
        };
        t.expect(checkRejectedExport("non-null-target", true, 2, true,
                                     "A00", DRW::AC1027),
                 binary
                     ? "binary export rejects non-null VPORT code-333 target atomically"
                     : "ASCII export rejects non-null VPORT code-333 target atomically");
        t.expect(checkRejectedExport("modern-mode-4", true, 4, true, "0",
                                     DRW::AC1027)
                     && checkRejectedExport("modern-mode-5", true, 5, true,
                                            "0", DRW::AC1027),
                 binary
                     ? "binary export rejects unqualified VPORT modern shade modes atomically"
                     : "ASCII export rejects unqualified VPORT modern shade modes atomically");
        t.expect(checkRejectedExport("downlevel", true, 2, true, "0",
                                     DRW::AC1018),
                 binary
                     ? "binary export rejects VPORT shade-plot fields before AC1021 atomically"
                     : "ASCII export rejects VPORT shade-plot fields before AC1021 atomically");

        const auto invalidInput = directory
            / (binary ? "invalid-mode-binary.dxf" : "invalid-mode-ascii.dxf");
        t.expect(writeVportShadePlotControl(
                     invalidInput, binary, true, 6, false, "0"),
                 "generated invalid VPORT shade mode control is complete");
        dx_data invalidData;
        dx_iface invalidAdapter;
        t.expect(!invalidAdapter.fileImport(
                     invalidInput.string(), &invalidData, false),
                 binary
                     ? "binary parser rejects out-of-enum VPORT shade mode"
                     : "ASCII parser rejects out-of-enum VPORT shade mode");
    }
}

void testVportVersionLossRefusalAndRetry(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-vport-version-loss-"
           + std::to_string(std::chrono::steady_clock::now()
                                .time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary VPORT version-loss directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    class DirectVportWriter final : public dx_iface {
    public:
        DRW_Vport vport;
        bool emitted = false;

        void writeVports() override { emitted = dxfW->writeVport(&vport); }
    };

    struct Profile {
        const char* name;
        DRW::Version oldVersion;
        DRW::Version retryVersion;
        std::function<void(DRW_Vport&)> setUnsupported;
        std::function<void(DRW_Vport&)> makeRepresentable;
        std::function<bool(const DRW_Vport&)> readbackMatches;
    };
    const Profile profiles[] = {
        {"r2000-fields", DRW::AC1014, DRW::AC1015,
         [](DRW_Vport& value) {
             value.renderMode = 2;
             value.ucsPerVP = true;
             value.ucsOrigin = DRW_Coord(1.0, 2.0, 3.0);
             value.ucsXAxis = DRW_Coord(0.0, 1.0, 0.0);
             value.ucsYAxis = DRW_Coord(-1.0, 0.0, 0.0);
             value.ucsElevation = 4.5;
             value.ucsOrthoType = 3;
         },
         [](DRW_Vport&) {},
         [](const DRW_Vport& value) {
             return value.renderMode == 2 && value.ucsPerVP
                 && value.ucsOrigin.x == 1.0 && value.ucsOrigin.y == 2.0
                 && value.ucsOrigin.z == 3.0
                 && value.ucsXAxis.x == 0.0 && value.ucsXAxis.y == 1.0
                 && value.ucsYAxis.x == -1.0 && value.ucsYAxis.y == 0.0
                 && value.ucsElevation == 4.5 && value.ucsOrthoType == 3;
         }},
        {"r2007-fields", DRW::AC1018, DRW::AC1021,
         [](DRW_Vport& value) {
             value.gridBehavior = 3;
             value.gridMajorLines = 11;
             value.useDefaultLighting = false;
             value.defaultLightingType = 0;
             value.brightness = 0.25;
             value.contrast = 0.75;
         },
         [](DRW_Vport&) {},
         [](const DRW_Vport& value) {
             return value.gridBehavior == 3 && value.gridMajorLines == 11
                 && !value.useDefaultLighting && value.defaultLightingType == 0
                 && value.brightness == 0.25 && value.contrast == 0.75;
         }},
        {"r2007-visual-style-reference", DRW::AC1018, DRW::AC1021,
         [](DRW_Vport& value) { value.visualStyleHandle = 0x777u; },
         [](DRW_Vport&) {},
         [](const DRW_Vport& value) {
             return value.visualStyleHandle == 0x777u;
         }},
        {"r2007-background-reference", DRW::AC1018, DRW::AC1021,
         [](DRW_Vport& value) { value.backgroundHandle = 0x778u; },
         [](DRW_Vport& value) { value.backgroundHandle = 0u; },
         [](const DRW_Vport& value) { return value.backgroundHandle == 0u; }}
    };

    for (const bool binary : {false, true}) {
        for (const Profile& profile : profiles) {
            const std::string suffix = std::string(profile.name)
                + (binary ? "-binary" : "-ascii");
            const auto output = directory / (suffix + ".dxf");
            const std::string sentinel = "vport-version-sentinel";
            {
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
            }
            DirectVportWriter writer;
            writer.vport.name = "*ACTIVE";
            dx_data data;
            profile.setUnsupported(writer.vport);
            writer.cData = &data;
            writer.currentBlock = data.mBlock;
            dxfRW codec(output.string().c_str());
            writer.dxfW = &codec;

            const bool refused = !codec.write(&writer, profile.oldVersion, binary);
            std::ifstream prior(output, std::ios::binary);
            const std::string priorContents(
                (std::istreambuf_iterator<char>(prior)),
                std::istreambuf_iterator<char>());
            const bool refusalIsAtomic = refused && !writer.emitted
                && priorContents == sentinel;
            t.expect(refusalIsAtomic,
                binary ? "binary VPORT down-level omitted state is refused atomically"
                       : "ASCII VPORT down-level omitted state is refused atomically");
            if (!refusalIsAtomic)
                continue;

            profile.makeRepresentable(writer.vport);
            const bool retried = codec.write(&writer, profile.retryVersion, binary);
            dx_iface reader;
            dx_data readback;
            const bool loaded = retried && reader.fileImport(
                output.string(), &readback, false);
            const bool matches = loaded && readback.VPorts.size() == 1u
                && profile.readbackMatches(readback.VPorts.front());
            t.expect(matches,
                binary ? "binary VPORT same-writer retry reads representable fields"
                       : "ASCII VPORT same-writer retry reads representable fields");
        }
    }
}

void testSortEntsPaperLayoutOwnership(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-sortents-layout-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary SORTENTSTABLE layout directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    const auto handleText = [](std::uint32_t handle) {
        std::array<char, 9> text{};
        const auto result = std::to_chars(text.data(),
                                          text.data() + text.size(), handle, 16);
        return result.ec == std::errc{}
            ? std::string(text.data(), result.ptr) : std::string{};
    };
    const auto rawTable = [&handleText](const DRW_SortEntsTable& table) {
        DRW_RawDxfObject raw;
        raw.name = "SORTENTSTABLE";
        raw.handle = table.handle;
        raw.parentHandle = table.parentHandle;
        raw.groups = {{5, handleText(table.handle)},
            {330, handleText(table.parentHandle)},
            {100, std::string("AcDbSortentsTable")},
            {330, handleText(table.m_blockOwnerHandle)}};
        for (std::size_t index = 0;
             index < table.m_entityHandles.size(); ++index) {
            raw.groups.emplace_back(331, handleText(table.m_entityHandles[index]));
            raw.groups.emplace_back(5, handleText(table.m_sortHandles[index]));
        }
        return raw;
    };

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const auto input = directory / ("source-" + encoding + ".dxf");
        const auto output = directory / ("roundtrip-" + encoding + ".dxf");
        t.expect(writeLayoutGraphControl(input, binary),
                 "generated two-paper-layout SORTENTSTABLE source is complete");

        dx_data source;
        dx_iface importer;
        const bool imported = importer.fileImport(input.string(), &source, false);
        t.expect(imported && source.layouts.size() == 3u,
                 "two paper-layout source imports with typed layout ownership");
        if (!imported || source.layouts.size() != 3u)
            continue;
        auto sharedKeyLine = std::make_unique<DRW_Line>();
        sharedKeyLine->handle = 0x713u;
        sharedKeyLine->parentHandle = 0x601u;
        sharedKeyLine->space = DRW::PaperSpace;
        sharedKeyLine->layer = "0";
        sharedKeyLine->basePoint = DRW_Coord(20.0, 0.0, 0.0);
        sharedKeyLine->secPoint = DRW_Coord(21.0, 1.0, 0.0);
        source.mBlock->ent.push_back(sharedKeyLine.release());
        for (DRW_Layout& layout : source.layouts)
            layout.shadePlotHandle.ref = 0;

        const auto addTable = [&source, &rawTable](
                std::uint32_t ownerHandle, std::uint32_t dictionaryHandle,
                std::uint32_t tableHandle, std::uint32_t entityHandle,
                std::uint32_t sortKey) {
            const auto owner = std::find_if(source.blockRecords.begin(),
                source.blockRecords.end(), [ownerHandle](const DRW_Block_Record& record) {
                    return record.handle == ownerHandle;
                });
            if (owner == source.blockRecords.end() || owner->xDictHandle != 0)
                return false;
            owner->xDictHandle = dictionaryHandle;
            DRW_Dictionary dictionary;
            dictionary.handle = dictionaryHandle;
            dictionary.parentHandle = ownerHandle;
            dictionary.m_entries.push_back({"ACAD_SORTENTS", tableHandle});
            source.dictionaries.push_back(std::move(dictionary));
            DRW_SortEntsTable table;
            table.handle = tableHandle;
            table.parentHandle = dictionaryHandle;
            table.m_blockOwnerHandle = ownerHandle;
            table.m_entityHandles.push_back(entityHandle);
            table.m_sortHandles.push_back(sortKey);
            source.sortEntsTables.push_back(table);
            source.rawSortEntsTables.push_back(rawTable(table));
            return true;
        };
        const bool tablesAdded = addTable(0x601u, 0xA100u, 0xA110u,
                                          0x710u, 0u)
            && addTable(0x603u, 0xA101u, 0xA111u, 0x711u, 1u);
        t.expect(tablesAdded,
                 "typed sort tables close independently over Sheet A and Sheet B");
        if (!tablesAdded)
            continue;
        source.sortEntsTables.front().m_entityHandles.push_back(0x713u);
        source.sortEntsTables.front().m_sortHandles.push_back(0u);
        source.rawSortEntsTables.front() = rawTable(source.sortEntsTables.front());

        dx_iface exporter;
        const auto rejected = [&]() {
            {
                std::ofstream sentinel(output,
                    std::ios::binary | std::ios::trunc);
                sentinel << "existing layout destination";
            }
            const bool exported = exporter.fileExport(
                output.string(), DRW::AC1027, binary, &source, false);
            std::ifstream preserved(output, std::ios::binary);
            const std::string contents{
                std::istreambuf_iterator<char>(preserved),
                std::istreambuf_iterator<char>()};
            return !exported && contents == "existing layout destination";
        };
        t.expect(rejected() && source.sortEntsTables.size() == 2u
                     && source.sortEntsTables.back().m_entityHandles
                         == std::vector<std::uint32_t>{0x711u}
                     && source.sortEntsTables.back().m_sortHandles
                         == std::vector<std::uint32_t>{1u},
                 "nonempty additional paper-space sort table refuses without losing source or destination");
        // Continue testing the qualified canonical paper-space graph after
        // the caller explicitly removes the unsupported second table.
        source.sortEntsTables.pop_back();
        source.rawSortEntsTables.pop_back();
        source.dictionaries.remove_if([](const DRW_Dictionary& value) {
            return value.handle == 0xA101u;
        });
        const auto secondOwner = std::find_if(source.blockRecords.begin(),
            source.blockRecords.end(), [](const DRW_Block_Record& value) {
                return value.handle == 0x603u;
            });
        t.expect(secondOwner != source.blockRecords.end(),
                 "second paper-space block remains available for corrected retry");
        if (secondOwner == source.blockRecords.end()) continue;
        secondOwner->xDictHandle = 0u;
        source.sortEntsTables.front().m_entityHandles.front() = 0x711u;
        source.rawSortEntsTables.front() = rawTable(source.sortEntsTables.front());
        t.expect(rejected(),
                 "cross-layout SORTENTSTABLE target is rejected before publication");
        source.sortEntsTables.front().m_entityHandles.front() = 0x710u;
        source.rawSortEntsTables.front() = rawTable(source.sortEntsTables.front());

        t.expect(exporter.fileExport(output.string(), DRW::AC1027, binary,
                                     &source, false),
                 "corrected canonical paper-space SORTENTSTABLE graph retries successfully");
        t.expect(source.sortEntsTables.size() == 1u
                     && source.sortEntsTables.front().m_entityHandles.size() == 2u
                     && source.sortEntsTables.front().m_sortHandles
                         == std::vector<std::uint32_t>{0u, 0u},
                 "sparse table completion is output-only and does not mutate caller pairs");
        dx_data readback;
        dx_iface reader;
        const bool reread = reader.fileImport(output.string(), &readback, false);
        t.expect(reread && readback.sortEntsTables.size() == 1u
                     && readback.layouts.size() == 3u,
                 "ASCII and binary corrected output re-imports the sort table and both layouts");
        if (!reread || readback.sortEntsTables.size() != 1u)
            continue;

        bool closed = true;
        for (const auto& expected : std::array<std::pair<const char*, std::uint32_t>, 1>{
                 std::make_pair("Sheet A", 0u)}) {
            const auto layout = std::find_if(readback.layouts.begin(),
                readback.layouts.end(), [&expected](const DRW_Layout& value) {
                    return value.name == expected.first;
                });
            if (layout == readback.layouts.end()) {
                closed = false;
                continue;
            }
            const std::uint32_t ownerHandle =
                layout->paperSpaceBlockRecordHandle.ref;
            const auto owner = std::find_if(readback.blockRecords.begin(),
                readback.blockRecords.end(), [ownerHandle](const DRW_Block_Record& value) {
                    return value.handle == ownerHandle;
                });
            const auto table = std::find_if(readback.sortEntsTables.begin(),
                readback.sortEntsTables.end(), [ownerHandle](const DRW_SortEntsTable& value) {
                    return value.m_blockOwnerHandle == ownerHandle;
                });
            const auto findEntity = [&readback](std::uint32_t handle)
                    -> const DRW_Entity* {
                const auto find = [handle](const std::list<DRW_Entity*>& entities) {
                    return std::find_if(entities.begin(), entities.end(),
                        [handle](const DRW_Entity* value) {
                            return value != nullptr && value->handle == handle;
                        });
                };
                if (readback.mBlock != nullptr) {
                    const auto found = find(readback.mBlock->ent);
                    if (found != readback.mBlock->ent.end())
                        return *found;
                }
                for (const dx_ifaceBlock* block : readback.blocks) {
                    if (block == nullptr)
                        continue;
                    const auto found = find(block->ent);
                    if (found != block->ent.end())
                        return *found;
                }
                return static_cast<const DRW_Entity*>(nullptr);
            };
            const bool sheetA = std::string(expected.first) == "Sheet A";
            const std::vector<std::uint32_t> expectedKeys = sheetA
                ? std::vector<std::uint32_t>{expected.second, 0x700u,
                                             0x715u, expected.second}
                : std::vector<std::uint32_t>{expected.second, 0x704u};
            std::vector<double> lineStartXs;
            if (table != readback.sortEntsTables.end()) {
                for (std::size_t index = 0;
                     index < table->m_entityHandles.size()
                         && index < table->m_sortHandles.size()
                         && index < expectedKeys.size(); ++index) {
                    const DRW_Entity* entity =
                        findEntity(table->m_entityHandles[index]);
                    if (entity == nullptr || entity->space != DRW::PaperSpace
                        || entity->parentHandle != ownerHandle
                        || table->m_sortHandles[index] != expectedKeys[index]) {
                        closed = false;
                        continue;
                    }
                    if (dynamic_cast<const DRW_Line*>(entity) != nullptr) {
                        lineStartXs.push_back(
                            static_cast<const DRW_Line*>(entity)->basePoint.x);
                    } else if (dynamic_cast<const DRW_Viewport*>(entity) != nullptr) {
                        if (sheetA && index != 1u)
                            closed = false;
                        if (!sheetA && index != 1u)
                            closed = false;
                    } else if (dynamic_cast<const DRW_Circle*>(entity) != nullptr) {
                        if (!sheetA || index != 2u)
                            closed = false;
                    } else {
                        closed = false;
                    }
                }
            }
            const auto dictionary = owner == readback.blockRecords.end()
                ? readback.dictionaries.end()
                : std::find_if(readback.dictionaries.begin(),
                    readback.dictionaries.end(), [&owner](const DRW_Dictionary& value) {
                        return value.handle == owner->xDictHandle;
                    });
            const bool closedThis = owner != readback.blockRecords.end()
                && table != readback.sortEntsTables.end()
                && table->m_entityHandles.size() == expectedKeys.size()
                && table->m_sortHandles == expectedKeys
                && lineStartXs == (sheetA
                    ? std::vector<double>{5.0, 20.0}
                    : std::vector<double>{10.0})
                && dictionary != readback.dictionaries.end()
                && dictionary->parentHandle == ownerHandle
                && dictionary->m_entries.size() == 1u
                && dictionary->m_entries.front().m_name == "ACAD_SORTENTS"
                && dictionary->m_entries.front().m_handle == table->handle;
            closed = closed && closedThis;
        }
        t.expect(closed,
                 "canonical paper-layout sort table, entity, block record and dictionary re-import closed");
    }
}

bool writeTopLevelTableControl(const std::filesystem::path& path, bool binary,
                               bool tableOutsideTables) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1024", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto int16 = [&writer](int code, std::int16_t value) {
        return writer->writeInt16(code, value);
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1024")
        && string(0, "ENDSEC");
    if (!tableOutsideTables)
        written = written && string(0, "SECTION") && string(2, "TABLES");
    written = written && string(0, "TABLE") && string(2, "LAYER")
        && string(5, "A") && string(100, "AcDbSymbolTable")
        && int16(70, 1) && string(0, "LAYER") && string(5, "B")
        && string(100, "AcDbSymbolTableRecord")
        && string(100, "AcDbLayerTableRecord")
        && string(2, "CAM_LAYER") && int16(70, 0) && int16(62, 7)
        && string(6, "CONTINUOUS") && string(0, "ENDTAB");
    if (!tableOutsideTables)
        written = written && string(0, "ENDSEC");
    const auto writeLine = [&]() {
        return string(0, "LINE") && string(8, "CAM_LAYER")
            && writer->writeDouble(10, 1.0)
            && writer->writeDouble(20, 2.0)
            && writer->writeDouble(11, 3.0)
            && writer->writeDouble(21, 4.0);
    };
    written = written && string(0, "SECTION") && string(2, "ENTITIES")
        && writeLine() && string(0, "ENDSEC") && string(0, "EOF");
    output.flush();
    return written && !writer->hasWriteError() && output.good();
}

bool writeUnknownNestedTableControl(const std::filesystem::path& path,
                                    bool binary, std::size_t unknownCount,
                                    bool endsecBeforeEndtab = false,
                                    bool omitEndtab = false) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1024", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto int16 = [&writer](int code, std::int16_t value) {
        return writer->writeInt16(code, value);
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1024")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "TABLES");
    const std::size_t tableCount = endsecBeforeEndtab || omitEndtab
        ? 1u : unknownCount;
    for (std::size_t index = 0; written && index < tableCount; ++index) {
        const std::string tableName = "CUSTOM_UNKNOWN_" + std::to_string(index);
        written = string(0, "TABLE") && string(2, tableName.c_str())
            && string(5, "A") && string(100, "AcDbSymbolTable")
            && int16(70, 1)
            && string(0, "CUSTOM_UNKNOWN_ENTRY") && string(5, "B")
            && string(330, "1F") && string(100, "AcDbSymbolTableRecord")
            && string(2, "ENTRY") && int16(70, 2) && int16(70, 3)
            && string(102, "{LIBDXFRW_TEST")
            && string(1, "application data") && string(102, "}")
            && string(1001, "LIBDXFRW_TEST")
            && string(1000, "extended data");
        if (endsecBeforeEndtab && written)
            written = string(0, "ENDSEC");
        if (omitEndtab && written)
            written = string(0, "EOF");
        if (!endsecBeforeEndtab && !omitEndtab && written)
            written = string(0, "ENDTAB");
    }

    if (!endsecBeforeEndtab && !omitEndtab) {
        written = written && string(0, "TABLE") && string(2, "LAYER")
            && string(5, "C") && string(100, "AcDbSymbolTable")
            && int16(70, 1) && string(0, "LAYER") && string(5, "D")
            && string(100, "AcDbSymbolTableRecord")
            && string(100, "AcDbLayerTableRecord")
            && string(2, "AFTER_UNKNOWN") && int16(70, 0)
            && int16(62, 7) && string(6, "CONTINUOUS")
            && string(0, "ENDTAB") && string(0, "ENDSEC")
            && string(0, "SECTION") && string(2, "ENTITIES")
            && string(0, "LINE") && string(8, "AFTER_UNKNOWN")
            && writer->writeDouble(10, 1.0) && writer->writeDouble(20, 2.0)
            && writer->writeDouble(11, 3.0) && writer->writeDouble(21, 4.0)
            && string(0, "ENDSEC") && string(0, "EOF");
    }
    output.flush();
    return written && !writer->hasWriteError() && output.good();
}

void testUnknownNestedTableSkip(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-unknown-nested-table-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary unknown nested-table directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    for (const bool binary : {false, true}) {
        const std::string format = binary ? "binary" : "ascii";
        const auto path = directory / ("bounded-" + format + ".dxf");
        t.expect(writeUnknownNestedTableControl(path, binary, 20),
                 "generated unknown-table controls include known-width tags and a following known table");
        FixtureInterface interface_;
        dx_data data;
        interface_.attach(&data);
        dxfRW reader(path.string().c_str());
        const bool imported = reader.read(&interface_, false);
        t.expect(imported && reader.getError() == DRW::BAD_NONE,
                 "well-framed unknown nested tables are skipped without failing the read");
        const bool followingLayer = std::count_if(
            data.layers.begin(), data.layers.end(),
            [](const DRW_Layer& layer) {
                return layer.name == "AFTER_UNKNOWN";
            }) == 1;
        const auto diagnostic = reader.getLastDiagnostic();
        const auto skipped = std::find_if(
            diagnostic.secondary.begin(), diagnostic.secondary.end(),
            [](const DRW::OperationDiagnosticEntry& entry) {
                return entry.code == "unsupported-table-skipped";
            });
        t.expect(imported && followingLayer && data.mBlock->ent.size() == 1u,
                 "known table and following entity remain available after opaque table skips");
        t.expect(!diagnostic.failed()
                     && skipped != diagnostic.secondary.end()
                     && skipped->phase == DRW::OperationPhase::Tables
                     && skipped->cause == DRW::OperationCause::None
                     && skipped->message.find("20 unsupported nested TABLE(s)")
                         != std::string::npos
                     && skipped->message.find("CUSTOM_UNKNOWN_0")
                         != std::string::npos
                     && skipped->message.find("12 additional name(s) omitted")
                         != std::string::npos
                     && diagnostic.secondary.size()
                         <= DRW::OperationDiagnostic::MaxSecondaryEntries,
                 "aggregate skip diagnostic is non-failing, identifies names, and stays bounded");

        for (const auto malformed : {std::pair<bool, const char*>{true, "endsec"},
                                      std::pair<bool, const char*>{false, "eof"}}) {
            const auto malformedPath = directory
                / (std::string("malformed-") + malformed.second + "-" + format + ".dxf");
            t.expect(writeUnknownNestedTableControl(
                         malformedPath, binary, 1, malformed.first,
                         !malformed.first),
                     "generated malformed unknown-table framing control is complete");
            FixtureInterface malformedInterface;
            dx_data malformedData;
            malformedInterface.attach(&malformedData);
            dxfRW malformedReader(malformedPath.string().c_str());
            t.expect(!malformedReader.read(&malformedInterface, false)
                         && malformedReader.getError() == DRW::BAD_READ_TABLES,
                     "ENDSEC-before-ENDTAB and missing ENDTAB remain hard failures");
        }
    }
}

bool writeMinimalR12EntitiesControl(const std::filesystem::path& path,
                                    bool binary) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1009", true);
    bool written = writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(11, 3.0)
        && writer->writeDouble(21, 4.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF");
    output.flush();
    return written && !writer->hasWriteError() && output.good();
}

bool writeTopLevelMarkerControl(const std::filesystem::path& path, bool binary,
                                int markerCode, const char* marker) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1024", true);
    const bool written = writer->writeString(0, "SECTION")
        && writer->writeString(2, "HEADER")
        && writer->writeString(9, "$ACADVER")
        && writer->writeString(1, "AC1024")
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(markerCode, marker)
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(11, 3.0)
        && writer->writeDouble(21, 4.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF");
    output.flush();
    return written && !writer->hasWriteError() && output.good();
}

void testDxfTopLevelRecordFraming(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-top-level-framing-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary DXF top-level framing directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    for (const bool binary : {false, true}) {
        const auto suffix = binary ? "binary" : "ascii";
        const auto minimalR12 = directory
            / (std::string("minimal-r12-no-tables-") + suffix + ".dxf");
        t.expect(writeMinimalR12EntitiesControl(minimalR12, binary),
                 "generated minimal R12 control without TABLES is complete");
        FixtureInterface minimalR12Interface;
        dx_data minimalR12Data;
        minimalR12Interface.attach(&minimalR12Data);
        dxfRW minimalR12Reader(minimalR12.string().c_str());
        t.expect(minimalR12Reader.read(&minimalR12Interface, false)
                     && minimalR12Data.mBlock->ent.size() == 1u,
                 "minimal R12 ENTITIES section remains readable without TABLES");

        const auto standard = directory / (std::string("standard-") + suffix + ".dxf");
        t.expect(writeTopLevelTableControl(standard, binary, false),
                 "generated standard TABLES section is complete");
        FixtureInterface standardInterface;
        dx_data standardData;
        standardInterface.attach(&standardData);
        dxfRW standardReader(standard.string().c_str());
        t.expect(standardReader.read(&standardInterface, false),
                 "standard TABLES section remains readable");
        t.expect(std::any_of(standardData.layers.begin(), standardData.layers.end(),
                             [](const DRW_Layer& layer) {
                                 return layer.name == "CAM_LAYER";
                             })
                     && standardData.mBlock->ent.size() == 1u,
                 "standard layer table and following LINE are both delivered");

        const auto orphan = directory / (std::string("orphan-") + suffix + ".dxf");
        t.expect(writeTopLevelTableControl(orphan, binary, true),
                 "generated out-of-section TABLE control is complete");
        FixtureInterface orphanInterface;
        dx_data orphanData;
        orphanInterface.attach(&orphanData);
        dxfRW orphanReader(orphan.string().c_str());
        t.expect(!orphanReader.read(&orphanInterface, false)
                     && orphanReader.getError() == DRW::BAD_READ_SECTION,
                 "out-of-section TABLE is rejected instead of silently skipped");
        t.expect(orphanData.mBlock->ent.empty(),
                 "no entity callbacks are delivered after invalid top-level TABLE framing");

        for (const auto marker : {std::pair<int, const char*>{2, "TABLES"},
                                  std::pair<int, const char*>{0, "ENDSEC"}}) {
            const bool sectionName = marker.first == 2;
            const auto malformed = directory
                / (std::string(sectionName ? "orphan-section-name-"
                                           : "orphan-endsec-")
                   + suffix + ".dxf");
            t.expect(writeTopLevelMarkerControl(
                         malformed, binary, marker.first, marker.second),
                     "generated detached top-level marker control is complete");
            FixtureInterface malformedInterface;
            dx_data malformedData;
            malformedInterface.attach(&malformedData);
            dxfRW malformedReader(malformed.string().c_str());
            t.expect(!malformedReader.read(&malformedInterface, false)
                         && malformedReader.getError() == DRW::BAD_READ_SECTION,
                     "detached section name and ENDSEC are rejected explicitly");
            t.expect(malformedData.mBlock->ent.empty(),
                     "no entity callbacks follow a detached top-level marker");
        }
    }
}

void testNodRootOrdering(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-nod-order-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary NOD ordering directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    for (const bool binary : {false, true}) {
        for (const bool rootOwnerPresent : {false, true}) {
            for (const bool extensionOwnerPresent : {false, true}) {
                const auto path = directory
                    / (std::string("conforming-") + (binary ? "binary" : "ascii")
                       + (rootOwnerPresent ? "-root-zero" : "-root-omitted")
                       + (extensionOwnerPresent ? "-extension-owned.dxf"
                                                 : "-extension-ownerless.dxf"));
                t.expect(writeNodOrderControl(path, binary, false,
                                              rootOwnerPresent,
                                              extensionOwnerPresent),
                         "generated conforming NOD-order control is complete");
                FixtureInterface interface_;
                dx_data data;
                interface_.cData = &data;
                interface_.currentBlock = data.mBlock;
                dxfRW reader(path.string().c_str());
                const bool imported = reader.read(&interface_, false);
                t.expect(imported,
                         "physically first NOD imports despite higher handle and owner spelling");
                const auto root = std::find_if(interface_.dictionaries.begin(),
                    interface_.dictionaries.end(), [](const DRW_Dictionary& value) {
                        return value.handle == 0xB0u;
                    });
                const auto extension = std::find_if(interface_.dictionaries.begin(),
                    interface_.dictionaries.end(), [](const DRW_Dictionary& value) {
                        return value.handle == 3u;
                    });
                const auto layoutDictionary = std::find_if(
                    interface_.dictionaries.begin(), interface_.dictionaries.end(),
                    [](const DRW_Dictionary& value) {
                        return value.handle == 0x500u;
                    });
                t.expect(interface_.dictionaries.size() == 3
                             && root != interface_.dictionaries.end()
                             && root->m_entries.size() == 2
                             && root->m_entries[0].m_name == "ACAD_LAYOUT"
                             && root->m_entries[0].m_handle == 0x500u
                             && root->m_entries[1].m_name == "TEST_ROOT"
                             && root->m_entries[1].m_handle == 0x300u
                             && extension != interface_.dictionaries.end()
                             && extension->m_entries.size() == 1
                             && extension->m_entries.front().m_name == "TEST_EXTENSION"
                             && extension->m_entries.front().m_handle == 0x400u
                             && layoutDictionary != interface_.dictionaries.end()
                             && layoutDictionary->parentHandle == 0xB0u
                             && layoutDictionary->m_entries.size() == 1
                             && layoutDictionary->m_entries.front().m_name
                                    == "NOD_ORDER_LAYOUT"
                             && layoutDictionary->m_entries.front().m_handle
                                    == 0x200u,
                         "root NOD, ACAD_LAYOUT dictionary and extension dictionary retain separate graph roles");
                const auto rawExtension = std::find_if(interface_.rawObjects.begin(),
                    interface_.rawObjects.end(), [](const DRW_RawDxfObject& value) {
                        return value.name == "DICTIONARY" && value.handle == 3u;
                    });
                t.expect(rawExtension != interface_.rawObjects.end()
                             && (extensionOwnerPresent
                                     ? rawExtension->parentHandle == 2u
                                     : rawExtension->parentHandle == 0u)
                             && std::count_if(interface_.rawObjects.begin(),
                                 interface_.rawObjects.end(),
                                 [](const DRW_RawDxfObject& value) {
                                     return value.name == "DICTIONARY"
                                         && value.handle == 0xB0u;
                                 }) == 0,
                         "only the positional root is suppressed from raw dictionary replay");
                t.expect(interface_.layouts.size() == 1
                             && interface_.layouts.front().handle == 0x200u
                             && interface_.layouts.front().name == "NOD_ORDER_LAYOUT"
                             && interface_.layouts.front().parentHandle == 0x500u
                             && interface_.layouts.front()
                                    .paperSpaceBlockRecordHandle.ref == 0x600u,
                         "named ACAD_LAYOUT dictionary entry targets a typed layout with distinct owner and block-record links");
            }
        }

        const auto malformed = directory
            / (binary ? "malformed-binary.dxf" : "malformed-ascii.dxf");
        t.expect(writeNodOrderControl(malformed, binary, true, true, true),
                 "generated owned-first malformed NOD control is complete");
        FixtureInterface malformedInterface;
        dx_data malformedData;
        malformedInterface.cData = &malformedData;
        malformedInterface.currentBlock = malformedData.mBlock;
        dxfRW malformedReader(malformed.string().c_str());
        t.expect(!malformedReader.read(&malformedInterface, false)
                     && malformedReader.getError() == DRW::BAD_READ_OBJECTS,
                 "owned first OBJECTS dictionary is rejected as a malformed NOD root");
        t.expect(malformedInterface.dictionaries.empty()
                     && malformedInterface.rawObjects.empty()
                     && malformedInterface.layouts.empty(),
                 "malformed root rejection occurs before object callbacks are published");

        const auto missingNod = directory
            / (binary ? "non-dictionary-first-binary.dxf"
                      : "non-dictionary-first-ascii.dxf");
        t.expect(writeNodOrderControl(missingNod, binary, false, false, true,
                                      true),
                 "generated no-root compatibility control is complete");
        FixtureInterface missingNodInterface;
        dx_data missingNodData;
        missingNodInterface.cData = &missingNodData;
        missingNodInterface.currentBlock = missingNodData.mBlock;
        dxfRW missingNodReader(missingNod.string().c_str());
        t.expect(missingNodReader.read(&missingNodInterface, false),
                 "legacy OBJECTS stream without a leading NOD remains readable");
        t.expect(std::count_if(missingNodInterface.rawObjects.begin(),
                              missingNodInterface.rawObjects.end(),
                              [](const DRW_RawDxfObject& value) {
                                  return value.name == "DICTIONARY"
                                      && value.handle == 0xB0u;
                              }) == 1,
                 "later ownerless dictionary is retained, not promoted as root");

        const auto output = directory
            / (binary ? "writer-root-first-binary.dxf"
                      : "writer-root-first-ascii.dxf");
        dx_data outputData;
        dx_iface writerInterface;
        t.expect(writerInterface.fileExport(output.string(), DRW::AC1027,
                                            binary, &outputData, false),
                 "empty drawing writer emits a valid OBJECTS section");
        FixtureInterface outputInterface;
        dx_data readbackData;
        t.expect(outputInterface.fileImport(output.string(), &readbackData,
                                            false),
                 "generated output with regenerated NOD re-imports");
        t.expect(outputInterface.dictionaries.size() >= 2
                     && outputInterface.dictionaries[0].handle == 0xCu
                     && outputInterface.dictionaries[0].m_entries.size() >= 1
                     && outputInterface.dictionaries[0].m_entries[0].m_name == "ACAD_GROUP"
                     && outputInterface.dictionaries[1].handle == 0xDu,
                 "writer places regenerated NOD before the reserved ACAD_GROUP dictionary");

        dx_data graphSource;
        graphSource.hasNamedObjectDictionary = true;
        graphSource.namedObjectDictionary.handle = 0xB0u;
        graphSource.namedObjectDictionary.m_entries = {
            {"NOD_CHILD", 0x3u}, {"NOD_DIRECT_XRECORD", 0x5u}};
        DRW_Dictionary child;
        child.handle = 0x3u;
        child.parentHandle = 0xB0u;
        child.m_entries.push_back({"NESTED_XRECORD", 0x4u});
        graphSource.dictionaries.push_back(child);
        DRW_XRecord nested;
        nested.handle = 0x4u;
        nested.parentHandle = 0x3u;
        nested.m_dataEntries.emplace_back(1, UTF8STRING("nested-nod-record"));
        graphSource.xRecords.push_back(nested);
        DRW_XRecord direct;
        direct.handle = 0x5u;
        direct.parentHandle = 0xB0u;
        direct.m_dataEntries.emplace_back(1, UTF8STRING("direct-nod-record"));
        graphSource.xRecords.push_back(direct);
        const auto graphOutput = directory
            / (binary ? "typed-nod-graph-binary.dxf"
                      : "typed-nod-graph-ascii.dxf");
        dx_iface graphWriter;
        const bool graphWritten = graphWriter.fileExport(
            graphOutput.string(), DRW::AC1027, binary, &graphSource,
            false, true);
        dx_data graphReadback;
        dx_iface graphReader;
        const bool graphRead = graphWritten
            && graphReader.fileImport(graphOutput.string(), &graphReadback,
                                      false);
        const auto childRootEntry = std::find_if(
            graphReadback.namedObjectDictionary.m_entries.begin(),
            graphReadback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "NOD_CHILD";
            });
        const auto directRootEntry = std::find_if(
            graphReadback.namedObjectDictionary.m_entries.begin(),
            graphReadback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "NOD_DIRECT_XRECORD";
            });
        const auto exportedChild = std::find_if(
            graphReadback.dictionaries.begin(), graphReadback.dictionaries.end(),
            [&childRootEntry, &graphReadback](const DRW_Dictionary& value) {
                return childRootEntry
                        != graphReadback.namedObjectDictionary.m_entries.end()
                    && value.handle == childRootEntry->m_handle;
            });
        const auto nestedRecord = std::find_if(
            graphReadback.xRecords.begin(), graphReadback.xRecords.end(),
            [&exportedChild, &graphReadback](const DRW_XRecord& value) {
                return exportedChild != graphReadback.dictionaries.end()
                    && value.parentHandle == exportedChild->handle;
            });
        const auto directRecord = std::find_if(
            graphReadback.xRecords.begin(), graphReadback.xRecords.end(),
            [&directRootEntry, &graphReadback](const DRW_XRecord& value) {
                return directRootEntry
                        != graphReadback.namedObjectDictionary.m_entries.end()
                    && value.handle == directRootEntry->m_handle;
            });
        t.expect(graphRead && graphReadback.hasNamedObjectDictionary
                     && graphReadback.namedObjectDictionary.handle == 0xCu
                     && childRootEntry
                         != graphReadback.namedObjectDictionary.m_entries.end()
                     && childRootEntry->m_handle != 0x3u
                     && exportedChild != graphReadback.dictionaries.end()
                     && exportedChild->parentHandle == 0xCu
                     && exportedChild->m_entries.size() == 1u
                     && exportedChild->m_entries.front().m_name
                         == "NESTED_XRECORD"
                     && nestedRecord != graphReadback.xRecords.end()
                     && nestedRecord->handle
                         == exportedChild->m_entries.front().m_handle
                     && nestedRecord->m_dataEntries.size() == 1u
                     && nestedRecord->m_dataEntries.front().content.s != nullptr
                     && *nestedRecord->m_dataEntries.front().content.s
                         == "nested-nod-record"
                     && directRootEntry
                         != graphReadback.namedObjectDictionary.m_entries.end()
                     && directRecord != graphReadback.xRecords.end()
                     && directRecord->parentHandle == 0xCu
                     && directRecord->handle != 0x5u
                     && directRecord->m_dataEntries.size() == 1u
                     && directRecord->m_dataEntries.front().content.s != nullptr
                     && *directRecord->m_dataEntries.front().content.s
                         == "direct-nod-record",
                 "strict export remaps a lower-handle NOD child and closes direct and nested XRECORDs");

        dx_data proxySource;
        proxySource.hasNamedObjectDictionary = true;
        proxySource.namedObjectDictionary.handle = 0xB0u;
        proxySource.namedObjectDictionary.m_entries.push_back(
            {"CUSTOM_PROXY", 0x730u});
        DRW_RawDxfObject rawProxy;
        rawProxy.name = "ACAD_PROXY_OBJECT";
        rawProxy.handle = 0x730u;
        rawProxy.parentHandle = 0xB0u;
        rawProxy.groups.emplace_back(5, UTF8STRING("730"));
        rawProxy.groups.emplace_back(330, UTF8STRING("B0"));
        rawProxy.groups.emplace_back(100, UTF8STRING("AcDbProxyObject"));
        rawProxy.groups.emplace_back(90, std::int32_t{499});
        rawProxy.groups.emplace_back(91, std::int32_t{500});
        rawProxy.groups.emplace_back(93, std::int32_t{0});
        rawProxy.groups.emplace_back(94, std::int32_t{0});
        rawProxy.groups.emplace_back(95, std::int32_t{0});
        rawProxy.groups.emplace_back(70, std::int32_t{0});
        proxySource.rawProxyObjects.push_back(rawProxy);
        DRW_Class proxyClass;
        proxyClass.recName = "LOCAL_CUSTOM_OBJECT";
        proxyClass.className = "LocalCustomObject";
        proxyClass.appName = "LocalTest";
        proxyClass.instanceCount = 1;
        proxyClass.wasaProxyFlag = 1;
        proxySource.dxfClasses.push_back(proxyClass);
        const auto strictProxyOutput = directory
            / (binary ? "strict-proxy-nod-binary.dxf"
                      : "strict-proxy-nod-ascii.dxf");
        {
            std::ofstream sentinel(strictProxyOutput,
                                   std::ios::binary | std::ios::trunc);
            sentinel << "untyped-root-sentinel";
        }
        dx_iface strictProxyWriter;
        const bool strictProxyWritten = strictProxyWriter.fileExport(
            strictProxyOutput.string(), DRW::AC1027, binary, &proxySource,
            false, true);
        std::ifstream strictProxyStream(strictProxyOutput, std::ios::binary);
        const std::string strictProxyBytes(
            (std::istreambuf_iterator<char>(strictProxyStream)),
            std::istreambuf_iterator<char>());
        t.expect(!strictProxyWritten
                     && strictProxyBytes == "untyped-root-sentinel",
                 "strict export rejects a NOD edge to a raw proxy before publication");

        const auto tolerantProxyOutput = directory
            / (binary ? "tolerant-proxy-nod-binary.dxf"
                      : "tolerant-proxy-nod-ascii.dxf");
        dx_iface tolerantProxyWriter;
        const bool tolerantProxyWritten = tolerantProxyWriter.fileExport(
            tolerantProxyOutput.string(), DRW::AC1027, binary, &proxySource,
            false);
        dx_data tolerantProxyReadback;
        dx_iface tolerantProxyReader;
        const bool tolerantProxyRead = tolerantProxyWritten
            && tolerantProxyReader.fileImport(tolerantProxyOutput.string(),
                                              &tolerantProxyReadback, false);
        t.expect(tolerantProxyRead
                     && std::none_of(
                         tolerantProxyReadback.namedObjectDictionary.m_entries.begin(),
                         tolerantProxyReadback.namedObjectDictionary.m_entries.end(),
                         [](const DRW_Dictionary::Entry& entry) {
                             return entry.m_name == "CUSTOM_PROXY";
                         })
                     && tolerantProxyReadback.rawProxyObjects.size() == 1u
                     && tolerantProxyReadback.rawProxyObjects.front().handle
                         == 0x730u
                     && tolerantProxyReadback.rawProxyObjects.front().parentHandle
                         == 0xCu,
                 "tolerant export omits an unsupported NOD edge but preserves its raw proxy object");

        proxySource.namedObjectDictionary.m_entries.clear();
        const auto unreferencedProxyOutput = directory
            / (binary ? "unreferenced-proxy-binary.dxf"
                      : "unreferenced-proxy-ascii.dxf");
        dx_iface unreferencedProxyWriter;
        const bool unreferencedProxyWritten = unreferencedProxyWriter.fileExport(
            unreferencedProxyOutput.string(), DRW::AC1027, binary,
            &proxySource, false, true);
        dx_data unreferencedProxyReadback;
        dx_iface unreferencedProxyReader;
        const bool unreferencedProxyRead = unreferencedProxyWritten
            && unreferencedProxyReader.fileImport(
                unreferencedProxyOutput.string(), &unreferencedProxyReadback,
                false);
        t.expect(unreferencedProxyRead
                     && std::none_of(
                         unreferencedProxyReadback.namedObjectDictionary.m_entries.begin(),
                         unreferencedProxyReadback.namedObjectDictionary.m_entries.end(),
                         [](const DRW_Dictionary::Entry& entry) {
                             return entry.m_name == "CUSTOM_PROXY";
                         })
                     && unreferencedProxyReadback.rawProxyObjects.size() == 1u
                     && unreferencedProxyReadback.rawProxyObjects.front().handle
                         == 0x730u,
                 "unreferenced raw proxy is emitted without creating a dangling NOD edge");
    }
}
}
