namespace {
void testDwgViewportProjection(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-dwg-viewport-projection-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary DWG VIEWPORT projection directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};
    const auto findEntity = [](dx_data& data, std::uint32_t handle)
            -> DRW_Entity* {
        const auto inspect = [handle](dx_ifaceBlock* block)
                -> DRW_Entity* {
            if (block == nullptr) return nullptr;
            const auto found = std::find_if(block->ent.begin(), block->ent.end(),
                [handle](const DRW_Entity* entity) {
                    return entity != nullptr && entity->handle == handle;
                });
            return found == block->ent.end() ? nullptr : *found;
        };
        if (DRW_Entity* entity = inspect(data.mBlock)) return entity;
        for (dx_ifaceBlock* block : data.blocks)
            if (DRW_Entity* entity = inspect(block)) return entity;
        return nullptr;
    };
    const auto collectViewports = [](const dx_data& data) {
        std::vector<const DRW_Viewport*> viewports;
        const auto collect = [&viewports](const dx_ifaceBlock* block) {
            if (block == nullptr) return;
            for (const DRW_Entity* entity : block->ent) {
                const auto* viewport = dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport != nullptr) viewports.push_back(viewport);
            }
        };
        collect(data.mBlock);
        for (const dx_ifaceBlock* block : data.blocks) collect(block);
        return viewports;
    };
    const auto blockRecordHandle = [](const dx_data& data, const char* name) {
        const auto found = std::find_if(data.blockRecords.begin(),
            data.blockRecords.end(), [name](const DRW_Block_Record& record) {
                return record.name == name;
            });
        return found == data.blockRecords.end() ? std::uint32_t{0}
                                                 : found->handle;
    };
    const auto findLine = [](const dx_data& data, std::uint32_t owner,
                             double x) -> const DRW_Line* {
        const auto inspect = [owner, x](const dx_ifaceBlock* block)
                -> const DRW_Line* {
            if (block == nullptr) return nullptr;
            for (const DRW_Entity* entity : block->ent) {
                const auto* line = dynamic_cast<const DRW_Line*>(entity);
                if (line != nullptr && line->parentHandle == owner
                    && line->basePoint.x == x)
                    return line;
            }
            return nullptr;
        };
        if (const DRW_Line* line = inspect(data.mBlock)) return line;
        for (const dx_ifaceBlock* block : data.blocks)
            if (const DRW_Line* line = inspect(block)) return line;
        return nullptr;
    };
    const auto addViewport = [](dx_ifaceBlock* block, std::uint32_t handle,
                                std::uint32_t owner, DRW::Space space,
                                int status, int id) {
        if (block == nullptr) return false;
        DRW_Viewport* viewport = new DRW_Viewport();
        viewport->handle = handle;
        viewport->parentHandle = owner;
        viewport->space = space;
        viewport->vpstatus = status;
        viewport->vpID = id;
        viewport->centerPX = static_cast<double>(handle);
        viewport->centerPY = -static_cast<double>(handle);
        block->ent.push_back(viewport);
        return true;
    };
    const auto addLine = [](dx_ifaceBlock* block, std::uint32_t handle,
                            std::uint32_t owner, DRW::Space space,
                            double x) {
        if (block == nullptr) return false;
        DRW_Line* line = new DRW_Line();
        line->handle = handle;
        line->parentHandle = owner;
        line->space = space;
        line->layer = "0";
        line->basePoint = DRW_Coord(x, 0.0, 0.0);
        line->secPoint = DRW_Coord(x + 1.0, 1.0, 0.0);
        block->ent.push_back(line);
        return true;
    };

    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const auto input = directory / ("source-" + encoding + ".dxf");
        const auto output = directory / ("projected-" + encoding + ".dxf");
        const auto literalOutput = directory / ("literal-" + encoding + ".dxf");
        const auto reorderedListOutput = directory
            / ("projected-reordered-list-" + encoding + ".dxf");
        const auto subsetListOutput = directory
            / ("projected-subset-list-" + encoding + ".dxf");
        t.expect(writeLayoutGraphControl(input, binary),
                 "generated two-layout VIEWPORT source is complete");

        dx_data source;
        dx_iface importer;
        const bool imported = importer.fileImport(input.string(), &source, false);
        t.expect(imported && source.layouts.size() == 3u,
                 "generated multi-layout source imports before projection control");
        if (!imported || source.layouts.size() != 3u) continue;

        dx_data literalSource;
        dx_iface literalImporter;
        dx_data literalReadback;
        dx_iface literalExporter;
        dx_iface literalReader;
        const bool literalImported = literalImporter.fileImport(
            input.string(), &literalSource, false);
        for (DRW_Layout& layout : literalSource.layouts)
            layout.shadePlotHandle.ref = 0;
        const bool literalWritten = literalImported && literalExporter.fileExport(
            literalOutput.string(), DRW::AC1027, binary, &literalSource, false);
        const bool literalRead = literalWritten && literalReader.fileImport(
            literalOutput.string(), &literalReadback, false);
        const bool literalOk = literalImported && literalWritten && literalRead;
        const auto literalViewports = collectViewports(literalReadback);
        t.expect(literalOk && literalViewports.size() == 2u
                     && std::all_of(literalViewports.begin(),
                         literalViewports.end(), [](const DRW_Viewport* viewport) {
                             return viewport->vpstatus == -1
                                 && viewport->vpID == 1;
                         }),
                 "DXF-origin ASCII/binary VIEWPORT 68/69 values remain literal");

        auto* sourceA = dynamic_cast<DRW_Viewport*>(findEntity(source, 0x700u));
        auto* sourceB = dynamic_cast<DRW_Viewport*>(findEntity(source, 0x704u));
        if (sourceA != nullptr) {
            sourceA->centerPX = 700.0;
            sourceA->centerPY = -700.0;
        }
        if (sourceB != nullptr) {
            sourceB->centerPX = 704.0;
            sourceB->centerPY = -704.0;
        }
        for (DRW_Layout& layout : source.layouts)
            layout.shadePlotHandle.ref = 0;
        if (sourceA != nullptr) sourceA->vpstatus = sourceA->vpID = 0;
        if (sourceB != nullptr) sourceB->vpstatus = sourceB->vpID = 0;

        auto paperB = std::find_if(source.blocks.begin(), source.blocks.end(),
            [](const dx_ifaceBlock* block) {
                return block != nullptr && block->name == "*Paper_Space0";
            });
        const bool added = paperB != source.blocks.end()
            && addViewport(source.mBlock, 0x705u, DRW::NoHandle,
                           DRW::PaperSpace, 0, 0)
            && addLine(source.mBlock, 0x713u, 0x601u,
                       DRW::PaperSpace, 31.0)
            && addViewport(*paperB, 0x706u, 0x603u,
                           DRW::PaperSpace, 0, 0)
            && addLine(*paperB, 0x714u, 0x603u,
                       DRW::PaperSpace, 41.0)
            && addViewport(source.mBlock, 0x707u, 0x602u,
                           DRW::ModelSpace, -1, 37);
        t.expect(added,
                 "generated controls cover per-layout order, model space and following entities");
        if (!added) continue;
        auto* targetViewportA = dynamic_cast<DRW_Viewport*>(
            findEntity(source, 0x705u));
        if (sourceA != nullptr && targetViewportA != nullptr) {
            sourceA->layerOverrideReferences = {
                {335, targetViewportA->handle},
                {343, targetViewportA->handle},
                {344, targetViewportA->handle}};
        }
        t.expect(sourceA != nullptr && targetViewportA != nullptr
                     && sourceA->layerOverrideReferences.size() == 3u,
                 "generated VIEWPORT layer-override references have a retained VIEWPORT target");

        DRW_Block_Record ordinaryRecord;
        ordinaryRecord.handle = 0x604u;
        ordinaryRecord.parentHandle = 0x1u;
        ordinaryRecord.name = "Ordinary_Block";
        source.blockRecords.push_back(ordinaryRecord);
        dx_ifaceBlock* ordinaryBlock = new dx_ifaceBlock();
        ordinaryBlock->handle = 0x605u;
        ordinaryBlock->parentHandle = ordinaryRecord.handle;
        ordinaryBlock->name = ordinaryRecord.name;
        const bool ordinaryAdded = addViewport(
                ordinaryBlock, 0x708u, ordinaryRecord.handle,
                DRW::PaperSpace, -1, 37)
            && addLine(ordinaryBlock, 0x709u, ordinaryRecord.handle,
                       DRW::PaperSpace, 51.0);
        source.blocks.push_back(ordinaryBlock);
        t.expect(ordinaryAdded, "ordinary block controls are available");
        if (!ordinaryAdded) continue;

        source.sourceFormat = dx_source_format::DWG;
        const auto sheetALayout = std::find_if(
            source.layouts.begin(), source.layouts.end(),
            [](const DRW_Layout& layout) { return layout.name == "Sheet A"; });
        const auto sheetBLayout = std::find_if(
            source.layouts.begin(), source.layouts.end(),
            [](const DRW_Layout& layout) { return layout.name == "Sheet B"; });
        t.expect(sheetALayout != source.layouts.end()
                     && sheetBLayout != source.layouts.end(),
                 "generated DWG control has both paper-layout viewport lists");
        if (sheetALayout == source.layouts.end()
            || sheetBLayout == source.layouts.end())
            continue;
        // Exercise forward-only R13/R14 associations without relying on a
        // producer fixture; the external control separately binds real wire.
        const auto savedVersion = source.sourceVersion;
        std::vector<std::uint32_t> savedBacklinks;
        for (DRW_Block_Record& record : source.blockRecords) {
            savedBacklinks.push_back(record.layoutHandle);
            record.layoutHandle = 0u;
        }
        std::vector<std::pair<std::int32_t, std::vector<std::uint32_t>>> savedLists;
        for (DRW_Layout& layout : source.layouts) {
            savedLists.emplace_back(layout.viewportCount, layout.viewportHandles);
            layout.viewportCount = 0;
            layout.viewportHandles.clear();
        }
        dx_iface legacyProjection;
        std::size_t projectedCount = 0u;
        for (const auto version : {DRW::AC1012, DRW::AC1014}) {
            source.sourceVersion = version;
            t.expect(DxIfaceMaterialReferenceTestAccess::viewportProjection(
                         legacyProjection, source, projectedCount) && projectedCount == 4u,
                     "legacy DWG paper viewports use forward-only layout associations");
        }
        source.sourceVersion = DRW::AC1015;
        t.expect(!DxIfaceMaterialReferenceTestAccess::viewportProjection(
                     legacyProjection, source, projectedCount),
                 "R2000 DWG paper viewports still require reciprocal backlinks");
        source.sourceVersion = savedVersion;
        for (std::size_t i = 0; i < source.blockRecords.size(); ++i)
            source.blockRecords[i].layoutHandle = savedBacklinks[i];
        for (std::size_t i = 0; i < source.layouts.size(); ++i) {
            source.layouts[i].viewportCount = savedLists[i].first;
            source.layouts[i].viewportHandles = std::move(savedLists[i].second);
        }
        dx_iface exporter;
        if (sourceA != nullptr && !sourceA->layerOverrideReferences.empty()) {
            const auto savedReferences = sourceA->layerOverrideReferences;
            sourceA->layerOverrideReferences = {{335, 0x713u}};
            {
                std::ofstream sentinel(output,
                                       std::ios::binary | std::ios::trunc);
                sentinel << "VIEWPORT override target sentinel";
            }
            const bool invalidOverrideExported =
                exporter.fileExport(
                    output.string(), DRW::AC1027, binary, &source, false);
            std::ifstream preserved(output, std::ios::binary);
            const std::string preservedBytes(
                (std::istreambuf_iterator<char>(preserved)),
                std::istreambuf_iterator<char>());
            sourceA->layerOverrideReferences = savedReferences;
            t.expect(!invalidOverrideExported
                         && preservedBytes
                             == "VIEWPORT override target sentinel",
                     "VIEWPORT layer-override reference rejects a LINE target atomically");
        }
        // The DWG list is a source relationship, not a census of every
        // paper-space VIEWPORT that the DXF entity stream must preserve.
        // Keep Sheet A's list empty while its entity space has two viewports.
        sheetALayout->viewportHandles.clear();
        sheetALayout->viewportCount = 0;
        sheetBLayout->viewportHandles = {0x704u, 0x706u};
        sheetBLayout->viewportCount = 2;
        sheetALayout->lastActiveViewportHandle.ref = 0x705u;
        const auto expectInvalidViewportList = [
            &source, &output, &binary, &t](DRW_Layout& layout,
                                           std::vector<std::uint32_t> handles,
                                           std::int32_t count,
                                           const char* label) {
            const std::vector<std::uint32_t> savedHandles =
                layout.viewportHandles;
            const std::int32_t savedCount = layout.viewportCount;
            layout.viewportHandles = std::move(handles);
            layout.viewportCount = count;
            {
                std::ofstream sentinel(output,
                                       std::ios::binary | std::ios::trunc);
                sentinel << "DWG layout viewport-list sentinel";
            }
            dx_iface validator;
            const bool exported = validator.fileExport(
                output.string(), DRW::AC1027, binary, &source, false);
            std::ifstream preserved(output, std::ios::binary);
            const std::string bytes(
                (std::istreambuf_iterator<char>(preserved)),
                std::istreambuf_iterator<char>());
            layout.viewportHandles = savedHandles;
            layout.viewportCount = savedCount;
            t.expect(!exported
                         && bytes == "DWG layout viewport-list sentinel",
                     label);
        };
        const auto expectMissingTargetsWithoutRetainedViewports = [&]() {
            std::vector<std::pair<dx_ifaceBlock*,
                                  std::list<DRW_Entity*>>> savedEntities;
            const auto removePaperViewports = [&savedEntities](
                    dx_ifaceBlock* block) {
                if (block == nullptr)
                    return;
                savedEntities.emplace_back(block, block->ent);
                block->ent.remove_if([](const DRW_Entity* entity) {
                    return entity != nullptr
                        && entity->eType == DRW::VIEWPORT
                        && entity->space == DRW::PaperSpace;
                });
            };
            removePaperViewports(source.mBlock);
            for (dx_ifaceBlock* block : source.blocks)
                removePaperViewports(block);
            {
                std::ofstream sentinel(output,
                                       std::ios::binary | std::ios::trunc);
                sentinel << "DWG layout viewport-list sentinel";
            }
            dx_iface validator;
            const bool exported = validator.fileExport(
                output.string(), DRW::AC1027, binary, &source, false);
            for (auto& saved : savedEntities)
                saved.first->ent = std::move(saved.second);
            std::ifstream preserved(output, std::ios::binary);
            const std::string bytes(
                (std::istreambuf_iterator<char>(preserved)),
                std::istreambuf_iterator<char>());
            t.expect(!exported
                         && bytes == "DWG layout viewport-list sentinel",
                     "nonempty DWG LAYOUT viewport lists reject when no retained paper-space VIEWPORT exists");
        };
        expectInvalidViewportList(*sheetALayout, {0x700u, 0x705u}, 1,
            "DWG LAYOUT viewport count/vector mismatch is rejected atomically");
        expectInvalidViewportList(*sheetALayout, {0x700u, 0x777u}, 2,
            "DWG LAYOUT viewport list rejects a missing target atomically");
        expectInvalidViewportList(*sheetALayout, {0x700u, 0x710u}, 2,
            "DWG LAYOUT viewport list rejects a LINE target atomically");
        expectInvalidViewportList(*sheetALayout, {0x700u, 0x704u}, 2,
            "DWG LAYOUT viewport list rejects a cross-layout target atomically");
        expectInvalidViewportList(*sheetALayout, {0x700u, 0x700u}, 2,
            "DWG LAYOUT viewport list rejects duplicate targets atomically");
        expectMissingTargetsWithoutRetainedViewports();

        // An active viewport can be absent from the DWG counted list. DXF has
        // no corresponding list field, so preserve the complete owner-backed
        // entity set and serialize the distinct last-active group-331 edge.
        const std::vector<std::uint32_t> savedSheetAHandles =
            sheetALayout->viewportHandles;
        const std::int32_t savedSheetACount = sheetALayout->viewportCount;
        sheetALayout->viewportHandles = {0x700u};
        sheetALayout->viewportCount = 1;
        dx_iface subsetExporter;
        const bool subsetWritten = subsetExporter.fileExport(
            subsetListOutput.string(), DRW::AC1027, binary, &source, false);
        dx_data subsetReadback;
        dx_iface subsetReader;
        const bool subsetRead = subsetWritten && subsetReader.fileImport(
            subsetListOutput.string(), &subsetReadback, false);
        const auto subsetViewports = collectViewports(subsetReadback);
        const auto subsetLayout = std::find_if(
            subsetReadback.layouts.begin(), subsetReadback.layouts.end(),
            [](const DRW_Layout& layout) { return layout.name == "Sheet A"; });
        const auto* subsetLastActive = subsetLayout == subsetReadback.layouts.end()
            ? nullptr
            : dynamic_cast<const DRW_Viewport*>(findEntity(
                  subsetReadback,
                  subsetLayout->lastActiveViewportHandle.ref));
        const std::uint32_t subsetOwnerA =
            blockRecordHandle(subsetReadback, "*Paper_Space");
        const bool subsetAccepted = subsetRead && subsetViewports.size() == 6u
            && subsetOwnerA != 0u && subsetLastActive != nullptr
            && subsetLastActive->parentHandle == subsetOwnerA
            && subsetLastActive->vpstatus == 2
            && subsetLastActive->vpID == 2;
        sheetALayout->viewportHandles = savedSheetAHandles;
        sheetALayout->viewportCount = savedSheetACount;
        t.expect(subsetAccepted,
                 "DWG LAYOUT viewport list may be a subset while all owner-backed paper-space VIEWPORTs and last-active group 331 round-trip");

        const auto currentPaperLayout = std::find_if(
            source.layouts.begin(), source.layouts.end(),
            [](const DRW_Layout& layout) { return layout.name == "Sheet A"; });
        t.expect(currentPaperLayout != source.layouts.end(),
                 "generated DWG control has its current paper-space LAYOUT");
        if (currentPaperLayout == source.layouts.end()) continue;
        // DWG ENTITIES carries current-space entities without an explicit
        // BLOCK_RECORD owner. LAYOUT 331 must still resolve that viewport.
        {
            std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
            sentinel << "DXF ownerless viewport destination";
        }
        source.sourceFormat = dx_source_format::DXF;
        const bool dxfOwnerlessRejected = !exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        std::ifstream rejectedDxf(output, std::ios::binary);
        const std::string rejectedDxfContents(
            (std::istreambuf_iterator<char>(rejectedDxf)),
            std::istreambuf_iterator<char>());
        t.expect(dxfOwnerlessRejected
                     && rejectedDxfContents
                         == "DXF ownerless viewport destination",
                 "ownerless current-space inference is DWG-only and atomic");
        source.sourceFormat = dx_source_format::DWG;
        const bool exported = exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        dx_data readback;
        dx_iface reader;
        const bool reread = exported
            && reader.fileImport(output.string(), &readback, false);
        t.expect(reread,
                 "ASCII/binary DWG-origin multi-layout projection round-trips");
        if (!reread) continue;

        const std::uint32_t ownerA = blockRecordHandle(readback, "*Paper_Space");
        const std::uint32_t ownerB = blockRecordHandle(readback, "*Paper_Space0");
        const std::uint32_t ownerModel = blockRecordHandle(readback, "*Model_Space");
        const std::uint32_t ownerOrdinary =
            blockRecordHandle(readback, "Ordinary_Block");
        const auto projectedViewports = collectViewports(readback);
        const auto projectedSourceA = std::find_if(
            projectedViewports.begin(), projectedViewports.end(),
            [](const DRW_Viewport* viewport) {
                return viewport->centerPX == 700.0;
            });
        const auto projectedTargetA = std::find_if(
            projectedViewports.begin(), projectedViewports.end(),
            [](const DRW_Viewport* viewport) {
                return viewport->centerPX == 0x705u;
            });
        const bool layerOverrideReferencesProjected =
            projectedSourceA != projectedViewports.end()
            && projectedTargetA != projectedViewports.end()
            && (*projectedSourceA)->layerOverrideReferences.size() == 3u
            && std::all_of(
                (*projectedSourceA)->layerOverrideReferences.cbegin(),
                (*projectedSourceA)->layerOverrideReferences.cend(),
                [target = *projectedTargetA](
                    const DRW_Viewport::LayerOverrideReference& reference) {
                    return (reference.groupCode == 335
                            || reference.groupCode == 343
                            || reference.groupCode == 344)
                        && reference.handle == target->handle;
                });
        t.expect(layerOverrideReferencesProjected,
                 "VIEWPORT 335/343/344 targets remap to the emitted VIEWPORT identity in ASCII and Binary DXF");
        const auto collectLayoutViewportProjection =
            [&collectViewports, &blockRecordHandle](const dx_data& data) {
                using Projection =
                    std::pair<std::string, std::pair<int, int>>;
                std::map<double, Projection> projectionByCenter;
                const std::uint32_t sheetA =
                    blockRecordHandle(data, "*Paper_Space");
                const std::uint32_t sheetB =
                    blockRecordHandle(data, "*Paper_Space0");
                bool uniqueCenters = sheetA != 0 && sheetB != 0
                    && sheetA != sheetB;
                for (const DRW_Viewport* viewport : collectViewports(data)) {
                    if (viewport->parentHandle != sheetA
                        && viewport->parentHandle != sheetB)
                        continue;
                    const std::string ownerName =
                        viewport->parentHandle == sheetA
                            ? "Sheet A" : "Sheet B";
                    const auto inserted = projectionByCenter.emplace(
                        viewport->centerPX,
                        std::make_pair(ownerName,
                            std::make_pair(viewport->vpstatus,
                                           viewport->vpID)));
                    uniqueCenters = uniqueCenters && inserted.second;
                }
                return std::make_pair(
                    uniqueCenters && projectionByCenter.size() == 4u,
                    std::move(projectionByCenter));
            };
        const auto baselineLayoutProjection =
            collectLayoutViewportProjection(readback);
        const std::vector<std::uint32_t> savedSheetAViewportHandles =
            sheetALayout->viewportHandles;
        const std::vector<std::uint32_t> savedSheetBViewportHandles =
            sheetBLayout->viewportHandles;
        std::reverse(sheetALayout->viewportHandles.begin(),
                     sheetALayout->viewportHandles.end());
        std::reverse(sheetBLayout->viewportHandles.begin(),
                     sheetBLayout->viewportHandles.end());
        dx_iface reorderedListExporter;
        const bool reorderedListExported = reorderedListExporter.fileExport(
            reorderedListOutput.string(), DRW::AC1027, binary, &source, false);
        dx_data reorderedListReadback;
        dx_iface reorderedListReader;
        const bool reorderedListRead = reorderedListExported
            && reorderedListReader.fileImport(
                reorderedListOutput.string(), &reorderedListReadback, false);
        sheetALayout->viewportHandles = savedSheetAViewportHandles;
        sheetBLayout->viewportHandles = savedSheetBViewportHandles;
        const auto reorderedLayoutProjection = reorderedListRead
            ? collectLayoutViewportProjection(reorderedListReadback)
            : std::make_pair(
                false, std::map<double,
                    std::pair<std::string, std::pair<int, int>>>{});
        t.expect(baselineLayoutProjection.first && reorderedListRead
                     && reorderedLayoutProjection.first
                     && baselineLayoutProjection.second
                         == reorderedLayoutProjection.second,
                 "reversing DWG LAYOUT viewport-list order does not change the identity-bound DXF 68/69 projection");
        const auto byOwner = [&projectedViewports](std::uint32_t owner) {
            std::vector<const DRW_Viewport*> result;
            for (const DRW_Viewport* viewport : projectedViewports)
                if (viewport->parentHandle == owner) result.push_back(viewport);
            return result;
        };
        const auto a = byOwner(ownerA);
        const auto b = byOwner(ownerB);
        const auto model = byOwner(ownerModel);
        const auto ordinary = byOwner(ownerOrdinary);
        t.expect(ownerA != 0 && ownerB != 0 && a.size() == 2u
                     && a[0]->vpstatus == 1 && a[0]->vpID == 1
                     && a[1]->vpstatus == 2 && a[1]->vpID == 2
                     && b.size() == 2u && b[0]->vpstatus == 1
                     && b[0]->vpID == 1 && b[1]->vpstatus == 2
                     && b[1]->vpID == 2,
                 "explicit and ownerless current-space VIEWPORTs project per LAYOUT");
        const auto emittedCurrentLayout = std::find_if(
            readback.layouts.begin(), readback.layouts.end(),
            [](const DRW_Layout& layout) { return layout.name == "Sheet A"; });
        const DRW_Viewport* emittedLastViewport = nullptr;
        if (emittedCurrentLayout != readback.layouts.end()) {
            emittedLastViewport = dynamic_cast<const DRW_Viewport*>(
                findEntity(readback,
                    emittedCurrentLayout->lastActiveViewportHandle.ref));
        }
        t.expect(emittedLastViewport != nullptr
                     && emittedLastViewport->parentHandle == ownerA
                     && emittedLastViewport->vpstatus == 2
                     && emittedLastViewport->vpID == 2,
                 "LAYOUT 331 remaps to its emitted ownerless current-space VIEWPORT");
        t.expect(model.size() == 1u && model[0]->vpstatus == -1
                     && model[0]->vpID == 37 && ordinary.size() == 1u
                     && ordinary[0]->vpstatus == -1 && ordinary[0]->vpID == 37,
                 "model-space and ordinary-block VIEWPORT values are not projected");
        const auto* afterA = findLine(readback, ownerA, 31.0);
        const auto* afterB = findLine(readback, ownerB, 41.0);
        const auto* afterOrdinary = findLine(readback, ownerOrdinary, 51.0);
        t.expect(afterA != nullptr && afterA->parentHandle == ownerA
                     && afterA->basePoint.x == 31.0
                     && afterB != nullptr && afterB->parentHandle == ownerB
                     && afterB->basePoint.x == 41.0
                     && afterOrdinary != nullptr
                     && afterOrdinary->parentHandle == ownerOrdinary
                     && afterOrdinary->basePoint.x == 51.0,
                 "following entities retain owner/payload alignment");
        const auto* unchanged = dynamic_cast<const DRW_Viewport*>(findEntity(source, 0x700u));
        t.expect(unchanged != nullptr && unchanged->vpstatus == 0
                     && unchanged->vpID == 0,
                 "projection does not mutate retained source VIEWPORT fields");

        const bool hadNamedObjectDictionary = source.hasNamedObjectDictionary;
        std::vector<DRW_Layout> savedLayouts;
        savedLayouts.swap(source.layouts);
        source.hasNamedObjectDictionary = false;
        DRW_Block_Record duplicateOwner;
        duplicateOwner.handle = 0x601u;
        duplicateOwner.parentHandle = 0x1u;
        duplicateOwner.name = "Ambiguous_Paper_Record";
        duplicateOwner.layoutHandle = 0x200u;
        source.blockRecords.push_back(duplicateOwner);
        {
            std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
            sentinel << "ambiguous viewport destination";
        }
        const bool ambiguousRejected = !exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        std::ifstream ambiguousPreserved(output, std::ios::binary);
        const std::string ambiguousContents(
            (std::istreambuf_iterator<char>(ambiguousPreserved)),
            std::istreambuf_iterator<char>());
        t.expect(ambiguousRejected
                     && ambiguousContents == "ambiguous viewport destination",
                 "ambiguous DWG paper-space owner fails before publication");
        source.blockRecords.pop_back();
        source.layouts.swap(savedLayouts);
        source.hasNamedObjectDictionary = hadNamedObjectDictionary;

        DRW_Viewport* unresolved = new DRW_Viewport();
        unresolved->handle = 0x720u;
        unresolved->parentHandle = 0xDEADu;
        unresolved->space = DRW::PaperSpace;
        source.mBlock->ent.push_back(unresolved);
        {
            std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
            sentinel << "unresolved viewport destination";
        }
        const bool rejected = !exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        std::ifstream preserved(output, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(preserved)),
                                   std::istreambuf_iterator<char>());
        t.expect(rejected && contents == "unresolved viewport destination",
                 "unresolved DWG paper-space owner fails before publication");
        source.mBlock->ent.pop_back();
        delete unresolved;
        t.expect(exporter.fileExport(output.string(), DRW::AC1027, binary,
                                     &source, false),
                 "same exporter retries after correcting unresolved owner");
    }
}

void testViewportTypedHandleRemapping(TestContext& t) {
    {
        class TestViewport final : public DRW_Viewport {
        public:
            bool parse(int code,
                       const std::unique_ptr<dxfReader>& reader) {
                return parseCode(code, reader);
            }
        };
        std::istringstream references("333\nA04\n349\nA09\n");
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&references);
        TestViewport viewport;
        int code = 0;
        const bool shadeParsed = reader->readRec(&code) && code == 333
            && viewport.parse(code, reader)
            && viewport.shadePlotHandle == 0xA04u;
        const bool dragPointerRejected = reader->readRec(&code) && code == 349
            && !viewport.parse(code, reader)
            && viewport.shadePlotHandle == 0xA04u;
        t.expect(shadeParsed && dragPointerRejected,
                 "VIEWPORT code 349 is rejected without overwriting code 333");
    }
    {
        class TestViewport final : public DRW_Viewport {
        public:
            bool parse(int code,
                       const std::unique_ptr<dxfReader>& reader) {
                return parseCode(code, reader);
            }
        };
        std::istringstream references(
            "335\nA04\n343\nA05\n344\nA06\n91\n123\n");
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&references);
        TestViewport viewport;
        int code = 0;
        bool parsed = true;
        for (const DRW_Viewport::LayerOverrideReference expected :
                {DRW_Viewport::LayerOverrideReference{335, 0xA04u},
                 DRW_Viewport::LayerOverrideReference{343, 0xA05u},
                 DRW_Viewport::LayerOverrideReference{344, 0xA06u}}) {
            parsed = parsed && reader->readRec(&code)
                && code == expected.groupCode
                && viewport.parse(code, reader);
        }
        const bool fieldsRetained = parsed
            && viewport.layerOverrideReferences.size() == 3u
            && viewport.layerOverrideReferences[0].groupCode == 335
            && viewport.layerOverrideReferences[0].handle == 0xA04u
            && viewport.layerOverrideReferences[1].groupCode == 343
            && viewport.layerOverrideReferences[1].handle == 0xA05u
            && viewport.layerOverrideReferences[2].groupCode == 344
            && viewport.layerOverrideReferences[2].handle == 0xA06u;
        const bool ambiguous91Rejected = reader->readRec(&code)
            && code == 91 && !viewport.parse(code, reader);
        t.expect(fieldsRetained && ambiguous91Rejected,
                 "VIEWPORT 335/343/344 retain ordered soft-pointer IDs while ambiguous group 91 fails closed");
    }

    class ViewportWriter final : public dx_iface {
    public:
        DRW_Viewport viewport;
        bool emitted{false};

        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
            dxfW->setHandleRemap({
                {0x901u, 0xA01u}, {0x902u, 0xA02u},
                {0x903u, 0xA03u}, {0x904u, 0xA04u},
                {0x905u, 0xA05u}, {0x906u, 0xA06u},
                {0x907u, 0xA07u}, {0x908u, 0xA08u},
                {0x909u, 0xA09u}});
        }

        void writeEntities() override {
            emitted = dxfW->writeViewport(&viewport);
        }
    };

    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-viewport-handle-remap-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{output};

        ViewportWriter writer;
        writer.viewport.handle = 0x700u;
        writer.viewport.layer = "0";
        writer.viewport.parentHandle = DRW::DxfModelSpaceBlockRecordHandle;
        writer.viewport.frozenLayerHandles = {0x901u, 0x902u};
        writer.viewport.layerOverrideReferences = {
            {335, 0x901u}, {343, 0x902u}, {344, 0x903u}};
        writer.viewport.shadePlotMode = 4;
        writer.viewport.shadePlotHandle = 0x904u;
        writer.viewport.clipBoundaryHandle = 0x905u;
        writer.viewport.namedUcsHandle = 0x906u;
        writer.viewport.baseUcsHandle = 0x907u;
        writer.viewport.visualStyleHandle = 0x908u;

        dx_data source;
        {
            std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
            sentinel << "viewport-mode-sentinel";
        }
        const bool invalidWritten = writer.fileExport(
            output.string(), DRW::AC1024, binary, &source, false);
        std::ifstream previous(output, std::ios::binary);
        const std::string previousBytes((std::istreambuf_iterator<char>(previous)),
                                        std::istreambuf_iterator<char>());
        t.expect(!invalidWritten && previousBytes == "viewport-mode-sentinel",
                 "unqualified VIEWPORT shade mode fails atomically");
        writer.viewport.shadePlotMode = 0;
        writer.viewport.shadePlotHandle = 0;
        writer.emitted = false;
        const bool written = writer.fileExport(
            output.string(), DRW::AC1024, binary, &source, false);
        t.expect(written && writer.emitted,
                 "generated ASCII/binary VIEWPORT with typed handles writes");
        if (!written || !writer.emitted)
            continue;

        FixtureInterface reader;
        dx_data roundTrip;
        const bool reread = reader.fileImport(output.string(), &roundTrip, false);
        const DRW_Viewport* viewport = nullptr;
        if (reread && roundTrip.mBlock != nullptr) {
            for (const DRW_Entity* entity : roundTrip.mBlock->ent) {
                viewport = dynamic_cast<const DRW_Viewport*>(entity);
                if (viewport != nullptr)
                    break;
            }
        }
        t.expect(reread && viewport != nullptr,
                 "remapped VIEWPORT is independently parsed from both encodings");
        if (viewport == nullptr)
            continue;

        const bool referencesRemapped =
            viewport->frozenLayerHandles == std::vector<std::uint32_t>{0xA01u, 0xA02u}
            && viewport->layerOverrideReferences.size() == 3u
            && viewport->layerOverrideReferences[0].groupCode == 335
            && viewport->layerOverrideReferences[0].handle == 0xA01u
            && viewport->layerOverrideReferences[1].groupCode == 343
            && viewport->layerOverrideReferences[1].handle == 0xA02u
            && viewport->layerOverrideReferences[2].groupCode == 344
            && viewport->layerOverrideReferences[2].handle == 0xA03u
            && viewport->shadePlotMode == 0
            && viewport->shadePlotHandle == 0u
            && viewport->clipBoundaryHandle == 0xA05u
            && viewport->namedUcsHandle == 0xA06u
            && viewport->baseUcsHandle == 0xA07u
            && viewport->visualStyleHandle == 0xA08u;
        t.expect(referencesRemapped,
                 "all emitted VIEWPORT reference fields follow source-handle remaps");
    }
}

void testEntityMaterialHandleRemapping(TestContext& t) {
    class MaterialWriter final : public dx_iface {
    public:
        DRW_Line line;
        bool emitted {false};

        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
            dxfW->setHandleRemap({{0x901u, 0xA01u}});
        }

        void writeEntities() override {
            emitted = dxfW->writeLine(&line);
        }
    };

    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-entity-material-remap-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{output};

        MaterialWriter writer;
        writer.line.handle = 0x700u;
        writer.line.layer = "0";
        writer.line.parentHandle = DRW::DxfModelSpaceBlockRecordHandle;
        writer.line.basePoint = {1, 2, 3};
        writer.line.secPoint = {4, 5, 6};
        writer.line.material = 0x901u;

        dx_data source;
        const bool written = writer.fileExport(
            output.string(), DRW::AC1021, binary, &source, false);
        t.expect(written && writer.emitted,
                 binary
                     ? "binary LINE with a material hard pointer writes"
                     : "ASCII LINE with a material hard pointer writes");
        if (!written || !writer.emitted)
            continue;

        FixtureInterface reader;
        dx_data roundTrip;
        const bool reread = reader.fileImport(output.string(), &roundTrip,
                                               false);
        const DRW_Line* line = nullptr;
        if (reread && roundTrip.mBlock != nullptr) {
            for (const DRW_Entity* entity : roundTrip.mBlock->ent) {
                line = dynamic_cast<const DRW_Line*>(entity);
                if (line != nullptr)
                    break;
            }
        }
        t.expect(reread && line != nullptr && line->material == 0xA01u,
                 binary
                     ? "binary common-entity group 347 follows the handle-remap map"
                     : "ASCII common-entity group 347 follows the handle-remap map");
    }
}

void testViewportBackgroundAndSunFailClosed(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-viewport-background-sun-"
           + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary VIEWPORT Background/SUN directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    class ViewportWriter final : public dx_iface {
    public:
        DRW_Viewport viewport;
        bool emitted {true};

        void writeEntities() override {
            emitted = dxfW->writeViewport(&viewport);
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
                + (binary ? "-binary.dxf" : "-ascii.dxf");
            const auto output = directory / suffix;
            ViewportWriter writer;
            writer.viewport.handle = 0x700u;
            writer.viewport.layer = "0";
            writer.viewport.parentHandle = DRW::DxfModelSpaceBlockRecordHandle;
            if (item.code == 332)
                writer.viewport.backgroundHandle = 0x777u;
            else
                writer.viewport.m_sunHandle = 0x777u;

            const std::string sentinel = "VIEWPORT reference sentinel";
            {
                std::ofstream existing(output, std::ios::binary | std::ios::trunc);
                existing << sentinel;
            }
            dx_data source;
            const bool rejected = !writer.fileExport(
                output.string(), DRW::AC1027, binary, &source, false);
            std::ifstream preservedFile(output, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(preservedFile)),
                std::istreambuf_iterator<char>());
            t.expect(rejected && !writer.emitted && preserved == sentinel,
                     binary
                         ? "binary direct VIEWPORT writer refuses unclosed Background/SUN atomically"
                         : "ASCII direct VIEWPORT writer refuses unclosed Background/SUN atomically");

            if (item.code == 332)
                writer.viewport.backgroundHandle = 0;
            else
                writer.viewport.m_sunHandle = 0;
            const bool retried = writer.fileExport(
                output.string(), DRW::AC1027, binary, &source, false);
            t.expect(retried && writer.emitted,
                     binary
                         ? "binary direct VIEWPORT writer retries after clearing unsupported reference"
                         : "ASCII direct VIEWPORT writer retries after clearing unsupported reference");
        }
    }
}

    class DirectBackgroundWriter final : public dx_iface {
    public:
        DRW_Background background;
        const char* recordName = nullptr;
        bool emitted = true;

        void writeObjects() override {
            emitted = dxfW->writeBackground(&background, recordName);
        }
    };

void testBackgroundSunDirectWriterControls(
    TestContext& t, const std::filesystem::path& directory) {
    for (const bool binary : {false, true}) {
        const char* encoding = binary ? "binary" : "ascii";
        for (const bool skylight : {false, true}) {
            const auto directOutput = directory
                / (std::string("direct-unresolved-") + encoding + "-"
                   + (skylight ? "sun.dxf" : "ibl.dxf"));
            DirectBackgroundWriter writer;
            writer.background.handle = skylight ? 0x751u : 0x750u;
            writer.background.parentHandle = 1u;
            writer.background.m_kind = skylight
                ? DRW_Background::Skylight : DRW_Background::Ibl;
            writer.background.m_classVersion = 1;
            if (skylight) {
                writer.background.m_sunHandle = 0x706u;
                writer.recordName = "SKYLIGHTBACKGROUND";
            } else {
                writer.background.m_secondaryBackgroundHandle = 0x700u;
                writer.recordName = "IBLBACKGROUND";
            }
            dx_data emptySource;
            const bool exported = writer.fileExport(
                directOutput.string(), DRW::AC1027, binary, &emptySource,
                false);
            t.expect(!exported && !writer.emitted
                         && !std::filesystem::exists(directOutput),
                     skylight
                         ? "direct DXF Skylight writer refuses unregistered SUN edge"
                         : "direct DXF IBL writer refuses unregistered secondary edge");
        }

        const auto directExtensionOutput = directory
            / (std::string("direct-unresolved-") + encoding
               + "-extension-dictionary.dxf");
        DirectBackgroundWriter directExtension;
        directExtension.background.handle = 0x752u;
        directExtension.background.parentHandle = 1u;
        directExtension.background.m_kind = DRW_Background::Solid;
        directExtension.background.m_classVersion = 1;
        directExtension.background.xDictHandle = 0x720u;
        directExtension.recordName = "SOLIDBACKGROUND";
        dx_data emptyExtensionSource;
        const bool directExtensionExported = directExtension.fileExport(
            directExtensionOutput.string(), DRW::AC1027, binary,
            &emptyExtensionSource, false);
        t.expect(!directExtensionExported && !directExtension.emitted
                     && !std::filesystem::exists(directExtensionOutput),
                 binary
                     ? "direct binary Background writer refuses unregistered extension dictionary"
                     : "direct ASCII Background writer refuses unregistered extension dictionary");

        const auto directReactorOutput = directory
            / (std::string("direct-unresolved-") + encoding
               + "-reactor.dxf");
        DirectBackgroundWriter directReactor;
        directReactor.background.handle = 0x753u;
        directReactor.background.parentHandle = 1u;
        directReactor.background.m_kind = DRW_Background::Solid;
        directReactor.background.m_classVersion = 1;
        directReactor.background.reactorHandles.push_back(0x730u);
        directReactor.recordName = "SOLIDBACKGROUND";
        dx_data emptyReactorSource;
        const bool directReactorExported = directReactor.fileExport(
            directReactorOutput.string(), DRW::AC1027, binary,
            &emptyReactorSource, false);
        t.expect(!directReactorExported && !directReactor.emitted
                     && !std::filesystem::exists(directReactorOutput),
                 binary
                     ? "direct binary Background writer refuses unregistered reactor"
                     : "direct ASCII Background writer refuses unregistered reactor");

        const auto directOpaqueReferenceOutput = directory
            / (std::string("direct-unresolved-") + encoding
               + "-appdata-handle.dxf");
        DirectBackgroundWriter directOpaqueReference;
        directOpaqueReference.background.handle = 0x754u;
        directOpaqueReference.background.parentHandle = 1u;
        directOpaqueReference.background.m_kind = DRW_Background::Solid;
        directOpaqueReference.background.m_classVersion = 1;
        directOpaqueReference.background.appData.push_back({
            DRW_Variant(102, std::string("{UNQUALIFIED_APP")),
            DRW_Variant(360, std::string("730")),
            DRW_Variant(102, std::string("}"))});
        directOpaqueReference.recordName = "SOLIDBACKGROUND";
        dx_data emptyOpaqueSource;
        const bool directOpaqueExported = directOpaqueReference.fileExport(
            directOpaqueReferenceOutput.string(), DRW::AC1027, binary,
            &emptyOpaqueSource, false);
        t.expect(!directOpaqueExported && !directOpaqueReference.emitted
                     && !std::filesystem::exists(directOpaqueReferenceOutput),
                 binary
                     ? "direct binary Background writer refuses opaque handle-bearing app-data"
                     : "direct ASCII Background writer refuses opaque handle-bearing app-data");

        const auto directImageOutput = directory
            / (std::string("direct-image-background-") + encoding + ".dxf");
        DirectBackgroundWriter directImage;
        directImage.background.handle = 0x755u;
        directImage.background.parentHandle = 1u;
        directImage.background.m_kind = DRW_Background::Image;
        directImage.background.m_classVersion = 1;
        directImage.background.m_fileName = "direct-image.png";
        directImage.background.m_offset = DRW_Coord{1.125, 2.25, 0.0};
        directImage.background.m_scale = DRW_Coord{3.5, 4.75, 0.0};
        directImage.recordName = "IMAGEBACKGROUND";
        dx_data emptyImageSource;
        const bool directImageExported = directImage.fileExport(
            directImageOutput.string(), DRW::AC1027, binary,
            &emptyImageSource, false);
        double offsetY = 0.0;
        double scaleY = 0.0;
        bool sawImageRecord = false;
        bool inImageRecord = false;
        bool sawOffsetY = false;
        bool sawScaleY = false;
        bool sawUndocumentedLegacyCodes = false;
        std::ifstream directImageInput(directImageOutput, std::ios::binary);
        if (binary && directImageInput)
            directImageInput.seekg(22);
        std::unique_ptr<dxfReader> directImageReader;
        if (directImageInput) {
            directImageReader = binary
                ? std::unique_ptr<dxfReader>(
                    new dxfReaderBinary(&directImageInput))
                : std::unique_ptr<dxfReader>(
                    new dxfReaderAscii(&directImageInput));
            // This audit profile can decode the old 240/242 double widths, so
            // the literal-code check catches a regression in either format.
            directImageReader->setClassifierProfile(
                DxfClassifierProfile::LibreCadMasterLegacy);
            int imageCode = 0;
            while (directImageReader->readRec(&imageCode)) {
                if (imageCode == 0) {
                    inImageRecord =
                        directImageReader->getString() == "IMAGEBACKGROUND";
                    sawImageRecord = sawImageRecord || inImageRecord;
                    continue;
                }
                if (!inImageRecord)
                    continue;
                if (imageCode == 141
                    && directImageReader->type == dxfReader::DOUBLE) {
                    offsetY = directImageReader->getDouble();
                    sawOffsetY = true;
                } else if (imageCode == 143
                           && directImageReader->type == dxfReader::DOUBLE) {
                    scaleY = directImageReader->getDouble();
                    sawScaleY = true;
                } else if (imageCode == 240 || imageCode == 242) {
                    sawUndocumentedLegacyCodes = true;
                }
            }
        }
        t.expect(directImageExported && directImage.emitted
                     && sawImageRecord && sawOffsetY && sawScaleY
                     && offsetY == 2.25 && scaleY == 4.75
                     && !sawUndocumentedLegacyCodes,
                 binary
                     ? "binary ImageBackground writes Y offset/scale at documented 141/143 codes"
                     : "ASCII ImageBackground writes Y offset/scale at documented 141/143 codes");
    }
}

void testBackgroundSunCallbackRetention(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-background-sun-capture-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary Background/SUN capture directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};


    testBackgroundSunDirectWriterControls(t, directory);

    for (const bool binary : {false, true}) {
        const std::string suffix = binary ? "binary" : "ascii";
        const auto input = directory / (suffix + ".input.dxf");
        const auto output = directory / (suffix + ".output.dxf");
        t.expect(writeBackgroundSunCaptureControl(input, binary),
                 "generated Background/SUN DXF control is complete");
        dx_data data;
        dx_iface importer;
        const bool imported = importer.fileImport(input.string(), &data, false);
        std::array<std::size_t, 6> backgroundKindCounts{};
        for (const DRW_Background& background : data.backgrounds) {
            const std::size_t kind =
                static_cast<std::size_t>(background.m_kind);
            if (kind < backgroundKindCounts.size())
                ++backgroundKindCounts[kind];
        }
        const auto findBackground = [&data](DRW_Background::Kind kind) {
            return std::find_if(data.backgrounds.begin(), data.backgrounds.end(),
                [kind](const DRW_Background& background) {
                    return background.m_kind == kind;
                });
        };
        const auto gradient = findBackground(DRW_Background::Gradient);
        const auto groundPlane = findBackground(DRW_Background::GroundPlane);
        const auto image = findBackground(DRW_Background::Image);
        const auto ibl = findBackground(DRW_Background::Ibl);
        const auto skylight = findBackground(DRW_Background::Skylight);
        const bool retained = imported && data.backgrounds.size() == 6u
            && backgroundKindCounts == std::array<std::size_t, 6>{1, 1, 1, 1, 1, 1}
            && data.suns.size() == 1u
            && data.backgrounds.front().handle == 0x700u
            && data.backgrounds.front().m_kind == DRW_Background::Solid
            && data.backgrounds.front().m_classVersion == 1
            && data.backgrounds.front().m_solidColor == 7
            && gradient != data.backgrounds.end()
            && gradient->handle == 0x701u && gradient->m_colorTop == 10
            && gradient->m_colorMiddle == 11
            && groundPlane != data.backgrounds.end()
            && groundPlane->handle == 0x702u
            && groundPlane->m_colorNear == 24
            && image != data.backgrounds.end()
            && image->handle == 0x703u
            && image->m_fileName == "generated-image-background.png"
            && image->m_fitToScreen && image->m_maintainAspect
            && !image->m_useTiling
            && ibl != data.backgrounds.end() && ibl->handle == 0x704u
            && ibl->m_iblName == "generated-ibl" && ibl->m_enabled
            && !ibl->m_displayImage
            && ibl->m_secondaryBackgroundHandle == 0x700u
            && skylight != data.backgrounds.end()
            && skylight->handle == 0x705u
            && data.suns.front().handle == 0x706u
            && data.suns.front().m_classVersion == 2
            && data.suns.front().m_isOn
            && data.suns.front().m_color == 4
            && data.suns.front().m_intensity == 1.25
            && data.rawBackgroundObjects.size() == 6u
            && data.rawSunObjects.size() == 1u
            && data.rawBackgroundObjects.front().handle == 0x700u
            && data.rawBackgroundObjects.front().name == "SOLIDBACKGROUND"
            && data.rawSunObjects.front().handle == 0x706u
            && data.rawSunObjects.front().name == "SUN";
        t.expect(retained,
                 binary
                     ? "binary parser retains typed Background/SUN callbacks and raw carriers"
                     : "ASCII parser retains typed Background/SUN callbacks and raw carriers");
        if (!retained)
            continue;

        const std::string sentinel = "unwritable Background/SUN graph";
        {
            std::ofstream existing(output, std::ios::binary | std::ios::trunc);
            existing << sentinel;
        }
        dx_iface exporter;
        const auto exportDiagnostic = [&exporter, &output, binary](
                dx_data& source) {
            std::ostringstream captured;
            std::streambuf* previous = std::cerr.rdbuf(captured.rdbuf());
            const bool exported = exporter.fileExport(
                output.string(), DRW::AC1027, binary, &source, true);
            std::cerr.rdbuf(previous);
            return std::make_pair(exported, captured.str());
        };
        const auto validPairAttempt = exportDiagnostic(data);
        const bool refused = !validPairAttempt.first
            && validPairAttempt.second.find(
                "SUN owner graph closure:")
                != std::string::npos;
        std::ifstream existing(output, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(existing)),
            std::istreambuf_iterator<char>());
        t.expect(refused && preserved == sentinel,
                 binary
                     ? "binary paired SUN remains fail-closed without its exact owner graph"
                     : "ASCII paired SUN remains fail-closed without its exact owner graph");

        dx_data backgroundOnly;
        backgroundOnly.sourceFormat = data.sourceFormat;
        backgroundOnly.sourceVersion = data.sourceVersion;
        backgroundOnly.hasNamedObjectDictionary =
            data.hasNamedObjectDictionary;
        backgroundOnly.namedObjectDictionary = data.namedObjectDictionary;
        backgroundOnly.dictionaries = data.dictionaries;
        backgroundOnly.backgrounds = data.backgrounds;
        backgroundOnly.rawBackgroundObjects = data.rawBackgroundObjects;
        DRW_View backgroundView;
        backgroundView.handle = 0x720u;
        backgroundView.name = "GeneratedBackgroundView";
        backgroundView.m_backgroundHandle = 0x704u;
        backgroundOnly.views.push_back(backgroundView);
        DRW_Vport backgroundVport;
        backgroundVport.handle = 0x730u;
        backgroundVport.name = "*ACTIVE";
        backgroundVport.backgroundHandle = 0x701u;
        backgroundOnly.VPorts.push_back(backgroundVport);
        auto* backgroundViewport = new DRW_Viewport();
        backgroundViewport->handle = 0x740u;
        backgroundViewport->parentHandle =
            DRW::DxfModelSpaceBlockRecordHandle;
        backgroundViewport->space = DRW::ModelSpace;
        backgroundViewport->layer = "0";
        backgroundViewport->backgroundHandle = 0x703u;
        backgroundOnly.mBlock->ent.push_back(backgroundViewport);
        const bool backgroundExported = exporter.fileExport(
            output.string(), DRW::AC1027, binary, &backgroundOnly, false);
        dx_data backgroundReadback;
        dx_iface backgroundReader;
        const bool backgroundReimported = backgroundExported
            && backgroundReader.fileImport(
                output.string(), &backgroundReadback, false);
        const auto backgroundRoot = std::find_if(
            backgroundReadback.namedObjectDictionary.m_entries.begin(),
            backgroundReadback.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_BACKGROUND";
            });
        const std::size_t backgroundRootEntryCount =
            static_cast<std::size_t>(std::count_if(
                backgroundReadback.namedObjectDictionary.m_entries.begin(),
                backgroundReadback.namedObjectDictionary.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "ACAD_BACKGROUND";
                }));
        const auto backgroundDictionary = std::find_if(
            backgroundReadback.dictionaries.begin(),
            backgroundReadback.dictionaries.end(),
            [&backgroundRoot, &backgroundReadback](
                    const DRW_Dictionary& dictionary) {
                return backgroundRoot
                           != backgroundReadback.namedObjectDictionary.m_entries.end()
                    && dictionary.handle == backgroundRoot->m_handle;
            });
        std::array<std::size_t, 6> backgroundReadbackKindCounts{};
        for (const DRW_Background& background :
             backgroundReadback.backgrounds) {
            const std::size_t kind =
                static_cast<std::size_t>(background.m_kind);
            if (kind < backgroundReadbackKindCounts.size())
                ++backgroundReadbackKindCounts[kind];
        }
        const auto findReadbackBackground = [&backgroundReadback](
                DRW_Background::Kind kind) {
            return std::find_if(
                backgroundReadback.backgrounds.begin(),
                backgroundReadback.backgrounds.end(),
                [kind](const DRW_Background& item) {
                    return item.m_kind == kind;
                });
        };
        const auto readbackSolid =
            findReadbackBackground(DRW_Background::Solid);
        const auto readbackGradient =
            findReadbackBackground(DRW_Background::Gradient);
        const auto readbackImage =
            findReadbackBackground(DRW_Background::Image);
        const auto readbackIbl = findReadbackBackground(DRW_Background::Ibl);
        const bool backgroundRoundtrip = backgroundReimported
            && backgroundReadback.backgrounds.size() == 6u
            && backgroundReadbackKindCounts
                   == std::array<std::size_t, 6>{1, 1, 1, 1, 1, 1}
            && backgroundReadback.rawBackgroundObjects.size() == 6u
            && backgroundRoot
                   != backgroundReadback.namedObjectDictionary.m_entries.end()
            && backgroundRootEntryCount == 1u
            && backgroundDictionary != backgroundReadback.dictionaries.end()
            && backgroundDictionary->parentHandle
                   == backgroundReadback.namedObjectDictionary.handle
            && backgroundDictionary->m_entries.size() == 6u
            && std::all_of(
                backgroundReadback.backgrounds.begin(),
                backgroundReadback.backgrounds.end(),
                [&backgroundDictionary](const DRW_Background& background) {
                    return background.parentHandle
                            == backgroundDictionary->handle
                        && background.m_classVersion > 0
                        && background.m_sunHandle == 0;
                })
            && std::all_of(
                backgroundReadback.rawBackgroundObjects.begin(),
                backgroundReadback.rawBackgroundObjects.end(),
                [&backgroundDictionary](const DRW_RawDxfObject& raw) {
                    return raw.parentHandle == backgroundDictionary->handle;
                })
            && std::all_of(
                backgroundDictionary->m_entries.begin(),
                backgroundDictionary->m_entries.end(),
                [&backgroundReadback](const DRW_Dictionary::Entry& entry) {
                    return std::any_of(
                        backgroundReadback.backgrounds.begin(),
                        backgroundReadback.backgrounds.end(),
                        [&entry](const DRW_Background& background) {
                            return background.handle == entry.m_handle;
                        });
                })
            && std::all_of(
                backgroundReadback.backgrounds.begin(),
                backgroundReadback.backgrounds.end(),
                [&backgroundDictionary](const DRW_Background& background) {
                    return std::count_if(
                        backgroundDictionary->m_entries.begin(),
                        backgroundDictionary->m_entries.end(),
                        [&background](const DRW_Dictionary::Entry& entry) {
                            return entry.m_handle == background.handle;
                        }) == 1;
                })
            && readbackSolid != backgroundReadback.backgrounds.end()
            && readbackSolid->m_solidColor == 7
            && readbackGradient != backgroundReadback.backgrounds.end()
            && readbackImage != backgroundReadback.backgrounds.end()
            && readbackIbl != backgroundReadback.backgrounds.end()
            && readbackIbl->m_secondaryBackgroundHandle
                   == readbackSolid->handle
            && backgroundReadback.views.size() == 1u
            && backgroundReadback.views.front().m_backgroundHandle
                   == readbackIbl->handle
            && backgroundReadback.VPorts.size() == 1u
            && backgroundReadback.VPorts.front().backgroundHandle
                   == readbackGradient->handle
            && std::any_of(
                backgroundReadback.mBlock->ent.begin(),
                backgroundReadback.mBlock->ent.end(),
                [&backgroundReadback, &readbackImage](
                        const DRW_Entity* entity) {
                    const auto* viewport =
                        dynamic_cast<const DRW_Viewport*>(entity);
                    return viewport != nullptr
                        && readbackImage
                            != backgroundReadback.backgrounds.end()
                        && viewport->backgroundHandle == readbackImage->handle;
                });
        t.expect(backgroundRoundtrip,
                 binary
                     ? "binary rooted ACAD_BACKGROUND six-kind raw replay and remapped owner round-trip"
                     : "ASCII rooted ACAD_BACKGROUND six-kind raw replay and remapped owner round-trip");

        std::vector<DxfObjectsRecordOrderEntry> backgroundObjectOrder;
        bool backgroundOwnerOrder = backgroundReimported
            && readDxfObjectsRecordOrder(
                output, binary, backgroundObjectOrder)
            && backgroundReadback.hasNamedObjectDictionary
            && backgroundDictionary != backgroundReadback.dictionaries.end()
            && backgroundReadback.rawBackgroundObjects.size() == 6u
            && !backgroundObjectOrder.empty();
        if (backgroundOwnerOrder) {
            const std::uint32_t nodHandle =
                backgroundReadback.namedObjectDictionary.handle;
            const std::uint32_t dictionaryHandle =
                backgroundDictionary->handle;
            std::unordered_set<std::uint32_t> emittedObjectHandles;
            std::size_t nodIndex = backgroundObjectOrder.size();
            std::size_t dictionaryIndex = backgroundObjectOrder.size();
            std::size_t nodMatches = 0;
            std::size_t dictionaryMatches = 0;
            for (std::size_t index = 0;
                 index < backgroundObjectOrder.size(); ++index) {
                const DxfObjectsRecordOrderEntry& record =
                    backgroundObjectOrder[index];
                backgroundOwnerOrder = backgroundOwnerOrder
                    && record.hasHandle
                    && emittedObjectHandles.insert(record.handle).second;
                if (record.handle == nodHandle) {
                    ++nodMatches;
                    nodIndex = index;
                    backgroundOwnerOrder = backgroundOwnerOrder
                        && record.type == "DICTIONARY";
                }
                if (record.handle == dictionaryHandle) {
                    ++dictionaryMatches;
                    dictionaryIndex = index;
                    backgroundOwnerOrder = backgroundOwnerOrder
                        && record.type == "DICTIONARY"
                        && record.hasOwner && record.owner == nodHandle;
                }
            }
            backgroundOwnerOrder = backgroundOwnerOrder
                && backgroundObjectOrder.front().handle == nodHandle
                && nodIndex == 0u && nodMatches == 1u
                && dictionaryMatches == 1u
                && dictionaryIndex > nodIndex;
            for (const DRW_RawDxfObject& raw :
                 backgroundReadback.rawBackgroundObjects) {
                std::size_t matches = 0;
                std::size_t childIndex = backgroundObjectOrder.size();
                for (std::size_t index = 0;
                     index < backgroundObjectOrder.size(); ++index) {
                    const DxfObjectsRecordOrderEntry& record =
                        backgroundObjectOrder[index];
                    if (record.handle != raw.handle)
                        continue;
                    ++matches;
                    childIndex = index;
                    backgroundOwnerOrder = backgroundOwnerOrder
                        && record.type == raw.name
                        && record.hasOwner
                        && record.owner == dictionaryHandle;
                }
                backgroundOwnerOrder = backgroundOwnerOrder
                    && matches == 1u && childIndex > dictionaryIndex;
            }
        }
        t.expect(backgroundOwnerOrder,
                 binary
                     ? "binary ACAD_BACKGROUND OBJECTS order is NOD, dictionary, then all owned children"
                     : "ASCII ACAD_BACKGROUND OBJECTS order is NOD, dictionary, then all owned children");

        const auto readOutput = [&output]() {
            std::ifstream stream(output, std::ios::binary);
            return std::string((std::istreambuf_iterator<char>(stream)),
                               std::istreambuf_iterator<char>());
        };
        const std::string validOutput = readOutput();
        backgroundViewport->backgroundHandle = 0x777u;
        const bool missingViewportTargetRejected = !exporter.fileExport(
            output.string(), DRW::AC1027, binary, &backgroundOnly, false)
            && readOutput() == validOutput;
        backgroundViewport->backgroundHandle = 0x703u;
        t.expect(missingViewportTargetRejected,
                 binary
                     ? "binary VIEWPORT Background target outside the root is rejected atomically"
                     : "ASCII VIEWPORT Background target outside the root is rejected atomically");

        backgroundViewport->backgroundHandle = 0x701u;
        const bool crossOwnerSharingRejected = !exporter.fileExport(
            output.string(), DRW::AC1027, binary, &backgroundOnly, false)
            && readOutput() == validOutput;
        backgroundViewport->backgroundHandle = 0x703u;
        t.expect(crossOwnerSharingRejected,
                 binary
                     ? "binary Background shared across VPORT and VIEWPORT owners is rejected atomically"
                     : "ASCII Background shared across VPORT and VIEWPORT owners is rejected atomically");

        DRW_Vport sharedVport = backgroundOnly.VPorts.front();
        sharedVport.handle = 0x731u;
        sharedVport.name = "SECONDARY";
        backgroundOnly.VPorts.push_back(sharedVport);
        const bool sharedBackgroundRejected = !exporter.fileExport(
            output.string(), DRW::AC1027, binary, &backgroundOnly, false)
            && readOutput() == validOutput;
        backgroundOnly.VPorts.pop_back();
        t.expect(sharedBackgroundRejected,
                 binary
                     ? "binary Background sharing across VPORT owners is rejected atomically"
                     : "ASCII Background sharing across VPORT owners is rejected atomically");

        const auto setIblSecondary = [&backgroundOnly](std::uint32_t handle) {
            auto typed = std::find_if(
                backgroundOnly.backgrounds.begin(),
                backgroundOnly.backgrounds.end(),
                [](const DRW_Background& background) {
                    return background.m_kind == DRW_Background::Ibl;
                });
            if (typed == backgroundOnly.backgrounds.end())
                return false;
            auto raw = std::find_if(
                backgroundOnly.rawBackgroundObjects.begin(),
                backgroundOnly.rawBackgroundObjects.end(),
                [&typed](const DRW_RawDxfObject& object) {
                    return object.handle == typed->handle;
                });
            if (raw == backgroundOnly.rawBackgroundObjects.end())
                return false;
            std::ostringstream encodedHandle;
            encodedHandle << std::uppercase << std::hex << handle;
            std::size_t matches = 0;
            for (std::size_t index = 0; index < raw->groups.size(); ++index) {
                if (raw->groups[index].code() != 340)
                    continue;
                raw->groups[index] = DRW_Variant(
                    340, encodedHandle.str());
                if (raw->hasRawValues && index < raw->rawValues.size())
                    raw->rawValues[index] = encodedHandle.str();
                ++matches;
            }
            typed->m_secondaryBackgroundHandle = handle;
            return matches == 1u;
        };
        const auto roundtripIblSecondary = [
                &backgroundOnly, &backgroundViewport, &directory, &exporter,
                &setIblSecondary, binary](std::uint32_t targetHandle,
                                           DRW_Background::Kind targetKind,
                                           const char* suffix) {
            const std::uint32_t previousVportTarget =
                backgroundOnly.VPorts.front().backgroundHandle;
            const std::uint32_t previousViewportTarget =
                backgroundViewport->backgroundHandle;
            const bool linked = setIblSecondary(targetHandle);
            if (targetKind == DRW_Background::Gradient) {
                backgroundOnly.VPorts.front().backgroundHandle = 0x704u;
                backgroundViewport->backgroundHandle = 0x703u;
            } else if (targetKind == DRW_Background::Image) {
                backgroundOnly.VPorts.front().backgroundHandle = 0x704u;
                backgroundViewport->backgroundHandle = 0x701u;
            }
            const auto secondaryOutput = directory
                / (std::string("ibl-secondary-") + suffix
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            const bool exported = linked && exporter.fileExport(
                secondaryOutput.string(), DRW::AC1027, binary,
                &backgroundOnly, false);
            dx_data reread;
            dx_iface importer;
            const bool imported = exported
                && importer.fileImport(secondaryOutput.string(), &reread,
                                       false);
            const auto target = std::find_if(
                reread.backgrounds.begin(), reread.backgrounds.end(),
                [targetKind](const DRW_Background& background) {
                    return background.m_kind == targetKind;
                });
            const auto ibl = std::find_if(
                reread.backgrounds.begin(), reread.backgrounds.end(),
                [](const DRW_Background& background) {
                    return background.m_kind == DRW_Background::Ibl;
                });
            const bool roundtrip = imported
                && target != reread.backgrounds.end()
                && ibl != reread.backgrounds.end()
                && ibl->m_secondaryBackgroundHandle == target->handle;
            backgroundOnly.VPorts.front().backgroundHandle =
                previousVportTarget;
            backgroundViewport->backgroundHandle = previousViewportTarget;
            const bool restored = setIblSecondary(0x700u);
            return roundtrip && restored;
        };
        const bool gradientIblTargetRoundtrip = roundtripIblSecondary(
            0x701u, DRW_Background::Gradient, "gradient");
        t.expect(gradientIblTargetRoundtrip,
                 binary
                     ? "binary IBL group-340 Gradient secondary target remaps and round-trips"
                     : "ASCII IBL group-340 Gradient secondary target remaps and round-trips");
        const bool imageIblTargetRoundtrip = roundtripIblSecondary(
            0x703u, DRW_Background::Image, "image");
        t.expect(imageIblTargetRoundtrip,
                 binary
                     ? "binary IBL group-340 Image secondary target remaps and round-trips"
                     : "ASCII IBL group-340 Image secondary target remaps and round-trips");

        const bool unsupportedIblTargetSet = setIblSecondary(0x702u);
        const bool unsupportedIblTargetRejected = unsupportedIblTargetSet
            && !exporter.fileExport(
                output.string(), DRW::AC1027, binary, &backgroundOnly, false)
            && readOutput() == validOutput;
        const bool restoredValidIblTarget = setIblSecondary(0x700u);
        t.expect(unsupportedIblTargetRejected && restoredValidIblTarget,
                 binary
                     ? "binary IBL secondary edge to GroundPlane is rejected atomically"
                     : "ASCII IBL secondary edge to GroundPlane is rejected atomically");

        const bool unrootedIblTargetSet = setIblSecondary(0x777u);
        const bool unrootedIblTargetRejected = unrootedIblTargetSet
            && !exporter.fileExport(
                output.string(), DRW::AC1027, binary, &backgroundOnly, false)
            && readOutput() == validOutput;
        const bool restoredAfterUnrooted = setIblSecondary(0x700u);
        t.expect(unrootedIblTargetRejected && restoredAfterUnrooted,
                 binary
                     ? "binary IBL secondary edge outside ACAD_BACKGROUND is rejected atomically"
                     : "ASCII IBL secondary edge outside ACAD_BACKGROUND is rejected atomically");

        auto linkedIbl = std::find_if(
            backgroundOnly.backgrounds.begin(),
            backgroundOnly.backgrounds.end(),
            [](const DRW_Background& background) {
                return background.m_kind == DRW_Background::Ibl;
            });
        auto linkedIblRaw = std::find_if(
            backgroundOnly.rawBackgroundObjects.begin(),
            backgroundOnly.rawBackgroundObjects.end(),
            [&backgroundOnly, &linkedIbl](
                    const DRW_RawDxfObject& object) {
                return linkedIbl != backgroundOnly.backgrounds.end()
                    && object.handle == linkedIbl->handle;
            });
        auto sourceBackgroundDictionary = std::find_if(
            backgroundOnly.dictionaries.begin(),
            backgroundOnly.dictionaries.end(),
            [](const DRW_Dictionary& dictionary) {
                return dictionary.handle == 0x710u;
            });
        bool duplicateIblReady = linkedIbl
                != backgroundOnly.backgrounds.end()
            && linkedIblRaw != backgroundOnly.rawBackgroundObjects.end()
            && sourceBackgroundDictionary != backgroundOnly.dictionaries.end();
        if (duplicateIblReady) {
            DRW_Background duplicate = *linkedIbl;
            duplicate.handle = 0x707u;
            DRW_RawDxfObject rawDuplicate = *linkedIblRaw;
            rawDuplicate.handle = duplicate.handle;
            std::size_t selfHandleUpdated = 0;
            for (std::size_t index = 0;
                 index < rawDuplicate.groups.size(); ++index) {
                if (rawDuplicate.groups[index].code() != 5)
                    continue;
                rawDuplicate.groups[index] =
                    DRW_Variant(5, std::string("707"));
                if (rawDuplicate.hasRawValues
                    && index < rawDuplicate.rawValues.size())
                    rawDuplicate.rawValues[index] = "707";
                ++selfHandleUpdated;
            }
            duplicateIblReady = selfHandleUpdated == 1u
                && sourceBackgroundDictionary->m_entries.size()
                    < DRW_Dictionary::kMaxEntries;
            if (duplicateIblReady) {
                backgroundOnly.backgrounds.push_back(std::move(duplicate));
                backgroundOnly.rawBackgroundObjects.push_back(
                    std::move(rawDuplicate));
                sourceBackgroundDictionary->m_entries.push_back(
                    {"GeneratedIblDuplicate", 0x707u});
            }
        }
        const bool duplicateIblOwnerRejected = duplicateIblReady
            && !exporter.fileExport(
                output.string(), DRW::AC1027, binary, &backgroundOnly, false)
            && readOutput() == validOutput;
        if (duplicateIblReady) {
            sourceBackgroundDictionary->m_entries.pop_back();
            backgroundOnly.rawBackgroundObjects.pop_back();
            backgroundOnly.backgrounds.pop_back();
        }
        t.expect(duplicateIblOwnerRejected,
                 binary
                     ? "binary IBL secondary target cannot have multiple IBL owners"
                     : "ASCII IBL secondary target cannot have multiple IBL owners");

        const std::uint32_t savedViewTarget =
            backgroundOnly.views.front().m_backgroundHandle;
        backgroundOnly.views.front().m_backgroundHandle = 0x700u;
        const bool secondaryDirectConsumerRejected = !exporter.fileExport(
            output.string(), DRW::AC1027, binary, &backgroundOnly, false)
            && readOutput() == validOutput;
        backgroundOnly.views.front().m_backgroundHandle = savedViewTarget;
        const bool typedRawMismatchRejected =
            linkedIbl != backgroundOnly.backgrounds.end();
        if (typedRawMismatchRejected)
            linkedIbl->m_secondaryBackgroundHandle = 0x702u;
        const bool typedRawMismatchRefused = typedRawMismatchRejected
            && !exporter.fileExport(
                output.string(), DRW::AC1027, binary, &backgroundOnly, false)
            && readOutput() == validOutput;
        if (linkedIbl != backgroundOnly.backgrounds.end())
            linkedIbl->m_secondaryBackgroundHandle = 0x700u;
        t.expect(secondaryDirectConsumerRejected && typedRawMismatchRefused,
                 binary
                     ? "binary IBL secondary ownership and typed/raw edge identity reject unsafe consumers atomically"
                     : "ASCII IBL secondary ownership and typed/raw edge identity reject unsafe consumers atomically");

        dx_data missingRoot;
        missingRoot.sourceFormat = backgroundOnly.sourceFormat;
        missingRoot.sourceVersion = backgroundOnly.sourceVersion;
        missingRoot.hasNamedObjectDictionary = true;
        missingRoot.namedObjectDictionary = backgroundOnly.namedObjectDictionary;
        missingRoot.namedObjectDictionary.m_entries.clear();
        missingRoot.dictionaries = backgroundOnly.dictionaries;
        missingRoot.backgrounds = backgroundOnly.backgrounds;
        missingRoot.rawBackgroundObjects = backgroundOnly.rawBackgroundObjects;
        const bool missingRootRejected = !exporter.fileExport(
            output.string(), DRW::AC1027, binary, &missingRoot, false)
            && readOutput() == validOutput;
        t.expect(missingRootRejected,
                 binary
                     ? "binary Background without ACAD_BACKGROUND root is rejected atomically"
                     : "ASCII Background without ACAD_BACKGROUND root is rejected atomically");

        const auto rootEntry = std::find_if(
            backgroundOnly.namedObjectDictionary.m_entries.begin(),
            backgroundOnly.namedObjectDictionary.m_entries.end(),
            [](const DRW_Dictionary::Entry& entry) {
                return entry.m_name == "ACAD_BACKGROUND";
            });
        const bool rootEntryAvailable = rootEntry
            != backgroundOnly.namedObjectDictionary.m_entries.end();
        if (rootEntryAvailable) {
            const std::uint32_t backgroundDictionaryHandle =
                rootEntry->m_handle;
            backgroundOnly.namedObjectDictionary.m_entries.push_back(
                {"ACAD_BACKGROUND", backgroundDictionaryHandle});
            const bool duplicateRootRejected = !exporter.fileExport(
                output.string(), DRW::AC1027, binary, &backgroundOnly, false)
                && readOutput() == validOutput;
            backgroundOnly.namedObjectDictionary.m_entries.pop_back();
            t.expect(duplicateRootRejected,
                     binary
                         ? "binary duplicate ACAD_BACKGROUND root is rejected atomically"
                         : "ASCII duplicate ACAD_BACKGROUND root is rejected atomically");

            backgroundOnly.namedObjectDictionary.m_entries.push_back(
                {"GENERATED_BACKGROUND_ALIAS", backgroundDictionaryHandle});
            const bool aliasedRootRejected = !exporter.fileExport(
                output.string(), DRW::AC1027, binary, &backgroundOnly, false)
                && readOutput() == validOutput;
            backgroundOnly.namedObjectDictionary.m_entries.pop_back();
            t.expect(aliasedRootRejected,
                     binary
                         ? "binary ACAD_BACKGROUND dictionary alias is rejected atomically"
                         : "ASCII ACAD_BACKGROUND dictionary alias is rejected atomically");
        } else {
            t.expect(false, "Background root mutation controls have a source edge");
        }

        dx_data wrongTargetVersion;
        wrongTargetVersion.sourceFormat = backgroundOnly.sourceFormat;
        wrongTargetVersion.sourceVersion = backgroundOnly.sourceVersion;
        wrongTargetVersion.hasNamedObjectDictionary = true;
        wrongTargetVersion.namedObjectDictionary =
            backgroundOnly.namedObjectDictionary;
        wrongTargetVersion.dictionaries = backgroundOnly.dictionaries;
        wrongTargetVersion.backgrounds = backgroundOnly.backgrounds;
        wrongTargetVersion.rawBackgroundObjects =
            backgroundOnly.rawBackgroundObjects;
        const bool wrongTargetRejected = !exporter.fileExport(
            output.string(), DRW::AC1024, binary, &wrongTargetVersion, false)
            && readOutput() == validOutput;
        t.expect(wrongTargetRejected,
                 binary
                     ? "binary Background raw carrier is not replayed across DXF revisions"
                     : "ASCII Background raw carrier is not replayed across DXF revisions");

        dx_data unpaired;
        unpaired.sourceFormat = data.sourceFormat;
        unpaired.sourceVersion = data.sourceVersion;
        unpaired.backgrounds = data.backgrounds;
        unpaired.suns = data.suns;
        unpaired.rawSunObjects = data.rawSunObjects;
        unpaired.rawBackgroundObjects.clear();
        const auto unpairedAttempt = exportDiagnostic(unpaired);
        t.expect(!unpairedAttempt.first
                     && unpairedAttempt.second.find(
                         "Background/SUN typed/raw carrier pairing")
                         != std::string::npos,
                 binary
                     ? "binary Background without its raw DXF carrier is rejected by pairing preflight"
                     : "ASCII Background without its raw DXF carrier is rejected by pairing preflight");

        const auto extensionInput = directory
            / (binary ? "background-xdict-input-binary.dxf"
                      : "background-xdict-input-ascii.dxf");
        const auto extensionOutput = directory
            / (binary ? "background-xdict-output-binary.dxf"
                      : "background-xdict-output-ascii.dxf");
        dx_data extensionSource;
        dx_iface extensionReader;
        const bool extensionImported = writeBackgroundSunCaptureControl(
                extensionInput, binary, true)
            && extensionReader.fileImport(extensionInput.string(),
                                           &extensionSource, false);
        extensionSource.suns.clear();
        extensionSource.rawSunObjects.clear();
        auto extensionSolid = std::find_if(
            extensionSource.backgrounds.begin(),
            extensionSource.backgrounds.end(),
            [](const DRW_Background& background) {
                return background.m_kind == DRW_Background::Solid;
            });
        auto extensionSolidRaw = std::find_if(
            extensionSource.rawBackgroundObjects.begin(),
            extensionSource.rawBackgroundObjects.end(),
            [&extensionSolid, &extensionSource](
                    const DRW_RawDxfObject& raw) {
                return extensionSolid != extensionSource.backgrounds.end()
                    && raw.handle == extensionSolid->handle;
            });
        const bool extensionCaptured = extensionImported
            && extensionSolid != extensionSource.backgrounds.end()
            && extensionSolid->xDictHandle == 0x720u
            && extensionSolidRaw != extensionSource.rawBackgroundObjects.end()
            && std::any_of(
                extensionSolidRaw->groups.begin(),
                extensionSolidRaw->groups.end(),
                [](const DRW_Variant& group) {
                    return group.code() == 360
                        && group.type() == DRW_Variant::STRING
                        && std::string(group.c_str()) == "720";
                })
            && extensionSource.xRecords.size() == 1u;
        t.expect(extensionCaptured,
                 binary
                     ? "binary Background captures its typed/raw extension-dictionary edge and XRECORD child"
                     : "ASCII Background captures its typed/raw extension-dictionary edge and XRECORD child");
        const bool extensionExported = extensionCaptured
            && exporter.fileExport(extensionOutput.string(), DRW::AC1027,
                                   binary, &extensionSource, false);
        dx_data extensionReadback;
        dx_iface extensionVerifier;
        const bool extensionReimported = extensionExported
            && extensionVerifier.fileImport(extensionOutput.string(),
                                            &extensionReadback, false);
        auto extensionReadbackSolid = std::find_if(
            extensionReadback.backgrounds.begin(),
            extensionReadback.backgrounds.end(),
            [](const DRW_Background& background) {
                return background.m_kind == DRW_Background::Solid;
            });
        auto extensionDictionary = std::find_if(
            extensionReadback.dictionaries.begin(),
            extensionReadback.dictionaries.end(),
            [&extensionReadbackSolid, &extensionReadback](
                    const DRW_Dictionary& dictionary) {
                return extensionReadbackSolid
                           != extensionReadback.backgrounds.end()
                    && dictionary.handle
                        == extensionReadbackSolid->xDictHandle;
            });
        const std::uint32_t extensionXRecordHandle =
            extensionDictionary != extensionReadback.dictionaries.end()
                && extensionDictionary->m_entries.size() == 1u
            ? extensionDictionary->m_entries.front().m_handle : 0u;
        auto extensionXRecord = std::find_if(
            extensionReadback.xRecords.begin(),
            extensionReadback.xRecords.end(),
            [extensionXRecordHandle](const DRW_XRecord& record) {
                return extensionXRecordHandle != 0
                    && record.handle == extensionXRecordHandle;
            });
        const bool extensionRoundtrip = extensionReimported
            && extensionReadbackSolid
                != extensionReadback.backgrounds.end()
            && extensionDictionary != extensionReadback.dictionaries.end()
            && extensionDictionary->parentHandle
                == extensionReadbackSolid->handle
            && extensionDictionary->m_entries.size() == 1u
            && extensionXRecord != extensionReadback.xRecords.end()
            && extensionXRecord->parentHandle == extensionDictionary->handle
            && !extensionXRecord->m_values.empty()
            && extensionXRecord->m_values.front().type()
                == DRW_Variant::STRING
            && extensionXRecord->m_values.front().c_str() != nullptr
            && std::string(extensionXRecord->m_values.front().c_str())
                == "background-extension-payload";
        t.expect(extensionRoundtrip,
                 binary
                     ? "binary Background extension dictionary and typed XRECORD child remap and round-trip"
                     : "ASCII Background extension dictionary and typed XRECORD child remap and round-trip");

        const std::string extensionSentinel =
            "background extension graph refusal sentinel";
        const auto extensionOutputContents = [&extensionOutput]() {
            std::ifstream stream(extensionOutput, std::ios::binary);
            return std::string((std::istreambuf_iterator<char>(stream)),
                               std::istreambuf_iterator<char>());
        };
        {
            std::ofstream existing(extensionOutput,
                std::ios::binary | std::ios::trunc);
            existing << extensionSentinel;
        }
        const std::uint32_t capturedExtensionHandle =
            extensionSolid != extensionSource.backgrounds.end()
                ? extensionSolid->xDictHandle : 0u;
        bool extensionRawMismatchRejected = false;
        if (extensionSolid != extensionSource.backgrounds.end()) {
            extensionSolid->xDictHandle = 0;
            extensionRawMismatchRejected =
                !exporter.fileExport(extensionOutput.string(), DRW::AC1027,
                                     binary, &extensionSource, false)
                && extensionOutputContents() == extensionSentinel;
            extensionSolid->xDictHandle = capturedExtensionHandle;
        }
        auto sourceExtensionDictionary = std::find_if(
            extensionSource.dictionaries.begin(),
            extensionSource.dictionaries.end(),
            [capturedExtensionHandle](const DRW_Dictionary& dictionary) {
                return dictionary.handle == capturedExtensionHandle;
            });
        bool extensionWrongOwnerRejected = false;
        if (sourceExtensionDictionary != extensionSource.dictionaries.end()) {
            const std::uint32_t capturedExtensionOwner =
                sourceExtensionDictionary->parentHandle;
            sourceExtensionDictionary->parentHandle = 0x710u;
            extensionWrongOwnerRejected =
                !exporter.fileExport(extensionOutput.string(), DRW::AC1027,
                                     binary, &extensionSource, false)
                && extensionOutputContents() == extensionSentinel;
            sourceExtensionDictionary->parentHandle = capturedExtensionOwner;
        }
        t.expect(extensionRawMismatchRejected && extensionWrongOwnerRejected,
                 binary
                     ? "binary Background extension edge mismatch and wrong-owner closure reject atomically"
                     : "ASCII Background extension edge mismatch and wrong-owner closure reject atomically");

        data.backgrounds.clear();
        data.suns.clear();
        data.rawBackgroundObjects.clear();
        data.rawSunObjects.clear();
        const bool retried = exporter.fileExport(
            output.string(), DRW::AC1027, binary, &data, false);
        t.expect(retried,
                 binary
                     ? "binary same-adapter export retries after unsupported object carriers are removed"
                     : "ASCII same-adapter export retries after unsupported object carriers are removed");
    }
}
}
