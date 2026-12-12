namespace {
bool makeTableEntryHandleFrame(
    DRW::Version version, DRW_TableEntry& source, std::uint16_t objectType,
    dwgBufferW& body, dwgBufferW& strings,
    const std::vector<VportHandleField>& fields, int wrongRoleIndex,
    bool canonicalNulls, VportHandleFrame& frame,
    int typedNullIndex = -1,
    std::uint8_t typedNullCode = DRW::DwgNullReference,
    int relativeSoftPointerIndex = -1,
    std::uint32_t relativeSoftPointerValue = 0u) {
    dwgBufferW object;
    object.putObjType(version, objectType);
    const bool explicitPrefixObjectSize =
        version > DRW::AC1014 && version < DRW::AC1024;
    const std::uint64_t prefixObjectSizeBit = object.bitCount();
    if (explicitPrefixObjectSize)
        object.putRawLong32(0u);
    dwgHandle own;
    own.code = DRW::DwgHardPointer;
    own.rawCode = own.code;
    own.ref = source.handle;
    own.ref64 = own.ref;
    object.putHandle(own);
    object.putBitShort(0u); // no EED
    const std::uint64_t legacyObjectSizeBit = object.bitCount();
    if (version < DRW::AC1015)
        object.putRawLong32(0u); // R13/R14 table-record object size
    object.putBitLong(static_cast<std::int32_t>(source.reactorHandles.size()));
    if (version > DRW::AC1015)
        object.putBit(source.extensionDictionaryFlag());
    if (version > DRW::AC1024)
        object.putBit(0u); // no AcDs data
    appendBits(object, body);
    object.alignToByte();

    if (version > DRW::AC1018) {
        strings.alignToByte();
        if (!strings.data().empty())
            object.putBytes(strings.data().data(), strings.size());
        for (int bit = 0; bit < 7; ++bit)
            object.putBit(0u);
        const std::uint64_t stringBits = strings.size() * 8u + 7u;
        if (stringBits > std::numeric_limits<std::uint16_t>::max())
            return false;
        object.putRawShort16(static_cast<std::uint16_t>(stringBits));
        object.putBit(1u);
        object.alignToByte();
    }

    dwgBufferW handles;
    const auto put = [&handles, canonicalNulls, wrongRoleIndex,
                      typedNullIndex, typedNullCode,
                      relativeSoftPointerIndex, relativeSoftPointerValue,
                      &source](
        std::size_t index, const VportHandleField& field) {
        const bool typedNull = static_cast<int>(index) == typedNullIndex;
        const bool relativeSoftPointer =
            static_cast<int>(index) == relativeSoftPointerIndex;
        dwgHandle value;
        value.code = canonicalNulls ? DRW::DwgNullReference
            : (relativeSoftPointer ? 0x0Cu
                : typedNull ? typedNullCode
                : static_cast<int>(index) == wrongRoleIndex
                ? (field.role == DRW::DwgHardOwnership
                    ? DRW::DwgSoftPointer : DRW::DwgHardOwnership)
                : field.role);
        value.rawCode = value.code;
        if (canonicalNulls || typedNull) {
            value.ref = 0u;
        } else if (relativeSoftPointer) {
            value.ref = relativeSoftPointerValue != 0u
                ? relativeSoftPointerValue : source.handle - field.target;
        } else {
            value.ref = field.target;
        }
        value.ref64 = value.ref;
        handles.putHandle(value);
    };
    for (std::size_t index = 0u; index < fields.size(); ++index)
        put(index, fields[index]);
    dwgHandle sentinel;
    sentinel.code = DRW::DwgHardPointer;
    sentinel.rawCode = sentinel.code;
    sentinel.ref = 0xCAFEu;
    sentinel.ref64 = sentinel.ref;
    handles.putHandle(sentinel);
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood())
        return false;
    if (explicitPrefixObjectSize)
        object.patchRawLong32AtBit(
            prefixObjectSizeBit, static_cast<std::uint32_t>(object.bitCount()));
    else if (version < DRW::AC1015)
        if (!patchRawLong32AtAnyBit(
                object.data(), legacyObjectSizeBit,
                static_cast<std::uint32_t>(object.bitCount())))
            return false;
    frame.handleStartBit = object.bitCount();
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

bool makeVportHandleFrame(DRW::Version version, VportCodecProbe& source,
                          int wrongRoleIndex, bool canonicalNulls,
                          VportHandleFrame& frame,
                          bool relativeControl = false,
                          std::uint32_t relativeControlOffset = 0u) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), ignoredHandles(&codec);
    if (!source.encodeDwg(version, &body, &strings, &ignoredHandles))
        return false;
    auto fields = vportHandleFieldsFor(version, source);
    if (relativeControl) {
        if (fields.empty() || source.handle <= fields.front().target)
            return false;
        fields.front().role = 0x0Cu;
    }
    return makeTableEntryHandleFrame(version, source, 65u, body, strings,
                                     fields, wrongRoleIndex, canonicalNulls,
                                     frame, -1, DRW::DwgNullReference,
                                     relativeControl ? 0 : -1,
                                     relativeControlOffset);
}

std::vector<VportHandleField> ucsHandleFieldsFor(
    DRW::Version version, const UcsCodecProbe& source) {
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
    if (version > DRW::AC1014) {
        fields.push_back({"baseUcs", DRW::DwgHardPointer,
                          source.baseUcsHandle.ref});
        fields.push_back({"namedUcs", DRW::DwgHardPointer,
                          source.namedUcsHandle.ref});
    }
    return fields;
}

bool makeUcsHandleFrame(DRW::Version version, UcsCodecProbe& source,
                        int wrongRoleIndex, bool canonicalNulls,
                        VportHandleFrame& frame) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), ignoredHandles(&codec);
    if (!source.encodeDwg(version, &body, &strings, &ignoredHandles))
        return false;
    const auto fields = ucsHandleFieldsFor(version, source);
    return makeTableEntryHandleFrame(version, source, 63u, body, strings,
                                     fields, wrongRoleIndex, canonicalNulls,
                                     frame);
}

std::vector<VportHandleField> viewHandleFieldsFor(
    DRW::Version version, const ViewCodecProbe& source) {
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
                          source.m_backgroundHandle});
        fields.push_back({"visualStyle", DRW::DwgHardPointer,
                          source.m_visualStyleHandle});
        fields.push_back({"sun", DRW::DwgHardOwnership,
                          source.m_sunHandle});
    }
    if (version > DRW::AC1014 && source.hasUCS) {
        fields.push_back({"baseUcs", DRW::DwgHardPointer,
                          source.baseUCS_ID});
        fields.push_back({"namedUcs", DRW::DwgHardPointer,
                          source.namedUCS_ID});
    }
    if (version > DRW::AC1018)
        fields.push_back({"liveSection", DRW::DwgSoftPointer,
                          source.m_liveSectionHandle});
    return fields;
}

bool makeViewHandleFrame(DRW::Version version, ViewCodecProbe& source,
                         int wrongRoleIndex, bool canonicalNulls,
                         VportHandleFrame& frame, int typedNullIndex = -1,
                         std::uint8_t typedNullCode = DRW::DwgNullReference) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), ignoredHandles(&codec);
    if (!source.encodeDwg(version, &body, &strings, &ignoredHandles))
        return false;
    const auto fields = viewHandleFieldsFor(version, source);
    return makeTableEntryHandleFrame(version, source, 61u, body, strings,
                                     fields, wrongRoleIndex, canonicalNulls,
                                     frame, typedNullIndex, typedNullCode);
}

bool mutateDimstyleReservedCmcIndex(dwgBufferW& bodyData,
                                    DRW_TextCodec* codec) {
    dwgBuffer wire(bodyData.data().data(), bodyData.size(), codec);
    (void)wire.getBitShort(); // xref flags
    for (unsigned index = 0; index < 9u; ++index)
        (void)wire.getBitDouble();
    (void)wire.getBitDouble(); // DIMFXL
    (void)wire.getBitDouble(); // DIMJOGANG
    (void)wire.getBitShort(); // DIMTFILL
    const std::uint64_t indexStartBit = wire.getPosition() * 8u
        + wire.getBitPos();
    if (!wire.isGood() || wire.getBitShort() != 0u
        || indexStartBit + 2u > bodyData.bitCount())
        return false;

    // The valid reserved BS zero is encoded as 10; change it to the same-size
    // 256 encoding 11 so following CMC bytes remain aligned.
    std::vector<std::uint8_t>& bytes = bodyData.data();
    for (unsigned index = 0; index < 2u; ++index) {
        const std::uint64_t bit = indexStartBit + index;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        std::uint8_t& byte = bytes[static_cast<std::size_t>(bit >> 3u)];
        byte = static_cast<std::uint8_t>(byte | mask);
    }
    return true;
}

bool makeDbColorFrame(DRW::Version version, const DbColorCodecProbe& source,
                      const dwgBufferW& bodyData,
                      const dwgBufferW& stringData,
                      const dwgBufferW& handleData, DbColorFrame& frame) {
    dwgBufferW object;
    object.putObjType(version, DRW_DbColor::kDwgClassNum);
    dwgHandle ownHandle;
    ownHandle.ref = source.handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(static_cast<std::int32_t>(source.reactorHandles.size()));
    object.putBit(source.extensionDictionaryFlag());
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

bool makeMLineStyleFrame(DRW::Version version,
                         const MLineStyleCodecProbe& source,
                         const dwgBufferW& bodyData,
                         const dwgBufferW& stringData,
                         const dwgBufferW& handleData,
                         MLineStyleFrame& frame) {
    dwgBufferW object;
    object.putObjType(version, 73u); // fixed MLINESTYLE object type
    const bool explicitObjectSize = version >= DRW::AC1015 && version < DRW::AC1024;
    const std::uint64_t objectSizeBit = object.bitCount();
    if (explicitObjectSize)
        object.putRawLong32(0u);
    dwgHandle ownHandle;
    ownHandle.ref = source.handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(static_cast<std::int32_t>(
        source.reactorHandles.size()));
    if (version > DRW::AC1015)
        object.putBit(source.extensionDictionaryFlag());
    if (version > DRW::AC1024)
        object.putBit(0u); // no R2013+ AcDs binary data
    appendBits(object, bodyData);
    frame.bodyEndBit = object.bitCount();
    object.alignToByte();

    dwgBufferW strings = stringData;
    strings.alignToByte();
    frame.bodyBytes = bodyData.data();
    frame.stringBytes = strings.data();
    if (version > DRW::AC1018) {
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

    if (explicitObjectSize)
        object.patchRawLong32AtBit(objectSizeBit,
                                   static_cast<std::uint32_t>(object.bitCount()));

    frame.handleStartBit = static_cast<std::uint64_t>(object.size()) * 8u;
    dwgBufferW handles = handleData;
    dwgHandle sentinel;
    sentinel.code = DRW::DwgHardPointer;
    sentinel.ref = 0xCAFEu;
    handles.putHandle(sentinel);
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    handles.alignToByte();
    frame.handleBytes = handles.data();
    if (!object.isGood() || !handles.isGood())
        return false;
    object.putBytes(handles.data().data(), handles.size());
    if (!object.isGood())
        return false;
    frame.bytes = object.data();
    return true;
}

bool overwriteMLineStyleFillCmc(dwgBufferW& bodyData,
                               DRW_TextCodec* codec,
                               std::uint8_t method,
                               std::uint32_t payload) {
    dwgBuffer wire(bodyData.data().data(), bodyData.data().size(), codec);
    (void)wire.getBitShort(); // style flags
    if (!wire.isGood() || wire.getBitShort() != 0u)
        return false;
    const std::uint64_t packedStartBit =
        wire.getPosition() * 8u + wire.getBitPos();
    (void)wire.getBitLong(); // packed method/value
    (void)wire.getRawChar8(); // optional-name flags
    if (!wire.isGood())
        return false;

    const std::uint64_t payloadStartBit = packedStartBit + 2u;
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(bodyData.data().size()) * 8u;
    if (payloadStartBit > totalBits || 32u > totalBits - payloadStartBit)
        return false;
    std::vector<std::uint8_t>& bytes = bodyData.data();
    for (unsigned byteIndex = 0; byteIndex < 4u; ++byteIndex) {
        // BitLong's raw payload is little-endian even though bits inside each
        // emitted byte are filled MSB-first.
        const std::uint8_t rawByte = byteIndex == 3u
            ? method
            : static_cast<std::uint8_t>(payload >> (byteIndex * 8u));
        const std::uint64_t byteStart = payloadStartBit + byteIndex * 8u;
        for (unsigned bitIndex = 0; bitIndex < 8u; ++bitIndex) {
            const std::uint64_t bit = byteStart + bitIndex;
            const std::uint8_t mask = static_cast<std::uint8_t>(
                1u << (7u - static_cast<unsigned>(bit & 7u)));
            const bool value = (rawByte & (1u << (7u - bitIndex))) != 0u;
            std::uint8_t& outputByte =
                bytes[static_cast<std::size_t>(bit >> 3u)];
            outputByte = value
                ? static_cast<std::uint8_t>(outputByte | mask)
                : static_cast<std::uint8_t>(outputByte & ~mask);
        }
    }
    return true;
}

bool mutateMLineStyleReservedCmcIndexes(
        dwgBufferW& bodyData, DRW_TextCodec* codec,
        bool mutateFill, std::size_t mutateElement) {
    dwgBuffer wire(bodyData.data().data(), bodyData.size(), codec);
    (void)wire.getBitShort(); // style flags
    std::vector<std::uint64_t> colorIndexBits;
    const auto readColor = [&wire, &colorIndexBits]() {
        const std::uint64_t indexStart = wire.getPosition() * 8u
            + wire.getBitPos();
        if (!wire.isGood() || wire.getBitShort() != 0u)
            return false;
        (void)wire.getBitLong(); // packed method/value
        (void)wire.getRawChar8(); // optional-name flags
        if (!wire.isGood())
            return false;
        colorIndexBits.push_back(indexStart);
        return true;
    };
    if (!wire.isGood() || !readColor())
        return false;
    (void)wire.getBitDouble(); // start angle
    (void)wire.getBitDouble(); // end angle
    const std::uint8_t elementCount = wire.getRawChar8();
    for (std::size_t i = 0; i < elementCount; ++i) {
        (void)wire.getBitDouble(); // offset
        if (!wire.isGood() || !readColor())
            return false;
        (void)wire.getSBitShort(); // pre-R2018 linetype index
    }
    if (!wire.isGood() || colorIndexBits.size() != elementCount + 1u
        || (!mutateFill && mutateElement >= elementCount))
        return false;

    std::vector<std::uint8_t>& bytes = bodyData.data();
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(bytes.size()) * 8u;
    const auto writeNonzeroIndex = [&bytes, totalBits](
            std::uint64_t startBit) {
        if (startBit > totalBits || 2u > totalBits - startBit)
            return false;
        // The valid zero BS is encoded as 10; 256 uses the same-size 11 tag.
        for (unsigned bitIndex = 0; bitIndex < 2u; ++bitIndex) {
            const std::uint64_t bit = startBit + bitIndex;
            const std::uint8_t mask = static_cast<std::uint8_t>(
                1u << (7u - static_cast<unsigned>(bit & 7u)));
            bytes[static_cast<std::size_t>(bit >> 3u)] =
                static_cast<std::uint8_t>(
                    bytes[static_cast<std::size_t>(bit >> 3u)] | mask);
        }
        return true;
    };
    if (mutateFill && !writeNonzeroIndex(colorIndexBits[0]))
        return false;
    return mutateElement >= elementCount
        || writeNonzeroIndex(colorIndexBits[mutateElement + 1u]);
}

bool overwriteSunCmcMethod(std::vector<std::uint8_t>& bodyBytes,
                           DRW_TextCodec* codec, std::uint8_t method) {
    dwgBuffer wire(bodyBytes.data(), bodyBytes.size(), codec);
    (void)wire.getBitLong(); // class version
    (void)wire.getBit(); // on/off
    (void)wire.getBitShort(); // reserved CMC index
    const std::uint64_t packedStartBit = wire.getPosition() * 8u
        + wire.getBitPos();
    const std::uint32_t packed = static_cast<std::uint32_t>(
        wire.getBitLong());
    if (!wire.isGood() || (packed >> 24u) != dwgColor::ACI)
        return false;
    // C3/C5 words use the 2-bit full-RL BitLong form before their 32-bit
    // method/value payload.
    const std::uint64_t methodStartBit = packedStartBit + 2u + 24u;
    const std::uint64_t totalBits =
        static_cast<std::uint64_t>(bodyBytes.size()) * 8u;
    if (methodStartBit > totalBits || 8u > totalBits - methodStartBit)
        return false;
    for (unsigned bitIndex = 0; bitIndex < 8u; ++bitIndex) {
        const std::uint64_t bit = methodStartBit + bitIndex;
        const std::uint8_t mask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned>(bit & 7u)));
        std::uint8_t& byte = bodyBytes[static_cast<std::size_t>(bit >> 3u)];
        const bool value =
            (method & (1u << (7u - bitIndex))) != 0u;
        byte = value ? static_cast<std::uint8_t>(byte | mask)
                     : static_cast<std::uint8_t>(byte & ~mask);
    }
    return true;
}

bool makeSunFrame(DRW::Version version, SunCodecProbe& source,
                  SunFrame& frame, bool mutateToForeground = false) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &body, &handles, &strings))
        return false;
    if (mutateToForeground
        && !overwriteSunCmcMethod(body.data(), &codec,
                                  dwgColor::FOREGROUND))
        return false;
    frame.bodyBytes = body.data();

    dwgHandle sentinel;
    sentinel.code = DRW::DwgHardPointer;
    sentinel.ref = 0xCAFEu;
    handles.putHandle(sentinel);
    handles.alignToByte();

    dwgBufferW object(&codec);
    object.putObjType(version, DRW_Sun::kDwgClassNum);
    dwgHandle ownHandle;
    ownHandle.ref = source.handle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(static_cast<std::int32_t>(source.reactorHandles.size()));
    object.putBit(source.extensionDictionaryFlag());
    appendBits(object, body);
    object.alignToByte();

    strings.alignToByte();
    frame.stringBytes = strings.data();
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

void testDbColorUnsupportedMethodRefusal(TestContext& t) {
    struct ColorCase {
        std::uint8_t method;
        std::uint16_t index;
        std::int32_t rgb;
        std::uint8_t flags;
        const char *name;
        const char *bookName;
        const char *label;
    };
    const std::array<ColorCase, 4> supported {{
        {dwgColor::BYLAYER, 256u, -1, 1u, "", "", "ByLayer flagged-empty"},
        {dwgColor::BYBLOCK, 0u, -1, 3u, "block-name", "block-book",
         "ByBlock named"},
        {dwgColor::RGB, 256u, 0x123456, 3u, "rgb-name", "rgb-book",
         "RGB named"},
        {dwgColor::ACIS, 42u, -1, 2u, "", "aci-book", "ACI book-only"}
    }};
    for (const ColorCase& item : supported) {
        DbColorCodecProbe color;
        color.handle = 0xA100u;
        color.parentHandle = 0xA200u;
        color.setDwgCommonObjectState(0, 1, false);
        color.colorMethod = item.method;
        color.colorIndex = item.index;
        color.rgb = item.rgb;
        color.name = item.name;
        color.bookName = item.bookName;
        color.colorDwgFlags = item.flags;
        color.colorDwgIndex = 0u;
        color.colorDwgMetadataPresent = true;
        dwgBufferW body, strings, handles;
        const bool encoded = color.encodeDwg(
            DRW::AC1024, &body, &strings, &handles);
        t.expect(encoded && !body.data().empty() && !handles.data().empty(),
                 std::string("DBCOLOR supported ") + item.name
                     + " method remains encodable");
        if (!encoded)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer wire(body.data().data(), body.data().size(), &codec);
        dwgBuffer stringWire(strings.data().data(), strings.data().size(),
                             &codec);
        std::int32_t wireRgb = -1;
        bool wireHasRgb = false;
        std::uint8_t wireMethod = 0u;
        std::uint8_t wireFlags = 0u;
        std::uint16_t wireIndex = 0u;
        UTF8STRING wireName, wireBookName;
        const std::uint32_t wireScalar = wire.getCmColor(
            DRW::AC1024, &wireRgb, &stringWire, &wireName, &wireBookName,
            &wireHasRgb, &wireMethod, &wireFlags, &wireIndex);
        t.expect(wire.isGood() && stringWire.isGood() && wireIndex == 0u
                     && wireScalar == item.index && wireRgb == item.rgb
                     && wireHasRgb == (item.rgb >= 0)
                     && wireMethod == item.method && wireFlags == item.flags
                     && wireName == item.name
                     && wireBookName == item.bookName,
                 std::string("DBCOLOR ") + item.label
                     + " independent wire walk preserves flags/index/names");

        DbColorFrame frame;
        const bool framed = makeDbColorFrame(
            DRW::AC1024, color, body, strings, handles, frame);
        t.expect(framed, std::string("DBCOLOR supported ") + item.name
                     + " method frame builds");
        if (!framed)
            continue;

        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        DbColorCodecProbe parsed;
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, frame.handleBits);
        t.expect(read && input.isGood() && parsed.handle == color.handle
                     && parsed.parentHandle == color.parentHandle
                     && parsed.colorMethod == item.method
                     && parsed.colorIndex == item.index
                     && parsed.rgb == item.rgb
                     && parsed.name == item.name
                     && parsed.bookName == item.bookName
                     && parsed.colorDwgFlags == item.flags
                     && parsed.colorDwgIndex == 0u
                     && parsed.colorDwgMetadataPresent,
                 std::string("DBCOLOR ") + item.label
                     + " parser retains complete CMC metadata");

        DbColorCodecProbe copied(parsed);
        DbColorCodecProbe assigned;
        assigned = parsed;
        const bool copyRetained =
            copied.colorDwgFlags == item.flags
            && copied.colorDwgIndex == 0u
            && copied.colorDwgMetadataPresent
            && copied.name == item.name && copied.bookName == item.bookName
            && assigned.colorDwgFlags == item.flags
            && assigned.colorDwgIndex == 0u
            && assigned.colorDwgMetadataPresent;
        assigned.reset();
        t.expect(copyRetained && assigned.colorDwgFlags == 0u
                     && assigned.colorDwgIndex == 0u
                     && !assigned.colorDwgMetadataPresent,
                 std::string("DBCOLOR ") + item.label
                     + " CMC metadata copies and resets");
    }

    const auto refusesBeforeOutput = [&](const char* label,
                                         std::uint8_t flags,
                                         std::uint16_t index,
                                         const char* name,
                                         const char* bookName,
                                         bool detachedStrings) {
        DbColorCodecProbe invalid;
        invalid.colorMethod = dwgColor::ACIS;
        invalid.colorIndex = 42u;
        invalid.colorDwgFlags = flags;
        invalid.colorDwgIndex = index;
        invalid.colorDwgMetadataPresent = true;
        invalid.name = name;
        invalid.bookName = bookName;
        dwgBufferW body, strings, handles;
        const bool encoded = invalid.encodeDwg(
            DRW::AC1024, &body, detachedStrings ? &strings : nullptr,
            &handles);
        t.expect(!encoded && body.bitCount() == 0u && strings.bitCount() == 0u
                     && handles.bitCount() == 0u,
                 label);
    };
    refusesBeforeOutput(
        "DBCOLOR rejects nonzero reserved CMC index", 0u, 1u, "", "", true);
    refusesBeforeOutput(
        "DBCOLOR rejects unknown CMC flags", 0x80u, 0u, "", "", true);
    refusesBeforeOutput(
        "DBCOLOR rejects unflagged color name", 0u, 0u, "unflagged", "",
        true);
    refusesBeforeOutput(
        "DBCOLOR rejects unflagged book name", 0u, 0u, "", "unflagged",
        true);
    refusesBeforeOutput(
        "DBCOLOR requires detached stream for flagged-empty name", 1u, 0u,
        "", "", false);

    const std::array<std::pair<std::uint8_t, const char*>, 6> unsupported {{
        {dwgColor::BYPEN, "ByPen"},
        {dwgColor::FOREGROUND, "Foreground"},
        {dwgColor::LAYER_OFF, "LayerOff"},
        {dwgColor::LAYER_FROZEN, "LayerFrozen"},
        {dwgColor::NONE, "None"},
        {0xC9u, "unknown"}
    }};
    for (const auto& item : unsupported) {
        DbColorCodecProbe color;
        color.handle = 0xA100u;
        color.parentHandle = 0xA200u;
        color.setDwgCommonObjectState(0, 1, false);
        color.colorMethod = item.first;
        color.colorIndex = 256u;
        color.name = "LOCAL_UNSUPPORTED";
        dwgBufferW body, strings, handles;
        const bool encoded = color.encodeDwg(
            DRW::AC1024, &body, &strings, &handles);
        t.expect(!encoded && body.data().empty() && strings.data().empty()
                     && handles.data().empty(),
                 std::string("DBCOLOR unsupported ") + item.second
                     + " method refuses before emitting bytes");

        // Build the common handle stream with a valid method, then construct
        // the CMC bytes literally. The method-tagged packed BL is deliberately
        // outside DRW_DbColor's C0-C3 public value model; no payload grammar is
        // inferred for these generated refusal controls.
        DbColorCodecProbe handleSource;
        handleSource.handle = color.handle;
        handleSource.parentHandle = color.parentHandle;
        handleSource.setDwgCommonObjectState(0, 1, false);
        handleSource.colorMethod = dwgColor::BYLAYER;
        dwgBufferW ignoredBody, handleStrings, handleStream;
        const bool handleSourceEncoded = handleSource.encodeDwg(
            DRW::AC1024, &ignoredBody, &handleStrings, &handleStream);
        t.expect(handleSourceEncoded,
                 std::string("DBCOLOR ") + item.second
                     + " refusal handle control builds");
        if (!handleSourceEncoded)
            continue;

        const std::uint32_t payload = item.first == dwgColor::FOREGROUND
            ? 7u : 0u;
        const std::uint32_t packed =
            (static_cast<std::uint32_t>(item.first) << 24u) | payload;
        dwgBufferW unsupportedBody;
        unsupportedBody.putBitShort(0u); // reserved CMC index
        unsupportedBody.putBitLong(static_cast<std::int32_t>(packed));
        unsupportedBody.putRawChar8(0u); // no optional names
        DbColorFrame frame;
        const bool framed = makeDbColorFrame(
            DRW::AC1024, handleSource, unsupportedBody, handleStrings,
            handleStream,
            frame);
        t.expect(framed, std::string("DBCOLOR unsupported ") + item.second
                     + " method frame builds");
        if (!framed)
            continue;

        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1024, false);
        dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
        DbColorCodecProbe parsed;
        parsed.colorIndex = 23u;
        parsed.rgb = 0x123456;
        parsed.colorMethod = dwgColor::RGB;
        parsed.name = "STALE_NAME";
        parsed.bookName = "STALE_BOOK";
        const bool read = parsed.parseDwg(
            DRW::AC1024, &input, frame.handleBits);
        t.expect(!read && !input.isGood() && parsed.handle == 0u
                     && parsed.parentHandle == 0
                     && parsed.colorIndex == 0u && parsed.rgb == -1
                     && parsed.colorMethod == 0u && parsed.name.empty()
                     && parsed.bookName.empty(),
                 std::string("DBCOLOR unsupported ") + item.second
                     + " method refuses without publishing normalized color state");
    }
}

void testMLineStyleR2018HandleRoles(TestContext& t) {
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1032, false);
    MLineStyleCodecProbe source;
    source.handle = 0xA100u;
    source.parentHandle = 0xA200u;
    source.setDwgCommonObjectState(0, 1, false);
    source.name = "R2018_HANDLE_PROFILE";
    source.description = "generated handle-role control";
    source.flags = 3;
    source.fillColor = 256;
    source.startAngle = 45.0;
    source.endAngle = 135.0;
    for (std::size_t i = 0; i < 2u; ++i) {
        DRW_MLineElement element;
        element.offset = i == 0u ? 0.5 : -0.25;
        element.color = 256;
        element.linetypeHandle = i == 0u ? 0xA301u : 0xA302u;
        source.elements.push_back(std::move(element));
    }

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    const bool encoded = source.encodeDwg(
        DRW::AC1032, &body, &strings, &handles);
    t.expect(encoded && body.isGood() && strings.isGood()
                 && handles.isGood(),
             "AC1032 MLINESTYLE source with per-element handle references builds");
    if (!encoded)
        return;
    MLineStyleFrame frame;
    const bool framed = makeMLineStyleFrame(
        DRW::AC1032, source, body, strings, handles, frame);
    t.expect(framed, "AC1032 MLINESTYLE handle frame builds");
    if (!framed)
        return;

    dwgBuffer wire(frame.handleBytes.data(), frame.handleBytes.size());
    const dwgHandle parent = wire.getHandle();
    bool spansMatch = wire.isGood() && parent.rawCode == DRW::DwgSoftPointer
        && parent.ref == source.parentHandle;
    MLineStyleCodecProbe parsed;
    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    const bool parsedOk = parsed.parseDwg(DRW::AC1032, &input,
                                          frame.handleBits);
    const auto& spans = parsed.getLinetypeHandleSpans();
    spansMatch = spansMatch && parsedOk && spans.size() == 2u
        && parsed.elements.size() == 2u
        && std::abs(parsed.startAngle - source.startAngle) <= 1e-12
        && std::abs(parsed.endAngle - source.endAngle) <= 1e-12;
    for (std::size_t i = 0; spansMatch && i < 2u; ++i) {
        const std::uint64_t startBit = frame.handleStartBit
            + static_cast<std::uint64_t>(wire.getPosition()) * 8u
            + wire.getBitPos();
        const dwgHandle expected = wire.getHandle();
        const std::uint64_t endBit = frame.handleStartBit
            + static_cast<std::uint64_t>(wire.getPosition()) * 8u
            + wire.getBitPos();
        const DRW_DwgSubrecordRange& span = spans[i];
        spansMatch = wire.isGood()
            && expected.rawCode == DRW::DwgHardPointer
            && expected.ref == source.elements[i].linetypeHandle
            && span.m_name == "element[" + std::to_string(i)
                + "].linetypeHandle"
            && span.m_startBit == startBit
            && span.m_bitSize == endBit - startBit
            && span.m_version == DRW::AC1032
            && span.m_rawHandleCode == expected.rawCode
            && span.m_parseComplete
            && parsed.elements[i].linetypeHandle == expected.ref;
    }
    const dwgHandle sentinel = wire.getHandle();
    spansMatch = spansMatch && wire.isGood()
        && sentinel.rawCode == DRW::DwgHardPointer
        && sentinel.ref == 0xCAFEu;
    t.expect(spansMatch,
             "AC1032 MLINESTYLE hard-pointer roles and exact spans match an independent handle-stream walk");

    for (std::size_t wrongIndex = 0; wrongIndex < 2u; ++wrongIndex) {
        std::vector<std::uint8_t> roles(2u, DRW::DwgHardPointer);
        roles[wrongIndex] = DRW::DwgSoftPointer;
        dwgBufferW wrongHandles(&codec);
        const bool built = makeMLineStyleR2018HandleStream(
            source.parentHandle,
            {source.elements[0].linetypeHandle,
             source.elements[1].linetypeHandle}, roles, wrongHandles);
        MLineStyleFrame wrongFrame;
        const bool wrongFramed = built && makeMLineStyleFrame(
            DRW::AC1032, source, body, strings, wrongHandles, wrongFrame);
        t.expect(wrongFramed,
                 "AC1032 MLINESTYLE wrong-role frame builds");
        if (!wrongFramed)
            continue;
        dwgBuffer wrongInput(wrongFrame.bytes.data(),
                             wrongFrame.bytes.size(), &codec);
        const bool rejected = !parsed.parseDwg(
            DRW::AC1032, &wrongInput, wrongFrame.handleBits);
        t.expect(rejected && parsed.elements.empty()
                     && parsed.getLinetypeHandleSpans().empty(),
                 "AC1032 MLINESTYLE rejects each non-hard linetype role atomically");
        dwgBuffer retryInput(frame.bytes.data(), frame.bytes.size(), &codec);
        t.expect(parsed.parseDwg(DRW::AC1032, &retryInput,
                                 frame.handleBits)
                     && parsed.getLinetypeHandleSpans().size() == 2u,
                 "AC1032 MLINESTYLE corrected role retries on the same object");
    }

    dwgBufferW nullHandles(&codec);
    const bool nullBuilt = makeMLineStyleR2018HandleStream(
        source.parentHandle,
        {0u, source.elements[1].linetypeHandle},
        {DRW::DwgNullReference, DRW::DwgHardPointer}, nullHandles);
    MLineStyleFrame nullFrame;
    const bool nullFramed = nullBuilt && makeMLineStyleFrame(
        DRW::AC1032, source, body, strings, nullHandles, nullFrame);
    bool nullRead = false;
    if (nullFramed) {
        dwgBuffer nullInput(nullFrame.bytes.data(), nullFrame.bytes.size(),
                            &codec);
        nullRead = parsed.parseDwg(DRW::AC1032, &nullInput,
                                   nullFrame.handleBits);
    }
    t.expect(nullFramed && nullRead
                 && !parsed.elements.empty()
                 && parsed.elements[0].linetypeHandle == 0u
                 && parsed.getLinetypeHandleSpans().size() == 2u
                 && parsed.getLinetypeHandleSpans()[0].m_rawHandleCode
                     == DRW::DwgNullReference,
             "AC1032 MLINESTYLE accepts only the canonical null linetype handle");

    MLineStyleCodecProbe nullWriterSource = source;
    nullWriterSource.elements[0].linetypeHandle = 0u;
    dwgBufferW nullWriterBody(&codec), nullWriterStrings(&codec),
        nullWriterHandles(&codec);
    const bool nullWriterEncoded = nullWriterSource.encodeDwg(
        DRW::AC1032, &nullWriterBody, &nullWriterStrings,
        &nullWriterHandles);
    MLineStyleFrame nullWriterFrame;
    const bool nullWriterFramed = nullWriterEncoded
        && makeMLineStyleFrame(DRW::AC1032, nullWriterSource,
                               nullWriterBody, nullWriterStrings,
                               nullWriterHandles, nullWriterFrame);
    bool nullWriterRoundTrip = nullWriterFramed;
    if (nullWriterRoundTrip) {
        dwgBuffer encodedHandles(nullWriterFrame.handleBytes.data(),
                                 nullWriterFrame.handleBytes.size());
        (void)encodedHandles.getHandle(); // common owner
        const dwgHandle nullReference = encodedHandles.getHandle();
        const dwgHandle nextReference = encodedHandles.getHandle();
        const dwgHandle writerSentinel = encodedHandles.getHandle();
        dwgBuffer encodedInput(nullWriterFrame.bytes.data(),
                               nullWriterFrame.bytes.size(), &codec);
        MLineStyleCodecProbe nullWriterParsed;
        nullWriterRoundTrip = encodedHandles.isGood()
            && nullReference.rawCode == DRW::DwgNullReference
            && nullReference.ref == 0u
            && nextReference.rawCode == DRW::DwgHardPointer
            && nextReference.ref == source.elements[1].linetypeHandle
            && writerSentinel.rawCode == DRW::DwgHardPointer
            && writerSentinel.ref == 0xCAFEu
            && nullWriterParsed.parseDwg(DRW::AC1032, &encodedInput,
                                         nullWriterFrame.handleBits)
            && nullWriterParsed.elements.size() == 2u
            && nullWriterParsed.elements[0].linetypeHandle == 0u
            && nullWriterParsed.elements[1].linetypeHandle
                == source.elements[1].linetypeHandle;
    }
    t.expect(nullWriterRoundTrip,
             "AC1032 MLINESTYLE encoder writes canonical null and preserves following linetype handle alignment");

    dwgBuffer truncationCursor(frame.handleBytes.data(),
                               frame.handleBytes.size());
    (void)truncationCursor.getHandle();
    (void)truncationCursor.getHandle();
    const std::uint64_t truncatedHandleBits =
        static_cast<std::uint64_t>(truncationCursor.getPosition()) * 8u
        + truncationCursor.getBitPos();
    MLineStyleFrame truncatedFrame = frame;
    truncatedFrame.handleBits = static_cast<std::uint32_t>(
        truncatedHandleBits);
    dwgBuffer truncatedInput(truncatedFrame.bytes.data(),
                             truncatedFrame.bytes.size(), &codec);
    const bool truncatedRejected = !parsed.parseDwg(
        DRW::AC1032, &truncatedInput, truncatedFrame.handleBits);
    t.expect(truncatedRejected && parsed.elements.empty()
                 && parsed.getLinetypeHandleSpans().empty(),
             "AC1032 MLINESTYLE truncated final handle resets parsed fields");
    dwgBuffer retryInput(frame.bytes.data(), frame.bytes.size(), &codec);
    t.expect(parsed.parseDwg(DRW::AC1032, &retryInput, frame.handleBits)
                 && parsed.getLinetypeHandleSpans().size() == 2u,
             "AC1032 MLINESTYLE succeeds after same-object truncation retry");
}

// Public-parser boundary control: the later body-end guard also refuses these
// frames, so this does not isolate the private BITSHORT helper's own check.
void testMLineStyleSignedBodyBoundary(TestContext& t) {
    constexpr auto version = DRW::AC1018;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    for (const int value : {128, -2}) {
        MLineStyleCodecProbe source;
        source.handle = 0xA100u;
        source.parentHandle = 0xA200u;
        source.setDwgCommonObjectState(0, 0, false);
        source.name = "BOUNDARY";
        source.description = "signed BS";
        DRW_MLineElement element;
        element.linetypeIndex = value;
        source.elements.push_back(element);
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        MLineStyleFrame frame;
        const bool built = source.encodeDwg(version, &body, &strings, &handles)
            && makeMLineStyleFrame(version, source, body, strings, handles, frame);
        t.expect(built, "AC1018 signed BS boundary frame builds");
        if (!built) continue;
        dwgBuffer wire(body.data().data(), body.size(), &codec);
        const auto name = wire.getVariableText(version, false);
        const auto description = wire.getVariableText(version, false);
        const auto flags = wire.getBitShort();
        const auto fill = wire.getCmColor(version, nullptr, &wire);
        const auto startAngle = wire.getBitDouble();
        const auto endAngle = wire.getBitDouble();
        const auto count = wire.getRawChar8();
        const auto offset = wire.getBitDouble();
        const auto color = wire.getCmColor(version, nullptr, &wire);
        const auto indexStart = wire.getPosition() * 8u + wire.getBitPos();
        const auto selector = wire.get2Bits();
        const auto payload = selector == 1u ? wire.getRawChar8() : wire.getRawShort16();
        const auto indexEnd = wire.getPosition() * 8u + wire.getBitPos();
        const bool walked = wire.isGood() && name == source.name
            && description == source.description && flags == source.flags
            && fill == static_cast<unsigned>(source.fillColor)
            && startAngle == 0.0 && endAngle == 0.0 && count == 1u
            && offset == element.offset && color == static_cast<unsigned>(element.color)
            && selector == (value == 128 ? 1u : 0u)
            && payload == (value == 128 ? 128u : 65534u)
            && indexEnd - indexStart == (value == 128 ? 10u : 18u)
            && indexEnd == body.bitCount();
        t.expect(walked, "AC1018 separate cursor body walk reaches exact signed BS endpoint");
        if (!walked) continue;
        dwgBuffer header(frame.bytes.data(), frame.bytes.size(), &codec);
        (void)header.getObjType(version);
        const auto sizeBit = header.getPosition() * 8u + header.getBitPos();
        const auto oldEnd = header.getRawLong32();
        MLineStyleFrame shortFrame = frame;
        const bool patched = header.isGood() && frame.bodyEndBit > 0u
            && frame.bodyEndBit >= body.bitCount()
            && oldEnd == frame.handleStartBit
            && patchRawLong32AtAnyBit(shortFrame.bytes, sizeBit,
                                      static_cast<std::uint32_t>(frame.bodyEndBit - 1u));
        t.expect(patched, "AC1018 body window ends exactly one bit before BS endpoint");
        if (!patched) continue;
        const auto read = [&](MLineStyleCodecProbe& target, const MLineStyleFrame& item) {
            dwgBuffer input(item.bytes.data(), item.bytes.size(), &codec);
            return target.parseDwg(version, &input, item.handleBits) && input.isGood();
        };
        MLineStyleCodecProbe parsed;
        const bool first = read(parsed, frame) && parsed.elements.size() == 1u
            && parsed.elements[0].linetypeIndex == value;
        const bool refused = !read(parsed, shortFrame) && parsed.elements.empty()
            && parsed.name.empty();
        const bool retry = read(parsed, frame) && parsed.elements.size() == 1u
            && parsed.elements[0].linetypeIndex == value;
        t.expect(first && refused && retry, "AC1018 one-bit-short signed BS clears state and retries");
    }
}

void testMLineStyleInlineSignedIndices(TestContext& t) {
    const std::array<int, 10> indices{{0, 127, 128, 200, 255, 256,
                                       -1, -2, -32768, 32766}};
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027}) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        MLineStyleCodecProbe source;
        source.handle = 0xA100u;
        source.parentHandle = 0xA200u;
        source.setDwgCommonObjectState(0, 0, false);
        source.name = "INLINE_INDEX_CONTROL";
        source.description = "generated signed BS indices";
        for (std::size_t i = 0; i < indices.size(); ++i) {
            DRW_MLineElement element;
            element.offset = static_cast<double>(i);
            element.linetypeIndex = indices[i];
            source.elements.push_back(element);
        }
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        MLineStyleFrame frame;
        const bool built = source.encodeDwg(version, &body, &strings, &handles)
            && makeMLineStyleFrame(version, source, body, strings, handles, frame);
        const auto label = "MLINESTYLE version "
            + std::to_string(static_cast<int>(version));
        t.expect(built, label + " inline-index frame builds");
        if (!built)
            continue;

        const auto read = [&](MLineStyleCodecProbe& target,
                              const MLineStyleFrame& inputFrame) {
            dwgBuffer input(inputFrame.bytes.data(), inputFrame.bytes.size(), &codec);
            return target.parseDwg(version, &input, inputFrame.handleBits)
                && input.isGood();
        };
        MLineStyleCodecProbe parsed;
        const bool parsedOk = read(parsed, frame);
        bool valuesOk = parsedOk && parsed.parentHandle == source.parentHandle
            && parsed.elements.size() == indices.size()
            && parsed.getLinetypeHandleSpans().empty();
        for (std::size_t i = 0; valuesOk && i < indices.size(); ++i)
            valuesOk = parsed.elements[i].linetypeIndex == indices[i]
                && parsed.elements[i].offset == static_cast<double>(i);
        dwgBuffer handleWire(frame.handleBytes.data(), frame.handleBytes.size(), &codec);
        const auto owner = handleWire.getHandle();
        const auto xdict = handleWire.getHandle();
        const auto sentinel = handleWire.getHandle();
        t.expect(valuesOk && handleWire.isGood()
                     && owner.ref == source.parentHandle && xdict.ref == 0u
                     && sentinel.rawCode == DRW::DwgHardPointer
                     && sentinel.ref == 0xCAFEu,
                 label + " retains high and negative indices and following handles");

        MLineStyleFrame truncated = frame;
        truncated.bytes.resize(static_cast<std::size_t>(frame.handleStartBit / 8u + 1u));
        truncated.handleBits = 8u;
        const bool refused = !read(parsed, truncated);
        const bool retried = read(parsed, frame)
            && parsed.elements.size() == indices.size()
            && parsed.elements[2].linetypeIndex == 128
            && parsed.elements[8].linetypeIndex == -32768;
        t.expect(refused && retried, label + " retries after a truncated handle tail");
    }
}

void testMLineStyleCmcRetention(TestContext& t) {
    testMLineStyleInlineSignedIndices(t);
    testMLineStyleSignedBodyBoundary(t);
    struct ColorCase {
        std::uint32_t scalar;
        std::int32_t rgb;
        std::uint8_t method;
        std::uint8_t flags;
        const char* name;
        const char* bookName;
    };
    const ColorCase fill{256u, -1, dwgColor::BYLAYER, 1u, "", ""};
    const std::array<ColorCase, 3> elements{{
        {256u, 0x00123456, dwgColor::RGB, 3u,
         "rgb-element", "rgb-palette"},
        {0u, -1, dwgColor::BYBLOCK, 2u, "", "block-palette"},
        {42u, -1, dwgColor::ACIS, 1u, "aci-element", ""}
    }};

    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1024, false);
    MLineStyleCodecProbe source;
    source.handle = 0xA100u;
    source.parentHandle = 0xA200u;
    source.setDwgCommonObjectState(0, 0, false);
    source.name = "CMC_MLINESTYLE";
    source.description = "generated CMC retention control";
    source.flags = 3;
    source.fillColor = static_cast<int>(fill.scalar);
    source.fillColor24 = fill.rgb;
    source.fillColorMethod = fill.method;
    source.fillColorFlags = fill.flags;
    source.fillColorName = fill.name;
    source.fillColorBookName = fill.bookName;
    source.startAngle = 0.75;
    source.endAngle = 1.25;
    const std::array<double, 3> offsets{{0.5, -0.25, 1.5}};
    const std::array<int, 3> linetypeIndexes{{7, -2, 32766}};
    for (std::size_t i = 0; i < elements.size(); ++i) {
        DRW_MLineElement element;
        element.offset = offsets[i];
        element.color = static_cast<int>(elements[i].scalar);
        element.color24 = elements[i].rgb;
        element.colorMethod = elements[i].method;
        element.colorFlags = elements[i].flags;
        element.colorName = elements[i].name;
        element.colorBookName = elements[i].bookName;
        element.linetypeIndex = linetypeIndexes[i];
        source.elements.push_back(std::move(element));
    }

    dwgBufferW body(&codec), strings(&codec), handles(&codec);
    const bool encoded = source.encodeDwg(
        DRW::AC1024, &body, &strings, &handles);
    t.expect(encoded && body.isGood() && strings.isGood()
                 && handles.isGood() && !body.data().empty(),
             "MLINESTYLE C0-C3 CMC fields encode with detached strings");
    if (!encoded)
        return;

    MLineStyleFrame frame;
    const bool framed = makeMLineStyleFrame(
        DRW::AC1024, source, body, strings, handles, frame);
    t.expect(framed, "MLINESTYLE generated AC1024 object frame builds");
    if (!framed)
        return;

    // Walk the independently generated body and detached string stream. This
    // checks every CMC field and the following angle/count/element fields,
    // rather than relying only on this library's parser and writer together.
    dwgBuffer wire(frame.bodyBytes.data(), frame.bodyBytes.size(), &codec);
    dwgBuffer stringWire(frame.stringBytes.data(), frame.stringBytes.size(),
                         &codec);
    const UTF8STRING wireName =
        stringWire.getVariableText(DRW::AC1024, false);
    const UTF8STRING wireDescription =
        stringWire.getVariableText(DRW::AC1024, false);
    const std::uint16_t wireStyleFlags = wire.getBitShort();
    const auto checkColor = [&](const ColorCase& expected,
                                const std::string& label) {
        std::int32_t rgb = -1;
        bool hasRgb = false;
        std::uint8_t method = 0u;
        std::uint8_t flags = 0u;
        std::uint16_t reservedIndex = 0u;
        UTF8STRING name;
        UTF8STRING bookName;
        const std::uint32_t scalar = wire.getCmColor(
            DRW::AC1024, &rgb, &stringWire, &name, &bookName, &hasRgb,
            &method, &flags, &reservedIndex);
        t.expect(wire.isGood() && stringWire.isGood()
                     && scalar == expected.scalar && rgb == expected.rgb
                     && hasRgb == (expected.rgb >= 0)
                     && method == expected.method && flags == expected.flags
                     && reservedIndex == 0u && name == expected.name
                     && bookName == expected.bookName,
                 label + " wire walk preserves CMC fields");
    };
    checkColor(fill, "MLINESTYLE fill");
    const double wireStartAngle = wire.getBitDouble();
    const double wireEndAngle = wire.getBitDouble();
    const std::uint8_t wireElementCount = wire.getRawChar8();
    t.expect(wireStyleFlags == 3u && wireName == source.name
                 && wireDescription == source.description
                 && wireStartAngle
                     == source.startAngle * 0.017453292519943295769236907684886
                 && wireEndAngle
                     == source.endAngle * 0.017453292519943295769236907684886
                 && wireElementCount == elements.size(),
             "MLINESTYLE CMC wire walk reaches angles and element count");
    for (std::size_t i = 0; i < elements.size(); ++i) {
        const double offset = wire.getBitDouble();
        checkColor(elements[i], "MLINESTYLE element " + std::to_string(i));
        const std::int16_t linetypeIndex = wire.getSBitShort();
        t.expect(wire.isGood() && offset == offsets[i]
                     && linetypeIndex == linetypeIndexes[i],
                 "MLINESTYLE CMC element preserves following fields "
                     + std::to_string(i));
    }
    t.expect(wire.isGood() && stringWire.isGood(),
             "MLINESTYLE independent body/string cursors remain valid");

    dwgBuffer input(frame.bytes.data(), frame.bytes.size(), &codec);
    MLineStyleCodecProbe parsed;
    const bool read = parsed.parseDwg(
        DRW::AC1024, &input, frame.handleBits);
    bool parsedColors = read && parsed.elements.size() == elements.size()
        && parsed.fillColor == static_cast<int>(fill.scalar)
        && parsed.fillColor24 == fill.rgb
        && parsed.fillColorMethod == fill.method
        && parsed.fillColorFlags == fill.flags
        && parsed.fillColorName == fill.name
        && parsed.fillColorBookName == fill.bookName
        && parsed.fillColorDwgIndex == 0u;
    for (std::size_t i = 0; parsedColors && i < elements.size(); ++i) {
        const DRW_MLineElement& actual = parsed.elements[i];
        parsedColors = actual.offset == offsets[i]
            && actual.color == static_cast<int>(elements[i].scalar)
            && actual.color24 == elements[i].rgb
            && actual.colorMethod == elements[i].method
            && actual.colorFlags == elements[i].flags
            && actual.colorName == elements[i].name
            && actual.colorBookName == elements[i].bookName
            && actual.colorDwgIndex == 0u
            && actual.linetypeIndex == linetypeIndexes[i];
    }
    t.expect(read && input.isGood() && parsed.handle == source.handle
                 && parsed.parentHandle == source.parentHandle
                 && parsed.name == source.name
                 && parsed.description == source.description
                 && parsed.flags == source.flags
                 && std::abs(parsed.startAngle - source.startAngle) <= 1e-12
                 && std::abs(parsed.endAngle - source.endAngle) <= 1e-12
                 && parsedColors,
             "MLINESTYLE parser retains C0-C3 CMC and following fields");
    t.expect(parsed.getLinetypeHandleSpans().empty(),
             "pre-R2018 MLINESTYLE keeps inline linetype indices without handle spans");

    dwgBufferW anomalousBody(&codec);
    appendBits(anomalousBody, body);
    const bool anomalousMutated = mutateMLineStyleReservedCmcIndexes(
        anomalousBody, &codec, true, 1u);
    MLineStyleFrame anomalousFrame;
    const bool anomalousFramed = anomalousMutated && makeMLineStyleFrame(
        DRW::AC1024, source, anomalousBody, strings, handles,
        anomalousFrame);
    t.expect(anomalousFramed,
             "MLINESTYLE nonzero reserved-index control frame builds");
    if (anomalousFramed) {
        dwgBuffer anomalousInput(anomalousFrame.bytes.data(),
                                 anomalousFrame.bytes.size(), &codec);
        MLineStyleCodecProbe anomalous;
        const bool anomalousRead = anomalous.parseDwg(
            DRW::AC1024, &anomalousInput, anomalousFrame.handleBits);
        t.expect(anomalousRead && anomalousInput.isGood()
                     && anomalous.fillColorDwgIndex == 256u
                     && anomalous.elements.size() == elements.size()
                     && std::abs(anomalous.startAngle - source.startAngle)
                         <= 1e-12
                     && std::abs(anomalous.endAngle - source.endAngle)
                         <= 1e-12
                     && anomalous.elements[1].colorDwgIndex == 256u
                     && anomalous.elements[1].linetypeIndex
                         == linetypeIndexes[1]
                     && anomalous.elements[2].linetypeIndex
                         == linetypeIndexes[2],
                 "MLINESTYLE retains anomalous fill and element CMC indexes");
        MLineStyleCodecProbe anomalousCopy(anomalous);
        MLineStyleCodecProbe anomalousAssignment;
        anomalousAssignment = anomalous;
        const bool anomalousMetadataCopied =
            anomalousCopy.elements.size() == elements.size()
            && anomalousAssignment.elements.size() == elements.size()
            && anomalousCopy.fillColorDwgIndex == 256u
            && anomalousCopy.elements[1].colorDwgIndex == 256u
            && anomalousAssignment.fillColorDwgIndex == 256u
            && anomalousAssignment.elements[1].colorDwgIndex == 256u;
        anomalousAssignment.reset();
        t.expect(anomalousMetadataCopied
                     && anomalousAssignment.fillColorDwgIndex == 0u
                     && anomalousAssignment.elements.empty(),
                 "MLINESTYLE anomalous CMC indexes copy, assign, and reset");
        dwgBufferW rejectedBody(&codec), rejectedStrings(&codec),
            rejectedHandles(&codec);
        const bool anomalousReplayed = anomalous.encodeDwg(
            DRW::AC1024, &rejectedBody, &rejectedStrings,
            &rejectedHandles);
        t.expect(!anomalousReplayed && rejectedBody.bitCount() == 0u
                     && rejectedStrings.bitCount() == 0u
                     && rejectedHandles.bitCount() == 0u,
                 "MLINESTYLE refuses to normalize anomalous source indexes");
    }

    // The common-handle stream includes owner, null extension dictionary, and
    // an explicit sentinel so the stream boundary is checked independently.
    dwgBuffer handleWire(frame.handleBytes.data(), frame.handleBytes.size(),
                         &codec);
    const dwgHandle ownerHandle = handleWire.getHandle();
    const dwgHandle xdictHandle = handleWire.getHandle();
    const dwgHandle handleSentinel = handleWire.getHandle();
    t.expect(handleWire.isGood()
                 && ownerHandle.code == DRW::DwgSoftPointer
                 && ownerHandle.ref == source.parentHandle
                 && xdictHandle.code == 0u
                 && xdictHandle.ref == 0u
                 && handleSentinel.code == DRW::DwgHardPointer
                 && handleSentinel.ref == 0xCAFEu,
             "MLINESTYLE CMC frame preserves common-handle sentinel alignment ("
                 + std::to_string(ownerHandle.code) + ":"
                 + std::to_string(ownerHandle.ref) + ", "
                 + std::to_string(xdictHandle.code) + ":"
                 + std::to_string(xdictHandle.ref) + ", "
                 + std::to_string(handleSentinel.code) + ":"
                 + std::to_string(handleSentinel.ref) + ")");

    dwgBufferW c5Body(&codec);
    appendBits(c5Body, body);
    const bool c5Mutated = overwriteMLineStyleFillCmc(
        c5Body, &codec, dwgColor::FOREGROUND, 7u);
    MLineStyleFrame c5Frame;
    const bool c5Framed = c5Mutated && makeMLineStyleFrame(
        DRW::AC1024, source, c5Body, strings, handles, c5Frame);
    t.expect(c5Framed, "MLINESTYLE generated C5 source-method frame builds");
    if (c5Framed) {
        dwgBuffer c5Input(c5Frame.bytes.data(), c5Frame.bytes.size(), &codec);
        MLineStyleCodecProbe parsedC5;
        const bool c5Read = parsedC5.parseDwg(
            DRW::AC1024, &c5Input, c5Frame.handleBits);
        t.expect(c5Read && c5Input.isGood() && parsedC5.fillColor == 7
                     && parsedC5.fillColorMethod == dwgColor::FOREGROUND
                     && parsedC5.fillColorFlags == fill.flags,
                 "MLINESTYLE parser retains unqualified C5 source method (read="
                     + std::to_string(c5Read) + ", good="
                     + std::to_string(c5Input.isGood()) + ", color="
                     + std::to_string(parsedC5.fillColor) + ", method="
                     + std::to_string(parsedC5.fillColorMethod) + ", flags="
                     + std::to_string(parsedC5.fillColorFlags) + ")");
        dwgBufferW rejectedBody(&codec), rejectedStrings(&codec),
            rejectedHandles(&codec);
        const bool c5Replayed = parsedC5.encodeDwg(
            DRW::AC1024, &rejectedBody, &rejectedStrings, &rejectedHandles);
        t.expect(!c5Replayed && rejectedBody.bitCount() == 0u
                     && rejectedStrings.bitCount() == 0u
                     && rejectedHandles.bitCount() == 0u,
                 "MLINESTYLE refuses unqualified C5 replay before output");
    }

    if (read) {
        MLineStyleCodecProbe copied(parsed);
        MLineStyleCodecProbe assigned;
        assigned = parsed;
        const bool copiedMetadata = copied.fillColorMethod == fill.method
            && copied.fillColorFlags == fill.flags
            && copied.fillColorDwgIndex == 0u
            && copied.elements.size() == elements.size()
            && copied.elements[0].colorName == elements[0].name
            && copied.elements[1].colorBookName == elements[1].bookName
            && copied.elements[2].colorMethod == elements[2].method
            && assigned.fillColorBookName == fill.bookName
            && assigned.elements[0].colorBookName == elements[0].bookName;
        assigned.reset();
        t.expect(copiedMetadata && assigned.fillColorMethod == 0u
                     && assigned.fillColorFlags == 0u
                     && assigned.fillColorDwgIndex == 0u
                     && assigned.fillColorName.empty()
                     && assigned.elements.empty(),
                 "MLINESTYLE CMC fields copy, assign, and reset");
    }

    const auto refusesBeforeOutput = [&codec, &t](const char* label,
                                               std::uint8_t method,
                                               std::uint8_t flags,
                                               const char* name,
                                               const char* bookName,
                                               bool detachedStrings) {
        MLineStyleCodecProbe invalid;
        invalid.fillColor = method == dwgColor::BYLAYER ? 256
            : method == dwgColor::BYBLOCK ? 0 : 42;
        invalid.fillColorMethod = method;
        invalid.fillColorFlags = flags;
        invalid.fillColorName = name;
        invalid.fillColorBookName = bookName;
        dwgBufferW invalidBody(&codec), invalidStrings(&codec),
            invalidHandles(&codec);
        const bool wrote = invalid.encodeDwg(
            DRW::AC1024, &invalidBody,
            detachedStrings ? &invalidStrings : nullptr, &invalidHandles);
        t.expect(!wrote && invalidBody.bitCount() == 0u
                     && invalidStrings.bitCount() == 0u
                     && invalidHandles.bitCount() == 0u,
                 label);
    };
    refusesBeforeOutput(
        "MLINESTYLE refuses unsupported C5 before output",
        dwgColor::FOREGROUND, 0u, "", "", true);
    refusesBeforeOutput(
        "MLINESTYLE refuses unknown CMC flags before output",
        dwgColor::ACIS, 0x80u, "", "", true);
    refusesBeforeOutput(
        "MLINESTYLE refuses inconsistent name/book flags before output",
        dwgColor::ACIS, 1u, "name", "unflagged-book", true);
    refusesBeforeOutput(
        "MLINESTYLE requires detached stream for flagged-empty CMC",
        dwgColor::BYLAYER, 1u, "", "", false);

    MLineStyleCodecProbe unsupportedRgb;
    unsupportedRgb.fillColor = 256;
    unsupportedRgb.fillColor24 = 0x01000000;
    unsupportedRgb.fillColorMethod = dwgColor::RGB;
    dwgBufferW invalidBody(&codec), invalidStrings(&codec), invalidHandles(&codec);
    const bool invalidRgbWrote = unsupportedRgb.encodeDwg(
        DRW::AC1024, &invalidBody, &invalidStrings, &invalidHandles);
    t.expect(!invalidRgbWrote && invalidBody.bitCount() == 0u
                 && invalidStrings.bitCount() == 0u
                 && invalidHandles.bitCount() == 0u,
             "MLINESTYLE refuses out-of-range RGB before output");
}

void testCmColorForegroundProjection(TestContext& t) {
    struct ColorCase {
        std::uint8_t method;
        std::uint32_t payload;
        std::uint32_t expectedColor;
        const char *name;
    };
    const std::array<ColorCase, 2> cases {{
        {dwgColor::ACIS, 7u, 7u, "ACI index 7"},
        {dwgColor::FOREGROUND, 7u, 7u, "Foreground"}
    }};
    for (const ColorCase& item : cases) {
        const std::uint32_t packed =
            (static_cast<std::uint32_t>(item.method) << 24u)
            | item.payload;
        dwgBufferW encoded;
        encoded.putBitShort(0u); // reserved CMC index
        encoded.putBitLong(static_cast<std::int32_t>(packed));
        encoded.putRawChar8(0u); // no optional names
        encoded.putBit(1u);
        encoded.putBit(0u);
        encoded.putBit(1u); // following-field sentinel

        dwgBuffer input(encoded.data().data(), encoded.data().size());
        std::int32_t rgb24 = -1;
        bool hasRgb = true;
        std::uint8_t parsedMethod = 0;
        std::uint8_t flags = 0xFFu;
        std::uint16_t reservedIndex = 1u;
        const std::uint32_t color = input.getCmColor(
            DRW::AC1024, &rgb24, nullptr, nullptr, nullptr, &hasRgb,
            &parsedMethod, &flags, &reservedIndex);
        t.expect(input.isGood() && color == item.expectedColor
                     && parsedMethod == item.method && rgb24 == -1
                     && !hasRgb && flags == 0u && reservedIndex == 0u
                     && input.get3Bits() == 0b101u && input.isGood(),
                 std::string("CMC ") + item.name
                     + " preserves method and following-field alignment");
    }

    // CMC has a BL after its index in all R2004+ profiles. Exercise the
    // reserved selector at an unaligned offset and retry with a fresh cursor.
    for (const DRW::Version version : {DRW::AC1018, DRW::AC1021,
                                        DRW::AC1024, DRW::AC1027,
                                        DRW::AC1032}) {
        dwgBufferW malformed, valid;
        for (dwgBufferW* out : {&malformed, &valid}) {
            out->putBit(1u);
            out->putBitShort(0u);
        }
        malformed.put2Bits(3u); // reserved BL selector
        valid.putBitLong(static_cast<std::int32_t>(0xC3000007u));
        malformed.putRawChar8(0u);
        valid.putRawChar8(0u);
        valid.put3Bits(0b101u);
        dwgBuffer bad(malformed.data().data(), malformed.data().size());
        (void)bad.getBit();
        (void)bad.getCmColor(version);
        const bool rejected = !bad.isGood();
        dwgBuffer retry(valid.data().data(), valid.data().size());
        (void)retry.getBit();
        const auto color = retry.getCmColor(version);
        t.expect(rejected && retry.isGood() && color == 7u
                     && retry.get3Bits() == 0b101u && retry.isGood(),
                 "CMC reserved BL selector rejects and fresh retry stays aligned");
    }
}

void testTransparencyFormatBoundaries(TestContext& t) {
    using namespace DRW_Transparency;
    std::uint32_t converted = 0;
    int entityValue = 0;

    t.expect(toDxfGroup440(static_cast<int>(0x03000080u), converted)
                 && converted == 0x02000080u,
             "DWG explicit alpha converts to the DXF group-440 type");
    t.expect(fromDxfGroup440(0x02000080u, entityValue)
                 && static_cast<std::uint32_t>(entityValue) == 0x03000080u,
             "DXF explicit alpha normalizes to the consumer ENC type");
    t.expect(toDwgAlphaRaw(entityValue, converted)
                 && converted == 0x03000080u,
             "normalized DXF alpha converts back to the DWG ENC type");

    t.expect(toDxfGroup440(static_cast<int>(kByBlock), converted)
                 && converted == kByBlock
                 && fromDxfGroup440(kByBlock, entityValue)
                 && static_cast<std::uint32_t>(entityValue) == kByBlock
                 && toDwgAlphaRaw(entityValue, converted)
                 && converted == kByBlock,
             "ByBlock transparency survives both format boundaries");
    t.expect(toDxfGroup440(0, converted) && converted == 0u
                 && toDxfGroup440(static_cast<int>(0x00000080u), converted)
                 && converted == 0u
                 && toDwgAlphaRaw(0, converted) && converted == 0u,
             "ByLayer transparency remains the omitted/default value");
    t.expect(toDxfGroup440(DRW::Transparent, converted)
                 && converted == kDxfAlphaType
                 && toDwgAlphaRaw(DRW::Transparent, converted)
                 && converted == kDwgAlphaType,
             "legacy transparent sentinel maps to fully transparent alpha");
    t.expect(!toDxfGroup440(static_cast<int>(0x04000080u), converted)
                 && !toDwgAlphaRaw(static_cast<int>(0x04000080u), converted)
                 && !fromDxfGroup440(0x04000080u, entityValue)
                 && !toDxfGroup440(static_cast<int>(0x03000180u), converted)
                 && !toDwgAlphaRaw(static_cast<int>(0x02000180u), converted)
                 && !fromDxfGroup440(0x02000180u, entityValue),
             "unknown transparency methods fail closed at format boundaries");

    LineCodecProbe source;
    source.setDwgType(19u);
    source.handle = 0xAD10u;
    source.basePoint = DRW_Coord(1.25, 2.5, 0.0);
    source.secPoint = DRW_Coord(4.5, 5.75, 0.0);
    source.transparency = static_cast<int>(0x02000080u);
    dwgBufferW encoded;
    const bool wrote = source.encodeDwg(DRW::AC1021, &encoded);
    t.expect(wrote && encoded.bitCount() > 0u,
             "DWG LINE encoder accepts DXF alpha and publishes an ENC body");

    LineCodecProbe invalid = source;
    invalid.transparency = static_cast<int>(0x04000080u);
    dwgBufferW refused;
    refused.putBitLong(0xA55Au);
    dwgBufferW strings;
    strings.putBitLong(0x5AA5u);
    dwgBufferW handles;
    handles.putBitLong(0xAA55u);
    const auto refusedBefore = refused.data();
    const auto stringsBefore = strings.data();
    const auto handlesBefore = handles.data();
    const std::uint64_t refusedBits = refused.bitCount();
    t.expect(!invalid.encodeDwg(DRW::AC1021, &refused, 0u, &strings, &handles)
                 && refused.data() == refusedBefore
                 && refused.bitCount() == refusedBits
                 && strings.data() == stringsBefore
                 && handles.data() == handlesBefore,
             "DWG LINE unknown transparency method refusal preserves all destinations");
}

void testEnColorReservedFlagsRefusal(TestContext& t) {
    {
        dwgBufferW encoded;
        encoded.putBitShort(7u); // ordinary ACI 7, no flags
        encoded.put3Bits(0b101u);
        dwgBuffer input(encoded.data().data(), encoded.data().size());
        const std::uint32_t color = input.getEnColor(DRW::AC1024);
        t.expect(input.isGood() && color == 7u
                     && input.get3Bits() == 0b101u && input.isGood(),
                 "ENC ordinary ACI color preserves the following-field boundary");
    }
    {
        dwgBufferW encoded;
        encoded.putBitShort(0x0100u); // ACI 256 / ByLayer index
        encoded.put3Bits(0b101u);
        dwgBuffer input(encoded.data().data(), encoded.data().size());
        const std::uint32_t color = input.getEnColor(DRW::AC1024);
        t.expect(input.isGood() && color == 256u
                     && input.get3Bits() == 0b101u && input.isGood(),
                 "ENC ByLayer index bit is not mistaken for a reserved flag");
    }
    {
        dwgBufferW encoded;
        encoded.putBitShort(0x8007u); // inline RGB flag + ACI fallback
        encoded.putBitLong(0x1234);
        encoded.put3Bits(0b101u);
        dwgBuffer input(encoded.data().data(), encoded.data().size());
        const std::uint32_t color = input.getEnColor(DRW::AC1024);
        t.expect(input.isGood() && color == 7u
                     && input.lastEnColorRgb == 0x1234
                     && input.get3Bits() == 0b101u && input.isGood(),
                 "ENC inline-RGB path preserves color and alignment");
    }
    {
        dwgBufferW encoded;
        encoded.putBitShort(0xC007u); // AcDbColor reference sets both bits
        encoded.put3Bits(0b101u);
        dwgBuffer input(encoded.data().data(), encoded.data().size());
        const std::uint32_t color = input.getEnColor(DRW::AC1024);
        t.expect(input.isGood() && color == 7u
                     && input.lastEnColorHadDbColorRef
                     && input.get3Bits() == 0b101u && input.isGood(),
                 "ENC documented AcDbColor-reference flags remain supported");
    }
    {
        dwgBufferW encoded;
        encoded.putBitShort(0x2007u); // transparency flag
        encoded.putBitLong(0x03000080); // explicit alpha 128
        encoded.put3Bits(0b101u);
        dwgBuffer input(encoded.data().data(), encoded.data().size());
        const std::uint32_t color = input.getEnColor(DRW::AC1024);
        t.expect(input.isGood() && color == 7u
                     && input.lastEnColorAlphaRaw == 0x03000080u
                     && input.get3Bits() == 0b101u && input.isGood(),
                 "ENC documented transparency flag remains supported");
    }
    for (const std::uint16_t reservedFlag : {0x0400u, 0x0800u, 0x1000u}) {
        dwgBufferW encoded;
        encoded.putBitShort(static_cast<std::uint16_t>(reservedFlag | 7u));
        encoded.put3Bits(0b101u);
        dwgBuffer input(encoded.data().data(), encoded.data().size());
        const std::uint32_t color = input.getEnColor(DRW::AC1024);
        t.expect(!input.isGood() && color == 256u,
                 "ENC reserved color-flag bit refuses before next-field parsing");
    }
    for (const DRW::Version version : {DRW::AC1018, DRW::AC1021,
                                        DRW::AC1024, DRW::AC1027,
                                        DRW::AC1032}) {
        for (const bool malformedAlpha : {false, true}) {
            dwgBufferW malformed, valid;
            for (dwgBufferW* out : {&malformed, &valid}) {
                out->putBit(1u);
                out->putBitShort(0xA007u); // inline RGB and transparency
                if (malformedAlpha)
                    out->putBitLong(0x1234);
            }
            malformed.put2Bits(3u); // reserved RGB or transparency BL
            if (!malformedAlpha)
                valid.putBitLong(0x1234);
            valid.putBitLong(0x03000080);
            valid.put3Bits(0b101u);
            dwgBuffer bad(malformed.data().data(), malformed.data().size());
            (void)bad.getBit();
            (void)bad.getEnColor(version);
            const bool rejected = !bad.isGood();
            dwgBuffer retry(valid.data().data(), valid.data().size());
            (void)retry.getBit();
            const auto color = retry.getEnColor(version);
            t.expect(rejected && retry.isGood() && color == 7u
                         && retry.lastEnColorRgb == 0x1234
                         && retry.lastEnColorAlphaRaw == 0x03000080u
                         && retry.get3Bits() == 0b101u && retry.isGood(),
                     "ENC reserved RGB/alpha BL rejects and fresh retry stays aligned");
        }
    }
}

bool makeBackgroundFrame(DRW::Version version, std::uint16_t objectType,
                         const BackgroundCodecProbe& source,
                         BackgroundFrame& frame,
                         std::uint64_t selectedReference = 0,
                         int selectedWidth = -1,
                         std::uint8_t selectedRole = DRW::DwgHardPointer) {
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBufferW objectData(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &objectData, &strings, &handles))
        return false;
    if (selectedWidth >= 0) {
        if (handles.handleOccurrences().empty()) return false;
        const auto occurrence = handles.handleOccurrences().back();
        if (occurrence.startBit % 8u || occurrence.endBit % 8u) return false;
        auto bytes = handles.data();
        auto position = bytes.erase(bytes.begin() + occurrence.startBit / 8u,
                                    bytes.begin() + occurrence.endBit / 8u);
        dwgBufferW token;
        token.putFixedHandle(selectedRole, static_cast<std::uint8_t>(selectedWidth),
                             selectedReference);
        bytes.insert(position, token.data().begin(), token.data().end());
        dwgBufferW replacement(&codec);
        replacement.putBytes(bytes.data(), bytes.size());
        handles = std::move(replacement);
    }

    dwgBufferW object(&codec);
    object.putObjType(version, objectType);
    const std::uint64_t objectSizeBit = object.bitCount();
    if (version <= DRW::AC1021)
        object.putRawLong32(0u);
    dwgHandle objectHandle;
    objectHandle.ref = source.handle;
    object.putHandle(objectHandle);
    object.putBitShort(0); // no EED
    object.putBitLong(static_cast<std::int32_t>(source.reactorHandles.size()));
    object.putBit(source.extensionDictionaryFlag());
    if (version > DRW::AC1024)
        object.putBit(0); // no DataStorage payload
    appendBits(object, objectData);
    object.alignToByte();

    strings.alignToByte();
    if (!strings.data().empty())
        object.putBytes(strings.data().data(), strings.size());
    for (int bit = 0; bit < 7; ++bit)
        object.putBit(0);
    const std::uint64_t encodedStringBits = strings.size() * 8u + 7u;
    if (encodedStringBits > std::numeric_limits<std::uint16_t>::max())
        return false;
    object.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    object.putBit(1); // bounded R2007+ string stream, even when empty
    object.alignToByte();

    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    frame.objectEndBit = object.bitCount();
    if (version <= DRW::AC1021)
        object.patchRawLong32AtBit(objectSizeBit,
                                   static_cast<std::uint32_t>(frame.objectEndBit));
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount());
    object.putBytes(handles.data().data(), handles.size());
    frame.bytes = object.data();
    return object.isGood();
}

struct FieldFrame {
    std::vector<std::uint8_t> bytes;
    std::uint32_t handleBits {0};
    std::uint64_t handleStartBit {0};
    std::uint64_t detachedTailBits {0};
};

// AC1015/AC1018 use inline body strings and a separately bounded handle tail.
// A zero object-size word is a synthetic compatibility control only.
bool makeLegacyFieldFrame(DRW::Version version, bool zeroSize, bool extraHandle,
                          std::vector<std::uint8_t>& bytes) {
    DRW_TextCodec codec; codec.setVersion(version, false);
    FieldCodecProbe source;
    source.handle = 0xA100u; source.parentHandle = 0xA200u;
    source.setDwgCommonObjectState(0, version > DRW::AC1015 ? 1 : 0, false);
    source.m_evaluatorId = "ACAD"; source.m_fieldCode = "FIELD";
    source.m_formatString = "0.0"; source.m_evaluationStatusFlags = 2;
    source.m_value.m_dataType = 1; source.m_value.m_value.addInt(91, 42);
    source.m_value.m_unitType = 12; source.m_valueString = "42";
    source.m_valueStringLength = 2;
    source.m_childHandles = {0xA710u}; source.m_objectHandles = {0xA720u};
    dwgBufferW body(&codec), strings(&codec), handles(&codec), object(&codec);
    if (!source.encodeDwg(version, &body, &strings, &handles)) return false;
    object.putObjType(version, 1u);
    const std::size_t sizeBit = object.bitCount(); object.putRawLong32(0u);
    dwgHandle self; self.ref = source.handle; object.putHandle(self);
    object.putBitShort(0u); object.putBitLong(0);
    if (version > DRW::AC1015) object.putBit(1u);
    appendBits(object, body);
    object.patchRawLong32AtBit(sizeBit, zeroSize ? 0u
        : static_cast<std::uint32_t>(object.bitCount()));
    object.putBytes(handles.data().data(), handles.size());
    if (extraHandle) { object.putRawChar8(0x51u); object.putRawChar8(0x42u); }
    while ((object.bitCount() & 7u) != 0u) object.putBit(1u);
    bytes = object.data(); return object.isGood();
}

bool makeFieldFrame(bool oversizedChildValueCount, bool omitChildValueCount,
                    FieldFrame& frame, bool unknownChildValue = false,
                    bool negativeChildValueCount = false,
                    bool generalRootValue = false,
                    bool generalChildValue = false,
                    DRW::Version version = DRW::AC1021,
                    bool explicitRootType512 = false,
                    bool unknownRootValue = false,
                    bool unqualifiedUnknownRootValue = false,
                    std::int32_t typedRootValueType = 0,
                    std::int32_t typedChildValueType = 0,
                    std::int32_t unsupportedChildValueType = 0,
                    std::int32_t rootFormatFlagsOverride = -1,
                    std::int32_t unknownChildValueType = 1024,
                    bool knownUnknownRootValue = false,
                    bool appendOpaqueBodyTail = false,
                    std::int32_t childFormatFlagsOverride = -1,
                    bool append34BitBodyTail = false,
                    const char* childKeyOverride = nullptr,
                    bool literalUnit12Strings = false,
                    bool omitUnit12CachedString = false,
                    unsigned detachedTailCase = 0u,
                    unsigned handlePaddingBits = 0u) {
    constexpr std::uint32_t fieldHandle = 0xA100u;
    if (handlePaddingBits > 7u)
        return false;

    DRW_TextCodec codec;
    codec.setVersion(version, false);
    FieldCodecProbe source;
    source.handle = fieldHandle;
    source.parentHandle = 0xA200u;
    source.setDwgCommonObjectState(0, 1, false);
    source.m_evaluatorId = "ACAD";
    source.m_fieldCode = "GENERATED_FIELD";
    source.m_evaluationStatusFlags = 2;
    if (generalRootValue || explicitRootType512) {
        source.m_value.m_formatFlags = 0;
        source.m_value.m_dataType = 512;
        source.m_value.m_dataSize = 4;
        source.m_value.m_rawData = {0xA1u, 0xB2u, 0xC3u, 0xD4u};
        source.m_value.m_value.addBinary(310, source.m_value.m_rawData);
        source.m_value.m_unitType = 1;
        source.m_value.m_formatString = "0.0";
        source.m_value.m_valueString = "42.5";
    } else if (knownUnknownRootValue) {
        source.m_value.m_formatFlags = 0;
        source.m_value.m_dataType = 0;
        source.m_value.m_value.addInt(91, 42);
        source.m_value.m_unitType = 12;
    } else if (unknownRootValue || unqualifiedUnknownRootValue) {
        source.m_value.m_formatFlags = 0;
        // Start from an encodable kLong value, then rewrite its data-type BL
        // below so malformed parser vectors do not use the production writer
        // to emit an unsupported semantic kind.
        source.m_value.m_dataType = 1;
        source.m_value.m_value.addInt(91, 42);
        source.m_value.m_unitType = 12;
    } else if (typedRootValueType != 0) {
        source.m_value.m_formatFlags = 0;
        source.m_value.m_dataType = typedRootValueType;
        switch (typedRootValueType) {
        case 1:
            source.m_value.m_value.addInt(91, 42);
            source.m_value.m_unitType = 0;
            source.m_value.m_formatString = "integer";
            source.m_value.m_valueString = "42";
            break;
        case 2:
            source.m_value.m_value.addDouble(140, 42.5);
            source.m_value.m_unitType = 1;
            source.m_value.m_formatString = "0.0";
            source.m_value.m_valueString = "42.5";
            break;
        case 4:
            source.m_value.m_value.addString(1, "CAD Text");
            source.m_value.m_unitType = 1;
            source.m_value.m_formatString = "text";
            source.m_value.m_valueString = "CAD Text";
            break;
        case 8:
            source.m_value.m_dataSize = 8;
            source.m_value.m_rawData = {
                0x10u, 0x11u, 0x12u, 0x13u,
                0x14u, 0x15u, 0x16u, 0x17u};
            source.m_value.m_value.addBinary(310, source.m_value.m_rawData);
            source.m_value.m_unitType = 1;
            source.m_value.m_formatString = "date";
            source.m_value.m_valueString = "2026-10-22";
            break;
        case 16:
        case 32: {
            const bool is3d = typedRootValueType == 32;
            source.m_value.m_dataSize = is3d ? 24u : 16u;
            source.m_value.m_value.addCoord(
                11, DRW_Coord(1.25, -2.5, is3d ? 3.75 : 0.0));
            source.m_value.m_unitType = 1;
            source.m_value.m_formatString = "point";
            source.m_value.m_valueString = is3d ? "3D point" : "2D point";
            break;
        }
        case 64:
            source.m_value.m_handle = 0xA721u;
            source.m_value.m_unitType = 1;
            source.m_value.m_formatString = "object";
            source.m_value.m_valueString = "Handle A721";
            break;
        default:
            return false;
        }
    } else {
        source.m_value.m_formatFlags = 0;
        source.m_value.m_dataType = 1;
        source.m_value.m_value.addInt(91, 42);
        source.m_value.m_unitType = 12;
    }
    source.m_valueString = "42";
    source.m_valueStringLength = 2;

    if (typedChildValueType != 0) {
        DRW_Field::ChildValue child;
        child.m_key = childKeyOverride == nullptr
            ? "TYPED_CHILD" : childKeyOverride;
        DRW_CadValue& value = child.m_value;
        value.m_formatFlags = 0;
        value.m_dataType = typedChildValueType;
        switch (typedChildValueType) {
        case 1:
            value.m_value.addInt(91, 43);
            value.m_unitType = 0;
            value.m_formatString = "integer";
            value.m_valueString = "43";
            break;
        case 2:
            value.m_value.addDouble(140, 43.5);
            value.m_unitType = 1;
            value.m_formatString = "0.0";
            value.m_valueString = "43.5";
            break;
        case 4:
            value.m_value.addString(1, "Child Text");
            value.m_unitType = 1;
            value.m_formatString = "text";
            value.m_valueString = "Child Text";
            break;
        case 8:
            value.m_dataSize = 8;
            value.m_rawData = {0x20u, 0x21u, 0x22u, 0x23u,
                               0x24u, 0x25u, 0x26u, 0x27u};
            value.m_value.addBinary(310, value.m_rawData);
            value.m_unitType = 1;
            value.m_formatString = "date";
            value.m_valueString = "2026-10-23";
            break;
        case 16:
        case 32: {
            const bool is3d = typedChildValueType == 32;
            value.m_dataSize = is3d ? 24u : 16u;
            value.m_value.addCoord(
                11, DRW_Coord(4.25, -5.5, is3d ? 6.75 : 0.0));
            value.m_unitType = 1;
            value.m_formatString = "point";
            value.m_valueString = is3d ? "3D child point" : "2D child point";
            break;
        }
        case 64:
            value.m_handle = 0xA722u;
            value.m_unitType = 1;
            value.m_formatString = "object";
            value.m_valueString = "Handle A722";
            break;
        default:
            return false;
        }
        if (childFormatFlagsOverride >= 0
            && (childFormatFlagsOverride & ~0x03) == 0) {
            value.m_formatFlags = childFormatFlagsOverride;
            if (!value.hasDwgFieldPayload(version)) {
                value.m_value = DRW_Variant();
                value.m_dataSize = 0u;
                value.m_rawData.clear();
                value.m_handle = 0u;
            }
        }
        source.m_childValues.push_back(std::move(child));
    }

    if (rootFormatFlagsOverride >= 0 && (rootFormatFlagsOverride & ~0x03) == 0) {
        source.m_value.m_formatFlags = rootFormatFlagsOverride;
        if (!source.m_value.hasDwgFieldPayload(version)) {
            source.m_value.m_value = DRW_Variant();
            source.m_value.m_dataSize = 0u;
            source.m_value.m_rawData.clear();
            source.m_value.m_handle = 0u;
        }
    }
    dwgBufferW encodedBody(&codec), strings(&codec), handles(&codec);
    if (!source.encodeDwg(version, &encodedBody, &strings, &handles)
        || encodedBody.bitCount() < 2u)
        return false;

    if (literalUnit12Strings) {
        // Hand-build the FIELD text stream from the ODA §20.4.76/.99
        // sequence; this does not use the FIELD codec under test.
        if (version <= DRW::AC1018 || typedChildValueType != 1)
            return false;
        strings.reset();
        for (const char* text : {"ACAD", "GENERATED_FIELD", "", ""})
            strings.putVariableText(version, text);
        if (!omitUnit12CachedString)
            strings.putVariableText(version, "ROOT_CAD");
        for (const char* text : {"42", "TYPED_CHILD", "integer", "43"})
            strings.putVariableText(version, text);
    }

    dwgBufferW unsupportedRootBody(&codec);
    dwgBufferW unsupportedFormatFlagsBody(&codec);
    const dwgBufferW *bodySource = &encodedBody;
    if (unqualifiedUnknownRootValue
        || (rootFormatFlagsOverride >= 0 && (rootFormatFlagsOverride & ~0x03) != 0)) {
        const std::int32_t formatFlags = unqualifiedUnknownRootValue
            ? 0x08 : rootFormatFlagsOverride;
        dwgBuffer bodyProbe(encodedBody.data().data(), encodedBody.size(),
                            &codec);
        if (bodyProbe.getBitLong() != 0 || bodyProbe.getBitLong() != 0)
            return false;
        for (int i = 0; i < 5; ++i)
            (void)bodyProbe.getBitLong();
        const std::uint64_t formatFlagsStartBit =
            static_cast<std::uint64_t>(bodyProbe.getPosition()) * 8u
            + bodyProbe.getBitPos();
        if (bodyProbe.getBitLong() != 0 || !bodyProbe.isGood())
            return false;
        const std::uint64_t formatFlagsEndBit =
            static_cast<std::uint64_t>(bodyProbe.getPosition()) * 8u
            + bodyProbe.getBitPos();
        const auto appendRange = [&](std::uint64_t first,
                                     std::uint64_t last) {
            for (std::uint64_t bit = first; bit < last; ++bit) {
                const std::uint8_t bitValue = static_cast<std::uint8_t>(
                    (encodedBody.data()[static_cast<std::size_t>(bit / 8u)]
                     >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
                unsupportedFormatFlagsBody.putBit(bitValue);
            }
        };
        appendRange(0, formatFlagsStartBit);
        unsupportedFormatFlagsBody.putBitLong(formatFlags);
        appendRange(formatFlagsEndBit, encodedBody.bitCount());
        if (!unsupportedFormatFlagsBody.isGood())
            return false;
        bodySource = &unsupportedFormatFlagsBody;
    }
    if (unknownRootValue || unqualifiedUnknownRootValue) {
        const dwgBufferW& rootValueSource = *bodySource;
        dwgBuffer bodyProbe(rootValueSource.data().data(),
                            rootValueSource.size(), &codec);
        if (bodyProbe.getBitLong() != 0 || bodyProbe.getBitLong() != 0)
            return false;
        for (int i = 0; i < 5; ++i)
            (void)bodyProbe.getBitLong();
        (void)bodyProbe.getBitLong(); // CadValue format flags
        const std::uint64_t dataTypeStartBit =
            static_cast<std::uint64_t>(bodyProbe.getPosition()) * 8u
            + bodyProbe.getBitPos();
        if (bodyProbe.getBitLong() != 1 || !bodyProbe.isGood())
            return false;
        const std::uint64_t dataTypeEndBit =
            static_cast<std::uint64_t>(bodyProbe.getPosition()) * 8u
            + bodyProbe.getBitPos();
        if (dataTypeEndBit - dataTypeStartBit != 10u)
            return false;

        const auto appendRange = [&](std::uint64_t first,
                                     std::uint64_t last) {
            for (std::uint64_t bit = first; bit < last; ++bit) {
                const std::uint8_t bitValue = static_cast<std::uint8_t>(
                    (rootValueSource.data()[static_cast<std::size_t>(bit / 8u)]
                     >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
                unsupportedRootBody.putBit(bitValue);
            }
        };
        appendRange(0, dataTypeStartBit);
        unsupportedRootBody.put2Bits(0b01); // BL encoded as one-byte RC
        unsupportedRootBody.putRawChar8(0); // noncanonical kUnknown type 0
        appendRange(dataTypeEndBit, rootValueSource.bitCount());
        if (!unsupportedRootBody.isGood())
            return false;
        bodySource = &unsupportedRootBody;
    }

    // The production encoder's empty child-value vector ends with BL(0),
    // exactly two selector bits. Replace that terminal field with an
    // oversized but frame-bounded count, or omit it to preserve the
    // structural-failure negative control.
    dwgBufferW body(&codec);
    if (typedChildValueType != 0) {
        appendBits(body, *bodySource);
    } else {
        const std::uint64_t prefixBits = bodySource->bitCount() - 2u;
        for (std::uint64_t bit = 0; bit < prefixBits; ++bit) {
            const std::uint8_t value = static_cast<std::uint8_t>(
                (bodySource->data()[static_cast<std::size_t>(bit / 8u)]
                 >> (7u - static_cast<unsigned>(bit & 7u))) & 1u);
            body.putBit(value);
        }
        if (unknownChildValue) {
            body.putBitLong(1);
            strings.putVariableText(version, "UNKNOWN_CAD_VALUE");
            body.putBitLong(0); // no special R2007 value formatting flags
            body.putBitLong(unknownChildValueType);
            if (unknownChildValueType == 0) {
                body.putBitLong(43); // kUnknown BL transport value
                body.putBitLong(12); // unit value does not suppress DWG TV
                strings.putVariableText(version, ""); // format string
                strings.putVariableText(version, ""); // value string
            }
        } else if (unsupportedChildValueType == 128
                   || unsupportedChildValueType == 256) {
            body.putBitLong(1);
            strings.putVariableText(version, "UNSUPPORTED_BUFFER");
            body.putBitLong(0); // no special R2007 value formatting flags
            body.putBitLong(unsupportedChildValueType);
        } else if (generalChildValue) {
            body.putBitLong(1); // one child CadValue follows
            strings.putVariableText(version, "GENERAL_CHILD");
            body.putBitLong(0); // no payload-suppression flags
            body.putBitLong(512); // explicit kGeneral type is always present
            body.putBitLong(4); // general byte count
            body.putRawChar8(0xA1u);
            body.putRawChar8(0xB2u);
            body.putRawChar8(0xC3u);
            body.putRawChar8(0xD4u);
            body.putBitLong(1); // distance units
            strings.putVariableText(version, "0.0");
            strings.putVariableText(version, "42.5");
        } else if (!omitChildValueCount) {
            const std::int32_t childCount = negativeChildValueCount
                ? -1
                : oversizedChildValueCount
                    ? static_cast<std::int32_t>(DRW_Field::kMaxItems + 1u)
                    : 0;
            body.putBitLong(childCount);
        }
    }
    if (appendOpaqueBodyTail)
        body.putRawLong32(0xA1B2C3D4u);
    if (append34BitBodyTail) {
        const std::size_t tailStart = body.bitCount();
        body.putBit(0u);
        body.putBit(0u);
        body.putRawLong32(0xA1B2C3D4u);
        if (body.bitCount() - tailStart != 34u)
            return false;
    }

    dwgBufferW object(&codec);
    object.putObjType(version, 1u);
    const bool hasExplicitObjectSize =
        version > DRW::AC1014 && version < DRW::AC1024;
    const std::size_t objectSizeBit = object.bitCount();
    if (hasExplicitObjectSize)
        object.putRawLong32(0u); // AC1015–AC1021 object size in bits
    dwgHandle ownHandle;
    ownHandle.ref = fieldHandle;
    object.putHandle(ownHandle);
    object.putBitShort(0u); // no EED
    object.putBitLong(0); // no reactors
    object.putBit(1u); // no extension dictionary handle
    appendBits(object, body);

    const std::uint64_t expectedStringBits = strings.bitCount();
    if (detachedTailCase == 1u)
        strings.putVariableText(version, "UNCLAIMED_DETACHED_TEXT");
    if (detachedTailCase >= 2u && detachedTailCase <= 4u) {
        // Case 4 can encode an empty TU as selector 00 plus raw short zero.
        const unsigned tailBits = detachedTailCase == 4u ? 18u : 800u;
        for (unsigned bit = 0; bit < tailBits; ++bit)
            strings.putBit(0u);
        if (detachedTailCase == 3u)
            strings.putBit(1u);
    }
    if (detachedTailCase == 6u)
        for (unsigned bit = 0; bit < 8u; ++bit)
            strings.putBit(0u);
    if (detachedTailCase == 5u || detachedTailCase == 6u) {
        const unsigned desired = detachedTailCase == 5u ? 0u : 7u;
        const unsigned bodyPadding = static_cast<unsigned>(
            (desired + 8u - ((object.bitCount() + strings.bitCount()) & 7u)) & 7u);
        for (unsigned bit = 0; bit < bodyPadding; ++bit)
            object.putBit(0u);
    } else {
        object.alignToByte();
    }
    const std::uint64_t logicalStringBits = strings.bitCount();
    appendBits(object, strings);
    const auto paddingBits = static_cast<unsigned>(
        (7u + 8u - handlePaddingBits - (object.bitCount() & 7u)) & 7u);
    for (unsigned bit = 0; bit < paddingBits; ++bit)
        object.putBit(0u);
    const std::uint64_t encodedStringBits = logicalStringBits + paddingBits;
    frame.detachedTailBits = encodedStringBits - expectedStringBits;
    if (encodedStringBits > std::numeric_limits<std::uint16_t>::max())
        return false;
    object.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
    object.putBit(1u);
    handles.alignToByte();
    if (!object.isGood() || !handles.isGood()
        || handles.bitCount() > std::numeric_limits<std::uint32_t>::max())
        return false;
    if (hasExplicitObjectSize)
        object.patchRawLong32AtBit(
            objectSizeBit, static_cast<std::uint32_t>(object.bitCount()));
    frame.handleBits = static_cast<std::uint32_t>(handles.bitCount() + handlePaddingBits);
    frame.handleStartBit = object.bitCount();
    object.putBytes(handles.data().data(), handles.size());
    for (unsigned bit = 0; bit < handlePaddingBits; ++bit)
        object.putBit(1u); // ODA §20.1 permits unspecified alignment bits.
    frame.bytes = object.data();
    return object.isGood();
}
}
