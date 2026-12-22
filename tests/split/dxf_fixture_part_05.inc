namespace {
void testGeoDataVersionedMappings(TestContext& t) {
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path()
        / ("libdxfrw-geodata-version-" + std::to_string(nonce));
    std::error_code error;
    if (!std::filesystem::create_directory(directory, error) || error) {
        t.expect(false, "temporary GEODATA directory is available");
        return;
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    } cleanup{directory};

    struct VersionCase {
        const char* target;
        std::int32_t objectVersion;
    };
    const VersionCase versions[] = {
        {"AC1021", 1}, {"AC1024", 2}, {"AC1027", 3}
    };
    for (const bool binary : {false, true}) {
        for (const VersionCase& version : versions) {
            const std::string stem = std::string("geodata-")
                + version.target + (binary ? "-binary" : "-ascii");
            const auto path = directory / (stem + ".dxf");
            std::vector<int> expectedCodes;
            const bool generated = writeGeoDataVersionControl(
                path, binary, version.target, version.objectVersion,
                expectedCodes);
            FixtureInterface importer;
            dx_data data;
            const bool imported = generated
                && importer.fileImport(path.string(), &data, false);
            const auto geodataRaw = std::find_if(
                importer.rawObjects.begin(), importer.rawObjects.end(),
                [](const DRW_RawDxfObject& raw) {
                    return raw.name == "GEODATA";
                });
            const auto following = std::find_if(
                importer.rawObjects.begin(), importer.rawObjects.end(),
                [](const DRW_RawDxfObject& raw) {
                    return raw.name == "ACDBPLACEHOLDER";
                });
            std::vector<int> actualCodes;
            if (geodataRaw != importer.rawObjects.end()) {
                actualCodes.reserve(geodataRaw->groups.size());
                for (const DRW_Variant& group : geodataRaw->groups)
                    actualCodes.push_back(group.code());
            }
            std::vector<int> expectedGeoCodes;
            if (expectedCodes.size() > 1u) {
                const auto followingObject = std::find(
                    expectedCodes.begin() + 1, expectedCodes.end(), 0);
                expectedGeoCodes.assign(expectedCodes.begin() + 1,
                                        followingObject);
            }
            const bool rawSequencePreserved = geodataRaw
                    != importer.rawObjects.end()
                && actualCodes == expectedGeoCodes
                && geodataRaw->groups.size() == geodataRaw->rawValues.size()
                && geodataRaw->handle == 0x700u
                && geodataRaw->parentHandle == 0x2u;
            const bool objectBoundaryPreserved = importer.rawObjects.size() == 2u
                && following != importer.rawObjects.end()
                && following->handle == 0x701u;
            bool typedValuesMatch = importer.geoData.size() == 1u
                && importer.geoData.front().m_version == version.objectVersion
                && importer.geoData.front().handle == 0x700u
                && importer.geoData.front().parentHandle == 0x2u
                && importer.geoData.front().m_hostBlockHandle == 0x3u
                && (version.objectVersion == 1
                    || importer.geoData.front().m_coordinatesType == 2);
            bool legacyLifecycleMatches = true;
            if (version.objectVersion == 1 && typedValuesMatch) {
                const DRW_GeoData& geo = importer.geoData.front();
                typedValuesMatch = geo.m_coordinatesType == 0
                    && geo.m_legacy.m_controlFlags == 2
                    && geo.m_designPoint.x == 10.125
                    && geo.m_designPoint.y == 20.125
                    && geo.m_designPoint.z == 30.125
                    && geo.m_referencePoint.x == 0.0
                    && geo.m_referencePoint.y == 0.0
                    && geo.m_referencePoint.z == 0.0
                    && geo.m_legacy.m_secondWcsPoint.x == 11.125
                    && geo.m_legacy.m_secondWcsPoint.y == 21.125
                    && geo.m_legacy.m_secondWcsPoint.z == 31.125
                    && geo.m_legacy.m_geolocation[0] == 40.125
                    && geo.m_legacy.m_geolocation[1] == 41.125
                    && geo.m_legacy.m_geolocation[2] == 42.125
                    && geo.m_legacy.m_drawingScales[0] == 43.125
                    && geo.m_legacy.m_drawingScales[1] == 44.125
                    && geo.m_legacy.m_drawingScales[2] == 45.125
                    && geo.m_legacy.m_mapUnits == 46.125
                    && geo.m_legacy.m_northDirectionAngle == 52.125
                    && geo.m_legacy.m_dwgUnits == 91
                    && geo.m_upDirection.x == 210.125
                    && geo.m_upDirection.y == 220.125
                    && geo.m_upDirection.z == 230.125
                    && geo.m_points.size() == 1u
                    && geo.m_points.front().m_source.x == 12.125
                    && geo.m_points.front().m_source.y == 22.125
                    && geo.m_points.front().m_destination.x == 13.125
                    && geo.m_points.front().m_destination.y == 23.125
                    && geo.m_faces.size() == 1u
                    && geo.m_faces.front().m_index1 == 1
                    && geo.m_faces.front().m_index2 == 2
                    && geo.m_faces.front().m_index3 == 3
                    && geo.m_coordinateSystemDefinition
                        == "legacy-coordinate-definition"
                    && geo.m_geoRssTag == "legacy-georss"
                    && geo.m_legacy.m_coordinateSystemDescription
                        == "legacy-coordinate-description"
                    && geo.m_legacy.m_coordinateSystemDatum == "legacy-datum"
                    && geo.m_observationFromTag == "legacy-observation-tag"
                    && geo.m_observationToTag == "legacy-observation-to"
                    && geo.m_observationCoverageTag
                        == "legacy-observation-coverage"
                    && geo.m_legacy.m_civil.m_present
                    && geo.m_legacy.m_civil.m_transformLocalToGrid
                    && geo.m_legacy.m_civil.m_localReferencePoint[0] == 14.125
                    && geo.m_legacy.m_civil.m_localReferencePoint[1] == 24.125
                    && geo.m_legacy.m_civil.m_gridReferencePoint[0] == 15.125
                    && geo.m_legacy.m_civil.m_gridReferencePoint[1] == 25.125
                    && geo.m_legacy.m_civil.m_localReferencePointNumber == 1
                    && geo.m_legacy.m_civil.m_gridReferencePointNumber == 94
                    && geo.m_legacy.m_civil.m_useRotationPoints
                    && geo.m_legacy.m_civil.m_localRotationPoint[0] == 16.125
                    && geo.m_legacy.m_civil.m_localRotationPoint[1] == 26.125
                    && geo.m_legacy.m_civil.m_gridRotationPoint[0] == 17.125
                    && geo.m_legacy.m_civil.m_gridRotationPoint[1] == 27.125
                    && geo.m_legacy.m_civil.m_rotationAngle == 54.125
                    && geo.m_legacy.m_civil.m_gridAzimuth == 140.125
                    && geo.m_legacy.m_civil.m_scaleEstimationMethod == 2
                    && geo.m_legacy.m_civil.m_ambiguous141Value == 141.125
                    && geo.m_legacy.m_civil.m_enableSeaLevelCorrection
                    && geo.m_legacy.m_civil.m_seaLevelElevation == 142.125
                    && geo.m_legacy.m_civil.m_coordinateProjectionRadius
                        == 143.125;
                DRW_GeoData copied(geo);
                DRW_GeoData assigned;
                assigned = geo;
                legacyLifecycleMatches = copied.m_legacy.m_controlFlags == 2
                    && copied.m_legacy.m_civil.m_localRotationPoint[1] == 26.125
                    && copied.m_legacy.m_coordinateSystemDatum == "legacy-datum"
                    && assigned.m_legacy.m_controlFlags == 2
                    && assigned.m_legacy.m_civil.m_gridReferencePointNumber == 94
                    && assigned.m_legacy.m_coordinateSystemDescription
                        == "legacy-coordinate-description";
                copied.reset();
                legacyLifecycleMatches = legacyLifecycleMatches
                    && copied.m_legacy.m_controlFlags == 0
                    && !copied.m_legacy.m_civil.m_present
                    && copied.m_legacy.m_civil.m_ambiguous141Value == 0.0
                    && copied.m_legacy.m_coordinateSystemDatum.empty();
            }
            if (version.objectVersion >= 2 && typedValuesMatch) {
                const DRW_GeoData& geo = importer.geoData.front();
                typedValuesMatch = geo.m_horizontalUnitScale == 40.125
                    && geo.m_verticalUnitScale == 41.125
                    && geo.m_horizontalUnits == 91
                    && geo.m_verticalUnits == 92
                    && geo.m_upDirection.x == 210.125
                    && geo.m_upDirection.y == 220.25
                    && geo.m_upDirection.z == 230.375
                    && geo.m_northDirection.x == 12.125
                    && geo.m_northDirection.y == 22.25
                    && geo.m_points.size() == 1u
                    && geo.m_points.front().m_source.x == 13.125
                    && geo.m_points.front().m_source.y == 23.25
                    && geo.m_points.front().m_destination.x == 14.125
                    && geo.m_points.front().m_destination.y == 24.25
                    && geo.m_faces.size() == 1u
                    && geo.m_faces.front().m_index1 == 1
                    && geo.m_faces.front().m_index2 == 2
                    && geo.m_faces.front().m_index3 == 3;
            }
            const std::string label = (binary ? "binary " : "ASCII ")
                + stem + " preserves ordered GEODATA raw groups, object "
                         "boundary, and current typed control values";
            t.expect(imported && rawSequencePreserved
                         && objectBoundaryPreserved && typedValuesMatch
                         && legacyLifecycleMatches,
                     label.c_str());
        }
    }
}

bool writeHiddenZeroHeightAttribDxf(const std::filesystem::path& path,
                                    bool binary,
                                    bool malformedFooter = false) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
        return false;
    if (binary)
        stream.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1021", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };

    const bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1021")
        && string(0, "ENDSEC")
        && string(0, "SECTION") && string(2, "TABLES")
        && string(0, "TABLE") && string(2, "APPID")
        && string(5, "C0") && string(330, "0")
        && string(100, "AcDbSymbolTable") && integer(70, 1)
        && string(0, "APPID") && string(5, "C1") && string(330, "C0")
        && string(100, "AcDbSymbolTableRecord")
        && string(100, "AcDbRegAppTableRecord")
        && string(2, "SEQEND_TEST") && integer(70, 0)
        && string(0, "ENDTAB") && string(0, "ENDSEC")
        && string(0, "SECTION") && string(2, "ENTITIES")
        && string(0, "INSERT") && string(5, "5F00")
        && string(100, "AcDbEntity")
        && string(8, "0") && string(100, "AcDbBlockReference")
        && string(2, "LOCAL_ATTRIB_OWNER")
        && real(10, 1.0) && real(20, 2.0) && real(30, 3.0)
        && integer(66, 1)
        && string(0, "ATTRIB") && string(100, "AcDbEntity")
        && string(8, "0") && string(100, "AcDbText")
        && real(10, 4.0) && real(20, 5.0) && real(30, 6.0)
        && real(40, 0.0) && string(1, "HIDDEN_ZERO_VALUE")
        && string(7, "STANDARD") && string(100, "AcDbAttribute")
        && integer(70, 1) && string(2, "HIDDEN_ZERO_TAG")
        && string(0, "SEQEND") && string(5, "5F02")
        && string(330, "5F00") && integer(67, 1)
        && string(8, "SEQ_LAYER") && integer(62, 3)
        && string(102, "{CUSTOM_FOOTER") && string(1, "SEQEND_META")
        && string(102, malformedFooter ? "BROKEN_CLOSE" : "}")
        && string(1001, "SEQEND_TEST") && string(1000, "SEQEND_XDATA")
        && string(0, "LINE") && string(100, "AcDbEntity")
        && string(8, "0") && string(100, "AcDbLine")
        && real(10, 10.0) && real(20, 20.0) && real(30, 30.0)
        && real(11, 40.0) && real(21, 50.0) && real(31, 60.0)
        && string(0, "INSERT") && string(5, "5F10")
        && string(100, "AcDbEntity") && string(8, "0")
        && string(100, "AcDbBlockReference")
        && string(2, "LOCAL_EMPTY_ATTRIB_OWNER")
        && real(10, 7.0) && real(20, 8.0) && real(30, 9.0)
        && integer(66, 1)
        && string(0, "SEQEND") && string(5, "5F12")
        && string(330, "5F10") && integer(67, 1)
        && string(8, "EMPTY_CHAIN_FOOTER")
        && string(0, "ENDSEC") && string(0, "EOF");
    stream.flush();
    return written && !writer->hasWriteError() && stream.good();
}

bool writeZeroHeightTextFamilyDxf(const std::filesystem::path& path,
                                  bool binary) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
        return false;
    if (binary)
        stream.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1021", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    const auto integer = [&writer](int code, int value) {
        return writer->writeInt16(code, value);
    };
    const auto real = [&writer](int code, double value) {
        return writer->writeDouble(code, value);
    };

    const bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1021")
        && string(0, "ENDSEC")
        && string(0, "SECTION") && string(2, "ENTITIES")
        && string(0, "TEXT") && string(5, "A100")
        && string(100, "AcDbEntity") && string(8, "0")
        && string(100, "AcDbText")
        && real(10, 1.0) && real(20, 2.0) && real(30, 3.0)
        && real(40, 0.0) && string(1, "ZERO_HEIGHT_TEXT")
        && real(50, 0.0) && real(41, 1.0) && real(51, 0.0)
        && string(7, "STANDARD") && integer(71, 0)
        && string(0, "ATTDEF") && string(5, "A101")
        && string(100, "AcDbEntity") && string(8, "0")
        && string(100, "AcDbText")
        && real(10, 4.0) && real(20, 5.0) && real(30, 6.0)
        && real(40, 0.0) && string(1, "ZERO_HEIGHT_ATTDEF")
        && real(50, 0.0) && real(41, 1.0) && real(51, 0.0)
        && string(7, "STANDARD") && integer(71, 0)
        && string(100, "AcDbAttributeDefinition")
        && string(2, "ZERO_HEIGHT_TAG")
        && string(3, "Zero-height prompt") && integer(70, 0)
        && integer(73, 0) && integer(280, 0)
        && string(0, "LINE") && string(5, "A102")
        && string(100, "AcDbEntity") && string(8, "0")
        && string(100, "AcDbLine")
        && real(10, 910.0) && real(20, 920.0) && real(30, 930.0)
        && real(11, 940.0) && real(21, 950.0) && real(31, 960.0)
        && string(0, "ENDSEC") && string(0, "EOF");
    stream.flush();
    return written && !writer->hasWriteError() && stream.good();
}

bool writeTruncatedSeqEndDxf(const std::filesystem::path& path, bool binary) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream)
        return false;
    if (binary)
        stream.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&stream))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&stream));
    writer->setVersion("AC1021", true);
    const bool written = writer->writeString(0, "SECTION")
        && writer->writeString(2, "HEADER")
        && writer->writeString(9, "$ACADVER")
        && writer->writeString(1, "AC1021")
        && writer->writeString(0, "ENDSEC")
        && writer->writeString(0, "SECTION")
        && writer->writeString(2, "ENTITIES")
        && writer->writeString(0, "INSERT")
        && writer->writeString(100, "AcDbEntity")
        && writer->writeString(8, "0")
        && writer->writeString(100, "AcDbBlockReference")
        && writer->writeString(2, "TRUNCATED_SEQUENCE")
        && writer->writeDouble(10, 0.0)
        && writer->writeDouble(20, 0.0)
        && writer->writeInt16(66, 1)
        && writer->writeString(0, "SEQEND")
        && writer->writeString(8, "TRUNCATED_FOOTER");
    stream.flush();
    return written && !writer->hasWriteError() && stream.good();
}

const DRW_Layer* findNonDefaultLayer(const dx_data& data) {
    for (const DRW_Layer& layer : data.layers) {
        if (layer.name != "0")
            return &layer;
    }
    return nullptr;
}

const DRW_MText* findMText(const dx_data& data) {
    if (data.mBlock == nullptr)
        return nullptr;
    for (const DRW_Entity* entity : data.mBlock->ent) {
        if (entity != nullptr && entity->eType == DRW::MTEXT)
            return static_cast<const DRW_MText*>(entity);
    }
    return nullptr;
}

/// Every group of one record kind in a written DXF, as (code -> values).
std::vector<std::pair<int, std::string>> groupsOfRecord(
    const std::filesystem::path& path, const std::string& recordName) {
    std::vector<std::pair<int, std::string>> groups;
    std::ifstream file(path);
    std::string code;
    std::string value;
    std::string record;

    const auto trim = [](std::string& text) {
        while (!text.empty() && (text.back() == '\r' || text.back() == ' '))
            text.pop_back();
        std::size_t start = text.find_first_not_of(" \t");
        if (start == std::string::npos)
            start = text.size();
        text.erase(0, start);
    };

    while (std::getline(file, code) && std::getline(file, value)) {
        trim(code);
        trim(value);
        if (code == "0") {
            record = value;
            continue;
        }
        if (record != recordName)
            continue;
        try {
            groups.emplace_back(std::stoi(code), value);
        } catch (const std::exception&) {
            // not a numeric group code
        }
    }

    return groups;
}

std::vector<std::pair<int, std::string>> readTextChunkTags(
        const std::string& bytes, bool binary) {
    std::istringstream stream(bytes, std::ios::in | std::ios::binary);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    std::vector<std::pair<int, std::string>> tags;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 3 || code == 1)
            tags.emplace_back(code, reader->getRawValue());
    }
    return tags;
}

std::vector<std::pair<int, std::string>> readMTextContentTags(
        const std::filesystem::path& path, bool binary,
        const std::string& recordName) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return {};
    if (binary)
        stream.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    std::vector<std::pair<int, std::string>> tags;
    std::string currentRecord;
    bool inTextBody = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            currentRecord = reader->getString();
            inTextBody = false;
            continue;
        }
        if (currentRecord != recordName)
            continue;
        if (code == 100 && recordName == "MTEXT"
            && reader->getString() == "AcDbMText") {
            inTextBody = true;
        } else if (code == 101
                   && (recordName == "ATTRIB" || recordName == "ATTDEF")
                   && reader->getString() == "Embedded Object") {
            inTextBody = true;
        } else if (code == 100 && inTextBody
                   && (reader->getString() == "AcDbAttribute"
                       || reader->getString() == "AcDbAttributeDefinition")) {
            inTextBody = false;
        } else if (inTextBody && (code == 3 || code == 1)) {
            tags.emplace_back(code, reader->getRawValue());
        }
    }
    return tags;
}

std::size_t countDxfRecords(const std::filesystem::path& path, bool binary) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return 0u;
    if (binary)
        stream.seekg(22);
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&stream))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&stream));
    std::size_t count = 0;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0 && reader->getString() == "SEQEND")
            ++count;
    }
    return count;
}

bool literalMeshWireFieldsMatch(const std::filesystem::path& path,
                                bool binary, DRW::Version expectedVersion,
                                const std::string& expectedRecordName) {
    const char* expectedAcadver = nullptr;
    switch (expectedVersion) {
    case DRW::AC1014: expectedAcadver = "AC1014"; break;
    case DRW::AC1015: expectedAcadver = "AC1015"; break;
    case DRW::AC1018: expectedAcadver = "AC1018"; break;
    case DRW::AC1021: expectedAcadver = "AC1021"; break;
    case DRW::AC1024: expectedAcadver = "AC1024"; break;
    case DRW::AC1027: expectedAcadver = "AC1027"; break;
    case DRW::AC1032: expectedAcadver = "AC1032"; break;
    default: return false;
    }
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
        std::array<char, 22> actual{};
        stream.read(actual.data(), static_cast<std::streamsize>(actual.size()));
        if (!stream || !std::equal(actual.begin(), actual.end(), signature))
            return false;
        reader = std::make_unique<dxfReaderBinary>(&stream);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&stream);
    }

    const std::vector<std::pair<int, double>> expected{
        {71, 2.0}, {72, 1.0}, {94, 2.0}, {95, 2.0},
        {140, 0.25}, {140, 0.75}};
    const std::vector<std::pair<int, int>> expectedOverrides{
        {90, 2}, {91, 4}, {92, 2}, {90, 0}, {90, 2},
        {91, 7}, {92, 1}, {90, 1}};
    std::vector<std::pair<int, double>> actualFields;
    std::vector<std::pair<int, int>> actualOverrides;
    std::string sectionName;
    std::string headerVariable;
    std::string classRecordName;
    std::string className;
    std::string classAppName;
    int classProxyFlags = -1;
    int classInstanceCount = -1;
    int classWasProxy = -1;
    int classEntityFlag = -1;
    bool inMesh = false;
    bool inClass = false;
    bool expectingSectionName = false;
    bool sawMesh = false;
    bool sawMeshSubclass = false;
    int meshRecordCount = 0;
    int meshSubclassCount = 0;
    int meshClassCount = 0;
    bool sawFollowingLine = false;
    bool sawEof = false;
    bool sawExpectedAcadver = false;
    bool meshClassMatches = false;
    bool sawCreaseCount = false;
    int creaseValuesRemaining = 0;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string name = reader->getString();
            if (inClass) {
                if (className == "AcDbSubDMesh") {
                    ++meshClassCount;
                    meshClassMatches = classRecordName == expectedRecordName
                        && classAppName == "SCENEOE"
                        && classProxyFlags == 1025
                        && (expectedVersion > DRW::AC1015
                                ? classInstanceCount == 1
                                : classInstanceCount == -1)
                        && classWasProxy == 0 && classEntityFlag == 1;
                }
                inClass = false;
            }
            if (inMesh && name == "LINE")
                sawFollowingLine = true;
            if (name == "EOF") {
                sawEof = true;
                break;
            }
            if (name == "SECTION") {
                expectingSectionName = true;
                inMesh = false;
                continue;
            }
            if (name == "ENDSEC") {
                sectionName.clear();
                inMesh = false;
                continue;
            }
            if (sectionName == "CLASSES" && name == "CLASS") {
                inClass = true;
                classRecordName.clear();
                className.clear();
                classAppName.clear();
                classProxyFlags = -1;
                classInstanceCount = -1;
                classWasProxy = -1;
                classEntityFlag = -1;
            }
            inMesh = sectionName == "ENTITIES"
                && name == expectedRecordName;
            if (inMesh) {
                sawMesh = true;
                ++meshRecordCount;
            }
            continue;
        }
        if (expectingSectionName && code == 2) {
            sectionName = reader->getString();
            expectingSectionName = false;
        } else if (sectionName == "HEADER" && code == 9) {
            headerVariable = reader->getString();
        } else if (sectionName == "HEADER" && code == 1
                   && headerVariable == "$ACADVER") {
            sawExpectedAcadver = reader->getString() == expectedAcadver;
        } else if (inClass && code == 1) {
            classRecordName = reader->getString();
        } else if (inClass && code == 2) {
            className = reader->getString();
        } else if (inClass && code == 3) {
            classAppName = reader->getString();
        } else if (inClass && code == 90) {
            classProxyFlags = reader->getInt32();
        } else if (inClass && code == 91) {
            classInstanceCount = reader->getInt32();
        } else if (inClass && code == 280) {
            classWasProxy = reader->getInt32();
        } else if (inClass && code == 281) {
            classEntityFlag = reader->getInt32();
        } else if (!inMesh) {
            continue;
        } else if (code == 100) {
            if (reader->getString() == "AcDbSubDMesh") {
                sawMeshSubclass = true;
                ++meshSubclassCount;
            }
        } else if (code == 71 || code == 72 || code == 94 || code == 95) {
            const int value = reader->getInt32();
            actualFields.emplace_back(code, value);
            if (code == 95) {
                sawCreaseCount = true;
                creaseValuesRemaining = value;
            }
        } else if (code == 140) {
            actualFields.emplace_back(code, reader->getDouble());
            if (sawCreaseCount && creaseValuesRemaining > 0)
                --creaseValuesRemaining;
        } else if (sawCreaseCount && creaseValuesRemaining == 0
                   && (code == 90 || code == 91 || code == 92)) {
            actualOverrides.emplace_back(code, reader->getInt32());
        }
    }
    return sawEof && sawExpectedAcadver && sawMesh && meshRecordCount == 1
        && sawMeshSubclass && meshSubclassCount == 1 && sawFollowingLine
        && meshClassCount == 1 && meshClassMatches
        && actualFields == expected
        && actualOverrides == expectedOverrides;
}

bool editFirstMeshCoordinateTag(const std::filesystem::path& sourcePath,
                                const std::filesystem::path& destinationPath,
                                bool binary, int coordinateCode,
                                bool duplicate) {
    std::ifstream source(sourcePath, std::ios::binary);
    if (!source)
        return false;
    std::string bytes((std::istreambuf_iterator<char>(source)),
                      std::istreambuf_iterator<char>());
    std::istringstream scan(bytes, std::ios::in | std::ios::binary);
    if (binary && !scan.seekg(22))
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&scan))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&scan));

    std::streampos componentBegin = std::streampos(-1);
    std::streampos componentEnd = std::streampos(-1);
    bool inMesh = false;
    int code = 0;
    while (true) {
        const std::streampos begin = scan.tellg();
        if (!reader->readRec(&code))
            break;
        const std::streampos end = scan.tellg();
        if (code == 0) {
            const std::string name = reader->getString();
            inMesh = name == "MESH" || name == "SUBDIVISION";
        } else if (inMesh && code == coordinateCode) {
            componentBegin = begin;
            componentEnd = end;
            break;
        }
    }
    if (componentBegin == std::streampos(-1)
        || componentEnd == std::streampos(-1)
        || componentEnd <= componentBegin)
        return false;

    const std::size_t offset = static_cast<std::size_t>(
        static_cast<std::streamoff>(componentBegin));
    const std::size_t length = static_cast<std::size_t>(
        componentEnd - componentBegin);
    if (offset > bytes.size() || length > bytes.size() - offset)
        return false;
    if (duplicate)
        bytes.insert(offset + length, bytes, offset, length);
    else
        bytes.erase(offset, length);

    std::ofstream destination(destinationPath,
                             std::ios::binary | std::ios::trunc);
    if (!destination)
        return false;
    destination.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return destination.good();
}

bool reorderFirstMeshCoordinateGroups(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& destinationPath, bool binary) {
    std::ifstream source(sourcePath, std::ios::binary);
    if (!source)
        return false;
    std::string bytes((std::istreambuf_iterator<char>(source)),
                      std::istreambuf_iterator<char>());
    std::istringstream scan(bytes, std::ios::in | std::ios::binary);
    if (binary && !scan.seekg(22))
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&scan))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&scan));

    std::array<std::vector<std::string>, 3> coordinateTags;
    std::streampos regionBegin = std::streampos(-1);
    std::streampos regionEnd = std::streampos(-1);
    bool inMesh = false;
    bool afterVertexCount = false;
    bool foundFaceList = false;
    int code = 0;
    while (true) {
        const std::streampos begin = scan.tellg();
        if (!reader->readRec(&code))
            break;
        const std::streampos end = scan.tellg();
        if (code == 0) {
            const std::string name = reader->getString();
            if (inMesh && afterVertexCount)
                return false;
            inMesh = name == "MESH" || name == "SUBDIVISION";
            afterVertexCount = false;
            continue;
        }
        if (!inMesh)
            continue;
        if (!afterVertexCount && code == 92) {
            afterVertexCount = true;
            continue;
        }
        if (!afterVertexCount)
            continue;
        if (code == 93) {
            foundFaceList = true;
            break;
        }
        if (code < 10 || code > 30 || (code != 10 && code != 20 && code != 30)
            || begin == std::streampos(-1) || end <= begin)
            return false;
        const std::size_t offset = static_cast<std::size_t>(
            static_cast<std::streamoff>(begin));
        const std::size_t length = static_cast<std::size_t>(end - begin);
        if (offset > bytes.size() || length > bytes.size() - offset)
            return false;
        const std::size_t component = static_cast<std::size_t>(code / 10 - 1);
        coordinateTags[component].push_back(bytes.substr(offset, length));
        if (regionBegin == std::streampos(-1))
            regionBegin = begin;
        regionEnd = end;
    }

    if (!foundFaceList || regionBegin == std::streampos(-1)
        || regionEnd <= regionBegin || coordinateTags[0].empty()
        || coordinateTags[0].size() != coordinateTags[1].size()
        || coordinateTags[0].size() != coordinateTags[2].size())
        return false;

    std::string reordered;
    for (std::size_t component : {1u, 2u, 0u}) {
        for (const std::string& tag : coordinateTags[component])
            reordered += tag;
    }
    const std::size_t offset = static_cast<std::size_t>(
        static_cast<std::streamoff>(regionBegin));
    const std::size_t length = static_cast<std::size_t>(regionEnd - regionBegin);
    std::size_t originalLength = 0;
    for (const auto& tags : coordinateTags)
        for (const std::string& tag : tags)
            originalLength += tag.size();
    if (originalLength != length || offset > bytes.size()
        || length > bytes.size() - offset || reordered.size() != length)
        return false;
    bytes.replace(offset, length, reordered);

    std::ofstream destination(destinationPath,
                             std::ios::binary | std::ios::trunc);
    if (!destination)
        return false;
    destination.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return destination.good();
}

bool reorderFirstLwPolylineVertexFields(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& destinationPath, bool binary,
        std::size_t expectedVertices) {
    std::ifstream source(sourcePath, std::ios::binary);
    if (!source)
        return false;
    std::string bytes((std::istreambuf_iterator<char>(source)),
                      std::istreambuf_iterator<char>());
    std::istringstream scan(bytes, std::ios::in | std::ios::binary);
    if (binary && !scan.seekg(22))
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&scan))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&scan));

    // LWPOLYLINE's repeated vertex fields are ordinal arrays: 10/20 are the
    // OCS coordinate components; 40/41/42/91 are optional per-vertex values.
    const auto fieldSlot = [](int code) -> std::size_t {
        switch (code) {
        case 10: return 0u;
        case 20: return 1u;
        case 40: return 2u;
        case 41: return 3u;
        case 42: return 4u;
        case 91: return 5u;
        default: return 6u;
        }
    };
    std::array<std::vector<std::string>, 6> fields;
    std::streampos regionBegin = std::streampos(-1);
    std::streampos regionEnd = std::streampos(-1);
    bool inPolyline = false;
    bool sawVertexCount = false;
    int vertexCount = -1;
    int code = 0;
    while (true) {
        const std::streampos begin = scan.tellg();
        if (!reader->readRec(&code))
            break;
        const std::streampos end = scan.tellg();
        if (code == 0) {
            const std::string name = reader->getString();
            if (inPolyline)
                break;
            inPolyline = name == "LWPOLYLINE";
            continue;
        }
        if (!inPolyline)
            continue;
        if (code == 90) {
            if (sawVertexCount)
                return false;
            vertexCount = reader->getInt32();
            sawVertexCount = vertexCount > 0
                && static_cast<std::size_t>(vertexCount) == expectedVertices;
            if (!sawVertexCount)
                return false;
            continue;
        }
        const std::size_t slot = fieldSlot(code);
        if (slot == fields.size()) {
            if (regionBegin != std::streampos(-1))
                break;
            continue;
        }
        if (!sawVertexCount || begin == std::streampos(-1) || end <= begin)
            return false;
        const std::size_t offset = static_cast<std::size_t>(
            static_cast<std::streamoff>(begin));
        const std::size_t length = static_cast<std::size_t>(end - begin);
        if (offset > bytes.size() || length > bytes.size() - offset)
            return false;
        fields[slot].push_back(bytes.substr(offset, length));
        if (regionBegin == std::streampos(-1))
            regionBegin = begin;
        regionEnd = end;
    }

    if (vertexCount <= 0 || regionBegin == std::streampos(-1)
        || regionEnd <= regionBegin)
        return false;
    for (const auto& values : fields) {
        if (values.size() != expectedVertices)
            return false;
    }

    std::string reordered;
    for (std::size_t field : {1u, 0u, 3u, 2u, 4u, 5u}) {
        for (const std::string& record : fields[field])
            reordered += record;
    }
    const std::size_t offset = static_cast<std::size_t>(
        static_cast<std::streamoff>(regionBegin));
    const std::size_t length = static_cast<std::size_t>(regionEnd - regionBegin);
    std::size_t originalLength = 0;
    for (const auto& values : fields)
        for (const std::string& record : values)
            originalLength += record.size();
    if (originalLength != length || offset > bytes.size()
        || length > bytes.size() - offset || reordered.size() != length)
        return false;
    bytes.replace(offset, length, reordered);

    std::ofstream destination(destinationPath,
                             std::ios::binary | std::ios::trunc);
    if (!destination)
        return false;
    destination.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return destination.good();
}

bool sameLwPolylinePayload(const DRW_LWPolyline& actual,
                           const DRW_LWPolyline& expected) {
    if (actual.flags != expected.flags || actual.width != expected.width
        || actual.elevation != expected.elevation
        || actual.thickness != expected.thickness
        || actual.extPoint.x != expected.extPoint.x
        || actual.extPoint.y != expected.extPoint.y
        || actual.extPoint.z != expected.extPoint.z
        || actual.vertlist.size() != expected.vertlist.size())
        return false;
    for (std::size_t index = 0; index < actual.vertlist.size(); ++index) {
        const auto& lhs = actual.vertlist[index];
        const auto& rhs = expected.vertlist[index];
        if (!lhs || !rhs || lhs->x != rhs->x || lhs->y != rhs->y
            || lhs->stawidth != rhs->stawidth
            || lhs->endwidth != rhs->endwidth || lhs->bulge != rhs->bulge
            || lhs->identifier != rhs->identifier)
            return false;
    }
    return true;
}

bool duplicateFirstLwPolylineField(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& destinationPath, bool binary,
        int fieldCode) {
    std::ifstream source(sourcePath, std::ios::binary);
    if (!source)
        return false;
    std::string bytes((std::istreambuf_iterator<char>(source)),
                      std::istreambuf_iterator<char>());
    std::istringstream scan(bytes, std::ios::in | std::ios::binary);
    if (binary && !scan.seekg(22))
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&scan))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&scan));
    std::streampos insertAt = std::streampos(-1);
    std::streampos fieldBegin = std::streampos(-1);
    std::streampos fieldEnd = std::streampos(-1);
    bool inPolyline = false;
    int code = 0;
    while (true) {
        const std::streampos begin = scan.tellg();
        if (!reader->readRec(&code))
            break;
        const std::streampos end = scan.tellg();
        if (code == 0) {
            const std::string name = reader->getString();
            if (inPolyline)
                break;
            inPolyline = name == "LWPOLYLINE";
            continue;
        }
        if (inPolyline && code == fieldCode) {
            fieldBegin = begin;
            fieldEnd = end;
            insertAt = end;
            break;
        }
    }
    if (fieldBegin == std::streampos(-1) || fieldEnd <= fieldBegin
        || insertAt <= fieldBegin)
        return false;
    const std::size_t offset = static_cast<std::size_t>(
        static_cast<std::streamoff>(fieldBegin));
    const std::size_t length = static_cast<std::size_t>(fieldEnd - fieldBegin);
    const std::size_t insertion = static_cast<std::size_t>(
        static_cast<std::streamoff>(insertAt));
    if (offset > bytes.size() || length > bytes.size() - offset
        || insertion > bytes.size())
        return false;
    const std::string field = bytes.substr(offset, length);
    bytes.insert(insertion, field);
    std::ofstream destination(destinationPath,
                             std::ios::binary | std::ios::trunc);
    if (!destination)
        return false;
    destination.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return destination.good();
}

bool reorderFirstLeaderCoordinateGroups(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& destinationPath, bool binary,
        std::size_t expectedVertices) {
    std::ifstream source(sourcePath, std::ios::binary);
    if (!source)
        return false;
    std::string bytes((std::istreambuf_iterator<char>(source)),
                      std::istreambuf_iterator<char>());
    std::istringstream scan(bytes, std::ios::in | std::ios::binary);
    if (binary && !scan.seekg(22))
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&scan))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&scan));
    std::array<std::vector<std::string>, 3> coordinateTags;
    std::streampos regionBegin = std::streampos(-1);
    std::streampos regionEnd = std::streampos(-1);
    bool inLeader = false;
    bool sawVertexCount = false;
    int code = 0;
    while (true) {
        const std::streampos begin = scan.tellg();
        if (!reader->readRec(&code))
            break;
        const std::streampos end = scan.tellg();
        if (code == 0) {
            const std::string name = reader->getString();
            if (inLeader)
                break;
            inLeader = name == "LEADER";
            continue;
        }
        if (!inLeader)
            continue;
        if (code == 76) {
            if (sawVertexCount
                || reader->getInt32() != static_cast<std::int32_t>(expectedVertices))
                return false;
            sawVertexCount = true;
            continue;
        }
        if (code != 10 && code != 20 && code != 30) {
            if (regionBegin != std::streampos(-1))
                break;
            continue;
        }
        if (!sawVertexCount || begin == std::streampos(-1) || end <= begin)
            return false;
        const std::size_t offset = static_cast<std::size_t>(
            static_cast<std::streamoff>(begin));
        const std::size_t length = static_cast<std::size_t>(end - begin);
        if (offset > bytes.size() || length > bytes.size() - offset)
            return false;
        coordinateTags[static_cast<std::size_t>(code / 10 - 1)]
            .push_back(bytes.substr(offset, length));
        if (regionBegin == std::streampos(-1))
            regionBegin = begin;
        regionEnd = end;
    }
    if (!sawVertexCount || regionBegin == std::streampos(-1)
        || regionEnd <= regionBegin)
        return false;
    for (const auto& values : coordinateTags) {
        if (values.size() != expectedVertices)
            return false;
    }

    std::string reordered;
    for (const std::size_t component : {1u, 2u, 0u}) {
        for (const std::string& tag : coordinateTags[component])
            reordered += tag;
    }
    const std::size_t offset = static_cast<std::size_t>(
        static_cast<std::streamoff>(regionBegin));
    const std::size_t length = static_cast<std::size_t>(regionEnd - regionBegin);
    std::size_t originalLength = 0;
    for (const auto& values : coordinateTags)
        for (const std::string& tag : values)
            originalLength += tag.size();
    if (originalLength != length || offset > bytes.size()
        || length > bytes.size() - offset || reordered.size() != length)
        return false;
    bytes.replace(offset, length, reordered);
    std::ofstream destination(destinationPath,
                             std::ios::binary | std::ios::trunc);
    if (!destination)
        return false;
    destination.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return destination.good();
}

bool duplicateFirstLeaderCoordinateGroup(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& destinationPath, bool binary,
        int coordinateCode) {
    std::ifstream source(sourcePath, std::ios::binary);
    if (!source)
        return false;
    std::string bytes((std::istreambuf_iterator<char>(source)),
                      std::istreambuf_iterator<char>());
    std::istringstream scan(bytes, std::ios::in | std::ios::binary);
    if (binary && !scan.seekg(22))
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&scan))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&scan));
    std::streampos fieldBegin = std::streampos(-1);
    std::streampos fieldEnd = std::streampos(-1);
    bool inLeader = false;
    int code = 0;
    while (true) {
        const std::streampos begin = scan.tellg();
        if (!reader->readRec(&code))
            break;
        const std::streampos end = scan.tellg();
        if (code == 0) {
            const std::string name = reader->getString();
            if (inLeader)
                break;
            inLeader = name == "LEADER";
            continue;
        }
        if (inLeader && code == coordinateCode) {
            fieldBegin = begin;
            fieldEnd = end;
            break;
        }
    }
    if (fieldBegin == std::streampos(-1) || fieldEnd <= fieldBegin)
        return false;
    const std::size_t offset = static_cast<std::size_t>(
        static_cast<std::streamoff>(fieldBegin));
    const std::size_t length = static_cast<std::size_t>(fieldEnd - fieldBegin);
    if (offset > bytes.size() || length > bytes.size() - offset)
        return false;
    bytes.insert(offset + length, bytes, offset, length);
    std::ofstream destination(destinationPath,
                             std::ios::binary | std::ios::trunc);
    if (!destination)
        return false;
    destination.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return destination.good();
}

bool writeMLineVectorComponentOrderControl(
        const std::filesystem::path& path, bool binary,
        const std::array<DRW_MLineVertex, 2>& vertices) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output)
        return false;
    if (binary)
        output.write("AutoCAD Binary DXF\r\n\x1a\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
    writer->setVersion("AC1027", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1027")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "ENTITIES") && string(0, "MLINE")
        && string(5, "A100") && string(100, "AcDbEntity")
        && string(8, "0") && string(100, "AcDbMline")
        && string(2, "LOCAL_MLINESTYLE")
        && writer->writeDouble(40, 1.5)
        && writer->writeInt16(70, 1) && writer->writeInt16(71, 1)
        && writer->writeInt16(72, static_cast<int>(vertices.size()))
        && writer->writeInt16(73, 1)
        && writer->writeDouble(10, 101.0) && writer->writeDouble(20, 102.0)
        && writer->writeDouble(30, 103.0);

    // Keep each vector component's occurrence order, but move Y/Z arrays
    // ahead of X. Each pair uses distinct values to expose cross-vertex shifts.
    for (const auto& vertex : vertices)
        written = written && writer->writeDouble(21, vertex.position.y);
    for (const auto& vertex : vertices)
        written = written && writer->writeDouble(31, vertex.position.z);
    for (const auto& vertex : vertices)
        written = written && writer->writeDouble(11, vertex.position.x);
    for (const auto& vertex : vertices)
        written = written && writer->writeDouble(22, vertex.vertexDir.y);
    for (const auto& vertex : vertices)
        written = written && writer->writeDouble(32, vertex.vertexDir.z);
    for (const auto& vertex : vertices)
        written = written && writer->writeDouble(12, vertex.vertexDir.x);
    for (const auto& vertex : vertices)
        written = written && writer->writeDouble(23, vertex.miterDir.y);
    for (const auto& vertex : vertices)
        written = written && writer->writeDouble(33, vertex.miterDir.z);
    for (const auto& vertex : vertices)
        written = written && writer->writeDouble(13, vertex.miterDir.x);
    for (const auto& vertex : vertices) {
        written = written && writer->writeInt16(74, static_cast<int>(
                       vertex.segParms.front().size()));
        for (double value : vertex.segParms.front())
            written = written && writer->writeDouble(41, value);
        written = written && writer->writeInt16(75, static_cast<int>(
                       vertex.areaFillParms.front().size()));
        for (double value : vertex.areaFillParms.front())
            written = written && writer->writeDouble(42, value);
    }
    written = written && string(0, "LINE") && string(5, "A101")
        && string(100, "AcDbEntity") && string(8, "0")
        && string(100, "AcDbLine")
        && writer->writeDouble(10, 31.0) && writer->writeDouble(20, 32.0)
        && writer->writeDouble(30, 33.0)
        && writer->writeDouble(11, 34.0) && writer->writeDouble(21, 35.0)
        && writer->writeDouble(31, 36.0)
        && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() && output.good();
}

bool reorderFirstHatchSplinePointArrays(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& destinationPath, bool binary,
        std::size_t expectedControls, std::size_t expectedFits) {
    std::ifstream source(sourcePath, std::ios::binary);
    if (!source)
        return false;
    std::string bytes((std::istreambuf_iterator<char>(source)),
                      std::istreambuf_iterator<char>());
    std::istringstream scan(bytes, std::ios::in | std::ios::binary);
    if (binary && !scan.seekg(22))
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&scan))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&scan));

    std::array<std::vector<std::string>, 2> controls;
    std::array<std::vector<std::string>, 2> fits;
    std::streampos controlBegin = std::streampos(-1);
    std::streampos controlEnd = std::streampos(-1);
    std::streampos fitBegin = std::streampos(-1);
    std::streampos fitEnd = std::streampos(-1);
    bool inHatch = false;
    bool inSplineEdge = false;
    bool controlCountSeen = false;
    bool fitCountSeen = false;
    bool boundaryHandleCountSeen = false;
    int controlCount = -1;
    int fitCount = -1;
    int code = 0;
    while (true) {
        const std::streampos begin = scan.tellg();
        if (!reader->readRec(&code))
            break;
        const std::streampos end = scan.tellg();
        if (code == 0) {
            const std::string name = reader->getString();
            if (inHatch)
                break;
            inHatch = name == "HATCH";
            continue;
        }
        if (!inHatch)
            continue;
        if (!inSplineEdge && code == 72) {
            inSplineEdge = reader->getInt32() == 4;
            continue;
        }
        if (!inSplineEdge)
            continue;
        if (code == 96) {
            if (controlCountSeen)
                return false;
            controlCount = reader->getInt32();
            controlCountSeen = controlCount > 0
                && static_cast<std::size_t>(controlCount) == expectedControls;
            if (!controlCountSeen)
                return false;
            continue;
        }
        if (code == 97) {
            if (!fitCountSeen) {
                fitCount = reader->getInt32();
                fitCountSeen = fitCount >= 0
                    && static_cast<std::size_t>(fitCount) == expectedFits;
                if (!fitCountSeen)
                    return false;
            } else {
                boundaryHandleCountSeen = true;
                break;
            }
            continue;
        }
        if (controlCountSeen && !fitCountSeen
            && (code == 10 || code == 20)) {
            if (begin == std::streampos(-1) || end <= begin)
                return false;
            const std::size_t offset = static_cast<std::size_t>(
                static_cast<std::streamoff>(begin));
            const std::size_t length = static_cast<std::size_t>(end - begin);
            if (offset > bytes.size() || length > bytes.size() - offset)
                return false;
            const std::size_t component = code == 10 ? 0u : 1u;
            controls[component].push_back(bytes.substr(offset, length));
            if (controlBegin == std::streampos(-1))
                controlBegin = begin;
            controlEnd = end;
            continue;
        }
        if (fitCountSeen && !boundaryHandleCountSeen
            && (code == 11 || code == 21)) {
            if (begin == std::streampos(-1) || end <= begin)
                return false;
            const std::size_t offset = static_cast<std::size_t>(
                static_cast<std::streamoff>(begin));
            const std::size_t length = static_cast<std::size_t>(end - begin);
            if (offset > bytes.size() || length > bytes.size() - offset)
                return false;
            const std::size_t component = code == 11 ? 0u : 1u;
            fits[component].push_back(bytes.substr(offset, length));
            if (fitBegin == std::streampos(-1))
                fitBegin = begin;
            fitEnd = end;
        }
    }
    if (!controlCountSeen || !fitCountSeen || !boundaryHandleCountSeen
        || controlBegin == std::streampos(-1) || controlEnd <= controlBegin
        || (expectedFits != 0
            && (fitBegin == std::streampos(-1) || fitEnd <= fitBegin)))
        return false;
    if (controls[0].size() != expectedControls
        || controls[1].size() != expectedControls
        || fits[0].size() != expectedFits || fits[1].size() != expectedFits)
        return false;

    const auto makeOrder = [](const auto& components) {
        std::string result;
        for (const std::size_t component : {1u, 0u}) {
            for (const std::string& tag : components[component])
                result += tag;
        }
        return result;
    };
    const std::string reorderedControls = makeOrder(controls);
    const std::size_t controlOffset = static_cast<std::size_t>(
        static_cast<std::streamoff>(controlBegin));
    const std::size_t controlLength = static_cast<std::size_t>(
        controlEnd - controlBegin);
    std::size_t originalControlLength = 0;
    for (const auto& component : controls)
        for (const std::string& tag : component)
            originalControlLength += tag.size();
    if (originalControlLength != controlLength
        || controlOffset > bytes.size()
        || controlLength > bytes.size() - controlOffset
        || reorderedControls.size() != controlLength)
        return false;

    std::string reorderedFits;
    if (expectedFits != 0) {
        reorderedFits = makeOrder(fits);
        const std::size_t fitOffset = static_cast<std::size_t>(
            static_cast<std::streamoff>(fitBegin));
        const std::size_t fitLength = static_cast<std::size_t>(fitEnd - fitBegin);
        std::size_t originalFitLength = 0;
        for (const auto& component : fits)
            for (const std::string& tag : component)
                originalFitLength += tag.size();
        if (originalFitLength != fitLength || fitOffset > bytes.size()
            || fitLength > bytes.size() - fitOffset
            || reorderedFits.size() != fitLength)
            return false;
        bytes.replace(fitOffset, fitLength, reorderedFits);
    }
    bytes.replace(controlOffset, controlLength, reorderedControls);
    std::ofstream destination(destinationPath,
                             std::ios::binary | std::ios::trunc);
    if (!destination)
        return false;
    destination.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return destination.good();
}

bool duplicateFirstHatchSplineCoordinate(
        const std::filesystem::path& sourcePath,
        const std::filesystem::path& destinationPath, bool binary,
        int coordinateCode) {
    std::ifstream source(sourcePath, std::ios::binary);
    if (!source)
        return false;
    std::string bytes((std::istreambuf_iterator<char>(source)),
                      std::istreambuf_iterator<char>());
    std::istringstream scan(bytes, std::ios::in | std::ios::binary);
    if (binary && !scan.seekg(22))
        return false;
    std::unique_ptr<dxfReader> reader = binary
        ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&scan))
        : std::unique_ptr<dxfReader>(new dxfReaderAscii(&scan));
    bool inHatch = false;
    bool inSplineEdge = false;
    bool controlCountSeen = false;
    bool fitCountSeen = false;
    std::streampos fieldBegin = std::streampos(-1);
    std::streampos fieldEnd = std::streampos(-1);
    int code = 0;
    while (true) {
        const std::streampos begin = scan.tellg();
        if (!reader->readRec(&code))
            break;
        const std::streampos end = scan.tellg();
        if (code == 0) {
            const std::string name = reader->getString();
            if (inHatch)
                break;
            inHatch = name == "HATCH";
            continue;
        }
        if (!inHatch)
            continue;
        if (!inSplineEdge && code == 72) {
            inSplineEdge = reader->getInt32() == 4;
            continue;
        }
        if (!inSplineEdge)
            continue;
        if (code == 96)
            controlCountSeen = true;
        else if (code == 97)
            fitCountSeen = true;
        const bool inControlArray = controlCountSeen && !fitCountSeen;
        if (inControlArray && code == coordinateCode) {
            fieldBegin = begin;
            fieldEnd = end;
            break;
        }
    }
    if (fieldBegin == std::streampos(-1) || fieldEnd <= fieldBegin)
        return false;
    const std::size_t offset = static_cast<std::size_t>(
        static_cast<std::streamoff>(fieldBegin));
    const std::size_t length = static_cast<std::size_t>(fieldEnd - fieldBegin);
    if (offset > bytes.size() || length > bytes.size() - offset)
        return false;
    bytes.insert(offset + length, bytes, offset, length);
    std::ofstream destination(destinationPath,
                             std::ios::binary | std::ios::trunc);
    if (!destination)
        return false;
    destination.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    return destination.good();
}

bool meshIdentityAndFollowingLineMatch(const std::filesystem::path& path,
                                       bool binary,
                                       DRW::Version expectedVersion,
                                       const std::string& expectedRecordName) {
    const char* expectedAcadver = nullptr;
    switch (expectedVersion) {
    case DRW::AC1027: expectedAcadver = "AC1027"; break;
    default: return false;
    }
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
        std::array<char, 22> actual{};
        stream.read(actual.data(), static_cast<std::streamsize>(actual.size()));
        if (!stream || !std::equal(actual.begin(), actual.end(), signature))
            return false;
        reader = std::make_unique<dxfReaderBinary>(&stream);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&stream);
    }

    std::string sectionName;
    std::string headerVariable;
    bool expectingSectionName = false;
    bool inMesh = false;
    bool sawExpectedAcadver = false;
    bool sawExpectedRecord = false;
    bool sawMeshSubclass = false;
    bool sawFollowingLine = false;
    int meshRecordCount = 0;
    int subclassCount = 0;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string name = reader->getString();
            if (inMesh) {
                if (name == "LINE")
                    sawFollowingLine = true;
                inMesh = false;
            }
            if (name == "EOF")
                break;
            if (name == "SECTION") {
                expectingSectionName = true;
                continue;
            }
            if (name == "ENDSEC") {
                sectionName.clear();
                continue;
            }
            if (sectionName == "ENTITIES"
                && (name == "MESH" || name == "SUBDIVISION")) {
                ++meshRecordCount;
                sawExpectedRecord = name == expectedRecordName;
                inMesh = true;
            }
            continue;
        }
        if (expectingSectionName && code == 2) {
            sectionName = reader->getString();
            expectingSectionName = false;
        } else if (sectionName == "HEADER" && code == 9) {
            headerVariable = reader->getString();
        } else if (sectionName == "HEADER" && code == 1
                   && headerVariable == "$ACADVER") {
            sawExpectedAcadver = reader->getString() == expectedAcadver;
        } else if (inMesh && code == 100
                   && reader->getString() == "AcDbSubDMesh") {
            sawMeshSubclass = true;
            ++subclassCount;
        }
    }
    return sawExpectedAcadver && sawExpectedRecord && sawMeshSubclass
        && meshRecordCount == 1 && subclassCount == 1 && sawFollowingLine;
}

bool sameMeshPayload(const DRW_Mesh& actual, const DRW_Mesh& expected) {
    return actual.version == expected.version
        && actual.blendCrease == expected.blendCrease
        && actual.subdivisionLevel == expected.subdivisionLevel
        && actual.vertices.size() == expected.vertices.size()
        && std::equal(actual.vertices.begin(), actual.vertices.end(),
                      expected.vertices.begin(),
                      [](const DRW_Coord& a, const DRW_Coord& b) {
                          return a.x == b.x && a.y == b.y && a.z == b.z;
                      })
        && actual.faces == expected.faces
        && actual.edges == expected.edges
        && actual.creases == expected.creases
        && actual.propertyOverrides.size() == expected.propertyOverrides.size()
        && std::equal(actual.propertyOverrides.begin(),
                      actual.propertyOverrides.end(),
                      expected.propertyOverrides.begin(),
                      [](const DRW_MeshPropertyOverride& a,
                         const DRW_MeshPropertyOverride& b) {
                          return a.subEntityMarker == b.subEntityMarker
                              && a.propertyTypes == b.propertyTypes;
                      });
}

struct MeshSurfaceMetrics {
    double area {0.0};
    double signedVolume {0.0};
    bool closedOriented {false};
};

MeshSurfaceMetrics measurePolygonMesh(const DRW_Mesh& mesh) {
    MeshSurfaceMetrics metrics;
    std::map<std::pair<std::int32_t, std::int32_t>,
             std::pair<int, int>> edgeUse;
    for (const auto& face : mesh.faces) {
        if (face.size() < 3)
            return metrics;
        const DRW_Coord& origin = mesh.vertices[static_cast<std::size_t>(face[0])];
        for (std::size_t i = 1; i + 1 < face.size(); ++i) {
            const DRW_Coord& p = mesh.vertices[static_cast<std::size_t>(face[i])];
            const DRW_Coord& q = mesh.vertices[static_cast<std::size_t>(face[i + 1])];
            const double ux = p.x - origin.x;
            const double uy = p.y - origin.y;
            const double uz = p.z - origin.z;
            const double vx = q.x - origin.x;
            const double vy = q.y - origin.y;
            const double vz = q.z - origin.z;
            const double cx = uy * vz - uz * vy;
            const double cy = uz * vx - ux * vz;
            const double cz = ux * vy - uy * vx;
            metrics.area += 0.5 * std::sqrt(cx * cx + cy * cy + cz * cz);
            metrics.signedVolume += (origin.x * cx + origin.y * cy
                                     + origin.z * cz) / 6.0;
        }
        for (std::size_t i = 0; i < face.size(); ++i) {
            const std::int32_t from = face[i];
            const std::int32_t to = face[(i + 1) % face.size()];
            const auto key = std::minmax(from, to);
            auto& use = edgeUse[{key.first, key.second}];
            ++use.first;
            use.second += from < to ? 1 : -1;
        }
    }
    metrics.closedOriented = !edgeUse.empty()
        && std::all_of(edgeUse.begin(), edgeUse.end(),
                       [](const auto& entry) {
                           return entry.second.first == 2
                               && entry.second.second == 0;
                       });
    return metrics;
}

struct DxfTableSnapshot {
    std::vector<std::pair<int, std::string>> headerTags;
    int declaredCapacity {-1};
    std::vector<std::string> rowKinds;
    std::vector<std::string> rowNames;
    std::vector<std::string> rowHandles;
    std::vector<std::vector<std::pair<int, std::string>>> rowTags;
    bool ended {false};
    std::string nextTableName;
};

bool readDxfTableSnapshot(const std::filesystem::path& path, bool binary,
                          const std::string& wanted,
                          DxfTableSnapshot& snapshot,
                          bool r12Binary = false) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
        std::array<char, 22> actual{};
        stream.read(actual.data(), static_cast<std::streamsize>(actual.size()));
        if (!stream || !std::equal(actual.begin(), actual.end(), signature))
            return false;
        if (r12Binary)
            reader = std::make_unique<dxfReaderBinaryR12>(&stream);
        else
            reader = std::make_unique<dxfReaderBinary>(&stream);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&stream);
    }

    bool inTableHead = false;
    bool inTableRows = false;
    bool matchesWanted = false;
    bool captureRowName = false;
    bool afterWantedTable = false;
    bool nextTableHead = false;
    const auto captureTag = [&reader](
            int code, std::vector<std::pair<int, std::string>>& tags) {
        if (code != 2 && code != 5 && code != 70 && code != 71
            && code != 100 && code != 105 && code != 330 && code != 340)
            return;
        if (code == 70 || code == 71)
            tags.emplace_back(code, std::to_string(reader->getInt32()));
        else
            tags.emplace_back(code, reader->getString());
    };
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string name = reader->getString();
            if (name == "EOF")
                break;
            if (name == "TABLE") {
                inTableHead = true;
                inTableRows = false;
                matchesWanted = false;
                captureRowName = false;
                nextTableHead = afterWantedTable;
                continue;
            }
            if (inTableHead) {
                inTableHead = false;
                inTableRows = true;
                if (matchesWanted && name == "ENDTAB") {
                    snapshot.ended = true;
                    inTableRows = false;
                    matchesWanted = false;
                    captureRowName = false;
                    afterWantedTable = true;
                    continue;
                }
                if (matchesWanted) {
                    snapshot.rowKinds.push_back(name);
                    snapshot.rowTags.emplace_back();
                    captureRowName = true;
                }
                continue;
            }
            if (inTableRows && matchesWanted) {
                if (name == "ENDTAB") {
                    snapshot.ended = true;
                    inTableRows = false;
                    matchesWanted = false;
                    captureRowName = false;
                    afterWantedTable = true;
                    continue;
                }
                snapshot.rowKinds.push_back(name);
                snapshot.rowTags.emplace_back();
                captureRowName = true;
            }
            continue;
        }
        if (inTableHead && code == 2) {
            const std::string tableName = reader->getString();
            if (nextTableHead) {
                snapshot.nextTableName = tableName;
                return true;
            }
            matchesWanted = tableName == wanted;
            if (matchesWanted)
                snapshot.headerTags.emplace_back(code, tableName);
        } else if (inTableHead && matchesWanted) {
            if (code == 70) {
                snapshot.declaredCapacity = reader->getInt32();
                snapshot.headerTags.emplace_back(
                    code, std::to_string(snapshot.declaredCapacity));
            } else {
                captureTag(code, snapshot.headerTags);
            }
        } else if (inTableRows && matchesWanted
                 && captureRowName && code == 2)
        {
            const std::string rowName = reader->getString();
            snapshot.rowNames.push_back(rowName);
            captureTag(code, snapshot.rowTags.back());
        }
        else if (inTableRows && matchesWanted && captureRowName
                 && (code == 5 || code == 105)) {
            const std::string handle = reader->getString();
            snapshot.rowHandles.push_back(handle);
            captureTag(code, snapshot.rowTags.back());
        } else if (inTableRows && matchesWanted && captureRowName) {
            captureTag(code, snapshot.rowTags.back());
        }
    }
    return snapshot.ended;
}

struct DxfLayerColorTags {
    int color62 {std::numeric_limits<int>::min()};
    int color420 {-1};
    std::string color430;
    bool found {false};
    bool hasColor420 {false};
    bool hasColor430 {false};
    bool reachedEof {false};
};

bool readDxfLayerColorTags(const std::filesystem::path& path, bool binary,
                           const std::string& wanted,
                           DxfLayerColorTags& result) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
        std::array<char, 22> actual{};
        stream.read(actual.data(), static_cast<std::streamsize>(actual.size()));
        if (!stream || !std::equal(actual.begin(), actual.end(), signature))
            return false;
        reader = std::make_unique<dxfReaderBinary>(&stream);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&stream);
    }

    bool expectTableName = false;
    bool inLayerTable = false;
    bool inLayerRecord = false;
    bool matchesLayer = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string record = reader->getString();
            if (record == "EOF") {
                result.reachedEof = true;
                break;
            }
            if (record == "TABLE") {
                expectTableName = true;
                inLayerTable = false;
                inLayerRecord = false;
                matchesLayer = false;
                continue;
            }
            if (record == "ENDTAB") {
                inLayerTable = false;
                inLayerRecord = false;
                matchesLayer = false;
                continue;
            }
            if (inLayerTable && record == "LAYER") {
                inLayerRecord = true;
                matchesLayer = false;
                continue;
            }
            if (inLayerRecord) {
                inLayerRecord = false;
                matchesLayer = false;
            }
            continue;
        }
        if (expectTableName && code == 2) {
            inLayerTable = reader->getString() == "LAYER";
            expectTableName = false;
        } else if (inLayerTable && inLayerRecord && code == 2) {
            matchesLayer = reader->getString() == wanted;
            result.found = result.found || matchesLayer;
        } else if (inLayerTable && inLayerRecord && matchesLayer
                   && code == 62) {
            result.color62 = reader->getInt32();
        } else if (inLayerTable && inLayerRecord && matchesLayer
                   && code == 420) {
            result.color420 = reader->getInt32();
            result.hasColor420 = true;
        } else if (inLayerTable && inLayerRecord && matchesLayer
                   && code == 430) {
            result.color430 = reader->getUtf8String();
            result.hasColor430 = true;
        }
    }
    return result.found && result.reachedEof;
}

struct DxfAmbientColorTags {
    int color63 {std::numeric_limits<int>::min()};
    int color421 {-1};
    std::string color431;
    bool found {false};
    bool hasColor421 {false};
    bool hasColor431 {false};
    bool reachedEof {false};
};

bool readDxfAmbientColorTags(const std::filesystem::path& path, bool binary,
                             const std::string& tableName,
                             const std::string& recordType,
                             const std::string& wanted,
                             DxfAmbientColorTags& result) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
        std::array<char, 22> actual{};
        stream.read(actual.data(), static_cast<std::streamsize>(actual.size()));
        if (!stream || !std::equal(actual.begin(), actual.end(), signature))
            return false;
        reader = std::make_unique<dxfReaderBinary>(&stream);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&stream);
    }

    bool expectTableName = false;
    bool inWantedTable = false;
    bool inRecord = false;
    bool matchesRecord = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string record = reader->getString();
            if (record == "EOF") {
                result.reachedEof = true;
                break;
            }
            if (record == "TABLE") {
                expectTableName = true;
                inWantedTable = false;
                inRecord = false;
                matchesRecord = false;
                continue;
            }
            if (record == "ENDTAB") {
                inWantedTable = false;
                inRecord = false;
                matchesRecord = false;
                continue;
            }
            if (inWantedTable && record == recordType) {
                inRecord = true;
                matchesRecord = false;
                continue;
            }
            if (inRecord) {
                inRecord = false;
                matchesRecord = false;
            }
            continue;
        }

        if (expectTableName && code == 2) {
            inWantedTable = reader->getString() == tableName;
            expectTableName = false;
        } else if (inWantedTable && inRecord && code == 2) {
            matchesRecord = reader->getString() == wanted;
            result.found = result.found || matchesRecord;
        } else if (inWantedTable && inRecord && matchesRecord && code == 63) {
            result.color63 = reader->getInt32();
        } else if (inWantedTable && inRecord && matchesRecord && code == 421) {
            result.color421 = reader->getInt32();
            result.hasColor421 = true;
        } else if (inWantedTable && inRecord && matchesRecord && code == 431) {
            result.color431 = reader->getUtf8String();
            result.hasColor431 = true;
        }
    }
    return result.found && result.reachedEof;
}

struct DxfLayerFlagRow {
    std::string name;
    int flags70 {0};
    int color62 {0};
};

struct DxfLayerFlagWireRow {
    std::string name;
    int flags70 {std::numeric_limits<int>::min()};
    int color62 {std::numeric_limits<int>::min()};
    std::size_t flags70Count {0};
    std::size_t color62Count {0};
};

std::string makeDxfLayerFlagControl(
    bool binary, const std::vector<DxfLayerFlagRow>& rows) {
    std::ostringstream bytes;
    if (binary)
        bytes.write("AutoCAD Binary DXF\r\n\x1A\0", 22);
    std::unique_ptr<dxfWriter> writer = binary
        ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&bytes))
        : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&bytes));
    writer->setVersion("AC1032", true);
    const auto string = [&writer](int code, const char* value) {
        return writer->writeString(code, value);
    };
    bool written = string(0, "SECTION") && string(2, "HEADER")
        && string(9, "$ACADVER") && string(1, "AC1032")
        && string(0, "ENDSEC") && string(0, "SECTION")
        && string(2, "TABLES") && string(0, "TABLE")
        && string(2, "LAYER") && string(5, "2") && string(330, "0")
        && string(100, "AcDbSymbolTable")
        && writer->writeInt16(70, static_cast<std::int16_t>(rows.size()));
    std::uint32_t handle = 0x10;
    for (const DxfLayerFlagRow& row : rows) {
        std::ostringstream handleText;
        handleText << std::uppercase << std::hex << handle++;
        written = written && string(0, "LAYER")
            && string(5, handleText.str().c_str()) && string(330, "2")
            && string(100, "AcDbSymbolTableRecord")
            && string(100, "AcDbLayerTableRecord")
            && string(2, row.name.c_str())
            && writer->writeInt16(70, static_cast<std::int16_t>(row.flags70))
            && writer->writeInt16(62, static_cast<std::int16_t>(row.color62))
            && string(6, "CONTINUOUS")
            && writer->writeInt16(370, 25);
    }
    written = written && string(0, "ENDTAB") && string(0, "ENDSEC")
        && string(0, "SECTION") && string(2, "ENTITIES")
        && string(0, "LINE") && string(5, "100") && string(330, "0")
        && string(100, "AcDbEntity") && string(8, "FLAG_7_OFF")
        && string(100, "AcDbLine") && writer->writeDouble(10, 11.0)
        && writer->writeDouble(20, 12.0) && writer->writeDouble(30, 13.0)
        && writer->writeDouble(11, 14.0) && writer->writeDouble(21, 15.0)
        && writer->writeDouble(31, 16.0)
        && string(0, "ENDSEC") && string(0, "EOF");
    return written && !writer->hasWriteError() ? bytes.str() : std::string{};
}

bool readDxfLayerFlagRows(const std::filesystem::path& path, bool binary,
                          std::vector<DxfLayerFlagWireRow>& rows,
                          bool& reachedEof) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
        std::array<char, 22> actual{};
        stream.read(actual.data(), static_cast<std::streamsize>(actual.size()));
        if (!stream || !std::equal(actual.begin(), actual.end(), signature))
            return false;
        reader = std::make_unique<dxfReaderBinary>(&stream);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&stream);
    }

    bool expectTableName = false;
    bool inLayerTable = false;
    bool inLayerRecord = false;
    DxfLayerFlagWireRow current;
    const auto finishRecord = [&]() {
        if (inLayerRecord)
            rows.push_back(current);
        current = DxfLayerFlagWireRow{};
        inLayerRecord = false;
    };
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string record = reader->getString();
            finishRecord();
            if (record == "EOF") {
                reachedEof = true;
                break;
            }
            if (record == "TABLE") {
                expectTableName = true;
                inLayerTable = false;
            } else if (record == "ENDTAB") {
                inLayerTable = false;
            } else if (inLayerTable && record == "LAYER") {
                inLayerRecord = true;
            }
            continue;
        }
        if (expectTableName && code == 2) {
            inLayerTable = reader->getString() == "LAYER";
            expectTableName = false;
        } else if (inLayerRecord && code == 2) {
            current.name = reader->getString();
        } else if (inLayerRecord && code == 70) {
            current.flags70 = reader->getInt32();
            ++current.flags70Count;
        } else if (inLayerRecord && code == 62) {
            current.color62 = reader->getInt32();
            ++current.color62Count;
        }
    }
    return reachedEof && !rows.empty();
}

bool matchesLayerFlagRows(
    const std::list<DRW_Layer>& layers,
    const std::vector<DxfLayerFlagRow>& expected) {
    if (layers.size() != expected.size())
        return false;
    auto actual = layers.cbegin();
    for (const DxfLayerFlagRow& row : expected) {
        if (actual->name != row.name || actual->flags != row.flags70
            || actual->color != row.color62)
            return false;
        ++actual;
    }
    return true;
}

bool matchesLayerFlagWireRows(
    const std::vector<DxfLayerFlagWireRow>& actual,
    const std::vector<DxfLayerFlagRow>& expected) {
    if (actual.size() != expected.size())
        return false;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        if (actual[index].name != expected[index].name
            || actual[index].flags70 != expected[index].flags70
            || actual[index].color62 != expected[index].color62
            || actual[index].flags70Count != 1
            || actual[index].color62Count != 1)
            return false;
    }
    return true;
}

bool hasLayerFlagSentinelLine(const dx_data& data) {
    if (data.mBlock == nullptr)
        return false;
    return std::any_of(data.mBlock->ent.cbegin(), data.mBlock->ent.cend(),
        [](const DRW_Entity* entity) {
            const auto* line = dynamic_cast<const DRW_Line*>(entity);
            return line != nullptr && line->layer == "FLAG_7_OFF"
                && line->basePoint.x == 11.0 && line->basePoint.y == 12.0
                && line->basePoint.z == 13.0 && line->secPoint.x == 14.0
                && line->secPoint.y == 15.0 && line->secPoint.z == 16.0;
        });
}

struct DxfTextWireFields {
    double rotation {0.0};
    double oblique {0.0};
    double lineStartX {0.0};
    double lineStartY {0.0};
    double lineStartZ {0.0};
    double lineEndX {0.0};
    double lineEndY {0.0};
    double lineEndZ {0.0};
    bool foundText {false};
    bool hasRotation {false};
    bool hasOblique {false};
    bool nextRecordIsLine {false};
    bool hasLineStartX {false};
    bool hasLineStartY {false};
    bool hasLineStartZ {false};
    bool hasLineEndX {false};
    bool hasLineEndY {false};
    bool hasLineEndZ {false};
    bool reachedEof {false};
};

bool readDxfTextWireFields(const std::filesystem::path& path, bool binary,
                           DxfTextWireFields& result) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    std::unique_ptr<dxfReader> reader;
    if (binary) {
        constexpr char signature[] = "AutoCAD Binary DXF\r\n\x1a\0";
        std::array<char, 22> actual{};
        stream.read(actual.data(), static_cast<std::streamsize>(actual.size()));
        if (!stream || !std::equal(actual.begin(), actual.end(), signature))
            return false;
        reader = std::make_unique<dxfReaderBinary>(&stream);
    } else {
        reader = std::make_unique<dxfReaderAscii>(&stream);
    }

    bool inText = false;
    bool awaitingFollowingRecord = false;
    bool inFollowingLine = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            const std::string record = reader->getString();
            if (awaitingFollowingRecord) {
                result.nextRecordIsLine = record == "LINE";
                inFollowingLine = result.nextRecordIsLine;
                awaitingFollowingRecord = false;
            } else {
                inFollowingLine = false;
            }
            inText = record == "TEXT";
            if (inText) {
                result.foundText = true;
                awaitingFollowingRecord = true;
            }
            if (record == "EOF") {
                result.reachedEof = true;
                break;
            }
            continue;
        }

        if (inText && code == 50) {
            result.rotation = reader->getDouble();
            result.hasRotation = true;
        } else if (inText && code == 51) {
            result.oblique = reader->getDouble();
            result.hasOblique = true;
        } else if (inFollowingLine) {
            switch (code) {
            case 10: result.lineStartX = reader->getDouble(); result.hasLineStartX = true; break;
            case 20: result.lineStartY = reader->getDouble(); result.hasLineStartY = true; break;
            case 30: result.lineStartZ = reader->getDouble(); result.hasLineStartZ = true; break;
            case 11: result.lineEndX = reader->getDouble(); result.hasLineEndX = true; break;
            case 21: result.lineEndY = reader->getDouble(); result.hasLineEndY = true; break;
            case 31: result.lineEndZ = reader->getDouble(); result.hasLineEndZ = true; break;
            default: break;
            }
        }
    }
    return result.foundText && result.reachedEof;
}

std::string groupValue(const std::vector<std::pair<int, std::string>>& groups,
                       int code);

bool hasGroup(const std::vector<std::pair<int, std::string>>& groups, int code) {
    for (const auto& group : groups) {
        if (group.first == code)
            return true;
    }
    return false;
}

// Generate from public models, rather than checking in a drawing. The same
// sentinel is available to independent readers through main's generator mode.
bool generateTableOwnerDxf(const std::filesystem::path& output,
                           DRW::Version version, bool binary) {
    class TableOwnerInterface final : public dx_iface {
    public:
        void writeViews() override {
            DRW_View view;
            view.name = "OWNER_VIEW";
            dxfW->writeView(&view);
        }
        void writeUCSs() override {
            DRW_UCS ucs;
            ucs.name = "OWNER_UCS";
            dxfW->writeUCS(&ucs);
        }
    } interface_;
    dx_data data;
    DRW_LType lineType;
    lineType.name = "OWNER_LTYPE";
    data.lineTypes.push_back(lineType);
    DRW_Layer layer;
    layer.name = "OWNER_LAYER";
    data.layers.push_back(layer);
    DRW_Textstyle style;
    style.name = "OWNER_STYLE";
    style.parentHandle = 0xDEADu; // The emitted table, not a source owner, wins.
    style.reactorHandles.push_back(0x12u); // Distinct from the STYLE owner.
    data.textStyles.push_back(style);
    DRW_Vport active;
    active.name = "*ACTIVE";
    data.VPorts.push_back(active);
    DRW_Vport viewport;
    viewport.name = "OWNER_VPORT";
    viewport.parentHandle = 0xDEADu;
    data.VPorts.push_back(viewport);
    DRW_Dimstyle dimstyle;
    dimstyle.name = "OWNER_DIMSTYLE";
    data.dimStyles.push_back(dimstyle);
    DRW_AppId appId;
    appId.name = "OWNER_APPID";
    data.appIds.push_back(appId);
    auto block = std::make_unique<dx_ifaceBlock>();
    block->name = "OWNER_BLOCK";
    data.blocks.push_back(block.release());
    return interface_.fileExport(output.string(), version, binary, &data,
                                 false);
}
}
