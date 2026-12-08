#line 4954 "tests/hardening_tests.cpp"
namespace {
std::string generatedLTypeBudgetWire(bool binary, bool fullDrawing,
                                    bool resetSegments = false,
                                    int segmentTextFlags = 2,
                                    const std::string& versionName = "AC1027") {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };

    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, versionName)
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "TABLES") && text(0, "TABLE")
            && text(2, "LTYPE") && integer(70, 2)
            && text(0, "LTYPE");
    }
    const std::string longText(256u, 'X');
    ok = ok && text(5, "21")
        && text(100, "AcDbSymbolTableRecord")
        && text(100, "AcDbLinetypeTableRecord")
        && text(2, "DASHED") && text(3, "old")
        && text(3, "current linetype description")
        && integer(70, 0) && integer(72, 65) && integer(73, 2)
        && real(40, 1.0) && real(49, 0.5)
        && integer(74, segmentTextFlags)
        && text(9, "first dash") && real(49, -0.5)
        && integer(74, segmentTextFlags) && text(9, "old dash")
        && text(9, longText);
    if (resetSegments)
        ok = ok && integer(73, 1) && real(49, 0.25)
            && integer(74, segmentTextFlags) && text(9, "reset dash");
    if (fullDrawing) {
        ok = ok && text(0, "LTYPE") && text(5, "22")
            && text(100, "AcDbSymbolTableRecord")
            && text(100, "AcDbLinetypeTableRecord")
            && text(2, "SENTINEL_LTYPE")
            && text(3, "following row") && integer(70, 0)
            && integer(72, 65) && integer(73, 0) && real(40, 0.0);
        ok = ok && text(0, "ENDTAB") && text(0, "ENDSEC")
            && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedMLineStyleDescriptionBudgetWire(bool binary,
                                                     bool duplicateDescription = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const bool ok = writer->writeString(2, "MLSTYLE")
        && (!duplicateDescription || writer->writeString(3, "old"))
        && writer->writeString(3, "retained description");
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedMLeaderStyleTextBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string description(128u, 'D');
    const std::string textDefault(256u, 'T');
    const bool ok = writer->writeString(2, "MLSTYLE")
        && writer->writeString(3, "old-description")
        && writer->writeString(300, "old-text")
        && writer->writeString(3, description)
        && writer->writeString(300, textDefault);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedMLeaderEntityTextBudgetWire(bool binary,
                                                 bool blockLabels) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    bool ok = writer->writeString(100, "AcDbMLeader");
    if (blockLabels) {
        const std::string firstText(128u, 'L');
        const std::string finalText(256u, 'F');
        ok = ok && writer->writeString(330, "A1")
            && writer->writeString(302, "OLD-LABEL")
            && writer->writeString(302, firstText)
            && writer->writeString(330, "A2")
            && writer->writeString(302, "OLD-LAST")
            && writer->writeString(302, finalText);
    } else {
        const std::string textLabel(256u, 'C');
        ok = ok && writer->writeString(300, "CONTEXT_DATA{")
            && writer->writeBool(290, true)
            && writer->writeString(304, "OLD-CONTEXT")
            && writer->writeString(304, textLabel)
            && writer->writeString(301, "}");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedMLeaderTextCallbackBudgetDrawing(bool binary,
                                                     bool blockLabels) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }

    dxfRW writerOwner("");
    const char *versionName = blockLabels ? "AC1021" : "AC1027";
    writerOwner.version = blockLabels ? DRW::AC1021 : DRW::AC1027;
    writerOwner.binFile = binary;
    writerOwner.writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writerOwner.writer->setVersion(versionName, true);
    const auto text = [&writerOwner](int code, const std::string& value) {
        return writerOwner.writer->writeString(code, value);
    };

    bool ok = text(0, "SECTION") && text(2, "HEADER")
        && text(9, "$ACADVER") && text(1, versionName)
        && text(0, "ENDSEC") && text(0, "SECTION")
        && text(2, "ENTITIES");

    DRW_MLeader leader;
    leader.handle = 0xA1u;
    if (blockLabels) {
        leader.styleContentType = 2;
        DRW_MLeader::BlockLabelEntry first;
        first.attDefHandle.ref = 0xA3u;
        first.labelText = std::string(128u, 'L');
        first.uiIndex = 0;
        first.width = 12.0;
        DRW_MLeader::BlockLabelEntry last;
        last.attDefHandle.ref = 0xA4u;
        last.labelText = std::string(512u, 'M');
        last.uiIndex = 1;
        last.width = 24.0;
        leader.blockLabels.push_back(std::move(first));
        leader.blockLabels.push_back(std::move(last));
    } else {
        leader.context.hasTextContents = true;
        leader.context.textLabel = std::string(512u, 'M');
    }
    ok = ok && writerOwner.writeMultiLeader(&leader);

    DRW_Line line;
    line.handle = 0xA2u;
    line.basePoint = DRW_Coord{3.0, 4.0, 5.0};
    line.secPoint = DRW_Coord{6.0, 7.0, 8.0};
    ok = ok && writerOwner.writeLine(&line)
        && text(0, "ENDSEC") && text(0, "EOF");

    writerOwner.writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedMPolygonFillColorCallbackBudgetDrawing(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }

    dxfRW writerOwner("");
    writerOwner.version = DRW::AC1027;
    writerOwner.binFile = binary;
    writerOwner.writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writerOwner.writer->setVersion("AC1027", true);
    const auto text = [&writerOwner](int code, const std::string& value) {
        return writerOwner.writer->writeString(code, value);
    };

    bool ok = text(0, "SECTION") && text(2, "HEADER")
        && text(9, "$ACADVER") && text(1, "AC1027")
        && text(0, "ENDSEC") && text(0, "SECTION")
        && text(2, "ENTITIES");

    DRW_MPolygon polygon;
    polygon.handle = 0xA1u;
    polygon.name = "SOLID";
    polygon.solid = 1;
    polygon.fillColorName = std::string(512u, 'P');
    auto loop = std::make_shared<DRW_HatchLoop>(2);
    auto boundary = std::make_shared<DRW_LWPolyline>();
    boundary->flags = 1;
    boundary->addVertex(DRW_Vertex2D(1.0, 2.0, 0.0));
    boundary->addVertex(DRW_Vertex2D(4.0, 2.0, 0.0));
    boundary->addVertex(DRW_Vertex2D(3.0, 5.0, 0.0));
    loop->objlist.push_back(boundary);
    loop->update();
    polygon.appendLoop(loop);
    ok = ok && writerOwner.writeMPolygon(&polygon);

    DRW_Line line;
    line.handle = 0xA2u;
    line.basePoint = DRW_Coord{3.0, 4.0, 5.0};
    line.secPoint = DRW_Coord{6.0, 7.0, 8.0};
    ok = ok && writerOwner.writeLine(&line)
        && text(0, "ENDSEC") && text(0, "EOF");

    writerOwner.writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedVisualStyleDescriptionBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string description(256u, 'V');
    const bool ok = writer->writeString(2, "old-visual-style")
        && writer->writeString(4, description);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedGroupDescriptionBudgetWire(bool binary,
                                                bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1027", true);
    const std::string description(256u, 'G');
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "OBJECTS")
            && text(0, "GROUP") && text(5, "A")
            && text(100, "AcDbGroup");
    } else {
        ok = text(2, "GROUP");
    }
    ok = ok && text(300, "old group description")
        && text(300, description);
    if (fullDrawing) {
        ok = ok && text(0, "GROUP") && text(5, "B")
            && text(100, "AcDbGroup")
            && text(300, "following description")
            && text(0, "ENDSEC") && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedTextstyleTextBudgetWire(bool binary,
                                             bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const std::string longBigFont(256u, 'B');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "TABLES") && text(0, "TABLE")
            && text(2, "STYLE") && integer(70, 2);
    }
    ok = ok && text(0, "STYLE") && text(5, "21")
        && text(100, "AcDbSymbolTableRecord")
        && text(100, "AcDbTextStyleTableRecord")
        && text(2, "STANDARD")
        && text(3, "old-font")
        && text(4, "old-bigfont")
        && text(3, "LiberationSans.ttf")
        && text(4, longBigFont);
    if (fullDrawing) {
        ok = ok && text(0, "STYLE") && text(5, "22")
            && text(100, "AcDbSymbolTableRecord")
            && text(100, "AcDbTextStyleTableRecord")
            && text(2, "SENTINEL_STYLE")
            && text(3, "next-font")
            && text(0, "ENDTAB") && text(0, "ENDSEC")
            && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedDimstyleTextBudgetWire(bool binary,
                                            bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1027", true);
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const std::string longPost(256u, 'P');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "TABLES") && text(0, "TABLE")
            && text(2, "DIMSTYLE") && integer(70, 2);
    }
    ok = ok && text(0, "DIMSTYLE") && text(105, "21")
        && text(100, "AcDbSymbolTableRecord")
        && text(100, "AcDbDimStyleTableRecord")
        && text(2, "STANDARD")
        && text(3, "old-post") && text(3, longPost)
        && text(4, "alternate-post")
        && text(5, "old-block") && text(5, "*D1") && text(342, "2B")
        && text(6, "old-block1") && text(6, "*D2") && text(343, "2C")
        && text(7, "old-block2") && text(7, "*D3") && text(344, "2D")
        && text(340, "2A") && text(341, "2E");
    if (fullDrawing) {
        ok = ok && text(0, "DIMSTYLE") && text(105, "22")
            && text(100, "AcDbSymbolTableRecord")
            && text(100, "AcDbDimStyleTableRecord")
            && text(2, "SENTINEL_DIMSTYLE")
            && text(3, "sentinel-post") && text(340, "2A")
            && text(0, "ENDTAB") && text(0, "ENDSEC")
            && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedHeaderVariantBudgetWire(bool binary,
                                             bool includeXdataLine) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1009", true);
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };

    bool ok = text(0, "SECTION") && text(2, "HEADER")
        && text(9, "$ACADVER") && text(1, "AC1009")
        && text(9, "$DIMUNIT") && integer(70, 1)
        && text(9, "$MEASUREMENT") && integer(70, 1)
        && text(9, "$LUNITS") && integer(70, 2)
        && text(0, "ENDSEC") && text(0, "SECTION")
        && text(2, "ENTITIES");
    if (includeXdataLine) {
        ok = ok && text(0, "LINE")
            && real(10, 0.0) && real(20, 0.0) && real(30, 0.0)
            && real(11, 1.0) && real(21, 1.0) && real(31, 1.0)
            && text(1001, "APP") && text(1000, "a") && text(1000, "b")
            && real(1010, 1.0) && real(1020, 2.0) && real(1030, 3.0)
            && real(1040, 4.5) && integer(1070, 42);
    }
    ok = ok && text(0, "ENDSEC") && text(0, "EOF");
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedXRecordVariantBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1027", true);
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer16 = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const auto integer32 = [&writer](int code, int value) {
        return writer->writeInt32(code, value);
    };
    const auto integer64 = [&writer](int code, std::int64_t value) {
        return writer->writeInt64(code, value);
    };
    const auto boolean = [&writer](int code, bool value) {
        return writer->writeBool(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };

    bool ok = text(0, "SECTION") && text(2, "HEADER")
        && text(9, "$ACADVER") && text(1, "AC1027")
        && text(0, "ENDSEC") && text(0, "SECTION")
        && text(2, "OBJECTS") && text(0, "XRECORD")
        && text(5, "1A") && text(330, "C")
        && text(100, "AcDbXrecord") && integer16(280, 0)
        && text(1, "first-record-sentinel")
        && text(0, "XRECORD") && text(5, "1B") && text(330, "C")
        && text(100, "AcDbXrecord") && integer16(280, 0)
        && text(100, "payload-marker") && text(1, "payload-text")
        && real(10, 1.0) && real(20, 2.0) && real(30, 3.0)
        && real(10, 4.0) && real(20, 5.0) && real(30, 6.0)
        && real(40, 4.5) && integer16(70, 42)
        && integer32(90, 43) && integer64(160, INT64_C(1234567890123))
        && boolean(290, true) && integer16(280, 255)
        && text(310, "A1B2") && text(320, "DEAD")
        && text(0, "ENDSEC") && text(0, "EOF");
    const bool writeSucceeded = ok && !writer->hasWriteError();
    writer.reset();
    return writeSucceeded ? stream.str() : std::string{};
}

std::string generatedLoftedSurfaceVariantBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1027", true);
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt32(code, value);
    };
    const auto surface = [&text, &integer](const char* handle,
                                            int referenceCount,
                                            const char* binaryChunk) {
        return text(0, "LOFTEDSURFACE") && text(5, handle)
            && text(100, "AcDbEntity") && text(8, "0")
            && text(100, "AcDbModelerGeometry")
            && text(100, "AcDbSurface")
            && text(100, "AcDbLoftedSurface")
            && integer(90, referenceCount)
            && text(310, binaryChunk);
    };

    bool ok = text(0, "SECTION") && text(2, "HEADER")
        && text(9, "$ACADVER") && text(1, "AC1027")
        && text(0, "ENDSEC") && text(0, "SECTION")
        && text(2, "ENTITIES")
        && surface("1A", 1, "AABB")
        && surface("1B", 2, "C3D4")
        && text(0, "ENDSEC") && text(0, "EOF");
    const bool writeSucceeded = ok && !writer->hasWriteError();
    writer.reset();
    return writeSucceeded ? stream.str() : std::string{};
}

std::string generatedDxfAcisCarrierRetainedBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1027", true);
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto surface = [&text](const char* handle,
                                 const std::vector<std::pair<int, const char*>>& payload) {
        if (!text(0, "PLANESURFACE") || !text(5, handle)
            || !text(100, "AcDbEntity") || !text(100, "AcDbSurface")
            || !text(100, "AcDbModelerGeometry"))
            return false;
        for (const auto& group : payload) {
            if (!text(group.first, group.second))
                return false;
        }
        return true;
    };
    const auto solid = [&text](const char* handle,
                               const std::vector<std::pair<int, const char*>>& payload) {
        if (!text(0, "3DSOLID") || !text(5, handle)
            || !text(100, "AcDbEntity")
            || !text(100, "AcDbModelerGeometry"))
            return false;
        for (const auto& group : payload) {
            if (!text(group.first, group.second))
                return false;
        }
        return true;
    };

    const bool ok = text(0, "SECTION") && text(2, "ENTITIES")
        && surface("10", {{1, "S"}})
        && surface("11", {{1, "A1B"}, {3, "C2"}, {310, "AABB"}})
        && solid("20", {{1, "M"}})
        && solid("21", {{1, "X1"}, {3, "Y2"}, {310, "C3D4"}})
        && text(0, "ENDSEC") && text(0, "EOF");
    const bool writeSucceeded = ok && !writer->hasWriteError();
    writer.reset();
    return writeSucceeded ? stream.str() : std::string{};
}

std::string generatedImageDefNameBudgetWire(bool binary,
                                            bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt32(code, value);
    };
    const std::string longName(256u, 'I');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "OBJECTS");
    }
    ok = ok && text(0, "IMAGEDEF") && text(5, "A")
        && text(100, "AcDbRasterImageDef") && integer(90, 0)
        && text(1, "old-image.png") && text(1, longName);
    if (fullDrawing) {
        ok = ok && text(0, "IMAGEDEF") && text(5, "B")
            && text(100, "AcDbRasterImageDef") && integer(90, 0)
            && text(1, "sentinel-image.png")
            && text(0, "ENDSEC") && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedMaterialTextBudgetWire(bool binary,
                                            bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };
    const std::string materialName(256u, 'M');
    const std::string materialDescription(256u, 'D');
    const std::string oldSpecularMapFileName = "old-specular-map.png";
    const std::string specularMapFileName(256u, 'F');
    const std::string oldReflectionMapFileName = "old-reflection-map.exr";
    const std::string reflectionMapFileName(256u, 'R');
    const std::string oldOpacityMapFileName = "old-opacity-map.png";
    const std::string opacityMapFileName(256u, 'O');
    const std::string oldBumpMapFileName = "old-bump-map.png";
    const std::string bumpMapFileName(256u, 'B');
    const std::string oldRefractionMapFileName = "old-refraction-map.exr";
    const std::string refractionMapFileName(256u, 'N');
    const std::string oldNormalMapFileName = "old-normal-map.png";
    const std::string normalMapFileName(256u, 'Q');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "OBJECTS");
    }
    ok = ok && text(0, "MATERIAL") && text(5, "A")
        && text(100, "AcDbMaterial")
        && text(1, "old-name") && text(2, "old-description")
        && text(1, materialName) && text(2, materialDescription)
        && text(4, oldSpecularMapFileName)
        && text(4, specularMapFileName)
        && text(6, oldReflectionMapFileName)
        && text(6, reflectionMapFileName)
        && text(7, oldOpacityMapFileName)
        && text(7, opacityMapFileName)
        && text(8, oldBumpMapFileName)
        && text(8, bumpMapFileName)
        && text(9, oldRefractionMapFileName)
        && text(9, refractionMapFileName)
        && real(464, 0.0)
        && real(465, 1.0)
        && text(3, oldNormalMapFileName)
        && text(3, normalMapFileName);
    if (fullDrawing) {
        ok = ok && text(0, "MATERIAL") && text(5, "B")
            && text(100, "AcDbMaterial")
            && text(1, "SENTINEL_MATERIAL")
            && text(2, "following description")
            && text(0, "ENDSEC") && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedSunStudyTextBudgetWire(bool binary,
                                            bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const std::string setupName(32u, 'S');
    const std::string description(64u, 'D');
    const std::string sheetSetName(128u, 'T');
    const std::string sheetSubsetName(256u, 'U');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "OBJECTS");
    }
    ok = ok && text(0, "SUNSTUDY") && text(5, "A")
        && text(100, "AcDbSunStudy")
        && text(1, "OLD_SETUP") && text(2, "OLD_DESCRIPTION")
        && text(3, "OLD_SHEET_SET") && text(4, "OLD_SUBSET")
        && text(1, setupName) && text(2, description)
        && text(3, sheetSetName) && text(4, sheetSubsetName);
    if (fullDrawing) {
        ok = ok && text(0, "SUNSTUDY") && text(5, "B")
            && text(100, "AcDbSunStudy")
            && text(1, "SENTINEL_SUNSTUDY")
            && text(0, "ENDSEC") && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedAmbientColorNameOwnerRecords(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const std::string ambientName(256u, 'C');
    const bool ok = text(431, "OLD_AMBIENT") && text(431, ambientName);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedVportViewAmbientNameDrawing(bool binary, bool viewTable) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto shortValue = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const char* const tableName = viewTable ? "VIEW" : "VPORT";
    const char* const tableHandle = viewTable ? "6" : "8";
    const char* const recordSubclass = viewTable
        ? "AcDbViewTableRecord" : "AcDbViewportTableRecord";
    const std::string targetName = viewTable ? "TARGET_VIEW" : "TARGET_VPORT";
    const std::string sentinelName = viewTable
        ? "SENTINEL_VIEW" : "SENTINEL_VPORT";
    const std::string ambientName(256u, viewTable ? 'W' : 'C');
    const bool ok = text(0, "SECTION") && text(2, "HEADER")
        && text(9, "$ACADVER") && text(1, "AC1027")
        && text(0, "ENDSEC") && text(0, "SECTION")
        && text(2, "TABLES") && text(0, "TABLE")
        && text(2, tableName) && text(5, tableHandle)
        && text(330, "0") && text(100, "AcDbSymbolTable")
        && shortValue(70, 2)
        && text(0, tableName) && text(5, "A")
        && text(330, tableHandle)
        && text(100, "AcDbSymbolTableRecord")
        && text(100, recordSubclass) && text(2, targetName)
        && text(431, ambientName)
        && text(0, tableName) && text(5, "B")
        && text(330, tableHandle)
        && text(100, "AcDbSymbolTableRecord")
        && text(100, recordSubclass) && text(2, sentinelName)
        && text(431, "FOLLOWING_AMBIENT_SENTINEL")
        && text(0, "ENDTAB") && text(0, "ENDSEC") && text(0, "EOF");
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedOle2FrameClientCallbackDrawing(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto shortValue = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt32(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };
    const std::string client(256u, 'C');
    const bool ok = text(0, "SECTION") && text(2, "HEADER")
        && text(9, "$ACADVER") && text(1, "AC1027")
        && text(0, "ENDSEC") && text(0, "SECTION")
        && text(2, "ENTITIES") && text(0, "OLE2FRAME")
        && text(5, "A") && text(100, "AcDbEntity") && text(8, "0")
        && text(100, "AcDbOle2Frame")
        && shortValue(70, 2) && shortValue(71, 2)
        && shortValue(72, 0) && shortValue(73, 3)
        && integer(90, 0) && text(3, "OLD") && text(3, client)
        && real(10, 1.0) && real(20, 2.0) && real(30, 0.0)
        && real(11, 3.0) && real(21, 4.0) && real(31, 0.0)
        && text(0, "LINE") && text(5, "B")
        && text(100, "AcDbEntity") && text(8, "0")
        && text(100, "AcDbLine")
        && real(10, 11.0) && real(20, 12.0) && real(30, 13.0)
        && real(11, 21.0) && real(21, 22.0) && real(31, 23.0)
        && text(0, "ENDSEC") && text(0, "EOF");
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedUnderlayTextBudgetWire(bool binary,
                                            bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const std::string filename(256u, 'U');
    const std::string sheetName(256u, 'S');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "OBJECTS");
    }
    ok = ok && text(0, "PDFDEFINITION") && text(5, "A")
        && text(100, "AcDbPdfDefinition")
        && text(1, "old.pdf") && text(2, "old sheet")
        && text(1, filename) && text(2, sheetName);
    if (fullDrawing) {
        ok = ok && text(0, "PDFDEFINITION") && text(5, "B")
            && text(100, "AcDbPdfDefinition")
            && text(1, "sentinel.pdf") && text(2, "sentinel sheet")
            && text(0, "ENDSEC") && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedScaleNameBudgetWire(bool binary,
                                         bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const std::string scaleName(256u, 'S');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "OBJECTS");
    }
    ok = ok && text(0, "SCALE") && text(5, "A")
        && text(100, "AcDbScale") && integer(70, 0)
        && text(2, "old-scale") && text(300, scaleName);
    if (fullDrawing) {
        ok = ok && text(0, "SCALE") && text(5, "B")
            && text(100, "AcDbScale") && integer(70, 0)
            && text(300, "SENTINEL_SCALE")
            && text(0, "ENDSEC") && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedPointCloudDefNameBudgetWire(
    bool binary, bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt32(code, value);
    };
    const std::string sourceFilename(256u, 'P');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "OBJECTS");
    }
    ok = ok && text(0, "POINTCLOUDDEFINITION") && text(5, "A")
        && text(100, "AcDbPointCloudDef") && integer(90, 0)
        && text(1, "old-pointcloud.pts") && text(1, sourceFilename);
    if (fullDrawing) {
        ok = ok && text(0, "POINTCLOUDDEFINITION") && text(5, "B")
            && text(100, "AcDbPointCloudDef") && integer(90, 0)
            && text(1, "SENTINEL_POINTCLOUD.pts")
            && text(0, "ENDSEC") && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedPointCloudExNameBudgetWire(
    bool binary, bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt32(code, value);
    };
    const auto shortInteger = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };
    const std::string name(256u, 'N');
    const std::string intensityScheme(257u, 'I');
    const std::string currentScheme(258u, 'C');
    const std::string classificationScheme(259u, 'K');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "ENTITIES");
    }
    ok = ok && text(0, "POINTCLOUDEX") && text(5, "A")
        && text(100, "AcDbEntity") && text(8, "0")
        && text(100, "AcDbPointCloud") && shortInteger(70, 7)
        && text(1, name) && text(1, intensityScheme)
        && text(1, currentScheme) && text(1, classificationScheme)
        && integer(92, 0) && integer(93, 11) && integer(93, 22);
    if (fullDrawing) {
        ok = ok && text(0, "LINE") && text(5, "B")
            && text(100, "AcDbEntity") && text(8, "0")
            && text(100, "AcDbLine")
            && real(10, 1.0) && real(20, 2.0) && real(30, 3.0)
            && real(11, 4.0) && real(21, 5.0) && real(31, 6.0)
            && text(0, "ENDSEC") && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedPointCloudNameBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt32(code, value);
    };
    const auto shortInteger = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const std::string filename(256u, 'F');
    const std::string sourceA(257u, 'A');
    const std::string sourceB(258u, 'B');
    const std::string ucsName(259u, 'U');
    const bool ok = text(100, "AcDbEntity") && text(8, "0")
        && text(100, "AcDbPointCloud") && shortInteger(70, 7)
        && text(1, filename) && integer(90, 2)
        && text(2, sourceA) && text(2, sourceB)
        && text(3, ucsName) && integer(92, 42);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedPointCloudColorMapSchemeOwnerWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt32(code, value);
    };
    const auto shortInteger = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const std::string intensity(100u, 'I');
    const std::string elevation(101u, 'E');
    const std::string classification(102u, 'C');
    const std::string rampA(103u, 'A');
    const std::string rampB(104u, 'B');
    const std::string classRamp(105u, 'K');
    const bool ok = text(100, "AcDbPointCloudColorMap")
        && integer(90, 7)
        && text(1, intensity) && text(1, elevation)
        && text(1, classification)
        && integer(91, 2) && integer(90, 3)
        && text(1, rampA) && text(1, rampB)
        && shortInteger(70, 1)
        && integer(91, 1) && integer(90, 4)
        && text(1, classRamp);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedLayerTextOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const bool ok = text(2, "LAYERA") && text(6, "OLD")
        && text(DRW::dxfCode::PLOTSTYLE, "1A") && text(347, "2B")
        && text(6, "NEWLINETYPE");
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedTableStyleNameOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string oldName = "OLD";
    const std::string newName = "TABLESTYLE_NAME_REPLACEMENT";
    const bool ok = writer->writeString(2, oldName)
        && writer->writeString(2, newName);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedDictionaryVarValueOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string oldValue = "OLD";
    const std::string newValue = "DICTIONARYVAR_VALUE_REPLACEMENT";
    const bool ok = writer->writeString(1, oldValue)
        && writer->writeString(1, newValue);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedDictionaryEntryNameOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string firstName = "A";
    const std::string secondName = "B2";
    const std::string lastName(128u, 'N');
    const bool ok = writer->writeString(3, firstName)
        && writer->writeString(350, "A1")
        && writer->writeString(3, secondName)
        && writer->writeString(360, "A2")
        && writer->writeString(3, lastName)
        && writer->writeString(350, "A3");
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedLayerIndexEntryNameOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string firstName = "A";
    const std::string secondName = "B2";
    const std::string lastName(128u, 'L');
    const bool ok = writer->writeInt32(90, 1)
        && writer->writeString(8, firstName)
        && writer->writeString(360, "B1")
        && writer->writeInt32(90, 2)
        && writer->writeString(8, secondName)
        && writer->writeString(360, "B2")
        && writer->writeInt32(90, 3)
        && writer->writeString(8, lastName)
        && writer->writeString(360, "B3");
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedRenderSettingsTextOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string name(64u, 'N');
    const std::string image(80u, 'I');
    const std::string description(96u, 'D');
    const bool ok = writer->writeString(1, name)
        && writer->writeString(1, image)
        && writer->writeString(1, description);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedViewportTextOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string oldStyle = "OLD";
    const std::string style(128u, 'S');
    const std::string oldColor = "COLOR";
    const std::string replacedColor = "TEMP";
    const std::string ambientColor(200u, 'C');
    const bool ok = writer->writeString(1, oldStyle)
        && writer->writeString(1, style)
        && writer->writeString(431, oldColor)
        && writer->writeInt16(63, 250)
        && writer->writeString(431, replacedColor)
        && writer->writeInt32(421, 0x010203)
        && writer->writeString(431, ambientColor);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedLayerFilterNameOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string firstName = "LayerA";
    const std::string secondName(64u, 'F');
    const bool ok = writer->writeString(8, firstName)
        && writer->writeString(8, secondName);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedLightListNameOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string firstName = "LightA";
    const std::string secondName = "LightB";
    const std::string lastName(128u, 'L');
    const bool ok = writer->writeString(100, "AcDbLightList")
        && writer->writeInt32(90, 1) && writer->writeInt32(90, 3)
        && writer->writeString(5, "A1") && writer->writeString(1, firstName)
        && writer->writeString(5, "A2") && writer->writeString(1, secondName)
        && writer->writeString(5, "A3") && writer->writeString(1, lastName);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedDimensionAssociationXrefTextOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string initialXref = "XREF_OLD";
    const std::string xrefText(160u, 'X');
    const std::string intersectionXrefText(128u, 'I');
    const std::string secondXrefText(96u, 'Y');
    const bool ok = writer->writeString(100, "AcDbDimAssoc")
        && writer->writeInt32(90, 1)
        && writer->writeString(1, "AcDbOsnapPointRef")
        && writer->writeInt16(72, 1)
        && writer->writeString(331, "B1")
        && writer->writeString(301, initialXref)
        && writer->writeString(301, xrefText)
        && writer->writeString(302, intersectionXrefText)
        && writer->writeString(1, "AcDbOsnapPointRef")
        && writer->writeInt16(72, 2)
        && writer->writeString(331, "B2")
        && writer->writeString(301, secondXrefText);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedDataLinkTextOwnerBudgetWire(
        bool binary, bool includeGroup305 = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string description(64u, 'D');
    const std::string tooltip(72u, 'T');
    const std::string connection(80u, 'C');
    const std::string updateStatus(88u, 'S');
    const std::string firstCustom(96u, '1');
    const std::string finalCustom(128u, '2');
    const bool ok = writer->writeString(100, "AcDbDataLink")
        && writer->writeString(1, "EXCEL")
        && writer->writeString(300, description)
        && writer->writeString(301, tooltip)
        && writer->writeString(302, connection)
        && writer->writeString(304, updateStatus)
        && writer->writeString(1, "DATAMAP_BEGIN")
        && (!includeGroup305 || writer->writeString(305, "CUSTOMDATA"))
        && writer->writeString(330, "A1")
        && writer->writeString(304, firstCustom)
        && writer->writeString(330, "A2")
        && writer->writeString(304, finalCustom)
        && writer->writeString(1, "DATAMAP_END")
        && writer->writeString(330, "A3")
        && writer->writeString(304, updateStatus);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedTableCellTextOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string oldStyle = "OLD";
    const std::string style(96u, 'S');
    const std::string firstText(512u, 'A');
    const std::string secondText(512u, 'B');
    const std::string attributeText(2048u, 'C');
    const bool ok = writer->writeString(100, "AcDbTable")
        && writer->writeInt32(91, 1)
        && writer->writeInt32(92, 1)
        && writer->writeInt16(171, 1)
        && writer->writeString(7, oldStyle)
        && writer->writeString(7, style)
        && writer->writeString(301, "CELL_VALUE")
        && writer->writeString(1, firstText)
        && writer->writeString(2, secondText)
        && writer->writeInt16(179, 1)
        && writer->writeString(331, "A1")
        && writer->writeString(300, attributeText);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedGeoDataTextOwnerBudgetWire(bool binary, bool legacy) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string firstDefinition(31u, 'A');
    const std::string secondDefinition(47u, 'B');
    const std::string thirdDefinition(53u, 'C');
    const std::string legacyDescription(64u, 'D');
    const std::string legacyDatum(72u, 'E');
    const std::string oldRssTag = "OLD_RSS";
    const std::string rssTag(80u, 'R');
    const std::string observationFrom(96u, 'F');
    const std::string observationTo(112u, 'T');
    const std::string coverage(2048u, 'V');
    bool ok = writer->writeString(100, "AcDbGeoData")
        && writer->writeInt32(90, legacy ? 1 : 2)
        && writer->writeString(301, firstDefinition)
        && writer->writeString(301, secondDefinition);
    if (legacy) {
        ok = ok && writer->writeString(303, legacyDescription)
            && writer->writeString(304, legacyDatum);
    } else {
        ok = ok && writer->writeString(303, thirdDefinition);
    }
    ok = ok && writer->writeString(302, oldRssTag)
        && writer->writeString(302, rssTag)
        && writer->writeString(305, observationFrom)
        && writer->writeString(306, observationTo)
        && writer->writeString(307, coverage);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedGeoDataCivilMarkerWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const bool ok = writer->writeString(100, "AcDbGeoData")
        && writer->writeInt32(90, 1)
        && writer->writeString(3, "CIVIC3D_DATA_BEGIN")
        && writer->writeDouble(54, 1.25)
        && writer->writeString(4, "CIVIC3D_DATA_END")
        && writer->writeDouble(54, 2.5);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedSectionTextOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string firstDestination = "SECTION_DESTINATION_OLD";
    const std::string replacementDestination(48u, 'D');
    const std::string secondDestination(56u, 'F');
    const std::string plotStyle(64u, 'P');
    const std::string hatchPattern(72u, 'H');
    const std::string lineType(80u, 'T');
    const std::string layer(2048u, 'L');
    const bool ok = writer->writeString(100, "AcDbSectionSettings")
        && writer->writeInt32(90, 1) && writer->writeInt32(91, 2)
        && writer->writeInt32(92, 3)
        && writer->writeString(1, "SectionTypeSettings")
        && writer->writeInt32(90, 10) && writer->writeInt32(91, 11)
        && writer->writeInt32(92, 0) && writer->writeInt32(93, 0)
        && writer->writeString(1, firstDestination)
        && writer->writeString(1, replacementDestination)
        && writer->writeString(1, "SectionTypeSettings")
        && writer->writeInt32(90, 20) && writer->writeInt32(91, 21)
        && writer->writeInt32(92, 0) && writer->writeInt32(93, 1)
        && writer->writeString(1, secondDestination)
        && writer->writeString(2, "SectionGeometrySettings")
        && writer->writeInt32(90, 1) && writer->writeInt32(91, 2)
        && writer->writeInt32(92, 3)
        && writer->writeString(1, plotStyle)
        && writer->writeString(2, hatchPattern)
        && writer->writeString(6, lineType)
        && writer->writeString(8, layer);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedModelDocViewStyleTextOwnerBudgetWire(
    bool binary, bool sectionStyle) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string oldDescription = "OLD_DESC";
    const std::string description(72u, 'D');
    const std::string displayName(88u, 'N');
    const std::string oldExclude = "OLD_EXCLUDE";
    const std::string excludeCharacters(96u, 'E');
    const std::string labelPattern(104u, 'L');
    const std::string hatchPattern(1024u, 'H');
    bool ok = writer->writeString(100, "AcDbModelDocViewStyle")
        && writer->writeString(3, oldDescription)
        && writer->writeString(3, description)
        && writer->writeString(300, displayName)
        && writer->writeString(100, sectionStyle
                                   ? "AcDbSectionViewStyle"
                                   : "AcDbDetailViewStyle")
        && writer->writeInt16(71, 1)
        && writer->writeString(300, oldExclude)
        && writer->writeString(300, excludeCharacters)
        && writer->writeInt16(71, 3)
        && writer->writeString(300, labelPattern);
    if (sectionStyle)
        ok = ok && writer->writeInt16(71, 4)
            && writer->writeString(300, hatchPattern);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedViewStyleSubclassMarkerWire(bool binary,
                                                 bool sectionStyle) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string unknownSubclass(32768u, 'U');
    const bool ok = writer->writeString(100, "AcDbModelDocViewStyle")
        && writer->writeInt16(70, 11)
        && writer->writeString(100, sectionStyle
                                   ? "AcDbSectionViewStyle"
                                   : "AcDbDetailViewStyle")
        && writer->writeInt16(70, 22)
        && writer->writeString(100, unknownSubclass)
        && writer->writeInt16(70, 0x1234);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedMLineStyleLinetypeOwnerBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string firstLinetype = "CONTINUOUS";
    const std::string finalLinetype(2048u, 'M');
    const bool ok = writer->writeInt16(71, 2)
        && writer->writeInt16(62, 7)
        && writer->writeDouble(49, 0.25)
        && writer->writeInt16(62, 1)
        && writer->writeString(6, firstLinetype)
        && writer->writeDouble(49, -0.5)
        && writer->writeInt16(62, 2)
        && writer->writeString(6, finalLinetype);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedXRecordStringOwnerBudgetWire(bool binary, int finalCode = 1) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string firstText(128u, 'X');
    const std::string finalText(2048u, 'R');
    const bool ok = writer->writeString(100, "AcDbXrecord")
        && writer->writeString(100, firstText)
        && writer->writeString(finalCode, finalText);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedDbColorBookNameOwnerBudgetWire(
    bool binary, const std::string& finalValue = "ColorBook$ColorEntry") {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const bool ok = writer->writeString(430, "Old$Prev")
        && writer->writeInt16(62, 0)
        && writer->writeString(430, finalValue);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedNavisworksPathBudgetWire(bool binary,
                                              bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const std::string path(256u, 'N');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "OBJECTS");
    }
    ok = ok && text(0, "NAVISWORKSMODELDEF") && text(5, "A")
        && text(100, "AcDbNavisworksModelDef") && integer(70, 0)
        && text(1, "old-model.nwd") && text(1, path);
    if (fullDrawing) {
        ok = ok && text(0, "NAVISWORKSMODELDEF") && text(5, "B")
            && text(100, "AcDbNavisworksModelDef") && integer(70, 0)
            && text(1, "SENTINEL_MODEL.nwd")
            && text(0, "ENDSEC") && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedPlotSettingsTextBudgetWire(bool binary) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const std::string longStyleSheet(256u, 'S');
    const bool ok = writer->writeString(1, "old")
        && writer->writeString(2, "old")
        && writer->writeString(4, "old")
        && writer->writeString(6, "old")
        && writer->writeString(7, "old")
        && writer->writeString(1, "page setup")
        && writer->writeString(2, "printer configuration")
        && writer->writeString(4, "ISO_A4")
        && writer->writeString(6, "model view")
        && writer->writeString(7, longStyleSheet);
    writer.reset();
    return ok ? stream.str() : std::string{};
}

std::string generatedLayoutPlotSettingsTextBudgetWire(bool binary,
                                                       bool fullDrawing = false) {
    std::ostringstream stream(std::ios::out | std::ios::binary);
    if (binary && fullDrawing) {
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
    }
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    const auto text = [&writer](int code, const std::string& value) {
        return writer->writeString(code, value);
    };
    const std::string longStyleSheet(256u, 'L');
    const std::string longLayoutName(1024u, 'N');
    bool ok = true;
    if (fullDrawing) {
        ok = text(0, "SECTION") && text(2, "HEADER")
            && text(9, "$ACADVER") && text(1, "AC1027")
            && text(0, "ENDSEC") && text(0, "SECTION")
            && text(2, "OBJECTS") && text(0, "LAYOUT")
            && text(5, "A");
    }
    ok = ok && text(100, "AcDbPlotSettings")
        && text(1, "old")
        && text(2, "old")
        && text(4, "old")
        && text(6, "old")
        && text(7, "old")
        && text(1, "page setup")
        && text(2, "printer configuration")
        && text(4, "ISO_A4")
        && text(6, "model view")
        && text(7, longStyleSheet)
        && text(100, "AcDbLayout")
        && text(1, "old")
        && text(1, longLayoutName);
    if (fullDrawing) {
        ok = ok && text(0, "LAYOUT") && text(5, "B")
            && text(100, "AcDbPlotSettings")
            && text(100, "AcDbLayout")
            && text(1, "SENTINEL_LAYOUT")
            && text(0, "ENDSEC") && text(0, "EOF");
    }
    writer.reset();
    return ok ? stream.str() : std::string{};
}

static_assert(!std::is_abstract<FuzzInterface>::value,
              "new optional callbacks must not make legacy sinks abstract");

std::string admissionDrawing() {
    return "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1024\n0\nENDSEC\n"
           "0\nSECTION\n2\nENTITIES\n"
           "0\nLINE\n10\n1\n20\n2\n30\n3\n11\n4\n21\n5\n31\n6\n"
           "0\nLINE\n10\n7\n20\n8\n30\n9\n11\n10\n21\n11\n31\n12\n"
           "0\nENDSEC\n0\nEOF\n";
}

class AdmissionInterface final : public FuzzInterface {
public:
    dxfRW* codec {nullptr};
    std::function<void()> callback;
    std::vector<DRW_Line> lines;
    bool recordWrites {true};

    void addLine(const DRW_Line& line) override {
        lines.push_back(line);
        if (lines.size() == 1u && callback)
            callback();
    }
    void writeEntities() override {
        for (int i = 0; i < 2; ++i) {
            DRW_Line line;
            line.handle = static_cast<std::uint32_t>(0xA0 + i);
            line.basePoint = DRW_Coord(1 + i * 6, 2 + i * 6, 3 + i * 6);
            line.secPoint = DRW_Coord(4 + i * 6, 5 + i * 6, 6 + i * 6);
            recordWrites = codec->writeLine(&line) && recordWrites;
            if (i == 0 && callback)
                callback();
        }
    }
};

// A deliberately small independent tokenizer for output properties. It reads
// the DXF wire framing directly rather than using dxfReader, so malformed or
// duplicate output cannot be hidden by the library's own reader.
struct DxfOutputPair {
    int code {0};
    std::string value;
};

enum class DxfOutputValueKind { String, Double, Int16, Int32, Int64, Boolean,
                                Binary, Unknown };

DxfOutputValueKind dxfOutputValueKind(int code) {
    if ((code >= 0 && code <= 9)
        || (code >= 100 && code <= 109) || (code >= 300 && code <= 309)
        || (code >= 320 && code <= 369) || (code >= 390 && code <= 399)
        || (code >= 410 && code <= 419) || (code >= 430 && code <= 439)
        || (code >= 470 && code <= 481) || (code >= 999 && code <= 1003)
        || code == 1005)
        return DxfOutputValueKind::String;
    if ((code >= 10 && code <= 59) || (code >= 110 && code <= 149)
        || (code >= 210 && code <= 259) || (code >= 460 && code <= 469)
        || (code >= 1010 && code <= 1059))
        return DxfOutputValueKind::Double;
    if ((code >= 60 && code <= 79) || (code >= 170 && code <= 179)
        || (code >= 270 && code <= 289) || (code >= 370 && code <= 389)
        || (code >= 400 && code <= 409) || (code >= 1060 && code <= 1070))
        return DxfOutputValueKind::Int16;
    if ((code >= 90 && code <= 99) || (code >= 260 && code <= 269)
        || (code >= 420 && code <= 429) || (code >= 440 && code <= 459)
        || code == 1071)
        return DxfOutputValueKind::Int32;
    if (code >= 160 && code <= 169)
        return DxfOutputValueKind::Int64;
    if (code >= 290 && code <= 299)
        return DxfOutputValueKind::Boolean;
    if ((code >= 310 && code <= 319) || code == 1004)
        return DxfOutputValueKind::Binary;
    return DxfOutputValueKind::Unknown;
}

bool parseDxfOutputDecimal(std::string_view text, int& value) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t'))
        text.remove_prefix(1);
    while (!text.empty() && (text.back() == ' ' || text.back() == '\t'
                             || text.back() == '\r'))
        text.remove_suffix(1);
    if (text.empty())
        return false;
    int parsed = 0;
    for (const char ch : text) {
        if (ch < '0' || ch > '9' || parsed > 1071)
            return false;
        parsed = parsed * 10 + (ch - '0');
        if (parsed > 1071)
            return false;
    }
    value = parsed;
    return true;
}

bool parseDxfOutputHandle(std::string_view text, std::uint32_t& value) {
    if (text.empty() || text.size() > 8u)
        return false;
    std::uint32_t parsed = 0;
    for (const char ch : text) {
        unsigned digit = 0;
        if (ch >= '0' && ch <= '9')
            digit = static_cast<unsigned>(ch - '0');
        else if (ch >= 'A' && ch <= 'F')
            digit = static_cast<unsigned>(ch - 'A' + 10);
        else if (ch >= 'a' && ch <= 'f')
            digit = static_cast<unsigned>(ch - 'a' + 10);
        else
            return false;
        parsed = (parsed << 4u) | digit;
    }
    value = parsed;
    return true;
}

bool appendDxfOutputPair(std::vector<DxfOutputPair>& pairs, int code,
                         std::string value = {}) {
    constexpr std::size_t maxPairCount = 200000u;
    if (pairs.size() >= maxPairCount)
        return false;
    if (code == 0 || code == 2 || code == 5 || code == 105 || code == 330)
        pairs.push_back({code, std::move(value)});
    else
        pairs.push_back({code, {}});
    return true;
}

bool scanDxfOutputAscii(std::string_view bytes,
                        std::vector<DxfOutputPair>& pairs) {
    if (bytes.empty() || bytes.size() > 4u * 1024u * 1024u)
        return false;
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        const std::size_t codeEnd = bytes.find('\n', offset);
        if (codeEnd == std::string_view::npos)
            return false;
        const std::size_t valueStart = codeEnd + 1u;
        const std::size_t valueEnd = bytes.find('\n', valueStart);
        if (valueEnd == std::string_view::npos)
            return false;
        int code = 0;
        if (!parseDxfOutputDecimal(bytes.substr(offset, codeEnd - offset), code))
            return false;
        std::string value;
        if (code == 0 || code == 2 || code == 5 || code == 105 || code == 330) {
            std::string_view field = bytes.substr(valueStart, valueEnd - valueStart);
            if (!field.empty() && field.back() == '\r')
                field.remove_suffix(1);
            value.assign(field.data(), field.size());
        }
        if (!appendDxfOutputPair(pairs, code, std::move(value)))
            return false;
        offset = valueEnd + 1u;
    }
    return !pairs.empty();
}

bool scanDxfOutputBinary(std::string_view bytes,
                         std::vector<DxfOutputPair>& pairs) {
    constexpr std::string_view sentinel("AutoCAD Binary DXF\r\n\x1a\0", 22u);
    if (bytes.size() < sentinel.size() || bytes.size() > 4u * 1024u * 1024u
        || bytes.substr(0, sentinel.size()) != sentinel)
        return false;
    std::size_t offset = sentinel.size();
    const auto skip = [&bytes, &offset](std::size_t count) {
        if (count > bytes.size() - offset)
            return false;
        offset += count;
        return true;
    };
    std::string currentObject;
    while (offset < bytes.size()) {
        if (bytes.size() - offset < 2u)
            return false;
        const unsigned low = static_cast<unsigned char>(bytes[offset++]);
        const unsigned high = static_cast<unsigned char>(bytes[offset++]);
        const int code = static_cast<int>(low | (high << 8u));
        const DxfOutputValueKind kind = dxfOutputValueKind(code);
        std::string value;
        if (kind == DxfOutputValueKind::String) {
            const std::size_t end = bytes.find('\0', offset);
            if (end == std::string_view::npos)
                return false;
            if (code == 0 || code == 2 || code == 5 || code == 105
                || code == 330)
                value.assign(bytes.data() + offset, end - offset);
            offset = end + 1u;
            if (code == 0)
                currentObject = value;
        } else if (kind == DxfOutputValueKind::Binary) {
            if (offset >= bytes.size())
                return false;
            const std::size_t count =
                static_cast<unsigned char>(bytes[offset++]);
            if (!skip(count))
                return false;
        } else if (kind == DxfOutputValueKind::Double
                   || kind == DxfOutputValueKind::Int64) {
            if (!skip(8u))
                return false;
        } else if (kind == DxfOutputValueKind::Int32) {
            if (!skip(4u))
                return false;
        } else if (kind == DxfOutputValueKind::Int16) {
            // The writer frames XRECORD 280-289 and DICTIONARY 280/281 as bytes.
            const bool byteValue = (currentObject == "XRECORD"
                                    && code >= 280 && code <= 289)
                || (currentObject == "DICTIONARY"
                    && (code == 280 || code == 281));
            if (!skip(byteValue ? 1u : 2u))
                return false;
        } else if (kind == DxfOutputValueKind::Boolean) {
            if (!skip(1u))
                return false;
        } else {
            return false;
        }
        if (!appendDxfOutputPair(pairs, code, std::move(value)))
            return false;
    }
    return !pairs.empty();
}

struct DxfOutputInventory {
    struct Line {
        std::uint32_t handle {0};
        std::uint32_t owner {0};
        bool hasHandle {false};
        bool hasOwner {false};
    };
    std::unordered_set<std::uint32_t> handles;
    std::unordered_map<std::string, unsigned> sections;
    std::vector<Line> lines;
    std::uint32_t modelSpaceHandle {0};
    unsigned eofCount {0};
    bool framed {false};
};

bool inspectDxfOutput(const std::vector<DxfOutputPair>& pairs,
                      DxfOutputInventory& inventory) {
    std::string section;
    std::string record;
    std::string recordName;
    DxfOutputInventory::Line line;
    bool inSection = false;
    bool haveRecord = false;
    const auto finishRecord = [&]() {
        if (inSection && section == "ENTITIES" && record == "LINE")
            inventory.lines.push_back(line);
        if (inSection && section == "TABLES" && record == "BLOCK_RECORD"
            && recordName == "*Model_Space" && line.hasHandle)
            inventory.modelSpaceHandle = line.handle;
        line = DxfOutputInventory::Line{};
        recordName.clear();
        haveRecord = false;
    };
    for (std::size_t index = 0; index < pairs.size(); ++index) {
        const DxfOutputPair& pair = pairs[index];
        if (pair.code == 0) {
            finishRecord();
            if (pair.value == "SECTION") {
                if (inSection || index + 1u >= pairs.size()
                    || pairs[index + 1u].code != 2)
                    return false;
                section = pairs[index + 1u].value;
                ++inventory.sections[section];
                inSection = true;
            } else if (pair.value == "ENDSEC") {
                if (!inSection)
                    return false;
                inSection = false;
                section.clear();
            } else if (pair.value == "EOF") {
                ++inventory.eofCount;
                if (inSection || index + 1u != pairs.size())
                    return false;
                inventory.framed = true;
                break;
            } else {
                if (!inSection)
                    return false;
                record = pair.value;
                haveRecord = true;
            }
            continue;
        }
        if (!haveRecord)
            continue;
        if ((section == "TABLES" || section == "BLOCKS"
             || section == "ENTITIES" || section == "OBJECTS")
            && (pair.code == 5 || pair.code == 105)) {
            std::uint32_t handle = 0;
            if (!parseDxfOutputHandle(pair.value, handle) || handle == 0
                || !inventory.handles.insert(handle).second)
                return false;
            line.handle = handle;
            line.hasHandle = true;
        } else if (pair.code == 330) {
            if (!parseDxfOutputHandle(pair.value, line.owner))
                return false;
            line.hasOwner = true;
        } else if (pair.code == 2
                   && section == "TABLES" && record == "BLOCK_RECORD") {
            recordName = pair.value;
        }
    }
    finishRecord();
    return inventory.framed && inventory.eofCount == 1u && !inSection
        && inventory.sections["HEADER"] == 1u
        && inventory.sections["TABLES"] == 1u
        && inventory.sections["BLOCKS"] == 1u
        && inventory.sections["ENTITIES"] == 1u
        && inventory.sections["OBJECTS"] == 1u
        && inventory.modelSpaceHandle != 0u;
}

class DxfOutputPropertyInterface final : public FuzzInterface {
public:
    dxfRW* codec {nullptr};
    std::vector<DRW_Line> lines;
    std::uint32_t ambiguousSourceHandle {0};
    bool recordWrites {true};

    void writeBlocks() override {
        if (codec != nullptr && ambiguousSourceHandle != 0)
            codec->markSourceHandleAmbiguous(ambiguousSourceHandle);
    }
    void writeEntities() override {
        for (DRW_Line& line : lines)
            recordWrites = codec != nullptr && codec->writeLine(&line)
                && recordWrites;
    }
};

bool readDxfOutputBytes(const std::filesystem::path& path, std::string& bytes) {
    std::ifstream input(path, std::ios::binary);
    if (!input)
        return false;
    bytes.assign(std::istreambuf_iterator<char>(input),
                 std::istreambuf_iterator<char>());
    return !input.bad() && bytes.size() <= 4u * 1024u * 1024u;
}

bool validateDxfOutput(const std::filesystem::path& path, bool binary,
                       DxfOutputInventory& inventory) {
    std::string bytes;
    if (!readDxfOutputBytes(path, bytes))
        return false;
    std::vector<DxfOutputPair> pairs;
    const bool scanned = binary ? scanDxfOutputBinary(bytes, pairs)
                                : scanDxfOutputAscii(bytes, pairs);
    if (!scanned || !inspectDxfOutput(pairs, inventory)
        || inventory.lines.size() != 2u)
        return false;
    for (const auto& line : inventory.lines) {
        if (!line.hasHandle || !line.hasOwner
            || line.owner != inventory.modelSpaceHandle)
            return false;
    }
    return true;
}

std::vector<DRW_Line> generatedDxfOutputLines(std::uint32_t firstHandle,
                                              std::uint32_t secondHandle) {
    std::vector<DRW_Line> lines(2u);
    lines[0].handle = firstHandle;
    lines[0].basePoint = DRW_Coord(1.0, 2.0, 3.0);
    lines[0].secPoint = DRW_Coord(4.0, 5.0, 6.0);
    lines[1].handle = secondHandle;
    lines[1].basePoint = DRW_Coord(7.0, 8.0, 9.0);
    lines[1].secPoint = DRW_Coord(10.0, 11.0, 12.0);
    return lines;
}

void testDxfWriterOutputProperty(TestContext& t) {
    const auto root = std::filesystem::temp_directory_path()
        / ("libdxfrw-writer-output-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
    std::error_code ec;
    if (!std::filesystem::create_directory(root, ec)) {
        t.expect(false, "DXF writer property scratch directory is exclusive");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup {root};

    for (const bool binary : {false, true}) {
        const auto path = root / (binary ? "valid-binary.dxf" : "valid-ascii.dxf");
        const std::string filename = path.u8string();
        dxfRW codec(filename.c_str());
        DxfOutputPropertyInterface source;
        source.codec = &codec;
        source.lines = generatedDxfOutputLines(0u, 0x1fu);
        t.expect(codec.write(&source, DRW::AC1027, binary)
                     && source.recordWrites,
                 binary ? "generated binary DXF write succeeds"
                        : "generated ASCII DXF write succeeds");
        DxfOutputInventory inventory;
        t.expect(validateDxfOutput(path, binary, inventory),
                 binary ? "binary output has complete framing, unique handles, and modelspace ownership"
                        : "ASCII output has complete framing, unique handles, and modelspace ownership");
        t.expect(inventory.handles.size() > inventory.lines.size(),
                 "output contains unique structural and entity identities");
        t.expect(inventory.lines.size() == 2u
                     && inventory.lines[0].handle != inventory.lines[1].handle,
                 "zero and fixed-low source handles mint distinct output identities");
    }

    const auto duplicatePath = root / "duplicate-source-handle.dxf";
    const std::string duplicateFilename = duplicatePath.u8string();
    dxfRW duplicateCodec(duplicateFilename.c_str());
    DxfOutputPropertyInterface duplicateSource;
    duplicateSource.codec = &duplicateCodec;
    duplicateSource.lines = generatedDxfOutputLines(0xBEEFu, 0xBEEFu);
    t.expect(!duplicateCodec.write(&duplicateSource, DRW::AC1027, false),
             "duplicate non-ambiguous source entity identity is rejected");
    t.expect(!std::filesystem::exists(duplicatePath),
             "rejected duplicate-identity output is not published");

    const auto ambiguousPath = root / "ambiguous-source-handle.dxf";
    const std::string ambiguousFilename = ambiguousPath.u8string();
    dxfRW ambiguousCodec(ambiguousFilename.c_str());
    DxfOutputPropertyInterface ambiguousSource;
    ambiguousSource.codec = &ambiguousCodec;
    ambiguousSource.ambiguousSourceHandle = 0xBEEFu;
    ambiguousSource.lines = generatedDxfOutputLines(0xBEEFu, 0xBEEFu);
    t.expect(ambiguousCodec.write(&ambiguousSource, DRW::AC1027, false)
                 && ambiguousSource.recordWrites,
             "preclassified ambiguous source identities remain independently mintable");
    DxfOutputInventory ambiguousInventory;
    t.expect(validateDxfOutput(ambiguousPath, false, ambiguousInventory)
                 && ambiguousInventory.lines[0].handle
                     != ambiguousInventory.lines[1].handle,
             "ambiguous duplicate sources still produce distinct valid output identities");

    const auto retryPath = root / "failure-then-retry.dxf";
    const std::string retryFilename = retryPath.u8string();
    {
        std::ofstream sentinel(retryPath, std::ios::binary);
        sentinel << "existing destination sentinel";
    }
    const std::string sentinel = "existing destination sentinel";
    dxfRW retryCodec(retryFilename.c_str());
    retryCodec.setDxfTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
    DxfOutputPropertyInterface retrySource;
    retrySource.codec = &retryCodec;
    retrySource.lines = generatedDxfOutputLines(0u, 0u);
    retrySource.lines[0].layer = "bad\nlayer";
    t.expect(!retryCodec.write(&retrySource, DRW::AC1027, false),
             "unsafe record text refuses staged output");
    std::string afterFailure;
    t.expect(readDxfOutputBytes(retryPath, afterFailure) && afterFailure == sentinel,
             "failed write leaves the existing destination byte-for-byte intact");
    retrySource.lines[0].layer = "0";
    retrySource.recordWrites = true;
    t.expect(retryCodec.write(&retrySource, DRW::AC1027, false)
                 && retrySource.recordWrites,
             "the same writer successfully retries after an atomic refusal");
    DxfOutputInventory retryInventory;
    t.expect(validateDxfOutput(retryPath, false, retryInventory),
             "successful retry publishes a structurally valid DXF");
}

class RawCarrierRetentionSink final : public FuzzInterface {
public:
    void addRawDxfEntity(const DRW_RawDxfObject& value) override {
        ++entityCount;
        entity = value;
    }
    void addRawDxfSection(const DRW_RawDxfSection& value) override {
        ++sectionCount;
        section = value;
    }
    void addRawDxfObject(const DRW_RawDxfObject& value) override {
        ++objectCount;
        object = value;
    }

    DRW_RawDxfObject entity;
    DRW_RawDxfSection section;
    DRW_RawDxfObject object;
    std::size_t entityCount {0u};
    std::size_t sectionCount {0u};
    std::size_t objectCount {0u};
};
}
