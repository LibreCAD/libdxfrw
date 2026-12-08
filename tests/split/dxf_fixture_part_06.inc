namespace {
bool generateMTextOrientationDxf(const std::filesystem::path& path, bool binary,
                                 bool redundantScope = false) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags;
    if (binary) tags = std::make_unique<dxfWriterBinary>(&stream);
    else tags = std::make_unique<dxfWriterAscii>(&stream);
    tags->setVersion("AC1032", true);
    const auto point = [&](int code, DRW_Coord p) {
        tags->writeDouble(code, p.x); tags->writeDouble(code + 10, p.y);
        tags->writeDouble(code + 20, p.z);
    };
    tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1032");
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "SECTION");
    tags->writeString(2, "ENTITIES");
    for (int id = 0; id != 8; ++id) {
        const int order = id % 4;
        const DRW_Coord direction = id < 4 ? DRW_Coord{0, 1, 0} : DRW_Coord{0, -.8, .6};
        tags->writeString(0, "MTEXT"); tags->writeString(5, std::to_string(1000 + id));
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbMText"); point(10, {1, 2, 3});
        tags->writeDouble(40, 2); tags->writeDouble(41, 10);
        tags->writeInt16(71, 1); tags->writeInt16(72, 1);
        tags->writeString(1, "ORIENT_" + std::to_string(id));
        if (id >= 4) point(210, {0, .6, .8});
        if (order == 1 || order == 2) point(11, direction);
        if (order != 1) tags->writeDouble(50, 30);
        if (order == 3) point(11, direction);
        if (redundantScope) {
            tags->writeString(101, "Embedded Object");
            // R2018 standalone columns use a separate direction/insertion
            // context. These values must not replace the main orientation.
            tags->writeInt16(70, 5); point(10, {1, 0, 0});
            point(11, {9, 8, 7}); tags->writeDouble(40, 10);
            tags->writeDouble(41, 6); tags->writeDouble(42, 24);
            tags->writeDouble(43, 6); tags->writeInt16(71, 1);
            tags->writeInt16(72, 2); tags->writeDouble(44, 11);
            tags->writeDouble(45, 1); tags->writeInt16(73, 0);
            tags->writeInt16(74, 0);
        }
    }
    tags->writeString(0, "LINE"); tags->writeString(5, "2000");
    tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
    tags->writeString(100, "AcDbLine"); point(10, {71, 72, 73}); point(11, {74, 75, 76});
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

bool mtextOrientationMatches(const dx_data& data, bool edited = false) {
    if (data.mBlock->ent.size() != 9u) return false;
    int id = 0;
    for (const auto* entity : data.mBlock->ent) {
        if (id == 8) {
            const auto* line = dynamic_cast<const DRW_Line*>(entity);
            return line && line->basePoint.x == 71 && line->secPoint.z == 76;
        }
        const auto* text = dynamic_cast<const DRW_MText*>(entity);
        const int order = id % 4;
        double expected = order == 0 || order == 2 ? 30 : id < 4 ? 90 : -90;
        if (edited && id == 1) expected = 45;  // angle-only edit wins over retained vector
        if (edited && id == 2) expected = 0;   // vector-only edit wins over retained angle
        if (edited && id == 3) expected = 45;  // simultaneous edits use vector priority
        if (!text || text->text != "ORIENT_" + std::to_string(id)
            || std::abs(text->angle - expected) > 1e-10
            || text->basePoint.x != 1 || text->height != 2) return false;
        if (!edited && (order == 1 || order == 3)) {
            const DRW_Coord expectedDirection = id < 4 ? DRW_Coord{0, 1, 0} : DRW_Coord{0, -.8, .6};
            if (text->secPoint.x != expectedDirection.x || text->secPoint.y != expectedDirection.y
                || text->secPoint.z != expectedDirection.z) return false;
        }
        ++id;
    }
    return false;
}

bool generateMTextColumnProfiles(const std::filesystem::path& path, bool binary,
                                 int malformedProfile = 0) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
        return false;
    if (binary)
        stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags;
    if (binary)
        tags = std::make_unique<dxfWriterBinary>(&stream);
    else
        tags = std::make_unique<dxfWriterAscii>(&stream);
    tags->setVersion("AC1032", true);
    const auto point = [&tags](int code, const DRW_Coord& value) {
        tags->writeDouble(code, value.x);
        tags->writeDouble(code + 10, value.y);
        tags->writeDouble(code + 20, value.z);
    };
    tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1032");
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "SECTION");
    tags->writeString(2, "ENTITIES");
    const int first = malformedProfile == 0 ? 0 : 9;
    const int limit = malformedProfile == 0 ? 4 : 10;
    for (int id = first; id != limit; ++id) {
        const int profile = malformedProfile == 0 ? id
            : malformedProfile == 2 ? 3 : malformedProfile;
        tags->writeString(0, "MTEXT");
        tags->writeString(5, std::to_string(8000 + id));
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbMText");
        point(10, {static_cast<double>(id + 1), 2, 3});
        tags->writeDouble(40, 2); tags->writeDouble(41, 10);
        tags->writeInt16(71, 1); tags->writeInt16(72, 1);
        tags->writeString(1, "COLUMN_" + std::to_string(id));
        tags->writeDouble(50, 15);
        // Main-context MTEXT 42/43 are documented read-only computed values.
        // These must not populate the column-only extent fields when there
        // is no embedded column object; nested 42/43 below remain meaningful.
        tags->writeDouble(42, 900 + id);
        tags->writeDouble(43, 800 + id);
        if (profile != 0) {
            tags->writeString(101, "Embedded Object");
            tags->writeInt16(70, 5);
            point(10, {0.8, 0.6, 0});
            if (malformedProfile != 1)
                point(11, {100.0 + id, 200.0 + id, 300.0 + id});
            else {
                tags->writeDouble(11, 100.0 + id);
                tags->writeDouble(21, 200.0 + id);
            }
            tags->writeDouble(40, 10);
            tags->writeDouble(41, 6);
            tags->writeDouble(42, 24 + id);
            tags->writeDouble(43, 8 + id);
            const int type = profile == 1 ? 1 : 2;
            const bool autoHeight = profile == 2;
            const int count = profile == 1 ? 3 : profile == 2 ? 0 : 3;
            tags->writeInt16(71, type);
            tags->writeInt16(72, count);
            tags->writeDouble(44, 7.5);
            tags->writeDouble(45, 1.25);
            tags->writeInt16(73, autoHeight ? 1 : 0);
            tags->writeInt16(74, profile == 3 ? 1 : 0);
            if (profile == 3) {
                tags->writeDouble(46, 4);
                tags->writeDouble(46, 5);
                if (malformedProfile != 2)
                    tags->writeDouble(46, 0);
            }
        }
    }
    tags->writeString(0, "LINE"); tags->writeString(5, "9000");
    tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
    tags->writeString(100, "AcDbLine");
    point(10, {71, 72, 73}); point(11, {74, 75, 76});
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

bool mtextColumnProfilesMatch(const dx_data& data) {
    if (data.mBlock == nullptr || data.mBlock->ent.size() != 5u)
        return false;
    int id = 0;
    for (const DRW_Entity* entity : data.mBlock->ent) {
        if (id == 4) {
            const auto* line = dynamic_cast<const DRW_Line*>(entity);
            return line && line->basePoint.x == 71
                && line->secPoint.z == 76;
        }
        const auto* text = dynamic_cast<const DRW_MText*>(entity);
        if (text == nullptr || text->text != "COLUMN_" + std::to_string(id)
            || text->basePoint.x != static_cast<double>(id + 1)
            || text->basePoint.y != 2 || text->basePoint.z != 3
            || text->angle != 15)
            return false;
        if (id == 0) {
            if (text->m_r2018DxfColumnContextPresent
                || text->m_r2018ColumnType != 0
                || text->m_r2018ExtentsWidth != 0
                || text->m_r2018ExtentsHeight != 0)
                return false;
        } else {
            if (!text->m_r2018DxfColumnContextPresent
                || text->m_r2018Attachment != 5
                || text->m_r2018XAxisDir.x != 0.8
                || text->m_r2018XAxisDir.y != 0.6
                || text->m_r2018XAxisDir.z != 0
                || text->m_r2018InsertionPoint.x != 100 + id
                || text->m_r2018InsertionPoint.y != 200 + id
                || text->m_r2018InsertionPoint.z != 300 + id
                || text->m_r2018RectWidth != 10
                || text->m_r2018RectHeight != 6
                || text->m_r2018ExtentsWidth != 24 + id
                || text->m_r2018ExtentsHeight != 8 + id
                || text->m_r2018ColumnWidth != 7.5
                || text->m_r2018ColumnGutter != 1.25)
                return false;
        }
        if (id == 1) {
            if (text->m_r2018ColumnType != 1
                || text->m_r2018ColumnCount != 3
                || text->m_r2018ColumnAutoHeight
                || text->m_r2018ColumnFlowReversed
                || !text->m_r2018ColumnHeights.empty())
                return false;
        } else if (id == 2) {
            if (text->m_r2018ColumnType != 2
                || text->m_r2018ColumnCount != 0
                || !text->m_r2018ColumnAutoHeight
                || text->m_r2018ColumnFlowReversed
                || !text->m_r2018ColumnHeights.empty())
                return false;
        } else if (id == 3) {
            if (text->m_r2018ColumnType != 2
                || text->m_r2018ColumnCount != 3
                || text->m_r2018ColumnAutoHeight
                || !text->m_r2018ColumnFlowReversed
                || text->m_r2018ColumnHeights
                    != std::vector<double>({4, 5, 0}))
                return false;
        }
        ++id;
    }
    return false;
}

bool verifyMTextOrientationDxf(const std::filesystem::path& path, bool edited = false) {
    dx_data data;
    dx_iface reader;
    return reader.fileImport(path.string(), &data, false) && mtextOrientationMatches(data, edited);
}

std::vector<DRW_MText*> embeddedOrientationTexts(dx_data& data) {
    std::vector<DRW_MText*> result;
    for (auto* entity : data.mBlock->ent) {
        if (auto* insert = dynamic_cast<DRW_Insert*>(entity)) {
            for (auto& attribute : insert->attlist)
                if (attribute && attribute->mtext) result.push_back(attribute->mtext.get());
        } else if (auto* attribute = dynamic_cast<DRW_Attdef*>(entity)) {
            if (attribute->mtext) result.push_back(attribute->mtext.get());
        }
    }
    return result;
}

std::pair<std::size_t, std::size_t> embeddedObjectMarkerCounts(
    const std::filesystem::path& path, bool binary) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return {};
    if (binary)
        stream.seekg(22);
    std::unique_ptr<dxfReader> reader;
    if (binary)
        reader = std::make_unique<dxfReaderBinary>(&stream);
    else
        reader = std::make_unique<dxfReaderAscii>(&stream);
    std::size_t legacy = 0;
    std::size_t canonical = 0;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 100 || code == 101) {
            const std::string value = reader->getString();
            if (value == "Embedded Object") {
                if (code == 100)
                    ++legacy;
                else
                    ++canonical;
            }
        }
    }
    return {legacy, canonical};
}

bool embeddedAttributeHostXDataMatches(const dx_data& data) {
    if (data.mBlock == nullptr)
        return false;
    const auto hostXDataMatches = [](const DRW_Attrib& attribute,
                                     std::size_t index) {
        const auto matches = [index](const DRW_Attrib& candidate) {
            return candidate.extData.size() == 3u && candidate.extData[0]
                && candidate.extData[1] && candidate.extData[2]
                && candidate.extData[0]->code() == 1001
                && candidate.extData[0]->type() == DRW_Variant::STRING
                && std::string(candidate.extData[0]->c_str()) == "HOST_APP"
                && candidate.extData[1]->code() == 1000
                && candidate.extData[1]->type() == DRW_Variant::STRING
                && std::string(candidate.extData[1]->c_str())
                       == "HOST_XDATA_" + std::to_string(index)
                && candidate.extData[2]->code() == 1070
                && candidate.extData[2]->type() == DRW_Variant::INTEGER
                && candidate.extData[2]->i_val()
                       == static_cast<int>(300 + index)
                && candidate.mtext && candidate.mtext->extData.empty();
        };
        if (!matches(attribute))
            return false;
        DRW_Attrib copied(attribute);
        DRW_Attrib assigned;
        assigned = attribute;
        const bool copiesRetainHostXData = matches(copied) && matches(assigned);
        class ResetProbe final : public DRW_Attrib {
        public:
            using DRW_Attrib::resetDwgState;
        } resetProbe;
        static_cast<DRW_Attrib&>(resetProbe) = attribute;
        resetProbe.resetDwgState();
        return copiesRetainHostXData && resetProbe.extData.empty();
    };
    std::size_t insertCount = 0;
    std::size_t definitionCount = 0;
    for (const DRW_Entity* entity : data.mBlock->ent) {
        if (const auto* insert = dynamic_cast<const DRW_Insert*>(entity)) {
            ++insertCount;
            if (insert->attlist.size() != 4u)
                return false;
            for (std::size_t index = 0; index < insert->attlist.size(); ++index) {
                if (!insert->attlist[index]
                    || !hostXDataMatches(*insert->attlist[index], index))
                    return false;
            }
        } else if (const auto* definition =
                       dynamic_cast<const DRW_Attdef*>(entity)) {
            if (definitionCount >= 4u
                || !hostXDataMatches(*definition, 4u + definitionCount))
                return false;
            ++definitionCount;
        }
    }
    return insertCount == 1u && definitionCount == 4u;
}

bool embeddedAttributeFieldsMatch(const dx_data& data,
                                  bool longMText = false) {
    if (data.mBlock == nullptr)
        return false;
    const auto embeddedFieldsMatch = [](const DRW_MText& text,
                                        std::size_t index) {
        return text.m_definedHeightPresent
            && text.m_definedHeight == 200.0 + static_cast<double>(index)
            && text.m_backgroundFlags == 1
            && text.m_backgroundScale == 1.5
            && text.m_backgroundColor == 3
            && text.m_backgroundColorTrue == 0x123456
            && text.m_backgroundColorName == "named-swatch"
            && text.m_backgroundTransparency == 1234;
    };
    const auto expectedMText = [longMText](std::size_t index) {
        return longMText
            ? std::string(501u, static_cast<char>('A' + index))
            : std::string("EMBED_") + std::to_string(index);
    };
    std::size_t insertCount = 0;
    std::size_t definitionCount = 0;
    bool sentinelLineFound = false;
    std::size_t entityIndex = 0;
    for (const DRW_Entity* entity : data.mBlock->ent) {
        if (const auto* insert = dynamic_cast<const DRW_Insert*>(entity)) {
            ++insertCount;
            if (insert->attlist.size() != 4u)
                return false;
            for (std::size_t index = 0; index != insert->attlist.size(); ++index) {
                const auto& attribute = insert->attlist[index];
                if (!attribute || !attribute->mtext
                    || attribute->text != "fallback_" + std::to_string(index)
                    || attribute->mtext->text != expectedMText(index)
                    || attribute->tag != (index == 0 ? "#ODD_TAG" : "TAG" + std::to_string(index)))
                    return false;
                if (!embeddedFieldsMatch(*attribute->mtext, index))
                    return false;
            }
        } else if (const auto* definition = dynamic_cast<const DRW_Attdef*>(entity)) {
            const std::size_t index = 4u + definitionCount++;
            if (index > 7u || !definition->mtext
                || definition->text != "fallback_" + std::to_string(index)
                || definition->mtext->text != expectedMText(index)
                || definition->tag != (index == 4u ? "#ODD_TAG" : "TAG" + std::to_string(index))
                || definition->prompt != (index == 4u ? "#PROMPT" : "prompt"))
                return false;
            if (!embeddedFieldsMatch(*definition->mtext, index))
                return false;
        } else if (const auto* line = dynamic_cast<const DRW_Line*>(entity)) {
            sentinelLineFound = entityIndex + 1u == data.mBlock->ent.size()
                && line->basePoint.x == 71.0 && line->basePoint.y == 72.0
                && line->secPoint.x == 74.0 && line->secPoint.y == 75.0;
        }
        ++entityIndex;
    }
    return insertCount == 1u && definitionCount == 4u && sentinelLineFound;
}

bool generateZeroYHatch(const std::filesystem::path& path, bool binary) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
        return false;
    if (binary)
        stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags;
    if (binary)
        tags = std::make_unique<dxfWriterBinary>(&stream);
    else
        tags = std::make_unique<dxfWriterAscii>(&stream);
    tags->setVersion("AC1032", true);
    tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1032");
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "SECTION");
    tags->writeString(2, "ENTITIES");
    tags->writeString(0, "HATCH"); tags->writeString(5, "6000");
    tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
    tags->writeString(100, "AcDbHatch");
    tags->writeDouble(10, 0); tags->writeDouble(20, 0); tags->writeDouble(30, 0);
    tags->writeDouble(210, 0); tags->writeDouble(220, 0); tags->writeDouble(230, 1);
    tags->writeUtf8String(2, "SOLID"); tags->writeInt16(70, 1);
    tags->writeInt16(71, 0); tags->writeInt32(91, 1);
    tags->writeInt32(92, 0); tags->writeInt32(93, 1); tags->writeInt16(72, 1);
    tags->writeDouble(10, 1); tags->writeDouble(20, 2);
    tags->writeDouble(11, 4); tags->writeDouble(21, 0); // Explicit zero Y.
    tags->writeInt32(97, 0); tags->writeInt16(75, 0); tags->writeInt16(76, 1);
    tags->writeInt16(78, 0); tags->writeInt32(98, 0);
    tags->writeString(0, "LINE"); tags->writeString(5, "6001");
    tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
    tags->writeString(100, "AcDbLine");
    tags->writeDouble(10, 71); tags->writeDouble(20, 72); tags->writeDouble(30, 73);
    tags->writeDouble(11, 74); tags->writeDouble(21, 75); tags->writeDouble(31, 76);
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

bool verifyZeroYHatch(const std::filesystem::path& path) {
    dx_data data;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &data, false) || data.mBlock == nullptr
        || data.mBlock->ent.size() != 2u)
        return false;
    const auto* hatch = dynamic_cast<const DRW_Hatch*>(data.mBlock->ent.front());
    const auto* line = dynamic_cast<const DRW_Line*>(data.mBlock->ent.back());
    if (hatch == nullptr || hatch->looplist.size() != 1u || line == nullptr
        || line->basePoint.x != 71 || line->basePoint.y != 72
        || line->secPoint.x != 74 || line->secPoint.y != 75)
        return false;
    const auto* edge = hatch->looplist.front()->objlist.size() == 1u
        ? dynamic_cast<const DRW_Line*>(hatch->looplist.front()->objlist.front().get())
        : nullptr;
    return edge != nullptr && edge->secPoint.x == 4 && edge->secPoint.y == 0;
}

void testZeroYHatch(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-hatch-zero-y-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const bool generated = generateZeroYHatch(path, binary);
        const bool verified = generated && verifyZeroYHatch(path);
        t.expect(verified,
                 binary ? "binary DXF HATCH retains an explicit zero line-edge Y and following LINE"
                        : "ASCII DXF HATCH retains an explicit zero line-edge Y and following LINE");
        std::error_code error;
        std::filesystem::remove(path, error);
    }
}

class OuterAnnotativeRefusalInterface final : public dx_iface {
public:
    DRW_Attrib attribute;
    bool callbackRan {false};
    bool attributeWritten {true};

    void writeEntities() override {
        callbackRan = true;
        attributeWritten = dxfW->writeAttrib(
            &attribute, DRW::DxfModelSpaceBlockRecordHandle);
    }
};

void testR2018OuterAnnotativeDxfRefusal(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-attribute-outer-annotation-refusal-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        {
            std::ofstream seed(output, std::ios::binary | std::ios::trunc);
            seed << "existing drawing sentinel\n";
        }
        OuterAnnotativeRefusalInterface adapter;
        dx_data data;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        adapter.attribute.handle = 0xA001u;
        adapter.attribute.tag = "ANNOTATIVE_TAG";
        adapter.attribute.text = "value";
        adapter.attribute.m_attributeType = 2;
        adapter.attribute.mtext = std::make_unique<DRW_MText>();
        adapter.attribute.mtext->text = "embedded\\Ptext";
        adapter.attribute.m_r2018OuterAnnotativeData = {0xA5u, 0x5Au};
        adapter.attribute.m_r2018OuterAnnotativeAppHandle = 0x14u;
        dxfRW writer(output.string().c_str());
        adapter.dxfW = &writer;
        const bool written = writer.write(&adapter, DRW::AC1032, binary);
        adapter.dxfW = nullptr;
        std::ifstream preserved(output, std::ios::binary);
        const std::string existing((std::istreambuf_iterator<char>(preserved)),
                                   std::istreambuf_iterator<char>());
        t.expect(!written && adapter.callbackRan && !adapter.attributeWritten
                     && existing == "existing drawing sentinel\n",
                 binary
                     ? "binary DXF export refuses unrepresented outer DWG annotation before publication"
                     : "ASCII DXF export refuses unrepresented outer DWG annotation before publication");
        std::error_code error;
        std::filesystem::remove(output, error);
    }
}

// Exercise the core ATTDEF callback/writer explicitly: the CLI's absent
// ATTDEF cache/emission route is separate7F work, not this orientation fix.
class EmbeddedOrientationInterface final : public dx_iface {
public:
    void addAttDef(const DRW_Attdef& value) override {
        currentBlock->ent.push_back(new DRW_Attdef(value));
    }
    void writeEntities() override {
        for (auto* entity : cData->mBlock->ent) {
            if (auto* attribute = dynamic_cast<DRW_Attdef*>(entity))
                dxfW->writeAttdef(attribute);
            else writeEntity(entity);
        }
    }
};

class MTextChunkWriterInterface final : public dx_iface {
public:
    DRW_MText standalone;
    DRW_Attrib attribute;
    DRW_Attdef definition;
    DRW_Line sentinel;
    bool emitted {false};

    void writeEntities() override {
        emitted = dxfW->writeMText(&standalone);
        emitted = dxfW->writeAttrib(
            &attribute, DRW::DxfModelSpaceBlockRecordHandle) && emitted;
        emitted = dxfW->writeAttdef(&definition) && emitted;
        emitted = dxfW->writeLine(&sentinel) && emitted;
    }
};

std::string repeatText(const std::string& text, std::size_t count) {
    std::string result;
    result.reserve(text.size() * count);
    for (std::size_t index = 0; index < count; ++index)
        result += text;
    return result;
}

bool mtextChunkTagsMatch(const std::vector<std::pair<int, std::string>>& tags,
                         const std::string& expected,
                         const std::vector<std::size_t>& expectedBytes = {}) {
    if (tags.empty())
        return false;
    std::string joined;
    for (std::size_t index = 0; index < tags.size(); ++index) {
        const bool final = index + 1u == tags.size();
        if (tags[index].first != (final ? 1 : 3)
            || tags[index].second.size() > 250u)
            return false;
        if (!expectedBytes.empty()
            && (index >= expectedBytes.size()
                || tags[index].second.size() != expectedBytes[index]))
            return false;
        joined += tags[index].second;
    }
    if (!expectedBytes.empty() && expectedBytes.size() != tags.size())
        return false;
    return joined == expected;
}

bool writeMTextChunkTags(const std::string& text, const std::string& version,
                         const std::string& codePage, bool binary,
                         DRW::DxfTextWritePolicy policy,
                         std::vector<std::pair<int, std::string>>& tags) {
    std::ostringstream bytes(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion(version, true);
    writer->setCodePage(codePage);
    writer->setTextWritePolicy(policy);
    if (!writer->writeUtf8MTextChunks(text, 3, 1, 250u, 250u)
        || writer->hasWriteError())
        return false;
    tags = readTextChunkTags(bytes.str(), binary);
    return true;
}

std::vector<std::string> dxfRecordNames(const std::filesystem::path& path,
                                        bool binary) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return {};
    if (binary)
        stream.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    std::vector<std::string> names;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0)
            names.push_back(reader->getString());
    }
    return names;
}

void testMTextChunkWireBoundaries(TestContext& t) {
    struct Boundary {
        std::size_t chars;
        std::vector<std::size_t> bytes;
    };
    const std::vector<Boundary> asciiBoundaries{
        {249u, {249u}}, {250u, {250u}}, {251u, {250u, 1u}},
        {499u, {250u, 249u}}, {500u, {250u, 249u, 1u}},
        {501u, {250u, 250u, 1u}}
    };
    for (const bool binary : {false, true}) {
        for (const auto policy : {DRW::DxfTextWritePolicy::Compatible,
                                  DRW::DxfTextWritePolicy::RequireLossless}) {
            for (const Boundary& boundary : asciiBoundaries) {
                const std::string text(boundary.chars, 'A');
                std::vector<std::pair<int, std::string>> tags;
                const bool written = writeMTextChunkTags(
                    text, "AC1032", "UTF-8", binary, policy, tags);
                t.expect(written
                             && mtextChunkTagsMatch(tags, text,
                                                    boundary.bytes),
                         binary
                             ? "binary MTEXT chunks obey exact character boundaries and short final group 1"
                             : "ASCII MTEXT chunks obey exact character boundaries and short final group 1");
            }

            const std::string utf8 = repeatText("\xC3\xA9", 251u);
            std::vector<std::pair<int, std::string>> utf8Tags;
            const bool utf8Written = writeMTextChunkTags(
                utf8, "AC1032", "UTF-8", binary, policy, utf8Tags);
            t.expect(utf8Written && mtextChunkTagsMatch(utf8Tags, utf8),
                     binary
                         ? "binary MTEXT preserves multibyte UTF-8 across encoded chunk boundaries"
                         : "ASCII MTEXT preserves multibyte UTF-8 across encoded chunk boundaries");

            const std::string dbcs = repeatText("\xE3\x81\x82", 251u);
            DRW_TextCodec expectedEncoder;
            expectedEncoder.setVersion("AC1018", true);
            expectedEncoder.setCodePage("ANSI_932", true);
            const std::string encodedDbcs = expectedEncoder.fromUtf8(dbcs);
            std::vector<std::pair<int, std::string>> dbcsTags;
            const bool dbcsWritten = writeMTextChunkTags(
                dbcs, "AC1018", "ANSI_932", binary, policy, dbcsTags);
            t.expect(dbcsWritten
                         && mtextChunkTagsMatch(dbcsTags, encodedDbcs),
                     binary
                         ? "binary legacy MTEXT chunks preserve complete DBCS scalars"
                         : "ASCII legacy MTEXT chunks preserve complete DBCS scalars");

            const std::string caret = std::string(249u, 'C') + "^M";
            const std::string caretWire = caret;
            const std::vector<std::size_t> caretChunkBytes{249u, 2u};
            std::vector<std::pair<int, std::string>> caretTags;
            const bool caretWritten = writeMTextChunkTags(
                caret, "AC1032", "UTF-8", binary, policy, caretTags);
            t.expect(caretWritten
                         && mtextChunkTagsMatch(caretTags, caretWire,
                                                caretChunkBytes),
                         "MTEXT caret notation remains together at a tag boundary");

            std::vector<std::pair<int, std::string>> emptyTags;
            const bool emptyWritten = writeMTextChunkTags(
                "", "AC1032", "UTF-8", binary, policy, emptyTags);
            t.expect(emptyWritten && emptyTags.size() == 1u
                         && emptyTags.front().first == 1
                         && emptyTags.front().second.empty(),
                     binary
                         ? "binary empty MTEXT is represented by one empty group 1"
                         : "ASCII empty MTEXT is represented by one empty group 1");

            const std::vector<std::pair<std::string, std::string>> lineEndings{
                {"first\nsecond", "first\\Psecond"},
                {"first\r\nsecond", "first\\Psecond"},
                {"a\nb\r\nc", "a\\Pb\\Pc"}
            };
            for (const auto& lineEnding : lineEndings) {
                std::vector<std::pair<int, std::string>> newlineTags;
                const bool newlineWritten = writeMTextChunkTags(
                    lineEnding.first, "AC1032", "UTF-8", binary, policy,
                    newlineTags);
                t.expect(newlineWritten
                             && mtextChunkTagsMatch(newlineTags,
                                                    lineEnding.second),
                         binary
                             ? "binary MTEXT normalizes LF and CRLF to paragraph markers"
                             : "ASCII MTEXT normalizes LF and CRLF to paragraph markers");
            }

            const auto refusesWithoutOutput = [binary, policy](
                const std::string& value) {
                std::ostringstream bytes(std::ios::out | std::ios::binary);
                std::unique_ptr<dxfWriter> writer = binary
                    ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
                    : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
                writer->setVersion("AC1032", true);
                writer->setCodePage("UTF-8");
                writer->setTextWritePolicy(policy);
                const bool accepted = writer->writeUtf8MTextChunks(
                    value, 3, 1, 250u, 250u);
                return !accepted && writer->hasWriteError()
                    && bytes.str().empty();
            };
            t.expect(refusesWithoutOutput("before\rafter"),
                     binary
                         ? "binary MTEXT refuses bare CR before writing any group"
                         : "ASCII MTEXT refuses bare CR before writing any group");
            t.expect(refusesWithoutOutput(std::string("before\0after", 12u)),
                     binary
                         ? "binary MTEXT refuses NUL before writing any group"
                         : "ASCII MTEXT refuses NUL before writing any group");
        }

        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-mtext-shared-chunker-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string text(501u, 'Z');
        MTextChunkWriterInterface adapter;
        adapter.standalone.handle = 0xC101u;
        adapter.standalone.text = text;
        adapter.standalone.height = 2.5;
        adapter.attribute.handle = 0xC102u;
        adapter.attribute.tag = "CHUNK_ATTRIB";
        adapter.attribute.text = "fallback";
        adapter.attribute.mtext = std::make_unique<DRW_MText>();
        adapter.attribute.mtext->text = text;
        adapter.attribute.mtext->height = 2.5;
        adapter.definition.handle = 0xC103u;
        adapter.definition.tag = "CHUNK_ATTDEF";
        adapter.definition.prompt = "prompt";
        adapter.definition.text = "fallback";
        adapter.definition.mtext = std::make_unique<DRW_MText>();
        adapter.definition.mtext->text = text;
        adapter.definition.mtext->height = 2.5;
        adapter.sentinel.handle = 0xC104u;
        adapter.sentinel.basePoint = DRW_Coord(71.0, 72.0, 73.0);
        adapter.sentinel.secPoint = DRW_Coord(74.0, 75.0, 76.0);
        dx_data data;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        dxfRW facade(output.string().c_str());
        facade.setDxfTextWritePolicy(
            DRW::DxfTextWritePolicy::RequireLossless);
        adapter.dxfW = &facade;
        const bool written = facade.write(&adapter, DRW::AC1032, binary);
        adapter.dxfW = nullptr;
        const auto standalone = readMTextContentTags(output, binary, "MTEXT");
        const auto attribute = readMTextContentTags(output, binary, "ATTRIB");
        const auto definition = readMTextContentTags(output, binary, "ATTDEF");
        const auto names = dxfRecordNames(output, binary);
        const auto line = std::find(names.begin(), names.end(), "LINE");
        const auto definitionRecord = std::find(names.begin(), names.end(), "ATTDEF");
        const bool sentinelAfter = line != names.end()
            && definitionRecord != names.end() && definitionRecord < line;
        t.expect(written && adapter.emitted
                     && mtextChunkTagsMatch(standalone, text,
                                            {250u, 250u, 1u})
                     && mtextChunkTagsMatch(attribute, text,
                                            {250u, 250u, 1u})
                     && mtextChunkTagsMatch(definition, text,
                                            {250u, 250u, 1u})
                     && sentinelAfter,
                 binary
                     ? "binary standalone, embedded ATTRIB and ATTDEF share chunking and retain the following LINE"
                     : "ASCII standalone, embedded ATTRIB and ATTDEF share chunking and retain the following LINE");
        std::error_code error;
        std::filesystem::remove(output, error);

        const auto newlineOutput = std::filesystem::temp_directory_path()
            / ("libdxfrw-mtext-newline-scope-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        MTextChunkWriterInterface newlineAdapter;
        newlineAdapter.standalone.handle = 0xC201u;
        newlineAdapter.standalone.text = "standalone\nnext";
        newlineAdapter.standalone.height = 2.5;
        newlineAdapter.attribute.handle = 0xC202u;
        newlineAdapter.attribute.tag = "NEWLINE_ATTRIB";
        newlineAdapter.attribute.text = "fallback";
        newlineAdapter.attribute.mtext = std::make_unique<DRW_MText>();
        newlineAdapter.attribute.mtext->text = "attribute\r\nnext";
        newlineAdapter.attribute.mtext->height = 2.5;
        newlineAdapter.definition.handle = 0xC203u;
        newlineAdapter.definition.tag = "NEWLINE_ATTDEF";
        newlineAdapter.definition.prompt = "prompt";
        newlineAdapter.definition.text = "fallback";
        newlineAdapter.definition.mtext = std::make_unique<DRW_MText>();
        newlineAdapter.definition.mtext->text = "definition\nline2\r\nline3";
        newlineAdapter.definition.mtext->height = 2.5;
        newlineAdapter.sentinel.handle = 0xC204u;
        newlineAdapter.sentinel.basePoint = DRW_Coord(71.0, 72.0, 73.0);
        newlineAdapter.sentinel.secPoint = DRW_Coord(74.0, 75.0, 76.0);
        dx_data newlineData;
        newlineAdapter.cData = &newlineData;
        newlineAdapter.currentBlock = newlineData.mBlock;
        dxfRW newlineFacade(newlineOutput.string().c_str());
        newlineFacade.setDxfTextWritePolicy(
            DRW::DxfTextWritePolicy::RequireLossless);
        newlineAdapter.dxfW = &newlineFacade;
        const bool newlineWritten = newlineFacade.write(
            &newlineAdapter, DRW::AC1032, binary);
        newlineAdapter.dxfW = nullptr;
        const auto standaloneNewline = readMTextContentTags(
            newlineOutput, binary, "MTEXT");
        const auto attributeNewline = readMTextContentTags(
            newlineOutput, binary, "ATTRIB");
        const auto definitionNewline = readMTextContentTags(
            newlineOutput, binary, "ATTDEF");
        const auto newlineNames = dxfRecordNames(newlineOutput, binary);
        const auto newlineLine = std::find(
            newlineNames.begin(), newlineNames.end(), "LINE");
        const bool newlineSentinelAfter = newlineLine != newlineNames.end()
            && std::find(newlineNames.begin(), newlineNames.end(), "ATTDEF")
                < newlineLine;
        t.expect(newlineWritten && newlineAdapter.emitted,
                 binary
                     ? "binary MTEXT newline composed writer succeeds"
                     : "ASCII MTEXT newline composed writer succeeds");
        t.expect(mtextChunkTagsMatch(
                     standaloneNewline, "standalone\\Pnext"),
                 binary
                     ? "binary standalone MTEXT emits canonical paragraph marker"
                     : "ASCII standalone MTEXT emits canonical paragraph marker");
        t.expect(mtextChunkTagsMatch(attributeNewline, "attribute\\Pnext"),
                 binary
                     ? "binary embedded ATTRIB MTEXT emits canonical paragraph marker"
                     : "ASCII embedded ATTRIB MTEXT emits canonical paragraph marker");
        t.expect(mtextChunkTagsMatch(
                     definitionNewline, "definition\\Pline2\\Pline3"),
                 binary
                     ? "binary embedded ATTDEF MTEXT emits canonical paragraph markers"
                     : "ASCII embedded ATTDEF MTEXT emits canonical paragraph markers");
        t.expect(newlineSentinelAfter,
                 binary
                     ? "binary newline-bearing nested MTEXT preserves the following LINE"
                     : "ASCII newline-bearing nested MTEXT preserves the following LINE");
        std::filesystem::remove(newlineOutput, error);

        const auto refusedOutput = std::filesystem::temp_directory_path()
            / ("libdxfrw-mtext-bare-cr-refusal-" + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string existingOutput = "preserve-existing-output\n";
        {
            std::ofstream seed(refusedOutput,
                               std::ios::binary | std::ios::trunc);
            seed << existingOutput;
        }
        adapter.standalone.text = "before\rafter";
        dxfRW refusingFacade(refusedOutput.string().c_str());
        refusingFacade.setDxfTextWritePolicy(
            DRW::DxfTextWritePolicy::RequireLossless);
        adapter.dxfW = &refusingFacade;
        const bool refused = !refusingFacade.write(
            &adapter, DRW::AC1032, binary);
        adapter.dxfW = nullptr;
        std::ifstream preservedInput(refusedOutput, std::ios::binary);
        const std::string preservedOutput(
            (std::istreambuf_iterator<char>(preservedInput)),
            std::istreambuf_iterator<char>());
        t.expect(refused && preservedOutput == existingOutput,
                 binary
                     ? "binary bare-CR MTEXT refusal preserves existing destination"
                     : "ASCII bare-CR MTEXT refusal preserves existing destination");
        std::filesystem::remove(refusedOutput, error);
    }

    // Issue #1408 reports a CR after literal ^M^J and Unicode-escape content.
    // This locally generated shape is not the peer's unavailable drawing; it
    // pins the current fail-closed contract across the older/default and
    // modern DXF text encodings so no bare CR can become an empty group-code
    // line or a truncated following value.
    const std::string issueShapedMText =
        "{\\Fgdt;r}%%v1%%v2%%v%%v%%v^M^J10" + std::string("\r")
        + "Steel wing plate (site welding)";
    for (const char* version : {"AC1018", "AC1021", "AC1032"}) {
        const char* codePage = std::string(version) == "AC1018"
            ? "ANSI_1252" : "UTF-8";
        for (const bool binary : {false, true}) {
            for (const DRW::DxfTextWritePolicy policy : {
                     DRW::DxfTextWritePolicy::Compatible,
                     DRW::DxfTextWritePolicy::RequireLossless}) {
                std::ostringstream bytes(std::ios::out | std::ios::binary);
                std::unique_ptr<dxfWriter> writer = binary
                    ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
                    : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
                writer->setVersion(version, true);
                writer->setCodePage(codePage);
                writer->setTextWritePolicy(policy);
                const bool accepted = writer->writeUtf8MTextChunks(
                    issueShapedMText, 3, 1, 250u, 250u);
                t.expect(!accepted && writer->hasWriteError()
                             && bytes.str().empty(),
                         "issue-shaped bare-CR MTEXT is rejected atomically across DXF versions and framings");
            }
        }
    }
}

void testEmbeddedMTextColumnRefusal(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-embedded-mtext-column-refusal-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const auto verifySentinel = [&output]() {
            std::ifstream preserved(output, std::ios::binary);
            const std::string contents(
                (std::istreambuf_iterator<char>(preserved)),
                std::istreambuf_iterator<char>());
            return contents == "existing drawing sentinel\n";
        };
        {
            std::ofstream seed(output, std::ios::binary | std::ios::trunc);
            seed << "existing drawing sentinel\n";
        }
        OuterAnnotativeRefusalInterface attribAdapter;
        dx_data attribData;
        attribAdapter.cData = &attribData;
        attribAdapter.currentBlock = attribData.mBlock;
        attribAdapter.attribute.handle = 0xA101u;
        attribAdapter.attribute.tag = "COLUMN_ATTRIB";
        attribAdapter.attribute.text = "fallback";
        attribAdapter.attribute.mtext = std::make_unique<DRW_MText>();
        attribAdapter.attribute.mtext->text = "embedded";
        attribAdapter.attribute.mtext->m_r2018ColumnType = 1;
        attribAdapter.attribute.mtext->m_r2018ColumnCount = 2;
        attribAdapter.attribute.mtext->m_r2018ColumnWidth = 4;
        dxfRW attribWriter(output.string().c_str());
        attribAdapter.dxfW = &attribWriter;
        const bool attribWritten = attribWriter.write(
            &attribAdapter, DRW::AC1032, binary);
        attribAdapter.dxfW = nullptr;
        const bool attribRefused = !attribWritten
            && attribAdapter.callbackRan && !attribAdapter.attributeWritten
            && verifySentinel();

        {
            std::ofstream seed(output, std::ios::binary | std::ios::trunc);
            seed << "existing drawing sentinel\n";
        }
        EmbeddedOrientationInterface attdefAdapter;
        dx_data attdefData;
        auto* attdef = new DRW_Attdef();
        attdef->handle = 0xA102u;
        attdef->tag = "COLUMN_ATTDEF";
        attdef->prompt = "column prompt";
        attdef->text = "fallback";
        attdef->mtext = std::make_unique<DRW_MText>();
        attdef->mtext->text = "embedded";
        attdef->mtext->m_r2018ColumnType = 1;
        attdef->mtext->m_r2018ColumnCount = 2;
        attdef->mtext->m_r2018ColumnWidth = 4;
        attdefData.mBlock->ent.push_back(attdef);
        const bool attdefWritten = attdefAdapter.fileExport(
            output.string(), DRW::AC1032, binary, &attdefData, false);
        const bool attdefRefused = !attdefWritten && verifySentinel();

        t.expect(attribRefused && attdefRefused,
                 binary
                     ? "binary ATTRIB/ATTDEF refuse standalone column state without replacing output"
                     : "ASCII ATTRIB/ATTDEF refuse standalone column state without replacing output");
        std::error_code error;
        std::filesystem::remove(output, error);
    }
}

class DownlevelEmbeddedMTextInterface final : public dx_iface {
public:
    DRW_Attrib attribute;
    DRW_Attdef definition;
    bool callbackRan {false};
    bool attributeWritten {true};
    bool definitionWritten {true};
    bool emitAttribute {true};
    bool emitDefinition {true};

    void writeEntities() override {
        callbackRan = true;
        attributeWritten = !emitAttribute || dxfW->writeAttrib(
            &attribute, DRW::DxfModelSpaceBlockRecordHandle);
        definitionWritten = !emitDefinition || dxfW->writeAttdef(&definition);
    }
};

void testEmbeddedMTextDowngradeRefusal(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto output = std::filesystem::temp_directory_path()
            / ("libdxfrw-embedded-mtext-downlevel-refusal-"
               + std::to_string(nonce)
               + (binary ? "-binary.dxf" : "-ascii.dxf"));
        const std::string existing = "existing drawing sentinel\n";
        {
            std::ofstream seed(output, std::ios::binary | std::ios::trunc);
            seed << existing;
        }

        DownlevelEmbeddedMTextInterface adapter;
        dx_data data;
        adapter.cData = &data;
        adapter.currentBlock = data.mBlock;
        adapter.attribute.handle = 0xA111u;
        adapter.attribute.tag = "DOWNLEVEL_ATTRIB";
        adapter.attribute.text = "fallback attribute";
        adapter.attribute.mtext = std::make_unique<DRW_MText>();
        adapter.attribute.mtext->text = "multiline\\Pattribute";
        adapter.attribute.mtext->height = 2.5;
        adapter.definition.handle = 0xA112u;
        adapter.definition.tag = "DOWNLEVEL_ATTDEF";
        adapter.definition.prompt = "attribute prompt";
        adapter.definition.text = "fallback definition";
        adapter.definition.mtext = std::make_unique<DRW_MText>();
        adapter.definition.mtext->text = "multiline\\Pdefinition";
        adapter.definition.mtext->height = 2.5;

        dxfRW writer(output.string().c_str());
        adapter.dxfW = &writer;
        for (const bool testDefinition : {false, true}) {
            {
                std::ofstream seed(output, std::ios::binary | std::ios::trunc);
                seed << existing;
            }
            adapter.callbackRan = false;
            adapter.attributeWritten = true;
            adapter.definitionWritten = true;
            adapter.emitAttribute = !testDefinition;
            adapter.emitDefinition = testDefinition;
            const bool refused = !writer.write(&adapter, DRW::AC1027, binary);
            const auto omission = writer.leftOut().find(
                "multiline attribute (not in this DXF version)");
            std::ifstream preservedInput(output, std::ios::binary);
            const std::string preserved(
                (std::istreambuf_iterator<char>(preservedInput)),
                std::istreambuf_iterator<char>());
            const bool reported = writer.leftOut().size() == 1u
                && omission != writer.leftOut().end() && omission->second == 1u;
            const bool recordRefused = testDefinition
                ? !adapter.definitionWritten && adapter.attributeWritten
                : !adapter.attributeWritten && adapter.definitionWritten;
            t.expect(refused && adapter.callbackRan && recordRefused
                         && reported && preserved == existing,
                     binary
                         ? (testDefinition
                                ? "binary pre-R2018 ATTDEF MTEXT downgrade is reported and destination remains unchanged"
                                : "binary pre-R2018 ATTRIB MTEXT downgrade is reported and destination remains unchanged")
                         : (testDefinition
                                ? "ASCII pre-R2018 ATTDEF MTEXT downgrade is reported and destination remains unchanged"
                                : "ASCII pre-R2018 ATTRIB MTEXT downgrade is reported and destination remains unchanged"));

            if (testDefinition)
                adapter.definition.mtext.reset();
            else
                adapter.attribute.mtext.reset();
            const bool retried = writer.write(&adapter, DRW::AC1027, binary);
            const auto records = dxfRecordNames(output, binary);
            const std::string expectedRecord = testDefinition ? "ATTDEF" : "ATTRIB";
            t.expect(retried && writer.leftOut().empty()
                         && std::find(records.begin(), records.end(), expectedRecord)
                                != records.end(),
                     binary
                         ? (testDefinition
                                ? "binary same-writer retry emits ATTDEF after removing unsupported embedded MTEXT"
                                : "binary same-writer retry emits ATTRIB after removing unsupported embedded MTEXT")
                         : (testDefinition
                                ? "ASCII same-writer retry emits ATTDEF after removing unsupported embedded MTEXT"
                                : "ASCII same-writer retry emits ATTRIB after removing unsupported embedded MTEXT"));
        }
        adapter.dxfW = nullptr;
        std::error_code error;
        std::filesystem::remove(output, error);
    }
}

void testEmbeddedMTextXdataRefusal(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (const bool binary : {false, true}) {
        for (const bool testDefinition : {false, true}) {
            const auto output = std::filesystem::temp_directory_path()
                / ("libdxfrw-embedded-mtext-xdata-refusal-"
                   + std::to_string(nonce)
                   + (binary ? "-binary-" : "-ascii-")
                   + (testDefinition ? "attdef.dxf" : "attrib.dxf"));
            const std::string sentinel = "embedded XDATA output sentinel\n";
            {
                std::ofstream seed(output, std::ios::binary | std::ios::trunc);
                seed << sentinel;
            }

            DownlevelEmbeddedMTextInterface adapter;
            dx_data data;
            adapter.cData = &data;
            adapter.currentBlock = data.mBlock;
            adapter.attribute.handle = 0xA121u;
            adapter.attribute.tag = "NESTED_XDATA_ATTRIB";
            adapter.attribute.text = "fallback";
            adapter.attribute.mtext = std::make_unique<DRW_MText>();
            adapter.attribute.mtext->text = "nested body";
            adapter.attribute.mtext->extData.push_back(
                std::make_shared<DRW_Variant>(1001, "NESTED_APP"));
            adapter.attribute.mtext->extData.push_back(
                std::make_shared<DRW_Variant>(1000, "nested payload"));
            adapter.definition.handle = 0xA122u;
            adapter.definition.tag = "NESTED_XDATA_ATTDEF";
            adapter.definition.prompt = "prompt";
            adapter.definition.text = "fallback";
            adapter.definition.mtext = std::make_unique<DRW_MText>();
            adapter.definition.mtext->text = "nested body";
            adapter.definition.mtext->extData.push_back(
                std::make_shared<DRW_Variant>(1001, "NESTED_APP"));
            adapter.definition.mtext->extData.push_back(
                std::make_shared<DRW_Variant>(1000, "nested payload"));
            adapter.emitAttribute = !testDefinition;
            adapter.emitDefinition = testDefinition;

            dxfRW writer(output.string().c_str());
            adapter.dxfW = &writer;
            const bool refused = !writer.write(&adapter, DRW::AC1032, binary);
            const auto omission = writer.leftOut().find(
                "embedded MTEXT XDATA (scope not qualified)");
            std::ifstream afterRefusal(output, std::ios::binary);
            const std::string preserved{
                std::istreambuf_iterator<char>(afterRefusal),
                std::istreambuf_iterator<char>()};
            const bool recordRefused = testDefinition
                ? !adapter.definitionWritten && adapter.attributeWritten
                : !adapter.attributeWritten && adapter.definitionWritten;
            t.expect(refused && recordRefused && writer.leftOut().size() == 1u
                         && omission != writer.leftOut().end()
                         && omission->second == 1u && preserved == sentinel,
                     binary
                         ? (testDefinition
                                ? "binary ATTDEF embedded-MTEXT XDATA is explicitly refused atomically"
                                : "binary ATTRIB embedded-MTEXT XDATA is explicitly refused atomically")
                         : (testDefinition
                                ? "ASCII ATTDEF embedded-MTEXT XDATA is explicitly refused atomically"
                                : "ASCII ATTRIB embedded-MTEXT XDATA is explicitly refused atomically"));

            if (testDefinition)
                adapter.definition.mtext->extData.clear();
            else
                adapter.attribute.mtext->extData.clear();
            const bool retried = writer.write(&adapter, DRW::AC1032, binary);
            const auto records = dxfRecordNames(output, binary);
            const std::string expectedRecord = testDefinition ? "ATTDEF" : "ATTRIB";
            t.expect(retried && writer.leftOut().empty()
                         && std::find(records.begin(), records.end(), expectedRecord)
                                != records.end(),
                     binary
                         ? (testDefinition
                                ? "binary ATTDEF retries after explicitly removing unrepresentable nested XDATA"
                                : "binary ATTRIB retries after explicitly removing unrepresentable nested XDATA")
                         : (testDefinition
                                ? "ASCII ATTDEF retries after explicitly removing unrepresentable nested XDATA"
                                : "ASCII ATTRIB retries after explicitly removing unrepresentable nested XDATA"));
            adapter.dxfW = nullptr;
            std::error_code error;
            std::filesystem::remove(output, error);
        }
    }
}

namespace embeddedAlignmentControls {
using independentLayoutWire::AttdefWireTag;
using independentLayoutWire::attdefWireTags;
constexpr unsigned count=6u;
struct Profile {DRW_Coord alignment,insertion,base;bool embedded,justified;};
Profile profile(unsigned index,bool definition) {
    const double n=definition?10.:30.;
    Profile p{{n+1,n+2,n+3},{n+11,n+12,n+13},{n+101,n+102,n+103},index!=5u,index!=3u&&index!=4u};
    if(index==1u)p.insertion=p.alignment;
    if(index==2u||index==3u)p.alignment={0,0,0};
    if(index==5u){p.alignment.z=0;p.base.z=0;}
    return p;
}
bool equal(const DRW_Coord& a,const DRW_Coord& b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
std::string hex(std::uint32_t value){std::ostringstream out;out<<std::hex<<std::uppercase<<value;return out.str();}
bool source(const std::filesystem::path& path,bool binary) {
    std::ofstream stream(path,std::ios::binary|std::ios::trunc);if(binary)stream.write("AutoCAD Binary DXF\r\n\032\0",22);
    std::unique_ptr<dxfWriter> writer=binary?std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream)):std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1032",true);
    const auto s=[&](int code,const std::string& value){writer->writeUtf8String(code,value);};
    const auto i=[&](int code,int value){writer->writeInt16(code,value);};
    const auto point=[&](int code,const DRW_Coord& p){writer->writeDouble(code,p.x);writer->writeDouble(code+10,p.y);writer->writeDouble(code+20,p.z);};
    s(0,"SECTION");s(2,"HEADER");s(9,"$ACADVER");s(1,"AC1032");s(0,"ENDSEC");s(0,"SECTION");s(2,"TABLES");
    s(0,"TABLE");s(2,"BLOCK_RECORD");s(5,"8");s(100,"AcDbSymbolTable");i(70,3);
    for(const auto& record:std::array<std::pair<const char*,const char*>,3>{{{"1F","*Model_Space"},{"1B","*Paper_Space"},{"B0","ALIGN_BLOCK"}}}) {
        s(0,"BLOCK_RECORD");s(5,record.first);s(330,"8");s(100,"AcDbSymbolTableRecord");s(100,"AcDbBlockTableRecord");s(2,record.second);i(70,0);
    }
    s(0,"ENDTAB");s(0,"ENDSEC");s(0,"SECTION");s(2,"BLOCKS");s(0,"BLOCK");s(5,"B1");s(330,"B0");
    s(100,"AcDbEntity");s(8,"0");s(100,"AcDbBlockBegin");s(2,"ALIGN_BLOCK");i(70,0);point(10,{0,0,0});
    const auto attribute=[&](unsigned index,bool definition) {
        const auto p=profile(index,definition);s(0,definition?"ATTDEF":"ATTRIB");s(5,hex((definition?0xA10u:0xE20u)+index));s(330,definition?"B0":"E1");
        s(102,"{ALIGN_SHADOW");point(11,{901,902,903});s(102,"}");
        s(100,"AcDbEntity");s(8,"0");s(100,"AcDbText");point(10,p.base);writer->writeDouble(40,1);s(1,"fallback_"+std::to_string(index));
        point(11,p.alignment);s(100,definition?"AcDbAttributeDefinition":"AcDbAttribute");
        if(definition)s(3,"prompt_"+std::to_string(index));s(2,std::string(definition?"DEF_":"ATTR_")+std::to_string(index));i(70,0);i(74,p.justified?3:0);i(280,1);
        if(p.embedded) {
            i(71,definition?4:2);i(72,0);point(11,p.alignment);s(101,"Embedded Object");point(10,p.insertion);
            writer->writeDouble(40,1);writer->writeDouble(41,5);i(71,1);i(72,1);s(1,"nested_"+std::to_string(index));point(11,{0,1,0});
        }
    };
    for(unsigned n=0u;n<count;++n)attribute(n,true);
    s(0,"ENDBLK");s(5,"B2");s(330,"B0");s(100,"AcDbEntity");s(8,"0");s(100,"AcDbBlockEnd");s(0,"ENDSEC");
    s(0,"SECTION");s(2,"ENTITIES");s(0,"INSERT");s(5,"E1");s(330,"1F");s(100,"AcDbEntity");s(8,"0");s(100,"AcDbBlockReference");
    s(2,"ALIGN_BLOCK");i(66,1);point(10,{1,2,3});for(unsigned n=0u;n<count;++n)attribute(n,false);
    s(0,"SEQEND");s(5,"E2");s(330,"E1");s(100,"AcDbEntity");s(8,"0");
    s(0,"LINE");s(5,"E3");s(330,"1F");s(100,"AcDbEntity");s(8,"0");s(100,"AcDbLine");point(10,{71,72,73});point(11,{74,75,76});
    s(0,"ENDSEC");s(0,"EOF");writer.reset();stream.flush();return stream.good();
}
struct Selection {std::array<DRW_Attdef*,count> definitions{};DRW_Insert* parent=nullptr;DRW_Line* line=nullptr;std::uint32_t blockRecord=0u;};
Selection select(dx_data& data) {
    Selection out;
    for(const auto& row:data.blockRecords)if(row.name=="ALIGN_BLOCK"){if(out.blockRecord)return {};out.blockRecord=row.handle;}
    for(auto* block:data.blocks)if(block&&block->name=="ALIGN_BLOCK")for(auto* entity:block->ent)if(auto* value=dynamic_cast<DRW_Attdef*>(entity)) {
        for(unsigned n=0u;n<count;++n)if(value->tag=="DEF_"+std::to_string(n)){if(out.definitions[n])return {};out.definitions[n]=value;}
    }
    if(data.mBlock)for(auto* entity:data.mBlock->ent) {
        if(auto* value=dynamic_cast<DRW_Insert*>(entity))if(value->name=="ALIGN_BLOCK"){if(out.parent)return {};out.parent=value;}
        if(auto* value=dynamic_cast<DRW_Line*>(entity)){if(out.line)return {};out.line=value;}
    }
    return out;
}
bool model(const Selection& selected,bool owners) {
    if(!selected.blockRecord||!selected.parent||!selected.line||selected.parent->attlist.size()!=count||!selected.parent->seqEndEntity
        ||!equal(selected.parent->basePoint,{1,2,3})||!equal(selected.line->basePoint,{71,72,73})||!equal(selected.line->secPoint,{74,75,76}))return false;
    if(owners&&(selected.parent->parentHandle!=DRW::DxfModelSpaceBlockRecordHandle||selected.parent->seqEndEntity->parentHandle!=selected.parent->handle))return false;
    for(unsigned kind=0u;kind<2u;++kind)for(unsigned n=0u;n<count;++n) {
        const bool definition=kind==0u;const auto p=profile(n,definition);
        const DRW_Attrib* value=definition?selected.definitions[n]:selected.parent->attlist[n].get();
        if(!value||!equal(value->basePoint,p.base)||!equal(value->secPoint,p.alignment)||value->height!=1||value->lockPosition!=true
            ||value->text!="fallback_"+std::to_string(n)||value->tag!=std::string(definition?"DEF_":"ATTR_")+std::to_string(n)
            ||value->alignH!=DRW_Text::HLeft||value->alignV!=(p.justified?DRW_Text::VTop:DRW_Text::VBaseLine)
            ||bool(value->mtext)!=p.embedded||value->attVersion!=(p.embedded?1:0)||value->m_attributeType!=(p.embedded?(definition?4:2):1))return false;
        if(definition&&selected.definitions[n]->prompt!="prompt_"+std::to_string(n))return false;
        if(owners&&value->parentHandle!=(definition?selected.blockRecord:selected.parent->handle))return false;
        if(p.embedded&&(!equal(value->mtext->basePoint,p.insertion)||!equal(value->mtext->secPoint,{0,1,0})||value->mtext->angle!=90
            ||value->mtext->text!="nested_"+std::to_string(n)||value->mtext->height!=1||value->mtext->widthscale!=5))return false;
    }
    return true;
}
struct Output final:dx_iface {
    dx_data empty;Selection selected;bool good=true, useInheritedFinalizer=false;
    explicit Output(Selection s):selected(s){cData=&empty;currentBlock=empty.mBlock;}
    void writeBlockRecords()override{good=dxfW->writeBlockRecord("ALIGN_BLOCK")&&good;}
    void writeBlocks()override {
        DRW_Block block;block.name="ALIGN_BLOCK";good=dxfW->writeBlock(&block)&&good;
        const auto owner=dxfW->getBlockRecordHandleToWrite("ALIGN_BLOCK");
        for(auto* definition:selected.definitions)good=dxfW->writeAttdef(definition,owner)&&good;
        good=dxfW->writeBlockEnd()&&good;
    }
    void writeEntities()override{good=dxfW->writeInsert(selected.parent)&&good;good=dxfW->writeLine(selected.line)&&good;}
    // This fixture drives dxfRW directly with its own selected callbacks;
    // it does not run dx_iface::fileExport's adapter graph-planning pipeline.
    bool finalizeDxfWrite()override{return useInheritedFinalizer ? dx_iface::finalizeDxfWrite() : good;}
};
struct WireRecord {std::string name,tag;std::uint32_t self=0u,owner=0u;std::size_t ordinal=0u;
    std::array<std::vector<std::pair<int,double>>,3> points;std::array<unsigned,3> markers{};};
std::vector<WireRecord> records(const std::vector<AttdefWireTag>& wire) {
    std::vector<WireRecord> out;unsigned depth=0u;int scope=-1;
    for(std::size_t at=0u;at<wire.size();++at) {
        const auto& field=wire[at];if(field.code==0){out.push_back({});out.back().name=field.text;out.back().ordinal=at;scope=-1;depth=0u;continue;}
        // The ASCII writer emits its legal group-999 version comment before
        // SECTION. It still participates in the independent byte-bound walk.
        if(out.empty()&&field.code==999)continue;
        if(out.empty())return {};auto& record=out.back();
        if(field.code==102){if(field.text=="}"){if(!depth)return {};--depth;}else ++depth;continue;}
        if(depth)continue;
        if(field.code==5)record.self=static_cast<std::uint32_t>(std::stoul(field.text,nullptr,16));
        if(field.code==330&&(record.name=="ATTDEF"||record.name=="ATTRIB"||record.name=="INSERT"||record.name=="SEQEND"||record.name=="LINE"||record.name=="BLOCK_RECORD")) {
            if(record.owner)return {};record.owner=static_cast<std::uint32_t>(std::stoul(field.text,nullptr,16));
        }
        if(field.code==2)record.tag=field.text;
        if(field.code==100||field.code==101) {
            if(field.text=="AcDbText")scope=0;
            else if(field.text=="AcDbAttribute"||field.text=="AcDbAttributeDefinition")scope=1;
            else if(field.text=="Embedded Object")scope=2;
            else scope=-1;
            if(scope>=0)++record.markers[static_cast<unsigned>(scope)];
        }
        if(scope>=0&&field.kind==AttdefWireTag::Real&&(field.code==10||field.code==20||field.code==30||field.code==11||field.code==21||field.code==31))
            record.points[static_cast<unsigned>(scope)].push_back({field.code,field.real});
    }
    return out;
}
bool wireProof(const std::vector<AttdefWireTag>& wire,bool original,bool quiet=false) {
    const auto failed=[&](const char* stage,const WireRecord* record=nullptr) {
        if(!quiet){std::cerr<<"Embedded alignment wire stage="<<stage<<" original="<<original;
            if(record){std::cerr<<" record="<<record->name<<" tag="<<record->tag<<" self="<<hex(record->self)<<" owner="<<hex(record->owner);
                for(unsigned scope=0u;scope<3u;++scope){std::cerr<<" scope"<<scope<<'=';for(const auto& value:record->points[scope])std::cerr<<value.first<<':'<<value.second<<',';}}
            std::cerr<<'\n';}
        return false;
    };
    const auto rows=records(wire);if(rows.empty())return failed("record projection");
    for(std::size_t n=0u;n<wire.size();++n)if(wire[n].begin>=wire[n].valueBegin||wire[n].valueBegin>=wire[n].end||(n&&wire[n-1u].end!=wire[n].begin))return failed("independent physical bounds");
    const auto tuple=[](const auto& values,int code,const DRW_Coord& expected,bool present) {
        std::vector<std::pair<int,double>> found;for(const auto& value:values)if(value.first==code||value.first==code+10||value.first==code+20)found.push_back(value);
        return present?found==std::vector<std::pair<int,double>>{{code,expected.x},{code+10,expected.y},{code+20,expected.z}}:found.empty();
    };
    std::uint32_t block=0u,parent=0u;unsigned definitions=0u,children=0u,footers=0u,parents=0u,lines=0u;std::size_t parentAt=0u,footerAt=0u,lineAt=0u;
    std::array<std::array<bool,count>,2> seen{};
    for(const auto& row:rows)if(row.name=="BLOCK_RECORD"&&row.tag=="ALIGN_BLOCK"){if(block)return failed("unique definition BLOCK_RECORD",&row);block=row.self;}
    for(const auto& row:rows)if(row.name=="INSERT"&&row.tag=="ALIGN_BLOCK"){parent=row.self;parentAt=row.ordinal;if(++parents!=1u||row.owner!=DRW::DxfModelSpaceBlockRecordHandle)return failed("INSERT identity/owner",&row);}
    for(const auto& row:rows)if(row.name=="SEQEND"){if(row.owner!=parent)return failed("SEQEND owner",&row);++footers;footerAt=row.ordinal;}
    if(!block||!parent)return failed("required BLOCK_RECORD/INSERT");std::vector<std::uint32_t> identities{block,parent};
    for(const auto& row:rows) {
        if(row.name=="ATTDEF"||row.name=="ATTRIB") {
            const bool definition=row.name=="ATTDEF";const std::string prefix=definition?"DEF_":"ATTR_";if(row.tag.compare(0u,prefix.size(),prefix)!=0)return failed("attribute tag namespace",&row);
            const auto n=static_cast<unsigned>(std::stoul(row.tag.substr(prefix.size())));if(n>=count||seen[definition?0u:1u][n])return failed("unique attribute tag",&row);seen[definition?0u:1u][n]=true;const auto p=profile(n,definition);
            if(row.owner!=(definition?block:parent))return failed("attribute owner",&row);
            if(row.markers!=std::array<unsigned,3>{{1u,1u,p.embedded?1u:0u}})return failed("owning subclass census",&row);
            if(!tuple(row.points[0],10,p.base,true))return failed("Text insertion triple",&row);
            if(!tuple(row.points[0],11,p.alignment,original||p.justified))return failed("Text alignment triple/default",&row);
            if(!tuple(row.points[1],11,p.alignment,p.embedded))return failed("Attribute alignment triple",&row);
            if(!tuple(row.points[2],10,p.insertion,p.embedded))return failed("MTEXT insertion triple",&row);
            if(!tuple(row.points[2],11,{0,1,0},p.embedded))return failed("MTEXT direction triple",&row);
            if(original&&(row.self!=(definition?0xA10u:0xE20u)+n||block!=0xB0u||parent!=0xE1u))return failed("authored original identities",&row);
            if(definition)++definitions;else {if(row.ordinal<=parentAt||row.ordinal>=footerAt)return failed("physical child membership interval",&row);++children;}identities.push_back(row.self);
        }
        if(row.name=="SEQEND"){if(original&&row.self!=0xE2u)return failed("authored SEQEND identity",&row);identities.push_back(row.self);}
        if(row.name=="LINE"){if(row.owner!=DRW::DxfModelSpaceBlockRecordHandle||(original&&row.self!=0xE3u))return failed("LINE identity/owner",&row);++lines;lineAt=row.ordinal;identities.push_back(row.self);}
    }
    if(definitions!=count||children!=count||footers!=1u||lines!=1u||footerAt>=lineAt)return failed("selected physical census/order");
    std::sort(identities.begin(),identities.end());return (identities.front()!=0u&&std::adjacent_find(identities.begin(),identities.end())==identities.end())||failed("distinct physical identities");
}
std::string snapshot(const Selection& selected,bool identities) {
    std::string out;const auto scalar=[&](const auto& value){out.append(reinterpret_cast<const char*>(&value),sizeof(value));};
    const auto point=[&](const DRW_Coord& p){scalar(p.x);scalar(p.y);scalar(p.z);};
    const auto entity=[&](const DRW_Entity& value){if(identities){scalar(value.handle);scalar(value.parentHandle);}scalar(value.color);};
    entity(*selected.parent);point(selected.parent->basePoint);entity(*selected.parent->seqEndEntity);entity(*selected.line);point(selected.line->basePoint);point(selected.line->secPoint);
    for(unsigned kind=0u;kind<2u;++kind)for(unsigned n=0u;n<count;++n) {
        const DRW_Attrib& value=kind?*selected.parent->attlist[n]:*selected.definitions[n];entity(value);point(value.basePoint);point(value.secPoint);
        scalar(value.height);scalar(value.alignH);scalar(value.alignV);scalar(value.attVersion);scalar(value.m_attributeType);scalar(value.lockPosition);
        out+=value.tag+'\0'+value.text+'\0';if(!kind)out+=selected.definitions[n]->prompt+'\0';
        if(value.mtext){point(value.mtext->basePoint);point(value.mtext->secPoint);scalar(value.mtext->height);scalar(value.mtext->widthscale);scalar(value.mtext->angle);
            scalar(value.mtext->m_r2018ColumnType);scalar(value.mtext->m_r2018ColumnCount);scalar(value.mtext->m_r2018ColumnWidth);out+=value.mtext->text+'\0';}
    }
    return out;
}
bool run(TestContext& t) {
    const auto nonce=std::chrono::steady_clock::now().time_since_epoch().count();const auto dir=std::filesystem::temp_directory_path()/("libdxfrw-embedded-alignment-"+std::to_string(nonce));
    std::filesystem::create_directory(dir);struct Cleanup{std::filesystem::path dir;bool passed=false;~Cleanup(){
        if(!passed){std::cerr<<"Embedded attribute alignment retained scratch="<<dir<<'\n';return;}std::error_code error;std::filesystem::remove_all(dir,error);}}cleanup{dir};
    unsigned sources=0u,cells=0u,readbacks=0u,observerRefusals=0u,nonfinite=0u,late=0u,retries=0u;
    unsigned transportModels=0u,sourcePhysical=0u,outputPhysical=0u,readbackProfiles=0u,zeroProfiles=0u,equalProfiles=0u,defaultProfiles=0u,classicProfiles=0u;
    const auto bytes=[](const std::filesystem::path& path){std::ifstream in(path,std::ios::binary);return std::string(std::istreambuf_iterator<char>(in),{});};
    const auto verify=[&](bool good,const char* stage){if(!good)std::cerr<<"Embedded attribute alignment stage="<<stage<<" cells="<<cells<<" nonfinite="<<nonfinite<<" late="<<late<<'\n';return good;};
    const auto outputProof=[&](const std::filesystem::path& output,bool binary) {
        if(!wireProof(attdefWireTags(output,binary),false))return verify(false,"physical Text/Attribute/nested output");
        outputPhysical+=2u*count;
        dx_iface reader;dx_data data;if(!reader.fileImport(output.string(),&data,false)||!model(select(data),true))return verify(false,"ordinary output readback");
        ++readbacks;readbackProfiles+=2u*count;return true;
    };
    for(bool inputBinary:{false,true}) {
        const auto input=dir/(inputBinary?"source-bin.dxf":"source-asc.dxf");if(!verify(source(input,inputBinary)&&wireProof(attdefWireTags(input,inputBinary),true),"authored original wire"))return false;++sources;sourcePhysical+=2u*count;
        if (!inputBinary) {
            dx_iface negativeReader; dx_data negativeData;
            if (!verify(negativeReader.fileImport(input.string(),&negativeData,false),"negative import")) return false;
            const auto negativeSelection=select(negativeData);
            if (!verify(model(negativeSelection,true),"negative source model")) return false;
            const auto before=snapshot(negativeSelection,false);
            const auto rejected=dir/"inherited-finalizer-negative.dxf";
            {std::ofstream sentinel(rejected);sentinel<<"sentinel";}
            Output negative(negativeSelection);negative.useInheritedFinalizer=true;
            dxfRW negativeWriter(rejected.string().c_str());negative.dxfW=&negativeWriter;
            if (!verify(!negativeWriter.write(&negative,DRW::AC1032,false)&&negative.good
                    &&negativeWriter.getLastDiagnostic().code=="dxf-finalize-rejected"
                    &&snapshot(negativeSelection,false)==before&&bytes(rejected)=="sentinel",
                    "inherited finalizer requires adapter graph planning")) return false;
        }
        for(bool binary:{false,true}) {
            dx_iface reader;dx_data data;if(!reader.fileImport(input.string(),&data,false))return verify(false,"original import");const auto selected=select(data);
            if(!verify(model(selected,true),"original A/C model and owners"))return false;const auto geometry=snapshot(selected,false);Output adapter(selected);
            transportModels+=2u*count;zeroProfiles+=4u;equalProfiles+=2u;defaultProfiles+=4u;classicProfiles+=2u;
            const auto output=dir/"transport.dxf";dxfRW writer(output.string().c_str());adapter.dxfW=&writer;
            const bool written=writer.write(&adapter,DRW::AC1032,binary);
            if (!written || !adapter.good || snapshot(selected,false)!=geometry) {
                const auto& diagnostic=writer.getLastDiagnostic();
                std::cerr<<"Embedded attribute write="<<written<<" callback="<<adapter.good
                         <<" geometry="<<(snapshot(selected,false)==geometry)
                         <<" diagnostic="<<diagnostic.code<<" message="<<diagnostic.message<<'\n';
                return verify(false,"selected export/caller geometry");
            }
            if(!outputProof(output,binary))return false;
            ++cells;
            const auto wire=attdefWireTags(output,binary);
            for(unsigned kind=0u;kind<6u;++kind) {
                auto broken=wire;std::string record,tag;int scope=-1;unsigned depth=0u;bool changed=false;
                for(auto& field:broken) {
                    if(field.code==0){record=field.text;tag.clear();scope=-1;depth=0u;continue;}
                    if(field.code==102){depth=field.text=="}"?depth-1u:depth+1u;continue;}if(depth)continue;
                    if(field.code==2)tag=field.text;
                    if(field.code==100||field.code==101)scope=field.text=="AcDbText"?0:field.text=="AcDbAttribute"||field.text=="AcDbAttributeDefinition"?1:field.text=="Embedded Object"?2:-1;
                    if(kind<2u&&scope==1&&field.code==11&&tag==(kind?"DEF_0":"ATTR_0")){field.real=profile(0u,kind==1u).insertion.x;changed=true;break;}
                    if(kind==2u&&scope==1&&field.code==11&&tag=="ATTR_3"){field.real=profile(3u,false).insertion.x;changed=true;break;}
                    if(kind==3u&&scope==2&&field.code==10&&tag=="DEF_0"){field.real=profile(0u,true).alignment.x;changed=true;break;}
                    if(kind>=4u&&field.code==330&&record==(kind==4u?"ATTRIB":"SEQEND")){field.text="DEAD";changed=true;break;}
                }
                if(!verify(changed&&!wireProof(broken,false,true),"independent scope/owner observer sensitivity"))return false;++observerRefusals;
            }
        }
    }
    const auto input=dir/"source-asc.dxf";
    for(bool binary:{false,true})for(unsigned family=0u;family<2u;++family)for(unsigned fault=0u;fault<7u;++fault) {
        dx_iface reader;dx_data data;if(!reader.fileImport(input.string(),&data,false))return false;const auto selected=select(data);if(!model(selected,true))return false;
        DRW_Attrib* target=family?selected.parent->attlist[3].get():selected.definitions[3];double* bad=fault<3u?&target->secPoint.x:&target->mtext->basePoint.x;
        const double saved=*bad;
        if(fault<6u)*bad=fault%3u==0u?(std::numeric_limits<double>::quiet_NaN)():fault%3u==1u?(std::numeric_limits<double>::infinity)():-(std::numeric_limits<double>::infinity)();
        else {target->mtext->m_r2018ColumnType=1;target->mtext->m_r2018ColumnCount=2;target->mtext->m_r2018ColumnWidth=4;}
        // Direct writer calls can retain minted handles on an earlier
        // successful borrowed prefix. Only the failing record/compound owns
        // its identity rollback; all caller A/C values remain unchanged.
        const auto before=snapshot(selected,false);const auto failingHandle=target->handle;
        const auto compoundIds=[&](){std::vector<std::pair<std::uint32_t,std::uint32_t>> ids{{selected.parent->handle,selected.parent->parentHandle},
                {selected.parent->seqEndEntity->handle,selected.parent->seqEndEntity->parentHandle}};
            for(const auto& child:selected.parent->attlist){ids.push_back({child->handle,child->parentHandle});}return ids;};
        const auto beforeCompound=compoundIds();
        const auto output=dir/"refusal.dxf";const std::string sentinel="preserve embedded alignment destination\n";{std::ofstream seed(output);seed<<sentinel;}
        Output adapter(selected);dxfRW writer(output.string().c_str());adapter.dxfW=&writer;
        if(!verify(!writer.write(&adapter,DRW::AC1032,binary)&&snapshot(selected,false)==before&&target->handle==failingHandle
            &&compoundIds()==beforeCompound&&bytes(output)==sentinel,"refused transaction preserves A/C, failing identities and destination"))return false;
        if(fault<6u){*bad=saved;++nonfinite;}else{target->mtext->m_r2018ColumnType=0;target->mtext->m_r2018ColumnCount=0;target->mtext->m_r2018ColumnWidth=0;++late;}
        adapter.good=true;const auto geometry=snapshot(selected,false);
        if(!verify(writer.write(&adapter,DRW::AC1032,binary)&&adapter.good&&snapshot(selected,false)==geometry,"same writer corrected retry")||!outputProof(output,binary))return false;
        ++retries;
    }
    std::cout<<"Embedded attribute alignment sources="<<sources<<"; transport cells="<<cells<<"; transport model profiles="<<transportModels
        <<"; original physical profiles="<<sourcePhysical<<"; output physical profiles="<<outputPhysical<<"; readback profiles="<<readbackProfiles
        <<"; explicit-zero transport profiles="<<zeroProfiles<<"; equal-A/C transport profiles="<<equalProfiles<<"; default-justification transport profiles="<<defaultProfiles<<"; classic 2D transport profiles="<<classicProfiles
        <<"; independent observer refusals="<<observerRefusals<<"; nonfinite refusals="<<nonfinite<<"; late column refusals="<<late
        <<"; corrected retries="<<retries<<"; ordinary output readbacks="<<readbacks<<'\n';
    const bool complete=sources==2u&&cells==4u&&transportModels==48u&&sourcePhysical==24u&&outputPhysical==384u&&readbackProfiles==384u
        &&zeroProfiles==16u&&equalProfiles==8u&&defaultProfiles==16u&&classicProfiles==8u&&observerRefusals==24u&&nonfinite==24u&&late==4u&&retries==28u&&readbacks==32u;
    t.expect(complete,"all embedded attribute alignment controls executed");cleanup.passed=complete;return complete;
}
} // namespace embeddedAlignmentControls

void testEmbeddedAttributeAlignment(TestContext& t) {
    t.expect(embeddedAlignmentControls::run(t),"embedded host alignment and MTEXT insertion retain separate coordinates and transactional behavior");
}

void testEmbeddedMTextOrientation(TestContext& t, bool binary,
                                  const std::filesystem::path& output,
                                  int embeddedMarker,
                                  bool duplicateMarker = false,
                                  bool longMText = false) {
    const auto input = std::filesystem::path(output.string() + "-embedded-input.dxf");
    std::ofstream sourceStream(input, std::ios::binary | std::ios::trunc);
    if (binary)
        sourceStream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> sourceTags;
    if (binary)
        sourceTags = std::make_unique<dxfWriterBinary>(&sourceStream);
    else
        sourceTags = std::make_unique<dxfWriterAscii>(&sourceStream);
    sourceTags->setVersion("AC1032", true);
    const auto string = [&sourceTags](int code, const std::string& value) {
        sourceTags->writeUtf8String(code, value);
    };
    const auto integer16 = [&sourceTags](int code, int value) {
        sourceTags->writeInt16(code, value);
    };
    const auto point = [&sourceTags](int code, double x, double y, double z) {
        sourceTags->writeDouble(code, x);
        sourceTags->writeDouble(code + 10, y);
        sourceTags->writeDouble(code + 20, z);
    };
    string(0, "SECTION"); string(2, "HEADER"); string(9, "$ACADVER");
    string(1, "AC1032"); string(0, "ENDSEC");
    string(0, "SECTION"); string(2, "TABLES");
    string(0, "TABLE"); string(2, "APPID"); string(5, "2F00");
    string(100, "AcDbSymbolTable"); integer16(70, 1);
    string(0, "APPID"); string(5, "2F01");
    string(100, "AcDbSymbolTableRecord");
    string(100, "AcDbRegAppTableRecord"); string(2, "HOST_APP");
    integer16(70, 0); string(0, "ENDTAB"); string(0, "ENDSEC");
    string(0, "SECTION");
    string(2, "BLOCKS"); string(0, "BLOCK"); string(5, "3000");
    string(100, "AcDbEntity"); string(8, "0"); string(100, "AcDbBlockBegin");
    string(2, "ORIENT_BLOCK"); integer16(70, 0); point(10, 0, 0, 0);
    string(3, "ORIENT_BLOCK"); string(0, "ENDBLK"); string(5, "3001");
    string(100, "AcDbEntity"); string(8, "0"); string(100, "AcDbBlockEnd");
    string(0, "ENDSEC"); string(0, "SECTION"); string(2, "ENTITIES");
    string(0, "INSERT"); string(5, "3002"); string(100, "AcDbEntity");
    string(8, "0"); string(100, "AcDbBlockReference"); integer16(66, 1);
    string(2, "ORIENT_BLOCK"); point(10, 0, 0, 0);
    for (int id = 0; id != 8; ++id) {
        if (id == 4) {
            string(0, "SEQEND"); string(5, "3003");
            string(100, "AcDbEntity"); string(8, "0");
        }
        string(0, id < 4 ? "ATTRIB" : "ATTDEF");
        string(5, std::to_string(4000 + id)); string(100, "AcDbEntity");
        string(8, "0"); string(100, "AcDbText"); point(10, 4, 5, 6);
        sourceTags->writeDouble(40, 2);
        string(1, "fallback_" + std::to_string(id));
        string(embeddedMarker, "Embedded Object");
        point(10, 1, 2, 3); sourceTags->writeDouble(40, 2);
        sourceTags->writeDouble(41, 10);
        sourceTags->writeDouble(46, 200.0 + id);
        integer16(71, 1); integer16(72, 1);
        const std::string embeddedText = longMText
            ? std::string(501u, static_cast<char>('A' + id))
            : std::string("EMBED_") + std::to_string(id);
        if (longMText) {
            std::size_t offset = 0;
            while (offset < embeddedText.size()) {
                const std::size_t count = std::min<std::size_t>(
                    250u, embeddedText.size() - offset);
                const bool finalChunk = offset + count == embeddedText.size();
                string(finalChunk ? 1 : 3,
                       embeddedText.substr(offset, count));
                offset += count;
            }
        } else {
            string(1, embeddedText);
        }
        const int order = id % 4;
        if (order == 1 || order == 2) point(11, 0, 1, 0);
        if (order != 1) sourceTags->writeDouble(50, 30);
        if (order == 3) point(11, 0, 1, 0);
        sourceTags->writeDouble(45, 1.5);
        integer16(63, 3); sourceTags->writeInt32(90, 1);
        sourceTags->writeInt32(421, 0x123456);
        string(431, "named-swatch");
        sourceTags->writeInt32(441, 1234);
        if (duplicateMarker && id == 0) {
            string(101, "Embedded Object");
            point(10, 91, 92, 93);
            string(1, "SECOND_EMBEDDED_SCOPE");
        }
        string(100, id < 4 ? "AcDbAttribute" : "AcDbAttributeDefinition");
        string(2, id == 0 || id == 4 ? "#ODD_TAG" : "TAG" + std::to_string(id));
        integer16(70, 0);
        if (id >= 4)
            string(3, id == 4 ? "#PROMPT" : "prompt");
        string(1001, "HOST_APP");
        string(1000, "HOST_XDATA_" + std::to_string(id));
        integer16(1070, 300 + id);
    }
    string(0, "LINE"); string(5, "5000"); string(100, "AcDbEntity");
    string(8, "0"); string(100, "AcDbLine");
    point(10, 71, 72, 73); point(11, 74, 75, 76);
    string(0, "ENDSEC"); string(0, "EOF");
    sourceTags.reset();
    const bool sourceWritten = sourceStream.good();
    sourceStream.close();
    if (!sourceWritten) {
        std::error_code error;
        std::filesystem::remove(input, error);
        t.expect(false, "embedded ATTRIB/ATTDEF generated source is writable");
        return;
    }
    EmbeddedOrientationInterface reader;
    dx_data data;
    const bool imported = reader.fileImport(input.string(), &data, false);
    std::error_code error;
    std::filesystem::remove(input, error);
    if (duplicateMarker) {
        t.expect(!imported,
                 binary
                     ? "binary ATTRIB refuses a second embedded MTEXT marker instead of merging scopes"
                     : "ASCII ATTRIB refuses a second embedded MTEXT marker instead of merging scopes");
        std::filesystem::remove(output, error);
        return;
    }
    const auto texts = embeddedOrientationTexts(data);
    bool sourceValid = imported && texts.size() == 8u
        && embeddedAttributeHostXDataMatches(data);
    int id = 0;
    for (const auto* text : texts) {
        const int order = id++ % 4;
        sourceValid = text->angle == (order == 0 || order == 2 ? 30 : 90) && sourceValid;
    }
    t.expect(sourceValid && embeddedAttributeFieldsMatch(data, longMText),
             embeddedMarker == 101
                 ? (longMText
                        ? "canonical embedded ATTRIB/ATTDEF reads 501-character chunked MTEXT and preserves outer fields"
                        : "canonical embedded ATTRIB/ATTDEF preserves fallback, hash tag, prompt, and following LINE")
                 : (longMText
                        ? "legacy embedded ATTRIB/ATTDEF reads 501-character chunked MTEXT and preserves outer fields"
                        : "legacy embedded ATTRIB/ATTDEF preserves fallback, hash tag, prompt, and following LINE"));
    EmbeddedOrientationInterface writer;
    const bool written = writer.fileExport(output.string(), DRW::AC1032, binary, &data, false);
    const auto outputMarkers = embeddedObjectMarkerCounts(output, binary);
    dx_data decoded;
    EmbeddedOrientationInterface outputReader;
    const bool outputImported = written && outputMarkers.first == 0u
        && outputMarkers.second == 8u
        && outputReader.fileImport(output.string(), &decoded, false);
    const bool outputFieldsMatch = outputImported
        && embeddedAttributeFieldsMatch(decoded, longMText);
    const bool outputHostXDataMatches = outputImported
        && embeddedAttributeHostXDataMatches(decoded);
    bool retained = outputFieldsMatch && outputHostXDataMatches;
    const auto decodedTexts = embeddedOrientationTexts(decoded);
    retained = decodedTexts.size() == 8u && retained;
    id = 0;
    for (const auto* text : decodedTexts) {
        const int order = id++ % 4;
        retained = text->angle == (order == 0 || order == 2 ? 30 : 90) && retained;
    }
    t.expect(retained, "embedded MTEXT writer emits canonical 101 markers and preserves scoped fields");
    t.expect(outputFieldsMatch,
             "embedded MTEXT output preserves host field and following-record state");
    t.expect(outputHostXDataMatches,
             "embedded MTEXT output keeps XDATA on host ATTRIB/ATTDEF rather than MTEXT");
    for (auto* text : texts) {
        *text = DRW_MText{};
        text->text = "FRESH_EMBEDDED"; text->height = 2;
        text->angle = 30; text->secPoint = {0, 1, 0};
    }
    EmbeddedOrientationInterface freshWriter;
    const bool freshWritten = freshWriter.fileExport(output.string(), DRW::AC1032, binary, &data, false);
    dx_data freshDecoded;
    EmbeddedOrientationInterface freshReader;
    const bool freshImported = freshWritten
        && freshReader.fileImport(output.string(), &freshDecoded, false);
    bool freshValid = freshImported;
    const auto freshTexts = embeddedOrientationTexts(freshDecoded);
    freshValid = freshTexts.size() == 8u && freshValid;
    for (const auto* text : freshTexts) freshValid = text->angle == 30 && freshValid;
    for (const auto* text : texts) freshValid = text->angle == 30 && text->secPoint.y == 1 && freshValid;
    if (!freshValid) {
        std::cerr << "fresh embedded orientation diagnostics: written=" << freshWritten
                  << " imported=" << freshImported << " expected=" << texts.size()
                  << " found=" << freshTexts.size();
        for (const auto* text : freshTexts) std::cerr << " angle=" << text->angle;
        std::cerr << '\n';
    }
    t.expect(freshValid, "fresh embedded API objects retain legacy vector-before-angle ordering without mutation");
}

void testMTextColumnObjectScope(TestContext& t) {
    testEmbeddedAttributeAlignment(t);
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (const bool binary : {false, true}) {
        const auto stem = std::filesystem::temp_directory_path()
            / ("libdxfrw-mtext-column-scope-" + std::to_string(nonce)
               + (binary ? "-binary" : "-ascii"));
        const auto source = std::filesystem::path(stem.string() + "-source.dxf");
        const auto output = std::filesystem::path(stem.string() + "-output.dxf");
        dx_data data;
        dx_iface reader;
        const bool imported = generateMTextColumnProfiles(source, binary)
            && reader.fileImport(source.string(), &data, false)
            && mtextColumnProfilesMatch(data);
        t.expect(imported,
                 binary
                     ? "binary R2018 MTEXT distinguishes no-column, static, dynamic-auto and dynamic-manual profiles"
                     : "ASCII R2018 MTEXT distinguishes no-column, static, dynamic-auto and dynamic-manual profiles");

        dx_iface writer;
        dx_data decoded;
        dx_iface outputReader;
        const bool roundTrip = imported
            && writer.fileExport(output.string(), DRW::AC1032, binary,
                                 &data, false)
            && embeddedObjectMarkerCounts(output, binary)
                == std::pair<std::size_t, std::size_t>{0u, 3u}
            && outputReader.fileImport(output.string(), &decoded, false)
            && mtextColumnProfilesMatch(decoded);
        t.expect(roundTrip,
                 binary
                     ? "binary R2018 MTEXT column scopes survive generated write/readback"
                     : "ASCII R2018 MTEXT column scopes survive generated write/readback");

        const auto downlevel = std::filesystem::path(
            stem.string() + "-downlevel.dxf");
        const std::string sentinel = "preserve-existing-output\n";
        {
            std::ofstream seed(downlevel, std::ios::binary | std::ios::trunc);
            seed << sentinel;
        }
        dx_iface downlevelWriter;
        const bool downlevelWritten = imported
            && downlevelWriter.fileExport(
                downlevel.string(), DRW::AC1027, binary, &data, false);
        std::ifstream downlevelInput(downlevel, std::ios::binary);
        const std::string downlevelContents(
            (std::istreambuf_iterator<char>(downlevelInput)),
            std::istreambuf_iterator<char>());
        t.expect(!downlevelWritten && downlevelContents == sentinel,
                 binary
                     ? "binary pre-R2018 export refuses columns without replacing output"
                     : "ASCII pre-R2018 export refuses columns without replacing output");

        for (const int malformed : {1, 2}) {
            const auto bad = std::filesystem::path(
                stem.string() + "-malformed-" + std::to_string(malformed) + ".dxf");
            dx_data rejected;
            dx_iface rejectingReader;
            const bool accepted = generateMTextColumnProfiles(
                    bad, binary, malformed)
                && rejectingReader.fileImport(bad.string(), &rejected, false);
            t.expect(!accepted && rejected.mBlock != nullptr
                         && rejected.mBlock->ent.empty(),
                     binary
                         ? "binary MTEXT rejects incomplete column points or height counts before callback"
                         : "ASCII MTEXT rejects incomplete column points or height counts before callback");
            std::error_code error;
            std::filesystem::remove(bad, error);
        }

        const auto attribOutput = std::filesystem::path(
            stem.string() + "-attributes.dxf");
        testEmbeddedMTextOrientation(t, binary, attribOutput, 101);
        testEmbeddedMTextOrientation(t, binary, attribOutput, 101, false, true);
        testEmbeddedMTextOrientation(t, binary, attribOutput, 100);
        testEmbeddedMTextOrientation(t, binary, attribOutput, 101, true);
        for (const auto& path : {source, output, downlevel, attribOutput}) {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    }
    testEmbeddedMTextColumnRefusal(t);
    testEmbeddedMTextDowngradeRefusal(t);
    testEmbeddedMTextXdataRefusal(t);
    testMTextChunkWireBoundaries(t);
}

struct LegacyMTextWireSpan {
    std::size_t begin {0}, valueBegin {0}, valueEnd {0}, end {0};
};

struct LegacyMTextWireProof {
    std::array<std::uint32_t, 4> handles {};
    std::array<LegacyMTextWireSpan, 4> handleSpans {};
    std::array<LegacyMTextWireSpan, 32> xdataSpans {};
    LegacyMTextWireSpan headText, lineX;
};

// Defined beside the literal ASCII/Binary scanners below. No dxfReader,
// DRW parser, writer remapper or normalized re-export is used by this walk.
bool readLegacyMTextWire(const std::string& bytes, bool binary,
                        const std::array<std::uint32_t, 3>& expectedHandles,
                        LegacyMTextWireProof& proof);
std::string readWholeFile(const std::filesystem::path& path);

void testLegacyMTextColumnXdataPreservation(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto handleText = [](std::uint32_t handle) {
        std::ostringstream value;
        value << std::uppercase << std::hex << handle;
        return value.str();
    };
    const auto matchesProfile = [&handleText](const dx_data& data) {
        if (data.mBlock == nullptr || data.mBlock->ent.size() != 4u)
            return false;
        auto entity = data.mBlock->ent.begin();
        const auto* head = dynamic_cast<const DRW_MText*>(*entity++);
        const auto* sentinel = dynamic_cast<const DRW_Line*>(*entity++);
        const auto* second = dynamic_cast<const DRW_MText*>(*entity++);
        const auto* third = dynamic_cast<const DRW_MText*>(*entity);
        if (head == nullptr || sentinel == nullptr || second == nullptr
            || third == nullptr || head->handle == 0 || second->handle == 0
            || third->handle == 0 || head->handle == second->handle
            || head->handle == third->handle || second->handle == third->handle
            || head->text != "legacy-head" || second->text != "legacy-2"
            || third->text != "legacy-3" || sentinel->basePoint.x != 71.0
            || sentinel->secPoint.x != 74.0 || head->m_r2018DxfColumnContextPresent
            || head->m_r2018ColumnType != 0 || head->extData.size() != 32u) {
            return false;
        }

        const auto stringAt = [&head](std::size_t index, int code,
                                      const std::string& expected) {
            const DRW_Variant& value = *head->extData[index];
            return value.code() == code && value.type() == DRW_Variant::STRING
                && std::string(value.c_str()) == expected;
        };
        const auto integerAt = [&head](std::size_t index, int expected) {
            const DRW_Variant& value = *head->extData[index];
            return value.code() == 1070
                && value.type() == DRW_Variant::INTEGER
                && value.i_val() == expected;
        };
        const auto realAt = [&head](std::size_t index, double expected) {
            const DRW_Variant& value = *head->extData[index];
            return value.code() == 1040
                && value.type() == DRW_Variant::DOUBLE
                && value.d_val() == expected;
        };
        const bool exact = stringAt(0, 1001, "ACAD")
            && stringAt(1, 1000, "ACAD_MTEXT_COLUMN_INFO_BEGIN")
            && integerAt(2, 75) && integerAt(3, 2)
            && integerAt(4, 79) && integerAt(5, 0)
            && integerAt(6, 76) && integerAt(7, 9)
            && integerAt(8, 78) && integerAt(9, 1)
            && integerAt(10, 48) && realAt(11, 40.0)
            && integerAt(12, 49) && realAt(13, 5.0)
            && integerAt(14, 50) && integerAt(15, 3)
            && realAt(16, 11.0) && realAt(17, 12.0)
            && realAt(18, 0.0) && integerAt(19, 99)
            && realAt(20, 3.25)
            && stringAt(21, 1000, "ACAD_MTEXT_COLUMN_INFO_END")
            && stringAt(22, 1000, "ACAD_MTEXT_COLUMNS_BEGIN")
            && integerAt(23, 47) && integerAt(24, 3)
            && stringAt(25, 1005, handleText(second->handle))
            && stringAt(26, 1005, handleText(third->handle))
            && stringAt(27, 1000, "ACAD_MTEXT_COLUMNS_END")
            && stringAt(28, 1000, "ACAD_MTEXT_DEFINED_HEIGHT_BEGIN")
            && integerAt(29, 46) && realAt(30, 80.0)
            && stringAt(31, 1000, "ACAD_MTEXT_DEFINED_HEIGHT_END");
        DRW_MTextLegacyColumnXData columns;
        const bool typed = head->getLegacyColumnXData(columns)
                == DRW_MTextLegacyColumnXDataStatus::Valid
            && columns.columnInfoPresent && columns.columnType == 2
            && columns.declaredColumnCount == 9 && !columns.autoHeight
            && columns.flowReversed && columns.columnWidth == 40.0
            && columns.columnGutter == 5.0 && columns.heightListPresent
            && columns.declaredHeightCount == 3
            && columns.columnHeights == std::vector<double>({11.0, 12.0, 0.0})
            && columns.linkedColumnsPresent
            && columns.declaredLinkedColumnCount == 3
            && columns.linkedColumnHandles
                == std::vector<std::uint32_t>({second->handle, third->handle})
            && columns.definedHeightPresent && columns.definedHeight == 80.0;
        DRW_MTextLegacyColumnXData absent;
        const bool separateEntities = second->getLegacyColumnXData(absent)
                == DRW_MTextLegacyColumnXDataStatus::NotPresent
            && third->getLegacyColumnXData(absent)
                == DRW_MTextLegacyColumnXDataStatus::NotPresent;
        return exact && typed && separateEntities;
    };

    const auto checkColumnInfoMode = [](int type, int autoHeight,
                                        int columnCount,
                                        const std::vector<double>& heights) {
        DRW_MText text;
        const auto addString = [&text](int code, const char* value) {
            text.extData.push_back(std::make_shared<DRW_Variant>(code, value));
        };
        const auto addInteger = [&text](int value) {
            text.extData.push_back(
                std::make_shared<DRW_Variant>(1070, value));
        };
        const auto addReal = [&text](double value) {
            text.extData.push_back(
                std::make_shared<DRW_Variant>(1040, value));
        };
        addString(1001, "ACAD");
        addString(1000, "ACAD_MTEXT_COLUMN_INFO_BEGIN");
        addInteger(75); addInteger(type);
        addInteger(79); addInteger(autoHeight);
        addInteger(76); addInteger(columnCount);
        addInteger(78); addInteger(0);
        addInteger(48); addReal(40.0);
        addInteger(49); addReal(5.0);
        if (!heights.empty()) {
            addInteger(50);
            addInteger(static_cast<int>(heights.size()));
            for (const double height : heights)
                addReal(height);
        }
        addString(1000, "ACAD_MTEXT_COLUMN_INFO_END");
        DRW_MTextLegacyColumnXData columns;
        if (text.getLegacyColumnXData(columns)
                != DRW_MTextLegacyColumnXDataStatus::Valid
            || !columns.columnInfoPresent || columns.columnType != type
            || columns.autoHeight != (autoHeight != 0)
            || columns.declaredColumnCount != columnCount
            || columns.columnHeights != heights
            || columns.heightListPresent != !heights.empty())
            return false;
        return true;
    };
    const bool modeProfiles = checkColumnInfoMode(1, 0, 3, {})
        && checkColumnInfoMode(2, 1, 0, {})
        && checkColumnInfoMode(2, 0, 3, {11.0, 12.0, 0.0});
    t.expect(modeProfiles,
             "typed legacy MTEXT XDATA distinguishes static, dynamic-auto and dynamic-manual modes");

    class LinkedMTextWriter final : public dx_iface {
    public:
        explicit LinkedMTextWriter(dx_data& source, bool reserveHandle = false)
            : source(source), reserveHandle(reserveHandle) {}

        void writeHeader(DRW_Header& header) override {
            sourceToEmitted.clear();
            if (reserveHandle && dxfW->allocHandle() == 0)
                preallocationSucceeded = false;
            if (source.mBlock != nullptr) {
                for (const DRW_Entity* entity : source.mBlock->ent) {
                    if (dynamic_cast<const DRW_MText*>(entity) != nullptr
                        && entity->handle != 0
                        && dxfW->preallocateEntityHandle(entity->handle) == 0) {
                        preallocationSucceeded = false;
                    }
                }
            }
            dx_iface::writeHeader(header);
        }

        bool finalizeDxfWrite() override {
            if (!dx_iface::finalizeDxfWrite() || dxfW == nullptr)
                return false;
            const auto* context = dxfW->getWritingContext();
            if (context == nullptr || source.mBlock == nullptr)
                return false;
            std::map<std::uint32_t, std::uint32_t> staged;
            for (const auto* entity : source.mBlock->ent) {
                if (dynamic_cast<const DRW_MText*>(entity) == nullptr)
                    continue;
                const auto binding = context->sourceHandleToMintedMap.find(entity->handle);
                if (context->writtenSourceEntityHandles.count(entity->handle) != 1u
                    || binding == context->sourceHandleToMintedMap.end()
                    || binding->second == 0u)
                    return false;
                staged.emplace(entity->handle, binding->second);
            }
            sourceToEmitted.swap(staged);
            return true;
        }

        std::uint32_t emittedHandle(std::uint32_t sourceHandle) const {
            const auto found = sourceToEmitted.find(sourceHandle);
            return found == sourceToEmitted.end() ? 0u : found->second;
        }

        bool preallocationSucceeded = true;

    private:
        dx_data& source;
        bool reserveHandle;
        std::map<std::uint32_t, std::uint32_t> sourceToEmitted;
    };

    std::size_t wireControls = 0, observerRefusals = 0, refusedTransactions = 0;
    const auto checkWire = [&](const std::filesystem::path& path, bool binary,
                               const std::array<std::uint32_t, 3>& expected) {
        const std::string bytes = readWholeFile(path);
        LegacyMTextWireProof proof;
        const bool accepted = readLegacyMTextWire(bytes, binary, expected, proof);
        t.expect(accepted, "literal legacy MTEXT wire has exact identities, linked references, XDATA and following geometry");
        if (!accepted) return false;
        ++wireControls;
        std::vector<std::string> corruptions;
        // All strings are ASCII in this authored fixture; edit physical value
        // spans, retaining valid group widths/terminators in both encodings.
        for (const auto span : {proof.handleSpans[0], proof.xdataSpans[25],
                                proof.xdataSpans[26], proof.headText}) {
            std::string bad = bytes;
            bad[span.valueBegin] = bad[span.valueBegin] == 'F' ? 'E' : 'F';
            corruptions.push_back(std::move(bad));
        }
        for (const auto span : {proof.xdataSpans[19], proof.xdataSpans[20], proof.lineX}) {
            std::string bad = bytes;
            // The first little-endian byte is significant for these authored
            // I16/binary64 controls; no production primitive encoder is used.
            bad[span.valueBegin] ^= 1;
            corruptions.push_back(std::move(bad));
        }
        const auto first = proof.xdataSpans[25], second = proof.xdataSpans[26];
        std::string duplicate = bytes;
        duplicate.insert(first.end, bytes.substr(first.begin, first.end - first.begin));
        corruptions.push_back(std::move(duplicate));
        std::string missing = bytes;
        missing.erase(first.begin, first.end - first.begin);
        corruptions.push_back(std::move(missing));
        std::string reordered = bytes;
        reordered.replace(first.begin, second.end - first.begin,
            bytes.substr(second.begin, second.end - second.begin)
                + bytes.substr(first.begin, first.end - first.begin));
        corruptions.push_back(std::move(reordered));
        std::string duplicateIdentity = bytes;
        const auto identity = proof.handleSpans[0];
        duplicateIdentity.insert(identity.end,
            bytes.substr(identity.begin, identity.end - identity.begin));
        corruptions.push_back(std::move(duplicateIdentity));
        corruptions.push_back(bytes.substr(0, bytes.size() - 1u));
        for (const auto& bad : corruptions) {
            LegacyMTextWireProof rejected;
            const bool refused = !readLegacyMTextWire(bad, binary, expected, rejected);
            t.expect(refused, "literal legacy MTEXT observer rejects physical field/reference corruption");
            if (refused) ++observerRefusals;
        }
        return true;
    };

    for (const bool binary : {false, true}) {
        const auto sourcePath = std::filesystem::temp_directory_path()
            / ("libdxfrw-legacy-mtext-xdata-" + std::to_string(nonce)
               + (binary ? "-binary-source.dxf" : "-ascii-source.dxf"));
        const auto outputPath = std::filesystem::temp_directory_path()
            / ("libdxfrw-legacy-mtext-xdata-" + std::to_string(nonce)
               + (binary ? "-binary-output.dxf" : "-ascii-output.dxf"));
        dx_data source;
        DRW_AppId acad;
        acad.name = "ACAD";
        source.appIds.push_back(acad);

        auto* head = new DRW_MText();
        head->handle = 0x31;
        head->basePoint = {1.0, 2.0, 0.0};
        head->height = 2.5;
        head->widthscale = 175.0;
        head->text = "legacy-head";
        const auto addString = [head](int code, const std::string& value) {
            head->extData.push_back(
                std::make_shared<DRW_Variant>(code, value));
        };
        const auto addInteger = [head](int value) {
            head->extData.push_back(
                std::make_shared<DRW_Variant>(1070, value));
        };
        const auto addReal = [head](double value) {
            head->extData.push_back(
                std::make_shared<DRW_Variant>(1040, value));
        };
        addString(1001, "ACAD");
        addString(1000, "ACAD_MTEXT_COLUMN_INFO_BEGIN");
        addInteger(75); addInteger(2); addInteger(79); addInteger(0);
        // Deliberately differs from linked entity count: the docs say this
        // metadata count need not equal the linked-column count.
        addInteger(76); addInteger(9); addInteger(78); addInteger(1);
        addInteger(48); addReal(40.0); addInteger(49); addReal(5.0);
        addInteger(50); addInteger(3);
        addReal(11.0); addReal(12.0); addReal(0.0);
        addInteger(99); addReal(3.25); // unknown key survives as raw XDATA
        addString(1000, "ACAD_MTEXT_COLUMN_INFO_END");
        addString(1000, "ACAD_MTEXT_COLUMNS_BEGIN");
        addInteger(47); addInteger(3);
        addString(1005, "32"); addString(1005, "33");
        addString(1000, "ACAD_MTEXT_COLUMNS_END");
        addString(1000, "ACAD_MTEXT_DEFINED_HEIGHT_BEGIN");
        addInteger(46); addReal(80.0);
        addString(1000, "ACAD_MTEXT_DEFINED_HEIGHT_END");

        auto* interleaved = new DRW_Line();
        interleaved->basePoint = {71.0, 72.0, 73.0};
        interleaved->secPoint = {74.0, 75.0, 76.0};
        auto* second = new DRW_MText();
        second->handle = 0x32;
        second->basePoint = {10.0, 20.0, 0.0};
        second->height = 2.5;
        second->widthscale = 175.0;
        second->text = "legacy-2";
        auto* third = new DRW_MText();
        third->handle = 0x33;
        third->basePoint = {20.0, 30.0, 0.0};
        third->height = 2.5;
        third->widthscale = 175.0;
        third->text = "legacy-3";
        source.mBlock->ent.push_back(head);
        source.mBlock->ent.push_back(interleaved);
        source.mBlock->ent.push_back(second);
        source.mBlock->ent.push_back(third);

        LinkedMTextWriter sourceWriter(source);
        const auto originalKey = head->extData[19];
        const auto invalidKey = std::make_shared<DRW_Variant>(1070, std::string("not-an-integer"));
        head->extData[19] = invalidKey;
        DRW_MTextLegacyColumnXData malformedColumns;
        const bool malformedView = head->getLegacyColumnXData(malformedColumns)
            == DRW_MTextLegacyColumnXDataStatus::Malformed;
        const bool absentAccepted = sourceWriter.fileExport(
            sourcePath.string(), DRW::AC1015, binary, &source, false);
        const bool absentPublished = std::filesystem::exists(sourcePath);
        const std::string sentinel = "scratch-authored legacy MTEXT destination";
        {
            std::ofstream existing(sourcePath, std::ios::binary);
            existing << sentinel;
            t.expect(existing.good(), "legacy MTEXT transaction sentinel is writable");
        }
        const bool existingAccepted = sourceWriter.fileExport(
            sourcePath.string(), DRW::AC1015, binary, &source, false);
        const bool invalidSourceUnchanged = head->extData[19] == invalidKey
            && head->handle == 0x31u && interleaved->handle == 0u
            && second->handle == 0x32u && third->handle == 0x33u;
        head->extData[19] = originalKey;
        const bool refused = malformedView && !absentAccepted
            && !absentPublished && !existingAccepted
            && readWholeFile(sourcePath) == sentinel && invalidSourceUnchanged && matchesProfile(source);
        t.expect(refused, "legacy MTEXT invalid XDATA refuses absent/existing outputs atomically without source identity changes");
        if (refused) refusedTransactions += 2u;
        // Reuse the same adapter after the two failed exports. fileExport
        // creates a fresh codec facade per call; this is not a same-facade test.
        const bool sourceWritten = sourceWriter.fileExport(
            sourcePath.string(), DRW::AC1015, binary, &source, false);
        dx_data parsed;
        dx_iface sourceReader;
        const bool sourceRead = sourceWritten
            && sourceReader.fileImport(sourcePath.string(), &parsed, false);
        const std::array<std::uint32_t, 3> firstEmitted {{
            sourceWriter.emittedHandle(0x31u), sourceWriter.emittedHandle(0x32u),
            sourceWriter.emittedHandle(0x33u)}};
        const bool sourceUnchanged = head->handle == 0x31u && interleaved->handle == 0u
            && second->handle == 0x32u && third->handle == 0x33u && matchesProfile(source);
        t.expect(sourceWriter.preallocationSucceeded && sourceUnchanged
                     && firstEmitted[1] != 0x32u && firstEmitted[2] != 0x33u
                     && sourceRead && checkWire(sourcePath, binary, firstEmitted),
                 binary
                     ? "binary legacy MTEXT source remaps linked handles and imports"
                     : "ASCII legacy MTEXT source remaps linked handles and imports");
        const bool sourceMatches = sourceRead && matchesProfile(parsed);
        t.expect(sourceMatches,
                 binary ? "binary legacy profile keeps linked entities separate"
                        : "ASCII legacy profile keeps linked entities separate");

        const DRW_MText* parsedHead = nullptr;
        const DRW_Line* parsedLine = nullptr;
        const DRW_MText* parsedSecond = nullptr;
        const DRW_MText* parsedThird = nullptr;
        if (parsed.mBlock != nullptr && parsed.mBlock->ent.size() == 4u) {
            auto parsedEntity = parsed.mBlock->ent.begin();
            parsedHead = dynamic_cast<const DRW_MText*>(*parsedEntity++);
            parsedLine = dynamic_cast<const DRW_Line*>(*parsedEntity++);
            parsedSecond = dynamic_cast<const DRW_MText*>(*parsedEntity++);
            parsedThird = dynamic_cast<const DRW_MText*>(*parsedEntity);
        }
        const std::uint32_t previousSecondHandle = parsedSecond == nullptr
            ? 0u : parsedSecond->handle;
        const std::uint32_t previousThirdHandle = parsedThird == nullptr
            ? 0u : parsedThird->handle;
        const std::uint32_t previousHeadHandle = parsedHead == nullptr ? 0u : parsedHead->handle;
        const std::uint32_t previousLineHandle = parsedLine == nullptr ? 0u : parsedLine->handle;
        LinkedMTextWriter writer(parsed, true);
        dx_data decoded;
        dx_iface outputReader;
        const bool roundTrip = sourceMatches && writer.fileExport(
                outputPath.string(), DRW::AC1015, binary, &parsed, false)
            && writer.preallocationSucceeded
            && parsedHead != nullptr && parsedLine != nullptr
            && parsedSecond != nullptr && parsedThird != nullptr
            && parsedHead->handle == previousHeadHandle && parsedLine->handle == previousLineHandle
            && parsedSecond->handle == previousSecondHandle
            && parsedThird->handle == previousThirdHandle && matchesProfile(parsed)
            && writer.emittedHandle(previousSecondHandle) != previousSecondHandle
            && writer.emittedHandle(previousThirdHandle) != previousThirdHandle
            && checkWire(outputPath, binary, {{writer.emittedHandle(previousHeadHandle),
                writer.emittedHandle(previousSecondHandle), writer.emittedHandle(previousThirdHandle)}})
            && outputReader.fileImport(outputPath.string(), &decoded, false)
            && matchesProfile(decoded);
        t.expect(roundTrip,
                 binary ? "binary legacy MTEXT raw XDATA round-trips without column aggregation"
                        : "ASCII legacy MTEXT raw XDATA round-trips without column aggregation");
        for (const auto& path : {sourcePath, outputPath}) {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    }
    t.expect(wireControls == 4u && observerRefusals == 48u && refusedTransactions == 4u,
             "four legacy output files, 48 observer corruptions and four refused transactions execute");
    std::cout << "Legacy MTEXT wire controls=" << wireControls
              << " observer refusals=" << observerRefusals
              << " refused transactions=" << refusedTransactions << '\n';
}
}
