namespace {
template<class T> struct LinkedCodec : T {
    using T::parseDwg;
    using T::encodeDwg;
};

void testSectionLinks(TestContext& t) {
    DRW_Header header;
    const auto check = [&](bool manager) {
        LinkedCodec<DRW_Section> item;
        item.m_kind = manager ? DRW_Section::Manager : DRW_Section::Settings;
        item.handle = manager ? 0xE700u : 0xE800u;
        item.parentHandle = 0xA601u;
        item.setDwgCommonObjectState(0, 0, false);
        if (manager) {
            item.m_sectionHandles = {0xE800u, 0u};
        } else {
            item.m_types.emplace_back();
            item.m_types.front().m_sourceHandles = {0x1Bu, 0u};
        }
        dwgBufferW body, strings, handles;
        dwgWriter32 writer(nullptr, &header);
        DRW::DwgObjectFrameReceipt frame;
        if (!item.encodeDwg(DRW::AC1032, &body, &strings, &handles)
            || !writer.writeSection(item) || !writer.getLastDwgObjectFrame(frame))
            return false;
        const auto& roles = frame.occurrences;
        const auto& standalone = handles.handleOccurrences();
        if (roles.size() != (manager ? 5u : 6u) || standalone.size() + 1 != roles.size()
            || roles[2].token.code != 3u || roles[2].token.reference
            || roles[3].token.reference != (manager ? 0xE800u : 0x1Bu)
            || standalone[1].code || standalone[2].code != 5u)
            return false;
        for (std::size_t i = 3; i < roles.size(); ++i)
            if (roles[i].token.code != 4u || (i > 3 && (roles[i].token.reference || standalone[i - 1].code)))
                return false;
        return true;
    };
    t.expect(check(true), "SECTION_MANAGER file and standalone references");
    t.expect(check(false), "SECTION_SETTINGS file and standalone references");

    // ODA R2018 resaves of local controls. The absent string bit follows
    // the last typed field immediately, with no zero length word.
    DRW_TextCodec codec;
    codec.setVersion(DRW::AC1032, false);
    const auto read = [&](DRW_Section::Kind kind, std::vector<std::uint8_t> bytes, std::uint32_t bits) {
        LinkedCodec<DRW_Section> item;
        item.m_kind = kind;
        const auto parse = [&](auto& data, std::uint32_t size, bool valid) {
            dwgBuffer input(data.data(), data.size(), &codec);
            return item.parseDwg(DRW::AC1032, &input, size) == valid && input.isGood() == valid
                && (valid || (!item.handle && item.m_sectionHandles.empty() && item.m_types.empty()));
        };
        auto shortTail = bytes;
        shortTail.pop_back();
        return parse(bytes, bits, true) && parse(bytes, bits - 1, false)
            && parse(shortTail, bits - 8, false) && parse(bytes, bits, true)
            && item.parentHandle == 0xA601u && !item.hasDwgRawData()
            && (kind == DRW_Section::Manager
                ? item.handle == 0xE700u && !item.m_isLive && item.m_sectionHandles == std::vector<std::uint32_t>{0xE800u}
                : item.handle == 0xE800u && item.m_currentType == 1 && item.m_types.empty());
    };
    t.expect(read(DRW_Section::Manager, {0x8a,0x41,0x40,0xb9,0xc0,0x2a,0x20,0x24,0x2a,0x60,0x14,0x2e,0x80,0}, 52),
             "SECTION_MANAGER native no-string boundary and retry");
    t.expect(read(DRW_Section::Settings, {0x8a,0x81,0x40,0xba,0,0x2a,0x40,0x62,0x15,0x30,0x08}, 27),
             "SECTION_SETTINGS native no-string boundary and retry");
}

void testOpaqueDwgRawStorage(TestContext& t) {
    const auto check = [&](auto& object) {
        const std::vector<std::uint8_t> initial{0xA5u, 0x58u};
        if (object.hasDwgRawData()
            || !object.setDwgRawData(initial, 13u, DRW::AC1027))
            return false;
        for (const auto version : {DRW::UNKNOWNV, DRW::AC1015, DRW::AC1018}) {
            if (object.setDwgRawData({0xFFu}, 8u, version)
                || object.dwgRawData() != initial
                || object.dwgRawDataBitSize() != 13u
                || object.dwgRawDataVersion() != DRW::AC1027
                || !object.hasDwgRawData())
                return false;
        }
        if (object.setDwgRawData({0xFFu}, 9u, DRW::AC1032)
            || object.dwgRawData() != initial
            || object.dwgRawDataBitSize() != 13u
            || object.dwgRawDataVersion() != DRW::AC1027)
            return false;
        return object.setDwgRawData({}, 0u, DRW::AC1021)
            && object.hasDwgRawData() && object.dwgRawData().empty()
            && object.dwgRawDataBitSize() == 0u
            && object.dwgRawDataVersion() == DRW::AC1021;
    };
    DRW_VxControl control;
    DRW_VxTableRecord record;
    DRW_Material material;
    DRW_RenderSettings render;
    DRW_Section section;
    t.expect(check(control) && check(record) && check(material)
                 && check(render) && check(section),
             "opaque DWG bodies validate and preserve prior state");
}

void testDeviceAndVxLinks(TestContext& t) {
    DRW_Header header;
    for (const bool missing : {false, true}) {
        const auto check = [&](auto& source, auto write, bool members) {
            source.handle = 0xA100u;
            source.parentHandle = 0xA200u;
            source.reactorHandles = {0xA300u};
            source.setDwgCommonObjectState(1, missing, false);
            dwgBufferW body, handles;
            dwgWriter32 writer(nullptr, &header);
            DRW::DwgObjectFrameReceipt receipt;
            if (!source.encodeDwg(DRW::AC1032, &body, nullptr, &handles)
                || !(writer.*write)(source) || !writer.getLastDwgObjectFrame(receipt))
                return false;
            const auto& standalone = handles.handleOccurrences();
            const auto& refs = receipt.occurrences;
            const auto first = missing ? 3u : 4u;
            return refs.size() == first + (members ? 2u : 0u) && standalone.size() + 1 == refs.size()
                && refs[1].token.code == 4u && refs[1].token.reference == source.parentHandle
                && refs[2].token.code == 4u && refs[2].token.reference == source.reactorHandles.front()
                && (missing || (refs[3].token.code == 3u && refs[3].token.reference == source.xDictHandle
                    && standalone[2].code == (source.xDictHandle ? 3u : 0u)
                    && standalone[2].reference == source.xDictHandle))
                && (!members || (refs[first].token.code == 2u && refs[first].token.reference == 0xEC00u
                    && refs.back().token.code == 2u && !refs.back().token.reference && !standalone.back().code));
        };
        DRW_TvDeviceProperties device;
        t.expect(check(device, &dwgWriter32::writeTvDeviceProperties, false), "TVDEVICEPROPERTIES extension role");
        DRW_VxControl control;
        control.recordHandles = {0xEC00u, 0u};
        dwgWriter24 other(nullptr, &header);
        t.expect(control.setDwgRawData({0xA5, 0x58}, 13u, DRW::AC1032)
            && !other.writeVxControl(control) && other.buffer().empty()
            && check(control, &dwgWriter32::writeVxControl, true), "VXCONTROL extension and member roles");
        DRW_VxTableRecord record;
        t.expect(record.setDwgRawData({0xBA, 0xC0}, 10u, DRW::AC1032)
            && !other.writeVxTableRecord(record) && other.buffer().empty()
            && check(record, &dwgWriter32::writeVxTableRecord, false),
            "VXTABLERECORD file and standalone extension roles");
        if (!missing) {
            record.xDictHandle = control.xDictHandle = 0xA400u;
            t.expect(check(record, &dwgWriter32::writeVxTableRecord, false)
                && check(control, &dwgWriter32::writeVxControl, true), "VX non-null extension owners");
        }
    }

    const auto verify = [&](dwgWriter15& writer, DRW::Version version) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        const bool modern = version > DRW::AC1018;
        const auto check = [&](auto source, auto write) {
            source.parentHandle = 0xA601u;
            source.reactorHandles = {0xA602u};
            source.setDwgCommonObjectState(1, 0, false);
            if (modern) {
                source.classVersion = 10;
                source.flags = 11;
                // The control has no strings. End its opaque tail on the byte
                // boundary before the footer, accounting for the R2013 DS bit.
                const auto bits = source.name.empty() && version <= DRW::AC1024 ? 11u : 10u;
                if (!source.setDwgRawData({0xBA, 0xC0}, bits, version)) return false;
            }
            const auto start = writer.buffer().size();
            if (!(writer.*write)(source)) return false;
            auto bytes = writer.buffer();
            dwgBuffer input(bytes.data(), bytes.size(), &codec);
            DwgObjectFrame frame;
            if (!frame.readAt(input, version, start)) return false;
            auto& body = frame.body();
            dwgBuffer prefix(body.data(), body.size(), &codec);
            (void)prefix.getObjType(version);
            const auto handles = version > DRW::AC1021 ? frame.objectDataBitSize() : prefix.getRawLong32();
            const auto slot = handles + 48u; // owner and reactor are each a two-byte reference
            if (slot + 8u > body.size() * 8u || !setBitPosition(prefix, slot)
                || prefix.getRawChar8() != 0x30u) return false;
            decltype(source) parsed;
            const auto read = [&](unsigned code, bool valid) {
                for (unsigned i = 0; i < 4; ++i)
                    setBit(body, slot + i, (code >> (3u - i)) & 1u);
                dwgBuffer data(body.data(), body.size(), &codec);
                if (parsed.parseDwg(version, &data, frame.handleStreamBitSize()) != valid
                    || data.isGood() != valid) return false;
                if (!valid) return !parsed.handle && !parsed.parentHandle && !parsed.xDictHandle
                    && parsed.reactorHandles.empty() && !parsed.hasDwgRawData() && parsed.name.empty();
                return parsed.handle == source.handle && parsed.parentHandle == source.parentHandle
                    && parsed.reactorHandles == source.reactorHandles && !parsed.xDictHandle
                    && parsed.classVersion == source.classVersion && parsed.flags == source.flags
                    && parsed.name == source.name && parsed.dwgRawData() == source.dwgRawData()
                    && parsed.dwgRawDataBitSize() == source.dwgRawDataBitSize()
                    && parsed.dwgRawDataVersion() == source.dwgRawDataVersion();
            };
            return read(3, true) && read(0, true) && read(4, false) && read(3, true);
        };
        LinkedCodec<DRW_VxControl> control;
        LinkedCodec<DRW_VxTableRecord> record;
        control.handle = 0xEB00u;
        record.handle = 0xEC00u;
        if (modern) record.name = "LOCAL_VX_RECORD";
        return check(control, &dwgWriter15::writeVxControl)
            && check(record, &dwgWriter15::writeVxTableRecord);
    };
    dwgWriter15 r2000(nullptr, &header);
    dwgWriter18 r2004(nullptr, &header);
    dwgWriter21 r2007(nullptr, &header);
    dwgWriter24 r2010(nullptr, &header);
    dwgWriter27 r2013(nullptr, &header);
    dwgWriter32 r2018(nullptr, &header);
    t.expect(verify(r2000, DRW::AC1015), "R2000 VX null roles and malformed retry");
    t.expect(verify(r2004, DRW::AC1018), "R2004 VX null roles and malformed retry");
    t.expect(verify(r2007, DRW::AC1021), "R2007 VX historical null and same-version payload");
    t.expect(verify(r2010, DRW::AC1024), "R2010 VX historical null and same-version payload");
    t.expect(verify(r2013, DRW::AC1027), "R2013 VX historical null and same-version payload");
    t.expect(verify(r2018, DRW::AC1032), "R2018 VX historical null and same-version payload");
}

void testPathAndIndexLinks(TestContext& t) {
    constexpr auto version = DRW::AC1032;
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    const auto check = [&](auto& source, auto write, std::vector<std::uint32_t> pointers, auto matches) {
        source.handle = 0xA100u;
        source.parentHandle = 0xA200u;
        source.reactorHandles = {0xA300u};
        source.setDwgCommonObjectState(1, 0, false);
        DRW_Header header;
        dwgWriter32 writer(nullptr, &header);
        DRW::DwgObjectFrameReceipt receipt;
        DwgObjectFrame frame;
        if (!(writer.*write)(source) || !writer.getLastDwgObjectFrame(receipt))
            return false;
        auto bytes = writer.buffer();
        dwgBuffer input(bytes.data(), bytes.size(), &codec);
        const auto& refs = receipt.occurrences;
        if (!frame.readAt(input, version, 0u) || refs.size() != 4u + pointers.size()
            || refs[1].token.reference != source.parentHandle
            || refs[2].token.reference != source.reactorHandles.front()
            || refs[3].token.code != 3u || refs[3].token.reference != 0u)
            return false;
        for (std::size_t i = 0; i < pointers.size(); ++i) {
            const auto& ref = refs[i + 4u];
            if (ref.stream != DRW::DwgObjectHandleStream::Handles
                || ref.token.code != 5u || ref.token.reference != pointers[i])
                return false;
        }
        std::decay_t<decltype(source)> parsed;
        const auto read = [&](auto& data, std::uint32_t bits, bool valid) {
            dwgBuffer payload(data.data(), data.size(), &codec);
            if (!valid)
                return !parsed.parseDwg(version, &payload, bits) && !payload.isGood()
                    && !parsed.handle && !parsed.parentHandle && parsed.reactorHandles.empty();
            return parsed.parseDwg(version, &payload, bits) && payload.isGood()
                && parsed.parentHandle == source.parentHandle && parsed.reactorHandles == source.reactorHandles
                && matches(parsed);
        };
        if (!pointers.empty()) {
            auto bad = frame.body();
            const auto first = frame.objectDataBitSize() / 8u + 7u; // owner, reactor and null extension
            if (first >= bad.size()) return false;
            bad[first] ^= 0x10u; // hard pointer to soft pointer
            if (!read(bad, frame.handleStreamBitSize(), false)) return false;
            bad.resize(first);
            if (!read(bad, 56u, false)) return false;
        }
        if (!read(frame.body(), frame.handleStreamBitSize(), true)) return false;

        // Historical R2018 files used the standalone inline pointer layout.
        dwgBufferW body(&codec), handles(&codec);
        body.putObjType(version, source.kDwgClassNum);
        dwgHandle own;
        own.ref = source.handle;
        body.putHandle(own);
        body.putBitShort(0u);
        body.putBitLong(1);
        body.putBit(0);
        body.putBit(0);
        if (!source.encodeDwg(version, &body, nullptr, &handles)
            || body.handleOccurrences().size() != 1u + pointers.size()
            || handles.handleOccurrences().size() != 3u || handles.handleOccurrences().back().code != 0u)
            return false;
        for (int i = 0; i < 24; ++i) body.putBit(0);
        body.alignToByte();
        appendBits(body, handles);
        return read(body.data(), static_cast<std::uint32_t>(handles.bitCount()), true);
    };

    LinkedCodec<DRW_MotionPath> motion;
    motion.m_classVersion = 1;
    motion.m_cameraPathHandle = 0xDC00u;
    motion.m_targetPathHandle = 0xDD00u;
    motion.m_frames = 120;
    motion.m_frameRate = 30;
    motion.m_cornerDeceleration = true;
    t.expect(check(motion, &dwgWriter32::writeMotionPath, {0xDC00u, 0xDD00u, 0u}, [](const auto& m) {
        return m.m_cameraPathHandle == 0xDC00u && m.m_targetPathHandle == 0xDD00u && !m.m_viewTableHandle
            && m.m_frames == 120 && m.m_frameRate == 30 && m.m_cornerDeceleration;
    }), "MOTIONPATH tail and historical inline links");
    LinkedCodec<DRW_CurvePath> curve;
    curve.m_classVersion = 1;
    curve.m_entityHandle = 0xD900u;
    t.expect(check(curve, &dwgWriter32::writeCurvePath, {0xD900u},
                   [](const auto& c) { return c.m_entityHandle == 0xD900u; }), "CURVEPATH links");
    LinkedCodec<DRW_PointPath> point;
    point.m_classVersion = 1;
    point.m_point = {7, 8, 9};
    t.expect(check(point, &dwgWriter32::writePointPath, {}, [](const auto& p) {
        return p.m_point.x == 7 && p.m_point.y == 8 && p.m_point.z == 9;
    }), "POINTPATH links");
    LinkedCodec<DRW_ObjectPtr> object;
    t.expect(check(object, &dwgWriter32::writeObjectPtr, {}, [](const auto&) { return true; }),
             "OBJECT_PTR links");
    LinkedCodec<DRW_PartialViewingIndex> index;
    index.m_entries = {{{1, 2, 3}, {4, 5, 6}, 0xD900u}, {{7, 8, 9}, {10, 11, 12}, 0xD901u}};
    t.expect(check(index, &dwgWriter32::writePartialViewingIndex, {0xD900u, 0xD901u}, [](const auto& p) {
        return p.m_entries.size() == 2u && p.m_entries[0].objectHandle == 0xD900u
            && p.m_entries[1].objectHandle == 0xD901u && p.m_entries[1].extentsMax.z == 12;
    }), "PARTIAL_VIEWING_INDEX links preserve row order");
}

void testSunStudyRoles(TestContext& t) {
    struct Study : DRW_SunStudy { using DRW_SunStudy::encodeDwg; } study;
    study.handle = 0xDA00u;
    study.parentHandle = 0xA601u;
    study.reactorHandles = {0xA602u};
    study.m_classVersion = 1;
    for (bool missing : {false, true}) {
        study.setDwgCommonObjectState(1, missing, false);
        study.m_textStyleHandle = missing ? DRW::DwgStandardTextStyleHandle : 0u;
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1032, false);
        dwgBufferW body(&codec), strings(&codec), handles(&codec);
        DRW_Header header;
        dwgWriter32 writer(nullptr, &header);
        DRW::DwgObjectFrameReceipt frame;
        const auto& refs = handles.handleOccurrences();
        const auto& wire = frame.occurrences;
        bool ok = study.encodeDwg(DRW::AC1032, &body, &strings, &handles)
            && refs.size() == (missing ? 6u : 7u)
            && writer.writeSunStudy(study) && writer.getLastDwgObjectFrame(frame)
            && wire.size() == refs.size() + 1u;
        for (std::size_t i = 0; ok && i < refs.size(); ++i) {
            const auto ref = i == 0 ? study.parentHandle : i == 1 ? study.reactorHandles.front()
                : i + 1u == refs.size() ? study.m_textStyleHandle : 0u;
            const auto role = i < 2 ? 4u : i == 2 && !missing ? 3u : 5u;
            ok = refs[i].code == (ref ? role : 0u) && refs[i].reference == ref
                && wire[i + 1].token.code == role && wire[i + 1].token.reference == ref;
        }
        t.expect(ok, "SUNSTUDY role-bearing file links and standalone nulls");
    }
}

void testDictionaryWithDefaultHandleRole(TestContext& t) {
    std::vector<std::uint8_t> validBytes;
    const bool validFrameBuilt =
        makeDictionaryWithDefaultHandleRoleFrame(false, validBytes);
    t.expect(validFrameBuilt,
             "DICTIONARYWDFLT generated hard-pointer frame builds");
    if (validFrameBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1015, false);
        dwgBuffer input(validBytes.data(), validBytes.size(), &codec);
        DictionaryWithDefaultCodecProbe parsed;
        const bool read = parsed.parseDwg(DRW::AC1015, &input);
        t.expect(read && input.isGood() && parsed.hasCompleteDwgEntries()
                     && parsed.handle == 0x550u
                     && parsed.m_defaultEntryHandle == 0x551u
                     && parsed.m_entries.size() == 1u
                     && parsed.m_entries.front().m_name == "Default"
                     && parsed.m_entries.front().m_handle == 0x551u,
                 "DICTIONARYWDFLT accepts its ODA hard-pointer default entry");
        const dwgHandle sentinel = input.getHandle();
        t.expect(input.isGood() && sentinel.code == DRW::DwgSoftPointer
                     && sentinel.ref == 0x552u,
                 "DICTIONARYWDFLT default-handle role check preserves stream alignment");
    }

    std::vector<std::uint8_t> wrongRoleBytes;
    const bool wrongRoleFrameBuilt =
        makeDictionaryWithDefaultHandleRoleFrame(true, wrongRoleBytes);
    t.expect(wrongRoleFrameBuilt,
             "DICTIONARYWDFLT generated wrong-role frame builds");
    if (wrongRoleFrameBuilt) {
        DRW_TextCodec codec;
        codec.setVersion(DRW::AC1015, false);
        dwgBuffer input(wrongRoleBytes.data(), wrongRoleBytes.size(), &codec);
        DictionaryWithDefaultCodecProbe rejected;
        rejected.m_defaultEntryHandle = 0xDEADu;
        rejected.m_entries.push_back({"stale", 0xDEADu});
        const bool read = rejected.parseDwg(DRW::AC1015, &input);
        t.expect(!read && !input.isGood()
                     && rejected.m_defaultEntryHandle == 0u
                     && rejected.m_entries.empty()
                     && !rejected.hasCompleteDwgEntries(),
                 "DICTIONARYWDFLT rejects soft-pointer default and rolls back typed state");
    }
}

void testDictionaryWithDefaultDwgEncodeAllocationRollback(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1012, DRW::AC1015,
                                       DRW::AC1018, DRW::AC1021,
                                       DRW::AC1024, DRW::AC1027,
                                       DRW::AC1032}) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        DictionaryWithDefaultCodecProbe source;
        source.handle = 0x550u;
        source.parentHandle = 0x500u;
        source.cloning = 1u;
        source.hardOwner = 1u;
        source.m_entries.push_back({"Default", 0x551u});
        source.m_defaultEntryHandle = 0x551u;

        dwgHandle seedHandle;
        seedHandle.code = DRW::DwgSoftPointer;
        seedHandle.rawCode = DRW::DwgSoftPointer;
        seedHandle.size = 1u;
        seedHandle.ref = 0xAAu;
        seedHandle.ref64 = 0xAAu;
        dwgBufferW expectedBody(&codec), expectedStrings(&codec),
            expectedHandles(&codec);
        expectedBody.putRawChar8(0x5Au);
        expectedStrings.putVariableText(version, "retry-string-sentinel");
        expectedHandles.putHandle(seedHandle);
        DictionaryWithDefaultCodecProbe cleanSource = source;
        const bool expectedEncoded = cleanSource.encodeDwg(
            version, &expectedBody, &expectedStrings, &expectedHandles);
        t.expect(expectedEncoded,
                 "DICTIONARYWDFLT clean allocation baseline encodes in "
                     + std::to_string(static_cast<int>(version)));
        if (!expectedEncoded)
            continue;

        unsigned failures = 0u;
        bool reachedFailureFreeOffset = false;
        bool rollbackAndRetry = true;
        for (long failAt = 0; failAt < 256; ++failAt) {
            DictionaryWithDefaultCodecProbe attempt = source;
            dwgBufferW body(&codec), strings(&codec), handles(&codec);
            body.putRawChar8(0x5Au);
            strings.putVariableText(version, "retry-string-sentinel");
            handles.putHandle(seedHandle);
            const auto bodyBefore = body.data();
            const auto stringsBefore = strings.data();
            const auto handlesBefore = handles.data();
            const auto bodyOccurrencesBefore =
                body.handleOccurrences().size();
            const auto stringsOccurrencesBefore =
                strings.handleOccurrences().size();
            const auto handlesOccurrencesBefore =
                handles.handleOccurrences().size();
            const auto bodyBitsBefore = body.bitCount();
            const auto stringsBitsBefore = strings.bitCount();
            const auto handlesBitsBefore = handles.bitCount();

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
                    && body.handleOccurrences().size()
                        == expectedBody.handleOccurrences().size()
                    && strings.handleOccurrences().size()
                        == expectedStrings.handleOccurrences().size()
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
                && body.handleOccurrences().size() == bodyOccurrencesBefore
                && strings.handleOccurrences().size()
                    == stringsOccurrencesBefore
                && handles.handleOccurrences().size()
                    == handlesOccurrencesBefore
                && body.bitCount() == bodyBitsBefore
                && strings.bitCount() == stringsBitsBefore
                && handles.bitCount() == handlesBitsBefore;
            const bool retried = attempt.encodeDwg(
                    version, &body, &strings, &handles)
                && body.data() == expectedBody.data()
                && strings.data() == expectedStrings.data()
                && handles.data() == expectedHandles.data()
                && body.handleOccurrences().size()
                    == expectedBody.handleOccurrences().size()
                && strings.handleOccurrences().size()
                    == expectedStrings.handleOccurrences().size()
                && handles.handleOccurrences().size()
                    == expectedHandles.handleOccurrences().size()
                && body.bitCount() == expectedBody.bitCount()
                && strings.bitCount() == expectedStrings.bitCount()
                && handles.bitCount() == expectedHandles.bitCount();
            rollbackAndRetry = rollbackAndRetry && rolledBack && retried;
            if (!rollbackAndRetry)
                break;
        }
        allocationFailureCountdown = -1;
        t.expect(failures > 0u && reachedFailureFreeOffset
                     && rollbackAndRetry,
                 "DICTIONARYWDFLT allocation rollback and same-object retry in "
                     + std::to_string(static_cast<int>(version))
                     + " across " + std::to_string(failures)
                     + " reached failure offsets");
        const char *const versionName = version == DRW::AC1012 ? "AC1012"
            : version == DRW::AC1015 ? "AC1015"
            : version == DRW::AC1018 ? "AC1018"
            : version == DRW::AC1021 ? "AC1021"
            : version == DRW::AC1024 ? "AC1024"
            : version == DRW::AC1027 ? "AC1027" : "AC1032";
        std::cout << "DICTIONARYWDFLT " << versionName << ": " << failures
                  << " allocation failures reached; "
                  << (reachedFailureFreeOffset ? "clean boundary reached"
                                                : "clean boundary missing")
                  << '\n';
    }
}

void testScaleDwgPositiveUnitDomain(TestContext& t) {
    const std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032
    }};
    const std::array<double, 4> invalidValues{{
        0.0, -1.0, std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity()
    }};

    for (DRW::Version version : versions) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        for (bool paperUnit : {true, false}) {
            for (double invalid : invalidValues) {
                ScaleCodecProbe scale;
                scale.name = "";
                scale.paperUnits = paperUnit ? invalid : 1.0;
                scale.drawingUnits = paperUnit ? 48.0 : invalid;
                dwgBufferW body(&codec);
                dwgBufferW strings(&codec);
                t.expect(!scale.encodeDwg(version, &body, &strings)
                             && body.bitCount() == 0u
                             && strings.bitCount() == 0u,
                         "DWG SCALE refuses non-positive/non-finite units before emission");
            }
        }

        ScaleCodecProbe valid;
        valid.paperUnits = 0.25;
        valid.drawingUnits = 48.0;
        dwgBufferW validBody(&codec);
        dwgBufferW validStrings(&codec);
        t.expect(valid.encodeDwg(version, &validBody, &validStrings)
                     && validBody.bitCount() != 0u,
                 "DWG SCALE accepts a positive finite scale across writer revisions");
    }

    for (bool paperUnit : {true, false}) {
        for (double invalid : invalidValues) {
            const double paperUnits = paperUnit ? invalid : 1.0;
            const double drawingUnits = paperUnit ? 48.0 : invalid;
            std::vector<std::uint8_t> bytes;
            const bool built = makeAc1014ScaleUnitFrame(
                paperUnits, drawingUnits, bytes);
            t.expect(built, "generated AC1014 SCALE invalid-unit frame builds");
            if (!built)
                continue;

            DRW_TextCodec codec;
            codec.setVersion(DRW::AC1014, false);
            dwgBuffer input(bytes.data(), bytes.size(), &codec);
            ScaleCodecProbe parsed;
            parsed.name = "stale";
            parsed.paperUnits = 3.0;
            parsed.drawingUnits = 4.0;
            const bool read = parsed.parseDwg(DRW::AC1014, &input);
            t.expect(!read && !input.isGood() && parsed.name.empty()
                         && parsed.paperUnits == 1.0
                         && parsed.drawingUnits == 1.0,
                     "DWG SCALE rejects invalid units and clears partial typed state");
        }
    }
}

} // namespace

constexpr int kNoDwgObjectVectorCliCase = -1000;

int dwgObjectVectorCliCases00Part1(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--entity-dwg-space-raw-validation") {
        TestContext context;
        testEntityDwgSpaceRawValidation(context);
        std::cout << "DWG entity raw space validation: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--proxy-object-bitlong-selectors") {
        TestContext context;
        testProxyObjectBitLongSelectors(context);
        testImageDefBitLongSelectorContracts(context);
        testProxyObjectRelativeHandleTokens(context);
        std::cout << "Proxy object BITLONG selectors: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ac1018plus-layer-body-handle-roles") {
        TestContext context;
        testAc1018PlusLayerBodyHandleRoles(context);
        std::cout << "AC1018+ LAYER body handle roles and spans: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ac1015plus-dimstyle-body-handle-roles") {
        TestContext context;
        testAc1015PlusDimstyleBodyHandleRoles(context);
        std::cout << "AC1015+ DIMSTYLE body handle roles and spans: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ac1012plus-vport-handle-roles") {
        TestContext context;
        testAc1012PlusVportHandleRoles(context);
        std::cout << "AC1012+ VPORT handle roles and spans: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ac1012plus-ucs-handle-roles") {
        TestContext context;
        testAc1012PlusUcsHandleRoles(context);
        std::cout << "AC1012+ UCS handle roles and spans: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ac1012plus-view-handle-roles") {
        TestContext context;
        testAc1012PlusViewHandleRoles(context);
        std::cout << "AC1012+ VIEW handle roles and spans: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ac1027-object-common-handle-roles") {
        TestContext context;
        testAc1027ObjectCommonHandleRoles(context);
        std::cout << "AC1027 OBJECTS common handle roles: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-r2007-cell-reader") {
        TestContext context;
        testR2007TableCellTypeReaderVectors(context);
        std::cout << "AC1018/AC1021 TABLE cell reader vectors: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--legacy-dictionary-group-links") {
        TestContext context;
        testLegacyDictionaryGroupCommonLinkEvidence(context);
        testGroupVectors(context);
        std::cout << "R13/R14 DICTIONARY and GROUP common-link evidence: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mesh-dwg-crease-count-guard") {
        TestContext context;
        testMeshDwgCreaseCountGuard(context);
        std::cout << "AC1024 MESH DWG crease-count reader guard: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dictionary-default-handle-role") {
        TestContext context;
        testDictionaryWithDefaultHandleRole(context);
        std::cout << "DICTIONARYWDFLT default handle role: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dictionary-default-dwg-encode-allocation-rollback") {
        TestContext context;
        testDictionaryWithDefaultDwgEncodeAllocationRollback(context);
        std::cout << "DICTIONARYWDFLT DWG encoder allocation rollback/retry: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dictionary-item-wire-role") {
        TestContext context;
        testDictionaryItemWireRole(context);
        std::cout << "DICTIONARY item wire-handle role: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--scale-dwg-unit-domains") {
        TestContext context;
        testScaleDwgPositiveUnitDomain(context);
        std::cout << "DWG SCALE unit domains: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--table-cell-overrides") {
        TestContext context;
        testR2007TableCellTypeReaderVectors(context);
        std::cout << "AC1018/AC1021 TABLE cell override vectors: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dwg-classes-high-size-writer-boundary") {
        TestContext context;
        testDwgClassesHighSizeWriterBoundary(context);
        std::cout << "AC1024/AC1027/AC1032 CLASSES size boundary: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--persistent-manager-exact-footer") {
        TestContext context;
        testPersistentManagerExactFooter(context);
        std::cout << "Persistent manager source-prefix and footer boundary: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--field-unit12-dwg-strings") {
        TestContext context;
        testFieldUnit12DwgStringFraming(context);
        std::cout << "FIELD unit-12 DWG text framing: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-object-encoder-allocation-rollback") {
        TestContext context;
        testFieldObjectEncoderAllocationRollback(context);
        std::cout << "FIELD/FIELDLIST DWG encoder allocation rollback: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-cadvalue-general-format-flag") {
        TestContext context;
        testFieldCadValueGeneralFormatFlag(context);
        std::cout << "AC1021/AC1024 FIELD CadValue kGeneral framing: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--field-cadvalue-unqualified-format-flags") {
        TestContext context;
        testFieldCadValueUnqualifiedFormatFlags(context);
        std::cout << "AC1021/AC1024 FIELD unqualified CadValue flags: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-cadvalue-unknown-type") {
        TestContext context;
        testFieldCadValueUnknownType(context);
        std::cout << "AC1015/AC1018/AC1021/AC1024 FIELD CadValue "
                     "kUnknown transport: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-cadvalue-long") {
        TestContext context;
        testFieldCadValueLong(context);
        std::cout << "AC1021/AC1024 FIELD CadValue kLong: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-cadvalue-double") {
        TestContext context;
        testFieldCadValueDouble(context);
        std::cout << "AC1021/AC1024 FIELD CadValue kDouble: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-cadvalue-string") {
        TestContext context;
        testFieldCadValueString(context);
        std::cout << "AC1021/AC1024 FIELD CadValue kString: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    return kNoDwgObjectVectorCliCase;
}
int dwgObjectVectorCliCases00Part2(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--field-cadvalue-date-payload") {
        TestContext context;
        testFieldCadValueDatePayload(context);
        std::cout << "AC1021/AC1024 FIELD CadValue kDate payload: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-cadvalue-points") {
        TestContext context;
        testFieldCadValuePoints(context);
        std::cout << "AC1021/AC1024 FIELD CadValue points: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-cadvalue-object-id") {
        TestContext context;
        testFieldCadValueObjectId(context);
        std::cout << "AC1021/AC1024 FIELD CadValue object ID: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-child-cadvalue-types") {
        TestContext context;
        testFieldChildCadValueTypes(context);
        std::cout << "AC1021/AC1024 FIELD child CadValue types: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--field-unsupported-child-cadvalue-buffers") {
        TestContext context;
        testFieldUnsupportedChildCadValueBuffers(context);
        std::cout << "AC1021/AC1024 FIELD unsupported child buffers: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--field-unknown-child-cadvalue-versions") {
        TestContext context;
        testFieldUnknownChildCadValueVersions(context);
        std::cout << "AC1021/AC1024 FIELD unknown child CadValue: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--field-child-object-id-invalid-handle-role") {
        TestContext context;
        testFieldChildObjectIdInvalidHandleRole(context);
        std::cout << "AC1021/AC1024 FIELD child object-ID role refusal: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-oversized-child-value-count") {
        TestContext context;
        testFieldOversizedChildValueCount(context);
        std::cout << "AC1021 FIELD bounded child-value count handling: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--geodata-civil-tail-target-matrix") {
        TestContext context;
        testGeoDataCivilTailReaderVectors(context);
        testGeoDataCivilTailWriterVectors(context);
        std::cout << "GEODATA CIVIL-tail target matrix: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--geodata-dwg-scale-method-domain") {
        TestContext context;
        testGeoDataDwgScaleMethodDomain(context);
        std::cout << "DWG GEODATA scale-method domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--geodata-dwg-unit-domain") {
        TestContext context;
        testGeoDataDwgUnitDomain(context);
        std::cout << "DWG GEODATA UnitsValue domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--geodata-dwg-coordinate-type-domain") {
        TestContext context;
        testGeoDataDwgCoordinateTypeDomain(context);
        std::cout << "DWG GEODATA coordinate-type domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--layout-vectors") {
        TestContext context;
        testLayoutVectors(context);
        std::cout << "DWG LAYOUT count/list encoding vectors: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--background-object-handle-stream") {
        TestContext context;
        testBackgroundObjectHandleStream(context);
        std::cout << "AC1024 Background class-specific handle streams: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--object-context-base-bits") {
        TestContext context;
        testObjectContextBaseBits(context);
        std::cout << "AC1024+/AC1032 OBJECTCONTEXTDATA base bits: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && (std::string(argv[1])
                == "--associative-action-unsupported-value-kinds"
            || std::string(argv[1])
                == "--associative-action-value-kinds")) {
        TestContext context;
        testAssociativeActionUnsupportedValueKinds(context);
        std::cout << "Associative action value-kind paths: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--associative-dimension-dependency-body") {
        TestContext context;
        testAssociativeDimensionDependencyBody(context);
        std::cout << "Associative dimension-dependency-body profile: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--associative-dependency-fields") {
        TestContext context;
        testAssociativeDependencyFields(context);
        std::cout << "Associative dependency base fields: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dbcolor-unsupported-method-refusal") {
        TestContext context;
        testDbColorUnsupportedMethodRefusal(context);
        std::cout << "DBCOLOR unsupported-method refusal: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--enc-reserved-flags-refusal") {
        TestContext context;
        testEnColorReservedFlagsRefusal(context);
        std::cout << "ENC reserved-flag refusal: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--transparency-format-boundaries") {
        TestContext context;
        testTransparencyFormatBoundaries(context);
        std::cout << "DWG/DXF transparency format boundaries: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mlinestyle-cmc-retention") {
        TestContext context;
        testMLineStyleCmcRetention(context);
        std::cout << "MLINESTYLE CMC retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ac1032-mlinestyle-handle-roles") {
        TestContext context;
        testMLineStyleR2018HandleRoles(context);
        std::cout << "AC1032 MLINESTYLE per-element handle roles: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--cmcolor-foreground-projection") {
        TestContext context;
        testCmColorForegroundProjection(context);
        std::cout << "CMC foreground scalar projection: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--visualstyle-cmc-source-replay") {
        TestContext context;
        testVisualStyleSourceMetadata(context);
        std::cout << "VISUALSTYLE CMC source-method replay: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    return kNoDwgObjectVectorCliCase;
}
int dwgObjectVectorCliCases00(int argc, char** argv) {
    const int firstResult = dwgObjectVectorCliCases00Part1(argc, argv);
    if (firstResult != kNoDwgObjectVectorCliCase)
        return firstResult;
    return dwgObjectVectorCliCases00Part2(argc, argv);
}

int dwgObjectVectorCliCases01Part1(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--material-ac1024-typed-profile") {
        TestContext context;
        testMaterialAc1024TypedProfile(context);
        std::cout << "AC1024 MATERIAL typed/opaque body profile: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--viewport-ambient-color-method") {
        TestContext context;
        testViewportAmbientColorMethod(context);
        std::cout << "VIEWPORT ambient CMC method retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--sun-cmc-retention") {
        TestContext context;
        testSunCmcRetention(context);
        std::cout << "SUN CMC source metadata retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--modeldoc-view-style-cmc") {
        TestContext context;
        testModelDocViewStyleCmcRetention(context);
        std::cout << "ModelDocViewStyle CMC retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--light-cmc-rgb") {
        TestContext context;
        testLightCmcRgbRetention(context);
        std::cout << "LIGHT CMC RGB retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--acsh-history-cmc") {
        TestContext context;
        testAcShHistoryCmcMetadata(context);
        std::cout << "ACSH history CMC metadata retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--sectionobject-cmc-rgb") {
        TestContext context;
        testSectionObjectCmcRgbRetention(context);
        std::cout << "SECTIONOBJECT CMC RGB retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mleaderstyle-cmc-rgb") {
        TestContext context;
        testMLeaderStyleCmcRgbRetention(context);
        std::cout << "MLEADERSTYLE CMC RGB retention: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dimstyle-dimclr-cmc") {
        TestContext context;
        testDimstyleDimclrCmc(context);
        std::cout << "DIMSTYLE DIMCLRD/E/T bit-short encoding: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dimstyle-dimtfill-cmc") {
      TestContext context;
      testDimstyleDimtfillCmcRetention(context);
      std::cout << "DIMSTYLE DIMTFILLCLR CMC retention: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mtext-background-cmc") {
      TestContext context;
      testMTextBackgroundCmcRoundTrip(context);
      testMTextDxfBackgroundTrueColor(context);
      std::cout << "MTEXT background CMC preservation: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--background-dwg-encode-allocation-rollback") {
      TestContext context;
      testBackgroundDwgEncodeAllocationRollback(context);
      std::cout << "BACKGROUND DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mtext-dwg-encode-allocation-rollback") {
      TestContext context;
      testMTextDwgEncodeAllocationRollback(context);
      std::cout << "MTEXT DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--text-dwg-encode-allocation-rollback") {
      TestContext context;
      testTextDwgEncodeAllocationRollback(context);
      std::cout << "TEXT DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--line-dwg-encode-allocation-rollback") {
      TestContext context;
      testLineDwgEncodeAllocationRollback(context);
      std::cout << "LINE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--circle-dwg-encode-allocation-rollback") {
      TestContext context;
      testCircleDwgEncodeAllocationRollback(context);
      std::cout << "CIRCLE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--arc-ellipse-dwg-encode-allocation-rollback") {
      TestContext context;
      testArcEllipseDwgEncodeAllocationRollback(context);
      std::cout << "ARC/ELLIPSE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 &&
        std::string(argv[1]) == "--point-dwg-encode-allocation-rollback") {
      TestContext context;
      testPointDwgEncodeAllocationRollback(context);
      std::cout << "POINT DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 &&
        std::string(argv[1]) == "--ray-xline-dwg-encode-allocation-rollback") {
      TestContext context;
      testRayXlineDwgEncodeAllocationRollback(context);
      std::cout << "RAY/XLINE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 &&
        std::string(argv[1]) == "--trace-dwg-encode-allocation-rollback") {
      TestContext context;
      testTraceDwgEncodeAllocationRollback(context);
      std::cout << "TRACE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 &&
        std::string(argv[1]) == "--solid-dwg-encode-allocation-rollback") {
      TestContext context;
      testSolidDwgEncodeAllocationRollback(context);
      std::cout << "SOLID DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 &&
        std::string(argv[1]) == "--3dface-dwg-encode-allocation-rollback") {
      TestContext context;
      test3dFaceDwgEncodeAllocationRollback(context);
      std::cout << "3DFACE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 &&
        std::string(argv[1]) == "--3dline-dwg-encode-allocation-rollback") {
      TestContext context;
      test3dLineDwgEncodeAllocationRollback(context);
      std::cout << "3DLINE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 &&
        std::string(argv[1]) == "--lwpolyline-dwg-encode-allocation-rollback") {
      TestContext context;
      testLWPolylineDwgEncodeAllocationRollback(context);
      std::cout << "LWPOLYLINE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 &&
        std::string(argv[1]) == "--spline-dwg-encode-allocation-rollback") {
      TestContext context;
      testSplineDwgEncodeAllocationRollback(context);
      std::cout << "SPLINE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 &&
        std::string(argv[1]) == "--helix-dwg-encode-allocation-rollback") {
      TestContext context;
      testHelixDwgEncodeAllocationRollback(context);
      std::cout << "HELIX DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    return kNoDwgObjectVectorCliCase;
}
int dwgObjectVectorCliCases01Part2(int argc, char** argv) {
    if (argc == 2 &&
        std::string(argv[1]) == "--block-dwg-encode-allocation-rollback") {
      TestContext context;
      testBlockDwgEncodeAllocationRollback(context);
      std::cout << "BLOCK/ENDBLK DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 &&
        std::string(argv[1]) == "--insert-dwg-encode-allocation-rollback") {
      TestContext context;
      testInsertDwgEncodeAllocationRollback(context);
      std::cout << "INSERT/MINSERT DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--attrib-attdef-dwg-encode-allocation-rollback") {
      TestContext context;
      testAttribAttdefDwgEncodeAllocationRollback(context);
      std::cout << "ATTRIB/ATTDEF DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--vertex-polyline-dwg-encode-allocation-rollback") {
      TestContext context;
      testVertexPolylineDwgEncodeAllocationRollback(context);
      std::cout << "VERTEX/POLYLINE/SEQEND DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--leader-dwg-encode-allocation-rollback") {
      TestContext context;
      testLeaderDwgEncodeAllocationRollback(context);
      std::cout << "LEADER DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--mline-dwg-encode-allocation-rollback") {
      TestContext context;
      testMLineDwgEncodeAllocationRollback(context);
      testMLineDwgStyleReferenceDisposition(context);
      std::cout << "MLINE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--mline-dwg-vertex-count-security") {
      TestContext context;
      testMLineDwgVertexCountGuard(context);
      std::cout << "AC1024 MLINE DWG vertex-count guard/refusal/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--shape-dwg-encode-allocation-rollback") {
      TestContext context;
      testShapeDwgEncodeAllocationRollback(context);
      testShapeDwgHandleRoles(context);
      std::cout << "SHAPE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--ole-dwg-wire") {
      TestContext context;
      testOleDwgWire(context);
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--ole2frame-dwg-encode-allocation-rollback") {
      TestContext context;
      testOle2FrameDwgEncodeAllocationRollback(context);
      std::cout << "OLE2FRAME DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--oleframe-dwg-encode-allocation-rollback") {
      TestContext context;
      testOleFrameDwgEncodeAllocationRollback(context);
      std::cout << "OLEFRAME DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--mesh-dwg-encode-allocation-rollback") {
      TestContext context;
      testMeshDwgEncodeAllocationRollback(context);
      std::cout << "MESH DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--tolerance-dwg-encode-allocation-rollback") {
      TestContext context;
      testToleranceDwgEncodeAllocationRollback(context);
      std::cout << "TOLERANCE DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--rtext-dwg-encode-allocation-rollback") {
      TestContext context;
      testRTextDwgEncodeAllocationRollback(context);
      std::cout << "RTEXT DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--aligned-linear-dim-dwg-encode-allocation-rollback") {
      TestContext context;
      testAlignedLinearDimDwgEncodeAllocationRollback(context);
      std::cout << "Aligned/linear DIMENSION DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--radial-dim-dwg-encode-allocation-rollback") {
      TestContext context;
      testRadialDimDwgEncodeAllocationRollback(context);
      std::cout << "Radial DIMENSION DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--diametric-angular-dim-dwg-encode-allocation-rollback") {
      TestContext context;
      testDiameterAngularDimDwgEncodeAllocationRollback(context);
      std::cout << "Diametric/angular DIMENSION DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--arc-ordinate-dim-dwg-encode-allocation-rollback") {
      TestContext context;
      testArcOrdinateDimDwgEncodeAllocationRollback(context);
      std::cout << "Arc/ordinate DIMENSION DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--image-wipeout-dwg-encode-allocation-rollback") {
      TestContext context;
      testImageWipeoutDwgEncodeAllocationRollback(context);
      std::cout << "IMAGE/WIPEOUT DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--navisworks-model-dwg-encode-allocation-rollback") {
      TestContext context;
      testNavisworksModelDwgEncodeAllocationRollback(context);
      std::cout << "NAVISWORKSMODEL DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--pointcloudex-dwg-encode-allocation-rollback") {
      TestContext context;
      testPointCloudExDwgEncodeAllocationRollback(context);
      std::cout << "POINTCLOUDEX DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--pointcloud-dwg-representability") {
      TestContext context;
      testPointCloudDwgRepresentability(context);
      std::cout << "POINTCLOUD DWG representability: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--pointcloud-dwg-encode-allocation-rollback") {
      TestContext context;
      testPointCloudDwgEncodeAllocationRollback(context);
      std::cout << "POINTCLOUD DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--underlay-dwg-encode-allocation-rollback") {
      TestContext context;
      testUnderlayDwgEncodeAllocationRollback(context);
      std::cout << "UNDERLAY DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) ==
                         "--viewport-dwg-encode-allocation-rollback") {
      TestContext context;
      testViewportDwgEncodeAllocationRollback(context);
      std::cout << "VIEWPORT DWG encoder allocation rollback/retry: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--r2018-attribute-outer") {
      TestContext context;
      testR2018AttributeOuterAnnotativeVectors(context);
      testR2018OuterAnnotativeStateCopyReset(context);
      std::cout << "R2018 attribute outer annotative state: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    return kNoDwgObjectVectorCliCase;
}
int dwgObjectVectorCliCases01(int argc, char** argv) {
    const int firstResult = dwgObjectVectorCliCases01Part1(argc, argv);
    if (firstResult != kNoDwgObjectVectorCliCase)
        return firstResult;
    return dwgObjectVectorCliCases01Part2(argc, argv);
}

int dwgObjectVectorCliCases02Part1(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "--mleader-line-cmc-rgb") {
      TestContext context;
      testMLeaderRootFlagFieldOrder(context);
      testMLeaderAnnotContextCmcRgbRetention(context);
      std::cout << "MLEADER leader-line/annotation-context CMC RGB retention: "
                << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
      return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mleader-root-flag-field-order") {
        TestContext context;
        testMLeaderRootFlagFieldOrder(context);
        std::cout << "ODA MLEADER root flag/3BD field order: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dwg-eed-size-boundaries") {
        TestContext context;
        testDwgEedSizeBoundaries(context);
        std::cout << "DWG EED unsigned size boundaries: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--table-content-ac1021-reference-roles") {
        TestContext context;
        testR2007TableContentObjectVector(context);
        std::cout << "AC1021 TABLECONTENT reference-role vectors: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-content-reference-roles") {
        TestContext context;
        testR2007TableContentObjectVector(context);
        testR2010EmbeddedTableContentVector(context);
        std::cout << "AC1021/AC1024 TABLECONTENT reference-role vectors: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--table-ac1024-observed-body-string-raw-only") {
        TestContext context;
        testR2010ObservedBodyStringRawOnlyFallback(context);
        std::cout << "AC1024 TABLE observed body-string raw-only fallback: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-r2010-unknown-prefix") {
        TestContext context;
        testR2010TableUnknownPrefixDefaults(context);
        std::cout << "AC1024 TABLE unknown-prefix default gate: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-content-dwg-payload-encoder") {
        TestContext context;
        testTableContentDwgPayloadEncoder(context);
        testTableContentSkippedDataCompleteness(context);
        std::cout << "AC1021 TABLECONTENT payload encoder and loss controls: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-content-cell-style-border-alignment") {
        TestContext context;
        testTableContentCellStyleBorderAlignment(context);
        std::cout << "TABLECONTENT cell-style border BL lineweight alignment: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablegeometry-dwg-bd-tail") {
        TestContext context;
        testTableGeometryDwgBlValue(context);
        std::cout << "TABLEGEOMETRY nonzero DWG BL tail: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-content-override-style-types") {
        TestContext context;
        testTableContentOverrideStyleTypes(context);
        std::cout << "TABLECONTENT retained override style kinds: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-content-style-id-domains") {
        TestContext context;
        testTableContentStyleIdDomains(context);
        std::cout << "AC1021/AC1024 TABLECONTENT style-ID domains: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-break-data-flag-domain") {
        TestContext context;
        testR2010TableBreakDataFlagDomain(context);
        std::cout << "AC1024 TABLE break-data flag domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--table-break-option-direction-domains") {
        TestContext context;
        testR2010TableBreakOptionAndFlowDomains(context);
        std::cout << "AC1024 TABLE break option/flow domains: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-row-range-count-domain") {
        TestContext context;
        testR2010TableRowRangeCountDomain(context);
        std::cout << "AC1024 TABLE row-range count domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-manual-position-count-domain") {
        TestContext context;
        testR2010TableManualPositionCountDomain(context);
        std::cout << "AC1024 TABLE manual-position count domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-cell-state-flag-domain") {
        TestContext context;
        testTableCellStateFlagDomain(context);
        std::cout << "AC1021/AC1024 TABLE cell-state flag domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-cell-content-type-domain") {
        TestContext context;
        testTableCellContentTypeDomain(context);
        std::cout << "AC1021/AC1024 TABLE cell-content type domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-cell-unit-type-domain") {
        TestContext context;
        testTableCellValueUnitTypeDomain(context);
        std::cout << "AC1021/AC1024 TABLE cell value-unit type domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-cell-general-value-format-flag") {
        TestContext context;
        testTableCellGeneralValueFormatFlag(context);
        std::cout << "AC1021/AC1024 TABLE kGeneral value format flag: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--cadvalue-payload-presence") {
        TestContext context;
        testCadValuePayloadPresence(context);
        std::cout << "CadValue explicit type and payload-presence framing: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-cadvalue-long") {
        TestContext context;
        testTableCadValueLong(context);
        std::cout << "AC1021/AC1024 TABLE kLong CadValue: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-cadvalue-string") {
        TestContext context;
        testTableCadValueString(context);
        std::cout << "AC1021/AC1024 TABLE kString CadValue: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-cadvalue-date-payload") {
        TestContext context;
        testTableCadValueDatePayload(context);
        std::cout << "AC1021/AC1024 TABLE kDate CadValue payload: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-cadvalue-points") {
        TestContext context;
        testTableCadValuePoints(context);
        std::cout << "AC1021/AC1024 TABLE k2D/k3DPoint CadValue: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    return kNoDwgObjectVectorCliCase;
}
int dwgObjectVectorCliCases02Part2(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--table-cadvalue-object-id") {
        TestContext context;
        testTableCadValueObjectId(context);
        std::cout << "AC1021/AC1024 TABLE kObjectId CadValue: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-cadvalue-unknown-type") {
        TestContext context;
        testTableCadValueUnknownType(context);
        std::cout << "AC1021/AC1024 TABLE kUnknown CadValue: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-cadvalue-unsupported-buffers") {
        TestContext context;
        testTableCadValueUnsupportedBuffers(context);
        std::cout << "AC1021/AC1024 TABLE unsupported CadValue buffers: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--tablestyle-data-flag") {
        TestContext context;
        testTableStyleDataFlagRange(context);
        std::cout << "AC1032 TABLESTYLE data-flag domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--tablestyle-type-domain") {
        TestContext context;
        testTableStyleTypeDomain(context);
        std::cout << "AC1032 TABLESTYLE cell-style type domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-merge-flag-domain") {
        TestContext context;
        testTableStyleMergeFlagDomain(context);
        std::cout << "AC1032 TABLESTYLE merge-flag domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-margin-override-flag-domain") {
        TestContext context;
        testTableStyleMarginOverrideFlagDomain(context);
        std::cout << "AC1032 TABLESTYLE margin-override flag domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-content-property-flag-domain") {
        TestContext context;
        testTableStyleContentPropertyFlagDomain(context);
        std::cout << "AC1032 TABLESTYLE content property-flag domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-property-override-flag-domain") {
        TestContext context;
        testTableStylePropertyOverrideFlagDomain(context);
        std::cout << "AC1032 TABLESTYLE property-override flag domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-content-layout-flag-domain") {
        TestContext context;
        testTableStyleContentLayoutFlagDomain(context);
        std::cout << "AC1032 TABLESTYLE content-layout flag domain: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-border-flag-domains") {
        TestContext context;
        testTableStyleBorderFlagDomains(context);
        std::cout << "AC1032 TABLESTYLE border-flag domains: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-identity-domains") {
        TestContext context;
        testTableStyleIdentityDomains(context);
        std::cout << "AC1024 TABLESTYLE style ID/class domains: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--cellstylemap-identity-domains") {
        TestContext context;
        testCellStyleMapIdentityDomains(context);
        testCellStyleMapAc1018ObservedProfile(context);
        testCellStyleMapRawOnlyVersionProfile(context);
        std::cout << "AC1021/AC1024/AC1027/AC1032 CELLSTYLEMAP style ID/class domains: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--cellstylemap-dwg-encode-roundtrip") {
        TestContext context;
        testCellStyleMapDwgEncodeRoundTrip(context);
        std::cout << "AC1021 CELLSTYLEMAP DWG encoder round-trip: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-dwg-encode-allocation-rollback") {
        TestContext context;
        testTableStyleDwgEncodeAllocationRollback(context);
        std::cout << "TABLESTYLE DWG encoder allocation rollback: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-content-format-enum-domains") {
        TestContext context;
        testTableStyleContentFormatEnumDomains(context);
        std::cout << "R2010+ TABLESTYLE content-format enum domains: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-handle-roles") {
        TestContext context;
        testTableStyleHandleRoles(context);
        std::cout << "TABLESTYLE/CELLSTYLEMAP handle roles: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-legacy-unit-type-domains") {
        TestContext context;
        testLegacyTableStyleShortSelectors(context);
        testLegacyTableStyleUnitTypeDomains(context);
        std::cout << "AC1021 legacy TABLESTYLE unit-type domains: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--tablestyle-legacy-row-handle-role") {
        TestContext context;
        testLegacyTableStyleRowTextStyleHandleRole(context);
        std::cout << "Legacy TABLESTYLE row text-style handle role: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--table-placement") {
        TestContext context;
        testTablePlacementVectors(context);
        std::cout << "AC1021/AC1024 TABLE inherited placement vectors: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--table-merged-range-projection") {
        TestContext context;
        testR2010MergedRangeProjectionVector(context);
        std::cout << "AC1024 TABLE merged-range projection vectors: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--common-entity-material-plotstyle-handles") {
        TestContext context;
        testCommonEntityMaterialPlotStyleHandleVectors(context);
        testR2010CommonEntityVisualStyleHandleVector(context);
        std::cout << "AC1021/AC1024 common-entity material/plotstyle/visual-style vectors: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--plotsettings-dwg-decode-roundtrip") {
        TestContext context;
        testPlotSettingsDwgDecodeRoundTrip(context);
        testPlotSettingsAc1015CommonLinks(context);
        std::cout << "AC1015/AC1024/AC1027/AC1032 PlotSettings DWG decode round-trip: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dimassoc-dwg-detail-readback") {
        TestContext context;
        testDimensionAssociationDwgDetailReadback(context);
        testDimensionAssociationAc1018Readback(context);
        std::cout << "AC1018/AC1024 DIMASSOC DWG detail readback: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--xrecord-compatibility-handle-codes") {
        TestContext context;
        testXRecordCompatibilityHandleCodes(context);
        std::cout << "XRECORD compatibility handle codes: "
                  << (context.failures == 0 ? "PASS" : "FAIL") << '\n';
        return context.failures == 0 ? 0 : 1;
    }
    return kNoDwgObjectVectorCliCase;
}
int dwgObjectVectorCliCases02(int argc, char** argv) {
    const int firstResult = dwgObjectVectorCliCases02Part1(argc, argv);
    if (firstResult != kNoDwgObjectVectorCliCase)
        return firstResult;
    return dwgObjectVectorCliCases02Part2(argc, argv);
}

void testTextOptionalFields(TestContext& t) {
    // ODA 20.4.3. Write the optional fields directly, independently of the
    // TEXT encoder, to exercise every DataFlags combination.
    for (const auto version : {DRW::AC1015, DRW::AC1018}) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        for (unsigned flags = 0; flags < 256u; ++flags) {
            TextCodecProbe source;
            source.handle = 0xAC10u;
            dwgBufferW body(&codec), strings(&codec), handles(&codec);
            if (!source.encodeCommonPrefix(version, &body, &strings)) {
                t.expect(false, "TEXT optional-field prefix encodes");
                return;
            }
            dwgBuffer prefix(body.data().data(), body.size(), &codec);
            (void)prefix.getObjType(version);
            const auto sizeBit = prefix.getPosition() * 8u + prefix.getBitPos();
            body.putRawChar8(static_cast<std::uint8_t>(flags));
            if (!(flags & 1u)) body.putRawDouble(5.0);
            body.putRawDouble(3.0); body.putRawDouble(4.0);
            if (!(flags & 2u)) {
                body.putDefaultDouble(3.0, 6.0);
                body.putDefaultDouble(4.0, 7.0);
            }
            body.putExtrusion({0.0, 0.0, 1.0}, true);
            body.putThickness(0.0, true);
            if (!(flags & 4u)) body.putRawDouble(0.25);
            if (!(flags & 8u)) body.putRawDouble(0.5);
            body.putRawDouble(2.0);
            if (!(flags & 16u)) body.putRawDouble(1.5);
            body.putVariableText(version, "optional text");
            if (!(flags & 32u)) body.putBitShort(2u);
            if (!(flags & 64u)) body.putBitShort(DRW_Text::HCenter);
            if (!(flags & 128u)) body.putBitShort(DRW_Text::VMiddle);
            const auto bodyEnd = body.bitCount();
            if (!source.encodeCommonHandles(version, &body, &handles)) {
                t.expect(false, "TEXT optional-field handles encode");
                return;
            }
            dwgHandle style;
            style.code = DRW::DwgHardPointer; style.size = 2; style.ref = 0x1234u;
            handles.putHandle(style);
            body.patchRawLong32AtBit(sizeBit, static_cast<std::uint32_t>(bodyEnd));
            appendBits(body, handles);
            body.alignToByte();
            dwgBuffer input(body.data().data(), body.size(), &codec);
            TextCodecProbe parsed;
            const bool ok = parsed.parseDwg(version, &input);
            t.expect(ok && input.isGood() && parsed.handle == source.handle
                         && parsed.basePoint.x == 3.0 && parsed.basePoint.y == 4.0
                         && parsed.basePoint.z == ((flags & 1u) ? 0.0 : 5.0)
                         && parsed.secPoint.x == ((flags & 2u) ? 3.0 : 6.0)
                         && parsed.secPoint.y == ((flags & 2u) ? 4.0 : 7.0)
                         && parsed.secPoint.z == parsed.basePoint.z
                         && parsed.oblique == ((flags & 4u) ? 0.0 : 0.25 * ARAD)
                         && parsed.angle == ((flags & 8u) ? 0.0 : 0.5 * ARAD)
                         && parsed.height == 2.0
                         && parsed.widthscale == ((flags & 16u) ? 1.0 : 1.5)
                         && parsed.text == "optional text" && parsed.styleH.ref == 0x1234u
                         && parsed.textgen == ((flags & 32u) ? 0 : 2)
                         && parsed.alignH == ((flags & 64u) ? DRW_Text::HLeft : DRW_Text::HCenter)
                         && parsed.alignV == ((flags & 128u) ? DRW_Text::VBaseLine : DRW_Text::VMiddle),
                     "TEXT optional fields and defaults follow DataFlags");
        }
    }
}

void testTextAlignmentBounds(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        DRW_TextCodec codec;
        codec.setVersion(version, false);
        TextCodecProbe source;
        source.handle = 0xAC10u;
        source.text = "alignment control";
        source.height = 2.0;
        source.alignH = DRW_Text::HCenter;
        source.alignV = DRW_Text::VMiddle;
        EntityDwgFrame frame;
        const bool encoded = makeEntityDwgFrame(version, source, frame);
        t.expect(encoded, "TEXT alignment control encodes");
        if (!encoded)
            continue;
        dwgBuffer wire(frame.bodyBytes.data(), frame.bodyBytes.size(), &codec);
        if (!wire.setPosition(frame.commonPrefixBits >> 3u)) {
            t.expect(false, "TEXT alignment prefix is readable");
            continue;
        }
        wire.setBitPos(static_cast<std::uint8_t>(frame.commonPrefixBits & 7u));
        const auto flags = wire.getRawChar8();
        for (int i = 0; i < 3; ++i)
            (void)wire.getRawDouble();
        (void)wire.getDefaultDouble(source.basePoint.x);
        (void)wire.getDefaultDouble(source.basePoint.y);
        (void)wire.getExtrusion(true);
        (void)wire.getThickness(true);
        for (int i = 0; i < 4; ++i)
            (void)wire.getRawDouble();
        (void)wire.getBitShort(); // generation
        const auto horizontal = wire.getPosition() * 8u + wire.getBitPos();
        const auto h = wire.getBitShort();
        const auto vertical = wire.getPosition() * 8u + wire.getBitPos();
        const auto v = wire.getBitShort();
        const bool located = wire.isGood() && flags == 0
            && h == DRW_Text::HCenter && v == DRW_Text::VMiddle;
        t.expect(located, "TEXT alignment fields follow the expected wire layout");
        if (!located)
            continue;
        for (const auto& change : {std::make_pair(horizontal, std::uint16_t{6}),
                                   std::make_pair(vertical, std::uint16_t{4})}) {
            auto invalid = frame.bytes;
            putBitShortAt(invalid, change.first, change.second);
            dwgBuffer bad(invalid.data(), invalid.size(), &codec);
            TextCodecProbe parsed;
            const bool rejected = !parsed.parseDwg(version, &bad, frame.handleBits);
            dwgBuffer good(frame.bytes.data(), frame.bytes.size(), &codec);
            const bool retried = parsed.parseDwg(version, &good, frame.handleBits);
            t.expect(rejected && retried && parsed.alignH == source.alignH
                         && parsed.alignV == source.alignV,
                     "TEXT rejects out-of-range alignment and accepts a valid retry");
        }
    }
}

int main(int argc, char** argv) {
    const int dwgObjectVectorCliCases00Result = dwgObjectVectorCliCases00(argc, argv);
    if (dwgObjectVectorCliCases00Result != kNoDwgObjectVectorCliCase)
        return dwgObjectVectorCliCases00Result;
    const int dwgObjectVectorCliCases01Result = dwgObjectVectorCliCases01(argc, argv);
    if (dwgObjectVectorCliCases01Result != kNoDwgObjectVectorCliCase)
        return dwgObjectVectorCliCases01Result;
    const int dwgObjectVectorCliCases02Result = dwgObjectVectorCliCases02(argc, argv);
    if (dwgObjectVectorCliCases02Result != kNoDwgObjectVectorCliCase)
        return dwgObjectVectorCliCases02Result;
    TestContext context;
    testAc1018PlusLayerBodyHandleRoles(context);
    testAc1015PlusDimstyleBodyHandleRoles(context);
    testAc1012PlusVportHandleRoles(context);
    testAc1012PlusUcsHandleRoles(context);
    testLegacyDictionaryGroupCommonLinkEvidence(context);
    testMeshDwgCreaseCountGuard(context);
    testScaleDwgPositiveUnitDomain(context);
    testSunStudyRoles(context);
    testSectionLinks(context);
    testOpaqueDwgRawStorage(context);
    testDeviceAndVxLinks(context);
    testPathAndIndexLinks(context);
    testGroupVectors(context);
    testDictionaryVectors(context);
    testDictionaryItemWireRole(context);
    testXRecordVectors(context);
    testXRecordCompatibilityHandleCodes(context);
    testOpaqueXRecordReplayGuards(context);
    testPlotSettingsVectors(context);
    testPlotSettingsDwgDecodeRoundTrip(context);
    testPlotSettingsAc1015CommonLinks(context);
    testDimensionAssociationDwgDetailReadback(context);
    testDimensionAssociationAc1018Readback(context);
    testLayoutVectors(context);
    testR2007TableCellTypeReaderVectors(context);
    testInsertScaleWireVectors(context);
    testTablePlacementVectors(context);
    testCommonEntityMaterialPlotStyleHandleVectors(context);
    testEntityDwgSpaceRawValidation(context);
    testR2010CommonEntityVisualStyleHandleVector(context);
    testR2007TableContentObjectVector(context);
    testTableContentDwgPayloadEncoder(context);
    testTableContentSkippedDataCompleteness(context);
    testTableContentCellStyleBorderAlignment(context);
    testTableGeometryDwgBlValue(context);
    testTableContentOverrideStyleTypes(context);
    testR2010EmbeddedTableContentVector(context);
    testR2010TableBreakDataFlagDomain(context);
    testR2010TableBreakOptionAndFlowDomains(context);
    testR2010TableRowRangeCountDomain(context);
    testR2010TableManualPositionCountDomain(context);
    testTableCellValueUnitTypeDomain(context);
    testTableCellGeneralValueFormatFlag(context);
    testCadValuePayloadPresence(context);
    testTableCadValueLong(context);
    testTableCadValueString(context);
    testTableCadValueDatePayload(context);
    testTableCadValuePoints(context);
    testTableCadValueObjectId(context);
    testTableCadValueUnknownType(context);
    testTableCadValueUnsupportedBuffers(context);
    testFieldCadValueUnqualifiedFormatFlags(context);
    testFieldChildCadValueTypes(context);
    testFieldUnsupportedChildCadValueBuffers(context);
    testFieldUnknownChildCadValueVersions(context);
    testFieldChildObjectIdInvalidHandleRole(context);
    testTableStyleDataFlagRange(context);
    testTableStyleTypeDomain(context);
    testCellStyleMapIdentityDomains(context);
    testCellStyleMapAc1018ObservedProfile(context);
    testCellStyleMapRawOnlyVersionProfile(context);
    testCellStyleMapDwgEncodeRoundTrip(context);
    testTableStyleMarginOverrideFlagDomain(context);
    testR2010MergedRangeProjectionVector(context);
    testGeoDataCivilTailReaderVectors(context);
    testGeoDataCivilTailWriterVectors(context);
    testGeoDataDwgScaleMethodDomain(context);
    testGeoDataDwgUnitDomain(context);
    testGeoDataDwgCoordinateTypeDomain(context);
    testOptionalStreamFallbacks(context);
    testDwgEedSizeBoundaries(context);
    testLtypeTextAreaVectors(context);
    testObjectContextBaseBits(context);
    testPersistentManagerExactFooter(context);
    testAssociativeActionUnsupportedValueKinds(context);
    testAssociativeDimensionDependencyBody(context);
    testAssociativeDependencyFields(context);
    testEnColorReservedFlagsRefusal(context);
    testTransparencyFormatBoundaries(context);
    testDbColorUnsupportedMethodRefusal(context);
    testMLineStyleCmcRetention(context);
    testCmColorForegroundProjection(context);
    testBackgroundObjectHandleStream(context);
    testVisualStyleSourceMetadata(context);
    testViewportAmbientColorMethod(context);
    testSunCmcRetention(context);
    testLightCmcRgbRetention(context);
    testAcShHistoryCmcMetadata(context);
    testSectionObjectCmcRgbRetention(context);
    testMTextFrameFlagVersionVectors(context);
    testMTextBackgroundCmcRoundTrip(context);
    testMTextDxfBackgroundTrueColor(context);
    testMLeaderRootFlagFieldOrder(context);
    testMLeaderAnnotContextCmcRgbRetention(context);
    testDimstyleDimclrCmc(context);
    testDimstyleDimtfillCmcRetention(context);
    testR2018AttributeOuterAnnotativeVectors(context);
    testR2018OuterAnnotativeStateCopyReset(context);
    testTextOptionalFields(context);
    testTextAlignmentBounds(context);
    if (context.failures != 0) {
        std::cerr << context.failures << " DWG object vector assertion(s) failed\n";
        return 1;
    }
    std::cout << "DWG object vectors: PASS\n";
    return 0;
}
