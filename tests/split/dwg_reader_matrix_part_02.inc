#line 3903 "tests/dwg_reader_matrix_tests.cpp"
namespace {
class ModelerDispatchSource final : public DRW_ModelerGeometry {
public:
    explicit ModelerDispatchSource(DRW::ETYPE type) : DRW_ModelerGeometry(type) {}

    void setObjectType(std::uint16_t value) { oType = value; }
    bool encodeCommon(DRW::Version version, dwgBufferW& body,
                      dwgBufferW& strings) {
        return encodeDwgCommon(version, &body, &strings);
    }
    bool encodeHandles(DRW::Version version, dwgBufferW& body,
                       dwgBufferW& handles) {
        return encodeDwgEntHandle(version, &body, &handles);
    }
};

class InsertDispatchSource final : public DRW_Insert {
public:
    bool encode(DRW::Version version, dwgBufferW& body,
                dwgBufferW& strings, dwgBufferW& handles) {
        return encodeDwg(version, &body, 0u, &strings, &handles);
    }
};

class ModelerDispatchFrameWriter final : public dwgWriter27 {
public:
    ModelerDispatchFrameWriter(std::ofstream* stream, DRW_Header* header,
                               DRW::Version version = DRW::AC1027)
        : dwgWriter27(stream, header) {
        m_version = version;
        configureTextCodec();
    }

    bool encodeEmptySolid(std::uint32_t handle, std::uint32_t ownerHandle) {
        ModelerDispatchSource source(DRW::E3DSOLID);
        source.setObjectType(38u); // ODA v5.4.1 §20.4.41: 3DSOLID
        source.handle = handle;
        source.parentHandle = ownerHandle;

        dwgBufferW& body = beginObject(handle);
        if (!source.encodeCommon(m_version, body, m_objectStrings))
            return false;
        body.putBit(1u); // empty modeler data: no ACIS body follows
        body.putBit(0u); // modeler-data unknown bit
        if (!body.isGood()
            || !source.encodeHandles(m_version, body, m_objectHandles))
            return false;

        finishObject();
        return !objectWriteFailed() && m_buf.isGood() && !m_buf.data().empty();
    }

    bool encodeBlockDelimiter(std::uint32_t handle,
                              std::uint32_t ownerHandle,
                              const std::string& name, bool isEnd) {
        DRW_Block source;
        source.handle = handle;
        source.parentHandle = ownerHandle;
        source.name = name;
        source.setIsEnd(isEnd);

        dwgBufferW& body = beginObject(handle);
        if (!DrwEntityEncodeTestAccess::encodeBlock(
                source, m_version, &body, &m_objectStrings, &m_objectHandles))
            return false;
        finishObject();
        return !objectWriteFailed() && m_buf.isGood() && !m_buf.data().empty();
    }

    bool encodeLineWithEed(std::uint32_t handle, std::uint32_t ownerHandle,
                           bool malformedBinaryItem) {
        DRW_Line source;
        source.handle = handle;
        source.parentHandle = ownerHandle;
        source.basePoint = DRW_Coord{1.0, 2.0, 0.0};
        source.secPoint = DRW_Coord{3.0, 4.0, 0.0};
        source.extData.push_back(
            std::make_shared<DRW_Variant>(1001, std::string("EED_APP_A")));
        source.extData.push_back(
            std::make_shared<DRW_Variant>(1000, std::string("EED_TEXT")));
        source.extData.push_back(
            std::make_shared<DRW_Variant>(1070, 0x1234));
        source.extData.push_back(
            std::make_shared<DRW_Variant>(1001, std::string("EED_APP_B")));
        source.extData.push_back(std::make_shared<DRW_Variant>(
            1004, std::vector<std::uint8_t>{0xAAu, 0xBBu}));

        dwgBufferW& body = beginObject(handle);
        if (!DrwEntityEncodeTestAccess::encodeLine(
                source, m_version, &body, &m_objectStrings, &m_objectHandles))
            return false;
        if (malformedBinaryItem
            && !DrwEntityEncodeTestAccess::corruptSecondEedBinaryLength(
                body, 4u))
            return false;
        finishObject();
        return !objectWriteFailed() && m_buf.isGood() && !m_buf.data().empty();
    }

    bool encodeLine(std::uint32_t handle, std::uint32_t ownerHandle) {
        DRW_Line source;
        source.handle = handle;
        source.parentHandle = ownerHandle;
        source.basePoint = DRW_Coord{71.0, 83.0, 0.0};
        source.secPoint = DRW_Coord{97.0, 101.0, 0.0};

        dwgBufferW& body = beginObject(handle);
        m_objectStrings.reset();
        m_objectHandles.reset();
        if (!DrwEntityEncodeTestAccess::encodeLine(
                source, m_version, &body, &m_objectStrings, &m_objectHandles))
            return false;
        finishObject();
        return !objectWriteFailed() && m_buf.isGood() && !m_buf.data().empty();
    }

    const std::vector<std::pair<std::uint32_t, std::uint32_t>>&
    objectOffsets() const {
        return m_objectMap;
    }

    bool encodeAcDsModeler(DRW::ETYPE entityType, std::uint16_t objectType,
                           std::uint32_t handle,
                           std::uint32_t ownerHandle,
                           std::vector<std::uint32_t> reactors = {},
                           int tailMode = 0) {
        ModelerDispatchSource source(entityType);
        source.setObjectType(objectType);
        source.handle = handle;
        source.parentHandle = ownerHandle;
        source.reactorHandles = std::move(reactors);
        source.setHasDataStorageBinaryData(true);

        m_modelerObjectOffsets[handle] =
            static_cast<std::uint32_t>(m_buf.size());
        dwgBufferW& body = beginObject(handle);
        if (!source.encodeCommon(m_version, body, m_objectStrings))
            return false;
        body.putBit(0u); // nonempty modeler data; SAB is in AcDs
        body.putBit(0u); // modeler-data unknown bit
        body.putBitShort(m_version > DRW::AC1024 ? 168u : 1u);
        body.putBit(0u); // empty R2007+ string stream
        body.alignToByte();
        if (!body.isGood()
            || !source.encodeHandles(m_version, body, m_objectHandles))
            return false;

        if (tailMode == 1)
            m_objectHandles.putFixedHandle(DRW::DwgSoftPointer, 2u, 0xCAFEu);
        else if (tailMode == 2)
            m_objectHandles.putRawChar8(0x55u); // incomplete H payload
        else if (tailMode == 3) {
            m_objectHandles.putFixedHandle(DRW::DwgSoftPointer, 2u, 0xCAFEu);
            m_objectHandles.putRawChar8(0u); // unclaimed second byte
        } else if (tailMode == 4)
            m_objectHandles.putRawChar8(0u); // full zero byte is not alignment
        else if (tailMode >= 5 && tailMode <= 8) {
            // Five-byte H, including representable and unrepresentable values.
            m_objectHandles.putRawChar8(0x35u);
            m_objectHandles.putRawChar8(tailMode >= 7 ? 0u : 1u);
            m_objectHandles.putRawChar8(tailMode == 8 ? 0xffu : 0u);
            m_objectHandles.putRawChar8(tailMode == 8 ? 0xffu : 0u);
            m_objectHandles.putRawChar8(tailMode == 8 ? 0xffu : tailMode == 6 ? 0u : 0xcau);
            m_objectHandles.putRawChar8(tailMode == 8 ? 0xffu : tailMode == 6 ? 0u : 0xfeu);
        } else if (tailMode == 9)
            m_objectHandles.putRawChar8(0x30u); // existing typed-null H
        else if (tailMode >= 10 && tailMode <= 18) {
            // Structurally bounded history references with relative/unknown
            // wire codes; they must not become absolute IDs or false nulls.
            constexpr std::uint8_t tokens[] = {0x60u, 0x80u, 0xa0u, 0xa1u,
                                                0xc0u, 0xc1u, 0xe0u,
                                                0x61u, 0x81u};
            const std::uint8_t token = tokens[tailMode - 10];
            m_objectHandles.putRawChar8(token);
            if ((token & 0x0fu) != 0u)
                m_objectHandles.putRawChar8(tailMode >= 17 ? 0u : 1u);
        } else if (tailMode == 19)
            m_objectHandles.putRawChar8(0u); // generic null H

        finishObject();
        return !objectWriteFailed() && m_buf.isGood() && !m_buf.data().empty();
    }

    bool encodeAcDsSolid(std::uint32_t handle, std::uint32_t ownerHandle,
                         std::vector<std::uint32_t> reactors = {}) {
        return encodeAcDsModeler(DRW::E3DSOLID, 38u, handle, ownerHandle,
                                 std::move(reactors));
    }

    bool encodeAcDsRegion(std::uint32_t handle, std::uint32_t ownerHandle) {
        return encodeAcDsModeler(DRW::REGION, 37u, handle, ownerHandle);
    }

    bool encodeInsert(std::uint32_t handle, std::uint32_t ownerHandle,
                      std::uint32_t targetBlockHandle) {
        InsertDispatchSource source;
        source.handle = handle;
        source.parentHandle = ownerHandle;
        source.blockRecH.ref = targetBlockHandle;

        dwgBufferW& body = beginObject(handle);
        if (!source.encode(m_version, body, m_objectStrings, m_objectHandles))
            return false;
        if (m_version == DRW::AC1021) {
            // R2007 uses an MS frame and separate byte-aligned handle tail.
            // This test writer otherwise inherits the R2010 frame assembler.
            body.alignToByte();
            if (!appendR2007StringStream(body, m_objectStrings, false))
                return false;
            body.alignToByte();
            m_objectHandles.alignToByte();
            if (body.data().empty() || !body.isGood() || !m_objectHandles.isGood())
                return false;
            const auto code = (body.data().front() >> 6u) & 3u;
            body.patchRawLong32AtBit(code == 1u ? 10u : code == 0u ? 18u : 2u,
                                     static_cast<std::uint32_t>(body.size() * 8u));
            const auto start = m_buf.size();
            m_buf.putModularShort(static_cast<std::int32_t>(
                body.size() + m_objectHandles.size()));
            m_buf.putBytes(body.data().data(), body.size());
            m_buf.putBytes(m_objectHandles.data().data(), m_objectHandles.size());
            m_buf.putRawShort16(m_buf.crc16(0xC0C1u, start, m_buf.size()));
            return m_buf.isGood();
        }
        finishObject();
        return !objectWriteFailed() && m_buf.isGood() && !m_buf.data().empty();
    }

    std::uint32_t modelerObjectOffset(std::uint32_t handle) const {
        const auto found = m_modelerObjectOffsets.find(handle);
        return found == m_modelerObjectOffsets.end() ? 0u : found->second;
    }

private:
    std::map<std::uint32_t, std::uint32_t> m_modelerObjectOffsets;
};

class LegacyLayoutFrameWriter final : public dwgWriter15 {
public:
    using dwgWriter15::beginObject;
    using dwgWriter15::finishObject;
    using dwgWriter15::m_buf;
    using dwgWriter15::m_objectHandles;
    using dwgWriter15::m_objectMap;
    using dwgWriter15::m_objectStrings;
    using dwgWriter15::m_version;
    using dwgWriter15::objectWriteFailed;

    LegacyLayoutFrameWriter(std::ofstream* stream, DRW_Header* header)
        : dwgWriter15(stream, header) {}

    bool encodeOwnerlessLine(std::uint32_t handle, DRW::Space space) {
        return encodeOwnerlessLine(handle, space, 0u, 0u, false);
    }

    bool encodeOwnerlessLineWithExplicitLinks(std::uint32_t handle,
                                               DRW::Space space,
                                               std::uint32_t previous,
                                               std::uint32_t next) {
        return encodeOwnerlessLine(handle, space, previous, next, true);
    }

    bool encodeOwnerlessInsert(std::uint32_t handle, DRW::Space space,
                               std::uint32_t targetBlockHandle) {
        InsertDispatchSource source;
        source.handle = handle;
        source.parentHandle = DRW::NoHandle;
        source.space = space;
        source.blockRecH.ref = targetBlockHandle;
        dwgBufferW& body = beginObject(handle);
        m_objectStrings.reset();
        m_objectHandles.reset();
        if (!source.encode(m_version, body, m_objectStrings, m_objectHandles))
            return false;
        finishObject();
        return !objectWriteFailed() && m_buf.isGood();
    }

    bool encodeBlockDelimiter(std::uint32_t handle, const std::string& name,
                              bool isEnd) {
        DRW_Block block;
        block.handle = handle;
        block.parentHandle = DRW::NoHandle;
        block.name = name;
        block.setIsEnd(isEnd);
        dwgBufferW& body = beginObject(handle);
        m_objectStrings.reset();
        m_objectHandles.reset();
        if (!DrwEntityEncodeTestAccess::encodeBlock(
                block, m_version, &body, nullptr, &m_objectHandles))
            return false;
        finishObject();
        return !objectWriteFailed() && m_buf.isGood();
    }

    bool encodeOwnerlessLine(std::uint32_t handle, DRW::Space space,
                             std::uint32_t previous, std::uint32_t next,
                             bool explicitLinks) {
        DRW_Line line;
        line.handle = handle;
        line.parentHandle = DRW::NoHandle;
        line.space = space;
        line.basePoint = DRW_Coord{static_cast<double>(handle), 23.0, 0.0};
        line.secPoint = DRW_Coord{static_cast<double>(handle) + 1.0,
                                  59.0, 0.0};

        dwgBufferW& body = beginObject(handle);
        m_objectStrings.reset();
        m_objectHandles.reset();
        if (!DrwEntityEncodeTestAccess::encodeLine(
                line, m_version, &body, &m_objectStrings, &m_objectHandles))
            return false;
        if (explicitLinks && !writeExplicitLinks(body, handle, previous, next))
            return false;
        finishObject();
        return !objectWriteFailed() && m_buf.isGood();
    }

    const std::vector<std::pair<std::uint32_t, std::uint32_t>>&
    objectOffsets() const {
        return m_objectMap;
    }

private:
    bool writeExplicitLinks(dwgBufferW& body, std::uint32_t handle,
                            std::uint32_t previous,
                            std::uint32_t next) {
        // Locate the R13-R2000 `nolinks` bit from the generated common prefix.
        // This vector is intentionally EED-free and has no proxy graphics, so
        // the bit immediately follows the common handle, EED size, graphics
        // flag, entmode, and reactor count.
        std::vector<std::uint8_t>& bodyBytes = body.data();
        if (bodyBytes.empty())
            return false;
        dwgBuffer prefix(bodyBytes.data(), bodyBytes.size());
        if (prefix.getObjType(DRW::AC1015) != 19u)
            return false;
        (void)prefix.getRawLong32(); // RL object-size placeholder, patched later
        if (prefix.getHandle().ref != handle
            || prefix.getBitShort() != 0u
            || prefix.getBit() != 0u) {
            return false;
        }
        (void)prefix.get2Bits();
        if (prefix.getBitLong() != 0 || !prefix.isGood())
            return false;
        const std::uint64_t noLinksBit = prefix.getPosition() * 8u
            + prefix.getBitPos();
        if (noLinksBit >= static_cast<std::uint64_t>(bodyBytes.size()) * 8u)
            return false;
        const std::size_t byteIndex = static_cast<std::size_t>(noLinksBit / 8u);
        const unsigned int bitIndex = static_cast<unsigned int>(noLinksBit & 7u);
        const std::uint8_t mask = static_cast<std::uint8_t>(1u << (7u - bitIndex));
        if ((bodyBytes[byteIndex] & mask) == 0u)
            return false; // The current encoder must have emitted `nolinks=1`.
        bodyBytes[byteIndex] = static_cast<std::uint8_t>(bodyBytes[byteIndex] & ~mask);

        m_objectHandles.reset();
        const auto putNullHandle = [this]() {
            dwgHandle nullHandle;
            nullHandle.code = 0u;
            m_objectHandles.putHandle(nullHandle);
        };
        const auto putRelativeHandle = [this, handle, &putNullHandle](
                std::uint32_t target) {
            if (target == 0u) {
                putNullHandle();
                return;
            }
            dwgHandle link;
            if (target > handle) {
                link.code = 0x0Au; // relative soft pointer forward
                link.ref = target - handle;
            } else if (target < handle) {
                link.code = 0x0Cu; // relative soft pointer backward
                link.ref = handle - target;
            } else {
                link.code = 0x0Au;
                link.ref = 0u;
            }
            m_objectHandles.putHandle(link);
        };

        // AC1015 handle-stream order: xdictionary, previous entity, next
        // entity, then the layer reference. Layer is null in this vector.
        putNullHandle();
        putRelativeHandle(previous);
        putRelativeHandle(next);
        putNullHandle();
        return m_objectHandles.isGood();
    }
};

class ProxyEntityDispatchSource final : public DRW_ProxyEntity {
public:
    void setObjectType(std::uint16_t value) { oType = value; }
    bool encodeCommon(DRW::Version version, dwgBufferW& body,
                      dwgBufferW& strings) {
        return encodeDwgCommon(version, &body, &strings);
    }
    bool encodeHandles(DRW::Version version, dwgBufferW& body,
                       dwgBufferW& handles) {
        return encodeDwgEntHandle(version, &body, &handles);
    }
};

template <typename WriterBase>
class ProxyEntityDispatchFrameWriter final : public WriterBase {
public:
    using WriterBase::appendR2007StringStream;
    using WriterBase::beginObject;
    using WriterBase::finishObject;
    using WriterBase::m_buf;
    using WriterBase::m_currentHandle;
    using WriterBase::m_objectHandles;
    using WriterBase::m_objectMap;
    using WriterBase::m_objectStrings;
    using WriterBase::m_version;
    using WriterBase::objectWriteFailed;

    ProxyEntityDispatchFrameWriter(std::ofstream* stream, DRW_Header* header)
        : WriterBase(stream, header) {}

    bool encodeProxyEntity(
        std::uint32_t handle, std::uint32_t ownerHandle,
        const std::vector<std::uint8_t>& payload,
        std::uint8_t payloadBitCount,
        const std::vector<std::uint8_t>& graphics,
        const std::vector<std::pair<std::uint8_t, std::uint32_t>>& objectIds,
        bool malformedObjectId = false, int reservedBlField = 0,
        int uniformBlValue = -1) {
        if (payloadBitCount > 8u
            || payloadBitCount > payload.size() * 8u)
            return false;

        ProxyEntityDispatchSource source;
        source.setObjectType(DRW_ProxyEntity::kDwgType);
        source.handle = handle;
        source.parentHandle = ownerHandle;
        if (!graphics.empty()) {
            source.proxyGraphics.assign(
                reinterpret_cast<const char*>(graphics.data()),
                graphics.size());
        }

        dwgBufferW& body = beginObject(handle);
        m_objectStrings.reset();
        m_objectHandles.reset();
        if (!source.encodeCommon(m_version, body, m_objectStrings))
            return false;

        // ODA v5.4.1 §20.4.90: class ID, version-dependent drawing-format
        // fields, original-data format, then opaque bits ending at the
        // detached string stream.
        const auto putProxyBl = [&](int field, std::int32_t value) {
            if (reservedBlField == field)
                body.put2Bits(3u); // ODA §2.3: reserved BL selector.
            else
                body.putBitLong(uniformBlValue < 0 ? value : uniformBlValue);
        };
        putProxyBl(1, 0x1234);
        m_objectStrings.putVariableText(m_version, "AcDbProxyEntity");
        if (m_version >= DRW::AC1032) {
            putProxyBl(2, 0x1122); // R2018+ object DWG version.
            putProxyBl(3, 0x3344); // R2018+ maintenance version.
        } else {
            putProxyBl(2, 0x00102401); // Pre-R2018 packed drawing format.
        }
        body.putBit(0u); // original data format: DWG
        for (std::uint8_t bit = 0; bit < payloadBitCount; ++bit) {
            const std::uint8_t value = static_cast<std::uint8_t>(
                (payload[bit / 8u] >> (7u - (bit % 8u))) & 1u);
            body.putBit(value);
        }

        if (!source.encodeHandles(m_version, body, m_objectHandles))
            return false;
        if (malformedObjectId) {
            // A hard-pointer handle claiming 15 payload bytes with none
            // remaining; the outer object framing and CRC remain valid.
            m_objectHandles.putRawChar8(0x5Fu);
        } else {
            for (const auto& entry : objectIds) {
                dwgHandle ref;
                ref.code = entry.first;
                ref.ref = entry.second;
                ref.ref64 = entry.second;
                std::uint32_t remaining = entry.second;
                while (remaining != 0u) {
                    ++ref.size;
                    remaining >>= 8u;
                }
                m_objectHandles.putHandle(ref);
            }
        }
        if (!body.isGood() || !m_objectHandles.isGood()
            || !appendR2007StringStream(body, m_objectStrings, true))
            return false;

        const std::uint64_t dataBits = body.bitCount();
        const std::uint64_t handleBits = m_objectHandles.bitCount();
        if (dataBits > std::numeric_limits<std::uint32_t>::max()
            || handleBits > std::numeric_limits<std::uint32_t>::max())
            return false;
        const std::uint64_t tailBits = dataBits + handleBits;
        const std::uint8_t alignmentBits = static_cast<std::uint8_t>(
            (8u - (tailBits & 7u)) & 7u);

        dwgBufferW encodedBody;
        if (!appendBits(encodedBody, body)
            || !appendBits(encodedBody, m_objectHandles))
            return false;
        for (std::uint8_t bit = 0; bit < alignmentBits; ++bit)
            encodedBody.putBit(0u);
        const std::uint64_t handleStreamBits = handleBits + alignmentBits;
        if (!encodedBody.isGood() || (encodedBody.bitCount() & 7u) != 0u
            || handleStreamBits > std::numeric_limits<std::uint32_t>::max()
            || encodedBody.size()
                > static_cast<std::size_t>(
                    std::numeric_limits<std::int32_t>::max()))
            return false;

        dwgBufferW frame;
        const std::size_t frameStart = m_buf.size();
        frame.putModularShort(static_cast<std::int32_t>(encodedBody.size()));
        frame.putUModularChar(static_cast<std::uint32_t>(handleStreamBits));
        frame.putBytes(encodedBody.data().data(), encodedBody.data().size());
        const std::uint16_t crc = frame.crc16(0xC0C1u, 0u, frame.size());
        frame.putRawShort16(crc);
        if (!frame.isGood() || !m_buf.isGood())
            return false;
        m_buf.putBytes(frame.data().data(), frame.data().size());
        if (!m_buf.isGood()
            || !this->publishDwgObjectMapEntry(
                handle, static_cast<std::uint32_t>(frameStart)))
            return false;
        m_currentHandle = 0u;
        return true;
    }

    bool encodeLine(std::uint32_t handle, std::uint32_t ownerHandle) {
        DRW_Line line;
        line.handle = handle;
        line.parentHandle = ownerHandle;
        line.basePoint = DRW_Coord{17.0, 23.0, 0.0};
        line.secPoint = DRW_Coord{41.0, 59.0, 0.0};

        dwgBufferW& body = beginObject(handle);
        m_objectStrings.reset();
        m_objectHandles.reset();
        if (!DrwEntityEncodeTestAccess::encodeLine(
                line, m_version, &body, &m_objectStrings, &m_objectHandles))
            return false;
        finishObject();
        return !objectWriteFailed() && m_buf.isGood();
    }

    const std::vector<std::pair<std::uint32_t, std::uint32_t>>&
    objectOffsets() const {
        return m_objectMap;
    }

private:
    static bool appendBits(dwgBufferW& destination,
                           const dwgBufferW& source) {
        dwgBuffer reader(source.data().data(), source.data().size());
        for (std::uint64_t bit = 0; bit < source.bitCount(); ++bit) {
            const std::uint8_t value = reader.getBit();
            if (!reader.isGood())
                return false;
            destination.putBit(value);
        }
        return destination.isGood();
    }
};

template <typename WriterBase>
class ViewportObjectFrameWriter final : public WriterBase {
public:
    using WriterBase::beginObject;
    using WriterBase::finishObject;
    using WriterBase::m_buf;
    using WriterBase::m_objectHandles;
    using WriterBase::m_objectMap;
    using WriterBase::m_objectStrings;
    using WriterBase::m_version;
    using WriterBase::objectWriteFailed;

    ViewportObjectFrameWriter(std::ofstream* stream, DRW_Header* header)
        : WriterBase(stream, header) {}

    bool encodeViewport(std::uint32_t handle, std::uint32_t ownerHandle) {
        DRW_Viewport viewport;
        viewport.handle = handle;
        viewport.parentHandle = ownerHandle;

        dwgBufferW& body = beginObject(handle);
        m_objectStrings.reset();
        m_objectHandles.reset();
        if (!DrwEntityEncodeTestAccess::encodeViewport(
                viewport, m_version, &body, &m_objectStrings,
                &m_objectHandles))
            return false;
        finishObject();
        return !objectWriteFailed() && m_buf.isGood();
    }

    const std::vector<std::pair<std::uint32_t, std::uint32_t>>&
    objectOffsets() const {
        return m_objectMap;
    }

    bool objectBaseOffsetForTest(std::uint32_t& offset) const {
        return this->objectBaseOffset(offset);
    }
};

class R2004SectionMapDecodeProbe final : public dwgReader18 {
public:
    explicit R2004SectionMapDecodeProbe(
        std::vector<std::uint8_t>& bytes,
        DRW::Version formatVersion = DRW::AC1024)
        : dwgReader18(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
                      nullptr) {
        version = formatVersion;
        decoder.setVersion(version, false);
    }

    bool readSections() { return readFileHeader(); }

    const dwgSectionInfo* findSection(const std::string& name) const {
        for (const auto& entry : sections) {
            if (entry.second.name == name)
                return &entry.second;
        }
        return nullptr;
    }

    bool decode(const dwgSectionInfo& section,
                std::unique_ptr<std::uint8_t[]>& decoded,
                std::uint64_t& logicalSize) {
        return parseDataPage(section, decoded, logicalSize);
    }
};

using AcDsTestRecord =
    std::pair<std::uint32_t, std::vector<std::uint8_t>>;

std::vector<std::uint8_t> makeInlineAcDsSection(
    const std::vector<AcDsTestRecord>& records,
    const std::vector<std::size_t>& dataIndexOrder = {}) {
    constexpr std::size_t sectionSize = 576u;
    constexpr std::size_t segmentIndexOffset = 64u;
    constexpr std::size_t dataIndexOffset = 192u;
    constexpr std::size_t dataOffset = 320u;
    constexpr std::size_t segmentDataOffset = dataOffset + 48u;
    if (records.size() > 4u
        || records.size()
            > (sectionSize - segmentDataOffset) /
                   DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE)
        return {};

    std::vector<std::size_t> rowOrder = dataIndexOrder;
    if (rowOrder.empty()) {
        rowOrder.resize(records.size());
        for (std::size_t index = 0; index < rowOrder.size(); ++index)
            rowOrder[index] = index;
    }
    if (rowOrder.size() != records.size())
        return {};
    std::vector<bool> recordSeen(records.size(), false);
    for (std::size_t recordIndex : rowOrder) {
        if (recordIndex >= records.size() || recordSeen[recordIndex])
            return {};
        recordSeen[recordIndex] = true;
    }

    const std::size_t headerBytes =
        records.size() * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
    const std::size_t recordDataOffset =
        (segmentDataOffset + headerBytes + 15u) & ~std::size_t{15u};
    std::size_t payloadByteCount = 0;
    for (const AcDsTestRecord& record : records) {
        if (record.second.size() > std::numeric_limits<std::uint32_t>::max()
            || record.second.size()
                > sectionSize - recordDataOffset - 4u - payloadByteCount)
            return {};
        payloadByteCount += 4u + record.second.size();
    }

    std::vector<std::uint8_t> bytes(sectionSize, 0u);
    const auto putU16 = [&bytes](std::size_t offset, std::uint16_t value) {
        bytes[offset] = static_cast<std::uint8_t>(value);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8);
    };
    const auto putU32 = [&bytes](std::size_t offset, std::uint32_t value) {
        for (unsigned index = 0; index < 4u; ++index)
            bytes[offset + index] =
                static_cast<std::uint8_t>(value >> (index * 8u));
    };
    const auto putU64 = [&putU32](std::size_t offset, std::uint64_t value) {
        putU32(offset, static_cast<std::uint32_t>(value));
        putU32(offset + 4u, static_cast<std::uint32_t>(value >> 32));
    };
    const auto putSegment = [&putU16, &putU32, &bytes](
                                std::size_t offset, const char* name,
                                std::uint32_t index, std::uint32_t size,
                                std::uint32_t objectDataAlignmentOffset) {
        putU16(offset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
        for (std::size_t byte = 0; byte < 6u; ++byte)
            bytes[offset + 2u + byte] =
                static_cast<std::uint8_t>(name[byte]);
        putU32(offset + 8u, index);
        putU32(offset + 16u, size);
        putU32(offset + 24u, 1u);
        putU32(offset + 36u, objectDataAlignmentOffset);
    };

    putU32(4u, DRW_DataStorageConst::HEADER_SIZE);
    putU32(12u, 1u);
    putU32(20u, 1u);
    putU32(24u, static_cast<std::uint32_t>(segmentIndexOffset));
    putU32(32u, 3u); // Segment-index entry count.
    putU32(36u, 0xffffffffu); // No schema-index segment.
    putU32(40u, 1u); // Data-index segment.
    putU32(44u, 0xffffffffu); // No search segment.
    putU32(48u, 0xffffffffu); // No previous-save segment.
    putU32(52u, static_cast<std::uint32_t>(sectionSize));

    putSegment(segmentIndexOffset, "segidx", 0u, 128u, 0u);
    putSegment(dataIndexOffset, "datidx", 1u, 128u, 0u);
    putSegment(dataOffset, "_data_", 2u, 256u,
               static_cast<std::uint32_t>((recordDataOffset - dataOffset) / 16u));
    const std::array<std::pair<std::size_t, std::uint32_t>, 3> segments{{
        {segmentIndexOffset, 128u}, {dataIndexOffset, 128u},
        {dataOffset, 256u}}};
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const std::size_t entry = segmentIndexOffset + 48u + index * 12u;
        putU64(entry, segments[index].first);
        putU32(entry + 8u, segments[index].second);
    }

    putU32(dataIndexOffset + 48u,
           static_cast<std::uint32_t>(records.size()));
    for (std::size_t index = 0; index < records.size(); ++index) {
        const std::size_t recordIndex = rowOrder[index];
        const std::size_t dataIndexEntry = dataIndexOffset + 56u + index * 12u;
        putU32(dataIndexEntry, 2u);
        putU32(dataIndexEntry + 4u, static_cast<std::uint32_t>(
            recordIndex * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE));
        putU32(dataIndexEntry + 8u, 0u);
    }

    std::size_t payloadLocalOffset = 0u;
    for (std::size_t index = 0; index < records.size(); ++index) {
        const std::size_t header = segmentDataOffset
            + index * DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE;
        putU32(header, DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
        putU64(header + 8u, records[index].first);
        putU32(header + 16u,
               static_cast<std::uint32_t>(payloadLocalOffset));

        const std::size_t data = recordDataOffset + payloadLocalOffset;
        putU32(data, static_cast<std::uint32_t>(records[index].second.size()));
        std::copy(records[index].second.begin(), records[index].second.end(),
                  bytes.begin() + static_cast<std::ptrdiff_t>(data + 4u));
        payloadLocalOffset += 4u + records[index].second.size();
    }
    return bytes;
}

std::vector<std::uint8_t> addStaleSecondaryAcDsSegmentIndexWithOrphanData(
    const std::vector<std::uint8_t>& source) {
    if (source.size() < DRW_DataStorageConst::HEADER_SIZE)
        return {};
    const auto readU32 = [&source](std::size_t offset) {
        return static_cast<std::uint32_t>(source[offset])
            | (static_cast<std::uint32_t>(source[offset + 1u]) << 8u)
            | (static_cast<std::uint32_t>(source[offset + 2u]) << 16u)
            | (static_cast<std::uint32_t>(source[offset + 3u]) << 24u);
    };
    const std::size_t segmentIndexOffset = readU32(24u);
    if (readU32(32u) != 3u
        || segmentIndexOffset > source.size()
        || source.size() - segmentIndexOffset
               < DRW_DataStorageConst::SEGMENT_HEADER_SIZE
                     + DRW_DataStorageConst::SEGMENT_INDEX_ENTRY_SIZE) {
        return {};
    }

    const std::size_t firstEntryOffset = segmentIndexOffset
        + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    const std::uint32_t segmentIndexSize = readU32(firstEntryOffset + 8u);
    constexpr std::size_t orphanSegmentSize = 128u;
    if (segmentIndexSize < DRW_DataStorageConst::SEGMENT_HEADER_SIZE
        || segmentIndexSize > source.size() - segmentIndexOffset
        || segmentIndexSize
               < DRW_DataStorageConst::SEGMENT_HEADER_SIZE
                     + 4u * DRW_DataStorageConst::SEGMENT_INDEX_ENTRY_SIZE
        || source.size()
               > std::numeric_limits<std::uint32_t>::max()
                     - segmentIndexSize - orphanSegmentSize) {
        return {};
    }

    const std::size_t staleOffset = source.size();
    const std::vector<std::uint8_t> previousIndex(
        source.begin() + static_cast<std::ptrdiff_t>(segmentIndexOffset),
        source.begin() + static_cast<std::ptrdiff_t>(
                             segmentIndexOffset + segmentIndexSize));
    std::vector<std::uint8_t> bytes = source;
    const std::size_t orphanOffset = staleOffset + segmentIndexSize;
    bytes.resize(orphanOffset + orphanSegmentSize, 0u);
    std::copy(previousIndex.begin(), previousIndex.end(),
              bytes.begin() + static_cast<std::ptrdiff_t>(staleOffset));

    const auto putU16 = [&bytes](std::size_t offset, std::uint16_t value) {
        bytes[offset] = static_cast<std::uint8_t>(value);
        bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
    };
    const auto putU32 = [&bytes](std::size_t offset, std::uint32_t value) {
        for (unsigned index = 0; index < 4u; ++index)
            bytes[offset + index] = static_cast<std::uint8_t>(
                value >> (index * 8u));
    };
    const auto putU64 = [&putU32](std::size_t offset, std::uint64_t value) {
        putU32(offset, static_cast<std::uint32_t>(value));
        putU32(offset + 4u, static_cast<std::uint32_t>(value >> 32u));
    };

    // This well-formed data segment is deliberately absent from the live
    // index. Its record must not appear in the typed data-record projection.
    putU16(orphanOffset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
    const std::string orphanName = "_data_";
    std::copy(orphanName.begin(), orphanName.end(),
              bytes.begin() + static_cast<std::ptrdiff_t>(orphanOffset + 2u));
    putU32(orphanOffset + 8u, 4u);
    putU32(orphanOffset + 16u,
           static_cast<std::uint32_t>(orphanSegmentSize));
    putU32(orphanOffset + 24u, 1u);
    putU32(orphanOffset + 36u, 5u);
    const std::size_t orphanRecordHeader =
        orphanOffset + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    putU32(orphanRecordHeader,
           DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
    putU64(orphanRecordHeader + 8u, 0xA50u);
    putU32(orphanRecordHeader + 16u, 0u);
    const std::size_t orphanPayload = orphanOffset + 80u;
    constexpr char orphanPayloadText[] = "ACIS BinaryFile UNREFERENCED";
    constexpr std::size_t orphanPayloadLength = sizeof(orphanPayloadText) - 1u;
    putU32(orphanPayload,
           static_cast<std::uint32_t>(orphanPayloadLength));
    std::copy(orphanPayloadText,
              orphanPayloadText + orphanPayloadLength,
              bytes.begin() + static_cast<std::ptrdiff_t>(orphanPayload + 4u));

    // Keep a prior self-contained index snapshot in slot zero, and place the
    // live segment index in slot three. The live index is still found by the
    // file-header offset; its row-zero entry now names the stale snapshot.
    const std::size_t staleSelfEntry = staleOffset
        + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    putU32(staleOffset + 8u, 0u);
    putU64(staleSelfEntry, staleOffset);
    putU32(staleSelfEntry + 8u, segmentIndexSize);

    putU32(32u, 4u);
    putU32(52u, static_cast<std::uint32_t>(bytes.size()));
    putU32(segmentIndexOffset + 8u, 3u);
    putU64(firstEntryOffset, staleOffset);
    putU32(firstEntryOffset + 8u, segmentIndexSize);
    const std::size_t liveSelfEntry = firstEntryOffset
        + 3u * DRW_DataStorageConst::SEGMENT_INDEX_ENTRY_SIZE;
    putU64(liveSelfEntry, segmentIndexOffset);
    putU32(liveSelfEntry + 8u, segmentIndexSize);
    return bytes;
}

struct AcDsBlobTestSection {
    std::vector<std::uint8_t> bytes;
    std::size_t secondPageHeaderOffset {0};
    std::size_t secondPageReferenceOffset {0};
    std::size_t firstPageByteLength {0};
    std::size_t secondPageByteLength {0};
    std::vector<std::uint8_t> payload;
};

AcDsBlobTestSection makeTwoPageAcDsSection(
    std::uint32_t handle,
    std::size_t firstPageBytes =
        DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE,
    std::size_t secondPageBytes = 48u) {
    if (firstPageBytes == 0u
        || firstPageBytes > DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE
        || secondPageBytes > DRW_DataStorageConst::DATA_BLOB_PAGE_MAX_SIZE)
        return {};
    const std::uint32_t pageCount = secondPageBytes == 0u ? 1u : 2u;
    constexpr std::size_t segmentIndexOffset = 64u;
    constexpr std::size_t segmentIndexSize = 128u;
    constexpr std::size_t dataIndexOffset = segmentIndexOffset
        + segmentIndexSize;
    constexpr std::size_t dataIndexSize = 128u;
    constexpr std::size_t dataOffset = dataIndexOffset + dataIndexSize;
    constexpr std::size_t dataSegmentSize = 192u;
    constexpr std::size_t secondPageOffset = dataOffset + dataSegmentSize;
    const std::size_t secondPageSize =
        (DRW_DataStorageConst::SEGMENT_HEADER_SIZE
         + DRW_DataStorageConst::DATA_BLOB_PAGE_HEADER_SIZE
         + secondPageBytes + 63u)
        & ~std::size_t{63u};
    const std::size_t firstPageOffset = secondPageOffset + secondPageSize;
    const std::size_t firstPageSize =
        (DRW_DataStorageConst::SEGMENT_HEADER_SIZE
         + DRW_DataStorageConst::DATA_BLOB_PAGE_HEADER_SIZE
         + firstPageBytes + 63u)
        & ~std::size_t{63u};
    const std::size_t sectionSize = firstPageOffset + firstPageSize;
    constexpr std::size_t segmentCount = 5u;
    constexpr std::size_t dataRecordHeaderOffset = dataOffset
        + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    constexpr std::size_t dataRegionOffset =
        (dataRecordHeaderOffset
         + DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE + 15u)
        & ~std::size_t{15u};
    constexpr std::size_t descriptorOffset = dataRegionOffset + 4u;
    constexpr std::size_t secondPageHeaderOffset = secondPageOffset
        + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
    constexpr std::size_t secondPageReferenceOffset = descriptorOffset
        + DRW_DataStorageConst::DATA_BLOB_REFERENCE_FIXED_SIZE
        + DRW_DataStorageConst::DATA_BLOB_PAGE_ENTRY_SIZE;

    AcDsBlobTestSection result;
    result.bytes.resize(sectionSize, 0u);
    result.payload.resize(firstPageBytes + secondPageBytes);
    static constexpr std::uint8_t signature[] = {
        'A', 'C', 'I', 'S', ' ', 'B', 'i', 'n', 'a', 'r', 'y', 'F', 'i', 'l', 'e'};
    std::copy(std::begin(signature), std::end(signature),
              result.payload.begin());
    std::fill(result.payload.begin() + static_cast<std::ptrdiff_t>(
                  sizeof(signature)),
              result.payload.begin() + static_cast<std::ptrdiff_t>(firstPageBytes),
              0xA5u);
    std::fill(result.payload.begin() + static_cast<std::ptrdiff_t>(firstPageBytes),
              result.payload.end(), 0x5Au);
    result.secondPageHeaderOffset = secondPageHeaderOffset;
    result.secondPageReferenceOffset = secondPageReferenceOffset;
    result.firstPageByteLength = firstPageBytes;
    result.secondPageByteLength = secondPageBytes;

    const auto putU16 = [&result](std::size_t offset, std::uint16_t value) {
        result.bytes[offset] = static_cast<std::uint8_t>(value);
        result.bytes[offset + 1u] = static_cast<std::uint8_t>(value >> 8u);
    };
    const auto putU32 = [&result](std::size_t offset, std::uint32_t value) {
        for (unsigned index = 0; index < 4u; ++index)
            result.bytes[offset + index] = static_cast<std::uint8_t>(
                value >> (index * 8u));
    };
    const auto putU64 = [&putU32](std::size_t offset, std::uint64_t value) {
        putU32(offset, static_cast<std::uint32_t>(value));
        putU32(offset + 4u, static_cast<std::uint32_t>(value >> 32u));
    };
    const auto putSegment = [&putU16, &putU32, &result](
                                std::size_t offset, const char* name,
                                std::uint32_t index, std::uint32_t size,
                                std::uint32_t objectDataAlignmentOffset) {
        putU16(offset, DRW_DataStorageConst::SEGMENT_SIGNATURE);
        for (std::size_t byte = 0; byte < 6u; ++byte)
            result.bytes[offset + 2u + byte] =
                static_cast<std::uint8_t>(name[byte]);
        putU32(offset + 8u, index);
        putU32(offset + 16u, size);
        putU32(offset + 24u, 1u);
        putU32(offset + 36u, objectDataAlignmentOffset);
    };
    const auto putBlobPage = [&putU64, &putU32, &result, pageCount](
                                 std::size_t segmentOffset,
                                 std::uint64_t startOffset,
                                 std::uint32_t pageIndex,
                                 std::size_t payloadOffset,
                                 std::size_t payloadSize) {
        const std::size_t header = segmentOffset
            + DRW_DataStorageConst::SEGMENT_HEADER_SIZE;
        putU64(header, result.payload.size());
        putU64(header + 8u, startOffset);
        putU32(header + 16u, pageIndex);
        putU32(header + 20u, pageCount);
        putU64(header + 24u, payloadSize);
        std::copy_n(result.payload.begin()
                        + static_cast<std::ptrdiff_t>(payloadOffset),
                    payloadSize,
                    result.bytes.begin() + static_cast<std::ptrdiff_t>(
                        header + DRW_DataStorageConst::DATA_BLOB_PAGE_HEADER_SIZE));
    };

    putU32(4u, DRW_DataStorageConst::HEADER_SIZE);
    putU32(12u, 1u);
    putU32(20u, 1u);
    putU32(24u, static_cast<std::uint32_t>(segmentIndexOffset));
    putU32(32u, static_cast<std::uint32_t>(segmentCount));
    putU32(36u, 0xffffffffu); // No schema-index segment.
    putU32(40u, 1u);
    putU32(44u, 0xffffffffu); // No search segment.
    putU32(48u, 0xffffffffu); // No previous-save segment.
    putU32(52u, static_cast<std::uint32_t>(sectionSize));

    putSegment(segmentIndexOffset, "segidx", 0u,
               static_cast<std::uint32_t>(segmentIndexSize), 0u);
    putSegment(dataIndexOffset, "datidx", 1u,
               static_cast<std::uint32_t>(dataIndexSize), 0u);
    putSegment(dataOffset, "_data_", 2u,
               static_cast<std::uint32_t>(dataSegmentSize),
               static_cast<std::uint32_t>((dataRegionOffset - dataOffset) / 16u));
    putSegment(secondPageOffset, "blob01", 3u,
               static_cast<std::uint32_t>(secondPageSize), 0u);
    putSegment(firstPageOffset, "blob01", 4u,
               static_cast<std::uint32_t>(firstPageSize), 0u);

    const std::array<std::pair<std::size_t, std::uint32_t>, segmentCount>
        segments {{{segmentIndexOffset,
                    static_cast<std::uint32_t>(segmentIndexSize)},
                   {dataIndexOffset,
                    static_cast<std::uint32_t>(dataIndexSize)},
                   {dataOffset,
                    static_cast<std::uint32_t>(dataSegmentSize)},
                   {secondPageOffset,
                    static_cast<std::uint32_t>(secondPageSize)},
                   {firstPageOffset,
                    static_cast<std::uint32_t>(firstPageSize)}}};
    for (std::size_t index = 0; index < segments.size(); ++index) {
        const std::size_t entry = segmentIndexOffset
            + DRW_DataStorageConst::SEGMENT_HEADER_SIZE
            + index * DRW_DataStorageConst::SEGMENT_INDEX_ENTRY_SIZE;
        putU64(entry, segments[index].first);
        putU32(entry + 8u, segments[index].second);
    }

    const std::size_t dataIndexEntry = dataIndexOffset
        + DRW_DataStorageConst::SEGMENT_HEADER_SIZE + 8u;
    putU32(dataIndexOffset
               + DRW_DataStorageConst::SEGMENT_HEADER_SIZE,
           1u);
    putU32(dataIndexEntry, 2u);
    putU32(dataIndexEntry + 4u, 0u);

    putU32(dataRecordHeaderOffset,
           DRW_DataStorageConst::DATA_RECORD_HEADER_SIZE);
    putU64(dataRecordHeaderOffset + 8u, handle);
    putU32(dataRecordHeaderOffset + 16u, 0u);
    putU32(dataRegionOffset,
           DRW_DataStorageConst::DATA_BLOB_REFERENCE_MARKER);
    putU64(descriptorOffset, result.payload.size());
    putU32(descriptorOffset + 8u, pageCount);
    putU32(descriptorOffset + 12u,
           DRW_DataStorageConst::DATA_BLOB_REFERENCE_FIXED_SIZE
               + pageCount
                   * DRW_DataStorageConst::DATA_BLOB_PAGE_ENTRY_SIZE);
    putU32(descriptorOffset + 16u, static_cast<std::uint32_t>(firstPageBytes));
    putU32(descriptorOffset + 20u,
           static_cast<std::uint32_t>(pageCount == 1u
                                          ? firstPageBytes
                                          : secondPageBytes));
    putU32(descriptorOffset + 32u, 4u); // Page 0 is physically second.
    putU32(descriptorOffset + 36u,
           static_cast<std::uint32_t>(firstPageBytes));
    if (pageCount > 1u) {
        putU32(secondPageReferenceOffset, 3u);
        putU32(secondPageReferenceOffset + 4u,
               static_cast<std::uint32_t>(secondPageBytes));
    }

    // Page 1 precedes page 0 in the physical section. Descriptor order and
    // page metadata, rather than segment order, define the assembled payload.
    if (pageCount > 1u) {
        putBlobPage(secondPageOffset, firstPageBytes, 1u, firstPageBytes,
                    secondPageBytes);
    }
    putBlobPage(firstPageOffset, 0u, 0u, 0u, firstPageBytes);
    return result;
}

class ModelerDispatchReader final : public dwgReader27 {
public:
    using dwgReader::readDwgHandles;
    using dwgReader::readDwgBlocks;
    using dwgReader::readDwgEntities;
    using dwgReader::walkBlockRecordEntities;
    using dwgReader18::captureRawDwgDataSections;

    ModelerDispatchReader(std::unique_ptr<dwgBuffer> buffer, dwgRW* parent)
        : dwgReader27(std::move(buffer), parent) {}

    void setFormatVersion(DRW::Version value) {
        version = value;
        decoder.setVersion(value, false);
    }

    void normalizeSpaceForTest(DRW_Entity &entity,
                               std::uint32_t blockRecordHandle,
                               bool ownerless = false) {
        rawBlockEntityOwner = blockRecordHandle;
        expectedBlockEntityOwner =
            ownerless ? DRW::NoHandle : blockRecordHandle;
        ownerlessSpaceWalk = ownerless;
        normalizeEntitySpaceFromCurrentBlock(entity);
        rawBlockEntityOwner = DRW::NoHandle;
        expectedBlockEntityOwner = DRW::NoHandle;
        ownerlessSpaceWalk = false;
    }

    void inheritSpaceForTest(DRW_Entity &child,
                             const DRW_Entity &parentEntity) {
        inheritCompoundEntitySpace(child, parentEntity);
    }

    void setPrototypeSectionData(std::vector<std::uint8_t> data) {
        m_prototypeSectionData = std::move(data);
        dwgSectionInfo section;
        section.Id = 1;
        section.size = m_prototypeSectionData.size();
        section.compressed = 1u;
        sections[secEnum::PROTOTYPE] = std::move(section);
    }

    bool replayOwnedUnsupportedObjectTwice(DRW_UnsupportedObject &&value,
                                           DRW_Interface &target,
                                           bool& firstDelivered) {
        DwgBlockJournalOutput output(*this);
        output.appendUnsupportedObject(std::move(value));
        firstDelivered = output.replay(target);
        return output.replay(target);
    }

    bool replayProxySubentityMarkerSequence(
        std::uint32_t sourceHostHandle,
        const std::vector<std::uint32_t>& markers, DRW_Interface& target) {
        DwgBlockJournalOutput output(*this);
        for (const std::uint32_t marker : markers) {
            if (!output.appendProxySubentityMarker(sourceHostHandle, marker))
                return false;
        }
        return output.replay(target);
    }

    bool captureDataStorageSection() {
        return captureRawDwgDataSections();
    }

    std::size_t rawDataStorageSections() const {
        return m_rawDwgSections.size();
    }

    std::size_t parsedDataStorageRecords() const {
        return m_dataStorageSections.empty()
            ? 0u : m_dataStorageSections.front().records.size();
    }

    const DRW_DataStorageRecord* parsedDataStorageRecord(
        std::uint64_t handle) const {
        if (m_dataStorageSections.empty())
            return nullptr;
        const auto& records = m_dataStorageSections.front().records;
        const auto found = std::find_if(
            records.begin(), records.end(), [handle](const auto& record) {
                return record.handle == handle;
            });
        return found == records.end() ? nullptr : &*found;
    }

    bool rawDataStorageSectionEquals(
        const std::vector<std::uint8_t>& expected) const {
        return m_rawDwgSections.size() == 1u
            && m_rawDwgSections.front().m_data == expected;
    }

    void finalizeDataStorage() { finalizeDataStorageLinks(); }
    bool readBlocks(std::vector<std::uint8_t>& bytes, DRW_Interface& sink) {
        dwgBuffer input(bytes.data(), bytes.size(), &decoder);
        return dwgReader::readDwgBlocks(sink, &input);
    }
    bool readEntities(DRW_Interface& sink) {
        return dwgReader::readDwgEntities(
            sink, fileBuf.get(), DwgIntegrityAddressSpace::PhysicalFile);
    }
    const std::vector<DwgEntityFailureDiagnostic>& entityFailures() const {
        return m_entityFailureDiagnostics;
    }
    const std::vector<DwgIntegrityDiagnostic>& integrityDiagnostics() const {
        return m_integrityDiagnostics;
    }
    std::size_t entityParseFailures() const { return m_entityParseFailures; }
    std::uint64_t orphanedEntityRejections() const {
        return m_orphanedEntityRejections;
    }
    bool entitySweepContained() const {
        return entitySweepFailureContained();
    }
    std::size_t dataStorageLinkFailures() const {
        return m_dataStorageLinkFailures;
    }
    std::size_t dataStorageOrphans() const {
        return m_dataStorageOrphanRecords;
    }

protected:
    bool parseDataPage(const dwgSectionInfo& section,
                       std::unique_ptr<std::uint8_t[]>& sectionData,
                       std::uint64_t& sectionSize) override {
        if (section.size != m_prototypeSectionData.size())
            return false;
        sectionSize = section.size;
        sectionData.reset(new std::uint8_t[
            static_cast<std::size_t>(sectionSize)]);
        std::copy(m_prototypeSectionData.begin(),
                  m_prototypeSectionData.end(), sectionData.get());
        return true;
    }

private:
    std::vector<std::uint8_t> m_prototypeSectionData;
};

template <typename ReaderBase>
class ProxyEntityDispatchReader final : public ReaderBase {
public:
    ProxyEntityDispatchReader(std::vector<std::uint8_t>& bytes, dwgRW* parent,
                              DRW::Version sourceVersion)
        : ReaderBase(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()),
                     parent) {
        this->version = sourceVersion;
        this->decoder.setVersion(sourceVersion, false);
    }

    bool readFrame(std::vector<std::uint8_t>& bytes, std::uint32_t type,
                   std::uint32_t handle, std::uint32_t offset,
                   DRW_Interface& sink, bool* frameFailure = nullptr) {
        dwgBuffer input(bytes.data(), bytes.size(), &this->decoder);
        objHandle object(type, handle, offset);
        return this->readDwgEntity(&input, object, sink, frameFailure);
    }
    std::size_t incompleteEntities() const { return this->m_entityParseFailures; }
    bool journalFrame(std::vector<std::uint8_t>& bytes, std::uint32_t type,
                      std::uint32_t handle, std::uint32_t offset,
                      DRW_Interface& sink, bool replay, bool coverage,
                      bool replayPublicationTwice = false) {
        if (coverage) {
            this->m_dwgSourceFrameIndexes.clear();
            this->m_dwgSourceFrameLedger.clear();
            DRW_DwgFrameCoverageEntry entry;
            entry.m_handle = handle; entry.m_sourceOffset = offset;
            entry.m_sourceMapOrdinal = 0u;
            entry.m_sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
            this->m_dwgSourceFrameIndexes.emplace(handle, 0u);
            this->m_dwgSourceFrameLedger.push_back(entry);
            this->m_dwgFrameCoverageStatus = DRW_DwgFrameCoverageStatus::InProgress;
        }
        dwgBuffer input(bytes.data(), bytes.size(), &this->decoder);
        objHandle object(type, handle, offset, 0u);
        object.sourceOffsetSpace = DRW_DwgFrameOffsetSpace::DecodedBuffer;
        typename ReaderBase::DwgBlockJournalOutput journal(*this);
        if (!this->readDwgEntityWithOutput(&input, object, sink, journal)) return false;
        if (!replay) return true;
        try {
            if (!journal.replay(sink)) return false;
            return !replayPublicationTwice
                || (journal.size() != 0u && journal.replayEvent(
                    journal.size() - 1u, sink, nullptr, nullptr));
        } catch (...) { return false; }
    }
};

class ModelerDispatchSink : public dx_iface {
public:
    struct OwnedSolid {
        std::uint32_t walkOwner;
        DRW_ModelerGeometry entity;
    };
    struct OwnedInsert {
        std::uint32_t walkOwner;
        DRW_Insert entity;
    };

    ModelerDispatchSink() {
        cData = &data;
        currentBlock = data.mBlock;
    }

    void addModelerGeometry(const DRW_ModelerGeometry& value) override {
        modeler.push_back({activeWalkOwner, value});
    }

    void addModelerGeometry(DRW_ModelerGeometry&& value) override {
        ++modelerMoveCallbacks;
        modeler.push_back({activeWalkOwner, std::move(value)});
    }

    void addInsert(const DRW_Insert& value) override {
        inserts.push_back({activeWalkOwner, value});
    }

    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        if (value.m_isEntity) {
            rawEntityFrameMatchesExpected = expectedRawEntityFrame != nullptr
                && value.m_rawBytes.data() == expectedRawEntityFrame
                && value.m_rawBytes.size() == expectedRawEntityFrameSize;
            rawEntityCallbacks.push_back(value);
            return;
        }
        dx_iface::addUnsupportedObject(value);
    }

    dx_data data;
    std::uint32_t activeWalkOwner{DRW::NoHandle};
    std::vector<OwnedSolid> modeler;
    std::vector<OwnedInsert> inserts;
    std::vector<DRW_UnsupportedObject> rawEntityCallbacks;
    std::size_t modelerMoveCallbacks{0};
    const std::uint8_t* expectedRawEntityFrame{nullptr};
    std::size_t expectedRawEntityFrameSize{0};
    bool rawEntityFrameMatchesExpected{false};
};

class AcDsOrderDispatchSink final : public ModelerDispatchSink {
public:
    void addLine(const DRW_Line& value) override { lines.push_back(value); }
    std::vector<DRW_Line> lines;
};

class ModelerTailDispatchSink final : public ModelerDispatchSink {
public:
    void addLine(const DRW_Line& value) override {
        if (throwLine) throw std::runtime_error("line callback");
        lines.push_back(value);
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        if (throwRaw) throw std::runtime_error("raw callback");
        if (legacyNoop) return DRW_Interface::addUnsupportedObject(value);
        ModelerDispatchSink::addUnsupportedObject(value);
    }
    void addDwgFramePublication(const DRW_DwgFramePublication& value) override {
        if (throwPublication) throw std::runtime_error("publication callback");
        publications.push_back(value);
    }
    bool throwRaw = false;
    bool throwPublication = false;
    bool legacyNoop = false;
    bool throwLine = false;
    std::vector<DRW_Line> lines;
    std::vector<DRW_DwgFramePublication> publications;
};

class ModelerHistoryDirectProbe final : public DRW_ModelerGeometry {
public:
    ModelerHistoryDirectProbe() : DRW_ModelerGeometry(DRW::E3DSOLID) {}
    using DRW_ModelerGeometry::parseDwg;
};

class RawObjectRecordingSink : public dx_iface {
public:
    RawObjectRecordingSink() {
        cData = &data;
        currentBlock = data.mBlock;
    }

    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        rawObjects.push_back(value);
        dx_iface::addUnsupportedObject(value);
    }

    dx_data data;
    std::vector<DRW_UnsupportedObject> rawObjects;
};

class AssociativeObjectRecordingSink final : public RawObjectRecordingSink {
public:
    void addAssociativeObject(const DRW_AssociativeObject& value) override {
        associativeObjects.push_back(value);
        dx_iface::addAssociativeObject(value);
    }

    std::vector<DRW_AssociativeObject> associativeObjects;
};

class LayoutChainDispatchSink final : public ModelerDispatchSink {
public:
    struct LineMembership {
        std::string layoutName;
        std::uint32_t layoutHandle;
        std::uint32_t blockRecordHandle;
        std::uint32_t entityHandle;
        std::uint32_t entityOwnerHandle;
        DRW::Space space;
    };

    void beginLayout(const std::string& name, std::uint32_t layout,
                     std::uint32_t blockRecord) {
        activeLayoutName = name;
        activeLayoutHandle = layout;
        activeBlockRecordHandle = blockRecord;
        activeWalkOwner = blockRecord;
    }

    void addBlockRecord(const DRW_Block_Record& value) override {
        activeLayoutName = value.name;
        activeLayoutHandle = value.layoutHandle;
        activeBlockRecordHandle = value.handle;
        activeWalkOwner = value.handle;
        blockRecords.push_back(value.handle);
        ModelerDispatchSink::addBlockRecord(value);
    }

    void addBlock(const DRW_Block& value) override {
        blocks.push_back(value.name);
        ModelerDispatchSink::addBlock(value);
    }

    void addBlockEnd(const DRW_Block& value) override {
        blockEnds.push_back(value);
        dx_iface::addBlockEnd(value);
    }

    void endBlock() override {
        ++endBlocks;
        ModelerDispatchSink::endBlock();
    }

    void addLine(const DRW_Line& value) override {
        lines.push_back({activeLayoutName, activeLayoutHandle,
                         activeBlockRecordHandle, value.handle,
                         value.parentHandle, value.space});
        dx_iface::addLine(value);
    }

    std::string activeLayoutName;
    std::uint32_t activeLayoutHandle{DRW::NoHandle};
    std::uint32_t activeBlockRecordHandle{DRW::NoHandle};
    std::vector<LineMembership> lines;
    std::vector<std::uint32_t> blockRecords;
    std::vector<std::string> blocks;
    std::vector<DRW_Block> blockEnds;
    std::size_t endBlocks{0};
};

class MoveAwareUnsupportedObjectSink final : public ModelerDispatchSink {
public:
    void addUnsupportedObject(DRW_UnsupportedObject&& value) override {
        rawEntityFrameMatchesExpected = expectedRawEntityFrame != nullptr
            && value.m_rawBytes.data() == expectedRawEntityFrame
            && value.m_rawBytes.size() == expectedRawEntityFrameSize;
        rawEntityMoveCallbacks.push_back(std::move(value));
    }

    std::vector<DRW_UnsupportedObject> rawEntityMoveCallbacks;
};

class BlockPreflightSink final : public ModelerDispatchSink {
public:
    void addBlockRecord(const DRW_Block_Record& value) override {
        blockRecords.push_back(value.handle);
        dx_iface::addBlockRecord(value);
    }
    void addBlock(const DRW_Block& value) override {
        blocks.push_back(value.name);
        dx_iface::addBlock(value);
    }
    void addBlockEnd(const DRW_Block& value) override {
        blockEnds.push_back(value);
        dx_iface::addBlockEnd(value);
    }
    void endBlock() override {
        ++endBlocks;
        dx_iface::endBlock();
    }
    void addLine(const DRW_Line& value) override {
        lines.push_back(value.handle);
        dx_iface::addLine(value);
    }

    std::vector<std::uint32_t> blockRecords;
    std::vector<std::string> blocks;
    std::vector<DRW_Block> blockEnds;
    std::vector<std::uint32_t> lines;
    std::size_t endBlocks{0};
};

class ProxyEntityDispatchSink final : public dx_iface {
public:
    void addProxyEntity(const DRW_ProxyEntity& value) override {
        proxies.push_back(value);
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        if (value.m_isEntity)
            rawEntities.push_back(value);
    }
    void addLine(const DRW_Line& value) override { lines.push_back(value); }

    std::vector<DRW_ProxyEntity> proxies;
    std::vector<DRW_UnsupportedObject> rawEntities;
    std::vector<DRW_Line> lines;
};

template <typename WriterBase, typename ReaderBase>
void testProxyEntityReservedBitLongs(TestContext& t, DRW::Version version,
                                     int fieldCount) {
    DRW_Header header;
    for (int field = 1; field <= fieldCount; ++field) {
        std::ofstream output;
        ProxyEntityDispatchFrameWriter<WriterBase> malformed(&output, &header);
        ProxyEntityDispatchFrameWriter<WriterBase> valid(&output, &header);
        const std::vector<std::uint8_t> payload{0xA0u};
        const bool encoded = malformed.encodeProxyEntity(
                0x940u, 0x400u, payload, 3u, {}, {}, false, field)
            && valid.encodeProxyEntity(0x940u, 0x400u, payload, 3u, {}, {});
        t.expect(encoded, "proxy reserved-selector and retry frames encode");
        if (!encoded)
            continue;
        std::vector<std::uint8_t> invalidBytes = malformed.buffer();
        std::vector<std::uint8_t> validBytes = valid.buffer();
        dwgRW parent("");
        ProxyEntityDispatchReader<ReaderBase> reader(invalidBytes, &parent,
                                                      version);
        ProxyEntityDispatchSink sink;
        const bool rejected = !reader.readFrame(
            invalidBytes, DRW_ProxyEntity::kDwgType, 0x940u, 0u, sink);
        t.expect(rejected && sink.proxies.empty() && sink.rawEntities.empty(),
                 "reserved proxy BL selector rejects before callbacks");
        const bool retried = reader.readFrame(
            validBytes, DRW_ProxyEntity::kDwgType, 0x940u, 0u, sink);
        t.expect(retried && sink.proxies.size() == 1u
                     && sink.rawEntities.size() == 1u
                     && sink.proxies.front().m_proxyClassId == 0x1234,
                 "corrected proxy BL frame succeeds on the same reader");
    }
    for (int value : {0, 37}) {
        std::ofstream output;
        ProxyEntityDispatchFrameWriter<WriterBase> writer(&output, &header);
        const bool encoded = writer.encodeProxyEntity(
            0x941u, 0x400u, {0xA0u}, 3u, {}, {}, false, 0, value);
        t.expect(encoded, "proxy short-form BL frame encodes");
        if (!encoded)
            continue;
        std::vector<std::uint8_t> bytes = writer.buffer();
        dwgRW parent("");
        ProxyEntityDispatchReader<ReaderBase> reader(bytes, &parent, version);
        ProxyEntityDispatchSink sink;
        const bool read = reader.readFrame(
            bytes, DRW_ProxyEntity::kDwgType, 0x941u, 0u, sink);
        const std::uint32_t expectedFormat = version >= DRW::AC1032
            ? static_cast<std::uint32_t>(value | (value << 16))
            : static_cast<std::uint32_t>(value);
        t.expect(read && sink.proxies.size() == 1u
                     && sink.rawEntities.size() == 1u
                     && sink.proxies.front().m_hasProxyClassId
                     && sink.proxies.front().m_proxyClassId == value
                     && sink.proxies.front().m_hasProxyDrawingFormat
                     && sink.proxies.front().m_proxyDrawingFormat
                         == expectedFormat,
                 "valid zero and one-byte proxy BL fields retain their values");
    }
}

void testProxyEntityDispatch(TestContext& t) {
    testProxyEntityReservedBitLongs<dwgWriter24, dwgReader24>(
        t, DRW::AC1024, 2);
    testProxyEntityReservedBitLongs<dwgWriter32, dwgReader32>(
        t, DRW::AC1032, 3);
    constexpr std::uint32_t ownerHandle = 0x400u;
    constexpr std::uint32_t absentGraphicsHandle = 0x900u;
    constexpr std::uint32_t presentGraphicsHandle = 0x901u;
    constexpr std::uint32_t sentinelHandle = 0x910u;
    constexpr std::uint32_t firstObjectId = 0xA00u;
    constexpr std::uint32_t secondObjectId = 0xA01u;
    const std::vector<std::pair<std::uint8_t, std::uint32_t>> objectIds{
        {5u, firstObjectId}, {2u, secondObjectId}};
    const std::vector<std::uint8_t> noGraphics;
    const std::vector<std::uint8_t> graphics{0x11u, 0x22u, 0x33u};
    const std::vector<std::uint8_t> firstPayload{0xB0u};
    const std::vector<std::uint8_t> secondPayload{0xC0u};

    std::ofstream output;
    DRW_Header header;
    ProxyEntityDispatchFrameWriter<dwgWriter24> writer(&output, &header);
    const bool generated = writer.encodeProxyEntity(
            absentGraphicsHandle, ownerHandle, firstPayload, 5u, noGraphics,
            objectIds)
        && writer.encodeProxyEntity(presentGraphicsHandle, ownerHandle,
                                    secondPayload, 3u, graphics, objectIds)
        && writer.encodeLine(sentinelHandle, ownerHandle);
    t.expect(generated,
             "in-memory AC1024 writer frames proxy payloads and a following LINE");
    if (!generated)
        return;

    std::vector<std::uint8_t> bytes = writer.buffer();
    const auto offsetFor = [&writer](std::uint32_t handle) {
        const auto found = std::find_if(
            writer.objectOffsets().begin(), writer.objectOffsets().end(),
            [handle](const auto& entry) { return entry.first == handle; });
        return found == writer.objectOffsets().end() ? 0u : found->second;
    };
    const std::uint32_t absentOffset = offsetFor(absentGraphicsHandle);
    const std::uint32_t presentOffset = offsetFor(presentGraphicsHandle);
    const std::uint32_t sentinelOffset = offsetFor(sentinelHandle);
    t.expect(!bytes.empty() && absentOffset == 0u && presentOffset > absentOffset
                 && sentinelOffset > presentOffset,
             "generated AC1024 proxy frames precede the LINE sentinel");

    dwgRW parent("");
    ProxyEntityDispatchReader<dwgReader24> reader(
        bytes, &parent, DRW::AC1024);
    ProxyEntityDispatchSink sink;
    const bool absentRead = reader.readFrame(
        bytes, DRW_ProxyEntity::kDwgType, absentGraphicsHandle, absentOffset,
        sink);
    const bool presentRead = reader.readFrame(
        bytes, DRW_ProxyEntity::kDwgType, presentGraphicsHandle, presentOffset,
        sink);
    const bool sentinelRead = reader.readFrame(
        bytes, 19u, sentinelHandle, sentinelOffset, sink);
    t.expect(absentRead && presentRead && sentinelRead,
             "AC1024 proxy entity dispatch preserves following LINE alignment");

    const bool callbacksMatch = sink.proxies.size() == 2u
        && sink.rawEntities.size() == 2u && sink.lines.size() == 1u;
    t.expect(callbacksMatch,
             "AC1024 dispatch emits two typed/raw proxies and one sentinel LINE");
    if (callbacksMatch) {
        const DRW_ProxyEntity& absent = sink.proxies[0];
        const DRW_ProxyEntity& present = sink.proxies[1];
        const bool metadataMatches = absent.handle == absentGraphicsHandle
            && absent.m_hasProxyCarrierId
            && absent.m_proxyCarrierId == DRW_ProxyEntity::kDwgType
            && absent.m_hasProxyClassId && absent.m_proxyClassId == 0x1234
            && absent.m_proxySubclass == "AcDbProxyEntity"
            && absent.m_hasProxyDrawingFormat
            && absent.m_proxyDrawingFormat == 0x00102401u
            && absent.m_hasFromDxf && !absent.m_fromDxf;
        const bool payloadSizeFlagsMatch = absent.m_hasEntityDataBitSize
            && present.m_hasEntityDataBitSize;
        const bool payloadBitCountsMatch = absent.m_entityDataBitSize == 5u
            && present.m_entityDataBitSize == 3u;
        const bool payloadBytesMatch = absent.m_entityData.size() == 1u
            && absent.m_entityData[0] == 0xB0u
            && present.m_entityData.size() == 1u
            && present.m_entityData[0] == 0xC0u;
        bool referencesMatch = true;
        for (const DRW_ProxyEntity* proxy : {&absent, &present}) {
            referencesMatch = referencesMatch
                && proxy->m_objectIdRefs.size() == objectIds.size()
                && proxy->m_objectIdRefs[0].m_handleCode == 5u
                && proxy->m_objectIdRefs[0].m_dxfCode == 340
                && proxy->m_objectIdRefs[0].m_handle == firstObjectId
                && proxy->m_objectIdRefs[0].m_rawHandle == firstObjectId
                && proxy->m_objectIdRefs[1].m_handleCode == 2u
                && proxy->m_objectIdRefs[1].m_dxfCode == 350
                && proxy->m_objectIdRefs[1].m_handle == secondObjectId
                && proxy->m_objectIdRefs[1].m_rawHandle == secondObjectId;
        }
        const bool graphicsMatch = !absent.m_hasProxyGraphicsByteSize
            && absent.proxyGraphics.empty()
            && present.handle == presentGraphicsHandle
            && present.m_hasProxyGraphicsByteSize
            && present.m_proxyGraphicsByteSize == graphics.size()
            && present.proxyGraphics.size() == graphics.size()
            && std::equal(present.proxyGraphics.begin(),
                          present.proxyGraphics.end(), graphics.begin(),
                          [](char actual, std::uint8_t expected) {
                              return static_cast<std::uint8_t>(actual)
                                  == expected;
                          });
        const bool rawAndSentinelMatch =
            sink.rawEntities[0].m_handle == absentGraphicsHandle
            && sink.rawEntities[0].m_recordName == "ACAD_PROXY_ENTITY"
            && sink.rawEntities[0].m_className == "AcDbProxyEntity"
            && sink.rawEntities[0].m_rawBytes.size() > 0u
            && sink.rawEntities[1].m_handle == presentGraphicsHandle
            && sink.rawEntities[1].m_recordName == "ACAD_PROXY_ENTITY"
            && sink.lines[0].handle == sentinelHandle
            && sink.lines[0].basePoint.x == 17.0
            && sink.lines[0].secPoint.y == 59.0;
        t.expect(metadataMatches,
                 "AC1024 proxy metadata maps the DWG class ID and carrier correctly");
        t.expect(payloadSizeFlagsMatch,
                 "AC1024 proxy marks entity-data bit-size presence");
        t.expect(payloadBitCountsMatch,
                 "AC1024 proxy preserves non-byte-aligned entity-data bit counts");
        t.expect(payloadBytesMatch,
                 "AC1024 proxy preserves entity-data bits packed in wire order");
        t.expect(referencesMatch,
                 "AC1024 proxy preserves typed object IDs in wire order");
        t.expect(graphicsMatch,
                 "AC1024 proxy graphics byte presence, count, and bytes are independent");
        t.expect(rawAndSentinelMatch,
                 "AC1024 proxy publishes raw fallback and leaves following LINE intact");
    }

    std::ofstream r2018Output;
    ProxyEntityDispatchFrameWriter<dwgWriter32> r2018Writer(
        &r2018Output, &header);
    const bool r2018Generated = r2018Writer.encodeProxyEntity(
            0x930u, ownerHandle, std::vector<std::uint8_t>{0xA0u}, 7u,
            noGraphics, {})
        && r2018Writer.encodeLine(0x931u, ownerHandle);
    t.expect(r2018Generated,
             "in-memory AC1032 writer frames an R2018 proxy and LINE sentinel");
    if (r2018Generated) {
        std::vector<std::uint8_t> r2018Bytes = r2018Writer.buffer();
        const auto r2018OffsetFor = [&r2018Writer](std::uint32_t handle) {
            const auto found = std::find_if(
                r2018Writer.objectOffsets().begin(),
                r2018Writer.objectOffsets().end(),
                [handle](const auto& entry) { return entry.first == handle; });
            return found == r2018Writer.objectOffsets().end()
                ? 0u : found->second;
        };
        const std::uint32_t proxyOffset = r2018OffsetFor(0x930u);
        const std::uint32_t lineOffset = r2018OffsetFor(0x931u);
        dwgRW r2018Parent("");
        ProxyEntityDispatchReader<dwgReader32> r2018Reader(
            r2018Bytes, &r2018Parent, DRW::AC1032);
        ProxyEntityDispatchSink r2018Sink;
        const bool proxyRead = r2018Reader.readFrame(
            r2018Bytes, DRW_ProxyEntity::kDwgType, 0x930u, proxyOffset,
            r2018Sink);
        const bool lineRead = r2018Reader.readFrame(
            r2018Bytes, 19u, 0x931u, lineOffset, r2018Sink);
        const bool r2018CallbacksMatch = proxyRead && lineRead
            && r2018Sink.proxies.size() == 1u
            && r2018Sink.rawEntities.size() == 1u
            && r2018Sink.lines.size() == 1u;
        t.expect(r2018CallbacksMatch,
                 "AC1032 proxy dispatch preserves following LINE alignment");
        if (r2018CallbacksMatch) {
            const DRW_ProxyEntity& proxy = r2018Sink.proxies.front();
            const bool r2018MetadataMatches = proxy.m_hasProxyClassId
                && proxy.m_proxyClassId == 0x1234
                && proxy.m_proxySubclass == "AcDbProxyEntity"
                && proxy.m_hasProxyDrawingFormat
                && proxy.m_proxyDwgVersion == 0x1122u
                && proxy.m_proxyMaintenanceVersion == 0x3344u
                && proxy.m_proxyDrawingFormat == 0x33441122u
                && proxy.m_hasFromDxf && !proxy.m_fromDxf;
            const bool r2018PayloadMatches = proxy.m_hasEntityDataBitSize
                && proxy.m_entityDataBitSize == 7u
                && proxy.m_entityData.size() == 1u
                && proxy.m_entityData.front() == 0xA0u;
            const bool r2018SentinelMatches =
                r2018Sink.lines.front().handle == 0x931u
                && r2018Sink.lines.front().secPoint.y == 59.0;
            t.expect(r2018MetadataMatches,
                     "AC1032 proxy maps separate DWG and maintenance versions");
            t.expect(r2018PayloadMatches,
                     "AC1032 proxy preserves non-byte-aligned entity data");
            t.expect(r2018SentinelMatches,
                     "AC1032 proxy leaves the following LINE intact");
        }
    }

    std::ofstream malformedOutput;
    ProxyEntityDispatchFrameWriter<dwgWriter24> malformedWriter(
        &malformedOutput, &header);
    const bool malformedGenerated = malformedWriter.encodeProxyEntity(
        0x920u, ownerHandle, firstPayload, 5u, noGraphics, {}, true);
    t.expect(malformedGenerated,
             "in-memory AC1024 writer frames a bounded malformed proxy-ID stream");
    if (!malformedGenerated)
        return;
    std::vector<std::uint8_t> malformedBytes = malformedWriter.buffer();
    const std::uint32_t malformedOffset = malformedWriter.objectOffsets()[0].second;
    dwgRW malformedParent("");
    ProxyEntityDispatchReader<dwgReader24> malformedReader(
        malformedBytes, &malformedParent, DRW::AC1024);
    ProxyEntityDispatchSink malformedSink;
    t.expect(!malformedReader.readFrame(
                 malformedBytes, DRW_ProxyEntity::kDwgType, 0x920u,
                 malformedOffset, malformedSink)
                 && malformedSink.proxies.empty()
                 && malformedSink.rawEntities.empty(),
             "truncated typed object-ID payload fails before typed or raw callback");

    std::vector<std::uint8_t> truncatedBytes = malformedWriter.buffer();
    truncatedBytes.pop_back(); // remove one byte from the bounded frame/CRC
    dwgRW truncatedParent("");
    ProxyEntityDispatchReader<dwgReader24> truncatedReader(
        truncatedBytes, &truncatedParent, DRW::AC1024);
    ProxyEntityDispatchSink truncatedSink;
    t.expect(!truncatedReader.readFrame(
                 truncatedBytes, DRW_ProxyEntity::kDwgType, 0x920u, 0u,
                 truncatedSink)
                 && truncatedSink.proxies.empty()
                 && truncatedSink.rawEntities.empty(),
             "truncated proxy object frame fails without partial callbacks");
}

template <typename WriterBase>
void verifySerializedViewportObjectFrame(
    TestContext& t, const ViewportObjectFrameWriter<WriterBase>& writer,
    DRW::Version version, std::uint32_t handle, std::uint32_t ownerHandle,
    const std::string& label) {
    const std::vector<std::uint8_t>& bytes = writer.buffer();
    DRW::DwgObjectFrameReceipt receipt;
    const bool hasReceipt = writer.getLastDwgObjectFrame(receipt);
    const auto& objectMap = writer.objectOffsets();
    const bool mapMatches = objectMap.size() == 1u
        && objectMap.front().first == handle
        && objectMap.front().second == 0u;
    const bool receiptMatches = hasReceipt && receipt.valid
        && receipt.generation != 0u && receipt.objectHandle == handle
        && receipt.version == version && receipt.classNumber == 34u
        && !receipt.occurrences.empty();
    t.expect(mapMatches && receiptMatches && !bytes.empty(),
             label + ": writer commits one type-34 frame and its object-map offset");
    if (!mapMatches || !receiptMatches || bytes.empty())
        return;

    const std::uint64_t frameStart = objectMap.front().second;
    dwgBuffer framePrefix(bytes.data() + frameStart, bytes.size() - frameStart);
    const std::int32_t bodyLengthSigned = framePrefix.getModularShort();
    const std::uint64_t prefixAfterSize = framePrefix.getPosition();
    const bool modern = version >= DRW::AC1024;
    const std::uint64_t handleBitCount = modern
        ? framePrefix.getUModularChar() : 0u;
    const std::uint64_t prefixBytes = framePrefix.getPosition();
    const bool prefixGood = framePrefix.isGood() && bodyLengthSigned > 0
        && prefixAfterSize > 0u && prefixBytes >= prefixAfterSize;
    if (!prefixGood) {
        t.expect(false, label + ": raw frame has a readable size prefix");
        return;
    }

    const std::uint64_t bodyLength =
        static_cast<std::uint64_t>(bodyLengthSigned);
    const std::uint64_t handleBytes = modern ? handleBitCount / 8u : 0u;
    const bool handleSizeValid = !modern
        || (handleBitCount != 0u && (handleBitCount & 7u) == 0u
            && handleBytes < bodyLength);
    const std::uint64_t dataBytes = modern
        ? bodyLength - handleBytes : bodyLength;
    const std::uint64_t bodyStart = frameStart + prefixBytes;
    const std::uint64_t crcOffset = bodyStart + bodyLength;
    const std::uint64_t frameEnd = crcOffset + 2u;
    const bool frameBoundsValid = handleSizeValid
        && frameEnd == bytes.size() && bodyStart <= crcOffset
        && crcOffset <= bytes.size();
    t.expect(frameBoundsValid,
             label + ": modular prefix and R2010+ handle-bit count bound the physical frame");
    if (!frameBoundsValid)
        return;

    dwgBuffer objectBody(bytes.data() + bodyStart, dataBytes);
    const std::uint16_t objectType = objectBody.getObjType(version);
    std::uint32_t legacyDataBitCount = 0u;
    bool legacySizeGood = true;
    if (!modern) {
        legacyDataBitCount = objectBody.getRawLong32();
        legacySizeGood = objectBody.isGood()
            && legacyDataBitCount <= bodyLength * 8u;
    }
    const bool typeAndReceiptLayout = objectBody.isGood()
        && objectType == 34u && legacySizeGood
        && (modern
                ? receipt.dataBitSize == dataBytes * 8u
                    && receipt.handleBitSize == handleBitCount
                : receipt.handleBitSize == 0u
                    && receipt.dataBitSize == bodyLength * 8u);
    t.expect(typeAndReceiptLayout,
             label + ": raw object type and receipt agree with the versioned segment boundary");
    if (!typeAndReceiptLayout)
        return;

    dwgBuffer storedCrcReader(bytes.data() + crcOffset, 2u);
    const std::uint16_t storedCrc = storedCrcReader.getRawShort16();
    dwgBufferW crcInput;
    crcInput.putBytes(bytes.data() + frameStart,
                      static_cast<std::size_t>(crcOffset - frameStart));
    const std::uint16_t computedCrc =
        crcInput.crc16(0xC0C1u, 0u, crcInput.size());
    const bool crcMatches = storedCrcReader.isGood() && crcInput.isGood()
        && storedCrc == computedCrc;
    t.expect(crcMatches,
             label + ": stored CRC covers the raw size prefix and complete object body");

    bool allTokensMatchBytes = true;
    bool segmentLayoutMatches = true;
    bool legacyHandleTailStartsAtDataBoundary = true;
    std::size_t ownerTokenCount = 0u;
    std::size_t handleStreamTokenCount = 0u;
    for (const DRW::DwgObjectHandleOccurrence& occurrence
         : receipt.occurrences) {
        const bool isHandleStream =
            occurrence.stream == DRW::DwgObjectHandleStream::Handles;
        const bool shouldBeHandleSegment = modern && isHandleStream;
        segmentLayoutMatches = segmentLayoutMatches
            && (occurrence.serializedSegment
                == (shouldBeHandleSegment
                        ? DRW::DwgObjectSerializedSegment::Handles
                        : DRW::DwgObjectSerializedSegment::Data));
        if (isHandleStream) {
            ++handleStreamTokenCount;
            if (!modern) {
                legacyHandleTailStartsAtDataBoundary =
                    legacyHandleTailStartsAtDataBoundary
                    && occurrence.token.startBit >= legacyDataBitCount;
            }
        }

        if (isHandleStream && occurrence.token.code == 4u
            && occurrence.token.reference == ownerHandle)
            ++ownerTokenCount;

        const std::uint64_t segmentSizeBytes =
            occurrence.serializedSegment
                    == DRW::DwgObjectSerializedSegment::Handles
                ? handleBytes : dataBytes;
        const std::uint8_t* segmentData = bytes.data()
            + (occurrence.serializedSegment
                       == DRW::DwgObjectSerializedSegment::Handles
                   ? bodyStart + dataBytes : bodyStart);
        const bool tokenBoundsValid = occurrence.objectHandle == handle
            && occurrence.token.endBit >= occurrence.token.startBit
            && occurrence.token.endBit <= segmentSizeBytes * 8u
            && occurrence.token.startBit < segmentSizeBytes * 8u;
        if (!tokenBoundsValid) {
            allTokensMatchBytes = false;
            continue;
        }

        dwgBuffer tokenReader(segmentData, segmentSizeBytes);
        const bool cursorSet = tokenReader.setPosition(
            occurrence.token.startBit / 8u);
        tokenReader.setBitPos(static_cast<std::uint8_t>(
            occurrence.token.startBit & 7u));
        const dwgHandle decoded = cursorSet ? tokenReader.getHandle()
                                            : dwgHandle{};
        const std::uint64_t decodedEndBit = tokenReader.getPosition() * 8u
            + tokenReader.getBitPos();
        allTokensMatchBytes = allTokensMatchBytes && cursorSet
            && tokenReader.isGood()
            && decoded.code == occurrence.token.code
            && decoded.ref64 == occurrence.token.reference
            && decodedEndBit == occurrence.token.endBit;
    }

    const bool ownerAndSegmentMatch = segmentLayoutMatches
        && handleStreamTokenCount > 0u && ownerTokenCount == 1u
        && legacyHandleTailStartsAtDataBoundary;
    t.expect(ownerAndSegmentMatch,
             label + ": owner H-token is in the physical handle segment at the versioned boundary");
    t.expect(allTokensMatchBytes,
             label + ": every captured handle occurrence decodes from its serialized byte span");
}

void testViewportObjectFrameSerialization(TestContext& t) {
    constexpr std::uint32_t viewportHandle = 0x501u;
    constexpr std::uint32_t ownerHandle = 0x400u;
    DRW_Header header;

    std::ofstream legacyOutput;
    ViewportObjectFrameWriter<dwgWriter15> legacyWriter(
        &legacyOutput, &header);
    const bool legacyGenerated =
        legacyWriter.encodeViewport(viewportHandle, ownerHandle);
    t.expect(legacyGenerated,
             "generated AC1015 writer commits a type-34 VIEWPORT frame");
    if (legacyGenerated) {
        verifySerializedViewportObjectFrame(
            t, legacyWriter, DRW::AC1015, viewportHandle, ownerHandle,
            "AC1015 VIEWPORT");
    }

    std::ofstream modernOutput;
    ViewportObjectFrameWriter<dwgWriter24> modernWriter(
        &modernOutput, &header);
    const bool modernGenerated =
        modernWriter.encodeViewport(viewportHandle, ownerHandle);
    t.expect(modernGenerated,
             "generated AC1024 writer commits a type-34 VIEWPORT frame");
    if (modernGenerated) {
        verifySerializedViewportObjectFrame(
            t, modernWriter, DRW::AC1024, viewportHandle, ownerHandle,
            "AC1024 VIEWPORT");
    }
}
}
