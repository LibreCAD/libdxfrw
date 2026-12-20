namespace {
void testFieldObjectEncoderAllocationRollback(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1021;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    FieldFrame frame;
    const bool built = makeFieldFrame(false, false, frame);
    t.expect(built, "generated FIELD allocation profile builds");
    if (built) {
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload(),
                 "generated FIELD allocation profile parses");
        if (read && input.isGood() && parsed.hasCompleteDwgPayload()) {
            const auto encode = [](const FieldCodecProbe& value,
                                   dwgBufferW* body, dwgBufferW* strings,
                                   dwgBufferW* handles) {
                return value.encodeDwg(version, body, strings, handles);
            };
            const auto sweep = [&t, &codec, version](
                    const auto& source, const char* label, auto encodeValue) {
                dwgHandle seedHandle;
                seedHandle.code = DRW::DwgSoftPointer;
                seedHandle.size = 1u;
                seedHandle.ref = 0xAAu;
                seedHandle.ref64 = 0xAAu;
                dwgBufferW expectedBody(&codec), expectedStrings(&codec),
                    expectedHandles(&codec);
                expectedBody.putRawChar8(0x5Au);
                expectedStrings.putVariableText(version, "field-seed");
                expectedHandles.putHandle(seedHandle);
                auto clean = source;
                const bool expected = encodeValue(
                    clean, &expectedBody, &expectedStrings, &expectedHandles);
                unsigned failures = 0u;
                bool allRetries = true;
                bool exactFinal = false;
                for (long failAt = 0; failAt < 512; ++failAt) {
                    auto attempt = source;
                    dwgBufferW body(&codec), strings(&codec), handles(&codec);
                    body.putRawChar8(0x5Au);
                    strings.putVariableText(version, "field-seed");
                    handles.putHandle(seedHandle);
                    const auto bodyBefore = body.data();
                    const auto stringsBefore = strings.data();
                    const auto handlesBefore = handles.data();
                    const auto handleCountBefore =
                        handles.handleOccurrences().size();
                    const auto bodyBitsBefore = body.bitCount();
                    const auto stringBitsBefore = strings.bitCount();
                    const auto handleBitsBefore = handles.bitCount();
                    allocationFailureCountdown = failAt;
                    bool encoded = false;
                    bool threw = false;
                    try {
                        encoded = encodeValue(
                            attempt, &body, &strings, &handles);
                    } catch (const std::bad_alloc&) {
                        threw = true;
                    }
                    const long countdownAfter =
                        allocationFailureCountdown.exchange(-1);
                    if (countdownAfter >= 0) {
                        exactFinal = encoded && !threw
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
                    const bool rollback = !encoded && !threw
                        && body.data() == bodyBefore
                        && strings.data() == stringsBefore
                        && handles.data() == handlesBefore
                        && handles.handleOccurrences().size()
                            == handleCountBefore
                        && body.bitCount() == bodyBitsBefore
                        && strings.bitCount() == stringBitsBefore
                        && handles.bitCount() == handleBitsBefore;
                    const bool retry = encodeValue(
                            attempt, &body, &strings, &handles)
                        && body.data() == expectedBody.data()
                        && strings.data() == expectedStrings.data()
                        && handles.data() == expectedHandles.data()
                        && handles.handleOccurrences().size()
                            == expectedHandles.handleOccurrences().size()
                        && body.bitCount() == expectedBody.bitCount()
                        && strings.bitCount() == expectedStrings.bitCount()
                        && handles.bitCount() == expectedHandles.bitCount();
                    allRetries = allRetries && rollback && retry;
                    if (!rollback || !retry)
                        break;
                }
                t.expect(expected && failures > 0u && allRetries && exactFinal,
                         std::string(label)
                             + " writer rolls back allocation faults and retries exactly");
                std::cout << label << " allocation failures=" << failures
                          << " rollback/retry="
                          << (allRetries && exactFinal ? "PASS" : "FAIL")
                          << '\n';
            };
            sweep(parsed, "FIELD", encode);
        }
    }

    FieldListCodecProbe fieldList;
    fieldList.handle = 0xA101u;
    fieldList.parentHandle = 0xA200u;
    fieldList.setDwgCommonObjectState(0, 1, false);
    fieldList.m_unknown = 1;
    fieldList.m_fieldHandles = {0xA300u, DRW::NoHandle, 0xA400u};
    const auto sweepList = [&t, &codec](const FieldListCodecProbe& source) {
        const auto version = DRW::AC1021;
        dwgHandle seed;
        seed.code = DRW::DwgSoftPointer;
        seed.size = 1u;
        seed.ref = 0xAAu;
        seed.ref64 = 0xAAu;
        dwgBufferW expectedBody(&codec), expectedStrings(&codec),
            expectedHandles(&codec);
        expectedBody.putRawChar8(0x5Au);
        expectedStrings.putVariableText(version, "fieldlist-seed");
        expectedHandles.putHandle(seed);
        auto clean = source;
        const bool expected = clean.encodeDwg(
            version, &expectedBody, &expectedStrings, &expectedHandles);
        const auto expectedBodyBits = expectedBody.bitCount();
        const auto expectedStringBits = expectedStrings.bitCount();
        const auto expectedHandleBits = expectedHandles.bitCount();
        unsigned failures = 0u;
        bool exact = false;
        bool retries = true;
        for (long failAt = 0; failAt < 128; ++failAt) {
            auto attempt = source;
            dwgBufferW body(&codec), strings(&codec), handles(&codec);
            body.putRawChar8(0x5Au);
            strings.putVariableText(version, "fieldlist-seed");
            handles.putHandle(seed);
            const auto bodyBefore = body.data();
            const auto stringsBefore = strings.data();
            const auto handlesBefore = handles.data();
            const auto handleCountBefore = handles.handleOccurrences().size();
            const auto bodyBitsBefore = body.bitCount();
            const auto stringBitsBefore = strings.bitCount();
            const auto handleBitsBefore = handles.bitCount();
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
                exact = encoded && !threw && body.data() == expectedBody.data()
                    && strings.data() == expectedStrings.data()
                    && handles.data() == expectedHandles.data()
                    && handles.handleOccurrences().size()
                        == expectedHandles.handleOccurrences().size()
                    && body.bitCount() == expectedBodyBits
                    && strings.bitCount() == expectedStringBits
                    && handles.bitCount() == expectedHandleBits;
                break;
            }
            ++failures;
            const bool rollback = !encoded && !threw
                && body.data() == bodyBefore && strings.data() == stringsBefore
                && handles.data() == handlesBefore
                && handles.handleOccurrences().size() == handleCountBefore
                && body.bitCount() == bodyBitsBefore
                && strings.bitCount() == stringBitsBefore
                && handles.bitCount() == handleBitsBefore;
            const bool retry = attempt.encodeDwg(
                    version, &body, &strings, &handles)
                && body.data() == expectedBody.data()
                && strings.data() == expectedStrings.data()
                && handles.data() == expectedHandles.data()
                && body.bitCount() == expectedBodyBits
                && strings.bitCount() == expectedStringBits
                && handles.bitCount() == expectedHandleBits;
            retries = retries && rollback && retry;
            if (!rollback || !retry)
                break;
        }
        t.expect(expected && failures > 0u && exact && retries,
                 "FIELDLIST writer rolls back allocation faults and retries exactly");
        std::cout << "FIELDLIST allocation failures=" << failures
                  << " rollback/retry="
                  << (exact && retries ? "PASS" : "FAIL") << '\n';
    };
    sweepList(fieldList);
}

void testFieldUnit12DwgStringFraming(TestContext& t) {
    for (const auto version : {DRW::AC1015, DRW::AC1018}) {
        for (const bool zeroSize : {false, true}) {
            std::vector<std::uint8_t> clean, extra;
            const bool built = makeLegacyFieldFrame(version, zeroSize, false, clean)
                && makeLegacyFieldFrame(version, zeroSize, true, extra);
            t.expect(built && !clean.empty(), "legacy FIELD control frames build");
            if (!built || clean.empty()) continue;
            DRW_TextCodec codec; codec.setVersion(version, false);
            FieldCodecProbe parsed;
            dwgBuffer good(clean.data(), clean.size(), &codec);
            t.expect(parsed.parseDwg(version, &good, 0u)
                         && parsed.hasCompleteDwgPayload()
                         && parsed.parentHandle == 0xA200u
                         && parsed.m_childHandles == std::vector<std::uint32_t>{0xA710u}
                         && parsed.m_objectHandles == std::vector<std::uint32_t>{0xA720u},
                     "legacy FIELD known handles and nonzero alignment padding parse");
            dwgBuffer tailed(extra.data(), extra.size(), &codec);
            t.expect(parsed.parseDwg(version, &tailed, 0u)
                         && !parsed.hasCompleteDwgPayload()
                         && parsed.parentHandle == 0xA200u,
                     "legacy FIELD unclaimed tail retains raw shell and correct owner");
            dwgBuffer retry(clean.data(), clean.size(), &codec);
            t.expect(parsed.parseDwg(version, &retry, 0u)
                         && parsed.hasCompleteDwgPayload()
                         && parsed.parentHandle == 0xA200u,
                     "legacy FIELD same-object retry restores complete payload");
            auto shortened = clean; shortened.pop_back();
            dwgBuffer truncated(shortened.data(), shortened.size(), &codec);
            t.expect(!parsed.parseDwg(version, &truncated, 0u)
                         && !parsed.hasCompleteDwgPayload(),
                     "legacy FIELD truncated required reference fails and resets");
            dwgBuffer retryTruncated(clean.data(), clean.size(), &codec);
            t.expect(parsed.parseDwg(version, &retryTruncated, 0u)
                         && parsed.hasCompleteDwgPayload()
                         && parsed.parentHandle == 0xA200u,
                     "legacy FIELD same-object retry succeeds after truncation");
        }
    }
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame frame;
        const bool built = makeFieldFrame(
            false, false, frame, false, false, false, false, version,
            false, false, false, 0, 1, 0, -1, 1024, false, false, -1,
            false, nullptr, true);
        t.expect(built, "hand-authored unit-12 FIELD text stream builds");
        if (!built)
            continue;
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                     && parsed.m_value.m_unitType == 12
                     && parsed.m_value.m_valueString == "ROOT_CAD"
                     && parsed.m_valueString == "42"
                     && parsed.m_childValues.size() == 1u
                     && parsed.m_childValues[0].m_key == "TYPED_CHILD"
                     && parsed.m_childValues[0].m_value.m_valueString == "43",
                 "FIELD unit-12 value string and following values stay aligned");

        // ODA §20.1 requires precisely enough bits to end on a byte boundary;
        // their values are unspecified. Exercise each nonzero padding length.
        for (unsigned padding = 1; padding < 8u; ++padding) {
            FieldFrame padded;
            const bool builtPadded = makeFieldFrame(
                false, false, padded, false, false, false, false, version,
                false, false, false, 0, 1, 0, -1, 1024, false, false, -1,
                false, nullptr, true, false, 0u, padding);
            t.expect(builtPadded && ((padded.handleStartBit + padding) & 7u) == 0u,
                     "FIELD nonzero handle padding has the exact byte-alignment length");
            if (builtPadded) {
                dwgBuffer paddedInput(padded.bytes.data(), padded.bytes.size(), &codec);
                t.expect(parsed.parseDwg(version, &paddedInput, padded.handleBits)
                             && parsed.hasCompleteDwgPayload(),
                         "FIELD accepts arbitrary-valued handle alignment bits");
            }
        }

        FieldFrame extraHandle = frame;
        extraHandle.bytes.push_back(0x51u); // unclaimed hard pointer, one-byte reference
        extraHandle.bytes.push_back(0x42u);
        extraHandle.handleBits += 16u;
        dwgBuffer extraInput(extraHandle.bytes.data(), extraHandle.bytes.size(), &codec);
        t.expect(parsed.parseDwg(version, &extraInput, extraHandle.handleBits)
                     && !parsed.hasCompleteDwgPayload()
                     && parsed.parentHandle == 0xA200u,
                 "FIELD retains raw shell and common owner for an unclaimed handle tail");
        dwgBufferW envelope(&codec);
        envelope.putModularShort(static_cast<std::int32_t>(extraHandle.bytes.size()));
        if (version > DRW::AC1021)
            envelope.putUModularChar(extraHandle.handleBits);
        envelope.putBytes(extraHandle.bytes.data(), extraHandle.bytes.size());
        envelope.putRawShort16(envelope.crc16(0xC0C1u, 0u, envelope.size()));
        auto damaged = envelope.data(); damaged.back() ^= 1u;
        DwgObjectFrame objectFrame;
        dwgBuffer corruptEnvelope(damaged.data(), damaged.size(), &codec);
        const bool corruptRejected = !objectFrame.readAt(corruptEnvelope, version, 0u);
        dwgBuffer validEnvelope(envelope.data().data(), envelope.size(), &codec);
        const bool framed = objectFrame.readAt(validEnvelope, version, 0u);
        dwgBuffer framedBody(objectFrame.body().data(), objectFrame.body().size(), &codec);
        t.expect(corruptRejected && framed
                     && parsed.parseDwg(version, &framedBody, objectFrame.bodyBitSize())
                     && !parsed.hasCompleteDwgPayload(),
                 "CRC-validated FIELD frame keeps an unclaimed handle tail raw after retry");
        FieldFrame handleTruncated = frame;
        handleTruncated.bytes.pop_back();
        handleTruncated.handleBits -= 8u;
        dwgBuffer truncatedInput(handleTruncated.bytes.data(), handleTruncated.bytes.size(), &codec);
        t.expect(!parsed.parseDwg(version, &truncatedInput, handleTruncated.handleBits)
                     && !parsed.hasCompleteDwgPayload(),
                 "FIELD refuses a truncated required handle and resets incomplete state");
        dwgBuffer handleRetry(frame.bytes.data(), frame.bytes.size(), &codec);
        t.expect(parsed.parseDwg(version, &handleRetry, frame.handleBits)
                     && parsed.hasCompleteDwgPayload(),
                 "FIELD accepts corrected handle stream on the same object");

        const auto makeTail = [&](unsigned tail, FieldFrame& output) {
            return makeFieldFrame(
                false, false, output, false, false, false, false, version,
                false, false, false, 0, 1, 0, -1, 1024, false, false, -1,
                false, nullptr, true, false, tail);
        };
        FieldFrame sevenZeroTail;
        const bool sevenBuilt = makeTail(5u, sevenZeroTail);
        dwgBuffer sevenZeros(sevenZeroTail.bytes.data(), sevenZeroTail.bytes.size(), &codec);
        t.expect(sevenBuilt && sevenZeroTail.detachedTailBits == 7u
                     && parsed.parseDwg(version, &sevenZeros, sevenZeroTail.handleBits)
                     && sevenZeros.isGood() && parsed.hasCompleteDwgPayload(),
                 "FIELD accepts the selected seven-bit zero alignment control");
        for (unsigned tail : {1u, 2u, 3u, 4u, 6u}) {
            FieldFrame unclaimed;
            const bool builtTail = makeTail(tail, unclaimed);
            dwgBuffer badTail(unclaimed.bytes.data(), unclaimed.bytes.size(), &codec);
            const bool raw = builtTail && (tail != 6u || unclaimed.detachedTailBits == 8u)
                && parsed.parseDwg(version, &badTail, unclaimed.handleBits)
                && badTail.isGood() && !parsed.hasCompleteDwgPayload()
                && parsed.parentHandle == 0xA200u;
            dwgBuffer retryTail(frame.bytes.data(), frame.bytes.size(), &codec);
            const bool retriedTail = parsed.parseDwg(version, &retryTail, frame.handleBits)
                && retryTail.isGood() && parsed.hasCompleteDwgPayload()
                && parsed.m_value.m_valueString == "ROOT_CAD"
                && parsed.m_childValues.size() == 1u;
            t.expect(raw && retriedTail,
                     "FIELD retains an unclaimed detached tail as raw and retries the clean frame");
            if (tail == 1u && builtTail) {
                dwgBufferW envelope(&codec);
                envelope.putModularShort(static_cast<std::int32_t>(unclaimed.bytes.size()));
                if (version > DRW::AC1021)
                    envelope.putUModularChar(unclaimed.handleBits);
                envelope.putBytes(unclaimed.bytes.data(), unclaimed.bytes.size());
                envelope.putRawShort16(envelope.crc16(0xC0C1u, 0u, envelope.size()));
                auto damaged = envelope.data();
                damaged.back() ^= 1u;
                DwgObjectFrame objectFrame;
                dwgBuffer brokenEnvelope(damaged.data(), damaged.size(), &codec);
                const bool rejected = !objectFrame.readAt(brokenEnvelope, version, 0u);
                dwgBuffer goodEnvelope(envelope.data().data(), envelope.size(), &codec);
                const bool framed = objectFrame.readAt(goodEnvelope, version, 0u);
                dwgBuffer framedBody(objectFrame.body().data(), objectFrame.body().size(), &codec);
                const bool incomplete = framed
                    && parsed.parseDwg(version, &framedBody, objectFrame.bodyBitSize())
                    && framedBody.isGood() && !parsed.hasCompleteDwgPayload();
                t.expect(rejected && incomplete,
                         "CRC-checked FIELD frame preserves the unclaimed tail as raw after retry");
            }
        }

        FieldFrame truncated;
        const bool truncatedBuilt = makeFieldFrame(
            false, false, truncated, false, false, false, false, version,
            false, false, false, 0, 1, 0, -1, 1024, false, false, -1,
            false, nullptr, true, true);
        dwgBuffer bad(truncated.bytes.data(), truncated.bytes.size(), &codec);
        const bool badRead = truncatedBuilt
            && parsed.parseDwg(version, &bad, truncated.handleBits);
        const bool rejected = !badRead || !parsed.hasCompleteDwgPayload();
        dwgBuffer retry(frame.bytes.data(), frame.bytes.size(), &codec);
        const bool retried = parsed.parseDwg(version, &retry, frame.handleBits);
        t.expect(rejected && retried && retry.isGood()
                     && parsed.hasCompleteDwgPayload()
                     && parsed.m_value.m_valueString == "ROOT_CAD"
                     && parsed.m_childValues.size() == 1u
                     && parsed.m_childValues[0].m_key == "TYPED_CHILD",
                 "truncated unit-12 FIELD string is refused and retry succeeds");

        FieldCodecProbe source;
        source.parentHandle = 0xA200u;
        source.setDwgCommonObjectState(0, 1, false);
        source.m_evaluatorId = "ACAD";
        source.m_fieldCode = "GENERATED_FIELD";
        source.m_value.m_dataType = 1;
        source.m_value.m_value.addInt(91, 42);
        source.m_value.m_unitType = 12;
        source.m_value.m_valueString = "ROOT_CAD";
        source.m_valueString = "42";
        source.m_valueStringLength = 2;
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        const bool encoded = source.encodeDwg(version, &body, &strings, &handles);
        dwgBuffer wire(strings.data().data(), strings.size(), &codec);
        bool exact = encoded;
        for (const char* text : {"ACAD", "GENERATED_FIELD", "", "",
                                 "ROOT_CAD", "42"})
            exact = (wire.getVariableText(version, false) == text) && exact;
        t.expect(exact && wire.isGood(),
                 "FIELD writer emits the unit-12 value string in ODA order");
    }
}

void testFieldCadValueGeneralFormatFlag(TestContext& t) {
    const std::vector<std::uint8_t> expectedRaw{
        0xA1u, 0xB2u, 0xC3u, 0xD4u};

    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame rootFrame;
        const bool rootBuilt = makeFieldFrame(
            false, false, rootFrame, false, false, true, false, version);
        t.expect(rootBuilt,
                 "FIELD kGeneral root-value frame builds for "
                     + std::to_string(static_cast<int>(version)));
        if (rootBuilt) {
            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(rootFrame.bytes.data(), rootFrame.bytes.size(),
                            &codec);
            FieldCodecProbe parsed;
            const bool read = parsed.parseDwg(
                version, &input, rootFrame.handleBits);
            t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload(),
                     "FIELD kGeneral root frame parses completely for "
                         + std::to_string(static_cast<int>(version)));
            t.expect(parsed.m_value.m_formatFlags == 0
                         && parsed.m_value.m_dataType == 512
                         && parsed.m_value.m_dataSize == expectedRaw.size()
                         && parsed.m_value.m_rawData == expectedRaw
                         && parsed.m_value.m_value.type()
                                == DRW_Variant::BINARY
                         && parsed.m_value.m_unitType == 1
                         && parsed.m_value.m_formatString == "0.0"
                         && parsed.m_value.m_valueString == "42.5"
                         && parsed.m_valueString == "42",
                     "FIELD kGeneral root value retains explicit type 512 and "
                     "the bounded payload for "
                         + std::to_string(static_cast<int>(version)));
        }

        FieldFrame explicitTypeFrame;
        const bool explicitTypeBuilt = makeFieldFrame(
            false, false, explicitTypeFrame, false, false, false, false,
            version, true);
        t.expect(explicitTypeBuilt,
                 "FIELD explicit type-512 frame builds for "
                     + std::to_string(static_cast<int>(version)));
        if (explicitTypeBuilt) {
            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(explicitTypeFrame.bytes.data(),
                            explicitTypeFrame.bytes.size(), &codec);
            FieldCodecProbe parsed;
            const bool read = parsed.parseDwg(
                version, &input, explicitTypeFrame.handleBits);
            t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                         && parsed.m_value.m_formatFlags == 0
                         && parsed.m_value.m_dataType == 512
                         && parsed.m_value.m_dataSize == expectedRaw.size()
                         && parsed.m_value.m_rawData == expectedRaw
                         && parsed.m_value.m_value.type()
                                == DRW_Variant::BINARY,
                     "FIELD explicit type-512 payload remains available when "
                     "the general flag is clear for "
                         + std::to_string(static_cast<int>(version)));
        }

        FieldFrame childFrame;
        const bool childBuilt = makeFieldFrame(
            false, false, childFrame, false, false, false, true, version);
        t.expect(childBuilt,
                 "FIELD kGeneral child-value frame builds for "
                     + std::to_string(static_cast<int>(version)));
        if (childBuilt) {
            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(childFrame.bytes.data(), childFrame.bytes.size(),
                            &codec);
            FieldCodecProbe parsed;
            const bool read = parsed.parseDwg(
                version, &input, childFrame.handleBits);
            const DRW_CadValue* value = parsed.m_childValues.size() == 1u
                ? &parsed.m_childValues.front().m_value : nullptr;
            t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload(),
                     "FIELD kGeneral child frame parses completely for "
                         + std::to_string(static_cast<int>(version)));
            t.expect(value != nullptr
                         && parsed.m_childValues.front().m_key
                                == "GENERAL_CHILD"
                         && value->m_formatFlags == 0
                         && value->m_dataType == 512
                         && value->m_dataSize == expectedRaw.size()
                         && value->m_rawData == expectedRaw
                         && value->m_value.type() == DRW_Variant::BINARY
                         && value->m_unitType == 1
                         && value->m_formatString == "0.0"
                         && value->m_valueString == "42.5",
                     "FIELD kGeneral child value retains explicit type 512 and "
                     "the bounded payload for "
                         + std::to_string(static_cast<int>(version)));
        }
    }

    FieldCodecProbe mismatched;
    mismatched.setDwgCommonObjectState(0, 1, false);
    mismatched.m_evaluatorId = "ACAD";
    mismatched.m_fieldCode = "INVALID_GENERAL_TYPE";
    mismatched.m_value.m_formatFlags = 0x01;
    mismatched.m_value.m_dataType = 1;
    mismatched.m_value.m_value.addInt(91, 7);
    dwgBufferW body, strings, handles;
    t.expect(!mismatched.encodeDwg(DRW::AC1021, &body, &strings, &handles),
             "FIELD writer rejects an empty-value flag with a populated integer");
}

void testFieldCadValueLong(TestContext& t) {
    constexpr std::int32_t expected = 42;
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame frame;
        const bool built = makeFieldFrame(
            false, false, frame, false, false, false, false, version,
            false, false, false, 1);
        t.expect(built,
                 "FIELD kLong root-value vector builds for "
                     + std::to_string(static_cast<int>(version)));
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                     && parsed.isDwgPayloadValid(version)
                     && parsed.m_value.m_formatFlags == 0
                     && parsed.m_value.m_dataType == 1
                     && parsed.m_value.m_value.type() == DRW_Variant::INTEGER
                     && parsed.m_value.m_value.i_val() == expected
                     && parsed.m_value.m_unitType == 0
                     && parsed.m_value.m_formatString == "integer"
                     && parsed.m_value.m_valueString == "42"
                     && parsed.m_valueString == "42"
                     && parsed.m_valueStringLength == 2,
                 "FIELD kLong retains its typed scalar and detached strings for "
                     + std::to_string(static_cast<int>(version)));

        dwgBufferW body, strings, handles;
        const bool encoded = read && parsed.encodeDwg(
            version, &body, &strings, &handles);
        t.expect(encoded && body.bitCount() != 0
                     && strings.bitCount() != 0 && handles.isGood(),
                 "FIELD kLong parsed value remains encodable for "
                     + std::to_string(static_cast<int>(version)));
    }
}

void testFieldCadValueDouble(TestContext& t) {
    constexpr double expected = 42.5;
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame frame;
        const bool built = makeFieldFrame(
            false, false, frame, false, false, false, false, version,
            false, false, false, 2);
        t.expect(built,
                 "FIELD kDouble root-value vector builds for "
                     + std::to_string(static_cast<int>(version)));
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                     && parsed.isDwgPayloadValid(version)
                     && parsed.m_value.m_formatFlags == 0
                     && parsed.m_value.m_dataType == 2
                     && parsed.m_value.m_value.type() == DRW_Variant::DOUBLE
                     && parsed.m_value.m_value.d_val() == expected
                     && parsed.m_value.m_unitType == 1
                     && parsed.m_value.m_formatString == "0.0"
                     && parsed.m_value.m_valueString == "42.5"
                     && parsed.m_valueString == "42"
                     && parsed.m_valueStringLength == 2,
                 "FIELD kDouble retains its typed scalar and detached strings for "
                     + std::to_string(static_cast<int>(version)));

        dwgBufferW body, strings, handles;
        const bool encoded = read && parsed.encodeDwg(
            version, &body, &strings, &handles);
        t.expect(encoded && body.bitCount() != 0
                     && strings.bitCount() != 0 && handles.isGood(),
                 "FIELD kDouble parsed value remains encodable for "
                     + std::to_string(static_cast<int>(version)));
    }
}

void testFieldCadValueString(TestContext& t) {
    const std::string expected = "CAD Text";
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame frame;
        const bool built = makeFieldFrame(
            false, false, frame, false, false, false, false, version,
            false, false, false, 4);
        t.expect(built,
                 "FIELD kString root-value vector builds for "
                     + std::to_string(static_cast<int>(version)));
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        const char *typedText = parsed.m_value.m_value.c_str();
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                     && parsed.isDwgPayloadValid(version)
                     && parsed.m_value.m_formatFlags == 0
                     && parsed.m_value.m_dataType == 4
                     && parsed.m_value.m_value.type() == DRW_Variant::STRING
                     && typedText != nullptr && typedText == expected
                     && parsed.m_value.m_unitType == 1
                     && parsed.m_value.m_formatString == "text"
                     && parsed.m_value.m_valueString == expected
                     && parsed.m_valueString == "42"
                     && parsed.m_valueStringLength == 2,
                 "FIELD kString reads the typed TV from the detached stream for "
                     + std::to_string(static_cast<int>(version)));

        dwgBufferW body, strings, handles;
        const bool encoded = read && parsed.encodeDwg(
            version, &body, &strings, &handles);
        t.expect(encoded && body.bitCount() != 0
                     && strings.bitCount() != 0 && handles.isGood(),
                 "FIELD kString parsed value remains encodable for "
                     + std::to_string(static_cast<int>(version)));
    }
}

void testFieldCadValueDatePayload(TestContext& t) {
    const std::vector<std::uint8_t> expectedRaw{
        0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u};
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame frame;
        const bool built = makeFieldFrame(
            false, false, frame, false, false, false, false, version,
            false, false, false, 8);
        t.expect(built,
                 "FIELD kDate root-value vector builds for "
                     + std::to_string(static_cast<int>(version)));
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                     && parsed.isDwgPayloadValid(version)
                     && parsed.m_value.m_formatFlags == 0
                     && parsed.m_value.m_dataType == 8
                     && parsed.m_value.m_dataSize == expectedRaw.size()
                     && parsed.m_value.m_rawData == expectedRaw
                     && parsed.m_value.m_value.type() == DRW_Variant::BINARY
                     && parsed.m_value.m_value.binary() != nullptr
                     && *parsed.m_value.m_value.binary() == expectedRaw
                     && parsed.m_value.m_unitType == 1
                     && parsed.m_value.m_formatString == "date"
                     && parsed.m_value.m_valueString == "2026-10-22",
                 "FIELD kDate preserves the bounded byte payload and detached text for "
                     + std::to_string(static_cast<int>(version)));

        dwgBufferW body, strings, handles;
        const bool encoded = read && parsed.encodeDwg(
            version, &body, &strings, &handles);
        t.expect(encoded && body.bitCount() != 0
                     && strings.bitCount() != 0 && handles.isGood(),
                 "FIELD kDate parsed value remains encodable for "
                     + std::to_string(static_cast<int>(version)));
    }
}

void testFieldCadValuePoints(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        for (const std::int32_t dataType : {16, 32}) {
            const bool is3d = dataType == 32;
            const std::uint32_t expectedSize = is3d ? 24u : 16u;
            const std::string expectedText = is3d ? "3D point" : "2D point";
            FieldFrame frame;
            const bool built = makeFieldFrame(
                false, false, frame, false, false, false, false, version,
                false, false, false, dataType);
            t.expect(built,
                     "FIELD " + expectedText + " vector builds for "
                         + std::to_string(static_cast<int>(version)));
            if (!built)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            FieldCodecProbe parsed;
            const bool read =
                parsed.parseDwg(version, &input, frame.handleBits);
            const DRW_Coord *point = parsed.m_value.m_value.coord();
            t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                         && parsed.isDwgPayloadValid(version)
                         && parsed.m_value.m_dataType == dataType
                         && parsed.m_value.m_dataSize == expectedSize
                         && parsed.m_value.m_rawData.empty()
                         && parsed.m_value.m_value.type() == DRW_Variant::COORD
                         && point != nullptr && point->x == 1.25
                         && point->y == -2.5
                         && point->z == (is3d ? 3.75 : 0.0)
                         && parsed.m_value.m_unitType == 1
                         && parsed.m_value.m_formatString == "point"
                         && parsed.m_value.m_valueString == expectedText,
                     "FIELD " + expectedText
                         + " preserves point dimensions and typed semantics for "
                         + std::to_string(static_cast<int>(version)));

            dwgBufferW body, strings, handles;
            const bool encoded = read && parsed.encodeDwg(
                version, &body, &strings, &handles);
            t.expect(encoded && body.bitCount() != 0
                         && strings.bitCount() != 0 && handles.isGood(),
                     "FIELD " + expectedText + " parsed value remains encodable for "
                         + std::to_string(static_cast<int>(version)));
        }
    }
}

void testFieldCadValueObjectId(TestContext& t) {
    constexpr std::uint32_t expectedHandle = 0xA721u;
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame frame;
        const bool built = makeFieldFrame(
            false, false, frame, false, false, false, false, version,
            false, false, false, 64);
        t.expect(built,
                 "FIELD kObjectId root-value vector builds for "
                     + std::to_string(static_cast<int>(version)));
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                     && parsed.isDwgPayloadValid(version)
                     && parsed.m_value.m_dataType == 64
                     && parsed.m_value.m_handle == expectedHandle
                     && parsed.m_value.m_value.type() == DRW_Variant::INTEGER
                     && parsed.m_value.m_value.i_val() == expectedHandle
                     && parsed.m_value.m_unitType == 1
                     && parsed.m_value.m_formatString == "object"
                     && parsed.m_value.m_valueString == "Handle A721",
                 "FIELD kObjectId resolves the soft-pointer handle-stream value for "
                     + std::to_string(static_cast<int>(version)));

        dwgBufferW body, strings, handles;
        const bool encoded = read && parsed.encodeDwg(
            version, &body, &strings, &handles);
        t.expect(encoded && body.bitCount() != 0
                     && strings.bitCount() != 0 && handles.bitCount() != 0,
                 "FIELD kObjectId parsed value remains encodable for "
                     + std::to_string(static_cast<int>(version)));
    }
}

void testFieldChildCadValueTypes(TestContext& t) {
    const std::vector<std::uint8_t> expectedDate{
        0x20u, 0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u};
    constexpr std::uint32_t expectedObjectId = 0xA722u;

    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        for (const std::int32_t dataType : {1, 2, 4, 8, 16, 32, 64}) {
            FieldFrame frame;
            const bool built = makeFieldFrame(
                false, false, frame, false, false, false, false, version,
                false, false, false, 0, dataType);
            t.expect(built,
                     "FIELD child CadValue type " + std::to_string(dataType)
                         + " frame builds for version "
                         + std::to_string(static_cast<int>(version)));
            if (!built)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            FieldCodecProbe parsed;
            const bool read = parsed.parseDwg(version, &input,
                                              frame.handleBits);
            const DRW_CadValue* value = parsed.m_childValues.size() == 1u
                ? &parsed.m_childValues.front().m_value : nullptr;
            bool typeValueMatches = value != nullptr;
            if (value != nullptr) {
                switch (dataType) {
                case 1:
                    typeValueMatches = value->m_value.type()
                            == DRW_Variant::INTEGER
                        && value->m_value.i_val() == 43
                        && value->m_unitType == 0
                        && value->m_formatString == "integer"
                        && value->m_valueString == "43";
                    break;
                case 2:
                    typeValueMatches = value->m_value.type()
                            == DRW_Variant::DOUBLE
                        && value->m_value.d_val() == 43.5
                        && value->m_unitType == 1
                        && value->m_formatString == "0.0"
                        && value->m_valueString == "43.5";
                    break;
                case 4:
                    typeValueMatches = value->m_value.type()
                            == DRW_Variant::STRING
                        && value->m_value.c_str() != nullptr
                        && std::string(value->m_value.c_str()) == "Child Text"
                        && value->m_unitType == 1
                        && value->m_formatString == "text"
                        && value->m_valueString == "Child Text";
                    break;
                case 8:
                    typeValueMatches = value->m_dataSize == expectedDate.size()
                        && value->m_rawData == expectedDate
                        && value->m_value.type() == DRW_Variant::BINARY
                        && value->m_value.binary() != nullptr
                        && *value->m_value.binary() == expectedDate
                        && value->m_unitType == 1
                        && value->m_formatString == "date"
                        && value->m_valueString == "2026-10-23";
                    break;
                case 16:
                case 32: {
                    const bool is3d = dataType == 32;
                    const DRW_Coord* point = value->m_value.coord();
                    typeValueMatches = value->m_dataSize
                            == (is3d ? 24u : 16u)
                        && value->m_rawData.empty()
                        && value->m_value.type() == DRW_Variant::COORD
                        && point != nullptr && point->x == 4.25
                        && point->y == -5.5
                        && point->z == (is3d ? 6.75 : 0.0)
                        && value->m_unitType == 1
                        && value->m_formatString == "point"
                        && value->m_valueString
                            == (is3d ? "3D child point" : "2D child point");
                    break;
                }
                case 64:
                    typeValueMatches = value->m_handle == expectedObjectId
                        && value->m_value.type() == DRW_Variant::INTEGER
                        && value->m_value.i_val() == expectedObjectId
                        && value->m_unitType == 1
                        && value->m_formatString == "object"
                        && value->m_valueString == "Handle A722";
                    break;
                default:
                    typeValueMatches = false;
                    break;
                }
            }
            t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                         && parsed.isDwgPayloadValid(version)
                         && parsed.m_childValues.size() == 1u
                         && parsed.m_childValues.front().m_key == "TYPED_CHILD"
                         && value != nullptr && value->m_formatFlags == 0
                         && value->m_dataType == dataType && typeValueMatches,
                     "FIELD child CadValue type " + std::to_string(dataType)
                         + " retains its typed payload and text metadata for "
                         + std::to_string(static_cast<int>(version)));

            dwgBufferW body, strings, handles;
            const bool encoded = read && parsed.encodeDwg(
                version, &body, &strings, &handles);
            t.expect(encoded && body.bitCount() != 0 && strings.bitCount() != 0
                         && handles.isGood()
                         && (dataType != 64 || handles.bitCount() != 0),
                     "FIELD child CadValue type " + std::to_string(dataType)
                         + " remains encodable for version "
                         + std::to_string(static_cast<int>(version)));
        }
    }
}

void testFieldUnsupportedChildCadValueBuffers(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        for (const std::int32_t dataType : {128, 256}) {
            FieldFrame frame;
            const bool built = makeFieldFrame(
                false, false, frame, false, false, false, false, version,
                false, false, false, 0, 0, dataType);
            t.expect(built,
                     "FIELD unsupported child buffer type "
                         + std::to_string(dataType) + " frame builds for "
                         + std::to_string(static_cast<int>(version)));
            if (built) {
                DRW_TextCodec codec;
                codec.setVersion(version, false);
                dwgBuffer input(frame.bytes.data(), frame.bytes.size(),
                                &codec);
                FieldCodecProbe parsed;
                const bool read = parsed.parseDwg(
                    version, &input, frame.handleBits);
                t.expect(read && input.isGood()
                             && !parsed.hasCompleteDwgPayload()
                             && parsed.handle == 0xA100u
                             && parsed.parentHandle == 0xA200u
                             && parsed.m_childValues.empty(),
                         "FIELD unsupported child buffer type "
                             + std::to_string(dataType)
                             + " is retained only as an incomplete shell for "
                             + std::to_string(static_cast<int>(version)));
            }

            FieldCodecProbe constructed;
            constructed.setDwgCommonObjectState(0, 1, false);
            constructed.m_evaluatorId = "ACAD";
            constructed.m_fieldCode = "UNSUPPORTED_CHILD_BUFFER";
            constructed.m_value.m_dataType = 1;
            constructed.m_value.m_value.addInt(91, 42);
            constructed.m_value.m_unitType = 12;
            constructed.m_valueString = "42";
            constructed.m_valueStringLength = 2;
            DRW_Field::ChildValue child;
            child.m_key = "UNSUPPORTED_BUFFER";
            child.m_value.m_dataType = dataType;
            constructed.m_childValues.push_back(std::move(child));

            dwgBufferW body, strings, handles;
            const bool valid = constructed.isDwgPayloadValid(version);
            const bool encoded = constructed.encodeDwg(
                version, &body, &strings, &handles);
            t.expect(!valid && !encoded && body.bitCount() == 0
                         && strings.bitCount() == 0
                         && handles.bitCount() == 0,
                     "FIELD writer refuses unsupported child buffer type "
                         + std::to_string(dataType) + " before output for "
                         + std::to_string(static_cast<int>(version)));
        }
    }
}

void testFieldUnknownChildCadValueVersions(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        for (const std::int32_t dataType : {0, 1024}) {
            FieldFrame frame;
            const bool built = makeFieldFrame(
                false, false, frame, true, false, false, false, version,
                false, false, false, 0, 0, 0, -1, dataType);
            t.expect(built,
                     "FIELD child CadValue frame builds for version "
                         + std::to_string(static_cast<int>(version))
                         + " type=" + std::to_string(dataType));
            if (!built)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            FieldCodecProbe parsed;
            const bool read = parsed.parseDwg(version, &input, frame.handleBits);
            const bool knownUnknownType = dataType == 0;
            const DRW_CadValue* child = parsed.m_childValues.size() == 1u
                ? &parsed.m_childValues.front().m_value : nullptr;
            t.expect(read && input.isGood()
                         && parsed.hasCompleteDwgPayload() == knownUnknownType
                         && parsed.handle == 0xA100u
                         && parsed.parentHandle == 0xA200u
                         && (knownUnknownType
                                 ? child != nullptr
                                       && child->m_dataType == 0
                                       && child->m_value.type()
                                              == DRW_Variant::INTEGER
                                       && child->m_value.i_val() == 43
                                 : parsed.m_childValues.empty()),
                     "FIELD child type 0 retains its known BL frame while "
                     "unknown type 1024 remains an incomplete shell for "
                         + std::to_string(static_cast<int>(version)));

            dwgBufferW body, strings, handles;
            const bool encoded = parsed.encodeDwg(
                version, &body, &strings, &handles);
            t.expect(encoded == knownUnknownType
                         && (knownUnknownType
                                 ? body.bitCount() > 0
                                 : body.bitCount() == 0
                                       && strings.bitCount() == 0
                                       && handles.bitCount() == 0),
                     "FIELD child type 0 BL transport can be rewritten while "
                     "unknown type 1024 is refused for "
                         + std::to_string(static_cast<int>(version)));
        }
    }
}

void testFieldChildObjectIdInvalidHandleRole(TestContext& t) {
    constexpr std::uint32_t expectedParentHandle = 0xA200u;
    constexpr std::uint32_t expectedObjectId = 0xA722u;

    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame frame;
        const bool built = makeFieldFrame(
            false, false, frame, false, false, false, false, version,
            false, false, false, 0, 64);
        t.expect(built,
                 "FIELD child object-ID role frame builds for version "
                     + std::to_string(static_cast<int>(version)));
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer handleOracle(frame.bytes.data(), frame.bytes.size(), &codec);
        const bool positioned = setBitPosition(
            handleOracle, frame.handleStartBit);
        const dwgHandle parent = handleOracle.getHandle();
        const std::size_t childReferenceHeader = handleOracle.getPosition();
        const std::uint8_t childReferenceBit = handleOracle.getBitPos();
        const dwgHandle childReference = handleOracle.getHandle();
        const bool validWireRole = positioned && handleOracle.isGood()
            && parent.ref == expectedParentHandle
            && parent.code == DRW::DwgSoftPointer
            && childReference.ref == expectedObjectId
            && childReference.code == DRW::DwgSoftPointer
            && childReferenceBit == 0
            && childReferenceHeader < frame.bytes.size();
        t.expect(validWireRole,
                 "FIELD child object-ID frame independently exposes its exact soft-pointer slot for "
                     + std::to_string(static_cast<int>(version)));
        if (!validWireRole)
            continue;

        frame.bytes[childReferenceHeader] = static_cast<std::uint8_t>(
            (frame.bytes[childReferenceHeader] & 0x0Fu)
            | (static_cast<std::uint8_t>(DRW::DwgHardPointer) << 4));

        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(!read && !input.isGood()
                     && !parsed.hasCompleteDwgPayload()
                     && parsed.m_childValues.empty(),
                 "FIELD child object-ID rejects a hard-pointer role in its soft-pointer slot for "
                     + std::to_string(static_cast<int>(version)));
    }
}

void testFieldCadValueUnqualifiedFormatFlags(TestContext& t) {
    const std::array<std::int32_t, 3> unsupportedFlags{{0x04, 0x08, 0x10}};
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        for (const std::int32_t flags : unsupportedFlags) {
            FieldFrame frame;
            const bool built = makeFieldFrame(
                false, false, frame, false, false, false, false, version,
                false, false, false, 1, 0, 0, flags);
            t.expect(built,
                     "FIELD unqualified-format-flag frame builds for "
                         + std::to_string(static_cast<int>(version))
                         + " flags=" + std::to_string(flags));
            if (!built)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            FieldCodecProbe parsed;
            const bool read = parsed.parseDwg(version, &input,
                                              frame.handleBits);
            t.expect(read && input.isGood()
                         && !parsed.hasCompleteDwgPayload()
                         && !parsed.isDwgPayloadValid(version)
                         && parsed.m_value.m_formatFlags == flags
                         && parsed.m_value.m_dataType == 0
                         && parsed.m_value.m_value.type()
                                == DRW_Variant::INVALID
                         && parsed.m_childValues.empty(),
                     "FIELD unqualified format flags remain an incomplete "
                     "bounded shell for "
                         + std::to_string(static_cast<int>(version))
                         + " flags=" + std::to_string(flags));
        }
    }

    FieldFrame tailedRootFrame;
    const bool tailedRootBuilt = makeFieldFrame(
        false, false, tailedRootFrame, false, false, false, false,
        DRW::AC1021, false, false, false, 2, 64, 0, 0x04, 1024,
        false, true);
    t.expect(tailedRootBuilt,
             "AC1021 FIELD root flags=4/type=2 bounded opaque-tail frame builds");
    if (tailedRootBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer input(tailedRootFrame.bytes.data(),
                        tailedRootFrame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1021, &input, tailedRootFrame.handleBits);
        dwgBufferW body, strings, handles;
        const bool encoded = parsed.encodeDwg(
            DRW::AC1021, &body, &strings, &handles);
        t.expect(read && input.isGood() && !parsed.hasCompleteDwgPayload()
                     && !parsed.isDwgPayloadValid(DRW::AC1021) && !encoded
                     && parsed.m_value.m_formatFlags == 0x04
                     && parsed.m_value.m_dataType == 2
                     && parsed.m_childValues.size() == 1u
                     && body.bitCount() == 0u && strings.bitCount() == 0u
                     && handles.bitCount() == 0u,
                 "AC1021 FIELD with unmodeled object-data tail remains a bounded incomplete shell");
    }

    FieldFrame checksumFrame;
    const bool checksumBuilt = makeFieldFrame(
        false, false, checksumFrame, false, false, false, false,
        DRW::AC1021, false, false, false, 0, 2, 0, -1, 1024, false,
        false, 2, false, "ACFD_FIELDTEXT_CHECKSUM");
    t.expect(checksumBuilt,
             "AC1021 flags-2/type-2 FIELD checksum child with its BD payload builds");
    if (checksumBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer input(checksumFrame.bytes.data(), checksumFrame.bytes.size(),
                        &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1021, &input, checksumFrame.handleBits);
        dwgBufferW body, strings, handles;
        const bool encoded = parsed.encodeDwg(
            DRW::AC1021, &body, &strings, &handles);
        const DRW_Field::ChildValue* checksum =
            parsed.m_childValues.size() == 1u
                ? &parsed.m_childValues.front() : nullptr;
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                     && parsed.isDwgPayloadValid(DRW::AC1021) && encoded
                     && checksum != nullptr
                     && checksum->m_key == "ACFD_FIELDTEXT_CHECKSUM"
                     && checksum->m_value.m_formatFlags == 2
                     && checksum->m_value.m_dataType == 2
                     && checksum->m_value.hasDwgFieldPayload(DRW::AC1021)
                     && checksum->m_value.m_value.type() == DRW_Variant::DOUBLE
                     && checksum->m_value.m_value.d_val() == 43.5
                     && body.bitCount() != 0u && strings.bitCount() != 0u
                     && handles.isGood(),
                 "AC1021 flags-2/type-2 checksum child reads and re-encodes its BD payload");
    }

    FieldFrame checksumTailFrame;
    const bool checksumTailBuilt = makeFieldFrame(
        false, false, checksumTailFrame, false, false, false, false,
        DRW::AC1021, false, false, false, 0, 2, 0, -1, 1024, false,
        false, 2, true, "ACFD_FIELDTEXT_CHECKSUM");
    t.expect(checksumTailBuilt,
             "AC1021 flags-2/type-2 FIELD child with a 34-bit body tail builds");
    if (checksumTailBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer input(checksumTailFrame.bytes.data(),
                        checksumTailFrame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1021, &input, checksumTailFrame.handleBits);
        dwgBufferW body, strings, handles;
        const bool encoded = parsed.encodeDwg(
            DRW::AC1021, &body, &strings, &handles);
        const DRW_Field::ChildValue* checksum =
            parsed.m_childValues.size() == 1u
                ? &parsed.m_childValues.front() : nullptr;
        t.expect(read && input.isGood() && !parsed.hasCompleteDwgPayload()
                     && !parsed.isDwgPayloadValid(DRW::AC1021) && !encoded
                     && checksum != nullptr
                     && checksum->m_key == "ACFD_FIELDTEXT_CHECKSUM"
                     && checksum->m_value.m_formatFlags == 2
                     && checksum->m_value.m_dataType == 2
                     && checksum->m_value.hasDwgFieldPayload(DRW::AC1021)
                     && checksum->m_value.m_value.type() == DRW_Variant::DOUBLE
                     && checksum->m_value.m_value.d_val() == 43.5
                     && body.bitCount() == 0u
                     && strings.bitCount() == 0u
                     && handles.bitCount() == 0u,
                 "AC1021 flags-2/type-2 FIELD child remains incomplete when "
                 "its following unexplained 34-bit body tail");

        FieldFrame correctedRetryFrame;
        const bool correctedRetryBuilt =
            makeFieldFrame(false, false, correctedRetryFrame);
        t.expect(correctedRetryBuilt,
                 "valid AC1021 FIELD correction frame builds for same-object retry");
        if (correctedRetryBuilt) {
            dwgBuffer retryInput(correctedRetryFrame.bytes.data(),
                                 correctedRetryFrame.bytes.size(), &codec);
            const bool retried = parsed.parseDwg(
                DRW::AC1021, &retryInput, correctedRetryFrame.handleBits);
            dwgBufferW retryBody, retryStrings, retryHandles;
            const bool retryEncoded = retried && parsed.encodeDwg(
                DRW::AC1021, &retryBody, &retryStrings, &retryHandles);
            t.expect(retried && retryInput.isGood(),
                     "AC1021 FIELD same-object retry parses the corrected frame");
            t.expect(parsed.hasCompleteDwgPayload(),
                     "AC1021 FIELD corrected retry marks the new body complete");
            t.expect(parsed.m_childValues.empty()
                         && parsed.m_value.m_dataType == 1
                         && parsed.m_valueString == "42",
                     "AC1021 FIELD corrected retry replaces the incomplete typed state");
            t.expect(parsed.isDwgPayloadValid(DRW::AC1021),
                     "AC1021 FIELD corrected retry is valid for DWG encoding");
            t.expect(retryEncoded && retryBody.bitCount() != 0u
                         && retryStrings.bitCount() != 0u
                         && retryHandles.isGood(),
                     "AC1021 FIELD corrected same-object retry encodes successfully");
        }
    }

    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        for (const std::int32_t dataType : {8}) {
            FieldFrame frame;
            const bool built = makeFieldFrame(
                false, false, frame, false, false, false, false, version,
                false, false, false, dataType, 0, 0, 0x04);
            t.expect(built,
                     "FIELD root flags=4/type=" + std::to_string(dataType)
                         + " frame builds for "
                         + std::to_string(static_cast<int>(version)));
            if (!built)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            FieldCodecProbe parsed;
            const bool read = parsed.parseDwg(version, &input,
                                              frame.handleBits);
            dwgBufferW body, strings, handles;
            const bool encoded = parsed.encodeDwg(
                version, &body, &strings, &handles);

            FieldCodecProbe expected;
            expected.parentHandle = 0xA200u;
            expected.setDwgCommonObjectState(0, 1, false);
            expected.m_evaluatorId = "ACAD";
            expected.m_fieldCode = "GENERATED_FIELD";
            expected.m_evaluationStatusFlags = 2;
            expected.m_value.m_formatFlags = 0x04;
            expected.m_value.m_dataType = dataType;
            expected.m_value.m_dataSize = 8;
            expected.m_value.m_rawData = {
                0x10u, 0x11u, 0x12u, 0x13u,
                0x14u, 0x15u, 0x16u, 0x17u};
            expected.m_value.m_value.addBinary(
                310, expected.m_value.m_rawData);
            expected.m_value.m_unitType = 1;
            expected.m_value.m_formatString = "date";
            expected.m_value.m_valueString = "2026-10-22";
            expected.m_valueString = "42";
            expected.m_valueStringLength = 2;
            dwgBufferW expectedBody, expectedStrings, expectedHandles;
            const bool expectedEncoded = expected.encodeDwg(
                version, &expectedBody, &expectedStrings, &expectedHandles);
            const bool exactStreams = expectedEncoded
                && body.bitCount() == expectedBody.bitCount()
                && body.data() == expectedBody.data()
                && strings.bitCount() == expectedStrings.bitCount()
                && strings.data() == expectedStrings.data()
                && handles.bitCount() == expectedHandles.bitCount()
                && handles.data() == expectedHandles.data();
            const bool expectedValue =
                parsed.m_value.m_value.type() == DRW_Variant::BINARY
                && parsed.m_value.m_rawData == expected.m_value.m_rawData;
            t.expect(read && input.isGood()
                         && parsed.hasCompleteDwgPayload()
                         && parsed.isDwgPayloadValid(version) && encoded
                         && exactStreams && expectedValue
                         && parsed.m_value.m_formatFlags == 0x04
                         && parsed.m_value.m_dataType == dataType
                         && parsed.m_value.m_unitType == 1
                         && parsed.m_value.m_formatString
                                == expected.m_value.m_formatString
                         && parsed.m_value.m_valueString
                                == expected.m_value.m_valueString
                         && parsed.m_valueString == "42"
                         && parsed.m_valueStringLength == 2,
                     "FIELD root flags=4/type=" + std::to_string(dataType)
                         + " preserves exact typed transport for "
                         + std::to_string(static_cast<int>(version)));
        }
    }

    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame frame;
        const bool built = makeFieldFrame(
            false, false, frame, false, false, false, false, version,
            false, false, false, 2, 64, 0, 0x04);
        t.expect(built,
                 "FIELD root flags=4/type=2 frame builds for "
                     + std::to_string(static_cast<int>(version)));
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input,
                                          frame.handleBits);
        dwgBufferW body, strings, handles;
        const bool encoded = parsed.encodeDwg(
            version, &body, &strings, &handles);

        if (version == DRW::AC1021) {
            FieldCodecProbe expected;
            expected.parentHandle = 0xA200u;
            expected.setDwgCommonObjectState(0, 1, false);
            expected.m_evaluatorId = "ACAD";
            expected.m_fieldCode = "GENERATED_FIELD";
            expected.m_evaluationStatusFlags = 2;
            expected.m_value.m_formatFlags = 0x04;
            expected.m_value.m_dataType = 2;
            expected.m_value.m_value.addDouble(140, 42.5);
            expected.m_value.m_unitType = 1;
            expected.m_value.m_formatString = "0.0";
            expected.m_value.m_valueString = "42.5";
            expected.m_valueString = "42";
            expected.m_valueStringLength = 2;
            DRW_Field::ChildValue child;
            child.m_key = "TYPED_CHILD";
            child.m_value.m_dataType = 64;
            child.m_value.m_handle = 0xA722u;
            child.m_value.m_value.addInt(330, 0xA722);
            child.m_value.m_unitType = 1;
            child.m_value.m_formatString = "object";
            child.m_value.m_valueString = "Handle A722";
            expected.m_childValues.push_back(std::move(child));
            dwgBufferW expectedBody, expectedStrings, expectedHandles;
            const bool expectedEncoded = expected.encodeDwg(
                version, &expectedBody, &expectedStrings, &expectedHandles);
            const bool exactStreams = expectedEncoded
                && body.bitCount() == expectedBody.bitCount()
                && body.data() == expectedBody.data()
                && strings.bitCount() == expectedStrings.bitCount()
                && strings.data() == expectedStrings.data()
                && handles.bitCount() == expectedHandles.bitCount()
                && handles.data() == expectedHandles.data();
            const bool typedValue =
                parsed.m_value.m_value.type() == DRW_Variant::DOUBLE
                && parsed.m_value.m_value.d_val() == 42.5
                && parsed.m_childValues.size() == 1u
                && parsed.m_childValues.front().m_key == "TYPED_CHILD"
                && parsed.m_childValues.front().m_value.m_dataType == 64
                && parsed.m_childValues.front().m_value.m_handle == 0xA722u;
            t.expect(read && input.isGood()
                         && parsed.hasCompleteDwgPayload()
                         && parsed.isDwgPayloadValid(version) && encoded
                         && exactStreams && typedValue
                         && parsed.m_value.m_formatFlags == 0x04
                         && parsed.m_value.m_dataType == 2
                         && parsed.m_value.m_unitType == 1
                         && parsed.m_value.m_formatString == "0.0"
                         && parsed.m_value.m_valueString == "42.5"
                         && parsed.m_valueString == "42"
                         && parsed.m_valueStringLength == 2,
                     "AC1021 FIELD root flags=4/type=2 preserves exact scalar and child-ID streams");
        } else {
            t.expect(read && input.isGood()
                         && !parsed.hasCompleteDwgPayload()
                         && !parsed.isDwgPayloadValid(version)
                         && !encoded
                         && parsed.m_value.m_formatFlags == 0x04
                         && parsed.m_value.m_dataType == 0
                         && parsed.m_childValues.empty()
                         && body.bitCount() == 0u
                         && strings.bitCount() == 0u
                         && handles.bitCount() == 0u,
                     "AC1024 FIELD root flags=4/type=2 remains an incomplete shell");
        }
    }

    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame frame;
        const bool built = makeFieldFrame(
            false, false, frame, false, false, false, false, version,
            false, false, false, 4, 0, 0, 0x04);
        t.expect(built,
                 "FIELD root flags=4/type=4 control frame builds for "
                     + std::to_string(static_cast<int>(version)));
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        dwgBufferW body, strings, handles;
        const bool encoded = parsed.encodeDwg(
            version, &body, &strings, &handles);
        t.expect(read && input.isGood() && !parsed.hasCompleteDwgPayload()
                     && !parsed.isDwgPayloadValid(version) && !encoded
                     && parsed.m_value.m_formatFlags == 0x04
                     && parsed.m_value.m_dataType == 0
                     && body.bitCount() == 0 && strings.bitCount() == 0
                     && handles.bitCount() == 0,
                 "FIELD root flags=4/type=4 remains an incomplete shell for "
                     + std::to_string(static_cast<int>(version)));
    }

    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        for (const std::int32_t flags : unsupportedFlags) {
            FieldCodecProbe constructed;
            constructed.setDwgCommonObjectState(0, 1, false);
            constructed.m_evaluatorId = "ACAD";
            constructed.m_fieldCode = "UNQUALIFIED_CAD_VALUE_FLAGS";
            constructed.m_value.m_formatFlags = flags;
            constructed.m_value.m_dataType = 1;
            constructed.m_value.m_value.addInt(91, 42);
            constructed.m_value.m_unitType = 12;
            constructed.m_valueString = "42";
            constructed.m_valueStringLength = 2;

            dwgBufferW body, strings, handles;
            const bool valid = constructed.isDwgPayloadValid(version);
            const bool encoded = constructed.encodeDwg(
                version, &body, &strings, &handles);
            t.expect(!valid && !encoded && body.bitCount() == 0
                         && strings.bitCount() == 0
                         && handles.bitCount() == 0,
                     "FIELD writer refuses unqualified format flags before "
                     "emitting bytes for "
                         + std::to_string(static_cast<int>(version))
                         + " flags=" + std::to_string(flags));
        }
    }
}

void testFieldCadValueUnknownType(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        for (const bool unqualifiedFlag : {false, true}) {
            FieldFrame frame;
            const bool built = makeFieldFrame(
                false, false, frame, false, false, false, false, version,
                false, true, unqualifiedFlag);
            t.expect(built,
                     "FIELD kUnknown root-value frame builds for "
                         + std::to_string(static_cast<int>(version))
                         + (unqualifiedFlag ? " (unqualified flag)"
                                            : " (BL payload)"));
            if (!built)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
            FieldCodecProbe parsed;
            const bool read = parsed.parseDwg(version, &input, frame.handleBits);
            const bool payloadRetained = unqualifiedFlag
                ? parsed.m_value.m_value.type() == DRW_Variant::INVALID
                : parsed.m_value.m_value.type() == DRW_Variant::INTEGER
                    && parsed.m_value.m_value.i_val() == 42;
            const bool complete = !unqualifiedFlag;
            t.expect(read && input.isGood()
                         && parsed.hasCompleteDwgPayload() == complete
                         && parsed.isDwgPayloadValid(version) == complete
                         && parsed.m_value.m_dataType == 0 && payloadRetained,
                     "FIELD kUnknown BL transport is retained while "
                     "unqualified flag framing remains refused for "
                         + std::to_string(static_cast<int>(version)));
            dwgBufferW body, strings, handles;
            const bool encoded = parsed.encodeDwg(
                version, &body, &strings, &handles);
            t.expect(encoded == complete
                         && (complete
                                 ? body.bitCount() > 0
                                 : body.bitCount() == 0
                                       && strings.bitCount() == 0
                                       && handles.bitCount() == 0),
                     "FIELD writer preserves known kUnknown BL transport and "
                     "refuses unqualified flag framing for "
                         + std::to_string(static_cast<int>(version)));
        }
    }

    for (const DRW::Version version : {DRW::AC1018}) {
        FieldFrame frame;
        const bool built = makeFieldFrame(
            false, false, frame, false, false, false, false, version,
            false, false, false, 0, 0, 0, -1, 1024, true);
        t.expect(built,
                 "legacy FIELD kUnknown BL frame builds for "
                     + std::to_string(static_cast<int>(version)));
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        dwgBufferW body, strings, handles;
        const bool encoded = parsed.encodeDwg(version, &body, &strings, &handles);
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload(),
                 "legacy FIELD kUnknown BL frame parses completely for "
                     + std::to_string(static_cast<int>(version)));
        t.expect(parsed.isDwgPayloadValid(version)
                     && parsed.m_value.m_dataType == 0
                     && parsed.m_value.m_value.type() == DRW_Variant::INTEGER
                     && parsed.m_value.m_value.i_val() == 42,
                 "legacy FIELD kUnknown BL value is retained for "
                     + std::to_string(static_cast<int>(version)));
        t.expect(encoded && body.bitCount() > 0,
                 "legacy FIELD kUnknown BL payload re-encodes for "
                     + std::to_string(static_cast<int>(version)));
    }

    for (const DRW::Version version : {DRW::AC1021, DRW::AC1024}) {
        FieldFrame suppressedFrame;
        const bool built = makeFieldFrame(
            false, false, suppressedFrame, false, false, false, false,
            version, false, true, false, 0, 0, 0, 0x03);
        t.expect(built,
                 "FIELD kUnknown payload-suppressed frame builds for "
                     + std::to_string(static_cast<int>(version)));
        if (!built)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(suppressedFrame.bytes.data(),
                        suppressedFrame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(
            version, &input, suppressedFrame.handleBits);
        dwgBufferW body, strings, handles;
        const bool encoded = parsed.encodeDwg(
            version, &body, &strings, &handles);
        FieldCodecProbe expected;
        expected.parentHandle = 0xA200u;
        expected.setDwgCommonObjectState(0, 1, false);
        expected.m_evaluatorId = "ACAD";
        expected.m_fieldCode = "GENERATED_FIELD";
        expected.m_evaluationStatusFlags = 2;
        expected.m_value.m_formatFlags = 0x03;
        expected.m_value.m_dataType = 0;
        expected.m_value.m_unitType = 12;
        expected.m_valueString = "42";
        expected.m_valueStringLength = 2;
        dwgBufferW expectedBody, expectedStrings, expectedHandles;
        const bool expectedEncoded = expected.encodeDwg(
            version, &expectedBody, &expectedStrings, &expectedHandles);
        const bool exactStreams = expectedEncoded
            && body.bitCount() == expectedBody.bitCount()
            && body.data() == expectedBody.data()
            && strings.bitCount() == expectedStrings.bitCount()
            && strings.data() == expectedStrings.data()
            && handles.bitCount() == expectedHandles.bitCount()
            && handles.data() == expectedHandles.data();
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                     && parsed.isDwgPayloadValid(version) && encoded
                     && exactStreams
                     && parsed.m_value.m_formatFlags == 0x03
                     && parsed.m_value.m_dataType == 0
                     && parsed.m_value.m_value.type() == DRW_Variant::INVALID
                     && parsed.m_value.m_dataSize == 0
                     && parsed.m_value.m_rawData.empty()
                     && parsed.m_value.m_handle == 0
                     && parsed.m_value.m_unitType == 12
                     && parsed.m_value.m_formatString.empty()
                     && parsed.m_value.m_valueString.empty()
                     && parsed.m_valueString == "42"
                     && parsed.m_valueStringLength == 2,
                 "FIELD kUnknown suppressed payload retains only its bounded "
                 "transport profile for "
                     + std::to_string(static_cast<int>(version)));
    }

    for (const DRW::Version version : {
             DRW::AC1015, DRW::AC1018, DRW::AC1021, DRW::AC1024}) {
        const std::array<std::int32_t, 3> formatFlags{{
            0, version > DRW::AC1018 ? 0x03 : 0,
            version > DRW::AC1018 ? 0x08 : 0}};
        const std::size_t flagCount = version > DRW::AC1018 ? 3u : 1u;
        for (std::size_t i = 0; i < flagCount; ++i) {
            FieldCodecProbe constructed;
            constructed.setDwgCommonObjectState(0, 1, false);
            constructed.m_evaluatorId = "ACAD";
            constructed.m_fieldCode = "UNKNOWN_CAD_VALUE";
            constructed.m_value.m_formatFlags = formatFlags[i];
            constructed.m_value.m_dataType = 0;
            if (constructed.m_value.hasDwgFieldPayload(version))
                constructed.m_value.m_value.addInt(91, 42);
            constructed.m_value.m_unitType = 12;
            constructed.m_valueString = "42";
            constructed.m_valueStringLength = 2;

            dwgBufferW body, strings, handles;
            const bool valid = constructed.isDwgPayloadValid(version);
            const bool encoded = constructed.encodeDwg(
                version, &body, &strings, &handles);
            const bool transportSupported = formatFlags[i] == 0
                || (version > DRW::AC1018 && formatFlags[i] == 0x03);
            t.expect(valid == transportSupported
                         && encoded == transportSupported
                         && (transportSupported
                                 ? body.bitCount() > 0
                                 : body.bitCount() == 0
                                       && strings.bitCount() == 0
                                       && handles.bitCount() == 0),
                     "FIELD writer preserves bounded kUnknown type 0 "
                     "transport for "
                         + std::to_string(static_cast<int>(version))
                         + ((formatFlags[i] & 0x08) != 0
                                ? " with an unqualified format flag"
                                : ((formatFlags[i] & 0x01) != 0
                                       ? " with a suppressed payload"
                                       : " with a BL payload")));
        }
    }

    FieldCodecProbe malformed;
    malformed.setDwgCommonObjectState(0, 1, false);
    malformed.m_evaluatorId = "ACAD";
    malformed.m_fieldCode = "UNKNOWN_CAD_VALUE_WITH_EXTRA_BYTES";
    malformed.m_value.m_dataType = 0;
    malformed.m_value.m_value.addInt(91, 42);
    malformed.m_value.m_dataSize = 1u;
    malformed.m_value.m_rawData = {0x2Au};
    malformed.m_value.m_unitType = 12;
    dwgBufferW malformedBody, malformedStrings, malformedHandles;
    t.expect(!malformed.isDwgPayloadValid(DRW::AC1021)
                 && !malformed.encodeDwg(DRW::AC1021, &malformedBody,
                                          &malformedStrings,
                                          &malformedHandles)
                 && malformedBody.bitCount() == 0
                 && malformedStrings.bitCount() == 0
                 && malformedHandles.bitCount() == 0,
             "FIELD kUnknown BL writer refuses extra data it cannot encode");
}

void testFieldOversizedChildValueCount(TestContext& t) {
    FieldFrame validFrame;
    const bool validBuilt = makeFieldFrame(false, false, validFrame);
    t.expect(validBuilt, "AC1021 FIELD valid control frame builds");
    if (validBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer input(validFrame.bytes.data(), validFrame.bytes.size(),
                        &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(DRW::AC1021, &input,
                                          validFrame.handleBits);
        t.expect(read && input.isGood() && parsed.hasCompleteDwgPayload()
                     && parsed.handle == 0xA100u
                     && parsed.parentHandle == 0xA200u
                     && parsed.m_valueString == "42"
                     && parsed.m_valueStringLength == 2,
                 "AC1021 FIELD valid control decodes as a complete typed value");
    }

    FieldFrame oversizedFrame;
    const bool oversizedBuilt = makeFieldFrame(true, false, oversizedFrame);
    t.expect(oversizedBuilt,
             "AC1021 FIELD oversized child-count control frame builds");
    if (oversizedBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer input(oversizedFrame.bytes.data(), oversizedFrame.bytes.size(),
                        &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(DRW::AC1021, &input,
                                          oversizedFrame.handleBits);
        t.expect(read && input.isGood() && !parsed.hasCompleteDwgPayload()
                     && parsed.handle == 0xA100u
                     && parsed.parentHandle == 0xA200u
                     && parsed.m_childValues.empty(),
                 "AC1021 FIELD bounded oversized count downgrades to an incomplete shell");
    }

    FieldFrame truncatedFrame;
    const bool truncatedBuilt = makeFieldFrame(false, true, truncatedFrame);
    t.expect(truncatedBuilt,
             "AC1021 FIELD missing child-count control frame builds");
    if (truncatedBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer input(truncatedFrame.bytes.data(), truncatedFrame.bytes.size(),
                        &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(DRW::AC1021, &input,
                                          truncatedFrame.handleBits);
        t.expect(!read && !input.isGood()
                     && !parsed.hasCompleteDwgPayload(),
                 "AC1021 FIELD truncated count remains a structural failure");
    }

    FieldFrame unknownValueFrame;
    const bool unknownValueBuilt =
        makeFieldFrame(false, false, unknownValueFrame, true);
    t.expect(unknownValueBuilt,
             "AC1021 FIELD unknown child-value control frame builds");
    if (unknownValueBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer input(unknownValueFrame.bytes.data(),
                        unknownValueFrame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(DRW::AC1021, &input,
                                          unknownValueFrame.handleBits);
        t.expect(read && input.isGood() && !parsed.hasCompleteDwgPayload()
                     && parsed.handle == 0xA100u
                     && parsed.parentHandle == 0xA200u
                     && parsed.m_childValues.empty(),
                 "AC1021 FIELD unknown child-value kind downgrades to an incomplete shell");
    }

    FieldFrame negativeCountFrame;
    const bool negativeCountBuilt =
        makeFieldFrame(false, false, negativeCountFrame, false, true);
    t.expect(negativeCountBuilt,
             "AC1021 FIELD negative child-value count control frame builds");
    if (negativeCountBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1021, false);
        dwgBuffer input(negativeCountFrame.bytes.data(),
                        negativeCountFrame.bytes.size(), &codec);
        FieldCodecProbe parsed;
        const bool read = parsed.parseDwg(DRW::AC1021, &input,
                                          negativeCountFrame.handleBits);
        t.expect(read && input.isGood() && !parsed.hasCompleteDwgPayload()
                     && parsed.handle == 0xA100u
                     && parsed.parentHandle == 0xA200u
                     && parsed.m_childValues.empty(),
                 "AC1021 FIELD negative bounded count downgrades without allocation");
    }
}

void testBackgroundHandleWidths(TestContext& t) {
    struct Case {
        std::uint64_t reference;
        std::uint8_t width;
        std::uint8_t role;
        bool accepted;
    };
    const Case cases[] = {
        {UINT64_C(0x10000A500), 5, DRW::DwgHardPointer, false},
        {UINT64_C(0x100000000), 5, DRW::DwgNullReference, false},
        {UINT64_C(0xA500), 5, DRW::DwgHardPointer, true},
        {UINT64_C(0xA500), 2, DRW::DwgSoftPointer, true},
        {0, 0, DRW::DwgNullReference, true},
    };
    for (const auto version : {DRW::AC1021, DRW::AC1024,
                               DRW::AC1027, DRW::AC1032}) {
        for (const auto kind : {DRW_Background::Ibl, DRW_Background::Skylight}) {
            BackgroundCodecProbe source;
            source.handle = 0xA100u;
            source.parentHandle = 0xA200u;
            source.setDwgCommonObjectState(0, 1, false);
            source.m_kind = kind;
            source.m_classVersion = 1;
            source.m_secondaryBackgroundHandle = 0xA500u;
            source.m_sunHandle = 0xA500u;
            const auto type = kind == DRW_Background::Ibl
                ? DRW_Background::kDwgClassNumIbl
                : DRW_Background::kDwgClassNumSkylight;
            BackgroundCodecProbe parsed;
            parsed.m_kind = kind;
            for (const auto& item : cases) {
                BackgroundFrame frame;
                const bool built = makeBackgroundFrame(
                    version, type, source, frame, item.reference, item.width,
                    item.role);
                t.expect(built, "BACKGROUND width vector builds");
                if (!built) continue;
                dwgBuffer wire(frame.bytes.data(), frame.bytes.size());
                const bool positioned = setBitPosition(wire, frame.objectEndBit);
                (void)wire.getHandle(); // common owner
                const dwgHandle target = wire.getHandle();
                t.expect(positioned && wire.isGood()
                             && target.ref64 == item.reference
                             && target.rawCode == item.role,
                         "BACKGROUND selected wire reference is exact");
                DRW_TextCodec codec; codec.setVersion(version, false);
                dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
                const bool ok = parsed.parseDwg(version, &input, frame.handleBits);
                t.expect(ok == item.accepted,
                         "BACKGROUND refuses unrepresentable reference");
                if (ok) {
                    const auto ref = kind == DRW_Background::Ibl
                        ? parsed.m_secondaryBackgroundHandle : parsed.m_sunHandle;
                    t.expect(ref == item.reference && parsed.parentHandle == 0xA200u,
                             "BACKGROUND retains representable target and owner");
                } else {
                    t.expect(!input.isGood() && parsed.handle == 0u
                                 && parsed.m_secondaryBackgroundHandle == 0u
                                 && parsed.m_sunHandle == 0u,
                             "BACKGROUND clears refused frame");
                }
            }
        }
    }
}

void testBackgroundFileRoles(TestContext& t) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    for (int revision : {0, 1}) {
        for (auto kind : {DRW_Background::Solid, DRW_Background::Gradient, DRW_Background::GroundPlane,
                          DRW_Background::Image, DRW_Background::Ibl, DRW_Background::Skylight}) {
            BackgroundCodecProbe bg;
            bg.handle = 0xA100u;
            bg.parentHandle = 0xA200u;
            bg.m_classVersion = revision;
            bg.m_kind = kind;
            bg.m_colorTop = bg.m_colorMiddle = static_cast<int>(0xC2010203u);
            bg.m_colorSkyZenith = bg.m_colorSkyHorizon = static_cast<int>(0xC3000101u);
            bg.m_colorUndergroundHorizon = static_cast<int>(0xC0000000u);
            bg.m_colorUndergroundAzimuth = static_cast<int>(0xC1000000u);
            bg.m_colorNear = static_cast<int>(0xC5000000u);
            DRW_Header header;
            dwgWriter24 writer(nullptr, &header);
            if (kind <= DRW_Background::GroundPlane) {
                auto& color = kind == DRW_Background::Solid ? bg.m_solidColor
                    : kind == DRW_Background::Gradient ? bg.m_colorBottom : bg.m_colorFar;
                const auto before = writer.buffer();
                for (auto word : {0x00010203u, 0xC3000102u, 0xC6000000u, 0xFF010203u}) {
                    color = static_cast<int>(word);
                    std::uint16_t ordinal = 0;
                    t.expect(!writer.writeBackground(bg) && writer.buffer() == before
                                 && !writer.getDwgClassInstanceClass(bg.handle, ordinal)
                                 && static_cast<unsigned>(color) == word,
                             "invalid raw background color refused before frame and class admission");
                }
                color = revision ? static_cast<int>(0xC2000000u) : static_cast<int>(0xC3000007u);
            }
            const bool linked = kind == DRW_Background::Ibl || kind == DRW_Background::Skylight;
            dwgBufferW body(&codec), strings(&codec), handles(&codec);
            const auto& refs = handles.handleOccurrences();
            DRW::DwgObjectFrameReceipt receipt;
            const auto& wire = receipt.occurrences;
            t.expect(bg.encodeDwg(DRW::AC1024, &body, &strings, &handles)
                         && refs.size() == (linked ? 3u : 2u) && !refs[1].code && !refs.back().code
                         && writer.writeBackground(bg) && writer.getLastDwgObjectFrame(receipt)
                         && wire.size() == refs.size() + 1u && wire[1].token.reference == bg.parentHandle
                         && wire[2].token.code == 3u && !wire[2].token.reference
                         && (!linked || (wire.back().token.code == 5u && !wire.back().token.reference)),
                     "BACKGROUND file roles, retry and standalone nulls");
        }
    }
}

void testBackgroundObjectHandleStream(TestContext& t) {
    testBackgroundFileRoles(t);
    testBackgroundHandleWidths(t);
    constexpr DRW::Version version = DRW::AC1024;
    constexpr std::uint32_t objectHandle = 0xA100u;
    constexpr std::uint32_t parentHandle = 0xA200u;
    constexpr std::uint32_t reactorHandle = 0xA300u;
    constexpr std::uint32_t linkedHandle = 0xA500u;

    for (const auto kind : {DRW_Background::Ibl,
                            DRW_Background::Skylight}) {
        BackgroundCodecProbe source;
        source.handle = objectHandle;
        source.parentHandle = parentHandle;
        source.reactorHandles = {reactorHandle};
        source.setDwgCommonObjectState(1, 1, false);
        source.m_kind = kind;
        source.m_classVersion = 1;
        if (kind == DRW_Background::Ibl) {
            source.m_iblName = "LOCAL_IBL_HANDLE_STREAM";
            source.m_enabled = true;
            source.m_displayImage = false;
            source.m_rotation = 0.375;
            source.m_secondaryBackgroundHandle = linkedHandle;
        } else {
            source.m_sunHandle = linkedHandle;
        }

        const std::uint16_t objectType = kind == DRW_Background::Ibl
            ? DRW_Background::kDwgClassNumIbl
            : DRW_Background::kDwgClassNumSkylight;
        BackgroundFrame frame;
        const bool built = makeBackgroundFrame(version, objectType, source,
                                               frame);
        const std::string label = kind == DRW_Background::Ibl
            ? "AC1024 IBL_BACKGROUND" : "AC1024 SKYLIGHT_BACKGROUND";
        t.expect(built, label + " generated object frame builds");
        if (!built)
            continue;

        dwgBuffer wire(frame.bytes.data(), frame.bytes.size());
        bool positioned = wire.setPosition(frame.objectEndBit >> 3);
        if (positioned) {
            wire.setBitPos(static_cast<std::uint8_t>(
                frame.objectEndBit & 7u));
            positioned = wire.isGood();
        }
        const dwgHandle owner = wire.getHandle();
        const dwgHandle reactor = wire.getHandle();
        const dwgHandle classHandle = wire.getHandle();
        t.expect(positioned && wire.isGood()
                     && owner.code == DRW::DwgSoftPointer
                     && owner.ref == parentHandle
                     && reactor.code == DRW::DwgSoftPointer
                     && reactor.ref == reactorHandle
                     && classHandle.code == DRW::DwgHardPointer
                     && classHandle.ref == linkedHandle,
                 label + " emits the typed handle after common owner/reactor handles");

        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        BackgroundCodecProbe parsed;
        parsed.m_kind = kind;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        const bool linkMatches = kind == DRW_Background::Ibl
            ? parsed.m_secondaryBackgroundHandle == linkedHandle
            : parsed.m_sunHandle == linkedHandle;
        t.expect(read && parsed.handle == objectHandle
                     && parsed.parentHandle == parentHandle
                     && parsed.reactorHandles
                         == std::vector<std::uint32_t>{reactorHandle}
                     && parsed.m_kind == kind && parsed.m_classVersion == 1
                     && linkMatches,
                 label + " reads the bounded class-specific handle-stream reference");
        if (kind == DRW_Background::Ibl)
            t.expect(read && parsed.m_iblName == source.m_iblName
                         && parsed.m_enabled && !parsed.m_displayImage
                         && parsed.m_rotation == source.m_rotation,
                     "AC1024 IBL string/body fields remain separate from handles");
    }
}

void testVisualStyleSourceMetadata(TestContext& t) {
    for (const auto version : {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        dwgBufferW literal, text, links;
        literalStyleBody(version, literal, text);
        for (std::uint32_t ref : {0xA200u, 0xA201u, 0xA202u}) {
            dwgHandle h;
            h.code = ref == 0xA202u ? DRW::DwgHardOwnership : DRW::DwgSoftPointer;
            h.ref = ref;
            links.putHandle(h);
        }
        auto frame = styleFrame(version, literal, text, links);
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        VisualStyleCodecProbe parsed;
        const bool read = parsed.parseDwg(version, &input, frame.handleBits);
        t.expect(read && parsed.m_bodyDecoded && parsed.parentHandle == 0xA200u
                     && parsed.reactorHandles == std::vector<std::uint32_t>{0xA201u}
                     && parsed.xDictHandle == 0xA202u,
                 "literal VISUALSTYLE preserves bounded body and common links");
        if (!read) continue;
        const auto& source = parsed.m_body.m_encoding;
        const auto properties = version >= DRW::AC1027 ? 58u : 28u;
        const auto colors = version >= DRW::AC1027 ? 8u : 5u;
        t.expect(source.companionCount == properties && source.colorCount == colors,
                 "VISUALSTYLE source metadata has exact versioned counts");
        std::size_t colorOrdinal = 0;
        for (std::size_t i = 0; i < properties; ++i) {
            t.expect(kStyleSlots[i].name != nullptr,
                     "VISUALSTYLE slot descriptor has a model destination");
            if (kStyleSlots[i].field == StyleField::Color) {
                t.expect(colorOrdinal < source.colorCount
                             && visualStyleSlotValue(parsed.m_body, i)
                                 == source.colors[colorOrdinal].normalizedIndex,
                         std::string("VISUALSTYLE CMC maps to typed field ")
                             + kStyleSlots[i].name);
                ++colorOrdinal;
            } else if (kStyleSlots[i].field == StyleField::Text) {
                t.expect(i == 54u && parsed.m_body.strokes == "local-strokes.tif",
                         std::string("VISUALSTYLE text maps to typed field ")
                             + kStyleSlots[i].name);
            } else {
                const auto actual = visualStyleSlotValue(parsed.m_body, i);
                const auto expected = literalStyleSlotValue(i);
                t.expect(std::isfinite(actual)
                             && std::fabs(actual - expected) < 1e-12,
                         std::string("VISUALSTYLE primitive maps to typed field ")
                             + kStyleSlots[i].name);
            }
        }
        t.expect(colorOrdinal == colors,
                 "VISUALSTYLE CMC descriptor count matches retained color metadata");
        for (std::size_t i = 0; i < properties; ++i)
            t.expect(source.companions[i] == styleCompanion(i),
                     "VISUALSTYLE retains each nonconstant BS companion");
        for (std::size_t i = 0; i < colors; ++i)
            t.expect(source.colors[i].present && source.colors[i].modern
                         && source.colors[i].rawIndex == kStyleColorIndexes[i]
                         && source.colors[i].rawRgb == kStyleColorWords[i]
                         && source.colors[i].flags == (i == 0u ? 3u : 0u),
                     "VISUALSTYLE retains CMC index, method/RGB and flags");
        t.expect(source.colors[0].name == "STYLE-\xCE\xA9"
                     && source.colors[0].bookName == "LOCAL_BOOK"
                     && parsed.m_body.faceMonoColor == 256
                     && parsed.m_body.edgeColor == 7
                     && source.colors[3].rawRgb == 0xC5000007u
                     && source.colors[3].normalizedIndex == 7
                     && parsed.m_body.edgeObscuredColor == 256
                     && source.hasSourceIsolines && source.sourceIsolines == 3,
                 "owned CMC names and C5 identity coexist with normalized views");
        dwgBufferW encoded, encodedText, encodedLinks;
        t.expect(parsed.encodeDwg(version, &encoded, &encodedText, &encodedLinks)
                     && encoded.bitCount() == literal.bitCount()
                     && encoded.data() == literal.data()
                     && encodedText.bitCount() == text.bitCount()
                     && encodedText.data() == text.data()
                     && encodedLinks.data() == links.data(),
                 "VISUALSTYLE encoder preserves literal property/color/string bits");
        for (const std::string name : {"count", "stale-companions", "stale-colors", "name-flags"}) {
            auto invalid = parsed;
            if (name == "count") invalid.m_body.m_encoding.companionCount = 27u;
            if (name == "stale-companions") invalid.m_body.m_encoding.companionCount = 0u;
            if (name == "stale-colors") invalid.m_body.m_encoding.colorCount = 0u;
            if (name == "name-flags") invalid.m_body.m_encoding.colors[0].flags = 0u;
            dwgBufferW rejected, rejectedText, rejectedLinks;
            rejected.putRawChar8(0xA5u);
            t.expect(!invalid.encodeDwg(version, &rejected, &rejectedText, &rejectedLinks)
                         && rejected.data() == std::vector<std::uint8_t>{0xA5u}
                         && rejectedText.data().empty() && rejectedLinks.data().empty(),
                     "invalid VISUALSTYLE metadata refuses before buffer mutation: " + name);
        }
        if (version >= DRW::AC1027) {
            dwgBufferW rejected, rejectedText, rejectedLinks;
            t.expect(!parsed.encodeDwg(DRW::AC1024, &rejected, &rejectedText, &rejectedLinks)
                         && rejected.data().empty() && rejectedText.data().empty()
                         && rejectedLinks.data().empty(),
                     "VISUALSTYLE downgrade cannot discard captured expansion metadata");
        } else {
            dwgBufferW upgradedBody, upgradedText, upgradedLinks;
            const bool upgraded = parsed.encodeDwg(DRW::AC1027, &upgradedBody,
                                                    &upgradedText, &upgradedLinks);
            t.expect(upgraded, "VISUALSTYLE explicit 28-to58 upgrade keeps the source prefix");
            if (upgraded) {
                auto upgradedFrame = styleFrame(DRW::AC1027, upgradedBody,
                                                upgradedText, upgradedLinks);
                DRW_TextCodec modernCodec;
                modernCodec.setVersion(DRW::AC1027, false);
                dwgBuffer upgradedInput(upgradedFrame.bytes.data(),
                                        upgradedFrame.bytes.size(), &modernCodec);
                VisualStyleCodecProbe readback;
                const bool reopened = readback.parseDwg(DRW::AC1027, &upgradedInput,
                                                        upgradedFrame.handleBits);
                t.expect(reopened && readback.m_body.m_encoding.companionCount == 58u
                             && readback.m_body.m_encoding.colorCount == 8u,
                         "VISUALSTYLE upgraded source has a complete modern metadata profile");
                if (reopened) {
                    for (std::size_t i = 0; i < 58u; ++i)
                        t.expect(readback.m_body.m_encoding.companions[i]
                                     == (i < 28u ? styleCompanion(i) : 0u),
                                 "VISUALSTYLE upgrade retains operations and authors only new defaults");
                    t.expect(readback.m_body.m_encoding.colors[0].rawRgb == kStyleColorWords[0]
                                 && readback.m_body.m_encoding.colors[0].name == "STYLE-\xCE\xA9"
                                 && readback.m_body.m_encoding.colors[2].rawRgb == kStyleColorWords[2],
                             "VISUALSTYLE upgrade cannot replace captured RGB/names/unknown CMC");
                }
            }
        }
        for (const bool sameValue : {false, true}) {
            auto changed = parsed;
            if (sameValue) changed.m_body.m_encoding.colors[0].present = false;
            else changed.m_body.faceMonoColor = 42;
            dwgBufferW newBody, newText, newLinks;
            const bool written = changed.encodeDwg(version, &newBody, &newText, &newLinks);
            t.expect(written, "explicit legacy color edit is representable");
            if (written) {
                auto updated = styleFrame(version, newBody, newText, newLinks);
                dwgBuffer updatedInput(updated.bytes.data(), updated.bytes.size(), &codec);
                VisualStyleCodecProbe readback;
                t.expect(readback.parseDwg(version, &updatedInput, updated.handleBits)
                             && readback.m_body.faceMonoColor == (sameValue ? 256 : 42)
                             && readback.m_body.m_encoding.colors[0].rawRgb
                                  == (sameValue ? 0xC0000000u : 0xC300002Au)
                             && readback.m_body.m_encoding.colors[0].name.empty()
                             && changed.m_body.m_encoding.colors[0].name == "STYLE-\xCE\xA9",
                         "color replacement neither replays stale RGB nor mutates caller metadata");
            }
        }
        auto foregroundEdited = parsed;
        foregroundEdited.m_body.edgeColor = 8;
        dwgBufferW foregroundEditBody, foregroundEditText,
            foregroundEditLinks;
        const bool foregroundEditWritten = foregroundEdited.encodeDwg(
            version, &foregroundEditBody, &foregroundEditText,
            &foregroundEditLinks);
        t.expect(foregroundEditWritten,
                 "edited VISUALSTYLE C5 scalar color is representable");
        if (foregroundEditWritten) {
            auto foregroundEditFrame = styleFrame(
                version, foregroundEditBody, foregroundEditText,
                foregroundEditLinks);
            dwgBuffer foregroundEditInput(foregroundEditFrame.bytes.data(),
                                          foregroundEditFrame.bytes.size(),
                                          &codec);
            VisualStyleCodecProbe foregroundEditReadback;
            const bool foregroundEditRead = foregroundEditReadback.parseDwg(
                version, &foregroundEditInput, foregroundEditFrame.handleBits);
            t.expect(foregroundEditRead
                         && foregroundEditReadback.m_body.edgeColor == 8
                         && foregroundEditReadback.m_body.m_encoding.colors[3]
                                .rawRgb == 0xC3000008u,
                     "editing C5 scalar emits canonical ACI without stale method replay");
        }
        auto copied = parsed;
        parsed.reset();
        t.expect(parsed.m_body.m_encoding.colorCount == 0u
                     && parsed.m_body.m_encoding.companionCount == 0u
                     && copied.m_body.m_encoding.colors[0].name == "STYLE-\xCE\xA9",
                 "VISUALSTYLE source metadata copies own strings and reset detaches state");
        dwgBufferW shortBody, shortText;
        literalStyleBody(version, shortBody, shortText, true);
        auto shortFrame = styleFrame(version, shortBody, shortText, links);
        dwgBuffer shortInput(shortFrame.bytes.data(), shortFrame.bytes.size(), &codec);
        t.expect(!copied.parseDwg(version, &shortInput, shortFrame.handleBits)
                     && !copied.m_bodyDecoded
                     && copied.m_body.m_encoding.companionCount == 0u
                     && copied.m_body.m_encoding.colorCount == 0u,
                 "truncated final companion cannot borrow string/handle bytes or publish metadata");
        dwgBuffer retry(frame.bytes.data(), frame.bytes.size(), &codec);
        t.expect(copied.parseDwg(version, &retry, frame.handleBits)
                     && copied.m_body.m_encoding.companionCount == properties,
                 "VISUALSTYLE parser accepts corrected same-object retry");

        dwgBufferW cappedBody, cappedText;
        literalStyleBody(version, cappedBody, cappedText, false, 6001);
        auto capped = styleFrame(version, cappedBody, cappedText, links);
        dwgBuffer cappedInput(capped.bytes.data(), capped.bytes.size(), &codec);
        VisualStyleCodecProbe cappedStyle;
        const bool cappedRead = cappedStyle.parseDwg(version, &cappedInput, capped.handleBits);
        dwgBufferW refused, refusedText, refusedLinks;
        t.expect(cappedRead && cappedStyle.m_body.edgeIsolines == 5000
                     && cappedStyle.m_body.m_encoding.sourceIsolines == 6001
                     && !cappedStyle.encodeDwg(version, &refused, &refusedText, &refusedLinks)
                     && refused.data().empty() && refusedText.data().empty()
                     && refusedLinks.data().empty(),
                 "bounded legacy isoline view retains source value and refuses silent clamp export");
        if (cappedRead) {
            cappedStyle.m_body.edgeIsolines = 3;
            t.expect(cappedStyle.encodeDwg(version, &refused, &refusedText, &refusedLinks),
                     "explicit safe isoline replacement permits corrected same-object retry");
        }
    }

    dwgBufferW legacyBody, legacyText, legacyLinks;
    literalAc1021VisualStyleBody(legacyBody, legacyText);
    for (const std::uint32_t ref : {0xA200u, 0xA201u, 0xA202u}) {
        dwgHandle handle;
        handle.code = ref == 0xA202u
            ? DRW::DwgHardOwnership : DRW::DwgSoftPointer;
        handle.ref = ref;
        legacyLinks.putHandle(handle);
    }
    const VisualStyleFrame legacyFrame = styleFrame(
        DRW::AC1021, legacyBody, legacyText, legacyLinks);
    DRW_TextCodec legacyCodec;
    legacyCodec.setVersion(DRW::AC1021, false);
    dwgBuffer legacyInput(legacyFrame.bytes.data(), legacyFrame.bytes.size(),
                          &legacyCodec);
    VisualStyleCodecProbe legacyParsed;
    const bool legacyRead = legacyParsed.parseDwg(
        DRW::AC1021, &legacyInput, legacyFrame.handleBits);
    t.expect(legacyRead, "literal AC1021 VISUALSTYLE parses");
    t.expect(legacyParsed.m_bodyDecoded,
             "literal AC1021 VISUALSTYLE body is complete");
    t.expect(legacyParsed.m_body.hasLegacyReserved
                 && legacyParsed.m_body.legacyReserved == 12.5,
             "literal AC1021 VISUALSTYLE retains its reserved double");
    t.expect(legacyParsed.m_body.internalOnly
                 && legacyParsed.m_body.m_encoding.colorCount == 5u,
             "literal AC1021 VISUALSTYLE retains internal-only and CMC fields");
    if (legacyRead) {
        dwgBufferW replayBody, replayText, replayLinks;
        const bool replayed = legacyParsed.encodeDwg(
            DRW::AC1021, &replayBody, &replayText, &replayLinks);
        t.expect(replayed && replayBody.bitCount() == legacyBody.bitCount()
                     && replayBody.data() == legacyBody.data()
                     && replayText.bitCount() == legacyText.bitCount()
                     && replayText.data() == legacyText.data()
                     && replayLinks.data() == legacyLinks.data(),
                 "AC1021 VISUALSTYLE encoder replays the literal reserved-double bits");
    }
}
}
