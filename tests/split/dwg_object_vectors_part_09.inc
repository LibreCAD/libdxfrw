namespace {
bool makeR2010EmbeddedTableFrame(R2010EmbeddedTableFrame& frame,
                                std::uint32_t columnCount = 1u,
                                std::uint32_t rowCount = 1u,
                                std::uint32_t rowCellCount = 1u,
                                std::uint32_t columnCustomItemCount = 0u,
                                std::uint32_t mergedRangeCount = 0u,
                                std::uint32_t cellCustomItemCount = 0u,
                                std::uint32_t cellContentCount = 1u,
                                std::uint32_t rowCustomItemCount = 0u,
                                std::uint32_t cellAttributeCount = 0u,
                                std::int32_t linkedDataFlag = 0,
                                std::uint32_t dataLinkHandleRef = 0xA710u,
                                bool multiContentBlockAttribute = false,
                                std::uint32_t fieldReferenceCount = 0u,
                                std::uint32_t fieldReferenceHandleCount = 0u,
                                std::uint8_t fieldReferenceHandleRole =
                                    DRW::DwgHardOwnership,
                                const TablePlacement& placement =
                                    TablePlacement{},
                                std::int32_t referenceContentType = 0,
                                std::uint8_t contentHandleRole =
                                    DRW::DwgHardPointer,
                                bool rectangularGrid = false,
                                const std::vector<DRW_TableMergedRange>&
                                    mergedRanges = {},
                                std::int32_t breakDataFlag = 0,
                                std::int32_t breakOptionFlags = 0,
                                std::int32_t breakFlowDirection = 1,
                                std::int32_t rowRangeCount = 1,
                                std::int32_t manualPositionCount = 0,
                                std::int32_t cellStateFlags = 0,
                                std::int32_t cellContentType = 1,
                                std::int32_t valueUnitType = 1,
                                std::int32_t valueFormatFlags = 0,
                                std::int32_t valueDataType = 2,
                                std::uint8_t valueHandleRole =
                                    DRW::DwgSoftPointer,
                                TableContentStyleIds styleIds = {},
                                std::uint8_t unknownTablePrefix = 0u,
                                std::uint32_t unknownSoftPointerRef = 0u,
                                std::int32_t unknownContentFlag = 0,
                                bool unknownR2010Flag = true,
                                std::int32_t unknownR2013Flag = 0,
                                DRW::Version version = DRW::AC1024,
                                std::uint8_t unknownSoftPointerCode =
                                    DRW::DwgSoftPointer,
                                bool bodyCountedValueString = false,
                                bool includeR2010Postamble = true,
                                bool truncateR2010Postamble = false,
                                bool includeTailSentinel = true,
                                bool includeInvalidRowRangeSuffix = false,
                                bool includeInvalidManualPositionSuffix = false) {
    constexpr std::uint32_t blockRecordHandle = 0xA600u;
    constexpr std::uint32_t tableStyleHandle = 0xA700u;
    const bool generalValue = valueDataType == 512;
    if (referenceContentType != 0 && referenceContentType != 2
        && referenceContentType != 4)
        return false;
    if ((generalValue && valueDataType != 512)
        || (!generalValue && valueDataType != 0 && valueDataType != 1
            && valueDataType != 2
            && valueDataType != 4 && valueDataType != 8
            && valueDataType != 16 && valueDataType != 32
            && valueDataType != 64 && valueDataType != 128
            && valueDataType != 256)
        || (valueFormatFlags & ~0x03) != 0)
        return false;
    if (referenceContentType != 0
        && (cellContentCount != 1u || cellAttributeCount != 0u
            || linkedDataFlag != 0 || multiContentBlockAttribute
            || fieldReferenceCount != 0u
            || fieldReferenceHandleCount != 0u || generalValue
            || valueFormatFlags != 0 || valueDataType != 2))
        return false;
    if (rectangularGrid
        && (rowCount == 0u || columnCount == 0u
            || rowCellCount != columnCount
            || rowCount > 200000u / columnCount
            || columnCustomItemCount != 0u || cellCustomItemCount != 0u
            || cellContentCount != 1u || rowCustomItemCount != 0u
            || cellAttributeCount != 0u || linkedDataFlag != 0
            || multiContentBlockAttribute || fieldReferenceCount != 0u
            || fieldReferenceHandleCount != 0u || referenceContentType != 0
            || valueDataType == 64
            || mergedRanges.size() > 100000u))
        return false;
    if (!rectangularGrid && !mergedRanges.empty())
        return false;

    TableDwgCodecProbe source;
    source.handle = 0xA500u;

    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;
    if (!source.encodeCommonForVector(version, body, handles, 0))
        return false;

    // TABLE's INSERT-like prefix precedes its versioned R2010 content marker.
    if (!putTablePlacement(body, placement))
        return false;
    body.putBit(0); // no attributes

    // ODA §20.4.96.2 R2010 prefix: preserve unknown fields at their documented
    // widths; the first handle is the unknown null soft pointer.
    body.putRawChar8(unknownTablePrefix);
    dwgHandle blockRecord = handle(blockRecordHandle);
    blockRecord.code = DRW::DwgHardPointer;
    handles.putHandle(blockRecord); // owning BLOCK_RECORD hard pointer
    dwgHandle unknownSoftPointer;
    unknownSoftPointer.code = unknownSoftPointerCode;
    unknownSoftPointer.ref = unknownSoftPointerRef;
    unknownSoftPointer.ref64 = unknownSoftPointerRef;
    handles.putHandle(unknownSoftPointer);
    body.putBitLong(unknownContentFlag);
    if (version >= DRW::AC1027)
        body.putBitLong(unknownR2013Flag);
    else
        body.putBit(unknownR2010Flag);

    // ODA §§20.4.96.2 and 20.4.97: the R24 content is inline in the TABLE
    // entity stream (without a second common OBJECT header).
    putR2010TableText(strings, "TableName2010");
    putR2010TableText(strings, "Description2010");
    const std::string valueString = valueDataType == 0 ? "Unknown value"
        : valueDataType == 1 ? "314159"
        : valueDataType == 4 ? "CAD Text"
        : valueDataType == 8 ? "2026-10-22"
        : valueDataType == 16 ? "2D point"
        : valueDataType == 32 ? "3D point"
        : valueDataType == 64 ? "Handle A721" : "42.50";
    const std::string typedString =
        valueDataType == 4 ? "CAD Text" : std::string();
    if (rectangularGrid) {
        for (std::uint32_t column = 0; column < columnCount; ++column)
            putR2010TableText(strings, "Column" + std::to_string(column));
        for (std::uint32_t row = 0; row < rowCount; ++row) {
            for (std::uint32_t column = 0; column < columnCount; ++column) {
                putR2010TableText(strings, "Tooltip" + std::to_string(row)
                                  + "_" + std::to_string(column));
                if (valueDataType == 4 && !bodyCountedValueString
                    && testTableCadValueHasPayload(
                        version, valueFormatFlags, valueDataType))
                    putR2010TableText(strings, typedString);
                putR2010TableText(strings, "0.00");
                putR2010TableText(strings, valueString);
            }
        }
    } else {
        putR2010TableText(strings, "Column2010");
        putR2010TableText(strings, "Tooltip2010");
        if (valueDataType == 4 && !bodyCountedValueString
            && testTableCadValueHasPayload(
                version, valueFormatFlags, valueDataType))
            putR2010TableText(strings, typedString);
        putR2010TableText(strings, "0.00");
        putR2010TableText(strings, valueString);
    }
    if (cellAttributeCount == 1u || multiContentBlockAttribute)
        putR2010TableText(strings, "Attribute2010");

    frame.tableContentStartBit = body.bitCount();
    frame.columnCountStartBit = body.bitCount();
    body.putBitLong(static_cast<std::int32_t>(columnCount)); // columns
    frame.columnCountEndBit = body.bitCount();
    const std::uint32_t encodedColumnRecords = rectangularGrid
        ? columnCount : 1u;
    for (std::uint32_t column = 0; column < encodedColumnRecords; ++column) {
        body.putBitLong(0); // column custom data
        if (column == 0u)
            frame.columnCustomItemCountStartBit = body.bitCount();
        body.putBitLong(static_cast<std::int32_t>(
            rectangularGrid ? 0u : columnCustomItemCount));
        if (column == 0u)
            frame.columnCustomItemCountEndBit = body.bitCount();
        // column custom-data items
        body.putBitLong(3); // Column override kind; no data follows
        body.putBitShort(0);
        body.putBitLong(styleIds.column); // base column cell-style ID
        body.putBitDouble(12.5);
    }

    frame.rowCountStartBit = body.bitCount();
    body.putBitLong(static_cast<std::int32_t>(rowCount)); // rows
    frame.rowCountEndBit = body.bitCount();
    if (rectangularGrid) {
        for (std::uint32_t row = 0; row < rowCount; ++row) {
            if (row == 0u)
                frame.rowCellCountStartBit = body.bitCount();
            body.putBitLong(static_cast<std::int32_t>(rowCellCount));
            if (row == 0u)
                frame.rowCellCountEndBit = body.bitCount();
            for (std::uint32_t column = 0; column < columnCount; ++column) {
                body.putBitLong(cellStateFlags); // cell state flags
                body.putBitLong(0); // cell custom data
                if (row == 0u && column == 0u)
                    frame.cellCustomItemCountStartBit = body.bitCount();
                body.putBitLong(0); // no cell custom items
                if (row == 0u && column == 0u)
                    frame.cellCustomItemCountEndBit = body.bitCount();
                body.putBitLong(0); // no linked data
                if (row == 0u && column == 0u)
                    frame.cellContentCountStartBit = body.bitCount();
                body.putBitLong(1); // one cell content
                body.putBitLong(cellContentType);
                if (cellContentType == 1) {
                    body.putBitLong(valueFormatFlags);
                    body.putBitLong(valueDataType);
                    if (testTableCadValueHasPayload(
                            version, valueFormatFlags, valueDataType)
                        && generalValue) {
                        body.putBitLong(4); // general value byte count
                        body.putRawChar8(0xA1);
                        body.putRawChar8(0xB2);
                        body.putRawChar8(0xC3);
                        body.putRawChar8(0xD4);
                    } else if (testTableCadValueHasPayload(
                                   version, valueFormatFlags, valueDataType)
                               && valueDataType == 4
                               && bodyCountedValueString) {
                        putR2010BodyCountedTableText(body, typedString);
                    } else if (testTableCadValueHasPayload(
                                   version, valueFormatFlags, valueDataType)
                               && valueDataType == 2) {
                        body.putBitDouble(42.5);
                    } else if (testTableCadValueHasPayload(
                                   version, valueFormatFlags, valueDataType)
                               && (valueDataType == 0
                                   || valueDataType == 1)) {
                        body.putBitLong(
                            valueDataType == 0 ? 2718 : 314159);
                    } else if (testTableCadValueHasPayload(
                                   version, valueFormatFlags, valueDataType)
                               && valueDataType == 8) {
                        body.putBitLong(8);
                        for (std::uint8_t byte = 0; byte < 8u; ++byte)
                            body.putRawChar8(
                                static_cast<std::uint8_t>(0x10u + byte));
                    } else if (testTableCadValueHasPayload(
                                   version, valueFormatFlags, valueDataType)
                               && (valueDataType == 16
                                   || valueDataType == 32)) {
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
                if (row == 0u && column == 0u)
                    frame.cellAttributeCountStartBit = body.bitCount();
                body.putBitLong(0); // no attributes
                if (row == 0u && column == 0u)
                    frame.cellAttributeCountEndBit = body.bitCount();
                body.putBitShort(0); // no content-format override
                body.putBitLong(1); // Cell override kind; no data follows
                body.putBitShort(0);
                body.putBitLong(styleIds.cell); // base cell-style ID
                body.putBitLong(0); // no geometry cache
            }
            body.putBitLong(0); // row custom data
            if (row == 0u)
                frame.rowCustomItemCountStartBit = body.bitCount();
            body.putBitLong(0); // no row custom items
            if (row == 0u)
                frame.rowCustomItemCountEndBit = body.bitCount();
            body.putBitLong(2); // Row override kind; no data follows
            body.putBitShort(0);
            body.putBitLong(styleIds.row); // base row cell-style ID
            body.putBitDouble(4.0);
        }
    } else {
        frame.rowCellCountStartBit = body.bitCount();
        body.putBitLong(static_cast<std::int32_t>(rowCellCount)); // cells in row
        frame.rowCellCountEndBit = body.bitCount();
        body.putBitLong(cellStateFlags); // cell state flags
        body.putBitLong(0); // cell custom data
        frame.cellCustomItemCountStartBit = body.bitCount();
        body.putBitLong(static_cast<std::int32_t>(cellCustomItemCount));
        frame.cellCustomItemCountEndBit = body.bitCount();
        // cell custom-data items
        body.putBitLong(linkedDataFlag); // linked-data flag
        if (linkedDataFlag == 1) {
            frame.dataLinkHandleStartBit = handles.bitCount();
            dwgHandle dataLink;
            dataLink.code = DRW::DwgHardPointer;
            dataLink.size = 2;
            dataLink.ref = dataLinkHandleRef;
            dataLink.ref64 = dataLinkHandleRef;
            handles.putHandle(dataLink);
            body.putBitLong(2); // linked row count
            body.putBitLong(3); // linked column count
            body.putBitLong(0x55); // unknown linked-data value
        }
        if (cellContentType == 1 && valueDataType == 64
            && testTableCadValueHasPayload(
                version, valueFormatFlags, valueDataType)) {
            dwgHandle valueObjectId;
            valueObjectId.code = valueHandleRole;
            valueObjectId.size = 2;
            valueObjectId.ref = 0xA721u;
            valueObjectId.ref64 = valueObjectId.ref;
            handles.putHandle(valueObjectId);
        }
        frame.cellContentCountStartBit = body.bitCount();
        body.putBitLong(static_cast<std::int32_t>(cellContentCount));
        frame.cellContentCountEndBit = body.bitCount();
        // cell contents
        if (referenceContentType == 0) {
            body.putBitLong(cellContentType);
            if (cellContentType == 1) {
                body.putBitLong(valueFormatFlags);
                body.putBitLong(valueDataType);
                if (testTableCadValueHasPayload(
                        version, valueFormatFlags, valueDataType)
                    && generalValue) {
                    body.putBitLong(4); // general value byte count
                    body.putRawChar8(0xA1);
                    body.putRawChar8(0xB2);
                    body.putRawChar8(0xC3);
                    body.putRawChar8(0xD4);
                } else if (testTableCadValueHasPayload(
                               version, valueFormatFlags, valueDataType)
                           && valueDataType == 4
                           && bodyCountedValueString) {
                    putR2010BodyCountedTableText(body, typedString);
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
                        body.putRawChar8(
                            static_cast<std::uint8_t>(0x10u + byte));
                } else if (testTableCadValueHasPayload(
                               version, valueFormatFlags, valueDataType)
                           && (valueDataType == 16
                               || valueDataType == 32)) {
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
        frame.cellAttributeCountStartBit = body.bitCount();
        body.putBitLong(referenceContentType != 0 ? 0
                           : multiContentBlockAttribute
                               ? 0 : static_cast<std::int32_t>(cellAttributeCount));
        frame.cellAttributeCountEndBit = body.bitCount();
        if (referenceContentType == 0 && !multiContentBlockAttribute
            && cellAttributeCount == 1u) {
            dwgHandle attributeDefinition;
            attributeDefinition.code = DRW::DwgSoftPointer;
            attributeDefinition.size = 2;
            attributeDefinition.ref = 0xA711u;
            attributeDefinition.ref64 = 0xA711u;
            handles.putHandle(attributeDefinition);
            body.putBitLong(1); // attribute index
        }
        body.putBitShort(0); // no content-format override
        if (referenceContentType != 0) {
            dwgHandle contentReference;
            contentReference.code = contentHandleRole;
            contentReference.size = 2;
            contentReference.ref = 0xA720u;
            contentReference.ref64 = contentReference.ref;
            handles.putHandle(contentReference);
        } else if (multiContentBlockAttribute) {
            body.putBitLong(4); // block content follows the scalar value content
            dwgHandle blockRecord;
            blockRecord.code = DRW::DwgHardPointer;
            blockRecord.size = 2;
            blockRecord.ref = 0xA712u;
            blockRecord.ref64 = 0xA712u;
            handles.putHandle(blockRecord);
            body.putBitLong(1); // one block attribute
            dwgHandle attributeDefinition;
            attributeDefinition.code = DRW::DwgSoftPointer;
            attributeDefinition.size = 2;
            attributeDefinition.ref = 0xA711u;
            attributeDefinition.ref64 = 0xA711u;
            handles.putHandle(attributeDefinition);
            body.putBitLong(0); // ATTDEF ordinal within the block
            body.putBitShort(0); // no block-content format override
        }
        body.putBitLong(1); // Cell override kind; no data follows
        body.putBitShort(0);
        body.putBitLong(styleIds.cell); // base cell-style ID
        body.putBitLong(0); // no geometry cache

        body.putBitLong(0); // row custom data
        frame.rowCustomItemCountStartBit = body.bitCount();
        body.putBitLong(static_cast<std::int32_t>(rowCustomItemCount));
        frame.rowCustomItemCountEndBit = body.bitCount();
        // row custom-data items
        body.putBitLong(2); // Row override kind; no data follows
        body.putBitShort(0);
        body.putBitLong(styleIds.row); // base row cell-style ID
        body.putBitDouble(4.0);
    }
    frame.fieldReferenceCountStartBit = body.bitCount();
    body.putBitLong(static_cast<std::int32_t>(fieldReferenceCount));
    frame.fieldReferenceCountEndBit = body.bitCount();
    body.putBitLong(4); // FormattedTableData override kind; no data follows
    body.putBitShort(0);
    frame.mergedRangeCountStartBit = body.bitCount();
    const std::uint32_t encodedMergedRangeCount = rectangularGrid
        ? static_cast<std::uint32_t>(mergedRanges.size())
        : mergedRangeCount;
    body.putBitLong(static_cast<std::int32_t>(encodedMergedRangeCount));
    frame.mergedRangeCountEndBit = body.bitCount();
    for (const DRW_TableMergedRange& range : mergedRanges) {
        body.putBitLong(range.m_topRow);
        body.putBitLong(range.m_leftColumn);
        body.putBitLong(range.m_bottomRow);
        body.putBitLong(range.m_rightColumn);
    }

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
    tableStyle.ref = tableStyleHandle;
    tableStyle.ref64 = tableStyleHandle;
    handles.putHandle(tableStyle); // TABLECONTENT style hard pointer
    if (includeR2010Postamble) {
        body.putBitShort(38); // R2010 table flags/default
        body.put3BitDouble(DRW_Coord{1.0, 0.0, 0.0});
        body.putBitLong(breakDataFlag); // has break data flag
        if (breakDataFlag != 0) {
            body.putBitLong(breakOptionFlags);
            body.putBitLong(breakFlowDirection);
            body.putBitDouble(2.0); // break spacing
            body.putBitLong(0); // unknown flags
            body.putBitLong(0); // unknown flags
            frame.manualPositionCountStartBit = body.bitCount();
            body.putBitLong(manualPositionCount);
            frame.manualPositionCountEndBit = body.bitCount();
            if (manualPositionCount == 1
                || includeInvalidManualPositionSuffix) {
                body.put3BitDouble(DRW_Coord{0.5, 1.0, 2.0});
                body.putBitDouble(3.5);
                body.putBitLong(0); // opaque manual-position flags
            }
        }
        frame.rowRangeCountStartBit = body.bitCount();
        body.putBitLong(rowRangeCount);
        frame.rowRangeCountEndBit = body.bitCount();
        if (!truncateR2010Postamble
            && (rowRangeCount == 1 || includeInvalidRowRangeSuffix)) {
            body.put3BitDouble(DRW_Coord{0.0, 0.0, 0.0});
            body.putBitLong(0); // row-range start
            body.putBitLong(0); // row-range end
        }
    }
    frame.tableDataEndBit = body.bitCount();
    if (includeTailSentinel)
        body.putBitLong(kTablePlacementTailSentinel);
    frame.rowRangeBodyEndBit = body.bitCount();

    if (!body.isGood() || !strings.isGood() || !handles.isGood())
        return false;
    body.alignToByte();
    strings.alignToByte();
    dwgBufferW full;
    appendBits(full, body);
    frame.stringStreamStartByte = full.size();
    full.putBytes(strings.data().data(), strings.size());
    frame.stringStreamEndByte = full.size();
    for (int bit = 0; bit < 7; ++bit)
        full.putBit(0);
    full.putRawShort16(static_cast<std::uint16_t>(strings.size() * 8u + 7u));
    full.putBit(1); // R2007+ string stream present
    handles.alignToByte();
    frame.handleBits = static_cast<std::uint32_t>(handles.size() * 8u);
    frame.handleStreamStartByte = full.size();
    full.putBytes(handles.data().data(), handles.size());
    if (!full.isGood())
        return false;
    frame.bytes = full.data();
    return true;
}

bool makeR2010EmbeddedTableFrameWithStyleIds(
    R2010EmbeddedTableFrame& frame, TableContentStyleIds styleIds,
    std::uint8_t unknownTablePrefix = 0u,
    std::uint32_t unknownSoftPointerRef = 0u,
    std::int32_t unknownContentFlag = 0,
    bool unknownR2010Flag = true,
    std::int32_t unknownR2013Flag = 0,
    DRW::Version version = DRW::AC1024,
    std::uint8_t unknownSoftPointerCode = DRW::DwgSoftPointer) {
    return makeR2010EmbeddedTableFrame(
        frame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0, 0xA710u,
        false, 0u, 0u, DRW::DwgHardOwnership, TablePlacement{}, 0,
        DRW::DwgHardPointer, false, {}, 0, 0, 1, 1, 0, 0, 1, 1, 0, 2,
        DRW::DwgSoftPointer, styleIds, unknownTablePrefix,
        unknownSoftPointerRef, unknownContentFlag, unknownR2010Flag,
        unknownR2013Flag, version, unknownSoftPointerCode);
}

bool makeR2010EmbeddedTableMergeFrame(
    R2010EmbeddedTableFrame& frame, std::uint32_t rows,
    std::uint32_t columns,
    const std::vector<DRW_TableMergedRange>& mergedRanges) {
    return makeR2010EmbeddedTableFrame(
        frame, columns, rows, columns, 0u, 0u, 0u, 1u, 0u, 0u, 0,
        0xA710u, false, 0u, 0u, DRW::DwgHardOwnership,
        TablePlacement{}, 0, DRW::DwgHardPointer, true, mergedRanges);
}

bool makeR2010EmbeddedTablePlacementFrame(
    R2010EmbeddedTableFrame& frame, const TablePlacement& placement) {
    return makeR2010EmbeddedTableFrame(
        frame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0, 0xA710u,
        false, 0u, 0u, DRW::DwgHardOwnership, placement);
}

bool makeR2010EmbeddedTableBreakFlagFrame(
    R2010EmbeddedTableFrame& frame, std::int32_t breakDataFlag,
    std::int32_t breakOptionFlags = 0,
    std::int32_t breakFlowDirection = 1,
    std::int32_t rowRangeCount = 1,
    std::int32_t manualPositionCount = 0,
    bool includeInvalidManualPositionSuffix = false) {
    return makeR2010EmbeddedTableFrame(
        frame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0, 0xA710u,
        false, 0u, 0u, DRW::DwgHardOwnership, TablePlacement{}, 0,
        DRW::DwgHardPointer, false, {}, breakDataFlag, breakOptionFlags,
        breakFlowDirection, rowRangeCount, manualPositionCount, 0, 1, 1, 0,
        2, DRW::DwgSoftPointer, {}, 0u, 0u, 0, true, 0, DRW::AC1024,
        DRW::DwgSoftPointer, false, true, false, true, false,
        includeInvalidManualPositionSuffix);
}

bool makeR2010EmbeddedTableRowRangeFrame(
    R2010EmbeddedTableFrame& frame, std::int32_t rowRangeCount,
    bool includeInvalidRowRangeSuffix = false) {
    return makeR2010EmbeddedTableFrame(
        frame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0, 0xA710u,
        false, 0u, 0u, DRW::DwgHardOwnership, TablePlacement{}, 0,
        DRW::DwgHardPointer, false, {}, 0, 0, 1, rowRangeCount, 0, 0, 1,
        1, 0, 2, DRW::DwgSoftPointer, {}, 0u, 0u, 0, true, 0,
        DRW::AC1024, DRW::DwgSoftPointer, false, true, false, true,
        includeInvalidRowRangeSuffix, false);
}

bool makeR2010EmbeddedTableManualPositionFrame(
    R2010EmbeddedTableFrame& frame, std::int32_t manualPositionCount,
    bool includeInvalidManualPositionSuffix = false) {
    return makeR2010EmbeddedTableBreakFlagFrame(
        frame, 1, 0x08, 1, 1, manualPositionCount,
        includeInvalidManualPositionSuffix);
}

bool sameR2010TableExceptCount(
    const R2010EmbeddedTableFrame& valid,
    std::uint64_t validCountStartBit, std::uint64_t validCountEndBit,
    const R2010EmbeddedTableFrame& mutated,
    std::uint64_t mutatedCountStartBit, std::uint64_t mutatedCountEndBit) {
    dwgBufferW validBits;
    validBits.putBytes(valid.bytes.data(), valid.bytes.size());
    dwgBufferW mutatedBits;
    mutatedBits.putBytes(mutated.bytes.data(), mutated.bytes.size());
    const bool samePrefix = validCountStartBit == mutatedCountStartBit
        && equalBitRange(validBits, 0u, mutatedBits, 0u,
                         validCountStartBit);
    const bool sameBodyTail = valid.rowRangeBodyEndBit >= validCountEndBit
        && mutated.rowRangeBodyEndBit >= mutatedCountEndBit
        && valid.rowRangeBodyEndBit - validCountEndBit
            == mutated.rowRangeBodyEndBit - mutatedCountEndBit
        && equalBitRange(validBits, validCountEndBit,
                         mutatedBits, mutatedCountEndBit,
                         valid.rowRangeBodyEndBit - validCountEndBit);
    const bool sameStrings = valid.stringStreamEndByte
                - valid.stringStreamStartByte
            == mutated.stringStreamEndByte - mutated.stringStreamStartByte
        && equalBitRange(validBits, valid.stringStreamStartByte * 8u,
                         mutatedBits, mutated.stringStreamStartByte * 8u,
                         (valid.stringStreamEndByte
                          - valid.stringStreamStartByte) * 8u);
    const bool sameHandles = valid.handleBits == mutated.handleBits
        && equalBitRange(validBits, valid.handleStreamStartByte * 8u,
                         mutatedBits, mutated.handleStreamStartByte * 8u,
                         valid.handleBits);
    return samePrefix && sameBodyTail && sameStrings && sameHandles;
}

void testInsertScaleWireVectors(TestContext& t) {
    struct ScaleCase {
        std::uint8_t mode;
        double x, y, z;
    };
    const ScaleCase cases[] = {
        {3, 1.0, 1.0, 1.0}, {2, 2.5, 2.5, 2.5},
        {1, 1.0, 2.25, 0.75}, {0, 2.25, 3.5, 4.75},
        {1, 1.0, -0.0, 0.0}, {0, -0.0, 0.0, 2.0}
    };
    for (const auto& scale : cases) {
        // Construct the expected wire fields independently of the shared codec.
        dwgBufferW expected;
        expected.put2Bits(scale.mode);
        if (scale.mode == 0 || scale.mode == 2)
            expected.putRawDouble(scale.x);
        if (scale.mode == 0 || scale.mode == 1) {
            expected.putDefaultDouble(scale.x, scale.y);
            expected.putDefaultDouble(scale.x, scale.z);
        }
        dwgBufferW actual;
        drw_detail::writeInsertScale(actual, scale.x, scale.y, scale.z);
        const auto endBit = expected.bitCount();
        const std::string label = "INSERT scale mode " + std::to_string(scale.mode);
        t.expect(actual.isGood() && expected.isGood()
                     && actual.bitCount() == endBit && actual.data() == expected.data(),
                 label + " encodes the independent wire vector");
        expected.putBitLong(kTablePlacementTailSentinel);
        dwgBuffer input(expected.data().data(), expected.data().size());
        double x = 0.0, y = 0.0, z = 0.0;
        const bool parsed = drw_detail::readInsertScale(
            input, endBit, DRW::AC1024, x, y, z);
        t.expect(parsed && input.isGood() && cursorBit(input) == endBit
                     && drw_detail::sameStoredDouble(x, scale.x)
                     && drw_detail::sameStoredDouble(y, scale.y)
                     && drw_detail::sameStoredDouble(z, scale.z)
                     && input.getBitLong() == kTablePlacementTailSentinel,
                 label + " decodes values and preserves the following field");
        dwgBuffer truncated(expected.data().data(), expected.data().size());
        t.expect(!drw_detail::readInsertScale(
                     truncated, endBit - 1u, DRW::AC1024, x, y, z)
                     && cursorBit(truncated) <= endBit - 1u,
                 label + " respects the enclosing bit boundary");
    }

    dwgBufferW legacy;
    legacy.putBitDouble(1.0);
    legacy.putBitDouble(-2.5);
    legacy.putBitDouble(0.0);
    const auto legacyEnd = legacy.bitCount();
    legacy.putBitLong(kTablePlacementTailSentinel);
    for (const auto version : {DRW::AC1012, DRW::AC1014}) {
        dwgBuffer input(legacy.data().data(), legacy.data().size());
        double x = 0.0, y = 0.0, z = 1.0;
        const bool parsed = drw_detail::readInsertScale(
            input, legacyEnd, version, x, y, z);
        t.expect(parsed && input.isGood() && cursorBit(input) == legacyEnd
                     && x == 1.0 && y == -2.5 && z == 0.0
                     && input.getBitLong() == kTablePlacementTailSentinel,
                 "R13/R14 INSERT scale uses three bit doubles");
        dwgBuffer truncated(legacy.data().data(), legacy.data().size());
        t.expect(!drw_detail::readInsertScale(
                     truncated, legacyEnd - 1u, version, x, y, z)
                     && cursorBit(truncated) <= legacyEnd - 1u,
                 "R13/R14 INSERT scale respects the enclosing bit boundary");
    }
}

void testTablePlacementVectors(TestContext& t) {
    const auto close = [](double actual, double expected) {
        return std::isfinite(actual) && std::fabs(actual - expected) < 1e-12;
    };
    for (std::uint8_t mode = 0; mode < 4u; ++mode) {
        TablePlacement placement;
        placement.scaleMode = mode;
        placement.insertion = DRW_Coord{8.25, -3.5, 6.125};
        placement.rotation = 1.125;
        placement.extrusion = DRW_Coord{0.0, 1.0, 0.0};
        switch (mode) {
        case 0:
            placement.scale = DRW_Coord{2.25, 3.5, 4.75};
            break;
        case 1:
            placement.scale = DRW_Coord{1.0, 2.25, 0.75};
            break;
        case 2:
            placement.scale = DRW_Coord{1.5, 1.5, 1.5};
            break;
        case 3:
            placement.scale = DRW_Coord{1.0, 1.0, 1.0};
            break;
        default:
            break;
        }

        const auto verify = [&](const std::string& label,
                                TableDwgCodecProbe& table, dwgBuffer& input,
                                bool parsed, std::uint64_t expectedCursor) {
            const bool cursorAtTableTail = parsed && input.isGood()
                && cursorBit(input) == expectedCursor;
            const std::int32_t tailSentinel = input.getBitLong();
            const bool tailSentinelAligned = cursorAtTableTail
                && input.isGood()
                && tailSentinel == kTablePlacementTailSentinel;
            const bool complete = parsed && input.isGood()
                && table.m_hasSemanticContent
                && table.m_semanticContentComplete;
            const bool placementMatches =
                close(table.basePoint.x, placement.insertion.x)
                && close(table.basePoint.y, placement.insertion.y)
                && close(table.basePoint.z, placement.insertion.z)
                && close(table.xscale, placement.scale.x)
                && close(table.yscale, placement.scale.y)
                && close(table.zscale, placement.scale.z)
                && close(table.angle, placement.rotation)
                && close(table.extPoint.x, placement.extrusion.x)
                && close(table.extPoint.y, placement.extrusion.y)
                && close(table.extPoint.z, placement.extrusion.z);
            t.expect(complete && placementMatches,
                     label + " decodes INSERT placement and scale mode "
                         + std::to_string(mode));
            t.expect(complete && table.handle == 0xA500u
                         && table.blockRecH.ref == 0xA600u
                         && table.m_tableStyleHandle == 0xA700u
                         && table.m_content.m_tableStyleHandle == 0xA700u
                         && table.attribHandles.empty()
                         && cursorAtTableTail && tailSentinelAligned,
                     label + " preserves table/block/style identities, exact content boundary, and following sentinel");
        };

        {
            R2007TableFrame frame;
            const bool built = makeR2007TableFrame(1u, frame, placement);
            t.expect(built, "AC1021 TABLE placement vector builds for scale mode "
                                 + std::to_string(mode));
            if (built) {
                DRW_TextCodec codec;
                codec.setVersion(DRW::AC1021, false);
                dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
                TableDwgCodecProbe table;
                const bool parsed = table.parseDwg(DRW::AC1021, &input);
                verify("AC1021 TABLE", table, input, parsed,
                       frame.tableDataEndBit);
            }
        }

        {
            R2010EmbeddedTableFrame frame;
            const bool built =
                makeR2010EmbeddedTablePlacementFrame(frame, placement);
            t.expect(built, "AC1024 TABLE placement vector builds for scale mode "
                                 + std::to_string(mode));
            if (built) {
                DRW_TextCodec codec;
                codec.setVersion(DRW::AC1024, false);
                dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
                TableDwgCodecProbe table;
                const bool parsed = table.parseDwg(
                    DRW::AC1024, &input, frame.handleBits);
                verify("AC1024 TABLE", table, input, parsed,
                       frame.tableDataEndBit);
            }
        }
    }
}

bool verifyR2007TableContentPrimaryValueVector(TestContext& t) {
    R2007TableContentObjectFrame frame;
    const bool built = makeR2007TableContentObjectFrame(frame);
    t.expect(built,
             "AC1021 standalone TABLECONTENT vector builds from ODA field order");
    if (!built)
        return false;

    TableContentObjectCodecProbe tableContent;
    dwgBuffer input(frame.bytes.data(), frame.bytes.size());
    const bool parsed = tableContent.parseDwg(
        DRW::AC1021, &input, frame.handleBits);
    const DRW_TableCell* cell = tableContent.m_content.m_rows.size() == 1u
        && tableContent.m_content.m_rows.front().m_cells.size() == 1u
        ? &tableContent.m_content.m_rows.front().m_cells.front() : nullptr;
    const DRW_TableCellContent* content =
        cell != nullptr && cell->m_contents.size() == 1u
            ? &cell->m_contents.front() : nullptr;
    const bool complete = parsed && input.isGood()
        && tableContent.m_parseComplete
        && tableContent.m_semanticContentComplete;
    t.expect(complete,
             "AC1021 standalone TABLECONTENT parses the generated documented profile");
    t.expect(complete && tableContent.m_content.m_name == "TableName"
                 && tableContent.m_content.m_description == "Description",
             "TABLECONTENT preserves its name and description text fields");
    t.expect(complete && tableContent.m_content.m_columns.size() == 1u
                 && tableContent.m_content.m_columns.front().m_name == "ColumnA"
                 && tableContent.m_content.m_columns.front().m_width == 12.5,
             "TABLECONTENT preserves its column name and width");
    t.expect(complete && cell != nullptr && cell->m_toolTip == "TooltipA"
                 && content != nullptr && content->m_type == 1
                 && content->m_value.m_dataType == 2
                 && content->m_value.m_value.d_val() == 42.5
                 && content->m_value.m_formatString == "0.0"
                 && content->m_value.m_valueString == "42.5",
             "TABLECONTENT preserves the typed value and its strings");
    t.expect(complete && tableContent.m_content.m_rows.size() == 1u
                 && tableContent.m_content.m_rows.front().m_height == 4.0
                 && tableContent.m_content.m_tableStyleHandle == 0xA700u
                 && tableContent.parentHandle == 0xA600u,
             "TABLECONTENT preserves row size and rooted style/owner references");
    return true;
}

void testR2007TableContentObjectVector(TestContext& t) {
    if (!verifyR2007TableContentPrimaryValueVector(t))
        return;
    for (const auto& omittedStyle : {
             std::pair<bool, bool>{true, false},
             std::pair<bool, bool>{false, true}}) {
        R2007TableContentObjectFrame omittedStyleFrame;
        const bool omittedStyleBuilt = makeR2007TableContentObjectFrame(
            omittedStyleFrame, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 2,
            DRW::DwgSoftPointer, omittedStyle.first, omittedStyle.second);
        t.expect(omittedStyleBuilt,
                 "AC1021 TABLECONTENT skipped-style vector builds from scratch");
        if (!omittedStyleBuilt)
            continue;

        dwgBuffer omittedStyleInput(omittedStyleFrame.bytes.data(),
                                    omittedStyleFrame.bytes.size());
        TableContentObjectCodecProbe omittedStyleObject;
        const bool omittedStyleParsed = omittedStyleObject.parseDwg(
            DRW::AC1021, &omittedStyleInput, omittedStyleFrame.handleBits);
        const auto contentFormatRange = std::find_if(
            omittedStyleObject.m_content.m_subrecordRanges.begin(),
            omittedStyleObject.m_content.m_subrecordRanges.end(),
            [](const DRW_DwgSubrecordRange& range) {
                return range.m_name == "table-content-format"
                    && range.m_parseComplete;
            });
        t.expect(omittedStyleParsed && omittedStyleInput.isGood()
                     && omittedStyleObject.m_parseComplete
                     && !omittedStyleObject.m_semanticContentComplete
                     && omittedStyleObject.m_content.m_tableStyleHandle
                         == 0xA700u
                     && contentFormatRange
                         != omittedStyleObject.m_content.m_subrecordRanges.end(),
                 omittedStyle.first
                     ? "unretained AC1021 TABLECONTENT content-format CMC is parsed but remains semantically incomplete"
                     : "unretained AC1021 TABLECONTENT cell-style CMCs are parsed but remain semantically incomplete");
    }

    for (const std::int32_t contentType : {2, 4}) {
        R2007TableContentObjectFrame referenceContentFrame;
        const bool referenceContentBuilt = makeR2007TableContentObjectFrame(
            referenceContentFrame, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, contentType, DRW::DwgHardPointer);
        t.expect(referenceContentBuilt,
                 "AC1021 FIELD/block cell-content hard-pointer vector builds");
        if (!referenceContentBuilt)
            continue;
        dwgBuffer referenceContentInput(referenceContentFrame.bytes.data(),
                                        referenceContentFrame.bytes.size());
        TableContentObjectCodecProbe referenceContentObject;
        const bool referenceContentParsed = referenceContentObject.parseDwg(
            DRW::AC1021, &referenceContentInput,
            referenceContentFrame.handleBits);
        const DRW_TableCell* referenceCell =
            referenceContentObject.m_content.m_rows.size() == 1u
                && referenceContentObject.m_content.m_rows.front()
                       .m_cells.size() == 1u
            ? &referenceContentObject.m_content.m_rows.front().m_cells.front()
            : nullptr;
        t.expect(referenceContentParsed && referenceContentInput.isGood()
                     && referenceContentObject.m_parseComplete
                     && referenceContentObject.m_semanticContentComplete
                     && referenceCell != nullptr
                     && referenceCell->m_contents.size() == 1u
                     && referenceCell->m_contents.front().m_type == contentType
                     && referenceCell->m_contents.front().m_handle == 0xA720u,
                 "AC1021 FIELD/block cell content accepts the documented hard-pointer role");

        R2007TableContentObjectFrame wrongContentRoleFrame;
        const bool wrongContentRoleBuilt = makeR2007TableContentObjectFrame(
            wrongContentRoleFrame, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, contentType, DRW::DwgSoftPointer);
        t.expect(wrongContentRoleBuilt,
                 "AC1021 FIELD/block cell-content wrong-role vector builds");
        if (!wrongContentRoleBuilt)
            continue;
        dwgBuffer wrongContentRoleInput(wrongContentRoleFrame.bytes.data(),
                                        wrongContentRoleFrame.bytes.size());
        TableContentObjectCodecProbe wrongContentRoleObject;
        const bool wrongContentRoleParsed = wrongContentRoleObject.parseDwg(
            DRW::AC1021, &wrongContentRoleInput,
            wrongContentRoleFrame.handleBits);
        t.expect(!wrongContentRoleParsed && !wrongContentRoleInput.isGood()
                     && !wrongContentRoleObject.m_parseComplete,
                 "AC1021 FIELD/block cell content rejects a non-hard-pointer role");
    }

    R2007TableContentObjectFrame fieldReferenceFrame;
    const bool fieldReferenceBuilt = makeR2007TableContentObjectFrame(
        fieldReferenceFrame, false, 0u, 0xA710u, false, 1u, 1u);
    t.expect(fieldReferenceBuilt,
             "AC1021 TABLECONTENT field-reference ownership vector builds");
    if (fieldReferenceBuilt) {
        dwgBuffer fieldReferenceInput(fieldReferenceFrame.bytes.data(),
                                      fieldReferenceFrame.bytes.size());
        TableContentObjectCodecProbe fieldReferenceObject;
        const bool fieldReferenceParsed = fieldReferenceObject.parseDwg(
            DRW::AC1021, &fieldReferenceInput, fieldReferenceFrame.handleBits);
        t.expect(fieldReferenceParsed && fieldReferenceInput.isGood()
                     && fieldReferenceObject.m_parseComplete
                     && fieldReferenceObject.m_semanticContentComplete
                     && fieldReferenceObject.m_content.m_fieldHandles
                         == std::vector<std::uint32_t>{0xA800u}
                     && fieldReferenceObject.m_content.m_tableStyleHandle
                         == 0xA700u,
                 "AC1021 TABLECONTENT retains a hard-owned field reference before the style handle");
    }

    R2007TableContentObjectFrame wrongFieldReferenceRoleFrame;
    const bool wrongFieldReferenceRoleBuilt =
        makeR2007TableContentObjectFrame(
            wrongFieldReferenceRoleFrame, false, 0u, 0xA710u, false, 1u,
            1u, DRW::DwgSoftPointer);
    t.expect(wrongFieldReferenceRoleBuilt,
             "AC1021 TABLECONTENT wrong-role field-reference vector builds");
    if (wrongFieldReferenceRoleBuilt) {
        dwgBuffer wrongFieldReferenceRoleInput(
            wrongFieldReferenceRoleFrame.bytes.data(),
            wrongFieldReferenceRoleFrame.bytes.size());
        TableContentObjectCodecProbe wrongFieldReferenceRoleObject;
        const bool wrongFieldReferenceRoleParsed =
            wrongFieldReferenceRoleObject.parseDwg(
                DRW::AC1021, &wrongFieldReferenceRoleInput,
                wrongFieldReferenceRoleFrame.handleBits);
        t.expect(!wrongFieldReferenceRoleParsed
                     && !wrongFieldReferenceRoleInput.isGood()
                     && !wrongFieldReferenceRoleObject.m_parseComplete,
                 "AC1021 TABLECONTENT rejects a field reference with the wrong ownership role");
    }

    R2007TableContentObjectFrame wrongObjectIdRoleFrame;
    R2007TableContentObjectFrame correctedObjectIdRoleFrame;
    const bool wrongObjectIdRoleBuilt = makeR2007TableContentObjectFrame(
        wrongObjectIdRoleFrame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 64,
        DRW::DwgHardPointer);
    const bool correctedObjectIdRoleBuilt = makeR2007TableContentObjectFrame(
        correctedObjectIdRoleFrame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 64,
        DRW::DwgSoftPointer);
    t.expect(wrongObjectIdRoleBuilt && correctedObjectIdRoleBuilt,
             "AC1021 TABLECONTENT CadValue object-ID role vectors build from scratch");
    if (wrongObjectIdRoleBuilt && correctedObjectIdRoleBuilt) {
        TableContentObjectCodecProbe objectIdRoleObject;
        dwgBuffer wrongObjectIdRoleInput(
            wrongObjectIdRoleFrame.bytes.data(),
            wrongObjectIdRoleFrame.bytes.size());
        const bool wrongObjectIdRoleParsed = objectIdRoleObject.parseDwg(
            DRW::AC1021, &wrongObjectIdRoleInput,
            wrongObjectIdRoleFrame.handleBits);
        const bool wrongObjectIdRoleReset = !wrongObjectIdRoleParsed
            && !wrongObjectIdRoleInput.isGood()
            && !objectIdRoleObject.m_parseComplete
            && objectIdRoleObject.m_content.m_rows.empty();

        dwgBuffer correctedObjectIdRoleInput(
            correctedObjectIdRoleFrame.bytes.data(),
            correctedObjectIdRoleFrame.bytes.size());
        const bool correctedObjectIdRoleParsed = objectIdRoleObject.parseDwg(
            DRW::AC1021, &correctedObjectIdRoleInput,
            correctedObjectIdRoleFrame.handleBits);
        const DRW_TableCell* objectIdCell =
            objectIdRoleObject.m_content.m_rows.size() == 1u
                && objectIdRoleObject.m_content.m_rows.front().m_cells.size() == 1u
            ? &objectIdRoleObject.m_content.m_rows.front().m_cells.front()
            : nullptr;
        const DRW_TableCellContent* objectIdContent =
            objectIdCell != nullptr && objectIdCell->m_contents.size() == 1u
                ? &objectIdCell->m_contents.front() : nullptr;
        const bool correctedObjectIdRoleRetained =
            correctedObjectIdRoleParsed && correctedObjectIdRoleInput.isGood()
            && objectIdRoleObject.m_parseComplete
            && objectIdRoleObject.m_semanticContentComplete
            && objectIdContent != nullptr
            && objectIdContent->m_value.m_dataType == 64
            && objectIdContent->m_value.m_handle == 0xA721u
            && objectIdRoleObject.m_content.m_tableStyleHandle == 0xA700u;
        t.expect(wrongObjectIdRoleReset,
                 "AC1021 TABLECONTENT CadValue object-ID rejects a hard-pointer role and resets parser state");
        t.expect(correctedObjectIdRoleRetained,
                 "AC1021 TABLECONTENT CadValue object-ID accepts the soft pointer on corrected same-object retry");
    }

    R2007TableContentObjectFrame shortFieldReferenceStreamFrame;
    const bool shortFieldReferenceStreamBuilt =
        makeR2007TableContentObjectFrame(
            shortFieldReferenceStreamFrame, false, 0u, 0xA710u, false, 4u,
            0u);
    t.expect(shortFieldReferenceStreamBuilt,
             "AC1021 TABLECONTENT field-reference count/handle-stream mismatch vector builds");
    if (shortFieldReferenceStreamBuilt) {
        dwgBuffer shortFieldReferenceInput(
            shortFieldReferenceStreamFrame.bytes.data(),
            shortFieldReferenceStreamFrame.bytes.size());
        TableContentObjectCodecProbe shortFieldReferenceObject;
        const bool shortFieldReferenceParsed =
            shortFieldReferenceObject.parseDwg(
                DRW::AC1021, &shortFieldReferenceInput,
                shortFieldReferenceStreamFrame.handleBits);
        t.expect(!shortFieldReferenceParsed && !shortFieldReferenceInput.isGood()
                     && !shortFieldReferenceObject.m_parseComplete,
                 "AC1021 TABLECONTENT rejects a field-reference count exceeding minimum handle-stream capacity");
    }

    for (const auto& payload : {std::pair<bool, std::uint32_t>{true, 0u},
                                std::pair<bool, std::uint32_t>{false, 1u}}) {
        R2007TableContentObjectFrame incompleteFrame;
        const bool incompleteBuilt = makeR2007TableContentObjectFrame(
            incompleteFrame, payload.first, payload.second);
        t.expect(incompleteBuilt,
                 "AC1021 TABLECONTENT linked/attribute payload vector builds");
        if (!incompleteBuilt)
            continue;
        dwgBuffer incompleteInput(incompleteFrame.bytes.data(),
                                  incompleteFrame.bytes.size());
        TableContentObjectCodecProbe incompleteTableContent;
        const bool parsedIncomplete = incompleteTableContent.parseDwg(
            DRW::AC1021, &incompleteInput, incompleteFrame.handleBits);
        t.expect(parsedIncomplete && incompleteInput.isGood()
                     && incompleteTableContent.m_parseComplete
                     && !incompleteTableContent.m_semanticContentComplete,
                 "AC1021 TABLECONTENT can be structurally parsed but remains ineligible for complete semantic output with linked/attribute payloads");
        const DRW_TableCell* incompleteCell =
            incompleteTableContent.m_content.m_rows.size() == 1u
                && incompleteTableContent.m_content.m_rows.front()
                       .m_cells.size() == 1u
            ? &incompleteTableContent.m_content.m_rows.front().m_cells.front()
            : nullptr;
        const bool payloadRetained = parsedIncomplete && incompleteCell != nullptr
            && (payload.first
                ? (incompleteCell->m_hasLinkedData
                   && incompleteCell->m_dataLinkHandle == 0xA710u
                   && incompleteCell->m_linkedDataRowCount == 2
                   && incompleteCell->m_linkedDataColumnCount == 3
                   && incompleteCell->m_linkedDataUnknown == 0x55)
                : (!incompleteCell->m_hasLinkedData
                   && incompleteCell->m_attributes.size() == 1u
                   && incompleteCell->m_attributes.front().m_attdefHandle
                       == 0xA711u
                   && incompleteCell->m_attributes.front().m_index == 1
                   && incompleteCell->m_attributes.front().m_contentIndex == 0u
                   && incompleteCell->m_attributes.front().m_text
                       == "Attribute2007"));
        t.expect(payloadRetained,
                 "AC1021 TABLECONTENT retains linked metadata and ATTDEF tuples in the typed cell snapshot");
        if (incompleteCell != nullptr) {
            const DRW_TableCell copiedCell = *incompleteCell;
            t.expect(payload.first
                         ? copiedCell.m_dataLinkHandle == 0xA710u
                               && copiedCell.m_linkedDataUnknown == 0x55
                         : copiedCell.m_attributes.size() == 1u
                               && copiedCell.m_attributes.front().m_text
                                   == "Attribute2007"
                               && copiedCell.m_attributes.front().m_contentIndex
                                   == 0u,
                     "TABLE cell copy preserves newly retained linked/attribute fields");
        }
        incompleteTableContent.reset();
        t.expect(!incompleteTableContent.m_parseComplete
                     && !incompleteTableContent.m_semanticContentComplete
                     && incompleteTableContent.m_content.m_rows.empty(),
                 "TABLECONTENT reset clears semantic state and retained cell payloads");
    }

    R2007TableContentObjectFrame multiContentFrame;
    const bool multiContentBuilt = makeR2007TableContentObjectFrame(
        multiContentFrame, false, 0u, 0xA710u, true);
    t.expect(multiContentBuilt,
             "AC1021 TABLECONTENT multi-content attribute vector builds");
    if (multiContentBuilt) {
        dwgBuffer multiContentInput(multiContentFrame.bytes.data(),
                                    multiContentFrame.bytes.size());
        TableContentObjectCodecProbe multiContentObject;
        const bool multiContentParsed = multiContentObject.parseDwg(
            DRW::AC1021, &multiContentInput, multiContentFrame.handleBits);
        const DRW_TableCell* multiContentCell =
            multiContentObject.m_content.m_rows.size() == 1u
                && multiContentObject.m_content.m_rows.front().m_cells.size() == 1u
            ? &multiContentObject.m_content.m_rows.front().m_cells.front()
            : nullptr;
        t.expect(multiContentParsed && multiContentInput.isGood()
                     && multiContentObject.m_parseComplete
                     && !multiContentObject.m_semanticContentComplete
                     && multiContentCell != nullptr
                     && multiContentCell->m_contents.size() == 2u
                     && multiContentCell->m_contents[0].m_type == 1
                     && multiContentCell->m_contents[1].m_type == 4
                     && multiContentCell->m_contents[1].m_handle == 0xA712u
                     && multiContentCell->m_attributes.size() == 1u
                     && multiContentCell->m_attributes.front().m_attdefHandle
                         == 0xA711u
                     && multiContentCell->m_attributes.front().m_index == 0
                     && multiContentCell->m_attributes.front().m_contentIndex
                         == 1u
                     && multiContentCell->m_attributes.front().m_text
                         == "Attribute2007",
                 "AC1021 TABLECONTENT binds block ATTDEF tuple to its owning later content slot");
    }

    R2007TableContentObjectFrame nullLinkFrame;
    const bool nullLinkBuilt = makeR2007TableContentObjectFrame(
        nullLinkFrame, true, 0u, 0u);
    t.expect(nullLinkBuilt,
             "AC1021 TABLECONTENT null DATALINK handle vector builds");
    if (nullLinkBuilt) {
        dwgBuffer nullLinkInput(nullLinkFrame.bytes.data(),
                                nullLinkFrame.bytes.size());
        TableContentObjectCodecProbe nullLinkObject;
        const bool nullLinkParsed = nullLinkObject.parseDwg(
            DRW::AC1021, &nullLinkInput, nullLinkFrame.handleBits);
        const DRW_TableCell* nullLinkedCell =
            nullLinkObject.m_content.m_rows.size() == 1u
                && nullLinkObject.m_content.m_rows.front().m_cells.size() == 1u
            ? &nullLinkObject.m_content.m_rows.front().m_cells.front() : nullptr;
        t.expect(nullLinkParsed && nullLinkInput.isGood()
                     && nullLinkObject.m_parseComplete
                     && !nullLinkObject.m_semanticContentComplete
                     && nullLinkedCell != nullptr
                     && nullLinkedCell->m_hasLinkedData
                     && nullLinkedCell->m_dataLinkHandle == 0u
                     && nullLinkedCell->m_linkedDataUnknown == 0x55,
                 "AC1021 TABLECONTENT preserves a valid null DATALINK separately from parse failure");
    }

    R2007TableContentObjectFrame failedLinkFrame;
    const bool failedLinkBuilt = makeR2007TableContentObjectFrame(
        failedLinkFrame, true);
    t.expect(failedLinkBuilt,
             "AC1021 TABLECONTENT bounded DATALINK failure vector builds");
    if (failedLinkBuilt) {
        const std::size_t dataLinkHeaderByte =
            failedLinkFrame.handleStreamStartByte
            + static_cast<std::size_t>(failedLinkFrame.dataLinkHandleStartBit
                                       / 8u);
        const bool headerInFrame = failedLinkFrame.dataLinkHandleStartBit % 8u == 0u
            && dataLinkHeaderByte
            < failedLinkFrame.bytes.size();
        t.expect(headerInFrame,
                 "AC1021 TABLECONTENT DATALINK header lies in generated frame");
        if (headerInFrame) {
            failedLinkFrame.bytes[dataLinkHeaderByte] = 0x5Fu;
            dwgBuffer failedLinkInput(failedLinkFrame.bytes.data(),
                                      failedLinkFrame.bytes.size());
            TableContentObjectCodecProbe failedLinkObject;
            const bool failedLinkParsed = failedLinkObject.parseDwg(
                DRW::AC1021, &failedLinkInput, failedLinkFrame.handleBits);
            t.expect(!failedLinkParsed && !failedLinkInput.isGood()
                         && !failedLinkObject.m_parseComplete,
                     "AC1021 TABLECONTENT rejects a failed bounded DATALINK handle read");
        }
    }

    R2007TableContentObjectFrame wrongRoleFrame;
    const bool wrongRoleBuilt = makeR2007TableContentObjectFrame(
        wrongRoleFrame, true);
    t.expect(wrongRoleBuilt,
             "AC1021 TABLECONTENT wrong-role DATALINK vector builds");
    if (wrongRoleBuilt) {
        const std::size_t dataLinkHeaderByte =
            wrongRoleFrame.handleStreamStartByte
            + static_cast<std::size_t>(wrongRoleFrame.dataLinkHandleStartBit
                                       / 8u);
        const bool headerInFrame = wrongRoleFrame.dataLinkHandleStartBit % 8u == 0u
            && dataLinkHeaderByte < wrongRoleFrame.bytes.size();
        t.expect(headerInFrame,
                 "AC1021 TABLECONTENT wrong-role handle header lies in frame");
        if (headerInFrame) {
            wrongRoleFrame.bytes[dataLinkHeaderByte] = 0x42u;
            dwgBuffer wrongRoleInput(wrongRoleFrame.bytes.data(),
                                     wrongRoleFrame.bytes.size());
            TableContentObjectCodecProbe wrongRoleObject;
            const bool wrongRoleParsed = wrongRoleObject.parseDwg(
                DRW::AC1021, &wrongRoleInput, wrongRoleFrame.handleBits);
            t.expect(!wrongRoleParsed && !wrongRoleInput.isGood()
                         && !wrongRoleObject.m_parseComplete,
                     "AC1021 TABLECONTENT rejects a soft-pointer in the DATALINK hard-pointer role");
        }
    }
}

bool makeR2010EmbeddedTableCellStateFlagFrame(
    R2010EmbeddedTableFrame& frame, std::int32_t cellStateFlags,
    std::int32_t cellContentType = 1, std::int32_t valueUnitType = 1,
    std::int32_t valueFormatFlags = 0, std::int32_t valueDataType = 2,
    std::uint8_t valueHandleRole = DRW::DwgSoftPointer) {
    return makeR2010EmbeddedTableFrame(
        frame, 1u, 1u, 1u, 0u, 0u, 0u, 1u, 0u, 0u, 0, 0xA710u,
        false, 0u, 0u, DRW::DwgHardOwnership, TablePlacement{}, 0,
        DRW::DwgHardPointer, false, {}, 0, 0, 1, 1, 0,
        cellStateFlags, cellContentType, valueUnitType,
        valueFormatFlags, valueDataType, valueHandleRole);
}

void testTableCellStateFlagDomain(TestContext& t) {
    struct FlagCase {
        std::int32_t flags;
        bool semanticComplete;
    };
    const FlagCase cases[] = {
        {0, true},
        {0x7F, true},
        {0x80, false},
        {-1, false},
    };

    for (const FlagCase& item : cases) {
        R2007TableContentObjectFrame ac1021Frame;
        const bool ac1021Built = makeR2007TableContentObjectFrame(
            ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 2,
            DRW::DwgSoftPointer, false, false, item.flags);
        t.expect(ac1021Built,
                 "AC1021 TABLECONTENT cell-state flag vector builds");
        if (ac1021Built) {
            dwgBuffer input(ac1021Frame.bytes.data(),
                            ac1021Frame.bytes.size());
            TableContentObjectCodecProbe parsed;
            const bool read = parsed.parseDwg(
                DRW::AC1021, &input, ac1021Frame.handleBits);
            const DRW_TableCell* cell =
                parsed.m_content.m_rows.size() == 1u
                    && parsed.m_content.m_rows.front().m_cells.size() == 1u
                ? &parsed.m_content.m_rows.front().m_cells.front()
                : nullptr;
            t.expect(read && input.isGood() && parsed.m_parseComplete
                         && parsed.m_semanticContentComplete
                                == item.semanticComplete
                         && cell != nullptr && cell->m_flags == item.flags,
                     "AC1021 TABLECONTENT cell flags "
                         + std::to_string(item.flags)
                         + " retain the field and apply the documented 0x7F mask");
        }

        R2010EmbeddedTableFrame ac1024Frame;
        const bool ac1024Built =
            makeR2010EmbeddedTableCellStateFlagFrame(ac1024Frame,
                                                      item.flags);
        t.expect(ac1024Built,
                 "AC1024 TABLE cell-state flag vector builds");
        if (ac1024Built) {
            DRW_TextCodec codec;
            codec.setVersion(DRW::AC1024, false);
            dwgBuffer input(ac1024Frame.bytes.data(),
                            ac1024Frame.bytes.size(), &codec);
            TableDwgCodecProbe parsed;
            const bool read = parsed.parseDwg(
                DRW::AC1024, &input, ac1024Frame.handleBits);
            const DRW_TableCell* cell =
                parsed.m_content.m_rows.size() == 1u
                    && parsed.m_content.m_rows.front().m_cells.size() == 1u
                ? &parsed.m_content.m_rows.front().m_cells.front()
                : nullptr;
            const bool contentDispositionMatches = item.semanticComplete
                ? cell != nullptr && cell->m_flags == item.flags
                : cell == nullptr && parsed.m_content.m_rows.empty();
            t.expect(read && input.isGood() && parsed.m_hasSemanticContent
                         && parsed.m_semanticContentComplete
                                == item.semanticComplete
                         && contentDispositionMatches,
                     "AC1024 TABLE cell flags "
                         + std::to_string(item.flags)
                         + " apply the documented 0x7F mask and preserve atomic incomplete-content withholding");
        }
    }
}

void testTableCellContentTypeDomain(TestContext& t) {
    for (const std::int32_t contentType : {0, 3}) {
        R2007TableContentObjectFrame ac1021Frame;
        const bool ac1021Built = makeR2007TableContentObjectFrame(
            ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 2,
            DRW::DwgSoftPointer, false, false, 0, contentType);
        t.expect(ac1021Built,
                 "AC1021 TABLECONTENT cell-content type vector builds");
        if (ac1021Built) {
            dwgBuffer input(ac1021Frame.bytes.data(),
                            ac1021Frame.bytes.size());
            TableContentObjectCodecProbe parsed;
            const bool read = parsed.parseDwg(
                DRW::AC1021, &input, ac1021Frame.handleBits);
            const DRW_TableCell* cell =
                parsed.m_content.m_rows.size() == 1u
                    && parsed.m_content.m_rows.front().m_cells.size() == 1u
                ? &parsed.m_content.m_rows.front().m_cells.front()
                : nullptr;
            const bool unknownTypeRetained = contentType == 0
                && read && input.isGood() && parsed.m_parseComplete
                && !parsed.m_semanticContentComplete && cell != nullptr
                && cell->m_contents.size() == 1u
                && cell->m_contents.front().m_type == 0;
            const bool unlistedTypeRejected = contentType == 3
                && !read && !input.isGood() && !parsed.m_parseComplete;
            t.expect(unknownTypeRetained || unlistedTypeRejected,
                     "AC1021 TABLECONTENT content type "
                         + std::to_string(contentType)
                         + " is incomplete when Unknown and rejected when unlisted");
        }

        R2010EmbeddedTableFrame ac1024Frame;
        const bool ac1024Built = makeR2010EmbeddedTableCellStateFlagFrame(
            ac1024Frame, 0, contentType);
        t.expect(ac1024Built,
                 "AC1024 TABLE cell-content type vector builds");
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
                         && parsed.m_content.m_rows.empty(),
                     "AC1024 TABLE content type "
                         + std::to_string(contentType)
                         + " does not publish unknown or unlisted content semantics");
        }
    }
}

void testTableCellValueUnitTypeDomain(TestContext& t) {
    const std::vector<std::int32_t> validUnitTypes{0, 1, 2, 4, 8};
    const std::vector<std::int32_t> opaqueUnitTypes{
        3, 5, 12, 16, 32, 0x10000, -1, std::numeric_limits<std::int32_t>::max()};

    const auto check = [&t](std::int32_t unitType, bool valid) {
        R2007TableContentObjectFrame ac1021Frame;
        const bool ac1021Built = makeR2007TableContentObjectFrame(
            ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 2,
            DRW::DwgSoftPointer, false, false, 0, 1, unitType);
        t.expect(ac1021Built,
                 "AC1021 TABLECONTENT value-unit vector builds");
        if (ac1021Built) {
            dwgBuffer input(ac1021Frame.bytes.data(),
                            ac1021Frame.bytes.size());
            TableContentObjectCodecProbe parsed;
            const bool read = parsed.parseDwg(
                DRW::AC1021, &input, ac1021Frame.handleBits);
            const DRW_TableCell* cell =
                parsed.m_content.m_rows.size() == 1u
                    && parsed.m_content.m_rows.front().m_cells.size() == 1u
                ? &parsed.m_content.m_rows.front().m_cells.front()
                : nullptr;
            const DRW_TableCellContent* content =
                cell != nullptr && cell->m_contents.size() == 1u
                    ? &cell->m_contents.front() : nullptr;
            const bool accepted = read && input.isGood() && parsed.m_parseComplete
                && parsed.m_semanticContentComplete == valid && content != nullptr
                && content->m_value.m_unitType == unitType
                && content->m_value.m_value.type() == DRW_Variant::DOUBLE
                && content->m_value.m_value.d_val() == 42.5
                && content->m_value.m_formatString == "0.0"
                && content->m_value.m_valueString == "42.5"
                && parsed.m_content.m_tableStyleHandle == 0xA700u;
            t.expect(accepted,
                     "AC1021 TABLECONTENT value-unit type "
                         + std::to_string(unitType)
                         + (valid ? " is accepted and retained"
                                  : " is retained as opaque without typed semantic admission"));
            // Even an incorrect caller override of the completeness flag
            // must not bypass the writer's independent unit-domain gate.
            parsed.m_semanticContentComplete = true;
            t.expect(parsed.validateDwgPayload(DRW::AC1021) == valid,
                     "Native TABLECONTENT writing independently rejects opaque units");
        }

        R2010EmbeddedTableFrame ac1024Frame;
        const bool ac1024Built = makeR2010EmbeddedTableCellStateFlagFrame(
            ac1024Frame, 0, 1, unitType);
        t.expect(ac1024Built,
                 "AC1024 TABLE value-unit vector builds");
        if (ac1024Built) {
            DRW_TextCodec codec;
            codec.setVersion(DRW::AC1024, false);
            dwgBuffer input(ac1024Frame.bytes.data(),
                            ac1024Frame.bytes.size(), &codec);
            TableDwgCodecProbe parsed;
            const bool read = parsed.parseDwg(
                DRW::AC1024, &input, ac1024Frame.handleBits);
            const DRW_TableCell* cell =
                parsed.m_content.m_rows.size() == 1u
                    && parsed.m_content.m_rows.front().m_cells.size() == 1u
                ? &parsed.m_content.m_rows.front().m_cells.front()
                : nullptr;
            const DRW_TableCellContent* content =
                cell != nullptr && cell->m_contents.size() == 1u
                    ? &cell->m_contents.front() : nullptr;
            const bool accepted = valid
                ? read && input.isGood() && parsed.m_hasSemanticContent
                    && parsed.m_semanticContentComplete && content != nullptr
                    && content->m_value.m_unitType == unitType
                : read && input.isGood() && parsed.m_hasSemanticContent
                    && !parsed.m_semanticContentComplete
                    && parsed.m_content.m_rows.empty();
            t.expect(accepted,
                     "AC1024 TABLE value-unit type "
                         + std::to_string(unitType)
                         + (valid ? " is accepted and retained"
                                  : " withholds incomplete cell semantics"));
        }
    };

    for (const std::int32_t unitType : validUnitTypes)
        check(unitType, true);
    for (const std::int32_t unitType : opaqueUnitTypes)
        check(unitType, false);
}

void testTableCellGeneralValueFormatFlag(TestContext& t) {
    const std::vector<std::uint8_t> expectedRaw{
        0xA1u, 0xB2u, 0xC3u, 0xD4u};
    R2007TableContentObjectFrame ac1021Frame;
    const bool ac1021Built = makeR2007TableContentObjectFrame(
        ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 512,
        DRW::DwgSoftPointer, false, false, 0, 1, 1, 0x02);
    t.expect(ac1021Built,
             "AC1021 TABLECONTENT suppressed kGeneral value vector builds");
    if (ac1021Built) {
        dwgBuffer input(ac1021Frame.bytes.data(), ac1021Frame.bytes.size());
        TableContentObjectCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1021, &input, ac1021Frame.handleBits);
        const DRW_TableCell* cell =
            parsed.m_content.m_rows.size() == 1u
                && parsed.m_content.m_rows.front().m_cells.size() == 1u
            ? &parsed.m_content.m_rows.front().m_cells.front()
            : nullptr;
        const DRW_TableCellContent* content =
            cell != nullptr && cell->m_contents.size() == 1u
                ? &cell->m_contents.front() : nullptr;
        t.expect(read && input.isGood() && parsed.m_parseComplete
                     && parsed.m_semanticContentComplete && content != nullptr
                     && content->m_value.m_formatFlags == 0x02
                     && content->m_value.m_dataType == 512
                     && content->m_value.m_dataSize == expectedRaw.size()
                     && content->m_value.m_rawData == expectedRaw
                     && content->m_value.m_value.type() == DRW_Variant::BINARY
                     && content->m_value.m_unitType == 1
                     && content->m_value.m_formatString == "0.0"
                     && content->m_value.m_valueString == "42.5",
                 "AC1021 TABLECONTENT retains flags=2 general payload under ODA bit-1 rule");
    }

    R2010EmbeddedTableFrame ac1024Frame;
    const bool ac1024Built = makeR2010EmbeddedTableCellStateFlagFrame(
        ac1024Frame, 0, 1, 1, 0x02, 512);
    t.expect(ac1024Built,
             "AC1024 TABLE kGeneral value-flag vector builds");
    if (ac1024Built) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(ac1024Frame.bytes.data(),
                        ac1024Frame.bytes.size(), &codec);
        TableDwgCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, ac1024Frame.handleBits);
        const DRW_TableCell* cell =
            parsed.m_content.m_rows.size() == 1u
                && parsed.m_content.m_rows.front().m_cells.size() == 1u
            ? &parsed.m_content.m_rows.front().m_cells.front()
            : nullptr;
        const DRW_TableCellContent* content =
            cell != nullptr && cell->m_contents.size() == 1u
                ? &cell->m_contents.front() : nullptr;
        t.expect(read && input.isGood() && parsed.m_hasSemanticContent
                     && parsed.m_semanticContentComplete && content != nullptr
                     && content->m_value.m_formatFlags == 0x02
                     && content->m_value.m_dataType == 512
                     && content->m_value.m_dataSize == expectedRaw.size()
                     && content->m_value.m_rawData == expectedRaw
                     && content->m_value.m_value.type() == DRW_Variant::BINARY
                     && content->m_value.m_unitType == 1
                     && content->m_value.m_formatString == "0.00"
                     && content->m_value.m_valueString == "42.50"
                     && cursorBit(input) == ac1024Frame.tableDataEndBit,
                 "AC1024 TABLE retains flags=2 payload and preserves the following table-tail boundary");
    }
}

void testCadValuePayloadPresence(TestContext& t) {
    const auto matches = [](DRW::Version version, bool fieldContext,
                            const DRW_CadValue& value, std::int32_t flags,
                            int type) {
        if (value.m_formatFlags != flags || value.m_dataType != type)
            return false;
        const bool hasPayload = fieldContext
            ? value.hasDwgFieldPayload(version)
            : value.hasDwgPayload(version);
        if (!hasPayload)
            return value.m_value.type() == DRW_Variant::INVALID
                && value.m_handle == 0u && value.m_rawData.empty();
        if (type == 2)
            return value.m_value.type() == DRW_Variant::DOUBLE
                && value.m_value.d_val() == 42.5;
        if (type == 4)
            return value.m_value.type() == DRW_Variant::STRING
                && std::string(value.m_value.c_str()) == "CAD Text";
        if (type == 64)
            return value.m_handle == 0xA721u;
        return value.m_value.type() == DRW_Variant::BINARY
            && value.m_rawData == std::vector<std::uint8_t>{0xA1u, 0xB2u, 0xC3u, 0xD4u};
    };
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        for (const int type : {2, 4, 64, 512}) {
            for (std::int32_t flags = 0; flags <= 3; ++flags) {
                FieldFrame fieldFrame;
                const bool fieldBuilt = makeFieldFrame(
                    false, false, fieldFrame, false, false, false, false,
                    version, type == 512, false, false,
                    type == 512 ? 0 : type, 0, 0, flags);
                t.expect(fieldBuilt, "FIELD payload-presence frame builds");
                if (fieldBuilt) {
                    DRW_TextCodec codec;
                    codec.setVersion(version, false);
                    dwgBuffer input(fieldFrame.bytes.data(), fieldFrame.bytes.size(), &codec);
                    FieldCodecProbe parsed;
                    const bool read = parsed.parseDwg(version, &input, fieldFrame.handleBits);
                    t.expect(read && parsed.hasCompleteDwgPayload()
                                 && parsed.isDwgPayloadValid(version)
                                 && matches(version, true, parsed.m_value,
                                            flags, type),
                             "FIELD reads the explicit type and applies its own low-flag payload rule");
                    const bool expectedHandle = type == 64
                        && (flags & 1) == 0;
                    t.expect(DRW_Field::cadValueHasDwgObjectHandle(version, parsed.m_value)
                                 == expectedHandle,
                             "FIELD object-ID handle slot follows the payload-presence bit");
                }

                DRW_TableContent content;
                bool tableRead = false, complete = false;
                if (version == DRW::AC1021) {
                    R2007TableContentObjectFrame frame;
                    const bool built = makeR2007TableContentObjectFrame(
                        frame, false, 0u, 0xA710u, false, 0u, 0u,
                        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, type,
                        DRW::DwgSoftPointer, false, false, 0, 1, 1, flags);
                    t.expect(built, "AC1021 literal TABLECONTENT flag/type vector builds");
                    if (built) {
                        dwgBuffer input(frame.bytes.data(), frame.bytes.size());
                        TableContentObjectCodecProbe parsed;
                        tableRead = parsed.parseDwg(version, &input, frame.handleBits);
                        complete = parsed.m_semanticContentComplete;
                        content = parsed.m_content;
                        t.expect(!tableRead || parsed.validateDwgPayload(version),
                                 "AC1021 TABLECONTENT parsed value can be encoded with the same flags");
                    }
                } else {
                    R2010EmbeddedTableFrame frame;
                    const bool built = makeR2010EmbeddedTableCellStateFlagFrame(
                        frame, 0, 1, 1, flags, type);
                    t.expect(built, "AC1024 literal inline TABLE flag/type vector builds");
                    if (built) {
                        DRW_TextCodec codec;
                        codec.setVersion(version, false);
                        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
                        TableDwgCodecProbe parsed;
                        tableRead = parsed.parseDwg(version, &input, frame.handleBits);
                        complete = parsed.m_semanticContentComplete;
                        content = parsed.m_content;
                        t.expect(!tableRead || cursorBit(input) == frame.tableDataEndBit,
                                 "AC1024 payload flags preserve the following TABLE tail boundary");
                    }
                }
                bool valueMatches = tableRead && complete
                    && content.m_rows.size() == 1u && content.m_rows[0].m_cells.size() == 1u
                    && content.m_rows[0].m_cells[0].m_contents.size() == 1u
                    && content.m_tableStyleHandle == 0xA700u;
                if (valueMatches)
                    valueMatches = matches(
                        version, false,
                        content.m_rows[0].m_cells[0].m_contents[0].m_value,
                        flags, type);
                t.expect(valueMatches,
                         "TABLE payload/handle presence follows ODA bit-1 mask 0x01 suppression");
            }
        }
    }

    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        for (const std::int32_t flags : {1, 3}) {
            for (const int childType : {2, 64}) {
                FieldFrame childFrame;
                const bool childBuilt = makeFieldFrame(
                    false, false, childFrame, false, false, false, false,
                    version, false, false, false, 0, childType, 0, -1,
                    1024, false, false, flags);
                t.expect(childBuilt, "FIELD suppressed child-value frame builds");
                if (!childBuilt)
                    continue;

                DRW_TextCodec codec;
                codec.setVersion(version, false);
                dwgBuffer input(childFrame.bytes.data(), childFrame.bytes.size(),
                                &codec);
                FieldCodecProbe parsed;
                const bool read = parsed.parseDwg(
                    version, &input, childFrame.handleBits);
                const DRW_CadValue* value = parsed.m_childValues.size() == 1u
                    ? &parsed.m_childValues.front().m_value : nullptr;
                t.expect(read && parsed.hasCompleteDwgPayload()
                             && value != nullptr
                             && value->m_formatFlags == flags
                             && value->m_dataType == childType
                             && !value->hasDwgFieldPayload(version)
                             && value->m_value.type() == DRW_Variant::INVALID
                             && value->m_handle == 0u
                             && !DRW_Field::cadValueHasDwgObjectHandle(
                                 version, *value),
                         "FIELD suppressed child keeps type and omits scalar/handle payload");
            }
        }
    }

    R2007TableContentObjectFrame checksum;
    const bool checksumBuilt = makeR2007TableContentObjectFrame(
        checksum, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 2,
        DRW::DwgSoftPointer, false, false, 0, 1, 1, 0,
        {}, {}, {{false, true, false}}, {{3, 1, 2, 4}}, false, false, true);
    t.expect(checksumBuilt, "Native flags-2 checksum reproducer is generated from scratch");
    if (checksumBuilt) {
        dwgBuffer input(checksum.bytes.data(), checksum.bytes.size());
        TableContentObjectCodecProbe parsed;
        const bool read = parsed.parseDwg(DRW::AC1021, &input, checksum.handleBits);
        t.expect(read && parsed.m_parseComplete && !parsed.m_semanticContentComplete
                     && parsed.m_content.m_rows.size() == 1u
                     && parsed.m_content.m_rows[0].m_cells.size() == 1u
                     && parsed.m_content.m_rows[0].m_cells[0].m_contents.size() == 1u
                     && parsed.m_content.m_rows[0].m_cells[0].m_contents[0].m_value.m_value.d_val() == 42.5
                     && parsed.m_content.m_tableStyleHandle == 0xA700u,
                 "Flags-2 custom double preserves the subsequent Boolean flag and cell value");
    }

    for (const int nativeFlags : {4, 6}) {
        R2007TableContentObjectFrame nativeString;
        const bool stringBuilt = makeR2007TableContentObjectFrame(
            nativeString, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 4,
            DRW::DwgSoftPointer, false, false, 0, 1, 1, nativeFlags,
            {}, {}, {}, {{3, 1, 2, 4}}, false, false, false, true);
        t.expect(stringBuilt, "R21 native string reproducer is generated from scratch");
        if (stringBuilt) {
            dwgBuffer input(nativeString.bytes.data(), nativeString.bytes.size());
            TableContentObjectCodecProbe parsed;
            const bool read = parsed.parseDwg(DRW::AC1021, &input, nativeString.handleBits);
            bool retained = read && parsed.m_parseComplete && !parsed.m_semanticContentComplete
                && parsed.m_content.m_rows.size() == 1u
                && parsed.m_content.m_rows[0].m_cells.size() == 1u
                && parsed.m_content.m_rows[0].m_cells[0].m_contents.size() == 1u
                && parsed.m_content.m_tableStyleHandle == 0xA700u;
            if (retained) {
                const auto& value = parsed.m_content.m_rows[0].m_cells[0].m_contents[0].m_value;
                retained = value.m_formatFlags == nativeFlags && value.m_dataType == 4
                    && value.m_dataSize == 18u && value.m_rawData.size() == 18u
                    && value.m_value.type() == DRW_Variant::STRING
                    && UTF8STRING(value.m_value.c_str()) == "CAD Text";
            }
            t.expect(retained && !parsed.validateDwgPayload(DRW::AC1021),
                     "Native byte-counted string is retained and display-decoded without typed writer admission");
        }

        const std::vector<std::vector<std::uint8_t>> opaquePayloads{
            {}, {0xA5u}, {0x2Du, 0x4Eu, 0x3Du, 0xD8u, 0x00u, 0xDEu, 0u, 0u}};
        for (const auto& payload : opaquePayloads) {
            R2007TableContentObjectFrame frame;
            const bool built = makeR2007TableContentObjectFrame(
                frame, false, 0u, 0xA710u, false, 0u, 0u,
                DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 4,
                DRW::DwgSoftPointer, false, false, 0, 1, 1, nativeFlags,
                {}, {}, {}, {{3, 1, 2, 4}}, false, false, false, true, &payload);
            t.expect(built, "Opaque native string boundary vector builds");
            if (!built)
                continue;
            dwgBuffer input(frame.bytes.data(), frame.bytes.size());
            TableContentObjectCodecProbe parsed;
            const bool read = parsed.parseDwg(DRW::AC1021, &input, frame.handleBits);
            bool retained = read && parsed.m_parseComplete && !parsed.m_semanticContentComplete
                && parsed.m_content.m_rows.size() == 1u
                && parsed.m_content.m_rows[0].m_cells.size() == 1u
                && parsed.m_content.m_rows[0].m_cells[0].m_contents.size() == 1u
                && parsed.m_content.m_tableStyleHandle == 0xA700u;
            if (retained) {
                const auto& value = parsed.m_content.m_rows[0].m_cells[0].m_contents[0].m_value;
                retained = value.m_dataSize == payload.size() && value.m_rawData == payload;
                if (payload.size() < 2u) {
                    retained = retained && value.m_value.type() == DRW_Variant::BINARY
                        && *value.m_value.binary() == payload;
                } else {
                    retained = retained && value.m_value.type() == DRW_Variant::STRING
                        && UTF8STRING(value.m_value.c_str()) == "\xE4\xB8\xAD\xF0\x9F\x98\x80";
                }
            }
            t.expect(retained && !parsed.validateDwgPayload(DRW::AC1021),
                     "Empty, odd, and Unicode native strings preserve exact bytes and following style handle");
        }
        for (const std::int32_t declared : {-1, std::numeric_limits<std::int32_t>::max()}) {
            const std::vector<std::uint8_t> payload{0x41u, 0u};
            R2007TableContentObjectFrame frame;
            const bool built = makeR2007TableContentObjectFrame(
                frame, false, 0u, 0xA710u, false, 0u, 0u,
                DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 4,
                DRW::DwgSoftPointer, false, false, 0, 1, 1, nativeFlags,
                {}, {}, {}, {{3, 1, 2, 4}}, false, false, false, true, &payload, declared);
            t.expect(built, "Malformed native byte-count vector builds");
            if (!built)
                continue;
            dwgBuffer input(frame.bytes.data(), frame.bytes.size());
            TableContentObjectCodecProbe parsed;
            t.expect(!parsed.parseDwg(DRW::AC1021, &input, frame.handleBits)
                         && !parsed.m_parseComplete && !input.isGood(),
                     "Negative and oversized native string byte counts fail closed");
        }
    }

    // A non-spec AC1027 byte-counted carrier is not admitted as a typed
    // TABLECONTENT object. The ODA detached-TV route remains authoritative.
    R2007TableContentObjectFrame ac1027Native;
    const bool ac1027Built = makeR2007TableContentObjectFrame(
        ac1027Native, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 4,
        DRW::DwgSoftPointer, false, false, 0, 1, 1, 6,
        {}, {}, {}, {{3, 1, 2, 4}}, false, false, false, true,
        nullptr, std::numeric_limits<std::int32_t>::min(), DRW::AC1027);
    t.expect(ac1027Built, "AC1027 alternate carrier control builds");
    // This locally authored six-byte carrier overlaps two complete grammars.
    // Its first four bytes are sixteen BL/BS/BD zero codes (binary 10), so a
    // detached-TV parse can complete the remaining table structure before the
    // end of those bytes. The same bytes encode two U+AAAA characters followed
    // by NUL for the native route; the detached display equals that string.
    const std::vector<std::uint8_t> overlap{0xAAu, 0xAAu, 0xAAu, 0xAAu, 0u, 0u};
    const std::string overlapDisplay = "\xEA\xAA\xAA\xEA\xAA\xAA";
    // A flags-4 AC1027 frame forces the documented interpretation and an
    // AC1021 flags-6 frame forces the existing native interpretation. Their
    // cell body and string payloads match the overlap frame, establishing
    // both candidates structurally rather than merely checking a failure.
    for (const auto& profile : std::array<std::array<int, 2>, 2>{{
             {{static_cast<int>(DRW::AC1027), 4}},
             {{static_cast<int>(DRW::AC1021), 6}}}}) {
        const auto version = static_cast<DRW::Version>(profile[0]);
        R2007TableContentObjectFrame oneRoute;
        const bool built = makeR2007TableContentObjectFrame(
            oneRoute, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 4,
            DRW::DwgSoftPointer, false, false, 0, 1, 1, profile[1],
            {}, {}, {}, {{3, 1, 2, 4}}, false, false, false, true,
            &overlap, std::numeric_limits<std::int32_t>::min(),
            version, &overlapDisplay);
        t.expect(built, "AC1027 overlap route control builds");
        if (!built) continue;
        dwgBuffer input(oneRoute.bytes.data(), oneRoute.bytes.size());
        TableContentObjectCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, oneRoute.handleBits);
        bool matched = read && parsed.m_parseComplete && !parsed.m_semanticContentComplete
            && parsed.m_content.m_rows.size() == 1u
            && parsed.m_content.m_rows[0].m_cells.size() == 1u
            && parsed.m_content.m_rows[0].m_cells[0].m_contents.size() == 1u
            && parsed.m_content.m_tableStyleHandle == 0xA700u;
        if (matched) {
            const auto& value = parsed.m_content.m_rows[0].m_cells[0].m_contents[0].m_value;
            matched = value.m_value.type() == DRW_Variant::STRING
                && (version == DRW::AC1027
                    ? value.m_rawData.empty() && UTF8STRING(value.m_value.c_str()) == "0.0"
                    : value.m_rawData == overlap && UTF8STRING(value.m_value.c_str()) == overlapDisplay);
        }
        t.expect(matched, "overlapping carrier has a complete forced interpretation");
    }
    R2007TableContentObjectFrame overlapFrame;
    const bool overlapBuilt = makeR2007TableContentObjectFrame(
        overlapFrame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 4,
        DRW::DwgSoftPointer, false, false, 0, 1, 1, 6,
        {}, {}, {}, {{3, 1, 2, 4}}, false, false, false, true,
        &overlap, std::numeric_limits<std::int32_t>::min(),
        DRW::AC1027, &overlapDisplay);
    t.expect(overlapBuilt, "AC1027 overlapping carrier frame builds");
    if (overlapBuilt && ac1027Built) {
        TableContentObjectCodecProbe parsed;
        dwgBuffer invalid(ac1027Native.bytes.data(), ac1027Native.bytes.size());
        const bool refused = !parsed.parseDwg(DRW::AC1027, &invalid, ac1027Native.handleBits)
            && !invalid.isGood() && !parsed.m_parseComplete;
        dwgBuffer documented(overlapFrame.bytes.data(), overlapFrame.bytes.size());
        const bool read = parsed.parseDwg(DRW::AC1027, &documented, overlapFrame.handleBits);
        bool matched = read && parsed.m_parseComplete && !parsed.m_semanticContentComplete
            && parsed.m_content.m_rows.size() == 1u
            && parsed.m_content.m_rows[0].m_cells.size() == 1u
            && parsed.m_content.m_rows[0].m_cells[0].m_contents.size() == 1u
            && parsed.m_content.m_tableStyleHandle == 0xA700u;
        if (matched) {
            const auto& value = parsed.m_content.m_rows[0].m_cells[0].m_contents[0].m_value;
            matched = value.m_formatFlags == 6 && value.m_unitType == 6
                && value.m_rawData.empty() && value.m_value.type() == DRW_Variant::STRING
                && UTF8STRING(value.m_value.c_str()) == "0.0"
                && value.m_formatString == overlapDisplay && value.m_valueString.empty();
        }
        t.expect(refused && matched,
                 "AC1027 overlap follows ODA detached-TV after refusing the alternate carrier");
    }

    for (const auto& profile : std::array<std::array<int, 2>, 4>{{
             {{0, 1}}, {{6, 1}}, {{6, 6}}, {{6, 10}}}}) {
        const int flags = profile[0];
        const int unit = profile[1];
        R2007TableContentObjectFrame ac1027Tv;
        const bool tvBuilt = makeR2007TableContentObjectFrame(
            ac1027Tv, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 4,
            DRW::DwgSoftPointer, false, false, 0, 1, unit, flags,
            {}, {}, {}, {{3, 1, 2, 4}}, false, false, false, false,
            nullptr, std::numeric_limits<std::int32_t>::min(), DRW::AC1027);
        t.expect(tvBuilt, "AC1027 documented detached string frame builds");
        if (!tvBuilt) continue;
        dwgBuffer input(ac1027Tv.bytes.data(), ac1027Tv.bytes.size());
        TableContentObjectCodecProbe parsed;
        const bool read = parsed.parseDwg(DRW::AC1027, &input, ac1027Tv.handleBits);
        bool matched = read && parsed.m_parseComplete
            && parsed.m_semanticContentComplete == (flags == 0)
            && parsed.m_content.m_rows.size() == 1u
            && parsed.m_content.m_rows[0].m_cells.size() == 1u
            && parsed.m_content.m_rows[0].m_cells[0].m_contents.size() == 1u
            && parsed.m_content.m_tableStyleHandle == 0xA700u;
        if (matched) {
            const auto& value = parsed.m_content.m_rows[0].m_cells[0].m_contents[0].m_value;
            matched = value.m_formatFlags == flags && value.m_unitType == unit
                && value.m_rawData.empty() && value.m_value.type() == DRW_Variant::STRING
                && UTF8STRING(value.m_value.c_str()) == "CAD Text";
        }
        t.expect(matched, "AC1027 documented detached TV route remains readable");
    }

}

void testTableCadValueLong(TestContext& t) {
    constexpr std::int32_t expected = 314159;

    R2007TableContentObjectFrame ac1021Frame;
    const bool ac1021Built = makeR2007TableContentObjectFrame(
        ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 1);
    t.expect(ac1021Built, "AC1021 TABLECONTENT kLong value vector builds");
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
                     && parsed.m_semanticContentComplete && content != nullptr
                     && content->m_value.m_dataType == 1
                     && content->m_value.m_value.type()
                         == DRW_Variant::INTEGER
                     && content->m_value.m_value.i_val() == expected
                     && content->m_value.m_valueString == "314159"
                     && content->m_text == "314159",
                 "AC1021 TABLECONTENT kLong value retains the typed integer and display string");
    }

    R2010EmbeddedTableFrame ac1024Frame;
    const bool ac1024Built = makeR2010EmbeddedTableCellStateFlagFrame(
        ac1024Frame, 0, 1, 1, 0, 1);
    t.expect(ac1024Built, "AC1024 TABLE kLong value vector builds");
    if (ac1024Built) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(ac1024Frame.bytes.data(),
                        ac1024Frame.bytes.size(), &codec);
        TableDwgCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, ac1024Frame.handleBits);
        const DRW_TableCell* cell =
            parsed.m_content.m_rows.size() == 1u
                && parsed.m_content.m_rows.front().m_cells.size() == 1u
            ? &parsed.m_content.m_rows.front().m_cells.front() : nullptr;
        const DRW_TableCellContent* content =
            cell != nullptr && cell->m_contents.size() == 1u
                ? &cell->m_contents.front() : nullptr;
        t.expect(read && input.isGood() && parsed.m_hasSemanticContent
                     && parsed.m_semanticContentComplete && content != nullptr
                     && content->m_value.m_dataType == 1
                     && content->m_value.m_value.type()
                         == DRW_Variant::INTEGER
                     && content->m_value.m_value.i_val() == expected
                     && content->m_value.m_valueString == "314159"
                     && content->m_text == "314159"
                     && cursorBit(input) == ac1024Frame.tableDataEndBit,
                 "AC1024 TABLE kLong value retains integer/display semantics and the following table-tail boundary");
    }
}

void testTableCadValueString(TestContext& t) {
    const std::string expected = "CAD Text";

    R2007TableContentObjectFrame ac1021Frame;
    const bool ac1021Built = makeR2007TableContentObjectFrame(
        ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 4);
    t.expect(ac1021Built, "AC1021 TABLECONTENT string value vector builds");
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
                     && parsed.m_semanticContentComplete && content != nullptr
                     && content->m_value.m_dataType == 4
                     && content->m_value.m_value.type() == DRW_Variant::STRING
                     && content->m_value.m_value.c_str() == expected
                     && content->m_value.m_valueString == expected
                     && content->m_text == expected,
                 "AC1021 TABLECONTENT reads kString as a bounded TV before format/value strings");
    }

    R2010EmbeddedTableFrame ac1024Frame;
    const bool ac1024Built = makeR2010EmbeddedTableCellStateFlagFrame(
        ac1024Frame, 0, 1, 1, 0, 4);
    t.expect(ac1024Built, "AC1024 TABLE string value vector builds");
    if (ac1024Built) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(ac1024Frame.bytes.data(),
                        ac1024Frame.bytes.size(), &codec);
        TableDwgCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, ac1024Frame.handleBits);
        const DRW_TableCell* cell =
            parsed.m_content.m_rows.size() == 1u
                && parsed.m_content.m_rows.front().m_cells.size() == 1u
            ? &parsed.m_content.m_rows.front().m_cells.front() : nullptr;
        const DRW_TableCellContent* content =
            cell != nullptr && cell->m_contents.size() == 1u
                ? &cell->m_contents.front() : nullptr;
        t.expect(read && input.isGood() && parsed.m_hasSemanticContent
                     && parsed.m_semanticContentComplete && content != nullptr
                     && content->m_value.m_dataType == 4
                     && content->m_value.m_value.type() == DRW_Variant::STRING
                     && content->m_value.m_value.c_str() == expected
                     && content->m_value.m_valueString == expected
                     && content->m_text == expected
                     && cursorBit(input) == ac1024Frame.tableDataEndBit,
                 "AC1024 TABLE reads kString from the detached TV stream and preserves the following table-tail boundary (read="
                     + std::to_string(read) + ", good="
                     + std::to_string(input.isGood()) + ", semantic="
                     + std::to_string(parsed.m_semanticContentComplete)
                     + ", rows="
                     + std::to_string(parsed.m_content.m_rows.size())
                     + ", cursor=" + std::to_string(cursorBit(input))
                     + ", expected="
                     + std::to_string(ac1024Frame.tableDataEndBit) + ")");
    }
}

void testTableCadValueDatePayload(TestContext& t) {
    const std::vector<std::uint8_t> expectedRaw{
        0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u};
    const std::string expectedDisplay = "2026-10-22";

    R2007TableContentObjectFrame ac1021Frame;
    const bool ac1021Built = makeR2007TableContentObjectFrame(
        ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 8);
    t.expect(ac1021Built, "AC1021 TABLECONTENT kDate value vector builds");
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
                     && parsed.m_semanticContentComplete && content != nullptr
                     && content->m_value.m_dataType == 8
                     && content->m_value.m_dataSize == expectedRaw.size()
                     && content->m_value.m_rawData == expectedRaw
                     && content->m_value.m_value.type() == DRW_Variant::BINARY
                     && content->m_value.m_valueString == expectedDisplay
                     && content->m_text == expectedDisplay,
                 "AC1021 TABLECONTENT kDate retains the exact Int64 byte payload and display string");
    }

    R2010EmbeddedTableFrame ac1024Frame;
    const bool ac1024Built = makeR2010EmbeddedTableCellStateFlagFrame(
        ac1024Frame, 0, 1, 1, 0, 8);
    t.expect(ac1024Built, "AC1024 TABLE kDate value vector builds");
    if (ac1024Built) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(ac1024Frame.bytes.data(),
                        ac1024Frame.bytes.size(), &codec);
        TableDwgCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, ac1024Frame.handleBits);
        const DRW_TableCell* cell =
            parsed.m_content.m_rows.size() == 1u
                && parsed.m_content.m_rows.front().m_cells.size() == 1u
            ? &parsed.m_content.m_rows.front().m_cells.front() : nullptr;
        const DRW_TableCellContent* content =
            cell != nullptr && cell->m_contents.size() == 1u
                ? &cell->m_contents.front() : nullptr;
        t.expect(read && input.isGood() && parsed.m_hasSemanticContent
                     && parsed.m_semanticContentComplete && content != nullptr
                     && content->m_value.m_dataType == 8
                     && content->m_value.m_dataSize == expectedRaw.size()
                     && content->m_value.m_rawData == expectedRaw
                     && content->m_value.m_value.type() == DRW_Variant::BINARY
                     && content->m_value.m_valueString == expectedDisplay
                     && content->m_text == expectedDisplay
                     && cursorBit(input) == ac1024Frame.tableDataEndBit,
                 "AC1024 TABLE kDate retains the exact payload/display and following-tail boundary");
    }
}

void testTableCadValuePoints(TestContext& t) {
    const std::vector<std::uint8_t> expectedExtra{0xC1u, 0xD2u, 0xE3u};
    for (const std::int32_t dataType : {16, 32}) {
        const int dimensions = dataType == 16 ? 2 : 3;
        const std::string display = dimensions == 2 ? "2D point" : "3D point";
        const auto check = [&](const DRW_CadValue& value,
                               const DRW_TableCellContent* content,
                               bool complete, const std::string& route) {
            const DRW_Coord* point = value.m_value.coord();
            const bool coordinateMatches = point != nullptr
                && point->x == 1.25 && point->y == -2.5
                && point->z == (dimensions == 3 ? 3.75 : 0.0);
            t.expect(complete && content != nullptr
                         && value.m_dataType == dataType
                         && value.m_dataSize
                             == static_cast<std::uint32_t>(dimensions * 8 + 3)
                         && value.m_rawData == expectedExtra
                         && value.m_value.type() == DRW_Variant::COORD
                         && coordinateMatches
                         && value.m_valueString == display
                         && content->m_text == display,
                     route + " TABLE k" + std::to_string(dimensions)
                         + "DPoint retains coordinates, trailing bytes, and display text");
        };

        R2007TableContentObjectFrame ac1021Frame;
        const bool ac1021Built = makeR2007TableContentObjectFrame(
            ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
            DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, dataType);
        t.expect(ac1021Built,
                 "AC1021 TABLECONTENT k" + std::to_string(dimensions)
                     + "DPoint vector builds");
        if (ac1021Built) {
            dwgBuffer input(ac1021Frame.bytes.data(),
                            ac1021Frame.bytes.size());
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
            const bool complete = read && input.isGood()
                && parsed.m_parseComplete && parsed.m_semanticContentComplete;
            check(content != nullptr ? content->m_value : DRW_CadValue(),
                  content, complete, "AC1021");
        }

        R2010EmbeddedTableFrame ac1024Frame;
        const bool ac1024Built = makeR2010EmbeddedTableCellStateFlagFrame(
            ac1024Frame, 0, 1, 1, 0, dataType);
        t.expect(ac1024Built,
                 "AC1024 TABLE k" + std::to_string(dimensions)
                     + "DPoint vector builds");
        if (ac1024Built) {
            DRW_TextCodec codec;
            codec.setVersion(DRW::AC1024, false);
            dwgBuffer input(ac1024Frame.bytes.data(),
                            ac1024Frame.bytes.size(), &codec);
            TableDwgCodecProbe parsed;
            const bool read = parsed.parseDwg(
                DRW::AC1024, &input, ac1024Frame.handleBits);
            const DRW_TableCell* cell =
                parsed.m_content.m_rows.size() == 1u
                    && parsed.m_content.m_rows.front().m_cells.size() == 1u
                ? &parsed.m_content.m_rows.front().m_cells.front() : nullptr;
            const DRW_TableCellContent* content =
                cell != nullptr && cell->m_contents.size() == 1u
                    ? &cell->m_contents.front() : nullptr;
            const bool complete = read && input.isGood()
                && parsed.m_hasSemanticContent
                && parsed.m_semanticContentComplete
                && cursorBit(input) == ac1024Frame.tableDataEndBit;
            check(content != nullptr ? content->m_value : DRW_CadValue(),
                  content, complete, "AC1024");
        }
    }
}

void testTableCadValueObjectId(TestContext& t) {
    const auto checkValue = [&t](const DRW_TableCellContent* content,
                                 bool complete, const std::string& route) {
        t.expect(complete && content != nullptr
                     && content->m_value.m_dataType == 64
                     && content->m_value.m_handle == 0xA721u
                     && content->m_value.m_value.type()
                         == DRW_Variant::INTEGER
                     && content->m_value.m_value.i_val() == 0xA721
                     && content->m_value.m_valueString == "Handle A721"
                     && content->m_text == "Handle A721",
                 route + " TABLE kObjectId retains the soft-pointer handle and display text");
    };

    R2007TableContentObjectFrame ac1021Frame;
    const bool ac1021Built = makeR2007TableContentObjectFrame(
        ac1021Frame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 64,
        DRW::DwgSoftPointer);
    t.expect(ac1021Built, "AC1021 TABLECONTENT kObjectId vector builds");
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
        const bool complete = read && input.isGood() && parsed.m_parseComplete
            && parsed.m_semanticContentComplete;
        checkValue(content, complete, "AC1021");
    }

    R2010EmbeddedTableFrame ac1024Frame;
    const bool ac1024Built = makeR2010EmbeddedTableCellStateFlagFrame(
        ac1024Frame, 0, 1, 1, 0, 64, DRW::DwgSoftPointer);
    t.expect(ac1024Built, "AC1024 TABLE kObjectId vector builds");
    if (ac1024Built) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(ac1024Frame.bytes.data(),
                        ac1024Frame.bytes.size(), &codec);
        TableDwgCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, ac1024Frame.handleBits);
        const DRW_TableCell* cell =
            parsed.m_content.m_rows.size() == 1u
                && parsed.m_content.m_rows.front().m_cells.size() == 1u
            ? &parsed.m_content.m_rows.front().m_cells.front() : nullptr;
        const DRW_TableCellContent* content =
            cell != nullptr && cell->m_contents.size() == 1u
                ? &cell->m_contents.front() : nullptr;
        const bool complete = read && input.isGood()
            && parsed.m_hasSemanticContent
            && parsed.m_semanticContentComplete
            && cursorBit(input) == ac1024Frame.tableDataEndBit;
        checkValue(content, complete, "AC1024");
    }

    R2007TableContentObjectFrame wrongRoleFrame;
    const bool wrongRoleBuilt = makeR2007TableContentObjectFrame(
        wrongRoleFrame, false, 0u, 0xA710u, false, 0u, 0u,
        DRW::DwgHardOwnership, 0, DRW::DwgHardPointer, 64,
        DRW::DwgHardPointer);
    t.expect(wrongRoleBuilt,
             "AC1021 TABLECONTENT wrong-role kObjectId vector builds");
    if (wrongRoleBuilt) {
        dwgBuffer input(wrongRoleFrame.bytes.data(), wrongRoleFrame.bytes.size());
        TableContentObjectCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1021, &input, wrongRoleFrame.handleBits);
        t.expect(!read || !parsed.m_semanticContentComplete,
                 "AC1021 TABLECONTENT rejects a hard pointer in the kObjectId soft-pointer slot");
    }

    R2010EmbeddedTableFrame wrongRole2010Frame;
    const bool wrongRole2010Built = makeR2010EmbeddedTableCellStateFlagFrame(
        wrongRole2010Frame, 0, 1, 1, 0, 64, DRW::DwgHardPointer);
    t.expect(wrongRole2010Built,
             "AC1024 TABLE wrong-role kObjectId vector builds");
    if (wrongRole2010Built) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(wrongRole2010Frame.bytes.data(),
                        wrongRole2010Frame.bytes.size(), &codec);
        TableDwgCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, wrongRole2010Frame.handleBits);
        t.expect(!read || !parsed.m_semanticContentComplete,
                 "AC1024 TABLE rejects a hard pointer in the kObjectId soft-pointer slot");
    }
}
}
