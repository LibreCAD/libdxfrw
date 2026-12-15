namespace {
void testMLeaderStyleCmcRetainedVariants(
        TestContext& t, DRW_TextCodec& codec,
        const MLeaderStyleCodecProbe& source) {
    MLeaderStyleCodecProbe flaggedEmpty = source;
    flaggedEmpty.leaderColorName.clear();
    dwgBufferW emptyBody(&codec), emptyStrings(&codec), emptyHandles(&codec);
    const bool emptyEncoded = flaggedEmpty.encodeDwg(
        DRW::AC1024, &emptyBody, &emptyStrings, &emptyHandles);
    MLeaderStyleFrame emptyFrame;
    const bool emptyFramed = emptyEncoded && makeMLeaderStyleFrame(
        DRW::AC1024, flaggedEmpty, emptyBody, emptyStrings, emptyHandles,
        emptyFrame);
    t.expect(emptyFramed,
             "flagged-empty MLEADERSTYLE CMC name frame builds");
    if (emptyFramed) {
        dwgBuffer emptyInput(emptyFrame.bytes.data(), emptyFrame.bytes.size(),
                             &codec);
        MLeaderStyleCodecProbe emptyParsed;
        const bool emptyRead = emptyParsed.parseDwg(
            DRW::AC1024, &emptyInput, emptyFrame.handleBits);
        t.expect(emptyRead && emptyInput.isGood()
                     && emptyParsed.leaderColorName.empty()
                     && emptyParsed.leaderColorBookName
                         == flaggedEmpty.leaderColorBookName
                     && emptyParsed.leaderColorDwgFlags == 3u
                     && emptyParsed.leaderColorDwgIndex == 0u
                     && emptyParsed.leaderColorDwgMetadataPresent
                     && emptyParsed.leaderLineWeight
                         == flaggedEmpty.leaderLineWeight
                     && emptyParsed.parentHandle
                         == flaggedEmpty.parentHandle,
                 "MLEADERSTYLE preserves a flagged-empty name and adjacent fields");
        if (emptyRead) {
            MLeaderStyleCodecProbe emptyCopy(emptyParsed);
            MLeaderStyleCodecProbe emptyAssignment;
            emptyAssignment = emptyParsed;
            t.expect(emptyCopy.leaderColorDwgFlags == 3u
                         && emptyCopy.leaderColorName.empty()
                         && emptyAssignment.leaderColorDwgFlags == 3u
                         && emptyAssignment.leaderColorName.empty(),
                     "MLEADERSTYLE copy and assignment preserve flagged-empty CMC state");
            dwgBufferW rewriteBody(&codec), rewriteStrings(&codec),
                rewriteHandles(&codec);
            const bool rewritten = emptyAssignment.encodeDwg(
                DRW::AC1024, &rewriteBody, &rewriteStrings,
                &rewriteHandles);
            dwgBuffer rewrittenWire(rewriteBody.data().data(),
                                    rewriteBody.size(), &codec);
            (void)rewrittenWire.getBitShort();
            (void)rewrittenWire.getBitShort();
            (void)rewrittenWire.getBitShort();
            (void)rewrittenWire.getBitShort();
            (void)rewrittenWire.getBitLong();
            (void)rewrittenWire.getBitDouble();
            (void)rewrittenWire.getBitDouble();
            (void)rewrittenWire.getBitShort();
            const std::uint16_t rewrittenIndex = rewrittenWire.getBitShort();
            (void)rewrittenWire.getBitLong();
            const std::uint8_t rewrittenFlags = rewrittenWire.getRawChar8();
            t.expect(rewritten && rewrittenWire.isGood()
                         && rewrittenIndex == 0u && rewrittenFlags == 3u,
                     "MLEADERSTYLE DWG rewrite retains flagged-empty name bit");
        }
    }

    MLeaderStyleCodecProbe nonzeroIndex = source;
    dwgBufferW indexBody(&codec), indexStrings(&codec), indexHandles(&codec);
    bool indexEncoded = nonzeroIndex.encodeDwg(
        DRW::AC1024, &indexBody, &indexStrings, &indexHandles);
    indexEncoded = indexEncoded && mutateMLeaderStyleLeaderCmc(
        indexBody, &codec, true, 256u,
        nonzeroIndex.leaderColorDwgFlags);
    MLeaderStyleFrame indexFrame;
    const bool indexFramed = indexEncoded && makeMLeaderStyleFrame(
        DRW::AC1024, nonzeroIndex, indexBody, indexStrings, indexHandles,
        indexFrame);
    t.expect(indexFramed,
             "generated nonzero-index MLEADERSTYLE frame builds");
    if (indexFramed) {
        dwgBuffer indexInput(indexFrame.bytes.data(), indexFrame.bytes.size(),
                             &codec);
        MLeaderStyleCodecProbe indexParsed;
        const bool indexRead = indexParsed.parseDwg(
            DRW::AC1024, &indexInput, indexFrame.handleBits);
        t.expect(indexRead && indexInput.isGood()
                     && indexParsed.leaderColorDwgIndex == 256u
                     && indexParsed.leaderColorDwgFlags
                         == source.leaderColorDwgFlags
                     && indexParsed.leaderLineWeight
                         == source.leaderLineWeight
                     && indexParsed.parentHandle == source.parentHandle,
                 "MLEADERSTYLE parser retains nonzero reserved index without losing alignment");
        dwgBufferW rejectedBody(&codec), rejectedStrings(&codec),
            rejectedHandles(&codec);
        const bool indexReplayed = indexParsed.encodeDwg(
            DRW::AC1024, &rejectedBody, &rejectedStrings,
            &rejectedHandles);
        t.expect(!indexReplayed && rejectedBody.bitCount() == 0u
                     && rejectedStrings.bitCount() == 0u
                     && rejectedHandles.bitCount() == 0u,
                 "MLEADERSTYLE refuses retained nonzero reserved index before output");
    }

    MLeaderStyleCodecProbe unknownFlags = source;
    unknownFlags.leaderColorName.clear();
    unknownFlags.leaderColorBookName.clear();
    unknownFlags.leaderColorDwgFlags = 0u;
    unknownFlags.leaderColorDwgMetadataPresent = true;
    dwgBufferW flagsBody(&codec), flagsStrings(&codec), flagsHandles(&codec);
    bool flagsEncoded = unknownFlags.encodeDwg(
        DRW::AC1024, &flagsBody, &flagsStrings, &flagsHandles);
    flagsEncoded = flagsEncoded && mutateMLeaderStyleLeaderCmc(
        flagsBody, &codec, false, 0u, 0x80u);
    MLeaderStyleFrame flagsFrame;
    const bool flagsFramed = flagsEncoded && makeMLeaderStyleFrame(
        DRW::AC1024, unknownFlags, flagsBody, flagsStrings, flagsHandles,
        flagsFrame);
    t.expect(flagsFramed,
             "generated unknown-flags MLEADERSTYLE frame builds");
    if (flagsFramed) {
        dwgBuffer flagsInput(flagsFrame.bytes.data(), flagsFrame.bytes.size(),
                             &codec);
        MLeaderStyleCodecProbe flagsParsed;
        const bool flagsRead = flagsParsed.parseDwg(
            DRW::AC1024, &flagsInput, flagsFrame.handleBits);
        t.expect(flagsRead && flagsInput.isGood()
                     && flagsParsed.leaderColorDwgFlags == 0x80u
                     && flagsParsed.leaderColorDwgIndex == 0u
                     && flagsParsed.leaderLineWeight
                         == unknownFlags.leaderLineWeight
                     && flagsParsed.parentHandle
                         == unknownFlags.parentHandle,
                 "MLEADERSTYLE parser retains unknown CMC flags and alignment");
        dwgBufferW rejectedBody(&codec), rejectedStrings(&codec),
            rejectedHandles(&codec);
        const bool flagsReplayed = flagsParsed.encodeDwg(
            DRW::AC1024, &rejectedBody, &rejectedStrings,
            &rejectedHandles);
        t.expect(!flagsReplayed && rejectedBody.bitCount() == 0u
                     && rejectedStrings.bitCount() == 0u
                     && rejectedHandles.bitCount() == 0u,
                 "MLEADERSTYLE refuses retained unknown flags before output");
    }

}

void testMLeaderStyleCmcValidationAndLifecycle(
        TestContext& t, DRW_TextCodec& codec) {
    for (unsigned field = 0; field < 3u; ++field) {
        DRW_MLeaderStyle invalid;
        int* scalar = field == 0u ? &invalid.leaderColor
            : field == 1u ? &invalid.textColor : &invalid.blockColor;
        std::int32_t* rgb = field == 0u ? &invalid.leaderColorRgb
            : field == 1u ? &invalid.textColorRgb : &invalid.blockColorRgb;
        *scalar = 256;
        *rgb = 0x01000000;
        dwgBufferW invalidBody(&codec), invalidStrings(&codec),
            invalidHandles(&codec);
        const bool invalidEncoded = invalid.encodeDwg(
            DRW::AC1024, &invalidBody, &invalidStrings, &invalidHandles);
        t.expect(!invalidEncoded && invalidBody.bitCount() == 0u
                     && invalidStrings.bitCount() == 0u
                     && invalidHandles.bitCount() == 0u,
                 "MLEADERSTYLE refuses out-of-range CMC RGB before output");
    }

    DRW_MLeaderStyle inconsistent;
    inconsistent.leaderColor = 7;
    inconsistent.leaderColorRgb = 0x00123456;
    dwgBufferW invalidBody(&codec), invalidStrings(&codec), invalidHandles(&codec);
    const bool inconsistentEncoded = inconsistent.encodeDwg(
        DRW::AC1024, &invalidBody, &invalidStrings, &invalidHandles);
    t.expect(!inconsistentEncoded && invalidBody.bitCount() == 0u
                 && invalidStrings.bitCount() == 0u
                 && invalidHandles.bitCount() == 0u,
             "MLEADERSTYLE refuses a non-normalized scalar with CMC RGB");

    MLeaderStyleCodecProbe namedWithoutStrings;
    namedWithoutStrings.leaderColorName = "cannot-be-placed";
    dwgBufferW noStringBody(&codec), noStringHandles(&codec);
    const bool missingStringsEncoded = namedWithoutStrings.encodeDwg(
        DRW::AC1024, &noStringBody, nullptr, &noStringHandles);
    t.expect(!missingStringsEncoded && noStringBody.bitCount() == 0u
                 && noStringHandles.bitCount() == 0u,
             "MLEADERSTYLE refuses named CMC output without a detached string stream");

    MLeaderStyleCodecProbe invalidScalar;
    invalidScalar.leaderColor = 257;
    dwgBufferW scalarBody(&codec), scalarStrings(&codec), scalarHandles(&codec);
    const bool invalidScalarEncoded = invalidScalar.encodeDwg(
        DRW::AC1024, &scalarBody, &scalarStrings, &scalarHandles);
    t.expect(!invalidScalarEncoded && scalarBody.bitCount() == 0u
                 && scalarStrings.bitCount() == 0u
                 && scalarHandles.bitCount() == 0u,
             "MLEADERSTYLE refuses CMC scalar outside the DWG color domain before output");

    struct MLeaderStyleCmcRefs {
        int* scalar;
        std::int32_t* rgb;
        UTF8STRING* name;
        std::uint8_t* method;
        std::uint8_t* flags;
        std::uint16_t* index;
        bool* metadataPresent;
    };
    const auto cmcRefs = [](DRW_MLeaderStyle& style) {
        return std::array<MLeaderStyleCmcRefs, 3>{{
            {&style.leaderColor, &style.leaderColorRgb,
             &style.leaderColorName, &style.leaderColorDwgMethod,
             &style.leaderColorDwgFlags, &style.leaderColorDwgIndex,
             &style.leaderColorDwgMetadataPresent},
            {&style.textColor, &style.textColorRgb, &style.textColorName,
             &style.textColorDwgMethod, &style.textColorDwgFlags,
             &style.textColorDwgIndex, &style.textColorDwgMetadataPresent},
            {&style.blockColor, &style.blockColorRgb, &style.blockColorName,
             &style.blockColorDwgMethod, &style.blockColorDwgFlags,
             &style.blockColorDwgIndex, &style.blockColorDwgMetadataPresent}
        }};
    };
    using InvalidCmcMutation = std::function<void(MLeaderStyleCmcRefs&)>;
    const std::array<InvalidCmcMutation, 6> invalidCmcMutations{{
        [](MLeaderStyleCmcRefs& color) {
            *color.metadataPresent = true;
            *color.index = 1u;
        },
        [](MLeaderStyleCmcRefs& color) {
            *color.metadataPresent = true;
            *color.flags = 0x80u;
        },
        [](MLeaderStyleCmcRefs& color) {
            *color.metadataPresent = true;
            *color.name = "not-flagged";
        },
        [](MLeaderStyleCmcRefs& color) {
            *color.scalar = 7;
            *color.method = dwgColor::FOREGROUND;
            *color.metadataPresent = true;
        },
        [](MLeaderStyleCmcRefs& color) {
            *color.metadataPresent = true;
        },
        [](MLeaderStyleCmcRefs& color) {
            *color.scalar = 256;
            *color.method = dwgColor::ACIS;
            *color.metadataPresent = true;
        }
    }};
    for (unsigned field = 0; field < 3u; ++field) {
        for (const InvalidCmcMutation& mutation : invalidCmcMutations) {
            DRW_MLeaderStyle invalidMetadata;
            MLeaderStyleCmcRefs color = cmcRefs(invalidMetadata)[field];
            mutation(color);
            dwgBufferW badBody(&codec), badStrings(&codec), badHandles(&codec);
            const bool badEncoded = invalidMetadata.encodeDwg(
                DRW::AC1024, &badBody, &badStrings, &badHandles);
            t.expect(!badEncoded && badBody.bitCount() == 0u
                         && badStrings.bitCount() == 0u
                         && badHandles.bitCount() == 0u,
                     "MLEADERSTYLE refuses malformed CMC provenance before output for each color slot");
        }
    }

    MLeaderStyleCodecProbe flaggedEmptyWithoutStrings;
    flaggedEmptyWithoutStrings.leaderColor = 0;
    flaggedEmptyWithoutStrings.leaderColorDwgMethod = dwgColor::BYBLOCK;
    flaggedEmptyWithoutStrings.leaderColorDwgFlags = 1u;
    flaggedEmptyWithoutStrings.leaderColorDwgMetadataPresent = true;
    dwgBufferW noEmptyStringBody(&codec), noEmptyStringHandles(&codec);
    const bool flaggedEmptyWithoutStreamEncoded =
        flaggedEmptyWithoutStrings.encodeDwg(
            DRW::AC1024, &noEmptyStringBody, nullptr,
            &noEmptyStringHandles);
    t.expect(!flaggedEmptyWithoutStreamEncoded
                 && noEmptyStringBody.bitCount() == 0u
                 && noEmptyStringHandles.bitCount() == 0u,
             "MLEADERSTYLE requires detached strings even for flagged-empty CMC names");

    DRW_MLeaderStyle copySource;
    copySource.leaderColorName = "copy-leader";
    copySource.leaderColorBookName = "copy-leader-book";
    copySource.textColorName = "copy-text";
    copySource.blockColorBookName = "copy-block-book";
    copySource.leaderColorDwgMethod = dwgColor::BYLAYER;
    copySource.textColorDwgMethod = dwgColor::ACIS;
    copySource.blockColorDwgMethod = dwgColor::RGB;
    copySource.leaderColorDwgFlags = 3u;
    copySource.leaderColorDwgIndex = 0u;
    copySource.leaderColorDwgMetadataPresent = true;
    copySource.textColorDwgFlags = 1u;
    copySource.textColorDwgIndex = 0u;
    copySource.textColorDwgMetadataPresent = true;
    copySource.blockColorDwgFlags = 2u;
    copySource.blockColorDwgIndex = 0u;
    copySource.blockColorDwgMetadataPresent = true;
    DRW_MLeaderStyle copied(copySource);
    DRW_MLeaderStyle assigned;
    assigned = copySource;
    const bool namesCopied = copied.leaderColorName
            == copySource.leaderColorName
        && copied.leaderColorBookName == copySource.leaderColorBookName
        && copied.textColorName == copySource.textColorName
        && copied.blockColorBookName == copySource.blockColorBookName
        && assigned.leaderColorName == copySource.leaderColorName
        && assigned.leaderColorBookName == copySource.leaderColorBookName
        && assigned.textColorName == copySource.textColorName
        && assigned.blockColorBookName == copySource.blockColorBookName
        && copied.leaderColorDwgMethod
            == copySource.leaderColorDwgMethod
        && copied.textColorDwgMethod == copySource.textColorDwgMethod
        && copied.blockColorDwgMethod == copySource.blockColorDwgMethod
        && assigned.leaderColorDwgMethod
            == copySource.leaderColorDwgMethod
        && assigned.textColorDwgMethod == copySource.textColorDwgMethod
        && assigned.blockColorDwgMethod == copySource.blockColorDwgMethod
        && copied.leaderColorDwgFlags == copySource.leaderColorDwgFlags
        && copied.leaderColorDwgIndex == copySource.leaderColorDwgIndex
        && copied.leaderColorDwgMetadataPresent
        && copied.textColorDwgFlags == copySource.textColorDwgFlags
        && copied.textColorDwgIndex == copySource.textColorDwgIndex
        && copied.textColorDwgMetadataPresent
        && copied.blockColorDwgFlags == copySource.blockColorDwgFlags
        && copied.blockColorDwgIndex == copySource.blockColorDwgIndex
        && copied.blockColorDwgMetadataPresent
        && assigned.leaderColorDwgFlags == copySource.leaderColorDwgFlags
        && assigned.leaderColorDwgIndex == copySource.leaderColorDwgIndex
        && assigned.leaderColorDwgMetadataPresent
        && assigned.textColorDwgFlags == copySource.textColorDwgFlags
        && assigned.textColorDwgIndex == copySource.textColorDwgIndex
        && assigned.textColorDwgMetadataPresent
        && assigned.blockColorDwgFlags == copySource.blockColorDwgFlags
        && assigned.blockColorDwgIndex == copySource.blockColorDwgIndex
        && assigned.blockColorDwgMetadataPresent;
    assigned.reset();
    t.expect(namesCopied && assigned.leaderColorName.empty()
                 && assigned.leaderColorBookName.empty()
                 && assigned.textColorName.empty()
                 && assigned.blockColorBookName.empty()
                 && assigned.leaderColorDwgMethod == 0
                 && assigned.textColorDwgMethod == 0
                 && assigned.blockColorDwgMethod == 0
                 && assigned.leaderColorDwgFlags == 0u
                 && assigned.leaderColorDwgIndex == 0u
                 && !assigned.leaderColorDwgMetadataPresent
                 && assigned.textColorDwgFlags == 0u
                 && assigned.textColorDwgIndex == 0u
                 && !assigned.textColorDwgMetadataPresent
                 && assigned.blockColorDwgFlags == 0u
                 && assigned.blockColorDwgIndex == 0u
                 && !assigned.blockColorDwgMetadataPresent,
             "MLEADERSTYLE color names survive copy/assignment and clear on reset");

    DRW_MLeaderStyle legacy;
    legacy.leaderColor = legacy.textColor = legacy.blockColor = 256;
    legacy.leaderColorRgb = 0x00123456;
    dwgBufferW legacyBody(&codec), legacyStrings(&codec), legacyHandles(&codec);
    const bool legacyEncoded = legacy.encodeDwg(
        DRW::AC1015, &legacyBody, &legacyStrings, &legacyHandles);
    t.expect(!legacyEncoded && legacyBody.bitCount() == 0u
                 && legacyStrings.bitCount() == 0u
                 && legacyHandles.bitCount() == 0u,
             "pre-R2004 MLEADERSTYLE refuses unrepresentable RGB");

    MLeaderStyleCodecProbe dxfEdited;
    dxfEdited.leaderColorRgb = 0x00112233;
    dxfEdited.leaderColorName = "old-leader";
    dxfEdited.leaderColorBookName = "old-book";
    dxfEdited.leaderColorDwgMethod = dwgColor::RGB;
    dxfEdited.leaderColorDwgFlags = 3u;
    dxfEdited.leaderColorDwgMetadataPresent = true;
    dxfEdited.textColorRgb = 0x00445566;
    dxfEdited.textColorName = "old-text";
    dxfEdited.textColorDwgMethod = dwgColor::RGB;
    dxfEdited.textColorDwgFlags = 1u;
    dxfEdited.textColorDwgMetadataPresent = true;
    dxfEdited.blockColorRgb = 0x00778899;
    dxfEdited.blockColorBookName = "old-block-book";
    dxfEdited.blockColorDwgMethod = dwgColor::RGB;
    dxfEdited.blockColorDwgFlags = 2u;
    dxfEdited.blockColorDwgMetadataPresent = true;
    std::istringstream scalarDxf("91\n7\n93\n42\n94\n0\n");
    std::unique_ptr<dxfReader> scalarReader =
        std::make_unique<dxfReaderAscii>(&scalarDxf);
    bool allDxfColorsParsed = true;
    for (unsigned field = 0; field < 3u; ++field) {
        int code = 0;
        allDxfColorsParsed = allDxfColorsParsed
            && scalarReader->readRec(&code)
            && dxfEdited.parseCode(code, scalarReader);
    }
    t.expect(allDxfColorsParsed
                 && dxfEdited.leaderColor == 7
                 && dxfEdited.leaderColorRgb == -1
                 && dxfEdited.leaderColorName.empty()
                 && dxfEdited.leaderColorBookName.empty()
                 && dxfEdited.leaderColorDwgMethod == 0u
                 && dxfEdited.leaderColorDwgFlags == 0u
                 && !dxfEdited.leaderColorDwgMetadataPresent
                 && dxfEdited.textColor == 42
                 && dxfEdited.textColorRgb == -1
                 && dxfEdited.textColorName.empty()
                 && dxfEdited.textColorDwgMethod == 0u
                 && dxfEdited.textColorDwgFlags == 0u
                 && !dxfEdited.textColorDwgMetadataPresent
                 && dxfEdited.blockColor == 0
                 && dxfEdited.blockColorRgb == -1
                 && dxfEdited.blockColorBookName.empty()
                 && dxfEdited.blockColorDwgMethod == 0u
                 && dxfEdited.blockColorDwgFlags == 0u
                 && !dxfEdited.blockColorDwgMetadataPresent,
             "MLEADERSTYLE DXF scalar edits clear only the affected DWG CMC provenance");
}

void testMLeaderStyleCmcRgbRetention(TestContext& t) {
    MLeaderStyleCodecProbe source;
    source.contentType = 2;
    source.handle = 0xA100u;
    source.parentHandle = 0xA200u;
    source.setDwgCommonObjectState(0, 1, false);
    source.description = "generated style description";
    source.textDefault = "generated default text";
    source.leaderColor = 256;
    source.leaderColorDwgMethod = dwgColor::BYLAYER;
    source.leaderColorDwgFlags = 3u;
    source.leaderColorDwgIndex = 0u;
    source.leaderColorDwgMetadataPresent = true;
    source.leaderColorName = "layer-name";
    source.leaderColorBookName = "leader-book";
    source.textColor = 42;
    source.textColorDwgMethod = dwgColor::ACIS;
    source.textColorDwgFlags = 1u;
    source.textColorDwgIndex = 0u;
    source.textColorDwgMetadataPresent = true;
    source.textColorName = "text-name";
    source.blockColor = 256;
    source.blockColorRgb = 0x00D4E5F6;
    source.blockColorDwgMethod = dwgColor::RGB;
    source.blockColorDwgFlags = 3u;
    source.blockColorDwgIndex = 0u;
    source.blockColorDwgMetadataPresent = true;
    source.blockColorName = "logo-name";
    source.blockColorBookName = "brand-book";

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    const bool encoded = source.encodeDwg(
        DRW::AC1024, &body, &strings, &handles);
    t.expect(encoded, "AC1024 MLEADERSTYLE CMC fields encode");
    if (encoded) {
        dwgBuffer wire(body.data().data(), body.data().size(), &codec);
        dwgBuffer stringWire(strings.data().data(), strings.data().size(),
                             &codec);
        const bool prefixMatches = wire.getBitShort() == source.styleVersion
            && wire.getBitShort() == source.contentType
            && wire.getBitShort() == source.drawMLeaderOrder
            && wire.getBitShort() == source.drawLeaderOrder
            && wire.getBitLong() == source.maxLeaderPoints
            && wire.getBitDouble() == source.firstSegmentAngle
            && wire.getBitDouble() == source.secondSegmentAngle
            && wire.getBitShort() == source.leaderType;
        struct ColorWire {
            std::uint32_t scalar = 0;
            std::uint16_t reservedIndex = 0;
            std::int32_t rgb = -1;
            std::uint8_t method = 0;
            std::uint8_t flags = 0;
            UTF8STRING name;
            UTF8STRING bookName;
            bool hasRgb = false;
        };
        const auto readColor = [&wire, &stringWire](ColorWire& color) {
            color.reservedIndex = wire.getBitShort();
            const std::uint32_t packed = static_cast<std::uint32_t>(
                wire.getBitLong());
            color.method = static_cast<std::uint8_t>(packed >> 24u);
            color.flags = wire.getRawChar8();
            if ((color.flags & 0x01u) != 0u)
                color.name = stringWire.getVariableText(DRW::AC1024, false);
            if ((color.flags & 0x02u) != 0u)
                color.bookName = stringWire.getVariableText(
                    DRW::AC1024, false);
            const std::uint32_t payload = packed & 0x00FFFFFFu;
            switch (color.method) {
            case dwgColor::BYLAYER:
                color.scalar = 256u;
                break;
            case dwgColor::BYBLOCK:
                color.scalar = 0u;
                break;
            case dwgColor::RGB:
                color.scalar = 256u;
                color.rgb = static_cast<std::int32_t>(payload);
                color.hasRgb = true;
                break;
            case dwgColor::ACIS:
                color.scalar = payload & 0xFFu;
                break;
            default:
                color.scalar = 256u;
                break;
            }
            return wire.isGood() && stringWire.isGood();
        };
        ColorWire leaderColor, textColor, blockColor;
        bool leaderColorMatches = prefixMatches
            && readColor(leaderColor)
            && leaderColor.scalar == 256u && leaderColor.rgb == -1
            && leaderColor.reservedIndex == 0u
            && !leaderColor.hasRgb && leaderColor.method == dwgColor::BYLAYER
            && leaderColor.flags == 3u
            && leaderColor.name == source.leaderColorName
            && leaderColor.bookName == source.leaderColorBookName;
        const bool leaderTailMatches = leaderColorMatches
            && wire.getBitLong() == source.leaderLineWeight
            && wire.getBit() == source.landingEnabled
            && wire.getBitDouble() == source.landingGap
            && wire.getBit() == source.autoIncludeLanding
            && wire.getBitDouble() == source.landingDistance;
        const bool textFieldsMatch = leaderTailMatches
            && stringWire.getVariableText(DRW::AC1024, false)
                == source.description
            && wire.getBitDouble() == source.arrowHeadSize
            && stringWire.getVariableText(DRW::AC1024, false)
                == source.textDefault
            && wire.getBitShort() == source.leftAttachment
            && wire.getBitShort() == source.rightAttachment
            && wire.getBitShort() == source.textAngleType
            && wire.getBitShort() == source.textAlignmentType;
        const bool textColorMatches = textFieldsMatch && readColor(textColor)
            && textColor.scalar == static_cast<std::uint32_t>(source.textColor)
            && textColor.reservedIndex == 0u
            && textColor.rgb == -1 && !textColor.hasRgb
            && textColor.method == dwgColor::ACIS && textColor.flags == 1u
            && textColor.name == source.textColorName
            && textColor.bookName.empty();
        const bool textTailMatches = textColorMatches
            && wire.getBitDouble() == source.textHeight
            && wire.getBit() == source.textFrameEnabled
            && wire.getBit() == source.alwaysAlignTextLeft
            && wire.getBitDouble() == source.alignSpace;
        const bool blockColorMatches = textTailMatches && readColor(blockColor)
            && blockColor.scalar == 256u
            && blockColor.reservedIndex == 0u
            && blockColor.rgb == source.blockColorRgb && blockColor.hasRgb
            && blockColor.method == dwgColor::RGB && blockColor.flags == 3u
            && blockColor.name == source.blockColorName
            && blockColor.bookName == source.blockColorBookName;
        t.expect(prefixMatches && leaderColorMatches && leaderTailMatches
                     && textFieldsMatch
                     && textColorMatches && textTailMatches
                     && blockColorMatches && wire.isGood()
                     && stringWire.isGood(),
                 "independent MLEADERSTYLE wire walk verifies C0/C3/C2 methods, optional strings, and stream alignment");

        MLeaderStyleFrame frame;
        const bool framed = makeMLeaderStyleFrame(
            DRW::AC1024, source, body, strings, handles, frame);
        t.expect(framed, "named AC1024 MLEADERSTYLE frame builds");
        if (framed) {
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            MLeaderStyleCodecProbe parsed;
            const bool read = parsed.parseDwg(
                DRW::AC1024, &input, frame.handleBits);
            t.expect(read && input.isGood() && parsed.handle == source.handle
                         && parsed.parentHandle == source.parentHandle
                         && parsed.description == source.description
                         && parsed.textDefault == source.textDefault
                         && parsed.leaderColor == source.leaderColor
                         && parsed.leaderColorDwgMethod
                             == source.leaderColorDwgMethod
                         && parsed.leaderColorDwgFlags
                             == source.leaderColorDwgFlags
                         && parsed.leaderColorDwgIndex == 0u
                         && parsed.leaderColorDwgMetadataPresent
                         && parsed.leaderColorName == source.leaderColorName
                         && parsed.leaderColorBookName
                             == source.leaderColorBookName
                         && parsed.textColor == source.textColor
                         && parsed.textColorDwgMethod
                             == source.textColorDwgMethod
                         && parsed.textColorDwgFlags
                             == source.textColorDwgFlags
                         && parsed.textColorDwgIndex == 0u
                         && parsed.textColorDwgMetadataPresent
                         && parsed.textColorName == source.textColorName
                         && parsed.textColorBookName.empty()
                         && parsed.blockColor == source.blockColor
                         && parsed.blockColorDwgMethod
                             == source.blockColorDwgMethod
                         && parsed.blockColorDwgFlags
                             == source.blockColorDwgFlags
                         && parsed.blockColorDwgIndex == 0u
                         && parsed.blockColorDwgMetadataPresent
                         && parsed.blockColorRgb == source.blockColorRgb
                         && parsed.blockColorName == source.blockColorName
                         && parsed.blockColorBookName
                             == source.blockColorBookName,
                     "MLEADERSTYLE parse retains CMC names/book names through detached stream");

            MLeaderStyleCodecProbe foreground = source;
            foreground.leaderColor = 7;
            foreground.leaderColorRgb = -1;
            foreground.leaderColorDwgMethod = dwgColor::ACIS;
            dwgBufferW foregroundBody(&codec), foregroundStrings(&codec),
                foregroundHandles(&codec);
            bool foregroundEncoded = foreground.encodeDwg(
                DRW::AC1024, &foregroundBody, &foregroundStrings,
                &foregroundHandles);
            foregroundEncoded = foregroundEncoded
                && replaceMLeaderStyleLeaderCmcMethod(
                    foregroundBody, &codec, dwgColor::FOREGROUND);
            MLeaderStyleFrame foregroundFrame;
            const bool foregroundFramed = foregroundEncoded
                && makeMLeaderStyleFrame(
                    DRW::AC1024, foreground, foregroundBody,
                    foregroundStrings, foregroundHandles, foregroundFrame);
            t.expect(foregroundFramed,
                     "generated MLEADERSTYLE C5 foreground frame builds");
            if (foregroundFramed) {
                dwgBuffer foregroundInput(
                    foregroundFrame.bytes.data(), foregroundFrame.bytes.size(),
                    &codec);
                MLeaderStyleCodecProbe foregroundParsed;
                const bool foregroundRead = foregroundParsed.parseDwg(
                    DRW::AC1024, &foregroundInput,
                    foregroundFrame.handleBits);
                t.expect(foregroundRead && foregroundInput.isGood()
                             && foregroundParsed.leaderColor == 7
                             && foregroundParsed.leaderColorRgb == -1
                             && foregroundParsed.leaderColorDwgMethod
                                 == dwgColor::FOREGROUND
                             && foregroundParsed.leaderColorName
                                 == foreground.leaderColorName
                             && foregroundParsed.leaderColorBookName
                                 == foreground.leaderColorBookName
                             && foregroundParsed.leaderLineWeight
                                 == foreground.leaderLineWeight
                             && foregroundParsed.textColorDwgMethod
                                 == source.textColorDwgMethod
                             && foregroundParsed.blockColorRgb
                                 == source.blockColorRgb
                             && foregroundParsed.parentHandle
                                 == source.parentHandle,
                         "MLEADERSTYLE retains C5 while preserving following fields, strings, and handles");
                if (foregroundRead) {
                    MLeaderStyleCodecProbe copiedForeground(
                        foregroundParsed);
                    MLeaderStyleCodecProbe assignedForeground;
                    assignedForeground = foregroundParsed;
                    t.expect(copiedForeground.leaderColorDwgMethod
                                 == dwgColor::FOREGROUND
                                 && assignedForeground.leaderColorDwgMethod
                                     == dwgColor::FOREGROUND,
                             "MLEADERSTYLE copy and assignment retain C5 method");
                    dwgBufferW rejectedBody(&codec),
                        rejectedStrings(&codec), rejectedHandles(&codec);
                    const bool c5Replayed = assignedForeground.encodeDwg(
                        DRW::AC1024, &rejectedBody, &rejectedStrings,
                        &rejectedHandles);
                    t.expect(!c5Replayed && rejectedBody.bitCount() == 0u
                                 && rejectedStrings.bitCount() == 0u
                                 && rejectedHandles.bitCount() == 0u,
                             "MLEADERSTYLE refuses unqualified C5 rewrite before output");
                    assignedForeground.reset();
                    t.expect(assignedForeground.leaderColorDwgMethod == 0
                                 && assignedForeground.textColorDwgMethod == 0
                                 && assignedForeground.blockColorDwgMethod == 0,
                             "MLEADERSTYLE reset clears retained CMC methods");
                }
            }
        }

        MLeaderStyleCodecProbe blackRgb = source;
        blackRgb.textColor = 256;
        blackRgb.textColorRgb = 0;
        blackRgb.textColorDwgMethod = dwgColor::RGB;
        blackRgb.textColorName = "black-rgb";
        blackRgb.textColorBookName.clear();
        dwgBufferW blackBody(&codec), blackStrings(&codec), blackHandles(&codec);
        const bool blackEncoded = blackRgb.encodeDwg(
            DRW::AC1024, &blackBody, &blackStrings, &blackHandles);
        MLeaderStyleFrame blackFrame;
        const bool blackFramed = blackEncoded && makeMLeaderStyleFrame(
            DRW::AC1024, blackRgb, blackBody, blackStrings, blackHandles,
            blackFrame);
        t.expect(blackFramed,
                 "named MLEADERSTYLE black-RGB control frame builds");
        if (blackFramed) {
            dwgBuffer blackInput(blackFrame.bytes.data(),
                                 blackFrame.bytes.size(), &codec);
            MLeaderStyleCodecProbe blackParsed;
            const bool blackRead = blackParsed.parseDwg(
                DRW::AC1024, &blackInput, blackFrame.handleBits);
            t.expect(blackRead && blackInput.isGood()
                         && blackParsed.textColor == 256
                         && blackParsed.textColorRgb == 0
                         && blackParsed.textColorName
                             == blackRgb.textColorName,
                     "MLEADERSTYLE retains named RGB black distinctly from no-RGB state");
        }
    }

    testMLeaderStyleCmcRetainedVariants(t, codec, source);
    testMLeaderStyleCmcValidationAndLifecycle(t, codec);
}

void testDimstyleDimclrCmc(TestContext& t) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);

    DimstyleCodecProbe source;
    source.handle = 0xA300u;
    source.parentHandle = 0xA400u;
    source.setDwgCommonObjectState(0, 0, false);
    source.name = "generated DIMSTYLE";
    source.dimjogang = 45.0;
    source.dimclrd = 42;
    source.dimclre = 0;
    source.dimclrt = 256;
    source.dimColorCmc[0].present = true;
    source.dimColorCmc[0].method = dwgColor::ACIS;
    source.dimColorCmc[0].flags = 3u;
    source.dimColorCmc[0].colorName = "dimension-line";
    source.dimColorCmc[0].bookName = "test-palette";
    source.dimColorCmc[2].present = true;
    source.dimColorCmc[2].method = dwgColor::RGB;
    source.dimColorCmc[2].rgb24 = 0x123456;
    source.dimColorCmc[2].hasRgb = true;
    source.dimtfillclr = 35;
    source.dimadec = 17; // independent field immediately following DIMCLRT

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    const bool encoded = source.encodeDwg(
        DRW::AC1024, &body, &strings, &handles);
    t.expect(encoded, "AC1024 DIMSTYLE encodes");
    if (!encoded)
        return;

    dwgBuffer wire(body.data().data(), body.data().size(), &codec);
    dwgBuffer stringWire(strings.data().data(), strings.data().size(), &codec);
    const bool stringPrefixMatches =
        stringWire.getVariableText(DRW::AC1024, false) == source.name
        && stringWire.getVariableText(DRW::AC1024, false) == source.dimpost
        && stringWire.getVariableText(DRW::AC1024, false) == source.dimapost;
    const std::int32_t xrefFlags = wire.getBitShort();
    for (unsigned index = 0; index < 9u; ++index)
        (void)wire.getBitDouble();
    (void)wire.getBitDouble(); // DIMFXL
    const double wireDimjogang = wire.getBitDouble();
    (void)wire.getBitShort(); // DIMTFILL
    const std::uint32_t wireDimtfillclr = wire.getCmColor(DRW::AC1024);
    for (unsigned index = 0; index < 6u; ++index)
        (void)wire.getBit();
    for (unsigned index = 0; index < 3u; ++index)
        (void)wire.getBitShort();
    (void)wire.getBitShort(); // DIMARCSYM
    for (unsigned index = 0; index < 9u; ++index)
        (void)wire.getBitDouble();
    (void)wire.getBit(); // DIMALT
    (void)wire.getBitShort(); // DIMALTD
    for (unsigned index = 0; index < 4u; ++index)
        (void)wire.getBit();
    std::int32_t dimclrdRgb = -1;
    std::int32_t dimclrtRgb = -1;
    bool dimclrdHasRgb = false;
    bool dimclrtHasRgb = false;
    std::uint8_t dimclrdMethod = 0u;
    std::uint8_t dimclrdFlags = 0u;
    std::uint8_t dimclrtMethod = 0u;
    std::uint8_t dimclrtFlags = 0u;
    UTF8STRING dimclrdName;
    UTF8STRING dimclrdBook;
    const std::uint32_t wireDimclrd = wire.getCmColor(
        DRW::AC1024, &dimclrdRgb, &stringWire, &dimclrdName, &dimclrdBook,
        &dimclrdHasRgb, &dimclrdMethod, &dimclrdFlags);
    const std::uint32_t wireDimclre = wire.getCmColor(DRW::AC1024);
    const std::uint32_t wireDimclrt = wire.getCmColor(
        DRW::AC1024, &dimclrtRgb, &stringWire, nullptr, nullptr,
        &dimclrtHasRgb, &dimclrtMethod, &dimclrtFlags);
    const std::int32_t wireDimadec = wire.getBitShort();
    t.expect(wire.isGood() && stringWire.isGood() && stringPrefixMatches
                 && xrefFlags == 0
                 && std::abs(wireDimjogang
                             - 0.78539816339744830961566084582) < 1e-12
                 && wireDimclrd == static_cast<std::uint32_t>(source.dimclrd)
                 && wireDimclre == static_cast<std::uint32_t>(source.dimclre)
                 && wireDimclrt == static_cast<std::uint32_t>(source.dimclrt)
                 && dimclrdMethod == dwgColor::ACIS && dimclrdFlags == 3u
                 && !dimclrdHasRgb && dimclrdRgb == -1
                 && dimclrdName == "dimension-line"
                 && dimclrdBook == "test-palette"
                 && dimclrtMethod == dwgColor::RGB && dimclrtFlags == 0u
                 && dimclrtHasRgb && dimclrtRgb == 0x123456
                 && wireDimtfillclr
                     == static_cast<std::uint32_t>(source.dimtfillclr)
                 && wireDimadec == source.dimadec,
             "independent DIMSTYLE wire walk verifies DIMCLRD/E/T CMC payloads and following DIMADEC");

    DimstyleFrame frame;
    const bool framed = makeDimstyleFrame(
        DRW::AC1024, source, body, strings, handles, frame);
    t.expect(framed, "generated AC1024 DIMSTYLE frame builds");
    if (!framed)
        return;

    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    DimstyleCodecProbe parsed;
    const bool read = parsed.parseDwg(
        DRW::AC1024, &input, frame.handleBits);
    t.expect(read && input.isGood() && parsed.handle == source.handle
                 && parsed.parentHandle == source.parentHandle
                 && std::abs(parsed.dimjogang - source.dimjogang) < 1e-12
                 && parsed.dimclrd == source.dimclrd
                 && parsed.dimclre == source.dimclre
                 && parsed.dimclrt == source.dimclrt
                 && parsed.dimColorCmc[0].present
                 && parsed.dimColorCmc[0].method == dwgColor::ACIS
                 && parsed.dimColorCmc[0].flags == 3u
                 && parsed.dimColorCmc[0].colorName == "dimension-line"
                 && parsed.dimColorCmc[0].bookName == "test-palette"
                 && parsed.dimColorCmc[2].present
                 && parsed.dimColorCmc[2].method == dwgColor::RGB
                 && parsed.dimColorCmc[2].hasRgb
                 && parsed.dimColorCmc[2].rgb24 == 0x123456
                 && parsed.dimtfillclr == source.dimtfillclr
                 && parsed.dimadec == source.dimadec,
             "DIMSTYLE production parser retains CMC metadata and following DIMADEC");
    t.expect(!parsed.canWriteDxfDimensionColors(),
             "DIMSTYLE refuses DXF downgrade when CMC RGB/name detail has no established DIMSTYLE mapping");
    DimstyleCodecProbe copied(parsed);
    DimstyleCodecProbe assigned;
    assigned = parsed;
    t.expect(copied.dimColorCmc[0].colorName == "dimension-line"
                 && copied.dimColorCmc[0].bookName == "test-palette"
                 && copied.dimColorCmc[2].hasRgb
                 && copied.dimColorCmc[2].rgb24 == 0x123456
                 && assigned.dimColorCmc[0].colorName == "dimension-line"
                 && assigned.dimColorCmc[0].bookName == "test-palette"
                 && assigned.dimColorCmc[2].rgb24 == 0x123456,
             "DIMSTYLE CMC name, book, and RGB companions survive copy/assignment");
    DRW_Dimstyle indexOnly;
    indexOnly.dimclrd = 42;
    indexOnly.dimclre = 0;
    indexOnly.dimclrt = 256;
    t.expect(indexOnly.canWriteDxfDimensionColors(),
             "DIMSTYLE ACI/by-block/by-layer colors remain DXF-projectable");
    const std::size_t handleBytes = (frame.handleBits + 7u) / 8u;
    const bool handleStartValid = frame.handleBits % 8u == 0u
        && handleBytes <= frame.bytes.size();
    t.expect(handleStartValid, "DIMSTYLE frame handle stream is byte aligned");
    if (handleStartValid) {
        const std::size_t handleOffset = frame.bytes.size() - handleBytes;
        dwgBuffer handleWire(frame.bytes.data() + handleOffset, handleBytes,
                             &codec);
        const dwgHandle parent = handleWire.getHandle();
        const dwgHandle xdict = handleWire.getHandle();
        // AC1024 carries xref, DIMTXSTY, four block references, and three
        // linetype references; the next value is a generated sentinel.
        for (unsigned index = 0; index < 9u; ++index)
            (void)handleWire.getHandle();
        const dwgHandle sentinel = handleWire.getHandle();
        t.expect(handleWire.isGood() && parent.ref == source.parentHandle
                     && xdict.code == 0u
                     && sentinel.code == DRW::DwgHardPointer
                     && sentinel.ref == 0xCAFEu,
                 "DIMSTYLE generated handle stream preserves its following sentinel");
    }
}

void testDimstyleDimtfillCmcRetention(TestContext &t) {
  struct ColorCase {
    const char *label;
    int scalar;
    std::int32_t rgb;
    std::uint8_t method;
    std::uint8_t flags;
    UTF8STRING name;
    UTF8STRING bookName;
  };
  const std::vector<ColorCase> cases{
      {"ByLayer", 256, -1, dwgColor::BYLAYER, 3, "layer-color", "layer-book"},
      {"ByBlock", 0, -1, dwgColor::BYBLOCK, 1, "block-color", ""},
      {"RGB black", 256, 0, dwgColor::RGB, 3, "black-color", "black-book"},
      {"ACI", 42, -1, dwgColor::ACI, 2, "", "aci-book"},
  };

  DRW_TextCodec codec;
  const std::array<DRW::Version, 2> versions{DRW::AC1024, DRW::AC1032};
  for (const DRW::Version version : versions) {
    codec.setVersion(version, false);
    for (const ColorCase &item : cases) {
      DimstyleCodecProbe source;
      source.handle = 0xA500u + static_cast<std::uint32_t>(
                                    version == DRW::AC1032 ? 0x100u : 0u);
      source.parentHandle = 0xA600u;
      source.setDwgCommonObjectState(0, 0, false);
      source.name = std::string("generated ") + item.label;
      source.dimpost = "post-format";
      source.dimapost = "alternate-post";
      source.dimclrd = 42;
      source.dimclre = 0;
      source.dimclrt = 256;
      source.dimtfillclr = item.scalar;
      source.dimtfillclrRgb = item.rgb;
      source.dimtfillclrMethod = item.method;
      source.dimtfillclrFlags = item.flags;
      source.dimtfillclrName = item.name;
      source.dimtfillclrBookName = item.bookName;
      source.dimadec = 17;

      dwgBufferW body(&codec), strings(&codec), handles(&codec);
      const bool encoded = source.encodeDwg(version, &body, &strings, &handles);
      const std::string versionLabel =
          version == DRW::AC1024 ? "AC1024 " : "AC1032 ";
      t.expect(encoded,
               versionLabel + "DIMSTYLE " + item.label + " CMC color encodes");
      if (!encoded)
        continue;

      dwgBuffer wire(body.data().data(), body.data().size(), &codec);
      dwgBuffer stringWire(strings.data().data(), strings.data().size(),
                           &codec);
      const bool stringPrefixMatches =
          stringWire.getVariableText(version, false) == source.name &&
          stringWire.getVariableText(version, false) == source.dimpost &&
          stringWire.getVariableText(version, false) == source.dimapost;
      const std::int32_t xrefFlags = wire.getBitShort();
      for (unsigned index = 0; index < 9u; ++index)
        (void)wire.getBitDouble();
      (void)wire.getBitDouble(); // DIMFXL
      (void)wire.getBitDouble(); // DIMJOGANG
      (void)wire.getBitShort();  // DIMTFILL
      std::int32_t wireRgb = -1;
      bool wireHasRgb = false;
      std::uint8_t wireMethod = 0;
      std::uint8_t wireFlags = 0;
      std::uint16_t wireRawIndex = 0;
      UTF8STRING wireName;
      UTF8STRING wireBookName;
      const std::uint32_t wireScalar =
          wire.getCmColor(version, &wireRgb, &stringWire, &wireName,
                          &wireBookName, &wireHasRgb, &wireMethod, &wireFlags,
                          &wireRawIndex);
      for (unsigned index = 0; index < 6u; ++index)
        (void)wire.getBit();
      for (unsigned index = 0; index < 4u; ++index)
        (void)wire.getBitShort();
      for (unsigned index = 0; index < 9u; ++index)
        (void)wire.getBitDouble();
      (void)wire.getBit();
      (void)wire.getBitShort();
      for (unsigned index = 0; index < 4u; ++index)
        (void)wire.getBit();
      std::uint8_t dimclrdMethod = 0u;
      std::uint8_t dimclreMethod = 0u;
      std::uint8_t dimclrtMethod = 0u;
      std::uint8_t dimclrdFlags = 0u;
      std::uint8_t dimclreFlags = 0u;
      std::uint8_t dimclrtFlags = 0u;
      const std::uint32_t wireDimclrd = wire.getCmColor(
          version, nullptr, nullptr, nullptr, nullptr, nullptr,
          &dimclrdMethod, &dimclrdFlags);
      const std::uint32_t wireDimclre = wire.getCmColor(
          version, nullptr, nullptr, nullptr, nullptr, nullptr,
          &dimclreMethod, &dimclreFlags);
      const std::uint32_t wireDimclrt = wire.getCmColor(
          version, nullptr, nullptr, nullptr, nullptr, nullptr,
          &dimclrtMethod, &dimclrtFlags);
      const std::int32_t wireDimadec = wire.getBitShort();
      t.expect(
          wire.isGood() && stringWire.isGood() && stringPrefixMatches &&
              xrefFlags == 0 &&
              wireScalar == static_cast<std::uint32_t>(item.scalar) &&
              dimclrdMethod == dwgColor::ACIS && dimclrdFlags == 0u &&
              dimclreMethod == dwgColor::BYBLOCK && dimclreFlags == 0u &&
              dimclrtMethod == dwgColor::BYLAYER && dimclrtFlags == 0u &&
              wireRgb == item.rgb && wireHasRgb == (item.rgb >= 0) &&
              wireMethod == item.method && wireFlags == item.flags &&
              wireRawIndex == 0u &&
              wireName == item.name && wireBookName == item.bookName &&
              wireDimclrd == static_cast<std::uint32_t>(source.dimclrd) &&
              wireDimclre == static_cast<std::uint32_t>(source.dimclre) &&
              wireDimclrt == static_cast<std::uint32_t>(source.dimclrt) && wireDimadec == source.dimadec,
          versionLabel + "independent DIMSTYLE " + item.label +
              " CMC walk verifies detached strings and following CMC fields");

      DimstyleFrame frame;
      const bool framed =
          makeDimstyleFrame(version, source, body, strings, handles, frame);
      t.expect(framed, versionLabel + "DIMSTYLE " + item.label +
                           " generated frame builds");
      if (!framed)
        continue;

      dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
      DimstyleCodecProbe parsed;
      const bool read = parsed.parseDwg(version, &input, frame.handleBits);
      t.expect(read && input.isGood() && parsed.handle == source.handle &&
                   parsed.parentHandle == source.parentHandle &&
                   parsed.dimtfillclr == source.dimtfillclr &&
                   parsed.dimtfillclrRgb == source.dimtfillclrRgb &&
                   parsed.dimtfillclrMethod == source.dimtfillclrMethod &&
                   parsed.dimtfillclrFlags == source.dimtfillclrFlags &&
                   parsed.dimtfillclrRawIndex == 0u &&
                   parsed.dimtfillclrName == source.dimtfillclrName &&
                   parsed.dimtfillclrBookName == source.dimtfillclrBookName &&
                   parsed.dimclrd == source.dimclrd &&
                   parsed.dimclre == source.dimclre &&
                   parsed.dimclrt == source.dimclrt &&
                   parsed.dimadec == source.dimadec,
               versionLabel + "DIMSTYLE production parser retains " +
                   item.label + " CMC and following fields");
    }
  }

  DimstyleCodecProbe copySource;
  copySource.dimtfillclr = 256;
  copySource.dimtfillclrRgb = 0;
  copySource.dimtfillclrMethod = dwgColor::RGB;
  copySource.dimtfillclrFlags = 1;
  copySource.dimtfillclrRawIndex = 256u;
  copySource.dimtfillclrName = "copy-color";
  DimstyleCodecProbe copied(copySource);
  DimstyleCodecProbe assigned;
  assigned = copySource;
  const bool copiedColor =
      copied.dimtfillclrRgb == 0 && copied.dimtfillclrMethod == dwgColor::RGB &&
      copied.dimtfillclrFlags == 1 && copied.dimtfillclrRawIndex == 256u &&
      copied.dimtfillclrName == "copy-color" &&
      assigned.dimtfillclrRgb == 0 &&
      assigned.dimtfillclrMethod == dwgColor::RGB &&
      assigned.dimtfillclrFlags == 1 &&
      assigned.dimtfillclrRawIndex == 256u &&
      assigned.dimtfillclrName == "copy-color";
  assigned.reset();
  t.expect(copiedColor && assigned.dimtfillclrRgb == -1 &&
               assigned.dimtfillclrMethod == 0 &&
               assigned.dimtfillclrFlags == 0 &&
               assigned.dimtfillclrRawIndex == 0u &&
               assigned.dimtfillclrName.empty() &&
               assigned.dimtfillclrBookName.empty(),
           "DIMSTYLE CMC companions copy, assign, and reset");

  DimstyleCodecProbe unsupported;
  unsupported.dimtfillclr = 7;
  unsupported.dimtfillclrMethod = dwgColor::BYPEN;
  dwgBufferW unsupportedBody(&codec), unsupportedStrings(&codec),
      unsupportedHandles(&codec);
  const bool unsupportedEncoded = unsupported.encodeDwg(
      DRW::AC1024, &unsupportedBody, &unsupportedStrings, &unsupportedHandles);
  t.expect(!unsupportedEncoded && unsupportedBody.bitCount() == 0u &&
               unsupportedStrings.bitCount() == 0u &&
               unsupportedHandles.bitCount() == 0u,
           "DIMSTYLE refuses unsupported CMC method before output");

  DimstyleCodecProbe reservedIndex;
  reservedIndex.dimtfillclr = 42;
  reservedIndex.dimtfillclrMethod = dwgColor::ACI;
  reservedIndex.dimtfillclrRawIndex = 256u;
  dwgBufferW reservedBody(&codec), reservedStrings(&codec),
      reservedHandles(&codec);
  const bool reservedIndexEncoded = reservedIndex.encodeDwg(
      DRW::AC1024, &reservedBody, &reservedStrings, &reservedHandles);
  t.expect(!reservedIndexEncoded && reservedBody.bitCount() == 0u &&
               reservedStrings.bitCount() == 0u &&
               reservedHandles.bitCount() == 0u,
           "DIMSTYLE refuses a nonzero reserved CMC index before output");

  DimstyleCodecProbe namedWithoutStrings;
  namedWithoutStrings.dimtfillclr = 42;
  namedWithoutStrings.dimtfillclrMethod = dwgColor::ACI;
  namedWithoutStrings.dimtfillclrFlags = 1;
  namedWithoutStrings.dimtfillclrName = "detached-required";
  dwgBufferW noStringBody(&codec), noStringHandles(&codec);
  const bool missingStringsEncoded = namedWithoutStrings.encodeDwg(
      DRW::AC1024, &noStringBody, nullptr, &noStringHandles);
  t.expect(!missingStringsEncoded && noStringBody.bitCount() == 0u &&
               noStringHandles.bitCount() == 0u,
           "DIMSTYLE refuses named CMC output without detached strings");

  for (const DRW::Version version : versions) {
    codec.setVersion(version, false);
    DimstyleCodecProbe source;
    source.handle = 0xA700u + static_cast<std::uint32_t>(
                                 version == DRW::AC1032 ? 0x100u : 0u);
    source.parentHandle = 0xA800u;
    source.setDwgCommonObjectState(0, 0, false);
    source.dimtfillclr = 42;
    source.dimtfillclrMethod = dwgColor::ACI;
    source.dimadec = 19;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    const bool encoded = source.encodeDwg(version, &body, &strings, &handles);
    const bool mutated = encoded
        && mutateDimstyleReservedCmcIndex(body, &codec);
    DimstyleFrame frame;
    const bool framed = mutated
        && makeDimstyleFrame(version, source, body, strings, handles, frame);
    t.expect(framed, (version == DRW::AC1024 ? "AC1024 " : "AC1032 ")
                         + std::string("DIMSTYLE nonzero-index frame builds"));
    if (!framed)
      continue;

    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    DimstyleCodecProbe parsed;
    const bool read = parsed.parseDwg(version, &input, frame.handleBits);
    t.expect(read && input.isGood() && parsed.dimtfillclr == 42 &&
                 parsed.dimtfillclrMethod == dwgColor::ACI &&
                 parsed.dimtfillclrRawIndex == 256u &&
                 parsed.dimadec == source.dimadec,
             std::string(version == DRW::AC1024 ? "AC1024 " : "AC1032 ")
                 + "DIMSTYLE retains nonzero reserved CMC index and following field");

    dwgBufferW replayBody(&codec), replayStrings(&codec), replayHandles(&codec);
    const bool replayed = parsed.encodeDwg(
        version, &replayBody, &replayStrings, &replayHandles);
    t.expect(!replayed && replayBody.bitCount() == 0u &&
                 replayStrings.bitCount() == 0u &&
                 replayHandles.bitCount() == 0u,
             std::string(version == DRW::AC1024 ? "AC1024 " : "AC1032 ")
                 + "DIMSTYLE refuses to normalize nonzero reserved CMC index");
  }
}

template <typename Source>
bool makeEntityDwgFrame(DRW::Version version, Source &source,
                    EntityDwgFrame &frame) {
  DRW_TextCodec codec;
  codec.setVersion(version, false);
  dwgBufferW commonPrefix(&codec), commonStrings(&codec);
  if (!source.encodeCommonPrefix(version, &commonPrefix, &commonStrings))
    return false;
  dwgBufferW body(&codec), strings(&codec), handles(&codec);
  if (!source.encodeDwg(version, &body, 0, &strings, &handles))
    return false;

  dwgHandle sentinel;
  sentinel.code = DRW::DwgHardPointer;
  sentinel.ref = 0xCAFEu;
  handles.putHandle(sentinel);
  handles.alignToByte();

  body.alignToByte();
  if (version == DRW::AC1021) {
    // R2007 objects without strings end at the patched RL boundary.
    if (strings.bitCount() != 0 || body.data().empty()
        || body.size() > std::numeric_limits<std::uint32_t>::max() / 8u
        || handles.size() > std::numeric_limits<std::uint32_t>::max() / 8u)
      return false;
    const auto typeCode = (body.data()[0] >> 6) & 3;
    body.patchRawLong32AtBit(typeCode == 1 ? 10 : typeCode == 0 ? 18 : 2,
                             static_cast<std::uint32_t>(body.size() * 8u));
    frame.bodyBytes = body.data();
    frame.stringBytes = strings.data();
    frame.handleBits = static_cast<std::uint32_t>(handles.size() * 8u);
    frame.commonPrefixBits = commonPrefix.bitCount();
    frame.commonPrefixStringBits = commonStrings.bitCount();
    frame.bytes = body.data();
    frame.bytes.insert(frame.bytes.end(), handles.data().begin(), handles.data().end());
    return body.isGood() && handles.isGood();
  }
  frame.bodyBytes = body.data();
  frame.stringBytes = strings.data();
  if (!strings.data().empty())
    body.putBytes(strings.data().data(), strings.size());
  for (int bit = 0; bit < 7; ++bit)
    body.putBit(0);
  const std::uint64_t encodedStringBits = strings.size() * 8u + 7u;
  if (encodedStringBits > std::numeric_limits<std::uint16_t>::max())
    return false;
  body.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
  body.putBit(1);

  if (!body.isGood() || !handles.isGood() || body.bitPos() != 0 ||
      handles.bitPos() != 0 ||
      handles.size() > std::numeric_limits<std::uint32_t>::max() / 8u)
    return false;
  frame.handleBits = static_cast<std::uint32_t>(handles.size() * 8u);
  frame.commonPrefixBits = commonPrefix.bitCount();
  frame.commonPrefixStringBits = commonStrings.bitCount();
  frame.bytes = body.data();
  frame.bytes.insert(frame.bytes.end(), handles.data().begin(),
                     handles.data().end());
  return true;
}

bool replaceMTextBackgroundCmcMethod(EntityDwgFrame &frame,
                                     DRW::Version version,
                                     std::uint8_t method) {
  if (version < DRW::AC1018)
    return false;

  DRW_TextCodec codec;
  codec.setVersion(version, false);
  dwgBuffer wire(frame.bodyBytes.data(), frame.bodyBytes.size(), &codec);
  dwgBuffer strings(frame.stringBytes.data(), frame.stringBytes.size(), &codec);
  const bool positioned =
      wire.setPosition(frame.commonPrefixBits >> 3u)
      && strings.setPosition(frame.commonPrefixStringBits >> 3u);
  wire.setBitPos(static_cast<std::uint8_t>(frame.commonPrefixBits & 7u));
  strings.setBitPos(
      static_cast<std::uint8_t>(frame.commonPrefixStringBits & 7u));
  if (!positioned)
    return false;

  for (int i = 0; i < 3; ++i)
    (void)wire.get3BitDouble();
  (void)wire.getBitDouble(); // rectangle width
  (void)wire.getBitDouble(); // defined height
  (void)wire.getBitDouble(); // text height
  (void)wire.getBitShort();  // attachment
  (void)wire.getBitShort();  // drawing direction
  (void)wire.getBitDouble(); // extents height
  (void)wire.getBitDouble(); // extents width
  (void)strings.getVariableText(version, false);
  (void)wire.getBitShort();
  (void)wire.getBitDouble();
  (void)wire.getBit();
  (void)wire.getBitLong();
  (void)wire.getBitDouble(); // background scale
  (void)wire.getBitShort();  // reserved CMC index

  const std::uint64_t bitLongStart =
      wire.getPosition() * 8u + wire.getBitPos();
  if (!wire.isGood() || !strings.isGood() || wire.get2Bits() != 0u)
    return false; // this generated packed CMC value must use a full RL
  const std::uint64_t methodStartBit = bitLongStart + 2u + 24u;
  const auto replaceBits = [method, methodStartBit](
                               std::vector<std::uint8_t> &bytes) {
    if (methodStartBit > static_cast<std::uint64_t>(bytes.size()) * 8u
        || 8u > static_cast<std::uint64_t>(bytes.size()) * 8u
                    - methodStartBit)
      return false;
    for (std::uint64_t i = 0; i < 8u; ++i) {
      const std::uint64_t bit = methodStartBit + i;
      const std::uint8_t mask = static_cast<std::uint8_t>(
          1u << (7u - static_cast<unsigned int>(bit & 7u)));
      const bool value = (method & (1u << (7u - i))) != 0;
      std::uint8_t &byte = bytes[static_cast<std::size_t>(bit >> 3u)];
      byte = value ? static_cast<std::uint8_t>(byte | mask)
                   : static_cast<std::uint8_t>(byte & ~mask);
    }
    return true;
  };
  return replaceBits(frame.bodyBytes) && replaceBits(frame.bytes);
}

void testMTextFrameFlagVersionVectors(TestContext &t) {
  for (const auto version : {DRW::AC1027, DRW::AC1032}) {
    for (const std::int32_t flags : {0, 16, 17}) {
      MTextCodecProbe source;
      source.handle =
          0xA300u + static_cast<std::uint32_t>(flags) +
          static_cast<std::uint32_t>(version == DRW::AC1032 ? 0x100u : 0u);
      source.text = "FRAME_FLAG_SENTINEL";
      source.basePoint = DRW_Coord(1.25, 2.5, 3.75);
      source.height = 2.5;
      source.m_definedHeight = 7.25;
      source.m_backgroundFlags = flags;
      source.m_backgroundScale = 1.125;
      source.m_backgroundColor = 3;
      source.m_backgroundTransparency = 42;

      EntityDwgFrame frame;
      const bool encoded = makeEntityDwgFrame(version, source, frame);
      t.expect(encoded, "MTEXT frame flags encode a generated DWG object");
      if (!encoded)
        continue;

      DRW_TextCodec codec;
      codec.setVersion(version, false);
      dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
      MTextCodecProbe parsed;
      const bool read = parsed.parseDwg(version, &input, frame.handleBits);
      t.expect(
          read && parsed.handle == source.handle &&
              parsed.text == source.text && parsed.m_backgroundFlags == flags &&
              parsed.basePoint.x == source.basePoint.x &&
              parsed.basePoint.y == source.basePoint.y &&
              parsed.basePoint.z == source.basePoint.z,
          "MTEXT frame flags and core fields survive versioned DWG decode");
      if (!read)
        continue;

      const bool hasBackgroundData =
          (flags & 0x01) != 0 ||
          (version >= DRW::AC1032 && (flags & 0x10) != 0);
      t.expect(!hasBackgroundData ||
                   (parsed.m_backgroundScale == source.m_backgroundScale &&
                    parsed.m_backgroundColor == source.m_backgroundColor &&
                    parsed.m_backgroundTransparency ==
                        source.m_backgroundTransparency),
               "MTEXT frame flag background payload follows versioned gate");

      const dwgHandle sentinel = input.getHandle();
      t.expect(input.isGood() && sentinel.code == DRW::DwgHardPointer &&
                   sentinel.ref == 0xCAFEu,
               "MTEXT frame flag decode stops before the following handle");

      EntityDwgFrame replay;
      const bool replayEncoded = makeEntityDwgFrame(version, parsed, replay);
      t.expect(replayEncoded,
               "MTEXT frame flags re-encode after generated decode");
      if (!replayEncoded)
        continue;
      dwgBuffer replayInput(replay.bytes.data(), replay.bytes.size(), &codec);
      MTextCodecProbe reopened;
      const bool reopenedOk =
          reopened.parseDwg(version, &replayInput, replay.handleBits);
      t.expect(reopenedOk && reopened.m_backgroundFlags == flags &&
                   reopened.text == source.text,
               "MTEXT frame flags survive a second local encode/decode");
    }
  }
}

void testMTextBackgroundCmcRoundTrip(TestContext &t) {
  struct ColorCase {
    int scalar;
    std::int32_t rgb;
    std::uint8_t method;
    std::uint8_t flags;
    std::uint16_t index;
    const char *combinedName;
    const char *colorName;
    const char *bookName;
  };
  const std::array<ColorCase, 5> cases{{
      {256, -1, dwgColor::BYLAYER, 1, 0, "layer-swatch", "layer-swatch", ""},
      {0, -1, dwgColor::BYBLOCK, 3, 0, "book$block-swatch", "block-swatch",
       "book"},
      {42, -1, dwgColor::ACIS, 0, 0, "", "", ""},
      {256, 0, dwgColor::RGB, 3, 0, "mono$black", "black", "mono"},
      {42, -1, dwgColor::ACIS, 1, 0, "", "", ""},
  }};

  DRW_TextCodec codec;
  for (const DRW::Version version : {DRW::AC1024, DRW::AC1032}) {
    codec.setVersion(version, false);
    const std::string versionLabel =
        version == DRW::AC1032 ? "AC1032 " : "AC1024 ";
    for (const ColorCase &item : cases) {
      MTextCodecProbe source;
      source.handle =
          0xA700u + static_cast<std::uint32_t>(item.scalar) +
          static_cast<std::uint32_t>(version == DRW::AC1032 ? 0x100u : 0u);
      source.text = "MTEXT_BACKGROUND_CMC";
      source.basePoint = DRW_Coord(1.25, 2.5, 3.75);
      source.extPoint = DRW_Coord(0.0, 0.0, 1.0);
      source.secPoint = DRW_Coord(1.0, 0.0, 0.0);
      source.widthscale = 8.0;
      source.m_definedHeight = 2.75;
      source.height = 1.5;
      source.m_backgroundFlags = 1;
      source.m_backgroundScale = 1.25;
      source.m_backgroundColor = item.scalar;
      source.m_backgroundColorTrue = item.rgb;
      source.m_backgroundColorName = item.combinedName;
      source.m_backgroundColorDwgMethod = item.method;
      source.m_backgroundColorDwgFlags = item.flags;
      source.m_backgroundColorDwgIndex = item.index;
      source.m_backgroundColorDwgMetadataPresent = true;
      source.m_backgroundTransparency = 17;

      EntityDwgFrame frame;
      const bool encoded = makeEntityDwgFrame(version, source, frame);
      const std::string label =
          versionLabel + "MTEXT CMC method " + std::to_string(item.method);
      t.expect(encoded, label + " frame encodes");
      if (!encoded)
        continue;

      dwgBuffer wire(frame.bodyBytes.data(), frame.bodyBytes.size(), &codec);
      dwgBuffer stringWire(frame.stringBytes.data(), frame.stringBytes.size(),
                           &codec);
      const bool positioned = wire.setPosition(frame.commonPrefixBits >> 3u);
      wire.setBitPos(static_cast<std::uint8_t>(frame.commonPrefixBits & 7u));
      const bool stringPositioned =
          stringWire.setPosition(frame.commonPrefixStringBits >> 3u);
      stringWire.setBitPos(
          static_cast<std::uint8_t>(frame.commonPrefixStringBits & 7u));
      for (int i = 0; i < 3; ++i)
        (void)wire.get3BitDouble();
      (void)wire.getBitDouble(); // rectangle width
      (void)wire.getBitDouble(); // defined height
      (void)wire.getBitDouble(); // text height
      (void)wire.getBitShort();  // attachment
      (void)wire.getBitShort();  // drawing direction
      (void)wire.getBitDouble(); // extents height
      (void)wire.getBitDouble(); // extents width
      const UTF8STRING wireText = stringWire.getVariableText(version, false);
      (void)wire.getBitShort();
      (void)wire.getBitDouble();
      (void)wire.getBit();
      const std::int32_t wireFlags = wire.getBitLong();
      (void)wire.getBitDouble(); // background scale
      std::int32_t wireRgb = -1;
      bool wireHasRgb = false;
      std::uint8_t wireMethod = 0;
      std::uint8_t wireColorFlags = 0;
      std::uint16_t wireColorIndex = 0;
      UTF8STRING wireName;
      UTF8STRING wireBookName;
      const std::uint32_t wireColor = wire.getCmColor(
          version, &wireRgb, &stringWire, &wireName, &wireBookName, &wireHasRgb,
          &wireMethod, &wireColorFlags, &wireColorIndex);
      const std::int32_t wireTransparency = wire.getBitLong();
      t.expect(
          positioned && stringPositioned && wire.isGood() &&
              stringWire.isGood() && wireText == source.text &&
              wireFlags == source.m_backgroundFlags &&
              wireColor == static_cast<std::uint32_t>(item.scalar) &&
              wireRgb == item.rgb && wireHasRgb == (item.rgb >= 0) &&
              wireMethod == item.method && wireColorFlags == item.flags &&
              wireColorIndex == item.index &&
              wireName == item.colorName && wireBookName == item.bookName &&
              wireTransparency == source.m_backgroundTransparency,
          label + " independent wire walk preserves CMC and following fields");

      dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
      MTextCodecProbe parsed;
      const bool read = parsed.parseDwg(version, &input, frame.handleBits);
      t.expect(read && parsed.text == source.text &&
                   parsed.m_backgroundFlags == source.m_backgroundFlags &&
                   parsed.m_backgroundColor == item.scalar &&
                   parsed.m_backgroundColorTrue == item.rgb &&
                   parsed.m_backgroundColorName == item.combinedName &&
                   parsed.m_backgroundColorDwgMethod == item.method &&
                   parsed.m_backgroundColorDwgFlags == item.flags &&
                   parsed.m_backgroundColorDwgIndex == item.index &&
                   parsed.m_backgroundColorDwgMetadataPresent &&
                   parsed.m_backgroundTransparency ==
                       source.m_backgroundTransparency,
               label + " production parser retains RGB/name/book state");
      if (!read)
        continue;
      const dwgHandle sentinel = input.getHandle();
      t.expect(input.isGood() && sentinel.code == DRW::DwgHardPointer &&
                   sentinel.ref == 0xCAFEu,
               label + " parse leaves following handle aligned");

      EntityDwgFrame replay;
      const bool replayEncoded = makeEntityDwgFrame(version, parsed, replay);
      t.expect(replayEncoded, label + " re-encodes");
      if (replayEncoded) {
        dwgBuffer replayInput(replay.bytes.data(), replay.bytes.size(), &codec);
        MTextCodecProbe reopened;
        const bool reopenedOk =
            reopened.parseDwg(version, &replayInput, replay.handleBits);
        t.expect(reopenedOk && reopened.m_backgroundColor == item.scalar &&
                     reopened.m_backgroundColorTrue == item.rgb &&
                     reopened.m_backgroundColorName == item.combinedName &&
                     reopened.m_backgroundColorDwgMethod == item.method &&
                     reopened.m_backgroundColorDwgFlags == item.flags &&
                     reopened.m_backgroundColorDwgIndex == item.index &&
                     reopened.m_backgroundColorDwgMetadataPresent,
                 label + " preserves CMC on a second local round-trip");
      }
    }
  }

  MTextCodecProbe foregroundSource;
  foregroundSource.handle = 0xA7F0u;
  foregroundSource.text = "MTEXT_FOREGROUND_CMC";
  foregroundSource.basePoint = DRW_Coord(1.0, 2.0, 3.0);
  foregroundSource.height = 1.5;
  foregroundSource.m_definedHeight = 2.75;
  foregroundSource.m_backgroundFlags = 1;
  foregroundSource.m_backgroundScale = 1.25;
  foregroundSource.m_backgroundColor = 42;
  foregroundSource.m_backgroundColorDwgMethod = dwgColor::ACIS;
  EntityDwgFrame foregroundFrame;
  const bool foregroundFramed = makeEntityDwgFrame(
      DRW::AC1024, foregroundSource, foregroundFrame);
  const bool foregroundMutated = foregroundFramed
      && replaceMTextBackgroundCmcMethod(
          foregroundFrame, DRW::AC1024, dwgColor::FOREGROUND);
  t.expect(foregroundMutated,
           "generated MTEXT frame can carry a C5 method control");
  if (foregroundMutated) {
    dwgBuffer input(foregroundFrame.bytes.data(), foregroundFrame.bytes.size(),
                   &codec);
    MTextCodecProbe parsed;
    const bool read = parsed.parseDwg(
        DRW::AC1024, &input, foregroundFrame.handleBits);
    t.expect(read && parsed.m_backgroundColor == 7
                 && parsed.m_backgroundColorTrue == -1
                 && parsed.m_backgroundColorDwgMethod == dwgColor::FOREGROUND
                 && parsed.m_backgroundColorDwgFlags == 0u
                 && parsed.m_backgroundColorDwgIndex == 0u
                 && parsed.m_backgroundColorDwgMetadataPresent,
             "MTEXT retains C5 method while projecting foreground to ACI 7");
    if (read) {
      const dwgHandle sentinel = input.getHandle();
      t.expect(input.isGood() && sentinel.code == DRW::DwgHardPointer
                   && sentinel.ref == 0xCAFEu,
               "MTEXT C5 decode leaves following handle aligned");

      MTextCodecProbe copied = parsed;
      t.expect(copied.m_backgroundColorDwgMethod == dwgColor::FOREGROUND &&
                   copied.m_backgroundColorDwgFlags == 0u &&
                   copied.m_backgroundColorDwgIndex == 0u &&
                   copied.m_backgroundColorDwgMetadataPresent,
               "MTEXT copy preserves retained source CMC metadata");
      MTextCodecProbe assigned;
      assigned = parsed;
      t.expect(assigned.m_backgroundColorDwgMethod == dwgColor::FOREGROUND &&
                   assigned.m_backgroundColorDwgFlags == 0u &&
                   assigned.m_backgroundColorDwgIndex == 0u &&
                   assigned.m_backgroundColorDwgMetadataPresent,
               "MTEXT assignment preserves retained source CMC metadata");

      dwgBufferW rejectedBody(&codec), rejectedStrings(&codec),
          rejectedHandles(&codec);
      const bool reencoded = assigned.encodeDwg(
          DRW::AC1024, &rejectedBody, 0, &rejectedStrings, &rejectedHandles);
      t.expect(!reencoded && rejectedBody.bitCount() == 0u
                   && rejectedStrings.bitCount() == 0u
                   && rejectedHandles.bitCount() == 0u,
               "MTEXT refuses unqualified C5 replay before emitting bytes");

      assigned.resetDwgState();
      t.expect(assigned.m_backgroundColorDwgMethod == 0xFFu &&
                   assigned.m_backgroundColorDwgFlags == 0u &&
                   assigned.m_backgroundColorDwgIndex == 0u &&
                   !assigned.m_backgroundColorDwgMetadataPresent,
               "MTEXT reset clears retained source CMC metadata");
    }
  }

  MTextCodecProbe invalid;
  invalid.text = "must remain unwritten";
  invalid.m_backgroundFlags = 1;
  invalid.m_backgroundColor = 256;
  invalid.m_backgroundColorTrue = 0x01000000;
  dwgBufferW rejectedBody(&codec), rejectedStrings(&codec),
      rejectedHandles(&codec);
  const bool invalidEncoded = invalid.encodeDwg(
      DRW::AC1032, &rejectedBody, 0, &rejectedStrings, &rejectedHandles);
  t.expect(!invalidEncoded && rejectedBody.bitCount() == 0u,
           "MTEXT rejects out-of-range CMC RGB before common prefix output");

  MTextCodecProbe invalidBackgroundScale;
  invalidBackgroundScale.text = "must remain unwritten";
  invalidBackgroundScale.m_backgroundFlags = 1;
  invalidBackgroundScale.m_backgroundColor = 256;
  invalidBackgroundScale.m_backgroundScale =
      std::numeric_limits<double>::quiet_NaN();
  dwgBufferW invalidScaleBody(&codec), invalidScaleStrings(&codec),
      invalidScaleHandles(&codec);
  const bool invalidScaleEncoded = invalidBackgroundScale.encodeDwg(
      DRW::AC1032, &invalidScaleBody, 0, &invalidScaleStrings,
      &invalidScaleHandles);
  t.expect(
      !invalidScaleEncoded && invalidScaleBody.bitCount() == 0u &&
          invalidScaleStrings.bitCount() == 0u &&
          invalidScaleHandles.bitCount() == 0u,
      "MTEXT rejects non-finite background scale before common prefix output");

  MTextCodecProbe namedWithoutStrings;
  namedWithoutStrings.text = "must remain unwritten";
  namedWithoutStrings.m_backgroundFlags = 1;
  namedWithoutStrings.m_backgroundColor = 42;
  namedWithoutStrings.m_backgroundColorName = "detached-name";
  dwgBufferW noStringBody(&codec), noStringHandles(&codec);
  const bool missingStringBuffer = namedWithoutStrings.encodeDwg(
      DRW::AC1032, &noStringBody, 0, nullptr, &noStringHandles);
  t.expect(!missingStringBuffer && noStringBody.bitCount() == 0u &&
               noStringHandles.bitCount() == 0u,
           "MTEXT refuses named CMC without detached stream before output");

  const auto rejectsMetadataBeforeOutput = [&](const char *label,
                                                std::uint8_t flags,
                                                std::uint16_t index,
                                                const char *name) {
    MTextCodecProbe invalidMetadata;
    invalidMetadata.text = "must remain unwritten";
    invalidMetadata.m_backgroundFlags = 1;
    invalidMetadata.m_backgroundColor = 42;
    invalidMetadata.m_backgroundColorDwgMethod = dwgColor::ACIS;
    invalidMetadata.m_backgroundColorDwgFlags = flags;
    invalidMetadata.m_backgroundColorDwgIndex = index;
    invalidMetadata.m_backgroundColorDwgMetadataPresent = true;
    invalidMetadata.m_backgroundColorName = name;
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    const bool encoded = invalidMetadata.encodeDwg(
        DRW::AC1024, &body, 0, &strings, &handles);
    t.expect(!encoded && body.bitCount() == 0u && strings.bitCount() == 0u &&
                 handles.bitCount() == 0u,
             label);
  };
  rejectsMetadataBeforeOutput(
      "MTEXT rejects nonzero reserved CMC index before output", 0u, 1u, "");
  rejectsMetadataBeforeOutput(
      "MTEXT rejects unknown CMC flags before output", 0x80u, 0u, "");
  rejectsMetadataBeforeOutput(
      "MTEXT rejects unflagged retained name before output", 0u, 0u,
      "unflagged-name");

  MTextCodecProbe flaggedEmptyWithoutStream;
  flaggedEmptyWithoutStream.text = "must remain unwritten";
  flaggedEmptyWithoutStream.m_backgroundFlags = 1;
  flaggedEmptyWithoutStream.m_backgroundColor = 42;
  flaggedEmptyWithoutStream.m_backgroundColorDwgMethod = dwgColor::ACIS;
  flaggedEmptyWithoutStream.m_backgroundColorDwgFlags = 1u;
  flaggedEmptyWithoutStream.m_backgroundColorDwgMetadataPresent = true;
  dwgBufferW flaggedEmptyBody(&codec), flaggedEmptyHandles(&codec);
  const bool flaggedEmptyEncoded = flaggedEmptyWithoutStream.encodeDwg(
      DRW::AC1024, &flaggedEmptyBody, 0, nullptr, &flaggedEmptyHandles);
  t.expect(!flaggedEmptyEncoded && flaggedEmptyBody.bitCount() == 0u &&
               flaggedEmptyHandles.bitCount() == 0u,
           "MTEXT requires detached stream for flagged empty CMC name");
}

void testMTextDwgEncodeAllocationRollback(TestContext& t) {
  for (const DRW::Version version : {DRW::AC1024, DRW::AC1032}) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    MTextCodecProbe source;
    source.handle = version == DRW::AC1024 ? 0xAB10u : 0xAB20u;
    source.setDwgType(0x777u);
    source.parentHandle = 0xAB30u;
    source.reactorHandles = {0xAB40u};
    source.xDictHandle = 0xAB50u;
    source.text = "MTEXT_ALLOCATION_RETRY_\xCE\xA9";
    source.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    source.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    source.secPoint = DRW_Coord(1.0, 0.0, 0.0);
    source.widthscale = 8.0;
    source.m_definedHeight = 2.75;
    source.height = 1.5;
    source.m_backgroundFlags = 1;
    source.m_backgroundScale = 1.25;
    source.m_backgroundColor = 256;
    source.m_backgroundColorTrue = 0x123456;
    source.m_backgroundColorName = "book$swatch";
    source.m_backgroundTransparency = 17;

    dwgBufferW expectedBody(&codec), expectedStrings(&codec),
        expectedHandles(&codec);
    expectedBody.putBitLong(0x5A17u);
    expectedStrings.putVariableText(version, "retry-string-sentinel");
    dwgHandle seedHandle;
    seedHandle.code = DRW::DwgSoftPointer;
    seedHandle.size = 1u;
    seedHandle.ref = 0xAAu;
    seedHandle.ref64 = 0xAAu;
    expectedHandles.putHandle(seedHandle);
    MTextCodecProbe expectedSource = source;
    const bool expectedEncoded = expectedSource.encodeDwg(
        version, &expectedBody, 0u, &expectedStrings, &expectedHandles);

    unsigned failures = 0u;
    bool reachedFailureFreeOffset = false;
    bool rollbackAndRetry = true;
    for (long failAt = 0; failAt < 512; ++failAt) {
      MTextCodecProbe attempt = source;
      dwgBufferW body(&codec), strings(&codec), handles(&codec);
      body.putBitLong(0x5A17u);
      strings.putVariableText(version, "retry-string-sentinel");
      handles.putHandle(seedHandle);
      const auto bodyBefore = body.data();
      const auto stringsBefore = strings.data();
      const auto handlesBefore = handles.data();
      const auto bodyBitsBefore = body.bitCount();
      const auto stringBitsBefore = strings.bitCount();
      const auto handleBitsBefore = handles.bitCount();
      const auto handleCountBefore = handles.handleOccurrences().size();

      allocationFailureCountdown = failAt;
      bool encoded = false;
      bool threw = false;
      try {
        encoded = attempt.encodeDwg(version, &body, 0u, &strings, &handles);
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
          && body.data() == bodyBefore && strings.data() == stringsBefore
          && handles.data() == handlesBefore
          && body.bitCount() == bodyBitsBefore
          && strings.bitCount() == stringBitsBefore
          && handles.bitCount() == handleBitsBefore
          && handles.handleOccurrences().size() == handleCountBefore
          && attempt.dwgType() == source.dwgType()
          && attempt.text == source.text
          && attempt.m_backgroundColorName == source.m_backgroundColorName;
      const bool retried = attempt.encodeDwg(
              version, &body, 0u, &strings, &handles)
          && body.data() == expectedBody.data()
          && strings.data() == expectedStrings.data()
          && handles.data() == expectedHandles.data()
          && handles.handleOccurrences().size()
              == expectedHandles.handleOccurrences().size()
          && attempt.dwgType() == 44u
          && body.bitCount() == expectedBody.bitCount()
          && strings.bitCount() == expectedStrings.bitCount()
          && handles.bitCount() == expectedHandles.bitCount();
      rollbackAndRetry = rollbackAndRetry && rolledBack && retried;
      if (!rolledBack || !retried)
        break;
    }
    const std::string label = version == DRW::AC1024
        ? "AC1024 MTEXT" : "AC1032 R2018 MTEXT";
    t.expect(expectedEncoded && failures > 0u && reachedFailureFreeOffset
                 && rollbackAndRetry,
             label + " encoder rolls back allocation failures and retries exactly");

    MTextCodecProbe aliasSource = source;
    aliasSource.m_backgroundFlags = 0;
    aliasSource.m_backgroundColorName.clear();
    aliasSource.m_backgroundColorDwgMetadataPresent = false;
    MTextCodecProbe cleanAliased = aliasSource;
    MTextCodecProbe retryAliased = aliasSource;
    dwgBufferW expectedAlias(&codec), actualAlias(&codec);
    const bool expectedAliasOk = cleanAliased.encodeDwg(
        version, &expectedAlias, 0u, &expectedAlias, &expectedAlias);
    allocationFailureCountdown = 0;
    bool aliasThrew = false;
    bool aliasEncoded = false;
    try {
      aliasEncoded = retryAliased.encodeDwg(version, &actualAlias, 0u,
                                            &actualAlias, &actualAlias);
    } catch (const std::bad_alloc &) {
      aliasThrew = true;
    }
    allocationFailureCountdown = -1;
    const bool aliasRolledBack =
        !aliasEncoded && !aliasThrew && actualAlias.data().empty() &&
        actualAlias.bitCount() == 0u && actualAlias.handleOccurrences().empty();
    const bool aliasRetried =
        retryAliased.encodeDwg(version, &actualAlias, 0u, &actualAlias,
                               &actualAlias) &&
        actualAlias.data() == expectedAlias.data() &&
        actualAlias.handleOccurrences().size() ==
            expectedAlias.handleOccurrences().size() &&
        actualAlias.bitCount() == expectedAlias.bitCount();
    t.expect(expectedAliasOk && aliasRolledBack && aliasRetried,
             label + " preserves all-stream alias state on failure and retry");
    std::cout << label << " allocation failures=" << failures
              << " rollback/retry="
              << (rollbackAndRetry && reachedFailureFreeOffset &&
                          aliasRolledBack && aliasRetried
                      ? "PASS"
                      : "FAIL")
              << '\n';
  }
}

void testTextDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    TextCodecProbe source;
    source.handle = version == DRW::AC1021 ? 0xAC10u : 0xAC20u;
    source.parentHandle = 0xAC30u;
    source.reactorHandles = {0xAC40u};
    source.xDictHandle = 0xAC50u;
    source.setDwgType(0x777u);
    source.text = "TEXT_ALLOCATION_RETRY_\xCE\xA9";
    source.basePoint = DRW_Coord(1.25, 2.5, 3.75);
    source.secPoint = DRW_Coord(4.5, 5.75, 3.75);
    source.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    source.height = 2.5;
    source.widthscale = 0.8;
    source.angle = 15.0;
    source.oblique = 5.0;
    source.alignH = DRW_Text::HCenter;
    source.alignV = DRW_Text::VMiddle;

    dwgBufferW expectedBody(&codec), expectedStrings(&codec),
        expectedHandles(&codec);
    expectedBody.putBitLong(0x5A17u);
    expectedStrings.putVariableText(version, "retry-string-sentinel");
    dwgHandle seedHandle;
    seedHandle.code = DRW::DwgSoftPointer;
    seedHandle.size = 1u;
    seedHandle.ref = 0xAAu;
    seedHandle.ref64 = 0xAAu;
    expectedHandles.putHandle(seedHandle);
    TextCodecProbe expectedSource = source;
    const bool expectedEncoded = expectedSource.encodeDwg(
        version, &expectedBody, 0u, &expectedStrings, &expectedHandles);

    unsigned failures = 0u;
    bool reachedFailureFreeOffset = false;
    bool rollbackAndRetry = true;
    for (long failAt = 0; failAt < 512; ++failAt) {
      TextCodecProbe attempt = source;
      dwgBufferW body(&codec), strings(&codec), handles(&codec);
      body.putBitLong(0x5A17u);
      strings.putVariableText(version, "retry-string-sentinel");
      handles.putHandle(seedHandle);
      const auto bodyBefore = body.data();
      const auto stringsBefore = strings.data();
      const auto handlesBefore = handles.data();
      const auto bodyBitsBefore = body.bitCount();
      const auto stringBitsBefore = strings.bitCount();
      const auto handleBitsBefore = handles.bitCount();
      const auto handleCountBefore = handles.handleOccurrences().size();

      allocationFailureCountdown = failAt;
      bool encoded = false;
      bool threw = false;
      try {
        encoded = attempt.encodeDwg(version, &body, 0u, &strings, &handles);
      } catch (const std::bad_alloc &) {
        threw = true;
      }
      const long countdownAfter = allocationFailureCountdown.exchange(-1);
      if (countdownAfter >= 0) {
        reachedFailureFreeOffset =
            encoded && !threw && body.data() == expectedBody.data() &&
            strings.data() == expectedStrings.data() &&
            handles.data() == expectedHandles.data() &&
            handles.handleOccurrences().size() ==
                expectedHandles.handleOccurrences().size() &&
            attempt.dwgType() == 1u &&
            body.bitCount() == expectedBody.bitCount() &&
            strings.bitCount() == expectedStrings.bitCount() &&
            handles.bitCount() == expectedHandles.bitCount();
        break;
      }

      ++failures;
      const bool rolledBack =
          !encoded && !threw && body.data() == bodyBefore &&
          strings.data() == stringsBefore && handles.data() == handlesBefore &&
          body.bitCount() == bodyBitsBefore &&
          strings.bitCount() == stringBitsBefore &&
          handles.bitCount() == handleBitsBefore &&
          handles.handleOccurrences().size() == handleCountBefore &&
          attempt.dwgType() == source.dwgType() && attempt.text == source.text;
      const bool retried =
          attempt.encodeDwg(version, &body, 0u, &strings, &handles) &&
          body.data() == expectedBody.data() &&
          strings.data() == expectedStrings.data() &&
          handles.data() == expectedHandles.data() &&
          handles.handleOccurrences().size() ==
              expectedHandles.handleOccurrences().size() &&
          attempt.dwgType() == 1u &&
          body.bitCount() == expectedBody.bitCount() &&
          strings.bitCount() == expectedStrings.bitCount() &&
          handles.bitCount() == expectedHandles.bitCount();
      rollbackAndRetry = rollbackAndRetry && rolledBack && retried;
      if (!rolledBack || !retried)
        break;
    }
    const std::string label =
        version == DRW::AC1021 ? "AC1021 TEXT" : "AC1024 TEXT";
    t.expect(expectedEncoded && failures > 0u && reachedFailureFreeOffset &&
                 rollbackAndRetry,
             label +
                 " encoder rolls back allocation failures and retries exactly");

    TextCodecProbe cleanAliased = source;
    TextCodecProbe retryAliased = source;
    dwgBufferW expectedAlias(&codec), actualAlias(&codec);
    const bool expectedAliasOk = cleanAliased.encodeDwg(
        version, &expectedAlias, 0u, &expectedAlias, &expectedAlias);
    allocationFailureCountdown = 0;
    bool aliasThrew = false;
    bool aliasEncoded = false;
    try {
      aliasEncoded = retryAliased.encodeDwg(version, &actualAlias, 0u,
                                            &actualAlias, &actualAlias);
    } catch (const std::bad_alloc &) {
      aliasThrew = true;
    }
    allocationFailureCountdown = -1;
    const bool aliasRolledBack = !aliasEncoded && !aliasThrew &&
                                 actualAlias.data().empty() &&
                                 actualAlias.bitCount() == 0u &&
                                 actualAlias.handleOccurrences().empty() &&
                                 retryAliased.dwgType() == source.dwgType();
    const bool aliasRetried =
        retryAliased.encodeDwg(version, &actualAlias, 0u, &actualAlias,
                               &actualAlias) &&
        actualAlias.data() == expectedAlias.data() &&
        actualAlias.handleOccurrences().size() ==
            expectedAlias.handleOccurrences().size() &&
        retryAliased.dwgType() == 1u &&
        actualAlias.bitCount() == expectedAlias.bitCount();
    t.expect(expectedAliasOk && aliasRolledBack && aliasRetried,
             label + " preserves all-stream alias state on failure and retry");
    std::cout << label << " allocation failures=" << failures
              << " rollback/retry="
              << (rollbackAndRetry && reachedFailureFreeOffset &&
                          aliasRolledBack && aliasRetried
                      ? "PASS"
                      : "FAIL")
              << '\n';
  }
}

void testEntityDwgSpaceRawValidation(TestContext& t) {
  for (const DRW::Version version : {DRW::AC1015, DRW::AC1024}) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW raw(&codec);
    raw.putObjType(version, 19u); // LINE
    if (version < DRW::AC1024)
      raw.putRawLong32(0u); // object-size fallback to the bounded input
    dwgHandle ownHandle;
    ownHandle.code = 0;
    ownHandle.ref = 0;
    ownHandle.ref64 = 0;
    ownHandle.size = 0;
    raw.putHandle(ownHandle);
    raw.putBitShort(0u); // no EED
    raw.putBit(0u); // no proxy graphics
    raw.put2Bits(3u); // ODA's reserved/unused 11 entity mode
    raw.alignToByte();

    dwgBuffer input(raw.data().data(), raw.data().size(), &codec);
    LineCodecProbe parsed;
    parsed.space = DRW::PaperSpace;
    const bool accepted = parsed.parseDwg(version, &input, 0u);
    t.expect(!accepted && parsed.space == DRW::ModelSpace,
             "DWG entity rejects reserved raw space before enum conversion");
  }
}

template <typename Probe>
void checkLineCircleDwgEncodeAllocationRollback(
    TestContext &t, const Probe &source, DRW::Version version,
    DRW_TextCodec &codec, std::uint16_t encodedType,
    const char *label1021, const char *label1024) {
  dwgBufferW expectedBody(&codec), expectedStrings(&codec),
      expectedHandles(&codec);
  expectedBody.putBitLong(0x5A17u);
  expectedStrings.putVariableText(version, "retry-string-sentinel");
  dwgHandle seedHandle;
  seedHandle.code = DRW::DwgSoftPointer;
  seedHandle.size = 1u;
  seedHandle.ref = 0xAAu;
  seedHandle.ref64 = 0xAAu;
  expectedHandles.putHandle(seedHandle);
  Probe expectedSource = source;
  const bool expectedEncoded = expectedSource.encodeDwg(
      version, &expectedBody, 0u, &expectedStrings, &expectedHandles);

  unsigned failures = 0u;
  bool reachedFailureFreeOffset = false;
  bool rollbackAndRetry = true;
  for (long failAt = 0; failAt < 512; ++failAt) {
    Probe attempt = source;
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    body.putBitLong(0x5A17u);
    strings.putVariableText(version, "retry-string-sentinel");
    handles.putHandle(seedHandle);
    const auto bodyBefore = body.data();
    const auto stringsBefore = strings.data();
    const auto handlesBefore = handles.data();
    const auto bodyBitsBefore = body.bitCount();
    const auto stringBitsBefore = strings.bitCount();
    const auto handleBitsBefore = handles.bitCount();
    const auto handleCountBefore = handles.handleOccurrences().size();

    allocationFailureCountdown = failAt;
    bool encoded = false;
    bool threw = false;
    try {
      encoded = attempt.encodeDwg(version, &body, 0u, &strings, &handles);
    } catch (const std::bad_alloc &) {
      threw = true;
    }
    const long countdownAfter = allocationFailureCountdown.exchange(-1);
    if (countdownAfter >= 0) {
      reachedFailureFreeOffset =
          encoded && !threw && body.data() == expectedBody.data() &&
          strings.data() == expectedStrings.data() &&
          handles.data() == expectedHandles.data() &&
          handles.handleOccurrences().size() ==
              expectedHandles.handleOccurrences().size() &&
          attempt.dwgType() == encodedType &&
          body.bitCount() == expectedBody.bitCount() &&
          strings.bitCount() == expectedStrings.bitCount() &&
          handles.bitCount() == expectedHandles.bitCount();
      break;
    }

    ++failures;
    const bool rolledBack =
        !encoded && !threw && body.data() == bodyBefore &&
        strings.data() == stringsBefore && handles.data() == handlesBefore &&
        body.bitCount() == bodyBitsBefore &&
        strings.bitCount() == stringBitsBefore &&
        handles.bitCount() == handleBitsBefore &&
        handles.handleOccurrences().size() == handleCountBefore &&
        attempt.dwgType() == source.dwgType();
    const bool retried =
        attempt.encodeDwg(version, &body, 0u, &strings, &handles) &&
        body.data() == expectedBody.data() &&
        strings.data() == expectedStrings.data() &&
        handles.data() == expectedHandles.data() &&
        handles.handleOccurrences().size() ==
            expectedHandles.handleOccurrences().size() &&
        attempt.dwgType() == encodedType &&
        body.bitCount() == expectedBody.bitCount() &&
        strings.bitCount() == expectedStrings.bitCount() &&
        handles.bitCount() == expectedHandles.bitCount();
    rollbackAndRetry = rollbackAndRetry && rolledBack && retried;
    if (!rolledBack || !retried)
      break;
  }
  const std::string label =
      version == DRW::AC1021 ? label1021 : label1024;
  t.expect(expectedEncoded && failures > 0u && reachedFailureFreeOffset &&
               rollbackAndRetry,
           label +
               " encoder rolls back allocation failures and retries exactly");

  Probe cleanAliased = source;
  Probe retryAliased = source;
  dwgBufferW expectedAlias(&codec), actualAlias(&codec);
  const bool expectedAliasOk = cleanAliased.encodeDwg(
      version, &expectedAlias, 0u, &expectedAlias, &expectedAlias);
  allocationFailureCountdown = 0;
  bool aliasThrew = false;
  bool aliasEncoded = false;
  try {
    aliasEncoded = retryAliased.encodeDwg(version, &actualAlias, 0u,
                                          &actualAlias, &actualAlias);
  } catch (const std::bad_alloc &) {
    aliasThrew = true;
  }
  allocationFailureCountdown = -1;
  const bool aliasRolledBack = !aliasEncoded && !aliasThrew &&
                               actualAlias.data().empty() &&
                               actualAlias.bitCount() == 0u &&
                               actualAlias.handleOccurrences().empty() &&
                               retryAliased.dwgType() == source.dwgType();
  const bool aliasRetried =
      retryAliased.encodeDwg(version, &actualAlias, 0u, &actualAlias,
                             &actualAlias) &&
      actualAlias.data() == expectedAlias.data() &&
      actualAlias.handleOccurrences().size() ==
          expectedAlias.handleOccurrences().size() &&
      retryAliased.dwgType() == encodedType &&
      actualAlias.bitCount() == expectedAlias.bitCount();
  t.expect(expectedAliasOk && aliasRolledBack && aliasRetried,
           label + " preserves all-stream alias state on failure and retry");
  std::cout << label << " allocation failures=" << failures
            << " rollback/retry="
            << (rollbackAndRetry && reachedFailureFreeOffset &&
                        aliasRolledBack && aliasRetried
                    ? "PASS"
                    : "FAIL")
            << '\n';
}

void testLineDwgEncodeAllocationRollback(TestContext &t) {
  for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    LineCodecProbe source;
    source.handle = version == DRW::AC1021 ? 0xAD10u : 0xAD20u;
    source.parentHandle = 0xAD30u;
    source.reactorHandles = {0xAD40u};
    source.xDictHandle = 0xAD50u;
    source.setDwgType(0x777u);
    source.basePoint = DRW_Coord(1.25, 2.5, 0.0);
    source.secPoint = DRW_Coord(4.5, 5.75, 0.0);
    source.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    source.thickness = 0.5;

    checkLineCircleDwgEncodeAllocationRollback(
        t, source, version, codec, 19u, "AC1021 LINE", "AC1024 LINE");
  }
}

template <typename Probe>
void checkEntityDwgEncodeAllocationRollback(TestContext &t, Probe source,
                                            DRW::Version version,
                                            std::uint16_t encodedType,
                                            const std::string &label) {
  DRW_TextCodec codec;
  codec.setVersion(version, false);

  dwgBufferW expectedBody(&codec), expectedStrings(&codec),
      expectedHandles(&codec);
  expectedBody.putBitLong(0x5A17u);
  expectedStrings.putVariableText(version, "retry-string-sentinel");
  dwgHandle seedHandle;
  seedHandle.code = DRW::DwgSoftPointer;
  seedHandle.size = 1u;
  seedHandle.ref = 0xAAu;
  seedHandle.ref64 = 0xAAu;
  expectedHandles.putHandle(seedHandle);
  Probe expectedSource = source;
  const bool expectedEncoded = expectedSource.encodeDwg(
      version, &expectedBody, 0u, &expectedStrings, &expectedHandles);

  unsigned failures = 0u;
  bool reachedFailureFreeOffset = false;
  bool rollbackAndRetry = true;
  for (long failAt = 0; failAt < 512; ++failAt) {
    Probe attempt = source;
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    body.putBitLong(0x5A17u);
    strings.putVariableText(version, "retry-string-sentinel");
    handles.putHandle(seedHandle);
    const auto bodyBefore = body.data();
    const auto stringsBefore = strings.data();
    const auto handlesBefore = handles.data();
    const auto bodyBitsBefore = body.bitCount();
    const auto stringBitsBefore = strings.bitCount();
    const auto handleBitsBefore = handles.bitCount();
    const auto handleCountBefore = handles.handleOccurrences().size();

    allocationFailureCountdown = failAt;
    bool encoded = false;
    bool threw = false;
    try {
      encoded = attempt.encodeDwg(version, &body, 0u, &strings, &handles);
    } catch (const std::bad_alloc &) {
      threw = true;
    }
    const long countdownAfter = allocationFailureCountdown.exchange(-1);
    if (countdownAfter >= 0) {
      reachedFailureFreeOffset =
          encoded && !threw && body.data() == expectedBody.data() &&
          strings.data() == expectedStrings.data() &&
          handles.data() == expectedHandles.data() &&
          handles.handleOccurrences().size() ==
              expectedHandles.handleOccurrences().size() &&
          attempt.dwgType() == encodedType &&
          body.bitCount() == expectedBody.bitCount() &&
          strings.bitCount() == expectedStrings.bitCount() &&
          handles.bitCount() == expectedHandles.bitCount();
      break;
    }

    ++failures;
    const bool rolledBack =
        !encoded && !threw && body.data() == bodyBefore &&
        strings.data() == stringsBefore && handles.data() == handlesBefore &&
        body.bitCount() == bodyBitsBefore &&
        strings.bitCount() == stringBitsBefore &&
        handles.bitCount() == handleBitsBefore &&
        handles.handleOccurrences().size() == handleCountBefore &&
        attempt.dwgType() == source.dwgType();
    const bool retried =
        attempt.encodeDwg(version, &body, 0u, &strings, &handles) &&
        body.data() == expectedBody.data() &&
        strings.data() == expectedStrings.data() &&
        handles.data() == expectedHandles.data() &&
        handles.handleOccurrences().size() ==
            expectedHandles.handleOccurrences().size() &&
        attempt.dwgType() == encodedType &&
        body.bitCount() == expectedBody.bitCount() &&
        strings.bitCount() == expectedStrings.bitCount() &&
        handles.bitCount() == expectedHandles.bitCount();
    rollbackAndRetry = rollbackAndRetry && rolledBack && retried;
    if (!rolledBack || !retried)
      break;
  }

  const bool aliasesPrepared = [&]() {
    Probe cleanAliased = source;
    Probe retryAliased = source;
    dwgBufferW expectedAlias(&codec), actualAlias(&codec);
    const bool expectedAliasOk = cleanAliased.encodeDwg(
        version, &expectedAlias, 0u, &expectedAlias, &expectedAlias);
    allocationFailureCountdown = 0;
    bool aliasThrew = false;
    bool aliasEncoded = false;
    try {
      aliasEncoded = retryAliased.encodeDwg(version, &actualAlias, 0u,
                                            &actualAlias, &actualAlias);
    } catch (const std::bad_alloc &) {
      aliasThrew = true;
    }
    allocationFailureCountdown = -1;
    const bool aliasRolledBack = !aliasEncoded && !aliasThrew &&
                                 actualAlias.data().empty() &&
                                 actualAlias.bitCount() == 0u &&
                                 actualAlias.handleOccurrences().empty() &&
                                 retryAliased.dwgType() == source.dwgType();
    const bool aliasRetried =
        retryAliased.encodeDwg(version, &actualAlias, 0u, &actualAlias,
                               &actualAlias) &&
        actualAlias.data() == expectedAlias.data() &&
        actualAlias.handleOccurrences().size() ==
            expectedAlias.handleOccurrences().size() &&
        retryAliased.dwgType() == encodedType &&
        actualAlias.bitCount() == expectedAlias.bitCount();
    return expectedAliasOk && aliasRolledBack && aliasRetried;
  }();

  t.expect(expectedEncoded && failures > 0u && reachedFailureFreeOffset &&
               rollbackAndRetry,
           label +
               " encoder rolls back allocation failures and retries exactly");
  t.expect(aliasesPrepared,
           label + " preserves all-stream alias state on failure and retry");
  std::cout << label << " allocation failures=" << failures
            << " rollback/retry="
            << (rollbackAndRetry && reachedFailureFreeOffset && aliasesPrepared
                    ? "PASS"
                    : "FAIL")
            << '\n';
}
}
