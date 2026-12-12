namespace {
bool runDxfEllipseRejectsInvalidGeometry(
        const std::filesystem::path& directory) {
    const std::filesystem::path validPath = directory /
        "libdxfrw-ellipse-normal-control.dxf";
    const std::filesystem::path zeroNormalPath = directory /
        "libdxfrw-ellipse-zero-normal.dxf";
    const std::filesystem::path nonFiniteNormalPath = directory /
        "libdxfrw-ellipse-nonfinite-normal.dxf";
    const std::filesystem::path nonPerpendicularPath = directory /
        "libdxfrw-ellipse-nonperpendicular-axis.dxf";
    const std::filesystem::path zeroMajorAxisPath = directory /
        "libdxfrw-ellipse-zero-major-axis.dxf";
    const std::filesystem::path zeroRatioPath = directory /
        "libdxfrw-ellipse-zero-ratio.dxf";
    const std::filesystem::path negativeRatioPath = directory /
        "libdxfrw-ellipse-negative-ratio.dxf";
    std::error_code ec;
    for (const std::filesystem::path& path :
         {validPath, zeroNormalPath, nonFiniteNormalPath,
          nonPerpendicularPath, zeroMajorAxisPath, zeroRatioPath,
          negativeRatioPath})
        std::filesystem::remove(path, ec);

    dx_data source;
    auto* defaultEllipse = new DRW_Ellipse();
    defaultEllipse->basePoint = DRW_Coord(1.0, 2.0, 3.0);
    defaultEllipse->secPoint = DRW_Coord(4.0, 0.0, 0.0);
    defaultEllipse->ratio = 0.5;
    defaultEllipse->staparam = 0.25;
    defaultEllipse->endparam = 5.5;
    source.mBlock->ent.push_back(defaultEllipse);

    auto* obliqueEllipse = new DRW_Ellipse();
    obliqueEllipse->basePoint = DRW_Coord(-2.0, 5.0, 7.0);
    obliqueEllipse->secPoint = DRW_Coord(4.0, 0.0, -3.0);
    obliqueEllipse->extPoint = DRW_Coord(0.6, 0.0, 0.8);
    obliqueEllipse->ratio = 0.75;
    obliqueEllipse->staparam = 0.5;
    obliqueEllipse->endparam = 4.5;
    source.mBlock->ent.push_back(obliqueEllipse);

    dx_iface exporter;
    if (!exporter.fileExport(validPath.string(), DRW::AC1027, false,
                             &source, false)) {
        std::filesystem::remove(validPath, ec);
        return false;
    }
    std::ifstream input(validPath);
    if (!input)
        return false;
    std::string validDxf{std::istreambuf_iterator<char>{input},
                         std::istreambuf_iterator<char>{}};

    const auto replaceEllipseGroupValue = [](std::string& text,
                                            std::size_t ellipseIndex,
                                            int groupCode,
                                            const std::string& replacement) {
        std::istringstream inputText(text);
        std::vector<std::string> lines;
        std::string line;
        while (std::getline(inputText, line))
            lines.push_back(line);
        std::size_t currentEllipse = 0;
        bool replaced = false;
        for (std::size_t index = 0; index + 1u < lines.size(); index += 2u) {
            std::string normalized = lines[index];
            normalized.erase(std::remove_if(normalized.begin(), normalized.end(),
                [](unsigned char value) {
                    return value == ' ' || value == '\t' || value == '\r';
                }), normalized.end());
            std::string value = lines[index + 1u];
            value.erase(std::remove_if(value.begin(), value.end(),
                [](unsigned char character) {
                    return character == ' ' || character == '\t'
                        || character == '\r';
                }), value.end());
            if (normalized == "0" && value == "ELLIPSE") {
                ++currentEllipse;
                continue;
            }
            if (currentEllipse == ellipseIndex && !replaced
                && normalized == std::to_string(groupCode)) {
                lines[index + 1u] = replacement;
                replaced = true;
            }
        }
        if (!replaced)
            return false;
        std::ostringstream outputText;
        for (const std::string& outputLine : lines)
            outputText << outputLine << '\n';
        text = outputText.str();
        return true;
    };
    const auto writeText = [](const std::filesystem::path& path,
                              const std::string& text) {
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output << text;
        return static_cast<bool>(output);
    };

    std::string zeroNormal = validDxf;
    const bool zeroMutation =
        replaceEllipseGroupValue(zeroNormal, 2u, 210, "0.0")
        && replaceEllipseGroupValue(zeroNormal, 2u, 220, "0.0")
        && replaceEllipseGroupValue(zeroNormal, 2u, 230, "0.0");
    std::string nonFiniteNormal = validDxf;
    const bool nonFiniteMutation =
        replaceEllipseGroupValue(nonFiniteNormal, 2u, 220, "nan");
    std::string nonPerpendicularAxis = validDxf;
    const bool nonPerpendicularMutation =
        replaceEllipseGroupValue(nonPerpendicularAxis, 2u, 31, "-2.0");
    std::string zeroMajorAxis = validDxf;
    const bool zeroMajorAxisMutation =
        replaceEllipseGroupValue(zeroMajorAxis, 2u, 11, "0.0")
        && replaceEllipseGroupValue(zeroMajorAxis, 2u, 21, "0.0")
        && replaceEllipseGroupValue(zeroMajorAxis, 2u, 31, "0.0");
    std::string zeroRatio = validDxf;
    const bool zeroRatioMutation =
        replaceEllipseGroupValue(zeroRatio, 2u, 40, "0.0");
    std::string negativeRatio = validDxf;
    const bool negativeRatioMutation =
        replaceEllipseGroupValue(negativeRatio, 2u, 40, "-0.5");
    if (!zeroMutation || !nonFiniteMutation
        || !nonPerpendicularMutation || !zeroMajorAxisMutation
        || !zeroRatioMutation || !negativeRatioMutation
        || !writeText(zeroNormalPath, zeroNormal)
        || !writeText(nonFiniteNormalPath, nonFiniteNormal)
        || !writeText(nonPerpendicularPath, nonPerpendicularAxis)
        || !writeText(zeroMajorAxisPath, zeroMajorAxis)
        || !writeText(zeroRatioPath, zeroRatio)
        || !writeText(negativeRatioPath, negativeRatio)) {
        for (const std::filesystem::path& path :
             {validPath, zeroNormalPath, nonFiniteNormalPath,
              nonPerpendicularPath, zeroMajorAxisPath, zeroRatioPath,
              negativeRatioPath})
            std::filesystem::remove(path, ec);
        return false;
    }

    class EllipseCaptureIface final : public dx_iface {
    public:
        explicit EllipseCaptureIface(dx_data& data) {
            cData = &data;
            currentBlock = data.mBlock;
        }
        std::size_t ellipseCount = 0;
        void addEllipse(const DRW_Ellipse& data) override {
            ++ellipseCount;
            dx_iface::addEllipse(data);
        }
    };
    const auto importedValidModes = [&validPath](bool applyExtrusion) {
        dx_data imported;
        EllipseCaptureIface importer(imported);
        const std::string path = validPath.string();
        dxfRW reader(path.c_str());
        const bool readOk = reader.read(&importer, applyExtrusion);
        if (!readOk || importer.ellipseCount != 2u
            || imported.mBlock->ent.size() != 2u) {
            std::cerr << "ELLIPSE valid read: ok=" << readOk
                      << " callbacks=" << importer.ellipseCount
                      << " entities=" << imported.mBlock->ent.size()
                      << " applyExt=" << applyExtrusion << '\n';
            return false;
        }
        const DRW_Ellipse* parsedDefault = nullptr;
        const DRW_Ellipse* parsedOblique = nullptr;
        for (const DRW_Entity* entity : imported.mBlock->ent) {
            if (entity == nullptr || entity->eType != DRW::ELLIPSE)
                return false;
            const auto* ellipse = static_cast<const DRW_Ellipse*>(entity);
            if (std::abs(ellipse->basePoint.x - 1.0) <= 1.0e-9)
                parsedDefault = ellipse;
            else if (std::abs(ellipse->basePoint.x + 2.0) <= 1.0e-9)
                parsedOblique = ellipse;
        }
        const auto near = [](double value, double expected) {
            return std::isfinite(value)
                && std::abs(value - expected) <= 1.0e-9;
        };
        return parsedDefault != nullptr && parsedOblique != nullptr
            && !parsedDefault->haveExtrusion
            && parsedDefault->extPoint.x == 0.0
            && parsedDefault->extPoint.y == 0.0
            && parsedDefault->extPoint.z == 1.0
            && parsedOblique->haveExtrusion
            && near(parsedDefault->basePoint.x, 1.0)
            && near(parsedDefault->basePoint.y, 2.0)
            && near(parsedDefault->basePoint.z, 3.0)
            && near(parsedDefault->secPoint.x, 4.0)
            && near(parsedDefault->secPoint.y, 0.0)
            && near(parsedDefault->secPoint.z, 0.0)
            && near(parsedOblique->basePoint.x, -2.0)
            && near(parsedOblique->basePoint.y, 5.0)
            && near(parsedOblique->basePoint.z, 7.0)
            && near(parsedOblique->secPoint.x, 4.0)
            && near(parsedOblique->secPoint.y, 0.0)
            && near(parsedOblique->secPoint.z, -3.0)
            && near(parsedOblique->extPoint.x, 0.6)
            && near(parsedOblique->extPoint.y, 0.0)
            && near(parsedOblique->extPoint.z, 0.8);
    };
    const auto rejectedWithoutPublishingEllipse =
        [](const std::filesystem::path& path) {
        dx_data imported;
        EllipseCaptureIface importer(imported);
        const bool importOk = importer.fileImport(path.string(), &imported,
                                                  false);
        const bool onlyEarlierValidEllipseWasPublished =
            importer.ellipseCount == 1u && imported.mBlock->ent.size() == 1u
            && imported.mBlock->ent.front() != nullptr
            && imported.mBlock->ent.front()->eType == DRW::ELLIPSE;
        if (importOk || !onlyEarlierValidEllipseWasPublished) {
            std::cerr << "ELLIPSE malformed read: path=" << path.filename()
                      << " ok=" << importOk
                      << " callbacks=" << importer.ellipseCount;
            std::cerr << '\n';
        }
        return !importOk && onlyEarlierValidEllipseWasPublished;
    };

    struct WriterNegative {
        const char* name;
        std::function<void(DRW_Ellipse&)> corrupt;
    };
    const std::vector<WriterNegative> writerNegatives = {
        {"zero-normal", [](DRW_Ellipse& ellipse) {
            ellipse.extPoint = DRW_Coord(0.0, 0.0, 0.0);
        }},
        {"nonfinite-center", [](DRW_Ellipse& ellipse) {
            ellipse.basePoint.x = std::numeric_limits<double>::quiet_NaN();
        }},
        {"nonfinite-major-axis", [](DRW_Ellipse& ellipse) {
            ellipse.secPoint.z = std::numeric_limits<double>::infinity();
        }},
        {"zero-major-axis", [](DRW_Ellipse& ellipse) {
            ellipse.secPoint = DRW_Coord(0.0, 0.0, 0.0);
        }},
        {"nonperpendicular-axis", [](DRW_Ellipse& ellipse) {
            ellipse.extPoint = DRW_Coord(0.6, 0.0, 0.8);
        }},
        {"zero-ratio", [](DRW_Ellipse& ellipse) {
            ellipse.ratio = 0.0;
        }},
        {"negative-ratio", [](DRW_Ellipse& ellipse) {
            ellipse.ratio = -0.5;
        }}
    };
    bool writerNegativesPass = true;
    for (const WriterNegative& invalid : writerNegatives) {
        for (const auto& testCase :
             {std::make_pair(DRW::AC1027, false),
              std::make_pair(DRW::AC1027, true),
              std::make_pair(DRW::AC1009, false)}) {
            const std::string encoding = testCase.second ? "binary" : "ascii";
            const std::filesystem::path output = directory /
                (std::string("libdxfrw-ellipse-writer-") + invalid.name + "-"
                 + encoding + "-"
                 + std::to_string(static_cast<int>(testCase.first)) + ".dxf");
            std::filesystem::remove(output, ec);
            dx_data invalidSource;
            auto* invalidEllipse = new DRW_Ellipse();
            invalidEllipse->basePoint = DRW_Coord(1.0, 2.0, 3.0);
            invalidEllipse->secPoint = DRW_Coord(4.0, 0.0, 0.0);
            invalidEllipse->ratio = 0.5;
            invalidEllipse->staparam = 0.25;
            invalidEllipse->endparam = 5.5;
            invalid.corrupt(*invalidEllipse);
            invalidSource.mBlock->ent.push_back(invalidEllipse);
            dx_iface invalidExporter;
            const bool rejected = !invalidExporter.fileExport(
                output.string(), testCase.first, testCase.second,
                &invalidSource, false)
                && !std::filesystem::exists(output);
            if (!rejected) {
                std::cerr << "ELLIPSE writer accepted invalid geometry: "
                          << invalid.name << " version="
                          << static_cast<int>(testCase.first)
                          << " binary=" << testCase.second << '\n';
            }
            writerNegativesPass = writerNegativesPass && rejected;
            std::filesystem::remove(output, ec);
        }
    }

    const bool validDefaultMode = importedValidModes(false);
    const bool validLegacyMode = importedValidModes(true);
    const bool zeroRejected =
        rejectedWithoutPublishingEllipse(zeroNormalPath);
    const bool nonFiniteRejected =
        rejectedWithoutPublishingEllipse(nonFiniteNormalPath);
    const bool nonPerpendicularRejected =
        rejectedWithoutPublishingEllipse(nonPerpendicularPath);
    const bool zeroMajorAxisRejected =
        rejectedWithoutPublishingEllipse(zeroMajorAxisPath);
    const bool zeroRatioRejected =
        rejectedWithoutPublishingEllipse(zeroRatioPath);
    const bool negativeRatioRejected =
        rejectedWithoutPublishingEllipse(negativeRatioPath);
    const bool result = validDefaultMode && validLegacyMode && zeroRejected
        && nonFiniteRejected && nonPerpendicularRejected
        && zeroMajorAxisRejected && zeroRatioRejected && negativeRatioRejected
        && writerNegativesPass;
    if (!result) {
        std::cerr << "ELLIPSE extrusion gate: default=" << validDefaultMode
                  << " legacy=" << validLegacyMode << " zero="
                  << zeroRejected << " non-finite=" << nonFiniteRejected
                  << " non-perpendicular=" << nonPerpendicularRejected
                  << " zero-axis=" << zeroMajorAxisRejected
                  << " zero-ratio=" << zeroRatioRejected
                  << " negative-ratio=" << negativeRatioRejected
                  << " writer=" << writerNegativesPass << '\n';
    }
    for (const std::filesystem::path& path :
         {validPath, zeroNormalPath, nonFiniteNormalPath,
          nonPerpendicularPath, zeroMajorAxisPath, zeroRatioPath,
          negativeRatioPath})
        std::filesystem::remove(path, ec);
    return result;
}

bool runDxfNonUnitExtrusionPolicy(
        bool binary, const std::filesystem::path& directory, bool keepOutput) {
    const std::filesystem::path output = directory /
        (binary ? "libdxfrw-extrusion-policy-binary.dxf"
                : "libdxfrw-extrusion-policy-ascii.dxf");
    const double capZ = std::sqrt(1.0 - 0.01 * 0.01);
    const double axisCutoff = 1.0 / 64.0;
    const double yAtCutoffZ = std::sqrt(1.0 - axisCutoff * axisCutoff);
    const double xBelowYAtCutoffZ =
        std::sqrt(1.0 - 0.01 * 0.01 - axisCutoff * axisCutoff);
    const std::vector<DRW_Coord> normals {
        {0.6, 0.0, 0.8}, {1.2, 0.0, 1.6},
        {0.01, 0.0, capZ}, {0.02, 0.0, 2.0 * capZ},
        {0.01, 0.0, -capZ}, {0.02, 0.0, -2.0 * capZ},
        // Independently exercise the Y predicate and both strict equality
        // edges of Autodesk's arbitrary-axis cutoff. The z values keep these
        // normals unit length so normalization cannot move equality across
        // the branch boundary.
        {0.0, 0.01, capZ},
        {0.0, axisCutoff, yAtCutoffZ},
        {0.01, axisCutoff, xBelowYAtCutoffZ},
        {axisCutoff, 0.01, xBelowYAtCutoffZ}};
    dx_data source;
    for (const DRW_Coord& normal : normals) {
        auto* arc = new DRW_Arc();
        arc->basePoint = DRW_Coord(2.0, 3.0, 4.0);
        arc->extPoint = normal;
        arc->radious = 1.75;
        arc->staangle = 0.25;
        arc->endangle = 1.5;
        arc->thickness = 2.5;
        source.mBlock->ent.push_back(arc);
        auto* polyline = new DRW_LWPolyline();
        polyline->elevation = 4.0;
        polyline->extPoint = normal;
        polyline->addVertex(DRW_Vertex2D(2.0, 3.0, 0.25));
        polyline->addVertex(DRW_Vertex2D(4.0, 5.0, 0.0));
        source.mBlock->ent.push_back(polyline);
    }
    auto* reflected = new DRW_LWPolyline();
    reflected->extPoint = DRW_Coord(0.0, 0.0, -1.0);
    reflected->addVertex(DRW_Vertex2D(2.0, 3.0, 0.25));
    reflected->addVertex(DRW_Vertex2D(4.0, 5.0, 0.0));
    source.mBlock->ent.push_back(reflected);
    dx_iface exporter;
    if (!exporter.fileExport(output.string(), DRW::AC1027, binary,
                             &source, false))
        return false;

    class Capture final : public dx_iface {
    public:
        explicit Capture(dx_data& data) {
            cData = &data;
            currentBlock = data.mBlock;
        }
    };
    const auto near = [](double actual, double expected) {
        return std::isfinite(actual) && std::abs(actual - expected) < 1e-9;
    };
    const auto samePoint = [&near](const DRW_Coord& a, const DRW_Coord& b) {
        return near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z);
    };
    const auto expectedOcsPoint = [](const DRW_Coord& point,
                                     const DRW_Coord& direction) {
        // Independent test oracle transcribed from Autodesk's arbitrary-axis
        // definition. Do not call DRW_Entity::calculateAxis/extrudePoint.
        const double length = std::sqrt(direction.x * direction.x
            + direction.y * direction.y + direction.z * direction.z);
        const DRW_Coord normal(direction.x / length, direction.y / length,
                               direction.z / length);
        DRW_Coord axisX;
        if (std::abs(normal.x) < 1.0 / 64.0
            && std::abs(normal.y) < 1.0 / 64.0) {
            axisX = DRW_Coord(normal.z, 0.0, -normal.x);
        } else {
            axisX = DRW_Coord(-normal.y, normal.x, 0.0);
        }
        const double axisLength = std::sqrt(axisX.x * axisX.x
            + axisX.y * axisX.y + axisX.z * axisX.z);
        axisX.x /= axisLength;
        axisX.y /= axisLength;
        axisX.z /= axisLength;
        const DRW_Coord axisY(
            normal.y * axisX.z - normal.z * axisX.y,
            normal.z * axisX.x - normal.x * axisX.z,
            normal.x * axisX.y - normal.y * axisX.x);
        return DRW_Coord(
            point.x * axisX.x + point.y * axisY.x + point.z * normal.x,
            point.x * axisX.y + point.y * axisY.y + point.z * normal.y,
            point.x * axisX.z + point.y * axisY.z + point.z * normal.z);
    };
    const auto decodedArcStartPoint = [](const DRW_Arc& arc,
                                         bool applyExtrusion) {
        const double angle = arc.staangle;
        const double cosine = std::cos(angle);
        const double sine = std::sin(angle);
        if (!applyExtrusion) {
            return DRW_Coord(
                arc.basePoint.x + arc.radious * cosine,
                arc.basePoint.y + arc.radious * sine,
                arc.basePoint.z);
        }

        const double normalLength = std::hypot(
            arc.extPoint.x, arc.extPoint.y, arc.extPoint.z);
        if (!std::isfinite(normalLength) || normalLength == 0.0)
            return DRW_Coord(std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0);
        const DRW_Coord normal(
            arc.extPoint.x / normalLength,
            arc.extPoint.y / normalLength,
            arc.extPoint.z / normalLength);
        DRW_Coord axisX;
        if (std::abs(normal.x) < 1.0 / 64.0
            && std::abs(normal.y) < 1.0 / 64.0) {
            axisX = DRW_Coord(normal.z, 0.0, -normal.x);
        } else {
            axisX = DRW_Coord(-normal.y, normal.x, 0.0);
        }
        const double axisLength = std::hypot(axisX.x, axisX.y, axisX.z);
        if (!std::isfinite(axisLength) || axisLength == 0.0)
            return DRW_Coord(std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0);
        axisX.x /= axisLength;
        axisX.y /= axisLength;
        axisX.z /= axisLength;
        const DRW_Coord axisY(
            normal.y * axisX.z - normal.z * axisX.y,
            normal.z * axisX.x - normal.x * axisX.z,
            normal.x * axisX.y - normal.y * axisX.x);
        return DRW_Coord(
            arc.basePoint.x + arc.radious
                * (cosine * axisX.x + sine * axisY.x),
            arc.basePoint.y + arc.radious
                * (cosine * axisX.y + sine * axisY.y),
            arc.basePoint.z + arc.radious
                * (cosine * axisX.z + sine * axisY.z));
    };
    bool valid = true;
    for (bool applyExtrusion : {false, true}) {
        dx_data imported;
        Capture capture(imported);
        const std::string path = output.string();
        dxfRW reader(path.c_str());
        bool modeValid = reader.read(&capture, applyExtrusion)
            && imported.mBlock->ent.size() == normals.size() * 2u + 1u;
        std::size_t entityIndex = 0;
        for (const DRW_Entity* entity : imported.mBlock->ent) {
            if (!modeValid)
                break;
            if (entityIndex == normals.size() * 2u) {
                const auto* polyline = dynamic_cast<const DRW_LWPolyline*>(entity);
                // LibreCAD owns the reflected bulge sign policy. Preserve the
                // callback's old axial projection and the original bulge.
                modeValid = polyline != nullptr && polyline->vertlist.size() == 2u
                    && near(polyline->vertlist[0]->x, applyExtrusion ? -2.0 : 2.0)
                    && near(polyline->vertlist[0]->y, 3.0)
                    && polyline->vertlist[0]->bulge == 0.25
                    && samePoint(polyline->extPoint, DRW_Coord(0.0, 0.0, -1.0));
            } else {
                const std::size_t normalIndex = entityIndex / 2u;
                const DRW_Coord rawPoint(2.0, 3.0, 4.0);
                const DRW_Coord expected = applyExtrusion
                    ? expectedOcsPoint(rawPoint, normals[normalIndex])
                    : rawPoint;
                if ((entityIndex & 1u) == 0u) {
                    const auto* arc = dynamic_cast<const DRW_Arc*>(entity);
                    const DRW_Coord& normal = normals[normalIndex];
                    const double normalLength = std::sqrt(normal.x * normal.x
                        + normal.y * normal.y + normal.z * normal.z);
                    const bool mirrored = applyExtrusion
                        && std::abs(normal.x / normalLength) < 1.0 / 64.0
                        && std::abs(normal.y / normalLength) < 1.0 / 64.0
                        && normal.z < 0.0;
                    modeValid = arc != nullptr && samePoint(arc->basePoint, expected)
                        && samePoint(arc->extPoint, normals[normalIndex])
                        && arc->radious == 1.75 && arc->thickness == 2.5
                        && near(arc->staangle, mirrored ? M_PI - 1.5 : 0.25)
                        && near(arc->endangle, mirrored ? M_PI - 0.25 : 1.5)
                        && near(arc->endangle - arc->staangle, 1.25);
                    if (modeValid
                        && (!applyExtrusion || normalIndex < 4u)) {
                        const double sourceStartAngle = 0.25;
                        const DRW_Coord rawArcStart(
                            2.0 + 1.75 * std::cos(sourceStartAngle),
                            3.0 + 1.75 * std::sin(sourceStartAngle),
                            4.0);
                        const DRW_Coord expectedArcStart = applyExtrusion
                            ? expectedOcsPoint(rawArcStart,
                                               normals[normalIndex])
                            : rawArcStart;
                        modeValid = samePoint(
                            decodedArcStartPoint(*arc, applyExtrusion),
                            expectedArcStart);
                    }
                } else {
                    const auto* polyline = dynamic_cast<const DRW_LWPolyline*>(entity);
                    modeValid = polyline != nullptr && polyline->vertlist.size() == 2u
                        && near(polyline->vertlist[0]->x, expected.x)
                        && near(polyline->vertlist[0]->y, expected.y)
                        && samePoint(polyline->extPoint, normals[normalIndex])
                        && polyline->elevation == 4.0
                        && polyline->vertlist[0]->bulge == 0.25;
                }
            }
            ++entityIndex;
        }
        if (!modeValid)
            std::cerr << "DXF accepted-normal policy mismatch: binary=" << binary
                      << " applyExt=" << applyExtrusion
                      << " entity=" << entityIndex << '\n';
        valid = modeValid && valid;
    }
    if (!keepOutput) {
        std::error_code ec;
        std::filesystem::remove(output, ec);
    }
    return valid;
}

bool runDxfArcCircleThicknessRoundTrip(
        bool binary, const std::filesystem::path& directory) {
    const std::filesystem::path output = directory /
        (binary ? "libdxfrw-arc-circle-thickness-binary.dxf"
                : "libdxfrw-arc-circle-thickness-ascii.dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    dx_data source;
    auto* circle = new DRW_Circle();
    circle->basePoint = DRW_Coord(2.0, 3.0, 4.0);
    circle->extPoint = DRW_Coord(0.6, 0.0, 0.8);
    circle->radious = 2.5;
    circle->thickness = 3.75;
    source.mBlock->ent.push_back(circle);

    auto* arc = new DRW_Arc();
    arc->basePoint = DRW_Coord(2.0, 3.0, 4.0);
    arc->extPoint = DRW_Coord(0.6, 0.0, 0.8);
    arc->radious = 1.75;
    arc->thickness = 1.25;
    arc->staangle = 0.25;
    arc->endangle = 1.5;
    source.mBlock->ent.push_back(arc);

    dx_iface exporter;
    if (!exporter.fileExport(output.string(), DRW::AC1027, binary,
                             &source, false)) {
        std::filesystem::remove(output, ec);
        return false;
    }

    class ArcCircleCapture final : public dx_iface {
    public:
        dx_data data;
        DRW_Circle circle;
        DRW_Arc arc;
        bool hasCircle = false;
        bool hasArc = false;

        ArcCircleCapture() {
            cData = &data;
            currentBlock = data.mBlock;
        }

        void addCircle(const DRW_Circle& value) override {
            circle = value;
            hasCircle = true;
        }

        void addArc(const DRW_Arc& value) override {
            arc = value;
            hasArc = true;
        }
    };

    const auto readAndCheck = [&](bool applyExtrusion) {
        const std::string outputName = output.string();
        dxfRW reader(outputName.c_str());
        ArcCircleCapture capture;
        const bool readOk = reader.read(&capture, applyExtrusion);
        if (!readOk || !capture.hasCircle || !capture.hasArc) {
            std::cerr << "ARC/CIRCLE thickness read failed: binary=" << binary
                      << " applyExt=" << applyExtrusion << " ok=" << readOk
                      << " circle=" << capture.hasCircle
                      << " arc=" << capture.hasArc << '\n';
            return false;
        }
        const DRW_Circle* parsedCircle = &capture.circle;
        const DRW_Arc* parsedArc = &capture.arc;
        const auto near = [](double actual, double expected) {
            return std::isfinite(actual)
                && std::abs(actual - expected) <= 1.0e-9;
        };
        const auto pointNear = [&near](const DRW_Coord& actual,
                                       const DRW_Coord& expected) {
            return near(actual.x, expected.x)
                && near(actual.y, expected.y)
                && near(actual.z, expected.z);
        };
        const DRW_Coord expectedCenter = applyExtrusion
            ? DRW_Coord(0.0, 2.0, 5.0)
            : DRW_Coord(2.0, 3.0, 4.0);
        const bool fieldsMatch = parsedCircle != nullptr && parsedArc != nullptr
            && near(parsedCircle->thickness, 3.75)
            && near(parsedArc->thickness, 1.25)
            && near(parsedCircle->radious, 2.5)
            && near(parsedArc->radious, 1.75)
            && pointNear(parsedCircle->basePoint, expectedCenter)
            && pointNear(parsedArc->basePoint, expectedCenter)
            && pointNear(parsedCircle->extPoint, DRW_Coord(0.6, 0.0, 0.8))
            && pointNear(parsedArc->extPoint, DRW_Coord(0.6, 0.0, 0.8))
            && near(parsedArc->staangle, 0.25)
            && near(parsedArc->endangle, 1.5);
        if (!fieldsMatch) {
            std::cerr << "ARC/CIRCLE thickness fields differ: binary=" << binary
                      << " applyExt=" << applyExtrusion
                      << " circle-thickness="
                      << (parsedCircle ? parsedCircle->thickness : -999.0)
                      << " arc-thickness="
                      << (parsedArc ? parsedArc->thickness : -999.0)
                      << " circle-center-x="
                      << (parsedCircle ? parsedCircle->basePoint.x : -999.0)
                      << " circle-center-y="
                      << (parsedCircle ? parsedCircle->basePoint.y : -999.0)
                      << " circle-center-z="
                      << (parsedCircle ? parsedCircle->basePoint.z : -999.0)
                      << " arc-center-x="
                      << (parsedArc ? parsedArc->basePoint.x : -999.0)
                      << " arc-center-y="
                      << (parsedArc ? parsedArc->basePoint.y : -999.0)
                      << " arc-center-z="
                      << (parsedArc ? parsedArc->basePoint.z : -999.0)
                      << '\n';
        }
        return fieldsMatch;
    };

    const bool valid = readAndCheck(false) && readAndCheck(true);
    std::filesystem::remove(output, ec);
    return valid;
}

bool runDxfRejectsInvalidFaceFlags(bool binary,
                                   const std::filesystem::path& directory) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::array<int, 3> invalidFlags{{-1, 16, 65536}};
    bool allRejected = true;
    for (const int flags : invalidFlags) {
        const std::filesystem::path output = directory /
            ("libdxfrw-invalid-3dface-flags-" + encoding + "-"
             + std::to_string(flags) + ".dxf");
        std::error_code ec;
        std::filesystem::remove(output, ec);

        dx_data source;
        auto* face = new DRW_3Dface();
        face->basePoint = DRW_Coord(1.0, 2.0, 3.0);
        face->secPoint = DRW_Coord(4.0, 5.0, 6.0);
        face->thirdPoint = DRW_Coord(7.0, 8.0, 9.0);
        face->fourPoint = DRW_Coord(10.0, 11.0, 12.0);
        face->invisibleflag = flags;
        source.mBlock->ent.push_back(face);

        dx_iface exporter;
        const bool writeSucceeded = exporter.fileExport(
            output.string(), DRW::AC1027, binary, &source, false);
        if (writeSucceeded || std::filesystem::exists(output))
            allRejected = false;
        std::filesystem::remove(output, ec);
    }
    return allRejected;
}

DRW_Coord referenceInsertTransform(const DRW_Coord& point,
                                   const DRW_Coord& blockBase,
                                   const DRW_Insert& insert) {
    DRW_Coord normal = insert.extPoint;
    const double normalLength = std::sqrt(normal.x * normal.x
        + normal.y * normal.y + normal.z * normal.z);
    if (!std::isfinite(normalLength) || normalLength == 0.0)
        return DRW_Coord(std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0);
    normal.x /= normalLength;
    normal.y /= normalLength;
    normal.z /= normalLength;

    DRW_Coord axisX;
    if (std::abs(normal.x) < 1.0 / 64.0
        && std::abs(normal.y) < 1.0 / 64.0) {
        // Autodesk's arbitrary-axis rule uses Wy x N close to world Z.
        axisX = DRW_Coord(normal.z, 0.0, -normal.x);
    } else {
        // Otherwise use Wz x N.
        axisX = DRW_Coord(-normal.y, normal.x, 0.0);
    }
    const double axisLength = std::sqrt(axisX.x * axisX.x
        + axisX.y * axisX.y + axisX.z * axisX.z);
    if (!std::isfinite(axisLength) || axisLength == 0.0)
        return DRW_Coord(std::numeric_limits<double>::quiet_NaN(), 0.0, 0.0);
    axisX.x /= axisLength;
    axisX.y /= axisLength;
    axisX.z /= axisLength;
    const DRW_Coord axisY(
        normal.y * axisX.z - normal.z * axisX.y,
        normal.z * axisX.x - normal.x * axisX.z,
        normal.x * axisX.y - normal.y * axisX.x);

    const double sx = (point.x - blockBase.x) * insert.xscale;
    const double sy = (point.y - blockBase.y) * insert.yscale;
    const double sz = (point.z - blockBase.z) * insert.zscale;
    const double cosine = std::cos(insert.angle);
    const double sine = std::sin(insert.angle);
    const double rx = sx * cosine - sy * sine;
    const double ry = sx * sine + sy * cosine;
    return DRW_Coord(
        insert.basePoint.x * axisX.x + insert.basePoint.y * axisY.x
            + insert.basePoint.z * normal.x + rx * axisX.x + ry * axisY.x
            + sz * normal.x,
        insert.basePoint.x * axisX.y + insert.basePoint.y * axisY.y
            + insert.basePoint.z * normal.y + rx * axisX.y + ry * axisY.y
            + sz * normal.y,
        insert.basePoint.x * axisX.z + insert.basePoint.y * axisY.z
            + insert.basePoint.z * normal.z + rx * axisX.z + ry * axisY.z
            + sz * normal.z);
}

bool nearDxfValue(double value, double expected) {
    return std::isfinite(value)
        && std::abs(value - expected) <= 1.0e-9;
}

class SplineBodyParserProbe : public DRW_Spline {
public:
    bool parseBody(DRW::Version version, dwgBuffer& buffer,
                   std::uint64_t bodyEndBit) {
        if (bodyEndBit > std::numeric_limits<std::uint32_t>::max())
            return false;
        objSize = static_cast<std::uint32_t>(bodyEndBit);
        dwgDataEndBit = bodyEndBit;
        return parseDwgSplineBody(version, &buffer);
    }
};

bool runR2013SplineBitLongBoundaryTest() {
    // ODA v5.4.1 §20.4.40 defines both R2013+ fields as BL. Build this
    // scenario-2 body directly from bitstream primitives rather than through
    // DRW_Spline::encodeDwgSplineBody(), then place a sentinel at the exact
    // entity-body boundary to detect a field-width/cursor regression.
    constexpr std::int32_t splineFlags1 = 13; // fit points, use knot param, closed
    constexpr std::int32_t knotParameter = 2;
    constexpr std::int32_t sentinel = 777;
    const DRW_Coord startTangent(0.0, 0.0, 0.0);
    const DRW_Coord endTangent(0.0, 0.0, 0.0);
    const DRW_Coord firstFit(1.0, 2.0, 0.0);
    const DRW_Coord secondFit(3.0, 0.0, 4.0);

    dwgBufferW encoded;
    encoded.putBitLong(2); // scenario
    encoded.putBitLong(splineFlags1);
    encoded.putBitLong(knotParameter);
    encoded.putBitLong(1); // degree
    encoded.putBitDouble(0.125); // fit tolerance
    encoded.put3BitDouble(startTangent);
    encoded.put3BitDouble(endTangent);
    encoded.putBitLong(2); // fit-point count
    encoded.put3BitDouble(firstFit);
    encoded.put3BitDouble(secondFit);
    if (!encoded.isGood())
        return false;

    const std::uint64_t encodedBits =
        static_cast<std::uint64_t>(encoded.size()) * 8u;
    const std::uint64_t bodyEndBit = encoded.bitPos() == 0
        ? encodedBits
        : encodedBits - (8u - encoded.bitPos());
    if (bodyEndBit == 0
        || bodyEndBit > std::numeric_limits<std::uint32_t>::max())
        return false;
    encoded.putBitLong(sentinel);
    if (!encoded.isGood())
        return false;

    dwgBuffer input(encoded.data().data(), encoded.data().size());
    SplineBodyParserProbe parsed;
    if (!parsed.parseBody(DRW::AC1027, input, bodyEndBit))
        return false;

    const bool fieldsMatch = parsed.m_scenario == 2
        && parsed.m_splineFlags1 == splineFlags1
        && parsed.m_knotParam == knotParameter
        && parsed.degree == 1 && parsed.flags == 1
        && parsed.nfit == 2 && parsed.tolfit == 0.125
        && parsed.tgStart.x == startTangent.x
        && parsed.tgStart.y == startTangent.y
        && parsed.tgStart.z == startTangent.z
        && parsed.tgEnd.x == endTangent.x
        && parsed.tgEnd.y == endTangent.y
        && parsed.tgEnd.z == endTangent.z
        && parsed.fitlist.size() == 2
        && parsed.fitlist[0] != nullptr
        && parsed.fitlist[0]->x == firstFit.x
        && parsed.fitlist[0]->y == firstFit.y
        && parsed.fitlist[0]->z == firstFit.z
        && parsed.fitlist[1] != nullptr
        && parsed.fitlist[1]->x == secondFit.x
        && parsed.fitlist[1]->y == secondFit.y
        && parsed.fitlist[1]->z == secondFit.z;
    if (!fieldsMatch || !input.isGood() || input.getBitLong() != sentinel
        || !input.isGood())
        return false;

    // These four nonzero values each use selector 01 followed by one byte.
    // Exercise the body helper's own partial-publication contract, not the
    // separate enclosing SPLINE/HELIX reset and callback contract.
    for (const std::size_t selectorBit : {0u, 10u, 20u, 30u}) {
        std::vector<std::uint8_t> malformed = encoded.data();
        for (std::size_t bit = selectorBit; bit < selectorBit + 2u; ++bit)
            malformed[bit / 8u] |= static_cast<std::uint8_t>(0x80u >> (bit % 8u));
        dwgBuffer bad(malformed.data(), malformed.size());
        SplineBodyParserProbe retry;
        retry.degree = 71;
        if (retry.parseBody(DRW::AC1027, bad, bodyEndBit) || bad.isGood()
            || bad.getPosition() * 8u + bad.getBitPos() != selectorBit + 2u)
            return false;
        if ((selectorBit == 0u && retry.m_scenario != 0)
            || (selectorBit == 10u && retry.m_splineFlags1 != 0)
            || (selectorBit == 20u && retry.m_knotParam != 15)
            || retry.degree != (selectorBit == 30u ? 0 : 71)
            || (selectorBit != 0u && retry.m_scenario != 2))
            return false;
        // A retry uses fresh input; the failed live BL cursor is invalid.
        dwgBuffer corrected(encoded.data().data(), encoded.data().size());
        if (!retry.parseBody(DRW::AC1027, corrected, bodyEndBit)
            || !corrected.isGood() || retry.m_scenario != 2
            || retry.m_splineFlags1 != splineFlags1
            || retry.m_knotParam != knotParameter || retry.degree != 1
            || corrected.getBitLong() != sentinel || !corrected.isGood())
            return false;

        // Test every boundary within the two selector and eight payload bits.
        for (std::size_t available = 0; available < 10u; ++available) {
            dwgBuffer truncated(encoded.data().data(), encoded.data().size());
            SplineBodyParserProbe incomplete;
            incomplete.degree = 71;
            if (incomplete.parseBody(DRW::AC1027, truncated, selectorBit + available)
                || !truncated.isGood()
                || truncated.getPosition() * 8u + truncated.getBitPos() != selectorBit
                || incomplete.degree != 71)
                return false;
            if (selectorBit != 0u && incomplete.m_scenario != 2)
                return false; // Earlier body fields can remain assigned.
            dwgBuffer retryInput(encoded.data().data(), encoded.data().size());
            if (!incomplete.parseBody(DRW::AC1027, retryInput, bodyEndBit)
                || !retryInput.isGood() || incomplete.m_splineFlags1 != splineFlags1
                || incomplete.m_knotParam != knotParameter || incomplete.degree != 1)
                return false;
        }
    }
    return true;
}

bool runAc1024SplineVersionBoundaryTest() {
    // The R2013+ BL fields must not be consumed by AC1024. The three older
    // scenario flags remain separate B fields immediately after degree.
    constexpr std::int32_t sentinel = 509;
    dwgBufferW encoded;
    encoded.putBitLong(1); // control-point scenario
    encoded.putBitLong(1); // degree
    encoded.putBoolBit(true);  // rational
    encoded.putBoolBit(true);  // closed
    encoded.putBoolBit(false); // periodic
    encoded.putBitDouble(0.125); // knot tolerance
    encoded.putBitDouble(0.25);  // control-point tolerance
    encoded.putBitLong(4); // knot count = control count + degree + 1
    encoded.putBitLong(2); // control count
    encoded.putBoolBit(true); // weights present
    encoded.putBitDouble(0.0);
    encoded.putBitDouble(0.0);
    encoded.putBitDouble(1.0);
    encoded.putBitDouble(1.0);
    encoded.put3BitDouble(DRW_Coord(0.0, 0.0, 0.0));
    encoded.putBitDouble(1.0);
    encoded.put3BitDouble(DRW_Coord(2.0, 0.0, 0.0));
    encoded.putBitDouble(1.5);
    if (!encoded.isGood())
        return false;

    const std::uint64_t encodedBits =
        static_cast<std::uint64_t>(encoded.size()) * 8u;
    const std::uint64_t bodyEndBit = encoded.bitPos() == 0
        ? encodedBits
        : encodedBits - (8u - encoded.bitPos());
    if (bodyEndBit == 0
        || bodyEndBit > std::numeric_limits<std::uint32_t>::max())
        return false;
    encoded.putBitLong(sentinel);
    if (!encoded.isGood())
        return false;

    dwgBuffer input(encoded.data().data(), encoded.data().size());
    SplineBodyParserProbe parsed;
    if (!parsed.parseBody(DRW::AC1024, input, bodyEndBit))
        return false;

    const bool fieldsMatch = parsed.m_scenario == 1
        && parsed.m_splineFlags1 == 0 && parsed.m_knotParam == 15
        && parsed.degree == 1 && parsed.flags == 5
        && parsed.nknots == 4 && parsed.ncontrol == 2
        && parsed.nfit == 0 && parsed.tolknot == 0.125
        && parsed.tolcontrol == 0.25
        && parsed.knotslist == std::vector<double>({0.0, 0.0, 1.0, 1.0})
        && parsed.weightlist == std::vector<double>({1.0, 1.5})
        && parsed.controllist.size() == 2
        && parsed.controllist[0] != nullptr
        && parsed.controllist[0]->x == 0.0
        && parsed.controllist[0]->y == 0.0
        && parsed.controllist[0]->z == 0.0
        && parsed.controllist[1] != nullptr
        && parsed.controllist[1]->x == 2.0
        && parsed.controllist[1]->y == 0.0
        && parsed.controllist[1]->z == 0.0;
    return fieldsMatch && input.isGood() && input.getBitLong() == sentinel
        && input.isGood();
}

bool runDxfInsertTransformRoundTrip(bool binary,
                                    const std::filesystem::path& directory,
                                    bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory /
        ("libdxfrw-dxf-insert-transform-" + encoding + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    dx_data source;
    auto* innerBlock = new dx_ifaceBlock();
    innerBlock->name = "LOCAL_INNER_3D";
    innerBlock->basePoint = DRW_Coord(1.0, 2.0, 3.0);
    auto* blockPoint = new DRW_Point();
    blockPoint->basePoint = DRW_Coord(4.0, 6.0, 8.0);
    innerBlock->ent.push_back(blockPoint);
    source.blocks.push_back(innerBlock);

    auto* outerBlock = new dx_ifaceBlock();
    outerBlock->name = "LOCAL_OUTER_3D";
    outerBlock->basePoint = DRW_Coord(2.0, -1.0, 3.0);
    auto* nested = new DRW_Insert();
    nested->name = innerBlock->name;
    nested->basePoint = DRW_Coord(6.0, 7.0, 8.0);
    nested->xscale = 2.0;
    nested->yscale = 0.5;
    nested->zscale = 1.0;
    nested->angle = 1.57079632679489661923;
    outerBlock->ent.push_back(nested);
    source.blocks.push_back(outerBlock);

    auto* root = new DRW_Insert();
    root->name = outerBlock->name;
    root->basePoint = DRW_Coord(10.0, 20.0, 30.0);
    root->xscale = -2.0;
    root->yscale = 3.0;
    root->zscale = 0.5;
    root->angle = 1.57079632679489661923;
    const double rootNormalComponent = std::sqrt(0.5);
    root->extPoint = DRW_Coord(0.0, rootNormalComponent,
                               rootNormalComponent);
    auto attribute = std::make_shared<DRW_Attrib>();
    attribute->tag = "LOCAL_3D_TAG";
    attribute->text = "LOCAL_3D_VALUE";
    attribute->basePoint = DRW_Coord(11.0, 12.0, 13.0);
    attribute->height = 1.25;
    root->attlist.push_back(attribute);
    source.mBlock->ent.push_back(root);

    auto* array = new DRW_Insert();
    array->name = outerBlock->name;
    array->basePoint = DRW_Coord(-3.0, 4.0, 5.0);
    array->xscale = 1.5;
    array->yscale = -0.5;
    array->zscale = 2.0;
    array->angle = -1.04719755119659774615;
    array->extPoint = DRW_Coord(0.0, 0.0, -1.0);
    array->colcount = 3;
    array->rowcount = 2;
    array->colspace = 4.25;
    array->rowspace = 6.5;
    source.mBlock->ent.push_back(array);

    dx_iface exporter;
    if (!exporter.fileExport(output.string(), DRW::AC1027, binary, &source,
                             false)) {
        std::cerr << "DXF INSERT export failed (" << encoding << "): "
                  << output << '\n';
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }
    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(output.string(), &imported, false)) {
        std::cerr << "DXF INSERT import failed (" << encoding << "): "
                  << output << '\n';
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }

    const dx_ifaceBlock* decodedInner = nullptr;
    const dx_ifaceBlock* decodedOuter = nullptr;
    for (const dx_ifaceBlock* block : imported.blocks) {
        if (block->name == "LOCAL_INNER_3D")
            decodedInner = block;
        else if (block->name == "LOCAL_OUTER_3D")
            decodedOuter = block;
    }
    const DRW_Point* decodedPoint = nullptr;
    if (decodedInner != nullptr) {
        for (const DRW_Entity* entity : decodedInner->ent) {
            if (entity != nullptr && entity->eType == DRW::POINT)
                decodedPoint = static_cast<const DRW_Point*>(entity);
        }
    }
    const DRW_Insert* decodedNested = nullptr;
    if (decodedOuter != nullptr) {
        for (const DRW_Entity* entity : decodedOuter->ent) {
            if (entity != nullptr && entity->eType == DRW::INSERT)
                decodedNested = static_cast<const DRW_Insert*>(entity);
        }
    }
    const DRW_Insert* decodedRoot = nullptr;
    const DRW_Insert* decodedArray = nullptr;
    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity == nullptr || entity->eType != DRW::INSERT)
            continue;
        const auto* insert = static_cast<const DRW_Insert*>(entity);
        if (insert->isMInsert())
            decodedArray = insert;
        else
            decodedRoot = insert;
    }

    const bool blockFieldsValid = decodedInner != nullptr
        && decodedOuter != nullptr && decodedPoint != nullptr
        && decodedInner->basePoint.x == 1.0
        && decodedInner->basePoint.y == 2.0
        && decodedInner->basePoint.z == 3.0
        && decodedPoint->basePoint.x == 4.0
        && decodedPoint->basePoint.y == 6.0
        && decodedPoint->basePoint.z == 8.0
        && decodedOuter->basePoint.x == 2.0
        && decodedOuter->basePoint.y == -1.0
        && decodedOuter->basePoint.z == 3.0;
    const bool nestedFieldsValid = decodedNested != nullptr
        && decodedNested->name == "LOCAL_INNER_3D"
        && decodedNested->basePoint.x == 6.0
        && decodedNested->basePoint.y == 7.0
        && decodedNested->basePoint.z == 8.0
        && decodedNested->xscale == 2.0 && decodedNested->yscale == 0.5
        && decodedNested->zscale == 1.0
        && nearDxfValue(decodedNested->angle, 1.57079632679489661923);
    const bool rootFieldsValid = decodedRoot != nullptr
        && decodedRoot->name == "LOCAL_OUTER_3D"
        && decodedRoot->basePoint.x == 10.0
        && decodedRoot->basePoint.y == 20.0
        && decodedRoot->basePoint.z == 30.0
        && decodedRoot->xscale == -2.0 && decodedRoot->yscale == 3.0
        && decodedRoot->zscale == 0.5
        && nearDxfValue(decodedRoot->angle, 1.57079632679489661923)
        && nearDxfValue(decodedRoot->extPoint.y, rootNormalComponent)
        && nearDxfValue(decodedRoot->extPoint.z, rootNormalComponent)
        && decodedRoot->attlist.size() == 1
        && decodedRoot->attlist.front() != nullptr
        && decodedRoot->attlist.front()->tag == "LOCAL_3D_TAG"
        && decodedRoot->attlist.front()->text == "LOCAL_3D_VALUE"
        && decodedRoot->attlist.front()->basePoint.x == 11.0
        && decodedRoot->attlist.front()->basePoint.y == 12.0
        && decodedRoot->attlist.front()->basePoint.z == 13.0;
    const bool arrayFieldsValid = decodedArray != nullptr
        && decodedArray->name == "LOCAL_OUTER_3D"
        && decodedArray->basePoint.x == -3.0
        && decodedArray->basePoint.y == 4.0
        && decodedArray->basePoint.z == 5.0
        && decodedArray->xscale == 1.5 && decodedArray->yscale == -0.5
        && decodedArray->zscale == 2.0
        && nearDxfValue(decodedArray->angle, -1.04719755119659774615)
        && decodedArray->extPoint.z == -1.0
        && decodedArray->colcount == 3 && decodedArray->rowcount == 2
        && decodedArray->colspace == 4.25 && decodedArray->rowspace == 6.5;

    bool oracleValid = false;
    bool arrayOracleValid = false;
    if (blockFieldsValid && nestedFieldsValid && rootFieldsValid) {
        const DRW_Coord inOuter = referenceInsertTransform(
            decodedPoint->basePoint, decodedInner->basePoint, *decodedNested);
        const DRW_Coord inWorld = referenceInsertTransform(
            inOuter, decodedOuter->basePoint, *decodedRoot);
        oracleValid = nearDxfValue(inWorld.x, 32.0)
            && nearDxfValue(inWorld.y, 19.0 / std::sqrt(2.0))
            && nearDxfValue(inWorld.z, 51.0 / std::sqrt(2.0));
        if (decodedArray != nullptr) {
            DRW_Insert arrayCell = *decodedArray;
            const double columnOffset = 2.0 * decodedArray->colspace;
            const double rowOffset = decodedArray->rowspace;
            const double cosine = std::cos(decodedArray->angle);
            const double sine = std::sin(decodedArray->angle);
            // MINSERT grid offsets are in OCS, rotate with the array, and are
            // not scaled by the referenced block's scale factors.
            arrayCell.basePoint.x += columnOffset * cosine - rowOffset * sine;
            arrayCell.basePoint.y += columnOffset * sine + rowOffset * cosine;
            const DRW_Coord arrayWorldPoint = referenceInsertTransform(
                inOuter, decodedOuter->basePoint, arrayCell);
            arrayOracleValid = nearDxfValue(
                    arrayWorldPoint.x, (-11.0 + std::sqrt(3.0)) / 4.0)
                && nearDxfValue(arrayWorldPoint.y,
                                (15.0 - 23.0 * std::sqrt(3.0)) / 4.0)
                && nearDxfValue(arrayWorldPoint.z, -25.0);
        }
    }
    if (!keepOutput)
        std::filesystem::remove(output, ec);
    const bool valid = blockFieldsValid && nestedFieldsValid && rootFieldsValid
        && arrayFieldsValid && oracleValid && arrayOracleValid;
    if (!valid)
        std::cerr << "DXF INSERT semantic mismatch (" << encoding
                  << "): block=" << blockFieldsValid
                  << " nested=" << nestedFieldsValid << " root=" << rootFieldsValid
                  << " array=" << arrayFieldsValid << " oracle=" << oracleValid
                  << " arrayOracle=" << arrayOracleValid
                  << '\n';
    return valid;
}

bool runDxfInsertRejectsInvalidPayload() {
    const std::filesystem::path output =
        std::filesystem::temp_directory_path()
        / "libdxfrw-dxf-insert-invalid-payload.dxf";
    const auto reject = [&](const DRW_Insert& invalid,
                            const char* suffix) {
        std::error_code ec;
        const std::filesystem::path target = output.parent_path()
            / (output.stem().string() + suffix + output.extension().string());
        std::filesystem::remove(target, ec);
        dx_data source;
        source.mBlock->ent.push_back(new DRW_Insert(invalid));
        dx_iface exporter;
        const bool rejected = !exporter.fileExport(target.string(),
            DRW::AC1027, false, &source, false);
        std::filesystem::remove(target, ec);
        return rejected;
    };
    DRW_Insert invalidCount;
    invalidCount.name = "LOCAL_BAD_MINSERT";
    invalidCount.colcount = std::numeric_limits<std::int16_t>::max() + 1;
    DRW_Insert invalidPoint;
    invalidPoint.name = "LOCAL_BAD_INSERT_POINT";
    invalidPoint.basePoint.x = std::numeric_limits<double>::quiet_NaN();
    return reject(invalidCount, "-count") && reject(invalidPoint, "-point");
}

DRW_Coord dimensionFrameWcs(int normal, DRW_Coord point) {
    if (normal == 1) return {-point.x, point.y, -point.z};
    if (normal == 2) return {-point.x, -.8 * point.y + .6 * point.z,
                            .6 * point.y + .8 * point.z};
    if (normal == 3) return {-.8 * point.y + .6 * point.z, point.x,
                            .6 * point.y + .8 * point.z};
    return point;
}

class DimensionCloneElevationInterface final : public dx_iface {
public:
    explicit DimensionCloneElevationInterface(dwgRW* writer = nullptr)
        : writer_(writer) {
        cData = &data_;
        currentBlock = data_.mBlock;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }

    void writeEntities() override {
        if (writer_ == nullptr)
            return;
        DRW_DimAligned tilted;
        tilted.setText("CLONE_TILTED");
        tilted.setExtrusion({0.0, 0.6, 0.8});
        tilted.setTextPoint({2.0, 3.0, 4.0});
        tilted.setClonePoint({1.0, -2.0, 4.0});
        tilted.setAnonymousBlockScale({1.25, 0.75, 2.5});
        tilted.setAnonymousBlockRotation(0.375);
        tilted.setDimPoint({5.0, 6.0, 4.0});
        tilted.setDef1Point({7.0, 8.0, 4.0});
        tilted.setDef2Point({9.0, 10.0, 4.0});
        tilted.applyExtrusion();
        wroteDimensions_ = writer_->writeDimension(&tilted);

        DRW_DimAngular angular;
        angular.setText("ANGULAR_APPLIED");
        angular.setExtrusion({0.0, 0.6, 0.8});
        angular.setTextPoint({2.0, 3.0, 4.0});
        angular.setDimPoint({5.0, 6.0, 0.0});
        angular.setFirstLine1({1.0, 2.0, 4.0});
        angular.setFirstLine2({7.0, 6.0, 4.0});
        angular.setSecondLine1({4.0, 5.0, 4.0});
        angular.applyExtrusion();
        wroteDimensions_ = writer_->writeDimension(&angular)
            && wroteDimensions_;

        DRW_DimAligned zeroElevation;
        zeroElevation.setText("CLONE_ZERO");
        zeroElevation.setExtrusion({0.0, 0.0, 1.0});
        zeroElevation.setTextPoint({11.0, 12.0, 0.0});
        zeroElevation.setClonePoint({13.0, -14.0, 0.0});
        zeroElevation.setAnonymousBlockScale({1.0, 1.0, 1.0});
        zeroElevation.setAnonymousBlockRotation(0.0);
        zeroElevation.setDimPoint({15.0, 16.0, 0.0});
        zeroElevation.setDef1Point({17.0, 18.0, 0.0});
        zeroElevation.setDef2Point({19.0, 20.0, 0.0});
        wroteDimensions_ = writer_->writeDimension(&zeroElevation)
            && wroteDimensions_;

        DRW_DimAligned reflected;
        reflected.setText("CLONE_REFLECTED");
        reflected.setExtrusion({0.0, 0.0, -1.0});
        reflected.setTextPoint({21.0, 22.0, 0.0});
        reflected.setClonePoint({23.0, -24.0, 0.0});
        reflected.setAnonymousBlockScale({0.5, 1.5, 2.25});
        reflected.setAnonymousBlockRotation(-0.625);
        reflected.setDimPoint({25.0, 26.0, 0.0});
        reflected.setDef1Point({27.0, 28.0, 0.0});
        reflected.setDef2Point({29.0, 30.0, 0.0});
        wroteDimensions_ = writer_->writeDimension(&reflected)
            && wroteDimensions_;

        DRW_Line following;
        following.basePoint = {901.0, 902.0, 903.0};
        following.secPoint = {904.0, 905.0, 906.0};
        wroteFollowingLine_ = writer_->writeLine(&following)
            && following.handle != 0;
    }

    bool wroteDimensions() const { return wroteDimensions_; }
    bool wroteFollowingLine() const { return wroteFollowingLine_; }

    bool decodedDimensionsMatch() const {
        const std::array<const char*, 3> names {{
            "CLONE_TILTED", "CLONE_ZERO", "CLONE_REFLECTED"}};
        const std::array<DRW_Coord, 3> normals {{{
            0.0, 0.6, 0.8}, {0.0, 0.0, 1.0}, {0.0, 0.0, -1.0}}};
        const std::array<DRW_Coord, 3> textPoints {{{
            2.0, 3.0, 4.0}, {11.0, 12.0, 0.0}, {21.0, 22.0, 0.0}}};
        const std::array<DRW_Coord, 3> clonePoints {{{
            1.0, -2.0, 4.0}, {13.0, -14.0, 0.0},
            {23.0, -24.0, 0.0}}};
        const std::array<DRW_Coord, 3> pictureScales {{{
            1.25, 0.75, 2.5}, {1.0, 1.0, 1.0}, {0.5, 1.5, 2.25}}};
        const std::array<double, 3> pictureRotations {{0.375, 0.0, -0.625}};
        bool angularFound = false;
        const auto same = [](DRW_Coord lhs, DRW_Coord rhs) {
            return nearDxfValue(lhs.x, rhs.x)
                && nearDxfValue(lhs.y, rhs.y)
                && nearDxfValue(lhs.z, rhs.z);
        };
        std::array<bool, 3> found {{false, false, false}};
        bool followingLine = false;
        for (const DRW_Entity* entity : data_.mBlock->ent) {
            if (const auto* dimension =
                    dynamic_cast<const DRW_DimAligned*>(entity)) {
                const auto it = std::find_if(names.cbegin(), names.cend(),
                    [dimension](const char* name) {
                        return dimension->getText() == name;
                    });
                if (it == names.cend())
                    return false;
                const std::size_t index = static_cast<std::size_t>(
                    std::distance(names.cbegin(), it));
                if (found[index]
                    || !same(dimension->getExtrusion(), normals[index])
                    || !same(dimension->getTextPoint(), textPoints[index])
                    || !same(dimension->getClonepoint(), clonePoints[index])
                    || !same(dimension->getAnonymousBlockScale(), pictureScales[index])
                    || !nearDxfValue(dimension->getAnonymousBlockRotation(),
                                     pictureRotations[index])) {
                    const DRW_Coord normal = dimension->getExtrusion();
                    const DRW_Coord text = dimension->getTextPoint();
                    const DRW_Coord clone = dimension->getClonepoint();
                    const DRW_Coord scale = dimension->getAnonymousBlockScale();
                    std::cerr << "DIMENSION " << names[index]
                              << " normal=" << normal.x << ',' << normal.y
                              << ',' << normal.z << " text=" << text.x << ','
                              << text.y << ',' << text.z << " clone="
                              << clone.x << ',' << clone.y << ',' << clone.z
                              << " expectedClone=" << clonePoints[index].x
                              << ',' << clonePoints[index].y << ','
                              << clonePoints[index].z << " scale="
                              << scale.x << ',' << scale.y << ',' << scale.z
                              << " rotation="
                              << dimension->getAnonymousBlockRotation() << '\n';
                    return false;
                }
                found[index] = true;
            } else if (const auto* angular =
                           dynamic_cast<const DRW_DimAngular*>(entity)) {
                const DRW_Coord expectedText{2.0, 3.0, 4.0};
                const DRW_Coord expectedArc{5.0, 6.0, 0.0};
                if (angularFound || angular->getText() != "ANGULAR_APPLIED"
                    || !same(angular->getExtrusion(), {0.0, 0.6, 0.8})
                    || !same(angular->getTextPoint(), expectedText)
                    || !same(angular->getDimPoint(), expectedArc))
                    return false;
                angularFound = true;
            } else if (const auto* line =
                           dynamic_cast<const DRW_Line*>(entity)) {
                followingLine = line->basePoint.x == 901.0
                    && line->basePoint.y == 902.0
                    && line->basePoint.z == 903.0
                    && line->secPoint.x == 904.0
                    && line->secPoint.y == 905.0
                    && line->secPoint.z == 906.0;
            } else {
                return false;
            }
        }
        return std::all_of(found.cbegin(), found.cend(),
                           [](bool value) { return value; })
            && angularFound && followingLine
            && data_.mBlock->ent.size() == 5u;
    }

private:
    dwgRW* writer_ {nullptr};
    dx_data data_;
    bool wroteDimensions_ {false};
    bool wroteFollowingLine_ {false};
};

bool runDwgDimensionCloneElevation(const std::filesystem::path& directory) {
    const std::uint64_t nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const std::filesystem::path output = directory
        / ("libdxfrw-dimension-clone-elevation-"
           + std::to_string(nonce) + ".dwg");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{output};

    dwgRW writer(output.string().c_str());
    DimensionCloneElevationInterface source(&writer);
    if (!writer.write(&source, DRW::AC1015, true)
        || !source.wroteDimensions() || !source.wroteFollowingLine())
        return false;

    for (const bool applyExtrusion : {false, true}) {
        dwgRW reader(output.string().c_str());
        DimensionCloneElevationInterface capture;
        if (!reader.read(&capture, applyExtrusion)
            || !capture.decodedDimensionsMatch()) {
            std::cerr << "DWG DIMENSION clone elevation mismatch, applyExtrusion="
                      << applyExtrusion << '\n';
            return false;
        }
    }
    return true;
}

bool writeDimensionFrameLiteral(const std::filesystem::path& path, bool binary) {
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
    tags->writeString(9, "$UCSORG"); point(10, {100, 200, 300});
    tags->writeString(9, "$UCSXDIR"); point(10, {0, 1, 0});
    tags->writeString(9, "$UCSYDIR"); point(10, {-1, 0, 0});
    tags->writeString(9, "$INSUNITS"); tags->writeInt16(70, 4);
    tags->writeString(0, "ENDSEC");
    // Each dimension has an existing distinct picture block. These small
    // field controls do not claim whole-resource/native rendering closure.
    tags->writeString(0, "SECTION"); tags->writeString(2, "BLOCKS");
    for (int normal = 0; normal != 4; ++normal) {
        for (int kind = 0; kind != 9; ++kind) {
            const int id = normal * 9 + kind;
            const auto name = "*D7O_" + std::to_string(normal) + "_" + std::to_string(kind);
            tags->writeString(0, "BLOCK"); tags->writeString(5, DRW::toHexStr(0xB000u + id));
            tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
            tags->writeString(100, "AcDbBlockBegin"); tags->writeString(2, name);
            tags->writeInt16(70, 1); point(10, {0, 0, 0}); tags->writeString(3, name);
            tags->writeString(0, "LINE"); tags->writeString(5, DRW::toHexStr(0xC000u + id));
            tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
            tags->writeString(100, "AcDbLine"); point(10, {100.0 + id, 200, 300});
            point(11, {101.0 + id, 202, 303});
            tags->writeString(0, "ENDBLK"); tags->writeString(5, DRW::toHexStr(0xD000u + id));
            tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
            tags->writeString(100, "AcDbBlockEnd");
        }
    }
    tags->writeString(0, "ENDSEC");
    tags->writeString(0, "SECTION"); tags->writeString(2, "ENTITIES");
    for (int normal = 0; normal != 4; ++normal) {
        for (int kind = 0; kind != 9; ++kind) {
            tags->writeString(0, kind == 7 ? "ARC_DIMENSION"
                                          : kind == 8 ? "LARGE_RADIAL_DIMENSION" : "DIMENSION");
            tags->writeString(5, DRW::toHexStr(0xE000u + normal * 9 + kind));
            tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
            tags->writeString(100, "AcDbDimension"); tags->writeInt16(280, 0);
            tags->writeString(2, "*D7O_" + std::to_string(normal) + "_" + std::to_string(kind));
            point(10, dimensionFrameWcs(normal, {3, 8, 4}));
            point(11, {2, 3, 4}); // OCS text, not a WCS definition point
            const int subtype = kind == 7 ? 5 : kind == 8 ? 4 : kind;
            const int userPositioned = normal % 2 == 1 && kind < 7 ? 128 : 0;
            tags->writeInt16(70, 32 | subtype | (kind == 6 ? 64 : 0)
                                     | userPositioned);
            tags->writeString(1, "F" + std::to_string(normal) + "-" + std::to_string(kind));
            tags->writeString(3, "STANDARD"); tags->writeInt16(71, 5);
            if (normal == 1) point(210, {0, 0, -1});
            if (normal == 2) point(210, {0, .6, .8});
            if (normal == 3) point(210, {.6, 0, .8});
            const auto first = dimensionFrameWcs(normal, {1, 2, 4});
            const auto second = dimensionFrameWcs(normal, {7, 6, 4});
            const auto circle = dimensionFrameWcs(normal, {4, 5, 4});
            switch (kind) {
            case 0: case 1:
                tags->writeString(100, "AcDbAlignedDimension");
                point(12, {1, -2, 4}); point(13, first); point(14, second);
                if (kind == 0) {
                    tags->writeDouble(50, 35); tags->writeDouble(52, 10);
                    tags->writeString(100, "AcDbRotatedDimension");
                }
                break;
            case 2:
                tags->writeString(100, "AcDb2LineAngularDimension");
                point(13, first); point(14, second); point(15, circle);
                point(16, {5, 6, 4}); // angular arc location is OCS
                break;
            case 3: case 4:
                tags->writeString(100, kind == 3 ? "AcDbDiametricDimension" : "AcDbRadialDimension");
                point(15, circle); tags->writeDouble(40, .25); break;
            case 5:
                tags->writeString(100, "AcDb3PointAngularDimension");
                point(13, first); point(14, second); point(15, circle); break;
            case 6:
                tags->writeString(100, "AcDbOrdinateDimension");
                point(13, first); point(14, second); break;
            case 7:
                tags->writeString(100, "AcDbArcDimension");
                point(13, first); point(14, second); point(15, circle);
                tags->writeDouble(40, .25); tags->writeDouble(41, 1.75);
                tags->writeInt16(70, 0); tags->writeInt16(71, 0);
                // Optional leader flags/coordinates have a separate existing
                // metadata contract; this slice does not qualify that mapping.
                break;
            case 8:
                tags->writeString(100, "AcDbRadialDimensionLarge");
                point(13, circle); point(14, dimensionFrameWcs(normal, {2, 4, 4}));
                point(15, dimensionFrameWcs(normal, {6, 7, 4}));
                tags->writeDouble(40, .75); break;
            }
        }
    }
    // A following entity proves that every DIMENSION record remains bounded
    // when its independent group-70 flag bits vary.
    tags->writeString(0, "LINE"); tags->writeString(5, "EFFF");
    tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
    tags->writeString(100, "AcDbLine"); point(10, {901, 902, 903});
    point(11, {904, 905, 906});
    tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
    return !tags->hasWriteError() && stream.good();
}

std::vector<int> dimensionFrameExpectedWireFlags() {
    std::vector<int> expected;
    expected.reserve(28);
    for (int normal = 0; normal != 4; ++normal) {
        for (int kind = 0; kind != 7; ++kind) {
            const int userPositioned = normal % 2 == 1 ? 128 : 0;
            expected.push_back(32 | kind | (kind == 6 ? 64 : 0)
                               | userPositioned);
        }
    }
    return expected;
}

bool dimensionFrameWireFlagsMatch(const std::filesystem::path& path,
                                  bool binary,
                                  const std::vector<int>& expected) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream)
        return false;
    if (binary)
        stream.seekg(22);
    std::unique_ptr<dxfReader> reader;
    if (binary)
        reader = std::make_unique<dxfReaderBinary>(&stream);
    else
        reader = std::make_unique<dxfReaderAscii>(&stream);
    std::vector<int> actual;
    bool inDimension = false;
    int code = 0;
    while (reader->readRec(&code)) {
        if (code == 0) {
            inDimension = reader->getString() == "DIMENSION";
        } else if (inDimension && code == 70) {
            actual.push_back(reader->getInt32());
            inDimension = false;
        }
    }
    return actual == expected;
}

class CommonDimensionFlagEncodeProbe final : public DRW_Dimension {
public:
    bool encodeBase(DRW::Version version, dwgBufferW& output) const {
        return encodeDwgDimBase(version, &output);
    }
};

class CommonDimensionPicturePlacementEncodeProbe final : public DRW_Dimension {
public:
    bool encodeBase(DRW::Version version, dwgBufferW& body,
                    dwgBufferW& strings) const {
        return encodeDwgDimBase(version, &body, &strings);
    }
    void setCloneForWire(DRW_Coord point) { setPt2(point); }
};

class DimensionPicturePlacementStateProbe final : public DRW_Dimension {
public:
    using DRW_Dimension::DRW_Dimension;
    void resetForTest() { resetDwgState(); }
};

bool dimensionPicturePlacementStateLifecycleMatches() {
    const DRW_Coord expectedScale{1.25, 0.75, 2.5};
    constexpr double expectedRotation = 0.375;
    const auto matches = [](const DRW_Dimension& dimension,
                            DRW_Coord scale, double rotation) {
        const DRW_Coord actualScale = dimension.getAnonymousBlockScale();
        return nearDxfValue(actualScale.x, scale.x)
            && nearDxfValue(actualScale.y, scale.y)
            && nearDxfValue(actualScale.z, scale.z)
            && nearDxfValue(dimension.getAnonymousBlockRotation(), rotation);
    };

    DimensionPicturePlacementStateProbe source;
    source.setAnonymousBlockScale(expectedScale);
    source.setAnonymousBlockRotation(expectedRotation);
    DimensionPicturePlacementStateProbe copied(source);
    DimensionPicturePlacementStateProbe assigned;
    assigned = source;
    if (!matches(copied, expectedScale, expectedRotation)
        || !matches(assigned, expectedScale, expectedRotation))
        return false;

    source.resetForTest();
    const DRW_Coord identityScale{1.0, 1.0, 1.0};
    return matches(source, identityScale, 0.0)
        && matches(copied, expectedScale, expectedRotation)
        && matches(assigned, expectedScale, expectedRotation);
}

bool dimensionPicturePlacementRejectsNonFiniteWithoutWriting() {
    CommonDimensionPicturePlacementEncodeProbe dimension;
    dimension.setAnonymousBlockScale(
        {1.0, std::numeric_limits<double>::quiet_NaN(), 1.0});
    dwgBufferW body, strings;
    return !dimension.encodeBase(DRW::AC1015, body, strings)
        && body.isGood() && strings.isGood()
        && body.data().empty() && strings.data().empty();
}

class DxfDimensionPicturePlacementExportProbe final : public dx_iface {
public:
    explicit DxfDimensionPicturePlacementExportProbe(DRW_Dimension& dimension)
        : dimension_(&dimension) {}

    void setDimension(DRW_Dimension& dimension) { dimension_ = &dimension; }

    void writeEntities() override {
        wroteDimension = dxfW != nullptr && dimension_ != nullptr
            && dxfW->writeDimension(dimension_);
        diagnosticCode = dxfW == nullptr
            ? std::string{} : dxfW->getLastDiagnostic().code;
    }

    bool wroteDimension {false};
    int callbackCount {0};
    DRW_Coord observedScale{1.0, 1.0, 1.0};
    double observedRotation {0.0};
    std::string diagnosticCode;

private:
    DRW_Dimension* dimension_;
};

bool runDxfDimensionPicturePlacementPolicy(
    const std::filesystem::path& directory, bool keepOutput) {
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>{input},
                           std::istreambuf_iterator<char>{});
    };
    const std::uint64_t nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto output = directory
        / ("libdxfrw-dimension-picture-placement-"
           + std::to_string(nonce) + ".dxf");
    struct Cleanup {
        std::filesystem::path path;
        bool keep;
        ~Cleanup() {
            if (!keep) {
                std::error_code error;
                std::filesystem::remove(path, error);
            }
        }
    } cleanup{output, keepOutput};

    dx_data data;
    DRW_DimAligned aligned;
    aligned.setText("DEFAULT_DIMENSION_PLACEMENT");
    DxfDimensionPicturePlacementExportProbe exporter(aligned);
    const bool defaultExport = exporter.fileExport(
        output.string(), DRW::AC1027, false, &data, false);
    if (!defaultExport || !exporter.wroteDimension) {
        std::cerr << "DIMENSION placement default export failed: export="
                  << defaultExport << " write=" << exporter.wroteDimension
                  << " diagnostic=" << exporter.diagnosticCode << '\n';
        return false;
    }

    const auto rejectThenRetry = [&](DRW_Dimension& dimension,
                                     DRW_Coord scale, double rotation,
                                     const std::string& expectedDiagnostic) {
        exporter.setDimension(dimension);
        dimension.setAnonymousBlockScale(scale);
        dimension.setAnonymousBlockRotation(rotation);
        exporter.wroteDimension = false;
        {
            std::ofstream sentinel(output,
                std::ios::binary | std::ios::trunc);
            sentinel << "KEEP_EXISTING_DXF_DESTINATION";
            if (!sentinel.good()) return false;
        }
        const std::string before = readBytes(output);
        const bool rejected = !exporter.fileExport(
            output.string(), DRW::AC1027, false, &data, false);
        const bool directRejected = !exporter.wroteDimension;
        const bool diagnostic = exporter.diagnosticCode
            == expectedDiagnostic;
        const bool preserved = !before.empty() && readBytes(output) == before;

        dimension.setAnonymousBlockScale({1.0, 1.0, 1.0});
        dimension.setAnonymousBlockRotation(0.0);
        const bool retry = exporter.fileExport(
            output.string(), DRW::AC1027, false, &data, false)
            && exporter.wroteDimension;
        if (!rejected || !directRejected || !diagnostic || !preserved || !retry)
            std::cerr << "DIMENSION placement refusal failed: rejected="
                      << rejected << " directRejected=" << directRejected
                      << " diagnostic=" << diagnostic
                      << " preserved=" << preserved << " retry=" << retry
                      << " code=" << exporter.diagnosticCode << '\n';
        return rejected && directRejected && diagnostic && preserved && retry;
    };

    if (!rejectThenRetry(aligned, {1.25, 0.75, 2.5}, 0.0,
                         "dimension-picture-placement-unrepresented"))
        return false;

    DRW_DimArc arc;
    arc.setText("ARC_DIMENSION_PLACEMENT");
    if (!rejectThenRetry(arc, {1.0, 1.0, 1.0}, 0.375,
                         "dimension-picture-placement-unrepresented"))
        return false;

    DRW_DimLargeRadial largeRadial;
    largeRadial.setText("LARGE_RADIAL_PLACEMENT");
    if (!rejectThenRetry(largeRadial, {2.0, 1.0, 1.0}, 0.0,
                         "dimension-picture-placement-unrepresented"))
        return false;

    return rejectThenRetry(aligned,
        {1.0, std::numeric_limits<double>::quiet_NaN(), 1.0}, 0.0,
        "dimension-picture-placement-nonfinite");
}

bool encodedCommonDimensionPicturePlacementMatches(DRW::Version version) {
    CommonDimensionPicturePlacementEncodeProbe dimension;
    dimension.setExtrusion({0.0, 0.0, 1.0});
    dimension.setTextPoint({2.5, 3.5, 4.5});
    dimension.setDir(0.25);
    dimension.setHDir(-0.5);
    dimension.setAnonymousBlockScale({1.25, 0.75, 2.5});
    dimension.setAnonymousBlockRotation(0.375);
    dimension.setTextLineFactor(1.75);
    dimension.setCloneForWire({11.0, -12.0, 13.0});

    dwgBufferW body, strings;
    if (!dimension.encodeBase(version, body, strings)
        || !body.isGood() || !strings.isGood())
        return false;

    IndependentBitReader wire(body.data(), 0);
    std::uint8_t dimVersion = 0;
    if (version > DRW::AC1021
        && (!wire.readRawByte(dimVersion) || dimVersion != 0))
        return false;
    double ignored = 0.0;
    for (int axis = 0; axis < 3; ++axis) {
        if (!wire.readBitDouble(ignored)) return false; // extrusion 3BD
    }
    double textX = 0.0, textY = 0.0, elevation = 0.0;
    std::uint8_t flags = 0;
    if (!wire.readRawDouble(textX) || !wire.readRawDouble(textY)
        || !wire.readBitDouble(elevation) || !wire.readRawByte(flags))
        return false;
    double textRotation = 0.0, horizontalDirection = 0.0;
    if (!wire.readBitDouble(textRotation)
        || !wire.readBitDouble(horizontalDirection))
        return false;

    DRW_Coord scale;
    double blockRotation = 0.0;
    if (!wire.readBitDouble(scale.x) || !wire.readBitDouble(scale.y)
        || !wire.readBitDouble(scale.z) || !wire.readBitDouble(blockRotation))
        return false;

    std::uint16_t attachment = 0, lineStyle = 0;
    double lineFactor = 0.0, measurement = 0.0;
    if (!wire.readBitShort(attachment) || !wire.readBitShort(lineStyle)
        || !wire.readBitDouble(lineFactor) || !wire.readBitDouble(measurement))
        return false;
    std::uint8_t unknown = 0, flip1 = 0, flip2 = 0;
    if (version > DRW::AC1018
        && (!wire.readBit(unknown) || !wire.readBit(flip1)
            || !wire.readBit(flip2)))
        return false;
    double cloneX = 0.0, cloneY = 0.0;
    if (!wire.readRawDouble(cloneX) || !wire.readRawDouble(cloneY))
        return false;

    return nearDxfValue(textX, 2.5) && nearDxfValue(textY, 3.5)
        && nearDxfValue(elevation, 4.5) && flags == 1
        && nearDxfValue(textRotation, 0.25)
        && nearDxfValue(horizontalDirection, -0.5)
        && nearDxfValue(scale.x, 1.25) && nearDxfValue(scale.y, 0.75)
        && nearDxfValue(scale.z, 2.5) && nearDxfValue(blockRotation, 0.375)
        && attachment == 5 && lineStyle == 1
        && nearDxfValue(lineFactor, 1.75) && nearDxfValue(measurement, 0.0)
        && (version <= DRW::AC1018 || (unknown == 0 && flip1 == 0 && flip2 == 0))
        && nearDxfValue(cloneX, 11.0) && nearDxfValue(cloneY, -12.0);
}

bool dwgCommonDimensionPicturePlacementMatches() {
    const std::array<DRW::Version, 3> versions {{
        DRW::AC1018, DRW::AC1021, DRW::AC1024
    }};
    for (const DRW::Version version : versions) {
        if (!encodedCommonDimensionPicturePlacementMatches(version)) {
            std::cerr << "DWG common DIMENSION anonymous-block scale/rotation wire mismatch at version "
                      << static_cast<int>(version) << '\n';
            return false;
        }
    }
    return true;
}

bool encodedCommonDimensionFlagMatches(DRW::Version version, int type) {
    CommonDimensionFlagEncodeProbe dimension;
    dimension.type = type;
    dimension.setExtrusion({0.0, 0.6, 0.8});
    dimension.setTextPoint({2.5, 3.5, 4.5});
    dimension.setText("FLAG");
    dwgBufferW encoded;
    if (!dimension.encodeBase(version, encoded) || !encoded.isGood())
        return false;

    std::vector<std::uint8_t> bytes = encoded.data();
    if (bytes.empty())
        return false;
    dwgBuffer input(bytes.data(), bytes.size());
    if (version > DRW::AC1021 && input.getRawChar8() != 0)
        return false;
    (void)input.get3BitDouble();
    (void)input.getRawDouble(); // group 11 X
    (void)input.getRawDouble(); // group 11 Y
    (void)input.getBitDouble(); // group 31 Z
    const std::uint8_t rawFlags1 = input.getRawChar8();
    const std::uint8_t expectedFlags1 = static_cast<std::uint8_t>(
        ((type & 0x80) != 0 ? 0 : 1) | ((type & 0x20) != 0 ? 2 : 0));
    return input.isGood() && rawFlags1 == expectedFlags1;
}

class CommonDimensionFlagParseProbe final : public DRW_Dimension {
public:
    void applyExtrusion() override {}

    bool encodeCommonRecord(DRW::Version version, dwgBufferW& body,
                            dwgBufferW& strings,
                            std::uint64_t& dimensionStartBit,
                            std::uint64_t& dimensionDataEndBit) {
        oType = 22; // aligned dimension, used only as the common record type
        handle = 0x245;
        type = 0;
        if (!encodeDwgCommon(version, &body))
            return false;
        dimensionStartBit = static_cast<std::uint64_t>(body.size()) * 8u
            - (8u - body.bitPos()) % 8u;

        // Literal common-DIMENSION wire fields: keep the test independent of
        // encodeDwgDimBase so the parser mapping is checked against raw bytes.
        if (version > DRW::AC1021)
            body.putRawChar8(0); // R2010+ DIMENSION version
        body.put3BitDouble({0.0, 0.0, 1.0}); // extrusion
        body.putRawDouble(2.5); // text point X
        body.putRawDouble(3.5); // text point Y
        body.putBitDouble(4.5); // text point Z
        body.putRawChar8(0); // Flags 1, independently patched per vector
        (version > DRW::AC1018 ? strings : body)
            .putVariableText(version, "PARSE_FLAGS");
        body.putBitDouble(0.0); // rotation
        body.putBitDouble(0.0); // horizontal direction
        body.put3BitDouble({1.0, 1.0, 1.0}); // anonymous block scale
        body.putBitDouble(0.0); // anonymous block rotation
        body.putBitShort(5); // text alignment
        body.putBitShort(1); // line spacing style
        body.putBitDouble(1.0); // line spacing factor
        body.putBitDouble(0.0); // measured value
        if (version > DRW::AC1018) {
            body.putBit(0); // reserved
            body.putBit(0); // first arrow flip
            body.putBit(0); // second arrow flip
        }
        body.putRawDouble(0.0); // clone point X
        body.putRawDouble(0.0); // clone point Y
        if (!body.isGood() || !strings.isGood())
            return false;
        dimensionDataEndBit = static_cast<std::uint64_t>(body.size()) * 8u
            - (8u - body.bitPos()) % 8u;
        return true;
    }

    bool parseCommonRecord(DRW::Version version, dwgBuffer *body,
                           std::uint32_t handleBits = 0) {
        return DRW_Dimension::parseDwg(version, body, nullptr, handleBits);
    }
};

std::uint64_t testDwgBitPosition(const dwgBuffer& buffer) {
    return static_cast<std::uint64_t>(buffer.getPosition()) * 8u
        + buffer.getBitPos();
}

bool writeDwgBitsAt(std::vector<std::uint8_t>& bytes,
                    std::uint64_t startBit,
                    const std::uint8_t *source,
                    std::uint64_t bitCount) {
    const std::uint64_t byteBits = static_cast<std::uint64_t>(bytes.size()) * 8u;
    if (source == nullptr || startBit > byteBits
        || bitCount > byteBits - startBit)
        return false;
    for (std::uint64_t bit = 0; bit < bitCount; ++bit) {
        const std::uint64_t targetBit = startBit + bit;
        const std::size_t targetByte = static_cast<std::size_t>(targetBit / 8u);
        const std::uint8_t targetMask = static_cast<std::uint8_t>(
            1u << (7u - static_cast<unsigned int>(targetBit % 8u)));
        const bool value = (source[static_cast<std::size_t>(bit / 8u)]
            & static_cast<std::uint8_t>(1u << (7u
                - static_cast<unsigned int>(bit % 8u)))) != 0;
        if (value)
            bytes[targetByte] |= targetMask;
        else
            bytes[targetByte] &= static_cast<std::uint8_t>(~targetMask);
    }
    return true;
}

bool patchDwgRawValue(std::vector<std::uint8_t>& bytes,
                      std::uint64_t startBit, std::uint32_t value) {
    dwgBufferW raw;
    raw.putRawLong32(value);
    return raw.isGood() && writeDwgBitsAt(
        bytes, startBit, raw.data().data(), 32u);
}

bool appendTestR2007StringStream(dwgBufferW& data,
                                const dwgBufferW& strings) {
    if (strings.size() > (0x7FFFFFFFULL - 7u) / 8u)
        return false;
    data.alignToByte();
    if (!strings.data().empty())
        data.putBytes(strings.data().data(), strings.size());
    for (int i = 0; i < 7; ++i)
        data.putBit(0);
    data.putRawShort16(static_cast<std::uint16_t>(
        static_cast<std::uint64_t>(strings.size()) * 8u + 7u));
    data.putBit(!strings.data().empty());
    return data.isGood();
}

bool parsedCommonDimensionFlagMatches(DRW::Version version,
                                      std::uint8_t rawFlags1,
                                      int expectedFlags) {
    CommonDimensionFlagParseProbe source;
    dwgBufferW body, strings;
    std::uint64_t dimensionStartBit = 0;
    std::uint64_t dimensionDataEndBit = 0;
    if (!source.encodeCommonRecord(version, body, strings,
                                   dimensionStartBit,
                                   dimensionDataEndBit)
        || !body.isGood() || !strings.isGood()) {
        std::cerr << "DIMENSION raw-flag setup encode failed for version "
                  << static_cast<int>(version) << '\n';
        return false;
    }

    std::vector<std::uint8_t> bytes = body.data();
    if (dimensionStartBit > static_cast<std::uint64_t>(bytes.size()) * 8u) {
        std::cerr << "DIMENSION raw-flag start outside body\n";
        return false;
    }
    dwgBuffer flagReader(bytes.data(), bytes.size());
    if (!flagReader.setPosition(dimensionStartBit >> 3)) {
        std::cerr << "DIMENSION raw-flag seek failed\n";
        return false;
    }
    flagReader.setBitPos(static_cast<std::uint8_t>(dimensionStartBit & 7u));
    if (version > DRW::AC1021)
        (void)flagReader.getRawChar8(); // R2010+ DIMENSION version byte
    (void)flagReader.get3BitDouble();
    (void)flagReader.getRawDouble();
    (void)flagReader.getRawDouble();
    (void)flagReader.getBitDouble();
    const std::uint64_t flagsBit = testDwgBitPosition(flagReader);
    if (!flagReader.isGood()) {
        std::cerr << "DIMENSION raw-flag field walk failed\n";
        return false;
    }
    dwgBufferW rawFlags;
    rawFlags.putRawChar8(rawFlags1);
    if (!rawFlags.isGood()
        || !writeDwgBitsAt(bytes, flagsBit, rawFlags.data().data(), 8u)) {
        std::cerr << "DIMENSION raw-flag patch failed at bit " << flagsBit << '\n';
        return false;
    }

    // Rebuild the data buffer from the independently patched common record.
    dwgBufferW data = body;
    data.data() = bytes;
    if (version > DRW::AC1018
        && !appendTestR2007StringStream(data, strings)) {
        std::cerr << "DIMENSION raw-flag string stream append failed\n";
        return false;
    }
    const std::uint64_t dataEndBit = static_cast<std::uint64_t>(data.size()) * 8u
        - (8u - data.bitPos()) % 8u;

    std::uint64_t sizeFieldBit = 0;
    if (version < DRW::AC1024) {
        dwgBuffer typeReader(data.data().data(), data.size());
        (void)typeReader.getObjType(version);
        sizeFieldBit = testDwgBitPosition(typeReader);
        if (!typeReader.isGood()
            || !patchDwgRawValue(data.data(), sizeFieldBit,
                                 static_cast<std::uint32_t>(dataEndBit))) {
            std::cerr << "DIMENSION raw-flag object size patch failed at bit "
                      << sizeFieldBit << " end=" << dataEndBit << '\n';
            return false;
        }
    }
    data.alignToByte();
    const std::uint64_t objectDataEndBit =
        static_cast<std::uint64_t>(data.size()) * 8u;

    // Build the ordinary three-handle tail used by an entity DIMENSION frame.
    // The base-only parser under test does not consume it, but the versioned
    // frame boundary still needs to exclude it from the AC1024+ data size.
    dwgBufferW handles;
    dwgHandle xDictionary;
    xDictionary.code = 3;
    xDictionary.ref = 0;
    xDictionary.size = 0;
    handles.putHandle(xDictionary);
    dwgHandle dimStyle;
    dimStyle.code = 5;
    dimStyle.ref = 0x15;
    dimStyle.size = 1;
    handles.putHandle(dimStyle);
    dwgHandle block;
    block.code = 0;
    block.ref = 0;
    block.size = 0;
    handles.putHandle(block);
    if (!handles.isGood() || handles.bitPos() != 0) {
        std::cerr << "DIMENSION raw-flag handle stream setup failed\n";
        return false;
    }
    data.putBytes(handles.data().data(), handles.size());
    data.alignToByte();

    const std::size_t frameBytes = data.size();
    data.putRawChar8(0xA5); // following-object sentinel, outside this frame
    if (!data.isGood() || data.size() != frameBytes + 1u
        || data.data()[frameBytes] != 0xA5)
        return false;

    const std::uint32_t handleBits = version >= DRW::AC1024
        ? handles.bitCount() : 0u;
    if (version >= DRW::AC1024
        && objectDataEndBit + handleBits
            != static_cast<std::uint64_t>(frameBytes) * 8u) {
        std::cerr << "DIMENSION raw-flag frame/handle boundary mismatch\n";
        return false;
    }
    DRW_TextCodec codec;
    codec.setVersion(version, false);
    dwgBuffer input(data.data().data(), frameBytes, &codec);
    CommonDimensionFlagParseProbe parsed;
    const bool parsedOkay = parsed.parseCommonRecord(
        version, &input, handleBits);
    const std::uint64_t parsedBit = testDwgBitPosition(input);
    const bool matches = parsedOkay && input.isGood()
        && parsed.type == expectedFlags
        && parsed.getText() == "PARSE_FLAGS"
        && nearDxfValue(parsed.getTextPoint().x, 2.5)
        && nearDxfValue(parsed.getTextPoint().y, 3.5)
        && nearDxfValue(parsed.getTextPoint().z, 4.5)
        && parsedBit == dimensionDataEndBit;
    if (!matches) {
        std::cerr << "DWG DIMENSION raw Flags 1 parse mismatch at version "
                  << static_cast<int>(version) << " raw="
                  << static_cast<unsigned int>(rawFlags1)
                  << " expected=" << expectedFlags << " actual="
                  << parsed.type << " text=" << parsed.getText()
                  << " textSize=" << parsed.getText().size()
                  << " parsedOkay=" << parsedOkay
                  << " bufferGood=" << input.isGood()
                  << " point=" << parsed.getTextPoint().x << ','
                  << parsed.getTextPoint().y << ','
                  << parsed.getTextPoint().z
                  << " cursor=" << parsedBit << " expectedCursor="
                  << dimensionDataEndBit << " frameBytes="
                  << frameBytes << " sentinel="
                  << static_cast<unsigned int>(data.data()[frameBytes])
                  << '\n';
    }
    return matches;
}

bool dwgCommonDimensionFlagsMatch() {
    const std::array<DRW::Version, 3> versions {{
        DRW::AC1018, // R2004, before detached R2007 strings
        DRW::AC1021, // R2007
        DRW::AC1024  // R2010, with the leading DIMENSION version byte
    }};
    const std::array<int, 3> subtypes {{0, 1, 6}}; // linear, aligned, ordinate
    const std::array<int, 4> flags {{0, 0x80, 0x20, 0xA0}};
    const std::array<std::uint8_t, 4> rawFlags1 {{0, 1, 2, 3}};
    const std::array<int, 4> parsedFlags {{0x80, 0, 0xA0, 0x20}};
    for (const DRW::Version version : versions) {
        for (const int subtype : subtypes) {
            for (const int flagBits : flags) {
                const int type = subtype | flagBits;
                if (!encodedCommonDimensionFlagMatches(version, type)) {
                    std::cerr << "DWG common DIMENSION Flags 1 mismatch at version "
                              << static_cast<int>(version) << " type=" << type << '\n';
                    return false;
                }
            }
        }
        for (std::size_t i = 0; i < rawFlags1.size(); ++i) {
            if (!parsedCommonDimensionFlagMatches(version, rawFlags1[i],
                                                  parsedFlags[i])) {
                std::cerr << "DWG common DIMENSION parser Flags 1 mismatch at version "
                          << static_cast<int>(version) << " raw="
                          << static_cast<unsigned int>(rawFlags1[i]) << '\n';
                return false;
            }
        }
    }
    return true;
}

class DimensionFrameCapture final : public dx_iface {
public:
    explicit DimensionFrameCapture(dx_data& data) { cData = &data; currentBlock = data.mBlock; }
    // Capture the actual public callback payload before the converter cache;
    // separate CLI tests verify that cache does not slice these subtypes.
    void addDimArc(const DRW_DimArc* data) override { currentBlock->ent.push_back(new DRW_DimArc(*data)); }
    void addDimRadial(const DRW_DimRadial* data) override {
        if (const auto* large = dynamic_cast<const DRW_DimLargeRadial*>(data))
            currentBlock->ent.push_back(new DRW_DimLargeRadial(*large));
        else dx_iface::addDimRadial(data);
    }
};
}
