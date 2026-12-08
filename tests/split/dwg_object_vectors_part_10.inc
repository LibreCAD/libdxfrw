namespace {
void testTableCadValueUnknownType(TestContext& t) {
    constexpr std::int32_t rawUnknownValue = 2718;

    R2007TableContentObjectFrame ac1021Frame;
    const bool ac1021Built = makeR2007TableContentObjectFrame(
        ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 0);
    t.expect(ac1021Built, "AC1021 TABLECONTENT kUnknown value vector builds");
    if (ac1021Built) {
        dwgBuffer input(ac1021Frame.bytes.data(), ac1021Frame.bytes.size());
        TableContentObjectCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1021, &input, ac1021Frame.handleBits);
        const DRW_TableCell* cell =
            parsed.m_content.m_rows.size() == 1u
                && parsed.m_content.m_rows.front().m_cells.size() == 1u
            ? &parsed.m_content.m_rows.front().m_cells.front() : nullptr;
        const DRW_TableCellContent* content =
            cell != nullptr && cell->m_contents.size() == 1u
                ? &cell->m_contents.front() : nullptr;
        t.expect(read && input.isGood() && parsed.m_parseComplete
                     && !parsed.m_semanticContentComplete && content != nullptr
                     && content->m_value.m_dataType == 0
                     && content->m_value.m_value.type()
                         == DRW_Variant::INTEGER
                     && content->m_value.m_value.i_val() == rawUnknownValue
                     && content->m_value.m_valueString == "Unknown value"
                     && content->m_text == "Unknown value",
                 "AC1021 TABLECONTENT retains kUnknown's bounded BL but marks its semantics incomplete");
    }

    R2010EmbeddedTableFrame ac1024Frame;
    const bool ac1024Built = makeR2010EmbeddedTableCellStateFlagFrame(
        ac1024Frame, 0, 1, 1, 0, 0);
    t.expect(ac1024Built, "AC1024 TABLE kUnknown value vector builds");
    if (ac1024Built) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(ac1024Frame.bytes.data(),
                        ac1024Frame.bytes.size(), &codec);
        TableDwgCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, ac1024Frame.handleBits);
        t.expect(read && input.isGood() && parsed.m_hasSemanticContent
                     && !parsed.m_semanticContentComplete
                     && parsed.m_content.m_rows.empty()
                     && cursorBit(input)
                         == ac1024Frame.tableContentStartBit,
                 "AC1024 TABLE atomically withholds kUnknown semantics without advancing the public body cursor into the optional content");
    }
}

void testTableCadValueUnsupportedBuffers(TestContext& t) {
    for (const std::int32_t dataType : {128, 256}) {
        R2007TableContentObjectFrame ac1021Frame;
        const bool ac1021Built = makeR2007TableContentObjectFrame(
            ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, dataType);
        t.expect(ac1021Built,
                 "AC1021 TABLECONTENT unsupported buffer type "
                     + std::to_string(dataType) + " vector builds");
        if (ac1021Built) {
            dwgBuffer input(ac1021Frame.bytes.data(),
                            ac1021Frame.bytes.size());
            TableContentObjectCodecProbe parsed;
            const bool read = parsed.parseDwg(
                DRW::AC1021, &input, ac1021Frame.handleBits);
            t.expect(!read && !input.isGood() && !parsed.m_parseComplete,
                     "AC1021 TABLECONTENT refuses unsupported buffer type "
                         + std::to_string(dataType)
                         + " without guessing its payload layout");
        }

        R2010EmbeddedTableFrame ac1024Frame;
        const bool ac1024Built = makeR2010EmbeddedTableCellStateFlagFrame(
            ac1024Frame, 0, 1, 1, 0, dataType);
        t.expect(ac1024Built,
                 "AC1024 TABLE unsupported buffer type "
                     + std::to_string(dataType) + " vector builds");
        if (ac1024Built) {
            DRW_TextCodec codec;
            codec.setVersion(DRW::AC1024, false);
            dwgBuffer input(ac1024Frame.bytes.data(),
                            ac1024Frame.bytes.size(), &codec);
            TableDwgCodecProbe parsed;
            const bool read = parsed.parseDwg(
                DRW::AC1024, &input, ac1024Frame.handleBits);
            t.expect(read && input.isGood() && parsed.m_hasSemanticContent
                         && !parsed.m_semanticContentComplete
                         && parsed.m_content.m_rows.empty()
                         && cursorBit(input)
                             == ac1024Frame.tableContentStartBit,
                     "AC1024 TABLE atomically withholds unsupported buffer type "
                         + std::to_string(dataType)
                         + " at the optional-content boundary");
        }
    }
}

void testR2010EmbeddedTableContentLimitsAndReferences(
        TestContext& t, const R2010EmbeddedTableFrame& frame,
        DRW_TextCodec& codec);

void testR2010EmbeddedTableContentVector(TestContext& t) {
    R2010EmbeddedTableFrame frame;
    const bool built = makeR2010EmbeddedTableFrame(frame);
    t.expect(built,
             "AC1024 embedded TABLECONTENT vector builds from ODA field order");
    if (!built)
        return;

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    TableDwgCodecProbe table;
    const bool parsed = table.parseDwg(
        DRW::AC1024, &input, frame.handleBits);
    const DRW_TableCell* cell = table.m_content.m_rows.size() == 1u
        && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    const DRW_TableCellContent* content =
        cell != nullptr && cell->m_contents.size() == 1u
            ? &cell->m_contents.front() : nullptr;
    const bool complete = parsed && input.isGood()
        && table.m_hasSemanticContent && table.m_semanticContentComplete;
    t.expect(complete,
             "AC1024 TABLE parses its inline TABLECONTENT independently of AC1021 object route");
    t.expect(complete && table.m_content.m_name == "TableName2010"
                 && table.m_content.m_description == "Description2010"
                 && table.m_content.m_columns.size() == 1u
                 && table.m_content.m_columns.front().m_name == "Column2010"
                 && table.m_content.m_columns.front().m_width == 12.5,
             "AC1024 inline TABLECONTENT preserves name, description, and column data");
    t.expect(complete && cell != nullptr && cell->m_toolTip == "Tooltip2010"
                 && content != nullptr && content->m_type == 1
                 && content->m_value.m_dataType == 2
                 && content->m_value.m_value.d_val() == 42.5
                 && content->m_value.m_formatString == "0.00"
                 && content->m_value.m_valueString == "42.50",
             "AC1024 inline TABLECONTENT preserves typed cell value and text stream");
    t.expect(complete && table.m_content.m_rows.front().m_height == 4.0
                 && table.m_tableStyleHandle == 0xA700u
                 && table.m_content.m_tableStyleHandle == 0xA700u
                 && cursorBit(input) == frame.tableDataEndBit,
             "AC1024 inline TABLECONTENT preserves style handle and stops at table tail boundary");

    testR2010EmbeddedTableContentLimitsAndReferences(t, frame, codec);
}

void testR2010EmbeddedTableOverLimitContentCounts(TestContext& t,
        const R2010EmbeddedTableFrame& frame, DRW_TextCodec& codec) {
    R2010EmbeddedTableFrame overLimitColumnFrame;
    const bool overLimitColumnBuilt = makeR2010EmbeddedTableFrame(
        overLimitColumnFrame, 1001u);
    t.expect(overLimitColumnBuilt,
             "AC1024 inline TABLE over-limit column-count control builds");
    if (overLimitColumnBuilt) {
        t.expect(sameR2010TableExceptCount(
                     frame, frame.columnCountStartBit,
                     frame.columnCountEndBit, overLimitColumnFrame,
                     overLimitColumnFrame.columnCountStartBit,
                     overLimitColumnFrame.columnCountEndBit),
                 "AC1024 inline TABLE over-limit column count changes only the count field");

        TableDwgCodecProbe retried;
        dwgBuffer overLimitInput(overLimitColumnFrame.bytes.data(),
                                 overLimitColumnFrame.bytes.size(), &codec);
        const bool overLimitParsed = retried.parseDwg(
            DRW::AC1024, &overLimitInput, overLimitColumnFrame.handleBits);
        t.expect(overLimitParsed && overLimitInput.isGood()
                     && retried.m_hasSemanticContent
                     && !retried.m_semanticContentComplete
                     && retried.m_content.m_columns.empty()
                     && retried.m_content.m_rows.empty()
                     && cursorBit(overLimitInput)
                         == overLimitColumnFrame.tableContentStartBit,
                 "AC1024 inline TABLE over-limit column count preserves the committed entity prefix");

        dwgBuffer correctedInput(frame.bytes.data(), frame.bytes.size(),
                                 &codec);
        const bool correctedParsed = retried.parseDwg(
            DRW::AC1024, &correctedInput, frame.handleBits);
        t.expect(correctedParsed && correctedInput.isGood()
                     && retried.m_hasSemanticContent
                     && retried.m_semanticContentComplete
                     && retried.m_content.m_columns.size() == 1u
                     && retried.m_content.m_rows.size() == 1u
                     && retried.m_content.m_rows[0].m_cells.size() == 1u,
                 "AC1024 inline TABLE same-instance retry accepts corrected column count");
    }

    R2010EmbeddedTableFrame overLimitRowFrame;
    const bool overLimitRowBuilt = makeR2010EmbeddedTableFrame(
        overLimitRowFrame, 1u, 10001u);
    t.expect(overLimitRowBuilt,
             "AC1024 inline TABLE over-limit row-count control builds");
    if (overLimitRowBuilt) {
        t.expect(sameR2010TableExceptCount(
                     frame, frame.rowCountStartBit, frame.rowCountEndBit,
                     overLimitRowFrame, overLimitRowFrame.rowCountStartBit,
                     overLimitRowFrame.rowCountEndBit),
                 "AC1024 inline TABLE over-limit row count changes only the count field");

        TableDwgCodecProbe retried;
        dwgBuffer overLimitInput(overLimitRowFrame.bytes.data(),
                                 overLimitRowFrame.bytes.size(), &codec);
        const bool overLimitParsed = retried.parseDwg(
            DRW::AC1024, &overLimitInput, overLimitRowFrame.handleBits);
        t.expect(overLimitParsed && overLimitInput.isGood()
                     && retried.m_hasSemanticContent
                     && !retried.m_semanticContentComplete
                     && retried.m_content.m_columns.empty()
                     && retried.m_content.m_rows.empty()
                     && cursorBit(overLimitInput)
                         == overLimitRowFrame.tableContentStartBit,
                 "AC1024 inline TABLE over-limit row count preserves the committed entity prefix");

        dwgBuffer correctedInput(frame.bytes.data(), frame.bytes.size(),
                                 &codec);
        const bool correctedParsed = retried.parseDwg(
            DRW::AC1024, &correctedInput, frame.handleBits);
        t.expect(correctedParsed && correctedInput.isGood()
                     && retried.m_hasSemanticContent
                     && retried.m_semanticContentComplete
                     && retried.m_content.m_columns.size() == 1u
                     && retried.m_content.m_rows.size() == 1u
                     && retried.m_content.m_rows[0].m_cells.size() == 1u,
                 "AC1024 inline TABLE same-instance retry accepts corrected row count");
    }

    R2010EmbeddedTableFrame overLimitCellFrame;
    const bool overLimitCellBuilt = makeR2010EmbeddedTableFrame(
        overLimitCellFrame, 1u, 1u, 1001u);
    t.expect(overLimitCellBuilt,
             "AC1024 inline TABLE over-limit row-cell-count control builds");
    if (overLimitCellBuilt) {
        t.expect(sameR2010TableExceptCount(
                     frame, frame.rowCellCountStartBit,
                     frame.rowCellCountEndBit, overLimitCellFrame,
                     overLimitCellFrame.rowCellCountStartBit,
                     overLimitCellFrame.rowCellCountEndBit),
                 "AC1024 inline TABLE over-limit row-cell count changes only the count field");

        TableDwgCodecProbe retried;
        dwgBuffer overLimitInput(overLimitCellFrame.bytes.data(),
                                 overLimitCellFrame.bytes.size(), &codec);
        const bool overLimitParsed = retried.parseDwg(
            DRW::AC1024, &overLimitInput, overLimitCellFrame.handleBits);
        t.expect(overLimitParsed && overLimitInput.isGood()
                     && retried.m_hasSemanticContent
                     && !retried.m_semanticContentComplete
                     && retried.m_content.m_columns.empty()
                     && retried.m_content.m_rows.empty()
                     && cursorBit(overLimitInput)
                         == overLimitCellFrame.tableContentStartBit,
                 "AC1024 inline TABLE over-limit row-cell count preserves the committed entity prefix");

        dwgBuffer correctedInput(frame.bytes.data(), frame.bytes.size(),
                                 &codec);
        const bool correctedParsed = retried.parseDwg(
            DRW::AC1024, &correctedInput, frame.handleBits);
        t.expect(correctedParsed && correctedInput.isGood()
                     && retried.m_hasSemanticContent
                     && retried.m_semanticContentComplete
                     && retried.m_content.m_columns.size() == 1u
                     && retried.m_content.m_rows.size() == 1u
                     && retried.m_content.m_rows[0].m_cells.size() == 1u,
                 "AC1024 inline TABLE same-instance retry accepts corrected row-cell count");
    }

    R2010EmbeddedTableFrame overLimitCellContentFrame;
    const bool overLimitCellContentBuilt = makeR2010EmbeddedTableFrame(
        overLimitCellContentFrame, 1u, 1u, 1u, 0u, 0u, 0u, 100001u);
    t.expect(overLimitCellContentBuilt,
             "AC1024 inline TABLE over-limit cell-content-count control builds");
    if (overLimitCellContentBuilt) {
        t.expect(sameR2010TableExceptCount(
                     frame, frame.cellContentCountStartBit,
                     frame.cellContentCountEndBit, overLimitCellContentFrame,
                     overLimitCellContentFrame.cellContentCountStartBit,
                     overLimitCellContentFrame.cellContentCountEndBit),
                 "AC1024 inline TABLE over-limit cell-content count changes only the count field");

        TableDwgCodecProbe retried;
        dwgBuffer overLimitInput(overLimitCellContentFrame.bytes.data(),
                                 overLimitCellContentFrame.bytes.size(),
                                 &codec);
        const bool overLimitParsed = retried.parseDwg(
            DRW::AC1024, &overLimitInput,
            overLimitCellContentFrame.handleBits);
        t.expect(overLimitParsed && overLimitInput.isGood()
                     && retried.m_hasSemanticContent
                     && !retried.m_semanticContentComplete
                     && retried.m_content.m_columns.empty()
                     && retried.m_content.m_rows.empty()
                     && cursorBit(overLimitInput)
                         == overLimitCellContentFrame.tableContentStartBit,
                 "AC1024 inline TABLE over-limit cell-content count preserves the committed entity prefix");

        dwgBuffer correctedInput(frame.bytes.data(), frame.bytes.size(),
                                 &codec);
        const bool correctedParsed = retried.parseDwg(
            DRW::AC1024, &correctedInput, frame.handleBits);
        t.expect(correctedParsed && correctedInput.isGood()
                     && retried.m_hasSemanticContent
                     && retried.m_semanticContentComplete
                     && retried.m_content.m_columns.size() == 1u
                     && retried.m_content.m_rows.size() == 1u
                     && retried.m_content.m_rows[0].m_cells.size() == 1u
                     && retried.m_content.m_rows[0].m_cells[0]
                            .m_contents.size() == 1u,
                 "AC1024 inline TABLE same-instance retry accepts corrected cell-content count");
    }

    R2010EmbeddedTableFrame overLimitColumnCustomItemFrame;
    const bool overLimitColumnCustomItemBuilt =
        makeR2010EmbeddedTableFrame(
            overLimitColumnCustomItemFrame, 1u, 1u, 1u, 100001u);
    t.expect(overLimitColumnCustomItemBuilt,
             "AC1024 inline TABLE over-limit column custom-item-count control builds");
    if (overLimitColumnCustomItemBuilt) {
        t.expect(sameR2010TableExceptCount(
                     frame, frame.columnCustomItemCountStartBit,
                     frame.columnCustomItemCountEndBit,
                     overLimitColumnCustomItemFrame,
                     overLimitColumnCustomItemFrame.columnCustomItemCountStartBit,
                     overLimitColumnCustomItemFrame.columnCustomItemCountEndBit),
                 "AC1024 inline TABLE over-limit column custom-item count changes only the count field");

        TableDwgCodecProbe retried;
        dwgBuffer overLimitInput(overLimitColumnCustomItemFrame.bytes.data(),
                                 overLimitColumnCustomItemFrame.bytes.size(),
                                 &codec);
        const bool overLimitParsed = retried.parseDwg(
            DRW::AC1024, &overLimitInput,
            overLimitColumnCustomItemFrame.handleBits);
        t.expect(overLimitParsed && overLimitInput.isGood()
                     && retried.m_hasSemanticContent
                     && !retried.m_semanticContentComplete
                     && retried.m_content.m_columns.empty()
                     && retried.m_content.m_rows.empty()
                     && cursorBit(overLimitInput)
                         == overLimitColumnCustomItemFrame.tableContentStartBit,
                 "AC1024 inline TABLE over-limit column custom-item count preserves the committed entity prefix");

        dwgBuffer correctedInput(frame.bytes.data(), frame.bytes.size(),
                                 &codec);
        const bool correctedParsed = retried.parseDwg(
            DRW::AC1024, &correctedInput, frame.handleBits);
        t.expect(correctedParsed && correctedInput.isGood()
                     && retried.m_hasSemanticContent
                     && retried.m_semanticContentComplete
                     && retried.m_content.m_columns.size() == 1u
                     && retried.m_content.m_rows.size() == 1u
                     && retried.m_content.m_rows[0].m_cells.size() == 1u
                     && retried.m_content.m_rows[0].m_cells[0]
                            .m_contents.size() == 1u,
                 "AC1024 inline TABLE same-instance retry accepts corrected column custom-item count");
    }

    R2010EmbeddedTableFrame overLimitCellCustomItemFrame;
    const bool overLimitCellCustomItemBuilt = makeR2010EmbeddedTableFrame(
        overLimitCellCustomItemFrame, 1u, 1u, 1u, 0u, 0u, 100001u);
    t.expect(overLimitCellCustomItemBuilt,
             "AC1024 inline TABLE over-limit cell custom-item-count control builds");
    if (overLimitCellCustomItemBuilt) {
        t.expect(sameR2010TableExceptCount(
                     frame, frame.cellCustomItemCountStartBit,
                     frame.cellCustomItemCountEndBit,
                     overLimitCellCustomItemFrame,
                     overLimitCellCustomItemFrame.cellCustomItemCountStartBit,
                     overLimitCellCustomItemFrame.cellCustomItemCountEndBit),
                 "AC1024 inline TABLE over-limit cell custom-item count changes only the count field");

        TableDwgCodecProbe retried;
        dwgBuffer overLimitInput(overLimitCellCustomItemFrame.bytes.data(),
                                 overLimitCellCustomItemFrame.bytes.size(),
                                 &codec);
        const bool overLimitParsed = retried.parseDwg(
            DRW::AC1024, &overLimitInput,
            overLimitCellCustomItemFrame.handleBits);
        t.expect(overLimitParsed && overLimitInput.isGood()
                     && retried.m_hasSemanticContent
                     && !retried.m_semanticContentComplete
                     && retried.m_content.m_columns.empty()
                     && retried.m_content.m_rows.empty()
                     && cursorBit(overLimitInput)
                         == overLimitCellCustomItemFrame.tableContentStartBit,
                 "AC1024 inline TABLE over-limit cell custom-item count preserves the committed entity prefix");

        dwgBuffer correctedInput(frame.bytes.data(), frame.bytes.size(),
                                 &codec);
        const bool correctedParsed = retried.parseDwg(
            DRW::AC1024, &correctedInput, frame.handleBits);
        t.expect(correctedParsed && correctedInput.isGood()
                     && retried.m_hasSemanticContent
                     && retried.m_semanticContentComplete
                     && retried.m_content.m_columns.size() == 1u
                     && retried.m_content.m_rows.size() == 1u
                     && retried.m_content.m_rows[0].m_cells.size() == 1u
                     && retried.m_content.m_rows[0].m_cells[0]
                            .m_contents.size() == 1u,
                 "AC1024 inline TABLE same-instance retry accepts corrected cell custom-item count");
    }


}

void testR2010EmbeddedTableOverLimitOwnedRecordCounts(TestContext& t,
        const R2010EmbeddedTableFrame& frame, DRW_TextCodec& codec) {
    R2010EmbeddedTableFrame overLimitRowCustomItemFrame;
    const bool overLimitRowCustomItemBuilt = makeR2010EmbeddedTableFrame(
        overLimitRowCustomItemFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u,
        100001u);
    t.expect(overLimitRowCustomItemBuilt,
             "AC1024 inline TABLE over-limit row custom-item-count control builds");
    if (overLimitRowCustomItemBuilt) {
        t.expect(sameR2010TableExceptCount(
                     frame, frame.rowCustomItemCountStartBit,
                     frame.rowCustomItemCountEndBit,
                     overLimitRowCustomItemFrame,
                     overLimitRowCustomItemFrame.rowCustomItemCountStartBit,
                     overLimitRowCustomItemFrame.rowCustomItemCountEndBit),
                 "AC1024 inline TABLE over-limit row custom-item count changes only the count field");

        TableDwgCodecProbe retried;
        dwgBuffer overLimitInput(overLimitRowCustomItemFrame.bytes.data(),
                                 overLimitRowCustomItemFrame.bytes.size(),
                                 &codec);
        const bool overLimitParsed = retried.parseDwg(
            DRW::AC1024, &overLimitInput,
            overLimitRowCustomItemFrame.handleBits);
        t.expect(overLimitParsed && overLimitInput.isGood()
                     && retried.m_hasSemanticContent
                     && !retried.m_semanticContentComplete
                     && retried.m_content.m_columns.empty()
                     && retried.m_content.m_rows.empty()
                     && cursorBit(overLimitInput)
                         == overLimitRowCustomItemFrame.tableContentStartBit,
                 "AC1024 inline TABLE over-limit row custom-item count preserves the committed entity prefix");

        dwgBuffer correctedInput(frame.bytes.data(), frame.bytes.size(),
                                 &codec);
        const bool correctedParsed = retried.parseDwg(
            DRW::AC1024, &correctedInput, frame.handleBits);
        t.expect(correctedParsed && correctedInput.isGood()
                     && retried.m_hasSemanticContent
                     && retried.m_semanticContentComplete
                     && retried.m_content.m_columns.size() == 1u
                     && retried.m_content.m_rows.size() == 1u
                     && retried.m_content.m_rows[0].m_cells.size() == 1u
                     && retried.m_content.m_rows[0].m_cells[0]
                            .m_contents.size() == 1u,
                 "AC1024 inline TABLE same-instance retry accepts corrected row custom-item count");
    }

    R2010EmbeddedTableFrame overLimitCellAttributeFrame;
    const bool overLimitCellAttributeBuilt = makeR2010EmbeddedTableFrame(
        overLimitCellAttributeFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u,
        0u, 10001u);
    t.expect(overLimitCellAttributeBuilt,
             "AC1024 inline TABLE over-limit cell-attribute-count control builds");
    if (overLimitCellAttributeBuilt) {
        t.expect(sameR2010TableExceptCount(
                     frame, frame.cellAttributeCountStartBit,
                     frame.cellAttributeCountEndBit,
                     overLimitCellAttributeFrame,
                     overLimitCellAttributeFrame.cellAttributeCountStartBit,
                     overLimitCellAttributeFrame.cellAttributeCountEndBit),
                 "AC1024 inline TABLE over-limit cell-attribute count changes only the count field");

        TableDwgCodecProbe retried;
        dwgBuffer overLimitInput(overLimitCellAttributeFrame.bytes.data(),
                                 overLimitCellAttributeFrame.bytes.size(),
                                 &codec);
        const bool overLimitParsed = retried.parseDwg(
            DRW::AC1024, &overLimitInput,
            overLimitCellAttributeFrame.handleBits);
        t.expect(overLimitParsed && overLimitInput.isGood()
                     && retried.m_hasSemanticContent
                     && !retried.m_semanticContentComplete
                     && retried.m_content.m_columns.empty()
                     && retried.m_content.m_rows.empty()
                     && cursorBit(overLimitInput)
                         == overLimitCellAttributeFrame.tableContentStartBit,
                 "AC1024 inline TABLE over-limit cell-attribute count preserves the committed entity prefix");

        dwgBuffer correctedInput(frame.bytes.data(), frame.bytes.size(),
                                 &codec);
        const bool correctedParsed = retried.parseDwg(
            DRW::AC1024, &correctedInput, frame.handleBits);
        t.expect(correctedParsed && correctedInput.isGood()
                     && retried.m_hasSemanticContent
                     && retried.m_semanticContentComplete
                     && retried.m_content.m_columns.size() == 1u
                     && retried.m_content.m_rows.size() == 1u
                     && retried.m_content.m_rows[0].m_cells.size() == 1u
                     && retried.m_content.m_rows[0].m_cells[0]
                            .m_contents.size() == 1u,
                 "AC1024 inline TABLE same-instance retry accepts corrected cell-attribute count");
    }

    R2010EmbeddedTableFrame overLimitFieldReferenceFrame;
    const bool overLimitFieldReferenceBuilt = makeR2010EmbeddedTableFrame(
        overLimitFieldReferenceFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u,
        0u, 0u, 0, 0xA710u, false, 100001u, 0u);
    t.expect(overLimitFieldReferenceBuilt,
             "AC1024 inline TABLE over-limit field-reference-count control builds");
    if (overLimitFieldReferenceBuilt) {
        t.expect(sameR2010TableExceptCount(
                     frame, frame.fieldReferenceCountStartBit,
                     frame.fieldReferenceCountEndBit,
                     overLimitFieldReferenceFrame,
                     overLimitFieldReferenceFrame.fieldReferenceCountStartBit,
                     overLimitFieldReferenceFrame.fieldReferenceCountEndBit),
                 "AC1024 inline TABLE over-limit field-reference count changes only the count field");

        TableDwgCodecProbe retried;
        dwgBuffer overLimitInput(overLimitFieldReferenceFrame.bytes.data(),
                                 overLimitFieldReferenceFrame.bytes.size(),
                                 &codec);
        const bool overLimitParsed = retried.parseDwg(
            DRW::AC1024, &overLimitInput,
            overLimitFieldReferenceFrame.handleBits);
        t.expect(overLimitParsed && overLimitInput.isGood()
                     && retried.m_hasSemanticContent
                     && !retried.m_semanticContentComplete
                     && retried.m_content.m_columns.empty()
                     && retried.m_content.m_rows.empty()
                     && cursorBit(overLimitInput)
                         == overLimitFieldReferenceFrame.tableContentStartBit,
                 "AC1024 inline TABLE over-limit field-reference count preserves the committed entity prefix");

        dwgBuffer correctedInput(frame.bytes.data(), frame.bytes.size(),
                                 &codec);
        const bool correctedParsed = retried.parseDwg(
            DRW::AC1024, &correctedInput, frame.handleBits);
        t.expect(correctedParsed && correctedInput.isGood()
                     && retried.m_hasSemanticContent
                     && retried.m_semanticContentComplete
                     && retried.m_content.m_columns.size() == 1u
                     && retried.m_content.m_rows.size() == 1u
                     && retried.m_content.m_rows[0].m_cells.size() == 1u
                     && retried.m_content.m_rows[0].m_cells[0]
                            .m_contents.size() == 1u,
                 "AC1024 inline TABLE same-instance retry accepts corrected field-reference count");
    }

    R2010EmbeddedTableFrame overLimitMergedRangeFrame;
    const bool overLimitMergedRangeBuilt = makeR2010EmbeddedTableFrame(
        overLimitMergedRangeFrame, 1u, 1u, 1u, 0u, 100001u);
    t.expect(overLimitMergedRangeBuilt,
             "AC1024 inline TABLE over-limit merged-range-count control builds");
    if (overLimitMergedRangeBuilt) {
        t.expect(sameR2010TableExceptCount(
                     frame, frame.mergedRangeCountStartBit,
                     frame.mergedRangeCountEndBit,
                     overLimitMergedRangeFrame,
                     overLimitMergedRangeFrame.mergedRangeCountStartBit,
                     overLimitMergedRangeFrame.mergedRangeCountEndBit),
                 "AC1024 inline TABLE over-limit merged-range count changes only the count field");

        TableDwgCodecProbe retried;
        dwgBuffer overLimitInput(overLimitMergedRangeFrame.bytes.data(),
                                 overLimitMergedRangeFrame.bytes.size(),
                                 &codec);
        const bool overLimitParsed = retried.parseDwg(
            DRW::AC1024, &overLimitInput,
            overLimitMergedRangeFrame.handleBits);
        t.expect(overLimitParsed && overLimitInput.isGood()
                     && retried.m_hasSemanticContent
                     && !retried.m_semanticContentComplete
                     && retried.m_content.m_columns.empty()
                     && retried.m_content.m_rows.empty()
                     && cursorBit(overLimitInput)
                         == overLimitMergedRangeFrame.tableContentStartBit,
                 "AC1024 inline TABLE over-limit merged-range count preserves the committed entity prefix");

        dwgBuffer correctedInput(frame.bytes.data(), frame.bytes.size(),
                                 &codec);
        const bool correctedParsed = retried.parseDwg(
            DRW::AC1024, &correctedInput, frame.handleBits);
        t.expect(correctedParsed && correctedInput.isGood()
                     && retried.m_hasSemanticContent
                     && retried.m_semanticContentComplete
                     && retried.m_content.m_columns.size() == 1u
                     && retried.m_content.m_rows.size() == 1u
                     && retried.m_content.m_rows[0].m_cells.size() == 1u
                     && retried.m_content.m_rows[0].m_cells[0]
                            .m_contents.size() == 1u,
                 "AC1024 inline TABLE same-instance retry accepts corrected merged-range count");
    }


}

void testR2010EmbeddedTableReferenceProfiles(TestContext& t,
        const R2010EmbeddedTableFrame& frame, DRW_TextCodec& codec) {
    const auto buildReferenceContentFrame = [](
            R2010EmbeddedTableFrame& referenceFrame,
            std::int32_t contentType, std::uint8_t handleRole) {
        return makeR2010EmbeddedTableFrame(
            referenceFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u,
            0, 0xA710u, false, 0u, 0u, DRW::DwgHardOwnership,
            TablePlacement{}, contentType, handleRole);
    };
    for (const std::int32_t contentType : {2, 4}) {
        R2010EmbeddedTableFrame referenceContentFrame;
        const bool referenceContentBuilt = buildReferenceContentFrame(
            referenceContentFrame, contentType, DRW::DwgHardPointer);
        t.expect(referenceContentBuilt,
                 "AC1024 inline FIELD/block cell-content hard-pointer vector builds");
        if (!referenceContentBuilt)
            continue;
        dwgBuffer referenceContentInput(referenceContentFrame.bytes.data(),
                                        referenceContentFrame.bytes.size(),
                                        &codec);
        TableDwgCodecProbe referenceContentTable;
        const bool referenceContentParsed = referenceContentTable.parseDwg(
            DRW::AC1024, &referenceContentInput,
            referenceContentFrame.handleBits);
        const DRW_TableCell* referenceCell =
            referenceContentTable.m_content.m_rows.size() == 1u
                && referenceContentTable.m_content.m_rows.front()
                       .m_cells.size() == 1u
            ? &referenceContentTable.m_content.m_rows.front().m_cells.front()
            : nullptr;
        t.expect(referenceContentParsed && referenceContentInput.isGood()
                     && referenceContentTable.m_semanticContentComplete
                     && referenceCell != nullptr
                     && referenceCell->m_contents.size() == 1u
                     && referenceCell->m_contents.front().m_type == contentType
                     && referenceCell->m_contents.front().m_handle == 0xA720u
                     && cursorBit(referenceContentInput)
                         == referenceContentFrame.tableDataEndBit,
                 "AC1024 inline FIELD/block cell content accepts the documented hard-pointer role");

        R2010EmbeddedTableFrame wrongContentRoleFrame;
        const bool wrongContentRoleBuilt = buildReferenceContentFrame(
            wrongContentRoleFrame, contentType, DRW::DwgSoftPointer);
        t.expect(wrongContentRoleBuilt,
                 "AC1024 inline FIELD/block cell-content wrong-role vector builds");
        if (!wrongContentRoleBuilt)
            continue;
        dwgBuffer wrongContentRoleInput(wrongContentRoleFrame.bytes.data(),
                                        wrongContentRoleFrame.bytes.size(),
                                        &codec);
        TableDwgCodecProbe wrongContentRoleTable;
        const bool wrongContentRoleParsed = wrongContentRoleTable.parseDwg(
            DRW::AC1024, &wrongContentRoleInput,
            wrongContentRoleFrame.handleBits);
        t.expect(wrongContentRoleParsed && wrongContentRoleInput.isGood()
                     && wrongContentRoleTable.m_hasSemanticContent
                     && !wrongContentRoleTable.m_semanticContentComplete
                     && wrongContentRoleTable.m_content.m_columns.empty()
                     && wrongContentRoleTable.m_content.m_rows.empty()
                     && cursorBit(wrongContentRoleInput)
                         == wrongContentRoleFrame.tableContentStartBit,
                 "AC1024 inline FIELD/block cell content rejects a non-hard-pointer role and preserves only the validated entity prefix");
    }

    R2010EmbeddedTableFrame fieldReferenceFrame;
    const bool fieldReferenceBuilt = makeR2010EmbeddedTableFrame(
        fieldReferenceFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u,
        0, 0xA710u, false, 1u, 1u);
    t.expect(fieldReferenceBuilt,
             "AC1024 TABLE field-reference ownership vector builds");
    if (fieldReferenceBuilt) {
        dwgBuffer fieldReferenceInput(fieldReferenceFrame.bytes.data(),
                                      fieldReferenceFrame.bytes.size(), &codec);
        TableDwgCodecProbe fieldReferenceTable;
        const bool fieldReferenceParsed = fieldReferenceTable.parseDwg(
            DRW::AC1024, &fieldReferenceInput, fieldReferenceFrame.handleBits);
        t.expect(fieldReferenceParsed && fieldReferenceInput.isGood()
                     && fieldReferenceTable.m_semanticContentComplete
                     && fieldReferenceTable.m_content.m_fieldHandles
                         == std::vector<std::uint32_t>{0xA800u}
                     && fieldReferenceTable.m_content.m_tableStyleHandle
                         == 0xA700u
                     && cursorBit(fieldReferenceInput)
                         == fieldReferenceFrame.tableDataEndBit,
                 "AC1024 TABLE accepts a hard-owned field reference and preserves following style framing");
    }

    const auto checkDroppedCellPayload = [&t, &codec](
        std::uint32_t attributeCount, bool linkedData, const char* label) {
        R2010EmbeddedTableFrame incompleteFrame;
        const bool incompleteBuilt = makeR2010EmbeddedTableFrame(
            incompleteFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u,
            attributeCount, linkedData);
        t.expect(incompleteBuilt, label);
        if (!incompleteBuilt)
            return;

        dwgBuffer incompleteInput(incompleteFrame.bytes.data(),
                                  incompleteFrame.bytes.size(), &codec);
        TableDwgCodecProbe incompleteTable;
        const bool prefixCommitted = incompleteTable.parseDwg(
            DRW::AC1024, &incompleteInput, incompleteFrame.handleBits);
        t.expect(prefixCommitted && incompleteInput.isGood()
                     && incompleteTable.m_hasSemanticContent
                     && !incompleteTable.m_semanticContentComplete
                     && incompleteTable.m_content.m_columns.empty()
                     && incompleteTable.m_content.m_rows.empty()
                     && cursorBit(incompleteInput)
                         == incompleteFrame.tableContentStartBit,
                 "AC1024 TABLE keeps the validated entity prefix but does not publish semantically incomplete TABLECONTENT");
    };
    checkDroppedCellPayload(0u, true,
        "AC1024 TABLE linked-cell data loss-guard vector builds");
    checkDroppedCellPayload(1u, false,
        "AC1024 TABLE cell-attribute data loss-guard vector builds");

    R2010EmbeddedTableFrame multiContentAttributeFrame;
    const bool multiContentAttributeBuilt = makeR2010EmbeddedTableFrame(
        multiContentAttributeFrame, 1u, 1u, 1u, 0u, 0u, 0u, 2u,
        0u, 0u, 0, 0xA710u, true);
    t.expect(multiContentAttributeBuilt,
             "AC1024 TABLE multi-content attribute fallback vector builds");
    if (multiContentAttributeBuilt) {
        dwgBuffer multiContentAttributeInput(
            multiContentAttributeFrame.bytes.data(),
            multiContentAttributeFrame.bytes.size(), &codec);
        TableDwgCodecProbe multiContentAttributeTable;
        const bool prefixCommitted = multiContentAttributeTable.parseDwg(
            DRW::AC1024, &multiContentAttributeInput,
            multiContentAttributeFrame.handleBits);
        t.expect(prefixCommitted && multiContentAttributeInput.isGood()
                     && multiContentAttributeTable.m_hasSemanticContent
                     && !multiContentAttributeTable.m_semanticContentComplete
                     && multiContentAttributeTable.m_content.m_columns.empty()
                     && multiContentAttributeTable.m_content.m_rows.empty()
                     && cursorBit(multiContentAttributeInput)
                         == multiContentAttributeFrame.tableContentStartBit,
                 "AC1024 TABLE keeps its validated prefix and atomically withholds multi-content attributed TABLECONTENT");
    }

    const auto checkPrefixFallback = [&t, &codec](
        R2010EmbeddedTableFrame& inputFrame, std::uint32_t handleLimit,
        const char* message) {
        dwgBuffer incompleteInput(inputFrame.bytes.data(),
                                  inputFrame.bytes.size(), &codec);
        TableDwgCodecProbe incompleteTable;
        const bool prefixCommitted = incompleteTable.parseDwg(
            DRW::AC1024, &incompleteInput, handleLimit);
        t.expect(prefixCommitted && incompleteInput.isGood()
                     && incompleteTable.m_hasSemanticContent
                     && !incompleteTable.m_semanticContentComplete
                     && incompleteTable.m_content.m_columns.empty()
                     && incompleteTable.m_content.m_rows.empty()
                     && cursorBit(incompleteInput)
                         == inputFrame.tableContentStartBit,
                 message);
    };
    R2010EmbeddedTableFrame wrongFieldReferenceRoleFrame;
    const bool wrongFieldReferenceRoleBuilt = makeR2010EmbeddedTableFrame(
        wrongFieldReferenceRoleFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u,
        0u, 0u, 0, 0xA710u, false, 1u, 1u, DRW::DwgSoftPointer);
    t.expect(wrongFieldReferenceRoleBuilt,
             "AC1024 TABLE wrong-role field-reference vector builds");
    if (wrongFieldReferenceRoleBuilt)
        checkPrefixFallback(wrongFieldReferenceRoleFrame,
            wrongFieldReferenceRoleFrame.handleBits,
            "AC1024 TABLE withholds content with a non-hard-owned field reference");

    R2010EmbeddedTableFrame shortFieldReferenceStreamFrame;
    const bool shortFieldReferenceStreamBuilt = makeR2010EmbeddedTableFrame(
        shortFieldReferenceStreamFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u,
        0u, 0u, 0, 0xA710u, false, 4u, 0u);
    t.expect(shortFieldReferenceStreamBuilt,
             "AC1024 TABLE field-reference count/handle-stream mismatch vector builds");
    if (shortFieldReferenceStreamBuilt)
        checkPrefixFallback(shortFieldReferenceStreamFrame,
            shortFieldReferenceStreamFrame.handleBits,
            "AC1024 TABLE rejects a field-reference count that cannot fit the remaining minimum handle bytes");

    R2010EmbeddedTableFrame nullLinkFrame;
    const bool nullLinkBuilt = makeR2010EmbeddedTableFrame(
        nullLinkFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 1, 0u);
    t.expect(nullLinkBuilt,
             "AC1024 TABLE null DATALINK handle vector builds");
    if (nullLinkBuilt)
        checkPrefixFallback(nullLinkFrame, nullLinkFrame.handleBits,
            "AC1024 TABLE keeps a null DATALINK reference distinct from a malformed handle stream");

    R2010EmbeddedTableFrame truncatedLinkFrame;
    const bool truncatedLinkBuilt = makeR2010EmbeddedTableFrame(
        truncatedLinkFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 1);
    t.expect(truncatedLinkBuilt,
             "AC1024 TABLE truncated DATALINK handle vector builds");
    if (truncatedLinkBuilt) {
        const std::size_t dataLinkHeaderByte =
            truncatedLinkFrame.handleStreamStartByte
            + static_cast<std::size_t>(
                truncatedLinkFrame.dataLinkHandleStartBit / 8u);
        const bool headerInFrame = dataLinkHeaderByte
            < truncatedLinkFrame.bytes.size();
        t.expect(headerInFrame,
                 "AC1024 TABLE DATALINK handle header lies in the generated frame");
        if (headerInFrame) {
            // Keep the hard-pointer role but claim a 15-byte payload, which
            // exceeds the remaining bounded handle stream and must fail the
            // handle read without invalidating the already-read TABLE prefix.
            truncatedLinkFrame.bytes[dataLinkHeaderByte] = 0x5Fu;
            checkPrefixFallback(truncatedLinkFrame,
                truncatedLinkFrame.handleBits,
                "AC1024 TABLE bounds a failed DATALINK handle read and keeps the validated prefix");
        }
    }

    R2010EmbeddedTableFrame invalidLinkFlagFrame;
    const bool invalidLinkFlagBuilt = makeR2010EmbeddedTableFrame(
        invalidLinkFlagFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 2);
    t.expect(invalidLinkFlagBuilt,
             "AC1024 TABLE non-Boolean linked-data flag vector builds");
    if (invalidLinkFlagBuilt)
        checkPrefixFallback(invalidLinkFlagFrame,
            invalidLinkFlagFrame.handleBits,
            "AC1024 TABLE rejects a non-Boolean linked-data flag without poisoning its validated prefix");


}

void testR2010EmbeddedTableRemainingBodyCountBounds(TestContext& t,
        const R2010EmbeddedTableFrame& frame, DRW_TextCodec& codec) {
    const auto checkRejectedColumnCount = [&t, &codec](
        std::uint32_t columnCount, const char* label) {
        R2010EmbeddedTableFrame malformedFrame;
        const bool malformedBuilt = makeR2010EmbeddedTableFrame(
            malformedFrame, columnCount);
        t.expect(malformedBuilt, label);
        if (!malformedBuilt)
            return;
        if (columnCount == 1000u) {
            const std::uint64_t countAndTailBits =
                malformedFrame.tableDataEndBit
                - malformedFrame.tableContentStartBit;
            t.expect(countAndTailBits
                         < static_cast<std::uint64_t>(columnCount) * 2u,
                     "AC1024 generated body cannot fit the minimum bits for its under-limit column count");
        }

        dwgBuffer malformedInput(malformedFrame.bytes.data(),
                                 malformedFrame.bytes.size(), &codec);
        TableDwgCodecProbe malformedTable;
        const bool prefixCommitted = malformedTable.parseDwg(
            DRW::AC1024, &malformedInput, malformedFrame.handleBits);
        t.expect(prefixCommitted && malformedInput.isGood()
                     && malformedTable.m_hasSemanticContent
                     && !malformedTable.m_semanticContentComplete
                     && malformedTable.m_content.m_columns.empty()
                     && malformedTable.m_content.m_rows.empty()
                     && cursorBit(malformedInput)
                         == malformedFrame.tableContentStartBit,
                 "AC1024 TABLE rejects an impossible column count without advancing the committed cursor");
    };
    checkRejectedColumnCount(1000u,
        "AC1024 TABLE remaining-body count-bound vector builds");
    checkRejectedColumnCount(1001u,
        "AC1024 TABLE maximum-count rejection vector builds");

    const auto checkRejectedRowCount = [&t, &codec](
        std::uint32_t rowCount, const char* label) {
        R2010EmbeddedTableFrame malformedFrame;
        const bool malformedBuilt = makeR2010EmbeddedTableFrame(
            malformedFrame, 1u, rowCount);
        t.expect(malformedBuilt, label);
        if (!malformedBuilt)
            return;
        if (rowCount == 1000u) {
            const std::uint64_t countAndTailBits =
                malformedFrame.tableDataEndBit
                - malformedFrame.rowCountStartBit;
            t.expect(countAndTailBits
                         < static_cast<std::uint64_t>(rowCount) * 2u,
                     "AC1024 generated body cannot fit the minimum bits for its under-limit row count");
        }

        dwgBuffer malformedInput(malformedFrame.bytes.data(),
                                 malformedFrame.bytes.size(), &codec);
        TableDwgCodecProbe malformedTable;
        const bool prefixCommitted = malformedTable.parseDwg(
            DRW::AC1024, &malformedInput, malformedFrame.handleBits);
        t.expect(prefixCommitted && malformedInput.isGood()
                     && malformedTable.m_hasSemanticContent
                     && !malformedTable.m_semanticContentComplete
                     && malformedTable.m_content.m_columns.empty()
                     && malformedTable.m_content.m_rows.empty()
                     && cursorBit(malformedInput)
                         == malformedFrame.tableContentStartBit,
                 "AC1024 TABLE rejects an impossible row count without advancing the committed cursor");
    };
    checkRejectedRowCount(1000u,
        "AC1024 TABLE remaining-body row-count vector builds");
    checkRejectedRowCount(10001u,
        "AC1024 TABLE maximum row-count rejection vector builds");

    const auto checkRejectedRowCellCount = [&t, &codec](
        std::uint32_t cellCount, const char* label) {
        R2010EmbeddedTableFrame malformedFrame;
        const bool malformedBuilt = makeR2010EmbeddedTableFrame(
            malformedFrame, 1u, 1u, cellCount);
        t.expect(malformedBuilt, label);
        if (!malformedBuilt)
            return;
        if (cellCount == 1000u) {
            const std::uint64_t countAndTailBits =
                malformedFrame.tableDataEndBit
                - malformedFrame.rowCellCountStartBit;
            t.expect(countAndTailBits
                         < static_cast<std::uint64_t>(cellCount) * 2u,
                     "AC1024 generated body cannot fit the minimum bits for its under-limit row cell count");
        }

        dwgBuffer malformedInput(malformedFrame.bytes.data(),
                                 malformedFrame.bytes.size(), &codec);
        TableDwgCodecProbe malformedTable;
        const bool prefixCommitted = malformedTable.parseDwg(
            DRW::AC1024, &malformedInput, malformedFrame.handleBits);
        t.expect(prefixCommitted && malformedInput.isGood()
                     && malformedTable.m_hasSemanticContent
                     && !malformedTable.m_semanticContentComplete
                     && malformedTable.m_content.m_columns.empty()
                     && malformedTable.m_content.m_rows.empty()
                     && cursorBit(malformedInput)
                         == malformedFrame.tableContentStartBit,
                 "AC1024 TABLE rejects an impossible row cell count without advancing the committed cursor");
    };
    checkRejectedRowCellCount(1000u,
        "AC1024 TABLE remaining-body row cell count vector builds");
    checkRejectedRowCellCount(1001u,
        "AC1024 TABLE maximum row cell count rejection vector builds");

    const auto checkRejectedColumnCustomItemCount = [&t, &codec](
        std::uint32_t itemCount, const char* label) {
        R2010EmbeddedTableFrame malformedFrame;
        const bool malformedBuilt = makeR2010EmbeddedTableFrame(
            malformedFrame, 1u, 1u, 1u, itemCount, 0u);
        t.expect(malformedBuilt, label);
        if (!malformedBuilt)
            return;
        if (itemCount == 100000u) {
            const std::uint64_t countAndTailBits =
                malformedFrame.tableDataEndBit
                - malformedFrame.columnCustomItemCountStartBit;
            t.expect(countAndTailBits
                         < static_cast<std::uint64_t>(itemCount) * 2u,
                     "AC1024 generated body cannot fit the minimum bits for its under-limit custom-item count");
        }

        dwgBuffer malformedInput(malformedFrame.bytes.data(),
                                 malformedFrame.bytes.size(), &codec);
        TableDwgCodecProbe malformedTable;
        const bool prefixCommitted = malformedTable.parseDwg(
            DRW::AC1024, &malformedInput, malformedFrame.handleBits);
        t.expect(prefixCommitted && malformedInput.isGood()
                     && malformedTable.m_hasSemanticContent
                     && !malformedTable.m_semanticContentComplete
                     && malformedTable.m_content.m_columns.empty()
                     && malformedTable.m_content.m_rows.empty()
                     && cursorBit(malformedInput)
                         == malformedFrame.tableContentStartBit,
                 "AC1024 TABLE rejects an impossible column custom-item count without advancing the committed cursor");
    };
    checkRejectedColumnCustomItemCount(100000u,
        "AC1024 TABLE remaining-body custom-item count vector builds");
    checkRejectedColumnCustomItemCount(100001u,
        "AC1024 TABLE maximum custom-item count rejection vector builds");

    const auto checkRejectedMergedRangeCount = [&t, &codec](
        std::uint32_t rangeCount, const char* label) {
        R2010EmbeddedTableFrame malformedFrame;
        const bool malformedBuilt = makeR2010EmbeddedTableFrame(
            malformedFrame, 1u, 1u, 1u, 0u, rangeCount);
        t.expect(malformedBuilt, label);
        if (!malformedBuilt)
            return;
        if (rangeCount == 100000u) {
            const std::uint64_t countAndTailBits =
                malformedFrame.tableDataEndBit
                - malformedFrame.mergedRangeCountStartBit;
            t.expect(countAndTailBits
                         < static_cast<std::uint64_t>(rangeCount) * 8u,
                     "AC1024 generated body cannot fit the minimum bits for its under-limit merged-range count");
        }

        dwgBuffer malformedInput(malformedFrame.bytes.data(),
                                 malformedFrame.bytes.size(), &codec);
        TableDwgCodecProbe malformedTable;
        const bool prefixCommitted = malformedTable.parseDwg(
            DRW::AC1024, &malformedInput, malformedFrame.handleBits);
        t.expect(prefixCommitted && malformedInput.isGood()
                     && malformedTable.m_hasSemanticContent
                     && !malformedTable.m_semanticContentComplete
                     && malformedTable.m_content.m_columns.empty()
                     && malformedTable.m_content.m_rows.empty()
                     && cursorBit(malformedInput)
                         == malformedFrame.tableContentStartBit,
                 "AC1024 TABLE rejects an impossible merged-range count without advancing the committed cursor");
    };
    checkRejectedMergedRangeCount(100000u,
        "AC1024 TABLE remaining-body merged-range count vector builds");
    checkRejectedMergedRangeCount(100001u,
        "AC1024 TABLE maximum merged-range count rejection vector builds");

    const auto checkRejectedCellCustomItemCount = [&t, &codec](
        std::uint32_t itemCount, const char* label) {
        R2010EmbeddedTableFrame malformedFrame;
        const bool malformedBuilt = makeR2010EmbeddedTableFrame(
            malformedFrame, 1u, 1u, 1u, 0u, 0u, itemCount, 1u);
        t.expect(malformedBuilt, label);
        if (!malformedBuilt)
            return;
        if (itemCount == 100000u) {
            const std::uint64_t countAndTailBits =
                malformedFrame.tableDataEndBit
                - malformedFrame.cellCustomItemCountStartBit;
            t.expect(countAndTailBits
                         < static_cast<std::uint64_t>(itemCount) * 2u,
                     "AC1024 generated body cannot fit the minimum bits for its under-limit cell custom-item count");
        }

        dwgBuffer malformedInput(malformedFrame.bytes.data(),
                                 malformedFrame.bytes.size(), &codec);
        TableDwgCodecProbe malformedTable;
        const bool prefixCommitted = malformedTable.parseDwg(
            DRW::AC1024, &malformedInput, malformedFrame.handleBits);
        t.expect(prefixCommitted && malformedInput.isGood()
                     && malformedTable.m_hasSemanticContent
                     && !malformedTable.m_semanticContentComplete
                     && malformedTable.m_content.m_columns.empty()
                     && malformedTable.m_content.m_rows.empty()
                     && cursorBit(malformedInput)
                         == malformedFrame.tableContentStartBit,
                 "AC1024 TABLE rejects an impossible cell custom-item count without advancing the committed cursor");
    };
    checkRejectedCellCustomItemCount(100000u,
        "AC1024 TABLE remaining-body cell custom-item count vector builds");
    checkRejectedCellCustomItemCount(100001u,
        "AC1024 TABLE maximum cell custom-item count rejection vector builds");

    const auto checkRejectedCellContentCount = [&t, &codec](
        std::uint32_t contentCount, const char* label) {
        R2010EmbeddedTableFrame malformedFrame;
        const bool malformedBuilt = makeR2010EmbeddedTableFrame(
            malformedFrame, 1u, 1u, 1u, 0u, 0u, 0u, contentCount);
        t.expect(malformedBuilt, label);
        if (!malformedBuilt)
            return;
        if (contentCount == 100000u) {
            const std::uint64_t countAndTailBits =
                malformedFrame.tableDataEndBit
                - malformedFrame.cellContentCountStartBit;
            t.expect(countAndTailBits
                         < static_cast<std::uint64_t>(contentCount) * 2u,
                     "AC1024 generated body cannot fit the minimum bits for its under-limit cell-content count");
        }

        dwgBuffer malformedInput(malformedFrame.bytes.data(),
                                 malformedFrame.bytes.size(), &codec);
        TableDwgCodecProbe malformedTable;
        const bool prefixCommitted = malformedTable.parseDwg(
            DRW::AC1024, &malformedInput, malformedFrame.handleBits);
        t.expect(prefixCommitted && malformedInput.isGood()
                     && malformedTable.m_hasSemanticContent
                     && !malformedTable.m_semanticContentComplete
                     && malformedTable.m_content.m_columns.empty()
                     && malformedTable.m_content.m_rows.empty()
                     && cursorBit(malformedInput)
                         == malformedFrame.tableContentStartBit,
                 "AC1024 TABLE rejects an impossible cell-content count without advancing the committed cursor");
    };
    checkRejectedCellContentCount(100000u,
        "AC1024 TABLE remaining-body cell-content count vector builds");
    checkRejectedCellContentCount(100001u,
        "AC1024 TABLE maximum cell-content count rejection vector builds");

    const auto checkRejectedRowCustomItemCount = [&t, &codec](
        std::uint32_t itemCount, const char* label) {
        R2010EmbeddedTableFrame malformedFrame;
        const bool malformedBuilt = makeR2010EmbeddedTableFrame(
            malformedFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, itemCount);
        t.expect(malformedBuilt, label);
        if (!malformedBuilt)
            return;
        if (itemCount == 100000u) {
            const std::uint64_t countAndTailBits =
                malformedFrame.tableDataEndBit
                - malformedFrame.rowCustomItemCountStartBit;
            t.expect(countAndTailBits
                         < static_cast<std::uint64_t>(itemCount) * 2u,
                     "AC1024 generated body cannot fit the minimum bits for its under-limit row custom-item count");
        }

        dwgBuffer malformedInput(malformedFrame.bytes.data(),
                                 malformedFrame.bytes.size(), &codec);
        TableDwgCodecProbe malformedTable;
        const bool prefixCommitted = malformedTable.parseDwg(
            DRW::AC1024, &malformedInput, malformedFrame.handleBits);
        t.expect(prefixCommitted && malformedInput.isGood()
                     && malformedTable.m_hasSemanticContent
                     && !malformedTable.m_semanticContentComplete
                     && malformedTable.m_content.m_columns.empty()
                     && malformedTable.m_content.m_rows.empty()
                     && cursorBit(malformedInput)
                         == malformedFrame.tableContentStartBit,
                 "AC1024 TABLE rejects an impossible row custom-item count without advancing the committed cursor");
    };
    checkRejectedRowCustomItemCount(100000u,
        "AC1024 TABLE remaining-body row custom-item count vector builds");
    checkRejectedRowCustomItemCount(100001u,
        "AC1024 TABLE maximum row custom-item count rejection vector builds");

    const auto checkRejectedCellAttributeCount = [&t, &codec](
        std::uint32_t attributeCount, const char* label) {
        R2010EmbeddedTableFrame malformedFrame;
        const bool malformedBuilt = makeR2010EmbeddedTableFrame(
            malformedFrame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u,
            attributeCount);
        t.expect(malformedBuilt, label);
        if (!malformedBuilt)
            return;
        if (attributeCount == 10000u) {
            const std::uint64_t countAndTailBits =
                malformedFrame.tableDataEndBit
                - malformedFrame.cellAttributeCountStartBit;
            t.expect(countAndTailBits
                     < static_cast<std::uint64_t>(attributeCount) * 2u,
                     "AC1024 generated body cannot fit the minimum bits for its at-limit cell attribute count");
        }

        dwgBuffer malformedInput(malformedFrame.bytes.data(),
                                 malformedFrame.bytes.size(), &codec);
        TableDwgCodecProbe malformedTable;
        const bool prefixCommitted = malformedTable.parseDwg(
            DRW::AC1024, &malformedInput, malformedFrame.handleBits);
        t.expect(prefixCommitted && malformedInput.isGood()
                     && malformedTable.m_hasSemanticContent
                     && !malformedTable.m_semanticContentComplete
                     && malformedTable.m_content.m_columns.empty()
                     && malformedTable.m_content.m_rows.empty()
                     && cursorBit(malformedInput)
                         == malformedFrame.tableContentStartBit,
                 "AC1024 TABLE rejects an impossible cell attribute count without advancing the committed cursor");
    };
    checkRejectedCellAttributeCount(10000u,
        "AC1024 TABLE at-limit but body-impossible cell attribute count vector builds");
    checkRejectedCellAttributeCount(10001u,
        "AC1024 TABLE over-limit cell attribute count rejection vector builds");

}
void testR2010EmbeddedTableContentLimitsAndReferences(
        TestContext& t, const R2010EmbeddedTableFrame& frame,
        DRW_TextCodec& codec) {
    testR2010EmbeddedTableOverLimitContentCounts(t, frame, codec);
    testR2010EmbeddedTableOverLimitOwnedRecordCounts(t, frame, codec);
    testR2010EmbeddedTableReferenceProfiles(t, frame, codec);
    testR2010EmbeddedTableRemainingBodyCountBounds(t, frame, codec);
}


bool makeR2010ObservedBodyStringTableFrame(
        R2010EmbeddedTableFrame& frame,
        std::uint32_t fieldReferenceCount = 0u,
        std::uint32_t fieldReferenceHandleCount = 0u,
        std::uint8_t fieldReferenceHandleRole = DRW::DwgHardOwnership,
        std::int32_t breakDataFlag = 0,
        bool includePostamble = true,
        bool truncatePostamble = false,
        bool includeTailSentinel = true) {
    return makeR2010EmbeddedTableFrame(
        frame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0, 0xA710u,
        false, fieldReferenceCount, fieldReferenceHandleCount,
        fieldReferenceHandleRole, TablePlacement{}, 0,
        DRW::DwgHardPointer, false, {}, breakDataFlag, 0, 1, 1, 0, 0, 1,
        1, 0, 4, DRW::DwgSoftPointer, TableContentStyleIds{}, 0u, 0u, 0,
        true, 0, DRW::AC1024, DRW::DwgSoftPointer, true, includePostamble,
        truncatePostamble, includeTailSentinel);
}

void testR2010ObservedBodyStringRawOnlyFallback(TestContext& t) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);

    R2010EmbeddedTableFrame frame;
    const bool built = makeR2010ObservedBodyStringTableFrame(frame);
    t.expect(built,
             "AC1024 observed body-string raw-retention vector builds");
    if (!built)
        return;

    TableDwgCodecProbe table;
    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    const bool parsed = table.parseDwg(
        DRW::AC1024, &input, frame.handleBits);
    t.expect(parsed && input.isGood() && table.m_hasSemanticContent
                 && !table.m_semanticContentComplete
                 && table.m_content.m_columns.empty()
                 && table.m_content.m_rows.empty()
                 && table.m_tableStyleHandle == 0u
                 && cursorBit(input) == frame.tableDataEndBit,
             "AC1024 observed body-string fallback keeps an incomplete raw-only shell and consumes the bounded postamble (parsed="
                 + std::to_string(parsed) + ", good="
                 + std::to_string(input.isGood()) + ", semantic="
                 + std::to_string(table.m_semanticContentComplete)
                 + ", rows="
                 + std::to_string(table.m_content.m_rows.size())
                 + ", style=" + std::to_string(table.m_tableStyleHandle)
                 + ", cursor=" + std::to_string(cursorBit(input))
                 + ", expected="
                 + std::to_string(frame.tableDataEndBit) + ")");
    if (parsed && cursorBit(input) == frame.tableDataEndBit) {
        const std::int32_t sentinel = input.getBitLong();
        t.expect(input.isGood() && sentinel == kTablePlacementTailSentinel,
                 "AC1024 observed body-string fallback preserves the following tail sentinel");
    }

    dwgBufferW strictBody(&codec), strictStrings(&codec), strictHandles(&codec);
    strictBody.putBit(1u);
    strictStrings.putBit(0u);
    strictHandles.putBit(1u);
    const auto bodyBefore = strictBody.data();
    const auto stringsBefore = strictStrings.data();
    const auto handlesBefore = strictHandles.data();
    const std::uint64_t bodyBitsBefore = strictBody.bitCount();
    const std::uint64_t stringsBitsBefore = strictStrings.bitCount();
    const std::uint64_t handlesBitsBefore = strictHandles.bitCount();
    const bool strictEncoded = table.encodeDwg(
        DRW::AC1024, &strictBody, 0u, &strictStrings, &strictHandles);
    t.expect(!strictEncoded && strictBody.bitCount() == bodyBitsBefore
                 && strictStrings.bitCount() == stringsBitsBefore
                 && strictHandles.bitCount() == handlesBitsBefore
                 && strictBody.data() == bodyBefore
                 && strictStrings.data() == stringsBefore
                 && strictHandles.data() == handlesBefore,
             "AC1024 observed body-string fallback refuses strict output atomically");

    TableDwgCodecProbe reused;
    R2010EmbeddedTableFrame truncatedFrame;
    const bool truncatedBuilt = makeR2010ObservedBodyStringTableFrame(
        truncatedFrame, 0u, 0u, DRW::DwgHardOwnership, 0, true, true,
        false);
    t.expect(truncatedBuilt,
             "AC1024 observed body-string truncated-postamble vector builds");
    if (truncatedBuilt) {
        dwgBuffer truncatedInput(truncatedFrame.bytes.data(),
                                 truncatedFrame.bytes.size(), &codec);
        const bool truncatedParsed = reused.parseDwg(
            DRW::AC1024, &truncatedInput, truncatedFrame.handleBits);
        t.expect(truncatedParsed && truncatedInput.isGood()
                     && reused.m_hasSemanticContent
                     && !reused.m_semanticContentComplete
                     && reused.m_content.m_rows.empty()
                     && cursorBit(truncatedInput)
                         == truncatedFrame.tableContentStartBit,
                 "AC1024 observed body-string fallback rolls back when the postamble is truncated");

        R2010EmbeddedTableFrame retryFrame;
        const bool retryBuilt = makeR2010ObservedBodyStringTableFrame(
            retryFrame);
        t.expect(retryBuilt,
                 "AC1024 observed body-string corrected retry vector builds");
        if (retryBuilt) {
            dwgBuffer retryInput(retryFrame.bytes.data(),
                                 retryFrame.bytes.size(), &codec);
            const bool retryParsed = reused.parseDwg(
                DRW::AC1024, &retryInput, retryFrame.handleBits);
            t.expect(retryParsed && retryInput.isGood()
                         && reused.m_hasSemanticContent
                         && !reused.m_semanticContentComplete
                         && reused.m_content.m_rows.empty()
                         && cursorBit(retryInput) == retryFrame.tableDataEndBit,
                     "AC1024 observed body-string corrected same-parser retry succeeds after rollback");
        }
    }

    R2010EmbeddedTableFrame wrongRoleFrame;
    const bool wrongRoleBuilt = makeR2010ObservedBodyStringTableFrame(
        wrongRoleFrame, 1u, 1u, DRW::DwgSoftPointer);
    t.expect(wrongRoleBuilt,
             "AC1024 observed body-string wrong-field-role vector builds");
    if (wrongRoleBuilt) {
        dwgBuffer wrongRoleInput(wrongRoleFrame.bytes.data(),
                                 wrongRoleFrame.bytes.size(), &codec);
        const bool wrongRoleParsed = reused.parseDwg(
            DRW::AC1024, &wrongRoleInput, wrongRoleFrame.handleBits);
        t.expect(wrongRoleParsed && wrongRoleInput.isGood()
                     && reused.m_hasSemanticContent
                     && !reused.m_semanticContentComplete
                     && reused.m_content.m_rows.empty()
                     && cursorBit(wrongRoleInput)
                         == wrongRoleFrame.tableContentStartBit,
                 "AC1024 observed body-string fallback rejects a wrong field-reference role and commits only the prefix");

        R2010EmbeddedTableFrame retryFrame;
        const bool retryBuilt = makeR2010ObservedBodyStringTableFrame(
            retryFrame);
        t.expect(retryBuilt,
                 "AC1024 observed body-string role-retry vector builds");
        if (retryBuilt) {
            dwgBuffer retryInput(retryFrame.bytes.data(),
                                 retryFrame.bytes.size(), &codec);
            const bool retryParsed = reused.parseDwg(
                DRW::AC1024, &retryInput, retryFrame.handleBits);
            t.expect(retryParsed && retryInput.isGood()
                         && reused.m_hasSemanticContent
                         && !reused.m_semanticContentComplete
                         && reused.m_content.m_rows.empty()
                         && cursorBit(retryInput) == retryFrame.tableDataEndBit,
                     "AC1024 observed body-string same-parser retry succeeds after a wrong-role rejection");
        }
    }

    R2010EmbeddedTableFrame breakFrame;
    const bool breakBuilt = makeR2010ObservedBodyStringTableFrame(
        breakFrame, 0u, 0u, DRW::DwgHardOwnership, 1);
    t.expect(breakBuilt,
             "AC1024 observed body-string break-postamble vector builds");
    if (breakBuilt) {
        dwgBuffer breakInput(breakFrame.bytes.data(), breakFrame.bytes.size(),
                             &codec);
        TableDwgCodecProbe breakTable;
        const bool breakParsed = breakTable.parseDwg(
            DRW::AC1024, &breakInput, breakFrame.handleBits);
        t.expect(breakParsed && breakInput.isGood()
                     && breakTable.m_hasSemanticContent
                     && !breakTable.m_semanticContentComplete
                     && breakTable.m_content.m_rows.empty()
                     && cursorBit(breakInput)
                         == breakFrame.tableContentStartBit,
                 "AC1024 observed body-string fallback rejects break variants");
    }

}

void testTableContentStyleIdDomains(TestContext& t) {
    R2007TableContentObjectFrame ac1021Frame;
    const bool ac1021Built = makeR2007TableContentObjectFrameWithStyleIds(
        ac1021Frame, TableContentStyleIds{101, 102, 3});
    t.expect(ac1021Built,
             "AC1021 TABLECONTENT nonzero column/cell/row style-ID vector builds");
    if (ac1021Built) {
        dwgBuffer input(ac1021Frame.bytes.data(), ac1021Frame.bytes.size());
        TableContentObjectCodecProbe object;
        const bool parsed = object.parseDwg(
            DRW::AC1021, &input, ac1021Frame.handleBits);
        const DRW_TableCell* cell = object.m_content.m_rows.size() == 1u
            && object.m_content.m_rows.front().m_cells.size() == 1u
                ? &object.m_content.m_rows.front().m_cells.front() : nullptr;
        t.expect(parsed && input.isGood() && object.m_parseComplete
                     && object.m_semanticContentComplete
                     && object.m_content.m_columns.size() == 1u
                     && object.m_content.m_columns.front().m_styleId == 101
                     && object.m_content.m_rows.size() == 1u
                     && object.m_content.m_rows.front().m_styleId == 3
                     && cell != nullptr && cell->m_styleId == 102,
                 "AC1021 captures valid custom column/cell and built-in row style IDs");
    }

    R2007TableContentObjectFrame ac1021InvalidFrame;
    const bool ac1021InvalidBuilt =
        makeR2007TableContentObjectFrameWithStyleIds(
            ac1021InvalidFrame, TableContentStyleIds{4, 5, -1});
    t.expect(ac1021InvalidBuilt,
             "AC1021 reserved and negative style-ID vector builds");
    if (ac1021InvalidBuilt) {
        dwgBuffer input(ac1021InvalidFrame.bytes.data(),
                        ac1021InvalidFrame.bytes.size());
        TableContentObjectCodecProbe object;
        const bool parsed = object.parseDwg(
            DRW::AC1021, &input, ac1021InvalidFrame.handleBits);
        const DRW_TableCell* cell = object.m_content.m_rows.size() == 1u
            && object.m_content.m_rows.front().m_cells.size() == 1u
                ? &object.m_content.m_rows.front().m_cells.front() : nullptr;
        t.expect(parsed && input.isGood() && object.m_parseComplete
                     && !object.m_semanticContentComplete
                     && object.m_content.m_columns.size() == 1u
                     && object.m_content.m_columns.front().m_styleId == 4
                     && object.m_content.m_rows.size() == 1u
                     && object.m_content.m_rows.front().m_styleId == -1
                     && cell != nullptr && cell->m_styleId == 5,
                 "AC1021 retains out-of-domain IDs but refuses semantic completeness");
    }

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    R2010EmbeddedTableFrame ac1024Frame;
    const bool ac1024Built = makeR2010EmbeddedTableFrameWithStyleIds(
        ac1024Frame, TableContentStyleIds{4, 101, 3});
    t.expect(ac1024Built,
             "AC1024 TABLE inline built-in/custom style-ID vector builds");
    if (ac1024Built) {
        dwgBuffer input(ac1024Frame.bytes.data(), ac1024Frame.bytes.size(),
                        &codec);
        TableDwgCodecProbe table;
        const bool parsed = table.parseDwg(
            DRW::AC1024, &input, ac1024Frame.handleBits);
        const DRW_TableCell* cell = table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u
                ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
        t.expect(parsed && input.isGood() && table.m_hasSemanticContent
                     && table.m_semanticContentComplete
                     && table.m_content.m_columns.size() == 1u
                     && table.m_content.m_columns.front().m_styleId == 4
                     && table.m_content.m_rows.size() == 1u
                     && table.m_content.m_rows.front().m_styleId == 3
                     && cell != nullptr && cell->m_styleId == 101,
                 "AC1024 captures R24 table style ID 4 and custom cell ID 101");
    }

    R2010EmbeddedTableFrame ac1024InvalidFrame;
    const bool ac1024InvalidBuilt = makeR2010EmbeddedTableFrameWithStyleIds(
        ac1024InvalidFrame, TableContentStyleIds{5, -1, 100});
    t.expect(ac1024InvalidBuilt,
             "AC1024 reserved and negative style-ID vector builds");
    if (ac1024InvalidBuilt) {
        dwgBuffer input(ac1024InvalidFrame.bytes.data(),
                        ac1024InvalidFrame.bytes.size(), &codec);
        TableDwgCodecProbe table;
        const bool prefixCommitted = table.parseDwg(
            DRW::AC1024, &input, ac1024InvalidFrame.handleBits);
        t.expect(prefixCommitted && input.isGood() && table.m_hasSemanticContent
                     && !table.m_semanticContentComplete
                     && table.m_content.m_columns.empty()
                     && table.m_content.m_rows.empty()
                     && cursorBit(input)
                         == ac1024InvalidFrame.tableContentStartBit,
                 "AC1024 refuses an invalid style-ID snapshot without advancing the committed cursor");
    }
}

void testR2010TableUnknownPrefixDefaults(TestContext& t) {
    struct Case {
        DRW::Version version;
        std::uint8_t unknownTablePrefix;
        std::uint32_t unknownSoftPointerRef;
        std::int32_t unknownContentFlag;
        bool unknownR2010Flag;
        std::int32_t unknownR2013Flag;
        std::uint8_t unknownSoftPointerCode;
        const char* name;
        bool expectedParsed;
        bool expectedComplete;
    };
    const std::array<Case, 9> cases = {{
        {DRW::AC1024, 1u, 0u, 0, true, 0, DRW::DwgSoftPointer,
         "R2010 RC", true, false},
        {DRW::AC1024, 0u, 0xA701u, 0, true, 0, DRW::DwgSoftPointer,
         "R2010 soft pointer", true, false},
        {DRW::AC1024, 0u, 0u, 1, true, 0, DRW::DwgSoftPointer,
         "R2010 BL", true, false},
        {DRW::AC1024, 0u, 0u, 0, false, 0, DRW::DwgSoftPointer,
         "R2010 Boolean", true, false},
        {DRW::AC1024, 0u, 0u, 0, true, 0, DRW::DwgHardPointer,
         "R2010 pointer role", false, false},
        {DRW::AC1027, 0u, 0u, 0, true, 1, DRW::DwgSoftPointer,
         "R2013+ BL", true, false},
        {DRW::AC1027, 0u, 0u, 0, true, 0, DRW::DwgSoftPointer,
         "R2013+ defaults", true, true},
        {DRW::AC1032, 0u, 0u, 0, true, 1, DRW::DwgSoftPointer,
         "R2018+ BL", true, false},
        {DRW::AC1032, 0u, 0u, 0, true, 0, DRW::DwgSoftPointer,
         "R2018+ defaults", true, true}
    }};
    for (const Case& item : cases) {
        R2010EmbeddedTableFrame frame;
        const bool built = makeR2010EmbeddedTableFrameWithStyleIds(
            frame, TableContentStyleIds{}, item.unknownTablePrefix,
            item.unknownSoftPointerRef, item.unknownContentFlag,
            item.unknownR2010Flag, item.unknownR2013Flag, item.version,
            item.unknownSoftPointerCode);
        const char* revision = item.version == DRW::AC1024 ? "AC1024"
            : item.version == DRW::AC1027 ? "AC1027" : "AC1032";
        const std::string profile(revision);
        t.expect(built, profile + " TABLE unknown " + item.name
                            + " control builds");
        if (!built)
            continue;
        DRW_TextCodec codec;
        codec.setVersion(item.version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableDwgCodecProbe table;
        const bool parsed = table.parseDwg(
            item.version, &input, frame.handleBits);
        if (!item.expectedParsed) {
            t.expect(!parsed && !input.isGood()
                         && !table.m_hasSemanticContent,
                     profile + " TABLE unknown " + item.name
                         + " rejects the wrong wire handle role");
            continue;
        }
        const bool dispositionMatches = item.expectedComplete
            ? (table.m_semanticContentComplete
                && !table.m_content.m_columns.empty()
                && !table.m_content.m_rows.empty())
            : (!table.m_semanticContentComplete
                && table.m_content.m_columns.empty()
                && table.m_content.m_rows.empty());
        t.expect(parsed && input.isGood() && table.m_hasSemanticContent
                     && dispositionMatches
                     && table.m_tableStyleHandle
                         == (item.expectedComplete ? 0xA700u : 0u),
                 profile + " TABLE unknown " + item.name
                     + (item.expectedComplete
                         ? " defaults preserve complete typed content"
                         : " remains structurally readable and semantically incomplete")
                     + " (parsed=" + std::to_string(parsed)
                     + ", good=" + std::to_string(input.isGood())
                     + ", semantic="
                     + std::to_string(table.m_semanticContentComplete)
                     + ", rows="
                     + std::to_string(table.m_content.m_rows.size())
                     + ", columns="
                     + std::to_string(table.m_content.m_columns.size())
                     + ", tableStyle="
                     + std::to_string(table.m_tableStyleHandle) + ")");
    }
}

void testR2010TableBreakDataFlagDomain(TestContext& t) {
    struct Case {
        std::int32_t breakDataFlag;
        bool expectedComplete;
    };
    const std::array<Case, 5> cases{{
        {0, true}, {1, true}, {-1, false}, {2, false}, {INT32_MAX, false}}};

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    for (const Case& item : cases) {
        R2010EmbeddedTableFrame frame;
        const bool built = makeR2010EmbeddedTableBreakFlagFrame(
            frame, item.breakDataFlag);
        const std::string label = "AC1024 TABLE break-data flag "
            + std::to_string(item.breakDataFlag);
        t.expect(built, label + " complete vector builds");
        if (!built)
            continue;

        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableDwgCodecProbe table;
        const bool parsed = table.parseDwg(DRW::AC1024, &input,
                                           frame.handleBits);
        const bool complete = parsed && input.isGood()
            && table.m_hasSemanticContent && table.m_semanticContentComplete
            && table.m_content.m_rows.size() == 1u
            && table.m_content.m_rows.front().m_cells.size() == 1u;
        if (item.expectedComplete) {
            const auto breakRange = std::find_if(
                table.m_content.m_subrecordRanges.begin(),
                table.m_content.m_subrecordRanges.end(),
                [](const DRW_DwgSubrecordRange& range) {
                    return range.m_name == "table-break-data";
                });
            t.expect(complete,
                     label + " preserves complete table content");
            t.expect(item.breakDataFlag == 0
                         ? breakRange
                               == table.m_content.m_subrecordRanges.end()
                         : breakRange
                               != table.m_content.m_subrecordRanges.end()
                             && breakRange->m_parseComplete,
                     label + " follows the optional break-data branch");
        } else {
            const auto breakRange = std::find_if(
                table.m_content.m_subrecordRanges.begin(),
                table.m_content.m_subrecordRanges.end(),
                [](const DRW_DwgSubrecordRange& range) {
                    return range.m_name == "table-break-data";
                });
            t.expect(parsed && input.isGood() && table.m_hasSemanticContent
                         && !table.m_semanticContentComplete
                         && table.m_content.m_name == "TableName2010"
                         && table.m_content.m_rows.size() == 1u
                         && table.m_content.m_rows.front().m_cells.size() == 1u
                         && breakRange
                               != table.m_content.m_subrecordRanges.end()
                         && !breakRange->m_parseComplete,
                     label + " marks only the malformed optional tail incomplete");
        }
    }
}

void testR2010TableBreakOptionAndFlowDomains(TestContext& t) {
    struct Case {
        std::int32_t optionFlags;
        std::int32_t flowDirection;
        bool expectedComplete;
    };
    const std::array<Case, 12> cases{{
        {0, 1, true}, {0x01, 1, true}, {0x10, 2, true}, {0x1F, 4, true},
        {0x20, 1, false}, {-1, 1, false}, {0, 0, false}, {0, 3, false},
        {0, 5, false}, {0, -1, false}, {0x7FFFFFFF, 2, false},
        {0x40000000, 4, false}}};

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    for (const Case& item : cases) {
        R2010EmbeddedTableFrame frame;
        const bool built = makeR2010EmbeddedTableBreakFlagFrame(
            frame, 1, item.optionFlags, item.flowDirection);
        const std::string label = "AC1024 TABLE break option/flow "
            + std::to_string(item.optionFlags) + "/"
            + std::to_string(item.flowDirection);
        t.expect(built, label + " complete vector builds");
        if (!built)
            continue;

        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableDwgCodecProbe table;
        const bool parsed = table.parseDwg(DRW::AC1024, &input,
                                           frame.handleBits);
        const bool complete = parsed && input.isGood()
            && table.m_hasSemanticContent && table.m_semanticContentComplete;
        const auto breakRange = std::find_if(
            table.m_content.m_subrecordRanges.begin(),
            table.m_content.m_subrecordRanges.end(),
            [](const DRW_DwgSubrecordRange& range) {
                return range.m_name == "table-break-data";
            });
        if (item.expectedComplete) {
            t.expect(complete && breakRange
                         != table.m_content.m_subrecordRanges.end()
                         && breakRange->m_parseComplete,
                     label + " retains a complete documented break-data profile");
        } else {
            t.expect(parsed && input.isGood() && table.m_hasSemanticContent
                         && !table.m_semanticContentComplete
                         && table.m_content.m_name == "TableName2010"
                         && table.m_content.m_rows.size() == 1u
                         && breakRange
                               != table.m_content.m_subrecordRanges.end()
                         && !breakRange->m_parseComplete,
                     label + " keeps the table prefix and marks only its tail incomplete");
        }
    }
}

void testR2010TableRowRangeCountDomain(TestContext& t) {
    struct Case {
        std::int32_t rowRangeCount;
        bool expectedComplete;
    };
    const std::array<Case, 4> cases{{
        {1, true}, {0, false}, {-1, false}, {100001, false}}};

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    for (const Case& item : cases) {
        R2010EmbeddedTableFrame frame;
        const bool built = makeR2010EmbeddedTableRowRangeFrame(
            frame, item.rowRangeCount);
        const std::string label = "AC1024 TABLE row-range count "
            + std::to_string(item.rowRangeCount);
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableDwgCodecProbe table;
        const bool parsed = table.parseDwg(DRW::AC1024, &input,
                                           frame.handleBits);
        const auto rowRange = std::find_if(
            table.m_content.m_subrecordRanges.begin(),
            table.m_content.m_subrecordRanges.end(),
            [](const DRW_DwgSubrecordRange& range) {
                return range.m_name == "table-row-ranges";
            });
        if (item.expectedComplete) {
            t.expect(parsed && input.isGood() && table.m_hasSemanticContent
                         && table.m_semanticContentComplete
                         && rowRange
                               != table.m_content.m_subrecordRanges.end()
                         && rowRange->m_count == 1u
                         && rowRange->m_parseComplete,
                     label + " retains the required complete row range");
        } else {
            t.expect(parsed && input.isGood() && table.m_hasSemanticContent
                         && !table.m_semanticContentComplete
                         && table.m_content.m_name == "TableName2010"
                         && table.m_content.m_rows.size() == 1u
                         && rowRange
                               != table.m_content.m_subrecordRanges.end()
                         && !rowRange->m_parseComplete,
                     label + " preserves the validated table and marks its optional tail incomplete");
        }
    }

    R2010EmbeddedTableFrame validFrame;
    R2010EmbeddedTableFrame oversizedFrame;
    const bool validBuilt = makeR2010EmbeddedTableRowRangeFrame(
        validFrame, 1, true);
    const bool oversizedBuilt = makeR2010EmbeddedTableRowRangeFrame(
        oversizedFrame, 100001, true);
    t.expect(validBuilt && oversizedBuilt,
             "AC1024 TABLE row-range count control frames build");
    if (!validBuilt || !oversizedBuilt)
        return;

    t.expect(sameR2010TableExceptCount(
                 validFrame, validFrame.rowRangeCountStartBit,
                 validFrame.rowRangeCountEndBit, oversizedFrame,
                 oversizedFrame.rowRangeCountStartBit,
                 oversizedFrame.rowRangeCountEndBit),
             "AC1024 TABLE oversized row-range count changes only the count field");

    TableDwgCodecProbe retried;
    dwgBuffer oversizedInput(oversizedFrame.bytes.data(),
                             oversizedFrame.bytes.size(), &codec);
    const bool oversizedParsed = retried.parseDwg(
        DRW::AC1024, &oversizedInput, oversizedFrame.handleBits);
    const auto incompleteRowRange = std::find_if(
        retried.m_content.m_subrecordRanges.begin(),
        retried.m_content.m_subrecordRanges.end(),
        [](const DRW_DwgSubrecordRange& range) {
            return range.m_name == "table-row-ranges";
        });
    t.expect(oversizedParsed && oversizedInput.isGood()
                 && retried.m_hasSemanticContent
                 && !retried.m_semanticContentComplete
                 && retried.m_content.m_rows.size() == 1u
                 && incompleteRowRange
                        != retried.m_content.m_subrecordRanges.end()
                 && incompleteRowRange->m_count == 100001u
                 && !incompleteRowRange->m_parseComplete,
             "AC1024 TABLE oversized row-range count is refused with bounded partial state");

    dwgBuffer correctedInput(validFrame.bytes.data(), validFrame.bytes.size(),
                             &codec);
    const bool correctedParsed = retried.parseDwg(
        DRW::AC1024, &correctedInput, validFrame.handleBits);
    const auto correctedRowRange = std::find_if(
        retried.m_content.m_subrecordRanges.begin(),
        retried.m_content.m_subrecordRanges.end(),
        [](const DRW_DwgSubrecordRange& range) {
            return range.m_name == "table-row-ranges";
        });
    t.expect(correctedParsed && correctedInput.isGood()
                 && retried.m_hasSemanticContent
                 && retried.m_semanticContentComplete
                 && retried.m_content.m_name == "TableName2010"
                 && retried.m_content.m_rows.size() == 1u
                 && retried.m_content.m_rows[0].m_cells.size() == 1u
                 && correctedRowRange
                        != retried.m_content.m_subrecordRanges.end()
                 && correctedRowRange->m_count == 1u
                 && correctedRowRange->m_parseComplete,
             "AC1024 TABLE same-instance retry succeeds with corrected row-range count");
}

void testR2010TableManualPositionCountDomain(TestContext& t) {
    struct Case {
        std::int32_t manualPositionCount;
        bool expectedComplete;
    };
    const std::array<Case, 4> cases{{
        {0, true}, {1, true}, {-1, false}, {100001, false}}};

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    for (const Case& item : cases) {
        R2010EmbeddedTableFrame frame;
        const bool built = makeR2010EmbeddedTableManualPositionFrame(
            frame, item.manualPositionCount);
        const std::string label = "AC1024 TABLE manual-position count "
            + std::to_string(item.manualPositionCount);
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableDwgCodecProbe table;
        const bool parsed = table.parseDwg(DRW::AC1024, &input,
                                           frame.handleBits);
        const auto breakRange = std::find_if(
            table.m_content.m_subrecordRanges.begin(),
            table.m_content.m_subrecordRanges.end(),
            [](const DRW_DwgSubrecordRange& range) {
                return range.m_name == "table-break-data";
            });
        if (item.expectedComplete) {
            t.expect(parsed && input.isGood() && table.m_hasSemanticContent
                         && table.m_semanticContentComplete
                         && breakRange
                               != table.m_content.m_subrecordRanges.end()
                         && breakRange->m_count
                               == static_cast<std::uint32_t>(
                                   item.manualPositionCount)
                         && breakRange->m_parseComplete,
                     label + " retains a complete bounded break-data range");
        } else {
            t.expect(parsed && input.isGood() && table.m_hasSemanticContent
                         && !table.m_semanticContentComplete
                         && table.m_content.m_name == "TableName2010"
                         && table.m_content.m_rows.size() == 1u
                         && breakRange
                               != table.m_content.m_subrecordRanges.end()
                         && !breakRange->m_parseComplete,
                     label + " preserves TABLECONTENT and marks its tail incomplete");
        }
    }

    R2010EmbeddedTableFrame validFrame;
    R2010EmbeddedTableFrame oversizedFrame;
    const bool validBuilt = makeR2010EmbeddedTableManualPositionFrame(
        validFrame, 1, true);
    const bool oversizedBuilt = makeR2010EmbeddedTableManualPositionFrame(
        oversizedFrame, 100001, true);
    t.expect(validBuilt && oversizedBuilt,
             "AC1024 TABLE manual-position count control frames build");
    if (!validBuilt || !oversizedBuilt)
        return;

    t.expect(sameR2010TableExceptCount(
                 validFrame, validFrame.manualPositionCountStartBit,
                 validFrame.manualPositionCountEndBit, oversizedFrame,
                 oversizedFrame.manualPositionCountStartBit,
                 oversizedFrame.manualPositionCountEndBit),
             "AC1024 TABLE oversized manual-position count changes only the count field");

    TableDwgCodecProbe retried;
    dwgBuffer oversizedInput(oversizedFrame.bytes.data(),
                             oversizedFrame.bytes.size(), &codec);
    const bool oversizedParsed = retried.parseDwg(
        DRW::AC1024, &oversizedInput, oversizedFrame.handleBits);
    const auto incompleteBreakData = std::find_if(
        retried.m_content.m_subrecordRanges.begin(),
        retried.m_content.m_subrecordRanges.end(),
        [](const DRW_DwgSubrecordRange& range) {
            return range.m_name == "table-break-data";
        });
    t.expect(oversizedParsed && oversizedInput.isGood()
                 && retried.m_hasSemanticContent
                 && !retried.m_semanticContentComplete
                 && retried.m_content.m_rows.size() == 1u
                 && incompleteBreakData
                        != retried.m_content.m_subrecordRanges.end()
                 && incompleteBreakData->m_count == 100001u
                 && !incompleteBreakData->m_parseComplete,
             "AC1024 TABLE oversized manual-position count is refused with bounded partial state");

    dwgBuffer correctedInput(validFrame.bytes.data(), validFrame.bytes.size(),
                             &codec);
    const bool correctedParsed = retried.parseDwg(
        DRW::AC1024, &correctedInput, validFrame.handleBits);
    const auto correctedBreakData = std::find_if(
        retried.m_content.m_subrecordRanges.begin(),
        retried.m_content.m_subrecordRanges.end(),
        [](const DRW_DwgSubrecordRange& range) {
            return range.m_name == "table-break-data";
        });
    t.expect(correctedParsed && correctedInput.isGood()
                 && retried.m_hasSemanticContent
                 && retried.m_semanticContentComplete
                 && retried.m_content.m_name == "TableName2010"
                 && retried.m_content.m_rows.size() == 1u
                 && retried.m_content.m_rows[0].m_cells.size() == 1u
                 && correctedBreakData
                        != retried.m_content.m_subrecordRanges.end()
                 && correctedBreakData->m_count == 1u
                 && correctedBreakData->m_parseComplete,
             "AC1024 TABLE same-instance retry succeeds with corrected manual-position count");
}

void testR2010MergedRangeProjectionVector(TestContext& t) {
    const std::vector<DRW_TableMergedRange> ranges = {
        {0, 0, 0, 1}, // horizontal
        {0, 2, 1, 2}, // vertical
        {1, 0, 2, 1}, // rectangle
        {3, 2, 3, 3}  // disjoint horizontal
    };
    R2010EmbeddedTableFrame frame;
    const bool built = makeR2010EmbeddedTableMergeFrame(frame, 4u, 4u,
                                                        ranges);
    t.expect(built,
             "AC1024 merged-range projection matrix vector builds");
    if (!built)
        return;

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    TableDwgCodecProbe table;
    const bool parsed = table.parseDwg(DRW::AC1024, &input,
                                       frame.handleBits);
    const bool complete = parsed && input.isGood()
        && table.m_hasSemanticContent && table.m_semanticContentComplete
        && table.m_content.m_rows.size() == 4u
        && table.m_content.m_columns.size() == 4u
        && table.m_content.m_mergedRanges.size() == ranges.size();
    t.expect(complete,
             "AC1024 canonical merge ranges project into a complete 4x4 cell grid");
    if (!complete)
        return;

    const auto expectedAnchor = [](std::size_t row, std::size_t column,
                                   int& width, int& height) {
        if (row == 0u && column == 0u) {
            width = 2;
            height = 1;
            return true;
        }
        if (row == 0u && column == 2u) {
            width = 1;
            height = 2;
            return true;
        }
        if (row == 1u && column == 0u) {
            width = 2;
            height = 2;
            return true;
        }
        if (row == 3u && column == 2u) {
            width = 2;
            height = 1;
            return true;
        }
        return false;
    };
    bool cellsMatch = true;
    for (std::size_t row = 0; row < 4u; ++row) {
        for (std::size_t column = 0; column < 4u; ++column) {
            const DRW_TableCell& cell =
                table.m_content.m_rows[row].m_cells[column];
            int width = 0;
            int height = 0;
            const bool anchor = expectedAnchor(row, column, width, height);
            cellsMatch = cellsMatch
                && cell.m_isMerged == anchor
                && cell.m_mergedWidth == (anchor ? width : 0)
                && cell.m_mergedHeight == (anchor ? height : 0)
                && cell.m_contents.size() == 1u;
        }
    }
    t.expect(cellsMatch,
             "AC1024 merge projection sets only exact anchors/spans and preserves each cell payload");

    const std::int32_t sentinel = input.getBitLong();
    t.expect(cursorBit(input) > frame.tableDataEndBit
                 && sentinel == kTablePlacementTailSentinel,
             "AC1024 merge projection leaves the following table-tail sentinel aligned");

    const std::vector<std::vector<DRW_TableMergedRange>> invalidRanges = {
        {{1, 1, 0, 1}},                 // inverted row range
        {{0, 0, 0, 4}},                 // column out of bounds
        {{0, 0, 1, 1}, {1, 1, 2, 2}}  // overlapping rectangles
    };
    const char* invalidLabels[] = {
        "inverted merged-range coordinates",
        "out-of-bounds merged-range coordinates",
        "overlapping merged ranges"
    };
    for (std::size_t index = 0; index < invalidRanges.size(); ++index) {
        R2010EmbeddedTableFrame invalidFrame;
        const bool invalidBuilt = makeR2010EmbeddedTableMergeFrame(
            invalidFrame, 4u, 4u, invalidRanges[index]);
        t.expect(invalidBuilt,
                 "AC1024 " + std::string(invalidLabels[index])
                     + " vector builds");
        if (!invalidBuilt)
            continue;
        dwgBuffer invalidInput(invalidFrame.bytes.data(),
                               invalidFrame.bytes.size(), &codec);
        TableDwgCodecProbe invalidTable;
        const bool prefixCommitted = invalidTable.parseDwg(
            DRW::AC1024, &invalidInput, invalidFrame.handleBits);
        t.expect(prefixCommitted && invalidInput.isGood()
                     && invalidTable.m_hasSemanticContent
                     && !invalidTable.m_semanticContentComplete
                     && invalidTable.m_content.m_rows.empty()
                     && invalidTable.m_content.m_columns.empty()
                     && cursorBit(invalidInput)
                         == invalidFrame.tableContentStartBit,
                 "AC1024 " + std::string(invalidLabels[index])
                     + " withholds typed content and preserves cursor rollback");
    }
}

void expectBuffers(TestContext& t, bool encoded, const dwgBufferW& body,
                   const dwgBufferW& strings, const dwgBufferW& handles,
                   DRW::Version version, const char* label,
                   bool emitsStringStream = true) {
    t.expect(encoded, label);
    t.expect(body.isGood() && handles.isGood() &&
                 (version <= DRW::AC1018 || strings.isGood()),
             "object vectors leave all selected buffers valid");
    t.expect(!body.data().empty(), "object vector emits a non-empty body");
    t.expect(!handles.data().empty(), "object vector emits handle data");
    if (version > DRW::AC1018 && emitsStringStream)
        t.expect(!strings.data().empty(),
                 "R2007+ object vector emits a string stream");
}

void appendBitRange(dwgBufferW& destination, const dwgBufferW& source,
                    std::uint64_t begin, std::uint64_t end) {
    for (std::uint64_t bit = begin; bit < end; ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source.data()[static_cast<std::size_t>(bit / 8u)]
             >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
        destination.putBit(value);
    }
}

void appendBitRange(dwgBufferW& destination,
                    const std::vector<std::uint8_t>& source,
                    std::uint64_t begin, std::uint64_t end) {
    for (std::uint64_t bit = begin; bit < end; ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source[static_cast<std::size_t>(bit / 8u)]
             >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
        destination.putBit(value);
    }
}

void replaceFourBits(std::vector<std::uint8_t>& bytes,
                     std::uint64_t bitOffset, std::uint8_t value) {
    for (unsigned bit = 0; bit < 4u; ++bit) {
        const std::uint64_t offset = bitOffset + bit;
        const std::size_t byte = static_cast<std::size_t>(offset / 8u);
        const unsigned shift = 7u - static_cast<unsigned>(offset & 7u);
        const std::uint8_t mask = static_cast<std::uint8_t>(1u << shift);
        if (((value >> (3u - bit)) & 1u) != 0u)
            bytes[byte] |= mask;
        else
            bytes[byte] &= static_cast<std::uint8_t>(~mask);
    }
}

void replaceBitField(std::vector<std::uint8_t>& bytes,
                     std::uint64_t bitOffset, unsigned width,
                     std::uint32_t value) {
    for (unsigned bit = 0; bit < width; ++bit) {
        const std::uint64_t offset = bitOffset + bit;
        const std::size_t byte = static_cast<std::size_t>(offset / 8u);
        const unsigned shift = 7u - static_cast<unsigned>(offset & 7u);
        const std::uint8_t mask = static_cast<std::uint8_t>(1u << shift);
        if (((value >> (width - 1u - bit)) & 1u) != 0u)
            bytes[byte] |= mask;
        else
            bytes[byte] &= static_cast<std::uint8_t>(~mask);
    }
}

struct LegacyObjectLinkFrame {
    std::vector<std::uint8_t> bytes;
    std::uint64_t commonOwnerBit{0};
    std::uint64_t commonReactorBit{0};
    std::uint64_t commonXDictBit{0};
    std::uint64_t reactorCountBit{0};
    std::uint64_t lastPayloadHandleBit{0};
    std::uint64_t lastPayloadHandleEndBit{0};
    std::uint64_t endBit{0};
};

template <typename Object>
bool makeLegacyObjectLinkFrame(DRW::Version version, std::uint16_t type,
                               Object& source,
                               LegacyObjectLinkFrame& frame) {
    if (version != DRW::AC1012 && version != DRW::AC1014)
        return false;
    dwgBufferW encoded;
    if (!source.encodeDwg(version, &encoded, nullptr, nullptr)
        || encoded.handleOccurrences().size() < 4u)
        return false;
    const std::uint64_t firstHandleBit =
        encoded.handleOccurrences().front().startBit;
    dwgBufferW prologue;
    prologue.putObjType(version, type);
    dwgHandle own;
    own.ref = source.handle;
    own.ref64 = source.handle;
    prologue.putHandle(own);
    prologue.putBitShort(0u); // no EED
    prologue.putRawLong32(0u); // fixed-width object-size placeholder
    prologue.putBitLong(source.reactorCount());
    const std::uint64_t reactorCountBit =
        prologue.bitCount() - 10u; // BL small-byte form used by this control.
    const std::uint64_t commonOwnerBit =
        prologue.bitCount() + firstHandleBit;
    if (!prologue.isGood()
        || commonOwnerBit > std::numeric_limits<std::uint32_t>::max())
        return false;

    dwgBufferW object;
    object.putObjType(version, type);
    object.putHandle(own);
    object.putBitShort(0u); // no EED
    object.putRawLong32(static_cast<std::uint32_t>(commonOwnerBit));
    frame.reactorCountBit = object.bitCount();
    object.putBitLong(source.reactorCount());
    if (object.bitCount() - frame.reactorCountBit != 10u
        || frame.reactorCountBit != reactorCountBit)
        return false;
    appendBitRange(object, encoded, 0u, firstHandleBit);
    frame.commonOwnerBit = object.bitCount();
    if (frame.commonOwnerBit != commonOwnerBit)
        return false;
    frame.commonReactorBit = frame.commonOwnerBit
        + encoded.handleOccurrences()[1].startBit - firstHandleBit;
    frame.commonXDictBit = frame.commonOwnerBit
        + encoded.handleOccurrences()[2].startBit - firstHandleBit;
    const auto& lastOccurrence = encoded.handleOccurrences().back();
    frame.lastPayloadHandleBit = frame.commonOwnerBit
        + lastOccurrence.startBit - firstHandleBit;
    frame.lastPayloadHandleEndBit = frame.commonOwnerBit
        + lastOccurrence.endBit - firstHandleBit;
    appendBitRange(object, encoded, firstHandleBit, encoded.bitCount());
    frame.endBit = object.bitCount();
    object.alignToByte();
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}
}
