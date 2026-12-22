namespace {
struct EntityDwgFrame {
  std::vector<std::uint8_t> bytes;
  std::vector<std::uint8_t> bodyBytes;
  std::vector<std::uint8_t> stringBytes;
  std::uint32_t handleBits{0};
  std::uint64_t commonPrefixBits{0};
  std::uint64_t commonPrefixStringBits{0};
};

struct ViewportFrame {
    std::vector<std::uint8_t> bytes;
    std::vector<std::uint8_t> bodyBytes;
    std::vector<std::uint8_t> stringBytes;
    std::uint32_t handleBits {0};
    std::uint64_t commonPrefixBits {0};
    std::uint64_t commonPrefixStringBits {0};
};

struct LightFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t commonPrefixBits {0};
    std::size_t stringOffsetBytes {0};
    std::size_t stringByteCount {0};
};

struct SectionObjectFrame {
    std::vector<std::uint8_t> bytes;
    std::vector<std::uint8_t> stringBytes;
    std::uint32_t handleBits {0};
    std::uint64_t commonPrefixBits {0};
};

bool makeViewportFrame(DRW::Version version, ViewportCodecProbe& source,
                       ViewportFrame& frame) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);

    ViewportCodecProbe prefixSource(source);
    dwgBufferW commonPrefix(&codec), commonStrings(&codec);
    if (!prefixSource.encodeCommonPrefix(version, &commonPrefix,
                                          &commonStrings))
        return false;
    frame.commonPrefixBits = commonPrefix.bitCount();
    frame.commonPrefixStringBits = commonStrings.bitCount();

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, 0, &strings, &handles))
        return false;
    dwgHandle sentinel;
    sentinel.code = DRW::DwgHardPointer;
    sentinel.ref = 0xCAFEu;
    handles.putHandle(sentinel);
    handles.alignToByte();

    body.alignToByte();
    frame.bodyBytes = body.data();
    frame.stringBytes = strings.data();
    if (!strings.data().empty())
        body.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        body.putBit(0u);
    const std::uint64_t encodedStringBits = strings.size() * 8u + 7u;
    if (encodedStringBits > std::numeric_limits<std::uint16_t>::max())
        return false;
    body.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    body.putBit(1u);

    if (!body.isGood() || !handles.isGood() || body.bitPos() != 0
        || handles.bitPos() != 0
        || handles.size() > std::numeric_limits<std::uint32_t>::max() / 8u)
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.size() * 8u);
    frame.bytes = body.data();
    frame.bytes.insert(frame.bytes.end(), handles.data().begin(),
                       handles.data().end());
    return true;
}

void testViewportAmbientColorMethod(TestContext& t) {
    struct ColorCase {
        std::uint32_t index;
        std::int32_t rgb;
        std::uint8_t method;
        std::uint8_t flags;
        const char* colorName;
        const char* bookName;
        const char* label;
    };
    const std::array<ColorCase, 4> cases{{
        {256u, -1, dwgColor::BYLAYER, 1u, "", "", "ByLayer flagged-empty"},
        {0u, -1, dwgColor::BYBLOCK, 3u, "block-color", "block-book",
         "ByBlock named"},
        {42u, -1, dwgColor::ACIS, 2u, "", "aci-book", "ACI book-only"},
        {256u, 0x123456, dwgColor::RGB, 3u, "true-color", "palette",
         "RGB named"}
    }};
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);

    for (std::size_t i = 0; i < cases.size(); ++i) {
        const ColorCase& item = cases[i];
        ViewportCodecProbe source;
        source.handle = 0xB100u + static_cast<std::uint32_t>(i);
        source.ambientColor = item.index;
        source.ambientColorRgb = item.rgb;
        source.ambientColorMethod = item.method;
        source.ambientColorDwgFlags = item.flags;
        source.ambientColorDwgIndex = 0u;
        source.ambientColorDwgMetadataPresent = true;
        source.ambientColorName = item.bookName[0] == '\0'
            ? item.colorName
            : std::string(item.bookName) + "$" + item.colorName;
        ViewportFrame frame;
        const std::string label = std::string("AC1024 VIEWPORT ambient ")
            + item.label;
        const bool encoded = makeViewportFrame(DRW::AC1024, source, frame);
        t.expect(encoded, label + " generated frame builds");
        if (!encoded)
            continue;

        dwgBuffer wire(frame.bodyBytes.data(), frame.bodyBytes.size(), &codec);
        dwgBuffer stringWire(frame.stringBytes.data(),
                             frame.stringBytes.size(), &codec);
        const bool bodyPositioned =
            wire.setPosition(frame.commonPrefixBits >> 3u);
        wire.setBitPos(
            static_cast<std::uint8_t>(frame.commonPrefixBits & 7u));
        const bool stringPositioned = stringWire.setPosition(
            frame.commonPrefixStringBits >> 3u);
        stringWire.setBitPos(static_cast<std::uint8_t>(
            frame.commonPrefixStringBits & 7u));
        for (int field = 0; field < 5; ++field)
            (void)wire.getBitDouble();
        for (int field = 0; field < 12; ++field)
            (void)wire.getBitDouble();
        for (int field = 0; field < 8; ++field)
            (void)wire.getRawDouble();
        (void)wire.getBitShort();  // circle zoom
        (void)wire.getBitShort();  // major grid lines
        (void)wire.getBitLong();   // frozen layer count
        (void)wire.getBitLong();   // status flags
        (void)stringWire.getVariableText(DRW::AC1024, false); // style sheet
        (void)wire.getRawChar8();  // render mode
        (void)wire.getBit();
        (void)wire.getBit();
        for (int field = 0; field < 9; ++field)
            (void)wire.getBitDouble();  // UCS origin, X, Y axes
        (void)wire.getBitDouble();      // UCS elevation
        (void)wire.getBitShort();       // UCS orthographic type
        (void)wire.getBitShort();       // shade plot mode
        (void)wire.getBit();            // default lighting
        (void)wire.getRawChar8();       // default lighting type
        (void)wire.getBitDouble();      // brightness
        (void)wire.getBitDouble();      // contrast
        std::int32_t wireRgb = -1;
        bool wireHasRgb = false;
        std::uint8_t wireMethod = 0u;
        std::uint8_t wireFlags = 0u;
        std::uint16_t wireIndex = 0u;
        UTF8STRING wireName;
        UTF8STRING wireBookName;
        const std::uint32_t wireScalar = wire.getCmColor(
            DRW::AC1024, &wireRgb, &stringWire, &wireName, &wireBookName,
            &wireHasRgb, &wireMethod, &wireFlags, &wireIndex);
        t.expect(bodyPositioned && stringPositioned && wire.isGood()
                     && stringWire.isGood() && wireIndex == 0u
                     && wireScalar == item.index && wireRgb == item.rgb
                     && wireHasRgb == (item.rgb >= 0)
                     && wireMethod == item.method && wireFlags == item.flags
                     && wireName == item.colorName
                     && wireBookName == item.bookName,
                 label + " independent CMC wire walk checks flags/index");

        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        ViewportCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, frame.handleBits);
        t.expect(read && input.isGood()
                     && parsed.ambientColorMethod == item.method
                     && parsed.ambientColor == item.index
                     && parsed.ambientColorRgb == item.rgb
                     && parsed.ambientColorDwgFlags == item.flags
                     && parsed.ambientColorDwgIndex == 0u
                     && parsed.ambientColorDwgMetadataPresent
                     && parsed.ambientColorName
                         == (item.bookName[0] == '\0'
                                 ? item.colorName
                                 : std::string(item.bookName) + "$"
                                       + item.colorName),
                 label + " parser retains complete CMC metadata");
        if (read) {
            const dwgHandle sentinel = input.getHandle();
            t.expect(input.isGood()
                         && sentinel.code == DRW::DwgHardPointer
                         && sentinel.ref == 0xCAFEu,
                     label + " parser leaves the following handle aligned");

            if (i == 0u) {
                ViewportCodecProbe copied(parsed);
                ViewportCodecProbe assigned;
                assigned = parsed;
                const bool copiedMetadata =
                    copied.ambientColorMethod == item.method
                    && copied.ambientColorDwgFlags == item.flags
                    && copied.ambientColorDwgIndex == 0u
                    && copied.ambientColorDwgMetadataPresent
                    && assigned.ambientColorMethod == item.method
                    && assigned.ambientColorDwgFlags == item.flags
                    && assigned.ambientColorDwgIndex == 0u
                    && assigned.ambientColorDwgMetadataPresent;
                assigned.resetDwgState();
                t.expect(copiedMetadata
                             && assigned.ambientColorDwgFlags == 0u
                             && assigned.ambientColorDwgIndex == 0u
                             && !assigned.ambientColorDwgMetadataPresent,
                         "VIEWPORT ambient CMC metadata copies and resets");
            }

            ViewportFrame replay;
            const bool replayEncoded =
                makeViewportFrame(DRW::AC1024, parsed, replay);
            t.expect(replayEncoded,
                     label + " parsed metadata can be rewritten");
            if (replayEncoded) {
                dwgBuffer replayInput(replay.bytes.data(), replay.bytes.size(),
                                      &codec);
                ViewportCodecProbe reopened;
                const bool reopenedOk = reopened.parseDwg(
                    DRW::AC1024, &replayInput, replay.handleBits);
                t.expect(reopenedOk
                             && reopened.ambientColorDwgFlags == item.flags
                             && reopened.ambientColorDwgIndex == 0u
                             && reopened.ambientColorDwgMetadataPresent
                             && reopened.ambientColorMethod == item.method
                             && reopened.ambientColorName
                                 == parsed.ambientColorName,
                         label + " retains metadata after a rewrite/read cycle");
            }
        }
    }

    const auto rejectsBeforeCommonPrefix = [&](const char* label,
                                                std::uint8_t flags,
                                                std::uint16_t index,
                                                std::uint8_t method,
                                                const char* name,
                                                bool detachedStrings) {
        ViewportCodecProbe invalid;
        invalid.ambientColor = 42u;
        invalid.ambientColorMethod = method;
        invalid.ambientColorDwgFlags = flags;
        invalid.ambientColorDwgIndex = index;
        invalid.ambientColorDwgMetadataPresent = true;
        invalid.ambientColorName = name;
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool encoded = invalid.encodeDwg(
            DRW::AC1024, &body, 0, detachedStrings ? &strings : nullptr,
            &handles);
        t.expect(!encoded && body.bitCount() == 0u
                     && strings.bitCount() == 0u
                     && handles.bitCount() == 0u,
                 label);
    };
    rejectsBeforeCommonPrefix(
        "VIEWPORT refuses nonzero reserved ambient CMC index", 0u, 1u,
        dwgColor::ACIS, "", true);
    rejectsBeforeCommonPrefix(
        "VIEWPORT refuses unknown ambient CMC flags", 0x80u, 0u,
        dwgColor::ACIS, "", true);
    rejectsBeforeCommonPrefix(
        "VIEWPORT refuses ambient color name missing its flag", 0u, 0u,
        dwgColor::ACIS, "unflagged", true);
    rejectsBeforeCommonPrefix(
        "VIEWPORT refuses unsupported ambient C5 method", 0u, 0u,
        dwgColor::FOREGROUND, "", true);
    rejectsBeforeCommonPrefix(
        "VIEWPORT requires detached stream for flagged-empty name", 1u, 0u,
        dwgColor::ACIS, "", false);

    ViewportCodecProbe legacyAmbient;
    legacyAmbient.ambientColor = 42u;
    dwgBufferW legacyBody(&codec), legacyStrings(&codec), legacyHandles(&codec);
    const bool legacyEncoded = legacyAmbient.encodeDwg(
        DRW::AC1018, &legacyBody, 0, &legacyStrings, &legacyHandles);
    t.expect(!legacyEncoded && legacyBody.bitCount() == 0u
                 && legacyStrings.bitCount() == 0u
                 && legacyHandles.bitCount() == 0u,
             "VIEWPORT refuses ambient CMC loss before pre-R2007 output");

    ViewportCodecProbe reset;
    reset.ambientColorDwgFlags = 3u;
    reset.ambientColorDwgIndex = 5u;
    reset.ambientColorDwgMetadataPresent = true;
    reset.resetDwgState();
    t.expect(reset.ambientColorDwgFlags == 0u
                 && reset.ambientColorDwgIndex == 0u
                 && !reset.ambientColorDwgMetadataPresent,
             "VIEWPORT DWG reset clears ambient CMC provenance");
}

bool makeLightFrame(DRW::Version version, LightCodecProbe& source,
                    LightFrame& frame) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);

    dwgBufferW common(&codec), commonStrings(&codec);
    if (!source.encodeCommonPrefix(version, &common, &commonStrings))
        return false;
    frame.commonPrefixBits = common.bitCount();

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, 0, &strings, &handles))
        return false;

    dwgHandle sentinel;
    sentinel.code = DRW::DwgHardPointer;
    sentinel.ref = 0xCAFEu;
    handles.putHandle(sentinel);
    handles.alignToByte();

    body.alignToByte();
    strings.alignToByte();
    frame.stringOffsetBytes = body.size();
    frame.stringByteCount = strings.size();
    if (!strings.data().empty())
        body.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        body.putBit(0u);
    const std::uint64_t encodedStringBits = strings.size() * 8u + 7u;
    if (encodedStringBits > std::numeric_limits<std::uint16_t>::max())
        return false;
    body.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    body.putBit(1u);

    if (!body.isGood() || !handles.isGood() || body.bitPos() != 0
        || handles.bitPos() != 0
        || handles.size() > std::numeric_limits<std::uint32_t>::max() / 8u)
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.size() * 8u);
    frame.bytes = body.data();
    frame.bytes.insert(frame.bytes.end(), handles.data().begin(),
                       handles.data().end());
    return true;
}

bool makeSectionObjectFrame(DRW::Version version,
                            SectionObjectCodecProbe& source,
                            SectionObjectFrame& frame) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);

    SectionObjectCodecProbe prefixSource(source);
    dwgBufferW common(&codec), commonStrings(&codec);
    if (!prefixSource.encodeCommonPrefix(version, &common, &commonStrings))
        return false;
    frame.commonPrefixBits = common.bitCount();

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, 0, &strings, &handles))
        return false;
    frame.stringBytes = strings.data();

    dwgHandle sentinel;
    sentinel.code = DRW::DwgHardPointer;
    sentinel.ref = 0xCAFEu;
    handles.putHandle(sentinel);
    handles.alignToByte();

    body.alignToByte();
    if (!strings.data().empty())
        body.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        body.putBit(0u);
    const std::uint64_t encodedStringBits = strings.size() * 8u + 7u;
    if (encodedStringBits > std::numeric_limits<std::uint16_t>::max())
        return false;
    body.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    body.putBit(1u);

    if (!body.isGood() || !strings.isGood() || !handles.isGood()
        || body.bitPos() != 0 || handles.bitPos() != 0
        || handles.size() > std::numeric_limits<std::uint32_t>::max() / 8u)
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.size() * 8u);
    frame.bytes = body.data();
    frame.bytes.insert(frame.bytes.end(), handles.data().begin(),
                       handles.data().end());
    return frame.commonPrefixBits < body.bitCount();
}

bool replaceSectionObjectCmcMethod(SectionObjectFrame& frame,
                                   DRW_TextCodec* codec,
                                   std::uint8_t method) {
    dwgBuffer wire(frame.bytes.data(), frame.bytes.size(), codec);
    if (!setBitPosition(wire, frame.commonPrefixBits))
        return false;
    (void)wire.getBitLong(); // state
    (void)wire.getBitLong(); // flags
    (void)wire.get3BitDouble(); // vertical direction
    (void)wire.getBitDouble(); // top height
    (void)wire.getBitDouble(); // bottom height
    (void)wire.getBitShort(); // indicator alpha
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
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(frame.bytes.size()) * 8u;
    if (methodBit > totalBits || 8u > totalBits - methodBit)
        return false;
    for (std::uint64_t index = 0; index < 8u; ++index) {
        const std::uint64_t bit = methodBit + index;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        const bool value =
            (method & (1u << (7u - static_cast<unsigned>(index)))) != 0u;
        std::uint8_t& byte = frame.bytes[static_cast<std::size_t>(bit >> 3u)];
        byte = value ? static_cast<std::uint8_t>(byte | mask)
                     : static_cast<std::uint8_t>(byte & ~mask);
    }
    return true;
}

void testSectionObjectCmcRgbRetention(TestContext& t) {
    struct ColorCase {
        std::uint32_t scalar;
        std::int32_t rgb;
        std::uint8_t method;
        std::uint32_t payload;
        std::uint8_t flags;
        const char* name;
        const char* bookName;
        const char* label;
    };
    const std::array<ColorCase, 6> cases{{
        {256u, -1, dwgColor::BYLAYER, 0u, 3u,
         "layer-name", "palette-book", "ByLayer"},
        {0u, -1, dwgColor::BYBLOCK, 0u, 1u,
         "block-name", "", "ByBlock"},
        {42u, -1, dwgColor::ACI, 42u, 1u,
         "aci-name", "", "ACI"},
        {256u, 0, dwgColor::RGB, 0u, 3u,
         "black-name", "black-book", "black RGB"},
        {256u, 0x123456, dwgColor::RGB, 0x123456u, 3u,
         "rgb-name", "rgb-book", "RGB"},
        {7u, -1, dwgColor::ACI, 7u, 1u,
         "", "", "flagged empty color name"}
    }};
    const std::array<DRW::Version, 2> versions{{
        DRW::AC1024, DRW::AC1032
    }};

    DRW_TextCodec codec;
    SectionObjectCodecProbe parsed;
    for (DRW::Version version : versions) {
        codec.setVersion(version, false);
        for (std::size_t i = 0; i < cases.size(); ++i) {
            const ColorCase& item = cases[i];
            SectionObjectCodecProbe source;
            source.handle = 0xB500u + static_cast<std::uint32_t>(i);
            source.m_state = 3u;
            source.m_flags = 5u;
            source.m_name = "LOCAL_SECTION_" + std::to_string(i);
            source.m_vertDir = DRW_Coord{0.0, 0.0, 1.0};
            source.m_topHeight = 12.5;
            source.m_bottomHeight = -4.25;
            source.m_indicatorAlpha = 7u;
            source.m_indicatorColor = item.scalar;
            source.m_indicatorColorDwgMethod = item.method;
            source.m_indicatorColorDwgFlags = item.flags;
            source.m_indicatorColorDwgIndex = 0u;
            source.m_indicatorColorDwgMetadataPresent = true;
            source.m_indicatorColorRgb = item.rgb;
            source.m_indicatorColorName = item.name;
            source.m_indicatorColorBookName = item.bookName;
            source.m_verts = {DRW_Coord{1.0, 2.0, 3.0},
                              DRW_Coord{4.0, 5.0, 6.0}};
            source.m_blVerts = {DRW_Coord{-1.0, -2.0, -3.0}};
            source.m_sectionSettingsHandle = 0xB5F0u;

            SectionObjectFrame frame;
            const std::string label = std::string(
                version == DRW::AC1024 ? "AC1024" : "AC1032")
                + " SECTIONOBJECT " + item.label;
            const bool encoded = makeSectionObjectFrame(version, source, frame);
            t.expect(encoded, label + " generated frame builds");
            if (!encoded)
                continue;

            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            const bool read = parsed.parseDwg(version, &input,
                                               frame.handleBits);
            t.expect(read && input.isGood() && parsed.handle == source.handle
                         && parsed.m_name == source.m_name
                         && parsed.m_indicatorColor == item.scalar
                         && parsed.m_indicatorColorDwgMethod == item.method
                         && parsed.m_indicatorColorDwgFlags == item.flags
                         && parsed.m_indicatorColorDwgIndex == 0u
                         && parsed.m_indicatorColorDwgMetadataPresent
                         && parsed.m_indicatorColorRgb == item.rgb
                         && parsed.m_indicatorColorName == item.name
                         && parsed.m_indicatorColorBookName == item.bookName
                         && parsed.m_verts.size() == source.m_verts.size()
                         && parsed.m_blVerts.size() == source.m_blVerts.size()
                         && parsed.m_sectionSettingsHandle
                             == source.m_sectionSettingsHandle,
                     label + " parser retains color and following fields");
            if (read) {
                const dwgHandle sentinel = input.getHandle();
                t.expect(input.isGood()
                             && sentinel.code == DRW::DwgHardPointer
                             && sentinel.ref == 0xCAFEu,
                         label + " parser leaves following handle aligned");
            }

            dwgBuffer wire(frame.bytes.data(), frame.bytes.size(), &codec);
            bool positioned = wire.setPosition(
                frame.commonPrefixBits >> 3u);
            wire.setBitPos(static_cast<std::uint8_t>(
                frame.commonPrefixBits & 7u));
            const std::int32_t state = wire.getBitLong();
            const std::int32_t flags = wire.getBitLong();
            const DRW_Coord vertDir = wire.get3BitDouble();
            const double topHeight = wire.getBitDouble();
            const double bottomHeight = wire.getBitDouble();
            const std::uint16_t alpha = wire.getBitShort();
            const std::uint16_t reservedIndex = wire.getBitShort();
            const std::uint32_t packed = static_cast<std::uint32_t>(
                wire.getBitLong());
            const std::uint8_t wireFlags = wire.getRawChar8();
            const std::uint8_t wireMethod = static_cast<std::uint8_t>(
                packed >> 24u);
            const std::uint32_t wirePayload = packed & 0x00FFFFFFu;
            const std::uint32_t scalar = wireMethod == dwgColor::BYLAYER
                ? 256u : wireMethod == dwgColor::BYBLOCK
                ? 0u : wireMethod == dwgColor::RGB ? 256u : wirePayload;
            const std::int32_t wireRgb = wireMethod == dwgColor::RGB
                ? static_cast<std::int32_t>(wirePayload) : -1;
            const std::int32_t vertexCount = wire.getBitLong();
            const DRW_Coord firstVertex = wire.get3BitDouble();
            const DRW_Coord secondVertex = wire.get3BitDouble();
            const std::int32_t backLineCount = wire.getBitLong();
            const DRW_Coord firstBackLineVertex = wire.get3BitDouble();
            t.expect(positioned && wire.isGood() && state == 3 && flags == 5
                         && vertDir.x == 0.0 && vertDir.y == 0.0
                         && vertDir.z == 1.0 && topHeight == 12.5
                         && bottomHeight == -4.25 && alpha == 7u
                         && scalar == item.scalar
                         && reservedIndex == 0u
                         && wireMethod == item.method
                         && wireFlags == item.flags
                         && wirePayload == item.payload
                         && wireRgb == item.rgb && vertexCount == 2
                         && firstVertex.x == 1.0 && firstVertex.y == 2.0
                         && firstVertex.z == 3.0 && backLineCount == 1
                         && secondVertex.x == 4.0 && secondVertex.y == 5.0
                         && secondVertex.z == 6.0
                         && firstBackLineVertex.x == -1.0
                         && firstBackLineVertex.y == -2.0
                         && firstBackLineVertex.z == -3.0,
                     label + " independent wire walk preserves CMC and alignment");

            SectionObjectCodecProbe copied(source);
            SectionObjectCodecProbe assigned;
            assigned = source;
            t.expect(copied.m_indicatorColorRgb == item.rgb
                         && assigned.m_indicatorColorRgb == item.rgb
                         && copied.m_indicatorColorDwgMethod == item.method
                         && assigned.m_indicatorColorDwgMethod == item.method
                         && copied.m_indicatorColorDwgFlags == item.flags
                         && assigned.m_indicatorColorDwgFlags == item.flags
                         && copied.m_indicatorColorDwgIndex == 0u
                         && assigned.m_indicatorColorDwgIndex == 0u
                         && copied.m_indicatorColorDwgMetadataPresent
                         && assigned.m_indicatorColorDwgMetadataPresent
                         && copied.m_indicatorColorName == item.name
                         && copied.m_indicatorColorBookName == item.bookName
                         && assigned.m_indicatorColorName == item.name
                         && assigned.m_indicatorColorBookName == item.bookName,
                     label + " copy and assignment preserve CMC RGB/name/book");
            copied.resetDwgState();
            t.expect(copied.m_indicatorColorRgb == -1
                         && copied.m_indicatorColorDwgMethod == 0
                         && copied.m_indicatorColorDwgFlags == 0u
                         && copied.m_indicatorColorDwgIndex == 0u
                         && !copied.m_indicatorColorDwgMetadataPresent
                         && copied.m_indicatorColorName.empty()
                         && copied.m_indicatorColorBookName.empty(),
                     label + " reset clears optional CMC state");
        }
    }

    struct InvalidColor {
        std::uint32_t scalar;
        std::int32_t rgb;
        const char* label;
    };
    const std::array<InvalidColor, 4> invalidCases{{
        {256u, -2, "invalid absent sentinel"},
        {256u, 0x01000000, "RGB above 24-bit range"},
        {42u, 0x123456, "RGB with non-normalized scalar"},
        {257u, -1, "scalar outside normalized CMC domain"}
    }};
    codec.setVersion(DRW::AC1024, false);
    for (std::size_t i = 0; i < invalidCases.size(); ++i) {
        SectionObjectCodecProbe invalid;
        invalid.handle = 0xB5F1u + static_cast<std::uint32_t>(i);
        invalid.m_indicatorColor = invalidCases[i].scalar;
        invalid.m_indicatorColorRgb = invalidCases[i].rgb;
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool encoded = invalid.encodeDwg(
            DRW::AC1024, &body, 0, &strings, &handles);
        t.expect(!encoded && body.bitCount() == 0u
                     && strings.bitCount() == 0u
                     && handles.bitCount() == 0u,
                 std::string("SECTIONOBJECT refuses ")
                     + invalidCases[i].label + " before output");
    }

    SectionObjectCodecProbe namedWithoutStrings;
    namedWithoutStrings.m_indicatorColorName = "missing-side-stream";
    dwgBufferW namedBody(&codec), namedHandles(&codec);
    const bool missingStringStream = namedWithoutStrings.encodeDwg(
        DRW::AC1024, &namedBody, 0, nullptr, &namedHandles);
    t.expect(!missingStringStream && namedBody.bitCount() == 0u
                 && namedHandles.bitCount() == 0u,
             "SECTIONOBJECT refuses CMC names without a detached stream before output");

    const auto invalidMetadataRefused = [&codec](
            std::uint8_t method, std::uint8_t flags, std::uint16_t index,
            const char* name) {
        SectionObjectCodecProbe invalid;
        invalid.m_indicatorColor = 42u;
        invalid.m_indicatorColorDwgMethod = method;
        invalid.m_indicatorColorDwgFlags = flags;
        invalid.m_indicatorColorDwgIndex = index;
        invalid.m_indicatorColorDwgMetadataPresent = true;
        if (name != nullptr)
            invalid.m_indicatorColorName = name;
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool encoded = invalid.encodeDwg(
            DRW::AC1024, &body, 0, &strings, &handles);
        return !encoded && body.bitCount() == 0u
            && strings.bitCount() == 0u && handles.bitCount() == 0u;
    };
    t.expect(invalidMetadataRefused(dwgColor::ACI, 0u, 1u, nullptr),
             "SECTIONOBJECT refuses nonzero reserved CMC index before output");
    t.expect(invalidMetadataRefused(dwgColor::ACI, 0x80u, 0u, nullptr),
             "SECTIONOBJECT refuses unknown CMC flags before output");
    t.expect(invalidMetadataRefused(dwgColor::ACI, 0u, 0u,
                                    "unflagged-name"),
             "SECTIONOBJECT refuses name inconsistent with CMC flags before output");

    SectionObjectCodecProbe foreground;
    foreground.handle = 0xB5F8u;
    foreground.m_name = "LOCAL_FOREGROUND_SECTION";
    foreground.m_indicatorColor = 7u;
    foreground.m_indicatorColorDwgMethod = dwgColor::ACIS;
    foreground.m_indicatorColorName = "foreground-name";
    foreground.m_indicatorColorBookName = "foreground-book";
    SectionObjectFrame foregroundFrame;
    bool foregroundBuilt = makeSectionObjectFrame(
        DRW::AC1024, foreground, foregroundFrame);
    foregroundBuilt = foregroundBuilt && replaceSectionObjectCmcMethod(
        foregroundFrame, &codec, dwgColor::FOREGROUND);
    t.expect(foregroundBuilt,
             "generated SECTIONOBJECT C5 foreground method control builds");
    if (foregroundBuilt) {
        dwgBuffer input(foregroundFrame.bytes.data(),
                        foregroundFrame.bytes.size(), &codec);
        SectionObjectCodecProbe parsedForeground;
        const bool foregroundRead = parsedForeground.parseDwg(
            DRW::AC1024, &input, foregroundFrame.handleBits);
        t.expect(foregroundRead && input.isGood()
                     && parsedForeground.m_indicatorColor == 7u
                     && parsedForeground.m_indicatorColorRgb == -1
                     && parsedForeground.m_indicatorColorDwgMethod
                         == dwgColor::FOREGROUND
                     && parsedForeground.m_indicatorColorDwgFlags == 3u
                     && parsedForeground.m_indicatorColorDwgIndex == 0u
                     && parsedForeground.m_indicatorColorDwgMetadataPresent
                     && parsedForeground.m_indicatorColorName
                         == foreground.m_indicatorColorName
                     && parsedForeground.m_indicatorColorBookName
                         == foreground.m_indicatorColorBookName
                     && parsedForeground.m_verts.size()
                         == foreground.m_verts.size()
                     && parsedForeground.m_sectionSettingsHandle
                         == foreground.m_sectionSettingsHandle,
                 "SECTIONOBJECT retains C5 method and following geometry/handle data");
        if (foregroundRead) {
            const dwgHandle sentinel = input.getHandle();
            t.expect(input.isGood() && sentinel.code == DRW::DwgHardPointer
                         && sentinel.ref == 0xCAFEu,
                     "SECTIONOBJECT C5 color leaves following handle aligned");
            SectionObjectCodecProbe copied(parsedForeground);
            SectionObjectCodecProbe assigned;
            assigned = parsedForeground;
            t.expect(copied.m_indicatorColorDwgMethod
                         == dwgColor::FOREGROUND
                         && assigned.m_indicatorColorDwgMethod
                             == dwgColor::FOREGROUND,
                     "SECTIONOBJECT copy and assignment preserve C5 method");
            dwgBufferW rejectedBody(&codec), rejectedStrings(&codec),
                rejectedHandles(&codec);
            const bool replayed = assigned.encodeDwg(
                DRW::AC1024, &rejectedBody, 0, &rejectedStrings,
                &rejectedHandles);
            t.expect(!replayed && rejectedBody.bitCount() == 0u
                         && rejectedStrings.bitCount() == 0u
                         && rejectedHandles.bitCount() == 0u,
                     "SECTIONOBJECT refuses unqualified C5 rewrite before output");
            assigned.resetDwgState();
            t.expect(assigned.m_indicatorColorDwgMethod == 0,
                     "SECTIONOBJECT reset clears retained CMC method");
        }
    }
}

struct ModelDocViewStyleCmcFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
};

struct ModelDocViewStyleCmcCase {
    int scalar {256};
    std::uint8_t method {dwgColor::BYLAYER};
    std::uint8_t flags {0};
    std::int32_t rgb24 {-1};
    UTF8STRING colorName;
    UTF8STRING bookName;
};

bool makeModelDocViewStyleCmcFrame(
        DRW::Version version, bool sectionStyle,
        const std::vector<ModelDocViewStyleCmcCase>& colors,
        ModelDocViewStyleCmcFrame& frame) {
    const std::size_t expectedColorCount = sectionStyle ? 7u : 6u;
    const std::size_t classHandleCount = sectionStyle ? 6u : 6u;
    if (colors.size() != expectedColorCount || version < DRW::AC1024)
        return false;

    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    const auto putText = [&strings, version](const UTF8STRING& value) {
        strings.putVariableText(version, value);
    };
    const auto putColor = [&body, &strings, version](
            const ModelDocViewStyleCmcCase& color) {
        const std::uint16_t index = color.scalar >= 0 && color.scalar <= 256
            ? static_cast<std::uint16_t>(color.scalar) : 256u;
        body.putCmColorWithFlags(version, color.method, index, color.rgb24,
                                 color.colorName, color.bookName,
                                 color.flags, &strings);
    };
    const auto putHandle = [&handles](std::uint32_t reference,
                                      std::uint8_t code = DRW::DwgNullReference) {
        dwgHandle value;
        value.code = code;
        value.ref = reference;
        handles.putHandle(value);
    };

    body.putBitShort(0); // AcDbModelDocViewStyle version
    putText(UTF8STRING()); // description
    body.putBit(0); // modified for recompute
    if (version >= DRW::AC1032) {
        putText(UTF8STRING()); // display name
        body.putBitLong(0); // R2018+ view-style flags
    }

    if (!sectionStyle) {
        body.putBitShort(0); // class version
        body.putBitLong(0); // flags
        putColor(colors[0]);
        body.putBitDouble(0.0);
        putText(UTF8STRING());
        body.putBitDouble(0.0);
        body.putRawChar8(0);
        putColor(colors[1]);
        body.putBitDouble(0.0);
        body.putBitLong(0); // boundary line weight
        putColor(colors[2]);
        putColor(colors[3]);
        body.putBitDouble(0.0);
        body.putBitLong(0); // label attachment
        body.putBitDouble(0.0);
        body.putBitLong(0); // label alignment
        putText(UTF8STRING());
        body.putBitLong(0); // connection line weight
        putColor(colors[4]);
        body.putBitLong(0); // border line weight
        putColor(colors[5]);
        body.putRawChar8(0); // model edge
    } else {
        body.putBitShort(0); // class version
        body.putBitLong(0); // flags
        putColor(colors[0]);
        body.putBitDouble(0.0);
        putColor(colors[1]);
        body.putBitDouble(0.0);
        putText(UTF8STRING());
        body.putBitDouble(0.0); // arrow extension
        body.putBitLong(0); // plane line weight
        putColor(colors[2]);
        body.putBitLong(0); // bend line weight
        putColor(colors[3]);
        body.putBitDouble(0.0);
        body.putBitDouble(0.0);
        putColor(colors[4]);
        body.putBitDouble(0.0);
        body.putBitLong(0); // label attachment
        body.putBitDouble(0.0);
        body.putBitLong(0); // label alignment
        putText(UTF8STRING());
        putColor(colors[5]);
        putColor(colors[6]);
        putText(UTF8STRING());
        body.putBitDouble(1.0);
        body.putBitLong(0); // hatch transparency
        body.putBit(0);
        body.putBit(0);
        body.putBitLong(0); // identifier position
        body.putBitDouble(0.0);
        body.putBitLong(0); // arrow position
        body.putBitDouble(0.0); // end-line overshoot
        body.putBitLong(0); // hatch angle count
    }

    // A null soft pointer is the canonical ownerless spelling; a relative
    // handle with a nonempty payload that resolves to zero is invalid.
    putHandle(0u, DRW::DwgSoftPointer);
    for (std::size_t index = 0; index < classHandleCount; ++index)
        putHandle(0u);
    dwgHandle sentinel;
    sentinel.code = DRW::DwgHardPointer;
    sentinel.ref = 0xCAFEu;
    handles.putHandle(sentinel);
    handles.alignToByte();

    dwgBufferW object(&codec);
    object.putObjType(version, DRW::DwgBlockRecordObjectType);
    dwgHandle ownHandle;
    ownHandle.ref = 0xA000u;
    object.putHandle(ownHandle);
    object.putBitShort(0); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1); // no extension dictionary handle
    if (version > DRW::AC1024)
        object.putBit(0); // no R2013+ AcDs data
    appendBits(object, body);
    object.alignToByte();

    strings.alignToByte();
    if (!strings.data().empty())
        object.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0);
    const std::uint64_t stringBits = strings.size() * 8u + 7u;
    if (stringBits > std::numeric_limits<std::uint16_t>::max())
        return false;
    object.putRawShort16(static_cast<std::uint16_t>(stringBits));
    object.putBit(1); // bounded R2007+ string stream
    object.alignToByte();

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

void testModelDocViewStyleCmcRetention(TestContext& t) {
    const auto metadataEqual = [](
            const auto& left, const auto& right) {
        if (left.size() != right.size())
            return false;
        for (std::size_t index = 0; index < left.size(); ++index) {
            const auto& a = left[index];
            const auto& b = right[index];
            if (a.present != b.present || a.method != b.method
                || a.flags != b.flags || a.rawIndex != b.rawIndex
                || a.rgb24 != b.rgb24 || a.hasRgb != b.hasRgb
                || a.colorName != b.colorName || a.bookName != b.bookName)
                return false;
        }
        return true;
    };
    const std::array<ModelDocViewStyleCmcCase, 6> detailCases{{
        {256, dwgColor::BYLAYER, 0u, -1, {}, {}},
        {0, dwgColor::BYBLOCK, 1u, -1, "", {}},
        {256, dwgColor::RGB, 3u, 0x123456, "rgb-name", "rgb-book"},
        {42, dwgColor::ACI, 2u, -1, {}, "aci-book"},
        {7, dwgColor::ACI, 0u, -1, {}, {}},
        {256, dwgColor::BYLAYER, 3u, -1, "layer-name", "layer-book"}
    }};
    const std::array<ModelDocViewStyleCmcCase, 7> sectionCases{{
        detailCases[0], detailCases[1], detailCases[2], detailCases[3],
        detailCases[4], detailCases[5],
        {0, dwgColor::BYBLOCK, 2u, -1, {}, "background-book"}
    }};

    for (DRW::Version version : {DRW::AC1024, DRW::AC1032}) {
        for (const bool sectionStyle : {false, true}) {
            std::vector<ModelDocViewStyleCmcCase> cases;
            if (sectionStyle)
                cases.assign(sectionCases.begin(), sectionCases.end());
            else
                cases.assign(detailCases.begin(), detailCases.end());
            ModelDocViewStyleCmcFrame frame;
            const bool built = makeModelDocViewStyleCmcFrame(
                version, sectionStyle, cases, frame);
            const std::string label = std::string(sectionStyle
                ? "SECTIONVIEWSTYLE" : "DETAILVIEWSTYLE")
                + " " + (version == DRW::AC1024 ? "AC1024" : "AC1032");
            t.expect(built, label + " generated CMC object frame builds");
            if (!built)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            bool parsed = false;
            std::vector<DRW_DwgCmcColorMetadata> metadata;
            std::vector<int> scalarColors;
            if (sectionStyle) {
                SectionViewStyleCodecProbe value;
                parsed = value.parseDwg(version, &input, frame.handleBits)
                    && input.isGood() && value.handle == 0xA000u
                    && value.parentHandle == 0u;
                metadata.assign(value.m_colorCmc.begin(), value.m_colorCmc.end());
                scalarColors = {value.m_identifierColor,
                    value.m_arrowSymbolColor, value.m_planeLineColor,
                    value.m_bendLineColor, value.m_viewLabelTextColor,
                    value.m_hatchColor, value.m_hatchBackgroundColor};
                if (parsed) {
                    SectionViewStyleCodecProbe copied(value);
                    SectionViewStyleCodecProbe assigned;
                    assigned = value;
                    parsed = metadataEqual(copied.m_colorCmc,
                                           value.m_colorCmc)
                        && metadataEqual(assigned.m_colorCmc,
                                         value.m_colorCmc);
                    assigned.reset();
                    parsed = parsed && std::all_of(
                        assigned.m_colorCmc.begin(), assigned.m_colorCmc.end(),
                        [](const DRW_DwgCmcColorMetadata& item) {
                            return !item.present && item.rgb24 == -1;
                        });
                }
            } else {
                DetailViewStyleCodecProbe value;
                parsed = value.parseDwg(version, &input, frame.handleBits)
                    && input.isGood() && value.handle == 0xA000u
                    && value.parentHandle == 0u;
                metadata.assign(value.m_colorCmc.begin(), value.m_colorCmc.end());
                scalarColors = {value.m_identifierColor,
                    value.m_arrowSymbolColor, value.m_boundaryLineColor,
                    value.m_viewLabelTextColor, value.m_connectionLineColor,
                    value.m_borderLineColor};
                if (parsed) {
                    DetailViewStyleCodecProbe copied(value);
                    DetailViewStyleCodecProbe assigned;
                    assigned = value;
                    parsed = metadataEqual(copied.m_colorCmc,
                                           value.m_colorCmc)
                        && metadataEqual(assigned.m_colorCmc,
                                         value.m_colorCmc);
                    assigned.reset();
                    parsed = parsed && std::all_of(
                        assigned.m_colorCmc.begin(), assigned.m_colorCmc.end(),
                        [](const DRW_DwgCmcColorMetadata& item) {
                            return !item.present && item.rgb24 == -1;
                        });
                }
            }
            if (!parsed)
                std::cerr << label << " parse stopped at bit "
                          << input.getPosition() * 8u + input.getBitPos()
                          << " of " << frame.bytes.size() * 8u
                          << " handle bits=" << frame.handleBits
                          << " good=" << input.isGood() << '\n';
            bool colorsMatch = metadata.size() == cases.size()
                && scalarColors.size() == cases.size();
            for (std::size_t index = 0;
                 colorsMatch && index < cases.size(); ++index) {
                const auto& expected = cases[index];
                const auto& actual = metadata[index];
                colorsMatch = actual.present
                    && actual.method == expected.method
                    && actual.flags == expected.flags
                    && actual.rawIndex == 0u
                    && actual.rgb24 == expected.rgb24
                    && actual.hasRgb == (expected.rgb24 >= 0)
                    && actual.colorName == expected.colorName
                    && actual.bookName == expected.bookName
                    && scalarColors[index] == expected.scalar;
            }
            t.expect(parsed && colorsMatch,
                     label + " parser/copy/reset preserve all CMC fields (parsed="
                         + std::to_string(parsed) + ", colors="
                         + std::to_string(colorsMatch) + ", metadata="
                         + std::to_string(metadata.size()) + ", scalars="
                         + std::to_string(scalarColors.size()) + ")");
        }
    }
}

void testSunCmcRetention(TestContext& t) {
    struct ColorCase {
        std::uint32_t scalar;
        std::int32_t rgb;
        std::uint8_t method;
        std::uint8_t flags;
        const char* colorName;
        const char* bookName;
    };
    const std::array<ColorCase, 5> cases{{
        {256u, -1, dwgColor::BYLAYER, 3u, "layer-name", "palette"},
        {0u, -1, dwgColor::BYBLOCK, 1u, "block-name", ""},
        {256u, 0x123456, dwgColor::RGB, 3u, "rgb-name", "rgb-palette"},
        {42u, -1, dwgColor::ACI, 2u, "", "aci-palette"},
        {7u, -1, dwgColor::ACI, 1u, "", ""}
    }};

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    for (std::size_t i = 0; i < cases.size(); ++i) {
        const ColorCase& item = cases[i];
        SunCodecProbe source;
        source.handle = 0xB300u + static_cast<std::uint32_t>(i);
        source.parentHandle = 0xB400u;
        source.m_classVersion = 2u;
        source.m_isOn = true;
        source.m_color = item.scalar;
        source.m_color24 = item.rgb;
        source.m_colorCmc.present = true;
        source.m_colorCmc.method = item.method;
        source.m_colorCmc.flags = item.flags;
        source.m_colorCmc.colorName = item.colorName;
        source.m_colorCmc.bookName = item.bookName;
        source.m_colorName = item.bookName[0] == '\0'
            ? item.colorName
            : std::string(item.bookName) + "$" + item.colorName;
        source.m_intensity = 1.25;
        source.m_hasShadow = true;
        source.m_julianDay = 2459999;
        source.m_milliseconds = 43210000;
        source.m_isDaylightSavings = true;
        source.m_shadowType = 1u;
        source.m_shadowMapSize = 2048u;
        source.m_shadowSoftness = 12u;

        SunFrame frame;
        const bool framed = makeSunFrame(DRW::AC1024, source, frame);
        const std::string label = std::string("AC1024 SUN CMC case ")
            + std::to_string(i);
        t.expect(framed, label + " generated frame builds");
        if (!framed)
            continue;

        dwgBuffer wire(frame.bodyBytes.data(), frame.bodyBytes.size(), &codec);
        dwgBuffer stringWire(frame.stringBytes.data(),
                             frame.stringBytes.size(), &codec);
        const std::int32_t wireClassVersion = wire.getBitLong();
        const bool wireOn = wire.getBit() != 0u;
        std::int32_t wireRgb = -1;
        bool wireHasRgb = false;
        std::uint8_t wireMethod = 0u;
        std::uint8_t wireFlags = 0u;
        std::uint16_t wireIndex = 0u;
        UTF8STRING wireName, wireBookName;
        const std::uint32_t wireColor = wire.getCmColor(
            DRW::AC1024, &wireRgb, &stringWire, &wireName, &wireBookName,
            &wireHasRgb, &wireMethod, &wireFlags, &wireIndex);
        t.expect(wire.isGood() && stringWire.isGood()
                     && wireClassVersion == 2 && wireOn
                     && wireColor == item.scalar && wireRgb == item.rgb
                     && wireHasRgb == (item.rgb >= 0)
                     && wireMethod == item.method && wireFlags == item.flags
                     && wireIndex == 0u && wireName == item.colorName
                     && wireBookName == item.bookName
                     && wire.getBitDouble() == source.m_intensity
                     && wire.getBit() == 1u
                     && wire.getBitLong() == source.m_julianDay,
                 label + " independent wire walk retains CMC and following fields");

        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        SunCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, frame.handleBits);
        t.expect(read && input.isGood() && parsed.handle == source.handle
                     && parsed.parentHandle == source.parentHandle
                     && parsed.m_color == item.scalar
                     && parsed.m_color24 == item.rgb
                     && parsed.m_colorCmc.present
                     && parsed.m_colorCmc.method == item.method
                     && parsed.m_colorCmc.flags == item.flags
                     && parsed.m_colorCmc.rawIndex == 0u
                     && parsed.m_colorCmc.colorName == item.colorName
                     && parsed.m_colorCmc.bookName == item.bookName
                     && parsed.m_colorName == source.m_colorName
                     && parsed.m_intensity == source.m_intensity
                     && parsed.m_shadowSoftness == source.m_shadowSoftness,
                 label + " parser retains full CMC metadata");
        if (read) {
            SunCodecProbe copied(parsed);
            SunCodecProbe assigned;
            assigned = parsed;
            t.expect(copied.m_colorCmc.method == item.method
                         && copied.m_colorCmc.flags == item.flags
                         && copied.m_colorCmc.colorName == item.colorName
                         && copied.m_colorCmc.bookName == item.bookName
                         && assigned.m_colorName == source.m_colorName,
                     label + " copy/assignment preserve source metadata");
            copied.reset();
            t.expect(!copied.m_colorCmc.present
                         && copied.m_colorCmc.colorName.empty()
                         && copied.m_colorCmc.bookName.empty()
                         && copied.m_colorName.empty(),
                     label + " reset clears source metadata");
        }
    }

    SunCodecProbe source;
    source.handle = 0xB3F0u;
    source.m_classVersion = 2u;
    source.m_color = 7u;
    source.m_colorCmc.present = true;
    source.m_colorCmc.method = dwgColor::ACI;
    SunFrame foregroundFrame;
    const bool foregroundBuilt = makeSunFrame(
        DRW::AC1024, source, foregroundFrame, true);
    t.expect(foregroundBuilt, "generated SUN C5 mutation frame builds");
    if (foregroundBuilt) {
        dwgBuffer input(foregroundFrame.bytes.data(),
                        foregroundFrame.bytes.size(), &codec);
        SunCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, foregroundFrame.handleBits);
        t.expect(read && input.isGood() && parsed.m_color == 7u
                     && parsed.parentHandle == source.parentHandle
                     && parsed.m_colorCmc.method == dwgColor::FOREGROUND
                     && parsed.m_colorCmc.rawIndex == 0u,
                 "SUN retains unqualified C5 source method and handles");
        dwgBufferW rejectedBody(&codec), rejectedStrings(&codec),
            rejectedHandles(&codec);
        t.expect(!parsed.encodeDwg(DRW::AC1024, &rejectedBody,
                                   &rejectedHandles, &rejectedStrings)
                     && rejectedBody.bitCount() == 0u
                     && rejectedStrings.bitCount() == 0u
                     && rejectedHandles.bitCount() == 0u,
                 "SUN refuses unsupported C5 rewrite before output");
    }

    const auto rejectedBeforeOutput = [&codec](std::uint8_t method,
            std::uint8_t flags, std::uint16_t rawIndex,
            bool detachedStrings) {
        SunCodecProbe invalid;
        invalid.m_color = method == dwgColor::BYLAYER ? 256u
            : method == dwgColor::BYBLOCK ? 0u : 7u;
        invalid.m_colorCmc.present = true;
        invalid.m_colorCmc.method = method;
        invalid.m_colorCmc.flags = flags;
        invalid.m_colorCmc.rawIndex = rawIndex;
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool encoded = invalid.encodeDwg(
            DRW::AC1024, &body, &handles,
            detachedStrings ? &strings : nullptr);
        return !encoded && body.bitCount() == 0u
            && strings.bitCount() == 0u && handles.bitCount() == 0u;
    };
    t.expect(rejectedBeforeOutput(dwgColor::ACI, 0u, 1u, true),
             "SUN refuses nonzero reserved CMC index before output");
    t.expect(rejectedBeforeOutput(dwgColor::ACI, 0x80u, 0u, true),
             "SUN refuses unknown CMC flags before output");
    t.expect(rejectedBeforeOutput(0xC4u, 0u, 0u, true),
             "SUN refuses unsupported CMC methods before output");
    t.expect(rejectedBeforeOutput(dwgColor::ACI, 1u, 0u, false),
             "SUN requires detached stream for flagged-empty CMC name");
}

void testLightCmcRgbRetention(TestContext& t) {
    struct ColorCase {
        std::uint32_t index;
        std::int32_t rgb;
        std::uint8_t method;
        std::uint8_t flags;
        const char* label;
        const char* colorName;
        const char* bookName;
    };
    const std::array<ColorCase, 5> cases{{
        {256u, -1, dwgColor::BYLAYER, 3u, "ByLayer", "Layer color", "Palette"},
        {0u, -1, dwgColor::BYBLOCK, 3u, "ByBlock", "Block color", "Palette"},
        {42u, -1, dwgColor::ACI, 3u, "ACI", "ACI color", "Palette"},
        {256u, 0x000000, dwgColor::RGB, 3u, "RGB", "Black color", "Palette"},
        {7u, -1, dwgColor::ACI, 1u, "flagged empty color name", "", ""}
    }};
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    LightCodecProbe parsed;

    for (std::size_t i = 0; i < cases.size(); ++i) {
        const ColorCase& item = cases[i];
        LightCodecProbe source;
        source.handle = 0xB200u + static_cast<std::uint32_t>(i);
        source.m_classVersion = 2u;
        source.m_name = "LOCAL_LIGHT_" + std::to_string(i);
        source.m_type = 1u;
        source.m_status = true;
        source.m_color = item.index;
        source.m_colorRgb = item.rgb;
        source.m_colorMethod = item.method;
        source.m_colorDwgFlags = item.flags;
        source.m_colorDwgIndex = 0u;
        source.m_colorDwgMetadataPresent = true;
        source.m_colorName = item.colorName;
        source.m_colorBookName = item.bookName;
        source.m_plotGlyph = (i & 1u) != 0u;

        LightCodecProbe copied(source);
        LightCodecProbe assigned;
        assigned = source;
        t.expect(copied.m_colorMethod == item.method
                     && copied.m_colorDwgFlags == item.flags
                     && copied.m_colorDwgIndex == 0u
                     && copied.m_colorDwgMetadataPresent
                     && copied.m_colorName == item.colorName
                     && copied.m_colorBookName == item.bookName
                     && assigned.m_colorMethod == item.method
                     && assigned.m_colorDwgFlags == item.flags
                     && assigned.m_colorDwgIndex == 0u
                     && assigned.m_colorDwgMetadataPresent
                     && assigned.m_colorName == item.colorName
                     && assigned.m_colorBookName == item.bookName,
                 std::string("LIGHT ") + item.label
                     + " copy/assignment preserve CMC metadata");

        LightFrame frame;
        const std::string label = std::string("AC1024 LIGHT ") + item.label;
        const bool encoded = makeLightFrame(DRW::AC1024, source, frame);
        t.expect(encoded, label + " generated frame builds");
        if (!encoded)
            continue;

        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, frame.handleBits);
        t.expect(read && input.isGood() && parsed.handle == source.handle
                     && parsed.m_name == source.m_name
                     && parsed.m_color == item.index
                     && parsed.m_colorRgb == item.rgb
                     && parsed.m_colorMethod == item.method
                     && parsed.m_colorDwgFlags == item.flags
                     && parsed.m_colorDwgIndex == 0u
                     && parsed.m_colorDwgMetadataPresent
                     && parsed.m_colorName == item.colorName
                     && parsed.m_colorBookName == item.bookName
                     && parsed.m_plotGlyph == source.m_plotGlyph,
                 label + " parser retains CMC metadata and following LIGHT fields");
        if (read) {
            const dwgHandle sentinel = input.getHandle();
            t.expect(input.isGood()
                         && sentinel.code == DRW::DwgHardPointer
                         && sentinel.ref == 0xCAFEu,
                     label + " parser leaves the following handle aligned");
        }

        dwgBuffer wire(frame.bytes.data(), frame.bytes.size(), &codec);
        const bool positioned = wire.setPosition(
            frame.commonPrefixBits >> 3u);
        wire.setBitPos(static_cast<std::uint8_t>(
            frame.commonPrefixBits & 7u));
        const std::int32_t wireClassVersion = wire.getBitLong();
        const std::int32_t wireType = wire.getBitLong();
        const bool wireStatus = wire.getBit() != 0u;
        const std::uint64_t cmcStartBit = cursorBit(wire);
        std::int32_t wireRgb = -1;
        bool wireHasRgb = false;
        std::uint8_t wireMethod = 0;
        std::uint8_t wireFlags = 0;
        std::uint16_t wireIndex = 0;
        UTF8STRING wireColorName;
        UTF8STRING wireBookName;
        dwgBuffer detachedStrings(
            frame.bytes.data() + frame.stringOffsetBytes,
            frame.stringByteCount, &codec);
        const UTF8STRING wireLightName = detachedStrings.getVariableText(
            DRW::AC1024, false);
        const std::uint32_t wireColor = wire.getCmColor(
            DRW::AC1024, &wireRgb, &detachedStrings,
            &wireColorName, &wireBookName,
            &wireHasRgb, &wireMethod, &wireFlags, &wireIndex);
        const bool wirePlotGlyph = wire.getBit() != 0u;
        const bool wireMatches = positioned && wire.isGood()
                     && wireClassVersion == 2
                     && wireType == 1 && wireStatus
                     && wireColor == item.index && wireMethod == item.method
                     && wireFlags == item.flags && wireIndex == 0u
                     && wireHasRgb == (item.rgb >= 0)
                     && wireRgb == item.rgb
                     && wireLightName == source.m_name
                     && wireColorName == item.colorName
                     && wireBookName == item.bookName
                     && detachedStrings.isGood()
                     && wirePlotGlyph == source.m_plotGlyph;
        t.expect(wireMatches,
                 label + " wire carries CMC method/RGB/names and alignment");
        if (!wireMatches)
            std::cerr << "LIGHT CMC wire mismatch: positioned=" << positioned
                      << " good=" << wire.isGood() << " class="
                      << wireClassVersion << " type=" << wireType
                      << " status=" << wireStatus << " color=" << wireColor
                      << " method=" << static_cast<unsigned>(wireMethod)
                      << " rgb=" << wireRgb << " hasRgb=" << wireHasRgb
                      << " name=" << wireColorName << " book=" << wireBookName
                      << " stringsGood=" << detachedStrings.isGood()
                      << " stringOffset=" << frame.stringOffsetBytes
                      << " stringBytes=" << frame.stringByteCount
                      << " lightName=" << wireLightName
                      << " plot=" << wirePlotGlyph << '\n';

        if (item.method == dwgColor::ACI) {
            std::vector<std::uint8_t> foregroundBytes = frame.bytes;
            const std::uint64_t methodByteBit = cmcStartBit + 4u + 24u;
            for (unsigned bit = 0; bit < 8u; ++bit) {
                const std::uint64_t at = methodByteBit + bit;
                const std::uint8_t mask = static_cast<std::uint8_t>(
                    1u << (7u - static_cast<unsigned>(at & 7u)));
                const std::uint8_t value = static_cast<std::uint8_t>(
                    (0xC5u >> (7u - bit)) & 1u);
                if (value != 0u)
                    foregroundBytes[static_cast<std::size_t>(at >> 3u)]
                        = static_cast<std::uint8_t>(
                            foregroundBytes[static_cast<std::size_t>(at >> 3u)]
                            | mask);
                else
                    foregroundBytes[static_cast<std::size_t>(at >> 3u)]
                        = static_cast<std::uint8_t>(
                            foregroundBytes[static_cast<std::size_t>(at >> 3u)]
                            & static_cast<std::uint8_t>(~mask));
            }
            LightCodecProbe foreground;
            dwgBuffer foregroundInput(foregroundBytes.data(),
                                      foregroundBytes.size(), &codec);
            const bool foregroundRead = foreground.parseDwg(
                DRW::AC1024, &foregroundInput, frame.handleBits);
            const dwgHandle foregroundSentinel = foregroundInput.getHandle();
            t.expect(foregroundRead && foregroundInput.isGood()
                         && foreground.m_colorMethod == 0xC5u
                         && foreground.m_colorDwgFlags == item.flags
                         && foreground.m_colorDwgIndex == 0u
                         && foreground.m_colorDwgMetadataPresent
                         && foreground.m_color == 7u
                         && foreground.m_colorName == item.colorName
                         && foreground.m_colorBookName == item.bookName
                         && foregroundSentinel.code == DRW::DwgHardPointer
                         && foregroundSentinel.ref == 0xCAFEu,
                     "LIGHT retains generated C5 foreground identity without cursor drift");
        }
    }

    LightCodecProbe invalid;
    invalid.handle = 0xB2FFu;
    invalid.m_color = 256u;
    invalid.m_colorRgb = 0x01000000;
    dwgBufferW invalidBody(&codec), invalidStrings(&codec), invalidHandles(&codec);
    const bool invalidEncoded = invalid.encodeDwg(
        DRW::AC1024, &invalidBody, 0, &invalidStrings, &invalidHandles);
    t.expect(!invalidEncoded && invalidBody.bitCount() == 0u,
             "LIGHT refuses out-of-range CMC RGB before emitting body bytes");

    LightCodecProbe unsupported;
    unsupported.handle = 0xB2FEu;
    unsupported.m_color = 7u;
    unsupported.m_colorMethod = 0xC5u;
    unsupported.m_colorName = "Foreground";
    dwgBufferW unsupportedBody(&codec), unsupportedStrings(&codec),
        unsupportedHandles(&codec);
    t.expect(!unsupported.encodeDwg(DRW::AC1024, &unsupportedBody, 0,
                                    &unsupportedStrings, &unsupportedHandles)
                 && unsupportedBody.bitCount() == 0u
                 && unsupportedStrings.bitCount() == 0u
                 && unsupportedHandles.bitCount() == 0u,
             "LIGHT refuses retained unsupported CMC methods before output");

    LightCodecProbe missingDetachedStrings;
    missingDetachedStrings.handle = 0xB2FDu;
    missingDetachedStrings.m_color = 256u;
    missingDetachedStrings.m_colorMethod = dwgColor::BYLAYER;
    missingDetachedStrings.m_colorName = "Layer color";
    missingDetachedStrings.m_colorBookName = "Palette";
    dwgBufferW missingStringBody(&codec), missingStringHandles(&codec);
    t.expect(!missingDetachedStrings.encodeDwg(
                     DRW::AC1024, &missingStringBody, 0, nullptr,
                     &missingStringHandles)
                 && missingStringBody.bitCount() == 0u
                 && missingStringHandles.bitCount() == 0u,
             "LIGHT refuses named CMC without detached strings before output");

    LightCodecProbe flaggedEmptyWithoutStrings;
    flaggedEmptyWithoutStrings.handle = 0xB2FCu;
    flaggedEmptyWithoutStrings.m_color = 7u;
    flaggedEmptyWithoutStrings.m_colorMethod = dwgColor::ACI;
    flaggedEmptyWithoutStrings.m_colorDwgFlags = 1u;
    flaggedEmptyWithoutStrings.m_colorDwgMetadataPresent = true;
    dwgBufferW flaggedEmptyBody(&codec), flaggedEmptyHandles(&codec);
    t.expect(!flaggedEmptyWithoutStrings.encodeDwg(
                     DRW::AC1024, &flaggedEmptyBody, 0, nullptr,
                     &flaggedEmptyHandles)
                 && flaggedEmptyBody.bitCount() == 0u
                 && flaggedEmptyHandles.bitCount() == 0u,
             "LIGHT refuses flagged-empty CMC string without detached stream before output");

    const auto invalidCmcMetadataRefused = [&codec](
            std::uint8_t flags, std::uint16_t index, const char* name) {
        LightCodecProbe invalidMetadata;
        invalidMetadata.m_color = 42u;
        invalidMetadata.m_colorMethod = dwgColor::ACI;
        invalidMetadata.m_colorDwgFlags = flags;
        invalidMetadata.m_colorDwgIndex = index;
        invalidMetadata.m_colorDwgMetadataPresent = true;
        if (name != nullptr)
            invalidMetadata.m_colorName = name;
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool encoded = invalidMetadata.encodeDwg(
            DRW::AC1024, &body, 0, &strings, &handles);
        return !encoded && body.bitCount() == 0u
            && strings.bitCount() == 0u && handles.bitCount() == 0u;
    };
    t.expect(invalidCmcMetadataRefused(0u, 1u, nullptr),
             "LIGHT refuses nonzero reserved CMC index before output");
    t.expect(invalidCmcMetadataRefused(0x80u, 0u, nullptr),
             "LIGHT refuses unknown CMC flags before output");
    t.expect(invalidCmcMetadataRefused(0u, 0u, "unflagged name"),
             "LIGHT refuses CMC name inconsistent with flags before output");

    parsed.m_colorMethod = 0xC5u;
    parsed.m_colorDwgFlags = 3u;
    parsed.m_colorDwgIndex = 0u;
    parsed.m_colorDwgMetadataPresent = true;
    parsed.m_colorName = "stale";
    parsed.m_colorBookName = "stale book";
    parsed.resetDwgState();
    t.expect(parsed.m_colorMethod == 0u && parsed.m_colorDwgFlags == 0u
                 && parsed.m_colorDwgIndex == 0u
                 && !parsed.m_colorDwgMetadataPresent
                 && parsed.m_colorName.empty()
                 && parsed.m_colorBookName.empty() && parsed.m_colorRgb == -1,
             "LIGHT DWG reset clears CMC method/flags/index and optional names");
}

void testAcShHistoryCmcMetadata(TestContext& t) {
    struct ColorCase {
        std::uint8_t method;
        std::uint16_t index;
        std::int32_t rgb;
        std::uint32_t scalar;
        std::int32_t parsedRgb;
        bool hasRgb;
        std::uint8_t flags;
        const char* name;
        const char* book;
        const char* label;
    };
    const std::array<ColorCase, 5> cases{{
        {dwgColor::BYLAYER, 256u, -1, 256u, -1, false, 0u,
         "", "", "ByLayer"},
        {dwgColor::BYBLOCK, 0u, -1, 0u, -1, false, 0u,
         "", "", "ByBlock"},
        {dwgColor::ACI, 42u, -1, 42u, -1, false, 0u,
         "", "", "ACI"},
        {dwgColor::RGB, 256u, 0, 256u, 0, true, 3u,
         "black swatch", "local palette", "RGB with name/book"},
        {dwgColor::FOREGROUND, 7u, -1, 7u, -1, false, 0u,
         "", "", "Foreground"}
    }};

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    for (const ColorCase& item : cases) {
        AcShHistoryFrame frame;
        const bool built = makeAcShBoxFrame(
            DRW::AC1024, item.method, item.index, item.rgb, 0u,
            item.name, item.book, frame);
        const std::string label = std::string("AC1024 ACSH SH-history ")
            + item.label;
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        AcShHistoryCodecProbe parsed("ACSH_BOX_CLASS");
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, frame.handleBits);
        const auto& color = parsed.m_historyNodePrefix;
        t.expect(read && input.isGood() && parsed.handle == 0xA100u
                     && parsed.parentHandle == 0xA200u
                     && color.m_complete && color.m_colorIndex == item.scalar
                     && color.m_rgbColor == item.parsedRgb
                     && color.m_hasRgbColor == item.hasRgb
                     && color.m_colorName == item.name
                     && color.m_colorBookName == item.book
                     && color.m_colorMethod == item.method
                     && color.m_colorFlags == item.flags
                     && color.m_colorIndexRaw == 0u
                     && color.m_colorIndexIsReserved
                     && color.m_hasColorCmcMetadata
                     && color.m_nodeValue == 3
                     && color.m_handle == 0xA201u
                     && parsed.m_shapeParams
                            == std::vector<double>({5.0, 6.0, 7.0}),
                 label + " parser retains CMC metadata and following fields");
        if (!read)
            continue;

        AcShHistoryCodecProbe copied(parsed);
        AcShHistoryCodecProbe assigned;
        assigned = parsed;
        t.expect(copied.m_historyNodePrefix.m_colorMethod == item.method
                     && copied.m_historyNodePrefix.m_colorFlags == item.flags
                     && copied.m_historyNodePrefix.m_colorName == item.name
                     && copied.m_historyNodePrefix.m_colorBookName == item.book
                     && assigned.m_historyNodePrefix.m_colorIndexRaw == 0u
                     && assigned.m_historyNodePrefix.m_hasColorCmcMetadata,
                 label + " copy/assignment preserve CMC provenance");
        assigned.reset();
        t.expect(!assigned.m_historyNodePrefix.m_hasColorCmcMetadata
                     && assigned.m_historyNodePrefix.m_colorMethod == 0u
                     && assigned.m_historyNodePrefix.m_colorFlags == 0u,
                 label + " reset clears CMC provenance");
    }

    AcShHistoryFrame nonzeroReservedFrame;
    const bool reservedBuilt = makeAcShBoxFrame(
        DRW::AC1024, dwgColor::BYLAYER, 256u, -1, 1u, "", "",
        nonzeroReservedFrame);
    t.expect(reservedBuilt,
             "AC1024 ACSH nonzero reserved CMC index frame builds");
    if (reservedBuilt) {
        dwgBuffer input(nonzeroReservedFrame.bytes.data(),
                        nonzeroReservedFrame.bytes.size(), &codec);
        AcShHistoryCodecProbe parsed("ACSH_BOX_CLASS");
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, nonzeroReservedFrame.handleBits);
        t.expect(read && parsed.m_historyNodePrefix.m_colorIndexRaw == 1u
                     && parsed.m_historyNodePrefix.m_colorIndexIsReserved,
                 "ACSH parser retains a nonzero reserved CMC index for refusal");
    }

    AcShHistoryFrame unknownFlagsFrame;
    const bool unknownFlagsBuilt = makeAcShBoxFrame(
        DRW::AC1024, dwgColor::BYLAYER, 256u, -1, 0u, "", "",
        unknownFlagsFrame, 0x80u);
    t.expect(unknownFlagsBuilt,
             "AC1024 ACSH unknown CMC flags frame builds");
    if (unknownFlagsBuilt) {
        dwgBuffer input(unknownFlagsFrame.bytes.data(),
                        unknownFlagsFrame.bytes.size(), &codec);
        AcShHistoryCodecProbe parsed("ACSH_BOX_CLASS");
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, unknownFlagsFrame.handleBits);
        t.expect(read && parsed.m_historyNodePrefix.m_colorFlags == 0x80u
                     && parsed.m_historyNodePrefix.m_colorMethod
                         == dwgColor::BYLAYER
                     && parsed.m_shapeParams
                            == std::vector<double>({5.0, 6.0, 7.0}),
                 "ACSH parser retains unknown flags without losing alignment");
    }
}
}
