namespace {
bool makeAssociativeActionFrame(DRW::Version version, std::int16_t groupCode,
                                AssociativeActionFrame& frame) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), body(&codec), strings(&codec), handles(&codec);

    body.putBitShort(2u); // action class version
    body.putBitLong(0); // geometry status
    body.putBitLong(0); // action index
    body.putBitLong(0); // maximum dependency index
    body.putBitLong(0); // dependency count
    body.putBitShort(0u); // owned-parameter version
    body.putBitLong(0); // owned parameter count
    body.putBitShort(0u); // value-parameter version
    body.putBitLong(1); // value parameter count
    body.putBitLong(1); // parameter ID
    strings.putVariableText(version, "generated-value");
    const bool stringVariant = groupCode == 1 || groupCode == 1000
        || groupCode == 1005 || groupCode == 101;
    const bool handleVariant = groupCode == 5 || groupCode == 105
        || (groupCode >= 320 && groupCode <= 329)
        || (groupCode >= 390 && groupCode <= 399);
    if (stringVariant)
        strings.putVariableText(version, "generated-variant");
    body.putBitLong(0); // ignored value-parameter field
    body.putBitLong(1); // one variant
    frame.valueCodeStartBit = body.bitCount();
    body.putSBitShort(groupCode);
    if (groupCode == 40) {
        body.putBitDouble(42.5);
    } else if (groupCode == 70) {
        body.putBitShort(12u);
    } else if (groupCode == 90 || (groupCode >= 80 && groupCode <= 89)) {
        body.putBitLong(1234);
    } else if (groupCode >= 150 && groupCode <= 159) {
        body.putBitLongLong(1234u); // Counterfactual legacy Int64 guess only.
    } else if (groupCode >= 240 && groupCode <= 269) {
        body.put3BitDouble(DRW_Coord{1.0, 2.0, 3.0});
    } else if (groupCode >= 280 && groupCode <= 289) {
        body.putRawChar8(0x5Au); // Complete generic RC value, not producer evidence.
    }
    frame.bodySentinelBit = body.bitCount();
    body.put3Bits(0b101u);

    object.putObjType(version, 1u);
    dwgHandle objectHandle;
    objectHandle.ref = 0xA100u;
    object.putHandle(objectHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension dictionary
    if (version > DRW::AC1024)
        object.putBit(0u); // no AcDs data
    frame.bodyStartBit = object.bitCount();
    appendBits(object, body);
    frame.valueCodeStartBit += frame.bodyStartBit;
    frame.bodySentinelBit += frame.bodyStartBit;
    object.alignToByte();

    dwgBufferW text = strings;
    text.alignToByte();
    object.putBytes(text.data().data(), text.size());
    for (int i = 0; i < 7; ++i)
        object.putBit(0u);
    object.putRawShort16(static_cast<std::uint16_t>(text.size() * 8u + 7u));
    object.putBit(1u);

    const auto putHandle = [&handles](std::uint8_t code, std::uint32_t ref) {
        dwgHandle value;
        value.code = code;
        value.size = 2;
        value.ref = ref;
        value.ref64 = ref;
        handles.putHandle(value);
    };
    putHandle(DRW::DwgSoftPointer, 0xA200u); // common owner
    putHandle(DRW::DwgSoftPointer, 0xA201u); // owning network
    putHandle(DRW::DwgSoftPointer, 0xA202u); // action body
    if (handleVariant)
        putHandle(DRW::DwgSoftPointer, 0xA205u); // typed value
    putHandle(DRW::DwgSoftPointer, 0xA203u); // associated value
    putHandle(DRW::DwgSoftPointer, 0xA204u); // value parameter
    handles.alignToByte();

    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    appendBits(object, handles);
    frame.bytes = object.data();
    return object.isGood();
}

struct AssociativeParamFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t bodySentinelBit {0};
};

bool makeAssociativeParamFrame(DRW::Version version, bool osnap,
                               AssociativeParamFrame& frame,
                               std::int32_t compoundParamCount = 2,
                               bool hasChildParam = true,
                               std::int32_t childId = 9) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), body(&codec), strings(&codec), handles(&codec);

    body.putBitShort(1u); // action-param version
    if (version >= DRW::AC1027)
        body.putBitLong(2); // R2013+ action-param version
    strings.putVariableText(version, "generated-param");
    if (!osnap) {
        body.putBitLong(3); // action-param value
        body.putBitLong(4); // dependency class version
        body.put3BitDouble({1.0, 2.0, 3.0});
    } else {
        body.putBitShort(4u); // compound class version
        body.putBitShort(0u); // reserved short
        body.putBitLong(compoundParamCount);
        body.putBit(hasChildParam ? 1u : 0u);
        if (hasChildParam) {
            body.putBitShort(5u); // child status
            body.putBitLong(childId);
        }
        if (childId != 0) // child id enables its two trailing handles
            body.putBitLong(10); // child tail value
        body.putBitShort(6u); // osnap status
        body.putRawChar8(7u); // osnap mode
        body.putBitDouble(8.5); // parameter
    }
    frame.bodySentinelBit = body.bitCount();
    body.put3Bits(0b101u);

    object.putObjType(version, 1u);
    dwgHandle objectHandle;
    objectHandle.ref = 0xA100u;
    object.putHandle(objectHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension dictionary
    if (version > DRW::AC1024)
        object.putBit(0u); // no AcDs data
    const std::uint64_t bodyStartBit = object.bitCount();
    appendBits(object, body);
    frame.bodySentinelBit += bodyStartBit;
    object.alignToByte();

    dwgBufferW text = strings;
    text.alignToByte();
    object.putBytes(text.data().data(), text.size());
    for (int i = 0; i < 7; ++i)
        object.putBit(0u);
    object.putRawShort16(static_cast<std::uint16_t>(text.size() * 8u + 7u));
    object.putBit(1u);

    const auto putHandle = [&handles](std::uint32_t reference) {
        dwgHandle value;
        value.code = DRW::DwgSoftPointer;
        value.size = 2;
        value.ref = reference;
        value.ref64 = reference;
        handles.putHandle(value);
    };
    dwgHandle owner;
    owner.code = DRW::DwgSoftPointer;
    owner.size = 2;
    owner.ref = 0xA200u;
    owner.ref64 = 0xA200u;
    handles.putHandle(owner);
    if (!osnap) {
        putHandle(0xA201u); // vertex action-param dependency
    } else {
        for (std::int32_t i = 0; i < compoundParamCount; ++i)
            putHandle(0xA201u + static_cast<std::uint32_t>(i));
        if (hasChildParam)
            putHandle(0xA203u); // child parameter
        if (hasChildParam && childId != 0) {
            putHandle(0xA204u); // child ID link 1
            putHandle(0xA205u); // child ID link 2
        }
    }
    handles.alignToByte();

    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    appendBits(object, handles);
    frame.bytes = object.data();
    return object.isGood();
}

bool makeObjectContextFrame(DRW::Version version, const dwgBufferW& body,
                            std::uint8_t commonXDictFlag,
                            ObjectContextFrame& frame,
                            std::uint64_t selectedReference = 0,
                            bool selectBlock = false,
                            int selectedWidth = -1,
                            std::uint8_t selectedRole = DRW::DwgHardPointer,
                            bool includeScale = true) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), handles(&codec);

    // Direct parser vector only: this synthetic object-type prefix is not a
    // claim about the empirically dispatched type code of any producer file.
    object.putObjType(version, 1u);
    const std::uint64_t objectSizeBit = object.bitCount();
    if (version <= DRW::AC1021)
        object.putRawLong32(0u);
    dwgHandle objectHandle;
    objectHandle.ref = 0xA100u;
    object.putHandle(objectHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(commonXDictFlag);
    if (version > DRW::AC1024)
        object.putBit(0u); // AC1027+ common hasDsData

    frame.bodyStartBit = object.bitCount();
    appendBits(object, body);
    frame.bodyEndBit = object.bitCount();

    // A zero-text R2007+ string-stream frame. Account for its exact bit size
    // so the object boundary is byte-aligned without adding body bits that a
    // truncated-shell test could accidentally consume as a missing field.
    const std::uint8_t stringPadding = static_cast<std::uint8_t>(
        (8u - ((frame.bodyEndBit + 17u) & 7u)) & 7u);
    for (std::uint8_t bit = 0; bit < stringPadding; ++bit)
        object.putBit(0u);
    object.putRawShort16(stringPadding);
    object.putBit(1u);
    frame.objectEndBit = object.bitCount();
    if (version <= DRW::AC1021)
        object.patchRawLong32AtBit(objectSizeBit,
                                   static_cast<std::uint32_t>(frame.objectEndBit));

    const auto putHandle = [&handles](std::uint8_t code, std::uint32_t ref) {
        dwgHandle value;
        value.code = code;
        value.ref = ref;
        handles.putHandle(value);
    };
    // Common owner and xdictionary references are absolute control values in
    // this vector; the typed context scale follows the common handle fields.
    putHandle(DRW::DwgSoftPointer, 0xA200u);
    if (commonXDictFlag == 0u)
        putHandle(DRW::DwgHardOwnership, 0xA300u);
    if (includeScale) {
        if (selectedWidth >= 0 && !selectBlock)
            handles.putFixedHandle(selectedRole, static_cast<std::uint8_t>(selectedWidth), selectedReference);
        else
            putHandle(DRW::DwgHardPointer, 0xA400u);
        if (selectedWidth >= 0 && selectBlock)
            handles.putFixedHandle(selectedRole, static_cast<std::uint8_t>(selectedWidth), selectedReference);
        else
            putHandle(DRW::DwgSoftPointer, 0xA500u); // handle-stream sentinel
    }
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max()
        || (frame.objectEndBit & 7u) != 0u)
        return false;

    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    appendBits(object, handles);
    frame.bytes = object.data();
    return object.isGood();
}

bool setBitPosition(dwgBuffer& buffer, std::uint64_t bitOffset) {
    return buffer.setPosition(bitOffset >> 3)
        && (buffer.setBitPos(static_cast<std::uint8_t>(bitOffset & 7u)),
            buffer.isGood());
}

void testMeshDwgCreaseCountGuard(TestContext& t) {
    MeshDwgFrame validFrame;
    const bool validBuilt = makeMeshDwgFrame(1u, validFrame);
    t.expect(validBuilt,
             "AC1024 MESH one-edge/one-crease DWG frame builds");
    if (!validBuilt)
        return;

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    dwgBuffer input(validFrame.bytes.data(), validFrame.bytes.size(), &codec);
    MeshCodecProbe parsed;
    const bool validRead = parsed.parseDwg(
        DRW::AC1024, &input, validFrame.handleBits);
    t.expect(validRead && input.isGood()
                 && parsed.handle == 0xA300u
                 && parsed.vertices.size() == 2u
                 && parsed.vertices[0].x == 0.0
                 && parsed.vertices[0].y == 0.0
                 && parsed.vertices[0].z == 0.0
                 && parsed.vertices[1].x == 1.0
                 && parsed.vertices[1].y == 0.0
                 && parsed.vertices[1].z == 0.0
                 && parsed.faces.empty()
                 && parsed.edges
                     == std::vector<std::pair<std::int32_t, std::int32_t>>{
                         {0, 1}}
                 && parsed.creases == std::vector<double>{0.25}
                 && parsed.unknown == 1,
             "AC1024 MESH reader retains the valid edge and crease value");

    for (std::uint8_t trailingFlags = 0u; trailingFlags <= 3u;
         ++trailingFlags) {
        MeshDwgFrame flagsFrame;
        const bool flagsBuilt = makeMeshDwgFrame(
            1u, flagsFrame, false, 3, trailingFlags);
        t.expect(flagsBuilt, "AC1024 MESH trailing-flag vector builds");
        if (!flagsBuilt)
            continue;
        DRW_TextCodec flagsCodec;
        flagsCodec.setVersion(DRW::AC1024, false);
        dwgBuffer flagsInput(flagsFrame.bytes.data(), flagsFrame.bytes.size(),
                             &flagsCodec);
        MeshCodecProbe flagsParsed;
        const bool flagsRead = flagsParsed.parseDwg(
            DRW::AC1024, &flagsInput, flagsFrame.handleBits);
        const bool observedProfile = trailingFlags == 1u;
        t.expect(observedProfile
                     ? flagsRead && flagsInput.isGood()
                         && flagsParsed.unknown == 1
                         && flagsParsed.handle == 0xA300u
                     : !flagsRead && !flagsInput.isGood()
                         && flagsParsed.handle == DRW::NoHandle
                         && flagsParsed.vertices.empty()
                         && flagsParsed.faces.empty(),
                 observedProfile
                     ? "DWG MESH accepts the cross-reader 10 tail and handle alignment"
                     : "DWG MESH refuses an unqualified trailing-bit pattern atomically");
    }

    MeshDwgFrame faceFrame;
    const bool faceBuilt = makeMeshDwgFrame(0u, faceFrame, true);
    t.expect(faceBuilt,
             "AC1024 MESH one-triangle DWG face vector builds");
    if (faceBuilt) {
        DRW_TextCodec faceCodec;
        faceCodec.setVersion(DRW::AC1024, false);
        dwgBuffer faceInput(faceFrame.bytes.data(), faceFrame.bytes.size(),
                            &faceCodec);
        MeshCodecProbe faceParsed;
        const bool faceRead = faceParsed.parseDwg(
            DRW::AC1024, &faceInput, faceFrame.handleBits);
        t.expect(faceRead && faceInput.isGood()
                     && faceParsed.vertices.size() == 3u
                     && faceParsed.faces
                         == std::vector<std::vector<std::int32_t>>{{0, 1, 2}}
                     && faceParsed.edges
                         == std::vector<std::pair<std::int32_t, std::int32_t>>{
                             {0, 1}}
                     && faceParsed.creases.empty(),
                 "AC1024 MESH face stream decodes after bounded outer-vector reserve");

        MeshDwgFrame shortFaceFrame;
        const bool shortFaceBuilt = makeMeshDwgFrame(
            0u, shortFaceFrame, true, 2);
        t.expect(shortFaceBuilt,
                 "AC1024 MESH two-vertex malformed face vector builds");
        if (shortFaceBuilt) {
            faceParsed.vertices = {DRW_Coord{9.0, 8.0, 7.0}};
            faceParsed.faces = {{0}};
            DRW_TextCodec shortFaceCodec;
            shortFaceCodec.setVersion(DRW::AC1024, false);
            dwgBuffer shortFaceInput(shortFaceFrame.bytes.data(),
                                     shortFaceFrame.bytes.size(),
                                     &shortFaceCodec);
            const bool shortFaceRead = faceParsed.parseDwg(
                DRW::AC1024, &shortFaceInput, shortFaceFrame.handleBits);
            t.expect(!shortFaceRead && !shortFaceInput.isGood()
                         && faceParsed.handle == DRW::NoHandle
                         && faceParsed.vertices.empty()
                         && faceParsed.faces.empty(),
                     "DWG MESH rejects sub-triangle faces and clears partial state");

            DRW_TextCodec faceRetryCodec;
            faceRetryCodec.setVersion(DRW::AC1024, false);
            dwgBuffer faceRetryInput(faceFrame.bytes.data(),
                                     faceFrame.bytes.size(), &faceRetryCodec);
            const bool faceRetry = faceParsed.parseDwg(
                DRW::AC1024, &faceRetryInput, faceFrame.handleBits);
            t.expect(faceRetry && faceRetryInput.isGood()
                         && faceParsed.faces
                             == std::vector<std::vector<std::int32_t>>{{0, 1, 2}},
                     "valid DWG MESH triangle retries after malformed face refusal");
        }
    }

    MeshDwgFrame malformedFrame;
    const bool malformedBuilt = makeMeshDwgFrame(2u, malformedFrame);
    t.expect(malformedBuilt,
             "AC1024 MESH one-edge/two-crease malformed frame builds");
    if (!malformedBuilt)
        return;

    // Seed visible prior state so refusal proves both stale and partially
    // decoded geometry are cleared before a later valid retry.
    parsed.handle = 0xBEEFu;
    parsed.vertices = {DRW_Coord{9.0, 8.0, 7.0}};
    parsed.faces = {{0}};
    parsed.edges = {{0, 0}};
    parsed.creases = {3.0};
    parsed.unknown = 99;
    DRW_TextCodec malformedCodec;
    malformedCodec.setVersion(DRW::AC1024, false);
    dwgBuffer malformedInput(malformedFrame.bytes.data(),
                             malformedFrame.bytes.size(), &malformedCodec);
    const bool malformedRead = parsed.parseDwg(
        DRW::AC1024, &malformedInput, malformedFrame.handleBits);
    t.expect(!malformedRead && !malformedInput.isGood()
                 && parsed.handle == DRW::NoHandle
                 && parsed.vertices.empty() && parsed.faces.empty()
                 && parsed.edges.empty() && parsed.creases.empty()
                 && parsed.unknown == 0,
             "crease count beyond level-0 edge count refuses and clears state");

    DRW_TextCodec retryCodec;
    retryCodec.setVersion(DRW::AC1024, false);
    dwgBuffer retryInput(validFrame.bytes.data(), validFrame.bytes.size(),
                         &retryCodec);
    const bool retryRead = parsed.parseDwg(
        DRW::AC1024, &retryInput, validFrame.handleBits);
    t.expect(retryRead && retryInput.isGood()
                 && parsed.handle == 0xA300u
                 && parsed.edges
                     == std::vector<std::pair<std::int32_t, std::int32_t>>{
                         {0, 1}}
                 && parsed.creases == std::vector<double>{0.25},
             "valid MESH readback retries on the same object after refusal");
}

void testObjectContextHandleWidths(TestContext& t) {
    struct Case {
        std::uint64_t reference;
        std::uint8_t width;
        std::uint8_t role;
        bool accepted;
    };
    const Case cases[] = {
        {UINT64_C(0x10000A400), 5, DRW::DwgHardPointer, false},
        {UINT64_C(0x100000000), 5, DRW::DwgNullReference, false},
        {UINT64_C(0x123), 5, DRW::DwgHardPointer, true},
        {UINT64_C(0x123), 2, DRW::DwgSoftPointer, true},
        {0, 0, DRW::DwgNullReference, true},
    };
    for (const auto version : {DRW::AC1021, DRW::AC1024,
                               DRW::AC1027, DRW::AC1032}) {
        for (const bool block : {false, true}) {
            dwgBufferW body;
            body.putBitShort(3u);
            if (version >= DRW::AC1024) body.putBit(1u);
            body.putBit(0u);
            ObjectContextCodecProbe parsed(
                "GeneratedObjectContext",
                block ? DRW_ObjectContextData::Kind::AlignedDimension
                      : DRW_ObjectContextData::Kind::AnnotScale);
            for (const auto& item : cases) {
                ObjectContextFrame frame;
                const bool built = makeObjectContextFrame(
                    version, body, 1u, frame, item.reference, block,
                    item.width, item.role);
                t.expect(built, "OBJECTCONTEXTDATA width vector builds");
                if (!built) continue;
                dwgBuffer wire(frame.bytes.data(), frame.bytes.size());
                const bool positioned = setBitPosition(wire, frame.objectEndBit);
                (void)wire.getHandle(); // common owner
                if (block) (void)wire.getHandle(); // scale
                const dwgHandle target = wire.getHandle();
                t.expect(positioned && wire.isGood()
                             && target.ref64 == item.reference
                             && target.rawCode == item.role,
                         "OBJECTCONTEXTDATA selected wire reference is exact");
                DRW_TextCodec codec; codec.setVersion(version, false);
                dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
                const bool ok = parsed.parseDwg(version, &input, frame.handleBits);
                t.expect(ok == item.accepted,
                         "OBJECTCONTEXTDATA refuses unrepresentable reference");
                if (ok) {
                    const auto ref = block ? parsed.m_blockHandle : parsed.m_scaleHandle;
                    t.expect(ref == item.reference && parsed.parentHandle == 0xA200u,
                             "OBJECTCONTEXTDATA retains representable target and owner");
                } else {
                    t.expect(!input.isGood() && parsed.handle == 0u
                                 && parsed.m_scaleHandle == 0u
                                 && parsed.m_blockHandle == 0u,
                             "OBJECTCONTEXTDATA clears refused frame");
                }
            }
            ObjectContextFrame absent;
            const bool built = makeObjectContextFrame(
                version, body, 1u, absent, 0, false, -1,
                DRW::DwgHardPointer, false);
            t.expect(built, "OBJECTCONTEXTDATA absent-link frame builds");
            if (!built) continue;
            DRW_TextCodec codec; codec.setVersion(version, false);
            dwgBuffer input(absent.bytes.data(), absent.bytes.size(), &codec);
            t.expect(parsed.parseDwg(version, &input, absent.handleBits)
                         && parsed.m_scaleHandle == 0u && parsed.m_blockHandle == 0u,
                     "OBJECTCONTEXTDATA preserves absent optional links");
        }
    }
}

void testObjectContextBaseBits(TestContext& t) {
    testObjectContextHandleWidths(t);
    constexpr std::uint32_t objectHandle = 0xA100u;
    constexpr std::uint32_t parentHandle = 0xA200u;
    constexpr std::uint32_t xDictHandle = 0xA300u;
    constexpr std::uint32_t scaleHandle = 0xA400u;
    constexpr std::uint32_t handleSentinel = 0xA500u;

    for (const auto version : {DRW::AC1024, DRW::AC1032}) {
        for (const bool hasFileToExtensionDictionary : {false, true}) {
            for (const bool defaultFlag : {false, true}) {
                for (const std::uint8_t commonXDictFlag : {0u, 1u}) {
                    dwgBufferW body;
                    body.putBitShort(3u);
                    body.putBit(hasFileToExtensionDictionary ? 1u : 0u);
                    body.putBit(defaultFlag ? 1u : 0u);
                    body.put3Bits(0b101u);

                    ObjectContextFrame frame;
                    const bool built = makeObjectContextFrame(
                        version, body, commonXDictFlag, frame);
                    const std::string label = std::string(
                        version == DRW::AC1024 ? "AC1024" : "AC1032")
                        + " OBJECTCONTEXTDATA base shell";
                    t.expect(built, label + " generated frame builds");
                    if (!built)
                        continue;

                    DRW_TextCodec codec;
                    codec.setVersion(version, false);
                    dwgBuffer input(frame.bytes.data(), frame.bytes.size(),
                                    &codec);
                    ObjectContextCodecProbe parsed(
                        "AcDbObjectContextData",
                        DRW_ObjectContextData::Kind::Unknown);
                    const bool read = parsed.parseDwg(
                        version, &input, frame.handleBits);
                    t.expect(read && parsed.handle == objectHandle
                                 && parsed.parentHandle == parentHandle
                                 && parsed.m_annotatedHandle == parentHandle
                                 && parsed.extensionDictionaryFlag()
                                     == commonXDictFlag
                                 && parsed.xDictHandle
                                     == (commonXDictFlag == 0u
                                             ? xDictHandle : 0u)
                                 && parsed.m_classVersion == 3u
                                 && parsed.m_hasFileToExtensionDictionary
                                     == hasFileToExtensionDictionary
                                 && parsed.m_defaultFlag == defaultFlag
                                 && parsed.m_scaleHandle == scaleHandle,
                             label + " decodes the separate R2010+ context bit and links");

                    // Independent body oracle: decode the literal BS + two
                    // booleans, then require the next 3-bit body sentinel.
                    dwgBuffer bodyOracle(frame.bytes.data(), frame.bytes.size(),
                                         &codec);
                    const bool bodyPositioned = setBitPosition(
                        bodyOracle, frame.bodyStartBit);
                    const auto rawVersion = bodyOracle.getBitShort();
                    const bool rawHasFileToExtensionDictionary =
                        bodyOracle.getBit() != 0;
                    const bool rawDefaultFlag = bodyOracle.getBit() != 0;
                    const int rawBodySentinel = bodyOracle.get3Bits();
                    t.expect(bodyPositioned && bodyOracle.isGood()
                                 && rawVersion == 3u
                                 && rawHasFileToExtensionDictionary
                                     == hasFileToExtensionDictionary
                                 && rawDefaultFlag == defaultFlag
                                 && rawBodySentinel == 0b101,
                             label + " independent body cursor reaches exact sentinel");
                    t.expect(read && input.get3Bits() == 0b101
                                 && input.isGood(),
                             label + " parser leaves the body cursor at its sentinel");

                    // Independently walk the bounded handle stream to verify
                    // common owner/xdata order before the class scale link.
                    dwgBuffer handleOracle(frame.bytes.data(),
                                           frame.bytes.size());
                    const bool handlesPositioned = setBitPosition(
                        handleOracle, frame.objectEndBit);
                    const dwgHandle rawOwner = handleOracle.getHandle();
                    const dwgHandle rawXDict = commonXDictFlag == 0u
                        ? handleOracle.getHandle() : dwgHandle{};
                    const dwgHandle rawScale = handleOracle.getHandle();
                    const dwgHandle rawHandleSentinel =
                        handleOracle.getHandle();
                    t.expect(handlesPositioned && handleOracle.isGood()
                                 && rawOwner.ref == parentHandle
                                 && (commonXDictFlag != 0u
                                     || rawXDict.ref == xDictHandle)
                                 && rawScale.ref == scaleHandle
                                 && rawHandleSentinel.ref == handleSentinel,
                             label + " independent handle cursor preserves common/scale order");
                }
            }
        }

        for (const bool includeContextDictionaryBit : {false, true}) {
            dwgBufferW truncatedBody;
            truncatedBody.putBitShort(3u);
            if (includeContextDictionaryBit)
                truncatedBody.putBit(1u);
            ObjectContextFrame malformed;
            const bool built = makeObjectContextFrame(
                version, truncatedBody, 1u, malformed);
            const std::string label = std::string(
                version == DRW::AC1024 ? "AC1024" : "AC1032")
                + (includeContextDictionaryBit
                       ? " missing context default bit"
                       : " missing context dictionary bit");
            t.expect(built, label + " exact-boundary frame builds");
            if (!built)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(version, false);
            dwgBuffer badInput(malformed.bytes.data(), malformed.bytes.size(),
                               &codec);
            ObjectContextCodecProbe parser(
                "AcDbObjectContextData", DRW_ObjectContextData::Kind::Unknown);
            parser.m_classVersion = 99u;
            parser.m_hasFileToExtensionDictionary = false;
            parser.m_defaultFlag = true;
            const bool malformedRead = parser.parseDwg(
                version, &badInput, malformed.handleBits);
            const std::uint64_t failedFieldStartBit =
                malformed.bodyStartBit + 10u
                + (includeContextDictionaryBit ? 1u : 0u);
            const std::uint64_t failedInputBit =
                badInput.getPosition() * 8u + badInput.getBitPos();
            t.expect(!malformedRead && !badInput.isGood()
                         && failedInputBit == failedFieldStartBit
                         && parser.m_classVersion == 0u
                         && parser.m_hasFileToExtensionDictionary
                         && !parser.m_defaultFlag,
                     label + " fails at the exact field boundary and resets shell state");

            dwgBufferW retryBody;
            retryBody.putBitShort(3u);
            retryBody.putBit(1u);
            retryBody.putBit(0u);
            retryBody.put3Bits(0b101u);
            ObjectContextFrame retryFrame;
            const bool retryBuilt = makeObjectContextFrame(
                version, retryBody, 1u, retryFrame);
            dwgBuffer retryInput(retryFrame.bytes.data(),
                                 retryFrame.bytes.size(), &codec);
            const bool retryRead = retryBuilt
                && parser.parseDwg(version, &retryInput,
                                   retryFrame.handleBits);
            t.expect(retryRead && parser.m_classVersion == 3u
                         && parser.m_hasFileToExtensionDictionary
                         && !parser.m_defaultFlag
                         && parser.m_scaleHandle == scaleHandle,
                     label + " parser instance succeeds on a fresh valid retry");
        }
    }

    dwgBufferW partialTextBody;
    partialTextBody.putBitShort(4u);
    partialTextBody.putBit(1u);
    partialTextBody.putBit(1u);
    const std::uint64_t textFieldsStartBit = partialTextBody.bitCount();
    partialTextBody.putBitShort(2u);
    partialTextBody.putBitDouble(0.5);
    partialTextBody.put2RawDouble(DRW_Coord(1.0, 2.0, 0.0));
    ObjectContextFrame partialTextFrame;
    const bool partialTextBuilt = makeObjectContextFrame(
        DRW::AC1032, partialTextBody, 1u, partialTextFrame);
    t.expect(partialTextBuilt,
             "AC1032 incomplete TextObjectContextData vector builds from scratch");
    if (partialTextBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1032, false);
        dwgBuffer input(partialTextFrame.bytes.data(),
                        partialTextFrame.bytes.size(), &codec);
        ObjectContextCodecProbe parsed(
            "AcDbTextObjectContextData", DRW_ObjectContextData::Kind::Text);
        const bool read = parsed.parseDwg(
            DRW::AC1032, &input, partialTextFrame.handleBits);
        const std::uint64_t expectedBodyCursor =
            partialTextFrame.bodyStartBit + textFieldsStartBit;
        t.expect(read && input.isGood()
                     && parsed.m_kind == DRW_ObjectContextData::Kind::Unknown
                     && parsed.m_classVersion == 4u
                     && parsed.m_defaultFlag
                     && parsed.m_annotatedHandle == parentHandle
                     && parsed.m_scaleHandle == scaleHandle
                     && parsed.m_horizontalMode == 0u
                     && parsed.m_rotation == 0.0
                     && parsed.m_insertionPoint.x == 0.0
                     && parsed.m_insertionPoint.y == 0.0
                     && parsed.m_alignmentPoint.x == 0.0
                     && parsed.m_alignmentPoint.y == 0.0
                     && static_cast<std::uint64_t>(input.getPosition()) * 8u
                              + input.getBitPos() == expectedBodyCursor,
                 "incomplete AC1032 text-specific body rolls back to a raw-only context shell while preserving common metadata");
    }
}

void testAssociativeActionUnsupportedValueKinds(TestContext& t) {
    const std::array<std::pair<std::int32_t, drwDwgValue::Kind>, 29> kinds {{
        {-1, drwDwgValue::Kind::Handle},
        {0, drwDwgValue::Kind::String},
        {5, drwDwgValue::Kind::Handle},
        {10, drwDwgValue::Kind::Point3d},
        {37, drwDwgValue::Kind::Point3d},
        {38, drwDwgValue::Kind::Real},
        {79, drwDwgValue::Kind::Int16},
        {80, drwDwgValue::Kind::Invalid},
        {89, drwDwgValue::Kind::Invalid},
        {90, drwDwgValue::Kind::Int32},
        {100, drwDwgValue::Kind::String},
        {101, drwDwgValue::Kind::Invalid},
        {102, drwDwgValue::Kind::String},
        {105, drwDwgValue::Kind::Handle},
        {1005, drwDwgValue::Kind::Handle},
        {280, drwDwgValue::Kind::Int8},
        {106, drwDwgValue::Kind::Invalid},
        {109, drwDwgValue::Kind::Invalid},
        {110, drwDwgValue::Kind::Point3d},
        {149, drwDwgValue::Kind::Real},
        {150, drwDwgValue::Kind::Invalid},
        {159, drwDwgValue::Kind::Invalid},
        {160, drwDwgValue::Kind::Int64},
        {239, drwDwgValue::Kind::Point3d},
        {240, drwDwgValue::Kind::Invalid},
        {259, drwDwgValue::Kind::Invalid},
        {260, drwDwgValue::Kind::Invalid},
        {269, drwDwgValue::Kind::Invalid},
        {270, drwDwgValue::Kind::Int16}
    }};
    for (const auto& item : kinds) {
        t.expect(drwDwgValue::resbufValueKind(item.first) == item.second,
                 "associative value group-code kind "
                     + std::to_string(item.first));
    }
    for (std::int32_t groupCode = 1005; groupCode <= 1009; ++groupCode) {
        t.expect(drwDwgValue::associativeActionValueKind(groupCode)
                     == drwDwgValue::Kind::Invalid,
                 "associative-action XDATA-like code remains untyped "
                     + std::to_string(groupCode));
    }
    for (std::int32_t groupCode = 280; groupCode <= 289; ++groupCode) {
        t.expect(drwDwgValue::resbufValueKind(groupCode)
                         == drwDwgValue::Kind::Int8
                     && drwDwgValue::associativeActionValueKind(groupCode)
                         == drwDwgValue::Kind::Invalid,
                 "associative-action byte category remains untyped "
                     + std::to_string(groupCode));
    }
    for (std::int32_t groupCode = 150; groupCode <= 159; ++groupCode) {
        t.expect(drwDwgValue::resbufValueKind(groupCode)
                         == drwDwgValue::Kind::Invalid
                     && drwDwgValue::associativeActionValueKind(groupCode)
                         == drwDwgValue::Kind::Invalid,
                 "unassigned 150-159 group-code span stays unknown "
                     + std::to_string(groupCode));
    }
    for (std::int32_t groupCode = 240; groupCode <= 269; ++groupCode) {
        t.expect(drwDwgValue::resbufValueKind(groupCode)
                         == drwDwgValue::Kind::Invalid
                     && drwDwgValue::associativeActionValueKind(groupCode)
                         == drwDwgValue::Kind::Invalid,
                 "unassigned 240-269 group-code span stays unknown "
                     + std::to_string(groupCode));
    }

    // These include recognized-but-undecoded variants and unassigned code
    // gaps. The adversarial gap payloads are not producer formats; they prove
    // that a numeric range cannot make an unassigned code look like a
    // supported DWG value variant.
    const std::array<std::pair<std::int16_t, const char*>, 23> unsupported {{
        {350, "ObjectId"}, {160, "Int64"}, {10, "Point3d"},
        {280, "Int8"}, {290, "Bool"}, {1004, "Binary"},
        {700, "Invalid"}, {80, "Reserved80"}, {89, "Reserved89"},
        {101, "Reserved101"}, {106, "Reserved106"}, {109, "Reserved109"},
        {150, "Reserved150"}, {159, "Reserved159"},
        {240, "Reserved240"}, {259, "Reserved259"},
        {260, "Reserved260"}, {269, "Reserved269"},
        {1005, "Unresolved1005Handle"}, {1006, "Unassigned1006"},
        {1007, "Unassigned1007"}, {1008, "Unassigned1008"},
        {1009, "Unassigned1009"}
    }};
    for (const auto& item : unsupported) {
        AssociativeActionFrame frame;
        const bool built = makeAssociativeActionFrame(
            DRW::AC1024, item.first, frame);
        const std::string label = std::string("AC1024 associative action ")
            + item.second;
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        DRW_TextCodec oracleCodec;
        oracleCodec.setVersion(DRW::AC1024, false);
        dwgBuffer raw(frame.bytes.data(), frame.bytes.size(), &oracleCodec);
        const bool rawPositioned = setBitPosition(
            raw, frame.valueCodeStartBit);
        const std::int16_t rawGroupCode = raw.getSBitShort();
        t.expect(rawPositioned && raw.isGood()
                     && rawGroupCode == item.first,
                 label + " vector independently contains its exact group code");

        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        AssociativeCodecProbe parsed("ACDBASSOCACTION");
        parsed.m_valueParamCount = 99u;
        parsed.m_valueParamsParsed = true;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, frame.handleBits);
        t.expect(!read && !input.isGood()
                     && parsed.m_valueParamCount == 0u
                     && !parsed.m_valueParamsParsed
                     && parsed.m_classVersion == 0u,
                 label + " cannot publish an undecoded value as complete");
    }

    const std::array<std::pair<std::int16_t, const char*>, 8> supported {{
        {40, "Real"}, {70, "Int16"}, {90, "Int32"},
        {1, "String"}, {1000, "XDataString"},
        {5, "Handle"}, {105, "Handle105"}, {320, "ArbitraryHandle"}
    }};
    for (const auto& item : supported) {
        AssociativeActionFrame supportedFrame;
        const bool supportedBuilt = makeAssociativeActionFrame(
            DRW::AC1024, item.first, supportedFrame);
        const std::string label = std::string("AC1024 associative action ")
            + item.second;
        t.expect(supportedBuilt, label + " generated frame builds");
        if (!supportedBuilt)
            continue;

        DRW_TextCodec oracleCodec;
        oracleCodec.setVersion(DRW::AC1024, false);
        dwgBuffer raw(supportedFrame.bytes.data(),
                      supportedFrame.bytes.size(), &oracleCodec);
        const bool rawPositioned = setBitPosition(
            raw, supportedFrame.valueCodeStartBit);
        const std::int16_t rawGroupCode = raw.getSBitShort();
        t.expect(rawPositioned && raw.isGood()
                     && rawGroupCode == item.first,
                 label + " vector independently contains its exact group code");

        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(supportedFrame.bytes.data(),
                        supportedFrame.bytes.size(), &codec);
        AssociativeCodecProbe parsed("ACDBASSOCACTION");
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, supportedFrame.handleBits);
        const bool carriesVariantHandle = item.first == 5
            || item.first == 105 || item.first == 320;
        const std::size_t expectedValueHandles = carriesVariantHandle ? 3u : 2u;
        t.expect(read && input.isGood() && parsed.m_valueParamCount == 1u
                     && parsed.m_valueParamsParsed
                     && parsed.m_prefixStatuses.size() == 2u
                     && parsed.m_prefixStatuses[0].m_status
                         == DRW_AssociativePrefixStatus::ParseStatus::Complete
                     && parsed.m_prefixStatuses[0].m_decodedHandleCount
                         == expectedValueHandles
                     && parsed.m_prefixStatuses[0].m_decodedValueCount == 1u
                     && parsed.m_prefixStatuses[1].m_decodedHandleCount
                         == expectedValueHandles + 2u
                     && input.get3Bits() == 0b101u && input.isGood(),
                 label + " variant reaches body sentinel with exact per-value handle accounting");
    }

    struct OsnapCountCase {
        std::int32_t compoundParamCount;
        bool hasChildParam;
        std::int32_t childId;
        std::size_t expectedHandleCount;
    };
    const OsnapCountCase osnapCases[] = {
        {0, false, 0, 0u},
        {2, false, 0, 2u},
        {1, true, 0, 2u},
        {1, true, 9, 4u},
        {2, true, 9, 5u}
    };
    for (const DRW::Version version : {DRW::AC1024, DRW::AC1027}) {
        const std::string versionName = version == DRW::AC1024
            ? "AC1024" : "AC1027";
        for (const bool osnap : {false, true}) {
            const std::string recordName = osnap
                ? "ACDBASSOCOSNAPPOINTREFACTIONPARAM"
                : "ACDBASSOCVERTEXACTIONPARAM";
            const std::size_t caseCount = osnap
                ? sizeof(osnapCases) / sizeof(osnapCases[0]) : 1u;
            for (std::size_t caseIndex = 0; caseIndex < caseCount; ++caseIndex) {
                const OsnapCountCase& osnapCase = osnapCases[caseIndex];
                AssociativeParamFrame frame;
                const bool built = makeAssociativeParamFrame(
                    version, osnap, frame, osnapCase.compoundParamCount,
                    osnapCase.hasChildParam, osnapCase.childId);
                std::string label = versionName + " " + recordName;
                if (osnap) {
                    label += " case " + std::to_string(caseIndex);
                }
                t.expect(built, label + " generated frame builds");
                if (!built)
                    continue;

                DRW_TextCodec codec;
                codec.setVersion(version, false);
                dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
                AssociativeCodecProbe parsed(recordName);
                const bool read = parsed.parseDwg(
                    version, &input, frame.handleBits);
                const std::size_t expectedHandleCount = osnap
                    ? osnapCase.expectedHandleCount : 1u;
            t.expect(read && input.isGood()
                         && parsed.m_prefixStatuses.size() == 1u
                         && parsed.m_prefixStatuses[0].m_status
                             == DRW_AssociativePrefixStatus::ParseStatus::Complete
                         && parsed.m_prefixStatuses[0].m_decodedHandleCount
                             == expectedHandleCount
                         && input.get3Bits() == 0b101u && input.isGood(),
                     label + " reports exact consumed handle count and reaches body sentinel");
            }
        }
    }
}

void testAssociativeDimensionDependencyBody(TestContext& t) {
    const UTF8STRING sourceName = "BOLTHOLE=1\"";
    AssociativeDimensionDependencyBodyFrame frame;
    const bool built = makeAssociativeDimensionDependencyBodyFrame(
        DRW::AC1024, 1, 1, sourceName, 1, frame);
    t.expect(built,
             "AC1024 associative dimension-dependency-body source profile builds");
    if (!built)
        return;

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    AssociativeCodecProbe parsed("ASSOCDIMDEPENDENCYBODY");
    parsed.m_dimensionDependencyBodyParsed = true;
    parsed.m_dependencyBodyVersion = 99u;
    const bool read = parsed.parseDwg(
        DRW::AC1024, &input, frame.handleBits);
    t.expect(read && input.isGood()
                 && parsed.handle == 0xA100u
                 && parsed.parentHandle == 0xA200u
                 && parsed.m_dimensionDependencyBodyParsed
                 && parsed.m_dependencyBodyVersion == 1u
                 && parsed.m_dimBaseVersion == 1u
                 && parsed.name == sourceName
                 && parsed.m_classVersion == 1u
                 && parsed.m_prefixStatuses.size() == 1u
                 && parsed.m_prefixStatuses.front().m_kind
                     == DRW_AssociativePrefixStatus::Kind::AcDbAssocDependencyBody
                 && parsed.m_prefixStatuses.front().m_status
                     == DRW_AssociativePrefixStatus::ParseStatus::Complete
                 && parsed.m_prefixStatuses.front().m_decodedValueCount == 4u
                 && input.get3Bits() == 0b101u && input.isGood(),
             "AC1024 body fields, common owner, exact body end, and sentinel decode");

    AssociativeCodecProbe copied(parsed);
    AssociativeCodecProbe assigned("ASSOCDIMDEPENDENCYBODY");
    assigned = parsed;
    t.expect(copied.m_dimensionDependencyBodyParsed
                 && copied.m_dependencyBodyVersion == 1u
                 && copied.m_dimBaseVersion == 1u
                 && copied.name == sourceName
                 && copied.m_classVersion == 1u
                 && assigned.m_dimensionDependencyBodyParsed
                 && assigned.m_dependencyBodyVersion == 1u
                 && assigned.m_dimBaseVersion == 1u
                 && assigned.name == sourceName
                 && assigned.m_classVersion == 1u,
             "dimension-dependency-body fields survive copy and assignment");

    AssociativeDimensionDependencyBodyFrame malformedFrame;
    const bool malformedBuilt = makeAssociativeDimensionDependencyBodyFrame(
        DRW::AC1024, 1, 1, sourceName, 1, malformedFrame, true);
    t.expect(malformedBuilt,
             "malformed AC1024 dependency-body string control builds");
    if (!malformedBuilt)
        return;
    DRW_TextCodec malformedCodec;
    malformedCodec.setVersion(DRW::AC1024, false);
    dwgBuffer malformedInput(malformedFrame.bytes.data(),
                             malformedFrame.bytes.size(), &malformedCodec);
    t.expect(!parsed.parseDwg(DRW::AC1024, &malformedInput,
                              malformedFrame.handleBits)
                 && !malformedInput.isGood()
                 && !parsed.m_dimensionDependencyBodyParsed
                 && parsed.m_dependencyBodyVersion == 0u
                 && parsed.m_dimBaseVersion == 0u
                 && parsed.name.empty()
                 && parsed.m_classVersion == 0u,
             "truncated name refuses atomically and clears prior body state");

    DRW_TextCodec retryCodec;
    retryCodec.setVersion(DRW::AC1024, false);
    dwgBuffer retryInput(frame.bytes.data(), frame.bytes.size(), &retryCodec);
    t.expect(parsed.parseDwg(DRW::AC1024, &retryInput, frame.handleBits)
                 && retryInput.isGood()
                 && parsed.m_dimensionDependencyBodyParsed
                 && parsed.name == sourceName
                 && parsed.m_classVersion == 1u,
             "valid dependency-body retry succeeds after rejected input");
}

void testAssociativeDependencyFields(TestContext& t) {
    struct Case {
        bool isRead;
        bool isWrite;
        bool isAttached;
        bool isDelegating;
        bool namePresent;
        UTF8STRING name;
        std::int32_t bodyId;
        const char* label;
    };
    const Case cases[] = {
        {true, false, true, true, true, "dimension dependency", 31,
         "populated optional name"},
        {false, false, false, false, false, "", 0,
         "absent optional name"},
        {false, true, false, true, true, "", -7,
         "present empty optional name"}
    };

    struct ParseResult {
        bool read;
        bool good;
        int sentinel;
        bool goodAfterSentinel;
    };
    const auto parse = [](const AssociativeDependencyFrame& frame,
                          AssociativeCodecProbe& object,
                          bool consumeSentinel = true) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        const bool read = object.parseDwg(
            DRW::AC1024, &input, frame.handleBits);
        const bool good = input.isGood();
        const int sentinel = good && consumeSentinel
            ? input.get3Bits() : -1;
        return ParseResult{read, good, sentinel, input.isGood()};
    };

    for (const Case& item : cases) {
        AssociativeDependencyFrame frame;
        const bool built = makeAssociativeDependencyFrame(
            item.isRead, item.isWrite, item.isAttached, item.isDelegating,
            item.namePresent, item.name, item.bodyId, frame);
        const std::string label = std::string("AC1024 dependency ")
            + item.label;
        t.expect(built, label + " generated frame builds");
        if (!built)
            continue;

        AssociativeCodecProbe parsed("ACDBASSOCDEPENDENCY");
        const ParseResult result = parse(frame, parsed);
        const bool fieldsMatch = result.read && result.good
            && parsed.m_dependencyFieldsParsed
            && parsed.m_classVersion == 2u
            && parsed.m_status == 0x123456
            && parsed.m_dependencyIsRead == item.isRead
            && parsed.m_dependencyIsWrite == item.isWrite
            && parsed.m_dependencyIsAttachedToObject == item.isAttached
            && parsed.m_dependencyIsDelegatingToOwningAction
                == item.isDelegating
            && parsed.m_dependencyOrder == 17
            && parsed.m_dependencyNamePresent == item.namePresent
            && parsed.m_dependencyName == item.name
            && parsed.m_dependencyHandle == 0xA210u
            && parsed.m_readDependencyHandle == 0xA211u
            && parsed.m_dependencyNodeHandle == 0xA212u
            && parsed.m_writeDependencyHandle == 0xA212u
            && parsed.m_dependencyBodyHandle == 0xA213u
            && parsed.m_dependencyBodyId == item.bodyId
            && parsed.parentHandle == 0xA200u
            && parsed.m_prefixStatuses.size() == 1u
            && parsed.m_prefixStatuses.front().m_status
                == DRW_AssociativePrefixStatus::ParseStatus::Complete
            && parsed.m_prefixStatuses.front().m_decodedHandleCount == 4u
            && result.sentinel == 0b101u && result.goodAfterSentinel;
        t.expect(fieldsMatch, label + " retains all fields and reaches body sentinel");

        DRW_TextCodec oracleCodec;
        oracleCodec.setVersion(DRW::AC1024, false);
        dwgBuffer bodyOracle(frame.bytes.data(), frame.bytes.size(),
                             &oracleCodec);
        const bool positioned = setBitPosition(bodyOracle, frame.bodyStartBit);
        const auto rawClassVersion = bodyOracle.getBitShort();
        const auto rawStatus = bodyOracle.getBitLong();
        const bool rawIsRead = bodyOracle.getBit() != 0;
        const bool rawIsWrite = bodyOracle.getBit() != 0;
        const bool rawAttached = bodyOracle.getBit() != 0;
        const bool rawDelegating = bodyOracle.getBit() != 0;
        const auto rawOrder = bodyOracle.getBitLong();
        const bool rawNamePresent = bodyOracle.getBit() != 0;
        const auto rawBodyId = bodyOracle.getBitLong();
        const int rawSentinel = bodyOracle.get3Bits();
        t.expect(positioned && bodyOracle.isGood()
                     && rawClassVersion == 2u
                     && rawStatus == 0x123456
                     && rawIsRead == item.isRead
                     && rawIsWrite == item.isWrite
                     && rawAttached == item.isAttached
                     && rawDelegating == item.isDelegating
                     && rawOrder == 17
                     && rawNamePresent == item.namePresent
                     && rawBodyId == item.bodyId && rawSentinel == 0b101,
                 label + " independent body walk confirms wire order");

        if (fieldsMatch) {
            AssociativeCodecProbe copied(parsed);
            AssociativeCodecProbe assigned("ACDBASSOCDEPENDENCY");
            assigned = parsed;
            const auto copyMatches = [&](const AssociativeCodecProbe& value) {
                return value.m_dependencyFieldsParsed
                    && value.m_status == 0x123456
                    && value.m_dependencyIsRead == item.isRead
                    && value.m_dependencyIsWrite == item.isWrite
                    && value.m_dependencyIsAttachedToObject == item.isAttached
                    && value.m_dependencyIsDelegatingToOwningAction
                        == item.isDelegating
                    && value.m_dependencyOrder == 17
                    && value.m_dependencyNamePresent == item.namePresent
                    && value.m_dependencyName == item.name
                    && value.m_dependencyHandle == 0xA210u
                    && value.m_readDependencyHandle == 0xA211u
                    && value.m_writeDependencyHandle == 0xA212u
                    && value.m_dependencyNodeHandle == 0xA212u
                    && value.m_dependencyBodyHandle == 0xA213u
                    && value.m_dependencyBodyId == item.bodyId
                    && value.parentHandle == 0xA200u;
            };
            t.expect(copyMatches(copied) && copyMatches(assigned),
                     label + " fields survive copy and assignment");
        }
    }

    const std::array<std::uint8_t, 4> observedAc1024ValueDependencyCodes {{
        DRW::DwgSoftPointer, DRW::DwgSoftPointer,
        DRW::DwgSoftPointer, DRW::DwgHardOwnership}};
    AssociativeDependencyFrame valueDependencyFrame;
    const bool valueDependencyFrameBuilt = makeAssociativeDependencyFrame(
        true, false, true, true, false, "", 42, valueDependencyFrame,
            false, false, observedAc1024ValueDependencyCodes, true,
            0, "", 90, 42);
    t.expect(valueDependencyFrameBuilt,
             "AC1024 observed-code value-dependency frame builds without sentinels");
    if (valueDependencyFrameBuilt) {
        AssociativeCodecProbe valueDependency("ACDBASSOCVALUEDEPENDENCY");
        const ParseResult valueResult = parse(valueDependencyFrame,
                                              valueDependency, false);
        const std::string valueDependencyState =
            " read/good/wire/fields="
            + std::to_string(valueResult.read) + "/"
            + std::to_string(valueResult.good) + "/"
            + std::to_string(valueDependency.m_dependencyWireComplete) + "/"
            + std::to_string(valueDependency.m_valueDependencyFieldsParsed)
            + " class/code/kind/int/name/prefixes="
            + std::to_string(valueDependency.m_valueDependencyClassVersion)
            + "/" + std::to_string(valueDependency.m_valueDependencyValueCode)
            + "/" + std::to_string(static_cast<int>(
                valueDependency.m_valueDependencyValueKind))
            + "/" + std::to_string(
                valueDependency.m_valueDependencyValueInt32)
            + "/" + std::to_string(
                valueDependency.m_valueDependencyName.size())
            + "/" + std::to_string(
                valueDependency.m_prefixStatuses.size());
        t.expect(valueResult.read && valueResult.good
                     && valueDependency.m_dependencyFieldsParsed
                     && valueDependency.m_dependencyWireComplete
                     && valueDependency.m_valueDependencyFieldsParsed
                     && valueDependency.m_valueDependencyClassVersion == 0
                     && valueDependency.m_valueDependencyName.empty()
                     && valueDependency.m_valueDependencyValueCode == 90
                     && valueDependency.m_valueDependencyValueKind
                        == DRW_AssociativeObject::EvalVariantKind::Int32
                     && valueDependency.m_valueDependencyValueInt32 == 42
                     && valueDependency.m_dependencyHandle == 0xA210u
                     && valueDependency.m_readDependencyHandle == 0xA211u
                     && valueDependency.m_dependencyNodeHandle == 0xA212u
                     && valueDependency.m_dependencyBodyHandle == 0xA213u
                     && valueDependency.m_prefixStatuses.size() == 2u
                     && valueDependency.m_prefixStatuses.back().m_kind
                        == DRW_AssociativePrefixStatus::Kind::AcDbAssocValueDependency,
                 "AC1024 value dependency decodes its exact cached integer and accepts 4/4/4/3 handles"
                     + valueDependencyState);

        DRW_TextCodec oracleCodec;
        oracleCodec.setVersion(DRW::AC1024, false);
        dwgBuffer bodyOracle(valueDependencyFrame.bytes.data(),
                             valueDependencyFrame.bytes.size(), &oracleCodec);
        const bool positioned = setBitPosition(
            bodyOracle, valueDependencyFrame.valueDependencyStartBit);
        const std::int16_t rawClassVersion = bodyOracle.getBitShort();
        const bool codePositioned = setBitPosition(
            bodyOracle, valueDependencyFrame.valueCodeStartBit);
        const std::int16_t rawValueCode = bodyOracle.getBitShort();
        const std::int32_t rawValue = bodyOracle.getBitLong();
        t.expect(positioned && codePositioned && bodyOracle.isGood()
                     && rawClassVersion == 0
                     && rawValueCode == 90 && rawValue == 42
                     && bodyOracle.getPosition() * 8u
                            + bodyOracle.getBitPos()
                        == valueDependencyFrame.valueEndBit,
                 "AC1024 value-dependency vector independently proves class, discriminator, and cached integer bit spans");

        AssociativeDependencyFrame realValueDependencyFrame;
        const bool realValueDependencyFrameBuilt =
            makeAssociativeDependencyFrame(
                true, false, true, true, false, "", 42,
                realValueDependencyFrame, false, false,
                observedAc1024ValueDependencyCodes, true, 0, "", 40, 0,
                1.5);
        t.expect(realValueDependencyFrameBuilt,
                 "AC1024 real value-dependency frame builds");
        if (realValueDependencyFrameBuilt) {
            AssociativeCodecProbe realDependency(
                "ACDBASSOCVALUEDEPENDENCY");
            const ParseResult realResult = parse(
                realValueDependencyFrame, realDependency, false);
            t.expect(realResult.read && realResult.good
                         && realDependency.m_dependencyWireComplete
                         && realDependency.m_valueDependencyFieldsParsed
                         && realDependency.m_valueDependencyValueCode == 40
                         && realDependency.m_valueDependencyValueKind
                            == DRW_AssociativeObject::EvalVariantKind::Real
                         && realDependency.m_valueDependencyValueReal == 1.5,
                     "AC1024 value dependency decodes the cached real variant"
                         " read/good/wire/fields/class/code/kind="
                         + std::to_string(realResult.read) + "/"
                         + std::to_string(realResult.good) + "/"
                         + std::to_string(
                             realDependency.m_dependencyWireComplete) + "/"
                         + std::to_string(
                             realDependency.m_valueDependencyFieldsParsed) + "/"
                         + std::to_string(
                             realDependency.m_valueDependencyClassVersion) + "/"
                         + std::to_string(
                             realDependency.m_valueDependencyValueCode) + "/"
                         + std::to_string(static_cast<int>(
                             realDependency.m_valueDependencyValueKind)));
        }

        auto mismatchedCodes = observedAc1024ValueDependencyCodes;
        mismatchedCodes[0] = DRW::DwgHardOwnership;
        AssociativeDependencyFrame mismatchedFrame;
        const bool mismatchedBuilt = makeAssociativeDependencyFrame(
            true, false, true, true, false, "", 42, mismatchedFrame,
            false, false, mismatchedCodes);
        t.expect(mismatchedBuilt,
                 "AC1024 mismatched value-dependency handle-code frame builds");
        if (mismatchedBuilt) {
            AssociativeCodecProbe mismatched("ACDBASSOCVALUEDEPENDENCY");
            const ParseResult mismatchedResult = parse(mismatchedFrame,
                                                       mismatched);
            t.expect(mismatchedResult.read && mismatchedResult.good
                         && mismatched.m_dependencyFieldsParsed
                         && !mismatched.m_dependencyWireComplete
                         && mismatched.m_dependencyHandle == 0xA210u,
                     "AC1024 handle-code mismatch retains parsed fields but withholds wire completeness");
        }
    }

    AssociativeDependencyFrame validFrame;
    const bool validBuilt = makeAssociativeDependencyFrame(
        true, false, true, false, true, "retry-name", 42, validFrame);
    AssociativeDependencyFrame malformedFrame;
    const bool malformedBuilt = makeAssociativeDependencyFrame(
        true, false, true, false, true, "retry-name", 42,
        malformedFrame, true);
    t.expect(validBuilt && malformedBuilt,
             "dependency field rollback and retry frames build");
    if (!validBuilt || !malformedBuilt)
        return;

    AssociativeCodecProbe parsed("ACDBASSOCDEPENDENCY");
    const ParseResult validResult = parse(validFrame, parsed);
    t.expect(validResult.read && validResult.good
                 && parsed.m_dependencyFieldsParsed
                 && parsed.m_dependencyName == "retry-name",
             "valid dependency baseline is retained before malformed retry");

    const ParseResult malformedResult = parse(malformedFrame, parsed);
    t.expect(!malformedResult.read && !malformedResult.good
                 && !parsed.m_dependencyFieldsParsed
                 && !parsed.m_dependencyIsRead
                 && !parsed.m_dependencyIsWrite
                 && !parsed.m_dependencyIsAttachedToObject
                 && !parsed.m_dependencyIsDelegatingToOwningAction
                 && parsed.m_status == 0
                 && parsed.m_dependencyOrder == 0
                 && !parsed.m_dependencyNamePresent
                 && parsed.m_dependencyName.empty()
                 && parsed.m_dependencyHandle == 0u
                 && parsed.m_readDependencyHandle == 0u
                 && parsed.m_writeDependencyHandle == 0u
                 && parsed.m_dependencyNodeHandle == 0u
                 && parsed.m_dependencyBodyHandle == 0u
                 && parsed.m_dependencyBodyId == 0
                 && parsed.m_prefixStatuses.empty(),
             "truncated optional name clears dependency fields atomically");

    const ParseResult retryResult = parse(validFrame, parsed);
    t.expect(retryResult.read && retryResult.good
                 && parsed.m_dependencyFieldsParsed
                 && parsed.m_dependencyNamePresent
                 && parsed.m_dependencyName == "retry-name"
                 && parsed.m_dependencyBodyId == 42,
             "valid dependency retry succeeds after rejected name stream");
}

struct DbColorFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
};

struct SunFrame {
    std::vector<std::uint8_t> bytes;
    std::vector<std::uint8_t> bodyBytes;
    std::vector<std::uint8_t> stringBytes;
    std::uint32_t handleBits {0};
};

struct MLineStyleFrame {
    std::vector<std::uint8_t> bytes;
    std::vector<std::uint8_t> bodyBytes;
    std::vector<std::uint8_t> stringBytes;
    std::vector<std::uint8_t> handleBytes;
    std::uint32_t handleBits {0};
    std::uint64_t handleStartBit {0};
    std::uint64_t bodyEndBit {0};
};

struct MLeaderStyleFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
};

struct TableStyleFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
};

struct DimstyleFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t handleStartBit {0};
};

bool makeMLeaderStyleFrame(DRW::Version version,
                           const MLeaderStyleCodecProbe& source,
                           const dwgBufferW& bodyData,
                           const dwgBufferW& stringData,
                           const dwgBufferW& handleData,
                           MLeaderStyleFrame& frame) {
    dwgBufferW object;
    object.putObjType(version, DRW_MLeaderStyle::kDwgClassNum);
    dwgHandle ownHandle;
    ownHandle.ref = source.handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(static_cast<std::int32_t>(source.reactorHandles.size()));
    object.putBit(source.extensionDictionaryFlag());
    if (version > DRW::AC1024)
        object.putBit(0u); // no AcDs data
    appendBits(object, bodyData);
    object.alignToByte();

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

    dwgBufferW handles = handleData;
    handles.alignToByte();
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

bool makeMLineStyleR2018HandleStream(
        std::uint32_t parent, const std::vector<std::uint32_t>& linetypes,
        const std::vector<std::uint8_t>& rawCodes, dwgBufferW& handles) {
    if (linetypes.size() != rawCodes.size())
        return false;
    dwgHandle parentHandle;
    parentHandle.code = DRW::DwgSoftPointer;
    parentHandle.ref = parent;
    handles.putHandle(parentHandle);
    for (std::size_t i = 0; i < linetypes.size(); ++i) {
        dwgHandle handle;
        handle.code = rawCodes[i];
        handle.ref = linetypes[i];
        handles.putHandle(handle);
    }
    return handles.isGood();
}

bool makeTableStyleFrame(DRW::Version version, std::int32_t styleType,
                         std::uint16_t dataFlag, TableStyleFrame& frame,
                         std::uint32_t mergeFlags = 0u,
                         std::uint32_t contentPropertyFlags = 0u,
                         std::uint32_t styleOverrideFlags = 0u,
                         std::uint32_t contentOverrideFlags = 0u,
                         std::uint32_t contentLayout = 0u,
                         bool includeBorder = false,
                         std::uint32_t borderEdgeFlags = 0u,
                         std::uint32_t borderPropertyFlags = 0u,
                         std::int32_t borderType = 1,
                         std::int32_t borderVisibility = 0,
                         std::int32_t tableStyleId = 4,
                         std::int32_t tableStyleClass = 2,
                         bool includeRepeatedStyle = false,
                         std::int32_t repeatedStyleId = 101,
                         std::int32_t repeatedStyleClass = 1,
                         std::int32_t valueDataType = 0,
                         std::int32_t valueUnitType = 0,
                         std::int32_t cellAlignment = 1,
                         std::uint16_t marginOverrideFlags = 0u,
                         std::uint8_t textStyleHandleCode =
                             DRW::DwgHardPointer,
                         std::uint8_t borderLineTypeHandleCode =
                             DRW::DwgHardPointer,
                         std::uint64_t selectedReference = 0,
                         bool selectBorder = false,
                         std::uint8_t selectedWidth = 0) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), body(&codec), strings(&codec), handles(&codec);

    body.putRawChar8(1u); // R24 TABLESTYLE class version
    strings.putVariableText(version, "Generated table style");
    body.putBitLong(0); // reserved field 1
    body.putBitLong(0); // reserved field 2
    body.putBitLong(styleType); // ODA R24 cell-style type
    body.putBitShort(dataFlag);
    if (dataFlag != 0u) {
        // ODA v5.4.1 §20.4.101.3-.4: populated R24 cell-style profile.
        const auto putByLayerCmc = [&body]() {
            body.putBitShort(0u);
            body.putBitLong(static_cast<std::int32_t>(0xC0000000u));
            body.putRawChar8(0u);
        };
        body.putBitLong(static_cast<std::int32_t>(styleOverrideFlags));
        // property override flags
        body.putBitLong(static_cast<std::int32_t>(mergeFlags)); // merge flags
        putByLayerCmc(); // background color
        body.putBitLong(static_cast<std::int32_t>(contentLayout));
        // content layout flags
        body.putBitLong(static_cast<std::int32_t>(contentOverrideFlags));
        // content-format property override flags
        body.putBitLong(static_cast<std::int32_t>(contentPropertyFlags));
        body.putBitLong(valueDataType);
        body.putBitLong(valueUnitType);
        strings.putVariableText(version, "0.00");
        body.putBitDouble(0.0); // rotation
        body.putBitDouble(1.0); // block scale
        body.putBitLong(cellAlignment);
        putByLayerCmc(); // content color
        body.putBitDouble(2.5); // text height
        body.putBitShort(marginOverrideFlags);
        if (marginOverrideFlags != 0u) {
            body.putBitDouble(1.25); // vertical margin
            body.putBitDouble(2.5); // horizontal margin
            body.putBitDouble(3.75); // bottom margin
            body.putBitDouble(5.0); // right margin
            body.putBitDouble(6.25); // horizontal spacing
            body.putBitDouble(7.5); // vertical spacing
        }
        body.putBitLong(includeBorder ? 1 : 0); // border count
        if (includeBorder) {
            body.putBitLong(static_cast<std::int32_t>(borderEdgeFlags));
            if (borderEdgeFlags != 0u) {
                body.putBitLong(static_cast<std::int32_t>(borderPropertyFlags));
                body.putBitLong(borderType);
                putByLayerCmc(); // border color
                body.putBitLong(0); // line weight
                body.putBitLong(borderVisibility);
                body.putBitDouble(0.0); // double line spacing
            }
        }
    }
    body.putBitLong(tableStyleId); // table cell-style id
    body.putBitLong(tableStyleClass); // cell-style class
    strings.putVariableText(version, "Table");
    body.putBitLong(includeRepeatedStyle ? 1 : 0);
    if (includeRepeatedStyle) {
        body.putBitLong(repeatedStyleId); // R24 cell-style index matches ID
        body.putBitLong(1); // cell style type
        body.putBitShort(0u); // no data
        body.putBitLong(repeatedStyleId);
        body.putBitLong(repeatedStyleClass);
        strings.putVariableText(version, "Generated repeated style");
    }

    object.putObjType(version, DRW_TableStyle::kDwgClassNum);
    dwgHandle ownHandle;
    ownHandle.ref = 0xA100u;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension-dictionary handle
    if (version > DRW::AC1024)
        object.putBit(0u); // no AcDs data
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

    dwgHandle parent;
    parent.code = DRW::DwgSoftPointer;
    parent.size = 2;
    parent.ref = 0xA200u;
    parent.ref64 = parent.ref;
    handles.putHandle(parent);
    dwgHandle tableCellStyleOwner;
    tableCellStyleOwner.code = DRW::DwgHardOwnership;
    tableCellStyleOwner.size = 2;
    tableCellStyleOwner.ref = 0xA300u;
    tableCellStyleOwner.ref64 = tableCellStyleOwner.ref;
    handles.putHandle(tableCellStyleOwner);
    if (dataFlag != 0u) {
        dwgHandle textStyle;
        textStyle.code = textStyleHandleCode;
        if (selectedWidth && !selectBorder)
            handles.putFixedHandle(textStyleHandleCode, selectedWidth, selectedReference);
        else
            handles.putHandle(textStyle);
    }
    if (dataFlag != 0u && includeBorder && borderEdgeFlags != 0u) {
        dwgHandle lineType;
        lineType.code = borderLineTypeHandleCode;
        if (selectedWidth && selectBorder)
            handles.putFixedHandle(borderLineTypeHandleCode, selectedWidth, selectedReference);
        else
            handles.putHandle(lineType);
    }
    handles.alignToByte();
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

bool makeTableStyleIdentityFrame(DRW::Version version,
                                 std::int32_t tableStyleId,
                                 std::int32_t tableStyleClass,
                                 bool includeRepeatedStyle,
                                 std::int32_t repeatedStyleId,
                                 std::int32_t repeatedStyleClass,
                                 TableStyleFrame& frame) {
    return makeTableStyleFrame(
        version, 5, 0u, frame, 0u, 0u, 0u, 0u, 0u,
        false, 0u, 0u, 1, 0, tableStyleId, tableStyleClass,
        includeRepeatedStyle, repeatedStyleId, repeatedStyleClass);
}

bool makeCellStyleMapIdentityFrame(DRW::Version version,
                                   std::int32_t styleId,
                                   std::int32_t styleClass,
                                   TableStyleFrame& frame) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), body(&codec), strings(&codec), handles(&codec);

    body.putBitLong(1); // one cell style
    body.putBitLong(1); // cell-style type
    body.putBitShort(0u); // no cell-style data
    body.putBitLong(styleId);
    body.putBitLong(styleClass);
    strings.putVariableText(version, "Generated cell style");

    // The direct object-codec vector uses a registered custom-class slot only
    // as the common object envelope; it does not test class-number dispatch.
    object.putObjType(version, DRW_TableStyle::kDwgClassNum);
    const bool hasExplicitObjectSize =
        version > DRW::AC1014 && version < DRW::AC1024;
    const std::size_t objectSizeBit = object.bitCount();
    if (hasExplicitObjectSize)
        object.putRawLong32(0u);
    dwgHandle ownHandle;
    ownHandle.ref = 0xA100u;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension-dictionary handle
    if (version > DRW::AC1024)
        object.putBit(0u); // no AcDs data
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

    dwgHandle parent;
    parent.code = DRW::DwgSoftPointer;
    parent.size = 2;
    parent.ref = 0xA200u;
    parent.ref64 = parent.ref;
    handles.putHandle(parent);
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    if (hasExplicitObjectSize)
        object.patchRawLong32AtBit(
            objectSizeBit, static_cast<std::uint32_t>(object.bitCount()));
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

template <typename T>
bool makeEncodedTableObjectFrame(
        DRW::Version version, const T& source,
        TableStyleFrame& frame, std::uint16_t objectType = DRW_TableStyle::kDwgClassNum) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW object(&codec), body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, &strings, &handles))
        return false;

    object.putObjType(version, objectType);
    const std::size_t objectSizeBit = object.bitCount();
    object.putRawLong32(0u); // object-size bounds are optional in this vector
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
    object.patchRawLong32AtBit(
        objectSizeBit, static_cast<std::uint32_t>(object.bitCount()));

    handles.alignToByte();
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

bool makeTableStyleContentFormatFrame(DRW::Version version,
                                     std::int32_t valueDataType,
                                     std::int32_t valueUnitType,
                                     std::int32_t cellAlignment,
                                     TableStyleFrame& frame) {
    return makeTableStyleFrame(version, 5, 1u, frame,
                               0u, 0u, 0u, 0u, 0u,
                               false, 0u, 0u, 1, 0, 4, 2, false, 101, 1,
                               valueDataType, valueUnitType, cellAlignment);
}

bool patchBitLongAt(std::vector<std::uint8_t>& bytes,
                    std::uint64_t bitOffset, std::int32_t value,
                    DRW_TextCodec *codec) {
    dwgBufferW encoded(codec);
    encoded.putBitLong(value);
    if (!encoded.isGood() || encoded.bitCount() != 10u
        || bitOffset > static_cast<std::uint64_t>(bytes.size()) * 8u
        || encoded.bitCount()
            > static_cast<std::uint64_t>(bytes.size()) * 8u - bitOffset)
        return false;
    for (std::uint64_t bit = 0; bit < encoded.bitCount(); ++bit) {
        const std::uint8_t sourceMask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit % 8u)));
        const bool set = (encoded.data()[bit / 8u] & sourceMask) != 0u;
        const std::uint64_t targetBit = bitOffset + bit;
        const std::uint8_t targetMask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(targetBit % 8u)));
        if (set)
            bytes[targetBit / 8u] |= targetMask;
        else
            bytes[targetBit / 8u] &= static_cast<std::uint8_t>(~targetMask);
    }
    return true;
}

bool replaceLegacyTableStyleReference(dwgBufferW& handles, int selectedRow,
                                      std::uint64_t reference,
                                      std::uint8_t code) {
    int row = 0;
    for (const auto& occurrence : handles.handleOccurrences()) {
        if (occurrence.reference != 0xA300u
            || occurrence.code != DRW::DwgHardPointer)
            continue;
        if (row++ != selectedRow)
            continue;
        if (occurrence.startBit % 8u || occurrence.endBit % 8u)
            return false;
        auto bytes = handles.data();
        const auto begin = bytes.begin() + occurrence.startBit / 8u;
        const auto end = bytes.begin() + occurrence.endBit / 8u;
        dwgBufferW token;
        token.putFixedHandle(code, 5, reference);
        const auto position = bytes.erase(begin, end);
        bytes.insert(position, token.data().begin(), token.data().end());
        dwgBufferW replacement;
        replacement.putBytes(bytes.data(), bytes.size());
        handles = std::move(replacement);
        return handles.isGood();
    }
    return false;
}

bool makeLegacyTableStyleFrame(
    const std::array<std::int32_t, 3>& unitTypes, TableStyleFrame& frame,
    std::array<std::uint64_t, 3>& unitOffsets, int wrongRowHandleIndex = -1,
    std::uint8_t wrongRowHandleRole = DRW::DwgHardPointer,
    const std::array<int, 3>& alignments = {{1, 1, 1}},
    const std::array<int, 3>& lineweights = {{0, 0, 0}},
    std::array<std::uint64_t, 6>* shortOffsets = nullptr,
    int wideRow = -1, std::uint64_t wideReference = 0,
    std::uint8_t wideRole = DRW::DwgHardPointer) {
    constexpr DRW::Version version = DRW::AC1021;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    TableStyleCodecProbe source;
    source.handle = 0xA100u;
    source.parentHandle = 0xA200u;
    source.setDwgCommonObjectState(0, 1, false); // match the frame's no-xdict flag
    source.m_name = "Generated legacy table style";
    source.m_rowStyles.resize(3u);
    for (std::size_t index = 0; index < source.m_rowStyles.size(); ++index) {
        DRW_TableStyleRowStyle& row = source.m_rowStyles[index];
        row.m_textStyleHandle = 0xA300u;
        row.m_textHeight = 2.5;
        row.m_textAlignment = alignments[index];
        row.m_textColor = 0;
        row.m_fillColor = 0;
        row.m_valueDataType = 0;
        row.m_valueUnitType = unitTypes[index];
        if (index == 0u && unitTypes[index] != 0 && unitTypes[index] != 1
            && unitTypes[index] != 2 && unitTypes[index] != 4
            && unitTypes[index] != 8)
            row.m_valueUnitType = 1;
        row.m_valueFormatString = "0.00";
        row.m_borders.resize(6u);
        for (DRW_TableStyleBorder& border : row.m_borders) {
            border.m_color = 0;
            border.m_lineWeight = lineweights[index];
        }
    }

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, &strings, &handles))
        return false;
    if (wideRow >= 0 && !replaceLegacyTableStyleReference(
            handles, wideRow, wideReference, wideRole))
        return false;
    if (wrongRowHandleIndex >= 0) {
        int rowIndex = 0;
        bool roleChanged = false;
        for (const DRW::DwgHandleWriteOccurrence& occurrence :
             handles.handleOccurrences()) {
            if (occurrence.reference != 0xA300u
                || occurrence.code != DRW::DwgHardPointer)
                continue;
            if (rowIndex++ != wrongRowHandleIndex)
                continue;
            if (occurrence.startBit % 8u != 0u
                || occurrence.startBit / 8u >= handles.data().size())
                return false;
            std::uint8_t& roleByte = handles.data()[
                static_cast<std::size_t>(occurrence.startBit / 8u)];
            roleByte = static_cast<std::uint8_t>(
                (wrongRowHandleRole << 4u) | (roleByte & 0x0Fu));
            roleChanged = true;
            break;
        }
        if (!roleChanged)
            return false;
    }

    // Walk the generated legacy body independently to locate each serialized
    // value-unit BL. Color and border fields are decoded through the public
    // bit-buffer primitives, so the mutation does not rely on hard-coded byte
    // offsets or a production parser's recorded spans.
    dwgBuffer bodyWalk(body.data().data(), body.size(), &codec);
    if (bodyWalk.getBitShort() != 0u || bodyWalk.getBitShort() != 0u)
        return false;
    (void)bodyWalk.getBitDouble();
    (void)bodyWalk.getBitDouble();
    (void)bodyWalk.getBit();
    (void)bodyWalk.getBit();
    for (std::size_t rowIndex = 0; rowIndex < unitOffsets.size(); ++rowIndex) {
        (void)bodyWalk.getBitDouble();
        if (shortOffsets)
            (*shortOffsets)[2u * rowIndex] = bodyWalk.getPosition() * 8u
                + bodyWalk.getBitPos();
        (void)bodyWalk.getBitShort();
        (void)bodyWalk.getCmColor(version);
        (void)bodyWalk.getCmColor(version);
        (void)bodyWalk.getBit();
        for (int border = 0; border < 6; ++border) {
            if (shortOffsets && border == 0)
                (*shortOffsets)[2u * rowIndex + 1u] = bodyWalk.getPosition() * 8u
                    + bodyWalk.getBitPos();
            (void)bodyWalk.getSBitShort();
            (void)bodyWalk.getBit();
            (void)bodyWalk.getCmColor(version);
        }
        (void)bodyWalk.getBitLong(); // value data type
        unitOffsets[rowIndex] = bodyWalk.getPosition() * 8u
            + bodyWalk.getBitPos();
        (void)bodyWalk.getBitLong(); // value unit type
        if (!bodyWalk.isGood())
            return false;
    }

    dwgBufferW object(&codec);
    object.putObjType(version, DRW_TableStyle::kDwgClassNum);
    const std::uint64_t objectSizeBit = object.bitCount();
    object.putRawLong32(0u); // patched R2007+ object size in bits
    dwgHandle ownHandle;
    ownHandle.ref = source.handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension-dictionary handle
    const std::uint64_t bodyStartBit = object.bitCount();
    if (shortOffsets)
        for (auto& offset : *shortOffsets) offset += bodyStartBit;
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

    const std::uint64_t objectSize = object.bitCount();
    if (objectSize > std::numeric_limits<std::uint32_t>::max())
        return false;
    object.patchRawLong32AtBit(objectSizeBit,
                               static_cast<std::uint32_t>(objectSize));

    handles.alignToByte();
    if (handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    const bool firstUnitNeedsPatch = unitTypes[0] != 0 && unitTypes[0] != 1
        && unitTypes[0] != 2 && unitTypes[0] != 4 && unitTypes[0] != 8;
    if (firstUnitNeedsPatch
        && !patchBitLongAt(frame.bytes, bodyStartBit + unitOffsets[0],
                           unitTypes[0], &codec))
        return false;
    return true;
}

bool makeAc1018LegacyTableStyleFrame(TableStyleFrame& frame,
                                     int wrongRowHandleIndex = -1,
                                     std::uint8_t wrongRowHandleRole =
                                         DRW::DwgHardPointer,
                                     int wideRow = -1,
                                     std::uint64_t wideReference = 0,
                                     std::uint8_t wideRole = DRW::DwgHardPointer) {
    constexpr DRW::Version version = DRW::AC1018;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    TableStyleCodecProbe source;
    source.handle = 0xA100u;
    source.parentHandle = 0xA200u;
    source.setDwgCommonObjectState(0, 1, false); // match the frame's no-xdict flag
    source.m_name = "Generated AC1018 legacy table style";
    source.m_rowStyles.resize(3u);
    for (DRW_TableStyleRowStyle& row : source.m_rowStyles) {
        row.m_textStyleHandle = 0xA300u;
        row.m_textHeight = 2.5;
        row.m_textAlignment = 1;
        row.m_borders.resize(6u);
    }

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, &strings, &handles))
        return false;
    if (wideRow >= 0 && !replaceLegacyTableStyleReference(
            handles, wideRow, wideReference, wideRole))
        return false;
    if (wrongRowHandleIndex >= 0) {
        int rowIndex = 0;
        bool roleChanged = false;
        for (const DRW::DwgHandleWriteOccurrence& occurrence :
             handles.handleOccurrences()) {
            if (occurrence.reference != 0xA300u
                || occurrence.code != DRW::DwgHardPointer)
                continue;
            if (rowIndex++ != wrongRowHandleIndex)
                continue;
            if (occurrence.startBit % 8u != 0u
                || occurrence.startBit / 8u >= handles.data().size())
                return false;
            std::uint8_t& roleByte = handles.data()[
                static_cast<std::size_t>(occurrence.startBit / 8u)];
            roleByte = static_cast<std::uint8_t>(
                (wrongRowHandleRole << 4u) | (roleByte & 0x0Fu));
            roleChanged = true;
            break;
        }
        if (!roleChanged)
            return false;
    }

    dwgBufferW object(&codec);
    object.putObjType(version, DRW_TableStyle::kDwgClassNum);
    const std::uint64_t sizeBit = object.bitCount();
    object.putRawLong32(0u);
    dwgHandle ownHandle;
    ownHandle.ref = source.handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension dictionary
    appendBits(object, body);
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood()
        || object.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    object.patchRawLong32AtBit(
        sizeBit, static_cast<std::uint32_t>(object.bitCount()));
    frame.bytes = object.data();
    return true;
}

void testTableStyleDataFlagRange(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1032;
    struct Case {
        std::uint16_t dataFlag;
        bool expectedRead;
    };
    const std::array<Case, 4> cases{{
        {0u, true}, {1u, true}, {2u, false}, {0xFFFFu, false}}};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        const bool built = makeTableStyleFrame(version, 5, item.dataFlag,
                                               frame);
        const std::string label = "AC1032 TABLESTYLE data flag "
            + std::to_string(item.dataFlag);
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
                 label + " follows the ODA 0/1 domain");
        if (item.expectedRead) {
            t.expect(input.isGood() && parsed.handle == 0xA100u
                         && parsed.m_name == "Generated table style"
                         && parsed.m_tableCellStyle.m_hasData
                             == (item.dataFlag == 1u)
                         && parsed.m_tableCellStyle.m_id == 4
                         && parsed.m_tableCellStyle.m_name == "Table"
                         && parsed.m_cellStyles.empty(),
                     label + " preserves the bounded TABLESTYLE fields");
            if (item.dataFlag == 1u)
                t.expect(parsed.m_tableCellStyle.m_contentFormat
                                 .m_valueFormatString == "0.00"
                             && parsed.m_tableCellStyle.m_contentFormat
                                    .m_textHeight == 2.5,
                         label + " populated style consumes content-format data");
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.m_name.empty()
                         && !parsed.m_tableCellStyle.m_hasData,
                     label + " refuses atomically and clears prior typed state");
        }
    }
}

void testTableStyleTypeDomain(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1032;
    struct Case {
        std::int32_t styleType;
        bool expectedRead;
    };
    const std::array<Case, 9> cases{{
        {1, true}, {2, true}, {3, true}, {4, true}, {5, true},
        {-1, false}, {0, false}, {6, false},
        {std::numeric_limits<std::int32_t>::max(), false}}};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        const bool built = makeTableStyleFrame(version, item.styleType, 0u,
                                               frame);
        const std::string label = "AC1032 TABLESTYLE type "
            + std::to_string(item.styleType);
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
                 label + " follows the ODA enumerated domain");
        if (item.expectedRead) {
            t.expect(input.isGood() && parsed.handle == 0xA100u
                         && parsed.m_name == "Generated table style"
                         && parsed.m_tableCellStyle.m_type == item.styleType
                         && !parsed.m_tableCellStyle.m_hasData
                         && parsed.m_tableCellStyle.m_name == "Table",
                     label + " preserves valid cell-style identity");
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.m_name.empty()
                         && parsed.m_tableCellStyle.m_type == 0,
                     label + " refuses atomically and clears prior typed state");
        }
    }
}

void testTableStyleMergeFlagDomain(TestContext& t) {
    constexpr DRW::Version version = DRW::AC1032;
    struct Case {
        std::uint32_t mergeFlags;
        bool expectedRead;
    };
    const std::array<Case, 8> cases{{
        {0u, true}, {0x8000u, true}, {0x10000u, true}, {0x18000u, true},
        {0x1u, false}, {0x4000u, false}, {0x20000u, false},
        {0x7FFFFFFFu, false}}};

    for (const Case& item : cases) {
        TableStyleFrame frame;
        const bool built = makeTableStyleFrame(version, 5, 1u, frame,
                                               item.mergeFlags);
        const std::string label = "AC1032 TABLESTYLE merge flags "
            + std::to_string(item.mergeFlags);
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
                 label + " follows the ODA merge-bit mask");
        if (item.expectedRead) {
            t.expect(input.isGood() && parsed.handle == 0xA100u
                         && parsed.m_tableCellStyle.m_hasData
                         && parsed.m_tableCellStyle.m_mergeFlags
                             == item.mergeFlags
                         && parsed.m_tableCellStyle.m_contentFormat
                                .m_valueFormatString == "0.00",
                     label + " retains flags and consumes following fields");
        } else {
            t.expect(!input.isGood() && parsed.handle == 0u
                         && parsed.m_name.empty()
                         && parsed.m_tableCellStyle.m_mergeFlags == 0u,
                     label + " refuses atomically and clears prior typed state");
        }
    }
}
}
