namespace {
bool makeMLeaderRootFrame(DRW::Version version, MLeaderCodecProbe& source,
                          MLeaderRootFrame& frame) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, 0, &strings, &handles))
        return false;

    // Independently locate the embedded root prefix from the entity common
    // header, class version, and root count. This gives the literal walker a
    // cursor into the serialized bytes without asking the MLeader parser.
    MLeaderCodecProbe prefixSource(source);
    dwgBufferW prefix(&codec), prefixStrings(&codec);
    if (!prefixSource.encodeDwgCommon(version, &prefix, &prefixStrings))
        return false;
    frame.lineColorNameStringStartByte = prefixStrings.size();
    prefix.putBitShort(source.classVersion == 0 ? 2 : source.classVersion);
    prefix.putBitLong(static_cast<std::int32_t>(source.context.roots.size()));
    frame.rootStartBit = prefix.bitCount();

    dwgHandle sentinel;
    sentinel.code = DRW::DwgHardPointer;
    sentinel.ref = 0xCAFEu;
    handles.putHandle(sentinel);
    handles.alignToByte();

    body.alignToByte();
    if (!strings.data().empty())
        body.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        body.putBit(0);
    const std::uint64_t encodedStringBits = strings.size() * 8u + 7u;
    if (encodedStringBits > std::numeric_limits<std::uint16_t>::max())
        return false;
    body.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    body.putBit(1);

    if (!body.isGood() || !strings.isGood() || !handles.isGood()
        || body.bitPos() != 0 || handles.bitPos() != 0
        || handles.size() > std::numeric_limits<std::uint32_t>::max() / 8u)
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.size() * 8u);
    frame.stringBytes = strings.data();
    frame.bytes = body.data();
    frame.bytes.insert(frame.bytes.end(), handles.data().begin(),
                       handles.data().end());
    return frame.rootStartBit < body.bitCount();
}

bool readMLeaderCmc(dwgBuffer& wire, dwgBuffer& wireStrings,
                    DRW::Version version, std::uint8_t& method,
                    std::uint32_t& payload, std::uint8_t& flags,
                    std::string& name, std::string& bookName,
                    std::uint64_t* methodBit) {
    const std::int32_t reservedIndex = wire.getBitShort();
    const std::uint64_t packedStartBit =
        wire.getPosition() * 8u + wire.getBitPos();
    const std::uint32_t packed = static_cast<std::uint32_t>(
        wire.getBitLong());
    if (methodBit != nullptr)
        *methodBit = packedStartBit + 2u + 24u;
    flags = wire.getRawChar8();
    method = static_cast<std::uint8_t>(packed >> 24);
    payload = packed & 0x00FFFFFFu;
    if ((flags & 1u) != 0u)
        name = wireStrings.getVariableText(version, false);
    if ((flags & 2u) != 0u)
        bookName = wireStrings.getVariableText(version, false);
    return wire.isGood() && wireStrings.isGood() && reservedIndex == 0;
}

std::uint8_t expectedMLeaderColorMethod(int scalar, std::int32_t rgb) {
    if (rgb >= 0)
        return static_cast<std::uint8_t>(0xC2u);
    if (scalar == 256)
        return static_cast<std::uint8_t>(0xC0u);
    if (scalar == 0)
        return static_cast<std::uint8_t>(0xC1u);
    return static_cast<std::uint8_t>(0xC3u);
}

std::uint32_t expectedMLeaderColorPayload(int scalar, std::int32_t rgb) {
    if (rgb >= 0)
        return static_cast<std::uint32_t>(rgb);
    if (scalar > 0 && scalar < 256)
        return static_cast<std::uint32_t>(scalar);
    return 0u;
}

std::uint8_t expectedMLeaderColorNameFlags(const std::string& name,
                                          const std::string& bookName) {
    return static_cast<std::uint8_t>(
        (!name.empty() ? 1u : 0u) | (!bookName.empty() ? 2u : 0u));
}

struct MLeaderTailFields {
    bool negative = false;
    std::uint16_t ipe = 0, justification = 0;
    double scaleFactor = 0.0;
    std::uint16_t direction = 0, top = 0, bottom = 0;
    bool extended = false;
};

bool readMLeaderTailFields(DRW::Version version, dwgBuffer& wire,
                           dwgBuffer& strings, const MLeaderCodecProbe& expected,
                           MLeaderTailFields& tail) {
    const std::int32_t count = wire.getBitLong();
    if (count < 0 || static_cast<std::size_t>(count) != expected.blockLabels.size())
        return false;
    for (const auto& label : expected.blockLabels) {
        const std::string text = strings.getVariableText(version, false);
        const std::uint16_t index = wire.getBitShort();
        const double width = wire.getBitDouble();
        if (text != label.labelText || index != label.uiIndex || width != label.width)
            return false;
    }
    tail.negative = wire.getBit() != 0u;
    tail.ipe = wire.getBitShort();
    tail.justification = wire.getBitShort();
    tail.scaleFactor = wire.getBitDouble();
    tail.direction = wire.getBitShort();
    tail.top = wire.getBitShort();
    tail.bottom = wire.getBitShort();
    tail.extended = version >= DRW::AC1027 && wire.getBit() != 0u;
    return wire.isGood() && strings.isGood();
}

bool inspectMLeaderRootWire(DRW::Version version,
                            const MLeaderRootFrame& frame,
                            const MLeaderCodecProbe& expectedEntity,
                            const DRW_MLeaderRoot& expected,
                            MLeaderRootWireBoundaries& boundaries) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBuffer wire(frame.bytes.data(), frame.bytes.size(), &codec);
    dwgBuffer wireStrings(frame.stringBytes.data(), frame.stringBytes.size(),
                          &codec);
    if (!wireStrings.setPosition(frame.lineColorNameStringStartByte))
        return false;
    if (!wire.setPosition(frame.rootStartBit >> 3))
        return false;
    wire.setBitPos(static_cast<std::uint8_t>(frame.rootStartBit & 7u));

    const bool hasLastPoint = wire.getBit();
    const bool hasDogleg = wire.getBit();
    boundaries.flagsEndBit = wire.getPosition() * 8u + wire.getBitPos();
    const DRW_Coord connectionPoint = wire.get3BitDouble();
    boundaries.connectionPointEndBit =
        wire.getPosition() * 8u + wire.getBitPos();
    const DRW_Coord direction = wire.get3BitDouble();
    boundaries.directionEndBit =
        wire.getPosition() * 8u + wire.getBitPos();
    const std::int32_t breakCount = wire.getBitLong();
    if (breakCount != static_cast<std::int32_t>(expected.breaks.size()))
        return false;
    for (const auto& expectedBreak : expected.breaks) {
        const DRW_Coord start = wire.get3BitDouble();
        const DRW_Coord end = wire.get3BitDouble();
        if (start.x != expectedBreak.first.x
            || start.y != expectedBreak.first.y
            || start.z != expectedBreak.first.z
            || end.x != expectedBreak.second.x
            || end.y != expectedBreak.second.y
            || end.z != expectedBreak.second.z)
            return false;
    }
    const std::int32_t leaderIndex = wire.getBitLong();
    const double landingDistance = wire.getBitDouble();
    const std::int32_t leaderLineCount = wire.getBitLong();
    const std::int32_t firstLinePointCount = leaderLineCount > 0
        ? wire.getBitLong() : -1;
    if (!wire.isGood() || leaderLineCount != 1
        || firstLinePointCount
            != static_cast<std::int32_t>(expected.leaderLines.front().points.size()))
        return false;

    const DRW_MLeaderLeaderLine& expectedLine =
        expected.leaderLines.front();
    for (const DRW_Coord& expectedPoint : expectedLine.points) {
        const DRW_Coord point = wire.get3BitDouble();
        if (point.x != expectedPoint.x || point.y != expectedPoint.y
            || point.z != expectedPoint.z)
            return false;
    }
    const std::int32_t lineBreakCount = wire.getBitLong();
    if (lineBreakCount
        != static_cast<std::int32_t>(expectedLine.breaks.size()))
        return false;
    for (const auto& expectedBreak : expectedLine.breaks) {
        const DRW_Coord start = wire.get3BitDouble();
        const DRW_Coord end = wire.get3BitDouble();
        if (start.x != expectedBreak.first.x
            || start.y != expectedBreak.first.y
            || start.z != expectedBreak.first.z
            || end.x != expectedBreak.second.x
            || end.y != expectedBreak.second.y
            || end.z != expectedBreak.second.z)
            return false;
    }
    const std::int32_t lineIndex = wire.getBitLong();
    const std::uint16_t leaderType = wire.getBitShort();
    const bool lineCmcRead = readMLeaderCmc(wire, wireStrings, version,
        boundaries.lineColorMethod, boundaries.lineColorPayload,
        boundaries.lineColorFlags, boundaries.lineColorName,
        boundaries.lineColorBookName, &boundaries.lineColorMethodBit);

    const std::int32_t lineWeight = wire.getBitLong();
    const double lineArrowSize = wire.getBitDouble();
    const std::int32_t lineOverrideFlags = wire.getBitLong();
    const std::uint16_t rootAttachmentDirection = wire.getBitShort();
    const double overallScale = wire.getBitDouble();
    const DRW_Coord contentBasePoint = wire.get3BitDouble();
    const double textHeight = wire.getBitDouble();
    const double arrowHeadSize = wire.getBitDouble();
    const double landingGap = wire.getBitDouble();
    const std::uint16_t styleLeftAttach = wire.getBitShort();
    const std::uint16_t styleRightAttach = wire.getBitShort();
    const std::uint16_t textAlignType = wire.getBitShort();
    const std::uint16_t contextAttachmentType = wire.getBitShort();
    const bool hasTextContents = wire.getBit() != 0u;
    std::string contextTextLabel;
    if (hasTextContents)
        contextTextLabel = wireStrings.getVariableText(version, false);
    bool contextTextCmcRead = true;
    bool contextBgCmcRead = true;
    bool contextBlockCmcRead = true;
    bool hasContentsBlock = false;
    if (hasTextContents) {
        (void)wire.get3BitDouble(); // text normal
        (void)wire.get3BitDouble(); // text location
        (void)wire.get3BitDouble(); // text direction
        (void)wire.getBitDouble();  // text rotation
        (void)wire.getBitDouble();  // boundary width
        (void)wire.getBitDouble();  // boundary height
        (void)wire.getBitDouble();  // line spacing factor
        (void)wire.getBitShort();   // line spacing style
        contextTextCmcRead = readMLeaderCmc(wire, wireStrings, version,
            boundaries.contextColorMethods[0],
            boundaries.contextColorPayloads[0],
            boundaries.contextColorFlags[0],
            boundaries.contextColorNames[0],
            boundaries.contextColorBookNames[0],
            &boundaries.contextColorMethodBits[0]);
        (void)wire.getBitShort();   // alignment
        (void)wire.getBitShort();   // flow direction
        contextBgCmcRead = readMLeaderCmc(wire, wireStrings, version,
            boundaries.contextColorMethods[1],
            boundaries.contextColorPayloads[1],
            boundaries.contextColorFlags[1],
            boundaries.contextColorNames[1],
            boundaries.contextColorBookNames[1],
            &boundaries.contextColorMethodBits[1]);
        (void)wire.getBitDouble();  // background scale factor
        (void)wire.getBitLong();    // background transparency
        (void)wire.getBit();        // background fill enabled
        (void)wire.getBit();        // background mask fill
        (void)wire.getBitShort();   // column type
        (void)wire.getBit();        // text height auto
        (void)wire.getBitDouble();  // column width
        (void)wire.getBitDouble();  // column gutter
        (void)wire.getBit();        // column flow reversed
        const std::int32_t columnSizeCount = wire.getBitLong();
        if (columnSizeCount < 0
            || static_cast<std::size_t>(columnSizeCount) > DRW_MLeader::kMaxLeaderPoints)
            return false;
        for (std::int32_t i = 0; i < columnSizeCount; ++i)
            (void)wire.getBitDouble();
        (void)wire.getBit();        // word break
        (void)wire.getBit();        // reserved/unknown final bit
    } else {
        hasContentsBlock = wire.getBit() != 0u;
        if (hasContentsBlock) {
            (void)wire.get3BitDouble(); // block normal
            (void)wire.get3BitDouble(); // block location
            (void)wire.get3BitDouble(); // block scale
            (void)wire.getBitDouble();  // block rotation
            contextBlockCmcRead = readMLeaderCmc(wire, wireStrings, version,
                boundaries.contextColorMethods[2],
                boundaries.contextColorPayloads[2],
                boundaries.contextColorFlags[2],
                boundaries.contextColorNames[2],
                boundaries.contextColorBookNames[2],
                &boundaries.contextColorMethodBits[2]);
            for (int i = 0; i < 16; ++i)
                (void)wire.getBitDouble();
        }
    }
    const DRW_Coord contextBasePoint = wire.get3BitDouble();
    const DRW_Coord baseDirection = wire.get3BitDouble();
    const DRW_Coord baseVertical = wire.get3BitDouble();
    const bool normalReversed = wire.getBit() != 0u;
    std::uint16_t contextStyleTopAttach = 0;
    std::uint16_t contextStyleBottomAttach = 0;
    if (version >= DRW::AC1024) {
        contextStyleTopAttach = wire.getBitShort();
        contextStyleBottomAttach = wire.getBitShort();
    }

    const std::int32_t entityOverrideFlags = wire.getBitLong();
    const std::uint16_t entityLeaderType = wire.getBitShort();
    const bool leaderCmcRead = readMLeaderCmc(wire, wireStrings, version,
        boundaries.entityColorMethods[0],
        boundaries.entityColorPayloads[0], boundaries.entityColorFlags[0],
        boundaries.entityColorNames[0],
        boundaries.entityColorBookNames[0],
        &boundaries.entityColorMethodBits[0]);
    const std::int32_t entityLeaderLineWeight = wire.getBitLong();
    const bool entityLandingEnabled = wire.getBit() != 0u;
    const bool entityDoglegEnabled = wire.getBit() != 0u;
    const double entityLandingDistance = wire.getBitDouble();
    const double entityDefaultArrowSize = wire.getBitDouble();
    const std::uint16_t entityStyleContentType = wire.getBitShort();
    const std::uint16_t entityStyleLeftAttach = wire.getBitShort();
    const std::uint16_t entityStyleRightAttach = wire.getBitShort();
    const std::uint16_t entityStyleTextAngleType = wire.getBitShort();
    const std::uint16_t entityUnknown175 = wire.getBitShort();
    const bool textCmcRead = readMLeaderCmc(wire, wireStrings, version,
        boundaries.entityColorMethods[1],
        boundaries.entityColorPayloads[1], boundaries.entityColorFlags[1],
        boundaries.entityColorNames[1],
        boundaries.entityColorBookNames[1],
        &boundaries.entityColorMethodBits[1]);
    const bool entityTextFrameEnabled = wire.getBit() != 0u;
    const bool blockCmcRead = readMLeaderCmc(wire, wireStrings, version,
        boundaries.entityColorMethods[2],
        boundaries.entityColorPayloads[2], boundaries.entityColorFlags[2],
        boundaries.entityColorNames[2],
        boundaries.entityColorBookNames[2],
        &boundaries.entityColorMethodBits[2]);
    const DRW_Coord entityBlockScale = wire.get3BitDouble();
    const double entityBlockRotation = wire.getBitDouble();
    const std::uint16_t entityAttachmentType = wire.getBitShort();
    const bool entityAnnotative = wire.getBit() != 0u;
    MLeaderTailFields tail;
    if (!readMLeaderTailFields(version, wire, wireStrings, expectedEntity, tail))
        return false;

    const bool contextColorFieldsMatch = hasTextContents
        ? contextTextCmcRead && contextBgCmcRead
            && boundaries.contextColorMethods[0]
                == expectedMLeaderColorMethod(
                    expectedEntity.context.textColor,
                    expectedEntity.context.textColorRgb)
            && boundaries.contextColorMethods[0]
                == expectedEntity.context.textColorDwgMethod
            && boundaries.contextColorPayloads[0]
                == expectedMLeaderColorPayload(
                    expectedEntity.context.textColor,
                    expectedEntity.context.textColorRgb)
            && boundaries.contextColorFlags[0] == expectedMLeaderColorNameFlags(
                expectedEntity.context.textColorName,
                expectedEntity.context.textColorBookName)
            && boundaries.contextColorNames[0]
                == expectedEntity.context.textColorName
            && boundaries.contextColorBookNames[0]
                == expectedEntity.context.textColorBookName
            && boundaries.contextColorMethods[1]
                == expectedMLeaderColorMethod(
                    expectedEntity.context.bgFillColor,
                    expectedEntity.context.bgFillColorRgb)
            && boundaries.contextColorMethods[1]
                == expectedEntity.context.bgFillColorDwgMethod
            && boundaries.contextColorPayloads[1]
                == expectedMLeaderColorPayload(
                    expectedEntity.context.bgFillColor,
                    expectedEntity.context.bgFillColorRgb)
            && boundaries.contextColorFlags[1] == expectedMLeaderColorNameFlags(
                expectedEntity.context.bgFillColorName,
                expectedEntity.context.bgFillColorBookName)
            && boundaries.contextColorNames[1]
                == expectedEntity.context.bgFillColorName
            && boundaries.contextColorBookNames[1]
                == expectedEntity.context.bgFillColorBookName
        : hasContentsBlock
            ? contextBlockCmcRead
                && boundaries.contextColorMethods[2]
                    == expectedMLeaderColorMethod(
                        expectedEntity.context.blockColor,
                        expectedEntity.context.blockColorRgb)
                && boundaries.contextColorMethods[2]
                    == expectedEntity.context.blockColorDwgMethod
                && boundaries.contextColorPayloads[2]
                    == expectedMLeaderColorPayload(
                        expectedEntity.context.blockColor,
                        expectedEntity.context.blockColorRgb)
                && boundaries.contextColorFlags[2] == expectedMLeaderColorNameFlags(
                    expectedEntity.context.blockColorName,
                    expectedEntity.context.blockColorBookName)
                && boundaries.contextColorNames[2]
                    == expectedEntity.context.blockColorName
                && boundaries.contextColorBookNames[2]
                    == expectedEntity.context.blockColorBookName
            : true;

    return wire.isGood() && lineCmcRead && leaderCmcRead
        && textCmcRead && blockCmcRead
        && contextColorFieldsMatch
        && lineIndex == expectedLine.leaderLineIndex
        && leaderType == expectedLine.leaderType
        && boundaries.lineColorMethod
            == expectedLine.colorDwgMethod
        && boundaries.lineColorPayload
            == expectedMLeaderColorPayload(expectedLine.color,
                                           expectedLine.colorRgb)
        && boundaries.lineColorFlags
            == (expectedLine.colorDwgMetadataPresent
                    ? expectedLine.colorDwgFlags
                    : static_cast<std::uint8_t>(
                          (!expectedLine.colorName.empty() ? 1u : 0u)
                          | (!expectedLine.colorBookName.empty() ? 2u : 0u)))
        && boundaries.lineColorName == expectedLine.colorName
        && boundaries.lineColorBookName == expectedLine.colorBookName
        && contextTextLabel == expectedEntity.context.textLabel
        && lineWeight == expectedLine.lineWeight
        && lineArrowSize == expectedLine.arrowSize
        && lineOverrideFlags == expectedLine.overrideFlags
        && rootAttachmentDirection == expected.attachmentDirection
        && overallScale == expectedEntity.context.overallScale
        && contentBasePoint.x == expectedEntity.context.contentBasePoint.x
        && contentBasePoint.y == expectedEntity.context.contentBasePoint.y
        && contentBasePoint.z == expectedEntity.context.contentBasePoint.z
        && textHeight == expectedEntity.context.textHeight
        && arrowHeadSize == expectedEntity.context.arrowHeadSize
        && landingGap == expectedEntity.context.landingGap
        && styleLeftAttach == expectedEntity.context.styleLeftAttach
        && styleRightAttach == expectedEntity.context.styleRightAttach
        && textAlignType == expectedEntity.context.textAlignType
        && contextAttachmentType == expectedEntity.context.attachmentType
        && hasTextContents == expectedEntity.context.hasTextContents
        && hasContentsBlock == expectedEntity.context.hasContentsBlock
        && contextBasePoint.x == expectedEntity.context.basePoint.x
        && contextBasePoint.y == expectedEntity.context.basePoint.y
        && contextBasePoint.z == expectedEntity.context.basePoint.z
        && baseDirection.x == expectedEntity.context.baseDirection.x
        && baseDirection.y == expectedEntity.context.baseDirection.y
        && baseDirection.z == expectedEntity.context.baseDirection.z
        && baseVertical.x == expectedEntity.context.baseVertical.x
        && baseVertical.y == expectedEntity.context.baseVertical.y
        && baseVertical.z == expectedEntity.context.baseVertical.z
        && normalReversed == expectedEntity.context.isNormalReversed
        && contextStyleTopAttach == expectedEntity.context.styleTopAttach
        && contextStyleBottomAttach == expectedEntity.context.styleBottomAttach
        && entityOverrideFlags == expectedEntity.overrideFlags
        && entityLeaderType == expectedEntity.leaderType
        && boundaries.entityColorMethods[0]
            == expectedMLeaderColorMethod(expectedEntity.leaderColor,
                                          expectedEntity.leaderColorRgb)
        && boundaries.entityColorPayloads[0]
            == expectedMLeaderColorPayload(expectedEntity.leaderColor,
                                           expectedEntity.leaderColorRgb)
        && boundaries.entityColorFlags[0] == expectedMLeaderColorNameFlags(
            expectedEntity.leaderColorName,
            expectedEntity.leaderColorBookName)
        && boundaries.entityColorNames[0] == expectedEntity.leaderColorName
        && boundaries.entityColorBookNames[0]
            == expectedEntity.leaderColorBookName
        && entityLeaderLineWeight == expectedEntity.leaderLineWeight
        && entityLandingEnabled == expectedEntity.landingEnabled
        && entityDoglegEnabled == expectedEntity.doglegEnabled
        && entityLandingDistance == expectedEntity.landingDistance
        && entityDefaultArrowSize == expectedEntity.defaultArrowHeadSize
        && entityStyleContentType == expectedEntity.styleContentType
        && entityStyleLeftAttach == expectedEntity.styleLeftAttach
        && entityStyleRightAttach == expectedEntity.styleRightAttach
        && entityStyleTextAngleType == expectedEntity.styleTextAngleType
        && entityUnknown175 == expectedEntity.unknown175
        && boundaries.entityColorMethods[1]
            == expectedMLeaderColorMethod(expectedEntity.styleTextColor,
                                          expectedEntity.styleTextColorRgb)
        && boundaries.entityColorPayloads[1]
            == expectedMLeaderColorPayload(expectedEntity.styleTextColor,
                                           expectedEntity.styleTextColorRgb)
        && boundaries.entityColorFlags[1] == expectedMLeaderColorNameFlags(
            expectedEntity.styleTextColorName,
            expectedEntity.styleTextColorBookName)
        && boundaries.entityColorNames[1]
            == expectedEntity.styleTextColorName
        && boundaries.entityColorBookNames[1]
            == expectedEntity.styleTextColorBookName
        && entityTextFrameEnabled == expectedEntity.styleTextFrameEnabled
        && boundaries.entityColorMethods[2]
            == expectedMLeaderColorMethod(expectedEntity.styleBlockColor,
                                          expectedEntity.styleBlockColorRgb)
        && boundaries.entityColorPayloads[2]
            == expectedMLeaderColorPayload(expectedEntity.styleBlockColor,
                                           expectedEntity.styleBlockColorRgb)
        && boundaries.entityColorFlags[2] == expectedMLeaderColorNameFlags(
            expectedEntity.styleBlockColorName,
            expectedEntity.styleBlockColorBookName)
        && boundaries.entityColorNames[2]
            == expectedEntity.styleBlockColorName
        && boundaries.entityColorBookNames[2]
            == expectedEntity.styleBlockColorBookName
        && entityBlockScale.x == expectedEntity.styleBlockScale.x
        && entityBlockScale.y == expectedEntity.styleBlockScale.y
        && entityBlockScale.z == expectedEntity.styleBlockScale.z
        && entityBlockRotation == expectedEntity.styleBlockRotation
        && entityAttachmentType == expectedEntity.styleAttachmentType
        && entityAnnotative == expectedEntity.isAnnotative
        && tail.negative == expectedEntity.isTextDirectionNegative
        && tail.ipe == expectedEntity.ipeAlign
        && tail.justification == expectedEntity.justification
        && tail.scaleFactor == expectedEntity.scaleFactor
        && tail.direction == expectedEntity.attachmentDirection
        && tail.top == expectedEntity.styleTopAttach
        && tail.bottom == expectedEntity.styleBottomAttach
        && tail.extended == expectedEntity.leaderExtendedToText
        && hasLastPoint == expected.isContentValid
        && hasDogleg == expected.unknown291
        && connectionPoint.x == expected.connectionPoint.x
        && connectionPoint.y == expected.connectionPoint.y
        && connectionPoint.z == expected.connectionPoint.z
        && direction.x == expected.direction.x
        && direction.y == expected.direction.y
        && direction.z == expected.direction.z
        && leaderIndex == expected.leaderIndex
        && landingDistance == expected.landingDistance
        && leaderLineCount
            == static_cast<std::int32_t>(expected.leaderLines.size())
        && !expected.leaderLines.empty()
        && firstLinePointCount
            == static_cast<std::int32_t>(expected.leaderLines.front().points.size());
}

enum class MLeaderCmcSlot {
    leaderLine,
    contextText,
    contextBackground,
    contextBlock,
    entityLeader,
    entityText,
    entityBlock
};

bool replaceMLeaderCmcMethod(MLeaderRootFrame& frame, DRW::Version version,
                             const MLeaderCodecProbe& expectedEntity,
                             MLeaderCmcSlot slot, std::uint8_t method) {
    if (expectedEntity.context.roots.empty())
        return false;
    MLeaderRootWireBoundaries boundaries;
    if (!inspectMLeaderRootWire(version, frame, expectedEntity,
                                expectedEntity.context.roots.front(),
                                boundaries))
        return false;

    std::uint64_t methodBit = 0;
    switch (slot) {
    case MLeaderCmcSlot::leaderLine:
        methodBit = boundaries.lineColorMethodBit;
        break;
    case MLeaderCmcSlot::contextText:
        methodBit = boundaries.contextColorMethodBits[0];
        break;
    case MLeaderCmcSlot::contextBackground:
        methodBit = boundaries.contextColorMethodBits[1];
        break;
    case MLeaderCmcSlot::contextBlock:
        methodBit = boundaries.contextColorMethodBits[2];
        break;
    case MLeaderCmcSlot::entityLeader:
        methodBit = boundaries.entityColorMethodBits[0];
        break;
    case MLeaderCmcSlot::entityText:
        methodBit = boundaries.entityColorMethodBits[1];
        break;
    case MLeaderCmcSlot::entityBlock:
        methodBit = boundaries.entityColorMethodBits[2];
        break;
    }

    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(frame.bytes.size()) * 8u;
    if (methodBit > totalBits || 8u > totalBits - methodBit)
        return false;
    for (std::uint64_t index = 0; index < 8u; ++index) {
        const std::uint64_t bit = methodBit + index;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        const bool value = (method & (1u << (7u - index))) != 0u;
        std::uint8_t& byte = frame.bytes[static_cast<std::size_t>(bit >> 3u)];
        byte = value ? static_cast<std::uint8_t>(byte | mask)
                     : static_cast<std::uint8_t>(byte & ~mask);
    }
    return true;
}

bool makeMLeaderTruncatedFrame(const MLeaderRootFrame& source,
                               std::uint64_t bodyEndBit,
                               MLeaderRootFrame& truncated) {
    if (source.handleBits % 8u != 0u
        || source.handleBits / 8u > source.bytes.size())
        return false;
    const std::size_t handleBytes = source.handleBits / 8u;
    const std::size_t sourceBodyBytes = source.bytes.size() - handleBytes;
    const std::uint64_t sourceBodyBits =
        static_cast<std::uint64_t>(sourceBodyBytes) * 8u;
    if (bodyEndBit > sourceBodyBits)
        return false;

    dwgBufferW partial;
    for (std::uint64_t bit = 0; bit < bodyEndBit; ++bit) {
        const std::uint8_t value = static_cast<std::uint8_t>(
            (source.bytes[static_cast<std::size_t>(bit >> 3)]
             >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
        partial.putBit(value);
    }

    // Build a minimal valid AC1024+ detached-string footer whose declared
    // string start is exactly bodyEndBit. The byte alignment padding is
    // included in its declared empty-string payload, not the truncated body.
    std::uint16_t emptyStringPadding = 0;
    while ((partial.bitCount() + 17u) % 8u != 0u) {
        partial.putBit(0);
        ++emptyStringPadding;
    }
    partial.putRawShort16(emptyStringPadding);
    partial.putBit(1);
    if (!partial.isGood() || partial.bitPos() != 0)
        return false;

    truncated.bytes = partial.data();
    truncated.bytes.insert(
        truncated.bytes.end(),
        source.bytes.begin() + static_cast<std::ptrdiff_t>(sourceBodyBytes),
        source.bytes.end());
    truncated.handleBits = source.handleBits;
    truncated.rootStartBit = source.rootStartBit;
    return true;
}

void testMLeaderRootFlagFieldOrder(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1024, DRW::AC1032}) {
        for (unsigned flagPair = 0; flagPair < 4; ++flagPair) {
            MLeaderCodecProbe source;
            source.handle = 0xA400u + flagPair
                + static_cast<std::uint32_t>(
                    version == DRW::AC1032 ? 0x100u : 0u);
            source.styleHandle.ref = 0x803u;
            source.leaderLineTypeHandle.ref = 0x804u;
            source.arrowHeadHandle.ref = 0x805u;
            source.styleTextStyleHandle.ref = 0x806u;
            source.styleBlockHandle.ref = 0x807u;
            source.overrideFlags = (1 << 1) | (1 << 15) | (1 << 20);
            source.leaderColor = 256;
            source.leaderColorRgb = 0x00112233;
            source.styleTextColor = 256;
            source.styleTextColorRgb = 0;
            source.styleBlockColor = 256;
            source.styleBlockColorRgb = 0x00D4E5F6;

            DRW_MLeaderRoot root;
            root.isContentValid = (flagPair & 0x2u) != 0;
            root.unknown291 = (flagPair & 0x1u) != 0;
            const double offset = static_cast<double>(flagPair) * 4.0;
            root.connectionPoint = DRW_Coord(
                11.25 + offset, 12.5 + offset, 13.75 + offset);
            root.direction = DRW_Coord(
                21.25 + offset, 22.5 + offset, 23.75 + offset);
            root.breaks.emplace_back(
                DRW_Coord(31.25 + offset, 32.5 + offset, 33.75 + offset),
                DRW_Coord(41.25 + offset, 42.5 + offset, 43.75 + offset));
            root.leaderIndex = 57 + static_cast<std::int32_t>(flagPair);
            root.landingDistance = 2.75 + offset;
            DRW_MLeaderLeaderLine line;
            line.points.emplace_back(51.25 + offset, 52.5 + offset,
                                     53.75 + offset);
            line.points.emplace_back(61.25 + offset, 62.5 + offset,
                                     63.75 + offset);
            line.breaks.emplace_back(
                DRW_Coord(71.25 + offset, 72.5 + offset, 73.75 + offset),
                DRW_Coord(81.25 + offset, 82.5 + offset, 83.75 + offset));
            line.leaderLineIndex = 91 + static_cast<std::int32_t>(flagPair);
            line.color = 256;
            line.colorRgb = flagPair == 0 ? 0 : 0x0012ABEF;
            line.colorDwgMethod = dwgColor::RGB;
            line.lineTypeHandle.ref = 0x801u;
            line.arrowHandle.ref = 0x802u;
            root.leaderLines.push_back(line);
            root.attachmentDirection = 2;
            source.context.roots.push_back(root);

            MLeaderRootFrame frame;
            const bool encoded = makeMLeaderRootFrame(version, source, frame);
            const std::string label = "AC" + std::to_string(
                version == DRW::AC1024 ? 1024 : 1032) + " MLEADER root flags "
                + std::to_string(flagPair);
            t.expect(encoded, label + " generated entity frame encodes");
            if (!encoded)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            MLeaderRootWireBoundaries boundaries;
            const bool wireMatches = inspectMLeaderRootWire(
                version, frame, source, root, boundaries);
            t.expect(wireMatches,
                     label + " literal root cursor reads both 3BDs before break count");
            if (!wireMatches)
                continue;

            for (const auto truncatedAt : {
                     boundaries.flagsEndBit,
                     boundaries.connectionPointEndBit}) {
                MLeaderRootFrame truncatedFrame;
                const bool truncatedBuilt = makeMLeaderTruncatedFrame(
                    frame, truncatedAt, truncatedFrame);
                bool truncatedRejected = false;
                if (truncatedBuilt) {
                    dwgBuffer malformed(truncatedFrame.bytes.data(),
                                         truncatedFrame.bytes.size(), &codec);
                    MLeaderCodecProbe rejected;
                    truncatedRejected = !rejected.parseDwg(
                        version, &malformed, truncatedFrame.handleBits)
                        && !malformed.isGood()
                        && rejected.context.roots.empty();
                }
                t.expect(truncatedBuilt && truncatedRejected,
                         label + " exact required-3BD boundary truncation rejects atomically");
            }

            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            MLeaderCodecProbe parsed;
            const bool read = parsed.parseDwg(version, &input,
                                               frame.handleBits);
            const DRW_MLeaderRoot* decodedRoot =
                parsed.context.roots.empty()
                    ? nullptr : &parsed.context.roots.front();
            const bool fieldsMatch = read && decodedRoot != nullptr
                && parsed.handle == source.handle
                && parsed.overrideFlags == source.overrideFlags
                && parsed.leaderColor == 256
                && parsed.leaderColorRgb == source.leaderColorRgb
                && parsed.styleTextColor == 256
                && parsed.styleTextColorRgb == source.styleTextColorRgb
                && parsed.styleBlockColor == 256
                && parsed.styleBlockColorRgb == source.styleBlockColorRgb
                && decodedRoot->isContentValid == root.isContentValid
                && decodedRoot->unknown291 == root.unknown291
                && decodedRoot->connectionPoint.x == root.connectionPoint.x
                && decodedRoot->connectionPoint.y == root.connectionPoint.y
                && decodedRoot->connectionPoint.z == root.connectionPoint.z
                && decodedRoot->direction.x == root.direction.x
                && decodedRoot->direction.y == root.direction.y
                && decodedRoot->direction.z == root.direction.z
                && decodedRoot->breaks.size() == 1u
                && decodedRoot->breaks.front().first.x
                    == root.breaks.front().first.x
                && decodedRoot->leaderIndex == root.leaderIndex
                && decodedRoot->landingDistance == root.landingDistance
                && decodedRoot->leaderLines.size() == 1u
                && decodedRoot->leaderLines.front().points.size() == 2u
                && decodedRoot->leaderLines.front().leaderLineIndex
                    == line.leaderLineIndex
                && decodedRoot->leaderLines.front().color == 256
                && decodedRoot->leaderLines.front().colorRgb == line.colorRgb
                && decodedRoot->leaderLines.front().colorDwgMethod
                    == line.colorDwgMethod
                && decodedRoot->leaderLines.front().lineTypeHandle.ref
                    == line.lineTypeHandle.ref
                && decodedRoot->leaderLines.front().arrowHandle.ref
                    == line.arrowHandle.ref;
            t.expect(fieldsMatch,
                     label + " parsed root, break, and RGB line-color fields align");
            if (!read)
                continue;

            const dwgHandle sentinel = input.getHandle();
            t.expect(input.isGood() && sentinel.code == DRW::DwgHardPointer
                         && sentinel.ref == 0xCAFEu,
                     label + " entity handle suffix leaves following sentinel aligned");
        }
    }

    for (const std::pair<int, std::int32_t> invalidColor : {
             std::pair<int, std::int32_t>{256, 0x01000000},
             std::pair<int, std::int32_t>{7, 0x00123456}}) {
        MLeaderCodecProbe invalid;
        DRW_MLeaderRoot root;
        DRW_MLeaderLeaderLine line;
        line.color = invalidColor.first;
        line.colorRgb = invalidColor.second;
        root.leaderLines.push_back(line);
        invalid.context.roots.push_back(root);

        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool encoded = invalid.encodeDwg(
            DRW::AC1024, &body, 0, &strings, &handles);
        t.expect(!encoded && body.bitCount() == 0u
                     && strings.bitCount() == 0u
                     && handles.bitCount() == 0u,
                 "invalid MLEADER line RGB is rejected before output");
    }

    for (unsigned field = 0; field < 3u; ++field) {
        MLeaderCodecProbe invalid;
        int* scalar = field == 0u ? &invalid.leaderColor
            : field == 1u ? &invalid.styleTextColor : &invalid.styleBlockColor;
        std::int32_t* rgb = field == 0u ? &invalid.leaderColorRgb
            : field == 1u ? &invalid.styleTextColorRgb
                          : &invalid.styleBlockColorRgb;
        *scalar = 256;
        *rgb = 0x01000000;
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool encoded = invalid.encodeDwg(
            DRW::AC1024, &body, 0, &strings, &handles);
        t.expect(!encoded && body.bitCount() == 0u
                     && strings.bitCount() == 0u
                     && handles.bitCount() == 0u,
                 "MLEADER refuses out-of-range entity CMC RGB before output");
    }

    MLeaderCodecProbe inconsistent;
    inconsistent.leaderColor = 7;
    inconsistent.leaderColorRgb = 0x00123456;
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    dwgBufferW invalidBody(&codec), invalidStrings(&codec), invalidHandles(&codec);
    const bool inconsistentEncoded = inconsistent.encodeDwg(
        DRW::AC1024, &invalidBody, 0, &invalidStrings, &invalidHandles);
    t.expect(!inconsistentEncoded && invalidBody.bitCount() == 0u
                 && invalidStrings.bitCount() == 0u
                 && invalidHandles.bitCount() == 0u,
             "MLEADER refuses non-normalized entity scalar with CMC RGB");
}

template <typename Colors, typename Versions, typename Populate, typename ApplyColor>
void testMLeaderContextColorProfiles(TestContext& t, const Colors& colors,
                                     const Versions& versions,
                                     const Populate& populateLeader,
                                     const ApplyColor& applyColorCase) {
    using ColorCase = typename Colors::value_type;
    for (const DRW::Version version : versions) {
        for (std::size_t i = 0; i < colors.size(); ++i) {
            MLeaderCodecProbe source;
            populateLeader(source,
                0xA400u + static_cast<std::uint32_t>(i)
                    + (version == DRW::AC1032 ? 0x100u : 0u), true,
                colors[i]);
            const ColorCase& textColor = colors[i];
            const ColorCase& background = colors[(i + 2u) % colors.size()];
            const ColorCase& entityLeaderColor =
                colors[(i + 1u) % colors.size()];
            const ColorCase& entityTextColor =
                colors[(i + 2u) % colors.size()];
            const ColorCase& entityBlockColor =
                colors[(i + 3u) % colors.size()];
            applyColorCase(source.leaderColor, source.leaderColorRgb,
                           source.leaderColorDwgMethod, entityLeaderColor);
            applyColorCase(source.styleTextColor, source.styleTextColorRgb,
                           source.styleTextColorDwgMethod, entityTextColor);
            applyColorCase(source.styleBlockColor, source.styleBlockColorRgb,
                           source.styleBlockColorDwgMethod, entityBlockColor);
            source.context.textColor = textColor.scalar;
            source.context.textColorRgb = textColor.rgb;
            source.context.textColorDwgMethod = textColor.method;
            source.context.bgFillColor = background.scalar;
            source.context.bgFillColorRgb = background.rgb;
            source.context.bgFillColorDwgMethod = background.method;

            MLeaderRootFrame frame;
            const bool encoded = makeMLeaderRootFrame(version, source, frame);
            const std::string label = "AC"
                + std::to_string(version == DRW::AC1024 ? 1024 : 1032)
                + " MLEADER text-context CMC " + textColor.label;
            t.expect(encoded, label + " generated frame encodes");
            if (!encoded)
                continue;

            MLeaderRootWireBoundaries boundaries;
            const bool wireMatches = inspectMLeaderRootWire(
                version, frame, source, source.context.roots.front(), boundaries);
            t.expect(wireMatches,
                     label + " independent wire walk preserves text/background CMC order");

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            MLeaderCodecProbe parsed;
            const bool read = parsed.parseDwg(version, &input, frame.handleBits);
            t.expect(read && parsed.context.hasTextContents
                         && parsed.context.textLabel == source.context.textLabel
                         && parsed.context.textStyleHandle.code
                            == DRW::DwgHardPointer
                         && parsed.context.textColor == textColor.scalar
                         && parsed.context.textColorRgb == textColor.rgb
                         && parsed.context.textColorDwgMethod
                             == textColor.method
                         && parsed.context.textColorDwgFlags
                             == source.context.textColorDwgFlags
                         && parsed.context.textColorDwgIndex == 0u
                         && parsed.context.textColorDwgMetadataPresent
                         && parsed.context.bgFillColor == background.scalar
                         && parsed.context.bgFillColorRgb == background.rgb
                         && parsed.context.bgFillColorDwgMethod
                             == background.method
                         && parsed.context.bgFillColorDwgFlags
                             == source.context.bgFillColorDwgFlags
                         && parsed.context.bgFillColorDwgIndex == 0u
                         && parsed.context.bgFillColorDwgMetadataPresent
                         && parsed.context.textColorName
                             == source.context.textColorName
                         && parsed.context.textColorBookName
                             == source.context.textColorBookName
                         && parsed.context.bgFillColorName
                             == source.context.bgFillColorName
                         && parsed.context.bgFillColorBookName
                             == source.context.bgFillColorBookName
                         && parsed.context.roots.front().leaderLines.front()
                             .colorName == "LeaderColor"
                         && parsed.context.roots.front().leaderLines.front()
                             .colorDwgMethod
                             == source.context.roots.front()
                                 .leaderLines.front().colorDwgMethod
                         && parsed.context.roots.front().leaderLines.front()
                             .colorDwgFlags
                             == source.context.roots.front()
                                 .leaderLines.front().colorDwgFlags
                         && parsed.context.roots.front().leaderLines.front()
                             .colorDwgIndex == 0u
                         && parsed.context.roots.front().leaderLines.front()
                             .colorDwgMetadataPresent
                         && parsed.context.roots.front().leaderLines.front()
                             .colorBookName == "LocalBook"
                         && parsed.leaderColorName == source.leaderColorName
                         && parsed.leaderColorBookName
                             == source.leaderColorBookName
                         && parsed.leaderColor == entityLeaderColor.scalar
                         && parsed.leaderColorRgb == entityLeaderColor.rgb
                         && parsed.leaderColorDwgMethod
                             == source.leaderColorDwgMethod
                         && parsed.leaderColorDwgFlags
                             == source.leaderColorDwgFlags
                         && parsed.leaderColorDwgIndex == 0u
                         && parsed.leaderColorDwgMetadataPresent
                         && parsed.styleTextColor == entityTextColor.scalar
                         && parsed.styleTextColorRgb == entityTextColor.rgb
                         && parsed.styleTextColorName
                             == source.styleTextColorName
                         && parsed.styleTextColorBookName
                             == source.styleTextColorBookName
                         && parsed.styleTextColorDwgMethod
                             == source.styleTextColorDwgMethod
                         && parsed.styleTextColorDwgFlags
                             == source.styleTextColorDwgFlags
                         && parsed.styleTextColorDwgIndex == 0u
                         && parsed.styleTextColorDwgMetadataPresent
                         && parsed.styleBlockColor == entityBlockColor.scalar
                         && parsed.styleBlockColorRgb == entityBlockColor.rgb
                         && parsed.styleBlockColorName
                             == source.styleBlockColorName
                         && parsed.styleBlockColorBookName
                             == source.styleBlockColorBookName
                         && parsed.styleBlockColorDwgMethod
                             == source.styleBlockColorDwgMethod
                         && parsed.styleBlockColorDwgFlags
                             == source.styleBlockColorDwgFlags
                         && parsed.styleBlockColorDwgIndex == 0u
                         && parsed.styleBlockColorDwgMetadataPresent,
                     label + " parser retains CMC RGB and optional names through the text branch");
            if (read) {
                const dwgHandle sentinel = input.getHandle();
                t.expect(input.isGood()
                             && sentinel.code == DRW::DwgHardPointer
                             && sentinel.ref == 0xCAFEu,
                         label + " leaves following handle sentinel aligned");
            }
        }

        for (const ColorCase& color : colors) {
            MLeaderCodecProbe source;
            populateLeader(source,
                0xA500u + static_cast<std::uint32_t>(color.scalar)
                    + (version == DRW::AC1032 ? 0x100u : 0u), false,
                color);
            source.context.blockColor = color.scalar;
            source.context.blockColorRgb = color.rgb;
            source.context.blockColorDwgMethod = color.method;

            MLeaderRootFrame frame;
            const bool encoded = makeMLeaderRootFrame(version, source, frame);
            const std::string label = "AC"
                + std::to_string(version == DRW::AC1024 ? 1024 : 1032)
                + " MLEADER block-context CMC " + color.label;
            t.expect(encoded, label + " generated frame encodes");
            if (!encoded)
                continue;

            MLeaderRootWireBoundaries boundaries;
            const bool wireMatches = inspectMLeaderRootWire(
                version, frame, source, source.context.roots.front(), boundaries);
            t.expect(wireMatches,
                     label + " independent wire walk verifies block CMC position and matrix alignment");

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            MLeaderCodecProbe parsed;
            const bool read = parsed.parseDwg(version, &input, frame.handleBits);
            const bool transformMatches = read
                && parsed.context.blockTransform == source.context.blockTransform;
            t.expect(read && parsed.context.hasContentsBlock
                         && parsed.context.blockTableRecordHandle.code
                            == DRW::DwgSoftPointer
                         && parsed.context.blockColor == color.scalar
                         && parsed.context.blockColorRgb == color.rgb
                         && parsed.context.blockColorDwgMethod == color.method
                         && parsed.context.blockColorDwgFlags
                             == source.context.blockColorDwgFlags
                         && parsed.context.blockColorDwgIndex == 0u
                         && parsed.context.blockColorDwgMetadataPresent
                         && parsed.context.blockColorName
                             == source.context.blockColorName
                         && parsed.context.blockColorBookName
                             == source.context.blockColorBookName
                         && parsed.context.roots.front().leaderLines.front()
                             .colorName == "LeaderColor"
                         && parsed.context.roots.front().leaderLines.front()
                             .colorDwgMethod
                             == source.context.roots.front()
                                 .leaderLines.front().colorDwgMethod
                         && parsed.context.roots.front().leaderLines.front()
                             .colorBookName == "LocalBook"
                         && parsed.leaderColorName == source.leaderColorName
                         && parsed.leaderColorBookName
                             == source.leaderColorBookName
                         && parsed.leaderColorDwgMethod
                             == source.leaderColorDwgMethod
                         && parsed.styleTextColorName
                             == source.styleTextColorName
                         && parsed.styleTextColorBookName
                             == source.styleTextColorBookName
                         && parsed.styleTextColorDwgMethod
                             == source.styleTextColorDwgMethod
                         && parsed.styleBlockColorName
                             == source.styleBlockColorName
                         && parsed.styleBlockColorBookName
                             == source.styleBlockColorBookName
                         && parsed.styleBlockColorDwgMethod
                             == source.styleBlockColorDwgMethod
                         && transformMatches,
                     label + " parser retains block CMC, names, and subsequent transform");
            if (read) {
                const dwgHandle sentinel = input.getHandle();
                t.expect(input.isGood()
                             && sentinel.code == DRW::DwgHardPointer
                             && sentinel.ref == 0xCAFEu,
                         label + " leaves following handle sentinel aligned");
            }
        }

    }

}

template <typename ColorCase, typename Populate>
void testMLeaderForegroundAndFlaggedColorProfiles(
    TestContext& t, const Populate& populateLeader) {
    MLeaderCodecProbe foregroundSource;
    populateLeader(foregroundSource, 0xA7F0u, true,
                   ColorCase{7, -1, dwgColor::ACI,
                             "ACI foreground control"});
    MLeaderRootFrame foregroundFrame;
    const bool foregroundFramed = makeMLeaderRootFrame(
        DRW::AC1024, foregroundSource, foregroundFrame);
    const bool foregroundMutated = foregroundFramed
        && replaceMLeaderCmcMethod(
            foregroundFrame, DRW::AC1024, foregroundSource,
            MLeaderCmcSlot::leaderLine, dwgColor::FOREGROUND);
    t.expect(foregroundMutated,
             "generated MLEADER line CMC can carry a C5 foreground control");
    if (foregroundMutated) {
        DRW_TextCodec foregroundCodec;
        foregroundCodec.setVersion(DRW::AC1024, false);
        dwgBuffer input(foregroundFrame.bytes.data(),
                        foregroundFrame.bytes.size(), &foregroundCodec);
        MLeaderCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, foregroundFrame.handleBits);
        const bool lineColorRetained = read
            && !parsed.context.roots.empty()
            && !parsed.context.roots.front().leaderLines.empty()
            && parsed.context.roots.front().leaderLines.front().color == 7
            && parsed.context.roots.front().leaderLines.front().colorRgb == -1
            && parsed.context.roots.front().leaderLines.front().colorDwgMethod
                == dwgColor::FOREGROUND
            && parsed.context.roots.front().leaderLines.front().colorName
                == "LeaderColor"
            && parsed.context.roots.front().leaderLines.front().colorBookName
                == "LocalBook";
        t.expect(lineColorRetained,
                 "MLEADER retains C5 source method while projecting scalar to ACI 7");
        if (read) {
            const dwgHandle sentinel = input.getHandle();
            t.expect(input.isGood() && sentinel.code == DRW::DwgHardPointer
                         && sentinel.ref == 0xCAFEu,
                     "MLEADER C5 line color leaves following handle aligned");

            MLeaderCodecProbe copied(parsed);
            MLeaderCodecProbe assigned;
            assigned = parsed;
            t.expect(copied.context.roots.front().leaderLines.front()
                             .colorDwgMethod == dwgColor::FOREGROUND
                         && assigned.context.roots.front().leaderLines.front()
                             .colorDwgMethod == dwgColor::FOREGROUND,
                     "MLEADER copy and assignment preserve raw line CMC method");

            dwgBufferW rejectedBody(&foregroundCodec),
                rejectedStrings(&foregroundCodec),
                rejectedHandles(&foregroundCodec);
            const bool replayed = assigned.encodeDwg(
                DRW::AC1024, &rejectedBody, 0, &rejectedStrings,
                &rejectedHandles);
            t.expect(!replayed && rejectedBody.bitCount() == 0u
                         && rejectedStrings.bitCount() == 0u
                         && rejectedHandles.bitCount() == 0u,
                     "MLEADER refuses unqualified C5 line-color rewrite before output");

            assigned.resetDwgState();
            t.expect(assigned.context.roots.empty(),
                     "MLEADER reset clears retained per-line source CMC state");
        }
    }

    const auto checkMLeaderForeground = [&t](
            MLeaderCodecProbe& source, MLeaderCmcSlot slot,
            const std::string& label) {
        MLeaderRootFrame frame;
        const bool framed = makeMLeaderRootFrame(
            DRW::AC1024, source, frame);
        const bool mutated = framed && replaceMLeaderCmcMethod(
            frame, DRW::AC1024, source, slot, dwgColor::FOREGROUND);
        t.expect(mutated, label + " generated C5 method control is constructed");
        if (!mutated)
            return;

        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        MLeaderCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, frame.handleBits);
        bool fieldsMatch = false;
        if (read) {
            switch (slot) {
            case MLeaderCmcSlot::contextText:
                fieldsMatch = parsed.context.textColor == 7
                    && parsed.context.textColorRgb == -1
                    && parsed.context.textColorDwgMethod
                        == dwgColor::FOREGROUND
                    && parsed.context.textColorName == "ContextTextColor"
                    && parsed.context.textColorBookName == "ContextTextBook";
                break;
            case MLeaderCmcSlot::entityLeader:
                fieldsMatch = parsed.leaderColor == 7
                    && parsed.leaderColorRgb == -1
                    && parsed.leaderColorDwgMethod == dwgColor::FOREGROUND
                    && parsed.leaderColorName == "LeaderEntityColor"
                    && parsed.leaderColorBookName == "EntityBook";
                break;
            default:
                break;
            }
        }
        t.expect(fieldsMatch,
                 label + " retains C5 identity and scalar ACI-7 projection");
        if (!read)
            return;

        const dwgHandle sentinel = input.getHandle();
        t.expect(input.isGood() && sentinel.code == DRW::DwgHardPointer
                     && sentinel.ref == 0xCAFEu,
                 label + " keeps the following handle aligned");

        MLeaderCodecProbe copied(parsed);
        MLeaderCodecProbe assigned;
        assigned = parsed;
        const auto hasForegroundMethod = [slot](
                const MLeaderCodecProbe& candidate) {
            if (slot == MLeaderCmcSlot::contextText)
                return candidate.context.textColorDwgMethod
                    == dwgColor::FOREGROUND;
            return candidate.leaderColorDwgMethod == dwgColor::FOREGROUND;
        };
        t.expect(hasForegroundMethod(copied)
                     && hasForegroundMethod(assigned),
                 label + " survives MLEADER copy and assignment");

        dwgBufferW rejectedBody(&codec), rejectedStrings(&codec),
            rejectedHandles(&codec);
        const bool replayed = assigned.encodeDwg(
            DRW::AC1024, &rejectedBody, 0, &rejectedStrings,
            &rejectedHandles);
        t.expect(!replayed && rejectedBody.bitCount() == 0u
                     && rejectedStrings.bitCount() == 0u
                     && rejectedHandles.bitCount() == 0u,
                 label + " refuses unqualified C5 rewrite before output");

        assigned.resetDwgState();
        t.expect(assigned.context.textColorDwgMethod == 0xFFu
                     && assigned.context.bgFillColorDwgMethod == 0xFFu
                     && assigned.context.blockColorDwgMethod == 0xFFu
                     && assigned.leaderColorDwgMethod == 0xFFu
                     && assigned.styleTextColorDwgMethod == 0xFFu
                     && assigned.styleBlockColorDwgMethod == 0xFFu
                     && assigned.context.roots.empty(),
                 label + " reset clears retained source CMC methods");
    };

    MLeaderCodecProbe contextForegroundSource;
    populateLeader(contextForegroundSource, 0xA7F1u, true,
                   ColorCase{7, -1, dwgColor::ACI,
                             "context foreground control"});
    contextForegroundSource.context.textColor = 7;
    contextForegroundSource.context.textColorRgb = -1;
    contextForegroundSource.context.textColorDwgMethod = dwgColor::ACI;
    checkMLeaderForeground(contextForegroundSource,
                           MLeaderCmcSlot::contextText,
                           "MLEADER annotation-context text color");

    MLeaderCodecProbe entityForegroundSource;
    populateLeader(entityForegroundSource, 0xA7F2u, true,
                   ColorCase{7, -1, dwgColor::ACI,
                             "entity foreground control"});
    entityForegroundSource.leaderColor = 7;
    entityForegroundSource.leaderColorRgb = -1;
    entityForegroundSource.leaderColorDwgMethod = dwgColor::ACI;
    checkMLeaderForeground(entityForegroundSource,
                           MLeaderCmcSlot::entityLeader,
                           "MLEADER entity leader color");

    MLeaderCodecProbe flaggedEmptySource;
    populateLeader(flaggedEmptySource, 0xA7F3u, true,
                   ColorCase{42, -1, dwgColor::ACI,
                             "flagged-empty color name"});
    DRW_MLeaderLeaderLine& flaggedEmptyLine =
        flaggedEmptySource.context.roots.front().leaderLines.front();
    flaggedEmptyLine.colorName.clear();
    flaggedEmptyLine.colorBookName.clear();
    flaggedEmptyLine.colorDwgFlags = 0x01u;
    flaggedEmptyLine.colorDwgIndex = 0u;
    flaggedEmptyLine.colorDwgMetadataPresent = true;
    MLeaderRootFrame flaggedEmptyFrame;
    const bool flaggedEmptyEncoded = makeMLeaderRootFrame(
        DRW::AC1024, flaggedEmptySource, flaggedEmptyFrame);
    t.expect(flaggedEmptyEncoded,
             "MLEADER encodes source-flagged empty CMC name");
    if (flaggedEmptyEncoded) {
        MLeaderRootWireBoundaries boundaries;
        const bool wireMatches = inspectMLeaderRootWire(
            DRW::AC1024, flaggedEmptyFrame, flaggedEmptySource,
            flaggedEmptySource.context.roots.front(), boundaries);
        t.expect(wireMatches && boundaries.lineColorFlags == 0x01u
                     && boundaries.lineColorName.empty(),
                 "independent MLEADER wire walk preserves flagged-empty CMC name");

        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(flaggedEmptyFrame.bytes.data(),
                        flaggedEmptyFrame.bytes.size(), &codec);
        MLeaderCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, flaggedEmptyFrame.handleBits);
        const bool metadataRetained = read
            && !parsed.context.roots.empty()
            && !parsed.context.roots.front().leaderLines.empty()
            && parsed.context.roots.front().leaderLines.front().colorName.empty()
            && parsed.context.roots.front().leaderLines.front().colorBookName.empty()
            && parsed.context.roots.front().leaderLines.front().colorDwgFlags
                == 0x01u
            && parsed.context.roots.front().leaderLines.front().colorDwgIndex
                == 0u
            && parsed.context.roots.front().leaderLines.front()
                .colorDwgMetadataPresent;
        t.expect(metadataRetained,
                 "MLEADER parser retains CMC flags/index for flagged-empty name");
        if (metadataRetained) {
            MLeaderCodecProbe copied(parsed);
            MLeaderCodecProbe assigned;
            assigned = parsed;
            const auto retainsFlaggedEmpty = [](const MLeaderCodecProbe& value) {
                const auto& line =
                    value.context.roots.front().leaderLines.front();
                return line.colorDwgFlags == 0x01u
                    && line.colorDwgIndex == 0u
                    && line.colorDwgMetadataPresent
                    && line.colorName.empty();
            };
            t.expect(retainsFlaggedEmpty(copied)
                         && retainsFlaggedEmpty(assigned),
                     "MLEADER copy and assignment preserve raw CMC flags/index");

            MLeaderRootFrame replayFrame;
            const bool replayed = makeMLeaderRootFrame(
                DRW::AC1024, assigned, replayFrame);
            MLeaderRootWireBoundaries replayBoundaries;
            const bool replayMatches = replayed && inspectMLeaderRootWire(
                DRW::AC1024, replayFrame, assigned,
                assigned.context.roots.front(), replayBoundaries);
            t.expect(replayMatches
                         && replayBoundaries.lineColorFlags == 0x01u
                         && replayBoundaries.lineColorName.empty(),
                     "MLEADER rewrite preserves source flagged-empty CMC name");

            assigned.resetDwgState();
            t.expect(assigned.leaderColorDwgFlags == 0u
                         && assigned.leaderColorDwgIndex == 0u
                         && !assigned.leaderColorDwgMetadataPresent
                         && assigned.context.roots.empty(),
                     "MLEADER reset clears retained raw CMC metadata");
        }
    }

}

void testMLeaderAnnotContextCmcRgbRetention(TestContext& t) {
    struct ColorCase {
        int scalar;
        std::int32_t rgb;
        std::uint8_t method;
        const char* label;
    };
    const std::array<ColorCase, 4> colors{{
        {256, -1, dwgColor::BYLAYER, "ByLayer"},
        {0, -1, dwgColor::BYBLOCK, "ByBlock"},
        {42, -1, dwgColor::ACI, "ACI"},
        {256, 0x00123456, dwgColor::RGB, "RGB"}
    }};
    const std::array<DRW::Version, 2> versions{{DRW::AC1024, DRW::AC1032}};

    const auto populateLeader = [](MLeaderCodecProbe& source,
                                   std::uint32_t handle,
                                   bool textContext,
                                   const ColorCase& lineColor) {
        source.handle = handle;
        source.styleHandle.ref = 0xA301u;
        source.leaderLineTypeHandle.ref = 0xA302u;
        source.arrowHeadHandle.ref = 0xA303u;
        source.styleTextStyleHandle.ref = 0xA304u;
        source.styleBlockHandle.ref = 0xA305u;
        source.leaderColor = 256;
        source.leaderColorRgb = 0x00112233;
        source.leaderColorDwgMethod = dwgColor::RGB;
        source.leaderColorName = "LeaderEntityColor";
        source.leaderColorBookName = "EntityBook";
        source.styleTextColor = 256;
        source.styleTextColorRgb = 0x00010203;
        source.styleTextColorDwgMethod = dwgColor::RGB;
        source.styleTextColorName = "StyleTextColor";
        source.styleTextColorBookName = "StyleTextBook";
        source.styleBlockColor = 256;
        source.styleBlockColorRgb = 0x00D4E5F6;
        source.styleBlockColorDwgMethod = dwgColor::RGB;
        source.styleBlockColorName = "StyleBlockColor";
        source.styleBlockColorBookName = "StyleBlockBook";
        source.leaderColorDwgFlags = 0x03u;
        source.leaderColorDwgMetadataPresent = true;
        source.styleTextColorDwgFlags = 0x03u;
        source.styleTextColorDwgMetadataPresent = true;
        source.styleBlockColorDwgFlags = 0x03u;
        source.styleBlockColorDwgMetadataPresent = true;
        DRW_MLeaderRoot root;
        root.isContentValid = true;
        root.unknown291 = true;
        root.connectionPoint = DRW_Coord(1.25, 2.5, 3.75);
        root.direction = DRW_Coord(4.25, 5.5, 6.75);
        root.leaderIndex = 7;
        root.landingDistance = 0.625;
        DRW_MLeaderLeaderLine line;
        line.points.emplace_back(7.25, 8.5, 9.75);
        line.leaderLineIndex = 10;
        line.color = lineColor.scalar;
        line.colorRgb = lineColor.rgb;
        line.colorDwgMethod = lineColor.method;
        line.colorName = "LeaderColor";
        line.colorBookName = "LocalBook";
        line.colorDwgFlags = 0x03u;
        line.colorDwgMetadataPresent = true;
        line.lineTypeHandle.ref = 0xA306u;
        line.arrowHandle.ref = 0xA307u;
        root.leaderLines.push_back(line);
        source.context.roots.push_back(root);
        source.context.hasTextContents = textContext;
        source.context.overallScale = 1.25;
        source.context.contentBasePoint = DRW_Coord(11.25, 12.5, 13.75);
        source.context.textHeight = 2.25;
        source.context.arrowHeadSize = 3.25;
        source.context.landingGap = 0.125;
        source.context.basePoint = DRW_Coord(21.25, 22.5, 23.75);
        source.context.baseDirection = DRW_Coord(0.0, 1.0, 0.0);
        source.context.baseVertical = DRW_Coord(0.0, 0.0, 1.0);
        source.context.textColorDwgMethod = dwgColor::BYBLOCK;
        source.context.bgFillColorDwgMethod = dwgColor::BYBLOCK;
        source.context.blockColorDwgMethod = dwgColor::BYBLOCK;
        if (textContext) {
            source.context.textLabel = "context CMC test";
            source.context.textColorName = "ContextTextColor";
            source.context.textColorBookName = "ContextTextBook";
            source.context.textColorDwgFlags = 0x03u;
            source.context.textColorDwgMetadataPresent = true;
            source.context.bgFillColorName = "ContextFillColor";
            source.context.bgFillColorBookName = "ContextFillBook";
            source.context.bgFillColorDwgFlags = 0x03u;
            source.context.bgFillColorDwgMetadataPresent = true;
            source.context.textNormal = DRW_Coord(0.0, 0.0, 1.0);
            source.context.textStyleHandle.ref = 0xA308u;
            source.context.textLocation = DRW_Coord(31.25, 32.5, 33.75);
            source.context.textDirection = DRW_Coord(1.0, 0.0, 0.0);
            source.context.textRotation = 0.25;
            source.context.boundaryWidth = 8.5;
            source.context.boundaryHeight = 4.5;
            source.context.lineSpacingFactor = 1.2;
            source.context.lineSpacingStyle = 1;
            source.context.alignment = 2;
            source.context.flowDirection = 1;
            source.context.bgScaleFactor = 1.75;
            source.context.bgTransparency = 123;
            source.context.bgFillEnabled = true;
            source.context.bgMaskFillOn = true;
            source.context.columnType = 1;
            source.context.columnWidth = 9.5;
            source.context.columnGutter = 0.75;
            source.context.columnSizes = {2.0, 3.0};
            source.context.wordBreak = true;
        } else {
            source.context.hasContentsBlock = true;
            source.context.blockColorName = "ContextBlockColor";
            source.context.blockColorBookName = "ContextBlockBook";
            source.context.blockColorDwgFlags = 0x03u;
            source.context.blockColorDwgMetadataPresent = true;
            source.context.blockTableRecordHandle.ref = 0xA309u;
            source.context.blockNormal = DRW_Coord(0.0, 0.0, 1.0);
            source.context.blockLocation = DRW_Coord(41.25, 42.5, 43.75);
            source.context.blockScale = DRW_Coord(1.5, 2.0, 2.5);
            source.context.blockRotation = 0.5;
            for (std::size_t i = 0; i < source.context.blockTransform.size(); ++i)
                source.context.blockTransform[i] = static_cast<double>(i + 1u);
        }
    };
    const auto applyColorCase = [](int& scalar, std::int32_t& rgb,
                                   std::uint8_t& method,
                                   const ColorCase& color) {
        scalar = color.scalar;
        rgb = color.rgb;
        method = color.method;
    };

    testMLeaderContextColorProfiles(t, colors, versions, populateLeader,
                                    applyColorCase);

    testMLeaderForegroundAndFlaggedColorProfiles<ColorCase>(t, populateLeader);

    const auto rejectsLineMetadataBeforeOutput = [&t](
            std::uint8_t flags, std::uint16_t reservedIndex,
            const UTF8STRING& name, const UTF8STRING& bookName,
            const std::string& label) {
        MLeaderCodecProbe invalid;
        DRW_MLeaderRoot root;
        DRW_MLeaderLeaderLine line;
        line.color = 42;
        line.colorDwgMethod = dwgColor::ACI;
        line.colorName = name;
        line.colorBookName = bookName;
        line.colorDwgFlags = flags;
        line.colorDwgIndex = reservedIndex;
        line.colorDwgMetadataPresent = true;
        root.leaderLines.push_back(line);
        invalid.context.roots.push_back(root);
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool encoded = invalid.encodeDwg(
            DRW::AC1024, &body, 0, &strings, &handles);
        t.expect(!encoded && body.bitCount() == 0u
                     && strings.bitCount() == 0u
                     && handles.bitCount() == 0u,
                 label);
    };
    rejectsLineMetadataBeforeOutput(
        0u, 1u, "", "",
        "MLEADER refuses nonzero reserved CMC index before output");
    rejectsLineMetadataBeforeOutput(
        0x80u, 0u, "", "",
        "MLEADER refuses unknown CMC flags before output");
    rejectsLineMetadataBeforeOutput(
        0u, 0u, "unflagged", "",
        "MLEADER refuses unflagged CMC name before output");

    MLeaderCodecProbe flaggedEmptyWithoutStream;
    DRW_MLeaderRoot flaggedEmptyRoot;
    DRW_MLeaderLeaderLine flaggedEmptyNoStreamLine;
    flaggedEmptyNoStreamLine.color = 42;
    flaggedEmptyNoStreamLine.colorDwgMethod = dwgColor::ACI;
    flaggedEmptyNoStreamLine.colorDwgFlags = 0x01u;
    flaggedEmptyNoStreamLine.colorDwgMetadataPresent = true;
    flaggedEmptyRoot.leaderLines.push_back(flaggedEmptyNoStreamLine);
    flaggedEmptyWithoutStream.context.roots.push_back(flaggedEmptyRoot);
    DRW_TextCodec noStringCodec;
    noStringCodec.setVersion(DRW::AC1024, false);
    dwgBufferW noStringBody(&noStringCodec), noStringHandles(&noStringCodec);
    const bool wroteWithoutStringStream = flaggedEmptyWithoutStream.encodeDwg(
        DRW::AC1024, &noStringBody, 0, nullptr, &noStringHandles);
    t.expect(!wroteWithoutStringStream && noStringBody.bitCount() == 0u
                 && noStringHandles.bitCount() == 0u,
             "MLEADER requires detached stream for flagged-empty CMC name");

    const auto rejectsWithoutOutput = [&t](DRW_MLeaderAnnotContext context,
                                            const std::string& label) {
        MLeaderCodecProbe invalid;
        invalid.context = std::move(context);
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool encoded = invalid.encodeDwg(
            DRW::AC1024, &body, 0, &strings, &handles);
        t.expect(!encoded && body.bitCount() == 0u
                     && strings.bitCount() == 0u
                     && handles.bitCount() == 0u,
                 label + " refuses invalid or unrepresentable context color before output");
    };
    DRW_MLeaderAnnotContext invalidText;
    invalidText.hasTextContents = true;
    invalidText.textColor = 256;
    invalidText.textColorRgb = 0x01000000;
    rejectsWithoutOutput(invalidText, "MLEADER text-context out-of-range RGB");
    DRW_MLeaderAnnotContext invalidBackground;
    invalidBackground.hasTextContents = true;
    invalidBackground.bgFillColor = 7;
    invalidBackground.bgFillColorRgb = 0x00123456;
    rejectsWithoutOutput(invalidBackground, "MLEADER background scalar/RGB mismatch");
    DRW_MLeaderAnnotContext invalidBlock;
    invalidBlock.hasContentsBlock = true;
    invalidBlock.blockColor = 256;
    invalidBlock.blockColorRgb = 0x01000000;
    rejectsWithoutOutput(invalidBlock, "MLEADER block-context out-of-range RGB");
    DRW_MLeaderAnnotContext inactiveRgb;
    inactiveRgb.textColorRgb = 0x00123456;
    rejectsWithoutOutput(inactiveRgb, "MLEADER inactive text-context RGB");
    DRW_MLeaderAnnotContext inactiveNames;
    inactiveNames.textColorName = "InactiveName";
    inactiveNames.textColorBookName = "InactiveBook";
    rejectsWithoutOutput(inactiveNames,
                         "MLEADER inactive text-context CMC names");
    DRW_MLeaderAnnotContext ambiguousBranches;
    ambiguousBranches.hasTextContents = true;
    ambiguousBranches.hasContentsBlock = true;
    rejectsWithoutOutput(ambiguousBranches, "MLEADER ambiguous context branches");
    DRW_MLeaderAnnotContext invalidSentinel;
    invalidSentinel.textColorRgb = -2;
    rejectsWithoutOutput(invalidSentinel, "MLEADER invalid absent-RGB sentinel");

    MLeaderCodecProbe missingStringStream;
    DRW_MLeaderRoot namedRoot;
    DRW_MLeaderLeaderLine namedLine;
    namedLine.color = 256;
    namedLine.colorName = "LeaderColor";
    namedLine.colorBookName = "LocalBook";
    namedRoot.leaderLines.push_back(namedLine);
    missingStringStream.context.roots.push_back(namedRoot);
    DRW_TextCodec missingStreamCodec;
    missingStreamCodec.setVersion(DRW::AC1024, false);
    dwgBufferW missingStreamBody(&missingStreamCodec);
    dwgBufferW missingStreamHandles(&missingStreamCodec);
    const bool missingStreamEncoded = missingStringStream.encodeDwg(
        DRW::AC1024, &missingStreamBody, 0, nullptr, &missingStreamHandles);
    t.expect(!missingStreamEncoded && missingStreamBody.bitCount() == 0u
                 && missingStreamHandles.bitCount() == 0u,
             "MLEADER refuses named CMC when the detached string stream is absent");

    MLeaderCodecProbe copySource;
    copySource.context.textColorRgb = 0;
    copySource.context.bgFillColorRgb = 0x00123456;
    copySource.context.blockColorRgb = 0x00ABCDEF;
    copySource.context.textColorName = "CopyText";
    copySource.context.textColorBookName = "CopyTextBook";
    copySource.leaderColorName = "CopyLeader";
    copySource.leaderColorBookName = "CopyLeaderBook";
    DRW_MLeaderRoot copyRoot;
    DRW_MLeaderLeaderLine copyLine;
    copyLine.colorName = "CopyLine";
    copyLine.colorBookName = "CopyLineBook";
    copyRoot.leaderLines.push_back(copyLine);
    copySource.context.roots.push_back(copyRoot);
    MLeaderCodecProbe copyConstructed(copySource);
    MLeaderCodecProbe copyAssigned;
    copyAssigned = copySource;
    t.expect(copyConstructed.context.textColorRgb == 0
                 && copyConstructed.context.bgFillColorRgb == 0x00123456
                 && copyConstructed.context.blockColorRgb == 0x00ABCDEF
                 && copyAssigned.context.textColorRgb == 0
                 && copyAssigned.context.bgFillColorRgb == 0x00123456
                 && copyAssigned.context.blockColorRgb == 0x00ABCDEF
                 && copyConstructed.context.textColorName == "CopyText"
                 && copyConstructed.context.textColorBookName
                     == "CopyTextBook"
                 && copyConstructed.leaderColorName == "CopyLeader"
                 && copyConstructed.leaderColorBookName == "CopyLeaderBook"
                 && copyConstructed.context.roots.front().leaderLines.front()
                     .colorName == "CopyLine"
                 && copyConstructed.context.roots.front().leaderLines.front()
                     .colorBookName == "CopyLineBook"
                 && copyAssigned.context.textColorName == "CopyText"
                 && copyAssigned.context.textColorBookName == "CopyTextBook"
                 && copyAssigned.leaderColorName == "CopyLeader"
                 && copyAssigned.leaderColorBookName == "CopyLeaderBook"
                 && copyAssigned.context.roots.front().leaderLines.front()
                     .colorName == "CopyLine"
                 && copyAssigned.context.roots.front().leaderLines.front()
                     .colorBookName == "CopyLineBook",
             "MLEADER context CMC companions survive entity copy and assignment");
    copyAssigned.resetDwgState();
    t.expect(copyAssigned.context.textColorRgb == -1
                 && copyAssigned.context.bgFillColorRgb == -1
                 && copyAssigned.context.blockColorRgb == -1
                 && copyAssigned.context.textColorName.empty()
                 && copyAssigned.context.textColorBookName.empty()
                 && copyAssigned.leaderColorName.empty()
                 && copyAssigned.leaderColorBookName.empty()
                 && copyAssigned.context.roots.empty(),
             "MLEADER parse reset clears context RGB and CMC name companions");
}

struct R2018AttributeFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t payloadBit {0};
    std::uint64_t dataBits {0};
    std::uint64_t objectEndBit {0};
};

bool bitAt(const std::vector<std::uint8_t>& bytes, std::uint64_t offset) {
    return ((bytes[static_cast<std::size_t>(offset >> 3)]
             >> (7u - static_cast<unsigned>(offset & 7u))) & 1u) != 0;
}

void setBit(std::vector<std::uint8_t>& bytes, std::uint64_t offset,
            std::uint8_t value) {
    const std::uint8_t mask = static_cast<std::uint8_t>(
        1u << (7u - static_cast<unsigned>(offset & 7u)));
    std::uint8_t& byte = bytes[static_cast<std::size_t>(offset >> 3)];
    byte = static_cast<std::uint8_t>((byte & static_cast<std::uint8_t>(~mask))
        | (value != 0 ? mask : 0));
}

void putBitShortAt(std::vector<std::uint8_t>& bytes, std::uint64_t offset,
                   std::uint16_t value) {
    const std::uint8_t code = value == 0 ? 2u
        : value == 256u ? 3u
        : value <= 255u ? 1u : 0u;
    setBit(bytes, offset, static_cast<std::uint8_t>((code >> 1) & 1u));
    setBit(bytes, offset + 1u, static_cast<std::uint8_t>(code & 1u));
    std::uint64_t bit = offset + 2u;
    if (code == 1u) {
        for (int index = 7; index >= 0; --index)
            setBit(bytes, bit++, static_cast<std::uint8_t>(
                (value >> index) & 1u));
    } else if (code == 0u) {
        for (const std::uint8_t byte : {
                 static_cast<std::uint8_t>(value & 0xFFu),
                 static_cast<std::uint8_t>(value >> 8)}) {
            for (int index = 7; index >= 0; --index)
                setBit(bytes, bit++, static_cast<std::uint8_t>(
                    (byte >> index) & 1u));
        }
    }
}

template<class T>
bool makeR2018AttributeFrame(T& source, dwgBufferW& body,
                             dwgBufferW& strings, dwgBufferW& handles,
                             R2018AttributeFrame& frame) {
    if (!source.encodeDwg(DRW::AC1032, &body, 0, &strings, &handles))
        return false;
    frame.dataBits = body.bitCount();
    const std::size_t markerCount = [&]() {
        const auto& payload = source.m_r2018OuterAnnotativeData;
        if (payload.empty())
            return std::size_t{0};
        std::size_t matches = 0;
        const std::uint64_t payloadBits = payload.size() * 8u;
        for (std::uint64_t start = 0;
             start <= body.bitCount() && payloadBits <= body.bitCount() - start;
             ++start) {
            bool matchesPayload = true;
            for (std::size_t byte = 0; byte < payload.size() && matchesPayload;
                 ++byte) {
                for (unsigned bit = 0; bit < 8u; ++bit) {
                    const bool actual = bitAt(body.data(),
                        start + byte * 8u + bit);
                    const bool expected = ((payload[byte] >> (7u - bit)) & 1u)
                        != 0;
                    if (actual != expected) {
                        matchesPayload = false;
                        break;
                    }
                }
            }
            if (matchesPayload) {
                frame.payloadBit = start;
                ++matches;
            }
        }
        return matches;
    }();
    if ((!source.m_r2018OuterAnnotativeData.empty() && markerCount != 1u)
        || (source.m_r2018OuterAnnotativeData.empty() && markerCount != 0u))
        return false;

    dwgHandle sentinel;
    sentinel.code = DRW::DwgHardPointer;
    sentinel.ref = 0xCAFEu;
    handles.putHandle(sentinel);

    body.alignToByte();
    if (!strings.data().empty())
        body.putBytes(strings.data().data(), strings.data().size());
    for (int bit = 0; bit < 7; ++bit)
        body.putBit(0);
    if (strings.size() * 8u + 7u
        > std::numeric_limits<std::uint16_t>::max())
        return false;
    body.putRawShort16(static_cast<std::uint16_t>(strings.size() * 8u + 7u));
    body.putBit(1);
    frame.objectEndBit = body.bitCount();
    if (!body.isGood() || !strings.isGood() || !handles.isGood()
        || body.bitPos() != 0 || handles.bitPos() != 0
        || handles.size() > std::numeric_limits<std::uint32_t>::max() / 8u)
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.size() * 8u);
    frame.bytes = body.data();
    frame.bytes.insert(frame.bytes.end(), handles.data().begin(),
                       handles.data().end());
    return true;
}

bool inspectR2018OuterPayload(const dwgBufferW& body,
                             const std::vector<std::uint8_t>& expected,
                             std::uint16_t expectedUnknown) {
    if (expected.empty())
        return true;
    std::size_t matches = 0;
    const std::uint64_t payloadBits = expected.size() * 8u;
    for (std::uint64_t start = 10u;
         start <= body.bitCount() && payloadBits <= body.bitCount() - start;
         ++start) {
        bool equal = true;
        for (std::size_t byte = 0; byte < expected.size() && equal; ++byte) {
            for (unsigned bit = 0; bit < 8u; ++bit) {
                const bool actual = bitAt(body.data(),
                    start + byte * 8u + bit);
                const bool wanted = ((expected[byte] >> (7u - bit)) & 1u)
                    != 0;
                if (actual != wanted) {
                    equal = false;
                    break;
                }
            }
        }
        if (!equal)
            continue;
        std::vector<std::uint8_t> mutableBody = body.data();
        dwgBuffer literal(mutableBody.data(), mutableBody.size());
        if (!literal.setPosition((start - 10u) >> 3))
            return false;
        literal.setBitPos(static_cast<std::uint8_t>((start - 10u) & 7u));
        const std::uint16_t size = literal.getBitShort();
        std::vector<std::uint8_t> bytes;
        for (std::size_t index = 0; index < expected.size(); ++index)
            bytes.push_back(literal.getRawChar8());
        const std::uint16_t unknown = literal.getBitShort();
        if (!literal.isGood() || size != expected.size()
            || bytes != expected || unknown != expectedUnknown)
            return false;
        ++matches;
    }
    return matches == 1u;
}

template<class T>
bool roundTripR2018Attribute(T& source, std::uint8_t expectedType,
                             const std::string& expectedPrompt,
                             TestContext& t, const std::string& label) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1032, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    R2018AttributeFrame frame;
    const bool encoded = makeR2018AttributeFrame(source, body, strings,
                                                 handles, frame);
    t.expect(encoded, label + " generated bounded AC1032 frame");
    if (!encoded)
        return false;

    constexpr bool definition = std::is_same<T, AttdefCodecProbe>::value;
    const auto& occurrences = handles.handleOccurrences();
    const bool hasPayload = !source.m_r2018OuterAnnotativeData.empty();
    if (occurrences.size() < (hasPayload ? 3u : 2u)) {
        t.expect(false, label + " missing style or application handle");
        return false;
    }
    const auto& style = occurrences[occurrences.size() - (hasPayload ? 3u : 2u)];
    const auto& app = occurrences[occurrences.size() - 2u];
    t.expect(style.code == DRW::DwgHardPointer && style.reference == 0x13u
                 && (!hasPayload || (app.code == DRW::DwgHardPointer
                     && app.reference == source.m_r2018OuterAnnotativeAppHandle)),
             label + " hard-pointer app/style order matches native attribute class");
    t.expect(hasPayload
                 ? inspectR2018OuterPayload(body,
                       source.m_r2018OuterAnnotativeData,
                       source.m_r2018OuterAnnotativeUnknown)
                 : true,
             label + " literal BS length, bytes, and trailing BS match ODA");

    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    T parsed;
    const bool read = parsed.parseDwg(DRW::AC1032, &input, frame.handleBits);
    t.expect(read && parsed.handle == source.handle
                 && parsed.m_attributeType == expectedType
                 && parsed.tag == source.tag
                 && parsed.text == source.text
                 && parsed.mtext != nullptr
                 && parsed.mtext->text == source.mtext->text
                 && parsed.mtext->m_backgroundColor
                     == source.mtext->m_backgroundColor
                 && parsed.mtext->m_backgroundColorTrue
                     == source.mtext->m_backgroundColorTrue
                 && parsed.mtext->m_backgroundColorName
                     == source.mtext->m_backgroundColorName
                 && parsed.mtext->m_backgroundColorDwgMethod
                     == source.mtext->m_backgroundColorDwgMethod
                 && parsed.mtext->m_backgroundColorDwgFlags
                     == source.mtext->m_backgroundColorDwgFlags
                 && parsed.mtext->m_backgroundColorDwgIndex
                     == source.mtext->m_backgroundColorDwgIndex
                 && parsed.mtext->m_backgroundColorDwgMetadataPresent
                     == source.mtext->m_backgroundColorDwgMetadataPresent
                 && parsed.mtext->m_r2018IsNotAnnotative
                     == source.mtext->m_r2018IsNotAnnotative
                 && parsed.mtext->m_r2018Version
                     == source.mtext->m_r2018Version
                 && parsed.mtext->m_r2018DefaultFlag
                     == source.mtext->m_r2018DefaultFlag
                 && parsed.mtext->m_r2018Attachment
                     == source.mtext->m_r2018Attachment
                 && parsed.mtext->m_r2018XAxisDir.x
                     == source.mtext->m_r2018XAxisDir.x
                 && parsed.mtext->m_r2018XAxisDir.y
                     == source.mtext->m_r2018XAxisDir.y
                 && parsed.mtext->m_r2018XAxisDir.z
                     == source.mtext->m_r2018XAxisDir.z
                 && parsed.mtext->m_r2018InsertionPoint.x
                     == source.mtext->m_r2018InsertionPoint.x
                 && parsed.mtext->m_r2018InsertionPoint.y
                     == source.mtext->m_r2018InsertionPoint.y
                 && parsed.mtext->m_r2018InsertionPoint.z
                     == source.mtext->m_r2018InsertionPoint.z
                 && parsed.mtext->m_r2018RectWidth
                     == source.mtext->m_r2018RectWidth
                 && parsed.mtext->m_r2018RectHeight
                     == source.mtext->m_r2018RectHeight
                 && parsed.mtext->m_r2018ExtentsWidth
                     == source.mtext->m_r2018ExtentsWidth
                 && parsed.mtext->m_r2018ExtentsHeight
                     == source.mtext->m_r2018ExtentsHeight
                 && parsed.mtext->m_r2018ColumnType
                     == source.mtext->m_r2018ColumnType
                 && parsed.mtext->m_r2018ColumnCount
                     == source.mtext->m_r2018ColumnCount
                 && parsed.mtext->m_r2018ColumnWidth
                     == source.mtext->m_r2018ColumnWidth
                 && parsed.mtext->m_r2018ColumnGutter
                     == source.mtext->m_r2018ColumnGutter
                 && parsed.mtext->m_r2018ColumnAutoHeight
                     == source.mtext->m_r2018ColumnAutoHeight
                 && parsed.mtext->m_r2018ColumnFlowReversed
                     == source.mtext->m_r2018ColumnFlowReversed
                 && parsed.mtext->m_r2018ColumnHeights
                     == source.mtext->m_r2018ColumnHeights
                 && parsed.mtext->m_r2018AppIdHandle
                     == (source.mtext->m_r2018AppIdHandle == 0
                            && source.mtext->m_r2018IsNotAnnotative
                            ? DRW::DwgAcadAppIdHandle
                            : source.mtext->m_r2018AppIdHandle)
                 && parsed.m_r2018OuterAnnotativeData
                     == source.m_r2018OuterAnnotativeData
                 && parsed.m_r2018OuterAnnotativeUnknown
                     == source.m_r2018OuterAnnotativeUnknown
                 && parsed.m_r2018OuterAnnotativeAppHandle
                     == (hasPayload
                            ? (source.m_r2018OuterAnnotativeAppHandle == 0
                                ? DRW::DwgAcadAppIdHandle
                                : source.m_r2018OuterAnnotativeAppHandle)
                            : 0u)
                 && parsed.styleH.ref == 0x13u
                 && input.isGood(),
             label + " bounded parse preserves separate outer and nested state");
    if constexpr (definition) {
        t.expect(read && parsed.prompt == expectedPrompt && parsed.lockPosition
                     && parsed.mtext && parsed.mtext->styleH.ref == 0xFE42u,
                 label + " ATTDEF prompt and distinct embedded style");
        for (const unsigned version : {1u, 2u, 255u}) {
            auto bytes = frame.bytes;
            for (unsigned i = 0; i < 8u; ++i)
                setBit(bytes, frame.dataBits - 8u + i, (version >> (7u - i)) & 1u);
            dwgBuffer unsupported(bytes.data(), bytes.size(), &codec);
            dwgBuffer retry(frame.bytes.data(), frame.bytes.size(), &codec);
            t.expect(!parsed.parseDwg(DRW::AC1032, &unsupported, frame.handleBits)
                         && !unsupported.isGood() && parsed.tag.empty() && parsed.prompt.empty()
                         && !parsed.mtext && parsed.m_r2018OuterAnnotativeData.empty()
                         && parsed.m_r2018OuterAnnotativeAppHandle == 0
                         && parsed.parseDwg(DRW::AC1032, &retry, frame.handleBits)
                         && parsed.prompt == expectedPrompt && parsed.mtext
                         && parsed.m_r2018OuterAnnotativeData == source.m_r2018OuterAnnotativeData
                         && retry.getHandle().ref == 0xCAFEu && retry.isGood(),
                     label + " unsupported ATTDEF version resets before version-zero retry");
        }
        // Rebuild the old detached frame, without the final zero RC and
        // with the inherited STYLE after the embedded handles and APPID.
        auto legacy = frame.bytes;
        auto first = legacy.begin() + frame.objectEndBit / 8u;
        std::rotate(first + style.startBit / 8u, first + style.endBit / 8u,
                    first + occurrences.back().startBit / 8u);
        const auto last = (frame.dataBits - 1u) / 8u;
        legacy.erase(legacy.begin() + last);
        auto extra = frame.bytes;
        extra.insert(extra.begin() + last, 0u);
        dwgBuffer malformed(extra.data(), extra.size(), &codec);
        T previous;
        t.expect(!previous.parseDwg(DRW::AC1032, &malformed, frame.handleBits)
                     && !malformed.isGood() && !previous.mtext && previous.prompt.empty(),
                 label + " duplicate version byte rejected before historical retry");
        dwgBuffer old(legacy.data(), legacy.size(), &codec);
        t.expect(previous.parseDwg(DRW::AC1032, &old, frame.handleBits)
                     && previous.prompt == expectedPrompt && previous.lockPosition
                     && previous.styleH.ref == 0x13u && previous.mtext
                     && previous.mtext->styleH.ref == 0xFE42u
                     && previous.m_r2018OuterAnnotativeData == source.m_r2018OuterAnnotativeData
                     && previous.m_r2018OuterAnnotativeAppHandle == source.m_r2018OuterAnnotativeAppHandle
                     && old.getHandle().ref == 0xCAFEu && old.isGood(),
                 label + " historical ATTDEF handles and payload stay aligned");
    }
    const dwgHandle sentinel = input.getHandle();
    t.expect(read && input.isGood() && sentinel.code == DRW::DwgHardPointer
                 && sentinel.ref == 0xCAFEu,
             label + " following handle remains aligned");

    if (hasPayload) {
        const std::uint64_t sizeBit = frame.payloadBit - 10u;
        putBitShortAt(frame.bytes, sizeBit,
                      std::numeric_limits<std::uint16_t>::max());
        dwgBuffer malformed(frame.bytes.data(), frame.bytes.size(), &codec);
        T rejected;
        const bool malformedRead = rejected.parseDwg(
            DRW::AC1032, &malformed, frame.handleBits);
        t.expect(!malformedRead && !malformed.isGood()
                     && rejected.m_r2018OuterAnnotativeData.empty()
                     && rejected.m_r2018OuterAnnotativeAppHandle == 0
                     && rejected.mtext == nullptr && rejected.tag.empty(),
                 label + " hostile outer length is bounded and resets atomically");
    }
    return encoded && read;
}

void testR2018AttributeOuterAnnotativeVectors(TestContext& t) {
    for (const auto version : {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        AttdefCodecProbe source;
        source.handle = 0x210u;
        source.lockPosition = true;
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool ok = source.encodeDwg(version, &body, 0, &strings, &handles);
        dwgBuffer wire(body.data().data(), body.size(), &codec);
        const auto bits = version >= DRW::AC1024 ? 9u : 1u;
        t.expect(ok && body.bitCount() >= bits && setBitPosition(wire, body.bitCount() - bits)
                     && wire.getBit() && (bits == 1u || wire.getRawChar8() == 0) && wire.isGood(),
                 "ATTDEF lock bit precedes a separate version byte from R2010");
    }
    const std::vector<std::uint8_t> payload {0xA5u, 0x5Au, 0x13u};
    for (const bool nonempty : {false, true}) {
        AttribCodecProbe attrib;
        attrib.handle = nonempty ? 0x130u : 0x120u;
        attrib.tag = nonempty ? "MULTILINE_TAG_DATA" : "MULTILINE_TAG_EMPTY";
        attrib.text = "single-line-value";
        attrib.m_attributeType = 2;
        attrib.mtext = std::make_unique<DRW_MText>();
        attrib.mtext->text = "embedded\\Pmessage";
        attrib.mtext->m_backgroundFlags = 1;
        attrib.mtext->m_backgroundScale = 1.25;
        attrib.mtext->m_backgroundColor = 42;
        attrib.mtext->m_backgroundColorDwgMethod = dwgColor::ACIS;
        attrib.mtext->m_backgroundColorDwgFlags = 1u;
        attrib.mtext->m_backgroundColorDwgMetadataPresent = true;
        if (nonempty)
            attrib.mtext->m_backgroundColorName = "nested-color";
        if (nonempty) {
            attrib.mtext->m_r2018IsNotAnnotative = true;
            attrib.mtext->m_r2018Version = 4;
            attrib.mtext->m_r2018DefaultFlag = true;
            attrib.mtext->m_r2018Attachment = 5;
            attrib.mtext->m_r2018XAxisDir = DRW_Coord(1.0, 0.0, 0.0);
            attrib.mtext->m_r2018InsertionPoint =
                DRW_Coord(10.0, 20.0, 0.0);
            attrib.mtext->m_r2018RectWidth = 30.0;
            attrib.mtext->m_r2018RectHeight = 8.0;
            attrib.mtext->m_r2018ExtentsWidth = 29.0;
            attrib.mtext->m_r2018ExtentsHeight = 7.0;
            attrib.mtext->m_r2018ColumnType = 2;
            attrib.mtext->m_r2018ColumnCount = 2;
            attrib.mtext->m_r2018ColumnWidth = 12.0;
            attrib.mtext->m_r2018ColumnGutter = 1.0;
            attrib.mtext->m_r2018ColumnAutoHeight = false;
            attrib.mtext->m_r2018ColumnFlowReversed = true;
            attrib.mtext->m_r2018ColumnHeights = {6.0, 7.0};
            attrib.m_r2018OuterAnnotativeData = payload;
            attrib.m_r2018OuterAnnotativeAppHandle = 0x1234u;
        }
        roundTripR2018Attribute(attrib, 2, {}, t,
            nonempty ? "R2018 multiline ATTRIB nonempty annotation"
                     : "R2018 multiline ATTRIB empty annotation");

        AttdefCodecProbe attdef;
        attdef.handle = nonempty ? 0x230u : 0x220u;
        attdef.tag = nonempty ? "MULTILINE_DEF_TAG_DATA"
                             : "MULTILINE_DEF_TAG_EMPTY";
        attdef.prompt = "Distinct prompt";
        attdef.text = "default-value";
        attdef.m_attributeType = 4;
        attdef.mtext = std::make_unique<DRW_MText>();
        attdef.mtext->text = "definition\\Pcontents";
        attdef.lockPosition = true;
        attdef.mtext->styleH.ref = 0xFE42u;
        attdef.mtext->m_backgroundFlags = 1;
        attdef.mtext->m_backgroundScale = 1.5;
        attdef.mtext->m_backgroundColor = 256;
        attdef.mtext->m_backgroundColorTrue = 0;
        attdef.mtext->m_backgroundColorDwgMethod = dwgColor::RGB;
        attdef.mtext->m_backgroundColorDwgFlags = 3u;
        attdef.mtext->m_backgroundColorDwgMetadataPresent = true;
        attdef.mtext->m_backgroundColorName = "nested-black";
        attdef.mtext->m_backgroundColorDwgIndex = 0u;
        if (nonempty) {
            attdef.mtext->m_r2018IsNotAnnotative = true;
            attdef.mtext->m_r2018Version = 3;
            attdef.mtext->m_r2018DefaultFlag = true;
            attdef.mtext->m_r2018Attachment = 4;
            attdef.mtext->m_r2018XAxisDir = DRW_Coord(1.0, 0.0, 0.0);
            attdef.mtext->m_r2018InsertionPoint = DRW_Coord(3.0, 4.0, 0.0);
            attdef.mtext->m_r2018RectWidth = 24.0;
            attdef.mtext->m_r2018RectHeight = 8.0;
            attdef.mtext->m_r2018ExtentsWidth = 23.0;
            attdef.mtext->m_r2018ExtentsHeight = 7.0;
            attdef.mtext->m_r2018ColumnType = 2;
            attdef.mtext->m_r2018ColumnCount = 2;
            attdef.mtext->m_r2018ColumnWidth = 10.0;
            attdef.mtext->m_r2018ColumnGutter = 0.5;
            attdef.mtext->m_r2018ColumnAutoHeight = false;
            attdef.mtext->m_r2018ColumnFlowReversed = true;
            attdef.mtext->m_r2018ColumnHeights = {5.0, 6.0};
            attdef.m_r2018OuterAnnotativeData = payload;
            attdef.m_r2018OuterAnnotativeAppHandle = 0x1234u;
        }
        roundTripR2018Attribute(attdef, 4, "Distinct prompt", t,
            nonempty ? "R2018 multiline ATTDEF nonempty annotation"
                     : "R2018 multiline ATTDEF empty annotation");
    }

    AttribCodecProbe wrongAttribType;
    wrongAttribType.m_attributeType = 4;
    wrongAttribType.mtext = std::make_unique<DRW_MText>();
    dwgBufferW rejectedAttribBody, rejectedAttribStrings,
        rejectedAttribHandles;
    t.expect(!wrongAttribType.encodeDwg(DRW::AC1032, &rejectedAttribBody, 0,
                    &rejectedAttribStrings, &rejectedAttribHandles),
             "ATTRIB refuses ATTDEF-only R2018 attribute type 4");

    AttdefCodecProbe wrongAttdefType;
    wrongAttdefType.m_attributeType = 2;
    wrongAttdefType.mtext = std::make_unique<DRW_MText>();
    dwgBufferW rejectedAttdefBody, rejectedAttdefStrings,
        rejectedAttdefHandles;
    t.expect(!wrongAttdefType.encodeDwg(DRW::AC1032, &rejectedAttdefBody, 0,
                    &rejectedAttdefStrings, &rejectedAttdefHandles),
             "ATTDEF refuses ATTRIB-only R2018 attribute type 2");

    AttribCodecProbe oldVersion;
    oldVersion.m_attributeType = 2;
    oldVersion.mtext = std::make_unique<DRW_MText>();
    oldVersion.m_r2018OuterAnnotativeData = payload;
    dwgBufferW oldBody, oldStrings, oldHandles;
    t.expect(!oldVersion.encodeDwg(DRW::AC1027, &oldBody, 0,
                    &oldStrings, &oldHandles),
             "R2018 outer annotation state refuses pre-AC1032 DWG output");

    AttribCodecProbe orphanHandle;
    orphanHandle.m_attributeType = 2;
    orphanHandle.mtext = std::make_unique<DRW_MText>();
    orphanHandle.m_r2018OuterAnnotativeAppHandle = 0x1234u;
    dwgBufferW orphanBody, orphanStrings, orphanHandles;
    t.expect(!orphanHandle.encodeDwg(DRW::AC1032, &orphanBody, 0,
                    &orphanStrings, &orphanHandles),
             "outer app handle without conditional annotation bytes is refused");
}

void testR2018OuterAnnotativeStateCopyReset(TestContext& t) {
    const std::vector<std::uint8_t> payload {0x12u, 0xA5u, 0xFEu};
    AttribCodecProbe attrib;
    attrib.m_attributeType = 2u;
    attrib.m_r2018OuterAnnotativeData = payload;
    attrib.m_r2018OuterAnnotativeUnknown = 0u;
    attrib.m_r2018OuterAnnotativeAppHandle = 0xF00DCAFDu;
    attrib.m_r2018OuterAnnotativeAppIdName = "LOCAL_OUTER_APP";
    attrib.mtext = std::make_unique<DRW_MText>();
    attrib.mtext->text = "outer-copy-control";

    AttribCodecProbe attribCopy(attrib);
    t.expect(attribCopy.m_r2018OuterAnnotativeData == payload
                 && attribCopy.m_r2018OuterAnnotativeUnknown == 0u
                 && attribCopy.m_r2018OuterAnnotativeAppHandle == 0xF00DCAFDu
                 && attribCopy.m_r2018OuterAnnotativeAppIdName
                     == "LOCAL_OUTER_APP"
                 && attribCopy.mtext != nullptr
                 && attribCopy.mtext != attrib.mtext
                 && attribCopy.mtext->text == "outer-copy-control",
             "ATTRIB copy constructor preserves outer APPID identity and deep-copies MTEXT");
    AttribCodecProbe attribAssigned;
    attribAssigned = attrib;
    t.expect(attribAssigned.m_r2018OuterAnnotativeData == payload
                 && attribAssigned.m_r2018OuterAnnotativeAppHandle == 0xF00DCAFDu
                 && attribAssigned.m_r2018OuterAnnotativeAppIdName
                     == "LOCAL_OUTER_APP",
             "ATTRIB copy assignment preserves outer APPID identity");
    AttribCodecProbe attribMoved(std::move(attribAssigned));
    t.expect(attribMoved.m_r2018OuterAnnotativeData == payload
                 && attribMoved.m_r2018OuterAnnotativeAppHandle == 0xF00DCAFDu
                 && attribMoved.m_r2018OuterAnnotativeAppIdName
                     == "LOCAL_OUTER_APP",
             "ATTRIB move preserves outer APPID identity");
    AttribCodecProbe attribReset;
    attribReset.m_r2018OuterAnnotativeData = payload;
    attribReset.m_r2018OuterAnnotativeUnknown = 1u;
    attribReset.m_r2018OuterAnnotativeAppHandle = 0xF00DCAFDu;
    attribReset.m_r2018OuterAnnotativeAppIdName = "LOCAL_OUTER_APP";
    attribReset.mtext = std::make_unique<DRW_MText>();
    attribReset.resetAttribDwgState();
    t.expect(attribReset.m_r2018OuterAnnotativeData.empty()
                 && attribReset.m_r2018OuterAnnotativeUnknown == 0u
                 && attribReset.m_r2018OuterAnnotativeAppHandle == 0u
                 && attribReset.m_r2018OuterAnnotativeAppIdName.empty()
                 && attribReset.mtext == nullptr,
             "ATTRIB reset clears outer APPID identity and payload");

    AttdefCodecProbe attdef;
    attdef.prompt = "outer prompt";
    attdef.m_attributeType = 4u;
    attdef.m_r2018OuterAnnotativeData = payload;
    attdef.m_r2018OuterAnnotativeAppHandle = 0xF00DCAFDu;
    attdef.m_r2018OuterAnnotativeAppIdName = "LOCAL_OUTER_APP";
    attdef.mtext = std::make_unique<DRW_MText>();
    attdef.mtext->text = "outer-definition-control";

    AttdefCodecProbe attdefCopy(attdef);
    t.expect(attdefCopy.prompt == "outer prompt"
                 && attdefCopy.m_r2018OuterAnnotativeData == payload
                 && attdefCopy.m_r2018OuterAnnotativeAppHandle == 0xF00DCAFDu
                 && attdefCopy.m_r2018OuterAnnotativeAppIdName
                     == "LOCAL_OUTER_APP"
                 && attdefCopy.mtext != nullptr
                 && attdefCopy.mtext != attdef.mtext
                 && attdefCopy.mtext->text == "outer-definition-control",
             "ATTDEF copy constructor preserves prompt and outer APPID identity");
    AttdefCodecProbe attdefAssigned;
    attdefAssigned = attdef;
    t.expect(attdefAssigned.prompt == "outer prompt"
                 && attdefAssigned.m_r2018OuterAnnotativeData == payload
                 && attdefAssigned.m_r2018OuterAnnotativeAppIdName
                     == "LOCAL_OUTER_APP",
             "ATTDEF copy assignment preserves prompt and outer APPID identity");
    AttdefCodecProbe attdefMoved(std::move(attdefAssigned));
    t.expect(attdefMoved.prompt == "outer prompt"
                 && attdefMoved.m_r2018OuterAnnotativeData == payload
                 && attdefMoved.m_r2018OuterAnnotativeAppHandle == 0xF00DCAFDu
                 && attdefMoved.m_r2018OuterAnnotativeAppIdName
                     == "LOCAL_OUTER_APP",
             "ATTDEF move preserves prompt and outer APPID identity");
    AttdefCodecProbe attdefReset;
    attdefReset.prompt = "outer prompt";
    attdefReset.m_r2018OuterAnnotativeData = payload;
    attdefReset.m_r2018OuterAnnotativeUnknown = 1u;
    attdefReset.m_r2018OuterAnnotativeAppHandle = 0xF00DCAFDu;
    attdefReset.m_r2018OuterAnnotativeAppIdName = "LOCAL_OUTER_APP";
    attdefReset.mtext = std::make_unique<DRW_MText>();
    attdefReset.resetDwgState();
    t.expect(attdefReset.prompt.empty()
                 && attdefReset.m_r2018OuterAnnotativeData.empty()
                 && attdefReset.m_r2018OuterAnnotativeUnknown == 0u
                 && attdefReset.m_r2018OuterAnnotativeAppHandle == 0u
                 && attdefReset.m_r2018OuterAnnotativeAppIdName.empty()
                 && attdefReset.mtext == nullptr,
             "ATTDEF reset clears prompt and outer APPID identity/payload");
}

bool makeAc1014ScaleUnitFrame(double paperUnits, double drawingUnits,
                              std::vector<std::uint8_t>& bytes) {
    constexpr DRW::Version version = DRW::AC1014;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec);
    body.putBitShort(0u); // unknown flag
    body.putVariableText(version, "");
    body.putBitDouble(paperUnits);
    body.putBitDouble(drawingUnits);
    body.putBit(0u); // not the 1:1 unit scale
    if (!body.isGood())
        return false;

    const auto putObject = [&](dwgBufferW& output,
                               std::uint32_t objectSize) {
        output.putObjType(version, 1u); // direct-parser test type
        dwgHandle ownHandle;
        ownHandle.ref = 0x550u;
        ownHandle.ref64 = ownHandle.ref;
        output.putHandle(ownHandle);
        output.putBitShort(0u); // no EED
        output.putRawLong32(objectSize);
        output.putBitLong(0); // no reactors
        appendBits(output, body);
        return output.isGood();
    };

    dwgBufferW sizing(&codec);
    if (!putObject(sizing, 0u)
        || sizing.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    dwgBufferW object(&codec);
    const auto objectSize = static_cast<std::uint32_t>(sizing.bitCount());
    if (!putObject(object, objectSize)
        || object.bitCount() != sizing.bitCount())
        return false;
    bytes = object.data();
    return true;
}

bool makeDictionaryWithDefaultHandleRoleFrame(
    bool wrongDefaultHandleRole, std::vector<std::uint8_t>& bytes) {
    constexpr DRW::Version version = DRW::AC1015;
    constexpr std::uint32_t objectHandle = 0x550u;
    constexpr std::uint32_t ownerHandle = 0x500u;
    constexpr std::uint32_t entryHandle = 0x551u;
    constexpr std::uint32_t sentinelHandle = 0x552u;

    DRW_TextCodec codec;
    codec.setVersion(version, false);

    DictionaryWithDefaultCodecProbe source;
    source.handle = objectHandle;
    source.parentHandle = ownerHandle;
    source.cloning = 1;
    source.hardOwner = 1;
    source.m_entries.push_back({"Default", entryHandle});
    source.m_defaultEntryHandle = entryHandle;

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, &strings, &handles)
        || !strings.isGood() || !strings.data().empty()
        || handles.handleOccurrences().size() != 4u)
        return false;

    const auto& handleOccurrences = handles.handleOccurrences();
    const DRW::DwgHandleWriteOccurrence defaultOccurrence =
        handleOccurrences.back();
    if (defaultOccurrence.code != DRW::DwgHardPointer
        || defaultOccurrence.reference != entryHandle
        || (defaultOccurrence.startBit & 7u) != 0u)
        return false;

    dwgHandle sentinel;
    sentinel.code = DRW::DwgSoftPointer;
    sentinel.ref = sentinelHandle;
    sentinel.ref64 = sentinelHandle;
    handles.putHandle(sentinel);
    if (!handles.isGood())
        return false;

    if (wrongDefaultHandleRole) {
        const std::size_t headerOffset = static_cast<std::size_t>(
            defaultOccurrence.startBit / 8u);
        if (headerOffset >= handles.data().size())
            return false;
        const std::uint8_t encodedSize = static_cast<std::uint8_t>(
            handles.data()[headerOffset] & 0x0Fu);
        handles.data()[headerOffset] = static_cast<std::uint8_t>(
            (DRW::DwgSoftPointer << 4u) | encodedSize);
    }

    dwgBufferW frame(&codec);
    frame.putObjType(version, DRW_DictionaryWithDefault::kDwgClassNum);
    const std::uint64_t sizeFieldBit = frame.bitCount();
    frame.putRawLong32(0u); // patched to the start of the handle stream
    dwgHandle ownHandle;
    ownHandle.ref = objectHandle;
    frame.putHandle(ownHandle);
    frame.putBitShort(0u); // no EED
    frame.putBitLong(0); // no reactors
    appendBits(frame, body);
    if (!frame.isGood()
        || frame.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.patchRawLong32AtBit(
        sizeFieldBit, static_cast<std::uint32_t>(frame.bitCount()));
    appendBits(frame, handles);
    if (!frame.isGood())
        return false;
    bytes = frame.data();
    return true;
}
}
