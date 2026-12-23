namespace {
void testMaterialAc1024TypedProfile(TestContext& t) {
    using material_dwg_test::CodecProbe;
    using material_dwg_test::Frame;
    using material_dwg_test::Options;

    Frame completeFrame;
    const bool built = material_dwg_test::makeFrame(Options{}, completeFrame);
    t.expect(built, "generated AC1024 MATERIAL frame builds from scratch");
    if (!built)
        return;

    CodecProbe parsed;
    const bool read = material_dwg_test::parse(completeFrame, parsed);
    t.expect(read && parsed.hasCompleteDwgSemanticFields()
                 && parsed.hasDwgRawData()
                 && parsed.dwgRawDataVersion() == DRW::AC1024
                 && parsed.handle == 0x97u && parsed.parentHandle == 0x72u
                 && parsed.reactorHandles == std::vector<std::uint32_t>{0x72u}
                 && parsed.xDictHandle == 0x110u,
             "complete AC1024 MATERIAL decodes typed fields and bounded common handles");
    if (read) {
        t.expect(parsed.m_name == "ByBlock"
                     && parsed.m_description == "generated AC1024 MATERIAL"
                     && parsed.m_ambientColorMethod == 1u
                     && parsed.m_ambientColorValue == 0x81234567u
                     && parsed.m_ambientColorFactor == 0.625
                     && parsed.m_diffuseColorValue == 0x89ABCDEFu
                     && parsed.m_specularColorValue == 0xFEDCBA98u
                     && parsed.m_diffuseMapFileName == "diffuse-map.png"
                     && parsed.m_specularMapFileName == "specular-map.png"
                     && parsed.m_refractionMapFileName == "refraction-map.png"
                     && parsed.m_specularGlossFactor == 0.6875
                     && parsed.m_opacityPercent == 0.9375
                     && parsed.m_refractionIndex == 1.375
                     && parsed.m_translucence == 0.1875
                     && parsed.m_reflectivity == 0.3125
                     && parsed.m_illuminationModel == 3
                     && parsed.m_channelFlags == 5
                     && parsed.m_diffuseMapTransform[0] == 0.25
                     && parsed.m_diffuseMapTransform[15] == 15.25
                     && parsed.m_refractionMapTransform[7] == 167.25,
                 "complete MATERIAL body preserves distinctive colors, maps, transforms, and scalar fields");
    }

    for (int map = 0; map < 6; ++map) {
        Frame proceduralFrame;
        const bool proceduralBuilt = material_dwg_test::makeFrame(
            Options{map, 16u}, proceduralFrame);
        CodecProbe procedural;
        const bool proceduralRead = proceduralBuilt
            && material_dwg_test::parse(proceduralFrame, procedural);
        t.expect(proceduralRead
                     && !procedural.hasCompleteDwgSemanticFields()
                     && procedural.hasDwgRawData()
                     && procedural.dwgRawDataVersion() == DRW::AC1024
                     && !procedural.m_hasAmbientColorMethod
                     && procedural.m_ambientColorMethod == 0u,
                 "procedural MATERIAL map remains opaque without publishing partial typed fields: map "
                     + std::to_string(map));
    }

    for (const unsigned transformCount : {1u, 8u}) {
        Frame truncatedFrame;
        const bool truncatedBuilt = material_dwg_test::makeFrame(
            Options{-1, transformCount}, truncatedFrame);
        CodecProbe truncated;
        const bool truncatedRead = truncatedBuilt
            && material_dwg_test::parse(truncatedFrame, truncated);
        t.expect(truncatedRead
                     && !truncated.hasCompleteDwgSemanticFields()
                     && truncated.hasDwgRawData()
                     && !truncated.m_hasDiffuseMapTransform
                     && !truncated.m_hasAmbientColorMethod,
                 "truncated MATERIAL matrix remains opaque and does not publish partial typed state: count "
                     + std::to_string(transformCount));
        if (!completeFrame.bytes.empty()) {
            CodecProbe retry;
            t.expect(material_dwg_test::parse(completeFrame, retry)
                         && retry.hasCompleteDwgSemanticFields()
                         && retry.m_diffuseMapFileName == "diffuse-map.png",
                     "complete MATERIAL input succeeds after an opaque/truncated parse attempt");
        }
    }
}

void setCommonLinks(DRW_TableEntry& object, std::uint32_t parent,
                    std::uint32_t reactor, std::uint32_t xdict) {
    object.parentHandle = parent;
    object.reactorHandles = {reactor};
    object.xDictHandle = xdict;
    object.setDwgCommonObjectState(1, 1, false);
}

dwgHandle handle(std::uint32_t reference) {
    dwgHandle value;
    value.ref = reference;
    return value;
}

class TableDwgCodecProbe final : public DRW_Table {
public:
    using DRW_Table::parseCode;
    using DRW_Table::parseDwg;

    void setDeclaredReactorCount(std::int32_t count) {
        numReactors = count;
    }

    void setRawLinetypeFlags(std::uint8_t flags) {
        ltFlags = flags;
    }

    std::uint8_t rawLinetypeFlags() const { return ltFlags; }

    std::array<std::uint8_t, 7> rawCommonWriteFlags() const {
        return {{plotFlags, ltFlags, materialFlag, shadowFlag,
                 hasFullVisualStyle, hasFaceVisualStyle,
                 hasEdgeVisualStyle}};
    }

    void restoreCommonWriteFlags(
            const std::array<std::uint8_t, 7>& flags) {
        plotFlags = flags[0];
        ltFlags = flags[1];
        materialFlag = flags[2];
        shadowFlag = flags[3];
        hasFullVisualStyle = flags[4];
        hasFaceVisualStyle = flags[5];
        hasEdgeVisualStyle = flags[6];
    }

    void addStaleAppIdWriterRef() {
        dwgEedAppIdWriteRefs.push_back(PendingHandleRef{});
    }

    void addStaleLayerWriterRef() {
        dwgEedLayerWriteRefs.push_back(PendingHandleRef{});
    }

    void setRawAcDbColorHandleState(bool present, std::uint32_t handle) {
        setDwgAcDbColorHandle(present, handle);
    }

    std::int16_t encodedObjectType() const { return oType; }
    std::uint32_t encodedObjectSize() const { return objSize; }

    bool encodeAsTableClass(DRW::Version version, dwgBufferW& body,
                            dwgBufferW& handles,
                            std::uint16_t classNumber = 562u) {
        oType = static_cast<std::int16_t>(classNumber);
        return encodeDwg(version, &body, 0u, nullptr, &handles);
    }

    bool encodeCommonForVector(DRW::Version version, dwgBufferW& body,
                               dwgBufferW& handles,
                               std::uint16_t vectorType = 506) {
        // 506 is the TABLE dynamic entity type observed in the local AC1021
        // trace. A placeholder may be supplied when testing a direct parser
        // path that intentionally does not exercise class/type dispatch.
        oType = vectorType;
        return encodeDwgCommon(version, &body)
            && encodeDwgEntHandle(version, &handles);
    }
};

class TableContentObjectCodecProbe final : public DRW_TableContentObject {
public:
    using DRW_TableContentObject::parseDwg;
    using DRW_TableContentObject::encodeDwg;
};

class TableGeometryCodecProbe final : public DRW_TableGeometry {
public:
    using DRW_TableGeometry::parseDwg;
};

class CommonEntityHandleCodecProbe final : public DRW_Line {
public:
    bool encodeCommonData(DRW::Version version, dwgBufferW& output) {
        return encodeDwgCommon(version, &output);
    }

    void addStaleCommonEedWriterRef(bool appIdReference) {
        auto& refs = appIdReference ? dwgEedAppIdWriteRefs
                                    : dwgEedLayerWriteRefs;
        refs.push_back(PendingHandleRef{});
    }

    bool parseCommonHandles(DRW::Version version, dwgBuffer& input,
                            std::uint64_t handleEndBit) {
        return parseDwgEntHandle(version, &input, false, handleEndBit);
    }

    bool encodeCommonHandles(DRW::Version version, dwgBufferW& output) {
        return encodeDwgEntHandle(version, &output);
    }

    void setCommonHandleState(std::uint32_t objectHandle,
                              std::uint32_t layerHandle,
                              std::uint8_t materialPresence,
                              std::uint32_t materialHandle,
                              std::uint8_t plotStylePresence,
                              std::uint32_t plotStyleHandle) {
        handle = objectHandle;
        parentHandle = DRW::NoHandle;
        material = materialHandle;
        plotStyle = static_cast<int>(plotStyleHandle);
        setDwgLayerHandle(layerHandle);
        ownerHandle = false;
        numReactors = 0;
        xDictFlag = 0; // one null XDictionary handle precedes the layer
        xDictHandle = 0;
        hasAcDbColorH = false;
        ltFlags = 0;
        materialFlag = materialPresence;
        shadowFlag = 0;
        plotFlags = plotStylePresence;
    }

    void setVisualStyleHandleState(bool fullPresent, std::uint32_t fullHandle,
                                   bool facePresent, std::uint32_t faceHandle,
                                   bool edgePresent, std::uint32_t edgeHandle) {
        hasFullVisualStyle = fullPresent ? 1u : 0u;
        hasFaceVisualStyle = facePresent ? 1u : 0u;
        hasEdgeVisualStyle = edgePresent ? 1u : 0u;
        fullVisualStyleHandle = fullHandle;
        faceVisualStyleHandle = faceHandle;
        edgeVisualStyleHandle = edgeHandle;
    }
};

std::uint64_t cursorBit(const dwgBuffer& buffer);

void putLiteralCommonEntityHandle(dwgBufferW& output, std::uint8_t code,
                                  std::uint32_t reference) {
    std::uint8_t size = 0;
    for (std::uint32_t value = reference; value != 0; value >>= 8)
        ++size;
    output.putRawChar8(static_cast<std::uint8_t>((code << 4) | size));
    for (int shift = (static_cast<int>(size) - 1) * 8; shift >= 0; shift -= 8)
        output.putRawChar8(static_cast<std::uint8_t>(reference >> shift));
}

struct CommonEntityHandleCase {
    std::uint8_t materialPresence;
    std::uint32_t materialHandle;
    std::uint8_t plotStylePresence;
    std::uint32_t plotStyleHandle;
};

bool makeLiteralCommonEntityHandleVector(const CommonEntityHandleCase& item,
                                        dwgBufferW& output,
                                        std::uint64_t& handleEndBit) {
    constexpr std::uint32_t layerHandle = 0x1234u;
    constexpr std::uint32_t sentinelHandle = 0xD00Du;
    putLiteralCommonEntityHandle(output, 3, 0); // null XDictionary handle
    putLiteralCommonEntityHandle(output, 5, layerHandle);
    if (item.materialPresence == 3)
        putLiteralCommonEntityHandle(output, 5, item.materialHandle);
    if (item.plotStylePresence == 3)
        putLiteralCommonEntityHandle(output, 5, item.plotStyleHandle);
    handleEndBit = output.bitCount();
    putLiteralCommonEntityHandle(output, 5, sentinelHandle);
    return output.isGood();
}

void testCommonEntityMaterialPlotStyleHandleVectors(TestContext& t) {
    constexpr std::uint32_t objectHandle = 0x1000u;
    constexpr std::uint32_t layerHandle = 0x1234u;
    constexpr std::uint32_t sentinelHandle = 0xD00Du;
    const std::array<CommonEntityHandleCase, 4> cases{{
        {3, 0x4567u, 3, 0x89ABu}, // distinct material then plotstyle refs
        {3, 0x4567u, 0, DRW::DefaultPlotStyle}, // material only
        {0, DRW::MaterialByLayer, 3, 0x89ABu}, // plotstyle only
        {0, DRW::MaterialByLayer, 0, DRW::DefaultPlotStyle}}}; // defaults

    for (const CommonEntityHandleCase& item : cases) {
        dwgBufferW literal;
        std::uint64_t handleEndBit = 0;
        const bool built = makeLiteralCommonEntityHandleVector(
            item, literal, handleEndBit);
        t.expect(built, "AC1021 literal common-entity handle vector builds");
        if (!built)
            continue;

        CommonEntityHandleCodecProbe parsed;
        parsed.setCommonHandleState(objectHandle, layerHandle,
                                    item.materialPresence, 0xFFFFu,
                                    item.plotStylePresence, 0xEEEEu);
        dwgBuffer input(literal.data().data(), literal.data().size());
        const bool read = parsed.parseCommonHandles(DRW::AC1021, input,
                                                     handleEndBit);
        const std::uint32_t expectedMaterial = item.materialPresence == 3
            ? item.materialHandle : DRW::MaterialByLayer;
        const int expectedPlotStyle = item.plotStylePresence == 3
            ? static_cast<int>(item.plotStyleHandle) : DRW::DefaultPlotStyle;
        t.expect(read && parsed.material == expectedMaterial
                     && parsed.plotStyle == expectedPlotStyle
                     && parsed.dwgLayerHandle() == layerHandle
                     && cursorBit(input) == handleEndBit,
                 "AC1021 material and plotstyle references map to the documented fields and boundary");
        if (read) {
            const dwgHandle sentinel = input.getHandle();
            t.expect(input.isGood() && sentinel.code == 5
                         && sentinel.ref == sentinelHandle
                         && cursorBit(input) == literal.bitCount(),
                     "AC1021 common-entity handle parser leaves the next-handle sentinel untouched");
        }

        CommonEntityHandleCodecProbe encoded;
        encoded.setCommonHandleState(objectHandle, layerHandle,
                                     item.materialPresence, item.materialHandle,
                                     item.plotStylePresence, item.plotStyleHandle);
        dwgBufferW actual;
        dwgBufferW expected;
        putLiteralCommonEntityHandle(expected, 3, 0);
        putLiteralCommonEntityHandle(expected, 5, layerHandle);
        if (item.materialPresence == 3)
            putLiteralCommonEntityHandle(expected, 5, item.materialHandle);
        if (item.plotStylePresence == 3)
            putLiteralCommonEntityHandle(expected, 5, item.plotStyleHandle);
        const bool wrote = encoded.encodeCommonHandles(DRW::AC1021, actual);
        t.expect(wrote && actual.isGood() && expected.isGood()
                     && actual.bitCount() == expected.bitCount()
                     && actual.data() == expected.data(),
                 "AC1021 common-entity encoder emits literal material-before-plotstyle order");
    }
}

void testR2010CommonEntityVisualStyleHandleVector(TestContext& t) {
    constexpr std::uint32_t objectHandle = 0x1000u;
    constexpr std::uint32_t layerHandle = 0x1234u;
    constexpr std::uint32_t materialHandle = 0x4567u;
    constexpr std::uint32_t plotStyleHandle = 0x89ABu;
    constexpr std::uint32_t fullStyleHandle = 0x2222u;
    constexpr std::uint32_t faceStyleHandle = 0x3333u;
    constexpr std::uint32_t edgeStyleHandle = 0x4444u;
    constexpr std::uint32_t sentinelHandle = 0xD00Du;

    dwgBufferW literal;
    putLiteralCommonEntityHandle(literal, 3, 0); // null XDictionary handle
    putLiteralCommonEntityHandle(literal, 5, layerHandle);
    putLiteralCommonEntityHandle(literal, 5, materialHandle);
    putLiteralCommonEntityHandle(literal, 5, plotStyleHandle);
    putLiteralCommonEntityHandle(literal, 5, fullStyleHandle);
    putLiteralCommonEntityHandle(literal, 5, faceStyleHandle);
    putLiteralCommonEntityHandle(literal, 5, edgeStyleHandle);
    const std::uint64_t handleEndBit = literal.bitCount();
    putLiteralCommonEntityHandle(literal, 5, sentinelHandle);

    CommonEntityHandleCodecProbe parsed;
    parsed.setCommonHandleState(objectHandle, layerHandle, 3, 0xFFFFu,
                                3, 0xEEEEu);
    parsed.setVisualStyleHandleState(true, 0xAAA1u, true, 0xBBB2u,
                                     true, 0xCCC3u);
    dwgBuffer input(literal.data().data(), literal.data().size());
    const bool read = parsed.parseCommonHandles(DRW::AC1024, input,
                                                 handleEndBit);
    t.expect(read && parsed.material == materialHandle
                 && parsed.plotStyle == static_cast<int>(plotStyleHandle)
                 && parsed.fullVisualStyleHandle == fullStyleHandle
                 && parsed.faceVisualStyleHandle == faceStyleHandle
                 && parsed.edgeVisualStyleHandle == edgeStyleHandle
                 && parsed.dwgLayerHandle() == layerHandle
                 && cursorBit(input) == handleEndBit,
             "AC1024 common-entity parser preserves material/plotstyle/visual-style order and boundary");
    if (read) {
        const dwgHandle sentinel = input.getHandle();
        t.expect(input.isGood() && sentinel.code == 5
                     && sentinel.ref == sentinelHandle
                     && cursorBit(input) == literal.bitCount(),
                 "AC1024 visual-style tail parser leaves the following handle sentinel untouched");
    }

    CommonEntityHandleCodecProbe encoded;
    encoded.setCommonHandleState(objectHandle, layerHandle, 3,
                                 materialHandle, 3, plotStyleHandle);
    encoded.setVisualStyleHandleState(true, fullStyleHandle,
                                      true, faceStyleHandle,
                                      true, edgeStyleHandle);
    dwgBufferW actual;
    dwgBufferW expected;
    putLiteralCommonEntityHandle(expected, 3, 0);
    putLiteralCommonEntityHandle(expected, 5, layerHandle);
    putLiteralCommonEntityHandle(expected, 5, materialHandle);
    putLiteralCommonEntityHandle(expected, 5, plotStyleHandle);
    putLiteralCommonEntityHandle(expected, 5, fullStyleHandle);
    putLiteralCommonEntityHandle(expected, 5, faceStyleHandle);
    putLiteralCommonEntityHandle(expected, 5, edgeStyleHandle);
    const bool wrote = encoded.encodeCommonHandles(DRW::AC1024, actual);
    t.expect(wrote && actual.isGood() && expected.isGood()
                 && actual.bitCount() == expected.bitCount()
                 && actual.data() == expected.data(),
             "AC1024 common-entity writer matches literal visual-style tail order");
}

struct R2007TableFrame {
    std::vector<std::uint8_t> bytes;
    std::uint64_t cellPrefixEndBit {0};
    std::uint64_t cellOverrideStartBit {0};
    std::uint64_t cellOverridePrefixEndBit {0};
    std::uint64_t tableDataEndBit {0};
};

struct TablePlacement {
    std::uint8_t scaleMode {3};
    DRW_Coord insertion {4.0, 5.0, 0.0};
    DRW_Coord scale {1.0, 1.0, 1.0};
    double rotation {0.0};
    DRW_Coord extrusion {0.0, 0.0, 1.0};
};

constexpr std::int32_t kTablePlacementTailSentinel = 0x53A17C2D;

bool putTablePlacement(dwgBufferW& body, const TablePlacement& placement) {
    if (placement.scaleMode > 3u)
        return false;
    body.put3BitDouble(placement.insertion);
    body.put2Bits(placement.scaleMode);
    switch (placement.scaleMode) {
    case 0:
        body.putRawDouble(placement.scale.x);
        body.putDefaultDouble(placement.scale.x, placement.scale.y);
        body.putDefaultDouble(placement.scale.x, placement.scale.z);
        break;
    case 1:
        if (placement.scale.x != 1.0)
            return false;
        body.putDefaultDouble(1.0, placement.scale.y);
        body.putDefaultDouble(1.0, placement.scale.z);
        break;
    case 2:
        if (placement.scale.x != placement.scale.y
            || placement.scale.y != placement.scale.z)
            return false;
        body.putRawDouble(placement.scale.x);
        break;
    case 3:
        if (placement.scale.x != 1.0 || placement.scale.y != 1.0
            || placement.scale.z != 1.0)
            return false;
        break;
    default:
        return false;
    }
    body.putBitDouble(placement.rotation);
    body.putExtrusion(placement.extrusion, false);
    return body.isGood();
}

bool makeR2007TableFrame(std::uint16_t cellType, R2007TableFrame& frame,
                         const TablePlacement& placement = TablePlacement{},
                         std::uint32_t cellOverrideFlags = 0u,
                         std::uint32_t tableOverrideFlags = 0u,
                         DRW::Version version = DRW::AC1021,
                         std::uint8_t cellEdgeFlags = 0u,
                         std::uint8_t virtualEdgeFlags = 0u,
                         std::uint16_t topVisibility = 1u,
                         std::uint8_t tableRowTextStyleHandleCode =
                             DRW::DwgHardPointer,
                         std::uint32_t borderColorOverrideFlags = 0u,
                         std::uint32_t borderLineweightOverrideFlags = 0u,
                         std::uint32_t borderVisibilityOverrideFlags = 0u,
                         std::uint16_t cellAlignmentValue = 5u,
                         bool cellAlignmentBitShort = false,
                         bool cellIsMerged = false,
                         std::int32_t mergedWidth = 1,
                         std::int32_t mergedHeight = 1,
                         std::uint16_t tableValueFlag = 0u,
                         std::uint32_t cellValueHandle = 0u,
                         std::uint8_t cellValueHandleRole = DRW::DwgHardPointer,
                         std::uint32_t cellTextStyleOverrideHandle = 0u,
                         std::uint32_t cellAttributeHandle = 0u,
                         std::uint8_t cellAttributeHandleRole =
                             DRW::DwgSoftPointer,
                         std::uint8_t blockRecordHandleRole =
                             DRW::DwgHardPointer,
                         std::uint8_t tableStyleHandleRole =
                             DRW::DwgHardPointer,
                         bool oversizedCellString = false) {
    constexpr std::uint32_t ac1018CellOverrideFlags = 0x0003FFE0u;
    const bool knownCellOverrideProfile = cellOverrideFlags == 0u
        || (version == DRW::AC1018 && cellOverrideFlags != 0u
            && (cellOverrideFlags & ~ac1018CellOverrideFlags) == 0u)
        || (version == DRW::AC1018
            && (cellOverrideFlags == 0x00040000u
                || cellOverrideFlags == 0x00040020u))
        || (version == DRW::AC1021
            && (cellOverrideFlags == 0x00000001u
                || cellOverrideFlags == 0x00000004u
                || cellOverrideFlags == 0x00000010u));
    constexpr std::uint32_t generatedTableOverrideFlags =
        0x007FFFFFu;
    if (!knownCellOverrideProfile
        || (tableOverrideFlags & ~generatedTableOverrideFlags) != 0u)
        return false;
    constexpr std::uint32_t knownBorderOverrideFlags = 0x0003FFFFu;
    if ((borderColorOverrideFlags & ~knownBorderOverrideFlags) != 0u
        || (borderLineweightOverrideFlags & ~knownBorderOverrideFlags) != 0u
        || (borderVisibilityOverrideFlags & ~knownBorderOverrideFlags) != 0u)
        return false;
    TableDwgCodecProbe source;
    source.handle = 0xA500u;

    dwgBufferW body;
    dwgBufferW handles;
    dwgBufferW strings;
    dwgBufferW typePrefix;
    const auto putByLayerCmc = [&body]() {
        body.putBitShort(0);
        body.putBitLong(static_cast<std::int32_t>(0xC0u << 24u));
        body.putRawChar8(0);
    };
    typePrefix.putObjType(version, 506);
    const std::size_t objectSizeBit = typePrefix.bitCount();
    if (!source.encodeCommonForVector(version, body, handles))
        return false;

    // Literal AcDbTable insertion/body prefix: 1x1 cell grid and no
    // attributes. Placement values are authored by the independent vector
    // builder so the parser's inherited INSERT contract is exercised.
    if (!putTablePlacement(body, placement))
        return false;
    body.putBit(0);
    body.putBitShort(tableValueFlag);
    body.put3BitDouble(DRW_Coord{1.0, 0.0, 0.0});
    body.putBitLong(1);
    body.putBitLong(1);
    body.putBitDouble(8.0);
    body.putBitDouble(3.0);

    // The R2000+ TABLE common block-reference and TABLESTYLE references
    // precede the per-cell value handle in the handle stream.
    dwgHandle blockRecord = handle(0xA600u);
    blockRecord.code = blockRecordHandleRole;
    handles.putHandle(blockRecord);
    dwgHandle tableStyle = handle(0xA700u);
    tableStyle.code = tableStyleHandleRole;
    handles.putHandle(tableStyle);
    dwgHandle cellValue = handle(cellType == 2
        ? 0xA800u : cellValueHandle);
    cellValue.code = cellValueHandleRole;
    handles.putHandle(cellValue);
    if (cellType == 1 && (cellOverrideFlags & 0x00000010u) != 0u) {
        dwgHandle textStyleOverride = handle(cellTextStyleOverrideHandle);
        textStyleOverride.code = DRW::DwgHardPointer;
        handles.putHandle(textStyleOverride);
    }
    if (cellType == 2 && cellAttributeHandle != 0u) {
        dwgHandle attributeDefinition = handle(cellAttributeHandle);
        attributeDefinition.code = cellAttributeHandleRole;
        handles.putHandle(attributeDefinition);
    }
    for (const auto& rowStyle : {
             std::pair<std::uint32_t, std::uint32_t>{0x00020000u, 0xA900u},
             std::pair<std::uint32_t, std::uint32_t>{0x00040000u, 0xAA00u},
             std::pair<std::uint32_t, std::uint32_t>{0x00080000u, 0xAB00u}}) {
        if ((tableOverrideFlags & rowStyle.first) != 0u) {
            dwgHandle style = handle(rowStyle.second);
            style.code = tableRowTextStyleHandleCode;
            style.size = 2u;
            handles.putHandle(style);
        }
    }

    body.putBitShort(cellType);
    body.putRawChar8(cellEdgeFlags);
    body.putBit(cellIsMerged);
    body.putBit(0);
    body.putBitLong(mergedWidth);
    body.putBitLong(mergedHeight);
    body.putBitDouble(0.0);
    frame.cellPrefixEndBit = body.bitCount();

    if (cellType == 1 || cellType == 2) {
        if (cellType == 2) {
            body.putBitDouble(1.0);
            body.putBit(cellAttributeHandle != 0u);
            if (cellAttributeHandle != 0u) {
                body.putBitShort(1u);
                body.putBitShort(0u);
                if (version <= DRW::AC1018)
                    body.putVariableText(version,
                                         "generated block attribute");
                else
                    strings.putVariableText(version,
                                            "generated block attribute");
            }
        } else if (version <= DRW::AC1018) {
            body.putVariableText(version, "generated AC1018 cell");
        }
        body.putBit(cellOverrideFlags != 0u);
        if (cellOverrideFlags != 0u) {
            frame.cellOverrideStartBit = body.bitCount();
            body.putBitLong(static_cast<std::int32_t>(cellOverrideFlags));
            body.putRawChar8(virtualEdgeFlags);
            frame.cellOverridePrefixEndBit = body.bitCount();
            if (version == DRW::AC1021
                && cellOverrideFlags == 0x00000001u) {
                // ODA v5.4.1 §20.4.96.1 declares cell alignment as raw RS;
                // the alternative generator exercises the unresolved R21
                // BitShort compatibility candidate without a DWG fixture.
                if (cellAlignmentBitShort)
                    body.putBitShort(cellAlignmentValue);
                else
                    body.putRawShort16(cellAlignmentValue);
            } else if (version == DRW::AC1021
                       && cellOverrideFlags == 0x00000004u) {
                // ODA v5.4.1 §20.4.96.1: bit 0x04 selects Background color
                // CMC. Use a literal ByLayer CMC so this test does not rely
                // on the production CMC writer to construct its own input.
                body.putBitShort(0);
                body.putBitLong(static_cast<std::int32_t>(
                    (0xC0u << 24u) | 0u));
                body.putRawChar8(0);
            } else {
                constexpr std::uint32_t borderColorFlags[] = {
                    0x00000040u, 0x00000080u,
                    0x00000100u, 0x00000200u
                };
                constexpr std::uint32_t borderLineweightFlags[] = {
                    0x00000400u, 0x00000800u,
                    0x00001000u, 0x00002000u
                };
                constexpr std::uint32_t borderVisibilityFlags[] = {
                    0x00004000u, 0x00008000u,
                    0x00010000u, 0x00020000u
                };
                if ((cellOverrideFlags & 0x00000020u) != 0u)
                    body.putBitDouble(4.0);
                for (std::size_t edge = 0u; edge < 4u; ++edge) {
                    if ((cellOverrideFlags & borderColorFlags[edge]) != 0u) {
                        body.putBitShort(0);
                        body.putBitLong(static_cast<std::int32_t>(
                            (0xC3u << 24u) | 63u));
                        body.putRawChar8(0);
                    }
                    if ((cellOverrideFlags
                            & borderLineweightFlags[edge]) != 0u)
                        body.putBitShort(40);
                    if ((cellOverrideFlags
                            & borderVisibilityFlags[edge]) != 0u)
                        body.putBitShort(topVisibility);
                }
            }
        }
        if (version > DRW::AC1018) {
            body.putBitLong(0);   // reserved R2007+ value field
            body.putBitLong(oversizedCellString ? 4 : 0); // format flags
            body.putBitLong(oversizedCellString ? 4 : 1); // string or integer
            body.putBitLong(oversizedCellString ? 0x7fffffff : 42);
            body.putBitLong(0);   // unit type
            strings.putBitShort(0); // empty format string
            strings.putBitShort(0); // empty display string
        }
        body.putBit(tableOverrideFlags != 0u);
        if (tableOverrideFlags != 0u) {
            body.putBitLong(static_cast<std::int32_t>(tableOverrideFlags));
            // ODA v5.4.1 §20.4.96.1 table override fields in wire order.
            if ((tableOverrideFlags & 0x00000001u) != 0u)
                body.putBit(1); // title suppressed
            if ((tableOverrideFlags & 0x00000004u) != 0u)
                body.putBitShort(1); // flow up
            if ((tableOverrideFlags & 0x00000008u) != 0u)
                body.putBitDouble(1.25); // horizontal cell margin
            if ((tableOverrideFlags & 0x00000010u) != 0u)
                body.putBitDouble(2.5); // vertical cell margin
            if ((tableOverrideFlags & 0x00000020u) != 0u) {
                // Literal ByLayer CMC; no text payload.
                putByLayerCmc();
            }
            if ((tableOverrideFlags & 0x00000040u) != 0u)
                putByLayerCmc(); // header row color
            if ((tableOverrideFlags & 0x00000080u) != 0u)
                putByLayerCmc(); // data row color
            if ((tableOverrideFlags & 0x00000100u) != 0u)
                body.putBit(1); // title row fill none
            if ((tableOverrideFlags & 0x00000200u) != 0u)
                body.putBit(0); // header row fill enabled
            if ((tableOverrideFlags & 0x00000400u) != 0u)
                body.putBit(1); // data row fill none
            if ((tableOverrideFlags & 0x00000800u) != 0u)
                putByLayerCmc(); // title row fill color
            if ((tableOverrideFlags & 0x00001000u) != 0u)
                putByLayerCmc(); // header row fill color
            if ((tableOverrideFlags & 0x00002000u) != 0u)
                putByLayerCmc(); // data row fill color
            if ((tableOverrideFlags & 0x00004000u) != 0u)
                body.putBitShort(2); // title row: top center
            if ((tableOverrideFlags & 0x00008000u) != 0u)
                body.putBitShort(5); // header row: middle center
            if ((tableOverrideFlags & 0x00010000u) != 0u)
                body.putBitShort(8); // data row: bottom center
            if ((tableOverrideFlags & 0x00100000u) != 0u)
                body.putBitDouble(3.5); // title row height
            if ((tableOverrideFlags & 0x00200000u) != 0u)
                body.putBitDouble(4.5); // header row height
            if ((tableOverrideFlags & 0x00400000u) != 0u)
                body.putBitDouble(5.5); // data row height
        }
        body.putBit(borderColorOverrideFlags != 0u);
        if (borderColorOverrideFlags != 0u) {
            body.putBitLong(static_cast<std::int32_t>(borderColorOverrideFlags));
            for (std::size_t i = 0; i < 18u; ++i)
                if ((borderColorOverrideFlags & (1u << i)) != 0u)
                    putByLayerCmc();
        }
        body.putBit(borderLineweightOverrideFlags != 0u);
        if (borderLineweightOverrideFlags != 0u) {
            body.putBitLong(static_cast<std::int32_t>(borderLineweightOverrideFlags));
            for (std::size_t i = 0; i < 18u; ++i)
                if ((borderLineweightOverrideFlags & (1u << i)) != 0u)
                    body.putBitShort(static_cast<std::uint16_t>(i + 5u));
        }
        body.putBit(borderVisibilityOverrideFlags != 0u);
        if (borderVisibilityOverrideFlags != 0u) {
            body.putBitLong(static_cast<std::int32_t>(borderVisibilityOverrideFlags));
            for (std::size_t i = 0; i < 18u; ++i)
                if ((borderVisibilityOverrideFlags & (1u << i)) != 0u)
                    body.putBitShort(i % 2u == 0u ? 1u : 0u);
        }
    } else {
        // If an unknown type is decoded as the known layout, this sentinel
        // makes the generated control observe an over-read.
        body.putBitLong(0x65);
    }
    frame.tableDataEndBit = body.bitCount();
    body.putBitLong(kTablePlacementTailSentinel);

    if (version > DRW::AC1018) {
        appendBits(body, strings);
        const std::uint64_t encodedStringBits = strings.bitCount() + 7u;
        for (int i = 0; i < 7; ++i)
            body.putBit(0);
        body.putRawShort16(static_cast<std::uint16_t>(encodedStringBits));
        body.putBit(1);
    }
    body.patchRawLong32AtBit(objectSizeBit, body.bitCount());
    appendBits(body, handles);
    if (!body.isGood() || !handles.isGood() || !strings.isGood())
        return false;
    frame.bytes = body.data();
    return true;
}

std::uint64_t cursorBit(const dwgBuffer& buffer) {
    return static_cast<std::uint64_t>(buffer.getPosition()) * 8u
        + buffer.getBitPos();
}

template <class Writer>
class DwgClassesSectionWriterProbe final : public Writer {
public:
    using Writer::Writer;

    bool writeClassesSection(std::vector<std::uint8_t>& section) {
        if (!this->validateDwgClassInstanceCounts()
            || !this->prepareDwgClassManifest()
            || !this->writeDwgClasses())
            return false;
        const auto offset = this->m_sectionOffsets.find(recno::CLASSES);
        const auto size = this->m_sectionSizes.find(recno::CLASSES);
        if (!this->m_buf.isGood() || offset == this->m_sectionOffsets.end()
            || size == this->m_sectionSizes.end() || offset->second != 0u
            || size->second != this->m_buf.size())
            return false;
        section.assign(this->m_buf.data().begin(), this->m_buf.data().end());
        return true;
    }
};

template <class Writer>
void testDwgClassesHighSizeVersion(TestContext& t,
                                   unsigned revision,
                                   bool expectedHighSize) {
    DRW_Header header;
    DwgClassesSectionWriterProbe<Writer> writer(nullptr, &header);
    std::vector<std::uint8_t> section;
    const bool written = writer.writeClassesSection(section);
    t.expect(written && section.size() >= 46u,
             "generated CLASSES section is complete for its writer version");
    if (!written || section.size() < 46u)
        return;

    dx_class_wire::SectionProfile profile;
    profile.revision = revision;
    profile.maintenance = expectedHighSize ? 4u : 0u;
    profile.trailer = dx_class_wire::Trailer::ProducerBitLong;
    profile.sizeLayout = expectedHighSize
        ? dx_class_wire::ClassSizeLayout::ExcludesHighWord
        : dx_class_wire::ClassSizeLayout::IncludesHighWord;
    profile.highSizeRule = dx_class_wire::ClassHighSizeRule::R2018Always;
    profile.tail = dx_class_wire::ClassTail::BeforeEight;
    profile.scalarByteAlignment = true;

    const auto proof = dx_class_wire::observeSection(
        section.data(), section.size(), profile);
    const std::uint32_t encodedLowSize =
        static_cast<std::uint32_t>(section[16u])
        | (static_cast<std::uint32_t>(section[17u]) << 8u)
        | (static_cast<std::uint32_t>(section[18u]) << 16u)
        | (static_cast<std::uint32_t>(section[19u]) << 24u);
    const std::uint32_t encodedHighSize = expectedHighSize
        ? static_cast<std::uint32_t>(section[20u])
            | (static_cast<std::uint32_t>(section[21u]) << 8u)
            | (static_cast<std::uint32_t>(section[22u]) << 16u)
            | (static_cast<std::uint32_t>(section[23u]) << 24u)
        : 0u;
    const std::size_t dataStart = 20u + (expectedHighSize ? 4u : 0u);
    const std::size_t expectedCrc = section.size()
        - 2u - dwgSpec::kClassesUnknownTailBytes - 16u;
    const bool independentlyObserved =
        proof.status == dx_class_wire::Status::Observed
        && proof.highSizePresent == expectedHighSize
        && proof.sizeField == encodedLowSize
        && proof.crcByte == expectedCrc
        && expectedCrc == dataStart + encodedLowSize
        && proof.crcMatches && proof.sentinelByte
            == expectedCrc + 2u + dwgSpec::kClassesUnknownTailBytes
        && proof.sectionEndByte == section.size();
    const bool librarySentinelsMatch =
        proof.status == dx_class_wire::Status::Observed
        && proof.sentinelByte <= section.size()
        && section.size() - proof.sentinelByte >= 16u
        && std::equal(dwgSentinels::CLASSES_BEGIN,
                      dwgSentinels::CLASSES_BEGIN + 16, section.begin())
        && std::equal(dwgSentinels::CLASSES_END,
                      dwgSentinels::CLASSES_END + 16,
                      section.begin()
                          + static_cast<std::ptrdiff_t>(proof.sentinelByte));
    const bool highSizeMatches = !expectedHighSize || encodedHighSize == 0u;

    bool truncationsRejected = true;
    for (std::size_t prefixSize = 0u;
         prefixSize < section.size() && truncationsRejected;
         ++prefixSize) {
        truncationsRejected = dx_class_wire::observeSection(
            section.data(), prefixSize, profile).status
            != dx_class_wire::Status::Observed;
    }
    t.expect(independentlyObserved && librarySentinelsMatch
                 && highSizeMatches && truncationsRejected,
             "CLASSES low size excludes the optional high-size word and preserves CRC, tail, sentinel, and truncation boundaries");
}

void testDwgClassesHighSizeWriterBoundary(TestContext& t) {
    testDwgClassesHighSizeVersion<dwgWriter24>(t, 2010u, false);
    testDwgClassesHighSizeVersion<dwgWriter27>(t, 2013u, true);
    testDwgClassesHighSizeVersion<dwgWriter32>(t, 2018u, true);
}

struct TableClassSerializationProbe final : dwgWriter18 {
    using dwgWriter18::dwgWriter18;

    std::size_t encodedBufferSize() const { return m_buf.size(); }
    std::size_t encodedObjectMapSize() const { return m_objectMap.size(); }
    bool emittedHandle(std::uint32_t value) const {
        return hasEmittedDwgObjectHandle(value);
    }
    std::uint32_t emitTestStyle(const DRW_Textstyle& style) {
        const std::uint32_t handle = addTextstyle(style);
        return handle != 0u && emitStyleRecord(handle, style) ? handle : 0u;
    }

    bool serializeClassDefinition(std::uint16_t classNumber,
                                  dwgBufferW& output) {
        bool found = false;
        return emitDwgClassDefinitions(
                   [this, classNumber, &output, &found](
                       const DwgClassDefinition& definition) {
                       if (definition.m_classNum != classNumber)
                           return true;
                       found = writeDwgClassDefinition(
                           definition, &output, nullptr);
                       return found;
                   })
            && found;
    }

    void markClassInstanceFrameCommitted(std::uint32_t handle) {
        markDwgClassInstanceEmitted(handle);
    }

    bool hasEmittedObjectHandle(std::uint32_t handle) const {
        return hasEmittedDwgObjectHandle(handle);
    }
    bool emittedDictionary(std::uint32_t handle) const {
        return hasEmittedDwgDictionary(handle);
    }

    bool writeClassesSection(std::vector<std::uint8_t>& section) {
        section.clear();
        if (!writeDwgClasses())
            return false;
        const auto offset = m_sectionOffsets.find(recno::CLASSES);
        const auto size = m_sectionSizes.find(recno::CLASSES);
        if (offset == m_sectionOffsets.end()
            || size == m_sectionSizes.end()
            || offset->second > m_buf.data().size()
            || size->second > m_buf.data().size() - offset->second)
            return false;
        section.assign(
            m_buf.data().begin() + offset->second,
            m_buf.data().begin() + offset->second + size->second);
        return true;
    }
};

TableDwgCodecProbe makeEncodableAc1018Table();

struct TableWriterPreflight {
    explicit TableWriterPreflight(TestContext& testContext)
        : context(testContext) {}

    template <typename Mutate>
    void expectAtomicPreflightRefusal(const char* message, DRW::Version version,
                                      Mutate mutate) {
        TableDwgCodecProbe candidate = makeEncodableAc1018Table();
        mutate(candidate);
        dwgBufferW body;
        dwgBufferW handles;
        body.putBit(true);
        handles.putBit(false);
        const std::uint64_t bodyBefore = body.bitCount();
        const std::uint64_t handlesBefore = handles.bitCount();
        const bool encoded = candidate.encodeAsTableClass(version, body, handles);
        context.expect(!encoded && body.bitCount() == bodyBefore
                           && handles.bitCount() == handlesBefore,
                       message);
    }

    TestContext& context;
};

TableDwgCodecProbe makeEncodableAc1018Table() {
    TableDwgCodecProbe table;
    table.handle = 0xA500u;
    table.name = "*T1";
    table.setDwgLayerHandle(DRW::DwgLayer0Handle);
    table.blockRecH = handle(0xA600u);
    table.m_tableStyleHandle = 0xA700u;
    table.basePoint = DRW_Coord{4.0, 5.0, 0.0};
    table.extPoint = DRW_Coord{0.0, 0.0, 1.0};
    table.m_horizontalDirection = DRW_Coord{1.0, 0.0, 0.0};
    DRW_TableColumn column;
    column.m_width = 8.0;
    table.m_content.m_columns.push_back(column);
    DRW_TableRow row;
    row.m_height = 3.0;
    DRW_TableCell cell;
    cell.m_type = 1;
    cell.m_mergedWidth = 1;
    cell.m_mergedHeight = 1;
    DRW_TableCellContent content;
    content.m_type = 1;
    content.m_text = "retry AC1018 text";
    cell.m_contents.push_back(content);
    row.m_cells.push_back(cell);
    table.m_content.m_rows.push_back(row);
    return table;
}

bool testR2007TableCellTypeReaderClassVectors(TestContext& t) {

    DRW_Header tableClassHeader;
    dwgWriter18 tableClassWriter(nullptr, &tableClassHeader);
    DRW_Table registeredTable;
    DRW_Table repeatedRegisteredTable;
    const bool firstTableClassRegistration =
        tableClassWriter.registerTableEntityClass(&registeredTable);
    const std::uint16_t firstTableClassNum =
        registeredTable.getDwgClassNum();
    const bool repeatedTableClassRegistration =
        tableClassWriter.registerTableEntityClass(&repeatedRegisteredTable);
    t.expect(firstTableClassRegistration && repeatedTableClassRegistration
                 && firstTableClassNum >= 500u
                 && repeatedRegisteredTable.getDwgClassNum()
                     == firstTableClassNum
                 && tableClassWriter.typedDwgClassNum(
                        "AcDbTable", "ACAD_TABLE", 0u)
                     == firstTableClassNum
                 && tableClassWriter.hasDwgClassDefinition(firstTableClassNum),
             "AC1018 TABLE class registration resolves writer-local number by CLASS identity");
    DRW_Header wrongVersionTableClassHeader;
    dwgWriter27 wrongVersionTableClassWriter(
        nullptr, &wrongVersionTableClassHeader);
    DRW_Table wrongVersionTableClass;
    t.expect(!wrongVersionTableClassWriter.registerTableEntityClass(
                 &wrongVersionTableClass),
             "TABLE class registration refuses unqualified writer versions");

    DRW_Header serializedTableClassHeader;
    TableClassSerializationProbe serializedTableClassWriter(
        nullptr, &serializedTableClassHeader);
    DRW_Table serializedTable;
    constexpr std::uint32_t serializedTableHandle = 0xFA17u;
    const bool serializedClassRegistered =
        serializedTableClassWriter.registerTableEntityClass(&serializedTable);
    const bool serializedInstanceRegistered = serializedClassRegistered
        && serializedTableClassWriter.registerDwgEntityClassInstance(
            serializedTable.getDwgClassNum(), serializedTableHandle);
    const bool pendingInstanceRejected =
        !serializedTableClassWriter.validateDwgClassInstanceCounts();
    serializedTableClassWriter.markClassInstanceFrameCommitted(
        serializedTableHandle);
    const bool emittedInstanceCountsValid =
        serializedTableClassWriter.validateDwgClassInstanceCounts();
    const bool serializedManifestPrepared =
        emittedInstanceCountsValid
        && serializedTableClassWriter.prepareDwgClassManifest();
    std::vector<std::uint8_t> serializedTableClassesSection;
    const bool tableClassesSectionWritten = serializedManifestPrepared
        && serializedTableClassWriter.writeClassesSection(
            serializedTableClassesSection);
    dwgBuffer decodedTableClassesSection(
        serializedTableClassesSection.data(),
        serializedTableClassesSection.size());
    const bool tableClassesBeginSentinelMatches =
        tableClassesSectionWritten
        && serializedTableClassesSection.size() >= 38u
        && std::equal(dwgSentinels::CLASSES_BEGIN,
                      dwgSentinels::CLASSES_BEGIN + 16,
                      serializedTableClassesSection.begin());
    const bool classesPayloadPositioned = tableClassesBeginSentinelMatches
        && decodedTableClassesSection.setPosition(16u);
    const std::uint32_t tableClassesPayloadSize = classesPayloadPositioned
        ? decodedTableClassesSection.getRawLong32() : 0u;
    const std::uint16_t tableClassesMaximum = classesPayloadPositioned
        ? decodedTableClassesSection.getBitShort() : 0u;
    const std::uint8_t tableClassesRc1 = classesPayloadPositioned
        ? decodedTableClassesSection.getRawChar8() : 0u;
    const std::uint8_t tableClassesRc2 = classesPayloadPositioned
        ? decodedTableClassesSection.getRawChar8() : 0u;
    const std::uint8_t tableClassesFlag = classesPayloadPositioned
        ? decodedTableClassesSection.getBit() : 0u;
    bool sectionDecodedTableDefinitionFound = false;
    bool sectionDecodedTableClassRowsWellFormed = classesPayloadPositioned
        && tableClassesMaximum >= serializedTable.getDwgClassNum();
    std::uint16_t sectionDecodedTableClassNumber = 0u;
    std::uint16_t sectionDecodedTableProxyFlag = 0u;
    std::string sectionDecodedTableApplication;
    std::string sectionDecodedTableClassName;
    std::string sectionDecodedTableRecordName;
    std::uint8_t sectionDecodedTableWasProxy = 0u;
    std::uint16_t sectionDecodedTableEntityFlag = 0u;
    std::int32_t sectionDecodedTableInstanceCount = 0;
    std::int32_t sectionDecodedTableDwgVersion = 0;
    std::int32_t sectionDecodedTableMaintenanceVersion = 0;
    std::int32_t sectionDecodedTableUnknown1 = 0;
    std::int32_t sectionDecodedTableUnknown2 = 0;
    for (std::uint32_t expectedClassNumber = 500u;
         sectionDecodedTableClassRowsWellFormed
             && expectedClassNumber <= tableClassesMaximum;
         ++expectedClassNumber) {
        const std::uint16_t classNumber =
            decodedTableClassesSection.getBitShort();
        const std::uint16_t proxyFlag =
            decodedTableClassesSection.getBitShort();
        const std::string application =
            decodedTableClassesSection.getVariableText(DRW::AC1018);
        const std::string className =
            decodedTableClassesSection.getVariableText(DRW::AC1018);
        const std::string recordName =
            decodedTableClassesSection.getVariableText(DRW::AC1018);
        const std::uint8_t wasProxy = decodedTableClassesSection.getBit();
        const std::uint16_t entityFlag =
            decodedTableClassesSection.getBitShort();
        const std::int32_t instanceCount =
            decodedTableClassesSection.getBitLong();
        const std::int32_t dwgVersion =
            decodedTableClassesSection.getBitLong();
        const std::int32_t maintenanceVersion =
            decodedTableClassesSection.getBitLong();
        const std::int32_t unknown1 =
            decodedTableClassesSection.getBitLong();
        const std::int32_t unknown2 =
            decodedTableClassesSection.getBitLong();
        if (!decodedTableClassesSection.isGood()
            || classNumber != expectedClassNumber) {
            sectionDecodedTableClassRowsWellFormed = false;
            break;
        }
        if (classNumber == serializedTable.getDwgClassNum()) {
            sectionDecodedTableDefinitionFound = true;
            sectionDecodedTableClassNumber = classNumber;
            sectionDecodedTableProxyFlag = proxyFlag;
            sectionDecodedTableApplication = application;
            sectionDecodedTableClassName = className;
            sectionDecodedTableRecordName = recordName;
            sectionDecodedTableWasProxy = wasProxy;
            sectionDecodedTableEntityFlag = entityFlag;
            sectionDecodedTableInstanceCount = instanceCount;
            sectionDecodedTableDwgVersion = dwgVersion;
            sectionDecodedTableMaintenanceVersion = maintenanceVersion;
            sectionDecodedTableUnknown1 = unknown1;
            sectionDecodedTableUnknown2 = unknown2;
        }
    }
    const std::uint64_t tableClassesPayloadEndBit =
        (20u + static_cast<std::uint64_t>(tableClassesPayloadSize)) * 8u;
    bool tableClassesPaddingZero = sectionDecodedTableClassRowsWellFormed
        && cursorBit(decodedTableClassesSection) <= tableClassesPayloadEndBit
        && tableClassesPayloadEndBit - cursorBit(decodedTableClassesSection) <= 7u;
    while (tableClassesPaddingZero
           && cursorBit(decodedTableClassesSection) < tableClassesPayloadEndBit) {
        if (decodedTableClassesSection.getBit() != 0u)
            tableClassesPaddingZero = false;
    }
    const std::size_t tableClassesCrcOffset =
        static_cast<std::size_t>(tableClassesPayloadEndBit / 8u);
    const std::size_t tableClassesUnknownTailOffset =
        tableClassesCrcOffset + 2u;
    const std::size_t tableClassesEndSentinelOffset =
        tableClassesUnknownTailOffset + dwgSpec::kClassesUnknownTailBytes;
    dwgBuffer tableClassesCrcInput(
        serializedTableClassesSection.data(),
        serializedTableClassesSection.size());
    dwgBuffer tableClassesCrcReader(
        serializedTableClassesSection.data(),
        serializedTableClassesSection.size());
    const bool tableClassesCrcPositioned =
        classesPayloadPositioned
        && tableClassesCrcOffset
            <= static_cast<std::size_t>((std::numeric_limits<std::int32_t>::max)())
        && tableClassesCrcReader.setPosition(tableClassesCrcOffset);
    const std::uint16_t tableClassesStoredCrc = tableClassesCrcPositioned
        ? tableClassesCrcReader.getRawShort16() : 0u;
    const std::uint16_t tableClassesComputedCrc = tableClassesCrcPositioned
        ? tableClassesCrcInput.crc8(
              0xC0C1u, 16,
              static_cast<std::int32_t>(tableClassesCrcOffset)) : 0u;
    const bool tableClassesCrcMatches = tableClassesCrcPositioned
        && tableClassesCrcReader.isGood() && tableClassesCrcInput.isGood()
        && tableClassesStoredCrc == tableClassesComputedCrc;
    const bool tableClassesUnknownTailZero = classesPayloadPositioned
        && tableClassesEndSentinelOffset + 16u
            == serializedTableClassesSection.size()
        && std::all_of(
            serializedTableClassesSection.begin()
                + static_cast<std::ptrdiff_t>(tableClassesUnknownTailOffset),
            serializedTableClassesSection.begin()
                + static_cast<std::ptrdiff_t>(tableClassesEndSentinelOffset),
            [](std::uint8_t byte) { return byte == 0u; });
    const bool tableClassesEndSentinelMatches = classesPayloadPositioned
        && tableClassesEndSentinelOffset + 16u
            == serializedTableClassesSection.size()
        && std::equal(dwgSentinels::CLASSES_END,
                      dwgSentinels::CLASSES_END + 16,
                      serializedTableClassesSection.begin()
                          + static_cast<std::ptrdiff_t>(
                              tableClassesEndSentinelOffset));
    t.expect(tableClassesSectionWritten && tableClassesBeginSentinelMatches
                 && decodedTableClassesSection.isGood()
                 && tableClassesRc1 == 0u && tableClassesRc2 == 0u
                 && tableClassesFlag == 1u
                 && sectionDecodedTableClassRowsWellFormed
                 && sectionDecodedTableDefinitionFound
                 && sectionDecodedTableClassNumber == serializedTable.getDwgClassNum()
                 && sectionDecodedTableProxyFlag == 0x401u
                 && sectionDecodedTableApplication == "ObjectDBX Classes"
                 && sectionDecodedTableClassName == "AcDbTable"
                 && sectionDecodedTableRecordName == "ACAD_TABLE"
                 && sectionDecodedTableWasProxy == 0u
                 && sectionDecodedTableEntityFlag == 0x1F2u
                 && sectionDecodedTableInstanceCount == 1
                 && sectionDecodedTableDwgVersion == 25
                 && sectionDecodedTableMaintenanceVersion == 20
                 && sectionDecodedTableUnknown1 == 0 && sectionDecodedTableUnknown2 == 0
                 && tableClassesPaddingZero
                 && tableClassesCrcMatches
                 && tableClassesUnknownTailZero
                 && tableClassesEndSentinelMatches,
             "AC1018 full CLASSES section decodes TABLE identity and committed instance count");
    dwgBufferW serializedTableClassEntry;
    const bool tableClassEntrySerialized = serializedManifestPrepared
        && serializedTableClassWriter.serializeClassDefinition(
            serializedTable.getDwgClassNum(), serializedTableClassEntry);
    const auto& serializedTableClassBytes = serializedTableClassEntry.data();
    dwgBuffer decodedTableClassEntry(
        const_cast<std::uint8_t*>(serializedTableClassBytes.data()),
        serializedTableClassBytes.size());
    const std::uint16_t decodedTableClassNumber =
        decodedTableClassEntry.getBitShort();
    const std::uint16_t decodedTableProxyFlag =
        decodedTableClassEntry.getBitShort();
    const std::string decodedTableApplication =
        decodedTableClassEntry.getVariableText(DRW::AC1018);
    const std::string decodedTableClassName =
        decodedTableClassEntry.getVariableText(DRW::AC1018);
    const std::string decodedTableRecordName =
        decodedTableClassEntry.getVariableText(DRW::AC1018);
    const bool decodedTableWasProxy = decodedTableClassEntry.getBit() != 0u;
    const std::uint16_t decodedTableEntityFlag =
        decodedTableClassEntry.getBitShort();
    const std::int32_t decodedTableInstanceCount =
        decodedTableClassEntry.getBitLong();
    const std::int32_t decodedTableDwgVersion =
        decodedTableClassEntry.getBitLong();
    const std::int32_t decodedTableMaintenanceVersion =
        decodedTableClassEntry.getBitLong();
    const std::int32_t decodedTableUnknown1 = decodedTableClassEntry.getBitLong();
    const std::int32_t decodedTableUnknown2 = decodedTableClassEntry.getBitLong();
    t.expect(serializedClassRegistered && serializedInstanceRegistered
                 && pendingInstanceRejected && emittedInstanceCountsValid
                 && tableClassEntrySerialized
                 && decodedTableClassEntry.isGood()
                 && decodedTableClassNumber
                     == serializedTable.getDwgClassNum()
                 && decodedTableProxyFlag == 0x401u
                 && decodedTableApplication == "ObjectDBX Classes"
                 && decodedTableClassName == "AcDbTable"
                 && decodedTableRecordName == "ACAD_TABLE"
                 && !decodedTableWasProxy
                 && decodedTableEntityFlag == 0x1F2u
                 && decodedTableInstanceCount == 1
                 && decodedTableDwgVersion == 25
                 && decodedTableMaintenanceVersion == 20
                 && decodedTableUnknown1 == 0
                 && decodedTableUnknown2 == 0
                 && cursorBit(decodedTableClassEntry)
                     == serializedTableClassEntry.bitCount(),
             "AC1018 TABLE CLASS serialization preserves identity and committed instance count");

    DRW_Header rolledBackTableClassHeader;
    TableClassSerializationProbe rolledBackTableClassWriter(
        nullptr, &rolledBackTableClassHeader);
    const dwgWriter::CompoundWriteCheckpoint tableClassCheckpoint =
        rolledBackTableClassWriter.checkpointCompoundWrite();
    DRW_Table rolledBackTable;
    constexpr std::uint32_t rolledBackTableHandle = 0xFA18u;
    const bool rollbackClassRegistered =
        rolledBackTableClassWriter.registerTableEntityClass(&rolledBackTable);
    const bool rollbackInstanceRegistered = rollbackClassRegistered
        && rolledBackTableClassWriter.registerDwgEntityClassInstance(
            rolledBackTable.getDwgClassNum(), rolledBackTableHandle);
    std::uint16_t rolledBackInstanceClass = 0u;
    const bool stagedInstanceVisible =
        rolledBackTableClassWriter.getDwgClassInstanceClass(
            rolledBackTableHandle, rolledBackInstanceClass);
    rolledBackTableClassWriter.rollbackCompoundWrite(tableClassCheckpoint);
    std::uint16_t staleInstanceClass = 0u;
    const bool stagedClassMetadataRolledBack =
        rollbackClassRegistered && rollbackInstanceRegistered
        && stagedInstanceVisible
        && rolledBackInstanceClass == rolledBackTable.getDwgClassNum()
        && !rolledBackTableClassWriter.hasDwgClassDefinition(
            rolledBackInstanceClass)
        && !rolledBackTableClassWriter.getDwgClassInstanceClass(
            rolledBackTableHandle, staleInstanceClass)
        && rolledBackTableClassWriter.validateDwgClassInstanceCounts();
    t.expect(stagedClassMetadataRolledBack,
             "AC1018 TABLE registration and class-count ledger roll back with the compound writer checkpoint");

    return true;
}

bool testR2007TableCellTypeReaderUnknownCellVectors(
        TestContext& t, TableDwgCodecProbe& table) {
    R2007TableFrame unknownFrame;
    const bool unknownBuilt = makeR2007TableFrame(16, unknownFrame);
    t.expect(unknownBuilt, "AC1021 TABLE unknown-cell vector builds from scratch");
    if (!unknownBuilt)
        return false;

    dwgBuffer unknownInput(unknownFrame.bytes.data(), unknownFrame.bytes.size());
    const bool unknownRead = table.parseDwg(DRW::AC1021, &unknownInput);
    const DRW_TableCell* unknownCell = table.m_content.m_rows.size() == 1u
        && table.m_content.m_rows.front().m_cells.size() == 1u
        ? &table.m_content.m_rows.front().m_cells.front() : nullptr;
    const auto unknownRange = std::find_if(
        table.m_content.m_subrecordRanges.begin(),
        table.m_content.m_subrecordRanges.end(),
        [](const DRW_DwgSubrecordRange& range) {
            return range.m_name == "r2007-table-cell";
        });
    t.expect(unknownRead && unknownInput.isGood()
                 && table.m_hasSemanticContent
                 && !table.m_semanticContentComplete
                 && unknownCell != nullptr && unknownCell->m_type == 16
                 && unknownCell->m_contents.empty()
                 && unknownRange != table.m_content.m_subrecordRanges.end()
                 && !unknownRange->m_parseComplete
                 && unknownRange->m_count == 16u
                 && cursorBit(unknownInput) == unknownFrame.cellPrefixEndBit,
             "unknown AC1021 TABLE cell stops at its bounded common prefix and keeps fallback semantics partial");

    constexpr std::uint32_t unknownAc1018OverrideFlags = 0x00040020u;
    R2007TableFrame unknownAc1018OverrideFrame;
    const bool unknownAc1018OverrideBuilt = makeR2007TableFrame(
        1u, unknownAc1018OverrideFrame, TablePlacement{},
        unknownAc1018OverrideFlags, 0u, DRW::AC1018);
    t.expect(unknownAc1018OverrideBuilt,
             "AC1018 unknown cell-override vector builds from scratch");
    if (!unknownAc1018OverrideBuilt)
        return false;
    dwgBuffer unknownAc1018OverrideInput(
        unknownAc1018OverrideFrame.bytes.data(),
        unknownAc1018OverrideFrame.bytes.size());
    const bool unknownAc1018OverrideRead = table.parseDwg(
        DRW::AC1018, &unknownAc1018OverrideInput);
    const auto unknownAc1018OverrideRange = std::find_if(
        table.m_content.m_subrecordRanges.begin(),
        table.m_content.m_subrecordRanges.end(),
        [](const DRW_DwgSubrecordRange& range) {
            return range.m_name
                == "r2007-table-cell-overrides-unknown-flags";
        });
    t.expect(unknownAc1018OverrideRead
                 && unknownAc1018OverrideInput.isGood()
                 && table.m_hasSemanticContent
                 && !table.m_semanticContentComplete
                 && unknownAc1018OverrideRange
                     != table.m_content.m_subrecordRanges.end()
                 && unknownAc1018OverrideRange->m_startBit
                     == unknownAc1018OverrideFrame.cellOverrideStartBit
                 && unknownAc1018OverrideRange->m_bitSize
                     == unknownAc1018OverrideFrame.cellOverridePrefixEndBit
                         - unknownAc1018OverrideFrame.cellOverrideStartBit
                 && unknownAc1018OverrideRange->m_count
                     == unknownAc1018OverrideFlags
                 && !unknownAc1018OverrideRange->m_parseComplete
                 && cursorBit(unknownAc1018OverrideInput)
                     == unknownAc1018OverrideFrame.cellOverridePrefixEndBit,
             "unknown AC1018 TABLE override retains only its exact incomplete flag-prefix span");

    R2007TableFrame ac1018RetryFrame;
    const bool ac1018RetryBuilt = makeR2007TableFrame(
        1u, ac1018RetryFrame, TablePlacement{}, 0u, 0u, DRW::AC1018);
    t.expect(ac1018RetryBuilt,
             "AC1018 TABLE corrected-retry vector builds from scratch");
    if (!ac1018RetryBuilt)
        return false;
    dwgBuffer ac1018RetryInput(ac1018RetryFrame.bytes.data(),
                               ac1018RetryFrame.bytes.size());
    const bool ac1018RetryRead = table.parseDwg(DRW::AC1018,
                                                &ac1018RetryInput);
    const bool staleUnknownOverrideRange = std::any_of(
        table.m_content.m_subrecordRanges.begin(),
        table.m_content.m_subrecordRanges.end(),
        [](const DRW_DwgSubrecordRange& range) {
            return range.m_name
                == "r2007-table-cell-overrides-unknown-flags";
        });
    t.expect(ac1018RetryRead && ac1018RetryInput.isGood()
                 && table.m_semanticContentComplete
                 && !staleUnknownOverrideRange
                 && cursorBit(ac1018RetryInput)
                     == ac1018RetryFrame.tableDataEndBit,
             "same AC1018 TABLE parser retries a valid frame after unknown override refusal");

    const auto makeTableFlagFrame = [](std::uint16_t valueFlag,
                                       R2007TableFrame& frame) {
        return makeR2007TableFrame(1u, frame, TablePlacement{}, 0u, 0u,
            DRW::AC1018, 0u, 0u, 1u, DRW::DwgHardPointer, 0u, 0u, 0u,
            5u, false, false, 1, 1, valueFlag);
    };
    R2007TableFrame directionFlagFrame;
    const bool directionFlagBuilt = makeTableFlagFrame(
        0x0016u, directionFlagFrame);
    bool directionFlagRead = false;
    if (directionFlagBuilt) {
        dwgBuffer directionFlagInput(directionFlagFrame.bytes.data(),
                                     directionFlagFrame.bytes.size());
        directionFlagRead = table.parseDwg(DRW::AC1018,
                                           &directionFlagInput)
            && directionFlagInput.isGood()
            && table.m_semanticContentComplete && table.m_valueFlag == 0x16
            && cursorBit(directionFlagInput)
                == directionFlagFrame.tableDataEndBit;
    }
    t.expect(directionFlagBuilt && directionFlagRead,
             "AC1018 TABLE retains ODA-defined base and direction flags 0x16");

    R2007TableFrame unknownTableFlagsFrame;
    const bool unknownTableFlagsBuilt = makeTableFlagFrame(
        0x0040u, unknownTableFlagsFrame);
    bool unknownTableFlagsRead = false;
    if (unknownTableFlagsBuilt) {
        dwgBuffer unknownTableFlagsInput(unknownTableFlagsFrame.bytes.data(),
                                         unknownTableFlagsFrame.bytes.size());
        unknownTableFlagsRead = table.parseDwg(
            DRW::AC1018, &unknownTableFlagsInput)
            && unknownTableFlagsInput.isGood()
            && table.m_hasSemanticContent
            && !table.m_semanticContentComplete
            && table.m_valueFlag == 0x40;
    }
    dwgBuffer flagCorrectionInput(ac1018RetryFrame.bytes.data(),
                                  ac1018RetryFrame.bytes.size());
    const bool flagCorrectionRead = table.parseDwg(
        DRW::AC1018, &flagCorrectionInput)
        && flagCorrectionInput.isGood() && table.m_semanticContentComplete
        && table.m_valueFlag == 0;
    t.expect(unknownTableFlagsBuilt && unknownTableFlagsRead
                 && flagCorrectionRead,
             "AC1018 TABLE keeps unknown value-flag bits incomplete and retries a corrected frame");

    R2007TableFrame orphanedMergeFrame;
    const bool orphanedMergeBuilt = makeR2007TableFrame(
        1u, orphanedMergeFrame, TablePlacement{}, 0u, 0u,
        DRW::AC1018, 0u, 0u, 1u, DRW::DwgHardPointer,
        0u, 0u, 0u, 5u, false, true, 1, 1);
    t.expect(orphanedMergeBuilt,
             "AC1018 orphaned merged-cell vector builds");
    if (!orphanedMergeBuilt)
        return false;
    dwgBuffer orphanedMergeInput(orphanedMergeFrame.bytes.data(),
                                 orphanedMergeFrame.bytes.size());
    const bool orphanedMergeRead = table.parseDwg(
        DRW::AC1018, &orphanedMergeInput);
    t.expect(orphanedMergeRead && orphanedMergeInput.isGood()
                 && table.m_hasSemanticContent
                 && !table.m_semanticContentComplete
                 && table.m_content.m_rows.size() == 1u
                 && table.m_content.m_rows.front().m_cells.size() == 1u,
             "AC1018 orphaned merged-cell role keeps its frame but cannot claim a complete grid");
    dwgBuffer correctedAfterMergeInput(ac1018RetryFrame.bytes.data(),
                                       ac1018RetryFrame.bytes.size());
    const bool correctedAfterMergeRead = table.parseDwg(
        DRW::AC1018, &correctedAfterMergeInput);
    t.expect(correctedAfterMergeRead && correctedAfterMergeInput.isGood()
                 && table.m_semanticContentComplete
                 && cursorBit(correctedAfterMergeInput)
                     == ac1018RetryFrame.tableDataEndBit,
             "same AC1018 TABLE parser retries a valid grid after orphaned-merge refusal");

    return true;
}
}
