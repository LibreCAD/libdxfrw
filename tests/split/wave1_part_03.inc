#line 6427 "tests/wave1_tests.cpp"
namespace {
void testLeaderAnnotationReferenceRemapping(TestContext& t) {
    constexpr std::uint32_t sourceHandle = 0x801u;
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {sourceHandle, 0xA81u}};
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            if (useResolver) {
                owner.setReferenceResolver([](std::uint32_t source) {
                    return source == sourceHandle ? 0xB81u : source;
                });
            }
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));

            DRW_Leader leader;
            leader.handle = 0x700u;
            leader.annotHandle = sourceHandle;
            const bool wrote = owner.writeLeader(&leader)
                && owner.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(
                output.str(), binary, ended,
                DxfClassifierProfile::StandaloneSafe);
            const std::string expected = useResolver ? "340:B81" : "340:A81";
            t.expect(wrote && ended
                         && std::count(tags.begin(), tags.end(), expected) == 1
                         && std::count_if(tags.begin(), tags.end(),
                                [](const std::string& tag) {
                                    return tag.rfind("340:", 0) == 0;
                                }) == 1,
                     useResolver
                         ? "LEADER annotation uses the final resolver identity"
                         : "LEADER annotation uses its explicit source-handle remap");
        }

        for (const std::uint32_t resolverResult : {0u}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setReferenceResolver(
                [resolverResult](std::uint32_t source) {
                    return source == sourceHandle ? resolverResult : source;
                });
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            owner.writer->writeString(1, "PRESERVED_PREFIX");
            const std::string before = output.str();
            DRW_Leader leader;
            leader.handle = 0x700u;
            leader.annotHandle = sourceHandle;
            t.expect(!owner.writeLeader(&leader) && output.str() == before,
                     "invalid LEADER annotation resolver result preserves destination");
        }

        std::ostringstream invalidRemapOutput;
        dxfRW invalidRemapOwner("");
        invalidRemapOwner.version = DRW::AC1032;
        invalidRemapOwner.binFile = binary;
        invalidRemapOwner.setHandleRemap(
            {{sourceHandle, static_cast<std::uint32_t>(DRW::NoHandle)}});
        invalidRemapOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&invalidRemapOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&invalidRemapOutput));
        invalidRemapOwner.writer->writeString(1, "PRESERVED_PREFIX");
        const std::string invalidRemapBefore = invalidRemapOutput.str();
        DRW_Leader invalidRemapLeader;
        invalidRemapLeader.handle = 0x700u;
        invalidRemapLeader.annotHandle = sourceHandle;
        t.expect(!invalidRemapOwner.writeLeader(&invalidRemapLeader)
                     && invalidRemapOutput.str() == invalidRemapBefore,
                 "NoHandle LEADER annotation remap preserves destination");
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1032;
        owner.binFile = binary;
        owner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        owner.writer->writeString(1, "PRESERVED_PREFIX");
        const std::string before = output.str();
        DRW_Leader leader;
        leader.handle = 0x700u;
        leader.annotHandle = sourceHandle;
        t.expect(!owner.writeLeader(&leader) && output.str() == before,
                 "unmapped LEADER annotation target preserves destination");
    }
}

void testEntityReferenceRemapping(TestContext& t) {
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0x801u, 0xA81u}, {0x802u, 0xA82u}, {0x803u, 0xA83u},
        {0x804u, 0xA84u}};
    const auto resolverValue = [](std::uint32_t source) {
        switch (source) {
        case 0x801u: return std::uint32_t{0xB81u};
        case 0x802u: return std::uint32_t{0xB82u};
        case 0x803u: return std::uint32_t{0xB83u};
        case 0x804u: return std::uint32_t{0xB84u};
        default: return source;
        }
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_Point point;
            point.material = 0x801u;
            point.fullVisualStyleHandle = 0x802u;
            point.plotStyle = static_cast<int>(0x803u);
            DRW_SectionObject section;
            section.m_sectionSettingsHandle = 0x804u;
            const bool wrote = owner.writePoint(&point)
                && owner.writeSectionObject(&section)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "typed entity references serialize");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::vector<std::pair<int, std::uint32_t>> observed;
            std::vector<std::pair<int, std::uint32_t>> sectionReferences;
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
                } else if (recordName == "POINT"
                           && (code == 347 || code == 348 || code == 390)) {
                    observed.emplace_back(code, reader->getHandleString());
                } else if (recordName == "SECTIONOBJECT" && code == 360) {
                    sectionReferences.emplace_back(
                        code, reader->getHandleString());
                }
            }
            const std::vector<std::pair<int, std::uint32_t>> expected =
                useResolver
                    ? std::vector<std::pair<int, std::uint32_t>>{
                          {347, 0xB81u}, {348, 0xB82u}, {390, 0xB83u}}
                    : std::vector<std::pair<int, std::uint32_t>>{
                          {347, 0xA81u}, {348, 0xA82u}, {390, 0xA83u}};
            const std::vector<std::pair<int, std::uint32_t>>
                expectedSectionReferences = {{360, useResolver
                    ? 0xB84u : 0xA84u}};
            t.expect(ended && observed == expected
                         && sectionReferences == expectedSectionReferences,
                     useResolver
                         ? "typed entity references emit final resolver identities"
                         : "typed entity references emit source-handle remaps");
        }
    }

    for (const bool binary : {false, true}) {
        for (const std::uint32_t unresolved : {
                 0u, static_cast<std::uint32_t>(DRW::NoHandle)}) {
            std::ostringstream failedOutput;
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.setReferenceResolver([unresolved](std::uint32_t source) {
                return source == 0x804u ? unresolved : source;
            });
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&failedOutput));
            DRW_SectionObject failedSection;
            failedSection.m_sectionSettingsHandle = 0x804u;
            t.expect(!failedOwner.writeSectionObject(&failedSection)
                         && failedOutput.str().empty(),
                     "unresolved SECTIONOBJECT settings target preserves destination");

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.setReferenceResolver(resolverValue);
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&retryOutput));
            DRW_SectionObject correctedSection;
            correctedSection.m_sectionSettingsHandle = 0x804u;
            t.expect(retryOwner.writeSectionObject(&correctedSection),
                     "SECTIONOBJECT accepts corrected fresh-writer retry");
        }
    }
}

void testLayerMaterialReferenceRemapping(TestContext& t) {
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0x801u, 0xA81u}};
    const auto resolverValue = [](std::uint32_t source) {
        return source == 0x801u ? std::uint32_t{0xB81u} : source;
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_Layer layer;
            layer.name = "REFERENCE_TEST";
            layer.handleMaterialS = "801";
            const bool wrote = owner.writeLayer(&layer)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "LAYER material reference serializes");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::vector<std::uint32_t> observed;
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
                } else if (recordName == "LAYER" && code == 347) {
                    observed.push_back(reader->getHandleString());
                }
            }
            const std::uint32_t expected = useResolver ? 0xB81u : 0xA81u;
            t.expect(ended && observed == std::vector<std::uint32_t>{expected},
                     useResolver
                         ? "LAYER material emits final resolver identity"
                         : "LAYER material emits source-handle remap");
        }
    }
}

void testSolidHistoryReferenceRemapping(TestContext& t) {
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0x901u, 0xA91u}};
    const auto resolverValue = [](std::uint32_t source) {
        return source == 0x901u ? std::uint32_t{0xB91u} : source;
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_ModelerGeometry solid(DRW::E3DSOLID);
            solid.m_historyHandle = 0x901u;
            DRW_ModelerGeometry historylessSolid(DRW::E3DSOLID);
            const bool wrote = owner.writeModelerGeometry(&solid)
                && owner.writeModelerGeometry(&historylessSolid)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "3DSOLID history reference serializes");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::vector<std::uint32_t> observed;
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
                } else if (recordName == "3DSOLID" && code == 350) {
                    observed.push_back(reader->getHandleString());
                }
            }
            const std::uint32_t expected = useResolver ? 0xB91u : 0xA91u;
            t.expect(ended && observed
                         == std::vector<std::uint32_t>{expected, 0u},
                     useResolver
                         ? "3DSOLID history emits resolver identity and preserves absent target"
                         : "3DSOLID history emits remap and preserves absent target");
        }
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1032;
        failedOwner.binFile = binary;
        failedOwner.setReferenceResolver([](std::uint32_t source) {
            return source == 0x901u ? std::uint32_t{0u} : source;
        });
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&output));

        DRW_ModelerGeometry solid(DRW::E3DSOLID);
        solid.m_historyHandle = 0x901u;
        const bool refused = !failedOwner.writeModelerGeometry(&solid);
        t.expect(refused && output.str().empty(),
                 "unresolved 3DSOLID history preserves destination");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setReferenceResolver([](std::uint32_t source) {
            return source == 0x901u ? std::uint32_t{0xB91u} : source;
        });
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&retryOutput));
        const bool retried = retryOwner.writeModelerGeometry(&solid);
        t.expect(retried,
                 "3DSOLID history accepts corrected fresh-writer retry");
        if (!retried)
            continue;

        std::istringstream input(retryOutput.str());
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(
                std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                std::make_unique<dxfReaderAscii>(&input));
        std::vector<std::uint32_t> observed;
        std::string recordName;
        int code = 0;
        while (reader->readRec(&code)) {
            if (code == 0)
                recordName = reader->getString();
            else if (recordName == "3DSOLID" && code == 350)
                observed.push_back(reader->getHandleString());
        }
        t.expect(observed == std::vector<std::uint32_t>{0xB91u},
                 "corrected 3DSOLID retry emits the resolver target");
    }
}

void testTableReferenceRemapping(TestContext& t) {
    const auto makeTable = []() {
        DRW_Table table;
        table.handle = 0xA900u;
        table.parentHandle = 0x1Fu;
        table.name = "*T901";
        table.m_hasSemanticContent = true;
        table.m_semanticContentComplete = true;
        table.m_tableStyleHandle = 0x901u;
        table.m_content.m_tableStyleHandle = 0x901u;
        table.m_ownerBlockRecordHandle = 0x902u;
        table.m_content.m_columns = {DRW_TableColumn{"", 3.0}};
        DRW_TableRow row;
        row.m_height = 1.0;
        DRW_TableCell cell;
        cell.m_type = 1;
        DRW_TableCellContent content;
        content.m_type = 1;
        content.m_text = "REFERENCE_TEST";
        cell.m_contents.push_back(content);
        row.m_cells.push_back(cell);
        table.m_content.m_rows.push_back(row);
        return table;
    };
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0x901u, 0xA91u}, {0x902u, 0xA92u}};
    const auto resolverValue = [](std::uint32_t source) {
        switch (source) {
        case 0x901u: return std::uint32_t{0xB91u};
        case 0x902u: return std::uint32_t{0xB92u};
        default: return source;
        }
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            owner.setResolvedTableStyleHandles({0x901u});
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));
            owner.writer->setVersion("AC1032", true);
            owner.writer->setCodePage("ANSI_1252");

            DRW_Table table = makeTable();
            const bool tableWritten = owner.writeTable(&table);
            const bool sentinelWritten = tableWritten
                && owner.writer->writeString(0, "WIRE_END");
            const bool wrote = tableWritten && sentinelWritten;
            t.expect(wrote, "TABLE references serialize");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::vector<std::pair<int, std::uint32_t>> observed;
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
                } else if (recordName == "ACAD_TABLE"
                           && (code == 342 || code == 343)) {
                    observed.emplace_back(code, reader->getHandleString());
                }
            }
            const std::vector<std::pair<int, std::uint32_t>> expected =
                useResolver
                    ? std::vector<std::pair<int, std::uint32_t>>{
                          {342, 0xB91u}, {343, 0xB92u}}
                    : std::vector<std::pair<int, std::uint32_t>>{
                          {342, 0xA91u}, {343, 0xA92u}};
            t.expect(ended && observed == expected,
                     useResolver
                         ? "TABLE style and owner emit final resolver identities"
                         : "TABLE style and owner emit source-handle remaps");
        }
    }

    for (const bool binary : {false, true}) {
        for (const std::uint32_t unresolved : {0x901u, 0x902u}) {
            std::ostringstream output;
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.setResolvedTableStyleHandles({0x901u});
            failedOwner.setReferenceResolver([unresolved](std::uint32_t source) {
                if (source == unresolved)
                    return std::uint32_t{0u};
                return source == 0x901u ? std::uint32_t{0xB91u}
                                        : std::uint32_t{0xB92u};
            });
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));
            failedOwner.writer->setVersion("AC1032", true);
            failedOwner.writer->setCodePage("ANSI_1252");
            DRW_Table table = makeTable();
            t.expect(!failedOwner.writeTable(&table) && output.str().empty(),
                     "unresolved TABLE style/owner target preserves destination");

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.setResolvedTableStyleHandles({0x901u});
            retryOwner.setReferenceResolver(resolverValue);
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&retryOutput));
            retryOwner.writer->setVersion("AC1032", true);
            retryOwner.writer->setCodePage("ANSI_1252");
            const bool retryWritten = retryOwner.writeTable(&table);
            t.expect(retryWritten,
                     "TABLE reference accepts corrected fresh-writer retry");
        }
    }
}

void testObjectOwnerReferenceRemapping(TestContext& t) {
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0x801u, 0xA81u}};
    const auto resolverValue = [](std::uint32_t source) {
        return source == 0x801u ? std::uint32_t{0xB81u} : source;
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));
            owner.writeObjectOwner(0x801u);
            const bool wrote = !owner.m_writeError
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "OBJECTS owner reference serializes");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::vector<std::uint32_t> observed;
            bool ended = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    if (reader->getString() == "WIRE_END") {
                        ended = true;
                        break;
                    }
                } else if (code == 330) {
                    observed.push_back(reader->getHandleString());
                }
            }
            const std::uint32_t expected = useResolver ? 0xB81u : 0xA81u;
            t.expect(ended && observed == std::vector<std::uint32_t>{expected},
                     useResolver
                         ? "OBJECTS owner emits final resolver identity"
                         : "OBJECTS owner emits source-handle remap");
        }
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1032;
        failedOwner.binFile = binary;
        failedOwner.setReferenceResolver([](std::uint32_t) {
            return std::uint32_t{0u};
        });
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&output));
        failedOwner.writeObjectOwner(0x801u);
        t.expect(failedOwner.m_writeError && output.str().empty(),
                 "unresolved OBJECTS owner preserves destination");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setReferenceResolver(resolverValue);
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&retryOutput));
        retryOwner.writeObjectOwner(0x801u);
        const bool retried = !retryOwner.m_writeError
            && retryOwner.writer->writeString(0, "WIRE_END");
        t.expect(retried,
                 "OBJECTS owner accepts corrected fresh-writer retry");
    }
}

void testBlockReferenceRemapping(TestContext& t) {
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0x801u, 0xA81u}, {0x802u, 0xA82u}, {0x803u, 0xA83u}};
    const auto resolverValue = [](std::uint32_t source) {
        switch (source) {
        case 0x801u: return std::uint32_t{0xB81u};
        case 0x802u: return std::uint32_t{0xB82u};
        case 0x803u: return std::uint32_t{0xB83u};
        default: return source;
        }
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream beginOutput;
            dxfRW beginOwner("");
            beginOwner.version = DRW::AC1032;
            beginOwner.binFile = binary;
            beginOwner.blockMap["REFERENCE_BLOCK"] = 0x900u;
            beginOwner.setHandleRemap(sourceToRemapped);
            if (useResolver)
                beginOwner.setReferenceResolver(resolverValue);
            beginOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&beginOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&beginOutput));
            beginOwner.writer->setVersion("AC1032", true);
            beginOwner.writer->setCodePage("ANSI_1252");
            DRW_Block block;
            block.name = "REFERENCE_BLOCK";
            block.material = 0x801u;
            block.fullVisualStyleHandle = 0x802u;
            const bool wroteBlock = beginOwner.writeBlock(&block)
                && beginOwner.writer->writeString(0, "WIRE_END");
            t.expect(wroteBlock, "BLOCK begin references serialize");
            if (wroteBlock) {
                std::istringstream input(beginOutput.str());
                std::unique_ptr<dxfReader> reader = binary
                    ? std::unique_ptr<dxfReader>(
                        std::make_unique<dxfReaderBinary>(&input))
                    : std::unique_ptr<dxfReader>(
                        std::make_unique<dxfReaderAscii>(&input));
                std::vector<std::pair<int, std::uint32_t>> observed;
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
                    } else if (recordName == "BLOCK"
                               && (code == 347 || code == 348)) {
                        observed.emplace_back(code,
                                              reader->getHandleString());
                    }
                }
                const std::vector<std::pair<int, std::uint32_t>> expected =
                    useResolver
                        ? std::vector<std::pair<int, std::uint32_t>>{
                              {347, 0xB81u}, {348, 0xB82u}}
                        : std::vector<std::pair<int, std::uint32_t>>{
                              {347, 0xA81u}, {348, 0xA82u}};
                t.expect(ended && observed == expected,
                         useResolver
                             ? "BLOCK begin emits final resolver identities"
                             : "BLOCK begin emits source-handle remaps");
            }

            std::ostringstream endOutput;
            dxfRW endOwner("");
            endOwner.version = DRW::AC1032;
            endOwner.binFile = binary;
            endOwner.setHandleRemap(sourceToRemapped);
            if (useResolver)
                endOwner.setReferenceResolver(resolverValue);
            endOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&endOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&endOutput));
            endOwner.writer->setVersion("AC1032", true);
            endOwner.writer->setCodePage("ANSI_1252");
            DRW_Block footer;
            footer.setIsEnd(true);
            footer.material = 0x801u;
            footer.fullVisualStyleHandle = 0x802u;
            footer.plotStyle = 0x803;
            const bool wroteEndFields =
                endOwner.writeBlockEndCommonFields(footer)
                && endOwner.writer->writeString(0, "WIRE_END");
            t.expect(wroteEndFields, "ENDBLK common references serialize");
            if (!wroteEndFields)
                continue;

            std::istringstream endInput(endOutput.str());
            std::unique_ptr<dxfReader> endReader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&endInput))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&endInput));
            std::vector<std::pair<int, std::uint32_t>> endObserved;
            std::string endRecord;
            bool end = false;
            int endCode = 0;
            while (endReader->readRec(&endCode)) {
                if (endCode == 0) {
                    endRecord = endReader->getString();
                    if (endRecord == "WIRE_END") {
                        end = true;
                        break;
                    }
                } else if (endCode == 347 || endCode == 348 || endCode == 390) {
                    endObserved.emplace_back(endCode,
                                             endReader->getHandleString());
                }
            }
            const std::vector<std::pair<int, std::uint32_t>> expectedEnd =
                useResolver
                    ? std::vector<std::pair<int, std::uint32_t>>{
                          {347, 0xB81u}, {348, 0xB82u}, {390, 0xB83u}}
                    : std::vector<std::pair<int, std::uint32_t>>{
                          {347, 0xA81u}, {348, 0xA82u}, {390, 0xA83u}};
            t.expect(end && endObserved == expectedEnd,
                     useResolver
                         ? "ENDBLK emits final resolver identities"
                         : "ENDBLK emits source-handle remaps");
        }
    }

    for (const bool binary : {false, true}) {
        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1032;
        failedOwner.binFile = binary;
        failedOwner.setReferenceResolver([](std::uint32_t source) {
            return source == 0x801u ? std::uint32_t{0u} : source;
        });
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&failedOutput));
        DRW_Block footer;
        footer.setIsEnd(true);
        footer.material = 0x801u;
        t.expect(!failedOwner.writeBlockEndCommonFields(footer)
                     && failedOutput.str().empty(),
                 "unresolved ENDBLK material preserves destination");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setReferenceResolver(resolverValue);
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&retryOutput));
        retryOwner.writer->setVersion("AC1032", true);
        retryOwner.writer->setCodePage("ANSI_1252");
        t.expect(retryOwner.writeBlockEndCommonFields(footer),
                 "ENDBLK common fields accept corrected fresh-writer retry");
    }

    for (const bool binary : {false, true}) {
        for (const std::uint32_t unresolved : {0x801u, 0x802u}) {
            std::ostringstream failedOutput;
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.blockMap["REFERENCE_BLOCK"] = 0x900u;
            failedOwner.setReferenceResolver([unresolved](std::uint32_t source) {
                return source == unresolved ? std::uint32_t{0u} : source;
            });
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&failedOutput));
            DRW_Block block;
            block.name = "REFERENCE_BLOCK";
            block.material = 0x801u;
            block.fullVisualStyleHandle = 0x802u;
            t.expect(!failedOwner.writeBlock(&block)
                         && failedOutput.str().empty(),
                     "unresolved BLOCK material/visual style preserves destination");

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.blockMap["REFERENCE_BLOCK"] = 0x900u;
            retryOwner.setReferenceResolver(resolverValue);
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&retryOutput));
            retryOwner.writer->setVersion("AC1032", true);
            retryOwner.writer->setCodePage("ANSI_1252");
            DRW_Block correctedBlock;
            correctedBlock.name = "REFERENCE_BLOCK";
            correctedBlock.material = 0x801u;
            correctedBlock.fullVisualStyleHandle = 0x802u;
            t.expect(retryOwner.writeBlock(&correctedBlock),
                     "BLOCK accepts corrected fresh-writer retry");
        }
    }
}

void testViewportReferenceRemapping(TestContext& t) {
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0x901u, 0xA91u}, {0x902u, 0xA92u}, {0x903u, 0xA93u},
        {0x904u, 0xA94u}, {0x905u, 0xA95u}, {0x906u, 0xA96u},
        {0x907u, 0xA97u}, {0x908u, 0xA98u}};
    const auto resolverValue = [](std::uint32_t source) {
        switch (source) {
        case 0x901u: return std::uint32_t{0xB91u};
        case 0x902u: return std::uint32_t{0xB92u};
        case 0x903u: return std::uint32_t{0xB93u};
        case 0x904u: return std::uint32_t{0xB94u};
        case 0x905u: return std::uint32_t{0xB95u};
        case 0x906u: return std::uint32_t{0xB96u};
        case 0x907u: return std::uint32_t{0xB97u};
        case 0x908u: return std::uint32_t{0xB98u};
        default: return source;
        }
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            owner.setResolvedBackgroundHandles({0x902u});
            owner.setResolvedSunHandles({0x908u});
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_Viewport viewport;
            viewport.frozenLayerHandles = {0x901u};
            viewport.backgroundHandle = 0x902u;
            viewport.shadePlotHandle = 0x903u;
            viewport.clipBoundaryHandle = 0x904u;
            viewport.namedUcsHandle = 0x905u;
            viewport.baseUcsHandle = 0x906u;
            viewport.visualStyleHandle = 0x907u;
            viewport.m_sunHandle = 0x908u;
            const bool wrote = owner.writeViewport(&viewport)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "VIEWPORT references serialize");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::vector<std::pair<int, std::uint32_t>> observed;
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
                } else if (recordName == "VIEWPORT"
                           && (code == 331 || code == 332 || code == 333
                               || code == 340 || code == 345 || code == 346
                               || code == 348 || code == 361)) {
                    observed.emplace_back(code, reader->getHandleString());
                }
            }
            const std::vector<int> codes = {
                331, 332, 333, 340, 345, 346, 348, 361};
            std::vector<std::pair<int, std::uint32_t>> expected = {{348, 0u}};
            for (std::size_t index = 0; index < codes.size(); ++index) {
                const std::uint32_t source = 0x901u
                    + static_cast<std::uint32_t>(index);
                const std::uint32_t value = useResolver
                    ? resolverValue(source) : sourceToRemapped.at(source);
                expected.emplace_back(codes[index], value);
            }
            t.expect(ended && observed == expected,
                     useResolver
                         ? "VIEWPORT fields emit final resolver identities"
                         : "VIEWPORT fields emit source-handle remaps");
        }
    }

    for (const bool binary : {false, true}) {
        for (const std::uint32_t unresolved : {
                 0x901u, 0x902u, 0x903u, 0x904u,
                 0x905u, 0x906u, 0x907u, 0x908u}) {
            std::ostringstream failedOutput;
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.setResolvedBackgroundHandles({0x902u});
            failedOwner.setResolvedSunHandles({0x908u});
            failedOwner.setReferenceResolver(
                [unresolved](std::uint32_t source) {
                    return source == unresolved ? 0u : source;
                });
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&failedOutput));
            DRW_Viewport failedViewport;
            failedViewport.frozenLayerHandles = {0x901u};
            failedViewport.backgroundHandle = 0x902u;
            failedViewport.shadePlotHandle = 0x903u;
            failedViewport.clipBoundaryHandle = 0x904u;
            failedViewport.namedUcsHandle = 0x905u;
            failedViewport.baseUcsHandle = 0x906u;
            failedViewport.visualStyleHandle = 0x907u;
            failedViewport.m_sunHandle = 0x908u;
            t.expect(!failedOwner.writeViewport(&failedViewport)
                         && failedOutput.str().empty(),
                     "unresolved VIEWPORT reference preserves destination");

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.setResolvedBackgroundHandles({0x902u});
            retryOwner.setResolvedSunHandles({0x908u});
            retryOwner.setReferenceResolver(resolverValue);
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&retryOutput));
            DRW_Viewport correctedViewport;
            correctedViewport.frozenLayerHandles = {0x901u};
            correctedViewport.backgroundHandle = 0x902u;
            correctedViewport.shadePlotHandle = 0x903u;
            correctedViewport.clipBoundaryHandle = 0x904u;
            correctedViewport.namedUcsHandle = 0x905u;
            correctedViewport.baseUcsHandle = 0x906u;
            correctedViewport.visualStyleHandle = 0x907u;
            correctedViewport.m_sunHandle = 0x908u;
            t.expect(retryOwner.writeViewport(&correctedViewport),
                     "VIEWPORT accepts corrected fresh-writer retry");
        }
    }

    for (const bool binary : {false, true}) {
        for (int invalidField = 0; invalidField < 3; ++invalidField) {
            std::ostringstream failedOutput;
            failedOutput << "KEEP";
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&failedOutput));
            DRW_Viewport invalidViewport;
            if (invalidField == 0)
                invalidViewport.renderMode = 7;
            else if (invalidField == 1)
                invalidViewport.defaultLightingType = 2;
            else
                invalidViewport.ucsOrthographicType = 7;
            t.expect(!failedOwner.writeViewport(&invalidViewport)
                         && failedOutput.str() == "KEEP",
                     "VIEWPORT refuses an undocumented enum without changing destination");
        }

        std::ostringstream validOutput;
        dxfRW validOwner("");
        validOwner.version = DRW::AC1032;
        validOwner.binFile = binary;
        validOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&validOutput))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&validOutput));
        DRW_Viewport validViewport;
        validViewport.renderMode = 6;
        validViewport.defaultLightingType = 1;
        validViewport.ucsOrthographicType = 6;
        const bool wrote = validOwner.writeViewport(&validViewport)
            && validOwner.writer->writeString(0, "WIRE_END");
        t.expect(wrote, "VIEWPORT accepts documented enum upper bounds");
        if (!wrote)
            continue;

        std::istringstream input(validOutput.str());
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(
                std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                std::make_unique<dxfReaderAscii>(&input));
        std::map<int, int> observed;
        std::string recordName;
        int code = 0;
        while (reader->readRec(&code)) {
            if (code == 0) {
                recordName = reader->getString();
                if (recordName == "WIRE_END")
                    break;
            } else if (recordName == "VIEWPORT"
                       && (code == 79 || code == 281 || code == 282)) {
                observed[code] = reader->getInt32();
            }
        }
        t.expect(observed == std::map<int, int>{{79, 6}, {281, 6}, {282, 1}},
                 "VIEWPORT upper-bound enum values read back exactly");
    }
}

void testVportReferenceRemapping(TestContext& t) {
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0xA100u, 0xAA00u}, {0x911u, 0xA11u}, {0x912u, 0xA12u},
        {0x913u, 0xA13u}, {0x914u, 0xA14u}, {0x915u, 0xA15u},
        {0x916u, 0xA16u}};
    const auto resolverValue = [](std::uint32_t source) {
        switch (source) {
        case 0x911u: return std::uint32_t{0xB11u};
        case 0x912u: return std::uint32_t{0xB12u};
        case 0x913u: return std::uint32_t{0xB13u};
        case 0x914u: return std::uint32_t{0xB14u};
        case 0x915u: return std::uint32_t{0xB15u};
        case 0x916u: return std::uint32_t{0xB16u};
        default: return source;
        }
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            owner.setResolvedBackgroundHandles({0x911u});
            owner.setResolvedSunHandles({0x915u});
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_Vport vport;
            vport.handle = 0xA100u;
            vport.name = "VIEWPORT_TEST";
            vport.backgroundHandle = 0x911u;
            vport.namedUcsHandle = 0x912u;
            vport.baseUcsHandle = 0x913u;
            vport.ucsOrthoType = 1;
            vport.visualStyleHandle = 0x914u;
            vport.m_sunHandle = 0x915u;
            vport.shadePlotHandle = 0x916u;
            const bool wrote = owner.writeVport(&vport)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "VPORT references serialize");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::vector<std::pair<int, std::uint32_t>> observed;
            std::uint32_t emittedRowHandle = 0u;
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
                } else if (recordName == "VPORT" && code == 5) {
                    emittedRowHandle = reader->getHandleString();
                } else if (recordName == "VPORT"
                           && (code == 332 || code == 333 || code == 345 || code == 346
                               || code == 348 || code == 361)) {
                    observed.emplace_back(code, reader->getHandleString());
                }
            }
            const std::vector<std::pair<int, std::uint32_t>> expected =
                useResolver
                    ? std::vector<std::pair<int, std::uint32_t>>{
                          {345, 0xB12u}, {346, 0xB13u}, {332, 0xB11u},
                          {333, 0xB16u}, {348, 0xB14u}, {361, 0xB15u}}
                    : std::vector<std::pair<int, std::uint32_t>>{
                          {345, 0xA12u}, {346, 0xA13u}, {332, 0xA11u},
                          {333, 0xA16u}, {348, 0xA14u}, {361, 0xA15u}};
            t.expect(ended && emittedRowHandle == 0xAA00u
                         && observed == expected,
                     useResolver
                         ? "VPORT fields emit final resolver identities"
                         : "VPORT fields emit source-handle remaps");
        }
    }

    for (const bool binary : {false, true}) {
        for (const std::uint32_t unresolved : {
                 0x911u, 0x912u, 0x913u, 0x914u, 0x915u, 0x916u}) {
            std::ostringstream failedOutput;
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.setResolvedBackgroundHandles({0x911u});
            failedOwner.setResolvedSunHandles({0x915u});
            failedOwner.setReferenceResolver(
                [unresolved](std::uint32_t source) {
                    return source == unresolved ? 0u : source;
                });
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&failedOutput));
            DRW_Vport failedVport;
            failedVport.handle = 0xA100u;
            failedVport.name = "VIEWPORT_TEST";
            failedVport.backgroundHandle = 0x911u;
            failedVport.namedUcsHandle = 0x912u;
            failedVport.baseUcsHandle = 0x913u;
            failedVport.ucsOrthoType = 1;
            failedVport.visualStyleHandle = 0x914u;
            failedVport.m_sunHandle = 0x915u;
            failedVport.shadePlotHandle = 0x916u;
            t.expect(!failedOwner.writeVport(&failedVport)
                         && failedOutput.str().empty(),
                     "unresolved VPORT reference preserves destination");

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.setResolvedBackgroundHandles({0x911u});
            retryOwner.setResolvedSunHandles({0x915u});
            retryOwner.setReferenceResolver(resolverValue);
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&retryOutput));
            DRW_Vport correctedVport;
            correctedVport.handle = 0xA100u;
            correctedVport.name = "VIEWPORT_TEST";
            correctedVport.backgroundHandle = 0x911u;
            correctedVport.namedUcsHandle = 0x912u;
            correctedVport.baseUcsHandle = 0x913u;
            correctedVport.ucsOrthoType = 1;
            correctedVport.visualStyleHandle = 0x914u;
            correctedVport.m_sunHandle = 0x915u;
            correctedVport.shadePlotHandle = 0x916u;
            t.expect(retryOwner.writeVport(&correctedVport),
                     "VPORT accepts corrected fresh-writer retry");
        }
    }

    for (const bool binary : {false, true}) {
        for (int invalidField = 0; invalidField < 2; ++invalidField) {
            std::ostringstream failedOutput;
            failedOutput << "KEEP";
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&failedOutput));
            DRW_Vport invalidVport;
            invalidVport.name = "ENUM_DOMAIN_TEST";
            if (invalidField == 0)
                invalidVport.renderMode = 7;
            else
                invalidVport.defaultLightingType = 2;
            t.expect(!failedOwner.writeVport(&invalidVport)
                         && failedOutput.str() == "KEEP",
                     "VPORT refuses an undocumented enum without changing destination");
        }

        std::ostringstream validOutput;
        dxfRW validOwner("");
        validOwner.version = DRW::AC1032;
        validOwner.binFile = binary;
        validOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&validOutput))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&validOutput));
        DRW_Vport validVport;
        validVport.name = "ENUM_DOMAIN_TEST";
        validVport.renderMode = 6u;
        validVport.defaultLightingType = 1u;
        const bool wrote = validOwner.writeVport(&validVport)
            && validOwner.writer->writeString(0, "WIRE_END");
        t.expect(wrote, "VPORT accepts documented enum upper bounds");
        if (!wrote)
            continue;

        std::istringstream input(validOutput.str());
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(
                std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                std::make_unique<dxfReaderAscii>(&input));
        std::map<int, int> observed;
        std::string recordName;
        int code = 0;
        while (reader->readRec(&code)) {
            if (code == 0) {
                recordName = reader->getString();
                if (recordName == "WIRE_END")
                    break;
            } else if (recordName == "VPORT"
                       && (code == 281 || code == 282)) {
                observed[code] = reader->getInt32();
            }
        }
        t.expect(observed == std::map<int, int>{{281, 6}, {282, 1}},
                 "VPORT upper-bound enum values read back exactly");
    }
}

void testViewReferenceRemapping(TestContext& t) {
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0xA200u, 0xAA20u}, {0x921u, 0xA21u}, {0x922u, 0xA22u},
        {0x923u, 0xA23u}, {0x924u, 0xA24u}, {0x925u, 0xA25u}};
    const auto resolverValue = [](std::uint32_t source) {
        switch (source) {
        case 0x921u: return std::uint32_t{0xB21u};
        case 0x922u: return std::uint32_t{0xB22u};
        case 0x923u: return std::uint32_t{0xB23u};
        case 0x924u: return std::uint32_t{0xB24u};
        case 0x925u: return std::uint32_t{0xB25u};
        default: return source;
        }
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            owner.setResolvedBackgroundHandles({0x921u});
            owner.setResolvedLiveSectionHandles({0x925u});
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_View view;
            view.handle = 0xA200u;
            view.name = "VIEW_TEST";
            view.hasUCS = true;
            view.ucsOrthoType = 1;
            view.m_backgroundHandle = 0x921u;
            view.m_visualStyleHandle = 0x922u;
            view.baseUCS_ID = 0x923u;
            view.namedUCS_ID = 0x924u;
            view.m_liveSectionHandle = 0x925u;
            const bool wrote = owner.writeView(&view)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "VIEW references serialize");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::vector<std::pair<int, std::uint32_t>> observed;
            std::uint32_t emittedRowHandle = 0u;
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
                } else if (recordName == "VIEW" && code == 5) {
                    emittedRowHandle = reader->getHandleString();
                } else if (recordName == "VIEW"
                           && (code == 332 || code == 334 || code == 345
                               || code == 346 || code == 348)) {
                    observed.emplace_back(code, reader->getHandleString());
                }
            }
            const std::vector<std::pair<int, std::uint32_t>> expected =
                useResolver
                    ? std::vector<std::pair<int, std::uint32_t>>{
                          {332, 0xB21u}, {334, 0xB25u}, {348, 0xB22u},
                          {346, 0xB23u}, {345, 0xB24u}}
                    : std::vector<std::pair<int, std::uint32_t>>{
                          {332, 0xA21u}, {334, 0xA25u}, {348, 0xA22u},
                          {346, 0xA23u}, {345, 0xA24u}};
            t.expect(ended && emittedRowHandle == 0xAA20u
                         && observed == expected,
                     useResolver
                         ? "VIEW fields emit final resolver identities"
                         : "VIEW fields emit source-handle remaps");
        }
    }

    for (const bool binary : {false, true}) {
        for (const std::uint32_t unresolved : {
                 0x921u, 0x922u, 0x923u, 0x924u}) {
            std::ostringstream failedOutput;
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.setResolvedBackgroundHandles({0x921u});
            failedOwner.setResolvedLiveSectionHandles({0x925u});
            failedOwner.setReferenceResolver(
                [unresolved](std::uint32_t source) {
                    return source == unresolved ? 0u : source;
                });
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&failedOutput));
            DRW_View failedView;
            failedView.handle = 0xA200u;
            failedView.name = "VIEW_TEST";
            failedView.hasUCS = true;
            failedView.ucsOrthoType = 1;
            failedView.m_backgroundHandle = 0x921u;
            failedView.m_visualStyleHandle = 0x922u;
            failedView.baseUCS_ID = 0x923u;
            failedView.namedUCS_ID = 0x924u;
            failedView.m_liveSectionHandle = 0x925u;
            t.expect(!failedOwner.writeView(&failedView)
                         && failedOutput.str().empty(),
                     "unresolved VIEW reference preserves destination");

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.setResolvedBackgroundHandles({0x921u});
            retryOwner.setResolvedLiveSectionHandles({0x925u});
            retryOwner.setReferenceResolver(resolverValue);
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&retryOutput));
            DRW_View correctedView;
            correctedView.handle = 0xA200u;
            correctedView.name = "VIEW_TEST";
            correctedView.hasUCS = true;
            correctedView.ucsOrthoType = 1;
            correctedView.m_backgroundHandle = 0x921u;
            correctedView.m_visualStyleHandle = 0x922u;
            correctedView.baseUCS_ID = 0x923u;
            correctedView.namedUCS_ID = 0x924u;
            correctedView.m_liveSectionHandle = 0x925u;
            t.expect(retryOwner.writeView(&correctedView),
                     "VIEW accepts corrected fresh-writer retry");
        }
    }

    for (const bool binary : {false, true}) {
        for (int invalidField = 0; invalidField < 2; ++invalidField) {
            std::ostringstream failedOutput;
            failedOutput << "KEEP";
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&failedOutput));
            DRW_View invalidView;
            invalidView.name = "ENUM_DOMAIN_TEST";
            if (invalidField == 0)
                invalidView.renderMode = 7u;
            else
                invalidView.m_defaultLightingType = 2u;
            t.expect(!failedOwner.writeView(&invalidView)
                         && failedOutput.str() == "KEEP",
                     "VIEW refuses an undocumented enum without changing destination");
        }

        std::ostringstream validOutput;
        dxfRW validOwner("");
        validOwner.version = DRW::AC1032;
        validOwner.binFile = binary;
        validOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&validOutput))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&validOutput));
        DRW_View validView;
        validView.name = "ENUM_DOMAIN_TEST";
        validView.renderMode = 6u;
        validView.m_defaultLightingType = 1u;
        const bool wrote = validOwner.writeView(&validView)
            && validOwner.writer->writeString(0, "WIRE_END");
        t.expect(wrote, "VIEW accepts documented enum upper bounds");
        if (!wrote)
            continue;

        std::istringstream input(validOutput.str());
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(
                std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                std::make_unique<dxfReaderAscii>(&input));
        std::map<int, int> observed;
        std::string recordName;
        int code = 0;
        while (reader->readRec(&code)) {
            if (code == 0) {
                recordName = reader->getString();
                if (recordName == "WIRE_END")
                    break;
            } else if (recordName == "VIEW" && (code == 281 || code == 282)) {
                observed[code] = reader->getInt32();
            }
        }
        t.expect(observed == std::map<int, int>{{281, 6}, {282, 1}},
                 "VIEW documented enum upper bounds read back exactly");
    }
}

void testLayoutPlotSettingsPrefix(TestContext& t) {
    struct PlotRead : DRW_PlotSettings { using DRW_PlotSettings::parseCode; };
    struct LayoutRead : DRW_Layout { using DRW_Layout::parseCode; };
    const auto read = [](auto& object, const std::string& bytes, bool binary, int finalCode) {
        std::istringstream input(bytes);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(std::make_unique<dxfReaderAscii>(&input));
        int code = 0, last = 0;
        while (reader->readRec(&code)) {
            if (!object.parseCode(code, reader)) return false;
            last = code;
        }
        return last == finalCode;
    };
    const auto fill = [](auto& p) {
        p.handle = 0xA300u; p.parentHandle = 0xCu;
        p.pageSetupName = u8"Setup µ"; p.printerConfig = "Printer.pc3";
        p.paperSize = "A3"; p.plotViewName = "View"; p.currentStyleSheet = "default.ctb";
        p.plotLayoutFlags = 0x101;
        p.marginLeft = 1.25; p.marginBottom = 2.5; p.marginRight = 3.75; p.marginTop = 4.5;
        p.paperWidth = 420; p.paperHeight = 297; p.plotOriginX = 5; p.plotOriginY = 6;
        p.paperUnits = 1; p.plotRotation = 2; p.plotType = 3;
        p.windowMinX = 7; p.windowMinY = 8; p.windowMaxX = 9; p.windowMaxY = 10;
        p.realWorldUnits = 11; p.drawingUnits = 12; p.scaleType = 2; p.scaleFactor = 0.5;
        p.paperImageOriginX = 13; p.paperImageOriginY = 14;
        p.shadePlotMode = 1; p.shadePlotResLevel = 5; p.shadePlotCustomDPI = 300;
    };
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            std::ostringstream fields, layoutBytes;
            dxfRW plotWriter(""), layoutWriter("");
            const auto configure = [version, binary](dxfRW& writer, std::ostream& out) {
                writer.version = version;
                writer.binFile = binary;
                writer.writer = binary
                    ? std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterBinary>(&out))
                    : std::unique_ptr<dxfWriter>(std::make_unique<dxfWriterAscii>(&out));
            };
            configure(plotWriter, fields);
            configure(layoutWriter, layoutBytes);
            DRW_PlotSettings plot; fill(plot);
            DRW_Layout layout; fill(layout);
            layout.name = "Layout";
            plotWriter.writePlotSettingsFields(&plot);
            const bool written = layoutWriter.writeLayout(&layout);
            const auto expected = fields.str();
            const auto actual = layoutBytes.str();
            const auto begin = actual.find("AcDbPlotSettings");
            const auto end = actual.find("AcDbLayout");
            const auto prefix = begin == std::string::npos ? std::string::npos
                : actual.find(expected, begin + sizeof("AcDbPlotSettings") - 1);
            t.expect(written && !expected.empty() && begin != std::string::npos
                         && prefix != std::string::npos && end != std::string::npos
                         && prefix + expected.size() <= end,
                     "LAYOUT embeds the complete PLOTSETTINGS DXF fields");

            PlotRead parsedPlot;
            LayoutRead parsedLayout;
            const bool parsed = read(parsedPlot, expected, binary, 149)
                             && read(parsedLayout, expected, binary, 149);
            std::ostringstream restored, restoredLayout;
            dxfRW plotOutput(""), layoutOutput("");
            configure(plotOutput, restored);
            configure(layoutOutput, restoredLayout);
            plotOutput.writePlotSettingsFields(&parsedPlot);
            parsedLayout.handle = 0xA301u;
            parsedLayout.parentHandle = 0xCu;
            parsedLayout.name = "Layout";
            const bool layoutWritten = layoutOutput.writeLayout(&parsedLayout);
            const auto layoutResult = restoredLayout.str();
            const auto plotStart = layoutResult.find("AcDbPlotSettings");
            const auto layoutStart = layoutResult.find("AcDbLayout");
            const auto plotFields = plotStart == std::string::npos ? std::string::npos
                : layoutResult.find(expected, plotStart + sizeof("AcDbPlotSettings") - 1);
            t.expect(parsed && restored.str() == expected && layoutWritten
                         && plotFields != std::string::npos && layoutStart != std::string::npos
                         && plotFields + expected.size() <= layoutStart,
                     "PLOTSETTINGS and LAYOUT retain all DXF plot fields");

            std::ostringstream collisions;
            dxfRW collisionWriter("");
            configure(collisionWriter, collisions);
            auto& w = collisionWriter.writer;
            w->writeString(100, "AcDbPlotSettings");
            w->writeString(1, "Setup");
            w->writeInt16(70, 17);
            w->writeInt16(76, 2);
            w->writeString(330, "C");
            w->writeString(100, "AcDbLayout");
            w->writeString(1, "Layout");
            w->writeInt16(70, 5);
            w->writeInt16(76, 3);
            w->writeString(330, "D");
            LayoutRead distinct;
            t.expect(read(distinct, collisions.str(), binary, 330)
                         && distinct.pageSetupName == "Setup" && distinct.name == "Layout"
                         && distinct.plotLayoutFlags == 17 && distinct.layoutFlags == 5
                         && distinct.shadePlotMode == 2 && distinct.orthoViewType == 3
                         && distinct.parentHandle == 0xCu
                         && distinct.paperSpaceBlockRecordHandle.ref == 0xDu,
                     "LAYOUT DXF subclass collisions retain both meanings");
        }
    }
}

void testLayoutPlotSettingsReferenceRemapping(TestContext& t) {
    testLayoutPlotSettingsPrefix(t);
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0xA300u, 0xAA30u}, {0xA301u, 0xAA31u},
        {0x931u, 0xA31u}, {0x932u, 0xA32u}, {0x933u, 0xA33u},
        {0x934u, 0xA34u}, {0x935u, 0xA35u}, {0x936u, 0xA36u}};
    const auto resolverValue = [](std::uint32_t source) {
        switch (source) {
        case 0x931u: return std::uint32_t{0xB31u};
        case 0x932u: return std::uint32_t{0xB32u};
        case 0x933u: return std::uint32_t{0xB33u};
        case 0x934u: return std::uint32_t{0xB34u};
        case 0x935u: return std::uint32_t{0xB35u};
        case 0x936u: return std::uint32_t{0xB36u};
        default: return source;
        }
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_PlotSettings plotSettings;
            plotSettings.handle = 0xA300u;
            plotSettings.parentHandle = 0xCu;
            plotSettings.shadePlotHandle.ref = 0x931u;
            DRW_Layout layout;
            layout.handle = 0xA301u;
            layout.parentHandle = 0xCu;
            layout.name = "LAYOUT_TEST";
            layout.shadePlotHandle.ref = 0x932u;
            layout.paperSpaceBlockRecordHandle.ref = 0x933u;
            layout.lastActiveViewportHandle.ref = 0x934u;
            layout.namedUcsHandle.ref = 0x935u;
            layout.baseUcsHandle.ref = 0x936u;
            layout.orthoViewType = 1;

            const bool wrote = owner.writePlotSettings(&plotSettings)
                && owner.writeLayout(&layout)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote,
                     "PLOTSETTINGS and LAYOUT references serialize");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::uint32_t plotSettingsRow = 0u;
            std::uint32_t layoutRow = 0u;
            std::vector<std::pair<int, std::uint32_t>> plotSettingsRefs;
            std::vector<std::pair<int, std::uint32_t>> layoutRefs;
            std::string recordName;
            bool inLayoutSubclass = false;
            bool ended = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    inLayoutSubclass = false;
                    if (recordName == "WIRE_END") {
                        ended = true;
                        break;
                    }
                } else if (code == 100 && recordName == "LAYOUT") {
                    inLayoutSubclass = reader->getString()
                        == "AcDbLayout";
                } else if (recordName == "PLOTSETTINGS" && code == 5) {
                    plotSettingsRow = reader->getHandleString();
                } else if (recordName == "PLOTSETTINGS" && code == 333) {
                    plotSettingsRefs.emplace_back(
                        code, reader->getHandleString());
                } else if (recordName == "LAYOUT" && code == 5) {
                    layoutRow = reader->getHandleString();
                } else if (recordName == "LAYOUT"
                           && (code == 333
                               || (inLayoutSubclass
                                   && (code == 330 || code == 331
                                       || code == 345 || code == 346)))) {
                    layoutRefs.emplace_back(code, reader->getHandleString());
                }
            }
            const std::vector<std::pair<int, std::uint32_t>>
                expectedPlotSettingsRefs = {{333, useResolver
                    ? 0xB31u : 0xA31u}};
            const std::vector<std::pair<int, std::uint32_t>> expectedLayoutRefs =
                useResolver
                    ? std::vector<std::pair<int, std::uint32_t>>{
                          {333, 0xB32u}, {330, 0xB33u}, {331, 0xB34u},
                          {345, 0xB35u}, {346, 0xB36u}}
                    : std::vector<std::pair<int, std::uint32_t>>{
                          {333, 0xA32u}, {330, 0xA33u}, {331, 0xA34u},
                          {345, 0xA35u}, {346, 0xA36u}};
            t.expect(ended && plotSettingsRow == 0xAA30u
                         && layoutRow == 0xAA31u
                         && plotSettingsRefs == expectedPlotSettingsRefs
                         && layoutRefs == expectedLayoutRefs,
                     useResolver
                         ? "PLOTSETTINGS and LAYOUT emit final resolver identities"
                         : "PLOTSETTINGS and LAYOUT emit source-handle remaps");
        }
    }

    for (const bool binary : {false, true}) {
        std::ostringstream failedPlotOutput;
        dxfRW failedPlotOwner("");
        failedPlotOwner.version = DRW::AC1032;
        failedPlotOwner.binFile = binary;
        failedPlotOwner.setReferenceResolver([](std::uint32_t source) {
            return source == 0x931u ? 0u : source;
        });
        failedPlotOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&failedPlotOutput))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&failedPlotOutput));
        DRW_PlotSettings failedPlot;
        failedPlot.shadePlotHandle.ref = 0x931u;
        t.expect(!failedPlotOwner.writePlotSettings(&failedPlot)
                     && failedPlotOutput.str().empty(),
                 "unresolved PLOTSETTINGS shade target preserves destination");

        std::ostringstream retryPlotOutput;
        dxfRW retryPlotOwner("");
        retryPlotOwner.version = DRW::AC1032;
        retryPlotOwner.binFile = binary;
        retryPlotOwner.setReferenceResolver(resolverValue);
        retryPlotOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterBinary>(&retryPlotOutput))
            : std::unique_ptr<dxfWriter>(
                std::make_unique<dxfWriterAscii>(&retryPlotOutput));
        DRW_PlotSettings correctedPlot;
        correctedPlot.shadePlotHandle.ref = 0x931u;
        t.expect(retryPlotOwner.writePlotSettings(&correctedPlot),
                 "PLOTSETTINGS accepts corrected fresh-writer retry");

        for (const std::uint32_t unresolved : {
                 0x932u, 0x933u, 0x934u, 0x935u, 0x936u, 0x937u}) {
            std::ostringstream failedLayoutOutput;
            dxfRW failedLayoutOwner("");
            failedLayoutOwner.version = DRW::AC1032;
            failedLayoutOwner.binFile = binary;
            failedLayoutOwner.setReferenceResolver(
                [unresolved](std::uint32_t source) {
                    return source == unresolved ? 0u : source;
                });
            failedLayoutOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&failedLayoutOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&failedLayoutOutput));
            DRW_Layout failedLayout;
            failedLayout.handle = 0xA301u;
            failedLayout.parentHandle = unresolved == 0x937u
                ? 0x937u : 0xCu;
            failedLayout.name = "LAYOUT_TEST";
            failedLayout.shadePlotHandle.ref = 0x932u;
            failedLayout.paperSpaceBlockRecordHandle.ref = 0x933u;
            failedLayout.lastActiveViewportHandle.ref = 0x934u;
            failedLayout.namedUcsHandle.ref = 0x935u;
            failedLayout.baseUcsHandle.ref = 0x936u;
            failedLayout.orthoViewType = 1;
            t.expect(!failedLayoutOwner.writeLayout(&failedLayout)
                         && failedLayoutOutput.str().empty(),
                     "unresolved LAYOUT reference preserves destination");

            std::ostringstream retryLayoutOutput;
            dxfRW retryLayoutOwner("");
            retryLayoutOwner.version = DRW::AC1032;
            retryLayoutOwner.binFile = binary;
            retryLayoutOwner.setReferenceResolver(resolverValue);
            retryLayoutOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&retryLayoutOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&retryLayoutOutput));
            DRW_Layout correctedLayout;
            correctedLayout.handle = 0xA301u;
            correctedLayout.parentHandle = 0xCu;
            correctedLayout.name = "LAYOUT_TEST";
            correctedLayout.shadePlotHandle.ref = 0x932u;
            correctedLayout.paperSpaceBlockRecordHandle.ref = 0x933u;
            correctedLayout.lastActiveViewportHandle.ref = 0x934u;
            correctedLayout.namedUcsHandle.ref = 0x935u;
            correctedLayout.baseUcsHandle.ref = 0x936u;
            correctedLayout.orthoViewType = 1;
            t.expect(retryLayoutOwner.writeLayout(&correctedLayout),
                     "LAYOUT accepts corrected fresh-writer retry");
        }
    }
}

void testBackgroundReferenceRemapping(TestContext& t) {
    const auto resolverValue = [](std::uint32_t source) {
        return source == 0x941u ? std::uint32_t{0xB41u} : source;
    };
    const auto readBackgroundSun = [](
            const std::string& bytes, bool binary,
            std::uint32_t& identity, std::uint32_t& sunHandle) {
        std::istringstream input(bytes);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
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
            } else if (recordName == "SKYLIGHTBACKGROUND") {
                if (code == 5)
                    identity = reader->getHandleString();
                else if (code == 340)
                    sunHandle = reader->getHandleString();
            }
        }
        return ended;
    };
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap({{0x941u, 0xA41u},
                                  {0xA400u, 0xA42u}});
            owner.setResolvedBackgroundHandles({0x941u});
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_Background ibl;
            ibl.handle = 0xA400u;
            ibl.parentHandle = 0xCu;
            ibl.m_kind = DRW_Background::Ibl;
            ibl.m_classVersion = 1;
            ibl.m_secondaryBackgroundHandle = 0x941u;
            const bool wrote = owner.writeBackground(
                    &ibl, "IBLBACKGROUND")
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "IBL secondary Background reference serializes");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::uint32_t emittedIdentity = 0u;
            std::uint32_t emittedReference = 0u;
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
                } else if (recordName == "IBLBACKGROUND") {
                    if (code == 5)
                        emittedIdentity = reader->getHandleString();
                    else if (code == 340)
                        emittedReference = reader->getHandleString();
                }
            }
            const std::uint32_t expected = useResolver ? 0xB41u : 0xA41u;
            t.expect(ended && emittedIdentity == 0xA42u
                         && emittedReference == expected,
                     useResolver
                         ? "IBL remaps its object identity and uses final Background resolver identity"
                         : "IBL remaps its object identity and secondary Background handle");
        }
    }

    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap({{0x941u, 0xA41u},
                                  {0xA400u, 0xA42u}});
            owner.setResolvedSunHandles({0x941u});
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));

            DRW_Background skylight;
            skylight.handle = 0xA400u;
            skylight.parentHandle = 0xCu;
            skylight.m_kind = DRW_Background::Skylight;
            skylight.m_classVersion = 1;
            skylight.m_sunHandle = 0x941u;
            const bool wrote = owner.writeBackground(
                    &skylight, "SKYLIGHTBACKGROUND")
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote,
                     "registered Skylight SUN pointer serializes");
            if (!wrote)
                continue;

            std::uint32_t emittedIdentity = 0u;
            std::uint32_t emittedSun = 0u;
            const bool ended = readBackgroundSun(
                output.str(), binary, emittedIdentity, emittedSun);
            const std::uint32_t expectedSun = useResolver ? 0xB41u : 0xA41u;
            t.expect(ended && emittedIdentity == 0xA42u
                         && emittedSun == expectedSun,
                     useResolver
                         ? "Skylight remaps its identity and uses final SUN resolver identity"
                         : "Skylight remaps its identity and SUN handle");
        }

        std::ostringstream unregisteredOutput;
        dxfRW unregisteredOwner("");
        unregisteredOwner.version = DRW::AC1032;
        unregisteredOwner.binFile = binary;
        unregisteredOwner.setHandleRemap({{0x941u, 0xA41u}});
        unregisteredOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&unregisteredOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&unregisteredOutput));
        unregisteredOwner.writer->writeString(0, "PRESERVE");
        const std::string beforeUnregistered = unregisteredOutput.str();
        DRW_Background unregistered;
        unregistered.m_kind = DRW_Background::Skylight;
        unregistered.m_classVersion = 1;
        unregistered.m_sunHandle = 0x941u;
        t.expect(!unregisteredOwner.writeBackground(
                         &unregistered, "SKYLIGHTBACKGROUND")
                     && unregisteredOutput.str() == beforeUnregistered,
                 "unregistered Skylight SUN target preserves destination");

        // DRW::NoHandle is the zero/null handle in this API.
        for (const std::uint32_t invalidResolution : {0u}) {
            std::ostringstream failedOutput;
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.setResolvedSunHandles({0x941u});
            failedOwner.setReferenceResolver(
                [invalidResolution](std::uint32_t source) {
                    return source == 0x941u ? invalidResolution : source;
                });
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&failedOutput));
            failedOwner.writer->writeString(0, "PRESERVE");
            const std::string beforeFailed = failedOutput.str();
            DRW_Background failed;
            failed.handle = 0xA400u;
            failed.parentHandle = 0xCu;
            failed.m_kind = DRW_Background::Skylight;
            failed.m_classVersion = 1;
            failed.m_sunHandle = 0x941u;
            const bool refused = !failedOwner.writeBackground(
                &failed, "SKYLIGHTBACKGROUND");

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.setHandleRemap({{0xA400u, 0xA42u}});
            retryOwner.setResolvedSunHandles({0x941u});
            retryOwner.setReferenceResolver(resolverValue);
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&retryOutput));
            const bool retried = retryOwner.writeBackground(
                    &failed, "SKYLIGHTBACKGROUND")
                && retryOwner.writer->writeString(0, "WIRE_END");
            std::uint32_t emittedIdentity = 0u;
            std::uint32_t emittedSun = 0u;
            const bool ended = retried && readBackgroundSun(
                retryOutput.str(), binary, emittedIdentity, emittedSun);
            t.expect(refused && failedOutput.str() == beforeFailed
                         && ended && emittedIdentity == 0xA42u
                         && emittedSun == 0xB41u,
                     "invalid Skylight SUN resolution rolls back and corrected writer retry reads back");
        }

        std::ostringstream oldVersionOutput;
        dxfRW oldVersionOwner("");
        oldVersionOwner.version = DRW::AC1018;
        oldVersionOwner.binFile = binary;
        oldVersionOwner.setResolvedSunHandles({0x941u});
        oldVersionOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&oldVersionOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&oldVersionOutput));
        oldVersionOwner.writer->writeString(0, "PRESERVE");
        const std::string beforeOldVersion = oldVersionOutput.str();
        DRW_Background oldVersion;
        oldVersion.m_kind = DRW_Background::Skylight;
        oldVersion.m_classVersion = 1;
        oldVersion.m_sunHandle = 0x941u;
        t.expect(!oldVersionOwner.writeBackground(
                         &oldVersion, "SKYLIGHTBACKGROUND")
                     && oldVersionOutput.str() == beforeOldVersion,
                 "pre-AC1021 Skylight SUN pointer preserves destination");
    }

    for (const bool binary : {false, true}) {
        std::ostringstream generatedOutput;
        dxfRW generatedOwner("");
        generatedOwner.version = DRW::AC1032;
        generatedOwner.binFile = binary;
        generatedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&generatedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&generatedOutput));
        DRW_Background generated;
        generated.parentHandle = 0xCu;
        generated.m_kind = DRW_Background::Ibl;
        generated.m_classVersion = 1;
        const bool generatedWrite = generatedOwner.writeBackground(
            &generated, "IBLBACKGROUND");
        std::uint32_t generatedIdentity = 0u;
        if (generatedWrite) {
            std::istringstream input(generatedOutput.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            std::string recordName;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0)
                    recordName = reader->getString();
                else if (recordName == "IBLBACKGROUND" && code == 5)
                    generatedIdentity = reader->getHandleString();
            }
        }
        t.expect(generatedWrite,
                 "Background without a source identity serializes");
        t.expect(generatedWrite && generatedIdentity != 0u
                     && generatedIdentity != DRW::NoHandle,
                 "Background without a source identity receives a DXF handle");

        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1032;
        failedOwner.binFile = binary;
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&failedOutput));
        failedOwner.writer->writeString(0, "PRESERVE");
        const std::string beforeFailedRecord = failedOutput.str();
        failedOwner.setHandleRemap({{0xA400u, 0xA42u}});
        DRW_Background malformed;
        malformed.handle = 0xA400u;
        malformed.parentHandle = 0xCu;
        malformed.m_kind = DRW_Background::Ibl;
        malformed.m_classVersion = 1;
        malformed.extData.push_back(new DRW_Variant(
            1009, std::string("unsupported-xdata-code")));
        const bool malformedRejected = !failedOwner.writeBackground(
            &malformed, "IBLBACKGROUND");
        t.expect(malformedRejected
                     && failedOutput.str() == beforeFailedRecord
                     && failedOwner.m_writingContext
                            .sourceHandleToWrittenObjectMap.count(0xA400u) == 0u,
                 "late Background XDATA failure rolls back bytes and object identity");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap({{0xA400u, 0xA42u}});
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        DRW_Background corrected;
        corrected.handle = 0xA400u;
        corrected.parentHandle = 0xCu;
        corrected.m_kind = DRW_Background::Ibl;
        corrected.m_classVersion = 1;
        const bool correctedWrite = retryOwner.writeBackground(
            &corrected, "IBLBACKGROUND");
        const auto correctedIdentityBinding = retryOwner.m_writingContext
            .sourceHandleToWrittenObjectMap.find(0xA400u);
        std::uint32_t retriedIdentity = 0u;
        if (correctedWrite) {
            std::istringstream input(retryOutput.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            std::string recordName;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0)
                    recordName = reader->getString();
                else if (recordName == "IBLBACKGROUND" && code == 5)
                    retriedIdentity = reader->getHandleString();
            }
        }
        t.expect(correctedWrite && retriedIdentity == 0xA42u
                     && correctedIdentityBinding
                            != retryOwner.m_writingContext
                                   .sourceHandleToWrittenObjectMap.end()
                     && correctedIdentityBinding->second == 0xA42u,
                 "corrected Background retry emits and binds the remapped identity");
    }
}
}
