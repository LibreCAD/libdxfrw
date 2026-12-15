namespace {
bool runDxfNurbsKnotDomains(bool binary,
                            const std::filesystem::path& directory,
                            bool keepOutput) {
    struct KnotCase {
        const char* name;
        int degree;
        int flags;
        std::vector<double> knots;
        std::vector<DRW_Coord> controls;
        std::vector<DRW_Coord> fits;
        std::vector<double> weights;
        bool valid;
    };
    const std::vector<DRW_Coord> quadratic {{0, 0, 0}, {1, 1, 0}, {2, 0, 0}};
    const std::vector<KnotCase> cases {
        {"clamped", 2, 4, {0, 0, 0, 1, 1, 1}, quadratic, {}, {}, true},
        {"periodic", 2, 7, {-2, -1, 0, 1, 2, 3, 4, 5},
            {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 0}, {1, 0, 0}}, {}, {}, true},
        {"repeated-interior", 2, 4, {0, 0, 0, .5, .5, 1, 1, 1},
            {{0, 0, 0}, {1, 1, 0}, {2, 0, 0}, {3, -1, 0}, {4, 0, 0}}, {}, {}, true},
        {"fit-only", 3, 0, {}, {}, {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}}, {}, true},
        {"decreasing", 2, 4, {0, 0, 0, 1, .5, 1}, quadratic, {}, {}, false},
        {"zero-domain", 2, 4, {0, 0, 0, 0, 0, 0}, quadratic, {}, {}, false},
        {"empty-active-domain", 2, 4, {0, 0, 1, 1, 1, 2}, quadratic, {}, {}, false},
        {"small-domain", 2, 4, {0, 0, 0, 1e-12, 1e-12, 1e-12}, quadratic, {}, {}, true},
        {"zero-weight", 2, 4, {0, 0, 0, 1, 1, 1}, quadratic, {}, {1, 0, 1}, true},
        {"negative-weight", 2, 4, {0, 0, 0, 1, 1, 1}, quadratic, {}, {1, -.25, 1}, true}
    };
    const std::string encoding = binary ? "binary" : "ascii";
    const auto makeCurve = [&](const KnotCase& control, int family) {
        DRW_Spline* spline = family == 1
            ? static_cast<DRW_Spline*>(new DRW_Helix()) : new DRW_Spline();
        spline->degree = control.degree;
        spline->flags = family == 2 ? control.flags & 6 : control.flags;
        spline->knotslist = control.knots;
        spline->weightlist = control.weights;
        for (const auto& point : control.controls)
            spline->controllist.push_back(std::make_shared<DRW_Coord>(point));
        for (const auto& point : control.fits)
            spline->fitlist.push_back(std::make_shared<DRW_Coord>(point));
        if (family == 2) // Auxiliary fit metadata, not a one-point fit-only curve.
            spline->fitlist.push_back(std::make_shared<DRW_Coord>(control.controls.front()));
        if (family == 1) {
            auto* helix = static_cast<DRW_Helix*>(spline);
            helix->axisVector = DRW_Coord(0, 0, 1);
            helix->radius = helix->turns = helix->turnHeight = 1.0;
        }
        return spline;
    };
    const auto makeEntity = [&](const KnotCase& control, int family) -> DRW_Entity* {
        auto* spline = makeCurve(control, family);
        if (family != 2) return spline;
        auto* hatch = new DRW_Hatch();
        hatch->name = "SOLID"; hatch->solid = 1;
        auto loop = std::make_shared<DRW_HatchLoop>(1);
        loop->objlist.push_back(std::shared_ptr<DRW_Spline>(spline));
        if ((control.flags & 2) == 0) {
            auto line = std::make_shared<DRW_Line>();
            line->basePoint = control.controls.back();
            line->secPoint = control.controls.front();
            loop->objlist.push_back(line);
        }
        loop->update(); hatch->appendLoop(loop);
        return hatch;
    };
    const auto curveOf = [](const DRW_Entity* entity, int family) -> const DRW_Spline* {
        if (family != 2) return dynamic_cast<const DRW_Spline*>(entity);
        const auto* hatch = dynamic_cast<const DRW_Hatch*>(entity);
        if (!hatch || hatch->looplist.size() != 1u
            || hatch->looplist.front()->objlist.empty()) return nullptr;
        return dynamic_cast<const DRW_Spline*>(hatch->looplist.front()->objlist.front().get());
    };
    const auto matches = [&](const DRW_Spline* spline, const KnotCase& control, int family) {
        if (!spline || spline->degree != control.degree
            || spline->flags != (family == 2 ? control.flags & 6 : control.flags)
            || spline->knotslist != control.knots || spline->weightlist != control.weights
            || spline->controllist.size() != control.controls.size()
            || spline->fitlist.size() != (family == 2 ? 1u : control.fits.size())) return false;
        for (std::size_t i = 0; i != control.controls.size(); ++i) {
            const auto& point = spline->controllist[i];
            if (!point || point->x != control.controls[i].x
                || point->y != control.controls[i].y || point->z != control.controls[i].z)
                return false;
        }
        if (family == 2) {
            const auto& auxiliaryFit = spline->fitlist.front();
            if (!auxiliaryFit || auxiliaryFit->x != control.controls.front().x
                || auxiliaryFit->y != control.controls.front().y
                || auxiliaryFit->z != control.controls.front().z)
                return false;
        }
        if (control.controls.empty()) {
            for (std::size_t i = 0; i != control.fits.size(); ++i) {
                const auto& point = spline->fitlist[i];
                if (!point || point->x != control.fits[i].x
                    || point->y != control.fits[i].y || point->z != control.fits[i].z)
                    return false;
            }
            return true;
        }
        // Independent quadratic basis on the named span: periodic t=1.5,
        // repeated-interior t=.25, otherwise the clamped-domain midpoint.
        const bool periodic = (control.flags & 2) != 0;
        const std::array<double, 3> basis = periodic
            ? std::array<double, 3>{{.125, .75, .125}}
            : std::array<double, 3>{{.25, .5, .25}};
        double x = 0, y = 0, denominator = 0;
        for (std::size_t j = 0; j != 3u; ++j) {
            const std::size_t index = j + (periodic ? 1u : 0u);
            const double factor = basis[j]
                * (spline->weightlist.empty() ? 1.0 : spline->weightlist[index]);
            x += factor * spline->controllist[index]->x;
            y += factor * spline->controllist[index]->y;
            denominator += factor;
        }
        const double middleWeight = control.weights.empty() ? 1.0 : control.weights[1];
        const double expectedX = periodic ? .125 : 1.0;
        const double expectedY = periodic ? .75 : .5 * middleWeight / (.5 + .5 * middleWeight);
        return std::abs(x / denominator - expectedX) < 1e-12
            && std::abs(y / denominator - expectedY) < 1e-12;
    };
    const auto literal = [&](const std::filesystem::path& path,
                              const KnotCase& control, int family) {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        if (binary) stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
        std::unique_ptr<dxfWriter> tags;
        if (binary) tags = std::make_unique<dxfWriterBinary>(&stream);
        else tags = std::make_unique<dxfWriterAscii>(&stream);
        tags->setVersion("AC1027", true);
        tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
        tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1027");
        tags->writeString(0, "ENDSEC");
        tags->writeString(0, "SECTION"); tags->writeString(2, "ENTITIES");
        tags->writeString(0, family == 2 ? "HATCH" : family == 1 ? "HELIX" : "SPLINE");
        tags->writeString(5, "A0"); tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, family == 2 ? "AcDbHatch" : "AcDbSpline");
        if (family == 2) {
            tags->writeDouble(10, 0); tags->writeDouble(20, 0); tags->writeDouble(30, 0);
            tags->writeString(2, "SOLID"); tags->writeInt16(70, 1); tags->writeInt16(71, 0);
            tags->writeInt32(91, 1); tags->writeInt32(92, 1);
            tags->writeInt32(93, (control.flags & 2) != 0 ? 1 : 2);
            tags->writeInt16(72, 4); tags->writeInt32(94, control.degree);
            tags->writeInt16(73, (control.flags & 4) != 0 ? 1 : 0);
            tags->writeInt16(74, (control.flags & 2) != 0 ? 1 : 0);
            tags->writeInt32(95, static_cast<int>(control.knots.size()));
            tags->writeInt32(96, static_cast<int>(control.controls.size()));
        } else {
            tags->writeInt16(70, control.flags); tags->writeInt16(71, control.degree);
            tags->writeInt16(72, static_cast<int>(control.knots.size()));
            tags->writeInt16(73, static_cast<int>(control.controls.size()));
            tags->writeInt16(74, static_cast<int>(control.fits.size()));
        }
        // Complete-control vectors arrive before knots; early validation at
        // counts or point arrival would incorrectly reject these records.
        for (std::size_t i = 0; i != control.controls.size(); ++i) {
            tags->writeDouble(10, control.controls[i].x); tags->writeDouble(20, control.controls[i].y);
            if (family != 2) tags->writeDouble(30, control.controls[i].z);
            if (!control.weights.empty()) tags->writeDouble(family == 2 ? 42 : 41, control.weights[i]);
        }
        for (double knot : control.knots) tags->writeDouble(40, knot);
        if (family == 2) {
            tags->writeInt32(97, 1);
            tags->writeDouble(11, control.controls.front().x);
            tags->writeDouble(21, control.controls.front().y);
            if ((control.flags & 2) == 0) {
                tags->writeInt16(72, 1);
                tags->writeDouble(10, control.controls.back().x); tags->writeDouble(20, control.controls.back().y);
                tags->writeDouble(11, control.controls.front().x); tags->writeDouble(21, control.controls.front().y);
            }
            tags->writeInt32(97, 0); tags->writeInt16(75, 0);
            tags->writeInt16(76, 1); tags->writeInt32(98, 0);
        } else {
            for (const auto& point : control.fits) {
                tags->writeDouble(11, point.x); tags->writeDouble(21, point.y); tags->writeDouble(31, point.z);
            }
            if (family == 1) {
                tags->writeString(100, "AcDbHelix"); tags->writeInt32(90, 1); tags->writeInt32(91, 0);
                tags->writeDouble(10, 0); tags->writeDouble(20, 0); tags->writeDouble(30, 0);
                tags->writeDouble(11, 0); tags->writeDouble(21, 0); tags->writeDouble(31, 0);
                tags->writeDouble(12, 0); tags->writeDouble(22, 0); tags->writeDouble(32, 1);
                tags->writeDouble(40, 1); tags->writeDouble(41, 1); tags->writeDouble(42, 1);
                tags->writeBool(290, false); tags->writeInt16(280, 0);
            }
        }
        tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
        return !tags->hasWriteError() && stream.good();
    };
    bool valid = true;
    std::error_code ec;
    for (int family = 0; family != 3; ++family) {
        const std::string name = family == 2 ? "hatch" : family == 1 ? "helix" : "spline";
        for (const auto& control : cases) {
            if (control.controls.empty() && family != 0) continue;
            const std::string stem = "libdxfrw-knot-domain-" + name + "-" + encoding + "-" + control.name;
            const auto input = directory / (stem + "-input.dxf");
            const auto output = directory / (stem + "-output.dxf");
            dx_data parsed;
            dx_iface reader;
            const bool read = literal(input, control, family)
                && reader.fileImport(input.string(), &parsed, false);
            const bool readMatches = control.valid
                ? read && parsed.mBlock->ent.size() == 1u
                    && matches(curveOf(parsed.mBlock->ent.front(), family), control, family)
                : !read && parsed.mBlock->ent.empty();
            if (!readMatches)
                std::cerr << "NURBS literal " << name << '/' << control.name << ' ' << encoding
                          << " unexpected read=" << read << '\n';
            valid = readMatches && valid;
            dx_data source;
            source.mBlock->ent.push_back(makeEntity(control, family));
            const DRW_Spline copied(*curveOf(source.mBlock->ent.front(), family));
            DRW_Spline assigned;
            assigned = copied;
            const bool copiedFieldsMatch = matches(&copied, control, family)
                && matches(&assigned, control, family);
            const std::string sentinel = "prior NURBS destination\n";
            if (!control.valid) {
                std::ofstream previous(output, std::ios::binary | std::ios::trunc);
                previous << sentinel;
            }
            dx_iface writer;
            const bool written = writer.fileExport(output.string(), DRW::AC1027, binary, &source, false);
            bool writeMatches;
            if (control.valid) {
                dx_data reopened;
                dx_iface reimporter;
                writeMatches = written && reimporter.fileImport(output.string(), &reopened, false)
                    && reopened.mBlock->ent.size() == 1u
                    && matches(curveOf(reopened.mBlock->ent.front(), family), control, family);
            } else {
                std::ifstream saved(output, std::ios::binary);
                const std::string bytes((std::istreambuf_iterator<char>(saved)), {});
                writeMatches = !written && bytes == sentinel;
            }
            if (!writeMatches)
                std::cerr << "NURBS model " << name << '/' << control.name << ' ' << encoding
                          << " unexpected write=" << written << '\n';
            // Writer normalization must not change the caller's curve tuples,
            // arrays or flags; handle allocation is outside this comparison.
            valid = copiedFieldsMatch && writeMatches
                && matches(curveOf(source.mBlock->ent.front(), family), control, family)
                && valid;
            if (!keepOutput || !control.valid) {
                std::filesystem::remove(input, ec); std::filesystem::remove(output, ec);
            }
        }
    }
    return valid;
}

bool runDxfSplineFitOnlyInput(bool binary,
                              const std::filesystem::path& directory,
                              bool keepOutput,
                              int splineFlags = 0) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::string caseName = encoding + "-flags-" + std::to_string(splineFlags);
    const auto input = directory / ("libdxfrw-spline-fit-only-input-" + caseName + ".dxf");
    const auto output = directory / ("libdxfrw-spline-fit-only-output-" + caseName + ".dxf");
    const std::array<DRW_Coord, 3> expectedFits {{
        {1.25, 2.5, 3.75}, {4.5, 5.75, 6.25}, {7.0, 8.5, 9.25}}};
    const DRW_Coord expectedStartTangent(0.25, 0.5, 0.75);
    const DRW_Coord expectedEndTangent(1.0, 1.25, 1.5);
    const DRW_Coord expectedLineStart(10.0, 11.0, 12.0);
    const DRW_Coord expectedLineEnd(13.0, 14.0, 15.0);
    std::error_code ec;
    const auto cleanup = [&]() {
        if (!keepOutput) {
            std::filesystem::remove(input, ec);
            std::filesystem::remove(output, ec);
        }
    };
    const auto fail = [&](const char* stage) {
        std::cerr << "fit-only SPLINE " << encoding << ' ' << stage << " failed\n";
        cleanup();
        return false;
    };

    // This is literal group-code input, not a file produced by writeSpline().
    // The LINE after the SPLINE is an alignment sentinel for both encodings.
    {
        std::ofstream stream(input, std::ios::binary | std::ios::trunc);
        if (!stream)
            return fail("input open");
        if (binary)
            stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
        std::unique_ptr<dxfWriter> tags;
        if (binary)
            tags = std::make_unique<dxfWriterBinary>(&stream);
        else
            tags = std::make_unique<dxfWriterAscii>(&stream);
        tags->setVersion("AC1027", true);
        tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
        tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1027");
        tags->writeString(0, "ENDSEC");
        writeLiteralDxfLayerZeroTable(*tags);
        tags->writeString(0, "SECTION"); tags->writeString(2, "ENTITIES");
        tags->writeString(0, "SPLINE"); tags->writeString(5, "FCF0");
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbSpline");
        tags->writeInt16(70, splineFlags); tags->writeInt16(71, 3);
        tags->writeInt16(72, 0); tags->writeInt16(73, 0);
        tags->writeInt16(74, static_cast<int>(expectedFits.size()));
        tags->writeDouble(42, 0.001); tags->writeDouble(43, 0.001);
        tags->writeDouble(44, 0.001);
        for (const DRW_Coord& point : expectedFits) {
            tags->writeDouble(11, point.x);
            tags->writeDouble(21, point.y);
            tags->writeDouble(31, point.z);
        }
        tags->writeDouble(12, expectedStartTangent.x);
        tags->writeDouble(22, expectedStartTangent.y);
        tags->writeDouble(32, expectedStartTangent.z);
        tags->writeDouble(13, expectedEndTangent.x);
        tags->writeDouble(23, expectedEndTangent.y);
        tags->writeDouble(33, expectedEndTangent.z);
        tags->writeString(0, "LINE"); tags->writeString(5, "FCF1");
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbLine");
        tags->writeDouble(10, expectedLineStart.x);
        tags->writeDouble(20, expectedLineStart.y);
        tags->writeDouble(30, expectedLineStart.z);
        tags->writeDouble(11, expectedLineEnd.x);
        tags->writeDouble(21, expectedLineEnd.y);
        tags->writeDouble(31, expectedLineEnd.z);
        tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
        if (tags->hasWriteError() || !stream.good())
            return fail("literal write");
    }

    dx_data parsed;
    dx_iface reader;
    if (!reader.fileImport(input.string(), &parsed, false)
        || parsed.mBlock->ent.size() != 2u)
        return fail("literal read / trailing LINE alignment");
    auto entity = parsed.mBlock->ent.cbegin();
    auto* spline = dynamic_cast<DRW_Spline*>(*entity++);
    const auto* line = dynamic_cast<const DRW_Line*>(*entity);
    if (!spline || !line || spline->degree != 3 || spline->flags != splineFlags
        || !spline->controllist.empty() || !spline->knotslist.empty()
        || !spline->weightlist.empty() || spline->fitlist.size() != expectedFits.size()
        || spline->tgStart.x != expectedStartTangent.x
        || spline->tgStart.y != expectedStartTangent.y
        || spline->tgStart.z != expectedStartTangent.z
        || spline->tgEnd.x != expectedEndTangent.x
        || spline->tgEnd.y != expectedEndTangent.y
        || spline->tgEnd.z != expectedEndTangent.z
        || line->basePoint.x != expectedLineStart.x
        || line->basePoint.y != expectedLineStart.y
        || line->basePoint.z != expectedLineStart.z
        || line->secPoint.x != expectedLineEnd.x
        || line->secPoint.y != expectedLineEnd.y
        || line->secPoint.z != expectedLineEnd.z)
        return fail("parsed model shape");
    for (std::size_t i = 0; i != expectedFits.size(); ++i) {
        const auto& actual = spline->fitlist[i];
        if (!actual || actual->x != expectedFits[i].x
            || actual->y != expectedFits[i].y || actual->z != expectedFits[i].z)
            return fail("fit point coordinates");
    }

    dx_iface writer;
    // The R2013+ DWG-only fields select a fit-point curve's parameterization,
    // which DXF cannot encode. Non-default choices must fail closed; the
    // documented chord default remains representable as ordinary DXF fit data.
    spline->m_scenario = 2;
    spline->m_splineFlags1 = 9;
    for (const std::int32_t knotParameter : {1, 2}) {
        spline->m_knotParam = knotParameter;
        if (writer.fileExport(output.string(), DRW::AC1027, binary, &parsed, false)
            || spline->m_knotParam != knotParameter)
            return fail("non-default DWG fit-spline knot parameterization was emitted or mutated");
    }
    spline->m_knotParam = 0;
    if (!writer.fileExport(output.string(), DRW::AC1027, binary, &parsed, false))
        return fail("chord-default writer retry");

    // Independently inspect the writer's emitted group codes.  dxfRW's
    // semantic round-trip alone would miss a writer/read pair sharing a bug.
    std::ifstream stream(output, std::ios::binary);
    if (!stream)
        return fail("output open");
    if (binary) {
        char sentinel[22] {};
        stream.read(sentinel, sizeof(sentinel));
        if (!stream || std::string(sentinel, sizeof(sentinel))
                != std::string("AutoCAD Binary DXF\r\n\032\0", 22))
            return fail("binary sentinel");
    }
    std::unique_ptr<dxfReader> tags;
    if (binary)
        tags = std::make_unique<dxfReaderBinary>(&stream);
    else
        tags = std::make_unique<dxfReaderAscii>(&stream);
    bool inSpline = false;
    bool foundSpline = false;
    int controlCountOccurrences = 0;
    int fitCountOccurrences = 0;
    int splineFlagOccurrences = 0;
    int controlCount = -1;
    int fitCount = -1;
    int emittedSplineFlags = -1;
    std::vector<DRW_Coord> emittedFits;
    DRW_Coord emittedStartTangent;
    DRW_Coord emittedEndTangent;
    std::array<bool, 6> tangentTagsSeen {{false, false, false, false, false, false}};
    int code = 0;
    while (tags->readRec(&code)) {
        if (code == 0 && tags->type == dxfReader::STRING) {
            const std::string name = tags->getString();
            inSpline = name == "SPLINE";
            if (inSpline) {
                if (foundSpline)
                    return fail("duplicate output SPLINE");
                foundSpline = true;
            }
            continue;
        }
        if (!inSpline)
            continue;
        switch (code) {
        case 70:
            ++splineFlagOccurrences;
            emittedSplineFlags = tags->getInt32();
            break;
        case 10: // No control-point array in the emitted fit-only SPLINE.
        case 40: // No knot array.
        case 41: // No control-point weights.
            return fail("unexpected control/knot/weight tag");
        case 73:
            ++controlCountOccurrences;
            controlCount = tags->getInt32();
            break;
        case 74:
            ++fitCountOccurrences;
            fitCount = tags->getInt32();
            break;
        case 11:
            emittedFits.emplace_back(tags->getDouble(), 0.0, 0.0);
            break;
        case 21:
            if (emittedFits.empty()) return fail("orphan fit Y tag");
            emittedFits.back().y = tags->getDouble();
            break;
        case 31:
            if (emittedFits.empty()) return fail("orphan fit Z tag");
            emittedFits.back().z = tags->getDouble();
            break;
        case 12:
            emittedStartTangent.x = tags->getDouble(); tangentTagsSeen[0] = true;
            break;
        case 22:
            emittedStartTangent.y = tags->getDouble(); tangentTagsSeen[1] = true;
            break;
        case 32:
            emittedStartTangent.z = tags->getDouble(); tangentTagsSeen[2] = true;
            break;
        case 13:
            emittedEndTangent.x = tags->getDouble(); tangentTagsSeen[3] = true;
            break;
        case 23:
            emittedEndTangent.y = tags->getDouble(); tangentTagsSeen[4] = true;
            break;
        case 33:
            emittedEndTangent.z = tags->getDouble(); tangentTagsSeen[5] = true;
            break;
        default:
            break;
        }
    }
    if (!foundSpline || splineFlagOccurrences != 1
        || emittedSplineFlags != splineFlags
        || controlCountOccurrences != 1 || controlCount != 0
        || fitCountOccurrences != 1
        || fitCount != static_cast<int>(expectedFits.size())
        || emittedFits.size() != expectedFits.size()
        || !std::all_of(tangentTagsSeen.cbegin(), tangentTagsSeen.cend(),
                        [](bool seen) { return seen; })
        || emittedStartTangent.x != expectedStartTangent.x
        || emittedStartTangent.y != expectedStartTangent.y
        || emittedStartTangent.z != expectedStartTangent.z
        || emittedEndTangent.x != expectedEndTangent.x
        || emittedEndTangent.y != expectedEndTangent.y
        || emittedEndTangent.z != expectedEndTangent.z)
        return fail("raw output counts");
    for (std::size_t i = 0; i != expectedFits.size(); ++i) {
        if (emittedFits[i].x != expectedFits[i].x
            || emittedFits[i].y != expectedFits[i].y
            || emittedFits[i].z != expectedFits[i].z)
            return fail("raw output fit tags");
    }

    dx_data outputParsed;
    dx_iface outputReader;
    if (!outputReader.fileImport(output.string(), &outputParsed, false)
        || outputParsed.mBlock->ent.size() != 2u)
        return fail("writer output parse / trailing LINE alignment");
    auto outputEntity = outputParsed.mBlock->ent.cbegin();
    const auto* outputSpline = dynamic_cast<const DRW_Spline*>(*outputEntity++);
    const auto* outputLine = dynamic_cast<const DRW_Line*>(*outputEntity);
    if (!outputSpline || !outputLine || outputSpline->flags != splineFlags
        || outputSpline->degree != 3
        || !outputSpline->controllist.empty() || !outputSpline->knotslist.empty()
        || !outputSpline->weightlist.empty()
        || outputSpline->fitlist.size() != expectedFits.size()
        || outputLine->basePoint.x != expectedLineStart.x
        || outputLine->basePoint.y != expectedLineStart.y
        || outputLine->basePoint.z != expectedLineStart.z
        || outputLine->secPoint.x != expectedLineEnd.x
        || outputLine->secPoint.y != expectedLineEnd.y
        || outputLine->secPoint.z != expectedLineEnd.z)
        return fail("writer output semantic shape");
    for (std::size_t i = 0; i != expectedFits.size(); ++i) {
        const auto& actual = outputSpline->fitlist[i];
        if (!actual || actual->x != expectedFits[i].x
            || actual->y != expectedFits[i].y || actual->z != expectedFits[i].z)
            return fail("writer output fit points");
    }
    cleanup();
    return true;
}

bool runDxfSplineHelixRoundTrip(bool binary,
                               const std::filesystem::path& directory,
                               bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory /
        ("libdxfrw-spline-helix-" + encoding + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    dx_data source;
    auto* controlSpline = new DRW_Spline();
    controlSpline->handle = 0xFC00u;
    controlSpline->degree = 2;
    controlSpline->flags = 4 | 8;
    controlSpline->normalVec = DRW_Coord(0.0, 0.0, 1.0);
    controlSpline->knotslist = {0.0, 0.0, 0.0, 0.5, 1.0, 1.0};
    controlSpline->weightlist = {1.0, 0.5, 2.0};
    controlSpline->tolknot = 0.125;
    controlSpline->tolcontrol = 0.25;
    controlSpline->tolfit = 0.5;
    controlSpline->tgStart = DRW_Coord(1.0, 2.0, 3.0);
    controlSpline->tgEnd = DRW_Coord(4.0, 5.0, 6.0);
    controlSpline->controllist = {
        std::make_shared<DRW_Coord>(1.0, 2.0, 3.0),
        std::make_shared<DRW_Coord>(4.0, 5.0, 6.0),
        std::make_shared<DRW_Coord>(7.0, 8.0, 9.0)};
    source.mBlock->ent.push_back(controlSpline);

    auto* fitSpline = new DRW_Spline();
    fitSpline->handle = 0xFC01u;
    fitSpline->degree = 3;
    fitSpline->tgStart = DRW_Coord(0.25, 0.5, 0.75);
    fitSpline->tgEnd = DRW_Coord(1.0, 1.25, 1.5);
    fitSpline->fitlist = {
        std::make_shared<DRW_Coord>(2.0, 3.0, 4.0),
        std::make_shared<DRW_Coord>(5.0, 6.0, 7.0),
        std::make_shared<DRW_Coord>(8.0, 9.0, 10.0),
        std::make_shared<DRW_Coord>(11.0, 12.0, 13.0)};
    source.mBlock->ent.push_back(fitSpline);

    auto* quarterCircle = new DRW_Spline();
    quarterCircle->handle = 0xFC03u;
    quarterCircle->degree = 2;
    quarterCircle->flags = 4 | 8;
    quarterCircle->knotslist = {0, 0, 0, 1, 1, 1};
    quarterCircle->weightlist = {1.0, std::sqrt(0.5), 1.0};
    quarterCircle->controllist = {
        std::make_shared<DRW_Coord>(1.0, 0.0, 0.0),
        std::make_shared<DRW_Coord>(1.0, 1.0, 0.0),
        std::make_shared<DRW_Coord>(0.0, 1.0, 0.0)};
    source.mBlock->ent.push_back(quarterCircle);

    auto* helix = new DRW_Helix();
    helix->handle = 0xFC02u;
    helix->degree = 2;
    helix->flags = 4;
    helix->knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    helix->weightlist = {1.0, 0.75, 1.5};
    helix->controllist = {
        std::make_shared<DRW_Coord>(14.0, 15.0, 16.0),
        std::make_shared<DRW_Coord>(17.0, 18.0, 19.0),
        std::make_shared<DRW_Coord>(20.0, 21.0, 22.0)};
    helix->m_majorVersion = 1;
    helix->m_maintVersion = 2;
    helix->axisBasePt = DRW_Coord(3.0, 4.0, 5.0);
    helix->startPt = DRW_Coord(6.0, 7.0, 8.0);
    helix->axisVector = DRW_Coord(0.0, 0.0, 1.0);
    helix->radius = 2.5;
    helix->turns = 3.25;
    helix->turnHeight = 4.5;
    helix->handedness = true;
    helix->constraintType = 2;
    source.mBlock->ent.push_back(helix);

    const std::array<std::uint32_t, 4> sourceHandles{{controlSpline->handle,
        fitSpline->handle, quarterCircle->handle, helix->handle}};
    dxf_identity_test::Exporter exporter;
    if (!exporter.fileExport(output.string(), DRW::AC1027, binary, &source,
                             false)) {
        std::cerr << "DXF spline/helix export failed (" << encoding << ")\n";
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }
    if (controlSpline->handle != sourceHandles[0] || fitSpline->handle != sourceHandles[1]
        || quarterCircle->handle != sourceHandles[2] || helix->handle != sourceHandles[3]) {
        std::cerr << "DXF spline/helix export replaced source identities\n";
        if (!keepOutput) std::filesystem::remove(output, ec);
        return false;
    }
    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(output.string(), &imported, false)) {
        std::cerr << "DXF spline/helix import failed (" << encoding << ")\n";
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }

    const DRW_Spline* importedControl = nullptr;
    const DRW_Spline* importedFit = nullptr;
    const DRW_Spline* importedQuarterCircle = nullptr;
    const DRW_Helix* importedHelix = nullptr;
    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity == nullptr)
            continue;
        if (entity->eType == DRW::SPLINE) {
            const auto* value = static_cast<const DRW_Spline*>(entity);
            if (value->handle == exporter.emittedHandle(sourceHandles[0]))
                importedControl = value;
            else if (value->handle == exporter.emittedHandle(sourceHandles[1]))
                importedFit = value;
            else if (value->handle == exporter.emittedHandle(sourceHandles[2]))
                importedQuarterCircle = value;
        } else if (entity->eType == DRW::HELIX
                   && entity->handle == exporter.emittedHandle(sourceHandles[3])) {
            importedHelix = static_cast<const DRW_Helix*>(entity);
        }
    }
    const auto sameCoord = [](const DRW_Coord& a, const DRW_Coord& b) {
        return a.x == b.x && a.y == b.y && a.z == b.z;
    };
    const auto samePoints = [&sameCoord](const auto& a, const auto& b) {
        if (a.size() != b.size())
            return false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (!a[i] || !b[i] || !sameCoord(*a[i], *b[i]))
                return false;
        }
        return true;
    };
    const bool controlMatches = importedControl != nullptr
        && importedControl->degree == controlSpline->degree
        && importedControl->flags == controlSpline->flags
        && sameCoord(importedControl->normalVec, controlSpline->normalVec)
        && importedControl->knotslist == controlSpline->knotslist
        && importedControl->weightlist == controlSpline->weightlist
        && samePoints(importedControl->controllist, controlSpline->controllist)
        && importedControl->fitlist.empty()
        && importedControl->tolknot == controlSpline->tolknot
        && importedControl->tolcontrol == controlSpline->tolcontrol
        && importedControl->tolfit == controlSpline->tolfit
        && sameCoord(importedControl->tgStart, controlSpline->tgStart)
        && sameCoord(importedControl->tgEnd, controlSpline->tgEnd);
    const bool fitMatches = importedFit != nullptr
        && importedFit->degree == fitSpline->degree
        && sameCoord(importedFit->normalVec, fitSpline->normalVec)
        && importedFit->knotslist.empty()
        && importedFit->weightlist.empty()
        && importedFit->controllist.empty()
        && samePoints(importedFit->fitlist, fitSpline->fitlist)
        && sameCoord(importedFit->tgStart, fitSpline->tgStart)
        && sameCoord(importedFit->tgEnd, fitSpline->tgEnd);
    const bool helixMatches = importedHelix != nullptr
        && importedHelix->m_majorVersion == helix->m_majorVersion
        && importedHelix->m_maintVersion == helix->m_maintVersion
        && importedHelix->degree == helix->degree
        && importedHelix->flags == helix->flags
        && importedHelix->knotslist == helix->knotslist
        && importedHelix->weightlist == helix->weightlist
        && samePoints(importedHelix->controllist, helix->controllist)
        && sameCoord(importedHelix->axisBasePt, helix->axisBasePt)
        && sameCoord(importedHelix->startPt, helix->startPt)
        && sameCoord(importedHelix->axisVector, helix->axisVector)
        && importedHelix->radius == helix->radius
        && importedHelix->turns == helix->turns
        && importedHelix->turnHeight == helix->turnHeight
        && importedHelix->handedness == helix->handedness
        && importedHelix->constraintType == helix->constraintType;
    bool quarterCircleMatches = importedQuarterCircle != nullptr
        && importedQuarterCircle->degree == 2
        && importedQuarterCircle->flags == (4 | 8)
        && importedQuarterCircle->knotslist == quarterCircle->knotslist
        && importedQuarterCircle->weightlist == quarterCircle->weightlist
        && samePoints(importedQuarterCircle->controllist,
                      quarterCircle->controllist);
    if (quarterCircleMatches) {
        // The quadratic Bernstein basis at .5 is (1/4,1/2,1/4).
        // This checks represented geometry without a library curve evaluator.
        const double denominator = 0.5
            + 0.5 * importedQuarterCircle->weightlist[1];
        const auto& points = importedQuarterCircle->controllist;
        const double x = (0.25 * points[0]->x
            + 0.5 * importedQuarterCircle->weightlist[1] * points[1]->x
            + 0.25 * points[2]->x) / denominator;
        const double y = (0.25 * points[0]->y
            + 0.5 * importedQuarterCircle->weightlist[1] * points[1]->y
            + 0.25 * points[2]->y) / denominator;
        quarterCircleMatches = std::abs(x - std::sqrt(0.5)) < 1e-12
            && std::abs(y - std::sqrt(0.5)) < 1e-12;
    }
    if (!keepOutput)
        std::filesystem::remove(output, ec);
    if (!controlMatches || !fitMatches || !helixMatches || !quarterCircleMatches)
        std::cerr << "DXF SPLINE/HELIX semantic mismatch (" << encoding
                  << "): control=" << controlMatches << ", fit=" << fitMatches
                  << ", helix=" << helixMatches
                  << ", quarter-circle=" << quarterCircleMatches << '\n';
    if (!fitMatches && importedFit != nullptr)
        std::cerr << "  fit spline: degree=" << importedFit->degree << "/"
                  << fitSpline->degree << " normal=(" << importedFit->normalVec.x
                  << "," << importedFit->normalVec.y << ","
                  << importedFit->normalVec.z << ") expected=("
                  << fitSpline->normalVec.x << "," << fitSpline->normalVec.y
                  << "," << fitSpline->normalVec.z << ") points="
                  << importedFit->fitlist.size() << "/" << fitSpline->fitlist.size()
                  << " tangents=(" << importedFit->tgStart.x << ","
                  << importedFit->tgStart.y << "," << importedFit->tgStart.z
                  << ";" << importedFit->tgEnd.x << "," << importedFit->tgEnd.y
                  << "," << importedFit->tgEnd.z << ") expected=("
                  << fitSpline->tgStart.x << "," << fitSpline->tgStart.y << ","
                  << fitSpline->tgStart.z << ";" << fitSpline->tgEnd.x << ","
                  << fitSpline->tgEnd.y << "," << fitSpline->tgEnd.z << ")\n";
    if (!controlMatches && importedControl != nullptr)
        std::cerr << "  control spline: flags=" << importedControl->flags
                  << "/" << controlSpline->flags
                  << " normal=(" << importedControl->normalVec.x << ","
                  << importedControl->normalVec.y << ","
                  << importedControl->normalVec.z << ") knots="
                  << importedControl->knotslist.size() << " weights="
                  << importedControl->weightlist.size() << " controls="
                  << importedControl->controllist.size() << " fit="
                  << importedControl->fitlist.size() << " tolerances=("
                  << importedControl->tolknot << ","
                  << importedControl->tolcontrol << ","
                  << importedControl->tolfit << ") tangents=("
                  << importedControl->tgStart.x << ","
                  << importedControl->tgStart.y << ","
                  << importedControl->tgStart.z << ";"
                  << importedControl->tgEnd.x << ","
                  << importedControl->tgEnd.y << ","
                  << importedControl->tgEnd.z << ")\n";
    if (!helixMatches && importedHelix != nullptr)
        std::cerr << "  helix: version="
                  << importedHelix->m_majorVersion << "/"
                  << helix->m_majorVersion << ","
                  << importedHelix->m_maintVersion << "/"
                  << helix->m_maintVersion << " degree="
                  << importedHelix->degree << "/" << helix->degree
                  << " flags=" << importedHelix->flags << "/"
                  << helix->flags << " knots="
                  << importedHelix->knotslist.size() << " weights="
                  << importedHelix->weightlist.size() << " controls="
                  << importedHelix->controllist.size() << " axisBase=("
                  << importedHelix->axisBasePt.x << ","
                  << importedHelix->axisBasePt.y << ","
                  << importedHelix->axisBasePt.z << ") radius="
                  << importedHelix->radius << "/" << helix->radius
                  << " turns=" << importedHelix->turns << "/"
                  << helix->turns << " height=" << importedHelix->turnHeight
                  << "/" << helix->turnHeight << " handed="
                  << importedHelix->handedness << "/" << helix->handedness
                  << " constraint="
                  << static_cast<int>(importedHelix->constraintType) << "/"
                  << static_cast<int>(helix->constraintType) << " points="
                  << samePoints(importedHelix->controllist, helix->controllist)
                  << " knotsSame="
                  << (importedHelix->knotslist == helix->knotslist)
                  << " weightsSame="
                  << (importedHelix->weightlist == helix->weightlist)
                  << " start=" << importedHelix->startPt.x << ","
                  << importedHelix->startPt.y << ","
                  << importedHelix->startPt.z << "/" << helix->startPt.x
                  << "," << helix->startPt.y << "," << helix->startPt.z
                  << " axis=" << importedHelix->axisVector.x << ","
                  << importedHelix->axisVector.y << ","
                  << importedHelix->axisVector.z << "/" << helix->axisVector.x
                  << "," << helix->axisVector.y << "," << helix->axisVector.z
                  << '\n';
    return controlMatches && fitMatches && helixMatches && quarterCircleMatches;
}

class DxfMeshCaptureIface final : public dx_iface {
public:
    void addMesh(const DRW_Mesh& data) override {
        mesh = data;
        seen = true;
    }

    DRW_Mesh mesh;
    bool seen = false;
};

bool runDxfPolyfaceCompletedPool(bool binary,
                                 const std::filesystem::path& directory,
                                 bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::array<DRW_Coord, 4> points {{
        {0, 0, 2}, {2, 0, 2}, {2, 1, 2}, {0, 1, 2}}};
    const std::array<std::array<int, 4>, 5> indices {{
        {{1, 2, -3, 0}}, {{1, -2, 3, -4}}, {{-2, 0, 0, 0}},
        {{1, -3, 0, 0}}, {{1, -2, 0, 99}}}};
    const auto writeLiteral = [&](const std::filesystem::path& path, int variant) {
        std::ofstream stream(path, std::ios::binary | std::ios::trunc);
        if (binary)
            stream.write("AutoCAD Binary DXF\r\n\032\0", 22);
        std::unique_ptr<dxfWriter> tags;
        if (binary) tags = std::make_unique<dxfWriterBinary>(&stream);
        else tags = std::make_unique<dxfWriterAscii>(&stream);
        tags->setVersion("AC1027", true);
        tags->writeString(0, "SECTION"); tags->writeString(2, "HEADER");
        tags->writeString(9, "$ACADVER"); tags->writeString(1, "AC1027");
        tags->writeString(0, "ENDSEC");
        tags->writeString(0, "SECTION"); tags->writeString(2, "TABLES");
        tags->writeString(0, "TABLE"); tags->writeString(2, "LAYER");
        tags->writeString(5, "C0"); tags->writeString(100, "AcDbSymbolTable");
        tags->writeInt16(70, 1);
        tags->writeString(0, "LAYER"); tags->writeString(5, "C1");
        tags->writeString(330, "C0"); tags->writeString(100, "AcDbSymbolTableRecord");
        tags->writeString(100, "AcDbLayerTableRecord");
        tags->writeString(2, "FACE_LAYER"); tags->writeInt16(70, 0);
        tags->writeInt16(62, 7); tags->writeString(6, "CONTINUOUS");
        tags->writeString(0, "ENDTAB"); tags->writeString(0, "ENDSEC");
        tags->writeString(0, "SECTION"); tags->writeString(2, "ENTITIES");
        tags->writeString(0, "POLYLINE"); tags->writeString(5, "A0");
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "0");
        tags->writeString(100, "AcDbPolyFaceMesh");
        tags->writeDouble(10, 0); tags->writeDouble(20, 0); tags->writeDouble(30, 5);
        tags->writeInt16(70, 64);
        // Header counts are advisory for PFACE: neither zero nor stale 99
        // may replace the actual coordinate pool used to resolve indices.
        tags->writeInt16(71, variant == 1 ? 99 : 0);
        tags->writeInt16(72, variant == 1 ? 99 : 0);
        const auto vertex = [&](std::size_t i) {
            tags->writeString(0, "VERTEX");
            tags->writeString(5, std::to_string(200 + i));
            tags->writeString(330, "A0"); tags->writeString(100, "AcDbEntity");
            tags->writeString(8, "0"); tags->writeString(100, "AcDbVertex");
            tags->writeString(100, "AcDbPolyFaceMeshVertex");
            tags->writeDouble(10, points[i].x); tags->writeDouble(20, points[i].y);
            tags->writeDouble(30, points[i].z); tags->writeInt16(70, 192);
        };
        const auto face = [&](std::size_t i) {
            tags->writeString(0, "VERTEX");
            tags->writeString(5, std::to_string(300 + i));
            tags->writeString(330, "A0"); tags->writeString(100, "AcDbEntity");
            tags->writeString(8, "FACE_LAYER"); tags->writeInt16(62, static_cast<int>(i) + 2);
            tags->writeString(100, "AcDbFaceRecord");
            tags->writeDouble(10, 0); tags->writeDouble(20, 0); tags->writeDouble(30, 0);
            tags->writeInt16(70, 128);
            for (std::size_t j = 0; j != 4u; ++j) {
                int value = indices[i][j];
                if (i == 1u && j == 2u && variant >= 3 && variant <= 5)
                    value = variant == 3 ? 99 : variant == 4 ? -99
                        : std::numeric_limits<std::int16_t>::min();
                // Include explicit zero and inactive tail 99 to exercise the
                // normative first-zero rule, not a peer's filter-all-zeros rule.
                tags->writeInt16(static_cast<int>(71 + j), value);
            }
        };
        if (variant == 0) {
            vertex(0); vertex(1); vertex(2); face(0); vertex(3); face(1);
        } else if (variant == 1) {
            for (std::size_t i = 0; i != 4u; ++i) vertex(i);
            face(0); face(1);
        } else {
            // Resolvable forward faces are an explicit robustness control,
            // not a claim that every CAD producer accepts this ordering.
            face(0); face(1);
            for (std::size_t i = 0; i != 4u; ++i) vertex(i);
        }
        face(2); face(3); face(4);
        tags->writeString(0, "SEQEND"); tags->writeString(5, "A1");
        tags->writeString(330, "A0"); tags->writeString(100, "AcDbEntity");
        tags->writeString(8, "0");
        tags->writeString(0, "LINE"); tags->writeString(5, "B0");
        tags->writeString(100, "AcDbEntity"); tags->writeString(8, "NEXT_SENTINEL");
        tags->writeString(100, "AcDbLine");
        tags->writeDouble(10, 40); tags->writeDouble(20, 41); tags->writeDouble(30, 42);
        tags->writeDouble(11, 50); tags->writeDouble(21, 51); tags->writeDouble(31, 52);
        tags->writeString(0, "ENDSEC"); tags->writeString(0, "EOF");
        return !tags->hasWriteError() && stream.good();
    };
    const auto geometryMatches = [&](const DRW_Polyline& polyline, bool canonical) {
        std::size_t coordinate = 0, face = 0;
        bool facesStarted = false;
        for (const auto& value : polyline.vertlist) {
            if (!value) return false;
            const bool coordinateRecord = (value->flags & 192) == 192
                || value->dwgSubtype() == DRW_Vertex::DwgSubtype::Polyface;
            if (coordinateRecord) {
                if (coordinate == 4u || (canonical && facesStarted)) return false;
                if (canonical && value->flags != 192) return false;
                const auto& expected = points[coordinate++];
                if (value->basePoint.x != expected.x || value->basePoint.y != expected.y
                    || value->basePoint.z != expected.z) return false;
            } else {
                facesStarted = true;
                if ((value->flags != 128
                     && value->dwgSubtype() != DRW_Vertex::DwgSubtype::PolyfaceFace)
                    || (canonical && value->flags != 128) || face == 5u
                    || value->layer != "FACE_LAYER" || value->color != static_cast<int>(face) + 2)
                    return false;
                const std::array<int, 4> actual {{value->vindex1, value->vindex2,
                                                value->vindex3, value->vindex4}};
                auto expected = indices[face];
                if (canonical && face == 4u) expected[3] = 0;
                if (actual != expected) return false;
                ++face;
            }
        }
        // Distinct nonzero WCS z coordinates must not inherit the dummy
        // parent elevation. Triangle/quad order has positive-Z winding.
        const double ax = points[1].x - points[0].x;
        const double ay = points[1].y - points[0].y;
        const double bx = points[2].x - points[0].x;
        const double by = points[2].y - points[0].y;
        return coordinate == 4u && face == 5u && ax * by - ay * bx == 2.0;
    };
    const auto followingLineMatches = [](const dx_data& data) {
        if (data.mBlock->ent.size() != 2u) return false;
        auto lineIt = data.mBlock->ent.begin();
        ++lineIt;
        const auto* line = dynamic_cast<const DRW_Line*>(*lineIt);
        return line && line->basePoint.x == 40.0 && line->basePoint.y == 41.0
            && line->basePoint.z == 42.0 && line->secPoint.x == 50.0
            && line->secPoint.y == 51.0 && line->secPoint.z == 52.0;
    };
    bool valid = true;
    std::error_code ec;
    for (int variant = 0; variant != 7; ++variant) {
        const auto input = directory / ("libdxfrw-polyface-pool-input-" + encoding
            + "-" + std::to_string(variant) + ".dxf");
        dx_data imported;
        dx_iface importer;
        const bool read = writeLiteral(input, variant)
            && importer.fileImport(input.string(), &imported, false);
        const bool negative = variant >= 3 && variant <= 5;
        bool matches = negative ? !read && imported.mBlock->ent.empty()
            : read && imported.mBlock->ent.size() == 2u;
        if (matches && !negative) {
            const auto* polyline = dynamic_cast<const DRW_Polyline*>(imported.mBlock->ent.front());
            matches = polyline && polyline->flags == 64
                && polyline->vertexcount == (variant == 1 ? 99 : 0)
                && polyline->facecount == (variant == 1 ? 99 : 0)
                && geometryMatches(*polyline, false)
                && followingLineMatches(imported);
        }
        if (!matches)
            std::cerr << "PFACE completed-pool input variant " << variant << " failed ("
                      << encoding << ") read=" << read << '\n';
        valid = matches && valid;
        if (read && !negative) {
            auto* polyline = static_cast<DRW_Polyline*>(imported.mBlock->ent.front());
            // DWG's typed PFACE records can carry no DXF flags. Export must
            // supply the wire role bits without mutating the source model.
            if (variant == 6) {
                for (auto& vertex : polyline->vertlist) {
                    vertex->setDwgSubtype((vertex->flags & 64) != 0
                        ? DRW_Vertex::DwgSubtype::Polyface
                        : DRW_Vertex::DwgSubtype::PolyfaceFace);
                    vertex->flags = 0;
                }
            }
            std::vector<std::pair<const DRW_Vertex*, int>> originalOrder;
            for (const auto& vertex : polyline->vertlist)
                originalOrder.emplace_back(vertex.get(), vertex->flags);
            const auto output = directory / ("libdxfrw-polyface-pool-output-" + encoding
                + "-" + std::to_string(variant) + ".dxf");
            dx_iface exporter;
            const bool written = exporter.fileExport(output.string(), DRW::AC1027,
                                                     binary, &imported, false);
            std::ifstream rawOutput(output, std::ios::binary);
            const std::string rawBytes((std::istreambuf_iterator<char>(rawOutput)), {});
            const std::string parentMarker = binary
                ? std::string("AcDbPolyFaceMesh\0", 17) : "AcDbPolyFaceMesh";
            const std::size_t parentMarkerOffset = rawBytes.find(parentMarker);
            bool correctSubclass = parentMarkerOffset != std::string::npos;
            if (correctSubclass && !binary) {
                const std::size_t lineEnd = parentMarkerOffset + parentMarker.size();
                correctSubclass = lineEnd < rawBytes.size()
                    && (rawBytes[lineEnd] == '\n'
                        || (rawBytes[lineEnd] == '\r'
                            && lineEnd + 1u < rawBytes.size()
                            && rawBytes[lineEnd + 1u] == '\n'));
            }
            dx_data reopened;
            dx_iface reimporter;
            const bool reopenedOk = written && correctSubclass
                && reimporter.fileImport(output.string(), &reopened, false);
            const std::size_t reopenedEntityCount = reopened.mBlock->ent.size();
            const auto* decoded = reopenedOk && reopenedEntityCount == 2u
                ? dynamic_cast<const DRW_Polyline*>(reopened.mBlock->ent.front())
                : nullptr;
            const bool reopenedGeometryMatches = decoded != nullptr
                && geometryMatches(*decoded, true);
            const bool reopenedLineMatches = reopenedOk
                && followingLineMatches(reopened);
            bool canonical = reopenedOk && reopenedEntityCount == 2u
                && reopenedGeometryMatches && reopenedLineMatches;
            bool callerStatePreserved = true;
            for (std::size_t i = 0; i != originalOrder.size(); ++i)
                callerStatePreserved = callerStatePreserved
                    && originalOrder[i].first == polyline->vertlist[i].get()
                    && originalOrder[i].second == polyline->vertlist[i]->flags;
            callerStatePreserved = callerStatePreserved
                && geometryMatches(*polyline, false);
            canonical = canonical && callerStatePreserved;
            if (!canonical) {
                std::cerr << "PFACE canonical output/caller preservation failed ("
                          << encoding << ", variant " << variant << "): write="
                          << written << " subclass=" << correctSubclass
                          << " read=" << reopenedOk << " entities="
                          << reopenedEntityCount << " geometry="
                          << reopenedGeometryMatches << " followingLine="
                          << reopenedLineMatches << " callerPreserved="
                          << callerStatePreserved;
                if (!reopenedOk && reopened.dxfReadOutcome.diagnosticAvailable) {
                    const auto& diagnostic = reopened.dxfReadOutcome.diagnostic;
                    std::cerr << " error="
                              << static_cast<int>(reopened.dxfReadOutcome.error)
                              << " diagnostic=" << diagnostic.code
                              << " phase=" << static_cast<int>(diagnostic.phase)
                              << " message=" << diagnostic.message;
                }
                std::cerr << '\n';
            }
            valid = canonical && valid;
            // Invalid output must not replace an existing destination.
            for (int corruption = 0; corruption != 3; ++corruption) {
                dx_data invalid;
                auto* bad = new DRW_Polyline(*polyline);
                for (auto& vertex : bad->vertlist) {
                    if (vertex->flags == 128
                        || vertex->dwgSubtype() == DRW_Vertex::DwgSubtype::PolyfaceFace) {
                        vertex->vindex1 = corruption == 0 ? 99 : corruption == 1 ? -99
                            : std::numeric_limits<std::int16_t>::min();
                        break;
                    }
                }
                invalid.mBlock->ent.push_back(bad);
                const auto destination = directory / ("libdxfrw-polyface-pool-rejected-"
                    + encoding + ".dxf");
                const std::string sentinel = "POLYFACE prior destination\n";
                { std::ofstream stream(destination, std::ios::binary | std::ios::trunc);
                  stream << sentinel; }
                dx_iface invalidExporter;
                const bool rejected = !invalidExporter.fileExport(destination.string(),
                    DRW::AC1027, binary, &invalid, false);
                std::ifstream saved(destination, std::ios::binary);
                const std::string bytes((std::istreambuf_iterator<char>(saved)), {});
                valid = rejected && bytes == sentinel && valid;
                if (!rejected || bytes != sentinel)
                    std::cerr << "PFACE dangling model index was not rejected transactionally\n";
                saved.close();
                std::filesystem::remove(destination, ec);
            }
            if (!keepOutput) std::filesystem::remove(output, ec);
        }
        if (!keepOutput || negative) std::filesystem::remove(input, ec);
    }
    // Small bounded in-memory boundary check: signed int16 minimum denotes
    // coordinate32768, not an overflow or a negative array offset. This is a
    // validator control only, not a 32768-record file/consumer qualification.
    struct PolyfacePoolProbe : DRW_Polyline {
        bool validPool() const { return validateVertexTypesDxf(); }
    } pool;
    pool.flags = 64;
    auto coordinate = std::make_shared<DRW_Vertex>();
    coordinate->flags = 192;
    auto face = std::make_shared<DRW_Vertex>();
    face->flags = 128;
    face->vindex1 = std::numeric_limits<std::int16_t>::min();
    pool.vertlist.assign(32767u, coordinate);
    pool.vertlist.push_back(face);
    valid = !pool.validPool() && valid;
    pool.vertlist.push_back(coordinate);
    valid = pool.validPool() && valid;
    return valid;
}

bool runDxfPolygonMeshModes(bool binary, const std::filesystem::path& directory,
                            bool keepOutput) {
    struct Mode {
        const char* name;
        int flags;
        int count;
        int smooth;
        const char* marker;
    };
    const std::array<Mode, 10> modes {{
        {"open", 16, 6, 0, "AcDbPolygonMesh"},
        {"closed-m", 17, 6, 0, "AcDbPolygonMesh"},
        {"closed-n", 48, 6, 0, "AcDbPolygonMesh"},
        {"closed-both", 49, 6, 0, "AcDbPolygonMesh"},
        {"incomplete", 16, 5, 0, "AcDbPolygonMesh"},
        {"surface-density", 16, 6, 6, "AcDbPolygonMesh"},
        {"2d", 0, 6, 0, "AcDb2dPolyline"},
        {"3d", 8, 6, 0, "AcDb3dPolyline"},
        {"conflicting-3d", 8 | 16, 6, 0, "AcDb3dPolyline"},
        {"polyface-precedence", 64 | 16 | 8, 6, 0, "AcDbPolyFaceMesh"}
    }};
    const std::array<DRW_Coord, 6> points {{
        {0, 0, 1}, {0, 2, 3}, {4, 0, 5},
        {4, 2, 7}, {9, 0, 11}, {9, 2, 13}
    }};
    const auto rawMatches = [binary](const std::filesystem::path& path,
                                     const DRW_Polyline& expected,
                                     const char* marker) {
        std::ifstream stream(path, std::ios::binary);
        std::unique_ptr<dxfReader> tags;
        if (binary) {
            stream.seekg(22);
            tags = std::make_unique<dxfReaderBinary>(&stream);
        } else {
            tags = std::make_unique<dxfReaderAscii>(&stream);
        }
        std::string record;
        std::string parentHandle;
        std::vector<std::string> parentMarkers;
        std::vector<std::string> vertexMarkers;
        std::vector<std::string> vertexOwners;
        std::vector<int> vertexFlags;
        std::vector<DRW_Coord> rawPoints;
        std::string seqEndOwner;
        bool valid = true;
        int parentFlags = -1, m = 0, n = 0, sm = 0, sn = 0, type = 0;
        bool seqEnd = false;
        int code = 0;
        while (tags->readRec(&code)) {
            if (code == 0) {
                record = tags->getString();
                if (record == "VERTEX") {
                    rawPoints.emplace_back();
                    vertexOwners.emplace_back();
                    vertexFlags.push_back(0);
                }
                if (record == "SEQEND") seqEnd = true;
            } else if (record == "POLYLINE") {
                if (code == 5) parentHandle = tags->getString();
                if (code == 100) parentMarkers.push_back(tags->getString());
                if (code == 70) parentFlags = tags->getInt32();
                if (code == 71) m = tags->getInt32();
                if (code == 72) n = tags->getInt32();
                if (code == 73) sm = tags->getInt32();
                if (code == 74) sn = tags->getInt32();
                if (code == 75) type = tags->getInt32();
                if (code == 210 || code == 220 || code == 230) valid = false;
            } else if (record == "VERTEX") {
                if (code == 100 && tags->getString() != "AcDbEntity"
                    && tags->getString() != "AcDbVertex")
                    vertexMarkers.push_back(tags->getString());
                if (code == 330) vertexOwners.back() = tags->getString();
                if (code == 70) vertexFlags.back() = tags->getInt32();
                if (code == 10) rawPoints.back().x = tags->getDouble();
                if (code == 20) rawPoints.back().y = tags->getDouble();
                if (code == 30) rawPoints.back().z = tags->getDouble();
            } else if (record == "SEQEND" && code == 330) {
                seqEndOwner = tags->getString();
            }
        }
        const bool hasGridCounts = (expected.flags & (16 | 32 | 64)) != 0;
        valid = valid && seqEnd && !parentHandle.empty() && seqEndOwner == parentHandle
            && parentMarkers == std::vector<std::string>{"AcDbEntity", marker}
            && parentFlags == expected.flags
            && m == (hasGridCounts ? expected.vertexcount : 0)
            && n == (hasGridCounts ? expected.facecount : 0)
            && sm == expected.smoothM && sn == expected.smoothN
            && type == expected.curvetype
            && rawPoints.size() == expected.vertlist.size()
            && vertexMarkers.size() == expected.vertlist.size();
        for (std::size_t i = 0; valid && i != rawPoints.size(); ++i) {
            const auto& vertex = *expected.vertlist[i];
            const bool face = (expected.flags & 64) != 0;
            const char* vertexMarker = face ? "AcDbPolyFaceMeshVertex"
                : (expected.flags & 16) != 0 ? "AcDbPolygonMeshVertex"
                : (expected.flags & 8) != 0 ? "AcDb3dPolylineVertex" : "AcDb2dVertex";
            valid = vertexMarkers[i] == vertexMarker && vertexOwners[i] == parentHandle
                && vertexFlags[i] == vertex.flags
                && rawPoints[i].x == vertex.basePoint.x
                && rawPoints[i].y == vertex.basePoint.y
                && rawPoints[i].z == vertex.basePoint.z;
        }
        if (!valid)
            std::cerr << "raw POLYLINE fields: record=" << record << " code=" << code
                      << " parent=" << parentHandle << " flags=" << parentFlags
                      << " points=" << rawPoints.size() << " markers=" << parentMarkers.size()
                      << " vertex-markers=" << vertexMarkers.size() << " seqend=" << seqEnd
                      << " grid=" << m << "," << n << " smooth=" << sm << "," << sn
                      << " type=" << type << '\n';
        return valid;
    };
    bool valid = true;
    const std::string encoding = binary ? "binary" : "ascii";
    std::error_code ec;
    for (const auto& mode : modes) {
        dx_data source;
        auto* polyline = new DRW_Polyline();
        polyline->flags = mode.flags;
        polyline->vertexcount = mode.smooth ? 2 : 3;
        polyline->facecount = 2;
        polyline->smoothM = mode.smooth ? 3 : 0;
        polyline->smoothN = mode.smooth ? 2 : 0;
        polyline->curvetype = mode.smooth;
        // WCS polyline topologies have no extrusion field in DWG. Use the
        // public default instead of asking the DXF writer to discard a value.
        polyline->extPoint = DRW_Coord(0, 0, 1);
        for (int i = 0; i != mode.count; ++i) {
            DRW_Vertex vertex(points[i].x, points[i].y,
                              mode.flags == 0 ? 0 : points[i].z, 0);
            vertex.flags = (mode.flags & 64) != 0 ? 192
                : (mode.flags & 16) != 0 ? 64 : (mode.flags & 8) != 0 ? 32 : 0;
            polyline->addVertex(vertex);
        }
        source.mBlock->ent.push_back(polyline);
        const DRW_Polyline original = *polyline;
        std::vector<const DRW_Vertex*> originalOrder;
        std::vector<int> originalVertexFlags;
        for (const auto& vertex : polyline->vertlist) {
            originalOrder.push_back(vertex.get());
            originalVertexFlags.push_back(vertex->flags);
        }
        const auto input = directory / ("libdxfrw-polygon-mesh-" + encoding
                                       + "-" + mode.name + "-first.dxf");
        const auto output = directory / ("libdxfrw-polygon-mesh-" + encoding
                                        + "-" + mode.name + "-second.dxf");
        dx_iface exporter;
        const int topology = mode.flags & (8 | 16 | 64);
        if ((topology & (topology - 1)) != 0) {
            const std::string sentinel = "preserve conflicting polyline\n";
            { std::ofstream file(input, std::ios::binary); file << sentinel; }
            const bool refused = !exporter.fileExport(
                input.string(), DRW::AC1027, binary, &source, false);
            std::string after;
            {
                std::ifstream file(input, std::ios::binary);
                after.assign(std::istreambuf_iterator<char>(file), {});
            }
            bool repaired = refused && after == sentinel
                && polyline->flags == mode.flags;
            polyline->flags = (mode.flags & 64) != 0 ? 64 : 8;
            for (const auto& vertex : polyline->vertlist)
                vertex->flags = polyline->flags == 64 ? 192 : 32;
            const DRW_Polyline corrected = *polyline;
            repaired = repaired && exporter.fileExport(
                input.string(), DRW::AC1027, binary, &source, false)
                && rawMatches(input, corrected,
                    polyline->flags == 64 ? "AcDbPolyFaceMesh" : "AcDb3dPolyline");
            if (!repaired)
                std::cerr << "POLYLINE topology refusal/retry failed: "
                          << mode.name << " (" << encoding << ")\n";
            valid = repaired && valid;
            if (!keepOutput) std::filesystem::remove(input, ec);
            continue;
        }
        dx_data reopened;
        dx_iface importer;
        bool matches = exporter.fileExport(input.string(), DRW::AC1027, binary,
                                            &source, false)
            && rawMatches(input, original, mode.marker)
            && importer.fileImport(input.string(), &reopened, false)
            && reopened.mBlock->ent.size() == 1u;
        if (matches) {
            const auto* decoded = dynamic_cast<DRW_Polyline*>(reopened.mBlock->ent.front());
            matches = decoded && decoded->flags == original.flags
                && decoded->vertlist.size() == original.vertlist.size();
            dx_iface repeat;
            matches = repeat.fileExport(output.string(), DRW::AC1027, binary,
                                         &reopened, false)
                && rawMatches(output, original, mode.marker) && matches;
        }
        // Existing writer handle assignment is allowed; caller geometry,
        // flags, vertex order and the unused WCS normal are not modified.
        matches = matches && polyline->flags == original.flags
            && polyline->vertexcount == original.vertexcount
            && polyline->facecount == original.facecount
            && polyline->smoothM == original.smoothM && polyline->smoothN == original.smoothN
            && polyline->curvetype == original.curvetype
            && polyline->extPoint.x == original.extPoint.x
            && polyline->extPoint.y == original.extPoint.y
            && polyline->extPoint.z == original.extPoint.z;
        for (std::size_t i = 0; i != original.vertlist.size(); ++i)
            matches = matches && polyline->vertlist[i].get() == originalOrder[i]
                && polyline->vertlist[i]->flags == originalVertexFlags[i]
                && polyline->vertlist[i]->basePoint.x == points[i].x
                && polyline->vertlist[i]->basePoint.y == points[i].y
                && polyline->vertlist[i]->basePoint.z == (mode.flags == 0 ? 0 : points[i].z);
        if (!matches)
            std::cerr << "POLYLINE parent/grid mode failed: " << mode.name
                      << " (" << encoding << ")\n";
        valid = matches && valid;
        if (!keepOutput) {
            std::filesystem::remove(input, ec);
            std::filesystem::remove(output, ec);
        }
    }
    return valid;
}

bool runDxfTopologyRoundTrip(bool binary, const std::filesystem::path& directory,
                             bool keepOutput) {
    const std::string encoding = binary ? "binary" : "ascii";
    const std::filesystem::path output = directory /
        ("libdxfrw-dxf-topology-" + encoding + ".dxf");
    std::error_code ec;
    std::filesystem::remove(output, ec);

    dx_data source;
    auto* face = new DRW_3Dface();
    face->handle = 0xFA01u;
    face->basePoint = DRW_Coord(0.0, 0.0, 0.0);
    face->secPoint = DRW_Coord(2.0, 0.0, 0.0);
    face->thirdPoint = DRW_Coord(2.0, 1.0, 0.0);
    face->fourPoint = DRW_Coord(0.0, 1.0, 0.0);
    face->invisibleflag = DRW_3Dface::FirstEdge | DRW_3Dface::ThirdEdge;
    source.mBlock->ent.push_back(face);

    auto* solid = new DRW_Solid();
    solid->handle = 0xFA06u;
    solid->basePoint = DRW_Coord(22.0, 23.0, 24.0);
    solid->secPoint = DRW_Coord(25.0, 26.0, 27.0);
    solid->thirdPoint = DRW_Coord(28.0, 29.0, 30.0);
    solid->fourPoint = DRW_Coord(31.0, 32.0, 33.0);
    source.mBlock->ent.push_back(solid);

    auto* trace = new DRW_Trace();
    trace->handle = 0xFA07u;
    trace->basePoint = DRW_Coord(34.0, 35.0, 36.0);
    trace->secPoint = DRW_Coord(37.0, 38.0, 39.0);
    trace->thirdPoint = DRW_Coord(40.0, 41.0, 42.0);
    trace->fourPoint = DRW_Coord(43.0, 44.0, 45.0);
    trace->thickness = 2.5;
    trace->extPoint = DRW_Coord(0.0, 0.0, -1.0);
    source.mBlock->ent.push_back(trace);

    auto* poly3d = new DRW_Polyline();
    poly3d->handle = 0xFA02u;
    poly3d->flags = 8;
    poly3d->vertexcount = 3;
    // DWG 3D polylines have no extrusion field; the reader exposes the
    // public WCS default for the output model.
    poly3d->extPoint = DRW_Coord(0.0, 0.0, 1.0);
    poly3d->addVertex(DRW_Vertex(13.0, 14.0, 15.0, 0.0));
    poly3d->addVertex(DRW_Vertex(16.0, 17.0, 18.0, 0.0));
    poly3d->addVertex(DRW_Vertex(19.0, 20.0, 21.0, 0.0));
    for (const auto& vertex : poly3d->vertlist)
        vertex->flags = 32;
    source.mBlock->ent.push_back(poly3d);

    auto* polyface = new DRW_Polyline();
    polyface->handle = 0xFA03u;
    polyface->flags = 64;
    polyface->vertexcount = 4;
    polyface->facecount = 1;
    polyface->extPoint = DRW_Coord(0.0, 0.0, 1.0);
    const std::array<DRW_Coord, 4> polyfacePoints{{
        DRW_Coord(0.0, 0.0, 0.0), DRW_Coord(1.0, 0.0, 0.0),
        DRW_Coord(1.0, 1.0, 0.0), DRW_Coord(0.0, 1.0, 0.0)}};
    for (const DRW_Coord& point : polyfacePoints) {
        DRW_Vertex vertex(point.x, point.y, point.z, 0.0);
        vertex.flags = 192;
        polyface->addVertex(vertex);
    }
    DRW_Vertex polyfaceFace;
    // DWG PFACE face records carry indices but no flags field. The writer
    // must recover the DXF face-record marker from this typed subtype.
    polyfaceFace.setDwgSubtype(DRW_Vertex::DwgSubtype::PolyfaceFace);
    polyfaceFace.vindex1 = 1;
    polyfaceFace.vindex2 = -2;
    polyfaceFace.vindex3 = 3;
    polyfaceFace.vindex4 = -4;
    polyface->addVertex(polyfaceFace);
    source.mBlock->ent.push_back(polyface);

    auto* polygonMesh = new DRW_Polyline();
    polygonMesh->handle = 0xFA0Au;
    polygonMesh->flags = 16;
    polygonMesh->vertexcount = 2;
    polygonMesh->facecount = 2;
    polygonMesh->extPoint = DRW_Coord(0.0, 0.0, 1.0);
    const std::array<DRW_Coord, 4> polygonMeshPoints{{
        DRW_Coord(0.0, 0.0, 0.0), DRW_Coord(2.0, 0.0, 0.0),
        DRW_Coord(2.0, 2.0, 4.0), DRW_Coord(0.0, 2.0, 0.0)}};
    for (const DRW_Coord& point : polygonMeshPoints) {
        DRW_Vertex vertex(point.x, point.y, point.z, 0.0);
        vertex.flags = 64;
        polygonMesh->addVertex(vertex);
    }
    source.mBlock->ent.push_back(polygonMesh);

    auto* ocsClassicPolyline = new DRW_Polyline();
    ocsClassicPolyline->handle = 0xFA0Bu;
    ocsClassicPolyline->flags = 1;
    ocsClassicPolyline->basePoint.z = 5.0;
    ocsClassicPolyline->extPoint = DRW_Coord(0.0, 0.6, 0.8);
    ocsClassicPolyline->addVertex(DRW_Vertex(2.0, 3.0, 0.0, 0.0));
    ocsClassicPolyline->addVertex(DRW_Vertex(4.0, 5.0, 0.0, 0.0));
    source.mBlock->ent.push_back(ocsClassicPolyline);

    auto* ocsPolyline = new DRW_LWPolyline();
    ocsPolyline->handle = 0xFA04u;
    ocsPolyline->elevation = 5.0;
    ocsPolyline->extPoint = DRW_Coord(0.0, 1.0, 0.0);
    ocsPolyline->addVertex(DRW_Vertex2D(2.0, 3.0, 0.25));
    ocsPolyline->addVertex(DRW_Vertex2D(4.0, 5.0, 0.0));
    source.mBlock->ent.push_back(ocsPolyline);

    auto* mesh = new DRW_Mesh();
    mesh->handle = 0xFA05u;
    mesh->version = 2;
    mesh->blendCrease = true;
    mesh->subdivisionLevel = 2;
    mesh->vertices = {
        DRW_Coord(0.0, 0.0, 0.0), DRW_Coord(2.0, 0.0, 0.0),
        DRW_Coord(2.0, 2.0, 1.0), DRW_Coord(0.0, 2.0, 0.0)};
    mesh->faces = {{0, 1, 2, 3}};
    mesh->edges = {{0, 1}, {1, 2}};
    mesh->creases = {0.25, 0.75};
    source.mBlock->ent.push_back(mesh);

    auto* hatch = new DRW_Hatch();
    hatch->handle = 0xFA08u;
    hatch->name = "SOLID";
    auto hatchLoop = std::make_shared<DRW_HatchLoop>(0);
    auto hatchArc = std::make_shared<DRW_Arc>();
    hatchArc->basePoint = DRW_Coord(1.0, 2.0, 0.0);
    hatchArc->radious = 3.0;
    hatchArc->staangle = 0.25;
    hatchArc->endangle = 1.5;
    hatchArc->isccw = 0;
    auto hatchEllipse = std::make_shared<DRW_Ellipse>();
    hatchEllipse->basePoint = DRW_Coord(4.0, 5.0, 0.0);
    hatchEllipse->secPoint = DRW_Coord(7.0, 9.0, 0.0);
    hatchEllipse->ratio = 0.5;
    hatchEllipse->staparam = 0.25;
    hatchEllipse->endparam = 1.5;
    hatchEllipse->isccw = 0;
    hatchLoop->objlist.push_back(hatchArc);
    hatchLoop->objlist.push_back(hatchEllipse);
    hatchLoop->update();
    hatch->appendLoop(hatchLoop);
    source.mBlock->ent.push_back(hatch);

    auto* mpolygon = new DRW_MPolygon();
    mpolygon->handle = 0xFA09u;
    mpolygon->name = "SOLID";
    mpolygon->solid = 1;
    mpolygon->annotatedBoundary = 1;
    mpolygon->xDirX = 0.25;
    mpolygon->xDirY = -0.5;
    auto mpolygonLoop = std::make_shared<DRW_HatchLoop>(2);
    auto mpolygonBoundary = std::make_shared<DRW_LWPolyline>();
    mpolygonBoundary->flags = 1;
    mpolygonBoundary->addVertex(DRW_Vertex2D(1.0, 2.0, 0.0));
    mpolygonBoundary->addVertex(DRW_Vertex2D(4.0, 2.0, 0.0));
    mpolygonBoundary->addVertex(DRW_Vertex2D(3.0, 5.0, 0.0));
    mpolygonLoop->objlist.push_back(mpolygonBoundary);
    mpolygonLoop->update();
    mpolygon->appendLoop(mpolygonLoop);
    source.mBlock->ent.push_back(mpolygon);

    dx_iface exporter;
    if (!exporter.fileExport(output.string(), DRW::AC1027, binary, &source,
                             false)) {
        std::cerr << "DXF topology export failed (" << encoding << "): "
                  << output << '\n';
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }

    dx_data imported;
    DxfMeshCaptureIface importer;
    if (!importer.fileImport(output.string(), &imported, false)) {
        std::cerr << "DXF topology import failed (" << encoding << "): "
                  << output << '\n';
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }
    const DRW_3Dface* decodedFace = nullptr;
    const DRW_Solid* decodedSolid = nullptr;
    const DRW_Trace* decodedTrace = nullptr;
    const DRW_Polyline* decodedPoly3d = nullptr;
    const DRW_Polyline* decodedPolyface = nullptr;
    const DRW_Polyline* decodedPolygonMesh = nullptr;
    const DRW_Polyline* decodedOcsClassicPolyline = nullptr;
    const DRW_LWPolyline* decodedOcsPolyline = nullptr;
    const DRW_Hatch* decodedHatch = nullptr;
    const DRW_MPolygon* decodedMPolygon = nullptr;
    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity == nullptr)
            continue;
        if (entity->eType == DRW::E3DFACE)
            decodedFace = static_cast<const DRW_3Dface*>(entity);
        else if (entity->eType == DRW::SOLID)
            decodedSolid = static_cast<const DRW_Solid*>(entity);
        else if (entity->eType == DRW::DXF_TRACE)
            decodedTrace = static_cast<const DRW_Trace*>(entity);
        else if (entity->eType == DRW::POLYLINE) {
            const auto* polyline = static_cast<const DRW_Polyline*>(entity);
            if (polyline->flags == 8)
                decodedPoly3d = polyline;
            else if (polyline->flags == 16)
                decodedPolygonMesh = polyline;
            else if (polyline->flags == 64)
                decodedPolyface = polyline;
            else if (polyline->flags == 1)
                decodedOcsClassicPolyline = polyline;
        } else if (entity->eType == DRW::LWPOLYLINE)
            decodedOcsPolyline = static_cast<const DRW_LWPolyline*>(entity);
        else if (entity->eType == DRW::HATCH)
            decodedHatch = static_cast<const DRW_Hatch*>(entity);
        else if (entity->eType == DRW::MPOLYGON)
            decodedMPolygon = static_cast<const DRW_MPolygon*>(entity);
    }

    const bool faceValid = decodedFace != nullptr
        && decodedFace->basePoint.x == 0.0 && decodedFace->basePoint.y == 0.0
        && decodedFace->basePoint.z == 0.0
        && decodedFace->secPoint.x == 2.0 && decodedFace->secPoint.y == 0.0
        && decodedFace->secPoint.z == 0.0
        && decodedFace->thirdPoint.x == 2.0 && decodedFace->thirdPoint.y == 1.0
        && decodedFace->thirdPoint.z == 0.0
        && decodedFace->fourPoint.x == 0.0 && decodedFace->fourPoint.y == 1.0
        && decodedFace->fourPoint.z == 0.0
        // Ordered adjacent edges define the known +Z normal and area 2.
        && (decodedFace->secPoint.x - decodedFace->basePoint.x)
                * (decodedFace->thirdPoint.y - decodedFace->secPoint.y)
            - (decodedFace->secPoint.y - decodedFace->basePoint.y)
                * (decodedFace->thirdPoint.x - decodedFace->secPoint.x) == 2.0
        && decodedFace->invisibleflag == (DRW_3Dface::FirstEdge
                                           | DRW_3Dface::ThirdEdge);
    const bool solidValid = decodedSolid != nullptr
        && decodedSolid->basePoint.x == 22.0
        && decodedSolid->basePoint.y == 23.0
        && decodedSolid->basePoint.z == 24.0
        && decodedSolid->secPoint.x == 25.0
        && decodedSolid->secPoint.y == 26.0
        && decodedSolid->secPoint.z == 27.0
        && decodedSolid->thirdPoint.x == 28.0
        && decodedSolid->thirdPoint.y == 29.0
        && decodedSolid->thirdPoint.z == 30.0
        && decodedSolid->fourPoint.x == 31.0
        && decodedSolid->fourPoint.y == 32.0
        && decodedSolid->fourPoint.z == 33.0;
    const bool traceValid = decodedTrace != nullptr
        && decodedTrace->basePoint.x == 34.0
        && decodedTrace->basePoint.y == 35.0
        && decodedTrace->basePoint.z == 36.0
        && decodedTrace->secPoint.x == 37.0
        && decodedTrace->secPoint.y == 38.0
        && decodedTrace->secPoint.z == 39.0
        && decodedTrace->thirdPoint.x == 40.0
        && decodedTrace->thirdPoint.y == 41.0
        && decodedTrace->thirdPoint.z == 42.0
        && decodedTrace->fourPoint.x == 43.0
        && decodedTrace->fourPoint.y == 44.0
        && decodedTrace->fourPoint.z == 45.0
        && decodedTrace->thickness == 2.5
        && decodedTrace->extPoint.x == 0.0
        && decodedTrace->extPoint.y == 0.0
        && decodedTrace->extPoint.z == -1.0;
    const bool poly3dValid = decodedPoly3d != nullptr
        && decodedPoly3d->flags == 8 && decodedPoly3d->vertlist.size() == 3
        && !decodedPoly3d->haveExtrusion
        && decodedPoly3d->extPoint.x == 0.0
        && decodedPoly3d->extPoint.y == 0.0
        && decodedPoly3d->extPoint.z == 1.0
        && decodedPoly3d->vertlist[1]->basePoint.x == 16.0
        && decodedPoly3d->vertlist[1]->basePoint.z == 18.0;
    const bool polygonMeshValid = decodedPolygonMesh != nullptr
        && decodedPolygonMesh->flags == 16
        && decodedPolygonMesh->vertexcount == 2
        && decodedPolygonMesh->facecount == 2
        && decodedPolygonMesh->vertlist.size() == 4
        && !decodedPolygonMesh->haveExtrusion
        && decodedPolygonMesh->extPoint.x == 0.0
        && decodedPolygonMesh->extPoint.y == 0.0
        && decodedPolygonMesh->extPoint.z == 1.0
        && decodedPolygonMesh->vertlist[2]->basePoint.z == 4.0;
    const bool polyfaceValid = decodedPolyface != nullptr
        && decodedPolyface->flags == 64
        && decodedPolyface->vertexcount == 4 && decodedPolyface->facecount == 1
        && decodedPolyface->vertlist.size() == 5
        && !decodedPolyface->haveExtrusion
        && decodedPolyface->extPoint.x == 0.0
        && decodedPolyface->extPoint.y == 0.0
        && decodedPolyface->extPoint.z == 1.0
        && decodedPolyface->vertlist[0]->flags == 192
        && decodedPolyface->vertlist[4]->flags == 128
        && decodedPolyface->vertlist[4]->vindex1 == 1
        && decodedPolyface->vertlist[4]->vindex2 == -2
        && decodedPolyface->vertlist[4]->vindex3 == 3
        && decodedPolyface->vertlist[4]->vindex4 == -4;
    const bool ocsClassicPolylineValid = decodedOcsClassicPolyline != nullptr
        && decodedOcsClassicPolyline->flags == 1
        && decodedOcsClassicPolyline->basePoint.z == 5.0
        && decodedOcsClassicPolyline->haveExtrusion
        && decodedOcsClassicPolyline->extPoint.x == 0.0
        && decodedOcsClassicPolyline->extPoint.y == 0.6
        && decodedOcsClassicPolyline->extPoint.z == 0.8
        && decodedOcsClassicPolyline->vertlist.size() == 2
        && decodedOcsClassicPolyline->vertlist[1]->basePoint.x == 4.0
        && decodedOcsClassicPolyline->vertlist[1]->basePoint.y == 5.0;
    const bool ocsValid = decodedOcsPolyline != nullptr
        && decodedOcsPolyline->elevation == 5.0
        && decodedOcsPolyline->extPoint.x == 0.0
        && decodedOcsPolyline->extPoint.y == 1.0
        && decodedOcsPolyline->extPoint.z == 0.0
        && decodedOcsPolyline->vertlist.size() == 2
        && decodedOcsPolyline->vertlist[0]->x == 2.0
        && decodedOcsPolyline->vertlist[0]->y == 3.0
        && decodedOcsPolyline->vertlist[0]->bulge == 0.25;
    const bool meshValid = importer.seen && importer.mesh.version == 2
        && importer.mesh.blendCrease
        && importer.mesh.subdivisionLevel == 2
        && importer.mesh.vertices.size() == mesh->vertices.size()
        && std::equal(importer.mesh.vertices.begin(), importer.mesh.vertices.end(),
                      mesh->vertices.begin(), [](const DRW_Coord& lhs,
                                                 const DRW_Coord& rhs) {
                          return lhs.x == rhs.x && lhs.y == rhs.y
                              && lhs.z == rhs.z;
                      })
        && importer.mesh.faces == mesh->faces
        && importer.mesh.edges == mesh->edges
        && importer.mesh.creases == mesh->creases;
    const DRW_Arc* decodedHatchArc = nullptr;
    const DRW_Ellipse* decodedHatchEllipse = nullptr;
    if (decodedHatch != nullptr && decodedHatch->looplist.size() == 1u
        && decodedHatch->looplist.front()->objlist.size() == 2u) {
        decodedHatchArc = dynamic_cast<const DRW_Arc*>(
            decodedHatch->looplist.front()->objlist[0].get());
        decodedHatchEllipse = dynamic_cast<const DRW_Ellipse*>(
            decodedHatch->looplist.front()->objlist[1].get());
    }
    const bool hatchOrientationValid = decodedHatchArc != nullptr
        && decodedHatchArc->isccw == 0
        && decodedHatchArc->basePoint.x == 1.0
        && decodedHatchArc->radious == 3.0
        && decodedHatchEllipse != nullptr
        && decodedHatchEllipse->isccw == 0
        && decodedHatchEllipse->basePoint.x == 4.0
        && decodedHatchEllipse->secPoint.x == 7.0
        && decodedHatchEllipse->secPoint.y == 9.0
        && decodedHatchEllipse->ratio == 0.5
        && decodedHatchEllipse->staparam == 0.25
        && decodedHatchEllipse->endparam == 1.5;
    const DRW_LWPolyline* decodedMPolygonBoundary = nullptr;
    if (decodedMPolygon != nullptr && decodedMPolygon->looplist.size() == 1u
        && !decodedMPolygon->looplist.front()->objlist.empty()) {
        decodedMPolygonBoundary = dynamic_cast<const DRW_LWPolyline*>(
            decodedMPolygon->looplist.front()->objlist.front().get());
    }
    const bool mpolygonValid = decodedMPolygon != nullptr
        && decodedMPolygon->annotatedBoundary == 1
        && decodedMPolygon->xDirX == 0.25
        && decodedMPolygon->xDirY == -0.5
        && decodedMPolygonBoundary != nullptr
        && (decodedMPolygonBoundary->flags & 1) != 0
        && decodedMPolygonBoundary->vertlist.size() == 3u
        && decodedMPolygonBoundary->vertlist[0]->x == 1.0
        && decodedMPolygonBoundary->vertlist[1]->y == 2.0
        && decodedMPolygonBoundary->vertlist[2]->x == 3.0
        && decodedMPolygonBoundary->vertlist[2]->y == 5.0;
    if (!keepOutput)
        std::filesystem::remove(output, ec);
    if (!(faceValid && solidValid && traceValid && poly3dValid
          && polygonMeshValid && polyfaceValid && ocsClassicPolylineValid
          && ocsValid && meshValid
          && hatchOrientationValid
          && mpolygonValid))
        std::cerr << "DXF topology semantic mismatch (" << encoding
                  << "): face=" << faceValid << " solid=" << solidValid
                  << " trace=" << traceValid << " poly3d=" << poly3dValid
                  << " polygon-mesh=" << polygonMeshValid
                  << " polyface=" << polyfaceValid
                  << " classic-ocs-polyline=" << ocsClassicPolylineValid
                  << " ocs=" << ocsValid
                  << " mesh=" << meshValid
                  << " hatch-orientation=" << hatchOrientationValid
                  << " mpolygon=" << mpolygonValid << '\n';
    return faceValid && solidValid && traceValid && poly3dValid
        && polygonMeshValid && polyfaceValid && ocsClassicPolylineValid
        && ocsValid && meshValid
        && hatchOrientationValid
        && mpolygonValid;
}

bool runDxfLegacyEllipseDowngrade(const std::filesystem::path& directory,
                                  bool keepOutput) {
    const std::filesystem::path output = directory /
        "libdxfrw-dxf-r12-ellipse-downgrade.dxf";
    const std::filesystem::path invalidOutput = directory /
        "libdxfrw-dxf-r12-invalid-ellipse.dxf";
    std::error_code ec;
    std::filesystem::remove(output, ec);
    std::filesystem::remove(invalidOutput, ec);

    dx_data source;
    auto addEllipse = [&source](const DRW_Coord& center,
                                const DRW_Coord& majorAxis,
                                const DRW_Coord& normal,
                                double ratio, double start, double end) {
        auto* ellipse = new DRW_Ellipse();
        ellipse->basePoint = center;
        ellipse->secPoint = majorAxis;
        ellipse->extPoint = normal;
        ellipse->ratio = ratio;
        ellipse->staparam = start;
        ellipse->endparam = end;
        source.mBlock->ent.push_back(ellipse);
    };
    const double fullTurn = 2.0 * std::acos(-1.0);
    addEllipse(DRW_Coord(10.0, 20.0, 30.0),
               DRW_Coord(2.0, 0.0, -1.5),
               DRW_Coord(0.6, 0.0, 0.8),
               0.5, 0.0, fullTurn);
    addEllipse(DRW_Coord(0.0, 0.0, 0.0),
               DRW_Coord(5.0, 0.0, 0.0),
               DRW_Coord(0.0, 0.0, 1.0),
               0.5, 0.0, fullTurn);
    addEllipse(DRW_Coord(-10.0, 5.0, 2.0),
               DRW_Coord(3.0, 0.0, 0.0),
               DRW_Coord(0.0, 0.6, 0.8),
               2.0, 0.25, 1.75);
    addEllipse(DRW_Coord(20.0, -5.0, 3.0),
               DRW_Coord(2.0, 0.0, 0.0),
               DRW_Coord(0.0, 0.6, 0.8),
               1.5, 1.75, 0.25);

    dx_iface exporter;
    if (!exporter.fileExport(output.string(), DRW::AC1009, false, &source,
                             false)) {
        std::cerr << "DXF R12 ellipse downgrade export failed: "
                  << output << '\n';
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }

    dx_data imported;
    dx_iface importer;
    if (!importer.fileImport(output.string(), &imported, false)) {
        std::cerr << "DXF R12 ellipse downgrade readback failed: "
                  << output << '\n';
        if (!keepOutput)
            std::filesystem::remove(output, ec);
        return false;
    }

    std::vector<const DRW_Polyline*> polylines;
    for (const DRW_Entity* entity : imported.mBlock->ent) {
        if (entity != nullptr && entity->eType == DRW::POLYLINE)
            polylines.push_back(static_cast<const DRW_Polyline*>(entity));
    }
    const DRW_Polyline* tiltedFull = nullptr;
    const DRW_Polyline* planarFull = nullptr;
    std::vector<const DRW_Polyline*> tiltedArcs;
    for (const DRW_Polyline* polyline : polylines) {
        if (polyline->flags == 9)
            tiltedFull = polyline;
        else if (polyline->flags == 1)
            planarFull = polyline;
        else if (polyline->flags == 8)
            tiltedArcs.push_back(polyline);
    }

    const auto near = [](double actual, double expected) {
        return std::isfinite(actual)
            && std::abs(actual - expected) < 1e-9;
    };
    const auto pointNear = [&near](const DRW_Coord& actual,
                                   const DRW_Coord& expected) {
        return near(actual.x, expected.x) && near(actual.y, expected.y)
            && near(actual.z, expected.z);
    };
    const auto ellipsePoint = [](const DRW_Coord& center,
                                 const DRW_Coord& major,
                                 const DRW_Coord& normal,
                                 double ratio, double parameter) {
        const double normalLength = std::sqrt(
            normal.x * normal.x + normal.y * normal.y
            + normal.z * normal.z);
        const DRW_Coord n(normal.x / normalLength,
                          normal.y / normalLength,
                          normal.z / normalLength);
        const DRW_Coord minor(
            (n.y * major.z - n.z * major.y) * ratio,
            (n.z * major.x - n.x * major.z) * ratio,
            (n.x * major.y - n.y * major.x) * ratio);
        const double cosine = std::cos(parameter);
        const double sine = std::sin(parameter);
        return DRW_Coord(center.x + major.x * cosine + minor.x * sine,
                         center.y + major.y * cosine + minor.y * sine,
                         center.z + major.z * cosine + minor.z * sine);
    };

    bool tiltedFullValid = tiltedFull != nullptr
        && tiltedFull->vertlist.size() == 128
        && tiltedFull->vertlist.front() != nullptr
        && tiltedFull->vertlist.front()->flags == 32
        && pointNear(tiltedFull->vertlist[0]->basePoint,
                     DRW_Coord(12.0, 20.0, 28.5))
        && pointNear(tiltedFull->vertlist[32]->basePoint,
                     DRW_Coord(10.0, 21.25, 30.0))
        && pointNear(tiltedFull->vertlist[64]->basePoint,
                     DRW_Coord(8.0, 20.0, 31.5))
        && pointNear(tiltedFull->vertlist[96]->basePoint,
                     DRW_Coord(10.0, 18.75, 30.0));
    bool planarFullValid = planarFull != nullptr
        && planarFull->vertlist.size() == 128
        && planarFull->vertlist.front() != nullptr
        && pointNear(planarFull->vertlist.front()->basePoint,
                     DRW_Coord(5.0, 0.0, 0.0))
        && std::all_of(planarFull->vertlist.cbegin(),
                       planarFull->vertlist.cend(),
                       [](const std::shared_ptr<DRW_Vertex>& vertex) {
                           return vertex != nullptr
                               && vertex->basePoint.z == 0.0
                               && (vertex->flags & 32) == 0;
                       });
    const DRW_Polyline* tiltedArc = tiltedArcs.size() >= 1
        ? tiltedArcs[0] : nullptr;
    const DRW_Polyline* tiltedArcReverse = tiltedArcs.size() >= 2
        ? tiltedArcs[1] : nullptr;
    const DRW_Coord arcCenter(-10.0, 5.0, 2.0);
    const DRW_Coord arcMajor(3.0, 0.0, 0.0);
    const DRW_Coord arcNormal(0.0, 0.6, 0.8);
    bool tiltedArcEndpointsValid = tiltedArc != nullptr
        && tiltedArc->vertlist.size() == 32
        && tiltedArc->vertlist.front() != nullptr
        && tiltedArc->vertlist.back() != nullptr
        && tiltedArc->vertlist.front()->flags == 32
        && tiltedArc->vertlist.back()->flags == 32
        && pointNear(tiltedArc->vertlist.front()->basePoint,
                     ellipsePoint(arcCenter, arcMajor, arcNormal, 2.0, 0.25))
        && pointNear(tiltedArc->vertlist.back()->basePoint,
                     ellipsePoint(arcCenter, arcMajor, arcNormal, 2.0, 1.75))
        && std::all_of(tiltedArc->vertlist.cbegin(),
                       tiltedArc->vertlist.cend(),
                       [](const std::shared_ptr<DRW_Vertex>& vertex) {
                           return vertex != nullptr && vertex->flags == 32;
                       });
    bool tiltedArcSamplesValid = tiltedArcEndpointsValid;
    if (tiltedArcSamplesValid) {
        for (std::size_t i = 0; i < tiltedArc->vertlist.size(); ++i) {
            const double parameter = 0.25 + 1.5
                * static_cast<double>(i) / 31.0;
            if (!pointNear(tiltedArc->vertlist[i]->basePoint,
                           ellipsePoint(arcCenter, arcMajor, arcNormal,
                                        2.0, parameter))) {
                tiltedArcSamplesValid = false;
                break;
            }
        }
    }
    const bool tiltedArcValid = tiltedArcSamplesValid;
    const DRW_Coord reverseArcCenter(20.0, -5.0, 3.0);
    const DRW_Coord reverseArcMajor(2.0, 0.0, 0.0);
    const DRW_Coord reverseArcNormal(0.0, 0.6, 0.8);
    bool tiltedReverseArcValid = tiltedArcReverse != nullptr
        && tiltedArcReverse->vertlist.size() == 32
        && tiltedArcReverse->vertlist.front() != nullptr
        && tiltedArcReverse->vertlist.back() != nullptr
        && pointNear(tiltedArcReverse->vertlist.front()->basePoint,
                     ellipsePoint(reverseArcCenter, reverseArcMajor,
                                  reverseArcNormal, 1.5, 1.75))
        && pointNear(tiltedArcReverse->vertlist.back()->basePoint,
                     ellipsePoint(reverseArcCenter, reverseArcMajor,
                                  reverseArcNormal, 1.5, 0.25));
    if (tiltedReverseArcValid) {
        for (std::size_t i = 0; i < tiltedArcReverse->vertlist.size(); ++i) {
            const double parameter = 1.75 - 1.5
                * static_cast<double>(i) / 31.0;
            if (!pointNear(tiltedArcReverse->vertlist[i]->basePoint,
                           ellipsePoint(reverseArcCenter, reverseArcMajor,
                                        reverseArcNormal, 1.5, parameter))) {
                tiltedReverseArcValid = false;
                break;
            }
        }
    }

    if (!keepOutput)
        std::filesystem::remove(output, ec);
    dx_data invalidSource;
    auto* invalidEllipse = new DRW_Ellipse();
    invalidEllipse->basePoint = DRW_Coord(1.0, 2.0, 3.0);
    invalidEllipse->secPoint = DRW_Coord(4.0, 0.0, 0.0);
    invalidEllipse->extPoint = DRW_Coord(0.0, 0.0, 0.0);
    invalidSource.mBlock->ent.push_back(invalidEllipse);
    dx_iface invalidExporter;
    const bool invalidRejected = !invalidExporter.fileExport(
        invalidOutput.string(), DRW::AC1009, false, &invalidSource, false)
        && !std::filesystem::exists(invalidOutput);

    const bool polylineCountValid = polylines.size() == 4
        && tiltedArcs.size() == 2;
    if (!(polylineCountValid && tiltedFullValid && planarFullValid
          && tiltedArcValid && tiltedReverseArcValid && invalidRejected))
        std::cerr << "DXF R12 ellipse downgrade mismatch: tilted-full="
                  << tiltedFullValid << " planar-full=" << planarFullValid
                  << " tilted-arc-ratio-over-one=" << tiltedArcValid
                  << " polyline-count=" << polylines.size()
                  << " tilted-reverse-arc=" << tiltedReverseArcValid
                  << " invalid-rejected=" << invalidRejected << '\n';
    return polylineCountValid && tiltedFullValid && planarFullValid
        && tiltedArcValid && tiltedReverseArcValid && invalidRejected;
}

bool runEllipsePolylineWorkBound(const std::filesystem::path& directory) {
    DRW_Ellipse ellipse;
    ellipse.basePoint = DRW_Coord(1.0, 2.0, 0.0);
    ellipse.secPoint = DRW_Coord(3.0, 0.0, 0.0);
    ellipse.extPoint = DRW_Coord(0.0, 0.0, 1.0);
    ellipse.ratio = 0.5;
    ellipse.staparam = 0.0;
    ellipse.endparam = M_PIx2 - 1.0e-8;
    DRW_Polyline output;
    output.addVertex(DRW_Vertex(99.0, 99.0, 0.0, 0.0));
    output.vertexcount = 1;
    ellipse.toPolyline(&output, std::numeric_limits<int>::max());
    if (!output.vertlist.empty() || output.vertexcount != 0 || output.flags != 0)
        return false;
    ellipse.toPolyline(&output, 4);
    if (output.vertlist.size() != 5 || output.vertexcount != 5)
        return false;
    ellipse.endparam = M_PIx2;
    ellipse.toPolyline(&output, std::numeric_limits<int>::max());
    if (!output.vertlist.empty() || output.vertexcount != 0 || output.flags != 0)
        return false;
    ellipse.toPolyline(&output, 4);
    if (output.vertlist.size() != 4 || output.vertexcount != 4
        || (output.flags & 1) == 0)
        return false;

    // Exercise the public work setting through the R12 output transaction.
    for (bool binary : {false, true}) {
        const auto path = directory / (binary ? "ellipse-bound-binary.dxf"
                                              : "ellipse-bound-ascii.dxf");
        const std::string filename = path.string();
        { std::ofstream sentinel(path, std::ios::binary); sentinel << "previous destination"; }
        dx_data source;
        source.mBlock->ent.push_back(new DRW_Ellipse(ellipse));
        dx_iface adapter;
        adapter.cData = &source;
        adapter.currentBlock = source.mBlock;
        dxfRW codec(filename.c_str());
        adapter.dxfW = &codec;
        codec.setEllipseParts(std::numeric_limits<int>::max());
        const bool rejected = !codec.write(&adapter, DRW::AC1009, binary);
        std::ifstream previous(path, std::ios::binary);
        const std::string contents((std::istreambuf_iterator<char>(previous)), {});
        previous.close();
        codec.setEllipseParts(4);
        const bool retried = codec.write(&adapter, DRW::AC1009, binary);
        adapter.dxfW = nullptr;
        dx_data imported;
        dx_iface reader;
        bool readback = retried && reader.fileImport(filename, &imported, false)
            && imported.mBlock->ent.size() == 1;
        if (readback) {
            const auto* poly = dynamic_cast<const DRW_Polyline*>(imported.mBlock->ent.front());
            readback = poly && poly->vertlist.size() == 4 && (poly->flags & 1) != 0
                && poly->vertlist.front() && poly->vertlist.front()->basePoint.x == 4.0
                && poly->vertlist.front()->basePoint.y == 2.0;
        }
        std::error_code error;
        std::filesystem::remove(path, error);
        if (!rejected || contents != "previous destination" || !readback)
            return false;
    }
    return true;
}
}
