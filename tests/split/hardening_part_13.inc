#line 24621 "tests/hardening_tests.cpp"
namespace {
void testDxfHatchElevationAndOcsBoundary(TestContext& t) {
    const std::string sectionStart =
        "0\nSECTION\n2\nENTITIES\n0\nHATCH\n5\n705\n8\n0\n"
        "100\nAcDbEntity\n100\nAcDbHatch\n";
    const std::string elevationAndBoundary =
        "10\n0\n20\n0\n30\n7\n"
        "210\n0.6\n220\n0\n230\n0.8\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n1\n"
        "92\n2\n72\n0\n73\n1\n93\n3\n"
        "10\n1\n20\n2\n10\n4\n20\n2\n10\n1\n20\n5\n"
        "97\n0\n75\n0\n76\n1\n78\n0\n"
        "98\n1\n10\n8\n20\n9\n";
    const std::string sectionEnd = "0\nENDSEC\n0\nEOF\n";
    const std::string content = sectionStart + elevationAndBoundary + sectionEnd;

    const auto preservesOcsBoundary = [&content](bool applyExt) {
        FuzzInterface capture;
        dxfRW reader("");
        std::string input = content;
        if (!reader.readAscii(&capture, applyExt, input)
            || capture.hatchCount != 1u
            || capture.lastHatch.basePoint.x != 0.0
            || capture.lastHatch.basePoint.y != 0.0
            || capture.lastHatch.basePoint.z != 7.0
            || capture.lastHatch.extPoint.x != 0.6
            || capture.lastHatch.extPoint.y != 0.0
            || capture.lastHatch.extPoint.z != 0.8
            || capture.lastHatch.seedPoints.size() != 1u
            || capture.lastHatch.seedPoints.front().x != 8.0
            || capture.lastHatch.seedPoints.front().y != 9.0
            || capture.lastHatch.looplist.size() != 1u
            || capture.lastHatch.looplist.front()->objlist.size() != 1u)
            return false;

        const auto boundary = std::dynamic_pointer_cast<DRW_LWPolyline>(
            capture.lastHatch.looplist.front()->objlist.front());
        if (!boundary || boundary->vertlist.size() != 3u)
            return false;

        // For N=(0.6,0,0.8), Autodesk's arbitrary-axis basis gives
        // X=(0,1,0), Y=(-0.8,0,0.6). An OCS vertex (1,2) at elevation 7
        // therefore corresponds to this independent WCS point. The callback
        // must retain the OCS coordinates, not substitute that projection.
        const double expectedWcsX = 0.6 * 7.0 - 0.8 * 2.0;
        const double expectedWcsY = 1.0;
        const double expectedWcsZ = 0.8 * 7.0 + 0.6 * 2.0;
        return boundary->vertlist[0]->x == 1.0
            && boundary->vertlist[0]->y == 2.0
            && std::abs(expectedWcsX - 2.6) < 1.0e-12
            && std::abs(expectedWcsY - 1.0) < 1.0e-12
            && std::abs(expectedWcsZ - 6.8) < 1.0e-12;
    };
    t.expect(preservesOcsBoundary(false),
             "HATCH retains elevation, extrusion, OCS loop, and seed data");
    t.expect(preservesOcsBoundary(true),
             "HATCH applyExt mode does not rewrite OCS boundary coordinates");

    const std::string hatchHeader =
        "10\n0\n20\n0\n30\n7\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n";
    const std::string hatchTrailer =
        "97\n0\n75\n0\n76\n1\n78\n0\n98\n0\n";
    const auto rejectsIncompleteBoundaryPair =
        [&t, &sectionStart, &sectionEnd, &hatchHeader, &hatchTrailer](
            const std::string& boundary, const char *description) {
            std::string malformed = sectionStart + hatchHeader + "91\n1\n"
                + boundary + hatchTrailer + sectionEnd;
            FuzzInterface capture;
            dxfRW reader("");
            t.expect(!reader.readAscii(&capture, false, malformed)
                         && capture.hatchCount == 0u,
                     description);
        };
    rejectsIncompleteBoundaryPair(
        "92\n2\n72\n0\n73\n1\n93\n1\n10\n1\n",
        "HATCH rejects a polyline OCS vertex without its Y group");
    rejectsIncompleteBoundaryPair(
        "92\n0\n93\n1\n72\n1\n10\n1\n20\n2\n11\n4\n",
        "HATCH rejects a line-edge endpoint without its Y group");
    rejectsIncompleteBoundaryPair(
        "92\n0\n93\n1\n72\n1\n20\n2\n",
        "HATCH rejects a line-edge Y group without its X group");
    rejectsIncompleteBoundaryPair(
        "92\n0\n93\n1\n72\n2\n10\n1\n40\n2\n50\n0\n51\n90\n73\n1\n",
        "HATCH rejects a circular-edge center without its Y group");
    rejectsIncompleteBoundaryPair(
        "92\n0\n93\n1\n72\n3\n10\n1\n20\n2\n11\n4\n40\n0.5\n"
        "50\n0\n51\n90\n73\n1\n",
        "HATCH rejects an elliptical-edge major-axis point without its Y group");
    rejectsIncompleteBoundaryPair(
        "92\n0\n93\n1\n72\n4\n94\n1\n73\n0\n74\n0\n95\n4\n"
        "40\n0\n40\n0\n40\n1\n40\n1\n96\n2\n10\n0\n20\n0\n10\n1\n",
        "HATCH rejects a spline control point without its Y group");
    rejectsIncompleteBoundaryPair(
        "92\n0\n93\n1\n72\n4\n94\n1\n73\n0\n74\n0\n95\n4\n"
        "40\n0\n40\n0\n40\n1\n40\n1\n96\n2\n10\n0\n20\n0\n10\n1\n20\n2\n97\n1\n"
        "11\n3\n21\n4\n12\n5\n13\n6\n",
        "HATCH rejects a spline start tangent without its Y group");
    rejectsIncompleteBoundaryPair(
        "92\n0\n93\n1\n72\n4\n94\n1\n73\n0\n74\n0\n95\n4\n"
        "40\n0\n40\n0\n40\n1\n40\n1\n96\n2\n10\n0\n20\n0\n10\n1\n20\n2\n97\n1\n"
        "11\n3\n21\n4\n12\n5\n22\n6\n13\n7\n",
        "HATCH rejects a spline end tangent without its Y group");

    const auto acceptsCompleteBoundaryPair =
        [&t, &sectionStart, &sectionEnd, &hatchHeader, &hatchTrailer](
            const std::string& boundary, const char *description) {
            std::string valid = sectionStart + hatchHeader + "91\n1\n"
                + boundary + hatchTrailer + sectionEnd;
            FuzzInterface capture;
            dxfRW reader("");
            t.expect(reader.readAscii(&capture, false, valid)
                         && capture.hatchCount == 1u,
                     description);
        };
    acceptsCompleteBoundaryPair(
        "92\n2\n72\n0\n73\n1\n93\n1\n10\n1\n20\n2\n",
        "HATCH accepts complete polyline OCS vertex pairs");
    acceptsCompleteBoundaryPair(
        "92\n0\n93\n1\n72\n1\n10\n1\n20\n2\n11\n4\n21\n5\n",
        "HATCH accepts complete line-edge endpoint pairs");
    acceptsCompleteBoundaryPair(
        "92\n0\n93\n1\n72\n2\n10\n1\n20\n2\n40\n2\n50\n0\n51\n90\n73\n1\n",
        "HATCH accepts complete circular-edge center pairs");
    acceptsCompleteBoundaryPair(
        "92\n0\n93\n1\n72\n3\n10\n1\n20\n2\n11\n4\n21\n5\n"
        "40\n0.5\n50\n0\n51\n90\n73\n1\n",
        "HATCH accepts complete elliptical-edge point pairs");
    // A degree-one control spline needs two controls/four full DXF knots.
    // Keep the layout valid so these controls isolate coordinate-pair grammar.
    acceptsCompleteBoundaryPair(
        "92\n0\n93\n1\n72\n4\n94\n1\n73\n0\n74\n0\n95\n4\n"
        "40\n0\n40\n0\n40\n1\n40\n1\n96\n2\n10\n0\n20\n0\n10\n1\n20\n2\n97\n1\n"
        "11\n3\n21\n4\n12\n5\n22\n6\n13\n7\n23\n8\n",
        "HATCH accepts complete spline control, fit, and tangent pairs");

    std::string clockwiseEllipse = sectionStart + hatchHeader
        + "91\n1\n92\n0\n93\n1\n72\n3\n"
        "10\n1\n20\n2\n11\n4\n21\n5\n40\n0.5\n"
        "50\n15\n51\n120\n73\n0\n"
        + hatchTrailer + sectionEnd;
    FuzzInterface ellipseDirectionCapture;
    dxfRW ellipseDirectionReader("");
    const bool ellipseDirectionRead = ellipseDirectionReader.readAscii(
        &ellipseDirectionCapture, false, clockwiseEllipse);
    std::shared_ptr<DRW_Ellipse> clockwiseEllipseData;
    if (ellipseDirectionRead && ellipseDirectionCapture.lastHatch.looplist.size() == 1u
        && ellipseDirectionCapture.lastHatch.looplist.front()->objlist.size() == 1u) {
        clockwiseEllipseData = std::dynamic_pointer_cast<DRW_Ellipse>(
            ellipseDirectionCapture.lastHatch.looplist.front()->objlist.front());
    }
    const double pi = std::acos(-1.0);
    t.expect(ellipseDirectionRead && ellipseDirectionCapture.hatchCount == 1u
                 && clockwiseEllipseData
                 && clockwiseEllipseData->basePoint.x == 1.0
                 && clockwiseEllipseData->basePoint.y == 2.0
                 && clockwiseEllipseData->secPoint.x == 4.0
                 && clockwiseEllipseData->secPoint.y == 5.0
                 && clockwiseEllipseData->ratio == 0.5
                 && clockwiseEllipseData->isccw == 0
                 && std::abs(clockwiseEllipseData->staparam - pi / 12.0) < 1.0e-12
                 && std::abs(clockwiseEllipseData->endparam - 2.0 * pi / 3.0) < 1.0e-12,
             "HATCH elliptic edge preserves group-73 direction and curve fields");

    std::string incompleteSeed = sectionStart
        + hatchHeader + "91\n0\n75\n0\n76\n1\n78\n0\n"
        "98\n1\n10\n8\n" + sectionEnd;
    FuzzInterface incompleteSeedCapture;
    dxfRW incompleteSeedReader("");
    t.expect(!incompleteSeedReader.readAscii(&incompleteSeedCapture, false,
                                               incompleteSeed)
                 && incompleteSeedCapture.hatchCount == 0u,
             "HATCH rejects a seed point without its Y group");
    std::string incompleteSeedX = sectionStart
        + hatchHeader + "91\n0\n75\n0\n76\n1\n78\n0\n"
        "98\n1\n20\n9\n" + sectionEnd;
    FuzzInterface incompleteSeedXCapture;
    dxfRW incompleteSeedXReader("");
    t.expect(!incompleteSeedXReader.readAscii(&incompleteSeedXCapture, false,
                                                incompleteSeedX)
                 && incompleteSeedXCapture.hatchCount == 0u,
             "HATCH rejects a seed-point Y group without its X group");
    std::string incompleteElevation = sectionStart
        + "10\n0\n30\n7\n210\n0.6\n220\n0\n230\n0.8\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n0\n75\n0\n76\n1\n78\n0\n98\n0\n"
        + sectionEnd;
    FuzzInterface incompleteElevationCapture;
    dxfRW incompleteElevationReader("");
    t.expect(!incompleteElevationReader.readAscii(
                 &incompleteElevationCapture, false, incompleteElevation)
                 && incompleteElevationCapture.hatchCount == 0u,
             "HATCH rejects an elevation-point X group without its Y group");

    for (const std::pair<std::string, std::string>& malformedElevation : {
             std::make_pair("10\n0\n20\n0\n30\n7\n",
                            "10\n1\n20\n0\n30\n7\n"),
             std::make_pair("10\n0\n20\n0\n30\n7\n",
                            "10\n0\n20\n1\n30\n7\n")}) {
        std::string malformed = sectionStart + elevationAndBoundary;
        const std::size_t offset = malformed.find(malformedElevation.first);
        if (offset == std::string::npos) {
            t.expect(false, "HATCH malformed elevation vector is constructed");
            continue;
        }
        malformed.replace(offset, malformedElevation.first.size(),
                          malformedElevation.second);
        malformed += sectionEnd;
        FuzzInterface capture;
        dxfRW reader("");
        t.expect(!reader.readAscii(&capture, false, malformed)
                     && capture.hatchCount == 0u,
                 "HATCH rejects nonzero elevation OCS X or Y before callback");
    }

    FuzzInterface malformedMPolygonCapture;
    dxfRW malformedMPolygonReader("");
    std::string malformedMPolygon =
        "0\nSECTION\n2\nENTITIES\n0\nMPOLYGON\n5\n706\n8\n0\n"
        "100\nAcDbEntity\n100\nAcDbMPolygon\n"
        "10\n0\n20\n0\n30\n7\n210\n0\n220\n0\n230\n0\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n0\n75\n0\n76\n1\n78\n0\n"
        "98\n0\n0\nENDSEC\n0\nEOF\n";
    t.expect(!malformedMPolygonReader.readAscii(
                 &malformedMPolygonCapture, false, malformedMPolygon)
                 && malformedMPolygonCapture.hatchCount == 0u,
             "MPOLYGON shares the HATCH nonzero-extrusion validation");

    FuzzInterface incompleteMPolygonCapture;
    dxfRW incompleteMPolygonReader("");
    std::string incompleteMPolygon =
        "0\nSECTION\n2\nENTITIES\n0\nMPOLYGON\n5\n707\n8\n0\n"
        "100\nAcDbEntity\n100\nAcDbMPolygon\n"
        "10\n0\n20\n0\n30\n7\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n1\n"
        "92\n2\n72\n0\n73\n1\n93\n1\n10\n1\n42\n0\n"
        "97\n0\n75\n0\n76\n1\n78\n0\n99\n0\n"
        "0\nENDSEC\n0\nEOF\n";
    t.expect(!incompleteMPolygonReader.readAscii(
                 &incompleteMPolygonCapture, false, incompleteMPolygon)
                 && incompleteMPolygonCapture.hatchCount == 0u,
             "MPOLYGON rejects an incomplete boundary OCS pair via HATCH parser");

    const std::string mpolygonSeedPrefix =
        "0\nSECTION\n2\nENTITIES\n0\nMPOLYGON\n5\n708\n8\n0\n"
        "100\nAcDbEntity\n100\nAcDbMPolygon\n"
        "10\n0\n20\n0\n30\n7\n210\n0\n220\n0\n230\n1\n"
        "2\nSOLID\n70\n1\n71\n0\n91\n0\n75\n0\n76\n1\n78\n0\n98\n1\n";
    FuzzInterface interleavedMPolygonCapture;
    dxfRW interleavedMPolygonReader("");
    std::string interleavedMPolygon = mpolygonSeedPrefix
        + "10\n8\n63\n3\n20\n9\n99\n0\n0\nENDSEC\n0\nEOF\n";
    t.expect(!interleavedMPolygonReader.readAscii(
                 &interleavedMPolygonCapture, false, interleavedMPolygon)
                 && interleavedMPolygonCapture.hatchCount == 0u,
             "MPOLYGON subclass fields cannot split an OCS coordinate pair");

    FuzzInterface completeMPolygonCapture;
    dxfRW completeMPolygonReader("");
    std::string completeMPolygon = mpolygonSeedPrefix
        + "10\n8\n20\n9\n63\n3\n99\n0\n0\nENDSEC\n0\nEOF\n";
    t.expect(completeMPolygonReader.readAscii(
                 &completeMPolygonCapture, false, completeMPolygon)
                 && completeMPolygonCapture.hatchCount == 1u,
             "MPOLYGON accepts a complete OCS pair before its fill-color trailer");

    const auto makeMPolygon = [](int closed, int annotated, const char* xdir) {
        return std::string(
            "0\nSECTION\n2\nENTITIES\n0\nMPOLYGON\n5\n709\n8\n0\n"
            "100\nAcDbEntity\n100\nAcDbMPolygon\n"
            "10\n0\n20\n0\n30\n0\n210\n0\n220\n0\n230\n1\n"
            "2\nSOLID\n70\n1\n71\n0\n91\n1\n"
            "92\n2\n72\n0\n73\n")
            + std::to_string(closed)
            + "\n93\n1\n10\n1\n20\n2\n97\n0\n76\n1\n73\n"
            + std::to_string(annotated)
            + "\n78\n0\n" + xdir + "99\n0\n0\nENDSEC\n0\nEOF\n";
    };
    const auto preservesMPolygonFlags = [&t, &makeMPolygon](
            int closed, int annotated, const char* description) {
        FuzzInterface capture;
        dxfRW reader("");
        std::string input = makeMPolygon(closed, annotated,
            "11\n0.25\n21\n-0.5\n");
        const bool read = reader.readAscii(&capture, false, input);
        bool closedFlag = false;
        if (capture.lastMPolygon.looplist.size() == 1u
            && !capture.lastMPolygon.looplist.front()->objlist.empty()) {
            const auto boundary = std::dynamic_pointer_cast<DRW_LWPolyline>(
                capture.lastMPolygon.looplist.front()->objlist.front());
            closedFlag = boundary && (boundary->flags & 1) != 0;
        }
        t.expect(read && capture.mpolygonCount == 1u
                     && capture.lastMPolygon.annotatedBoundary == annotated
                     && closedFlag == (closed != 0)
                     && capture.lastMPolygon.xDirX == 0.25
                     && capture.lastMPolygon.xDirY == -0.5,
                 description);
    };
    preservesMPolygonFlags(1, 0,
        "MPOLYGON annotation zero preserves a closed boundary and x direction");
    preservesMPolygonFlags(0, 1,
        "MPOLYGON annotation one does not close an open boundary");

    for (const auto& malformedExtension : {
             std::make_pair(2, "78\n0\n"),
             std::make_pair(0, "11\n0.25\n99\n0\n")}) {
        FuzzInterface capture;
        dxfRW reader("");
        std::string input = makeMPolygon(1, malformedExtension.first,
            malformedExtension.second);
        t.expect(!reader.readAscii(&capture, false, input)
                     && capture.mpolygonCount == 0u,
                 "MPOLYGON rejects invalid annotation and incomplete x-direction");
    }
}

static void testMLeaderDxfScopedCoordinateControls(TestContext& t) {
    for (const bool binary : {false, true}) {
        const auto makeWire = [binary](bool overrun) {
            std::ostringstream wire(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&wire))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&wire));
            bool ok = writer->writeString(300, "CONTEXT_DATA{")
                && writer->writeBool(290, false)
                && writer->writeString(302, "LEADER{")
                && writer->writeString(304, "LEADER_LINE{")
                // Preserve the order within each repeated component array;
                // only distinct X/Y/Z group codes are grouped separately.
                && writer->writeDouble(20, 11.0)
                && writer->writeDouble(20, 21.0)
                && writer->writeDouble(30, 12.0)
                && writer->writeDouble(30, 22.0);
            if (overrun)
                ok = ok && writer->writeDouble(20, 31.0);
            ok = ok && writer->writeDouble(10, 10.0)
                && writer->writeDouble(10, 20.0)
                && writer->writeString(305, "}")
                && writer->writeString(303, "}")
                && writer->writeString(301, "}")
                && writer->writeInt16(270, 7);
            writer.reset();
            return ok ? wire.str() : std::string{};
        };
        const auto parseWire = [binary](const std::string& bytes,
                                        ExposedMLeader& output) {
            std::istringstream input(bytes,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            int code = 0;
            while (reader->readRec(&code))
                if (!output.parseCode(code, reader))
                    return false;
            return true;
        };
        ExposedMLeader reordered;
        const bool reorderedOk = parseWire(makeWire(false), reordered);
        bool pointMatches = false;
        if (reordered.context.roots.size() == 1u) {
            const auto& lines = reordered.context.roots.front().leaderLines;
            pointMatches = lines.size() == 1u
                && lines.front().points.size() == 2u
                && lines.front().points[0].x == 10.0
                && lines.front().points[0].y == 11.0
                && lines.front().points[0].z == 12.0
                && lines.front().points[1].x == 20.0
                && lines.front().points[1].y == 21.0
                && lines.front().points[1].z == 22.0;
        }
        t.expect(reorderedOk && pointMatches
                     && reordered.isDxfContextClosed()
                     && reordered.classVersion == 7u,
                 std::string("MULTILEADER repeated scoped vertices assemble by code in ")
                     + (binary ? "Binary" : "ASCII")
                     + " and leave the following entity-level field intact");
        ExposedMLeader excessComponent;
        t.expect(!parseWire(makeWire(true), excessComponent),
                 std::string("MULTILEADER rejects excess scoped vertex component in ")
                     + (binary ? "Binary" : "ASCII"));
    }

}

static void testMLeaderDxfContentRetentionMatrix(TestContext& t) {
    // This is a representational-retention matrix, not a producer-validity
    // matrix: the Autodesk code tables identify the content-type and context
    // flags separately but do not enumerate every legal tuple. Exercise all
    // modeled values without promoting any combination to supported output.
    const auto sameCoord = [](const DRW_Coord &actual,
                              const DRW_Coord &expected) {
      return actual.x == expected.x && actual.y == expected.y &&
             actual.z == expected.z;
    };
    for (const std::uint16_t contentType :
         {std::uint16_t{0}, std::uint16_t{1}, std::uint16_t{2}}) {
      for (unsigned int flagMask = 0; flagMask < 4u; ++flagMask) {
        for (const bool hasLeaderRoot : {false, true}) {
          for (const bool binary : {false, true}) {
            DRW_MLeader matrixSource;
            matrixSource.styleContentType = contentType;
            matrixSource.context.hasTextContents = (flagMask & 1u) != 0;
            matrixSource.context.hasContentsBlock = (flagMask & 2u) != 0;
            matrixSource.context.flowDirection = 6;
            matrixSource.context.contentBasePoint = DRW_Coord{1.25, -2.5, 3.75};
            if (matrixSource.context.hasTextContents) {
              matrixSource.context.textLabel = "matrix text";
              matrixSource.context.textNormal = DRW_Coord{0.0, 0.0, 1.0};
              matrixSource.context.textLocation = DRW_Coord{4.25, -5.5, 6.75};
              matrixSource.context.textDirection = DRW_Coord{-0.25, 0.5, 0.75};
            }
            if (matrixSource.context.hasContentsBlock) {
              matrixSource.context.blockNormal = DRW_Coord{0.0, 1.0, 0.0};
              matrixSource.context.blockLocation = DRW_Coord{7.25, -8.5, 9.75};
              matrixSource.context.blockScale = DRW_Coord{1.5, 2.5, 3.5};
              matrixSource.context.blockRotation = 0.625;
              for (std::size_t i = 0;
                   i < matrixSource.context.blockTransform.size(); ++i)
                matrixSource.context.blockTransform[i] =
                    static_cast<double>(i + 1u) * 0.5;
            }
            DRW_MLeaderRoot matrixRoot;
            matrixRoot.connectionPoint = DRW_Coord{10.25, -11.5, 12.75};
            matrixRoot.direction = DRW_Coord{0.0, 1.0, 0.0};
            DRW_MLeaderLeaderLine matrixLine;
            matrixLine.points.emplace_back(DRW_Coord{13.25, -14.5, 15.75});
            matrixRoot.leaderLines.push_back(matrixLine);
            if (hasLeaderRoot)
              matrixSource.context.roots.push_back(matrixRoot);

            std::ostringstream matrixOutput;
            dxfRW matrixWriter("");
            matrixWriter.version = DRW::AC1027;
            matrixWriter.binFile = binary;
            matrixWriter.writer =
                binary ? std::unique_ptr<dxfWriter>(
                             std::make_unique<dxfWriterBinary>(&matrixOutput))
                       : std::unique_ptr<dxfWriter>(
                             std::make_unique<dxfWriterAscii>(&matrixOutput));
            const bool written =
                matrixWriter.writeMultiLeader(&matrixSource) &&
                matrixWriter.writer->writeString(0, "WIRE_END");

            std::stringstream matrixWire(matrixOutput.str(),
                                         std::ios::in | std::ios::out |
                                             std::ios::binary);
            std::unique_ptr<dxfReader> matrixReader =
                binary ? std::unique_ptr<dxfReader>(
                             std::make_unique<dxfReaderBinary>(&matrixWire))
                       : std::unique_ptr<dxfReader>(
                             std::make_unique<dxfReaderAscii>(&matrixWire));
            ExposedMLeader matrixParsed;
            int matrixCode = 0;
            bool matrixParseOk = true;
            bool sawEntity = false;
            bool sawSentinel = false;
            while (matrixReader->readRec(&matrixCode)) {
              if (matrixCode == 0) {
                const std::string marker = matrixReader->getString();
                if (!sawEntity) {
                  sawEntity = marker == "MULTILEADER";
                  if (!sawEntity)
                    matrixParseOk = false;
                  continue;
                }
                sawSentinel = marker == "WIRE_END";
                break;
              }
              matrixParseOk =
                  matrixParsed.parseCode(matrixCode, matrixReader) &&
                  matrixParseOk;
            }
            bool matrixFieldsPreserved =
                matrixParsed.styleContentType == contentType &&
                matrixParsed.isDxfContextClosed() &&
                matrixParsed.context.hasTextContents ==
                    matrixSource.context.hasTextContents &&
                matrixParsed.context.hasContentsBlock ==
                    matrixSource.context.hasContentsBlock &&
                matrixParsed.context.flowDirection == 6u &&
                sameCoord(matrixParsed.context.contentBasePoint,
                          matrixSource.context.contentBasePoint) &&
                matrixParsed.context.roots.size() == (hasLeaderRoot ? 1u : 0u);
            if (hasLeaderRoot) {
              matrixFieldsPreserved =
                  matrixFieldsPreserved &&
                  sameCoord(matrixParsed.context.roots.front().connectionPoint,
                            matrixRoot.connectionPoint) &&
                  sameCoord(matrixParsed.context.roots.front().direction,
                            matrixRoot.direction) &&
                  matrixParsed.context.roots.front().leaderLines.size() == 1u &&
                  matrixParsed.context.roots.front()
                          .leaderLines.front()
                          .points.size() == 1u &&
                  sameCoord(matrixParsed.context.roots.front()
                                .leaderLines.front()
                                .points.front(),
                            matrixLine.points.front());
            }
            if (matrixSource.context.hasTextContents) {
              matrixFieldsPreserved =
                  matrixFieldsPreserved &&
                  matrixParsed.context.textLabel ==
                      matrixSource.context.textLabel &&
                  sameCoord(matrixParsed.context.textNormal,
                            matrixSource.context.textNormal) &&
                  sameCoord(matrixParsed.context.textLocation,
                            matrixSource.context.textLocation) &&
                  sameCoord(matrixParsed.context.textDirection,
                            matrixSource.context.textDirection);
            } else {
              matrixFieldsPreserved =
                  matrixFieldsPreserved &&
                  matrixParsed.context.textLabel.empty() &&
                  matrixParsed.context.textStyleHandle.ref == 0;
            }
            if (matrixSource.context.hasContentsBlock) {
              matrixFieldsPreserved =
                  matrixFieldsPreserved &&
                  sameCoord(matrixParsed.context.blockNormal,
                            matrixSource.context.blockNormal) &&
                  sameCoord(matrixParsed.context.blockLocation,
                            matrixSource.context.blockLocation) &&
                  sameCoord(matrixParsed.context.blockScale,
                            matrixSource.context.blockScale) &&
                  matrixParsed.context.blockRotation ==
                      matrixSource.context.blockRotation &&
                  matrixParsed.context.blockTransform ==
                      matrixSource.context.blockTransform;
            } else {
              matrixFieldsPreserved =
                  matrixFieldsPreserved &&
                  matrixParsed.context.blockTableRecordHandle.ref == 0;
            }
            t.expect(written && matrixParseOk && sawEntity && sawSentinel &&
                         matrixFieldsPreserved,
                     "generated MLEADER content-axis tuple preserves distinct "
                     "modeled fields and framing");
          }
        }
      }
    }

}

void testMLeaderDxfContextRoundTrip(TestContext& t) {
    DRW_MLeader source;
    source.handle = 0xA100u;
    source.layer = "0";
    source.styleHandle.ref = 0xA101u;
    source.leaderLineTypeHandle.ref = 0xA102u;
    source.arrowHeadHandle.ref = 0xA103u;
    source.styleTextStyleHandle.ref = 0xA104u;
    source.styleBlockHandle.ref = 0xA105u;
    source.styleContentType = 1;
    source.styleBlockScale = DRW_Coord{2.0, 3.0, 4.0};
    source.classVersion = 7;
    source.context.hasTextContents = true;
    source.context.contentBasePoint = DRW_Coord{2.25, -3.5, 4.75};
    source.context.textLabel = "context text";
    source.context.textNormal = DRW_Coord{0.25, -0.5, 0.75};
    source.context.textStyleHandle.ref = 0xA106u;
    source.context.textLocation = DRW_Coord{5.25, -6.5, 7.75};
    source.context.textDirection = DRW_Coord{-0.125, 0.25, 1.0};
    source.context.hasContentsBlock = true;
    source.context.blockTableRecordHandle.ref = 0xA107u;
    source.context.blockNormal = DRW_Coord{0.0, 0.0, -1.0};
    source.context.blockLocation = DRW_Coord{8.25, -9.5, 10.75};
    source.context.blockScale = DRW_Coord{1.5, 2.5, 3.5};
    source.context.blockRotation = 0.75;
    source.context.basePoint = DRW_Coord{11.25, -12.5, 13.75};
    source.context.baseDirection = DRW_Coord{0.0, 1.0, 0.0};
    source.context.baseVertical = DRW_Coord{1.0, 0.0, 0.0};
    for (std::size_t i = 0; i < source.context.blockTransform.size(); ++i)
        source.context.blockTransform[i] = static_cast<double>(i + 1u);

    DRW_MLeaderRoot root;
    root.connectionPoint = DRW_Coord{1.0, 2.0, 3.0};
    root.direction = DRW_Coord{0.0, 1.0, 0.0};
    root.breaks.emplace_back(DRW_Coord{4.0, 5.0, 6.0},
                             DRW_Coord{7.0, 8.0, 9.0});
    DRW_MLeaderLeaderLine line;
    line.points.emplace_back(DRW_Coord{10.0, 11.0, 12.0});
    line.breaks.emplace_back(DRW_Coord{13.0, 14.0, 15.0},
                             DRW_Coord{16.0, 17.0, 18.0});
    line.lineTypeHandle.ref = 0xA108u;
    line.arrowHandle.ref = 0xA109u;
    root.leaderLines.push_back(line);
    source.context.roots.push_back(root);

    std::ostringstream output;
    dxfRW writerOwner("");
    writerOwner.version = DRW::AC1027;
    writerOwner.binFile = false;
    writerOwner.writer = std::make_unique<dxfWriterAscii>(&output);
    t.expect(writerOwner.writeMultiLeader(&source),
             "MULTILEADER DXF writer accepts nested context payload");
    const std::string encoded = output.str();
    t.expect(encoded.find("302\nLEADER{\n") != std::string::npos
                 && encoded.find("304\nLEADER_LINE{\n") != std::string::npos
                 && encoded.find(" 12\n4\n") != std::string::npos
                 && encoded.find("340\nA106\n") != std::string::npos
                 && encoded.find(" 47\n1\n") != std::string::npos
                 && encoded.find(" 10\n2\n") != std::string::npos
                 && encoded.find("270\n") != std::string::npos,
             "MULTILEADER DXF writer emits nested breaks handles and transform");

    std::stringstream records(encoded);
    std::unique_ptr<dxfReader> reader =
        std::make_unique<dxfReaderAscii>(&records);
    ExposedMLeader parsed;
    int code = 0;
    bool parseOk = true;
    while (reader->readRec(&code)) {
        if (code == 0)
            continue;
        parseOk = parsed.parseCode(code, reader) && parseOk;
    }
    t.expect(parseOk && parsed.isDxfContextClosed()
                 && parsed.context.roots.size() == 1u
                 && parsed.context.roots.front().breaks.size() == 1u
                 && parsed.context.roots.front().leaderLines.size() == 1u,
             "MULTILEADER DXF parser closes and retains nested context");
    if (parseOk && parsed.context.roots.size() == 1u
        && parsed.context.roots.front().leaderLines.size() == 1u) {
        const DRW_MLeaderRoot& parsedRoot = parsed.context.roots.front();
        const DRW_MLeaderLeaderLine& parsedLine =
            parsedRoot.leaderLines.front();
        t.expect(parsed.context.contentBasePoint.x == 2.25
                     && parsed.context.contentBasePoint.y == -3.5
                     && parsed.context.contentBasePoint.z == 4.75
                     && parsed.context.textNormal.x == 0.25
                     && parsed.context.textNormal.y == -0.5
                     && parsed.context.textNormal.z == 0.75
                     && parsed.context.textLocation.x == 5.25
                     && parsed.context.textLocation.y == -6.5
                     && parsed.context.textLocation.z == 7.75
                     && parsed.context.textDirection.x == -0.125
                     && parsed.context.textDirection.y == 0.25
                     && parsed.context.textDirection.z == 1.0
                     && parsed.context.blockNormal.z == -1.0
                     && parsed.context.blockLocation.x == 8.25
                     && parsed.context.blockLocation.y == -9.5
                     && parsed.context.blockLocation.z == 10.75
                     && parsed.context.blockScale.x == 1.5
                     && parsed.context.blockScale.y == 2.5
                     && parsed.context.blockScale.z == 3.5
                     && parsed.context.blockRotation == 0.75
                     && parsed.context.basePoint.x == 11.25
                     && parsed.context.basePoint.y == -12.5
                     && parsed.context.basePoint.z == 13.75
                     && parsed.context.baseDirection.y == 1.0
                     && parsed.context.baseVertical.x == 1.0
                     && parsed.context.blockTransform
                            == source.context.blockTransform
                     && parsedRoot.connectionPoint.x == 1.0
                     && parsedRoot.connectionPoint.y == 2.0
                     && parsedRoot.connectionPoint.z == 3.0
                     && parsedRoot.direction.y == 1.0
                     && parsedLine.points.front().x == 10.0
                     && parsedLine.points.front().y == 11.0
                     && parsedLine.points.front().z == 12.0
                     && parsedRoot.breaks.front().first.x == 4.0
                     && parsedRoot.breaks.front().second.z == 9.0
                     && parsedLine.breaks.front().first.y == 14.0
                     && parsedLine.breaks.front().second.z == 18.0
                     && parsedLine.lineTypeHandle.ref == 0xA108u
                     && parsedLine.arrowHandle.ref == 0xA109u
                     && parsed.context.textStyleHandle.ref == 0xA106u
                     && parsed.context.blockTableRecordHandle.ref == 0xA107u
                     && parsed.context.blockTransform[15] == 16.0
                     && parsed.styleHandle.ref == 0xA101u
                     && parsed.styleBlockScale.x == 2.0
                     && parsed.styleBlockScale.z == 4.0
                     && parsed.classVersion == 7,
                     "MULTILEADER DXF round-trip preserves geometry handles and matrix");
    }

    testMLeaderDxfScopedCoordinateControls(t);
    testMLeaderDxfContentRetentionMatrix(t);

    DRW_MLeader invalid = source;
    invalid.context.roots.resize(DRW_MLeader::kMaxRoots + 1u);
    std::ostringstream rejectedOutput;
    dxfRW rejectingOwner("");
    rejectingOwner.version = DRW::AC1027;
    rejectingOwner.binFile = false;
    rejectingOwner.writer = std::make_unique<dxfWriterAscii>(&rejectedOutput);
    t.expect(!rejectingOwner.writeMultiLeader(&invalid)
                 && rejectedOutput.str().empty(),
             "MULTILEADER DXF writer rejects oversized context transactionally");

    DRW_MLeader legacy = source;
    legacy.styleContentType = 2;
    DRW_MLeader::ArrowHeadEntry arrow;
    arrow.isDefault = false;
    arrow.handle.ref = 0xA10Au;
    arrow.dxfIndex = 0;
    arrow.hasDxfIndex = true;
    legacy.arrowHeads.push_back(arrow);
    DRW_MLeader::BlockLabelEntry label;
    label.attDefHandle.ref = 0xA10Bu;
    label.labelText = "legacy label";
    label.uiIndex = 3;
    label.width = 12.5;
    legacy.blockLabels.push_back(label);
    std::ostringstream legacyOutput;
    dxfRW legacyOwner("");
    legacyOwner.version = DRW::AC1021;
    legacyOwner.binFile = false;
    legacyOwner.writer = std::make_unique<dxfWriterAscii>(&legacyOutput);
    t.expect(legacyOwner.writeMultiLeader(&legacy),
             "AC1021 MULTILEADER writer accepts legacy arrays");
    std::stringstream legacyRecords(legacyOutput.str());
    std::unique_ptr<dxfReader> legacyReader =
        std::make_unique<dxfReaderAscii>(&legacyRecords);
    ExposedMLeader parsedLegacy;
    parseOk = true;
    while (legacyReader->readRec(&code)) {
        if (code == 0)
            continue;
        parseOk = parsedLegacy.parseCode(code, legacyReader) && parseOk;
    }
    t.expect(parseOk && parsedLegacy.arrowHeads.size() == 1u
                 && parsedLegacy.arrowHeads.front().isDefault
                 && parsedLegacy.arrowHeads.front().hasDxfIndex
                 && parsedLegacy.arrowHeads.front().dxfIndex == 0
                 && parsedLegacy.arrowHeads.front().handle.ref == 0xA10Au
                 && parsedLegacy.blockLabels.size() == 1u
                 && parsedLegacy.blockLabels.front().attDefHandle.ref == 0xA10Bu
                 && parsedLegacy.blockLabels.front().labelText == "legacy label"
                 && parsedLegacy.blockLabels.front().uiIndex == 3
                 && parsedLegacy.blockLabels.front().width == 12.5,
             "AC1021 MULTILEADER round-trip preserves legacy arrays");

    const std::vector<std::pair<std::int32_t, std::uint32_t>> arrowIndexCases{
        {7, 0xA10Du}, {0, 0xA10Au}, {2, 0xA10Cu}};
    for (const bool binary : {false, true}) {
        DRW_MLeader indexed = source;
        indexed.arrowHeads.clear();
        for (const auto& expected : arrowIndexCases) {
            DRW_MLeader::ArrowHeadEntry entry;
            entry.isDefault = false;
            entry.dxfIndex = expected.first;
            entry.hasDxfIndex = true;
            entry.handle.ref = expected.second;
            indexed.arrowHeads.push_back(entry);
        }
        std::ostringstream indexedOutput(std::ios::out | std::ios::binary);
        dxfRW indexedOwner("");
        indexedOwner.version = DRW::AC1021;
        indexedOwner.binFile = binary;
        indexedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&indexedOutput))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&indexedOutput));
        const bool wroteIndices = indexedOwner.writeMultiLeader(&indexed);
        const bool wroteIndexSentinel = wroteIndices
            && indexedOwner.writer->writeString(0, "FOLLOWING");

        std::istringstream indexedInput(indexedOutput.str(),
                                        std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> indexedReader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&indexedInput))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&indexedInput));
        ExposedMLeader parsedIndices;
        std::vector<int> arrowHeadWireCodes;
        bool parsedIndicesOk = true;
        bool sawIndexSentinel = false;
        while (indexedReader->readRec(&code)) {
            const std::string rawValue = indexedReader->getRawValue();
            if (code == 94 || code == 345)
                arrowHeadWireCodes.push_back(code);
            if (code == 0 && rawValue == "FOLLOWING") {
                sawIndexSentinel = true;
                break;
            }
            if (code == 0)
                continue;
            parsedIndicesOk = parsedIndices.parseCode(code, indexedReader)
                && parsedIndicesOk;
        }
        std::vector<int> expectedArrowHeadWireCodes;
        for (std::size_t i = 0; i < arrowIndexCases.size(); ++i) {
            expectedArrowHeadWireCodes.push_back(94);
            expectedArrowHeadWireCodes.push_back(345);
        }
        bool indexedValuesPreserved =
            parsedIndices.arrowHeads.size() == arrowIndexCases.size();
        for (std::size_t i = 0; indexedValuesPreserved
             && i < arrowIndexCases.size(); ++i) {
            const DRW_MLeader::ArrowHeadEntry& actual =
                parsedIndices.arrowHeads[i];
            indexedValuesPreserved = actual.hasDxfIndex
                && actual.dxfIndex == arrowIndexCases[i].first
                && actual.handle.ref == arrowIndexCases[i].second
                && actual.isDefault;
        }
        t.expect(wroteIndices && wroteIndexSentinel,
                 "MLEADER indexed arrowheads write and retain following-record sentinel");
        t.expect(parsedIndicesOk && sawIndexSentinel,
                 "MLEADER indexed arrowheads parse through following-record sentinel");
        t.expect(arrowHeadWireCodes == expectedArrowHeadWireCodes,
                 "MLEADER arrowhead index/handle tags retain raw wire order");
        t.expect(indexedValuesPreserved,
                 "MLEADER arrowhead index presence and distinct handles survive parse");

        ExposedMLeader copiedIndices = parsedIndices;
        t.expect(copiedIndices.arrowHeads.size() == arrowIndexCases.size()
                     && copiedIndices.arrowHeads[0].hasDxfIndex
                     && copiedIndices.arrowHeads[0].dxfIndex == 7,
                 "MLEADER copy preserves DXF arrowhead index presence and value");
        copiedIndices.resetForTest();
        t.expect(copiedIndices.arrowHeads.empty(),
                 "MLEADER reset clears DXF arrowhead index entries");
    }

    DRW_MLeader unresolvedArrowIndex = source;
    DRW_MLeader::ArrowHeadEntry unresolvedEntry;
    unresolvedEntry.isDefault = false;
    unresolvedEntry.handle.ref = 0xA10Du;
    unresolvedArrowIndex.arrowHeads.push_back(unresolvedEntry);
    std::ostringstream unresolvedArrowOutput;
    dxfRW unresolvedArrowOwner("");
    unresolvedArrowOwner.version = DRW::AC1021;
    unresolvedArrowOwner.writer =
        std::make_unique<dxfWriterAscii>(&unresolvedArrowOutput);
    t.expect(!unresolvedArrowOwner.writeMultiLeader(&unresolvedArrowIndex)
                 && unresolvedArrowOutput.str().empty()
                 && unresolvedArrowOwner.getLastDiagnostic().code
                        == "unrepresentable-mleader-arrowhead-index",
             "DWG-style default flags refuse DXF conversion before publication");

    DRW_MLeader modernArrowTarget = source;
    modernArrowTarget.arrowHeads.push_back(arrow);
    std::ostringstream modernArrowOutput;
    dxfRW modernArrowOwner("");
    modernArrowOwner.version = DRW::AC1027;
    modernArrowOwner.writer =
        std::make_unique<dxfWriterAscii>(&modernArrowOutput);
    t.expect(!modernArrowOwner.writeMultiLeader(&modernArrowTarget)
                 && modernArrowOutput.str().empty()
                 && modernArrowOwner.getLastDiagnostic().code
                        == "unrepresentable-mleader-arrowhead-index",
             "legacy arrowhead index array refuses an unrepresented modern DXF target");

    DRW_MLeader oversizedLegacy = legacy;
    oversizedLegacy.arrowHeads.resize(DRW_MLeader::kMaxLeaderLines + 1u);
    std::ostringstream oversizedLegacyOutput;
    dxfRW oversizedLegacyOwner("");
    oversizedLegacyOwner.version = DRW::AC1021;
    oversizedLegacyOwner.binFile = false;
    oversizedLegacyOwner.writer =
        std::make_unique<dxfWriterAscii>(&oversizedLegacyOutput);
    t.expect(!oversizedLegacyOwner.writeMultiLeader(&oversizedLegacy)
                 && oversizedLegacyOutput.str().empty(),
             "AC1021 MULTILEADER writer rejects oversized legacy arrays");

    constexpr std::size_t maxMLeaderStringBytes = 16u * 1024u * 1024u;
    DRW_MLeader oversizedContextText = source;
    oversizedContextText.context.textLabel.assign(maxMLeaderStringBytes + 1u,
                                                   'x');
    std::ostringstream oversizedContextTextOutput;
    dxfRW oversizedContextTextOwner("");
    oversizedContextTextOwner.version = DRW::AC1027;
    oversizedContextTextOwner.binFile = false;
    oversizedContextTextOwner.writer =
        std::make_unique<dxfWriterAscii>(&oversizedContextTextOutput);
    t.expect(!oversizedContextTextOwner.writeMultiLeader(
                  &oversizedContextText)
                 && oversizedContextTextOutput.str().empty(),
             "MULTILEADER writer rejects oversized context text transactionally");

    DRW_MLeader oversizedBlockLabel = legacy;
    oversizedBlockLabel.blockLabels.front().labelText.assign(
        maxMLeaderStringBytes + 1u, 'y');
    std::ostringstream oversizedBlockLabelOutput;
    dxfRW oversizedBlockLabelOwner("");
    oversizedBlockLabelOwner.version = DRW::AC1021;
    oversizedBlockLabelOwner.binFile = false;
    oversizedBlockLabelOwner.writer =
        std::make_unique<dxfWriterAscii>(&oversizedBlockLabelOutput);
    t.expect(!oversizedBlockLabelOwner.writeMultiLeader(
                  &oversizedBlockLabel)
                 && oversizedBlockLabelOutput.str().empty(),
             "AC1021 MULTILEADER writer rejects oversized block-label text");

    for (const bool binary : {false, true}) {
        for (const bool textBranch : {true, false}) {
            std::stringstream wire(std::ios::in | std::ios::out
                                   | std::ios::binary);
            std::unique_ptr<dxfWriter> wireWriter = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&wire))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&wire));
            const bool wireWritten =
                wireWriter->writeString(300, "CONTEXT_DATA{")
                && wireWriter->writeDouble(40, 1.0)
                && wireWriter->writeBool(290, false)
                && (textBranch
                        ? wireWriter->writeString(304, "unflagged text")
                        : wireWriter->writeBool(296, false)
                              && wireWriter->writeString(341, "A10B"));
            t.expect(wireWritten,
                     "MLEADER malformed branch control is generated");
            wireWriter.reset();
            wire.seekg(0);

            std::unique_ptr<dxfReader> wireReader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&wire))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&wire));
            ExposedMLeader malformed;
            int wireCode = 0;
            bool accepted = true;
            while (wireReader->readRec(&wireCode)) {
                if (!malformed.parseCode(wireCode, wireReader)) {
                    accepted = false;
                    break;
                }
            }
            const bool noPartialBranch = textBranch
                ? malformed.context.textLabel.empty()
                      && malformed.context.textStyleHandle.ref == 0
                : malformed.context.blockTableRecordHandle.ref == 0;
            t.expect(!accepted && noPartialBranch,
                     textBranch
                         ? "MLEADER rejects MTEXT payload under a false 290 flag"
                         : "MLEADER rejects BLOCK handle under a false 296 flag");
        }
    }
}

// The linetype dash shape flag is a 4-bit field, and every validator has to
// agree on that.
//
// DRW_LType::parseDwg bounded it at 0x07 while the DXF read path and
// validatePayloadFields both bound it at 0x0F -- and parseDwg calls the latter
// itself at the end, so it rejected mid-parse a value it would have accepted on
// the way out. Rejecting one entry fails the LTYPE table, and a failed table
// aborts the table phase, so a single such dash blacks out the whole drawing.
//
// The interesting path is the DWG parser, so this writes the file it needs
// rather than waiting for a fixture to carry one: none of the tracked DWG
// fixtures has a complex linetype, which is exactly why this went unnoticed.
void testLinetypeDashFlagIsFourBits(TestContext& t) {
    // A two-dash pattern whose second dash embeds text and carries 0x0A --
    // within the four bits the format allows, above the three parseDwg read.
    constexpr int kDashFlags = 0x0A;

    struct DashFlagWriter final : public FuzzInterface {
        explicit DashFlagWriter(dwgRW* target) : writer(target) {}
        void writeLTypes() override {
            DRW_LType lineType;
            lineType.name = "GAS_LINE";
            lineType.desc = "gas line ---- GAS ---- GAS ----";
            lineType.size = 2;
            lineType.length = 1.5;
            lineType.path = {1.0, -0.5};

            DRW_LTypeSegment dash;
            dash.length = 1.0;
            lineType.segments.push_back(dash);

            DRW_LTypeSegment embeddedText;
            embeddedText.length = -0.5;
            embeddedText.shapeFlags = kDashFlags;
            embeddedText.text = "GAS";
            lineType.segments.push_back(embeddedText);

            // update() is protected, so the derived fields are set by hand.
            addLTypeSucceeded = writer->addLType(&lineType);
        }
        dwgRW* writer;
        bool addLTypeSucceeded {false};
    };

    struct DashFlagReader final : public FuzzInterface {
        void addLType(const DRW_LType& data) override {
            lineTypes.push_back(data);
        }
        std::vector<DRW_LType> lineTypes;
    };

    const std::filesystem::path path = std::filesystem::temp_directory_path()
                                       / "libdxfrw-ltype-dash-flags.dwg";
    std::error_code ignored;
    std::filesystem::remove(path, ignored);

    dwgRW writer(path.string().c_str());
    DashFlagWriter writeInterface(&writer);
    const bool wrote = writer.write(&writeInterface, DRW::AC1015, false);
    t.expect(wrote && writeInterface.addLTypeSucceeded,
             "a linetype with a 4-bit dash flag can be written");

    dwgRW reader(path.string().c_str());
    DashFlagReader readInterface;
    const bool read = reader.read(&readInterface, false);
    t.expect(read && reader.getError() == DRW::BAD_NONE,
             "reading it back succeeds: before the fix the LTYPE table failed "
             "and took the rest of the drawing with it");

    const auto entry = std::find_if(readInterface.lineTypes.cbegin(),
                                    readInterface.lineTypes.cend(),
                                    [](const DRW_LType& candidate) {
                                        return candidate.name == "GAS_LINE";
                                    });
    t.expect(entry != readInterface.lineTypes.cend(),
             "the complex linetype survives the round trip");
    if (entry != readInterface.lineTypes.cend()) {
        t.expect(entry->segments.size() == 2,
                 "both dashes come back");
        if (entry->segments.size() == 2) {
            t.expect(entry->segments[1].shapeFlags == kDashFlags,
                     "the dash flag comes back unchanged, not clamped");
            t.expect(entry->segments[1].text == "GAS",
                     "the text the flag describes comes back with it");
        }
    }

    std::filesystem::remove(path, ignored);

    // The bound itself, checked directly. Same wrapper idiom the parser-state
    // cases above use: the validators are protected, and exposing one locally
    // does not widen the installed API.
    class ExposedLType : public DRW_LType {
    public:
        using DRW_LType::validatePayloadFields;
    };

    auto lineTypeWithDashFlag = [](int shapeFlags) {
        ExposedLType lineType;
        lineType.name = "GAS_LINE";
        DRW_LTypeSegment segment;
        segment.length = 1.0;
        segment.shapeFlags = shapeFlags;
        lineType.segments.push_back(segment);
        // size counts the dashes, and path carries one length per dash.
        lineType.path.push_back(segment.length);
        lineType.size = static_cast<int>(lineType.segments.size());
        return lineType;
    };

    t.expect(lineTypeWithDashFlag(0x0F).validatePayloadFields(),
             "0x0F, the widest legal value, is accepted");
    t.expect(!lineTypeWithDashFlag(0x10).validatePayloadFields(),
             "0x10 is out of range and still rejected");
    t.expect(!lineTypeWithDashFlag(-1).validatePayloadFields(),
             "a negative dash flag is still rejected");
}
// Proxy payload codes belong to the proxy subclass, not to the whole record.
//
// A proxy record may carry further 100 subclass markers whose fields reuse the
// payload codes -- ODA writes an inline AcDbEvalGraph for dynamic blocks, in
// which 92 and 93 repeat many times. Interpreting those as proxy payload made
// the second 92 look like a duplicate primary byte size and failed the whole
// file with BAD_CODE_PARSED.
void testProxyPayloadCodesAreScopedToTheProxySubclass(TestContext& t) {
    FuzzInterface interface_;
    dxfRW reader(nullptr);
    std::string content =
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nACAD_PROXY_OBJECT\n5\n2F0\n330\n2\n"
        "100\nAcDbProxyObject\n"
        "90\n500\n91\n1\n"
        // A second subclass inside the same record, whose own fields reuse the
        // proxy payload codes.
        "100\nAcDbEvalGraph\n"
        "92\n100\n93\n22\n92\n200\n93\n33\n"
        // Group 94 is not a proxy-object-ID terminator in this other
        // subclass; its nonzero value remains opaque too.
        "94\n17\n"
        "0\nENDSEC\n0\nEOF\n";
    t.expect(reader.readAscii(&interface_, false, content),
             "a proxy record carrying an inline AcDbEvalGraph reads");
    t.expect(interface_.proxyObjectCount == 1u,
             "the proxy object still reaches the caller");
    t.expect(interface_.rawObjectCount == 1u,
             "and its raw carrier does too");
}

void testProxySubclassMarkerUsesBorrowedView(TestContext& t) {
    class ProxyCapture final : public FuzzInterface {
    public:
        void addProxyObject(const DRW_ProxyObject& value) override {
            FuzzInterface::addProxyObject(value);
            proxy = value;
        }
        void addRawDxfObject(const DRW_RawDxfObject& value) override {
            FuzzInterface::addRawDxfObject(value);
            raw = value;
        }

        DRW_ProxyObject proxy;
        DRW_RawDxfObject raw;
    };

    const std::string unknownSubclass(32u * 1024u, 'X');
    std::string content =
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nACAD_PROXY_OBJECT\n5\n2F2\n330\n2\n"
        "100\nAcDbProxyObject\n"
        "100\n";
    content += unknownSubclass;
    content += "\n92\n100\n93\n22\n"
               "0\nENDSEC\n0\nEOF\n";

    ProxyCapture interface_;
    dxfRW reader(nullptr);
    t.expect(reader.readAscii(&interface_, false, content),
             "a large unknown proxy subclass marker remains parseable");
    const std::size_t retainedMarkerCount = static_cast<std::size_t>(
        std::count_if(interface_.raw.groups.begin(), interface_.raw.groups.end(),
            [&unknownSubclass](const DRW_Variant& group) {
                return group.code() == 100 && group.c_str() != nullptr
                    && unknownSubclass == group.c_str();
            }));
    t.expect(interface_.proxyObjectCount == 1u
                 && interface_.rawObjectCount == 1u
                 && retainedMarkerCount == 1u,
             "large unknown subclass is retained once and proxy parsing reaches ENDSEC");
}

// The same scoping must not be driven by a 100 that is somebody else's
// application data. Inside a 102 group the code is opaque: honouring it would
// turn payload interpretation back on inside another application's group, and
// the foreign codes that follow would be misread.
void testProxySubclassMarkerIsIgnoredInsideApplicationGroups(TestContext& t) {
    FuzzInterface interface_;
    dxfRW reader(nullptr);
    std::string content =
        "0\nSECTION\n2\nOBJECTS\n"
        "0\nACAD_PROXY_OBJECT\n5\n2F1\n330\n2\n"
        // The record's own subclass is not a proxy one, so payload
        // interpretation is off.
        "100\nAcDbEvalGraph\n"
        "102\n{ACAD_XDICTIONARY\n"
        "100\nAcDbProxyObject\n"
        "102\n}\n"
        // If the marker inside the group had been honoured, these would be read
        // as proxy payload and the second 92 would fail as a duplicate.
        "92\n100\n92\n200\n"
        "0\nENDSEC\n0\nEOF\n";
    t.expect(reader.readAscii(&interface_, false, content),
             "a 100 inside a 102 group does not re-arm proxy payload reading");
    t.expect(interface_.proxyObjectCount == 1u,
             "the record still reaches the caller");
}

void testProxyObjectIdSectionTerminator(TestContext& t) {
    class ProxySectionCapture final : public FuzzInterface {
    public:
        void addProxyEntity(const DRW_ProxyEntity& value) override {
            ++proxyEntityCount;
            proxyEntity = value;
        }
        void addRawDxfEntity(const DRW_RawDxfObject&) override {
            ++rawEntityCount;
        }
        void addProxyObject(const DRW_ProxyObject& value) override {
            ++proxyObjectCount;
            proxyObject = value;
        }
        void addRawDxfObject(const DRW_RawDxfObject&) override {
            ++rawObjectCount;
        }

        std::size_t proxyEntityCount{0};
        std::size_t rawEntityCount{0};
        std::size_t proxyObjectCount{0};
        std::size_t rawObjectCount{0};
        DRW_ProxyEntity proxyEntity;
        DRW_ProxyObject proxyObject;
    };
    using Group = std::pair<int, std::string>;

    const auto makeDxf = [](bool binary, bool entity,
                            const std::vector<Group>& proxyGroups) {
        std::ostringstream stream(std::ios::out | std::ios::binary);
        if (binary) {
            stream << "AutoCAD Binary DXF\r\n";
            stream.put(static_cast<char>(26));
            stream.put('\0');
        }
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
        const auto text = [&](int code, const std::string& value) {
            return writer->writeString(code, value);
        };
        const auto integer = [&](int code, const std::string& value) {
            return writer->writeInt32(code, std::stoi(value));
        };
        const auto isInt32Code = [](int code) {
            return code == 90 || code == 91 || code == 92 || code == 93
                || code == 94 || code == 95;
        };
        bool written = text(0, "SECTION")
            && text(2, entity ? "ENTITIES" : "OBJECTS")
            && text(0, entity ? "ACAD_PROXY_ENTITY" : "ACAD_PROXY_OBJECT")
            && text(5, entity ? "40" : "41")
            && text(330, "2")
            && text(100, entity ? "AcDbProxyEntity" : "AcDbProxyObject")
            && integer(90, entity ? "498" : "499")
            && integer(91, "500");
        for (const Group& group : proxyGroups) {
            if (!written)
                break;
            written = isInt32Code(group.first)
                ? integer(group.first, group.second)
                : text(group.first, group.second);
        }
        written = written && text(0, "ENDSEC") && text(0, "EOF")
            && !writer->hasWriteError();
        return written ? stream.str() : std::string{};
    };

    const auto readDxf = [](bool binary, const std::string& bytes,
                            ProxySectionCapture& capture,
                            std::size_t& caseNumber) {
        if (bytes.empty())
            return false;
        if (!binary) {
            dxfRW reader(nullptr);
            std::string input = bytes;
            return reader.readAscii(&capture, false, input);
        }

        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-proxy-object-id-" + std::to_string(nonce) + "-"
               + std::to_string(caseNumber++) + ".dxf");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{path};
        {
            std::ofstream output(path, std::ios::binary | std::ios::trunc);
            output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            if (!output.good())
                return false;
        }
        const std::string filename = path.string();
        bool read = false;
        {
            dxfRW reader(filename.c_str());
            read = reader.read(&capture, false);
        }
        return read;
    };

    std::size_t caseNumber = 0;
    for (bool binary : {false, true}) {
        for (bool entity : {false, true}) {
            ProxySectionCapture valid;
            const bool validRead = readDxf(binary,
                makeDxf(binary, entity,
                    {{330, "31"}, {340, "32"}, {94, "0"}, {95, "2"}}),
                valid, caseNumber);
            const std::vector<DRW_ProxyObjectIdRef>& validRefs = entity
                ? valid.proxyEntity.m_objectIdRefs
                : valid.proxyObject.m_objectIdRefs;
            const bool validCallbacks = entity
                ? valid.proxyEntityCount == 1u && valid.rawEntityCount == 1u
                    && valid.proxyObjectCount == 0u && valid.rawObjectCount == 0u
                : valid.proxyObjectCount == 1u && valid.rawObjectCount == 1u
                    && valid.proxyEntityCount == 0u && valid.rawEntityCount == 0u;
            const std::string validLabel = std::string("proxy object-ID handles before 94=0 are captured in order (")
                + (binary ? "binary " : "ASCII ")
                + (entity ? "entity)" : "object)");
            t.expect(validRead && validCallbacks && validRefs.size() == 2u
                         && validRefs[0].m_dxfCode == 330
                         && validRefs[0].m_handleCode == 4
                         && validRefs[0].m_handle == 0x31u
                         && validRefs[1].m_dxfCode == 340
                         && validRefs[1].m_handleCode == 5
                         && validRefs[1].m_handle == 0x32u,
                     validLabel.c_str());

            // Keep accepting legacy proxy records that omit 94; the change
            // validates the terminator when present without narrowing the
            // existing reader compatibility profile.
            ProxySectionCapture noTerminator;
            const bool noTerminatorRead = readDxf(binary,
                makeDxf(binary, entity, {{330, "31"}}),
                noTerminator, caseNumber);
            const std::vector<DRW_ProxyObjectIdRef>& unterminatedRefs = entity
                ? noTerminator.proxyEntity.m_objectIdRefs
                : noTerminator.proxyObject.m_objectIdRefs;
            const bool noTerminatorCallback = entity
                ? noTerminator.proxyEntityCount == 1u
                    && noTerminator.rawEntityCount == 1u
                : noTerminator.proxyObjectCount == 1u
                    && noTerminator.rawObjectCount == 1u;
            t.expect(noTerminatorRead && noTerminatorCallback
                         && unterminatedRefs.size() == 1u
                         && unterminatedRefs.front().m_handle == 0x31u,
                     "proxy object-ID capture remains compatible when group 94 is absent");

            const std::vector<Group> payloadGroups = entity
                ? std::vector<Group>{{92, "2"}, {310, "AABB"}, {93, "9"},
                                     {310, "CCDD"}, {94, "0"}}
                : std::vector<Group>{{93, "9"}, {310, "CCDD"}, {94, "0"}};
            ProxySectionCapture payload;
            const bool payloadRead = readDxf(binary,
                makeDxf(binary, entity, payloadGroups), payload, caseNumber);
            const bool payloadMatches = entity
                ? payload.proxyEntityCount == 1u
                    && payload.rawEntityCount == 1u
                    && payload.proxyEntity.proxyGraphics.size() == 2u
                    && static_cast<unsigned char>(
                           payload.proxyEntity.proxyGraphics[0]) == 0xAAu
                    && static_cast<unsigned char>(
                           payload.proxyEntity.proxyGraphics[1]) == 0xBBu
                    && payload.proxyEntity.m_hasProxyGraphicsByteSize
                    && payload.proxyEntity.m_proxyGraphicsByteSize == 2u
                    && payload.proxyEntity.numProxyGraph == 2
                    && payload.proxyEntity.m_hasEntityDataBitSize
                    && payload.proxyEntity.m_entityDataBitSize == 9u
                    && payload.proxyEntity.m_entityData
                        == std::vector<std::uint8_t>{0xCCu, 0xDDu}
                    && payload.proxyEntity.m_unknownData.empty()
                : payload.proxyObjectCount == 1u
                    && payload.rawObjectCount == 1u
                    && payload.proxyObject.m_binaryData.empty()
                    && payload.proxyObject.m_hasObjectDataBitSize
                    && payload.proxyObject.m_objectDataBitSize == 9u
                    && payload.proxyObject.m_objectData
                        == std::vector<std::uint8_t>{0xCCu, 0xDDu};
            const std::string payloadLabel = std::string("proxy ")
                + (entity ? "entity graphics/entity-data" : "object data")
                + " byte and bit lengths remain separate ("
                + (binary ? "binary)" : "ASCII)");
            t.expect(payloadRead && payloadMatches, payloadLabel.c_str());

            const std::array<std::pair<const char*, std::vector<Group>>, 3> invalidCases{{
                {"nonzero terminator", {{330, "31"}, {94, "1"}}},
                {"duplicate terminator", {{330, "31"}, {94, "0"}, {94, "0"}}},
                {"reference after terminator", {{94, "0"}, {340, "33"}}}
            }};
            for (const auto& invalid : invalidCases) {
                ProxySectionCapture rejected;
                const bool read = readDxf(binary,
                    makeDxf(binary, entity, invalid.second), rejected, caseNumber);
                const bool noCallbacks = rejected.proxyEntityCount == 0u
                    && rejected.rawEntityCount == 0u
                    && rejected.proxyObjectCount == 0u
                    && rejected.rawObjectCount == 0u;
                const std::string label = std::string("proxy ") + invalid.first
                    + " rejects before typed/raw publication";
                t.expect(!read && noCallbacks, label.c_str());
            }

            const std::vector<Group> badPayloadGroups = entity
                ? std::vector<Group>{{92, "3"}, {310, "AABB"}, {94, "0"}}
                : std::vector<Group>{{93, "17"}, {310, "CCDD"}, {94, "0"}};
            ProxySectionCapture badPayload;
            const bool badPayloadRead = readDxf(binary,
                makeDxf(binary, entity, badPayloadGroups), badPayload, caseNumber);
            const bool noBadPayloadCallbacks = badPayload.proxyEntityCount == 0u
                && badPayload.rawEntityCount == 0u
                && badPayload.proxyObjectCount == 0u
                && badPayload.rawObjectCount == 0u;
            const std::string badPayloadLabel = std::string("proxy ")
                + (entity ? "graphics byte" : "object-data bit")
                + " length mismatch rejects before callback publication ("
                + (binary ? "binary)" : "ASCII)");
            t.expect(!badPayloadRead && noBadPayloadCallbacks,
                     badPayloadLabel.c_str());

            const std::vector<Group> surplusPayloadGroups = entity
                ? std::vector<Group>{{92, "2"}, {310, "AABB"}, {93, "16"},
                                     {310, "CCDD"}, {310, "EE"}, {94, "0"}}
                : std::vector<Group>{{93, "16"}, {310, "CCDD"},
                                     {310, "EE"}, {94, "0"}};
            ProxySectionCapture surplusPayload;
            const bool surplusPayloadRead = readDxf(binary,
                makeDxf(binary, entity, surplusPayloadGroups),
                surplusPayload, caseNumber);
            const bool noSurplusPayloadCallbacks =
                surplusPayload.proxyEntityCount == 0u
                && surplusPayload.rawEntityCount == 0u
                && surplusPayload.proxyObjectCount == 0u
                && surplusPayload.rawObjectCount == 0u;
            const std::string surplusPayloadLabel = std::string("proxy ")
                + (entity ? "entity-data" : "object-data")
                + " rejects a whole surplus byte beyond the declared bit span ("
                + (binary ? "binary)" : "ASCII)");
            t.expect(!surplusPayloadRead && noSurplusPayloadCallbacks,
                     surplusPayloadLabel.c_str());

            if (!entity) {
                ProxySectionCapture objectWithEntityGraphicsLength;
                const bool object92Read = readDxf(binary,
                    makeDxf(binary, false,
                        {{92, "2"}, {310, "AABB"}}),
                    objectWithEntityGraphicsLength, caseNumber);
                const bool noObject92Callbacks =
                    objectWithEntityGraphicsLength.proxyEntityCount == 0u
                    && objectWithEntityGraphicsLength.rawEntityCount == 0u
                    && objectWithEntityGraphicsLength.proxyObjectCount == 0u
                    && objectWithEntityGraphicsLength.rawObjectCount == 0u;
                t.expect(!object92Read && noObject92Callbacks,
                         "proxy object rejects entity-only group 92 before callback publication");
            }
        }
    }
}

void testProxyEntityPayloadRetainedBudget(TestContext& t) {
    class ProxyCaptureInterface final : public FuzzInterface {
    public:
        void addProxyEntity(const DRW_ProxyEntity& value) override {
            ++proxyEntityCount;
            proxyEntity = value;
        }
        void addRawDxfEntity(const DRW_RawDxfObject& value) override {
            ++rawEntityCount;
            rawEntity = value;
        }
        void addProxyObject(const DRW_ProxyObject& value) override {
            ++proxyObjectCount;
            proxyObject = value;
        }
        void addRawDxfObject(const DRW_RawDxfObject& value) override {
            ++rawObjectCount;
            rawObject = value;
        }

        std::size_t proxyEntityCount{0};
        std::size_t rawEntityCount{0};
        std::size_t proxyObjectCount{0};
        std::size_t rawObjectCount{0};
        DRW_ProxyEntity proxyEntity;
        DRW_RawDxfObject rawEntity;
        DRW_ProxyObject proxyObject;
        DRW_RawDxfObject rawObject;
    };
    std::string content =
        "0\nSECTION\n2\nENTITIES\n"
        "0\nACAD_PROXY_ENTITY\n5\n30\n100\nAcDbProxyEntity\n"
        "92\n2\n310\nAABB\n0\nENDSEC\n0\nEOF\n";
    {
        dxfRW reader(nullptr);
        reader.setDxfReadRetainedByteBudget(content.size() + 141u);
        ProxyCaptureInterface interface_;
        t.expect(reader.readAscii(&interface_, false, content),
                 "proxy entity payload capture fits the exact raw-subclass/current-record peak");
        t.expect(interface_.proxyEntityCount == 1u
                     && interface_.rawEntityCount == 1u
                     && interface_.proxyEntity.proxyGraphics.size() == 2u
                     && interface_.proxyEntity.numProxyGraph == 2
                     && static_cast<unsigned char>(
                            interface_.proxyEntity.proxyGraphics[0]) == 0xAAu
                     && static_cast<unsigned char>(
                            interface_.proxyEntity.proxyGraphics[1]) == 0xBBu,
                 "proxy entity callback retains the decoded primary payload and its raw source carrier");
        t.expect(interface_.rawEntity.m_retainedTextLease != nullptr
                     && interface_.rawEntity.m_retainedTextLease->bytes() == 60u,
                 "raw proxy group spellings remain attached to their own retained lease");
    }
    {
        dxfRW reader(nullptr);
        reader.setDxfReadRetainedByteBudget(content.size() + 140u);
        ProxyCaptureInterface interface_;
        std::string input = content;
        t.expect(!reader.readAscii(&interface_, false, input)
                     && reader.getLastDiagnostic().code
                            == "dxf-retained-byte-budget"
                     && interface_.proxyEntityCount == 0u
                     && interface_.rawEntityCount == 0u,
                 "one-byte-under proxy payload-copy admission rejects before either callback");
    }
    {
        const std::string hexPayload(128u, 'A');
        std::string largeContent =
            "0\nSECTION\n2\nENTITIES\n"
            "0\nACAD_PROXY_ENTITY\n5\n31\n100\nAcDbProxyEntity\n"
            "92\n64\n310\n" + hexPayload + "\n0\nENDSEC\n0\nEOF\n";
        dxfRW reader(nullptr);
        // Peak at group 310: raw owner 309 + current binary record 384
        // (strData/rawData/canonical hex) + decoded typed payload 64, in
        // addition to the owned input snapshot. Hex decoding borrows the
        // retained token rather than staging a second 128-byte string.
        reader.setDxfReadRetainedByteBudget(largeContent.size() + 757u);
        ProxyCaptureInterface interface_;
        t.expect(reader.readAscii(&interface_, false, largeContent)
                     && interface_.proxyEntityCount == 1u
                     && interface_.proxyEntity.proxyGraphics.size() == 64u
                     && interface_.rawEntity.m_retainedTextLease != nullptr
                     && interface_.rawEntity.m_retainedTextLease->bytes() == 309u,
                 "64-byte proxy payload and raw source fit the exact generated retained-byte peak");
    }
    {
        const std::string hexPayload(128u, 'A');
        std::string largeContent =
            "0\nSECTION\n2\nENTITIES\n"
            "0\nACAD_PROXY_ENTITY\n5\n31\n100\nAcDbProxyEntity\n"
            "92\n64\n310\n" + hexPayload + "\n0\nENDSEC\n0\nEOF\n";
        dxfRW reader(nullptr);
        reader.setDxfReadRetainedByteBudget(largeContent.size() + 756u);
        ProxyCaptureInterface interface_;
        const bool read = reader.readAscii(&interface_, false, largeContent);
        t.expect(!read,
                 "one-byte-under proxy payload admission is rejected");
        t.expect(reader.getLastDiagnostic().code
                     == "dxf-retained-byte-budget",
                 "one-byte-under proxy payload admission reports its resource cause");
        t.expect(interface_.proxyEntityCount == 0u
                     && interface_.rawEntityCount == 0u,
                 "one-byte-under proxy payload admission rejects before callback publication");
    }
    {
        std::string objectContent =
            "0\nSECTION\n2\nOBJECTS\n"
            "0\nACAD_PROXY_OBJECT\n5\n32\n100\nAcDbProxyObject\n"
            "93\n16\n310\nAABB\n0\nENDSEC\n0\nEOF\n";
        dxfRW reader(nullptr);
        reader.setDxfReadRetainedByteBudget(objectContent.size() + 141u);
        ProxyCaptureInterface interface_;
        t.expect(reader.readAscii(&interface_, false, objectContent)
                     && interface_.proxyObjectCount == 1u
                     && interface_.rawObjectCount == 1u
                     && interface_.proxyObject.m_binaryData.empty()
                     && interface_.proxyObject.m_hasObjectDataBitSize
                     && interface_.proxyObject.m_objectDataBitSize == 16u
                     && interface_.proxyObject.m_objectData
                            == std::vector<std::uint8_t>{0xAAu, 0xBBu},
                 "proxy object payload and raw source fit the exact generated retained-byte peak");
        dxfRW underReader(nullptr);
        underReader.setDxfReadRetainedByteBudget(objectContent.size() + 140u);
        ProxyCaptureInterface underInterface;
        std::string underInput = objectContent;
        t.expect(!underReader.readAscii(&underInterface, false, underInput)
                     && underReader.getLastDiagnostic().code
                            == "dxf-retained-byte-budget"
                     && underInterface.proxyObjectCount == 0u
                     && underInterface.rawObjectCount == 0u,
                 "one-byte-under proxy object payload admission rejects before callbacks");
    }
    {
        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const auto path = std::filesystem::temp_directory_path()
            / ("libdxfrw-binary-proxy-carrier-" + std::to_string(nonce)
               + ".dxf");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        } cleanup{path};

        std::ostringstream stream(std::ios::out | std::ios::binary);
        stream << "AutoCAD Binary DXF\r\n";
        stream.put(static_cast<char>(26));
        stream.put('\0');
        dxfWriterBinary writer(&stream);
        const bool written = writer.writeString(0, "SECTION")
            && writer.writeString(2, "OBJECTS")
            && writer.writeString(0, "ACAD_PROXY_OBJECT")
            && writer.writeString(5, "33")
            && writer.writeString(330, "2")
            && writer.writeString(100, "AcDbProxyObject")
            && writer.writeInt32(93, 16)
            && writer.writeString(310, "AABB")
            && writer.writeString(0, "ENDSEC")
            && writer.writeString(0, "EOF");
        t.expect(written, "generated binary proxy-carrier source is valid");
        {
            const std::string bytes = stream.str();
            std::ofstream output(path, std::ios::binary);
            output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            t.expect(output.good(), "generated binary proxy source is written");
        }

        const std::string filename = path.string();
        dxfRW reader(filename.c_str());
        reader.setDxfReadRetainedByteBudget(4096u);
        ProxyCaptureInterface interface_;
        const bool read = reader.read(&interface_, false);
        std::size_t retainedRawStringBytes = 0u;
        for (const DRW_Variant& group : interface_.rawObject.groups) {
            if (group.type() == DRW_Variant::STRING)
                retainedRawStringBytes += std::string(group.c_str()).size();
        }
        t.expect(read && interface_.proxyObjectCount == 1u
                     && interface_.rawObjectCount == 1u
                     && interface_.proxyObject.m_binaryData.empty()
                     && interface_.proxyObject.m_hasObjectDataBitSize
                     && interface_.proxyObject.m_objectDataBitSize == 16u
                     && interface_.proxyObject.m_objectData
                            == std::vector<std::uint8_t>{0xAAu, 0xBBu}
                     && interface_.rawObject.m_retainedTextLease != nullptr
                     && interface_.rawObject.m_retainedTextLease->bytes()
                            == interface_.rawObject.name.size()
                                + retainedRawStringBytes
                     && interface_.rawObject.hasRawValues
                            == false,
                 "binary raw-proxy carrier retains canonical hex groups once and decoded payload separately");
        bool foundBinaryCarrier = false;
        for (const DRW_Variant& group : interface_.rawObject.groups) {
            foundBinaryCarrier = foundBinaryCarrier
                || (group.code() == 310
                    && group.type() == DRW_Variant::STRING
                    && std::string(group.c_str()) == "AABB");
        }
        t.expect(foundBinaryCarrier,
                 "binary proxy carrier exposes canonical hexadecimal raw data");
    }
}

void testRawDxfObjectNameRetainedBudget(TestContext& t) {
    class RawObjectCapture final : public FuzzInterface {
    public:
        void addRawDxfObject(const DRW_RawDxfObject& value) override {
            ++count;
            object = value;
        }

        std::size_t count{0};
        DRW_RawDxfObject object;
    };

    const std::string name = "CUSTOM_EMPTY_OBJECT";
    const std::string content =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1009\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n0\n" + name
        + "\n0\nENDSEC\n0\nEOF\n";
    struct Attempt {
        bool read{false};
        std::size_t callbackCount{0};
        DRW_RawDxfObject object;
        std::string diagnostic;
    };
    const auto run = [&content](std::size_t retainedBudget) {
        dxfRW reader(nullptr);
        reader.setDxfReadRetainedByteBudget(retainedBudget);
        RawObjectCapture interface_;
        std::string input = content;
        Attempt attempt;
        attempt.read = reader.readAscii(&interface_, false, input);
        attempt.callbackCount = interface_.count;
        attempt.object = interface_.object;
        attempt.diagnostic = reader.getLastDiagnostic().code;
        return attempt;
    };

    std::size_t lower = content.size();
    std::size_t upper = content.size() + name.size() * 8u + 16384u;
    const Attempt generous = run(upper);
    t.expect(generous.read && generous.callbackCount == 1u,
             "an empty unknown OBJECTS record is delivered as a raw object");
    if (!generous.read || generous.callbackCount != 1u)
        return;

    while (lower < upper) {
        const std::size_t middle = lower + (upper - lower) / 2u;
        if (run(middle).read)
            upper = middle;
        else
            lower = middle + 1u;
    }

    const Attempt exact = run(lower);
    t.expect(exact.read && exact.callbackCount == 1u
                 && exact.object.name == name
                 && exact.object.groups.empty()
                 && exact.object.rawValues.empty(),
             "the exact admitted budget preserves the name-only raw object");
    t.expect(exact.object.m_retainedTextLease != nullptr
                 && exact.object.m_retainedTextLease->bytes() == name.size(),
             "the name-only raw object owns a lease charged for its copied name");
    t.expect(lower > content.size(),
             "retaining the raw object name requires budget beyond the input snapshot");
    if (lower > 0u) {
        const Attempt under = run(lower - 1u);
        t.expect(!under.read
                     && under.diagnostic == "dxf-retained-byte-budget"
                     && under.callbackCount == 0u,
                 "one byte below the name-only admission threshold rejects before callback publication");
    }
}


// $ACADVER handling.
//
// A file naming a revision this build does not know used to be refused
// outright, which discarded the drawing and the version string with it -- while
// a file naming no revision at all read fine. The first case pins the new
// behaviour; the second pins the limit on it.
void testUnrecognisedAcadVersionIsNotFatal(TestContext& t) {
    FuzzInterface interface_;
    dxfRW reader(nullptr);
    std::string content =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC9999\n0\nENDSEC\n"
        "0\nSECTION\n2\nENTITIES\n"
        "0\nLINE\n8\n0\n10\n0\n20\n0\n30\n0\n11\n1\n21\n1\n31\n0\n"
        "0\nENDSEC\n0\nEOF\n";
    t.expect(reader.readAscii(&interface_, false, content),
             "a file naming an unknown $ACADVER is read, not refused");
    t.expect(interface_.headerCount == 1u,
             "the header reaches the caller, carrying the $ACADVER string");
    t.expect(reader.getVersion() == DRW::UNKNOWNV,
             "the unknown revision is still reported as UNKNOWNV");
}

// A later $ACADVER may raise the revision but never lower it. Lowering it to
// UNKNOWNV disables the R2000+ structural checks -- dxfTableEntryComplete and
// requiresDxfSelfHandle both read UNKNOWNV as "pre-R2000, no handle required"
// -- for the rest of the document, and appending four lines to a file is
// cheap.
//
// There are two spellings and both have to be closed: a bare second group 1
// continuing the same record, and a whole second 9/$ACADVER record. The second
// is the easy one to miss, because its 9 re-assigns the variable name, so
// consuming the name cannot stop it.
void testStrayAcadVersionValueCannotDowngrade(TestContext& t) {
    const auto versionAfter = [](const std::string& header) {
        FuzzInterface interface_;
        dxfRW reader(nullptr);
        std::string content =
            "0\nSECTION\n2\nHEADER\n" + header + "0\nENDSEC\n0\nEOF\n";
        const bool read = reader.readAscii(&interface_, false, content);
        return std::make_pair(read, reader.getVersion());
    };

    const auto trailingValue =
        versionAfter("9\n$ACADVER\n1\nAC1015\n1\nAC9999\n");
    t.expect(trailingValue.first, "the file is read");
    t.expect(trailingValue.second == DRW::AC1015,
             "a stray second $ACADVER value cannot downgrade the revision");

    const auto repeatedRecord =
        versionAfter("9\n$ACADVER\n1\nAC1015\n9\n$ACADVER\n1\nAC9999\n");
    t.expect(repeatedRecord.first, "the file with a repeated record is read");
    t.expect(repeatedRecord.second == DRW::AC1015,
             "a repeated $ACADVER record cannot downgrade the revision either");

    // The guard is monotone in strictness, not first-wins: a later revision
    // this build knows may still raise the reading, because that can only turn
    // structural checks on. Getting this wrong pins the document at the oldest
    // revision it names, which is weaker than refusing the file ever was.
    const auto recognisedUpgrade =
        versionAfter("9\n$ACADVER\n1\nAC1009\n9\n$ACADVER\n1\nAC1015\n");
    t.expect(recognisedUpgrade.first, "the file is read");
    t.expect(recognisedUpgrade.second == DRW::AC1015,
             "a later recognised revision may raise the reading");

    const auto recognisedDowngrade =
        versionAfter("9\n$ACADVER\n1\nAC1015\n9\n$ACADVER\n1\nAC1009\n");
    t.expect(recognisedDowngrade.first, "the file is read");
    t.expect(recognisedDowngrade.second == DRW::AC1015,
             "but a later older revision may not lower it");

    // The guard is one-directional on purpose: an unrecognised revision
    // followed by one this build knows is still honoured, because that can
    // only turn the structural checks on.
    const auto upgrade =
        versionAfter("9\n$ACADVER\n1\nAC9999\n9\n$ACADVER\n1\nAC1015\n");
    t.expect(upgrade.first, "the file is read");
    t.expect(upgrade.second == DRW::AC1015,
             "an unrecognised revision may still be replaced by a known one");
}


void testEmbeddedAttributeTextRouting(TestContext& t) {
    ExposedAttrib attribute;
    t.expect(parseDxfRecords(attribute,
        "100\nAcDbText\n1\nfallback\n"
        "100\nEmbedded Object\n3\nfirst\\P\n3\nsecond\\P\n1\nthird\n"
        "100\nAcDbAttribute\n2\nTAG\n70\n1\n280\n1\n"),
        "ATTRIB accepts embedded text followed by its attribute subclass");
    t.expect(attribute.mtext && attribute.mtext->text == "first\\Psecond\\Pthird",
        "ATTRIB keeps every embedded MText continuation chunk");
    t.expect(attribute.text == "fallback" && attribute.tag == "TAG"
                 && attribute.attribFlags == 1 && attribute.lockPosition,
        "ATTRIB subclass tail does not overwrite embedded text or fallback");
}

void testEmbeddedAttributeDefinitionTextRouting(TestContext& t) {
    ExposedAttdef attribute;
    t.expect(parseDxfRecords(attribute,
        "100\nAcDbText\n1\nfallback\n"
        "100\nEmbedded Object\n3\nfirst\\P\n3\nsecond\\P\n1\nthird\n"
        "100\nAcDbAttributeDefinition\n3\nPrompt\n2\nTAG\n70\n4\n"),
        "ATTDEF accepts embedded text followed by its attribute-definition subclass");
    t.expect(attribute.mtext && attribute.mtext->text == "first\\Psecond\\Pthird",
        "ATTDEF keeps embedded MText continuation chunks ahead of its prompt");
    t.expect(attribute.text == "fallback" && attribute.prompt == "Prompt"
                 && attribute.tag == "TAG" && attribute.attribFlags == 4,
        "ATTDEF prompt and subclass metadata remain distinct from embedded text");
}

} // namespace
