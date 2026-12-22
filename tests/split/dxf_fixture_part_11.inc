namespace {
bool prepareBlockXrefSource(TestContext& t, std::string& source,
                            const char* xrefPath,
                            const char* description,
                            const char* appDataText) {
    std::ifstream fixture(fixturePath("block_record_preview_r2007.dxf"),
                          std::ios::binary);
    source.assign(std::istreambuf_iterator<char>(fixture),
                  std::istreambuf_iterator<char>());
    t.expect(fixture.good() || fixture.eof(),
             "BLOCK XREF path source fixture is readable");
    if (!fixture.good() && !fixture.eof())
        return false;

    const std::string blockRecordTable =
        "0\nTABLE\n2\nBLOCK_RECORD\n70\n1\n0\nBLOCK_RECORD\n";
    const std::size_t blockRecordTablePosition = source.find(blockRecordTable);
    const std::string fixedSpaceBlockRecords =
        "0\nBLOCK_RECORD\n5\nB0\n330\n1\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbBlockTableRecord\n"
        "2\n*Model_Space\n70\n0\n"
        "0\nBLOCK_RECORD\n5\nB1\n330\n1\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbBlockTableRecord\n"
        "2\n*Paper_Space\n70\n0\n";
    const bool fixedRecordsAuthored = blockRecordTablePosition
            != std::string::npos
        && source.find(blockRecordTable,
                       blockRecordTablePosition + blockRecordTable.size())
            == std::string::npos;
    t.expect(fixedRecordsAuthored,
             "source control has one BLOCK_RECORD table for fixed spaces");
    if (!fixedRecordsAuthored)
        return false;
    source.replace(blockRecordTablePosition, blockRecordTable.size(),
        "0\nTABLE\n2\nBLOCK_RECORD\n70\n3\n0\nBLOCK_RECORD\n");
    const std::string blockRecordEnd = "310\nDE\n0\nENDTAB\n";
    const std::size_t blockRecordEndPosition = source.find(blockRecordEnd);
    if (blockRecordEndPosition == std::string::npos
        || source.find(blockRecordEnd,
                       blockRecordEndPosition + blockRecordEnd.size())
            != std::string::npos) {
        t.expect(false, "source control finds one BLOCK_RECORD table end");
        return false;
    }
    source.replace(blockRecordEndPosition, blockRecordEnd.size(),
                   "310\nDE\n" + fixedSpaceBlockRecords + "0\nENDTAB\n");

    std::size_t namePosition = 0;
    while ((namePosition = source.find("PREVIEW_BLOCK", namePosition))
           != std::string::npos) {
        source.replace(namePosition, std::strlen("PREVIEW_BLOCK"),
                       "XREF_TEST");
        namePosition += std::strlen("XREF_TEST");
    }
    const std::string blockFlags = "2\nXREF_TEST\n70\n0\n10\n";
    const std::string blockHeader =
        "0\nBLOCK\n5\nA2\n330\nA1\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbBlockBegin\n2\nXREF_TEST\n";
    const std::size_t flagsPosition = source.find(blockFlags);
    const std::size_t blockHeaderPosition = source.find(blockHeader);
    const std::string emptyPath = "1\n\n0\nENDBLK";
    const std::size_t pathPosition = source.find(emptyPath);
    const bool sourceAuthored = flagsPosition != std::string::npos
        && source.find(blockFlags, flagsPosition + blockFlags.size())
            == std::string::npos
        && blockHeaderPosition != std::string::npos
        && source.find(blockHeader,
                       blockHeaderPosition + blockHeader.size())
            == std::string::npos
        && pathPosition != std::string::npos
        && source.find(emptyPath, pathPosition + emptyPath.size())
            == std::string::npos;
    t.expect(sourceAuthored,
             "source control authors one XREF block and a literal relative path slot");
    if (!sourceAuthored)
        return false;
    source.replace(pathPosition, emptyPath.size(),
                   std::string("1\n") + xrefPath + "\n4\n"
                       + description + "\n1001\nBLOCK_XDATA_TEST\n"
                       "1000\nblock xdata text\n1002\n{\n"
                       "1070\n42\n1002\n}\n0\nENDBLK");
    source.replace(flagsPosition, blockFlags.size(),
                   "2\nXREF_TEST\n70\n36\n71\n1\n10\n");
    source.replace(blockHeaderPosition, blockHeader.size(),
        "0\nBLOCK\n5\nA2\n330\nA1\n102\n{LIBDXFRW_BLOCK_TEST\n"
        "1000\nBLOCK common-scope app data\n102\n}\n"
        "100\nAcDbEntity\n8\nXREF_DEF_LAYER\n"
        "6\nCONTINUOUS\n62\n3\n420\n1193046\n"
        "430\nSampleColorBook$DeepBlue\n48\n2.5\n60\n1\n284\n3\n"
        "370\n25\n440\n33554560\n"
        "100\nAcDbBlockBegin\n2\nXREF_TEST\n");
    const std::string appIdTable =
        "0\nTABLE\n2\nAPPID\n5\nF3\n330\n0\n"
        "100\nAcDbSymbolTable\n70\n1\n"
        "0\nAPPID\n5\nF4\n330\nF3\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbRegAppTableRecord\n"
        "2\nBLOCK_XDATA_TEST\n70\n0\n0\nENDTAB\n";
    const std::string appIdBoundary =
        "0\nENDTAB\n0\nENDSEC\n0\nSECTION\n2\nBLOCKS\n";
    const std::size_t appIdBoundaryPosition = source.find(appIdBoundary);
    const bool appIdInserted = appIdBoundaryPosition != std::string::npos
        && source.find(appIdBoundary,
                       appIdBoundaryPosition + appIdBoundary.size())
            == std::string::npos;
    t.expect(appIdInserted,
             "source control adds a matching APPID table entry for BLOCK XDATA");
    if (!appIdInserted)
        return false;
    source.replace(appIdBoundaryPosition, appIdBoundary.size(),
                   "0\nENDTAB\n" + appIdTable
                       + "0\nENDSEC\n0\nSECTION\n2\nBLOCKS\n");
    const std::string layerTable =
        "0\nTABLE\n2\nLAYER\n5\nF0\n330\n0\n"
        "100\nAcDbSymbolTable\n70\n2\n"
        "0\nLAYER\n5\nF1\n330\nF0\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbLayerTableRecord\n"
        "2\n0\n70\n0\n62\n7\n6\nCONTINUOUS\n"
        "0\nLAYER\n5\nF2\n330\nF0\n"
        "100\nAcDbSymbolTableRecord\n100\nAcDbLayerTableRecord\n"
        "2\nXREF_DEF_LAYER\n70\n0\n62\n4\n6\nCONTINUOUS\n"
        "0\nENDTAB\n";
    const std::string tablesHeader = "0\nSECTION\n2\nTABLES\n";
    const std::size_t tablesHeaderPosition = source.find(tablesHeader);
    const bool layerTableInserted = tablesHeaderPosition != std::string::npos
        && source.find(tablesHeader,
                       tablesHeaderPosition + tablesHeader.size())
            == std::string::npos;
    t.expect(layerTableInserted,
             "source control adds explicit default and XREF definition layers");
    if (!layerTableInserted)
        return false;
    source.replace(tablesHeaderPosition, tablesHeader.size(),
                   tablesHeader + layerTable);

    const std::string footerRecord =
        "0\nENDBLK\n5\nA3\n330\nA1\n"
        "100\nAcDbEntity\n8\n0\n100\nAcDbBlockEnd\n";
    const std::string footerWithCommonReferences =
        "0\nENDBLK\n5\nA3\n330\nA1\n100\nAcDbEntity\n"
        "67\n1\n8\n0\n347\nA1\n348\nA1\n360\n12\n390\nA1\n"
        "102\n{ACAD_REACTORS\n330\n15\n102\n}\n"
        "102\n{ACAD_XDICTIONARY\n360\n12\n102\n}\n"
        "100\nAcDbBlockEnd\n";
    const std::size_t footerPosition = source.find(footerRecord);
    const bool footerAuthored = footerPosition != std::string::npos
        && source.find(footerRecord,
                       footerPosition + footerRecord.size())
            == std::string::npos;
    t.expect(footerAuthored,
             "source control authors one ENDBLK with common references");
    if (!footerAuthored)
        return false;
    source.replace(footerPosition, footerRecord.size(),
                   footerWithCommonReferences);

    const std::string fixedSpaceBlocks =
        "0\nBLOCK\n5\nB2\n330\nB0\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbBlockBegin\n2\n*Model_Space\n70\n0\n"
        "10\n0\n20\n0\n30\n0\n3\n*Model_Space\n1\n\n"
        "0\nENDBLK\n5\nB3\n330\nB0\n"
        "102\n{ACAD_REACTORS\n330\n16\n102\n}\n"
        "102\n{ACAD_XDICTIONARY\n360\n14\n102\n}\n"
        "100\nAcDbEntity\n67\n0\n8\n0\n62\n5\n48\n1.75\n"
        "60\n1\n284\n3\n370\n25\n440\n33554560\n"
        "347\nA1\n348\nA1\n360\n14\n390\nA1\n"
        "100\nAcDbBlockEnd\n1001\nBLOCK_XDATA_TEST\n"
        "1000\nmodel footer xdata\n"
        "0\nBLOCK\n5\nB4\n330\nB1\n100\nAcDbEntity\n8\n0\n"
        "100\nAcDbBlockBegin\n2\n*Paper_Space\n70\n0\n"
        "10\n0\n20\n0\n30\n0\n3\n*Paper_Space\n1\n\n"
        "0\nENDBLK\n5\nB5\n330\nB1\n"
        "102\n{ACAD_REACTORS\n330\n18\n102\n}\n"
        "102\n{ACAD_XDICTIONARY\n360\n17\n102\n}\n"
        "100\nAcDbEntity\n67\n1\n8\n0\n62\n6\n48\n2.25\n"
        "60\n1\n284\n3\n370\n35\n440\n33554560\n"
        "347\nA1\n348\nA1\n360\n17\n390\nA1\n"
        "100\nAcDbBlockEnd\n1001\nBLOCK_XDATA_TEST\n"
        "1000\npaper footer xdata\n";
    const std::string blocksEnd = "0\nENDSEC\n0\nEOF\n";
    const std::size_t blocksEndPosition = source.find(blocksEnd);
    const bool fixedBlocksAuthored = blocksEndPosition != std::string::npos
        && source.find(blocksEnd,
                       blocksEndPosition + blocksEnd.size())
            == std::string::npos;
    t.expect(fixedBlocksAuthored,
             "source control authors model/paper fixed blocks with footers");
    if (!fixedBlocksAuthored)
        return false;
    source.replace(blocksEndPosition, blocksEnd.size(),
                   fixedSpaceBlocks + blocksEnd);
    return true;
}

template <typename XrefIterator, typename BlockIterator, typename FindXref, typename FindBlock>
void verifyXrefFooterGraphAndRetry(
        TestContext& t, dx_data& inputData, const XrefIterator& inputXref,
        const BlockIterator& inputModelSpace, const BlockIterator& inputPaperSpace,
        const std::filesystem::path& directory, const std::string& suffix,
        std::vector<std::filesystem::path>& temporaryPaths, const char* xrefPath,
        const FindXref& findXref, const FindBlock& findBlockByName) {
    const std::filesystem::path retryPath = directory
        / ("libdxfrw-xref-footer-retry-" + suffix + ".dxf");
    temporaryPaths.push_back(retryPath);
    const std::string retrySentinel =
        "existing ENDBLK footer retry destination\n";
    {
        std::ofstream destination(retryPath,
                                  std::ios::binary | std::ios::trunc);
        destination << retrySentinel;
        t.expect(destination.good(),
                 "ENDBLK retry sentinel destination is created");
    }
    dx_iface retryExporter;
    const std::uint32_t originalXrefFooterHandle =
        (*inputXref)->endBlockData.handle;
    const auto inputModelFooter = findBlockByName(inputData, "*Model_Space");
    const std::uint32_t modelFooterHandle =
        inputModelFooter != inputData.blocks.end()
            ? (*inputModelFooter)->endBlockData.handle : DRW::NoHandle;
    const bool distinctFooterSourceHandles = originalXrefFooterHandle != 0
        && originalXrefFooterHandle != DRW::NoHandle
        && modelFooterHandle != 0 && modelFooterHandle != DRW::NoHandle
        && originalXrefFooterHandle != modelFooterHandle;
    t.expect(distinctFooterSourceHandles,
             "source control has distinct XREF and model-space ENDBLK identities");
    if (!distinctFooterSourceHandles)
        return;
    const std::uint32_t originalXrefFooterOwner =
        (*inputXref)->endBlockData.parentHandle;
    const std::uint32_t modelBlockRecordHandle =
        inputModelSpace != inputData.blocks.end()
            ? (*inputModelSpace)->parentHandle : DRW::NoHandle;
    const bool distinctFooterOwners = originalXrefFooterOwner != 0
        && originalXrefFooterOwner != DRW::NoHandle
        && modelBlockRecordHandle != 0
        && modelBlockRecordHandle != DRW::NoHandle
        && originalXrefFooterOwner != modelBlockRecordHandle;
    t.expect(distinctFooterOwners,
             "source control has distinct XREF and model-space BLOCK_RECORD owners");
    if (!distinctFooterOwners)
        return;
    (*inputXref)->endBlockData.parentHandle = modelBlockRecordHandle;
    const bool mismatchedFooterOwnerExported = retryExporter.fileExport(
        retryPath.string(), DRW::AC1021, false, &inputData, false, false);
    std::string destinationAfterOwnerFailure;
    {
        std::ifstream destination(retryPath, std::ios::binary);
        destinationAfterOwnerFailure.assign(
            std::istreambuf_iterator<char>(destination),
            std::istreambuf_iterator<char>());
    }
    (*inputXref)->endBlockData.parentHandle = originalXrefFooterOwner;
    t.expect(!mismatchedFooterOwnerExported
                 && destinationAfterOwnerFailure == retrySentinel,
             "ENDBLK owner resolving to another BLOCK_RECORD is rejected transactionally");

    (*inputXref)->endBlockData.handle = modelFooterHandle;
    const bool duplicateFooterIdentityExported = retryExporter.fileExport(
        retryPath.string(), DRW::AC1021, false, &inputData, false, false);
    std::string destinationAfterIdentityFailure;
    {
        std::ifstream destination(retryPath, std::ios::binary);
        destinationAfterIdentityFailure.assign(
            std::istreambuf_iterator<char>(destination),
            std::istreambuf_iterator<char>());
    }
    (*inputXref)->endBlockData.handle = originalXrefFooterHandle;
    t.expect(!duplicateFooterIdentityExported
                 && destinationAfterIdentityFailure == retrySentinel,
             "duplicate ENDBLK source identity is rejected transactionally");

    (*inputXref)->endBlockData.setIsEnd(false);
    const bool invalidFooterExported = retryExporter.fileExport(
        retryPath.string(), DRW::AC1021, false, &inputData, false, false);
    std::string destinationAfterFailure;
    {
        std::ifstream destination(retryPath, std::ios::binary);
        destinationAfterFailure.assign(
            std::istreambuf_iterator<char>(destination),
            std::istreambuf_iterator<char>());
    }
    t.expect(!invalidFooterExported
                 && destinationAfterFailure == retrySentinel,
             "invalid ENDBLK footer aborts without replacing prior output");
    (*inputXref)->endBlockData.setIsEnd(true);
    const bool footerRetryExported = retryExporter.fileExport(
        retryPath.string(), DRW::AC1021, false, &inputData, false, false);
    XrefBlockWireSnapshot retryWire;
    const bool footerRetryWireRead = footerRetryExported
        && readXrefBlockWireSnapshot(retryPath, false, retryWire);
    t.expect(footerRetryWireRead && retryWire.found
                 && retryWire.path == xrefPath
                 && retryWire.followingRecord == "ENDBLK",
             "same adapter retries ENDBLK export after footer repair");

    (*inputXref)->description.clear();
    (*inputXref)->hasDescription = true;
    const std::filesystem::path emptyDescriptionPath = directory
        / ("libdxfrw-xref-empty-description-" + suffix + ".dxf");
    temporaryPaths.push_back(emptyDescriptionPath);
    dx_iface emptyDescriptionExporter;
    const bool emptyDescriptionExported = emptyDescriptionExporter.fileExport(
        emptyDescriptionPath.string(), DRW::AC1021, false, &inputData,
        false, false);
    XrefBlockWireSnapshot emptyDescriptionWire;
    const bool emptyDescriptionRead = emptyDescriptionExported
        && readXrefBlockWireSnapshot(emptyDescriptionPath, false,
                                     emptyDescriptionWire);
    t.expect(emptyDescriptionRead && emptyDescriptionWire.found
                 && emptyDescriptionWire.descriptionPresent
                 && emptyDescriptionWire.description.empty(),
             "ASCII BLOCK wire preserves an explicitly empty description");
    dx_data emptyDescriptionOutputData;
    dx_iface emptyDescriptionOutputAdapter;
    const bool emptyDescriptionOutputImported = emptyDescriptionExported
        && emptyDescriptionOutputAdapter.fileImport(
            emptyDescriptionPath.string(), &emptyDescriptionOutputData,
            false);
    const auto emptyDescriptionXref = emptyDescriptionOutputImported
        ? findXref(emptyDescriptionOutputData)
        : emptyDescriptionOutputData.blocks.cend();
    t.expect(emptyDescriptionOutputImported
                 && emptyDescriptionXref
                        != emptyDescriptionOutputData.blocks.cend()
                 && (*emptyDescriptionXref)->hasDescription
                 && (*emptyDescriptionXref)->description.empty(),
             "ASCII BLOCK parser distinguishes empty description from absence");

    // The source DXF was read once above. This block-owned extension graph is
    // then carried through ASCII and Binary conversions and a third read.
    constexpr std::uint32_t blockDictionaryHandle = 0xD6u;
    constexpr std::uint32_t blockRecordHandle = 0xD7u;
    (*inputXref)->xDictHandle = blockDictionaryHandle;
    (*inputXref)->reactorHandles = {blockRecordHandle};
    DRW_Dictionary blockDictionary;
    blockDictionary.handle = blockDictionaryHandle;
    blockDictionary.parentHandle = (*inputXref)->handle;
    DRW_Dictionary::Entry blockEntry;
    blockEntry.m_name = "BLOCK_ROOTED_RECORD";
    blockEntry.m_handle = blockRecordHandle;
    blockDictionary.m_entries.push_back(blockEntry);
    inputData.dictionaries.push_back(blockDictionary);
    DRW_XRecord blockRecord;
    blockRecord.handle = blockRecordHandle;
    blockRecord.parentHandle = blockDictionaryHandle;
    blockRecord.m_dataEntries.emplace_back(320, std::string("DEAD"));
    blockRecord.m_dataEntries.emplace_back(
        1, std::string("block-delimiter-root"));
    inputData.xRecords.push_back(blockRecord);
    const auto addBlockRootGraph = [&inputData](DRW_Block& delimiter,
                                                std::uint32_t dictionaryHandle,
                                                std::uint32_t recordHandle,
                                                const char* marker) {
        delimiter.xDictHandle = dictionaryHandle;
        delimiter.reactorHandles = {recordHandle};
        DRW_Dictionary dictionary;
        dictionary.handle = dictionaryHandle;
        dictionary.parentHandle = delimiter.handle;
        dictionary.m_entries.push_back({"BLOCK_ROOTED_RECORD", recordHandle});
        inputData.dictionaries.push_back(std::move(dictionary));
        DRW_XRecord record;
        record.handle = recordHandle;
        record.parentHandle = dictionaryHandle;
        record.m_dataEntries.emplace_back(320, std::string("DEAD"));
        record.m_dataEntries.emplace_back(1, std::string(marker));
        inputData.xRecords.push_back(std::move(record));
    };
    addBlockRootGraph(**inputModelSpace, 0xE0u, 0xE1u,
                      "model-block-delimiter-root");
    addBlockRootGraph(**inputPaperSpace, 0xE2u, 0xE3u,
                      "paper-block-delimiter-root");

    const std::filesystem::path graphAsciiPath = directory
        / ("libdxfrw-block-delimiter-graph-ascii-" + suffix + ".dxf");
    const std::filesystem::path graphBinaryPath = directory
        / ("libdxfrw-block-delimiter-graph-binary-" + suffix + ".dxf");
    temporaryPaths.push_back(graphAsciiPath);
    temporaryPaths.push_back(graphBinaryPath);
    dx_iface graphAsciiWriter;
    const bool graphAsciiExported = graphAsciiWriter.fileExport(
        graphAsciiPath.string(), DRW::AC1021, false, &inputData, false,
        false);
    dx_data graphAsciiRead;
    dx_iface graphAsciiReader;
    const bool graphAsciiImported = graphAsciiExported
        && graphAsciiReader.fileImport(graphAsciiPath.string(),
                                       &graphAsciiRead, false);
    const auto checkDelimiterGraph = [&findXref, &findBlockByName](
            const dx_data& value) {
        const auto xref = findXref(value);
        if (xref == value.blocks.cend() || !(*xref)->hasEndBlockData)
            return false;
        const dx_ifaceBlock& block = **xref;
        const auto dictionaryFor = [&value](std::uint32_t handle)
                -> const DRW_Dictionary* {
            const DRW_Dictionary* found = nullptr;
            for (const DRW_Dictionary& dictionary : value.dictionaries) {
                if (dictionary.handle != handle)
                    continue;
                if (found != nullptr)
                    return nullptr;
                found = &dictionary;
            }
            return found;
        };
        const auto closedRoot = [&value, &dictionaryFor](
                const DRW_Block& delimiter) {
            const DRW_Dictionary* dictionary =
                dictionaryFor(delimiter.xDictHandle);
            if (delimiter.xDictHandle == 0 || dictionary == nullptr
                || dictionary->parentHandle != delimiter.handle
                || dictionary->m_entries.size() != 1u)
                return false;
            const std::uint32_t recordHandle =
                dictionary->m_entries.front().m_handle;
            const DRW_XRecord* record = nullptr;
            for (const DRW_XRecord& candidate : value.xRecords) {
                if (candidate.handle == recordHandle) {
                    if (record != nullptr)
                        return false;
                    record = &candidate;
                }
            }
            const bool arbitrary320Retained = record != nullptr
                && record->m_dataEntries.size() == 2u
                && record->m_dataEntries[0].code() == 320
                && record->m_dataEntries[0].type() == DRW_Variant::INTEGER64
                && record->m_dataEntries[0].i64_val() == 0xDEAD
                && record->m_dataEntries[1].code() == 1
                && record->m_dataEntries[1].c_str() != nullptr;
            if (!arbitrary320Retained || record->parentHandle != dictionary->handle)
                return false;
            return delimiter.reactorHandles.size() == 1u
                && delimiter.reactorHandles.front() == recordHandle;
        };
        if (!closedRoot(block))
            return false;
        const DRW_Block& footer = block.endBlockData;
        if (!closedRoot(footer))
            return false;
        const auto fixedSpaceGraphsClosed = [&value, &findBlockByName,
                                             &closedRoot](const char* name) {
            const auto found = findBlockByName(value, name);
            return found != value.blocks.cend() && (*found)->hasEndBlockData
                && closedRoot(**found)
                && closedRoot((*found)->endBlockData);
        };
        return fixedSpaceGraphsClosed("*Model_Space")
            && fixedSpaceGraphsClosed("*Paper_Space");
    };
    t.expect(graphAsciiImported && checkDelimiterGraph(graphAsciiRead),
             "BLOCK extension/reaction graph and footer graph survive first ASCII conversion");

    const std::filesystem::path graphFailurePath = directory
        / ("libdxfrw-block-delimiter-graph-failure-" + suffix + ".dxf");
    const std::filesystem::path graphRetryPath = directory
        / ("libdxfrw-block-delimiter-graph-retry-" + suffix + ".dxf");
    temporaryPaths.push_back(graphFailurePath);
    temporaryPaths.push_back(graphRetryPath);
    const std::string graphFailureSentinel =
        "existing BLOCK delimiter graph output\n";
    {
        std::ofstream output(graphFailurePath,
                             std::ios::binary | std::ios::trunc);
        output << graphFailureSentinel;
        t.expect(output.good(),
                 "BLOCK delimiter graph failure destination is created");
    }
    dx_iface graphRetryExporter;
    const std::uint32_t originalBlockDictionary = (*inputXref)->xDictHandle;
    (*inputXref)->xDictHandle = 0xEE01u;
    const bool unresolvedBlockGraphExported = graphRetryExporter.fileExport(
        graphFailurePath.string(), DRW::AC1021, false, &inputData, false,
        false);
    std::string graphFailureAfterExport;
    {
        std::ifstream input(graphFailurePath, std::ios::binary);
        graphFailureAfterExport.assign(
            std::istreambuf_iterator<char>(input),
            std::istreambuf_iterator<char>());
    }
    (*inputXref)->xDictHandle = originalBlockDictionary;
    const bool graphRetryExported = graphRetryExporter.fileExport(
        graphRetryPath.string(), DRW::AC1021, false, &inputData, false,
        false);
    dx_data graphRetryRead;
    dx_iface graphRetryReader;
    const bool graphRetryImported = graphRetryExported
        && graphRetryReader.fileImport(graphRetryPath.string(),
                                       &graphRetryRead, false);
    t.expect(!unresolvedBlockGraphExported
                 && graphFailureAfterExport == graphFailureSentinel
                 && graphRetryImported
                 && checkDelimiterGraph(graphRetryRead),
             "unresolved BLOCK root fails transactionally and same adapter recovers after repair");

    dx_iface graphBinaryWriter;
    const bool graphBinaryExported = graphAsciiImported
        && graphBinaryWriter.fileExport(graphBinaryPath.string(),
                                        DRW::AC1021, true, &graphAsciiRead,
                                        false, false);
    dx_data graphBinaryRead;
    dx_iface graphBinaryReader;
    const bool graphBinaryImported = graphBinaryExported
        && graphBinaryReader.fileImport(graphBinaryPath.string(),
                                        &graphBinaryRead, false);
    t.expect(graphBinaryImported && checkDelimiterGraph(graphBinaryRead),
             "BLOCK/ENDBLK rooted graphs and opaque 320 survive Binary second conversion and third read");
}

template <typename XrefIterator, typename FindXref, typename FindBlock,
          typename HasApp, typename HasXdata, typename HasFooter, typename Next>
void verifyXrefWireProfiles(
        TestContext& t, dx_data& inputData, const XrefIterator& inputXref,
        const std::filesystem::path& directory, const std::string& suffix,
        std::vector<std::filesystem::path>& temporaryPaths, const char* xrefPath,
        const char* description, const std::vector<std::pair<int, std::string>>& expectedRawAppData,
        const std::vector<std::pair<int, std::string>>& expectedXdata,
        const FindXref& findXref, const FindBlock& findBlockByName,
        const HasApp& hasExpectedAppData, const HasXdata& hasExpectedXdata,
        const HasFooter& hasFixedFooterFields, const Next& next) {
    const DRW_Block copiedXref = **inputXref;
    t.expect(copiedXref.hasDescription
                 && copiedXref.description == description
                 && hasExpectedXdata(copiedXref),
             "DRW_Block copy retains description presence and XDATA");
    DRW_Block resetBlock = copiedXref;
    DrwBlockStateTestAccess::reset(resetBlock);
    t.expect(!resetBlock.hasDescription && resetBlock.description.empty()
                 && resetBlock.extData.empty(),
             "DRW_Block DWG-state reset clears description and XDATA state");

    // Force the specialized writer to reconstruct reference groups from the
    // typed footer fields instead of replaying their parsed group-102 copies.
    (*inputXref)->endBlockData.appData.clear();

    for (const bool binary : {false, true}) {
        const std::filesystem::path outputPath = directory
            / ("libdxfrw-xref-path-output-" + suffix
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        temporaryPaths.push_back(outputPath);
        BlockEndIdentityExporter exporter;
        exporter.sourceHandlesToWatch = {0xA3u, 0xB3u, 0xB5u};
        const bool exported = exporter.fileExport(
            outputPath.string(), DRW::AC1021, binary, &inputData,
            false, false);
        t.expect(exported,
                 binary ? "Binary DXF XREF-path export succeeds"
                        : "ASCII DXF XREF-path export succeeds");
        if (!exported)
            continue;

        XrefBlockWireSnapshot wire;
        const bool wireRead = readXrefBlockWireSnapshot(
            outputPath, binary, wire);
        if (!wireRead || !wire.found || wire.flags != "36"
            || wire.unloaded != "1"
            || wire.layer != "XREF_DEF_LAYER"
            || wire.lineType != "CONTINUOUS"
            || wire.color != "3"
            || wire.trueColor != "1193046"
            || wire.colorName != "SampleColorBook$DeepBlue"
            || wire.transparency != "33554560"
            || std::abs(wire.lineTypeScale - 2.5) > 1e-12
            || wire.visible
            || wire.shadow != "3"
            || wire.lineWeight != "25"
            || !wire.appDataInBaseScope
            || !wire.appDataAfterHandleAndOwner
            || wire.appData != expectedRawAppData
            || wire.path != xrefPath || !wire.descriptionPresent
            || wire.description != description
            || wire.xdata != expectedXdata
            || wire.followingRecord != "ENDBLK") {
            std::cerr << "XREF wire mismatch: binary=" << binary
                      << " read=" << wireRead << " found=" << wire.found
                      << " flags=" << wire.flags << " path=" << wire.path
                      << " lineType=" << wire.lineType
                      << " color=" << wire.color
                      << " trueColor=" << wire.trueColor
                      << " colorName=" << wire.colorName
                      << " transparency=" << wire.transparency
                      << " ltypeScale=" << wire.lineTypeScale
                      << " visible=" << wire.visible
                      << " shadow=" << wire.shadow
                      << " lineWeight=" << wire.lineWeight
                      << " appDataBaseScope="
                      << wire.appDataInBaseScope
                      << " appDataAfterHandleAndOwner="
                      << wire.appDataAfterHandleAndOwner
                      << " description=" << wire.description
                      << " next=" << wire.followingRecord << '\n';
            for (const auto& value : wire.appData)
                std::cerr << "  APPDATA " << value.first << "="
                          << value.second << '\n';
            for (const auto& value : wire.xdata)
                std::cerr << "  XDATA " << value.first << "="
                          << value.second << '\n';
        }
        t.expect(wireRead && wire.found && wire.flags == "36"
                     && wire.unloaded == "1"
                     && wire.layer == "XREF_DEF_LAYER"
                     && wire.lineType == "CONTINUOUS"
                     && wire.color == "3"
                     && wire.trueColor == "1193046"
                     && wire.colorName == "SampleColorBook$DeepBlue"
                     && wire.transparency == "33554560"
                     && std::abs(wire.lineTypeScale - 2.5) <= 1e-12
                     && !wire.visible
                     && wire.shadow == "3"
                     && wire.lineWeight == "25"
                     && wire.appDataInBaseScope
                     && wire.appDataAfterHandleAndOwner
                     && wire.appData == expectedRawAppData
                     && wire.path == xrefPath
                     && wire.descriptionPresent
                     && wire.description == description
                     && wire.xdata == expectedXdata
                     && wire.followingRecord == "ENDBLK",
                 binary
                     ? "Binary BLOCK wire preserves XREF metadata, ordered XDATA, and ENDBLK alignment"
                     : "ASCII BLOCK wire preserves XREF metadata, ordered XDATA, and ENDBLK alignment");

        dx_data outputData;
        dx_iface outputAdapter;
        const bool outputImported = outputAdapter.fileImport(
            outputPath.string(), &outputData, false);
        const auto outputXref = outputImported
            ? findXref(outputData) : outputData.blocks.cend();
        t.expect(outputImported && outputXref != outputData.blocks.cend()
                     && (*outputXref)->flags == 36
                     && (*outputXref)->xrefUnloaded
                     && (*outputXref)->layer == "XREF_DEF_LAYER"
                     && (*outputXref)->lineType == "CONTINUOUS"
                     && (*outputXref)->color == 3
                     && (*outputXref)->color24 == 1193046
                     && (*outputXref)->colorName == "SampleColorBook$DeepBlue"
                     && (*outputXref)->transparency == 50331776
                     && (*outputXref)->ltypeScale == 2.5
                     && !(*outputXref)->visible
                     && (*outputXref)->shadow == DRW::IgnoreShadows
                     && (*outputXref)->lWeight == DRW_LW_Conv::width07
                     && hasExpectedAppData(**outputXref)
                     && (*outputXref)->xrefPath == xrefPath
                     && (*outputXref)->hasDescription
                     && (*outputXref)->description == description
                     && hasExpectedXdata(**outputXref),
                 binary
                     ? "Binary XREF metadata and XDATA reparse unchanged"
                     : "ASCII XREF metadata and XDATA reparse unchanged");
        const DRW_Block* outputFooter = outputImported
            && outputXref != outputData.blocks.cend()
            && (*outputXref)->hasEndBlockData
                ? &(*outputXref)->endBlockData : nullptr;
        t.expect(outputFooter != nullptr
                     && outputFooter->space == DRW::PaperSpace
                     && outputFooter->reactorHandles.size() == 1u
                     && outputFooter->reactorHandles.front() != 0u
                     && outputFooter->xDictHandle != 0u
                     && outputFooter->material != DRW::MaterialByLayer
                     && outputFooter->fullVisualStyleHandle != 0u
                     && outputFooter->plotStyle != DRW::DefaultPlotStyle
                     && outputFooter->appData.size() == 2u,
                 binary
                     ? "Binary ENDBLK emits one copy of typed references and style handles"
                     : "ASCII ENDBLK emits one copy of typed references and style handles");
        const auto outputModelSpace = findBlockByName(outputData,
                                                       "*Model_Space");
        const auto outputPaperSpace = findBlockByName(outputData,
                                                        "*Paper_Space");
        const bool fixedFootersRetained = outputImported
            && hasFixedFooterFields(
                outputModelSpace == outputData.blocks.end()
                    ? nullptr : *outputModelSpace,
                DRW::ModelSpace, 5, DRW_LW_Conv::width07)
            && hasFixedFooterFields(
                outputPaperSpace == outputData.blocks.end()
                    ? nullptr : *outputPaperSpace,
                DRW::PaperSpace, 6, DRW_LW_Conv::width09)
            && (*outputModelSpace)->endBlockData.appData.size() == 2u
            && (*outputPaperSpace)->endBlockData.appData.size() == 2u
            && (*outputModelSpace)->endBlockData.extData.size() == 2u
            && (*outputPaperSpace)->endBlockData.extData.size() == 2u;
        t.expect(fixedFootersRetained,
                 binary
                     ? "Binary canonical fixed-space footers retain source metadata"
                     : "ASCII canonical fixed-space footers retain source metadata");
        const auto hasWrittenIdentity = [&exporter](
                std::uint32_t sourceHandle, std::uint32_t emittedHandle) {
            const auto mapped = exporter.emittedHandles.find(sourceHandle);
            const auto written = exporter.sourceHandlesWritten.find(
                sourceHandle);
            return mapped != exporter.emittedHandles.end()
                && mapped->second == emittedHandle
                && written != exporter.sourceHandlesWritten.end()
                && written->second;
        };
        const bool footerIdentitiesMapped = outputFooter != nullptr
            && outputModelSpace != outputData.blocks.end()
            && outputPaperSpace != outputData.blocks.end()
            && outputFooter->parentHandle == (*outputXref)->parentHandle
            && (*outputModelSpace)->endBlockData.parentHandle
                == (*outputModelSpace)->parentHandle
            && (*outputPaperSpace)->endBlockData.parentHandle
                == (*outputPaperSpace)->parentHandle
            && hasWrittenIdentity(0xA3u, outputFooter->handle)
            && hasWrittenIdentity(0xB3u,
                                  (*outputModelSpace)->endBlockData.handle)
            && hasWrittenIdentity(0xB5u,
                                  (*outputPaperSpace)->endBlockData.handle);
        t.expect(footerIdentitiesMapped,
                 binary
                     ? "Binary ENDBLK source identities bind to emitted structural handles"
                     : "ASCII ENDBLK source identities bind to emitted structural handles");
    }

    next();
}

void testBlockXrefPathRoundTrip(TestContext& t) {
    constexpr const char* xrefPath = "../external/references/plant.dwg";
    constexpr const char* description = "Locally authored XREF description";
    constexpr const char* appDataText = "BLOCK common-scope app data";
    const std::vector<std::pair<int, std::string>> expectedAppData{
        {102, "LIBDXFRW_BLOCK_TEST"},
        {1000, appDataText},
        {102, "}"}};
    const std::vector<std::pair<int, std::string>> expectedRawAppData{
        {102, "{LIBDXFRW_BLOCK_TEST"},
        {1000, appDataText},
        {102, "}"}};
    const std::vector<std::pair<int, std::string>> expectedXdata{
        {1001, "BLOCK_XDATA_TEST"},
        {1000, "block xdata text"},
        {1002, "{"},
        {1070, "42"},
        {1002, "}"}};
    std::string source;
    if (!prepareBlockXrefSource(t, source, xrefPath, description, appDataText))
        return;


    const std::string suffix = std::to_string(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const std::filesystem::path directory =
        std::filesystem::temp_directory_path();
    const std::filesystem::path inputPath = directory
        / ("libdxfrw-xref-path-input-" + suffix + ".dxf");
    std::vector<std::filesystem::path> temporaryPaths{inputPath};
    struct Cleanup {
        std::vector<std::filesystem::path>& paths;
        ~Cleanup() {
            for (const std::filesystem::path& path : paths) {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        }
    } cleanup{temporaryPaths};
    // Add the locally authored provider recipe to every re-import of source.
    // The old348->A1 links named a BLOCK_RECORD, not a VisualStyle.
    const auto providerPath = directory / ("libdxfrw-footer-provider-" + suffix + ".dxf");
    temporaryPaths.push_back(providerPath);
    if (!writeVisualStyleRetentionControl(providerPath, false, true, "C02")) {
        t.expect(false, "authored footer provider recipe is available");return;
    }
    std::ifstream providerFile(providerPath, std::ios::binary);
    std::string providerText((std::istreambuf_iterator<char>(providerFile)), {});
    // dxfWriterAscii pads numeric group codes; normalize through its reader.
    std::istringstream providerStream(providerText);
    dxfReaderAscii providerReader(&providerStream);providerReader.setVersion("AC1027", true);
    std::ostringstream objects;bool inObjects = false;int providerCode = 0;
    while (providerReader.readRec(&providerCode)) {
        const auto text = providerReader.getRawValue();
        if (providerCode == 2 && text == "OBJECTS") {inObjects = true;objects << "0\nSECTION\n2\nOBJECTS\n";continue;}
        if (!inObjects) continue;
        if (providerCode == 0 && text == "EOF") break;
        auto value = text;
        if ((providerCode == 5 || providerCode == 330 || providerCode == 350) && text == "B0") value = "C00";
        if ((providerCode == 5 || providerCode == 330 || providerCode == 350) && text == "700") value = "C01";
        objects << providerCode << '\n' << value << '\n';
    }
    const auto eof = source.rfind("0\nEOF\n");
    if (eof == std::string::npos || !inObjects) {t.expect(false, "authored footer provider section is complete");return;}
    source.insert(eof, objects.str());
    std::size_t styleOffset = 0u;
    while ((styleOffset = source.find("348\nA1\n", styleOffset)) != std::string::npos) {
        source.replace(styleOffset, std::strlen("348\nA1\n"), "348\nC02\n");styleOffset += std::strlen("348\nC02\n");
    }

    const auto materialPath=directory/("libdxfrw-footer-material-"+suffix+".dxf");temporaryPaths.push_back(materialPath);
    if(!writeMaterialRawCaptureControl(materialPath,false,false,false,16,0,0,16,0,16,0,16,0,16,0,16,0,16,false)){
        t.expect(false,"authored footer material source is available");return;
    }
    std::ifstream materialFile(materialPath);dxfReaderAscii materialReader(&materialFile);materialReader.setVersion("AC1027",true);
    std::ostringstream materialObjects;std::vector<std::pair<int,std::string>> materialRecord;int materialCode=0;
    const auto appendMaterial=[&](){
        std::string self;for(const auto& field:materialRecord)if(field.first==5)self=field.second;
        if(self!="1"&&self!="2")return;
        for(const auto& field:materialRecord){auto value=field.second;
            if(field.first==5||field.first==330||field.first==350){if(value=="C")value="C00";else if(value=="1")value="C03";else if(value=="2")value="C04";}
            materialObjects<<field.first<<'\n'<<value<<'\n';}
    };
    while(materialReader.readRec(&materialCode)){if(materialCode==0){appendMaterial();materialRecord.clear();}materialRecord.emplace_back(materialCode,materialReader.getRawValue());}
    appendMaterial();
    const auto styleDictionaryAt=source.find("0\nDICTIONARY\n5\nC01\n");
    if(styleDictionaryAt==std::string::npos){t.expect(false,"footer NOD material insertion point exists");return;}
    source.insert(styleDictionaryAt,"3\nACAD_MATERIAL\n350\nC03\n");
    const auto objectEnd=source.rfind("0\nENDSEC\n0\nEOF\n");
    if(objectEnd==std::string::npos){t.expect(false,"footer MATERIAL object insertion point exists");return;}
    source.insert(objectEnd,materialObjects.str());
    std::size_t materialOffset=0u;
    while((materialOffset=source.find("347\nA1\n",materialOffset))!=std::string::npos){source.replace(materialOffset,7u,"347\nC04\n");materialOffset+=8u;}
    {
        std::ofstream output(inputPath, std::ios::binary | std::ios::trunc);
        output << source;
        t.expect(output.good(),
                 "locally authored XREF path DXF is written to scratch");
    }

    dx_data inputData;
    dx_iface inputAdapter;
    const bool imported = inputAdapter.fileImport(inputPath.string(),
                                                  &inputData, false);
    t.expect(imported, "authored XREF path source imports through dx_iface");
    if (!imported)
        return;
    const auto addFooterGraph = [&inputData](std::uint32_t dictionaryHandle,
                                             std::uint32_t ownerHandle,
                                             std::uint32_t recordHandle,
                                             const char* marker) {
        DRW_Dictionary dictionary;
        dictionary.handle = dictionaryHandle;
        dictionary.parentHandle = ownerHandle;
        dictionary.m_entries.push_back({"FOOTER_RECORD", recordHandle});
        inputData.dictionaries.push_back(std::move(dictionary));
        DRW_XRecord record;
        record.handle = recordHandle;
        record.parentHandle = dictionaryHandle;
        record.m_dataEntries.emplace_back(320, std::string("DEAD"));
        record.m_dataEntries.emplace_back(1, std::string(marker));
        inputData.xRecords.push_back(std::move(record));
    };
    addFooterGraph(0x12u, 0xA3u, 0x15u, "xref-footer-graph");
    addFooterGraph(0x14u, 0xB3u, 0x16u, "model-footer-graph");
    addFooterGraph(0x17u, 0xB5u, 0x18u, "paper-footer-graph");
    const auto findXref = [](const dx_data& data) {
        return std::find_if(data.blocks.cbegin(), data.blocks.cend(),
            [](const dx_ifaceBlock* block) {
                return block != nullptr && block->name == "XREF_TEST";
            });
    };
    const auto findBlockByName = [](const dx_data& data, const char* name) {
        return std::find_if(data.blocks.cbegin(), data.blocks.cend(),
            [name](const dx_ifaceBlock* block) {
                return block != nullptr && block->name == name;
            });
    };
    const auto inputXref = findXref(inputData);
    t.expect(inputXref != inputData.blocks.end()
                 && (*inputXref)->flags == 36
                 && (*inputXref)->xrefUnloaded
                 && (*inputXref)->layer == "XREF_DEF_LAYER"
                 && (*inputXref)->lineType == "CONTINUOUS"
                 && (*inputXref)->color == 3
                 && (*inputXref)->color24 == 1193046
                 && (*inputXref)->colorName == "SampleColorBook$DeepBlue"
                 && (*inputXref)->transparency == 50331776
                 && (*inputXref)->ltypeScale == 2.5
                 && !(*inputXref)->visible
                 && (*inputXref)->shadow == DRW::IgnoreShadows
                 && (*inputXref)->lWeight == DRW_LW_Conv::width07
                 && (*inputXref)->appData.size() == 1
                 && (*inputXref)->xrefPath == xrefPath
                 && (*inputXref)->hasDescription
                 && (*inputXref)->description == description
                 && (*inputXref)->extData.size() == expectedXdata.size(),
             "DXF import retains XREF path, description, and BLOCK XDATA");
    if (inputXref == inputData.blocks.end())
        return;
    const auto hasExpectedAppData = [&expectedAppData](const DRW_Block& block) {
        if (block.appData.size() != 1)
            return false;
        const auto& group = block.appData.front();
        if (group.size() != expectedAppData.size())
            return false;
        auto actual = group.cbegin();
        for (const auto& expected : expectedAppData) {
            if (actual->code() != expected.first)
                return false;
            if (actual->type() != DRW_Variant::STRING
                || actual->content.s == nullptr
                || *actual->content.s != expected.second)
                return false;
            ++actual;
        }
        return true;
    };
    t.expect(hasExpectedAppData(**inputXref),
             "BLOCK appData retains ordered group-102 and text values");
    const auto hasExpectedXdata = [&expectedXdata](const DRW_Block& block) {
        if (block.extData.size() != expectedXdata.size())
            return false;
        for (std::size_t index = 0; index < expectedXdata.size(); ++index) {
            const DRW_Variant* value = block.extData[index].get();
            if (value == nullptr || value->code() != expectedXdata[index].first)
                return false;
            if (value->type() == DRW_Variant::STRING) {
                if (value->content.s == nullptr
                    || *value->content.s != expectedXdata[index].second)
                    return false;
            } else if (value->type() == DRW_Variant::INTEGER) {
                if (value->content.i != 42
                    || expectedXdata[index].second != "42")
                    return false;
            } else {
                return false;
            }
        }
        return true;
    };
    t.expect(hasExpectedXdata(**inputXref),
             "BLOCK XDATA retains ordered typed strings, braces, and integer");
    const dx_ifaceBlock* importedXref = *inputXref;
    const bool footerFieldsRetained = importedXref->hasEndBlockData
        && importedXref->endBlockData.getIsEnd()
        && importedXref->endBlockData.space == DRW::PaperSpace
        && importedXref->endBlockData.reactorHandles.size() == 1u
        && importedXref->endBlockData.xDictHandle != 0u
        && importedXref->endBlockData.material != DRW::MaterialByLayer
        && importedXref->endBlockData.fullVisualStyleHandle != 0u
        && importedXref->endBlockData.plotStyle != DRW::DefaultPlotStyle;
    t.expect(footerFieldsRetained,
             "ENDBLK carrier retains space, reactor, xDictionary, and style handles");
    if (!footerFieldsRetained)
        return;

    const auto inputModelSpace = findBlockByName(inputData, "*Model_Space");
    const auto inputPaperSpace = findBlockByName(inputData, "*Paper_Space");
    const auto hasFixedFooterFields = [](const dx_ifaceBlock* block,
                                         DRW::Space space, int color,
                                         int lineWeight) {
        return block != nullptr && block->hasEndBlockData
            && block->endBlockData.getIsEnd()
            && block->endBlockData.space == space
            && block->endBlockData.color == color
            && block->endBlockData.visible == false
            && block->endBlockData.shadow == DRW::IgnoreShadows
            && block->endBlockData.lWeight == lineWeight
            && block->endBlockData.reactorHandles.size() == 1u
            && block->endBlockData.xDictHandle != 0u
            && block->endBlockData.material != DRW::MaterialByLayer
            && block->endBlockData.fullVisualStyleHandle != 0u
            && block->endBlockData.plotStyle != DRW::DefaultPlotStyle
            && block->endBlockData.extData.size() == 2u;
    };
    const bool fixedFooterFieldsRetained =
        hasFixedFooterFields(inputModelSpace == inputData.blocks.end()
                                 ? nullptr : *inputModelSpace,
                             DRW::ModelSpace, 5,
                             DRW_LW_Conv::width07)
        && hasFixedFooterFields(inputPaperSpace == inputData.blocks.end()
                                    ? nullptr : *inputPaperSpace,
                                DRW::PaperSpace, 6,
                                DRW_LW_Conv::width09);
    t.expect(fixedFooterFieldsRetained,
             "fixed-space ENDBLK carriers retain common fields and XDATA");
    if (!fixedFooterFieldsRetained)
        return;

    const auto readAppDataHandle = [](const DRW_Block& block,
                                     const char* groupName, int code,
                                     std::uint32_t& handle) {
        handle = 0;
        std::size_t matches = 0;
        for (const auto& group : block.appData) {
            if (group.empty())
                continue;
            const DRW_Variant& opener = group.front();
            if (opener.code() != 102 || opener.type() != DRW_Variant::STRING
                || opener.content.s == nullptr)
                continue;
            std::string marker = *opener.content.s;
            if (!marker.empty() && marker.front() == '{')
                marker.erase(marker.begin());
            for (char& character : marker) {
                if (character >= 'a' && character <= 'z')
                    character = static_cast<char>(character - 'a' + 'A');
            }
            if (marker != groupName)
                continue;
            for (const DRW_Variant& value : group) {
                if (value.code() != code)
                    continue;
                if (value.type() != DRW_Variant::STRING
                    || value.content.s == nullptr || ++matches != 1u)
                    return false;
                const std::string& text = *value.content.s;
                std::uint64_t parsed = 0;
                const auto result = std::from_chars(
                    text.data(), text.data() + text.size(), parsed, 16);
                if (result.ec != std::errc{}
                    || result.ptr != text.data() + text.size()
                    || parsed == 0
                    || parsed > std::numeric_limits<std::uint32_t>::max())
                    return false;
                handle = static_cast<std::uint32_t>(parsed);
            }
        }
        return matches == 1u;
    };
    std::uint32_t sourceAppDataReactor = 0;
    std::uint32_t sourceAppDataXDictionary = 0;
    const bool sourceAppDataReferencesRetained =
        readAppDataHandle(importedXref->endBlockData, "ACAD_REACTORS", 330,
                          sourceAppDataReactor)
        && readAppDataHandle(importedXref->endBlockData, "ACAD_XDICTIONARY",
                             360, sourceAppDataXDictionary);
    t.expect(sourceAppDataReferencesRetained
                 && sourceAppDataReactor == 0x15u
                 && sourceAppDataXDictionary == 0x12u,
             "source ENDBLK appData retains typed reactor and xDictionary handles");
    if (!sourceAppDataReferencesRetained)
        return;

    // The old authored footer348 pointed to BLOCK_RECORD A1. Retain that
    // wrong-kind negative case, then supply an actual rooted carrier provider.
    const auto wrongStylePath = directory / ("libdxfrw-footer-wrong-style-" + suffix + ".dxf");
    temporaryPaths.push_back(wrongStylePath);
    {std::ofstream saved(wrongStylePath);saved << "KEEP_WRONG_FOOTER_STYLE";}
    for (auto* block : inputData.blocks) if (block && block->hasEndBlockData && block->endBlockData.fullVisualStyleHandle)
        block->endBlockData.fullVisualStyleHandle = 0xA1u;
    dx_iface wrongStyleExporter;
    const bool wrongStyleExported = wrongStyleExporter.fileExport(wrongStylePath.string(), DRW::AC1021, false, &inputData, false);
    std::ifstream wrongStyleFile(wrongStylePath);
    t.expect(!wrongStyleExported && std::string((std::istreambuf_iterator<char>(wrongStyleFile)), {}) == "KEEP_WRONG_FOOTER_STYLE",
             "wrong-kind common footer style is refused before destination publication");
    for (auto* block : inputData.blocks) if (block && block->hasEndBlockData && block->endBlockData.fullVisualStyleHandle)
        block->endBlockData.fullVisualStyleHandle = 0xC02u;

    const std::filesystem::path appDataReferencePath = directory
        / ("libdxfrw-xref-appdata-reference-remap-" + suffix + ".dxf");
    temporaryPaths.push_back(appDataReferencePath);
    dx_iface appDataReferenceExporter;
    const bool appDataReferenceExported = appDataReferenceExporter.fileExport(
        appDataReferencePath.string(), DRW::AC1021, false, &inputData,
        false, false);
    dx_data appDataReferenceOutput;
    dx_iface appDataReferenceOutputAdapter;
    const bool appDataReferenceImported = appDataReferenceExported
        && appDataReferenceOutputAdapter.fileImport(
            appDataReferencePath.string(), &appDataReferenceOutput, false);
    const auto appDataReferenceXref = appDataReferenceImported
        ? findXref(appDataReferenceOutput)
        : appDataReferenceOutput.blocks.cend();
    const DRW_Block* appDataReferenceFooter =
        appDataReferenceXref != appDataReferenceOutput.blocks.cend()
            && (*appDataReferenceXref)->hasEndBlockData
        ? &(*appDataReferenceXref)->endBlockData : nullptr;
    std::uint32_t emittedAppDataReactor = 0;
    std::uint32_t emittedAppDataXDictionary = 0;
    const bool appDataReferencesRemapped = appDataReferenceFooter != nullptr
        && readAppDataHandle(*appDataReferenceFooter, "ACAD_REACTORS", 330,
                             emittedAppDataReactor)
        && readAppDataHandle(*appDataReferenceFooter, "ACAD_XDICTIONARY", 360,
                             emittedAppDataXDictionary)
        && appDataReferenceFooter->reactorHandles.size() == 1u
        && emittedAppDataReactor
            == appDataReferenceFooter->reactorHandles.front()
        && emittedAppDataReactor != sourceAppDataReactor
        && emittedAppDataXDictionary
            == appDataReferenceFooter->xDictHandle
        && emittedAppDataXDictionary != sourceAppDataXDictionary;
    t.expect(appDataReferenceExported && appDataReferenceImported
                 && appDataReferencesRemapped,
             "ENDBLK appData reactor and xDictionary handles remap with typed references");

    const DRW_Block copiedFooter = (*inputPaperSpace)->endBlockData;
    t.expect(copiedFooter.getIsEnd()
                 && copiedFooter.space == DRW::PaperSpace
                 && copiedFooter.reactorHandles.size() == 1u
                 && copiedFooter.xDictHandle != 0u
                 && copiedFooter.material != DRW::MaterialByLayer
                 && copiedFooter.fullVisualStyleHandle != 0u
                 && copiedFooter.plotStyle != DRW::DefaultPlotStyle
                 && copiedFooter.appData.size() == 2u
                 && copiedFooter.extData.size() == 2u,
             "ENDBLK carrier copy retains end identity and common fields");
    DRW_Block resetFooter = copiedFooter;
    DrwBlockStateTestAccess::reset(resetFooter);
    t.expect(resetFooter.getIsEnd()
                 && resetFooter.handle == DRW::NoHandle
                 && resetFooter.parentHandle == DRW::NoHandle
                 && resetFooter.space == DRW::ModelSpace
                 && resetFooter.reactorHandles.empty()
                 && resetFooter.xDictHandle == 0u
                 && resetFooter.material == DRW::MaterialByLayer
                 && resetFooter.fullVisualStyleHandle == 0u
                 && resetFooter.plotStyle == DRW::DefaultPlotStyle
                 && resetFooter.appData.empty()
                 && resetFooter.extData.empty(),
             "ENDBLK DWG-state reset clears footer metadata but preserves end identity");
    (*inputModelSpace)->endBlockData.appData.clear();
    (*inputPaperSpace)->endBlockData.appData.clear();

    verifyXrefWireProfiles(t, inputData, inputXref, directory, suffix, temporaryPaths,
        xrefPath, description, expectedRawAppData, expectedXdata, findXref,
        findBlockByName, hasExpectedAppData, hasExpectedXdata, hasFixedFooterFields, [&]() {
            verifyXrefFooterGraphAndRetry(t, inputData, inputXref, inputModelSpace,
                inputPaperSpace, directory, suffix, temporaryPaths, xrefPath,
                findXref, findBlockByName);
        });
}

std::vector<DRW_Variant> orderedPointXdata() {
    return {{1001, std::string("POINTS_A")},
            {1010, DRW_Coord(1, 2, 3)}, {1010, DRW_Coord(4, 5, 6)},
            {1000, std::string("sentinel")},
            {1011, DRW_Coord(7, 8, 9)}, {1012, DRW_Coord(-2, 4, 8)},
            {1013, DRW_Coord(0, 1, 0)},
            {1001, std::string("POINTS_B")},
            {1010, DRW_Coord(11, 12, 13)}, {1010, DRW_Coord(14, 15, 16)}};
}

const DRW_Variant* xdataPointer(const DRW_Variant* value) { return value; }
const DRW_Variant* xdataPointer(const std::shared_ptr<DRW_Variant>& value) {
    return value.get();
}

template<class Values>
bool equalPointXdata(const Values& actual,
                     const std::vector<DRW_Variant>& expected) {
    if (actual.size() != expected.size())
        return false;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        const DRW_Variant* value = xdataPointer(actual[index]);
        const DRW_Variant& wanted = expected[index];
        if (value == nullptr || value->type() != wanted.type()
            || value->code() != wanted.code())
            return false;
        if (wanted.type() == DRW_Variant::STRING) {
            if (std::string(value->c_str()) != wanted.c_str())
                return false;
        } else if (wanted.type() == DRW_Variant::COORD) {
            const DRW_Coord& a = *value->coord();
            const DRW_Coord& b = *wanted.coord();
            if (a.x != b.x || a.y != b.y || a.z != b.z)
                return false;
        } else {
            return false;
        }
    }
    return true;
}

class TablePointParser : public DRW_Layer {
public:
    bool parseValue(int code, const std::unique_ptr<dxfReader>& reader) {
        return DRW_Layer::parseCode(code, reader);
    }
    void resetValues() { DRW_TableEntry::reset(); }
};

class EntityPointParser : public DRW_Line {
public:
    bool parseValue(int code, const std::unique_ptr<dxfReader>& reader) {
        return DRW_Line::parseCode(code, reader);
    }
    void resetValues() { DRW_Entity::reset(); }
};

// These are physical wire tags, not a semantic writer round-trip: coordinate
// component order, code families and interrupted tuples remain literal.
template<class Parser>
bool parsePointTags(Parser& parser, const std::vector<DRW_Variant>& tags,
                    bool binary, const std::string& version = "AC1032",
                    const std::string& codepage = "ANSI_1252") {
    std::ostringstream bytes;
    std::unique_ptr<dxfWriter> writer;
    if (binary)
        writer = std::make_unique<dxfWriterBinary>(&bytes);
    else
        writer = std::make_unique<dxfWriterAscii>(&bytes);
    for (const DRW_Variant& tag : tags) {
        if (tag.type() == DRW_Variant::STRING) {
            if (!writer->writeString(tag.code(), tag.c_str()))
                return false;
        } else if (tag.type() == DRW_Variant::DOUBLE) {
            if (!writer->writeDouble(tag.code(), tag.d_val()))
                return false;
        } else if (tag.type() == DRW_Variant::INTEGER) {
            if (!writer->writeInt16(tag.code(), tag.i_val()))
                return false;
        } else if (tag.type() == DRW_Variant::COORD) {
            const DRW_Coord& point = *tag.coord();
            if (!writer->writeDouble(tag.code(), point.x)
                || !writer->writeDouble(tag.code() + 10, point.y)
                || !writer->writeDouble(tag.code() + 20, point.z))
                return false;
        } else {
            return false;
        }
    }
    std::istringstream input(bytes.str());
    std::unique_ptr<dxfReader> reader;
    if (binary)
        reader = std::make_unique<dxfReaderBinary>(&input);
    else
        reader = std::make_unique<dxfReaderAscii>(&input);
    reader->setVersion(version, true);
    reader->setCodePage(codepage);
    int code = 0;
    while (reader->readRec(&code)) {
        if (!parser.parseValue(code, reader))
            return false;
    }
    return true;
}

bool generatePointXdataDxf(const std::filesystem::path& path, bool binary) {
    dx_data data;
    for (const char* name : {"POINTS_A", "POINTS_B"}) {
        DRW_AppId app;
        app.name = name;
        data.appIds.push_back(app);
    }
    DRW_Layer layer;
    layer.name = "XDATA_POINTS";
    layer.color = 3;
    DRW_Textstyle style;
    style.name = "XDATA_STYLE";
    style.font = "txt";
    auto line = std::make_unique<DRW_Line>();
    line->layer = layer.name;
    line->basePoint = DRW_Coord(1, 2, 3);
    line->secPoint = DRW_Coord(5, 8, 13);
    for (const DRW_Variant& value : orderedPointXdata()) {
        if (!layer.addExtData(std::make_unique<DRW_Variant>(value))
            || !style.addExtData(std::make_unique<DRW_Variant>(value)))
            return false;
        line->extData.push_back(std::make_shared<DRW_Variant>(value));
    }
    data.layers.push_back(layer);
    data.textStyles.push_back(style);
    data.mBlock->ent.push_back(line.release());
    FixtureInterface interface_;
    interface_.attach(&data);
    return interface_.fileExport(path.string(), DRW::AC1032, binary, &data, false);
}

template<class Parser>
void testPointCursorTolerance(TestContext& t, bool binary) {
    Parser parser;
    const std::vector<DRW_Variant> unordered{
        {1021, 2.0}, {1031, 3.0}, {1011, 1.0},
        {1032, 6.0}, {1022, 5.0}, {1012, 4.0}};
    t.expect(parsePointTags(parser, unordered, binary)
                 && equalPointXdata(parser.extData,
                     {{1011, DRW_Coord(1, 2, 3)}, {1012, DRW_Coord(4, 5, 6)}}),
             "out-of-order XDATA components retain their coordinate family");

    // Malformed sources are tolerance controls, not valid-input parity cells.
    parser.resetValues();
    const std::vector<DRW_Variant> interrupted{
        {1010, 1.0}, {1021, 2.0}, {1031, 3.0},
        {1001, std::string("NEXT_APP")}, {1031, 4.0},
        {1000, std::string("boundary")}, {1021, 5.0},
        {1011, 6.0}, {1021, 7.0}, {1031, 8.0},
        {1012, 9.0}, {1012, 10.0}, {1022, 11.0}, {1032, 12.0},
        {1010, 13.0}, {10, 80.0}, {1020, 14.0},
        {62, 3}, {1030, 15.0}};
    const std::vector<DRW_Variant> preserved{
        {1010, DRW_Coord(1, 0, 0)}, {1011, DRW_Coord(0, 2, 3)},
        {1001, std::string("NEXT_APP")}, {1011, DRW_Coord(0, 0, 4)},
        {1000, std::string("boundary")}, {1011, DRW_Coord(6, 5, 0)},
        {1011, DRW_Coord(0, 7, 8)}, {1012, DRW_Coord(9, 0, 0)},
        {1012, DRW_Coord(10, 11, 12)}, {1010, DRW_Coord(13, 0, 0)},
        {1010, DRW_Coord(0, 14, 0)}, {1010, DRW_Coord(0, 0, 15)}};
    t.expect(parsePointTags(parser, interrupted, binary)
                 && equalPointXdata(parser.extData, preserved),
             "incomplete/mixed/duplicate points never mutate earlier tuples or APPIDs");
    parser.resetValues();
    t.expect(parsePointTags(parser, {{1010, 90.0}}, binary),
             "truncated point remains tolerated");
    parser.resetValues();
    t.expect(parsePointTags(parser, {{1033, 3.0}, {1023, 2.0}, {1013, 1.0}}, binary)
                 && equalPointXdata(parser.extData, {{1013, DRW_Coord(1, 2, 3)}}),
             "reset clears incomplete XDATA cursor before operation reuse");
}

void testPointCursorCopies(TestContext& t, bool binary) {
    TablePointParser original;
    t.expect(parsePointTags(original, {{1010, 1.0}, {1020, 2.0}}, binary),
             "partial table point parses before copy");
    TablePointParser copied(original);
    TablePointParser assigned;
    assigned = original;
    original.resetValues();
    t.expect(parsePointTags(copied, {{1030, 3.0}}, binary)
                 && equalPointXdata(copied.extData,
                     {{1010, DRW_Coord(1, 2, 0)}, {1010, DRW_Coord(0, 0, 3)}})
                 && parsePointTags(assigned, {{1030, 4.0}}, binary)
                 && equalPointXdata(assigned.extData,
                     {{1010, DRW_Coord(1, 2, 0)}, {1010, DRW_Coord(0, 0, 4)}}),
             "copied table data owns its partial tuple without crossing read operations");
    TablePointParser moved;
    t.expect(parsePointTags(moved, {{1012, 5.0}}, binary),
             "partial table point parses before move");
    TablePointParser destination(std::move(moved));
    moved.resetValues();
    t.expect(parsePointTags(destination, {{1032, 7.0}, {1022, 6.0}}, binary)
                 && equalPointXdata(destination.extData,
                     {{1012, DRW_Coord(5, 0, 0)}, {1012, DRW_Coord(0, 6, 7)}}),
             "moved table data cannot carry its point cursor into a new reader");
    EntityPointParser entity;
    t.expect(parsePointTags(entity, {{1010, 8.0}}, binary),
             "partial entity point parses before copy");
    EntityPointParser entityCopy(entity);
    entity.resetValues();
    t.expect(parsePointTags(entityCopy, {{1030, 9.0}}, binary)
                 && equalPointXdata(entityCopy.extData,
                     {{1010, DRW_Coord(8, 0, 0)}, {1010, DRW_Coord(0, 0, 9)}}),
             "entity copy discards transient cursor without aliasing source data");
}

void testOrderedPointXdata(TestContext& t) {
    const auto expected = orderedPointXdata();
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const bool binary : {false, true}) {
        testPointCursorTolerance<TablePointParser>(t, binary);
        testPointCursorTolerance<EntityPointParser>(t, binary);
        testPointCursorCopies(t, binary);
        TablePointParser table;
        EntityPointParser entity;
        t.expect(parsePointTags(table, expected, binary)
                     && equalPointXdata(table.extData, expected),
                 "table XDATA retains seven ordered points and two APPIDs");
        t.expect(parsePointTags(entity, expected, binary)
                     && equalPointXdata(entity.extData, expected),
                 "entity XDATA retains seven ordered points and two APPIDs");

        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-ordered-xdata-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        std::error_code error;
        const bool written = generatePointXdataDxf(path, binary);
        t.expect(written, "ordered XDATA source writes from scratch");
        FixtureInterface interface_;
        dx_data imported;
        const bool read = written
            && interface_.fileImport(path.string(), &imported, false);
        t.expect(read, "ordered XDATA source imports");
        if (read) {
            const DRW_Layer* layer = findNonDefaultLayer(imported);
            t.expect(layer != nullptr && equalPointXdata(layer->extData, expected),
                     "LAYER callback retains ordered XDATA point roles");
            bool styleFound = false;
            for (const DRW_Textstyle& style : imported.textStyles) {
                if (style.name == "XDATA_STYLE")
                    styleFound = equalPointXdata(style.extData, expected);
            }
            t.expect(styleFound, "STYLE callback inherits ordered XDATA fix");
            const DRW_Entity* line = imported.mBlock->ent.empty()
                ? nullptr : imported.mBlock->ent.front();
            t.expect(line != nullptr && equalPointXdata(line->extData, expected),
                     "LINE callback remains an unaffected ordered control");
        }
        std::filesystem::remove(path, error);
    }
}

void testXdataTextCodecs(TestContext& t) {
    struct TextCase {
        std::string codepage;
        std::string legacy;
        std::string utf8;
    };
    const std::array<TextCase, 2> cases{{
        {"ANSI_1252", std::string("caf\xE9"), u8"café"},
        {"ANSI_1251", std::string("\xC6\xB8\xEB\xF2\xFB\xE9"), u8"Жёлтый"}}};
    for (const auto& item : cases) {
        for (const bool modern : {false, true}) {
            const std::string source = modern ? item.utf8 : item.legacy;
            const std::vector<DRW_Variant> physical{
                {1001, std::string("STRINGS")}, {1000, source + "\\U+4E00"},
                {1003, source}, {1002, std::string("{")},
                {1004, std::string("00E9FF")}, {1005, std::string("0")},
                {1002, std::string("}")}};
            const std::vector<DRW_Variant> semantic{
                {1001, std::string("STRINGS")}, {1000, item.utf8 + u8"一"},
                {1003, item.utf8}, {1002, std::string("{")},
                {1004, std::string("00E9FF")}, {1005, std::string("0")},
                {1002, std::string("}")}};
            for (const bool binary : {false, true}) {
                TablePointParser table;
                EntityPointParser entity;
                const std::string version = modern ? "AC1021" : "AC1018";
                t.expect(parsePointTags(table, physical, binary, version, item.codepage)
                             && equalPointXdata(table.extData, semantic),
                         "table XDATA decodes source text once by DXF version/codepage");
                t.expect(parsePointTags(entity, physical, binary, version, item.codepage)
                             && equalPointXdata(entity.extData, semantic),
                         "entity XDATA decodes text without changing control/binary/handles");
                std::ostringstream bytes;
                std::unique_ptr<dxfWriter> writer;
                if (binary)
                    writer = std::make_unique<dxfWriterBinary>(&bytes);
                else
                    writer = std::make_unique<dxfWriterAscii>(&bytes);
                writer->setVersion(version, true);
                writer->setCodePage(item.codepage);
                t.expect(writer->writeUtf8String(1, item.utf8 + u8"一")
                             && writer->writeUtf8String(1000, item.utf8 + u8"一"),
                         "ordinary TEXT and XDATA use the same semantic UTF8 encoding contract");
                std::istringstream input(bytes.str());
                std::unique_ptr<dxfReader> reader;
                if (binary)
                    reader = std::make_unique<dxfReaderBinary>(&input);
                else
                    reader = std::make_unique<dxfReaderAscii>(&input);
                const std::string encoded = modern ? item.utf8 + u8"一"
                    : item.legacy + "\\U+4E00";
                for (const int wanted : {1, 1000}) {
                    int code = 0;
                    t.expect(reader->readRec(&code) && code == wanted
                                 && reader->getRawValue() == encoded,
                             "emitted text bytes follow revision rather than legacy modern header codepage");
                }
            }
        }
    }
}

void testNamedColorCodecs(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    unsigned index = 0;
    for (const bool modern : {false, true}) {
        for (const bool binary : {false, true}) {
            dx_data data;
            data.headerC.addStr("$DWGCODEPAGE", "ANSI_1251", 3);
            auto line = std::make_unique<DRW_Line>();
            line->secPoint.x = 1;
            line->colorName = u8"BOOK$Ж";
            line->color24 = 0x123456;
            data.mBlock->ent.push_back(line.release());
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-color-codec-" + std::to_string(nonce)
                   + "-" + std::to_string(index++) + ".dxf");
            dx_iface writer;
            t.expect(writer.fileExport(path.string(), modern ? DRW::AC1021 : DRW::AC1018,
                                       binary, &data, false), "named color writes through versioned codec");
            std::ifstream stream(path, std::ios::binary);
            if (binary) stream.seekg(22);
            std::unique_ptr<dxfReader> tags = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
            int code = 0;
            bool found = false;
            while (tags->readRec(&code)) {
                if (code == 430) {
                    found = true;
                    t.expect(tags->getRawValue() == (modern ? u8"BOOK$Ж" : "BOOK$\xC6"),
                             "named color literal bytes follow target revision, not legacy metadata");
                }
            }
            t.expect(found, "named color raw control is present");
            tags.reset(); stream.close();
            dx_data read;
            dx_iface reader;
            const bool imported = reader.fileImport(path.string(), &read, false);
            t.expect(imported && read.mBlock->ent.size() == 1
                         && read.mBlock->ent.front()->colorName == u8"BOOK$Ж",
                     "typed named color decodes exactly once");
            std::error_code error; std::filesystem::remove(path, error);
        }
    }
}

void testRawXdataTextBytes(TestContext& t) {
    class RawTextWriter final : public dx_iface {
    public:
        DRW_RawDxfObject value;
        bool wrote = false;
        void writeEntities() override { wrote = dxfW->writeRawDxfObject(&value); }
    };
    const auto textTagsMatch = [](const DRW_RawDxfObject& carrier,
                                  const std::string& legacy) {
        std::vector<std::pair<int, std::string>> values;
        for (const auto& group : carrier.groups) {
            if (group.code() == 1000 || group.code() == 1003) {
                if (group.type() != DRW_Variant::STRING)
                    return false;
                values.emplace_back(group.code(), group.c_str());
            }
        }
        return values == std::vector<std::pair<int, std::string>>{
            {1000, legacy + "\\U+4E00"}, {1003, legacy}};
    };
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const bool binary : {false, true}) {
        std::ostringstream bytes;
        if (binary)
            bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
        std::unique_ptr<dxfWriter> writer;
        if (binary)
            writer = std::make_unique<dxfWriterBinary>(&bytes);
        else
            writer = std::make_unique<dxfWriterAscii>(&bytes);
        const std::string legacy("\xC6\xB8\xEB\xF2\xFB\xE9");
        const std::vector<std::pair<int, std::string>> fields{
            {0, "SECTION"}, {2, "HEADER"}, {9, "$ACADVER"}, {1, "AC1018"},
            {9, "$DWGCODEPAGE"}, {3, "ANSI_1251"}, {0, "ENDSEC"},
            {0, "SECTION"}, {2, "ENTITIES"}, {0, "LOCAL_RAW_TEXT"},
            {5, "A0"}, {1001, "STRINGS"}, {1000, legacy + "\\U+4E00"},
            {1003, legacy}, {1002, "{"}, {1004, "00E9FF"}, {1005, "0"},
            {1002, "}"}, {0, "ENDSEC"}, {0, "EOF"}};
        bool written = true;
        for (const auto& field : fields)
            written = writer->writeString(field.first, field.second) && written;
        writer.reset();
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-raw-xdata-text-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        { std::ofstream stream(path, std::ios::binary); stream << bytes.str(); }
        FixtureInterface interface_;
        dx_data data;
        const bool read = written && interface_.fileImport(path.string(), &data, false);
        t.expect(read && interface_.rawEntities.size() == 1,
                 "raw XDATA encoding carrier imports without semantic coercion");
        if (read && interface_.rawEntities.size() == 1) {
            const auto& carrier = interface_.rawEntities.front();
            t.expect(textTagsMatch(carrier, legacy),
                     "raw XDATA retains exactly one ordered 1000/1003 pair and literal source bytes");
            for (const int missing : {1000, 1003}) {
                DRW_RawDxfObject mutation(carrier);
                mutation.groups.erase(std::remove_if(mutation.groups.begin(),
                    mutation.groups.end(), [missing](const DRW_Variant& value) {
                        return value.code() == missing;
                    }), mutation.groups.end());
                t.expect(!textTagsMatch(mutation, legacy),
                         "raw text retention predicate rejects a missing semantic tag");
            }
            DRW_RawDxfObject duplicate(carrier);
            duplicate.groups.emplace_back(1000, legacy + "\\U+4E00");
            t.expect(!textTagsMatch(duplicate, legacy),
                     "raw text retention predicate rejects duplicate semantic tags");
            DRW_RawDxfObject reordered(carrier);
            std::reverse(reordered.groups.begin(), reordered.groups.end());
            t.expect(!textTagsMatch(reordered, legacy),
                     "raw text retention predicate rejects reversed semantic tag order");
            for (const bool outputBinary : {false, true}) {
                const auto output = std::filesystem::path(path.string()
                    + (outputBinary ? "-to-binary.dxf" : "-to-ascii.dxf"));
                RawTextWriter replay;
                replay.value = interface_.rawEntities.front();
                dx_data outputData;
                outputData.headerC.addStr("$DWGCODEPAGE", "ANSI_1251", 3);
                const bool exported = replay.fileExport(output.string(), DRW::AC1018,
                    outputBinary, &outputData, false);
                FixtureInterface rereader;
                dx_data reread;
                t.expect(exported && replay.wrote
                             && rereader.fileImport(output.string(), &reread, false)
                             && rereader.rawEntities.size() == 1,
                         "version-bound raw carrier replays across both wire encodings");
                if (rereader.rawEntities.size() == 1) {
                    t.expect(textTagsMatch(rereader.rawEntities.front(), legacy),
                             "raw replay retains exact semantic tag count/order and source bytes");
                }
                std::error_code error;
                std::filesystem::remove(output, error);
            }
        }
        std::error_code error;
        std::filesystem::remove(path, error);
    }
}

class HeaderOrderCapture final : public dx_iface {
public:
    DRW_Header value;
    std::vector<std::string> texts;
    std::vector<DRW_Line> lines;
    std::vector<DRW_Insert> inserts;
    int headerCount = 0;
    void addHeader(const DRW_Header* data) override {
        value = *data;
        ++headerCount;
    }
    void addText(const DRW_Text& data) override { texts.push_back(data.text); }
    void addLine(const DRW_Line& data) override { lines.push_back(data); }
    void addInsert(const DRW_Insert& data) override { inserts.push_back(data); }
};

bool readHeaderOrderFile(
    const std::string& bytes, HeaderOrderCapture& capture,
    std::size_t retainedByteBudget =
        (std::numeric_limits<std::size_t>::max)());
bool headerIntIs(const DRW_Header& header, const char* key, int expected);

std::string dxfHeaderPresenceControl(bool binary, DRW::Version version,
                                     bool hasInsunits, int insunits,
                                     bool hasMeasurement, int measurement,
                                     bool includeInsertXScale = true,
                                     bool includeInsertYScale = true,
                                     bool includeInsertZScale = true,
                                     bool lineAfterInsert = false) {
    const char* versionText = "AC1015";
    switch (version) {
    case DRW::AC1014: versionText = "AC1014"; break;
    case DRW::AC1015: versionText = "AC1015"; break;
    case DRW::AC1032: versionText = "AC1032"; break;
    default: break;
    }
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion(versionText, true);
    writer->writeString(0, "SECTION");
    DRW_Header header;
    if (hasMeasurement)
        header.addInt("$MEASUREMENT", measurement, 70);
    if (hasInsunits)
        header.addInt("$INSUNITS", insunits, 70);
    header.write(writer, version);
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "SECTION");
    writer->writeString(2, "ENTITIES");
    const auto writeLine = [&writer]() {
        writer->writeString(0, "LINE");
        writer->writeString(5, "A0");
        writer->writeString(8, "0");
        writer->writeDouble(10, 1.0);
        writer->writeDouble(20, 2.0);
        writer->writeDouble(30, 3.0);
        writer->writeDouble(11, 4.0);
        writer->writeDouble(21, 5.0);
        writer->writeDouble(31, 6.0);
    };
    if (!lineAfterInsert)
        writeLine();
    writer->writeString(0, "INSERT");
    writer->writeString(5, "A1");
    writer->writeString(8, "0");
    writer->writeString(2, "UNIT_HEADER_BLOCK");
    writer->writeDouble(10, 7.0);
    writer->writeDouble(20, 8.0);
    writer->writeDouble(30, 9.0);
    if (includeInsertXScale)
        writer->writeDouble(41, 2.0);
    if (includeInsertYScale)
        writer->writeDouble(42, 3.0);
    if (includeInsertZScale)
        writer->writeDouble(43, 4.0);
    writer->writeDouble(50, 45.0);
    if (lineAfterInsert)
        writeLine();
    writer->writeString(0, "ENDSEC");
    writer->writeString(0, "EOF");
    return bytes.str();
}

bool dxfInsertScaleWireValues(const std::string& bytes, bool binary,
                              std::array<bool, 3>& present,
                              std::array<double, 3>& scales) {
    std::istringstream input(bytes, std::ios::in | std::ios::binary);
    if (binary) {
        if (bytes.size() < 22u)
            return false;
        input.seekg(22);
    }
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    bool inInsert = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inInsert)
                return true;
            inInsert = reader->getString() == "INSERT";
        } else if (inInsert && code >= 41 && code <= 43) {
            const std::size_t index = static_cast<std::size_t>(code - 41);
            scales[index] = reader->getDouble();
            present[index] = true;
        }
    }
    return inInsert;
}

void testDxfInsertOmittedScaleRoundTrip(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::string mode = binary ? "binary" : "ascii";
        for (unsigned int mask = 0; mask < 8; ++mask) {
            const std::array<bool, 3> sourcePresent{
                (mask & 1u) != 0u, (mask & 2u) != 0u,
                (mask & 4u) != 0u};
            const std::array<double, 3> expectedScale{
                sourcePresent[0] ? 2.0 : 1.0,
                sourcePresent[1] ? 3.0 : 1.0,
                sourcePresent[2] ? 4.0 : 1.0};
            const std::string caseName = mode + " INSERT scale-presence mask "
                + std::to_string(mask);
            const auto sourcePath = std::filesystem::temp_directory_path()
                / ("libdxfrw-insert-omitted-scales-" + std::to_string(nonce)
                   + "-" + caseName + "-source.dxf");
            const auto outputPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-insert-omitted-scales-" + std::to_string(nonce)
                   + "-" + caseName + "-roundtrip.dxf");
            const std::string sourceBytes = dxfHeaderPresenceControl(
                binary, DRW::AC1015, false, 0, false, 0,
                sourcePresent[0], sourcePresent[1], sourcePresent[2], true);
            {
                std::ofstream source(sourcePath, std::ios::binary);
                source.write(sourceBytes.data(),
                             static_cast<std::streamsize>(sourceBytes.size()));
            }

            FixtureInterface importer;
            dx_data imported;
            const bool read = importer.fileImport(sourcePath.string(), &imported,
                                                  false);
            const auto findInsert = [](const dx_data& data) {
                if (data.mBlock == nullptr)
                    return static_cast<const DRW_Insert*>(nullptr);
                for (const DRW_Entity* entity : data.mBlock->ent) {
                    if (const auto* insert = dynamic_cast<const DRW_Insert*>(entity))
                        return insert;
                }
                return static_cast<const DRW_Insert*>(nullptr);
            };
            const auto followingLineMatches = [](const dx_data& data) {
                if (data.mBlock == nullptr || data.mBlock->ent.size() != 2)
                    return false;
                const auto* line = dynamic_cast<const DRW_Line*>(
                    data.mBlock->ent.back());
                return line != nullptr
                    && line->basePoint.x == 1.0 && line->basePoint.y == 2.0
                    && line->basePoint.z == 3.0
                    && line->secPoint.x == 4.0 && line->secPoint.y == 5.0
                    && line->secPoint.z == 6.0;
            };
            std::array<bool, 3> sourceWirePresent{};
            std::array<double, 3> sourceWireScale{};
            const DRW_Insert* insert = findInsert(imported);
            t.expect(dxfInsertScaleWireValues(sourceBytes, binary,
                                               sourceWirePresent,
                                               sourceWireScale)
                         && sourceWirePresent == sourcePresent
                         && read && insert != nullptr
                         && insert->xscale == expectedScale[0]
                         && insert->yscale == expectedScale[1]
                         && insert->zscale == expectedScale[2],
                     (caseName + " preserves present scales and defaults omissions to one")
                         .c_str());
            for (std::size_t axis = 0; axis < sourcePresent.size(); ++axis) {
                if (sourcePresent[axis])
                    t.expect(sourceWireScale[axis] == expectedScale[axis],
                             (caseName + " source wire value matches scale axis "
                              + std::to_string(axis)).c_str());
            }
            t.expect(read && followingLineMatches(imported),
                     (caseName + " retains following LINE coordinates and alignment")
                         .c_str());

            FixtureInterface exporter;
            const bool exported = read && exporter.fileExport(
                outputPath.string(), DRW::AC1015, binary, &imported, false);
            std::string outputBytes;
            if (exported) {
                std::ifstream output(outputPath, std::ios::binary);
                outputBytes.assign(std::istreambuf_iterator<char>(output),
                                   std::istreambuf_iterator<char>());
            }
            std::array<bool, 3> outputWirePresent{};
            std::array<double, 3> outputWireScale{};
            t.expect(exported
                         && dxfInsertScaleWireValues(outputBytes, binary,
                                                     outputWirePresent,
                                                     outputWireScale)
                         && outputWirePresent == std::array<bool, 3>{true, true, true}
                         && outputWireScale == expectedScale,
                     (caseName + " export writes every defaulted scale explicitly")
                         .c_str());

            FixtureInterface rereader;
            dx_data reread;
            const bool rereadOk = exported
                && rereader.fileImport(outputPath.string(), &reread, false);
            const DRW_Insert* rereadInsert = findInsert(reread);
            t.expect(rereadOk && rereadInsert != nullptr
                         && rereadInsert->xscale == expectedScale[0]
                         && rereadInsert->yscale == expectedScale[1]
                         && rereadInsert->zscale == expectedScale[2]
                         && followingLineMatches(reread),
                     (caseName + " read-export-read preserves scales and following LINE")
                         .c_str());

            std::error_code error;
            std::filesystem::remove(sourcePath, error);
            std::filesystem::remove(outputPath, error);
        }
    }
}

std::size_t dxfHeaderVariableCount(const std::string& bytes,
                                   const std::string& variable) {
    std::size_t count = 0;
    for (std::size_t position = 0;
         (position = bytes.find(variable, position)) != std::string::npos;
         position += variable.size())
        ++count;
    return count;
}

void testDxfInsunitsPresenceWrite(TestContext& t) {
    struct Case {
        DRW::Version version;
        bool hasInsunits;
        int insunits;
        bool hasMeasurement;
        int measurement;
        std::size_t expectedInsunitsCount;
        std::size_t expectedMeasurementCount;
        int expectedMeasurement;
    };
    std::vector<Case> cases{
        {DRW::AC1014, false, 0, false, 0, 0, 0, 0},
        {DRW::AC1015, false, 0, false, 0, 0, 0, 0},
        {DRW::AC1015, false, 0, true, 0, 0, 1, 0},
        {DRW::AC1015, false, 0, true, 1, 0, 1, 1},
        {DRW::AC1015, true, 0, false, 0, 1, 0, 0},
        {DRW::AC1015, true, 1, false, 0, 1, 0, 0},
        {DRW::AC1015, true, 4, false, 0, 1, 0, 0},
        {DRW::AC1015, true, 0, true, 0, 1, 1, 0},
        {DRW::AC1015, true, 0, true, 1, 1, 1, 1},
        {DRW::AC1015, true, 1, true, 0, 1, 1, 0},
        {DRW::AC1015, true, 1, true, 1, 1, 1, 1},
        {DRW::AC1015, true, 4, true, 0, 1, 1, 0},
        {DRW::AC1015, true, 4, true, 1, 1, 1, 1}};
    // Codes 20-24 are serialization-boundary controls only. In particular,
    // codes 22-24 do not assert availability in every source product.
    const std::vector<Case> extendedUnitCases{
        {DRW::AC1032, true, 20, false, 0, 1, 0, 0},
        {DRW::AC1032, true, 20, true, 0, 1, 1, 0},
        {DRW::AC1032, true, 20, true, 1, 1, 1, 1},
        {DRW::AC1032, true, 21, false, 0, 1, 0, 0},
        {DRW::AC1032, true, 21, true, 0, 1, 1, 0},
        {DRW::AC1032, true, 21, true, 1, 1, 1, 1},
        {DRW::AC1032, true, 22, false, 0, 1, 0, 0},
        {DRW::AC1032, true, 22, true, 0, 1, 1, 0},
        {DRW::AC1032, true, 22, true, 1, 1, 1, 1},
        {DRW::AC1032, true, 23, false, 0, 1, 0, 0},
        {DRW::AC1032, true, 23, true, 0, 1, 1, 0},
        {DRW::AC1032, true, 23, true, 1, 1, 1, 1},
        {DRW::AC1032, true, 24, false, 0, 1, 0, 0},
        {DRW::AC1032, true, 24, true, 0, 1, 1, 0},
        {DRW::AC1032, true, 24, true, 1, 1, 1, 1}};
    cases.insert(cases.end(), extendedUnitCases.begin(), extendedUnitCases.end());
    for (const bool binary : {false, true}) {
        for (const Case& item : cases) {
            const std::string bytes = dxfHeaderPresenceControl(
                binary, item.version, item.hasInsunits, item.insunits,
                item.hasMeasurement, item.measurement);
            t.expect(dxfHeaderVariableCount(bytes, "$INSUNITS")
                         == item.expectedInsunitsCount,
                     "DXF writer emits INSUNITS only for source presence in supported targets");
            t.expect(dxfHeaderVariableCount(bytes, "$MEASUREMENT")
                         == item.expectedMeasurementCount,
                     "DXF writer retains MEASUREMENT presence independently of INSUNITS");
            HeaderOrderCapture capture;
            const bool read = readHeaderOrderFile(bytes, capture);
            t.expect(read && capture.headerCount == 1
                         && capture.lines.size() == 1
                         && capture.inserts.size() == 1
                         && capture.lines.front().basePoint.x == 1.0
                         && capture.lines.front().basePoint.y == 2.0
                         && capture.lines.front().basePoint.z == 3.0
                         && capture.lines.front().secPoint.x == 4.0
                         && capture.lines.front().secPoint.y == 5.0
                         && capture.lines.front().secPoint.z == 6.0
                         && capture.inserts.front().basePoint.x == 7.0
                         && capture.inserts.front().basePoint.y == 8.0
                         && capture.inserts.front().basePoint.z == 9.0
                         && capture.inserts.front().xscale == 2.0
                         && capture.inserts.front().yscale == 3.0
                         && capture.inserts.front().zscale == 4.0,
                     "DXF unit metadata preserves LINE geometry and INSERT transform");
            const bool headerRoundTripMatches = read
                         && (capture.value.vars.count("$INSUNITS") != 0)
                                == (item.expectedInsunitsCount == 1)
                         && (!item.hasInsunits
                             || item.version == DRW::AC1014
                             || headerIntIs(capture.value, "$INSUNITS",
                                            item.insunits))
                         && (capture.value.vars.count("$MEASUREMENT") != 0)
                                == (item.expectedMeasurementCount == 1)
                         && (item.expectedMeasurementCount == 0
                             || headerIntIs(capture.value, "$MEASUREMENT",
                                            item.expectedMeasurement));
            t.expect(headerRoundTripMatches,
                     "DXF parseback keeps INSUNITS presence/value distinct from explicit MEASUREMENT");
            if (read) {
                const bool parsedHasInsunits = capture.value.vars.count("$INSUNITS") != 0;
                const int parsedInsunits = parsedHasInsunits
                    ? capture.value.vars.at("$INSUNITS")->content.i : 0;
                const bool parsedHasMeasurement =
                    capture.value.vars.count("$MEASUREMENT") != 0;
                const int parsedMeasurement = parsedHasMeasurement
                    ? capture.value.vars.at("$MEASUREMENT")->content.i : 0;
                const std::string replay = dxfHeaderPresenceControl(
                    binary, item.version, parsedHasInsunits, parsedInsunits,
                    parsedHasMeasurement, parsedMeasurement);
                t.expect(dxfHeaderVariableCount(replay, "$INSUNITS")
                             == item.expectedInsunitsCount,
                         "DXF read/write header replay preserves INSUNITS presence");
                t.expect(dxfHeaderVariableCount(replay, "$MEASUREMENT")
                             == item.expectedMeasurementCount,
                         "DXF read/write header replay preserves MEASUREMENT presence");
            }
        }
    }
}

struct HeaderWideVariableSpec {
    const char* name;
    int code;
    bool integer;
    double realValue;
    int integerValue;
};

const std::array<HeaderWideVariableSpec, 7>& headerWideVariableSpecs() {
    static const std::array<HeaderWideVariableSpec, 7> specs{{
        {"$FILLETRAD", 40, false, 1.25, 0},
        {"$ELEVATION", 40, false, -2.5, 0},
        {"$THICKNESS", 40, false, 3.75, 0},
        {"$CHAMFERA", 40, false, 4.5, 0},
        {"$CHAMFERB", 40, false, -5.25, 0},
        {"$ANGBASE", 50, false, 0.125, 0},
        {"$ANGDIR", 70, true, 0.0, 1}
    }};
    return specs;
}

const char* dxfHeaderVersionName(DRW::Version version) {
    switch (version) {
    case DRW::AC1015: return "AC1015";
    case DRW::AC1032: return "AC1032";
    default: return nullptr;
    }
}

std::string dxfHeaderWideVariableInput(bool binary, DRW::Version version,
                                       bool includeVariables,
                                       bool explicitZero) {
    const char* versionName = dxfHeaderVersionName(version);
    if (versionName == nullptr)
        return {};
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion(versionName, true);
    bool written = writer->writeString(0, "SECTION")
        && writer->writeString(2, "HEADER")
        && writer->writeString(9, "$ACADVER")
        && writer->writeString(1, versionName);
    if (includeVariables) {
        for (const HeaderWideVariableSpec& spec : headerWideVariableSpecs()) {
            written = written && writer->writeString(9, spec.name);
            if (spec.integer) {
                written = written && writer->writeInt16(
                    spec.code, explicitZero ? 0 : spec.integerValue);
            } else {
                written = written && writer->writeDouble(
                    spec.code, explicitZero ? 0.0 : spec.realValue);
            }
        }
    }
    written = written && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF");
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

std::string dxfHeaderGeneratedOutput(
        bool binary, DRW::Version version, DRW_Header& header,
        const char* versionName) {
    if (versionName == nullptr)
        return {};
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion(versionName, true);
    bool written = writer->writeString(0, "SECTION");
    header.write(writer, version);
    written = written && !writer->hasWriteError()
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "LINE")
        && writer->writeString(5, "A0")
        && writer->writeString(8, "0")
        && writer->writeDouble(10, 1.0)
        && writer->writeDouble(20, 2.0)
        && writer->writeDouble(30, 3.0)
        && writer->writeDouble(11, 4.0)
        && writer->writeDouble(21, 5.0)
        && writer->writeDouble(31, 6.0)
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "EOF");
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

std::string dxfHeaderWideVariableOutput(bool binary, DRW::Version version,
                                        DRW_Header& header) {
    return dxfHeaderGeneratedOutput(binary, version, header,
                                    dxfHeaderVersionName(version));
}

struct HeaderWireScalar {
    std::string name;
    int code;
    double realValue;
    int integerValue;
};

bool readHeaderWireScalars(const std::string& bytes, bool binary,
                           std::vector<HeaderWireScalar>& values) {
    if (binary && bytes.size() < 22u)
        return false;
    std::istringstream input(bytes, std::ios::in | std::ios::binary);
    if (binary)
        input.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    bool awaitingSectionName = false;
    bool inHeader = false;
    std::string variable;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string record = reader->getString();
            if (!variable.empty())
                return false;
            if (record == "SECTION") {
                awaitingSectionName = true;
                inHeader = false;
            } else if (record == "ENDSEC") {
                inHeader = false;
            }
            continue;
        }
        if (awaitingSectionName && code == 2) {
            inHeader = reader->getString() == "HEADER";
            awaitingSectionName = false;
            continue;
        }
        if (!inHeader)
            continue;
        if (code == 9) {
            if (!variable.empty())
                return false;
            variable = reader->getString();
            continue;
        }
        if (variable.empty())
            continue;
        const auto& specs = headerWideVariableSpecs();
        const auto found = std::find_if(specs.begin(), specs.end(),
            [&variable](const HeaderWideVariableSpec& spec) {
                return variable == spec.name;
            });
        if (found != specs.end()) {
            if (code != found->code)
                return false;
            HeaderWireScalar value{variable, code, 0.0, 0};
            if (found->integer)
                value.integerValue = reader->getInt32();
            else
                value.realValue = reader->getDouble();
            values.push_back(std::move(value));
        }
        variable.clear();
    }
    return !awaitingSectionName && variable.empty() && inHeader == false;
}

bool headerWideVariableMatches(const DRW_Header& header,
                               const HeaderWideVariableSpec& spec,
                               bool explicitZero) {
    const auto found = header.vars.find(spec.name);
    if (found == header.vars.end() || found->second == nullptr
        || found->second->code() != spec.code)
        return false;
    if (spec.integer) {
        return found->second->type() == DRW_Variant::INTEGER
            && found->second->content.i == (explicitZero ? 0 : spec.integerValue);
    }
    return found->second->type() == DRW_Variant::DOUBLE
        && found->second->content.d == (explicitZero ? 0.0 : spec.realValue);
}

void testDxfHeaderWideVariableWireValues(TestContext& t) {
    enum class SourceMode { Nonzero, ExplicitZero, Absent };
    const std::array<SourceMode, 3> sourceModes{{
        SourceMode::Nonzero, SourceMode::ExplicitZero, SourceMode::Absent}};
    const auto& specs = headerWideVariableSpecs();
    for (const bool binary : {false, true}) {
        for (const DRW::Version version : {DRW::AC1015, DRW::AC1032}) {
            for (const SourceMode sourceMode : sourceModes) {
                const bool includeVariables = sourceMode != SourceMode::Absent;
                const char* modeName = sourceMode == SourceMode::Nonzero
                    ? "nonzero" : sourceMode == SourceMode::ExplicitZero
                        ? "explicit-zero" : "absent";
                const std::string label = std::string(binary ? "Binary " : "ASCII ")
                    + dxfHeaderVersionName(version) + " " + modeName;
                const std::string sourceBytes = dxfHeaderWideVariableInput(
                    binary, version, includeVariables,
                    sourceMode == SourceMode::ExplicitZero);
                std::vector<HeaderWireScalar> sourceWire;
                HeaderOrderCapture sourceCapture;
                const bool sourceRead = !sourceBytes.empty()
                    && readHeaderWireScalars(sourceBytes, binary, sourceWire)
                    && readHeaderOrderFile(sourceBytes, sourceCapture);
                const std::size_t expectedSourceCount = includeVariables
                    ? specs.size() : 0u;
                t.expect(sourceRead && sourceWire.size() == expectedSourceCount
                             && sourceCapture.headerCount == 1
                             && sourceCapture.lines.size() == 1
                             && sourceCapture.lines.front().basePoint.x == 1.0
                             && sourceCapture.lines.front().secPoint.z == 6.0,
                         (label + " source has exact field presence and LINE sentinel")
                             .c_str());
                for (std::size_t index = 0; index < sourceWire.size(); ++index) {
                    const HeaderWireScalar& actual = sourceWire[index];
                    const HeaderWideVariableSpec& spec = specs[index];
                    t.expect(actual.name == spec.name && actual.code == spec.code
                                 && (spec.integer
                                     ? actual.integerValue
                                         == (sourceMode == SourceMode::ExplicitZero
                                             ? 0 : spec.integerValue)
                                     : actual.realValue
                                         == (sourceMode == SourceMode::ExplicitZero
                                             ? 0.0 : spec.realValue)),
                             (label + " source raw tag matches " + spec.name).c_str());
                }
                bool sourceModelMatches = sourceRead;
                for (const HeaderWideVariableSpec& spec : specs) {
                    const bool present = sourceCapture.value.vars.count(spec.name) != 0;
                    sourceModelMatches = sourceModelMatches
                        && present == includeVariables
                        && (!includeVariables
                            || headerWideVariableMatches(sourceCapture.value, spec,
                                                         sourceMode
                                                             == SourceMode::ExplicitZero));
                }
                t.expect(sourceModelMatches,
                         (label + " source model preserves absence versus explicit zero")
                             .c_str());

                const std::string outputBytes = sourceRead
                    ? dxfHeaderWideVariableOutput(binary, version,
                                                  sourceCapture.value)
                    : std::string{};
                std::vector<HeaderWireScalar> outputWire;
                HeaderOrderCapture outputCapture;
                const bool outputRead = !outputBytes.empty()
                    && readHeaderWireScalars(outputBytes, binary, outputWire)
                    && readHeaderOrderFile(outputBytes, outputCapture);
                t.expect(outputRead && outputWire.size() == specs.size()
                             && outputCapture.headerCount == 1
                             && outputCapture.lines.size() == 1
                             && outputCapture.lines.front().basePoint.x == 1.0
                             && outputCapture.lines.front().secPoint.z == 6.0,
                         (label + " output has canonical fields and following LINE")
                             .c_str());
                for (std::size_t index = 0; index < outputWire.size(); ++index) {
                    const HeaderWireScalar& actual = outputWire[index];
                    const HeaderWideVariableSpec& spec = specs[index];
                    const bool expectZero = sourceMode != SourceMode::Nonzero;
                    t.expect(actual.name == spec.name && actual.code == spec.code
                                 && (spec.integer
                                     ? actual.integerValue
                                         == (expectZero ? 0 : spec.integerValue)
                                     : actual.realValue
                                         == (expectZero ? 0.0 : spec.realValue)),
                             (label + " output raw value matches " + spec.name).c_str());
                    t.expect(outputRead
                                 && headerWideVariableMatches(outputCapture.value,
                                                              spec, expectZero),
                             (label + " parser readback matches " + spec.name).c_str());
                }
            }
        }
    }
}

using DxfHeaderPropertyEvent = std::pair<int, std::string>;

const char* dxfCustomPropertyVersionName(DRW::Version version) {
    switch (version) {
    case DRW::AC1015: return "AC1015";
    case DRW::AC1018: return "AC1018";
    case DRW::AC1021: return "AC1021";
    case DRW::AC1032: return "AC1032";
    default: return nullptr;
    }
}
}
