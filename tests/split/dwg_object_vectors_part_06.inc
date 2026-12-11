namespace {
void testAc1018NonemptyTableOverride(
        TestContext& t, const TableDwgCodecProbe& encodedAc1018Table) {
    TableDwgCodecProbe nonemptyOverrideSource = encodedAc1018Table;
    DRW_TableCell& nonemptyOverrideCell =
        nonemptyOverrideSource.m_content.m_rows.front().m_cells.front();
    nonemptyOverrideCell.m_overrideFlags = 0x0000000Fu;
    nonemptyOverrideCell.m_textAlignment = 5;
    nonemptyOverrideCell.m_backgroundEnabled = false;
    nonemptyOverrideCell.m_fillColorRgb = 12;
    nonemptyOverrideCell.m_textColorRgb = 3;
    dwgBufferW nonemptyOverrideBody;
    dwgBufferW nonemptyOverrideHandles;
    dwgBufferW nonemptyOverrideTypePrefix;
    nonemptyOverrideTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t nonemptyOverrideObjectSizeBit =
        nonemptyOverrideTypePrefix.bitCount();
    const bool nonemptyOverrideBuilt =
        nonemptyOverrideSource.encodeAsTableClass(
            DRW::AC1018, nonemptyOverrideBody,
            nonemptyOverrideHandles);
    t.expect(nonemptyOverrideBuilt,
             "AC1018 TABLE emits a populated cell's selected override fields");
    if (nonemptyOverrideBuilt) {
        const auto sourceBodyBytes = nonemptyOverrideBody.data();
        const auto sourceHandleBytes = nonemptyOverrideHandles.data();
        const std::uint64_t sourceBodyBits = nonemptyOverrideBody.bitCount();
        constexpr std::int32_t nonemptyOverrideSentinel = 0x71C0A20;
        nonemptyOverrideBody.putBitLong(nonemptyOverrideSentinel);
        nonemptyOverrideBody.patchRawLong32AtBit(
            nonemptyOverrideObjectSizeBit, nonemptyOverrideBody.bitCount());
        appendBits(nonemptyOverrideBody, nonemptyOverrideHandles);
        dwgBuffer nonemptyOverrideInput(
            nonemptyOverrideBody.data().data(),
            nonemptyOverrideBody.data().size());
        TableDwgCodecProbe nonemptyOverrideReadback;
        const bool nonemptyOverrideRead = nonemptyOverrideReadback.parseDwg(
            DRW::AC1018, &nonemptyOverrideInput);
        const auto& parsedOverrideRanges =
            nonemptyOverrideReadback.m_content.m_subrecordRanges;
        const DRW_TableCell* parsedOverrideCell =
            nonemptyOverrideReadback.m_content.m_rows.size() == 1u
                && nonemptyOverrideReadback.m_content.m_rows.front()
                       .m_cells.size() == 1u
            ? &nonemptyOverrideReadback.m_content.m_rows.front().m_cells.front()
            : nullptr;
        const bool parsedOverrideMatches = nonemptyOverrideRead
            && nonemptyOverrideInput.isGood()
            && nonemptyOverrideReadback.m_semanticContentComplete
            && parsedOverrideCell != nullptr
            && parsedOverrideCell->m_overrideFlags == 0x0Fu
            && parsedOverrideCell->m_textAlignment == 5
            && !parsedOverrideCell->m_backgroundEnabled
            && parsedOverrideCell->m_fillColorRgb == 12
            && parsedOverrideCell->m_textColorRgb == 3
            && parsedOverrideRanges.size() == 2u
            && parsedOverrideRanges.front().m_name
                == "r2007-table-cell-overrides"
            && parsedOverrideRanges.front().m_count == 0x0Fu
            && parsedOverrideRanges.front().m_parseComplete
            && cursorBit(nonemptyOverrideInput) == sourceBodyBits;
        t.expect(parsedOverrideMatches,
                 "AC1018 nonempty cell override span parses with exact selected values and source boundary");
        if (parsedOverrideMatches) {
            t.expect(nonemptyOverrideInput.getBitLong()
                         == nonemptyOverrideSentinel
                         && nonemptyOverrideInput.isGood(),
                     "AC1018 nonempty cell override parse preserves the following-body sentinel");

            TableDwgCodecProbe parsedOverrideModel = nonemptyOverrideSource;
            parsedOverrideModel.m_content.m_subrecordRanges =
                parsedOverrideRanges;
            dwgBufferW reencodedOverrideBody;
            dwgBufferW reencodedOverrideHandles;
            const bool parsedOverrideReencoded =
                parsedOverrideModel.encodeAsTableClass(
                    DRW::AC1018, reencodedOverrideBody,
                    reencodedOverrideHandles);
            t.expect(parsedOverrideReencoded,
                     "AC1018 parsed nonempty cell override range admits typed canonical re-encoding");
            t.expect(parsedOverrideReencoded
                         && reencodedOverrideBody.data() == sourceBodyBytes
                         && reencodedOverrideHandles.data()
                             == sourceHandleBytes,
                     "AC1018 parsed nonempty override re-encoding reproduces the typed source body and handles");

            parsedOverrideModel.m_content.m_subrecordRanges.front()
                .m_bitSize -= 1u;
            dwgBufferW malformedOverrideBody;
            dwgBufferW malformedOverrideHandles;
            malformedOverrideBody.putRawChar8(0xA8u);
            malformedOverrideHandles.putRawChar8(0x8Au);
            const auto malformedOverrideBodyBefore =
                malformedOverrideBody.data();
            const auto malformedOverrideHandlesBefore =
                malformedOverrideHandles.data();
            const bool malformedOverrideRefused =
                !parsedOverrideModel.encodeAsTableClass(
                    DRW::AC1018, malformedOverrideBody,
                    malformedOverrideHandles);
            const bool malformedOverridePreserved =
                malformedOverrideBody.data() == malformedOverrideBodyBefore
                && malformedOverrideHandles.data()
                    == malformedOverrideHandlesBefore;
            parsedOverrideModel.m_content.m_subrecordRanges.front()
                .m_bitSize += 1u;
            const bool correctedOverrideRetry =
                parsedOverrideModel.encodeAsTableClass(
                    DRW::AC1018, malformedOverrideBody,
                    malformedOverrideHandles);
            t.expect(malformedOverrideRefused
                         && malformedOverridePreserved
                         && correctedOverrideRetry,
                     "AC1018 nonempty override span mismatch rolls back and corrected same-object retry succeeds");
        }
    }

}

void testAc1018VirtualTableEdge(
        TestContext& t, const TableDwgCodecProbe& encodedAc1018Table) {
    TableDwgCodecProbe virtualEdgeTable = encodedAc1018Table;
    virtualEdgeTable.colcount = 2;
    virtualEdgeTable.rowcount = 1;
    DRW_TableColumn virtualEdgeColumn;
    virtualEdgeColumn.m_width = 8.0;
    virtualEdgeTable.m_content.m_columns.push_back(virtualEdgeColumn);
    DRW_TableCell& virtualCell =
        virtualEdgeTable.m_content.m_rows.front().m_cells.front();
    virtualCell.m_edgeFlags = 2;
    virtualCell.m_virtualEdgeFlags = 2u;
    DRW_TableCell adjacentCell;
    adjacentCell.m_type = 1;
    adjacentCell.m_mergedWidth = 1;
    adjacentCell.m_mergedHeight = 1;
    adjacentCell.m_edgeFlags = 8;
    adjacentCell.m_overrideFlags = 0x00000200u;
    adjacentCell.m_borders[3].m_colorRgb = 7;
    DRW_TableCellContent adjacentContent;
    adjacentContent.m_type = 1;
    adjacentContent.m_text = "adjacent edge owner";
    adjacentCell.m_contents.push_back(adjacentContent);
    virtualEdgeTable.m_content.m_rows.front().m_cells.push_back(adjacentCell);
    dwgBufferW virtualEdgeBody;
    dwgBufferW virtualEdgeHandles;
    dwgBufferW virtualEdgeTypePrefix;
    virtualEdgeTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t virtualEdgeObjectSizeBit =
        virtualEdgeTypePrefix.bitCount();
    const bool virtualEdgeBuilt = virtualEdgeTable.encodeAsTableClass(
        DRW::AC1018, virtualEdgeBody, virtualEdgeHandles);
    t.expect(virtualEdgeBuilt,
             "AC1018 TABLE admits a reciprocal virtual edge with one adjacent border owner");
    if (virtualEdgeBuilt) {
        const std::uint64_t virtualEdgeBodyEndBit =
            virtualEdgeBody.bitCount();
        constexpr std::int32_t virtualEdgeSentinel = 0x71C0A21;
        virtualEdgeBody.putBitLong(virtualEdgeSentinel);
        virtualEdgeBody.patchRawLong32AtBit(
            virtualEdgeObjectSizeBit, virtualEdgeBody.bitCount());
        appendBits(virtualEdgeBody, virtualEdgeHandles);
        dwgBuffer virtualEdgeInput(virtualEdgeBody.data().data(),
                                   virtualEdgeBody.data().size());
        TableDwgCodecProbe virtualEdgeReadback;
        const bool virtualEdgeRead = virtualEdgeReadback.parseDwg(
            DRW::AC1018, &virtualEdgeInput);
        const auto& virtualRows = virtualEdgeReadback.m_content.m_rows;
        const bool virtualEdgeFieldsMatch = virtualEdgeRead
            && virtualEdgeInput.isGood()
            && virtualEdgeReadback.m_semanticContentComplete
            && virtualRows.size() == 1u
            && virtualRows.front().m_cells.size() == 2u
            && virtualRows.front().m_cells[0].m_edgeFlags == 2
            && virtualRows.front().m_cells[0].m_virtualEdgeFlags == 2u
            && virtualRows.front().m_cells[1].m_edgeFlags == 8
            && virtualRows.front().m_cells[1].m_virtualEdgeFlags == 0u
            && virtualRows.front().m_cells[1].m_overrideFlags == 0x200u
            && virtualRows.front().m_cells[1].m_borders[3].m_colorRgb == 7
            && cursorBit(virtualEdgeInput) == virtualEdgeBodyEndBit;
        t.expect(virtualEdgeFieldsMatch,
                 "AC1018 virtual edge and adjacent border owner parse as one shared override");
        if (virtualEdgeFieldsMatch) {
            t.expect(virtualEdgeInput.getBitLong() == virtualEdgeSentinel
                         && virtualEdgeInput.isGood(),
                     "AC1018 virtual edge encoding preserves the following-body sentinel");

            const auto& virtualRanges =
                virtualEdgeReadback.m_content.m_subrecordRanges;
            std::vector<std::uint8_t> oneSidedVirtualBytes =
                virtualEdgeBody.data();
            const std::uint64_t oneSidedBit =
                virtualRanges.front().m_startBit + 9u;
            oneSidedVirtualBytes[static_cast<std::size_t>(oneSidedBit / 8u)]
                |= static_cast<std::uint8_t>(
                    1u << (7u - static_cast<unsigned>(oneSidedBit % 8u)));
            dwgBuffer oneSidedVirtualInput(
                oneSidedVirtualBytes.data(), oneSidedVirtualBytes.size());
            TableDwgCodecProbe oneSidedVirtualReadback;
            const bool oneSidedVirtualRead =
                oneSidedVirtualReadback.parseDwg(
                    DRW::AC1018, &oneSidedVirtualInput);
            t.expect(oneSidedVirtualRead && oneSidedVirtualInput.isGood()
                         && !oneSidedVirtualReadback
                                .m_semanticContentComplete,
                     "AC1018 source with an out-of-bounds virtual edge remains readable but semantically incomplete");

            TableDwgCodecProbe invalidVirtualEdge = virtualEdgeTable;
            DRW_TableCell& invalidVirtualCell =
                invalidVirtualEdge.m_content.m_rows.front().m_cells.front();
            invalidVirtualCell.m_overrideFlags = 0x00000080u;
            invalidVirtualCell.m_borders[1].m_colorRgb = 4;
            dwgBufferW invalidVirtualBody;
            dwgBufferW invalidVirtualHandles;
            invalidVirtualBody.putRawChar8(0xA9u);
            invalidVirtualHandles.putRawChar8(0x9Au);
            const auto invalidVirtualBodyBefore = invalidVirtualBody.data();
            const auto invalidVirtualHandlesBefore =
                invalidVirtualHandles.data();
            const bool conflictingVirtualRefused =
                !invalidVirtualEdge.encodeAsTableClass(
                    DRW::AC1018, invalidVirtualBody, invalidVirtualHandles);
            const bool conflictingVirtualPreserved =
                invalidVirtualBody.data() == invalidVirtualBodyBefore
                && invalidVirtualHandles.data()
                    == invalidVirtualHandlesBefore;
            invalidVirtualCell.m_overrideFlags = 0u;
            invalidVirtualCell.m_borders[1].m_colorRgb = -1;
            const bool correctedVirtualRetry =
                invalidVirtualEdge.encodeAsTableClass(
                    DRW::AC1018, invalidVirtualBody, invalidVirtualHandles);
            t.expect(conflictingVirtualRefused
                         && conflictingVirtualPreserved
                         && correctedVirtualRetry,
                     "AC1018 duplicate virtual-edge property refuses atomically and corrected retry succeeds");
        }
    }

}

void testAc1018ExplicitTableMerge(
        TestContext& t, const TableDwgCodecProbe& mergedAc1018Table,
        std::uint64_t mergedTableObjectSizeBit) {
    TableDwgCodecProbe explicitMergedAc1018Table = mergedAc1018Table;
    explicitMergedAc1018Table.m_content.m_rows[0].m_cells[0].m_isMerged = true;
    explicitMergedAc1018Table.m_content.m_rows[0].m_cells[1].m_isMerged = false;
    explicitMergedAc1018Table.m_content.m_rows[1].m_cells[0].m_isMerged = false;
    explicitMergedAc1018Table.m_content.m_rows[1].m_cells[1].m_isMerged = false;
    dwgBufferW explicitMergedTableBody;
    dwgBufferW explicitMergedTableHandles;
    const bool explicitMergedTableBuilt =
        explicitMergedAc1018Table.encodeAsTableClass(
            DRW::AC1018, explicitMergedTableBody, explicitMergedTableHandles);
    t.expect(explicitMergedTableBuilt,
             "AC1018 plain-text TABLE accepts a bounded explicit-anchor merge profile");
    if (explicitMergedTableBuilt) {
        const std::uint64_t contentEndBit = explicitMergedTableBody.bitCount();
        explicitMergedTableBody.patchRawLong32AtBit(
            mergedTableObjectSizeBit, contentEndBit);
        appendBits(explicitMergedTableBody, explicitMergedTableHandles);
        dwgBuffer explicitMergedInput(explicitMergedTableBody.data().data(),
                                      explicitMergedTableBody.data().size());
        TableDwgCodecProbe explicitMergedReadback;
        const bool explicitMergedRead = explicitMergedReadback.parseDwg(
            DRW::AC1018, &explicitMergedInput);
        const auto& rows = explicitMergedReadback.m_content.m_rows;
        t.expect(explicitMergedRead && explicitMergedInput.isGood()
                     && explicitMergedReadback.m_semanticContentComplete
                     && rows.size() == 2u && rows[0].m_cells.size() == 2u
                     && rows[1].m_cells.size() == 2u
                     && rows[0].m_cells[0].m_isMerged
                     && rows[0].m_cells[0].m_mergedWidth == 2
                     && rows[0].m_cells[0].m_mergedHeight == 2
                     && !rows[0].m_cells[1].m_isMerged
                     && !rows[1].m_cells[0].m_isMerged
                     && !rows[1].m_cells[1].m_isMerged
                     && cursorBit(explicitMergedInput) == contentEndBit,
                 "AC1018 explicit-anchor merge flags and spans survive exact body readback");
    }


}

void testAc1018TableMergeProfiles(TestContext& t) {
    TableDwgCodecProbe mergedAc1018Table;
    mergedAc1018Table.handle = 0xA500u;
    mergedAc1018Table.name = "*T1";
    mergedAc1018Table.setDwgLayerHandle(DRW::DwgLayer0Handle);
    mergedAc1018Table.blockRecH = handle(0xA600u);
    mergedAc1018Table.m_tableStyleHandle = 0xA700u;
    mergedAc1018Table.basePoint = DRW_Coord{4.0, 5.0, 0.0};
    mergedAc1018Table.extPoint = DRW_Coord{0.0, 0.0, 1.0};
    mergedAc1018Table.m_horizontalDirection = DRW_Coord{1.0, 0.0, 0.0};
    mergedAc1018Table.m_valueFlag = 0x16;
    mergedAc1018Table.colcount = 2;
    mergedAc1018Table.rowcount = 2;
    for (int columnIndex = 0; columnIndex < 2; ++columnIndex) {
        DRW_TableColumn column;
        column.m_width = 8.0;
        mergedAc1018Table.m_content.m_columns.push_back(column);
    }
    for (int rowIndex = 0; rowIndex < 2; ++rowIndex) {
        DRW_TableRow row;
        row.m_height = 3.0;
        for (int columnIndex = 0; columnIndex < 2; ++columnIndex) {
            DRW_TableCell cell;
            cell.m_type = 1;
            cell.m_mergedWidth = 1;
            cell.m_mergedHeight = 1;
            if (rowIndex == 0 && columnIndex == 0) {
                cell.m_mergedWidth = 2;
                cell.m_mergedHeight = 2;
            } else {
                cell.m_isMerged = true;
            }
            DRW_TableCellContent content;
            content.m_type = 1;
            content.m_text = rowIndex == 0 && columnIndex == 0
                ? "merged AC1018 anchor" : "";
            cell.m_contents.push_back(content);
            row.m_cells.push_back(cell);
        }
        mergedAc1018Table.m_content.m_rows.push_back(row);
    }
    dwgBufferW mergedTableBody;
    dwgBufferW mergedTableHandles;
    dwgBufferW mergedTableTypePrefix;
    mergedTableTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t mergedTableObjectSizeBit =
        mergedTableTypePrefix.bitCount();
    const bool mergedTableBuilt = mergedAc1018Table.encodeAsTableClass(
        DRW::AC1018, mergedTableBody, mergedTableHandles);
    t.expect(mergedTableBuilt,
             "AC1018 plain-text TABLE accepts the validated legacy merge-cell profile");
    if (mergedTableBuilt) {
        const std::uint64_t mergedTableContentEndBit =
            mergedTableBody.bitCount();
        constexpr std::int32_t mergedTableSentinel = 0x71C0A19;
        mergedTableBody.putBitLong(mergedTableSentinel);
        mergedTableBody.patchRawLong32AtBit(mergedTableObjectSizeBit,
                                            mergedTableBody.bitCount());
        appendBits(mergedTableBody, mergedTableHandles);
        dwgBuffer mergedTableInput(mergedTableBody.data().data(),
                                   mergedTableBody.data().size());
        TableDwgCodecProbe mergedTableReadback;
        const bool mergedTableRead = mergedTableReadback.parseDwg(
            DRW::AC1018, &mergedTableInput);
        const auto& parsedRows = mergedTableReadback.m_content.m_rows;
        const auto& parsedRanges =
            mergedTableReadback.m_content.m_subrecordRanges;
        const bool mergedFieldsMatch = mergedTableRead
            && mergedTableInput.isGood()
            && mergedTableReadback.m_semanticContentComplete
            && mergedTableReadback.m_valueFlag == 0x16
            && parsedRows.size() == 2u
            && parsedRows[0].m_cells.size() == 2u
            && parsedRows[1].m_cells.size() == 2u
            && !parsedRows[0].m_cells[0].m_isMerged
            && parsedRows[0].m_cells[0].m_mergedWidth == 2
            && parsedRows[0].m_cells[0].m_mergedHeight == 2
            && parsedRows[0].m_cells[0].m_contents.front().m_text
                == "merged AC1018 anchor"
            && parsedRows[0].m_cells[1].m_isMerged
            && parsedRows[1].m_cells[0].m_isMerged
            && parsedRows[1].m_cells[1].m_isMerged
            && parsedRanges.size() == 2u
            && parsedRanges.front().m_name
                == "r2007-table-cell-overrides"
            && parsedRanges.front().m_bitSize == 10u
            && parsedRanges.front().m_count == 0u
            && parsedRanges.front().m_parseComplete
            && parsedRanges.back().m_name == "r2007-table-overrides"
            && parsedRanges.back().m_bitSize == 4u
            && parsedRanges.back().m_count == 0u
            && parsedRanges.back().m_parseComplete
            && std::all_of(parsedRows.begin(), parsedRows.end(),
                [](const DRW_TableRow& row) {
                    return std::all_of(row.m_cells.begin(), row.m_cells.end(),
                        [](const DRW_TableCell& cell) {
                            return cell.m_mergedWidth == (cell.m_isMerged ? 1 : 2)
                                && cell.m_mergedHeight == (cell.m_isMerged ? 1 : 2);
                        });
                })
            && cursorBit(mergedTableInput) == mergedTableContentEndBit;
        t.expect(mergedFieldsMatch,
                 "AC1018 TABLE merge fields and populated-cell zero-flag override span survive exact body readback");
        if (mergedFieldsMatch) {
            t.expect(mergedTableInput.getBitLong() == mergedTableSentinel
                         && mergedTableInput.isGood(),
                     "AC1018 TABLE merged-cell encoding preserves the following-body sentinel");

            TableDwgCodecProbe retainedRangeModel = mergedAc1018Table;
            retainedRangeModel.m_content.m_subrecordRanges = parsedRanges;
            retainedRangeModel.blockRecH.code = DRW::DwgHardPointer;
            retainedRangeModel.blockRecH.size = 2u;
            retainedRangeModel.blockRecH.rawCode = DRW::DwgHardPointer;
            retainedRangeModel.blockRecH.ref64 =
                retainedRangeModel.blockRecH.ref;
            dwgBufferW retainedRangeBody;
            dwgBufferW retainedRangeHandles;
            dwgBufferW normalizedRangeBody;
            dwgBufferW normalizedRangeHandles;
            const bool retainedRangeEncode =
                retainedRangeModel.encodeAsTableClass(
                    DRW::AC1018, retainedRangeBody, retainedRangeHandles);
            const bool normalizedRangeEncode =
                mergedAc1018Table.encodeAsTableClass(
                    DRW::AC1018, normalizedRangeBody,
                    normalizedRangeHandles);
            t.expect(retainedRangeEncode,
                     "AC1018 TABLE writer admits only the parsed zero-mask cell and table override ranges");
            t.expect(retainedRangeEncode
                         && normalizedRangeEncode
                         && retainedRangeBody.data()
                             == normalizedRangeBody.data()
                         && retainedRangeHandles.data()
                             == normalizedRangeHandles.data(),
                     "AC1018 TABLE emits the same BLOCK HEADER hard-pointer bytes for normalized and parsed handle metadata");

            for (unsigned mutation = 0; mutation < 2u; ++mutation) {
                TableDwgCodecProbe staleRangeModel = retainedRangeModel;
                if (mutation == 0u) {
                    // A present mask with value zero is distinguishable from
                    // the source's absent bit in the retained range count.
                    staleRangeModel.m_content.m_subrecordRanges.back().m_count = 1u;
                } else {
                    staleRangeModel.m_tableOverrideFlags = 0x00100000u;
                    staleRangeModel.m_tableRowHeightOverrides[0] = 0.0;
                }
                dwgBufferW staleBody, staleHandles;
                staleBody.putBit(true);
                staleHandles.putBit(false);
                const auto beforeBody = staleBody.data();
                const auto beforeHandles = staleHandles.data();
                const auto beforeBodyBits = staleBody.bitCount();
                const auto beforeHandleBits = staleHandles.bitCount();
                const bool rejected = !staleRangeModel.encodeAsTableClass(
                    DRW::AC1018, staleBody, staleHandles);
                const bool unchanged = staleBody.data() == beforeBody
                    && staleHandles.data() == beforeHandles
                    && staleBody.bitCount() == beforeBodyBits
                    && staleHandles.bitCount() == beforeHandleBits;
                staleRangeModel = retainedRangeModel;
                const bool retried = staleRangeModel.encodeAsTableClass(
                    DRW::AC1018, staleBody, staleHandles);
                t.expect(rejected && unchanged && retried,
                         mutation == 0u
                             ? "AC1018 TABLE retained absent mask rejects changed presence and retries atomically"
                             : "AC1018 TABLE retained absent mask rejects selected zero height and retries atomically");
            }

            TableDwgCodecProbe generatedSelectedZero = mergedAc1018Table;
            generatedSelectedZero.m_tableOverrideFlags = 0x00100000u;
            generatedSelectedZero.m_tableRowHeightOverrides[0] = 0.0;
            dwgBufferW generatedZeroBody, generatedZeroHandles;
            t.expect(generatedSelectedZero.encodeAsTableClass(
                         DRW::AC1018, generatedZeroBody, generatedZeroHandles),
                     "AC1018 TABLE generated selected zero height remains encodable");

            TableDwgCodecProbe cachedProxyTable = mergedAc1018Table;
            cachedProxyTable.proxyGraphics = std::string("AC1018 cache\0bytes", 18u);
            cachedProxyTable.numProxyGraph = static_cast<int>(
                cachedProxyTable.proxyGraphics.size());
            DrwEntityEncodeTestAccess::markParsedProxyGraphics(
                cachedProxyTable, DRW::AC1018);
            dwgBufferW refusedProxyBody;
            dwgBufferW refusedProxyHandles;
            refusedProxyBody.putRawChar8(0xA1u);
            refusedProxyHandles.putRawChar8(0x18u);
            const auto refusedProxyBodyBefore = refusedProxyBody.data();
            const auto refusedProxyHandlesBefore =
                refusedProxyHandles.data();
            const bool unapprovedProxyRefused =
                !cachedProxyTable.encodeAsTableClass(
                    DRW::AC1018, refusedProxyBody, refusedProxyHandles);
            const bool unapprovedProxyPreserved =
                refusedProxyBody.data() == refusedProxyBodyBefore
                && refusedProxyHandles.data()
                    == refusedProxyHandlesBefore;
            const bool proxyAuthorizationAccepted =
                cachedProxyTable.authorizeParsedDwgProxyGraphicsReplay();
            dwgBufferW cachedProxyBody;
            dwgBufferW cachedProxyHandles;
            const bool cachedProxyEncoded = proxyAuthorizationAccepted
                && cachedProxyTable.encodeAsTableClass(
                    DRW::AC1018, cachedProxyBody, cachedProxyHandles);
            TableDwgCodecProbe clearedAuthorizedProxy = cachedProxyTable;
            clearedAuthorizedProxy.proxyGraphics.clear();
            clearedAuthorizedProxy.numProxyGraph = 0;
            dwgBufferW clearedProxyBody;
            dwgBufferW clearedProxyHandles;
            clearedProxyBody.putRawChar8(0xA2u);
            clearedProxyHandles.putRawChar8(0x19u);
            const auto clearedProxyBodyBefore = clearedProxyBody.data();
            const auto clearedProxyHandlesBefore = clearedProxyHandles.data();
            const bool staleProxyAuthorizationRefused =
                !clearedAuthorizedProxy.encodeAsTableClass(
                    DRW::AC1018, clearedProxyBody, clearedProxyHandles);
            const bool staleProxyAuthorizationPreserved =
                clearedProxyBody.data() == clearedProxyBodyBefore
                && clearedProxyHandles.data()
                    == clearedProxyHandlesBefore;
            t.expect(unapprovedProxyRefused && unapprovedProxyPreserved
                         && proxyAuthorizationAccepted && cachedProxyEncoded
                         && staleProxyAuthorizationRefused
                         && staleProxyAuthorizationPreserved,
                     "AC1018 TABLE refuses unauthorized or invalidated parsed proxy bytes atomically, then encodes only after same-version authorization");
            if (cachedProxyEncoded) {
                const std::uint64_t cachedProxyContentEndBit =
                    cachedProxyBody.bitCount();
                constexpr std::int32_t cachedProxySentinel = 0xA1018;
                cachedProxyBody.putBitLong(cachedProxySentinel);
                cachedProxyBody.patchRawLong32AtBit(
                    mergedTableObjectSizeBit, cachedProxyBody.bitCount());
                appendBits(cachedProxyBody, cachedProxyHandles);
                dwgBuffer cachedProxyInput(cachedProxyBody.data().data(),
                                           cachedProxyBody.data().size());
                TableDwgCodecProbe cachedProxyReadback;
                const bool cachedProxyRead = cachedProxyReadback.parseDwg(
                    DRW::AC1018, &cachedProxyInput);
                t.expect(cachedProxyRead && cachedProxyInput.isGood()
                             && cachedProxyReadback.proxyGraphics
                                 == cachedProxyTable.proxyGraphics
                             && cachedProxyReadback.numProxyGraph
                                 == cachedProxyTable.numProxyGraph
                             && cachedProxyReadback.blockRecH.ref
                                 == cachedProxyTable.blockRecH.ref
                             && cursorBit(cachedProxyInput)
                                 == cachedProxyContentEndBit
                             && cachedProxyInput.getBitLong()
                                 == cachedProxySentinel
                             && cachedProxyInput.isGood(),
                         "authorized AC1018 TABLE proxy bytes and handle roles survive exact readback with the following-body sentinel");
            }
            if (retainedRangeEncode) {
                const std::uint64_t retainedRangeEndBit =
                    retainedRangeBody.bitCount();
                retainedRangeBody.putBitLong(mergedTableSentinel);
                retainedRangeBody.patchRawLong32AtBit(
                    mergedTableObjectSizeBit, retainedRangeBody.bitCount());
                appendBits(retainedRangeBody, retainedRangeHandles);
                dwgBuffer retainedRangeInput(
                    retainedRangeBody.data().data(),
                    retainedRangeBody.data().size());
                TableDwgCodecProbe retainedRangeReadback;
                const bool retainedRangeRead =
                    retainedRangeReadback.parseDwg(
                        DRW::AC1018, &retainedRangeInput);
                t.expect(retainedRangeRead && retainedRangeInput.isGood()
                             && retainedRangeReadback.m_semanticContentComplete
                             && retainedRangeReadback.m_content.m_rows.size()
                                 == 2u
                             && retainedRangeReadback.m_content.m_rows[0]
                                    .m_cells[0].m_contents.front().m_text
                                 == "merged AC1018 anchor"
                             && cursorBit(retainedRangeInput)
                                 == retainedRangeEndBit
                             && retainedRangeInput.getBitLong()
                                 == mergedTableSentinel
                             && retainedRangeInput.isGood(),
                         "retained zero-mask TABLE subrecords re-encode with field readback and following-body sentinel");
            }

            TableDwgCodecProbe malformedRetainedRanges =
                retainedRangeModel;
            malformedRetainedRanges.m_content.m_subrecordRanges.front()
                .m_bitSize = 9u;
            malformedRetainedRanges.m_content.m_subrecordRanges.front()
                .m_rawHandleCode = 1u;
            dwgBufferW malformedRangeBody;
            dwgBufferW malformedRangeHandles;
            malformedRangeBody.putRawChar8(0xA6u);
            malformedRangeHandles.putRawChar8(0x6Au);
            const auto malformedRangeBodyBefore =
                malformedRangeBody.data();
            const auto malformedRangeHandlesBefore =
                malformedRangeHandles.data();
            const bool malformedRangeAndHandleRefused =
                !malformedRetainedRanges.encodeAsTableClass(
                    DRW::AC1018, malformedRangeBody,
                    malformedRangeHandles);
            const bool malformedSpanPreserved =
                malformedRangeBody.data() == malformedRangeBodyBefore
                && malformedRangeHandles.data()
                    == malformedRangeHandlesBefore;
            malformedRetainedRanges.m_content.m_subrecordRanges.front()
                .m_bitSize = 10u;
            const bool nonzeroRawHandleRefused =
                !malformedRetainedRanges.encodeAsTableClass(
                    DRW::AC1018, malformedRangeBody,
                    malformedRangeHandles);
            const bool nonzeroRawHandlePreserved =
                malformedRangeBody.data() == malformedRangeBodyBefore
                && malformedRangeHandles.data()
                    == malformedRangeHandlesBefore;
            malformedRetainedRanges.m_content.m_subrecordRanges.front()
                .m_rawHandleCode = 0u;
            malformedRetainedRanges.m_valueFlag = 0x40;
            const bool unknownTableFlagsRefused =
                !malformedRetainedRanges.encodeAsTableClass(
                    DRW::AC1018, malformedRangeBody,
                    malformedRangeHandles);
            const bool unknownTableFlagsPreserved =
                malformedRangeBody.data() == malformedRangeBodyBefore
                && malformedRangeHandles.data()
                    == malformedRangeHandlesBefore;
            malformedRetainedRanges.m_valueFlag = 0x16;
            const bool correctedRangeRetry =
                malformedRetainedRanges.encodeAsTableClass(
                    DRW::AC1018, malformedRangeBody,
                    malformedRangeHandles);
            t.expect(malformedRangeAndHandleRefused
                         && malformedSpanPreserved
                         && nonzeroRawHandleRefused
                         && nonzeroRawHandlePreserved
                         && unknownTableFlagsRefused
                         && unknownTableFlagsPreserved
                         && correctedRangeRetry,
                     "AC1018 TABLE refuses malformed span and handle metadata atomically, then accepts corrected same-object retry");

            TableDwgCodecProbe invalidBlockReferenceRole =
                retainedRangeModel;
            invalidBlockReferenceRole.blockRecH.code = DRW::DwgSoftPointer;
            invalidBlockReferenceRole.blockRecH.rawCode =
                DRW::DwgSoftPointer;
            dwgBufferW invalidBlockRoleBody;
            dwgBufferW invalidBlockRoleHandles;
            invalidBlockRoleBody.putRawChar8(0xA7u);
            invalidBlockRoleHandles.putRawChar8(0x7Au);
            const auto invalidBlockRoleBodyBefore =
                invalidBlockRoleBody.data();
            const auto invalidBlockRoleHandlesBefore =
                invalidBlockRoleHandles.data();
            const bool invalidBlockRoleRefused =
                !invalidBlockReferenceRole.encodeAsTableClass(
                    DRW::AC1018, invalidBlockRoleBody,
                    invalidBlockRoleHandles);
            const bool invalidBlockRolePreserved =
                invalidBlockRoleBody.data() == invalidBlockRoleBodyBefore
                && invalidBlockRoleHandles.data()
                    == invalidBlockRoleHandlesBefore;
            invalidBlockReferenceRole.blockRecH.code =
                DRW::DwgHardPointer;
            invalidBlockReferenceRole.blockRecH.rawCode =
                DRW::DwgHardPointer;
            const bool correctedBlockRoleRetry =
                invalidBlockReferenceRole.encodeAsTableClass(
                    DRW::AC1018, invalidBlockRoleBody,
                    invalidBlockRoleHandles);
            t.expect(invalidBlockRoleRefused && invalidBlockRolePreserved
                         && correctedBlockRoleRetry,
                     "AC1018 TABLE rejects a mis-typed BLOCK HEADER reference and retries after correcting the same object");
        }

        TableDwgCodecProbe invalidMergedTable = mergedAc1018Table;
        invalidMergedTable.m_content.m_rows[1].m_cells[1].m_isMerged = false;
        dwgBufferW invalidMergedBody;
        dwgBufferW invalidMergedHandles;
        invalidMergedBody.putRawChar8(0xA5u);
        invalidMergedHandles.putRawChar8(0x5Au);
        const auto invalidMergedBodyBefore = invalidMergedBody.data();
        const auto invalidMergedHandlesBefore = invalidMergedHandles.data();
        const bool invalidMergeRefused = !invalidMergedTable.encodeAsTableClass(
            DRW::AC1018, invalidMergedBody, invalidMergedHandles);
        const bool invalidMergePreserved =
            invalidMergedBody.data() == invalidMergedBodyBefore
            && invalidMergedHandles.data() == invalidMergedHandlesBefore;
        invalidMergedTable.m_content.m_rows[1].m_cells[1].m_isMerged = true;
        const bool correctedMergeRetry = invalidMergedTable.encodeAsTableClass(
            DRW::AC1018, invalidMergedBody, invalidMergedHandles);
        t.expect(invalidMergeRefused && invalidMergePreserved
                     && correctedMergeRetry,
                 "AC1018 TABLE rejects orphaned merge roles atomically and accepts corrected same-object retry");
    }

    testAc1018ExplicitTableMerge(
        t, mergedAc1018Table, mergedTableObjectSizeBit);
}

void testAc1018TableAllocationRetry(TestContext& t) {
    {
        TableDwgCodecProbe table = makeEncodableAc1018Table();
        DRW_TableCell& cell = table.m_content.m_rows.front().m_cells.front();
        cell.m_overrideFlags = 0x00000011u;
        cell.m_textAlignment = 5;
        cell.m_textStyleOverrideHandle = 0xA903u;
        const auto seedBuffer = [](dwgBufferW& buffer,
                                   std::uint8_t marker) {
            buffer.putBit(true);
            buffer.putRawChar8(marker);
        };
        const auto sameBuffer = [](
                const dwgBufferW& actual, const dwgBufferW& expected) {
            const auto& actualOccurrences = actual.handleOccurrences();
            const auto& expectedOccurrences = expected.handleOccurrences();
            if (actual.data() != expected.data()
                || actual.bitCount() != expected.bitCount()
                || actual.bitPos() != expected.bitPos()
                || actual.isGood() != expected.isGood()
                || actualOccurrences.size() != expectedOccurrences.size())
                return false;
            for (std::size_t i = 0; i < actualOccurrences.size(); ++i) {
                const auto& lhs = actualOccurrences[i];
                const auto& rhs = expectedOccurrences[i];
                if (lhs.code != rhs.code || lhs.reference != rhs.reference
                    || lhs.startBit != rhs.startBit
                    || lhs.endBit != rhs.endBit)
                    return false;
            }
            return true;
        };
        dwgBufferW seededBody;
        dwgBufferW seededHandles;
        seedBuffer(seededBody, 0xA5u);
        seedBuffer(seededHandles, 0x5Au);
        const dwgBufferW originalBody = seededBody;
        const dwgBufferW originalHandles = seededHandles;
        TableDwgCodecProbe cleanTable = table;
        dwgBufferW expectedBody = seededBody;
        dwgBufferW expectedHandles = seededHandles;
        const bool expectedEncoded = cleanTable.encodeAsTableClass(
            DRW::AC1018, expectedBody, expectedHandles);
        const auto originalCommonFlags = table.rawCommonWriteFlags();
        unsigned injectedFailures = 0u;
        bool reachedSuccess = false;
        bool atomicRollback = true;
        bool retryAfterEveryFailure = true;
        for (long failAt = 0; failAt < 256; ++failAt) {
            table.restoreCommonWriteFlags(originalCommonFlags);
            dwgBufferW body = originalBody;
            dwgBufferW handles = originalHandles;

            allocationFailureCountdown = failAt;
            bool encoded = false;
            try {
                encoded = table.encodeAsTableClass(
                    DRW::AC1018, body, handles);
            } catch (...) {
                encoded = false;
            }
            const long countdownAfter = allocationFailureCountdown.exchange(-1);
            if (countdownAfter >= 0) {
                reachedSuccess = encoded;
                atomicRollback = atomicRollback
                    && expectedEncoded
                    && sameBuffer(body, expectedBody)
                    && sameBuffer(handles, expectedHandles)
                    && table.rawCommonWriteFlags()
                        == cleanTable.rawCommonWriteFlags();
                break;
            }

            ++injectedFailures;
            atomicRollback = atomicRollback && !encoded
                && sameBuffer(body, originalBody)
                && sameBuffer(handles, originalHandles)
                && table.rawCommonWriteFlags() == originalCommonFlags;
            const bool retried = table.encodeAsTableClass(
                DRW::AC1018, body, handles);
            retryAfterEveryFailure = retryAfterEveryFailure && retried
                && expectedEncoded
                && sameBuffer(body, expectedBody)
                && sameBuffer(handles, expectedHandles)
                && table.rawCommonWriteFlags()
                    == cleanTable.rawCommonWriteFlags();
        }
        t.expect(injectedFailures > 0u && reachedSuccess && atomicRollback
                     && retryAfterEveryFailure,
                 "AC1018 TABLE direct encoder rolls back each injected allocation failure and retries with seeded buffers");
        std::cout << "AC1018 TABLE encoder allocation failures injected="
                  << injectedFailures << " rollback="
                  << (atomicRollback ? "PASS" : "FAIL") << " retry="
                  << (retryAfterEveryFailure ? "PASS" : "FAIL") << '\n';
    }

}

bool testR2007TableCellTypeReaderAc1018EncoderVectors(
        TestContext& t, TableDwgCodecProbe& table) {
    TableDwgCodecProbe encodedAc1018Table;
    encodedAc1018Table.handle = 0xA500u;
    encodedAc1018Table.name = "*T1";
    encodedAc1018Table.setDwgLayerHandle(DRW::DwgLayer0Handle);
    encodedAc1018Table.blockRecH = handle(0xA600u);
    encodedAc1018Table.m_tableStyleHandle = 0xA700u;
    encodedAc1018Table.basePoint = DRW_Coord{4.0, 5.0, 0.0};
    encodedAc1018Table.extPoint = DRW_Coord{0.0, 0.0, 1.0};
    encodedAc1018Table.m_horizontalDirection = DRW_Coord{1.0, 0.0, 0.0};
    DRW_TableColumn encodedColumn;
    encodedColumn.m_width = 8.0;
    encodedAc1018Table.m_content.m_columns.push_back(encodedColumn);
    DRW_TableRow encodedRow;
    encodedRow.m_height = 3.0;
    DRW_TableCell encodedCell;
    encodedCell.m_type = 1;
    encodedCell.m_mergedWidth = 1;
    encodedCell.m_mergedHeight = 1;
    DRW_TableCellContent encodedContent;
    encodedContent.m_type = 1;
    encodedContent.m_text = "encoded AC1018 plain text";
    encodedCell.m_contents.push_back(encodedContent);
    encodedRow.m_cells.push_back(encodedCell);
    encodedAc1018Table.m_content.m_rows.push_back(encodedRow);

    dwgBufferW encodedTableBody;
    dwgBufferW encodedTableHandles;
    dwgBufferW encodedTableTypePrefix;
    encodedTableTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t encodedTableObjectSizeBit =
        encodedTableTypePrefix.bitCount();
    const bool encodedTableBuilt = encodedAc1018Table.encodeAsTableClass(
        DRW::AC1018, encodedTableBody, encodedTableHandles);
    t.expect(encodedTableBuilt,
             "AC1018 plain-text TABLE profile encodes from scratch");
    if (!encodedTableBuilt)
        return false;
    const std::uint64_t encodedTableContentEndBit =
        encodedTableBody.bitCount();
    constexpr std::int32_t encodedTableSentinel = 0x71C0A18;
    encodedTableBody.putBitLong(encodedTableSentinel);
    encodedTableBody.patchRawLong32AtBit(encodedTableObjectSizeBit,
                                         encodedTableBody.bitCount());
    appendBits(encodedTableBody, encodedTableHandles);
    dwgBuffer encodedTableInput(encodedTableBody.data().data(),
                                encodedTableBody.data().size());
    TableDwgCodecProbe encodedTableReadback;
    const bool encodedTableRead = encodedTableReadback.parseDwg(
        DRW::AC1018, &encodedTableInput);
    t.expect(encodedTableRead,
             "AC1018 plain-text TABLE encoder output parses");
    t.expect(encodedTableInput.isGood(),
             "AC1018 plain-text TABLE encoder output leaves a valid cursor");
    const DRW_TableCell* encodedTableCell =
        encodedTableReadback.m_content.m_rows.size() == 1u
            && encodedTableReadback.m_content.m_rows.front().m_cells.size() == 1u
        ? &encodedTableReadback.m_content.m_rows.front().m_cells.front()
        : nullptr;
    const bool encodedTableFieldsMatch = encodedTableRead
        && encodedTableInput.isGood()
        && encodedTableReadback.m_semanticContentComplete
        && encodedTableReadback.blockRecH.ref == 0xA600u
        && encodedTableReadback.m_tableStyleHandle == 0xA700u
        && encodedTableReadback.basePoint.x == 4.0
        && encodedTableReadback.basePoint.y == 5.0
        && encodedTableReadback.m_content.m_columns.size() == 1u
        && encodedTableReadback.m_content.m_columns.front().m_width == 8.0
        && encodedTableReadback.m_content.m_rows.front().m_height == 3.0
        && encodedTableCell != nullptr && encodedTableCell->m_type == 1
        && encodedTableCell->m_contents.size() == 1u
        && encodedTableCell->m_contents.front().m_text
            == "encoded AC1018 plain text"
        && cursorBit(encodedTableInput) == encodedTableContentEndBit;
    t.expect(encodedTableFieldsMatch,
             "AC1018 plain-text TABLE encoder readback matches the bounded model and handle roles");
    if (encodedTableFieldsMatch) {
        const std::int32_t sentinel = encodedTableInput.getBitLong();
        t.expect(encodedTableInput.isGood()
                     && sentinel == encodedTableSentinel,
                 "AC1018 plain-text TABLE encoder preserves the following body sentinel");
    }

    testAc1018NonemptyTableOverride(t, encodedAc1018Table);
    testAc1018VirtualTableEdge(t, encodedAc1018Table);
    testAc1018TableMergeProfiles(t);
    testAc1018TableAllocationRetry(t);

    return true;
}

bool testR2007TableCellTypeReaderGridVectors(
        TestContext& t, TableDwgCodecProbe& table) {
    TableDwgCodecProbe multiRowAc1018Table = makeEncodableAc1018Table();
    multiRowAc1018Table.colcount = 2;
    multiRowAc1018Table.rowcount = 2;
    DRW_TableColumn secondTextColumn;
    secondTextColumn.m_width = 5.5;
    multiRowAc1018Table.m_content.m_columns.push_back(secondTextColumn);
    DRW_TableCell firstRowSecondCell =
        multiRowAc1018Table.m_content.m_rows[0].m_cells.front();
    firstRowSecondCell.m_contents.front().m_text =
        "first row, second column";
    multiRowAc1018Table.m_content.m_rows[0].m_cells.push_back(
        firstRowSecondCell);
    DRW_TableRow secondTextRow;
    secondTextRow.m_height = 4.5;
    DRW_TableCell secondTextCell;
    secondTextCell.m_type = 1;
    secondTextCell.m_mergedWidth = 1;
    secondTextCell.m_mergedHeight = 1;
    DRW_TableCellContent secondTextContent;
    secondTextContent.m_type = 1;
    secondTextContent.m_text = "second AC1018 plain-text row";
    secondTextCell.m_contents.push_back(secondTextContent);
    secondTextRow.m_cells.push_back(secondTextCell);
    DRW_TableCell secondRowSecondCell = secondTextCell;
    secondRowSecondCell.m_contents.front().m_text =
        "second row, second column";
    secondRowSecondCell.m_overrideFlags = 0x00000010u;
    secondRowSecondCell.m_textStyleOverrideHandle = 0xA701u;
    secondTextRow.m_cells.push_back(secondRowSecondCell);
    multiRowAc1018Table.m_content.m_rows.push_back(secondTextRow);

    dwgBufferW multiRowBody;
    dwgBufferW multiRowHandles;
    dwgBufferW multiRowTypePrefix;
    multiRowTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t multiRowObjectSizeBit =
        multiRowTypePrefix.bitCount();
    const bool multiRowEncoded = multiRowAc1018Table.encodeAsTableClass(
        DRW::AC1018, multiRowBody, multiRowHandles);
    t.expect(multiRowEncoded,
             "AC1018 plain-text TABLE profile encodes multiple rows");
    if (multiRowEncoded) {
        const std::uint64_t multiRowContentEndBit = multiRowBody.bitCount();
        constexpr std::int32_t multiRowSentinel = 0x71C0A19;
        multiRowBody.putBitLong(multiRowSentinel);
        multiRowBody.patchRawLong32AtBit(
            multiRowObjectSizeBit, multiRowBody.bitCount());
        appendBits(multiRowBody, multiRowHandles);
        dwgBuffer multiRowInput(multiRowBody.data().data(),
                                multiRowBody.data().size());
        TableDwgCodecProbe multiRowReadback;
        const bool multiRowRead = multiRowReadback.parseDwg(
            DRW::AC1018, &multiRowInput);
        const bool multiRowShapeMatches = multiRowRead
            && multiRowInput.isGood()
            && multiRowReadback.m_semanticContentComplete
            && multiRowReadback.colcount == 2
            && multiRowReadback.rowcount == 2
            && multiRowReadback.m_content.m_columns.size() == 2u
            && multiRowReadback.m_content.m_rows.size() == 2u
            && multiRowReadback.m_content.m_rows[0].m_cells.size() == 2u
            && multiRowReadback.m_content.m_rows[1].m_cells.size() == 2u;
        const bool multiRowDimensionsMatch = multiRowShapeMatches
            && multiRowReadback.m_content.m_columns[0].m_width == 8.0
            && multiRowReadback.m_content.m_columns[1].m_width == 5.5
            && multiRowReadback.m_content.m_rows[0].m_height == 3.0
            && multiRowReadback.m_content.m_rows[1].m_height == 4.5;
        const bool r0c0TextMatches = multiRowShapeMatches
            && multiRowReadback.m_content.m_rows[0].m_cells[0]
                   .m_contents.front().m_text == "retry AC1018 text";
        const bool r0c1TextMatches = multiRowShapeMatches
            && multiRowReadback.m_content.m_rows[0].m_cells[1]
                   .m_contents.front().m_text
                   == "first row, second column";
        const bool r1c0TextMatches = multiRowShapeMatches
            && multiRowReadback.m_content.m_rows[1].m_cells[0]
                   .m_contents.front().m_text
                   == "second AC1018 plain-text row";
        const bool r1c1TextMatches = multiRowShapeMatches
            && multiRowReadback.m_content.m_rows[1].m_cells[1]
                   .m_contents.front().m_text
                   == "second row, second column";
        const bool unusedStyleHandleRemainsNull = multiRowShapeMatches
            && multiRowReadback.m_content.m_rows[1].m_cells[0]
                   .m_textStyleOverrideHandle == 0u;
        const bool multiRowHandleRolesMatch = multiRowShapeMatches
            && multiRowReadback.m_content.m_rows[1].m_cells[1]
                   .m_textStyleOverrideHandle == 0xA701u;
        const bool multiRowBoundaryMatches =
            cursorBit(multiRowInput) == multiRowContentEndBit;
        t.expect(multiRowShapeMatches,
                 "AC1018 TABLE grid encoder readback preserves dimensions");
        t.expect(multiRowDimensionsMatch,
                 "AC1018 TABLE grid readback preserves column widths and row heights");
        t.expect(r0c0TextMatches && r0c1TextMatches
                     && r1c0TextMatches && r1c1TextMatches,
                 "AC1018 TABLE grid readback preserves row-major cell text order");
        t.expect(unusedStyleHandleRemainsNull,
                 "AC1018 TABLE grid does not assign an absent cell text-style override");
        t.expect(multiRowHandleRolesMatch,
                 "AC1018 TABLE grid readback preserves per-cell style handle roles");
        t.expect(multiRowBoundaryMatches,
                 "AC1018 TABLE grid encoder reaches the exact body boundary");
        if (multiRowBoundaryMatches) {
            const std::int32_t sentinel = multiRowInput.getBitLong();
            t.expect(multiRowInput.isGood() && sentinel == multiRowSentinel,
                     "AC1018 TABLE grid preserves the following body sentinel");
        }
    }

    // ODA §20.4.96.1 places the selected title/header/data alignments
    // before the selected row text heights. Exercise every selection mask,
    // mixing them with the earlier scalar prefix and checking the raw order.
    constexpr std::array<std::uint32_t, 3> rowAlignmentFlags = {{
        0x00004000u, 0x00008000u, 0x00010000u
    }};
    constexpr std::array<std::uint32_t, 3> rowTextHeightFlags = {{
        0x00100000u, 0x00200000u, 0x00400000u
    }};
    constexpr std::array<int, 3> expectedAlignments = {{1, 5, 9}};
    constexpr std::array<double, 3> expectedTextHeights = {{0.0, 2.5, 4.75}};
    for (unsigned selection = 0u; selection < 64u; ++selection) {
        TableDwgCodecProbe table = makeEncodableAc1018Table();
        table.m_tableOverrideFlags = 0x1Fu;
        table.m_titleSuppressed = true;
        table.m_headerSuppressed = true;
        table.m_flowDirection = 1;
        table.m_horizontalCellMargin = 1.25;
        table.m_verticalCellMargin = 2.5;
        for (std::size_t i = 0u; i < 3u; ++i) {
            if ((selection & (1u << i)) != 0u) {
                table.m_tableOverrideFlags |= rowAlignmentFlags[i];
                table.m_tableRowAlignmentOverrides[i] = expectedAlignments[i];
            }
            if ((selection & (1u << (i + 3u))) != 0u) {
                table.m_tableOverrideFlags |= rowTextHeightFlags[i];
                table.m_tableRowHeightOverrides[i] = expectedTextHeights[i];
            }
        }
        dwgBufferW body, handles, typePrefix;
        typePrefix.putObjType(DRW::AC1018, 562u);
        const std::uint64_t sizeBit = typePrefix.bitCount();
        const bool encoded = table.encodeAsTableClass(DRW::AC1018, body, handles);
        const std::uint64_t bodyEnd = body.bitCount();
        constexpr std::int32_t sentinel = 0x51CA1234;
        body.putBitLong(sentinel);
        body.patchRawLong32AtBit(sizeBit, static_cast<std::uint32_t>(body.bitCount()));
        appendBits(body, handles);
        dwgBuffer input(body.data().data(), body.data().size());
        TableDwgCodecProbe parsed;
        const bool read = encoded && parsed.parseDwg(DRW::AC1018, &input);
        bool valid = read && input.isGood() && parsed.m_semanticContentComplete
            && parsed.m_tableOverrideFlags == table.m_tableOverrideFlags
            && parsed.m_tableRowAlignmentOverrides == table.m_tableRowAlignmentOverrides
            && parsed.m_tableRowHeightOverrides == table.m_tableRowHeightOverrides
            && cursorBit(input) == bodyEnd;
        const auto& ranges = parsed.m_content.m_subrecordRanges;
        const auto range = std::find_if(ranges.cbegin(), ranges.cend(),
            [](const DRW_DwgSubrecordRange& value) {
                return value.m_name == "r2007-table-overrides";
            });
        if (valid && range != ranges.cend()) {
            dwgBuffer wire(body.data().data(), body.data().size());
            valid = setBitPosition(wire, range->m_startBit)
                && wire.getBit() && static_cast<std::uint32_t>(wire.getBitLong())
                    == table.m_tableOverrideFlags
                && wire.getBit() && wire.getBitShort() == 1u
                && wire.getBitDouble() == 1.25 && wire.getBitDouble() == 2.5;
            for (std::size_t i = 0u; valid && i < 3u; ++i) {
                if ((selection & (1u << i)) != 0u)
                    valid = wire.getBitShort() == expectedAlignments[i];
            }
            for (std::size_t i = 0u; valid && i < 3u; ++i) {
                if ((selection & (1u << (i + 3u))) != 0u)
                    valid = wire.getBitDouble() == expectedTextHeights[i];
            }
            valid = valid && !wire.getBit() && !wire.getBit() && !wire.getBit()
                && wire.isGood() && cursorBit(wire) == range->m_startBit + range->m_bitSize;
        } else {
            valid = false;
        }
        if (valid)
            valid = input.getBitLong() == sentinel && input.isGood();
        t.expect(valid, "AC1018 TABLE row alignment/text-height selection "
                         + std::to_string(selection) + " preserves wire order and sentinel");
        if (selection == 63u && valid) {
            // Parsed nonempty override ranges have offsets but no retained raw
            // value snapshot. A changed value must not bypass that source gate.
            dwgBufferW refusedBody, refusedHandles;
            refusedBody.putBit(true);
            refusedHandles.putBit(false);
            const auto beforeBody = refusedBody.data();
            const auto beforeHandles = refusedHandles.data();
            const auto beforeBodyBits = refusedBody.bitCount();
            const auto beforeHandleBits = refusedHandles.bitCount();
            const bool unboundRefused = !parsed.encodeAsTableClass(
                DRW::AC1018, refusedBody, refusedHandles);
            parsed.m_tableRowHeightOverrides[0] = 8.0;
            const bool changedRefused = !parsed.encodeAsTableClass(
                DRW::AC1018, refusedBody, refusedHandles);
            t.expect(unboundRefused && changedRefused && refusedBody.data() == beforeBody
                         && refusedHandles.data() == beforeHandles
                         && refusedBody.bitCount() == beforeBodyBits
                         && refusedHandles.bitCount() == beforeHandleBits,
                     "AC1018 TABLE original and changed retained overrides refuse without source binding");
        }
    }

    for (unsigned mutation = 0u; mutation < 8u; ++mutation) {
        TableDwgCodecProbe baseline = makeEncodableAc1018Table();
        baseline.m_tableOverrideFlags = rowAlignmentFlags[0] | rowTextHeightFlags[0];
        baseline.m_tableRowAlignmentOverrides[0] = 1;
        baseline.m_tableRowHeightOverrides[0] = 1.25;
        TableDwgCodecProbe candidate = baseline;
        switch (mutation) {
        case 0: candidate.m_tableRowAlignmentOverrides[0] = 0; break;
        case 1: candidate.m_tableRowAlignmentOverrides[0] = 10; break;
        case 2: candidate.m_tableRowAlignmentOverrides[1] = 5; break;
        case 3: candidate.m_tableRowHeightOverrides[0] =
                    std::numeric_limits<double>::quiet_NaN(); break;
        case 4: candidate.m_tableRowHeightOverrides[1] = 2.0; break;
        case 5: candidate.m_tableOverrideFlags |= 0x00020000u; break;
        case 6: candidate.m_tableRowHeightOverrides[0] =
                    std::numeric_limits<double>::infinity(); break;
        default: candidate.m_tableRowAlignmentOverrides[0] = -1; break;
        }
        dwgBufferW body, handles;
        body.putBit(true);
        handles.putBit(false);
        const auto oldBody = body.data();
        const auto oldHandles = handles.data();
        const auto oldBodyBits = body.bitCount();
        const auto oldHandleBits = handles.bitCount();
        dwgBufferW expectedBody = body, expectedHandles = handles;
        const bool expected = baseline.encodeAsTableClass(
            DRW::AC1018, expectedBody, expectedHandles);
        const bool refused = !candidate.encodeAsTableClass(
            DRW::AC1018, body, handles)
            && body.data() == oldBody && handles.data() == oldHandles
            && body.bitCount() == oldBodyBits && handles.bitCount() == oldHandleBits;
        candidate = baseline;
        const bool retried = candidate.encodeAsTableClass(
            DRW::AC1018, body, handles)
            && body.data() == expectedBody.data()
            && handles.data() == expectedHandles.data()
            && body.bitCount() == expectedBody.bitCount()
            && handles.bitCount() == expectedHandles.bitCount();
        t.expect(expected && refused && retried,
                 "AC1018 TABLE row-override mutation " + std::to_string(mutation)
                     + " refuses atomically and retries into the same buffers");
    }

    {
        TableDwgCodecProbe source = makeEncodableAc1018Table();
        source.m_tableOverrideFlags = rowTextHeightFlags[0];
        source.m_tableRowHeightOverrides[0] = 2.5;
        dwgBufferW body, handles, typePrefix;
        typePrefix.putObjType(DRW::AC1018, 562u);
        const auto sizeBit = typePrefix.bitCount();
        const bool encoded = source.encodeAsTableClass(DRW::AC1018, body, handles);
        const auto bodyEnd = body.bitCount();
        body.patchRawLong32AtBit(sizeBit, static_cast<std::uint32_t>(bodyEnd));
        dwgBufferW full = body;
        appendBits(full, handles);
        dwgBuffer validInput(full.data().data(), full.data().size());
        TableDwgCodecProbe parsed;
        const bool valid = encoded && parsed.parseDwg(DRW::AC1018, &validInput)
            && parsed.m_semanticContentComplete;
        const auto& ranges = parsed.m_content.m_subrecordRanges;
        const auto range = std::find_if(ranges.cbegin(), ranges.cend(),
            [](const DRW_DwgSubrecordRange& value) {
                return value.m_name == "r2007-table-overrides";
            });
        bool truncatedRejected = false;
        bool correctedRetry = false;
        if (valid && range != ranges.cend()) {
            dwgBuffer wire(full.data().data(), full.data().size());
            if (setBitPosition(wire, range->m_startBit) && wire.getBit()
                && static_cast<std::uint32_t>(wire.getBitLong())
                    == rowTextHeightFlags[0]) {
                // Keep the BD tag and just one payload bit. Handle data begins
                // immediately after the declared body, beyond that bound.
                const std::uint64_t cut = cursorBit(wire) + 3u;
                if (cut < bodyEnd) {
                    dwgBufferW truncated;
                    for (std::uint64_t bit = 0u; bit < cut; ++bit)
                        truncated.putBit((body.data()[static_cast<std::size_t>(bit / 8u)]
                            >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
                    truncated.patchRawLong32AtBit(sizeBit, static_cast<std::uint32_t>(cut));
                    appendBits(truncated, handles);
                    dwgBuffer truncatedInput(truncated.data().data(), truncated.data().size());
                    TableDwgCodecProbe retried;
                    const bool malformedRead = retried.parseDwg(DRW::AC1018, &truncatedInput);
                    truncatedRejected = !malformedRead || !retried.m_semanticContentComplete;
                    dwgBuffer correctedInput(full.data().data(), full.data().size());
                    correctedRetry = retried.parseDwg(DRW::AC1018, &correctedInput)
                        && retried.m_semanticContentComplete
                        && retried.m_tableRowHeightOverrides[0] == 2.5;
                }
            }
        }
        t.expect(valid && truncatedRejected && correctedRetry,
                 "AC1018 TABLE truncated row-height payload stays incomplete and corrected input retries");
    }

    return true;
}

bool testAc1018TableScalarMaskVectors(TestContext& t) {
    TableDwgCodecProbe scalarOverrideTable = makeEncodableAc1018Table();
    scalarOverrideTable.m_tableOverrideFlags = 0x0000001Fu;
    scalarOverrideTable.m_titleSuppressed = true;
    scalarOverrideTable.m_headerSuppressed = true;
    scalarOverrideTable.m_flowDirection = 1;
    scalarOverrideTable.m_horizontalCellMargin = 1.25;
    scalarOverrideTable.m_verticalCellMargin = 2.5;
    dwgBufferW scalarOverrideBody;
    dwgBufferW scalarOverrideHandles;
    dwgBufferW scalarOverrideTypePrefix;
    scalarOverrideTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t scalarOverrideObjectSizeBit =
        scalarOverrideTypePrefix.bitCount();
    const bool scalarOverrideEncoded = scalarOverrideTable.encodeAsTableClass(
        DRW::AC1018, scalarOverrideBody, scalarOverrideHandles);
    t.expect(scalarOverrideEncoded,
             "AC1018 TABLE encoder admits ODA scalar override mask 0x1f");
    if (!scalarOverrideEncoded)
        return false;
    const std::uint64_t scalarOverrideBodyEndBit =
        scalarOverrideBody.bitCount();
    constexpr std::int32_t scalarOverrideSentinel = 0x51CA1018;
    scalarOverrideBody.putBitLong(scalarOverrideSentinel);
    scalarOverrideBody.patchRawLong32AtBit(
        scalarOverrideObjectSizeBit,
        static_cast<std::uint32_t>(scalarOverrideBody.bitCount()));
    appendBits(scalarOverrideBody, scalarOverrideHandles);
    dwgBuffer scalarOverrideInput(scalarOverrideBody.data().data(),
                                  scalarOverrideBody.data().size());
    TableDwgCodecProbe scalarOverrideReadback;
    const bool scalarOverrideRead = scalarOverrideReadback.parseDwg(
        DRW::AC1018, &scalarOverrideInput);
    t.expect(scalarOverrideRead && scalarOverrideInput.isGood()
                 && scalarOverrideReadback.m_semanticContentComplete
                 && scalarOverrideReadback.m_tableOverrideFlags == 0x1Fu
                 && scalarOverrideReadback.m_titleSuppressed
                 && scalarOverrideReadback.m_headerSuppressed
                 && scalarOverrideReadback.m_flowDirection == 1
                 && scalarOverrideReadback.m_horizontalCellMargin == 1.25
                 && scalarOverrideReadback.m_verticalCellMargin == 2.5
                 && cursorBit(scalarOverrideInput)
                     == scalarOverrideBodyEndBit,
             "AC1018 TABLE scalar override body encodes in ODA order and reads back exactly");
    if (scalarOverrideRead && scalarOverrideInput.isGood()
        && cursorBit(scalarOverrideInput) == scalarOverrideBodyEndBit) {
        const std::int32_t sentinel = scalarOverrideInput.getBitLong();
        t.expect(scalarOverrideInput.isGood()
                     && sentinel == scalarOverrideSentinel,
                 "AC1018 TABLE scalar overrides preserve the following body sentinel");
    }

    for (std::uint32_t mask = 0u; mask <= 0x1Fu; ++mask) {
        TableDwgCodecProbe subsetTable = makeEncodableAc1018Table();
        subsetTable.m_tableOverrideFlags = mask;
        subsetTable.m_titleSuppressed = (mask & 0x01u) != 0u;
        subsetTable.m_headerSuppressed = (mask & 0x02u) != 0u;
        subsetTable.m_flowDirection = (mask & 0x04u) != 0u ? 1 : 0;
        subsetTable.m_horizontalCellMargin =
            (mask & 0x08u) != 0u ? 0.75 : 0.0;
        subsetTable.m_verticalCellMargin =
            (mask & 0x10u) != 0u ? 1.5 : 0.0;
        dwgBufferW subsetBody;
        dwgBufferW subsetHandles;
        dwgBufferW subsetTypePrefix;
        subsetTypePrefix.putObjType(DRW::AC1018, 562u);
        const std::uint64_t subsetObjectSizeBit =
            subsetTypePrefix.bitCount();
        const bool subsetEncoded = subsetTable.encodeAsTableClass(
            DRW::AC1018, subsetBody, subsetHandles);
        const std::uint64_t subsetBodyEndBit = subsetBody.bitCount();
        constexpr std::int32_t subsetSentinel = 0x51CA0000;
        subsetBody.putBitLong(subsetSentinel
                              | static_cast<std::int32_t>(mask));
        subsetBody.patchRawLong32AtBit(
            subsetObjectSizeBit,
            static_cast<std::uint32_t>(subsetBody.bitCount()));
        appendBits(subsetBody, subsetHandles);
        dwgBuffer subsetInput(subsetBody.data().data(),
                              subsetBody.data().size());
        TableDwgCodecProbe subsetReadback;
        const bool subsetRead = subsetEncoded && subsetReadback.parseDwg(
            DRW::AC1018, &subsetInput);
        const bool subsetMatches = subsetRead && subsetInput.isGood()
            && subsetReadback.m_semanticContentComplete
            && subsetReadback.m_tableOverrideFlags == mask
            && subsetReadback.m_titleSuppressed
                == ((mask & 0x01u) != 0u)
            && subsetReadback.m_headerSuppressed
                == ((mask & 0x02u) != 0u)
            && subsetReadback.m_flowDirection
                == ((mask & 0x04u) != 0u ? 1 : 0)
            && subsetReadback.m_horizontalCellMargin
                == ((mask & 0x08u) != 0u ? 0.75 : 0.0)
            && subsetReadback.m_verticalCellMargin
                == ((mask & 0x10u) != 0u ? 1.5 : 0.0)
            && cursorBit(subsetInput) == subsetBodyEndBit;
        t.expect(subsetMatches,
                 "AC1018 TABLE scalar override mask subset round-trips at mask "
                     + std::to_string(mask));
        if (subsetMatches) {
            const std::int32_t sentinel = subsetInput.getBitLong();
            t.expect(subsetInput.isGood()
                         && sentinel == (subsetSentinel
                             | static_cast<std::int32_t>(mask)),
                     "AC1018 TABLE scalar override subset preserves body sentinel at mask "
                         + std::to_string(mask));
        }
    }

    TableDwgCodecProbe titleShownOverride = makeEncodableAc1018Table();
    titleShownOverride.m_tableOverrideFlags = 0x01u;
    titleShownOverride.m_titleSuppressed = false;
    dwgBufferW titleShownBody;
    dwgBufferW titleShownHandles;
    dwgBufferW titleShownTypePrefix;
    titleShownTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t titleShownObjectSizeBit =
        titleShownTypePrefix.bitCount();
    const bool titleShownEncoded = titleShownOverride.encodeAsTableClass(
        DRW::AC1018, titleShownBody, titleShownHandles);
    const std::uint64_t titleShownBodyEndBit = titleShownBody.bitCount();
    constexpr std::int32_t titleShownSentinel = 0x51CA0001;
    titleShownBody.putBitLong(titleShownSentinel);
    titleShownBody.patchRawLong32AtBit(
        titleShownObjectSizeBit,
        static_cast<std::uint32_t>(titleShownBody.bitCount()));
    appendBits(titleShownBody, titleShownHandles);
    dwgBuffer titleShownInput(titleShownBody.data().data(),
                              titleShownBody.data().size());
    TableDwgCodecProbe titleShownReadback;
    const bool titleShownRead = titleShownEncoded
        && titleShownReadback.parseDwg(DRW::AC1018, &titleShownInput);
    const bool titleShownMatches = titleShownRead
        && titleShownInput.isGood()
        && titleShownReadback.m_semanticContentComplete
        && titleShownReadback.m_tableOverrideFlags == 0x01u
        && !titleShownReadback.m_titleSuppressed
        && !titleShownReadback.m_headerSuppressed
        && cursorBit(titleShownInput) == titleShownBodyEndBit;
    t.expect(titleShownMatches,
             "AC1018 TABLE selected title-suppression override round-trips false");
    if (titleShownMatches) {
        const std::int32_t sentinel = titleShownInput.getBitLong();
        t.expect(titleShownInput.isGood() && sentinel == titleShownSentinel,
                 "AC1018 TABLE false title-suppression override preserves body sentinel");
    }

    return true;
}

void testAc1018TableRowStyleVectors(TestContext& t) {
    TableDwgCodecProbe rowTextStyleTable = makeEncodableAc1018Table();
    rowTextStyleTable.m_tableOverrideFlags = 0x000E0000u;
    rowTextStyleTable.m_tableRowTextStyleHandles = {{0xA900u, 0xAA00u, 0xAB00u}};
    dwgBufferW rowTextStyleBody;
    dwgBufferW rowTextStyleHandles;
    dwgBufferW rowTextStyleTypePrefix;
    rowTextStyleTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t rowTextStyleObjectSizeBit =
        rowTextStyleTypePrefix.bitCount();
    const bool rowTextStyleEncoded = rowTextStyleTable.encodeAsTableClass(
        DRW::AC1018, rowTextStyleBody, rowTextStyleHandles);
    const std::uint64_t rowTextStyleBodyEndBit = rowTextStyleBody.bitCount();
    constexpr std::int32_t rowTextStyleSentinel = 0x51CAE007;
    rowTextStyleBody.putBitLong(rowTextStyleSentinel);
    rowTextStyleBody.patchRawLong32AtBit(
        rowTextStyleObjectSizeBit,
        static_cast<std::uint32_t>(rowTextStyleBody.bitCount()));
    appendBits(rowTextStyleBody, rowTextStyleHandles);
    dwgBuffer rowTextStyleInput(rowTextStyleBody.data().data(),
                                rowTextStyleBody.data().size());
    TableDwgCodecProbe rowTextStyleReadback;
    const bool rowTextStyleRead = rowTextStyleEncoded
        && rowTextStyleReadback.parseDwg(DRW::AC1018, &rowTextStyleInput);
    const bool rowTextStyleMatches = rowTextStyleRead
        && rowTextStyleInput.isGood()
        && rowTextStyleReadback.m_semanticContentComplete
        && rowTextStyleReadback.m_tableOverrideFlags == 0x000E0000u
        && rowTextStyleReadback.m_tableRowTextStyleHandles
            == std::array<std::uint32_t, 3>{{0xA900u, 0xAA00u, 0xAB00u}}
        && cursorBit(rowTextStyleInput) == rowTextStyleBodyEndBit;
    t.expect(rowTextStyleMatches,
             "AC1018 TABLE title/header/data text-style handles follow the hard-pointer stream order");
    if (rowTextStyleMatches) {
        const std::int32_t sentinel = rowTextStyleInput.getBitLong();
        t.expect(rowTextStyleInput.isGood()
                     && sentinel == rowTextStyleSentinel,
                 "AC1018 TABLE row text-style handles preserve the following body sentinel");
    }

    TableDwgCodecProbe rowTextColorTable = makeEncodableAc1018Table();
    rowTextColorTable.m_tableOverrideFlags = 0x0001C0E0u;
    rowTextColorTable.m_tableRowTextColors[0].method = 0xC0u;
    rowTextColorTable.m_tableRowTextColors[0].index = 256u;
    rowTextColorTable.m_tableRowTextColors[1].method = 0xC1u;
    rowTextColorTable.m_tableRowTextColors[1].index = 0u;
    rowTextColorTable.m_tableRowTextColors[2].method = 0xC3u;
    rowTextColorTable.m_tableRowTextColors[2].index = 63u;
    rowTextColorTable.m_tableRowAlignmentOverrides = {{1, 5, 9}};
    dwgBufferW rowTextColorBody;
    dwgBufferW rowTextColorHandles;
    dwgBufferW rowTextColorTypePrefix;
    rowTextColorTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t rowTextColorObjectSizeBit =
        rowTextColorTypePrefix.bitCount();
    const bool rowTextColorEncoded = rowTextColorTable.encodeAsTableClass(
        DRW::AC1018, rowTextColorBody, rowTextColorHandles);
    const std::uint64_t rowTextColorBodyEndBit = rowTextColorBody.bitCount();
    constexpr std::int32_t rowTextColorSentinel = 0x51CAE064;
    rowTextColorBody.putBitLong(rowTextColorSentinel);
    rowTextColorBody.patchRawLong32AtBit(
        rowTextColorObjectSizeBit,
        static_cast<std::uint32_t>(rowTextColorBody.bitCount()));
    appendBits(rowTextColorBody, rowTextColorHandles);
    dwgBuffer rowTextColorInput(rowTextColorBody.data().data(),
                                rowTextColorBody.data().size());
    TableDwgCodecProbe rowTextColorReadback;
    const bool rowTextColorRead = rowTextColorEncoded
        && rowTextColorReadback.parseDwg(DRW::AC1018, &rowTextColorInput);
    const bool rowTextColorMatches = rowTextColorRead
        && rowTextColorInput.isGood()
        && rowTextColorReadback.m_semanticContentComplete
        && rowTextColorReadback.m_tableOverrideFlags == 0x0001C0E0u
        && rowTextColorReadback.m_tableRowTextColors[0].method == 0xC0u
        && rowTextColorReadback.m_tableRowTextColors[0].index == 256u
        && rowTextColorReadback.m_tableRowTextColors[1].method == 0xC1u
        && rowTextColorReadback.m_tableRowTextColors[1].index == 0u
        && rowTextColorReadback.m_tableRowTextColors[2].method == 0xC3u
        && rowTextColorReadback.m_tableRowTextColors[2].index == 63u
        && rowTextColorReadback.m_tableRowAlignmentOverrides
            == std::array<int, 3>{{1, 5, 9}}
        && cursorBit(rowTextColorInput) == rowTextColorBodyEndBit;
    t.expect(rowTextColorMatches,
             "AC1018 TABLE row CMC colors encode and read back before alignment values");
    if (rowTextColorMatches) {
        const std::int32_t sentinel = rowTextColorInput.getBitLong();
        t.expect(rowTextColorInput.isGood()
                     && sentinel == rowTextColorSentinel,
                 "AC1018 TABLE row CMC colors preserve the following body sentinel");

        const auto& ranges = rowTextColorReadback.m_content.m_subrecordRanges;
        const auto range = std::find_if(ranges.cbegin(), ranges.cend(),
            [](const DRW_DwgSubrecordRange& value) {
                return value.m_name == "r2007-table-overrides";
            });
        dwgBuffer wire(rowTextColorBody.data().data(),
                       rowTextColorBody.data().size());
        bool wireOrderMatches = range != ranges.cend()
            && setBitPosition(wire, range->m_startBit);
        const bool wireHasOverrides = wireOrderMatches && wire.getBit();
        const std::uint32_t wireFlags = wireOrderMatches
            ? static_cast<std::uint32_t>(wire.getBitLong()) : 0u;
        const std::uint16_t wireReservedColor = wireOrderMatches
            ? wire.getBitShort() : 1u;
        wireOrderMatches = wireOrderMatches && wireHasOverrides
            && wireFlags == 0x0001C0E0u && wireReservedColor == 0u;
        constexpr std::array<std::uint32_t, 3> packedColors = {{
            0xC0000000u, 0xC1000000u, 0xC300003Fu
        }};
        for (std::size_t i = 0u; i < packedColors.size(); ++i) {
            const std::uint16_t reservedColor = i == 0u
                ? 0u : wire.getBitShort();
            const std::int32_t packed = wire.getBitLong();
            const std::uint8_t colorFlags = wire.getRawChar8();
            wireOrderMatches = wireOrderMatches
                && reservedColor == 0u
                && packed == static_cast<std::int32_t>(packedColors[i])
                && colorFlags == 0u;
        }
        wireOrderMatches = wireOrderMatches
            && wire.getBitShort() == 1u && wire.getBitShort() == 5u
            && wire.getBitShort() == 9u
            && !wire.getBit() && !wire.getBit() && !wire.getBit()
            && wire.isGood()
            && cursorBit(wire) == range->m_startBit + range->m_bitSize;
        t.expect(wireOrderMatches,
                 "AC1018 TABLE emits title/header/data index CMC fields before row alignments");
    }

    TableDwgCodecProbe rowFillTable = makeEncodableAc1018Table();
    rowFillTable.m_tableOverrideFlags = 0x0001FF00u;
    rowFillTable.m_tableRowFillNone = {{true, false, true}};
    rowFillTable.m_tableRowFillColors[0].method = 0xC0u;
    rowFillTable.m_tableRowFillColors[0].index = 256u;
    rowFillTable.m_tableRowFillColors[1].method = 0xC1u;
    rowFillTable.m_tableRowFillColors[1].index = 0u;
    rowFillTable.m_tableRowFillColors[2].method = 0xC3u;
    rowFillTable.m_tableRowFillColors[2].index = 42u;
    rowFillTable.m_tableRowAlignmentOverrides = {{1, 5, 9}};
    dwgBufferW rowFillBody;
    dwgBufferW rowFillHandles;
    dwgBufferW rowFillTypePrefix;
    rowFillTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t rowFillObjectSizeBit = rowFillTypePrefix.bitCount();
    const bool rowFillEncoded = rowFillTable.encodeAsTableClass(
        DRW::AC1018, rowFillBody, rowFillHandles);
    const std::uint64_t rowFillBodyEndBit = rowFillBody.bitCount();
    constexpr std::int32_t rowFillSentinel = 0x51CAE283;
    rowFillBody.putBitLong(rowFillSentinel);
    rowFillBody.patchRawLong32AtBit(
        rowFillObjectSizeBit, static_cast<std::uint32_t>(rowFillBody.bitCount()));
    appendBits(rowFillBody, rowFillHandles);
    dwgBuffer rowFillInput(rowFillBody.data().data(), rowFillBody.data().size());
    TableDwgCodecProbe rowFillReadback;
    const bool rowFillRead = rowFillEncoded
        && rowFillReadback.parseDwg(DRW::AC1018, &rowFillInput);
    const bool rowFillMatches = rowFillRead && rowFillInput.isGood()
        && rowFillReadback.m_semanticContentComplete
        && rowFillReadback.m_tableOverrideFlags == 0x0001FF00u
        && rowFillReadback.m_tableRowFillNone
            == std::array<bool, 3>{{true, false, true}}
        && rowFillReadback.m_tableRowFillColors[0].method == 0xC0u
        && rowFillReadback.m_tableRowFillColors[0].index == 256u
        && rowFillReadback.m_tableRowFillColors[1].method == 0xC1u
        && rowFillReadback.m_tableRowFillColors[1].index == 0u
        && rowFillReadback.m_tableRowFillColors[2].method == 0xC3u
        && rowFillReadback.m_tableRowFillColors[2].index == 42u
        && rowFillReadback.m_tableRowAlignmentOverrides
            == std::array<int, 3>{{1, 5, 9}}
        && cursorBit(rowFillInput) == rowFillBodyEndBit;
    t.expect(rowFillMatches,
             "AC1018 TABLE row fill state and CMC values encode and read back");
    if (rowFillMatches) {
        const std::int32_t sentinel = rowFillInput.getBitLong();
        t.expect(rowFillInput.isGood() && sentinel == rowFillSentinel,
                 "AC1018 TABLE row fill overrides preserve the following sentinel");
        const auto& ranges = rowFillReadback.m_content.m_subrecordRanges;
        const auto range = std::find_if(ranges.cbegin(), ranges.cend(),
            [](const DRW_DwgSubrecordRange& value) {
                return value.m_name == "r2007-table-overrides";
            });
        dwgBuffer wire(rowFillBody.data().data(), rowFillBody.data().size());
        bool wireOrderMatches = range != ranges.cend()
            && setBitPosition(wire, range->m_startBit)
            && wire.getBit()
            && static_cast<std::uint32_t>(wire.getBitLong()) == 0x0001FF00u
            && wire.getBit() && !wire.getBit() && wire.getBit();
        constexpr std::array<std::uint32_t, 3> packedFillColors = {{
            0xC0000000u, 0xC1000000u, 0xC300002Au
        }};
        for (std::uint32_t packed : packedFillColors) {
            wireOrderMatches = wireOrderMatches && wire.getBitShort() == 0u
                && wire.getBitLong() == static_cast<std::int32_t>(packed)
                && wire.getRawChar8() == 0u;
        }
        wireOrderMatches = wireOrderMatches
            && wire.getBitShort() == 1u && wire.getBitShort() == 5u
            && wire.getBitShort() == 9u
            && !wire.getBit() && !wire.getBit() && !wire.getBit()
            && wire.isGood()
            && cursorBit(wire) == range->m_startBit + range->m_bitSize;
        t.expect(wireOrderMatches,
                 "AC1018 TABLE emits fill-none booleans then fill CMCs before row alignments");
    }

}

bool testR2007TableCellTypeReaderScalarAndCellVectors(
        TestContext& t, TableDwgCodecProbe& table) {
    if (!testAc1018TableScalarMaskVectors(t))
        return false;

    TableDwgCodecProbe textHeightTable = makeEncodableAc1018Table();
    DRW_TableCell& textHeightCell =
        textHeightTable.m_content.m_rows.front().m_cells.front();
    textHeightCell.m_overrideFlags = 0x00000020u;
    textHeightCell.m_textHeight = 2.75;
    dwgBufferW textHeightBody;
    dwgBufferW textHeightHandles;
    dwgBufferW textHeightTypePrefix;
    textHeightTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t textHeightObjectSizeBit =
        textHeightTypePrefix.bitCount();
    const bool textHeightEncoded = textHeightTable.encodeAsTableClass(
        DRW::AC1018, textHeightBody, textHeightHandles);
    const std::uint64_t textHeightBodyEndBit = textHeightBody.bitCount();
    constexpr std::int32_t textHeightSentinel = 0x51CA2020;
    textHeightBody.putBitLong(textHeightSentinel);
    textHeightBody.patchRawLong32AtBit(
        textHeightObjectSizeBit,
        static_cast<std::uint32_t>(textHeightBody.bitCount()));
    appendBits(textHeightBody, textHeightHandles);
    dwgBuffer textHeightInput(textHeightBody.data().data(),
                              textHeightBody.data().size());
    TableDwgCodecProbe textHeightReadback;
    const bool textHeightRead = textHeightEncoded
        && textHeightReadback.parseDwg(DRW::AC1018, &textHeightInput);
    const bool textHeightMatches = textHeightRead && textHeightInput.isGood()
        && textHeightReadback.m_semanticContentComplete
        && textHeightReadback.m_content.m_rows.front().m_cells.front()
            .m_overrideFlags == 0x20u
        && textHeightReadback.m_content.m_rows.front().m_cells.front()
            .m_textHeight == 2.75
        && cursorBit(textHeightInput) == textHeightBodyEndBit;
    t.expect(textHeightMatches,
             "AC1018 TABLE text-height cell override follows ODA field order and reads back exactly");
    if (textHeightMatches) {
        const std::int32_t sentinel = textHeightInput.getBitLong();
        t.expect(textHeightInput.isGood() && sentinel == textHeightSentinel,
                 "AC1018 TABLE text-height cell override preserves following body sentinel");
    }

    testAc1018TableRowStyleVectors(t);

    TableDwgCodecProbe tableBorderOverrides = makeEncodableAc1018Table();
    tableBorderOverrides.m_borderLineweightOverrideFlags = 0x00020001u;
    tableBorderOverrides.m_tableBorderLineweights[0] = 5;
    tableBorderOverrides.m_tableBorderLineweights[17] = -2;
    tableBorderOverrides.m_hasTableBorderLineweightOverrides[0] = true;
    tableBorderOverrides.m_hasTableBorderLineweightOverrides[17] = true;
    tableBorderOverrides.m_borderVisibilityOverrideFlags = 0x00010002u;
    tableBorderOverrides.m_tableBorderVisibilities[1] = 1;
    tableBorderOverrides.m_tableBorderVisibilities[16] = 0;
    tableBorderOverrides.m_hasTableBorderVisibilityOverrides[1] = true;
    tableBorderOverrides.m_hasTableBorderVisibilityOverrides[16] = true;
    dwgBufferW tableBorderBody;
    dwgBufferW tableBorderHandles;
    dwgBufferW tableBorderTypePrefix;
    tableBorderTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t tableBorderObjectSizeBit =
        tableBorderTypePrefix.bitCount();
    const bool tableBorderEncoded = tableBorderOverrides.encodeAsTableClass(
        DRW::AC1018, tableBorderBody, tableBorderHandles);
    const std::uint64_t tableBorderBodyEndBit = tableBorderBody.bitCount();
    constexpr std::int32_t tableBorderSentinel = 0x51CA0960;
    tableBorderBody.putBitLong(tableBorderSentinel);
    tableBorderBody.patchRawLong32AtBit(
        tableBorderObjectSizeBit,
        static_cast<std::uint32_t>(tableBorderBody.bitCount()));
    appendBits(tableBorderBody, tableBorderHandles);
    dwgBuffer tableBorderInput(tableBorderBody.data().data(),
                               tableBorderBody.data().size());
    TableDwgCodecProbe tableBorderReadback;
    const bool tableBorderRead = tableBorderEncoded
        && tableBorderReadback.parseDwg(DRW::AC1018, &tableBorderInput);
    const bool tableBorderMatches = tableBorderRead
        && tableBorderInput.isGood()
        && tableBorderReadback.m_semanticContentComplete
        && tableBorderReadback.m_borderLineweightOverrideFlags == 0x00020001u
        && tableBorderReadback.m_tableBorderLineweights[0] == 5
        && tableBorderReadback.m_tableBorderLineweights[17] == -2
        && tableBorderReadback.m_hasTableBorderLineweightOverrides[0]
        && tableBorderReadback.m_hasTableBorderLineweightOverrides[17]
        && tableBorderReadback.m_borderVisibilityOverrideFlags == 0x00010002u
        && tableBorderReadback.m_tableBorderVisibilities[1] == 1
        && tableBorderReadback.m_tableBorderVisibilities[16] == 0
        && tableBorderReadback.m_hasTableBorderVisibilityOverrides[1]
        && tableBorderReadback.m_hasTableBorderVisibilityOverrides[16]
        && cursorBit(tableBorderInput) == tableBorderBodyEndBit;
    t.expect(tableBorderMatches,
             "AC1018 TABLE border lineweight and visibility masks encode and read back");
    if (tableBorderMatches) {
        const std::int32_t sentinel = tableBorderInput.getBitLong();
        t.expect(tableBorderInput.isGood() && sentinel == tableBorderSentinel,
                 "AC1018 TABLE border masks preserve the following body sentinel");
        const auto& ranges = tableBorderReadback.m_content.m_subrecordRanges;
        const auto range = std::find_if(ranges.cbegin(), ranges.cend(),
            [](const DRW_DwgSubrecordRange& value) {
                return value.m_name == "r2007-table-overrides";
            });
        dwgBuffer wire(tableBorderBody.data().data(), tableBorderBody.data().size());
        bool wireOrderMatches = range != ranges.cend()
            && setBitPosition(wire, range->m_startBit)
            && !wire.getBit() // no table scalar overrides
            && !wire.getBit(); // no border color overrides
        wireOrderMatches = wireOrderMatches && wire.getBit()
            && static_cast<std::uint32_t>(wire.getBitLong()) == 0x00020001u
            && wire.getBitShort() == 5u
            && wire.getBitShort() == static_cast<std::uint16_t>(-2)
            && wire.getBit()
            && static_cast<std::uint32_t>(wire.getBitLong()) == 0x00010002u
            && wire.getBitShort() == 1u && wire.getBitShort() == 0u
            && wire.isGood()
            && cursorBit(wire) == range->m_startBit + range->m_bitSize;
        t.expect(wireOrderMatches,
                 "AC1018 TABLE emits sparse border values in mask order and preserves signed sentinels");
    }

    TableDwgCodecProbe tableBorderColors = makeEncodableAc1018Table();
    tableBorderColors.m_borderColorOverrideFlags = 0x00020081u;
    tableBorderColors.m_tableBorderColors[0].method = 0xC0u;
    tableBorderColors.m_tableBorderColors[0].index = 256u;
    tableBorderColors.m_tableBorderColors[7].method = 0xC1u;
    tableBorderColors.m_tableBorderColors[7].index = 0u;
    tableBorderColors.m_tableBorderColors[17].method = 0xC3u;
    tableBorderColors.m_tableBorderColors[17].index = 255u;
    dwgBufferW tableBorderColorBody;
    dwgBufferW tableBorderColorHandles;
    dwgBufferW tableBorderColorTypePrefix;
    tableBorderColorTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t tableBorderColorObjectSizeBit =
        tableBorderColorTypePrefix.bitCount();
    const bool tableBorderColorEncoded = tableBorderColors.encodeAsTableClass(
        DRW::AC1018, tableBorderColorBody, tableBorderColorHandles);
    const std::uint64_t tableBorderColorBodyEndBit =
        tableBorderColorBody.bitCount();
    constexpr std::int32_t tableBorderColorSentinel = 0x51CA0944;
    tableBorderColorBody.putBitLong(tableBorderColorSentinel);
    tableBorderColorBody.patchRawLong32AtBit(
        tableBorderColorObjectSizeBit,
        static_cast<std::uint32_t>(tableBorderColorBody.bitCount()));
    appendBits(tableBorderColorBody, tableBorderColorHandles);
    dwgBuffer tableBorderColorInput(tableBorderColorBody.data().data(),
                                    tableBorderColorBody.data().size());
    TableDwgCodecProbe tableBorderColorReadback;
    const bool tableBorderColorRead = tableBorderColorEncoded
        && tableBorderColorReadback.parseDwg(DRW::AC1018,
                                             &tableBorderColorInput);
    const bool tableBorderColorMatches = tableBorderColorRead
        && tableBorderColorInput.isGood()
        && tableBorderColorReadback.m_semanticContentComplete
        && tableBorderColorReadback.m_borderColorOverrideFlags == 0x00020081u
        && tableBorderColorReadback.m_tableBorderColors[0].method == 0xC0u
        && tableBorderColorReadback.m_tableBorderColors[0].index == 256u
        && tableBorderColorReadback.m_tableBorderColors[7].method == 0xC1u
        && tableBorderColorReadback.m_tableBorderColors[7].index == 0u
        && tableBorderColorReadback.m_tableBorderColors[17].method == 0xC3u
        && tableBorderColorReadback.m_tableBorderColors[17].index == 255u
        && cursorBit(tableBorderColorInput) == tableBorderColorBodyEndBit;
    t.expect(tableBorderColorMatches,
             "AC1018 TABLE sparse border index CMC colors encode and read back");
    if (tableBorderColorMatches) {
        const std::int32_t sentinel = tableBorderColorInput.getBitLong();
        t.expect(tableBorderColorInput.isGood()
                     && sentinel == tableBorderColorSentinel,
                 "AC1018 TABLE border CMC values preserve the following body sentinel");
        const auto& ranges =
            tableBorderColorReadback.m_content.m_subrecordRanges;
        const auto range = std::find_if(ranges.cbegin(), ranges.cend(),
            [](const DRW_DwgSubrecordRange& value) {
                return value.m_name == "r2007-table-overrides";
            });
        dwgBuffer wire(tableBorderColorBody.data().data(),
                       tableBorderColorBody.data().size());
        bool wireOrderMatches = range != ranges.cend()
            && setBitPosition(wire, range->m_startBit)
            && !wire.getBit() && wire.getBit()
            && static_cast<std::uint32_t>(wire.getBitLong()) == 0x00020081u;
        constexpr std::array<std::uint32_t, 3> packedBorderColors = {{
            0xC0000000u, 0xC1000000u, 0xC30000FFu
        }};
        for (std::uint32_t packed : packedBorderColors) {
            wireOrderMatches = wireOrderMatches && wire.getBitShort() == 0u
                && wire.getBitLong() == static_cast<std::int32_t>(packed)
                && wire.getRawChar8() == 0u;
        }
        wireOrderMatches = wireOrderMatches && !wire.getBit() && !wire.getBit()
            && wire.isGood()
            && cursorBit(wire) == range->m_startBit + range->m_bitSize;
        t.expect(wireOrderMatches,
                 "AC1018 TABLE emits sparse border CMC values in mask order");
    }

    TableDwgCodecProbe cellAlignmentTable = makeEncodableAc1018Table();
    DRW_TableCell& cellAlignmentCell =
        cellAlignmentTable.m_content.m_rows.front().m_cells.front();
    cellAlignmentCell.m_overrideFlags = 0x00000001u;
    cellAlignmentCell.m_textAlignment = 5;
    dwgBufferW cellAlignmentBody;
    dwgBufferW cellAlignmentHandles;
    dwgBufferW cellAlignmentTypePrefix;
    cellAlignmentTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t cellAlignmentObjectSizeBit =
        cellAlignmentTypePrefix.bitCount();
    const bool cellAlignmentEncoded = cellAlignmentTable.encodeAsTableClass(
        DRW::AC1018, cellAlignmentBody, cellAlignmentHandles);
    const std::uint64_t cellAlignmentBodyEndBit =
        cellAlignmentBody.bitCount();
    constexpr std::int32_t cellAlignmentSentinel = 0x51CA0001;
    cellAlignmentBody.putBitLong(cellAlignmentSentinel);
    cellAlignmentBody.patchRawLong32AtBit(
        cellAlignmentObjectSizeBit,
        static_cast<std::uint32_t>(cellAlignmentBody.bitCount()));
    appendBits(cellAlignmentBody, cellAlignmentHandles);
    dwgBuffer cellAlignmentInput(cellAlignmentBody.data().data(),
                                 cellAlignmentBody.data().size());
    TableDwgCodecProbe cellAlignmentReadback;
    const bool cellAlignmentRead = cellAlignmentEncoded
        && cellAlignmentReadback.parseDwg(DRW::AC1018, &cellAlignmentInput);
    const bool cellAlignmentMatches = cellAlignmentRead
        && cellAlignmentInput.isGood()
        && cellAlignmentReadback.m_semanticContentComplete
        && cellAlignmentReadback.m_content.m_rows.front().m_cells.front()
            .m_overrideFlags == 0x01u
        && cellAlignmentReadback.m_content.m_rows.front().m_cells.front()
            .m_textAlignment == 5
        && cursorBit(cellAlignmentInput) == cellAlignmentBodyEndBit;
    t.expect(cellAlignmentMatches,
             "AC1018 TABLE cell alignment raw-short override round-trips exactly");
    if (cellAlignmentMatches) {
        const std::int32_t sentinel = cellAlignmentInput.getBitLong();
        t.expect(cellAlignmentInput.isGood()
                     && sentinel == cellAlignmentSentinel,
                 "AC1018 TABLE cell alignment preserves following body sentinel");
    }

    TableDwgCodecProbe cellAppearanceTable = makeEncodableAc1018Table();
    DRW_TableCell& cellAppearanceCell =
        cellAppearanceTable.m_content.m_rows.front().m_cells.front();
    cellAppearanceCell.m_overrideFlags = 0x0000000Eu;
    cellAppearanceCell.m_backgroundEnabled = true;
    cellAppearanceCell.m_fillColorRgb = 256;
    cellAppearanceCell.m_textColorRgb = 13;
    dwgBufferW cellAppearanceBody;
    dwgBufferW cellAppearanceHandles;
    dwgBufferW cellAppearanceTypePrefix;
    cellAppearanceTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t cellAppearanceObjectSizeBit =
        cellAppearanceTypePrefix.bitCount();
    const bool cellAppearanceEncoded = cellAppearanceTable.encodeAsTableClass(
        DRW::AC1018, cellAppearanceBody, cellAppearanceHandles);
    const std::uint64_t cellAppearanceBodyEndBit =
        cellAppearanceBody.bitCount();
    constexpr std::int32_t cellAppearanceSentinel = 0x51CA000E;
    cellAppearanceBody.putBitLong(cellAppearanceSentinel);
    cellAppearanceBody.patchRawLong32AtBit(
        cellAppearanceObjectSizeBit,
        static_cast<std::uint32_t>(cellAppearanceBody.bitCount()));
    appendBits(cellAppearanceBody, cellAppearanceHandles);
    dwgBuffer cellAppearanceInput(cellAppearanceBody.data().data(),
                                  cellAppearanceBody.data().size());
    TableDwgCodecProbe cellAppearanceReadback;
    const bool cellAppearanceRead = cellAppearanceEncoded
        && cellAppearanceReadback.parseDwg(DRW::AC1018,
                                           &cellAppearanceInput);
    TableDwgCodecProbe cellAppearanceDisabledTable = cellAppearanceTable;
    cellAppearanceDisabledTable.m_content.m_rows.front().m_cells.front()
        .m_backgroundEnabled = false;
    dwgBufferW cellAppearanceDisabledBody;
    dwgBufferW cellAppearanceDisabledHandles;
    dwgBufferW cellAppearanceDisabledTypePrefix;
    cellAppearanceDisabledTypePrefix.putObjType(DRW::AC1018, 562u);
    const std::uint64_t cellAppearanceDisabledObjectSizeBit =
        cellAppearanceDisabledTypePrefix.bitCount();
    const bool cellAppearanceDisabledEncoded =
        cellAppearanceDisabledTable.encodeAsTableClass(
            DRW::AC1018, cellAppearanceDisabledBody,
            cellAppearanceDisabledHandles);
    const std::uint64_t cellAppearanceDisabledBodyEndBit =
        cellAppearanceDisabledBody.bitCount();
    cellAppearanceDisabledBody.putBitLong(cellAppearanceSentinel);
    cellAppearanceDisabledBody.patchRawLong32AtBit(
        cellAppearanceDisabledObjectSizeBit,
        static_cast<std::uint32_t>(
            cellAppearanceDisabledBody.bitCount()));
    appendBits(cellAppearanceDisabledBody, cellAppearanceDisabledHandles);
    dwgBuffer cellAppearanceDisabledInput(
        cellAppearanceDisabledBody.data().data(),
        cellAppearanceDisabledBody.data().size());
    TableDwgCodecProbe cellAppearanceDisabledReadback;
    const bool cellAppearanceDisabledRead = cellAppearanceDisabledEncoded
        && cellAppearanceDisabledReadback.parseDwg(
            DRW::AC1018, &cellAppearanceDisabledInput);
    const DRW_TableCell* cellAppearanceDisabledActual =
        cellAppearanceDisabledRead
            && !cellAppearanceDisabledReadback.m_content.m_rows.empty()
            && !cellAppearanceDisabledReadback.m_content.m_rows.front()
                .m_cells.empty()
        ? &cellAppearanceDisabledReadback.m_content.m_rows.front()
            .m_cells.front()
        : nullptr;
    const bool cellAppearanceDisabledMatches =
        cellAppearanceDisabledActual != nullptr
        && cellAppearanceDisabledInput.isGood()
        && cellAppearanceDisabledReadback.m_semanticContentComplete
        && cellAppearanceDisabledActual->m_overrideFlags == 0x0Eu
        && !cellAppearanceDisabledActual->m_backgroundEnabled
        && cursorBit(cellAppearanceDisabledInput)
            == cellAppearanceDisabledBodyEndBit;
    const auto cellAppearanceBitAt = [](const dwgBufferW& buffer,
                                        std::uint64_t bit) {
        return ((buffer.data()[static_cast<std::size_t>(bit / 8u)]
                 >> (7u - static_cast<unsigned>(bit & 7u))) & 1u) != 0u;
    };
    std::uint64_t cellAppearancePolarityBit = 0u;
    unsigned cellAppearanceDifferingBits = 0u;
    if (cellAppearanceEncoded && cellAppearanceDisabledEncoded
        && cellAppearanceBodyEndBit == cellAppearanceDisabledBodyEndBit) {
        for (std::uint64_t bit = 0u; bit < cellAppearanceBodyEndBit; ++bit) {
            if (cellAppearanceBitAt(cellAppearanceBody, bit)
                != cellAppearanceBitAt(cellAppearanceDisabledBody, bit)) {
                cellAppearancePolarityBit = bit;
                ++cellAppearanceDifferingBits;
            }
        }
    }
    const bool cellAppearanceWirePolarity =
        cellAppearanceDifferingBits == 1u
        && !cellAppearanceBitAt(cellAppearanceBody,
                                cellAppearancePolarityBit)
        && cellAppearanceBitAt(cellAppearanceDisabledBody,
                               cellAppearancePolarityBit);
    t.expect(cellAppearanceWirePolarity && cellAppearanceDisabledMatches,
             "AC1018 TABLE DWG stores fill-none opposite to DXF background-enabled state");
    if (cellAppearanceDisabledMatches) {
        const std::int32_t sentinel = cellAppearanceDisabledInput.getBitLong();
        t.expect(cellAppearanceDisabledInput.isGood()
                     && sentinel == cellAppearanceSentinel,
                 "AC1018 TABLE disabled background state preserves following sentinel");
    }
    const bool cellAppearanceMatches = cellAppearanceRead
        && cellAppearanceInput.isGood()
        && cellAppearanceReadback.m_semanticContentComplete
        && cursorBit(cellAppearanceInput) == cellAppearanceBodyEndBit
        && cellAppearanceReadback.m_content.m_rows.front().m_cells.front()
            .m_overrideFlags == 0x0Eu
        && cellAppearanceReadback.m_content.m_rows.front().m_cells.front()
            .m_backgroundEnabled
        && cellAppearanceReadback.m_content.m_rows.front().m_cells.front()
            .m_fillColorRgb == 256
        && cellAppearanceReadback.m_content.m_rows.front().m_cells.front()
            .m_textColorRgb == 13;
    t.expect(cellAppearanceMatches,
             "AC1018 TABLE cell fill state and indexed background/content colors round-trip");
    if (cellAppearanceMatches) {
        const std::int32_t sentinel = cellAppearanceInput.getBitLong();
        t.expect(cellAppearanceInput.isGood()
                     && sentinel == cellAppearanceSentinel,
                 "AC1018 TABLE cell appearance overrides preserve following body sentinel");
    }

    return true;
}
}
