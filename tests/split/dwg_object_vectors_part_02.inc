namespace {
void testTableStyleMarginOverrideFlagDomain(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1032;
    struct Case {
        std::uint16_t marginOverrideFlags;
        bool expectedRead;
    };
    const std::array<Case, 5> cases{{
        {0u, true}, {0x01u, true}, {0x02u, false}, {0x8000u, false},
        {0xFFFFu, false}}};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        const bool built = makeTableStyleFrame(
            version, 5, 1u, frame, 0u, 0u, 0u, 0u, 0u, false, 0u, 0u,
            1, 0, 4, 2, false, 101, 1, 0, 0, 1,
            item.marginOverrideFlags);
        const std::string label = "AC1032 TABLESTYLE margin override flags "
            + std::to_string(item.marginOverrideFlags);
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableStyleCodecProbe parsed;
        if (!item.expectedRead) {
            parsed.m_name = "stale-name";
            parsed.handle = 0xFFFFu;
        }
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read == item.expectedRead,
                 label + " follows the ODA bit-1 domain");
        if (item.expectedRead) {
            const DRW_TableStyleCellStyle& style = parsed.m_tableCellStyle;
            t.expect(input.isGood() && parsed.handle == 0xA100u
                         && style.m_marginOverrideFlags
                             == item.marginOverrideFlags
                         && style.m_verticalMargin
                             == (item.marginOverrideFlags == 0u ? 0.0 : 1.25)
                         && style.m_horizontalMargin
                             == (item.marginOverrideFlags == 0u ? 0.0 : 2.5)
                         && style.m_bottomMargin
                             == (item.marginOverrideFlags == 0u ? 0.0 : 3.75)
                         && style.m_rightMargin
                             == (item.marginOverrideFlags == 0u ? 0.0 : 5.0)
                         && style.m_marginHorizontalSpacing
                             == (item.marginOverrideFlags == 0u ? 0.0 : 6.25)
                         && style.m_marginVerticalSpacing
                             == (item.marginOverrideFlags == 0u ? 0.0 : 7.5)
                         && style.m_name == "Table",
                     label + " retains the margins and following identity");
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.m_name.empty()
                         && parsed.m_tableCellStyle.m_marginOverrideFlags == 0
                         && parsed.m_tableCellStyle.m_verticalMargin == 0.0,
                     label + " refuses atomically and clears stale state");
        }
    }
}

void testTableStyleContentPropertyFlagDomain(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1032;
    struct Case {
        std::uint32_t propertyFlags;
        bool expectedRead;
    };
    const std::array<Case, 5> cases{{
        {0u, true}, {0x100u, true}, {0x1u, false}, {0x101u, false},
        {0x7FFFFFFFu, false}}};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        const bool built = makeTableStyleFrame(version, 5, 1u, frame, 0u,
                                               item.propertyFlags);
        const std::string label = "AC1032 TABLESTYLE content property flags "
            + std::to_string(item.propertyFlags);
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableStyleCodecProbe parsed;
        if (!item.expectedRead) {
            parsed.m_name = "stale-name";
            parsed.handle = 0xFFFFu;
        }
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read == item.expectedRead,
                 label + " follows the ODA Auto Scale-only domain");
        if (item.expectedRead) {
            t.expect(input.isGood() && parsed.handle == 0xA100u
                         && parsed.m_tableCellStyle.m_hasData
                         && parsed.m_tableCellStyle.m_contentFormat
                                .m_propertyFlags == item.propertyFlags
                         && parsed.m_tableCellStyle.m_contentFormat
                                .m_valueFormatString == "0.00",
                     label + " retains flags and consumes following fields");
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.m_name.empty()
                         && parsed.m_tableCellStyle.m_contentFormat
                                .m_propertyFlags == 0u,
                     label + " refuses atomically and clears prior typed state");
        }
    }
}

void testTableStylePropertyOverrideFlagDomain(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1032;
    struct Case {
        std::uint32_t styleFlags;
        std::uint32_t contentFlags;
        bool expectedRead;
    };
    const std::array<Case, 6> cases{{
        {0u, 0u, true}, {0x7FFFFu, 0u, true}, {0u, 0x7FFFFu, true},
        {0x80000u, 0u, false}, {0u, 0x80000u, false},
        {0xFFFFFFFFu, 0u, false}}};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        const bool built = makeTableStyleFrame(
            version, 5, 1u, frame, 0u, 0u, item.styleFlags,
            item.contentFlags);
        const std::string label = "AC1032 TABLESTYLE property override flags "
            + std::to_string(item.styleFlags) + "/"
            + std::to_string(item.contentFlags);
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableStyleCodecProbe parsed;
        if (!item.expectedRead) {
            parsed.m_name = "stale-name";
            parsed.handle = 0xFFFFu;
        }
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read == item.expectedRead,
                 label + " follows the ODA override-bit inventory");
        if (item.expectedRead) {
            t.expect(input.isGood() && parsed.handle == 0xA100u
                         && parsed.m_tableCellStyle.m_propertyOverrideFlags
                             == item.styleFlags
                         && parsed.m_tableCellStyle.m_contentFormat
                                .m_propertyOverrideFlags == item.contentFlags
                         && parsed.m_tableCellStyle.m_contentFormat
                                .m_valueFormatString == "0.00",
                     label + " retains both masks and following fields");
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.m_name.empty()
                         && parsed.m_tableCellStyle.m_propertyOverrideFlags
                                == 0u,
                     label + " refuses atomically and clears prior typed state");
        }
    }
}

void testTableStyleContentLayoutFlagDomain(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1032;
    struct Case {
        std::uint32_t contentLayout;
        bool expectedRead;
    };
    const std::array<Case, 6> cases{{
        {0u, true}, {1u, true}, {2u, true}, {4u, true},
        {8u, false}, {0xFFFFFFF8u, false}}};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        const bool built = makeTableStyleFrame(
            version, 5, 1u, frame, 0u, 0u, 0u, 0u,
            item.contentLayout);
        const std::string label = "AC1032 TABLESTYLE content layout flags "
            + std::to_string(item.contentLayout);
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableStyleCodecProbe parsed;
        if (!item.expectedRead) {
            parsed.m_name = "stale-name";
            parsed.handle = 0xFFFFu;
        }
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read == item.expectedRead,
                 label + " follows the ODA flag-bit inventory");
        if (item.expectedRead) {
            t.expect(input.isGood() && parsed.handle == 0xA100u
                         && parsed.m_tableCellStyle.m_contentLayout
                             == item.contentLayout
                         && parsed.m_tableCellStyle.m_contentFormat
                                .m_valueFormatString == "0.00",
                     label + " retains known bits and following fields");
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.m_name.empty()
                         && parsed.m_tableCellStyle.m_contentLayout == 0u,
                     label + " refuses atomically and clears prior typed state");
        }
    }
}

void testTableStyleBorderFlagDomains(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1032;
    struct Case {
        std::uint32_t edgeFlags;
        std::uint32_t propertyFlags;
        std::int32_t borderType;
        std::int32_t borderVisibility;
        bool expectedRead;
    };
    const std::array<Case, 15> cases{{
        {0u, 0u, 1, 0, true}, {1u, 0u, 1, 0, true},
        {0x3Fu, 0x3Fu, 1, 0, true}, {0x21u, 0x08u, 1, 0, true},
        {1u, 0x1u, 1, 0, true}, {1u, 0x1u, 2, 0, true},
        {1u, 0x10u, 1, 0, true}, {1u, 0x10u, 1, 1, true},
        {0x40u, 0u, 1, 0, false},
        {0x7FFFFFFFu, 0u, 1, 0, false},
        {1u, 0x40u, 1, 0, false}, {1u, 0x7FFFFFFFu, 1, 0, false},
        {1u, 0x1u, 0, 0, false}, {1u, 0x1u, 3, 0, false},
        {1u, 0x10u, 1, 2, false}}};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        const bool built = makeTableStyleFrame(
            version, 5, 1u, frame, 0u, 0u, 0u, 0u, 0u,
            true, item.edgeFlags, item.propertyFlags,
            item.borderType, item.borderVisibility);
        const std::string label = "AC1032 TABLESTYLE border flags "
            + std::to_string(item.edgeFlags) + "/"
            + std::to_string(item.propertyFlags) + "/"
            + std::to_string(item.borderType) + "/"
            + std::to_string(item.borderVisibility);
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableStyleCodecProbe parsed;
        if (!item.expectedRead) {
            parsed.m_name = "stale-name";
            parsed.handle = 0xFFFFu;
        }
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read == item.expectedRead,
                 label + " follows the ODA border-bit inventories");
        if (item.expectedRead) {
            t.expect(input.isGood() && parsed.handle == 0xA100u
                         && parsed.m_tableCellStyle.m_borders.size() == 1u
                         && parsed.m_tableCellStyle.m_borders[0].m_edgeFlags
                             == static_cast<int>(item.edgeFlags)
                         && parsed.m_tableCellStyle.m_borders[0]
                                .m_propertyOverrideFlags
                             == static_cast<int>(item.propertyFlags)
                         && (item.edgeFlags == 0u
                             || (parsed.m_tableCellStyle.m_borders[0]
                                         .m_borderType == item.borderType
                                 && parsed.m_tableCellStyle.m_borders[0]
                                        .m_visible
                                     == item.borderVisibility))
                         && parsed.m_tableCellStyle.m_id == 4,
                     label + " retains border flags and trailing identity");
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.m_name.empty()
                         && parsed.m_tableCellStyle.m_borders.empty(),
                     label + " refuses atomically and clears prior typed state");
        }
    }
}

void testTableStyleIdentityDomains(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1024;
    struct Case {
        std::int32_t tableStyleId;
        std::int32_t tableStyleClass;
        bool includeRepeatedStyle;
        std::int32_t repeatedStyleId;
        std::int32_t repeatedStyleClass;
        bool expectedRead;
    };
    const std::array<Case, 14> cases{{
        {1, 1, false, 101, 1, true},
        {4, 2, false, 101, 1, true},
        {101, 2, false, 101, 1, true},
        {0, 2, false, 101, 1, false},
        {5, 2, false, 101, 1, false},
        {100, 2, false, 101, 1, false},
        {4, 0, false, 101, 1, false},
        {4, 3, false, 101, 1, false},
        {4, 2, true, 101, 1, true},
        {4, 2, true, 101, 2, true},
        {4, 2, true, 1, 0, true},
        {4, 2, true, 100, 1, false},
        {4, 2, true, 5, 1, false},
        {4, 2, true, 101, 3, false}}};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        const bool built = makeTableStyleIdentityFrame(
            version, item.tableStyleId, item.tableStyleClass,
            item.includeRepeatedStyle, item.repeatedStyleId,
            item.repeatedStyleClass, frame);
        const std::string label = "AC1024 TABLESTYLE identity "
            + std::to_string(item.tableStyleId) + "/"
            + std::to_string(item.tableStyleClass) + "/"
            + std::to_string(item.repeatedStyleId) + "/"
            + std::to_string(item.repeatedStyleClass);
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableStyleCodecProbe parsed;
        if (!item.expectedRead) {
            parsed.m_name = "stale-name";
            parsed.handle = 0xFFFFu;
        }
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read == item.expectedRead,
                 label + " retains documented identities and observed class zero");
        if (item.expectedRead) {
            bool valid = input.isGood() && parsed.handle == 0xA100u
                && parsed.m_tableCellStyle.m_id == item.tableStyleId
                && parsed.m_tableCellStyle.m_styleClass
                    == item.tableStyleClass
                && parsed.m_cellStyles.size()
                    == (item.includeRepeatedStyle ? 1u : 0u);
            if (item.includeRepeatedStyle && !parsed.m_cellStyles.empty()) {
                valid = valid
                    && parsed.m_cellStyles[0].m_id == item.repeatedStyleId
                    && parsed.m_cellStyles[0].m_styleClass
                        == item.repeatedStyleClass
                    && parsed.m_cellStyles[0].m_name
                        == "Generated repeated style";
            }
            t.expect(valid, label + " retains valid style identity");
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.m_name.empty()
                         && parsed.m_tableCellStyle.m_id == 0
                         && parsed.m_cellStyles.empty(),
                     label + " refuses atomically and clears prior typed state");
        }
    }
}

bool makeAc1018CellStyleMapFrame(TableStyleFrame& frame,
                                 std::int32_t valueType = 4,
                                 std::int32_t unitType = 0,
                                 std::uint8_t textStyleHandleCode =
                                     DRW::DwgHardPointer,
                                 std::uint8_t borderLineTypeHandleCode =
                                     DRW::DwgHardPointer,
                                 std::uint64_t selectedReference = 0,
                                 bool selectBorder = false,
                                 std::uint8_t selectedWidth = 0) {
    constexpr DRW::Version version = DRW::AC1018;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec);
    object.putObjType(version, DRW_TableStyle::kDwgClassNum);
    const std::size_t sizeBit = object.bitCount();
    object.putRawLong32(0);
    const auto putHandle = [&object](std::uint8_t code, std::uint32_t ref) {
        dwgHandle h; h.code = code; h.ref = ref; h.ref64 = ref;
        h.size = ref > 0xffu ? 2u : ref != 0u ? 1u : 0u;
        object.putHandle(h);
    };
    const auto putColor = [&object]() {
        object.putBitShort(0);
        object.putBitLong(static_cast<std::int32_t>(0xC0000000u));
        object.putRawChar8(0);
    };
    putHandle(0, 0xA100u); // object identity
    object.putBitShort(0); // EED
    object.putBitLong(1); // reactors
    object.putBit(1); // extension dictionary missing
    object.putBitLong(1); // one cell style
    object.putBitLong(5); // table style
    object.putBitShort(1); // data present
    object.putBitLong(0); // overrides
    object.putBitLong(0); // merge
    putColor();
    object.putBitLong(1); // content layout
    object.putBitLong(0); // content overrides
    object.putBitLong(0); // content flags
    object.putBitLong(valueType);
    object.putBitLong(unitType);
    object.putVariableText(version, "");
    object.putBitDouble(0); // rotation
    object.putBitDouble(1); // scale
    object.putBitLong(2); // alignment
    putColor();
    object.putBitDouble(4.5); // text height
    object.putBitShort(0); // no margin overrides
    object.putBitLong(1); // one border
    object.putBitLong(1); // top edge
    object.putBitLong(0); // border overrides
    object.putBitLong(1); // border type
    putColor();
    object.putBitLong(-2); // lineweight
    object.putBitLong(0); // visible
    object.putBitDouble(0.25);
    object.putBitLong(3); // style ID
    object.putBitLong(2); // label style
    object.putVariableText(version, "_DATA");
    if (!object.isGood() || object.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    object.patchRawLong32AtBit(sizeBit, static_cast<std::uint32_t>(object.bitCount()));
    putHandle(DRW::DwgSoftPointer, 0xA200u); // owner
    putHandle(DRW::DwgSoftPointer, 0xA210u); // reactor
    if (selectedWidth && !selectBorder)
        object.putFixedHandle(textStyleHandleCode, selectedWidth, selectedReference);
    else
        putHandle(textStyleHandleCode, 0xA300u); // content text style
    if (selectedWidth && selectBorder)
        object.putFixedHandle(borderLineTypeHandleCode, selectedWidth, selectedReference);
    else
        putHandle(borderLineTypeHandleCode, 0xA400u); // border line type
    object.alignToByte();
    if (!object.isGood()) return false;
    frame.bytes = object.data();
    frame.handleBits = 0;
    return true;
}

void testCellStyleMapAc1018ObservedProfile(TestContext& t) {
    TableStyleFrame valid;
    t.expect(makeAc1018CellStyleMapFrame(valid), "AC1018 CELLSTYLEMAP frame builds");
    if (valid.bytes.empty()) return;
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1018, false);
    const auto verify = [&](CellStyleMapCodecProbe& parsed) {
        if (parsed.handle != 0xA100u || parsed.parentHandle != 0xA200u
            || parsed.reactorHandles != std::vector<std::uint32_t>{0xA210u}
            || parsed.m_cellStyles.size() != 1u) return false;
        const auto& s = parsed.m_cellStyles.front();
        return s.m_type == 5 && s.m_hasData && s.m_id == 3
            && s.m_styleClass == 2 && s.m_name == "_DATA"
            && s.m_contentFormat.m_valueDataType == 4
            && s.m_contentFormat.m_valueUnitType == 0
            && s.m_contentFormat.m_cellAlignment == 2
            && s.m_contentFormat.m_textHeight == 4.5
            && s.m_contentFormat.m_textStyleHandle == 0xA300u
            && s.m_borders.size() == 1u
            && s.m_borders.front().m_lineTypeHandle == 0xA400u
            && s.m_borders.front().m_doubleLineSpacing == 0.25;
    };
    CellStyleMapCodecProbe parsed;
    dwgBuffer input(valid.bytes.data(), valid.bytes.size(), &codec);
    t.expect(parsed.parseDwg(DRW::AC1018, &input, valid.handleBits)
                 && input.isGood() && verify(parsed),
             "AC1018 CELLSTYLEMAP preserves fields and inline handle roles");
    t.expect(!parsed.validateDwgPayload(DRW::AC1018),
             "AC1018 CELLSTYLEMAP reading does not enable DWG emission");
    for (const auto& invalid : {std::pair<int,int>{2,0}, {4,1}}) {
        TableStyleFrame bad;
        if (!makeAc1018CellStyleMapFrame(bad, invalid.first, invalid.second)) {
            t.expect(false, "AC1018 CELLSTYLEMAP invalid frame builds");
            continue;
        }
        dwgBuffer malformed(bad.bytes.data(), bad.bytes.size(), &codec);
        t.expect(!parsed.parseDwg(DRW::AC1018, &malformed, bad.handleBits)
                     && !malformed.isGood() && parsed.m_cellStyles.empty(),
                 "AC1018 CELLSTYLEMAP refuses unqualified type or unit and clears state");
        dwgBuffer retry(valid.bytes.data(), valid.bytes.size(), &codec);
        t.expect(parsed.parseDwg(DRW::AC1018, &retry, valid.handleBits)
                     && retry.isGood() && verify(parsed),
                 "AC1018 CELLSTYLEMAP retries same object after refusal");
    }
    dwgBuffer truncated(valid.bytes.data(), valid.bytes.size() - 3u, &codec);
    t.expect(!parsed.parseDwg(DRW::AC1018, &truncated, valid.handleBits)
                 && !truncated.isGood() && parsed.m_cellStyles.empty(),
             "AC1018 CELLSTYLEMAP rejects truncated handle stream and resets state");
    dwgBuffer retry(valid.bytes.data(), valid.bytes.size(), &codec);
    t.expect(parsed.parseDwg(DRW::AC1018, &retry, valid.handleBits)
                 && retry.isGood() && verify(parsed),
             "AC1018 CELLSTYLEMAP retries after truncated handles");
}

void testCellStyleMapRawOnlyVersionProfile(TestContext& t) {
    DRW_Class objectClass;
    objectClass.recName = "CELLSTYLEMAP";
    objectClass.className = "AcDbCellStyleMap";
    t.expect(dwgReaderDetail::isCellStyleMapRawOnlyProfile(
                 DRW::AC1012, &objectClass),
             "AC1012 CELLSTYLEMAP uses only the validated raw-shell fallback");
    t.expect(dwgReaderDetail::isCellStyleMapRawOnlyProfile(
                 DRW::AC1014, &objectClass),
             "AC1014 CELLSTYLEMAP uses only the validated raw-shell fallback");
    t.expect(dwgReaderDetail::isCellStyleMapRawOnlyProfile(
                 DRW::AC1015, &objectClass),
             "AC1015 CELLSTYLEMAP uses only the validated raw-shell fallback");
    t.expect(dwgReaderDetail::isCellStyleMapRawOnlyProfile(
                 DRW::AC1018, &objectClass),
             "AC1018 CELLSTYLEMAP retains its existing raw-shell fallback");
    t.expect(!dwgReaderDetail::isCellStyleMapRawOnlyProfile(
                 DRW::AC1024, &objectClass)
                 && !dwgReaderDetail::isCellStyleMapRawOnlyProfile(
                     DRW::AC1021, &objectClass)
                 && !dwgReaderDetail::isCellStyleMapRawOnlyProfile(
                     DRW::AC1015, nullptr),
             "CELLSTYLEMAP raw-shell fallback stays version and class bounded");
    objectClass.recName = "TABLESTYLE";
    t.expect(!dwgReaderDetail::isCellStyleMapRawOnlyProfile(
                 DRW::AC1015, &objectClass),
             "CELLSTYLEMAP raw-shell fallback refuses a different record class");
    objectClass.recName = "ACDBDICTIONARYWDFLT";
    objectClass.className = "AcDbDictionaryWithDefault";
    t.expect(dwgReaderDetail::isLegacyDictionaryWithDefaultRawOnlyProfile(
                 DRW::AC1012, &objectClass)
                 && dwgReaderDetail::isLegacyDictionaryWithDefaultRawOnlyProfile(
                     DRW::AC1014, &objectClass)
                 && !dwgReaderDetail::isLegacyDictionaryWithDefaultRawOnlyProfile(
                     DRW::AC1015, &objectClass)
                 && !dwgReaderDetail::isLegacyDictionaryWithDefaultRawOnlyProfile(
                     DRW::AC1012, nullptr),
             "DICTIONARYWDFLT raw-shell fallback is bounded to observed R13/R14 class");
    objectClass.recName = "DICTIONARYWDFLT";
    t.expect(!dwgReaderDetail::isLegacyDictionaryWithDefaultRawOnlyProfile(
                 DRW::AC1012, &objectClass),
             "DICTIONARYWDFLT raw-shell fallback refuses a different record name");
    for (const auto& pair : {std::pair<const char*, const char*>{
                                "RAPIDRTRENDERSETTINGS", "AcDbRapidRTRenderSettings"},
                            {"MENTALRAYRENDERSETTINGS", "AcDbMentalRayRenderSettings"},
                            {"RENDERGLOBAL", "AcDbRenderGlobal"}}) {
        objectClass.recName = pair.first;
        objectClass.className = pair.second;
        t.expect(dwgReaderDetail::isR14RenderRawOnlyProfile(DRW::AC1014, &objectClass)
                     && !dwgReaderDetail::isR14RenderRawOnlyProfile(DRW::AC1012, &objectClass)
                     && !dwgReaderDetail::isR14RenderRawOnlyProfile(DRW::AC1015, &objectClass),
                 "render raw fallback is limited to observed R14 class identities");
        objectClass.className = "AcDbUnrelated";
        t.expect(!dwgReaderDetail::isR14RenderRawOnlyProfile(DRW::AC1014, &objectClass)
                     && !dwgReaderDetail::isR14RenderRawOnlyProfile(DRW::AC1014, nullptr),
                 "render raw fallback refuses mismatched or missing classes");
    }
}

void testCellStyleMapIdentityDomains(TestContext& t) {
    struct Case {
        DRW::Version version;
        std::int32_t styleId;
        std::int32_t styleClass;
        bool expectedRead;
    };
    const std::array<Case, 20> cases{{
        {DRW::AC1021, 1, 1, true},
        {DRW::AC1021, 2, 2, true},
        {DRW::AC1021, 3, 1, true},
        {DRW::AC1021, 4, 1, false},
        {DRW::AC1021, 101, 1, true},
        {DRW::AC1021, 0, 1, false},
        {DRW::AC1021, 5, 1, false},
        {DRW::AC1021, 100, 1, false},
        {DRW::AC1021, 101, 0, true},
        {DRW::AC1021, 101, 3, false},
        {DRW::AC1024, 4, 1, true},
        {DRW::AC1024, 101, 2, true},
        {DRW::AC1024, 4, -1, false},
        {DRW::AC1024, 4, 3, false},
        {DRW::AC1024, 5, 1, false},
        {DRW::AC1027, 4, 2, true},
        {DRW::AC1027, 102, 1, true},
        {DRW::AC1032, 4, 1, true},
        {DRW::AC1032, 100, 2, false},
        {DRW::AC1032, 101, -1, false}}};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        const bool built = makeCellStyleMapIdentityFrame(
            item.version, item.styleId, item.styleClass, frame);
        const std::string label = "CELLSTYLEMAP identity version/id/class "
            + std::to_string(item.version) + "/"
            + std::to_string(item.styleId) + "/"
            + std::to_string(item.styleClass);
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(item.version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        CellStyleMapCodecProbe parsed;
        if (!item.expectedRead) {
            parsed.name = "stale-name";
            parsed.handle = 0xFFFFu;
            parsed.m_cellStyles.emplace_back();
        }
        const bool read = parsed.parseDwg(
            item.version, &input, frame.handleBits);
        t.expect(read == item.expectedRead,
                 label + " follows the versioned ODA style-ID domain");
        if (item.expectedRead) {
            t.expect(input.isGood() && parsed.handle == 0xA100u
                         && parsed.m_cellStyles.size() == 1u
                         && parsed.m_cellStyles.front().m_type == 1
                         && parsed.m_cellStyles.front().m_id == item.styleId
                         && parsed.m_cellStyles.front().m_styleClass
                             == item.styleClass
                         && parsed.m_cellStyles.front().m_name
                             == "Generated cell style",
                     label + " retains cell-style identity and name");
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.name.empty()
                         && parsed.m_cellStyles.empty()
                         && parsed.m_subrecordRanges.empty(),
                     label + " refuses atomically and clears prior state");
        }
    }
}

void testCellStyleMapEncodingRollback(
        TestContext& t, DRW::Version version, DRW_TextCodec& codec,
        const CellStyleMapCodecProbe& source) {
    CellStyleMapCodecProbe cleanSource = source;
    dwgBufferW expectedBody(&codec), expectedStrings(&codec),
        expectedHandles(&codec);
    expectedBody.putBitLong(0x5A17u);
    expectedStrings.putVariableText(version, "retry-string-sentinel");
    dwgHandle expectedHandle;
    expectedHandle.code = DRW::DwgSoftPointer;
    expectedHandle.size = 1;
    expectedHandle.ref = 0xAAu;
    expectedHandle.ref64 = 0xAAu;
    expectedHandles.putHandle(expectedHandle);
    const bool expectedEncoded = cleanSource.encodeDwg(
        version, &expectedBody, &expectedStrings, &expectedHandles);
    using StyleMutation = std::pair<const char*,
        std::function<void(CellStyleMapCodecProbe&)>>;
    const auto clearMargins = [](CellStyleMapCodecProbe& s) {
        auto& v = s.m_cellStyles[1];
        v.m_marginOverrideFlags = 0;
        v.m_verticalMargin = v.m_horizontalMargin = v.m_bottomMargin = 0.0;
        v.m_rightMargin = v.m_marginHorizontalSpacing = v.m_marginVerticalSpacing = 0.0;
    };
    const std::vector<StyleMutation> omittedFields = {
        {"absent style flags", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_propertyOverrideFlags = 1; }},
        {"absent style merge", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_mergeFlags = 1; }},
        {"absent style background", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_backgroundColor = 3; }},
        {"absent style CMC", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_backgroundColorCmc.m_name = "book"; }},
        {"absent style layout", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentLayout = 1; }},
        {"absent format flags", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_propertyFlags = 1; }},
        {"absent format override", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_propertyOverrideFlags = 1; }},
        {"absent data type", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_valueDataType = 1; }},
        {"absent unit type", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_valueUnitType = 1; }},
        {"absent format string", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_valueFormatString = "0.0"; }},
        {"absent format rotation", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_rotation = 1; }},
        {"absent format scale", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_blockScale = 2; }},
        {"absent format alignment", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_cellAlignment = 1; }},
        {"absent format color", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_contentColorCmc.m_rgb = 0; }},
        {"absent format color index", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_contentColor = 1; }},
        {"absent text style", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_textStyleHandle = 123; }},
        {"absent text height", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_contentFormat.m_textHeight = 1; }},
        {"absent margins", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_verticalMargin = 1; }},
        {"absent margin flags", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_marginOverrideFlags = 1; }},
        {"absent borders", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[0].m_borders.emplace_back(); }},
        {"unflagged vertical margin", [clearMargins](CellStyleMapCodecProbe& s) { clearMargins(s); s.m_cellStyles[1].m_verticalMargin = 1; }},
        {"unflagged horizontal margin", [clearMargins](CellStyleMapCodecProbe& s) { clearMargins(s); s.m_cellStyles[1].m_horizontalMargin = 1; }},
        {"unflagged bottom margin", [clearMargins](CellStyleMapCodecProbe& s) { clearMargins(s); s.m_cellStyles[1].m_bottomMargin = 1; }},
        {"unflagged right margin", [clearMargins](CellStyleMapCodecProbe& s) { clearMargins(s); s.m_cellStyles[1].m_rightMargin = 1; }},
        {"unflagged horizontal spacing", [clearMargins](CellStyleMapCodecProbe& s) { clearMargins(s); s.m_cellStyles[1].m_marginHorizontalSpacing = 1; }},
        {"unflagged vertical spacing", [clearMargins](CellStyleMapCodecProbe& s) { clearMargins(s); s.m_cellStyles[1].m_marginVerticalSpacing = 1; }},
        {"zero edge flags", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[1].m_borders[1].m_propertyOverrideFlags = 1; }},
        {"zero edge color", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[1].m_borders[1].m_colorCmc.m_rgb = 0; }},
        {"zero edge type", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[1].m_borders[1].m_borderType = 1; }},
        {"zero edge color index", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[1].m_borders[1].m_color = 1; }},
        {"zero edge lineweight", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[1].m_borders[1].m_lineWeight = 5; }},
        {"zero edge handle", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[1].m_borders[1].m_lineTypeHandle = 123; }},
        {"zero edge visibility", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[1].m_borders[1].m_visible = 1; }},
        {"zero edge spacing", [](CellStyleMapCodecProbe& s) { s.m_cellStyles[1].m_borders[1].m_doubleLineSpacing = 1; }}
    };
    for (const auto& mutation : omittedFields) {
        CellStyleMapCodecProbe attempt = source;
        mutation.second(attempt);
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        body.putBitLong(0x5A17u);
        strings.putVariableText(version, "retry-string-sentinel");
        handles.putHandle(expectedHandle);
        const auto oldBody = body.data(), oldStrings = strings.data(), oldHandles = handles.data();
        const auto bodyBits = body.bitCount(), stringBits = strings.bitCount(), handleBits = handles.bitCount();
        const bool refused = !attempt.encodeDwg(version, &body, &strings, &handles)
            && body.data() == oldBody && strings.data() == oldStrings && handles.data() == oldHandles
            && body.bitCount() == bodyBits && strings.bitCount() == stringBits
            && handles.bitCount() == handleBits && handles.handleOccurrences().size() == 1u;
        attempt = source;
        const bool retried = attempt.encodeDwg(version, &body, &strings, &handles)
            && body.data() == expectedBody.data() && strings.data() == expectedStrings.data()
            && handles.data() == expectedHandles.data() && body.bitCount() == expectedBody.bitCount()
            && strings.bitCount() == expectedStrings.bitCount() && handles.bitCount() == expectedHandles.bitCount();
        t.expect(expectedEncoded && refused && retried,
                 std::string("CELLSTYLEMAP rejects omitted ") + mutation.first + " and retries");
    }
    unsigned allocationFailures = 0u;
    bool reachedFailureFreeOffset = false;
    for (long failAt = 0; failAt < 256; ++failAt) {
        CellStyleMapCodecProbe attempt = source;
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        body.putBitLong(0x5A17u);
        strings.putVariableText(version, "retry-string-sentinel");
        handles.putHandle(expectedHandle);
        const auto bodyBefore = body.data();
        const auto stringsBefore = strings.data();
        const auto handlesBefore = handles.data();
        const std::size_t handleOccurrencesBefore =
            handles.handleOccurrences().size();
        const std::uint64_t bodyBitsBefore = body.bitCount();
        const std::uint64_t stringBitsBefore = strings.bitCount();
        const std::uint64_t handleBitsBefore = handles.bitCount();
        allocationFailureCountdown = failAt;
        bool encoded = false;
        bool threw = false;
        try {
            encoded = attempt.encodeDwg(version, &body, &strings, &handles);
        } catch (const std::bad_alloc&) {
            threw = true;
        }
        allocationFailureCountdown = -1;
        if (encoded && !threw) {
            reachedFailureFreeOffset = body.data() == expectedBody.data()
                && strings.data() == expectedStrings.data()
                && handles.data() == expectedHandles.data()
                && handles.handleOccurrences().size()
                    == expectedHandles.handleOccurrences().size()
                && body.bitCount() == expectedBody.bitCount()
                && strings.bitCount() == expectedStrings.bitCount()
                && handles.bitCount() == expectedHandles.bitCount();
            break;
        }
        ++allocationFailures;
        const bool rolledBack = body.data() == bodyBefore
            && strings.data() == stringsBefore
            && handles.data() == handlesBefore
            && handles.handleOccurrences().size()
                == handleOccurrencesBefore
            && body.bitCount() == bodyBitsBefore
            && strings.bitCount() == stringBitsBefore
            && handles.bitCount() == handleBitsBefore
            && attempt.m_cellStyles.size() == source.m_cellStyles.size()
            && attempt.m_cellStyles[1].m_contentFormat.m_valueFormatString
                == source.m_cellStyles[1].m_contentFormat.m_valueFormatString
            && attempt.m_cellStyles[1].m_borders.size()
                == source.m_cellStyles[1].m_borders.size();
        const bool retried = attempt.encodeDwg(
                version, &body, &strings, &handles)
            && body.data() == expectedBody.data()
            && strings.data() == expectedStrings.data()
            && handles.data() == expectedHandles.data()
            && handles.handleOccurrences().size()
                == expectedHandles.handleOccurrences().size()
            && body.bitCount() == expectedBody.bitCount()
            && strings.bitCount() == expectedStrings.bitCount()
            && handles.bitCount() == expectedHandles.bitCount();
        if (!rolledBack || !retried) {
            std::cerr << "CELLSTYLEMAP allocation sweep failed at offset "
                      << failAt << ", threw=" << threw
                      << ", encoded=" << encoded
                      << ", rollback=" << rolledBack
                      << ", retry=" << retried
                      << ", body=" << (body.data() == bodyBefore) << '/'
                      << body.data().size() << '/' << bodyBefore.size()
                      << ", strings=" << (strings.data() == stringsBefore)
                      << '/' << strings.data().size() << '/'
                      << stringsBefore.size()
                      << ", handles=" << (handles.data() == handlesBefore)
                      << '/' << handles.data().size() << '/'
                      << handlesBefore.size()
                      << ", handleOccurrences="
                      << handles.handleOccurrences().size() << '/'
                      << handleOccurrencesBefore
                      << ", styles=" << attempt.m_cellStyles.size()
                      << '/' << source.m_cellStyles.size()
                      << ", formatMatches="
                      << (attempt.m_cellStyles.size() > 1u
                          && attempt.m_cellStyles[1].m_contentFormat
                                 .m_valueFormatString
                              == source.m_cellStyles[1].m_contentFormat
                                     .m_valueFormatString) << '\n';
            break;
        }
    }
    t.expect(expectedEncoded && allocationFailures > 0u
                 && reachedFailureFreeOffset,
             "AC1021 CELLSTYLEMAP allocation failures roll back all buffers and retry on the same object");
    CellStyleMapCodecProbe aliasedSource = source;
    CellStyleMapCodecProbe defaultRoutedSource = source;
    dwgBufferW aliasedBuffer(&codec), defaultRoutedBuffer(&codec);
    const bool aliasRoutingMatches =
        aliasedSource.encodeDwg(version, &aliasedBuffer, &aliasedBuffer,
                                &aliasedBuffer)
        && defaultRoutedSource.encodeDwg(
            version, &defaultRoutedBuffer, nullptr, nullptr)
        && aliasedBuffer.data() == defaultRoutedBuffer.data()
        && aliasedBuffer.bitCount() == defaultRoutedBuffer.bitCount();
    t.expect(aliasRoutingMatches,
             "AC1021 CELLSTYLEMAP staging preserves aliased output-buffer routing");
    std::cout << "AC1021 CELLSTYLEMAP allocation rollback/retry: "
              << allocationFailures << " injected failures, same-object retries PASS\n";
}

void testCellStyleMapDwgEncodeRoundTrip(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1021;
    CellStyleMapCodecProbe source;
    source.handle = 0xA100u;
    source.parentHandle = 0xA200u;
    source.reactorHandles = {0xA210u};
    source.xDictHandle = 0xA300u;
    source.setDwgCommonObjectState(1, 0, false);

    DRW_TableStyleCellStyle title;
    title.m_type = 1;
    title.m_id = 1;
    title.m_styleClass = 2;
    title.m_name = "Title";

    DRW_TableStyleCellStyle custom;
    custom.m_type = 2;
    custom.m_hasData = true;
    custom.m_propertyOverrideFlags = 0x401u;
    custom.m_mergeFlags = 0x8000u;
    custom.m_backgroundColor = 256;
    custom.m_backgroundColorCmc.m_rgb = 0x123456;
    custom.m_contentLayout = 3u;
    custom.m_contentFormat.m_propertyOverrideFlags = 0x141u;
    custom.m_contentFormat.m_propertyFlags = 0x100u;
    custom.m_contentFormat.m_valueDataType = 1;
    custom.m_contentFormat.m_valueUnitType = 2;
    custom.m_contentFormat.m_valueFormatString = "0.000";
    custom.m_contentFormat.m_rotation = 0.25;
    custom.m_contentFormat.m_blockScale = 2.0;
    custom.m_contentFormat.m_cellAlignment = 5;
    custom.m_contentFormat.m_contentColor = 7;
    custom.m_contentFormat.m_textStyleHandle = 0xA400u;
    custom.m_contentFormat.m_textHeight = 2.5;
    custom.m_marginOverrideFlags = 1;
    custom.m_verticalMargin = 1.25;
    custom.m_horizontalMargin = 2.5;
    custom.m_bottomMargin = 3.75;
    custom.m_rightMargin = 5.0;
    custom.m_marginHorizontalSpacing = 6.25;
    custom.m_marginVerticalSpacing = 7.5;
    custom.m_id = 101;
    custom.m_styleClass = 1;
    custom.m_name = "Generated custom style";

    DRW_TableStyleBorder topBorder;
    topBorder.m_edgeFlags = 1;
    topBorder.m_propertyOverrideFlags = 0x11;
    topBorder.m_borderType = 2;
    topBorder.m_color = 256;
    topBorder.m_colorCmc.m_rgb = 0xABCDEF;
    topBorder.m_lineWeight = -2;
    topBorder.m_lineTypeHandle = 0xA500u;
    topBorder.m_visible = 1;
    topBorder.m_doubleLineSpacing = 0.75;
    custom.m_borders.push_back(topBorder);
    custom.m_borders.emplace_back(); // zero-edge slot has no trailing payload
    DRW_TableStyleBorder rightBorder;
    rightBorder.m_edgeFlags = 2;
    rightBorder.m_color = 3;
    rightBorder.m_lineWeight = 5;
    rightBorder.m_doubleLineSpacing = 1.25;
    custom.m_borders.push_back(rightBorder);

    DRW_TableStyleCellStyle data;
    data.m_type = 3;
    data.m_id = 102;
    data.m_styleClass = 0;
    data.m_name = "Generated data style";
    source.m_cellStyles = {title, custom, data};

    DRW_TextCodec codec;
    codec.setVersion(version, false);
    testCellStyleMapEncodingRollback(t, version, codec, source);
    for (bool missing : {false, true}) {
        auto map = source;
        map.setDwgCommonObjectState(1, missing, false);
        map.xDictHandle = 0;
        map.m_cellStyles[1].m_contentFormat.m_textStyleHandle = 0;
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const auto& refs = handles.handleOccurrences();
        t.expect(map.encodeDwg(version, &body, &strings, &handles)
                     && refs.size() == (missing ? 5u : 6u) && refs[2].code == 0u
                     && refs[refs.size() - 3].code == 0u && refs.back().code == 0u,
                 "standalone CELLSTYLEMAP retains untyped nulls");
        DRW_Header header;
        dwgWriter21 writer(nullptr, &header);
        DRW::DwgObjectFrameReceipt frame;
        const auto& wire = frame.occurrences;
        t.expect(writer.writeCellStyleMap(map) && writer.getLastDwgObjectFrame(frame)
                     && wire.size() == refs.size() + 1u && wire.size() >= 6u
                     && wire[1].token.reference == map.parentHandle && wire[2].token.reference == 0xA210u
                     && (missing || (wire[3].token.code == 3 && !wire[3].token.reference))
                     && wire[wire.size() - 3].token.code == 5 && !wire[wire.size() - 3].token.reference
                     && wire[wire.size() - 2].token.code == 5 && wire[wire.size() - 2].token.reference == 0xA500u
                     && wire.back().token.code == 5 && !wire.back().token.reference,
                 "R2007 CELLSTYLEMAP owner, reactor, extension, text style and active borders");
    }

    t.expect(source.validateDwgPayload(version),
             "AC1021 CELLSTYLEMAP validates a complete generated style set");
    t.expect(!source.validateDwgPayload(DRW::AC1024),
             "CELLSTYLEMAP DWG encoder keeps later version conversion gated");

    TableStyleFrame frame;
    const bool built = makeEncodedTableObjectFrame(version, source, frame);
    t.expect(built,
             "AC1021 CELLSTYLEMAP encoder creates a generated object frame");
    if (built) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        CellStyleMapCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read && input.isGood(),
                 "AC1021 CELLSTYLEMAP encoded frame parses successfully");
        if (read && input.isGood()) {
            dwgBufferW roleBody(&codec), roleStrings(&codec), roleHandles(&codec);
            const bool handlesEncoded = source.encodeDwg(
                version, &roleBody, &roleStrings, &roleHandles);
            t.expect(handlesEncoded,
                     "AC1021 CELLSTYLEMAP role-control handle stream builds");
            const std::uint64_t handleStreamStartBit =
                static_cast<std::uint64_t>(frame.bytes.size()) * 8u
                - frame.handleBits;
            for (const auto& field :
                 {std::pair<const char*, std::uint64_t>{"text-style", 0xA400u},
                  {"border-linetype", 0xA500u}}) {
                const auto occurrence = std::find_if(
                    roleHandles.handleOccurrences().begin(),
                    roleHandles.handleOccurrences().end(),
                    [&field](const DRW::DwgHandleWriteOccurrence& item) {
                        return item.reference == field.second
                            && item.code == DRW::DwgHardPointer;
                    });
                const bool occurrenceFound = handlesEncoded
                    && occurrence != roleHandles.handleOccurrences().end();
                t.expect(occurrenceFound,
                         std::string("AC1021 CELLSTYLEMAP ") + field.first
                             + " handle occurrence is identified");
                if (!occurrenceFound)
                    continue;
                for (const std::uint8_t wrongRole :
                     {DRW::DwgSoftPointer, DRW::DwgHardOwnership,
                      DRW::DwgSoftOwnership}) {
                    std::vector<std::uint8_t> malformedBytes = frame.bytes;
                    const std::uint64_t roleBit = handleStreamStartBit
                        + occurrence->startBit;
                    const bool roleByteAvailable = roleBit % 8u == 0u
                        && roleBit / 8u < malformedBytes.size();
                    t.expect(roleByteAvailable,
                             "AC1021 CELLSTYLEMAP handle role byte is bounded");
                    if (!roleByteAvailable)
                        continue;
                    std::uint8_t& roleByte = malformedBytes[
                        static_cast<std::size_t>(roleBit / 8u)];
                    roleByte = static_cast<std::uint8_t>(
                        (wrongRole << 4u) | (roleByte & 0x0Fu));
                    CellStyleMapCodecProbe retryable;
                    dwgBuffer malformed(malformedBytes.data(),
                                        malformedBytes.size(), &codec);
                    const bool rejected = !retryable.parseDwg(
                        version, &malformed, frame.handleBits);
                    t.expect(rejected && !malformed.isGood()
                                 && retryable.handle == 0u
                                 && retryable.m_cellStyles.empty(),
                             std::string("AC1021 CELLSTYLEMAP rejects wrong ")
                                 + field.first + " role atomically");
                    dwgBuffer corrected(frame.bytes.data(), frame.bytes.size(),
                                        &codec);
                    t.expect(retryable.parseDwg(
                                 version, &corrected, frame.handleBits)
                                 && corrected.isGood()
                                 && retryable.handle == source.handle
                                 && retryable.m_cellStyles.size() == 3u,
                             "AC1021 CELLSTYLEMAP accepts corrected role on same object");
                }
            }
        }
        t.expect(parsed.handle == source.handle
                     && parsed.parentHandle == source.parentHandle,
                 "AC1021 CELLSTYLEMAP object and parent handles round-trip");
        t.expect(parsed.reactorHandles == source.reactorHandles,
                 "AC1021 CELLSTYLEMAP reactor handles round-trip");
        t.expect(parsed.xDictHandle == source.xDictHandle,
                 "AC1021 CELLSTYLEMAP extension-dictionary handle round-trips");
        t.expect(parsed.m_cellStyles.size() == 3u,
                 "AC1021 CELLSTYLEMAP emits all generated styles");
        if (read && input.isGood() && parsed.m_cellStyles.size() == 3u) {
            const DRW_TableStyleCellStyle& parsedTitle =
                parsed.m_cellStyles[0];
            const DRW_TableStyleCellStyle& parsedCustom =
                parsed.m_cellStyles[1];
            const DRW_TableStyleCellStyle& parsedData =
                parsed.m_cellStyles[2];
            const bool titleIdentity = parsedTitle.m_type == title.m_type
                && !parsedTitle.m_hasData
                && parsedTitle.m_id == title.m_id
                && parsedTitle.m_styleClass == title.m_styleClass
                && parsedTitle.m_name == title.m_name;
            const bool customIdentity = parsedCustom.m_type == custom.m_type
                && parsedCustom.m_hasData
                && parsedCustom.m_propertyOverrideFlags
                    == custom.m_propertyOverrideFlags
                && parsedCustom.m_mergeFlags == custom.m_mergeFlags
                && parsedCustom.m_backgroundColor == custom.m_backgroundColor
                && parsedCustom.m_backgroundColorCmc.m_rgb
                    == custom.m_backgroundColorCmc.m_rgb
                && parsedCustom.m_contentLayout == custom.m_contentLayout
                && parsedCustom.m_contentFormat.m_valueFormatString
                    == custom.m_contentFormat.m_valueFormatString
                && parsedCustom.m_contentFormat.m_textStyleHandle
                    == custom.m_contentFormat.m_textStyleHandle
                && parsedCustom.m_contentFormat.m_textHeight
                    == custom.m_contentFormat.m_textHeight
                && parsedCustom.m_id == custom.m_id
                && parsedCustom.m_styleClass == custom.m_styleClass
                && parsedCustom.m_name == custom.m_name;
            const bool dataIdentity = parsedData.m_id == data.m_id
                && parsedData.m_styleClass == data.m_styleClass
                && parsedData.m_name == data.m_name;
            const bool content = parsedCustom.m_contentFormat.m_valueDataType
                    == custom.m_contentFormat.m_valueDataType
                && parsedCustom.m_contentFormat.m_valueUnitType
                    == custom.m_contentFormat.m_valueUnitType
                && parsedCustom.m_contentFormat.m_propertyOverrideFlags
                    == custom.m_contentFormat.m_propertyOverrideFlags
                && parsedCustom.m_contentFormat.m_propertyFlags
                    == custom.m_contentFormat.m_propertyFlags
                && parsedCustom.m_contentFormat.m_rotation
                    == custom.m_contentFormat.m_rotation
                && parsedCustom.m_contentFormat.m_blockScale
                    == custom.m_contentFormat.m_blockScale
                && parsedCustom.m_contentFormat.m_cellAlignment
                    == custom.m_contentFormat.m_cellAlignment
                && parsedCustom.m_contentFormat.m_contentColor
                    == custom.m_contentFormat.m_contentColor;
            const bool margins = parsedCustom.m_marginOverrideFlags
                    == custom.m_marginOverrideFlags
                && parsedCustom.m_verticalMargin == custom.m_verticalMargin
                && parsedCustom.m_horizontalMargin
                    == custom.m_horizontalMargin
                && parsedCustom.m_bottomMargin == custom.m_bottomMargin
                && parsedCustom.m_rightMargin == custom.m_rightMargin
                && parsedCustom.m_marginHorizontalSpacing
                    == custom.m_marginHorizontalSpacing
                && parsedCustom.m_marginVerticalSpacing
                    == custom.m_marginVerticalSpacing;
            const bool topBorderRoundTrip = !parsedCustom.m_borders.empty()
                && parsedCustom.m_borders[0].m_edgeFlags == 1
                && parsedCustom.m_borders[0].m_propertyOverrideFlags
                    == topBorder.m_propertyOverrideFlags
                && parsedCustom.m_borders[0].m_borderType
                    == topBorder.m_borderType
                && parsedCustom.m_borders[0].m_lineWeight
                    == topBorder.m_lineWeight
                && parsedCustom.m_borders[0].m_lineTypeHandle == 0xA500u
                && parsedCustom.m_borders[0].m_visible == topBorder.m_visible
                && parsedCustom.m_borders[0].m_doubleLineSpacing
                    == topBorder.m_doubleLineSpacing
                && parsedCustom.m_borders[0].m_colorCmc.m_rgb
                    == topBorder.m_colorCmc.m_rgb
                ;
            const bool zeroEdgeRoundTrip = parsedCustom.m_borders.size() == 3u
                && parsedCustom.m_borders[1].m_edgeFlags == 0;
            const bool rightBorderRoundTrip = parsedCustom.m_borders.size() == 3u
                && parsedCustom.m_borders[2].m_edgeFlags == 2
                && parsedCustom.m_borders[2].m_lineWeight == 5;
            t.expect(titleIdentity,
                     "AC1021 CELLSTYLEMAP title style identity and name round-trip");
            t.expect(customIdentity,
                     "AC1021 CELLSTYLEMAP custom style identity and name round-trip");
            t.expect(dataIdentity,
                     "AC1021 CELLSTYLEMAP data style identity and name round-trip");
            t.expect(content,
                     "AC1021 CELLSTYLEMAP content-format values and text-style handle round-trip");
            t.expect(margins,
                     "AC1021 CELLSTYLEMAP six overridden margins round-trip");
            t.expect(topBorderRoundTrip,
                     "AC1021 CELLSTYLEMAP top border properties and linetype handle round-trip");
            t.expect(zeroEdgeRoundTrip,
                     "AC1021 CELLSTYLEMAP zero-edge border omits its payload");
            t.expect(rightBorderRoundTrip,
                     "AC1021 CELLSTYLEMAP right border fields round-trip");
        }
    }

    // Exercise the complete common value-type/unit/alignment product through
    // the separately serialized AC1021 CELLSTYLEMAP object, including its
    // detached strings and hard-pointer handles.
    std::size_t admittedCombinations = 0u;
    for (const std::int32_t dataType :
         {0, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512}) {
        for (const std::int32_t unitType : {0, 1, 2, 4, 8}) {
            for (std::int32_t alignment = 1; alignment <= 9; ++alignment) {
                CellStyleMapCodecProbe combination = source;
                DRW_TableStyleContentFormat& format =
                    combination.m_cellStyles[1].m_contentFormat;
                format.m_valueDataType = dataType;
                format.m_valueUnitType = unitType;
                format.m_cellAlignment = alignment;
                TableStyleFrame combinationFrame;
                if (!makeEncodedTableObjectFrame(
                        version, combination, combinationFrame)) {
                    t.expect(false,
                        "generated CELLSTYLEMAP enum combination encodes");
                    continue;
                }
                DRW_TextCodec combinationCodec;
                combinationCodec.setVersion(version, false);
                dwgBuffer input(combinationFrame.bytes.data(),
                                combinationFrame.bytes.size(),
                                &combinationCodec);
                CellStyleMapCodecProbe parsed;
                if (!parsed.parseDwg(version, &input,
                                     combinationFrame.handleBits)) {
                    t.expect(false,
                        "generated CELLSTYLEMAP enum combination parses");
                    continue;
                }
                const DRW_TableStyleContentFormat& decoded =
                    parsed.m_cellStyles[1].m_contentFormat;
                t.expect(input.isGood() && decoded.m_valueDataType == dataType
                             && decoded.m_valueUnitType == unitType
                             && decoded.m_cellAlignment == alignment
                             && decoded.m_valueFormatString
                                 == format.m_valueFormatString
                             && decoded.m_textStyleHandle
                                 == format.m_textStyleHandle,
                         "CELLSTYLEMAP enum combination survives object readback");
                ++admittedCombinations;
            }
        }
    }
    t.expect(admittedCombinations == 495u,
             "all 495 ODA-listed AC1021 CELLSTYLEMAP enum combinations round-trip");

    CellStyleMapCodecProbe invalid = source;
    invalid.m_cellStyles[1].m_contentFormat.m_valueUnitType = 0x10;
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    body.putBitLong(77);
    strings.putVariableText(version, "sentinel");
    dwgHandle sentinelHandle;
    sentinelHandle.code = DRW::DwgSoftPointer;
    sentinelHandle.size = 1;
    sentinelHandle.ref = 0xAAu;
    sentinelHandle.ref64 = 0xAAu;
    handles.putHandle(sentinelHandle);
    const auto bodyBefore = body.data();
    const auto stringsBefore = strings.data();
    const auto handlesBefore = handles.data();
    const std::uint64_t bodyBitsBefore = body.bitCount();
    const std::uint64_t stringBitsBefore = strings.bitCount();
    const std::uint64_t handleBitsBefore = handles.bitCount();
    const bool invalidEncoded = invalid.encodeDwg(
        version, &body, &strings, &handles);
    t.expect(!invalidEncoded && !invalid.validateDwgPayload(version)
                 && body.data() == bodyBefore
                 && strings.data() == stringsBefore
                 && handles.data() == handlesBefore
                 && body.bitCount() == bodyBitsBefore
                 && strings.bitCount() == stringBitsBefore
                 && handles.bitCount() == handleBitsBefore,
             "AC1021 CELLSTYLEMAP rejects unqualified DWG unit types before mutating output buffers");

    CellStyleMapCodecProbe invalidAutoScale = source;
    invalidAutoScale.m_cellStyles[1].m_contentFormat.m_propertyOverrideFlags
        &= ~std::uint32_t{0x100u};
    const bool invalidAutoScaleEncoded = invalidAutoScale.encodeDwg(
        version, &body, &strings, &handles);
    t.expect(!invalidAutoScaleEncoded
                 && !invalidAutoScale.validateDwgPayload(version)
                 && body.data() == bodyBefore
                 && strings.data() == stringsBefore
                 && handles.data() == handlesBefore
                 && body.bitCount() == bodyBitsBefore
                 && strings.bitCount() == stringBitsBefore
                 && handles.bitCount() == handleBitsBefore,
             "AC1021 CELLSTYLEMAP rejects an AutoScale value without its override bit before mutating output buffers");
}

void testTableStyleDwgEncodeAllocationRollback(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const std::uint32_t cellOwner : {0u, 0xA204u}) {
            TableStyleCodecProbe source;
            source.setR24AllocationProfile();
            source.reactorHandles = {0xA202u};
            source.xDictHandle = 0xA203u;
            source.setDwgCommonObjectState(1, 0, false);
            source.m_unknownHandle = cellOwner;
            dwgBufferW body, strings, handles;
            const bool encoded = source.encodeDwg(version, &body, &strings, &handles);
            auto bytes = handles.data();
            dwgBuffer input(bytes.data(), bytes.size());
            const auto owner = input.getHandle();
            const auto reactor = input.getHandle();
            const auto xdict = input.getHandle();
            const auto tableCellOwner = input.getHandle();
            t.expect(encoded && input.isGood()
                         && owner.code == DRW::DwgSoftPointer && owner.ref == 0xA200u
                         && reactor.code == DRW::DwgSoftPointer && reactor.ref == 0xA202u
                         && xdict.code == DRW::DwgHardOwnership && xdict.ref == 0xA203u
                         && tableCellOwner.code == DRW::DwgHardOwnership
                         && tableCellOwner.ref == cellOwner
                         && input.getPosition() == bytes.size(),
                     "R24 TABLESTYLE writes a typed hard-owner slot, including null");
        }
    }
    const auto runProfile = [&t](DRW::Version version) {
        TableStyleFrame frame;
        std::array<std::uint64_t, 3> unitOffsets{};
        const std::string label = version == DRW::AC1021
            ? "AC1021 legacy TABLESTYLE" : "AC1032 R24 TABLESTYLE";
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        TableStyleCodecProbe source;
        if (version == DRW::AC1021) {
            const bool built = makeLegacyTableStyleFrame(
                {{1, 2, 4}}, frame, unitOffsets);
            t.expect(built, label + " allocation profile builds");
            if (!built)
                return;
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            const bool parsed = source.parseDwg(
                version, &input, frame.handleBits);
            t.expect(parsed && input.isGood(), label + " profile parses");
            if (!parsed || !input.isGood())
                return;
        } else {
            source.setR24AllocationProfile();
        }

        dwgBufferW expectedBody(&codec), expectedStrings(&codec),
            expectedHandles(&codec);
        dwgHandle seedHandle;
        seedHandle.code = DRW::DwgSoftPointer;
        seedHandle.size = 1u;
        seedHandle.ref = 0xAAu;
        seedHandle.ref64 = 0xAAu;
        expectedBody.putRawChar8(0x5Au);
        expectedStrings.putVariableText(version, "retry-string-sentinel");
        expectedHandles.putHandle(seedHandle);
        TableStyleCodecProbe cleanSource = source;
        const bool expectedEncoded = cleanSource.encodeDwg(
            version, &expectedBody, &expectedStrings, &expectedHandles);

        if (version >= DRW::AC1024) {
            TableStyleCodecProbe attempt = source;
            attempt.m_tableCellStyle.m_contentFormat.m_textStyleHandle = 0x123u;
            dwgBufferW body(&codec), strings(&codec), handles(&codec);
            body.putRawChar8(0x5Au);
            strings.putVariableText(version, "retry-string-sentinel");
            handles.putHandle(seedHandle);
            const auto oldBody = body.data(), oldStrings = strings.data(), oldHandles = handles.data();
            const auto bodyBits = body.bitCount(), stringBits = strings.bitCount(), handleBits = handles.bitCount();
            const bool refused = !attempt.encodeDwg(version, &body, &strings, &handles)
                && body.data() == oldBody && strings.data() == oldStrings && handles.data() == oldHandles
                && body.bitCount() == bodyBits && strings.bitCount() == stringBits
                && handles.bitCount() == handleBits && handles.handleOccurrences().size() == 1u;
            attempt = source;
            const bool retried = attempt.encodeDwg(version, &body, &strings, &handles)
                && body.data() == expectedBody.data() && strings.data() == expectedStrings.data()
                && handles.data() == expectedHandles.data() && body.bitCount() == expectedBody.bitCount()
                && strings.bitCount() == expectedStrings.bitCount() && handles.bitCount() == expectedHandles.bitCount();
            t.expect(expectedEncoded && refused && retried,
                     label + " rejects absent cell-style payload and retries");
        }

        unsigned failures = 0u;
        bool reachedFailureFreeOffset = false;
        bool rollbackAndRetry = true;
        for (long failAt = 0; failAt < 512; ++failAt) {
            TableStyleCodecProbe attempt = source;
            dwgBufferW body(&codec), strings(&codec), handles(&codec);
            body.putRawChar8(0x5Au);
            strings.putVariableText(version, "retry-string-sentinel");
            handles.putHandle(seedHandle);
            const auto bodyBefore = body.data();
            const auto stringsBefore = strings.data();
            const auto handlesBefore = handles.data();
            const std::size_t handleCountBefore =
                handles.handleOccurrences().size();
            const std::uint64_t bodyBitsBefore = body.bitCount();
            const std::uint64_t stringBitsBefore = strings.bitCount();
            const std::uint64_t handleBitsBefore = handles.bitCount();

            allocationFailureCountdown = failAt;
            bool encoded = false;
            bool threw = false;
            try {
                encoded = attempt.encodeDwg(
                    version, &body, &strings, &handles);
            } catch (const std::bad_alloc&) {
                threw = true;
            }
            const long countdownAfter = allocationFailureCountdown.exchange(-1);
            if (countdownAfter >= 0) {
                reachedFailureFreeOffset = encoded && !threw
                    && body.data() == expectedBody.data()
                    && strings.data() == expectedStrings.data()
                    && handles.data() == expectedHandles.data()
                    && handles.handleOccurrences().size()
                        == expectedHandles.handleOccurrences().size()
                    && body.bitCount() == expectedBody.bitCount()
                    && strings.bitCount() == expectedStrings.bitCount()
                    && handles.bitCount() == expectedHandles.bitCount();
                break;
            }

            ++failures;
            const bool rolledBack = !encoded && !threw
                && body.data() == bodyBefore
                && strings.data() == stringsBefore
                && handles.data() == handlesBefore
                && handles.handleOccurrences().size() == handleCountBefore
                && body.bitCount() == bodyBitsBefore
                && strings.bitCount() == stringBitsBefore
                && handles.bitCount() == handleBitsBefore;
            const bool retried = attempt.encodeDwg(
                    version, &body, &strings, &handles)
                && body.data() == expectedBody.data()
                && strings.data() == expectedStrings.data()
                && handles.data() == expectedHandles.data()
                && handles.handleOccurrences().size()
                    == expectedHandles.handleOccurrences().size()
                && body.bitCount() == expectedBody.bitCount()
                && strings.bitCount() == expectedStrings.bitCount()
                && handles.bitCount() == expectedHandles.bitCount();
            rollbackAndRetry = rollbackAndRetry && rolledBack && retried;
            if (!rolledBack || !retried)
                break;
        }
        t.expect(expectedEncoded && failures > 0u && reachedFailureFreeOffset
                     && rollbackAndRetry,
                 label + " encoder rolls back allocation failures and retries exactly");
        dwgBufferW aliasedExpected(&codec), aliasedActual(&codec);
        TableStyleCodecProbe cleanAliased = source;
        TableStyleCodecProbe attemptAliased = source;
        const bool aliasExpected = cleanAliased.encodeDwg(
            version, &aliasedExpected, &aliasedExpected, &aliasedExpected);
        const bool aliasActual = attemptAliased.encodeDwg(
            version, &aliasedActual, &aliasedActual, &aliasedActual);
        t.expect(aliasExpected && aliasActual
                     && aliasedActual.data() == aliasedExpected.data()
                     && aliasedActual.handleOccurrences().size()
                         == aliasedExpected.handleOccurrences().size()
                     && aliasedActual.bitCount() == aliasedExpected.bitCount(),
                 label + " preserves all-stream alias routing");
        std::cout << label << " allocation failures=" << failures
                  << " rollback/retry="
                  << (rollbackAndRetry && reachedFailureFreeOffset
                          ? "PASS" : "FAIL") << '\n';
    };

    runProfile(DRW::AC1021);
    runProfile(DRW::AC1032);
}

void testTableStyleContentFormatEnumDomains(TestContext& t) {
    constexpr std::array<DRW::Version, 3> versions{{
        DRW::AC1024, DRW::AC1027, DRW::AC1032
    }};
    struct Case {
        std::int32_t valueDataType;
        std::int32_t valueUnitType;
        std::int32_t cellAlignment;
        bool expectedRead;
    };
    std::vector<Case> cases;
    for (const std::int32_t value :
         {0, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512})
        cases.push_back({value, 0, 1, true});
    for (const std::int32_t value : {-1, 3, 5, 513})
        cases.push_back({value, 0, 1, false});
    for (const std::int32_t value : {0, 1, 2, 4, 8})
        cases.push_back({0, value, 1, true});
    for (const std::int32_t value : {-1, 3, 5, 16})
        cases.push_back({0, value, 1, false});
    for (std::int32_t value = 1; value <= 9; ++value)
        cases.push_back({0, 0, value, true});
    for (const std::int32_t value : {-1, 0, 10})
        cases.push_back({0, 0, value, false});

    for (const DRW::Version version : versions) {
        for (const Case& item : cases) {
            TableStyleFrame frame;
            const bool built = makeTableStyleContentFormatFrame(
                version, item.valueDataType, item.valueUnitType,
                item.cellAlignment, frame);
            const std::string label = "TABLESTYLE content format "
                + std::to_string(version) + "/"
                + std::to_string(item.valueDataType) + "/"
                + std::to_string(item.valueUnitType) + "/"
                + std::to_string(item.cellAlignment);
            t.expect(built, label + " generated frame builds");
            if (!built)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            TableStyleCodecProbe parsed;
            if (!item.expectedRead) {
                parsed.m_name = "stale-name";
                parsed.handle = 0xFFFFu;
            }
            const bool read = parsed.parseDwg(version, &input,
                                              frame.handleBits);
            t.expect(read == item.expectedRead,
                     label + " follows the ODA value/unit/alignment domains");
            if (item.expectedRead) {
                const DRW_TableStyleContentFormat& format =
                    parsed.m_tableCellStyle.m_contentFormat;
                t.expect(input.isGood() && parsed.handle == 0xA100u
                             && format.m_valueDataType == item.valueDataType
                             && format.m_valueUnitType == item.valueUnitType
                             && format.m_cellAlignment == item.cellAlignment
                             && format.m_valueFormatString == "0.00"
                             && parsed.m_tableCellStyle.m_id == 4,
                         label + " retains enums and trailing identity");
            } else {
                t.expect(!input.isGood() && parsed.handle == 0u
                             && parsed.m_name.empty()
                             && parsed.m_tableCellStyle.m_contentFormat
                                    .m_valueDataType == 0,
                         label + " refuses atomically and clears prior typed state");
            }
        }
    }

    // Exercise interactions between all ODA-listed enum values, rather than
    // only varying one field while the other two remain at a default.
    std::size_t admittedCombinations = 0u;
    for (const DRW::Version version : versions) {
        for (const std::int32_t dataType :
             {0, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512}) {
            for (const std::int32_t unitType : {0, 1, 2, 4, 8}) {
                for (std::int32_t alignment = 1; alignment <= 9;
                     ++alignment) {
                    TableStyleFrame frame;
                    const bool built = makeTableStyleContentFormatFrame(
                        version, dataType, unitType, alignment, frame);
                    if (!built) {
                        t.expect(false,
                            "generated TABLESTYLE enum combination builds");
                        continue;
                    }
                    DRW_TextCodec codec;
                    codec.setVersion(version, false);
                    dwgBuffer input(frame.bytes.data(), frame.bytes.size(),
                                    &codec);
                    TableStyleCodecProbe parsed;
                    if (!parsed.parseDwg(version, &input, frame.handleBits)) {
                        t.expect(false,
                            "ODA-listed TABLESTYLE enum combination parses");
                        continue;
                    }
                    const DRW_TableStyleContentFormat& format =
                        parsed.m_tableCellStyle.m_contentFormat;
                    t.expect(input.isGood() && format.m_valueDataType == dataType
                                 && format.m_valueUnitType == unitType
                                 && format.m_cellAlignment == alignment,
                             "TABLESTYLE enum combination retains all values");
                    ++admittedCombinations;
                }
            }
        }
    }
    t.expect(admittedCombinations == 1485u,
             "all 1,485 ODA-listed R2010+ enum combinations parse");
}

void testTableStyleHandleWidths(TestContext& t) {
    struct Case { std::uint64_t reference; std::uint8_t role; bool accepted; };
    const Case cases[] = {
        {UINT64_C(0x100000123), DRW::DwgHardPointer, false},
        {UINT64_C(0x100000000), DRW::DwgNullReference, false},
        {UINT64_C(0x123), DRW::DwgHardPointer, true},
    };
    for (const auto version : {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const bool border : {false, true}) {
            TableStyleCodecProbe parsed;
            for (const auto& item : cases) {
                TableStyleFrame frame;
                const bool built = makeTableStyleFrame(
                    version, 5, 1u, frame, 0u, 0u, 0u, 0u, 0u,
                    true, 1u, 0u, 1, 0, 4, 2, false, 101, 1, 0, 0,
                    1, 0u, border ? DRW::DwgHardPointer : item.role,
                    border ? item.role : DRW::DwgHardPointer,
                    item.reference, border, 5);
                t.expect(built, "R2010+ TABLESTYLE width vector builds");
                if (!built) continue;
                DRW_TextCodec codec; codec.setVersion(version, false);
                dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
                const bool ok = parsed.parseDwg(version, &input, frame.handleBits);
                t.expect(ok == item.accepted, "R2010+ TABLESTYLE refuses wide target");
                if (ok) {
                    const auto& style = parsed.m_tableCellStyle;
                    const auto ref = border ? style.m_borders.at(0).m_lineTypeHandle
                                            : style.m_contentFormat.m_textStyleHandle;
                    t.expect(ref == item.reference, "R2010+ TABLESTYLE retains zero-extended target");
                } else {
                    t.expect(parsed.handle == 0u && parsed.m_name.empty(),
                             "R2010+ TABLESTYLE resets failed parse");
                }
            }
        }
    }
    for (const bool border : {false, true}) {
        CellStyleMapCodecProbe parsed;
        for (const auto& item : cases) {
            TableStyleFrame frame;
            const bool built = makeAc1018CellStyleMapFrame(
                frame, 4, 0, border ? DRW::DwgHardPointer : item.role,
                border ? item.role : DRW::DwgHardPointer,
                item.reference, border, 5);
            t.expect(built, "AC1018 CELLSTYLEMAP width vector builds");
            if (!built) continue;
            DRW_TextCodec codec; codec.setVersion(DRW::AC1018, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            const bool ok = parsed.parseDwg(DRW::AC1018, &input, frame.handleBits);
            t.expect(ok == item.accepted, "AC1018 CELLSTYLEMAP refuses wide target");
            if (ok) {
                const auto& style = parsed.m_cellStyles.at(0);
                const auto ref = border ? style.m_borders.at(0).m_lineTypeHandle
                                        : style.m_contentFormat.m_textStyleHandle;
                t.expect(ref == item.reference, "AC1018 CELLSTYLEMAP retains zero-extended target");
            } else {
                t.expect(parsed.handle == 0u && parsed.m_cellStyles.empty(),
                         "AC1018 CELLSTYLEMAP resets failed parse");
            }
        }
    }
    for (const auto version : {DRW::AC1018, DRW::AC1021}) {
        TableStyleCodecProbe parsed;
        for (const auto& item : cases) {
            TableStyleFrame frame;
            std::array<std::uint64_t, 3> offsets{};
            const bool built = version == DRW::AC1018
                ? makeAc1018LegacyTableStyleFrame(frame, -1, DRW::DwgHardPointer,
                                                   1, item.reference, item.role)
                : makeLegacyTableStyleFrame({{0, 1, 8}}, frame, offsets, -1,
                    DRW::DwgHardPointer, {{1, 1, 1}}, {{0, 0, 0}}, nullptr,
                    1, item.reference, item.role);
            t.expect(built, "legacy TABLESTYLE width vector builds");
            if (!built) continue;
            DRW_TextCodec codec; codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            const bool ok = parsed.parseDwg(version, &input, frame.handleBits);
            t.expect(ok == item.accepted, "legacy TABLESTYLE refuses wide target");
            if (ok) {
                t.expect(parsed.m_rowStyles.at(1).m_textStyleHandle == item.reference,
                         "legacy TABLESTYLE retains zero-extended target");
            } else
                t.expect(parsed.handle == 0u && parsed.m_rowStyles.empty(),
                         "legacy TABLESTYLE resets failed parse");
        }
    }
}

void testTableStyleHandleRoles(TestContext& t) {
    testTableStyleHandleWidths(t);
    const auto parseAc1018 = [](CellStyleMapCodecProbe& parsed,
                                const TableStyleFrame& frame) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1018, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        return parsed.parseDwg(DRW::AC1018, &input, frame.handleBits)
            && input.isGood();
    };
    for (const std::uint8_t wrongRole :
         {DRW::DwgSoftPointer, DRW::DwgHardOwnership,
          DRW::DwgSoftOwnership}) {
        for (const bool borderHandle : {false, true}) {
            TableStyleFrame valid;
            TableStyleFrame malformed;
            const bool built = makeAc1018CellStyleMapFrame(valid)
                && makeAc1018CellStyleMapFrame(
                    malformed, 4, 0,
                    borderHandle ? DRW::DwgHardPointer : wrongRole,
                    borderHandle ? wrongRole : DRW::DwgHardPointer);
            t.expect(built, "AC1018 CELLSTYLEMAP role vectors build");
            if (!built)
                continue;

            CellStyleMapCodecProbe parsed;
            const bool validRead = parseAc1018(parsed, valid);
            t.expect(validRead && parsed.m_cellStyles.size() == 1u,
                     "AC1018 CELLSTYLEMAP accepts hard-pointer handle profile");
            if (!validRead)
                continue;
            const bool malformedRejected = !parseAc1018(parsed, malformed);
            t.expect(malformedRejected && parsed.handle == 0u
                         && parsed.m_cellStyles.empty(),
                     std::string("AC1018 CELLSTYLEMAP rejects wrong ")
                         + (borderHandle ? "border-linetype" : "text-style")
                         + " handle role atomically");
            t.expect(parseAc1018(parsed, valid)
                         && parsed.m_cellStyles.size() == 1u,
                     "AC1018 CELLSTYLEMAP retries corrected role on same object");
        }
    }

    const auto makeR24Frame = [](DRW::Version version,
                                 std::uint8_t textRole,
                                 std::uint8_t lineTypeRole,
                                 TableStyleFrame& frame) {
        return makeTableStyleFrame(
            version, 5, 1u, frame,
            0u, 0u, 0u, 0u, 0u, true, 1u, 0u, 1, 0, 4, 2,
            false, 101, 1, 0, 0, 1, 0u, textRole, lineTypeRole);
    };
    for (const DRW::Version version :
         {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const std::uint8_t wrongRole :
             {DRW::DwgSoftPointer, DRW::DwgHardOwnership,
              DRW::DwgSoftOwnership}) {
            for (const bool borderHandle : {false, true}) {
                TableStyleFrame valid;
                TableStyleFrame malformed;
                const bool built = makeR24Frame(
                    version, DRW::DwgHardPointer, DRW::DwgHardPointer, valid)
                    && makeR24Frame(
                        version,
                        borderHandle ? DRW::DwgHardPointer : wrongRole,
                        borderHandle ? wrongRole : DRW::DwgHardPointer,
                        malformed);
                t.expect(built, "R2010+ TABLESTYLE role vectors build");
                if (!built)
                    continue;

                const auto parse = [version](TableStyleCodecProbe& parsed,
                                             const TableStyleFrame& frame) {
                    DRW_TextCodec codec;
                    codec.setVersion(version, false);
                    dwgBuffer input(frame.bytes.data(), frame.bytes.size(),
                                    &codec);
                    return parsed.parseDwg(version, &input,
                                           frame.handleBits) && input.isGood();
                };
                TableStyleCodecProbe parsed;
                const bool validRead = parse(parsed, valid);
                t.expect(validRead && parsed.handle == 0xA100u
                             && parsed.m_tableCellStyle.m_borders.size() == 1u,
                         "R2010+ TABLESTYLE accepts hard-pointer handle profile");
                if (!validRead)
                    continue;
                const bool malformedRejected = !parse(parsed, malformed);
                t.expect(malformedRejected && parsed.handle == 0u
                             && parsed.m_name.empty()
                             && parsed.m_tableCellStyle.m_borders.empty(),
                         std::string("R2010+ TABLESTYLE rejects wrong ")
                             + (borderHandle ? "border-linetype" : "text-style")
                             + " handle role atomically");
                t.expect(parse(parsed, valid) && parsed.handle == 0xA100u
                             && parsed.m_tableCellStyle.m_borders.size() == 1u,
                         "R2010+ TABLESTYLE retries corrected role on same object");
            }
        }
    }
}

void testLegacyTableStyleShortSelectors(TestContext& t) {
    struct Case {
        std::array<int, 3> alignments;
        std::array<int, 3> lineweights;
        std::array<int, 3> expectedWeights;
        std::array<std::uint8_t, 6> selectors;
    };
    const std::array<Case, 4> cases{{
        {{{0, 128, 256}}, {{-1, 128, 256}}, {{-1, 128, 256}},
          {{2, 0, 1, 1, 3, 3}}},
        {{{65535, 255, 1}}, {{-32768, 255, 1}}, {{-32768, 255, 1}},
          {{0, 0, 1, 1, 1, 1}}},
        {{{140, 158, 200}}, {{140, 158, 200}}, {{140, 158, 200}},
          {{1, 1, 1, 1, 1, 1}}},
        {{{211, 0, 256}}, {{211, -2, -3}}, {{211, -2, -3}},
          {{1, 1, 2, 0, 3, 0}}},
    }};
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1021, false);
    bool sawUnaligned = false;
    bool sawUnalignedHighSignedByte = false;
    for (const auto& item : cases) {
        TableStyleFrame frame;
        std::array<std::uint64_t, 3> unitOffsets{};
        std::array<std::uint64_t, 6> shortOffsets{};
        if (!makeLegacyTableStyleFrame({{0, 1, 8}}, frame, unitOffsets,
                                       -1, DRW::DwgHardPointer,
                                       item.alignments, item.lineweights,
                                       &shortOffsets)) {
            t.expect(false, "legacy TABLESTYLE short-selector frame builds");
            continue;
        }
        for (std::size_t i = 0; i < shortOffsets.size(); ++i) {
            dwgBuffer walk(frame.bytes.data(), frame.bytes.size(), &codec);
            const auto offset = shortOffsets[i];
            sawUnaligned = sawUnaligned || (offset % 8u != 0u);
            if (i % 2u == 1u && item.selectors[i] == 1u
                && item.lineweights[i / 2u] >= 128
                && item.lineweights[i / 2u] <= 255 && offset % 8u != 0u)
                sawUnalignedHighSignedByte = true;
            const bool seek = walk.setPosition(offset / 8u);
            walk.setBitPos(static_cast<std::uint8_t>(offset % 8u));
            t.expect(seek && walk.isGood() && walk.get2Bits() == item.selectors[i],
                     "TABLESTYLE generated signed/unsigned selector matches wire");
        }
        TableStyleCodecProbe parsed;
        const auto read = [&](const std::vector<std::uint8_t>& bytes) {
            dwgBuffer input(bytes.data(), bytes.size(), &codec);
            return parsed.parseDwg(DRW::AC1021, &input, frame.handleBits)
                && input.isGood();
        };
        const bool ok = read(frame.bytes);
        t.expect(ok && parsed.m_rowStyles.size() == 3u,
                 "TABLESTYLE signed/unsigned selector frame parses");
        if (ok && parsed.m_rowStyles.size() == 3u) {
            for (std::size_t i = 0; i < 3u; ++i) {
                const auto& row = parsed.m_rowStyles[i];
                t.expect(row.m_textAlignment == item.alignments[i]
                             && row.m_borders.size() == 6u
                             && row.m_borders[0].m_lineWeight == item.expectedWeights[i]
                             && row.m_valueUnitType == (i == 0u ? 0 : i == 1u ? 1 : 8),
                         "TABLESTYLE preserves short interpretation and following fields");
            }
        }
        auto truncated = frame.bytes;
        truncated.resize(static_cast<std::size_t>((shortOffsets[5] + 1u) / 8u));
        t.expect(!read(truncated) && read(frame.bytes),
                 "TABLESTYLE truncated frame refuses and same model retries");
    }
    t.expect(sawUnaligned, "TABLESTYLE short selectors include unaligned fields");
    t.expect(sawUnalignedHighSignedByte,
             "TABLESTYLE high-byte signed field includes an unaligned selector-01");
}

void testLegacyTableStyleUnitTypeDomains(TestContext& t) {
    struct Case {
        std::array<std::int32_t, 3> units;
        bool expectedRead;
    };
    const std::array<Case, 7> cases{{
        {{{0, 1, 8}}, true},
        {{{1, 2, 4}}, true},
        {{{2, 4, 0}}, true},
        {{{4, 8, 1}}, true},
        {{{8, 0, 2}}, true},
        {{{3, 1, 8}}, false},
        {{{16, 1, 8}}, false},
    }};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        std::array<std::uint64_t, 3> unitOffsets{};
        const bool built = makeLegacyTableStyleFrame(
            item.units, frame, unitOffsets);
        const std::string label = "AC1021 legacy TABLESTYLE unit types "
            + std::to_string(item.units[0]) + "/"
            + std::to_string(item.units[1]) + "/"
            + std::to_string(item.units[2]);
        t.expect(built, label + " generated legacy frame builds");
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        TableStyleCodecProbe parsed;
        parsed.m_name = "stale-name";
        parsed.handle = 0xFFFFu;
        const bool read = parsed.parseDwg(
            DRW::AC1021, &input, frame.handleBits);
        t.expect(read == item.expectedRead,
                 label + " follows ODA §20.4.99 wire values");
        if (item.expectedRead) {
            t.expect(input.isGood() && parsed.handle == 0xA100u
                         && parsed.parentHandle == 0xA200u
                         && parsed.m_name == "Generated legacy table style"
                         && parsed.m_rowStyles.size() == 3u,
                     label + " preserves the legacy table and common fields");
            if (parsed.m_rowStyles.size() == item.units.size()) {
                for (std::size_t index = 0; index < item.units.size(); ++index) {
                    const DRW_TableStyleRowStyle& row =
                        parsed.m_rowStyles[index];
                    t.expect(row.m_valueUnitType == item.units[index]
                                 && row.m_valueDataType == 0
                                 && row.m_valueFormatString == "0.00",
                             label + " retains row "
                                 + std::to_string(index)
                                 + " and its following fields");
                }
            }
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.m_name.empty()
                         && parsed.m_rowStyles.empty(),
                     label + " refuses atomically and clears stale state");

            TableStyleFrame followingFrame;
            std::array<std::uint64_t, 3> followingUnitOffsets{};
            const bool followingBuilt = makeLegacyTableStyleFrame(
                {{0, 4, 8}}, followingFrame, followingUnitOffsets);
            t.expect(followingBuilt,
                     label + " following valid frame builds independently");
            if (followingBuilt) {
                dwgBuffer followingInput(followingFrame.bytes.data(),
                                         followingFrame.bytes.size(), &codec);
                TableStyleCodecProbe following;
                const bool followingRead = following.parseDwg(
                    DRW::AC1021, &followingInput,
                    followingFrame.handleBits);
                t.expect(followingRead && followingInput.isGood()
                             && following.m_rowStyles.size() == 3u
                             && following.m_rowStyles[0].m_valueUnitType == 0
                             && following.m_rowStyles[1].m_valueUnitType == 4
                             && following.m_rowStyles[2].m_valueUnitType == 8,
                         label + " leaves the next valid record parseable");
            }
        }
    }
}

void testLegacyTableStyleRowTextStyleHandleRole(TestContext& t) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1021, false);
    for (const std::uint8_t wrongRole :
         {DRW::DwgSoftPointer, DRW::DwgHardOwnership,
          DRW::DwgSoftOwnership}) {
        TableStyleFrame valid;
        TableStyleFrame malformed;
        std::array<std::uint64_t, 3> validUnitOffsets{};
        std::array<std::uint64_t, 3> malformedUnitOffsets{};
        const bool built = makeLegacyTableStyleFrame(
                {{0, 4, 8}}, valid, validUnitOffsets)
            && makeLegacyTableStyleFrame(
                {{0, 4, 8}}, malformed, malformedUnitOffsets, 1,
                wrongRole);
        t.expect(built,
                 "AC1021 legacy TABLESTYLE row-role vectors build from scratch");
        if (!built)
            continue;

        TableStyleCodecProbe parsed;
        dwgBuffer validInput(valid.bytes.data(), valid.bytes.size(), &codec);
        const bool validRead = parsed.parseDwg(
            DRW::AC1021, &validInput, valid.handleBits);
        t.expect(validRead && validInput.isGood()
                     && parsed.m_rowStyles.size() == 3u,
                 "AC1021 legacy TABLESTYLE reads hard-pointer row text styles");
        if (!validRead)
            continue;

        dwgBuffer malformedInput(malformed.bytes.data(),
                                 malformed.bytes.size(), &codec);
        const bool rejected = !parsed.parseDwg(
            DRW::AC1021, &malformedInput, malformed.handleBits);
        t.expect(rejected && !malformedInput.isGood()
                     && parsed.handle == 0u && parsed.m_name.empty()
                     && parsed.m_rowStyles.empty(),
                 "AC1021 legacy TABLESTYLE rejects a wrong row text-style role atomically");

        dwgBuffer retryInput(valid.bytes.data(), valid.bytes.size(), &codec);
        t.expect(parsed.parseDwg(DRW::AC1021, &retryInput, valid.handleBits)
                     && retryInput.isGood() && parsed.handle == 0xA100u
                     && parsed.m_rowStyles.size() == 3u,
                 "AC1021 legacy TABLESTYLE accepts corrected row role on same object");
    }

    codec.setVersion(DRW::AC1018, false);
    for (const std::uint8_t wrongRole :
         {DRW::DwgSoftPointer, DRW::DwgHardOwnership,
          DRW::DwgSoftOwnership}) {
        TableStyleFrame valid;
        TableStyleFrame malformed;
        const bool built = makeAc1018LegacyTableStyleFrame(valid)
            && makeAc1018LegacyTableStyleFrame(malformed, 1, wrongRole);
        t.expect(built,
                 "AC1018 legacy TABLESTYLE inline row-role vectors build from scratch");
        if (!built)
            continue;

        TableStyleCodecProbe parsed;
        dwgBuffer validInput(valid.bytes.data(), valid.bytes.size(), &codec);
        const bool validRead = parsed.parseDwg(
            DRW::AC1018, &validInput, valid.handleBits);
        t.expect(validRead && validInput.isGood()
                     && parsed.m_rowStyles.size() == 3u,
                 "AC1018 legacy TABLESTYLE reads hard-pointer row text styles");
        if (!validRead)
            continue;

        dwgBuffer malformedInput(malformed.bytes.data(),
                                 malformed.bytes.size(), &codec);
        const bool rejected = !parsed.parseDwg(
            DRW::AC1018, &malformedInput, malformed.handleBits);
        t.expect(rejected && !malformedInput.isGood()
                     && parsed.handle == 0u && parsed.m_name.empty()
                     && parsed.m_rowStyles.empty(),
                 "AC1018 legacy TABLESTYLE rejects wrong inline row role atomically");

        dwgBuffer retryInput(valid.bytes.data(), valid.bytes.size(), &codec);
        t.expect(parsed.parseDwg(DRW::AC1018, &retryInput, valid.handleBits)
                     && retryInput.isGood() && parsed.handle == 0xA100u
                     && parsed.m_rowStyles.size() == 3u,
                 "AC1018 legacy TABLESTYLE accepts corrected inline role on same object");
    }
}

bool replaceMLeaderStyleLeaderCmcMethod(dwgBufferW& bodyData,
                                        DRW_TextCodec* codec,
                                        std::uint8_t method) {
    dwgBuffer wire(bodyData.data().data(), bodyData.size(), codec);
    (void)wire.getBitShort(); // styleVersion
    (void)wire.getBitShort(); // contentType
    (void)wire.getBitShort(); // drawMLeaderOrder
    (void)wire.getBitShort(); // drawLeaderOrder
    (void)wire.getBitLong(); // maxLeaderPoints
    (void)wire.getBitDouble(); // firstSegmentAngle
    (void)wire.getBitDouble(); // secondSegmentAngle
    (void)wire.getBitShort(); // leaderType
    if (!wire.isGood() || wire.getBitShort() != 0u
        || wire.get2Bits() != 0)
        return false;

    const std::uint64_t rawPayloadBit = wire.getPosition() * 8u
        + wire.getBitPos();
    const std::uint32_t packedColor = static_cast<std::uint32_t>(
        wire.getRawLong32());
    if (!wire.isGood() || (packedColor >> 24u) != dwgColor::ACIS)
        return false;
    const std::uint64_t methodBit = rawPayloadBit + 24u;
    std::vector<std::uint8_t>& bytes = bodyData.data();
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(bytes.size()) * 8u;
    if (methodBit > totalBits || 8u > totalBits - methodBit)
        return false;
    for (std::uint64_t index = 0; index < 8u; ++index) {
        const std::uint64_t bit = methodBit + index;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        const bool value =
            (method & (1u << (7u - static_cast<unsigned>(index)))) != 0u;
        std::uint8_t& byte = bytes[static_cast<std::size_t>(bit >> 3u)];
        byte = value ? static_cast<std::uint8_t>(byte | mask)
                     : static_cast<std::uint8_t>(byte & ~mask);
    }
    return true;
}

bool mutateMLeaderStyleLeaderCmc(dwgBufferW& bodyData,
                                 DRW_TextCodec* codec,
                                 bool mutateIndex, std::uint16_t index,
                                 std::uint8_t flags) {
    dwgBuffer wire(bodyData.data().data(), bodyData.size(), codec);
    (void)wire.getBitShort(); // styleVersion
    (void)wire.getBitShort(); // contentType
    (void)wire.getBitShort(); // drawMLeaderOrder
    (void)wire.getBitShort(); // drawLeaderOrder
    (void)wire.getBitLong(); // maxLeaderPoints
    (void)wire.getBitDouble(); // firstSegmentAngle
    (void)wire.getBitDouble(); // secondSegmentAngle
    (void)wire.getBitShort(); // leaderType
    const std::uint64_t indexStartBit = wire.getPosition() * 8u
        + wire.getBitPos();
    if (!wire.isGood() || wire.getBitShort() != 0u)
        return false;
    (void)wire.getBitLong(); // packed method/value
    const std::uint64_t flagsStartBit = wire.getPosition() * 8u
        + wire.getBitPos();
    (void)wire.getRawChar8();
    if (!wire.isGood())
        return false;

    std::vector<std::uint8_t>& bytes = bodyData.data();
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(bytes.size()) * 8u;
    const auto writeBits = [&bytes, totalBits](
            std::uint64_t startBit, std::uint64_t value,
            unsigned width) {
        if (startBit > totalBits || width > totalBits - startBit)
            return false;
        for (unsigned bitIndex = 0; bitIndex < width; ++bitIndex) {
            const std::uint64_t bit = startBit + bitIndex;
            const std::uint8_t mask = static_cast<std::uint8_t>(
                1u << (7u - static_cast<unsigned>(bit & 7u)));
            const bool set = (value
                & (std::uint64_t{1} << (width - bitIndex - 1u))) != 0u;
            std::uint8_t& byte = bytes[static_cast<std::size_t>(bit >> 3u)];
            byte = set ? static_cast<std::uint8_t>(byte | mask)
                       : static_cast<std::uint8_t>(byte & ~mask);
        }
        return true;
    };

    // Zero is represented by the two-bit BS tag 10; 256 is the equally sized
    // tag 11, allowing a structurally aligned nonzero-index parser control.
    if (mutateIndex && index != 256u)
        return false;
    return (!mutateIndex || writeBits(indexStartBit, 0b11u, 2u))
        && writeBits(flagsStartBit, flags, 8u);
}

bool makeDimstyleFrame(DRW::Version version,
                       const DimstyleCodecProbe& source,
                       const dwgBufferW& bodyData,
                       const dwgBufferW& stringData,
                       const dwgBufferW& handleData,
                       DimstyleFrame& frame,
                       bool handleDataIncludesCommonPrefix = true) {
    dwgBufferW object;
    object.putObjType(version, 69u); // ODA AcDbDimStyle table-record type
    const bool explicitObjectSize =
        version > DRW::AC1014 && version < DRW::AC1024;
    const std::uint64_t objectSizeBit = object.bitCount();
    if (explicitObjectSize)
        object.putRawLong32(0u);
    dwgHandle ownHandle;
    ownHandle.ref = source.handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(static_cast<std::int32_t>(source.reactorHandles.size()));
    if (version > DRW::AC1015)
        object.putBit(source.extensionDictionaryFlag());
    if (version > DRW::AC1024)
        object.putBit(0u); // no AcDs data
    appendBits(object, bodyData);
    object.alignToByte();

    if (version > DRW::AC1018) {
        dwgBufferW strings = stringData;
        strings.alignToByte();
        if (!strings.data().empty())
            object.putBytes(strings.data().data(), strings.size());
        for (int bit = 0; bit < 7; ++bit)
            object.putBit(0u);
        const std::uint64_t stringBitSize = strings.size() * 8u + 7u;
        if (stringBitSize > std::numeric_limits<std::uint16_t>::max())
            return false;
        object.putRawShort16(static_cast<std::uint16_t>(stringBitSize));
        object.putBit(1u); // bounded R2007+ string stream
        object.alignToByte();
    }

    dwgBufferW handles;
    dwgHandle parent;
    parent.code = source.parentHandle == 0 ? 0 : DRW::DwgSoftPointer;
    parent.ref = source.parentHandle;
    parent.ref64 = source.parentHandle;
    handles.putHandle(parent);
    dwgHandle xdict;
    handles.putHandle(xdict);
    if (handleDataIncludesCommonPrefix) {
        dwgBuffer commonPrefix(handleData.data().data(), handleData.size());
        (void)commonPrefix.getHandle(); // encoded parent
        for (std::size_t index = 0u;
             index < source.reactorHandles.size(); ++index)
            (void)commonPrefix.getHandle();
        if (source.extensionDictionaryFlag() != 1u)
            (void)commonPrefix.getHandle();
        const std::uint64_t classHandleStart =
            commonPrefix.getPosition() * 8u + commonPrefix.getBitPos();
        if (!commonPrefix.isGood() || classHandleStart > handleData.bitCount())
            return false;
        dwgBufferW classHandles;
        for (std::uint64_t bit = classHandleStart;
             bit < handleData.bitCount(); ++bit) {
            const std::uint8_t value = static_cast<std::uint8_t>(
                (handleData.data()[static_cast<std::size_t>(bit / 8u)]
                 >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
            classHandles.putBit(value);
        }
        appendBits(handles, classHandles);
    } else {
        appendBits(handles, handleData);
    }
    dwgHandle sentinel;
    sentinel.code = DRW::DwgHardPointer;
    sentinel.ref = 0xCAFEu;
    handles.putHandle(sentinel);
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    if (explicitObjectSize)
        object.patchRawLong32AtBit(
            objectSizeBit, static_cast<std::uint32_t>(object.bitCount()));
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    frame.handleStartBit = object.bitCount();
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

struct VportHandleField {
    std::string name;
    std::uint8_t role = 0u;
    std::uint32_t target = 0u;
};

struct VportHandleFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t handleStartBit {0};
};

std::vector<VportHandleField> vportHandleFieldsFor(
    DRW::Version version, const VportCodecProbe& source) {
    std::vector<VportHandleField> fields;
    fields.push_back({"control", DRW::DwgSoftPointer, source.parentHandle});
    for (std::size_t index = 0u; index < source.reactorHandles.size(); ++index)
        fields.push_back({"reactor[" + std::to_string(index) + "]",
                          DRW::DwgSoftPointer,
                          source.reactorHandles[index]});
    if (source.extensionDictionaryFlag() != 1u)
        fields.push_back({"xdict", DRW::DwgHardOwnership,
                          source.xDictHandle});
    fields.push_back({"xrefBlock", DRW::DwgHardPointer,
                      source.xrefBlockHandle.ref});
    if (version > DRW::AC1018) {
        fields.push_back({"background", DRW::DwgSoftPointer,
                          source.backgroundHandle});
        fields.push_back({"visualStyle", DRW::DwgHardPointer,
                          source.visualStyleHandle});
        fields.push_back({"sun", DRW::DwgHardOwnership, source.m_sunHandle});
    }
    if (version > DRW::AC1014) {
        fields.push_back({"namedUcs", DRW::DwgHardPointer,
                          source.namedUcsHandle});
        fields.push_back({"baseUcs", DRW::DwgHardPointer,
                          source.baseUcsHandle});
    }
    return fields;
}
}
