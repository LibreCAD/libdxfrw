#line 22465 "tests/dwg_reader_matrix_tests.cpp"
namespace {
template<class Writer>
void testStandardStyleDefaults(TestContext& t, DRW::Version version,
                               const std::string& label) {
    for (int mode = 0; mode < (version >= DRW::AC1018 ? 5 : 4); ++mode) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        Writer writer(&stream, &header);
        const bool prepared = writer.prepareDwgClassManifest()
            && writer.writeFileHeaderStub() && writer.writeDwgHeader()
            && writer.writeDwgClasses();
        t.expect(prepared, "STANDARD STYLE preparation: " + label);
        if (!prepared) continue;
        DRW_Textstyle caller;
        caller.name = "STANDARD";
        caller.font = "caller-style";
        caller.setDwgCommonObjectState(0, mode == 4, false);
        if (mode == 2) caller.width = std::numeric_limits<double>::quiet_NaN();
        if (mode == 3) caller.xrefBlockHandle.code = DRW::DwgHardPointer;
        if (mode != 0)
            t.expect(writer.addTextstyle(caller) == DRW::DwgStandardTextStyleHandle,
                     "caller STANDARD STYLE registered: " + label);
        if (mode == 2) {
            const auto before = writer.buffer();
            t.expect(!writer.writeDwgObjects() && writer.buffer() == before
                         && output.str().empty(),
                     "invalid STANDARD STYLE rolls back without output: " + label);
            caller.width = 1.0;
            t.expect(writer.addTextstyle(caller) == DRW::DwgStandardTextStyleHandle,
                     "corrected STANDARD STYLE registered on same writer: " + label);
        }
        DRW_Line line;
        line.basePoint = DRW_Coord(1, 2, 3);
        line.secPoint = DRW_Coord(4, 5, 6);
        const bool objectsWritten = writer.writeDwgObjects();
        const auto completedObjects = writer.buffer();
        t.expect(objectsWritten && writer.writeDwgObjects()
                     && writer.buffer() == completedObjects,
                 "completed object section is idempotent: " + label);
        const bool published = objectsWritten && writer.encodeEntity(&line)
            && writer.emitDeferredBlockControl() && writer.finalizeHeaderHandseed()
            && writer.writeDwgHandles() && writer.writeSecondHeader() && writer.finalize();
        t.expect(published, "STANDARD STYLE complete publication: " + label);
        if (!published) continue;
        const auto file = output.str();
        std::vector<std::uint8_t> bytes(file.begin(), file.end());
        HeaderPublicationSink sink;
        dwgRW reader("");
        const bool read = reader.readBuffer(bytes.data(), bytes.size(), &sink, false);
        const bool missing = version >= DRW::AC1018 && (mode == 0 || mode == 4);
        t.expect(read && sink.standardStyles == 1u && sink.lines == 1u
                     && sink.standardStyleFlag == missing
                     && sink.standardStyleXrefCode == DRW::DwgHardPointer
                     && caller.xrefBlockHandle.code == (mode == 3 ? DRW::DwgHardPointer : 0u)
                     && sink.standardStyleXrefRef == 0u
                     && sink.standardStyleFont == (mode == 0 ? "txt" : "caller-style"),
                 "STANDARD STYLE source state and following LINE survive readback: " + label);
    }
}

template<class Writer>
void testLayerZeroDefaults(TestContext& t, DRW::Version version,
                           const std::string& label) {
    for (int mode = 0; mode < 4; ++mode) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        Writer writer(&stream, &header);
        const bool prepared = writer.prepareDwgClassManifest()
            && writer.writeFileHeaderStub() && writer.writeDwgHeader()
            && writer.writeDwgClasses();
        t.expect(prepared, "layer 0 preparation: " + label);
        if (!prepared) continue;
        DRW_Layer caller;
        caller.name = "0";
        caller.setDwgCommonObjectState(0, 0, false);
        if (mode == 2) caller.color = 300;
        if (mode == 3) caller.xrefBlockHandle.code = DRW::DwgHardPointer;
        if (mode != 0)
            t.expect(writer.addLayer(caller) == DRW::DwgLayer0Handle,
                     "caller layer 0 registered: " + label);
        if (mode == 2) {
            const auto before = writer.buffer();
            t.expect(!writer.writeDwgObjects() && writer.buffer() == before
                         && output.str().empty(),
                     "invalid layer 0 rolls back without output: " + label);
            caller.color = 7;
            t.expect(writer.addLayer(caller) == DRW::DwgLayer0Handle,
                     "corrected layer 0 registered on same writer: " + label);
        }
        DRW_Line line;
        line.basePoint = DRW_Coord(1, 2, 3);
        line.secPoint = DRW_Coord(4, 5, 6);
        const bool published = writer.writeDwgObjects() && writer.encodeEntity(&line)
            && writer.emitDeferredBlockControl() && writer.finalizeHeaderHandseed()
            && writer.writeDwgHandles() && writer.writeSecondHeader() && writer.finalize();
        t.expect(published, "layer 0 complete publication: " + label);
        if (!published) continue;
        const auto file = output.str();
        std::vector<std::uint8_t> bytes(file.begin(), file.end());
        HeaderPublicationSink sink;
        dwgRW reader("");
        const bool read = reader.readBuffer(bytes.data(), bytes.size(), &sink, false);
        const bool synthesized = mode == 0 && version >= DRW::AC1018;
        // R2000 also needs typed nulls on caller-supplied layer 0.
        const bool typedLayerPointers = mode == 0 || version == DRW::AC1015;
        const auto plotStyleNullRole = typedLayerPointers
            ? DRW::DwgHardPointer : DRW::DwgNullReference;
        const auto materialNullRole = typedLayerPointers && version >= DRW::AC1021
            ? DRW::DwgHardPointer : DRW::DwgNullReference;
        t.expect(read && sink.layerZeroCount == 1u && sink.lines == 1u
                     && sink.layerZeroFlag == (synthesized ? 1u : 0u)
                     && sink.layerZeroXrefCode
                         == ((typedLayerPointers || (mode == 3 && version >= DRW::AC1018))
                                 ? DRW::DwgHardPointer : 0u)
                     && sink.layerZeroXrefRef == 0u
                     && sink.layerZeroPlotStyle.ref64 == 0u
                     && sink.layerZeroMaterial.ref64 == 0u
                     && sink.layerZeroPlotStyle.size == 0u
                     && sink.layerZeroMaterial.size == 0u
                     && sink.layerZeroPlotStyle.rawCode == plotStyleNullRole
                     && sink.layerZeroMaterial.rawCode == materialNullRole,
                 "layer 0 source state and following LINE survive readback: " + label);
    }
}

template<class Writer>
void testBuiltinLtypeDefaults(TestContext& t, DRW::Version version,
                              const std::string& label) {
    for (int mode = 0; mode < 4; ++mode) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        Writer writer(&stream, &header);
        const bool prepared = writer.prepareDwgClassManifest()
            && writer.writeFileHeaderStub() && writer.writeDwgHeader()
            && writer.writeDwgClasses();
        t.expect(prepared, "builtin LTYPE preparation: " + label);
        if (!prepared) continue;
        DRW_LType caller;
        caller.name = "BYBLOCK";
        caller.setDwgCommonObjectState(0, 0, false);
        if (mode == 2) caller.alignment = 256;
        if (mode == 3) caller.xrefBlockHandle.code = DRW::DwgHardPointer;
        if (mode != 0)
            t.expect(writer.addLType(caller) == DRW::DwgLtypeByBlockHandle,
                     "caller BYBLOCK registered: " + label);
        if (mode == 2) {
            const auto before = writer.buffer();
            t.expect(!writer.writeDwgObjects() && writer.buffer() == before
                         && output.str().empty(),
                     "invalid BYBLOCK rolls back without output: " + label);
            caller.alignment = 65;
            t.expect(writer.addLType(caller) == DRW::DwgLtypeByBlockHandle,
                     "corrected BYBLOCK registered on same writer: " + label);
        }
        DRW_Line line;
        line.basePoint = DRW_Coord(1, 2, 3);
        line.secPoint = DRW_Coord(4, 5, 6);
        const bool published = writer.writeDwgObjects() && writer.encodeEntity(&line)
            && writer.emitDeferredBlockControl() && writer.finalizeHeaderHandseed()
            && writer.writeDwgHandles() && writer.writeSecondHeader() && writer.finalize();
        t.expect(published, "builtin LTYPE complete publication: " + label);
        if (!published) continue;
        const auto file = output.str();
        std::vector<std::uint8_t> bytes(file.begin(), file.end());
        HeaderPublicationSink sink;
        dwgRW reader("");
        const bool read = reader.readBuffer(bytes.data(), bytes.size(), &sink, false);
        bool exact = read && sink.lines == 1u;
        for (std::size_t i = 0; i < 3; ++i) {
            const bool synthesized = i != 0u || mode == 0;
            const bool typedCaller = i == 0u && mode == 3 && version >= DRW::AC1018;
            exact = exact && sink.ltypeCounts[i] == 1u
                && sink.ltypeFlags[i] == ((synthesized && version >= DRW::AC1018) ? 1u : 0u)
                && sink.ltypeXrefCodes[i] == ((synthesized || typedCaller) ? DRW::DwgHardPointer : 0u)
                && sink.ltypeXrefRefs[i] == 0u;
        }
        t.expect(exact, "builtin LTYPE source state and following LINE survive readback: " + label);
    }
    if (version == DRW::AC1015) {
        DRW_LType probe;
        dwgBufferW body, strings, handles;
        t.expect(DrwObjectEncodeTestAccess::encodeLtype(
                     probe, version, body, strings, handles, true)
                     && handles.data() == std::vector<std::uint8_t>({0x41u, 0x05u, 0x30u, 0x50u}),
                 "synthetic legacy LTYPE typed xdictionary and xref bytes: " + label);
        DRW_LType dash;
        dash.updateValues("TEST", "", 1, 1.0, {1.0});
        dash.shapeHandles.push_back(0x51u);
        dwgBufferW dashBody, dashStrings, dashHandles;
        t.expect(DrwObjectEncodeTestAccess::encodeLtype(
                     dash, version, dashBody, dashStrings, dashHandles, true)
                     && dashHandles.data() == std::vector<std::uint8_t>(
                         {0x41u, 0x05u, 0x30u, 0x50u, 0x51u, 0x51u}),
                 "legacy LTYPE typed slots preserve following dash handle: " + label);
        dwgBufferW publicBody, publicStrings, publicHandles;
        t.expect(probe.encodeDwg(version, &publicBody, &publicStrings, &publicHandles)
                     && publicHandles.data() == std::vector<std::uint8_t>({0x41u, 0x05u, 0x00u, 0x00u}),
                 "caller legacy LTYPE null bytes remain unchanged: " + label);
    }
}

template<class Writer>
void testActiveVportDefaults(TestContext& t, DRW::Version version,
                             const std::string& label) {
    for (int mode = 0; mode < 3; ++mode) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        Writer writer(&stream, &header);
        const bool prepared = writer.prepareDwgClassManifest()
            && writer.writeFileHeaderStub() && writer.writeDwgHeader()
            && writer.writeDwgClasses();
        t.expect(prepared, "*ACTIVE VPORT preparation: " + label);
        if (!prepared) continue;
        DRW_Vport caller;
        caller.name = "*ACTIVE";
        caller.setDwgCommonObjectState(0, 0, false);
        if (mode == 2) caller.height = std::numeric_limits<double>::quiet_NaN();
        if (mode != 0)
            t.expect(writer.addVport(caller), "caller *ACTIVE registered: " + label);
        if (mode == 2) {
            const auto before = writer.buffer();
            t.expect(!writer.writeDwgObjects() && writer.buffer() == before
                         && output.str().empty(),
                     "invalid *ACTIVE rolls back without output: " + label);
            caller.height = 5.0;
            t.expect(writer.addVport(caller), "corrected *ACTIVE registered on same writer: " + label);
        }
        DRW_Line line;
        line.basePoint = DRW_Coord(1, 2, 3);
        line.secPoint = DRW_Coord(4, 5, 6);
        const bool published = writer.writeDwgObjects() && writer.encodeEntity(&line)
            && writer.emitDeferredBlockControl() && writer.finalizeHeaderHandseed()
            && writer.writeDwgHandles() && writer.writeSecondHeader() && writer.finalize();
        t.expect(published, "*ACTIVE VPORT complete publication: " + label);
        if (!published) continue;
        const auto file = output.str();
        std::vector<std::uint8_t> bytes(file.begin(), file.end());
        HeaderPublicationSink sink;
        dwgRW reader("");
        const bool read = reader.readBuffer(bytes.data(), bytes.size(), &sink, false);
        const bool synthesized = mode == 0 && version >= DRW::AC1015;
        // The wire uses a typed hard null while the caller retains code 0.
        t.expect(read && sink.activeVports == 1u && sink.lines == 1u
                     && sink.activeVportFlag == ((synthesized && version >= DRW::AC1018) ? 1u : 0u)
                     && sink.activeVportXrefCode == DRW::DwgHardPointer
                     && caller.xrefBlockHandle.code == 0u
                     && sink.activeVportNamed == 0u && sink.activeVportBase == 0u,
                 "*ACTIVE caller state and following LINE survive readback: " + label);
    }
    if (version >= DRW::AC1015) {
        DRW_Vport probe;
        probe.setDwgCommonObjectState(0, version == DRW::AC1015 ? 0 : 1, false);
        dwgBufferW body, strings, handles;
        const bool encoded = DrwObjectEncodeTestAccess::encodeVport(
            probe, version, body, strings, handles, true);
        const std::vector<std::uint8_t> expected = version == DRW::AC1015
            ? std::vector<std::uint8_t>{0x41u, 0x08u, 0x30u, 0x50u, 0x50u, 0x50u}
            : version == DRW::AC1018
                ? std::vector<std::uint8_t>{0x41u, 0x08u, 0x50u, 0x50u, 0x50u}
                : std::vector<std::uint8_t>{0x41u, 0x08u, 0x50u, 0x40u, 0x50u,
                                            0x30u, 0x50u, 0x50u};
        t.expect(encoded && handles.data() == expected,
                 "*ACTIVE typed null handle bytes and ordering: " + label);
        if (version == DRW::AC1015) {
            dwgBufferW publicBody, publicStrings, publicHandles;
            t.expect(probe.encodeDwg(version, &publicBody, &publicStrings, &publicHandles)
                         && publicHandles.data() == std::vector<std::uint8_t>(
                             {0x41u, 0x08u, 0x00u, 0x00u, 0x00u, 0x00u}),
                     "caller VPORT public encoder retains legacy null slots: " + label);
        }
        if (version > DRW::AC1018) {
            dwgBufferW publicBody, publicStrings, publicHandles;
            t.expect(probe.encodeDwg(version, &publicBody, &publicStrings, &publicHandles)
                         && publicHandles.data() == std::vector<std::uint8_t>(
                             {0x41u,0x08u,0x00u,0x00u,0x00u,0x00u,0x00u,0x00u}),
                     "caller VPORT public encoder retains modern null slots: " + label);
            DRW_Vport referenced = probe;
            referenced.backgroundHandle = 0x21u;
            referenced.visualStyleHandle = 0x22u;
            referenced.m_sunHandle = 0x23u;
            dwgBufferW refBody, refStrings, refHandles;
            t.expect(DrwObjectEncodeTestAccess::encodeVport(
                         referenced, version, refBody, refStrings, refHandles, true)
                         && refHandles.data() == std::vector<std::uint8_t>(
                             {0x41u,0x08u,0x50u,0x41u,0x21u,0x51u,0x22u,
                              0x31u,0x23u,0x50u,0x50u}),
                     "typed VPORT preserves nonzero roles and following UCS slots: " + label);
            dwgBufferW ordinaryBody, ordinaryStrings, ordinaryHandles;
            t.expect(referenced.encodeDwg(version, &ordinaryBody, &ordinaryStrings, &ordinaryHandles)
                         && ordinaryHandles.data() == std::vector<std::uint8_t>(
                             {0x41u,0x08u,0x00u,0x41u,0x21u,0x51u,0x22u,
                              0x31u,0x23u,0x00u,0x00u}),
                     "caller VPORT preserves nonzero roles and following UCS slots: " + label);
        }
    }
}

template<class Writer>
void testMLeaderStyleHandles(TestContext& t, DRW::Version version) {
    for (const bool referenced : {false, true}) {
        DRW_Header header;
        Writer writer(nullptr, &header);
        DRW_MLeaderStyle style;
        style.handle = 0xA900u;
        style.parentHandle = 0xA601u;
        const bool omitExtension = referenced && version >= DRW::AC1018;
        style.setDwgCommonObjectState(0, omitExtension, false);
        if (referenced) {
            style.leaderLineTypeHandle.ref = DRW::DwgLtypeContinuousHandle;
            style.textStyleHandle.ref = DRW::DwgStandardTextStyleHandle;
        }
        const auto tail = [&](std::uint8_t extension, std::uint8_t pointer) {
            std::vector<std::uint8_t> bytes{0x42, 0xA6, 0x01};
            if (!omitExtension) bytes.push_back(extension);
            if (referenced) bytes.insert(bytes.end(), {0x51, 0x11, pointer, 0x51, 0x13, pointer});
            else bytes.insert(bytes.end(), 4, pointer);
            return bytes;
        };
        dwgBufferW body, strings, handles;
        t.expect(style.encodeDwg(version, &body, &strings, &handles) && handles.data() == tail(0, 0),
                 "standalone MLEADERSTYLE keeps generic nulls");
        std::uint16_t type = 0;
        t.expect(writer.registerMLeaderStyleObjectClass(style.handle)
                     && writer.getDwgClassInstanceClass(style.handle, type)
                     && writer.prepareDwgClassManifest() && writer.writeFileHeaderStub()
                     && writer.writeDwgHeader() && writer.writeDwgClasses() && writer.writeDwgObjects()
                     && (writer.findAppIdHandle("ACAD_MLEADERVER") != 0) == (version == DRW::AC1021)
                     && writer.writeMLeaderStyle(style) && style.extData.empty()
                     && writer.validateDwgClassInstanceCounts()
                     && DwgBlockRecordXrefWireTestAccess::handleTail(writer, style.handle, type, tail(0x30, 0x50)),
                 "MLEADERSTYLE extension and four hard pointer roles in file");
    }
}

void testMLeaderVersionEed(TestContext& t) {
    const std::string marker = "ACAD_MLEADERVER";
    const auto append = [](DRW_MLeaderStyle& style, int code, auto value) {
        return style.addExtData(std::make_unique<DRW_Variant>(code, value));
    };
    for (const int profile : {0, 1, 2, 3}) {
        const bool supplied = profile == 1;
        const bool legacy = profile >= 2;
        const bool withData = profile != 2;
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        dwgWriter21 writer(&stream, &header);
        DRW_Dictionary dictionary;
        dictionary.handle = 0xA601;
        dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        DRW_MLeaderStyle style;
        style.handle = 0xA900;
        style.parentHandle = dictionary.handle;
        style.styleVersion = legacy ? 1 : 2;
        style.textAngleType = legacy ? 0 : 1;
        style.alwaysAlignTextLeft = !legacy;
        style.textHeight = 2.5;
        style.textDefault = "Marker control";
        style.blockScale = {0.5, 1, 2};
        style.breakSize = 1.25;
        dictionary.m_entries.push_back({"Standard", style.handle});
        const bool ready = writer.registerDwgNamedObjectDictionaryEntry("ACAD_MLEADERSTYLE", dictionary.handle)
            && writer.registerMLeaderStyleObjectClass(style.handle, style.styleVersion)
            && writer.prepareDwgClassManifest() && writer.writeFileHeaderStub()
            && writer.writeDwgHeader() && writer.writeDwgClasses();
        DRW_AppId app;
        app.name = marker;
        app.unknown71 = 7;
        const auto existing = supplied ? writer.addAppId(app) : 0u;
        if (supplied) {
            t.expect(existing && append(style, 1001, marker) && append(style, 1070, 2),
                     "existing MLEADERSTYLE APPID and marker");
        } else if (!legacy) {
            DRW_Textstyle invalid;
            invalid.name = "STANDARD";
            invalid.width = std::numeric_limits<double>::quiet_NaN();
            const auto before = writer.buffer();
            t.expect(writer.addTextstyle(invalid) && !writer.writeDwgObjects()
                         && writer.buffer() == before && !writer.findAppIdHandle(marker),
                     "R2007 failed table emission rolls back synthesized APPID");
            invalid.width = 1.0;
            t.expect(writer.addTextstyle(invalid) != 0, "corrected STANDARD retries");
        }
        if (withData)
            t.expect(append(style, 1001, std::string("ACAD")) && append(style, 1000, std::string("kept")),
                     "unrelated MLEADERSTYLE EED");
        const bool written = ready && writer.writeDwgObjects() && writer.writeDictionary(dictionary)
            && writer.writeMLeaderStyle(style) && writer.validateDwgClassInstanceCounts()
            && writer.validateDwgClassInstanceFrames() && writer.emitDeferredBlockControl()
            && writer.finalizeHeaderHandseed() && writer.writeDwgHandles()
            && writer.writeSecondHeader() && writer.finalize();
        const auto appHandle = writer.findAppIdHandle(marker);
        t.expect(written && (appHandle != 0) == !legacy && (!supplied || appHandle == existing)
                     && style.extData.size() == (!withData ? 0u : supplied ? 4u : 2u),
                 "R2007 MLEADERSTYLE selects the expected marker without changing source EED");
        if (!written) continue;
        struct Sink final : dx_iface {
            Sink() { cData = &data; currentBlock = data.mBlock; }
            dx_data data;
        } sink;
        const auto file = output.str();
        std::vector<std::uint8_t> bytes(file.begin(), file.end());
        dwgRW reader("");
        const bool read = reader.readBuffer(bytes.data(), bytes.size(), &sink, false);
        t.expect(read && sink.data.mLeaderStyles.size() == 1u, "R2007 MLEADERSTYLE readback");
        if (!read || sink.data.mLeaderStyles.size() != 1u) continue;
        const auto& decoded = sink.data.mLeaderStyles.front();
        t.expect(decoded.styleVersion == style.styleVersion && decoded.parentHandle == dictionary.handle
                     && decoded.textDefault == style.textDefault && decoded.textHeight == 2.5
                     && decoded.textAngleType == style.textAngleType && decoded.alwaysAlignTextLeft == !legacy
                     && decoded.blockScale.x == 0.5 && decoded.blockScale.y == 1 && decoded.blockScale.z == 2
                     && decoded.breakSize == 1.25, "R2007 text and trailing block fields stay aligned");
        if (legacy) {
            t.expect(sink.data.appIds.size() == 1u && decoded.extData.size() == (withData ? 2u : 0u)
                         && (!withData || (decoded.extData[0] && decoded.extData[0]->stringEquals("ACAD")
                             && decoded.extData[1] && decoded.extData[1]->stringEquals("kept"))),
                     "unmarked legacy style preserves unrelated EED");
            continue;
        }
        t.expect(sink.data.appIds.size() == 2u
                     && std::any_of(sink.data.appIds.begin(), sink.data.appIds.end(), [&](const auto& id) {
                         return id.name == marker && id.handle == appHandle && (!supplied || id.unknown71 == 7);
                     }), "R2007 marker resolves to the one registered APPID and preserves metadata");
        const auto& data = decoded.extData;
        const auto m = supplied ? 0u : 2u;
        t.expect(decoded.parentHandle == dictionary.handle && decoded.textAngleType == 1
                     && decoded.alwaysAlignTextLeft && decoded.pendingAppIdResolutions.empty()
                     && data.size() == 4u && std::none_of(data.begin(), data.end(), [](auto* v) { return !v; })
                     && data[m]->code() == 1001 && data[m]->stringEquals(marker)
                     && data[m + 1]->code() == 1070 && data[m + 1]->type() == DRW_Variant::INTEGER
                     && data[m + 1]->i_val() == 2 && data[2 - m]->stringEquals("ACAD")
                     && data[3 - m]->stringEquals("kept"), "R2007 marker order, value and text fields");
    }
    for (int mode = 0; mode < 8; ++mode) {
        DRW_Header header;
        dwgWriter21 writer(nullptr, &header);
        DRW_MLeaderStyle style;
        style.handle = 0xA900;
        if (mode == 0) {
            const auto before = writer.checkpointCompoundWrite();
            t.expect(writer.registerMLeaderStyleObjectClass(style.handle), "stage marker for rollback");
            writer.rollbackCompoundWrite(before);
            DRW_UnsupportedObject raw;
            raw.m_handle = style.handle;
            raw.m_className = "AcDbMLeaderStyle";
            raw.m_recordName = "MLEADERSTYLE";
            raw.m_isCustomClass = true;
            raw.m_objectType = DRW_MLeaderStyle::kDwgClassNum;
            t.expect(writer.registerRawObjectClass(raw), "R2007 raw MLEADERSTYLE class");
        } else if (mode == 7) {
            style.styleVersion = 1;
            t.expect(writer.registerMLeaderStyleObjectClass(style.handle, style.styleVersion),
                     "unmarked R2007 legacy MLEADERSTYLE class");
        } else {
            t.expect(writer.registerMLeaderStyleObjectClass(style.handle), "R2007 typed MLEADERSTYLE class");
            bool ok = append(style, 1001, marker);
            if (mode != 1) ok = ok && append(style, 1070, mode == 2 ? 1 : 2);
            if (mode == 3) ok = ok && append(style, 1001, std::string("acad_mleaderver")) && append(style, 1070, 2);
            if (mode == 4) ok = ok && append(style, 1070, 2);
            if (mode == 5) style.styleVersion = 1;
            if (mode == 6) style.styleVersion = 3;
            t.expect(ok, "malformed marker prepared");
        }
        t.expect(writer.prepareDwgClassManifest() && writer.writeFileHeaderStub()
                     && writer.writeDwgHeader() && writer.writeDwgClasses() && writer.writeDwgObjects()
                     && (writer.findAppIdHandle(marker) != 0u) == (mode > 0 && mode < 7),
                 "only typed R2007 version 2 requests the marker APPID");
        if (mode == 7) {
            t.expect(writer.writeMLeaderStyle(style) && writer.validateDwgClassInstanceCounts(),
                     "unmarked R2007 version 1 stays unmarked");
            continue;
        }
        const auto before = writer.buffer();
        t.expect(!writer.writeMLeaderStyle(style) && writer.hasObjectEedWriteFailure()
                     && writer.buffer() == before && !writer.validateDwgClassInstanceCounts(),
                 "unresolved, duplicate or conflicting R2007 marker refuses before frame publication");
    }
}

template<class Writer>
void testAcadAppIdDefaults(TestContext& t, DRW::Version version,
                           const std::string& label) {
    for (int mode = 0; mode < (version >= DRW::AC1018 ? 3 : 2); ++mode) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        Writer writer(&stream, &header);
        const bool prepared = writer.prepareDwgClassManifest()
            && writer.writeFileHeaderStub() && writer.writeDwgHeader()
            && writer.writeDwgClasses();
        t.expect(prepared, "ACAD APPID preparation: " + label);
        if (!prepared) continue;
        DRW_AppId caller;
        caller.name = "CUSTOM_APP";
        caller.unknown71 = 7u;
        caller.setDwgCommonObjectState(0, mode == 2, false);
        const auto handle = writer.addAppId(caller);
        t.expect(handle != 0u, "caller APPID registered: " + label);
        if (mode == 1) {
            DRW_Textstyle invalid;
            invalid.name = "STANDARD";
            invalid.width = std::numeric_limits<double>::quiet_NaN();
            t.expect(writer.addTextstyle(invalid) == DRW::DwgStandardTextStyleHandle,
                     "invalid retry style registered: " + label);
            const auto before = writer.buffer();
            t.expect(!writer.writeDwgObjects() && writer.buffer() == before
                         && output.str().empty(),
                     "APPID phase failure rolls back without output: " + label);
            invalid.width = 1.0;
            t.expect(writer.addTextstyle(invalid) == DRW::DwgStandardTextStyleHandle,
                     "corrected retry style registered: " + label);
        }
        DRW_Line line;
        line.basePoint = DRW_Coord(1, 2, 3);
        line.secPoint = DRW_Coord(4, 5, 6);
        const bool written = writer.writeDwgObjects();
        std::vector<std::uint8_t> tail{0x41u, DRW::DwgAppIdControlHandle};
        if (mode != 2) tail.push_back(0x30u);
        tail.push_back(0x50u);
        t.expect(written && DwgBlockRecordXrefWireTestAccess::handleTail(
                     writer, handle, DRW::DwgAppIdObjectType, tail),
                 "caller APPID control, extension and xref handle bytes: " + label);
        const bool published = written && writer.encodeEntity(&line)
            && writer.emitDeferredBlockControl() && writer.finalizeHeaderHandseed()
            && writer.writeDwgHandles() && writer.writeSecondHeader() && writer.finalize();
        t.expect(published, "ACAD APPID complete publication: " + label);
        if (!published) continue;
        const auto file = output.str();
        std::vector<std::uint8_t> bytes(file.begin(), file.end());
        HeaderPublicationSink sink;
        dwgRW reader("");
        const bool read = reader.readBuffer(bytes.data(), bytes.size(), &sink, false);
        t.expect(read && sink.acadAppIds == 1u && sink.customAppIds == 1u
                     && sink.acadAppIdFlag == (version >= DRW::AC1018 ? 1u : 0u)
                     && sink.customAppIdFlag == (mode == 2) && sink.customAppIdUnknown == 7u
                     && sink.lines == 1u,
                 "synthetic and caller APPID state with following LINE: " + label);
    }
    if (version >= DRW::AC1015) {
        DRW_AppId probe;
        probe.name = "ACAD";
        probe.setDwgCommonObjectState(0, version == DRW::AC1015 ? 0 : 1, false);
        dwgBufferW body, strings, handles;
        const bool encoded = DrwObjectEncodeTestAccess::encodeAppId(
            probe, version, body, strings, handles, true);
        const std::vector<std::uint8_t> expected = version == DRW::AC1015
            ? std::vector<std::uint8_t>{0x41u, 0x09u, 0x30u, 0x50u}
            : std::vector<std::uint8_t>{0x41u, 0x09u, 0x50u};
        t.expect(encoded && handles.data() == expected,
                 "synthetic ACAD APPID typed xdictionary and xref bytes: " + label);
        DRW_AppId ordinary;
        ordinary.name = "CUSTOM_APP";
        dwgBufferW otherBody, otherStrings, otherHandles;
        t.expect(ordinary.encodeDwg(version, &otherBody, &otherStrings, &otherHandles)
                     && otherHandles.data() == std::vector<std::uint8_t>({0x41u,0x09u,0x00u,0x00u}),
                 "caller APPID public encoder retains legacy null bytes: " + label);
    }
}

template<class Writer>
void testStandardDimstyleDefaults(TestContext& t, DRW::Version version,
                                  const std::string& label) {
    for (int mode = 0; mode < 8; ++mode) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        if (mode == 6) header.addStr("$TEXTSTYLE", "CUSTOM", 7);
        Writer writer(&stream, &header);
        const bool prepared = writer.prepareDwgClassManifest()
            && writer.writeFileHeaderStub() && writer.writeDwgHeader()
            && writer.writeDwgClasses();
        t.expect(prepared, "STANDARD DIMSTYLE preparation: " + label);
        if (!prepared) continue;
        DRW_Dimstyle caller;
        caller.name = "STANDARD";
        caller.setDwgCommonObjectState(0, mode == 2 ? 1u : 0u, false);
        caller.dimtxstyH.ref = mode == 5 ? 0u : DRW::DwgStandardTextStyleHandle;
        if (mode == 6) {
            DRW_Textstyle standard;
            standard.name = "STANDARD";
            standard.font = "caller-standard.shx";
            DRW_Textstyle custom;
            custom.name = "CUSTOM";
            t.expect(writer.addTextstyle(standard) == DRW::DwgStandardTextStyleHandle
                         && writer.addTextstyle(custom) != 0u,
                     "caller styles registered for synthetic DIMSTYLE: " + label);
        }
        if (mode == 4) {
            caller.reactorHandles.push_back(DRW::DwgLayer0Handle);
            caller.xDictHandle = DRW::DwgAcadGroupDictionaryHandle;
        }
        if (mode == 3) caller.dimscale = std::numeric_limits<double>::quiet_NaN();
        if (mode != 0 && mode != 6 && mode != 7)
            t.expect(writer.addDimstyle(caller) == DRW::DwgStandardDimstyleHandle,
                     "caller STANDARD DIMSTYLE registered: " + label);
        if (mode == 7) {
            DRW_Textstyle invalid;
            invalid.name = "STANDARD";
            invalid.width = std::numeric_limits<double>::quiet_NaN();
            t.expect(writer.addTextstyle(invalid) == DRW::DwgStandardTextStyleHandle,
                     "invalid target style registered: " + label);
            const auto before = writer.buffer();
            t.expect(!writer.writeDwgObjects() && writer.buffer() == before
                         && output.str().empty(),
                     "invalid target style rolls back without output: " + label);
            invalid.width = 1.0;
            t.expect(writer.addTextstyle(invalid) == DRW::DwgStandardTextStyleHandle,
                     "corrected target style registered on same writer: " + label);
        }
        if (mode == 3) {
            const auto before = writer.buffer();
            t.expect(!writer.writeDwgObjects() && writer.buffer() == before
                         && output.str().empty(),
                     "invalid STANDARD DIMSTYLE rolls back without output: " + label);
            caller.dimscale = 1.0;
            t.expect(writer.addDimstyle(caller) == DRW::DwgStandardDimstyleHandle,
                     "corrected STANDARD DIMSTYLE registered on same writer: " + label);
        }
        DRW_Line line;
        line.basePoint = DRW_Coord(1, 2, 3);
        line.secPoint = DRW_Coord(4, 5, 6);
        const bool published = writer.writeDwgObjects() && writer.encodeEntity(&line)
            && writer.emitDeferredBlockControl() && writer.finalizeHeaderHandseed()
            && writer.writeDwgHandles() && writer.writeSecondHeader() && writer.finalize();
        t.expect(published, "STANDARD DIMSTYLE complete publication: " + label);
        if (!published) continue;
        const auto file = output.str();
        std::vector<std::uint8_t> bytes(file.begin(), file.end());
        HeaderPublicationSink sink;
        dwgRW reader("");
        const bool read = reader.readBuffer(bytes.data(), bytes.size(), &sink, false);
        const bool syntheticRecord = mode == 0 || mode == 6 || mode == 7;
        const bool synthesized = syntheticRecord && version >= DRW::AC1015;
        const auto expectedFlag = version >= DRW::AC1018 && (syntheticRecord || mode == 2) ? 1u : 0u;
        const auto expectedStyle = mode == 5 || (syntheticRecord && version != DRW::AC1015)
            ? 0u : DRW::DwgStandardTextStyleHandle;
        t.expect(read && sink.standardDimstyles == 1u && sink.lines == 1u
                     && sink.standardDimFlag == expectedFlag
                     && sink.standardDimTextStyle == expectedStyle
                     && sink.standardDimTextCode == ((expectedStyle != 0 || synthesized) ? DRW::DwgHardPointer : 0u)
                     && (mode != 6 || (sink.currentNames[1] == "CUSTOM"
                                          && sink.standardStyleFont == "caller-standard.shx"))
                     && (version != DRW::AC1015 || !syntheticRecord
                         || (sink.standardStyles == 1u
                             && sink.standardStyleHandle == sink.standardDimTextStyle))
                     && sink.standardDimArrowCode == (synthesized ? DRW::DwgHardPointer : 0u)
                     && sink.standardDimReactors == (mode == 4
                            ? std::vector<std::uint32_t>{DRW::DwgLayer0Handle}
                            : std::vector<std::uint32_t>{})
                     && sink.standardDimXdict == (mode == 4 ? DRW::DwgAcadGroupDictionaryHandle : 0u),
                 "STANDARD DIMSTYLE common state and following LINE: " + label);
    }
    if (version >= DRW::AC1015) {
        DRW_Dimstyle probe;
        probe.setDwgCommonObjectState(0, version == DRW::AC1015 ? 0 : 1, false);
        if (version == DRW::AC1015) probe.dimtxstyH.ref = DRW::DwgStandardTextStyleHandle;
        dwgBufferW body, strings, handles;
        const bool encoded = DrwObjectEncodeTestAccess::encodeDimstyle(
            probe, version, body, strings, handles, true);
        std::vector<std::uint8_t> expected{0x41u,0x0au};
        if (version == DRW::AC1015) {
            expected.insert(expected.end(), {0x30u, 0x50u, 0x51u, 0x13u,
                                             0x50u, 0x50u, 0x50u, 0x50u});
        } else {
            expected.insert(expected.end(), version >= DRW::AC1021 ? 9u : 6u, 0x50u);
        }
        t.expect(encoded && handles.data() == expected,
                 "synthetic DIMSTYLE exact typed null handles: " + label);
    }
    for (unsigned flag : {0u, 1u}) {
        DRW_Dimstyle caller;
        caller.setDwgCommonObjectState(1, static_cast<std::uint8_t>(flag), false);
        caller.reactorHandles.push_back(0x70u);
        caller.xDictHandle = flag == 0u ? 0x71u : 0u;
        caller.dimtxstyH.ref = 0x13u;
        dwgBufferW body, strings, handles;
        const bool encoded = caller.encodeDwg(version, &body, &strings, &handles);
        std::vector<std::uint8_t> expected{0x41u,0x0au,0x41u,0x70u};
        if (version < DRW::AC1018 || flag == 0u) {
            if (flag == 0u) { expected.push_back(0x31u); expected.push_back(0x71u); }
            else expected.push_back(0x00u);
        }
        expected.push_back(0x00u); expected.push_back(0x51u); expected.push_back(0x13u);
        expected.insert(expected.end(), version >= DRW::AC1021 ? 7u : 4u, 0x00u);
        t.expect(encoded && handles.data() == expected,
                 "caller DIMSTYLE reactor/xdictionary/refs alignment: " + label);
    }
}

void testSyntheticRootDictionaryNullRoles(TestContext& t) {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const bool typed : {false, true}) {
            DRW_Dictionary root;
            root.parentHandle = 0u;
            root.setDwgCommonObjectState(0, 0, false);
            root.m_entries = {{"EMPTY", 0u}, {"ACAD_GROUP", DRW::DwgAcadGroupDictionaryHandle}};
            dwgBufferW body, strings, handles;
            const bool encoded = DrwObjectEncodeTestAccess::encodeDictionary(
                root, version, body, strings, handles, typed);
            const std::vector<std::uint8_t> expected{
                static_cast<std::uint8_t>(version >= DRW::AC1018 || typed ? 0x40u : 0x00u),
                static_cast<std::uint8_t>(typed ? 0x30u : 0x00u),
                static_cast<std::uint8_t>(typed ? 0x20u : 0x00u), 0x21u, 0x0du};
            t.expect(encoded && handles.data() == expected,
                     "DICTIONARY parent, extension, empty item and following entry " + std::to_string(version)
                         + (typed ? " file" : " standalone"));
        }
    }
}

void testLegacySyntheticTableNullRoles(TestContext& t) {
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        for (const bool synthetic : {false, true}) {
            const bool typed = synthetic && version == DRW::AC1015;
            DRW_Layer layer;
            layer.name = "0";
            layer.plotStyleHandle.ref = 0x71u;
            layer.lTypeH.ref = 0x72u;
            dwgBufferW layerBody, layerStrings, layerHandles;
            const bool layerEncoded = DrwObjectEncodeTestAccess::encodeLayer(
                layer, version, layerBody, layerStrings, layerHandles, synthetic);
            std::vector<std::uint8_t> layerExpected{0x41u,0x02u,
                static_cast<std::uint8_t>(typed ? 0x30u : 0x00u),
                static_cast<std::uint8_t>(typed ? 0x50u : 0x00u),0x51u,0x71u};
            if (version > DRW::AC1018)
                layerExpected.push_back(synthetic ? 0x50u : 0x00u);
            layerExpected.push_back(0x51u); layerExpected.push_back(0x72u);
            if (version >= DRW::AC1027)
                layerExpected.push_back(synthetic ? 0x50u : 0x00u);
            t.expect(layerEncoded && layerHandles.data() == layerExpected,
                     "synthetic/caller LAYER nulls and following refs");
        }
        for (unsigned mode = 0; mode < 3; ++mode) {
            const bool file = mode == 1, explicitNull = mode == 2;
            DRW_Textstyle style;
            style.name = "STANDARD";
            if (explicitNull) style.xrefBlockHandle.code = DRW::DwgHardPointer;
            dwgBufferW body, strings, handles;
            const bool encoded = file
                ? DrwObjectEncodeTestAccess::encodeTextstyle(style, version, body, strings, handles, true)
                : style.encodeDwg(version, &body, &strings, &handles);
            const std::vector<std::uint8_t> expected{0x41u, 0x03u,
                static_cast<std::uint8_t>(file ? 0x30u : 0u),
                static_cast<std::uint8_t>(file || (explicitNull && version >= DRW::AC1018) ? 0x50u : 0u)};
            t.expect(encoded && handles.data() == expected, "STYLE file and standalone null roles");
        }
    }
}

void testHeaderPackedFlags(TestContext& t);

void testHeaderWriters(TestContext& t) {
#ifdef _WIN32
    std::cerr << "DWG matrix: header packed flags begin\n";
#endif
    testHeaderPackedFlags(t);
#ifdef _WIN32
    std::cerr << "DWG matrix: header packed flags complete\n";
#endif
    testLegacySyntheticTableNullRoles(t);
    testSyntheticRootDictionaryNullRoles(t);
    testStandardDimstyleDefaults<dwgWriter15>(t, DRW::AC1015, "AC1015");
    testStandardDimstyleDefaults<dwgWriter18>(t, DRW::AC1018, "AC1018");
    testStandardDimstyleDefaults<dwgWriter21>(t, DRW::AC1021, "AC1021");
    testStandardDimstyleDefaults<dwgWriter24>(t, DRW::AC1024, "AC1024");
    testStandardDimstyleDefaults<dwgWriter27>(t, DRW::AC1027, "AC1027");
    testStandardDimstyleDefaults<dwgWriter32>(t, DRW::AC1032, "AC1032");
    testMLeaderVersionEed(t);
    testMLeaderStyleHandles<dwgWriter15>(t, DRW::AC1015);
    testMLeaderStyleHandles<dwgWriter18>(t, DRW::AC1018);
    testMLeaderStyleHandles<dwgWriter21>(t, DRW::AC1021);
    testMLeaderStyleHandles<dwgWriter24>(t, DRW::AC1024);
    testMLeaderStyleHandles<dwgWriter27>(t, DRW::AC1027);
    testMLeaderStyleHandles<dwgWriter32>(t, DRW::AC1032);
    testAcadAppIdDefaults<dwgWriter15>(t, DRW::AC1015, "AC1015");
    testAcadAppIdDefaults<dwgWriter18>(t, DRW::AC1018, "AC1018");
    testAcadAppIdDefaults<dwgWriter21>(t, DRW::AC1021, "AC1021");
    testAcadAppIdDefaults<dwgWriter24>(t, DRW::AC1024, "AC1024");
    testAcadAppIdDefaults<dwgWriter27>(t, DRW::AC1027, "AC1027");
    testAcadAppIdDefaults<dwgWriter32>(t, DRW::AC1032, "AC1032");
    testActiveVportDefaults<dwgWriter15>(t, DRW::AC1015, "AC1015");
    testActiveVportDefaults<dwgWriter18>(t, DRW::AC1018, "AC1018");
    testActiveVportDefaults<dwgWriter21>(t, DRW::AC1021, "AC1021");
    testActiveVportDefaults<dwgWriter24>(t, DRW::AC1024, "AC1024");
    testActiveVportDefaults<dwgWriter27>(t, DRW::AC1027, "AC1027");
    testActiveVportDefaults<dwgWriter32>(t, DRW::AC1032, "AC1032");
    testBuiltinLtypeDefaults<dwgWriter15>(t, DRW::AC1015, "AC1015");
    testBuiltinLtypeDefaults<dwgWriter18>(t, DRW::AC1018, "AC1018");
    testBuiltinLtypeDefaults<dwgWriter21>(t, DRW::AC1021, "AC1021");
    testBuiltinLtypeDefaults<dwgWriter24>(t, DRW::AC1024, "AC1024");
    testBuiltinLtypeDefaults<dwgWriter27>(t, DRW::AC1027, "AC1027");
    testBuiltinLtypeDefaults<dwgWriter32>(t, DRW::AC1032, "AC1032");
    testLayerZeroDefaults<dwgWriter15>(t, DRW::AC1015, "AC1015");
    testLayerZeroDefaults<dwgWriter18>(t, DRW::AC1018, "AC1018");
    testLayerZeroDefaults<dwgWriter21>(t, DRW::AC1021, "AC1021");
    testLayerZeroDefaults<dwgWriter24>(t, DRW::AC1024, "AC1024");
    testLayerZeroDefaults<dwgWriter27>(t, DRW::AC1027, "AC1027");
    testLayerZeroDefaults<dwgWriter32>(t, DRW::AC1032, "AC1032");
    testStandardStyleDefaults<dwgWriter15>(t, DRW::AC1015, "AC1015");
    testStandardStyleDefaults<dwgWriter18>(t, DRW::AC1018, "AC1018");
    testStandardStyleDefaults<dwgWriter21>(t, DRW::AC1021, "AC1021");
    testStandardStyleDefaults<dwgWriter24>(t, DRW::AC1024, "AC1024");
    testStandardStyleDefaults<dwgWriter27>(t, DRW::AC1027, "AC1027");
    testStandardStyleDefaults<dwgWriter32>(t, DRW::AC1032, "AC1032");
    testHeaderWriterSealing<dwgWriter15>(t, "AC1015");
    testHeaderWriterSealing<dwgWriter18>(t, "AC1018");
    testHeaderWriterSealing<dwgWriter21>(t, "AC1021");
    testHeaderWriterSealing<dwgWriter24>(t, "AC1024");
    testHeaderWriterSealing<dwgWriter27>(t, "AC1027");
    testHeaderWriterSealing<dwgWriter32>(t, "AC1032");
}

template <typename AddScalar, typename AddUcs, typename AddDimension>
void testHeaderAdapterRoundTrips(
    TestContext& t, const AddScalar& addModernHeaderScalar,
    const AddUcs& addOrthographicUcs,
    const AddDimension& addModernDimensionField,
    const std::array<const char*, 18>& modernOrthographicUcs,
    const std::array<const char*, 7>& modernDimensionFields) {
    const auto legacyPath = std::filesystem::temp_directory_path()
        / ("libdxfrw-legacy-header-flags-"
           + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())
           + ".dxf");
    for (const bool binary : {false, true})
    for (const char* name : {"$PELLIPSE", "PELLIPSE"}) {
        dx_data data;
        dx_iface adapter;
        data.headerC.addInt(name, 1, 70);
        { std::ofstream output(legacyPath, std::ios::binary); output << "preserve"; }
        const bool refused = !adapter.fileExport(legacyPath.string(), DRW::AC1009,
                                                 binary, &data, false);
        std::ifstream input(legacyPath, std::ios::binary);
        const bool unchanged = std::string(std::istreambuf_iterator<char>(input), {}) == "preserve";
        input.close();
        data.headerC.addInt(name, 0, 70);
        const bool retried = adapter.fileExport(legacyPath.string(), DRW::AC1009,
                                                binary, &data, false);
        t.expect(refused && unchanged && retried,
                 "R12 adapter preserves the destination and retries after correcting PELLIPSE");
    }
    for (const bool binary : {false, true}) {
        dx_data data;
        dx_iface adapter;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        dxfRW writer(legacyPath.string().c_str());
        adapter.dxfW = &writer;
        data.headerC.addInt("PELLIPSE", 0, 70);
        const bool saved = writer.write(&adapter, DRW::AC1009, binary);
        const auto omission = writer.leftOut().find("PELLIPSE (not in this DXF version)");
        const bool reported = omission != writer.leftOut().end() && omission->second == 1u;
        data.headerC = DRW_Header{};
        const bool next = writer.write(&adapter, DRW::AC1009, binary);
        t.expect(saved && reported && next && writer.leftOut().empty(),
                 "R12 reports an explicit zero PELLIPSE omission and clears it on the next export");
        data.headerC.addInt("$PELLIPSE", 1, 70);
        const bool modern = writer.write(&adapter, DRW::AC1014, binary);
        t.expect(modern && writer.leftOut().empty(),
                 "R14 retains PELLIPSE without reporting an omission");
        adapter.dxfW = nullptr;
    }
    const std::array<std::pair<const char*, int>, 8> legacyGuardedFields{{
        {"$EXTNAMES", 290}, {"$PSTYLEMODE", 290}, {"$OLESTARTUP", 290},
        {"$LWDISPLAY", 290}, {"$XEDIT", 290}, {"$CELWEIGHT", 370},
        {"$ENDCAPS", 280}, {"$JOINSTYLE", 280}}};
    for (const bool binary : {false, true})
    for (const auto& field : legacyGuardedFields) {
        dx_data data;
        dx_iface adapter;
        data.headerC.addInt(field.first, 0, field.second);
        { std::ofstream output(legacyPath, std::ios::binary); output << "preserve"; }
        const bool refused = !adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        std::ifstream input(legacyPath, std::ios::binary);
        const bool unchanged = std::string(std::istreambuf_iterator<char>(input), {}) == "preserve";
        input.close();
        data.headerC = DRW_Header{};
        const bool retried = adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        t.expect(refused && unchanged && retried,
                 "R14 adapter preserves the destination and retries after removing an explicit flag");
    }
    for (const bool binary : {false, true}) for (unsigned field = 0; field != 6u; ++field) {
        dx_data data;
        dx_iface adapter;
        addModernHeaderScalar(data.headerC, field);
        { std::ofstream output(legacyPath, std::ios::binary); output << "preserve"; }
        const bool refused = !adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        std::ifstream input(legacyPath, std::ios::binary);
        const bool unchanged = std::string(std::istreambuf_iterator<char>(input), {}) == "preserve";
        input.close();
        data.headerC = DRW_Header{};
        const bool retried = adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        t.expect(refused && unchanged && retried,
                 "R14 adapter preserves the destination and retries after removing an explicit scalar");
    }
    for (const bool binary : {false, true})
    for (unsigned field = 0; field != modernOrthographicUcs.size(); ++field) {
        dx_data data;
        dx_iface adapter;
        addOrthographicUcs(data.headerC, field);
        { std::ofstream output(legacyPath, std::ios::binary); output << "preserve"; }
        const bool refused = !adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        std::ifstream input(legacyPath, std::ios::binary);
        const bool unchanged = std::string(std::istreambuf_iterator<char>(input), {}) == "preserve";
        input.close();
        data.headerC = DRW_Header{};
        const bool retried = adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        t.expect(refused && unchanged && retried,
                 "R14 adapter preserves the destination and retries after removing an orthographic UCS setting");
    }
    for (const bool binary : {false, true})
    for (unsigned field = 0; field != modernDimensionFields.size(); ++field) {
        dx_data data;
        dx_iface adapter;
        addModernDimensionField(data.headerC, field);
        { std::ofstream output(legacyPath, std::ios::binary); output << "preserve"; }
        const bool refused = !adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        std::ifstream input(legacyPath, std::ios::binary);
        const bool unchanged = std::string(std::istreambuf_iterator<char>(input), {}) == "preserve";
        input.close();
        data.headerC = DRW_Header{};
        const bool retried = adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        t.expect(refused && unchanged && retried,
                 "R14 adapter preserves the destination and retries after removing a newer dimension setting");
    }
    for (const bool binary : {false, true}) {
        dx_data data;
        dx_iface adapter;
        data.headerC.addInt("$DIMATFIT", 1, 70);
        data.headerC.addInt("$DIMTMOVE", 2, 70);
        { std::ofstream output(legacyPath, std::ios::binary); output << "preserve"; }
        const bool refused = !adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        std::ifstream input(legacyPath, std::ios::binary);
        const bool unchanged = std::string(std::istreambuf_iterator<char>(input), {}) == "preserve";
        input.close();
        data.headerC.addInt("$DIMATFIT", 3, 70);
        const bool retried = adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        t.expect(refused && unchanged && retried,
                 "R14 dimension fit refuses an unrepresentable combination and retries after correction");
    }
    for (const bool binary : {false, true}) {
        dx_data data;
        dx_iface adapter;
        data.headerC.addInt("DIMFRAC", 0, 70);
        data.headerC.addInt("$DIMFRAC", 0, 70);
        { std::ofstream output(legacyPath, std::ios::binary); output << "preserve"; }
        const bool refused = !adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        std::ifstream input(legacyPath, std::ios::binary);
        const bool unchanged = std::string(std::istreambuf_iterator<char>(input), {}) == "preserve";
        input.close();
        data.headerC = DRW_Header{};
        data.headerC.addInt("DIMFRAC", 0, 70);
        const bool retried = adapter.fileExport(legacyPath.string(), DRW::AC1014,
                                                binary, &data, false);
        t.expect(refused && unchanged && retried,
                 "R14 dimension aliases refuse ambiguity and retry after correction");
    }
    const auto legacyResavePath = legacyPath.parent_path()
        / (legacyPath.stem().string() + "-again.dxf");
    const auto hasRootOwner = [](const std::filesystem::path& path, bool binary) {
        std::ifstream input(path, std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(input)), {});
        if (binary) {
            const std::string record = std::string("\0\0", 2) + "DICTIONARY"
                + std::string("\0\5\0", 3) + "C"
                + std::string("\0\x4a\x01", 3) + "0" + std::string("\0", 1);
            return bytes.find(record) != std::string::npos;
        }
        std::istringstream lines(bytes);
        std::string code, value;
        const auto stripCarriageReturn = [](std::string& text) {
            if (!text.empty() && text.back() == '\r') text.pop_back();
        };
        while (std::getline(lines, code) && std::getline(lines, value)) {
            stripCarriageReturn(value);
            if (code.find_first_not_of(" \t\r") == std::string::npos)
                return false;
            if (std::stoi(code) != 0 || value != "DICTIONARY")
                continue;
            std::string handleCode, handle, ownerCode, owner;
            if (!std::getline(lines, handleCode) || !std::getline(lines, handle)
                || !std::getline(lines, ownerCode) || !std::getline(lines, owner))
                return false;
            stripCarriageReturn(handle);
            stripCarriageReturn(owner);
            if (std::stoi(handleCode) == 5 && handle == "C")
                return std::stoi(ownerCode) == 330 && owner == "0";
        }
        return false;
    };
    for (const bool binary : {false, true}) {
        dx_data sourceData, importedData, reopenedData;
        dx_iface writer, reader;
        writer.cData = &sourceData;
        writer.currentBlock = sourceData.mBlock;
        sourceData.headerC.addCoord("$UCSORG", DRW_Coord(10., 20., 0.), 10);
        sourceData.headerC.addCoord("$PUCSORG", DRW_Coord(4., 5., 0.), 10);
        sourceData.headerC.addInt(binary ? "DIMLUNIT" : "$DIMLUNIT", 4, 70);
        sourceData.headerC.addInt(binary ? "DIMFRAC" : "$DIMFRAC", 2, 70);
        sourceData.headerC.addInt(binary ? "DIMATFIT" : "$DIMATFIT", 3, 70);
        sourceData.headerC.addInt(binary ? "DIMTMOVE" : "$DIMTMOVE", 1, 70);
        sourceData.headerC.addInt("$DIMDEC", 4, 70);
        sourceData.headerC.addInt("$DIMJUST", 2, 70);
        sourceData.headerC.addInt("$PELLIPSE", 1, 70);
        DRW_Line line;
        line.basePoint = {1., 2., 0.};
        line.secPoint = {3., 5., 0.};
        writer.addLine(line);
        const bool saved = writer.fileExport(legacyPath.string(), DRW::AC1014,
                                             binary, &sourceData, false);
        const bool imported = saved && reader.fileImport(legacyPath.string(), &importedData, false);
        const bool resaved = imported && writer.fileExport(legacyResavePath.string(), DRW::AC1014,
                                                          binary, &importedData, false);
        const bool reopened = resaved && reader.fileImport(legacyResavePath.string(), &reopenedData, false);
        t.expect(saved && resaved && hasRootOwner(legacyPath, binary)
                     && hasRootOwner(legacyResavePath, binary),
                 "generated and reimported R14 root dictionaries carry a null owner");
        const auto* result = reopened && reopenedData.mBlock->ent.size() == 1u
            ? dynamic_cast<const DRW_Line*>(reopenedData.mBlock->ent.front()) : nullptr;
        t.expect(result != nullptr && result->basePoint.x == 1. && result->basePoint.y == 2.
                     && result->secPoint.x == 3. && result->secPoint.y == 5.,
                 "generated R14 LINE survives save, import, resave and reopen");
        for (const auto& field : {std::pair<const char*, DRW_Coord>{"$UCSORG", {10., 20., 0.}},
                                  {"$PUCSORG", {4., 5., 0.}}}) {
            const auto item = reopenedData.headerC.vars.find(field.first);
            const auto* value = item == reopenedData.headerC.vars.end() ? nullptr : item->second;
            const auto* coord = value != nullptr && value->type() == DRW_Variant::COORD
                ? value->coord() : nullptr;
            t.expect(reopened && coord != nullptr && coord->x == field.second.x
                         && coord->y == field.second.y && coord->z == field.second.z,
                     "ordinary R14 UCS origin survives save, import, resave and reopen");
        }
        for (const auto& field : {std::pair<const char*, int>{"$DIMUNIT", 6}, {"$DIMFIT", 4},
                                  {"$DIMDEC", 4}, {"$DIMJUST", 2}, {"$PELLIPSE", 1}}) {
            const auto item = reopenedData.headerC.vars.find(field.first);
            const auto* value = item == reopenedData.headerC.vars.end() ? nullptr : item->second;
            t.expect(reopened && value != nullptr && value->type() == DRW_Variant::INTEGER
                         && value->i_val() == field.second,
                     "R14 header settings survive conversion, resave and reopen");
        }
    }
    const auto modernPath = legacyPath.parent_path()
        / (legacyPath.stem().string() + "-modern.dxf");
    for (const bool binary : {false, true}) {
        dx_data sourceData, importedData;
        dx_iface writer, reader;
        for (unsigned field = 0; field != 6u; ++field)
            addModernHeaderScalar(sourceData.headerC, field);
        for (unsigned field = 0; field != modernOrthographicUcs.size(); ++field)
            addOrthographicUcs(sourceData.headerC, field);
        for (unsigned field = 0; field != modernDimensionFields.size(); ++field)
            addModernDimensionField(sourceData.headerC, field);
        sourceData.headerC.addInt(binary ? "DIMLUNIT" : "$DIMLUNIT", 4, 70);
        sourceData.headerC.addInt(binary ? "DIMFRAC" : "$DIMFRAC", 2, 70);
        sourceData.headerC.addInt(binary ? "DIMATFIT" : "$DIMATFIT", 3, 70);
        sourceData.headerC.addInt(binary ? "DIMTMOVE" : "$DIMTMOVE", 1, 70);
        sourceData.headerC.addInt(binary ? "PELLIPSE" : "$PELLIPSE", 1, 70);
        const bool saved = writer.fileExport(modernPath.string(), DRW::AC1015,
                                             binary, &sourceData, false);
        const bool imported = saved && reader.fileImport(modernPath.string(), &importedData, false);
        const auto& vars = importedData.headerC.vars;
        const auto hyperlink = vars.find("$HYPERLINKBASE");
        const auto plotType = vars.find("$CEPSNTYPE");
        const auto paperScale = vars.find("$PSVPSCALE");
        const auto stylesheet = vars.find("$STYLESHEET");
        const auto stackAlign = vars.find("$TSTACKALIGN");
        const auto stackSize = vars.find("$TSTACKSIZE");
        t.expect(imported && hyperlink != vars.end() && hyperlink->second != nullptr
                     && hyperlink->second->type() == DRW_Variant::STRING
                     && std::string(hyperlink->second->c_str()) == "assets"
                     && plotType != vars.end() && plotType->second != nullptr
                     && plotType->second->type() == DRW_Variant::INTEGER
                     && plotType->second->i_val() == 2
                     && paperScale != vars.end() && paperScale->second != nullptr
                     && paperScale->second->type() == DRW_Variant::DOUBLE
                     && paperScale->second->d_val() == 1.5
                     && stylesheet != vars.end() && stylesheet->second != nullptr
                     && stylesheet->second->type() == DRW_Variant::STRING
                     && std::string(stylesheet->second->c_str()) == "drawing.ctb"
                     && stackAlign != vars.end() && stackAlign->second != nullptr
                     && stackAlign->second->type() == DRW_Variant::INTEGER
                     && stackAlign->second->i_val() == 2
                     && stackSize != vars.end() && stackSize->second != nullptr
                     && stackSize->second->type() == DRW_Variant::INTEGER
                     && stackSize->second->i_val() == 80,
                 "R2000 scalar header values survive save and reimport");
        for (unsigned field = 0; field != modernOrthographicUcs.size(); ++field) {
            const auto item = vars.find(modernOrthographicUcs[field]);
            const auto slot = field % 9u;
            bool valid = imported && item != vars.end() && item->second != nullptr;
            if (valid && slot < 2u)
                valid = item->second->type() == DRW_Variant::STRING
                    && std::string(item->second->c_str()) == "WORLD";
            else if (valid && slot == 2u)
                valid = item->second->type() == DRW_Variant::INTEGER && item->second->i_val() == 2;
            else if (valid)
                valid = item->second->type() == DRW_Variant::COORD && item->second->coord() != nullptr
                    && item->second->coord()->x == 1. && item->second->coord()->y == 2.
                    && item->second->coord()->z == 3.;
            t.expect(valid, "R2000 orthographic UCS header value survives save and reimport");
        }
        for (unsigned field = 0; field != modernDimensionFields.size(); ++field) {
            const auto item = vars.find(modernDimensionFields[field]);
            bool valid = imported && item != vars.end() && item->second != nullptr;
            if (valid && field == 1u)
                valid = item->second->type() == DRW_Variant::DOUBLE && item->second->d_val() == 0.25;
            else if (valid && field == 4u)
                valid = item->second->type() == DRW_Variant::STRING
                    && std::string(item->second->c_str()) == "_CLOSED";
            else if (valid) {
                const int values[] = {3, 0, 3, 46, 0, 25, 50};
                valid = item->second->type() == DRW_Variant::INTEGER
                    && item->second->i_val() == values[field];
            }
            t.expect(valid, "R2000 dimension header value survives save and reimport");
        }
        for (const auto& field : {std::pair<const char*, int>{"$DIMLUNIT", 4}, {"$DIMFRAC", 2},
                                  {"$DIMATFIT", 3}, {"$DIMTMOVE", 1}, {"$PELLIPSE", 1}}) {
            const auto item = vars.find(field.first);
            const auto* value = item == vars.end() ? nullptr : item->second;
            t.expect(imported && value != nullptr && value->type() == DRW_Variant::INTEGER
                         && value->i_val() == field.second,
                     "R2000 header field survives save and reimport");
        }
    }
    std::error_code legacyCleanupError;
    std::filesystem::remove(legacyPath, legacyCleanupError);
    std::filesystem::remove(legacyResavePath, legacyCleanupError);
    std::filesystem::remove(modernPath, legacyCleanupError);
}

void testHeaderProxyGraphicsAliases(TestContext& t) {
    struct ProxyGraphicsCase {
        const char* canonicalKey;
        const char* legacyKey;
        std::int32_t canonicalValue;
        std::int32_t legacyValue;
        std::int32_t expected;
    };
    const std::array<ProxyGraphicsCase, 6> proxyGraphicsCases{{
        {"$PROXYGRAPHICS", nullptr, 0, 0, 0},
        {"PROXYGRAPHICS", nullptr, 0, 0, 0},
        {nullptr, "$PROXIGRAPHICS", 0, 0, 0},
        {nullptr, "PROXIGRAPHICS", 0, 0, 0},
        {"$PROXYGRAPHICS", "$PROXIGRAPHICS", 0, 1, 0},
        {nullptr, nullptr, 0, 0, 1},
    }};
    const auto roundTripProxyGraphics = [&](auto writerTag,
                                            DRW::Version version,
                                            std::uint8_t maintenance) {
        using Writer = std::remove_pointer_t<decltype(writerTag)>;
        for (const ProxyGraphicsCase& item : proxyGraphicsCases) {
            DRW_Header header;
            if (item.canonicalKey != nullptr)
                header.addInt(item.canonicalKey, item.canonicalValue, 70);
            if (item.legacyKey != nullptr)
                header.addInt(item.legacyKey, item.legacyValue, 70);
            header.addInt("$TREEDEPTH", 1234, 70);
            Writer writer(nullptr, &header);
            bool readOk = false;
            std::int32_t proxyGraphics = std::numeric_limits<std::int32_t>::min();
            std::int32_t treeDepth = std::numeric_limits<std::int32_t>::min();
            if (writer.writeDwgHeader()) {
                std::vector<std::uint8_t> bytes(writer.buffer());
                HeaderSectionReader reader(bytes, 0u, version, maintenance);
                DRW_Header decoded;
                readOk = reader.readDwgHeader(decoded);
                const auto proxy = decoded.vars.find("PROXIGRAPHICS");
                const auto tree = decoded.vars.find("TREEDEPTH");
                if (proxy != decoded.vars.end() && proxy->second != nullptr)
                    proxyGraphics = proxy->second->i_val();
                if (tree != decoded.vars.end() && tree->second != nullptr)
                    treeDepth = tree->second->i_val();
            }
            t.expect(readOk && proxyGraphics == item.expected && treeDepth == 1234,
                     "DWG HEADER preserves PROXYGRAPHICS aliases and following-field alignment");
        }
    };
    roundTripProxyGraphics(static_cast<dwgWriter15*>(nullptr), DRW::AC1015, 0);
    roundTripProxyGraphics(static_cast<dwgWriter18*>(nullptr), DRW::AC1018, 0);
    roundTripProxyGraphics(static_cast<dwgWriter21*>(nullptr), DRW::AC1021, 0);
    roundTripProxyGraphics(static_cast<dwgWriter24*>(nullptr), DRW::AC1024, 3);
    roundTripProxyGraphics(static_cast<dwgWriter27*>(nullptr), DRW::AC1027, 6);
    roundTripProxyGraphics(static_cast<dwgWriter32*>(nullptr), DRW::AC1032, 0);
}

void testHeaderPackedFlags(TestContext& t) {
    testHeaderProxyGraphicsAliases(t);
    constexpr std::uint32_t expected = 0x80000000u | 0x4000u | 0x800u
        | 0x200u | 0x100u | 0x60u | 0x1fu;
    HeaderWriteProbe source;
    DrwHeaderEncodeTestAccess::decodeFlags(source, expected);
    const auto value = [&source](const char* key, int groupCode) {
        const auto item = source.vars.find(key);
        return item != source.vars.end() && item->second != nullptr
            && item->second->type() == DRW_Variant::INTEGER
            && item->second->code() == groupCode
            ? item->second->content.i : std::numeric_limits<int>::min();
    };
    t.expect(value("$CELWEIGHT", 370) == -3
                 && value("$ENDCAPS", 280) == 3
                 && value("$JOINSTYLE", 280) == 2
                 && value("$LWDISPLAY", 290) == 0
                 && value("$XEDIT", 290) == 1
                 && value("$EXTNAMES", 70) == 1
                 && value("$PSTYLEMODE", 70) == 0
                 && value("$OLESTARTUP", 70) == 1,
             "DWG packed HEADER flags decode all documented fields and inversions");
    t.expect(DrwHeaderEncodeTestAccess::rawFlags(source) == expected,
             "DWG packed HEADER flags retain the complete source word");

    std::uint32_t encoded = 0u;
    t.expect(DrwHeaderEncodeTestAccess::encodeFlags(source, encoded)
                 && encoded == expected,
             "DWG packed HEADER flags compose to their exact source word");
    DRW_Header copied(source);
    encoded = 0u;
    t.expect(DrwHeaderEncodeTestAccess::encodeFlags(copied, encoded)
                 && encoded == expected,
             "copying HEADER retains raw packed flags and mapped values");
    t.expect(!DrwHeaderEncodeTestAccess::dxfFlagsWritable(source),
             "DXF projection refuses undefined packed HEADER flag bits");

    HeaderWriteProbe modeled;
    modeled.addInt("$CELWEIGHT", -3, 370);
    modeled.addInt("$ENDCAPS", 3, 280);
    modeled.addInt("$JOINSTYLE", 2, 280);
    modeled.addInt("$LWDISPLAY", 0, 290);
    modeled.addInt("$XEDIT", 1, 290);
    modeled.addInt("$EXTNAMES", 1, 70);
    modeled.addInt("$PSTYLEMODE", 0, 70);
    modeled.addInt("$OLESTARTUP", 1, 70);
    encoded = 0u;
    t.expect(DrwHeaderEncodeTestAccess::encodeFlags(modeled, encoded)
                 && encoded == (expected & 0x7fffu)
                 && DrwHeaderEncodeTestAccess::dxfFlagsWritable(modeled),
             "modeled HEADER values encode without undefined bits");

    HeaderWriteProbe modernDxfFlags;
    modernDxfFlags.addInt("$EXTNAMES", 1, 290);
    modernDxfFlags.addInt("$PSTYLEMODE", 0, 290);
    modernDxfFlags.addInt("$OLESTARTUP", 1, 290);
    t.expect(modernDxfFlags.canWriteDxfHeaderInitialPreflight(DRW::AC1015)
                 && modernDxfFlags.canWriteDxfHeaderInitialPreflight(DRW::AC1018)
                 && modernDxfFlags.canWriteDxfHeaderInitialPreflight(DRW::AC1021)
                 && modernDxfFlags.canWriteDxfHeaderInitialPreflight(DRW::AC1024)
                 && modernDxfFlags.canWriteDxfHeaderInitialPreflight(DRW::AC1032)
                 && !modernDxfFlags.canWriteDxfHeaderInitialPreflight(DRW::AC1014),
             "DXF group-290 boolean HEADER values are accepted from AC1015 and rejected for AC1014");
    encoded = 0u;
    t.expect(DrwHeaderEncodeTestAccess::encodeFlags(modernDxfFlags, encoded)
                 && encoded == ((1u << 11u) | (1u << 14u)),
             "R2010+ DXF boolean group codes compose the equivalent DWG flags");
    modernDxfFlags.addInt("$OLESTARTUP", 1, 280);
    encoded = 0u;
    t.expect(!DrwHeaderEncodeTestAccess::encodeFlags(modernDxfFlags, encoded),
             "modern HEADER flag variables still reject unrelated group codes");

    const std::array<std::pair<const char*, int>, 3> modernLineweightFields{{
        {"$CELWEIGHT", 370}, {"$ENDCAPS", 280}, {"$JOINSTYLE", 280}}};
    const std::array<const char*, 18> modernOrthographicUcs{{
        "$UCSBASE", "$UCSORTHOREF", "$UCSORTHOVIEW", "$UCSORGTOP",
        "$UCSORGBOTTOM", "$UCSORGLEFT", "$UCSORGRIGHT", "$UCSORGFRONT", "$UCSORGBACK",
        "$PUCSBASE", "$PUCSORTHOREF", "$PUCSORTHOVIEW", "$PUCSORGTOP",
        "$PUCSORGBOTTOM", "$PUCSORGLEFT", "$PUCSORGRIGHT", "$PUCSORGFRONT", "$PUCSORGBACK"}};
    const auto addOrthographicUcs = [&](DRW_Header& header, unsigned field) {
        const auto slot = field % 9u;
        if (slot < 2u) header.addStr(modernOrthographicUcs[field], "WORLD", 2);
        else if (slot == 2u) header.addInt(modernOrthographicUcs[field], 2, 70);
        else header.addCoord(modernOrthographicUcs[field], DRW_Coord(1., 2., 3.), 10);
    };
    const std::array<const char*, 7> modernDimensionFields{{
        "$DIMADEC", "$DIMALTRND", "$DIMAZIN", "$DIMDSEP", "$DIMLDRBLK", "$DIMLWD", "$DIMLWE"}};
    const auto addModernDimensionField = [&](DRW_Header& header, unsigned field) {
        if (field == 1u) header.addDouble(modernDimensionFields[field], 0.25, 40);
        else if (field == 4u) header.addStr(modernDimensionFields[field], "_CLOSED", 1);
        else {
            const int values[] = {3, 0, 3, 46, 0, 25, 50};
            header.addInt(modernDimensionFields[field], values[field], 70);
        }
    };
    const auto addModernHeaderScalar = [](DRW_Header& header, unsigned field) {
        if (field == 0u) header.addStr("$HYPERLINKBASE", "assets", 1);
        else if (field == 1u) header.addInt("$CEPSNTYPE", 2, 380);
        else if (field == 2u) header.addDouble("$PSVPSCALE", 1.5, 40);
        else if (field == 3u) header.addStr("$STYLESHEET", "drawing.ctb", 1);
        else if (field == 4u) header.addInt("$TSTACKALIGN", 2, 70);
        else header.addInt("$TSTACKSIZE", 80, 70);
    };
    for (const bool binary : {false, true}) {
        for (const DRW::Version target : {DRW::AC1014, DRW::AC1015}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion(target == DRW::AC1014 ? "AC1014" : "AC1015", true);
            HeaderWriteProbe flags;
            if (target > DRW::AC1014) {
                flags.addInt("$EXTNAMES", 0, 290);
                flags.addInt("$PSTYLEMODE", 1, 290);
                flags.addInt("$OLESTARTUP", 0, 290);
                flags.addInt("$LWDISPLAY", 0, 290);
                flags.addInt("$XEDIT", 1, 290);
            }
            flags.write(writer, target);
            const auto bytes = output.str();
            const bool modern = target > DRW::AC1014;
            t.expect(!writer->hasWriteError()
                         && (bytes.find("$EXTNAMES") != std::string::npos) == modern
                         && (bytes.find("$PSTYLEMODE") != std::string::npos) == modern
                         && (bytes.find("$OLESTARTUP") != std::string::npos) == modern
                         && (bytes.find("$LWDISPLAY") != std::string::npos) == modern
                         && (bytes.find("$XEDIT") != std::string::npos) == modern
                         && (bytes.find("$CELWEIGHT") != std::string::npos) == modern
                         && (bytes.find("$ENDCAPS") != std::string::npos) == modern
                         && (bytes.find("$JOINSTYLE") != std::string::npos) == modern
                         && (bytes.find("$HYPERLINKBASE") != std::string::npos) == modern
                         && (bytes.find("$CEPSNTYPE") != std::string::npos) == modern
                         && (bytes.find("$PSVPSCALE") != std::string::npos) == modern
                         && (bytes.find("$STYLESHEET") != std::string::npos) == modern
                         && (bytes.find("$TSTACKALIGN") != std::string::npos) == modern
                         && (bytes.find("$TSTACKSIZE") != std::string::npos) == modern,
                     "DXF HEADER emits these fields only for R2000 and later");
            for (const char* name : modernOrthographicUcs)
                t.expect((bytes.find(name) != std::string::npos) == modern,
                         "orthographic UCS header appears only for R2000 and later");
            for (const char* name : modernDimensionFields)
                t.expect((bytes.find(name) != std::string::npos) == modern,
                         "newer dimension header appears only for R2000 and later");
            for (const char* name : {"$DIMFRAC", "$DIMATFIT", "$DIMTMOVE"})
                t.expect((bytes.find(name) != std::string::npos) == modern,
                         "mapped dimension header appears only for R2000 and later");
            for (const char* name : {"$UCSNAME", "$UCSORG", "$UCSXDIR", "$UCSYDIR",
                                     "$PUCSNAME", "$PUCSORG", "$PUCSXDIR", "$PUCSYDIR"})
                t.expect(bytes.find(name) != std::string::npos,
                         "ordinary UCS header remains available in R14 and R2000");
        }
        for (const char* field : {"$EXTNAMES", "$PSTYLEMODE", "$OLESTARTUP",
                                  "$LWDISPLAY", "$XEDIT"})
        for (const int code : {70, 290}) for (const int value : {0, 1}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion("AC1014", true);
            HeaderWriteProbe flags;
            flags.addInt(field, value, code);
            flags.write(writer, DRW::AC1014);
            const bool refused = writer->hasWriteError() && output.str().empty();
            writer->restoreWriteError(false);
            HeaderWriteProbe corrected;
            corrected.write(writer, DRW::AC1014);
            t.expect(refused && !writer->hasWriteError() && !output.str().empty(),
                     "R14 HEADER refuses an explicit flag before output and retries after correction");
        }
        for (unsigned scenario = 0; scenario != 5u; ++scenario) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion("AC1014", true);
            HeaderWriteProbe invalid;
            if (scenario == 0u) {
                invalid.addInt("$DIMATFIT", 1, 70);
                invalid.addInt("$DIMTMOVE", 2, 70);
            } else if (scenario == 1u) {
                invalid.addStr("$INTERFEREOBJVS", "0", 345);
            } else if (scenario == 2u) {
                invalid.addCustomProperty("tag", "value");
            } else if (scenario == 3u) {
                invalid.addInt64("$REQUIREDVERSIONS", 7, 160);
            } else {
                invalid.addStr("$CEPSNID", "0", 390);
            }
            invalid.write(writer, DRW::AC1014);
            const bool refused = writer->hasWriteError() && output.str().empty();
            writer->restoreWriteError(false);
            HeaderWriteProbe corrected;
            corrected.write(writer, DRW::AC1014);
            t.expect(refused && !writer->hasWriteError() && !output.str().empty(),
                     "direct HEADER writer reports invalid fields and retries after correction");
        }
        for (const auto& field : modernLineweightFields) {
            HeaderWriteProbe source;
            source.addInt(field.first, 0, field.second);
            t.expect(!source.canWriteDxfHeaderInitialPreflight(DRW::AC1014)
                         && source.canWriteDxfHeaderInitialPreflight(DRW::AC1015),
                     "R14 HEADER refuses an explicit R2000 lineweight setting");
        }
        for (unsigned field = 0; field != 6u; ++field) {
            HeaderWriteProbe source;
            addModernHeaderScalar(source, field);
            t.expect(!source.canWriteDxfHeaderInitialPreflight(DRW::AC1014)
                         && source.canWriteDxfHeaderInitialPreflight(DRW::AC1015),
                     "R14 HEADER refuses an explicit R2000 scalar setting");
        }
        for (unsigned field = 0; field != modernOrthographicUcs.size(); ++field) {
            HeaderWriteProbe source;
            addOrthographicUcs(source, field);
            t.expect(!source.canWriteDxfHeaderInitialPreflight(DRW::AC1014)
                         && source.canWriteDxfHeaderInitialPreflight(DRW::AC1015),
                     "R14 HEADER refuses an explicit orthographic UCS setting");
        }
        for (unsigned field = 0; field != modernDimensionFields.size(); ++field) {
            HeaderWriteProbe source;
            addModernDimensionField(source, field);
            t.expect(!source.canWriteDxfHeaderInitialPreflight(DRW::AC1014)
                         && source.canWriteDxfHeaderInitialPreflight(DRW::AC1015),
                     "R14 HEADER refuses an explicit unrepresented dimension setting");
        }
        for (const char* name : {"$PELLIPSE", "PELLIPSE"}) {
            HeaderWriteProbe source;
            source.addInt(name, 1, 70);
            t.expect(!source.canWriteDxfHeaderInitialPreflight(DRW::AC1009)
                         && source.canWriteDxfHeaderInitialPreflight(DRW::AC1014)
                         && source.canWriteDxfHeaderInitialPreflight(DRW::AC1015),
                     "R12 HEADER refuses a nonzero ellipse creation setting");
            source.addInt(name, 0, 70);
            t.expect(source.canWriteDxfHeaderInitialPreflight(DRW::AC1009),
                     "R12 HEADER retains the existing zero ellipse-setting path");
        }
        HeaderWriteProbe invalidEllipseSetting;
        invalidEllipseSetting.addInt("$PELLIPSE", 0, 90);
        t.expect(!invalidEllipseSetting.canWriteDxfHeaderInitialPreflight(DRW::AC1009),
                 "R12 HEADER refuses an invalid ellipse-setting group");
        HeaderWriteProbe duplicateEllipseSetting;
        duplicateEllipseSetting.addInt("$PELLIPSE", 0, 70);
        duplicateEllipseSetting.addInt("PELLIPSE", 0, 70);
        t.expect(!duplicateEllipseSetting.canWriteDxfHeaderInitialPreflight(DRW::AC1009),
                 "R12 HEADER refuses ambiguous ellipse-setting aliases");
    }

    modeled.addInt("$ENDCAPS", 4, 280);
    encoded = 0u;
    t.expect(!DrwHeaderEncodeTestAccess::encodeFlags(modeled, encoded),
             "unsupported packed HEADER value is refused");
    modeled.addInt("$ENDCAPS", 1, 280);
    encoded = 0u;
    t.expect(DrwHeaderEncodeTestAccess::encodeFlags(modeled, encoded)
                 && ((encoded & 0x0060u) >> 5u) == 1u,
             "corrected packed HEADER value retries successfully");

    HeaderWriteProbe reserved;
    DrwHeaderEncodeTestAccess::decodeFlags(reserved, 24u);
    t.expect(!DrwHeaderEncodeTestAccess::dxfFlagsWritable(reserved),
             "DXF projection refuses reserved five-bit DWG lineweight codes");
    encoded = 0u;
    t.expect(DrwHeaderEncodeTestAccess::encodeFlags(reserved, encoded)
                 && (encoded & 0x001fu) == 24u,
             "DWG rewrite preserves a reserved lineweight source code");

    static constexpr int celweight = 211;
    static constexpr int endcaps = 2;
    static constexpr int joinstyle = 1;
    static constexpr int lwdisplay = 1;
    static constexpr int xedit = 0;
    static constexpr int extnames = 1;
    static constexpr int pstylemode = 1;
    static constexpr int olestartup = 0;
    const auto addValues = [=](DRW_Header& header) {
        header.addInt("$CELWEIGHT", celweight, 370);
        header.addInt("$ENDCAPS", endcaps, 280);
        header.addInt("$JOINSTYLE", joinstyle, 280);
        header.addInt("$LWDISPLAY", lwdisplay, 290);
        header.addInt("$XEDIT", xedit, 290);
        header.addInt("$EXTNAMES", extnames, 70);
        header.addInt("$PSTYLEMODE", pstylemode, 70);
        header.addInt("$OLESTARTUP", olestartup, 70);
    };
    const auto checkReadback = [&t](const DRW_Header& header,
                                   const std::string& label) {
        const auto read = [&header](const char* key, int code) {
            const auto item = header.vars.find(key);
            return item != header.vars.end() && item->second != nullptr
                && item->second->type() == DRW_Variant::INTEGER
                && item->second->code() == code
                ? item->second->content.i : std::numeric_limits<int>::min();
        };
        t.expect(read("$CELWEIGHT", 370) == celweight
                     && read("$ENDCAPS", 280) == endcaps
                     && read("$JOINSTYLE", 280) == joinstyle
                     && read("$LWDISPLAY", 290) == lwdisplay
                     && read("$XEDIT", 290) == xedit
                     && read("$EXTNAMES", 70) == extnames
                     && read("$PSTYLEMODE", 70) == pstylemode
                     && read("$OLESTARTUP", 70) == olestartup,
                 "DWG packed HEADER field readback: " + label);
    };
    const auto roundTrip = [&t, &addValues, &checkReadback](auto writerTag,
            DRW::Version version, std::uint8_t maintenance,
            const std::string& label) {
        using Writer = decltype(writerTag);
        DRW_Header sourceValues;
        addValues(sourceValues);
        Writer writer(nullptr, &sourceValues);
        if (!writer.writeDwgHeader()) {
            t.expect(false, "DWG packed HEADER encode: " + label);
            return;
        }
        auto bytes = writer.buffer();
        HeaderSectionReader reader(bytes, 0u, version, maintenance);
        DRW_Header output;
        if (!reader.readDwgHeader(output)) {
            t.expect(false, "DWG packed HEADER parse: " + label);
            return;
        }
        checkReadback(output, label);
    };
    roundTrip(dwgWriter15(nullptr, nullptr), DRW::AC1015, 0u, "AC1015");
    roundTrip(dwgWriter18(nullptr, nullptr), DRW::AC1018, 0u, "AC1018");
    roundTrip(dwgWriter21(nullptr, nullptr), DRW::AC1021, 0u, "AC1021");
    roundTrip(dwgWriter24(nullptr, nullptr), DRW::AC1024, 3u, "AC1024");
    roundTrip(dwgWriter27(nullptr, nullptr), DRW::AC1027, 6u, "AC1027");
    roundTrip(dwgWriter32(nullptr, nullptr), DRW::AC1032, 0u, "AC1032");

    HeaderWriteProbe unknownBits;
    DrwHeaderEncodeTestAccess::decodeFlags(unknownBits, 0x80000000u);
    dwgWriter24 unknownWriter(nullptr, &unknownBits);
    auto unknownBytesWritten = unknownWriter.writeDwgHeader();
    auto unknownBytes = unknownWriter.buffer();
    HeaderSectionReader unknownReader(unknownBytes, 0u, DRW::AC1024, 3u);
    DRW_Header unknownReadback;
    t.expect(unknownBytesWritten
                 && unknownReader.readDwgHeader(unknownReadback)
                 && DrwHeaderEncodeTestAccess::rawFlags(unknownReadback)
                        == 0x80000000u,
             "DWG packed HEADER rewrite preserves an undefined high bit on wire");

    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        writer->setVersion("AC1024", true);
        HeaderWriteProbe sourceHeader;
        DrwHeaderEncodeTestAccess::decodeFlags(sourceHeader, 0x80000000u);
        sourceHeader.write(writer, DRW::AC1024);
        const bool refusedWithoutOutput = writer->hasWriteError()
            && output.str().empty();
        writer->restoreWriteError(false);
        DrwHeaderEncodeTestAccess::setRawFlags(sourceHeader, 0u);
        sourceHeader.write(writer, DRW::AC1024);
        t.expect(refusedWithoutOutput && !writer->hasWriteError()
                     && !output.str().empty(),
                 std::string(binary ? "Binary" : "ASCII")
                     + " DXF HEADER refuses undefined flags before output and retries after repair");
    }

    testHeaderAdapterRoundTrips(t, addModernHeaderScalar, addOrthographicUcs,
                                addModernDimensionField, modernOrthographicUcs,
                                modernDimensionFields);
}

std::uint32_t readHeaderReferenceBits(const std::vector<std::uint8_t>& bytes,
                                      std::uint32_t offset) {
    std::uint32_t value = 0u;
    for (std::uint64_t bit = offset; bit < static_cast<std::uint64_t>(offset) + 32u; ++bit) {
        if (bit / 8u >= bytes.size())
            return 0u;
        value = (value << 1u) | ((bytes[bit / 8u] >> (7u - bit % 8u)) & 1u);
    }
    return value;
}

template<class Writer>
void testHeaderCurrentReferencesForVersion(TestContext& t, const char* version) {
    const bool supportsDimLineTypes = std::string(version) != "AC1015"
        && std::string(version) != "AC1018";
    for (bool custom : {false, true}) {
        std::stringbuf output(std::ios::out | std::ios::binary);
        std::ofstream stream;
        static_cast<std::ostream&>(stream).rdbuf(&output);
        DRW_Header header;
        if (custom) {
            header.addStr("$CLAYER", "drawing-layer", 8);
            header.addStr("$TEXTSTYLE", "drawing-style", 7);
            header.addStr("$CELTYPE", "drawing-type", 6);
            header.addStr("$DIMSTYLE", "drawing-dim", 2);
            header.addStr("$DIMTXSTY", "drawing-style", 7);
            header.addStr("$CMLSTYLE", "CML-Test", 2);
            header.addStr("$DIMLDRBLK", "Arrow-Leader", 1);
            header.addStr("$DIMBLK", "Arrow-Main", 1);
            header.addStr("$DIMBLK1", "_Arrow-One", 1);
            header.addStr("$DIMBLK2", "Arrow-Two", 1);
            const std::array<const char*, 6> ucsKeys{{"$PUCSNAME", "$PUCSORTHOREF", "$PUCSBASE", "$UCSNAME", "$UCSORTHOREF", "$UCSBASE"}};
            for (std::size_t i = 0; i < ucsKeys.size(); ++i)
                header.addStr(ucsKeys[i], "Selected-UCS" + std::to_string(i), 2);
            if (supportsDimLineTypes) {
                header.addStr("$DIMLTYPE", "Dim-Line", 6);
                header.addStr("$DIMLTEX1", "Dim-Ext1", 6);
                header.addStr("$DIMLTEX2", "Dim-Ext2", 6);
            }
        }
        Writer writer(&stream, &header);
        const bool headerWritten = writer.prepareDwgClassManifest()
            && writer.writeFileHeaderStub() && writer.writeDwgHeader()
            && writer.writeDwgClasses();
        t.expect(headerWritten, std::string(version) + " current-reference header");
        if (!headerWritten)
            continue;
        std::array<std::uint32_t, 4> expected{{0x12u, 0x13u, 0x10u, 0x15u}};
        if (custom) {
            DRW_LType lineType; lineType.name = "Drawing-Type";
            DRW_Layer layer; layer.name = "Drawing-Layer";
            DRW_Textstyle style; style.name = "Drawing-Style";
            DRW_Dimstyle dim; dim.name = "Drawing-Dim";
            expected[2] = writer.addLType(lineType);
            expected[0] = writer.addLayer(layer);
            expected[1] = writer.addTextstyle(style);
            expected[3] = writer.addDimstyle(dim);
        }
        std::array<std::uint32_t, 6> ucsHandles{};
        if (custom) {
            for (std::size_t i = 0; i < ucsHandles.size(); ++i) {
                DRW_UCS ucs; ucs.name = "Selected-UCS" + std::to_string(i);
                if (writer.addUcs(ucs)) ucsHandles[i] = ucs.handle;
            }
        }
        std::array<std::uint32_t, 3> dimLineHandles{};
        if (custom && supportsDimLineTypes) {
            DRW_LType line; line.name = "Dim-Line"; dimLineHandles[0] = writer.addLType(line);
            line.name = "Dim-Ext1"; dimLineHandles[1] = writer.addLType(line);
            line.name = "Dim-Ext2"; dimLineHandles[2] = writer.addLType(line);
        }
        std::array<std::uint32_t, 4> arrowHandles{};
        if (custom) {
            arrowHandles[0] = writer.defineBlock("Arrow-Leader", DRW_Coord());
            arrowHandles[1] = writer.defineBlock("Arrow-Main", DRW_Coord());
            arrowHandles[2] = writer.defineBlock("_Arrow-One", DRW_Coord());
            arrowHandles[3] = writer.defineBlock("Arrow-Two", DRW_Coord());
        }
        const bool registered = !custom
            || writer.registerDwgNamedObjectDictionaryEntry("ACAD_MLINESTYLE", 0x7000u);
        const bool tablesWritten = registered && writer.writeDwgObjects();
        bool styleWritten = true;
        if (custom && tablesWritten) {
            DRW_Dictionary dictionary;
            dictionary.handle = 0x7000u;
            dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            dictionary.m_entries.push_back({"CML-Test", 0x7001u});
            DRW_MLineStyle style; style.handle = 0x7001u;
            style.parentHandle = dictionary.handle; style.name = "CML-Test";
            DRW_MLineElement element; element.offset = 0.5; element.color = 256;
            style.elements.push_back(element);
            styleWritten = writer.writeDictionary(dictionary) && writer.writeMLineStyle(style);
            if (styleWritten) {
                std::vector<std::uint8_t> tail{0x42u, 0x70u, 0x00u, 0x30u};
                if (std::string(version) == "AC1032") tail.push_back(0x50u);
                t.expect(DwgBlockRecordXrefWireTestAccess::handleTail(
                             writer, style.handle, dwgObjType::MLINESTYLE, tail),
                         std::string(version) + " MLINESTYLE owner, extension and linetype handle bytes");
                const auto beforeDuplicate = writer.buffer();
                DRW_MLineStyle duplicate = style; duplicate.handle = 0x7002u;
                t.expect(!writer.writeMLineStyle(duplicate) && writer.buffer() == beforeDuplicate,
                         std::string(version) + " duplicate MLINESTYLE identity refuses without mutation");
            }
        }
        const bool objects = tablesWritten && styleWritten && writer.emitDeferredBlockControl();
        t.expect(objects, std::string(version) + " current-reference targets emitted");
        if (!objects)
            continue;
        const auto offsets = DwgHeaderCurrentTestAccess::offsets(writer);
        const auto before = writer.buffer();
        const bool finalized = writer.finalizeHeaderHandseed();
        t.expect(finalized, std::string(version) + " current-reference finalization");
        if (!finalized)
            continue;
        for (std::size_t i = 0; i < expected.size(); ++i) {
            t.expect(expected[i] != 0u
                         && readHeaderReferenceBits(before, offsets[i]) == 0u
                         && readHeaderReferenceBits(writer.buffer(), offsets[i]) == expected[i],
                     std::string(version) + " current name resolves to emitted table handle");
        }
        t.expect(readHeaderReferenceBits(writer.buffer(), offsets[4])
                     == (custom ? expected[1] : 0u),
                 std::string(version) + " dimension text style handle resolves or is null");
        for (std::size_t i = 0; i < arrowHandles.size(); ++i)
            t.expect((!custom || arrowHandles[i] != 0u)
                         && readHeaderReferenceBits(writer.buffer(), offsets[i + 5u])
                             == arrowHandles[i],
                     std::string(version) + " dimension arrow resolves or is null");
        for (std::size_t i = 0; i < dimLineHandles.size(); ++i)
            t.expect((!custom || !supportsDimLineTypes || dimLineHandles[i] != 0u)
                         && readHeaderReferenceBits(writer.buffer(), offsets[i + 9u])
                             == dimLineHandles[i],
                     std::string(version) + " dimension linetype resolves or is null");
        for (std::size_t i = 0; i < ucsHandles.size(); ++i)
            t.expect((!custom || ucsHandles[i] != 0u)
                         && readHeaderReferenceBits(writer.buffer(), offsets[i + 12u]) == ucsHandles[i],
                     std::string(version) + " HEADER UCS resolves or is null");
        t.expect(readHeaderReferenceBits(writer.buffer(), offsets[18]) == (custom ? 0x7001u : 0u),
                 std::string(version) + " current multiline style resolves or is null");
        const auto once = writer.buffer();
        t.expect(writer.finalizeHeaderHandseed() && writer.buffer() == once,
                 std::string(version) + " current-reference finalization is idempotent");
        t.expect(writer.writeDwgHandles() && writer.writeSecondHeader() && writer.finalize(),
                 std::string(version) + " current-reference complete file publishes");
        const auto file = output.str();
        HeaderPublicationSink sink;
        dwgRW reader("");
        t.expect(reader.readBuffer(reinterpret_cast<const std::uint8_t*>(file.data()),
                                   file.size(), &sink, false) && sink.headers == 1u,
                 std::string(version) + " current-reference HEADER reads back");
        const std::array<std::string, 4> expectedNames = custom
            ? std::array<std::string, 4>{{"Drawing-Layer", "Drawing-Style", "Drawing-Type", "Drawing-Dim"}}
            : std::array<std::string, 4>{{"0", "STANDARD", "BYLAYER", "STANDARD"}};
        t.expect(sink.currentNames == expectedNames,
                 std::string(version) + " source current handles resolve to table names");
        t.expect(sink.dimensionTextStyle == (custom ? "Drawing-Style" : ""),
                 std::string(version) + " dimension text style reads back");
        const std::array<std::string, 4> expectedArrows = custom
            ? std::array<std::string, 4>{{"Arrow-Leader", "Arrow-Main", "_Arrow-One", "Arrow-Two"}}
            : std::array<std::string, 4>{};
        t.expect(sink.dimensionArrows == expectedArrows,
                 std::string(version) + " dimension arrow block names read back");
        const std::array<std::string, 3> expectedLineTypes = custom && supportsDimLineTypes
            ? std::array<std::string, 3>{{"Dim-Line", "Dim-Ext1", "Dim-Ext2"}}
            : std::array<std::string, 3>{};
        t.expect(sink.dimensionLineTypes == expectedLineTypes,
                 std::string(version) + " dimension linetype names read back");
        const std::array<std::string, 6> expectedUcs = custom
            ? std::array<std::string, 6>{{"Selected-UCS0", "Selected-UCS1", "Selected-UCS2", "Selected-UCS3", "Selected-UCS4", "Selected-UCS5"}}
            : std::array<std::string, 6>{};
        t.expect(sink.headerUcs == expectedUcs,
                 std::string(version) + " HEADER UCS names read back");
        t.expect(sink.currentMLineStyle == (custom ? "CML-Test" : ""),
                 std::string(version) + " current multiline style name reads back");
    }
}

class HeaderCurrentWriteAdapter final : public dx_iface {
public:
    explicit HeaderCurrentWriteAdapter(dwgRW& writer) : writer_(writer) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }
    void writeHeader(DRW_Header& header) override {
        header.addStr("$CLAYER", "selected-layer", 8);
        if (dimension) header.addStr("$DIMTXSTY", "selected-style", 7);
        if (arrow) header.addStr("$DIMBLK", "selected-block", 1);
        if (dimLine) header.addStr("$DIMLTYPE", "selected-type", 6);
        if (useUcs) header.addStr("$UCSNAME", "selected-ucs", 2);
        if (useMLine) header.addStr("$CMLSTYLE", "selected-mline", 2);
    }
    void writeDwgClasses() override {
        if (includeMLine)
            wrote = writer_.registerDwgNamedObjectDictionaryEntry("ACAD_MLINESTYLE", 0x7200u) && wrote;
    }
    void writeLTypes() override {
        if (includeType) {
            DRW_LType line; line.name = "selected-type";
            wrote = writer_.addLType(&line) && wrote;
        }
    }
    void writeLayers() override {
        if (includeLayer) {
            DRW_Layer layer;
            layer.name = "selected-layer";
            wrote = writer_.addLayer(&layer) && wrote;
        }
    }
    void writeTextstyles() override {
        if (includeStyle) {
            DRW_Textstyle style; style.name = "selected-style";
            wrote = writer_.addTextstyle(&style) && wrote;
        }
    }
    void writeUCSs() override {
        if (includeUcs) {
            DRW_UCS ucs; ucs.name = "selected-ucs";
            wrote = writer_.addUCS(&ucs) && wrote;
        }
    }
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeAppId() override {}
    void writeBlocks() override {
        if (includeBlock)
            wrote = writer_.defineBlock("selected-block", DRW_Coord()) != 0u && wrote;
    }
    void writeBlockRecords() override {}
    void writeObjects() override {
        if (includeMLine) {
            dictionary.handle = 0x7200u; dictionary.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
            dictionary.m_entries = {{"selected-mline", 0x7201u}};
            mline.handle = 0x7201u; mline.parentHandle = 0x7200u; mline.name = "selected-mline";
            DRW_MLineElement element; element.offset = 0.5; element.color = 256;
            mline.elements = {element};
            wrote = writer_.writeDictionary(&dictionary) && writer_.writeMLineStyle(&mline) && wrote;
        }
    }
    void writeEntities() override {
        DRW_Line line;
        line.basePoint = {1, 2, 3};
        line.secPoint = {4, 5, 6};
        wrote = writer_.writeLine(&line) && wrote;
    }
    bool includeLayer{false};
    bool includeStyle{false};
    bool dimension{false};
    bool arrow{false};
    bool includeBlock{false};
    bool dimLine{false};
    bool includeType{false};
    bool useUcs{false};
    bool includeUcs{false};
    bool useMLine{false};
    bool includeMLine{false};
    bool wrote{true};
private:
    dwgRW& writer_;
    dx_data data_;
    DRW_Dictionary dictionary;
    DRW_MLineStyle mline;
};

class HeaderCurrentReaderProbe final : public dwgReader15 {
public:
    explicit HeaderCurrentReaderProbe(std::vector<std::uint8_t>& bytes)
        : dwgReader15(std::make_unique<dwgBuffer>(bytes.data(), bytes.size()), nullptr) {
        version = DRW::AC1015;
        m_haveDwgHeaderCurrentReferences = true;
        for (std::size_t i = 0; i < m_dwgHeaderCurrentReferences.size(); ++i) {
            auto& ref = m_dwgHeaderCurrentReferences[i];
            ref.code = DRW::DwgHardPointer;
            ref.size = 1u;
            ref.ref = static_cast<std::uint32_t>(0x51u + i);
            ref.ref64 = ref.ref;
        }
        for (std::size_t i = 5u; i < m_dwgHeaderCurrentReferences.size(); ++i)
            m_dwgHeaderCurrentReferences[i] = {};
        auto* layer = new DRW_Layer; layer->handle = 0x51u; layer->name = "Layer";
        auto* style = new DRW_Textstyle; style->handle = 0x52u; style->name = "Style";
        auto* type = new DRW_LType; type->handle = 0x53u; type->name = "Type";
        auto* dim = new DRW_Dimstyle; dim->handle = 0x54u; dim->name = "Dim";
        layermap.emplace(layer->handle, layer);
        stylemap.emplace(style->handle, style);
        ltypemap.emplace(type->handle, type);
        dimstylemap.emplace(dim->handle, dim);
    }
    using dwgReader::resolveDwgHeaderCurrentReferences;
    using dwgReader::validateDwgHeaderMLineStyle;
    void noteMLineStyle(std::uint32_t handle, const std::string& name) { mlineStyleNameMap[handle] = name; }
    void eraseMLineStyle(std::uint32_t handle) { mlineStyleNameMap.erase(handle); }
    void setVersion(DRW::Version v) { version = v; }
    void setHeaderMLineStyle(std::uint32_t handle, const std::string& name) {
        m_dwgHeaderCurrentMLineStyle = std::make_unique<DRW_MLineStyle>();
        m_dwgHeaderCurrentMLineStyle->handle = handle;
        m_dwgHeaderCurrentMLineStyle->name = name;
    }
    const std::vector<DwgIntegrityDiagnostic>& diagnostics() const {
        return m_integrityDiagnostics;
    }
};

void testHeaderSourceCurrentReferenceFailures(TestContext& t) {
    // Each malformed reference stays diagnostic-only for tolerant reading;
    // repairing the same source map/header can retry without inventing names.
    for (int failure = 0; failure != 7; ++failure) {
        std::vector<std::uint8_t> empty;
        HeaderCurrentReaderProbe reader(empty);
        DRW_Header header;
        auto& layer = reader.m_dwgHeaderCurrentReferences[0];
        if (failure == 0) layer.code = DRW::DwgSoftPointer;
        if (failure == 1) { layer.ref = 0u; layer.ref64 = 0u; }
        if (failure == 2) { layer.ref = 0x52u; layer.ref64 = 0x52u; } // STYLE, not LAYER
        if (failure == 3) layer.ref64 = UINT64_C(0x100000051);
        if (failure == 4) {
            auto* duplicate = new DRW_Layer;
            duplicate->handle = 0x55u; duplicate->name = "lAyEr";
            reader.layermap.emplace(duplicate->handle, duplicate);
        }
        if (failure == 5) reader.layermap.at(0x51u)->handle = 0x77u;
        if (failure == 6) {
            auto* unknownCollation = new DRW_Layer;
            unknownCollation->handle = 0x55u; unknownCollation->name = "\xc3\xa9";
            reader.layermap.emplace(unknownCollation->handle, unknownCollation);
        }
        reader.resolveDwgHeaderCurrentReferences(header);
        const auto layerVar = header.vars.find("CLAYER");
        t.expect(reader.diagnostics().size() == 1u
                     && reader.diagnostics()[0].severity == DwgIntegritySeverity::Error
                     && reader.diagnostics()[0].kind
                            == DwgIntegrityCheckKind::HeaderCurrentLayerReference,
                 "unresolved or ambiguous source current layer is an error diagnostic");
        const bool knownIdentity = failure == 4 || failure == 6;
        t.expect((layerVar != header.vars.end()) == knownIdentity,
                 "only an exactly resolved source handle publishes its name");
        if (knownIdentity && layerVar != header.vars.end())
            t.expect(layerVar->second->type() == DRW_Variant::STRING
                         && *layerVar->second->content.s == "Layer",
                     "ambiguous source keeps exact selected name visible");
        t.expect(header.vars.count("TEXTSTYLE") == 1u
                     && header.vars.count("CELTYPE") == 1u
                     && header.vars.count("DIMSTYLE") == 1u,
                 "independently valid current-reference names are retained");
        layer.code = DRW::DwgHardPointer;
        layer.ref = 0x51u; layer.ref64 = 0x51u;
        reader.layermap.at(0x51u)->handle = 0x51u;
        const auto duplicate = reader.layermap.find(0x55u);
        if (duplicate != reader.layermap.end()) {
            delete duplicate->second;
            reader.layermap.erase(duplicate);
        }
        reader.resolveDwgHeaderCurrentReferences(header);
        const auto corrected = header.vars.find("CLAYER");
        t.expect(corrected != header.vars.end()
                     && corrected->second->type() == DRW_Variant::STRING
                     && *corrected->second->content.s == "Layer"
                     && reader.diagnostics().size() == 1u,
                 "corrected source reference retries idempotently on same reader/header");
    }
    // A sole non-ASCII table name is preserved exactly; an additional name
    // leaves Unicode collation unqualified and produces a diagnostic above.
    std::vector<std::uint8_t> empty;
    HeaderCurrentReaderProbe reader(empty);
    reader.layermap.at(0x51u)->name = "\xc3\xa9";
    DRW_Header header;
    reader.resolveDwgHeaderCurrentReferences(header);
    const auto found = header.vars.find("CLAYER");
    t.expect(found != header.vars.end()
                 && *found->second->content.s == "\xc3\xa9"
                 && reader.diagnostics().empty(),
             "single non-ASCII source name is retained without invented collation");
    reader.m_dwgHeaderCurrentReferences[5].code = DRW::DwgHardPointer;
    reader.m_dwgHeaderCurrentReferences[5].size = 1u;
    reader.resolveDwgHeaderCurrentReferences(header);
    t.expect(header.vars.count("DIMTXSTY") == 0u && reader.diagnostics().empty(),
             "zero-valued optional DIMTXSTY retains absence without a diagnostic");
    const auto nullLeader = header.vars.find("DIMLDRBLK");
    t.expect(nullLeader != header.vars.end() && nullLeader->second->c_str() != nullptr
                 && *nullLeader->second->c_str() == '\0',
             "null dimension leader block retains the empty default");

    for (int failure = 0; failure != 5; ++failure) {
        std::vector<std::uint8_t> bytes;
        HeaderCurrentReaderProbe dimensionReader(bytes);
        auto* text = new DRW_Textstyle;
        text->handle = 0x56u; text->name = "DimensionText";
        dimensionReader.stylemap.emplace(text->handle, text);
        auto& reference = dimensionReader.m_dwgHeaderCurrentReferences[5];
        reference.code = DRW::DwgHardPointer; reference.size = 1u;
        reference.ref = 0x56u; reference.ref64 = 0x56u;
        if (failure == 0) reference.code = DRW::DwgSoftPointer;
        if (failure == 1) { reference.ref = 0x51u; reference.ref64 = 0x51u; }
        if (failure == 2) { reference.ref = 0x99u; reference.ref64 = 0x99u; }
        if (failure == 3) reference.ref64 = UINT64_C(0x100000056);
        if (failure == 4) {
            auto* duplicate = new DRW_Textstyle;
            duplicate->handle = 0x57u; duplicate->name = "dimensiontext";
            dimensionReader.stylemap.emplace(duplicate->handle, duplicate);
        }
        DRW_Header dimensionHeader;
        dimensionReader.resolveDwgHeaderCurrentReferences(dimensionHeader);
        t.expect(dimensionReader.diagnostics().size() == 1u
                     && dimensionReader.diagnostics().front().kind
                         == DwgIntegrityCheckKind::HeaderDimensionTextStyleReference,
                 "unresolved or ambiguous DIMTXSTY is an integrity error");
        reference.code = DRW::DwgHardPointer;
        reference.ref = 0x56u; reference.ref64 = 0x56u;
        const auto duplicate = dimensionReader.stylemap.find(0x57u);
        if (duplicate != dimensionReader.stylemap.end()) {
            delete duplicate->second;
            dimensionReader.stylemap.erase(duplicate);
        }
        dimensionReader.resolveDwgHeaderCurrentReferences(dimensionHeader);
        const auto resolved = dimensionHeader.vars.find("DIMTXSTY");
        t.expect(resolved != dimensionHeader.vars.end()
                     && resolved->second->type() == DRW_Variant::STRING
                     && *resolved->second->content.s == "DimensionText"
                     && dimensionReader.diagnostics().size() == 1u,
                 "corrected DIMTXSTY resolves on the same reader and header");
    }

    for (int failure = 0; failure != 5; ++failure) {
        std::vector<std::uint8_t> bytes;
        HeaderCurrentReaderProbe arrowReader(bytes);
        const std::array<const char*, 4> keys{{"DIMBLK", "DIMBLK1", "DIMBLK2", "DIMLDRBLK"}};
        const std::array<const char*, 4> values{{"P6_ARROW", "_ArchTick", "_P6_CUSTOM", "P6_LEADER"}};
        for (std::size_t i = 0; i < keys.size(); ++i) {
            auto* record = new DRW_Block_Record;
            record->handle = static_cast<std::uint32_t>(0x61u + i);
            record->name = values[i];
            arrowReader.blockRecordmap.emplace(record->handle, record);
            auto& ref = arrowReader.m_dwgHeaderCurrentReferences[i + 6u];
            ref.code = DRW::DwgHardPointer; ref.size = 1u;
            ref.ref = record->handle; ref.ref64 = record->handle;
        }
        auto& reference = arrowReader.m_dwgHeaderCurrentReferences[6];
        if (failure == 0) reference.code = DRW::DwgSoftPointer;
        if (failure == 1) { reference.ref = 0x52u; reference.ref64 = 0x52u; }
        if (failure == 2) { reference.ref = 0x99u; reference.ref64 = 0x99u; }
        if (failure == 3) reference.ref64 = UINT64_C(0x100000061);
        if (failure == 4) {
            auto* duplicate = new DRW_Block_Record;
            duplicate->handle = 0x70u; duplicate->name = "p6_arrow";
            arrowReader.blockRecordmap.emplace(duplicate->handle, duplicate);
        }
        DRW_Header arrowHeader;
        arrowReader.resolveDwgHeaderCurrentReferences(arrowHeader);
        t.expect(arrowReader.diagnostics().size() == 1u
                     && arrowReader.diagnostics().front().kind
                         == DwgIntegrityCheckKind::HeaderDimensionArrowBlockReference,
                 "unresolved or ambiguous dimension arrow is an integrity error");
        reference.code = DRW::DwgHardPointer;
        reference.ref = 0x61u; reference.ref64 = 0x61u;
        const auto duplicate = arrowReader.blockRecordmap.find(0x70u);
        if (duplicate != arrowReader.blockRecordmap.end()) {
            delete duplicate->second;
            arrowReader.blockRecordmap.erase(duplicate);
        }
        arrowReader.resolveDwgHeaderCurrentReferences(arrowHeader);
        for (std::size_t i = 0; i < keys.size(); ++i) {
            const auto foundArrow = arrowHeader.vars.find(keys[i]);
            t.expect(foundArrow != arrowHeader.vars.end()
                         && foundArrow->second->type() == DRW_Variant::STRING
                         && *foundArrow->second->content.s == values[i],
                     "dimension arrow target resolves to its exact BLOCK_RECORD name");
        }
        t.expect(arrowReader.diagnostics().size() == 1u,
                 "corrected dimension arrow retries without a new diagnostic");
    }
    for (std::size_t selected = 0; selected < 3u; ++selected) {
        for (int failure = 0; failure != 5; ++failure) {
            std::vector<std::uint8_t> bytes;
            HeaderCurrentReaderProbe lineReader(bytes);
            lineReader.setVersion(DRW::AC1021);
            const std::array<const char*, 3> keys{{"DIMLTYPE", "DIMLTEX1", "DIMLTEX2"}};
            const std::array<const char*, 3> values{{"DimLine", "ExtOne", "ExtTwo"}};
            for (std::size_t i = 0; i < keys.size(); ++i) {
                auto* type = new DRW_LType;
                type->handle = static_cast<std::uint32_t>(0x71u + i);
                type->name = values[i];
                lineReader.ltypemap.emplace(type->handle, type);
                auto& ref = lineReader.m_dwgHeaderCurrentReferences[i + 10u];
                ref.code = DRW::DwgHardPointer; ref.size = 1u;
                ref.ref = type->handle; ref.ref64 = type->handle;
            }
            auto& reference = lineReader.m_dwgHeaderCurrentReferences[selected + 10u];
            if (failure == 0) reference.code = DRW::DwgSoftPointer;
            if (failure == 1) { reference.ref = 0x52u; reference.ref64 = 0x52u; }
            if (failure == 2) { reference.ref = 0x99u; reference.ref64 = 0x99u; }
            if (failure == 3) reference.ref64 = UINT64_C(0x100000071) + selected;
            if (failure == 4) {
                auto* duplicate = new DRW_LType;
                duplicate->handle = 0x80u; duplicate->name = values[selected];
                lineReader.ltypemap.emplace(duplicate->handle, duplicate);
            }
            DRW_Header lineHeader;
            lineReader.resolveDwgHeaderCurrentReferences(lineHeader);
            t.expect(lineReader.diagnostics().size() == 1u
                         && lineReader.diagnostics().front().kind
                             == DwgIntegrityCheckKind::HeaderDimensionLineTypeReference,
                     "unresolved or ambiguous dimension linetype is an integrity error");
            reference.code = DRW::DwgHardPointer;
            reference.ref = static_cast<std::uint32_t>(0x71u + selected);
            reference.ref64 = reference.ref;
            const auto duplicate = lineReader.ltypemap.find(0x80u);
            if (duplicate != lineReader.ltypemap.end()) {
                delete duplicate->second;
                lineReader.ltypemap.erase(duplicate);
            }
            lineReader.resolveDwgHeaderCurrentReferences(lineHeader);
            for (std::size_t i = 0; i < keys.size(); ++i) {
                const auto found = lineHeader.vars.find(keys[i]);
                t.expect(found != lineHeader.vars.end()
                             && found->second->type() == DRW_Variant::STRING
                             && *found->second->content.s == values[i],
                         "dimension linetype resolves to its source LTYPE name");
            }
            t.expect(lineReader.diagnostics().size() == 1u,
                     "corrected dimension linetype retries without a new diagnostic");
        }
    }
    for (int failure = 0; failure != 4; ++failure) {
        std::vector<std::uint8_t> bytes;
        HeaderCurrentReaderProbe mlineReader(bytes);
        mlineReader.setHeaderMLineStyle(failure == 1 ? 0x91u : 0x90u, "SelectedMLine");
        auto& reference = mlineReader.m_dwgHeaderCurrentReferences[19];
        reference.code = failure == 0 ? DRW::DwgSoftPointer : DRW::DwgHardPointer;
        reference.size = 1u;
        reference.ref = failure == 2 ? 0x99u : 0x90u;
        reference.ref64 = failure == 3 ? UINT64_C(0x100000090) : reference.ref;
        DRW_Header mlineHeader;
        mlineReader.resolveDwgHeaderCurrentReferences(mlineHeader);
        t.expect(mlineReader.diagnostics().size() == 1u
                     && mlineReader.diagnostics().front().kind
                         == DwgIntegrityCheckKind::HeaderCurrentMLineStyleReference,
                 "invalid HEADER MLINESTYLE target is an integrity error");
        mlineReader.setHeaderMLineStyle(0x90u, "SelectedMLine");
        reference.code = DRW::DwgHardPointer;
        reference.ref = 0x90u; reference.ref64 = 0x90u;
        mlineReader.resolveDwgHeaderCurrentReferences(mlineHeader);
        const auto found = mlineHeader.vars.find("CMLSTYLE");
        t.expect(found != mlineHeader.vars.end() && found->second->type() == DRW_Variant::STRING
                     && *found->second->content.s == "SelectedMLine"
                     && mlineReader.diagnostics().size() == 1u,
                 "corrected HEADER MLINESTYLE resolves on the same reader");
    }
    for (int failure = 0; failure != 3; ++failure) {
        std::vector<std::uint8_t> bytes;
        HeaderCurrentReaderProbe mlineReader(bytes);
        mlineReader.setHeaderMLineStyle(0x90u, "SelectedMLine");
        auto& ref = mlineReader.m_dwgHeaderCurrentReferences[19];
        ref.code = DRW::DwgHardPointer; ref.size = 1u; ref.ref = 0x90u; ref.ref64 = 0x90u;
        if (failure != 0) mlineReader.noteMLineStyle(0x90u, "SelectedMLine");
        if (failure == 1) mlineReader.noteMLineStyle(0x91u, "selectedmline");
        if (failure == 2) mlineReader.noteMLineStyle(0x91u, "\xc3\xa9");
        mlineReader.validateDwgHeaderMLineStyle();
        t.expect(mlineReader.diagnostics().size() == 1u
                     && mlineReader.diagnostics().front().kind
                         == DwgIntegrityCheckKind::HeaderCurrentMLineStyleReference,
                 "missing, duplicate or unqualified MLINESTYLE is diagnostic");
        mlineReader.noteMLineStyle(0x90u, "SelectedMLine");
        mlineReader.eraseMLineStyle(0x91u);
        mlineReader.validateDwgHeaderMLineStyle();
        t.expect(mlineReader.diagnostics().size() == 1u,
                 "corrected MLINESTYLE object graph retries without a new diagnostic");
    }
    for (std::size_t selected = 0; selected < 6u; ++selected) {
        for (int failure = 0; failure != 5; ++failure) {
            std::vector<std::uint8_t> bytes;
            HeaderCurrentReaderProbe ucsReader(bytes);
            ucsReader.setVersion(DRW::AC1021);
            const std::array<const char*, 6> keys{{
                "PUCSNAME", "PUCSORTHOREF", "PUCSBASE", "UCSNAME", "UCSORTHOREF", "UCSBASE"}};
            const std::array<const char*, 6> values{{
                "Paper", "PaperOrtho", "PaperBase", "Model", "ModelOrtho", "ModelBase"}};
            for (std::size_t i = 0; i < keys.size(); ++i) {
                auto* ucs = new DRW_UCS;
                ucs->handle = static_cast<std::uint32_t>(0x90u + i);
                ucs->name = values[i];
                ucsReader.ucsmap.emplace(ucs->handle, ucs);
                auto& ref = ucsReader.m_dwgHeaderCurrentReferences[i + 13u];
                ref.code = DRW::DwgHardPointer; ref.size = 1u;
                ref.ref = ucs->handle; ref.ref64 = ucs->handle;
            }
            auto& ref = ucsReader.m_dwgHeaderCurrentReferences[selected + 13u];
            if (failure == 0) ref.code = DRW::DwgSoftPointer;
            if (failure == 1) { ref.ref = 0x52u; ref.ref64 = 0x52u; }
            if (failure == 2) { ref.ref = 0x99u; ref.ref64 = 0x99u; }
            if (failure == 3) ref.ref64 = UINT64_C(0x100000090) + selected;
            if (failure == 4) {
                auto* duplicate = new DRW_UCS;
                duplicate->handle = 0xa0u; duplicate->name = values[selected];
                ucsReader.ucsmap.emplace(duplicate->handle, duplicate);
            }
            DRW_Header ucsHeader;
            ucsReader.resolveDwgHeaderCurrentReferences(ucsHeader);
            t.expect(ucsReader.diagnostics().size() == 1u
                         && ucsReader.diagnostics().front().kind
                             == DwgIntegrityCheckKind::HeaderUcsReference,
                     "unresolved or ambiguous HEADER UCS is an integrity error");
            ref.code = DRW::DwgHardPointer;
            ref.ref = static_cast<std::uint32_t>(0x90u + selected); ref.ref64 = ref.ref;
            const auto duplicate = ucsReader.ucsmap.find(0xa0u);
            if (duplicate != ucsReader.ucsmap.end()) {
                delete duplicate->second;
                ucsReader.ucsmap.erase(duplicate);
            }
            ucsReader.resolveDwgHeaderCurrentReferences(ucsHeader);
            for (std::size_t i = 0; i < keys.size(); ++i) {
                const auto found = ucsHeader.vars.find(keys[i]);
                t.expect(found != ucsHeader.vars.end()
                             && found->second->type() == DRW_Variant::STRING
                             && *found->second->content.s == values[i],
                         "HEADER UCS resolves to its source UCS name");
            }
            t.expect(ucsReader.diagnostics().size() == 1u,
                     "corrected HEADER UCS retries without a new diagnostic");
        }
    }
}
}
