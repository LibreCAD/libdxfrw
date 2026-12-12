namespace {
bool finishAc1018TableFacadeTransaction(
        dwgRW& tableFacade, TableClassSerializationProbe* tableFacadeWriter,
        TableDwgCodecProbe& table, bool rollback, std::uint64_t transaction,
        std::uint16_t classNumber, std::uint32_t tableFacadeStyleDictionaryHandle,
        std::uint32_t tableFacadeStyleHandle, std::size_t tableFacadeInitialBytes,
        std::size_t tableFacadeInitialObjects, std::size_t tableFacadeInitialSuccesses,
        std::int16_t originalObjectType, std::uint32_t originalObjectSize,
        const DRW_Line& geometryLine, const DRW_Line& failedGeometryLine,
        bool tableReferencesExact) {
    if (rollback) {
        const bool rolledBack = tableFacade.rollbackDwgWriteTransaction(
            transaction);
        std::uint16_t ignoredClass = 0u;
        const bool bytesRolledBack = tableFacadeWriter->encodedBufferSize()
            == tableFacadeInitialBytes;
        const bool objectsRolledBack =
            tableFacadeWriter->encodedObjectMapSize()
                == tableFacadeInitialObjects;
        const bool classRolledBack =
            !tableFacadeWriter->hasDwgClassDefinition(classNumber);
        const bool handleRolledBack =
            !tableFacadeWriter->getDwgClassInstanceClass(
                table.handle, ignoredClass);
        const bool dictionaryLedgerRolledBack =
            !tableFacadeWriter->emittedDictionary(
                tableFacadeStyleDictionaryHandle);
        std::uint16_t ignoredStyleClass = 0u;
        const bool styleClassLedgerRolledBack =
            !tableFacadeWriter->getDwgClassInstanceClass(
                tableFacadeStyleHandle, ignoredStyleClass);
        const bool graphRolledBack =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        const bool writesRolledBack =
            tableFacade.m_successfulEntityWrites
                == tableFacadeInitialSuccesses;
        const bool callerRestored =
            table.encodedObjectType() == originalObjectType
            && table.encodedObjectSize() == originalObjectSize
            && table.eType == DRW::TABLE && table.handle == 0xA810u
            && geometryLine.handle == 0xA811u
            && geometryLine.parentHandle == DRW::NoHandle
            && failedGeometryLine.handle == 0xA812u
            && failedGeometryLine.parentHandle == DRW::NoHandle;
        const bool passed = rolledBack
            && bytesRolledBack && objectsRolledBack && classRolledBack
            && handleRolledBack && graphRolledBack
            && dictionaryLedgerRolledBack
            && styleClassLedgerRolledBack
            && writesRolledBack && callerRestored
            && !tableFacade.hasDwgWriteFailure();
        return passed;
    }

    const bool classLedgerValid =
        tableFacadeWriter->validateDwgClassInstanceCounts();
    const bool committed = tableFacade.commitDwgWriteTransaction(
        transaction);
    const bool passed = classLedgerValid && committed
        && tableFacadeWriter->emittedHandle(table.handle)
        && tableFacadeWriter->emittedDictionary(
            tableFacadeStyleDictionaryHandle)
        && tableReferencesExact
        && tableFacade.m_successfulEntityWrites
            == tableFacadeInitialSuccesses + 2u;
    return passed;
}

bool exerciseAc1018TableFacadeAttempt(
        TestContext& t, dwgRW& tableFacade,
        TableClassSerializationProbe* tableFacadeWriter,
        std::uint32_t tableFacadeStyleDictionaryHandle, std::uint32_t tableFacadeStyleHandle,
        std::size_t tableFacadeInitialBytes, std::size_t tableFacadeInitialObjects,
        std::size_t tableFacadeInitialSuccesses, bool rollback, bool wrongStyleParent,
        bool embeddedNulStyleName, bool duplicateStyleTarget) {
    if (tableFacadeWriter == nullptr)
        return false;
    const std::uint64_t transaction =
        tableFacade.beginDwgWriteTransaction(true, true, true);
    if (transaction == 0u)
        return false;

    DRW_Textstyle textStyle;
    textStyle.name = "TABLE_ROW_TEXT";
    textStyle.font = "text.ttf";
    textStyle.setDwgCommonObjectState(0, 1, false);
    DRW_Textstyle shapeStyle;
    shapeStyle.name = "TABLE_ROW_SHAPE";
    shapeStyle.flags = 1;
    shapeStyle.font = "shape.shx";
    shapeStyle.setDwgCommonObjectState(0, 1, false);
    const auto textStyleHandle = tableFacadeWriter->emitTestStyle(textStyle);
    const auto shapeStyleHandle = tableFacadeWriter->emitTestStyle(shapeStyle);
    if (textStyleHandle == 0u || shapeStyleHandle == 0u) {
        (void)tableFacade.rollbackDwgWriteTransaction(transaction);
        return false;
    }

    const bool tableStyleRootRegistered =
        tableFacade.registerDwgNamedObjectDictionaryEntry(
            "ACAD_TABLESTYLE", tableFacadeStyleDictionaryHandle);
    DRW_Dictionary tableStyleDictionary;
    tableStyleDictionary.handle = tableFacadeStyleDictionaryHandle;
    tableStyleDictionary.parentHandle =
        DRW::DwgNamedObjectsDictionaryHandle;
    tableStyleDictionary.hardOwner = 1;
    tableStyleDictionary.cloning = 1;
    tableStyleDictionary.m_entries.push_back(
        {rollback && !wrongStyleParent && !embeddedNulStyleName
                 && !duplicateStyleTarget
             ? "LIBDXFRW_TABLE_GRAPH_WRONG_KEY"
             : "LIBDXFRW_TABLE_GRAPH_TEST",
         tableFacadeStyleHandle});
    if (duplicateStyleTarget)
        tableStyleDictionary.m_entries.push_back(
            {"LIBDXFRW_TABLE_GRAPH_ALIAS", tableFacadeStyleHandle});
    const bool tableStyleDictionaryWritten = tableStyleRootRegistered
        && tableFacade.writeDictionary(&tableStyleDictionary);
    DRW_TableStyle tableStyle;
    tableStyle.handle = tableFacadeStyleHandle;
    tableStyle.parentHandle = wrongStyleParent
        ? tableFacadeStyleDictionaryHandle + 1u
        : tableFacadeStyleDictionaryHandle;
    tableStyle.m_name = "LIBDXFRW_TABLE_GRAPH_TEST";
    if (embeddedNulStyleName) {
        tableStyle.m_name.push_back('\0');
        tableStyle.m_name += "TAIL";
    }
    for (int rowIndex = 0; rowIndex < 3; ++rowIndex) {
        DRW_TableStyleRowStyle rowStyle;
        rowStyle.m_textHeight = static_cast<double>(rowIndex + 1);
        rowStyle.m_textAlignment = 5;
        rowStyle.m_textStyleHandle = DRW::DwgStandardTextStyleHandle;
        for (int edgeIndex = 0; edgeIndex < 6; ++edgeIndex) {
            DRW_TableStyleBorder border;
            border.m_edgeFlags = 1 << edgeIndex;
            rowStyle.m_borders.push_back(border);
        }
        tableStyle.m_rowStyles.push_back(rowStyle);
    }
    const bool tableStyleWritten = tableFacade.writeTableStyle(&tableStyle);
    std::uint16_t tableStyleClassNumber = 0u;
    const bool tableStyleClassRegistered = tableFacadeWriter
        ->getDwgClassInstanceClass(tableFacadeStyleHandle,
                                   tableStyleClassNumber);
    if (!tableStyleDictionaryWritten || !tableStyleWritten
        || !tableStyleClassRegistered
        || !tableFacadeWriter->emittedDictionary(
            tableFacadeStyleDictionaryHandle)) {
        (void)tableFacade.rollbackDwgWriteTransaction(transaction);
        return false;
    }

    const std::string blockName = "*T_LIBDXFRW_FACADE_TEST";
    const std::uint32_t blockRecord = tableFacadeWriter->defineBlock(
        blockName, DRW_Coord{0.0, 0.0, 0.0});
    TableDwgCodecProbe table = makeEncodableAc1018Table();
    table.handle = 0xA810u;
    table.name = blockName;
    table.blockRecH = handle(blockRecord);
    table.m_content.m_tableStyleHandle = table.m_tableStyleHandle;
    const std::int16_t originalObjectType = table.encodedObjectType();
    const std::uint32_t originalObjectSize = table.encodedObjectSize();
    const bool classReady = blockRecord != 0u
        && tableFacade.registerTableEntityClassForWrite(&table)
        && tableFacadeWriter->registerDwgEntityClassInstance(
            table.getDwgClassNum(), table.handle);
    const std::uint16_t classNumber = table.getDwgClassNum();
    const bool frameWritten = classReady
        && tableFacade.encodeEntityForWrite(&table);
    DRW::DwgObjectFrameReceipt receipt;
    const bool receiptMatches = frameWritten
        && tableFacade.getLastDwgObjectFrame(receipt)
        && receipt.valid && receipt.objectHandle == table.handle
        && receipt.classNumber == classNumber;
    std::vector<DRW::DwgObjectHandleOccurrence> tableOccurrences;
    const bool tableOccurrencesCaptured = receiptMatches
        && tableFacade.getLastDwgObjectHandleOccurrences(
            tableOccurrences);
    const std::size_t tableBlockReferenceCount =
        static_cast<std::size_t>(std::count_if(
            tableOccurrences.cbegin(), tableOccurrences.cend(),
            [&](const DRW::DwgObjectHandleOccurrence& occurrence) {
                return occurrence.objectHandle == table.handle
                    && occurrence.token.code == DRW::DwgHardPointer
                    && occurrence.token.reference == blockRecord;
            }));
    const std::size_t tableStyleReferenceCount =
        static_cast<std::size_t>(std::count_if(
            tableOccurrences.cbegin(), tableOccurrences.cend(),
            [&](const DRW::DwgObjectHandleOccurrence& occurrence) {
                return occurrence.objectHandle == table.handle
                    && occurrence.token.code == DRW::DwgHardPointer
                    && occurrence.token.reference
                        == table.m_tableStyleHandle;
            }));
    const bool tableReferencesExact = tableOccurrencesCaptured
        && tableBlockReferenceCount == 1u
        && tableStyleReferenceCount == 1u;
    if (!receiptMatches) {
        (void)tableFacade.rollbackDwgWriteTransaction(transaction);
        return false;
    }

    if (!tableFacade.beginBlockContent(blockRecord)) {
        (void)tableFacade.rollbackDwgWriteTransaction(transaction);
        return false;
    }
    const auto unresolvedTableRowTextStyleRefused = [&]() {
        const std::uint32_t savedFlags = table.m_tableOverrideFlags;
        const std::uint32_t savedHandle =
            table.m_tableRowTextStyleHandles[0];
        table.m_tableOverrideFlags |= 0x00020000u;
        table.m_tableRowTextStyleHandles[0] = tableFacadeStyleHandle;
        const bool refused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.m_tableOverrideFlags = savedFlags;
        table.m_tableRowTextStyleHandles[0] = savedHandle;
        return refused;
    };
    DRW_Line geometryLine;
    geometryLine.handle = 0xA811u;
    geometryLine.parentHandle = DRW::NoHandle;
    geometryLine.basePoint = DRW_Coord{0.0, 0.0, 0.0};
    geometryLine.secPoint = DRW_Coord{8.0, 3.0, 0.0};
    DRW_Line failedGeometryLine;
    failedGeometryLine.handle = 0xA812u;
    failedGeometryLine.parentHandle = DRW::NoHandle;
    failedGeometryLine.basePoint = DRW_Coord{0.0, 0.0, 0.0};
    failedGeometryLine.secPoint = DRW_Coord{8.0, 0.0, 0.0};
    if (rollback) {
        const bool earlierGeometryWritten =
            tableFacade.writeLine(&geometryLine);
        tableFacade.setDwgWriteFailurePointForTest(
            dwgRW::DwgWriteFailurePoint::AfterFirstBlockOwnedEntity);
        const bool injectedFailureOccurred =
            !tableFacade.writeLine(&failedGeometryLine);
        const bool graphScopeClosed = tableFacade.endBlockContent();
        const bool closedTableGraph = graphScopeClosed
            && tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        const bool expectedGraphMismatchRefused = !closedTableGraph;
        const bool unresolvedTableRowTextStyle =
            unresolvedTableRowTextStyleRefused();
        const bool savedHasAcDbColor = table.hasDwgAcDbColorHandle();
        const std::uint32_t savedAcDbColor = table.dwgAcDbColorHandle();
        table.setDwgAcDbColorHandle(true, 0xA911u);
        const bool danglingAcDbColorRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.setDwgAcDbColorHandle(savedHasAcDbColor, savedAcDbColor);
        const std::uint32_t savedLayerHandle = table.dwgLayerHandle();
        table.setDwgLayerHandle(0xA912u);
        const bool mismatchedLayerRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.setDwgLayerHandle(savedLayerHandle);
        const UTF8STRING savedLinetypeName = table.lineType;
        const std::uint32_t savedLinetypeHandle =
            table.dwgLinetypeHandle();
        table.lineType = "CENTER";
        table.setDwgLinetypeHandle(0xA913u);
        const bool unresolvedLinetypeRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.lineType = savedLinetypeName;
        table.setDwgLinetypeHandle(savedLinetypeHandle);
        const UTF8STRING savedTableName = table.name;
        table.name = "*T_MISMATCHED";
        const bool mismatchedNameRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.name = savedTableName;
        const std::uint32_t savedTableStyleHandle =
            table.m_tableStyleHandle;
        const std::uint32_t savedContentStyleHandle =
            table.m_content.m_tableStyleHandle;
        table.m_tableStyleHandle = tableFacadeStyleDictionaryHandle;
        table.m_content.m_tableStyleHandle =
            tableFacadeStyleDictionaryHandle;
        const bool nonStyleObjectRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.m_tableStyleHandle = savedTableStyleHandle;
        table.m_content.m_tableStyleHandle = savedContentStyleHandle;
        const int savedPlotStyle = table.plotStyle;
        table.plotStyle = 0xA910;
        const bool danglingPlotStyleRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.plotStyle = savedPlotStyle;
        const bool failedGeometryCallerRestored =
            failedGeometryLine.handle == 0xA812u
            && failedGeometryLine.parentHandle == DRW::NoHandle;
        const bool tableFrameStillStaged =
            tableFacadeWriter->encodedBufferSize()
                > tableFacadeInitialBytes;
        if (!earlierGeometryWritten || !injectedFailureOccurred
            || !graphScopeClosed || !expectedGraphMismatchRefused
            || !unresolvedTableRowTextStyle
            || !danglingAcDbColorRefused
            || !mismatchedLayerRefused || !unresolvedLinetypeRefused
            || !mismatchedNameRefused || !nonStyleObjectRefused
            || !danglingPlotStyleRefused
            || !failedGeometryCallerRestored
            || !tableFrameStillStaged
            || tableFacade.m_successfulEntityWrites
                != tableFacadeInitialSuccesses + 2u) {
            (void)tableFacade.rollbackDwgWriteTransaction(transaction);
            return false;
        }
    } else {
        const bool geometryWritten = tableFacade.writeLine(&geometryLine);
        const bool graphScopeClosed = tableFacade.endBlockContent();
        const bool closedTableGraph = graphScopeClosed
            && tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        const bool expectedTableGraphClosure = true;
        // Name-bearing cases exercise only the graph predicate; the
        // current AC1018 TABLE encoder rejects nonempty row names.
        const auto checkRowStyleKinds = [&]() {
            constexpr std::array<std::uint32_t, 3> flags{{
                0x00020000u, 0x00040000u, 0x00080000u}};
            const auto savedFlags = table.m_tableOverrideFlags;
            const auto savedHandles = table.m_tableRowTextStyleHandles;
            const auto savedNames = table.m_tableRowTextStyleNames;
            bool valid = true;
            for (std::size_t i = 0u; i < flags.size(); ++i) {
                table.m_tableOverrideFlags = savedFlags | flags[i];
                for (const bool withName : {false, true}) {
                    table.m_tableRowTextStyleHandles[i] = shapeStyleHandle;
                    table.m_tableRowTextStyleNames[i] = withName
                        ? "table_row_shape" : "";
                    const bool refused =
                        !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
                    t.expect(refused, "TABLE row " + std::to_string(i)
                        + (withName ? " named" : " handle-only")
                        + " shape STYLE is refused");
                    valid = refused && valid;
                    table.m_tableRowTextStyleHandles[i] = textStyleHandle;
                    table.m_tableRowTextStyleNames[i] = withName
                        ? "table_row_text" : "";
                    const bool accepted =
                        tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
                    t.expect(accepted, "TABLE row " + std::to_string(i)
                        + (withName ? " named" : " handle-only")
                        + " text STYLE is accepted");
                    valid = accepted && valid;
                }
                table.m_tableRowTextStyleHandles = savedHandles;
                table.m_tableRowTextStyleNames = savedNames;
            }
            table.m_tableOverrideFlags = savedFlags;
            return valid && tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        };
        const bool rowStyleKindsCorrect = checkRowStyleKinds();
        const auto checkCellStyleKinds = [&]() {
            DRW_TableCell& cell = table.m_content.m_rows.front().m_cells.front();
            const auto flags = cell.m_overrideFlags;
            const auto handle = cell.m_textStyleOverrideHandle;
            cell.m_overrideFlags |= 0x10u;
            cell.m_textStyleOverrideHandle = shapeStyleHandle;
            const bool shapeRefused =
                !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
            cell.m_textStyleOverrideHandle = textStyleHandle;
            const bool textAccepted =
                tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
            cell.m_textStyleOverrideHandle = 0xEAAAu;
            const bool unknownAccepted =
                tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
            cell.m_overrideFlags &= ~0x10u;
            cell.m_textStyleOverrideHandle = shapeStyleHandle;
            const bool unselectedNotClassified =
                tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
            cell.m_overrideFlags = flags;
            cell.m_textStyleOverrideHandle = handle;
            t.expect(shapeRefused && textAccepted && unknownAccepted
                     && unselectedNotClassified,
                     "TABLE cell graph classifies only selected known shape STYLE targets");
            return shapeRefused && textAccepted && unknownAccepted
                && unselectedNotClassified
                && tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        };
        const bool cellStyleKindsCorrect = checkCellStyleKinds();
        const bool unresolvedTableRowTextStyle =
            unresolvedTableRowTextStyleRefused();
        const bool savedHasAcDbColor = table.hasDwgAcDbColorHandle();
        const std::uint32_t savedAcDbColor = table.dwgAcDbColorHandle();
        table.setDwgAcDbColorHandle(true, 0xA911u);
        const bool danglingAcDbColorRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.setDwgAcDbColorHandle(savedHasAcDbColor, savedAcDbColor);
        const std::uint32_t savedLayerHandle = table.dwgLayerHandle();
        table.setDwgLayerHandle(0xA912u);
        const bool mismatchedLayerRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.setDwgLayerHandle(savedLayerHandle);
        const UTF8STRING savedLinetypeName = table.lineType;
        const std::uint32_t savedLinetypeHandle =
            table.dwgLinetypeHandle();
        table.lineType = "CENTER";
        table.setDwgLinetypeHandle(0xA913u);
        const bool unresolvedLinetypeRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.lineType = savedLinetypeName;
        table.setDwgLinetypeHandle(savedLinetypeHandle);
        const UTF8STRING savedTableName = table.name;
        table.name = "*T_MISMATCHED";
        const bool mismatchedNameRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.name = savedTableName;
        const std::uint32_t savedTableStyleHandle =
            table.m_tableStyleHandle;
        const std::uint32_t savedContentStyleHandle =
            table.m_content.m_tableStyleHandle;
        table.m_tableStyleHandle = tableFacadeStyleDictionaryHandle;
        table.m_content.m_tableStyleHandle =
            tableFacadeStyleDictionaryHandle;
        const bool nonStyleObjectRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.m_tableStyleHandle = savedTableStyleHandle;
        table.m_content.m_tableStyleHandle = savedContentStyleHandle;
        const int savedPlotStyle = table.plotStyle;
        table.plotStyle = 0xA910;
        const bool danglingPlotStyleRefused =
            !tableFacadeWriter->hasClosedAc1018TableBlockGraph(table);
        table.plotStyle = savedPlotStyle;
        if (!geometryWritten || !graphScopeClosed
            || closedTableGraph != expectedTableGraphClosure
            || !rowStyleKindsCorrect || !cellStyleKindsCorrect
            || !unresolvedTableRowTextStyle
            || !danglingAcDbColorRefused
            || !mismatchedLayerRefused || !unresolvedLinetypeRefused
            || !mismatchedNameRefused || !nonStyleObjectRefused
            || !danglingPlotStyleRefused) {
            (void)tableFacade.rollbackDwgWriteTransaction(transaction);
            return false;
        }
    }

    return finishAc1018TableFacadeTransaction(tableFacade, tableFacadeWriter, table,
        rollback, transaction, classNumber, tableFacadeStyleDictionaryHandle,
        tableFacadeStyleHandle, tableFacadeInitialBytes, tableFacadeInitialObjects,
        tableFacadeInitialSuccesses, originalObjectType, originalObjectSize,
        geometryLine, failedGeometryLine, tableReferencesExact);
}

bool testR2007TableCellTypeReaderCellOverrideVectors(
        TestContext& t, TableDwgCodecProbe& table) {
    TableDwgCodecProbe cellTextStyleTable = makeEncodableAc1018Table();
    DRW_TableCell& cellTextStyleCell =
        cellTextStyleTable.m_content.m_rows.front().m_cells.front();
    cellTextStyleCell.m_overrideFlags = 0x00000010u;
    cellTextStyleCell.m_textStyleOverrideHandle = 0xA903u;
    dwgBufferW cellTextStyleBody;
    dwgBufferW cellTextStyleHandles;
    dwgBufferW cellTextStyleTypePrefix;
    cellTextStyleTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t cellTextStyleObjectSizeBit =
        cellTextStyleTypePrefix.bitCount();
    const bool cellTextStyleEncoded = cellTextStyleTable.encodeAsTableClass(
        DRW::AC1018, cellTextStyleBody, cellTextStyleHandles);
    const std::uint64_t cellTextStyleBodyEndBit = cellTextStyleBody.bitCount();
    constexpr std::int32_t cellTextStyleSentinel = 0x51CA0010;
    cellTextStyleBody.putBitLong(cellTextStyleSentinel);
    cellTextStyleBody.patchRawLong32AtBit(
        cellTextStyleObjectSizeBit,
        static_cast<std::uint32_t>(cellTextStyleBody.bitCount()));
    appendBits(cellTextStyleBody, cellTextStyleHandles);
    dwgBuffer cellTextStyleInput(cellTextStyleBody.data().data(),
                                 cellTextStyleBody.data().size());
    TableDwgCodecProbe cellTextStyleReadback;
    const bool cellTextStyleRead = cellTextStyleEncoded
        && cellTextStyleReadback.parseDwg(DRW::AC1018,
                                          &cellTextStyleInput);
    const bool cellTextStyleMatches = cellTextStyleRead
        && cellTextStyleInput.isGood()
        && cellTextStyleReadback.m_semanticContentComplete
        && cellTextStyleReadback.m_content.m_rows.front().m_cells.front()
            .m_overrideFlags == 0x10u
        && cellTextStyleReadback.m_content.m_rows.front().m_cells.front()
            .m_textStyleOverrideHandle == 0xA903u
        && cellTextStyleReadback.m_tableStyleHandle
            == cellTextStyleTable.m_tableStyleHandle
        && cursorBit(cellTextStyleInput) == cellTextStyleBodyEndBit;
    t.expect(cellTextStyleMatches,
             "AC1018 TABLE cell text-style hard pointer lands in the override slot while table/style handles remain distinct");
    if (cellTextStyleMatches) {
        const std::int32_t sentinel = cellTextStyleInput.getBitLong();
        t.expect(cellTextStyleInput.isGood()
                     && sentinel == cellTextStyleSentinel,
                 "AC1018 TABLE cell text-style override preserves following body sentinel");
    }

    TableDwgCodecProbe cellBorderTable = makeEncodableAc1018Table();
    DRW_TableCell& cellBorderCell =
        cellBorderTable.m_content.m_rows.front().m_cells.front();
    cellBorderCell.m_overrideFlags = 0x0003FFC0u;
    cellBorderCell.m_edgeFlags = 0x0F;
    const std::array<int, 4> cellBorderColors = {{256, 0, 7, 255}};
    const std::array<int, 4> cellBorderLineweights = {{0, 5, 9, 13}};
    const std::array<bool, 4> cellBorderVisibilities = {{true, false, true, false}};
    for (std::size_t edge = 0u; edge < cellBorderColors.size(); ++edge) {
        DRW_TableBorder& border = cellBorderCell.m_borders[edge];
        border.m_colorRgb = cellBorderColors[edge];
        border.m_lineWeight = cellBorderLineweights[edge];
        border.m_visible = cellBorderVisibilities[edge];
        border.m_hasDxfVisibility = true;
    }
    dwgBufferW cellBorderBody;
    dwgBufferW cellBorderHandles;
    dwgBufferW cellBorderTypePrefix;
    cellBorderTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t cellBorderObjectSizeBit =
        cellBorderTypePrefix.bitCount();
    const bool cellBorderEncoded = cellBorderTable.encodeAsTableClass(
        DRW::AC1018, cellBorderBody, cellBorderHandles);
    const std::uint64_t cellBorderBodyEndBit = cellBorderBody.bitCount();
    constexpr std::int32_t cellBorderSentinel = 0x51CA3FFC;
    cellBorderBody.putBitLong(cellBorderSentinel);
    cellBorderBody.patchRawLong32AtBit(
        cellBorderObjectSizeBit,
        static_cast<std::uint32_t>(cellBorderBody.bitCount()));
    appendBits(cellBorderBody, cellBorderHandles);
    dwgBuffer cellBorderInput(cellBorderBody.data().data(),
                              cellBorderBody.data().size());
    TableDwgCodecProbe cellBorderReadback;
    const bool cellBorderRead = cellBorderEncoded
        && cellBorderReadback.parseDwg(DRW::AC1018, &cellBorderInput);
    bool cellBorderMatches = cellBorderRead && cellBorderInput.isGood()
        && cellBorderReadback.m_semanticContentComplete
        && cursorBit(cellBorderInput) == cellBorderBodyEndBit;
    if (cellBorderMatches) {
        const DRW_TableCell& readCell =
            cellBorderReadback.m_content.m_rows.front().m_cells.front();
        cellBorderMatches = readCell.m_overrideFlags == 0x0003FFC0u
            && readCell.m_edgeFlags == 0x0F;
        for (std::size_t edge = 0u;
             edge < cellBorderColors.size() && cellBorderMatches; ++edge) {
            const DRW_TableBorder& border = readCell.m_borders[edge];
            cellBorderMatches = border.m_colorRgb == cellBorderColors[edge]
                && border.m_lineWeight == cellBorderLineweights[edge]
                && border.m_visible == cellBorderVisibilities[edge]
                && border.m_hasDxfVisibility;
        }
    }
    t.expect(cellBorderMatches,
             "AC1018 TABLE four-edge color, lineweight, and visibility overrides round-trip");
    if (cellBorderMatches) {
        const std::int32_t sentinel = cellBorderInput.getBitLong();
        t.expect(cellBorderInput.isGood() && sentinel == cellBorderSentinel,
                 "AC1018 TABLE cell border overrides preserve following body sentinel");
    }

    TableDwgCodecProbe combinedCellOverridesTable =
        makeEncodableAc1018Table();
    DRW_TableCell& combinedCellOverrides =
        combinedCellOverridesTable.m_content.m_rows.front().m_cells.front();
    combinedCellOverrides.m_overrideFlags = 0x0003FFFFu;
    combinedCellOverrides.m_edgeFlags = 0x0F;
    combinedCellOverrides.m_textAlignment = 5;
    combinedCellOverrides.m_backgroundEnabled = true;
    combinedCellOverrides.m_fillColorRgb = 256;
    combinedCellOverrides.m_textColorRgb = 13;
    combinedCellOverrides.m_textStyleOverrideHandle = 0xA904u;
    combinedCellOverrides.m_textHeight = 2.75;
    for (std::size_t edge = 0u; edge < cellBorderColors.size(); ++edge) {
        DRW_TableBorder& border = combinedCellOverrides.m_borders[edge];
        border.m_colorRgb = cellBorderColors[edge];
        border.m_lineWeight = cellBorderLineweights[edge];
        border.m_visible = cellBorderVisibilities[edge];
        border.m_hasDxfVisibility = true;
    }
    dwgBufferW combinedCellOverridesBody;
    dwgBufferW combinedCellOverridesHandles;
    dwgBufferW combinedCellOverridesTypePrefix;
    combinedCellOverridesTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t combinedCellOverridesObjectSizeBit =
        combinedCellOverridesTypePrefix.bitCount();
    const bool combinedCellOverridesEncoded =
        combinedCellOverridesTable.encodeAsTableClass(
            DRW::AC1018, combinedCellOverridesBody,
            combinedCellOverridesHandles);
    const std::uint64_t combinedCellOverridesBodyEndBit =
        combinedCellOverridesBody.bitCount();
    constexpr std::int32_t combinedCellOverridesSentinel = 0x51CA3FFF;
    combinedCellOverridesBody.putBitLong(combinedCellOverridesSentinel);
    combinedCellOverridesBody.patchRawLong32AtBit(
        combinedCellOverridesObjectSizeBit,
        static_cast<std::uint32_t>(combinedCellOverridesBody.bitCount()));
    appendBits(combinedCellOverridesBody, combinedCellOverridesHandles);
    dwgBuffer combinedCellOverridesInput(
        combinedCellOverridesBody.data().data(),
        combinedCellOverridesBody.data().size());
    TableDwgCodecProbe combinedCellOverridesReadback;
    const bool combinedCellOverridesRead = combinedCellOverridesEncoded
        && combinedCellOverridesReadback.parseDwg(
            DRW::AC1018, &combinedCellOverridesInput);
    const DRW_TableCell *combinedCellOverridesActual =
        combinedCellOverridesRead
            && combinedCellOverridesReadback.m_content.m_rows.size() == 1u
            && combinedCellOverridesReadback.m_content.m_rows.front()
                .m_cells.size() == 1u
        ? &combinedCellOverridesReadback.m_content.m_rows.front().m_cells.front()
        : nullptr;
    bool combinedCellOverridesMatch = combinedCellOverridesActual != nullptr
        && combinedCellOverridesInput.isGood()
        && combinedCellOverridesReadback.m_semanticContentComplete
        && combinedCellOverridesActual->m_overrideFlags == 0x0003FFFFu
        && combinedCellOverridesActual->m_edgeFlags == 0x0F
        && combinedCellOverridesActual->m_textAlignment == 5
        && combinedCellOverridesActual->m_backgroundEnabled
        && combinedCellOverridesActual->m_fillColorRgb == 256
        && combinedCellOverridesActual->m_textColorRgb == 13
        && combinedCellOverridesActual->m_textStyleOverrideHandle == 0xA904u
        && combinedCellOverridesActual->m_textHeight == 2.75
        && cursorBit(combinedCellOverridesInput)
            == combinedCellOverridesBodyEndBit;
    for (std::size_t edge = 0u;
         edge < cellBorderColors.size() && combinedCellOverridesMatch; ++edge) {
        const DRW_TableBorder& border =
            combinedCellOverridesActual->m_borders[edge];
        combinedCellOverridesMatch = border.m_colorRgb
                == cellBorderColors[edge]
            && border.m_lineWeight == cellBorderLineweights[edge]
            && border.m_visible == cellBorderVisibilities[edge]
            && border.m_hasDxfVisibility;
    }
    t.expect(combinedCellOverridesMatch,
             "AC1018 TABLE all admitted cell override fields and hard-pointer slot round-trip together");
    if (combinedCellOverridesMatch) {
        const std::int32_t sentinel = combinedCellOverridesInput.getBitLong();
        t.expect(combinedCellOverridesInput.isGood()
                     && sentinel == combinedCellOverridesSentinel,
                 "AC1018 TABLE combined cell overrides preserve following body sentinel");
    }

    DRW_Header tableFrameHeader;
    TableClassSerializationProbe tableFrameWriter(nullptr, &tableFrameHeader);
    const dwgWriter::CompoundWriteCheckpoint tableFrameCheckpoint =
        tableFrameWriter.checkpointCompoundWrite();
    const std::string tableFrameBlockName = "*T_LIBDXFRW_TEST";
    const std::uint32_t tableFrameBlockRecord = tableFrameWriter.defineBlock(
        tableFrameBlockName, DRW_Coord{0.0, 0.0, 0.0});
    TableDwgCodecProbe tableFrame = makeEncodableAc1018Table();
    tableFrame.name = tableFrameBlockName;
    tableFrame.blockRecH = handle(tableFrameBlockRecord);
    t.expect(tableFrame.lineType == "BYLAYER"
                 && tableFrame.rawLinetypeFlags() == 0u
                 && tableFrame.dwgLinetypeHandle() == 0u,
             "AC1018 TABLE frame starts with coherent default linetype state");
    const bool tableFrameClassRegistered = tableFrameBlockRecord != 0u
        && tableFrameWriter.registerTableEntityClass(&tableFrame);
    const bool tableFrameInstanceRegistered = tableFrameClassRegistered
        && tableFrameWriter.registerDwgEntityClassInstance(
            tableFrame.getDwgClassNum(), tableFrame.handle);
    const bool tableFrameEncoded = tableFrameInstanceRegistered
        && tableFrameWriter.encodeEntity(&tableFrame);
    t.expect(tableFrameInstanceRegistered,
             "AC1018 TABLE frame test registers its class instance");
    t.expect(tableFrameEncoded,
             "AC1018 TABLE frame test encodes the generated entity");
    t.expect(tableFrameEncoded && tableFrame.lineType == "BYLAYER"
                 && tableFrame.rawLinetypeFlags() == 0u
                 && tableFrame.dwgLinetypeHandle() == 0u,
             "AC1018 TABLE writer preserves BYLAYER as an implicit common-header state");
    DRW::DwgObjectFrameReceipt tableFrameReceipt;
    const bool tableFrameReceiptCaptured = tableFrameEncoded
        && tableFrameWriter.getLastDwgObjectFrame(tableFrameReceipt);
    std::uint16_t tableFrameClassForHandle = 0u;
    const bool tableFrameClassLedgerValid =
        tableFrameWriter.getDwgClassInstanceClass(
            tableFrame.handle, tableFrameClassForHandle)
        && tableFrameClassForHandle == tableFrame.getDwgClassNum()
        && tableFrameWriter.validateDwgClassInstanceCounts();
    const bool tableFrameCommitProven = tableFrameReceiptCaptured
        && tableFrameReceipt.valid
        && tableFrameReceipt.objectHandle == tableFrame.handle
        && tableFrameReceipt.classNumber == tableFrame.getDwgClassNum()
        && tableFrameReceipt.dataBitSize != 0u
        && tableFrameClassLedgerValid
        && tableFrameWriter.hasEmittedObjectHandle(tableFrame.handle);
    tableFrameWriter.rollbackCompoundWrite(tableFrameCheckpoint);
    std::uint16_t rolledBackTableFrameClass = 0u;
    const bool tableFrameTransactionRolledBack =
        tableFrameCommitProven
        && !tableFrameWriter.hasDwgClassDefinition(
            tableFrame.getDwgClassNum())
        && !tableFrameWriter.hasEmittedObjectHandle(tableFrame.handle)
        && !tableFrameWriter.getDwgClassInstanceClass(
            tableFrame.handle, rolledBackTableFrameClass)
        && tableFrameWriter.validateDwgClassInstanceCounts();
    t.expect(tableFrameTransactionRolledBack,
             "AC1018 TABLE entity frame commit publishes its registered CLASS instance and outer rollback removes the frame and ledgers");

    DRW_Header tableFacadeHeader;
    dwgRW tableFacade(nullptr);
    tableFacade.writer = std::make_unique<TableClassSerializationProbe>(
        nullptr, &tableFacadeHeader);
    tableFacade.version = DRW::AC1018;
    auto* tableFacadeWriter = dynamic_cast<TableClassSerializationProbe*>(
        tableFacade.writer.get());
    constexpr std::uint32_t tableFacadeStyleDictionaryHandle = 0xA6FFu;
    constexpr std::uint32_t tableFacadeStyleHandle = 0xA700u;
    const std::size_t tableFacadeInitialBytes =
        tableFacadeWriter == nullptr ? 0u : tableFacadeWriter->encodedBufferSize();
    const std::size_t tableFacadeInitialObjects =
        tableFacadeWriter == nullptr ? 0u : tableFacadeWriter->encodedObjectMapSize();
    const std::size_t tableFacadeInitialSuccesses =
        tableFacade.m_successfulEntityWrites;
    const auto tableFacadeAttempt = [&](bool rollback,
                                        bool wrongStyleParent = false,
                                        bool embeddedNulStyleName = false,
                                        bool duplicateStyleTarget = false) {
        return exerciseAc1018TableFacadeAttempt(t, tableFacade, tableFacadeWriter,
            tableFacadeStyleDictionaryHandle, tableFacadeStyleHandle, tableFacadeInitialBytes,
            tableFacadeInitialObjects, tableFacadeInitialSuccesses, rollback, wrongStyleParent,
            embeddedNulStyleName, duplicateStyleTarget);
    };
    const bool tableRollback = tableFacadeAttempt(true);
    const bool tableWrongStyleParent = tableFacadeAttempt(true, true);
    const bool tableEmbeddedNulStyle = tableFacadeAttempt(true, false, true);
    const bool tableDuplicateStyleTarget =
        tableFacadeAttempt(true, false, false, true);
    const bool tableCommit = tableFacadeAttempt(false);
    t.expect(tableRollback, "AC1018 TABLE graph transaction rolls back");
    t.expect(tableWrongStyleParent,
             "AC1018 TABLE graph rejects wrong TABLESTYLE parent and rolls back");
    t.expect(tableEmbeddedNulStyle,
             "AC1018 TABLE graph rejects embedded-NUL TABLESTYLE name and rolls back");
    t.expect(tableDuplicateStyleTarget,
             "AC1018 TABLE graph rejects duplicate TABLESTYLE target and rolls back");
    t.expect(tableCommit, "AC1018 TABLE graph commits a closed profile");
    const bool facadeRollbackAndRetry = tableRollback
        && tableWrongStyleParent && tableEmbeddedNulStyle
        && tableDuplicateStyleTarget && tableCommit;
    t.expect(facadeRollbackAndRetry,
             "AC1018 TABLE frame references its TABLESTYLE and *T block exactly once, closes owned-entity/reverse-INSERT edges, then rolls back and retries atomically");

    return true;
}

void testAc1018TableCellPreflightRefusals(
        TestContext& t, TableWriterPreflight& preflight) {
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unsupported version without writing",
        DRW::AC1021,
        [](TableDwgCodecProbe&) {});
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a mutated public entity type without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.eType = DRW::INSERT; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unsupported table override bits without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableOverrideFlags = 0x00000020u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects an additional column without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_columns.push_back(DRW_TableColumn{});
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects an unencoded column name without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_columns.front().m_name = "NamedColumn";
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects an unencoded cell style ID without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_styleId = 2;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a cell text-style override handle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front()
                .m_textStyleOverrideHandle = 0xA801u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained SEQEND metadata without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.seqEndEntity = std::make_shared<DRW_SeqEnd>();
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects incomplete semantic content without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_hasSemanticContent = true;
            table.m_semanticContentComplete = false;
        });
    {
        TableDwgCodecProbe incompleteDxf = makeEncodableAc1018Table();
        std::istringstream unsupportedFieldStream(
            "100\nAcDbTable\n97\n1\n");
        std::unique_ptr<dxfReader> unsupportedFieldReader =
            std::make_unique<dxfReaderAscii>(&unsupportedFieldStream);
        int unsupportedFieldCode = 0;
        const bool readSubclass = unsupportedFieldReader->readRec(
            &unsupportedFieldCode);
        const bool parsedSubclass = readSubclass && unsupportedFieldCode == 100
            && incompleteDxf.parseCode(unsupportedFieldCode,
                                       unsupportedFieldReader);
        const bool readUnsupportedField = parsedSubclass
            && unsupportedFieldReader->readRec(&unsupportedFieldCode);
        const bool parsedUnsupportedField = readUnsupportedField
            && unsupportedFieldCode == 97
            && incompleteDxf.parseCode(unsupportedFieldCode,
                                       unsupportedFieldReader);
        dwgBufferW body;
        dwgBufferW handles;
        body.putBit(true);
        handles.putBit(false);
        const std::uint64_t bodyBefore = body.bitCount();
        const std::uint64_t handlesBefore = handles.bitCount();
        const bool encodedIncompleteDxf = incompleteDxf.encodeAsTableClass(
            DRW::AC1018, body, handles);
        t.expect(parsedUnsupportedField && !incompleteDxf.m_hasSemanticContent
                     && !incompleteDxf.m_semanticContentComplete,
                 "AC1018 TABLE test creates unsupported pre-grid DXF metadata");
        t.expect(!encodedIncompleteDxf
                     && body.bitCount() == bodyBefore
                     && handles.bitCount() == handlesBefore,
                 "AC1018 TABLE encoder refuses unsupported pre-grid DXF metadata atomically");
    }
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a detached cell value handle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_valueHandle = 0xA800u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects cell text-style flag with a missing hard pointer without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_overrideFlags = 0x10u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects out-of-domain selected cell alignment without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            auto& cell = table.m_content.m_rows.front().m_cells.front();
            cell.m_overrideFlags = 1u;
            cell.m_textAlignment = 10;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unflagged cell alignment residue without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_textAlignment = 5;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unflagged cell fill state without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_backgroundEnabled = true;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unflagged cell fill color without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_fillColorRgb = 7;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unsupported true-color cell override without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            auto& cell = table.m_content.m_rows.front().m_cells.front();
            cell.m_overrideFlags = 0x04u;
            cell.m_fillColorRgb = 7;
            cell.m_fillColorMethod = 0xC2u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects an unsupported cell override bit without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_overrideFlags = 0x40000u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects nonpositive selected cell text height without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            auto& cell = table.m_content.m_rows.front().m_cells.front();
            cell.m_overrideFlags = 0x20u;
            cell.m_textHeight = 0.0;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unflagged cell text-height residue without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_textHeight = 2.75;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a selected edge override missing its edge flag without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            auto& cell = table.m_content.m_rows.front().m_cells.front();
            cell.m_overrideFlags = 0x40u;
            cell.m_borders[0].m_colorRgb = 7;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects an invalid cell border lineweight without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            auto& cell = table.m_content.m_rows.front().m_cells.front();
            cell.m_overrideFlags = 0x400u;
            cell.m_edgeFlags = 1;
            cell.m_borders[0].m_lineWeight = -1;
        });
}

bool testR2007TableCellTypeReaderAtomicPreflightVectors(
        TestContext& t, TableDwgCodecProbe& table,
        TableWriterPreflight& preflight) {
    testAc1018TableCellPreflightRefusals(t, preflight);
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a missing BLOCK_RECORD handle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.blockRecH.ref = 0u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained BLOCK_RECORD wire code without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.blockRecH.code = 5u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained BLOCK_RECORD wire size without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.blockRecH.size = 2u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained BLOCK_RECORD raw role without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.blockRecH.rawCode = 5u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained BLOCK_RECORD wide handle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.blockRecH.ref64 = 0x1A600u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a missing TABLESTYLE handle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.m_tableStyleHandle = 0u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects an unclosed extension-dictionary reference without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.xDictHandle = 0xA90Fu; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a null layer reference without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.setDwgLayerHandle(0u); });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects named linetype without a handle",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.lineType = "CENTER"; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects explicit linetype flag without a handle",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.setRawLinetypeFlags(3u); });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects BYLAYER with a conflicting linetype handle",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.setDwgLinetypeHandle(0xA901u);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects BYBLOCK flag with BYLAYER name",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.setRawLinetypeFlags(1u); });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects CONTINUOUS flag with BYLAYER name",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.setRawLinetypeFlags(2u); });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects out-of-range linetype flags",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.setRawLinetypeFlags(4u); });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects inconsistent AcDbColor presence without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.setRawAcDbColorHandleState(true, 0u);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects an unadvertised AcDbColor handle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.setRawAcDbColorHandleState(false, 0xA905u);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a negative plot-style handle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.plotStyle = -1; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects non-finite linetype scale without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.ltypeScale = std::numeric_limits<double>::quiet_NaN();
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects zero linetype scale without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.ltypeScale = 0.0; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects negative linetype scale without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.ltypeScale = -1.0; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects invalid lineweight code without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.lWeight = static_cast<DRW_LW_Conv::lineWidth>(28);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects ACI outside its domain without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.color = 257; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects oversized RGB without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.color24 = 0x01000000; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects invalid negative RGB without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.color24 = -2; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects color name without AcDbColor target",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.colorName = "NamedColor"; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects inline RGB alongside AcDbColor target",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.setRawAcDbColorHandleState(true, 0xA906u);
            table.color24 = 0x123456;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a missing entity handle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.handle = 0u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects invalid grid counts and spacing without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.colcount = 2;
            table.rowcount = 2;
            table.colspace = 1.0;
            table.rowspace = 1.0;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects columns above its bounded grid limit without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.colcount = 1001;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects rows above its bounded grid limit without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.rowcount = 10001;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a grid above its total cell budget without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            // Both individual limits are respected; 1000 * 201 exceeds the
            // 200000-cell total budget and must be rejected before grid shape
            // or row/column vectors are inspected.
            table.colcount = 1000;
            table.rowcount = 201;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a mismatched owner record without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_ownerBlockRecordHandle = 0xA901u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects default-version and value flags without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_dataVersion = 1;
            table.m_valueFlag = 1;
            table.m_borderColorOverrideFlags = 1u;
            table.m_borderLineweightOverrideFlags = 1u;
            table.m_borderVisibilityOverrideFlags = 1u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder refuses table scalar override bits outside the ODA profile without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableOverrideFlags = 0x00000020u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder refuses title suppression residue without its flag",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.m_titleSuppressed = true; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder refuses header suppression without its implicit-true flag",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.m_headerSuppressed = true; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder refuses non-domain flow direction",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableOverrideFlags = 0x00000004u;
            table.m_flowDirection = 2;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder refuses negative selected cell margin",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableOverrideFlags = 0x00000008u;
            table.m_horizontalCellMargin = -0.5;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder refuses unflagged cell-margin residue",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_horizontalCellMargin = 0.5;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects owned attributes without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.attribHandles.push_back(handle(0xA900u));
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects attached ATTRIB models without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.attlist.push_back(std::make_shared<DRW_Attrib>());
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained SEQEND wire code without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.seqendH.code = 5u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained SEQEND wire size without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.seqendH.size = 1u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained SEQEND wire role without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.seqendH.rawCode = DRW::DwgSoftPointer;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained SEQEND wide handle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.seqendH.ref64 = 0xA900u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects EED without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.extData.push_back(
                std::make_shared<DRW_Variant>(1000, std::string("x")));
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects pending APPID resolution without EED values",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.pendingAppIdResolutions.push_back(
                DRW_Entity::PendingHandleRef{});
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects pending LAYER resolution without EED values",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.pendingLayerRefResolutions.push_back(
                DRW_Entity::PendingHandleRef{});
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects stale APPID writer resolution without EED values",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.addStaleAppIdWriterRef();
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects stale LAYER writer resolution without EED values",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.addStaleLayerWriterRef();
        });
    for (const bool appIdReference : {true, false}) {
        std::vector<DRW_Entity::PendingHandleRef> appIdRefs;
        std::vector<DRW_Entity::PendingHandleRef> layerRefs;
        auto& staleRefs = appIdReference ? appIdRefs : layerRefs;
        staleRefs.push_back(DRW_Entity::PendingHandleRef{});
        dwgBufferW eedOutput;
        eedOutput.putBit(true);
        const std::uint64_t eedOutputBefore = eedOutput.bitCount();
        const bool encodedEmptyEed = DRW_Entity::encodeDwgEed(
            DRW::AC1018, {}, appIdRefs, layerRefs, 30u, eedOutput);
        t.expect(!encodedEmptyEed
                     && eedOutput.bitCount() == eedOutputBefore,
                 appIdReference
                     ? "Shared EED encoder rejects stale APPID refs with an empty payload atomically"
                     : "Shared EED encoder rejects stale LAYER refs with an empty payload atomically");
    }
    for (const bool appIdReference : {true, false}) {
        CommonEntityHandleCodecProbe common;
        common.setCommonHandleState(0xA501u, DRW::DwgLayer0Handle,
                                    0u, 0u, 0u, 0u);
        auto& staleRefs = appIdReference
            ? common.pendingAppIdResolutions
            : common.pendingLayerRefResolutions;
        staleRefs.push_back(DRW_Entity::PendingHandleRef{});
        dwgBufferW commonOutput;
        commonOutput.putBit(true);
        const std::uint64_t commonOutputBefore = commonOutput.bitCount();
        const bool encodedCommon = common.encodeCommonData(
            DRW::AC1018, commonOutput);
        t.expect(!encodedCommon
                     && commonOutput.bitCount() == commonOutputBefore,
                 appIdReference
                     ? "Shared common-entity encoder rejects pending APPID refs before writing"
                     : "Shared common-entity encoder rejects pending LAYER refs before writing");
    }
    for (const bool appIdReference : {true, false}) {
        CommonEntityHandleCodecProbe common;
        common.setCommonHandleState(0xA501u, DRW::DwgLayer0Handle,
                                    0u, 0u, 0u, 0u);
        common.addStaleCommonEedWriterRef(appIdReference);
        dwgBufferW commonOutput;
        commonOutput.putBit(true);
        const std::uint64_t commonOutputBefore = commonOutput.bitCount();
        const bool encodedCommon = common.encodeCommonData(
            DRW::AC1018, commonOutput);
        t.expect(!encodedCommon
                     && commonOutput.bitCount() == commonOutputBefore,
                 appIdReference
                     ? "Shared common-entity encoder rejects stale APPID writer refs before writing"
                     : "Shared common-entity encoder rejects stale LAYER writer refs before writing");
    }
    return true;
}

void testTableCommonEntityPreflightProfiles(TestContext& t, TableWriterPreflight& preflight) {
    const auto checkCommonAppData = [&](
            std::list<std::list<DRW_Variant>> appData,
            std::vector<std::uint32_t> reactors, std::uint32_t xDictionary,
            bool expected) {
        CommonEntityHandleCodecProbe common;
        common.setCommonHandleState(0xA501u, DRW::DwgLayer0Handle,
                                    0u, 0u, 0u, 0u);
        common.appData = std::move(appData);
        common.reactorHandles = std::move(reactors);
        common.xDictHandle = xDictionary;
        dwgBufferW output;
        output.putBit(true);
        const std::uint64_t before = output.bitCount();
        const bool encoded = common.encodeCommonData(DRW::AC1018, output);
        return encoded == expected
            && (expected ? output.bitCount() > before
                         : output.bitCount() == before);
    };
    t.expect(checkCommonAppData(
                 {{{102, std::string("ACAD_REACTORS")},
                   {330, std::string("A501")},
                   {102, std::string("}")}},
                  {{102, std::string("ACAD_XDICTIONARY")},
                   {360, std::string("A502")},
                   {102, std::string("}")}}},
                 {0xA501u}, 0xA502u, true),
             "Shared common-entity encoder maps matching reactor and xdictionary appData");
    t.expect(checkCommonAppData(
                 {{{102, std::string("CUSTOM_APP")},
                   {1, std::string("opaque metadata")},
                   {102, std::string("}")}}},
                 {}, 0u, false),
             "Shared common-entity encoder refuses unmodeled appData before writing");
    t.expect(checkCommonAppData(
                 {{{102, std::string("ACAD_REACTORS")},
                   {330, std::string("A503")},
                   {102, std::string("}")}}},
                 {0xA501u}, 0u, false),
             "Shared common-entity encoder refuses reactor appData that disagrees with the modeled handles");
    t.expect(checkCommonAppData(
                 {{{102, std::string("ACAD_XDICTIONARY")},
                   {330, std::string("A502")},
                   {102, std::string("}")}}},
                 {}, 0xA502u, false),
             "Shared common-entity encoder refuses xdictionary appData with the wrong group-code role");
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unencoded DXF application groups without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            std::list<DRW_Variant> group;
            group.emplace_back(102, std::string("{CUSTOM_APP}"));
            group.emplace_back(1, std::string("opaque payload"));
            group.emplace_back(102, std::string("}"));
            table.appData.push_back(std::move(group));
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects proxy graphics without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.proxyGraphics = "x"; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects stale proxy byte count without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.numProxyGraph = 1; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects reactors without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.reactorHandles.push_back(0xA900u);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects stale reactor count without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.setDeclaredReactorCount(1); });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects newer material state without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.material = 0xA900u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects newer shadow state without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.shadow = DRW::IgnoreShadows;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects newer shadow handle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.shadowHandle = 0xA900u; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects newer visual-style references without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.fullVisualStyleHandle = 0xA901u;
            table.faceVisualStyleHandle = 0xA902u;
            table.edgeVisualStyleHandle = 0xA903u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects DataStorage header flag without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.setHasDataStorageBinaryData(true);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects DataStorage record linkage without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.hasDataStorageRecord = true;
            table.dataStorageHandle = 0xA904u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained DataStorage key and bytes without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.dataStorageHandleKey = "TABLE_DATA";
            table.dataStorageData.push_back(0xA5u);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects DataStorage segment schema indices without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.dataStorageSegmentIndex = 1u;
            table.dataStorageSchemaIndex = 1u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects DataStorage payload marker metadata without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.hasDataStoragePayloadMarker = true;
            table.dataStoragePayloadMarkerOffset = 1u;
            table.dataStoragePayloadMarkerLength = 1u;
            table.dataStoragePayloadMarkerSection = "AcDb:AcDsPrototype_1b";
        });
}

void testTableContentPreflightProfiles(TableWriterPreflight& preflight) {
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects an uncounted row atomically",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.push_back(
                table.m_content.m_rows.front());
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a row without exactly one cell atomically",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.rowcount = 2;
            table.m_content.m_rows.push_back(DRW_TableRow{});
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects merged ranges without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_mergedRanges.push_back(DRW_TableMergedRange{});
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects field dependencies without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_fieldHandles.push_back(0xA900u);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects nondefault column style without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_columns.front().m_styleId = 1;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects nondefault row style without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_styleId = 1;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects row text-style names without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableRowTextStyleNames[1] = "Arial";
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects selected truecolor row overrides",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableOverrideFlags = 0x00000020u;
            table.m_tableRowTextColors[0].method = 0xC2u;
            table.m_tableRowTextColors[0].hasRgbColor = true;
            table.m_tableRowTextColors[0].rgb24 = 0x123456;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects selected row colors with unknown CMC flags",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableOverrideFlags = 0x00000020u;
            table.m_tableRowTextColors[0].method = 0xC3u;
            table.m_tableRowTextColors[0].index = 7u;
            table.m_tableRowTextColors[0].flags = 0x04u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects selected truecolor row fill overrides",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableOverrideFlags = 0x00000800u;
            table.m_tableRowFillColors[0].method = 0xC2u;
            table.m_tableRowFillColors[0].hasRgbColor = true;
            table.m_tableRowFillColors[0].rgb24 = 0x123456;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects nondefault row colors without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableRowTextColors[1].method = 0xC3u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects row fill overrides without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableRowFillNone[1] = true;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects table border overrides without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableBorderLineweights[0] = 25;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects truecolor border CMC without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_borderColorOverrideFlags = 1u;
            table.m_tableBorderColors[0].method = 0xC2u;
            table.m_tableBorderColors[0].hasRgbColor = true;
            table.m_tableBorderColors[0].rgb24 = 0x123456;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects non-enum border lineweight without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_borderLineweightOverrideFlags = 1u;
            table.m_tableBorderLineweights[0] = 6;
            table.m_hasTableBorderLineweightOverrides[0] = true;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects border lineweight mask without selected-value presence",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_borderLineweightOverrideFlags = 1u;
            table.m_tableBorderLineweights[0] = 5;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects border visibility outside the Boolean domain",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_borderVisibilityOverrideFlags = 1u;
            table.m_tableBorderVisibilities[0] = 2;
            table.m_hasTableBorderVisibilityOverrides[0] = true;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects table layout overrides without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_titleSuppressed = true;
            table.m_flowDirection = 1;
            table.m_horizontalCellMargin = 0.25;
            table.m_tableRowHeightOverrides[0] = 2.0;
            table.m_tableRowAlignmentOverrides[1] = 2;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects table row style handles without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableRowTextStyleHandles[1] = 0xA900u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a selected row text-style flag without its hard pointer",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableOverrideFlags = 0x00040000u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a null selected row text-style handle",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableOverrideFlags = 0x00040000u;
            table.m_tableRowTextStyleHandles[1] = DRW::NoHandle;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects table fill colors without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableRowFillColors[1].method = 0xC3u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects table border colors and visibility overrides without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_tableBorderColors[0].method = 0xC3u;
            table.m_tableBorderVisibilities[0] = 1;
            table.m_hasTableBorderVisibilityOverrides[0] = true;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects lineweight override markers without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_hasTableBorderLineweightOverrides[0] = true;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects table-content metadata without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_name = "named content";
            table.m_content.m_description = "description";
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained subrecords and mismatched style identity without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_subrecordRanges.push_back(
                DRW_DwgSubrecordRange{});
            table.m_content.m_tableStyleHandle = 0xA901u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects column and row override styles without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_columns.front().m_overrideStyleType = 1;
            table.m_content.m_rows.front().m_overrideStyleType = 1;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unsupported content override kind without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_overrideStyleType = 3;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects block-valued cells without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_type = 2;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects linked cells without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_hasLinkedData = true;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects linked-data metadata and cell attributes without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            DRW_TableCell& cell =
                table.m_content.m_rows.front().m_cells.front();
            cell.m_dataLinkHandle = 0xA900u;
            cell.m_linkedDataRowCount = 1;
            cell.m_linkedDataColumnCount = 1;
            cell.m_linkedDataUnknown = 1;
            cell.m_attributes.push_back(DRW_TableCellAttribute{});
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects nondefault cell flags and block state without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            DRW_TableCell& cell =
                table.m_content.m_rows.front().m_cells.front();
            cell.m_flags = 1;
            cell.m_blockHandle = 0xA900u;
            cell.m_blockScale = 2.0;
            cell.m_virtualEdgeFlags = 1u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects nondefault cell borders without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front()
                .m_borders[0].m_lineWeight = 25;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects cached geometry without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front().m_geometryFlags = 1u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained cell geometry coordinates without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front()
                .m_geometryCenter = DRW_Coord{1.0, 2.0, 0.0};
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects cell style and tooltip metadata without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            DRW_TableCell& cell =
                table.m_content.m_rows.front().m_cells.front();
            cell.m_textStyleName = "Arial";
            cell.m_toolTip = "tooltip";
            cell.m_textStyleHandle = 0xA900u;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects cell display and format state without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            DRW_TableCell& cell =
                table.m_content.m_rows.front().m_cells.front();
            cell.m_textColorMethod = 0xC3u;
            cell.m_backgroundEnabled = true;
            cell.m_textHeight = 2.5;
            cell.m_contents.front().m_value.m_formatFlags = 1;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects non-text value payloads without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front()
                .m_contents.front().m_value.m_dataType = 1;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects invalid cell content kinds without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front()
                .m_contents.front().m_type = 2;
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects retained typed value variants without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_rows.front().m_cells.front()
                .m_contents.front().m_value.m_value = DRW_Variant(90, 7);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects a cached string with an embedded-NUL suffix without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            const std::string value("retry AC1018 text\0hidden", 24u);
            table.m_content.m_rows.front().m_cells.front()
                .m_contents.front().m_value.m_value.addString(1, value);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects non-finite insertion and rotation values without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.basePoint.x = std::numeric_limits<double>::quiet_NaN();
            table.angle = std::numeric_limits<double>::infinity();
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects multiple cell contents without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            DRW_TableCellContent extra;
            extra.m_type = 1;
            extra.m_text = "second";
            table.m_content.m_rows.front().m_cells.front()
                .m_contents.push_back(extra);
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects non-finite dimensions without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) {
            table.m_content.m_columns.front().m_width =
                std::numeric_limits<double>::infinity();
        });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unencoded inherited thickness without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.thickness = 1.0; });
    preflight.expectAtomicPreflightRefusal(
        "AC1018 TABLE encoder rejects unencoded inherited X-axis angle without writing",
        DRW::AC1018,
        [](TableDwgCodecProbe& table) { table.xAxisAngle = 0.25; });

}

bool testR2007TableCellTypeReaderCommonAppDataVectors(
        TestContext& t, TableDwgCodecProbe& table,
        TableWriterPreflight& preflight) {
    testTableCommonEntityPreflightProfiles(t, preflight);
    testTableContentPreflightProfiles(preflight);

    TableDwgCodecProbe invalidTableClassNumber = makeEncodableAc1018Table();
    dwgBufferW invalidClassBody;
    dwgBufferW invalidClassHandles;
    invalidClassBody.putBit(true);
    invalidClassHandles.putBit(false);
    const bool invalidClassNumberAccepted =
        invalidTableClassNumber.encodeAsTableClass(
            DRW::AC1018, invalidClassBody, invalidClassHandles, 499u);
    t.expect(!invalidClassNumberAccepted
                 && invalidClassBody.bitCount() == 1u
                 && invalidClassHandles.bitCount() == 1u,
             "AC1018 TABLE encoder rejects a noncustom class number without writing");

    TableDwgCodecProbe retryAc1018Table = makeEncodableAc1018Table();
    retryAc1018Table.m_tableOverrideFlags = 0x00000020u;
    dwgBufferW retryRejectedBody;
    dwgBufferW retryRejectedHandles;
    const bool retryInitiallyRefused = !retryAc1018Table.encodeAsTableClass(
        DRW::AC1018, retryRejectedBody, retryRejectedHandles);
    retryAc1018Table.m_tableOverrideFlags = 0u;
    dwgBufferW retryBody;
    dwgBufferW retryHandles;
    const bool retryAfterCorrection = retryAc1018Table.encodeAsTableClass(
        DRW::AC1018, retryBody, retryHandles);
    t.expect(retryInitiallyRefused && retryAfterCorrection,
             "same AC1018 TABLE encoder accepts a corrected model after preflight refusal");

    TableDwgCodecProbe embeddedNulRetry = makeEncodableAc1018Table();
    embeddedNulRetry.m_content.m_rows.front().m_cells.front()
        .m_contents.front().m_value.m_value.addString(
            1, std::string("retry AC1018 text\0hidden", 24u));
    dwgBufferW embeddedNulBody;
    dwgBufferW embeddedNulHandles;
    embeddedNulBody.putRawChar8(0xA5u);
    embeddedNulHandles.putRawChar8(0x5Au);
    const bool embeddedNulInitiallyRefused =
        !embeddedNulRetry.encodeAsTableClass(
            DRW::AC1018, embeddedNulBody, embeddedNulHandles)
        && embeddedNulBody.bitCount() == 8u
        && embeddedNulBody.data().front() == 0xA5u
        && embeddedNulHandles.bitCount() == 8u
        && embeddedNulHandles.data().front() == 0x5Au;
    embeddedNulRetry.m_content.m_rows.front().m_cells.front()
        .m_contents.front().m_value.m_value.addString(1, "retry AC1018 text");
    const bool embeddedNulCorrectedRetry = embeddedNulRetry.encodeAsTableClass(
        DRW::AC1018, embeddedNulBody, embeddedNulHandles);
    t.expect(embeddedNulInitiallyRefused && embeddedNulCorrectedRetry,
             "AC1018 TABLE encoder preserves destinations and accepts an exact cached string after embedded-NUL refusal");

    TableDwgCodecProbe stringStreamRefusal = makeEncodableAc1018Table();
    dwgBufferW stringStreamBody;
    dwgBufferW stringStreamHandles;
    dwgBufferW unexpectedStrings;
    stringStreamBody.putRawChar8(0xA5u);
    stringStreamHandles.putRawChar8(0x5Au);
    const bool stringStreamAccepted = stringStreamRefusal.encodeDwg(
        DRW::AC1018, &stringStreamBody, 0u, &unexpectedStrings,
        &stringStreamHandles);
    t.expect(!stringStreamAccepted
                 && stringStreamBody.bitCount() == 8u
                 && stringStreamBody.data().front() == 0xA5u
                 && stringStreamHandles.bitCount() == 8u
                 && stringStreamHandles.data().front() == 0x5Au,
             "AC1018 TABLE codec refuses detached string stream without mutating output buffers");

    TableDwgCodecProbe nullBodyRefusal = makeEncodableAc1018Table();
    dwgBufferW nullBodyHandles;
    t.expect(!nullBodyRefusal.encodeDwg(DRW::AC1018, nullptr, 0u, nullptr,
                                        &nullBodyHandles)
                 && nullBodyHandles.bitCount() == 0u,
             "AC1018 TABLE codec refuses a null body buffer without touching handles");

    TableDwgCodecProbe invalidTableBlockName = makeEncodableAc1018Table();
    invalidTableBlockName.name = "LOCAL_TABLE_DISPLAY";
    dwgBufferW invalidTableBlockNameBody;
    dwgBufferW invalidTableBlockNameHandles;
    invalidTableBlockNameBody.putRawChar8(0xA5u);
    invalidTableBlockNameHandles.putRawChar8(0x5Au);
    const bool invalidTableBlockNameRefused =
        !invalidTableBlockName.encodeAsTableClass(
            DRW::AC1018, invalidTableBlockNameBody,
            invalidTableBlockNameHandles)
        && invalidTableBlockNameBody.bitCount() == 8u
        && invalidTableBlockNameBody.data().front() == 0xA5u
        && invalidTableBlockNameHandles.bitCount() == 8u
        && invalidTableBlockNameHandles.data().front() == 0x5Au;
    invalidTableBlockName.name = "*T_RETRY";
    const bool validTableBlockNameRetry =
        invalidTableBlockName.encodeAsTableClass(
            DRW::AC1018, invalidTableBlockNameBody,
            invalidTableBlockNameHandles);
    t.expect(invalidTableBlockNameRefused && validTableBlockNameRetry,
             "AC1018 TABLE refuses an unrepresentable display name atomically and accepts a corrected anonymous block name on retry");

    TableDwgCodecProbe extensionDictionaryRetry =
        makeEncodableAc1018Table();
    extensionDictionaryRetry.xDictHandle = 0xA90Fu;
    dwgBufferW extensionDictionaryBody;
    dwgBufferW extensionDictionaryHandles;
    extensionDictionaryBody.putRawChar8(0xA5u);
    extensionDictionaryHandles.putRawChar8(0x5Au);
    const bool extensionDictionaryRefused =
        !extensionDictionaryRetry.encodeAsTableClass(
            DRW::AC1018, extensionDictionaryBody,
            extensionDictionaryHandles)
        && extensionDictionaryBody.bitCount() == 8u
        && extensionDictionaryBody.data().front() == 0xA5u
        && extensionDictionaryHandles.bitCount() == 8u
        && extensionDictionaryHandles.data().front() == 0x5Au;
    extensionDictionaryRetry.xDictHandle = 0u;
    const bool extensionDictionaryCorrectedRetry =
        extensionDictionaryRetry.encodeAsTableClass(
            DRW::AC1018, extensionDictionaryBody,
            extensionDictionaryHandles);
    t.expect(extensionDictionaryRefused && extensionDictionaryCorrectedRetry,
             "AC1018 TABLE refuses an unclosed extension-dictionary handle atomically and accepts corrected same-object retry");

    TableDwgCodecProbe directPlotStyle = makeEncodableAc1018Table();
    directPlotStyle.plotStyle = 0xA910;
    dwgBufferW directPlotStyleBody;
    dwgBufferW directPlotStyleHandles;
    const bool directPlotStyleEncoded = directPlotStyle.encodeAsTableClass(
        DRW::AC1018, directPlotStyleBody, directPlotStyleHandles);
    t.expect(directPlotStyleEncoded && directPlotStyleBody.bitCount() > 0u
                 && directPlotStyleHandles.bitCount() > 0u,
             "AC1018 TABLE direct codec serializes the selected plot-style handle for an outer graph gate to resolve");

    TableDwgCodecProbe appendAc1018Table = makeEncodableAc1018Table();
    dwgBufferW appendTableBody;
    dwgBufferW appendTableHandles;
    appendTableBody.putRawChar8(0xA5u);
    appendTableHandles.putRawChar8(0x5Au);
    const bool appendedTable = appendAc1018Table.encodeAsTableClass(
        DRW::AC1018, appendTableBody, appendTableHandles);
    t.expect(appendedTable && appendTableBody.data().front() == 0xA5u
                 && appendTableHandles.data().front() == 0x5Au
                 && appendTableBody.bitCount() > 8u
                 && appendTableHandles.bitCount() > 8u,
             "AC1018 TABLE encoder publishes staged output while preserving prior buffer prefixes");

    const auto encodeAc1018TableFrame = [&](bool cutBodyBoundary,
                                             bool omitHandleStream) {
        TableDwgCodecProbe table = makeEncodableAc1018Table();
        dwgBufferW body;
        dwgBufferW handles;
        dwgBufferW typePrefix;
        typePrefix.putObjType(DRW::AC1018, 562u);
        const std::uint64_t objectSizeBit = typePrefix.bitCount();
        if (!table.encodeAsTableClass(DRW::AC1018, body, handles))
            return std::vector<std::uint8_t>{};
        const std::uint32_t fullBodyBitCount =
            static_cast<std::uint32_t>(body.bitCount());
        const std::uint32_t declaredBodyBitCount = cutBodyBoundary
            ? fullBodyBitCount - 1u : fullBodyBitCount;
        body.patchRawLong32AtBit(objectSizeBit, declaredBodyBitCount);
        if (!omitHandleStream)
            appendBits(body, handles);
        return body.data();
    };
    std::vector<std::uint8_t> truncatedTableBody =
        encodeAc1018TableFrame(true, false);
    dwgBuffer truncatedTableBodyInput(truncatedTableBody.data(),
                                      truncatedTableBody.size());
    TableDwgCodecProbe truncatedTableBodyReadback;
    const bool truncatedTableBodyAccepted =
        truncatedTableBodyReadback.parseDwg(DRW::AC1018,
                                             &truncatedTableBodyInput);
    t.expect(!truncatedTableBodyAccepted && !truncatedTableBodyInput.isGood(),
             "AC1018 TABLE parser refuses a declared body shortened by one bit");

    std::vector<std::uint8_t> missingTableHandles =
        encodeAc1018TableFrame(false, true);
    dwgBuffer missingTableHandlesInput(missingTableHandles.data(),
                                       missingTableHandles.size());
    TableDwgCodecProbe missingTableHandlesReadback;
    const bool missingTableHandlesAccepted =
        missingTableHandlesReadback.parseDwg(DRW::AC1018,
                                              &missingTableHandlesInput);
    t.expect(!missingTableHandlesAccepted
                 && !missingTableHandlesInput.isGood(),
             "AC1018 TABLE parser refuses a truncated trailing handle stream");

    R2007TableFrame ac1018InvalidVisibilityFrame;
    const bool ac1018InvalidVisibilityBuilt = makeR2007TableFrame(
        1, ac1018InvalidVisibilityFrame, TablePlacement{}, 0x00004460u,
        0u, DRW::AC1018, 0x01u, 0u, 2u);
    t.expect(ac1018InvalidVisibilityBuilt,
             "AC1018 TABLE top-border invalid-visibility vector builds from scratch");
    if (!ac1018InvalidVisibilityBuilt)
        return false;
    dwgBuffer ac1018InvalidVisibilityInput(
        ac1018InvalidVisibilityFrame.bytes.data(),
        ac1018InvalidVisibilityFrame.bytes.size());
    const bool ac1018InvalidVisibilityRead = table.parseDwg(
        DRW::AC1018, &ac1018InvalidVisibilityInput);
    const DRW_TableCell* ac1018InvalidVisibilityCell =
        table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    t.expect(ac1018InvalidVisibilityRead
                 && ac1018InvalidVisibilityInput.isGood()
                 && table.m_hasSemanticContent
                 && !table.m_semanticContentComplete
                 && ac1018InvalidVisibilityCell != nullptr
                 && ac1018InvalidVisibilityCell->m_overrideFlags == 0x4460u
                 && ac1018InvalidVisibilityCell->m_textHeight == 4.0
                 && ac1018InvalidVisibilityCell->m_borders[0].m_colorRgb == 63
                 && ac1018InvalidVisibilityCell->m_borders[0].m_lineWeight == 40
                 && !ac1018InvalidVisibilityCell->m_borders[0].m_hasDxfVisibility
                 && cursorBit(ac1018InvalidVisibilityInput)
                     == ac1018InvalidVisibilityFrame.tableDataEndBit,
             "AC1018 TABLE retains bounded 0x4460 fields but withholds invalid visibility semantics");

    R2007TableFrame ac1018TopBorderFrame;
    const bool ac1018TopBorderBuilt = makeR2007TableFrame(
        1, ac1018TopBorderFrame, TablePlacement{}, 0x00004460u,
        0u, DRW::AC1018, 0x01u, 0u, 0u);
    t.expect(ac1018TopBorderBuilt,
             "AC1018 TABLE selected top-border vector builds from scratch");
    if (!ac1018TopBorderBuilt)
        return false;
    dwgBuffer ac1018TopBorderInput(ac1018TopBorderFrame.bytes.data(),
                                   ac1018TopBorderFrame.bytes.size());
    const bool ac1018TopBorderRead = table.parseDwg(
        DRW::AC1018, &ac1018TopBorderInput);
    const DRW_TableCell* ac1018TopBorderCell =
        table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    t.expect(ac1018TopBorderRead && ac1018TopBorderInput.isGood()
                 && table.m_semanticContentComplete
                 && ac1018TopBorderCell != nullptr
                 && ac1018TopBorderCell->m_type == 1
                 && ac1018TopBorderCell->m_valueHandle == 0u
                 && ac1018TopBorderCell->m_edgeFlags == 0x01
                 && ac1018TopBorderCell->m_overrideFlags == 0x4460u
                 && ac1018TopBorderCell->m_contents.size() == 1u
                 && ac1018TopBorderCell->m_contents.front().m_text
                     == "generated AC1018 cell"
                 && ac1018TopBorderCell->m_textHeight == 4.0
                 && ac1018TopBorderCell->m_borders[0].m_colorRgb == 63
                 && ac1018TopBorderCell->m_borders[0].m_lineWeight == 40
                 && !ac1018TopBorderCell->m_borders[0].m_visible
                 && ac1018TopBorderCell->m_borders[0].m_hasDxfVisibility
                 && table.m_tableStyleHandle == 0xA700u
                 && cursorBit(ac1018TopBorderInput)
                     == ac1018TopBorderFrame.tableDataEndBit,
             "AC1018 TABLE maps the ODA 0x4460 top-border fields and preserves explicit invisible state after incomplete parse");
    if (ac1018TopBorderRead) {
        const std::int32_t sentinel = ac1018TopBorderInput.getBitLong();
        t.expect(ac1018TopBorderInput.isGood()
                     && sentinel == kTablePlacementTailSentinel,
                 "AC1018 TABLE top-border reader leaves the next body field aligned");
    }

    return true;
}
}
