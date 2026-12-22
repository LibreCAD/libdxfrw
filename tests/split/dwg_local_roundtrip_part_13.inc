namespace {
bool dimensionFrameMatches(dx_data& data, bool applyExtrusion) {
    const std::array<DRW_Coord, 4> normals {{{0, 0, 1}, {0, 0, -1}, {0, .6, .8}, {.6, 0, .8}}};
    const std::array<DRW_Coord, 4> worldText {{{2, 3, 4}, {-2, 3, -4}, {-2, 0, 5}, {0, 2, 5}}};
    const auto same = [](DRW_Coord a, DRW_Coord b) {
        return nearDxfValue(a.x, b.x) && nearDxfValue(a.y, b.y) && nearDxfValue(a.z, b.z);
    };
    const std::array<DRW::ETYPE, 9> types {{DRW::DIMLINEAR, DRW::DIMALIGNED, DRW::DIMANGULAR,
        DRW::DIMDIAMETRIC, DRW::DIMRADIAL, DRW::DIMANGULAR3P, DRW::DIMORDINATE, DRW::DIMARC, DRW::DIMRADIAL}};
    bool valid = data.mBlock->ent.size() == 37u;
    int id = 0;
    for (auto* entity : data.mBlock->ent) {
        if (id == 36) {
            const auto* following = dynamic_cast<DRW_Line*>(entity);
            const bool matches = following != nullptr
                && nearDxfValue(following->basePoint.x, 901)
                && nearDxfValue(following->basePoint.y, 902)
                && nearDxfValue(following->basePoint.z, 903)
                && nearDxfValue(following->secPoint.x, 904)
                && nearDxfValue(following->secPoint.y, 905)
                && nearDxfValue(following->secPoint.z, 906);
            if (!matches)
                std::cerr << "DIMENSION following LINE sentinel not retained\n";
            valid = matches && valid;
            ++id;
            continue;
        }
        const int normal = id / 9, kind = id % 9;
        auto* dimension = dynamic_cast<DRW_Dimension*>(entity);
        if (normal >= 4 || !dimension) return false;
        const int subtype = kind == 7 ? 5 : kind == 8 ? 4 : kind;
        const int userPositioned = normal % 2 == 1 && kind < 7 ? 128 : 0;
        const int expectedFlags = 32 | subtype | (kind == 6 ? 64 : 0)
            | userPositioned;
        const DRW_Coord expectedTextPoint = applyExtrusion
            ? worldText[normal] : DRW_Coord{2, 3, 4};
        bool matches = dimension->eType == types[kind]
            && dimension->type == expectedFlags
            && dimension->getText() == "F" + std::to_string(normal) + "-" + std::to_string(kind)
            && same(dimension->getExtrusion(), normals[normal])
            && same(dimension->getTextPoint(), expectedTextPoint)
            && same(dimension->getDefPoint(), dimensionFrameWcs(normal, {3, 8, 4}));
        if (applyExtrusion) {
            matches = matches
                && same(dimension->getTextPoint(), worldText[normal]);
        } else {
            DRW_Insert basis;
            basis.extPoint = dimension->getExtrusion();
            matches = matches && same(referenceInsertTransform(
                dimension->getTextPoint(), {0, 0, 0}, basis),
                worldText[normal]);
        }
        const auto first = dimensionFrameWcs(normal, {1, 2, 4});
        const auto second = dimensionFrameWcs(normal, {7, 6, 4});
        const auto circle = dimensionFrameWcs(normal, {4, 5, 4});
        if (auto* aligned = dynamic_cast<DRW_DimAligned*>(dimension)) {
            const DRW_Coord expectedClonePoint = applyExtrusion
                ? dimensionFrameWcs(normal, {1, -2, 4})
                : DRW_Coord{1, -2, 4};
            matches = matches && same(aligned->getClonepoint(), expectedClonePoint)
                && same(aligned->getDef1Point(), first) && same(aligned->getDef2Point(), second);
        } else if (auto* angular = dynamic_cast<DRW_DimAngular*>(dimension)) {
            const DRW_Coord expectedDimPoint = applyExtrusion
                ? dimensionFrameWcs(normal, {5, 6, 4})
                : DRW_Coord{5, 6, 4};
            matches = matches && same(angular->getFirstLine1(), first)
                && same(angular->getFirstLine2(), second) && same(angular->getSecondLine1(), circle)
                && same(angular->getDimPoint(), expectedDimPoint);
        } else if (auto* angular = dynamic_cast<DRW_DimAngular3p*>(dimension)) {
            matches = matches && same(angular->getFirstLine(), first)
                && same(angular->getSecondLine(), second)
                && same(angular->getVertexPoint(), circle);
        } else if (auto* large = dynamic_cast<DRW_DimLargeRadial*>(dimension)) {
            matches = matches && same(large->getChordPoint(), circle)
                && same(large->overrideCenterPoint, dimensionFrameWcs(normal, {2, 4, 4}))
                && same(large->jogPoint, dimensionFrameWcs(normal, {6, 7, 4})) && large->jogAngle == .75;
        } else if (auto* radial = dynamic_cast<DRW_DimRadial*>(dimension)) {
            matches = matches && same(radial->getDiameterPoint(), circle);
        } else if (auto* diametric = dynamic_cast<DRW_DimDiametric*>(dimension)) {
            matches = matches && same(diametric->getDiameter1Point(), circle);
        } else if (auto* ordinate = dynamic_cast<DRW_DimOrdinate*>(dimension)) {
            matches = matches && same(ordinate->getFirstLine(), first) && same(ordinate->getSecondLine(), second);
        } else if (auto* arc = dynamic_cast<DRW_DimArc*>(dimension)) {
            matches = matches && same(arc->getExtLine1(), first) && same(arc->getExtLine2(), second)
                && same(arc->getArcCenter(), circle)
                && arc->arcStartAngle == .25 && arc->arcEndAngle == 1.75;
        }
        bool pictureFound = false;
        for (const auto* block : data.blocks) {
            if (block->name != dimension->getName()) continue;
            const auto* line = block->ent.size() == 1u ? dynamic_cast<DRW_Line*>(block->ent.front()) : nullptr;
            pictureFound = line && same(line->basePoint, {100.0 + id, 200, 300});
        }
        matches = matches && pictureFound;
        if (!matches)
            std::cerr << "DIMENSION frame F" << normal << '-' << kind
                      << " not retained\n";
        valid = matches && valid;
        ++id;
    }
    return valid;
}

bool verifyDimensionFrameFile(const std::filesystem::path& path, bool applyExtrusion) {
    dx_data data;
    DimensionFrameCapture capture(data);
    const auto name = path.string();
    dxfRW reader(name.c_str());
    return reader.read(&capture, applyExtrusion)
        && dimensionFrameMatches(data, applyExtrusion);
}

bool runDxfDimensionFrames(bool binary, const std::filesystem::path& directory, bool keepOutput) {
    const auto encoding = binary ? "binary" : "ascii";
    const auto input = directory / (std::string("libdxfrw-dimension-frames-") + encoding + "-input.dxf");
    const auto expectedFlags = dimensionFrameExpectedWireFlags();
    bool valid = writeDimensionFrameLiteral(input, binary)
        && dimensionFrameWireFlagsMatch(input, binary, expectedFlags);
    for (bool applyExtrusion : {false, true}) {
        valid = verifyDimensionFrameFile(input, applyExtrusion) && valid;
        dx_data data;
        DimensionFrameCapture capture(data);
        const auto name = input.string();
        dxfRW reader(name.c_str());
        bool matches = reader.read(&capture, applyExtrusion);
        const auto output = directory / (std::string("libdxfrw-dimension-frames-") + encoding
            + (applyExtrusion ? "-ext-output.dxf" : "-raw-output.dxf"));
        dx_iface writer;
        matches = writer.fileExport(output.string(), DRW::AC1027, binary, &data, false)
            && dimensionFrameWireFlagsMatch(output, binary, expectedFlags)
            && dimensionFrameMatches(data, applyExtrusion)
            && verifyDimensionFrameFile(output, applyExtrusion) && matches;
        valid = matches && valid;
        if (!keepOutput) { std::error_code ec; std::filesystem::remove(output, ec); }
    }
    if (!keepOutput) { std::error_code ec; std::filesystem::remove(input, ec); }
    return valid;
}

bool writeArcDimensionFlagLiteral(const std::filesystem::path& path, bool binary) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags;
    if (binary) tags = std::make_unique<dxfWriterBinary>(&stream);
    else tags = std::make_unique<dxfWriterAscii>(&stream);
    tags->setVersion("AC1027", true);
    const auto point = [&](int code, DRW_Coord value) {
        tags->writeDouble(code, value.x); tags->writeDouble(code + 10, value.y);
        tags->writeDouble(code + 20, value.z);
    };
    tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1027");
    tags->writeString(0, "ENDSEC");
    tags->writeString(0, "SECTION"); tags->writeString(2, "BLOCKS");
    for (int id = 0; id != 4; ++id) {
        const auto name = "*D7AA_" + std::to_string(id);
        tags->writeString(0, "BLOCK"); tags->writeString(5, DRW::toHexStr(0xA700u + id));
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbBlockBegin"); tags->writeString(2, name);
        tags->writeInt16(70, 1); point(10, {0, 0, 0}); tags->writeString(3, name);
        tags->writeString(0, "LINE"); tags->writeString(5, DRW::toHexStr(0xA710u + id));
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbLine"); point(10, {100.0 + id, 200, 300});
        point(11, {101.0 + id, 202, 303});
        tags->writeString(0, "ENDBLK"); tags->writeString(5, DRW::toHexStr(0xA720u + id));
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbBlockEnd");
    }
    tags->writeString(0, "ENDSEC");
    tags->writeString(0, "SECTION"); tags->writeString(2, "ENTITIES");
    for (int id = 0; id != 4; ++id) {
        tags->writeString(0, "ARC_DIMENSION"); tags->writeString(5, DRW::toHexStr(0xA730u + id));
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbDimension"); tags->writeInt16(280, 0);
        tags->writeString(2, "*D7AA_" + std::to_string(id));
        point(10, {10.0 + id, 11, 12}); point(11, {13.0 + id, 14, 15});
        tags->writeInt16(70, 37); tags->writeString(1, "A7AA-" + std::to_string(id));
        tags->writeInt16(71, 5); tags->writeString(3, "STANDARD");
        tags->writeString(100, "AcDbArcDimension");
        point(13, {20.0 + id, 21, 22}); point(14, {30.0 + id, 31, 32});
        point(15, {40.0 + id, 41, 42});
        // Literal ODA §20.4.19 mapping, independent of writeArcDimension:
        // subclass70 is partial, subclass71 is leader presence. Inactive
        // leader coordinates remain stored data, not extension-point aliases.
        tags->writeInt16(70, id / 2); tags->writeDouble(40, .25);
        tags->writeDouble(41, 1.75); tags->writeInt16(71, id % 2);
        point(16, {50.0 + id, 51, 52}); point(17, {60.0 + id, 61, 62});
    }
    tags->writeString(0, "LINE"); tags->writeString(5, "A740");
    tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
    tags->writeString(100, "AcDbLine"); point(10, {71, 72, 73}); point(11, {74, 75, 76});
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

bool arcDimensionFlagsMatch(dx_data& data, int expectedArcSymbol = 0) {
    const auto same = [](DRW_Coord a, DRW_Coord b) {
        return nearDxfValue(a.x, b.x) && nearDxfValue(a.y, b.y) && nearDxfValue(a.z, b.z);
    };
    if (data.mBlock->ent.size() != 5u) return false;
    int id = 0;
    bool valid = true;
    for (const auto* entity : data.mBlock->ent) {
        if (id == 4) {
            const auto* line = dynamic_cast<const DRW_Line*>(entity);
            return line && same(line->basePoint, {71, 72, 73})
                && same(line->secPoint, {74, 75, 76}) && valid;
        }
        const auto* arc = dynamic_cast<const DRW_DimArc*>(entity);
        bool matches = arc && arc->eType == DRW::DIMARC
            && arc->getText() == "A7AA-" + std::to_string(id)
            && arc->type == 37 && arc->getAlign() == 5
            && arc->isPartial == (id / 2 != 0) && arc->hasLeader == (id % 2 != 0)
            && arc->arcSymbol == expectedArcSymbol
            && nearDxfValue(arc->arcStartAngle, .25) && nearDxfValue(arc->arcEndAngle, 1.75)
            && same(arc->getDefPoint(), {10.0 + id, 11, 12})
            && same(arc->getTextPoint(), {13.0 + id, 14, 15})
            && same(arc->getExtLine1(), {20.0 + id, 21, 22})
            && same(arc->getExtLine2(), {30.0 + id, 31, 32})
            && same(arc->getArcCenter(), {40.0 + id, 41, 42})
            && same(arc->getLeaderPt1(), {50.0 + id, 51, 52})
            && same(arc->leaderPt2, {60.0 + id, 61, 62});
        bool pictureFound = false;
        if (arc) for (const auto* block : data.blocks) {
            if (block->name != "*D7AA_" + std::to_string(id)) continue;
            const auto* line = block->ent.size() == 1u ? dynamic_cast<const DRW_Line*>(block->ent.front()) : nullptr;
            pictureFound = line && same(line->basePoint, {100.0 + id, 200, 300});
        }
        matches = matches && pictureFound;
        if (!matches) std::cerr << "ARC_DIMENSION flags/coordinates A7AA-" << id << " not retained\n";
        valid = matches && valid;
        ++id;
    }
    return false;
}

bool verifyArcDimensionFlagFile(const std::filesystem::path& path) {
    bool valid = true;
    for (bool applyExtrusion : {false, true}) {
        dx_data data;
        DimensionFrameCapture capture(data);
        const auto name = path.string();
        dxfRW reader(name.c_str());
        const bool matches = reader.read(&capture, applyExtrusion) && arcDimensionFlagsMatch(data);
        valid = matches && valid;
    }
    return valid;
}

bool runDxfArcDimensionFlags(bool binary, const std::filesystem::path& directory, bool keepOutput) {
    const auto encoding = binary ? "binary" : "ascii";
    const auto input = directory / (std::string("libdxfrw-arc-dimension-flags-") + encoding + "-input.dxf");
    bool valid = writeArcDimensionFlagLiteral(input, binary) && verifyArcDimensionFlagFile(input);
    for (bool applyExtrusion : {false, true}) {
        dx_data data;
        DimensionFrameCapture capture(data);
        const auto name = input.string();
        dxfRW reader(name.c_str());
        const bool parsed = reader.read(&capture, applyExtrusion);
        // Public arcSymbol is retained API state, not either wire flag. Its
        // non-Boolean value must neither change the flags nor reject export.
        int apiId = 0;
        for (auto* entity : data.mBlock->ent) {
            if (auto* arc = dynamic_cast<DRW_DimArc*>(entity)) {
                arc->arcSymbol = 3;
                arc->isPartial = apiId / 2 != 0;
                arc->hasLeader = apiId % 2 != 0;
                ++apiId;
            }
        }
        const auto output = directory / (std::string("libdxfrw-arc-dimension-flags-") + encoding
            + (applyExtrusion ? "-ext-output.dxf" : "-raw-output.dxf"));
        dx_iface writer;
        const bool exported = writer.fileExport(output.string(), DRW::AC1027, binary, &data, false);
        const bool matches = parsed && exported && arcDimensionFlagsMatch(data, 3)
            && verifyArcDimensionFlagFile(output);
        const auto outputBytes = [&]() {
            std::ifstream saved(output, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>{saved},
                               std::istreambuf_iterator<char>{});
        };
        const auto beforeRejection = outputBytes();
        dx_iface unsupportedWriter;
        const bool rejectedR12 = !unsupportedWriter.fileExport(output.string(),
            DRW::AC1009, binary, &data, false);
        valid = matches && rejectedR12 && !beforeRejection.empty()
            && outputBytes() == beforeRejection && arcDimensionFlagsMatch(data, 3)
            && verifyArcDimensionFlagFile(output) && valid;
        if (!keepOutput) { std::error_code ec; std::filesystem::remove(output, ec); }
    }
    if (!keepOutput) { std::error_code ec; std::filesystem::remove(input, ec); }
    return valid;
}

class LtypeAreaInterface final : public dx_iface {
public:
    explicit LtypeAreaInterface(dwgRW* writer = nullptr) : writer_(writer) {
        cData = &data_;
        currentBlock = data_.mBlock;
        line.basePoint = {11, 12, 13};
        line.secPoint = {21, 22, 23};
    }
    void writeHeader(DRW_Header&) override {}
    void writeLTypes() override {
        registered = writer_ != nullptr && writer_->addLType(&lineType);
        registeredHandle = lineType.handle;
    }
    void writeEntities() override {
        wroteLine = writer_ != nullptr && writer_->writeLine(&line);
    }
    void addLType(const DRW_LType& value) override {
        if (value.name == "LTYPE_AREA")
            captured.push_back(value);
    }
    void addLine(const DRW_Line& value) override { lines.push_back(value); }

    DRW_LType lineType;
    DRW_Line line;
    bool registered = false;
    bool wroteLine = false;
    std::uint32_t registeredHandle = 0;
    std::vector<DRW_LType> captured;
    std::vector<DRW_Line> lines;
private:
    dwgRW* writer_;
    dx_data data_;
};

bool runDwgLtypeTextAreaContract(const std::filesystem::path& directory,
                               bool keepOutput) {
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream stream(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>{stream},
                           std::istreambuf_iterator<char>{});
    };
    const auto matches = [](const DRW_LType& object,
                             const std::vector<std::string>& texts) {
        if (object.segments.size() != texts.size())
            return false;
        for (std::size_t i = 0; i < texts.size(); ++i)
            if (object.segments[i].text != texts[i])
                return false;
        return true;
    };
    const auto readFile = [&matches](const std::filesystem::path& path,
                                      const std::vector<std::string>& texts) {
        dwgRW reader(path.string().c_str());
        LtypeAreaInterface sink;
        return reader.read(&sink, false) && sink.captured.size() == 1u
            && matches(sink.captured.front(), texts) && sink.lines.size() == 1u
            && sink.lines.front().basePoint.x == 11
            && sink.lines.front().secPoint.z == 23;
    };
    bool valid = true;
    for (const auto version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                               DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        const auto path = directory / ("libdxfrw-ltype-area-"
            + std::to_string(version) + ".dwg");
        for (const std::vector<std::string>& texts : {
                 std::vector<std::string>{"A", ""}, {"", "B"}, {"", "", ""},
                 {"A", std::string(253, 'B')}, {std::string(255, 'B')}}) {
            dwgRW writer(path.string().c_str());
            LtypeAreaInterface source(&writer);
            source.lineType = ltype_area_test::make(texts);
            const bool result = writer.write(&source, version, true)
                && source.registered && source.wroteLine
                && matches(source.lineType, texts) && readFile(path, texts);
            if (!result)
                std::cerr << "LTYPE fixed-area file failed version " << version
                          << " text count " << texts.size() << '\n';
            valid = result && valid;
        }
        {
            dwgRW writer(path.string().c_str());
            LtypeAreaInterface source(&writer);
            source.lineType = ltype_area_test::make({"unused text"});
            source.lineType.segments[0].shapeFlags = 4;
            source.lineType.segments[0].complexShapeCode = 17;
            const bool wrote = writer.write(&source, version, true)
                && source.registered && source.wroteLine;
            dwgRW reader(path.string().c_str());
            LtypeAreaInterface sink;
            const bool read = reader.read(&sink, false)
                && sink.captured.size() == 1u
                && sink.captured.front().segments.size() == 1u
                && sink.captured.front().segments[0].shapeFlags == 4
                && sink.captured.front().segments[0].complexShapeCode == 17
                && sink.captured.front().segments[0].text.empty();
            if (!wrote || !read)
                std::cerr << "LTYPE shape-flag file roundtrip failed version "
                          << version << '\n';
            valid = wrote && read && valid;
        }
        for (const std::vector<std::string>& texts : {
                 std::vector<std::string>{"A", std::string(254, 'B')},
                 {std::string(256, 'B')}, {std::string("A\0B", 3u)}}) {
            const std::string sentinel = "unchanged rejected LTYPE destination";
            {
                std::ofstream stream(path, std::ios::binary | std::ios::trunc);
                stream << sentinel;
                if (!stream)
                    return false;
            }
            dwgRW writer(path.string().c_str());
            LtypeAreaInterface source(&writer);
            source.lineType = ltype_area_test::make(texts);
            source.lineType.handle = 0xB100u;
            source.line.handle = 0xB200u;
            const bool rejected = !writer.write(&source, version, true)
                && source.registered && !source.wroteLine
                // Registration succeeded before encoding failed. Whole-file
                // destination atomicity does not roll back caller mutations
                // from successful DWG registrations; the suffix is untouched.
                && source.lineType.handle == source.registeredHandle
                && source.registeredHandle != DRW::NoHandle
                && source.line.handle == 0xB200u
                && matches(source.lineType, texts) && readBytes(path) == sentinel;
            std::vector<std::string> corrected(texts.size());
            corrected.front() = "retry";
            for (std::size_t i = 0; i < corrected.size(); ++i)
                source.lineType.segments[i].text = corrected[i];
            const bool retried = writer.write(&source, version, true)
                && source.registered && source.wroteLine
                && readFile(path, corrected);
            if (!rejected || !retried)
                std::cerr << "LTYPE fixed-area rejection/retry failed version "
                          << version << '\n';
            valid = rejected && retried && valid;
        }
        if (!keepOutput) {
            std::error_code ec;
            std::filesystem::remove(path, ec);
        }
    }
    return valid;
}

std::vector<DRW_Hatch::GradientStop> makeHatchGradientCmcStops();

class HatchGradientEncoderProbe final : public DRW_Hatch {
public:
    bool encodeEntity(DRW::Version version, dwgBufferW& body,
                      dwgBufferW& handles,
                      dwgBufferW *strings = nullptr) {
        return encodeEntityWithStops(
            version, body, handles, makeHatchGradientCmcStops(), strings);
    }

    bool encodeEntityWithStops(
            DRW::Version version, dwgBufferW& body, dwgBufferW& handles,
            const std::vector<DRW_Hatch::GradientStop>& stops,
            dwgBufferW *strings = nullptr) {
        handle = 0xF101u;
        name = "SOLID";
        solid = 1;
        associative = 0;
        isGradient = 1;
        gradName = "LINEAR";
        gradColors = stops;
        return DRW_Hatch::encodeDwg(version, &body, 0, strings, &handles)
            && body.isGood() && handles.isGood();
    }

    bool encodeGradientAndSentinel(DRW::Version version, dwgBufferW& body,
                                   dwgBufferW& strings) const {
        encodeDwgGradientData(version, &body, &strings);
        body.putBitLong(0x5Au);
        return body.isGood() && strings.isGood();
    }

    bool parseCommonForTest(DRW::Version version, dwgBuffer& body,
                            dwgBuffer* strings = nullptr,
                            std::uint32_t handleBits = 0) {
        return DRW_Entity::parseDwg(version, &body, strings, handleBits);
    }

    bool parseEntityForTest(DRW::Version version, dwgBuffer& body,
                            std::uint32_t handleBits = 0) {
        return DRW_Hatch::parseDwg(version, &body, handleBits);
    }
};

class HatchGradientDwgControl final : public dx_iface {
public:
    HatchGradientDwgControl(dwgRW* writer,
                            std::vector<DRW_Hatch::GradientStop> stops)
        : writer_(writer), stops_(std::move(stops)) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    HatchGradientDwgControl(dxfRW* writer,
                            std::vector<DRW_Hatch::GradientStop> stops,
                            int)
        : dxfWriter_(writer), stops_(std::move(stops)) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeAppId() override {}
    void writeEntities() override {
        if (writer_ == nullptr && dxfWriter_ == nullptr)
            return;
        DRW_Hatch hatch;
        hatch.name = "SOLID";
        hatch.solid = 1;
        hatch.isGradient = 1;
        hatch.gradName = "LINEAR";
        hatch.gradColors = stops_;
        auto loop = std::make_shared<DRW_HatchLoop>(2);
        auto boundary = std::make_shared<DRW_LWPolyline>();
        boundary->flags = 1;
        boundary->addVertex(DRW_Vertex2D(0.0, 0.0, 0.0));
        boundary->addVertex(DRW_Vertex2D(10.0, 0.0, 0.0));
        boundary->addVertex(DRW_Vertex2D(10.0, 10.0, 0.0));
        boundary->addVertex(DRW_Vertex2D(0.0, 10.0, 0.0));
        loop->objlist.push_back(boundary);
        loop->update();
        hatch.appendLoop(loop);
        if (writer_ != nullptr)
            wroteHatch = writer_->writeHatch(&hatch) && hatch.handle != 0;
        else
            wroteHatch = dxfWriter_->writeHatch(&hatch);

        if (dxfWriter_ != nullptr) {
            wroteFollowingLine = true;
            return;
        }

        DRW_Line sentinel;
        sentinel.basePoint = {101.0, 102.0, 103.0};
        sentinel.secPoint = {104.0, 105.0, 106.0};
        wroteFollowingLine = writer_->writeLine(&sentinel)
            && sentinel.handle != 0;
    }

    void addHatch(const DRW_Hatch* hatch) override {
        if (hatch != nullptr) {
            ++readHatchCount;
            readIsGradient = hatch->isGradient == 1;
            readGradientName = hatch->gradName;
            for (const auto& stop : hatch->gradColors) {
                readStops.emplace_back(stop.value, stop.rgb, stop.aciColor,
                                       stop.colorMethod, stop.colorName,
                                       stop.colorBookName);
                readOpaqueStops.emplace_back(
                    stop.hasOpaqueDwgCmcRaw(),
                    stop.opaqueDwgCmcSourceVersion(),
                    stop.opaqueDwgCmcIndex(),
                    stop.opaqueDwgCmcPackedColor(),
                    stop.opaqueDwgCmcFlags());
            }
        }
        dx_iface::addHatch(hatch);
    }

    void addLine(const DRW_Line& line) override {
        ++readLineCount;
        readLineStart = line.basePoint;
        readLineEnd = line.secPoint;
        dx_iface::addLine(line);
    }

    void setStops(std::vector<DRW_Hatch::GradientStop> stops) {
        stops_ = std::move(stops);
    }

    const dx_data& data() const { return data_; }

    bool wroteHatch {false};
    bool wroteFollowingLine {false};
    std::size_t readHatchCount {0};
    std::size_t readLineCount {0};
    bool readIsGradient {false};
    std::string readGradientName;
    std::vector<std::tuple<double, int, int, std::uint8_t,
                           std::string, std::string>> readStops;
    std::vector<std::tuple<bool, DRW::Version, std::uint16_t, std::int32_t,
                           std::uint8_t>> readOpaqueStops;
    DRW_Coord readLineStart;
    DRW_Coord readLineEnd;

private:
    dwgRW* writer_ {nullptr};
    dxfRW* dxfWriter_ {nullptr};
    std::vector<DRW_Hatch::GradientStop> stops_;
    dx_data data_;
};

std::vector<DRW_Hatch::GradientStop> makeHatchGradientCmcStops() {
    return {{0.0, 0x00A600, 0, 0xC2u, "C2 color"},
            {1.0, -1, 255, 0xC3u, "", "C3 book"}};
}

std::vector<DRW_Hatch::GradientStop>
makeHatchGradientByLayerByBlockStops() {
    return {{0.0, -1, 256, 0xC0u}, {1.0, -1, 0, 0xC1u}};
}

std::vector<DRW_Hatch::GradientStop>
makeHatchGradientOpaqueCmcStops(
        DRW::Version sourceVersion = DRW::AC1018) {
    std::vector<DRW_Hatch::GradientStop> stops {
        {0.0, -1, 0, 0xC5u, "opaque-name", "opaque-book"},
        {1.0, -1, 0, 0xC8u}};
    // Locally generated raw words exercise preservation only. They do not
    // establish the producer semantics of either color-method byte.
    stops[0].setOpaqueDwgCmcRaw(sourceVersion,
        0u, static_cast<std::int32_t>(0xC5000007u), 0x03u);
    stops[1].setOpaqueDwgCmcRaw(sourceVersion,
        0u, static_cast<std::int32_t>(0xC8ABCDEFu), 0u);
    return stops;
}

struct HatchSplineBoundaryLiteral {
    std::vector<std::uint8_t> bytes;
    std::uint64_t bodyEndBit {0};
    std::uint64_t sentinelBit {0};
    std::vector<double> weights;
    bool hasFitData {false};
};

bool makeHatchSplineBoundaryLiteral(
        DRW::Version version, const std::vector<double>& weights,
        bool truncateFinalWeight, HatchSplineBoundaryLiteral& literal) {
    if (weights.size() != 3u || version < DRW::AC1018)
        return false;

    dwgBufferW body;
    body.putBitLong(2); // two boundary paths
    body.putBitLong(0); // first path: edge path, not polyline
    body.putBitLong(2); // spline edge followed by a closing line
    body.putRawChar8(4); // ODA §20.4.75: spline edge
    body.putBitLong(2); // degree
    body.putBit(1);     // rational
    body.putBit(0);     // non-periodic
    body.putBitLong(6); // knot count
    body.putBitLong(3); // control count
    for (double knot : {0.0, 0.0, 0.0, 1.0, 1.0, 1.0})
        body.putBitDouble(knot);

    const std::array<DRW_Coord, 3> controls {{
        DRW_Coord(1.0, 0.0), DRW_Coord(1.0, 1.0), DRW_Coord(0.0, 1.0)}};
    for (std::size_t i = 0; i != controls.size(); ++i) {
        body.put2RawDouble(controls[i]);
        if (!truncateFinalWeight || i + 1u != controls.size())
            body.putBitDouble(weights[i]);
    }

    literal.hasFitData = version > DRW::AC1021;
    literal.weights = weights;
    if (version > DRW::AC1021 && !truncateFinalWeight) {
      body.putBitLong(literal.hasFitData ? 1 : 0); // R24 fit-point count
      if (literal.hasFitData)
        body.put2RawDouble(DRW_Coord(0.5, 0.5));
      body.put2RawDouble(literal.hasFitData ? DRW_Coord(0.0, 1.0)
                                            : DRW_Coord()); // start tangent
      body.put2RawDouble(literal.hasFitData ? DRW_Coord(-1.0, 0.0)
                                            : DRW_Coord()); // end tangent
    }

    if (!truncateFinalWeight) {
      body.putRawChar8(1); // following line edge
      body.put2RawDouble(DRW_Coord(0.0, 1.0));
      body.put2RawDouble(DRW_Coord(1.0, 0.0));
      body.putBitLong(0); // no source-boundary handles for path one

      body.putBitLong(1); // second path: external edge path, distinct flags
      body.putBitLong(1); // one line edge
      body.putRawChar8(1);
      body.put2RawDouble(DRW_Coord(2.0, 3.0));
      body.put2RawDouble(DRW_Coord(4.0, 5.0));
      body.putBitLong(0); // no source-boundary handles for path two
    }

    literal.bodyEndBit = body.bitCount();
    literal.sentinelBit = literal.bodyEndBit;
    body.putRawChar8(0xA5u);
    literal.bytes = body.data();
    return body.isGood() && literal.bodyEndBit != 0u &&
           literal.bytes.size() >
               static_cast<std::size_t>(literal.sentinelBit / 8u);
}

class HatchSplineBoundaryProbe final : public DRW_Hatch {
public:
  bool parseBoundaryForTest(DRW::Version version, dwgBuffer &body,
                            std::uint64_t bodyEndBit) {
    if (bodyEndBit > std::numeric_limits<std::uint32_t>::max())
      return false;
    resetDwgState();
    objSize = static_cast<std::uint32_t>(bodyEndBit);
    dwgDataEndBit = bodyEndBit;
    std::uint32_t totalBoundItems = 0;
    std::vector<std::uint32_t> boundaryHandleCounts;
    bool havePixelSize = false;
    return parseDwgBoundaryData(version, &body, totalBoundItems,
                                boundaryHandleCounts, havePixelSize) &&
           boundaryHandleCounts.size() == looplist.size() &&
           totalBoundItems == 0u && !havePixelSize;
  }
};

class HatchSplineDwgEncodeProbe final : public DRW_Hatch {
public:
  bool encodeForTest(DRW::Version version, dwgBufferW &body) {
    return DRW_Hatch::encodeDwg(version, &body, 0, nullptr, nullptr);
  }
  bool encodeBoundaryForTest(const DRW_Hatch &source, DRW::Version version,
                             dwgBufferW &body) {
    looplist = source.looplist;
    return encodeDwgBoundaryData(version, &body, true);
  }
};

bool independentHatchSplineBoundaryFieldsMatch(
    const HatchSplineBoundaryLiteral &literal, DRW::Version version) {
  IndependentBitReader wire(literal.bytes, 0u);
  std::uint32_t value = 0;
  std::uint8_t flag = 0;
  if (!wire.readBitLong(value) || value != 2u || !wire.readBitLong(value) ||
      value != 0u || !wire.readBitLong(value) || value != 2u ||
      !wire.readRawByte(flag) || flag != 4u || !wire.readBitLong(value) ||
      value != 2u || !wire.readBit(flag) || flag != 1u || !wire.readBit(flag) ||
      flag != 0u || !wire.readBitLong(value) || value != 6u ||
      !wire.readBitLong(value) || value != 3u)
    return false;

  for (double expected : {0.0, 0.0, 0.0, 1.0, 1.0, 1.0}) {
    double actual = 0.0;
    if (!wire.readBitDouble(actual) || actual != expected)
      return false;
  }
  const std::array<DRW_Coord, 3> controls{
      {DRW_Coord(1.0, 0.0), DRW_Coord(1.0, 1.0), DRW_Coord(0.0, 1.0)}};
  for (std::size_t i = 0; i != controls.size(); ++i) {
    double x = 0.0, y = 0.0, weight = 0.0;
    if (!wire.readRawDouble(x) || !wire.readRawDouble(y) ||
        x != controls[i].x || y != controls[i].y)
      return false;
    if (literal.sentinelBit == wire.position())
      return false;
    if (!wire.readBitDouble(weight))
      return literal.sentinelBit == wire.position() &&
             i == controls.size() - 1u;
    if (weight != literal.weights[i])
      return false;
  }

  if (version > DRW::AC1021) {
    if (!wire.readBitLong(value) || value != (literal.hasFitData ? 1u : 0u))
      return false;
    if (literal.hasFitData) {
      for (double expected : {0.5, 0.5}) {
        double actual = 0.0;
        if (!wire.readRawDouble(actual) || actual != expected)
          return false;
      }
    }
    const std::array<double, 4> tangents = literal.hasFitData
        ? std::array<double, 4>{{0.0, 1.0, -1.0, 0.0}}
        : std::array<double, 4>{{0.0, 0.0, 0.0, 0.0}};
    for (double expected : tangents) {
      double actual = 0.0;
      if (!wire.readRawDouble(actual) || actual != expected)
        return false;
    }
  }
  return true;
}

bool hatchSplineMatches(const DRW_Hatch &hatch,
                        const std::vector<double> &weights, bool hasFitData,
                        bool expectLegacyMirror,
                        bool expectFollowingLoop = false,
                        bool expectRational = true) {
  if (hatch.looplist.size() != (expectFollowingLoop ? 2u : 1u) ||
      !hatch.looplist[0] || hatch.looplist[0]->objlist.size() != 2u)
    return false;
  const auto *spline =
      dynamic_cast<const DRW_Spline *>(hatch.looplist[0]->objlist[0].get());
  const auto *closing =
      dynamic_cast<const DRW_Line *>(hatch.looplist[0]->objlist[1].get());
  const DRW_Line *nextLoop = nullptr;
  if (expectFollowingLoop) {
    if (!hatch.looplist[1] || hatch.looplist[1]->objlist.size() != 1u)
      return false;
    nextLoop =
        dynamic_cast<const DRW_Line *>(hatch.looplist[1]->objlist[0].get());
  }
  if (spline == nullptr || closing == nullptr ||
      (expectFollowingLoop && nextLoop == nullptr) || spline->degree != 2 ||
      (expectFollowingLoop &&
       (hatch.looplist[0]->type != 0 || hatch.looplist[1]->type != 1)) ||
      spline->flags != (expectRational ? 4 : 0) ||
      spline->knotslist != std::vector<double>({0, 0, 0, 1, 1, 1}) ||
      spline->weightlist !=
          (expectRational ? weights : std::vector<double>{}) ||
      spline->controllist.size() != 3u ||
      spline->fitlist.size() != (hasFitData ? 1u : 0u))
    return false;

  const std::array<DRW_Coord, 3> expectedControls{
      {DRW_Coord(1.0, 0.0), DRW_Coord(1.0, 1.0), DRW_Coord(0.0, 1.0)}};
  for (std::size_t i = 0; i != expectedControls.size(); ++i) {
    const DRW_Coord *point = spline->controllist[i].get();
    if (point == nullptr || point->x != expectedControls[i].x ||
        point->y != expectedControls[i].y ||
        (expectLegacyMirror && point->z != (expectRational ? weights[i] : 0.0)))
      return false;
  }
  if (hasFitData &&
      (!spline->fitlist.front() || spline->fitlist.front()->x != 0.5 ||
       spline->fitlist.front()->y != 0.5 || spline->tgStart.x != 0.0 ||
       spline->tgStart.y != 1.0 || spline->tgEnd.x != -1.0 ||
       spline->tgEnd.y != 0.0))
    return false;
  return closing->basePoint.x == 0.0 && closing->basePoint.y == 1.0 &&
         closing->secPoint.x == 1.0 && closing->secPoint.y == 0.0 &&
         (!expectFollowingLoop ||
          (nextLoop->basePoint.x == 2.0 && nextLoop->basePoint.y == 3.0 &&
           nextLoop->secPoint.x == 4.0 && nextLoop->secPoint.y == 5.0));
}

bool scanHatchSplineDxfWeights(const std::filesystem::path &path, bool binary,
                               const std::vector<double> &weights) {
  std::ifstream input(path, std::ios::binary);
  if (!input)
    return false;
  if (binary)
    input.seekg(22);
  std::unique_ptr<dxfReader> reader;
  if (binary)
    reader = std::make_unique<dxfReaderBinary>(&input);
  else
    reader = std::make_unique<dxfReaderAscii>(&input);
  // The general DXF scan includes DIMSTYLE's historical group-code 340
  // name/reference ambiguity; mirror the library-level read scope.
  reader->setAllowDimstyleNames(true);
  reader->setAllowWideHandleLexemes(true);
  std::vector<double> actualWeights;
  std::vector<double> hatchElevations;
  std::vector<double> hatchGroup21Values;
  std::vector<std::string> recordNames;
  bool inHatch = false;
  std::size_t recordCount = 0;
  int code = 0;
  while (reader->readRec(&code)) {
    if (code == 0) {
      const std::string record = reader->getString();
      ++recordCount;
      recordNames.push_back(record);
      inHatch = record == "HATCH";
    } else if (inHatch && code == 42) {
      actualWeights.push_back(reader->getDouble());
    } else if (inHatch && code == 30) {
      hatchElevations.push_back(reader->getDouble());
    } else if (inHatch && code == 21) {
      hatchGroup21Values.push_back(reader->getDouble());
    }
  }
  const std::size_t zeroGroup21Count = static_cast<std::size_t>(
      std::count(hatchGroup21Values.begin(), hatchGroup21Values.end(), 0.0));
  const bool matches = actualWeights == weights &&
                       hatchElevations.size() == 1u &&
                       hatchElevations.front() == 0.0 && zeroGroup21Count == 1u;
  if (!matches) {
    std::cerr << "HATCH spline DXF wire census failed (binary=" << binary
              << ", records=" << recordCount
              << ", weights=" << actualWeights.size()
              << ", elevations=" << hatchElevations.size()
              << ", group21=" << hatchGroup21Values.size()
              << ", zero-group21=" << zeroGroup21Count << ")";
    for (double value : actualWeights)
      std::cerr << " weight=" << value;
    for (double value : hatchElevations)
      std::cerr << " elevation=" << value;
    for (const std::string &record : recordNames)
      std::cerr << " record=" << record;
    std::cerr << '\n';
  }
  return matches;
}

enum class HatchSplineWeightSourceMode {
  CanonicalOnly,
  LegacyZOnly,
  MatchingMirrors,
  UnmarkedControlZ,
  ConflictingMirrors
};

const char *hatchSplineWeightSourceName(HatchSplineWeightSourceMode mode) {
  switch (mode) {
  case HatchSplineWeightSourceMode::CanonicalOnly:
    return "canonical";
  case HatchSplineWeightSourceMode::LegacyZOnly:
    return "legacy-z";
  case HatchSplineWeightSourceMode::MatchingMirrors:
    return "matching";
  case HatchSplineWeightSourceMode::UnmarkedControlZ:
    return "unmarked-z";
  case HatchSplineWeightSourceMode::ConflictingMirrors:
    return "conflict";
  }
  return "invalid";
}

std::unique_ptr<DRW_Hatch>
makeHatchSplineDwgSource(const std::vector<double> &weights, bool hasFitData,
                         HatchSplineWeightSourceMode mode,
                         bool asMpolygon = false) {
  std::unique_ptr<DRW_Hatch> hatch;
  if (asMpolygon)
    hatch = std::make_unique<DRW_MPolygon>();
  else
    hatch = std::make_unique<DRW_Hatch>();
  hatch->name = "SOLID";
  hatch->solid = 1;
  hatch->associative = 0;
  hatch->basePoint = DRW_Coord(0.0, 0.0, 0.0);
  hatch->extPoint = DRW_Coord(0.0, 0.0, 1.0);
  auto loop = std::make_shared<DRW_HatchLoop>(0);
  auto spline = std::make_shared<DRW_Spline>();
  spline->degree = 2;
  spline->flags = mode == HatchSplineWeightSourceMode::CanonicalOnly ||
                          mode == HatchSplineWeightSourceMode::UnmarkedControlZ
                      ? 0
                      : 4;
  spline->knotslist = {0, 0, 0, 1, 1, 1};
  if (mode != HatchSplineWeightSourceMode::LegacyZOnly &&
      mode != HatchSplineWeightSourceMode::UnmarkedControlZ)
    spline->weightlist = weights;
  const std::array<DRW_Coord, 3> controls{
      {DRW_Coord(1.0, 0.0), DRW_Coord(1.0, 1.0), DRW_Coord(0.0, 1.0)}};
  for (std::size_t i = 0; i != controls.size(); ++i) {
    double legacyZ = 0.0;
    if (mode == HatchSplineWeightSourceMode::LegacyZOnly ||
        mode == HatchSplineWeightSourceMode::MatchingMirrors ||
        mode == HatchSplineWeightSourceMode::UnmarkedControlZ)
      legacyZ = weights[i];
    else if (mode == HatchSplineWeightSourceMode::ConflictingMirrors)
      legacyZ = weights[i] + 7.0;
    spline->controllist.push_back(
        std::make_shared<DRW_Coord>(controls[i].x, controls[i].y, legacyZ));
  }
  if (hasFitData) {
    spline->fitlist.push_back(std::make_shared<DRW_Coord>(0.5, 0.5));
    spline->tgStart = DRW_Coord(0.0, 1.0);
    spline->tgEnd = DRW_Coord(-1.0, 0.0);
  }
  loop->objlist.push_back(spline);
  auto closing = std::make_shared<DRW_Line>();
  closing->basePoint = DRW_Coord(0.0, 1.0);
  closing->secPoint = DRW_Coord(1.0, 0.0);
  loop->objlist.push_back(closing);
  loop->update();
  hatch->appendLoop(loop);
  return hatch;
}

bool hatchSplineSourceMatches(const DRW_Hatch &hatch,
                              const std::vector<double> &weights,
                              HatchSplineWeightSourceMode mode) {
  if (hatch.looplist.size() != 1u || !hatch.looplist.front() ||
      hatch.looplist.front()->objlist.size() != 2u)
    return false;
  const auto *spline = dynamic_cast<const DRW_Spline *>(
      hatch.looplist.front()->objlist.front().get());
  if (spline == nullptr || spline->controllist.size() != weights.size())
    return false;
  const bool hasCanonicalWeights =
      mode != HatchSplineWeightSourceMode::LegacyZOnly &&
      mode != HatchSplineWeightSourceMode::UnmarkedControlZ;
  const bool isRational = mode != HatchSplineWeightSourceMode::CanonicalOnly &&
                          mode != HatchSplineWeightSourceMode::UnmarkedControlZ;
  if (spline->flags != (isRational ? 4 : 0) ||
      (hasCanonicalWeights ? spline->weightlist != weights
                           : !spline->weightlist.empty()))
    return false;

  const std::array<DRW_Coord, 3> controls{
      {DRW_Coord(1.0, 0.0), DRW_Coord(1.0, 1.0), DRW_Coord(0.0, 1.0)}};
  for (std::size_t i = 0; i != controls.size(); ++i) {
    if (!spline->controllist[i] || spline->controllist[i]->x != controls[i].x ||
        spline->controllist[i]->y != controls[i].y)
      return false;
    double expectedZ = 0.0;
    if (mode == HatchSplineWeightSourceMode::LegacyZOnly)
      expectedZ = weights[i];
    else if (mode == HatchSplineWeightSourceMode::MatchingMirrors ||
             mode == HatchSplineWeightSourceMode::UnmarkedControlZ)
      expectedZ = weights[i];
    else if (mode == HatchSplineWeightSourceMode::ConflictingMirrors)
      expectedZ = weights[i] + 7.0;
    if (spline->controllist[i]->z != expectedZ)
      return false;
  }
  return true;
}

bool hatchSplineWriterRejectsInvalidWeights(const std::vector<double> &weights,
                                            bool partial) {
  auto source = makeHatchSplineDwgSource(
      weights, false, HatchSplineWeightSourceMode::CanonicalOnly);
  auto *spline = dynamic_cast<DRW_Spline *>(
      source->looplist.front()->objlist.front().get());
  if (spline == nullptr)
    return false;
  if (partial)
    spline->weightlist.pop_back();
  else
    spline->weightlist[1] = std::numeric_limits<double>::infinity();

  HatchSplineDwgEncodeProbe probe;
  probe.looplist = std::move(source->looplist);
  dwgBufferW output;
  return !probe.encodeForTest(DRW::AC1018, output) && output.bitCount() == 0u;
}

bool independentHatchSplineWriterBoundaryMatches(
    const dwgBufferW &encoded, DRW::Version version,
    const std::vector<double> &weights, bool hasFitData, bool expectRational) {
  IndependentBitReader wire(encoded.data(), 0u);
  std::uint32_t value = 0;
  std::uint8_t flag = 0;
  if (!wire.readBitLong(value) || value != 1u || !wire.readBitLong(value) ||
      value != 0u || !wire.readBitLong(value) || value != 2u ||
      !wire.readRawByte(flag) || flag != 4u || !wire.readBitLong(value) ||
      value != 2u || !wire.readBit(flag) ||
      flag != (expectRational ? 1u : 0u) || !wire.readBit(flag) || flag != 0u ||
      !wire.readBitLong(value) || value != 6u || !wire.readBitLong(value) ||
      value != 3u)
    return false;

  for (double expected : {0.0, 0.0, 0.0, 1.0, 1.0, 1.0}) {
    double actual = 0.0;
    if (!wire.readBitDouble(actual) || actual != expected)
      return false;
  }
  const std::array<DRW_Coord, 3> controls{
      {DRW_Coord(1.0, 0.0), DRW_Coord(1.0, 1.0), DRW_Coord(0.0, 1.0)}};
  for (std::size_t i = 0; i != controls.size(); ++i) {
    double x = 0.0, y = 0.0, weight = 0.0;
    if (!wire.readRawDouble(x) || !wire.readRawDouble(y) ||
        x != controls[i].x || y != controls[i].y)
      return false;
    if (expectRational && (!wire.readBitDouble(weight) || weight != weights[i]))
      return false;
  }

  if (hasFitData) {
    if (version <= DRW::AC1021 || !wire.readBitLong(value) || value != 1u)
      return false;
    for (double expected : {0.5, 0.5, 0.0, 1.0, -1.0, 0.0}) {
      double actual = 0.0;
      if (!wire.readRawDouble(actual) || actual != expected)
        return false;
    }
  } else if (version > DRW::AC1021) {
    if (!wire.readBitLong(value) || value != 0u)
      return false;
    for (double expected : {0.0, 0.0, 0.0, 0.0}) {
      double actual = 0.0;
      if (!wire.readRawDouble(actual) || actual != expected)
        return false;
    }
  }

  if (!wire.readRawByte(flag) || flag != 1u)
    return false;
  for (double expected : {0.0, 1.0, 1.0, 0.0}) {
    double actual = 0.0;
    if (!wire.readRawDouble(actual) || actual != expected)
      return false;
  }
  return wire.readBitLong(value) && value == 0u &&
         wire.position() == encoded.bitCount();
}

class HatchSplineDwgControl final : public dx_iface {
public:
  HatchSplineDwgControl(dwgRW *writer, std::unique_ptr<DRW_Hatch> hatch)
      : writer_(writer), hatch_(std::move(hatch)) {
    cData = &data_;
    currentBlock = data_.mBlock;
  }

  void writeHeader(DRW_Header &header) override { header.vars.clear(); }
  void writeBlocks() override {}
  void writeBlockRecords() override {}
  void writeLTypes() override {}
  void writeLayers() override {}
  void writeTextstyles() override {}
  void writeVports() override {}
  void writeDimstyles() override {}
  void writeAppId() override {}
  void writeEntities() override {
    if (writer_ == nullptr || hatch_ == nullptr)
      return;
    if (auto *mpolygon = dynamic_cast<DRW_MPolygon *>(hatch_.get())) {
      wroteMPolygon =
          writer_->writeMPolygon(mpolygon) && mpolygon->handle != DRW::NoHandle;
    } else {
      wroteHatch =
          writer_->writeHatch(hatch_.get()) && hatch_->handle != DRW::NoHandle;
    }
    DRW_Line following;
    following.basePoint = DRW_Coord(101.0, 102.0, 103.0);
    following.secPoint = DRW_Coord(104.0, 105.0, 106.0);
    wroteFollowing =
        writer_->writeLine(&following) && following.handle != DRW::NoHandle;
  }
  void addHatch(const DRW_Hatch *hatch) override {
    if (hatch != nullptr) {
      ++hatchCount;
      capturedHatch = std::make_unique<DRW_Hatch>(*hatch);
    }
    dx_iface::addHatch(hatch);
  }
  void addMPolygon(const DRW_MPolygon *polygon) override {
    if (polygon != nullptr) {
      ++mpolygonCount;
      capturedMPolygon = std::make_unique<DRW_MPolygon>(*polygon);
    }
    dx_iface::addMPolygon(polygon);
  }
  void addLine(const DRW_Line &line) override {
    ++lineCount;
    followingStart = line.basePoint;
    followingEnd = line.secPoint;
    dx_iface::addLine(line);
  }

  const dx_data &data() const { return data_; }
  dx_data &mutableData() { return data_; }
  const DRW_Hatch *sourceHatch() const { return hatch_.get(); }
  bool wroteHatch{false};
  bool wroteMPolygon{false};
  bool wroteFollowing{false};
  std::size_t hatchCount{0};
  std::size_t mpolygonCount{0};
  std::size_t lineCount{0};
  std::unique_ptr<DRW_Hatch> capturedHatch;
  std::unique_ptr<DRW_MPolygon> capturedMPolygon;
  DRW_Coord followingStart;
  DRW_Coord followingEnd;

private:
  dwgRW *writer_{nullptr};
  std::unique_ptr<DRW_Hatch> hatch_;
  dx_data data_;
};

class MPolygonDxfWriteControl final : public dx_iface {
public:
  MPolygonDxfWriteControl(dxfRW *writer,
                         std::unique_ptr<DRW_MPolygon> polygon)
      : writer_(writer), polygon_(std::move(polygon)) {
    cData = &data_;
    currentBlock = data_.mBlock;
  }

  void writeHeader(DRW_Header& header) override { header.vars.clear(); }
  void writeBlocks() override {}
  void writeBlockRecords() override {}
  void writeLTypes() override {}
  void writeLayers() override {}
  void writeTextstyles() override {}
  void writeVports() override {}
  void writeDimstyles() override {}
  void writeAppId() override {}
  bool finalizeDxfWrite() override { return wrotePolygon; }
  void writeEntities() override {
    if (writer_ != nullptr && polygon_ != nullptr)
      wrotePolygon = writer_->writeMPolygon(polygon_.get());
  }

  bool wrotePolygon{false};

private:
  dxfRW *writer_{nullptr};
  std::unique_ptr<DRW_MPolygon> polygon_;
  dx_data data_;
};

std::unique_ptr<DRW_Hatch> makeHatchBoundaryReferenceSource(bool asMpolygon) {
  std::unique_ptr<DRW_Hatch> hatch;
  if (asMpolygon)
    hatch = std::make_unique<DRW_MPolygon>();
  else
    hatch = std::make_unique<DRW_Hatch>();
  hatch->associative = 1;
  hatch->solid = 1;
  hatch->name = "SOLID";
  hatch->loopsnum = 3;

  const std::array<std::array<DRW_Coord, 4>, 3> edgePoints{{
      {{{0.0, 0.0, 0.0}, {1.0, 0.0, 0.0},
        {1.0, 0.0, 0.0}, {1.0, 1.0, 0.0}}},
      {{{1.0, 1.0, 0.0}, {0.0, 1.0, 0.0},
        {0.0, 1.0, 0.0}, {0.0, 0.0, 0.0}}},
      {{{1.0, 1.0, 0.0}, {0.0, 1.0, 0.0},
        {0.0, 0.0, 0.0}, {0.0, 1.0, 0.0}}}}};
  const std::array<int, 3> pathFlags{{1, 0, 16}};
  const std::array<std::size_t, 3> edgeCounts{{2u, 1u, 1u}};
  for (std::size_t path = 0; path != pathFlags.size(); ++path) {
    auto loop = std::make_shared<DRW_HatchLoop>(pathFlags[path]);
    for (std::size_t edge = 0; edge != edgeCounts[path]; ++edge) {
      auto line = std::make_shared<DRW_Line>();
      line->basePoint = edgePoints[path][edge * 2u];
      line->secPoint = edgePoints[path][edge * 2u + 1u];
      loop->objlist.push_back(line);
    }
    loop->update();
    hatch->appendLoop(loop);
  }
  return hatch;
}

bool independentHatchBoundaryCountsMatch(
    const dwgBufferW& encoded,
    const std::array<std::uint32_t, 3>& expectedFlags,
    const std::array<std::uint32_t, 3>& expectedEdgeCounts,
    const std::array<std::uint32_t, 3>& expectedReferenceCounts) {
  IndependentBitReader wire(encoded.data(), 0u);
  std::uint32_t loopCount = 0;
  if (!wire.readBitLong(loopCount) || loopCount != expectedFlags.size())
    return false;
  for (std::size_t path = 0; path != expectedFlags.size(); ++path) {
    std::uint32_t flags = 0;
    std::uint32_t edgeCount = 0;
    if (!wire.readBitLong(flags) || flags != expectedFlags[path]
        || (flags & 2u) != 0u
        || !wire.readBitLong(edgeCount)
        || edgeCount != expectedEdgeCounts[path])
      return false;
    for (std::uint32_t edge = 0; edge != edgeCount; ++edge) {
      std::uint8_t edgeType = 0;
      std::array<double, 4> coordinates{};
      if (!wire.readRawByte(edgeType) || edgeType != 1u)
        return false;
      for (double& coordinate : coordinates) {
        if (!wire.readRawDouble(coordinate) || !std::isfinite(coordinate))
          return false;
      }
    }
    std::uint32_t referenceCount = 0;
    if (!wire.readBitLong(referenceCount)
        || referenceCount != expectedReferenceCounts[path])
      return false;
  }
  return wire.position() == encoded.bitCount();
}

std::uint8_t independentHandleByteCount(std::uint32_t value) {
  std::uint8_t count = 0;
  do {
    ++count;
    value >>= 8;
  } while (value != 0);
  return count;
}

bool independentDwgSoftPointerTailMatches(
    const dwgBufferW& encoded,
    const std::array<std::uint32_t, 3>& expectedReferences) {
  std::uint64_t tailBytes = 0;
  for (std::uint32_t reference : expectedReferences)
    tailBytes += 1u + independentHandleByteCount(reference);
  const std::uint64_t totalBits = encoded.bitCount();
  const std::uint64_t tailBits = tailBytes * 8u;
  if (tailBits > totalBits)
    return false;

  IndependentBitReader wire(encoded.data(), totalBits - tailBits);
  for (std::uint32_t expected : expectedReferences) {
    std::uint8_t header = 0;
    if (!wire.readRawByte(header) || (header >> 4u) != 4u
        || (header & 0x0Fu) != independentHandleByteCount(expected))
      return false;
    std::uint32_t actual = 0;
    for (std::uint8_t byte = 0; byte != (header & 0x0Fu); ++byte) {
      std::uint8_t value = 0;
      if (!wire.readRawByte(value))
        return false;
      actual = static_cast<std::uint32_t>((actual << 8u) | value);
    }
    if (actual != expected)
      return false;
  }
  return wire.position() == totalBits;
}

class HatchBoundaryReferenceDwgControl final : public dx_iface {
public:
  HatchBoundaryReferenceDwgControl(dwgRW* writer,
                                   std::unique_ptr<DRW_Hatch> hatch)
      : writer_(writer), hatch_(std::move(hatch)) {
    cData = &data_;
    currentBlock = data_.mBlock;
    targetLines_[0].basePoint = DRW_Coord(0.0, 0.0, 0.0);
    targetLines_[0].secPoint = DRW_Coord(1.0, 0.0, 0.0);
    targetLines_[1].basePoint = DRW_Coord(1.0, 0.0, 0.0);
    targetLines_[1].secPoint = DRW_Coord(1.0, 1.0, 0.0);
    targetLines_[2].basePoint = DRW_Coord(1.0, 1.0, 0.0);
    targetLines_[2].secPoint = DRW_Coord(0.0, 1.0, 0.0);
  }

  void writeHeader(DRW_Header& header) override { header.vars.clear(); }
  void writeBlocks() override {}
  void writeBlockRecords() override {}
  void writeLTypes() override {}
  void writeLayers() override {}
  void writeTextstyles() override {}
  void writeVports() override {}
  void writeDimstyles() override {}
  void writeAppId() override {}
  void writeEntities() override {
    if (writer_ == nullptr || hatch_ == nullptr)
      return;
    for (DRW_Line& line : targetLines_) {
      if (!writer_->writeLine(&line) || line.handle == DRW::NoHandle)
        return;
    }
    hatch_->looplist[0]->m_boundaryHandles = {
        targetLines_[0].handle, targetLines_[1].handle};
    hatch_->looplist[1]->m_boundaryHandles.clear();
    hatch_->looplist[2]->m_boundaryHandles = {targetLines_[2].handle};

    if (auto* mpolygon = dynamic_cast<DRW_MPolygon*>(hatch_.get()))
      wroteBoundary_ = writer_->writeMPolygon(mpolygon)
          && mpolygon->handle != DRW::NoHandle;
    else
      wroteBoundary_ = writer_->writeHatch(hatch_.get())
          && hatch_->handle != DRW::NoHandle;

    followingLine_.basePoint = DRW_Coord(101.0, 102.0, 103.0);
    followingLine_.secPoint = DRW_Coord(104.0, 105.0, 106.0);
    wroteFollowing_ = writer_->writeLine(&followingLine_)
        && followingLine_.handle != DRW::NoHandle;
  }
  void addHatch(const DRW_Hatch* hatch) override {
    if (hatch != nullptr) {
      ++hatchCount;
      capturedHatch = std::make_unique<DRW_Hatch>(*hatch);
    }
    dx_iface::addHatch(hatch);
  }
  void addMPolygon(const DRW_MPolygon* polygon) override {
    if (polygon != nullptr) {
      ++mpolygonCount;
      capturedMPolygon = std::make_unique<DRW_MPolygon>(*polygon);
    }
    dx_iface::addMPolygon(polygon);
  }
  void addLine(const DRW_Line& line) override {
    lineHandles.push_back(line.handle);
    lineGeometry.emplace_back(line.basePoint, line.secPoint);
    dx_iface::addLine(line);
  }

  const dx_data& data() const { return data_; }
  dx_data& mutableData() { return data_; }
  const DRW_Hatch* sourceHatch() const { return hatch_.get(); }
  bool wroteBoundary() const { return wroteBoundary_; }
  bool wroteFollowing() const { return wroteFollowing_; }
  const std::array<DRW_Line, 3>& targetLines() const { return targetLines_; }

  std::size_t hatchCount{0};
  std::size_t mpolygonCount{0};
  std::vector<std::uint32_t> lineHandles;
  std::vector<std::pair<DRW_Coord, DRW_Coord>> lineGeometry;
  std::unique_ptr<DRW_Hatch> capturedHatch;
  std::unique_ptr<DRW_MPolygon> capturedMPolygon;

private:
  dwgRW* writer_{nullptr};
  std::unique_ptr<DRW_Hatch> hatch_;
  std::array<DRW_Line, 3> targetLines_{};
  DRW_Line followingLine_;
  bool wroteBoundary_{false};
  bool wroteFollowing_{false};
  dx_data data_;
};

class HatchBoundaryReferenceEncodeProbe final : public DRW_Hatch {
public:
  bool encodeForTest(const DRW_Hatch& source, DRW::Version version,
                     dwgBufferW& body, dwgBufferW* stringBuffer,
                     dwgBufferW* handleBuffer) {
    DRW_Hatch::operator=(source);
    handle = 0x500u;
    return DRW_Hatch::encodeDwg(version, &body, 0, stringBuffer,
                                handleBuffer);
  }
};

class MPolygonBoundaryReferenceEncodeProbe final : public DRW_MPolygon {
public:
  bool encodeForTest(const DRW_MPolygon& source, DRW::Version version,
                     dwgBufferW& body, dwgBufferW* stringBuffer,
                     dwgBufferW* handleBuffer) {
    DRW_MPolygon::operator=(source);
    handle = 0x500u;
    return DRW_MPolygon::encodeDwg(version, &body, 0, stringBuffer,
                                   handleBuffer);
  }
  void resetForTest() { resetDwgState(); }
};

bool encodedHatchBoundaryReferencesMatch(const DRW_Hatch& source,
                                         DRW::Version version) {
  auto encodedSource = makeHatchBoundaryReferenceSource(
      dynamic_cast<const DRW_MPolygon*>(&source) != nullptr);
  if (encodedSource == nullptr || encodedSource->looplist.size() != 3u)
    return false;
  encodedSource->looplist[0]->m_boundaryHandles = {0x131u, 0x2A5u};
  encodedSource->looplist[1]->m_boundaryHandles.clear();
  encodedSource->looplist[2]->m_boundaryHandles = {0x3102u};

  HatchSplineDwgEncodeProbe boundaryProbe;
  dwgBufferW boundaryData;
  const bool countsMatch = boundaryProbe.encodeBoundaryForTest(
          *encodedSource, version, boundaryData)
      && independentHatchBoundaryCountsMatch(
          boundaryData, {{1u, 0u, 16u}}, {{2u, 1u, 1u}}, {{2u, 0u, 1u}});
  if (!countsMatch)
    return false;

  dwgBufferW body;
  dwgBufferW strings;
  dwgBufferW handles;
  dwgBufferW* stringBuffer = version > DRW::AC1018 ? &strings : nullptr;
  dwgBufferW* handleBuffer = version >= DRW::AC1024 ? &handles : nullptr;
  bool encoded = false;
  if (auto* mpolygon = dynamic_cast<DRW_MPolygon*>(encodedSource.get())) {
    MPolygonBoundaryReferenceEncodeProbe probe;
    encoded = probe.encodeForTest(*mpolygon, version, body, stringBuffer,
                                  handleBuffer);
  } else {
    HatchBoundaryReferenceEncodeProbe probe;
    encoded = probe.encodeForTest(*encodedSource, version, body,
                                  stringBuffer, handleBuffer);
  }
  const dwgBufferW& handleStream = handleBuffer != nullptr ? handles : body;
  return encoded && independentDwgSoftPointerTailMatches(
                         handleStream, {{0x131u, 0x2A5u, 0x3102u}});
}

bool hatchBoundaryReferenceModelMatches(
    const DRW_Hatch& hatch,
    const std::array<std::vector<std::uint32_t>, 3>& expectedReferences,
    bool expectedAssociative = true) {
  const std::array<int, 3> expectedFlags{{1, 0, 16}};
  const std::array<std::size_t, 3> expectedEdgeCounts{{2u, 1u, 1u}};
  if (hatch.associative != (expectedAssociative ? 1 : 0)
      || hatch.looplist.size() != expectedFlags.size())
    return false;
  for (std::size_t path = 0; path != expectedFlags.size(); ++path) {
    const auto& loop = hatch.looplist[path];
    if (!loop || loop->type != expectedFlags[path]
        || loop->objlist.size() != expectedEdgeCounts[path]
        || loop->m_boundaryHandles != expectedReferences[path])
      return false;
    for (const auto& edge : loop->objlist) {
      if (dynamic_cast<const DRW_Line*>(edge.get()) == nullptr)
        return false;
    }
  }
  return true;
}

std::uint32_t findDxfLineHandleByGeometry(
    const dx_data& data, const DRW_Coord& start, const DRW_Coord& end) {
  if (data.mBlock == nullptr)
    return DRW::NoHandle;
  for (const DRW_Entity* entity : data.mBlock->ent) {
    const auto* line = dynamic_cast<const DRW_Line*>(entity);
    if (line != nullptr && line->basePoint.x == start.x
        && line->basePoint.y == start.y && line->basePoint.z == start.z
        && line->secPoint.x == end.x && line->secPoint.y == end.y
        && line->secPoint.z == end.z)
      return line->handle;
  }
  return DRW::NoHandle;
}

const DRW_Hatch* findDxfHatch(const dx_data& data, bool asMpolygon) {
  if (data.mBlock == nullptr)
    return nullptr;
  for (const DRW_Entity* entity : data.mBlock->ent) {
    if (asMpolygon) {
      if (const auto* polygon = dynamic_cast<const DRW_MPolygon*>(entity))
        return polygon;
    } else if (const auto* hatch = dynamic_cast<const DRW_Hatch*>(entity)) {
      if (dynamic_cast<const DRW_MPolygon*>(hatch) == nullptr)
        return hatch;
    }
  }
  return nullptr;
}

double evaluateHatchQuarterCircleCoordinate(const std::vector<double> &weights,
                                            bool xCoordinate) {
  constexpr std::array<double, 3> basis{{0.25, 0.5, 0.25}};
  const std::array<DRW_Coord, 3> controls{
      {DRW_Coord(1.0, 0.0), DRW_Coord(1.0, 1.0), DRW_Coord(0.0, 1.0)}};
  double numerator = 0.0;
  double denominator = 0.0;
  for (std::size_t i = 0; i != basis.size(); ++i) {
    const double factor = basis[i] * weights[i];
    numerator += factor * (xCoordinate ? controls[i].x : controls[i].y);
    denominator += factor;
  }
  return numerator / denominator;
}

bool runHatchSplineDwgWeightHandoff(const std::filesystem::path &parent) {
  const auto scratch =
      parent /
      ("hatch-dwg-spline-weights-" +
       std::to_string(
           std::chrono::steady_clock::now().time_since_epoch().count()));
  std::error_code ec;
  if (!std::filesystem::create_directories(scratch, ec) || ec)
    return false;
  struct Cleanup {
    std::filesystem::path path;
    ~Cleanup() {
      std::error_code ignored;
      std::filesystem::remove_all(path, ignored);
    }
  } cleanup{scratch};

  const double quarterWeight = std::sqrt(0.5);
  const std::array<std::vector<double>, 3> weightsByCase{
      {{1.0, quarterWeight, 1.0}, {1.0, 1.0000001, 1.5}, {1.0, 1.0, 1.0}}};
  const std::array<HatchSplineWeightSourceMode, 5> sourceModes{
      {HatchSplineWeightSourceMode::CanonicalOnly,
       HatchSplineWeightSourceMode::LegacyZOnly,
       HatchSplineWeightSourceMode::MatchingMirrors,
       HatchSplineWeightSourceMode::UnmarkedControlZ,
       HatchSplineWeightSourceMode::ConflictingMirrors}};
  if (!hatchSplineWriterRejectsInvalidWeights(weightsByCase.front(), true) ||
      !hatchSplineWriterRejectsInvalidWeights(weightsByCase.front(), false)) {
    std::cerr << "HATCH spline DWG writer accepted invalid rational weights\n";
    return false;
  }
  for (const DRW::Version version : {DRW::AC1018, DRW::AC1027}) {
    const bool hasFitData = version > DRW::AC1021;
    const char *versionName = version == DRW::AC1018 ? "ac1018" : "ac1027";
    for (std::size_t caseIndex = 0; caseIndex != weightsByCase.size();
         ++caseIndex) {
      const std::vector<double> &weights = weightsByCase[caseIndex];
      HatchSplineBoundaryLiteral literal;
      if (!makeHatchSplineBoundaryLiteral(version, weights, false, literal) ||
          !independentHatchSplineBoundaryFieldsMatch(literal, version)) {
        std::cerr << "HATCH spline literal field encoding failed for "
                  << versionName << " case " << caseIndex << '\n';
        return false;
      }

      DRW_TextCodec codec;
      codec.setVersion(version, false);
      dwgBuffer boundaryInput(literal.bytes.data(), literal.bytes.size(),
                              &codec);
      HatchSplineBoundaryProbe parsedLiteral;
      const bool boundaryParsed = parsedLiteral.parseBoundaryForTest(
          version, boundaryInput, literal.bodyEndBit);
      const std::uint64_t boundaryCursor =
          static_cast<std::uint64_t>(boundaryInput.getPosition()) * 8u +
          boundaryInput.getBitPos();
      const bool literalMatches =
          boundaryParsed && boundaryCursor == literal.bodyEndBit &&
          boundaryInput.getRawChar8() == 0xA5u && boundaryInput.isGood() &&
          hatchSplineMatches(parsedLiteral, weights, hasFitData, true, true);
      if (!literalMatches) {
        std::cerr << "HATCH spline ODA-order boundary parse failed for "
                  << versionName << " case " << caseIndex << '\n';
        return false;
      }

      if (caseIndex == 0u) {
        HatchSplineBoundaryLiteral truncated;
        if (!makeHatchSplineBoundaryLiteral(version, weights, true, truncated))
          return false;
        DRW_TextCodec truncatedCodec;
        truncatedCodec.setVersion(version, false);
        dwgBuffer truncatedInput(truncated.bytes.data(), truncated.bytes.size(),
                                 &truncatedCodec);
        HatchSplineBoundaryProbe rejected;
        const bool accepted = rejected.parseBoundaryForTest(
            version, truncatedInput, truncated.bodyEndBit);
        if (accepted || !rejected.looplist.empty()) {
          std::cerr << "Truncated HATCH spline weight was not refused "
                    << "transactionally for " << versionName << '\n';
          return false;
        }
        // A failed parse must leave the same instance reusable.
        dwgBuffer retryInput(literal.bytes.data(), literal.bytes.size(),
                             &codec);
        if (!rejected.parseBoundaryForTest(version, retryInput,
                                           literal.bodyEndBit) ||
            !hatchSplineMatches(rejected, weights, hasFitData, true, true))
          return false;
      }

      for (const bool asMpolygon : {false, true}) {
        const char *entityName = asMpolygon ? "MPOLYGON" : "HATCH";
        for (std::size_t modeIndex = 0; modeIndex != sourceModes.size();
             ++modeIndex) {
          const HatchSplineWeightSourceMode mode = sourceModes[modeIndex];
          const auto dwgPath =
              scratch / (std::string(versionName) + "-" + entityName + "-" +
                         std::to_string(caseIndex) + "-" +
                         hatchSplineWeightSourceName(mode) + ".dwg");
          dwgRW dwgWriter(dwgPath.string().c_str());
          HatchSplineDwgControl dwgSource(
              &dwgWriter,
              makeHatchSplineDwgSource(weights, hasFitData, mode, asMpolygon));
          HatchSplineDwgEncodeProbe writerProbe;
          dwgBufferW encodedBoundary;
          const bool independentWriterWire =
              dwgSource.sourceHatch() != nullptr &&
              writerProbe.encodeBoundaryForTest(*dwgSource.sourceHatch(),
                                                version, encodedBoundary) &&
              independentHatchSplineWriterBoundaryMatches(
                  encodedBoundary, version, weights, hasFitData,
                  mode != HatchSplineWeightSourceMode::UnmarkedControlZ);
          const bool writeCompleted =
              dwgWriter.write(&dwgSource, version, true);
          const bool wroteBoundary =
              asMpolygon ? dwgSource.wroteMPolygon : dwgSource.wroteHatch;
          const bool wroteDwg =
              writeCompleted && wroteBoundary && dwgSource.wroteFollowing;
          const bool sourcePreserved =
              dwgSource.sourceHatch() != nullptr &&
              hatchSplineSourceMatches(*dwgSource.sourceHatch(), weights, mode);
          dwgRW dwgReader(dwgPath.string().c_str());
          HatchSplineDwgControl dwgReadback(nullptr, nullptr);
          const bool readDwg = wroteDwg && dwgReader.read(&dwgReadback, false);
          const DRW_Hatch *capturedBoundary =
              asMpolygon ? static_cast<const DRW_Hatch *>(
                               dwgReadback.capturedMPolygon.get())
                         : dwgReadback.capturedHatch.get();
          const bool callbackMatches =
              asMpolygon ? dwgReadback.mpolygonCount == 1u &&
                               dwgReadback.hatchCount == 0u &&
                               dwgReadback.capturedMPolygon != nullptr
                         : dwgReadback.hatchCount == 1u &&
                               dwgReadback.mpolygonCount == 0u &&
                               dwgReadback.capturedHatch != nullptr;
          const bool dwgMatches =
              readDwg && callbackMatches && dwgReadback.lineCount == 1u &&
              capturedBoundary != nullptr &&
              hatchSplineMatches(
                  *capturedBoundary, weights, hasFitData, true, false,
                  mode != HatchSplineWeightSourceMode::UnmarkedControlZ) &&
              dwgReadback.followingStart.x == 101.0 &&
              dwgReadback.followingStart.y == 102.0 &&
              dwgReadback.followingStart.z == 103.0 &&
              dwgReadback.followingEnd.x == 104.0 &&
              dwgReadback.followingEnd.y == 105.0 &&
              dwgReadback.followingEnd.z == 106.0;
          if (!dwgMatches || !sourcePreserved || !independentWriterWire) {
            std::cerr << entityName << " spline DWG file roundtrip failed for "
                      << versionName << " case " << caseIndex
                      << " source=" << hatchSplineWeightSourceName(mode)
                      << " (write=" << wroteDwg << ", read=" << readDwg
                      << ", source-preserved=" << sourcePreserved
                      << ", independent-wire=" << independentWriterWire
                      << ", error=" << static_cast<int>(dwgReader.getError())
                      << ")\n";
            return false;
          }

          if (!asMpolygon && modeIndex == 0u) {
            if (weights == weightsByCase.front()) {
              const double midpointX =
                  evaluateHatchQuarterCircleCoordinate(weights, true);
              const double midpointY =
                  evaluateHatchQuarterCircleCoordinate(weights, false);
              if (std::abs(midpointX - quarterWeight) > 1e-12 ||
                  std::abs(midpointY - quarterWeight) > 1e-12)
                return false;
            }

            for (const bool binary : {false, true}) {
              const auto dxfPath =
                  scratch /
                  (std::string(versionName) + "-" + std::to_string(caseIndex) +
                   (binary ? "-binary.dxf" : "-ascii.dxf"));
              dx_iface dxfWriter;
              const bool wroteDxf =
                  dxfWriter.fileExport(dxfPath.string(), DRW::AC1027, binary,
                                       &dwgReadback.mutableData(), false);
              const bool wireMatches =
                  wroteDxf &&
                  scanHatchSplineDxfWeights(dxfPath, binary, weights);
              dx_data dxfReadback;
              dx_iface dxfReader;
              const bool readDxf =
                  wireMatches &&
                  dxfReader.fileImport(dxfPath.string(), &dxfReadback, false);
              const DRW_Hatch *reopenedHatch = nullptr;
              if (readDxf) {
                for (const DRW_Entity *entity : dxfReadback.mBlock->ent) {
                  if (const auto *hatch =
                          dynamic_cast<const DRW_Hatch *>(entity)) {
                    reopenedHatch = hatch;
                    break;
                  }
                }
              }
              const DRW_Spline *reopenedSpline = nullptr;
              if (reopenedHatch != nullptr &&
                  !reopenedHatch->looplist.empty() &&
                  !reopenedHatch->looplist.front()->objlist.empty())
                reopenedSpline = dynamic_cast<const DRW_Spline *>(
                    reopenedHatch->looplist.front()->objlist.front().get());
              const bool dxfModelMatches =
                  reopenedSpline != nullptr && reopenedSpline->flags == 4 &&
                  reopenedSpline->weightlist == weights &&
                  reopenedSpline->controllist.size() == 3u &&
                  reopenedSpline->controllist[0]->x == 1.0 &&
                  reopenedSpline->controllist[0]->y == 0.0 &&
                  reopenedSpline->controllist[0]->z == 0.0 &&
                  reopenedSpline->controllist[1]->x == 1.0 &&
                  reopenedSpline->controllist[1]->y == 1.0 &&
                  reopenedSpline->controllist[1]->z == 0.0 &&
                  reopenedSpline->controllist[2]->x == 0.0 &&
                  reopenedSpline->controllist[2]->y == 1.0 &&
                  reopenedSpline->controllist[2]->z == 0.0 &&
                  dxfReadback.mBlock->ent.size() == 2u;
              if (!dxfModelMatches) {
                std::cerr << "HATCH spline DWG-to-DXF roundtrip failed for "
                          << versionName << " case " << caseIndex
                          << (binary ? " binary" : " ASCII")
                          << " (write=" << wroteDxf << ", wire=" << wireMatches
                          << ", read=" << readDxf << ")\n";
                return false;
              }
            }
          }
        }
      }
    }
  }
  return true;
}

std::vector<std::shared_ptr<DRW_HatchLoop>> makeBoundaryHandleTestLoops(
    std::size_t count) {
  std::vector<std::shared_ptr<DRW_HatchLoop>> loops;
  loops.reserve(count);
  for (std::size_t i = 0; i != count; ++i) {
    auto loop = std::make_shared<DRW_HatchLoop>(0);
    loop->m_boundaryHandles = {static_cast<std::uint32_t>(0xD000u + i)};
    loops.push_back(std::move(loop));
  }
  return loops;
}

void putBoundaryHandle(dwgBufferW& output, std::uint8_t code,
                       std::uint64_t reference, std::uint8_t size = 0) {
  dwgHandle handle;
  handle.code = code;
  handle.size = size;
  handle.ref64 = reference;
  handle.ref = static_cast<std::uint32_t>(reference);
  output.putHandle(handle);
}

bool readBoundaryHandleFixture(
    const dwgBufferW& encoded, std::uint32_t baseHandle,
    const std::vector<std::uint32_t>& counts,
    const std::vector<std::shared_ptr<DRW_HatchLoop>>& loops,
    std::uint64_t endBit = std::numeric_limits<std::uint64_t>::max()) {
  const auto& bytes = encoded.data();
  if (bytes.empty())
    return false;
  dwgBuffer input(bytes.data(), bytes.size());
  if (endBit == std::numeric_limits<std::uint64_t>::max())
    endBit = encoded.bitCount();
  return dwgHatchInternal::readBoundaryHandles(
      input, endBit, baseHandle, counts, loops);
}

bool runHatchDwgBoundaryReferenceMalformedControls() {
  constexpr std::uint32_t baseHandle = 0x100u;
  auto validLoops = makeBoundaryHandleTestLoops(3u);
  dwgBufferW valid;
  putBoundaryHandle(valid, 0x04u, 0x130u);
  putBoundaryHandle(valid, 0x06u, 0u);
  putBoundaryHandle(valid, 0x08u, 0u);
  putBoundaryHandle(valid, 0x0Au, 5u);
  putBoundaryHandle(valid, 0x0Cu, 5u);
  const bool validAccepted = readBoundaryHandleFixture(
      valid, baseHandle, {2u, 0u, 3u}, validLoops);
  if (!validAccepted
      || validLoops[0]->m_boundaryHandles
          != std::vector<std::uint32_t>{0x130u, 0x101u}
      || !validLoops[1]->m_boundaryHandles.empty()
      || validLoops[2]->m_boundaryHandles
          != std::vector<std::uint32_t>{0xFFu, 0x105u, 0xFBu})
    return false;

  // The common handle stream requires soft-pointer H values. A hard-pointer
  // token after a valid first path must fail without publishing either path.
  auto wrongRoleLoops = makeBoundaryHandleTestLoops(3u);
  const auto wrongRoleBefore = std::array<std::vector<std::uint32_t>, 3>{{
      wrongRoleLoops[0]->m_boundaryHandles,
      wrongRoleLoops[1]->m_boundaryHandles,
      wrongRoleLoops[2]->m_boundaryHandles}};
  dwgBufferW wrongRole;
  putBoundaryHandle(wrongRole, 0x04u, 0x120u);
  putBoundaryHandle(wrongRole, 0x05u, 0x121u);
  if (readBoundaryHandleFixture(wrongRole, baseHandle, {1u, 1u, 0u},
                                wrongRoleLoops)
      || wrongRoleLoops[0]->m_boundaryHandles != wrongRoleBefore[0]
      || wrongRoleLoops[1]->m_boundaryHandles != wrongRoleBefore[1]
      || wrongRoleLoops[2]->m_boundaryHandles != wrongRoleBefore[2])
    return false;

  // A physically truncated second handle payload must not publish the first
  // path's already-decoded reference.
  auto truncatedLoops = makeBoundaryHandleTestLoops(3u);
  const auto truncatedBefore = std::array<std::vector<std::uint32_t>, 3>{{
      truncatedLoops[0]->m_boundaryHandles,
      truncatedLoops[1]->m_boundaryHandles,
      truncatedLoops[2]->m_boundaryHandles}};
  dwgBufferW truncated;
  putBoundaryHandle(truncated, 0x04u, 0x120u);
  putBoundaryHandle(truncated, 0x04u, 0x1234u, 2u);
  std::vector<std::uint8_t> truncatedBytes = truncated.data();
  if (truncatedBytes.size() < 2u)
    return false;
  truncatedBytes.pop_back();
  dwgBuffer truncatedInput(truncatedBytes.data(), truncatedBytes.size());
  const std::uint64_t truncatedEndBit =
      static_cast<std::uint64_t>(truncatedBytes.size()) * 8u;
  if (dwgHatchInternal::readBoundaryHandles(
          truncatedInput, truncatedEndBit, baseHandle, {1u, 1u, 0u},
          truncatedLoops)
      || truncatedLoops[0]->m_boundaryHandles != truncatedBefore[0]
      || truncatedLoops[1]->m_boundaryHandles != truncatedBefore[1]
      || truncatedLoops[2]->m_boundaryHandles != truncatedBefore[2])
    return false;

  auto wideLoops = makeBoundaryHandleTestLoops(3u);
  const auto wideBefore = wideLoops[0]->m_boundaryHandles;
  dwgBufferW wide;
  putBoundaryHandle(wide, 0x04u, 0x100000000ull, 5u);
  if (readBoundaryHandleFixture(wide, baseHandle, {1u, 0u, 0u}, wideLoops)
      || wideLoops[0]->m_boundaryHandles != wideBefore)
    return false;

  auto relativeWideLoops = makeBoundaryHandleTestLoops(1u);
  const auto relativeWideBefore = relativeWideLoops[0]->m_boundaryHandles;
  dwgBufferW relativeWide;
  putBoundaryHandle(relativeWide, 0x0Au,
                    std::numeric_limits<std::uint32_t>::max(), 4u);
  if (readBoundaryHandleFixture(relativeWide, baseHandle, {1u},
                                relativeWideLoops)
      || relativeWideLoops[0]->m_boundaryHandles != relativeWideBefore)
    return false;

  auto countLoops = makeBoundaryHandleTestLoops(1u);
  const auto countBefore = countLoops[0]->m_boundaryHandles;
  const std::uint8_t unusedByte = 0;
  dwgBuffer noHandles(&unusedByte, 0u);
  if (dwgHatchInternal::readBoundaryHandles(
          noHandles, 0u, baseHandle, {100001u}, countLoops))
    return false;
  if (countLoops[0]->m_boundaryHandles != countBefore)
    return false;

  auto aggregateCountLoops = makeBoundaryHandleTestLoops(2u);
  const auto aggregateCountBefore = std::array<std::vector<std::uint32_t>, 2>{{
      aggregateCountLoops[0]->m_boundaryHandles,
      aggregateCountLoops[1]->m_boundaryHandles}};
  dwgBuffer aggregateNoHandles(&unusedByte, 0u);
  if (dwgHatchInternal::readBoundaryHandles(
          aggregateNoHandles, 0u, baseHandle, {60000u, 60000u},
          aggregateCountLoops)
      || aggregateCountLoops[0]->m_boundaryHandles != aggregateCountBefore[0]
      || aggregateCountLoops[1]->m_boundaryHandles != aggregateCountBefore[1])
    return false;

  return true;
}

class HatchBoundaryReferenceDxfToDwgControl final : public dx_iface {
public:
  HatchBoundaryReferenceDxfToDwgControl(dwgRW& writer, dx_data& source)
      : writer_(writer), source_(source) {
    cData = &source_;
    currentBlock = source_.mBlock;
  }

  void writeHeader(DRW_Header& header) override { header.vars.clear(); }
  void writeBlocks() override {}
  void writeBlockRecords() override {}
  void writeLTypes() override {}
  void writeLayers() override {}
  void writeTextstyles() override {}
  void writeVports() override {}
  void writeDimstyles() override {}
  void writeAppId() override {}
  void writeEntities() override {
    using SavedIdentity = std::pair<DRW_Entity*,
        std::pair<std::uint32_t, std::uint32_t>>;
    std::vector<SavedIdentity> savedIdentities;
    if (source_.mBlock == nullptr) {
      success_ = false;
      failureReason_ = "DXF source has no model-space block";
      return;
    }
    savedIdentities.reserve(source_.mBlock->ent.size());
    for (DRW_Entity* entity : source_.mBlock->ent)
      savedIdentities.emplace_back(entity,
          std::make_pair(entity->handle, entity->parentHandle));
    struct RestoreIdentities {
      std::vector<SavedIdentity>& values;
      ~RestoreIdentities() {
        for (const auto& value : values) {
          value.first->handle = value.second.first;
          value.first->parentHandle = value.second.second;
        }
      }
    } restoreIdentities{savedIdentities};

    std::unordered_map<std::uint32_t, std::uint32_t> handles;
    for (DRW_Entity* entity : source_.mBlock->ent) {
      auto* line = dynamic_cast<DRW_Line*>(entity);
      if (line == nullptr)
        continue;
      const std::uint32_t sourceHandle = line->handle;
      if (sourceHandle == DRW::NoHandle) {
        success_ = false;
        failureReason_ = "LINE source handle missing";
        return;
      }
      // The DXF handles identify the imported source graph, not the handles
      // allocated by this fresh DWG. Keep the former as map keys and let the
      // writer assign new DWG identities before serializing references.
      line->handle = DRW::NoHandle;
      line->parentHandle = DRW::NoHandle;
      if (!writer_.writeLine(line)) {
        success_ = false;
        failureReason_ = "DWG LINE writer rejected record";
        return;
      }
      if (line->handle == DRW::NoHandle) {
        success_ = false;
        failureReason_ = "DWG LINE writer did not publish a handle";
        return;
      }
      if (!handles.emplace(sourceHandle, line->handle).second) {
        success_ = false;
        failureReason_ = "duplicate DXF LINE source handle";
        return;
      }
    }

    for (DRW_Entity* entity : source_.mBlock->ent) {
      auto* hatch = dynamic_cast<DRW_Hatch*>(entity);
      if (hatch == nullptr)
        continue;
      std::vector<std::vector<std::uint32_t>> original;
      original.reserve(hatch->looplist.size());
      bool mapped = true;
      for (const auto& loop : hatch->looplist) {
        if (loop == nullptr) {
          mapped = false;
          failureReason_ = "null HATCH boundary path";
          break;
        }
        original.push_back(loop->m_boundaryHandles);
        for (std::uint32_t& handle : loop->m_boundaryHandles) {
          const auto target = handles.find(handle);
          if (target == handles.end()) {
            mapped = false;
            failureReason_ = "boundary target missing from DXF entity set";
            break;
          }
          handle = target->second;
        }
        if (!mapped)
          break;
      }
      if (mapped) {
        hatch->handle = DRW::NoHandle;
        hatch->parentHandle = DRW::NoHandle;
        if (auto* polygon = dynamic_cast<DRW_MPolygon*>(hatch))
          mapped = writer_.writeMPolygon(polygon);
        else
          mapped = writer_.writeHatch(hatch);
        if (!mapped)
          failureReason_ = "DWG HATCH/MPOLYGON writer rejected record";
      }
      for (std::size_t path = 0; path < original.size(); ++path)
        hatch->looplist[path]->m_boundaryHandles = std::move(original[path]);
      if (!mapped) {
        success_ = false;
        return;
      }
    }
  }

  bool succeeded() const { return success_; }
  const std::string& failureReason() const { return failureReason_; }

private:
  dwgRW& writer_;
  dx_data& source_;
  bool success_{true};
  std::string failureReason_;
};

class HatchCircleBoundaryDwgControl final : public dx_iface {
public:
  explicit HatchCircleBoundaryDwgControl(dwgRW* writer = nullptr)
      : writer_(writer) {
    cData = &data_;
    currentBlock = data_.mBlock;
    circle_.basePoint = DRW_Coord(4.0, 5.0, 0.0);
    circle_.radious = 2.0;
    circle_.layer = "CIRCLE_BOUNDARY";
    hatch_.handle = DRW::NoHandle;
    hatch_.layer = "HATCH_CIRCLE_BOUNDARY";
    hatch_.name = "SOLID";
    hatch_.associative = 1;
    hatch_.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    auto loop = std::make_shared<DRW_HatchLoop>(0);
    hatch_.appendLoop(loop);
  }

  void writeHeader(DRW_Header& header) override { header.vars.clear(); }
  void writeBlocks() override {}
  void writeBlockRecords() override {}
  void writeLTypes() override {}
  void writeLayers() override {}
  void writeTextstyles() override {}
  void writeVports() override {}
  void writeDimstyles() override {}
  void writeAppId() override {}
  void writeEntities() override {
    if (writer_ == nullptr)
      return;
    if (!writer_->writeCircle(&circle_) || circle_.handle == DRW::NoHandle)
      return;
    hatch_.looplist.front()->m_boundaryHandles = {circle_.handle};
    wrote_ = writer_->writeHatch(&hatch_)
        && hatch_.handle != DRW::NoHandle;
  }
  void addCircle(const DRW_Circle& value) override {
    ++circles;
    dx_iface::addCircle(value);
  }
  void addHatch(const DRW_Hatch* value) override {
    if (value != nullptr) {
      ++hatches;
      capturedHatch = std::make_unique<DRW_Hatch>(*value);
    }
    dx_iface::addHatch(value);
  }

  bool wrote() const { return wrote_; }
  const dx_data& data() const { return data_; }
  std::size_t circles{0};
  std::size_t hatches{0};
  std::unique_ptr<DRW_Hatch> capturedHatch;

private:
  dwgRW* writer_{nullptr};
  DRW_Circle circle_;
  DRW_Hatch hatch_;
  bool wrote_{false};
  dx_data data_;
};

bool runHatchCircleBoundaryReference(const std::filesystem::path& parent) {
  const auto scratch = parent / ("hatch-circle-boundary-"
      + std::to_string(
          std::chrono::steady_clock::now().time_since_epoch().count()));
  std::error_code ec;
  if (!std::filesystem::create_directories(scratch, ec) || ec)
    return false;
  struct Cleanup {
    std::filesystem::path path;
    ~Cleanup() {
      std::error_code ignored;
      std::filesystem::remove_all(path, ignored);
    }
  } cleanup{scratch};

  const auto sourcePath = scratch / "source.dwg";
  dwgRW sourceWriter(sourcePath.string().c_str());
  HatchCircleBoundaryDwgControl generated(&sourceWriter);
  if (!sourceWriter.write(&generated, DRW::AC1021, true)
      || !generated.wrote()) {
    std::cerr << "generated HATCH/CIRCLE DWG source write failed\n";
    return false;
  }

  dx_iface sourceReader;
  dx_data source;
  if (!sourceReader.fileImport(sourcePath.string(), &source, false)
      || source.sourceFormat != dx_source_format::DWG
      || source.sourceVersion != DRW::AC1021
      || source.dwgReadOutcome.observations.entityParseFailures != 0u
      || source.mBlock == nullptr) {
    std::cerr << "generated HATCH/CIRCLE DWG import failed: error="
              << static_cast<int>(source.dwgReadOutcome.error)
              << " version=" << static_cast<int>(source.sourceVersion)
              << " entityFailures="
              << source.dwgReadOutcome.observations.entityParseFailures
              << '\n';
    return false;
  }
  const DRW_Circle* sourceCircle = nullptr;
  const DRW_Hatch* sourceHatch = nullptr;
  for (const DRW_Entity* entity : source.mBlock->ent) {
    if (const auto* circle = dynamic_cast<const DRW_Circle*>(entity))
      sourceCircle = circle;
    if (const auto* hatch = dynamic_cast<const DRW_Hatch*>(entity))
      sourceHatch = hatch;
  }
  if (sourceCircle == nullptr || sourceHatch == nullptr
      || sourceCircle->handle == 0u || sourceCircle->handle == DRW::NoHandle
      || sourceHatch->looplist.size() != 1u
      || sourceHatch->looplist.front() == nullptr
      || sourceHatch->looplist.front()->m_boundaryHandles
          != std::vector<std::uint32_t>{sourceCircle->handle}) {
    std::cerr << "generated HATCH/CIRCLE DWG graph did not read back: "
              << "circle=" << (sourceCircle != nullptr)
              << " hatch=" << (sourceHatch != nullptr);
    for (const DRW_Entity* entity : source.mBlock->ent)
      std::cerr << " [type=" << static_cast<int>(entity->eType)
                << " handle=" << entity->handle << " layer='"
                << entity->layer << "']";
    std::cerr << '\n';
    return false;
  }

  for (const bool binary : {false, true}) {
    const auto outputPath = scratch / (binary ? "output-binary.dxf"
                                               : "output-ascii.dxf");
    dx_iface writer;
    if (!writer.fileExport(outputPath.string(), DRW::AC1021, binary, &source,
                           false, true)) {
      std::cerr << "generated HATCH/CIRCLE DWG-to-DXF output refused: binary="
                << binary << " graphFailure="
                << static_cast<int>(writer.hatchGraphFailure()) << '\n';
      return false;
    }
    dx_iface outputReader;
    dx_data output;
    if (!outputReader.fileImport(outputPath.string(), &output, false)
        || output.sourceFormat != dx_source_format::DXF
        || output.sourceVersion != DRW::AC1021 || output.mBlock == nullptr)
      return false;
    const DRW_Circle* outputCircle = nullptr;
    const DRW_Hatch* outputHatch = nullptr;
    for (const DRW_Entity* entity : output.mBlock->ent) {
      if (const auto* circle = dynamic_cast<const DRW_Circle*>(entity))
        outputCircle = circle;
      if (const auto* hatch = dynamic_cast<const DRW_Hatch*>(entity))
        outputHatch = hatch;
    }
    if (outputCircle == nullptr || outputHatch == nullptr
        || outputCircle->handle == 0u
        || outputCircle->handle == DRW::NoHandle
        || outputHatch->looplist.size() != 1u
        || outputHatch->looplist.front() == nullptr
        || outputHatch->looplist.front()->m_boundaryHandles
            != std::vector<std::uint32_t>{outputCircle->handle}
        || outputCircle->basePoint.x != sourceCircle->basePoint.x
        || outputCircle->basePoint.y != sourceCircle->basePoint.y
        || outputCircle->radious != sourceCircle->radious) {
      std::cerr << "generated HATCH/CIRCLE output readback mismatch: binary="
                << binary << '\n';
      return false;
    }
  }
  std::cout << "generated AC1021 HATCH/CIRCLE boundary reference: PASS "
               "(ASCII/Binary output and fresh readback)\n";
  return true;
}
}
