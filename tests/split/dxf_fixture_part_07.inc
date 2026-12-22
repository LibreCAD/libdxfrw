namespace {
void testMTextOrientationPrecedence(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (bool binary : {false, true}) {
        const auto stem = std::filesystem::temp_directory_path()
            / ("libdxfrw-mtext-orientation-" + std::to_string(nonce)
               + (binary ? "-binary" : "-ascii"));
        const auto source = std::filesystem::path(stem.string() + "-source.dxf");
        const auto output = std::filesystem::path(stem.string() + "-output.dxf");
        t.expect(generateMTextOrientationDxf(source, binary)
                     && verifyMTextOrientationDxf(source),
                 "literal MTEXT four orientation orders retain public angle and tilted WCS vector");
        dx_data data;
        dx_iface reader;
        const bool read = reader.fileImport(source.string(), &data, false);
        std::vector<std::pair<double, DRW_Coord>> before;
        for (const auto* entity : data.mBlock->ent)
            if (const auto* text = dynamic_cast<const DRW_MText*>(entity))
                before.emplace_back(text->angle, text->secPoint);
        dx_iface writer;
        t.expect(read && writer.fileExport(output.string(), DRW::AC1032, binary, &data, false)
                     && verifyMTextOrientationDxf(output),
                 "MTEXT API export preserves parsed last-wins orientation");
        std::size_t id = 0;
        bool unchanged = true;
        for (const auto* entity : data.mBlock->ent) {
            if (const auto* text = dynamic_cast<const DRW_MText*>(entity)) {
                const auto& snapshot = before.at(id++);
                unchanged = text->angle == snapshot.first && text->secPoint.x == snapshot.second.x
                    && text->secPoint.y == snapshot.second.y && text->secPoint.z == snapshot.second.z && unchanged;
            }
        }
        t.expect(unchanged, "MTEXT orientation selection never mutates caller geometry");
        dx_data copies;
        for (const auto* entity : data.mBlock->ent) {
            if (const auto* text = dynamic_cast<const DRW_MText*>(entity)) {
                DRW_MText copied(*text);
                DRW_MText moved(std::move(copied));
                DRW_MText assigned;
                assigned = moved;
                DRW_MText moveAssigned;
                moveAssigned = std::move(assigned);
                copies.mBlock->ent.push_back(new DRW_MText(moveAssigned));
            } else if (const auto* line = dynamic_cast<const DRW_Line*>(entity)) {
                copies.mBlock->ent.push_back(new DRW_Line(*line));
            }
        }
        dx_iface copyWriter;
        t.expect(copyWriter.fileExport(output.string(), DRW::AC1032, binary, &copies, false)
                     && verifyMTextOrientationDxf(output),
                 "MTEXT copy/move/assignment retain parsed orientation provenance");
        id = 0;
        for (auto* entity : data.mBlock->ent) {
            if (auto* text = dynamic_cast<DRW_MText*>(entity)) {
                if (id == 1) text->angle = 45;
                if (id == 2) text->secPoint = {1, 0, 0};
                if (id == 3) { text->angle = 60; text->secPoint = {1, 1, 0}; }
                ++id;
            }
        }
        dx_iface editWriter;
        t.expect(editWriter.fileExport(output.string(), DRW::AC1032, binary, &data, false)
                     && verifyMTextOrientationDxf(output, true),
                 "MTEXT read-then-edit angle/vector/both selection is deterministic");
        t.expect(generateMTextOrientationDxf(source, binary, true)
                     && verifyMTextOrientationDxf(source),
                 "R2018 nested column direction cannot change main MTEXT orientation");
        dx_data fresh;
        for (int kind = 0; kind != 3; ++kind) {
            auto* text = new DRW_MText();
            text->text = "FRESH_" + std::to_string(kind); text->height = 2;
            if (kind != 1) text->angle = 30;
            if (kind != 0) text->secPoint = {0, 1, 0};
            fresh.mBlock->ent.push_back(text);
        }
        dx_iface freshWriter;
        const bool freshWritten = freshWriter.fileExport(output.string(), DRW::AC1032, binary, &fresh, false);
        dx_data freshDecoded;
        dx_iface freshReader;
        bool freshValid = freshWritten && freshReader.fileImport(output.string(), &freshDecoded, false)
            && freshDecoded.mBlock->ent.size() == 3u;
        int freshId = 0;
        for (const auto* entity : freshDecoded.mBlock->ent) {
            const auto* text = dynamic_cast<const DRW_MText*>(entity);
            freshValid = text && text->angle == (freshId++ == 0 ? 30 : 90) && freshValid;
        }
        freshId = 0;
        for (const auto* entity : fresh.mBlock->ent) {
            const auto* text = static_cast<const DRW_MText*>(entity);
            freshValid = text->angle == (freshId++ == 1 ? 0 : 30) && freshValid;
        }
        t.expect(freshValid, "fresh API MTEXT angle/vector/conflicting fields retain legacy behavior without mutation");
        testEmbeddedMTextOrientation(t, binary, output, 100);
        testEmbeddedMTextOrientation(t, binary, output, 101);
        std::error_code error;
        std::filesystem::remove(source, error); std::filesystem::remove(output, error);
    }
}

const std::vector<int>& expectedClassicVertexIdentifiers() {
    static const std::vector<int> values {
        0, 70001, std::numeric_limits<std::int32_t>::max(),
        80001, 80002, 0, 90001, 90002, 90003, 90004,
        100001, 100002, 100003, 100010, 100011};
    return values;
}

// Literal modern DXF controls, independent of writePolyline's emission rules.
bool generateClassicVertexIdentifiers(const std::filesystem::path& path, bool binary) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags;
    if (binary) tags = std::make_unique<dxfWriterBinary>(&stream);
    else tags = std::make_unique<dxfWriterAscii>(&stream);
    tags->setVersion("AC1024", true);
    const auto point = [&](int code, DRW_Coord value) {
        tags->writeDouble(code, value.x); tags->writeDouble(code + 10, value.y);
        tags->writeDouble(code + 20, value.z);
    };
    tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1024");
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "SECTION");
    tags->writeString(2, "ENTITIES");
    std::size_t identifierIndex = 0;
    for (int family : {0, 8, 16, 64}) {
        tags->writeString(0, "POLYLINE");
        if (family == 0)
            tags->writeString(5, "A0");
        tags->writeString(100, "AcDbEntity");
        tags->writeString(8, "0");
        tags->writeString(100, family == 0 ? "AcDb2dPolyline" : family == 8
            ? "AcDb3dPolyline" : family == 16 ? "AcDbPolygonMesh" : "AcDbPolyFaceMesh");
        point(10, {0, 0, family == 0 ? 3.0 : 0.0}); tags->writeInt16(70, family);
        if (family == 0) point(210, {0, .6, .8});
        if (family == 16) { tags->writeInt16(71, 2); tags->writeInt16(72, 2); }
        if (family == 64) { tags->writeInt16(71, 3); tags->writeInt16(72, 2); }
        const int count = family == 16 ? 4 : family == 64 ? 5 : 3;
        for (int index = 0; index != count; ++index) {
            const bool face = family == 64 && index >= 3;
            tags->writeString(0, "VERTEX"); tags->writeString(100, "AcDbEntity");
            tags->writeString(8, "0");
            if (!face) tags->writeString(100, "AcDbVertex");
            tags->writeString(100, face ? "AcDbFaceRecord" : family == 0
                ? "AcDb2dVertex" : family == 8 ? "AcDb3dPolylineVertex"
                : family == 16 ? "AcDbPolygonMeshVertex" : "AcDbPolyFaceMeshVertex");
            point(10, face ? DRW_Coord{} : DRW_Coord{index + 1.0, index == 1 ? 4.0 : index + 2.0,
                  family == 0 ? 0.0 : index + 3.0});
            tags->writeInt16(70, face ? 128 : family == 0 ? 0 : family == 8 ? 32
                                            : family == 16 ? 64 : 192);
            if (face) {
                tags->writeInt16(71, index == 3 ? 1 : 2);
                tags->writeInt16(72, index == 3 ? -2 : 0);
                tags->writeInt16(73, index == 3 ? 3 : 123); // inactive after first zero
            }
            const int identifier = expectedClassicVertexIdentifiers()[identifierIndex++];
            if (identifier != 0) tags->writeInt32(91, identifier);
        }
        tags->writeString(0, "SEQEND");
        if (family == 0) {
            tags->writeString(5, "A1"); tags->writeString(330, "A0");
            tags->writeInt16(67, 1); tags->writeString(8, "POLY_FOOTER");
            tags->writeInt16(62, 4);
        } else {
            tags->writeString(8, "0");
        }
    }
    tags->writeString(0, "LINE"); tags->writeString(100, "AcDbEntity");
    tags->writeString(8, "0"); tags->writeString(100, "AcDbLine");
    point(10, {71, 72, 73}); point(11, {74, 75, 76});
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

std::vector<int> classicVertexIdentifiers(const dx_data& data) {
    std::vector<int> identifiers;
    for (const auto* entity : data.mBlock->ent)
        if (const auto* polyline = dynamic_cast<const DRW_Polyline*>(entity))
            for (const auto& vertex : polyline->vertlist)
                identifiers.push_back(vertex->identifier);
    return identifiers;
}

bool verifyClassicVertexIdentifiers(const std::filesystem::path& path) {
    dx_data data; dx_iface reader;
    if (!reader.fileImport(path.string(), &data, false)
        || data.mBlock->ent.size() != 5u
        || classicVertexIdentifiers(data) != expectedClassicVertexIdentifiers()) return false;
    const std::vector<DRW_Entity*> entities(data.mBlock->ent.begin(), data.mBlock->ent.end());
    const auto* planar = dynamic_cast<const DRW_Polyline*>(entities[0]);
    const auto* spatial = dynamic_cast<const DRW_Polyline*>(entities[1]);
    const auto* mesh = dynamic_cast<const DRW_Polyline*>(entities[2]);
    const auto* polyface = dynamic_cast<const DRW_Polyline*>(entities[3]);
    return planar && planar->flags == 0 && planar->basePoint.z == 3
        && planar->extPoint.y == .6 && planar->extPoint.z == .8
        && spatial && spatial->flags == 8 && spatial->vertlist[2]->basePoint.z == 5
        && mesh && mesh->flags == 16 && mesh->vertexcount == 2 && mesh->facecount == 2
        && polyface && polyface->flags == 64 && polyface->vertlist.size() == 5u
        && polyface->vertlist[3]->vindex1 == 1 && polyface->vertlist[3]->vindex2 == -2
        && polyface->vertlist[3]->vindex3 == 3 && polyface->vertlist[3]->vindex4 == 0
        && polyface->vertlist[4]->vindex1 == 2 && polyface->vertlist[4]->vindex2 == 0
        && data.mBlock->ent.back()->eType == DRW::LINE;
}

bool literalClassicIdentifiersMatch(const std::filesystem::path& path, bool binary,
                                    const std::vector<int>& expected,
                                    DRW::Version version = DRW::AC1024) {
    std::ifstream stream(path, std::ios::binary);
    if (binary) stream.seekg(22);
    std::unique_ptr<dxfReader> tags;
    if (binary && version <= DRW::AC1009) tags = std::make_unique<dxfReaderBinaryR12>(&stream);
    else if (binary) tags = std::make_unique<dxfReaderBinary>(&stream);
    else tags = std::make_unique<dxfReaderAscii>(&stream);
    std::vector<int> identifiers;
    bool vertex = false;
    int identifier = 0, code = 0;
    while (tags->readRec(&code)) {
        if (code == 0) {
            if (vertex) identifiers.push_back(identifier);
            vertex = tags->getString() == "VERTEX";
            identifier = 0;
            if (tags->getString() == "EOF") return identifiers == expected;
        } else if (vertex && code == 91) identifier = tags->getInt32();
    }
    return false;
}

void testClassicVertexIdentifierRetention(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (bool binary : {false, true}) {
        const auto source = std::filesystem::temp_directory_path()
            / ("libdxfrw-vertex-ids-" + std::to_string(nonce) + (binary ? "-bin.dxf" : "-asc.dxf"));
        const auto output = source.parent_path() / (source.stem().string() + "-out.dxf");
        t.expect(generateClassicVertexIdentifiers(source, binary)
                     && verifyClassicVertexIdentifiers(source),
                 "literal classic VERTEX identifiers and geometry are parsed");
        dx_data data; dx_iface reader, writer;
        t.expect(reader.fileImport(source.string(), &data, false), "classic ID input imports");
        const DRW_Polyline* sourcePlanar = data.mBlock != nullptr
            && !data.mBlock->ent.empty()
            ? dynamic_cast<const DRW_Polyline*>(data.mBlock->ent.front())
            : nullptr;
        const DRW_SeqEnd* sourceFooter = sourcePlanar != nullptr
            ? sourcePlanar->seqEndEntity.get() : nullptr;
        t.expect(sourceFooter != nullptr && sourceFooter->handle == 0xA1u
                     && sourceFooter->parentHandle == 0xA0u
                     && sourceFooter->space == DRW::PaperSpace
                     && sourceFooter->layer == "POLY_FOOTER"
                     && sourceFooter->color == 4
                     && sourceFooter->appData.empty(),
                 "classic POLYLINE retains its SEQEND common metadata");
        if (sourcePlanar != nullptr && sourceFooter != nullptr) {
            DRW_Polyline copiedPlanar(*sourcePlanar);
            copiedPlanar.seqEndEntity->layer = "POLY_COPY_LAYER";
            t.expect(copiedPlanar.seqEndEntity.get() != sourceFooter
                         && copiedPlanar.seqEndEntity->layer == "POLY_COPY_LAYER"
                         && sourceFooter->layer == "POLY_FOOTER",
                     "copied POLYLINE owns an independent SEQEND carrier");
        }
        for (auto version : {DRW::AC1024, DRW::AC1032}) {
            t.expect(writer.fileExport(output.string(), version, binary, &data, false)
                         && verifyClassicVertexIdentifiers(output)
                         && literalClassicIdentifiersMatch(output, binary, expectedClassicVertexIdentifiers()),
                     "modern classic IDs survive public and literal read-back with full I32 width");
            dx_data footerReadback;
            dx_iface footerReader;
            const bool footerRoundTrip = footerReader.fileImport(
                output.string(), &footerReadback, false);
            const DRW_Polyline* roundTripPlanar = footerRoundTrip
                && footerReadback.mBlock != nullptr
                && !footerReadback.mBlock->ent.empty()
                ? dynamic_cast<const DRW_Polyline*>(
                    footerReadback.mBlock->ent.front()) : nullptr;
            const DRW_SeqEnd* roundTripFooter = roundTripPlanar != nullptr
                ? roundTripPlanar->seqEndEntity.get() : nullptr;
            t.expect(footerRoundTrip && roundTripFooter != nullptr
                         && countDxfRecords(output, binary) == 4u
                         && roundTripFooter->parentHandle == roundTripPlanar->handle
                         && roundTripFooter->space == DRW::PaperSpace
                         && roundTripFooter->layer == "POLY_FOOTER"
                         && roundTripFooter->color == 4
                         && roundTripFooter->appData.empty(),
                     "classic POLYLINE round-trip emits one owned SEQEND with metadata");
            const auto secondOutput = output.parent_path()
                / (output.stem().string() + "-second.dxf");
            dx_iface secondWriter;
            dx_data thirdReadback;
            dx_iface thirdReader;
            const bool thirdRead = footerRoundTrip
                && secondWriter.fileExport(secondOutput.string(), version,
                                           binary, &footerReadback, false)
                && thirdReader.fileImport(secondOutput.string(), &thirdReadback,
                                          false);
            const DRW_Polyline* thirdPlanar = thirdRead
                && thirdReadback.mBlock != nullptr
                && !thirdReadback.mBlock->ent.empty()
                ? dynamic_cast<const DRW_Polyline*>(
                    thirdReadback.mBlock->ent.front()) : nullptr;
            const DRW_SeqEnd* thirdFooter = thirdPlanar != nullptr
                ? thirdPlanar->seqEndEntity.get() : nullptr;
            t.expect(thirdRead && thirdFooter != nullptr
                         && countDxfRecords(secondOutput, binary) == 4u
                         && thirdFooter->parentHandle == thirdPlanar->handle
                         && thirdFooter->space == DRW::PaperSpace
                         && thirdFooter->layer == "POLY_FOOTER"
                         && thirdFooter->color == 4,
                     "classic POLYLINE footer survives two conversions and a third read");
            std::error_code secondCleanupError;
            std::filesystem::remove(secondOutput, secondCleanupError);
            t.expect(classicVertexIdentifiers(data) == expectedClassicVertexIdentifiers(),
                     "identifier serialization does not mutate caller IDs");
        }
        const auto* sourcePolyface = static_cast<const DRW_Polyline*>(*std::next(data.mBlock->ent.begin(), 3));
        t.expect(sourcePolyface->vertlist[4]->vindex3 == 123,
                 "identifier emission preserves inactive caller face indices");
        dx_data copied;
        for (const auto* entity : data.mBlock->ent)
            if (const auto* polyline = dynamic_cast<const DRW_Polyline*>(entity))
                copied.mBlock->ent.push_back(new DRW_Polyline(*polyline));
        auto* edited = static_cast<DRW_Polyline*>(copied.mBlock->ent.front());
        edited->vertlist[1]->identifier = 80002;
        auto expected = expectedClassicVertexIdentifiers(); expected[1] = 80002;
        t.expect(writer.fileExport(output.string(), DRW::AC1024, binary, &copied, false)
                     && literalClassicIdentifiersMatch(output, binary, expected)
                     && classicVertexIdentifiers(data) == expectedClassicVertexIdentifiers(),
                 "copied/read-edited IDs serialize without modifying original children");
        for (auto older : {DRW::AC1009, DRW::AC1014, DRW::AC1021}) {
            { std::ofstream sentinel(output, std::ios::binary | std::ios::trunc); sentinel << "unchanged"; }
            t.expect(!writer.fileExport(output.string(), older, binary, &data, false),
                     "unqualified older target explicitly rejects nonzero modern VERTEX IDs");
            std::ifstream preserved(output, std::ios::binary);
            t.expect(std::string(std::istreambuf_iterator<char>(preserved), {}) == "unchanged"
                         && classicVertexIdentifiers(data) == expectedClassicVertexIdentifiers(),
                     "older-target identifier rejection preserves destination and caller IDs");
        }
        for (auto* entity : copied.mBlock->ent)
            for (const auto& vertex : static_cast<DRW_Polyline*>(entity)->vertlist) vertex->identifier = 0;
        t.expect(writer.fileExport(output.string(), DRW::AC1009, binary, &copied, false)
                     && literalClassicIdentifiersMatch(output, binary, std::vector<int>(expected.size(), 0), DRW::AC1009),
                 "default-ID older geometry remains supported after rejected export");
        dx_data r12FooterReadback;
        dx_iface r12FooterReader;
        const bool r12FooterRoundTrip = r12FooterReader.fileImport(
            output.string(), &r12FooterReadback, false);
        const DRW_Polyline* r12Planar = r12FooterRoundTrip
            && r12FooterReadback.mBlock != nullptr
            && !r12FooterReadback.mBlock->ent.empty()
            ? dynamic_cast<const DRW_Polyline*>(
                r12FooterReadback.mBlock->ent.front()) : nullptr;
        const DRW_SeqEnd* r12Footer = r12Planar != nullptr
            ? r12Planar->seqEndEntity.get() : nullptr;
        t.expect(r12FooterRoundTrip && r12Footer != nullptr
                     && r12Footer->handle != 0u
                     && r12Footer->parentHandle == DRW::NoHandle
                     && r12Footer->space == DRW::PaperSpace
                     && r12Footer->layer == "POLY_FOOTER"
                     && r12Footer->color == 4,
                 "R12 POLYLINE footer emits supported common tags without modern owner fields");
        const auto r12SecondOutput = output.parent_path()
            / (output.stem().string() + "-r12-second.dxf");
        dx_iface r12SecondWriter;
        dx_data r12ThirdReadback;
        dx_iface r12ThirdReader;
        const bool r12ThirdRead = r12FooterRoundTrip
            && r12SecondWriter.fileExport(r12SecondOutput.string(),
                                          DRW::AC1009, binary,
                                          &r12FooterReadback, false)
            && r12ThirdReader.fileImport(r12SecondOutput.string(),
                                         &r12ThirdReadback, false);
        const DRW_Polyline* r12ThirdPlanar = r12ThirdRead
            && r12ThirdReadback.mBlock != nullptr
            && !r12ThirdReadback.mBlock->ent.empty()
            ? dynamic_cast<const DRW_Polyline*>(
                r12ThirdReadback.mBlock->ent.front()) : nullptr;
        const DRW_SeqEnd* r12ThirdFooter = r12ThirdPlanar != nullptr
            ? r12ThirdPlanar->seqEndEntity.get() : nullptr;
        t.expect(r12ThirdRead && r12ThirdFooter != nullptr
                     && r12ThirdFooter->parentHandle == DRW::NoHandle
                     && r12ThirdFooter->space == DRW::PaperSpace
                     && r12ThirdFooter->layer == "POLY_FOOTER"
                     && r12ThirdFooter->color == 4,
                 "R12 POLYLINE footer survives two conversions and a third read");
        std::error_code r12CleanupError;
        std::filesystem::remove(r12SecondOutput, r12CleanupError);
        std::error_code error;
        std::filesystem::remove(source, error); std::filesystem::remove(output, error);
    }
}

// Component omission controls exercise the existing reader policy, not a
// claim that malformed coordinate children are valid interoperable DXF.
bool generateClassicVertexPresence(const std::filesystem::path& path, bool binary,
                                   int family, int missingIndex = -1,
                                   int missingCode = 0, bool faceFirst = false,
                                   int faceLocation = 0) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags;
    if (binary) tags = std::make_unique<dxfWriterBinary>(&stream);
    else tags = std::make_unique<dxfWriterAscii>(&stream);
    tags->setVersion("AC1024", true);
    const auto point = [&](int code, DRW_Coord value) {
        tags->writeDouble(code, value.x); tags->writeDouble(code + 10, value.y);
        tags->writeDouble(code + 20, value.z);
    };
    const auto line = [&](double value) {
        tags->writeString(0, "LINE"); tags->writeString(100, "AcDbEntity");
        tags->writeString(8, "0"); tags->writeString(100, "AcDbLine");
        point(10, {value, 2, 3}); point(11, {value + 1, 4, 5});
    };
    tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1024");
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "SECTION");
    tags->writeString(2, "ENTITIES"); line(101);
    tags->writeString(0, "POLYLINE"); tags->writeString(100, "AcDbEntity");
    tags->writeString(8, "0"); tags->writeString(100, family == 0 ? "AcDb2dPolyline"
        : family == 8 ? "AcDb3dPolyline" : family == 16 ? "AcDbPolygonMesh" : "AcDbPolyFaceMesh");
    point(10, {}); tags->writeInt16(70, family);
    if (family == 16) { tags->writeInt16(71, 1); tags->writeInt16(72, 3); }
    if (family == 64) { tags->writeInt16(71, 3); tags->writeInt16(72, 1); }
    int coordinate = 0;
    for (int record = 0; record != (family == 64 ? 4 : 3); ++record) {
        const bool face = family == 64 && record == (faceFirst ? 0 : 3);
        tags->writeString(0, "VERTEX"); tags->writeString(100, "AcDbEntity");
        tags->writeString(8, "0");
        if (!face) tags->writeString(100, "AcDbVertex");
        tags->writeString(100, face ? "AcDbFaceRecord" : family == 0 ? "AcDb2dVertex"
            : family == 8 ? "AcDb3dPolylineVertex" : family == 16
            ? "AcDbPolygonMeshVertex" : "AcDbPolyFaceMeshVertex");
        if (face) {
            if (faceLocation == 0) point(10, {});
            else if (faceLocation == 2) tags->writeDouble(10, 999); // ignored partial location
            tags->writeInt16(70, 128); tags->writeInt16(71, 1);
            tags->writeInt16(72, -2); tags->writeInt16(73, 3);
        } else {
            for (int code : {10, 20, 30})
                if (coordinate != missingIndex || code != missingCode)
                    tags->writeDouble(code, coordinate + (code == 10 ? 1.0 : code == 20 ? 2.0 : 3.0));
            tags->writeInt16(70, family == 0 ? 0 : family == 8 ? 32 : family == 16 ? 64 : 192);
            ++coordinate;
        }
    }
    tags->writeString(0, "SEQEND"); tags->writeString(8, "0"); line(201);
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

bool classicPresenceMatches(const dx_data& data, int family, int optionalZ = -1) {
    if (data.mBlock->ent.size() != 3u) return false;
    const auto* first = dynamic_cast<const DRW_Line*>(data.mBlock->ent.front());
    const auto* last = dynamic_cast<const DRW_Line*>(data.mBlock->ent.back());
    const auto* polyline = dynamic_cast<const DRW_Polyline*>(*std::next(data.mBlock->ent.begin()));
    if (!first || !last || first->basePoint.x != 101 || last->basePoint.x != 201
        || !polyline || polyline->flags != family) return false;
    int coordinate = 0, faces = 0;
    for (const auto& vertex : polyline->vertlist) {
        if (family == 64 && (vertex->flags & 192) == 128) {
            if (vertex->vindex1 != 1 || vertex->vindex2 != -2 || vertex->vindex3 != 3) return false;
            ++faces;
        } else {
            if (vertex->basePoint.x != coordinate + 1.0 || vertex->basePoint.y != coordinate + 2.0
                || vertex->basePoint.z != (coordinate == optionalZ ? 0.0 : coordinate + 3.0)) return false;
            ++coordinate;
        }
    }
    return coordinate == 3 && faces == (family == 64 ? 1 : 0);
}

bool generateClassicVertexWithoutSubtype(const std::filesystem::path& path,
                                         bool binary) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
        return false;
    if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags;
    if (binary) tags = std::make_unique<dxfWriterBinary>(&stream);
    else tags = std::make_unique<dxfWriterAscii>(&stream);
    tags->setVersion("AC1014", true);
    const auto point = [&](int code, DRW_Coord value) {
        tags->writeDouble(code, value.x);
        tags->writeDouble(code + 10, value.y);
        tags->writeDouble(code + 20, value.z);
    };
    const auto line = [&](double x) {
        tags->writeString(0, "LINE");
        tags->writeString(100, "AcDbEntity");
        tags->writeString(8, "0");
        tags->writeString(100, "AcDbLine");
        point(10, {x, 2, 3});
        point(11, {x + 1, 4, 5});
    };

    tags->writeString(0, "SECTION");
    tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER");
    tags->writeString(1, "AC1014");
    tags->writeString(0, "ENDSEC");
    tags->writeString(0, "SECTION");
    tags->writeString(2, "ENTITIES");
    line(101);
    tags->writeString(0, "POLYLINE");
    tags->writeString(100, "AcDbEntity");
    tags->writeString(8, "0");
    tags->writeString(100, "AcDb2dPolyline");
    point(10, {});
    tags->writeInt16(70, 1);
    tags->writeString(0, "VERTEX");
    tags->writeString(100, "AcDbEntity");
    tags->writeString(8, "0");
    tags->writeString(100, "AcDbVertex");
    // This is the reported AC1014 shape: the parent's 2D flag identifies the
    // vertex role, but the child omits AcDb2dVertex.
    point(10, {1.25, 2.5, 3.75});
    tags->writeInt16(70, 0);
    tags->writeString(0, "SEQEND");
    tags->writeString(8, "0");
    line(201);
    tags->writeString(0, "ENDSEC");
    tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

bool generateR12ClassicVertexWithSubclassMarkers(
    const std::filesystem::path& path, bool binary) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
        return false;
    if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags;
    if (binary) tags = std::make_unique<dxfWriterBinaryR12>(&stream);
    else tags = std::make_unique<dxfWriterAscii>(&stream);
    tags->setVersion("AC1009", true);
    const auto point = [&](int code, DRW_Coord value) {
        tags->writeDouble(code, value.x);
        tags->writeDouble(code + 10, value.y);
        tags->writeDouble(code + 20, value.z);
    };
    const auto line = [&](double x) {
        tags->writeString(0, "LINE");
        tags->writeString(8, "0");
        point(10, {x, 2, 3});
        point(11, {x + 1, 4, 5});
    };

    tags->writeString(0, "SECTION");
    tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER");
    tags->writeString(1, "AC1009");
    tags->writeString(0, "ENDSEC");
    tags->writeString(0, "SECTION");
    tags->writeString(2, "ENTITIES");
    line(101);
    tags->writeString(0, "POLYLINE");
    tags->writeString(100, "AcDbEntity");
    tags->writeString(8, "0");
    tags->writeString(100, "AcDb2dPolyline");
    point(10, {});
    tags->writeInt16(66, 1);
    tags->writeInt16(70, 0);
    for (int vertexIndex = 0; vertexIndex != 3; ++vertexIndex) {
        tags->writeString(0, "VERTEX");
        tags->writeString(100, "AcDbEntity");
        tags->writeString(8, "0");
        tags->writeString(100, "AcDbVertex");
        tags->writeString(100, "AcDb2dVertex");
        const double base = static_cast<double>(vertexIndex * 3 + 1);
        point(10, {base, base + 1, base + 2});
        tags->writeInt16(70, 0);
    }
    tags->writeString(0, "SEQEND");
    tags->writeString(8, "0");
    line(201);
    tags->writeString(0, "ENDSEC");
    tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

bool classicVertexSubclassMarkersMatch(const std::filesystem::path& path,
                                       bool binary, bool canonical) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        input.seekg(22);
        reader = std::make_unique<dxfReaderBinary>(&input);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&input);
    }

    std::vector<std::vector<std::string>> vertexSubclasses;
    std::vector<std::string> currentSubclasses;
    bool inVertex = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            if (inVertex) {
                vertexSubclasses.push_back(currentSubclasses);
                currentSubclasses.clear();
            }
            const std::string recordType = reader->getString();
            inVertex = recordType == "VERTEX";
            if (recordType == "EOF")
                break;
        } else if (inVertex && code == 100) {
            currentSubclasses.push_back(reader->getString());
        }
    }
    if (inVertex)
        vertexSubclasses.push_back(currentSubclasses);
    const std::vector<std::string> expected = canonical
        ? std::vector<std::string>{"AcDbEntity", "AcDbVertex", "AcDb2dVertex"}
        : std::vector<std::string>{"AcDbEntity", "AcDbVertex"};
    return vertexSubclasses.size() == 1u && vertexSubclasses.front() == expected;
}

bool classic2dVertexAndSentinelsMatch(const dx_data& data) {
    if (data.mBlock == nullptr || data.mBlock->ent.size() != 3u)
        return false;
    const auto first = data.mBlock->ent.begin();
    const auto middle = std::next(first);
    const auto last = std::next(middle);
    const auto* firstLine = dynamic_cast<const DRW_Line*>(*first);
    const auto* polyline = dynamic_cast<const DRW_Polyline*>(*middle);
    const auto* lastLine = dynamic_cast<const DRW_Line*>(*last);
    if (firstLine == nullptr || polyline == nullptr || lastLine == nullptr
        || firstLine->basePoint.x != 101 || firstLine->secPoint.x != 102
        || lastLine->basePoint.x != 201 || lastLine->secPoint.x != 202
        || polyline->flags != 1 || polyline->vertlist.size() != 1u)
        return false;
    const auto* vertex = polyline->vertlist.front().get();
    return vertex != nullptr && vertex->flags == 0
        && vertex->basePoint.x == 1.25 && vertex->basePoint.y == 2.5
        && vertex->basePoint.z == 3.75;
}

bool classicR12ThreeVerticesAndSentinelsMatch(const dx_data& data) {
    if (data.mBlock == nullptr || data.mBlock->ent.size() != 3u)
        return false;
    const auto first = data.mBlock->ent.begin();
    const auto middle = std::next(first);
    const auto last = std::next(middle);
    const auto* firstLine = dynamic_cast<const DRW_Line*>(*first);
    const auto* polyline = dynamic_cast<const DRW_Polyline*>(*middle);
    const auto* lastLine = dynamic_cast<const DRW_Line*>(*last);
    if (firstLine == nullptr || polyline == nullptr || lastLine == nullptr
        || firstLine->basePoint.x != 101 || firstLine->secPoint.x != 102
        || lastLine->basePoint.x != 201 || lastLine->secPoint.x != 202
        || polyline->flags != 0 || polyline->vertlist.size() != 3u)
        return false;
    for (std::size_t index = 0; index < polyline->vertlist.size(); ++index) {
        const auto* vertex = polyline->vertlist[index].get();
        const double base = static_cast<double>(index * 3u + 1u);
        if (vertex == nullptr || vertex->flags != 0
            || vertex->basePoint.x != base
            || vertex->basePoint.y != base + 1
            || vertex->basePoint.z != base + 2)
            return false;
    }
    return true;
}

bool r12ClassicPolylineSubclassMarkersMatch(
    const std::filesystem::path& path, bool binary, bool expectedMarkers) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        input.seekg(22);
        reader = std::make_unique<dxfReaderBinaryR12>(&input);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&input);
    }
    reader->setVersion("AC1009", true);

    int polylineCount = 0;
    int vertexCount = 0;
    bool inClassicRecord = false;
    bool hasSubclassMarker = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string recordType = reader->getString();
            inClassicRecord = recordType == "POLYLINE"
                || recordType == "VERTEX";
            if (recordType == "POLYLINE")
                ++polylineCount;
            else if (recordType == "VERTEX")
                ++vertexCount;
            else if (recordType == "EOF")
                break;
        } else if (inClassicRecord && code == 100) {
            hasSubclassMarker = true;
        }
    }
    return polylineCount == 1 && vertexCount == 3
        && hasSubclassMarker == expectedMarkers;
}

bool verifyClassicVertexPresence(const std::filesystem::path& path) {
    dx_data data; dx_iface reader;
    return reader.fileImport(path.string(), &data, false) && classicPresenceMatches(data, 8);
}

void testClassicVertexSubclassOmission(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (bool binary : {false, true}) {
        const auto stem = std::filesystem::temp_directory_path()
            / ("libdxfrw-vertex-subclass-" + std::to_string(nonce)
               + (binary ? "-bin" : "-asc"));
        const auto omittedSubtypePath = std::filesystem::path(stem.string() + ".dxf");
        const auto canonicalSubtypePath = std::filesystem::path(stem.string() + "-canonical.dxf");
        dx_iface reader, writer, canonicalReader;
        dx_data input, canonicalReadback;
        t.expect(generateClassicVertexWithoutSubtype(omittedSubtypePath, binary)
                     && classicVertexSubclassMarkersMatch(omittedSubtypePath, binary, false),
                 "generate AC1014 2D VERTEX with base subclass marker and no specific marker");
        t.expect(reader.fileImport(omittedSubtypePath.string(), &input, false)
                     && classic2dVertexAndSentinelsMatch(input),
                 "AC1014 parent identifies the 2D VERTEX and following LINE remains aligned");
        t.expect(writer.fileExport(canonicalSubtypePath.string(), DRW::AC1014,
                                   binary, &input, false)
                     && classicVertexSubclassMarkersMatch(canonicalSubtypePath, binary, true),
                 "AC1014 re-export writes canonical AcDbVertex and AcDb2dVertex markers");
        t.expect(canonicalReader.fileImport(canonicalSubtypePath.string(),
                                            &canonicalReadback, false)
                     && classic2dVertexAndSentinelsMatch(canonicalReadback),
                 "canonical AC1014 VERTEX output re-import preserves data and next LINE");
        std::error_code error;
        std::filesystem::remove(omittedSubtypePath, error);
        std::filesystem::remove(canonicalSubtypePath, error);
    }

    for (bool binary : {false, true}) {
        const auto stem = std::filesystem::temp_directory_path()
            / ("libdxfrw-r12-vertex-subclass-" + std::to_string(nonce)
               + (binary ? "-bin" : "-asc"));
        const auto sourcePath = std::filesystem::path(stem.string() + ".dxf");
        const auto outputPath =
            std::filesystem::path(stem.string() + "-canonical.dxf");
        dx_iface reader, writer, canonicalReader;
        dx_data input, canonicalReadback;
        t.expect(generateR12ClassicVertexWithSubclassMarkers(sourcePath, binary)
                     && r12ClassicPolylineSubclassMarkersMatch(sourcePath,
                                                                binary, true),
                 "generate AC1009 POLYLINE/three-VERTEX compatibility input with group-100 markers");
        t.expect(reader.fileImport(sourcePath.string(), &input, false)
                     && classicR12ThreeVerticesAndSentinelsMatch(input),
                 "AC1009 tolerates extra subclass markers without losing ordered vertices or LINE sentinels");
        const bool exported = writer.fileExport(outputPath.string(),
                                                 DRW::AC1009, binary,
                                                 &input, false);
        t.expect(exported,
                 "AC1009 canonical re-export succeeds for the compatibility input");
        const bool markerFree = exported
            && r12ClassicPolylineSubclassMarkersMatch(outputPath, binary,
                                                      false);
        t.expect(markerFree,
                 "AC1009 canonical re-export omits out-of-profile subclass markers");
        t.expect(canonicalReader.fileImport(outputPath.string(),
                                            &canonicalReadback, false)
                     && classicR12ThreeVerticesAndSentinelsMatch(
                         canonicalReadback),
                 "canonical AC1009 output preserves all vertices and both surrounding LINE records");
        std::error_code error;
        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(outputPath, error);
    }
}

void testClassicVertexPresenceBoundaries(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-vertex-presence-" + std::to_string(nonce) + (binary ? "-bin.dxf" : "-asc.dxf"));
        for (int family : {0, 8, 16, 64}) {
            for (int coordinate = 0; coordinate != 3; ++coordinate) {
                for (int code : {10, 20}) {
                    t.expect(generateClassicVertexPresence(path, binary, family, coordinate, code),
                             "generate omitted-component coordinate-child control");
                    dx_data invalid; FixtureInterface capture; capture.attach(&invalid);
                    const std::string filename = path.string(); dxfRW reader(filename.c_str());
                    t.expect(!reader.read(&capture, false) && reader.getError() == DRW::BAD_CODE_PARSED
                                 && invalid.mBlock->ent.size() == 1u
                                 && invalid.mBlock->ent.front()->eType == DRW::LINE,
                             "every first/middle/last coordinate child requires its own X/Y pair without partial parent callback");
                    dx_data complete; capture.attach(&complete);
                    t.expect(generateClassicVertexPresence(path, binary, family)
                                 && reader.read(&capture, false) && classicPresenceMatches(complete, family),
                             "same reader accepts complete sequence after omitted-component failure");
                }
                dx_data sparse; dx_iface reader;
                t.expect(generateClassicVertexPresence(path, binary, family, coordinate, 30)
                             && reader.fileImport(path.string(), &sparse, false)
                             && classicPresenceMatches(sparse, family, coordinate),
                         "existing optional-Z zero-default policy holds for each coordinate child");
            }
        }
        for (bool first : {false, true}) {
            for (int location : {0, 1, 2}) {
                dx_data data; dx_iface reader, writer;
                t.expect(generateClassicVertexPresence(path, binary, 64, -1, 0, first, location)
                             && reader.fileImport(path.string(), &data, false)
                             && classicPresenceMatches(data, 64),
                         "first/later POLYFACE faces tolerate ignored complete/absent/partial locations");
                t.expect(writer.fileExport(path.string(), DRW::AC1024, binary, &data, false),
                         "ignored face location remains canonically writable");
                dx_data canonical;
                t.expect(reader.fileImport(path.string(), &canonical, false)
                             && classicPresenceMatches(canonical, 64),
                         "canonical face output keeps signed topology and next-record boundary");
            }
        }
        std::error_code error; std::filesystem::remove(path, error);
    }
    testClassicVertexSubclassOmission(t);
}

// Author group76 independently of the production writer, which canonicalizes
// it from the actual array. Stale values exercise documented OPEN tolerance.
bool generateLeaderAdvisoryCounts(const std::filesystem::path& path, bool binary,
                                  int limitCount = -1) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
    std::unique_ptr<dxfWriter> tags;
    if (binary) tags = std::make_unique<dxfWriterBinary>(&stream);
    else tags = std::make_unique<dxfWriterAscii>(&stream);
    tags->setVersion("AC1024", true);
    const auto point = [&](int code, DRW_Coord value) {
        tags->writeDouble(code, value.x); tags->writeDouble(code + 10, value.y);
        tags->writeDouble(code + 20, value.z);
    };
    tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
    tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1024");
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "SECTION");
    tags->writeString(2, "ENTITIES");
    const std::array<int, 5> declared {{2, 0, 99, -1, 99}};
    for (int index = 0; index != (limitCount < 0 ? 5 : 1); ++index) {
        tags->writeString(0, "LEADER"); tags->writeString(100, "AcDbEntity");
        tags->writeString(8, "0"); tags->writeInt16(62, 2 + index);
        tags->writeString(100, "AcDbLeader"); tags->writeString(3, "STANDARD");
        tags->writeInt16(71, 1); tags->writeInt16(72, index == 4 ? 1 : 0);
        tags->writeInt16(73, 3); tags->writeInt16(74, 1); tags->writeInt16(75, 0);
        tags->writeDouble(40, 2); tags->writeDouble(41, 4);
        if (limitCount >= 0) tags->writeInt16(76, 0); // independent of actual payload limit
        else if (declared[index] >= 0) tags->writeInt16(76, declared[index]);
        if (limitCount >= 0) {
            for (int vertex = 0; vertex != limitCount; ++vertex)
                point(10, {vertex + 1.0, 2, 3});
        } else {
            point(10, {1, 2, 3}); point(10, {4, 6, 0});
            if (index == 4) point(10, {8, 9, -2.25});
        }
        tags->writeInt16(77, 7); point(210, {0, .6, .8}); point(211, {1, 0, 0});
    }
    tags->writeString(0, "LINE"); tags->writeString(100, "AcDbEntity");
    tags->writeString(8, "0"); tags->writeString(100, "AcDbLine");
    point(10, {71, 72, 73}); point(11, {74, 75, 76});
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

bool leaderAdvisoryCountsMatch(const dx_data& data, bool canonical) {
    if (data.mBlock->ent.size() != 6u) return false;
    const std::array<int, 5> declared {{2, 0, 99, 0, 99}};
    int index = 0;
    for (const auto* entity : data.mBlock->ent) {
        if (index == 5) {
            const auto* line = dynamic_cast<const DRW_Line*>(entity);
            return entity->eType == DRW::LINE && line && line->basePoint.x == 71
                && line->basePoint.y == 72 && line->basePoint.z == 73
                && line->secPoint.x == 74 && line->secPoint.y == 75 && line->secPoint.z == 76;
        }
        const auto* leader = dynamic_cast<const DRW_Leader*>(entity);
        const int actual = index == 4 ? 3 : 2;
        if (!leader || leader->vertexlist.size() != static_cast<std::size_t>(actual)
            || leader->vertnum != (canonical ? actual : declared[index])
            || leader->style != "STANDARD" || leader->color != 2 + index
            || leader->arrow != 1 || leader->leadertype != (index == 4 ? 1 : 0)
            || leader->flag != 3 || leader->hookline != 1 || leader->hookflag != 0
            || leader->textheight != 2 || leader->textwidth != 4 || leader->coloruse != 7
            || leader->extrusionPoint.x != 0 || leader->extrusionPoint.y != .6
            || leader->extrusionPoint.z != .8 || leader->horizdir.x != 1
            || leader->horizdir.y != 0 || leader->horizdir.z != 0) return false;
        const std::array<DRW_Coord, 3> expected {{{1, 2, 3}, {4, 6, 0}, {8, 9, -2.25}}};
        for (int vertex = 0; vertex != actual; ++vertex) {
            const auto& point = *leader->vertexlist[vertex];
            if (point.x != expected[vertex].x || point.y != expected[vertex].y
                || point.z != expected[vertex].z) return false;
        }
        ++index;
    }
    return false;
}

bool verifyLeaderAdvisoryCounts(const std::filesystem::path& path) {
    dx_data data; dx_iface reader;
    return reader.fileImport(path.string(), &data, false) && leaderAdvisoryCountsMatch(data, true);
}

bool literalLeaderCountsMatch(const std::filesystem::path& path, bool binary) {
    std::ifstream stream(path, std::ios::binary);
    if (binary) stream.seekg(22);
    std::unique_ptr<dxfReader> tags;
    if (binary) tags = std::make_unique<dxfReaderBinary>(&stream);
    else tags = std::make_unique<dxfReaderAscii>(&stream);
    std::vector<int> counts;
    bool leader = false; int code = 0;
    while (tags->readRec(&code)) {
        if (code == 0) {
            leader = tags->getString() == "LEADER";
            if (tags->getString() == "EOF") return counts == std::vector<int>{2, 2, 2, 2, 3};
        } else if (leader && code == 76) counts.push_back(tags->getInt32());
    }
    return false;
}

bool generateLeaderAnnotationReference(const std::filesystem::path& path,
                                      bool binary,
                                      bool annotationFirst,
                                      DRW::ETYPE annotationType) {
    dx_data data;
    DRW_Entity* annotation = nullptr;
    std::string annotationRecord;
    if (annotationType == DRW::MTEXT) {
        auto* mtext = new DRW_MText();
        mtext->basePoint = DRW_Coord(10.0, 20.0, 0.0);
        mtext->height = 2.5;
        mtext->widthscale = 18.0;
        mtext->text = "ASSOCIATED_CALLOUT";
        mtext->style = "STANDARD";
        annotation = mtext;
        annotationRecord = "MTEXT";
    } else if (annotationType == DRW::TOLERANCE) {
        auto* tolerance = new DRW_Tolerance();
        tolerance->insertionPoint = DRW_Coord(10.0, 20.0, 0.0);
        tolerance->text = "ASSOCIATED_TOLERANCE";
        tolerance->dimStyleName = "STANDARD";
        annotation = tolerance;
        annotationRecord = "TOLERANCE";
    } else if (annotationType == DRW::INSERT) {
        auto* insert = new DRW_Insert();
        insert->name = "CALLOUT_BLOCK";
        insert->basePoint = DRW_Coord(10.0, 20.0, 0.0);
        annotation = insert;
        annotationRecord = "INSERT";

        DRW_Block_Record record;
        record.handle = 0x514u;
        record.name = "CALLOUT_BLOCK";
        data.blockRecords.push_back(record);
        auto* block = new dx_ifaceBlock();
        block->handle = 0x515u;
        block->parentHandle = record.handle;
        block->name = record.name;
        auto* blockLine = new DRW_Line();
        blockLine->handle = 0x513u;
        blockLine->parentHandle = record.handle;
        blockLine->basePoint = DRW_Coord(0.0, 0.0, 0.0);
        blockLine->secPoint = DRW_Coord(1.0, 1.0, 0.0);
        block->ent.push_back(blockLine);
        data.blocks.push_back(block);
    } else {
        return false;
    }
    annotation->handle = 0x510u;
    auto* leader = new DRW_Leader();
    leader->handle = 0x511u;
    leader->annotHandle = annotation->handle;
    leader->style = "STANDARD";
    leader->flag = 0; // created with text annotation
    leader->leadertype = 0;
    leader->hookline = 1;
    leader->textheight = 2.5;
    leader->textwidth = 18.0;
    leader->vertnum = 2;
    leader->vertexlist.push_back(
        std::make_shared<DRW_Coord>(1.0, 2.0, 0.0));
    leader->vertexlist.push_back(
        std::make_shared<DRW_Coord>(8.0, 12.0, 0.0));
    if (annotationFirst)
        data.mBlock->ent.push_back(annotation);
    data.mBlock->ent.push_back(leader);
    if (!annotationFirst)
        data.mBlock->ent.push_back(annotation);

    auto* suffix = new DRW_Line();
    suffix->handle = 0x512u;
    suffix->basePoint = DRW_Coord(31.0, 32.0, 33.0);
    suffix->secPoint = DRW_Coord(34.0, 35.0, 36.0);
    data.mBlock->ent.push_back(suffix);

    dx_iface writer;
    return writer.fileExport(path.string(), DRW::AC1024, binary, &data, false);
}

bool literalLeaderAnnotationReferenceMatches(
    const std::filesystem::path& path, bool binary,
    const std::string& annotationRecord) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream.good()) return false;
    if (binary) stream.seekg(22);
    std::unique_ptr<dxfReader> tags;
    if (binary)
        tags = std::make_unique<dxfReaderBinary>(&stream);
    else
        tags = std::make_unique<dxfReaderAscii>(&stream);

    std::string record;
    std::string annotationHandle;
    std::string leaderAnnotationHandle;
    std::size_t annotationHandleCount = 0;
    std::size_t leaderAnnotationHandleCount = 0;
    int code = 0;
    while (tags->readRec(&code)) {
        if (code == 0) {
            record = tags->getString();
            if (record == "EOF") break;
        } else if (record == annotationRecord && code == 5) {
            annotationHandle = tags->getHandleString();
            ++annotationHandleCount;
        } else if (record == "LEADER" && code == 340) {
            leaderAnnotationHandle = tags->getHandleString();
            ++leaderAnnotationHandleCount;
        }
    }
    return annotationHandleCount == 1u
        && leaderAnnotationHandleCount == 1u
        && !annotationHandle.empty()
        && annotationHandle == leaderAnnotationHandle;
}

bool leaderAnnotationReferenceRoundTrip(const std::filesystem::path& path,
                                        bool binary,
                                        bool annotationFirst,
                                        DRW::ETYPE annotationType,
                                        const std::string& annotationRecord) {
    if (!generateLeaderAnnotationReference(
            path, binary, annotationFirst, annotationType)) {
        std::cerr << "LEADER target generation failed: " << annotationRecord << '\n';
        return false;
    }
    if (!literalLeaderAnnotationReferenceMatches(
            path, binary, annotationRecord)) {
        std::cerr << "LEADER literal reference failed: " << annotationRecord << '\n';
        return false;
    }

    dx_data data;
    dx_iface reader;
    if (!reader.fileImport(path.string(), &data, false)
        || data.mBlock == nullptr || data.mBlock->ent.size() != 3u) {
        std::cerr << "LEADER typed import failed: " << annotationRecord << '\n';
        return false;
    }

    const DRW_Entity* annotation = nullptr;
    const DRW_Leader* leader = nullptr;
    const DRW_Line* suffix = nullptr;
    for (const DRW_Entity* entity : data.mBlock->ent) {
        if (entity == nullptr) return false;
        if (entity->eType == annotationType)
            annotation = entity;
        else if (entity->eType == DRW::LEADER)
            leader = static_cast<const DRW_Leader*>(entity);
        else if (entity->eType == DRW::LINE)
            suffix = static_cast<const DRW_Line*>(entity);
    }
    if (annotation == nullptr || leader == nullptr || suffix == nullptr
        || annotation->handle == 0u
        || leader->annotHandle != annotation->handle
        || leader->textheight != 2.5 || leader->textwidth != 18.0
        || suffix->basePoint.x != 31.0 || suffix->basePoint.y != 32.0
        || suffix->basePoint.z != 33.0 || suffix->secPoint.x != 34.0
        || suffix->secPoint.y != 35.0 || suffix->secPoint.z != 36.0) {
        std::cerr << "LEADER typed identity or suffix failed: " << annotationRecord
                  << " target=" << (annotation == nullptr ? "null" : "present")
                  << " leader=" << (leader == nullptr ? "null" : "present")
                  << " suffix=" << (suffix == nullptr ? "null" : "present")
                  << '\n';
        return false;
    }
    if (annotationType == DRW::MTEXT) {
        const auto* mtext = dynamic_cast<const DRW_MText*>(annotation);
        return mtext != nullptr && mtext->height == 2.5
            && mtext->widthscale == 18.0
            && mtext->text == "ASSOCIATED_CALLOUT";
    }
    if (annotationType == DRW::TOLERANCE) {
        const auto* tolerance = dynamic_cast<const DRW_Tolerance*>(annotation);
        return tolerance != nullptr
            && tolerance->text == "ASSOCIATED_TOLERANCE";
    }
    const auto* insert = dynamic_cast<const DRW_Insert*>(annotation);
    return annotationType == DRW::INSERT && insert != nullptr
        && insert->name == "CALLOUT_BLOCK";
}

bool unresolvedLeaderAnnotationPreservesDestination(
    const std::filesystem::path& path, bool binary, int invalidKind = 0) {
    {
        std::ofstream sentinel(path, std::ios::binary | std::ios::trunc);
        sentinel << "UNCHANGED_LEADER_REFERENCE_DESTINATION";
        if (!sentinel.good()) return false;
    }
    dx_data data;
    const std::uint32_t targetHandle = 0x5FFu;
    if (invalidKind == 2 || invalidKind == 3 || invalidKind == 4) {
        auto* annotation = new DRW_MText();
        annotation->handle = targetHandle;
        annotation->text = "COLLISION_CONTROL";
        annotation->style = "STANDARD";
        data.mBlock->ent.push_back(annotation);
    }
    if (invalidKind == 1) {
        auto* wrongKind = new DRW_Line();
        wrongKind->handle = targetHandle;
        wrongKind->basePoint = DRW_Coord(1.0, 2.0, 0.0);
        wrongKind->secPoint = DRW_Coord(3.0, 4.0, 0.0);
        data.mBlock->ent.push_back(wrongKind);
    }
    if (invalidKind == 2) {
        auto* duplicate = new DRW_MText();
        duplicate->handle = targetHandle;
        duplicate->text = "DUPLICATE_TARGET";
        duplicate->style = "STANDARD";
        data.mBlock->ent.push_back(duplicate);
    }
    if (invalidKind == 3) {
        DRW_Layer collision;
        collision.handle = targetHandle;
        collision.name = "COLLISION_LAYER";
        data.layers.push_back(collision);
    }
    if (invalidKind == 4) {
        DRW_RawDxfObject raw;
        raw.name = "LINE";
        raw.handle = targetHandle;
        raw.parentHandle = DRW::DxfModelSpaceBlockRecordHandle;
        raw.m_version = DRW::AC1024;
        raw.groups = {
            {5, std::string("5FF")},
            {330, std::string("1F")},
            {100, std::string("AcDbEntity")},
            {8, std::string("0")},
            {100, std::string("AcDbLine")},
            {10, 10.0}, {20, 20.0}, {30, 0.0},
            {11, 15.0}, {21, 25.0}, {31, 0.0}};
        data.mBlock->rawEntities.push_back({1u, raw});
        data.mBlock->rawEntities.push_back({1u, std::move(raw)});
    }
    auto* leader = new DRW_Leader();
    leader->handle = 0x520u;
    leader->annotHandle = targetHandle;
    leader->flag = 0;
    leader->style = "STANDARD";
    leader->textheight = 2.5;
    leader->textwidth = 18.0;
    leader->vertexlist.push_back(
        std::make_shared<DRW_Coord>(1.0, 2.0, 0.0));
    leader->vertexlist.push_back(
        std::make_shared<DRW_Coord>(8.0, 12.0, 0.0));
    data.mBlock->ent.push_back(leader);

    dx_iface writer;
    const bool exportRejected = !writer.fileExport(
        path.string(), DRW::AC1024, binary, &data, false);
    std::ifstream preserved(path, std::ios::binary);
    const std::string contents{
        std::istreambuf_iterator<char>(preserved),
        std::istreambuf_iterator<char>()};
    return exportRejected
        && contents == "UNCHANGED_LEADER_REFERENCE_DESTINATION";
}

void testLeaderAnnotationReference(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    for (bool binary : {false, true}) {
        for (const auto& target : {
                 std::pair<DRW::ETYPE, std::string>{DRW::MTEXT, "MTEXT"},
                 {DRW::TOLERANCE, "TOLERANCE"},
                 {DRW::INSERT, "INSERT"}}) {
            for (bool annotationFirst : {false, true}) {
                const auto path = std::filesystem::temp_directory_path()
                    / ("libdxfrw-leader-annotation-"
                       + std::to_string(nonce) + "-" + target.second
                       + (binary ? "-bin" : "-asc")
                       + (annotationFirst ? "-backref.dxf" : "-forwardref.dxf"));
                const std::string label =
                    "LEADER group 340 preserves the emitted "
                    + target.second + " identity in either record order";
                t.expect(leaderAnnotationReferenceRoundTrip(
                             path, binary, annotationFirst, target.first,
                             target.second),
                         label.c_str());
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        }
        for (int invalidKind = 0; invalidKind != 5; ++invalidKind) {
            const auto invalidPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-leader-annotation-invalid-"
                   + std::to_string(nonce) + "-"
                   + std::to_string(invalidKind)
                   + (binary ? "-bin.dxf" : "-asc.dxf"));
            t.expect(unresolvedLeaderAnnotationPreservesDestination(
                         invalidPath, binary, invalidKind),
                     "missing, wrong-kind, duplicate, cross-family, or raw-entity-collision LEADER target refuses without replacing destination");
            std::error_code error;
            std::filesystem::remove(invalidPath, error);
        }
    }
}

void testLeaderAdvisoryCounts(TestContext& t) {
    for (const std::string& body : {
            std::string("76\nnot-an-integer\n10\n1\n20\n2\n"),
            std::string("76\n2147483648\n10\n1\n20\n2\n"),
            std::string("76\n0\n10\nnan\n20\n2\n")}) {
        std::string contents = "0\nSECTION\n2\nENTITIES\n0\nLEADER\n8\n0\n3\nSTANDARD\n"
            + body + "0\nENDSEC\n0\nEOF\n";
        dx_data invalid; FixtureInterface capture; capture.attach(&invalid); dxfRW reader("");
        t.expect(!reader.readAscii(&capture, false, contents) && invalid.mBlock->ent.empty(),
                 "advisory LEADER count preserves lexical/width and finite-coordinate rejection");
    }
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    for (bool binary : {false, true}) {
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-leader-count-" + std::to_string(nonce) + (binary ? "-bin.dxf" : "-asc.dxf"));
        const auto output = path.parent_path() / (path.stem().string() + "-out.dxf");
        t.expect(generateLeaderAdvisoryCounts(path, binary), "generate literal advisory LEADER counts");
        for (bool applyExt : {false, true}) {
            dx_data data; FixtureInterface capture; capture.attach(&data);
            const std::string filename = path.string(); dxfRW reader(filename.c_str());
            t.expect(reader.read(&capture, applyExt) && leaderAdvisoryCountsMatch(data, false),
                     "exact/stale/absent LEADER counts retain actual geometry under both extrusion modes");
        }
        auto data = std::make_unique<dx_data>(); dx_iface reader, writer;
        t.expect(reader.fileImport(path.string(), data.get(), false), "advisory LEADER source imports");
        for (int pass = 0; pass != 2; ++pass) {
            t.expect(writer.fileExport(output.string(), DRW::AC1024, binary, data.get(), false)
                         && verifyLeaderAdvisoryCounts(output) && literalLeaderCountsMatch(output, binary),
                     "LEADER writes canonical actual counts while retaining tested fields through repeat conversion");
            if (pass == 0) t.expect(leaderAdvisoryCountsMatch(*data, false), "canonical output does not overwrite caller declared counts");
            auto reopened = std::make_unique<dx_data>();
            t.expect(reader.fileImport(output.string(), reopened.get(), false), "canonical LEADER output reopens");
            data = std::move(reopened);
        }
        for (int count : {4999, 5000, 5001}) {
            t.expect(generateLeaderAdvisoryCounts(path, binary, count), "generate actual LEADER payload limit control");
            dx_data limited; FixtureInterface capture; capture.attach(&limited);
            const std::string filename = path.string(); dxfRW reused(filename.c_str());
            const bool imported = reused.read(&capture, false);
            if (count > 5000) {
                t.expect(!imported && reused.getError() == DRW::BAD_CODE_PARSED && limited.mBlock->ent.empty(),
                         "over-limit actual LEADER payload rejects before parent or following LINE callback");
            } else {
                const auto* leader = limited.mBlock->ent.empty() ? nullptr
                    : dynamic_cast<const DRW_Leader*>(limited.mBlock->ent.front());
                t.expect(imported && limited.mBlock->ent.size() == 2u && leader
                             && leader->vertnum == 0 && leader->vertexlist.size() == static_cast<std::size_t>(count),
                         "actual LEADER limit-minus-one/limit ignores stale declared count");
            }
            dx_data complete; capture.attach(&complete);
            t.expect(generateLeaderAdvisoryCounts(path, binary) && reused.read(&capture, false)
                         && leaderAdvisoryCountsMatch(complete, false),
                     "same reader accepts complete advisory LEADER controls after limit read/failure");
        }
        std::error_code error;
        std::filesystem::remove(path, error); std::filesystem::remove(output, error);
    }
}

void testLeaderPointComponentOrder(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now()
        .time_since_epoch().count();
    const std::array<DRW_Coord, 3> expectedPoints{{
        DRW_Coord(1.25, 2.5, 3.75),
        DRW_Coord(4.5, 5.75, 6.125),
        DRW_Coord(7.25, 8.5, 9.75)}};
    for (const bool binary : {false, true}) {
        const std::string format = binary ? "binary" : "ASCII";
        const std::string suffix = binary ? "-binary" : "-ascii";
        const std::filesystem::path sourcePath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-leader-order-" + std::to_string(nonce)
               + suffix + "-source.dxf");
        const std::filesystem::path reorderedPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-leader-order-" + std::to_string(nonce)
               + suffix + "-reordered.dxf");
        const std::filesystem::path malformedPath =
            std::filesystem::temp_directory_path()
            / ("libdxfrw-leader-order-" + std::to_string(nonce)
               + suffix + "-overcount.dxf");
        std::error_code error;
        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(reorderedPath, error);
        std::filesystem::remove(malformedPath, error);

        dx_data source;
        auto leader = std::make_unique<DRW_Leader>();
        leader->style = "STANDARD";
        for (const DRW_Coord& point : expectedPoints)
            leader->vertexlist.push_back(std::make_shared<DRW_Coord>(point));
        source.mBlock->ent.push_back(leader.release());
        auto* following = new DRW_Line;
        following->basePoint = {21.0, 22.0, 23.0};
        following->secPoint = {24.0, 25.0, 26.0};
        source.mBlock->ent.push_back(following);

        dx_iface writer;
        const bool exported = writer.fileExport(
            sourcePath.string(), DRW::AC1027, binary, &source, false);
        t.expect(exported, (format + " generated LEADER source exports")
                              .c_str());
        const bool reordered = exported && reorderFirstLeaderCoordinateGroups(
            sourcePath, reorderedPath, binary, expectedPoints.size());
        t.expect(reordered,
                 (format + " LEADER coordinate components can be permuted")
                     .c_str());

        dx_data decoded;
        dx_iface reader;
        const bool imported = reordered
            && reader.fileImport(reorderedPath.string(), &decoded, false);
        const DRW_Leader* decodedLeader = imported && decoded.mBlock != nullptr
                && !decoded.mBlock->ent.empty()
            ? dynamic_cast<const DRW_Leader*>(decoded.mBlock->ent.front())
            : nullptr;
        const DRW_Line* decodedLine = imported && decoded.mBlock != nullptr
                && decoded.mBlock->ent.size() == 2u
            ? dynamic_cast<const DRW_Line*>(decoded.mBlock->ent.back())
            : nullptr;
        bool pointsMatch = decodedLeader != nullptr
            && decodedLeader->vertexlist.size() == expectedPoints.size();
        for (std::size_t index = 0; pointsMatch
             && index < expectedPoints.size(); ++index) {
            const auto& actual = decodedLeader->vertexlist[index];
            pointsMatch = actual != nullptr
                && actual->x == expectedPoints[index].x
                && actual->y == expectedPoints[index].y
                && actual->z == expectedPoints[index].z;
        }
        t.expect(imported && pointsMatch,
                 (format + " LEADER preserves exact ordinal 3D vertices")
                     .c_str());
        t.expect(decodedLine != nullptr
                     && decodedLine->basePoint.x == 21.0
                     && decodedLine->secPoint.z == 26.0,
                 (format + " LEADER permutation preserves following LINE")
                     .c_str());

        struct LeaderCallbackProbe final : dx_iface {
            std::size_t callbacks {0};
            void addLeader(const DRW_Leader*) override { ++callbacks; }
        };
        const bool malformedWritten = exported
            && duplicateFirstLeaderCoordinateGroup(
                sourcePath, malformedPath, binary, 20);
        dx_data malformedData;
        LeaderCallbackProbe malformedReader;
        const bool malformedImported = malformedWritten
            && malformedReader.fileImport(malformedPath.string(),
                                          &malformedData, false);
        t.expect(malformedWritten && !malformedImported
                     && malformedReader.callbacks == 0u,
                 (format + " LEADER excess repeated Y is rejected before callback publication")
                     .c_str());

        std::filesystem::remove(sourcePath, error);
        std::filesystem::remove(reorderedPath, error);
        std::filesystem::remove(malformedPath, error);
    }
}

void testLeaderDxfAllocationFailure(TestContext& t) {
    struct LeaderParseProbe final : DRW_Leader {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
    };
    const auto parseRecord = [](LeaderParseProbe& leader, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return leader.parse(code, reader);
    };

    for (long allocationFailure = 0; allocationFailure < 3;
         ++allocationFailure) {
        LeaderParseProbe leader;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(
            leader, 10, "1.25", allocationFailure);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = leader.vertexlist.empty();
        const bool retried = parseRecord(leader, 10, "1.25")
            && parseRecord(leader, 20, "2.5")
            && leader.vertexlist.size() == 1u
            && leader.vertexlist.front()
            && leader.vertexlist.front()->x == 1.25
            && leader.vertexlist.front()->y == 2.5;
        t.expect(rejected && failedOnce && rolledBack && retried,
                 "LEADER point allocation failure preserves the field ordinal and retries cleanly");
    }
}

void testSplineDxfAllocationFailure(TestContext& t) {
    struct SplineParseProbe final : DRW_Spline {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
    };
    const auto parseRecord = [](SplineParseProbe& spline, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return spline.parse(code, reader);
    };

    for (long allocationFailure = 0; allocationFailure < 3;
         ++allocationFailure) {
        SplineParseProbe spline;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(
            spline, 10, "1.25", allocationFailure);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = spline.controllist.empty();
        const bool xRetried = parseRecord(spline, 10, "1.25");
        const bool yRetried = parseRecord(spline, 20, "2.5");
        const bool retried = xRetried && yRetried
            && spline.controllist.size() == 1u
            && spline.controllist.front()
            && spline.controllist.front()->x == 1.25
            && spline.controllist.front()->y == 2.5;
        t.expect(rejected && failedOnce && rolledBack && retried,
                 "SPLINE control-point allocation failure preserves its component cursor for retry");
    }

    for (const int code : {40, 41}) {
        SplineParseProbe spline;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(spline, code, "0.75", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = code == 40 ? spline.knotslist.empty()
                                            : spline.weightlist.empty();
        const bool retried = parseRecord(spline, code, "0.75")
            && (code == 40 ? spline.knotslist == std::vector<double>{0.75}
                           : spline.weightlist == std::vector<double>{0.75});
        t.expect(rejected && failedOnce && rolledBack && retried,
                 "SPLINE scalar-list allocation failure returns false and retries the same group");
    }
}

void testMLeaderColumnSizeAllocationFailure(TestContext& t) {
    struct MLeaderParseProbe final : DRW_MLeader {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
    };
    const auto parseRecord = [](MLeaderParseProbe& leader, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return leader.parse(code, reader);
    };

    MLeaderParseProbe leader;
    const bool opened = parseRecord(leader, 300, "CONTEXT_DATA{")
        && parseRecord(leader, 290, "1");
    const std::size_t failuresBefore = materialFailedAllocations;
    const bool rejected = !parseRecord(leader, 144, "1.25", 0);
    const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
    const bool rolledBack = leader.context.columnSizes.empty()
        && !leader.isDxfContextClosed();
    const bool retried = parseRecord(leader, 144, "1.25")
        && parseRecord(leader, 144, "2.5")
        && leader.context.columnSizes == std::vector<double>{1.25, 2.5}
        && parseRecord(leader, 301, "}")
        && leader.isDxfContextClosed();
    t.expect(opened && rejected && failedOnce && rolledBack && retried,
             "MLEADER column-size allocation failure leaves CONTEXT_DATA retryable");
}

void testMLeaderArrowHeadAllocationFailure(TestContext& t) {
    struct MLeaderParseProbe final : DRW_MLeader {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
    };
    const auto parseRecord = [](MLeaderParseProbe& leader, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return leader.parse(code, reader);
    };

    MLeaderParseProbe leader;
    const std::size_t failuresBefore = materialFailedAllocations;
    const bool rejected = !parseRecord(leader, 94, "7", 0);
    const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
    const bool rolledBack = leader.arrowHeads.empty();
    const bool retried = parseRecord(leader, 94, "7")
        && leader.arrowHeads.size() == 1u
        && leader.arrowHeads.front().hasDxfIndex
        && leader.arrowHeads.front().dxfIndex == 7
        && parseRecord(leader, 345, "A10A")
        && leader.arrowHeads.front().handle.ref == 0xA10Au;
    t.expect(rejected && failedOnce && rolledBack && retried,
             "MLEADER arrowhead allocation failure leaves group 94 retryable");
}

void testMLeaderBlockLabelAllocationFailure(TestContext& t) {
    struct MLeaderParseProbe final : DRW_MLeader {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
    };
    const auto parseRecord = [](MLeaderParseProbe& leader, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return leader.parse(code, reader);
    };

    for (long allocationFailure = 0; allocationFailure < 2;
         ++allocationFailure) {
        MLeaderParseProbe leader;
        const bool subclass = parseRecord(leader, 100, "AcDbMLeader");
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(
            leader, 330, "A10B", allocationFailure);
        const bool failedOnce = materialFailedAllocations
            == failuresBefore + 1u;
        const bool rolledBack = leader.blockLabels.empty();
        const bool retried = parseRecord(leader, 330, "A10B")
            && parseRecord(leader, 302, "block label")
            && leader.blockLabels.size() == 1u
            && leader.blockLabels.front().attDefHandle.ref == 0xA10Bu
            && leader.blockLabels.front().labelText == "block label";
        t.expect(subclass && rejected && failedOnce && rolledBack && retried,
                 "MLEADER block-label paired allocations roll back and retry");
    }
}

void testMLeaderNestedAllocationFailure(TestContext& t) {
    struct MLeaderParseProbe final : DRW_MLeader {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
    };
    const auto parseRecord = [](MLeaderParseProbe& leader, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return leader.parse(code, reader);
    };
    const auto openContext = [&parseRecord](MLeaderParseProbe& leader) {
        return parseRecord(leader, 300, "CONTEXT_DATA{");
    };
    const auto openRoot = [&parseRecord](MLeaderParseProbe& leader) {
        return parseRecord(leader, 302, "LEADER{");
    };
    const auto openLine = [&parseRecord](MLeaderParseProbe& leader) {
        return parseRecord(leader, 304, "LEADER_LINE{");
    };
    const auto closeRootAndContext = [&parseRecord](MLeaderParseProbe& leader) {
        return parseRecord(leader, 303, "}")
            && parseRecord(leader, 301, "}")
            && leader.isDxfContextClosed();
    };

    {
        MLeaderParseProbe leader;
        const bool opened = openContext(leader);
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(leader, 302, "LEADER{", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = leader.context.roots.empty();
        const bool retried = openRoot(leader)
            && closeRootAndContext(leader);
        t.expect(opened && rejected && failedOnce && rolledBack && retried,
                 "MLEADER root allocation failure preserves CONTEXT_DATA for retry");
    }
    {
        MLeaderParseProbe leader;
        const bool opened = openContext(leader) && openRoot(leader);
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(
            leader, 304, "LEADER_LINE{", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = leader.context.roots.size() == 1u
            && leader.context.roots.front().leaderLines.empty();
        const bool retried = openLine(leader)
            && parseRecord(leader, 305, "}")
            && closeRootAndContext(leader);
        t.expect(opened && rejected && failedOnce && rolledBack && retried,
                 "MLEADER line allocation failure preserves LEADER for retry");
    }
    {
        MLeaderParseProbe leader;
        const bool opened = openContext(leader) && openRoot(leader)
            && openLine(leader);
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(leader, 10, "1.25", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = leader.context.roots.size() == 1u
            && leader.context.roots.front().leaderLines.size() == 1u
            && leader.context.roots.front()
                .leaderLines.front().points.empty();
        const bool retried = parseRecord(leader, 10, "1.25")
            && parseRecord(leader, 20, "2.5")
            && parseRecord(leader, 30, "3.75")
            && parseRecord(leader, 305, "}")
            && closeRootAndContext(leader)
            && leader.context.roots.front().leaderLines.front().points.size() == 1u
            && leader.context.roots.front().leaderLines.front().points.front().x == 1.25
            && leader.context.roots.front().leaderLines.front().points.front().y == 2.5
            && leader.context.roots.front().leaderLines.front().points.front().z == 3.75;
        t.expect(opened && rejected && failedOnce && rolledBack && retried,
                 "MLEADER vertex allocation failure preserves component retry state");
    }
    {
        MLeaderParseProbe leader;
        const bool opened = openContext(leader) && openRoot(leader)
            && openLine(leader) && parseRecord(leader, 10, "1.0");
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(leader, 11, "3.5", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = leader.context.roots.size() == 1u
            && leader.context.roots.front().leaderLines.size() == 1u
            && leader.context.roots.front()
                .leaderLines.front().breaks.empty();
        const bool retried = parseRecord(leader, 11, "3.5")
            && parseRecord(leader, 21, "4.5")
            && parseRecord(leader, 305, "}")
            && closeRootAndContext(leader)
            && leader.context.roots.front().leaderLines.front().breaks.size() == 1u
            && leader.context.roots.front().leaderLines.front().breaks.front()
                   .first.x == 3.5
            && leader.context.roots.front().leaderLines.front().breaks.front()
                   .first.y == 4.5;
        t.expect(opened && rejected && failedOnce && rolledBack && retried,
                 "MLEADER line-break allocation failure preserves retry state");
    }
    {
        MLeaderParseProbe leader;
        const bool opened = openContext(leader) && openRoot(leader);
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(leader, 12, "5.5", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = leader.context.roots.size() == 1u
            && leader.context.roots.front().breaks.empty();
        const bool retried = parseRecord(leader, 12, "5.5")
            && parseRecord(leader, 22, "6.5")
            && closeRootAndContext(leader)
            && leader.context.roots.front().breaks.size() == 1u
            && leader.context.roots.front().breaks.front().first.x == 5.5
            && leader.context.roots.front().breaks.front().first.y == 6.5;
        t.expect(opened && rejected && failedOnce && rolledBack && retried,
                 "MLEADER root-break allocation failure preserves retry state");
    }
}

void testHatchSplineDxfAllocationFailure(TestContext& t) {
    struct HatchParseProbe final : DRW_Hatch {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
    };
    const auto parseRecord = [](HatchParseProbe& hatch, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return hatch.parse(code, reader);
    };
    const auto beginSplineEdge = [&parseRecord](HatchParseProbe& hatch) {
        return parseRecord(hatch, 92, "0")
            && parseRecord(hatch, 72, "4")
            && !hatch.looplist.empty()
            && !hatch.looplist.front()->objlist.empty()
            && dynamic_cast<DRW_Spline*>(
                hatch.looplist.front()->objlist.front().get()) != nullptr;
    };
    const auto getSpline = [](HatchParseProbe& hatch) {
        return !hatch.looplist.empty() && !hatch.looplist.front()->objlist.empty()
            ? dynamic_cast<DRW_Spline*>(
                hatch.looplist.front()->objlist.front().get())
            : nullptr;
    };

    for (const int code : {95, 96, 97}) {
        HatchParseProbe hatch;
        const bool setup = beginSplineEdge(hatch);
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(hatch, code, "1", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        DRW_Spline* spline = getSpline(hatch);
        const bool retry = parseRecord(hatch, code, "1");
        const bool countCommitted = spline != nullptr
            && (code == 95 ? spline->nknots == 1
                : code == 96 ? spline->ncontrol == 1 : spline->nfit == 1);
        t.expect(setup && rejected && failedOnce && retry && countCommitted,
                 "HATCH spline array-count allocation failure leaves the count uncommitted for retry");
    }

    for (const int code : {40, 42}) {
        HatchParseProbe hatch;
        const bool setup = beginSplineEdge(hatch);
        DRW_Spline* spline = getSpline(hatch);
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(hatch, code, "0.75", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = spline != nullptr
            && (code == 40 ? spline->knotslist.empty()
                           : spline->weightlist.empty());
        const bool retried = parseRecord(hatch, code, "0.75")
            && spline != nullptr
            && (code == 40 ? spline->knotslist == std::vector<double>{0.75}
                           : spline->weightlist == std::vector<double>{0.75});
        t.expect(setup && rejected && failedOnce && rolledBack && retried,
                 "HATCH spline knot/weight allocation failure preserves the same group for retry");
    }

    {
        HatchParseProbe hatch;
        const bool setup = beginSplineEdge(hatch)
            && parseRecord(hatch, 94, "1")
            && parseRecord(hatch, 95, "4")
            && parseRecord(hatch, 40, "0")
            && parseRecord(hatch, 40, "0")
            && parseRecord(hatch, 40, "1")
            && parseRecord(hatch, 40, "1")
            && parseRecord(hatch, 96, "2")
            && parseRecord(hatch, 10, "0")
            && parseRecord(hatch, 20, "0")
            && parseRecord(hatch, 10, "1")
            && parseRecord(hatch, 20, "0")
            && parseRecord(hatch, 97, "0");
        const auto loop = setup ? hatch.looplist.front()
                                : std::shared_ptr<DRW_HatchLoop>{};
        DRW_Spline* spline = getSpline(hatch);
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(hatch, 97, "1", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = loop && loop->m_boundaryHandles.empty()
            && spline != nullptr;
        const bool retried = parseRecord(hatch, 97, "1")
            && parseRecord(hatch, 330, "A")
            && loop && loop->m_boundaryHandles
                == std::vector<std::uint32_t>{0xAu};
        t.expect(setup && rejected && failedOnce && rolledBack && retried,
                 "HATCH spline boundary-handle reserve failure preserves the active spline and retries");
    }

    for (const int componentCode : {10, 11}) {
        for (long allocationFailure = 0; allocationFailure < 2;
             ++allocationFailure) {
            HatchParseProbe hatch;
            const bool setup = beginSplineEdge(hatch);
            DRW_Spline* spline = getSpline(hatch);
            if (!setup || spline == nullptr) {
                t.expect(false,
                         "HATCH spline point allocation control is initialized");
                continue;
            }
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool rejected = !parseRecord(
                hatch, componentCode, "1.25", allocationFailure);
            const bool failedOnce = materialFailedAllocations
                == failuresBefore + 1u;
            const auto& points = componentCode == 10
                ? spline->controllist : spline->fitlist;
            const bool rolledBack = points.empty();
            const int yCode = componentCode == 10 ? 20 : 21;
            const bool retry = parseRecord(hatch, componentCode, "1.25")
                && parseRecord(hatch, yCode, "2.5")
                && points.size() == 1u && points.front()
                && points.front()->x == 1.25
                && points.front()->y == 2.5;
            t.expect(setup && spline != nullptr && rejected && failedOnce
                         && rolledBack && retry,
                     "HATCH spline point allocation failure preserves its per-component ordinal for retry");
        }
    }
}

void testHatchDxfAllocationFailure(TestContext& t) {
    struct HatchParseProbe final : DRW_Hatch {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
    };
    const auto parseRecord = [](HatchParseProbe& hatch, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return hatch.parse(code, reader);
    };

    {
        HatchParseProbe hatch;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(hatch, 91, "1", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool retried = parseRecord(hatch, 91, "1");
        t.expect(rejected && failedOnce && retried && hatch.loopsnum == 1,
                 "HATCH loop-count reserve failure leaves count state retryable");
    }

    {
        HatchParseProbe hatch;
        const bool setup = parseRecord(hatch, 78, "1")
            && parseRecord(hatch, 53, "0");
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(hatch, 79, "1", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool retried = parseRecord(hatch, 79, "1")
            && parseRecord(hatch, 49, "0.5")
            && hatch.patternLines.size() == 1u
            && hatch.patternLines.front().dashList == std::vector<double>{0.5};
        t.expect(setup && rejected && failedOnce && retried,
                 "HATCH pattern dash-count reserve failure preserves same-group retry");
    }

    {
        HatchParseProbe hatch;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(hatch, 453, "2", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool retried = parseRecord(hatch, 453, "2")
            && parseRecord(hatch, 463, "0")
            && parseRecord(hatch, 463, "1")
            && hatch.gradColors.size() == 2u
            && hatch.gradColors[0].value == 0.0
            && hatch.gradColors[1].value == 1.0;
        t.expect(rejected && failedOnce && retried,
                 "HATCH gradient-stop count reserve failure preserves same-group retry");
    }

    {
        HatchParseProbe hatch;
        const bool setup = parseRecord(hatch, 53, "0");
        const bool rejected = !parseRecord(hatch, 78, "0");
        const bool retried = parseRecord(hatch, 78, "1");
        t.expect(setup && rejected && retried && hatch.deflines == 1,
                 "HATCH invalid pattern-line count does not commit state before retry");
    }

    {
        HatchParseProbe hatch;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(hatch, 98, "1", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool retried = parseRecord(hatch, 98, "1")
            && parseRecord(hatch, 10, "3.25")
            && parseRecord(hatch, 20, "4.5")
            && hatch.seedPoints.size() == 1u
            && hatch.seedPoints.front().x == 3.25
            && hatch.seedPoints.front().y == 4.5;
        t.expect(rejected && failedOnce && retried,
                 "HATCH seed-point count allocation failure preserves the count and coordinates for retry");
    }

    {
        HatchParseProbe hatch;
        const bool setup = parseRecord(hatch, 92, "2");
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(hatch, 93, "1", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool retried = parseRecord(hatch, 93, "1")
            && parseRecord(hatch, 10, "1.25")
            && parseRecord(hatch, 20, "2.5")
            && !hatch.looplist.empty()
            && hatch.looplist.front()->objlist.size() == 1u
            && dynamic_cast<const DRW_LWPolyline*>(
                hatch.looplist.front()->objlist.front().get()) != nullptr
            && dynamic_cast<const DRW_LWPolyline*>(
                hatch.looplist.front()->objlist.front().get())->vertlist.size() == 1u;
        t.expect(setup && rejected && failedOnce && retried,
                 "HATCH polyline vertex-count reserve failure preserves count and retries");
    }

    {
        HatchParseProbe hatch;
        const bool setup = parseRecord(hatch, 92, "0");
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(hatch, 93, "1", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool retried = parseRecord(hatch, 93, "1");
        t.expect(setup && rejected && failedOnce && retried,
                 "HATCH edge-count reserve failure does not commit the count or edge state");
    }

    for (long allocationFailure = 0; allocationFailure < 4;
         ++allocationFailure) {
        HatchParseProbe hatch;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(
            hatch, 92, "2", allocationFailure);
        const bool failedOnce = materialFailedAllocations
            == failuresBefore + 1u;
        const bool rolledBack = hatch.looplist.empty();
        const bool retried = parseRecord(hatch, 92, "2")
            && hatch.looplist.size() == 1u
            && hatch.looplist.front()->objlist.size() == 1u
            && dynamic_cast<const DRW_LWPolyline*>(
                hatch.looplist.front()->objlist.front().get()) != nullptr;
        t.expect(rejected && failedOnce && rolledBack && retried,
                 "HATCH boundary-loop construction rolls back every allocation failure and retries");
    }

    for (int edgeType = 1; edgeType <= 4; ++edgeType) {
        for (long allocationFailure = 0; allocationFailure < 2;
             ++allocationFailure) {
            HatchParseProbe hatch;
            const bool setup = parseRecord(hatch, 92, "0")
                && !hatch.looplist.empty();
            const auto loop = setup ? hatch.looplist.front()
                                    : std::shared_ptr<DRW_HatchLoop>{};
            const std::size_t failuresBefore = materialFailedAllocations;
            const bool rejected = !parseRecord(
                hatch, 72, std::to_string(edgeType), allocationFailure);
            const bool failedOnce = materialFailedAllocations
                == failuresBefore + 1u;
            const bool rolledBack = loop && loop->objlist.empty();
            const bool retried = parseRecord(
                hatch, 72, std::to_string(edgeType))
                && loop && loop->objlist.size() == 1u;
            const DRW_Entity* edge = retried
                ? loop->objlist.front().get() : nullptr;
            const bool correctType = edgeType == 1
                ? dynamic_cast<const DRW_Line*>(edge) != nullptr
                : edgeType == 2
                    ? dynamic_cast<const DRW_Arc*>(edge) != nullptr
                    : edgeType == 3
                        ? dynamic_cast<const DRW_Ellipse*>(edge) != nullptr
                        : dynamic_cast<const DRW_Spline*>(edge) != nullptr;
            t.expect(setup && rejected && failedOnce && rolledBack
                         && retried && correctType,
                     "HATCH boundary-edge construction rolls back and retries for every edge type");
        }
    }

    for (long allocationFailure = 0; allocationFailure < 2;
         ++allocationFailure) {
        HatchParseProbe hatch;
        const bool setup = parseRecord(hatch, 92, "2")
            && !hatch.looplist.empty()
            && hatch.looplist.front()->objlist.size() == 1u;
        const auto polyline = setup
            ? std::dynamic_pointer_cast<DRW_LWPolyline>(
                hatch.looplist.front()->objlist.front())
            : std::shared_ptr<DRW_LWPolyline>{};
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(
            hatch, 10, "1.25", allocationFailure);
        const bool failedOnce = materialFailedAllocations
            == failuresBefore + 1u;
        const bool rolledBack = polyline && polyline->vertlist.empty();
        const bool retried = parseRecord(hatch, 10, "1.25")
            && parseRecord(hatch, 20, "2.5")
            && polyline && polyline->vertlist.size() == 1u
            && polyline->vertlist.front()->x == 1.25
            && polyline->vertlist.front()->y == 2.5;
        t.expect(setup && rejected && failedOnce && rolledBack && retried,
                 "HATCH polyline point allocation failure leaves group-10 cursor unchanged for retry");
    }

    {
        HatchParseProbe hatch;
        const std::size_t failuresBefore = materialFailedAllocations;
        const bool rejected = !parseRecord(hatch, 463, "0.5", 0);
        const bool failedOnce = materialFailedAllocations == failuresBefore + 1u;
        const bool rolledBack = hatch.gradColors.empty();
        const bool retried = parseRecord(hatch, 463, "0.5")
            && hatch.gradColors.size() == 1u
            && hatch.gradColors.front().value == 0.5;
        if (!(rejected && failedOnce && rolledBack && retried))
            std::cerr << "HATCH gradient-stop diagnostic rejected=" << rejected
                      << " failedOnce=" << failedOnce << " rolledBack="
                      << rolledBack << " retried=" << retried
                      << " failedAllocations="
                      << materialFailedAllocations - failuresBefore << '\n';
        t.expect(rejected && failedOnce && rolledBack && retried,
                 "HATCH gradient-stop allocation failure preserves the same group for retry");
    }
}

void testMeshDxfAllocationFailure(TestContext& t) {
    struct MeshParseProbe final : DRW_Mesh {
        bool parse(int code, const std::unique_ptr<dxfReader>& reader) {
            return parseCode(code, reader);
        }
    };
    const auto parseRecord = [](MeshParseProbe& mesh, int expectedCode,
                                std::string_view value,
                                long allocationFailure = -1) {
        const std::string record = std::to_string(expectedCode) + "\n"
            + std::string(value) + "\n";
        std::istringstream input(record);
        std::unique_ptr<dxfReader> reader(new dxfReaderAscii(&input));
        int code = 0;
        if (!reader->readRec(&code) || code != expectedCode)
            return false;
        MaterialAllocationFailure failure(allocationFailure);
        return mesh.parse(code, reader);
    };
    const auto parseTwoVertexFacePhase = [&](MeshParseProbe& mesh) {
        return parseRecord(mesh, 100, "AcDbSubDMesh")
            && parseRecord(mesh, 92, "2")
            && parseRecord(mesh, 10, "0")
            && parseRecord(mesh, 20, "0")
            && parseRecord(mesh, 30, "0")
            && parseRecord(mesh, 10, "1")
            && parseRecord(mesh, 20, "0")
            && parseRecord(mesh, 30, "0")
            && parseRecord(mesh, 93, "0");
    };

    MeshParseProbe mesh;
    const bool subclass = parseRecord(mesh, 100, "AcDbSubDMesh");
    const std::size_t vertexFailuresBefore = materialFailedAllocations;
    const bool vertexRejected = !parseRecord(mesh, 92, "3", 0);
    const bool vertexFailedOnce = materialFailedAllocations
        == vertexFailuresBefore + 1u;
    const bool vertexUnchanged = mesh.vertices.empty();
    bool vertexRetry = parseRecord(mesh, 92, "3");
    const std::array<std::array<const char*, 3>, 3> points{{
        {{"0", "0", "0"}}, {{"1", "0", "0"}}, {{"0", "1", "0"}}
    }};
    for (const auto& point : points) {
        vertexRetry = vertexRetry && parseRecord(mesh, 10, point[0])
            && parseRecord(mesh, 20, point[1])
            && parseRecord(mesh, 30, point[2]);
    }

    const std::size_t faceCountFailuresBefore = materialFailedAllocations;
    const bool faceCountRejected = !parseRecord(mesh, 93, "4", 0);
    const bool faceCountFailedOnce = materialFailedAllocations
        == faceCountFailuresBefore + 1u;
    const bool faceCountUnchanged = mesh.faces.empty();
    const bool faceCountRetry = parseRecord(mesh, 93, "4");

    const std::size_t faceFailuresBefore = materialFailedAllocations;
    const bool faceRejected = !parseRecord(mesh, 90, "3", 0);
    const bool faceFailedOnce = materialFailedAllocations
        == faceFailuresBefore + 1u;
    const bool faceRolledBack = mesh.faces.empty();
    const bool faceRetry = parseRecord(mesh, 90, "3")
        && parseRecord(mesh, 90, "0")
        && parseRecord(mesh, 90, "1")
        && parseRecord(mesh, 90, "2");
    const bool faceReadback = mesh.faces.size() == 1u
        && mesh.faces.front() == std::vector<std::int32_t>{0, 1, 2};

    t.expect(subclass && vertexRejected && vertexFailedOnce && vertexUnchanged
                 && vertexRetry && faceCountRejected && faceCountFailedOnce
                 && faceCountUnchanged && faceCountRetry && faceRejected
                 && faceFailedOnce && faceRolledBack && faceRetry && faceReadback,
             "MESH face-list reservations and face construction roll back and retry after allocation failure");

    MeshParseProbe edgeCountMesh;
    const bool edgeBaseline = parseTwoVertexFacePhase(edgeCountMesh);
    const std::size_t edgeFailuresBefore = materialFailedAllocations;
    const bool edgeCountRejected = !parseRecord(edgeCountMesh, 94, "1", 0);
    const bool edgeFailedOnce = materialFailedAllocations
        == edgeFailuresBefore + 1u;
    const bool edgeStateUnchanged = !parseRecord(edgeCountMesh, 90, "0")
        && edgeCountMesh.edges.empty();
    const bool edgeRetry = parseRecord(edgeCountMesh, 94, "1")
        && parseRecord(edgeCountMesh, 90, "0")
        && parseRecord(edgeCountMesh, 90, "1")
        && edgeCountMesh.edges
            == std::vector<std::pair<std::int32_t, std::int32_t>>{{0, 1}};
    t.expect(edgeBaseline && edgeCountRejected && edgeFailedOnce
                 && edgeStateUnchanged && edgeRetry,
             "MESH edge-count allocation failure leaves parser phase unchanged and retries cleanly");

    MeshParseProbe creaseCountMesh;
    const bool creaseBaseline = parseTwoVertexFacePhase(creaseCountMesh)
        && parseRecord(creaseCountMesh, 94, "1")
        && parseRecord(creaseCountMesh, 90, "0")
        && parseRecord(creaseCountMesh, 90, "1");
    const std::size_t creaseFailuresBefore = materialFailedAllocations;
    const bool creaseCountRejected = !parseRecord(creaseCountMesh, 95, "1", 0);
    const bool creaseFailedOnce = materialFailedAllocations
        == creaseFailuresBefore + 1u;
    const bool creaseStateUnchanged = !parseRecord(creaseCountMesh, 140, "0.5")
        && creaseCountMesh.creases.empty();
    const bool creaseRetry = parseRecord(creaseCountMesh, 95, "1")
        && parseRecord(creaseCountMesh, 140, "0.5")
        && creaseCountMesh.creases == std::vector<double>{0.5};
    t.expect(creaseBaseline && creaseCountRejected && creaseFailedOnce
                 && creaseStateUnchanged && creaseRetry,
             "MESH crease-count allocation failure leaves parser phase unchanged and retries cleanly");

    MeshParseProbe overrideCountMesh;
    const bool overrideBaseline = parseTwoVertexFacePhase(overrideCountMesh)
        && parseRecord(overrideCountMesh, 94, "0")
        && parseRecord(overrideCountMesh, 95, "0");
    const std::size_t overrideFailuresBefore = materialFailedAllocations;
    const bool overrideCountRejected = !parseRecord(
        overrideCountMesh, 90, "1", 0);
    const bool overrideFailedOnce = materialFailedAllocations
        == overrideFailuresBefore + 1u;
    const bool overrideStateUnchanged = overrideCountMesh.propertyOverrides.empty();
    const bool overrideCountRetry = parseRecord(overrideCountMesh, 90, "1");
    const std::size_t overrideAppendFailuresBefore = materialFailedAllocations;
    const bool overrideAppendWithoutAllocation = parseRecord(
        overrideCountMesh, 91, "5", 0);
    const bool overrideAppendDidNotAllocate = materialFailedAllocations
        == overrideAppendFailuresBefore;
    const bool overridePropertiesRetry = parseRecord(overrideCountMesh, 92, "1")
        && parseRecord(overrideCountMesh, 90, "2")
        && overrideCountMesh.propertyOverrides.size() == 1u
        && overrideCountMesh.propertyOverrides.front().subEntityMarker == 5
        && overrideCountMesh.propertyOverrides.front().propertyTypes
            == std::vector<std::int32_t>{2};
    t.expect(overrideBaseline && overrideCountRejected && overrideFailedOnce
                 && overrideStateUnchanged && overrideCountRetry
                 && overrideAppendWithoutAllocation
                 && overrideAppendDidNotAllocate && overridePropertiesRetry,
             "MESH property-override count reserves before state publication and supports allocation-free append/retry");
}
}
