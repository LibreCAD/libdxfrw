#line 15888 "tests/wave1_tests.cpp"
namespace {
template <typename MakeLegacy, typename CodesOf>
void testGeoDataLegacyWriterProfiles(TestContext& t,
        const MakeLegacy& makeLegacy, const CodesOf& codesOf) {
    std::vector<std::string> asciiProjection;
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1021;
        owner.binFile = binary;
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);
        // ODA §20.4.78 defines this as a soft pointer to the host block.
        // Its emitted group-330 value must follow the same source-handle
        // remap as the object's owner and other serialized references.
        owner.setHandleRemap({{0x3u, 0xA3u}});
        // Group 999 is intentionally absent from binary DXF; use a normal
        // string group to assert that failed preflight preserves prior bytes.
        t.expect(owner.writer->writeString(1, "PRESERVED_PREFIX"),
                 "GEODATA preflight setup writes prefix");
        const std::string beforeReject = output.str();
        DRW_GeoData invalid = makeLegacy();
        invalid.m_legacy.m_controlFlags = 40000;
        const std::uint32_t invalidHandle = invalid.handle;
        const bool rejected = !owner.writeGeoData(&invalid)
            && output.str() == beforeReject
            && invalid.handle == invalidHandle
            && !owner.m_writeError
            && !owner.writer->hasWriteError();

        // Correct the same object and retry on the same writer.  This checks
        // both that preflight left the caller identity untouched and that no
        // record-scope/output state leaked from the rejected attempt.
        invalid.m_legacy.m_controlFlags = 2;
        const bool wrote = owner.writeGeoData(&invalid)
            && owner.writer->writeString(0, "WIRE_END");
        t.expect(rejected && wrote && invalid.handle == invalidHandle
                     && invalid.m_hostBlockHandle == 0x3u,
                 "unrepresentable v1 flags reject atomically and same-object retry succeeds");
        bool ended = false;
        const std::vector<std::string> projection = numericWireProjection(
            output.str(), binary, ended);
        const std::vector<int> expectedCodes = {
            1, 0, 5, 330, 100, 90, 330, 70, 10, 20, 30, 11, 21, 31,
            40, 41, 42, 43, 44, 45, 46, 52, 210, 220, 230, 301, 302,
            303, 304, 305, 306, 307, 91, 92, 96, 97, 98, 99, 12, 22,
            13, 23, 3, 292, 14, 24, 15, 25, 93, 94, 293, 16, 26, 17,
            27, 54, 140, 95, 141, 294, 142, 143, 4, 0};
        t.expect(wrote && ended && codesOf(projection) == expectedCodes,
                 "v1 ASCII/binary writer emits the complete archival group map");
        if (!binary)
            asciiProjection = projection;
        else
            t.expect(projection == asciiProjection,
                     "v1 ASCII/binary writer values and order are identical");

        std::istringstream input(output.str());
        dxfRW parser("");
        parser.binFile = binary;
        if (binary)
            parser.reader = std::make_unique<dxfReaderBinary>(&input);
        else
            parser.reader = std::make_unique<dxfReaderAscii>(&input);
        DRW_GeoData decoded;
        DRW_RawDxfObject raw;
        bool readingGeoData = false;
        bool parsed = true;
        int code = 0;
        while (parser.reader->readRec(&code)) {
            if (code == 0) {
                const std::string record = parser.reader->getString();
                if (record == "GEODATA") {
                    readingGeoData = true;
                    raw.name = record;
                } else if (readingGeoData || record == "WIRE_END") {
                    break;
                }
                continue;
            }
            if (readingGeoData)
                parsed = parser.captureAndParseRawDxfGroup(raw, code, decoded)
                    && parsed;
        }
        t.expect(parsed && decoded.m_version == 1
                     && decoded.handle == 0x700u
                     && decoded.parentHandle == 0x2u
                     && decoded.m_hostBlockHandle == 0xA3u
                     && decoded.m_coordinatesType == 0
                     && decoded.m_legacy.m_controlFlags == 2
                     && decoded.m_designPoint.x == 10.125
                     && decoded.m_designPoint.y == 20.125
                     && decoded.m_designPoint.z == 30.125
                     && decoded.m_legacy.m_secondWcsPoint.x == 11.125
                     && decoded.m_legacy.m_secondWcsPoint.y == 21.125
                     && decoded.m_legacy.m_secondWcsPoint.z == 31.125
                     && decoded.m_legacy.m_geolocation
                         == std::array<double, 3>{{40.125, 41.125, 42.125}}
                     && decoded.m_legacy.m_drawingScales
                         == std::array<double, 3>{{43.125, 44.125, 45.125}}
                     && decoded.m_legacy.m_mapUnits == 46.125
                     && decoded.m_legacy.m_northDirectionAngle == 52.125
                     && decoded.m_upDirection.x == 210.125
                     && decoded.m_upDirection.y == 220.125
                     && decoded.m_upDirection.z == 230.125
                     && decoded.m_coordinateSystemDefinition
                         == "legacy-coordinate-definition"
                     && decoded.m_geoRssTag == "legacy-georss"
                     && decoded.m_legacy.m_coordinateSystemDescription
                         == "legacy-coordinate-description"
                     && decoded.m_observationFromTag == "legacy-observation-tag"
                     && decoded.m_observationToTag == "legacy-observation-to"
                     && decoded.m_observationCoverageTag
                         == "legacy-observation-coverage"
                     && decoded.m_legacy.m_dwgUnits == 91
                     && decoded.m_points.size() == 1u
                     && decoded.m_points.front().m_source.x == 12.125
                     && decoded.m_points.front().m_source.y == 22.125
                     && decoded.m_points.front().m_destination.x == 13.125
                     && decoded.m_points.front().m_destination.y == 23.125
                     && decoded.m_faces.size() == 1u
                     && decoded.m_faces.front().m_index1 == 1
                     && decoded.m_faces.front().m_index2 == 2
                     && decoded.m_faces.front().m_index3 == 3
                     && decoded.m_legacy.m_civil.m_present
                     && decoded.m_legacy.m_civil.m_transformLocalToGrid
                     && decoded.m_legacy.m_civil.m_localReferencePoint
                         == std::array<double, 2>{{14.125, 24.125}}
                     && decoded.m_legacy.m_civil.m_gridReferencePoint
                         == std::array<double, 2>{{15.125, 25.125}}
                     && decoded.m_legacy.m_civil.m_localReferencePointNumber == 1
                     && decoded.m_legacy.m_civil.m_gridReferencePointNumber == 94
                     && decoded.m_legacy.m_civil.m_useRotationPoints
                     && decoded.m_legacy.m_civil.m_localRotationPoint
                         == std::array<double, 2>{{16.125, 26.125}}
                     && decoded.m_legacy.m_civil.m_gridRotationPoint
                         == std::array<double, 2>{{17.125, 27.125}}
                     && decoded.m_legacy.m_civil.m_rotationAngle == 54.125
                     && decoded.m_legacy.m_civil.m_gridAzimuth == 140.125
                     && decoded.m_legacy.m_civil.m_scaleEstimationMethod == 2
                     && decoded.m_legacy.m_civil.m_ambiguous141Value == 141.125
                     && decoded.m_legacy.m_civil.m_enableSeaLevelCorrection
                     && decoded.m_legacy.m_civil.m_seaLevelElevation == 142.125
                     && decoded.m_legacy.m_civil.m_coordinateProjectionRadius == 143.125
                     && decoded.m_legacy.m_coordinateSystemDatum == "legacy-datum",
                 "v1 writer output returns through the typed v1 reader map");
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1021;
        owner.binFile = binary;
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);
        owner.setHandleRemap({{0x3u, 0u}});
        t.expect(owner.writer->writeString(1, "PRESERVED_PREFIX"),
                 "GEODATA host-reference failure setup writes prefix");
        const std::string beforeReject = output.str();
        DRW_GeoData geo = makeLegacy();
        const bool rejected = !owner.writeGeoData(&geo)
            && output.str() == beforeReject
            && geo.handle == 0x700u && geo.m_hostBlockHandle == 0x3u
            && !owner.m_writeError && !owner.writer->hasWriteError();
        owner.setHandleRemap({{0x3u, 0xA3u}});
        const bool retried = owner.writeGeoData(&geo);
        t.expect(rejected && retried && geo.m_hostBlockHandle == 0x3u,
                 "unresolved GEODATA host pointer refuses atomically and retries after remapping");
    }

    const std::vector<std::pair<const char*, std::function<void(DRW_GeoData&)>>>
        legacyRejectCases = {
            {"non-finite legacy point", [](DRW_GeoData& geo) {
                geo.m_designPoint.x = std::numeric_limits<double>::quiet_NaN();
            }},
            {"overlong legacy text", [](DRW_GeoData& geo) {
                geo.m_legacy.m_coordinateSystemDatum.assign(256, 'x');
            }},
            {"Civil data without marker", [](DRW_GeoData& geo) {
                geo.m_legacy.m_civil.m_present = false;
                geo.m_legacy.m_civil.m_localReferencePoint[0] = 1.0;
            }},
            {"DWG-only Civil tail", [](DRW_GeoData& geo) {
                geo.m_civilTail.m_present = true;
            }},
            {"nonzero Geo-Mesh Z", [](DRW_GeoData& geo) {
                geo.m_points.front().m_source.z = 1.0;
            }},
            {"oversized Geo-Mesh point count", [](DRW_GeoData& geo) {
                geo.m_points.resize(100001u);
            }},
            {"oversized Geo-Mesh face count", [](DRW_GeoData& geo) {
                geo.m_faces.resize(100001u);
            }}};
    for (const bool binary : {false, true}) {
        for (const auto& rejectCase : legacyRejectCases) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1021;
            owner.binFile = binary;
            if (binary)
                owner.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                owner.writer = std::make_unique<dxfWriterAscii>(&output);
            t.expect(owner.writer->writeString(1, "PRESERVED_PREFIX"),
                     "GEODATA negative preflight setup writes prefix");
            const std::string beforeReject = output.str();
            DRW_GeoData invalid = makeLegacy();
            rejectCase.second(invalid);
            const bool rejected = !owner.writeGeoData(&invalid)
                && output.str() == beforeReject
                && invalid.handle == 0x700u
                && !owner.m_writeError
                && !owner.writer->hasWriteError();
            DRW_GeoData valid = makeLegacy();
            const bool retry = owner.writeGeoData(&valid);
            t.expect(rejected && retry && !owner.m_writeError
                         && !owner.writer->hasWriteError(),
                     rejectCase.first);
        }
    }

}

template <typename CodesOf, typename ReadGeoData>
void testGeoDataModernWriterProfiles(TestContext& t,
        const CodesOf& codesOf, const ReadGeoData& readGeoData) {
    for (const std::int32_t objectVersion : {2, 3}) {
        std::vector<std::string> modernAsciiProjection;
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1027;
            owner.binFile = binary;
            if (binary)
                owner.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                owner.writer = std::make_unique<dxfWriterAscii>(&output);
            DRW_GeoData modern;
            modern.handle = 0x710u;
            modern.parentHandle = 0x2u;
            modern.m_hostBlockHandle = 0x3u;
            modern.m_version = objectVersion;
            modern.m_coordinatesType = 2;
            modern.m_designPoint = DRW_Coord{10.125, 20.125, 30.125};
            modern.m_referencePoint = DRW_Coord{11.125, 21.125, 31.125};
            modern.m_horizontalUnitScale = 40.125;
            modern.m_verticalUnitScale = 41.125;
            modern.m_horizontalUnits = 21;
            modern.m_verticalUnits = 24;
            modern.m_upDirection = DRW_Coord{210.125, 220.125, 230.125};
            modern.m_northDirection = DRW_Coord{12.125, 22.125, 0.0};
            modern.m_scaleEstimationMethod = 2;
            modern.m_userSpecifiedScaleFactor = 1.25;
            modern.m_enableSeaLevelCorrection = true;
            modern.m_seaLevelElevation = 15.125;
            modern.m_coordinateProjectionRadius = 16.125;
            modern.m_coordinateSystemDefinition = "modern-coordinate-definition";
            modern.m_geoRssTag = "modern-georss";
            modern.m_observationFromTag = "modern-observation-tag";
            modern.m_observationToTag = "modern-observation-to";
            modern.m_observationCoverageTag = "modern-observation-coverage";
            modern.m_points = {{{13.125, 23.125, 0.0}, {14.125, 24.125, 0.0}}};
            modern.m_faces = {{1, 2, 3}};
            const bool wrote = owner.writeGeoData(&modern)
                && owner.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto projection = numericWireProjection(output.str(), binary,
                                                          ended);
            const auto codes = codesOf(projection);
            const std::vector<int> expectedCodes = {
                0, 5, 330, 100, 90, 330, 70, 10, 20, 30, 11, 21, 31, 40,
                41, 91, 92, 210, 220, 230, 12, 22, 95, 141, 294, 142, 143,
                301, 302, 305, 306, 307, 93, 13, 23, 14, 24, 96, 97, 98,
                99, 0};
            t.expect(wrote && ended && codes == expectedCodes
                         && std::find(projection.begin(), projection.end(),
                                      "90:" + std::to_string(objectVersion))
                            != projection.end(),
                     "v2/v3 writer controls preserve the modern group order");
            if (!binary)
                modernAsciiProjection = projection;
            else
                t.expect(projection == modernAsciiProjection,
                         "v2/v3 ASCII and binary writer values are identical");

            std::istringstream input(output.str());
            dxfRW parser("");
            parser.binFile = binary;
            if (binary)
                parser.reader = std::make_unique<dxfReaderBinary>(&input);
            else
                parser.reader = std::make_unique<dxfReaderAscii>(&input);
            DRW_GeoData decoded;
            DRW_RawDxfObject raw;
            bool reading = false, parsed = true;
            int code = 0;
            while (parser.reader->readRec(&code)) {
                if (code == 0) {
                    const std::string record = parser.reader->getString();
                    if (record == "GEODATA") {
                        reading = true;
                        raw.name = record;
                    } else if (reading || record == "WIRE_END") {
                        break;
                    }
                } else if (reading) {
                    parsed = parser.captureAndParseRawDxfGroup(raw, code, decoded)
                        && parsed;
                }
            }
            t.expect(parsed && reading && decoded.m_version == objectVersion
                         && decoded.handle == modern.handle
                         && decoded.parentHandle == modern.parentHandle
                         && decoded.m_hostBlockHandle == modern.m_hostBlockHandle
                         && decoded.m_coordinatesType == modern.m_coordinatesType
                         && decoded.m_designPoint.x == modern.m_designPoint.x
                         && decoded.m_designPoint.y == modern.m_designPoint.y
                         && decoded.m_designPoint.z == modern.m_designPoint.z
                         && decoded.m_referencePoint.x == modern.m_referencePoint.x
                         && decoded.m_referencePoint.y == modern.m_referencePoint.y
                         && decoded.m_referencePoint.z == modern.m_referencePoint.z
                         && decoded.m_horizontalUnitScale == modern.m_horizontalUnitScale
                         && decoded.m_verticalUnitScale == modern.m_verticalUnitScale
                         && decoded.m_horizontalUnits == modern.m_horizontalUnits
                         && decoded.m_verticalUnits == modern.m_verticalUnits
                         && decoded.m_upDirection.x == modern.m_upDirection.x
                         && decoded.m_upDirection.y == modern.m_upDirection.y
                         && decoded.m_upDirection.z == modern.m_upDirection.z
                         && decoded.m_northDirection.x == modern.m_northDirection.x
                         && decoded.m_northDirection.y == modern.m_northDirection.y
                         && decoded.m_scaleEstimationMethod == modern.m_scaleEstimationMethod
                         && decoded.m_userSpecifiedScaleFactor == modern.m_userSpecifiedScaleFactor
                         && decoded.m_enableSeaLevelCorrection == modern.m_enableSeaLevelCorrection
                         && decoded.m_seaLevelElevation == modern.m_seaLevelElevation
                         && decoded.m_coordinateProjectionRadius == modern.m_coordinateProjectionRadius
                         && decoded.m_coordinateSystemDefinition == modern.m_coordinateSystemDefinition
                         && decoded.m_geoRssTag == modern.m_geoRssTag
                         && decoded.m_observationFromTag == modern.m_observationFromTag
                         && decoded.m_observationToTag == modern.m_observationToTag
                         && decoded.m_observationCoverageTag == modern.m_observationCoverageTag
                         && decoded.m_points.size() == 1u
                         && decoded.m_points[0].m_source.x == modern.m_points[0].m_source.x
                         && decoded.m_points[0].m_source.y == modern.m_points[0].m_source.y
                         && decoded.m_points[0].m_destination.x == modern.m_points[0].m_destination.x
                         && decoded.m_points[0].m_destination.y == modern.m_points[0].m_destination.y
                         && decoded.m_faces.size() == 1u
                         && decoded.m_faces[0].m_index1 == modern.m_faces[0].m_index1
                         && decoded.m_faces[0].m_index2 == modern.m_faces[0].m_index2
                         && decoded.m_faces[0].m_index3 == modern.m_faces[0].m_index3,
                     "v2/v3 typed readback preserves every modeled DXF field");
        }
    }

    for (const std::int32_t objectVersion : {2, 3}) {
        for (const bool binary : {false, true}) {
            for (const std::int16_t invalidType : {-1, 4}) {
                std::ostringstream output;
                dxfRW owner("");
                owner.version = DRW::AC1027;
                owner.binFile = binary;
                owner.writer = binary
                    ? std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterBinary>(&output))
                    : std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterAscii>(&output));
                owner.writer->setVersion("AC1027", true);
                t.expect(owner.writer->writeString(1, "PRESERVED_PREFIX"),
                         "GEODATA coordinates-type preflight prefix");
                const std::string prefix = output.str();
                DRW_GeoData geo;
                geo.handle = 0x742u;
                geo.m_version = objectVersion;
                geo.m_coordinatesType = invalidType;
                const bool rejected = !owner.writeGeoData(&geo)
                    && output.str() == prefix && geo.handle == 0x742u
                    && geo.m_coordinatesType == invalidType
                    && !owner.m_writeError && !owner.writer->hasWriteError();
                geo.m_coordinatesType = 2;
                const bool retried = owner.writeGeoData(&geo)
                    && owner.writer->writeString(0, "WIRE_END");
                DRW_GeoData decoded;
                const bool read = retried
                    && readGeoData(output.str(), binary, decoded);
                t.expect(rejected && read && decoded.m_version == objectVersion
                             && decoded.m_coordinatesType == 2,
                         "modern GEODATA coordinates type rejects, retries and reads back");
            }
        }
    }

    for (const bool binary : {false, true}) {
        std::ostringstream inputBytes;
        dxfWriter* inputWriter = nullptr;
        std::unique_ptr<dxfWriter> ownedInputWriter = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&inputBytes))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&inputBytes));
        inputWriter = ownedInputWriter.get();
        inputWriter->setVersion("AC1027", true);
        const bool sourceWritten = inputWriter->writeString(0, "GEODATA")
            && inputWriter->writeString(5, "A70")
            && inputWriter->writeString(100, "AcDbGeoData")
            && inputWriter->writeInt32(90, 2)
            && inputWriter->writeInt16(70, 4)
            && inputWriter->writeString(0, "WIRE_END");
        DRW_GeoData decoded;
        t.expect(sourceWritten && readGeoData(inputBytes.str(), binary, decoded)
                     && decoded.m_version == 2
                     && decoded.m_coordinatesType == 4,
                 "modern GEODATA input retains an unsupported coordinates type");
    }

    for (const std::int32_t objectVersion : {2, 3}) {
        for (const bool binary : {false, true}) {
            for (const double z : {1.0, -1.0,
                                   std::numeric_limits<double>::quiet_NaN()}) {
                std::ostringstream output;
                dxfRW owner("");
                owner.version = DRW::AC1027;
                owner.binFile = binary;
                if (binary)
                    owner.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    owner.writer = std::make_unique<dxfWriterAscii>(&output);
                t.expect(owner.writer->writeString(1, "PRESERVED_PREFIX"),
                         "GEODATA north-Z preflight prefix");
                const std::string prefix = output.str();
                DRW_GeoData geo;
                geo.handle = 0x723u;
                geo.m_version = objectVersion;
                geo.m_northDirection.z = z;
                const bool rejected = !owner.writeGeoData(&geo)
                    && output.str() == prefix && geo.handle == 0x723u
                    && (std::isnan(z) ? std::isnan(geo.m_northDirection.z)
                                      : geo.m_northDirection.z == z)
                    && !owner.m_writeError && !owner.writer->hasWriteError();
                geo.m_northDirection.z = 0.0;
                t.expect(rejected && owner.writeGeoData(&geo),
                         "modern GEODATA nonzero or nonfinite north Z refuses and retries");
            }
        }
    }

}

void testGeoDataVersionedWriter(TestContext& t) {
    const auto makeLegacy = []() {
        DRW_GeoData geo;
        geo.handle = 0x700u;
        geo.parentHandle = 0x2u;
        geo.m_hostBlockHandle = 0x3u;
        geo.m_version = 1;
        geo.m_legacy.m_controlFlags = 2;
        geo.m_designPoint = DRW_Coord{10.125, 20.125, 30.125};
        geo.m_legacy.m_secondWcsPoint = DRW_Coord{11.125, 21.125, 31.125};
        geo.m_legacy.m_geolocation = {{40.125, 41.125, 42.125}};
        geo.m_legacy.m_drawingScales = {{43.125, 44.125, 45.125}};
        geo.m_legacy.m_mapUnits = 46.125;
        geo.m_legacy.m_northDirectionAngle = 52.125;
        geo.m_upDirection = DRW_Coord{210.125, 220.125, 230.125};
        geo.m_coordinateSystemDefinition = "legacy-coordinate-definition";
        geo.m_geoRssTag = "legacy-georss";
        geo.m_legacy.m_coordinateSystemDescription =
            "legacy-coordinate-description";
        geo.m_legacy.m_coordinateSystemDatum = "legacy-datum";
        geo.m_observationFromTag = "legacy-observation-tag";
        geo.m_observationToTag = "legacy-observation-to";
        geo.m_observationCoverageTag = "legacy-observation-coverage";
        geo.m_legacy.m_dwgUnits = 91;
        geo.m_points = {{{12.125, 22.125, 0.0}, {13.125, 23.125, 0.0}}};
        geo.m_faces = {{1, 2, 3}};
        DRW_GeoDataLegacyCivil& civil = geo.m_legacy.m_civil;
        civil.m_present = true;
        civil.m_transformLocalToGrid = true;
        civil.m_localReferencePoint = {{14.125, 24.125}};
        civil.m_gridReferencePoint = {{15.125, 25.125}};
        civil.m_localReferencePointNumber = 1;
        civil.m_gridReferencePointNumber = 94;
        civil.m_useRotationPoints = true;
        civil.m_localRotationPoint = {{16.125, 26.125}};
        civil.m_gridRotationPoint = {{17.125, 27.125}};
        civil.m_rotationAngle = 54.125;
        civil.m_gridAzimuth = 140.125;
        civil.m_scaleEstimationMethod = 2;
        civil.m_ambiguous141Value = 141.125;
        civil.m_enableSeaLevelCorrection = true;
        civil.m_seaLevelElevation = 142.125;
        civil.m_coordinateProjectionRadius = 143.125;
        return geo;
    };

    const auto codesOf = [](const std::vector<std::string>& projection) {
        std::vector<int> codes;
        for (const std::string& tag : projection) {
            const std::size_t colon = tag.find(':');
            if (colon == std::string::npos)
                return std::vector<int>{};
            codes.push_back(std::stoi(tag.substr(0, colon)));
        }
        return codes;
    };
    const auto readGeoData = [](const std::string& bytes, bool binary,
                                DRW_GeoData& decoded) {
        std::istringstream input(bytes);
        dxfRW parser("");
        parser.binFile = binary;
        if (binary)
            parser.reader = std::make_unique<dxfReaderBinary>(&input);
        else
            parser.reader = std::make_unique<dxfReaderAscii>(&input);
        parser.reader->setVersion("AC1027", true);
        DRW_RawDxfObject raw;
        bool reading = false;
        bool parsed = true;
        int code = 0;
        while (parser.reader->readRec(&code)) {
            if (code == 0) {
                const std::string record = parser.reader->getString();
                if (record == "GEODATA") {
                    reading = true;
                    raw.name = record;
                } else if (reading || record == "WIRE_END") {
                    break;
                }
            } else if (reading) {
                parsed = parser.captureAndParseRawDxfGroup(raw, code, decoded)
                    && parsed;
            }
        }
        return reading && parsed;
    };

    for (const bool binary : {false, true}) {
        for (const bool horizontal : {false, true}) {
            for (const std::int32_t invalidValue : {-1, 25}) {
                std::ostringstream output(std::ios::out | std::ios::binary);
                dxfRW owner("");
                owner.version = DRW::AC1027;
                owner.binFile = binary;
                owner.writer = binary
                    ? std::unique_ptr<dxfWriter>(
                          new dxfWriterBinary(&output))
                    : std::unique_ptr<dxfWriter>(
                          new dxfWriterAscii(&output));
                owner.writer->setVersion("AC1027", true);
                t.expect(owner.writer->writeString(1, "PRESERVED_PREFIX"),
                         "GEODATA unit-domain setup writes prefix");
                const std::string beforeReject = output.str();

                DRW_GeoData geo;
                geo.handle = 0x705u;
                geo.parentHandle = 0x2u;
                geo.m_hostBlockHandle = 0x3u;
                geo.m_version = 2;
                geo.m_coordinatesType = 2;
                geo.m_horizontalUnits = horizontal ? invalidValue : 6;
                geo.m_verticalUnits = horizontal ? 6 : invalidValue;
                const bool rejected = !owner.writeGeoData(&geo)
                    && output.str() == beforeReject
                    && geo.handle == 0x705u
                    && !owner.m_writeError
                    && !owner.writer->hasWriteError();

                if (horizontal)
                    geo.m_horizontalUnits = invalidValue < 0 ? 0 : 24;
                else
                    geo.m_verticalUnits = invalidValue < 0 ? 0 : 24;
                const bool retried = owner.writeGeoData(&geo)
                    && owner.writer->writeString(0, "WIRE_END");
                DRW_GeoData decoded;
                const bool readback = retried
                    && readGeoData(output.str(), binary, decoded)
                    && decoded.m_horizontalUnits == geo.m_horizontalUnits
                    && decoded.m_verticalUnits == geo.m_verticalUnits;
                t.expect(rejected && retried && readback,
                         "modern GEODATA unit enum rejects outside 0..24 atomically and retries with typed readback");
            }
        }
    }

    for (const std::int32_t objectVersion : {2, 3}) {
        for (const bool binary : {false, true}) {
            for (const std::int32_t invalidValue : {-1, 0, 5}) {
                std::ostringstream output(std::ios::out | std::ios::binary);
                dxfRW owner("");
                owner.version = DRW::AC1027;
                owner.binFile = binary;
                owner.writer = binary
                    ? std::unique_ptr<dxfWriter>(
                          new dxfWriterBinary(&output))
                    : std::unique_ptr<dxfWriter>(
                          new dxfWriterAscii(&output));
                owner.writer->setVersion("AC1027", true);
                t.expect(owner.writer->writeString(1, "PRESERVED_PREFIX"),
                         "GEODATA scale-method setup writes prefix");
                const std::string beforeReject = output.str();

                DRW_GeoData geo;
                geo.handle = 0x706u;
                geo.parentHandle = 0x2u;
                geo.m_hostBlockHandle = 0x3u;
                geo.m_version = objectVersion;
                geo.m_coordinatesType = 2;
                geo.m_scaleEstimationMethod = invalidValue;
                const bool rejected = !owner.writeGeoData(&geo)
                    && output.str() == beforeReject
                    && geo.handle == 0x706u
                    && !owner.m_writeError
                    && !owner.writer->hasWriteError();

                geo.m_scaleEstimationMethod = invalidValue < 1 ? 1 : 4;
                const bool retried = owner.writeGeoData(&geo)
                    && owner.writer->writeString(0, "WIRE_END");
                DRW_GeoData decoded;
                const bool readback = retried
                    && readGeoData(output.str(), binary, decoded)
                    && decoded.m_scaleEstimationMethod
                        == geo.m_scaleEstimationMethod;
                t.expect(rejected && retried && readback,
                         "modern GEODATA scale method rejects outside 1..4 atomically and retries with typed readback");
            }
        }
    }

    testGeoDataLegacyWriterProfiles(t, makeLegacy, codesOf);
    testGeoDataModernWriterProfiles(t, codesOf, readGeoData);

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1024;
        owner.binFile = binary;
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);
        t.expect(owner.writer->writeString(1, "PRESERVED_PREFIX"),
                 "v3 GEODATA preflight setup writes prefix");
        const std::string prefix = output.str();
        DRW_GeoData geo;
        geo.handle = 0x722u;
        geo.parentHandle = 0x2u;
        geo.m_hostBlockHandle = 0x3u;
        geo.m_version = 3;
        const bool oldRevisionRefused = !owner.writeGeoData(&geo)
            && output.str() == prefix && geo.handle == 0x722u
            && geo.parentHandle == 0x2u && geo.m_hostBlockHandle == 0x3u
            && !owner.m_writeError && !owner.writer->hasWriteError();
        owner.version = DRW::AC1027;
        geo.m_designPoint.x = std::numeric_limits<double>::quiet_NaN();
        const bool invalidRefused = !owner.writeGeoData(&geo)
            && output.str() == prefix && geo.handle == 0x722u
            && !owner.m_writeError && !owner.writer->hasWriteError();
        geo.m_designPoint.x = 12.5;
        const bool retried = owner.writeGeoData(&geo);
        t.expect(oldRevisionRefused && invalidRefused && retried
                     && geo.handle == 0x722u && geo.parentHandle == 0x2u
                     && geo.m_hostBlockHandle == 0x3u,
                 "v3 old revision and invalid field refuse atomically and retry");
    }

    {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1027;
        owner.writer = std::make_unique<dxfWriterAscii>(&output);
        t.expect(owner.writer->writeString(1, "PRESERVED_PREFIX"),
                 "unsupported GEODATA version preflight setup writes prefix");
        const std::string beforeReject = output.str();
        DRW_GeoData unsupported;
        unsupported.handle = 0x720u;
        unsupported.m_version = 4;
        t.expect(!owner.writeGeoData(&unsupported)
                     && output.str() == beforeReject
                     && !owner.m_writeError
                     && !owner.writer->hasWriteError(),
                 "unsupported GEODATA version 4 is rejected before output");

        DRW_GeoData defaultVersion;
        defaultVersion.handle = 0x721u;
        const bool wrote = owner.writeGeoData(&defaultVersion)
            && owner.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto projection = numericWireProjection(output.str(), false,
                                                      ended);
        t.expect(wrote && ended
                     && std::find(projection.begin(), projection.end(),
                                  "90:2") != projection.end()
                     && std::find(projection.begin(), projection.end(),
                                  "95:1") != projection.end()
                     && defaultVersion.m_scaleEstimationMethod == 1,
                 "unspecified GEODATA version defaults to v2 and documented no-adjustment scale method");
    }

    {
        std::vector<std::string> asciiProjection;
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1027;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            DRW_GeoData geo;
            geo.handle = 0x730u;
            geo.m_version = 2;
            std::string definition;
            for (std::size_t i = 0; i < 600; ++i)
                definition.push_back(static_cast<char>('A' + (i % 26u)));
            geo.m_coordinateSystemDefinition = definition;

            const bool wrote = owner.writeGeoData(&geo)
                && owner.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto projection = numericWireProjection(output.str(), binary,
                                                          ended);
            std::vector<int> chunkCodes;
            std::vector<std::string> chunks;
            for (const auto& tag : projection) {
                if (tag.rfind("303:", 0) == 0) {
                    chunkCodes.push_back(303);
                    chunks.push_back(tag.substr(4));
                } else if (tag.rfind("301:", 0) == 0) {
                    chunkCodes.push_back(301);
                    chunks.push_back(tag.substr(4));
                }
            }
            const std::vector<std::string> expectedChunks{
                definition.substr(0, 255), definition.substr(255, 255),
                definition.substr(510)};
            std::string joinedDefinition;
            for (const auto& chunk : chunks)
                joinedDefinition += chunk;
            t.expect(wrote && ended
                         && chunkCodes == std::vector<int>{303, 303, 301}
                         && chunks == expectedChunks
                         && joinedDefinition == definition
                         && !projection.empty()
                         && projection.back() == "0:WIRE_END",
                     binary
                         ? "long GEODATA definition preserves exact Binary DXF chunks and sentinel"
                         : "long GEODATA definition preserves exact ASCII DXF chunks and sentinel");
            if (!binary)
                asciiProjection = projection;
            else
                t.expect(projection == asciiProjection,
                         "long GEODATA ASCII and Binary DXF projections are identical");
        }
    }

    {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1027;
        owner.writer = std::make_unique<dxfWriterAscii>(&output);
        t.expect(owner.writer->writeString(1, "PRESERVED_PREFIX"),
                 "modern GEODATA schema preflight setup writes prefix");
        const std::string beforeReject = output.str();
        DRW_GeoData mixed;
        mixed.handle = 0x722u;
        mixed.m_version = 2;
        mixed.m_legacy.m_controlFlags = 1;
        const bool rejected = !owner.writeGeoData(&mixed)
            && output.str() == beforeReject
            && !owner.m_writeError
            && !owner.writer->hasWriteError();
        mixed.m_legacy.m_controlFlags = 0;
        mixed.m_geoRssTag = "unsafe\ntext";
        const bool unsafeTextRejected = !owner.writeGeoData(&mixed)
            && output.str() == beforeReject
            && !owner.m_writeError
            && !owner.writer->hasWriteError();
        mixed.m_geoRssTag.clear();
        const bool retry = owner.writeGeoData(&mixed);
        t.expect(rejected && unsafeTextRejected && retry,
                 "modern schema rejects legacy-only values then retries");
    }
}

void testGeoDataDefinitionControlRoundTrip(TestContext& t) {
    for (const std::int32_t version : {1, 2, 3}) {
        for (const bool binary : {false, true}) {
            for (const std::string& source : {std::string("Alpha\nBeta"),
                                             std::string("Alpha^JBeta"),
                                             std::string("Alpha^J\nBeta")}) {
                std::ostringstream output;
                dxfRW writer("");
                writer.version = DRW::AC1027;
                writer.binFile = binary;
                if (binary)
                    writer.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    writer.writer = std::make_unique<dxfWriterAscii>(&output);
                writer.writer->setVersion("AC1027", true);
                t.expect(writer.writer->writeString(1, "PREFIX"),
                         "GEODATA text preflight prefix");
                const std::string prefix = output.str();
                DRW_GeoData geo;
                geo.handle = 0x731u;
                geo.m_version = version;
                geo.m_coordinateSystemDefinition = source;
                if (source == "Alpha^J\nBeta") {
                    geo.m_version = 4;
                    const bool rejected = !writer.writeGeoData(&geo)
                        && output.str() == prefix && geo.handle == 0x731u
                        && geo.m_coordinateSystemDefinition == source
                        && !writer.m_writeError && !writer.writer->hasWriteError();
                    geo.m_version = version;
                    t.expect(rejected, "mixed GEODATA text survives refusal and same-writer retry");
                }
                const bool wrote = writer.writeGeoData(&geo)
                    && writer.writer->writeString(0, "WIRE_END");
                std::istringstream input(output.str());
                dxfRW parser("");
                parser.binFile = binary;
                if (binary)
                    parser.reader = std::make_unique<dxfReaderBinary>(&input);
                else
                    parser.reader = std::make_unique<dxfReaderAscii>(&input);
                parser.reader->setVersion("AC1027", true);
                DRW_GeoData decoded;
                DRW_RawDxfObject raw;
                std::string wire;
                bool reading = false, parsed = true;
                int code = 0;
                while (parser.reader->readRec(&code)) {
                    if (code == 0) {
                        const std::string record = parser.reader->getString();
                        if (record == "GEODATA") {
                            reading = true;
                            raw.name = record;
                        } else if (reading || record == "WIRE_END") {
                            break;
                        }
                    } else if (reading) {
                        if (code == 301 || (code == 303 && version != 1))
                            wire += parser.reader->getRawValue();
                        parsed = parser.captureAndParseRawDxfGroup(raw, code, decoded)
                            && parsed;
                    }
                }
                const std::string expectedWire = binary ? source
                    : source == "Alpha\nBeta" ? "Alpha^JBeta"
                    : source == "Alpha^J\nBeta" ? "Alpha^ J^JBeta" : "Alpha^ JBeta";
                t.expect(wrote && reading && parsed && wire == expectedWire
                             && decoded.m_coordinateSystemDefinition == source,
                         "GEODATA v1/v2/v3 text bytes and typed value round trip");
            }
        }
    }
    for (const auto policy : {DRW::DxfTextWritePolicy::Compatible,
                              DRW::DxfTextWritePolicy::RequireLossless}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.writer = std::make_unique<dxfWriterAscii>(&output);
        writer.writer->setVersion("AC1027", true);
        writer.writer->setTextWritePolicy(policy);
        writer.writer->writeString(1, "PREFIX");
        const std::string prefix = output.str();
        DRW_GeoData geo;
        geo.handle = 0x732u;
        geo.m_version = 1;
        geo.m_coordinateSystemDefinition = std::string(254u, 'A') + "\n";
        const bool rejected = !writer.writeGeoData(&geo)
            && output.str() == prefix && geo.handle == 0x732u
            && !writer.m_writeError && !writer.writer->hasWriteError();
        geo.m_coordinateSystemDefinition = std::string(253u, 'A') + "\n";
        const bool retried = writer.writeGeoData(&geo);
        t.expect(rejected && retried
                     && output.str().find(std::string(253u, 'A') + "^J") != std::string::npos,
                 "v1 ASCII definition measures actual LF escape at the 255-byte boundary");
    }
    {
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = true;
        writer.writer = std::make_unique<dxfWriterBinary>(&output);
        writer.writer->setVersion("AC1027", true);
        writer.writer->setTextWritePolicy(DRW::DxfTextWritePolicy::Compatible);
        writer.writer->writeString(1, "PREFIX");
        const std::string prefix = output.str();
        DRW_GeoData geo;
        geo.handle = 0x733u;
        geo.m_version = 1;
        geo.m_coordinateSystemDefinition = std::string(255u, 'A') + char(0xFF);
        const bool rejected = !writer.writeGeoData(&geo)
            && output.str() == prefix && geo.handle == 0x733u
            && !writer.m_writeError && !writer.writer->hasWriteError();
        geo.m_coordinateSystemDefinition = std::string(254u, 'A') + char(0xFF);
        const std::string expected = geo.m_coordinateSystemDefinition;
        const bool retried = writer.writeGeoData(&geo);
        t.expect(rejected && retried && output.str().find(expected) != std::string::npos,
                 "v1 compatible Binary definition preserves byte boundary and malformed UTF-8");
    }
}

// Optional independently produced witness: the input is created from scratch
// by ezdxf, then converted to AC1027 DWG by ODA. It is deliberately not a
// repository fixture and this selected-record check makes no whole-file claim.
void testPhysicalGeoDataV3SelectedRecord(TestContext& t, const std::string& path) {
    dx_data data;
    dx_iface importer;
    const bool imported = importer.fileImport(path, &data, false);
    if (!imported || data.geoDataObjects.size() != 1u) {
        t.expect(false, "physical v3 GEODATA callback is captured once");
        return;
    }
    const DRW_GeoData& original = data.geoDataObjects.begin()->second;
    if (original.handle != 0x30u || original.parentHandle != 0x2Fu
        || original.m_hostBlockHandle != 0x17u || original.m_version != 3
        || original.reactorHandles.size() != 1u
        || original.reactorHandles[0] != 0x2Fu
        || original.m_coordinatesType != 1
        || original.m_designPoint.x != 100.0
        || original.m_designPoint.y != 200.0
        || original.m_referencePoint.x != 1718030.0
        || original.m_referencePoint.y != 5921664.0
        || original.m_horizontalUnits != 6 || original.m_verticalUnits != 6
        || !original.m_points.empty() || !original.m_faces.empty()) {
        t.expect(false, "physical v3 source fields, owner and host match ODA output");
        return;
    }
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1027;
        writer.binFile = binary;
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);
        writer.writer->setVersion("AC1027", true);
        writer.setHandleRemap({{0x2Fu, 0xA2u}, {0x17u, 0xA3u}});
        DRW_GeoData selected = original;
        const bool wrote = writer.writeGeoData(&selected)
            && writer.writer->writeString(0, "WIRE_END");

        std::istringstream input(output.str());
        dxfRW parser("");
        parser.binFile = binary;
        if (binary)
            parser.reader = std::make_unique<dxfReaderBinary>(&input);
        else
            parser.reader = std::make_unique<dxfReaderAscii>(&input);
        parser.reader->setVersion("AC1027", true);
        DRW_GeoData decoded;
        DRW_RawDxfObject raw;
        bool reading = false, parsed = true;
        int code = 0;
        while (parser.reader->readRec(&code)) {
            if (code == 0) {
                const std::string record = parser.reader->getString();
                if (record == "GEODATA") {
                    reading = true;
                    raw.name = record;
                } else if (reading || record == "WIRE_END") {
                    break;
                }
            } else if (reading) {
                parsed = parser.captureAndParseRawDxfGroup(raw, code, decoded)
                    && parsed;
            }
        }
        if (!wrote || !reading || !parsed
            || decoded.m_coordinateSystemDefinition != original.m_coordinateSystemDefinition
            || decoded.reactorHandles.size() != 1u) {
            std::cerr << "physical GEODATA diagnostics: binary=" << binary
                      << " wrote=" << wrote << " reading=" << reading
                      << " parsed=" << parsed
                      << " parent=" << decoded.parentHandle
                      << " host=" << decoded.m_hostBlockHandle
                      << " reactors=" << decoded.reactorHandles.size()
                      << " XML=" << decoded.m_coordinateSystemDefinition.size()
                      << "/" << original.m_coordinateSystemDefinition.size()
                      << " writeError=" << writer.m_writeError
                      << " wireError=" << writer.writer->hasWriteError()
                      << '\n';
        }
        t.expect(wrote && reading && parsed && decoded.m_version == 3
                     && decoded.handle == original.handle
                     && decoded.parentHandle == 0xA2u
                     && decoded.m_hostBlockHandle == 0xA3u
                     && decoded.reactorHandles.size() == 1u
                     && decoded.reactorHandles[0] == 0xA2u
                     && decoded.m_coordinatesType == original.m_coordinatesType
                     && decoded.m_designPoint.x == original.m_designPoint.x
                     && decoded.m_designPoint.y == original.m_designPoint.y
                     && decoded.m_designPoint.z == original.m_designPoint.z
                     && decoded.m_referencePoint.x == original.m_referencePoint.x
                     && decoded.m_referencePoint.y == original.m_referencePoint.y
                     && decoded.m_referencePoint.z == original.m_referencePoint.z
                     && decoded.m_horizontalUnitScale == original.m_horizontalUnitScale
                     && decoded.m_verticalUnitScale == original.m_verticalUnitScale
                     && decoded.m_horizontalUnits == original.m_horizontalUnits
                     && decoded.m_verticalUnits == original.m_verticalUnits
                     && decoded.m_upDirection.x == original.m_upDirection.x
                     && decoded.m_upDirection.y == original.m_upDirection.y
                     && decoded.m_upDirection.z == original.m_upDirection.z
                     && decoded.m_northDirection.x == original.m_northDirection.x
                     && decoded.m_northDirection.y == original.m_northDirection.y
                     && decoded.m_scaleEstimationMethod == original.m_scaleEstimationMethod
                     && decoded.m_userSpecifiedScaleFactor == original.m_userSpecifiedScaleFactor
                     && decoded.m_enableSeaLevelCorrection == original.m_enableSeaLevelCorrection
                     && decoded.m_seaLevelElevation == original.m_seaLevelElevation
                     && decoded.m_coordinateProjectionRadius == original.m_coordinateProjectionRadius
                     && decoded.m_coordinateSystemDefinition == original.m_coordinateSystemDefinition
                     && decoded.m_geoRssTag == original.m_geoRssTag
                     && decoded.m_observationFromTag == original.m_observationFromTag
                     && decoded.m_observationToTag == original.m_observationToTag
                     && decoded.m_observationCoverageTag == original.m_observationCoverageTag
                     && decoded.m_points.empty() && decoded.m_faces.empty(),
                 "physical v3 selected record preserves fields and remaps owner/host");
    }
}

void testGeneratedDictionaryGroupCommonMetadata(TestContext& t) {
    for (const DRW::Version version : {DRW::AC1014, DRW::AC1015,
                                       DRW::AC1021, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            for (const bool metadata : {false, true}) {
                for (const bool retained : {false, true}) {
                    const auto configure = [metadata, retained](auto& entry) {
                        if (!metadata)
                            return true;
                        entry.reactorHandles = {0x1110u};
                        entry.xDictHandle = 0x2110u;
                        entry.appData.push_back({{102, std::string("{GENERATED_META")},
                            {1, std::string("alpha")}, {70, 7},
                            {320, std::string("1110")}, {102, std::string("}")}});
                        if (retained) {
                            entry.appData.push_back({{102, std::string("ACAD_REACTORS")},
                                {330, std::string("1110")}, {102, std::string("}")}});
                            entry.appData.push_back({{102, std::string("ACAD_XDICTIONARY")},
                                {360, std::string("2110")}, {102, std::string("}")}});
                        }
                        return entry.addExtData(std::make_unique<DRW_Variant>(
                                   1001, std::string("GENERATED_META_APP")))
                            && entry.addExtData(std::make_unique<DRW_Variant>(
                                   1000, std::string("trailing")));
                    };
                    DRW_Dictionary dictionary;
                    dictionary.handle = 0x500u;
                    dictionary.parentHandle = 0xCu;
                    dictionary.m_entries.push_back({"CHILD", 0x700u});
                    DRW_Group group;
                    group.handle = 0x600u;
                    group.name = "GENERATED_GROUP";
                    group.m_entityHandles = {0x900u};
                    t.expect(configure(dictionary) && configure(group),
                             "generated object carriers accept common metadata");
                    std::ostringstream output;
                    dxfRW owner("");
                    owner.version = version;
                    owner.binFile = binary;
                    owner.setNamedDictObjects({dictionary});
                    owner.setGroups({group});
                    owner.setHandleRemap({{0x1110u, 0xA110u}, {0x2110u, 0xB110u}});
                    owner.m_writingContext.sourceHandleToMintedMap.emplace(0x900u, 0x901u);
                    if (binary)
                        owner.writer = std::make_unique<dxfWriterBinary>(&output);
                    else
                        owner.writer = std::make_unique<dxfWriterAscii>(&output);
                    ProfileProbeInterface interface_;
                    owner.iface = &interface_;
                    interface_.dxfW = &owner;
                    t.expect(owner.writeObjects() && owner.writer->writeString(0, "WIRE_END"),
                             "actual generated dictionary/GROUP writer publishes");
                    bool ended = false;
                    const auto tags = numericWireProjection(output.str(), binary, ended);
                    t.expect(ended, "generated object metadata preserves next record");
                    std::vector<std::vector<std::string>> records;
                    for (const auto& tag : tags) {
                        if (tag.rfind("0:", 0) == 0)
                            records.emplace_back();
                        if (!records.empty())
                            records.back().push_back(tag);
                    }
                    int selected = 0;
                    for (const auto& record : records) {
                        const bool named = std::find(record.begin(), record.end(), "5:500") != record.end();
                        const bool grouped = !record.empty() && record.front() == "0:GROUP";
                        if (!named && !grouped)
                            continue;
                        ++selected;
                        const auto subclass = std::find_if(record.begin(), record.end(),
                            [](const auto& tag) { return tag.rfind("100:", 0) == 0; });
                        if (metadata) {
                            for (const char* marker : {"102:{GENERATED_META", "102:{ACAD_REACTORS",
                                                       "102:{ACAD_XDICTIONARY"}) {
                                const auto value = std::find(record.begin(), record.end(), marker);
                                t.expect(value != record.end() && value < subclass
                                             && std::count(record.begin(), record.end(), marker) == 1,
                                         "generated common groups emit once before subclasses");
                            }
                            for (const char* value : {"1:alpha", "70:7", "320:1110",
                                                      "330:A110", "360:B110"})
                                t.expect(std::find(record.begin(), record.end(), value) < subclass,
                                         "generated common fields preserve arbitrary/remapped values");
                            const auto xdata = std::find(record.begin(), record.end(),
                                                         "1001:GENERATED_META_APP");
                            t.expect(xdata != record.end() && record.end() - xdata == 2
                                         && *(xdata + 1) == "1000:trailing",
                                     "generated objects keep XDATA trailing after body");
                        } else {
                            t.expect(std::none_of(record.begin(), record.end(), [](const auto& tag) {
                                return tag.rfind("102:", 0) == 0 || tag.rfind("1001:", 0) == 0;
                            }), "default generated objects gain no metadata groups");
                        }
                        const auto cloningTag = std::find(
                            record.begin(), record.end(),
                            "281:" + std::to_string(dictionary.cloning));
                        const auto cloningTagCount = std::count_if(
                            record.begin(), record.end(), [](const auto& tag) {
                                return tag.rfind("281:", 0) == 0;
                            });
                        const bool dictionaryMatch = version > DRW::AC1014
                            ? cloningTag != record.end() && cloningTagCount == 1
                            : cloningTagCount == 0;
                        const bool defaultsMatch = named
                            ? (dictionaryMatch
                               && std::find(record.begin(), record.end(), "350:700") != record.end())
                            : (std::find(record.begin(), record.end(), "70:0") != record.end()
                               && std::find(record.begin(), record.end(), "71:1") != record.end()
                               && std::find(record.begin(), record.end(), "340:901") != record.end());
                        t.expect(defaultsMatch,
                                 "generated dictionary/GROUP defaults, version gates and member mapping stay intact");
                    }
                    t.expect(selected == 2, "generated path checks named dictionary and GROUP separately");
                }
            }
        }
    }
}

void testCustomTextNumericWireKinds(TestContext& t) {
    expectTypedNumericWire(t, [](dxfRW& writer) {
        DRW_RText text;
        text.text = "RTEXT_AFTER_FLAGS";
        text.m_rTextFlags = 3;
        return writer.writeRText(&text);
    }, {"70:3", "1:RTEXT_AFTER_FLAGS"}, "RTEXT typed numeric sentinel writes");
    expectTypedNumericWire(t, [](dxfRW& writer) {
        DRW_ArcAlignedText text;
        text.text = "ARC_FLAGS";
        text.m_rawColor = 70001;
        text.m_characterSet = 2;
        text.m_pitchAndFamily = 3;
        text.m_isShx = text.m_isBold = text.m_isItalic = text.m_isUnderlined = 1;
        text.m_alignment = 2;
        text.m_isReverse = 1;
        text.m_wizardFlag = 3;
        text.m_textPosition = 2;
        text.m_textDirection = 1;
        return writer.writeArcAlignedText(&text);
    }, {"90:70001", "77:2", "78:3", "79:1", "74:1", "75:1", "76:1",
        "72:2", "70:1", "280:3", "73:2", "71:1", "210:0x0p+0"},
       "ARCALIGNEDTEXT typed numeric sentinel writes");
    for (const int invalid : {-32769, 65536}) {
        expectTypedNumericRangeRejected(t, [invalid](dxfRW& writer) {
            DRW_RText text;
            text.m_rTextFlags = invalid;
            return writer.writeRText(&text);
        });
        const std::array<int DRW_ArcAlignedText::*, 11> fields{
            &DRW_ArcAlignedText::m_characterSet,
            &DRW_ArcAlignedText::m_pitchAndFamily,
            &DRW_ArcAlignedText::m_isShx, &DRW_ArcAlignedText::m_isBold,
            &DRW_ArcAlignedText::m_isItalic, &DRW_ArcAlignedText::m_isUnderlined,
            &DRW_ArcAlignedText::m_alignment, &DRW_ArcAlignedText::m_isReverse,
            &DRW_ArcAlignedText::m_wizardFlag,
            &DRW_ArcAlignedText::m_textPosition,
            &DRW_ArcAlignedText::m_textDirection};
        for (const auto field : fields)
            expectTypedNumericRangeRejected(t, [invalid, field](dxfRW& writer) {
                DRW_ArcAlignedText text;
                text.*field = invalid;
                return writer.writeArcAlignedText(&text);
            });
    }
}

void testLayoutStyleNumericWireKinds(TestContext& t) {
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1032;
        owner.binFile = binary;
        owner.setHandleRemap({{0xA706u, 0xB706u}});
        owner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        owner.writer->setRecordInventoryEnabled(true, 8u);
        DRW_Layout layout;
        layout.handle = 0xA706u;
        layout.name = "LAYOUT_SOURCE_IDENTITY";
        layout.orthoViewType = 1;
        const bool wrote = owner.writeLayout(&layout);
        const auto identity = owner.m_writingContext
            .sourceHandleToWrittenObjectMap.find(0xA706u);
        bool identityBound = wrote
            && identity != owner.m_writingContext
                               .sourceHandleToWrittenObjectMap.end()
            && identity->second == 0xB706u
            && owner.writer->recordHandleCount(0xB706u) == 1u
            && owner.writer->recordHandleHasIdentity(
                0xB706u, "LAYOUT", "");
        const std::string committedBytes = output.str();
        owner.setHandleRemap({{0xA706u, 0xB707u}});
        DRW_Layout duplicate;
        duplicate.handle = 0xA706u;
        duplicate.name = "DUPLICATE_LAYOUT_SOURCE_IDENTITY";
        duplicate.orthoViewType = 1;
        const bool duplicateRolledBack = !owner.writeLayout(&duplicate)
            && output.str() == committedBytes
            && owner.m_writingContext.sourceHandleToWrittenObjectMap.at(
                   0xA706u) == 0xB706u
            && owner.writer->recordHandleCount(0xB707u) == 0u;

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap({{0xA708u, 0xB708u}});
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        retryOwner.writer->setRecordInventoryEnabled(true, 4u);
        DRW_Layout corrected;
        corrected.handle = 0xA708u;
        corrected.name = "LAYOUT_CORRECTED_RETRY";
        corrected.orthoViewType = 1;
        const bool retried = retryOwner.writeLayout(&corrected)
            && retryOwner.m_writingContext.sourceHandleToWrittenObjectMap.at(
                   0xA708u) == 0xB708u
            && retryOwner.writer->recordHandleCount(0xB708u) == 1u;
        const std::string encoding = binary ? "binary" : "ASCII";
        t.expect(identityBound,
                 (encoding + " LAYOUT binds its remapped source identity")
                     .c_str());
        t.expect(duplicateRolledBack,
                 (encoding + " LAYOUT duplicate binding rolls back")
                     .c_str());
        t.expect(retried,
                 (encoding + " LAYOUT retries after duplicate binding")
                     .c_str());
    }

    expectTypedNumericWire(t, [](dxfRW& writer) {
        writer.setHandleRemap({{0xA700u, 0xB700u},
                               {0xA701u, 0xB701u},
                               {0xA702u, 0xB702u},
                               {0xA703u, 0xB703u},
                               {0xA704u, 0xB704u},
                               {0xA705u, 0xB705u}});
        DRW_Layout layout;
        layout.handle = 0xA706u;
        layout.parentHandle = 0xA700u;
        layout.name = "WIRE_LAYOUT_LINKS";
        layout.orthoViewType = 1;
        layout.shadePlotHandle.ref = 0xA702u;
        layout.paperSpaceBlockRecordHandle.ref = 0xA701u;
        layout.lastActiveViewportHandle.ref = 0xA703u;
        layout.namedUcsHandle.ref = 0xA704u;
        layout.baseUcsHandle.ref = 0xA705u;
        return writer.writeLayout(&layout);
    }, {"330:B700", "330:B701", "333:B702", "331:B703",
        "345:B704", "346:B705"},
       "LAYOUT typed structural references use the source handle remap");
    expectTypedNumericWire(t, [](dxfRW& writer) {
        DRW_Layout layout;
        layout.handle = 0x210u;
        layout.name = "WIRE_LAYOUT";
        layout.tabOrder = 3;
        layout.limMinX = 1.25;
        return writer.writeLayout(&layout);
    }, {"71:3", "10:0x1.4p+0"}, "LAYOUT typed numeric sentinel writes");
    expectTypedNumericWire(t, [](dxfRW& writer) {
        DRW_MLeaderStyle style;
        style.handle = 0x211u;
        style.name = "WIRE_MLEADERSTYLE";
        style.styleVersion = 2;
        style.contentType = 2;
        style.drawMLeaderOrder = 1;
        style.drawLeaderOrder = 1;
        style.maxLeaderPoints = 70001;
        style.leaderType = 1;
        style.leftAttachment = 3;
        style.rightAttachment = 4;
        style.textAngleType = 2;
        style.textAlignmentType = 1;
        style.blockConnectionType = 1;
        style.attachmentDirection = 1;
        style.topAttachment = 9;
        style.bottomAttachment = 10;
        style.textExtended = true;
        return writer.writeMLeaderStyle(&style);
    }, {"179:2", "170:2", "171:1", "172:1", "90:70001", "173:1",
        "174:3", "178:4", "175:2", "176:1", "177:1", "271:1",
        "273:9", "272:10", "298:1"},
       "MLEADERSTYLE typed numeric sentinel writes");
    for (const int invalid : {-32769, 65536})
        expectTypedNumericRangeRejected(t, [invalid](dxfRW& writer) {
            DRW_Layout layout;
            layout.handle = 0x212u;
            layout.tabOrder = invalid;
            return writer.writeLayout(&layout);
        });
}

void testCellStyleMapIdentityBinding(TestContext& t) {
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1027;
        owner.binFile = binary;
        owner.setHandleRemap({{0xA709u, 0xB709u}});
        owner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        owner.writer->setRecordInventoryEnabled(true, 8u);
        DRW_CellStyleMap map;
        map.handle = 0xA709u;
        map.parentHandle = 0xCu;
        const bool wrote = owner.writeCellStyleMap(&map);
        const auto identity = owner.m_writingContext
            .sourceHandleToWrittenObjectMap.find(0xA709u);
        const bool identityBound = wrote
            && identity != owner.m_writingContext
                               .sourceHandleToWrittenObjectMap.end()
            && identity->second == 0xB709u
            && owner.writer->recordHandleCount(0xB709u) == 1u
            && owner.writer->recordHandleHasIdentity(
                0xB709u, "CELLSTYLEMAP", "");
        const std::string committedBytes = output.str();

        owner.setHandleRemap({{0xA709u, 0xB70Au}});
        DRW_CellStyleMap duplicate;
        duplicate.handle = 0xA709u;
        duplicate.parentHandle = 0xCu;
        const bool duplicateRolledBack = !owner.writeCellStyleMap(&duplicate)
            && output.str() == committedBytes
            && owner.m_writingContext.sourceHandleToWrittenObjectMap.at(
                   0xA709u) == 0xB709u
            && owner.writer->recordHandleCount(0xB70Au) == 0u;

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1027;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap({{0xA70Bu, 0xB70Bu}});
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        retryOwner.writer->setRecordInventoryEnabled(true, 4u);
        DRW_CellStyleMap corrected;
        corrected.handle = 0xA70Bu;
        corrected.parentHandle = 0xCu;
        const bool retried = retryOwner.writeCellStyleMap(&corrected)
            && retryOwner.m_writingContext.sourceHandleToWrittenObjectMap.at(
                   0xA70Bu) == 0xB70Bu
            && retryOwner.writer->recordHandleCount(0xB70Bu) == 1u;

        std::ostringstream promotionOutput;
        dxfRW promotionOwner("");
        promotionOwner.version = DRW::AC1027;
        promotionOwner.binFile = binary;
        promotionOwner.setHandleRemap({{0xA70Cu, 0xB70Cu}});
        promotionOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&promotionOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&promotionOutput));
        promotionOwner.writer->setRecordInventoryEnabled(true, 4u);
        promotionOwner.m_writingContext.sourceHandleToMintedMap.emplace(
            0xA70Cu, 0xB70Cu);
        promotionOwner.m_writingContext.sourceHandleToWrittenObjectMap.emplace(
            0xA70Cu, 0xB70Cu);
        DRW_CellStyleMap conflictedPromotion;
        conflictedPromotion.handle = 0xA70Cu;
        conflictedPromotion.parentHandle = 0xCu;
        const bool promotionRollback =
            !promotionOwner.writeCellStyleMap(&conflictedPromotion)
            && promotionOutput.str().empty()
            && promotionOwner.m_writingContext.sourceHandleToMintedMap.at(
                   0xA70Cu) == 0xB70Cu
            && promotionOwner.m_writingContext.sourceHandleToWrittenObjectMap
                   .at(0xA70Cu) == 0xB70Cu
            && promotionOwner.writer->recordHandleCount(0xB70Cu) == 0u;

        std::ostringstream promotedOutput;
        dxfRW promotedOwner("");
        promotedOwner.version = DRW::AC1027;
        promotedOwner.binFile = binary;
        promotedOwner.setHandleRemap({{0xA70Du, 0xB70Du}});
        promotedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&promotedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&promotedOutput));
        promotedOwner.writer->setRecordInventoryEnabled(true, 4u);
        promotedOwner.m_writingContext.sourceHandleToMintedMap.emplace(
            0xA70Du, 0xB70Du);
        DRW_CellStyleMap promoted;
        promoted.handle = 0xA70Du;
        promoted.parentHandle = 0xCu;
        const bool promotionSucceeded = promotedOwner.writeCellStyleMap(&promoted)
            && promotedOwner.m_writingContext.sourceHandleToMintedMap.count(
                   0xA70Du) == 0u
            && promotedOwner.m_writingContext.sourceHandleToWrittenObjectMap
                   .at(0xA70Du) == 0xB70Du
            && promotedOwner.writer->recordHandleCount(0xB70Du) == 1u;
        const std::string encoding = binary ? "binary" : "ASCII";
        t.expect(identityBound,
                 (encoding + " CELLSTYLEMAP binds its remapped identity")
                     .c_str());
        t.expect(duplicateRolledBack,
                 (encoding + " CELLSTYLEMAP duplicate binding rolls back")
                     .c_str());
        t.expect(retried,
                 (encoding + " CELLSTYLEMAP corrected retry succeeds")
                     .c_str());
        t.expect(promotionRollback,
                 (encoding + " CELLSTYLEMAP failed promotion restores minted identity")
                     .c_str());
        t.expect(promotionSucceeded,
                 (encoding + " CELLSTYLEMAP promotes emitted identity")
                     .c_str());
    }
}

void testEntityNumericWireKinds(TestContext& t) {
    expectTypedNumericWire(t, [](dxfRW& writer) {
        DRW_SectionObject section;
        section.m_state = 1;
        section.m_flags = 2;
        section.m_name = "WIRE_SECTION";
        section.m_indicatorAlpha = 64;
        section.m_indicatorColor = 231;
        section.m_verts.emplace_back(1.0, 2.0, 3.0);
        return writer.writeSectionObject(&section);
    }, {"63:231", "92:1", "11:0x1p+0", "93:0"},
       "SECTIONOBJECT typed numeric sentinel writes");
    expectTypedNumericWire(t, [](dxfRW& writer) {
        DRW_MLeader leader;
        DRW_MLeaderRoot root;
        DRW_MLeaderLeaderLine line;
        line.points.emplace_back(1.0, 2.0, 3.0);
        line.lineWeight = 35;
        line.arrowSize = 1.25;
        root.leaderLines.push_back(line);
        leader.context.roots.push_back(root);
        return writer.writeMultiLeader(&leader);
    }, {"171:35", "40:0x1.4p+0", "305:}"},
       "MLEADER context typed numeric sentinel writes");
    expectTypedNumericWire(t, [](dxfRW& writer) {
        DRW_NavisworksModel model;
        model.flags = 0x1234u;
        model.unitFactor = 0.5;
        return writer.writeNavisworksModel(&model);
    }, {"70:4660", "40:0x1p-1"},
       "coordination model typed numeric sentinel writes");
    for (const std::uint32_t invalid : {65536u, 0xffffffffu})
        expectTypedNumericRangeRejected(t, [invalid](dxfRW& writer) {
            DRW_SectionObject section;
            section.m_indicatorColor = invalid;
            return writer.writeSectionObject(&section);
        });
    for (const int invalid : {-32769, 65536})
        expectTypedNumericRangeRejected(t, [invalid](dxfRW& writer) {
            DRW_MLeader leader;
            DRW_MLeaderRoot root;
            DRW_MLeaderLeaderLine line;
            line.lineWeight = invalid;
            root.leaderLines.push_back(line);
            leader.context.roots.push_back(root);
            return writer.writeMultiLeader(&leader);
        });
}

void testImageObjectNumericWireKinds(TestContext& t) {
    // Version 0 is the ordinary IMAGEDEF value. Retaining a larger caller-
    // supplied integer tests the I32 carrier, not native support for that
    // hypothetical image-definition revision.
    for (const int imageVersion : {0, 70001, 2147483647}) {
        expectTypedNumericWire(t, [imageVersion](dxfRW& writer) {
            ProfileProbeInterface interface_;
            writer.iface = &interface_;
            interface_.dxfW = &writer;
            auto definition = std::make_unique<DRW_ImageDef>();
            definition->handle = 0x300u;
            definition->name = "runtime-only.png";
            definition->imgVersion = imageVersion;
            definition->u = 32.0;
            definition->v = 16.0;
            definition->up = 1.0;
            definition->vp = 1.0;
            definition->reactors.emplace("301", "302");
            writer.imageDef.push_back(definition.release());
            return writer.writeObjects();
        }, {"90:2", "330:302", "90:" + std::to_string(imageVersion),
            "1:runtime-only.png", "10:0x1p+5", "20:0x1p+4"},
           "generated image OBJECTS typed numeric sentinel writes");
    }

    for (const std::uint16_t displayFrame : {0u, 1u}) {
        expectTypedNumericWire(t, [displayFrame](dxfRW& writer) {
            DRW_WipeoutVariables variables;
            variables.handle = 0x303u;
            variables.parentHandle = 0x304u;
            variables.m_displayFrame = displayFrame;
            return writer.writeWipeoutVariables(&variables);
        }, {"70:" + std::to_string(displayFrame)},
           "WIPEOUTVARIABLES documented DXF display modes");
    }
    for (const std::uint16_t unsupported : {2u, 3u, 65535u}) {
        expectTypedNumericRangeRejected(t, [unsupported](dxfRW& writer) {
            DRW_WipeoutVariables variables;
            variables.handle = 0x303u;
            variables.parentHandle = 0x304u;
            variables.m_displayFrame = unsupported;
            return writer.writeWipeoutVariables(&variables);
        });
    }

    class TestableWipeoutVariables final : public DRW_WipeoutVariables {
    public:
        using DRW_WipeoutVariables::parseCode;
    };
    const auto parseFrame = [](std::int32_t wireValue,
                               std::uint16_t initialValue,
                               std::uint16_t expectedValue,
                               bool expectedResult) {
        std::stringstream input("70\n" + std::to_string(wireValue) + "\n");
        std::unique_ptr<dxfReader> reader(
            new dxfReaderAscii(&input));
        TestableWipeoutVariables variables;
        variables.m_displayFrame = initialValue;
        int code = 0;
        const bool recordRead = reader->readRec(&code);
        if (!recordRead)
            return !expectedResult && variables.m_displayFrame == initialValue;
        return code == 70
            && variables.parseCode(code, reader) == expectedResult
            && variables.m_displayFrame == expectedValue;
    };
    for (const auto& accepted : {
             std::pair<std::int32_t, std::uint16_t>{-32768, 32768u},
             {-1, 65535u}, {0, 0u}, {1, 1u}, {2, 2u}, {32767, 32767u}}) {
        t.expect(parseFrame(accepted.first, 0x1234u, accepted.second, true),
                 "WIPEOUTVARIABLES parser retains signed-16-bit group 70 values");
    }
    for (const std::int32_t outOfRange : {-32769, 32768, 65535, 65536}) {
        t.expect(parseFrame(outOfRange, 0x1234u, 0x1234u, false),
                 "WIPEOUTVARIABLES parser rejects group 70 outside signed-16-bit range without mutation");
    }
}

void testImageDefinitionReactorCountBound(TestContext& t) {
    constexpr std::size_t kOverLimitReactorCount = 1000001u;
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1032;
        writer.binFile = binary;
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);
        auto definition = std::make_unique<DRW_ImageDef>();
        definition->handle = 0x300u;
        definition->name = "reactor-count-control.png";
        definition->reactorHandles.assign(kOverLimitReactorCount, 0x301u);
        writer.imageDef.push_back(definition.release());
        t.expect(!writer.writeObjects() && output.str().empty(),
                 "IMAGEDEF reactor vectors above the bounded count refuse without publishing");
    }
}

void testImageDefinitionCountBound(TestContext& t) {
    const std::size_t overLimitDefinitionCount =
        DRW_Dictionary::kMaxEntries + 1u;
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1032;
        writer.binFile = binary;
        if (binary)
            writer.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            writer.writer = std::make_unique<dxfWriterAscii>(&output);
        writer.imageDef.resize(overLimitDefinitionCount, nullptr);
        t.expect(!writer.writeObjects() && output.str().empty(),
                 "IMAGEDEF sets above the DXF dictionary count refuse before staging or publication");
    }
}

void testSectionObjectIndicatorColorWire(TestContext& t) {
    const auto expectCmcLossRejected = [&t](
            const std::function<bool(dxfRW&)>& emit) {
        for (const bool binary : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            if (binary)
                owner.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                owner.writer = std::make_unique<dxfWriterAscii>(&output);
            t.expect(!emit(owner) && output.str().empty(),
                     "SECTIONOBJECT rejects unmapped CMC color metadata before output");
        }
    };
    expectTypedNumericWire(t, [](dxfRW& writer) {
        DRW_SectionObject section;
        section.m_indicatorColor = 231u;
        return writer.writeSectionObject(&section);
    }, {"63:231"}, "SECTIONOBJECT indicator color uses group 63");
    expectCmcLossRejected([](dxfRW& writer) {
        DRW_SectionObject section;
        section.m_indicatorColor = 256u;
        section.m_indicatorColorRgb = 0u;
        return writer.writeSectionObject(&section);
    });
    expectCmcLossRejected([](dxfRW& writer) {
        DRW_SectionObject section;
        section.m_indicatorColorName = "unmapped-name";
        return writer.writeSectionObject(&section);
    });
    expectCmcLossRejected([](dxfRW& writer) {
        DRW_SectionObject section;
        section.m_indicatorColorBookName = "unmapped-book";
        return writer.writeSectionObject(&section);
    });
}

void testDxfBinaryRawBoundaryReplay(TestContext& t) {
    const DRW_RawDxfObject object = rawBinaryBoundaryObject();
    std::string output;
    t.expect(writeRawBinaryBoundaryObject(object, output),
             "binary DXF raw boundary object writes");
    t.expect(!output.empty(), "binary DXF raw boundary object commits bytes");

    std::stringstream records(output);
    dxfReaderBinary reader(&records);
    const std::vector<int> expectedCodes {0, 5, 90, 91, 1004};
    const std::vector<dxfReader::TYPE> expectedTypes {
        dxfReader::STRING, dxfReader::STRING, dxfReader::INT32,
        dxfReader::INT32, dxfReader::BINARY};
    int code = 0;
    std::size_t index = 0;
    while (reader.readRec(&code)) {
        t.expect(index < expectedCodes.size() && code == expectedCodes[index],
                 "binary DXF raw replay code order matches source");
        t.expect(index < expectedTypes.size() && reader.type == expectedTypes[index],
                 "binary DXF raw replay type matches classifier");
        if (index == 0)
            t.expect(reader.getString() == "RAW_BINARY_BOUNDARY",
                     "binary DXF raw replay preserves object name");
        if (index == 1)
            t.expect(reader.getString() == "2A",
                     "binary DXF raw replay preserves handle spelling");
        if (index == 2)
            t.expect(reader.getInt32() == 2147483647,
                     "binary DXF raw replay preserves code 90 value");
        if (index == 3)
            t.expect(reader.getInt32() == -7,
                     "binary DXF raw replay preserves code 91 value");
        if (index == 4)
            t.expect(reader.getString() == "ABCD",
                     "binary DXF raw replay preserves code 1004 bytes");
        ++index;
    }
    t.expect(index == expectedCodes.size(),
             "binary DXF raw replay parser consumes complete object");

    const DRW_RawDxfSection section = rawBinaryBoundarySection();
    output.clear();
    t.expect(writeRawBinaryBoundarySection(section, output),
             "binary DXF raw boundary section writes");
    std::stringstream sectionRecords(output);
    dxfReaderBinary sectionReader(&sectionRecords);
    const std::vector<int> expectedSectionCodes {0, 2, 90, 91, 1004, 0};
    index = 0;
    while (sectionReader.readRec(&code)) {
        t.expect(index < expectedSectionCodes.size()
                     && code == expectedSectionCodes[index],
                 "binary DXF raw section framing matches source");
        ++index;
    }
    t.expect(index == expectedSectionCodes.size(),
             "binary DXF raw section parser consumes SECTION and ENDSEC");

    DRW_RawDxfObject badNumeric = object;
    badNumeric.groups[1] = DRW_Variant(90, std::string("2147483647"));
    output.clear();
    t.expect(!writeRawBinaryBoundaryObject(badNumeric, output)
                 && output.empty(),
             "binary DXF raw replay rejects string for typed 32-bit code");
    output.clear();
    t.expect(!writeRawBinaryBoundaryObject(badNumeric, output)
                 && output.empty(),
             "binary DXF raw replay rejects string for typed numeric boundary");

    DRW_RawDxfObject badBinary = object;
    badBinary.groups[3] = DRW_Variant(1004, std::string("ABC"));
    output.clear();
    t.expect(!writeRawBinaryBoundaryObject(badBinary, output)
                 && output.empty(),
             "binary DXF raw replay rejects odd binary chunk");
}

void testDxfBinaryRawSectionCaptureReplay(TestContext& t) {
    const dxfRW::DxfCompatibilityProfile profiles[] = {
        dxfRW::DxfCompatibilityProfile::StandaloneSafe,
        dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy};
    for (const dxfRW::DxfCompatibilityProfile profile : profiles) {
        const bool legacy = profile
            == dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy;
        const int profileCode = legacy ? 482 : 470;
        const int firstNumericCode = legacy ? 260 : 90;
        const int secondNumericCode = legacy ? 269 : 91;
        std::ostringstream source;
        dxfWriterBinary sourceWriter(&source);
        if (legacy)
            sourceWriter.setClassifierProfile(
                DxfClassifierProfile::LibreCadMasterLegacy);
        sourceWriter.writeString(0, "SECTION");
        sourceWriter.writeString(2, "LOCAL_BINARY_CAPTURE");
        if (legacy)
            sourceWriter.writeBool(260, true);
        else
            sourceWriter.writeInt32(firstNumericCode, 2147483647);
        if (legacy)
            sourceWriter.writeBool(269, true);
        else
            sourceWriter.writeInt32(secondNumericCode, -7);
        if (legacy)
            sourceWriter.writeDouble(profileCode, 3.5);
        else
            sourceWriter.writeString(profileCode, "SAFE");
        sourceWriter.writeString(1004, "ABCD");
        sourceWriter.writeString(0, "ENDSEC");
        sourceWriter.writeString(0, "EOF");

        std::stringstream input(source.str());
        ProfileProbeInterface interface_;
        dxfRW reader("");
        reader.binFile = true;
        reader.reader = std::make_unique<dxfReaderBinary>(&input);
        reader.reader->setClassifierProfile(
            legacy ? DxfClassifierProfile::LibreCadMasterLegacy
                   : DxfClassifierProfile::StandaloneSafe);
        reader.iface = &interface_;
        t.expect(reader.processDxf() && interface_.sections.size() == 1,
                 "binary DXF raw section capture publishes one section");
        if (interface_.sections.size() != 1)
            continue;
        const DRW_RawDxfSection& captured = interface_.sections.front();
        t.expect(!captured.m_hasRawValues && captured.m_groups.size() == 4
                     && captured.m_groups[0].type() == DRW_Variant::INTEGER
                     && captured.m_groups[1].type() == DRW_Variant::INTEGER
                     && captured.m_groups[2].code() == profileCode
                     && captured.m_groups[2].type()
                         == (legacy ? DRW_Variant::DOUBLE
                                    : DRW_Variant::STRING)
                     && captured.m_groups[3].type() == DRW_Variant::STRING,
                 "binary DXF profile capture retains canonical carrier types");

        std::ostringstream replay;
        dxfRW writer("");
        writer.setDxfCompatibilityProfile(profile);
        writer.version = DRW::AC1027;
        writer.binFile = true;
        writer.writer = std::make_unique<dxfWriterBinary>(&replay);
        t.expect(writer.writeRawDxfSection(captured),
                 "binary DXF captured raw section replays through profile");
        std::stringstream replayStream(replay.str());
        dxfReaderBinary replayReader(&replayStream);
        replayReader.setClassifierProfile(
            legacy ? DxfClassifierProfile::LibreCadMasterLegacy
                   : DxfClassifierProfile::StandaloneSafe);
        const std::vector<int> expectedCodes {
            0, 2, firstNumericCode, secondNumericCode, profileCode, 1004, 0};
        std::size_t index = 0;
        int code = 0;
        while (replayReader.readRec(&code)) {
            t.expect(index < expectedCodes.size()
                         && code == expectedCodes[index],
                     "binary DXF captured section preserves framing");
            ++index;
        }
        t.expect(index == expectedCodes.size(),
                 "binary DXF captured section replay consumes complete frame");

        DRW_RawDxfSection malformed = captured;
        malformed.m_groups[2] = legacy
            ? DRW_Variant(profileCode, std::string("3.5"))
            : DRW_Variant(profileCode, static_cast<std::int32_t>(7));
        std::ostringstream rejected;
        dxfRW rejectingWriter("");
        rejectingWriter.setDxfCompatibilityProfile(profile);
        rejectingWriter.version = DRW::AC1027;
        rejectingWriter.binFile = true;
        rejectingWriter.writer = std::make_unique<dxfWriterBinary>(&rejected);
        t.expect(!rejectingWriter.writeRawDxfSection(malformed)
                     && rejected.str().empty(),
                 "binary DXF malformed profile section rolls back output");
    }
}

void testDxfBinaryRawObjectCaptureReplay(TestContext& t) {
    const dxfRW::DxfCompatibilityProfile profiles[] = {
        dxfRW::DxfCompatibilityProfile::StandaloneSafe,
        dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy};
    for (const dxfRW::DxfCompatibilityProfile profile : profiles) {
        const bool legacy = profile
            == dxfRW::DxfCompatibilityProfile::LibreCadMasterLegacy;
        const int profileCode = legacy ? 482 : 470;
        const int firstNumericCode = legacy ? 260 : 90;
        const int secondNumericCode = legacy ? 269 : 91;
        std::ostringstream source;
        dxfWriterBinary sourceWriter(&source);
        if (legacy)
            sourceWriter.setClassifierProfile(
                DxfClassifierProfile::LibreCadMasterLegacy);
        sourceWriter.writeString(0, "SECTION");
        sourceWriter.writeString(2, "OBJECTS");
        sourceWriter.writeString(0, "LOCAL_BINARY_OBJECT");
        sourceWriter.writeString(5, "2A");
        if (legacy) {
            sourceWriter.writeBool(260, true);
            sourceWriter.writeBool(269, true);
        } else {
            sourceWriter.writeInt32(firstNumericCode, 2147483647);
            sourceWriter.writeInt32(secondNumericCode, -7);
        }
        if (legacy)
            sourceWriter.writeDouble(profileCode, 3.5);
        else
            sourceWriter.writeString(profileCode, "SAFE");
        sourceWriter.writeString(1004, "ABCD");
        sourceWriter.writeString(0, "ENDSEC");
        sourceWriter.writeString(0, "EOF");

        std::stringstream input(source.str());
        ProfileProbeInterface interface_;
        dxfRW reader("");
        reader.binFile = true;
        reader.reader = std::make_unique<dxfReaderBinary>(&input);
        reader.reader->setClassifierProfile(
            legacy ? DxfClassifierProfile::LibreCadMasterLegacy
                   : DxfClassifierProfile::StandaloneSafe);
        reader.iface = &interface_;
        t.expect(reader.processDxf() && interface_.objects.size() == 1,
                 "binary DXF raw object capture publishes one object");
        if (interface_.objects.size() != 1)
            continue;
        const DRW_RawDxfObject& captured = interface_.objects.front();
        t.expect(captured.groups.size() == 5
                     && captured.groups[0].code() == 5
                     && captured.groups[1].code() == firstNumericCode
                     && captured.groups[2].code() == secondNumericCode
                     && captured.groups[3].code() == profileCode
                     && captured.groups[4].code() == 1004
                     && captured.groups[0].type() == DRW_Variant::STRING
                     && captured.groups[1].type() == DRW_Variant::INTEGER
                     && captured.groups[2].type() == DRW_Variant::INTEGER
                     && captured.groups[3].type()
                         == (legacy ? DRW_Variant::DOUBLE
                                    : DRW_Variant::STRING),
                 "binary DXF raw object capture retains profile carriers");

        std::ostringstream replay;
        dxfRW writer("");
        writer.setDxfCompatibilityProfile(profile);
        writer.version = DRW::AC1027;
        writer.binFile = true;
        writer.writer = std::make_unique<dxfWriterBinary>(&replay);
        DRW_RawDxfObject copy = captured;
        t.expect(writer.writeRawDxfObject(&copy),
                 "binary DXF raw object replays through profile");
        std::stringstream replayStream(replay.str());
        dxfReaderBinary replayReader(&replayStream);
        replayReader.setClassifierProfile(
            legacy ? DxfClassifierProfile::LibreCadMasterLegacy
                   : DxfClassifierProfile::StandaloneSafe);
        const std::vector<int> expectedCodes {
            0, 5, firstNumericCode, secondNumericCode, profileCode, 1004};
        std::size_t index = 0;
        int code = 0;
        while (replayReader.readRec(&code)) {
            t.expect(index < expectedCodes.size()
                         && code == expectedCodes[index],
                     "binary DXF raw object preserves code order");
            ++index;
        }
        t.expect(index == expectedCodes.size(),
                 "binary DXF raw object replay consumes complete record");

        DRW_RawDxfObject malformed = captured;
        malformed.groups[4] = DRW_Variant(1004, std::string("ABC"));
        std::ostringstream rejected;
        dxfRW rejectingWriter("");
        rejectingWriter.setDxfCompatibilityProfile(profile);
        rejectingWriter.version = DRW::AC1027;
        rejectingWriter.binFile = true;
        rejectingWriter.writer = std::make_unique<dxfWriterBinary>(&rejected);
        t.expect(!rejectingWriter.writeRawDxfObject(&malformed)
                     && rejected.str().empty(),
                 "binary DXF malformed raw object rolls back output");
    }
}

void testDxfRawObjectHandleScope(TestContext& t) {
    const std::string duplicateRecords =
        "0\nSECTION\n2\nOBJECTS\n0\nLOCAL_FIRST\n5\n1A\n"
        "0\nLOCAL_SECOND\n5\n1A\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface duplicateInterface;
    dxfRW duplicateReader("");
    std::string duplicateInput = duplicateRecords;
    t.expect(!duplicateReader.readAscii(
                  &duplicateInterface, false, duplicateInput)
                 && duplicateInterface.objects.size() == 1
                 && duplicateInterface.objects.front().name == "LOCAL_FIRST",
             "DXF duplicate handles reject only the later raw object");

    const std::string duplicateSections =
        "0\nSECTION\n2\nOBJECTS\n0\nLOCAL_SECTION_FIRST\n5\n2A\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n0\nLOCAL_SECTION_SECOND\n"
        "5\n2A\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface sectionInterface;
    dxfRW sectionReader("");
    std::string sectionInput = duplicateSections;
    t.expect(!sectionReader.readAscii(&sectionInterface, false, sectionInput)
                 && sectionInterface.objects.size() == 1
                 && sectionInterface.objects.front().name
                        == "LOCAL_SECTION_FIRST",
             "DXF duplicate handles remain unique across sections");

    const std::string singleObject =
        "0\nSECTION\n2\nOBJECTS\n0\nLOCAL_FRESH\n5\n1A\n"
        "0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface firstSession;
    ProfileProbeInterface secondSession;
    dxfRW freshReader("");
    std::string firstInput = singleObject;
    std::string secondInput = singleObject;
    t.expect(freshReader.readAscii(&firstSession, false, firstInput)
                 && firstSession.objects.size() == 1,
             "DXF first handle session accepts the object");
    t.expect(freshReader.readAscii(&secondSession, false, secondInput)
                 && secondSession.objects.size() == 1,
             "DXF fresh read session resets handle uniqueness");

    std::ostringstream binarySource;
    dxfWriterBinary binaryWriter(&binarySource);
    binaryWriter.writeString(0, "SECTION");
    binaryWriter.writeString(2, "OBJECTS");
    binaryWriter.writeString(0, "LOCAL_BINARY_FIRST");
    binaryWriter.writeString(5, "1A");
    binaryWriter.writeString(0, "LOCAL_BINARY_SECOND");
    binaryWriter.writeString(5, "1A");
    binaryWriter.writeString(0, "ENDSEC");
    binaryWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(
        DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    t.expect(!binaryReader.processDxf()
                 && binaryInterface.objects.size() == 1
                 && binaryInterface.objects.front().name
                        == "LOCAL_BINARY_FIRST",
             "binary DXF duplicate handles share record scope policy");
}

void testDxfRawObjectHandleDiagnostics(TestContext& t) {
    const std::string duplicateRecords =
        "0\nSECTION\n2\nOBJECTS\n0\nLOCAL_DIAG_FIRST\n5\n1A\n"
        "0\nLOCAL_DIAG_SECOND\n5\n1A\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface interface_;
    dxfRW reader("");
    std::string input = duplicateRecords;
    t.expect(!reader.readAscii(&interface_, false, input)
                 && reader.getError() == DRW::BAD_CODE_PARSED
                 && interface_.objects.size() == 1,
             "DXF duplicate handle keeps legacy parse error and prior callback");
    const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
    t.expect(diagnostic.operation == DRW::OperationKind::Read
                 && diagnostic.phase == DRW::OperationPhase::Validation
                 && diagnostic.cause == DRW::OperationCause::ValidationFailure
                 && diagnostic.code == "duplicate-handle"
                 && diagnostic.hasHandle && diagnostic.handle == 0x1Au
                 && diagnostic.message.find("self handle") != std::string::npos,
             "DXF duplicate handle records structured validation context");

    std::ostringstream binarySource;
    dxfWriterBinary binaryWriter(&binarySource);
    binaryWriter.writeString(0, "SECTION");
    binaryWriter.writeString(2, "OBJECTS");
    binaryWriter.writeString(0, "LOCAL_BINARY_DIAG_FIRST");
    binaryWriter.writeString(5, "2A");
    binaryWriter.writeString(0, "LOCAL_BINARY_DIAG_SECOND");
    binaryWriter.writeString(5, "2A");
    binaryWriter.writeString(0, "ENDSEC");
    binaryWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(
        DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!binaryReader.processDxf()
                 && binaryReader.getError() == DRW::BAD_CODE_PARSED
                 && binaryInterface.objects.size() == 1,
             "binary DXF duplicate handle keeps legacy error and callback");
    const DRW_OperationDiagnostic binaryDiagnostic =
        binaryReader.getLastDiagnostic();
    t.expect(binaryDiagnostic.operation == DRW::OperationKind::Read
                 && binaryDiagnostic.phase == DRW::OperationPhase::Validation
                 && binaryDiagnostic.cause
                        == DRW::OperationCause::ValidationFailure
                 && binaryDiagnostic.code == "duplicate-handle"
                 && binaryDiagnostic.hasHandle
                 && binaryDiagnostic.handle == 0x2Au,
             "binary DXF duplicate handle records offending handle");
}

void testDxfRawObjectMalformedHandleDiagnostics(TestContext& t) {
    const std::string malformedRecords =
        "0\nSECTION\n2\nOBJECTS\n0\nLOCAL_BAD_HANDLE\n"
        "5\nnot-hex\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface interface_;
    dxfRW reader("");
    std::string input = malformedRecords;
    t.expect(!reader.readAscii(&interface_, false, input)
                 && reader.getError() == DRW::BAD_CODE_PARSED
                 && interface_.objects.empty(),
             "DXF malformed handle keeps parse error and suppresses callback");
    const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
    t.expect(diagnostic.operation == DRW::OperationKind::Read
                 && diagnostic.phase == DRW::OperationPhase::Validation
                 && diagnostic.cause == DRW::OperationCause::ValidationFailure
                 && diagnostic.code == "invalid-handle"
                 && !diagnostic.hasHandle
                 && diagnostic.message.find("invalid self handle")
                        != std::string::npos,
             "DXF malformed handle records bounded validation context");

    std::ostringstream binarySource;
    dxfWriterBinary binaryWriter(&binarySource);
    binaryWriter.writeString(0, "SECTION");
    binaryWriter.writeString(2, "OBJECTS");
    binaryWriter.writeString(0, "LOCAL_BINARY_BAD_HANDLE");
    binaryWriter.writeString(5, "123456789ABCDEF01");
    binaryWriter.writeString(0, "ENDSEC");
    binaryWriter.writeString(0, "EOF");
    std::stringstream binaryInput(binarySource.str());
    ProfileProbeInterface binaryInterface;
    dxfRW binaryReader("");
    binaryReader.binFile = true;
    binaryReader.reader = std::make_unique<dxfReaderBinary>(&binaryInput);
    binaryReader.reader->setClassifierProfile(
        DxfClassifierProfile::StandaloneSafe);
    binaryReader.iface = &binaryInterface;
    binaryReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!binaryReader.processDxf()
                 && binaryReader.getError() == DRW::BAD_CODE_PARSED
                 && binaryInterface.objects.empty(),
             "binary overlength handle keeps parse error and callback policy");
    const DRW_OperationDiagnostic binaryDiagnostic =
        binaryReader.getLastDiagnostic();
    t.expect(binaryDiagnostic.operation == DRW::OperationKind::Read
                 && binaryDiagnostic.phase == DRW::OperationPhase::Validation
                 && binaryDiagnostic.cause
                        == DRW::OperationCause::ValidationFailure
                 && binaryDiagnostic.code == "invalid-handle"
                 && !binaryDiagnostic.hasHandle,
             "binary overlength handle records invalid-handle diagnostic");

    const std::string malformedOwnerRecords =
        "0\nSECTION\n2\nOBJECTS\n0\nLOCAL_BAD_OWNER\n5\n3A\n"
        "330\nnot-owner\n0\nENDSEC\n0\nEOF\n";
    ProfileProbeInterface ownerInterface;
    dxfRW ownerReader("");
    std::string ownerInput = malformedOwnerRecords;
    t.expect(!ownerReader.readAscii(&ownerInterface, false, ownerInput)
                 && ownerReader.getError() == DRW::BAD_READ_OBJECTS
                 && ownerInterface.objects.empty(),
             "DXF malformed owner handle suppresses the raw callback");
    const DRW_OperationDiagnostic ownerDiagnostic =
        ownerReader.getLastDiagnostic();
    t.expect(ownerDiagnostic.code == "invalid-handle"
                 && ownerDiagnostic.message.find("handle reference")
                        != std::string::npos,
             "DXF owner handle diagnostic identifies reference context");

    std::ostringstream binaryOwnerSource;
    dxfWriterBinary binaryOwnerWriter(&binaryOwnerSource);
    binaryOwnerWriter.writeString(0, "SECTION");
    binaryOwnerWriter.writeString(2, "OBJECTS");
    binaryOwnerWriter.writeString(0, "LOCAL_BINARY_BAD_OWNER");
    binaryOwnerWriter.writeString(5, "3A");
    binaryOwnerWriter.writeString(330, "not-owner");
    binaryOwnerWriter.writeString(0, "ENDSEC");
    binaryOwnerWriter.writeString(0, "EOF");
    std::stringstream binaryOwnerInput(binaryOwnerSource.str());
    ProfileProbeInterface binaryOwnerInterface;
    dxfRW binaryOwnerReader("");
    binaryOwnerReader.binFile = true;
    binaryOwnerReader.reader =
        std::make_unique<dxfReaderBinary>(&binaryOwnerInput);
    binaryOwnerReader.reader->setClassifierProfile(
        DxfClassifierProfile::StandaloneSafe);
    binaryOwnerReader.iface = &binaryOwnerInterface;
    binaryOwnerReader.beginOperationDiagnostic(DRW::OperationKind::Read);
    t.expect(!binaryOwnerReader.processDxf()
                 && binaryOwnerReader.getError() == DRW::BAD_READ_OBJECTS
                 && binaryOwnerInterface.objects.empty(),
             "binary malformed owner handle preserves callback policy");
    const DRW_OperationDiagnostic binaryOwnerDiagnostic =
        binaryOwnerReader.getLastDiagnostic();
    t.expect(binaryOwnerDiagnostic.code == "invalid-handle"
                 && binaryOwnerDiagnostic.message.find("handle reference")
                        != std::string::npos,
             "binary owner handle diagnostic identifies reference context");
}
}
