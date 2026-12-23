namespace {
bool testAc1018AndAc1021TableBasicCells(
        TestContext& t, TableDwgCodecProbe& table) {
    R2007TableFrame ac1018VisibleTopBorderFrame;
    const bool ac1018VisibleTopBorderBuilt = makeR2007TableFrame(
        1, ac1018VisibleTopBorderFrame, TablePlacement{}, 0x00004460u,
        0u, DRW::AC1018, 0x01u, 0u, 1u);
    t.expect(ac1018VisibleTopBorderBuilt,
             "AC1018 TABLE explicitly visible top-border vector builds from scratch");
    if (!ac1018VisibleTopBorderBuilt)
        return false;
    dwgBuffer ac1018VisibleTopBorderInput(
        ac1018VisibleTopBorderFrame.bytes.data(),
        ac1018VisibleTopBorderFrame.bytes.size());
    const bool ac1018VisibleTopBorderRead = table.parseDwg(
        DRW::AC1018, &ac1018VisibleTopBorderInput);
    const DRW_TableCell* ac1018VisibleTopBorderCell =
        table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    t.expect(ac1018VisibleTopBorderRead
                 && table.m_semanticContentComplete
                 && ac1018VisibleTopBorderCell != nullptr
                 && ac1018VisibleTopBorderCell->m_borders[0].m_visible
                 && ac1018VisibleTopBorderCell->m_borders[0].m_hasDxfVisibility,
             "AC1018 TABLE preserves explicit visible state separately from the default");

    constexpr std::uint32_t ac1018AllCellBorderFlags = 0x0003FFE0u;
    R2007TableFrame ac1018AllEdgesFrame;
    const bool ac1018AllEdgesBuilt = makeR2007TableFrame(
        1, ac1018AllEdgesFrame, TablePlacement{},
        ac1018AllCellBorderFlags, 0u, DRW::AC1018, 0x0Fu);
    t.expect(ac1018AllEdgesBuilt,
             "AC1018 TABLE all-edge override vector builds from scratch");
    if (!ac1018AllEdgesBuilt)
        return false;
    dwgBuffer ac1018AllEdgesInput(ac1018AllEdgesFrame.bytes.data(),
                                  ac1018AllEdgesFrame.bytes.size());
    const bool ac1018AllEdgesRead = table.parseDwg(
        DRW::AC1018, &ac1018AllEdgesInput);
    const DRW_TableCell* ac1018AllEdgesCell =
        table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    bool ac1018AllEdgesMatch = ac1018AllEdgesRead
        && ac1018AllEdgesInput.isGood() && table.m_semanticContentComplete
        && ac1018AllEdgesCell != nullptr
        && ac1018AllEdgesCell->m_overrideFlags
            == ac1018AllCellBorderFlags
        && ac1018AllEdgesCell->m_edgeFlags == 0x0F
        && ac1018AllEdgesCell->m_textHeight == 4.0
        && cursorBit(ac1018AllEdgesInput)
            == ac1018AllEdgesFrame.tableDataEndBit;
    if (ac1018AllEdgesMatch) {
        for (std::size_t edge = 0u; edge < 4u; ++edge) {
            const DRW_TableBorder& border =
                ac1018AllEdgesCell->m_borders[edge];
            ac1018AllEdgesMatch = ac1018AllEdgesMatch
                && border.m_colorRgb == 63
                && border.m_lineWeight == 40 && border.m_visible
                && border.m_hasDxfVisibility;
        }
    }
    t.expect(ac1018AllEdgesMatch,
             "AC1018 TABLE maps text height and all four ODA cell-edge color/weight/visibility fields in wire order");
    if (ac1018AllEdgesRead) {
        const std::int32_t sentinel = ac1018AllEdgesInput.getBitLong();
        t.expect(ac1018AllEdgesInput.isGood()
                     && sentinel == kTablePlacementTailSentinel,
                 "AC1018 TABLE all-edge decoder leaves the next body field aligned");
    }

    R2007TableFrame ac1018VirtualTopBorderFrame;
    const bool ac1018VirtualTopBorderBuilt = makeR2007TableFrame(
        1, ac1018VirtualTopBorderFrame, TablePlacement{}, 0x00004460u,
        0u, DRW::AC1018, 0x01u, 0x01u, 1u);
    t.expect(ac1018VirtualTopBorderBuilt,
             "AC1018 TABLE virtual-edge top-border vector builds from scratch");
    if (!ac1018VirtualTopBorderBuilt)
        return false;
    dwgBuffer ac1018VirtualTopBorderInput(
        ac1018VirtualTopBorderFrame.bytes.data(),
        ac1018VirtualTopBorderFrame.bytes.size());
    const bool ac1018VirtualTopBorderRead = table.parseDwg(
        DRW::AC1018, &ac1018VirtualTopBorderInput);
    const DRW_TableCell* ac1018VirtualTopBorderCell =
        table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    t.expect(ac1018VirtualTopBorderRead
                 && ac1018VirtualTopBorderInput.isGood()
                 && !table.m_semanticContentComplete
                 && ac1018VirtualTopBorderCell != nullptr
                 && ac1018VirtualTopBorderCell->m_virtualEdgeFlags == 0x01
                 && cursorBit(ac1018VirtualTopBorderInput)
                     == ac1018VirtualTopBorderFrame.tableDataEndBit,
             "AC1018 TABLE virtual top edge remains readable but incomplete");

    R2007TableFrame textFrame;
    const bool textBuilt = makeR2007TableFrame(1, textFrame);
    t.expect(textBuilt, "AC1021 TABLE text-cell vector builds from scratch");
    if (!textBuilt)
        return false;
    dwgBuffer textInput(textFrame.bytes.data(), textFrame.bytes.size());
    const bool textRead = table.parseDwg(DRW::AC1021, &textInput);
    const DRW_TableCell* textCell = table.m_content.m_rows.size() == 1u
        && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    t.expect(textRead && textInput.isGood() && table.m_semanticContentComplete
                 && textCell != nullptr && textCell->m_type == 1
                 && textCell->m_contents.size() == 1u
                 && textCell->m_contents.front().m_value.m_value.i_val() == 42
                 && cursorBit(textInput) == textFrame.tableDataEndBit,
             "known AC1021 TABLE text cell parses completely after same-object unknown-cell refusal");

    R2007TableFrame oversizedFrame;
    const bool oversizedBuilt = makeR2007TableFrame(
        1u, oversizedFrame, TablePlacement{}, 0u, 0u, DRW::AC1021,
        0u, 0u, 1u, DRW::DwgHardPointer, 0u, 0u, 0u, 5u, false,
        false, 1, 1, 0u, 0u, DRW::DwgHardPointer, 0u, 0u,
        DRW::DwgSoftPointer, DRW::DwgHardPointer, DRW::DwgHardPointer, true);
    t.expect(oversizedBuilt, "AC1021 TABLE oversized cell string vector builds");
    if (!oversizedBuilt)
        return false;
    dwgBuffer oversizedInput(oversizedFrame.bytes.data(), oversizedFrame.bytes.size());
    const bool oversizedRead = table.parseDwg(DRW::AC1021, &oversizedInput);
    t.expect(oversizedRead && oversizedInput.isGood() && table.m_hasSemanticContent
                 && !table.m_semanticContentComplete && table.blockRecH.ref == 0xA600u
                 && table.m_tableStyleHandle == 0xA700u
                 && table.m_content.m_rows.size() == 1u
                 && table.m_content.m_rows.front().m_cells.size() == 1u
                 && table.m_content.m_rows.front().m_cells.front().m_contents.empty(),
             "AC1021 TABLE preserves its shell when an optional cell string cannot be read");
    dwgBuffer afterOversizedInput(textFrame.bytes.data(), textFrame.bytes.size());
    const bool afterOversizedRead = table.parseDwg(DRW::AC1021, &afterOversizedInput);
    t.expect(afterOversizedRead && afterOversizedInput.isGood()
                 && table.m_semanticContentComplete,
             "AC1021 TABLE accepts a valid same-object retry after an incomplete cell");

    R2007TableFrame ac1021BitShortAlignmentFrame;
    const bool ac1021BitShortAlignmentBuilt = makeR2007TableFrame(
        1u, ac1021BitShortAlignmentFrame, TablePlacement{}, 0x00000001u,
        0u, DRW::AC1021, 0u, 0u, 1u, DRW::DwgHardPointer,
        0u, 0u, 0u, 6u, true);
    t.expect(ac1021BitShortAlignmentBuilt,
             "AC1021 TABLE BitShort alignment candidate vector builds from scratch");
    if (!ac1021BitShortAlignmentBuilt)
        return false;
    dwgBuffer ac1021BitShortAlignmentInput(
        ac1021BitShortAlignmentFrame.bytes.data(),
        ac1021BitShortAlignmentFrame.bytes.size());
    const bool ac1021BitShortAlignmentRead = table.parseDwg(
        DRW::AC1021, &ac1021BitShortAlignmentInput);
    const DRW_TableCell* ac1021BitShortAlignmentCell =
        table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    t.expect(ac1021BitShortAlignmentRead
                 && ac1021BitShortAlignmentInput.isGood()
                 && table.m_semanticContentComplete
                 && ac1021BitShortAlignmentCell != nullptr
                 && ac1021BitShortAlignmentCell->m_textAlignment == 6
                 && cursorBit(ac1021BitShortAlignmentInput)
                     == ac1021BitShortAlignmentFrame.tableDataEndBit,
             "classified AutoCAD 2007 AC1021 TABLE BitShort alignment retains values and following-cell boundaries");

    const std::size_t ac1021BodyOnlyBytes = static_cast<std::size_t>(
        (ac1021BitShortAlignmentFrame.tableDataEndBit + 7u) / 8u);
    dwgBuffer ac1021TruncatedInput(
        ac1021BitShortAlignmentFrame.bytes.data(), ac1021BodyOnlyBytes);
    const bool ac1021TruncatedRead = table.parseDwg(
        DRW::AC1021, &ac1021TruncatedInput);
    const bool ac1021FailureReset = !table.m_hasSemanticContent
        && !table.m_semanticContentComplete
        && table.m_content.m_rows.empty()
        && table.m_content.m_columns.empty()
        && table.blockRecH.ref == 0u;
    dwgBuffer ac1021CorrectedRetryInput(
        ac1021BitShortAlignmentFrame.bytes.data(),
        ac1021BitShortAlignmentFrame.bytes.size());
    const bool ac1021CorrectedRetryRead = table.parseDwg(
        DRW::AC1021, &ac1021CorrectedRetryInput);
    const DRW_TableCell* ac1021CorrectedRetryCell =
        table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    t.expect(!ac1021TruncatedRead && !ac1021TruncatedInput.isGood()
                 && ac1021FailureReset && ac1021CorrectedRetryRead
                 && ac1021CorrectedRetryInput.isGood()
                 && table.m_semanticContentComplete
                 && ac1021CorrectedRetryCell != nullptr
                 && ac1021CorrectedRetryCell->m_textAlignment == 6
                 && cursorBit(ac1021CorrectedRetryInput)
                     == ac1021BitShortAlignmentFrame.tableDataEndBit,
             "AC1021 TABLE rejects an input truncated before its trailing streams, resets semantic state, and accepts a corrected same-object retry");

    R2007TableFrame blockFrame;
    const bool blockBuilt = makeR2007TableFrame(2, blockFrame);
    t.expect(blockBuilt, "AC1021 TABLE block-cell vector builds from scratch");
    if (!blockBuilt)
        return false;
    dwgBuffer blockInput(blockFrame.bytes.data(), blockFrame.bytes.size());
    const bool blockRead = table.parseDwg(DRW::AC1021, &blockInput);
    const DRW_TableCell* blockCell = table.m_content.m_rows.size() == 1u
        && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    t.expect(blockRead && blockInput.isGood() && table.m_semanticContentComplete
                 && blockCell != nullptr && blockCell->m_type == 2
                 && blockCell->m_blockHandle == 0xA800u
                 && blockCell->m_contents.size() == 2u
                 && cursorBit(blockInput) == blockFrame.tableDataEndBit,
             "known AC1021 TABLE block cell remains supported after generated read");

    return true;
}

void testAc1021TableReferenceRoleVectors(TestContext& t) {
    const auto buildAc1021ValueAndStyleHandleFrame = [](
            R2007TableFrame& frame, std::uint8_t valueHandleRole) {
        return makeR2007TableFrame(
            1u, frame, TablePlacement{}, 0x00000010u, 0u, DRW::AC1021,
            0u, 0u, 1u, DRW::DwgHardPointer, 0u, 0u, 0u, 5u, false,
            false, 1, 1, 0u, 0xA800u, valueHandleRole, 0xA900u);
    };
    R2007TableFrame wrongValueHandleRoleFrame;
    R2007TableFrame correctValueAndStyleHandlesFrame;
    const bool wrongValueHandleRoleBuilt =
        buildAc1021ValueAndStyleHandleFrame(
            wrongValueHandleRoleFrame, DRW::DwgSoftPointer);
    const bool correctValueAndStyleHandlesBuilt =
        buildAc1021ValueAndStyleHandleFrame(
            correctValueAndStyleHandlesFrame, DRW::DwgHardPointer);
    bool wrongValueHandleRoleRead = false;
    bool wrongValueHandleRoleFallback = false;
    bool correctedValueAndStyleHandlesRead = false;
    bool valueAndStyleHandlesMatch = false;
    if (wrongValueHandleRoleBuilt && correctValueAndStyleHandlesBuilt) {
        TableDwgCodecProbe valueHandleRoleTable;
        dwgBuffer wrongValueHandleRoleInput(
            wrongValueHandleRoleFrame.bytes.data(),
            wrongValueHandleRoleFrame.bytes.size());
        wrongValueHandleRoleRead = valueHandleRoleTable.parseDwg(
            DRW::AC1021, &wrongValueHandleRoleInput);
        const DRW_TableCell* wrongRoleFallbackCell =
            valueHandleRoleTable.m_content.m_rows.size() == 1u
                && valueHandleRoleTable.m_content.m_rows.front()
                       .m_cells.size() == 1u
            ? &valueHandleRoleTable.m_content.m_rows.front().m_cells.front()
            : nullptr;
        wrongValueHandleRoleFallback = wrongValueHandleRoleRead
            && wrongValueHandleRoleInput.isGood()
            && valueHandleRoleTable.m_hasSemanticContent
            && !valueHandleRoleTable.m_semanticContentComplete
            && wrongRoleFallbackCell != nullptr
            && wrongRoleFallbackCell->m_valueHandle == 0u;
        dwgBuffer correctedValueAndStyleHandlesInput(
            correctValueAndStyleHandlesFrame.bytes.data(),
            correctValueAndStyleHandlesFrame.bytes.size());
        correctedValueAndStyleHandlesRead = valueHandleRoleTable.parseDwg(
            DRW::AC1021, &correctedValueAndStyleHandlesInput);
        const DRW_TableCell* valueAndStyleCell =
            valueHandleRoleTable.m_content.m_rows.size() == 1u
                && valueHandleRoleTable.m_content.m_rows.front()
                       .m_cells.size() == 1u
            ? &valueHandleRoleTable.m_content.m_rows.front().m_cells.front()
            : nullptr;
        valueAndStyleHandlesMatch = correctedValueAndStyleHandlesRead
            && correctedValueAndStyleHandlesInput.isGood()
            && valueHandleRoleTable.m_semanticContentComplete
            && valueAndStyleCell != nullptr
            && valueAndStyleCell->m_valueHandle == 0xA800u
            && valueAndStyleCell->m_textStyleHandle == 0u
            && valueAndStyleCell->m_textStyleOverrideHandle == 0xA900u
            && cursorBit(correctedValueAndStyleHandlesInput)
                == correctValueAndStyleHandlesFrame.tableDataEndBit;
    }
    t.expect(wrongValueHandleRoleBuilt && correctValueAndStyleHandlesBuilt,
             "AC1021 TABLE value/style handle role vectors build from scratch");
    t.expect(wrongValueHandleRoleFallback,
             "AC1021 TABLE keeps the entity readable but withholds typed cell semantics for a soft-pointer value handle");
    t.expect(valueAndStyleHandlesMatch,
             "AC1021 TABLE keeps its FIELD/value handle distinct from the text-style override on corrected retry");

    const auto buildAc1021BlockAttributeFrame = [](
            R2007TableFrame& frame, std::uint8_t attributeHandleRole) {
        return makeR2007TableFrame(
            2u, frame, TablePlacement{}, 0u, 0u, DRW::AC1021,
            0u, 0u, 1u, DRW::DwgHardPointer, 0u, 0u, 0u, 5u, false,
            false, 1, 1, 0u, 0u, DRW::DwgHardPointer, 0u, 0xA900u,
            attributeHandleRole);
    };
    R2007TableFrame wrongAttributeHandleRoleFrame;
    R2007TableFrame correctAttributeHandleRoleFrame;
    const bool wrongAttributeHandleRoleBuilt =
        buildAc1021BlockAttributeFrame(
            wrongAttributeHandleRoleFrame, DRW::DwgHardPointer);
    const bool correctAttributeHandleRoleBuilt =
        buildAc1021BlockAttributeFrame(
            correctAttributeHandleRoleFrame, DRW::DwgSoftPointer);
    bool wrongAttributeHandleFallback = false;
    bool correctedAttributeHandleMatch = false;
    if (wrongAttributeHandleRoleBuilt && correctAttributeHandleRoleBuilt) {
        TableDwgCodecProbe attributeRoleTable;
        dwgBuffer wrongAttributeHandleInput(
            wrongAttributeHandleRoleFrame.bytes.data(),
            wrongAttributeHandleRoleFrame.bytes.size());
        const bool wrongAttributeHandleRead = attributeRoleTable.parseDwg(
            DRW::AC1021, &wrongAttributeHandleInput);
        const DRW_TableCell* wrongAttributeFallbackCell =
            attributeRoleTable.m_content.m_rows.size() == 1u
                && attributeRoleTable.m_content.m_rows.front()
                       .m_cells.size() == 1u
            ? &attributeRoleTable.m_content.m_rows.front().m_cells.front()
            : nullptr;
        wrongAttributeHandleFallback = wrongAttributeHandleRead
            && wrongAttributeHandleInput.isGood()
            && attributeRoleTable.m_hasSemanticContent
            && !attributeRoleTable.m_semanticContentComplete
            && wrongAttributeFallbackCell != nullptr
            && wrongAttributeFallbackCell->m_attributes.empty();

        dwgBuffer correctedAttributeHandleInput(
            correctAttributeHandleRoleFrame.bytes.data(),
            correctAttributeHandleRoleFrame.bytes.size());
        const bool correctedAttributeHandleRead = attributeRoleTable.parseDwg(
            DRW::AC1021, &correctedAttributeHandleInput);
        const DRW_TableCell* correctedBlockAttributeCell =
            attributeRoleTable.m_content.m_rows.size() == 1u
                && attributeRoleTable.m_content.m_rows.front()
                       .m_cells.size() == 1u
            ? &attributeRoleTable.m_content.m_rows.front().m_cells.front()
            : nullptr;
        correctedAttributeHandleMatch = correctedAttributeHandleRead
            && correctedAttributeHandleInput.isGood()
            && attributeRoleTable.m_semanticContentComplete
            && correctedBlockAttributeCell != nullptr
            && correctedBlockAttributeCell->m_attributes.size() == 1u
            && correctedBlockAttributeCell->m_attributes.front()
                   .m_attdefHandle == 0xA900u
            && correctedBlockAttributeCell->m_attributes.front().m_index == 0
            && correctedBlockAttributeCell->m_attributes.front().m_text
                   == "generated block attribute"
            && cursorBit(correctedAttributeHandleInput)
                == correctAttributeHandleRoleFrame.tableDataEndBit;
    }
    t.expect(wrongAttributeHandleRoleBuilt && correctAttributeHandleRoleBuilt,
             "AC1021 TABLE block-attribute role vectors build from scratch");
    t.expect(wrongAttributeHandleFallback,
             "AC1021 TABLE keeps the entity readable but withholds block-attribute semantics for a hard-pointer ATTDEF handle");
    t.expect(correctedAttributeHandleMatch,
             "AC1021 TABLE accepts the soft-pointer ATTDEF handle and its bounded string on corrected same-object retry");

    const auto buildAc1021BaseReferenceFrame = [](
            R2007TableFrame& frame, std::uint8_t blockRecordRole,
            std::uint8_t tableStyleRole) {
        return makeR2007TableFrame(
            1u, frame, TablePlacement{}, 0u, 0u, DRW::AC1021,
            0u, 0u, 1u, DRW::DwgHardPointer, 0u, 0u, 0u, 5u, false,
            false, 1, 1, 0u, 0u, DRW::DwgHardPointer, 0u, 0u,
            DRW::DwgSoftPointer, blockRecordRole, tableStyleRole);
    };
    R2007TableFrame wrongBlockRecordRoleFrame;
    R2007TableFrame wrongTableStyleRoleFrame;
    R2007TableFrame correctBaseReferenceFrame;
    const bool wrongBlockRecordRoleBuilt = buildAc1021BaseReferenceFrame(
        wrongBlockRecordRoleFrame, DRW::DwgSoftPointer,
        DRW::DwgHardPointer);
    const bool wrongTableStyleRoleBuilt = buildAc1021BaseReferenceFrame(
        wrongTableStyleRoleFrame, DRW::DwgHardPointer,
        DRW::DwgSoftPointer);
    const bool correctBaseReferenceBuilt = buildAc1021BaseReferenceFrame(
        correctBaseReferenceFrame, DRW::DwgHardPointer,
        DRW::DwgHardPointer);
    bool wrongBlockRecordRoleReset = false;
    bool wrongTableStyleRoleReset = false;
    bool correctedBaseReferencesMatch = false;
    if (wrongBlockRecordRoleBuilt && wrongTableStyleRoleBuilt
        && correctBaseReferenceBuilt) {
        TableDwgCodecProbe baseReferenceTable;
        dwgBuffer wrongBlockRecordRoleInput(
            wrongBlockRecordRoleFrame.bytes.data(),
            wrongBlockRecordRoleFrame.bytes.size());
        const bool wrongBlockRecordRead = baseReferenceTable.parseDwg(
            DRW::AC1021, &wrongBlockRecordRoleInput);
        wrongBlockRecordRoleReset = !wrongBlockRecordRead
            && !wrongBlockRecordRoleInput.isGood()
            && !baseReferenceTable.m_hasSemanticContent
            && baseReferenceTable.m_content.m_rows.empty()
            && baseReferenceTable.blockRecH.ref == 0u;

        dwgBuffer wrongTableStyleRoleInput(
            wrongTableStyleRoleFrame.bytes.data(),
            wrongTableStyleRoleFrame.bytes.size());
        const bool wrongTableStyleRead = baseReferenceTable.parseDwg(
            DRW::AC1021, &wrongTableStyleRoleInput);
        wrongTableStyleRoleReset = !wrongTableStyleRead
            && !wrongTableStyleRoleInput.isGood()
            && !baseReferenceTable.m_hasSemanticContent
            && baseReferenceTable.m_content.m_rows.empty()
            && baseReferenceTable.blockRecH.ref == 0u;

        dwgBuffer correctedBaseReferenceInput(
            correctBaseReferenceFrame.bytes.data(),
            correctBaseReferenceFrame.bytes.size());
        const bool correctedBaseReferenceRead = baseReferenceTable.parseDwg(
            DRW::AC1021, &correctedBaseReferenceInput);
        correctedBaseReferencesMatch = correctedBaseReferenceRead
            && correctedBaseReferenceInput.isGood()
            && baseReferenceTable.m_semanticContentComplete
            && baseReferenceTable.blockRecH.ref == 0xA600u
            && baseReferenceTable.m_tableStyleHandle == 0xA700u
            && cursorBit(correctedBaseReferenceInput)
                == correctBaseReferenceFrame.tableDataEndBit;
    }
    t.expect(wrongBlockRecordRoleBuilt && wrongTableStyleRoleBuilt
                 && correctBaseReferenceBuilt,
             "AC1021 TABLE BlockRecord/TableStyle handle-role vectors build from scratch");
    t.expect(wrongBlockRecordRoleReset,
             "AC1021 TABLE rejects a non-hard-pointer BlockRecord handle atomically");
    t.expect(wrongTableStyleRoleReset,
             "AC1021 TABLE rejects a non-hard-pointer TABLESTYLE handle atomically");
    t.expect(correctedBaseReferencesMatch,
             "AC1021 TABLE accepts corrected BlockRecord/TABLESTYLE hard pointers on same-object retry");

}

bool testR2007TableCellTypeReaderAc1021Vectors(
        TestContext& t, TableDwgCodecProbe& table) {
    if (!testAc1018AndAc1021TableBasicCells(t, table))
        return false;
    testAc1021TableReferenceRoleVectors(t);

    R2007TableFrame cellColorOverrideFrame;
    const bool cellColorOverrideBuilt = makeR2007TableFrame(
        1, cellColorOverrideFrame, TablePlacement{}, 0x00000004u);
    t.expect(cellColorOverrideBuilt,
             "AC1021 TABLE cell-color-override vector builds from scratch");
    if (!cellColorOverrideBuilt)
        return false;
    dwgBuffer cellColorOverrideInput(cellColorOverrideFrame.bytes.data(),
                                     cellColorOverrideFrame.bytes.size());
    const bool cellColorOverrideRead = table.parseDwg(
        DRW::AC1021, &cellColorOverrideInput);
    const DRW_TableCell* cellColorOverrideCell =
        table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    t.expect(cellColorOverrideRead && cellColorOverrideInput.isGood()
                 && table.m_hasSemanticContent
                 && table.m_semanticContentComplete
                 && cellColorOverrideCell != nullptr
                 && cellColorOverrideCell->m_overrideFlags == 0x00000004u
                 && cellColorOverrideCell->m_fillColorRgb == 256
                 && cursorBit(cellColorOverrideInput)
                     == cellColorOverrideFrame.tableDataEndBit,
             "profile-qualified AC1021 TABLE cell ByLayer CMC override is retained with complete semantics");

    R2007TableFrame tableColorOverrideFrame;
    const bool tableColorOverrideBuilt = makeR2007TableFrame(
        1, tableColorOverrideFrame, TablePlacement{}, 0u, 0x00000020u);
    t.expect(tableColorOverrideBuilt,
             "AC1021 TABLE title-row-color-override vector builds from scratch");
    if (!tableColorOverrideBuilt)
        return false;
    dwgBuffer tableColorOverrideInput(tableColorOverrideFrame.bytes.data(),
                                      tableColorOverrideFrame.bytes.size());
    const bool tableColorOverrideRead = table.parseDwg(
        DRW::AC1021, &tableColorOverrideInput);
    t.expect(tableColorOverrideRead && tableColorOverrideInput.isGood()
                 && table.m_hasSemanticContent
                 && table.m_semanticContentComplete
                 && table.m_tableOverrideFlags == 0x00000020u
                 && table.m_tableRowTextColors[0].method == 0xC0u
                 && cursorBit(tableColorOverrideInput)
                     == tableColorOverrideFrame.tableDataEndBit,
             "AC1021 TABLE-level ByLayer CMC override is retained with complete typed semantics");

    R2007TableFrame tableScalarOverridesFrame;
    const bool tableScalarOverridesBuilt = makeR2007TableFrame(
        1, tableScalarOverridesFrame, TablePlacement{}, 0u, 0x0000001Fu);
    t.expect(tableScalarOverridesBuilt,
             "AC1021 TABLE scalar-override vector builds from scratch");
    if (!tableScalarOverridesBuilt)
        return false;
    dwgBuffer tableScalarOverridesInput(tableScalarOverridesFrame.bytes.data(),
                                       tableScalarOverridesFrame.bytes.size());
    const bool tableScalarOverridesRead = table.parseDwg(
        DRW::AC1021, &tableScalarOverridesInput);
    t.expect(tableScalarOverridesRead && tableScalarOverridesInput.isGood()
                 && table.m_hasSemanticContent
                 && table.m_semanticContentComplete
                 && table.m_tableOverrideFlags == 0x0000001Fu
                 && table.m_titleSuppressed && table.m_headerSuppressed
                 && table.m_flowDirection == 1
                 && table.m_horizontalCellMargin == 1.25
                 && table.m_verticalCellMargin == 2.5
                 && cursorBit(tableScalarOverridesInput)
                     == tableScalarOverridesFrame.tableDataEndBit,
             "AC1021 TABLE retains the ODA title/header/flow/margin override fields and preserves the following body boundary");
    if (tableScalarOverridesRead) {
        const std::int32_t sentinel = tableScalarOverridesInput.getBitLong();
        t.expect(tableScalarOverridesInput.isGood()
                     && sentinel == kTablePlacementTailSentinel,
                 "AC1021 TABLE scalar-override decoder leaves the following field aligned");
    }

    R2007TableFrame tableRowHeightOverridesFrame;
    const bool tableRowHeightOverridesBuilt = makeR2007TableFrame(
        1, tableRowHeightOverridesFrame, TablePlacement{}, 0u,
        0x007FFFFFu, DRW::AC1021, 0u, 0u, 1u, DRW::DwgHardPointer,
        0x00020001u, 0x00010002u, 0x00008004u);
    t.expect(tableRowHeightOverridesBuilt,
             "AC1021 TABLE row-height-override vector builds from scratch");
    if (!tableRowHeightOverridesBuilt)
        return false;
    dwgBuffer tableRowHeightOverridesInput(
        tableRowHeightOverridesFrame.bytes.data(),
        tableRowHeightOverridesFrame.bytes.size());
    const bool tableRowHeightOverridesRead = table.parseDwg(
        DRW::AC1021, &tableRowHeightOverridesInput);
    t.expect(tableRowHeightOverridesRead && tableRowHeightOverridesInput.isGood()
                 && table.m_tableOverrideFlags == 0x007FFFFFu
                 && table.m_tableRowHeightOverrides
                     == std::array<double, 3>{{3.5, 4.5, 5.5}}
                 && table.m_tableRowAlignmentOverrides
                     == std::array<int, 3>{{2, 5, 8}}
                 && table.m_tableRowTextStyleHandles
                     == std::array<std::uint32_t, 3>{{0xA900u, 0xAA00u, 0xAB00u}}
                 && table.m_tableRowTextColors[0].method == 0xC0u
                 && table.m_tableRowTextColors[1].method == 0xC0u
                 && table.m_tableRowTextColors[2].method == 0xC0u
                 && table.m_tableRowFillNone
                     == std::array<bool, 3>{{true, false, true}}
                 && table.m_tableRowFillColors[0].method == 0xC0u
                 && table.m_tableRowFillColors[1].method == 0xC0u
                 && table.m_tableRowFillColors[2].method == 0xC0u
                 && table.m_borderColorOverrideFlags == 0x00020001u
                 && table.m_tableBorderColors[0].method == 0xC0u
                 && table.m_tableBorderColors[17].method == 0xC0u
                 && table.m_borderLineweightOverrideFlags == 0x00010002u
                 && table.m_tableBorderLineweights[1] == 6
                 && table.m_tableBorderLineweights[16] == 21
                 && table.m_hasTableBorderLineweightOverrides[1]
                 && table.m_hasTableBorderLineweightOverrides[16]
                 && table.m_borderVisibilityOverrideFlags == 0x00008004u
                 && table.m_tableBorderVisibilities[2] == 1
                 && table.m_tableBorderVisibilities[15] == 0
                 && table.m_hasTableBorderVisibilityOverrides[2]
                 && table.m_hasTableBorderVisibilityOverrides[15]
                 && !table.m_semanticContentComplete
                 && cursorBit(tableRowHeightOverridesInput)
                     == tableRowHeightOverridesFrame.tableDataEndBit,
             "AC1021 TABLE retains ODA row color/fill/height/alignment/text-style overrides while keeping output semantics gated");
    if (tableRowHeightOverridesRead) {
        const std::int32_t sentinel = tableRowHeightOverridesInput.getBitLong();
        t.expect(tableRowHeightOverridesInput.isGood()
                     && sentinel == kTablePlacementTailSentinel,
                 "AC1021 TABLE row-height overrides leave the following field aligned");
    }

    constexpr std::array<std::uint32_t, 3> rowStyleFlags = {{
        0x00020000u, 0x00040000u, 0x00080000u
    }};
    constexpr std::array<std::uint32_t, 3> rowStyleHandles = {{
        0xA900u, 0xAA00u, 0xAB00u
    }};
    bool rowStyleRoleMatrixPasses = true;
    for (std::size_t index = 0u; index < rowStyleFlags.size(); ++index) {
        R2007TableFrame wrongRowStyleRoleFrame;
        R2007TableFrame correctedRowStyleRoleFrame;
        const bool wrongBuilt = makeR2007TableFrame(
            1u, wrongRowStyleRoleFrame, TablePlacement{}, 0u,
            rowStyleFlags[index], DRW::AC1021, 0u, 0u, 1u,
            DRW::DwgSoftPointer);
        const bool correctedBuilt = makeR2007TableFrame(
            1u, correctedRowStyleRoleFrame, TablePlacement{}, 0u,
            rowStyleFlags[index], DRW::AC1021, 0u, 0u, 1u,
            DRW::DwgHardPointer);
        if (!wrongBuilt || !correctedBuilt) {
            rowStyleRoleMatrixPasses = false;
            continue;
        }
        dwgBuffer wrongRoleInput(wrongRowStyleRoleFrame.bytes.data(),
                                 wrongRowStyleRoleFrame.bytes.size());
        const bool wrongRoleRead = table.parseDwg(
            DRW::AC1021, &wrongRoleInput);
        const bool wrongRoleWithheld = wrongRoleRead && wrongRoleInput.isGood()
            && table.m_hasSemanticContent && !table.m_semanticContentComplete
            && table.m_tableRowTextStyleHandles[index] == 0u;

        dwgBuffer correctedRoleInput(correctedRowStyleRoleFrame.bytes.data(),
                                     correctedRowStyleRoleFrame.bytes.size());
        const bool correctedRoleRead = table.parseDwg(
            DRW::AC1021, &correctedRoleInput);
        const bool correctedRoleRetained = correctedRoleRead
            && correctedRoleInput.isGood() && table.m_semanticContentComplete
            && table.m_tableRowTextStyleHandles[index] == rowStyleHandles[index]
            && cursorBit(correctedRoleInput)
                == correctedRowStyleRoleFrame.tableDataEndBit;
        rowStyleRoleMatrixPasses = rowStyleRoleMatrixPasses
            && wrongRoleWithheld && correctedRoleRetained;
    }
    t.expect(rowStyleRoleMatrixPasses,
             "AC1021 TABLE title/header/data row-style handles require hard-pointer roles and recover on corrected same-object retry");

    R2007TableFrame secondUnknownFrame;
    const bool secondUnknownBuilt = makeR2007TableFrame(92, secondUnknownFrame);
    t.expect(secondUnknownBuilt,
             "AC1021 TABLE observed type-92 unknown-cell vector builds from scratch");
    if (!secondUnknownBuilt)
        return false;
    dwgBuffer secondUnknownInput(secondUnknownFrame.bytes.data(),
                                 secondUnknownFrame.bytes.size());
    const bool secondUnknownRead = table.parseDwg(DRW::AC1021, &secondUnknownInput);
    const DRW_TableCell* secondUnknownCell = table.m_content.m_rows.size() == 1u
        && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    const auto secondUnknownRange = std::find_if(
        table.m_content.m_subrecordRanges.begin(),
        table.m_content.m_subrecordRanges.end(),
        [](const DRW_DwgSubrecordRange& range) {
            return range.m_name == "r2007-table-cell";
        });
    t.expect(secondUnknownRead && secondUnknownInput.isGood()
                 && table.m_hasSemanticContent
                 && !table.m_semanticContentComplete
                 && secondUnknownCell != nullptr && secondUnknownCell->m_type == 92
                 && secondUnknownCell->m_contents.empty()
                 && secondUnknownRange != table.m_content.m_subrecordRanges.end()
                 && !secondUnknownRange->m_parseComplete
                 && secondUnknownRange->m_count == 92u
                 && cursorBit(secondUnknownInput)
                     == secondUnknownFrame.cellPrefixEndBit,
             "second observed unknown AC1021 TABLE cell remains bounded after complete reuse");
    return true;
}

void testR2007TableCellTypeReaderVectors(TestContext& t) {
    if (!testR2007TableCellTypeReaderClassVectors(t))
        return;
    TableDwgCodecProbe table;
    TableWriterPreflight preflight(t);
    if (!testR2007TableCellTypeReaderUnknownCellVectors(t, table)
        || !testR2007TableCellTypeReaderAc1018EncoderVectors(t, table)
        || !testR2007TableCellTypeReaderGridVectors(t, table)
        || !testR2007TableCellTypeReaderScalarAndCellVectors(t, table)
        || !testR2007TableCellTypeReaderCellOverrideVectors(t, table)
        || !testR2007TableCellTypeReaderAtomicPreflightVectors(t, table, preflight)
        || !testR2007TableCellTypeReaderCommonAppDataVectors(t, table, preflight)
        || !testR2007TableCellTypeReaderAc1021Vectors(t, table))
        return;
}


struct R2007TableContentObjectFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t dataLinkHandleStartBit {0};
    std::size_t handleStreamStartByte {0};
};

struct TableContentStyleIds {
    std::int32_t column {0};
    std::int32_t cell {0};
    std::int32_t row {0};
};

bool testTableCadValueHasPayload(DRW::Version version, std::int32_t flags,
                                int dataType) {
    // ODA §20.4.99 uses one-based bit names: bit 1 (mask 0x01) marks kGeneral
    // and suppresses its variant. AC1021 native strings have a special body
    // encoding but the same payload-presence rule.
    (void)dataType;
    return version <= DRW::AC1018 || (flags & 0x01) == 0;
}

bool makeR2007TableContentObjectFrame(R2007TableContentObjectFrame& frame,
                                     bool hasLinkedData = false,
                                     std::uint32_t cellAttributeCount = 0u,
                                     std::uint32_t dataLinkHandleRef = 0xA710u,
                                     bool multiContentBlockAttribute = false,
                                     std::uint32_t fieldReferenceCount = 0u,
                                     std::uint32_t fieldReferenceHandleCount = 0u,
                                     std::uint8_t fieldReferenceHandleRole =
                                         DRW::DwgHardOwnership,
                                     std::int32_t referenceContentType = 0,
                                     std::uint8_t contentHandleRole =
                                         DRW::DwgHardPointer,
                                     std::int32_t valueDataType = 2,
                                     std::uint8_t valueHandleRole =
                                         DRW::DwgSoftPointer,
                                     bool hasCellContentFormatOverride = false,
                                     bool hasCellStyleData = false,
                                     std::int32_t cellStateFlags = 0,
                                     std::int32_t cellContentType = 1,
                                     std::int32_t valueUnitType = 1,
                                     std::int32_t valueFormatFlags = 0,
                                     TableContentStyleIds styleIds = {},
                                     std::array<std::int32_t, 3> customData = {},
                                     std::array<bool, 3> customItems = {},
                                     std::array<std::int32_t, 4> styleTypes = {{3, 1, 2, 4}},
                                     bool hasGeometry = false,
                                     bool hasCellStyleBorders = false,
                                     bool checksumCustomItem = false,
                                     bool nativeStringPayload = false,
                                     const std::vector<std::uint8_t>* nativeStringBytes = nullptr,
                                     std::int32_t nativeStringDeclaredSize =
                                         std::numeric_limits<std::int32_t>::min(),
                                     DRW::Version version = DRW::AC1021,
                                     const std::string* nativeDisplayOverride = nullptr) {
    if (version != DRW::AC1021 && version != DRW::AC1027)
        return false;
    constexpr std::uint32_t objectHandle = 0xA500u;
    constexpr std::uint32_t parentHandle = 0xA600u;
    constexpr std::uint32_t tableStyleHandle = 0xA700u;
    if (hasCellStyleBorders && !hasCellStyleData)
        return false;
    if (nativeStringPayload
        && (valueDataType != 4 || (valueFormatFlags != 4 && valueFormatFlags != 6)))
        return false;
    if (referenceContentType != 0 && referenceContentType != 2
        && referenceContentType != 4)
        return false;
    const bool generalValue = valueDataType == 512;
    if ((generalValue && valueDataType != 512)
        || (!generalValue && valueDataType != 0 && valueDataType != 1
            && valueDataType != 2
            && valueDataType != 4 && valueDataType != 8
            && valueDataType != 16 && valueDataType != 32
            && valueDataType != 64 && valueDataType != 128
            && valueDataType != 256))
        return false;
    if (cellContentType != 0 && cellContentType != 1
        && cellContentType != 3)
        return false;
    if (valueDataType == 64
        && (referenceContentType != 0 || cellAttributeCount != 0u
            || multiContentBlockAttribute))
        return false;
    if (referenceContentType != 0
        && (hasLinkedData || cellAttributeCount != 0u
            || multiContentBlockAttribute || fieldReferenceCount != 0u
            || fieldReferenceHandleCount != 0u || valueDataType != 2))
        return false;
    if ((hasCellContentFormatOverride || hasCellStyleData)
        && (hasLinkedData || cellAttributeCount != 0u
            || multiContentBlockAttribute || referenceContentType != 0
            || valueDataType != 2 || cellContentType != 1))
        return false;

    dwgBufferW full;
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;

    // Direct typed-parser vector only: object type dispatch is not under test,
    // so no dynamic class number is inferred or asserted here.
    full.putObjType(version, 0);
    const std::size_t objectSizeBit = full.bitCount();
    if (version < DRW::AC1024)
        full.putRawLong32(0);
    dwgHandle ownHandle;
    ownHandle.code = DRW::DwgNullReference;
    ownHandle.size = 2;
    ownHandle.ref = objectHandle;
    ownHandle.ref64 = objectHandle;
    full.putHandle(ownHandle);
    full.putBitShort(0); // no EED
    full.putBitLong(0);  // no reactors
    full.putBit(1);      // no extension-dictionary handle
    if (version > DRW::AC1024)
        full.putBit(0);  // no DataStorage payload

    // ODA v5.4.1 §20.4.97: one column, one row, one value cell. Optional
    // linked-data and ATTDEF tuples exercise semantic-loss handling.
    strings.putUCSText("TableName");
    strings.putUCSText("Description");
    strings.putUCSText("ColumnA");
    const auto putCustomStrings = [&strings, checksumCustomItem]() {
        strings.putUCSText(checksumCustomItem
            ? "ACAD_ROUNDTRIP_2008_CELL_CHECKSUM" : "custom-key");
        strings.putUCSText(""); // value format
        strings.putUCSText(checksumCustomItem ? "" : "17");
    };
    if (customItems[0])
        putCustomStrings();
    strings.putUCSText("TooltipA");
    if (customItems[1])
        putCustomStrings();
    if (valueDataType == 4
        && testTableCadValueHasPayload(version, valueFormatFlags, valueDataType)
        && !nativeStringPayload)
        strings.putUCSText("CAD Text");
    strings.putUCSText("0.0");
    strings.putUCSText(valueDataType == 0 ? "Unknown value"
                        : valueDataType == 1 ? "314159"
                        : valueDataType == 4 ? (nativeDisplayOverride
                              ? *nativeDisplayOverride : "CAD Text")
                        : valueDataType == 8 ? "2026-10-22"
                        : valueDataType == 16 ? "2D point"
                        : valueDataType == 32 ? "3D point"
                        : valueDataType == 64 ? "Handle A721" : "42.5");
    if (nativeDisplayOverride != nullptr)
        strings.putUCSText(""); // extra TV for the detached candidate
    if (cellAttributeCount == 1u || multiContentBlockAttribute)
        strings.putUCSText("Attribute2007");
    if (hasCellContentFormatOverride)
        strings.putUCSText("content-format");
    if (hasCellStyleData)
        strings.putUCSText("style-format");
    if (customItems[2])
        putCustomStrings();

    const auto putCustomItem = [&body, checksumCustomItem]() {
        body.putBitLong(checksumCustomItem ? 2 : 0);
        body.putBitLong(checksumCustomItem ? 2 : 1);
        if (checksumCustomItem)
            body.putBitDouble(7783.0); // independently traced native checksum
        else
            body.putBitLong(17);
        body.putBitLong(0); // no units
    };

    const auto putByLayerCmc = [](dwgBufferW& target) {
        target.putBitShort(0);
        target.putBitLong(static_cast<std::int32_t>(0xC0000000u));
        target.putRawChar8(0);
    };

    body.putBitLong(1); // column count
    body.putBitLong(customData[0]);
    body.putBitLong(customItems[0] ? 1 : 0);
    if (customItems[0])
        putCustomItem();
    body.putBitLong(styleTypes[0]); // column cell-style type
    body.putBitShort(0); // no column cell-style data
    body.putBitLong(styleIds.column); // base cell-style id
    body.putBitDouble(12.5); // column width

    body.putBitLong(1); // row count
    body.putBitLong(1); // cells in row
    body.putBitLong(cellStateFlags); // cell state flags
    body.putBitLong(customData[1]);
    body.putBitLong(customItems[1] ? 1 : 0);
    if (customItems[1])
        putCustomItem();
    body.putBitLong(hasLinkedData ? 1 : 0); // linked-data flag
    if (hasLinkedData) {
        body.putBitLong(2); // linked row count
        body.putBitLong(3); // linked column count
        body.putBitLong(0x55); // unknown linked-data value
    }
    body.putBitLong(multiContentBlockAttribute ? 2 : 1); // cell contents
    if (referenceContentType == 0) {
        body.putBitLong(cellContentType);
        if (cellContentType == 1) {
            body.putBitLong(valueFormatFlags);
            body.putBitLong(valueDataType);
            if (testTableCadValueHasPayload(version, valueFormatFlags,
                                            valueDataType) && generalValue) {
                body.putBitLong(4); // general value byte count
                body.putRawChar8(0xA1);
                body.putRawChar8(0xB2);
                body.putRawChar8(0xC3);
                body.putRawChar8(0xD4);
            } else if (testTableCadValueHasPayload(
                           version, valueFormatFlags, valueDataType)
                       && valueDataType == 2) {
                body.putBitDouble(42.5);
            } else if (testTableCadValueHasPayload(
                           version, valueFormatFlags, valueDataType)
                       && (valueDataType == 0 || valueDataType == 1)) {
                body.putBitLong(valueDataType == 0 ? 2718 : 314159);
            } else if (testTableCadValueHasPayload(
                           version, valueFormatFlags, valueDataType)
                       && valueDataType == 8) {
                body.putBitLong(8);
                for (std::uint8_t byte = 0; byte < 8u; ++byte)
                    body.putRawChar8(static_cast<std::uint8_t>(0x10u + byte));
            } else if (nativeStringPayload) {
                constexpr char text[] = "CAD Text";
                const std::int32_t byteCount = nativeStringBytes != nullptr
                    ? static_cast<std::int32_t>(nativeStringBytes->size())
                    : static_cast<std::int32_t>(sizeof(text) * 2u);
                body.putBitLong(nativeStringDeclaredSize
                                    == std::numeric_limits<std::int32_t>::min()
                                ? byteCount : nativeStringDeclaredSize);
                if (nativeStringBytes != nullptr) {
                    for (const std::uint8_t byte : *nativeStringBytes)
                        body.putRawChar8(byte);
                } else {
                    for (const char ch : text) {
                        body.putRawChar8(static_cast<std::uint8_t>(ch));
                        body.putRawChar8(0u);
                    }
                }
            } else if (testTableCadValueHasPayload(
                           version, valueFormatFlags, valueDataType)
                       && (valueDataType == 16 || valueDataType == 32)) {
                const int dimensions = valueDataType == 16 ? 2 : 3;
                body.putBitLong(dimensions * 8 + 3);
                body.putRawDouble(1.25);
                body.putRawDouble(-2.5);
                if (dimensions == 3)
                    body.putRawDouble(3.75);
                body.putRawChar8(0xC1);
                body.putRawChar8(0xD2);
                body.putRawChar8(0xE3);
            }
            body.putBitLong(valueUnitType);
        }
    } else {
        body.putBitLong(referenceContentType); // FIELD or block content
    }
    body.putBitLong(referenceContentType != 0 ? 0
                       : multiContentBlockAttribute
                           ? 0 : static_cast<std::int32_t>(cellAttributeCount));
    if (referenceContentType == 0 && !multiContentBlockAttribute
        && cellAttributeCount == 1u) {
        body.putBitLong(1); // attribute index
    }
    body.putBitShort(hasCellContentFormatOverride ? 1 : 0);
    if (hasCellContentFormatOverride) {
        // ODA v5.4.1 §20.4.101.3: property flags, value format string,
        // rotation, block scale, alignment, content CMC, text style, height.
        body.putBitLong(0);
        body.putBitLong(0);
        body.putBitLong(0);
        body.putBitLong(0);
        body.putBitDouble(0.0);
        body.putBitDouble(1.0);
        body.putBitLong(0);
        putByLayerCmc(body);
        body.putBitDouble(0.0);
    }
    if (multiContentBlockAttribute) {
        body.putBitLong(4); // block content follows the scalar value content
        body.putBitLong(1); // one block attribute
        body.putBitLong(0); // ATTDEF ordinal within the block
        body.putBitShort(0); // no block-content format override
    }
    body.putBitLong(styleTypes[1]); // cell-style type
    body.putBitShort(hasCellStyleData ? 1 : 0);
    if (hasCellStyleData) {
        // ODA v5.4.1 §20.4.101.4: a populated style contains background
        // CMC, content layout, the §20.4.101.3 content format, margins, and
        // a border count. The typed projection currently skips these values.
        body.putBitLong(0); // property override flags
        body.putBitLong(0); // merge flags
        putByLayerCmc(body);
        body.putBitLong(0); // content layout
        body.putBitLong(0); // content-format property override flags
        body.putBitLong(0); // content-format property flags
        body.putBitLong(0); // value data type
        body.putBitLong(0); // value unit type
        body.putBitDouble(0.0); // rotation
        body.putBitDouble(1.0); // block scale
        body.putBitLong(0); // alignment
        putByLayerCmc(body); // content color
        body.putBitDouble(0.0); // text height
        body.putBitShort(0); // no margin overrides
        body.putBitLong(hasCellStyleBorders ? 3 : 0);
        if (hasCellStyleBorders) {
            // ODA §20.4.101.4: each border payload includes only fields
            // selected by its override flags. Exercise sparse 0x22 fields.
            for (int slot = 0; slot < 3; ++slot) {
                body.putBitLong(slot == 1 ? 0 : slot == 0 ? 1 : 4);
                if (slot == 1)
                    continue;
                body.putBitLong(0x22); // lineweight + double-spacing overrides
                body.putBitLong(slot == 0 ? 129 : -2); // lineweight
                body.putBitDouble(slot == 0 ? 0.25 : 0.5);
            }
        }
    }
    body.putBitLong(styleIds.cell); // base cell-style id
    body.putBitLong(hasGeometry ? 1 : 0);
    if (hasGeometry) {
        body.putBitLong(17); // unretained unknown marker
        body.putBitDouble(9.0);
        body.putBitDouble(6.0);
        body.putBitLong(0); // no additional geometry data
    }

    body.putBitLong(customData[2]);
    body.putBitLong(customItems[2] ? 1 : 0);
    if (customItems[2])
        putCustomItem();
    body.putBitLong(styleTypes[2]); // row cell-style type
    body.putBitShort(0); // no row cell-style data
    body.putBitLong(styleIds.row); // base cell-style id
    body.putBitDouble(4.0); // row height
    body.putBitLong(static_cast<std::int32_t>(fieldReferenceCount));
    body.putBitLong(styleTypes[3]); // table cell-style type
    body.putBitShort(0); // no table cell-style data
    body.putBitLong(0); // no merged ranges

    dwgHandle parent;
    parent.code = DRW::DwgSoftPointer;
    parent.size = 2;
    parent.ref = parentHandle;
    parent.ref64 = parentHandle;
    handles.putHandle(parent);
    if (hasLinkedData) {
        dwgHandle dataLink;
        dataLink.code = DRW::DwgHardPointer;
        dataLink.size = 2;
        dataLink.ref = dataLinkHandleRef;
        dataLink.ref64 = dataLinkHandleRef;
        frame.dataLinkHandleStartBit = handles.bitCount();
        handles.putHandle(dataLink);
    }
    if (referenceContentType != 0) {
        dwgHandle contentReference;
        contentReference.code = contentHandleRole;
        contentReference.size = 2;
        contentReference.ref = 0xA720u;
        contentReference.ref64 = contentReference.ref;
        handles.putHandle(contentReference);
    } else if (multiContentBlockAttribute) {
        dwgHandle blockRecord;
        blockRecord.code = DRW::DwgHardPointer;
        blockRecord.size = 2;
        blockRecord.ref = 0xA712u;
        blockRecord.ref64 = 0xA712u;
        handles.putHandle(blockRecord);
        dwgHandle attributeDefinition;
        attributeDefinition.code = DRW::DwgSoftPointer;
        attributeDefinition.size = 2;
        attributeDefinition.ref = 0xA711u;
        attributeDefinition.ref64 = 0xA711u;
        handles.putHandle(attributeDefinition);
    } else if (cellAttributeCount == 1u) {
        dwgHandle attributeDefinition;
        attributeDefinition.code = DRW::DwgSoftPointer;
        attributeDefinition.size = 2;
        attributeDefinition.ref = 0xA711u;
        attributeDefinition.ref64 = 0xA711u;
        handles.putHandle(attributeDefinition);
    }
    if (hasCellContentFormatOverride)
        handles.putHandle(handle(0)); // null text-style hard pointer
    if (hasCellStyleData)
        handles.putHandle(handle(0)); // null style text-style hard pointer
    if (valueDataType == 64
        && testTableCadValueHasPayload(version, valueFormatFlags, valueDataType)) {
        dwgHandle valueObjectId;
        valueObjectId.code = valueHandleRole;
        valueObjectId.size = 2;
        valueObjectId.ref = 0xA721u;
        valueObjectId.ref64 = valueObjectId.ref;
        handles.putHandle(valueObjectId);
    }
    if (hasGeometry)
        handles.putHandle(handle(0)); // unknown-role cache reference
    for (std::uint32_t index = 0; index < fieldReferenceHandleCount; ++index) {
        dwgHandle fieldReference;
        fieldReference.code = fieldReferenceHandleRole;
        fieldReference.size = 2;
        fieldReference.ref = 0xA800u + index;
        fieldReference.ref64 = fieldReference.ref;
        handles.putHandle(fieldReference);
    }
    dwgHandle tableStyle;
    tableStyle.code = DRW::DwgHardPointer;
    tableStyle.size = 2;
    tableStyle.ref = tableStyleHandle;
    tableStyle.ref64 = tableStyleHandle;
    handles.putHandle(tableStyle);

    if (!full.isGood() || !body.isGood() || !strings.isGood()
        || !handles.isGood())
        return false;
    appendBits(full, body);
    full.alignToByte();
    strings.alignToByte();
    if (strings.size() * 8u + 7u > 0x7fffu)
        return false;
    full.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        full.putBit(0);
    full.putRawShort16(static_cast<std::uint16_t>(strings.size() * 8u + 7u));
    full.putBit(1); // string stream present
    if (!full.isGood())
        return false;
    if (version < DRW::AC1024)
        full.patchRawLong32AtBit(objectSizeBit,
                                 static_cast<std::uint32_t>(full.bitCount()));

    handles.alignToByte();
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    frame.handleStreamStartByte = full.size();
    full.putBytes(handles.data().data(), handles.size());
    if (!full.isGood())
        return false;
    frame.bytes = full.data();
    return true;
}

bool makeR2007TableContentObjectFrameWithStyleIds(
    R2007TableContentObjectFrame& frame, TableContentStyleIds styleIds) {
    return makeR2007TableContentObjectFrame(
        frame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 2,
        DRW::DwgSoftPointer, false, false, 0, 1, 1, 0, styleIds);
}

void testTableContentDwgPayloadEncoder(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1021;
    // Start from independently assembled ODA-order reader vectors, including
    // point trailing bytes, general bytes and detached object-ID handles.
    for (const int type : {1, 2, 4, 8, 16, 32, 64, 512}) {
        R2007TableContentObjectFrame original;
        const bool built = makeR2007TableContentObjectFrame(
            original, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, type,
            DRW::DwgSoftPointer, false, false, 0, 1, 1,
            type == 512 ? 2 : 0, {101, 2, 3});
        t.expect(built, "TABLECONTENT independent value vector builds");
        if (!built)
            continue;
        dwgBuffer input(original.bytes.data(), original.bytes.size());
        TableContentObjectCodecProbe source;
        const bool parsed = source.parseDwg(version, &input, original.handleBits);
        t.expect(parsed && source.m_semanticContentComplete,
                 "TABLECONTENT independent value source is complete");
        if (!parsed)
            continue;
        TableStyleFrame encoded;
        // Direct codec test: zero is a placeholder, not a class ordinal claim.
        const bool written = makeEncodedTableObjectFrame(version, source, encoded, 0u);
        t.expect(written, "TABLECONTENT modeled value encodes");
        if (!written)
            continue;
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer readback(encoded.bytes.data(), encoded.bytes.size(), &codec);
        TableContentObjectCodecProbe decoded;
        const bool read = decoded.parseDwg(version, &readback, encoded.handleBits);
        t.expect(read && decoded.m_semanticContentComplete,
                 "TABLECONTENT encoded value frame reads completely");
        if (!read || decoded.m_content.m_rows.size() != 1u
            || decoded.m_content.m_rows[0].m_cells.size() != 1u
            || decoded.m_content.m_rows[0].m_cells[0].m_contents.size() != 1u)
            continue;
        const DRW_CadValue& expected = source.m_content.m_rows[0].m_cells[0]
            .m_contents[0].m_value;
        const DRW_CadValue& actual = decoded.m_content.m_rows[0].m_cells[0]
            .m_contents[0].m_value;
        bool equal = actual.m_dataType == expected.m_dataType
            && actual.m_formatFlags == expected.m_formatFlags
            && actual.m_dataSize == expected.m_dataSize
            && actual.m_unitType == expected.m_unitType
            && actual.m_formatString == expected.m_formatString
            && actual.m_valueString == expected.m_valueString
            && actual.m_handle == expected.m_handle
            && actual.m_rawData == expected.m_rawData;
        if (type == 1)
            equal &= actual.m_value.i_val() == expected.m_value.i_val();
        if (type == 2)
            equal &= actual.m_value.d_val() == expected.m_value.d_val();
        if (type == 4)
            equal &= UTF8STRING(actual.m_value.c_str()) == expected.m_value.c_str();
        if (type == 16 || type == 32) {
            equal &= actual.m_value.type() == DRW_Variant::COORD;
            if (actual.m_value.type() == DRW_Variant::COORD)
                equal &= actual.m_value.coord()->x == expected.m_value.coord()->x
                    && actual.m_value.coord()->y == expected.m_value.coord()->y
                    && actual.m_value.coord()->z == expected.m_value.coord()->z;
        }
        t.expect(equal, "TABLECONTENT typed/raw CadValue payload survives encoding");
        t.expect(decoded.m_content.m_columns[0].m_styleId == 101
                     && decoded.m_content.m_rows[0].m_styleId == 3
                     && decoded.m_content.m_rows[0].m_cells[0].m_styleId == 2
                     && decoded.m_content.m_tableStyleHandle == 0xA700u,
                 "TABLECONTENT column/row/cell base-style IDs survive native payload encoding");
    }

    TableContentObjectCodecProbe source;
    source.handle = 0xB100u;
    source.parentHandle = 0xB110u;
    source.reactorHandles = {0xB111u};
    source.xDictHandle = 0xB112u;
    source.setDwgCommonObjectState(1, 0, false);
    source.m_semanticContentComplete = true;
    source.m_content.m_name = "Table \xF0\x9F\x93\x90";
    source.m_content.m_description = "R\xC3\xA9sum\xC3\xA9 \xE8\xA1\xA8";
    source.m_content.m_columns.resize(2u);
    source.m_content.m_columns[0].m_name = "Left";
    source.m_content.m_columns[0].m_width = 12.5;
    source.m_content.m_columns[0].m_styleId = 101;
    source.m_content.m_columns[1].m_name = "Right";
    source.m_content.m_columns[1].m_width = 7.5;
    source.m_content.m_rows.resize(2u);
    for (DRW_TableRow& row : source.m_content.m_rows) {
        row.m_cells.resize(2u);
        row.m_height = 4.25;
        row.m_styleId = 2;
    }
    DRW_TableCell& cell = source.m_content.m_rows[0].m_cells[0];
    cell.m_flags = 0x11;
    cell.m_styleId = 102;
    cell.m_toolTip = source.m_content.m_description;
    DRW_TableCellContent field, block, objectId;
    field.m_type = 2;
    field.m_handle = 0xB201u;
    block.m_type = 4;
    block.m_handle = 0xB202u;
    objectId.m_type = 1;
    objectId.m_value.m_dataType = 64;
    objectId.m_value.m_handle = 0xB203u;
    cell.m_contents = {field, block, objectId};
    source.m_content.m_fieldHandles = {field.m_handle};
    source.m_content.m_tableStyleHandle = 0xB300u;
    DRW_TableMergedRange range;
    range.m_rightColumn = 1;
    source.m_content.m_mergedRanges = {range};
    TableStyleFrame encoded;
    const bool built = makeEncodedTableObjectFrame(version, source, encoded, 0u);
    t.expect(built, "TABLECONTENT multi-row graph payload builds");
    if (built) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(encoded.bytes.data(), encoded.bytes.size(), &codec);
        TableContentObjectCodecProbe decoded;
        const bool read = decoded.parseDwg(version, &input, encoded.handleBits);
        t.expect(read && decoded.m_semanticContentComplete
                     && decoded.m_content.m_name == source.m_content.m_name
                     && decoded.m_content.m_description == source.m_content.m_description
                     && decoded.parentHandle == source.parentHandle
                     && decoded.reactorHandles == source.reactorHandles
                     && decoded.xDictHandle == source.xDictHandle
                     && decoded.m_content.m_rows.size() == 2u
                     && decoded.m_content.m_columns.size() == 2u
                     && decoded.m_content.m_fieldHandles == source.m_content.m_fieldHandles
                     && decoded.m_content.m_mergedRanges.size() == 1u
                     && decoded.m_content.m_mergedRanges[0].m_rightColumn == 1,
                 "TABLECONTENT Unicode, common links, dimensions, fields and merged ranges read back");
        dwgBuffer noCodecInput(encoded.bytes.data(), encoded.bytes.size());
        TableContentObjectCodecProbe noCodecDecoded;
        t.expect(noCodecDecoded.parseDwg(version, &noCodecInput, encoded.handleBits)
                     && noCodecDecoded.m_content.m_name == source.m_content.m_name
                     && noCodecDecoded.m_content.m_description == source.m_content.m_description,
                 "TABLECONTENT direct codec path decodes Unicode without a file codec");
    }
    dwgBufferW body, strings, handles;
    const bool payloadWritten = source.encodeDwg(version, &body, &strings, &handles);
    const std::array<std::pair<std::uint8_t, std::uint32_t>, 8> expectedHandles{{
        {DRW::DwgSoftPointer, 0xB110u}, {DRW::DwgSoftPointer, 0xB111u},
        {DRW::DwgHardOwnership, 0xB112u}, {DRW::DwgHardPointer, 0xB201u},
        {DRW::DwgHardPointer, 0xB202u}, {DRW::DwgSoftPointer, 0xB203u},
        {DRW::DwgHardOwnership, 0xB201u}, {DRW::DwgHardPointer, 0xB300u}}};
    bool handleOrder = payloadWritten
        && handles.handleOccurrences().size() == expectedHandles.size();
    if (handleOrder) {
        for (std::size_t i = 0; i < expectedHandles.size(); ++i) {
            handleOrder &= handles.handleOccurrences()[i].code == expectedHandles[i].first
                && handles.handleOccurrences()[i].reference == expectedHandles[i].second;
        }
    }
    t.expect(handleOrder, "TABLECONTENT preserves exact reference roles/order and handle ledger");

    auto linked = source;
    DRW_TableCell& linkedCell = linked.m_content.m_rows[0].m_cells[0];
    linkedCell.m_hasLinkedData = true;
    linkedCell.m_dataLinkHandle = 0xB204u;
    linkedCell.m_linkedDataRowCount = 2;
    linkedCell.m_linkedDataColumnCount = 3;
    linkedCell.m_linkedDataUnknown = 0x55;
    DRW_TableCellAttribute attribute;
    attribute.m_attdefHandle = 0xB205u;
    attribute.m_index = 1;
    attribute.m_contentIndex = 1u;
    attribute.m_text = source.m_content.m_description;
    linkedCell.m_attributes.push_back(attribute);
    TableStyleFrame linkedFrame;
    const bool linkedBuilt = makeEncodedTableObjectFrame(version, linked, linkedFrame, 0u);
    t.expect(linkedBuilt, "Authored TABLECONTENT link/attribute metadata encodes");
    if (linkedBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(linkedFrame.bytes.data(), linkedFrame.bytes.size(), &codec);
        TableContentObjectCodecProbe decoded;
        const bool read = decoded.parseDwg(version, &input, linkedFrame.handleBits);
        // The separate adapter graph-qualification gate remains incomplete.
        t.expect(read && decoded.m_parseComplete && !decoded.m_semanticContentComplete,
                 "Link/attribute payload readback keeps the existing graph-completeness gate");
        if (read && decoded.m_content.m_rows.size() == 2u
            && decoded.m_content.m_rows[0].m_cells.size() == 2u) {
            const DRW_TableCell& actual = decoded.m_content.m_rows[0].m_cells[0];
            t.expect(actual.m_dataLinkHandle == 0xB204u
                         && actual.m_linkedDataRowCount == 2
                         && actual.m_linkedDataColumnCount == 3
                         && actual.m_linkedDataUnknown == 0x55
                         && actual.m_contents.size() == 3u
                         && actual.m_contents[0].m_handle == 0xB201u
                         && actual.m_contents[1].m_handle == 0xB202u
                         && actual.m_contents[2].m_value.m_handle == 0xB203u
                         && actual.m_attributes.size() == 1u
                         && actual.m_attributes[0].m_attdefHandle == 0xB205u
                         && actual.m_attributes[0].m_contentIndex == 1u
                         && actual.m_attributes[0].m_index == 1
                         && actual.m_attributes[0].m_text == attribute.m_text,
                     "TABLECONTENT links and per-content attributes retain stream order and values");
        }
    }

    const auto refusedAtomically = [&t](const TableContentObjectCodecProbe& invalid,
                                        DRW::Version target, const std::string& label) {
        dwgBufferW data, text, refs;
        data.putBit(1u);
        text.putBit(1u);
        refs.putHandle(handle(0xCAFEu));
        const auto dataBefore = data.data(), textBefore = text.data(), refsBefore = refs.data();
        const auto dataBits = data.bitCount(), textBits = text.bitCount(), refBits = refs.bitCount();
        t.expect(!invalid.encodeDwg(target, &data, &text, &refs)
                     && data.data() == dataBefore && data.bitCount() == dataBits
                     && text.data() == textBefore && text.bitCount() == textBits
                     && refs.data() == refsBefore && refs.bitCount() == refBits
                     && refs.handleOccurrences().size() == 1u
                     && refs.handleOccurrences()[0].reference == 0xCAFEu,
                 label + " refuses without changing any caller stream");
    };
    for (DRW::Version target : {DRW::AC1018, DRW::AC1024, DRW::AC1027, DRW::AC1032})
        refusedAtomically(source, target, "Non-AC1021 standalone TABLECONTENT");
    auto invalid = source;
    invalid.m_semanticContentComplete = false;
    refusedAtomically(invalid, version, "Incomplete TABLECONTENT snapshot");
    invalid = source;
    invalid.m_content.m_columns[0].m_styleId = 4;
    refusedAtomically(invalid, version, "R24-only base-style ID");
    invalid = source;
    invalid.m_content.m_tableStyleHandle = 0u;
    refusedAtomically(invalid, version, "Base-style IDs without TABLESTYLE handle");
    invalid = source;
    invalid.m_content.m_rows[1].m_cells.pop_back();
    refusedAtomically(invalid, version, "Ragged TABLECONTENT row");
    invalid = source;
    invalid.m_content.m_mergedRanges.push_back(range);
    refusedAtomically(invalid, version, "Overlapping merged ranges");
    invalid = source;
    invalid.m_content.m_mergedRanges[0].m_bottomRow = 2;
    refusedAtomically(invalid, version, "Out-of-range merged rectangle");
    invalid = source;
    invalid.m_content.m_fieldHandles[0] = 0xB299u;
    refusedAtomically(invalid, version, "FIELD ownership list/content mismatch");
    invalid = source;
    invalid.m_content.m_rows[0].m_cells[0].m_geometryWidth = 1.0;
    refusedAtomically(invalid, version, "Unqualified geometry cache");
    invalid = source;
    invalid.m_content.m_rows[0].m_cells[0].m_contents[0].m_handle = 0u;
    refusedAtomically(invalid, version, "Null content hard-pointer target");
    invalid = source;
    invalid.m_content.m_rows[0].m_cells[0].m_contents[2].m_value.m_value.addInt(330, 42);
    refusedAtomically(invalid, version, "Divergent CadValue object-ID alias");
    invalid = source;
    invalid.m_content.m_rows[0].m_cells[0].m_contents[2].m_value.m_unitType = 12;
    refusedAtomically(invalid, version, "Undocumented TABLE value unit");
    invalid = source;
    invalid.m_content.m_rows[0].m_height = std::numeric_limits<double>::quiet_NaN();
    refusedAtomically(invalid, version, "Non-finite row height");
    invalid = source;
    invalid.m_content.m_name = UTF8STRING("bad\0name", 8u);
    refusedAtomically(invalid, version, "Embedded-NUL text");
    invalid = source;
    invalid.m_content.m_name = "\xC0\xAF";
    refusedAtomically(invalid, version, "Invalid UTF-8 scalar text");
    invalid = source;
    invalid.m_content.m_description.assign(0xFFFFu, 'x');
    refusedAtomically(invalid, version, "Overlong UTF-16 text after payload staging");
    t.expect(!source.encodeDwg(version, &body, &body, &handles)
                 && !source.encodeDwg(version, &body, nullptr, &handles),
             "TABLECONTENT rejects aliased or missing split streams");
    const auto bodyBits = body.bitCount(), stringBits = strings.bitCount();
    const auto handleBits = handles.bitCount();
    const auto handleCount = handles.handleOccurrences().size();
    t.expect(source.encodeDwg(version, &body, &strings, &handles)
                 && body.bitCount() == 2u * bodyBits
                 && strings.bitCount() == 2u * stringBits
                 && handles.bitCount() == 2u * handleBits
                 && handles.handleOccurrences().size() == 2u * handleCount,
             "TABLECONTENT staged publication preserves existing partial cursors and handle ledgers");
}

void testTableContentSkippedDataCompleteness(TestContext& t) {
    for (int location = 0; location < 11; ++location) {
        std::array<std::int32_t, 3> customData{};
        std::array<bool, 3> customItems{};
        std::array<std::int32_t, 4> styleTypes{{3, 1, 2, 4}};
        if (location < 3)
            customData[static_cast<std::size_t>(location)] = 17;
        else if (location < 6)
            customItems[static_cast<std::size_t>(location - 3)] = true;
        else if (location < 10)
            styleTypes[static_cast<std::size_t>(location - 6)] = 0;
        R2007TableContentObjectFrame frame;
        const bool built = makeR2007TableContentObjectFrame(
            frame, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 2,
            DRW::DwgSoftPointer, false, false, 0, 1, 1, 0,
            {}, customData, customItems, styleTypes, location == 10);
        t.expect(built, "TABLECONTENT skipped-data vector builds");
        if (!built)
            continue;
        dwgBuffer input(frame.bytes.data(), frame.bytes.size());
        TableContentObjectCodecProbe source;
        const bool read = source.parseDwg(DRW::AC1021, &input, frame.handleBits);
        t.expect(read && input.isGood() && source.m_parseComplete
                     && !source.m_semanticContentComplete,
                 "TABLECONTENT unretained custom/style data withholds semantic completeness");
        dwgBufferW body, strings, handles;
        t.expect(!source.encodeDwg(DRW::AC1021, &body, &strings, &handles)
                     && body.bitCount() == 0u && strings.bitCount() == 0u
                     && handles.bitCount() == 0u,
                 "TABLECONTENT source with skipped fields refuses typed payload encoding");
    }
}

void testTableContentCellStyleBorderAlignment(TestContext& t) {
    R2007TableContentObjectFrame frame;
    const bool built = makeR2007TableContentObjectFrame(
        frame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 2,
        DRW::DwgSoftPointer, false, true, 0, 1, 1, 0,
        {101, 2, 3}, {}, {}, {{3, 1, 2, 4}}, false, true);
    t.expect(built, "TABLECONTENT sparse border lineweight frame builds from ODA order");
    if (!built)
        return;
    dwgBuffer input(frame.bytes.data(), frame.bytes.size());
    TableContentObjectCodecProbe parsed;
    const bool read = parsed.parseDwg(DRW::AC1021, &input, frame.handleBits);
    t.expect(read && input.isGood() && parsed.m_parseComplete
                 && !parsed.m_semanticContentComplete,
             "TABLECONTENT skips complete styled borders without losing alignment");
    if (read && parsed.m_content.m_rows.size() == 1u
        && parsed.m_content.m_rows[0].m_cells.size() == 1u) {
        t.expect(parsed.m_content.m_rows[0].m_height == 4.0
                     && parsed.m_content.m_rows[0].m_styleId == 3
                     && parsed.m_content.m_rows[0].m_cells[0].m_styleId == 2
                     && parsed.m_content.m_tableStyleHandle == 0xA700u,
                 "TABLECONTENT fields and final style handle remain aligned after BL lineweights");
    }
}

struct TableGeometryFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
};

bool makeTableGeometryDwgBlFrame(TableGeometryFrame& frame,
                                 std::int32_t unknownValue,
                                        int handleCode = DRW::DwgSoftPointer,
                                        std::uint32_t handleRef = 0xA720u) {
    constexpr DRW::Version version = DRW::AC1021;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), body(&codec), strings(&codec), handles(&codec);

    body.putBitLong(1); // rows
    body.putBitLong(1); // columns
    body.putBitLong(1); // cells
    body.putBitLong(0x21); // cell flags
    body.putBitDouble(12.5); // cell width with gap
    body.putBitDouble(7.25); // cell height with gap
    body.putBitLong(1); // one content geometry record
    body.put3BitDouble(DRW_Coord{1.25, 2.5, 3.75}); // top-left
    body.put3BitDouble(DRW_Coord{4.5, 5.25, 6.125}); // center
    body.putBitDouble(8.5); // content width
    body.putBitDouble(9.25); // content height
    body.putBitDouble(10.5); // width
    body.putBitDouble(11.75); // height
    body.putBitLong(unknownValue); // shared cell geometry flags, §20.4.98 BL

    object.putObjType(version, 0u); // direct parser vector; dispatch is not under test
    const std::size_t objectSizeBit = object.bitCount();
    object.putRawLong32(0u);
    dwgHandle ownHandle;
    ownHandle.ref = 0xA500u;
    ownHandle.ref64 = ownHandle.ref;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension dictionary
    appendBits(object, body);
    object.alignToByte();

    strings.alignToByte();
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    const std::uint64_t stringBitSize = strings.size() * 8u + 7u;
    if (stringBitSize > std::numeric_limits<std::uint16_t>::max())
        return false;
    object.putRawShort16(static_cast<std::uint16_t>(stringBitSize));
    object.putBit(1u); // bounded R2007+ string stream
    object.alignToByte();
    if (object.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    object.patchRawLong32AtBit(objectSizeBit,
                               static_cast<std::uint32_t>(object.bitCount()));

    dwgHandle parentHandle;
    parentHandle.code = DRW::DwgNullReference;
    handles.putHandle(parentHandle);
    dwgHandle contentHandle;
    contentHandle.code = handleCode;
    contentHandle.size = handleRef == 0u ? 0u : (handleRef <= 0xFFu ? 1u : 2u);
    contentHandle.ref = handleRef;
    contentHandle.ref64 = contentHandle.ref;
    handles.putHandle(contentHandle);
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

void testTableGeometryDwgBlValue(TestContext& t) {
    constexpr std::int32_t unknownValue = 125;
    TableGeometryFrame frame;
    const bool built = makeTableGeometryDwgBlFrame(frame, unknownValue);
    t.expect(built, "TABLEGEOMETRY nonzero BL frame builds from scratch");
    if (!built)
        return;

    dwgBuffer input(frame.bytes.data(), frame.bytes.size());
    TableGeometryCodecProbe parsed;
    const bool read = parsed.parseDwg(DRW::AC1021, &input, frame.handleBits);
    t.expect(read && input.isGood(),
             "TABLEGEOMETRY nonzero BL field parses with aligned handles");
    t.expect(parsed.m_rowCount == 1 && parsed.m_columnCount == 1
                 && parsed.m_cellCount == 1 && parsed.m_cells.size() == 1u
                 && parsed.m_cells[0].m_flags == 0x21
                 && parsed.m_cells[0].m_unknownHandle == 0xA720u
                 && parsed.m_cells[0].m_contents.size() == 1u,
             "TABLEGEOMETRY counts and cell framing remain aligned after BL field");
    if (parsed.m_cells.size() == 1u
        && parsed.m_cells[0].m_contents.size() == 1u) {
        const DRW_TableGeometryContent& content =
            parsed.m_cells[0].m_contents[0];
        t.expect(content.m_unknown == unknownValue
                     && content.m_dwgUnknownValue == unknownValue
                     && content.m_hasDwgUnknownValue
                     && content.m_topLeft.x == 1.25
                     && content.m_topLeft.y == 2.5
                     && content.m_topLeft.z == 3.75
                     && content.m_center.x == 4.5
                     && content.m_center.y == 5.25
                     && content.m_center.z == 6.125
                     && content.m_contentWidth == 8.5
                     && content.m_contentHeight == 9.25
                     && content.m_width == 10.5
                     && content.m_height == 11.75,
                 "TABLEGEOMETRY preserves exact nonzero BL value and preceding geometry fields");
    }

    TableGeometryFrame wrongRole;
    const bool wrongBuilt = makeTableGeometryDwgBlFrame(
        wrongRole, unknownValue, DRW::DwgHardPointer);
    t.expect(wrongBuilt, "TABLEGEOMETRY wrong-role vector builds");
    if (wrongBuilt) {
        dwgBuffer wrong(wrongRole.bytes.data(), wrongRole.bytes.size());
        t.expect(!parsed.parseDwg(DRW::AC1021, &wrong, wrongRole.handleBits)
                     && !wrong.isGood() && parsed.m_cells.empty(),
                 "TABLEGEOMETRY rejects a hard-pointer cell reference and clears prior state");
        dwgBuffer retry(frame.bytes.data(), frame.bytes.size());
        t.expect(parsed.parseDwg(DRW::AC1021, &retry, frame.handleBits)
                     && parsed.m_cells.size() == 1u
                     && parsed.m_cells[0].m_unknownHandle == 0xA720u,
                 "TABLEGEOMETRY accepts corrected soft-pointer role on same-object retry");
    }
    for (const auto& relative : std::array<std::array<std::uint32_t, 3>, 4>{{
             {{0x06u, 0u, 0xA501u}}, {{0x08u, 0u, 0xA4FFu}},
             {{0x0Au, 0x20u, 0xA520u}}, {{0x0Cu, 0x20u, 0xA4E0u}}}}) {
        TableGeometryFrame relativeFrame;
        const bool relativeBuilt = makeTableGeometryDwgBlFrame(
            relativeFrame, unknownValue, static_cast<int>(relative[0]), relative[1]);
        t.expect(relativeBuilt, "TABLEGEOMETRY relative soft-pointer vector builds");
        if (relativeBuilt) {
            dwgBuffer inputRelative(relativeFrame.bytes.data(), relativeFrame.bytes.size());
            t.expect(parsed.parseDwg(DRW::AC1021, &inputRelative, relativeFrame.handleBits)
                         && parsed.m_cells.size() == 1u
                         && parsed.m_cells[0].m_unknownHandle == relative[2],
                     "TABLEGEOMETRY resolves relative cell pointers against object handle");
        }
    }
    for (const auto& invalid : std::array<std::array<std::uint32_t, 2>, 4>{{
             {{0x06u, 1u}}, {{0x08u, 1u}}, {{0x0Au, 0xFFFFFFFFu}}, {{0x0Cu, 0xFFFFu}}}}) {
        TableGeometryFrame invalidFrame;
        const bool invalidBuilt = makeTableGeometryDwgBlFrame(
            invalidFrame, unknownValue, static_cast<int>(invalid[0]), invalid[1]);
        t.expect(invalidBuilt, "TABLEGEOMETRY invalid relative pointer vector builds");
        if (invalidBuilt) {
            dwgBuffer inputInvalid(invalidFrame.bytes.data(), invalidFrame.bytes.size());
            t.expect(!parsed.parseDwg(DRW::AC1021, &inputInvalid, invalidFrame.handleBits)
                         && parsed.m_cells.empty(),
                     "TABLEGEOMETRY rejects malformed or out-of-range relative pointers");
            dwgBuffer retry(frame.bytes.data(), frame.bytes.size());
            t.expect(parsed.parseDwg(DRW::AC1021, &retry, frame.handleBits)
                         && parsed.m_cells.size() == 1u
                         && parsed.m_cells[0].m_unknownHandle == 0xA720u,
                     "TABLEGEOMETRY corrected relative reference retries on the same object");
        }
    }
    TableGeometryFrame nullHandle;
    const bool nullBuilt = makeTableGeometryDwgBlFrame(
        nullHandle, unknownValue, DRW::DwgSoftPointer, 0u);
    t.expect(nullBuilt, "TABLEGEOMETRY null soft-pointer vector builds");
    if (nullBuilt) {
        dwgBuffer inputNull(nullHandle.bytes.data(), nullHandle.bytes.size());
        t.expect(parsed.parseDwg(DRW::AC1021, &inputNull, nullHandle.handleBits)
                     && parsed.m_cells.size() == 1u
                     && parsed.m_cells[0].m_unknownHandle == 0u,
                 "TABLEGEOMETRY retains null soft pointers");
    }
}

void testTableContentOverrideStyleTypes(TestContext& t) {
    for (int location = 0; location < 4; ++location) {
        for (std::int32_t kind = 0; kind <= 6; ++kind) {
            std::array<std::int32_t, 4> kinds{{3, 1, 2, 4}};
            kinds[static_cast<std::size_t>(location)] = kind;
            R2007TableContentObjectFrame frame;
            const bool built = makeR2007TableContentObjectFrame(
                frame, false, 0u, 0xA710u, false, 0u, 0u,
                DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 2,
                DRW::DwgSoftPointer, false, false, 0, 1, 1, 0,
                {}, {}, {}, kinds);
            t.expect(built, "TABLECONTENT override-kind vector builds");
            if (!built)
                continue;
            dwgBuffer input(frame.bytes.data(), frame.bytes.size());
            TableContentObjectCodecProbe parsed;
            const bool read = parsed.parseDwg(DRW::AC1021, &input, frame.handleBits);
            const bool known = kind >= 1 && kind <= 5;
            t.expect(read && parsed.m_parseComplete
                         && parsed.m_semanticContentComplete == known,
                     "TABLECONTENT retains unknown override kinds without complete typed semantics");
            if (!read || parsed.m_content.m_rows.size() != 1u
                || parsed.m_content.m_rows[0].m_cells.size() != 1u
                || parsed.m_content.m_columns.size() != 1u)
                continue;
            const auto retainedKinds = [](const DRW_TableContent& content) {
                return std::array<std::int32_t, 4>{{
                    content.m_columns[0].m_overrideStyleType,
                    content.m_rows[0].m_cells[0].m_overrideStyleType,
                    content.m_rows[0].m_overrideStyleType,
                    content.m_overrideStyleType}};
            };
            t.expect(retainedKinds(parsed.m_content) == kinds,
                     "TABLECONTENT captures all four override-kind fields exactly");
            TableStyleFrame encoded;
            const bool written = makeEncodedTableObjectFrame(DRW::AC1021, parsed, encoded, 0u);
            t.expect(written == known, "TABLECONTENT writer admits only ODA kinds 1..5");
            if (!written)
                continue;
            dwgBuffer readback(encoded.bytes.data(), encoded.bytes.size());
            TableContentObjectCodecProbe decoded;
            const bool reread = decoded.parseDwg(DRW::AC1021, &readback, encoded.handleBits);
            t.expect(reread && decoded.m_semanticContentComplete
                         && decoded.m_content.m_columns.size() == 1u
                         && decoded.m_content.m_rows.size() == 1u
                         && decoded.m_content.m_rows[0].m_cells.size() == 1u
                         && retainedKinds(decoded.m_content) == kinds,
                     "TABLECONTENT native payload preserves known override kinds, including noncanonical slots");
        }
    }
}

struct R2010EmbeddedTableFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t tableContentStartBit {0};
    std::uint64_t columnCountStartBit {0};
    std::uint64_t columnCountEndBit {0};
    std::uint64_t rowCountStartBit {0};
    std::uint64_t rowCountEndBit {0};
    std::uint64_t rowCellCountStartBit {0};
    std::uint64_t rowCellCountEndBit {0};
    std::uint64_t columnCustomItemCountStartBit {0};
    std::uint64_t columnCustomItemCountEndBit {0};
    std::uint64_t cellCustomItemCountStartBit {0};
    std::uint64_t cellCustomItemCountEndBit {0};
    std::uint64_t cellContentCountStartBit {0};
    std::uint64_t cellContentCountEndBit {0};
    std::uint64_t cellAttributeCountStartBit {0};
    std::uint64_t cellAttributeCountEndBit {0};
    std::uint64_t rowCustomItemCountStartBit {0};
    std::uint64_t rowCustomItemCountEndBit {0};
    std::uint64_t mergedRangeCountStartBit {0};
    std::uint64_t mergedRangeCountEndBit {0};
    std::uint64_t fieldReferenceCountStartBit {0};
    std::uint64_t fieldReferenceCountEndBit {0};
    std::uint64_t rowRangeCountStartBit {0};
    std::uint64_t rowRangeCountEndBit {0};
    std::uint64_t manualPositionCountStartBit {0};
    std::uint64_t manualPositionCountEndBit {0};
    std::uint64_t tableDataEndBit {0};
    std::uint64_t rowRangeBodyEndBit {0};
    std::uint64_t dataLinkHandleStartBit {0};
    std::size_t stringStreamStartByte {0};
    std::size_t stringStreamEndByte {0};
    std::size_t handleStreamStartByte {0};
};

void putR2010TableText(dwgBufferW& strings, const std::string& text) {
    // Independent ASCII-only TU vector: ODA §2 counts UTF-16 code units.
    strings.putBitShort(static_cast<std::uint16_t>(text.size() + 1u));
    for (unsigned char ch : text) {
        strings.putRawChar8(ch);
        strings.putRawChar8(0);
    }
    strings.putRawChar8(0);
    strings.putRawChar8(0);
}

void putR2010BodyCountedTableText(dwgBufferW& body,
                                  const std::string& text) {
    body.putBitLong(static_cast<std::int32_t>((text.size() + 1u) * 2u));
    for (unsigned char byte : text) {
        body.putRawChar8(byte);
        body.putRawChar8(0u);
    }
    body.putRawChar8(0u);
    body.putRawChar8(0u);
}
}
