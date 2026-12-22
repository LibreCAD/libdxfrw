namespace {
struct LayoutGraphReadProfile {
    TestContext& t;
    std::filesystem::path directory;
    bool binary;
    std::filesystem::path path;
    std::filesystem::path rejectedOutput;
    FixtureInterface interface_;
    dx_data data;
    dx_data adapterData;

    LayoutGraphReadProfile(TestContext& testContext,
                           const std::filesystem::path& fixtureDirectory,
                           bool binaryEncoding)
        : t(testContext), directory(fixtureDirectory), binary(binaryEncoding),
          path(directory / (binary ? "layout-graph-binary.dxf"
                                   : "layout-graph-ascii.dxf")),
          rejectedOutput(directory / (binary ? "invalid-layout-output-binary.dxf"
                                             : "invalid-layout-output-ascii.dxf")) {}

    bool readInterfaceSourceControls() {
        t.expect(writeLayoutGraphControl(path, binary, false, "703", 4, true),
                 "generated reciprocal LAYOUT graph includes a model-space VPORT target");
        interface_.cData = &data;
        interface_.currentBlock = data.mBlock;
        dxfRW reader(path.string().c_str());
        const bool imported = reader.read(&interface_, false);
        if (!imported) {
            const auto diagnostic = reader.getLastDiagnostic();
            std::cerr << "Layout-graph import diagnostic: binary=" << binary
                      << " error=" << static_cast<int>(reader.getError())
                      << " code=" << diagnostic.code << " message=" << diagnostic.message
                      << " offset=" << (diagnostic.hasOffset ? std::to_string(diagnostic.offset) : "none")
                      << " callbacks={blockRecords:" << interface_.blockRecords.size()
                      << ",dictionaries:" << interface_.dictionaries.size()
                      << ",layouts:" << interface_.layouts.size()
                      << ",ucs:" << data.ucsList.size()
                      << ",entities:" << data.mBlock->ent.size() << "}"
                      << '\n';
        }
        t.expect(imported,
                 "ASCII and binary multi-layout graph controls import");
        if (!imported)
            return false;

        const auto root = std::find_if(interface_.dictionaries.begin(),
            interface_.dictionaries.end(), [](const DRW_Dictionary& value) {
                return value.handle == 0xB0u;
            });
        const auto layoutDictionary = std::find_if(interface_.dictionaries.begin(),
            interface_.dictionaries.end(), [](const DRW_Dictionary& value) {
                return value.handle == 0x500u;
            });
        t.expect(root != interface_.dictionaries.end()
                     && root->m_entries.size() == 1
                     && root->m_entries.front().m_name == "ACAD_LAYOUT"
                     && root->m_entries.front().m_handle == 0x500u
                     && layoutDictionary != interface_.dictionaries.end()
                     && layoutDictionary->parentHandle == 0xB0u
                     && layoutDictionary->m_entries.size() == 3,
                 "root ACAD_LAYOUT dictionary and inner named-layout mapping stay distinct");
        const auto parsedSheetUcs = std::find_if(
            data.ucsList.begin(), data.ucsList.end(),
            [](const DRW_UCS& value) { return value.handle == 0x701u; });
        const auto parsedBaseUcs = std::find_if(
            data.ucsList.begin(), data.ucsList.end(),
            [](const DRW_UCS& value) { return value.handle == 0x702u; });
        t.expect(data.ucsList.size() == 2u
                     && parsedSheetUcs != data.ucsList.end()
                     && parsedSheetUcs->name == "Sheet_UCS"
                     && parsedSheetUcs->origin.x == 10.0
                     && parsedSheetUcs->origin.y == 20.0
                     && parsedSheetUcs->origin.z == 30.0
                     && parsedSheetUcs->orthographicOptions.size() == 1u
                     && parsedSheetUcs->orthographicOptions.front().type == 1
                     && parsedSheetUcs->orthographicOptions.front().point.x == 0.0
                     && parsedSheetUcs->orthographicOptions.front().point.y == 0.0
                     && parsedSheetUcs->orthographicOptions.front().point.z == 0.0
                     && parsedBaseUcs != data.ucsList.end()
                     && parsedBaseUcs->name == "Base_UCS"
                     && parsedBaseUcs->origin.x == 1.0
                     && parsedBaseUcs->orthographicOptions.size() == 1u
                     && parsedBaseUcs->orthographicOptions.front().type == 1,
                 "ASCII and binary UCS table callbacks retain typed records and identities");
        const auto parsedVport = std::find_if(
            data.VPorts.begin(), data.VPorts.end(),
            [](const DRW_Vport& value) {
                return value.name == "UCS_REF_VPORT";
            });
        const auto parsedView = std::find_if(
            data.views.begin(), data.views.end(),
            [](const DRW_View& value) {
                return value.name == "UCS_REF_VIEW";
            });
        t.expect(data.VPorts.size() == 1u && parsedVport != data.VPorts.end()
                     && parsedVport->handle == 0x650u
                     && parsedVport->namedUcsHandle == 0x701u
                     && parsedVport->baseUcsHandle == 0x702u
                     && parsedVport->ucsOrthoType == 1
                     && data.views.size() == 1u && parsedView != data.views.end()
                     && parsedView->hasUCS
                     && parsedView->namedUCS_ID == 0x701u
                     && parsedView->baseUCS_ID == 0x702u
                     && parsedView->ucsOrthoType == 1,
                 "ASCII and binary VPORT/VIEW UCS table edges retain typed targets");

        return true;
    }

    bool readSourceControls() {
        if (!readInterfaceSourceControls())
            return false;
        dx_iface adapter;
        adapterData.sourceFormat = dx_source_format::DXF;
        adapter.cData = &adapterData;
        adapter.currentBlock = adapterData.mBlock;
        dxfRW adapterReader(path.string().c_str());
        const bool adapterImported = adapterReader.read(&adapter, false);
        if (!adapterImported) {
            const auto diagnostic = adapterReader.getLastDiagnostic();
            std::cerr << "Layout-graph dx_iface diagnostic: binary=" << binary
                      << " error=" << static_cast<int>(adapterReader.getError())
                      << " code=" << diagnostic.code << " message=" << diagnostic.message
                      << " offset=" << (diagnostic.hasOffset ? std::to_string(diagnostic.offset) : "none")
                      << '\n';
        }
        t.expect(adapterImported && adapterData.hasNamedObjectDictionary
                     && adapterData.namedObjectDictionary.handle == 0xB0u
                     && adapterData.namedObjectDictionary.m_entries.size() == 1
                     && std::none_of(adapterData.dictionaries.begin(),
                         adapterData.dictionaries.end(),
                         [](const DRW_Dictionary& value) {
                             return value.handle == 0xB0u;
                         })
                     && std::any_of(adapterData.dictionaries.begin(),
                         adapterData.dictionaries.end(),
                         [](const DRW_Dictionary& value) {
                             return value.handle == 0x500u;
                         })
                     && adapterData.ucsList.size() == 2u
                     && adapterData.layouts.size() == 3
                     && adapterData.blockRecords.size() == 3,
                 "dx_iface retains the positional NOD, named UCS rows and typed layout graph");
        if (!adapterImported)
            return false;
        const auto parsedModelLayout = std::find_if(
            adapterData.layouts.begin(), adapterData.layouts.end(),
            [](const DRW_Layout& value) { return value.name == "Model"; });
        t.expect(parsedModelLayout != adapterData.layouts.end()
                     && parsedModelLayout->lastActiveViewportHandle.ref
                         == 0x650u,
                 "Model LAYOUT 331 retains its VPORT-table target separately from paper-space VIEWPORT entities");


        t.expect(addTypedRootDictionary(adapterData),
                 "generated NOD graph adds a directly-owned dictionary with a typed XRECORD child");


        expectRejectedWithoutPublication(
            "modern LAYOUT graph is rejected before pre-R2000 output publication",
            DRW::AC1014);
        const std::uint32_t originalBlockRecordHandle =
            adapterData.layouts.front().paperSpaceBlockRecordHandle.ref;
        adapterData.layouts.front().paperSpaceBlockRecordHandle.ref = 0;
        expectRejectedWithoutPublication(
            "dangling LAYOUT-to-BLOCK_RECORD edge is rejected before replacing output",
            DRW::AC1027);
        adapterData.layouts.front().paperSpaceBlockRecordHandle.ref =
            originalBlockRecordHandle;

        auto rootChildDictionary = std::find_if(
            adapterData.dictionaries.begin(), adapterData.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0x720u;
            });
        auto customRootEntry = std::find_if(
            adapterData.namedObjectDictionary.m_entries.begin(),
            adapterData.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "CUSTOM_TYPED";
            });
        if (rootChildDictionary != adapterData.dictionaries.end()
            && customRootEntry
                != adapterData.namedObjectDictionary.m_entries.end()) {
            const auto expectStrictNodRejected = [&]() {
                {
                    std::ofstream sentinel(rejectedOutput,
                                           std::ios::binary | std::ios::trunc);
                    sentinel << "unsupported-nod-sentinel";
                }
                dx_iface exporter;
                const bool exported = exporter.fileExport(
                    rejectedOutput.string(), DRW::AC1027, binary,
                    &adapterData, false, true);
                std::ifstream preserved(rejectedOutput, std::ios::binary);
                const std::string contents(
                    (std::istreambuf_iterator<char>(preserved)),
                    std::istreambuf_iterator<char>());
                return !exported && contents == "unsupported-nod-sentinel";
            };

            const std::uint32_t originalTarget = customRootEntry->m_handle;
            customRootEntry->m_handle = 0x7FEu;
            t.expect(expectStrictNodRejected(),
                     "missing unrelated NOD target is rejected before strict publication");
            customRootEntry->m_handle = originalTarget;

            const std::uint32_t originalOwner =
                rootChildDictionary->parentHandle;
            rootChildDictionary->parentHandle = 0x7FFu;
            t.expect(expectStrictNodRejected(),
                     "wrongly-owned unrelated NOD dictionary is rejected before strict publication");
            rootChildDictionary->parentHandle = originalOwner;

            adapterData.dictionaries.push_back(*rootChildDictionary);
            t.expect(expectStrictNodRejected(),
                     "multiply-matched unrelated NOD target is rejected before strict publication");
            adapterData.dictionaries.pop_back();

            DRW_Dictionary::Entry unresolved;
            unresolved.m_name = "UNRESOLVED_CHILD";
            unresolved.m_handle = 0x7FEu;
            rootChildDictionary->m_entries.push_back(unresolved);
            t.expect(expectStrictNodRejected(),
                     "unclosed unrelated NOD child dictionary is rejected before strict publication");
            rootChildDictionary->m_entries.clear();
        }

        const std::uint32_t originalLayoutDictionaryTarget =
            adapterData.namedObjectDictionary.m_entries.front().m_handle;
        adapterData.namedObjectDictionary.m_entries.push_back(
            {"acad_layout", originalLayoutDictionaryTarget});
        expectRejectedWithoutPublication(
            "case-folded duplicate ACAD_LAYOUT NOD root is rejected before output",
            DRW::AC1027);
        adapterData.namedObjectDictionary.m_entries.pop_back();

        adapterData.namedObjectDictionary.m_entries.push_back(
            {"ACAD_LAYOUT_ALIAS", originalLayoutDictionaryTarget});
        expectRejectedWithoutPublication(
            "aliased ACAD_LAYOUT NOD target is rejected before output",
            DRW::AC1027);
        adapterData.namedObjectDictionary.m_entries.pop_back();

        adapterData.namedObjectDictionary.m_entries.front().m_handle = 0x200u;
        expectRejectedWithoutPublication(
            "NOD ACAD_LAYOUT edge to the wrong object type is rejected before output",
            DRW::AC1027);
        adapterData.namedObjectDictionary.m_entries.front().m_handle =
            originalLayoutDictionaryTarget;

        const std::uint32_t secondLayoutHandle =
            adapterData.layouts[1].handle;
        adapterData.layouts[1].handle = adapterData.layouts[0].handle;
        expectRejectedWithoutPublication(
            "duplicate LAYOUT source handles are rejected before output",
            DRW::AC1027);
        adapterData.layouts[1].handle = secondLayoutHandle;

        const auto findLayout = [this](std::uint32_t handle) {
            return std::find_if(interface_.layouts.begin(), interface_.layouts.end(),
                [handle](const DRW_Layout& value) { return value.handle == handle; });
        };
        const auto findBlockRecord = [this](std::uint32_t handle) {
            return std::find_if(interface_.blockRecords.begin(),
                                interface_.blockRecords.end(),
                [handle](const DRW_Block_Record& value) {
                    return value.handle == handle;
                });
        };

        const auto layoutDictionary = std::find_if(
            interface_.dictionaries.begin(), interface_.dictionaries.end(),
            [](const DRW_Dictionary& value) {
                return value.handle == 0x500u;
            });
        bool reciprocalGraph = interface_.layouts.size() == 3
            && interface_.blockRecords.size() == 3
            && layoutDictionary != interface_.dictionaries.end();
        for (const auto& pair : std::array<std::pair<std::uint32_t,
                                                      std::uint32_t>, 3>{
                 std::make_pair(0x200u, 0x601u),
                 std::make_pair(0x201u, 0x603u),
                 std::make_pair(0x202u, 0x602u)}) {
            const auto layoutRecord = findLayout(pair.first);
            const auto blockRecord = findBlockRecord(pair.second);
            reciprocalGraph = reciprocalGraph
                && layoutRecord != interface_.layouts.end()
                && blockRecord != interface_.blockRecords.end()
                && layoutRecord->parentHandle == 0x500u
                && layoutRecord->paperSpaceBlockRecordHandle.ref == pair.second
                && blockRecord->layoutHandle == pair.first;
        }
        t.expect(reciprocalGraph,
                 "each model/paper LAYOUT and BLOCK_RECORD preserve reciprocal typed handles");
        const auto layoutWithViewTargets = findLayout(0x200u);
        const auto findUcs = [this](std::uint32_t handle) {
            return std::find_if(adapterData.ucsList.begin(),
                adapterData.ucsList.end(), [handle](const DRW_UCS& value) {
                    return value.handle == handle;
                });
        };
        const auto sheetUcs = findUcs(0x701u);
        const auto baseUcs = findUcs(0x702u);
        const auto findVport = [this](const char* name) {
            return std::find_if(
                adapterData.VPorts.begin(), adapterData.VPorts.end(),
                [name](const DRW_Vport& value) {
                    return value.name == name;
                });
        };
        const auto findView = [this](const char* name) {
            return std::find_if(
                adapterData.views.begin(), adapterData.views.end(),
                [name](const DRW_View& value) {
                    return value.name == name;
                });
        };
        const auto ucsReferenceVport = findVport("UCS_REF_VPORT");
        const auto ucsReferenceView = findView("UCS_REF_VIEW");
        t.expect(ucsReferenceVport != adapterData.VPorts.end()
                     && ucsReferenceVport->namedUcsHandle == 0x701u
                     && ucsReferenceVport->baseUcsHandle == 0x702u
                     && ucsReferenceView != adapterData.views.end()
                     && ucsReferenceView->hasUCS
                     && ucsReferenceView->namedUCS_ID == 0x701u
                     && ucsReferenceView->baseUCS_ID == 0x702u,
                 "dx_iface retains VPORT and VIEW UCS-reference source edges");
        if (ucsReferenceVport != adapterData.VPorts.end()) {
            const std::uint32_t originalNamedUcs =
                ucsReferenceVport->namedUcsHandle;
            const std::uint32_t originalBaseUcs =
                ucsReferenceVport->baseUcsHandle;
            const int originalOrthoType = ucsReferenceVport->ucsOrthoType;
            ucsReferenceVport->namedUcsHandle = 0x777u;
            expectRejectedWithoutPublication(
                "missing VPORT 345 UCS target is rejected before output",
                DRW::AC1027);
            ucsReferenceVport->namedUcsHandle = 0x601u;
            expectRejectedWithoutPublication(
                "VPORT 345 pointing to a BLOCK_RECORD is rejected before output",
                DRW::AC1027);
            ucsReferenceVport->namedUcsHandle = originalNamedUcs;
            ucsReferenceVport->baseUcsHandle = 0x777u;
            expectRejectedWithoutPublication(
                "missing VPORT 346 base-UCS target is rejected before output",
                DRW::AC1027);
            ucsReferenceVport->baseUcsHandle = 0x601u;
            expectRejectedWithoutPublication(
                "VPORT 346 pointing to a BLOCK_RECORD is rejected before output",
                DRW::AC1027);
            ucsReferenceVport->baseUcsHandle = originalBaseUcs;
            ucsReferenceVport->ucsOrthoType = 0;
            expectRejectedWithoutPublication(
                "VPORT 346 base-UCS target requires a nonzero orthographic type",
                DRW::AC1027);
            ucsReferenceVport->ucsOrthoType = 7;
            expectRejectedWithoutPublication(
                "VPORT orthographic UCS type outside the documented range is rejected",
                DRW::AC1027);
            ucsReferenceVport->ucsOrthoType = originalOrthoType;
        }
        if (ucsReferenceView != adapterData.views.end()) {
            const bool originalHasUcs = ucsReferenceView->hasUCS;
            const std::uint32_t originalNamedUcs =
                ucsReferenceView->namedUCS_ID;
            const std::uint32_t originalBaseUcs =
                ucsReferenceView->baseUCS_ID;
            const int originalOrthoType = ucsReferenceView->ucsOrthoType;
            ucsReferenceView->hasUCS = false;
            expectRejectedWithoutPublication(
                "VIEW 345/346 references are rejected when group 72 disables UCS",
                DRW::AC1027);
            ucsReferenceView->hasUCS = originalHasUcs;
            ucsReferenceView->namedUCS_ID = 0x777u;
            expectRejectedWithoutPublication(
                "missing VIEW 345 UCS target is rejected before output",
                DRW::AC1027);
            ucsReferenceView->namedUCS_ID = 0x601u;
            expectRejectedWithoutPublication(
                "VIEW 345 pointing to a BLOCK_RECORD is rejected before output",
                DRW::AC1027);
            ucsReferenceView->namedUCS_ID = originalNamedUcs;
            ucsReferenceView->baseUCS_ID = 0x777u;
            expectRejectedWithoutPublication(
                "missing VIEW 346 base-UCS target is rejected before output",
                DRW::AC1027);
            ucsReferenceView->baseUCS_ID = 0x601u;
            expectRejectedWithoutPublication(
                "VIEW 346 pointing to a BLOCK_RECORD is rejected before output",
                DRW::AC1027);
            ucsReferenceView->baseUCS_ID = originalBaseUcs;
            ucsReferenceView->ucsOrthoType = 0;
            expectRejectedWithoutPublication(
                "VIEW 346 base-UCS target requires a nonzero orthographic type",
                DRW::AC1027);
            ucsReferenceView->ucsOrthoType = 7;
            expectRejectedWithoutPublication(
                "VIEW orthographic UCS type outside the documented range is rejected",
                DRW::AC1027);
            ucsReferenceView->ucsOrthoType = originalOrthoType;
        }
        t.expect(layoutWithViewTargets != interface_.layouts.end()
                     && layoutWithViewTargets->lastActiveViewportHandle.ref == 0x700u
                     && layoutWithViewTargets->namedUcsHandle.ref == 0x701u
                     && layoutWithViewTargets->baseUcsHandle.ref == 0x702u
                     && layoutWithViewTargets->orthoViewType == 1
                     && layoutWithViewTargets->shadePlotHandle.ref == 0x703u,
                 "LAYOUT VIEWPORT/UCS/shade handles retain typed roles with a valid orthographic base");
        t.expect(sheetUcs != adapterData.ucsList.end()
                     && sheetUcs->name == "Sheet_UCS"
                     && baseUcs != adapterData.ucsList.end()
                     && baseUcs->name == "Base_UCS",
                 "LAYOUT 345 and 346 resolve to retained UCS table records by handle");
        const auto layoutSheetB = findLayout(0x201u);
        t.expect(layoutSheetB != interface_.layouts.end()
                     && layoutSheetB->orthoViewType == 2
                     && layoutSheetB->baseUcsHandle.ref == 0,
                 "orthographic LAYOUT without group 346 uses the implicit WORLD base");
        const DRW_Entity* activePaperLine = findEntity(adapterData, 0x710u);
        const DRW_Entity* activePaperViewport = findEntity(adapterData, 0x700u);
        const DRW_Entity* inactivePaperLine = findEntity(adapterData, 0x711u);
        const DRW_Entity* inactivePaperViewport = findEntity(adapterData, 0x704u);
        const DRW_Entity* modelLine = findEntity(adapterData, 0x712u);
        const auto* activeClipBoundary = dynamic_cast<const DRW_Circle*>(
            findEntity(adapterData, 0x715u));
        const auto* activeViewport =
            dynamic_cast<const DRW_Viewport*>(activePaperViewport);
        const auto* inactiveViewport =
            dynamic_cast<const DRW_Viewport*>(inactivePaperViewport);
        const bool activePaperOwnership = adapterData.mBlock != nullptr
            && adapterData.mBlock->ent.size() == 4u
            && dynamic_cast<const DRW_Line*>(activePaperLine) != nullptr
            && activePaperLine->space == DRW::PaperSpace
            && activePaperLine->parentHandle == 0x601u
            && activeViewport != nullptr
            && activeViewport->space == DRW::PaperSpace
            && activeViewport->parentHandle == 0x601u
            && activeViewport->vpstatus == -1 && activeViewport->vpID == 1
            && activeViewport->frozenLayerHandles
                == std::vector<std::uint32_t>{0x640u}
            && activeViewport->clipBoundaryHandle == 0x715u
            && activeViewport->namedUcsHandle == 0x701u
            && activeViewport->baseUcsHandle == 0x702u
            && activeViewport->ucsOrthographicType == 1
            && (activeViewport->statusFlags & 0x10000) != 0
            && activeClipBoundary != nullptr
            && activeClipBoundary->parentHandle == 0x601u
            && dynamic_cast<const DRW_Line*>(modelLine) != nullptr
            && modelLine->space == DRW::ModelSpace
            && modelLine->parentHandle == 0x602u;
        const auto inactivePaperBlock = std::find_if(
            adapterData.blocks.begin(), adapterData.blocks.end(),
            [](const dx_ifaceBlock* block) {
                return block != nullptr && block->name == "*Paper_Space0";
            });
        const bool inactivePaperOwnership =
            inactivePaperBlock != adapterData.blocks.end()
            && (*inactivePaperBlock)->ent.size() == 2u
            && dynamic_cast<const DRW_Line*>(inactivePaperLine) != nullptr
            && inactivePaperLine->space == DRW::PaperSpace
            && inactivePaperLine->parentHandle == 0x603u
            && inactiveViewport != nullptr
            && inactiveViewport->space == DRW::PaperSpace
            && inactiveViewport->parentHandle == 0x603u
            && inactiveViewport->ucsOrthographicType == 2
            && inactiveViewport->baseUcsHandle == 0;
        t.expect(activePaperOwnership && inactivePaperOwnership,
                 "active ENTITIES and inactive BLOCKS paper content retain BLOCK_RECORD ownership exactly once");
        t.expect(layoutWithViewTargets != interface_.layouts.end()
                     && activeViewport != nullptr
                     && activeViewport->handle
                         == layoutWithViewTargets->lastActiveViewportHandle.ref
                     && layoutSheetB != interface_.layouts.end()
                     && inactiveViewport != nullptr
                     && inactiveViewport->handle
                         == layoutSheetB->lastActiveViewportHandle.ref,
                 "each LAYOUT 331 resolves to its own layout-owned VIEWPORT entity");
        if (layoutDictionary != interface_.dictionaries.end()) {
            const std::array<std::pair<const char*, std::uint32_t>, 3> expected{{
                {"Sheet A", 0x200u}, {"Sheet B", 0x201u}, {"Model", 0x202u}
            }};
            for (const auto& entry : expected) {
                const auto dictionaryEntry = std::find_if(
                    layoutDictionary->m_entries.begin(),
                    layoutDictionary->m_entries.end(),
                    [&entry](const DRW_Dictionary::Entry& value) {
                        return value.m_name == entry.first
                            && value.m_handle == entry.second;
                    });
                const auto layoutRecord = findLayout(entry.second);
                const int expectedTab = entry.second == 0x202u ? 0
                    : entry.second == 0x200u ? 1 : 2;
                t.expect(dictionaryEntry != layoutDictionary->m_entries.end()
                             && layoutRecord != interface_.layouts.end()
                             && layoutRecord->name == entry.first
                             && layoutRecord->tabOrder == expectedTab,
                         "layout dictionary names resolve independently of physical object order");
            }
        }
        return true;
    }

    void writerClosureControls() {
        const DRW_Entity* activePaperViewport = findEntity(adapterData, 0x700u);
        const auto sheetUcs = std::find_if(
            adapterData.ucsList.begin(), adapterData.ucsList.end(),
            [](const DRW_UCS& value) { return value.handle == 0x701u; });
        const auto baseUcs = std::find_if(
            adapterData.ucsList.begin(), adapterData.ucsList.end(),
            [](const DRW_UCS& value) { return value.handle == 0x702u; });
        // The source vector intentionally tests typed handle roles above.
        // VIEWPORT and UCS targets form part of this writer closure; the
        // unresolved shade-plot target remains outside this fixture.
        for (DRW_Layout& layout : adapterData.layouts) {
            layout.shadePlotHandle.ref = 0;
        }

        const auto sheetAForValidation = std::find_if(
            adapterData.layouts.begin(), adapterData.layouts.end(),
            [](const DRW_Layout& value) { return value.name == "Sheet A"; });
        const auto modelLayoutForValidation = std::find_if(
            adapterData.layouts.begin(), adapterData.layouts.end(),
            [](const DRW_Layout& value) { return value.name == "Model"; });
        const auto modelVportForValidation = std::find_if(
            adapterData.VPorts.begin(), adapterData.VPorts.end(),
            [](const DRW_Vport& value) { return value.handle == 0x650u; });
        t.expect(sheetAForValidation != adapterData.layouts.end(),
                 "Sheet A source layout is available for viewport preflight controls");
        t.expect(modelLayoutForValidation != adapterData.layouts.end()
                     && modelVportForValidation != adapterData.VPorts.end(),
                 "Model layout and VPORT source are available for typed group-331 preflight controls");
        if (sheetAForValidation != adapterData.layouts.end()) {
            const int originalShadePlotMode =
                sheetAForValidation->shadePlotMode;
            const std::uint32_t originalShadePlotHandle =
                sheetAForValidation->shadePlotHandle.ref;
            sheetAForValidation->shadePlotMode = 4;
            sheetAForValidation->shadePlotHandle.ref = 0x777u;
            expectRejectedWithoutPublication(
                "LAYOUT VisualStyle reference without a style graph is rejected before output",
                DRW::AC1027);
            sheetAForValidation->shadePlotMode = originalShadePlotMode;
            sheetAForValidation->shadePlotHandle.ref = originalShadePlotHandle;

            const std::uint32_t originalViewportHandle =
                sheetAForValidation->lastActiveViewportHandle.ref;
            sheetAForValidation->lastActiveViewportHandle.ref = 0x777u;
            expectRejectedWithoutPublication(
                "missing LAYOUT 331 target is rejected before replacing output",
                DRW::AC1027);
            sheetAForValidation->lastActiveViewportHandle.ref = 0x710u;
            expectRejectedWithoutPublication(
                "LAYOUT 331 pointing to a LINE is rejected before replacing output",
                DRW::AC1027);
            sheetAForValidation->lastActiveViewportHandle.ref = 0x704u;
            expectRejectedWithoutPublication(
                "LAYOUT 331 pointing to another paper tab is rejected before replacing output",
                DRW::AC1027);

            auto* firstCollision = const_cast<DRW_Entity*>(
                findEntity(adapterData, 0x710u));
            auto* secondCollision = const_cast<DRW_Entity*>(
                findEntity(adapterData, 0x711u));
            if (firstCollision != nullptr && secondCollision != nullptr) {
                firstCollision->handle = originalViewportHandle;
                secondCollision->handle = originalViewportHandle;
                expectRejectedWithoutPublication(
                    "LAYOUT 331 with three retained entities at one handle is rejected",
                    DRW::AC1027);
                firstCollision->handle = 0x710u;
                secondCollision->handle = 0x711u;
            } else {
                t.expect(false, "layout entity collision controls are available");
            }
            sheetAForValidation->lastActiveViewportHandle.ref =
                originalViewportHandle;

            if (modelLayoutForValidation != adapterData.layouts.end()
                && modelVportForValidation != adapterData.VPorts.end()) {
                const std::uint32_t originalModelTarget =
                    modelLayoutForValidation->lastActiveViewportHandle.ref;
                modelLayoutForValidation->lastActiveViewportHandle.ref =
                    0x777u;
                expectRejectedWithoutPublication(
                    "missing Model LAYOUT 331 VPORT target is rejected before output",
                    DRW::AC1027);
                modelLayoutForValidation->lastActiveViewportHandle.ref =
                    0x712u;
                expectRejectedWithoutPublication(
                    "Model LAYOUT 331 cannot resolve to an entity in place of a VPORT row",
                    DRW::AC1027);
                modelLayoutForValidation->lastActiveViewportHandle.ref =
                    originalModelTarget;

                const std::uint32_t originalVportHandle =
                    modelVportForValidation->handle;
                modelLayoutForValidation->lastActiveViewportHandle.ref =
                    0x712u;
                modelVportForValidation->handle = 0x712u;
                expectRejectedWithoutPublication(
                    "Model LAYOUT 331 rejects a VPORT/entity handle collision",
                    DRW::AC1027);
                modelVportForValidation->handle = originalVportHandle;
                modelLayoutForValidation->lastActiveViewportHandle.ref =
                    originalModelTarget;

                adapterData.VPorts.push_back(*modelVportForValidation);
                expectRejectedWithoutPublication(
                    "duplicate VPORT handles make Model LAYOUT 331 resolution ambiguous",
                    DRW::AC1027);
                adapterData.VPorts.pop_back();

                modelLayoutForValidation->lastActiveViewportHandle.ref =
                    originalModelTarget;
                const std::uint32_t originalPaperTarget =
                    sheetAForValidation->lastActiveViewportHandle.ref;
                sheetAForValidation->lastActiveViewportHandle.ref =
                    originalModelTarget;
                expectRejectedWithoutPublication(
                    "paper-space LAYOUT 331 remains restricted to its owned VIEWPORT entity",
                    DRW::AC1027);
                sheetAForValidation->lastActiveViewportHandle.ref =
                    originalPaperTarget;
            }

            const std::uint32_t originalNamedUcsHandle =
                sheetAForValidation->namedUcsHandle.ref;
            sheetAForValidation->namedUcsHandle.ref = 0x777u;
            expectRejectedWithoutPublication(
                "missing LAYOUT 345 UCS target is rejected before replacing output",
                DRW::AC1027);
            sheetAForValidation->namedUcsHandle.ref = 0x601u;
            expectRejectedWithoutPublication(
                "LAYOUT 345 pointing to a BLOCK_RECORD is rejected before output",
                DRW::AC1027);
            sheetAForValidation->namedUcsHandle.ref = originalNamedUcsHandle;

            const std::uint32_t originalBaseUcsHandle =
                sheetAForValidation->baseUcsHandle.ref;
            sheetAForValidation->baseUcsHandle.ref = 0x778u;
            expectRejectedWithoutPublication(
                "missing LAYOUT 346 base UCS target is rejected before replacing output",
                DRW::AC1027);
            sheetAForValidation->baseUcsHandle.ref = 0x700u;
            expectRejectedWithoutPublication(
                "LAYOUT 346 pointing to a VIEWPORT is rejected before output",
                DRW::AC1027);
            sheetAForValidation->baseUcsHandle.ref = originalBaseUcsHandle;

            const int originalOrthoViewType =
                sheetAForValidation->orthoViewType;
            sheetAForValidation->orthoViewType = 0;
            expectRejectedWithoutPublication(
                "non-orthographic LAYOUT cannot retain a group 346 base UCS",
                DRW::AC1027);
            sheetAForValidation->orthoViewType = 7;
            expectRejectedWithoutPublication(
                "LAYOUT orthographic type outside the documented range is rejected",
                DRW::AC1027);
            sheetAForValidation->orthoViewType = originalOrthoViewType;

            auto* viewportForValidation = const_cast<DRW_Viewport*>(
                dynamic_cast<const DRW_Viewport*>(activePaperViewport));
            t.expect(viewportForValidation != nullptr,
                     "typed VIEWPORT reference validation source is present");
            if (viewportForValidation != nullptr) {
                const std::vector<std::uint32_t> originalFrozenLayerHandles =
                    viewportForValidation->frozenLayerHandles;
                viewportForValidation->frozenLayerHandles = {0x777u};
                expectRejectedWithoutPublication(
                    "missing VIEWPORT 331 frozen-layer target is rejected before output",
                    DRW::AC1027);
                viewportForValidation->frozenLayerHandles = {0u};
                expectRejectedWithoutPublication(
                    "explicit zero VIEWPORT 331 frozen-layer target is rejected before output",
                    DRW::AC1027);
                viewportForValidation->frozenLayerHandles = {0x200u};
                expectRejectedWithoutPublication(
                    "VIEWPORT 331 pointing to a LAYOUT is rejected before output",
                    DRW::AC1027);
                viewportForValidation->frozenLayerHandles =
                    originalFrozenLayerHandles;

                const std::uint32_t originalViewportNamedUcs =
                    viewportForValidation->namedUcsHandle;
                viewportForValidation->namedUcsHandle = 0x777u;
                expectRejectedWithoutPublication(
                    "missing VIEWPORT 345 named-UCS target is rejected before output",
                    DRW::AC1027);
                viewportForValidation->namedUcsHandle = 0x200u;
                expectRejectedWithoutPublication(
                    "VIEWPORT 345 pointing to a LAYOUT is rejected before output",
                    DRW::AC1027);
                viewportForValidation->namedUcsHandle =
                    originalViewportNamedUcs;

                const std::uint32_t originalViewportBaseUcs =
                    viewportForValidation->baseUcsHandle;
                viewportForValidation->baseUcsHandle = 0x777u;
                expectRejectedWithoutPublication(
                    "missing VIEWPORT 346 base-UCS target is rejected before output",
                    DRW::AC1027);
                viewportForValidation->baseUcsHandle = 0x715u;
                expectRejectedWithoutPublication(
                    "VIEWPORT 346 pointing to a clipping entity is rejected before output",
                    DRW::AC1027);
                viewportForValidation->baseUcsHandle = originalViewportBaseUcs;

                const std::uint32_t originalViewportBackground =
                    viewportForValidation->backgroundHandle;
                viewportForValidation->backgroundHandle = 0x777u;
                expectRejectedWithoutPublication(
                    "VIEWPORT 332 background edge without a rooted target is rejected before output",
                    DRW::AC1027);
                viewportForValidation->backgroundHandle =
                    originalViewportBackground;

                const std::uint32_t originalViewportShadePlot =
                    viewportForValidation->shadePlotHandle;
                const int originalViewportShadeMode =
                    viewportForValidation->shadePlotMode;
                viewportForValidation->shadePlotMode = 0;
                viewportForValidation->shadePlotHandle = 0x777u;
                expectRejectedWithoutPublication(
                    "VIEWPORT mode 0 rejects a non-null code-333 handle before output",
                    DRW::AC1027);
                viewportForValidation->shadePlotMode = 4;
                viewportForValidation->shadePlotHandle = 0;
                expectRejectedWithoutPublication(
                    "VIEWPORT mode 4 rejects a missing code-333 VisualStyle handle",
                    DRW::AC1027);
                viewportForValidation->shadePlotHandle = 0x777u;
                expectRejectedWithoutPublication(
                    "VIEWPORT mode 4 rejects a dangling code-333 VisualStyle handle",
                    DRW::AC1027);
                viewportForValidation->shadePlotMode = 5;
                expectRejectedWithoutPublication(
                    "VIEWPORT mode 5 rejects a dangling code-333 render-preset handle",
                    DRW::AC1027);
                viewportForValidation->shadePlotMode = 6;
                viewportForValidation->shadePlotHandle = 0;
                expectRejectedWithoutPublication(
                    "VIEWPORT shade-plot mode outside the documented enum is rejected",
                    DRW::AC1027);
                viewportForValidation->shadePlotMode =
                    originalViewportShadeMode;
                viewportForValidation->shadePlotHandle =
                    originalViewportShadePlot;

                const std::uint32_t originalViewportSun =
                    viewportForValidation->m_sunHandle;
                viewportForValidation->m_sunHandle = 0x777u;
                expectRejectedWithoutPublication(
                    "VIEWPORT 361 sun edge without a rooted target is rejected before output",
                    DRW::AC1027);
                viewportForValidation->m_sunHandle = originalViewportSun;

                // Exercise the exact fail/correct/retry path on one adapter,
                // not only isolated exporters in the negative helper above.
                const std::uint32_t retryBackgroundHandle =
                    viewportForValidation->backgroundHandle;
                viewportForValidation->backgroundHandle = 0x777u;
                {
                    std::ofstream sentinel(rejectedOutput,
                                           std::ios::binary | std::ios::trunc);
                    sentinel << "viewport-reference-sentinel";
                }
                dx_iface retryExporter;
                const bool rejectedBackground = retryExporter.fileExport(
                    rejectedOutput.string(), DRW::AC1027, binary,
                    &adapterData, false);
                std::ifstream preservedBackground(rejectedOutput,
                                                  std::ios::binary);
                const std::string preservedBackgroundContents(
                    (std::istreambuf_iterator<char>(preservedBackground)),
                    std::istreambuf_iterator<char>());
                viewportForValidation->backgroundHandle =
                    retryBackgroundHandle;
                const bool retriedAfterCorrection = retryExporter.fileExport(
                    rejectedOutput.string(), DRW::AC1027, binary,
                    &adapterData, false);
                t.expect(!rejectedBackground
                             && preservedBackgroundContents
                                 == "viewport-reference-sentinel"
                             && retriedAfterCorrection,
                         "same adapter retries after correcting an unclosed VIEWPORT edge");

                const int originalViewportOrthoType =
                    viewportForValidation->ucsOrthographicType;
                viewportForValidation->ucsOrthographicType = 0;
                expectRejectedWithoutPublication(
                    "VIEWPORT 346 is rejected when UCS type is not orthographic",
                    DRW::AC1027);
                viewportForValidation->ucsOrthographicType = 7;
                expectRejectedWithoutPublication(
                    "VIEWPORT orthographic UCS type outside 0 through 6 is rejected",
                    DRW::AC1027);
                viewportForValidation->ucsOrthographicType =
                    originalViewportOrthoType;

                const std::uint32_t originalClipBoundary =
                    viewportForValidation->clipBoundaryHandle;
                viewportForValidation->clipBoundaryHandle = 0x701u;
                expectRejectedWithoutPublication(
                    "VIEWPORT 340 pointing to a UCS record is rejected before output",
                    DRW::AC1027);
                viewportForValidation->clipBoundaryHandle = 0x777u;
                expectRejectedWithoutPublication(
                    "missing VIEWPORT 340 clipping entity is rejected before output",
                    DRW::AC1027);
                viewportForValidation->clipBoundaryHandle = originalClipBoundary;

                const int originalViewportFlags =
                    viewportForValidation->statusFlags;
                viewportForValidation->statusFlags &= ~0x10000;
                expectRejectedWithoutPublication(
                    "VIEWPORT 340 is rejected without the non-rectangular clipping flag",
                    DRW::AC1027);
                viewportForValidation->statusFlags = originalViewportFlags;
                viewportForValidation->clipBoundaryHandle = 0;
                expectRejectedWithoutPublication(
                    "non-rectangular VIEWPORT is rejected without its 340 entity",
                    DRW::AC1027);
                viewportForValidation->clipBoundaryHandle = originalClipBoundary;
            }
        }

        if (sheetUcs != adapterData.ucsList.end()
            && baseUcs != adapterData.ucsList.end()) {
            const std::uint32_t originalSheetUcsHandle = sheetUcs->handle;
            const std::string originalBaseUcsName = baseUcs->name;
            baseUcs->name = "sheet_ucs";
            expectRejectedWithoutPublication(
                "case-insensitive duplicate UCS table names are rejected before output",
                DRW::AC1027);
            baseUcs->name = originalBaseUcsName;

            baseUcs->handle = originalSheetUcsHandle;
            expectRejectedWithoutPublication(
                "duplicate UCS table handles are rejected before output",
                DRW::AC1027);
            baseUcs->handle = 0x702u;

            sheetUcs->handle = 0x700u;
            expectRejectedWithoutPublication(
                "UCS table handle collision with an entity is rejected before output",
                DRW::AC1027);
            sheetUcs->handle = originalSheetUcsHandle;

            const std::uint32_t originalUcsBaseRef =
                sheetUcs->baseUcsHandle.ref;
            sheetUcs->baseUcsHandle.ref = 0x779u;
            expectRejectedWithoutPublication(
                "unresolved UCS table-record base reference is rejected before output",
                DRW::AC1027);
            sheetUcs->baseUcsHandle.ref = 0x700u;
            expectRejectedWithoutPublication(
                "UCS table-record base reference to a VIEWPORT is rejected",
                DRW::AC1027);
            sheetUcs->baseUcsHandle.ref = originalUcsBaseRef;

            const std::uint32_t originalUnsupportedNamedRef =
                sheetUcs->namedUcsHandle.ref;
            sheetUcs->namedUcsHandle.ref = 0x702u;
            expectRejectedWithoutPublication(
                "undocumented UCS table-record group 345 is rejected before output",
                DRW::AC1027);
            sheetUcs->namedUcsHandle.ref = originalUnsupportedNamedRef;
        }
    }

    void verifyLayoutClassOutput(const std::pair<DRW::Version, const char*>& target,
                                 dx_data& exportSource, dx_iface& exporter) {
        if (target.first == DRW::AC1024) {
            DRW_Class otherClass;
            otherClass.recName = "EXAMPLE_CLASS";
            otherClass.className = "ExampleClass";
            otherClass.appName = "Example application";
            DRW_Class suppliedLayout;
            suppliedLayout.recName = "LAYOUT";
            suppliedLayout.className = "AcDbLayout";
            suppliedLayout.appName = "Example layout application";
            suppliedLayout.proxyFlag = 8;
            suppliedLayout.instanceCount = 3;
            exportSource.dxfClasses.push_back(otherClass);
            const auto suppliedOutput = directory / (binary
                ? "layout-supplied-class-binary.dxf"
                : "layout-supplied-class-ascii.dxf");
            const bool appendedWritten = exporter.fileExport(
                suppliedOutput.string(), target.first, binary, &exportSource, false, true);
            dx_data appendedReadback;
            dx_iface appendedReader;
            const bool appendedRead = appendedWritten && appendedReader.fileImport(
                suppliedOutput.string(), &appendedReadback, false);
            const auto original = std::find_if(appendedReadback.dxfClasses.begin(),
                appendedReadback.dxfClasses.end(), [](const DRW_Class& cls) {
                    return cls.recName == "EXAMPLE_CLASS";
                });
            const auto appended = std::find_if(appendedReadback.dxfClasses.begin(),
                appendedReadback.dxfClasses.end(), [](const DRW_Class& cls) {
                    return cls.recName == "LAYOUT";
                });
            t.expect(appendedRead && original == appendedReadback.dxfClasses.begin()
                         && appended != appendedReadback.dxfClasses.end()
                         && appended > original && appended->instanceCount == 3,
                     "synthesized LAYOUT CLASS does not shift an existing class ordinal");
            exportSource.dxfClasses.push_back(suppliedLayout);
            const bool suppliedWritten = exporter.fileExport(
                suppliedOutput.string(), target.first, binary, &exportSource, false, true);
            dx_data suppliedReadback;
            dx_iface suppliedReader;
            const bool suppliedRead = suppliedWritten && suppliedReader.fileImport(
                suppliedOutput.string(), &suppliedReadback, false);
            const auto other = std::find_if(suppliedReadback.dxfClasses.begin(),
                suppliedReadback.dxfClasses.end(), [](const DRW_Class& cls) {
                    return cls.recName == "EXAMPLE_CLASS";
                });
            const auto supplied = std::find_if(suppliedReadback.dxfClasses.begin(),
                suppliedReadback.dxfClasses.end(), [](const DRW_Class& cls) {
                    return cls.recName == "LAYOUT";
                });
            t.expect(suppliedRead && other != suppliedReadback.dxfClasses.end()
                         && supplied != suppliedReadback.dxfClasses.end()
                         && std::distance(other, supplied) == 1
                         && supplied->className == suppliedLayout.className
                         && supplied->appName == suppliedLayout.appName
                         && supplied->proxyFlag == suppliedLayout.proxyFlag
                         && supplied->instanceCount == suppliedLayout.instanceCount,
                     "supplied LAYOUT CLASS metadata and ordinal remain unchanged");
            for (unsigned fault = 0u; fault < 3u; ++fault) {
                exportSource.dxfClasses.back() = suppliedLayout;
                if (fault == 0u) exportSource.dxfClasses.back().className = "ConflictingLayout";
                if (fault == 1u) exportSource.dxfClasses.back().recName = "CONFLICTING_LAYOUT";
                if (fault == 2u) exportSource.dxfClasses.back().entityFlag = 1;
                {
                    std::ofstream sentinel(suppliedOutput, std::ios::binary | std::ios::trunc);
                    sentinel << "class-conflict-sentinel";
                }
                const bool conflictRejected = !exporter.fileExport(
                    suppliedOutput.string(), target.first, binary, &exportSource, false, true);
                std::ifstream preserved(suppliedOutput, std::ios::binary);
                const std::string preservedText((std::istreambuf_iterator<char>(preserved)),
                                                std::istreambuf_iterator<char>());
                exportSource.dxfClasses.back() = suppliedLayout;
                const bool corrected = exporter.fileExport(
                    suppliedOutput.string(), target.first, binary, &exportSource, false, true);
                t.expect(conflictRejected && preservedText == "class-conflict-sentinel" && corrected,
                         "conflicting LAYOUT CLASS refuses atomically and corrected retry succeeds");
            }
            exportSource.dxfClasses.pop_back();
            exportSource.dxfClasses.pop_back();
        }
    }

    template <typename EntryIterator>
    void verifyLayoutGraphReadback(
            const std::pair<DRW::Version, const char*>& target,
            const std::filesystem::path& exportedPath, const dx_data& exportedData,
            const EntryIterator& rootLayout, const EntryIterator& rootCustomDictionary,
            const DRW_Dictionary* exportedDictionary,
            const DRW_Dictionary* exportedCustomDictionary) {
        // The adapter's OBJECTS callback emits the NOD first, followed by
        // the ACAD_LAYOUT dictionary and its typed LAYOUT records. Check
        // this local serialization contract once per encoding; graph
        // identity/owner closure is asserted independently above and
        // below, so record order is not standing in for semantic validity.
        if (target.first == DRW::AC1027) {
            std::vector<DxfObjectsRecordOrderEntry> objectOrder;
            bool layoutObjectOrder = readDxfObjectsRecordOrder(
                exportedPath, binary, objectOrder)
                && exportedData.hasNamedObjectDictionary
                && !objectOrder.empty()
                && objectOrder.front().type == "DICTIONARY"
                && objectOrder.front().hasHandle
                && objectOrder.front().handle
                    == exportedData.namedObjectDictionary.handle
                && objectOrder.front().hasOwner
                && objectOrder.front().owner == 0u;
            std::unordered_set<std::uint32_t> emittedObjectHandles;
            std::size_t layoutDictionaryIndex = objectOrder.size();
            std::size_t layoutDictionaryMatches = 0;
            for (std::size_t index = 0; index < objectOrder.size(); ++index) {
                const DxfObjectsRecordOrderEntry& record = objectOrder[index];
                layoutObjectOrder = layoutObjectOrder
                    && record.hasHandle
                    && emittedObjectHandles.insert(record.handle).second;
                if (exportedDictionary != nullptr
                    && record.handle == exportedDictionary->handle) {
                    ++layoutDictionaryMatches;
                    layoutDictionaryIndex = index;
                    layoutObjectOrder = layoutObjectOrder
                        && record.type == "DICTIONARY"
                        && record.hasOwner
                        && record.owner
                            == exportedData.namedObjectDictionary.handle;
                }
            }
            layoutObjectOrder = layoutObjectOrder
                && layoutDictionaryMatches == 1u
                && layoutDictionaryIndex > 0u;
            for (const DRW_Layout& layout : exportedData.layouts) {
                std::size_t layoutRecordIndex = objectOrder.size();
                std::size_t layoutRecordMatches = 0;
                for (std::size_t index = 0; index < objectOrder.size(); ++index) {
                    const DxfObjectsRecordOrderEntry& record = objectOrder[index];
                    if (record.handle != layout.handle)
                        continue;
                    ++layoutRecordMatches;
                    layoutRecordIndex = index;
                    layoutObjectOrder = layoutObjectOrder
                        && exportedDictionary != nullptr
                        && record.type == "LAYOUT"
                        && record.hasOwner
                        && record.owner == exportedDictionary->handle;
                }
                layoutObjectOrder = layoutObjectOrder
                    && layoutRecordMatches == 1u
                    && layoutRecordIndex > layoutDictionaryIndex;
            }
            const std::string orderLabel = std::string("AC1027 ")
                + (binary ? "binary" : "ASCII")
                + " LAYOUT serialization keeps NOD first and emits its exact owner dictionary before uniquely handled LAYOUT children";
            if (!layoutObjectOrder) {
                std::cerr << "LAYOUT OBJECTS order diagnostic: binary="
                          << binary << " records=";
                for (const DxfObjectsRecordOrderEntry& record : objectOrder) {
                    std::cerr << ' ' << record.type << ':'
                              << (record.hasHandle
                                  ? std::to_string(record.handle) : "-")
                              << '/' << (record.hasOwner
                                  ? std::to_string(record.owner) : "-");
                }
                std::cerr << " nod="
                          << exportedData.namedObjectDictionary.handle
                          << " layout-target="
                          << (rootLayout
                              == exportedData.namedObjectDictionary.m_entries.end()
                              ? 0u : rootLayout->m_handle)
                          << " layout-dictionaries=";
                for (const DRW_Dictionary& dictionary : exportedData.dictionaries)
                    std::cerr << ' ' << dictionary.handle << '/'
                              << dictionary.parentHandle;
                std::cerr << '\n';
            }
            t.expect(layoutObjectOrder, orderLabel.c_str());
        }
        const auto exportedCustomRecord = std::find_if(
            exportedData.xRecords.begin(), exportedData.xRecords.end(),
            [](const DRW_XRecord& record) {
                return record.handle == 0x721u;
            });
        const bool unrelatedRootEntryClosed =
            rootCustomDictionary
                != exportedData.namedObjectDictionary.m_entries.end()
            && exportedCustomDictionary != nullptr
            && exportedCustomDictionary->parentHandle
                == exportedData.namedObjectDictionary.handle
            && exportedCustomDictionary->m_entries.size() == 1u
            && exportedCustomDictionary->m_entries.front().m_name
                == "CUSTOM_RECORD"
            && exportedCustomRecord != exportedData.xRecords.end()
            && exportedCustomRecord->parentHandle
                == exportedCustomDictionary->handle
            && exportedCustomRecord->m_dataEntries.size() == 1u
            && exportedCustomRecord->m_dataEntries.front().type()
                == DRW_Variant::STRING
            && exportedCustomRecord->m_dataEntries.front().content.s
                != nullptr
            && *exportedCustomRecord->m_dataEntries.front().content.s
                == "typed-nod-root-payload";
        const std::string rootEntryLabel = std::string("exported ")
            + target.second
            + " retains the populated NOD dictionary-to-XRECORD closure";
        t.expect(unrelatedRootEntryClosed, rootEntryLabel.c_str());

        const auto exportedInactivePaper = std::find_if(
            exportedData.blocks.begin(), exportedData.blocks.end(),
            [](const dx_ifaceBlock* block) {
                return block != nullptr
                    && block->name == "*Paper_Space0";
            });
        bool exportedEntitySpacesClosed =
            exportedData.mBlock != nullptr
            && exportedData.mBlock->ent.size() == 4u
            && exportedInactivePaper != exportedData.blocks.end()
            && (*exportedInactivePaper)->ent.size() == 2u;
        bool exportedModelVportClosed = false;
        for (const DRW_Layout& layout : exportedData.layouts) {
            if (layout.name == "Model") {
                const std::uint32_t targetHandle =
                    layout.lastActiveViewportHandle.ref;
                const std::size_t vportMatches = static_cast<std::size_t>(
                    std::count_if(exportedData.VPorts.begin(),
                        exportedData.VPorts.end(),
                        [targetHandle](const DRW_Vport& vport) {
                            return targetHandle != 0
                                && vport.handle == targetHandle;
                        }));
                exportedModelVportClosed = targetHandle != 0
                    && vportMatches == 1u
                    && findEntity(exportedData, targetHandle) == nullptr;
                exportedEntitySpacesClosed = exportedEntitySpacesClosed
                    && exportedModelVportClosed;
                continue;
            }
            if (layout.lastActiveViewportHandle.ref == 0)
                continue;
            const DRW_Entity* entity = findEntity(
                exportedData, layout.lastActiveViewportHandle.ref);
            const auto* viewport =
                dynamic_cast<const DRW_Viewport*>(entity);
            exportedEntitySpacesClosed = exportedEntitySpacesClosed
                && viewport != nullptr
                && viewport->space == DRW::PaperSpace
                && viewport->parentHandle
                    == layout.paperSpaceBlockRecordHandle.ref;
        }
        const std::string entitySpaceLabel = std::string("exported ")
            + target.second
            + " keeps active ENTITIES and inactive BLOCKS ownership with closed LAYOUT 331 targets";
        t.expect(exportedEntitySpacesClosed, entitySpaceLabel.c_str());

        const auto findExportedUcs = [&exportedData](const char* name) {
            return std::find_if(
                exportedData.ucsList.begin(), exportedData.ucsList.end(),
                [name](const DRW_UCS& ucs) {
                    return ucs.name == name;
                });
        };
        const auto exportedSheetUcs = findExportedUcs("Sheet_UCS");
        const auto exportedBaseUcs = findExportedUcs("Base_UCS");
        const auto exportedSheetA = std::find_if(
            exportedData.layouts.begin(), exportedData.layouts.end(),
            [](const DRW_Layout& layout) {
                return layout.name == "Sheet A";
            });
        const auto exportedSheetB = std::find_if(
            exportedData.layouts.begin(), exportedData.layouts.end(),
            [](const DRW_Layout& layout) {
                return layout.name == "Sheet B";
            });
        const bool exportedUcsGraphClosed =
            exportedData.ucsList.size() == 2u
            && exportedSheetUcs != exportedData.ucsList.end()
            && exportedSheetUcs->handle != 0x8u
            && exportedBaseUcs != exportedData.ucsList.end()
            && exportedBaseUcs->name == "Base_UCS"
            && exportedSheetA != exportedData.layouts.end()
            && exportedSheetA->namedUcsHandle.ref
                == exportedSheetUcs->handle
            && exportedSheetA->baseUcsHandle.ref == 0x702u
            && exportedSheetA->orthoViewType == 1
            && exportedSheetB != exportedData.layouts.end()
            && exportedSheetB->orthoViewType == 2
            && exportedSheetB->baseUcsHandle.ref == 0;
        const std::string ucsGraphLabel = std::string("exported ")
            + target.second
            + " retains named/base UCS links and the implicit WORLD base";
        t.expect(exportedUcsGraphClosed, ucsGraphLabel.c_str());
        const auto exportedUcsVport = std::find_if(
            exportedData.VPorts.begin(), exportedData.VPorts.end(),
            [](const DRW_Vport& vport) {
                return vport.namedUcsHandle != 0;
            });
        const auto exportedUcsView = std::find_if(
            exportedData.views.begin(), exportedData.views.end(),
            [](const DRW_View& view) {
                return view.name == "UCS_REF_VIEW";
            });
        const bool exportedTableUcsEdgesClosed =
            exportedSheetUcs != exportedData.ucsList.end()
            && exportedBaseUcs != exportedData.ucsList.end()
            && exportedUcsVport != exportedData.VPorts.end()
            && exportedUcsVport->namedUcsHandle
                == exportedSheetUcs->handle
            && exportedUcsVport->namedUcsHandle != 0x8u
            && exportedUcsVport->baseUcsHandle
                == exportedBaseUcs->handle
            && exportedUcsVport->ucsOrthoType == 1
            && exportedUcsView != exportedData.views.end()
            && exportedUcsView->hasUCS
            && exportedUcsView->namedUCS_ID == exportedSheetUcs->handle
            && exportedUcsView->namedUCS_ID != 0x8u
            && exportedUcsView->baseUCS_ID == exportedBaseUcs->handle
            && exportedUcsView->ucsOrthoType == 1;
        if (!exportedTableUcsEdgesClosed) {
            std::cerr << "VPORT/VIEW UCS remap diagnostic "
                      << target.second << " binary=" << binary
                      << " UCS="
                      << (exportedSheetUcs == exportedData.ucsList.end()
                              ? 0u : exportedSheetUcs->handle)
                      << "/"
                      << (exportedBaseUcs == exportedData.ucsList.end()
                              ? 0u : exportedBaseUcs->handle)
                      << " VPORT="
                      << (exportedUcsVport == exportedData.VPorts.end()
                              ? std::string("missing")
                              : std::to_string(exportedUcsVport->namedUcsHandle)
                                    + "/" + std::to_string(exportedUcsVport->baseUcsHandle)
                                    + "/" + std::to_string(exportedUcsVport->ucsOrthoType))
                      << " VIEW="
                      << (exportedUcsView == exportedData.views.end()
                              ? std::string("missing")
                              : std::to_string(exportedUcsView->namedUCS_ID)
                                    + "/" + std::to_string(exportedUcsView->baseUCS_ID)
                                    + "/" + std::to_string(exportedUcsView->ucsOrthoType)
                                    + "/" + std::to_string(exportedUcsView->hasUCS))
                      << '\n';
        }
        const std::string tableUcsEdgeLabel = std::string("exported ")
            + target.second
            + " remaps VPORT/VIEW UCS links with their UCS records";
        t.expect(exportedTableUcsEdgesClosed,
                 tableUcsEdgeLabel.c_str());
        const auto* exportedSheetViewport =
            exportedSheetA == exportedData.layouts.end() ? nullptr
                : dynamic_cast<const DRW_Viewport*>(findEntity(
                    exportedData,
                    exportedSheetA->lastActiveViewportHandle.ref));
        const auto* exportedClipBoundary =
            exportedSheetViewport == nullptr ? nullptr
                : dynamic_cast<const DRW_Circle*>(findEntity(
                    exportedData,
                    exportedSheetViewport->clipBoundaryHandle));
        const bool frozenLayerTargetClosed =
            exportedSheetViewport != nullptr
            && exportedSheetViewport->frozenLayerHandles.size() == 1u
            && std::any_of(exportedData.layers.begin(),
                exportedData.layers.end(),
                [exportedSheetViewport](const DRW_Layer& layer) {
                    return layer.name == "FROZEN_TARGET"
                        && layer.handle
                            == exportedSheetViewport->frozenLayerHandles.front();
                });
        const bool viewportUcsTargetsClosed =
            exportedSheetViewport != nullptr
            && exportedSheetUcs != exportedData.ucsList.end()
            && exportedBaseUcs != exportedData.ucsList.end()
            && exportedSheetViewport->namedUcsHandle
                == exportedSheetUcs->handle
            && exportedSheetViewport->baseUcsHandle
                == exportedBaseUcs->handle
            && exportedSheetViewport->ucsOrthographicType == 1;
        const auto* exportedSheetBViewport =
            exportedSheetB == exportedData.layouts.end() ? nullptr
                : dynamic_cast<const DRW_Viewport*>(findEntity(
                    exportedData,
                    exportedSheetB->lastActiveViewportHandle.ref));
        const bool implicitWorldBaseClosed =
            exportedSheetBViewport != nullptr
            && exportedSheetBViewport->ucsOrthographicType == 2
            && exportedSheetBViewport->baseUcsHandle == 0;
        const bool clipBoundaryTargetClosed =
            exportedSheetViewport != nullptr
            && exportedClipBoundary != nullptr
            && exportedClipBoundary->handle
                == exportedSheetViewport->clipBoundaryHandle
            && exportedSheetA != exportedData.layouts.end()
            && exportedClipBoundary->parentHandle
                == exportedSheetA->paperSpaceBlockRecordHandle.ref
            && (exportedSheetViewport->statusFlags & 0x10000) != 0;
        const std::string viewportEdgesLabel =
            std::string("exported ") + target.second
            + " VIEWPORT target closure";
        t.expect(frozenLayerTargetClosed,
                 (viewportEdgesLabel + ": frozen layer").c_str());
        t.expect(viewportUcsTargetsClosed && implicitWorldBaseClosed,
                 (viewportEdgesLabel
                  + ": named/base UCS and implicit WORLD base").c_str());
        t.expect(clipBoundaryTargetClosed,
                 (viewportEdgesLabel + ": clipping entity").c_str());
        t.expect(ucsTableRecordsOmitGroup345(exportedPath, binary, 2u),
                 "UCS table writer omits the undocumented group 345");
    }

    void collisionAndOutputControls() {
        // Force source identities through fixed DXF structural handles: the
        // layout dictionary collides with BLOCK (*Paper_Space), one LAYOUT
        // collides with BLOCK (*Model_Space), and the named UCS collides with
        // fixed handle 8. Its LAYOUT, VIEWPORT, VPORT, and VIEW references
        // must all follow the same identity remap. Re-import per target because
        // successful writes assign output handles in-place.
        const auto applyCollisionRemap = [this](dx_data& source) {
            auto sourceLayoutDictionary = std::find_if(
                source.dictionaries.begin(), source.dictionaries.end(),
                [](const DRW_Dictionary& dictionary) {
                    return dictionary.handle == 0x500u;
                });
            auto sourceLayoutEntry = std::find_if(
                source.namedObjectDictionary.m_entries.begin(),
                source.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_LAYOUT";
                });
            auto sourceSheetA = std::find_if(
                source.layouts.begin(), source.layouts.end(),
                [](const DRW_Layout& layout) {
                    return layout.name == "Sheet A";
                });
            auto sourceBlockRecord = std::find_if(
                source.blockRecords.begin(), source.blockRecords.end(),
                [](const DRW_Block_Record& record) {
                    return record.handle == 0x601u;
                });
            auto sourceSheetUcs = std::find_if(
                source.ucsList.begin(), source.ucsList.end(),
                [](const DRW_UCS& ucs) { return ucs.name == "Sheet_UCS"; });
            auto* sourceViewport = dynamic_cast<DRW_Viewport*>(
                const_cast<DRW_Entity*>(findEntity(source, 0x700u)));
            auto sourceUcsVport = std::find_if(
                source.VPorts.begin(), source.VPorts.end(),
                [](const DRW_Vport& vport) {
                    return vport.name == "UCS_REF_VPORT";
                });
            auto sourceUcsView = std::find_if(
                source.views.begin(), source.views.end(),
                [](const DRW_View& view) {
                    return view.name == "UCS_REF_VIEW";
                });
            const bool found = sourceLayoutDictionary != source.dictionaries.end()
                && sourceLayoutEntry
                    != source.namedObjectDictionary.m_entries.end()
                && sourceSheetA != source.layouts.end()
                && sourceBlockRecord != source.blockRecords.end()
                && sourceSheetUcs != source.ucsList.end()
                && sourceViewport != nullptr
                && sourceUcsVport != source.VPorts.end()
                && sourceUcsView != source.views.end();
            t.expect(found,
                     "generated layout/UCS remap collision source objects are present");
            if (!found)
                return;
            sourceLayoutDictionary->handle = 0x1Cu;
            sourceLayoutEntry->m_handle = 0x1Cu;
            sourceSheetA->handle = 0x20u;
            sourceLayoutDictionary->m_entries.front().m_handle = 0x20u;
            sourceSheetUcs->handle = 0x8u;
            sourceSheetA->namedUcsHandle.ref = 0x8u;
            sourceViewport->namedUcsHandle = 0x8u;
            sourceUcsVport->namedUcsHandle = 0x8u;
            sourceUcsView->namedUCS_ID = 0x8u;
            for (DRW_Layout& layout : source.layouts)
                layout.parentHandle = 0x1Cu;
            sourceBlockRecord->layoutHandle = 0x20u;
        };
        const std::array<std::pair<DRW::Version, const char*>, 5>
            layoutOutputVersions{{
                {DRW::AC1015, "AC1015"}, {DRW::AC1018, "AC1018"},
                {DRW::AC1021, "AC1021"}, {DRW::AC1024, "AC1024"},
                {DRW::AC1027, "AC1027"}
            }};
        for (const auto& target : layoutOutputVersions) {
            dx_data exportSource;
            dx_iface sourceReader;
            const bool sourceRead = sourceReader.fileImport(
                path.string(), &exportSource, false);
            t.expect(sourceRead,
                     "reusable generated LAYOUT source imports for each version target");
            if (!sourceRead)
                continue;
            for (DRW_Layout& layout : exportSource.layouts) {
                layout.shadePlotHandle.ref = 0;
            }
            t.expect(addTypedRootDictionary(exportSource),
                     "versioned graph source contains a typed unrelated root dictionary graph");
            applyCollisionRemap(exportSource);
            if (target.first == DRW::AC1015) {
                // Model an R13/R14 forward-only source, then supply only the
                // projected identities to this generated R2000 DXF control.
                // This does not admit legacy DWG output through its gates.
                std::map<std::uint32_t, const DRW_Layout*> layouts;
                std::map<std::uint32_t, const DRW_Block_Record*> records;
                for (const DRW_Layout& layout : exportSource.layouts)
                    layouts.emplace(layout.handle, &layout);
                for (DRW_Block_Record& record : exportSource.blockRecords) {
                    record.layoutHandle = 0u;
                    records.emplace(record.handle, &record);
                }
                std::vector<dx_layout_associations::BlockRecordProjection> projected;
                std::string failure;
                const bool projectedOk =
                    dx_layout_associations::projectLegacyToR2000(
                        layouts, records, DRW::AC1015, projected, failure);
                t.expect(projectedOk && projected.size() == records.size()
                             && std::all_of(exportSource.blockRecords.begin(),
                                 exportSource.blockRecords.end(),
                                 [](const DRW_Block_Record& record) {
                                     return record.layoutHandle == 0u;
                                 }),
                         "forward-only graph projects without mutating source records");
                if (!projectedOk)
                    continue;
                for (DRW_Block_Record& record : exportSource.blockRecords) {
                    const auto identity = std::find_if(projected.begin(), projected.end(),
                        [&record](const auto& value) {
                            return value.handle == record.handle;
                        });
                    if (identity != projected.end())
                        record.layoutHandle = identity->layoutHandle;
                }
            }
            const std::string outputName = std::string("layout-graph-export-")
                + target.second + (binary ? "-binary.dxf" : "-ascii.dxf");
            const auto exportedPath = directory / outputName;
            dx_iface exporter;
            const bool exported = exporter.fileExport(
                exportedPath.string(), target.first, binary, &exportSource,
                false, true);
            const std::string exportLabel =
                std::string("validated NOD/LAYOUT graph exports for ")
                + target.second;
            t.expect(exported, exportLabel.c_str());
            if (!exported)
                continue;
            if (target.first == DRW::AC1015) {
                bool physical = true;
                std::map<std::uint32_t, std::uint32_t> blockToLayout;
                std::map<std::uint32_t, std::uint32_t> layoutToBlock;
                try {
                    const auto wire = independentLayoutWire::attdefWireTags(
                        exportedPath, binary);
                    for (std::size_t i = 0; i < wire.size();) {
                        if (wire[i].code != 0) { ++i; continue; }
                        const std::string type = wire[i].text;
                        std::size_t end = i + 1u;
                        while (end < wire.size() && wire[end].code != 0) ++end;
                        if (type == "BLOCK_RECORD" || type == "LAYOUT") {
                            std::uint32_t handle = 0u, link = 0u;
                            unsigned handles = 0u, links = 0u;
                            bool layoutSubclass = false;
                            for (std::size_t j = i + 1u; j < end; ++j) {
                                const auto& tag = wire[j];
                                if (tag.code == 100 && tag.text == "AcDbLayout")
                                    layoutSubclass = true;
                                if (tag.code == 5) {
                                    handle = static_cast<std::uint32_t>(std::stoul(tag.text, nullptr, 16));
                                    ++handles;
                                } else if ((type == "BLOCK_RECORD" && tag.code == 340)
                                           || (type == "LAYOUT" && layoutSubclass && tag.code == 330)) {
                                    link = static_cast<std::uint32_t>(std::stoul(tag.text, nullptr, 16));
                                    ++links;
                                }
                            }
                            auto& graph = type == "BLOCK_RECORD" ? blockToLayout : layoutToBlock;
                            if (handles != 1u || links != 1u || !handle || !link
                                || !graph.emplace(handle, link).second)
                                physical = false;
                        }
                        i = end;
                    }
                } catch (const std::exception&) { physical = false; }
                physical = physical && blockToLayout.size() == 3u
                    && layoutToBlock.size() == 3u;
                for (const auto& edge : blockToLayout) {
                    const auto reciprocal = layoutToBlock.find(edge.second);
                    physical = physical && reciprocal != layoutToBlock.end()
                        && reciprocal->second == edge.first;
                }
                t.expect(physical,
                    "independent wire walk finds physical reciprocal R2000 layout links");
            }
            dx_data exportedData;
            dx_iface imported;
            const std::string importLabel = std::string("exported ")
                + target.second + " layout graph reads back through the adapter";
            t.expect(imported.fileImport(exportedPath.string(), &exportedData,
                                        false), importLabel.c_str());
            const auto layoutClasses = std::count_if(
                exportedData.dxfClasses.begin(), exportedData.dxfClasses.end(),
                [](const DRW_Class& cls) {
                    return cls.recName == "LAYOUT" && cls.className == "AcDbLayout"
                        && cls.appName == "ObjectDBX Classes" && cls.proxyFlag == 0
                        && cls.wasaProxyFlag == 0 && cls.entityFlag == 0;
                });
            const auto layoutClass = std::find_if(
                exportedData.dxfClasses.begin(), exportedData.dxfClasses.end(),
                [](const DRW_Class& cls) { return cls.recName == "LAYOUT"; });
            t.expect(layoutClasses == 1 && layoutClass != exportedData.dxfClasses.end()
                         && (target.first == DRW::AC1015
                             || layoutClass->instanceCount == 3),
                     "emitted layout graph has one default LAYOUT CLASS with the target instance count");
            verifyLayoutClassOutput(target, exportSource, exporter);
            const auto rootLayout = std::find_if(
                exportedData.namedObjectDictionary.m_entries.begin(),
                exportedData.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_LAYOUT";
                });
            const std::size_t rootLayoutEntryCount =
                static_cast<std::size_t>(std::count_if(
                    exportedData.namedObjectDictionary.m_entries.begin(),
                    exportedData.namedObjectDictionary.m_entries.end(),
                    [](const DRW_Dictionary::Entry& entry) {
                        return entry.m_name == "ACAD_LAYOUT";
                    }));
            const auto rootCustomDictionary = std::find_if(
                exportedData.namedObjectDictionary.m_entries.begin(),
                exportedData.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "CUSTOM_TYPED";
                });
            const DRW_Dictionary* exportedCustomDictionary = nullptr;
            if (rootCustomDictionary
                != exportedData.namedObjectDictionary.m_entries.end()) {
                for (const DRW_Dictionary& dictionary :
                     exportedData.dictionaries) {
                    if (dictionary.handle == rootCustomDictionary->m_handle) {
                        exportedCustomDictionary = &dictionary;
                        break;
                    }
                }
            }
            const DRW_Dictionary* exportedDictionary = nullptr;
            if (rootLayout
                != exportedData.namedObjectDictionary.m_entries.end()) {
                for (const DRW_Dictionary& dictionary :
                     exportedData.dictionaries) {
                    if (dictionary.handle == rootLayout->m_handle) {
                        exportedDictionary = &dictionary;
                        break;
                    }
                }
            }
            bool exportedGraphClosed = exportedData.hasNamedObjectDictionary
                && exportedData.layouts.size() == 3u
                && exportedData.blockRecords.size() == 3u
                && rootLayout
                    != exportedData.namedObjectDictionary.m_entries.end()
                && rootLayoutEntryCount == 1u
                && exportedDictionary != nullptr
                && exportedDictionary->parentHandle
                    == exportedData.namedObjectDictionary.handle;
            for (const DRW_Layout& layout : exportedData.layouts) {
                const auto record = std::find_if(
                    exportedData.blockRecords.begin(),
                    exportedData.blockRecords.end(),
                    [&layout](const DRW_Block_Record& candidate) {
                        return candidate.handle
                            == layout.paperSpaceBlockRecordHandle.ref;
                    });
                std::size_t matchingLayoutEntries = 0u;
                if (exportedDictionary != nullptr) {
                    matchingLayoutEntries = static_cast<std::size_t>(
                        std::count_if(
                        exportedDictionary->m_entries.begin(),
                        exportedDictionary->m_entries.end(),
                        [&layout](const DRW_Dictionary::Entry& candidate) {
                            return candidate.m_name == layout.name
                                && candidate.m_handle == layout.handle;
                        }));
                }
                exportedGraphClosed = exportedGraphClosed
                    && exportedDictionary != nullptr
                    && layout.parentHandle == exportedDictionary->handle
                    && record != exportedData.blockRecords.end()
                    && record->layoutHandle == layout.handle
                    && matchingLayoutEntries == 1u;
            }
            const std::string closureLabel = std::string("exported ")
                + target.second
                + " layout dictionary and reciprocal block links close after remapping";
            t.expect(exportedGraphClosed, closureLabel.c_str());

            verifyLayoutGraphReadback(target, exportedPath, exportedData,
                rootLayout, rootCustomDictionary, exportedDictionary,
                exportedCustomDictionary);
        }
    }

    bool addTypedRootDictionary(dx_data& data) {
        if (!data.hasNamedObjectDictionary
            || data.namedObjectDictionary.handle == 0
            || data.namedObjectDictionary.handle == DRW::NoHandle)
            return false;
        DRW_Dictionary child;
        child.handle = 0x720u;
        child.parentHandle = data.namedObjectDictionary.handle;
        child.cloning = 1;
        child.m_entries.push_back({"CUSTOM_RECORD", 0x721u});
        DRW_XRecord record;
        record.handle = 0x721u;
        record.parentHandle = child.handle;
        record.m_dataEntries.emplace_back(
            1, UTF8STRING("typed-nod-root-payload"));
        data.xRecords.push_back(std::move(record));
        DRW_Dictionary::Entry entry;
        entry.m_name = "CUSTOM_TYPED";
        entry.m_handle = child.handle;
        data.namedObjectDictionary.m_entries.push_back(entry);
        data.dictionaries.push_back(std::move(child));
        return true;
    }

    void expectRejectedWithoutPublication(const char* label,
                                          DRW::Version targetVersion) {
        {
            std::ofstream sentinel(rejectedOutput,
                                   std::ios::binary | std::ios::trunc);
            sentinel << "layout-graph-sentinel";
        }
        dx_iface exporter;
        const bool exported = exporter.fileExport(
            rejectedOutput.string(), targetVersion, binary, &adapterData, false);
        std::ifstream preserved(rejectedOutput, std::ios::binary);
        const std::string contents(
            (std::istreambuf_iterator<char>(preserved)),
            std::istreambuf_iterator<char>());
        t.expect(!exported && contents == "layout-graph-sentinel", label);
    }

    const DRW_Entity* findEntity(const dx_data& source,
                                 std::uint32_t handle) const {
        const DRW_Entity* found = nullptr;
        std::size_t matches = 0;
        const auto inspect = [handle, &found, &matches](
                                 const std::list<DRW_Entity*>& entities) {
            for (const DRW_Entity* entity : entities) {
                if (entity != nullptr && entity->handle == handle) {
                    found = entity;
                    ++matches;
                }
            }
        };
        if (source.mBlock != nullptr)
            inspect(source.mBlock->ent);
        for (const dx_ifaceBlock* block : source.blocks) {
            if (block != nullptr)
                inspect(block->ent);
        }
        return matches == 1 ? found : nullptr;
    }
};

void testLayoutGraphReadContract(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-layout-graph-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary LAYOUT graph directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            // Research tools can inspect the generated output before deleting
            // the scratch directory. Ordinary test runs always clean up.
            if (std::getenv("LIBDXFRW_KEEP_LAYOUT_GRAPH_CONTROL")) {
                std::cerr << "saved layout graph controls: " << path << '\n';
                return;
            }
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};
    for (const bool binary : {false, true}) {
        LayoutGraphReadProfile profile(t, directory, binary);
        if (!profile.readSourceControls())
            continue;
        profile.writerClosureControls();
        profile.collisionAndOutputControls();
    }
}

void testLayoutShadePlotClosure(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-layout-shade-plot-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary LAYOUT shade-plot directory is available");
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
        for (const int shadeMode : {4, 5}) {
          for (const char* sourceTargetHandle : {"703", "1C"}) {
            const bool collidingHandle = std::string(sourceTargetHandle) == "1C";
            const std::string encoding = binary ? "binary" : "ascii";
            const std::string suffix = collidingHandle ? "-collision" : "";
            const auto input = directory
                / ("layout-shade-source-" + encoding + "-mode-"
                   + std::to_string(shadeMode) + suffix + ".dxf");
            t.expect(writeLayoutGraphControl(input, binary, true,
                                             sourceTargetHandle, shadeMode),
                     "generated LAYOUT typed shade-target graph is complete");

            dx_data source;
            dx_iface adapter;
            const bool imported = adapter.fileImport(input.string(), &source,
                                                      false);
            const std::uint32_t sourceTarget = static_cast<std::uint32_t>(
                std::stoul(sourceTargetHandle, nullptr, 16));
            const auto sourceSheet = std::find_if(
                source.layouts.begin(), source.layouts.end(),
                [](const DRW_Layout& layout) {
                    return layout.name == "Sheet A";
                });
            const bool typedSourceRetained = shadeMode == 4
                ? source.visualStyles.size() == 1u
                    && source.rawVisualStyleObjects.size() == 1u
                    && source.visualStyles.front().handle == sourceTarget
                : source.renderSettings.size() == 1u
                    && source.rawRenderSettingsObjects.size() == 1u
                    && source.renderSettings.front().handle == sourceTarget
                    && source.renderSettings.front().m_kind
                        == DRW_RenderSettings::RapidRT;
            const bool sourceClosed = imported && source.hasNamedObjectDictionary
                && typedSourceRetained
                && sourceSheet != source.layouts.end()
                && sourceSheet->shadePlotMode == shadeMode
                && sourceSheet->shadePlotHandle.ref == sourceTarget;
            t.expect(sourceClosed,
                     std::string(encoding + " LAYOUT mode "
                         + std::to_string(shadeMode)
                         + " retains its typed rooted shade target").c_str());
            if (!sourceClosed)
                continue;

            const auto output = directory
                / ("layout-shade-output-" + encoding + "-mode-"
                   + std::to_string(shadeMode) + suffix + ".dxf");
            const bool exported = adapter.fileExport(
                output.string(), DRW::AC1027, binary, &source, false);
            dx_data readback;
            dx_iface verifier;
            const bool verified = exported
                && verifier.fileImport(output.string(), &readback, false);
            const auto readbackSheet = std::find_if(
                readback.layouts.begin(), readback.layouts.end(),
                [](const DRW_Layout& layout) {
                    return layout.name == "Sheet A";
                });
            const std::uint32_t emittedTarget = shadeMode == 4
                ? (readback.visualStyles.empty()
                    ? 0u : readback.visualStyles.front().handle)
                : (readback.renderSettings.empty()
                    ? 0u : readback.renderSettings.front().handle);
            const bool emittedTypeRetained = shadeMode == 4
                ? readback.visualStyles.size() == 1u
                    && readback.rawVisualStyleObjects.size() == 1u
                : readback.renderSettings.size() == 1u
                    && readback.rawRenderSettingsObjects.size() == 1u
                    && readback.renderSettings.front().m_kind
                        == DRW_RenderSettings::RapidRT;
            const bool remappedGraphClosed = verified && emittedTypeRetained
                && readbackSheet != readback.layouts.end()
                && readbackSheet->shadePlotMode == shadeMode
                && readbackSheet->shadePlotHandle.ref == emittedTarget
                && emittedTarget != 0
                && (!collidingHandle || emittedTarget != sourceTarget);
            if(!remappedGraphClosed) {
                std::cerr<<"LAYOUT shade graph: encoding="<<encoding<<" mode="<<shadeMode<<" source="<<sourceTargetHandle
                    <<" exported="<<exported<<" verified="<<verified<<" typed="<<emittedTypeRetained<<" target="<<emittedTarget
                    <<" layouts="<<readback.layouts.size()<<" render="<<readback.renderSettings.size()<<" raw-render="<<readback.rawRenderSettingsObjects.size();
                if(readbackSheet!=readback.layouts.end())std::cerr<<" sheet-mode="<<readbackSheet->shadePlotMode<<" sheet-target="<<readbackSheet->shadePlotHandle.ref;
                std::cerr<<'\n';
            }
            t.expect(remappedGraphClosed,
                     std::string(encoding + " LAYOUT mode "
                         + std::to_string(shadeMode)
                         + " target remains typed and remapped through export").c_str());

            if (!verified)
                continue;
            auto outputSheet = std::find_if(
                source.layouts.begin(), source.layouts.end(),
                [](const DRW_Layout& layout) {
                    return layout.name == "Sheet A";
                });
            const auto rejectedWithoutPublication = [&]() {
                {
                    std::ofstream sentinel(output,
                                           std::ios::binary | std::ios::trunc);
                    sentinel << "layout-shade-sentinel";
                }
                const bool wrote = adapter.fileExport(
                    output.string(), DRW::AC1027, binary, &source, false);
                std::ifstream preserved(output, std::ios::binary);
                const std::string bytes(
                    (std::istreambuf_iterator<char>(preserved)),
                    std::istreambuf_iterator<char>());
                return !wrote && bytes == "layout-shade-sentinel";
            };
            const int originalMode = outputSheet->shadePlotMode;
            const std::uint32_t originalHandle =
                outputSheet->shadePlotHandle.ref;
            const auto expectRejectedShade = [&](const char* label,
                                                  int mode,
                                                  std::uint32_t handle) {
                outputSheet->shadePlotMode = mode;
                outputSheet->shadePlotHandle.ref = handle;
                const bool rejected = rejectedWithoutPublication();
                outputSheet->shadePlotMode = originalMode;
                outputSheet->shadePlotHandle.ref = originalHandle;
                t.expect(rejected, label);
            };
            expectRejectedShade(
                "LAYOUT mode 0 rejects a non-null code-333 handle atomically",
                0, originalHandle);
            expectRejectedShade(
                "LAYOUT modern shade mode rejects a null code-333 handle atomically",
                shadeMode, 0);
            expectRejectedShade(
                "LAYOUT shade mode rejects a dangling code-333 target atomically",
                shadeMode, 0x777u);
            expectRejectedShade(
                "LAYOUT shade mode rejects a UCS handle as a wrong target type",
                shadeMode, 0x701u);
            expectRejectedShade(
                "LAYOUT shade mode rejects a target of the other shade class",
                shadeMode == 4 ? 5 : 4, originalHandle);
            expectRejectedShade(
                "LAYOUT shade-plot mode outside the target enum is rejected atomically",
                6, 0);
          }
        }
    }
}

void testLayoutObjectsAllocationRetry(TestContext& t) {
    class LayoutObjectsWriter final : public dx_iface {
    public:
        bool inject{false};
        long offset{0L};
        long remaining{-1L};

        void writeObjects() override {
            objectsCallbackReached = true;
            if (!inject) {
                dx_iface::writeObjects();
                return;
            }
            materialAllocationCountdown = offset;
            dx_iface::writeObjects();
            remaining = materialAllocationCountdown;
            materialAllocationCountdown = -1L;
        }

        bool objectsCallbackReached{false};
    };

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-layout-objects-allocation-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary LAYOUT OBJECTS allocation directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{directory};

    const auto graphMatches = [](const dx_data& data) {
        const auto layout = std::find_if(data.layouts.begin(), data.layouts.end(),
            [](const DRW_Layout& value) { return value.name == "Sheet A"; });
        if (layout == data.layouts.end() || layout->shadePlotMode != 5
            || data.renderSettings.size() != 1u
            || data.rawRenderSettingsObjects.size() != 1u)
            return false;
        const DRW_RenderSettings& settings = data.renderSettings.front();
        const bool matches = settings.m_kind == DRW_RenderSettings::RapidRT
            && settings.handle == layout->shadePlotHandle.ref
            && data.rawRenderSettingsObjects.front().handle == settings.handle;
        return matches;
    };

    const DRW::Version outputVersions[] = {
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
    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
      for (const DRW::Version version : outputVersions) {
        const auto input = directory / ("source-" + encoding + "-"
            + versionName(version) + ".dxf");
        const auto output = directory / ("destination-" + encoding + "-"
            + versionName(version) + ".dxf");
        if (!writeLayoutGraphControl(input, binary, true, "703", 5,
                                     false, false, 0x0Fu, versionName(version))) {
            t.expect(false, "generated revision-matched LAYOUT/RapidRT source graph is complete");
            continue;
        }
        const auto importGraph = [&](LayoutObjectsWriter& adapter,
                                     dx_data& data) {
            if (!adapter.fileImport(input.string(), &data, false)
                || data.sourceVersion != version
                || !graphMatches(data))
                return false;
            adapter.cData = &data;
            adapter.currentBlock = data.mBlock;
            return true;
        };
        constexpr long probe = 1000000L;
        long allocationCount = 0L;
        {
            dx_data data;
            LayoutObjectsWriter adapter;
            const bool imported = importGraph(adapter, data);
            adapter.inject = true;
            adapter.offset = probe;
            const bool written = imported && adapter.fileExport(
                output.string(), version, binary, &data, false);
            materialAllocationCountdown = -1L;
            if (!written || !adapter.objectsCallbackReached) {
                std::cerr << "LAYOUT/RapidRT calibration stopped before allocation sweep: target="
                          << versionName(version) << " source="
                          << versionName(data.sourceVersion) << " imported="
                          << imported << " wrote=" << written
                          << " objectsCallback=" << adapter.objectsCallbackReached
                          << '\n';
            }
            if (written && adapter.objectsCallbackReached
                && adapter.remaining > 0L && adapter.remaining < probe)
                allocationCount = probe - adapter.remaining;
        }

        bool allFailuresRolledBack = allocationCount > 0L;
        bool allRetriesReadBack = allocationCount > 0L;
        long injectedFailures = 0L;
        for (long offset = 0L; offset < allocationCount; ++offset) {
            const std::string sentinel = "LAYOUT OBJECTS allocation sentinel\n";
            {
                std::ofstream seed(output, std::ios::binary | std::ios::trunc);
                seed << sentinel;
                if (!seed) {
                    allFailuresRolledBack = false;
                    allRetriesReadBack = false;
                    break;
                }
            }

            dx_data data;
            LayoutObjectsWriter adapter;
            const bool imported = importGraph(adapter, data);
            adapter.inject = true;
            adapter.offset = offset;
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool failed = imported && !adapter.fileExport(
                output.string(), version, binary, &data, false);
            materialAllocationCountdown = -1L;
            const bool rolledBack = failed && adapter.objectsCallbackReached
                && materialFailedAllocations == failuresBefore + 1u
                && [&]() {
                    std::ifstream file(output, std::ios::binary);
                    const std::string bytes{
                        std::istreambuf_iterator<char>(file), {}};
                    return bytes == sentinel;
                }()
                && graphMatches(data);
            allFailuresRolledBack = allFailuresRolledBack && rolledBack;
            if (rolledBack)
                ++injectedFailures;

            adapter.inject = false;
            adapter.objectsCallbackReached = false;
            const bool retried = rolledBack && adapter.fileExport(
                output.string(), version, binary, &data, false);
            dx_data readback;
            dx_iface reader;
            const bool read = retried && adapter.objectsCallbackReached
                && reader.fileImport(output.string(), &readback, false)
                && graphMatches(readback);
            allRetriesReadBack = allRetriesReadBack && read;
        }
        t.expect(allFailuresRolledBack && injectedFailures == allocationCount,
                 binary
                     ? "versioned binary LAYOUT/RapidRT allocation sweep rolls back every measured offset"
                     : "versioned ASCII LAYOUT/RapidRT allocation sweep rolls back every measured offset");
        t.expect(allRetriesReadBack,
                 binary
                     ? "versioned binary LAYOUT/RapidRT allocation sweep retries with graph readback"
                     : "versioned ASCII LAYOUT/RapidRT allocation sweep retries with graph readback");
        std::cout << "LAYOUT/RapidRT " << versionName(version) << ' '
                  << encoding << ": allocations="
                  << allocationCount << ", rollback/retry/readback="
                  << (allFailuresRolledBack && allRetriesReadBack ? "PASS" : "FAIL")
                  << '\n';
      }
    }
}
}
