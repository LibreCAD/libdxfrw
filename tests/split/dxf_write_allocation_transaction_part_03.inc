#line 6259 "tests/dxf_write_allocation_transaction_tests.cpp"
namespace {
bool runHatchVersionTransactionSweep(const std::filesystem::path& directory) {
    const auto fail = [](DRW::Version version, bool binary,
                         const char* message) {
        std::cerr << "HATCH transaction " << static_cast<int>(version)
                  << (binary ? " Binary: " : " ASCII: ") << message << '\n';
        return false;
    };
    std::error_code directoryError;
    if (!std::filesystem::create_directories(directory, directoryError)
        && !std::filesystem::is_directory(directory)) {
        std::cerr << "HATCH transaction: could not create scratch directory\n";
        return false;
    }
    const auto output = directory / "hatch-version-transaction.dxf";
    const std::string sentinel = "prior HATCH drawing\n";
    const std::vector<DRW::Version> versions = {
        DRW::AC1014, DRW::AC1015, DRW::AC1018,
        DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032};
    for (const bool useMPolygon : {false, true}) {
      for (const DRW::Version version : versions) {
        for (const bool useGradient : {false, true}) {
          if (useGradient && version < DRW::AC1018)
              continue;
        for (const bool binary : {false, true}) {
            {
                dxfRW codec(output.string().c_str());
                HatchOnlyExport adapter(codec, useMPolygon, useGradient);
                const bool wrote = codec.write(&adapter, version, binary);
                if (!wrote || !adapter.entitiesWritten
                    || !adapter.sourceUnchanged()) {
                    std::cerr << "warm-up wrote=" << wrote
                              << " callback=" << adapter.entitiesWritten
                              << " source=" << adapter.sourceUnchanged()
                              << " error=" << codec.getError() << '\n';
                    return fail(version, binary, "warm-up write failed");
                }
            }
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                HatchOnlyExport adapter(codec, useMPolygon, useGradient);
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || !adapter.entitiesWritten
                    || !adapter.sourceUnchanged()
                    || !readBytes(output, expectedBytes))
                    return fail(version, binary, "calibration failed");
            }
            if (allocationCount <= 0)
                return fail(version, binary, "calibration observed no allocations");

            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                                       std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior)
                        return fail(version, binary,
                                    "could not seed destination sentinel");
                }
                dxfRW codec(output.string().c_str());
                HatchOnlyExport adapter(codec, useMPolygon, useGradient);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version, binary);
                const std::size_t reached = allocationAttempts;
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                if (wrote || !injected
                    || reached != static_cast<std::size_t>(offset + 1)
                    || !readBytes(output, afterFailure)
                    || afterFailure != sentinel || !adapter.sourceUnchanged()
                    || hasStagedOutput(output))
                    return fail(version, binary,
                                "failure changed caller or destination state");

                const bool retried = codec.write(&adapter, version, binary);
                std::string retryBytes;
                Readback readback;
                dxfRW reader(output.string().c_str());
                const bool read = reader.read(&readback, false);
                const DRW_Hatch& typedEntity = useMPolygon
                    ? static_cast<const DRW_Hatch&>(readback.mpolygon)
                    : readback.hatch;
                if (!retried || !adapter.entitiesWritten
                    || !adapter.sourceUnchanged()
                    || !readBytes(output, retryBytes)
                    || retryBytes != expectedBytes || !read
                    || (useMPolygon ? readback.mpolygonCount != 1u
                                    : readback.hatchCount != 1u)
                    || typedEntity.name != "ANSI31"
                    || typedEntity.solid != (useGradient ? 1 : 0)
                    || typedEntity.handle == 0u
                    || (!useGradient && (typedEntity.angle != 0.25
                        || typedEntity.scale != 1.5))
                    || typedEntity.looplist.size() != 5u
                    || std::any_of(typedEntity.looplist.begin(),
                        typedEntity.looplist.end(), [](const auto& loop) {
                            return !loop || loop->objlist.size() != 1u;
                        })
                    || dynamic_cast<const DRW_LWPolyline*>(
                        typedEntity.looplist.front()->objlist.front().get())
                        == nullptr
                    || typedEntity.patternLines.size()
                        != (useGradient ? 0u : 1u)
                    || (!useGradient
                        && (typedEntity.patternLines.front().angle != 0.5
                            || typedEntity.patternLines.front().baseX != 0.25
                            || typedEntity.patternLines.front().baseY != -0.5
                            || typedEntity.patternLines.front().offsetY != 1.25
                            || typedEntity.patternLines.front().dashList
                                != std::vector<double>{0.5, -0.25, 1.0}))
                    || typedEntity.seedPoints.size() != 1u
                    || typedEntity.seedPoints.front().x != 0.5
                    || typedEntity.seedPoints.front().y != 0.75
                    || typedEntity.isGradient != (useGradient ? 1 : 0)
                    || (useGradient && (typedEntity.gradName != "LINEAR"
                        || typedEntity.gradReserved != 0
                        || typedEntity.gradAngle != 0.75
                        || typedEntity.gradShift != 0.25
                        || typedEntity.singleColor != 0
                        || typedEntity.gradTint != 0.0
                        || typedEntity.gradColors.size() != 2u
                        || typedEntity.gradColors[0].value != 0.0
                        || typedEntity.gradColors[0].rgb != 0x112233
                        || typedEntity.gradColors[1].value != 1.0
                        || typedEntity.gradColors[1].rgb != 0x445566))
                    || (useMPolygon && (readback.mpolygon.dxfVersion != 1
                        || readback.mpolygon.fillColorAci != 5
                        || readback.mpolygon.annotatedBoundary != 1
                        || readback.mpolygon.xDirX != 1.5
                        || readback.mpolygon.xDirY != -0.75))
                    || hasStagedOutput(output)) {
                    std::cerr << "retry=" << retried << " read=" << read
                              << " readError=" << reader.getError()
                              << " hatchCount=" << readback.hatchCount
                              << " mpolygonCount=" << readback.mpolygonCount
                              << " gradient=" << typedEntity.isGradient
                              << " gradientName=" << typedEntity.gradName
                              << " gradientStops=" << typedEntity.gradColors.size()
                              << " patternLines=" << typedEntity.patternLines.size()
                              << " solid=" << typedEntity.solid
                              << " outputBytesMatch="
                              << (readBytes(output, retryBytes)
                                  && retryBytes == expectedBytes) << '\n';
                    return fail(version, binary,
                                "retry or typed readback failed");
                }
                const auto* boundary = dynamic_cast<const DRW_LWPolyline*>(
                    typedEntity.looplist[0]->objlist.front().get());
                const auto* lineEdge = dynamic_cast<const DRW_Line*>(
                    typedEntity.looplist[1]->objlist.front().get());
                const auto* arcEdge = dynamic_cast<const DRW_Arc*>(
                    typedEntity.looplist[2]->objlist.front().get());
                const auto* ellipseEdge = dynamic_cast<const DRW_Ellipse*>(
                    typedEntity.looplist[3]->objlist.front().get());
                const auto* splineEdge = dynamic_cast<const DRW_Spline*>(
                    typedEntity.looplist[4]->objlist.front().get());
                if (boundary->flags != 1 || boundary->vertlist.size() != 4u
                    || boundary->vertlist[0]->x != 0.0
                    || boundary->vertlist[1]->x != 2.0
                    || boundary->vertlist[2]->y != 3.0
                    || boundary->vertlist[3]->x != 0.0
                    || lineEdge == nullptr || lineEdge->basePoint.x != 1.0
                    || lineEdge->secPoint.y != 6.0 || arcEdge == nullptr
                    || arcEdge->basePoint.x != 2.0 || arcEdge->radious != 4.0
                    || arcEdge->isccw != 1 || ellipseEdge == nullptr
                    || ellipseEdge->basePoint.x != 5.0
                    || ellipseEdge->ratio != 0.5
                    || ellipseEdge->staparam != 0.25
                    || ellipseEdge->endparam != 1.5 || splineEdge == nullptr
                    || splineEdge->degree != 2
                    || splineEdge->knotslist
                        != std::vector<double>{0.0, 0.0, 0.0, 1.0, 1.0, 1.0}
                    || splineEdge->weightlist
                        != std::vector<double>{1.0, 1.25, 1.0}
                    || splineEdge->fitlist.size() != 1u
                    || splineEdge->fitlist.front()->x != 1.5)
                    return fail(version, binary,
                                "typed boundary readback mismatch");
            }
            std::cout << (useMPolygon ? "MPOLYGON " : "HATCH ")
                      << (useGradient ? "gradient " : "pattern ")
                      << static_cast<int>(version)
                      << (binary ? " Binary" : " ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
        }
        }
      }
    }
    std::error_code ignored;
    std::filesystem::remove(output, ignored);
    return true;
}

bool runEmbeddedAttributeMTextSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "R2018 embedded ATTRIB/MTEXT allocation transaction: "
                  << message << '\n';
        return false;
    };
    std::error_code directoryError;
    if (!std::filesystem::create_directories(directory, directoryError)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto output = directory / "r2018-embedded-attribute-mtext.dxf";
    const std::string sentinel = "previous complete attribute drawing\n";
    const auto sourceUnchanged = [](const EmbeddedAttributeMTextExport& adapter) {
        if (adapter.insert.handle != 0xDA01u
            || adapter.insert.name != "WHOLE_OPERATION_ATTRIBUTE_MTEXT_BLOCK"
            || adapter.insert.basePoint.x != 1.0
            || adapter.insert.basePoint.y != 2.0
            || adapter.insert.basePoint.z != 0.0
            || adapter.insert.attlist.size() != 1u
            || !adapter.insert.attlist.front()
            || adapter.attdef.handle != 0xDA03u
            || adapter.attdef.tag != "WHOLE_OPERATION_R2018_MULTILINE_ATTDEF"
            || adapter.attdef.prompt != "R2018 multiline definition prompt"
            || adapter.attdef.text != "definition fallback"
            || adapter.attdef.basePoint.x != 7.0
            || adapter.attdef.basePoint.y != 8.0
            || adapter.attdef.secPoint.x != 9.0
            || adapter.attdef.secPoint.y != 10.0
            || adapter.attdef.height != 3.5
            || adapter.attdef.style != "STANDARD"
            || adapter.attdef.mtext == nullptr
            || adapter.attdef.mtext->text
                != "definition first paragraph\\Psecond paragraph"
            || adapter.attdef.mtext->height != 3.5
            || adapter.attdef.mtext->style != "STANDARD")
            return false;
        const DRW_Attrib& attribute = *adapter.insert.attlist.front();
        return attribute.handle == 0xDA02u
            && attribute.tag == "R2018_MULTILINE_ATTRIBUTE"
            && attribute.text == "attribute fallback"
            && attribute.m_attributeType == 2u
            && attribute.basePoint.x == 3.0
            && attribute.basePoint.y == 4.0
            && attribute.basePoint.z == 0.0
            && attribute.secPoint.x == 5.0
            && attribute.secPoint.y == 6.0
            && attribute.height == 2.5
            && attribute.style == "STANDARD"
            && attribute.mtext != nullptr
            && attribute.mtext->text
                == "embedded attribute first paragraph\\Psecond paragraph"
            && attribute.mtext->basePoint.x == 3.0
            && attribute.mtext->basePoint.y == 4.0
            && attribute.mtext->height == 2.5
            && attribute.mtext->style == "STANDARD";
    };
    const auto readbackMatches = [](const std::filesystem::path& path) {
        dxfRW reader(path.string().c_str());
        Readback adapter;
        const bool read = reader.read(&adapter, false);
        if (!read || adapter.insertCount != 1u
            || adapter.insert.name != "WHOLE_OPERATION_ATTRIBUTE_MTEXT_BLOCK"
            || adapter.insert.attlist.size() != 1u
            || !adapter.insert.attlist.front()
            || adapter.directAttdefCount != 1u
            || adapter.directAttdef.tag
                != "WHOLE_OPERATION_R2018_MULTILINE_ATTDEF") {
            std::cerr << "readback read=" << read
                      << " error=" << reader.getError()
                      << " insertCount=" << adapter.insertCount
                      << " name=" << adapter.insert.name
                      << " attributes=" << adapter.insert.attlist.size() << '\n';
            return false;
        }
        const DRW_Attrib& attribute = *adapter.insert.attlist.front();
        const bool matches = attribute.tag == "R2018_MULTILINE_ATTRIBUTE"
            && attribute.text == "attribute fallback"
            && attribute.m_attributeType == 2u
            && attribute.mtext != nullptr
            && attribute.mtext->text
                == "embedded attribute first paragraph\\Psecond paragraph"
            && attribute.mtext->basePoint.x == 3.0
            && attribute.mtext->basePoint.y == 4.0
            && attribute.mtext->height == 2.5
            && attribute.mtext->style == "STANDARD";
        const DRW_Attdef& attdef = adapter.directAttdef;
        const bool attdefMatches =
            attdef.m_attributeType == 4u
            && attdef.text == "definition fallback"
            && attdef.mtext != nullptr
            && attdef.mtext->text
                == "definition first paragraph\\Psecond paragraph"
            && attdef.mtext->basePoint.x == 7.0
            && attdef.mtext->basePoint.y == 8.0
            && attdef.mtext->height == 3.5
            && attdef.mtext->style == "STANDARD";
        if (!matches || !attdefMatches)
            std::cerr << "attribute tag=" << attribute.tag
                      << " fallback=" << attribute.text
                      << " type=" << static_cast<unsigned>(attribute.m_attributeType)
                      << " mtext=" << (attribute.mtext != nullptr)
                      << (attribute.mtext ? " text=" + attribute.mtext->text
                                             : std::string{})
                      << (attribute.mtext ? " height=" + std::to_string(attribute.mtext->height)
                                             : std::string{})
                      << (attribute.mtext ? " style=" + attribute.mtext->style
                                             : std::string{})
                      << " attdef type="
                      << static_cast<unsigned>(attdef.m_attributeType)
                      << " attdef text="
                      << (attdef.mtext ? attdef.mtext->text : std::string{})
                      << '\n';
        return matches && attdefMatches;
    };

    for (const bool binary : {false, true}) {
        if (!clearStagedOutput(output))
            return fail("could not clear output before warm-up");
        {
            dxfRW codec(output.string().c_str());
            EmbeddedAttributeMTextExport adapter(codec);
            const bool wrote = codec.write(&adapter, DRW::AC1032, binary);
            const bool unchanged = sourceUnchanged(adapter);
            const bool readback = wrote && readbackMatches(output);
            if (!wrote || !adapter.entitiesWritten || !unchanged || !readback) {
                std::cerr << "warm-up binary=" << binary << " wrote=" << wrote
                          << " entities=" << adapter.entitiesWritten
                          << " source=" << unchanged
                          << " readback=" << readback
                          << " error=" << codec.getError() << '\n';
                return fail("AC1032 warm-up or typed readback failed");
            }
        }
        std::error_code removeError;
        std::filesystem::remove(output, removeError);

        long allocationCount = 0;
        std::string expectedBytes;
        {
            dxfRW codec(output.string().c_str());
            EmbeddedAttributeMTextExport adapter(codec);
            armAllocationFailure(1000000000L);
            const bool wrote = codec.write(&adapter, DRW::AC1032, binary);
            allocationCount = static_cast<long>(allocationAttempts);
            disarmAllocationFailure();
            if (!wrote || !adapter.entitiesWritten
                || !sourceUnchanged(adapter) || !readbackMatches(output)
                || !readBytes(output, expectedBytes))
                return fail("allocation calibration or readback failed");
        }
        if (allocationCount <= 0)
            return fail("calibration observed no allocations");

        for (long offset = 0; offset < allocationCount; ++offset) {
            {
                std::ofstream prior(output,
                                   std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior)
                    return fail("could not seed destination sentinel");
            }
            dxfRW codec(output.string().c_str());
            EmbeddedAttributeMTextExport adapter(codec);
            armAllocationFailure(offset);
            const bool wrote = codec.write(&adapter, DRW::AC1032, binary);
            const std::size_t reached = allocationAttempts;
            const bool injected = allocationFailed;
            disarmAllocationFailure();
            std::string afterFailure;
            if (!injected || wrote
                || reached != static_cast<std::size_t>(offset + 1)
                || !readBytes(output, afterFailure) || afterFailure != sentinel
                || !sourceUnchanged(adapter) || hasStagedOutput(output))
                return fail("injected failure changed caller or destination state");

            const bool retried = codec.write(&adapter, DRW::AC1032, binary);
            std::string retryBytes;
            if (!retried || !adapter.entitiesWritten
                || !sourceUnchanged(adapter) || !readBytes(output, retryBytes)
                || retryBytes != expectedBytes || !readbackMatches(output)
                || hasStagedOutput(output))
                return fail("same-codec retry did not reproduce typed output");
        }
        std::cout << "R2018 embedded ATTRIB/MTEXT "
                  << (binary ? "Binary" : "ASCII")
                  << ": allocation offsets=" << allocationCount
                  << ", caller/destination rollback, retry/readback=PASS\n";
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    return true;
}

bool runPolylineTopologySweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "POLYLINE topology allocation transaction: "
                  << message << '\n';
        return false;
    };
    std::error_code directoryError;
    if (!std::filesystem::create_directories(directory, directoryError)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");

    struct Profile {
        PolylineTopologyExport::Topology topology;
        const char* name;
        int parentFlags;
        std::size_t vertexCount;
    };
    const std::array<Profile, 5> profiles{{
        {PolylineTopologyExport::Topology::ThreeDimensional,
         "3d-polyline", 8, 2u},
        {PolylineTopologyExport::Topology::ThreeDimensionalWithIdentifiers,
         "3d-polyline-identifiers", 8, 2u},
        {PolylineTopologyExport::Topology::PolygonMesh,
         "polygon-mesh", 16 | 32, 4u},
        {PolylineTopologyExport::Topology::RectangularPolygonMesh,
         "polygon-mesh-3x2-closed-both", 16 | 32 | 1, 6u},
        {PolylineTopologyExport::Topology::Polyface,
         "polyface-mesh", 64, 7u}
    }};
    const std::array<std::pair<DRW::Version, const char*>, 7> versions{{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}
    }};
    const std::string sentinel = "prior POLYLINE topology drawing bytes\n";

    const auto sourceUnchanged = [](const PolylineTopologyExport& adapter) {
        const int expectedFlags =
            adapter.topology == PolylineTopologyExport::Topology::ThreeDimensional
                || adapter.topology
                    == PolylineTopologyExport::Topology::ThreeDimensionalWithIdentifiers
                ? 8
                : adapter.topology
                    == PolylineTopologyExport::Topology::PolygonMesh
                    ? 16 | 32
                    : adapter.topology
                        == PolylineTopologyExport::Topology::RectangularPolygonMesh
                        ? 16 | 32 | 1 : 64;
        const std::size_t expectedVertices =
            adapter.topology == PolylineTopologyExport::Topology::ThreeDimensional
                || adapter.topology
                    == PolylineTopologyExport::Topology::ThreeDimensionalWithIdentifiers
                ? 2u
                : adapter.topology
                    == PolylineTopologyExport::Topology::PolygonMesh
                    ? 4u
                    : adapter.topology
                        == PolylineTopologyExport::Topology::RectangularPolygonMesh
                        ? 6u : 7u;
        const int expectedM =
            adapter.topology == PolylineTopologyExport::Topology::PolygonMesh
                ? 2
                : adapter.topology
                    == PolylineTopologyExport::Topology::RectangularPolygonMesh
                    ? 3
                    : adapter.topology == PolylineTopologyExport::Topology::Polyface
                        ? 5 : 0;
        const int expectedN = expectedM == 0 ? 0 : 2;
        if (adapter.polyline.handle != 0xDB00u
            || adapter.polyline.flags != expectedFlags
            || adapter.polyline.vertexcount != expectedM
            || adapter.polyline.facecount != expectedN
            || adapter.polyline.vertlist.size() != expectedVertices
            || adapter.polyline.basePoint.x != 0.0
            || adapter.polyline.basePoint.y != 0.0
            || adapter.polyline.basePoint.z != 2.5)
            return false;
        for (std::size_t i = 0; i < adapter.polyline.vertlist.size(); ++i) {
            const auto& vertex = adapter.polyline.vertlist[i];
            if (!vertex || vertex->handle != 0xDB01u + i)
                return false;
            if (adapter.topology
                    == PolylineTopologyExport::Topology::Polyface
                && i >= 5u) {
                const int expectedIndex = i == 5u ? -1 : 2;
                if (vertex->vindex1 != expectedIndex
                    || vertex->vindex2 != (i == 5u ? 2 : -4)
                    || vertex->vindex3 != (i == 5u ? -3 : 5)
                    || vertex->vindex4 != 0)
                    return false;
                continue;
            }
            double expectedX = 1.0 + 3.0 * i;
            double expectedY = 2.0 + 3.0 * i;
            double expectedZ = 3.0 + 3.0 * i;
            if (adapter.topology
                    == PolylineTopologyExport::Topology::PolygonMesh
                || adapter.topology
                    == PolylineTopologyExport::Topology::RectangularPolygonMesh) {
                const std::size_t columns = adapter.topology
                        == PolylineTopologyExport::Topology::PolygonMesh
                    ? 2u : 3u;
                expectedX = 1.0 + static_cast<double>(i % columns);
                expectedY = 2.0 + static_cast<double>(i / columns);
            } else if (adapter.topology
                           == PolylineTopologyExport::Topology::Polyface) {
                expectedX = 1.0 + static_cast<double>(i);
                expectedY = 2.0 + static_cast<double>(i);
                expectedZ = 3.0 + static_cast<double>(i);
            }
            if (vertex->basePoint.x != expectedX
                || vertex->basePoint.y != expectedY
                || vertex->basePoint.z != expectedZ)
                return false;
            if (adapter.topology
                    == PolylineTopologyExport::Topology::ThreeDimensionalWithIdentifiers
                && vertex->identifier != (i == 0u ? 101 : 202))
                return false;
            if (adapter.topology
                    != PolylineTopologyExport::Topology::ThreeDimensionalWithIdentifiers
                && vertex->identifier != 0)
                return false;
        }
        return true;
    };

    const auto refusalPath = directory / "AC1021-polyline-identifiers-refused.dxf";
    {
        std::ofstream prior(refusalPath, std::ios::binary | std::ios::trunc);
        prior << sentinel;
        if (!prior)
            return fail("could not seed pre-AC1024 refusal sentinel");
    }
    dxfRW refusalCodec(refusalPath.string().c_str());
    PolylineTopologyExport refusalAdapter(refusalCodec,
        PolylineTopologyExport::Topology::ThreeDimensionalWithIdentifiers);
    const bool refusedWrite =
        refusalCodec.write(&refusalAdapter, DRW::AC1021, false);
    if (refusedWrite || !sourceUnchanged(refusalAdapter)) {
        std::cerr << "pre-AC1024 identifier refusal: wrote=" << refusedWrite
                  << " error=" << refusalCodec.getError() << '\n';
        return fail("pre-AC1024 VERTEX identifiers were not refused cleanly");
    }
    std::string refusalBytes;
    if (!readBytes(refusalPath, refusalBytes) || refusalBytes != sentinel)
        return fail("pre-AC1024 identifier refusal changed destination");
    std::error_code refusalCleanup;
    std::filesystem::remove(refusalPath, refusalCleanup);

    for (const Profile& profile : profiles) {
      for (const auto& version : versions) {
        if (profile.topology
                == PolylineTopologyExport::Topology::ThreeDimensionalWithIdentifiers
            && version.first < DRW::AC1024)
            continue;
        const auto output = directory
            / (std::string(version.second) + "-" + profile.name + ".dxf");
        for (const bool binary : {false, true}) {
            if (!clearStagedOutput(output))
                return fail("could not clear output before calibration");
            std::string cleanBytes;
            long allocationCount = 0;
            {
                dxfRW codec(output.string().c_str());
                PolylineTopologyExport adapter(codec, profile.topology);
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.written || !sourceUnchanged(adapter))
                    return fail("clean whole-write baseline failed");
                PolylineTopologyReadback readback;
                dxfRW reader(output.string().c_str());
                if (!reader.read(&readback, false)
                    || readback.polylines.size() != 1u)
                    return fail("baseline typed readback failed");
                const auto& actual = readback.polylines.front();
                if (actual.flags != profile.parentFlags
                    || actual.vertlist.size() != profile.vertexCount
                    || actual.handle == 0u
                    || actual.vertexcount
                        != (profile.topology
                                == PolylineTopologyExport::Topology::PolygonMesh
                            ? 2
                            : profile.topology
                                == PolylineTopologyExport::Topology::RectangularPolygonMesh
                                ? 3
                                : profile.topology
                                    == PolylineTopologyExport::Topology::Polyface
                                    ? 5 : 0)
                    || actual.facecount
                        != (profile.topology
                                == PolylineTopologyExport::Topology::PolygonMesh
                            || profile.topology
                                == PolylineTopologyExport::Topology::RectangularPolygonMesh
                            || profile.topology
                                == PolylineTopologyExport::Topology::Polyface
                            ? 2 : 0))
                    return fail("baseline topology header mismatch");
                if (profile.topology
                    == PolylineTopologyExport::Topology::Polyface) {
                    for (std::size_t i = 0; i < 5u; ++i) {
                        const auto& coordinate = actual.vertlist[i];
                        if (!coordinate || coordinate->handle == 0u
                            || coordinate->basePoint.x != 1.0 + i
                            || coordinate->basePoint.y != 2.0 + i
                            || coordinate->basePoint.z != 3.0 + i)
                            return fail("polyface coordinate-pool readback mismatch");
                    }
                    const auto& firstFace = actual.vertlist[5];
                    const auto& secondFace = actual.vertlist[6];
                    if (!firstFace || !secondFace
                        || (firstFace->flags & 128) == 0
                        || firstFace->vindex1 != -1
                        || firstFace->vindex2 != 2
                        || firstFace->vindex3 != -3
                        || firstFace->vindex4 != 0
                        || (secondFace->flags & 128) == 0
                        || secondFace->vindex1 != 2
                        || secondFace->vindex2 != -4
                        || secondFace->vindex3 != 5
                        || secondFace->vindex4 != 0)
                        return fail("polyface face indices/edge visibility mismatch");
                } else {
                    for (std::size_t i = 0; i < actual.vertlist.size(); ++i) {
                        const auto& vertex = actual.vertlist[i];
                        double expectedX = 1.0 + 3.0 * i;
                        double expectedY = 2.0 + 3.0 * i;
                        if (profile.topology
                                == PolylineTopologyExport::Topology::PolygonMesh
                            || profile.topology
                                == PolylineTopologyExport::Topology::RectangularPolygonMesh) {
                            const std::size_t columns =
                                profile.topology
                                    == PolylineTopologyExport::Topology::PolygonMesh
                                    ? 2u : 3u;
                            expectedX = 1.0 + static_cast<double>(i % columns);
                            expectedY = 2.0 + static_cast<double>(i / columns);
                        }
                        if (!vertex || vertex->handle == 0u
                            || vertex->basePoint.x != expectedX
                            || vertex->basePoint.y != expectedY
                            || vertex->basePoint.z != 3.0 + 3.0 * i)
                            return fail("coordinate-pool readback mismatch");
                        if (profile.topology
                                == PolylineTopologyExport::Topology::ThreeDimensionalWithIdentifiers
                            && vertex->identifier != (i == 0u ? 101 : 202))
                            return fail("AC1024+ VERTEX identifier readback mismatch");
                    }
                }
                if (!readBytes(output, cleanBytes) || cleanBytes.empty())
                    return fail("could not capture clean baseline bytes");
            }
            std::error_code removeError;
            std::filesystem::remove(output, removeError);

            {
                dxfRW codec(output.string().c_str());
                PolylineTopologyExport adapter(codec, profile.topology);
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || !adapter.written || !sourceUnchanged(adapter))
                    return fail("allocation calibration write failed");
            }
            if (allocationCount <= 0)
                return fail("calibration observed no allocations");

            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior)
                        return fail("could not seed destination sentinel");
                }
                dxfRW codec(output.string().c_str());
                PolylineTopologyExport adapter(codec, profile.topology);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version.first, binary);
                const std::size_t reached = allocationAttempts;
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                if (!injected || wrote
                    || reached != static_cast<std::size_t>(offset + 1)
                    || !readBytes(output, afterFailure)
                    || afterFailure != sentinel
                    || !sourceUnchanged(adapter) || hasStagedOutput(output))
                    return fail("injected failure changed caller or destination");

                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.written || !sourceUnchanged(adapter))
                    return fail("same-codec retry failed");
                std::string retryBytes;
                if (!readBytes(output, retryBytes) || retryBytes != cleanBytes)
                    return fail("retry bytes differ from clean baseline");
                PolylineTopologyReadback readback;
                dxfRW reader(output.string().c_str());
                if (!reader.read(&readback, false)
                    || readback.polylines.size() != 1u
                    || readback.polylines.front().flags != profile.parentFlags
                    || readback.polylines.front().vertlist.size()
                        != profile.vertexCount
                    || readback.polylines.front().vertexcount
                        != (profile.topology
                                == PolylineTopologyExport::Topology::PolygonMesh
                            ? 2
                            : profile.topology
                                == PolylineTopologyExport::Topology::RectangularPolygonMesh
                                ? 3
                                : profile.topology
                                    == PolylineTopologyExport::Topology::Polyface
                                    ? 5 : 0)
                    || readback.polylines.front().facecount
                        != (profile.topology
                                == PolylineTopologyExport::Topology::PolygonMesh
                            || profile.topology
                                == PolylineTopologyExport::Topology::RectangularPolygonMesh
                            || profile.topology
                                == PolylineTopologyExport::Topology::Polyface
                            ? 2 : 0))
                    return fail("retry typed readback mismatch");
                if (profile.topology
                        == PolylineTopologyExport::Topology::ThreeDimensionalWithIdentifiers
                    && (readback.polylines.front().vertlist[0]->identifier != 101
                        || readback.polylines.front().vertlist[1]->identifier != 202))
                    return fail("retry VERTEX identifier readback mismatch");
            }
            std::cout << version.second << ' ' << profile.name << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
        }
      }
    }
    return true;
}

bool runLegacyCompoundEntitiesSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "legacy compound entity allocation transaction: "
                  << message << '\n';
        return false;
    };
    std::error_code directoryError;
    if (!std::filesystem::create_directories(directory, directoryError)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const std::string sentinel = "prior legacy attributed drawing\n";
    const auto sourceUnchanged = [](const LegacyCompoundEntitiesExport& adapter) {
        if (adapter.polyline.handle != 0xDA30u
            || adapter.polyline.flags != 0
            || adapter.polyline.basePoint.x != 0.0
            || adapter.polyline.basePoint.y != 0.0
            || adapter.polyline.basePoint.z != 2.5
            || adapter.polyline.vertlist.size() != 2u
            || !adapter.polyline.vertlist[0] || !adapter.polyline.vertlist[1]
            || adapter.polyline.vertlist[0]->handle != 0xDA31u
            || adapter.polyline.vertlist[0]->basePoint.x != 19.0
            || adapter.polyline.vertlist[0]->basePoint.y != 20.0
            || adapter.polyline.vertlist[0]->bulge != 0.375
            || adapter.polyline.vertlist[1]->handle != 0xDA32u
            || adapter.polyline.vertlist[1]->basePoint.x != 22.0
            || adapter.polyline.vertlist[1]->basePoint.y != 24.0
            || adapter.insert.handle != 0xDA20u
            || adapter.insert.name != "LEGACY_ATTRIBUTED_INSERT_BLOCK"
            || !adapter.insert.isMInsert()
            || adapter.insert.colcount != 2 || adapter.insert.rowcount != 3
            || adapter.insert.colspace != 4.5 || adapter.insert.rowspace != 5.5
            || adapter.insert.attlist.size() != 2u)
            return false;
        for (unsigned i = 0; i < 2u; ++i) {
            const auto& ptr = adapter.insert.attlist[i];
            if (!ptr || ptr->handle != 0xDA21u + i
                || ptr->tag != (i == 0u ? "LEGACY_TAG_A" : "LEGACY_TAG_B")
                || ptr->text != (i == 0u ? "legacy value alpha" : "legacy value beta")
                || ptr->basePoint.x != 13.0 + i
                || ptr->basePoint.y != 14.0 + i
                || ptr->height != 2.0 + i || ptr->style != "STANDARD"
                || ptr->mtext)
                return false;
        }
        return true;
    };
    const auto readbackMatches = [](const std::filesystem::path& path) {
        dxfRW reader(path.string().c_str());
        Readback adapter;
        const bool read = reader.read(&adapter, false);
        if (!read || adapter.polyline3Count != 1u
            || adapter.polyline3.handle == 0u
            || adapter.polyline3.flags != 0
            || adapter.polyline3.basePoint.x != 0.0
            || adapter.polyline3.basePoint.y != 0.0
            || adapter.polyline3.basePoint.z != 2.5
            || adapter.polyline3.vertlist.size() != 2u
            || !adapter.polyline3.vertlist[0] || !adapter.polyline3.vertlist[1]
            || adapter.polyline3.vertlist[0]->handle == 0u
            || adapter.polyline3.vertlist[0]->handle == adapter.polyline3.handle
            || adapter.polyline3.vertlist[0]->basePoint.x != 19.0
            || adapter.polyline3.vertlist[0]->basePoint.y != 20.0
            || adapter.polyline3.vertlist[0]->bulge != 0.375
            || adapter.polyline3.vertlist[1]->handle == 0u
            || adapter.polyline3.vertlist[1]->handle == adapter.polyline3.handle
            || adapter.polyline3.vertlist[1]->handle
                == adapter.polyline3.vertlist[0]->handle
            || adapter.polyline3.vertlist[1]->basePoint.x != 22.0
            || adapter.polyline3.vertlist[1]->basePoint.y != 24.0
            || !adapter.polyline3.seqEndEntity
            || adapter.polyline3.seqEndEntity->handle == 0u
            || adapter.insertCount != 1u
            || adapter.insert.name != "LEGACY_ATTRIBUTED_INSERT_BLOCK"
            || !adapter.insert.isMInsert()
            || adapter.insert.colcount != 2 || adapter.insert.rowcount != 3
            || adapter.insert.colspace != 4.5 || adapter.insert.rowspace != 5.5
            || adapter.insert.attlist.size() != 2u) {
            std::cerr << "legacy compound readback read=" << read
                      << " error=" << reader.getError()
                      << " polylineCount=" << adapter.polyline3Count
                      << " polylineHandle=" << adapter.polyline3.handle
                      << " vertices=" << adapter.polyline3.vertlist.size()
                      << " insertCount=" << adapter.insertCount
                      << " attributes=" << adapter.insert.attlist.size()
                      << '\n';
            return false;
        }
        for (unsigned i = 0; i < 2u; ++i) {
            const auto& ptr = adapter.insert.attlist[i];
            if (!ptr || ptr->tag != (i == 0u ? "LEGACY_TAG_A" : "LEGACY_TAG_B")
                || ptr->text != (i == 0u ? "legacy value alpha" : "legacy value beta")
                || ptr->basePoint.x != 13.0 + i
                || ptr->basePoint.y != 14.0 + i
                || ptr->height != 2.0 + i || ptr->style != "STANDARD"
                || ptr->mtext)
                return false;
        }
        return true;
    };

    for (const DRW::Version version : {
             DRW::AC1014, DRW::AC1015, DRW::AC1018,
             DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
      const char* versionName = version == DRW::AC1014 ? "AC1014"
          : version == DRW::AC1015 ? "AC1015"
          : version == DRW::AC1018 ? "AC1018"
          : version == DRW::AC1021 ? "AC1021"
          : version == DRW::AC1024 ? "AC1024"
          : version == DRW::AC1027 ? "AC1027" : "AC1032";
      const auto output = directory
          / (std::string(versionName) + "-attributed-insert.dxf");
      for (const bool binary : {false, true}) {
        if (!clearStagedOutput(output))
            return fail("could not clear output before warm-up");
        {
            dxfRW codec(output.string().c_str());
            LegacyCompoundEntitiesExport adapter(codec);
            const bool wrote = codec.write(&adapter, version, binary);
            const bool unchanged = sourceUnchanged(adapter);
            const bool readback = wrote && readbackMatches(output);
            if (!wrote || !adapter.entitiesWritten || !unchanged || !readback) {
                std::cerr << versionName << " warm-up binary=" << binary
                          << " wrote=" << wrote
                          << " entities=" << adapter.entitiesWritten
                          << " unchanged=" << unchanged
                          << " readback=" << readback
                          << " error=" << codec.getError() << '\n';
                return fail("version warm-up or typed readback failed");
            }
        }
        std::error_code removeError;
        std::filesystem::remove(output, removeError);

        long allocationCount = 0;
        std::string expectedBytes;
        {
            dxfRW codec(output.string().c_str());
            LegacyCompoundEntitiesExport adapter(codec);
            armAllocationFailure(1000000000L);
            const bool wrote = codec.write(&adapter, version, binary);
            allocationCount = static_cast<long>(allocationAttempts);
            disarmAllocationFailure();
            if (!wrote || !adapter.entitiesWritten
                || !sourceUnchanged(adapter) || !readbackMatches(output)
                || !readBytes(output, expectedBytes))
                return fail("allocation calibration or readback failed");
        }
        if (allocationCount <= 0)
            return fail("calibration observed no allocations");

        for (long offset = 0; offset < allocationCount; ++offset) {
            {
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior)
                    return fail("could not seed destination sentinel");
            }
            dxfRW codec(output.string().c_str());
            LegacyCompoundEntitiesExport adapter(codec);
            armAllocationFailure(offset);
            const bool wrote = codec.write(&adapter, version, binary);
            const std::size_t reached = allocationAttempts;
            const bool injected = allocationFailed;
            disarmAllocationFailure();
            std::string afterFailure;
            if (!injected || wrote
                || reached != static_cast<std::size_t>(offset + 1)
                || !readBytes(output, afterFailure) || afterFailure != sentinel
                || !sourceUnchanged(adapter) || hasStagedOutput(output))
                return fail("injected failure changed caller or destination state");

            const bool retried = codec.write(&adapter, version, binary);
            std::string retryBytes;
            if (!retried || !adapter.entitiesWritten
                || !sourceUnchanged(adapter) || !readBytes(output, retryBytes)
                || retryBytes != expectedBytes || !readbackMatches(output)
                || hasStagedOutput(output))
                return fail("same-codec retry or typed readback failed");
        }
        std::cout << versionName << " standalone ATTRIB/SEQEND "
                  << (binary ? "Binary" : "ASCII")
                  << ": allocation offsets=" << allocationCount
                  << ", caller/destination rollback, retry/readback=PASS\n";
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
      }
    }
    return true;
}

bool runDimensionVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "DIMENSION version-matrix allocation transaction: "
                  << message << '\n';
        return false;
    };
    std::error_code directoryError;
    if (!std::filesystem::create_directories(directory, directoryError)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");

    const auto readbackMatches = [](const std::filesystem::path& path) {
        dxfRW reader(path.string().c_str());
        DimensionVersionReadback adapter;
        const bool read = reader.read(&adapter, false);
        const bool matches = read
            && adapter.alignedCount == 1u && adapter.linearCount == 1u
            && adapter.radialCount == 1u && adapter.diametricCount == 1u
            && adapter.angularCount == 1u && adapter.angular3pCount == 1u
            && adapter.ordinateCount == 1u
            && adapter.dynamicConstraintCount == 1u
            && adapter.legacyDynamicConstraintCount == 1u
            && adapter.genericDimensionCount == 1u
            && adapter.arcDimensionCount == 1u
            && adapter.largeRadialCount == 1u
            && adapter.aligned.handle != 0u
            && adapter.aligned.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.aligned.getDefPoint().x == 1.25
            && adapter.aligned.getDefPoint().y == 2.5
            && adapter.aligned.getDefPoint().z == 3.75
            && adapter.aligned.getTextPoint().x == 4.5
            && adapter.aligned.getTextPoint().y == 5.75
            && adapter.aligned.getText() == "version matrix aligned"
            && adapter.linear.handle != 0u
            && adapter.linear.handle != adapter.aligned.handle
            && adapter.linear.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.linear.getDef1Point().x == 10.0
            && adapter.linear.getDef1Point().y == 11.0
            && adapter.linear.getDef1Point().z == 12.0
            && adapter.linear.getDef2Point().x == 14.0
            && adapter.linear.getDef2Point().y == 16.0
            && adapter.linear.getDef2Point().z == 18.0
            && adapter.linear.getTextPoint().x == 12.0
            && adapter.linear.getTextPoint().y == 13.0
            && adapter.linear.getText() == "version matrix linear"
            && adapter.radial.handle != 0u
            && adapter.radial.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.radial.getDefPoint().x == 20.0
            && adapter.radial.getDefPoint().y == 21.0
            && adapter.radial.getDefPoint().z == 22.0
            && adapter.radial.getDiameterPoint().x == 22.0
            && adapter.radial.getLeaderLength() == 3.0
            && adapter.radial.getText() == "version matrix radial"
            && adapter.diametric.handle != 0u
            && adapter.diametric.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.diametric.getDefPoint().x == 30.0
            && adapter.diametric.getDiameter1Point().x == 32.0
            && adapter.diametric.getLeaderLength() == 4.0
            && adapter.diametric.getText() == "version matrix diametric"
            && adapter.angular.handle != 0u
            && adapter.angular.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.angular.getDefPoint().x == 41.0
            && adapter.angular.getFirstLine1().x == 40.0
            && adapter.angular.getFirstLine2().x == 41.0
            && adapter.angular.getSecondLine1().y == 41.0
            && adapter.angular.getSecondLine2().y == 41.0
            && adapter.angular.getDimPoint().x == 40.5
            && adapter.angular.getText() == "version matrix angular"
            && adapter.angular3p.handle != 0u
            && adapter.angular3p.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.angular3p.getDefPoint().x == 50.5
            && adapter.angular3p.getFirstLine().x == 50.0
            && adapter.angular3p.getSecondLine().x == 51.0
            && adapter.angular3p.getVertexPoint().y == 51.0
            && adapter.angular3p.getText() == "version matrix angular 3p"
            && adapter.ordinate.handle != 0u
            && adapter.ordinate.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.ordinate.getDefPoint().x == 60.0
            && adapter.ordinate.getDefPoint().y == 61.0
            && adapter.ordinate.getDefPoint().z == 62.0
            && adapter.ordinate.getFirstLine().x == 61.0
            && adapter.ordinate.getSecondLine().x == 64.0
            && adapter.ordinate.getText() == "version matrix ordinate"
            && adapter.dynamicConstraint.handle != 0u
            && adapter.dynamicConstraint.layer == "*ADSK_CONSTRAINTS"
            && adapter.dynamicConstraint.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.dynamicConstraint.getDefPoint().x == 70.0
            && adapter.dynamicConstraint.getDefPoint().y == 71.0
            && adapter.dynamicConstraint.getDefPoint().z == 72.0
            && adapter.dynamicConstraint.getText()
                == "version matrix dynamic constraint"
            && DxfDimensionDstyleTestAccess::matchesOverrides(
                adapter.dynamicConstraint)
            && adapter.legacyDynamicConstraint.handle != 0u
            && adapter.legacyDynamicConstraint.layer
                == "*ADSK_CONSTRAINTS"
            && adapter.legacyDynamicConstraint.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.legacyDynamicConstraint.getDefPoint().x == 80.0
            && adapter.legacyDynamicConstraint.getDefPoint().y == 81.0
            && adapter.legacyDynamicConstraint.getDefPoint().z == 82.0
            && adapter.legacyDynamicConstraint.getText()
                == "version matrix legacy constraint"
            && adapter.genericDimension.handle != 0u
            && adapter.genericDimension.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.genericDimension.getDefPoint().x == 85.0
            && adapter.genericDimension.getDefPoint().y == 86.0
            && adapter.genericDimension.getDefPoint().z == 87.0
            && adapter.genericDimension.getTextPoint().x == 85.5
            && adapter.genericDimension.getTextPoint().y == 86.5
            && adapter.genericDimension.getText()
                == "version matrix generic dimension"
            && adapter.arcDimension.handle != 0u
            && adapter.arcDimension.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.arcDimension.getArcDefPoint().x == 90.0
            && adapter.arcDimension.getArcDefPoint().y == 91.0
            && adapter.arcDimension.getArcDefPoint().z == 92.0
            && adapter.arcDimension.getExtLine1().x == 91.0
            && adapter.arcDimension.getExtLine2().y == 92.0
            && adapter.arcDimension.getArcCenter().x == 90.0
            && adapter.arcDimension.getLeaderPt1().x == 92.0
            && adapter.arcDimension.leaderPt2.x == 93.0
            && adapter.arcDimension.arcStartAngle == 0.25
            && adapter.arcDimension.arcEndAngle == 1.75
            && adapter.arcDimension.isPartial
            && adapter.arcDimension.hasLeader
            && adapter.arcDimension.getText()
                == "version matrix arc dimension"
            && adapter.largeRadial.handle != 0u
            && adapter.largeRadial.getStyle() == "DIM_MATRIX_STYLE"
            && adapter.largeRadial.getCenterPoint().x == 100.0
            && adapter.largeRadial.getCenterPoint().y == 101.0
            && adapter.largeRadial.getCenterPoint().z == 102.0
            && adapter.largeRadial.getChordPoint().x == 103.0
            && adapter.largeRadial.overrideCenterPoint.x == 100.0
            && adapter.largeRadial.jogPoint.x == 104.0
            && adapter.largeRadial.jogAngle == 0.375
            && adapter.largeRadial.getText()
                == "version matrix large radial";
        if (!matches) {
            std::cerr << "DIMENSION readback diagnostic read=" << read
                      << " error=" << reader.getError()
                      << " aligned=" << adapter.alignedCount
                      << " linear=" << adapter.linearCount
                      << " radial=" << adapter.radialCount
                      << " diametric=" << adapter.diametricCount
                      << " angular=" << adapter.angularCount
                      << " angular3p=" << adapter.angular3pCount
                      << " ordinate=" << adapter.ordinateCount
                      << " dynamic=" << adapter.dynamicConstraintCount
                      << " legacyDynamic="
                      << adapter.legacyDynamicConstraintCount
                      << " generic=" << adapter.genericDimensionCount
                      << " arcDimension=" << adapter.arcDimensionCount
                      << " largeRadial=" << adapter.largeRadialCount
                      << " alignedHandle=" << adapter.aligned.handle
                      << " alignedStyle=" << adapter.aligned.getStyle()
                      << " alignedDef=" << adapter.aligned.getDefPoint().x
                      << ',' << adapter.aligned.getDefPoint().y << ','
                      << adapter.aligned.getDefPoint().z
                      << " alignedTextPoint=" << adapter.aligned.getTextPoint().x
                      << ',' << adapter.aligned.getTextPoint().y
                      << " alignedText=" << adapter.aligned.getText()
                      << " linearHandle=" << adapter.linear.handle
                      << " linearStyle=" << adapter.linear.getStyle()
                      << " linearDef1=" << adapter.linear.getDef1Point().x
                      << ',' << adapter.linear.getDef1Point().y
                      << " linearDef2=" << adapter.linear.getDef2Point().x
                      << ',' << adapter.linear.getDef2Point().y
                      << " linearTextPoint=" << adapter.linear.getTextPoint().x
                      << ',' << adapter.linear.getTextPoint().y
                      << " linearText=" << adapter.linear.getText()
                      << " dynamicLayer=" << adapter.dynamicConstraint.layer
                      << " dynamicText=" << adapter.dynamicConstraint.getText()
                      << " dynamicOverrides="
                      << DxfDimensionDstyleTestAccess::matchesOverrides(
                             adapter.dynamicConstraint)
                      << " legacyLayer="
                      << adapter.legacyDynamicConstraint.layer
                      << " legacyText="
                      << adapter.legacyDynamicConstraint.getText();
            DxfDimensionDstyleTestAccess::printOverrides(
                adapter.dynamicConstraint);
            std::cerr << '\n';
        }
        return matches;
    };
    const std::array<std::pair<DRW::Version, const char*>, 7> versions{{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "prior DIMENSION version matrix bytes\n";

    for (const auto& target : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory / (std::string(target.second)
                + (binary ? "-dimension-matrix-binary.dxf"
                          : "-dimension-matrix-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear output before warm-up");
            {
                // Prime version-specific writer state before calibration;
                // otherwise a lazy first-use allocation is counted once in
                // the baseline but is absent from every injected retry.
                dxfRW codec(output.string().c_str());
                DimensionVersionExport adapter(codec);
                if (!codec.write(&adapter, target.first, binary)
                    || !adapter.written || !adapter.sourceUnchanged()
                    || !readbackMatches(output))
                    return fail("version/encoding warm-up failed");
            }
            if (!clearStagedOutput(output))
                return fail("could not clear warmed output");
            std::string expectedBytes;
            long allocationCount = 0;
            {
                dxfRW codec(output.string().c_str());
                DimensionVersionExport adapter(codec);
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, target.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || !adapter.written || !adapter.sourceUnchanged()
                    || !readbackMatches(output)
                    || !readBytes(output, expectedBytes)) {
                    std::cerr << target.second << " binary=" << binary
                              << " wrote=" << wrote
                              << " entities=" << adapter.written
                              << " unchanged=" << adapter.sourceUnchanged()
                              << " readback=" << readbackMatches(output)
                              << " error=" << codec.getError() << '\n';
                    return fail("warm-up or typed readback failed");
                }
            }
            if (allocationCount <= 0)
                return fail("calibration observed no allocations");

            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior)
                        return fail("could not seed destination sentinel");
                }
                dxfRW codec(output.string().c_str());
                DimensionVersionExport adapter(codec);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, target.first, binary);
                const std::size_t reached = allocationAttempts;
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                const bool destinationReadable = readBytes(output, afterFailure);
                const bool sourceUnchanged = adapter.sourceUnchanged();
                const bool stagedOutput = hasStagedOutput(output);
                if (!injected || wrote
                    || reached != static_cast<std::size_t>(offset + 1)
                    || !destinationReadable || afterFailure != sentinel
                    || !sourceUnchanged || stagedOutput) {
                    std::cerr << target.second << " binary=" << binary
                              << " offset=" << offset
                              << " injected=" << injected
                              << " wrote=" << wrote
                              << " reached=" << reached
                              << " destinationReadable=" << destinationReadable
                              << " destinationMatchesSentinel="
                              << (afterFailure == sentinel)
                              << " sourceUnchanged=" << sourceUnchanged
                              << " stagedOutput=" << stagedOutput << '\n';
                    return fail("injected failure changed caller or destination");
                }

                const bool retried = codec.write(&adapter, target.first, binary);
                std::string retryBytes;
                if (!retried || !adapter.written || !adapter.sourceUnchanged()
                    || !readBytes(output, retryBytes)
                    || retryBytes != expectedBytes || !readbackMatches(output)
                    || hasStagedOutput(output))
                    return fail("same-codec retry or typed readback failed");
            }
            std::cout << target.second << " DIMENSION subtypes/constraints "
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", caller/destination rollback, retry/readback=PASS\n";
            std::error_code removeError;
            std::filesystem::remove(output, removeError);
        }
    }
    return true;
}

bool runLongMTextSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "long UTF-8 MTEXT allocation transaction: "
                  << message << '\n';
        return false;
    };
    std::error_code directoryError;
    if (!std::filesystem::create_directories(directory, directoryError)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const std::string sentinel = "prior long MTEXT drawing bytes\n";
    const std::array<std::pair<DRW::Version, const char*>, 7> versions{{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    const auto sourceUnchanged = [](const LongMTextExport& adapter) {
        return adapter.mtext.handle == 0xDA10u
            && adapter.mtext.text == longMTextPayload()
            && adapter.mtext.basePoint.x == 12.0
            && adapter.mtext.basePoint.y == -4.0
            && adapter.mtext.basePoint.z == 3.0
            && adapter.mtext.height == 2.25
            && adapter.mtext.style == "STANDARD";
    };
    const auto readbackMatches = [](const std::filesystem::path& path) {
        dxfRW reader(path.string().c_str());
        Readback adapter;
        return reader.read(&adapter, false) && adapter.mtextCount == 1u
            && adapter.mtext.handle != 0u
            && adapter.mtext.text == longMTextPayload()
            && adapter.mtext.basePoint.x == 12.0
            && adapter.mtext.basePoint.y == -4.0
            && adapter.mtext.basePoint.z == 3.0
            && adapter.mtext.height == 2.25
            && adapter.mtext.style == "STANDARD";
    };

    for (const auto& versionProfile : versions) {
      const DRW::Version version = versionProfile.first;
      const std::string versionName = versionProfile.second;
      const auto output = directory / ("long-utf8-mtext-" + versionName + ".dxf");
      for (const bool binary : {false, true}) {
        if (!clearStagedOutput(output))
            return fail("could not clear output before warm-up");
        {
            dxfRW codec(output.string().c_str());
            LongMTextExport adapter(codec);
            if (!codec.write(&adapter, version, binary)
                || !adapter.entityWritten || !sourceUnchanged(adapter)
                || !readbackMatches(output))
                return fail((versionName + " warm-up or typed readback failed").c_str());
        }
        std::error_code removeError;
        std::filesystem::remove(output, removeError);

        long allocationCount = 0;
        std::string expectedBytes;
        {
            dxfRW codec(output.string().c_str());
            LongMTextExport adapter(codec);
            armAllocationFailure(1000000000L);
            const bool wrote = codec.write(&adapter, version, binary);
            allocationCount = static_cast<long>(allocationAttempts);
            disarmAllocationFailure();
            if (!wrote || !adapter.entityWritten || !sourceUnchanged(adapter)
                || !readbackMatches(output) || !readBytes(output, expectedBytes))
                return fail((versionName + " allocation calibration or readback failed").c_str());
        }
        if (allocationCount <= 0)
            return fail("calibration observed no allocations");

        for (long offset = 0; offset < allocationCount; ++offset) {
            {
                std::ofstream prior(output,
                                   std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior)
                    return fail("could not seed destination sentinel");
            }
            dxfRW codec(output.string().c_str());
            LongMTextExport adapter(codec);
            armAllocationFailure(offset);
            const bool wrote = codec.write(&adapter, version, binary);
            const std::size_t reached = allocationAttempts;
            const bool injected = allocationFailed;
            disarmAllocationFailure();
            std::string afterFailure;
            if (!injected || wrote
                || reached != static_cast<std::size_t>(offset + 1)
                || !readBytes(output, afterFailure) || afterFailure != sentinel
                || !sourceUnchanged(adapter) || hasStagedOutput(output))
                return fail((versionName + " injected failure changed caller or destination state").c_str());

            const bool retried = codec.write(&adapter, version, binary);
            std::string retryBytes;
            if (!retried || !adapter.entityWritten || !sourceUnchanged(adapter)
                || !readBytes(output, retryBytes) || retryBytes != expectedBytes
                || !readbackMatches(output) || hasStagedOutput(output))
                return fail((versionName + " same-codec retry did not reproduce typed output").c_str());
        }
        std::cout << versionName << " long UTF-8 MTEXT "
                  << (binary ? "Binary" : "ASCII")
                  << ": allocation offsets=" << allocationCount
                  << ", caller/destination rollback, retry/readback=PASS\n";
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
      }
    }
    return true;
}

bool runMLeaderVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](DRW::Version version, bool binary,
                         const char* message) {
        std::cerr << "MULTILEADER " << static_cast<int>(version)
                  << (binary ? " Binary: " : " ASCII: ") << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return false;

    const auto makeLeader = [] {
        DRW_MLeader value;
        value.handle = 0xEA10u;
        value.styleContentType = 2u;
        value.landingDistance = 2.5;
        value.defaultArrowHeadSize = 1.25;
        value.context.overallScale = 1.5;
        value.context.hasTextContents = true;
        value.context.textLabel = "version matrix MULTILEADER text";
        value.context.contentBasePoint = DRW_Coord{2.0, 3.0, 4.0};
        value.context.textLocation = DRW_Coord{5.0, 6.0, 7.0};
        value.context.textHeight = 2.0;
        DRW_MLeaderRoot root;
        root.connectionPoint = DRW_Coord{1.0, 2.0, 3.0};
        root.direction = DRW_Coord{0.0, 1.0, 0.0};
        root.leaderIndex = 2;
        root.landingDistance = 3.5;
        DRW_MLeaderLeaderLine line;
        line.points = {DRW_Coord{1.0, 2.0, 3.0},
                       DRW_Coord{4.0, 5.0, 6.0}};
        line.segmentIndex = 1;
        line.leaderLineIndex = 3;
        line.leaderType = 1;
        root.leaderLines.push_back(std::move(line));
        value.context.roots.push_back(std::move(root));
        return value;
    };
    const auto sameLeader = [](const DRW_MLeader& actual,
                               const DRW_MLeader& expected,
                               bool compareHandle) {
        if ((compareHandle && actual.handle != expected.handle)
            || actual.styleContentType != expected.styleContentType
            || actual.landingDistance != expected.landingDistance
            || actual.defaultArrowHeadSize != expected.defaultArrowHeadSize
            || actual.context.overallScale != expected.context.overallScale
            || actual.context.hasTextContents
                != expected.context.hasTextContents
            || actual.context.textLabel != expected.context.textLabel
            || actual.context.contentBasePoint.x
                != expected.context.contentBasePoint.x
            || actual.context.contentBasePoint.y
                != expected.context.contentBasePoint.y
            || actual.context.contentBasePoint.z
                != expected.context.contentBasePoint.z
            || actual.context.textLocation.x != expected.context.textLocation.x
            || actual.context.textLocation.y != expected.context.textLocation.y
            || actual.context.textLocation.z != expected.context.textLocation.z
            || actual.context.textHeight != expected.context.textHeight
            || actual.context.roots.size() != expected.context.roots.size())
            return false;
        for (std::size_t i = 0; i < actual.context.roots.size(); ++i) {
            const auto& a = actual.context.roots[i];
            const auto& e = expected.context.roots[i];
            if (a.isContentValid != e.isContentValid
                || a.unknown291 != e.unknown291
                || a.connectionPoint.x != e.connectionPoint.x
                || a.connectionPoint.y != e.connectionPoint.y
                || a.connectionPoint.z != e.connectionPoint.z
                || a.direction.x != e.direction.x
                || a.direction.y != e.direction.y
                || a.direction.z != e.direction.z
                || a.leaderIndex != e.leaderIndex
                || a.landingDistance != e.landingDistance
                || a.leaderLines.size() != e.leaderLines.size())
                return false;
            for (std::size_t j = 0; j < a.leaderLines.size(); ++j) {
                const auto& al = a.leaderLines[j];
                const auto& el = e.leaderLines[j];
                if (al.points.size() != el.points.size()
                    || al.segmentIndex != el.segmentIndex
                    || al.leaderLineIndex != el.leaderLineIndex
                    || al.leaderType != el.leaderType)
                    return false;
                for (std::size_t k = 0; k < al.points.size(); ++k) {
                    if (al.points[k].x != el.points[k].x
                        || al.points[k].y != el.points[k].y
                        || al.points[k].z != el.points[k].z)
                        return false;
                }
            }
        }
        return true;
    };
    class MLeaderExport final : public dx_iface {
    public:
        MLeaderExport(dxfRW& codec, DRW_MLeader value)
            : output(codec), leader(std::move(value)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeEntities() override { emitted = output.writeMultiLeader(&leader); }
        bool finalizeDxfWrite() override { return emitted; }
        dxfRW& output;
        dx_data storage;
        DRW_MLeader leader;
        bool emitted = false;
    };
    class MLeaderReadback final : public dx_iface {
    public:
        MLeaderReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addMLeader(const DRW_MLeader* value) override {
            if (value != nullptr) {
                leader = *value;
                seen = true;
            }
        }
        dx_data storage;
        DRW_MLeader leader;
        bool seen = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version version) {
        dxfRW reader(path.string().c_str());
        MLeaderReadback probe;
        return reader.read(&probe, true)
            && reader.getSourceVersion() == version && probe.seen
            && sameLeader(probe.leader, makeLeader(), false);
    };
    const std::array<std::pair<DRW::Version, const char*>, 4> versions = {{
        {DRW::AC1021, "AC1021"}, {DRW::AC1024, "AC1024"},
        {DRW::AC1027, "AC1027"}, {DRW::AC1032, "AC1032"}}};
    const auto output = directory / "mleader-version-transaction.dxf";
    const std::string sentinel = "prior MULTILEADER destination\n";
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            if (!clearStagedOutput(output))
                return fail(version.first, binary,
                            "could not clear stale staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                std::ofstream prior(output,
                    std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior.good())
                    return fail(version.first, binary,
                                "could not seed calibration destination");
            }
            {
                dxfRW codec(output.string().c_str());
                MLeaderExport adapter(codec, makeLeader());
                armAllocationFailure(1000000000L);
                const bool written = codec.write(&adapter, version.first,
                                                  binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                const bool bytesRead = readBytes(output, expectedBytes);
                const bool readback = bytesRead
                    && readbackMatches(output, version.first);
                if (!written || !adapter.emitted || allocationCount <= 0
                    || !bytesRead || !readback) {
                    std::cerr << "  write=" << written
                              << " callback=" << adapter.emitted
                              << " allocations=" << allocationCount
                              << " bytes=" << bytesRead
                              << " readback=" << readback
                              << " error=" << codec.getError() << '\n';
                    return fail(version.first, binary,
                                "clean write or typed readback failed");
                }
            }
            long failureCount = 0;
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail(version.first, binary,
                                    "could not seed destination");
                }
                dxfRW codec(output.string().c_str());
                MLeaderExport adapter(codec, makeLeader());
                const DRW_MLeader original = adapter.leader;
                armAllocationFailure(offset);
                const bool written = codec.write(&adapter, version.first,
                                                  binary);
                const long attempts = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                std::string afterFailure;
                const bool callerPreserved =
                    sameLeader(adapter.leader, original, true);
                const bool destinationPreserved = readBytes(output, afterFailure)
                    && afterFailure == sentinel;
                const bool stagingPreserved = hasStagedOutput(output);
                if (!allocationFailed) {
                    std::string boundaryBytes;
                    if (!written || !adapter.emitted || !callerPreserved
                        || !readBytes(output, boundaryBytes)
                        || boundaryBytes != expectedBytes
                        || !readbackMatches(output, version.first)
                        || stagingPreserved)
                        return fail(version.first, binary,
                                    "unfaulted allocation boundary changed output");
                    break;
                }
                if (!allocationFailed || written
                    || attempts != offset + 1
                    || !callerPreserved || !destinationPreserved
                    || stagingPreserved) {
                    std::cerr << "  offset=" << offset
                              << " failed=" << allocationFailed
                              << " write=" << written
                              << " callback=" << adapter.emitted
                              << " attempts=" << attempts
                              << " caller=" << callerPreserved
                              << " destination=" << destinationPreserved
                              << " staged=" << stagingPreserved << '\n';
                    return fail(version.first, binary,
                                "injected failure did not roll back");
                }
                ++failureCount;
                const bool retried = codec.write(&adapter, version.first,
                                                  binary);
                std::string retryBytes;
                if (!retried || !adapter.emitted
                    || !sameLeader(adapter.leader, original, true)
                    || !readBytes(output, retryBytes)
                    || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first)
                    || hasStagedOutput(output))
                    return fail(version.first, binary,
                                "same-codec retry/readback failed");
            }
            std::cout << "MULTILEADER " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": injected allocation offsets=" << failureCount
                      << ", rollback/retry/readback=PASS\n";
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
        }
    }
    for (const bool binary : {false, true}) {
        {
            std::ofstream prior(output,
                std::ios::binary | std::ios::trunc);
            prior << sentinel;
            if (!prior.good())
                return fail(DRW::AC1018, binary,
                            "could not seed minimum-version destination");
        }
        dxfRW codec(output.string().c_str());
        MLeaderExport adapter(codec, makeLeader());
        const DRW_MLeader original = adapter.leader;
        if (codec.write(&adapter, DRW::AC1018, binary) || adapter.emitted
            || !sameLeader(adapter.leader, original, true))
            return fail(DRW::AC1018, binary,
                        "pre-R2010 target was not atomically refused");
        std::string afterRefusal;
        if (!readBytes(output, afterRefusal) || afterRefusal != sentinel)
            return fail(DRW::AC1018, binary,
                        "minimum-version refusal replaced destination");
        if (!codec.write(&adapter, DRW::AC1021, binary) || !adapter.emitted
            || !readbackMatches(output, DRW::AC1021))
            return fail(DRW::AC1021, binary,
                        "same-codec retry at minimum supported version failed");
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    return true;
}

bool runLeaderVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](DRW::Version version, bool binary,
                         const char* message) {
        std::cerr << "LEADER " << static_cast<int>(version)
                  << (binary ? " Binary: " : " ASCII: ") << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return false;
    const auto makeLeader = [] {
        DRW_Leader value;
        value.handle = 0xEA20u;
        value.style = "STANDARD";
        value.arrow = 0;
        value.leadertype = 1;
        value.flag = 2;
        value.textheight = 2.25;
        value.textwidth = 4.5;
        value.coloruse = 5;
        value.offsetblock = DRW_Coord{0.25, 0.5, 0.75};
        value.extrusionPoint = DRW_Coord{0.0, 0.0, 1.0};
        value.vertnum = 3;
        value.vertexlist = {
            std::make_shared<DRW_Coord>(DRW_Coord{1.0, 2.0, 3.0}),
            std::make_shared<DRW_Coord>(DRW_Coord{4.0, 5.0, 6.0}),
            std::make_shared<DRW_Coord>(DRW_Coord{7.0, 8.0, 9.0})};
        return value;
    };
    const auto sameLeader = [](const DRW_Leader& actual,
                               const DRW_Leader& expected,
                               bool compareHandle) {
        if ((compareHandle && actual.handle != expected.handle)
            || actual.style != expected.style || actual.arrow != expected.arrow
            || actual.leadertype != expected.leadertype
            || actual.flag != expected.flag || actual.hookline != expected.hookline
            || actual.hookflag != expected.hookflag
            || actual.textheight != expected.textheight
            || actual.textwidth != expected.textwidth
            || actual.vertnum != expected.vertnum
            || actual.coloruse != expected.coloruse
            || actual.annotHandle != expected.annotHandle
            || actual.offsetblock.x != expected.offsetblock.x
            || actual.offsetblock.y != expected.offsetblock.y
            || actual.offsetblock.z != expected.offsetblock.z
            || actual.offsettext.x != expected.offsettext.x
            || actual.offsettext.y != expected.offsettext.y
            || actual.offsettext.z != expected.offsettext.z
            || actual.extrusionPoint.x != expected.extrusionPoint.x
            || actual.extrusionPoint.y != expected.extrusionPoint.y
            || actual.extrusionPoint.z != expected.extrusionPoint.z
            || actual.horizdir.x != expected.horizdir.x
            || actual.horizdir.y != expected.horizdir.y
            || actual.horizdir.z != expected.horizdir.z
            || actual.vertexlist.size() != expected.vertexlist.size())
            return false;
        for (std::size_t i = 0; i < actual.vertexlist.size(); ++i) {
            if (!actual.vertexlist[i] || !expected.vertexlist[i]
                || actual.vertexlist[i]->x != expected.vertexlist[i]->x
                || actual.vertexlist[i]->y != expected.vertexlist[i]->y
                || actual.vertexlist[i]->z != expected.vertexlist[i]->z)
                return false;
        }
        return true;
    };
    class LeaderExport final : public dx_iface {
    public:
        LeaderExport(dxfRW& codec, DRW_Leader value)
            : output(codec), leader(std::move(value)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
            DRW_Dimstyle standard;
            standard.handle = 0xEA21u;
            standard.name = "STANDARD";
            storage.dimStyles.push_back(std::move(standard));
        }
        void writeEntities() override { emitted = output.writeLeader(&leader); }
        bool finalizeDxfWrite() override { return emitted; }
        dxfRW& output;
        dx_data storage;
        DRW_Leader leader;
        bool emitted = false;
    };
    class LeaderReadback final : public dx_iface {
    public:
        LeaderReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addLeader(const DRW_Leader* value) override {
            if (value != nullptr) {
                leader = *value;
                seen = true;
            }
        }
        dx_data storage;
        DRW_Leader leader;
        bool seen = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version version) {
        dxfRW reader(path.string().c_str());
        LeaderReadback probe;
        return reader.read(&probe, true)
            && reader.getSourceVersion() == version && probe.seen
            && sameLeader(probe.leader, makeLeader(), false);
    };
    const std::array<std::pair<DRW::Version, const char*>, 7> versions = {{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    const auto output = directory / "leader-version-transaction.dxf";
    const std::string sentinel = "prior LEADER destination\n";
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            if (!clearStagedOutput(output))
                return fail(version.first, binary,
                            "could not clear stale staging files");
            long allocationCount = 0;
            long failureCount = 0;
            std::string expectedBytes;
            {
                std::ofstream prior(output,
                    std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior.good())
                    return fail(version.first, binary,
                                "could not seed calibration destination");
            }
            {
                dxfRW codec(output.string().c_str());
                LeaderExport adapter(codec, makeLeader());
                armAllocationFailure(1000000000L);
                const bool written = codec.write(&adapter, version.first,
                                                  binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!written || !adapter.emitted || allocationCount <= 0
                    || !readBytes(output, expectedBytes)
                    || !readbackMatches(output, version.first))
                    return fail(version.first, binary,
                                "clean write or typed readback failed");
            }
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail(version.first, binary,
                                    "could not seed destination");
                }
                dxfRW codec(output.string().c_str());
                LeaderExport adapter(codec, makeLeader());
                const DRW_Leader original = adapter.leader;
                armAllocationFailure(offset);
                const bool written = codec.write(&adapter, version.first,
                                                  binary);
                const long attempts = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!allocationFailed) {
                    std::string boundaryBytes;
                    if (!written || !adapter.emitted
                        || !sameLeader(adapter.leader, original, true)
                        || !readBytes(output, boundaryBytes)
                        || boundaryBytes != expectedBytes
                        || !readbackMatches(output, version.first)
                        || hasStagedOutput(output))
                        return fail(version.first, binary,
                                    "unfaulted allocation boundary changed output");
                    break;
                }
                std::string afterFailure;
                if (written || attempts != offset + 1
                    || !sameLeader(adapter.leader, original, true)
                    || !readBytes(output, afterFailure)
                    || afterFailure != sentinel || hasStagedOutput(output))
                    return fail(version.first, binary,
                                "injected failure did not roll back");
                ++failureCount;
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.emitted
                    || !sameLeader(adapter.leader, original, true))
                    return fail(version.first, binary,
                                "same-codec retry failed");
                std::string retryBytes;
                if (!readBytes(output, retryBytes)
                    || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first)
                    || hasStagedOutput(output))
                    return fail(version.first, binary,
                                "retry bytes/readback failed");
            }
            std::cout << "LEADER " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": injected allocation offsets=" << failureCount
                      << ", rollback/retry/readback=PASS\n";
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
        }
    }
    for (const bool binary : {false, true}) {
        {
            std::ofstream prior(output,
                std::ios::binary | std::ios::trunc);
            prior << sentinel;
            if (!prior.good())
                return fail(DRW::AC1009, binary,
                            "could not seed unsupported-version destination");
        }
        dxfRW codec(output.string().c_str());
        LeaderExport adapter(codec, makeLeader());
        const DRW_Leader original = adapter.leader;
        if (codec.write(&adapter, DRW::AC1009, binary) || adapter.emitted
            || !sameLeader(adapter.leader, original, true))
            return fail(DRW::AC1009, binary,
                        "R12 target was not atomically refused");
        std::string afterRefusal;
        if (!readBytes(output, afterRefusal) || afterRefusal != sentinel)
            return fail(DRW::AC1009, binary,
                        "unsupported-version refusal replaced destination");
        if (!codec.write(&adapter, DRW::AC1014, binary) || !adapter.emitted
            || !readbackMatches(output, DRW::AC1014))
            return fail(DRW::AC1014, binary,
                        "same-codec retry at minimum supported version failed");
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    return true;
}
}
