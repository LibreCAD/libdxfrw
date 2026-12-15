namespace {
void testVisualStyleRetention(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-visual-style-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary VisualStyle directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};
    const auto activeVport = [](const dx_data& data) -> const DRW_Vport* {
        const auto found = std::find_if(data.VPorts.begin(), data.VPorts.end(),
            [](const DRW_Vport& value) { return value.name == "*ACTIVE"; });
        return found == data.VPorts.end() ? nullptr : &*found;
    };

    for (const bool binary : {false, true}) {
      for (const char* styleHandle : {"701", "1C"}) {
        const std::uint32_t sourceStyleHandle = static_cast<std::uint32_t>(
            std::stoul(styleHandle, nullptr, 16));
        const auto path = directory
            / ((binary ? std::string("visual-style-binary")
                       : std::string("visual-style-ascii"))
               + (sourceStyleHandle == 0x1Cu ? "-collision.dxf" : ".dxf"));
        t.expect(writeVisualStyleRetentionControl(path, binary, true,
                                                  styleHandle, true, "DEAD"),
                 "generated unqualified VIEWPORT shade mode is available");
        dx_data rejectedData;
        dx_iface rejectingImporter;
        dxfRW rejectingReader(path.string().c_str());
        rejectingImporter.cData = &rejectedData;
        rejectingImporter.currentBlock = rejectedData.mBlock;
        const bool danglingImported = rejectingReader.read(&rejectingImporter, false);
        const DRW_Viewport* danglingViewport = nullptr;
        if (rejectedData.mBlock != nullptr) {
            for (const DRW_Entity* entity : rejectedData.mBlock->ent) {
                danglingViewport = dynamic_cast<const DRW_Viewport*>(entity);
                if (danglingViewport != nullptr) break;
            }
        }
        t.expect(danglingImported && danglingViewport != nullptr
                     && danglingViewport->shadePlotMode == 4
                     && danglingViewport->shadePlotHandle == 0xDEADu,
                 "mode-4 VIEWPORT import preserves its unresolved source target");
        const auto refusalPath = directory
            / (binary ? "unqualified-binary.dxf" : "unqualified-ascii.dxf");
        const std::string refusalSentinel = "unqualified viewport destination";
        { std::ofstream sentinel(refusalPath, std::ios::binary); sentinel << refusalSentinel; }
        dx_iface strictWriter;
        const bool unqualifiedExport = strictWriter.fileExport(
            refusalPath.string(), DRW::AC1027, binary, &rejectedData, false, true);
        std::ifstream preserved(refusalPath, std::ios::binary);
        const std::string preservedBytes((std::istreambuf_iterator<char>(preserved)), {});
        t.expect(!unqualifiedExport && preservedBytes == refusalSentinel,
                 "strict VIEWPORT mode-4 closure refuses before publication");
        t.expect(writeVisualStyleRetentionControl(path, binary, true,
                                                  styleHandle, false),
                 "generated VisualStyle graph control is complete");

        dx_data data;
        dx_iface importer;
        importer.cData = &data;
        importer.currentBlock = data.mBlock;
        dxfRW reader(path.string().c_str());
        const bool imported = reader.read(&importer, false);
        const auto styleRoot = std::find_if(
            data.namedObjectDictionary.m_entries.begin(),
            data.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_VISUALSTYLE";
            });
        const auto styleDictionary = std::find_if(
            data.dictionaries.begin(), data.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0x700u;
            });
        const bool typedStyleRetained = data.visualStyles.size() == 1u
            && data.visualStyles.front().handle == sourceStyleHandle
            && data.visualStyles.front().parentHandle == 0x700u
            && data.visualStyles.front().desc == "CustomStyle"
            && data.visualStyles.front().type == 24
            && !data.visualStyles.front().m_bodyDecoded;
        const bool rawStyleRetained = data.rawVisualStyleObjects.size() == 1u
            && data.rawVisualStyleObjects.front().name == "VISUALSTYLE"
            && data.rawVisualStyleObjects.front().handle == sourceStyleHandle
            && data.rawVisualStyleObjects.front().parentHandle == 0x700u
            && data.rawVisualStyleObjects.front().groups.size() == 13u
            && data.rawVisualStyleObjects.front().rawValues.size() == 13u
            && data.rawVisualStyleObjects.front().groups.front().code() == 5
            && data.rawVisualStyleObjects.front().groups[1].code() == 330
            && data.rawVisualStyleObjects.front().groups[9].code() == 40
            && data.rawVisualStyleObjects.front().groups[9].d_val() == 0.75;
        const DRW_Viewport* sourceViewport = nullptr;
        if (data.mBlock != nullptr) {
            for (const DRW_Entity* entity : data.mBlock->ent) {
                sourceViewport = dynamic_cast<const DRW_Viewport*>(entity);
                if (sourceViewport != nullptr)
                    break;
            }
        }
        const DRW_Vport* sourceVport = activeVport(data);
        std::uint32_t interfereObjectStyle = 0;
        std::uint32_t interfereViewportStyle = 0;
        std::uint32_t dragStyle = 1;
        bool interfereObjectPresent = false;
        bool interfereViewportPresent = false;
        bool dragPresent = false;
        const bool headerReferencesRetained =
            data.headerC.getDxfVisualStyleReferenceHandle(
                "$INTERFEREOBJVS", interfereObjectStyle,
                interfereObjectPresent)
            && data.headerC.getDxfVisualStyleReferenceHandle(
                "$INTERFEREVPVS", interfereViewportStyle,
                interfereViewportPresent)
            && data.headerC.getDxfVisualStyleReferenceHandle(
                "$DRAGVS", dragStyle, dragPresent)
            && interfereObjectPresent && interfereViewportPresent
            && dragPresent && interfereObjectStyle == sourceStyleHandle
            && interfereViewportStyle == sourceStyleHandle
            && dragStyle == sourceStyleHandle;
        t.expect(imported && data.hasNamedObjectDictionary
                     && styleRoot
                         != data.namedObjectDictionary.m_entries.end()
                     && styleRoot->m_handle == 0x700u
                     && styleDictionary != data.dictionaries.end()
                     && styleDictionary->parentHandle == 0xB0u
                     && styleDictionary->m_entries.size() == 1u
                     && styleDictionary->m_entries.front().m_name
                         == "CustomStyle"
                     && styleDictionary->m_entries.front().m_handle
                         == sourceStyleHandle
                     && typedStyleRetained && rawStyleRetained
                     && sourceVport != nullptr
                     && sourceVport->visualStyleHandle == sourceStyleHandle
                     && sourceViewport != nullptr
                     && sourceViewport->shadePlotMode == 0
                     && sourceViewport->shadePlotHandle == 0u
                     && headerReferencesRetained,
                 binary
                     ? "binary input retains rooted VisualStyle and VPORT edge"
                     : "ASCII input retains rooted VisualStyle and VPORT edge");

        const auto exportedPath = directory
            / (binary ? "visual-style-export-binary.dxf"
                      : "visual-style-export-ascii.dxf");
        dx_data exportData;
        dx_iface graphAdapter;
        const bool graphImported = graphAdapter.fileImport(
            path.string(), &exportData, false);
        const bool graphExported = graphImported && graphAdapter.fileExport(
            exportedPath.string(), DRW::AC1027, binary, &exportData, false);
        dx_data verifiedData;
        dx_iface verifier;
        const bool graphVerified = graphExported && verifier.fileImport(
            exportedPath.string(), &verifiedData, false);
        const DRW_Viewport* exportedViewport = nullptr;
        if (graphVerified && verifiedData.mBlock != nullptr) {
            for (const DRW_Entity* entity : verifiedData.mBlock->ent) {
                exportedViewport = dynamic_cast<const DRW_Viewport*>(entity);
                if (exportedViewport != nullptr)
                    break;
            }
        }
        const DRW_Vport* exportedVport = activeVport(verifiedData);
        const auto exportedStyleRoot = std::find_if(
            verifiedData.namedObjectDictionary.m_entries.begin(),
            verifiedData.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_VISUALSTYLE";
            });
        std::uint32_t emittedInterfereObjectStyle = 0;
        std::uint32_t emittedInterfereViewportStyle = 0;
        std::uint32_t emittedDragStyle = 1;
        bool emittedInterfereObjectPresent = false;
        bool emittedInterfereViewportPresent = false;
        bool emittedDragPresent = false;
        const bool emittedHeaderTargets = graphVerified
            && !verifiedData.visualStyles.empty()
            && verifiedData.headerC.getDxfVisualStyleReferenceHandle(
                "$INTERFEREOBJVS", emittedInterfereObjectStyle,
                emittedInterfereObjectPresent)
            && verifiedData.headerC.getDxfVisualStyleReferenceHandle(
                "$INTERFEREVPVS", emittedInterfereViewportStyle,
                emittedInterfereViewportPresent)
            && verifiedData.headerC.getDxfVisualStyleReferenceHandle(
                "$DRAGVS", emittedDragStyle, emittedDragPresent)
            && emittedInterfereObjectPresent
            && emittedInterfereViewportPresent && emittedDragPresent
            && emittedInterfereObjectStyle
                == verifiedData.visualStyles.front().handle
            && emittedInterfereViewportStyle
                == verifiedData.visualStyles.front().handle
            && emittedDragStyle == verifiedData.visualStyles.front().handle
            && (sourceStyleHandle != 0x1Cu
                || emittedInterfereObjectStyle != sourceStyleHandle);
        const bool emittedStyleTarget = graphVerified
            && emittedHeaderTargets
            && verifiedData.visualStyles.size() == 1u
            && exportedVport != nullptr
            && exportedVport->visualStyleHandle
                == verifiedData.visualStyles.front().handle
            && (sourceStyleHandle != 0x1Cu
                || exportedVport->visualStyleHandle != sourceStyleHandle)
            && exportedViewport != nullptr
            && exportedViewport->shadePlotMode == 0
            && exportedViewport->shadePlotHandle == 0u
            && exportedStyleRoot
                != verifiedData.namedObjectDictionary.m_entries.end()
            && std::any_of(verifiedData.dictionaries.begin(),
                verifiedData.dictionaries.end(),
                [&exportedStyleRoot, &verifiedData](
                    const DRW_Dictionary& dictionary) {
                    return dictionary.handle == exportedStyleRoot->m_handle
                        && dictionary.m_entries.size() == 1u
                        && dictionary.m_entries.front().m_handle
                            == verifiedData.visualStyles.front().handle;
                });
        t.expect(emittedStyleTarget,
                 binary
                     ? "binary adapter round-trip remaps VPORT code-348 to rooted VisualStyle"
                     : "ASCII adapter round-trip remaps VPORT code-348 to rooted VisualStyle");

        const auto noStylePath = directory
            / (binary ? "no-visual-style-binary.dxf"
                      : "no-visual-style-ascii.dxf");
        t.expect(writeVisualStyleRetentionControl(noStylePath, binary, false),
                 "generated no-VisualStyle control is complete");
        dx_data noStyleData;
        dx_iface noStyleImporter;
        noStyleImporter.cData = &noStyleData;
        noStyleImporter.currentBlock = noStyleData.mBlock;
        dxfRW noStyleReader(noStylePath.string().c_str());
        const bool noStyleRead = noStyleReader.read(&noStyleImporter, false);
        std::uint32_t noStyleDragHandle = 1;
        bool noStyleDragPresent = false;
        const bool noStyleNullRetained =
            noStyleData.headerC.getDxfVisualStyleReferenceHandle(
                "$DRAGVS", noStyleDragHandle, noStyleDragPresent)
            && noStyleDragPresent && noStyleDragHandle == 0;
        t.expect(noStyleRead
                     && noStyleData.visualStyles.empty()
                     && noStyleData.rawVisualStyleObjects.empty()
                     && noStyleNullRetained,
                 binary
                     ? "binary explicit-null HEADER reference is retained without style callbacks"
                     : "ASCII explicit-null HEADER reference is retained without style callbacks");
        const auto noStyleOutputPath = directory
            / (binary ? "no-visual-style-output-binary.dxf"
                      : "no-visual-style-output-ascii.dxf");
        dx_data noStyleRoundTripData;
        dx_iface noStyleRoundTripAdapter;
        const bool noStyleExported = noStyleRoundTripAdapter.fileImport(
            noStylePath.string(), &noStyleRoundTripData, false)
            && noStyleRoundTripAdapter.fileExport(noStyleOutputPath.string(),
                DRW::AC1027, binary, &noStyleRoundTripData, false);
        dx_data noStyleVerifiedData;
        dx_iface noStyleVerifier;
        const bool noStyleRoundTrip = noStyleExported
            && noStyleVerifier.fileImport(noStyleOutputPath.string(),
                                           &noStyleVerifiedData, false);
        std::uint32_t verifiedNullDragHandle = 1;
        bool verifiedNullDragPresent = false;
        t.expect(noStyleRoundTrip
                     && noStyleVerifiedData.headerC
                         .getDxfVisualStyleReferenceHandle(
                             "$DRAGVS", verifiedNullDragHandle,
                             verifiedNullDragPresent)
                     && verifiedNullDragPresent
                     && verifiedNullDragHandle == 0,
                 binary
                     ? "binary export preserves an explicit-null HEADER VisualStyle reference"
                     : "ASCII export preserves an explicit-null HEADER VisualStyle reference");
        const auto noStyleVport = std::find_if(
            noStyleRoundTripData.VPorts.begin(), noStyleRoundTripData.VPorts.end(),
            [](const DRW_Vport& value) { return value.name == "*ACTIVE"; });
        t.expect(noStyleVport != noStyleRoundTripData.VPorts.end()
                     && noStyleVport->visualStyleHandle == 0,
                 binary
                     ? "binary no-style VPORT has no VisualStyle edge"
                     : "ASCII no-style VPORT has no VisualStyle edge");
        if (noStyleVport != noStyleRoundTripData.VPorts.end()) {
            const auto invalidPath = directory
                / (binary ? "vport-dangling-binary.dxf"
                          : "vport-dangling-ascii.dxf");
            {
                std::ofstream sentinel(invalidPath,
                    std::ios::binary | std::ios::trunc);
                sentinel << "vport-visual-style-sentinel";
            }
            noStyleVport->visualStyleHandle = 0x777u;
            const bool rejected = !noStyleRoundTripAdapter.fileExport(
                invalidPath.string(), DRW::AC1027, binary,
                &noStyleRoundTripData, false);
            std::ifstream invalidOutput(invalidPath, std::ios::binary);
            const std::string invalidBytes(
                (std::istreambuf_iterator<char>(invalidOutput)),
                std::istreambuf_iterator<char>());
            noStyleVport->visualStyleHandle = 0;
            const bool retry = noStyleRoundTripAdapter.fileExport(
                invalidPath.string(), DRW::AC1027, binary,
                &noStyleRoundTripData, false);
            t.expect(rejected && invalidBytes == "vport-visual-style-sentinel"
                         && retry,
                     binary
                         ? "binary export rejects dangling VPORT VisualStyle atomically and retries"
                         : "ASCII export rejects dangling VPORT VisualStyle atomically and retries");
        }
      }
    }

    for (const bool binary : {false, true}) {
        const auto checkRejectedExport = [&](const char* name,
                                             DRW::Version targetVersion,
                                             const char* value) {
            const auto outputPath = directory / name;
            {
                std::ofstream sentinel(outputPath,
                    std::ios::binary | std::ios::trunc);
                sentinel << "header-visual-style-sentinel";
            }
            dx_data data;
            data.headerC.addStr("$DRAGVS", value, 349);
            dx_iface adapter;
            const bool exported = adapter.fileExport(
                outputPath.string(), targetVersion, binary, &data, false);
            std::ifstream output(outputPath, std::ios::binary);
            const std::string bytes((std::istreambuf_iterator<char>(output)),
                                    std::istreambuf_iterator<char>());
            return !exported && bytes == "header-visual-style-sentinel";
        };
        t.expect(checkRejectedExport(
                     binary ? "header-dangling-binary.dxf"
                            : "header-dangling-ascii.dxf",
                     DRW::AC1027, "123456"),
                 binary
                     ? "binary export rejects an unrooted HEADER VisualStyle target atomically"
                     : "ASCII export rejects an unrooted HEADER VisualStyle target atomically");
        t.expect(checkRejectedExport(
                     binary ? "header-downlevel-binary.dxf"
                            : "header-downlevel-ascii.dxf",
                     DRW::AC1018, "0"),
                 binary
                     ? "binary export rejects a present HEADER VisualStyle variable for AC1018 atomically"
                     : "ASCII export rejects a present HEADER VisualStyle variable for AC1018 atomically");
    }

    const auto wrongClassPath = directory / "header-wrong-class-input.dxf";
    const auto wrongClassOutput = directory / "header-wrong-class-output.dxf";
    t.expect(writeVisualStyleRetentionControl(wrongClassPath, false, true,
                                              "701", false),
             "generated wrong-class HEADER reference source is complete");
    dx_data wrongClassData;
    dx_iface wrongClassAdapter;
    const bool wrongClassImported = wrongClassAdapter.fileImport(
        wrongClassPath.string(), &wrongClassData, false);
    wrongClassData.headerC.addStr("$DRAGVS", "700", 349);
    {
        std::ofstream sentinel(wrongClassOutput,
            std::ios::binary | std::ios::trunc);
        sentinel << "header-wrong-class-sentinel";
    }
    const bool wrongClassExported = wrongClassImported
        && wrongClassAdapter.fileExport(wrongClassOutput.string(),
            DRW::AC1027, false, &wrongClassData, false);
    std::ifstream wrongClassOutputFile(wrongClassOutput, std::ios::binary);
    const std::string wrongClassBytes(
        (std::istreambuf_iterator<char>(wrongClassOutputFile)),
        std::istreambuf_iterator<char>());
    t.expect(wrongClassImported && !wrongClassExported
                 && wrongClassBytes == "header-wrong-class-sentinel",
             "export rejects HEADER VisualStyle target of dictionary class atomically");
}

void testViewLiveSectionFailClosed(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-view-live-section-"
           + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary VIEW LiveSection directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    class DirectViewWriter final : public dx_iface {
    public:
        void writeViews() override {
            DRW_View view;
            view.name = "DIRECT_LIVE_SECTION_VIEW";
            view.m_liveSectionHandle = 0x777u;
            lowLevelWrite = dxfW->writeView(&view);
        }
        bool lowLevelWrite {true};
    };

    for (const bool binary : {false, true}) {
        const auto input = directory
            / (binary ? "live-section-binary.dxf" : "live-section-ascii.dxf");
        t.expect(writeViewReferenceControl(
                     input, binary, 334, "LIVE_SECTION_VIEW"),
                 "generated VIEW code-334 control is complete");
        dx_data data;
        dx_iface adapter;
        const bool imported = adapter.fileImport(input.string(), &data, false);
        const auto sourceView = std::find_if(data.views.begin(), data.views.end(),
            [](const DRW_View& view) {
                return view.name == "LIVE_SECTION_VIEW";
            });
        t.expect(imported && sourceView != data.views.end()
                     && sourceView->m_liveSectionHandle == 0x777u,
                 binary
                     ? "binary parser retains VIEW LiveSection code-334 handle"
                     : "ASCII parser retains VIEW LiveSection code-334 handle");
        if (!imported || sourceView == data.views.end())
            continue;

        const auto rejectedPath = directory
            / (binary ? "live-section-rejected-binary.dxf"
                      : "live-section-rejected-ascii.dxf");
        const std::string sentinel = "live-section destination sentinel";
        {
            std::ofstream output(rejectedPath,
                std::ios::binary | std::ios::trunc);
            output << sentinel;
        }
        const bool rejected = !adapter.fileExport(
            rejectedPath.string(), DRW::AC1027, binary, &data, false);
        std::ifstream rejectedOutput(rejectedPath, std::ios::binary);
        const std::string rejectedBytes(
            (std::istreambuf_iterator<char>(rejectedOutput)), {});
        t.expect(rejected && rejectedBytes == sentinel,
                 binary
                     ? "binary adapter refuses unqualified VIEW code-334 edge atomically"
                     : "ASCII adapter refuses unqualified VIEW code-334 edge atomically");

        sourceView->m_liveSectionHandle = 0;
        const auto correctedPath = directory
            / (binary ? "live-section-corrected-binary.dxf"
                      : "live-section-corrected-ascii.dxf");
        const bool corrected = adapter.fileExport(
            correctedPath.string(), DRW::AC1027, binary, &data, false);
        bool correctedViewWire = false;
        bool emittedLiveSection = false;
        bool emittedOrthoWithoutUcs = false;
        bool sawNoUcsFlag = false;
        if (corrected) {
            std::ifstream output(correctedPath, std::ios::binary);
            if (binary)
                output.seekg(22);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&output))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&output));
            bool inViewRecord = false;
            bool sawViewRecord = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    inViewRecord = reader->getString() == "VIEW";
                    sawViewRecord = sawViewRecord || inViewRecord;
                    continue;
                }
                if (!inViewRecord)
                    continue;
                if (code == 334)
                    emittedLiveSection = true;
                else if (code == 72)
                    sawNoUcsFlag = reader->getInt32() == 0;
                else if (code == 79)
                    emittedOrthoWithoutUcs = true;
            }
            correctedViewWire = sawViewRecord && sawNoUcsFlag
                && !emittedLiveSection && !emittedOrthoWithoutUcs;
        }
        dx_data verifiedData;
        dx_iface verifier;
        const bool verified = corrected && verifier.fileImport(
            correctedPath.string(), &verifiedData, false);
        const auto verifiedView = std::find_if(
            verifiedData.views.begin(), verifiedData.views.end(),
            [](const DRW_View& view) {
                return view.name == "LIVE_SECTION_VIEW";
            });
        t.expect(verified && verifiedView != verifiedData.views.end()
                     && verifiedView->m_liveSectionHandle == 0
                     && !verifiedView->hasUCS && correctedViewWire,
                 binary
                     ? "binary same-adapter retry succeeds after LiveSection is cleared and emits no inapplicable UCS group 79"
                     : "ASCII same-adapter retry succeeds after LiveSection is cleared and emits no inapplicable UCS group 79");

        const auto lowLevelPath = directory
            / (binary ? "live-section-low-level-binary.dxf"
                      : "live-section-low-level-ascii.dxf");
        {
            std::ofstream output(lowLevelPath,
                std::ios::binary | std::ios::trunc);
            output << sentinel;
        }
        dx_data emptyData;
        DirectViewWriter directWriter;
        const bool lowLevelExport = directWriter.fileExport(
            lowLevelPath.string(), DRW::AC1027, binary, &emptyData, false);
        std::ifstream lowLevelOutput(lowLevelPath, std::ios::binary);
        const std::string lowLevelBytes(
            (std::istreambuf_iterator<char>(lowLevelOutput)), {});
        t.expect(!lowLevelExport && !directWriter.lowLevelWrite
                     && lowLevelBytes == sentinel,
                 binary
                     ? "binary direct VIEW writer refuses code-334 atomically"
                     : "ASCII direct VIEW writer refuses code-334 atomically");
    }
}

void testViewLiveSectionReferenceClosure(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-view-live-section-closure-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary VIEW LiveSection closure directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    const std::string sentinel = "LiveSection refusal sentinel";
    for (const bool binary : {false, true}) {
        const auto input = directory
            / (binary ? "source-binary.dxf" : "source-ascii.dxf");
        t.expect(writeViewReferenceControl(
                     input, binary, 334, "LIVE_SECTION_VIEW", true),
                 "generated VIEW LiveSection and SECTIONSETTINGS source is complete");
        dx_data data;
        dx_iface adapter;
        const bool imported = adapter.fileImport(input.string(), &data, false);
        const auto sourceView = std::find_if(
            data.views.begin(), data.views.end(), [](const DRW_View& view) {
                return view.name == "LIVE_SECTION_VIEW";
            });
        const auto sourceSettings = std::find_if(
            data.sectionRecords.begin(), data.sectionRecords.end(),
            [](const DRW_Section& record) {
                return record.m_kind == DRW_Section::Settings;
            });
        const auto sourceManager = std::find_if(
            data.sectionRecords.begin(), data.sectionRecords.end(),
            [](const DRW_Section& record) {
                return record.m_kind == DRW_Section::Manager;
            });
        t.expect(imported && sourceView != data.views.end()
                     && sourceView->m_liveSectionHandle == 0x777u
                     && sourceSettings != data.sectionRecords.end()
                     && data.sectionRecords.size() == 2u
                     && sourceSettings->handle == 0x788u
                     && sourceSettings->m_types.size() == 1u
                     && sourceSettings->m_types.front().m_sourceHandles
                         == std::vector<std::uint32_t>{0x777u}
                     && sourceSettings->m_types.front().m_geometry.size() == 1u
                     && sourceSettings->m_types.front().m_geometry.front()
                             .m_numGeometries == 1
                     && sourceSettings->m_types.front().m_geometry.front()
                             .m_hexIndex == 2
                     && sourceSettings->m_types.front().m_geometry.front()
                             .m_flags == 3
                     && sourceSettings->m_types.front().m_geometry.front()
                             .m_color == 2
                     && sourceSettings->m_types.front().m_geometry.front()
                             .m_layer == "0"
                     && sourceSettings->m_types.front().m_geometry.front()
                             .m_lineType == "CONTINUOUS"
                     && sourceSettings->m_types.front().m_geometry.front()
                             .m_plotStyle == "Normal"
                     && sourceSettings->m_types.front().m_geometry.front()
                             .m_lineWeight == 25
                     && sourceSettings->m_types.front().m_geometry.front()
                             .m_hatchPattern == "SOLID"
                     && sourceManager != data.sectionRecords.end()
                     && sourceManager->m_sectionHandles
                         == std::vector<std::uint32_t>{0x777u}
                     && data.rawSectionRecords.size() == 2u,
                 "generated source retains VIEW, SECTIONMANAGER and nested typed/raw SECTIONSETTINGS callbacks");
        if (!imported || sourceView == data.views.end()
            || sourceSettings == data.sectionRecords.end()
            || sourceManager == data.sectionRecords.end())
            continue;
        const DRW_Section settingsSource = *sourceSettings;
        const DRW_Section managerSource = *sourceManager;
        data.sectionRecords.clear();

        const auto refusalPreservesDestination = [&](
                const std::filesystem::path& path, DRW::Version version,
                const char* label) {
            {
                std::ofstream output(path,
                    std::ios::binary | std::ios::trunc);
                output << sentinel;
            }
            const bool rejected = !adapter.fileExport(
                path.string(), version, binary, &data, false);
            std::ifstream output(path, std::ios::binary);
            const std::string bytes(
                (std::istreambuf_iterator<char>(output)), {});
            t.expect(rejected && bytes == sentinel, label);
        };

        // Existing entity identity is insufficient unless it is the right
        // runtime type and unique in the complete retained entity census.
        auto* wrongKind = new DRW_Point();
        wrongKind->handle = sourceView->m_liveSectionHandle;
        data.mBlock->ent.push_back(wrongKind);
        refusalPreservesDestination(
            directory / (binary ? "wrong-kind-binary.dxf"
                                : "wrong-kind-ascii.dxf"),
            DRW::AC1027,
            "VIEW LiveSection rejects a same-handle non-SECTIONOBJECT target");
        data.mBlock->ent.pop_back();
        delete wrongKind;

        auto* section = new DRW_SectionObject();
        section->handle = sourceView->m_liveSectionHandle;
        section->m_name = "LIVE_SECTION_TARGET";
        data.mBlock->ent.push_back(section);

        section->m_sectionSettingsHandle = 0x788u;
        data.sectionRecords.push_back(managerSource);
        refusalPreservesDestination(
            directory / (binary ? "missing-settings-binary.dxf"
                                : "missing-settings-ascii.dxf"),
            DRW::AC1027,
            "VIEW LiveSection rejects a missing SECTION_SETTINGS target");

        DRW_Section wrongSettingsKind = settingsSource;
        wrongSettingsKind.m_kind = DRW_Section::Manager;
        wrongSettingsKind.m_sectionCount = 0;
        wrongSettingsKind.m_sectionHandles.clear();
        data.sectionRecords.clear();
        data.sectionRecords.push_back(managerSource);
        data.sectionRecords.push_back(wrongSettingsKind);
        refusalPreservesDestination(
            directory / (binary ? "wrong-settings-kind-binary.dxf"
                                : "wrong-settings-kind-ascii.dxf"),
            DRW::AC1027,
            "SECTIONOBJECT group-360 rejects a SECTIONMANAGER target");
        data.sectionRecords.clear();

        data.sectionRecords.push_back(managerSource);
        data.sectionRecords.push_back(settingsSource);
        data.sectionRecords.push_back(settingsSource);
        refusalPreservesDestination(
            directory / (binary ? "duplicate-settings-binary.dxf"
                                : "duplicate-settings-ascii.dxf"),
            DRW::AC1027,
            "SECTIONOBJECT group-360 rejects duplicate SECTIONSETTINGS identities");
        data.sectionRecords.clear();
        data.sectionRecords.push_back(managerSource);
        data.sectionRecords.push_back(settingsSource);

        auto* duplicate = new DRW_SectionObject(*section);
        data.mBlock->ent.push_back(duplicate);
        refusalPreservesDestination(
            directory / (binary ? "duplicate-binary.dxf"
                                : "duplicate-ascii.dxf"),
            DRW::AC1027,
            "VIEW LiveSection rejects duplicate SECTIONOBJECT source identities");
        data.mBlock->ent.pop_back();
        delete duplicate;

        refusalPreservesDestination(
            directory / (binary ? "old-version-binary.dxf"
                                : "old-version-ascii.dxf"),
            DRW::AC1018,
            "VIEW LiveSection refuses a target version without SECTIONOBJECT output");

        const std::string originalRawName =
            data.rawSectionRecords.front().name;
        data.rawSectionRecords.front().name = "UNQUALIFIED_SECTION_RECORD";
        refusalPreservesDestination(
            directory / (binary ? "mutated-raw-binary.dxf"
                                : "mutated-raw-ascii.dxf"),
            DRW::AC1027,
            "SECTION source raw-carrier edits cannot erase the import-time unknown-field guard");
        data.rawSectionRecords.front().name = originalRawName;

        const auto outputPath = directory
            / (binary ? "closed-binary.dxf" : "closed-ascii.dxf");
        const bool exported = adapter.fileExport(
            outputPath.string(), DRW::AC1027, binary, &data, false);
        t.expect(exported, binary
                     ? "binary VIEW and nested SECTIONSETTINGS graph exports"
                     : "ASCII VIEW and nested SECTIONSETTINGS graph exports");
        std::uint32_t emittedViewReference = 0u;
        std::uint32_t emittedSectionHandle = 0u;
        std::uint32_t emittedManagerHandle = 0u;
        std::uint32_t emittedSettingsHandle = 0u;
        std::uint32_t emittedSectionSettingsReference = 0u;
        if (exported) {
            std::ifstream output(outputPath, std::ios::binary);
            if (binary)
                output.seekg(22);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&output))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&output));
            std::string recordName;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    continue;
                }
                if (recordName == "VIEW" && code == 334)
                    emittedViewReference = reader->getHandleString();
                else if (recordName == "SECTIONOBJECT" && code == 5)
                    emittedSectionHandle = reader->getHandleString();
                else if (recordName == "SECTIONOBJECT" && code == 360)
                    emittedSectionSettingsReference =
                        reader->getHandleString();
                else if (recordName == "SECTIONMANAGER" && code == 5)
                    emittedManagerHandle = reader->getHandleString();
                else if (recordName == "SECTIONSETTINGS" && code == 5)
                    emittedSettingsHandle = reader->getHandleString();
            }
        }

        dx_data readback;
        dx_iface verifier;
        const bool read = exported && verifier.fileImport(
            outputPath.string(), &readback, false);
        t.expect(read, binary
                     ? "binary SECTION output imports for fresh readback"
                     : "ASCII SECTION output imports for fresh readback");
        const auto readView = std::find_if(
            readback.views.begin(), readback.views.end(),
            [](const DRW_View& view) {
                return view.name == "LIVE_SECTION_VIEW";
            });
        const DRW_SectionObject* readSection = nullptr;
        if (readback.mBlock != nullptr) {
            for (const DRW_Entity* entity : readback.mBlock->ent) {
                const auto* candidate =
                    dynamic_cast<const DRW_SectionObject*>(entity);
                if (candidate != nullptr
                    && candidate->m_name == "LIVE_SECTION_TARGET")
                    readSection = candidate;
            }
        }
        const DRW_Section* readSettings = nullptr;
        const DRW_Section* readManager = nullptr;
        for (const DRW_Section& candidate : readback.sectionRecords) {
            if (candidate.m_kind == DRW_Section::Settings
                && candidate.handle == emittedSettingsHandle)
                readSettings = &candidate;
            else if (candidate.m_kind == DRW_Section::Manager
                     && candidate.handle == emittedManagerHandle)
                readManager = &candidate;
        }
        t.expect(read && readView != readback.views.end()
                     && readSection != nullptr
                     && readSettings != nullptr
                     && readManager != nullptr
                     && emittedViewReference != 0u
                     && emittedViewReference == emittedSectionHandle
                     && emittedSettingsHandle != 0u
                     && emittedSettingsHandle
                         == emittedSectionSettingsReference
                     && emittedManagerHandle == readManager->handle
                     && readManager->m_sectionHandles
                         == std::vector<std::uint32_t>{readSection->handle}
                     && readView->m_liveSectionHandle
                         == readSection->handle
                     && readSection->m_sectionSettingsHandle
                         == readSettings->handle
                     && readView->m_liveSectionHandle
                         == emittedViewReference,
                 binary
                     ? "binary VIEW→SECTIONOBJECT→SECTIONSETTINGS graph remaps and survives fresh readback"
                     : "ASCII VIEW→SECTIONOBJECT→SECTIONSETTINGS graph remaps and survives fresh readback");
        t.expect(readSection != nullptr && readSettings != nullptr
                     && readSettings->m_types.size() == 1u
                     && readSettings->m_types.front().m_sourceHandles
                         == std::vector<std::uint32_t>{readSection->handle}
                     && readSettings->m_types.front().m_geometry.size() == 1u
                     && readSettings->m_types.front().m_geometry.front()
                             .m_numGeometries == 1
                     && readSettings->m_types.front().m_geometry.front()
                             .m_hexIndex == 2
                     && readSettings->m_types.front().m_geometry.front()
                             .m_flags == 3
                     && readSettings->m_types.front().m_geometry.front()
                             .m_color == 2
                     && readSettings->m_types.front().m_geometry.front()
                             .m_layer == "0"
                     && readSettings->m_types.front().m_geometry.front()
                             .m_lineType == "CONTINUOUS"
                     && readSettings->m_types.front().m_geometry.front()
                             .m_plotStyle == "Normal"
                     && readSettings->m_types.front().m_geometry.front()
                             .m_lineWeight == 25
                     && readSettings->m_types.front().m_geometry.front()
                             .m_hatchPattern == "SOLID",
                 binary
                     ? "binary SECTIONSETTINGS nested geometry fields survive readback"
                     : "ASCII SECTIONSETTINGS nested geometry fields survive readback");
    }
}

void testXRecordObjectsAllocationRetry(TestContext& t) {
    class XRecordAllocationWriter final : public dx_iface {
    public:
        void writeObjects() override {
            objectsCallbackReached = true;
            if (!armAllocationFailure) {
                dx_iface::writeObjects();
                return;
            }
            materialAllocationCountdown = allocationOffset;
            dx_iface::writeObjects();
            remainingAllocationCountdown = materialAllocationCountdown;
            materialAllocationCountdown = -1;
        }

        bool armAllocationFailure{false};
        bool objectsCallbackReached{false};
        long allocationOffset{0L};
        long remainingAllocationCountdown{-1L};
    };

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-xrecord-objects-allocation-"
           + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false,
                 "temporary XRECORD OBJECTS allocation directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    const auto outputPath = directory / "xrecord-objects.dxf";
    const std::string outputFilename = outputPath.string();
    const auto outputBytes = [&outputPath]() {
        std::ifstream input(outputPath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto sourceWithRecord = []() {
        dx_data source;
        source.hasNamedObjectDictionary = true;
        source.namedObjectDictionary.handle = 0xB0u;
        source.namedObjectDictionary.hardOwner = 1;
        source.namedObjectDictionary.m_entries.push_back(
            {"NOD_XRECORD", 0x5u,
             DRW_Dictionary::Entry::DxfHandleCode::HardOwner});
        DRW_XRecord record;
        record.handle = 0x5u;
        record.parentHandle = 0xB0u;
        record.m_dataEntries.emplace_back(1, UTF8STRING("allocation-payload"));
        source.xRecords.push_back(std::move(record));
        return source;
    };
    const auto readbackMatches = [&outputFilename]() {
        dx_data decoded;
        dx_iface reader;
        if (!reader.fileImport(outputFilename, &decoded, false)
            || !decoded.hasNamedObjectDictionary
            || decoded.namedObjectDictionary.handle == 0u
            || decoded.namedObjectDictionary.handle == DRW::NoHandle)
            return false;
        const auto entry = std::find_if(
            decoded.namedObjectDictionary.m_entries.begin(),
            decoded.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& value) {
                return value.m_name == "NOD_XRECORD";
            });
        if (entry == decoded.namedObjectDictionary.m_entries.end()
            || entry->m_handle == 0u || entry->m_handle == DRW::NoHandle
            || entry->m_dxfHandleCode
                != DRW_Dictionary::Entry::DxfHandleCode::HardOwner
            || std::count_if(
                   decoded.namedObjectDictionary.m_entries.begin(),
                   decoded.namedObjectDictionary.m_entries.end(),
                   [](const DRW_Dictionary::Entry& value) {
                       return value.m_name == "NOD_XRECORD";
                   }) != 1)
            return false;
        if (std::count_if(
                decoded.xRecords.begin(), decoded.xRecords.end(),
                [&entry](const DRW_XRecord& value) {
                    return value.handle == entry->m_handle;
                }) != 1)
            return false;
        const auto record = std::find_if(
            decoded.xRecords.begin(), decoded.xRecords.end(),
            [&entry](const DRW_XRecord& value) {
                return value.handle == entry->m_handle;
            });
        return record != decoded.xRecords.end()
            && record->parentHandle == decoded.namedObjectDictionary.handle
            && record->m_dataEntries.size() == 1u
            && record->m_dataEntries.front().code() == 1
            && record->m_dataEntries.front().content.s != nullptr
            && *record->m_dataEntries.front().content.s
                == "allocation-payload";
    };
    const auto sourceUnchanged = [](const dx_data& source) {
        return source.hasNamedObjectDictionary
            && source.namedObjectDictionary.handle == 0xB0u
            && source.namedObjectDictionary.hardOwner == 1
            && source.namedObjectDictionary.m_entries.size() == 1u
            && source.namedObjectDictionary.m_entries.front().m_name
                == "NOD_XRECORD"
            && source.namedObjectDictionary.m_entries.front().m_handle == 0x5u
            && source.namedObjectDictionary.m_entries.front().m_dxfHandleCode
                == DRW_Dictionary::Entry::DxfHandleCode::HardOwner
            && source.xRecords.size() == 1u
            && source.xRecords.front().handle == 0x5u
            && source.xRecords.front().parentHandle == 0xB0u
            && source.xRecords.front().m_dataEntries.size() == 1u
            && source.xRecords.front().m_dataEntries.front().content.s != nullptr
            && *source.xRecords.front().m_dataEntries.front().content.s
                == "allocation-payload";
    };

    for (const bool binary : {false, true}) {
        constexpr long allocationProbe = 1000000L;
        XRecordAllocationWriter measureAdapter;
        dx_data measureData = sourceWithRecord();
        measureAdapter.armAllocationFailure = true;
        measureAdapter.allocationOffset = allocationProbe;
        const bool measuredWrite = measureAdapter.fileExport(
            outputFilename, DRW::AC1027, binary, &measureData, false, true);
        const long objectAllocations = allocationProbe
            - measureAdapter.remainingAllocationCountdown;
        const bool calibrated = measuredWrite
            && measureAdapter.objectsCallbackReached
            && measureAdapter.remainingAllocationCountdown > 0L
            && measureAdapter.remainingAllocationCountdown < allocationProbe
            && objectAllocations > 0L
            && readbackMatches();
        if (!calibrated) {
            std::cerr << "XRECORD OBJECTS allocation calibration binary="
                      << binary << " written=" << measuredWrite
                      << " callback=" << measureAdapter.objectsCallbackReached
                      << " remaining="
                      << measureAdapter.remainingAllocationCountdown
                      << " allocations=" << objectAllocations << '\n';
        }

        bool everyOffsetRolledBack = calibrated;
        bool everyOffsetRetried = calibrated;
        long injectedFailures = 0L;
        long firstRollbackFailure = -1L;
        long firstRetryFailure = -1L;
        for (long offset = 0L; calibrated && offset < objectAllocations;
             ++offset) {
            const std::string sentinel =
                "XRECORD OBJECTS allocation sentinel\n";
            {
                std::ofstream seed(outputPath,
                                   std::ios::binary | std::ios::trunc);
                seed << sentinel;
            }

            XRecordAllocationWriter adapter;
            dx_data source = sourceWithRecord();
            adapter.armAllocationFailure = true;
            adapter.allocationOffset = offset;
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool failed = !adapter.fileExport(
                outputFilename, DRW::AC1027, binary, &source, false, true);
            materialAllocationCountdown = -1;
            const bool rolledBack = failed
                && adapter.objectsCallbackReached
                && materialFailedAllocations == failuresBefore + 1u
                && outputBytes() == sentinel
                && sourceUnchanged(source);
            everyOffsetRolledBack = everyOffsetRolledBack && rolledBack;
            if (rolledBack)
                ++injectedFailures;
            else if (firstRollbackFailure < 0L)
                firstRollbackFailure = offset;

            adapter.armAllocationFailure = false;
            adapter.objectsCallbackReached = false;
            const bool retried = rolledBack && adapter.fileExport(
                outputFilename, DRW::AC1027, binary, &source, false, true);
            const bool retryReadback = retried
                && adapter.objectsCallbackReached
                && sourceUnchanged(source)
                && readbackMatches();
            everyOffsetRetried = everyOffsetRetried && retryReadback;
            if (rolledBack && !retryReadback && firstRetryFailure < 0L)
                firstRetryFailure = offset;
        }

        if (!everyOffsetRolledBack || !everyOffsetRetried) {
            std::cerr << "XRECORD OBJECTS allocation summary binary="
                      << binary << " calibrated=" << calibrated
                      << " allocations=" << objectAllocations
                      << " injectedFailures=" << injectedFailures
                      << " firstRollbackFailure=" << firstRollbackFailure
                      << " firstRetryFailure=" << firstRetryFailure << '\n';
        }
        t.expect(calibrated && everyOffsetRolledBack
                     && injectedFailures == objectAllocations,
                 binary
                     ? "binary XRECORD OBJECTS sweep rolls back every measured allocation"
                     : "ASCII XRECORD OBJECTS sweep rolls back every measured allocation");
        t.expect(everyOffsetRetried,
                 binary
                     ? "binary XRECORD OBJECTS sweep retries on the same adapter and reads back its graph"
                     : "ASCII XRECORD OBJECTS sweep retries on the same adapter and reads back its graph");
        std::cout << "XRECORD OBJECTS allocation profile binary=" << binary
                  << " measured=" << objectAllocations
                  << " rolledBack=" << injectedFailures
                  << " retry=" << everyOffsetRetried << '\n';
    }
}

void testSectionObjectsAllocationRetry(TestContext& t) {
    class SectionAllocationWriter final : public dx_iface {
    public:
        void writeObjects() override {
            objectsCallbackReached = true;
            if (!armAllocationFailure) {
                dx_iface::writeObjects();
                return;
            }
            materialAllocationCountdown = allocationOffset;
            dx_iface::writeObjects();
            remainingAllocationCountdown = materialAllocationCountdown;
            materialAllocationCountdown = -1;
        }

        bool armAllocationFailure{false};
        bool objectsCallbackReached{false};
        long allocationOffset{0L};
        long remainingAllocationCountdown{-1L};
    };

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-section-objects-allocation-"
           + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false,
                 "temporary SECTION OBJECTS allocation directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    const DRW::Version versions[] = {
        DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032};
    const auto versionName = [](DRW::Version version) {
        switch (version) {
        case DRW::AC1021: return "AC1021";
        case DRW::AC1024: return "AC1024";
        case DRW::AC1027: return "AC1027";
        case DRW::AC1032: return "AC1032";
        default: return "UNKNOWN";
        }
    };
    const auto sourceFor = [&](bool binary, DRW::Version version) {
        return directory / (std::string(binary ? "source-binary-" : "source-ascii-")
            + versionName(version) + ".dxf");
    };
    const auto outputPath = directory / "section-objects.dxf";
    const std::string outputFilename = outputPath.string();
    const auto outputBytes = [&outputPath]() {
        std::ifstream input(outputPath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const auto importSource = [&](bool binary, DRW::Version version,
                                  SectionAllocationWriter& adapter,
                                  dx_data& data) {
        const auto source = sourceFor(binary, version);
        if (!writeViewReferenceControl(source, binary, 334,
                                       "LIVE_SECTION_VIEW", true,
                                       versionName(version))
            || !adapter.fileImport(source.string(), &data, false)
            || data.sourceVersion != version
            || data.mBlock == nullptr)
            return false;
        auto* section = new DRW_SectionObject();
        section->handle = 0x777u;
        section->m_name = "LIVE_SECTION_TARGET";
        section->m_sectionSettingsHandle = 0x788u;
        data.mBlock->ent.push_back(section);
        return true;
    };
    const auto graphReadbackMatches = [&](DRW::Version version) {
        dx_data decoded;
        dx_iface reader;
        if (!reader.fileImport(outputFilename, &decoded, false)
            || decoded.sourceVersion != version
            || decoded.mBlock == nullptr)
            return false;
        const DRW_SectionObject* section = nullptr;
        for (const DRW_Entity* entity : decoded.mBlock->ent) {
            const auto* candidate =
                dynamic_cast<const DRW_SectionObject*>(entity);
            if (candidate != nullptr
                && candidate->m_name == "LIVE_SECTION_TARGET")
                section = candidate;
        }
        const auto manager = std::find_if(
            decoded.sectionRecords.begin(), decoded.sectionRecords.end(),
            [](const DRW_Section& value) {
                return value.m_kind == DRW_Section::Manager;
            });
        const auto settings = std::find_if(
            decoded.sectionRecords.begin(), decoded.sectionRecords.end(),
            [](const DRW_Section& value) {
                return value.m_kind == DRW_Section::Settings;
            });
        const auto view = std::find_if(
            decoded.views.begin(), decoded.views.end(),
            [](const DRW_View& value) {
                return value.name == "LIVE_SECTION_VIEW";
            });
        return section != nullptr
            && manager != decoded.sectionRecords.end()
            && settings != decoded.sectionRecords.end()
            && view != decoded.views.end()
            && section->handle != 0u
            && section->handle != DRW::NoHandle
            && manager->handle != 0u
            && settings->handle != 0u
            && settings->handle != DRW::NoHandle
            && section->m_sectionSettingsHandle == settings->handle
            && manager->m_sectionHandles
                == std::vector<std::uint32_t>{section->handle}
            && settings->m_types.size() == 1u
            && settings->m_types.front().m_sourceHandles
                == std::vector<std::uint32_t>{section->handle}
            && settings->m_types.front().m_geometry.size() == 1u
            && settings->m_types.front().m_geometry.front().m_layer == "0"
            && settings->m_types.front().m_geometry.front().m_hatchPattern
                == "SOLID"
            && view->m_liveSectionHandle == section->handle;
    };

    for (const bool binary : {false, true}) {
      for (const DRW::Version version : versions) {
        constexpr long allocationProbe = 1000000L;
        SectionAllocationWriter measureAdapter;
        dx_data measureData;
        measureAdapter.armAllocationFailure = true;
        measureAdapter.allocationOffset = allocationProbe;
        const bool imported = importSource(binary, version, measureAdapter, measureData);
        const bool measuredWrite = imported && measureAdapter.fileExport(
            outputFilename, version, binary, &measureData, false);
        const long objectAllocations = allocationProbe
            - measureAdapter.remainingAllocationCountdown;
        const bool calibrated = measuredWrite
            && measureAdapter.objectsCallbackReached
            && measureAdapter.remainingAllocationCountdown > 0L
            && measureAdapter.remainingAllocationCountdown < allocationProbe
            && objectAllocations > 0L;
        if (!calibrated) {
            std::cerr << "SECTION OBJECTS allocation calibration version="
                      << versionName(version) << " binary=" << binary << " imported=" << imported
                      << " written=" << measuredWrite
                      << " callback="
                      << measureAdapter.objectsCallbackReached
                      << " remaining="
                      << measureAdapter.remainingAllocationCountdown
                      << " allocations=" << objectAllocations << '\n';
        }
        bool everyOffsetRolledBack = calibrated;
        bool everyOffsetRetried = calibrated;
        long injectedFailures = 0L;
        long firstRollbackFailure = -1L;
        long firstRetryFailure = -1L;

        for (long offset = 0L; calibrated && offset < objectAllocations;
             ++offset) {
            const std::string sentinel =
                "SECTION OBJECTS allocation sentinel\n";
            {
                std::ofstream seed(outputPath,
                                   std::ios::binary | std::ios::trunc);
                seed << sentinel;
            }

            SectionAllocationWriter adapter;
            dx_data data;
            const bool sourceImported = importSource(binary, version, adapter, data);
            adapter.armAllocationFailure = true;
            adapter.allocationOffset = offset;
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool failed = sourceImported && !adapter.fileExport(
                outputFilename, version, binary, &data, false);
            materialAllocationCountdown = -1;
            const bool rolledBack = failed
                && adapter.objectsCallbackReached
                && materialFailedAllocations == failuresBefore + 1u
                && outputBytes() == sentinel;
            if (!rolledBack) {
                std::cerr << "SECTION OBJECTS allocation rollback version="
                          << versionName(version) << " binary=" << binary << " offset=" << offset
                          << " imported=" << sourceImported
                          << " failed=" << failed
                          << " callback=" << adapter.objectsCallbackReached
                          << " failures="
                          << (materialFailedAllocations - failuresBefore)
                          << " preserved=" << (outputBytes() == sentinel)
                          << " bytes=" << outputBytes().size()
                          << '\n';
            }
            everyOffsetRolledBack = everyOffsetRolledBack && rolledBack;
            if (rolledBack)
                ++injectedFailures;
            else if (firstRollbackFailure < 0L)
                firstRollbackFailure = offset;

            adapter.armAllocationFailure = false;
            adapter.objectsCallbackReached = false;
            const bool retried = rolledBack && adapter.fileExport(
                outputFilename, version, binary, &data, false);
            const bool retryReadback = retried
                && adapter.objectsCallbackReached
                && graphReadbackMatches(version);
            everyOffsetRetried = everyOffsetRetried && retryReadback;
            if (rolledBack && !retryReadback && firstRetryFailure < 0L)
                firstRetryFailure = offset;
            if (rolledBack && !everyOffsetRetried && offset < 4L)
                std::cerr << "SECTION OBJECTS allocation retry version="
                          << versionName(version) << " binary=" << binary << " offset=" << offset
                          << " retried=" << retried
                          << " callback=" << adapter.objectsCallbackReached
                          << " graph=" << graphReadbackMatches(version) << '\n';
        }

        if (!everyOffsetRolledBack || !everyOffsetRetried) {
            std::cerr << "SECTION OBJECTS allocation summary version="
                      << versionName(version) << " binary=" << binary << " calibrated=" << calibrated
                      << " allocations=" << objectAllocations
                      << " injectedFailures=" << injectedFailures
                      << " firstRollbackFailure=" << firstRollbackFailure
                      << " firstRetryFailure=" << firstRetryFailure << '\n';
        }

        t.expect(calibrated && everyOffsetRolledBack
                     && injectedFailures == objectAllocations,
                 binary
                     ? "binary SECTION OBJECTS sweep rolls back every measured allocation"
                     : "ASCII SECTION OBJECTS sweep rolls back every measured allocation");
        t.expect(everyOffsetRetried,
                 binary
                     ? "binary SECTION OBJECTS sweep retries on the same adapter and reads the closed graph"
                     : "ASCII SECTION OBJECTS sweep retries on the same adapter and reads the closed graph");
        std::cout << "SECTION OBJECTS " << versionName(version) << ' '
                  << (binary ? "Binary" : "ASCII")
                  << ": allocation offsets=" << objectAllocations
                  << ", rollback/retry/readback="
                  << (calibrated && everyOffsetRolledBack && everyOffsetRetried
                          && injectedFailures == objectAllocations
                      ? "PASS" : "FAIL")
                  << '\n';
      }
    }
}

class PointCloudObjectsAllocationWriter final : public dx_iface {
    public:
        void writeObjects() override {
            objectsCallbackReached = true;
            if (!armAllocationFailure) {
                dx_iface::writeObjects();
                return;
            }
            materialAllocationCountdown = allocationOffset;
            dx_iface::writeObjects();
            remainingAllocationCountdown = materialAllocationCountdown;
            materialAllocationCountdown = -1;
        }

        bool armAllocationFailure{false};
        bool objectsCallbackReached{false};
        long allocationOffset{0L};
        long remainingAllocationCountdown{-1L};
};

bool installPointCloudObjectsGraph(
        PointCloudObjectsAllocationWriter& adapter, dx_data& data) {
    using Edge = DRW_Dictionary::Entry::DxfHandleCode;
    constexpr std::uint32_t nodHandle = 0xCu;
    constexpr std::uint32_t dictionaryHandle = 0xA600u;
    constexpr std::uint32_t definitionHandle = 0xA601u;
    constexpr std::uint32_t cloudHandle = 0xA602u;
    constexpr std::uint32_t reactorHandle = 0xA603u;
    data.sourceFormat = dx_source_format::Unknown;
    data.sourceVersion = DRW::AC1032;
    data.hasNamedObjectDictionary = true;
    data.namedObjectDictionary.handle = nodHandle;
    data.namedObjectDictionary.hardOwner = 1;
    data.namedObjectDictionary.m_entries.push_back(
        {"ACAD_POINTCLOUD_EX_DICT", dictionaryHandle, Edge::SoftOwner});
    DRW_Dictionary definitionDictionary;
    definitionDictionary.handle = dictionaryHandle;
    definitionDictionary.parentHandle = nodHandle;
    definitionDictionary.hardOwner = 1;
    definitionDictionary.m_entries.push_back(
        {"LOCAL_POINTCLOUD_DEF", definitionHandle, Edge::HardOwner});
    data.dictionaries.push_back(std::move(definitionDictionary));

    adapter.cData = &data;
    adapter.currentBlock = data.mBlock;
    DRW_PointCloudDef definition;
    definition.m_kind = DRW_PointCloudDef::DefinitionEx;
    definition.handle = definitionHandle;
    definition.parentHandle = dictionaryHandle;
    definition.m_classVersion = 7;
    definition.m_sourceFilename = "local-point-cloud.rcs";
    definition.m_pointCount = 17u;
    definition.m_extentsMin = DRW_Coord{-1.0, -2.0, -3.0};
    definition.m_extentsMax = DRW_Coord{4.0, 5.0, 6.0};
    definition.reactorHandles.push_back(reactorHandle);
    definition.setDwgCommonObjectState(1, 0u, false);
    adapter.addPointCloudDef(definition);

    DRW_PointCloudDef reactor;
    reactor.m_kind = DRW_PointCloudDef::ReactorEx;
    reactor.handle = reactorHandle;
    reactor.parentHandle = cloudHandle;
    reactor.m_classVersion = 7;
    adapter.addPointCloudDef(reactor);

    DRW_PointCloudEx cloud;
    cloud.handle = cloudHandle;
    cloud.classVersion = 3u;
    cloud.definitionHandle = definitionHandle;
    cloud.reactorHandle = reactorHandle;
    cloud.name = "LOCAL_POINTCLOUDEX";
    adapter.addPointCloudEx(&cloud);
    return !data.pointCloudObjectCaptureFailed
        && !data.typedEntityCaptureFailed
        && data.pointCloudDefinitions.size() == 2u
        && data.mBlock != nullptr && data.mBlock->ent.size() == 1u;
}

bool pointCloudObjectsGraphReadbackMatches(
        const std::filesystem::path& outputPath) {
    dx_data decoded;
    dx_iface reader;
    if (!reader.fileImport(outputPath.string(), &decoded, false)
        || decoded.mBlock == nullptr
        || decoded.pointCloudDefinitions.size() != 2u
        || decoded.mBlock->ent.size() != 1u
        || !decoded.hasNamedObjectDictionary)
        return false;
    const DRW_PointCloudDef* definition = nullptr;
    const DRW_PointCloudDef* reactor = nullptr;
    for (const DRW_PointCloudDef& object : decoded.pointCloudDefinitions) {
        if (object.m_kind == DRW_PointCloudDef::DefinitionEx)
            definition = &object;
        else if (object.m_kind == DRW_PointCloudDef::ReactorEx)
            reactor = &object;
    }
    const auto* cloud = dynamic_cast<const DRW_PointCloudEx*>(
        decoded.mBlock->ent.front());
    const auto rootEntry = std::count_if(
        decoded.namedObjectDictionary.m_entries.begin(),
        decoded.namedObjectDictionary.m_entries.end(),
        [](const DRW_Dictionary::Entry& entry) {
            return entry.m_name == "ACAD_POINTCLOUD_EX_DICT"
                && entry.m_handle == 0xA600u;
        });
    const auto definitionEntry = std::count_if(
        decoded.dictionaries.begin(), decoded.dictionaries.end(),
        [](const DRW_Dictionary& dictionary) {
            return dictionary.handle == 0xA600u
                && dictionary.parentHandle == 0xCu
                && dictionary.m_entries.size() == 1u
                && dictionary.m_entries.front().m_name == "LOCAL_POINTCLOUD_DEF"
                && dictionary.m_entries.front().m_handle == 0xA601u;
        });
    return definition != nullptr && reactor != nullptr && cloud != nullptr
        && rootEntry == 1 && definitionEntry == 1
        && definition->handle == 0xA601u
        && definition->parentHandle == 0xA600u
        && definition->m_sourceFilename == "local-point-cloud.rcs"
        && definition->m_pointCount == 17u
        && definition->reactorHandles
            == std::vector<std::uint32_t>{reactor->handle}
        && reactor->parentHandle == cloud->handle
        && cloud->definitionHandle == definition->handle
        && cloud->reactorHandle == reactor->handle
        && cloud->name == "LOCAL_POINTCLOUDEX";
}

bool measurePointCloudObjectsAllocations(
        const std::filesystem::path& outputPath, bool binary,
        long& allocations) {
    constexpr long allocationProbe = 1000000L;
    dx_data data;
    PointCloudObjectsAllocationWriter adapter;
    const bool installed = installPointCloudObjectsGraph(adapter, data);
    adapter.armAllocationFailure = true;
    adapter.allocationOffset = allocationProbe;
    const bool written = installed && adapter.fileExport(
        outputPath.string(), DRW::AC1027, binary, &data, false, true);
    materialAllocationCountdown = -1;
    const bool measured = written && adapter.objectsCallbackReached
        && adapter.remainingAllocationCountdown > 0L
        && adapter.remainingAllocationCountdown < allocationProbe;
    allocations = measured
        ? allocationProbe - adapter.remainingAllocationCountdown : 0L;
    return measured;
}

void testPointCloudObjectsAllocationRetry(TestContext& t) {
    using Edge = DRW_Dictionary::Entry::DxfHandleCode;

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-pointcloud-objects-allocation-"
           + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary POINTCLOUD OBJECTS allocation directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    const auto outputPath = directory / "pointcloud-objects.dxf";
    const std::string outputFilename = outputPath.string();
    const auto outputBytes = [&outputPath]() {
        std::ifstream input(outputPath, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    for (const bool binary : {false, true}) {
        long allocations = 0L;
        const bool calibrated = measurePointCloudObjectsAllocations(
            outputPath, binary, allocations)
            && allocations > 0L;
        bool everyOffsetRolledBack = calibrated;
        bool everyOffsetRetried = calibrated;
        long injectedFailures = 0L;
        long firstRollbackFailure = -1L;
        long firstRetryFailure = -1L;
        for (long offset = 0L; calibrated && offset < allocations; ++offset) {
            const std::string sentinel = "POINTCLOUD OBJECTS allocation sentinel\n";
            {
                std::ofstream seed(outputPath,
                                   std::ios::binary | std::ios::trunc);
                seed << sentinel;
            }
            dx_data data;
            PointCloudObjectsAllocationWriter adapter;
            const bool installed = installPointCloudObjectsGraph(adapter, data);
            adapter.armAllocationFailure = true;
            adapter.allocationOffset = offset;
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool failed = installed && !adapter.fileExport(
                outputFilename, DRW::AC1027, binary, &data, false, true);
            materialAllocationCountdown = -1;
            const bool rolledBack = failed && adapter.objectsCallbackReached
                && materialFailedAllocations == failuresBefore + 1u
                && outputBytes() == sentinel;
            everyOffsetRolledBack = everyOffsetRolledBack && rolledBack;
            if (rolledBack)
                ++injectedFailures;
            else if (firstRollbackFailure < 0L)
                firstRollbackFailure = offset;

            adapter.armAllocationFailure = false;
            adapter.objectsCallbackReached = false;
            const bool retried = rolledBack && adapter.fileExport(
                outputFilename, DRW::AC1027, binary, &data, false, true);
            const bool readback = retried && adapter.objectsCallbackReached
                && pointCloudObjectsGraphReadbackMatches(outputPath);
            everyOffsetRetried = everyOffsetRetried && readback;
            if (rolledBack && !readback && firstRetryFailure < 0L)
                firstRetryFailure = offset;
        }
        if (!everyOffsetRolledBack || !everyOffsetRetried) {
            std::cerr << "POINTCLOUD OBJECTS allocation sweep binary="
                      << binary << " calibrated=" << calibrated
                      << " allocations=" << allocations
                      << " injectedFailures=" << injectedFailures
                      << " firstRollbackFailure=" << firstRollbackFailure
                      << " firstRetryFailure=" << firstRetryFailure << '\n';
        }
        t.expect(calibrated && everyOffsetRolledBack
                     && injectedFailures == allocations,
                 binary
                     ? "binary POINTCLOUD OBJECTS allocation sweep rolls back every measured allocation"
                     : "ASCII POINTCLOUD OBJECTS allocation sweep rolls back every measured allocation");
        t.expect(everyOffsetRetried,
                 binary
                     ? "binary POINTCLOUD OBJECTS allocation sweep retries on the same adapter and reads the closed graph"
                     : "ASCII POINTCLOUD OBJECTS allocation sweep retries on the same adapter and reads the closed graph");
    }

    const auto installClassicGraph = [](PointCloudObjectsAllocationWriter& adapter,
                                        dx_data& data) {
        data.sourceFormat = dx_source_format::Unknown;
        data.sourceVersion = DRW::AC1027;
        data.hasNamedObjectDictionary = true;
        data.namedObjectDictionary.handle = 0xCu;
        data.namedObjectDictionary.hardOwner = 1;
        data.namedObjectDictionary.m_entries.push_back(
            {"LOCAL_CLASSIC_POINTCLOUD_ROOT", 0xB600u,
             Edge::SoftOwner});
        DRW_Dictionary dictionary;
        dictionary.handle = 0xB600u;
        dictionary.parentHandle = 0xCu;
        dictionary.hardOwner = 1;
        dictionary.m_entries.push_back(
            {"LOCAL_CLASSIC_POINTCLOUD_DEF", 0xB601u, Edge::HardOwner});
        data.dictionaries.push_back(std::move(dictionary));

        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        DRW_PointCloudDef definition;
        definition.m_kind = DRW_PointCloudDef::Definition;
        definition.handle = 0xB601u;
        definition.parentHandle = 0xB600u;
        definition.m_classVersion = 2;
        definition.m_sourceFilename = "local-classic-cloud.rcs";
        definition.m_pointCount = 21u;
        definition.m_extentsMin = DRW_Coord{-2.0, -3.0, -4.0};
        definition.m_extentsMax = DRW_Coord{5.0, 6.0, 7.0};
        definition.reactorHandles.push_back(0xB603u);
        definition.setDwgCommonObjectState(1, 0u, false);
        adapter.addPointCloudDef(definition);

        DRW_PointCloudDef reactor;
        reactor.m_kind = DRW_PointCloudDef::Reactor;
        reactor.handle = 0xB603u;
        reactor.parentHandle = 0xB602u;
        reactor.m_classVersion = 2;
        adapter.addPointCloudDef(reactor);

        DRW_PointCloud cloud;
        cloud.handle = 0xB602u;
        cloud.classVersion = 2u;
        cloud.definitionHandle = 0xB601u;
        cloud.reactorHandle = 0xB603u;
        cloud.savedFilename = "local-classic-cloud.rcs";
        cloud.sourceFileCount = 1;
        cloud.sourceFiles = {"local-classic-cloud.rcs"};
        cloud.pointCount = 21u;
        adapter.addPointCloud(&cloud);
        return !data.pointCloudObjectCaptureFailed
            && !data.typedEntityCaptureFailed
            && data.pointCloudDefinitions.size() == 2u
            && data.mBlock != nullptr && data.mBlock->ent.size() == 1u;
    };
    const auto classicSourceGraphUnchanged = [](const dx_data& data) {
        if (!data.hasNamedObjectDictionary
            || data.namedObjectDictionary.handle != 0xCu
            || data.namedObjectDictionary.m_entries.size() != 1u
            || data.namedObjectDictionary.m_entries.front().m_name
                != "LOCAL_CLASSIC_POINTCLOUD_ROOT"
            || data.namedObjectDictionary.m_entries.front().m_handle != 0xB600u
            || data.dictionaries.size() != 1u
            || data.dictionaries.front().handle != 0xB600u
            || data.dictionaries.front().parentHandle != 0xCu
            || data.dictionaries.front().m_entries.size() != 1u
            || data.dictionaries.front().m_entries.front().m_name
                != "LOCAL_CLASSIC_POINTCLOUD_DEF"
            || data.dictionaries.front().m_entries.front().m_handle != 0xB601u
            || data.pointCloudDefinitions.size() != 2u
            || data.mBlock == nullptr || data.mBlock->ent.size() != 1u)
            return false;
        const DRW_PointCloudDef* definition = nullptr;
        const DRW_PointCloudDef* reactor = nullptr;
        for (const DRW_PointCloudDef& object : data.pointCloudDefinitions) {
            if (object.m_kind == DRW_PointCloudDef::Definition)
                definition = &object;
            else if (object.m_kind == DRW_PointCloudDef::Reactor)
                reactor = &object;
        }
        const auto* cloud = dynamic_cast<const DRW_PointCloud*>(
            data.mBlock->ent.front());
        return definition != nullptr && reactor != nullptr && cloud != nullptr
            && definition->handle == 0xB601u
            && definition->parentHandle == 0xB600u
            && definition->m_sourceFilename == "local-classic-cloud.rcs"
            && definition->m_pointCount == 21u
            && definition->reactorHandles == std::vector<std::uint32_t>{0xB603u}
            && reactor->handle == 0xB603u
            && reactor->parentHandle == 0xB602u
            && cloud->handle == 0xB602u
            && cloud->definitionHandle == definition->handle
            && cloud->reactorHandle == reactor->handle
            && cloud->savedFilename == "local-classic-cloud.rcs"
            && cloud->pointCount == 21u;
    };
    const auto classicGraphReadbackMatches = [&]() {
        dx_data decoded;
        dx_iface reader;
        const bool imported = reader.fileImport(outputFilename, &decoded, false);
        if (!imported || decoded.mBlock == nullptr || decoded.mBlock->ent.size() != 1u
            || decoded.pointCloudDefinitions.size() != 2u
            || !decoded.hasNamedObjectDictionary) {
            std::cerr << "classic pointcloud readback precondition: imported="
                      << imported << " block=" << (decoded.mBlock != nullptr)
                      << " entities=" << (decoded.mBlock ? decoded.mBlock->ent.size() : 0u)
                      << " definitions=" << decoded.pointCloudDefinitions.size()
                      << " NOD=" << decoded.hasNamedObjectDictionary << '\n';
            return false;
        }
        const DRW_PointCloudDef* definition = nullptr;
        const DRW_PointCloudDef* reactor = nullptr;
        for (const DRW_PointCloudDef& object : decoded.pointCloudDefinitions) {
            if (object.m_kind == DRW_PointCloudDef::Definition)
                definition = &object;
            else if (object.m_kind == DRW_PointCloudDef::Reactor)
                reactor = &object;
        }
        const auto* cloud = dynamic_cast<const DRW_PointCloud*>(
            decoded.mBlock->ent.front());
        const std::size_t rootLinks = static_cast<std::size_t>(std::count_if(
            decoded.namedObjectDictionary.m_entries.begin(),
            decoded.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "LOCAL_CLASSIC_POINTCLOUD_ROOT"
                    && entry.m_handle == 0xB600u;
            }));
        const std::size_t dictionaryLinks = static_cast<std::size_t>(
            std::count_if(decoded.dictionaries.begin(), decoded.dictionaries.end(),
                [](const DRW_Dictionary& value) {
                    return value.handle == 0xB600u
                        && value.parentHandle == 0xCu
                        && value.m_entries.size() == 1u
                        && value.m_entries.front().m_name
                            == "LOCAL_CLASSIC_POINTCLOUD_DEF"
                        && value.m_entries.front().m_handle == 0xB601u;
                }));
        const bool matches = definition != nullptr && reactor != nullptr && cloud != nullptr
            && rootLinks == 1u && dictionaryLinks == 1u
            && definition->handle == 0xB601u
            && definition->parentHandle == 0xB600u
            && definition->m_sourceFilename == "local-classic-cloud.rcs"
            && definition->m_pointCount == 21u
            && definition->reactorHandles == std::vector<std::uint32_t>{0xB603u}
            && reactor->handle == 0xB603u
            && reactor->parentHandle == cloud->handle
            && cloud->handle != 0u
            && cloud->definitionHandle == definition->handle
            && cloud->reactorHandle == reactor->handle
            && cloud->pointCount == 21u;
        return matches;
    };
    for (const bool binary : {false, true}) {
        long allocations = 0L;
        constexpr long allocationProbe = 1000000L;
        {
            dx_data data;
            PointCloudObjectsAllocationWriter adapter;
            const bool installed = installClassicGraph(adapter, data);
            adapter.armAllocationFailure = true;
            adapter.allocationOffset = allocationProbe;
            const bool written = installed && adapter.fileExport(
                outputFilename, DRW::AC1027, binary, &data, false, true);
            materialAllocationCountdown = -1;
            if (written && adapter.objectsCallbackReached
                && adapter.remainingAllocationCountdown > 0L
                && adapter.remainingAllocationCountdown < allocationProbe)
                allocations = allocationProbe - adapter.remainingAllocationCountdown;
        }

        bool everyOffsetRolledBack = allocations > 0L;
        bool everyOffsetRetried = allocations > 0L;
        long injectedFailures = 0L;
        for (long offset = 0L; offset < allocations; ++offset) {
            const std::string sentinel = "CLASSIC POINTCLOUD allocation sentinel\n";
            {
                std::ofstream seed(outputPath,
                                   std::ios::binary | std::ios::trunc);
                seed << sentinel;
            }
            dx_data data;
            PointCloudObjectsAllocationWriter adapter;
            const bool installed = installClassicGraph(adapter, data);
            adapter.armAllocationFailure = true;
            adapter.allocationOffset = offset;
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool failed = installed && !adapter.fileExport(
                outputFilename, DRW::AC1027, binary, &data, false, true);
            materialAllocationCountdown = -1;
            const bool rolledBack = failed && adapter.objectsCallbackReached
                && materialFailedAllocations == failuresBefore + 1u
                && outputBytes() == sentinel
                && classicSourceGraphUnchanged(data);
            everyOffsetRolledBack = everyOffsetRolledBack && rolledBack;
            if (rolledBack)
                ++injectedFailures;
            adapter.armAllocationFailure = false;
            adapter.objectsCallbackReached = false;
            const bool retried = rolledBack && adapter.fileExport(
                outputFilename, DRW::AC1027, binary, &data, false, true);
            const bool readback = retried && adapter.objectsCallbackReached
                && classicGraphReadbackMatches();
            everyOffsetRetried = everyOffsetRetried && readback;
        }
        t.expect(everyOffsetRolledBack && injectedFailures == allocations,
                 binary
                     ? "binary classic POINTCLOUD OBJECTS allocation sweep rolls back every measured allocation"
                     : "ASCII classic POINTCLOUD OBJECTS allocation sweep rolls back every measured allocation");
        t.expect(everyOffsetRetried,
                 binary
                     ? "binary classic POINTCLOUD OBJECTS allocation sweep retries on the same adapter and reads the closed graph"
                     : "ASCII classic POINTCLOUD OBJECTS allocation sweep retries on the same adapter and reads the closed graph");
    }
}

bool viewRecordHasCode(const std::filesystem::path& path, bool binary,
                      const std::string& viewName, int targetCode) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    if (binary)
        input.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    bool inView = false;
    bool matchingView = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            inView = reader->getString() == "VIEW";
            matchingView = false;
            continue;
        }
        if (!inView)
            continue;
        if (code == 2) {
            matchingView = reader->getString() == viewName;
            continue;
        }
        if (matchingView && code == targetCode)
            return true;
    }
    return false;
}

void testViewBackgroundAndSunFailClosed(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-view-object-refs-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary VIEW background/SUN directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    struct ReferenceCase {
        int code;
        const char* viewName;
        const char* label;
    };
    const ReferenceCase cases[] = {
        {332, "BACKGROUND_VIEW", "Background"},
        {361, "SUN_VIEW", "SUN"}
    };
    const auto referenceValue = [](DRW_View& view, int code) -> std::uint32_t& {
        return code == 332 ? view.m_backgroundHandle : view.m_sunHandle;
    };

    class DirectViewWriter final : public dx_iface {
    public:
        explicit DirectViewWriter(int referenceCode)
            : referenceCode(referenceCode) {}
        void writeViews() override {
            DRW_View view;
            view.name = "DIRECT_OBJECT_REFERENCE_VIEW";
            if (referenceCode == 332)
                view.m_backgroundHandle = 0x777u;
            else
                view.m_sunHandle = 0x777u;
            lowLevelWrite = dxfW->writeView(&view);
        }
        int referenceCode;
        bool lowLevelWrite {true};
    };

    for (const bool binary : {false, true}) {
        for (const ReferenceCase& item : cases) {
            const auto input = directory
                / (std::string(item.viewName)
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            t.expect(writeViewReferenceControl(
                         input, binary, item.code, item.viewName),
                     (std::string("generated VIEW ") + item.label
                         + " control is complete").c_str());
            dx_data data;
            dx_iface adapter;
            const bool imported = adapter.fileImport(input.string(), &data, false);
            const auto sourceView = std::find_if(data.views.begin(), data.views.end(),
                [&item](const DRW_View& view) {
                    return view.name == item.viewName;
                });
            t.expect(imported && sourceView != data.views.end()
                         && referenceValue(*sourceView, item.code) == 0x777u,
                     (std::string(binary ? "binary " : "ASCII ")
                         + "parser retains VIEW " + item.label + " reference").c_str());
            if (!imported || sourceView == data.views.end())
                continue;

            const auto rejectedPath = directory
                / (std::string(item.viewName)
                   + (binary ? "-refused-binary.dxf" : "-refused-ascii.dxf"));
            const std::string sentinel = "VIEW object-reference sentinel";
            {
                std::ofstream output(rejectedPath,
                    std::ios::binary | std::ios::trunc);
                output << sentinel;
            }
            const bool rejected = !adapter.fileExport(
                rejectedPath.string(), DRW::AC1027, binary, &data, false);
            std::ifstream rejectedOutput(rejectedPath, std::ios::binary);
            const std::string rejectedBytes(
                (std::istreambuf_iterator<char>(rejectedOutput)), {});
            t.expect(rejected && rejectedBytes == sentinel,
                     (std::string(binary ? "binary " : "ASCII ")
                         + "adapter refuses unqualified VIEW " + item.label
                         + " graph atomically").c_str());

            referenceValue(*sourceView, item.code) = 0;
            const auto correctedPath = directory
                / (std::string(item.viewName)
                   + (binary ? "-corrected-binary.dxf"
                             : "-corrected-ascii.dxf"));
            const bool corrected = adapter.fileExport(
                correctedPath.string(), DRW::AC1027, binary, &data, false);
            dx_data verifiedData;
            dx_iface verifier;
            const bool verified = corrected && verifier.fileImport(
                correctedPath.string(), &verifiedData, false);
            const auto verifiedView = std::find_if(
                verifiedData.views.begin(), verifiedData.views.end(),
                [&item](const DRW_View& view) {
                    return view.name == item.viewName;
                });
            t.expect(verified && verifiedView != verifiedData.views.end()
                         && referenceValue(*verifiedView, item.code) == 0
                         && !viewRecordHasCode(correctedPath, binary,
                                               item.viewName, item.code),
                     (std::string(binary ? "binary " : "ASCII ")
                         + "same-adapter retry removes unsupported VIEW "
                         + item.label + " edge").c_str());

            const auto directPath = directory
                / (std::string(item.viewName)
                   + (binary ? "-direct-binary.dxf" : "-direct-ascii.dxf"));
            {
                std::ofstream output(directPath,
                    std::ios::binary | std::ios::trunc);
                output << sentinel;
            }
            dx_data emptyData;
            DirectViewWriter directWriter(item.code);
            const bool directExport = directWriter.fileExport(
                directPath.string(), DRW::AC1027, binary, &emptyData, false);
            std::ifstream directOutput(directPath, std::ios::binary);
            const std::string directBytes(
                (std::istreambuf_iterator<char>(directOutput)), {});
            t.expect(!directExport && !directWriter.lowLevelWrite
                         && directBytes == sentinel,
                     (std::string(binary ? "binary " : "ASCII ")
                         + "direct VIEW writer refuses unqualified "
                         + item.label + " edge atomically").c_str());
        }
    }
}

void testVisualStyleTypeScope(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-style-type-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    if (!std::filesystem::create_directory(directory)) {
        t.expect(false, "style-type test owns a fresh scratch directory");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove_all(path, error); }
    } cleanup{directory};
    const auto basic = [] {
        return std::vector<DRW_Variant>{
            {100, UTF8STRING("AcDbVisualStyle")}, {2, UTF8STRING("ScopedStyle")},
            {70, 8}, {177, 3}, {291, 0}};
    };
    struct Case {
        const char* name;
        const char* version;
        std::vector<DRW_Variant> body;
    };
    std::vector<Case> cases;
    auto two = basic();
    two.insert(two.end(), {{70, 2}, {62, 7}, {420, 0}, {176, -1},
                           {90, 123456}, {176, 2}});
    cases.push_back({"two", "AC1032", two});
    auto flag = two;
    flag[4] = DRW_Variant(291, 1);
    cases.push_back({"internal-flag", "AC1032", flag});
    auto many = basic();
    many.emplace_back(70, 58);
    for (int i = 0; i < 58; ++i) {
        many.emplace_back(90, i);
        many.emplace_back(176, i % 4);
    }
    cases.push_back({"count58", "AC1032", many});
    auto wrong = two;
    wrong[5] = DRW_Variant(70, 3);
    cases.push_back({"wrong-count", "AC1032", wrong});
    auto missing = two;
    missing.pop_back();
    cases.push_back({"missing-companion", "AC1032", missing});
    auto legacy = basic();
    legacy.insert(legacy.end(), {{90, 123456}, {176, 1}});
    cases.push_back({"older-profile", "AC1024", legacy});
    cases.push_back({"markerless", "AC1024", {{4, UTF8STRING("ScopedStyle")}, {70, 8}}});
    auto subclass = two;
    subclass.insert(subclass.begin(), {{100, UTF8STRING("AcDbObject")},
        {70, 99}, {2, UTF8STRING("ForeignDescription")}, {291, 1}});
    subclass.insert(subclass.end(), {{100, UTF8STRING("ForeignSubclass")},
        {70, 101}, {2, UTF8STRING("ForeignTail")},
        {100, UTF8STRING("AcDbVisualStyle")}, {70, 59},
        {4, UTF8STRING("RepeatedSubclassTail")}});
    cases.push_back({"subclass-scopes", "AC1032", subclass});

    const auto findStyle = [](const auto& styles, const char* desc) {
        return std::find_if(styles.begin(), styles.end(), [desc](const auto& value) {
            return value.desc == desc;
        });
    };
    const auto bodyMatches = [](const DRW_RawDxfObject& left, const DRW_RawDxfObject& right) {
        if (left.groups.size() != right.groups.size()
            || left.rawValues.size() != left.groups.size()
            || right.rawValues.size() != right.groups.size()) return false;
        for (std::size_t i = 0; i < left.groups.size(); ++i) {
            const auto& a = left.groups[i]; const auto& b = right.groups[i];
            if (a.code() != b.code() || a.type() != b.type()) return false;
            if (a.code() == 5 || a.code() == 330) continue; // Regenerated identities.
            if (a.type() == DRW_Variant::STRING) {
                if (std::string(a.c_str()) != b.c_str()
                    || left.rawValues[i] != right.rawValues[i]) return false;
            } else if (a.type() == DRW_Variant::INTEGER) {
                if (a.i_val() != b.i_val()) return false;
            } else return false;
        }
        return true;
    };
    for (const bool binary : {false, true}) {
        for (const auto& row : cases) {
            const auto path = directory / (std::string(row.name) + (binary ? "-b.dxf" : "-a.dxf"));
            t.expect(writeVisualStyleScopedControl(path, binary, row.version, row.body),
                     "authored scoped style record and independent suffix are complete");
            dx_data data;
            dx_iface importer;
            const bool read = importer.fileImport(path.string(), &data, false);
            const auto main = findStyle(data.visualStyles, "ScopedStyle");
            const auto following = findStyle(data.visualStyles, "FollowingStyle");
            const auto raw = std::find_if(data.rawVisualStyleObjects.begin(), data.rawVisualStyleObjects.end(),
                [](const auto& value) { return value.handle == 0x701u; });
            t.expect(read && data.visualStyles.size() == 2u
                         && main != data.visualStyles.end() && main->type == 8
                         && !main->m_bodyDecoded && main->m_body.m_encoding.companionCount == 0u
                         && following != data.visualStyles.end() && following->type == 12
                         && data.xRecords.size() == 1u
                         && !data.xRecords.front().m_values.empty()
                         && std::string(data.xRecords.front().m_values.front().c_str()) == "SCOPED_STYLE_SUFFIX",
                     "style type is basic70, not tail count; new object and suffix remain independent");
            if (!read || raw == data.rawVisualStyleObjects.end()) continue;
            t.expect(raw->groups.size() == row.body.size() + 2u,
                     "type guard does not discard any raw style group");
            const auto original = *raw;
            const auto output = directory / (std::string(row.name) + (binary ? "-out-b.dxf" : "-out-a.dxf"));
            dx_iface converter;
            const auto target = std::string(row.version) == "AC1024" ? DRW::AC1024 : DRW::AC1032;
            for (int pass = 0; pass < 2; ++pass) {
                t.expect(converter.fileExport(output.string(), target, binary, &data, false, true),
                         "scoped raw style can be converted without claiming property validation");
                dx_data reopened;
                dx_iface input;
                const bool reopenedOk = input.fileImport(output.string(), &reopened, false);
                const auto style = findStyle(reopened.visualStyles, "ScopedStyle");
                const auto nextStyle = findStyle(reopened.visualStyles, "FollowingStyle");
                const auto retained = std::find_if(reopened.rawVisualStyleObjects.begin(), reopened.rawVisualStyleObjects.end(),
                    [&original, &bodyMatches](const auto& value) { return bodyMatches(original, value); });
                t.expect(reopenedOk && style != reopened.visualStyles.end() && style->type == 8
                             && retained != reopened.rawVisualStyleObjects.end()
                             && reopened.visualStyles.size() == 2u && reopened.xRecords.size() == 1u
                             && nextStyle != reopened.visualStyles.end() && nextStyle->type == 12
                             && !reopened.xRecords.front().m_values.empty()
                             && std::string(reopened.xRecords.front().m_values.front().c_str()) == "SCOPED_STYLE_SUFFIX"
                             && main != data.visualStyles.end() && main->handle == 0x701u
                             && bodyMatches(original, *raw),
                         "ASCII/binary repeat conversion retains typed type, exact raw body and caller identities");
            }
        }
        // Failed object input must not publish partial typed/raw state. Reuse
        // the same facade after replacing only this locally authored input.
        const auto path = directory / (binary ? "retry-b.dxf" : "retry-a.dxf");
        t.expect(writeVisualStyleScopedControl(path, binary, "AC1032", many, false),
                 "truncated control omits the object boundary");
        dx_data incomplete;
        dx_iface sink;
        sink.cData = &incomplete; sink.currentBlock = incomplete.mBlock;
        dxfRW codec(path.string().c_str());
        t.expect(!codec.read(&sink, false) && incomplete.visualStyles.empty()
                     && incomplete.rawVisualStyleObjects.empty(),
                 "truncated style publishes neither partial typed data nor its raw companion");
        t.expect(writeVisualStyleScopedControl(path, binary, "AC1032", many),
                 "same input identity receives the corrected complete control");
        dx_data corrected;
        sink.cData = &corrected; sink.currentBlock = corrected.mBlock;
        t.expect(codec.read(&sink, false) && corrected.visualStyles.size() == 2u
                     && corrected.visualStyles.front().type == 8,
                 "same reader facade retries with fresh scoped style state");
    }

    class Parser final : public DRW_VisualStyle { public: using DRW_VisualStyle::parseCode; };
    const auto parse = [&t](Parser& target, const char* pairs) {
        std::istringstream bytes(pairs);
        std::unique_ptr<dxfReader> reader = std::make_unique<dxfReaderAscii>(&bytes);
        int code = 0;
        while (reader->readRec(&code))
            t.expect(target.parseCode(code, reader), "direct style parser accepts controlled group");
    };
    Parser source;
    parse(source, "100\nAcDbVisualStyle\n2\nOriginal\n70\n8\n291\n0\n");
    Parser copied(source), assigned;
    assigned = source;
    for (Parser* clone : {&copied, &assigned}) {
        parse(*clone, "70\n58\n4\nTail\n100\nAcDbVisualStyle\n70\n2\n");
        t.expect(clone->type == 8 && clone->desc == "Original",
                 "copy and assignment own the latched tail scope without reopening on a repeated subclass");
        clone->reset();
        parse(*clone, "4\nLegacy\n70\n12\n");
        t.expect(clone->type == 12 && clone->desc == "Legacy",
                 "explicit reset restores markerless older basic parsing");
    }
    source.reset();
    parse(source, "100\nForeign\n70\n99\n2\nForeignName\n291\n1\n");
    t.expect(source.type == 0 && source.desc.empty(),
             "foreign subclass alone cannot assign visual-style basic metadata");
    parse(source, "100\nAcDbVisualStyle\n2\nNew\n70\n6\n");
    t.expect(source.type == 6 && source.desc == "New",
             "foreign subclass fields cannot trigger the visual-style property-tail latch");
}
}
