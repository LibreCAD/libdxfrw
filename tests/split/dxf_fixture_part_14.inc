namespace {
void testLTypeMirrorAuthority(TestContext& t) {
    TestableLType pathOnly;
    pathOnly.path = {1.0, -2.0};
    t.expect(pathOnly.resolve() && pathOnly.size == 2
                 && pathOnly.length == 3.0
                 && pathOnly.segments.size() == 2
                 && pathOnly.segments[1].length == -2.0,
             "path-only construction initializes the complex view");

    TestableLType segmentOnly;
    DRW_LTypeSegment shape;
    shape.length = 2.5;
    shape.shapeFlags = 1;
    shape.complexShapeCode = 7;
    shape.xOffset = 0.25;
    segmentOnly.segments = {shape};
    t.expect(segmentOnly.resolve() && segmentOnly.path.size() == 1
                 && segmentOnly.path[0] == 2.5
                 && segmentOnly.segments[0].shapeFlags == 1
                 && segmentOnly.segments[0].complexShapeCode == 7,
             "segment-only construction derives the legacy path without losing metadata");

    TestableLType untrackedConflict;
    untrackedConflict.path = {1.0};
    shape.length = 2.0;
    untrackedConflict.segments = {shape};
    t.expect(!untrackedConflict.resolve()
                 && untrackedConflict.path[0] == 1.0
                 && untrackedConflict.segments[0].length == 2.0,
             "untracked conflicting dual views reject transactionally");

    TestableLType pathEdit;
    pathEdit.segments = {shape};
    t.expect(pathEdit.resolve(), "metadata baseline establishes");
    pathEdit.path[0] = 3.0;
    t.expect(pathEdit.resolve() && pathEdit.segments[0].length == 3.0
                 && pathEdit.segments[0].shapeFlags == 1
                 && pathEdit.segments[0].complexShapeCode == 7
                 && pathEdit.segments[0].xOffset == 0.25,
             "same-count legacy path edits preserve complex segment metadata");

    pathEdit.segments[0].length = 4.0;
    t.expect(pathEdit.resolve() && pathEdit.path[0] == 4.0,
             "segment-only length edits update the legacy view");

    pathEdit.path[0] = 5.0;
    pathEdit.segments[0].length = 5.0;
    t.expect(pathEdit.resolve() && pathEdit.path[0] == 5.0
                 && pathEdit.segments[0].length == 5.0,
             "matching dual-view edits are accepted");

    pathEdit.path[0] = 6.0;
    pathEdit.segments[0].length = 7.0;
    const auto conflictPath = pathEdit.path;
    const auto conflictSegment = pathEdit.segments[0].length;
    t.expect(!pathEdit.resolve() && pathEdit.path == conflictPath
                 && pathEdit.segments[0].length == conflictSegment,
             "conflicting tracked edits reject without mutating either view");

    TestableLType complexResize;
    complexResize.segments = {shape};
    t.expect(complexResize.resolve(), "complex resize baseline establishes");
    complexResize.path.push_back(1.0);
    t.expect(!complexResize.resolve() && complexResize.path.size() == 2
                 && complexResize.segments.size() == 1,
             "legacy path resize refuses to discard complex metadata");

    TestableLType simpleResize;
    simpleResize.path = {1.0};
    t.expect(simpleResize.resolve(), "simple resize baseline establishes");
    simpleResize.path.push_back(-1.0);
    t.expect(simpleResize.resolve() && simpleResize.size == 2
                 && simpleResize.segments.size() == 2
                 && simpleResize.validDxf(),
             "simple path resize rebuilds aligned segment lengths");

    TestableLType handleConflict;
    DRW_LTypeSegment withHandle;
    withHandle.length = 1.0;
    withHandle.styleHandle.code = 5;
    withHandle.styleHandle.ref = 0x123u;
    withHandle.styleHandle.ref64 = 0x123u;
    handleConflict.segments = {withHandle};
    handleConflict.shapeHandles = {0x124u};
    t.expect(!handleConflict.resolve(),
             "conflicting segment and fallback shape handles reject");

    TestableLType handleFallback;
    withHandle.styleHandle = dwgHandle{};
    handleFallback.segments = {withHandle};
    handleFallback.shapeHandles = {0x123u};
    t.expect(handleFallback.resolve()
                 && handleFallback.segments[0].styleHandle.ref == 0x123u
                 && handleFallback.segments[0].styleHandle.ref64 == 0x123u,
             "fallback shape handles synchronize into the segment handle view");

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path file =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-ltype-mirror-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        std::error_code error;
        std::filesystem::remove(file, error);

        TestableLType edited;
        edited.name = "MIRROR_AUTHORITY";
        edited.desc = "generated authority control";
        edited.segments = {shape};
        t.expect(edited.resolve(), "DXF export baseline establishes");
        edited.path[0] = 8.0;
        dx_data source;
        source.lineTypes.push_back(edited);
        dx_iface writer;
        const bool exported = writer.fileExport(
            file.string(), DRW::AC1027, binary, &source, false);
        t.expect(exported,
                 binary ? "binary DXF exports a legacy path-only length edit"
                        : "ASCII DXF exports a legacy path-only length edit");
        t.expect(source.lineTypes.front().path[0] == 8.0
                     && source.lineTypes.front().segments[0].length == 2.0,
                 "DXF writer resolves a copy and leaves the caller segment view unchanged");

        FixtureInterface reader;
        dx_data roundTrip;
        const bool imported = exported
            && reader.fileImport(file.string(), &roundTrip, false);
        const auto found = std::find_if(
            roundTrip.lineTypes.cbegin(), roundTrip.lineTypes.cend(),
            [](const DRW_LType& lineType) {
                return lineType.name == "MIRROR_AUTHORITY";
            });
        t.expect(imported && found != roundTrip.lineTypes.cend()
                     && found->path.size() == 1 && found->path[0] == 8.0
                     && found->segments.size() == 1
                     && found->segments[0].length == 8.0
                     && found->segments[0].shapeFlags == 1
                     && found->segments[0].complexShapeCode == 7,
                 binary ? "binary DXF round-trip keeps the edited length and complex metadata"
                        : "ASCII DXF round-trip keeps the edited length and complex metadata");
        std::filesystem::remove(file, error);
    }

    TestableLType nonfinite;
    nonfinite.path = {std::numeric_limits<double>::infinity()};
    t.expect(!nonfinite.resolve() && nonfinite.path.size() == 1
                 && std::isinf(nonfinite.path[0]),
             "non-finite path values reject without normalization side effects");
}

void testComplexLTypeStyleHandleRemap(TestContext& t) {
    // Exercise consumers that do not preallocate STYLE handles in writeHeader.
    class NoStylePreplanExporter final : public dx_iface {
    public:
        void writeHeader(DRW_Header&) override {}
    };
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::filesystem::path output =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-ltype-style-remap-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        std::error_code error;
        std::filesystem::remove(output, error);

        dx_data source;
        DRW_Textstyle style;
        style.handle = 0x2F01u;
        style.name = "SHAPE_STYLE_REMAP";
        source.textStyles.push_back(style);

        TestableLType lineType;
        lineType.handle = 0x2F02u;
        lineType.name = "SHAPE_LTYPE_REMAP";
        DRW_LTypeSegment segment;
        segment.length = 1.0;
        segment.shapeFlags = 1;
        segment.complexShapeCode = 7;
        segment.styleHandle.code = 5;
        segment.styleHandle.ref = style.handle;
        segment.styleHandle.ref64 = style.handle;
        lineType.segments.push_back(segment);
        t.expect(lineType.resolve(), "complex LTYPE test input validates");
        source.lineTypes.push_back(lineType);

        NoStylePreplanExporter exporter;
        const bool written = exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        t.expect(written, binary
                     ? "binary DXF writes a complex LTYPE with a forward STYLE link"
                     : "ASCII DXF writes a complex LTYPE with a forward STYLE link");

        dx_iface reader;
        dx_data roundTrip;
        const bool imported = written
            && reader.fileImport(output.string(), &roundTrip, false);
        const auto emittedStyle = std::find_if(
            roundTrip.textStyles.cbegin(), roundTrip.textStyles.cend(),
            [](const DRW_Textstyle& candidate) {
                return candidate.name == "SHAPE_STYLE_REMAP";
            });
        const auto emittedLineType = std::find_if(
            roundTrip.lineTypes.cbegin(), roundTrip.lineTypes.cend(),
            [](const DRW_LType& candidate) {
                return candidate.name == "SHAPE_LTYPE_REMAP";
            });
        t.expect(imported && emittedStyle != roundTrip.textStyles.cend()
                     && emittedLineType != roundTrip.lineTypes.cend()
                     && emittedLineType->segments.size() == 1u
                     && emittedStyle->handle != style.handle
                     && emittedLineType->segments.front().styleHandle.ref
                            == emittedStyle->handle,
                 binary
                     ? "binary LTYPE code-340 resolves to the emitted STYLE identity"
                     : "ASCII LTYPE code-340 resolves to the emitted STYLE identity");
        std::filesystem::remove(output, error);
    }

    const std::filesystem::path rejectedOutput =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-ltype-style-unresolved-" + std::to_string(nonce)
           + ".dxf");
    const std::string sentinel = "existing destination must survive\n";
    {
        std::ofstream stream(rejectedOutput, std::ios::binary | std::ios::trunc);
        stream << sentinel;
    }
    dx_data unresolved;
    TestableLType unresolvedLineType;
    unresolvedLineType.name = "UNRESOLVED_SHAPE_LTYPE";
    DRW_LTypeSegment unresolvedSegment;
    unresolvedSegment.length = 1.0;
    unresolvedSegment.shapeFlags = 1;
    unresolvedSegment.complexShapeCode = 7;
    unresolvedSegment.styleHandle.code = 5;
    unresolvedSegment.styleHandle.ref = 0x2F11u;
    unresolvedSegment.styleHandle.ref64 = 0x2F11u;
    unresolvedLineType.segments.push_back(unresolvedSegment);
    t.expect(unresolvedLineType.resolve(),
             "unresolved complex LTYPE test input validates locally");
    unresolved.lineTypes.push_back(unresolvedLineType);
    NoStylePreplanExporter rejectingExporter;
    const bool incorrectlyWritten = rejectingExporter.fileExport(
        rejectedOutput.string(), DRW::AC1027, false, &unresolved, false);
    std::ifstream stream(rejectedOutput, std::ios::binary);
    const std::string actual((std::istreambuf_iterator<char>(stream)), {});
    t.expect(!incorrectlyWritten && actual == sentinel,
             "unresolved complex LTYPE STYLE target refuses before publication");

    {
        std::ofstream destination(
            rejectedOutput, std::ios::binary | std::ios::trunc);
        destination << sentinel;
    }
    dx_data colliding;
    DRW_Textstyle collidingStyle;
    collidingStyle.handle = 0x2F12u;
    collidingStyle.name = "COLLIDING_SHAPE_STYLE";
    colliding.textStyles.push_back(collidingStyle);
    TestableLType collidingLineType;
    collidingLineType.name = "COLLIDING_SHAPE_LTYPE";
    DRW_LTypeSegment collidingSegment;
    collidingSegment.length = 1.0;
    collidingSegment.shapeFlags = 1;
    collidingSegment.complexShapeCode = 7;
    collidingSegment.styleHandle.code = 5;
    collidingSegment.styleHandle.ref = collidingStyle.handle;
    collidingSegment.styleHandle.ref64 = collidingStyle.handle;
    collidingLineType.segments.push_back(collidingSegment);
    t.expect(collidingLineType.resolve(),
             "cross-kind collision LTYPE input validates locally");
    colliding.lineTypes.push_back(collidingLineType);
    auto collidingEntity = std::make_unique<DRW_Line>();
    collidingEntity->handle = collidingStyle.handle;
    collidingEntity->basePoint = DRW_Coord(1.0, 2.0, 0.0);
    collidingEntity->secPoint = DRW_Coord(3.0, 4.0, 0.0);
    colliding.mBlock->ent.push_back(collidingEntity.release());
    NoStylePreplanExporter collisionExporter;
    const bool collisionWritten = collisionExporter.fileExport(
        rejectedOutput.string(), DRW::AC1027, false, &colliding, false);
    std::ifstream collisionStream(rejectedOutput, std::ios::binary);
    const std::string collisionOutput(
        (std::istreambuf_iterator<char>(collisionStream)), {});
    t.expect(!collisionWritten && collisionOutput == sentinel,
             "cross-kind STYLE/entity source-handle collision refuses atomically");
    for (const bool binary : {false, true}) {
        const std::filesystem::path retryOutput =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-ltype-style-retry-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        {
            std::ofstream destination(retryOutput, std::ios::binary | std::ios::trunc);
            destination << sentinel;
        }
        dx_data retryData;
        retryData.lineTypes.push_back(unresolvedLineType);
        NoStylePreplanExporter retryExporter;
        dxfRW retryCodec(retryOutput.string().c_str());
        retryExporter.cData = &retryData;
        retryExporter.currentBlock = retryData.mBlock;
        retryExporter.dxfW = &retryCodec;
        const bool missingWritten = retryCodec.write(
            &retryExporter, DRW::AC1027, binary);
        std::ifstream missingFile(retryOutput, std::ios::binary);
        const std::string missingBytes(
            (std::istreambuf_iterator<char>(missingFile)), {});
        t.expect(!missingWritten && missingBytes == sentinel,
                 "unplanned missing STYLE refuses without replacing destination");
        DRW_Layer wrongKind;
        wrongKind.name = "WRONG_KIND";
        wrongKind.handle = unresolvedSegment.styleHandle.ref;
        retryData.layers.push_back(wrongKind);
        const bool wrongWritten = retryCodec.write(
            &retryExporter, DRW::AC1027, binary);
        std::ifstream wrongFile(retryOutput, std::ios::binary);
        const std::string wrongBytes(
            (std::istreambuf_iterator<char>(wrongFile)), {});
        t.expect(!wrongWritten && wrongBytes == sentinel,
                 "LAYER with referenced identity cannot stand in for STYLE");
        retryData.layers.clear();
        DRW_Textstyle retryStyle;
        retryStyle.handle = unresolvedSegment.styleHandle.ref;
        retryStyle.name = "CORRECTED_SHAPE_STYLE";
        retryData.textStyles.push_back(retryStyle);
        const bool retried = retryCodec.write(
            &retryExporter, DRW::AC1027, binary);
        dx_iface retryReader;
        dx_data retryReadback;
        const bool read = retried
            && retryReader.fileImport(retryOutput.string(), &retryReadback, false);
        const auto gotStyle = std::find_if(retryReadback.textStyles.cbegin(),
            retryReadback.textStyles.cend(), [](const DRW_Textstyle& style) {
                return style.name == "CORRECTED_SHAPE_STYLE";
            });
        const auto gotLineType = std::find_if(retryReadback.lineTypes.cbegin(),
            retryReadback.lineTypes.cend(), [](const DRW_LType& linetype) {
                return linetype.name == "UNRESOLVED_SHAPE_LTYPE";
            });
        t.expect(read && gotStyle != retryReadback.textStyles.cend()
                     && gotLineType != retryReadback.lineTypes.cend()
                     && gotLineType->segments.size() == 1u
                     && gotLineType->segments[0].styleHandle.ref == gotStyle->handle,
                 "same codec retries with a real STYLE and reads its exact identity");
        std::error_code cleanup;
        std::filesystem::remove(retryOutput, cleanup);
    }
    std::error_code error;
    std::filesystem::remove(rejectedOutput, error);
}

void testDxfTableCapacityCountBounds(TestContext& t) {
    constexpr std::size_t largest = static_cast<std::size_t>(
        (std::numeric_limits<std::int16_t>::max)());
    t.expect(DRW::intern::dxfTableCapacityFitsGroup70(0u)
                 && DRW::intern::dxfTableCapacityFitsGroup70(largest)
                 && !DRW::intern::dxfTableCapacityFitsGroup70(largest + 1u),
             "group70 count helper accepts 32767 and rejects 32768");
}

void testDynamicTableCapacityBasics(TestContext& t) {
    class CapacityInterface final : public dx_iface {
    public:
        void writeViews() override {
            ++viewCalls;
            DRW_View first;
            first.name = "CAPACITY_VIEW_A";
            firstViewWritten = dxfW->writeView(&first);
            DRW_View second;
            second.name = "CAPACITY_VIEW_B";
            secondViewWritten = dxfW->writeView(&second);
        }

        void writeUCSs() override {
            ++ucsCalls;
            DRW_UCS ucs;
            ucs.name = "CAPACITY_UCS_A";
            ucsWritten = dxfW->writeUCS(&ucs);
        }

        int viewCalls {0};
        int ucsCalls {0};
        bool firstViewWritten {false};
        bool secondViewWritten {false};
        bool ucsWritten {false};
    } interface_;

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::filesystem::path path =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-capacity-basics-" + std::to_string(nonce)
           + ".dxf");
    std::error_code error;
    std::filesystem::remove(path, error);
    dx_data data;
    const bool exported = interface_.fileExport(
        path.string(), DRW::AC1021, false, &data, false);
    t.expect(exported && interface_.viewCalls == 1
                 && interface_.ucsCalls == 1
                 && interface_.firstViewWritten && interface_.secondViewWritten
                 && interface_.ucsWritten,
             "dynamic VIEW/UCS callbacks execute once and emit all requested rows");

    DxfTableSnapshot views;
    DxfTableSnapshot ucs;
    DxfTableSnapshot layers;
    DxfTableSnapshot vports;
    DxfTableSnapshot lineTypes;
    DxfTableSnapshot styles;
    DxfTableSnapshot appIds;
    DxfTableSnapshot dimStyles;
    t.expect(exported && readDxfTableSnapshot(path, false, "VIEW", views)
                 && views.declaredCapacity == 2
                 && views.rowKinds == std::vector<std::string>{"VIEW", "VIEW"}
                 && views.rowNames == std::vector<std::string>{
                     "CAPACITY_VIEW_A", "CAPACITY_VIEW_B"},
             "VIEW group70 matches both emitted callback records");
    t.expect(exported && readDxfTableSnapshot(path, false, "UCS", ucs)
                 && ucs.declaredCapacity == 1
                 && ucs.rowKinds == std::vector<std::string>{"UCS"}
                 && ucs.rowNames == std::vector<std::string>{"CAPACITY_UCS_A"},
             "UCS group70 matches its emitted callback record");
    t.expect(exported && readDxfTableSnapshot(path, false, "LAYER", layers)
                 && layers.declaredCapacity == 1
                 && layers.rowKinds == std::vector<std::string>{"LAYER"}
                 && layers.rowNames == std::vector<std::string>{"0"},
             "implicit default LAYER is included in its capacity");
    t.expect(exported && readDxfTableSnapshot(path, false, "VPORT", vports)
                 && vports.declaredCapacity == 1
                 && vports.rowKinds == std::vector<std::string>{"VPORT"}
                 && vports.rowNames == std::vector<std::string>{"*ACTIVE"},
             "implicit active VPORT is included in its capacity");
    t.expect(exported && readDxfTableSnapshot(path, false, "LTYPE", lineTypes)
                 && lineTypes.declaredCapacity == 3
                 && lineTypes.rowKinds
                        == std::vector<std::string>{"LTYPE", "LTYPE", "LTYPE"}
                 && lineTypes.rowNames == std::vector<std::string>{
                        "ByBlock", "ByLayer", "Continuous"},
             "mandatory LTYPE rows are included in their capacity");
    t.expect(exported && readDxfTableSnapshot(path, false, "STYLE", styles)
                 && styles.declaredCapacity == 1
                 && styles.rowKinds == std::vector<std::string>{"STYLE"}
                 && styles.rowNames == std::vector<std::string>{"Standard"},
             "implicit Standard STYLE is included in its capacity");
    t.expect(exported && readDxfTableSnapshot(path, false, "APPID", appIds)
                 && appIds.declaredCapacity == 1
                 && appIds.rowKinds == std::vector<std::string>{"APPID"}
                 && appIds.rowNames == std::vector<std::string>{"ACAD"},
             "mandatory ACAD APPID is included in its capacity");
    t.expect(exported
                 && readDxfTableSnapshot(path, false, "DIMSTYLE", dimStyles)
                 && dimStyles.declaredCapacity == 1
                 && dimStyles.rowKinds == std::vector<std::string>{"DIMSTYLE"}
                 && dimStyles.rowNames == std::vector<std::string>{"Standard"},
             "implicit Standard DIMSTYLE is included in its capacity");
    std::filesystem::remove(path, error);
}

struct DecodedLayerCmc {
    std::uint32_t color {0};
    int rgb24 {-1};
    bool hasRgbColor {false};
    std::uint8_t method {0};
    std::uint8_t flags {0};
    std::uint16_t rawIndex {0};
    std::string name;
    std::string bookName;
    std::uint8_t followingByte {0};
    bool complete {false};
};

DecodedLayerCmc decodeLayerCmcVector(DRW::Version version,
                                     std::uint32_t packedColor,
                                     const std::string& name = {},
                                     const std::string& bookName = {},
                                     std::uint8_t extraFlags = 0,
                                     std::uint16_t rawIndex = 0) {
    // ODA DWG Spec v5.4.1 §2.11: R2004+ CMC is BS index (always zero),
    // BL packed method/RGB, then RC color-name flags.
    dwgBufferW encoded;
    encoded.putBitShort(rawIndex);
    std::int32_t packedColorBits = 0;
    static_assert(sizeof(packedColorBits) == sizeof(packedColor),
                  "DWG BL must be 32 bits");
    std::memcpy(&packedColorBits, &packedColor, sizeof(packedColorBits));
    encoded.putBitLong(packedColorBits);
    encoded.putRawChar8(static_cast<std::uint8_t>(
        (name.empty() ? 0u : 1u) | (bookName.empty() ? 0u : 2u)
        | extraFlags));
    if (!name.empty())
        encoded.putVariableText(version, name);
    if (!bookName.empty())
        encoded.putVariableText(version, bookName);
    encoded.putRawChar8(0xA5); // following-record framing sentinel

    std::vector<std::uint8_t> bytes = encoded.data();
    dwgBuffer input(bytes.data(), bytes.size());
    DRW_TextCodec decoder;
    decoder.setVersion(version, false);
    input.decoder = &decoder;
    DecodedLayerCmc result;
    result.color = input.getCmColor(version, &result.rgb24, nullptr,
                                    &result.name, &result.bookName,
                                    &result.hasRgbColor, &result.method,
                                    &result.flags, &result.rawIndex);
    result.followingByte = input.getRawChar8();
    const std::uint64_t consumedBits = input.getPosition() * 8u
        + input.getBitPos();
    result.complete = input.isGood() && result.followingByte == 0xA5
        && consumedBits == encoded.bitCount();
    return result;
}

DecodedLayerCmc decodeEncodedCmc(DRW::Version version, std::uint16_t colorIndex,
                                 std::int32_t rgb24 = -1) {
    dwgBufferW encoded;
    if (rgb24 >= 0)
        encoded.putCmColor(version, colorIndex, rgb24, "", "");
    else
        encoded.putCmColor(version, colorIndex);
    encoded.putRawChar8(0xA5);

    std::vector<std::uint8_t> bytes = encoded.data();
    dwgBuffer input(bytes.data(), bytes.size());
    DRW_TextCodec decoder;
    decoder.setVersion(version, false);
    input.decoder = &decoder;
    DecodedLayerCmc result;
    result.color = input.getCmColor(version, &result.rgb24, nullptr,
                                    &result.name, &result.bookName,
                                    &result.hasRgbColor, &result.method,
                                    &result.flags, &result.rawIndex);
    result.followingByte = input.getRawChar8();
    const std::uint64_t consumedBits = input.getPosition() * 8u
        + input.getBitPos();
    result.complete = input.isGood() && result.followingByte == 0xA5
        && consumedBits == encoded.bitCount();
    return result;
}

void testLayerDxfColorPolicy(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::filesystem::path path =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-layer-color-policy-" + std::to_string(nonce) + ".dxf");
    std::error_code error;

    for (const DRW::Version sourceVersion : {DRW::AC1024, DRW::AC1032}) {
        const DecodedLayerCmc c2 =
            decodeLayerCmcVector(sourceVersion, 0xC200A600u);
        const DecodedLayerCmc c3Aci104 =
            decodeLayerCmcVector(sourceVersion, 0xC3000068u);
        const DecodedLayerCmc c3Aci255 =
            decodeLayerCmcVector(sourceVersion, 0xC30000FFu);
        const DecodedLayerCmc namedRgb = decodeLayerCmcVector(
            sourceVersion, 0xC200A600u, "named color", "book palette");
        const DecodedLayerCmc flagged = decodeLayerCmcVector(
            sourceVersion, 0xC3000068u, {}, {}, 0x80u);
        const DecodedLayerCmc badIndex = decodeLayerCmcVector(
            sourceVersion, 0xC3000068u, {}, {}, 0, 7);
        const DecodedLayerCmc encodedAci =
            decodeEncodedCmc(sourceVersion, 104);
        const DecodedLayerCmc encodedRgb =
            decodeEncodedCmc(sourceVersion, 256, 0x00A600);
        dwgBufferW encodedEmptyNameFlag;
        encodedEmptyNameFlag.putCmColorWithFlags(
            sourceVersion, 0xC3u, 104u, -1, {}, {}, 1u);
        encodedEmptyNameFlag.putRawChar8(0xA5);
        const std::vector<std::uint8_t> emptyNameBytes =
            encodedEmptyNameFlag.data();
        dwgBuffer emptyNameInput(emptyNameBytes.data(), emptyNameBytes.size());
        DRW_TextCodec emptyNameDecoder;
        emptyNameDecoder.setVersion(sourceVersion, false);
        emptyNameInput.decoder = &emptyNameDecoder;
        DecodedLayerCmc encodedEmptyName;
        encodedEmptyName.color = emptyNameInput.getCmColor(
            sourceVersion, &encodedEmptyName.rgb24, nullptr,
            &encodedEmptyName.name, &encodedEmptyName.bookName,
            &encodedEmptyName.hasRgbColor, &encodedEmptyName.method,
            &encodedEmptyName.flags, &encodedEmptyName.rawIndex);
        encodedEmptyName.followingByte = emptyNameInput.getRawChar8();
        encodedEmptyName.complete = emptyNameInput.isGood()
            && encodedEmptyName.followingByte == 0xA5
            && emptyNameInput.getPosition() * 8u + emptyNameInput.getBitPos()
                == encodedEmptyNameFlag.bitCount();
        t.expect(c2.complete
                     && c2.color == static_cast<std::uint32_t>(DRW::ColorByLayer)
                     && c2.hasRgbColor && c2.rgb24 == 0x00A600,
                 "ODA-shaped C2 CMC preserves exact zero-blue RGB and framing");
        t.expect(c3Aci104.complete && !c3Aci104.hasRgbColor
                     && c3Aci104.color == 104 && c3Aci104.rgb24 == -1,
                 "ODA-shaped C3 CMC takes ACI 104 from packed method word");
        t.expect(c3Aci255.complete && !c3Aci255.hasRgbColor
                     && c3Aci255.color == 255 && c3Aci255.rgb24 == -1
                     && c3Aci255.method == 0xC3,
                 "ODA-shaped C3 CMC takes ACI 255 from packed method word");
        t.expect(c2.method == 0xC2 && namedRgb.complete
                     && namedRgb.method == 0xC2 && namedRgb.rgb24 == 0x00A600
                     && namedRgb.flags == 3
                     && namedRgb.name == "named color"
                     && namedRgb.bookName == "book palette",
                 "bounded CMC output retains method and named/book color metadata");
        t.expect(flagged.complete && flagged.method == 0xC3
                     && flagged.color == 104 && flagged.flags == 0x80,
                 "CMC decoder retains unrecognized flag bits for fail-closed admission");
        t.expect(badIndex.complete && badIndex.color == 104
                     && badIndex.rawIndex == 7,
                 "CMC decoder exposes nonzero reserved R2004+ index for rejection");
        t.expect(encodedAci.complete && encodedAci.color == 104
                     && encodedAci.method == 0xC3
                     && encodedAci.rawIndex == 0
                     && encodedRgb.complete && encodedRgb.hasRgbColor
                     && encodedRgb.rgb24 == 0x00A600
                     && encodedRgb.rawIndex == 0,
                 "DWG CMC encoder emits ODA-required zero R2004+ index for ACI and RGB");
        t.expect(encodedEmptyName.complete && encodedEmptyName.flags == 1u
                     && encodedEmptyName.name.empty()
                     && encodedEmptyName.color == 104,
                 "CMC writer preserves a flagged empty color-name TV");

        const std::filesystem::path dwgPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layer-color-policy-"
               + std::to_string(static_cast<int>(sourceVersion)) + "-"
               + std::to_string(nonce) + ".dwg");
        struct DwgCleanup {
            std::filesystem::path path;
            ~DwgCleanup() {
                std::error_code cleanupError;
                std::filesystem::remove(path, cleanupError);
            }
        } dwgCleanup{dwgPath};

        dwgRW dwgWriter(dwgPath.string().c_str());
        LayerCmcDwgInterface dwgWriterInterface(&dwgWriter);
        const auto addSourceLayer = [&dwgWriterInterface](const char* name,
                                                          int color,
                                                          int rgb24,
                                                          const char* cmcName = nullptr) {
            DRW_Layer layer;
            layer.name = name;
            layer.color = color;
            layer.color24 = rgb24;
            if (cmcName != nullptr)
                layer.colorName = cmcName;
            dwgWriterInterface.data.layers.push_back(layer);
        };
        addSourceLayer("TRUECOLOR_ZERO_BLUE", static_cast<int>(c2.color),
                       c2.rgb24);
        addSourceLayer("OFF_TRUECOLOR_ZERO_BLUE", -static_cast<int>(c2.color),
                       c2.rgb24);
        addSourceLayer("ACI_104", static_cast<int>(c3Aci104.color),
                       c3Aci104.rgb24);
        addSourceLayer("ACI_255", static_cast<int>(c3Aci255.color),
                       c3Aci255.rgb24);
        addSourceLayer("NAMED_TRUECOLOR", static_cast<int>(c2.color),
                       c2.rgb24, "book palette$named truecolor");
        addSourceLayer("NAMED_ACI", static_cast<int>(c3Aci104.color),
                       c3Aci104.rgb24, "palette$named indexed color");
        addSourceLayer("BOOK_ONLY", static_cast<int>(c3Aci104.color),
                       c3Aci104.rgb24, "book only$");
        const bool dwgWritten = dwgWriter.write(
            &dwgWriterInterface, sourceVersion, true);

        LayerCmcDwgInterface dwgReaderInterface;
        dwgRW dwgReader(dwgPath.string().c_str());
        const bool dwgRead = dwgWritten
            && dwgWriterInterface.layerWritesSucceeded()
            && dwgReader.read(&dwgReaderInterface, false)
            && dwgReader.getError() == DRW::BAD_NONE;
        if (!dwgRead) {
            std::cerr << "generated LAYER DWG route failed: sourceVersion="
                      << static_cast<int>(sourceVersion)
                      << " write=" << dwgWritten
                      << " layerWrites="
                      << dwgWriterInterface.layerWritesSucceeded()
                      << " readError=" << static_cast<int>(dwgReader.getError())
                      << " readVersion=" << static_cast<int>(dwgReader.getVersion())
                      << " layers=" << dwgReaderInterface.data.layers.size()
                      << '\n';
        }
        const auto findDwgLayer = [&dwgReaderInterface](const char* name)
                -> const DRW_Layer* {
            const auto found = std::find_if(
                dwgReaderInterface.data.layers.begin(),
                dwgReaderInterface.data.layers.end(),
                [name](const DRW_Layer& layer) { return layer.name == name; });
            return found == dwgReaderInterface.data.layers.end()
                ? nullptr : &*found;
        };
        const DRW_Layer* dwgTrueColor =
            findDwgLayer("TRUECOLOR_ZERO_BLUE");
        const DRW_Layer* dwgOffTrueColor =
            findDwgLayer("OFF_TRUECOLOR_ZERO_BLUE");
        const DRW_Layer* dwgAci104 = findDwgLayer("ACI_104");
        const DRW_Layer* dwgAci255 = findDwgLayer("ACI_255");
        const DRW_Layer* dwgNamedTrueColor = findDwgLayer("NAMED_TRUECOLOR");
        const DRW_Layer* dwgNamedAci = findDwgLayer("NAMED_ACI");
        const DRW_Layer* dwgBookOnly = findDwgLayer("BOOK_ONLY");
        const bool dwgLayersMatch = dwgRead
            && dwgTrueColor != nullptr
            && dwgTrueColor->color == static_cast<int>(DRW::ColorByLayer)
            && dwgTrueColor->color24 == 0x00A600
            && dwgOffTrueColor != nullptr
            && dwgOffTrueColor->color == -static_cast<int>(DRW::ColorByLayer)
            && dwgOffTrueColor->color24 == 0x00A600
            && dwgAci104 != nullptr && dwgAci104->color == 104
            && dwgAci104->color24 == -1
            && dwgAci255 != nullptr && dwgAci255->color == 255
            && dwgAci255->color24 == -1
            && dwgNamedTrueColor != nullptr
            && dwgNamedTrueColor->color == 256
            && dwgNamedTrueColor->color24 == 0x00A600
            && dwgNamedTrueColor->colorName
                == "book palette$named truecolor"
            && dwgNamedTrueColor->colorDwgMethod() == 0xC2u
            && dwgNamedTrueColor->hasDwgColorCmcMetadata()
            && dwgNamedTrueColor->colorDwgFlags() == 3u
            && dwgNamedTrueColor->colorDwgRawIndex() == 0u
            && dwgNamedTrueColor->colorDwgName() == "named truecolor"
            && dwgNamedTrueColor->colorDwgBookName() == "book palette"
            && dwgNamedAci != nullptr && dwgNamedAci->color == 104
            && dwgNamedAci->color24 == -1
            && dwgNamedAci->colorName == "palette$named indexed color"
            && dwgNamedAci->colorDwgMethod() == 0xC3u
            && dwgNamedAci->hasDwgColorCmcMetadata()
            && dwgNamedAci->colorDwgFlags() == 3u
            && dwgNamedAci->colorDwgRawIndex() == 0u
            && dwgNamedAci->colorDwgName() == "named indexed color"
            && dwgNamedAci->colorDwgBookName() == "palette"
            && dwgBookOnly != nullptr && dwgBookOnly->color == 104
            && dwgBookOnly->colorName == "book only$"
            && dwgBookOnly->hasDwgColorCmcMetadata()
            && dwgBookOnly->colorDwgFlags() == 2u
            && dwgBookOnly->colorDwgRawIndex() == 0u
            && dwgBookOnly->colorDwgName().empty()
            && dwgBookOnly->colorDwgBookName() == "book only";
        t.expect(dwgLayersMatch,
                 "generated full DWG LAYER CMC records decode without loss");
        if (dwgRead && !dwgLayersMatch) {
            for (const DRW_Layer& layer : dwgReaderInterface.data.layers)
                std::cerr << "  parsed layer " << layer.name
                          << " color=" << layer.color
                          << " rgb=" << layer.color24 << '\n';
        }
        if (!dwgLayersMatch)
            continue;

        const DRW_Layer copiedNamedLayer = *dwgNamedTrueColor;
        t.expect(copiedNamedLayer.colorDwgMethod() == 0xC2u
                     && copiedNamedLayer.hasDwgColorCmcMetadata()
                     && copiedNamedLayer.colorDwgFlags() == 3u
                     && copiedNamedLayer.colorDwgRawIndex() == 0u
                     && copiedNamedLayer.colorName
                         == "book palette$named truecolor",
                 "LAYER copy preserves raw CMC metadata and names");
        DRW_Layer resetNamedLayer = copiedNamedLayer;
        resetNamedLayer.reset();
        t.expect(resetNamedLayer.colorDwgMethod() == 0u
                     && !resetNamedLayer.hasDwgColorCmcMetadata()
                     && resetNamedLayer.colorDwgFlags() == 0u
                     && resetNamedLayer.colorDwgRawIndex() == 0u
                     && resetNamedLayer.colorDwgName().empty()
                     && resetNamedLayer.colorDwgBookName().empty()
                     && resetNamedLayer.colorName.empty(),
                 "LAYER reset clears parsed CMC metadata and names");

        const std::filesystem::path replayDwgPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layer-color-replay-"
               + std::to_string(static_cast<int>(sourceVersion)) + "-"
               + std::to_string(nonce) + ".dwg");
        DwgCleanup replayDwgCleanup{replayDwgPath};
        dwgRW replayWriter(replayDwgPath.string().c_str());
        LayerCmcDwgInterface replayWriterInterface(&replayWriter);
        replayWriterInterface.data.layers = dwgReaderInterface.data.layers;
        const bool replayWritten = replayWriter.write(
            &replayWriterInterface, sourceVersion, true);
        LayerCmcDwgInterface replayReaderInterface;
        dwgRW replayReader(replayDwgPath.string().c_str());
        const bool replayRead = replayWritten
            && replayWriterInterface.layerWritesSucceeded()
            && replayReader.read(&replayReaderInterface, false)
            && replayReader.getError() == DRW::BAD_NONE;
        const auto replayNamed = std::find_if(
            replayReaderInterface.data.layers.begin(),
            replayReaderInterface.data.layers.end(),
            [](const DRW_Layer& layer) {
                return layer.name == "NAMED_TRUECOLOR";
            });
        const auto replayBookOnly = std::find_if(
            replayReaderInterface.data.layers.begin(),
            replayReaderInterface.data.layers.end(),
            [](const DRW_Layer& layer) { return layer.name == "BOOK_ONLY"; });
        t.expect(replayRead
                     && replayNamed != replayReaderInterface.data.layers.end()
                     && replayNamed->color == 256
                     && replayNamed->color24 == 0x00A600
                     && replayNamed->colorName
                         == "book palette$named truecolor"
                     && replayNamed->colorDwgMethod() == 0xC2u
                     && replayNamed->colorDwgFlags() == 3u
                     && replayNamed->colorDwgBookName() == "book palette"
                     && replayRead
                     && replayBookOnly != replayReaderInterface.data.layers.end()
                     && replayBookOnly->colorName == "book only$"
                     && replayBookOnly->colorDwgFlags() == 2u
                     && replayBookOnly->colorDwgBookName() == "book only",
                 "parsed LAYER CMC method/RGB/name/book rewrites and rereads");

        // Export only the parsed LAYER table here.  The generated DWG's
        // unrelated default OBJECT graph has its own output-inventory tests
        // and must not obscure the CMC-to-LAYER route with unrelated objects.
        dx_data source;
        source.layers = dwgReaderInterface.data.layers;
        for (DRW_Layer& layer : source.layers)
            layer.colorName.clear();
        DRW_Layer explicitAciAndTrueColor;
        explicitAciAndTrueColor.name = "EXPLICIT_ACI_AND_TRUECOLOR";
        explicitAciAndTrueColor.color = 3;
        explicitAciAndTrueColor.color24 = 0x00A600;
        source.layers.push_back(explicitAciAndTrueColor);

        for (const bool binary : {false, true}) {
            for (const DRW::Version version :
                 {DRW::AC1015, DRW::AC1018, DRW::AC1032}) {
            const bool trueColorRepresentable = version > DRW::AC1015;
            const std::string downlevelSentinel = "layer-truecolor-downlevel";
            if (!trueColorRepresentable) {
                std::ofstream prior(path, std::ios::binary | std::ios::trunc);
                prior << downlevelSentinel;
            }
            FixtureInterface exporter;
            const bool exported = exporter.fileExport(
                path.string(), version, binary, &source, false);
            if (!trueColorRepresentable) {
                std::ifstream refusedFile(path, std::ios::binary);
                const std::string refusedContents(
                    (std::istreambuf_iterator<char>(refusedFile)),
                    std::istreambuf_iterator<char>());
                t.expect(!exported && refusedContents == downlevelSentinel,
                    binary
                        ? "binary AC1015 refuses unrepresentable LAYER truecolor atomically"
                        : "ASCII AC1015 refuses unrepresentable LAYER truecolor atomically");
                continue;
            }
            t.expect(exported,
                     "representable LAYER CMC color routes write in ASCII/binary DXF");

            const int expectedRgb = version > DRW::AC1015 ? 0x00A600 : -1;
            const auto expectTags = [&](const char* name, int expectedAci,
                                        int rgb) {
                DxfLayerColorTags tags;
                const bool parsed = readDxfLayerColorTags(
                    path, binary, name, tags);
                t.expect(exported && parsed && tags.color62 == expectedAci
                             && (rgb < 0
                                 ? !tags.hasColor420
                                 : tags.hasColor420 && tags.color420 == rgb),
                         "literal LAYER group 62/420 values match color policy");
            };
            // The existing dxfColors palette plus LibreCAD's closest-index
            // metric maps RGB 00A600 to ACI 94. The fallback is only an ACI
            // compatibility value; group 420 remains the exact modern RGB.
            expectTags("TRUECOLOR_ZERO_BLUE", 94, expectedRgb);
            expectTags("OFF_TRUECOLOR_ZERO_BLUE", -94, expectedRgb);
            expectTags("ACI_104", 104, -1);
            expectTags("ACI_255", 255, -1);
            expectTags("EXPLICIT_ACI_AND_TRUECOLOR", 3, expectedRgb);

            FixtureInterface importer;
            dx_data reopened;
            const bool imported = exported
                && importer.fileImport(path.string(), &reopened, false);
            const auto findLayer = [&reopened](const std::string& name)
                    -> const DRW_Layer* {
                const auto found = std::find_if(
                    reopened.layers.begin(), reopened.layers.end(),
                    [&name](const DRW_Layer& layer) {
                        return layer.name == name;
                    });
                return found == reopened.layers.end() ? nullptr : &*found;
            };
            const DRW_Layer* reopenedTrueColor =
                findLayer("TRUECOLOR_ZERO_BLUE");
            const DRW_Layer* reopenedOffTrueColor =
                findLayer("OFF_TRUECOLOR_ZERO_BLUE");
            const DRW_Layer* reopenedAci104 = findLayer("ACI_104");
            const DRW_Layer* reopenedAci255 = findLayer("ACI_255");
            const DRW_Layer* reopenedExplicit =
                findLayer("EXPLICIT_ACI_AND_TRUECOLOR");
            t.expect(imported && reopenedTrueColor != nullptr
                         && reopenedTrueColor->color == 94
                         && reopenedTrueColor->color24 == expectedRgb,
                     "truecolor LAYER readback retains fallback and exact RGB");
            t.expect(imported && reopenedOffTrueColor != nullptr
                         && reopenedOffTrueColor->color == -94
                         && reopenedOffTrueColor->color24 == expectedRgb,
                     "truecolor LAYER readback retains off state and exact RGB");
            t.expect(imported && reopenedAci104 != nullptr
                         && reopenedAci104->color == 104
                         && reopenedAci104->color24 == -1
                         && reopenedAci255 != nullptr
                         && reopenedAci255->color == 255
                         && reopenedAci255->color24 == -1,
                     "explicit ACI LAYER values are not palette-remapped");
            t.expect(imported && reopenedExplicit != nullptr
                         && reopenedExplicit->color == 3
                         && reopenedExplicit->color24 == expectedRgb,
                     "explicit ACI is preserved alongside independent truecolor");
            }

        dx_data namedSource;
        namedSource.layers = dwgReaderInterface.data.layers;
        for (const bool binary : {false, true}) {
            FixtureInterface namedExporter;
            const bool namedExported = namedExporter.fileExport(
                path.string(), DRW::AC1032, binary, &namedSource, false);
            DxfLayerColorTags namedRgbTags, namedAciTags;
            const bool namedTagsRead = namedExported
                && readDxfLayerColorTags(path, binary, "NAMED_TRUECOLOR",
                                         namedRgbTags)
                && readDxfLayerColorTags(path, binary, "NAMED_ACI",
                                         namedAciTags);
            DxfLayerColorTags namedBookOnlyTags;
            const bool namedBookOnlyRead = namedTagsRead
                && readDxfLayerColorTags(path, binary, "BOOK_ONLY",
                                         namedBookOnlyTags);
            t.expect(namedBookOnlyRead && namedRgbTags.hasColor420
                         && namedRgbTags.color420 == 0x00A600
                         && namedRgbTags.hasColor430
                         && namedRgbTags.color430
                             == "book palette$named truecolor"
                         && namedAciTags.color62 == 104
                         && namedAciTags.hasColor430
                         && namedAciTags.color430
                             == "palette$named indexed color"
                         && namedBookOnlyTags.hasColor430
                         && namedBookOnlyTags.color430 == "book only$",
                     "ASCII/Binary DXF LAYER writes CMC group 430 with RGB, ACI, or book-only name");

            FixtureInterface namedImporter;
            dx_data reopenedNamed;
            const bool namedImported = namedTagsRead
                && namedImporter.fileImport(path.string(), &reopenedNamed,
                                            false);
            const auto findNamedLayer = [&reopenedNamed](const char* name)
                    -> const DRW_Layer* {
                const auto found = std::find_if(
                    reopenedNamed.layers.begin(), reopenedNamed.layers.end(),
                    [name](const DRW_Layer& layer) {
                        return layer.name == name;
                    });
                return found == reopenedNamed.layers.end() ? nullptr : &*found;
            };
            const DRW_Layer* reopenedNamedRgb =
                findNamedLayer("NAMED_TRUECOLOR");
            const DRW_Layer* reopenedNamedAci = findNamedLayer("NAMED_ACI");
            const DRW_Layer* reopenedBookOnly = findNamedLayer("BOOK_ONLY");
            t.expect(namedImported && reopenedNamedRgb != nullptr
                         && reopenedNamedRgb->colorName
                             == "book palette$named truecolor"
                         && reopenedNamedRgb->color24 == 0x00A600
                         && reopenedNamedAci != nullptr
                         && reopenedNamedAci->colorName
                             == "palette$named indexed color"
                         && reopenedNamedAci->color == 104
                         && !reopenedNamedAci->hasDwgColorCmcMetadata()
                         && reopenedNamedAci->colorDwgFlags() == 0u
                         && reopenedBookOnly != nullptr
                         && reopenedBookOnly->colorName == "book only$"
                         && !reopenedBookOnly->hasDwgColorCmcMetadata()
                         && reopenedBookOnly->colorDwgName().empty()
                         && reopenedBookOnly->colorDwgBookName().empty(),
                     "ASCII/Binary DXF LAYER group 430 parses back without loss");
        }

        for (const auto invalidMetadata : {
                 std::pair<std::uint8_t, std::uint16_t>{0x80u, 0u},
                 std::pair<std::uint8_t, std::uint16_t>{0u, 7u}}) {
            DRW_Layer invalid;
            invalid.name = "INVALID_CMC_METADATA";
            invalid.color = 104;
            DrwObjectEncodeTestAccess::setLayerColorCmc(
                invalid, 0xC3u, invalidMetadata.first, invalidMetadata.second,
                {}, {});
            dwgBufferW body, strings, handles;
            const bool encoded = invalid.encodeDwg(
                sourceVersion, &body, &strings, &handles);
            t.expect(!encoded && body.data().empty()
                         && strings.data().empty() && handles.data().empty(),
                     "unsupported LAYER CMC flags/index refuse before output");
        }

        std::ifstream namedBaselineStream(path, std::ios::binary);
        const std::string namedBaseline(
            (std::istreambuf_iterator<char>(namedBaselineStream)),
            std::istreambuf_iterator<char>());
        FixtureInterface legacyNamedExporter;
        const bool legacyNamedRejected = !legacyNamedExporter.fileExport(
            path.string(), DRW::AC1015, false, &namedSource, false);
        std::ifstream afterLegacyStream(path, std::ios::binary);
        const std::string afterLegacy(
            (std::istreambuf_iterator<char>(afterLegacyStream)),
            std::istreambuf_iterator<char>());
        t.expect(!namedBaseline.empty() && legacyNamedRejected
                     && afterLegacy == namedBaseline,
                 "legacy DXF refuses unrepresentable LAYER color-book names atomically");

            std::ifstream baselineStream(path, std::ios::binary);
            const std::string baseline(
                (std::istreambuf_iterator<char>(baselineStream)),
                std::istreambuf_iterator<char>());
            t.expect(!baseline.empty(),
                     "valid LAYER output establishes a destination baseline");

        struct InvalidLayerControl {
            int color;
            int color24;
            DRW_LW_Conv::lineWidth lineWeight;
        };
        const std::vector<InvalidLayerControl> invalidControls{
            {0, -1, DRW_LW_Conv::widthDefault},
            {0, 0x00A600, DRW_LW_Conv::widthDefault},
            {static_cast<int>(DRW::ColorByLayer), -1,
             DRW_LW_Conv::widthDefault},
            {-static_cast<int>(DRW::ColorByLayer), -1,
             DRW_LW_Conv::widthDefault},
            {3, -1, DRW_LW_Conv::widthByLayer},
            {3, -1, DRW_LW_Conv::widthByBlock},
            {3, -1, static_cast<DRW_LW_Conv::lineWidth>(24)}
        };
            for (const InvalidLayerControl& control : invalidControls) {
                dx_data invalid;
                DRW_Layer layer;
                layer.name = "INVALID_LAYER_COLOR_CONTROL";
                layer.color = control.color;
                layer.color24 = control.color24;
                layer.lWeight = control.lineWeight;
                invalid.layers.push_back(layer);

                FixtureInterface rejectingExporter;
                const bool rejected = !rejectingExporter.fileExport(
                    path.string(), DRW::AC1032, binary, &invalid, false);
                std::ifstream afterStream(path, std::ios::binary);
                const std::string after(
                    (std::istreambuf_iterator<char>(afterStream)),
                    std::istreambuf_iterator<char>());
                t.expect(rejected && after == baseline,
                         "invalid LAYER color/lineweight fails atomically");
            }
        }
    }

    std::filesystem::remove(path, error);
}

void testLayerTrueColorVersionLossRefusalAndRetry(TestContext& t) {
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-layer-rgb-version-loss-"
           + std::to_string(std::chrono::steady_clock::now()
                                .time_since_epoch().count()));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary LAYER RGB version-loss directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    class DirectLayerWriter final : public dx_iface {
    public:
        DRW_Layer layer;
        bool emitted = false;
        void writeLayers() override {
            emitted = dxfW->writeLayer(&layer);
        }
    };

    for (const bool binary : {false, true}) {
        const auto output = directory
            / (binary ? "rgb-binary.dxf" : "rgb-ascii.dxf");
        const std::string sentinel = "layer-rgb-version-sentinel";
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
        }
        DirectLayerWriter writer;
        dx_data data;
        writer.cData = &data;
        writer.currentBlock = data.mBlock;
        writer.layer.name = "RGB_LAYER";
        writer.layer.color = 1;
        writer.layer.color24 = 0x123456;
        dxfRW codec(output.string().c_str());
        writer.dxfW = &codec;

        const bool refused = !codec.write(&writer, DRW::AC1015, binary);
        std::ifstream prior(output, std::ios::binary);
        const std::string priorContents(
            (std::istreambuf_iterator<char>(prior)),
            std::istreambuf_iterator<char>());
        const bool refusalIsAtomic = refused && !writer.emitted
            && priorContents == sentinel;
        t.expect(refusalIsAtomic,
            binary ? "binary AC1015 refuses LAYER truecolor atomically"
                   : "ASCII AC1015 refuses LAYER truecolor atomically");
        if (!refusalIsAtomic)
            continue;

        const bool retried = codec.write(&writer, DRW::AC1018, binary);
        dx_iface reader;
        dx_data readback;
        const bool loaded = retried && reader.fileImport(
            output.string(), &readback, false);
        const auto found = std::find_if(readback.layers.begin(),
            readback.layers.end(), [](const DRW_Layer& value) {
                return value.name == "RGB_LAYER";
            });
        t.expect(loaded && found != readback.layers.end()
                     && found->color24 == 0x123456,
                 binary ? "binary AC1018 retry reads back LAYER truecolor"
                        : "ASCII AC1018 retry reads back LAYER truecolor");
    }
}

void testViewVportAmbientColorCmc(TestContext& t) {
    struct TempFiles {
        std::vector<std::filesystem::path> paths;
        ~TempFiles() {
            for (const std::filesystem::path& path : paths) {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        }
    } cleanup;
    const auto makePath = [&cleanup](const char* role,
                                     const char* extension) {
        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        std::filesystem::path path = std::filesystem::temp_directory_path()
            / (std::string("libdxfrw-view-vport-cmc-") + role + "-"
               + std::to_string(nonce) + extension);
        cleanup.paths.push_back(path);
        return path;
    };

    for (const DRW::Version version : {DRW::AC1024, DRW::AC1032}) {
        const std::filesystem::path sourcePath =
            makePath("source", ".dwg");
        dwgRW writer(sourcePath.string().c_str());
        ViewVportCmcDwgInterface writerInterface(&writer);

        DRW_Vport sourceVport;
        sourceVport.name = "CMC_VPORT";
        sourceVport.ambientColor = 256u;
        sourceVport.ambientColorRgb = 0x123456;
        sourceVport.ambientColorName = "palette$cool blue";
        writerInterface.data.VPorts.push_back(sourceVport);

        DRW_View sourceView;
        sourceView.name = "CMC_VIEW";
        sourceView.m_ambientColor = 42u;
        sourceView.m_ambientColorName = "book only$";
        writerInterface.data.views.push_back(sourceView);
        DRW_View sourceViewEmptyBook;
        sourceViewEmptyBook.name = "CMC_VIEW_EMPTY_BOOK";
        sourceViewEmptyBook.m_ambientColor = 43u;
        sourceViewEmptyBook.m_ambientColorName = "$empty-book color";
        writerInterface.data.views.push_back(sourceViewEmptyBook);

        const bool wrote = writer.write(&writerInterface, version, true);
        t.expect(wrote && writerInterface.tableWritesSucceeded(),
                 "generated DWG writes VIEW/VPORT ambient CMC records");
        if (!wrote || !writerInterface.tableWritesSucceeded())
            continue;

        ViewVportCmcDwgInterface readerInterface;
        dwgRW reader(sourcePath.string().c_str());
        const bool read = reader.read(&readerInterface, false)
            && reader.getError() == DRW::BAD_NONE;
        const auto parsedVport = std::find_if(
            readerInterface.data.VPorts.begin(),
            readerInterface.data.VPorts.end(),
            [](const DRW_Vport& value) { return value.name == "CMC_VPORT"; });
        const auto parsedView = std::find_if(
            readerInterface.data.views.begin(),
            readerInterface.data.views.end(),
            [](const DRW_View& value) { return value.name == "CMC_VIEW"; });
        const auto parsedEmptyBookView = std::find_if(
            readerInterface.data.views.begin(), readerInterface.data.views.end(),
            [](const DRW_View& value) {
                return value.name == "CMC_VIEW_EMPTY_BOOK";
            });
        const bool vportMatches = read
            && parsedVport != readerInterface.data.VPorts.end()
            && parsedVport->ambientColor == 256u
            && parsedVport->ambientColorRgb == 0x123456
            && parsedVport->ambientColorName == "palette$cool blue"
            && parsedVport->ambientColorDwgCmc().present
            && parsedVport->ambientColorDwgCmc().method == dwgColor::RGB
            && parsedVport->ambientColorDwgCmc().flags == 3u
            && parsedVport->ambientColorDwgCmc().rawIndex == 0u
            && parsedVport->ambientColorDwgCmc().colorName == "cool blue"
            && parsedVport->ambientColorDwgCmc().bookName == "palette";
        const bool viewMatches = read
            && parsedView != readerInterface.data.views.end()
            && parsedView->m_ambientColor == 42u
            && parsedView->m_ambientColorRgb == -1
            && parsedView->m_ambientColorName == "book only$"
            && parsedView->ambientColorDwgCmc().present
            && parsedView->ambientColorDwgCmc().method == dwgColor::ACI
            && parsedView->ambientColorDwgCmc().flags == 2u
            && parsedView->ambientColorDwgCmc().rawIndex == 0u
            && parsedView->ambientColorDwgCmc().colorName.empty()
            && parsedView->ambientColorDwgCmc().bookName == "book only";
        const bool emptyBookViewMatches = read
            && parsedEmptyBookView != readerInterface.data.views.end()
            && parsedEmptyBookView->m_ambientColor == 43u
            && parsedEmptyBookView->m_ambientColorName
                == "$empty-book color"
            && parsedEmptyBookView->ambientColorDwgCmc().flags == 3u
            && parsedEmptyBookView->ambientColorDwgCmc().colorName
                == "empty-book color"
            && parsedEmptyBookView->ambientColorDwgCmc().bookName.empty();
        t.expect(vportMatches && viewMatches && emptyBookViewMatches,
                 "DWG VIEW/VPORT retain CMC method, flags, index, and names");
        if (!vportMatches || !viewMatches || !emptyBookViewMatches)
            continue;

        const DRW_Vport copiedVport = *parsedVport;
        const DRW_View copiedView = *parsedView;
        t.expect(copiedVport.ambientColorDwgCmc().flags == 3u
                     && copiedVport.ambientColorName
                         == "palette$cool blue"
                     && copiedView.ambientColorDwgCmc().flags == 2u
                     && copiedView.m_ambientColorName == "book only$",
                 "VIEW/VPORT copies preserve raw ambient CMC metadata");
        DRW_Vport resetVport = copiedVport;
        resetVport.reset();
        DRW_View resetView = copiedView;
        resetView.reset();
        t.expect(!resetVport.ambientColorDwgCmc().present
                     && resetVport.ambientColorDwgCmc().flags == 0u
                     && resetVport.ambientColorName.empty()
                     && !resetView.ambientColorDwgCmc().present
                     && resetView.ambientColorDwgCmc().flags == 0u
                     && resetView.m_ambientColorName.empty(),
                 "VIEW/VPORT reset clears ambient CMC provenance");

        const std::filesystem::path replayPath = makePath("replay", ".dwg");
        dwgRW replayWriter(replayPath.string().c_str());
        ViewVportCmcDwgInterface replayWriterInterface(&replayWriter);
        replayWriterInterface.data.VPorts = readerInterface.data.VPorts;
        replayWriterInterface.data.views = readerInterface.data.views;
        const bool replayWrote = replayWriter.write(
            &replayWriterInterface, version, true);
        ViewVportCmcDwgInterface replayReaderInterface;
        dwgRW replayReader(replayPath.string().c_str());
        const bool replayRead = replayWrote
            && replayWriterInterface.tableWritesSucceeded()
            && replayReader.read(&replayReaderInterface, false)
            && replayReader.getError() == DRW::BAD_NONE;
        const auto replayedVport = std::find_if(
            replayReaderInterface.data.VPorts.begin(),
            replayReaderInterface.data.VPorts.end(),
            [](const DRW_Vport& value) { return value.name == "CMC_VPORT"; });
        const auto replayedView = std::find_if(
            replayReaderInterface.data.views.begin(),
            replayReaderInterface.data.views.end(),
            [](const DRW_View& value) { return value.name == "CMC_VIEW"; });
        const auto replayedEmptyBookView = std::find_if(
            replayReaderInterface.data.views.begin(),
            replayReaderInterface.data.views.end(),
            [](const DRW_View& value) {
                return value.name == "CMC_VIEW_EMPTY_BOOK";
            });
        t.expect(replayRead
                     && replayedVport
                         != replayReaderInterface.data.VPorts.end()
                     && replayedVport->ambientColorDwgCmc().method
                         == dwgColor::RGB
                     && replayedVport->ambientColorDwgCmc().flags == 3u
                     && replayedVport->ambientColorName
                         == "palette$cool blue"
                     && replayedView
                         != replayReaderInterface.data.views.end()
                     && replayedView->ambientColorDwgCmc().method
                         == dwgColor::ACI
                     && replayedView->ambientColorDwgCmc().flags == 2u
                     && replayedView->m_ambientColorName == "book only$"
                     && replayedEmptyBookView
                         != replayReaderInterface.data.views.end()
                     && replayedEmptyBookView->ambientColorDwgCmc().flags == 3u
                     && replayedEmptyBookView->m_ambientColorName
                         == "$empty-book color",
                 "DWG VIEW/VPORT CMC metadata replays and rereads");
    }

    for (const bool binary : {false, true}) {
        const std::filesystem::path dxfPath = makePath("output", ".dxf");
        dx_data source;
        DRW_Vport vport;
        vport.name = "*ACTIVE";
        vport.ambientColor = 256u;
        vport.ambientColorRgb = 0x123456;
        vport.ambientColorName = "palette$cool blue";
        source.VPorts.push_back(vport);
        DRW_View view;
        view.name = "CMC_VIEW";
        view.m_ambientColor = 42u;
        source.views.push_back(view);

        FixtureInterface exporter;
        const bool exported = exporter.fileExport(
            dxfPath.string(), DRW::AC1032, binary, &source, false);
        DxfAmbientColorTags vportTags, viewTags;
        const bool tagsRead = exported
            && readDxfAmbientColorTags(dxfPath, binary, "VPORT", "VPORT",
                                       "*ACTIVE", vportTags)
            && readDxfAmbientColorTags(dxfPath, binary, "VIEW", "VIEW",
                                       "CMC_VIEW", viewTags);
        t.expect(tagsRead && vportTags.color63 == 256
                     && vportTags.hasColor421
                     && vportTags.color421 == 0x123456
                     && vportTags.hasColor431
                     && vportTags.color431 == "palette$cool blue"
                     && viewTags.color63 == 42
                     && !viewTags.hasColor421
                     && !viewTags.hasColor431,
                 "ASCII/Binary DXF preserves VIEW/VPORT ambient color groups");

        DRW_Vport duplicatedAciIndexVport;
        duplicatedAciIndexVport.name = "CMC_ACI_DUPLICATED_INDEX";
        duplicatedAciIndexVport.ambientColor = 250u;
        DrwObjectEncodeTestAccess::setVportAmbientCmc(
            duplicatedAciIndexVport, dwgColor::ACI, 0u, 250u, {}, {});
        dx_data duplicatedAciIndexSource;
        // The writer emits the first VPORT row as *ACTIVE. Keep a real active
        // row before this named metadata witness so the physical name lookup
        // actually reaches the intended record.
        DRW_Vport activeVport;
        activeVport.name = "*ACTIVE";
        duplicatedAciIndexSource.VPorts.push_back(activeVport);
        duplicatedAciIndexSource.VPorts.push_back(duplicatedAciIndexVport);
        const std::filesystem::path duplicatedAciPath =
            makePath(binary ? "aci-duplicate-index-binary"
                            : "aci-duplicate-index-ascii", ".dxf");
        FixtureInterface duplicatedAciExporter;
        const bool duplicatedAciExported = duplicatedAciExporter.fileExport(
            duplicatedAciPath.string(), DRW::AC1032, binary,
            &duplicatedAciIndexSource, false);
        DxfAmbientColorTags duplicatedAciTags;
        const bool duplicatedAciTagsRead = duplicatedAciExported
            && readDxfAmbientColorTags(
                duplicatedAciPath, binary, "VPORT", "VPORT",
                "CMC_ACI_DUPLICATED_INDEX", duplicatedAciTags);
        t.expect(duplicatedAciTagsRead
                     && duplicatedAciTags.color63 == 250
                     && !duplicatedAciTags.hasColor421
                     && !duplicatedAciTags.hasColor431,
                 "VPORT DXF projects a redundant packed ACI reserved-index value");
        FixtureInterface duplicatedAciImporter;
        dx_data duplicatedAciReadback;
        const bool duplicatedAciRead = duplicatedAciExported
            && duplicatedAciImporter.fileImport(
                duplicatedAciPath.string(), &duplicatedAciReadback, false);
        const auto duplicatedAciRow = std::find_if(
            duplicatedAciReadback.VPorts.begin(),
            duplicatedAciReadback.VPorts.end(),
            [](const DRW_Vport& value) {
                return value.name == "CMC_ACI_DUPLICATED_INDEX";
            });
        t.expect(duplicatedAciRead
                     && duplicatedAciReadback.VPorts.size() == 2u
                     && duplicatedAciRow != duplicatedAciReadback.VPorts.end()
                     && duplicatedAciRow->ambientColor == 250u
                     && duplicatedAciRow->ambientColorRgb == -1
                     && duplicatedAciRow->ambientColorName.empty(),
                 "named redundant-ACI VPORT survives physical output and readback");

        dwgBufferW refusedDwgBody, refusedDwgStrings, refusedDwgHandles;
        const bool duplicatedAciDwgEncoded =
            duplicatedAciIndexVport.encodeDwg(
                DRW::AC1024, &refusedDwgBody, &refusedDwgStrings,
                &refusedDwgHandles);
        t.expect(!duplicatedAciDwgEncoded && refusedDwgBody.data().empty()
                     && refusedDwgStrings.data().empty()
                     && refusedDwgHandles.data().empty(),
                 "VPORT DWG re-encoding still rejects nonzero reserved CMC index");

        DRW_Vport mismatchedAciIndexVport = duplicatedAciIndexVport;
        DrwObjectEncodeTestAccess::setVportAmbientCmc(
            mismatchedAciIndexVport, dwgColor::ACI, 0u, 249u, {}, {});
        dx_data mismatchedAciIndexSource;
        mismatchedAciIndexSource.VPorts.push_back(mismatchedAciIndexVport);
        const std::string mismatchedAciSentinel =
            "preserve existing DXF for mismatched VPORT CMC index\n";
        {
            std::ofstream output(duplicatedAciPath, std::ios::binary);
            output << mismatchedAciSentinel;
        }
        FixtureInterface mismatchedAciExporter;
        const bool mismatchedAciRejected = !mismatchedAciExporter.fileExport(
            duplicatedAciPath.string(), DRW::AC1032, binary,
            &mismatchedAciIndexSource, false);
        std::ifstream mismatchedAciOutput(duplicatedAciPath,
                                          std::ios::binary);
        const std::string mismatchedAciBytes(
            (std::istreambuf_iterator<char>(mismatchedAciOutput)),
            std::istreambuf_iterator<char>());
        t.expect(mismatchedAciRejected
                     && mismatchedAciBytes == mismatchedAciSentinel,
                 "VPORT refuses a nonzero CMC index that differs from packed ACI");

        FixtureInterface importer;
        dx_data reopened;
        const bool imported = tagsRead
            && importer.fileImport(dxfPath.string(), &reopened, false);
        const auto reopenedVport = std::find_if(
            reopened.VPorts.begin(), reopened.VPorts.end(),
            [](const DRW_Vport& value) { return value.name == "*ACTIVE"; });
        const auto reopenedView = std::find_if(
            reopened.views.begin(), reopened.views.end(),
            [](const DRW_View& value) { return value.name == "CMC_VIEW"; });
        t.expect(imported && reopenedVport != reopened.VPorts.end()
                     && reopenedVport->ambientColor == 256u
                     && reopenedVport->ambientColorRgb == 0x123456
                     && reopenedVport->ambientColorName
                         == "palette$cool blue"
                     && !reopenedVport->ambientColorDwgCmc().present
                     && reopenedView != reopened.views.end()
                     && reopenedView->m_ambientColor == 42u
                     && reopenedView->m_ambientColorName.empty()
                     && !reopenedView->ambientColorDwgCmc().present,
                 "DXF VIEW/VPORT color import clears DWG-only CMC metadata");

        const std::string sentinel = "keep existing DXF destination";
        {
            std::ofstream output(dxfPath, std::ios::binary);
            output << sentinel;
        }
        FixtureInterface legacyExporter;
        const bool legacyRejected = !legacyExporter.fileExport(
            dxfPath.string(), DRW::AC1018, binary, &source, false);
        std::ifstream afterStream(dxfPath, std::ios::binary);
        const std::string after((std::istreambuf_iterator<char>(afterStream)),
                                std::istreambuf_iterator<char>());
        t.expect(legacyRejected && after == sentinel,
                 "legacy DXF refuses unrepresentable ambient color atomically");

        std::array<DRW_View, 2> richViews;
        richViews[0].name = "RICH_RGB_VIEW";
        richViews[0].m_ambientColor = 256u;
        richViews[0].m_ambientColorRgb = 0x123456;
        richViews[1].name = "RICH_NAMED_VIEW";
        richViews[1].m_ambientColor = 43u;
        richViews[1].m_ambientColorName = "palette$view color";
        for (const DRW_View& richView : richViews) {
            dx_data richViewSource;
            richViewSource.views.push_back(richView);
            {
                std::ofstream output(dxfPath, std::ios::binary);
                output << sentinel;
            }
            FixtureInterface richViewExporter;
            const bool richViewRejected = !richViewExporter.fileExport(
                dxfPath.string(), DRW::AC1032, binary, &richViewSource, false);
            std::ifstream afterRichViewStream(dxfPath, std::ios::binary);
            const std::string afterRichView(
                (std::istreambuf_iterator<char>(afterRichViewStream)),
                std::istreambuf_iterator<char>());
            t.expect(richViewRejected && afterRichView == sentinel,
                     "VIEW refuses undocumented RGB/name DXF groups atomically");
        }
    }

    for (const auto invalidMetadata : {
             std::pair<std::uint8_t, std::uint16_t>{0x80u, 0u},
             std::pair<std::uint8_t, std::uint16_t>{0u, 7u}}) {
        DRW_Vport invalidVport;
        invalidVport.ambientColor = 42u;
        DrwObjectEncodeTestAccess::setVportAmbientCmc(
            invalidVport, dwgColor::ACI, invalidMetadata.first,
            invalidMetadata.second, {}, {});
        dwgBufferW vportBody, vportStrings, vportHandles;
        const bool vportEncoded = invalidVport.encodeDwg(
            DRW::AC1024, &vportBody, &vportStrings, &vportHandles);

        DRW_View invalidView;
        invalidView.m_ambientColor = 42u;
        DrwObjectEncodeTestAccess::setViewAmbientCmc(
            invalidView, dwgColor::ACI, invalidMetadata.first,
            invalidMetadata.second, {}, {});
        dwgBufferW viewBody, viewStrings, viewHandles;
        const bool viewEncoded = DrwObjectEncodeTestAccess::encodeView(
            invalidView, DRW::AC1024, &viewBody, &viewStrings, &viewHandles);
        t.expect(!vportEncoded && vportBody.data().empty()
                     && vportStrings.data().empty()
                     && vportHandles.data().empty()
                     && !viewEncoded && viewBody.data().empty()
                     && viewStrings.data().empty()
                     && viewHandles.data().empty(),
                 "invalid VIEW/VPORT CMC flags/index refuse before output");
    }

    DRW_Vport unsupportedVport;
    unsupportedVport.ambientColor = 7u;
    DrwObjectEncodeTestAccess::setVportAmbientCmc(
        unsupportedVport, dwgColor::FOREGROUND, 0u, 0u, {}, {});
    dwgBufferW unsupportedVportBody, unsupportedVportStrings,
        unsupportedVportHandles;
    const bool unsupportedVportEncoded = unsupportedVport.encodeDwg(
        DRW::AC1024, &unsupportedVportBody, &unsupportedVportStrings,
        &unsupportedVportHandles);
    DRW_View unsupportedView;
    unsupportedView.m_ambientColor = 7u;
    DrwObjectEncodeTestAccess::setViewAmbientCmc(
        unsupportedView, dwgColor::FOREGROUND, 0u, 0u, {}, {});
    dwgBufferW unsupportedViewBody, unsupportedViewStrings,
        unsupportedViewHandles;
    const bool unsupportedViewEncoded =
        DrwObjectEncodeTestAccess::encodeView(
            unsupportedView, DRW::AC1024, &unsupportedViewBody,
            &unsupportedViewStrings, &unsupportedViewHandles);
    t.expect(!unsupportedVportEncoded && unsupportedVportBody.data().empty()
                 && unsupportedVportStrings.data().empty()
                 && unsupportedVportHandles.data().empty()
                 && !unsupportedViewEncoded && unsupportedViewBody.data().empty()
                 && unsupportedViewStrings.data().empty()
                 && unsupportedViewHandles.data().empty(),
             "VIEW/VPORT unsupported CMC methods refuse before DWG output");

    DRW_Vport legacyVport;
    legacyVport.ambientColor = 42u;
    dwgBufferW legacyVportBody, legacyVportStrings, legacyVportHandles;
    const bool legacyVportEncoded = legacyVport.encodeDwg(
        DRW::AC1015, &legacyVportBody, &legacyVportStrings,
        &legacyVportHandles);
    DRW_View legacyView;
    legacyView.m_ambientColor = 42u;
    dwgBufferW legacyViewBody, legacyViewStrings, legacyViewHandles;
    const bool legacyViewEncoded = DrwObjectEncodeTestAccess::encodeView(
        legacyView, DRW::AC1015, &legacyViewBody, &legacyViewStrings,
        &legacyViewHandles);
    t.expect(!legacyVportEncoded && legacyVportBody.data().empty()
                 && legacyVportStrings.data().empty()
                 && legacyVportHandles.data().empty()
                 && !legacyViewEncoded && legacyViewBody.data().empty()
                 && legacyViewStrings.data().empty()
                 && legacyViewHandles.data().empty(),
             "legacy DWG refuses unrepresentable VIEW/VPORT ambient color");
}

void testLayerDxfGroup70Flags(TestContext& t) {
    std::vector<DxfLayerFlagRow> expected{{"0", 0, 7}};
    for (const int flags : {1, 2, 4, 7}) {
        const std::string suffix = std::to_string(flags);
        expected.push_back({"FLAG_" + suffix + "_ON", flags, 3});
        expected.push_back({"FLAG_" + suffix + "_OFF", flags, -3});
    }

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const std::string encoding = binary ? "binary" : "ascii";
        const std::string input = makeDxfLayerFlagControl(binary, expected);
        const std::filesystem::path inputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layer-flags-input-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        const std::filesystem::path outputPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-layer-flags-output-" + encoding + "-"
               + std::to_string(nonce) + ".dxf");
        struct Cleanup {
            std::filesystem::path input;
            std::filesystem::path output;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(input, error);
                std::filesystem::remove(output, error);
            }
        } cleanup{inputPath, outputPath};

        std::error_code error;
        std::filesystem::remove(inputPath, error);
        std::filesystem::remove(outputPath, error);
        bool inputWritten = !input.empty();
        if (inputWritten) {
            std::ofstream stream(inputPath, std::ios::binary);
            inputWritten = stream
                && static_cast<bool>(stream.write(
                    input.data(), static_cast<std::streamsize>(input.size())));
        }

        std::vector<DxfLayerFlagWireRow> inputRows;
        bool inputReachedEof = false;
        const bool inputWireMatches = inputWritten
            && readDxfLayerFlagRows(inputPath, binary, inputRows,
                                    inputReachedEof)
            && inputReachedEof
            && matchesLayerFlagWireRows(inputRows, expected);
        t.expect(inputWireMatches,
                 "generated source has one ordered group-70/62 pair per layer");

        FixtureInterface sourceImporter;
        dx_data source;
        const bool imported = inputWritten
            && sourceImporter.fileImport(inputPath.string(), &source, false);
        const bool sourceRowsMatch = imported
            && matchesLayerFlagRows(source.layers, expected);
        const bool sourceSentinel = imported
            && hasLayerFlagSentinelLine(source)
            && source.mBlock != nullptr && source.mBlock->ent.size() == 1;
        t.expect(sourceRowsMatch,
                 "DXF LAYER callback preserves ordered group-70 and signed group-62 values");
        t.expect(sourceSentinel,
                 "generated source entity after LAYER table reaches its sentinel");
        if (!sourceRowsMatch || !sourceSentinel)
            continue;

        FixtureInterface exporter;
        const bool exported = exporter.fileExport(
            outputPath.string(), DRW::AC1032, binary, &source, false);
        std::vector<DxfLayerFlagWireRow> outputRows;
        bool outputReachedEof = false;
        const bool outputWireMatches = exported
            && readDxfLayerFlagRows(outputPath, binary, outputRows,
                                    outputReachedEof)
            && outputReachedEof
            && matchesLayerFlagWireRows(outputRows, expected);
        t.expect(outputWireMatches,
                 "ASCII/binary output emits exact ordered LAYER group-70 flags");

        FixtureInterface outputImporter;
        dx_data reopened;
        const bool outputImported = exported
            && outputImporter.fileImport(outputPath.string(), &reopened, false);
        const bool outputRowsMatch = outputImported
            && matchesLayerFlagRows(reopened.layers, expected);
        const bool outputSentinel = outputImported
            && hasLayerFlagSentinelLine(reopened)
            && reopened.mBlock != nullptr && reopened.mBlock->ent.size() == 1;
        t.expect(outputRowsMatch,
                 "ordinary DXF readback preserves LAYER flags and off-state callbacks");
        t.expect(outputSentinel,
                 "ordinary DXF readback reaches entity after LAYER table");
    }
}

std::string dxfLayerSemanticControl(
    bool binary, int color, int lineweight,
    int trailingLineweight = std::numeric_limits<int>::min()) {
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion("AC1027", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1027")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "TABLES") && string(0, "TABLE")
        && string(2, "LAYER") && string(5, "2") && string(330, "0")
        && string(100, "AcDbSymbolTable") && writer->writeInt16(70, 1)
        && string(0, "LAYER") && string(5, "10") && string(330, "2")
        && string(100, "AcDbSymbolTableRecord")
        && string(100, "AcDbLayerTableRecord")
        && string(2, "LAYER_WITH_BAD_VALUE")
        && writer->writeInt16(70, 0) && writer->writeInt16(62, color)
        && string(6, "CONTINUOUS")
        && writer->writeInt16(370, lineweight);
    if (trailingLineweight != std::numeric_limits<int>::min())
        written = written && writer->writeInt16(370, trailingLineweight);
    written = written && string(0, "ENDTAB") && string(0, "ENDSEC")
        && string(0, "SECTION") && string(2, "ENTITIES");
    for (const char* handle : {"20", "21"}) {
        written = written && string(0, "LINE") && string(5, handle)
            && string(100, "AcDbEntity") && string(8, "LAYER_WITH_BAD_VALUE")
            && string(100, "AcDbLine") && writer->writeDouble(10, 1.0)
            && writer->writeDouble(20, 2.0) && writer->writeDouble(30, 3.0)
            && writer->writeDouble(11, 4.0) && writer->writeDouble(21, 5.0)
            && writer->writeDouble(31, 6.0);
    }
    written = written && string(0, "ENDSEC") && string(0, "EOF");
    return written ? bytes.str() : std::string{};
}

void testLayerDxfReadCompatibility(TestContext& t) {
    struct Case {
        int color;
        int lineweight;
        bool rawLineweight;
        int expectedColor;
        int expectedRawLineweight;
    };
    const std::vector<Case> cases{
        {0, -3, false, 0, 0},
        {256, -3, false, 256, 0},
        {3, -1, false, 3, 0},
        {3, -2, false, 3, 0},
        {3, -4, true, 3, -4},
        {3, 500, true, 3, 500}};
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::filesystem::path destination =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-layer-read-compatibility-"
           + std::to_string(nonce) + ".dxf");
    const std::filesystem::path repairedDestination =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-layer-read-repaired-"
           + std::to_string(nonce) + ".dxf");
    std::error_code cleanupError;

    for (const bool binary : {false, true}) {
        dx_data baselineData;
        DRW_Layer baselineLayer;
        baselineLayer.name = "VALID_BASELINE";
        baselineData.layers.push_back(baselineLayer);
        FixtureInterface baselineExporter;
        const bool baselineWritten = baselineExporter.fileExport(
            destination.string(), DRW::AC1032, binary, &baselineData, false);
        std::ifstream baselineStream(destination, std::ios::binary);
        const std::string baseline(
            (std::istreambuf_iterator<char>(baselineStream)),
            std::istreambuf_iterator<char>());
        t.expect(baselineWritten && !baseline.empty(),
                 "valid layer export establishes read-compatibility baseline");

        for (std::size_t index = 0; index < cases.size(); ++index) {
            const Case& control = cases[index];
            const std::string input = dxfLayerSemanticControl(
                binary, control.color, control.lineweight);
            FixtureInterface importer;
            dx_data imported;
            const bool read = !input.empty()
                && importTemporaryDxf(
                    ("layer-semantic-" + std::to_string(nonce) + "-"
                     + (binary ? "binary-" : "ascii-")
                     + std::to_string(index)).c_str(),
                    input, importer, imported);
            const DRW_OperationDiagnostic& diagnostic =
                imported.dxfReadOutcome.diagnostic;
            const DRW_Layer* layer = imported.layers.empty()
                ? nullptr : &imported.layers.front();
            t.expect(read && imported.dxfReadOutcome.operationSucceeded
                         && layer != nullptr && layer->color == control.expectedColor
                         && layer->lWeight == DRW_LW_Conv::dxfInt2lineWidth(
                             control.lineweight)
                         && layer->hasInvalidDxfLineweightValue()
                             == control.rawLineweight
                         && (!control.rawLineweight
                             || layer->invalidDxfLineweightValue()
                                 == control.expectedRawLineweight),
                     "ASCII/binary LAYER compatibility read preserves semantic source value");
            t.expect(imported.dxfReadOutcome.diagnosticAvailable
                         && !diagnostic.failed()
                         && diagnostic.secondary.size() == 1
                         && diagnostic.secondary.front().code
                             == "dxf-layer-value-preserved"
                         && diagnostic.secondary.front().hasHandle
                         && diagnostic.secondary.front().handle == 0x10u,
                     "preserved malformed LAYER value carries bounded non-fatal diagnostic");
            const std::size_t lineCount = imported.mBlock == nullptr ? 0
                : imported.mBlock->ent.size();
            t.expect(lineCount == 2,
                     "malformed LAYER semantics do not block following entities");

            FixtureInterface rejectingExporter;
            const bool rejected = read && !rejectingExporter.fileExport(
                destination.string(), DRW::AC1032, binary, &imported, false);
            std::ifstream afterStream(destination, std::ios::binary);
            const std::string after(
                (std::istreambuf_iterator<char>(afterStream)),
                std::istreambuf_iterator<char>());
            t.expect(rejected && after == baseline,
                     "strict LAYER writer rejects preserved malformed value atomically");

            if (layer == nullptr)
                continue;
            DRW_Layer repaired = *layer;
            if (control.rawLineweight) {
                t.expect(!repaired.repairDxfLineweight(
                             DRW_LW_Conv::widthByLayer)
                             && repaired.hasInvalidDxfLineweightValue()
                             && repaired.repairDxfLineweight(
                                 DRW_LW_Conv::width01)
                             && !repaired.hasInvalidDxfLineweightValue(),
                         "out-of-range lineweight requires a legal explicit repair");
                DRW_Layer unrepaired = *layer;
                dwgBufferW dwgBody;
                t.expect(!unrepaired.encodeDwg(DRW::AC1027, &dwgBody)
                             && dwgBody.data().empty(),
                         "unrepaired raw-invalid lineweight refuses DWG encoding");
            } else if (repaired.color == 0
                       || repaired.color == DRW::ColorByLayer) {
                repaired.color = 3;
            } else if (repaired.lWeight == DRW_LW_Conv::widthByLayer
                       || repaired.lWeight == DRW_LW_Conv::widthByBlock) {
                repaired.lWeight = DRW_LW_Conv::widthDefault;
            }
            dx_data repairedData;
            repairedData.layers.push_back(repaired);
            FixtureInterface repairedExporter;
            t.expect(repairedExporter.fileExport(
                         repairedDestination.string(), DRW::AC1032, binary,
                         &repairedData, false),
                     "explicitly repaired LAYER semantics become writable");
        }

        const std::string repeatedInput = dxfLayerSemanticControl(
            binary, 3, -4, -3);
        FixtureInterface repeatedImporter;
        dx_data repeatedData;
        const bool repeatedRead = !repeatedInput.empty()
            && importTemporaryDxf(
                ("layer-semantic-last-value-" + std::to_string(nonce) + "-"
                 + (binary ? "binary" : "ascii")).c_str(),
                repeatedInput, repeatedImporter, repeatedData);
        t.expect(repeatedRead && repeatedData.layers.size() == 1
                     && !repeatedData.layers.front()
                         .hasInvalidDxfLineweightValue()
                     && repeatedData.layers.front().lWeight
                         == DRW_LW_Conv::widthDefault
                     && repeatedData.dxfReadOutcome.diagnostic.secondary.empty(),
                 "last valid repeated group 370 clears the raw-invalid warning marker");
    }

    std::filesystem::remove(destination, cleanupError);
    std::filesystem::remove(repairedDestination, cleanupError);
}

void testDynamicTableCapacityMatrix(TestContext& t) {
    class CapacityMatrixInterface final : public dx_iface {
    public:
        void writeVports() override {
            ++vportCalls;
            DRW_Vport first;
            first.name = "CAPACITY_VPORT_A";
            results.push_back(dxfW->writeVport(&first));
            DRW_Vport second;
            second.name = "CAPACITY_VPORT_B";
            results.push_back(dxfW->writeVport(&second));
        }

        void writeLTypes() override {
            ++lineTypeCalls;
            DRW_LType duplicate;
            duplicate.name = "BYBLOCK";
            results.push_back(dxfW->writeLineType(&duplicate));
            DRW_LType custom;
            custom.name = "CAPACITY_LTYPE";
            results.push_back(dxfW->writeLineType(&custom));
        }

        void writeLayers() override {
            ++layerCalls;
            DRW_Layer zero;
            zero.name = "0";
            results.push_back(dxfW->writeLayer(&zero));
            DRW_Layer custom;
            custom.name = "CAPACITY_LAYER";
            results.push_back(dxfW->writeLayer(&custom));
        }

        void writeTextstyles() override {
            ++styleCalls;
            DRW_Textstyle standard;
            standard.name = "Standard";
            results.push_back(dxfW->writeTextstyle(&standard));
            DRW_Textstyle custom;
            custom.name = "CAPACITY_STYLE";
            results.push_back(dxfW->writeTextstyle(&custom));
        }

        void writeViews() override {
            ++viewCalls;
            DRW_View first;
            first.name = "CAPACITY_VIEW_A";
            results.push_back(dxfW->writeView(&first));
            DRW_View second;
            second.name = "CAPACITY_VIEW_B";
            results.push_back(dxfW->writeView(&second));
        }

        void writeUCSs() override {
            ++ucsCalls;
            DRW_UCS first;
            first.name = "CAPACITY_UCS_A";
            results.push_back(dxfW->writeUCS(&first));
            DRW_UCS second;
            second.name = "CAPACITY_UCS_B";
            results.push_back(dxfW->writeUCS(&second));
        }

        void writeAppId() override {
            ++appIdCalls;
            DRW_AppId duplicate;
            duplicate.name = "ACAD";
            results.push_back(dxfW->writeAppId(&duplicate));
            DRW_AppId custom;
            custom.name = "CAPACITY_APPID";
            results.push_back(dxfW->writeAppId(&custom));
        }

        void writeDimstyles() override {
            ++dimStyleCalls;
            DRW_Dimstyle standard;
            standard.name = "Standard";
            results.push_back(dxfW->writeDimstyle(&standard));
            DRW_Dimstyle custom;
            custom.name = "CAPACITY_DIMSTYLE";
            results.push_back(dxfW->writeDimstyle(&custom));
        }

        int vportCalls {0};
        int lineTypeCalls {0};
        int layerCalls {0};
        int styleCalls {0};
        int viewCalls {0};
        int ucsCalls {0};
        int appIdCalls {0};
        int dimStyleCalls {0};
        std::vector<bool> results;
    };

    struct Profile {
        const char* name;
        DRW::Version version;
        bool binary;
        bool legacyNames;
    };
    const std::array<Profile, 4> profiles{{
        {"R12 ASCII", DRW::AC1009, false, true},
        {"R12 binary", DRW::AC1009, true, true},
        {"AC1021 ASCII", DRW::AC1021, false, false},
        {"AC1021 binary", DRW::AC1021, true, false}
    }};
    for (const Profile& profile : profiles) {
        CapacityMatrixInterface interface_;
        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const std::filesystem::path path =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-table-capacity-matrix-"
               + std::to_string(nonce) + "-" + profile.name + ".dxf");
        std::error_code error;
        std::filesystem::remove(path, error);
        dx_data data;
        const bool exported = interface_.fileExport(
            path.string(), profile.version, profile.binary, &data, false);
        const std::string callbackLabel = std::string(profile.name)
            + " callbacks run once and all submitted rows are accepted";
        t.expect(exported
                     && interface_.vportCalls == 1
                     && interface_.lineTypeCalls == 1
                     && interface_.layerCalls == 1
                     && interface_.styleCalls == 1
                     && interface_.viewCalls == 1
                     && interface_.ucsCalls == 1
                     && interface_.appIdCalls == 1
                     && interface_.dimStyleCalls == 1
                     && std::all_of(interface_.results.cbegin(),
                                    interface_.results.cend(),
                                    [](bool result) { return result; }),
                 callbackLabel.c_str());

        const auto expectCapacity = [&](const std::string& table,
                                        const std::vector<std::string>& kinds,
                                        const std::vector<std::string>& names) {
            DxfTableSnapshot snapshot;
            const bool read = exported && readDxfTableSnapshot(
                path, profile.binary, table, snapshot,
                profile.binary && profile.legacyNames);
            const std::string label = std::string(profile.name) + " " + table
                + " group70 equals the emitted row count and names";
            t.expect(read && snapshot.ended
                         && snapshot.declaredCapacity
                                == static_cast<int>(names.size())
                         && snapshot.rowKinds == kinds
                         && snapshot.rowNames == names,
                     label.c_str());
        };

        const std::vector<std::string> mandatoryLineTypes =
            profile.legacyNames
                ? std::vector<std::string>{"BYBLOCK", "BYLAYER", "CONTINUOUS",
                                           "CAPACITY_LTYPE"}
                : std::vector<std::string>{"ByBlock", "ByLayer", "Continuous",
                                           "CAPACITY_LTYPE"};
        const std::string standardName = profile.legacyNames
            ? "STANDARD" : "Standard";
        expectCapacity("VPORT", {"VPORT", "VPORT", "VPORT"},
                       {"CAPACITY_VPORT_A", "CAPACITY_VPORT_B", "*ACTIVE"});
        expectCapacity("LTYPE",
                       {"LTYPE", "LTYPE", "LTYPE", "LTYPE"},
                       mandatoryLineTypes);
        expectCapacity("LAYER", {"LAYER", "LAYER"},
                       {"0", "CAPACITY_LAYER"});
        expectCapacity("STYLE", {"STYLE", "STYLE"},
                       {standardName, "CAPACITY_STYLE"});
        expectCapacity("VIEW", {"VIEW", "VIEW"},
                       {"CAPACITY_VIEW_A", "CAPACITY_VIEW_B"});
        expectCapacity("UCS", {"UCS", "UCS"},
                       {"CAPACITY_UCS_A", "CAPACITY_UCS_B"});
        expectCapacity("APPID", {"APPID", "APPID"},
                       {"ACAD", "CAPACITY_APPID"});
        expectCapacity("DIMSTYLE", {"DIMSTYLE", "DIMSTYLE"},
                       {standardName, "CAPACITY_DIMSTYLE"});
        if (!profile.legacyNames) {
            expectCapacity("BLOCK_RECORD",
                           {"BLOCK_RECORD", "BLOCK_RECORD"},
                           {"*Model_Space", "*Paper_Space"});
        }
        std::filesystem::remove(path, error);
    }
}

void testDynamicTableCapacityRollback(TestContext& t) {
    class CapacityRetryInterface final : public dx_iface {
    public:
        void writeLayers() override {
            ++layerCalls;
            DRW_Layer accepted;
            accepted.name = "CAPACITY_RETRY_LAYER";
            results.push_back(dxfW->writeLayer(&accepted));
            if (failLate) {
                DRW_Layer rejected;
                rejected.name = "CAPACITY_REJECTED_LAYER";
                rejected.color = DRW::ColorByLayer + 1;
                results.push_back(dxfW->writeLayer(&rejected));
            }
        }

        bool failLate {true};
        int layerCalls {0};
        std::vector<bool> results;
    } interface_;

    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::filesystem::path path =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-capacity-retry-" + std::to_string(nonce)
           + ".dxf");
    const std::filesystem::path baselinePath =
        std::filesystem::temp_directory_path()
        / ("libdxfrw-table-capacity-baseline-" + std::to_string(nonce)
           + ".dxf");
    const std::string sentinel = "existing destination sentinel\n";
    {
        std::ofstream destination(path, std::ios::binary);
        destination << sentinel;
    }

    dx_data data;
    interface_.cData = &data;
    const std::string outputName = path.string();
    dxfRW writer(outputName.c_str());
    interface_.dxfW = &writer;
    const bool failed = !writer.write(&interface_, DRW::AC1021, false);
    std::ifstream afterFailure(path, std::ios::binary);
    const std::string failureBytes{
        std::istreambuf_iterator<char>(afterFailure),
        std::istreambuf_iterator<char>()};
    t.expect(failed && interface_.layerCalls == 1
                 && interface_.results == std::vector<bool>{true, false}
                 && failureBytes == sentinel,
             "late table-row failure rolls back staged output and preserves destination");

    interface_.failLate = false;
    interface_.results.clear();
    const bool retried = writer.write(&interface_, DRW::AC1021, false);
    DxfTableSnapshot retriedLayers;
    const bool retriedSnapshot = retried
        && readDxfTableSnapshot(path, false, "LAYER", retriedLayers);

    dx_data baselineData;
    CapacityRetryInterface baselineInterface;
    baselineInterface.failLate = false;
    baselineInterface.cData = &baselineData;
    const std::string baselineName = baselinePath.string();
    dxfRW baselineWriter(baselineName.c_str());
    baselineInterface.dxfW = &baselineWriter;
    const bool baselineWritten = baselineWriter.write(
        &baselineInterface, DRW::AC1021, false);
    DxfTableSnapshot baselineLayers;
    const bool baselineSnapshot = baselineWritten
        && readDxfTableSnapshot(
            baselinePath, false, "LAYER", baselineLayers);
    t.expect(retriedSnapshot && baselineSnapshot
                 && interface_.layerCalls == 2
                 && interface_.results == std::vector<bool>{true}
                 && retriedLayers.ended
                 && retriedLayers.declaredCapacity == 2
                 && retriedLayers.rowNames == std::vector<std::string>{
                     "CAPACITY_RETRY_LAYER", "0"}
                 && retriedLayers.rowHandles == baselineLayers.rowHandles,
             "same-writer retry resets table counts and handle allocation after rollback");
    std::error_code error;
    std::filesystem::remove(path, error);
    std::filesystem::remove(baselinePath, error);
}

std::string headerOrderBytes(
    bool binary, const std::vector<std::pair<int, std::string>>& fields,
    const std::string& text = "", const std::string& version = "AC1018") {
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion(version, true);
    writer->writeString(0, "SECTION");
    writer->writeString(2, "HEADER");
    for (const auto& field : fields) {
        if (field.first == 70)
            writer->writeInt16(field.first, std::stoi(field.second));
        else
            writer->writeString(field.first, field.second);
    }
    writer->writeString(0, "ENDSEC");
    if (!text.empty()) {
        writer->writeString(0, "SECTION");
        writer->writeString(2, "ENTITIES");
        writer->writeString(0, "TEXT");
        writer->writeString(5, "A0");
        writer->writeString(8, "0");
        writer->writeDouble(10, 1.0);
        writer->writeDouble(20, 2.0);
        writer->writeDouble(30, 3.0);
        writer->writeDouble(40, 2.5);
        writer->writeString(1, text);
        writer->writeString(0, "LINE");
        writer->writeString(5, "A1");
        writer->writeString(8, "0");
        writer->writeDouble(10, 4.0);
        writer->writeDouble(20, 5.0);
        writer->writeDouble(30, 6.0);
        writer->writeDouble(11, 7.0);
        writer->writeDouble(21, 8.0);
        writer->writeDouble(31, 9.0);
        writer->writeString(0, "ENDSEC");
    }
    writer->writeString(0, "EOF");
    return bytes.str();
}
}
