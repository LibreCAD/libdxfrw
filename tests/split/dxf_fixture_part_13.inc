namespace {
void testHiddenZeroHeightAttrib(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-hidden-zero-attrib-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::filesystem::path output = path.parent_path()
            / (path.stem().string() + "-roundtrip.dxf");
        const bool written = writeHiddenZeroHeightAttribDxf(path, binary);
        FixtureInterface importer;
        dx_data data;
        const bool imported = written
            && importer.fileImport(path.string(), &data, false);

        t.expect(imported,
                 binary ? "generated binary hidden zero-height ATTRIB imports"
                        : "generated ASCII hidden zero-height ATTRIB imports");
        const auto malformedPath = path.parent_path()
            / (path.stem().string() + "-bad-footer.dxf");
        const auto truncatedPath = path.parent_path()
            / (path.stem().string() + "-truncated-footer.dxf");
        for (const auto& control : {
                 std::make_pair(malformedPath, true),
                 std::make_pair(truncatedPath, false)}) {
            const bool sourceWritten = control.second
                ? writeHiddenZeroHeightAttribDxf(control.first, binary, true)
                : writeTruncatedSeqEndDxf(control.first, binary);
            FixtureInterface invalidImporter;
            dx_data invalidData;
            const bool invalidRead = sourceWritten
                && invalidImporter.fileImport(control.first.string(),
                                              &invalidData, false);
            t.expect(sourceWritten && !invalidRead
                         && invalidData.mBlock != nullptr
                         && invalidData.mBlock->ent.empty(),
                     control.second
                         ? "malformed SEQEND app data fails before parent callback"
                         : "truncated SEQEND fails before parent callback");
            std::error_code cleanupError;
            std::filesystem::remove(control.first, cleanupError);
        }
        const DRW_Insert* insert = imported && data.mBlock != nullptr
            && !data.mBlock->ent.empty()
            ? dynamic_cast<const DRW_Insert*>(data.mBlock->ent.front())
            : nullptr;
        t.expect(insert != nullptr && insert->attlist.size() == 1
                     && insert->attlist.front() != nullptr
                     && insert->attlist.front()->tag == "HIDDEN_ZERO_TAG"
                     && insert->attlist.front()->text == "HIDDEN_ZERO_VALUE"
                     && insert->attlist.front()->height == 0.0
                     && (insert->attlist.front()->attribFlags & 1u) != 0,
                 binary ? "binary ATTRIB preserves hidden zero height and values"
                        : "ASCII ATTRIB preserves hidden zero height and values");
        const DRW_SeqEnd* footer = insert != nullptr
            ? insert->seqEndEntity.get() : nullptr;
        t.expect(footer != nullptr && footer->handle == 0x5F02u
                     && footer->parentHandle == 0x5F00u
                     && footer->space == DRW::PaperSpace
                     && footer->layer == "SEQ_LAYER" && footer->color == 3
                     && footer->appData.size() == 1u
                     && footer->extData.size() == 2u
                     && footer->extData[0]->code() == 1001
                     && *footer->extData[0]->content.s == "SEQEND_TEST"
                     && footer->extData[1]->code() == 1000
                     && *footer->extData[1]->content.s == "SEQEND_XDATA",
                 binary ? "binary SEQEND retains identity, ownership, paper flag, appearance, app data and XDATA"
                        : "ASCII SEQEND retains identity, ownership, paper flag, appearance, app data and XDATA");
        if (insert != nullptr && footer != nullptr && !footer->appData.empty()) {
            DRW_Insert copied(*insert);
            copied.seqEndEntity->layer = "COPY_LAYER";
            t.expect(copied.seqEndEntity.get() != footer
                         && copied.seqEndEntity->layer == "COPY_LAYER"
                         && footer->layer == "SEQ_LAYER",
                     "copied INSERT owns an independent SEQEND carrier");
        }
        dx_iface exporter;
        dx_data readback;
        FixtureInterface outputReader;
        outputReader.retainNamedObjectRoot = true;
        outputReader.retainDictionaryRecords = true;
        const bool exported = imported
            && exporter.fileExport(output.string(), DRW::AC1021, binary,
                                   &data, false)
            && outputReader.fileImport(output.string(), &readback, false);
        const DRW_Insert* roundTripInsert = exported && readback.mBlock != nullptr
            && !readback.mBlock->ent.empty()
            ? dynamic_cast<const DRW_Insert*>(readback.mBlock->ent.front())
            : nullptr;
        const DRW_SeqEnd* roundTripFooter = roundTripInsert != nullptr
            ? roundTripInsert->seqEndEntity.get() : nullptr;
        const DRW_Insert* roundTripEmptyChain = exported
            && readback.mBlock != nullptr && readback.mBlock->ent.size() == 3u
            ? dynamic_cast<const DRW_Insert*>(readback.mBlock->ent.back())
            : nullptr;
        t.expect(exported && roundTripFooter != nullptr
                     && countDxfRecords(output, binary) == 2u
                     && roundTripFooter->parentHandle == roundTripInsert->handle
                     && roundTripFooter->space == DRW::PaperSpace
                     && roundTripFooter->layer == "SEQ_LAYER"
                     && roundTripFooter->color == 3
                     && roundTripFooter->appData.size() == 1u
                     && roundTripFooter->extData.size() == 2u
                     && *roundTripFooter->extData[1]->content.s == "SEQEND_XDATA"
                     && roundTripEmptyChain != nullptr
                     && roundTripEmptyChain->attlist.empty()
                     && roundTripEmptyChain->seqEndEntity != nullptr
                     && roundTripEmptyChain->seqEndEntity->parentHandle
                         == roundTripEmptyChain->handle
                     && roundTripEmptyChain->seqEndEntity->layer
                         == "EMPTY_CHAIN_FOOTER",
                 binary ? "binary INSERT round-trip emits exactly one owned SEQEND with metadata"
                        : "ASCII INSERT round-trip emits exactly one owned SEQEND with metadata");
        DRW_Insert* mutableInsert = imported && data.mBlock != nullptr
            && !data.mBlock->ent.empty()
            ? dynamic_cast<DRW_Insert*>(data.mBlock->ent.front()) : nullptr;
        if (mutableInsert != nullptr && mutableInsert->seqEndEntity != nullptr) {
            auto& appData = mutableInsert->seqEndEntity->appData;
            const auto validAppData = appData;
            appData = {{DRW_Variant(102, std::string("{BROKEN_FOOTER"))}};
            const std::string sentinel = "keep existing output";
            {
                std::ofstream existing(output, std::ios::binary | std::ios::trunc);
                existing << sentinel;
            }
            const bool invalidExport = exporter.fileExport(
                output.string(), DRW::AC1021, binary, &data, false);
            std::ifstream preserved(output, std::ios::binary);
            const std::string bytes(
                (std::istreambuf_iterator<char>(preserved)), {});
            appData = validAppData;
            t.expect(!invalidExport && bytes == sentinel,
                     "invalid SEQEND app data refuses before destination replacement");
            t.expect(exporter.fileExport(output.string(), DRW::AC1021, binary,
                                         &data, false),
                     "same exporter retries after correcting SEQEND app data");
        }
        const auto secondOutput = path.parent_path()
            / (path.stem().string() + "-second-roundtrip.dxf");
        dx_iface secondExporter;
        FixtureInterface thirdReader;
        thirdReader.retainNamedObjectRoot = true;
        thirdReader.retainDictionaryRecords = true;
        dx_data thirdReadback;
        const bool secondExported = exported
            && secondExporter.fileExport(secondOutput.string(), DRW::AC1021,
                                         binary, &readback, false);
        const bool thirdRead = secondExported
            && thirdReader.fileImport(secondOutput.string(), &thirdReadback,
                                      false);
        const DRW_Insert* thirdInsert = thirdRead
            && thirdReadback.mBlock != nullptr
            && !thirdReadback.mBlock->ent.empty()
            ? dynamic_cast<const DRW_Insert*>(
                thirdReadback.mBlock->ent.front()) : nullptr;
        const DRW_SeqEnd* thirdFooter = thirdInsert != nullptr
            ? thirdInsert->seqEndEntity.get() : nullptr;
        const DRW_Insert* thirdEmptyChain = thirdRead
            && thirdReadback.mBlock != nullptr
            && thirdReadback.mBlock->ent.size() == 3u
            ? dynamic_cast<const DRW_Insert*>(
                thirdReadback.mBlock->ent.back()) : nullptr;
        t.expect(thirdRead && thirdFooter != nullptr
                     && countDxfRecords(secondOutput, binary) == 2u
                     && thirdFooter->parentHandle == thirdInsert->handle
                     && thirdFooter->layer == "SEQ_LAYER"
                     && thirdFooter->color == 3
                     && thirdFooter->appData.size() == 1u
                     && thirdFooter->extData.size() == 2u
                     && thirdEmptyChain != nullptr
                     && thirdEmptyChain->seqEndEntity != nullptr
                     && thirdEmptyChain->seqEndEntity->parentHandle
                         == thirdEmptyChain->handle,
                 binary ? "binary INSERT footers survive two conversions and a third read"
                        : "ASCII INSERT footers survive two conversions and a third read");
        std::error_code secondCleanupError;
        std::filesystem::remove(secondOutput, secondCleanupError);
        if (mutableInsert != nullptr && mutableInsert->seqEndEntity != nullptr) {
            DRW_SeqEnd* mutableFooter = mutableInsert->seqEndEntity.get();
            const auto validAppData = mutableFooter->appData;
            const auto validExtData = mutableFooter->extData;
            mutableFooter->appData.clear();
            mutableFooter->extData.clear();
            const auto r12Output = path.parent_path()
                / (path.stem().string() + "-r12.dxf");
            const bool r12Written = exporter.fileExport(
                r12Output.string(), DRW::AC1009, binary, &data, false);
            FixtureInterface r12Reader;
            dx_data r12Data;
            const bool r12Read = r12Written
                && r12Reader.fileImport(r12Output.string(), &r12Data, false);
            const DRW_Insert* r12Insert = r12Read && r12Data.mBlock != nullptr
                && !r12Data.mBlock->ent.empty()
                ? dynamic_cast<const DRW_Insert*>(r12Data.mBlock->ent.front())
                : nullptr;
            const DRW_SeqEnd* r12Footer = r12Insert != nullptr
                ? r12Insert->seqEndEntity.get() : nullptr;
            const auto r12SecondOutput = path.parent_path()
                / (path.stem().string() + "-r12-second.dxf");
            dx_iface r12SecondWriter;
            FixtureInterface r12ThirdReader;
            dx_data r12ThirdData;
            const bool r12ThirdRead = r12Read
                && r12SecondWriter.fileExport(r12SecondOutput.string(),
                                               DRW::AC1009, binary,
                                               &r12Data, false)
                && r12ThirdReader.fileImport(r12SecondOutput.string(),
                                             &r12ThirdData, false);
            const DRW_Insert* r12ThirdInsert = r12ThirdRead
                && r12ThirdData.mBlock != nullptr
                && !r12ThirdData.mBlock->ent.empty()
                ? dynamic_cast<const DRW_Insert*>(
                    r12ThirdData.mBlock->ent.front()) : nullptr;
            const DRW_SeqEnd* r12ThirdFooter = r12ThirdInsert != nullptr
                ? r12ThirdInsert->seqEndEntity.get() : nullptr;
            mutableFooter->appData = validAppData;
            mutableFooter->extData = validExtData;
            t.expect(r12ThirdRead && r12Footer != nullptr
                         && r12ThirdFooter != nullptr
                         && r12Footer->handle != 0u
                         && r12Footer->parentHandle == DRW::NoHandle
                         && r12Footer->space == DRW::PaperSpace
                         && r12Footer->layer == "SEQ_LAYER"
                         && r12Footer->color == 3
                         && r12ThirdFooter->parentHandle == DRW::NoHandle
                         && r12ThirdFooter->space == DRW::PaperSpace
                         && r12ThirdFooter->layer == "SEQ_LAYER"
                         && r12ThirdFooter->color == 3
                         && r12ThirdInsert->attlist.size() == 1u,
                     binary ? "binary R12 INSERT footer survives two conversions and a third read"
                            : "ASCII R12 INSERT footer survives two conversions and a third read");
            std::error_code r12CleanupError;
            std::filesystem::remove(r12Output, r12CleanupError);
            std::filesystem::remove(r12SecondOutput, r12CleanupError);
        }
        const DRW_Line* followingLine = imported && data.mBlock != nullptr
            ? dynamic_cast<const DRW_Line*>(*std::next(data.mBlock->ent.begin()))
            : nullptr;
        t.expect(followingLine != nullptr
                     && followingLine->basePoint.x == 10.0
                     && followingLine->basePoint.y == 20.0
                     && followingLine->secPoint.x == 40.0
                     && followingLine->secPoint.z == 60.0,
                 binary ? "binary ATTRIB SEQEND preserves following LINE"
                        : "ASCII ATTRIB SEQEND preserves following LINE");
        const DRW_Insert* emptyChain = imported && data.mBlock != nullptr
            && data.mBlock->ent.size() == 3u
            ? dynamic_cast<const DRW_Insert*>(data.mBlock->ent.back())
            : nullptr;
        t.expect(emptyChain != nullptr && emptyChain->attlist.empty()
                     && emptyChain->seqEndEntity != nullptr
                     && emptyChain->seqEndEntity->handle == 0x5F12u
                     && emptyChain->seqEndEntity->parentHandle == 0x5F10u
                     && emptyChain->seqEndEntity->layer == "EMPTY_CHAIN_FOOTER",
                 binary ? "binary empty ATTRIB chain retains explicit SEQEND"
                        : "ASCII empty ATTRIB chain retains explicit SEQEND");
        std::error_code error;
        std::filesystem::remove(path, error);
        std::filesystem::remove(output, error);
    }
}

void testZeroHeightTextFamily(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-zero-height-text-family-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const bool written = writeZeroHeightTextFamilyDxf(path, binary);
        dx_data data;
        dx_iface importer;
        importer.cData = &data;
        importer.currentBlock = data.mBlock;
        dxfRW reader(path.string().c_str());
        const bool read = written && reader.read(&importer, false);
        std::error_code cleanupError;
        std::filesystem::remove(path, cleanupError);

        const auto* entities = read && data.mBlock != nullptr
            ? &data.mBlock->ent : nullptr;
        const DRW_Text* text = entities != nullptr && entities->size() == 3u
            ? dynamic_cast<const DRW_Text*>(entities->front()) : nullptr;
        const DRW_Attdef* definition = entities != nullptr
                && entities->size() == 3u
            ? dynamic_cast<const DRW_Attdef*>(*std::next(entities->begin()))
            : nullptr;
        const DRW_Line* followingLine = entities != nullptr
                && entities->size() == 3u
            ? dynamic_cast<const DRW_Line*>(*std::next(entities->begin(), 2))
            : nullptr;
        const std::string prefix = binary ? "Binary" : "ASCII";
        t.expect(text != nullptr && text->eType == DRW::TEXT
                     && text->text == "ZERO_HEIGHT_TEXT"
                     && text->height == 0.0,
                 (prefix + " zero-height TEXT survives DXF parsing").c_str());
        t.expect(definition != nullptr
                     && definition->text == "ZERO_HEIGHT_ATTDEF"
                     && definition->height == 0.0,
                 (prefix + " zero-height ATTDEF survives DXF parsing").c_str());
        t.expect(followingLine != nullptr
                     && followingLine->basePoint.x == 910.0,
                 (prefix + " zero-height text family preserves following LINE")
                     .c_str());
    }
}

void testMeshRawFieldTags(TestContext& t) {
    t.expect(dxfRW::dxfMeshRecordNameForVersion(DRW::AC1012) == nullptr
                 && dxfRW::dxfMeshRecordNameForVersion(DRW::AC1009) == nullptr,
             "unsupported DXF versions have no MESH record profile");
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::array<std::pair<DRW::Version, const char*>, 7> targetProfiles{{
        {DRW::AC1014, "MESH"},
        {DRW::AC1015, "MESH"}, {DRW::AC1018, "MESH"},
        {DRW::AC1021, "MESH"}, {DRW::AC1024, "SUBDIVISION"},
        {DRW::AC1027, "MESH"}, {DRW::AC1032, "MESH"}}};
    for (const auto& profile : targetProfiles) {
        for (const bool binary : {false, true}) {
        const DRW::Version targetVersion = profile.first;
        const std::string recordName = profile.second;
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-mesh-wire-" + std::to_string(nonce) + "-"
               + std::to_string(static_cast<int>(targetVersion))
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        std::error_code error;
        std::filesystem::remove(path, error);

        dx_data source;
        auto mesh = std::make_unique<DRW_Mesh>();
        mesh->version = 2;
        mesh->blendCrease = true;
        mesh->subdivisionLevel = 7;
        mesh->vertices = {{0.0, 0.0, 0.0}, {2.0, 0.0, 0.0},
                          {0.0, 3.0, 0.0}};
        mesh->faces = {{0, 1, 2}};
        mesh->edges = {{0, 1}, {1, 2}};
        mesh->creases = {0.25, 0.75};
        mesh->propertyOverrides = {{4, {0, 2}}, {7, {1}}};
        source.mBlock->ent.push_back(mesh.release());
        auto* following = new DRW_Line;
        following->basePoint = {10.0, 20.0, 30.0};
        following->secPoint = {40.0, 50.0, 60.0};
        source.mBlock->ent.push_back(following);

        dx_iface writer;
        const bool exported = writer.fileExport(
            path.string(), targetVersion, binary, &source, false);
        const std::string profileLabel = recordName + " "
            + std::to_string(static_cast<int>(targetVersion));
        const std::string exportLabel =
            (binary ? "generated binary " : "generated ASCII ")
            + profileLabel + " exports";
        t.expect(exported, exportLabel.c_str());
        const std::string wireLabel = (binary ? "binary " : "ASCII ")
            + profileLabel + " wire fields, CLASS identity and LINE framing match";
        t.expect(exported && literalMeshWireFieldsMatch(
                                 path, binary, targetVersion, recordName),
                 wireLabel.c_str());

        dx_data decoded;
        dx_iface reader;
        const bool imported = exported
            && reader.fileImport(path.string(), &decoded, false);
        const DRW_Mesh* decodedMesh = imported && decoded.mBlock != nullptr
            && !decoded.mBlock->ent.empty()
            ? dynamic_cast<const DRW_Mesh*>(decoded.mBlock->ent.front())
            : nullptr;
        const std::string typedReadLabel = (binary ? "binary " : "ASCII ")
            + profileLabel + " typed read retains topology, creases and overrides";
        t.expect(decodedMesh != nullptr && decodedMesh->version == 2
                     && decoded.sourceVersion == targetVersion
                     && decodedMesh->blendCrease
                     && decodedMesh->subdivisionLevel == 7
                     && decodedMesh->vertices.size() == 3u
                     && decodedMesh->vertices[1].x == 2.0
                     && decodedMesh->vertices[2].y == 3.0
                     && decodedMesh->faces
                            == std::vector<std::vector<std::int32_t>>{{0, 1, 2}}
                     && decodedMesh->edges
                            == std::vector<std::pair<std::int32_t, std::int32_t>>{
                                {0, 1}, {1, 2}}
                     && decodedMesh->creases
                            == std::vector<double>{0.25, 0.75}
                     && decodedMesh->propertyOverrides.size() == 2u
                     && decodedMesh->propertyOverrides[0].subEntityMarker == 4
                     && decodedMesh->propertyOverrides[0].propertyTypes
                            == std::vector<std::int32_t>{0, 2}
                     && decodedMesh->propertyOverrides[1].subEntityMarker == 7
                     && decodedMesh->propertyOverrides[1].propertyTypes
                            == std::vector<std::int32_t>{1},
                 typedReadLabel.c_str());
        const DRW_Line* decodedLine = imported && decoded.mBlock != nullptr
            && decoded.mBlock->ent.size() == 2u
            ? dynamic_cast<const DRW_Line*>(decoded.mBlock->ent.back())
            : nullptr;
        const std::string lineLabel = (binary ? "binary " : "ASCII ")
            + profileLabel + " reader publishes following LINE";
        t.expect(decodedLine != nullptr
                     && decodedLine->basePoint.x == 10.0
                     && decodedLine->secPoint.z == 60.0,
                 lineLabel.c_str());

        if (targetVersion == DRW::AC1027) {
            const std::filesystem::path reorderedPath =
                path.parent_path() / (path.stem().string()
                    + "-component-order.dxf");
            std::filesystem::remove(reorderedPath, error);
            const bool reordered = exported
                && reorderFirstMeshCoordinateGroups(path, reorderedPath,
                                                     binary);
            dx_data reorderedData;
            dx_iface reorderedReader;
            const bool reorderedImported = reordered
                && reorderedReader.fileImport(reorderedPath.string(),
                                              &reorderedData, false);
            const DRW_Mesh* reorderedMesh = reorderedImported
                && reorderedData.mBlock != nullptr
                && !reorderedData.mBlock->ent.empty()
                ? dynamic_cast<const DRW_Mesh*>(
                    reorderedData.mBlock->ent.front()) : nullptr;
            const DRW_Line* reorderedLine = reorderedImported
                && reorderedData.mBlock != nullptr
                && reorderedData.mBlock->ent.size() == 2u
                ? dynamic_cast<const DRW_Line*>(
                    reorderedData.mBlock->ent.back()) : nullptr;
            const DRW_Mesh* expectedMesh = source.mBlock != nullptr
                && !source.mBlock->ent.empty()
                ? dynamic_cast<const DRW_Mesh*>(
                    source.mBlock->ent.front()) : nullptr;
            const std::string orderLabel = binary ? "binary" : "ASCII";
            t.expect(reordered && reorderedImported
                         && reorderedMesh != nullptr && expectedMesh != nullptr
                         && sameMeshPayload(*reorderedMesh, *expectedMesh)
                         && reorderedLine != nullptr
                         && reorderedLine->basePoint.x == 10.0
                         && reorderedLine->secPoint.z == 60.0,
                     (orderLabel
                      + " MESH assembles shuffled vertex components and retains following LINE")
                         .c_str());
            std::filesystem::remove(reorderedPath, error);
        }
        std::filesystem::remove(path, error);
        }
    }

    struct MeshCallbackProbe final : dx_iface {
        std::size_t meshCallbacks {0};
        void addMesh(const DRW_Mesh&) override { ++meshCallbacks; }
    };
    struct MeshCoordinateMutation {
        const char* name;
        int code;
        bool duplicate;
    };
    const std::array<MeshCoordinateMutation, 3> coordinateMutations{{
        {"missing-y", 20, false}, {"missing-z", 30, false},
        {"duplicate-y", 20, true}}};
    for (const bool binary : {false, true}) {
        const auto pathFor = [nonce, binary](const char* label) {
            return std::filesystem::temp_directory_path()
                / ("libdxfrw-mesh-coordinate-" + std::to_string(nonce)
                   + (binary ? "-binary-" : "-ascii-") + label + ".dxf");
        };
        const std::filesystem::path sourcePath = pathFor("source");
        std::error_code error;
        std::filesystem::remove(sourcePath, error);

        dx_data source;
        auto mesh = std::make_unique<DRW_Mesh>();
        mesh->vertices = {{1.0, 2.0, 3.0}, {4.0, 5.0, 6.0},
                          {7.0, 8.0, 9.0}};
        mesh->faces = {{0, 1, 2}};
        source.mBlock->ent.push_back(mesh.release());
        dx_iface writer;
        const bool exported = writer.fileExport(
            sourcePath.string(), DRW::AC1027, binary, &source, false);
        t.expect(exported, binary
            ? "generated binary MESH coordinate mutation source exports"
            : "generated ASCII MESH coordinate mutation source exports");

        for (const MeshCoordinateMutation& mutation : coordinateMutations) {
            const std::filesystem::path malformedPath = pathFor(mutation.name);
            std::filesystem::remove(malformedPath, error);
            const bool mutated = exported && editFirstMeshCoordinateTag(
                sourcePath, malformedPath, binary, mutation.code,
                mutation.duplicate);
            const std::string prefix = std::string(binary ? "binary " : "ASCII ")
                + "MESH " + mutation.name;
            t.expect(mutated, (prefix + " generated malformed input is available")
                                  .c_str());
            if (mutated) {
                dx_data decoded;
                MeshCallbackProbe reader;
                const bool imported = reader.fileImport(
                    malformedPath.string(), &decoded, false);
                t.expect(!imported && reader.meshCallbacks == 0u,
                         (prefix + " is rejected before mesh callback publication")
                             .c_str());
            }
            std::filesystem::remove(malformedPath, error);
        }
        std::filesystem::remove(sourcePath, error);
    }

    struct MeshTopologyControl {
        const char* name;
        DRW_Mesh mesh;
        bool expectedClosed;
    };
    std::vector<MeshTopologyControl> topologyControls;

    MeshTopologyControl openSurface{"open-quad", DRW_Mesh{}, false};
    openSurface.mesh.vertices = {{0.0, 0.0, 0.0}, {2.0, 0.0, 0.0},
                                 {2.0, 1.0, 0.0}, {0.0, 1.0, 0.0}};
    openSurface.mesh.faces = {{0, 1, 2, 3}};
    openSurface.mesh.edges = {{0, 1}, {1, 2}, {2, 3}, {3, 0}};
    topologyControls.push_back(openSurface);

    MeshTopologyControl concaveNgon{"concave-pentagon", DRW_Mesh{}, false};
    concaveNgon.mesh.vertices = {{0.0, 0.0, 0.0}, {3.0, 0.0, 0.0},
                                 {3.0, 3.0, 0.0}, {1.0, 1.0, 0.0},
                                 {0.0, 3.0, 0.0}};
    concaveNgon.mesh.faces = {{0, 1, 2, 3, 4}};
    concaveNgon.mesh.edges = {{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 0}};
    topologyControls.push_back(concaveNgon);

    MeshTopologyControl closedBox{"closed-box", DRW_Mesh{}, true};
    closedBox.mesh.vertices = {{0.0, 0.0, 0.0}, {2.0, 0.0, 0.0},
                               {2.0, 3.0, 0.0}, {0.0, 3.0, 0.0},
                               {0.0, 0.0, 4.0}, {2.0, 0.0, 4.0},
                               {2.0, 3.0, 4.0}, {0.0, 3.0, 4.0}};
    closedBox.mesh.faces = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4},
                            {3, 7, 6, 2}, {0, 4, 7, 3}, {1, 2, 6, 5}};
    closedBox.mesh.edges = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
                            {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    topologyControls.push_back(closedBox);

    for (const MeshTopologyControl& control : topologyControls) {
        for (const bool binary : {false, true}) {
            const std::filesystem::path path =
                std::filesystem::temp_directory_path()
                / ("libdxfrw-mesh-topology-" + std::to_string(nonce) + "-"
                   + control.name + (binary ? "-binary.dxf" : "-ascii.dxf"));
            std::error_code error;
            std::filesystem::remove(path, error);

            dx_data source;
            source.mBlock->ent.push_back(new DRW_Mesh(control.mesh));
            auto* following = new DRW_Line;
            following->basePoint = {31.0, 32.0, 33.0};
            following->secPoint = {41.0, 42.0, 43.0};
            source.mBlock->ent.push_back(following);

            dx_iface writer;
            const bool exported = writer.fileExport(
                path.string(), DRW::AC1027, binary, &source, false);
            const std::string format = binary ? "binary " : "ASCII ";
            const std::string prefix = format + control.name + " MESH ";
            t.expect(exported, (prefix + "exports").c_str());
            t.expect(exported && meshIdentityAndFollowingLineMatch(
                                     path, binary, DRW::AC1027, "MESH"),
                     (prefix + "retains native identity and following LINE wire framing")
                         .c_str());

            dx_data decoded;
            dx_iface reader;
            const bool imported = exported
                && reader.fileImport(path.string(), &decoded, false);
            const DRW_Mesh* decodedMesh = imported && decoded.mBlock != nullptr
                && !decoded.mBlock->ent.empty()
                ? dynamic_cast<const DRW_Mesh*>(decoded.mBlock->ent.front())
                : nullptr;
            t.expect(decodedMesh != nullptr
                         && decoded.sourceVersion == DRW::AC1027
                         && sameMeshPayload(*decodedMesh, control.mesh),
                     (prefix + "preserves exact typed cage topology").c_str());
            const DRW_Line* decodedLine = imported && decoded.mBlock != nullptr
                && decoded.mBlock->ent.size() == 2u
                ? dynamic_cast<const DRW_Line*>(decoded.mBlock->ent.back())
                : nullptr;
            t.expect(decodedLine != nullptr
                         && decodedLine->basePoint.x == 31.0
                         && decodedLine->secPoint.z == 43.0,
                     (prefix + "readback retains following LINE").c_str());

            if (decodedMesh != nullptr) {
                const MeshSurfaceMetrics metrics = measurePolygonMesh(*decodedMesh);
                t.expect(metrics.closedOriented == control.expectedClosed,
                         (prefix + "closedness is kept distinct from record validity")
                             .c_str());
                if (control.expectedClosed) {
                    t.expect(std::fabs(metrics.area - 52.0) < 1e-12
                                 && std::fabs(metrics.signedVolume - 24.0) < 1e-12,
                             (prefix + "matches independent 2x3x4 box area/volume")
                                 .c_str());
                }
            }
            std::filesystem::remove(path, error);
        }
    }
}

bool generateAmbiguousLwPolyline(const std::filesystem::path& path, bool binary, int mode) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    tags->setVersion("AC1027", true);
    tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1027");
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "SECTION");
    tags->writeString(2, "ENTITIES"); tags->writeString(0, "LWPOLYLINE");
    tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
    tags->writeString(100, "AcDbPolyline");
    if (mode != 3 && mode != 9) tags->writeInt32(90, 3);
    if (mode == 0) { // Grouped coordinates with a sparse, unbound width array.
        for (int i = 0; i < 3; ++i) tags->writeDouble(20, i + 2.);
        for (int i = 0; i < 3; ++i) tags->writeDouble(10, i + 1.);
        tags->writeDouble(40, .5);
    } else if (mode == 3) { // Count follows fully interleaved vertices and optional fields.
        for (int i = 0; i < 3; ++i) {
            tags->writeDouble(10, i + 1.);tags->writeDouble(20, i + 2.);
            if (i == 1) tags->writeDouble(42, .5);
        }
        tags->writeInt32(90, 3);
    } else if (mode >= 4 && mode <= 9) {
        if (mode == 7) { // Grouped coordinates; one Y component is absent.
            for (int i = 0; i < 3; ++i) tags->writeDouble(10, i + 1.);
            for (int i = 0; i < 2; ++i) tags->writeDouble(20, i + 2.);
        } else {
            for (int i = 0; i < 3; ++i) {
                tags->writeDouble(10, i + 1.);
                if (mode == 8 || i != (mode == 9 ? 1 : mode - 4))
                    tags->writeDouble(20, mode == 8 ? 0. : i + 2.);
            }
        }
    } else { // An interleaved record then a contradictory coordinate or duplicate field.
        tags->writeDouble(10, 1.); tags->writeDouble(20, 2.); tags->writeDouble(40, .5);
        if (mode == 1) {tags->writeDouble(10, 2.); tags->writeDouble(10, 3.);}
        else {tags->writeDouble(40, .75); tags->writeDouble(10, 2.); tags->writeDouble(20, 3.);}
    }
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

void testLwPolylinePointComponentOrder(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::string format = binary ? "binary" : "ASCII";
        const std::filesystem::path sourcePath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-lwpolyline-order-" + std::to_string(nonce)
               + (binary ? "-binary-source.dxf" : "-ascii-source.dxf"));
        const std::filesystem::path reorderedPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-lwpolyline-order-" + std::to_string(nonce)
               + (binary ? "-binary-reordered.dxf" : "-ascii-reordered.dxf"));
        std::error_code error;
        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(reorderedPath, error);

        dx_data source;
        auto polyline = std::make_unique<DRW_LWPolyline>();
        polyline->flags = 1;
        polyline->width = 0.125;
        polyline->elevation = 4.5;
        const std::array<DRW_Vertex2D, 3> vertices{{
            DRW_Vertex2D(1.25, 2.5, 0.3),
            DRW_Vertex2D(3.5, 4.75, -0.6),
            DRW_Vertex2D(6.25, 8.5, 0.9)}};
        const std::array<double, 3> startWidths{{0.1, 0.4, 0.7}};
        const std::array<double, 3> endWidths{{0.2, 0.5, 0.8}};
        const std::array<int, 3> identifiers{{101, 202, 303}};
        for (std::size_t index = 0; index < vertices.size(); ++index) {
            polyline->addVertex(vertices[index]);
            auto& vertex = *polyline->vertlist.back();
            vertex.stawidth = startWidths[index];
            vertex.endwidth = endWidths[index];
            vertex.identifier = identifiers[index];
        }
        source.mBlock->ent.push_back(polyline.release());
        auto* following = new DRW_Line;
        following->basePoint = {11.0, 12.0, 13.0};
        following->secPoint = {14.0, 15.0, 16.0};
        source.mBlock->ent.push_back(following);

        dx_iface writer;
        const bool exported = writer.fileExport(
            sourcePath.string(), DRW::AC1027, binary, &source, false);
        t.expect(exported, (format + " generated LWPOLYLINE source exports")
                              .c_str());
        const bool reordered = exported && reorderFirstLwPolylineVertexFields(
            sourcePath, reorderedPath, binary, vertices.size());
        t.expect(reordered,
                 (format + " LWPOLYLINE per-vertex fields can be permuted")
                     .c_str());

        dx_data decoded;
        dx_iface reader;
        const bool imported = reordered
            && reader.fileImport(reorderedPath.string(), &decoded, false);
        const DRW_LWPolyline* decodedPolyline = imported
                && decoded.mBlock != nullptr && !decoded.mBlock->ent.empty()
            ? dynamic_cast<const DRW_LWPolyline*>(
                decoded.mBlock->ent.front()) : nullptr;
        const DRW_LWPolyline* expectedPolyline =
            source.mBlock != nullptr && !source.mBlock->ent.empty()
            ? dynamic_cast<const DRW_LWPolyline*>(
                source.mBlock->ent.front()) : nullptr;
        const DRW_Line* decodedLine = imported && decoded.mBlock != nullptr
                && decoded.mBlock->ent.size() == 2u
            ? dynamic_cast<const DRW_Line*>(decoded.mBlock->ent.back())
            : nullptr;
        t.expect(imported && decodedPolyline != nullptr
                     && expectedPolyline != nullptr
                     && sameLwPolylinePayload(*decodedPolyline,
                                              *expectedPolyline),
                 (format + " LWPOLYLINE component order preserves exact vertices, widths, bulges and identifiers")
                     .c_str());
        t.expect(decodedLine != nullptr
                     && decodedLine->basePoint.x == 11.0
                     && decodedLine->secPoint.z == 16.0,
                 (format + " LWPOLYLINE permutation preserves following LINE")
                     .c_str());

        struct PolylineCallbackProbe final : dx_iface {
            std::size_t callbacks {0};
            void addLWPolyline(const DRW_LWPolyline&) override {
                ++callbacks;
            }
        };
        const std::filesystem::path malformedPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-lwpolyline-order-" + std::to_string(nonce)
               + (binary ? "-binary-overcount.dxf" : "-ascii-overcount.dxf"));
        std::filesystem::remove(malformedPath, error);
        const bool malformedWritten = exported && duplicateFirstLwPolylineField(
            sourcePath, malformedPath, binary, 20);
        dx_data malformedData;
        PolylineCallbackProbe malformedReader;
        const bool malformedImported = malformedWritten
            && malformedReader.fileImport(malformedPath.string(),
                                          &malformedData, false);
        t.expect(malformedWritten && !malformedImported
                     && malformedReader.callbacks == 0u,
                 (format + " LWPOLYLINE excess repeated Y is rejected before callback publication")
                     .c_str());
        auto* sourcePolyline = dynamic_cast<DRW_LWPolyline*>(source.mBlock->ent.front());
        for (auto modern : {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
            dx_data readback; dx_iface modernReader;
            const bool roundtrip = writer.fileExport(reorderedPath.string(), modern, binary, &source, false)
                && modernReader.fileImport(reorderedPath.string(), &readback, false);
            const auto* readPolyline = roundtrip && readback.mBlock != nullptr && !readback.mBlock->ent.empty()
                ? dynamic_cast<const DRW_LWPolyline*>(readback.mBlock->ent.front()) : nullptr;
            t.expect(readPolyline != nullptr && sourcePolyline != nullptr
                         && sameLwPolylinePayload(*readPolyline, *sourcePolyline)
                         && readback.mBlock->ent.size() == 2u,
                     (format + " modern LWPOLYLINE retains exact vertex IDs and following LINE").c_str());
        }
        for (auto older : {DRW::AC1014, DRW::AC1015, DRW::AC1018, DRW::AC1021}) {
            { std::ofstream sentinel(reorderedPath, std::ios::binary | std::ios::trunc); sentinel << "unchanged"; }
            const bool rejected = !writer.fileExport(reorderedPath.string(), older, binary, &source, false);
            std::ifstream preserved(reorderedPath, std::ios::binary);
            const std::string contents(std::istreambuf_iterator<char>(preserved), {});
            bool idsPreserved = sourcePolyline != nullptr;
            if (sourcePolyline != nullptr) {
                for (std::size_t i = 0; i < identifiers.size(); ++i)
                    idsPreserved &= sourcePolyline->vertlist[i]->identifier == identifiers[i];
            }
            t.expect(rejected && contents == "unchanged" && idsPreserved,
                     (format + " older LWPOLYLINE rejects nonzero vertex IDs without mutating caller or destination").c_str());
            if (sourcePolyline != nullptr)
                for (const auto& vertex : sourcePolyline->vertlist) vertex->identifier = 0;
            dx_data retried; dx_iface retryReader;
            const bool retry = writer.fileExport(reorderedPath.string(), older, binary, &source, false)
                && retryReader.fileImport(reorderedPath.string(), &retried, false);
            const auto* retryPolyline = retry && retried.mBlock != nullptr && !retried.mBlock->ent.empty()
                ? dynamic_cast<const DRW_LWPolyline*>(retried.mBlock->ent.front()) : nullptr;
            t.expect(retryPolyline != nullptr && sourcePolyline != nullptr
                         && sameLwPolylinePayload(*retryPolyline, *sourcePolyline)
                         && retried.mBlock->ent.size() == 2u,
                     (format + " older LWPOLYLINE corrected same-adapter retry preserves geometry and following LINE").c_str());
            if (sourcePolyline != nullptr)
                for (std::size_t i = 0; i < identifiers.size(); ++i)
                    sourcePolyline->vertlist[i]->identifier = identifiers[i];
        }
        struct IdentifierDiagnosticProbe final : dx_iface {
            DRW_LWPolyline* polyline = nullptr;
            bool accepted = true;
            void writeEntities() override { accepted = dxfW->writeLWPolyline(polyline); }
        } diagnosticAdapter;
        dx_data diagnosticData;
        diagnosticAdapter.cData = &diagnosticData;
        diagnosticAdapter.currentBlock = diagnosticData.mBlock;
        diagnosticAdapter.polyline = sourcePolyline;
        { std::ofstream sentinel(reorderedPath, std::ios::binary | std::ios::trunc); sentinel << "unchanged"; }
        dxfRW diagnosticWriter(reorderedPath.string().c_str());
        diagnosticAdapter.dxfW = &diagnosticWriter;
        const bool refused = !diagnosticWriter.write(&diagnosticAdapter, DRW::AC1021, binary);
        const auto& omissions = diagnosticWriter.leftOut();
        const auto omission = omissions.find("LWPOLYLINE vertex identifiers (not qualified for this DXF version)");
        std::ifstream diagnosticFile(reorderedPath, std::ios::binary);
        t.expect(refused && !diagnosticAdapter.accepted && omissions.size() == 1u
                     && omission != omissions.end() && omission->second == 1u
                     && std::string(std::istreambuf_iterator<char>(diagnosticFile), {}) == "unchanged",
                 (format + " older LWPOLYLINE refusal reports the unqualified identifier field").c_str());
        if (sourcePolyline != nullptr)
            for (const auto& vertex : sourcePolyline->vertlist) vertex->identifier = 0;
        t.expect(diagnosticWriter.write(&diagnosticAdapter, DRW::AC1021, binary)
                     && diagnosticAdapter.accepted && diagnosticWriter.leftOut().empty(),
                 (format + " corrected same-writer retry clears the identifier diagnostic").c_str());
        dx_data sparse;
        auto sparsePolyline = std::make_unique<DRW_LWPolyline>();
        for (const auto& point : vertices) sparsePolyline->addVertex(point);
        for (const auto& vertex : sparsePolyline->vertlist) vertex->bulge = 0.;
        sparsePolyline->vertlist[0]->stawidth = .1;
        sparsePolyline->vertlist[2]->stawidth = .7;
        sparsePolyline->vertlist[1]->endwidth = .8;
        sparsePolyline->vertlist[1]->bulge = -.5;
        sparsePolyline->vertlist[2]->identifier = 303;
        sparse.mBlock->ent.push_back(sparsePolyline.release());
        auto* sparseFollowing = new DRW_Line;
        sparseFollowing->basePoint = {21.,22.,23.};sparseFollowing->secPoint = {24.,25.,26.};
        sparse.mBlock->ent.push_back(sparseFollowing);
        const auto* expectedSparse = static_cast<const DRW_LWPolyline*>(sparse.mBlock->ent.front());
        dx_data sparseRead; dx_iface sparseWriter, sparseReader;
        const bool sparseRoundtrip = sparseWriter.fileExport(reorderedPath.string(), DRW::AC1027, binary, &sparse, false)
            && sparseReader.fileImport(reorderedPath.string(), &sparseRead, false);
        const auto* actualSparse = sparseRoundtrip && sparseRead.mBlock != nullptr && !sparseRead.mBlock->ent.empty()
            ? dynamic_cast<const DRW_LWPolyline*>(sparseRead.mBlock->ent.front()) : nullptr;
        t.expect(actualSparse != nullptr && sameLwPolylinePayload(*actualSparse, *expectedSparse)
                     && sparseRead.mBlock->ent.size() == 2u
                     && sparseRead.mBlock->ent.back()->eType == DRW::LINE,
                 (format + " sparse LWPOLYLINE optional fields remain attached to their vertices").c_str());
        if (actualSparse != nullptr && decodedPolyline != nullptr) {
            auto copied = std::make_unique<DRW_LWPolyline>(*actualSparse);
            auto assigned = std::make_unique<DRW_LWPolyline>();
            *assigned = *decodedPolyline;
            copied->handle = DRW::NoHandle;assigned->handle = DRW::NoHandle;
            dx_data copiedData;
            copiedData.mBlock->ent.push_back(copied.release());
            copiedData.mBlock->ent.push_back(assigned.release());
            dx_iface copyWriter, copyReader;dx_data copyRead;
            const bool copiedRoundtrip = copyWriter.fileExport(malformedPath.string(), DRW::AC1027, binary, &copiedData, false)
                && copyReader.fileImport(malformedPath.string(), &copyRead, false);
            const auto* first = copiedRoundtrip && copyRead.mBlock->ent.size() == 2u
                ? dynamic_cast<const DRW_LWPolyline*>(copyRead.mBlock->ent.front()) : nullptr;
            const auto* second = copiedRoundtrip && copyRead.mBlock->ent.size() == 2u
                ? dynamic_cast<const DRW_LWPolyline*>(copyRead.mBlock->ent.back()) : nullptr;
            t.expect(first != nullptr && second != nullptr && sameLwPolylinePayload(*first, *actualSparse)
                         && sameLwPolylinePayload(*second, *decodedPolyline),
                     (format + " copied and assigned parsed LWPOLYLINEs reset parser-only flags").c_str());
        }
        auto* editableSparse = static_cast<DRW_LWPolyline*>(sparse.mBlock->ent.front());
        editableSparse->vertlist[1]->bulge = std::numeric_limits<double>::quiet_NaN();
        {std::ofstream sentinel(malformedPath, std::ios::binary | std::ios::trunc);sentinel << "unchanged";}
        const bool badSparseRefused = !sparseWriter.fileExport(malformedPath.string(), DRW::AC1027, binary, &sparse, false);
        std::ifstream sparseSentinel(malformedPath, std::ios::binary);
        t.expect(badSparseRefused
                     && std::string(std::istreambuf_iterator<char>(sparseSentinel), {}) == "unchanged"
                     && std::isnan(editableSparse->vertlist[1]->bulge)
                     && editableSparse->vertlist[2]->identifier == 303,
                 (format + " invalid sparse LWPOLYLINE leaves destination and caller intact").c_str());
        editableSparse->vertlist[1]->bulge = -.5;
        dx_data sparseRetry;dx_iface sparseRetryReader;
        const bool sparseRetried = sparseWriter.fileExport(malformedPath.string(), DRW::AC1027, binary, &sparse, false)
            && sparseRetryReader.fileImport(malformedPath.string(), &sparseRetry, false);
        const auto* sparseRetryPolyline = sparseRetried && sparseRetry.mBlock != nullptr && !sparseRetry.mBlock->ent.empty()
            ? dynamic_cast<const DRW_LWPolyline*>(sparseRetry.mBlock->ent.front()) : nullptr;
        t.expect(sparseRetryPolyline != nullptr && sameLwPolylinePayload(*sparseRetryPolyline, *editableSparse),
                 (format + " corrected same-writer sparse LWPOLYLINE retry retains each vertex").c_str());
        for (int mode = 0; mode < 3; ++mode) {
            PolylineCallbackProbe strictReader; dx_data rejectedData;
            const bool made = generateAmbiguousLwPolyline(malformedPath, binary, mode);
            const bool refused = made && !strictReader.fileImport(malformedPath.string(), &rejectedData, false);
            t.expect(refused && strictReader.callbacks == 0u,
                     (format + " ambiguous grouped, mixed or duplicate LWPOLYLINE fields refuse before callback").c_str());
            dx_data recovered;
            t.expect(strictReader.fileImport(sourcePath.string(), &recovered, false)
                         && strictReader.callbacks == 1u,
                     (format + " same-reader retry succeeds after ambiguous LWPOLYLINE refusal").c_str());
        }
        dx_data lateCountData;dx_iface lateCountReader;
        const bool lateCount = generateAmbiguousLwPolyline(malformedPath, binary, 3)
            && lateCountReader.fileImport(malformedPath.string(), &lateCountData, false);
        const auto* latePolyline = lateCount && lateCountData.mBlock != nullptr && !lateCountData.mBlock->ent.empty()
            ? dynamic_cast<const DRW_LWPolyline*>(lateCountData.mBlock->ent.front()) : nullptr;
        t.expect(latePolyline != nullptr && latePolyline->vertlist.size() == 3u
                     && latePolyline->vertlist[0]->bulge == 0.
                     && latePolyline->vertlist[1]->bulge == .5
                     && latePolyline->vertlist[2]->bulge == 0.,
                 (format + " LWPOLYLINE group 90 after vertices preserves sparse binding").c_str());
        for (int mode : {4,5,6,7,9}) {
            PolylineCallbackProbe missingReader;dx_data missingData;
            const bool missingRefused = generateAmbiguousLwPolyline(malformedPath, binary, mode)
                && !missingReader.fileImport(malformedPath.string(), &missingData, false);
            t.expect(missingRefused && missingReader.callbacks == 0u,
                     (format + " LWPOLYLINE missing Y refuses before callback").c_str());
            dx_data recovered;
            t.expect(missingReader.fileImport(sourcePath.string(), &recovered, false)
                         && missingReader.callbacks == 1u,
                     (format + " same-reader retry succeeds after missing Y").c_str());
        }
        dx_data zeroData;dx_iface zeroReader;
        const bool zeroRead = generateAmbiguousLwPolyline(malformedPath, binary, 8)
            && zeroReader.fileImport(malformedPath.string(), &zeroData, false);
        const auto* zeroPolyline = zeroRead && zeroData.mBlock != nullptr && !zeroData.mBlock->ent.empty()
            ? dynamic_cast<const DRW_LWPolyline*>(zeroData.mBlock->ent.front()) : nullptr;
        t.expect(zeroPolyline != nullptr && zeroPolyline->vertlist.size() == 3u
                     && std::all_of(zeroPolyline->vertlist.cbegin(),zeroPolyline->vertlist.cend(),
                         [](const auto& vertex){return vertex != nullptr && vertex->y == 0.;}),
                 (format + " explicit zero Y is valid for each LWPOLYLINE vertex").c_str());
        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(reorderedPath, error);
        std::filesystem::remove(malformedPath, error);
    }
}

void testTextObliqueDxfWireDegrees(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-text-oblique-wire-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        std::error_code error;
        std::filesystem::remove(path, error);

        dx_data source;
        auto text = std::make_unique<DRW_Text>();
        text->text = "ANGLE_WIRE";
        text->angle = 45.0;
        text->oblique = 30.0;
        source.mBlock->ent.push_back(text.release());
        auto* following = new DRW_Line;
        following->basePoint = {10.0, 20.0, 30.0};
        following->secPoint = {40.0, 50.0, 60.0};
        source.mBlock->ent.push_back(following);

        dx_iface writer;
        const bool exported = writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        t.expect(exported,
                 binary ? "generated binary TEXT oblique DXF exports"
                        : "generated ASCII TEXT oblique DXF exports");

        DxfTextWireFields fields;
        const bool scanned = exported
            && readDxfTextWireFields(path, binary, fields);
        t.expect(scanned && fields.hasRotation && fields.rotation == 45.0
                     && fields.hasOblique && fields.oblique == 30.0,
                 binary ? "binary TEXT raw groups 50/51 retain degree values"
                        : "ASCII TEXT raw groups 50/51 retain degree values");
        t.expect(scanned && fields.nextRecordIsLine
                     && fields.hasLineStartX && fields.lineStartX == 10.0
                     && fields.hasLineStartY && fields.lineStartY == 20.0
                     && fields.hasLineStartZ && fields.lineStartZ == 30.0
                     && fields.hasLineEndX && fields.lineEndX == 40.0
                     && fields.hasLineEndY && fields.lineEndY == 50.0
                     && fields.hasLineEndZ && fields.lineEndZ == 60.0,
                 binary ? "binary TEXT record framing preserves following LINE"
                        : "ASCII TEXT record framing preserves following LINE");
        std::filesystem::remove(path, error);
    }
}

bool writeTextOcsExtrusionControl(const std::filesystem::path& path,
                                 bool binary) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1027", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };
    const auto shortValue = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const auto writeOcsText = [&string, &real, &shortValue](
            const char* type, const char* text, const char* tag,
            double x, double y, double z,
            double alignX, double alignY, double alignZ) {
        return string(0, type) && string(100, "AcDbEntity")
            && string(8, "0") && string(100, "AcDbText")
            && real(10, x) && real(20, y) && real(30, z)
            && real(40, 1.0) && string(1, text) && real(50, 30.0)
            && real(41, 1.0) && real(51, 0.0) && string(7, "STANDARD")
            && shortValue(71, 0) && shortValue(72, 1)
            && real(11, alignX) && real(21, alignY) && real(31, alignZ)
            && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
            && string(100, "AcDbText")
            && shortValue(73, 2)
            && (tag == nullptr
                || (string(100, "AcDbAttribute") && string(2, tag)
                    && shortValue(70, 0)));
    };

    const bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1027")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "ENTITIES")
        && writeOcsText("TEXT", "OCS_TEXT", nullptr,
                        2.0, 3.0, 4.0, 5.0, 6.0, 7.0)
        && string(0, "INSERT") && string(100, "AcDbEntity")
        && string(8, "0") && string(100, "AcDbBlockReference")
        && string(2, "OCS_BLOCK") && real(10, 2.0) && real(20, 3.0)
        && real(30, 4.0) && shortValue(66, 1)
        && real(50, 30.0)
        && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
        && writeOcsText("ATTRIB", "OCS_ATTRIB", "OCS_TAG",
                        8.0, 9.0, 10.0, 11.0, 12.0, 13.0)
        && string(0, "SEQEND") && string(100, "AcDbEntity")
        && string(8, "0") && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

class DxfTextOcsExtrusionCapture final : public dx_iface {
public:
    void addHeader(const DRW_Header*) override {}
    void addText(const DRW_Text& value) override {
        ++textCallbacks;
        textBase = value.basePoint;
        textAlignment = value.secPoint;
        textExtrusion = value.extPoint;
        textAngle = value.angle;
    }
    void addInsert(const DRW_Insert& value) override {
        ++insertCallbacks;
        insertBase = value.basePoint;
        insertExtrusion = value.extPoint;
        insertAngle = value.angle;
        attributeCount = value.attlist.size();
        if (attributeCount != 1u || !value.attlist.front())
            return;
        const DRW_Attrib& attribute = *value.attlist.front();
        attributeBase = attribute.basePoint;
        attributeAlignment = attribute.secPoint;
        attributeExtrusion = attribute.extPoint;
        attributeAngle = attribute.angle;
    }

    std::size_t textCallbacks{0};
    std::size_t insertCallbacks{0};
    std::size_t attributeCount{0};
    DRW_Coord textBase;
    DRW_Coord textAlignment;
    DRW_Coord textExtrusion;
    double textAngle{0.0};
    DRW_Coord attributeBase;
    DRW_Coord attributeAlignment;
    DRW_Coord attributeExtrusion;
    double attributeAngle{0.0};
    DRW_Coord insertBase;
    DRW_Coord insertExtrusion;
    double insertAngle{0.0};
};

void testTextOcsExtrusion(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto equalPoint = [](const DRW_Coord& actual,
                               double x, double y, double z) {
        return actual.x == x && actual.y == y && actual.z == z;
    };
    for (const bool binary : {false, true}) {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-text-ocs-extrusion-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        std::error_code error;
        std::filesystem::remove(path, error);
        const bool generated = writeTextOcsExtrusionControl(path, binary);
        t.expect(generated,
                 binary ? "generated binary TEXT/ATTRIB OCS source is written"
                        : "generated ASCII TEXT/ATTRIB OCS source is written");

        for (const bool applyExtrusion : {false, true}) {
            DxfTextOcsExtrusionCapture capture;
            dxfRW reader(path.string().c_str());
            const bool read = generated
                && reader.read(&capture, applyExtrusion);
            const bool transformed = applyExtrusion;
            t.expect(read && capture.textCallbacks == 1u
                         && capture.insertCallbacks == 1u
                         && capture.attributeCount == 1u,
                     "TEXT and its owned INSERT/ATTRIB arrive at their callbacks");
            t.expect(read
                         && (transformed
                             ? equalPoint(capture.textBase, 4.0, 2.0, 3.0)
                                 && equalPoint(capture.textAlignment,
                                               7.0, 5.0, 6.0)
                                 && equalPoint(capture.attributeBase,
                                               10.0, 8.0, 9.0)
                                 && equalPoint(capture.attributeAlignment,
                                               13.0, 11.0, 12.0)
                             : equalPoint(capture.textBase, 2.0, 3.0, 4.0)
                                 && equalPoint(capture.textAlignment,
                                               5.0, 6.0, 7.0)
                                 && equalPoint(capture.attributeBase,
                                               8.0, 9.0, 10.0)
                                 && equalPoint(capture.attributeAlignment,
                                               11.0, 12.0, 13.0)),
                     "applyExtrusion controls OCS insertion and alignment conversion");
            t.expect(read
                         && equalPoint(capture.textExtrusion, 1.0, 0.0, 0.0)
                         && equalPoint(capture.attributeExtrusion,
                                       1.0, 0.0, 0.0)
                         && equalPoint(capture.insertExtrusion,
                                       1.0, 0.0, 0.0)
                         && capture.textAngle == 30.0
                         && capture.attributeAngle == 30.0,
                     "conversion retains normals and local text rotation");
            t.expect(read
                         && (transformed
                             ? equalPoint(capture.insertBase, 4.0, 2.0, 3.0)
                             : equalPoint(capture.insertBase, 2.0, 3.0, 4.0))
                         && std::abs(capture.insertAngle - 30.0 / ARAD)
                             < 1e-12,
                     "applyExtrusion controls INSERT OCS insertion conversion");
        }
        std::filesystem::remove(path, error);
    }
}

void testHatchOcsWcsCoordinateMapping(TestContext& t) {
    const auto equalPoint = [](const DRW_Coord& actual,
                               double x, double y, double z) {
        return std::abs(actual.x - x) < 1e-12
            && std::abs(actual.y - y) < 1e-12
            && std::abs(actual.z - z) < 1e-12;
    };

    DRW_Hatch hatch;
    hatch.basePoint = DRW_Coord(0.0, 0.0, 4.0);
    hatch.extPoint = DRW_Coord(1.0, 0.0, 0.0);
    const DRW_Coord localPoint(2.0, 3.0);
    const DRW_Coord localVector(2.0, 3.0);
    const DRW_Coord worldPoint = hatch.boundaryPointToWcs(localPoint);
    const DRW_Coord worldVector = hatch.boundaryVectorToWcs(localVector);
    t.expect(equalPoint(worldPoint, 4.0, 2.0, 3.0),
             "HATCH OCS boundary point includes elevation and arbitrary normal");
    t.expect(equalPoint(worldVector, 0.0, 2.0, 3.0),
             "HATCH OCS boundary vector maps without elevation translation");
    t.expect(equalPoint(localPoint, 2.0, 3.0, 0.0)
                 && equalPoint(hatch.basePoint, 0.0, 0.0, 4.0)
                 && equalPoint(hatch.extPoint, 1.0, 0.0, 0.0),
             "HATCH mapping preserves its input and stored OCS frame");

    DRW_MPolygon mpolygon;
    mpolygon.basePoint = DRW_Coord(0.0, 0.0, 4.0);
    mpolygon.extPoint = DRW_Coord(2.0, 0.0, 0.0);
    t.expect(equalPoint(mpolygon.boundaryPointToWcs(localPoint),
                        4.0, 2.0, 3.0),
             "MPOLYGON inherits HATCH mapping and normalizes the extrusion");

    hatch.basePoint = DRW_Coord(0.0, 0.0, 4.0);
    hatch.extPoint = DRW_Coord(0.0, 0.0, -1.0);
    t.expect(equalPoint(hatch.boundaryPointToWcs(localPoint),
                        -2.0, 3.0, -4.0),
             "negative WCS Z extrusion follows the arbitrary-axis rule");

    hatch.extPoint = DRW_Coord(-0.5598695611870558,
                               -0.5866966310980342,
                                0.5850924179259470);
    const double largest = std::numeric_limits<double>::max();
    const DRW_Coord largeOcsVector(-0.8696819267698970 * largest,
                                    0.9829157734821004 * largest,
                                    0.14921939908714688 * largest);
    const DRW_Coord largeWcsVector =
        hatch.boundaryVectorToWcs(largeOcsVector);
    t.expect(std::isfinite(largeWcsVector.x)
                 && std::isfinite(largeWcsVector.y)
                 && std::isfinite(largeWcsVector.z)
                 && std::abs(largeWcsVector.x / largest
                             - (-0.31568660864772236)) < 1e-14
                 && std::abs(largeWcsVector.y / largest
                             - 0.9289141273359566) < 1e-14
                 && std::abs(largeWcsVector.z / largest
                             - 0.8844190238400710) < 1e-14,
             "HATCH OCS vector avoids overflowing an intermediate sum when the WCS result is finite");
    const DRW_Coord largeWcsPoint = hatch.boundaryPointToWcs(largeOcsVector);
    t.expect(std::isfinite(largeWcsPoint.x)
                 && std::isfinite(largeWcsPoint.y)
                 && std::isfinite(largeWcsPoint.z)
                 && std::abs(largeWcsPoint.x / largest
                             - (-0.31568660864772236)) < 1e-14
                 && std::abs(largeWcsPoint.y / largest
                             - 0.9289141273359566) < 1e-14
                 && std::abs(largeWcsPoint.z / largest
                             - 0.8844190238400710) < 1e-14,
             "HATCH OCS point avoids overflowing an intermediate sum when the WCS result is finite");

    hatch.extPoint = DRW_Coord(1.0, 1.0, 0.0);
    const DRW_Coord mixedScaleOcsVector(1.0e308, 1.0e-100, 1.0e308);
    const DRW_Coord mixedScaleWcsVector =
        hatch.boundaryVectorToWcs(mixedScaleOcsVector);
    t.expect(std::isfinite(mixedScaleWcsVector.x)
                 && std::isfinite(mixedScaleWcsVector.y)
                 && std::isfinite(mixedScaleWcsVector.z)
                 && std::abs(mixedScaleWcsVector.x / 1.0e308) < 1e-14
                 && std::abs(mixedScaleWcsVector.y / 1.0e308
                             - std::sqrt(2.0)) < 1e-14
                 && mixedScaleWcsVector.z == 1.0e-100,
             "HATCH OCS mapping preserves a tiny component after large terms cancel");
    const DRW_Coord subnormalScaleWcsVector = hatch.boundaryVectorToWcs(
        DRW_Coord(1.0e308, 1.0e-15, 1.0e308));
    t.expect(subnormalScaleWcsVector.z == 1.0e-15,
             "HATCH OCS mapping avoids subnormal scaling error in a representable component");

    const double maximum = std::numeric_limits<double>::max();
    hatch.basePoint.z = 0.6 * maximum;
    const DRW_Coord mixedScaleElevatedPoint = hatch.boundaryPointToWcs(
        DRW_Coord(0.0, 1.0e-100, 0.6 * maximum));
    const double elevatedComponent = (1.2 / std::sqrt(2.0)) * maximum;
    t.expect(std::isfinite(mixedScaleElevatedPoint.x)
                 && std::isfinite(mixedScaleElevatedPoint.y)
                 && std::isfinite(mixedScaleElevatedPoint.z)
                 && std::abs(mixedScaleElevatedPoint.x / maximum
                             - elevatedComponent / maximum) < 1e-14
                 && std::abs(mixedScaleElevatedPoint.y / maximum
                             - elevatedComponent / maximum) < 1e-14
                 && mixedScaleElevatedPoint.z == 1.0e-100,
             "HATCH elevated OCS mapping preserves a tiny component when Z addition overflows");
    const DRW_Coord subnormalScaleElevatedPoint = hatch.boundaryPointToWcs(
        DRW_Coord(0.0, 1.0e-15, 0.6 * maximum));
    t.expect(subnormalScaleElevatedPoint.z == 1.0e-15,
             "HATCH elevated OCS mapping avoids subnormal scaling error in a representable component");

    hatch.extPoint = DRW_Coord(1.0, 1.0, 1.0);
    hatch.basePoint.z = 0.6 * maximum;
    const DRW_Coord positiveElevatedOverflow =
        hatch.boundaryPointToWcs(DRW_Coord(0.0, 0.0, 0.6 * maximum));
    const double expectedPositive = (1.2 / std::sqrt(3.0)) * maximum;
    t.expect(std::isfinite(positiveElevatedOverflow.x)
                 && std::isfinite(positiveElevatedOverflow.y)
                 && std::isfinite(positiveElevatedOverflow.z)
                 && std::abs(positiveElevatedOverflow.x / maximum
                             - expectedPositive / maximum) < 1e-14
                 && std::abs(positiveElevatedOverflow.y / maximum
                             - expectedPositive / maximum) < 1e-14
                 && std::abs(positiveElevatedOverflow.z / maximum
                             - expectedPositive / maximum) < 1e-14,
             "HATCH elevation and boundary Z avoid overflowing before a finite rotated WCS result");

    hatch.basePoint.z = -0.6 * maximum;
    const DRW_Coord negativeElevatedOverflow =
        hatch.boundaryPointToWcs(DRW_Coord(0.0, 0.0, -0.6 * maximum));
    const double expectedNegative = (-1.2 / std::sqrt(3.0)) * maximum;
    t.expect(std::isfinite(negativeElevatedOverflow.x)
                 && std::isfinite(negativeElevatedOverflow.y)
                 && std::isfinite(negativeElevatedOverflow.z)
                 && std::abs(negativeElevatedOverflow.x / maximum
                             - expectedNegative / maximum) < 1e-14
                 && std::abs(negativeElevatedOverflow.y / maximum
                             - expectedNegative / maximum) < 1e-14
                 && std::abs(negativeElevatedOverflow.z / maximum
                             - expectedNegative / maximum) < 1e-14,
             "HATCH negative elevation and boundary Z avoid overflowing before a finite rotated WCS result");
}

bool writeUnderlayOcsControl(const std::filesystem::path& path,
                             bool binary) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1027", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };
    const auto writeUnderlay = [&string, &real](
            const char* type, double x, double y, double z) {
        return string(0, type) && string(100, "AcDbEntity")
            && string(8, "0") && string(100, "AcDbUnderlayReference")
            && real(10, x) && real(20, y)
            && real(30, z) && real(41, 1.0) && real(42, 1.0)
            && real(43, 1.0) && real(50, 30.0)
            && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
            && real(11, -1.0) && real(21, -2.0)
            && real(11, 3.0) && real(21, 4.0);
    };
    const bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1027")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "ENTITIES")
        && writeUnderlay("PDFUNDERLAY", 2.0, 3.0, 4.0)
        && writeUnderlay("DGNUNDERLAY", -2.0, 5.0, 6.0)
        && writeUnderlay("DWFUNDERLAY", 9.0, -3.0, 7.0)
        && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

class DxfUnderlayOcsCapture final : public dx_iface {
public:
    struct UnderlayState {
        DRW_Underlay::Kind kind{DRW_Underlay::PDF};
        DRW_Coord position;
        DRW_Coord extrusion;
        double rotation{0.0};
        std::vector<DRW_Coord> clipBoundary;
    };

    void addHeader(const DRW_Header*) override {}
    void addUnderlay(const DRW_Underlay* value) override {
        if (value == nullptr)
            return;
        underlays.push_back({value->kind, value->position, value->extPoint,
                             value->rotation, value->clipBoundary});
    }

    std::vector<UnderlayState> underlays;
};

void testUnderlayOcsExtrusion(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto equalPoint = [](const DRW_Coord& actual,
                               double x, double y, double z) {
        return actual.x == x && actual.y == y && actual.z == z;
    };
    const std::array<DRW_Underlay::Kind, 3> kinds{{
        DRW_Underlay::PDF, DRW_Underlay::DGN, DRW_Underlay::DWF}};
    const std::array<DRW_Coord, 3> ocsPositions{{
        {2.0, 3.0, 4.0}, {-2.0, 5.0, 6.0}, {9.0, -3.0, 7.0}}};
    const std::array<DRW_Coord, 3> wcsPositions{{
        {4.0, 2.0, 3.0}, {6.0, -2.0, 5.0}, {7.0, 9.0, -3.0}}};

    for (const bool binary : {false, true}) {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-underlay-ocs-extrusion-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        std::error_code error;
        std::filesystem::remove(path, error);
        const bool generated = writeUnderlayOcsControl(path, binary);
        t.expect(generated,
                 binary ? "generated binary underlay OCS source is written"
                        : "generated ASCII underlay OCS source is written");

        for (const bool applyExtrusion : {false, true}) {
            DxfUnderlayOcsCapture capture;
            dxfRW reader(path.string().c_str());
            const bool read = generated
                && reader.read(&capture, applyExtrusion);
            t.expect(read && capture.underlays.size() == kinds.size(),
                     "PDF, DGN and DWF underlay callbacks are preserved");
            if (!read || capture.underlays.size() != kinds.size())
                continue;

            for (std::size_t i = 0; i < kinds.size(); ++i) {
                const auto& underlay = capture.underlays[i];
                const DRW_Coord& expected = applyExtrusion
                    ? wcsPositions[i] : ocsPositions[i];
                t.expect(underlay.kind == kinds[i]
                             && equalPoint(underlay.position, expected.x,
                                           expected.y, expected.z),
                         "applyExtrusion selects each underlay's OCS/WCS insertion point");
                t.expect(equalPoint(underlay.extrusion, 1.0, 0.0, 0.0)
                             && underlay.rotation == 30.0
                             && underlay.clipBoundary.size() == 2u
                             && underlay.clipBoundary[0].x == -1.0
                             && underlay.clipBoundary[0].y == -2.0
                             && underlay.clipBoundary[1].x == 3.0
                             && underlay.clipBoundary[1].y == 4.0,
                         "normal, local rotation and clipping rectangle are preserved");
            }
        }
        std::filesystem::remove(path, error);
    }
}

void testUnderlayDxfAllocationFailure(TestContext& t) {
    const auto parseRecord = [](DRW_Underlay& underlay, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return underlay.parseCode(code, reader);
    };

    {
        DRW_Underlay underlay;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(underlay, 11, "1.25", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = underlay.clipBoundary.empty();
        const bool retried = parseRecord(underlay, 11, "1.25")
            && parseRecord(underlay, 21, "2.5")
            && underlay.clipBoundary.size() == 1u
            && underlay.clipBoundary.front().x == 1.25
            && underlay.clipBoundary.front().y == 2.5;
        t.expect(rejected && failedOnce && rolledBack && retried,
                 "UNDERLAY clip vertex growth preserves the occurrence index for retry");
    }

    {
        DRW_Underlay underlay;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(underlay, 170, "1", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool retried = parseRecord(underlay, 170, "1")
            && parseRecord(underlay, 12, "3.75")
            && parseRecord(underlay, 22, "4.5")
            && underlay.inverseClipBoundary.size() == 1u
            && underlay.inverseClipBoundary.front().x == 3.75
            && underlay.inverseClipBoundary.front().y == 4.5;
        t.expect(rejected && failedOnce && retried,
                 "UNDERLAY inverse-clip count commits only after reservation and retries");
    }

    {
        DRW_Underlay underlay;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(underlay, 12, "3.75", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = underlay.inverseClipBoundary.empty();
        const bool retried = parseRecord(underlay, 12, "3.75")
            && parseRecord(underlay, 22, "4.5")
            && underlay.inverseClipBoundary.size() == 1u
            && underlay.inverseClipBoundary.front().x == 3.75
            && underlay.inverseClipBoundary.front().y == 4.5;
        t.expect(rejected && failedOnce && rolledBack && retried,
                 "UNDERLAY inverse-clip vertex growth is retryable after allocation failure");
    }
}

bool writeDimensionOcsControl(const std::filesystem::path& path,
                             bool binary) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1027", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };
    const auto shortValue = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const auto common = [&string, &real, &shortValue](
            int type, const char* blockName, const DRW_Coord& definition,
            const DRW_Coord& text, const DRW_Coord& clone) {
        return string(0, "DIMENSION") && string(100, "AcDbEntity")
            && string(8, "0") && string(100, "AcDbDimension")
            && string(2, blockName) && shortValue(70, type | 32)
            && real(10, definition.x) && real(20, definition.y)
            && real(30, definition.z) && real(11, text.x)
            && real(21, text.y) && real(31, text.z)
            && real(12, clone.x) && real(22, clone.y)
            && real(32, clone.z) && string(1, "<>")
            && string(3, "STANDARD");
    };
    const bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1027")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "ENTITIES")
        && common(0, "*D1", {20.0, 21.0, 22.0}, {2.0, 3.0, 4.0},
                  {5.0, 6.0, 7.0})
        && string(100, "AcDbAlignedDimension")
        && real(13, 30.0) && real(23, 31.0) && real(33, 32.0)
        && real(14, 40.0) && real(24, 41.0) && real(34, 42.0)
        && string(100, "AcDbRotatedDimension")
        && real(50, 15.0) && real(51, 10.0)
        && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
        && common(2, "*D2", {60.0, 61.0, 62.0}, {8.0, 9.0, 10.0},
                  {11.0, 12.0, 13.0})
        && string(100, "AcDb2LineAngularDimension")
        && real(13, 70.0) && real(23, 71.0) && real(33, 72.0)
        && real(14, 80.0) && real(24, 81.0) && real(34, 82.0)
        && real(15, 90.0) && real(25, 91.0) && real(35, 92.0)
        && real(16, 14.0) && real(26, 15.0) && real(36, 16.0)
        && real(50, 30.0) && real(51, 5.0)
        && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
        && common(1, "*D3", {100.0, 101.0, 102.0}, {18.0, 19.0, 20.0},
                  {21.0, 22.0, 23.0})
        && string(100, "AcDbAlignedDimension")
        && real(13, 110.0) && real(23, 111.0) && real(33, 112.0)
        && real(14, 120.0) && real(24, 121.0) && real(34, 122.0)
        && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
        && common(3, "*D4", {200.0, 201.0, 202.0}, {23.0, 24.0, 25.0},
                  {26.0, 27.0, 28.0})
        && string(100, "AcDbDiametricDimension")
        && real(15, 210.0) && real(25, 211.0) && real(35, 212.0)
        && real(40, 7.0)
        && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
        && common(4, "*D5", {300.0, 301.0, 302.0}, {28.0, 29.0, 30.0},
                  {31.0, 32.0, 33.0})
        && string(100, "AcDbRadialDimension")
        && real(15, 310.0) && real(25, 311.0) && real(35, 312.0)
        && real(40, 8.0)
        && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
        && common(5, "*D6", {400.0, 401.0, 402.0}, {33.0, 34.0, 35.0},
                  {36.0, 37.0, 38.0})
        && string(100, "AcDb3PointAngularDimension")
        && real(13, 410.0) && real(23, 411.0) && real(33, 412.0)
        && real(14, 420.0) && real(24, 421.0) && real(34, 422.0)
        && real(15, 430.0) && real(25, 431.0) && real(35, 432.0)
        && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
        && common(6, "*D7", {500.0, 501.0, 502.0}, {38.0, 39.0, 40.0},
                  {41.0, 42.0, 43.0})
        && string(100, "AcDbOrdinateDimension")
        && real(13, 510.0) && real(23, 511.0) && real(33, 512.0)
        && real(14, 520.0) && real(24, 521.0) && real(34, 522.0)
        && shortValue(71, 1)
        && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
        && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

class DxfDimensionOcsCapture final : public dx_iface {
public:
    struct DimensionState {
        int type{0};
        DRW_Coord definition;
        DRW_Coord text;
        DRW_Coord clone;
        DRW_Coord first;
        DRW_Coord second;
        DRW_Coord third;
        DRW_Coord arc;
        DRW_Coord extrusion;
        double angle{0.0};
        double horizontalDirection{0.0};
    };

    void addHeader(const DRW_Header*) override {}
    void addDimAlign(const DRW_DimAligned* value) override {
        recordCommon(value);
        dimensions.back().first = value->getDef1Point();
        dimensions.back().second = value->getDef2Point();
    }
    void addDimLinear(const DRW_DimLinear* value) override {
        DimensionState state;
        state.type = value->type & 0x07;
        state.definition = value->getDefPoint();
        state.text = value->getTextPoint();
        state.clone = value->getClonepoint();
        state.first = value->getDef1Point();
        state.second = value->getDef2Point();
        state.extrusion = value->getExtrusion();
        state.angle = value->getAngle();
        state.horizontalDirection = value->getHDir();
        dimensions.push_back(state);
    }
    void addDimDiametric(const DRW_DimDiametric* value) override {
        recordCommon(value);
        dimensions.back().first = value->getDiameter1Point();
    }
    void addDimRadial(const DRW_DimRadial* value) override {
        recordCommon(value);
        dimensions.back().first = value->getDiameterPoint();
    }
    void addDimAngular(const DRW_DimAngular* value) override {
        DimensionState state;
        state.type = value->type & 0x07;
        state.definition = value->getDefPoint();
        state.text = value->getTextPoint();
        state.first = value->getFirstLine1();
        state.second = value->getFirstLine2();
        state.third = value->getSecondLine1();
        state.arc = value->getDimPoint();
        state.extrusion = value->getExtrusion();
        state.horizontalDirection = value->getHDir();
        dimensions.push_back(state);
    }
    void addDimAngular3P(const DRW_DimAngular3p* value) override {
        recordCommon(value);
        dimensions.back().first = value->getFirstLine();
        dimensions.back().second = value->getSecondLine();
        dimensions.back().third = value->getVertexPoint();
    }
    void addDimOrdinate(const DRW_DimOrdinate* value) override {
        recordCommon(value);
        dimensions.back().first = value->getFirstLine();
        dimensions.back().second = value->getSecondLine();
    }

    std::vector<DimensionState> dimensions;

private:
    void recordCommon(const DRW_Dimension* value) {
        DimensionState state;
        state.type = value->type & 0x07;
        state.definition = value->getDefPoint();
        state.text = value->getTextPoint();
        state.extrusion = value->getExtrusion();
        dimensions.push_back(state);
    }
};

void testDimensionOcsExtrusion(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto equalPoint = [](const DRW_Coord& actual,
                               double x, double y, double z) {
        return actual.x == x && actual.y == y && actual.z == z;
    };
    for (const bool binary : {false, true}) {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-dimension-ocs-extrusion-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        std::error_code error;
        std::filesystem::remove(path, error);
        const bool generated = writeDimensionOcsControl(path, binary);
        t.expect(generated,
                 binary ? "generated binary DIMENSION OCS source is written"
                        : "generated ASCII DIMENSION OCS source is written");

        for (const bool applyExtrusion : {false, true}) {
            DxfDimensionOcsCapture capture;
            dxfRW reader(path.string().c_str());
            const bool read = generated
                && reader.read(&capture, applyExtrusion);
            const std::array<int, 7> types{{0, 2, 1, 3, 4, 5, 6}};
            const std::array<DRW_Coord, 7> definitions{{
                {20.0, 21.0, 22.0}, {60.0, 61.0, 62.0},
                {100.0, 101.0, 102.0}, {200.0, 201.0, 202.0},
                {300.0, 301.0, 302.0}, {400.0, 401.0, 402.0},
                {500.0, 501.0, 502.0}}};
            const std::array<DRW_Coord, 7> textPoints{{
                {2.0, 3.0, 4.0}, {8.0, 9.0, 10.0},
                {18.0, 19.0, 20.0}, {23.0, 24.0, 25.0},
                {28.0, 29.0, 30.0}, {33.0, 34.0, 35.0},
                {38.0, 39.0, 40.0}}};
            const std::array<DRW_Coord, 7> firstPoints{{
                {30.0, 31.0, 32.0}, {70.0, 71.0, 72.0},
                {110.0, 111.0, 112.0}, {210.0, 211.0, 212.0},
                {310.0, 311.0, 312.0}, {410.0, 411.0, 412.0},
                {510.0, 511.0, 512.0}}};
            const std::array<DRW_Coord, 7> secondPoints{{
                {40.0, 41.0, 42.0}, {80.0, 81.0, 82.0},
                {120.0, 121.0, 122.0}, {0.0, 0.0, 0.0},
                {0.0, 0.0, 0.0}, {420.0, 421.0, 422.0},
                {520.0, 521.0, 522.0}}};
            const std::array<DRW_Coord, 7> thirdPoints{{
                {0.0, 0.0, 0.0}, {90.0, 91.0, 92.0},
                {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0},
                {0.0, 0.0, 0.0}, {430.0, 431.0, 432.0},
                {0.0, 0.0, 0.0}}};
            t.expect(read && capture.dimensions.size() == definitions.size(),
                     "all seven standard DIMENSION subtype callbacks are preserved");
            if (!read || capture.dimensions.size() != definitions.size())
                continue;

            const auto& linear = capture.dimensions[0];
            const auto& angular = capture.dimensions[1];
            for (std::size_t i = 0u; i < definitions.size(); ++i) {
                const auto& dimension = capture.dimensions[i];
                const DRW_Coord expectedText = applyExtrusion
                    ? DRW_Coord(textPoints[i].z, textPoints[i].x,
                                textPoints[i].y)
                    : textPoints[i];
                t.expect(dimension.type == types[i]
                             && equalPoint(dimension.definition,
                                           definitions[i].x,
                                           definitions[i].y,
                                           definitions[i].z)
                             && equalPoint(dimension.text, expectedText.x,
                                           expectedText.y, expectedText.z)
                             && equalPoint(dimension.first,
                                           firstPoints[i].x,
                                           firstPoints[i].y,
                                           firstPoints[i].z)
                             && equalPoint(dimension.second,
                                           secondPoints[i].x,
                                           secondPoints[i].y,
                                           secondPoints[i].z)
                             && equalPoint(dimension.third,
                                           thirdPoints[i].x,
                                           thirdPoints[i].y,
                                           thirdPoints[i].z)
                             && equalPoint(dimension.extrusion,
                                           1.0, 0.0, 0.0),
                         "standard DIMENSION subtype preserves WCS and converts OCS fields");
            }
            t.expect(equalPoint(linear.definition, 20.0, 21.0, 22.0)
                         && equalPoint(linear.first, 30.0, 31.0, 32.0)
                         && equalPoint(linear.second, 40.0, 41.0, 42.0)
                         && equalPoint(angular.definition, 60.0, 61.0, 62.0)
                         && equalPoint(angular.first, 70.0, 71.0, 72.0)
                         && equalPoint(angular.second, 80.0, 81.0, 82.0)
                         && equalPoint(angular.third, 90.0, 91.0, 92.0),
                     "WCS dimension definition points are unchanged");
            t.expect(applyExtrusion
                         ? equalPoint(linear.text, 4.0, 2.0, 3.0)
                             && equalPoint(linear.clone, 7.0, 5.0, 6.0)
                             && equalPoint(angular.text, 10.0, 8.0, 9.0)
                             && equalPoint(angular.arc, 16.0, 14.0, 15.0)
                         : equalPoint(linear.text, 2.0, 3.0, 4.0)
                             && equalPoint(linear.clone, 5.0, 6.0, 7.0)
                             && equalPoint(angular.text, 8.0, 9.0, 10.0)
                             && equalPoint(angular.arc, 14.0, 15.0, 16.0),
                     "applyExtrusion converts only the dimension OCS point fields");
            t.expect(equalPoint(linear.extrusion, 1.0, 0.0, 0.0)
                         && equalPoint(angular.extrusion, 1.0, 0.0, 0.0)
                         && linear.angle == 15.0
                         && linear.horizontalDirection == 10.0
                         && angular.horizontalDirection == 5.0,
                     "dimension normals and available local angles remain unchanged");
        }
        std::filesystem::remove(path, error);
    }
}

bool writePolylineOcsExtrusionControl(const std::filesystem::path& path,
                                     bool binary) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1027", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };
    const auto shortValue = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const auto vertex = [&string, &real, &shortValue](
            const char* subclass, int flags,
            double x, double y, double z) {
        return string(0, "VERTEX") && string(100, "AcDbEntity")
            && string(8, "0") && string(100, "AcDbVertex")
            && string(100, subclass) && real(10, x) && real(20, y)
            && real(30, z) && shortValue(70, flags);
    };
    const auto polyline = [&string, &real, &shortValue, &vertex](
            const char* subclass, int flags, double elevation,
            const char* vertexSubclass, int vertexFlags,
            const std::array<DRW_Coord, 2>& points) {
        return string(0, "POLYLINE") && string(100, "AcDbEntity")
            && string(8, "0") && string(100, subclass)
            && real(10, 0.0) && real(20, 0.0) && real(30, elevation)
            && shortValue(70, flags)
            && real(210, 1.0) && real(220, 0.0) && real(230, 0.0)
            && vertex(vertexSubclass, vertexFlags,
                      points[0].x, points[0].y, points[0].z)
            && vertex(vertexSubclass, vertexFlags,
                      points[1].x, points[1].y, points[1].z)
            && string(0, "SEQEND") && string(100, "AcDbEntity")
            && string(8, "0");
    };

    const std::array<DRW_Coord, 2> points2d{{
        {2.0, 3.0, 0.0}, {5.0, 6.0, 0.0}}};
    const std::array<DRW_Coord, 2> points3d{{
        {2.0, 3.0, 4.0}, {5.0, 6.0, 7.0}}};
    const bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1027")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "ENTITIES")
        && polyline("AcDb2dPolyline", 0, 4.0,
                    "AcDb2dVertex", 0, points2d)
        && polyline("AcDb3dPolyline", 8, 4.0,
                    "AcDb3dPolylineVertex", 32, points3d)
        && string(0, "LINE") && string(100, "AcDbEntity")
        && string(8, "0") && real(10, 20.0) && real(20, 21.0)
        && real(30, 22.0) && real(11, 23.0) && real(21, 24.0)
        && real(31, 25.0) && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

class DxfPolylineOcsExtrusionCapture final : public dx_iface {
public:
    struct PolylineState {
        int flags{0};
        DRW_Coord basePoint;
        DRW_Coord extrusion;
        std::vector<DRW_Coord> vertices;
    };

    void addHeader(const DRW_Header*) override {}
    void addPolyline(const DRW_Polyline& value) override {
        PolylineState state;
        state.flags = value.flags;
        state.basePoint = value.basePoint;
        state.extrusion = value.extPoint;
        for (const auto& vertex : value.vertlist) {
            if (vertex != nullptr)
                state.vertices.push_back(vertex->basePoint);
        }
        polylines.push_back(std::move(state));
    }
    void addLine(const DRW_Line& value) override {
        ++lineCallbacks;
        lineStart = value.basePoint;
        lineEnd = value.secPoint;
    }

    std::vector<PolylineState> polylines;
    std::size_t lineCallbacks{0};
    DRW_Coord lineStart;
    DRW_Coord lineEnd;
};

void testPolylineOcsExtrusion(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto equalPoint = [](const DRW_Coord& actual,
                               double x, double y, double z) {
        return actual.x == x && actual.y == y && actual.z == z;
    };
    for (const bool binary : {false, true}) {
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-polyline-ocs-extrusion-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        std::error_code error;
        std::filesystem::remove(path, error);
        const bool generated = writePolylineOcsExtrusionControl(path, binary);
        t.expect(generated,
                 binary ? "generated binary 2D/3D POLYLINE source is written"
                        : "generated ASCII 2D/3D POLYLINE source is written");

        for (const bool applyExtrusion : {false, true}) {
            DxfPolylineOcsExtrusionCapture capture;
            dxfRW reader(path.string().c_str());
            const bool read = generated
                && reader.read(&capture, applyExtrusion);
            t.expect(read && capture.polylines.size() == 2u
                         && capture.lineCallbacks == 1u,
                     "owned VERTEX/SEQEND chains preserve following LINE framing");
            if (!read || capture.polylines.size() != 2u)
                continue;

            const auto& polyline2d = capture.polylines[0];
            const auto& polyline3d = capture.polylines[1];
            t.expect(polyline2d.flags == 0 && polyline2d.vertices.size() == 2u
                         && polyline3d.flags == 8
                         && polyline3d.vertices.size() == 2u
                         && equalPoint(polyline2d.extrusion,
                                       1.0, 0.0, 0.0),
                     "2D and 3D polyline classes retain their flags and vertices");
            t.expect(equalPoint(capture.lineStart, 20.0, 21.0, 22.0)
                         && equalPoint(capture.lineEnd, 23.0, 24.0, 25.0),
                     "polyline extrusion handling leaves the next WCS entity intact");
            if (applyExtrusion) {
                t.expect(equalPoint(polyline2d.basePoint, 4.0, 0.0, 0.0)
                             && equalPoint(polyline2d.vertices[0],
                                           4.0, 2.0, 3.0)
                             && equalPoint(polyline2d.vertices[1],
                                           4.0, 5.0, 6.0),
                         "2D vertices use parent elevation and convert fully to WCS");
            } else {
                t.expect(equalPoint(polyline2d.basePoint, 0.0, 0.0, 4.0)
                             && equalPoint(polyline2d.vertices[0],
                                           2.0, 3.0, 0.0)
                             && equalPoint(polyline2d.vertices[1],
                                           5.0, 6.0, 0.0),
                         "disabled extrusion preserves the 2D polyline OCS model");
            }
            t.expect(equalPoint(polyline3d.basePoint, 0.0, 0.0, 4.0)
                         && equalPoint(polyline3d.vertices[0],
                                       2.0, 3.0, 4.0)
                         && equalPoint(polyline3d.vertices[1],
                                       5.0, 6.0, 7.0)
                         && equalPoint(polyline3d.extrusion,
                                       1.0, 0.0, 0.0),
                     "3D polyline WCS points are not transformed as OCS points");
        }
        std::filesystem::remove(path, error);
    }
}

void testDxfBinaryGroupWidthGuard(TestContext& t) {
    struct WrongWidthControl {
        int code;
        bool callInt16;
        const char* label;
    };
    constexpr std::array<WrongWidthControl, 3> wrongWidths{{
        {73, false, "Binary-DXF group 73 rejects a 32-bit write before emitting bytes"},
        {74, false, "Binary-DXF group 74 rejects a 32-bit write before emitting bytes"},
        {90, true, "Binary-DXF group 90 rejects a 16-bit write before emitting bytes"},
    }};

    for (const WrongWidthControl& control : wrongWidths) {
        std::ostringstream output(std::ios::binary | std::ios::out);
        dxfWriterBinary writer(&output);
        const bool accepted = control.callInt16
            ? writer.writeInt16(control.code, 7)
            : writer.writeInt32(control.code, 7);
        t.expect(!accepted && writer.hasWriteError() && output.str().empty(),
                 control.label);
    }

    std::ostringstream output(std::ios::binary | std::ios::out);
    dxfWriterBinary writer(&output);
    const bool written = writer.writeInt16(73, 0x1234)
        && writer.writeInt16(74, 0x2345)
        && writer.writeInt32(90, 0x12345678)
        && writer.writeInt32(93, 0x10203040)
        && writer.writeString(0, "END");
    t.expect(written && !writer.hasWriteError(),
             "Binary-DXF writer accepts valid I16/I32 group-code pairs");

    const std::array<unsigned char, 26> expected{{
        0x49, 0x00, 0x34, 0x12,             // 73: I16
        0x4A, 0x00, 0x45, 0x23,             // 74: I16
        0x5A, 0x00, 0x78, 0x56, 0x34, 0x12, // 90: I32
        0x5D, 0x00, 0x40, 0x30, 0x20, 0x10, // 93: I32
        0x00, 0x00, 'E', 'N', 'D', 0x00     // following string sentinel
    }};
    const std::string actual = output.str();
    const std::string expectedBytes(
        reinterpret_cast<const char*>(expected.data()), expected.size());
    t.expect(actual == expectedBytes,
             "Binary-DXF I16/I32 payload widths and following sentinel bytes are exact");
}

struct BinaryLwPolylineGroupWidths {
    int vertexCount = -1;
    int flags = -1;
    std::size_t vertexCountEnd = 0u;
    std::size_t flagsEnd = 0u;
    std::size_t dictionaryByteEnd = 0u;
    bool nextRecordIsLine = false;
    bool reachedEof = false;
};

bool readBinaryLwPolylineGroupWidths(
        const std::filesystem::path& path,
        BinaryLwPolylineGroupWidths& result) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    const std::string bytes(
        (std::istreambuf_iterator<char>(stream)),
        std::istreambuf_iterator<char>());
    constexpr std::size_t headerBytes = 22u;
    constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
    if (bytes.size() < headerBytes
        || bytes.compare(0, headerBytes, signature, headerBytes) != 0)
        return false;

    std::size_t offset = headerBytes;
    std::string recordName;
    bool sawLwPolyline = false;
    bool sawVertexCount = false;
    bool sawFlags = false;
    while (offset < bytes.size()) {
        if (bytes.size() - offset < 2u)
            return false;
        const int code = static_cast<unsigned char>(bytes[offset])
            | (static_cast<int>(static_cast<unsigned char>(bytes[offset + 1u]))
               << 8);
        offset += 2u;
        const std::size_t valueBegin = offset;
        std::string_view stringValue;
        if (code == 0) {
            if (!skipBinaryDxfGroupValue(bytes, code, offset, stringValue))
                return false;
            if (recordName == "LWPOLYLINE" && stringValue == "LINE")
                result.nextRecordIsLine = true;
            recordName.assign(stringValue.data(), stringValue.size());
            if (recordName == "LWPOLYLINE")
                sawLwPolyline = true;
            if (recordName == "EOF") {
                result.reachedEof = offset == bytes.size();
                break;
            }
            continue;
        }

        // Dictionary and XRECORD use a byte for these groups in Binary DXF;
        // all other group-280 fields retain their ordinary I16 width.
        if ((recordName == "DICTIONARY" && (code == 280 || code == 281))
            || (recordName == "XRECORD" && code >= 280 && code <= 289)) {
            if (offset >= bytes.size()) return false;
            ++offset;
            if (recordName == "DICTIONARY" && result.dictionaryByteEnd == 0u)
                result.dictionaryByteEnd = offset;
            continue;
        }

        if (recordName == "LWPOLYLINE" && (code == 70 || code == 90)) {
            const std::size_t expectedWidth = code == 70 ? 2u : 4u;
            const bool expectedKind = code == 70
                ? binaryDxfGroupHasInt16Value(code)
                : binaryDxfGroupHasInt32Value(code);
            if (!expectedKind
                || !skipBinaryDxfGroupValue(bytes, code, offset, stringValue)
                || offset - valueBegin != expectedWidth)
                return false;
            std::uint32_t rawValue = 0;
            for (std::size_t index = 0; index < expectedWidth; ++index) {
                rawValue |= static_cast<std::uint32_t>(
                    static_cast<unsigned char>(bytes[valueBegin + index]))
                    << (index * 8u);
            }
            if (code == 70) {
                if (sawFlags)
                    return false;
                result.flags = static_cast<int>(rawValue);
                result.flagsEnd = offset;
                sawFlags = true;
            } else {
                if (sawVertexCount)
                    return false;
                result.vertexCount = static_cast<int>(rawValue);
                result.vertexCountEnd = offset;
                sawVertexCount = true;
            }
            continue;
        }
        if (!skipBinaryDxfGroupValue(bytes, code, offset, stringValue))
            return false;
    }
    return result.reachedEof && sawLwPolyline && sawVertexCount && sawFlags;
}

void testLwPolylineBinaryGroupWidths(TestContext& t) {
    constexpr std::array<DRW::Version, 7> versions{{
        DRW::AC1014, DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032
    }};
    const auto nonce = std::chrono::steady_clock::now()
                           .time_since_epoch().count();
    std::size_t caseIndex = 0;
    for (const DRW::Version version : versions) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-binary-lwpolyline-width-"
               + std::to_string(nonce) + "-"
               + std::to_string(caseIndex++) + ".dxf");
        struct OutputCleanup {
            std::filesystem::path path;
            ~OutputCleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{output};

        dx_data source;
        auto polyline = std::make_unique<DRW_LWPolyline>();
        polyline->flags = 1;
        polyline->addVertex(DRW_Vertex2D(1.0, 2.0, 0.0));
        polyline->addVertex(DRW_Vertex2D(3.0, 4.0, 0.0));
        polyline->addVertex(DRW_Vertex2D(5.0, 6.0, 0.0));
        source.mBlock->ent.push_back(polyline.release());
        auto line = std::make_unique<DRW_Line>();
        line->basePoint = DRW_Coord(11.0, 12.0, 13.0);
        line->secPoint = DRW_Coord(14.0, 15.0, 16.0);
        source.mBlock->ent.push_back(line.release());

        dx_iface exporter;
        const bool exported = exporter.fileExport(
            output.string(), version, true, &source, false);
        t.expect(exported,
                 "generated Binary-DXF LWPOLYLINE family exports for target version");
        if (!exported)
            continue;

        BinaryLwPolylineGroupWidths widths;
        const bool scanned = readBinaryLwPolylineGroupWidths(output, widths);
        t.expect(scanned && widths.vertexCount == 3 && widths.flags == 1,
                 "Binary-DXF LWPOLYLINE group 90 is I32 and group 70 is I16");
        t.expect(scanned && widths.nextRecordIsLine && widths.reachedEof
                     && widths.dictionaryByteEnd != 0u,
                 "Binary-DXF LWPOLYLINE widths preserve following LINE and exact EOF framing");
        if (!scanned || widths.flagsEnd == 0u || widths.vertexCountEnd == 0u
            || widths.dictionaryByteEnd == 0u)
            continue;
        std::ifstream input(output, std::ios::binary);
        const std::string original{std::istreambuf_iterator<char>(input),
                                   std::istreambuf_iterator<char>()};
        input.close();
        const auto corrupted = output.string() + ".corrupted";
        OutputCleanup corruptedCleanup{corrupted};
        const auto rejectsWidthFault = [&](std::size_t end, bool removeByte) {
            if (end == 0u || end > original.size()) return false;
            std::string changed = original;
            if (removeByte) changed.erase(end - 1u, 1u);
            else changed.insert(end, 1u, '\0');
            {
                std::ofstream stream(corrupted, std::ios::binary | std::ios::trunc);
                stream.write(changed.data(), static_cast<std::streamsize>(changed.size()));
                if (!stream) return false;
            }
            BinaryLwPolylineGroupWidths rejected;
            return !readBinaryLwPolylineGroupWidths(corrupted, rejected);
        };
        t.expect(rejectsWidthFault(widths.flagsEnd, false),
                 "binary observer rejects an extra LWPOLYLINE group-70 byte");
        t.expect(rejectsWidthFault(widths.vertexCountEnd, true),
                 "binary observer rejects a missing LWPOLYLINE group-90 byte");
        t.expect(rejectsWidthFault(widths.dictionaryByteEnd, false),
                 "binary observer rejects an extra DICTIONARY byte");
    }
}
}
