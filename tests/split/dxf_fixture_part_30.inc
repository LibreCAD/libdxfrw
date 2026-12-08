namespace {
void testDataLinkAdapterExport(TestContext& t) {
    class DataLinkAdapter final : public dx_iface {
    public:
        void writeHeader(DRW_Header& header) override {
            dx_iface::writeHeader(header);
            dxfW->setHandleRemap({{0x710u, 0x1710u},
                                  {0x711u, 0x1711u},
                                  {0x720u, 0x1720u},
                                  {0x721u, 0x1721u},
                                  {0x722u, 0x1722u},
                                  {0x723u, 0x1723u},
                                  {0x724u, 0x1724u},
                                  {0x725u, 0x1725u},
                                  {0x726u, 0x1726u},
                                  {0x740u, 0x1740u},
                                  {0x741u, 0x1741u}});
        }
    };

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-datalink-adapter-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{path};

        dx_data source;
        DRW_DataLink link;
        link.handle = 0x710u;
        link.m_dataAdapter = "EXCEL";
        link.m_description = "adapter-owned DATALINK";
        link.m_connectionString = "inert://adapter-control.xlsx";
        link.m_option = 3;
        link.m_updateOption = 2;
        link.m_updateStatus = "ready";
        link.m_customDataCount = 1;
        link.reactorHandles.push_back(0x799u);
        source.dataLinks.push_back(link);
        DRW_DataLink reactorTarget;
        reactorTarget.handle = 0x711u;
        reactorTarget.m_dataAdapter = "EXCEL";
        reactorTarget.m_description = "reactor target DATALINK";
        source.dataLinks.push_back(reactorTarget);

        DRW_TableContentObject content;
        content.handle = 0x720u;
        content.m_parseComplete = true;
        content.m_semanticContentComplete = true;
        content.m_content.m_name = "linked content";
        content.m_content.m_description = "one linked cell";
        content.m_content.m_columns.emplace_back();
        content.m_content.m_columns.front().m_name = "External";
        content.m_content.m_columns.front().m_width = 12.5;
        DRW_TableRow tableRow;
        tableRow.m_height = 4.5;
        DRW_TableCell linkedCell;
        linkedCell.m_flags = 7;
        linkedCell.m_toolTip = "external cell";
        linkedCell.m_hasLinkedData = true;
        linkedCell.m_dataLinkHandle = 0x710u;
        linkedCell.m_linkedDataRowCount = 2;
        linkedCell.m_linkedDataColumnCount = 3;
        linkedCell.m_linkedDataUnknown = -5;
        tableRow.m_cells.push_back(linkedCell);
        content.m_content.m_rows.push_back(tableRow);
        auto contentMetadata =
            std::make_shared<DRW_TableContentDxfMetadata>();
        contentMetadata->m_columns.resize(1u);
        contentMetadata->m_columns.front().m_style.m_type = 3;
        contentMetadata->m_rows.resize(1u);
        contentMetadata->m_rows.front().m_cells.resize(1u);
        contentMetadata->m_rows.front().m_cells.front().m_scope
            .m_style.m_type = 1;
        contentMetadata->m_rows.front().m_scope.m_style.m_type = 2;
        contentMetadata->m_tableStyle.m_type = 4;
        content.m_dxfMetadata = std::move(contentMetadata);
        source.tableContents.push_back(content);
        DRW_TableContentObject textContent;
        textContent.handle = 0x721u;
        textContent.m_parseComplete = true;
        textContent.m_semanticContentComplete = true;
        textContent.m_content.m_name = "plain text content";
        textContent.m_content.m_description = "one string value";
        textContent.m_content.m_columns.emplace_back();
        textContent.m_content.m_columns.front().m_name = "Value";
        DRW_TableRow textRow;
        DRW_TableCell textCell;
        DRW_TableCellContent textValue;
        textValue.m_type = 1;
        textValue.m_text = "adapter-authored text";
        textValue.m_value.m_dataType = 4;
        textValue.m_value.m_value.addString(1, textValue.m_text);
        textCell.m_contents.push_back(std::move(textValue));
        DRW_TableCellContent integerValue;
        integerValue.m_type = 1;
        integerValue.m_value.m_dataType = 1;
        integerValue.m_value.m_value.addInt(91, -42);
        textCell.m_contents.push_back(std::move(integerValue));
        DRW_TableCellContent doubleValue;
        doubleValue.m_type = 1;
        doubleValue.m_value.m_dataType = 2;
        doubleValue.m_value.m_value.addDouble(140, 3.125);
        textCell.m_contents.push_back(std::move(doubleValue));
        DRW_TableCellContent point2dValue;
        point2dValue.m_type = 1;
        point2dValue.m_value.m_dataType = 16;
        point2dValue.m_value.m_dataSize = 16u;
        point2dValue.m_value.m_value.addCoord(11, DRW_Coord(2.5, -4.25, 0.0));
        textCell.m_contents.push_back(std::move(point2dValue));
        DRW_TableCellContent point3dValue;
        point3dValue.m_type = 1;
        point3dValue.m_value.m_dataType = 32;
        point3dValue.m_value.m_dataSize = 24u;
        point3dValue.m_value.m_value.addCoord(11, DRW_Coord(0.125, -2.75, 5.5));
        textCell.m_contents.push_back(std::move(point3dValue));
        DRW_TableCellContent dateValue;
        dateValue.m_type = 1;
        dateValue.m_value.m_dataType = 8;
        dateValue.m_value.m_dataSize = 8u;
        dateValue.m_value.m_rawData = {0x08u, 0x07u, 0x06u, 0x05u,
                                       0x04u, 0x03u, 0x02u, 0x01u};
        dateValue.m_value.m_value.addBinary(310, dateValue.m_value.m_rawData);
        textCell.m_contents.push_back(std::move(dateValue));
        auto contentFormat =
            std::make_shared<DRW_TableStyleContentFormat>();
        contentFormat->m_propertyOverrideFlags = 0x10u;
        contentFormat->m_cellAlignment = 2;
        auto richContentFormat =
            std::make_shared<DRW_TableStyleContentFormat>();
        richContentFormat->m_propertyOverrideFlags = 0x1BFu;
        richContentFormat->m_propertyFlags = 0x100u;
        richContentFormat->m_valueDataType = 2;
        richContentFormat->m_valueUnitType = 1;
        richContentFormat->m_valueFormatString = "%0.2f";
        richContentFormat->m_rotation = 0.125;
        richContentFormat->m_blockScale = 2.0;
        richContentFormat->m_cellAlignment = 5;
        richContentFormat->m_contentColorCmc.m_rgb = 0x123456;
        richContentFormat->m_textHeight = 3.25;
        auto textMetadata =
            std::make_shared<DRW_TableContentDxfMetadata>();
        textMetadata->m_columns.resize(1u);
        textMetadata->m_columns.front().m_style.m_type = 3;
        textMetadata->m_rows.resize(1u);
        textMetadata->m_rows.front().m_scope.m_style.m_type = 2;
        textMetadata->m_rows.front().m_cells.resize(1u);
        auto& contentCellMetadata =
            textMetadata->m_rows.front().m_cells.front();
        contentCellMetadata.m_scope.m_style.m_type = 1;
        DRW_TableStyleCellStyle& cellMarginStyle =
            contentCellMetadata.m_scope.m_style;
        cellMarginStyle.m_hasData = true;
        cellMarginStyle.m_marginOverrideFlags = 1;
        cellMarginStyle.m_verticalMargin = 0.125;
        cellMarginStyle.m_horizontalMargin = 0.25;
        cellMarginStyle.m_bottomMargin = 0.375;
        cellMarginStyle.m_rightMargin = 0.5;
        cellMarginStyle.m_marginHorizontalSpacing = 0.625;
        cellMarginStyle.m_marginVerticalSpacing = 0.75;
        DRW_TableStyleBorder invisibleTopBorder;
        invisibleTopBorder.m_edgeFlags = 1;
        invisibleTopBorder.m_propertyOverrideFlags = 0x10;
        invisibleTopBorder.m_visible = 1;
        cellMarginStyle.m_borders.push_back(invisibleTopBorder);
        contentCellMetadata.m_contentFormats.resize(
            textCell.m_contents.size());
        contentCellMetadata.m_contentFormats.front() = contentFormat;
        contentCellMetadata.m_contentFormats[2] = richContentFormat;
        textMetadata->m_tableStyle.m_type = 4;
        textContent.m_dxfMetadata = std::move(textMetadata);
        textRow.m_cells.push_back(std::move(textCell));
        textContent.m_content.m_rows.push_back(std::move(textRow));
        source.tableContents.push_back(std::move(textContent));
        DRW_Block_Record attributeBlockRecord;
        attributeBlockRecord.handle = 0x730u;
        attributeBlockRecord.parentHandle = 0x1u;
        attributeBlockRecord.name = "TABLE_ATTRIBUTE_BLOCK";
        source.blockRecords.push_back(attributeBlockRecord);
        dx_ifaceBlock* attributeBlock = new dx_ifaceBlock();
        attributeBlock->handle = 0x731u;
        attributeBlock->parentHandle = attributeBlockRecord.handle;
        attributeBlock->name = attributeBlockRecord.name;
        auto* attributeDefinition = new DRW_Attdef();
        attributeDefinition->handle = 0x732u;
        attributeDefinition->parentHandle = attributeBlockRecord.handle;
        attributeDefinition->tag = "TABLE_TAG";
        attributeDefinition->text = "default attribute";
        attributeBlock->ent.push_back(attributeDefinition);
        auto* secondAttributeDefinition = new DRW_Attdef();
        secondAttributeDefinition->handle = 0x734u;
        secondAttributeDefinition->parentHandle = attributeBlockRecord.handle;
        secondAttributeDefinition->tag = "TABLE_TAG_2";
        secondAttributeDefinition->text = "second default attribute";
        attributeBlock->ent.push_back(secondAttributeDefinition);
        auto* thirdAttributeDefinition = new DRW_Attdef();
        thirdAttributeDefinition->handle = 0x735u;
        thirdAttributeDefinition->parentHandle = attributeBlockRecord.handle;
        thirdAttributeDefinition->tag = "TABLE_TAG_3";
        thirdAttributeDefinition->text = "third default attribute";
        attributeBlock->ent.push_back(thirdAttributeDefinition);
        source.blocks.push_back(attributeBlock);

        DRW_TableContentObject attributeContent;
        attributeContent.handle = 0x722u;
        attributeContent.m_parseComplete = true;
        attributeContent.m_semanticContentComplete = true;
        attributeContent.m_content.m_name = "block attribute content";
        attributeContent.m_content.m_description = "one block cell with three attributes";
        attributeContent.m_content.m_columns.emplace_back();
        attributeContent.m_content.m_columns.front().m_name = "Block";
        DRW_TableRow attributeRow;
        DRW_TableCell attributeCell;
        DRW_TableCellContent blockValue;
        blockValue.m_type = 4;
        blockValue.m_handle = attributeBlockRecord.handle;
        attributeCell.m_contents.push_back(blockValue);
        DRW_TableCellAttribute attributeValue;
        attributeValue.m_attdefHandle = attributeDefinition->handle;
        attributeValue.m_index = 1;
        attributeValue.m_text = "table cell attribute";
        attributeValue.m_contentIndex = 0u;
        attributeCell.m_attributes.push_back(attributeValue);
        DRW_TableCellAttribute secondAttributeValue;
        secondAttributeValue.m_attdefHandle = secondAttributeDefinition->handle;
        secondAttributeValue.m_index = 2;
        secondAttributeValue.m_text = "second table cell attribute";
        secondAttributeValue.m_contentIndex = 0u;
        attributeCell.m_attributes.push_back(secondAttributeValue);
        DRW_TableCellAttribute thirdAttributeValue;
        thirdAttributeValue.m_attdefHandle = thirdAttributeDefinition->handle;
        thirdAttributeValue.m_index = 3;
        thirdAttributeValue.m_text = "third table cell attribute";
        thirdAttributeValue.m_contentIndex = 0u;
        attributeCell.m_attributes.push_back(thirdAttributeValue);
        attributeRow.m_cells.push_back(attributeCell);
        attributeContent.m_content.m_rows.push_back(attributeRow);
        auto attributeMetadata =
            std::make_shared<DRW_TableContentDxfMetadata>();
        attributeMetadata->m_columns.resize(1u);
        attributeMetadata->m_columns.front().m_style.m_type = 3;
        attributeMetadata->m_rows.resize(1u);
        attributeMetadata->m_rows.front().m_scope.m_style.m_type = 2;
        attributeMetadata->m_rows.front().m_cells.resize(1u);
        attributeMetadata->m_rows.front().m_cells.front().m_scope
            .m_style.m_type = 1;
        attributeMetadata->m_rows.front().m_cells.front()
            .m_contentFormats.resize(1u);
        attributeMetadata->m_tableStyle.m_type = 4;
        attributeContent.m_dxfMetadata = std::move(attributeMetadata);
        source.tableContents.push_back(std::move(attributeContent));
        DRW_TableContentObject mixedContent;
        mixedContent.handle = 0x723u;
        mixedContent.m_parseComplete = true;
        mixedContent.m_semanticContentComplete = true;
        mixedContent.m_content.m_name = "mixed scalar and block content";
        mixedContent.m_content.m_description = "scalar before block value";
        mixedContent.m_content.m_columns.emplace_back();
        mixedContent.m_content.m_columns.front().m_name = "Mixed";
        DRW_TableRow mixedRow;
        DRW_TableCell mixedCell;
        DRW_TableCellContent prefixValue;
        prefixValue.m_type = 1;
        prefixValue.m_text = "scalar before block";
        prefixValue.m_value.m_dataType = 4;
        prefixValue.m_value.m_value.addString(1, prefixValue.m_text);
        mixedCell.m_contents.push_back(prefixValue);
        mixedCell.m_contents.push_back(blockValue);
        DRW_TableCellAttribute mixedAttribute;
        mixedAttribute.m_attdefHandle = attributeDefinition->handle;
        mixedAttribute.m_index = 1;
        mixedAttribute.m_text = "mixed cell attribute";
        mixedAttribute.m_contentIndex = 1u;
        mixedCell.m_attributes.push_back(mixedAttribute);
        mixedRow.m_cells.push_back(mixedCell);
        mixedContent.m_content.m_rows.push_back(mixedRow);
        auto mixedMetadata =
            std::make_shared<DRW_TableContentDxfMetadata>();
        mixedMetadata->m_columns.resize(1u);
        mixedMetadata->m_columns.front().m_style.m_type = 3;
        mixedMetadata->m_rows.resize(1u);
        mixedMetadata->m_rows.front().m_scope.m_style.m_type = 2;
        mixedMetadata->m_rows.front().m_cells.resize(1u);
        mixedMetadata->m_rows.front().m_cells.front().m_scope
            .m_style.m_type = 1;
        mixedMetadata->m_rows.front().m_cells.front()
            .m_contentFormats.resize(2u);
        mixedMetadata->m_tableStyle.m_type = 4;
        mixedContent.m_dxfMetadata = std::move(mixedMetadata);
        source.tableContents.push_back(std::move(mixedContent));
        DRW_Field field;
        field.handle = 0x740u;
        field.m_evaluatorId = "AcExpr";
        field.m_fieldCode = "%<test-expression>%";
        field.m_value.m_dataType = 4;
        field.m_value.m_value.addString(1, "42");
        source.fields.push_back(field);
        DRW_Field secondField;
        secondField.handle = 0x741u;
        secondField.m_evaluatorId = "AcExpr";
        secondField.m_fieldCode = "%<second-test-expression>%";
        secondField.m_value.m_dataType = 4;
        secondField.m_value.m_value.addString(1, "84");
        source.fields.push_back(secondField);

        DRW_TableContentObject fieldContent;
        fieldContent.handle = 0x724u;
        fieldContent.m_parseComplete = true;
        fieldContent.m_semanticContentComplete = true;
        fieldContent.m_content.m_name = "field content";
        fieldContent.m_content.m_description = "one field reference";
        fieldContent.m_content.m_columns.emplace_back();
        fieldContent.m_content.m_columns.front().m_name = "Field";
        DRW_TableRow fieldRow;
        DRW_TableCell fieldCell;
        DRW_TableCellContent fieldValue;
        fieldValue.m_type = 2;
        fieldValue.m_handle = field.handle;
        fieldCell.m_contents.push_back(fieldValue);
        fieldRow.m_cells.push_back(fieldCell);
        fieldContent.m_content.m_rows.push_back(fieldRow);
        auto fieldMetadata =
            std::make_shared<DRW_TableContentDxfMetadata>();
        fieldMetadata->m_columns.resize(1u);
        fieldMetadata->m_columns.front().m_style.m_type = 3;
        fieldMetadata->m_rows.resize(1u);
        fieldMetadata->m_rows.front().m_scope.m_style.m_type = 2;
        fieldMetadata->m_rows.front().m_cells.resize(1u);
        fieldMetadata->m_rows.front().m_cells.front().m_scope
            .m_style.m_type = 1;
        fieldMetadata->m_rows.front().m_cells.front()
            .m_contentFormats.resize(1u);
        fieldMetadata->m_tableStyle.m_type = 4;
        fieldContent.m_dxfMetadata = std::move(fieldMetadata);
        source.tableContents.push_back(std::move(fieldContent));
        DRW_TableContentObject gridFieldContent;
        gridFieldContent.handle = 0x725u;
        gridFieldContent.m_parseComplete = true;
        gridFieldContent.m_semanticContentComplete = true;
        gridFieldContent.m_content.m_name = "grid field content";
        gridFieldContent.m_content.m_description =
            "multiple fields and references in a rectangular grid";
        for (const char* name : {"First", "Second"}) {
            DRW_TableColumn gridColumn;
            gridColumn.m_name = name;
            gridFieldContent.m_content.m_columns.push_back(gridColumn);
        }
        for (std::size_t rowIndex = 0u; rowIndex < 2u; ++rowIndex) {
            DRW_TableRow gridRow;
            for (std::size_t columnIndex = 0u; columnIndex < 2u;
                 ++columnIndex) {
                DRW_TableCell gridCell;
                if (rowIndex == 0u && columnIndex == 0u) {
                    DRW_TableCellContent reference;
                    reference.m_type = 2;
                    reference.m_handle = field.handle;
                    gridCell.m_contents.push_back(reference);
                } else if (rowIndex == 0u && columnIndex == 1u) {
                    DRW_TableCellContent scalar;
                    scalar.m_type = 1;
                    scalar.m_text = "north-east";
                    scalar.m_value.m_dataType = 4;
                    scalar.m_value.m_value.addString(1, scalar.m_text);
                    gridCell.m_contents.push_back(scalar);
                    DRW_TableCellContent reference;
                    reference.m_type = 2;
                    reference.m_handle = secondField.handle;
                    gridCell.m_contents.push_back(reference);
                } else if (rowIndex == 1u && columnIndex == 0u) {
                    DRW_TableCellContent firstReference;
                    firstReference.m_type = 2;
                    firstReference.m_handle = field.handle;
                    gridCell.m_contents.push_back(firstReference);
                    DRW_TableCellContent scalar;
                    scalar.m_type = 1;
                    scalar.m_text = "between fields";
                    scalar.m_value.m_dataType = 4;
                    scalar.m_value.m_value.addString(1, scalar.m_text);
                    gridCell.m_contents.push_back(scalar);
                    DRW_TableCellContent secondReference;
                    secondReference.m_type = 2;
                    secondReference.m_handle = secondField.handle;
                    gridCell.m_contents.push_back(secondReference);
                    gridCell.m_contents.push_back(firstReference);
                } else if (rowIndex == 1u && columnIndex == 1u) {
                    DRW_TableCellContent prefix;
                    prefix.m_type = 1;
                    prefix.m_text = "grid field prefix";
                    prefix.m_value.m_dataType = 4;
                    prefix.m_value.m_value.addString(1, prefix.m_text);
                    gridCell.m_contents.push_back(prefix);
                    DRW_TableCellContent reference;
                    reference.m_type = 2;
                    reference.m_handle = secondField.handle;
                    gridCell.m_contents.push_back(reference);
                }
                gridRow.m_cells.push_back(std::move(gridCell));
            }
            gridFieldContent.m_content.m_rows.push_back(std::move(gridRow));
        }
        auto gridFieldMetadata =
            std::make_shared<DRW_TableContentDxfMetadata>();
        gridFieldMetadata->m_columns.resize(2u);
        for (auto& gridColumn : gridFieldMetadata->m_columns)
            gridColumn.m_style.m_type = 3;
        gridFieldMetadata->m_rows.resize(2u);
        for (std::size_t rowIndex = 0u; rowIndex < 2u; ++rowIndex) {
            auto& metadataRow = gridFieldMetadata->m_rows[rowIndex];
            metadataRow.m_scope.m_style.m_type = 2;
            metadataRow.m_cells.resize(2u);
            for (std::size_t columnIndex = 0u; columnIndex < 2u;
                 ++columnIndex) {
                auto& metadataCell = metadataRow.m_cells[columnIndex];
                metadataCell.m_scope.m_style.m_type = 1;
                metadataCell.m_contentFormats.resize(
                    gridFieldContent.m_content.m_rows[rowIndex]
                        .m_cells[columnIndex].m_contents.size());
            }
        }
        gridFieldMetadata->m_tableStyle.m_type = 4;
        gridFieldContent.m_dxfMetadata = std::move(gridFieldMetadata);
        source.tableContents.push_back(std::move(gridFieldContent));
        DRW_TableContentObject standaloneMultiFieldContent;
        standaloneMultiFieldContent.handle = 0x726u;
        standaloneMultiFieldContent.m_parseComplete = true;
        standaloneMultiFieldContent.m_semanticContentComplete = true;
        standaloneMultiFieldContent.m_content.m_name =
            "standalone multi-field content";
        standaloneMultiFieldContent.m_content.m_description =
            "ordered fields and string in a single cell";
        standaloneMultiFieldContent.m_content.m_columns.emplace_back();
        standaloneMultiFieldContent.m_content.m_columns.front().m_name =
            "Field sequence";
        DRW_TableRow standaloneMultiFieldRow;
        DRW_TableCell standaloneMultiFieldCell;
        DRW_TableCellContent standaloneFirstFieldReference;
        standaloneFirstFieldReference.m_type = 2;
        standaloneFirstFieldReference.m_handle = field.handle;
        standaloneMultiFieldCell.m_contents.push_back(
            standaloneFirstFieldReference);
        DRW_TableCellContent standaloneFieldSeparator;
        standaloneFieldSeparator.m_type = 1;
        standaloneFieldSeparator.m_text = "standalone between fields";
        standaloneFieldSeparator.m_value.m_dataType = 4;
        standaloneFieldSeparator.m_value.m_value.addString(
            1, standaloneFieldSeparator.m_text);
        standaloneMultiFieldCell.m_contents.push_back(
            standaloneFieldSeparator);
        DRW_TableCellContent standaloneSecondFieldReference;
        standaloneSecondFieldReference.m_type = 2;
        standaloneSecondFieldReference.m_handle = secondField.handle;
        standaloneMultiFieldCell.m_contents.push_back(
            standaloneSecondFieldReference);
        standaloneMultiFieldCell.m_contents.push_back(
            standaloneFirstFieldReference);
        standaloneMultiFieldRow.m_cells.push_back(
            std::move(standaloneMultiFieldCell));
        standaloneMultiFieldContent.m_content.m_rows.push_back(
            std::move(standaloneMultiFieldRow));
        auto standaloneMultiFieldMetadata =
            std::make_shared<DRW_TableContentDxfMetadata>();
        standaloneMultiFieldMetadata->m_columns.resize(1u);
        standaloneMultiFieldMetadata->m_columns.front().m_style.m_type = 3;
        standaloneMultiFieldMetadata->m_rows.resize(1u);
        standaloneMultiFieldMetadata->m_rows.front().m_scope.m_style.m_type = 2;
        standaloneMultiFieldMetadata->m_rows.front().m_cells.resize(1u);
        auto& standaloneMultiFieldCellMetadata =
            standaloneMultiFieldMetadata->m_rows.front().m_cells.front();
        standaloneMultiFieldCellMetadata.m_scope.m_style.m_type = 1;
        standaloneMultiFieldCellMetadata.m_contentFormats.resize(4u);
        standaloneMultiFieldMetadata->m_tableStyle.m_type = 4;
        standaloneMultiFieldContent.m_dxfMetadata =
            std::move(standaloneMultiFieldMetadata);
        source.tableContents.push_back(
            std::move(standaloneMultiFieldContent));
        source.standaloneTableContentPresent = true;
        source.tableContentRetainedRecords = 7u;

        const std::string sentinel = "preserve adapter destination";
        {
            std::ofstream output(path, std::ios::binary);
            output.write(sentinel.data(),
                         static_cast<std::streamsize>(sentinel.size()));
        }
        DataLinkAdapter writer;
        const bool refused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream preservedInput(path, std::ios::binary);
        const std::string preserved(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        t.expect(refused && preserved == sentinel,
                 "adapter refuses DATALINK count mismatch without replacing destination");

        source.dataLinks.front().m_customDataCount = 0;
        const bool missingReactorRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream missingReactorInput(path, std::ios::binary);
        const std::string missingReactorPreserved(
            (std::istreambuf_iterator<char>(missingReactorInput)),
            std::istreambuf_iterator<char>());
        t.expect(missingReactorRefused
                     && missingReactorPreserved == sentinel,
                 "adapter refuses unresolved DATALINK reactor without replacing destination");

        source.dataLinks.front().reactorHandles.front() = 0x711u;
        source.tableContents.front().m_content.m_rows.front().m_cells.front()
            .m_dataLinkHandle = 0x799u;
        const bool missingDataLinkRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream missingDataLinkInput(path, std::ios::binary);
        const std::string missingDataLinkPreserved(
            (std::istreambuf_iterator<char>(missingDataLinkInput)),
            std::istreambuf_iterator<char>());
        t.expect(missingDataLinkRefused
                     && missingDataLinkPreserved == sentinel,
                 "adapter refuses unresolved TABLECONTENT DATALINK without replacing destination");

        source.tableContents.front().m_content.m_rows.front().m_cells.front()
            .m_dataLinkHandle = 0x710u;
        DRW_CadValue& cadValue = source.tableContents[1]
            .m_content.m_rows.front().m_cells.front().m_contents.front().m_value;
        cadValue.m_dataType = 2;
        const bool invalidTextValueRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream invalidTextValueInput(path, std::ios::binary);
        const std::string invalidTextValuePreserved(
            (std::istreambuf_iterator<char>(invalidTextValueInput)),
            std::istreambuf_iterator<char>());
        t.expect(invalidTextValueRefused
                     && invalidTextValuePreserved == sentinel,
                 "adapter refuses unsupported TABLECONTENT value without replacing destination");
        cadValue.m_dataType = 4;
        DRW_CadValue& point3dCadValue = source.tableContents[1]
            .m_content.m_rows.front().m_cells.front().m_contents[4].m_value;
        point3dCadValue.m_value.coord()->z =
            std::numeric_limits<double>::infinity();
        const bool invalidPointRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream invalidPointInput(path, std::ios::binary);
        const std::string invalidPointPreserved(
            (std::istreambuf_iterator<char>(invalidPointInput)),
            std::istreambuf_iterator<char>());
        t.expect(invalidPointRefused && invalidPointPreserved == sentinel,
                 "adapter refuses non-finite TABLECONTENT point without replacing destination");
        point3dCadValue.m_value.coord()->z = 5.5;
        DRW_CadValue& dateCadValue = source.tableContents[1]
            .m_content.m_rows.front().m_cells.front().m_contents[5].m_value;
        dateCadValue.m_rawData.pop_back();
        const bool invalidDateRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream invalidDateInput(path, std::ios::binary);
        const std::string invalidDatePreserved(
            (std::istreambuf_iterator<char>(invalidDateInput)),
            std::istreambuf_iterator<char>());
        t.expect(invalidDateRefused && invalidDatePreserved == sentinel,
                 "adapter refuses truncated TABLECONTENT Date without replacing destination");
        dateCadValue.m_rawData.push_back(0x01u);
        contentFormat->m_cellAlignment = 0;
        const bool invalidFormatRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream invalidFormatInput(path, std::ios::binary);
        const std::string invalidFormatPreserved(
            (std::istreambuf_iterator<char>(invalidFormatInput)),
            std::istreambuf_iterator<char>());
        t.expect(invalidFormatRefused
                     && invalidFormatPreserved == sentinel,
                 "adapter refuses unqualified TABLECONTENT content-format override without replacing destination");
        contentFormat->m_cellAlignment = 2;
        richContentFormat->m_propertyOverrideFlags = 0x200u;
        const bool invalidFormatMaskRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream invalidFormatMaskInput(path, std::ios::binary);
        const std::string invalidFormatMaskPreserved(
            (std::istreambuf_iterator<char>(invalidFormatMaskInput)),
            std::istreambuf_iterator<char>());
        t.expect(invalidFormatMaskRefused
                     && invalidFormatMaskPreserved == sentinel,
                 "adapter refuses cell-style-only TABLECONTENT format flags without replacing destination");
        richContentFormat->m_propertyOverrideFlags = 0x1BFu;
        cellMarginStyle.m_horizontalMargin = -0.25;
        const bool invalidCellMarginRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream invalidCellMarginInput(path, std::ios::binary);
        const std::string invalidCellMarginPreserved(
            (std::istreambuf_iterator<char>(invalidCellMarginInput)),
            std::istreambuf_iterator<char>());
        t.expect(invalidCellMarginRefused
                     && invalidCellMarginPreserved == sentinel,
                 "adapter refuses negative TABLECONTENT cell margins atomically");
        cellMarginStyle.m_horizontalMargin = 0.25;
        cellMarginStyle.m_borders.front().m_propertyOverrideFlags = 0x40;
        const bool invalidCellBorderRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream invalidCellBorderInput(path, std::ios::binary);
        const std::string invalidCellBorderPreserved(
            (std::istreambuf_iterator<char>(invalidCellBorderInput)),
            std::istreambuf_iterator<char>());
        t.expect(invalidCellBorderRefused
                     && invalidCellBorderPreserved == sentinel,
                 "adapter refuses unqualified TABLECONTENT border flags atomically");
        cellMarginStyle.m_borders.front().m_propertyOverrideFlags = 0x10;
        DRW_TableCellAttribute& blockAttribute = source.tableContents[2]
            .m_content.m_rows.front().m_cells.front().m_attributes.front();
        blockAttribute.m_attdefHandle = 0x7FFFu;
        const bool missingAttdefRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream missingAttdefInput(path, std::ios::binary);
        const std::string missingAttdefPreserved(
            (std::istreambuf_iterator<char>(missingAttdefInput)),
            std::istreambuf_iterator<char>());
        t.expect(missingAttdefRefused && missingAttdefPreserved == sentinel,
                 "adapter refuses TABLECONTENT attributes with a missing ATTDEF target");
        blockAttribute.m_attdefHandle = attributeDefinition->handle;
        attributeDefinition->parentHandle = 0x733u;
        const bool wrongOwnerRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream wrongOwnerInput(path, std::ios::binary);
        const std::string wrongOwnerPreserved(
            (std::istreambuf_iterator<char>(wrongOwnerInput)),
            std::istreambuf_iterator<char>());
        t.expect(wrongOwnerRefused && wrongOwnerPreserved == sentinel,
                 "adapter refuses TABLECONTENT ATTDEF targets owned by another BLOCK_RECORD");
        attributeDefinition->parentHandle = attributeBlockRecord.handle;
        DRW_TableCellAttribute& secondBlockAttribute = source.tableContents[2]
            .m_content.m_rows.front().m_cells.front().m_attributes[1];
        secondBlockAttribute.m_attdefHandle = attributeDefinition->handle;
        const bool duplicateAttdefRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream duplicateAttdefInput(path, std::ios::binary);
        const std::string duplicateAttdefPreserved(
            (std::istreambuf_iterator<char>(duplicateAttdefInput)),
            std::istreambuf_iterator<char>());
        t.expect(duplicateAttdefRefused
                     && duplicateAttdefPreserved == sentinel,
                 "adapter refuses duplicate TABLECONTENT ATTDEF targets");
        secondBlockAttribute.m_attdefHandle = secondAttributeDefinition->handle;
        DRW_TableCellContent& tableFieldReference = source.tableContents[4]
            .m_content.m_rows.front().m_cells.front().m_contents.front();
        tableFieldReference.m_handle = 0x7FFFu;
        const bool missingFieldRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream missingFieldInput(path, std::ios::binary);
        const std::string missingFieldPreserved(
            (std::istreambuf_iterator<char>(missingFieldInput)),
            std::istreambuf_iterator<char>());
        t.expect(missingFieldRefused && missingFieldPreserved == sentinel,
                 "adapter refuses TABLECONTENT references to an absent FIELD object");
        tableFieldReference.m_handle = 0x740u;
        DRW_TableCellContent& firstGridFieldReference = source.tableContents[5]
            .m_content.m_rows[0].m_cells[0].m_contents.front();
        firstGridFieldReference.m_handle = 0x7FFFu;
        const bool missingGridFieldRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream missingGridFieldInput(path, std::ios::binary);
        const std::string missingGridFieldPreserved(
            (std::istreambuf_iterator<char>(missingGridFieldInput)),
            std::istreambuf_iterator<char>());
        t.expect(missingGridFieldRefused
                     && missingGridFieldPreserved == sentinel
                     && source.tableContents.size() == 7u
                     && firstGridFieldReference.m_handle == 0x7FFFu
                     && source.tableContents[5].m_content.m_rows[1]
                            .m_cells[1].m_contents[1].m_handle == 0x741u,
                 "adapter refuses a missing multi-cell FIELD target atomically");
        firstGridFieldReference.m_handle = 0x740u;
        DRW_TableCellContent& mutatedStandaloneSecondReference =
            source.tableContents[6].m_content.m_rows.front()
                .m_cells.front().m_contents[2];
        mutatedStandaloneSecondReference.m_handle = 0x7FFFu;
        const bool missingStandaloneFieldRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream missingStandaloneFieldInput(path, std::ios::binary);
        const std::string missingStandaloneFieldPreserved(
            (std::istreambuf_iterator<char>(missingStandaloneFieldInput)),
            std::istreambuf_iterator<char>());
        t.expect(missingStandaloneFieldRefused
                     && missingStandaloneFieldPreserved == sentinel
                     && source.tableContents[6].m_content.m_rows.front()
                            .m_cells.front().m_contents[0].m_handle == 0x740u
                     && mutatedStandaloneSecondReference.m_handle == 0x7FFFu,
                 "adapter refuses a missing standalone FIELD target atomically");
        mutatedStandaloneSecondReference.m_handle = 0x741u;
        source.fields.front().m_evaluationOptionFlags = 1;
        const bool unsupportedFieldStateRefused = !writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        std::ifstream unsupportedFieldStateInput(path, std::ios::binary);
        const std::string unsupportedFieldStatePreserved(
            (std::istreambuf_iterator<char>(unsupportedFieldStateInput)),
            std::istreambuf_iterator<char>());
        t.expect(unsupportedFieldStateRefused
                     && unsupportedFieldStatePreserved == sentinel,
                 "adapter refuses unqualified FIELD state without replacing destination");
        source.fields.front().m_evaluationOptionFlags = 0;
        const bool exported = writer.fileExport(
            path.string(), DRW::AC1027, binary, &source, false);
        FixtureInterface reader;
        dx_data readback;
        const bool imported = exported
            && reader.fileImport(path.string(), &readback, false);
        const auto outputFields = materialBodyControls::physicalTags(path, binary);
        std::size_t contentBegin = outputFields.size();
        std::size_t contentEnd = outputFields.size();
        for (std::size_t i = 0u; i + 1u < outputFields.size(); ++i) {
            if (outputFields[i] == std::make_pair(0, std::string("TABLECONTENT"))
                && outputFields[i + 1u] == std::make_pair(5, std::string("1721"))) {
                contentBegin = i + 1u;
                contentEnd = contentBegin;
                while (contentEnd < outputFields.size()
                    && outputFields[contentEnd].first != 0)
                    ++contentEnd;
                break;
            }
        }
        const auto integerFieldEquals = [](const std::pair<int, std::string>& field,
                int code, int expected) {
            if (field.first != code)
                return false;
            try {
                return std::stoi(field.second) == expected;
            } catch (...) {
                return false;
            }
        };
        const auto objectSpan = [&outputFields](const std::string& name,
                const std::string& handle, std::size_t& begin,
                std::size_t& end) {
            for (std::size_t i = 0u; i + 1u < outputFields.size(); ++i) {
                if (outputFields[i] != std::make_pair(0, name))
                    continue;
                std::size_t stop = i + 1u;
                bool matchingHandle = false;
                while (stop < outputFields.size()
                    && outputFields[stop].first != 0) {
                    matchingHandle = matchingHandle
                        || outputFields[stop]
                            == std::make_pair(5, handle);
                    ++stop;
                }
                if (matchingHandle) {
                    begin = i;
                    end = stop;
                    return true;
                }
            }
            return false;
        };
        const auto containsOrderedFields = [&outputFields](std::size_t begin,
                std::size_t end,
                const std::vector<std::pair<int, std::string>>& expected) {
            std::size_t cursor = begin;
            for (const auto& field : expected) {
                const auto matches = [&field](
                        const std::pair<int, std::string>& actual) {
                    if (actual.first != field.first)
                        return false;
                    switch (field.first) {
                    case 90:
                    case 91:
                    case 92:
                    case 93:
                    case 94:
                    case 95:
                    case 96:
                    case 97:
                    case 98:
                        try {
                            return std::stoi(actual.second)
                                == std::stoi(field.second);
                        } catch (...) {
                            return false;
                        }
                    default:
                        return actual.second == field.second;
                    }
                };
                while (cursor < end && !matches(outputFields[cursor]))
                    ++cursor;
                if (cursor == end)
                    return false;
                ++cursor;
            }
            return true;
        };
        std::size_t fieldBegin = outputFields.size();
        std::size_t fieldEnd = outputFields.size();
        std::size_t fieldContentBegin = outputFields.size();
        std::size_t fieldContentEnd = outputFields.size();
        const bool fieldAndConsumerSpans = objectSpan(
                "FIELD", "1740", fieldBegin, fieldEnd)
            && objectSpan("TABLECONTENT", "1724", fieldContentBegin,
                          fieldContentEnd);
        const bool exactFieldWire = fieldAndConsumerSpans
            && fieldBegin < fieldContentBegin
            && containsOrderedFields(fieldBegin, fieldEnd,
                {{100, "AcDbField"}, {1, "AcExpr"},
                 {2, "%<test-expression>%"}, {90, "0"}, {97, "0"},
                 {93, "0"}, {7, "ACFD_FIELD_VALUE"}, {93, "0"},
                 {90, "4"}, {1, "42"}, {94, "0"},
                 {304, "ACVALUE_END"}, {301, ""}, {98, "0"}});
        bool exactFieldReferenceWire = false;
        if (fieldAndConsumerSpans) {
            for (std::size_t i = fieldContentBegin;
                 i + 5u < fieldContentEnd; ++i) {
                if (outputFields[i]
                        != std::make_pair(302, std::string("CONTENT"))
                    || outputFields[i + 1u]
                        != std::make_pair(1,
                            std::string("CELLCONTENT_BEGIN")))
                    continue;
                exactFieldReferenceWire =
                    integerFieldEquals(outputFields[i + 2u], 90, 2)
                    && outputFields[i + 3u]
                        == std::make_pair(340, std::string("1740"))
                    && integerFieldEquals(outputFields[i + 4u], 91, 0)
                    && outputFields[i + 5u]
                        == std::make_pair(309,
                            std::string("CELLCONTENT_END"));
                break;
            }
        }
        const DRW_Field* emittedField = nullptr;
        for (const DRW_Field& field : readback.fields) {
            if (field.handle == 0x1740u)
                emittedField = &field;
        }
        const DRW_TableContentObject* emittedFieldContent = nullptr;
        for (const DRW_TableContentObject& value : readback.tableContents) {
            if (value.handle == 0x1724u)
                emittedFieldContent = &value;
        }
        bool typedFieldReferenceMatch = emittedField != nullptr
            && emittedFieldContent != nullptr
            && emittedField->m_evaluatorId == "AcExpr"
            && emittedField->m_fieldCode == "%<test-expression>%"
            && emittedField->m_value.m_dataType == 4
            && emittedField->m_value.m_value.type() == DRW_Variant::STRING
            && emittedField->m_value.m_value.c_str() == std::string("42");
        if (typedFieldReferenceMatch) {
            const auto& fieldContents = emittedFieldContent->m_content
                .m_rows.front().m_cells.front().m_contents;
            typedFieldReferenceMatch = fieldContents.size() == 1u
                && fieldContents.front().m_type == 2
                && fieldContents.front().m_handle == emittedField->handle;
        }
        t.expect(exactFieldWire,
                 binary
                     ? "binary FIELD is emitted before its consumer with exact scalar wire fields"
                     : "ASCII FIELD is emitted before its consumer with exact scalar wire fields");
        t.expect(exactFieldReferenceWire,
                 binary
                     ? "binary TABLECONTENT writes the exact remapped type-2 FIELD handle"
                     : "ASCII TABLECONTENT writes the exact remapped type-2 FIELD handle");
        t.expect(typedFieldReferenceMatch,
                 binary
                     ? "binary FIELD and TABLECONTENT type-2 reference survive typed readback"
                     : "ASCII FIELD and TABLECONTENT type-2 reference survive typed readback");
        std::size_t gridContentBegin = outputFields.size();
        std::size_t gridContentEnd = outputFields.size();
        const bool gridConsumerSpan = objectSpan("TABLECONTENT", "1725",
            gridContentBegin, gridContentEnd);
        std::vector<std::string> emittedGridReferenceHandles;
        for (std::size_t i = gridContentBegin;
             gridConsumerSpan && i + 5u < gridContentEnd; ++i) {
            if (outputFields[i]
                    != std::make_pair(302, std::string("CONTENT"))
                || outputFields[i + 1u]
                    != std::make_pair(1,
                        std::string("CELLCONTENT_BEGIN")))
                continue;
            if (integerFieldEquals(outputFields[i + 2u], 90, 2)
                && outputFields[i + 3u].first == 340
                && integerFieldEquals(outputFields[i + 4u], 91, 0)
                && outputFields[i + 5u]
                    == std::make_pair(309,
                        std::string("CELLCONTENT_END")))
                emittedGridReferenceHandles.push_back(
                    outputFields[i + 3u].second);
        }
        std::size_t secondFieldBegin = outputFields.size();
        std::size_t secondFieldEnd = outputFields.size();
        const bool bothFieldsPrecedeConsumer = objectSpan(
                "FIELD", "1740", fieldBegin, fieldEnd)
            && objectSpan("FIELD", "1741", secondFieldBegin, secondFieldEnd)
            && fieldBegin < gridContentBegin
            && secondFieldBegin < gridContentBegin;
        const std::vector<std::string> expectedGridReferences{
            "1740", "1741", "1740", "1741", "1740", "1741"};
        const bool exactGridFieldReferences = gridConsumerSpan
            && bothFieldsPrecedeConsumer
            && emittedGridReferenceHandles == expectedGridReferences;
        const DRW_TableContentObject* emittedGridFieldContent = nullptr;
        for (const DRW_TableContentObject& value : readback.tableContents) {
            if (value.handle == 0x1725u)
                emittedGridFieldContent = &value;
        }
        bool typedGridFieldReferences = emittedGridFieldContent != nullptr
            && emittedGridFieldContent->m_content.m_rows.size() == 2u
            && emittedGridFieldContent->m_content.m_rows[0].m_cells.size() == 2u
            && emittedGridFieldContent->m_content.m_rows[1].m_cells.size() == 2u;
        if (typedGridFieldReferences) {
            const auto& topLeft = emittedGridFieldContent->m_content
                .m_rows[0].m_cells[0].m_contents;
            const auto& topRight = emittedGridFieldContent->m_content
                .m_rows[0].m_cells[1].m_contents;
            const auto& bottomLeft = emittedGridFieldContent->m_content
                .m_rows[1].m_cells[0].m_contents;
            const auto& bottomRight = emittedGridFieldContent->m_content
                .m_rows[1].m_cells[1].m_contents;
            typedGridFieldReferences = topLeft.size() == 1u
                && topLeft[0].m_type == 2
                && topLeft[0].m_handle == 0x1740u
                && topRight.size() == 2u
                && topRight[0].m_type == 1
                && topRight[0].m_text == "north-east"
                && topRight[1].m_type == 2
                && topRight[1].m_handle == 0x1741u
                && bottomLeft.size() == 4u
                && bottomLeft[0].m_type == 2
                && bottomLeft[0].m_handle == 0x1740u
                && bottomLeft[1].m_type == 1
                && bottomLeft[1].m_text == "between fields"
                && bottomLeft[2].m_type == 2
                && bottomLeft[2].m_handle == 0x1741u
                && bottomLeft[3].m_type == 2
                && bottomLeft[3].m_handle == 0x1740u
                && bottomRight.size() == 2u
                && bottomRight[0].m_type == 1
                && bottomRight[0].m_text == "grid field prefix"
                && bottomRight[1].m_type == 2
                && bottomRight[1].m_handle == 0x1741u
                && readback.fields.size() == 2u;
            if (typedGridFieldReferences) {
                const DRW_Field* firstReadbackField = nullptr;
                const DRW_Field* secondReadbackField = nullptr;
                for (const DRW_Field& candidate : readback.fields) {
                    if (candidate.handle == 0x1740u)
                        firstReadbackField = &candidate;
                    else if (candidate.handle == 0x1741u)
                        secondReadbackField = &candidate;
                }
                typedGridFieldReferences = firstReadbackField != nullptr
                    && secondReadbackField != nullptr
                    && firstReadbackField->m_fieldCode
                        == "%<test-expression>%"
                    && firstReadbackField->m_value.m_value.c_str()
                        == std::string("42")
                    && secondReadbackField->m_fieldCode
                        == "%<second-test-expression>%"
                    && secondReadbackField->m_value.m_value.c_str()
                        == std::string("84");
            }
        }
        t.expect(exactGridFieldReferences,
                 binary
                     ? "binary TABLECONTENT grid emits both exact remapped FIELD references"
                     : "ASCII TABLECONTENT grid emits both exact remapped FIELD references");
        t.expect(typedGridFieldReferences,
                 binary
                     ? "binary TABLECONTENT grid preserves repeated FIELD targets and content order"
                     : "ASCII TABLECONTENT grid preserves repeated FIELD targets and content order");
        std::size_t standaloneFieldContentBegin = outputFields.size();
        std::size_t standaloneFieldContentEnd = outputFields.size();
        const bool standaloneFieldContentSpan = objectSpan(
            "TABLECONTENT", "1726", standaloneFieldContentBegin,
            standaloneFieldContentEnd);
        std::vector<std::pair<int, std::string>> standaloneContentOrder;
        for (std::size_t i = standaloneFieldContentBegin;
             standaloneFieldContentSpan && i + 2u < standaloneFieldContentEnd;
             ++i) {
            if (outputFields[i]
                    != std::make_pair(302, std::string("CONTENT"))
                || outputFields[i + 1u]
                    != std::make_pair(1,
                        std::string("CELLCONTENT_BEGIN")))
                continue;
            const auto contentEnd = std::find(
                outputFields.begin() + static_cast<std::ptrdiff_t>(i + 2u),
                outputFields.begin()
                    + static_cast<std::ptrdiff_t>(standaloneFieldContentEnd),
                std::make_pair(309, std::string("CELLCONTENT_END")));
            if (contentEnd == outputFields.begin()
                    + static_cast<std::ptrdiff_t>(standaloneFieldContentEnd))
                break;
            const std::size_t contentEndIndex = static_cast<std::size_t>(
                contentEnd - outputFields.begin());
            if (integerFieldEquals(outputFields[i + 2u], 90, 2)) {
                if (i + 4u >= contentEndIndex
                    || outputFields[i + 3u].first != 340
                    || !integerFieldEquals(outputFields[i + 4u], 91, 0))
                    break;
                standaloneContentOrder.emplace_back(
                    2, outputFields[i + 3u].second);
            } else if (integerFieldEquals(outputFields[i + 2u], 90, 1)) {
                const auto value = std::find(
                    outputFields.begin() + static_cast<std::ptrdiff_t>(i + 3u),
                    outputFields.begin()
                        + static_cast<std::ptrdiff_t>(contentEndIndex),
                    std::make_pair(1,
                        std::string("standalone between fields")));
                if (value == outputFields.begin()
                        + static_cast<std::ptrdiff_t>(contentEndIndex))
                    break;
                standaloneContentOrder.emplace_back(1, value->second);
            } else {
                break;
            }
            i = contentEndIndex;
        }
        const bool exactStandaloneFieldReferences =
            standaloneFieldContentSpan
            && bothFieldsPrecedeConsumer
            && fieldBegin < standaloneFieldContentBegin
            && secondFieldBegin < standaloneFieldContentBegin
            && standaloneContentOrder
                == std::vector<std::pair<int, std::string>>{
                    {2, "1740"}, {1, "standalone between fields"},
                    {2, "1741"}, {2, "1740"}};
        const DRW_TableContentObject* emittedStandaloneFieldContent = nullptr;
        for (const DRW_TableContentObject& value : readback.tableContents) {
            if (value.handle == 0x1726u)
                emittedStandaloneFieldContent = &value;
        }
        bool typedStandaloneFieldReferences =
            emittedStandaloneFieldContent != nullptr
            && emittedStandaloneFieldContent->m_content.m_columns.size() == 1u
            && emittedStandaloneFieldContent->m_content.m_rows.size() == 1u
            && emittedStandaloneFieldContent->m_content.m_rows.front()
                .m_cells.size() == 1u;
        if (typedStandaloneFieldReferences) {
            const auto& contents = emittedStandaloneFieldContent->m_content
                .m_rows.front().m_cells.front().m_contents;
            typedStandaloneFieldReferences = contents.size() == 4u
                && contents[0].m_type == 2
                && contents[0].m_handle == 0x1740u
                && contents[1].m_type == 1
                && contents[1].m_text == "standalone between fields"
                && contents[2].m_type == 2
                && contents[2].m_handle == 0x1741u
                && contents[3].m_type == 2
                && contents[3].m_handle == 0x1740u;
        }
        t.expect(exactStandaloneFieldReferences,
                 binary
                     ? "binary standalone TABLECONTENT preserves repeated FIELD wire order"
                     : "ASCII standalone TABLECONTENT preserves repeated FIELD wire order");
        t.expect(typedStandaloneFieldReferences,
                 binary
                     ? "binary standalone TABLECONTENT preserves multiple FIELD readback"
                     : "ASCII standalone TABLECONTENT preserves multiple FIELD readback");
        const auto pointFieldsMatch = [&](int dataType, int dataSize,
                const std::vector<std::pair<int, double>>& coordinates) {
            const std::size_t coordinateCount = coordinates.size();
            if (contentBegin == outputFields.size()
                || contentEnd > outputFields.size())
                return false;
            for (std::size_t i = contentBegin; i < contentEnd; ++i) {
                if (!integerFieldEquals(outputFields[i], 90, dataType))
                    continue;
                const std::size_t end = i + 1u + coordinateCount + 1u;
                if (end >= contentEnd
                    || !integerFieldEquals(outputFields[i + 1u], 92, dataSize))
                    continue;
                bool matches = true;
                for (std::size_t coordinate = 0u;
                     coordinate < coordinateCount; ++coordinate) {
                    const auto& field = outputFields[i + 2u + coordinate];
                    if (field.first != coordinates[coordinate].first) {
                        matches = false;
                        break;
                    }
                    try {
                        if (std::stod(field.second) != coordinates[coordinate].second) {
                            matches = false;
                            break;
                        }
                    } catch (...) {
                        matches = false;
                        break;
                    }
                }
                if (matches && integerFieldEquals(outputFields[end], 94, 0))
                    return true;
            }
            return false;
        };
        const bool exactPointFields = pointFieldsMatch(16, 16,
                {{11, 2.5}, {21, -4.25}})
            && pointFieldsMatch(32, 24,
                {{11, 0.125}, {21, -2.75}, {31, 5.5}});
        bool exactDateFields = false;
        for (std::size_t i = contentBegin; i + 3u < contentEnd; ++i) {
            if (integerFieldEquals(outputFields[i], 90, 8)
                && integerFieldEquals(outputFields[i + 1u], 92, 8)
                && outputFields[i + 2u]
                    == std::make_pair(310, std::string("0807060504030201"))
                && integerFieldEquals(outputFields[i + 3u], 94, 0)) {
                exactDateFields = true;
                break;
            }
        }
        bool exactContentFormatFields = false;
        for (std::size_t i = contentBegin; i + 16u < contentEnd; ++i) {
            if (outputFields[i]
                    != std::make_pair(1, std::string("FORMATTEDCELLCONTENT_BEGIN")))
                continue;
            const auto realFieldEquals = [&outputFields](std::size_t index,
                    int code, double expected) {
                if (outputFields[index].first != code)
                    return false;
                try {
                    return std::stod(outputFields[index].second) == expected;
                } catch (...) {
                    return false;
                }
            };
            exactContentFormatFields =
                integerFieldEquals(outputFields[i + 1u], 170, 1)
                && outputFields[i + 2u]
                    == std::make_pair(300, std::string("CONTENTFORMAT"))
                && outputFields[i + 3u]
                    == std::make_pair(1, std::string("CONTENTFORMAT_BEGIN"))
                && integerFieldEquals(outputFields[i + 4u], 90, 16)
                && integerFieldEquals(outputFields[i + 5u], 91, 0)
                && integerFieldEquals(outputFields[i + 6u], 92, 0)
                && integerFieldEquals(outputFields[i + 7u], 93, 0)
                && outputFields[i + 8u] == std::make_pair(300, std::string())
                && realFieldEquals(i + 9u, 40, 0.0)
                && realFieldEquals(i + 10u, 140, 1.0)
                && integerFieldEquals(outputFields[i + 11u], 94, 2)
                && integerFieldEquals(outputFields[i + 12u], 62, 0)
                && outputFields[i + 13u] == std::make_pair(340, std::string("0"))
                && realFieldEquals(i + 14u, 144, 0.0)
                && outputFields[i + 15u]
                    == std::make_pair(309, std::string("CONTENTFORMAT_END"))
                && outputFields[i + 16u]
                    == std::make_pair(309,
                        std::string("FORMATTEDCELLCONTENT_END"));
            break;
        }
        bool exactRichContentFormatFields = false;
        for (std::size_t i = contentBegin; i + 17u < contentEnd; ++i) {
            if (outputFields[i]
                    != std::make_pair(1, std::string("FORMATTEDCELLCONTENT_BEGIN"))
                || !integerFieldEquals(outputFields[i + 1u], 170, 1)
                || outputFields[i + 2u]
                    != std::make_pair(300, std::string("CONTENTFORMAT")))
                continue;
            if (outputFields[i + 8u].first != 300
                || outputFields[i + 8u].second != "%0.2f"
                || outputFields[i + 9u].first != 40
                || outputFields[i + 10u].first != 140
                || outputFields[i + 11u].first != 94
                || outputFields[i + 12u].first != 62
                || outputFields[i + 13u].first != 420
                || outputFields[i + 14u]
                    != std::make_pair(340, std::string("0"))
                || outputFields[i + 15u].first != 144)
                continue;
            const auto realFieldEquals = [&outputFields](std::size_t index,
                    int code, double expected) {
                if (outputFields[index].first != code)
                    return false;
                try {
                    return std::stod(outputFields[index].second) == expected;
                } catch (...) {
                    return false;
                }
            };
            exactRichContentFormatFields =
                outputFields[i + 3u]
                    == std::make_pair(1, std::string("CONTENTFORMAT_BEGIN"))
                && integerFieldEquals(outputFields[i + 4u], 90, 0x1BF)
                && integerFieldEquals(outputFields[i + 5u], 91, 0x100)
                && integerFieldEquals(outputFields[i + 6u], 92, 2)
                && integerFieldEquals(outputFields[i + 7u], 93, 1)
                && realFieldEquals(i + 9u, 40, 0.125)
                && realFieldEquals(i + 10u, 140, 2.0)
                && integerFieldEquals(outputFields[i + 11u], 94, 5)
                && integerFieldEquals(outputFields[i + 12u], 62, 0)
                && integerFieldEquals(outputFields[i + 13u], 420, 0x123456)
                && realFieldEquals(i + 15u, 144, 3.25)
                && outputFields[i + 16u]
                    == std::make_pair(309, std::string("CONTENTFORMAT_END"))
                && outputFields[i + 17u]
                    == std::make_pair(309,
                        std::string("FORMATTEDCELLCONTENT_END"));
            if (exactRichContentFormatFields)
                break;
        }
        bool exactCellStyleFields = false;
        for (std::size_t i = contentBegin; i + 43u < contentEnd; ++i) {
            if (outputFields[i]
                    != std::make_pair(1, std::string("TABLEFORMAT_BEGIN"))
                || !integerFieldEquals(outputFields[i + 1u], 90, 1)
                || !integerFieldEquals(outputFields[i + 2u], 170, 1))
                continue;
            const auto realFieldEquals = [&outputFields](std::size_t index,
                    int code, double expected) {
                if (index >= outputFields.size()
                    || outputFields[index].first != code)
                    return false;
                try {
                    return std::stod(outputFields[index].second) == expected;
                } catch (...) {
                    return false;
                }
            };
            static constexpr std::array<double, 6> margins{{
                0.125, 0.25, 0.375, 0.5, 0.625, 0.75}};
            exactCellStyleFields =
                integerFieldEquals(outputFields[i + 3u], 91, 0)
                && integerFieldEquals(outputFields[i + 4u], 92, 0)
                && integerFieldEquals(outputFields[i + 5u], 62, 0)
                && integerFieldEquals(outputFields[i + 6u], 93, 0)
                && outputFields[i + 7u]
                    == std::make_pair(300, std::string("CONTENTFORMAT"))
                && outputFields[i + 8u]
                    == std::make_pair(1,
                        std::string("CONTENTFORMAT_BEGIN"))
                && integerFieldEquals(outputFields[i + 9u], 90, 0)
                && integerFieldEquals(outputFields[i + 10u], 91, 0)
                && integerFieldEquals(outputFields[i + 11u], 92, 0)
                && integerFieldEquals(outputFields[i + 12u], 93, 0)
                && outputFields[i + 13u]
                    == std::make_pair(300, std::string())
                && realFieldEquals(i + 14u, 40, 0.0)
                && realFieldEquals(i + 15u, 140, 1.0)
                && integerFieldEquals(outputFields[i + 16u], 94, 0)
                && integerFieldEquals(outputFields[i + 17u], 62, 0)
                && outputFields[i + 18u]
                    == std::make_pair(340, std::string("0"))
                && realFieldEquals(i + 19u, 144, 0.0)
                && outputFields[i + 20u]
                    == std::make_pair(309,
                        std::string("CONTENTFORMAT_END"))
                && integerFieldEquals(outputFields[i + 21u], 171, 1)
                && outputFields[i + 22u]
                    == std::make_pair(301, std::string("MARGIN"))
                && outputFields[i + 23u]
                    == std::make_pair(1,
                        std::string("CELLMARGIN_BEGIN"));
            for (std::size_t margin = 0u;
                 exactCellStyleFields && margin < margins.size(); ++margin)
                exactCellStyleFields = realFieldEquals(
                    i + 24u + margin, 40, margins[margin]);
            exactCellStyleFields = exactCellStyleFields
                && outputFields[i + 30u]
                    == std::make_pair(309,
                        std::string("CELLMARGIN_END"))
                && integerFieldEquals(outputFields[i + 31u], 94, 1)
                && integerFieldEquals(outputFields[i + 32u], 95, 1)
                && outputFields[i + 33u]
                    == std::make_pair(302, std::string("GRIDFORMAT"))
                && outputFields[i + 34u]
                    == std::make_pair(1,
                        std::string("GRIDFORMAT_BEGIN"))
                && integerFieldEquals(outputFields[i + 35u], 90, 0x10)
                && integerFieldEquals(outputFields[i + 36u], 91, 0)
                && integerFieldEquals(outputFields[i + 37u], 62, 0)
                && integerFieldEquals(outputFields[i + 38u], 92, 0)
                && outputFields[i + 39u]
                    == std::make_pair(340, std::string("0"))
                && integerFieldEquals(outputFields[i + 40u], 93, 1)
                && realFieldEquals(i + 41u, 40, 0.0)
                && outputFields[i + 42u]
                    == std::make_pair(309,
                        std::string("GRIDFORMAT_END"))
                && outputFields[i + 43u]
                    == std::make_pair(309,
                        std::string("TABLEFORMAT_END"));
            break;
        }
        t.expect(exported && imported && readback.dataLinks.size() == 2u
                     && readback.tableContents.size() == 7u
                     && readback.fields.size() == 2u
                     && exactPointFields && exactDateFields
                     && exactContentFormatFields && exactCellStyleFields
                     && exactRichContentFormatFields,
                 "adapter emits linked TABLECONTENT, scalar/point/Date values, content formats, and cell style margins/borders");
        const DRW_TableContentObject* blockAttributeContent = nullptr;
        for (const DRW_TableContentObject& value : readback.tableContents) {
            if (value.handle == 0x1722u)
                blockAttributeContent = &value;
        }
        const dx_ifaceBlock* emittedAttributeBlock = nullptr;
        const DRW_Attdef* emittedAttributeDefinition = nullptr;
        const DRW_Attdef* emittedSecondAttributeDefinition = nullptr;
        const DRW_Attdef* emittedThirdAttributeDefinition = nullptr;
        for (const dx_ifaceBlock* block : readback.blocks) {
            if (block == nullptr || block->name != attributeBlockRecord.name)
                continue;
            emittedAttributeBlock = block;
            for (const DRW_Entity* entity : block->ent) {
                if (const auto* definition =
                        dynamic_cast<const DRW_Attdef*>(entity)) {
                    if (definition->tag == "TABLE_TAG")
                        emittedAttributeDefinition = definition;
                    else if (definition->tag == "TABLE_TAG_2")
                        emittedSecondAttributeDefinition = definition;
                    else if (definition->tag == "TABLE_TAG_3")
                        emittedThirdAttributeDefinition = definition;
                }
            }
        }
        std::size_t blockContentBegin = outputFields.size();
        std::size_t blockContentEnd = outputFields.size();
        for (std::size_t i = 0u; i + 1u < outputFields.size(); ++i) {
            if (outputFields[i] == std::make_pair(0, std::string("TABLECONTENT"))
                && outputFields[i + 1u]
                    == std::make_pair(5, std::string("1722"))) {
                blockContentBegin = i + 1u;
                blockContentEnd = blockContentBegin;
                while (blockContentEnd < outputFields.size()
                    && outputFields[blockContentEnd].first != 0)
                    ++blockContentEnd;
                break;
            }
        }
        const auto handleFieldEquals = [&outputFields](std::size_t index,
                int code, std::uint32_t expected) {
            if (index >= outputFields.size()
                || outputFields[index].first != code)
                return false;
            try {
                return std::stoul(outputFields[index].second, nullptr, 16)
                    == expected;
            } catch (...) {
                return false;
            }
        };
        bool exactBlockAttributeFields = false;
        if (blockContentBegin < blockContentEnd
            && blockContentBegin + 14u < blockContentEnd
            && emittedAttributeBlock != nullptr
            && emittedAttributeDefinition != nullptr
            && emittedSecondAttributeDefinition != nullptr
            && emittedThirdAttributeDefinition != nullptr) {
            for (std::size_t i = blockContentBegin;
                 i + 14u < blockContentEnd; ++i) {
                if (outputFields[i]
                        != std::make_pair(302, std::string("CONTENT"))
                    || outputFields[i + 1u]
                        != std::make_pair(1,
                            std::string("CELLCONTENT_BEGIN")))
                    continue;
                exactBlockAttributeFields =
                    integerFieldEquals(outputFields[i + 2u], 90, 4)
                    && handleFieldEquals(i + 3u, 340,
                        emittedAttributeBlock->parentHandle)
                    && integerFieldEquals(outputFields[i + 4u], 91, 3)
                    && handleFieldEquals(i + 5u, 330,
                        emittedAttributeDefinition->handle)
                    && outputFields[i + 6u]
                        == std::make_pair(301,
                            std::string("table cell attribute"))
                    && integerFieldEquals(outputFields[i + 7u], 92, 1)
                    && handleFieldEquals(i + 8u, 330,
                        emittedSecondAttributeDefinition->handle)
                    && outputFields[i + 9u]
                        == std::make_pair(301,
                            std::string("second table cell attribute"))
                    && integerFieldEquals(outputFields[i + 10u], 92, 2)
                    && handleFieldEquals(i + 11u, 330,
                        emittedThirdAttributeDefinition->handle)
                    && outputFields[i + 12u]
                        == std::make_pair(301,
                            std::string("third table cell attribute"))
                    && integerFieldEquals(outputFields[i + 13u], 92, 3)
                    && outputFields[i + 14u]
                        == std::make_pair(309,
                            std::string("CELLCONTENT_END"));
                break;
            }
        }
        bool blockAttributeReadback = false;
        if (blockAttributeContent != nullptr
            && emittedAttributeBlock != nullptr
            && emittedAttributeDefinition != nullptr
            && emittedSecondAttributeDefinition != nullptr
            && emittedThirdAttributeDefinition != nullptr) {
            const DRW_TableCell& actualCell = blockAttributeContent->m_content
                .m_rows.front().m_cells.front();
            blockAttributeReadback = actualCell.m_contents.size() == 1u
                && actualCell.m_contents.front().m_type == 4
                && actualCell.m_contents.front().m_handle
                    == emittedAttributeBlock->parentHandle
                && actualCell.m_attributes.size() == 3u
                && actualCell.m_attributes.front().m_attdefHandle
                    == emittedAttributeDefinition->handle
                && actualCell.m_attributes.front().m_contentIndex == 0u
                && actualCell.m_attributes.front().m_index == 1
                && actualCell.m_attributes.front().m_text
                    == "table cell attribute"
                && actualCell.m_attributes[1].m_attdefHandle
                    == emittedSecondAttributeDefinition->handle
                && actualCell.m_attributes[1].m_contentIndex == 0u
                && actualCell.m_attributes[1].m_index == 2
                && actualCell.m_attributes[1].m_text
                    == "second table cell attribute"
                && actualCell.m_attributes[2].m_attdefHandle
                    == emittedThirdAttributeDefinition->handle
                && actualCell.m_attributes[2].m_contentIndex == 0u
                && actualCell.m_attributes[2].m_index == 3
                && actualCell.m_attributes[2].m_text
                    == "third table cell attribute"
                && emittedAttributeDefinition->parentHandle
                    == emittedAttributeBlock->parentHandle
                && emittedSecondAttributeDefinition->parentHandle
                    == emittedAttributeBlock->parentHandle
                && emittedThirdAttributeDefinition->parentHandle
                    == emittedAttributeBlock->parentHandle;
        }
        t.expect(exactBlockAttributeFields && blockAttributeReadback,
                 binary
                     ? "binary TABLECONTENT block cell emits exact remapped ATTDEF fields and reads back ownership"
                     : "ASCII TABLECONTENT block cell emits exact remapped ATTDEF fields and reads back ownership");
        const DRW_TableContentObject* mixedContentReadback = nullptr;
        for (const DRW_TableContentObject& value : readback.tableContents) {
            if (value.handle == 0x1723u)
                mixedContentReadback = &value;
        }
        std::size_t mixedBegin = outputFields.size();
        std::size_t mixedEnd = outputFields.size();
        for (std::size_t i = 0u; i + 1u < outputFields.size(); ++i) {
            if (outputFields[i] == std::make_pair(0, std::string("TABLECONTENT"))
                && outputFields[i + 1u]
                    == std::make_pair(5, std::string("1723"))) {
                mixedBegin = i + 1u;
                mixedEnd = mixedBegin;
                while (mixedEnd < outputFields.size()
                    && outputFields[mixedEnd].first != 0)
                    ++mixedEnd;
                break;
            }
        }
        std::size_t firstContentStart = outputFields.size();
        std::size_t secondContentStart = outputFields.size();
        if (mixedBegin < mixedEnd) {
            for (std::size_t i = mixedBegin; i + 1u < mixedEnd; ++i) {
                if (outputFields[i]
                        != std::make_pair(302, std::string("CONTENT"))
                    || outputFields[i + 1u]
                        != std::make_pair(1,
                            std::string("CELLCONTENT_BEGIN")))
                    continue;
                if (firstContentStart == outputFields.size())
                    firstContentStart = i;
                else {
                    secondContentStart = i;
                    break;
                }
            }
        }
        bool exactMixedContentOrder = firstContentStart < secondContentStart
            && secondContentStart + 8u < mixedEnd
            && integerFieldEquals(outputFields[firstContentStart + 2u], 90, 1)
            && integerFieldEquals(outputFields[secondContentStart + 2u], 90, 4)
            && handleFieldEquals(secondContentStart + 3u, 340,
                emittedAttributeBlock == nullptr ? 0u
                    : emittedAttributeBlock->parentHandle)
            && integerFieldEquals(outputFields[secondContentStart + 4u], 91, 1)
            && handleFieldEquals(secondContentStart + 5u, 330,
                emittedAttributeDefinition == nullptr ? 0u
                    : emittedAttributeDefinition->handle)
            && outputFields[secondContentStart + 6u]
                == std::make_pair(301, std::string("mixed cell attribute"))
            && integerFieldEquals(outputFields[secondContentStart + 7u], 92, 1);
        for (std::size_t i = firstContentStart + 3u;
             exactMixedContentOrder && i < secondContentStart; ++i) {
            if (outputFields[i]
                == std::make_pair(1, std::string("scalar before block")))
                break;
            if (i + 1u == secondContentStart)
                exactMixedContentOrder = false;
        }
        bool mixedContentTypedMatch = false;
        if (mixedContentReadback != nullptr
            && emittedAttributeBlock != nullptr
            && emittedAttributeDefinition != nullptr) {
            const DRW_TableCell& actualCell = mixedContentReadback->m_content
                .m_rows.front().m_cells.front();
            mixedContentTypedMatch = actualCell.m_contents.size() == 2u
                && actualCell.m_contents[0].m_type == 1
                && actualCell.m_contents[0].m_text
                    == "scalar before block"
                && actualCell.m_contents[1].m_type == 4
                && actualCell.m_contents[1].m_handle
                    == emittedAttributeBlock->parentHandle
                && actualCell.m_attributes.size() == 1u
                && actualCell.m_attributes.front().m_attdefHandle
                    == emittedAttributeDefinition->handle
                && actualCell.m_attributes.front().m_contentIndex == 1u
                && actualCell.m_attributes.front().m_index == 1
                && actualCell.m_attributes.front().m_text
                    == "mixed cell attribute";
        }
        t.expect(exactMixedContentOrder && mixedContentTypedMatch,
                 binary
                     ? "binary TABLECONTENT preserves scalar then block content order and per-content ATTDEF reference"
                     : "ASCII TABLECONTENT preserves scalar then block content order and per-content ATTDEF reference");
        const DRW_DataLink* result = nullptr;
        const DRW_DataLink* reactor = nullptr;
        for (const DRW_DataLink& value : readback.dataLinks) {
            if (value.handle == 0x1710u)
                result = &value;
            else if (value.handle == 0x1711u)
                reactor = &value;
        }
        t.expect(result != nullptr && reactor != nullptr
                     && result->parentHandle
                         == DRW::DwgNamedObjectsDictionaryHandle
                     && result->m_dataAdapter == "EXCEL"
                     && result->m_description == "adapter-owned DATALINK"
                     && result->m_connectionString
                         == "inert://adapter-control.xlsx"
                     && result->m_option == 3 && result->m_updateOption == 2
                     && result->m_updateStatus == "ready"
                     && result->m_customDataCount == 0
                     && result->m_customData.empty()
                     && result->reactorHandles.size() == 1u
                     && result->reactorHandles.front() == 0x1711u
                     && reactor->parentHandle
                         == DRW::DwgNamedObjectsDictionaryHandle
                     && reactor->reactorHandles.empty(),
                 "adapter DATALINK output remaps the reactor target and preserves root owners");
        if (readback.tableContents.size() == 7u) {
            const DRW_TableContentObject* linked = nullptr;
            const DRW_TableContentObject* plainText = nullptr;
            for (const DRW_TableContentObject& value : readback.tableContents) {
                if (value.handle == 0x1720u)
                    linked = &value;
                else if (value.handle == 0x1721u)
                    plainText = &value;
            }
            t.expect(linked != nullptr && plainText != nullptr,
                     "adapter remaps both TABLECONTENT identities");
            if (linked == nullptr || plainText == nullptr)
                continue;
            const DRW_TableContentObject& actual = *linked;
            const DRW_TableCell& actualCell =
                actual.m_content.m_rows.front().m_cells.front();
            t.expect(actual.handle == 0x1720u
                         && actual.parentHandle
                             == DRW::DwgNamedObjectsDictionaryHandle
                         && actual.m_content.m_name == "linked content"
                         && actual.m_content.m_description == "one linked cell"
                         && actual.m_content.m_columns.front().m_name == "External"
                         && actual.m_content.m_columns.front().m_width == 12.5
                         && actual.m_content.m_rows.front().m_height == 4.5
                         && actualCell.m_flags == 7
                         && actualCell.m_toolTip == "external cell"
                         && actualCell.m_hasLinkedData
                         && actualCell.m_dataLinkHandle == 0x1710u
                         && actualCell.m_linkedDataRowCount == 2
                         && actualCell.m_linkedDataColumnCount == 3
                         && actualCell.m_linkedDataUnknown == -5,
                     "linked TABLECONTENT fields and DATALINK target survive remapping and readback");
            const DRW_TableCell& actualTextCell = plainText->m_content
                .m_rows.front().m_cells.front();
            t.expect(plainText->parentHandle
                         == DRW::DwgNamedObjectsDictionaryHandle
                         && plainText->m_content.m_name == "plain text content"
                     && actualTextCell.m_contents.size() == 6u
                         && actualTextCell.m_contents.front().m_type == 1
                         && actualTextCell.m_contents.front().m_text
                             == "adapter-authored text"
                         && actualTextCell.m_contents.front().m_value.m_dataType == 4
                         && actualTextCell.m_contents.front().m_value.m_value.type()
                             == DRW_Variant::STRING
                         && actualTextCell.m_contents.front().m_value.m_value.c_str()
                             == std::string("adapter-authored text")
                         && actualTextCell.m_contents[1].m_type == 1
                         && actualTextCell.m_contents[1].m_value.m_dataType == 1
                         && actualTextCell.m_contents[1].m_value.m_value.type()
                             == DRW_Variant::INTEGER
                         && actualTextCell.m_contents[1].m_value.m_value.i_val()
                             == -42
                         && actualTextCell.m_contents[2].m_type == 1
                         && actualTextCell.m_contents[2].m_value.m_dataType == 2
                         && actualTextCell.m_contents[2].m_value.m_value.type()
                             == DRW_Variant::DOUBLE
                         && actualTextCell.m_contents[2].m_value.m_value.d_val()
                             == 3.125
                         && actualTextCell.m_contents[3].m_value.m_dataType == 16
                         && actualTextCell.m_contents[3].m_value.m_dataSize == 16u
                         && actualTextCell.m_contents[3].m_value.m_value.type()
                             == DRW_Variant::COORD
                         && actualTextCell.m_contents[3].m_value.m_value.coord()->x == 2.5
                         && actualTextCell.m_contents[3].m_value.m_value.coord()->y == -4.25
                         && actualTextCell.m_contents[3].m_value.m_value.coord()->z == 0.0
                         && actualTextCell.m_contents[4].m_value.m_dataType == 32
                         && actualTextCell.m_contents[4].m_value.m_dataSize == 24u
                         && actualTextCell.m_contents[4].m_value.m_value.type()
                             == DRW_Variant::COORD
                         && actualTextCell.m_contents[4].m_value.m_value.coord()->x == 0.125
                         && actualTextCell.m_contents[4].m_value.m_value.coord()->y == -2.75
                         && actualTextCell.m_contents[4].m_value.m_value.coord()->z == 5.5
                         && actualTextCell.m_contents[5].m_value.m_dataType == 8
                         && actualTextCell.m_contents[5].m_value.m_dataSize == 8u
                         && actualTextCell.m_contents[5].m_value.m_value.type()
                             == DRW_Variant::INVALID
                         && actualTextCell.m_contents[5].m_value.m_rawData
                             == std::vector<std::uint8_t>{0x08u, 0x07u, 0x06u, 0x05u,
                                                          0x04u, 0x03u, 0x02u, 0x01u},
                     "ordered TABLECONTENT scalar, point, and Date payloads preserve physical fields and readback");
            const auto* readbackFormats = plainText->m_dxfMetadata
                ? &plainText->m_dxfMetadata->m_rows.front().m_cells.front()
                    .m_contentFormats
                : nullptr;
            const DRW_TableStyleCellStyle* readbackCellStyle =
                plainText->m_dxfMetadata
                ? &plainText->m_dxfMetadata->m_rows.front().m_cells.front()
                    .m_scope.m_style
                : nullptr;
            t.expect(readbackCellStyle != nullptr
                         && readbackCellStyle->m_type == 1
                         && readbackCellStyle->m_hasData
                         && readbackCellStyle->m_marginOverrideFlags == 1
                         && readbackCellStyle->m_verticalMargin == 0.125
                         && readbackCellStyle->m_horizontalMargin == 0.25
                         && readbackCellStyle->m_bottomMargin == 0.375
                         && readbackCellStyle->m_rightMargin == 0.5
                         && readbackCellStyle->m_marginHorizontalSpacing
                             == 0.625
                         && readbackCellStyle->m_marginVerticalSpacing == 0.75
                         && readbackCellStyle->m_borders.size() == 1u
                         && readbackCellStyle->m_borders.front().m_edgeFlags == 1
                         && readbackCellStyle->m_borders.front()
                             .m_propertyOverrideFlags == 0x10
                         && readbackCellStyle->m_borders.front().m_visible == 1,
                     binary
                         ? "binary TABLECONTENT cell margins and top-border invisibility read back exactly"
                         : "ASCII TABLECONTENT cell margins and top-border invisibility read back exactly");
            t.expect(readbackFormats != nullptr
                         && readbackFormats->size() == 6u
                         && readbackFormats->front()
                         && readbackFormats->front()->m_propertyOverrideFlags == 0x10u
                         && readbackFormats->front()->m_propertyFlags == 0u
                         && readbackFormats->front()->m_cellAlignment == 2
                         && readbackFormats->front()->m_textStyleHandle == 0u,
                     "TABLECONTENT alignment override is typed-readback exact");
            t.expect(readbackFormats != nullptr
                         && readbackFormats->size() == 6u
                         && readbackFormats->at(2u)
                         && readbackFormats->at(2u)->m_propertyOverrideFlags
                             == 0x1BFu
                         && readbackFormats->at(2u)->m_propertyFlags == 0x100u
                         && readbackFormats->at(2u)->m_valueDataType == 2
                         && readbackFormats->at(2u)->m_valueUnitType == 1
                         && readbackFormats->at(2u)->m_valueFormatString == "%0.2f"
                         && readbackFormats->at(2u)->m_rotation == 0.125
                         && readbackFormats->at(2u)->m_blockScale == 2.0
                         && readbackFormats->at(2u)->m_cellAlignment == 5
                         && readbackFormats->at(2u)->m_contentColorCmc.m_rgb
                             == 0x123456
                         && readbackFormats->at(2u)->m_textStyleHandle == 0u
                         && readbackFormats->at(2u)->m_textHeight == 3.25,
                     "TABLECONTENT scalar, color, and alignment format fields are typed-readback exact");
        }
    }
}

bool readTableCellGroups(const std::filesystem::path& path, bool binary,
                         std::vector<std::pair<int, std::string>>& groups) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    if (binary)
        input.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
    int code = 0;
    bool inTable = false;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string record = reader->getString();
            if (inTable)
                return true;
            inTable = record == "ACAD_TABLE";
            continue;
        }
        if (!inTable)
            continue;
        std::string value = reader->getRawValue();
        switch (code) {
        case 65:
        case 66:
        case 68:
        case 69:
        case 177:
        case 275:
        case 276:
        case 278:
        case 279:
        case 285:
        case 286:
        case 288:
        case 289:
            value = std::to_string(reader->getInt32());
            break;
        case 140:
            value = std::to_string(reader->getDouble());
            break;
        default:
            break;
        }
        groups.emplace_back(code, std::move(value));
    }
    return inTable && input.eof();
}

void testLegacyTableCellBorderOverrides(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const auto output = std::filesystem::temp_directory_path()
        / ("libdxfrw-ac1018-table-top-border-" + std::to_string(nonce)
           + ".dxf");
    const auto binaryOutput = std::filesystem::temp_directory_path()
        / ("libdxfrw-ac1018-table-top-border-binary-"
           + std::to_string(nonce) + ".dxf");
    const auto makeTable = []() {
        auto table = std::make_unique<DRW_Table>();
        table->m_hasSemanticContent = true;
        table->m_semanticContentComplete = true;
        table->m_content.m_columns.resize(1u);
        table->m_content.m_rows.resize(1u);
        DRW_TableRow& row = table->m_content.m_rows.front();
        row.m_cells.resize(1u);
        DRW_TableCell& cell = row.m_cells.front();
        cell.m_type = 1;
        cell.m_edgeFlags = 0x01;
        cell.m_textHeight = 4.0;
        cell.m_overrideFlags = 0x4460u;
        cell.m_borders[0].m_lineWeight = 40;
        cell.m_borders[0].m_colorRgb = 63;
        cell.m_borders[0].m_hasDxfVisibility = true;
        cell.m_contents.emplace_back();
        cell.m_contents.back().m_type = 1;
        cell.m_contents.back().m_text = "top border source profile";
        return table;
    };
    const auto groupNumber = [](const auto& groups, int code, double value) {
        for (const auto& group : groups) {
            if (group.first != code)
                continue;
            try {
                if (std::stod(group.second) == value)
                    return true;
            } catch (...) {
                return false;
            }
        }
        return false;
    };
    const auto tableFrom = [](dx_data& data) -> DRW_Table* {
        if (!data.tables.empty())
            return &data.tables.front();
        for (DRW_Entity* entity : data.mBlock->ent)
            if (auto* table = dynamic_cast<DRW_Table*>(entity))
                return table;
        return nullptr;
    };
    const auto cellFrom = [](DRW_Table* table) -> DRW_TableCell* {
        if (table == nullptr || table->m_content.m_rows.size() != 1u
            || table->m_content.m_rows.front().m_cells.size() != 1u)
            return nullptr;
        return &table->m_content.m_rows.front().m_cells.front();
    };

    dx_data data;
    std::unique_ptr<DRW_Table> table = makeTable();
    DRW_Table* live = table.get();
    data.mBlock->ent.push_back(table.release());
    dx_iface exporter;
    {
        std::ofstream sentinel(output, std::ios::binary | std::ios::trunc);
        sentinel << "table destination sentinel\n";
    }
    DRW_TableCell* liveCell = cellFrom(live);
    if (liveCell == nullptr) {
        t.expect(false, "AC1018 TABLE profile model is available");
        return;
    }
    liveCell->m_borders[0].m_colorRgb = -1;
    const bool refused = !exporter.fileExport(output.string(), DRW::AC1018,
                                               false, &data, false);
    std::ifstream preservedInput(output, std::ios::binary);
    const std::string preserved(
        std::istreambuf_iterator<char>(preservedInput), {});
    t.expect(refused && preserved == "table destination sentinel\n"
                 && liveCell->m_overrideFlags == 0x4460u
                 && liveCell->m_borders[0].m_lineWeight == 40
                 && liveCell->m_borders[0].m_colorRgb == -1,
             "AC1018 0x4460 top-border profile rejects missing color atomically");

    liveCell->m_borders[0].m_colorRgb = 63;
    liveCell->m_borders[0].m_hasDxfVisibility = false;
    const bool missingVisibilityRefused = !exporter.fileExport(
        output.string(), DRW::AC1018, false, &data, false);
    std::ifstream missingVisibilityInput(output, std::ios::binary);
    const std::string missingVisibilityPreserved(
        std::istreambuf_iterator<char>(missingVisibilityInput), {});
    t.expect(missingVisibilityRefused
                 && missingVisibilityPreserved
                     == "table destination sentinel\n"
                 && liveCell->m_edgeFlags == 0x01
                 && liveCell->m_borders[0].m_colorRgb == 63
                 && !liveCell->m_borders[0].m_hasDxfVisibility,
             "AC1018 cell override refuses a missing selected visibility value atomically");

    liveCell->m_borders[0].m_hasDxfVisibility = true;
    const bool exported = exporter.fileExport(output.string(), DRW::AC1018,
                                               false, &data, false);
    std::vector<std::pair<int, std::string>> groups;
    const bool groupsRead = readTableCellGroups(output, false, groups);
    t.expect(exported && groupsRead
                 && groupNumber(groups, 177, 17504)
                 && groupNumber(groups, 140, 4)
                 && groupNumber(groups, 69, 63)
                 && groupNumber(groups, 279, 40)
                 && groupNumber(groups, 289, 1),
             "AC1018 top-border retry writes exact fields including explicit visibility");

    const bool binaryExported = exporter.fileExport(
        binaryOutput.string(), DRW::AC1018, true, &data, false);
    std::vector<std::pair<int, std::string>> binaryGroups;
    const bool binaryGroupsRead = readTableCellGroups(
        binaryOutput, true, binaryGroups);
    t.expect(binaryExported && binaryGroupsRead
                 && groupNumber(binaryGroups, 177, 17504)
                 && groupNumber(binaryGroups, 140, 4)
                 && groupNumber(binaryGroups, 69, 63)
                 && groupNumber(binaryGroups, 279, 40)
                 && groupNumber(binaryGroups, 289, 1),
             "AC1018 binary output preserves explicit fields and visibility");
    dx_data binaryReadback;
    FixtureInterface binaryReader;
    DRW_Table* binaryTable = nullptr;
    DRW_TableCell* binaryCell = nullptr;
    const bool binaryImported = binaryReader.fileImport(
        binaryOutput.string(), &binaryReadback, false);
    if (binaryImported) {
        binaryTable = tableFrom(binaryReadback);
        binaryCell = cellFrom(binaryTable);
    }
    t.expect(binaryImported && binaryTable != nullptr
                 && binaryCell != nullptr
                 && binaryCell->m_overrideFlags == 0x4460u
                 && binaryCell->m_borders[0].m_colorRgb == 63
                 && binaryCell->m_borders[0].m_lineWeight == 40
                 && binaryCell->m_edgeFlags == 0x01
                 && binaryCell->m_borders[0].m_hasDxfVisibility
                 && binaryCell->m_borders[0].m_visible,
             "AC1018 binary top-border fields and explicit visibility read back");

    dx_data initialReadback;
    FixtureInterface initialReader;
    DRW_Table* initialTable = nullptr;
    DRW_TableCell* initialCell = nullptr;
    const bool initialImported = initialReader.fileImport(
        output.string(), &initialReadback, false);
    if (initialImported) {
        initialTable = tableFrom(initialReadback);
        initialCell = cellFrom(initialTable);
    }
    t.expect(initialImported && initialTable != nullptr
                 && initialCell != nullptr
                 && initialCell->m_overrideFlags == 0x4460u
                 && initialCell->m_textHeight == 4.0
                 && initialCell->m_edgeFlags == 0x01
                 && initialCell->m_borders[0].m_lineWeight == 40
                 && initialCell->m_borders[0].m_colorRgb == 63
                 && initialCell->m_borders[0].m_hasDxfVisibility
                 && initialCell->m_borders[0].m_visible,
             "AC1018 explicit visible group 289 survives public typed readback");

    liveCell->m_borders[0].m_hasDxfVisibility = true;
    liveCell->m_borders[0].m_visible = false;
    const bool explicitExported = exporter.fileExport(
        output.string(), DRW::AC1018, false, &data, false);
    groups.clear();
    const bool explicitGroupsRead = readTableCellGroups(output, false, groups);
    t.expect(explicitExported && explicitGroupsRead
                 && groupNumber(groups, 289, 0),
             "AC1018 explicit invisible group 289 is emitted");
    dx_data explicitReadback;
    FixtureInterface explicitReader;
    DRW_Table* explicitTable = nullptr;
    DRW_TableCell* explicitCell = nullptr;
    const bool explicitImported = explicitReader.fileImport(
        output.string(), &explicitReadback, false);
    if (explicitImported) {
        explicitTable = tableFrom(explicitReadback);
        explicitCell = cellFrom(explicitTable);
    }
    t.expect(explicitImported && explicitTable != nullptr
                 && explicitCell != nullptr
                 && explicitCell->m_borders[0].m_hasDxfVisibility
                 && !explicitCell->m_borders[0].m_visible,
             "AC1018 explicit group 289 presence and value survive readback");

    const bool explicitBinaryExported = exporter.fileExport(
        binaryOutput.string(), DRW::AC1018, true, &data, false);
    binaryGroups.clear();
    const bool explicitBinaryGroupsRead = readTableCellGroups(
        binaryOutput, true, binaryGroups);
    t.expect(explicitBinaryExported && explicitBinaryGroupsRead
                 && groupNumber(binaryGroups, 289, 0),
             "AC1018 binary explicit invisible group 289 is emitted");
    dx_data explicitBinaryReadback;
    FixtureInterface explicitBinaryReader;
    DRW_Table* explicitBinaryTable = nullptr;
    DRW_TableCell* explicitBinaryCell = nullptr;
    const bool explicitBinaryImported = explicitBinaryReader.fileImport(
        binaryOutput.string(), &explicitBinaryReadback, false);
    if (explicitBinaryImported) {
        explicitBinaryTable = tableFrom(explicitBinaryReadback);
        explicitBinaryCell = cellFrom(explicitBinaryTable);
    }
    t.expect(explicitBinaryImported && explicitBinaryTable != nullptr
                 && explicitBinaryCell != nullptr
                 && explicitBinaryCell->m_borders[0].m_hasDxfVisibility
                 && !explicitBinaryCell->m_borders[0].m_visible,
             "AC1018 binary explicit group 289 presence and value survive readback");

    liveCell->m_borders[0].m_visible = true;
    const bool explicitVisibleExported = exporter.fileExport(
        output.string(), DRW::AC1018, false, &data, false);
    groups.clear();
    const bool explicitVisibleGroupsRead = readTableCellGroups(
        output, false, groups);
    t.expect(explicitVisibleExported && explicitVisibleGroupsRead
                 && groupNumber(groups, 289, 1),
             "AC1018 explicit visible group 289 is emitted");
    dx_data explicitVisibleReadback;
    FixtureInterface explicitVisibleReader;
    DRW_Table* explicitVisibleTable = nullptr;
    DRW_TableCell* explicitVisibleCell = nullptr;
    const bool explicitVisibleImported = explicitVisibleReader.fileImport(
        output.string(), &explicitVisibleReadback, false);
    if (explicitVisibleImported) {
        explicitVisibleTable = tableFrom(explicitVisibleReadback);
        explicitVisibleCell = cellFrom(explicitVisibleTable);
    }
    t.expect(explicitVisibleImported && explicitVisibleTable != nullptr
                 && explicitVisibleCell != nullptr
                 && explicitVisibleCell->m_borders[0].m_hasDxfVisibility
                 && explicitVisibleCell->m_borders[0].m_visible,
             "AC1018 explicit visible group 289 survives readback");

    dx_data allEdgesData;
    std::unique_ptr<DRW_Table> allEdgesTable = makeTable();
    DRW_TableCell* allEdgesCell = cellFrom(allEdgesTable.get());
    if (allEdgesCell == nullptr) {
        t.expect(false, "AC1018 all-edge TABLE cell is available");
        return;
    }
    allEdgesCell->m_edgeFlags = 0x0F;
    allEdgesCell->m_overrideFlags = 0x0000FFE0u;
    allEdgesCell->m_borders[0].m_colorRgb = 63;
    allEdgesCell->m_borders[0].m_lineWeight = 40;
    allEdgesCell->m_borders[0].m_visible = false;
    allEdgesCell->m_borders[0].m_hasDxfVisibility = true;
    allEdgesCell->m_borders[1].m_colorRgb = 22;
    allEdgesCell->m_borders[1].m_lineWeight = 20;
    allEdgesCell->m_borders[1].m_visible = true;
    allEdgesCell->m_borders[1].m_hasDxfVisibility = true;
    allEdgesCell->m_borders[2].m_colorRgb = 30;
    allEdgesCell->m_borders[2].m_lineWeight = 30;
    allEdgesCell->m_borders[3].m_colorRgb = 31;
    allEdgesCell->m_borders[3].m_lineWeight = 31;
    allEdgesData.mBlock->ent.push_back(allEdgesTable.release());
    dx_iface allEdgesExporter;
    const std::string invalidEdgeSentinel = "prior invalid table border destination\n";
    for (const bool binary : {false, true}) {
        const auto& target = binary ? binaryOutput : output;
        { std::ofstream file(target, std::ios::binary | std::ios::trunc); file << invalidEdgeSentinel; }
        const bool invalidWeightRefused = !allEdgesExporter.fileExport(
            target.string(), DRW::AC1018, binary, &allEdgesData, false);
        std::ifstream invalidWeightFile(target, std::ios::binary);
        const std::string invalidWeightBytes{std::istreambuf_iterator<char>(invalidWeightFile), {}};
        t.expect(invalidWeightRefused && invalidWeightBytes == invalidEdgeSentinel
                     && allEdgesCell->m_borders[3].m_lineWeight == 31,
                 "AC1018 invalid left-border lineweight refuses without mutation");
    }
    allEdgesCell->m_borders[3].m_lineWeight = 35;
    const bool allEdgesAsciiExported = allEdgesExporter.fileExport(
        output.string(), DRW::AC1018, false, &allEdgesData, false);
    groups.clear();
    const bool allEdgesAsciiRead = readTableCellGroups(
        output, false, groups);
    const bool allEdgesAsciiFields = allEdgesAsciiExported
        && allEdgesAsciiRead
        && groupNumber(groups, 177, 65504)
        && groupNumber(groups, 140, 4)
        && groupNumber(groups, 69, 63)
        && groupNumber(groups, 279, 40)
        && groupNumber(groups, 289, 0)
        && groupNumber(groups, 65, 22)
        && groupNumber(groups, 275, 20)
        && groupNumber(groups, 285, 1)
        && groupNumber(groups, 66, 30)
        && groupNumber(groups, 276, 30)
        && groupNumber(groups, 68, 31)
        && groupNumber(groups, 278, 35)
        && std::none_of(groups.begin(), groups.end(),
            [](const auto& group) {
                return group.first == 286 || group.first == 288;
            });
    t.expect(allEdgesAsciiFields,
             "AC1018 ASCII output preserves representable top/right/bottom/left override groups and explicit visibility");

    const bool allEdgesBinaryExported = allEdgesExporter.fileExport(
        binaryOutput.string(), DRW::AC1018, true, &allEdgesData, false);
    dx_data allEdgesBinaryReadback;
    FixtureInterface allEdgesBinaryReader;
    const bool allEdgesBinaryImported = allEdgesBinaryExported
        && allEdgesBinaryReader.fileImport(
            binaryOutput.string(), &allEdgesBinaryReadback, false);
    DRW_Table* allEdgesBinaryTable = allEdgesBinaryImported
        ? tableFrom(allEdgesBinaryReadback) : nullptr;
    DRW_TableCell* allEdgesBinaryCell = cellFrom(allEdgesBinaryTable);
    bool allEdgesBinaryFields = allEdgesBinaryImported
        && allEdgesBinaryCell != nullptr
        && allEdgesBinaryCell->m_overrideFlags == 0x0000FFE0u
        && allEdgesBinaryCell->m_edgeFlags == 0x0F
        && allEdgesBinaryCell->m_textHeight == 4.0;
    const std::array<int, 4> allEdgesColors = {{63, 22, 30, 31}};
    const std::array<int, 4> allEdgesLineweights = {{40, 20, 30, 35}};
    const std::array<bool, 4> allEdgesVisibility = {{false, true, true, true}};
    if (allEdgesBinaryFields) {
        for (std::size_t edge = 0u; edge < allEdgesColors.size(); ++edge) {
            const DRW_TableBorder& border =
                allEdgesBinaryCell->m_borders[edge];
            allEdgesBinaryFields = allEdgesBinaryFields
                && border.m_colorRgb == allEdgesColors[edge]
                && border.m_lineWeight == allEdgesLineweights[edge]
                && border.m_visible == allEdgesVisibility[edge]
                && border.m_hasDxfVisibility == (edge < 2u);
        }
    }
    t.expect(allEdgesBinaryFields,
             "AC1018 binary output/readback preserves all four cell edges and only the selected top/right visibility fields");

    std::error_code error;
    std::filesystem::remove(output, error);
    std::filesystem::remove(binaryOutput, error);
}
}
