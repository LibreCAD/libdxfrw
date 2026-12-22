namespace {
void testOpaqueXRecordReplayGuards(TestContext& t) {
    for (const auto version : {DRW::AC1018, DRW::AC1021}) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        auto frame = xrecord_test::frame(version);
        dwgBuffer input(frame.data(), frame.size(), &codec);
        XRecordEncodeProbe parsed;
        const bool read = parsed.parseDwg(version, &input);
        t.expect(read && parsed.m_rawDataValid
                     && parsed.m_rawData == xrecord_test::data(version)
                     && parsed.m_dataEntries.size() == 2u,
                 "from-scratch XRECORD frame retains a bounded opaque block and typed prefix");
        t.expect(read
                     && parsed.hasDwgCommonLinkTail()
                         == (version > DRW::AC1018),
                 "XRECORD marks only independently bounded R2007+ common link tails complete");
        if (!read)
            continue;
        dwgBufferW body;
        dwgBufferW handles;
        const bool replayed = parsed.encodeDwg(version, &body, nullptr, &handles);
        dwgBufferW expected;
        const auto data = xrecord_test::data(version);
        expected.putBitLong(static_cast<std::int32_t>(data.size()));
        expected.putBytes(data.data(), data.size());
        expected.putBitShort(0);
        t.expect(replayed && body.data() == expected.data()
                     && body.bitCount() == expected.bitCount(),
                 "same-version opaque XRECORD replay keeps exact packed data bytes");
        t.expect(parsed.dwgRawDataVersion() == version,
                 "opaque XRECORD captures the exact source DWG version");

        for (const std::uint16_t unknownCode :
             std::array<std::uint16_t, 2>{{1009u, 240u}}) {
            const bool pointShaped = unknownCode == 240u;
            auto unknownFrame = xrecord_test::frame(
                version, true, unknownCode, pointShaped);
            dwgBuffer unknownInput(unknownFrame.data(), unknownFrame.size(),
                                   &codec);
            XRecordEncodeProbe unknownParsed;
            const bool unknownRead =
                unknownParsed.parseDwg(version, &unknownInput);
            const auto unknownData = xrecord_test::data(
                version, true, unknownCode, pointShaped);
            t.expect(unknownRead && unknownParsed.m_rawDataValid
                         && unknownParsed.m_rawData == unknownData,
                     "XRECORD retains unassigned code "
                         + std::to_string(unknownCode)
                         + " as a bounded opaque data block");
            dwgBufferW unknownBody;
            dwgBufferW unknownHandleStream;
            const bool unknownReplay = unknownRead
                && unknownParsed.encodeDwg(
                    version, &unknownBody, nullptr, &unknownHandleStream);
            dwgBufferW expectedUnknownBody;
            expectedUnknownBody.putBitLong(
                static_cast<std::int32_t>(unknownData.size()));
            expectedUnknownBody.putBytes(
                unknownData.data(), unknownData.size());
            expectedUnknownBody.putBitShort(0);
            t.expect(unknownReplay
                         && unknownBody.data() == expectedUnknownBody.data()
                         && unknownBody.bitCount()
                                == expectedUnknownBody.bitCount(),
                     "XRECORD unknown code "
                         + std::to_string(unknownCode)
                         + " replays only from its exact same-version source bytes");
        }
        const auto rejectsWithoutChangingBuffers = [&](
                const XRecordEncodeProbe& object, DRW::Version target) {
            dwgBufferW destination;
            dwgBufferW links;
            destination.putRawChar8(0xA5u);
            links.putRawChar8(0x5Au);
            const auto originalBody = destination.data();
            const auto originalLinks = links.data();
            return !object.encodeDwg(target, &destination, nullptr, &links)
                && destination.data() == originalBody
                && links.data() == originalLinks;
        };
        const auto other = version == DRW::AC1018 ? DRW::AC1021 : DRW::AC1018;
        t.expect(rejectsWithoutChangingBuffers(parsed, other),
                 "opaque XRECORD rejects conversion across the R2004/R2007 string boundary");
        t.expect(rejectsWithoutChangingBuffers(parsed, DRW::UNKNOWNV),
                 "opaque XRECORD rejects unknown output version");
        auto changed = parsed;
        changed.m_rawData.back() ^= 1u;
        t.expect(rejectsWithoutChangingBuffers(changed, version),
                 "opaque XRECORD rejects modified carrier bytes");
        changed = parsed;
        changed.m_dataEntries.front().addString(1, "changed");
        t.expect(rejectsWithoutChangingBuffers(changed, version),
                 "opaque XRECORD rejects edits hidden by raw replay");
        changed = parsed;
        changed.m_values.front().addString(1, "changed compatibility view");
        t.expect(rejectsWithoutChangingBuffers(changed, version),
                 "opaque XRECORD rejects edits to its compatibility value view");
        changed = parsed;
        changed.m_handleValues.front().second = 0x4321u;
        t.expect(rejectsWithoutChangingBuffers(changed, version),
                 "opaque XRECORD rejects handle remapping hidden by raw bytes");
        changed = parsed;
        changed.handle += 1u;
        t.expect(rejectsWithoutChangingBuffers(changed, version),
                 "opaque XRECORD rejects a changed source identity");
        changed = parsed;
        changed.parentHandle += 1u;
        t.expect(rejectsWithoutChangingBuffers(changed, version),
                 "opaque XRECORD rejects a changed ownership context");
        changed = parsed;
        changed.reactorHandles.push_back(0x99u);
        t.expect(rejectsWithoutChangingBuffers(changed, version),
                 "opaque XRECORD rejects a changed reactor dependency");
        changed = parsed;
        changed.m_cloning = 1;
        t.expect(rejectsWithoutChangingBuffers(changed, version),
                 "opaque XRECORD rejects an incompatible metadata edit");
        changed = parsed;
        changed.m_rawDataValid = false;
        t.expect(rejectsWithoutChangingBuffers(changed, version),
                 "disabling an opaque carrier cannot silently serialize only the decoded prefix");
        XRecordEncodeProbe unbound;
        unbound.m_rawData = data;
        unbound.m_rawDataValid = true;
        t.expect(rejectsWithoutChangingBuffers(unbound, version),
                 "manually supplied opaque bytes require parser-validated provenance");
        changed = parsed;
        changed.reset();
        t.expect(changed.dwgRawDataVersion() == DRW::UNKNOWNV
                     && !changed.m_rawDataValid && changed.m_rawData.empty(),
                 "XRECORD reset clears opaque source provenance");
        changed.m_values.emplace_back(1, UTF8STRING("replacement"));
        dwgBufferW replacement;
        dwgBufferW replacementHandles;
        t.expect(changed.encodeDwg(other, &replacement, nullptr,
                                   &replacementHandles),
                 "a reset complete typed replacement can use another DWG version");

        auto typedFrame = xrecord_test::frame(version, false);
        dwgBuffer typedInput(typedFrame.data(), typedFrame.size(), &codec);
        XRecordEncodeProbe typed;
        t.expect(typed.parseDwg(version, &typedInput) && !typed.m_rawDataValid,
                 "fully decoded XRECORD does not require opaque replay provenance");
        dwgBufferW converted;
        dwgBufferW convertedHandles;
        const auto convertedData = xrecord_test::data(other, false);
        dwgBufferW expectedConversion;
        expectedConversion.putBitLong(static_cast<std::int32_t>(convertedData.size()));
        expectedConversion.putBytes(convertedData.data(), convertedData.size());
        expectedConversion.putBitShort(0);
        t.expect(typed.encodeDwg(other, &converted, nullptr, &convertedHandles)
                     && converted.data() == expectedConversion.data(),
                 "fully decoded XRECORD text converts across the string encoding boundary");
    }
}

void populatePlotSettings(DRW_PlotSettings& object) {
    object.pageSetupName = "VECTOR_PAGE";
    object.printerConfig = "VECTOR_PRINTER";
    object.plotLayoutFlags = 1;
    object.marginLeft = 1.0;
    object.marginBottom = 2.0;
    object.marginRight = 3.0;
    object.marginTop = 4.0;
    object.paperWidth = 210.0;
    object.paperHeight = 297.0;
    object.paperSize = "A4";
    object.plotOriginX = 5.0;
    object.plotOriginY = 6.0;
    object.paperUnits = 1;
    object.plotRotation = 0;
    object.plotType = 0;
    object.windowMinX = -10.0;
    object.windowMinY = -20.0;
    object.windowMaxX = 10.0;
    object.windowMaxY = 20.0;
    object.plotViewName = "VECTOR_VIEW";
    object.realWorldUnits = 1.0;
    object.drawingUnits = 1.0;
    object.currentStyleSheet = "VECTOR_STYLE";
    object.scaleType = 1;
    object.scaleFactor = 1.0;
    object.paperImageOriginX = 0.0;
    object.paperImageOriginY = 0.0;
    object.shadePlotMode = 1;
    object.shadePlotResLevel = 2;
    object.shadePlotCustomDPI = 300;
    object.plotViewHandle = handle(0x240u);
    object.shadePlotHandle = handle(0x241u);
    setCommonLinks(object, 0x23u, 0x36u, 0x37u);
}

void testPlotSettingsVectors(TestContext& t) {
    DRW_Header header;
    const auto slots = [&](dwgWriter15& writer, DRW::Version version, std::vector<std::uint8_t> codes) {
        PlotSettingsEncodeProbe plot;
        plot.handle = 0xA603;
        plot.parentHandle = 0xA605;
        plot.reactorHandles = {0xA606};
        plot.setDwgCommonObjectState(1, 0, false);
        dwgBufferW body, handles;
        DRW::DwgObjectFrameReceipt frame;
        if (!plot.encodeDwg(version, &body, nullptr, &handles)
            || !writer.registerDwgNamedObjectDictionaryEntry("ACAD_PLOTSETTINGS", plot.parentHandle)
            || !writer.registerPlotSettingsObjectClass(plot.handle) || !writer.writePlotSettings(plot)
            || !writer.getLastDwgObjectFrame(frame) || frame.occurrences.size() != codes.size() + 3
            || frame.occurrences[1].token.reference != plot.parentHandle
            || frame.occurrences[2].token.reference != plot.reactorHandles.front()
            || handles.handleOccurrences().size() != codes.size() + 2)
            return false;
        for (std::size_t i = 0; i < codes.size(); ++i) {
            const auto& token = frame.occurrences[i + 3].token;
            if (token.code != codes[i] || token.reference || handles.handleOccurrences()[i + 2].code)
                return false;
        }
        return true;
    };
    dwgWriter15 r2000(nullptr, &header);
    dwgWriter18 r2004(nullptr, &header);
    dwgWriter21 r2007(nullptr, &header);
    t.expect(slots(r2000, DRW::AC1015, {3}), "PLOTSETTINGS R2000 extension dictionary slot");
    t.expect(slots(r2004, DRW::AC1018, {3, 5}), "PLOTSETTINGS R2004 adds plot view slot");
    t.expect(slots(r2007, DRW::AC1021, {3, 5, 4}), "PLOTSETTINGS R2007 adds shade plot slot");

    for (DRW::Version version : kVersions) {
        PlotSettingsEncodeProbe object;
        populatePlotSettings(object);

        dwgBufferW body;
        dwgBufferW strings;
        dwgBufferW handles;
        const bool encoded =
            object.encodeDwg(version, &body, &strings, &handles);
        expectBuffers(t, encoded, body, strings, handles, version,
                      "PLOTSETTINGS vector encodes full field set");
    }

    PlotSettingsEncodeProbe invalid;
    populatePlotSettings(invalid);
    invalid.marginLeft = std::numeric_limits<double>::quiet_NaN();
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;
    t.expect(!invalid.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "PLOTSETTINGS rejects a non-finite margin");

    PlotSettingsEncodeProbe legacyOmitted;
    populatePlotSettings(legacyOmitted);
    legacyOmitted.shadePlotMode = 65536;
    legacyOmitted.shadePlotResLevel = -1;
    legacyOmitted.shadePlotCustomDPI = 65536;
    body.reset();
    strings.reset();
    handles.reset();
    t.expect(legacyOmitted.encodeDwg(DRW::AC1015, &body, &strings, &handles),
             "PLOTSETTINGS omits legacy shade fields without rejecting them");
    t.expect(!body.data().empty() && strings.data().empty()
                 && !handles.data().empty(),
             "PLOTSETTINGS legacy omission still emits the object");

    PlotSettingsEncodeProbe newerEmitted;
    populatePlotSettings(newerEmitted);
    newerEmitted.shadePlotCustomDPI = 65536;
    body.reset();
    strings.reset();
    handles.reset();
    t.expect(!newerEmitted.encodeDwg(DRW::AC1018, &body, &strings, &handles),
             "PLOTSETTINGS rejects an invalid emitted shade field");
    t.expect(newerEmitted.shadePlotCustomDPI == 65536
                 && body.data().empty() && strings.data().empty()
                 && handles.data().empty(),
             "PLOTSETTINGS emitted-shade rejection is transactional");

    PlotSettingsEncodeProbe nullBody;
    populatePlotSettings(nullBody);
    t.expect(!nullBody.encodeDwg(DRW::AC1024, nullptr, &strings, &handles),
             "PLOTSETTINGS rejects a null body buffer");

    PlotSettingsEncodeProbe sentinel;
    populatePlotSettings(sentinel);
    sentinel.marginRight = std::numeric_limits<double>::infinity();
    body.reset();
    strings.reset();
    handles.reset();
    body.data().push_back(0xA5u);
    strings.data().push_back(0x5Au);
    handles.data().push_back(0xC3u);
    const auto bodyBefore = body.data();
    const auto stringsBefore = strings.data();
    const auto handlesBefore = handles.data();
    t.expect(!sentinel.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "PLOTSETTINGS preflight rejects a non-finite sentinel case");
    t.expect(body.data() == bodyBefore && strings.data() == stringsBefore
                 && handles.data() == handlesBefore
                 && std::isinf(sentinel.marginRight),
             "PLOTSETTINGS preflight preserves sentinel buffers and state");
}

struct PlotSettingsFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
};

bool makePlotSettingsFrame(DRW::Version version,
                           const PlotSettingsEncodeProbe& source,
                           PlotSettingsFrame& frame) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec), object(&codec);
    if (!source.encodeDwg(version, &body, &strings, &handles))
        return false;

    // Direct parser vector only: this synthetic type prefix exercises the
    // PlotSettings codec after dispatch, not a producer's class-number map.
    object.putObjType(version, 1u);
    dwgHandle ownHandle;
    ownHandle.ref = source.handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(source.reactorCount());
    object.putBit(source.extensionDictionaryFlag());
    if (version > DRW::AC1024)
        object.putBit(source.hasDataStorageBinaryData() ? 1u : 0u);
    appendBits(object, body);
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
    object.putBit(1u); // R2007+ string stream is present
    object.alignToByte();

    handles.alignToByte();
    if (!object.isGood() || !strings.isGood() || !handles.isGood()
        || handles.bitCount()
            > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    appendBits(object, handles);
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

bool plotSettingsFieldsMatch(const PlotSettingsEncodeProbe& value) {
    return value.handle == 0xA100u
        && value.parentHandle == 0x23u
        && value.reactorHandles == std::vector<std::uint32_t>{0x36u}
        && value.xDictHandle == 0x37u
        && value.reactorCount() == 1
        && value.extensionDictionaryFlag() == 0u
        && !value.hasDataStorageBinaryData()
        && value.pageSetupName == "VECTOR_PAGE"
        && value.printerConfig == "VECTOR_PRINTER"
        && value.plotLayoutFlags == 1
        && value.marginLeft == 1.0 && value.marginBottom == 2.0
        && value.marginRight == 3.0 && value.marginTop == 4.0
        && value.paperWidth == 210.0 && value.paperHeight == 297.0
        && value.paperSize == "A4"
        && value.plotOriginX == 5.0 && value.plotOriginY == 6.0
        && value.paperUnits == 1 && value.plotRotation == 0
        && value.plotType == 0
        && value.windowMinX == -10.0 && value.windowMinY == -20.0
        && value.windowMaxX == 10.0 && value.windowMaxY == 20.0
        && value.plotViewName.empty()
        && value.realWorldUnits == 1.0 && value.drawingUnits == 1.0
        && value.currentStyleSheet == "VECTOR_STYLE"
        && value.scaleType == 1 && value.scaleFactor == 1.0
        && value.paperImageOriginX == 0.0
        && value.paperImageOriginY == 0.0
        && value.shadePlotMode == 1 && value.shadePlotResLevel == 2
        && value.shadePlotCustomDPI == 300
        && value.plotViewHandle.ref == 0x240u
        && value.plotViewHandle.code == DRW::DwgHardPointer
        && value.shadePlotHandle.ref == 0x241u
        && value.shadePlotHandle.code == DRW::DwgSoftPointer;
}

void testPlotSettingsDwgDecodeRoundTrip(TestContext& t) {
    const std::array<std::pair<DRW::Version, const char*>, 3> versions{{
        {DRW::AC1024, "AC1024"},
        {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    for (const auto& versionCase : versions) {
        const DRW::Version version = versionCase.first;
        const std::string versionName = versionCase.second;
        PlotSettingsEncodeProbe source;
        populatePlotSettings(source);
        source.handle = 0xA100u;
        source.setDwgCommonObjectState(1, 0u, false);
        source.xDictHandle = 0x37u;
        PlotSettingsFrame frame;
        const bool built = makePlotSettingsFrame(version, source, frame);
        t.expect(built, versionName + " PlotSettings frame builds from scratch");
        if (!built)
            continue;

        std::vector<std::uint8_t> truncated = frame.bytes;
        if (!truncated.empty())
            truncated.pop_back();
        PlotSettingsEncodeProbe parsed;
        parsed.pageSetupName = "STALE_PARSE_STATE";
        DRW_TextCodec badCodec;
        badCodec.setVersion(version, false);
        dwgBuffer badInput(truncated.data(), truncated.size(), &badCodec);
        const bool rejected = !parsed.parseDwg(version, &badInput,
                                               frame.handleBits)
            && !badInput.isGood() && parsed.pageSetupName.empty()
            && parsed.marginLeft == 0.0;
        t.expect(rejected, versionName
            + " truncated handle tail resets the partial PlotSettings parse");

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read && input.isGood() && plotSettingsFieldsMatch(parsed),
            versionName + " typed PlotSettings fields and references read back after retry");
    }
}

// Source object body generated locally from scratch by the LibreCAD consumer.
// LibreDWG 0.14 independently decoded its AC1015 PLOTSETTINGS handle 0x56,
// soft-pointer owner 0x30, null extension dictionary, body end 372 and four
// padding bits. This is a common-link profile, not full writer qualification.
void testPlotSettingsAc1015CommonLinks(TestContext& t) {
    const std::vector<std::uint8_t> frame{
        0x3e, 0x00, 0x5d, 0x00, 0x40, 0x00, 0x00, 0x55, 0xa9, 0x19,
        0x4c, 0x49, 0x42, 0x44, 0x58, 0x46, 0x52, 0x57, 0x5f, 0x50,
        0x4c, 0x4f, 0x54, 0x53, 0x45, 0x54, 0x54, 0x49, 0x4e, 0x47,
        0x53, 0x5f, 0x38, 0x36, 0x00, 0xaa, 0xaa, 0xaa, 0xaa, 0xa4,
        0x10, 0xc5, 0xe0, 0xc4, 0x01, 0x69, 0xa4, 0x13, 0x00, 0x00};
    const auto check = [&t](std::vector<std::uint8_t> bytes,
                            bool expectedParse, bool expectedTail,
                            const char* description) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1015, false);
        dwgBuffer input(bytes.data(), bytes.size(), &codec);
        PlotSettingsEncodeProbe parsed;
        const bool ok = parsed.parseDwg(DRW::AC1015, &input, 0);
        t.expect(ok == expectedParse && parsed.hasDwgCommonLinkTail() == expectedTail
                     && (!ok || (parsed.handle == 0x56u && parsed.parentHandle == 0x30u
                                 && parsed.xDictHandle == 0u
                                 && parsed.reactorHandles.empty())), description);
    };
    check(frame, true, true, "AC1015 PlotSettings qualifies its exact common handle tail");
    auto wrongRole = frame;
    wrongRole[46] = static_cast<std::uint8_t>((wrongRole[46] & 0xf0u) | 0x05u);
    check(wrongRole, true, false, "AC1015 wrong parent role retains compatibility without common-link qualification");
    auto extra = frame;
    extra.push_back(0u);
    check(extra, true, false, "AC1015 unclaimed tail byte prevents common-link qualification");
    auto truncated = frame;
    truncated.pop_back();
    check(truncated, false, false, "AC1015 truncated common handle tail fails without qualification");
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1015, false);
    PlotSettingsEncodeProbe retry;
    dwgBuffer badInput(truncated.data(), truncated.size(), &codec);
    const bool rejected = !retry.parseDwg(DRW::AC1015, &badInput, 0)
        && !badInput.isGood() && !retry.hasDwgCommonLinkTail();
    auto corrected = frame;
    dwgBuffer goodInput(corrected.data(), corrected.size(), &codec);
    const bool accepted = retry.parseDwg(DRW::AC1015, &goodInput, 0)
        && goodInput.isGood() && retry.hasDwgCommonLinkTail()
        && retry.parentHandle == 0x30u;
    t.expect(rejected && accepted, "AC1015 truncated PlotSettings resets and retries on the same parser");

    DRW_UnsupportedObject raw;
    raw.m_version = DRW::AC1015;
    raw.m_objectType = 504;
    raw.m_handle = 0x56u;
    raw.m_parentHandle = 0x30u;
    raw.setCommonLinkEvidence(DRW_DwgCommonLinkEvidence::Validated);
    raw.m_numReactors = 0;
    raw.m_xDictFlag = retry.extensionDictionaryFlag();
    raw.m_xDictHandle = 0;
    raw.m_objectSize = static_cast<std::uint32_t>(frame.size());
    raw.m_isCustomClass = true;
    raw.m_hasClassDefinition = true;
    raw.m_recordName = "PLOTSETTINGS";
    raw.m_className = "AcDbPlotSettings";
    raw.m_rawBytes = frame;
    t.expect(dwgEvidenceTests::matchesAc1015RawNoEed(retry,raw),
             "AC1015 exact source frame matches its typed PlotSettings");
    auto altered = raw;
    altered.m_rawBytes[46] ^= 1u;
    t.expect(!dwgEvidenceTests::matchesAc1015RawNoEed(retry,altered),
             "AC1015 raw match rejects changed owner wire role");
    altered = raw;
    altered.m_rawBytes[12] ^= 1u;
    t.expect(!dwgEvidenceTests::matchesAc1015RawNoEed(retry,altered),
             "AC1015 raw match rejects changed source body");
    altered = raw;
    altered.m_parentHandle += 1u;
    t.expect(!dwgEvidenceTests::matchesAc1015RawNoEed(retry,altered),
             "AC1015 raw match rejects a changed owner receipt");
    altered = raw;
    altered.m_rawBytes.push_back(0u);
    ++altered.m_objectSize;
    t.expect(!dwgEvidenceTests::matchesAc1015RawNoEed(retry,altered),
             "AC1015 raw match rejects an unclaimed trailing byte");
    PlotSettingsEncodeProbe changedTyped = retry;
    changedTyped.marginLeft += 1.0;
    t.expect(!dwgEvidenceTests::matchesAc1015RawNoEed(changedTyped,raw),
             "AC1015 raw match rejects a changed modeled value");
    changedTyped = retry;
    changedTyped.shadePlotMode = 1;
    t.expect(!dwgEvidenceTests::matchesAc1015RawNoEed(changedTyped,raw),
             "AC1015 raw match rejects an unrepresentable modern field");
    changedTyped = retry;
    changedTyped.plotViewHandle.ref = 0x24u;
    t.expect(!dwgEvidenceTests::matchesAc1015RawNoEed(changedTyped,raw)
                 && dwgEvidenceTests::matchesAc1015RawNoEed(retry,raw),
             "AC1015 source mismatch refuses without mutating the source or preventing retry");
}

struct DimensionAssociationFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
};

bool makeDimensionAssociationDetailFrame(DimensionAssociationFrame& frame) {
    constexpr DRW::Version version = DRW::AC1024;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec), object(&codec);

    // Generated direct-codec vector. The class type is a placeholder because
    // this test starts after the DWG object dispatcher.
    object.putObjType(version, 1u);
    dwgHandle ownHandle;
    ownHandle.ref = 0xA100u;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(1); // one reactor
    object.putBit(0u); // null extension dictionary handle follows

    body.putBitLong(0x07); // refs occupy associativity slots 1, 2 and 4
    body.putBit(1u); // trans-space
    body.putRawChar8(4u); // rotated dimension type

    struct RefVector {
        const char* name;
        std::uint8_t type;
        std::uint32_t handle;
        std::uint32_t additionalHandle;
        std::int32_t subent;
        std::int32_t gsMarker;
        const char* xrefPath;
        double nearParameter;
        DRW_Coord point;
        bool intersection;
        std::uint32_t intersectionHandle;
        std::int32_t intersectionSubent;
        std::int32_t intersectionGsMarker;
        const char* intersectionPath;
        bool lastPoint;
    };
    const std::array<RefVector, 3> refs{{
        {"AcDbOsnapPointRef", 1u, 0x40u, 0x44u, 2, 9, nullptr,
         1.0, {1.25, -2.5, 2.0e50}, false, 0u, 0, 0, nullptr, true},
        {"AcDbOsnapPointRef", 6u, 0x41u, 0u, 3, 10, nullptr,
         0.04914376136317, {-3.0, 4.5, 6.0}, true, 0x50u, 5, 0,
         "xref-intersection-6", false},
        {"AcDbOsnapPointRef", 13u, 0x42u, 0u, 4, 12,
         "xref-main-13", 2.0, {7.0, 8.0, 9.0}, false, 0u, 0, 0,
         nullptr, true}}};

    for (const RefVector& ref : refs) {
        strings.putVariableText(version, ref.name);
        body.putRawChar8(ref.type);
        body.putBitLong(ref.additionalHandle != 0 ? 2 : 1);
        // Main object handle vector (including one two-handle control).
        body.putBitLong(ref.subent);
        body.putBitLong(ref.gsMarker);
        body.putBitLong(ref.xrefPath != nullptr ? 1 : 0);
        if (ref.xrefPath != nullptr)
            strings.putVariableText(version, ref.xrefPath);
        body.putBitDouble(ref.nearParameter);
        body.put3BitDouble(ref.point);
        if (ref.intersection) {
            body.putBitLong(1); // one intersected object handle
            body.putBitLong(ref.intersectionSubent);
            body.putBitLong(ref.intersectionGsMarker);
            body.putBitLong(ref.intersectionPath != nullptr ? 1 : 0);
            if (ref.intersectionPath != nullptr)
                strings.putVariableText(version, ref.intersectionPath);
        }
        body.putBit(ref.lastPoint ? 1u : 0u);
    }

    appendBits(object, body);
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
    object.putBit(1u); // bounded R2007+ string stream
    object.alignToByte();

    const auto putHandle = [&handles](std::uint8_t code,
                                      std::uint32_t reference) {
        dwgHandle value;
        value.code = reference == 0 ? 0u : code;
        value.ref = reference;
        value.ref64 = reference;
        handles.putHandle(value);
    };
    putHandle(DRW::DwgSoftPointer, 0x20u); // owner
    putHandle(DRW::DwgSoftPointer, 0x21u); // reactor
    putHandle(DRW::DwgHardOwnership, 0u); // null extension dictionary
    putHandle(DRW::DwgSoftPointer, 0x30u); // dimension
    for (const RefVector& ref : refs) {
        putHandle(DRW::DwgSoftPointer, ref.handle);
        if (ref.additionalHandle != 0)
            putHandle(DRW::DwgSoftPointer, ref.additionalHandle);
        if (ref.intersection)
            putHandle(DRW::DwgSoftPointer, ref.intersectionHandle);
    }
    handles.alignToByte();

    if (!object.isGood() || !strings.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    appendBits(object, handles);
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

bool makeEncodedDimensionAssociationFrame(
        const DimensionAssociationCodecProbe& source,
        DimensionAssociationFrame& frame) {
    constexpr DRW::Version version = DRW::AC1024;
    DRW_TextCodec codec;
    codec.setVersion(version, false);

    dwgBufferW body(&codec), strings(&codec), handles(&codec), object(&codec);
    if (!source.encodeDwg(version, &body, &strings, &handles)
        || !body.isGood() || !strings.isGood() || !handles.isGood())
        return false;

    object.putObjType(version, 1u);
    dwgHandle ownHandle;
    ownHandle.ref = source.handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(static_cast<std::int32_t>(source.reactorHandles.size()));
    object.putBit(source.extensionDictionaryFlag());
    appendBits(object, body);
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
    object.putBit(1u); // bounded R2007+ string stream
    object.alignToByte();
    appendBits(object, handles);
    if (!object.isGood())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    frame.bytes = object.data();
    return true;
}

bool makeEncodedDimensionAssociationMultiHandleFrame(
        DimensionAssociationFrame& frame) {
    DimensionAssociationCodecProbe source;
    source.handle = 0xA200u;
    source.parentHandle = 0x20u;
    source.reactorHandles = {0x21u};
    source.m_dimensionHandle = 0x30u;
    source.m_associativityFlags = 1u;
    DRW_DimensionAssociationOsnapRef ref;
    ref.m_className = "AcDbOsnapPointRef";
    ref.m_hasObjectOsnapType = true;
    ref.m_objectOsnapType = 0u;
    ref.m_objectHandle = 0x40u;
    ref.m_objectHandles = {0x40u, 0x44u};
    source.m_osnapRefs.push_back(ref);
    return makeEncodedDimensionAssociationFrame(source, frame);
}

void testDimensionAssociationMultiHandleDwgEncoder(TestContext& t) {
    const DRW_DimensionAssociationOsnapRef legacyAggregate{
        "AcDbOsnapPointRef", 0u, 0x3Fu};
    t.expect(legacyAggregate.m_objectHandle == 0x3Fu,
             "DIMASSOC OSNAP ref preserves its legacy aggregate prefix");

    DimensionAssociationFrame frame;
    const bool built = makeEncodedDimensionAssociationMultiHandleFrame(frame);
    t.expect(built,
             "generated AC1024 DIMASSOC multi-handle frame builds from encoder");
    if (!built)
        return;

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    DimensionAssociationCodecProbe parsed;
    parsed.m_osnapRefs.push_back({});
    std::vector<std::uint8_t> truncated = frame.bytes;
    if (!truncated.empty())
        truncated.pop_back();
    dwgBuffer truncatedInput(truncated.data(), truncated.size(), &codec);
    const bool rejected = !parsed.parseDwg(DRW::AC1024, &truncatedInput,
                                           frame.handleBits)
        && !truncatedInput.isGood() && parsed.handle == 0u
        && parsed.m_osnapRefs.empty();
    t.expect(rejected,
             "truncated multi-handle DIMASSOC resets before the successful retry");

    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    const bool read = parsed.parseDwg(DRW::AC1024, &input, frame.handleBits);
    const bool handlesMatch = read && input.isGood()
        && parsed.m_osnapRefs.size() == 1u
        && parsed.m_osnapRefs[0].m_objectHandle == 0x40u
        && parsed.m_osnapRefs[0].m_objectHandles
            == std::vector<std::uint32_t>{0x40u, 0x44u}
        && !parsed.m_hasUnrepresentableDetail;
    t.expect(handlesMatch,
             "AC1024 DIMASSOC encoder and parser preserve both main handles in order");
}

void testDimensionAssociationDxfOutputReadback(
        TestContext& t, DRW_DimensionAssociation& source, bool binary) {
    const std::string format = binary ? "Binary" : "ASCII";
    std::ostringstream output;
    dxfRW owner("");
    owner.version = DRW::AC1032;
    owner.binFile = binary;
    owner.setHandleRemap({
        {0x20u, 0x21u}, {0x21u, 0x22u}, {0x30u, 0x31u},
        {0x40u, 0x41u}, {0x41u, 0x42u}, {0x42u, 0x43u},
        {0x44u, 0x45u}, {0x50u, 0x51u}, {0xA100u, 0xA101u}});
    if (binary)
        owner.writer = std::make_unique<dxfWriterBinary>(&output);
    else
        owner.writer = std::make_unique<dxfWriterAscii>(&output);

    const bool wrote = owner.writeDimensionAssociation(&source)
        && owner.writer->writeString(0, "WIRE_END")
        && !owner.writer->hasWriteError();
    t.expect(wrote, "DIMASSOC " + format
                      + " writer emits the parsed source profile");
    if (!wrote)
        return;

    std::istringstream input(output.str());
    std::unique_ptr<dxfReader> reader;
    if (binary)
        reader = std::make_unique<dxfReaderBinary>(&input);
    else
        reader = std::make_unique<dxfReaderAscii>(&input);

    DimensionAssociationCodecProbe readback;
    int code = 0;
    const bool firstRecord = reader->readRec(&code) && code == 0
        && reader->getString() == "DIMASSOC";
    bool parsed = firstRecord;
    bool endMarker = false;
    while (parsed && reader->readRec(&code)) {
        if (code == 0) {
            endMarker = reader->getString() == "WIRE_END";
            break;
        }
        if (!readback.parseCode(code, reader))
            parsed = false;
    }
    t.expect(firstRecord && parsed && endMarker,
             "DIMASSOC " + format
                 + " stream parses back as one complete typed record");
    if (!firstRecord || !parsed || !endMarker)
        return;

    const auto& refs = readback.m_osnapRefs;
    const bool commonFieldsMatch = readback.handle == 0xA101u
        && readback.parentHandle == 0x21u
        && readback.reactorHandles == std::vector<std::uint32_t>{0x22u}
        && readback.xDictHandle == 0u
        && readback.m_dimensionHandle == 0x31u
        && readback.m_associativityFlags == 0x07u
        && readback.m_isTransSpace
        && readback.m_rotatedDimensionType == 4u
        && refs.size() == 3u && !readback.m_hasUnrepresentableDetail;
    t.expect(commonFieldsMatch, "DIMASSOC " + format
                 + " readback preserves common fields and remaps every link");
    if (refs.size() != 3u)
        return;

    const auto& pointRef = refs[0];
    const auto& intersectionRef = refs[1];
    const auto& xrefRef = refs[2];
    const bool detailFieldsMatch = pointRef.m_className == "AcDbOsnapPointRef"
        && pointRef.m_hasObjectOsnapType && pointRef.m_objectOsnapType == 1u
        && pointRef.m_objectHandle == 0x41u
        && pointRef.m_objectHandles
            == std::vector<std::uint32_t>{0x41u, 0x45u}
        && pointRef.m_hasSubentType && pointRef.m_subentType == 2
        && pointRef.m_hasGsMarker && pointRef.m_gsMarker == 9
        && pointRef.m_hasNearParameter && pointRef.m_nearParameter == 1.0
        && pointRef.m_hasOsnapPoint && pointRef.m_osnapPoint.x == 1.25
        && pointRef.m_osnapPoint.y == -2.5
        && pointRef.m_osnapPoint.z == 2.0e50
        && pointRef.m_hasLastPointRef && pointRef.m_lastPointRef == 1
        && intersectionRef.m_className == "AcDbOsnapPointRef"
        && intersectionRef.m_hasObjectOsnapType
        && intersectionRef.m_objectOsnapType == 6u
        && intersectionRef.m_objectHandle == 0x42u
        && intersectionRef.m_hasSubentType
        && intersectionRef.m_subentType == 3
        && intersectionRef.m_hasGsMarker
        && intersectionRef.m_gsMarker == 10
        && intersectionRef.m_hasNearParameter
        && std::abs(intersectionRef.m_nearParameter
                    - 0.04914376136317) < 1e-14
        && intersectionRef.m_hasOsnapPoint
        && intersectionRef.m_osnapPoint.x == -3.0
        && intersectionRef.m_osnapPoint.y == 4.5
        && intersectionRef.m_osnapPoint.z == 6.0
        && intersectionRef.m_hasIntersectionObjectHandle
        && intersectionRef.m_intersectionObjectHandle == 0x51u
        && intersectionRef.m_hasIntersectionSubentType
        && intersectionRef.m_intersectionSubentType == 5
        && intersectionRef.m_hasIntersectionGsMarker
        && intersectionRef.m_intersectionGsMarker == 0
        && intersectionRef.m_hasIntersectionXrefObjectHandleString
        && intersectionRef.m_intersectionXrefObjectHandleString
            == "xref-intersection-6"
        && intersectionRef.m_hasLastPointRef
        && intersectionRef.m_lastPointRef == 0
        && xrefRef.m_className == "AcDbOsnapPointRef"
        && xrefRef.m_hasObjectOsnapType
        && xrefRef.m_objectOsnapType == 13u
        && xrefRef.m_objectHandle == 0x43u
        && xrefRef.m_hasSubentType && xrefRef.m_subentType == 4
        && xrefRef.m_hasGsMarker && xrefRef.m_gsMarker == 12
        && xrefRef.m_hasNearParameter && xrefRef.m_nearParameter == 2.0
        && xrefRef.m_hasOsnapPoint && xrefRef.m_osnapPoint.x == 7.0
        && xrefRef.m_osnapPoint.y == 8.0 && xrefRef.m_osnapPoint.z == 9.0
        && xrefRef.m_hasXrefObjectHandleString
        && xrefRef.m_xrefObjectHandleString == "xref-main-13"
        && xrefRef.m_hasLastPointRef && xrefRef.m_lastPointRef == 1;
    t.expect(detailFieldsMatch, "DIMASSOC " + format
                 + " readback preserves all osnap fields and opaque XREF paths");
}

void testDimensionAssociationDwgDetailReadback(TestContext& t) {
    testDimensionAssociationMultiHandleDwgEncoder(t);
    DimensionAssociationFrame frame;
    const bool built = makeDimensionAssociationDetailFrame(frame);
    t.expect(built, "generated AC1024 DIMASSOC detail frame builds from scratch");
    if (!built)
        return;

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    DimensionAssociationCodecProbe parsed;
    parsed.m_associativityFlags = 0x0Fu;
    parsed.m_osnapRefs.push_back({});
    std::vector<std::uint8_t> truncated = frame.bytes;
    if (!truncated.empty())
        truncated.pop_back();
    dwgBuffer truncatedInput(truncated.data(), truncated.size(), &codec);
    const bool rejected = !parsed.parseDwg(DRW::AC1024, &truncatedInput,
                                           frame.handleBits)
        && !truncatedInput.isGood() && parsed.handle == 0u
        && parsed.m_associativityFlags == 0u && parsed.m_osnapRefs.empty();
    t.expect(rejected,
             "truncated DIMASSOC handle tail resets partial state before retry");

    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    const bool read = parsed.parseDwg(DRW::AC1024, &input, frame.handleBits);
    const auto& refs = parsed.m_osnapRefs;
    const bool commonFieldsMatch = parsed.handle == 0xA100u
        && parsed.parentHandle == 0x20u
        && parsed.reactorHandles == std::vector<std::uint32_t>{0x21u}
        && parsed.xDictHandle == 0u
        && parsed.m_dimensionHandle == 0x30u
        && parsed.m_associativityFlags == 0x07u
        && parsed.m_isTransSpace && parsed.m_rotatedDimensionType == 4u
        && refs.size() == 3u && !parsed.m_hasUnrepresentableDetail;
    t.expect(read && input.isGood() && commonFieldsMatch,
             "AC1024 DIMASSOC typed parser retains common links and slot metadata");
    if (read && refs.size() == 3u) {
        const auto& pointRef = refs[0];
        const auto& intersectionRef = refs[1];
        const auto& xrefRef = refs[2];
        t.expect(pointRef.m_className == "AcDbOsnapPointRef"
                     && pointRef.m_hasObjectOsnapType
                     && pointRef.m_objectOsnapType == 1u
                     && pointRef.m_objectHandle == 0x40u
                     && pointRef.m_objectHandles
                         == std::vector<std::uint32_t>{0x40u, 0x44u}
                     && pointRef.m_hasSubentType
                     && pointRef.m_subentType == 2
                     && pointRef.m_hasGsMarker
                     && pointRef.m_gsMarker == 9
                     && pointRef.m_hasNearParameter
                     && pointRef.m_nearParameter == 1.0
                     && pointRef.m_hasOsnapPoint
                     && pointRef.m_osnapPoint.x == 1.25
                     && pointRef.m_osnapPoint.y == -2.5
                     && pointRef.m_osnapPoint.z == 2.0e50
                     && pointRef.m_hasLastPointRef
                     && pointRef.m_lastPointRef == 1,
                 "DIMASSOC point osnap projects exact scalar, point, and last-point fields");
        t.expect(intersectionRef.m_className == "AcDbOsnapPointRef"
                     && intersectionRef.m_objectOsnapType == 6u
                     && intersectionRef.m_objectHandle == 0x41u
                     && intersectionRef.m_subentType == 3
                     && intersectionRef.m_gsMarker == 10
                     && intersectionRef.m_nearParameter == 0.04914376136317
                     && intersectionRef.m_osnapPoint.x == -3.0
                     && intersectionRef.m_osnapPoint.y == 4.5
                     && intersectionRef.m_osnapPoint.z == 6.0
                     && intersectionRef.m_hasIntersectionObjectHandle
                     && intersectionRef.m_intersectionObjectHandle == 0x50u
                     && intersectionRef.m_hasIntersectionSubentType
                     && intersectionRef.m_intersectionSubentType == 5
                     && intersectionRef.m_hasIntersectionGsMarker
                     && intersectionRef.m_intersectionGsMarker == 0
                     && intersectionRef.m_hasIntersectionXrefObjectHandleString
                     && intersectionRef.m_intersectionXrefObjectHandleString
                         == "xref-intersection-6"
                     && intersectionRef.m_hasLastPointRef
                     && intersectionRef.m_lastPointRef == 0,
                 "DIMASSOC intersection osnap projects its second edge and path");
        t.expect(xrefRef.m_objectOsnapType == 13u
                     && xrefRef.m_objectHandle == 0x42u
                     && xrefRef.m_subentType == 4
                     && xrefRef.m_gsMarker == 12
                     && xrefRef.m_hasXrefObjectHandleString
                     && xrefRef.m_xrefObjectHandleString == "xref-main-13"
                     && xrefRef.m_nearParameter == 2.0
                     && xrefRef.m_osnapPoint.x == 7.0
                     && xrefRef.m_osnapPoint.y == 8.0
                     && xrefRef.m_osnapPoint.z == 9.0
                     && xrefRef.m_lastPointRef == 1,
                 "DIMASSOC non-intersection osnap projects the main XREF path");
    }

    if (read && commonFieldsMatch) {
        testDimensionAssociationDxfOutputReadback(t, parsed, false);
        testDimensionAssociationDxfOutputReadback(t, parsed, true);
    }

    DimensionAssociationFrame encodedFrame;
    const bool encoded = makeEncodedDimensionAssociationFrame(
        parsed, encodedFrame);
    t.expect(encoded,
             "bounded detailed DIMASSOC profile encodes to an AC1024 frame");
    if (encoded) {
        DimensionAssociationCodecProbe encodedReadback;
        dwgBuffer encodedInput(encodedFrame.bytes.data(),
                               encodedFrame.bytes.size(), &codec);
        const bool encodedRead = encodedReadback.parseDwg(
            DRW::AC1024, &encodedInput, encodedFrame.handleBits);
        const auto& encodedRefs = encodedReadback.m_osnapRefs;
        const bool encodedFieldsMatch = encodedRead && encodedInput.isGood()
            && encodedReadback.handle == parsed.handle
            && encodedReadback.parentHandle == parsed.parentHandle
            && encodedReadback.reactorHandles == parsed.reactorHandles
            && encodedReadback.m_dimensionHandle == parsed.m_dimensionHandle
            && encodedReadback.m_associativityFlags
                == parsed.m_associativityFlags
            && encodedRefs.size() == 3u
            && encodedRefs[0].m_objectHandles
                == std::vector<std::uint32_t>{0x40u, 0x44u}
            && encodedRefs[0].m_subentType == 2
            && encodedRefs[0].m_gsMarker == 9
            && encodedRefs[0].m_nearParameter == 1.0
            && encodedRefs[0].m_osnapPoint.z == 2.0e50
            && encodedRefs[1].m_objectHandle == 0x41u
            && encodedRefs[1].m_intersectionObjectHandle == 0x50u
            && encodedRefs[1].m_intersectionSubentType == 5
            && encodedRefs[1].m_intersectionXrefObjectHandleString
                == "xref-intersection-6"
            && encodedRefs[2].m_xrefObjectHandleString == "xref-main-13"
            && !encodedReadback.m_hasUnrepresentableDetail;
        t.expect(encodedFieldsMatch,
                 "detailed DIMASSOC DWG encode and parse preserve modeled fields and handles");
    }

    DimensionAssociationCodecProbe unsafe = parsed;
    unsafe.m_hasUnrepresentableDetail = true;
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    const bool unsafeRefused = !unsafe.encodeDwg(
        DRW::AC1024, &body, &strings, &handles)
        && body.data().empty() && strings.data().empty()
        && handles.data().empty();
    t.expect(unsafeRefused,
             "DIMASSOC unknown detail remains atomically refused by the DWG encoder");
    const bool correctedRetry = unsafeRefused
        && parsed.encodeDwg(DRW::AC1024, &body, &strings, &handles)
        && body.isGood() && strings.isGood() && handles.isGood()
        && !body.data().empty() && !strings.data().empty()
        && !handles.data().empty();
    t.expect(correctedRetry,
             "corrected DIMASSOC detail encodes on the same buffers after atomic refusal");
}

bool makeAc1018DimensionAssociationFrame(DimensionAssociationFrame& frame) {
    constexpr DRW::Version version = DRW::AC1018;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), handles(&codec);
    body.putBitLong(1); // first association slot
    body.putBit(0u); // model space
    body.putRawChar8(0u); // rotated type
    body.putVariableText(version, "AcDbOsnapPointRef");
    body.putRawChar8(1u); // endpoint osnap
    body.putBitLong(1); // one main object handle
    body.putBitLong(2); // main subentity type
    body.putBitLong(12); // main GS marker
    body.putBitLong(0); // no main XREF path
    body.putBitDouble(0.25);
    body.put3BitDouble({1.5, -2.25, 3.75});
    body.putBit(0u); // no last-point reference

    const auto putObjectHeaderAndBody = [&](dwgBufferW& target,
                                            std::uint32_t objectSize) {
        target.putObjType(version, 1u); // direct-codec placeholder type
        target.putRawLong32(objectSize);
        dwgHandle ownHandle;
        ownHandle.ref = 0xA100u;
        target.putHandle(ownHandle);
        target.putBitShort(0u); // no EED
        target.putBitLong(0); // no reactors
        target.putBit(1u); // no extension-dictionary handle follows
        appendBits(target, body);
        return target.isGood();
    };

    dwgBufferW sizing(&codec);
    if (!putObjectHeaderAndBody(sizing, 0u)
        || sizing.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    dwgBufferW object(&codec);
    const std::uint32_t objectSize =
        static_cast<std::uint32_t>(sizing.bitCount());
    if (!putObjectHeaderAndBody(object, objectSize)
        || object.bitCount() != sizing.bitCount())
        return false;

    const auto putHandle = [&handles](std::uint32_t reference) {
        dwgHandle value;
        value.code = DRW::DwgSoftPointer;
        value.ref = reference;
        value.ref64 = reference;
        handles.putHandle(value);
    };
    putHandle(0x20u); // owner
    putHandle(0x30u); // dimension
    putHandle(0x40u); // osnap geometry
    if (!object.isGood() || !handles.isGood())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    appendBits(object, handles);
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

void testDimensionAssociationAc1018Readback(TestContext& t) {
    DimensionAssociationFrame frame;
    const bool built = makeAc1018DimensionAssociationFrame(frame);
    t.expect(built,
             "generated AC1018 DIMASSOC inline-text frame builds from scratch");
    if (!built)
        return;

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1018, false);
    DimensionAssociationCodecProbe parsed;
    parsed.m_associativityFlags = 0x0Fu;
    std::vector<std::uint8_t> truncated = frame.bytes;
    if (!truncated.empty())
        truncated.pop_back();
    dwgBuffer truncatedInput(truncated.data(), truncated.size(), &codec);
    const bool rejected = !parsed.parseDwg(DRW::AC1018, &truncatedInput,
                                           frame.handleBits)
        && !truncatedInput.isGood() && parsed.handle == 0u
        && parsed.m_associativityFlags == 0u && parsed.m_osnapRefs.empty();
    t.expect(rejected,
             "AC1018 truncated DIMASSOC resets before corrected-input retry");

    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    const bool read = parsed.parseDwg(DRW::AC1018, &input, frame.handleBits);
    const bool fieldsMatch = parsed.handle == 0xA100u
        && parsed.parentHandle == 0x20u && parsed.reactorHandles.empty()
        && parsed.xDictHandle == 0u && parsed.m_dimensionHandle == 0x30u
        && parsed.m_associativityFlags == 1u && !parsed.m_isTransSpace
        && parsed.m_rotatedDimensionType == 0u
        && parsed.m_osnapRefs.size() == 1u
        && !parsed.m_hasUnrepresentableDetail;
    const bool refMatches = parsed.m_osnapRefs.size() == 1u
        && parsed.m_osnapRefs[0].m_className == "AcDbOsnapPointRef"
        && parsed.m_osnapRefs[0].m_hasObjectOsnapType
        && parsed.m_osnapRefs[0].m_objectOsnapType == 1u
        && parsed.m_osnapRefs[0].m_objectHandle == 0x40u
        && parsed.m_osnapRefs[0].m_hasSubentType
        && parsed.m_osnapRefs[0].m_subentType == 2
        && parsed.m_osnapRefs[0].m_hasGsMarker
        && parsed.m_osnapRefs[0].m_gsMarker == 12
        && parsed.m_osnapRefs[0].m_hasNearParameter
        && parsed.m_osnapRefs[0].m_nearParameter == 0.25
        && parsed.m_osnapRefs[0].m_hasOsnapPoint
        && parsed.m_osnapRefs[0].m_osnapPoint.x == 1.5
        && parsed.m_osnapRefs[0].m_osnapPoint.y == -2.25
        && parsed.m_osnapRefs[0].m_osnapPoint.z == 3.75
        && parsed.m_osnapRefs[0].m_hasLastPointRef
        && parsed.m_osnapRefs[0].m_lastPointRef == 0;
    t.expect(read && input.isGood() && fieldsMatch && refMatches,
             "AC1018 inline text and osnap body fields parse with exact links");

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    t.expect(!parsed.encodeDwg(DRW::AC1018, &body, &strings, &handles)
                 && body.data().empty() && strings.data().empty()
                 && handles.data().empty(),
             "AC1018 detailed DIMASSOC stays refused by DWG encoder");
}

void testLayoutVectors(TestContext& t) {
    for (DRW::Version version : kVersions) {
        LayoutEncodeProbe object;
        object.pageSetupName = "VECTOR_LAYOUT_PAGE";
        object.printerConfig = "VECTOR_LAYOUT_PRINTER";
        object.paperSize = "A4";
        object.marginLeft = 1.0;
        object.marginBottom = 2.0;
        object.marginRight = 3.0;
        object.marginTop = 4.0;
        object.paperWidth = 210.0;
        object.paperHeight = 297.0;
        object.name = "VECTOR_LAYOUT";
        object.tabOrder = 2;
        object.layoutFlags = 1;
        object.ucsXAxis = DRW_Coord(1.0, 0.0, 0.0);
        object.ucsYAxis = DRW_Coord(0.0, 1.0, 0.0);
        object.extMax = DRW_Coord(100.0, 100.0, 0.0);
        object.viewportCount = 2;
        object.viewportHandles = {0x250u, 0x257u};
        object.plotViewHandle = handle(0x251u);
        object.shadePlotHandle = handle(0x252u);
        object.paperSpaceBlockRecordHandle = handle(0x253u);
        object.lastActiveViewportHandle = handle(0x257u);
        object.baseUcsHandle = handle(0x255u);
        object.namedUcsHandle = handle(0x256u);
        setCommonLinks(object, 0x24u, 0x38u, 0x39u);

        dwgBufferW body;
        dwgBufferW strings;
        dwgBufferW handles;
        const bool encoded =
            object.encodeDwg(version, &body, &strings, &handles);
        expectBuffers(t, encoded, body, strings, handles, version,
                      "LAYOUT vector encodes plot and layout fields");
    }

    LayoutEncodeProbe invalid;
    invalid.viewportCount = 1;
    invalid.viewportHandles.clear();
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;
    t.expect(!invalid.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "LAYOUT rejects a viewport count/vector mismatch");
    t.expect(invalid.viewportCount == 1 && invalid.viewportHandles.empty()
                 && body.size() == 0 && strings.size() == 0
                 && handles.size() == 0,
             "LAYOUT mismatch rejection preserves caller state and buffers");

    LayoutEncodeProbe negative;
    negative.handle = 0x261u;
    negative.viewportCount = -1;
    body.reset();
    strings.reset();
    handles.reset();
    t.expect(!negative.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "LAYOUT rejects a negative viewport count");
    t.expect(negative.handle == 0x261u && negative.viewportCount == -1
                 && negative.viewportHandles.empty() && body.size() == 0
                 && strings.size() == 0 && handles.size() == 0,
             "LAYOUT negative-count rejection is transactional");

    LayoutEncodeProbe overLimit;
    overLimit.handle = 0x262u;
    overLimit.viewportCount = DRW_Layout::kMaxViewportCount + 1;
    body.reset();
    strings.reset();
    handles.reset();
    t.expect(!overLimit.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "LAYOUT rejects an over-limit viewport count");
    t.expect(overLimit.handle == 0x262u
                 && overLimit.viewportCount == DRW_Layout::kMaxViewportCount + 1
                 && overLimit.viewportHandles.empty() && body.size() == 0
                 && strings.size() == 0 && handles.size() == 0,
             "LAYOUT over-limit rejection is transactional");

    LayoutEncodeProbe nonFinite;
    nonFinite.handle = 0x263u;
    nonFinite.marginLeft = std::numeric_limits<double>::quiet_NaN();
    nonFinite.extMax.x = std::numeric_limits<double>::infinity();
    body.reset();
    strings.reset();
    handles.reset();
    t.expect(!nonFinite.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "LAYOUT rejects non-finite body fields");
    t.expect(nonFinite.handle == 0x263u && std::isnan(nonFinite.marginLeft)
                 && std::isinf(nonFinite.extMax.x) && body.size() == 0
                 && strings.size() == 0 && handles.size() == 0,
             "LAYOUT non-finite rejection is transactional");

    LayoutEncodeProbe invalidFlags;
    invalidFlags.handle = 0x264u;
    invalidFlags.layoutFlags = 65536;
    invalidFlags.orthoViewType = -1;
    body.reset();
    strings.reset();
    handles.reset();
    t.expect(!invalidFlags.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "LAYOUT rejects an invalid bit-short field");
    t.expect(invalidFlags.handle == 0x264u
                 && invalidFlags.layoutFlags == 65536
                 && invalidFlags.orthoViewType == -1 && body.size() == 0
                 && strings.size() == 0 && handles.size() == 0,
             "LAYOUT invalid-field rejection is transactional");

    LayoutEncodeProbe nullBody;
    t.expect(!nullBody.encodeDwg(DRW::AC1024, nullptr, &strings, &handles),
             "LAYOUT rejects a null body buffer");

    LayoutEncodeProbe sentinel;
    sentinel.viewportCount = -1;
    body.reset();
    strings.reset();
    handles.reset();
    body.data().push_back(0xA5u);
    strings.data().push_back(0x5Au);
    handles.data().push_back(0xC3u);
    const auto layoutBodyBefore = body.data();
    const auto layoutStringsBefore = strings.data();
    const auto layoutHandlesBefore = handles.data();
    t.expect(!sentinel.encodeDwg(DRW::AC1024, &body, &strings, &handles),
             "LAYOUT preflight rejects a malformed sentinel case");
    t.expect(body.data() == layoutBodyBefore
                 && strings.data() == layoutStringsBefore
                 && handles.data() == layoutHandlesBefore
                 && sentinel.viewportCount == -1,
             "LAYOUT preflight preserves sentinel buffers and state");
}

void testGeoDataCivilTailReaderVectors(TestContext& t) {
    struct Case {
        DRW::Version targetVersion;
        std::int32_t objectVersion;
        bool includeMesh;
        bool includeCivilTail;
    };
    const std::array<Case, 8> cases{{
        {DRW::AC1021, 1, false, true},
        {DRW::AC1024, 1, true, true},
        {DRW::AC1024, 2, true, true},
        {DRW::AC1024, 2, true, false},
        {DRW::AC1027, 1, false, false},
        {DRW::AC1027, 2, false, false},
        {DRW::AC1027, 3, true, false},
        {DRW::AC1032, 2, true, false}}};

    for (const Case& item : cases) {
        GeoDataFrame frame;
        const bool built = makeLiteralGeoDataFrame(
            item.targetVersion, item.objectVersion, item.includeMesh,
            item.includeCivilTail, true, false, frame);
        t.expect(built, "GEODATA literal frame builds for target-version control");
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(item.targetVersion, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        GeoDataCodecProbe parsed;
        const bool read = parsed.parseDwg(item.targetVersion, &input,
                                          frame.handleBits);
        const std::uint64_t cursorBit = input.getPosition() * 8u
            + input.getBitPos();
        t.expect(read && cursorBit == frame.bodyEndBit,
                 "GEODATA reader consumes exactly through the target-gated body tail");
        if (!read)
            continue;

        t.expect(parsed.m_version == item.objectVersion
                     && parsed.handle == 0xA100u
                     && parsed.parentHandle == 0xA200u
                     && parsed.m_hostBlockHandle == 0xA300u
                     && parsed.m_coordinatesType
                         == (item.objectVersion >= 2 ? 2 : 0)
                     && parsed.m_designPoint.x == 101.25
                     && parsed.m_referencePoint.y == 20.25
                     && parsed.m_horizontalUnitScale == 1.125
                     && parsed.m_horizontalUnits == 4
                     && parsed.m_enableSeaLevelCorrection
                         == (item.objectVersion >= 2)
                     && parsed.m_seaLevelElevation
                         == (item.objectVersion >= 2 ? 8.5 : 0.0),
                 "GEODATA main-body fields and deferred handle references survive tail parsing");
        dwgBuffer handleInput(frame.bytes.data(), frame.bytes.size(), &codec);
        const bool handlePositioned =
            handleInput.setPosition(frame.handleStartBit >> 3);
        handleInput.setBitPos(static_cast<std::uint8_t>(
            frame.handleStartBit & 7u));
        const dwgHandle owner = handleInput.getHandle();
        const dwgHandle host = handleInput.getHandle();
        const dwgHandle sentinel = handleInput.getHandle();
        const std::uint64_t handleCursor = handleInput.getPosition() * 8u
            + handleInput.getBitPos();
        t.expect(handlePositioned && handleInput.isGood()
                     && owner.ref == 0xA200u && host.ref == 0xA300u
                     && sentinel.ref == 0xA400u
                     && handleCursor
                         == frame.handleStartBit + frame.handleBits,
                 "GEODATA owner, host and following-handle sentinel remain in exact order");
        t.expect(parsed.m_points.size() == (item.includeMesh ? 1u : 0u)
                     && parsed.m_faces.size() == (item.includeMesh ? 1u : 0u),
                 "GEODATA tail follows both empty and populated mesh arrays");
        if (item.objectVersion >= 2) {
            t.expect(parsed.m_verticalUnitScale == 2.25
                         && parsed.m_verticalUnits == 7,
                     "GEODATA v2/v3 keep distinct horizontal and vertical units");
        } else {
            t.expect(parsed.m_verticalUnitScale == parsed.m_horizontalUnitScale
                         && parsed.m_verticalUnits == parsed.m_horizontalUnits,
                     "GEODATA v1 retains its single-unit semantics");
        }

        t.expect(parsed.m_civilTail.m_present == item.includeCivilTail,
                 "GEODATA CIVIL-tail physical presence follows the DWG target version");
        if (item.includeCivilTail) {
            t.expect(parsed.m_civilTail.m_hasCivilData
                         && !parsed.m_civilTail.m_reservedFlag1
                         && parsed.m_civilTail.m_referenceCoordinates
                             == std::array<double, 4>{{11.25, 22.5, 33.75, 44.125}}
                         && parsed.m_civilTail.m_reservedLongs
                             == std::array<std::int32_t, 2>{{0, 0}}
                         && parsed.m_civilTail.m_reservedCoordinates
                             == std::array<double, 4>{{0.0, 0.0, 0.0, 0.0}}
                         && !parsed.m_civilTail.m_reservedFlag2
                         && parsed.m_civilTail.m_northDirectionDegrees == 30.0
                         && std::abs(parsed.m_civilTail.m_northDirectionRadians
                                     - M_PI / 6.0) < 1e-14
                         && parsed.m_civilTail.m_scaleEstimationMethod == 3
                         && parsed.m_civilTail.m_userSpecifiedScaleFactor == 2.75
                         && parsed.m_civilTail.m_enableSeaLevelCorrection
                         && parsed.m_civilTail.m_seaLevelElevation == 123.5
                         && parsed.m_civilTail.m_coordinateProjectionRadius == 456.75,
                     "GEODATA CIVIL values retain ODA order and remain distinct from main-body values");

            DRW_GeoData copied = parsed;
            DRW_GeoData assigned;
            assigned = parsed;
            t.expect(copied.m_civilTail.m_present
                         && copied.m_civilTail.m_referenceCoordinates
                             == parsed.m_civilTail.m_referenceCoordinates
                         && assigned.m_civilTail.m_present
                         && assigned.m_civilTail.m_coordinateProjectionRadius
                             == parsed.m_civilTail.m_coordinateProjectionRadius,
                     "GEODATA CIVIL values survive model copy and assignment");
            assigned.reset();
            t.expect(!assigned.m_civilTail.m_present
                         && assigned.m_civilTail.m_hasCivilData
                         && assigned.m_civilTail.m_scaleEstimationMethod == 1,
                     "GEODATA reset clears source-tail presence and restores canonical defaults");
        }
    }

    GeoDataFrame falseFlagFrame;
    const bool falseFlagBuilt = makeLiteralGeoDataFrame(
        DRW::AC1024, 2, true, true, false, false, falseFlagFrame);
    t.expect(falseFlagBuilt,
             "GEODATA false-first-bit diagnostic frame is locally generated");
    if (falseFlagBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(falseFlagFrame.bytes.data(), falseFlagFrame.bytes.size(),
                        &codec);
        GeoDataCodecProbe parsed;
        const bool read = parsed.parseDwg(DRW::AC1024, &input,
                                          falseFlagFrame.handleBits);
        t.expect(read && parsed.m_civilTail.m_present
                     && !parsed.m_civilTail.m_hasCivilData
                     && parsed.m_civilTail.m_coordinateProjectionRadius == 456.75,
                 "false CIVIL data bit does not suppress or shift the fixed tail");
    }

    GeoDataFrame truncatedFrame;
    const bool truncatedBuilt = makeLiteralGeoDataFrame(
        DRW::AC1024, 2, true, true, true, true, truncatedFrame);
    t.expect(truncatedBuilt, "GEODATA truncated-tail frame builds locally");
    if (truncatedBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer truncatedInput(truncatedFrame.bytes.data(),
                                 truncatedFrame.bytes.size(), &codec);
        GeoDataCodecProbe reused;
        const bool rejected = !reused.parseDwg(
            DRW::AC1024, &truncatedInput, truncatedFrame.handleBits);
        t.expect(rejected && reused.m_version == 0
                     && !reused.m_civilTail.m_present
                     && reused.m_points.empty() && reused.m_faces.empty(),
                 "truncated CIVIL tail fails without publishing partial GEODATA");

        GeoDataFrame retryFrame;
        const bool retryBuilt = makeLiteralGeoDataFrame(
            DRW::AC1024, 2, true, true, true, false, retryFrame);
        DRW_TextCodec retryCodec;
        retryCodec.setVersion(DRW::AC1024, false);
        dwgBuffer retryInput(retryFrame.bytes.data(), retryFrame.bytes.size(),
                             &retryCodec);
        const bool retried = retryBuilt && reused.parseDwg(
            DRW::AC1024, &retryInput, retryFrame.handleBits);
        t.expect(retried && reused.m_civilTail.m_present
                     && reused.m_civilTail.m_coordinateProjectionRadius == 456.75,
                 "the same GEODATA parser instance succeeds after a rejected truncated frame");
    }
}

void testGeoDataCivilTailWriterVectors(TestContext& t) {
    struct Case {
        DRW::Version targetVersion;
        std::int32_t objectVersion;
        bool includeMesh;
        bool includeCivilTail;
    };
    const std::array<Case, 7> cases{{
        {DRW::AC1021, 1, false, true},
        {DRW::AC1024, 1, true, true},
        {DRW::AC1024, 2, true, true},
        {DRW::AC1027, 1, false, false},
        {DRW::AC1027, 2, false, false},
        {DRW::AC1027, 3, true, false},
        {DRW::AC1032, 2, true, false}}};

    for (const Case& item : cases) {
        GeoDataCodecProbe object;
        object.handle = 0xA100u;
        object.parentHandle = 0xA200u;
        object.setDwgCommonObjectState(0, 1, false);
        object.m_version = item.objectVersion;
        object.m_hostBlockHandle = 0xA300u;
        object.m_coordinatesType = 2;
        object.m_designPoint = DRW_Coord{101.25, 202.5, 303.75};
        object.m_referencePoint = DRW_Coord{10.5, 20.25, 30.75};
        object.m_upDirection = DRW_Coord{0.0, 0.0, 1.0};
        object.m_northDirection = DRW_Coord{0.25, 0.75, 0.0};
        object.m_horizontalUnitScale = 1.125;
        object.m_horizontalUnits = 4;
        object.m_verticalUnitScale = 2.25;
        object.m_verticalUnits = 7;
        object.m_scaleEstimationMethod = item.objectVersion == 1 ? 1 : 2;
        object.m_userSpecifiedScaleFactor = 1.75;
        object.m_enableSeaLevelCorrection = true;
        object.m_seaLevelElevation = 8.5;
        object.m_coordinateProjectionRadius = 16.25;
        object.m_coordinateSystemDefinition = "LOCAL_COORD_SYS";
        object.m_geoRssTag = "LOCAL_GEO_TAG";
        object.m_observationFromTag = "FROM_TAG";
        object.m_observationToTag = "TO_TAG";
        object.m_observationCoverageTag = "COVERAGE_TAG";
        if (item.includeCivilTail)
            setLiteralGeoCivilTail(object);
        if (item.includeMesh) {
            object.m_points.push_back({DRW_Coord{1.5, 2.5, 0.0},
                                       DRW_Coord{3.5, 4.5, 0.0}});
            object.m_faces.push_back({0, 1, 2});
        }

        dwgBufferW actualBody;
        dwgBufferW actualStrings;
        dwgBufferW actualHandles;
        const bool encoded = object.encodeDwg(
            item.targetVersion, &actualBody, &actualStrings, &actualHandles);
        GeoDataCodecProbe noTailObject = object;
        noTailObject.m_civilTail = DRW_GeoCivilTail{};
        dwgBufferW noTailBody;
        dwgBufferW noTailStrings;
        dwgBufferW noTailHandles;
        const bool baselineEncoded = noTailObject.encodeDwg(
            DRW::AC1032, &noTailBody, &noTailStrings, &noTailHandles);
        dwgBufferW expectedTail;
        appendLiteralGeoCivilTail(expectedTail, true, false);
        t.expect(encoded && baselineEncoded,
                 "GEODATA writer encodes tail and no-tail target controls");
        const bool bodyMatches = item.includeCivilTail
            ? actualBody.bitCount()
                  == noTailBody.bitCount() + expectedTail.bitCount()
                && equalBitRange(actualBody, 0, noTailBody, 0,
                                 noTailBody.bitCount())
                && equalBitRange(actualBody, noTailBody.bitCount(),
                                 expectedTail, 0, expectedTail.bitCount())
            : actualBody.bitCount() == noTailBody.bitCount()
                && equalBitRange(actualBody, 0, noTailBody, 0,
                                 noTailBody.bitCount());
        t.expect(encoded && baselineEncoded && bodyMatches,
                 item.includeCivilTail
                     ? "GEODATA AC1021/AC1024 writer appends the exact literal ODA tail after mesh data"
                     : "GEODATA AC1027/AC1032 writer emits no CIVIL tail");
        t.expect(actualStrings.data() == noTailStrings.data()
                     && actualStrings.bitCount() == noTailStrings.bitCount()
                     && actualHandles.data() == noTailHandles.data()
                     && actualHandles.bitCount() == noTailHandles.bitCount(),
                 "GEODATA CIVIL tail does not shift detached strings or deferred handles");
    }

    GeoDataCodecProbe invalid;
    invalid.m_version = 2;
    invalid.m_hostBlockHandle = 0xA300u;
    invalid.setDwgCommonObjectState(0, 1, false);
    setLiteralGeoCivilTail(invalid, false);
    dwgBufferW body;
    dwgBufferW strings;
    dwgBufferW handles;
    body.putRawChar8(0xA5u);
    strings.putRawChar8(0x5Au);
    handles.putRawChar8(0xC3u);
    const auto bodyBefore = body.data();
    const auto stringsBefore = strings.data();
    const auto handlesBefore = handles.data();
    const bool rejectedFalseFlag = !invalid.encodeDwg(
        DRW::AC1024, &body, &strings, &handles);
    t.expect(rejectedFalseFlag && body.data() == bodyBefore
                 && strings.data() == stringsBefore
                 && handles.data() == handlesBefore
                 && !invalid.m_civilTail.m_hasCivilData,
             "GEODATA writer rejects noncanonical false tail flag transactionally");

    invalid.m_civilTail.m_hasCivilData = true;
    invalid.m_civilTail.m_northDirectionDegrees =
        std::numeric_limits<double>::quiet_NaN();
    const bool rejectedNonFinite = !invalid.encodeDwg(
        DRW::AC1024, &body, &strings, &handles);
    t.expect(rejectedNonFinite && body.data() == bodyBefore
                 && strings.data() == stringsBefore
                 && handles.data() == handlesBefore
                 && std::isnan(invalid.m_civilTail.m_northDirectionDegrees),
             "GEODATA writer rejects non-finite tail fields before touching output buffers");

    invalid.m_civilTail.m_northDirectionDegrees = 0.0;
    invalid.m_civilTail.m_reservedLongs[0] = 1;
    const bool rejectedReserved = !invalid.encodeDwg(
        DRW::AC1024, &body, &strings, &handles);
    invalid.m_civilTail.m_reservedLongs[0] = 0;
    invalid.m_civilTail.m_scaleEstimationMethod = 0;
    const bool rejectedScaleMethod = !invalid.encodeDwg(
        DRW::AC1024, &body, &strings, &handles);
    t.expect(rejectedReserved && rejectedScaleMethod
                 && body.data() == bodyBefore
                 && strings.data() == stringsBefore
                 && handles.data() == handlesBefore,
             "GEODATA writer rejects noncanonical reserved values and scale enums transactionally");

    body.reset();
    strings.reset();
    handles.reset();
    body.putRawChar8(0xA5u);
    strings.putRawChar8(0x5Au);
    handles.putRawChar8(0xC3u);
    const auto downgradeBodyBefore = body.data();
    const auto downgradeStringsBefore = strings.data();
    const auto downgradeHandlesBefore = handles.data();
    const bool rejectedDowngrade = !invalid.encodeDwg(
        DRW::AC1027, &body, &strings, &handles);
    t.expect(rejectedDowngrade && body.data() == downgradeBodyBefore
                 && strings.data() == downgradeStringsBefore
                 && handles.data() == downgradeHandlesBefore,
             "GEODATA no-tail downgrade refuses a retained CIVIL tail transactionally");

    invalid.m_civilTail = DRW_GeoCivilTail{};
    t.expect(invalid.encodeDwg(DRW::AC1027, &body, &strings, &handles),
             "GEODATA no-tail target accepts an object with no retained CIVIL data");

    GeoDataCodecProbe populatedWithoutPresence = invalid;
    populatedWithoutPresence.m_civilTail.m_referenceCoordinates[0] = 11.25;
    dwgBufferW unmarkedBody;
    dwgBufferW unmarkedStrings;
    dwgBufferW unmarkedHandles;
    unmarkedBody.putRawChar8(0xA5u);
    unmarkedStrings.putRawChar8(0x5Au);
    unmarkedHandles.putRawChar8(0xC3u);
    const auto unmarkedBodyBefore = unmarkedBody.data();
    const auto unmarkedStringsBefore = unmarkedStrings.data();
    const auto unmarkedHandlesBefore = unmarkedHandles.data();
    const bool rejectedUnmarkedData = !populatedWithoutPresence.encodeDwg(
        DRW::AC1027, &unmarkedBody, &unmarkedStrings, &unmarkedHandles);
    t.expect(rejectedUnmarkedData
                 && unmarkedBody.data() == unmarkedBodyBefore
                 && unmarkedStrings.data() == unmarkedStringsBefore
                 && unmarkedHandles.data() == unmarkedHandlesBefore,
             "GEODATA no-tail downgrade rejects populated tail fields even without a presence marker");
}

void testGeoDataDwgScaleMethodDomain(TestContext& t) {
    for (const std::int32_t objectVersion : {2, 3}) {
        for (const std::int32_t invalidValue : {-1, 0, 5}) {
            GeoDataCodecProbe geoData;
            geoData.handle = 0xA100u;
            geoData.parentHandle = 0xA200u;
            geoData.setDwgCommonObjectState(0, 1, false);
            geoData.m_version = objectVersion;
            geoData.m_hostBlockHandle = 0xA300u;
            geoData.m_scaleEstimationMethod = invalidValue;

            dwgBufferW body;
            dwgBufferW strings;
            dwgBufferW handles;
            body.putRawChar8(0xA5u);
            strings.putRawChar8(0x5Au);
            handles.putRawChar8(0xC3u);
            const auto bodyBefore = body.data();
            const auto stringsBefore = strings.data();
            const auto handlesBefore = handles.data();
            const bool rejected = !geoData.encodeDwg(
                    DRW::AC1027, &body, &strings, &handles)
                && body.data() == bodyBefore
                && strings.data() == stringsBefore
                && handles.data() == handlesBefore;

            geoData.m_scaleEstimationMethod = invalidValue < 1 ? 1 : 4;
            const bool retried = geoData.encodeDwg(
                DRW::AC1027, &body, &strings, &handles);
            t.expect(rejected && retried,
                     "DWG GEODATA v2/v3 rejects invalid scale methods without buffer mutation and retries at a valid endpoint");
        }
    }
}

void testGeoDataDwgUnitDomain(TestContext& t) {
    for (const std::int32_t objectVersion : {2, 3}) {
        for (const bool horizontal : {false, true}) {
            for (const std::int32_t invalidValue : {-1, 25}) {
                GeoDataCodecProbe geoData;
                geoData.handle = 0xA110u;
                geoData.parentHandle = 0xA200u;
                geoData.setDwgCommonObjectState(0, 1, false);
                geoData.m_version = objectVersion;
                geoData.m_hostBlockHandle = 0xA300u;
                geoData.m_horizontalUnits = horizontal ? invalidValue : 6;
                geoData.m_verticalUnits = horizontal ? 6 : invalidValue;

                dwgBufferW body;
                dwgBufferW strings;
                dwgBufferW handles;
                body.putRawChar8(0xA5u);
                strings.putRawChar8(0x5Au);
                handles.putRawChar8(0xC3u);
                const auto bodyBefore = body.data();
                const auto stringsBefore = strings.data();
                const auto handlesBefore = handles.data();
                const bool rejected = !geoData.encodeDwg(
                        DRW::AC1027, &body, &strings, &handles)
                    && body.data() == bodyBefore
                    && strings.data() == stringsBefore
                    && handles.data() == handlesBefore;

                if (horizontal)
                    geoData.m_horizontalUnits = invalidValue < 0 ? 0 : 24;
                else
                    geoData.m_verticalUnits = invalidValue < 0 ? 0 : 24;
                const bool retried = geoData.encodeDwg(
                    DRW::AC1027, &body, &strings, &handles);
                t.expect(rejected && retried,
                         "DWG GEODATA v2/v3 rejects out-of-domain UnitsValue without buffer mutation and retries at a valid endpoint");
            }
        }
    }

    DRW_Header header;
    dwgWriter27 writer(nullptr, &header);
    DRW_GeoData geoData;
    geoData.handle = 0xA120u;
    geoData.parentHandle = 0xA200u;
    geoData.m_version = 2;
    geoData.m_hostBlockHandle = 0xA300u;
    geoData.m_horizontalUnits = 25;
    const bool rejected = !writer.writeGeoData(geoData)
        && geoData.handle == 0xA120u;
    geoData.m_horizontalUnits = 0;
    const bool retried = writer.writeGeoData(geoData);
    t.expect(rejected && retried,
             "DWG writer rejects invalid GEODATA units before identity staging and retries on the same writer");
}

void testGeoDataDwgCoordinateTypeDomain(TestContext& t) {
    for (const std::int32_t invalidValue : {-1, 4}) {
        GeoDataCodecProbe geoData;
        geoData.handle = 0xA120u;
        geoData.parentHandle = 0xA200u;
        geoData.setDwgCommonObjectState(0, 1, false);
        geoData.m_version = 2;
        geoData.m_hostBlockHandle = 0xA300u;
        geoData.m_coordinatesType = invalidValue;

        dwgBufferW body;
        dwgBufferW strings;
        dwgBufferW handles;
        body.putRawChar8(0xA5u);
        strings.putRawChar8(0x5Au);
        handles.putRawChar8(0xC3u);
        const auto bodyBefore = body.data();
        const auto stringsBefore = strings.data();
        const auto handlesBefore = handles.data();
        const bool rejected = !geoData.encodeDwg(
                DRW::AC1027, &body, &strings, &handles)
            && body.data() == bodyBefore
            && strings.data() == stringsBefore
            && handles.data() == handlesBefore;

        geoData.m_coordinatesType = invalidValue < 0 ? 0 : 3;
        const bool retried = geoData.encodeDwg(
            DRW::AC1027, &body, &strings, &handles);
        t.expect(rejected && retried,
                 "DWG GEODATA rejects out-of-domain coordinate types without buffer mutation and retries at a valid endpoint");
    }
}

void testOptionalStreamFallbacks(TestContext& t) {
    for (DRW::Version version : kVersions) {
        PlotSettingsEncodeProbe plotSettings;
        populatePlotSettings(plotSettings);
        dwgBufferW plotBody;
        dwgBufferW plotStrings;
        dwgBufferW plotHandles;
        t.expect(plotSettings.encodeDwg(
                     version, &plotBody, &plotStrings, &plotHandles),
                 "PLOTSETTINGS encodes with separate streams");

        PlotSettingsEncodeProbe plotFallback;
        populatePlotSettings(plotFallback);
        dwgBufferW plotFallbackBody;
        t.expect(plotFallback.encodeDwg(
                     version, &plotFallbackBody, nullptr, nullptr),
                 "PLOTSETTINGS accepts both optional streams as null");
        t.expect(!plotFallbackBody.data().empty()
                     && plotFallback.handle == plotSettings.handle,
                 "PLOTSETTINGS null-stream fallback emits without mutation");

        PlotSettingsEncodeProbe plotMixed;
        populatePlotSettings(plotMixed);
        dwgBufferW plotMixedBody;
        dwgBufferW plotMixedStrings;
        t.expect(plotMixed.encodeDwg(
                     version, &plotMixedBody, &plotMixedStrings, nullptr),
                 "PLOTSETTINGS accepts a null handle stream");
        t.expect(!plotMixedBody.data().empty()
                     && (version > DRW::AC1018
                         ? !plotMixedStrings.data().empty()
                         : plotMixedStrings.data().empty()),
                 "PLOTSETTINGS null handle stream follows version partition");

        LayoutEncodeProbe layout;
        layout.name = "FALLBACK_LAYOUT";
        layout.pageSetupName = "FALLBACK_PAGE";
        layout.printerConfig = "FALLBACK_PRINTER";
        layout.paperSize = "A4";
        layout.paperWidth = 210.0;
        layout.paperHeight = 297.0;
        layout.ucsXAxis = DRW_Coord(1.0, 0.0, 0.0);
        layout.ucsYAxis = DRW_Coord(0.0, 1.0, 0.0);
        layout.viewportCount = 0;
        dwgBufferW layoutBody;
        t.expect(layout.encodeDwg(version, &layoutBody, nullptr, nullptr),
                 "LAYOUT accepts both optional streams as null");
        t.expect(!layoutBody.data().empty(),
                 "LAYOUT null-stream fallback emits a body");
    }
}

void testDwgEedSizeBoundaries(TestContext& t) {
    struct BoundaryCase {
        std::size_t encodedBytes;
        std::size_t fullItemCount;
        std::vector<std::size_t> suffixCharacterCounts;
        std::vector<std::uint16_t> chunkByteCounts;
        std::vector<std::size_t> chunkItemCounts;
    };
    const std::vector<BoundaryCase> cases{
        {32767u, 128u, {62u}, {32767u}, {129u}},
        {32768u, 128u, {30u, 31u}, {32768u}, {130u}},
        {65535u, 256u, {126u}, {65535u}, {257u}},
        {65536u, 256u, {62u, 63u}, {65407u, 129u}, {257u, 1u}}};
    constexpr std::uint32_t appHandle = 0x42u;
    constexpr std::uint32_t followingFieldSentinel = 0x13579BDFu;

    for (const BoundaryCase& testCase : cases) {
        std::vector<std::size_t> characterCounts(
            testCase.fullItemCount, 126u);
        characterCounts.insert(characterCounts.end(),
                               testCase.suffixCharacterCounts.begin(),
                               testCase.suffixCharacterCounts.end());
        std::vector<std::string> expectedValues;
        expectedValues.reserve(characterCounts.size());
        std::size_t expectedEncodedBytes = 0;
        for (std::size_t index = 0; index < characterCounts.size(); ++index) {
            const std::size_t characterCount = characterCounts[index];
            expectedEncodedBytes += 3u + 2u * characterCount;
            const char itemMarker = static_cast<char>('A' + index % 26u);
            expectedValues.emplace_back(characterCount, itemMarker);
        }
        t.expect(expectedEncodedBytes == testCase.encodedBytes,
                 "generated DWG EED string items hit the exact requested byte boundary");

        std::vector<std::unique_ptr<DRW_Variant>> ownedValues;
        std::vector<DRW_Variant*> values;
        ownedValues.reserve(characterCounts.size() + 1u);
        values.reserve(characterCounts.size() + 1u);
        const auto append = [&ownedValues, &values](int code,
                                                    std::string value) {
            ownedValues.push_back(std::make_unique<DRW_Variant>(
                code, std::move(value)));
            values.push_back(ownedValues.back().get());
        };
        append(1001, "EED_BOUNDARY_APP");
        for (const std::string& value : expectedValues)
            append(1000, value);
        const std::vector<DRW_Entity::PendingHandleRef> appIdRefs{
            {0u, appHandle, 0u, false}};
        const std::vector<DRW_Entity::PendingHandleRef> layerRefs;

        dwgBufferW encoded;
        const bool writeOk = DRW_Entity::encodeDwgEed(
            DRW::AC1021, values, appIdRefs, layerRefs, 30u, encoded);
        t.expect(writeOk,
                 "DWG EED writer accepts exact per-APPID length boundary");
        if (!writeOk)
            continue;
        encoded.putBitLong(static_cast<std::int32_t>(followingFieldSentinel));
        std::vector<std::uint8_t> bytes = encoded.data();

        // Independently walk the physical EED envelope and skip each bounded
        // payload. This records actual unsigned BS lengths and proves the
        // following common-field sentinel starts at the exact next bit.
        dwgBuffer wire(bytes.data(), bytes.size());
        std::vector<std::uint16_t> wireChunkByteCounts;
        bool sawTerminator = false;
        bool appHandlesMatch = true;
        while (wire.isGood()) {
            const std::uint16_t chunkBytes = wire.getBitShort();
            if (!wire.isGood())
                break;
            if (chunkBytes == 0u) {
                sawTerminator = true;
                break;
            }
            const dwgHandle decodedAppHandle = wire.getHandle();
            appHandlesMatch = appHandlesMatch && wire.isGood()
                && decodedAppHandle.code == 5u
                && decodedAppHandle.ref == appHandle;
            wireChunkByteCounts.push_back(chunkBytes);
            for (std::uint32_t byte = 0; byte < chunkBytes; ++byte)
                (void)wire.getRawChar8();
        }
        const std::int32_t rawFollowingField = wire.getBitLong();
        t.expect(sawTerminator && wire.isGood() && appHandlesMatch
                     && wireChunkByteCounts == testCase.chunkByteCounts
                     && static_cast<std::uint32_t>(rawFollowingField)
                         == followingFieldSentinel,
                 "DWG EED wire lengths are unsigned, item-bounded, and preserve the following field");

        // The production EED reader is a structural cross-check only; it is
        // not an independent producer or native acceptance oracle.
        dwgBuffer decoded(bytes.data(), bytes.size());
        std::vector<DwgEedChunk> chunks;
        const bool readOk = readDwgEed(DRW::AC1021, decoded, chunks);
        const std::int32_t decodedFollowingField = decoded.getBitLong();
        bool decodedValuesMatch = readOk
            && chunks.size() == testCase.chunkItemCounts.size();
        std::size_t expectedIndex = 0;
        for (std::size_t chunkIndex = 0; chunkIndex < chunks.size();
             ++chunkIndex) {
            const DwgEedChunk& chunk = chunks[chunkIndex];
            decodedValuesMatch = decodedValuesMatch
                && chunk.appHandle == appHandle
                && chunk.items.size() == testCase.chunkItemCounts[chunkIndex];
            for (const DRW_Variant& item : chunk.items) {
                if (expectedIndex >= characterCounts.size()) {
                    decodedValuesMatch = false;
                    continue;
                }
                decodedValuesMatch = decodedValuesMatch
                    && item.code() == 1000
                    && item.type() == DRW_Variant::STRING
                    && item.c_str() == expectedValues[expectedIndex];
                ++expectedIndex;
            }
        }
        t.expect(readOk && decoded.isGood()
                     && static_cast<std::uint32_t>(decodedFollowingField)
                         == followingFieldSentinel
                     && decodedValuesMatch
                     && expectedIndex == characterCounts.size(),
                 "DWG EED parser preserves every item and the post-EED cursor at the size boundary");
    }

    // The exact 32,768-byte APPID payload is the peer-reported signed-short
    // boundary. Exercise it under both EED string encodings and the relevant
    // writer/reader versions, measuring string bytes with the same version
    // partition as the production text-area encoder.
    const std::array<DRW::Version, 4> boundaryVersions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021, DRW::AC1032}};
    for (const DRW::Version version : boundaryVersions) {
        std::vector<std::size_t> characterCounts;
        if (version <= DRW::AC1018) {
            characterCounts.assign(128u, 251u);
            characterCounts.push_back(124u);
        } else {
            characterCounts.assign(128u, 126u);
            characterCounts.push_back(30u);
            characterCounts.push_back(31u);
        }

        dwgBufferW textEncoder;
        std::vector<std::string> expectedValues;
        expectedValues.reserve(characterCounts.size());
        std::size_t measuredEncodedBytes = 0;
        for (std::size_t index = 0; index < characterCounts.size(); ++index) {
            const std::string value(
                characterCounts[index],
                static_cast<char>('A' + index % 26u));
            const std::string encodedText = textEncoder.encodeTextAreaString(
                value, version > DRW::AC1018);
            measuredEncodedBytes += (version > DRW::AC1018 ? 3u : 4u)
                + encodedText.size();
            expectedValues.push_back(value);
        }
        t.expect(measuredEncodedBytes == 32768u,
                 "version-specific generated EED items measure exactly 32,768 encoded bytes");

        std::vector<std::unique_ptr<DRW_Variant>> ownedValues;
        std::vector<DRW_Variant*> values;
        ownedValues.reserve(expectedValues.size() + 1u);
        values.reserve(expectedValues.size() + 1u);
        const auto append = [&ownedValues, &values](int code,
                                                    std::string value) {
            ownedValues.push_back(std::make_unique<DRW_Variant>(
                code, std::move(value)));
            values.push_back(ownedValues.back().get());
        };
        append(1001, "EED_BOUNDARY_APP");
        for (const std::string& value : expectedValues)
            append(1000, value);
        const std::vector<DRW_Entity::PendingHandleRef> appIdRefs{
            {0u, appHandle, 0u, false}};
        const std::vector<DRW_Entity::PendingHandleRef> layerRefs;
        dwgBufferW encoded;
        const bool writeOk = DRW_Entity::encodeDwgEed(
            version, values, appIdRefs, layerRefs, 30u, encoded);
        t.expect(writeOk,
                 "DWG EED writer accepts the 32,768-byte boundary for each selected version");
        if (!writeOk)
            continue;
        encoded.putBitLong(static_cast<std::int32_t>(followingFieldSentinel));
        const std::vector<std::uint8_t> bytes = encoded.data();

        dwgBuffer wire(bytes.data(), bytes.size());
        const std::uint16_t chunkBytes = wire.getBitShort();
        const dwgHandle decodedAppHandle = wire.getHandle();
        for (std::uint32_t byte = 0; byte < chunkBytes; ++byte)
            (void)wire.getRawChar8();
        const std::uint16_t terminator = wire.getBitShort();
        const std::int32_t wireSentinel = wire.getBitLong();
        t.expect(wire.isGood() && chunkBytes == 32768u
                     && decodedAppHandle.code == 5u
                     && decodedAppHandle.ref == appHandle
                     && terminator == 0u
                     && static_cast<std::uint32_t>(wireSentinel)
                         == followingFieldSentinel,
                 "32,768-byte EED chunk is unsigned and preserves the following field");

        dwgBuffer decoded(bytes.data(), bytes.size());
        std::vector<DwgEedChunk> chunks;
        const bool readOk = readDwgEed(version, decoded, chunks);
        const std::int32_t decodedSentinel = decoded.getBitLong();
        bool valuesMatch = readOk && chunks.size() == 1u
            && chunks.front().appHandle == appHandle
            && chunks.front().items.size() == expectedValues.size();
        if (valuesMatch) {
            for (std::size_t index = 0; index < expectedValues.size(); ++index) {
                const DRW_Variant& item = chunks.front().items[index];
                valuesMatch = valuesMatch && item.code() == 1000
                    && item.type() == DRW_Variant::STRING
                    && item.c_str() == expectedValues[index];
            }
        }
        t.expect(readOk && decoded.isGood() && valuesMatch
                     && static_cast<std::uint32_t>(decodedSentinel)
                         == followingFieldSentinel,
                 "version-specific EED reader preserves all items and the post-envelope cursor");
    }

    // An indivisible string item larger than BS cannot be split. It must fail
    // before publishing any EED bytes, after which the same output buffer can
    // be reused for corrected data.
    const auto makeRetryValues = [](std::string largeValue) {
        std::vector<std::unique_ptr<DRW_Variant>> owned;
        std::vector<DRW_Variant*> raw;
        auto add = [&owned, &raw](int code, std::string value) {
            owned.push_back(std::make_unique<DRW_Variant>(
                code, std::move(value)));
            raw.push_back(owned.back().get());
        };
        add(1001, "EED_BOUNDARY_APP");
        add(1000, "kept-before-rejection");
        add(1000, std::move(largeValue));
        return std::make_pair(std::move(owned), std::move(raw));
    };
    auto invalid = makeRetryValues(std::string(32767u, 'z'));
    const std::vector<DRW_Entity::PendingHandleRef> retryAppIdRefs{
        {0u, appHandle, 0u, false}};
    const std::vector<DRW_Entity::PendingHandleRef> retryLayerRefs;
    dwgBufferW retryOutput;
    const bool oversizedRejected = !DRW_Entity::encodeDwgEed(
        DRW::AC1021, invalid.second, retryAppIdRefs, retryLayerRefs, 30u,
        retryOutput);
    const bool noPartialBytes = retryOutput.data().empty()
        && retryOutput.isGood();
    auto corrected = makeRetryValues("fixed");
    const bool retrySucceeded = DRW_Entity::encodeDwgEed(
        DRW::AC1021, corrected.second, retryAppIdRefs, retryLayerRefs, 30u,
        retryOutput);
    if (retrySucceeded)
        retryOutput.putBitLong(static_cast<std::int32_t>(followingFieldSentinel));
    std::vector<std::uint8_t> retryBytes = retryOutput.data();
    dwgBuffer retryRead(retryBytes.data(), retryBytes.size());
    std::vector<DwgEedChunk> retryChunks;
    const bool retryReadOk = retrySucceeded
        && readDwgEed(DRW::AC1021, retryRead, retryChunks);
    const std::int32_t retrySentinel = retryRead.getBitLong();
    const bool retryValuesMatch = retryChunks.size() == 1u
        && retryChunks.front().appHandle == appHandle
        && retryChunks.front().items.size() == 2u
        && retryChunks.front().items[0].c_str()
            == std::string("kept-before-rejection")
        && retryChunks.front().items[1].c_str() == std::string("fixed");
    t.expect(oversizedRejected && noPartialBytes && retryReadOk
                 && retryRead.isGood()
                 && static_cast<std::uint32_t>(retrySentinel)
                     == followingFieldSentinel
                 && retryValuesMatch,
             "DWG EED refuses an indivisible overlong item atomically and retries on the same writer buffer");
}

void testLtypeTextAreaVectors(TestContext& t) {
    std::vector<DRW::Version> versions = kVersions;
    versions.push_back(DRW::AC1012); // Direct bodies only, not writer targets.
    versions.push_back(DRW::AC1014);
    for (const DRW::Version version : versions) {
        const bool unicode = version >= DRW::AC1021;
        const std::size_t maximum = version <= DRW::AC1014 ? 254u : 255u;
        const std::string suffix = " version " + std::to_string(version);
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        codec.setCodePage("ANSI_1252", false);
        const auto accept = [&](const std::vector<std::string>& texts,
                                const std::vector<std::vector<std::uint8_t>>& expected,
                                const char* label) {
            const DRW_LType object = ltype_area_test::make(texts);
            DRW_LType copied(object);
            dwgBufferW body(&codec), strings(&codec), handles(&codec);
            const bool encoded = copied.encodeDwg(version, &body, &strings, &handles);
            t.expect(encoded && body.isGood() && strings.isGood() && handles.isGood(),
                     std::string(label) + " encodes" + suffix);
            t.expect(encoded && ltype_area_test::matches(
                         ltype_area_test::inspect(version, body.data()), version, expected),
                     std::string(label) + " literal offsets/area" + suffix);
            const auto wire = ltype_area_test::inspect(version, body.data());
            t.expect(wire.valid
                         && wire.flags == std::vector<std::uint16_t>(texts.size(), 2u),
                     std::string(label)
                         + " preserves the DWG/DXF embedded-text bit 2"
                         + suffix);
            for (std::size_t i = 0; i < texts.size(); ++i)
                t.expect(copied.segments[i].text == texts[i]
                             && object.segments[i].text == texts[i],
                         "LTYPE encode preserves source/copy text" + suffix);
        };
        const auto acceptAscii = [&](const std::vector<std::string>& texts,
                                     const char* label) {
            std::vector<std::vector<std::uint8_t>> expected;
            for (const auto& text : texts)
                expected.push_back(ltype_area_test::asciiBytes(text, unicode));
            accept(texts, expected, label);
        };
        const auto reject = [&](const std::vector<std::string>& texts,
                                 const char* label) {
            DRW_LType object = ltype_area_test::make(texts);
            object.handle = 0xB100u;
            dwgBufferW body(&codec), strings(&codec), handles(&codec);
            body.putBit(1);
            strings.putRawChar8(0x5Au);
            handles.putRawChar8(0xC3u);
            const auto bodyBefore = body.data();
            const auto stringsBefore = strings.data();
            const auto handlesBefore = handles.data();
            const auto bodyBitsBefore = body.bitCount();
            const auto stringsBitsBefore = strings.bitCount();
            const auto handlesBitsBefore = handles.bitCount();
            t.expect(!object.encodeDwg(version, &body, &strings, &handles),
                     std::string(label) + " rejects" + suffix);
            t.expect(body.data() == bodyBefore && strings.data() == stringsBefore
                         && handles.data() == handlesBefore
                         && body.bitCount() == bodyBitsBefore
                         && strings.bitCount() == stringsBitsBefore
                         && handles.bitCount() == handlesBitsBefore
                         && body.isGood() && strings.isGood() && handles.isGood(),
                     std::string(label) + " preserves all destination buffers" + suffix);
            t.expect(object.handle == 0xB100u && object.segments.size() == texts.size(),
                     "LTYPE failed text preflight preserves caller identity" + suffix);
            for (std::size_t i = 0; i < texts.size(); ++i)
                t.expect(object.segments[i].text == texts[i],
                         "LTYPE failed text preflight preserves caller text" + suffix);
            t.expect(!object.encodeDwg(version, &body, &body, &body)
                         && body.data() == bodyBefore
                         && body.bitCount() == bodyBitsBefore && body.isGood(),
                     "LTYPE rejection preserves aliased optional streams" + suffix);
            object = ltype_area_test::make({"retry"});
            t.expect(object.encodeDwg(version, &body, &strings, &handles),
                     "LTYPE corrected retry can reuse the same buffers" + suffix);
        };

        acceptAscii({"A", ""}, "A followed by empty LTYPE text");
        acceptAscii({"", "B"}, "empty followed by B LTYPE text");
        acceptAscii({"", "", ""}, "repeated empty LTYPE text");
        acceptAscii({std::string(maximum, 'B')}, "single exact-capacity LTYPE text");
        acceptAscii({"A", std::string(maximum - 2u, 'B')},
                    "cumulative exact-capacity LTYPE text");
        reject({std::string(maximum + 1u, 'B')}, "single overflowing LTYPE text");
        reject({std::string(maximum, 'B'), ""}, "empty terminator after a full LTYPE area");
        reject({std::string(4096, 'B')}, "bounded temporary LTYPE conversion");
        reject({"A", std::string(maximum - 1u, 'B')},
               "cumulative overflowing LTYPE text");
        reject({std::string("A\0B", 3u)}, "embedded NUL LTYPE text");

        std::string euros;
        for (std::size_t i = 0; i < maximum; ++i)
            euros += u8"\u20ac";
        std::vector<std::uint8_t> encodedEuros;
        for (std::size_t i = 0; i < maximum; ++i) {
            encodedEuros.push_back(unicode ? 0xACu : 0x80u);
            if (unicode)
                encodedEuros.push_back(0x20u);
        }
        accept({euros}, {encodedEuros}, "target-encoded Euro byte boundary");
        reject({euros + u8"\u20ac"}, "target-encoded Euro overflow");
        if (unicode) {
            accept({u8"\U00010000"}, {{0x00u, 0xD8u, 0x00u, 0xDCu}},
                   "supplementary non-NUL UTF16 code units");
            std::string supplementary;
            std::vector<std::uint8_t> units;
            for (unsigned i = 0; i < 127u; ++i) {
                supplementary += u8"\U0001f600";
                units.insert(units.end(), {0x3Du, 0xD8u, 0x00u, 0xDEu});
            }
            accept({supplementary}, {units}, "supplementary UTF16 boundary");
            reject({supplementary + u8"\U0001f600"}, "supplementary UTF16 overflow");
        } else {
            // Existing pre-Unicode codepage fallback, not exact semantic
            // preservation of the unrepresentable supplementary character.
            accept({u8"\U0001f600"}, {{static_cast<std::uint8_t>('?')}},
                   "legacy supplementary fallback bytes remain explicit");
        }

        DRW_LType simple;
        simple.name = "SIMPLE_AREA_CONTROL";
        simple.size = 1;
        simple.length = 2;
        simple.path = {2};
        dwgBufferW simpleBody(&codec), simpleStrings(&codec),
            simpleHandles(&codec);
        t.expect(simple.encodeDwg(version, &simpleBody, &simpleStrings,
                                  &simpleHandles),
                 "simple LTYPE area control still encodes" + suffix);
        const auto simpleWire =
            ltype_area_test::inspect(version, simpleBody.data());
        t.expect(simpleWire.valid &&
                     simpleWire.offsets == std::vector<std::uint16_t>{0} &&
                     (unicode ? simpleWire.bytes.empty()
                              : simpleWire.bytes.size() == 256u),
                 "simple LTYPE keeps its versioned fixed-area presence" +
                     suffix);
        DRW_LType shape = ltype_area_test::make({"unused text"});
        shape.segments[0].shapeFlags = 4;
        shape.segments[0].complexShapeCode = 17;
        dwgBufferW shapeBody(&codec), shapeStrings(&codec),
            shapeHandles(&codec);
        t.expect(
            shape.encodeDwg(version, &shapeBody, &shapeStrings, &shapeHandles),
            "shape-only LTYPE does not plan an unused text payload" + suffix);
        const auto wire = ltype_area_test::inspect(version, shapeBody.data());
        t.expect(wire.valid && wire.offsets == std::vector<std::uint16_t>{17} &&
                     wire.flags == std::vector<std::uint16_t>{4u} &&
                     (unicode ? wire.bytes.empty() : wire.bytes.size() == 256u),
                 "shape-only LTYPE preserves the DWG/DXF embedded-shape bit 4 "
                     "and preserves code/area presence" +
                     suffix);
    }
}
}
