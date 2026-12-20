#line 13638 "tests/dwg_reader_matrix_tests.cpp"
namespace {
bool makeGeneratedR24TableContentObject(
    std::uint32_t handle, bool bodyByteCountCarrier,
    GeneratedTableContentObject& result,
    bool wrongTableStyleRole = false,
    bool includeCellStyleData = false,
    GeneratedTableContentRoleFailure wrongRole =
        GeneratedTableContentRoleFailure::None,
    std::int32_t cellContentType = 1,
    bool includeTableFieldReference = false,
    std::uint32_t tableStyleReference = 0u,
    bool nonNullStyleReferences = false) {
    constexpr DRW::Version version = DRW::AC1032;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), body(&codec), strings(&codec), handles(&codec);

    // Keep table/cell strings in parseTableContent/parseTableCell order. The
    // local controls can add a style-data payload and mutate one handle role;
    // the value-carrier switch remains independent of those variations.
    strings.putVariableText(version, "Generated table");
    strings.putVariableText(version, "");
    body.putBitLong(1); // one column
    strings.putVariableText(version, "Column");
    body.putBitLong(0); // column custom data
    body.putBitLong(0); // column custom item count
    body.putBitLong(1); // no column style payload
    body.putBitShort(0u);
    body.putBitLong(0); // column style ID
    body.putBitDouble(1.0); // column width

    body.putBitLong(1); // one row
    body.putBitLong(1); // one cell
    body.putBitLong(0); // cell flags
    strings.putVariableText(version, ""); // tooltip
    body.putBitLong(0); // cell custom data
    body.putBitLong(0); // cell custom item count
    body.putBitLong(0); // no linked data
    body.putBitLong(1); // one content
    body.putBitLong(cellContentType);
    if (cellContentType == 1) {
        body.putBitLong(0); // value format flags
        body.putBitLong(4); // kString
        if (bodyByteCountCarrier) {
            // UTF-16LE "Body" plus its terminator; the active production
            // parser deliberately does not enable this alternate reading.
            body.putBitLong(10);
            const std::uint8_t bodyString[] = {
                static_cast<std::uint8_t>('B'), 0u,
                static_cast<std::uint8_t>('o'), 0u,
                static_cast<std::uint8_t>('d'), 0u,
                static_cast<std::uint8_t>('y'), 0u, 0u, 0u};
            for (const std::uint8_t byte : bodyString)
                body.putRawChar8(byte);
            strings.putVariableText(version, ""); // detached value slot
        } else {
            strings.putVariableText(version, "Detached");
        }
        body.putBitLong(0); // unit type
        strings.putVariableText(version, ""); // format
        strings.putVariableText(version, bodyByteCountCarrier
            ? "Body" : "Detached");
    }
    body.putBitLong(0); // no attributes
    body.putBitShort(0u); // no content format override
    body.putBitLong(1); // cell-style type
    body.putBitShort(includeCellStyleData ? 1u : 0u);
    if (includeCellStyleData) {
        const auto putByLayerCmc = [&body]() {
            body.putBitShort(0u);
            body.putBitLong(static_cast<std::int32_t>(0xC0000000u));
            body.putRawChar8(0u);
        };
        body.putBitLong(0); // property override flags
        body.putBitLong(0); // merge flags
        putByLayerCmc(); // background color
        body.putBitLong(0); // content layout
        body.putBitLong(0); // content-format property override flags
        body.putBitLong(0); // content-format property flags
        body.putBitLong(0); // value data type
        body.putBitLong(0); // value unit type
        strings.putVariableText(version, "Style format");
        body.putBitDouble(0.0); // rotation
        body.putBitDouble(1.0); // block scale
        body.putBitLong(0); // alignment
        putByLayerCmc(); // content color
        body.putBitDouble(2.5); // text height
        body.putBitShort(0u); // no margin overrides
        body.putBitLong(1); // one border
        body.putBitLong(1); // nonzero edge flags
        body.putBitLong(0x3f); // include all six border property overrides
        body.putBitLong(1); // border type
        putByLayerCmc(); // border color
        body.putBitLong(0); // lineweight
        body.putBitLong(0); // visible
        body.putBitDouble(0.0); // double-line spacing
    }
    body.putBitLong(0); // cell style ID
    body.putBitLong(0); // no cell geometry

    body.putBitLong(0); // row custom data
    body.putBitLong(0); // row custom item count
    body.putBitLong(1); // no row style payload
    body.putBitShort(0u);
    body.putBitLong(0); // row style ID
    body.putBitDouble(1.0); // row height
    body.putBitLong(includeTableFieldReference ? 1 : 0);
    // Number of table-level field references.
    body.putBitLong(1); // no table style payload
    body.putBitShort(0u);
    body.putBitLong(0); // no merged ranges

    object.putObjType(version, 700u);
    dwgHandle ownHandle;
    ownHandle.ref = handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension dictionary
    object.putBit(0u); // no AcDs data
    if (!appendGeneratedBits(object, body))
        return false;
    object.alignToByte();
    result.bodyEndBit = object.bitCount();

    strings.alignToByte();
    if (!strings.data().empty())
        object.putBytes(strings.data().data(), strings.size());
    result.stringDataEndBit = object.bitCount();
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    const std::uint64_t stringBitSize = strings.size() * 8u + 7u;
    if (stringBitSize > std::numeric_limits<std::uint16_t>::max())
        return false;
    object.putRawShort16(static_cast<std::uint16_t>(stringBitSize));
    object.putBit(1u); // bounded R2007+ string stream
    result.stringFooterEndBit = object.bitCount();
    object.alignToByte();
    result.handleStartBit = object.bitCount();

    dwgHandle nullHandle;
    nullHandle.code = DRW::DwgNullReference;
    handles.putHandle(nullHandle); // owner
    if (cellContentType == 2 || cellContentType == 4) {
        dwgHandle contentReference;
        contentReference.code = wrongRole
                == GeneratedTableContentRoleFailure::CellContentReference
            ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        contentReference.size = 2u;
        contentReference.ref = 0xE705u;
        contentReference.ref64 = contentReference.ref;
        handles.putHandle(contentReference); // FIELD or block content
    }
    if (includeCellStyleData) {
        dwgHandle textStyleHandle;
        textStyleHandle.code = wrongRole
                == GeneratedTableContentRoleFailure::ContentTextStyle
            ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        if (nonNullStyleReferences
            || wrongRole == GeneratedTableContentRoleFailure::ContentTextStyle) {
            textStyleHandle.ref = 0xE705u;
            textStyleHandle.ref64 = textStyleHandle.ref;
        }
        handles.putHandle(textStyleHandle); // cell-style content text style
        dwgHandle borderLineTypeHandle;
        borderLineTypeHandle.code = wrongRole
                == GeneratedTableContentRoleFailure::BorderLineType
            ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        if (nonNullStyleReferences
            || wrongRole == GeneratedTableContentRoleFailure::BorderLineType) {
            borderLineTypeHandle.ref = 0xE705u;
            borderLineTypeHandle.ref64 = borderLineTypeHandle.ref;
        }
        handles.putHandle(borderLineTypeHandle); // cell-style border linetype
    }
    if (includeTableFieldReference) {
        dwgHandle fieldReference;
        fieldReference.code = wrongRole
                == GeneratedTableContentRoleFailure::TableFieldReference
            ? DRW::DwgHardPointer : DRW::DwgHardOwnership;
        fieldReference.size = 2u;
        fieldReference.ref = 0xE708u;
        fieldReference.ref64 = fieldReference.ref;
        handles.putHandle(fieldReference); // table-level FIELD list
    }
    dwgHandle tableStyleHandle;
    tableStyleHandle.code = wrongTableStyleRole
        ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
    if (wrongTableStyleRole || tableStyleReference != 0u) {
        tableStyleHandle.ref = wrongTableStyleRole ? 0xE705u : tableStyleReference;
        tableStyleHandle.ref64 = tableStyleHandle.ref;
    }
    handles.putHandle(tableStyleHandle); // final table-style reference
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    result.handleEndBit = result.handleStartBit + result.handleBits;
    if (!handles.data().empty())
        object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    result.objectEndBit = object.bitCount();
    result.payload = object.data();
    return result.bodyEndBit <= result.stringDataEndBit
        && result.stringDataEndBit <= result.stringFooterEndBit
        && result.stringFooterEndBit <= result.handleStartBit
        && result.handleEndBit == result.objectEndBit
        && result.objectEndBit == result.payload.size() * 8u;
}

bool wrapGeneratedR24Object(const GeneratedTableStyleObject& object,
                            std::vector<std::uint8_t>& frameBytes) {
    if (object.payload.empty())
        return false;
    dwgBufferW frame;
    frame.putModularShort(static_cast<std::int32_t>(object.payload.size()));
    frame.putUModularChar(object.handleBits);
    frame.putBytes(object.payload.data(), object.payload.size());
    if (!frame.isGood())
        return false;
    frame.putRawShort16(frame.crc16(0xC0C1u, 0u, frame.size()));
    if (!frame.isGood())
        return false;
    frameBytes = frame.data();
    return true;
}

bool wrapGeneratedR24Object(const GeneratedTableContentObject& object,
                            std::vector<std::uint8_t>& frameBytes) {
    if (object.payload.empty())
        return false;
    dwgBufferW frame;
    frame.putModularShort(static_cast<std::int32_t>(object.payload.size()));
    frame.putUModularChar(object.handleBits);
    frame.putBytes(object.payload.data(), object.payload.size());
    if (!frame.isGood())
        return false;
    frame.putRawShort16(frame.crc16(0xC0C1u, 0u, frame.size()));
    if (!frame.isGood())
        return false;
    frameBytes = frame.data();
    return true;
}

class TestableTableContentObject final : public DRW_TableContentObject {
public:
    using DRW_TableContentObject::parseDwg;
};

class TableContentEncoderProbe final : public DRW_TableContentObject {
public:
    using DRW_TableContentObject::encodeDwg;
};

enum class Ac1021TableContentCountField {
    Column,
    ColumnCustomItem,
    Row,
    RowCustomItem,
    Cell,
    CellContent,
    CellAttribute,
    CellCustomItem,
    MergedRange,
    FieldReference
};

struct GeneratedAc1021TableContentObject {
    std::vector<std::uint8_t> payload;
    std::uint32_t handleBits{0u};
    Ac1021TableContentCountField field{
        Ac1021TableContentCountField::Column};
    std::int32_t declaredCount{0};
    std::uint64_t countStartBit{0u};
    std::uint64_t countEndBit{0u};
    std::uint64_t bodyEndBit{0u};
};

bool makeGeneratedAc1021TableContentObject(
    std::uint32_t handle, Ac1021TableContentCountField field,
    std::int32_t declaredCount,
    GeneratedAc1021TableContentObject& result) {
    constexpr DRW::Version version = DRW::AC1021;
    DRW_TextCodec codec;
    codec.setVersion(version, false);

    TableContentEncoderProbe source;
    source.handle = handle;
    source.m_semanticContentComplete = true;
    source.m_content.m_name = "Generated AC1021 table";
    source.m_content.m_description = "count boundary control";
    DRW_TableColumn column;
    column.m_name = "Column";
    column.m_width = 1.0;
    source.m_content.m_columns.push_back(column);
    DRW_TableCell cell;
    if (field == Ac1021TableContentCountField::CellAttribute) {
        DRW_TableCellContent content;
        content.m_type = 1;
        content.m_value.m_dataType = 4;
        content.m_value.m_value = DRW_Variant(1, UTF8STRING("cell-content"));
        cell.m_contents.push_back(content);
    }
    DRW_TableRow row;
    row.m_height = 1.0;
    row.m_cells.push_back(cell);
    source.m_content.m_rows.push_back(row);
    if (field == Ac1021TableContentCountField::MergedRange) {
        DRW_TableMergedRange range;
        range.m_topRow = 0;
        range.m_leftColumn = 0;
        range.m_bottomRow = 0;
        range.m_rightColumn = 0;
        source.m_content.m_mergedRanges.push_back(range);
    }

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, &strings, &handles)
        || !body.isGood() || !strings.isGood() || !handles.isGood())
        return false;

    dwgBuffer bodyReader(body.data().data(), body.size(), &codec);
    const std::int32_t encodedColumnCount = bodyReader.getBitLong();
    if (!bodyReader.isGood() || encodedColumnCount != 1)
        return false;
    std::uint64_t encodedCountStartBit = 0u;
    std::int32_t encodedCount = encodedColumnCount;
    if (field == Ac1021TableContentCountField::ColumnCustomItem) {
        const std::int32_t customData = bodyReader.getBitLong();
        if (!bodyReader.isGood() || customData != 0)
            return false;
        encodedCountStartBit =
            static_cast<std::uint64_t>(bodyReader.getPosition()) * 8u
            + bodyReader.getBitPos();
        encodedCount = bodyReader.getBitLong();
    } else if (field != Ac1021TableContentCountField::Column) {
        const std::int32_t customData = bodyReader.getBitLong();
        const std::int32_t customItems = bodyReader.getBitLong();
        const std::int32_t overrideStyleType = bodyReader.getBitLong();
        const std::int16_t overrideStyleFlags = bodyReader.getBitShort();
        const std::int32_t styleId = bodyReader.getBitLong();
        const double width = bodyReader.getBitDouble();
        if (!bodyReader.isGood() || customData != 0 || customItems != 0
            || overrideStyleType != 3 || overrideStyleFlags != 0
            || styleId != 0 || width != 1.0)
            return false;
        if (field == Ac1021TableContentCountField::Cell
            || field == Ac1021TableContentCountField::RowCustomItem
            || field == Ac1021TableContentCountField::CellContent
            || field == Ac1021TableContentCountField::CellAttribute
            || field == Ac1021TableContentCountField::CellCustomItem
            || field == Ac1021TableContentCountField::MergedRange
            || field == Ac1021TableContentCountField::FieldReference) {
            if (bodyReader.getBitLong() != 1)
                return false;
        }
        if (field == Ac1021TableContentCountField::CellContent
            || field == Ac1021TableContentCountField::CellAttribute
            || field == Ac1021TableContentCountField::CellCustomItem
            || field == Ac1021TableContentCountField::RowCustomItem
            || field == Ac1021TableContentCountField::MergedRange
            || field == Ac1021TableContentCountField::FieldReference) {
            if (bodyReader.getBitLong() != 1)
                return false;
        }
        if (field == Ac1021TableContentCountField::RowCustomItem) {
            const std::int32_t cellFlags = bodyReader.getBitLong();
            const std::int32_t cellCustomData = bodyReader.getBitLong();
            const std::int32_t cellCustomItems = bodyReader.getBitLong();
            const std::int32_t hasLinkedData = bodyReader.getBitLong();
            const std::int32_t cellContents = bodyReader.getBitLong();
            const std::int32_t cellStyleType = bodyReader.getBitLong();
            const std::int16_t cellStyleFlags = bodyReader.getBitShort();
            const std::int32_t cellStyleId = bodyReader.getBitLong();
            const std::int32_t cellGeometry = bodyReader.getBitLong();
            const std::int32_t rowCustomData = bodyReader.getBitLong();
            if (!bodyReader.isGood() || cellFlags != 0
                || cellCustomData != 0 || cellCustomItems != 0
                || hasLinkedData != 0 || cellContents != 0
                || cellStyleType != 1 || cellStyleFlags != 0
                || cellStyleId != 0 || cellGeometry != 0
                || rowCustomData != 0)
                return false;
        }
        if (field == Ac1021TableContentCountField::MergedRange
            || field == Ac1021TableContentCountField::FieldReference) {
            const std::int32_t cellFlags = bodyReader.getBitLong();
            const std::int32_t cellCustomData = bodyReader.getBitLong();
            const std::int32_t cellCustomItems = bodyReader.getBitLong();
            const std::int32_t hasLinkedData = bodyReader.getBitLong();
            const std::int32_t cellContents = bodyReader.getBitLong();
            const std::int32_t cellStyleType = bodyReader.getBitLong();
            const std::int16_t cellStyleFlags = bodyReader.getBitShort();
            const std::int32_t cellStyleId = bodyReader.getBitLong();
            const std::int32_t cellGeometry = bodyReader.getBitLong();
            const std::int32_t rowCustomData = bodyReader.getBitLong();
            const std::int32_t rowCustomItems = bodyReader.getBitLong();
            const std::int32_t rowStyleType = bodyReader.getBitLong();
            const std::int16_t rowStyleFlags = bodyReader.getBitShort();
            const std::int32_t rowStyleId = bodyReader.getBitLong();
            const double rowHeight = bodyReader.getBitDouble();
            if (!bodyReader.isGood() || cellFlags != 0
                || cellCustomData != 0 || cellCustomItems != 0
                || hasLinkedData != 0 || cellContents != 0
                || cellStyleType != 1 || cellStyleFlags != 0
                || cellStyleId != 0 || cellGeometry != 0
                || rowCustomData != 0 || rowCustomItems != 0
                || rowStyleType != 2 || rowStyleFlags != 0
                || rowStyleId != 0 || rowHeight != 1.0)
                return false;
            if (field == Ac1021TableContentCountField::MergedRange) {
                const std::int32_t fieldReferences = bodyReader.getBitLong();
                const std::int32_t tableStyleType = bodyReader.getBitLong();
                const std::int16_t tableStyleFlags = bodyReader.getBitShort();
                if (!bodyReader.isGood() || fieldReferences != 0
                    || tableStyleType != 4 || tableStyleFlags != 0)
                    return false;
            }
        }
        if (field == Ac1021TableContentCountField::CellContent
            || field == Ac1021TableContentCountField::CellAttribute) {
            const std::int32_t cellFlags = bodyReader.getBitLong();
            const std::int32_t customData = bodyReader.getBitLong();
            const std::int32_t customItems = bodyReader.getBitLong();
            const std::int32_t hasLinkedData = bodyReader.getBitLong();
            if (!bodyReader.isGood() || cellFlags != 0 || customData != 0
                || customItems != 0 || hasLinkedData != 0)
                return false;
        }
        if (field == Ac1021TableContentCountField::CellCustomItem) {
            const std::int32_t cellFlags = bodyReader.getBitLong();
            const std::int32_t customData = bodyReader.getBitLong();
            if (!bodyReader.isGood() || cellFlags != 0 || customData != 0)
                return false;
        }
        if (field == Ac1021TableContentCountField::CellAttribute) {
            const std::int32_t contentCount = bodyReader.getBitLong();
            const std::int32_t contentType = bodyReader.getBitLong();
            const std::int32_t valueFormatFlags = bodyReader.getBitLong();
            const std::int32_t valueDataType = bodyReader.getBitLong();
            const std::int32_t valueUnitType = bodyReader.getBitLong();
            if (!bodyReader.isGood() || contentCount != 1
                || contentType != 1 || valueFormatFlags != 0
                || valueDataType != 4 || valueUnitType != 0)
                return false;
        }
        encodedCountStartBit =
            static_cast<std::uint64_t>(bodyReader.getPosition()) * 8u
            + bodyReader.getBitPos();
        encodedCount = bodyReader.getBitLong();
    }
    const std::int32_t expectedCount =
        field == Ac1021TableContentCountField::CellContent
            || field == Ac1021TableContentCountField::CellAttribute
            || field == Ac1021TableContentCountField::CellCustomItem
            || field == Ac1021TableContentCountField::RowCustomItem
            || field == Ac1021TableContentCountField::ColumnCustomItem
            || field == Ac1021TableContentCountField::FieldReference ? 0 : 1;
    const std::uint64_t encodedCountEndBit =
        static_cast<std::uint64_t>(bodyReader.getPosition()) * 8u
        + bodyReader.getBitPos();
    if (!bodyReader.isGood() || encodedCount != expectedCount
        || encodedCountStartBit > encodedCountEndBit
        || encodedCountEndBit > body.bitCount())
        return false;

    dwgBufferW emittedBody(&codec);
    dwgBuffer prefixReader(body.data().data(), body.size(), &codec);
    for (std::uint64_t bit = 0; bit < encodedCountStartBit; ++bit) {
        emittedBody.putBit(prefixReader.getBit());
        if (!prefixReader.isGood())
            return false;
    }
    emittedBody.putBitLong(declaredCount);
    const std::uint64_t declaredCountEndBit = emittedBody.bitCount();
    for (std::uint64_t bit = encodedCountEndBit;
         bit < body.bitCount(); ++bit) {
        emittedBody.putBit(bodyReader.getBit());
        if (!bodyReader.isGood())
            return false;
    }
    if (!emittedBody.isGood())
        return false;

    dwgBufferW object(&codec);
    object.putObjType(version, 700u);
    const std::size_t sizeBit = object.bitCount();
    object.putRawLong32(0u); // R2007 object-data end, before handle stream.
    dwgHandle ownHandle;
    ownHandle.ref = handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED.
    object.putBitLong(0); // no reactors.
    object.putBit(1u); // no extension dictionary.
    const std::uint64_t bodyStartBit = object.bitCount();
    const std::uint64_t countStartBit = bodyStartBit + encodedCountStartBit;
    if (!appendGeneratedBits(object, emittedBody))
        return false;
    result.bodyEndBit = object.bitCount();
    object.alignToByte();

    strings.alignToByte();
    if (!strings.data().empty())
        object.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0u);
    const std::uint64_t stringBitSize = strings.size() * 8u + 7u;
    if (stringBitSize > std::numeric_limits<std::uint16_t>::max())
        return false;
    object.putRawShort16(static_cast<std::uint16_t>(stringBitSize));
    object.putBit(1u); // bounded R2007+ string stream.
    object.alignToByte();
    object.patchRawLong32AtBit(sizeBit,
        static_cast<std::uint32_t>(object.bitCount()));

    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    result.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    if (!handles.data().empty())
        object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    result.field = field;
    result.declaredCount = declaredCount;
    result.countStartBit = countStartBit;
    result.countEndBit = bodyStartBit + declaredCountEndBit;
    result.payload = object.data();
    return true;
}

void testAc1021TableContentCountSecurity(
    TestContext& t, Ac1021TableContentCountField field,
    std::int32_t maximumCount, const char *countName,
    std::int32_t validCount = 1) {
    constexpr DRW::Version version = DRW::AC1021;
    GeneratedAc1021TableContentObject validObject;
    GeneratedAc1021TableContentObject oversizedObject;
    const bool controlsBuilt = makeGeneratedAc1021TableContentObject(
            0xE710u, field, validCount, validObject)
        && makeGeneratedAc1021TableContentObject(
            0xE710u, field, maximumCount + 1, oversizedObject);
    t.expect(controlsBuilt,
             std::string("ODA-profile AC1021 TABLECONTENT ") + countName
                + "-count vectors build in memory");
    if (!controlsBuilt)
        return;

    const auto sameSuffixAfterCount = [](
        const GeneratedAc1021TableContentObject& left,
        const GeneratedAc1021TableContentObject& right) {
        if (left.countStartBit != right.countStartBit
            || left.countEndBit > left.bodyEndBit
            || right.countEndBit > right.bodyEndBit
            || left.bodyEndBit - left.countEndBit
                != right.bodyEndBit - right.countEndBit)
            return false;
        dwgBuffer a(left.payload.data(), left.payload.size());
        dwgBuffer b(right.payload.data(), right.payload.size());
        const std::uint64_t aStart = left.countEndBit;
        const std::uint64_t bStart = right.countEndBit;
        if (!a.setPosition(aStart / 8u) || !b.setPosition(bStart / 8u))
            return false;
        a.setBitPos(static_cast<std::uint8_t>(aStart % 8u));
        b.setBitPos(static_cast<std::uint8_t>(bStart % 8u));
        const std::uint64_t suffixBits =
            left.bodyEndBit - left.countEndBit;
        for (std::uint64_t bit = 0u; bit < suffixBits; ++bit) {
            if (a.getBit() != b.getBit() || !a.isGood() || !b.isGood())
                return false;
        }
        return true;
    };
    const auto encodedCountMatches = [](
        const GeneratedAc1021TableContentObject& object) {
        dwgBuffer probe(object.payload.data(), object.payload.size());
        if (!probe.setPosition(object.countStartBit / 8u))
            return false;
        probe.setBitPos(static_cast<std::uint8_t>(
            object.countStartBit % 8u));
        return probe.getBitLong() == object.declaredCount
            && probe.isGood();
    };
    const bool countOnlyMutation = validObject.field == field
        && oversizedObject.field == field
        && validObject.declaredCount == validCount
        && oversizedObject.declaredCount == maximumCount + 1
        && encodedCountMatches(validObject)
        && encodedCountMatches(oversizedObject)
        && sameSuffixAfterCount(validObject, oversizedObject);
    t.expect(countOnlyMutation,
             std::string("AC1021 count mutation preserves every TABLECONTENT body bit after the ")
                + countName + " count");
    if (!countOnlyMutation)
        return;

    DRW_TextCodec codec;
    codec.setVersion(version, false);
    TestableTableContentObject parser;
    dwgBuffer validInput(validObject.payload.data(), validObject.payload.size(),
                         &codec);
    const bool positiveControl = parser.parseDwg(
            version, &validInput, validObject.handleBits)
        && parser.m_parseComplete && parser.m_semanticContentComplete
        && parser.m_content.m_columns.size() == 1u
        && parser.m_content.m_rows.size() == 1u
        && parser.m_content.m_rows[0].m_cells.size() == 1u
        && (field != Ac1021TableContentCountField::MergedRange
            || (parser.m_content.m_mergedRanges.size() == 1u
                && parser.m_content.m_mergedRanges[0].m_topRow == 0
                && parser.m_content.m_mergedRanges[0].m_leftColumn == 0
                && parser.m_content.m_mergedRanges[0].m_bottomRow == 0
                && parser.m_content.m_mergedRanges[0].m_rightColumn == 0))
        && (field != Ac1021TableContentCountField::FieldReference
            || parser.m_content.m_fieldHandles.empty())
        && (field != Ac1021TableContentCountField::CellAttribute
            || (parser.m_content.m_rows[0].m_cells[0].m_contents.size() == 1u
                && parser.m_content.m_rows[0].m_cells[0].m_contents[0]
                       .m_value.m_value.type() == DRW_Variant::STRING
                && std::string(parser.m_content.m_rows[0].m_cells[0]
                                   .m_contents[0].m_value.m_value.c_str())
                       == "cell-content"));
    t.expect(positiveControl,
             std::string("valid AC1021 TABLECONTENT ") + countName
                + "-count control parses completely");

    dwgBuffer oversizedInput(oversizedObject.payload.data(),
                             oversizedObject.payload.size(), &codec);
    const bool refusedOversizedCount = !parser.parseDwg(
            version, &oversizedInput, oversizedObject.handleBits)
        && !parser.m_parseComplete && !parser.m_semanticContentComplete
        && parser.m_content.m_columns.empty()
        && parser.m_content.m_rows.empty()
        && parser.m_content.m_fieldHandles.empty();
    t.expect(positiveControl && refusedOversizedCount,
             std::string("AC1021 TABLECONTENT rejects ") + countName
                + " count " + std::to_string(maximumCount + 1)
                + " before retaining repeat data and clears parser state");

    dwgBuffer correctedRetry(validObject.payload.data(),
                              validObject.payload.size(), &codec);
    const bool retried = refusedOversizedCount && parser.parseDwg(
            version, &correctedRetry, validObject.handleBits)
        && parser.m_parseComplete && parser.m_semanticContentComplete
        && parser.m_content.m_columns.size() == 1u
        && parser.m_content.m_rows.size() == 1u
        && parser.m_content.m_rows[0].m_cells.size() == 1u
        && (field != Ac1021TableContentCountField::MergedRange
            || parser.m_content.m_mergedRanges.size() == 1u)
        && (field != Ac1021TableContentCountField::FieldReference
            || parser.m_content.m_fieldHandles.empty());
    t.expect(retried,
             std::string("corrected AC1021 TABLECONTENT ") + countName
                + " count succeeds on the same parser instance");
}

void testAc1021TableContentColumnCountSecurity(TestContext& t) {
    testAc1021TableContentCountSecurity(
        t, Ac1021TableContentCountField::Column, 1000, "column");
}

void testAc1021TableContentColumnCustomItemCountSecurity(TestContext& t) {
    testAc1021TableContentCountSecurity(
        t, Ac1021TableContentCountField::ColumnCustomItem, 100000,
        "column-custom-item", 0);
}

void testAc1021TableContentRowCountSecurity(TestContext& t) {
    testAc1021TableContentCountSecurity(
        t, Ac1021TableContentCountField::Row, 10000, "row");
}

void testAc1021TableContentRowCustomItemCountSecurity(TestContext& t) {
    testAc1021TableContentCountSecurity(
        t, Ac1021TableContentCountField::RowCustomItem, 100000,
        "row-custom-item", 0);
}

void testAc1021TableContentMergedRangeCountSecurity(TestContext& t) {
    testAc1021TableContentCountSecurity(
        t, Ac1021TableContentCountField::MergedRange, 100000,
        "merged-range");
}

void testAc1021TableContentFieldReferenceCountSecurity(TestContext& t) {
    testAc1021TableContentCountSecurity(
        t, Ac1021TableContentCountField::FieldReference, 100000,
        "field-reference", 0);
}

void testAc1021TableContentCellCountSecurity(TestContext& t) {
    testAc1021TableContentCountSecurity(
        t, Ac1021TableContentCountField::Cell, 1000, "cell");
}

void testAc1021TableContentCellContentCountSecurity(TestContext& t) {
    testAc1021TableContentCountSecurity(
        t, Ac1021TableContentCountField::CellContent, 100000,
        "cell-content", 0);
}

void testAc1021TableContentCellAttributeCountSecurity(TestContext& t) {
    testAc1021TableContentCountSecurity(
        t, Ac1021TableContentCountField::CellAttribute, 10000,
        "cell-attribute", 0);
}

void testAc1021TableContentCellCustomItemCountSecurity(TestContext& t) {
    testAc1021TableContentCountSecurity(
        t, Ac1021TableContentCountField::CellCustomItem, 100000,
        "cell-custom-item", 0);
}

class TableStyleDispatchReader final : public dwgReader32 {
public:
    explicit TableStyleDispatchReader(std::vector<std::uint8_t>& bytes)
        : dwgReader32(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
                      nullptr) {
        version = DRW::AC1032;
        decoder.setVersion(version, false);
        auto tableStyleClass = std::make_unique<DRW_Class>();
        tableStyleClass->classNum = DRW_TableStyle::kDwgClassNum;
        tableStyleClass->recName = "TABLESTYLE";
        tableStyleClass->className = "AcDbTableStyle";
        tableStyleClass->entityFlag = 0;
        if (classesmap.emplace(tableStyleClass->classNum,
                               tableStyleClass.get()).second)
            tableStyleClass.release();
    }

    bool readObjects(
        std::vector<std::uint8_t>& bytes,
        const std::vector<std::tuple<std::uint32_t, std::uint32_t,
                                     std::uint64_t>>& frames,
        DRW_Interface& sink) {
        objObjectMap.clear();
        for (const auto& frame : frames) {
            const auto handle = std::get<0>(frame);
            const auto offset = std::get<1>(frame);
            const auto ordinal = std::get<2>(frame);
            if (!objObjectMap.emplace(
                    handle, objHandle(0u, handle, offset, ordinal)).second)
                return false;
        }
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        return dwgReader::readDwgObjects(sink, &input);
    }

    std::size_t objectParseFailures() const { return m_objectParseFailures; }

};

class TableStyleDispatchSink final : public dx_iface {
public:
    TableStyleDispatchSink() {
        cData = &data;
        currentBlock = data.mBlock;
    }
    void addTableStyle(const DRW_TableStyle& object) override {
        handles.push_back(object.handle);
    }

    dx_data data;
    std::vector<std::uint32_t> handles;
};

void testTableStyleMalformedCountDoesNotBlockFollowingObject(TestContext& t) {
    GeneratedTableStyleObject malformedObject, sentinelObject;
    std::vector<std::uint8_t> malformedFrame, sentinelFrame;
    const bool malformedBuilt = makeGeneratedR24TableStyleObject(
        0xA100u, 1, malformedObject)
        && wrapGeneratedR24Object(malformedObject, malformedFrame);
    const bool sentinelBuilt = makeGeneratedR24TableStyleObject(
        0xA101u, 0, sentinelObject)
        && wrapGeneratedR24Object(sentinelObject, sentinelFrame);
    t.expect(malformedBuilt && sentinelBuilt,
             "generated R24 TABLESTYLE frames build without persistent fixtures");
    if (!malformedBuilt || !sentinelBuilt)
        return;

    const std::uint32_t sentinelOffset =
        static_cast<std::uint32_t>(malformedFrame.size());
    std::vector<std::uint8_t> bytes = malformedFrame;
    bytes.insert(bytes.end(), sentinelFrame.begin(), sentinelFrame.end());
    TableStyleDispatchReader reader(bytes);
    TableStyleDispatchSink sink;
    // Both frames resolve to the same custom class. Give the malformed frame
    // the earlier dispatch ordinal so the later byte-range sentinel is read
    // after its record-level parse refusal.
    const bool read = reader.readObjects(bytes,
        {{0xA101u, sentinelOffset, 0u}, {0xA100u, 0u, 1u}}, sink);
    t.expect(read && reader.objectParseFailures() == 1u
                 && sink.handles == std::vector<std::uint32_t>{0xA101u},
             "malformed TABLESTYLE count is refused before callback and the following OBJECT still publishes");

    // The body differs only in the declared count: an empty sequence is a
    // parser boundary control (ODA says that the usual count should be 3).
    // It proves the malformed frame reached the repeat rather than failing an
    // unrelated common-object or TABLESTYLE-specific handle role first.
    GeneratedTableStyleObject correctedObject;
    std::vector<std::uint8_t> correctedFrame;
    const bool correctedBuilt = makeGeneratedR24TableStyleObject(
        0xA100u, 0, correctedObject)
        && wrapGeneratedR24Object(correctedObject, correctedFrame);
    t.expect(correctedBuilt, "corrected generated TABLESTYLE frame builds");
    if (!correctedBuilt)
        return;
    const auto runControl = [&](const std::vector<std::uint8_t>& first,
                                bool expectedRead, std::size_t expectedFailures,
                                const std::vector<std::uint32_t>& expectedHandles,
                                const char* label) {
        const auto offset = static_cast<std::uint32_t>(first.size());
        std::vector<std::uint8_t> combined = first;
        combined.insert(combined.end(), sentinelFrame.begin(), sentinelFrame.end());
        TableStyleDispatchReader controlReader(combined);
        TableStyleDispatchSink controlSink;
        const bool controlRead = controlReader.readObjects(combined,
            {{0xA101u, offset, 0u}, {0xA100u, 0u, 1u}}, controlSink);
        t.expect(controlRead == expectedRead
                     && controlReader.objectParseFailures() == expectedFailures
                     && controlSink.handles == expectedHandles, label);
    };
    runControl(correctedFrame, true, 0u, {0xA100u, 0xA101u},
               "corrected count publishes both TABLESTYLE objects in order");

    GeneratedTableStyleObject badSubtypeRoleObject, badParentRoleObject;
    std::vector<std::uint8_t> badSubtypeRoleFrame, badParentRoleFrame;
    const bool rolesBuilt = makeGeneratedR24TableStyleObject(
        0xA100u, 0, badSubtypeRoleObject, DRW::DwgSoftPointer,
        DRW::DwgHardPointer)
        && wrapGeneratedR24Object(badSubtypeRoleObject, badSubtypeRoleFrame)
        && makeGeneratedR24TableStyleObject(
            0xA100u, 0, badParentRoleObject, DRW::DwgHardOwnership,
            DRW::DwgHardOwnership)
        && wrapGeneratedR24Object(badParentRoleObject, badParentRoleFrame);
    t.expect(rolesBuilt, "wrong-role TABLESTYLE controls build");
    if (!rolesBuilt)
        return;
    runControl(badSubtypeRoleFrame, true, 1u, {0xA101u},
               "wrong TABLESTYLE-specific owner role is a record failure");
    runControl(badParentRoleFrame, true, 1u, {0xA101u},
               "wrong common-parent role is a record failure and preserves following-frame delivery");
}

class PersistentManagerDispatchReader final : public dwgReader21 {
public:
    PersistentManagerDispatchReader(std::vector<std::uint8_t>& bytes,
                                    DRW::Version fileVersion,
                                    std::uint16_t classNumber)
        : dwgReader21(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()), nullptr) {
        version = fileVersion;
        decoder.setVersion(version, false);
        auto definition = std::make_unique<DRW_Class>();
        definition->classNum = classNumber;
        definition->recName = "ACDBPERSSUBENTMANAGER";
        definition->className = "AcDbPersSubentManager";
        definition->entityFlag = 0;
        if (classesmap.emplace(classNumber, definition.get()).second)
            definition.release();
    }

    void addTableContentClass(std::uint16_t classNumber) {
        auto definition = std::make_unique<DRW_Class>();
        definition->classNum = classNumber;
        definition->recName = "TABLECONTENT";
        definition->className = "AcDbTableContent";
        definition->entityFlag = 0;
        if (classesmap.emplace(classNumber, definition.get()).second)
            definition.release();
    }

    void addClass(std::uint16_t classNumber, const char* recordName,
                  const char* className) {
        auto definition = std::make_unique<DRW_Class>();
        definition->classNum = classNumber;
        definition->recName = recordName;
        definition->className = className;
        definition->entityFlag = 0;
        if (classesmap.emplace(classNumber, definition.get()).second)
            definition.release();
    }

    bool readObjects(std::vector<std::uint8_t>& bytes,
                     std::uint32_t firstHandle, std::uint32_t nextOffset,
                     std::uint32_t nextHandle, DRW_Interface& sink) {
        objObjectMap.emplace(firstHandle, objHandle(0u, firstHandle, 0u, 1u));
        objObjectMap.emplace(nextHandle, objHandle(0u, nextHandle, nextOffset, 0u));
        // This is an OBJECTS-only harness, so seed the same source identities
        // that the production HANDLE-map reader normally freezes. Without
        // coverage enabled the publication callback is intentionally omitted.
        for (auto& item : objObjectMap) {
            item.second.sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
            DRW_DwgFrameCoverageEntry entry;
            entry.m_handle = item.second.handle;
            entry.m_sourceOffset = item.second.loc;
            entry.m_sourceMapOrdinal = item.second.sourceOrdinal;
            entry.m_sourceOffsetSpace = item.second.sourceOffsetSpace;
            m_dwgSourceFrameIndexes.emplace(entry.m_handle, m_dwgSourceFrameLedger.size());
            m_dwgSourceFrameLedger.push_back(entry);
        }
        m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::InProgress;
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        return dwgReader::readDwgObjects(sink, &input);
    }

    std::size_t objectFailures() const { return m_objectParseFailures; }
    std::size_t skippedObjectCount(const char* record) const {
        const auto item = m_skippedUnsupportedObjects.find(record);
        return item == m_skippedUnsupportedObjects.end() ? 0u : item->second;
    }
};

class PersistentManagerDispatchSink final : public dx_iface {
public:
    explicit PersistentManagerDispatchSink(bool forwardToAdapter = false)
        : forward(forwardToAdapter) { cData = &data; currentBlock = data.mBlock; }
    void addAssociativeObject(const DRW_AssociativeObject& object) override {
        typed.push_back(object);
        if (forward)
            dx_iface::addAssociativeObject(object);
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& object) override {
        raw.push_back(object);
        if (forward)
            dx_iface::addUnsupportedObject(object);
    }
    void addTableContent(const DRW_TableContentObject& object) override {
        tableContent.push_back(object);
        if (forward)
            dx_iface::addTableContent(object);
    }
    void addTableGeometry(const DRW_TableGeometry& object) override {
        tableGeometry.push_back(object);
        if (forward)
            dx_iface::addTableGeometry(object);
    }
    void addDataTable(const DRW_DataTable& object) override {
        dataTables.push_back(object);
        if (forward)
            dx_iface::addDataTable(object);
    }
    void addRenderSettings(const DRW_RenderSettings& object) override {
        renderSettings.push_back(object);
        if (forward)
            dx_iface::addRenderSettings(object);
    }
    void addAcShHistoryObject(const DRW_AcShHistoryObject& object) override {
        history.push_back(object);
        if (forward)
            dx_iface::addAcShHistoryObject(object);
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& publication) override {
        publications.push_back(publication);
        if (forward)
            dx_iface::addDwgFramePublication(publication);
    }
    dx_data data;
    std::vector<DRW_AssociativeObject> typed;
    std::vector<DRW_UnsupportedObject> raw;
    std::vector<DRW_TableContentObject> tableContent;
    std::vector<DRW_TableGeometry> tableGeometry;
    std::vector<DRW_DataTable> dataTables;
    std::vector<DRW_RenderSettings> renderSettings;
    std::vector<DRW_AcShHistoryObject> history;
    std::vector<DRW_DwgFramePublication> publications;
private:
    bool forward;
};

class GeneratedObjectDispatchReader final : public dwgReader24 {
public:
    GeneratedObjectDispatchReader(std::vector<std::uint8_t>& bytes, DRW::Version v)
        : dwgReader24(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()), nullptr) {
        version = v; decoder.setVersion(v, false);
    }
    void addBackgroundClass(std::uint16_t ordinal, const char* name) {
        auto definition = std::make_unique<DRW_Class>();
        definition->classNum = ordinal;
        definition->recName = "GRADIENT_BACKGROUND";
        definition->className = name;
        definition->entityFlag = 0;
        if (classesmap.emplace(ordinal, definition.get()).second) definition.release();
    }
    void addIdBufferClass() {
        auto definition = std::make_unique<DRW_Class>();
        definition->classNum = 500u; definition->recName = "IDBUFFER";
        definition->className = "AcDbIdBuffer"; definition->entityFlag = 0;
        if (classesmap.emplace(500u, definition.get()).second) definition.release();
    }
    void addLayerIndexClass() {
        auto definition = std::make_unique<DRW_Class>();
        definition->classNum = 501u; definition->recName = "LAYER_INDEX";
        definition->className = "AcDbLayerIndex"; definition->entityFlag = 0;
        if (classesmap.emplace(501u, definition.get()).second) definition.release();
    }
    bool readPair(std::vector<std::uint8_t>& bytes, std::uint32_t next,
                  DRW_Interface& sink) {
        objObjectMap.clear(); m_dwgSourceFrameIndexes.clear(); m_dwgSourceFrameLedger.clear();
        m_objectParseFailures = 0u; m_skippedUnsupportedObjects.clear();
        for (std::uint32_t index = 0; index < 2u; ++index) {
            const std::uint32_t handle = 0xA650u + index;
            objHandle entry(0u, handle, index ? next : 0u, index);
            entry.sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
            objObjectMap.emplace(handle, entry);
            DRW_DwgFrameCoverageEntry coverage;
            coverage.m_handle = handle; coverage.m_sourceOffset = entry.loc;
            coverage.m_sourceMapOrdinal = index; coverage.m_sourceOffsetSpace = entry.sourceOffsetSpace;
            m_dwgSourceFrameIndexes.emplace(handle, m_dwgSourceFrameLedger.size());
            m_dwgSourceFrameLedger.push_back(coverage);
        }
        m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::InProgress;
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        return dwgReader::readDwgObjects(sink, &input);
    }
    std::size_t failures() const { return m_objectParseFailures; }
    std::size_t skipped() const {
        const auto it = m_skippedUnsupportedObjects.find("GROUP");
        return it == m_skippedUnsupportedObjects.end() ? 0u : it->second;
    }
    std::size_t skippedIdBuffer() const {
        const auto it = m_skippedUnsupportedObjects.find("IDBUFFER");
        return it == m_skippedUnsupportedObjects.end() ? 0u : it->second;
    }
    std::size_t skippedLayerIndex() const {
        const auto it = m_skippedUnsupportedObjects.find("LAYER_INDEX");
        return it == m_skippedUnsupportedObjects.end() ? 0u : it->second;
    }
    const std::vector<DRW_DwgFrameCoverageEntry>& coverage() const { return m_dwgSourceFrameLedger; }
};

class GeneratedObjectDispatchSink final : public dx_iface {
public:
    void addBackground(const DRW_Background& value) override { backgrounds.emplace(value.handle, value); }
    std::map<std::uint32_t, DRW_Background> backgrounds;
    void addGroup(const DRW_Group& value) override { groups.push_back(value.handle); }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        raw.push_back(value.m_handle); rawRecords.push_back(value);
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override { publications.push_back(value); }
    void addDwgGroupMembership(const DRW_DwgGroupMembership& value) override { memberships.push_back(value.m_groupHandle); }
    void addIDBuffer(const DRW_IDBuffer& value) override {
        idBuffers.push_back(value.objIds);
        for (const auto& item : value.extData)
            if (item && item->code() == 1001 && item->c_str()) appIds.emplace_back(item->c_str());
    }
    void addLayerIndex(const DRW_LayerIndex& value) override {
        layerIndexes.push_back(value.entries);
        for (const auto& item : value.extData)
            if (item && item->code() == 1001 && item->c_str()) appIds.emplace_back(item->c_str());
    }
    std::vector<std::uint32_t> groups, raw, memberships;
    std::vector<std::vector<std::uint32_t>> idBuffers;
    std::vector<std::vector<DRW_LayerIndexEntry>> layerIndexes;
    std::vector<std::string> appIds;
    std::vector<DRW_UnsupportedObject> rawRecords;
    std::vector<DRW_DwgFramePublication> publications;
};

void testBackgroundClassDispatch(TestContext& t) {
    DRW_Header header;
    dwgWriter32 writer(nullptr, &header);
    DRW_Background bg;
    bg.handle = 0xA650u;
    bg.parentHandle = 0xA601u;
    bg.m_kind = DRW_Background::GroundPlane;
    bg.m_classVersion = 1;
    bg.m_colorSkyZenith = bg.m_colorSkyHorizon = bg.m_colorNear = static_cast<int>(0xC2010203u);
    bg.m_colorUndergroundHorizon = bg.m_colorUndergroundAzimuth = bg.m_colorFar = static_cast<int>(0xC2040506u);
    DRW::DwgObjectFrameReceipt ground, gradient;
    const bool first = writer.writeBackground(bg) && writer.getLastDwgObjectFrame(ground);
    const auto next = static_cast<std::uint32_t>(writer.buffer().size());
    bg.handle++;
    bg.m_kind = DRW_Background::Gradient;
    bg.m_colorTop = bg.m_colorMiddle = bg.m_colorBottom = bg.m_colorNear;
    bg.m_rotation = 0.25;
    const bool second = writer.writeBackground(bg) && writer.getLastDwgObjectFrame(gradient);
    auto bytes = writer.buffer();
    GeneratedObjectDispatchReader reader(bytes, DRW::AC1032);
    reader.addBackgroundClass(ground.classNumber, "AcDbGroundPlaneBackground");
    reader.addBackgroundClass(gradient.classNumber, "AcDbGradientBackground");
    GeneratedObjectDispatchSink sink;
    const auto& objects = sink.backgrounds;
    t.expect(first && second && reader.readPair(bytes, next, sink) && objects.size() == 2u
        && reader.failures() == 0u && objects.count(0xA650u) && objects.count(0xA651u)
        && objects.at(0xA650u).m_kind == DRW_Background::GroundPlane
        && objects.at(0xA650u).m_colorFar == bg.m_colorFar
        && objects.at(0xA651u).m_kind == DRW_Background::Gradient
        && objects.at(0xA651u).m_rotation == bg.m_rotation,
        "AC1032 GRADIENT_BACKGROUND identifies both ground plane and gradient by native class");
}

bool makeGroupRoleDispatchFrame(DRW::Version version, std::uint32_t self,
                                std::uint8_t role, bool truncated,
                                std::vector<std::uint8_t>& result,
                                bool prependMember = false) {
    DRW_TextCodec codec; codec.setVersion(version, false);
    dwgBufferW body(&codec), handles(&codec), strings(&codec), frame(&codec);
    body.putObjType(version, 72u); const auto sizeBit = body.bitCount();
    if (version < DRW::AC1024) body.putRawLong32(0u);
    body.putFixedHandle(0u, 2u, self); body.putBitShort(0u); body.putBitLong(0);
    if (version >= DRW::AC1018) body.putBit(1u);
    if (version > DRW::AC1024) body.putBit(0u);
    if (version <= DRW::AC1018) body.putBitShort(0u);
    body.putBitShort(0u); body.putBitShort(1u); body.putBitLong(prependMember ? 2 : 1);
    handles.putFixedHandle(DRW::DwgSoftPointer, 1u, 0xCu);
    if (version == DRW::AC1015) handles.putFixedHandle(DRW::DwgHardOwnership, 0u, 0u);
    if (prependMember) handles.putFixedHandle(DRW::DwgHardPointer, 2u, 0x501u);
    if (truncated) { handles.putRawChar8(static_cast<std::uint8_t>((role << 4u) | 2u)); handles.putRawChar8(5u); }
    else handles.putFixedHandle(role, 2u, 0x500u);
    if (version > DRW::AC1018) {
        strings.putBitShort(0u); strings.alignToByte();
        const auto padding = (7u - (body.bitCount() & 7u)) & 7u;
        body.putBytes(strings.data().data(), strings.size());
        for (std::uint64_t bit = 0; bit < padding; ++bit) body.putBit(0u);
        body.putRawShort16(static_cast<std::uint16_t>(strings.bitCount() + padding)); body.putBit(1u);
    }
    const auto handleStart = body.bitCount();
    if (version < DRW::AC1024) body.patchRawLong32AtBit(sizeBit, static_cast<std::uint32_t>(handleStart));
    body.putBytes(handles.data().data(), handles.size()); body.alignToByte();
    const auto handleBits = static_cast<std::uint32_t>(body.bitCount() - handleStart);
    frame.putModularShort(static_cast<std::int32_t>(body.size()));
    if (version > DRW::AC1021) frame.putUModularChar(handleBits);
    frame.putBytes(body.data().data(), body.size());
    frame.putRawShort16(frame.crc16(0xC0C1u, 0u, frame.size()));
    result = frame.data(); return body.isGood() && handles.isGood() && frame.isGood();
}

void testGroupMemberRoleDispatch(TestContext& t) {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        std::vector<std::uint8_t> good, sentinel;
        const bool built = makeGroupRoleDispatchFrame(version, 0xA650u, 5u, false, good)
            && makeGroupRoleDispatchFrame(version, 0xA651u, 5u, false, sentinel);
        t.expect(built, "GROUP dispatch controls build"); if (!built) continue;
        GeneratedObjectDispatchReader reader(good, version);
        const auto run = [&](const std::vector<std::uint8_t>& first, GeneratedObjectDispatchSink& sink) {
            auto bytes = first; const auto next = static_cast<std::uint32_t>(bytes.size());
            bytes.insert(bytes.end(), sentinel.begin(), sentinel.end());
            return reader.readPair(bytes, next, sink);
        };
        for (const std::uint8_t role : {2u, 3u, 4u}) {
            std::vector<std::uint8_t> wrong;
            const bool made = makeGroupRoleDispatchFrame(version, 0xA650u, role, false, wrong);
            GeneratedObjectDispatchSink sink;
            const bool read = made && run(wrong, sink);
            t.expect(read && reader.failures() == 0u && reader.skipped() == 1u
                         && sink.groups == std::vector<std::uint32_t>{0xA651u}
                         && sink.raw == std::vector<std::uint32_t>({0xA650u, 0xA651u})
                         && sink.memberships == std::vector<std::uint32_t>{0xA651u}
                         && sink.publications.size() == 2u
                         && sink.publications[0].m_carrier == DRW_DwgFramePublication::Carrier::Raw
                         && reader.coverage().size() == 2u
                         && reader.coverage()[0].m_disposition == DRW_DwgFrameDisposition::Published,
                     "GROUP wrong member role publishes only raw and the following object");
            GeneratedObjectDispatchSink retry;
            t.expect(run(good, retry) && reader.failures() == 0u && reader.skipped() == 0u
                         && retry.groups == std::vector<std::uint32_t>({0xA650u, 0xA651u})
                         && retry.memberships == retry.groups,
                     "GROUP corrected same-reader retry publishes typed membership");
        }
        std::vector<std::uint8_t> lateWrong;
        const bool lateBuilt = makeGroupRoleDispatchFrame(version, 0xA650u, 4u,
                                                            false, lateWrong, true);
        GeneratedObjectDispatchSink lateSink;
        t.expect(lateBuilt && run(lateWrong, lateSink) && reader.failures() == 0u
                     && reader.skipped() == 1u
                     && lateSink.groups == std::vector<std::uint32_t>{0xA651u}
                     && lateSink.memberships == lateSink.groups,
                 "GROUP wrong later member never publishes the earlier valid member");
        std::vector<std::uint8_t> broken;
        const bool made = makeGroupRoleDispatchFrame(version, 0xA650u, 5u, true, broken);
        GeneratedObjectDispatchSink sink;
        t.expect(made && run(broken, sink) && reader.failures() == 1u
                     && sink.groups == std::vector<std::uint32_t>{0xA651u}
                     && sink.raw == std::vector<std::uint32_t>{0xA651u},
                 "truncated GROUP fails structurally while the following object is delivered");
        GeneratedObjectDispatchSink retry;
        t.expect(run(good, retry) && reader.failures() == 0u
                     && retry.groups == std::vector<std::uint32_t>({0xA650u, 0xA651u}),
                 "GROUP truncated-frame retry delivers both corrected objects");
    }
}

bool makeIdBufferDispatchFrame(DRW::Version version, std::uint8_t role,
                               std::uint8_t width, std::uint64_t target,
                               bool truncated, std::vector<std::uint8_t>& result,
                               bool withEed = false, bool prependId = false) {
    DRW_TextCodec codec; codec.setVersion(version, false);
    dwgBufferW body(&codec), handles(&codec), frame(&codec);
    body.putObjType(version, 500u); const auto sizeBit = body.bitCount();
    if (version < DRW::AC1024) body.putRawLong32(0u);
    body.putFixedHandle(0u, 2u, 0xA650u);
    if (withEed) {
        DRW_Variant app(1001, std::string("APP")), value(1000, std::string("VALUE"));
        const std::vector<DRW_Variant*> values{&app, &value};
        const std::vector<DRW_Entity::PendingHandleRef> appRefs{{0u, 0x42u, 0u, false}};
        if (!DRW_Entity::encodeDwgEed(version, values, appRefs, {}, 30u, body)) return false;
    } else body.putBitShort(0u);
    body.putBitLong(0);
    if (version >= DRW::AC1018) body.putBit(1u);
    if (version > DRW::AC1024) body.putBit(0u);
    body.putRawChar8(0u); body.putBitLong(prependId ? 2 : 1);
    if (version > DRW::AC1018) {
        while (((body.bitCount() + 1u) & 7u) != 0u) body.putBit(0u);
        body.putBit(0u); // no detached strings
    }
    const auto handleStart = body.bitCount();
    if (version < DRW::AC1024) body.patchRawLong32AtBit(sizeBit, static_cast<std::uint32_t>(handleStart));
    handles.putFixedHandle(DRW::DwgSoftPointer, 1u, 0xCu);
    if (version == DRW::AC1015) handles.putFixedHandle(DRW::DwgHardOwnership, 0u, 0u);
    if (prependId) handles.putFixedHandle(DRW::DwgSoftPointer, 2u, 0x456u);
    if (truncated) { handles.putRawChar8(static_cast<std::uint8_t>((role << 4u) | 2u)); handles.putRawChar8(1u); }
    else handles.putFixedHandle(role, width, target);
    body.putBytes(handles.data().data(), handles.size()); body.alignToByte();
    const auto handleBits = static_cast<std::uint32_t>(body.bitCount() - handleStart);
    frame.putModularShort(static_cast<std::int32_t>(body.size()));
    if (version > DRW::AC1021) frame.putUModularChar(handleBits);
    frame.putBytes(body.data().data(), body.size());
    frame.putRawShort16(frame.crc16(0xC0C1u, 0u, frame.size()));
    result = frame.data(); return body.isGood() && handles.isGood() && frame.isGood();
}

class IdBufferDirectProbe final : public DRW_IDBuffer {
public:
    using DRW_IDBuffer::parseDwg;
};

void testIdBufferReferenceDispatch(TestContext& t) {
    struct Item { std::uint8_t role, width; std::uint64_t value; bool typed; };
    const std::array<Item, 14> items{{
        {4u, 2u, 0x123u, true}, {0u, 0u, 0u, true}, {4u, 0u, 0u, true},
        {4u, 4u, UINT64_C(0xffffffff), true}, {4u, 8u, 0x123u, true},
        {2u, 2u, 0x123u, false}, {3u, 2u, 0x123u, false}, {5u, 2u, 0x123u, false},
        {6u, 0u, 0u, false}, {8u, 0u, 0u, false},
        {10u, 1u, 1u, false}, {12u, 1u, 1u, false},
        {4u, 5u, UINT64_C(0x100000123), false}, {4u, 5u, UINT64_C(0x100000000), false}}};
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        std::vector<std::uint8_t> good, sentinel;
        const bool built = makeIdBufferDispatchFrame(version, 4u, 2u, 0x123u, false, good)
            && makeGroupRoleDispatchFrame(version, 0xA651u, 5u, false, sentinel);
        t.expect(built, "IDBUFFER dispatch controls build"); if (!built) continue;
        GeneratedObjectDispatchReader reader(good, version); reader.addIdBufferClass();
        const auto run = [&](const std::vector<std::uint8_t>& first, GeneratedObjectDispatchSink& sink) {
            auto bytes = first; const auto next = static_cast<std::uint32_t>(bytes.size());
            bytes.insert(bytes.end(), sentinel.begin(), sentinel.end());
            return reader.readPair(bytes, next, sink);
        };
        IdBufferDirectProbe direct;
        for (const Item& item : items) {
            std::vector<std::uint8_t> current;
            const bool made = makeIdBufferDispatchFrame(version, item.role, item.width,
                                                         item.value, false, current);
            GeneratedObjectDispatchSink sink;
            const bool read = made && run(current, sink);
            const auto publication = std::find_if(sink.publications.begin(), sink.publications.end(),
                [](const DRW_DwgFramePublication& value) { return value.m_handle == 0xA650u; });
            const bool observed = read && reader.failures() == 0u && reader.skippedIdBuffer() == (item.typed ? 0u : 1u)
                         && sink.idBuffers.size() == (item.typed ? 1u : 0u)
                         && (!item.typed || sink.idBuffers[0] == std::vector<std::uint32_t>{static_cast<std::uint32_t>(item.value)})
                         && sink.groups == std::vector<std::uint32_t>{0xA651u}
                         && sink.raw.size() == 2u && std::count(sink.raw.begin(), sink.raw.end(), 0xA650u) == 1
                         && std::count(sink.raw.begin(), sink.raw.end(), 0xA651u) == 1
                         && sink.publications.size() == 2u
                         && publication != sink.publications.end()
                         && publication->m_carrier == (item.typed ? DRW_DwgFramePublication::Carrier::TypedAndRaw
                                                                 : DRW_DwgFramePublication::Carrier::Raw);
            if (!observed)
                std::cerr << "IDBUFFER dispatch v=" << int(version) << " role=" << int(item.role)
                          << " width=" << int(item.width) << " read=" << read << " failures=" << reader.failures()
                          << " skipped=" << reader.skippedIdBuffer() << " ids=" << sink.idBuffers.size()
                          << " groups=" << sink.groups.size() << " raw=" << sink.raw.size()
                          << " pubs=" << sink.publications.size() << '\n';
            t.expect(observed,
                     "IDBUFFER only publishes representable soft references as typed IDs");
            DwgObjectFrame object; dwgBuffer envelope(current.data(), current.size());
            const bool framed = made && object.readAt(envelope, version, 0u);
            dwgBuffer payload(object.body().data(), object.body().size());
            const bool parsed = framed && direct.parseDwg(version, &payload, object.bodyBitSize());
            t.expect(parsed == item.typed && (item.typed || (!payload.isGood() && direct.objIds.empty())),
                     "direct IDBUFFER parser refuses unrepresentable references without aliases");
            GeneratedObjectDispatchSink retry;
            t.expect(run(good, retry) && reader.failures() == 0u && reader.skippedIdBuffer() == 0u
                         && retry.idBuffers == std::vector<std::vector<std::uint32_t>>{{0x123u}},
                     "IDBUFFER corrected same-reader retry restores typed delivery");
        }
        if (version == DRW::AC1018 || version == DRW::AC1021) {
            std::vector<std::uint8_t> typedEed, rawEed;
            const bool eedBuilt = makeIdBufferDispatchFrame(version, 4u, 2u, 0x123u, false, typedEed, true)
                && makeIdBufferDispatchFrame(version, 3u, 2u, 0x123u, false, rawEed, true);
            GeneratedObjectDispatchSink typedSink, rawSink;
            const bool typedRead = eedBuilt && run(typedEed, typedSink);
            const bool rawRead = eedBuilt && run(rawEed, rawSink);
            DwgObjectFrame sourceFrame; dwgBuffer envelope(rawEed.data(), rawEed.size());
            const bool sourceRead = eedBuilt && sourceFrame.readAt(envelope, version, 0u);
            const auto raw = std::find_if(rawSink.rawRecords.begin(), rawSink.rawRecords.end(),
                [](const DRW_UnsupportedObject& value) { return value.m_handle == 0xA650u; });
            t.expect(typedRead && typedSink.idBuffers.size() == 1u
                         && typedSink.appIds == std::vector<std::string>{"ACAD_42"}
                         && rawRead && rawSink.idBuffers.empty() && rawSink.appIds.empty()
                         && sourceRead && raw != rawSink.rawRecords.end()
                         && raw->m_recordName == "IDBUFFER" && raw->m_className == "AcDbIdBuffer"
                         && raw->m_rawBytes == sourceFrame.body()
                         && (version <= DRW::AC1018 ||
                             (raw->m_commonHandleDataValidated && raw->m_parentHandle == 0xCu)),
                     "IDBUFFER raw-only preserves exact EED frame and independent common shell");
        }
        std::vector<std::uint8_t> lateWide;
        const bool lateBuilt = makeIdBufferDispatchFrame(version, 4u, 5u,
            UINT64_C(0x100000123), false, lateWide, false, true);
        GeneratedObjectDispatchSink lateSink;
        t.expect(lateBuilt && run(lateWide, lateSink) && reader.skippedIdBuffer() == 1u
                     && lateSink.idBuffers.empty() && lateSink.raw.size() == 2u,
                 "IDBUFFER later wide reference never publishes an earlier valid ID");
        std::vector<std::uint8_t> broken;
        const bool made = makeIdBufferDispatchFrame(version, 4u, 2u, 0x123u, true, broken);
        GeneratedObjectDispatchSink sink;
        t.expect(made && run(broken, sink) && reader.failures() == 1u
                     && sink.idBuffers.empty() && sink.raw == std::vector<std::uint32_t>{0xA651u}
                     && sink.groups == std::vector<std::uint32_t>{0xA651u},
                 "truncated IDBUFFER fails while the following object remains readable");
    }
}

bool makeLayerIndexDispatchFrame(DRW::Version version, std::uint8_t role,
                                 std::uint8_t width, std::uint64_t target,
                                 std::vector<std::uint8_t>& result,
                                 bool prependEntry = false,
                                 bool truncateTarget = false,
                                 bool prependWide = false,
                                 bool withEed = false,
                                 std::uint32_t self = 0xA650u) {
    DRW_TextCodec codec; codec.setVersion(version, false);
    dwgBufferW body(&codec), handles(&codec), strings(&codec), frame(&codec);
    body.putObjType(version, 501u); const auto sizeBit = body.bitCount();
    if (version < DRW::AC1024) body.putRawLong32(0u);
    body.putFixedHandle(0u, 2u, self);
    if (withEed) {
        DRW_Variant app(1001, std::string("APP")), value(1000, std::string("VALUE"));
        const std::vector<DRW_Variant*> values{&app, &value};
        const std::vector<DRW_Entity::PendingHandleRef> appRefs{{0u, 0x42u, 0u, false}};
        if (!DRW_Entity::encodeDwgEed(version, values, appRefs, {}, 30u, body)) return false;
    } else body.putBitShort(0u);
    body.putBitLong(0);
    if (version >= DRW::AC1018) body.putBit(1u);
    if (version > DRW::AC1024) body.putBit(0u);
    body.putBitLong(1); body.putBitLong(2); body.putBitLong(prependEntry ? 2 : 1);
    if (prependEntry) {
        body.putBitLong(0);
        if (version <= DRW::AC1018) body.putVariableText(version, "L1");
        else strings.putVariableText(version, "L1");
    }
    body.putBitLong(1);
    if (version <= DRW::AC1018) body.putVariableText(version, "L0");
    else {
        strings.putVariableText(version, "L0"); strings.alignToByte();
        const auto padding = (7u - (body.bitCount() & 7u)) & 7u;
        body.putBytes(strings.data().data(), strings.size());
        for (std::uint64_t bit = 0; bit < padding; ++bit) body.putBit(0u);
        body.putRawShort16(static_cast<std::uint16_t>(strings.bitCount() + padding)); body.putBit(1u);
    }
    const auto handleStart = body.bitCount();
    if (version < DRW::AC1024) body.patchRawLong32AtBit(sizeBit, static_cast<std::uint32_t>(handleStart));
    handles.putFixedHandle(DRW::DwgSoftPointer, 1u, 0xCu);
    if (version == DRW::AC1015) handles.putFixedHandle(DRW::DwgHardOwnership, 0u, 0u);
    if (prependEntry) {
        if (prependWide) handles.putFixedHandle(DRW::DwgHardPointer, 5u, UINT64_C(0x100000456));
        else handles.putFixedHandle(DRW::DwgHardPointer, 2u, 0x456u);
    }
    if (truncateTarget) {
        handles.putRawChar8(static_cast<std::uint8_t>((role << 4u) | width));
        handles.putRawChar8(1u); // declared width is greater than physical payload
    } else handles.putFixedHandle(role, width, target);
    body.putBytes(handles.data().data(), handles.size()); body.alignToByte();
    const auto handleBits = static_cast<std::uint32_t>(body.bitCount() - handleStart);
    frame.putModularShort(static_cast<std::int32_t>(body.size()));
    if (version > DRW::AC1021) frame.putUModularChar(handleBits);
    frame.putBytes(body.data().data(), body.size());
    frame.putRawShort16(frame.crc16(0xC0C1u, 0u, frame.size()));
    result = frame.data(); return body.isGood() && handles.isGood() && frame.isGood();
}

class LayerIndexDirectProbe final : public DRW_LayerIndex {
public:
    using DRW_LayerIndex::parseDwg;
};

void testLayerIndexReferenceDispatch(TestContext& t) {
    struct Item { std::uint8_t role, width; std::uint64_t value; bool representable; };
    // ODA §20.4.83.1 and resaved LAYER_INDEX records use hard ownership.
    // Retain the exact raw frame for both supported hard reference roles.
    const std::array<Item, 15> items{{
        {5u, 2u, 0x123u, true}, {3u, 2u, 0x123u, true},
        {2u, 2u, 0x123u, false}, {3u, 0u, 0u, false},
        {3u, 5u, UINT64_C(0x100000123), false},
        {0u, 0u, 0u, true}, {4u, 0u, 0u, false},
        {6u, 0u, 0u, false}, {8u, 0u, 0u, false},
        {5u, 4u, UINT64_C(0xffffffff), true},
        {5u, 8u, 0x123u, true}, {5u, 5u, UINT64_C(0x100000123), false},
        {5u, 5u, UINT64_C(0x100000000), false}, {5u, 8u, UINT64_MAX, false},
        {4u, 2u, 0x123u, false}}};
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        std::vector<std::uint8_t> good, sentinel;
        const bool built = makeLayerIndexDispatchFrame(version, DRW::DwgHardPointer, 2u, 0x123u, good)
            && makeGroupRoleDispatchFrame(version, 0xA651u, 5u, false, sentinel);
        t.expect(built, "LAYER_INDEX reference controls build"); if (!built) continue;
        GeneratedObjectDispatchReader reader(good, version); reader.addLayerIndexClass();
        const auto run = [&](const std::vector<std::uint8_t>& first, GeneratedObjectDispatchSink& sink) {
            auto bytes = first; const auto next = static_cast<std::uint32_t>(bytes.size());
            bytes.insert(bytes.end(), sentinel.begin(), sentinel.end());
            return reader.readPair(bytes, next, sink);
        };
        LayerIndexDirectProbe direct;
        for (const auto& item : items) {
            std::vector<std::uint8_t> current;
            const bool made = makeLayerIndexDispatchFrame(version, item.role, item.width, item.value, current);
            GeneratedObjectDispatchSink sink;
            const bool read = made && run(current, sink);
            const auto publication = std::find_if(sink.publications.begin(), sink.publications.end(),
                [](const DRW_DwgFramePublication& value) { return value.m_handle == 0xA650u; });
            const auto raw = std::find_if(sink.rawRecords.begin(), sink.rawRecords.end(),
                [](const DRW_UnsupportedObject& value) { return value.m_handle == 0xA650u; });
            DwgObjectFrame sourceFrame; dwgBuffer sourceEnvelope(current.data(), current.size());
            const bool sourceRead = made && sourceFrame.readAt(sourceEnvelope, version, 0u);
            t.expect(read && reader.failures() == 0u
                         && reader.skippedLayerIndex() == (item.representable ? 0u : 1u)
                         && sink.layerIndexes.size() == (item.representable ? 1u : 0u)
                         && (!item.representable || (sink.layerIndexes[0].size() == 1u
                             && sink.layerIndexes[0][0].entryHandle == static_cast<std::uint32_t>(item.value)))
                         && sink.groups == std::vector<std::uint32_t>{0xA651u}
                         && sourceRead && raw != sink.rawRecords.end()
                         && raw->m_rawBytes == sourceFrame.body()
                         && (item.representable || (!raw->m_typedPayloadValidated
                             && raw->m_recordName == "LAYER_INDEX"
                             && raw->m_className == "AcDbLayerIndex"))
                         && publication != sink.publications.end()
                         && publication->m_carrier == (item.representable
                             ? DRW_DwgFramePublication::Carrier::TypedAndRaw
                             : DRW_DwgFramePublication::Carrier::Raw)
                         && reader.coverage().size() == 2u
                         && reader.coverage()[0].m_disposition == DRW_DwgFrameDisposition::Published,
                     "LAYER_INDEX preserves wide references only as exact raw frames");
            DwgObjectFrame object; dwgBuffer envelope(current.data(), current.size());
            const bool framed = made && object.readAt(envelope, version, 0u);
            dwgBuffer payload(object.body().data(), object.body().size());
            const bool parsed = framed && direct.parseDwg(version, &payload, object.bodyBitSize());
            t.expect(parsed == item.representable && (item.representable || (!payload.isGood() && direct.entries.empty())),
                     "direct LAYER_INDEX parser resets rather than narrowing a wide reference");
            GeneratedObjectDispatchSink retry;
            t.expect(run(good, retry) && reader.failures() == 0u && retry.layerIndexes.size() == 1u
                         && retry.layerIndexes[0].size() == 1u && retry.layerIndexes[0][0].entryHandle == 0x123u,
                     "LAYER_INDEX corrected same-reader retry delivers the original reference");
        }
        if (version == DRW::AC1018 || version == DRW::AC1021) {
            std::vector<std::uint8_t> typedEed, wideEed;
            const bool made = makeLayerIndexDispatchFrame(version, DRW::DwgHardPointer, 2u, 0x123u,
                                  typedEed, false, false, false, true)
                && makeLayerIndexDispatchFrame(version, DRW::DwgHardPointer, 5u, UINT64_C(0x100000123),
                                  wideEed, false, false, false, true);
            GeneratedObjectDispatchSink typed, rawOnly;
            const bool typedRead = made && run(typedEed, typed);
            const bool rawRead = made && run(wideEed, rawOnly);
            DwgObjectFrame source; dwgBuffer envelope(wideEed.data(), wideEed.size());
            const bool sourceRead = made && source.readAt(envelope, version, 0u);
            const auto raw = std::find_if(rawOnly.rawRecords.begin(), rawOnly.rawRecords.end(),
                [](const DRW_UnsupportedObject& value) { return value.m_handle == 0xA650u; });
            t.expect(typedRead && typed.layerIndexes.size() == 1u
                         && typed.appIds == std::vector<std::string>{"ACAD_42"}
                         && rawRead && rawOnly.layerIndexes.empty() && rawOnly.appIds.empty()
                         && reader.skippedLayerIndex() == 1u && sourceRead
                         && raw != rawOnly.rawRecords.end() && raw->m_rawBytes == source.body()
                         && (version <= DRW::AC1018
                             || (raw->m_commonHandleDataValidated && raw->m_parentHandle == 0xCu)),
                     "LAYER_INDEX keeps typed EED resolution and raw-only exact EED source");
        }
        std::vector<std::uint8_t> lateWide;
        const bool lateBuilt = makeLayerIndexDispatchFrame(version, DRW::DwgHardPointer, 5u,
            UINT64_C(0x100000123), lateWide, true);
        GeneratedObjectDispatchSink lateSink;
        t.expect(lateBuilt && run(lateWide, lateSink) && reader.failures() == 0u
                     && reader.skippedLayerIndex() == 1u && lateSink.raw.size() == 2u
                     && lateSink.layerIndexes.empty() && lateSink.groups == std::vector<std::uint32_t>{0xA651u},
                 "LAYER_INDEX late wide reference never publishes earlier entries");
        std::vector<std::uint8_t> wrongIdentity;
        const bool wrongBuilt = makeLayerIndexDispatchFrame(version, DRW::DwgHardPointer, 5u,
            UINT64_C(0x100000123), wrongIdentity, false, false, false, false, 0xA652u);
        GeneratedObjectDispatchSink wrongSink;
        if (wrongBuilt) (void)run(wrongIdentity, wrongSink);
        t.expect(wrongBuilt && reader.failures() != 0u
                     && reader.skippedLayerIndex() == 0u && wrongSink.layerIndexes.empty()
                     && std::find(wrongSink.raw.begin(), wrongSink.raw.end(), 0xA650u) == wrongSink.raw.end(),
                 "wide LAYER_INDEX with wrong self identity is never retained as source raw");
        auto corruptCrc = lateWide;
        if (!corruptCrc.empty()) corruptCrc.back() ^= 1u;
        GeneratedObjectDispatchSink corruptSink;
        if (lateBuilt) (void)run(corruptCrc, corruptSink);
        t.expect(lateBuilt && reader.failures() != 0u
                     && reader.skippedLayerIndex() == 0u && corruptSink.layerIndexes.empty()
                     && std::find(corruptSink.raw.begin(), corruptSink.raw.end(), 0xA650u) == corruptSink.raw.end(),
                 "wide LAYER_INDEX with invalid frame CRC is not published raw");
        for (const bool firstWide : {false, true}) {
            std::vector<std::uint8_t> broken;
            const bool made = makeLayerIndexDispatchFrame(version, DRW::DwgHardPointer, 5u, 0u,
                broken, true, true, firstWide);
            GeneratedObjectDispatchSink failed;
            t.expect(made && run(broken, failed) && reader.failures() == 1u
                         && reader.skippedLayerIndex() == 0u && failed.layerIndexes.empty()
                         && failed.raw == std::vector<std::uint32_t>{0xA651u}
                         && failed.groups == std::vector<std::uint32_t>{0xA651u},
                     "LAYER_INDEX malformed later reference is failed even after a wide entry");
            GeneratedObjectDispatchSink retry;
            t.expect(run(good, retry) && reader.failures() == 0u
                         && retry.layerIndexes.size() == 1u,
                     "LAYER_INDEX same reader retries after malformed reference");
        }
    }
}

void testR14RenderRawRetention(TestContext& t) {
    // Locally generated framing control, not a producer-authored render body.
    const auto makeFrame = [](std::uint16_t type, std::uint32_t self, bool history = false) {
        dwgBufferW body;
        body.putObjType(DRW::AC1014, type);
        body.putFixedHandle(0u, 2u, self);
        body.putBitShort(0u); // no EED
        const auto sizeOffset = body.bitCount();
        body.putRawLong32(0u);
        body.putBitLong(1u); // one reactor
        if (history) {
            // A complete generated common action prefix, followed by a
            // deliberately truncated revolve body. This reaches the typed
            // failure path instead of accepting an incomplete prefix.
            body.putBitLong(0); body.putBitLong(33); body.putBitLong(329);
            body.putSBitShort(0); body.putBitLong(1);
            body.putBitLong(33); body.putBitLong(329);
            for (unsigned i = 0; i < 16u; ++i)
                body.putBitDouble(i % 5u == 0u ? 1.0 : 0.0);
            body.putBitShort(7u); // legacy color index
            body.putBitLong(3); // history-node value
            body.putBitLong(33); body.putBitLong(329); // action versions
        } else {
            body.putBitShort(32767u); // unsupported/truncated typed body
        }
        const auto bodyEnd = static_cast<std::uint32_t>(body.bitCount());
        const std::uint8_t endBytes[] = {
            static_cast<std::uint8_t>(bodyEnd), static_cast<std::uint8_t>(bodyEnd >> 8u),
            static_cast<std::uint8_t>(bodyEnd >> 16u), static_cast<std::uint8_t>(bodyEnd >> 24u)};
        body.patchRawBytesAtBit(sizeOffset, endBytes, sizeof endBytes);
        body.putFixedHandle(4u, 1u, 0xCu);
        body.putFixedHandle(4u, 1u, 0xCu);
        body.putFixedHandle(3u, 0u, 0u);
        if (history) body.putFixedHandle(5u, 0u, 0u); // material handle
        body.alignToByte();
        dwgBufferW frame;
        frame.putModularShort(static_cast<std::int32_t>(body.size()));
        frame.putBytes(body.data().data(), body.size());
        frame.putRawShort16(frame.crc16(0xC0C1u, 0u, frame.size()));
        return std::make_pair(body.data(), frame.data());
    };
    constexpr std::uint16_t renderType = 517u, nextType = 519u;
    static constexpr std::uint32_t renderHandle = 0xA110u, nextHandle = 0xA111u;
    struct Profile { const char* first; const char* second; bool history; };
    for (const auto& pair : {Profile{"RAPIDRTRENDERSETTINGS", "AcDbRapidRTRenderSettings", false},
                            {"MENTALRAYRENDERSETTINGS", "AcDbMentalRayRenderSettings", false},
                            {"RENDERGLOBAL", "AcDbRenderGlobal", false},
                            {"ACSH_REVOLVE_CLASS", "AcDbShRevolve", true}}) {
        const auto source = makeFrame(renderType, renderHandle, pair.history);
        const auto next = makeFrame(nextType, nextHandle);
        auto bytes = source.second;
        bytes.insert(bytes.end(), next.second.begin(), next.second.end());
        PersistentManagerDispatchReader reader(bytes, DRW::AC1014, 700u);
        reader.addClass(renderType, pair.first, pair.second);
        reader.addTableContentClass(nextType);
        PersistentManagerDispatchSink sink;
        const bool read = reader.readObjects(bytes, renderHandle,
            static_cast<std::uint32_t>(source.second.size()), nextHandle, sink);
        const auto found = std::find_if(sink.raw.begin(), sink.raw.end(),
            [](const DRW_UnsupportedObject& object) { return object.m_handle == renderHandle; });
        const auto published = std::find_if(sink.publications.begin(), sink.publications.end(),
            [](const DRW_DwgFramePublication& object) { return object.m_handle == renderHandle; });
        const auto expectedFailures = pair.history ? 1u : 0u;
        t.expect(read && reader.objectFailures() == expectedFailures
                     && sink.renderSettings.empty() && sink.history.empty()
                     && found != sink.raw.end() && found->m_rawBytes == source.first
                     && !found->m_typedPayloadValidated && sink.raw.size() == 2u
                     && published != sink.publications.end()
                     && published->m_carrier == DRW_DwgFramePublication::Carrier::Raw
                     && reader.skippedObjectCount(pair.first) == 1u,
                 "R14 unmodeled body remains raw and the following frame is delivered");
        if (!read || reader.objectFailures() != expectedFailures
            || !sink.renderSettings.empty() || !sink.history.empty()
            || found == sink.raw.end() || sink.raw.size() != 2u
            || reader.skippedObjectCount(pair.first) != 1u) {
            std::cerr << pair.first << ": read=" << read << " failures="
                      << reader.objectFailures() << " typed=" << sink.renderSettings.size()
                      << " raw=" << sink.raw.size() << " found=" << (found != sink.raw.end())
                      << " skipped=" << reader.skippedObjectCount(pair.first) << '\n';
        }

        auto badCrc = bytes;
        badCrc[source.second.size() - 1u] ^= 1u;
        PersistentManagerDispatchReader corrupt(badCrc, DRW::AC1014, 700u);
        corrupt.addClass(renderType, pair.first, pair.second);
        corrupt.addTableContentClass(nextType);
        PersistentManagerDispatchSink rejected;
        const bool corruptRead = corrupt.readObjects(badCrc, renderHandle,
            static_cast<std::uint32_t>(source.second.size()), nextHandle, rejected);
        t.expect(!corruptRead && std::none_of(rejected.raw.begin(), rejected.raw.end(),
                     [](const DRW_UnsupportedObject& object) { return object.m_handle == renderHandle; }),
                 "corrupt R14 frame is not delivered through raw fallback");
        const auto wrongSelf = makeFrame(renderType, renderHandle + 1u, pair.history);
        auto wrongBytes = wrongSelf.second;
        wrongBytes.insert(wrongBytes.end(), next.second.begin(), next.second.end());
        PersistentManagerDispatchReader mismatch(wrongBytes, DRW::AC1014, 700u);
        mismatch.addClass(renderType, pair.first, pair.second);
        mismatch.addTableContentClass(nextType);
        PersistentManagerDispatchSink mismatchSink;
        mismatch.readObjects(wrongBytes, renderHandle,
            static_cast<std::uint32_t>(wrongSelf.second.size()), nextHandle, mismatchSink);
        t.expect(mismatch.objectFailures() != 0u
                     && mismatch.skippedObjectCount(pair.first) == 0u
                     && std::none_of(mismatchSink.raw.begin(), mismatchSink.raw.end(),
                         [](const DRW_UnsupportedObject& object) { return object.m_handle == renderHandle; }),
                 "R14 render object-map handle mismatch refuses raw publication");
        if (pair.history) {
            auto otherClassBytes = bytes;
            PersistentManagerDispatchReader otherClass(otherClassBytes, DRW::AC1014, 700u);
            otherClass.addClass(renderType, pair.first, "AcDbOther");
            otherClass.addTableContentClass(nextType);
            PersistentManagerDispatchSink otherSink;
            otherClass.readObjects(otherClassBytes, renderHandle,
                static_cast<std::uint32_t>(source.second.size()), nextHandle, otherSink);
            t.expect(otherClass.objectFailures() != 0u
                         && otherClass.skippedObjectCount(pair.first) == 0u
                         && std::none_of(otherSink.publications.begin(), otherSink.publications.end(),
                             [](const DRW_DwgFramePublication& object) { return object.m_handle == renderHandle; }),
                     "R14 history fallback does not publish a different class identity");
        }
    }
}

class AssociativeConstraintGroupDispatchReader final : public dwgReader24 {
public:
    explicit AssociativeConstraintGroupDispatchReader(
        std::vector<std::uint8_t>& bytes, std::uint16_t classNumber,
        const char* recordName = "ACDBASSOC2DCONSTRAINTGROUP",
        const char* className = "AcDbAssoc2dConstraintGroup")
        : dwgReader24(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
                      nullptr) {
        version = DRW::AC1024;
        decoder.setVersion(version, false);
        auto definition = std::make_unique<DRW_Class>();
        definition->classNum = classNumber;
        definition->recName = recordName;
        definition->className = className;
        definition->entityFlag = 0;
        if (classesmap.emplace(classNumber, definition.get()).second)
            definition.release();
    }

    bool readObjects(
        std::vector<std::uint8_t>& bytes,
        const std::vector<std::tuple<std::uint32_t, std::uint32_t,
                                     std::uint64_t>>& frames,
        DRW_Interface& sink) {
        objObjectMap.clear();
        m_dwgSourceFrameIndexes.clear();
        m_dwgSourceFrameLedger.clear();
        m_objectParseFailures = 0u;
        for (const auto& frame : frames) {
            const auto handle = std::get<0>(frame);
            const auto offset = std::get<1>(frame);
            const auto ordinal = std::get<2>(frame);
            objHandle source(0u, handle, offset, ordinal);
            source.sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
            if (!objObjectMap.emplace(handle, source).second)
                return false;
            DRW_DwgFrameCoverageEntry entry;
            entry.m_handle = handle;
            entry.m_sourceOffset = offset;
            entry.m_sourceMapOrdinal = ordinal;
            entry.m_sourceOffsetSpace = source.sourceOffsetSpace;
            m_dwgSourceFrameIndexes.emplace(handle,
                                             m_dwgSourceFrameLedger.size());
            m_dwgSourceFrameLedger.push_back(entry);
        }
        m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::InProgress;
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        return dwgReader::readDwgObjects(sink, &input);
    }

    std::size_t objectFailures() const { return m_objectParseFailures; }
};

class Ac1032AssociativeNetworkDispatchReader final : public dwgReader32 {
public:
    explicit Ac1032AssociativeNetworkDispatchReader(
        std::vector<std::uint8_t>& bytes, std::uint16_t classNumber,
        const char* recordName = "ACDBASSOCNETWORK",
        const char* className = "AcDbAssocNetwork")
        : dwgReader32(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
                      nullptr) {
        version = DRW::AC1032;
        decoder.setVersion(version, false);
        auto definition = std::make_unique<DRW_Class>();
        definition->classNum = classNumber;
        definition->recName = recordName;
        definition->className = className;
        definition->entityFlag = 0;
        if (classesmap.emplace(classNumber, definition.get()).second)
            definition.release();
    }

    bool readObjects(std::vector<std::uint8_t>& bytes,
        const std::vector<std::tuple<std::uint32_t, std::uint32_t,
                                     std::uint64_t>>& frames,
        DRW_Interface& sink) {
        objObjectMap.clear();
        m_dwgSourceFrameIndexes.clear();
        m_dwgSourceFrameLedger.clear();
        m_objectParseFailures = 0u;
        for (const auto& frame : frames) {
            const auto handle = std::get<0>(frame);
            const auto offset = std::get<1>(frame);
            const auto ordinal = std::get<2>(frame);
            objHandle source(0u, handle, offset, ordinal);
            source.sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
            if (!objObjectMap.emplace(handle, source).second)
                return false;
            DRW_DwgFrameCoverageEntry entry;
            entry.m_handle = handle;
            entry.m_sourceOffset = offset;
            entry.m_sourceMapOrdinal = ordinal;
            entry.m_sourceOffsetSpace = source.sourceOffsetSpace;
            m_dwgSourceFrameIndexes.emplace(handle,
                                             m_dwgSourceFrameLedger.size());
            m_dwgSourceFrameLedger.push_back(entry);
        }
        m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::InProgress;
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        return dwgReader::readDwgObjects(sink, &input);
    }

    std::size_t objectFailures() const { return m_objectParseFailures; }
};

void testAssociativeNetworkActionIndexGenerated(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 603u;
    constexpr std::uint32_t sourceHandle = 0xA300u;
    constexpr std::uint32_t parentHandle = 0xA009u;
    constexpr std::uint32_t owningNetworkHandle = 0xA010u;
    constexpr std::uint32_t softActionHandle = 0xA011u;
    constexpr std::uint32_t ownedActionHandle = 0xA012u;
    constexpr std::int32_t baseActionIndex = 4;
    constexpr std::int32_t networkActionIndex = 3;

    dwgBufferW object;
    dwgBufferW strings;
    object.putObjType(DRW::AC1024, classNumber);
    object.putHandle(reference(DRW::DwgNullReference, sourceHandle));
    object.putBitShort(0); // no EED
    object.putBitLong(0); // no persistent reactors
    object.putBit(1u); // no extension dictionary
    object.putBitShort(1); // AcDbAssocAction class version
    object.putBitLong(0); // geometry status
    object.putBitLong(baseActionIndex);
    object.putBitLong(0); // maximum dependency index
    object.putBitLong(0); // no action dependencies
    object.putBitShort(0); // AcDbAssocNetwork version
    object.putBitLong(networkActionIndex);
    object.putBitLong(2); // two actions
    object.putBit(0u); // soft action reference
    object.putBit(1u); // owned action reference
    object.putBitLong(0); // no additional owned-action list

    Frame frame;
    const bool stringStreamBuilt = appendStringStream(object, strings);
    frame.objectEndBit = object.bitCount();
    if (!stringStreamBuilt) {
        t.expect(false, "generated associative network string stream is valid");
        return;
    }
    object.putHandle(reference(DRW::DwgSoftPointer, parentHandle));
    object.putHandle(reference(DRW::DwgSoftPointer, owningNetworkHandle));
    object.putHandle(reference(DRW::DwgHardOwnership, 0u)); // no action body
    object.putHandle(reference(DRW::DwgSoftPointer, softActionHandle));
    object.putHandle(reference(DRW::DwgHardOwnership, ownedActionHandle));
    object.alignToByte();
    const bool frameBuilt = object.isGood()
        && object.bitCount() >= frame.objectEndBit
        && object.bitCount() - frame.objectEndBit
            <= std::numeric_limits<std::uint32_t>::max();
    if (frameBuilt) {
        frame.handleBits = static_cast<std::uint32_t>(
            object.bitCount() - frame.objectEndBit);
        frame.payload = object.data();
    }
    std::vector<std::uint8_t> bytes;
    const bool wrapped = frameBuilt && wrapFrame(frame, bytes);
    t.expect(wrapped,
             "AC1024 associative network regression frame is generated in memory");
    if (!wrapped)
        return;

    AssociativeConstraintGroupDispatchReader reader(
        bytes, classNumber, "ACDBASSOCNETWORK", "AcDbAssocNetwork");
    PersistentManagerDispatchSink sink;
    const bool read = reader.readObjects(bytes, {{sourceHandle, 0u, 0u}}, sink);
    const bool parsed = sink.typed.size() == 1u
        && sink.raw.size() == 1u
        && sink.typed.front().m_recordName == "ACDBASSOCNETWORK"
        && sink.typed.front().handle == sourceHandle
        && sink.typed.front().parentHandle == parentHandle
        && sink.typed.front().m_classVersion == 1u
        && sink.typed.front().m_actionIndex == baseActionIndex
        && sink.typed.front().m_networkFieldsParsed
        && sink.typed.front().m_networkVersion == 0
        && sink.typed.front().m_networkActionIndex == networkActionIndex
        && sink.typed.front().m_owningNetworkHandle == owningNetworkHandle
        && sink.typed.front().m_actions.size() == 2u
        && !sink.typed.front().m_actions[0].m_isOwned
        && sink.typed.front().m_actions[0].m_handle == softActionHandle
        && sink.typed.front().m_actions[1].m_isOwned
        && sink.typed.front().m_actions[1].m_handle == ownedActionHandle
        && reader.objectFailures() == 0u;
    t.expect(read && parsed,
             "AC1024 network and base action indexes remain distinct with action roles intact");
    if (!parsed) {
        std::cerr << "AC1024 generated associative network state: read="
                  << read << " typed=" << sink.typed.size()
                  << " raw=" << sink.raw.size()
                  << " failures=" << reader.objectFailures();
        if (!sink.typed.empty()) {
            const DRW_AssociativeObject& value = sink.typed.front();
            std::cerr << " record=" << value.m_recordName
                      << " handle=" << value.handle
                      << " owner=" << value.parentHandle
                      << " classVersion=" << value.m_classVersion
                      << " actionIndex=" << value.m_actionIndex
                      << " networkVersion=" << value.m_networkVersion
                      << " networkActionIndex=" << value.m_networkActionIndex
                      << " networkParsed=" << value.m_networkFieldsParsed
                      << " actions=" << value.m_actions.size()
                      << " statuses=" << value.m_prefixStatuses.size();
            if (!value.m_prefixStatuses.empty())
                std::cerr << " lastStatus=" << static_cast<int>(
                    value.m_prefixStatuses.back().m_status);
        }
        std::cerr << '\n';
        return;
    }

    DRW_AssociativeObject copied(sink.typed.front());
    DRW_AssociativeObject assigned;
    assigned = sink.typed.front();
    t.expect(copied.m_actionIndex == baseActionIndex
                 && copied.m_networkActionIndex == networkActionIndex
                 && copied.m_networkVersion == 0
                 && copied.m_networkFieldsParsed
                 && assigned.m_actionIndex == baseActionIndex
                 && assigned.m_networkActionIndex == networkActionIndex
                 && assigned.m_networkVersion == 0
                 && assigned.m_networkFieldsParsed,
             "associative network index fields survive copy construction and assignment");
}

void testAc1032ConstraintGroupCandidateGenerated(TestContext& t) {
    using namespace associative_constraint_group_test;
    constexpr std::uint16_t classNumber = 0x301u;
    constexpr std::uint32_t sourceHandle = 0xA600u;
    constexpr std::uint32_t parent = 0xA601u;
    constexpr std::uint32_t network = 0xA602u;
    constexpr std::uint32_t firstAction = 0xA603u;
    constexpr std::uint32_t secondAction = 0xA604u;
    const auto make = [&](int variant, std::vector<std::uint8_t>& bytes,
                          std::vector<std::uint8_t>& payload) {
        dwgBufferW object, handles, strings;
        object.putObjType(DRW::AC1032, classNumber);
        object.putHandle(reference(DRW::DwgNullReference, sourceHandle));
        object.putBitShort(0); // no EED
        object.putBitLong(0); // no reactors
        object.putBit(1u); // no extension dictionary
        object.putBit(0u); // no DataStorage
        object.putBitShort(2); // action class version
        object.putBitLong(0); // geometry status
        object.putBitLong(1); // base action index
        object.putBitLong(2); // max dependency index
        object.putBitLong(0); // no base action dependencies
        object.putBitShort(0); object.putBitLong(0); // reserved, no owned params
        object.putBitShort(0); object.putBitLong(0); // reserved, no values
        object.putBitLong(2); // group version
        object.putBit(0u); // group flag
        if (variant == 2) {
            // A raw-double code without its eight payload bytes: the body
            // boundary must not be crossed into the following streams.
            object.putBit(0u); object.putBit(0u);
        } else {
            object.put3BitDouble(DRW_Coord(0, 0, 0));
            object.put3BitDouble(DRW_Coord(1, 0, 0));
            object.put3BitDouble(DRW_Coord(0, 1, 0));
            object.putBitLong(2); // source-witnessed action count
            object.putBitLong(2); // candidate next-node ID
            object.putBitLong(0); // candidate root ID
            object.putBitLong(0); // no root connections
            object.putBit(variant == 9 ? 1u : 0u); // candidate root flag
            object.putBitLong(variant == 13 ? 257 : 2); // class string slots
            object.putBitLong(variant == 8 ? 257 : 2); // registered count
            object.putBit(variant == 10 ? 1u : 0u);
            object.putBitLong(1); object.putBitLong(1);
            object.putBit(0u);
            object.putBitLong(variant == 5 ? 3 : 2); // invalid class index
            if (variant != 7)
                object.putBitLong(variant == 4 ? 1 : variant == 11 ? 0
                                              : variant == 12 ? 3 : 2);
            if (variant == 6) {
                strings.putBitShort(100); // claims 100 UTF-16 units
                strings.putRawChar8('A'); // only one byte available
            } else {
                strings.putVariableText(DRW::AC1032, "AcConstrainedBoundedLine");
                strings.putVariableText(DRW::AC1032, "AcPointCurveConstraint");
            }
        }
        Frame frame;
        if (!appendStringStream(object, strings)) return false;
        object.alignToByte();
        frame.objectEndBit = object.bitCount();
        handles.putHandle(reference(DRW::DwgSoftPointer, parent));
        handles.putHandle(reference(DRW::DwgSoftPointer, network));
        handles.putHandle(reference(DRW::DwgHardOwnership, 0u));
        handles.putHandle(reference(DRW::DwgHardOwnership, 0u));
        handles.putHandle(reference(DRW::DwgHardOwnership, firstAction));
        if (variant == 3) {
            handles.putRawChar8(0x32u); // hard owner claims two missing bytes
        } else {
            handles.putHandle(reference(variant == 1 ? DRW::DwgSoftPointer
                                                      : DRW::DwgHardOwnership,
                                        secondAction));
        }
        object.putBytes(handles.data().data(), handles.data().size());
        if (!object.isGood() || !handles.isGood()
            || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
            return false;
        frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
        frame.payload = object.data();
        payload = frame.payload;
        return wrapFrame(frame, bytes);
    };
    std::vector<std::uint8_t> good, goodPayload;
    if (!make(0, good, goodPayload)) {
        t.expect(false, "AC1032 constraint-group frame generated");
        return;
    }
    Ac1032AssociativeNetworkDispatchReader reader(
        good, classNumber, "ACDBASSOC2DCONSTRAINTGROUP", "AcDbAssoc2dConstraintGroup");
    PersistentManagerDispatchSink sink;
    std::vector<std::uint8_t> expectedRaw;
    const auto read = [&](std::vector<std::uint8_t>& bytes,
                          const std::vector<std::uint8_t>& payload) {
        expectedRaw = payload;
        sink.typed.clear(); sink.raw.clear(); sink.publications.clear();
        return reader.readObjects(bytes, {{sourceHandle, 0u, 0u}}, sink);
    };
    const auto partial = [&](bool expectedActions, bool expectedRegistry) {
        if (sink.typed.size() != 1u || sink.raw.size() != 1u
            || sink.raw.front().m_rawBytes != expectedRaw
            || sink.raw.front().m_typedPayloadValidated) return false;
        const auto& item = sink.typed.front();
        const auto status = std::find_if(item.m_prefixStatuses.begin(),
            item.m_prefixStatuses.end(), [](const DRW_AssociativePrefixStatus& value) {
                return value.m_kind == DRW_AssociativePrefixStatus::Kind::AcDbAssoc2dConstraintGroup;
            });
        return item.handle == sourceHandle && item.parentHandle == parent
            && item.m_owningNetworkHandle == network
            && !item.m_constraintGroupBodyParsed && !item.m_constraintNodesParsed
            && item.m_constraintNextNodeIdRead == expectedRegistry
            && (!expectedRegistry || item.m_constraintNextNodeId == 2)
            && item.m_constraintNodeCount == 0 && item.m_constraintNodes.empty()
            && item.m_constraintActionsParsed == expectedActions
            && status != item.m_prefixStatuses.end()
            && status->m_status == DRW_AssociativePrefixStatus::ParseStatus::Partial
            && status->m_decodedValueCount == (expectedRegistry ? 2u : 0u)
            && (!expectedActions || (item.m_constraintGroupVersion == 2
                && !item.m_constraintGroupFlag && item.m_constraintGroupReference == 0u
                && item.m_constraintWorkplane[0].x == 0.0
                && item.m_constraintWorkplane[1].x == 1.0
                && item.m_constraintWorkplane[2].y == 1.0
                && item.m_constraintActionCount == 2
                && item.m_constraintActions == std::vector<std::uint32_t>{firstAction, secondAction}));
    };
    t.expect(read(good, goodPayload) && partial(true, true) && reader.objectFailures() == 0u,
             "AC1032 constraint-group candidate retains raw body and two action roles");
    for (int variant : {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13}) {
        std::vector<std::uint8_t> invalid, invalidPayload;
        t.expect(make(variant, invalid, invalidPayload), "AC1032 malformed candidate frame generated");
        const bool refused = read(invalid, invalidPayload) && partial(variant >= 4, false);
        t.expect(refused, "malformed group or registry publishes no invalid candidate state");
        t.expect(read(good, goodPayload) && partial(true, true) && reader.objectFailures() == 0u,
                 "same AC1032 reader accepts corrected candidate after refusal");
    }
}
}
