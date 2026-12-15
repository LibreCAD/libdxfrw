#line 8473 "tests/wave1_tests.cpp"
namespace {
void testDimensionAssociationGraphClosure(TestContext& t) {
    const auto readAssociationTargets = [&t](const std::string& bytes,
                                              bool binary,
                                              std::uint32_t expectedDimension,
                                              std::uint32_t expectedOsnap,
                                              std::uint32_t expectedIntersection,
                                              const std::string& expectedXref,
                                              const std::string& expectedIntersectionXref) {
        std::istringstream input(bytes);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
        bool inAssociation = false;
        std::uint32_t dimension = 0;
        std::vector<std::uint32_t> osnaps;
        std::vector<std::uint32_t> intersections;
        std::string xref;
        std::string intersectionXref;
        int code = 0;
        while (reader->readRec(&code)) {
            if (code == 0) {
                inAssociation = reader->getString() == "DIMASSOC";
            } else if (inAssociation && code == 100) {
                inAssociation = reader->getString() == "AcDbDimAssoc";
            } else if (inAssociation && code == 330) {
                dimension = reader->getHandleString();
            } else if (inAssociation && code == 331) {
                osnaps.push_back(reader->getHandleString());
            } else if (inAssociation && code == 332) {
                intersections.push_back(reader->getHandleString());
            } else if (inAssociation && code == 301) {
                xref = reader->getString();
            } else if (inAssociation && code == 302) {
                intersectionXref = reader->getString();
            }
        }
        t.expect(dimension == expectedDimension
                     && osnaps == std::vector<std::uint32_t>{expectedOsnap}
                     && intersections
                         == (expectedIntersection == 0
                                 ? std::vector<std::uint32_t>{}
                                 : std::vector<std::uint32_t>{
                                       expectedIntersection})
                     && xref == expectedXref
                     && intersectionXref == expectedIntersectionXref,
                 "DIMASSOC writes final identities for every emitted graph edge");
    };

    for (const bool binary : {false, true}) {
        {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));

            DRW_DimLinear dimension;
            dimension.handle = 0x220u;
            DRW_Line geometry;
            geometry.handle = 0x330u;
            DRW_Line intersectionGeometry;
            intersectionGeometry.handle = 0x340u;
            const bool entitiesWritten = owner.writeDimension(&dimension)
                && owner.writeLine(&geometry)
                && owner.writeLine(&intersectionGeometry);
            t.expect(entitiesWritten,
                     "DIMASSOC graph test emits dimension and both geometry entities first");
            if (!entitiesWritten)
                continue;

            const std::uint32_t emittedDimension =
                owner.m_writingContext.sourceHandleToMintedMap.at(0x220u);
            const std::uint32_t emittedGeometry =
                owner.m_writingContext.sourceHandleToMintedMap.at(0x330u);
            const std::uint32_t emittedIntersection =
                owner.m_writingContext.sourceHandleToMintedMap.at(0x340u);
            DRW_DimensionAssociation association;
            association.handle = 0x203u;
            association.m_dimensionHandle = 0x220u;
            association.m_associativityFlags = 1;
            DRW_DimensionAssociationOsnapRef ref;
            ref.m_className = "AcDbOsnapPointRef";
            ref.m_hasObjectOsnapType = true;
            ref.m_objectOsnapType = 6u;
            ref.m_objectHandle = 0x330u;
            ref.m_hasIntersectionObjectHandle = true;
            ref.m_intersectionObjectHandle = 0x340u;
            ref.m_hasXrefObjectHandleString = true;
            ref.m_xrefObjectHandleString = "XREF_MAIN_A1";
            ref.m_hasIntersectionXrefObjectHandleString = true;
            ref.m_intersectionXrefObjectHandleString = "XREF_INTERSECTION_B2";
            association.m_osnapRefs.push_back(ref);
            t.expect(owner.writeDimensionAssociation(&association),
                     "DIMASSOC accepts main and intersection references to emitted entities");
            readAssociationTargets(output.str(), binary,
                                   emittedDimension, emittedGeometry,
                                   emittedIntersection, "XREF_MAIN_A1",
                                   "XREF_INTERSECTION_B2");
        }

        for (const bool missingDimension : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            DRW_Line emittedGeometry;
            emittedGeometry.handle = 0x330u;
            const bool entityWritten = owner.writeLine(&emittedGeometry);
            t.expect(entityWritten,
                     "DIMASSOC negative test starts with a valid emitted entity");
            if (!entityWritten)
                continue;
            const std::string prefix = output.str();
            DRW_DimensionAssociation association;
            association.handle = 0x203u;
            association.m_dimensionHandle = missingDimension ? 0x440u : 0u;
            association.m_associativityFlags = 1;
            DRW_DimensionAssociationOsnapRef ref;
            ref.m_className = "AcDbOsnapPointRef";
            ref.m_objectHandle = missingDimension ? 0x330u : 0x440u;
            association.m_osnapRefs.push_back(ref);
            t.expect(!owner.writeDimensionAssociation(&association)
                         && output.str() == prefix,
                     missingDimension
                         ? "DIMASSOC rejects an unemitted dimension target atomically"
                         : "DIMASSOC rejects an unemitted osnap target atomically");
        }

        {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            DRW_DimLinear dimension;
            dimension.handle = 0x220u;
            DRW_Line geometry;
            geometry.handle = 0x330u;
            const bool entitiesWritten = owner.writeDimension(&dimension)
                && owner.writeLine(&geometry);
            t.expect(entitiesWritten,
                     "DIMASSOC missing-intersection test emits its other graph edges");
            if (!entitiesWritten)
                continue;
            const std::string prefix = output.str();
            DRW_DimensionAssociation association;
            association.handle = 0x203u;
            association.m_dimensionHandle = 0x220u;
            association.m_associativityFlags = 1u;
            DRW_DimensionAssociationOsnapRef ref;
            ref.m_className = "AcDbOsnapPointRef";
            ref.m_objectOsnapType = 6u;
            ref.m_objectHandle = 0x330u;
            ref.m_hasIntersectionObjectHandle = true;
            ref.m_intersectionObjectHandle = 0x440u;
            association.m_osnapRefs.push_back(ref);
            t.expect(!owner.writeDimensionAssociation(&association)
                         && output.str() == prefix,
                     "DIMASSOC rejects an unemitted intersection target atomically");
        }

        {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            const std::uint32_t planned = owner.preallocateEntityHandle(0x220u);
            DRW_Line emittedGeometry;
            emittedGeometry.handle = 0x330u;
            const bool entityWritten = owner.writeLine(&emittedGeometry);
            t.expect(planned != 0 && entityWritten,
                     "DIMASSOC planned-target test sets up a nonempty graph");
            if (!entityWritten)
                continue;
            const std::string prefix = output.str();
            DRW_DimensionAssociation association;
            association.handle = 0x203u;
            association.m_dimensionHandle = 0x220u;
            association.m_associativityFlags = 1;
            DRW_DimensionAssociationOsnapRef ref;
            ref.m_className = "AcDbOsnapPointRef";
            ref.m_objectHandle = 0x330u;
            association.m_osnapRefs.push_back(ref);
            t.expect(!owner.writeDimensionAssociation(&association)
                         && output.str() == prefix,
                     "DIMASSOC does not treat a preallocated handle as emitted");
        }

        {
            std::ostringstream output;
            std::uint32_t redirectedOutput = 0;
            std::uint32_t redirectedDimension = 0;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setReferenceResolver(
                [&redirectedOutput, &redirectedDimension](
                    std::uint32_t source) {
                if (source == 0x440u)
                    return redirectedOutput;
                if (source == 0x220u)
                    return redirectedDimension;
                return source;
            });
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            DRW_DimLinear dimension;
            dimension.handle = 0x220u;
            DRW_Line geometry;
            geometry.handle = 0x330u;
            const bool entitiesWritten = owner.writeDimension(&dimension)
                && owner.writeLine(&geometry);
            t.expect(entitiesWritten,
                     "DIMASSOC resolver test emits its redirected target");
            if (!entitiesWritten)
                continue;
            redirectedDimension =
                owner.m_writingContext.sourceHandleToMintedMap.at(0x220u);
            redirectedOutput =
                owner.m_writingContext.sourceHandleToMintedMap.at(0x330u);
            DRW_DimensionAssociation association;
            association.handle = 0x203u;
            association.m_dimensionHandle = 0x220u;
            association.m_associativityFlags = 1;
            DRW_DimensionAssociationOsnapRef ref;
            ref.m_className = "AcDbOsnapPointRef";
            ref.m_objectHandle = 0x440u;
            association.m_osnapRefs.push_back(ref);
            t.expect(owner.writeDimensionAssociation(&association),
                     "DIMASSOC accepts resolver redirects to emitted entities");
            readAssociationTargets(
                output.str(), binary, redirectedDimension, redirectedOutput,
                0u, "", "");
        }

        {
            std::ostringstream output;
            std::uint32_t emittedDimension = 0;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setReferenceResolver([&emittedDimension](std::uint32_t source) {
                if (source == 0x220u)
                    return emittedDimension;
                return source == 0x440u ? std::uint32_t{0x555u} : source;
            });
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            DRW_DimLinear dimension;
            dimension.handle = 0x220u;
            DRW_Line geometry;
            geometry.handle = 0x330u;
            const bool entitiesWritten = owner.writeDimension(&dimension)
                && owner.writeLine(&geometry);
            t.expect(entitiesWritten,
                     "DIMASSOC unresolved-resolver test emits graph entities");
            if (!entitiesWritten)
                continue;
            emittedDimension =
                owner.m_writingContext.sourceHandleToMintedMap.at(0x220u);
            const std::string prefix = output.str();
            DRW_DimensionAssociation association;
            association.handle = 0x203u;
            association.m_dimensionHandle = 0x220u;
            association.m_associativityFlags = 1;
            DRW_DimensionAssociationOsnapRef ref;
            ref.m_className = "AcDbOsnapPointRef";
            ref.m_objectHandle = 0x440u;
            association.m_osnapRefs.push_back(ref);
            t.expect(!owner.writeDimensionAssociation(&association)
                         && output.str() == prefix,
                     "DIMASSOC rejects a resolver identity outside the emitted graph");
        }
    }
}

std::vector<std::string> numericWireProjection(const std::string& bytes,
                                                bool binary, bool& ended,
                                                DxfClassifierProfile profile =
                                                    DxfClassifierProfile::StandaloneSafe) {
    std::istringstream input(bytes);
    std::unique_ptr<dxfReader> reader;
    if (binary)
        reader = std::make_unique<dxfReaderBinary>(&input);
    else
        reader = std::make_unique<dxfReaderAscii>(&input);
    reader->setClassifierProfile(profile);
    std::vector<std::string> result;
    int code = 0;
    ended = false;
    while (reader->readRec(&code)) {
        std::ostringstream value;
        value << code << ':';
        switch (reader->type) {
        case dxfReader::INT32:
        case dxfReader::BOOL: value << reader->getInt32(); break;
        case dxfReader::INT64: value << reader->getInt64(); break;
        case dxfReader::DOUBLE: value << std::hexfloat << reader->getDouble(); break;
        case dxfReader::STRING:
        case dxfReader::BINARY: value << reader->getString(); break;
        default: return {};
        }
        result.push_back(value.str());
        if (code == 0 && reader->getString() == "WIRE_END") {
            ended = true;
            break;
        }
    }
    return result;
}

template<class HandleText>
void verifyAssociativeDependencyWireMatrix(
        TestContext& t, const std::map<std::uint32_t, std::uint32_t>& remap,
        const HandleText& handleText) {
    for (const bool binary : {false, true}) {
        for (const char* name : {"ACDBASSOCDEPENDENCY",
                                 "ACDBASSOCVALUEDEPENDENCY",
                                 "ACDBASSOCGEOMDEPENDENCY"}) {
            for (unsigned nameState = 0; nameState != 3; ++nameState) {
                for (unsigned flags = 0; flags != 16; ++flags) {
                    std::ostringstream output(
                        std::ios::out | std::ios::binary);
                    dxfRW owner("");
                    owner.version = DRW::AC1024;
                    owner.binFile = binary;
                    owner.setHandleRemap(remap);
                    if (binary)
                        owner.writer = std::make_unique<dxfWriterBinary>(
                            &output);
                    else
                        owner.writer = std::make_unique<dxfWriterAscii>(
                            &output);

                    DRW_AssociativeObject dependency(name);
                    dependency.handle = 0x100u;
                    dependency.parentHandle = 0x101u;
                    dependency.m_classVersion = 3u;
                    dependency.m_status = -7;
                    dependency.m_dependencyFieldsParsed = true;
                    dependency.m_dependencyWireComplete = true;
                    dependency.m_dependencyIsRead = (flags & 1u) != 0u;
                    dependency.m_dependencyIsWrite = (flags & 2u) != 0u;
                    dependency.m_dependencyIsAttachedToObject =
                        (flags & 4u) != 0u;
                    dependency.m_dependencyIsDelegatingToOwningAction =
                        (flags & 8u) != 0u;
                    dependency.m_dependencyOrder = -2;
                    dependency.m_dependencyNamePresent = nameState != 0u;
                    if (nameState == 2u)
                        dependency.m_dependencyName = "dependency-name";
                    dependency.m_dependencyHandle = 0x102u;
                    dependency.m_readDependencyHandle = 0x103u;
                    dependency.m_dependencyNodeHandle = 0x104u;
                    dependency.m_writeDependencyHandle = 0x104u;
                    dependency.m_dependencyBodyHandle = 0x105u;
                    dependency.m_dependencyBodyId = -9;
                    const bool geomDependency =
                        std::string(name) == "ACDBASSOCGEOMDEPENDENCY";
                    if (geomDependency) {
                        dependency.m_geomDependencyFieldsParsed = true;
                        dependency.m_geomClassVersion = 0;
                        dependency.m_geomEnabled = (flags & 1u) != 0u;
                        dependency.m_geomPersistentSubentityClassName =
                            "AcDbAssocSingleEdgePersSubentId";
                        dependency.m_geomDependentOnCompoundObject =
                            (flags & 2u) != 0u;
                    }
                    const bool valueDependency = std::string(name)
                        == "ACDBASSOCVALUEDEPENDENCY";
                    const bool realValueDependency = valueDependency
                        && nameState == 1u;
                    if (valueDependency) {
                        dependency.m_valueDependencyFieldsParsed = true;
                        dependency.m_valueDependencyClassVersion = 0;
                        dependency.m_valueDependencyValueCode =
                            realValueDependency ? 40 : 90;
                        dependency.m_valueDependencyValueKind = realValueDependency
                            ? DRW_AssociativeObject::EvalVariantKind::Real
                            : DRW_AssociativeObject::EvalVariantKind::Int32;
                        dependency.m_valueDependencyValueReal = 1.5;
                        dependency.m_valueDependencyValueInt32 = 42;
                    }

                    const bool wrote =
                        owner.writeAssociativeDependency(&dependency)
                        && owner.writer->writeString(0, "WIRE_END");
                    bool ended = false;
                    const auto tags = numericWireProjection(
                        output.str(), binary, ended);
                    std::vector<std::string> expected{
                        std::string("0:") + name,
                        "5:" + handleText(0x3E8u),
                        "330:" + handleText(0x3E9u),
                        "100:AcDbAssocDependency", "90:3", "90:-7",
                        std::string("290:") + ((flags & 1u) ? "1" : "0"),
                        std::string("290:") + ((flags & 2u) ? "1" : "0"),
                        std::string("290:") + ((flags & 4u) ? "1" : "0"),
                        std::string("290:") + ((flags & 8u) ? "1" : "0"),
                        "90:-2", "330:" + handleText(0x3EAu),
                        std::string("290:") + (nameState != 0u ? "1" : "0")};
                    if (nameState != 0u)
                        expected.push_back(nameState == 1u
                            ? "1:" : "1:dependency-name");
                    expected.insert(expected.end(), {
                        "330:" + handleText(0x3EBu),
                        "330:" + handleText(0x3ECu),
                        "360:" + handleText(0x3EDu), "90:-9"});
                    if (valueDependency) {
                        expected.insert(expected.end(), {
                            "100:AcDbAssocValueDependency", "90:0",
                            "1:"});
                        expected.push_back(realValueDependency
                            ? "40:0x1.8p+0" : "90:42");
                    }
                    if (geomDependency) {
                        expected.insert(expected.end(), {
                            "100:AcDbAssocGeomDependency", "90:0",
                            std::string("290:")
                                + ((flags & 1u) ? "1" : "0"),
                            "100:AcDbAssocPersSubentId",
                            "1:AcDbAssocSingleEdgePersSubentId",
                            std::string("290:")
                                + ((flags & 2u) ? "1" : "0")});
                    }
                    expected.push_back("0:WIRE_END");
                    t.expect(wrote && ended && tags == expected,
                             "AC1024 associative dependency fields survive ASCII/binary wire readback");
                }
            }
        }
    }
}

void testAssociativeDependencyWriter(TestContext& t) {
    const auto handleText = [](std::uint32_t handle) {
        std::ostringstream value;
        value << std::uppercase << std::hex << handle;
        return value.str();
    };
    const auto remap = std::map<std::uint32_t, std::uint32_t>{
        {0x100u, 0x3E8u}, {0x101u, 0x3E9u}, {0x102u, 0x3EAu},
        {0x103u, 0x3EBu}, {0x104u, 0x3ECu}, {0x105u, 0x3EDu}};
    DRW_Class baseDependencyClass;
    DRW_Class valueDependencyClass;
    dxfRW classProbe("");
    t.expect(classProbe.dxfClassForRecordName(
                 "ACDBASSOCDEPENDENCY", baseDependencyClass)
                 && baseDependencyClass.className == "AcDbAssocDependency"
                 && baseDependencyClass.proxyFlag == 1025
                 && classProbe.dxfClassForRecordName(
                     "ACDBASSOCVALUEDEPENDENCY", valueDependencyClass)
                 && valueDependencyClass.className
                     == "AcDbAssocValueDependency"
                 && valueDependencyClass.proxyFlag == 1025,
             "associative dependency classes match independent source metadata");

    verifyAssociativeDependencyWireMatrix(t, remap, handleText);

    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW owner("");
        owner.version = DRW::AC1024;
        owner.binFile = binary;
        owner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        DRW_AssociativeObject edge("ACDBASSOCGEOMDEPENDENCY");
        edge.handle = 0x100u;
        edge.parentHandle = 0x101u;
        edge.m_dependencyFieldsParsed = true;
        edge.m_dependencyWireComplete = true;
        edge.m_geomDependencyFieldsParsed = true;
        edge.m_geomClassVersion = 0;
        edge.m_geomEnabled = true;
        edge.m_geomPersistentSubentityClassName =
            "AcDbAssocEdgePersSubentId";
        edge.m_geomPersistentSubentityFieldsParsed = true;
        edge.m_geomPersistentSubentityClassVersion = 2;
        edge.m_geomPersistentSubentityIndex1 = 1234;
        edge.m_geomPersistentSubentityIndex2 = 5678;
        edge.m_geomDependentOnCompoundObject = true;

        const bool wrote = owner.writeAssociativeDependency(&edge)
            && owner.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        const std::vector<std::string> expectedTail{
            "100:AcDbAssocGeomDependency", "90:0", "290:1",
            "100:AcDbAssocPersSubentId",
            "1:AcDbAssocEdgePersSubentId", "90:2", "90:1234",
            "90:5678", "290:1", "0:WIRE_END"};
        const auto tailMatches = [&]() {
            if (tags.size() < expectedTail.size())
                return false;
            return std::equal(expectedTail.begin(), expectedTail.end(),
                              tags.end()
                                  - static_cast<std::ptrdiff_t>(expectedTail.size()));
        };
        t.expect(wrote && ended && tailMatches(),
                 binary
                     ? "Edge persistent-subentity typed fields serialize in binary DXF"
                     : "Edge persistent-subentity typed fields serialize in ASCII DXF");
        if (!binary && wrote) {
            std::ostringstream record(std::ios::out | std::ios::binary);
            dxfRW recordWriter("");
            recordWriter.version = DRW::AC1024;
            recordWriter.writer = std::make_unique<dxfWriterAscii>(&record);
            const auto roundtripHandle =
                static_cast<std::uint64_t>(
                    std::chrono::steady_clock::now()
                        .time_since_epoch().count());
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-assoc-edge-roundtrip-"
                   + std::to_string(roundtripHandle) + ".dxf");
            const bool wroteRecord =
                recordWriter.writeAssociativeDependency(&edge);
            const std::string drawing =
                "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1024\n"
                "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
                + record.str() + "0\nENDSEC\n0\nEOF\n";
            bool roundtrip = false;
            if (wroteRecord && !record.str().empty()) {
                std::ofstream file(path, std::ios::binary);
                if (file) {
                    file.write(drawing.data(),
                               static_cast<std::streamsize>(drawing.size()));
                    file.close();
                    dx_iface importer;
                    dx_data decoded;
                    roundtrip = file.good()
                        && importer.fileImport(path.string(), &decoded, false)
                        && decoded.associativeObjects.size() == 1u
                        && decoded.associativeObjects.front()
                               .m_geomPersistentSubentityFieldsParsed
                        && decoded.associativeObjects.front()
                               .m_geomPersistentSubentityClassVersion == 2
                        && decoded.associativeObjects.front()
                               .m_geomPersistentSubentityIndex1 == 1234
                        && decoded.associativeObjects.front()
                               .m_geomPersistentSubentityIndex2 == 5678;
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            }
            t.expect(roundtrip,
                     "Edge persistent-subentity writer output is retained by typed DXF re-import");
        }
    }

    DRW_AssociativeObject missingEdgeFields("ACDBASSOCGEOMDEPENDENCY");
    missingEdgeFields.handle = 0x100u;
    missingEdgeFields.m_dependencyFieldsParsed = true;
    missingEdgeFields.m_dependencyWireComplete = true;
    missingEdgeFields.m_geomDependencyFieldsParsed = true;
    missingEdgeFields.m_geomPersistentSubentityClassName =
        "AcDbAssocEdgePersSubentId";
    std::ostringstream missingEdgeOutput;
    dxfRW missingEdgeWriter("");
    missingEdgeWriter.version = DRW::AC1024;
    missingEdgeWriter.writer = std::make_unique<dxfWriterAscii>(
        &missingEdgeOutput);
    t.expect(!missingEdgeWriter.writeAssociativeDependency(
                 &missingEdgeFields)
                 && missingEdgeOutput.str().empty(),
             "Edge persistent-subentity output refuses missing typed indices atomically");

    DRW_AssociativeObject mismatchedSingleEdge(
        "ACDBASSOCGEOMDEPENDENCY");
    mismatchedSingleEdge.handle = 0x100u;
    mismatchedSingleEdge.m_dependencyFieldsParsed = true;
    mismatchedSingleEdge.m_dependencyWireComplete = true;
    mismatchedSingleEdge.m_geomDependencyFieldsParsed = true;
    mismatchedSingleEdge.m_geomPersistentSubentityClassName =
        "AcDbAssocSingleEdgePersSubentId";
    mismatchedSingleEdge.m_geomPersistentSubentityFieldsParsed = true;
    mismatchedSingleEdge.m_geomPersistentSubentityIndex1 = 1;
    std::ostringstream mismatchedSingleEdgeOutput;
    dxfRW mismatchedSingleEdgeWriter("");
    mismatchedSingleEdgeWriter.version = DRW::AC1024;
    mismatchedSingleEdgeWriter.writer = std::make_unique<dxfWriterAscii>(
        &mismatchedSingleEdgeOutput);
    t.expect(!mismatchedSingleEdgeWriter.writeAssociativeDependency(
                 &mismatchedSingleEdge)
                 && mismatchedSingleEdgeOutput.str().empty(),
             "SingleEdge output refuses mismatched Edge index fields without output");

    const auto rejectedWithoutOutput = [](DRW::Version version,
                                          DRW_AssociativeObject dependency) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = version;
        owner.writer = std::make_unique<dxfWriterAscii>(&output);
        return !owner.writeAssociativeDependency(&dependency)
            && output.str().empty();
    };
    DRW_AssociativeObject incomplete("ACDBASSOCDEPENDENCY");
    incomplete.handle = 0x200u;
    t.expect(rejectedWithoutOutput(DRW::AC1024, incomplete),
             "partial associative dependency prefix refuses atomically");

    DRW_AssociativeObject incompleteWire("ACDBASSOCVALUEDEPENDENCY");
    incompleteWire.handle = 0x201u;
    incompleteWire.m_dependencyFieldsParsed = true;
    t.expect(rejectedWithoutOutput(DRW::AC1024, incompleteWire),
             "unaccounted associative dependency suffix refuses atomically");

    DRW_AssociativeObject unsupportedVersion("ACDBASSOCDEPENDENCY");
    unsupportedVersion.handle = 0x200u;
    unsupportedVersion.m_dependencyFieldsParsed = true;
    unsupportedVersion.m_dependencyWireComplete = true;
    t.expect(rejectedWithoutOutput(DRW::AC1027, unsupportedVersion),
             "unqualified associative dependency target version refuses atomically");

    DRW_AssociativeObject unsupportedClass("ACDBASSOCACTION");
    unsupportedClass.handle = 0x200u;
    unsupportedClass.m_dependencyFieldsParsed = true;
    unsupportedClass.m_dependencyWireComplete = true;
    t.expect(rejectedWithoutOutput(DRW::AC1024, unsupportedClass),
             "unqualified associative class refuses atomically");

    DRW_AssociativeObject unsupportedGeom("ACDBASSOCGEOMDEPENDENCY");
    unsupportedGeom.handle = 0x200u;
    unsupportedGeom.m_dependencyFieldsParsed = true;
    unsupportedGeom.m_dependencyWireComplete = true;
    unsupportedGeom.m_geomDependencyFieldsParsed = true;
    unsupportedGeom.m_geomClassVersion = 1;
    unsupportedGeom.m_geomPersistentSubentityClassName =
        "AcDbAssocSingleEdgePersSubentId";
    t.expect(rejectedWithoutOutput(DRW::AC1024, unsupportedGeom),
             "unqualified geometry-dependency subclass version refuses atomically");

    DRW_AssociativeObject geomRetry("ACDBASSOCGEOMDEPENDENCY");
    geomRetry.handle = 0x220u;
    geomRetry.m_dependencyFieldsParsed = true;
    geomRetry.m_dependencyWireComplete = true;
    geomRetry.m_geomDependencyFieldsParsed = true;
    geomRetry.m_geomPersistentSubentityClassName =
        "AcDbAssocSingleEdgePersSubentId";
    const bool invalidGeomEedAdded = geomRetry.addExtData(
        std::make_unique<DRW_Variant>(1004, UTF8STRING("not-binary")));
    std::ostringstream failedGeomOutput;
    dxfRW failedGeomWriter("");
    failedGeomWriter.version = DRW::AC1024;
    failedGeomWriter.writer = std::make_unique<dxfWriterAscii>(
        &failedGeomOutput);
    const bool geomRollback = invalidGeomEedAdded
        && !failedGeomWriter.writeAssociativeDependency(&geomRetry)
        && failedGeomOutput.str().empty()
        && geomRetry.handle == 0x220u
        && failedGeomWriter.m_writingContext
               .sourceHandleToMintedMap.empty();
    geomRetry.clearExtData();
    std::ostringstream retryGeomOutput;
    dxfRW retryGeomWriter("");
    retryGeomWriter.version = DRW::AC1024;
    retryGeomWriter.writer = std::make_unique<dxfWriterAscii>(
        &retryGeomOutput);
    const bool geomRetryWorked =
        retryGeomWriter.writeAssociativeDependency(&geomRetry)
        && retryGeomOutput.str().find(
            "AcDbAssocSingleEdgePersSubentId") != std::string::npos;
    t.expect(geomRollback && geomRetryWorked,
             "late geometry-dependency EED failure rolls back output and identity, then permits corrected retry");

    DRW_AssociativeObject inconsistentAlias("ACDBASSOCDEPENDENCY");
    inconsistentAlias.handle = 0x200u;
    inconsistentAlias.m_dependencyFieldsParsed = true;
    inconsistentAlias.m_dependencyWireComplete = true;
    inconsistentAlias.m_dependencyNodeHandle = 0x202u;
    inconsistentAlias.m_writeDependencyHandle = 0x203u;
    t.expect(rejectedWithoutOutput(DRW::AC1024, inconsistentAlias),
             "conflicting historical node-handle alias refuses atomically");

    DRW_AssociativeObject unresolvedReference("ACDBASSOCDEPENDENCY");
    unresolvedReference.handle = 0x200u;
    unresolvedReference.m_dependencyFieldsParsed = true;
    unresolvedReference.m_dependencyWireComplete = true;
    unresolvedReference.m_dependencyHandle = 0x201u;
    std::ostringstream unresolvedOutput;
    dxfRW unresolvedWriter("");
    unresolvedWriter.version = DRW::AC1024;
    unresolvedWriter.setReferenceResolver([](std::uint32_t) {
        return std::uint32_t{0};
    });
    unresolvedWriter.writer = std::make_unique<dxfWriterAscii>(
        &unresolvedOutput);
    t.expect(!unresolvedWriter.writeAssociativeDependency(
                 &unresolvedReference)
                 && unresolvedOutput.str().empty()
                 && unresolvedReference.handle == 0x200u,
             "unresolved dependency reference rolls back record and source identity");

    DRW_AssociativeObject rollbackRetry("ACDBASSOCVALUEDEPENDENCY");
    rollbackRetry.handle = 0x210u;
    rollbackRetry.parentHandle = 0u;
    rollbackRetry.m_dependencyFieldsParsed = true;
    rollbackRetry.m_dependencyWireComplete = true;
    rollbackRetry.m_valueDependencyFieldsParsed = true;
    rollbackRetry.m_valueDependencyClassVersion = 0;
    rollbackRetry.m_valueDependencyValueCode = 90;
    rollbackRetry.m_valueDependencyValueKind =
        DRW_AssociativeObject::EvalVariantKind::Int32;
    rollbackRetry.m_valueDependencyValueInt32 = 42;
    rollbackRetry.m_dependencyNamePresent = true;
    rollbackRetry.m_dependencyName = "retry-name";
    const bool badExtDataAdded = rollbackRetry.addExtData(
        std::make_unique<DRW_Variant>(1004, UTF8STRING("not-binary")));
    std::ostringstream failedOutput;
    dxfRW failedWriter("");
    failedWriter.version = DRW::AC1024;
    failedWriter.writer = std::make_unique<dxfWriterAscii>(&failedOutput);
    const bool lateFailureRolledBack = badExtDataAdded
        && !failedWriter.writeAssociativeDependency(&rollbackRetry)
        && failedOutput.str().empty()
        && rollbackRetry.handle == 0x210u
        && rollbackRetry.m_dependencyName == "retry-name";
    rollbackRetry.clearExtData();
    std::ostringstream correctedOutput;
    dxfRW correctedWriter("");
    correctedWriter.version = DRW::AC1024;
    correctedWriter.writer = std::make_unique<dxfWriterAscii>(
        &correctedOutput);
    const bool sameObjectRetry =
        correctedWriter.writeAssociativeDependency(&rollbackRetry)
        && correctedWriter.writer->writeString(0, "WIRE_END");
    t.expect(lateFailureRolledBack && sameObjectRetry
                 && correctedOutput.str().find("retry-name")
                     != std::string::npos,
             "late EED failure rolls back bytes and permits corrected same-object retry");

    // Correcting a rejected model on a fresh writer succeeds; no failure state
    // or bytes from the refused attempt can leak into the retry output.
    DRW_AssociativeObject corrected("ACDBASSOCDEPENDENCY");
    corrected.handle = 0x200u;
    corrected.parentHandle = 0u;
    corrected.m_dependencyFieldsParsed = true;
    corrected.m_dependencyWireComplete = true;
    corrected.m_dependencyNamePresent = false;
    std::ostringstream retryOutput;
    dxfRW retryWriter("");
    retryWriter.version = DRW::AC1024;
    retryWriter.writer = std::make_unique<dxfWriterAscii>(&retryOutput);
    bool wroteRetry = retryWriter.writeAssociativeDependency(&corrected)
        && retryWriter.writer->writeString(0, "WIRE_END");
    bool retryEnded = false;
    const auto retryTags = numericWireProjection(
        retryOutput.str(), false, retryEnded);
    t.expect(wroteRetry && retryEnded
                 && std::find(retryTags.begin(), retryTags.end(), "290:0")
                     != retryTags.end()
                 && std::find_if(retryTags.begin(), retryTags.end(),
                        [](const std::string& tag) {
                            return tag.rfind("1:", 0) == 0;
                        }) == retryTags.end(),
             "corrected associative dependency retry emits absent name without stale data");
}

void testAssociativeNetworkWriter(TestContext& t) {
    const auto handleText = [](std::uint32_t handle) {
        std::ostringstream value;
        value << std::uppercase << std::hex << handle;
        return value.str();
    };
    const std::array<std::pair<const char*, const char*>, 5>
        witnessedAssociativeClasses{{
            {"ACDBASSOCNETWORK", "AcDbAssocNetwork"},
            {"ACDBASSOC2DCONSTRAINTGROUP", "AcDbAssoc2dConstraintGroup"},
            {"ACDBASSOCGEOMDEPENDENCY", "AcDbAssocGeomDependency"},
            {"ACDBASSOCDEPENDENCY", "AcDbAssocDependency"},
            {"ACDBASSOCVARIABLE", "AcDbAssocVariable"}}};
    bool classRowsMatch = true;
    for (const auto& expectedClass : witnessedAssociativeClasses) {
        DRW_Class actualClass;
        classRowsMatch = classRowsMatch
            && dxfRW::dxfClassForRecordName(expectedClass.first, actualClass)
            && actualClass.recName == expectedClass.first
            && actualClass.className == expectedClass.second
            && actualClass.appName == "ObjectDBX Classes"
            && actualClass.proxyFlag == 1025
            && actualClass.entityFlag == 0;
    }
    t.expect(classRowsMatch,
             "AC1024 associative network family CLASS rows match source and independent peer flags");
    DRW_Class dependencyBodyClass;
    t.expect(dxfRW::dxfClassForRecordName(
                 "ACDBASSOCDIMDEPENDENCYBODY", dependencyBodyClass)
                 && dependencyBodyClass.recName
                     == "ACDBASSOCDIMDEPENDENCYBODY"
                 && dependencyBodyClass.className
                     == "AcDbAssocDimDependencyBody"
                 && dependencyBodyClass.proxyFlag == 1153
                 && dependencyBodyClass.entityFlag == 0,
             "AC1024 dimension dependency-body CLASS row matches its source metadata");
    const auto makeNetwork = []() {
        DRW_AssociativeObject network("ACDBASSOCNETWORK");
        network.handle = 0x9BDu;
        network.parentHandle = 0x9BCu;
        network.reactorHandles = {0x9BCu};
        network.m_classVersion = 1u;
        network.m_geometryStatus = 0;
        network.m_owningNetworkHandle = 0x6E9u;
        network.m_actionBodyHandle = 0u;
        network.m_actionIndex = 4;
        network.m_maxDependencyIndex = 0;
        network.m_networkVersion = 0;
        network.m_networkActionIndex = 3;
        network.m_networkFieldsParsed = true;
        network.m_actions = {{true, 0x9AEu}, {true, 0x9ADu},
                             {true, 0x9BAu}};
        DRW_AssociativePrefixStatus action;
        action.m_kind = DRW_AssociativePrefixStatus::Kind::AcDbAssocAction;
        action.m_status = DRW_AssociativePrefixStatus::ParseStatus::Complete;
        action.m_classVersion = 1u;
        action.m_decodedHandleCount = 2u;
        DRW_AssociativePrefixStatus net;
        net.m_kind = DRW_AssociativePrefixStatus::Kind::AcDbAssocNetwork;
        net.m_status = DRW_AssociativePrefixStatus::ParseStatus::Complete;
        net.m_classVersion = 1u;
        net.m_decodedHandleCount = 3u;
        net.m_decodedCountValue = 3;
        network.m_prefixStatuses = {action, net};
        return network;
    };
    const std::map<std::uint32_t, std::uint32_t> remap{
        {0x9BDu, 0x3E8u}, {0x9BCu, 0x3E9u}, {0x6E9u, 0x3EAu},
        {0x9AEu, 0x3EBu}, {0x9ADu, 0x3ECu}, {0x9BAu, 0x3EDu}};

    for (const bool binary : {false, true}) {
        for (const bool includeSoftAction : {false, true}) {
            DRW_AssociativeObject network = makeNetwork();
            if (includeSoftAction)
                network.m_actions[1].m_isOwned = false;
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW owner("");
            owner.version = DRW::AC1024;
            owner.binFile = binary;
            owner.setHandleRemap(remap);
            if (binary)
                owner.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                owner.writer = std::make_unique<dxfWriterAscii>(&output);

            const bool wrote = owner.writeAssociativeNetwork(&network)
                && owner.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(
                output.str(), binary, ended);
            const std::vector<std::string> expected{
                "0:ACDBASSOCNETWORK", "5:3E8",
                "102:{ACAD_REACTORS", "330:3E9", "102:}",
                "330:3E9", "100:AcDbAssocAction", "90:1", "90:0",
                "330:3EA", "360:0", "90:4", "90:0", "90:0",
                "100:AcDbAssocNetwork", "90:0", "90:3", "90:3",
                "360:3EB",
                includeSoftAction ? "330:3EC" : "360:3EC",
                "360:3ED", "90:0", "0:WIRE_END"};
            t.expect(wrote && ended && tags == expected,
                     "AC1024 associative network matches independent field order and remaps owner/reactor/action handles in ASCII and Binary");
        }
    }

    DRW_AssociativeObject withEed = makeNetwork();
    const bool eedAdded = withEed.addExtData(
            std::make_unique<DRW_Variant>(1001, "ASSOC_META"))
        && withEed.addExtData(
            std::make_unique<DRW_Variant>(1000, "network-eed"));
    std::ostringstream eedOutput;
    dxfRW eedWriter("");
    eedWriter.version = DRW::AC1024;
    eedWriter.writer = std::make_unique<dxfWriterAscii>(&eedOutput);
    const bool eedWritten = eedWriter.writeAssociativeNetwork(&withEed)
        && eedWriter.writer->writeString(0, "WIRE_END");
    bool eedEnded = false;
    const auto eedTags = numericWireProjection(
        eedOutput.str(), false, eedEnded);
    t.expect(eedAdded && eedWritten && eedEnded
                 && std::find(eedTags.begin(), eedTags.end(),
                              "1001:ASSOC_META") != eedTags.end()
                 && std::find(eedTags.begin(), eedTags.end(),
                              "1000:network-eed") != eedTags.end(),
             "associative network writer retains extended data after the network body");

    const auto rejectedWithoutOutput = [](DRW::Version version,
                                          DRW_AssociativeObject network) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = version;
        owner.writer = std::make_unique<dxfWriterAscii>(&output);
        return !owner.writeAssociativeNetwork(&network)
            && output.str().empty();
    };
    DRW_AssociativeObject incomplete = makeNetwork();
    incomplete.m_prefixStatuses[1].m_status =
        DRW_AssociativePrefixStatus::ParseStatus::Partial;
    t.expect(rejectedWithoutOutput(DRW::AC1024, incomplete),
             "partial associative network prefix refuses atomically");
    DRW_AssociativeObject unsupportedVersion = makeNetwork();
    unsupportedVersion.m_networkVersion = 1;
    t.expect(rejectedWithoutOutput(DRW::AC1024, unsupportedVersion),
             "unqualified AC1024 associative network version refuses atomically");
    DRW_AssociativeObject unsupportedDxfVersion = makeNetwork();
    t.expect(rejectedWithoutOutput(DRW::AC1027, unsupportedDxfVersion),
             "unqualified associative network output version refuses atomically");
    DRW_AssociativeObject unsupportedAppData = makeNetwork();
    unsupportedAppData.appData = {{DRW_Variant(102, "APP_META")}};
    t.expect(rejectedWithoutOutput(DRW::AC1024, unsupportedAppData),
             "unqualified associative network APPDATA profile refuses atomically");

    bool unresolvedRollback = true;
    for (const std::uint32_t missingHandle :
         {std::uint32_t{0x9BCu}, std::uint32_t{0x6E9u},
          std::uint32_t{0x9AEu}}) {
        DRW_AssociativeObject unresolved = makeNetwork();
        std::ostringstream unresolvedOutput;
        dxfRW unresolvedWriter("");
        unresolvedWriter.version = DRW::AC1024;
        unresolvedWriter.setReferenceResolver(
            [missingHandle](std::uint32_t source) {
                return source == missingHandle ? std::uint32_t{0} : source;
            });
        unresolvedWriter.writer = std::make_unique<dxfWriterAscii>(
            &unresolvedOutput);
        unresolvedRollback = unresolvedRollback
            && !unresolvedWriter.writeAssociativeNetwork(&unresolved)
            && unresolvedOutput.str().empty()
            && unresolved.handle == 0x9BDu
            && unresolvedWriter.m_writingContext.sourceHandleToMintedMap.empty();
    }
    t.expect(unresolvedRollback,
             "unresolved associative network reference rolls back bytes and source identity");

    DRW_AssociativeObject retry = makeNetwork();
    const bool invalidEedAdded = retry.addExtData(
        std::make_unique<DRW_Variant>(1004, UTF8STRING("not-binary")));
    std::ostringstream failedOutput;
    dxfRW failedWriter("");
    failedWriter.version = DRW::AC1024;
    failedWriter.writer = std::make_unique<dxfWriterAscii>(&failedOutput);
    const bool lateFailureRolledBack = invalidEedAdded
        && !failedWriter.writeAssociativeNetwork(&retry)
        && failedOutput.str().empty()
        && retry.handle == 0x9BDu
        && failedWriter.m_writingContext.sourceHandleToMintedMap.empty();
    retry.clearExtData();
    std::ostringstream retryOutput;
    dxfRW correctedWriter("");
    correctedWriter.version = DRW::AC1024;
    correctedWriter.writer = std::make_unique<dxfWriterAscii>(&retryOutput);
    const bool correctedRetry =
        correctedWriter.writeAssociativeNetwork(&retry)
        && correctedWriter.writer->writeString(0, "WIRE_END");
    t.expect(lateFailureRolledBack && correctedRetry
                 && retryOutput.str().find("ACDBASSOCNETWORK")
                     != std::string::npos,
             "late associative network EED failure rolls back and permits corrected retry on the same object");
}

void testAssociativeVariableWriter(TestContext& t) {
    const auto makeVariable = [](std::int32_t valueCode) {
        DRW_AssociativeObject variable("ACDBASSOCVARIABLE");
        variable.handle = 0xA001u;
        variable.parentHandle = 0xA002u;
        variable.reactorHandles = {0xA003u};
        variable.m_classVersion = 1u;
        variable.m_geometryStatus = 0;
        variable.m_owningNetworkHandle = 0xA004u;
        variable.m_actionBodyHandle = 0u;
        variable.m_actionIndex = 6;
        variable.m_maxDependencyIndex = 0;
        variable.m_associativeVariableFieldsParsed = true;
        variable.m_associativeVariableWireComplete = true;
        variable.m_variableOwnedDependenciesParsed = true;
        variable.m_variableClassVersion = 2;
        variable.m_variableName = "BOLTHOLE";
        variable.m_variableExpression = "1";
        variable.m_variableEvaluator = "AcDbCalc:1.0";
        variable.m_variableDescription.clear();
        variable.m_variableValueParsed = true;
        variable.m_variableValueCode = valueCode;
        variable.m_variableHasT78 = false;
        variable.m_variableT78.clear();
        variable.m_variableB290 = false;
        if (valueCode == 40) {
            variable.m_variableValueKind =
                DRW_AssociativeObject::EvalVariantKind::Real;
            variable.m_variableValueReal = 3.5;
        } else {
            variable.m_variableValueKind =
                DRW_AssociativeObject::EvalVariantKind::Int32;
            variable.m_variableValueInt32 = 7;
        }
        DRW_AssociativePrefixStatus action;
        action.m_kind = DRW_AssociativePrefixStatus::Kind::AcDbAssocAction;
        action.m_status =
            DRW_AssociativePrefixStatus::ParseStatus::Complete;
        action.m_classVersion = 1u;
        action.m_decodedHandleCount = 2u;
        action.m_decodedCountValue = 0;
        DRW_AssociativePrefixStatus body;
        body.m_kind = DRW_AssociativePrefixStatus::Kind::AcDbAssocVariable;
        body.m_status = DRW_AssociativePrefixStatus::ParseStatus::Complete;
        body.m_classVersion = 2u;
        body.m_decodedValueCount = 10u;
        body.m_decodedCountValue = 0;
        variable.m_prefixStatuses = {action, body};
        return variable;
    };
    const std::map<std::uint32_t, std::uint32_t> remap{
        {0xA001u, 0x401u}, {0xA002u, 0x402u},
        {0xA003u, 0x403u}, {0xA004u, 0x404u}};

    DRW_Class variableClass;
    dxfRW classProbe("");
    t.expect(classProbe.dxfClassForRecordName(
                 "ACDBASSOCVARIABLE", variableClass)
                 && variableClass.className == "AcDbAssocVariable"
                 && variableClass.proxyFlag == 1025
                 && variableClass.entityFlag == 0,
             "associative variable CLASS row matches the source metadata");

    for (const bool binary : {false, true}) {
        for (const std::int32_t valueCode : {40, 90}) {
            DRW_AssociativeObject variable = makeVariable(valueCode);
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW owner("");
            owner.version = DRW::AC1024;
            owner.binFile = binary;
            owner.setHandleRemap(remap);
            if (binary)
                owner.writer = std::make_unique<dxfWriterBinary>(&output);
            else
                owner.writer = std::make_unique<dxfWriterAscii>(&output);

            const bool wrote = owner.writeAssociativeVariable(&variable)
                && owner.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(output.str(), binary,
                                                    ended);
            std::vector<std::string> expected{
                "0:ACDBASSOCVARIABLE", "5:401",
                "102:{ACAD_REACTORS", "330:403", "102:}",
                "330:402", "100:AcDbAssocAction", "90:1", "90:0",
                "330:404", "360:0", "90:6", "90:0", "90:0",
                "100:AcDbAssocVariable", "90:2", "1:BOLTHOLE",
                "1:1", "1:AcDbCalc:1.0", "1:",
                "70:" + std::to_string(valueCode)};
            expected.push_back(valueCode == 40
                                   ? "40:0x1.cp+1" : "90:7");
            expected.insert(expected.end(), {"290:0", "1:", "290:0",
                                              "0:WIRE_END"});
            t.expect(wrote && ended && tags == expected,
                     "AC1024 associative variable emits exact real/int32 fields and remaps owner/reactor/network handles in ASCII and Binary");
        }
    }

    const auto rejectedWithoutOutput = [](DRW::Version version,
                                          DRW_AssociativeObject variable) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = version;
        owner.writer = std::make_unique<dxfWriterAscii>(&output);
        return !owner.writeAssociativeVariable(&variable)
            && output.str().empty();
    };
    DRW_AssociativeObject partial = makeVariable(40);
    partial.m_associativeVariableWireComplete = false;
    t.expect(rejectedWithoutOutput(DRW::AC1024, partial),
             "associative variable with an unclassified body suffix refuses atomically");
    DRW_AssociativeObject unsupportedValue = makeVariable(40);
    unsupportedValue.m_variableValueCode = 330;
    t.expect(rejectedWithoutOutput(DRW::AC1024, unsupportedValue),
             "unsupported associative variable EvalVariant refuses atomically");
    DRW_AssociativeObject unsupportedVersion = makeVariable(90);
    t.expect(rejectedWithoutOutput(DRW::AC1027, unsupportedVersion),
             "unqualified associative variable output version refuses atomically");
    DRW_AssociativeObject unsupportedXDictionary = makeVariable(40);
    unsupportedXDictionary.xDictHandle = 0xA005u;
    t.expect(rejectedWithoutOutput(DRW::AC1024, unsupportedXDictionary),
             "associative variable with an unqualified extension dictionary refuses atomically");

    DRW_AssociativeObject unresolved = makeVariable(40);
    std::ostringstream unresolvedOutput;
    dxfRW unresolvedWriter("");
    unresolvedWriter.version = DRW::AC1024;
    unresolvedWriter.setReferenceResolver([](std::uint32_t source) {
        return source == 0xA004u ? std::uint32_t{0} : source;
    });
    unresolvedWriter.writer = std::make_unique<dxfWriterAscii>(
        &unresolvedOutput);
    t.expect(!unresolvedWriter.writeAssociativeVariable(&unresolved)
                 && unresolvedOutput.str().empty()
                 && unresolvedWriter.m_writingContext.sourceHandleToMintedMap.empty(),
             "unresolved associative variable network reference rolls back bytes and source identity");

    DRW_AssociativeObject retry = makeVariable(40);
    const bool invalidEedAdded = retry.addExtData(
        std::make_unique<DRW_Variant>(1004, UTF8STRING("not-binary")));
    std::ostringstream failedOutput;
    dxfRW failedWriter("");
    failedWriter.version = DRW::AC1024;
    failedWriter.writer = std::make_unique<dxfWriterAscii>(&failedOutput);
    const bool failedRolledBack = invalidEedAdded
        && !failedWriter.writeAssociativeVariable(&retry)
        && failedOutput.str().empty()
        && retry.handle == 0xA001u
        && failedWriter.m_writingContext.sourceHandleToMintedMap.empty();
    retry.clearExtData();
    std::ostringstream retryOutput;
    dxfRW retryWriter("");
    retryWriter.version = DRW::AC1024;
    retryWriter.writer = std::make_unique<dxfWriterAscii>(&retryOutput);
    const bool correctedRetry = retryWriter.writeAssociativeVariable(&retry)
        && retryWriter.writer->writeString(0, "WIRE_END");
    t.expect(failedRolledBack && correctedRetry
                 && retryOutput.str().find("ACDBASSOCVARIABLE")
                     != std::string::npos,
             "late associative variable EED failure rolls back and allows corrected retry");
}

void testAssociativeDependencyBodyWriter(TestContext& t) {
    const auto makeBody = []() {
        DRW_AssociativeObject body("ASSOCDIMDEPENDENCYBODY");
        body.handle = 0x8A1u;
        body.parentHandle = 0x8A0u;
        body.reactorHandles = {0x8A2u};
        body.name = "BOLTHOLE";
        body.m_dependencyBodyVersion = 1u;
        body.m_dimBaseVersion = 1u;
        body.m_classVersion = 1u;
        body.m_dimensionDependencyBodyParsed = true;
        DRW_AssociativePrefixStatus status;
        status.m_kind =
            DRW_AssociativePrefixStatus::Kind::AcDbAssocDependencyBody;
        status.m_bitSize = 30u;
        status.m_classVersion = 1u;
        status.m_status =
            DRW_AssociativePrefixStatus::ParseStatus::Complete;
        status.m_decodedValueCount = 4u;
        body.m_prefixStatuses = {status};
        return body;
    };
    const std::map<std::uint32_t, std::uint32_t> remap{
        {0x8A1u, 0x301u}, {0x8A0u, 0x302u}, {0x8A2u, 0x303u}};

    for (const bool binary : {false, true}) {
        DRW_AssociativeObject body = makeBody();
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW owner("");
        owner.version = DRW::AC1024;
        owner.binFile = binary;
        owner.setHandleRemap(remap);
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);

        const bool wrote = owner.writeAssociativeDependencyBody(&body)
            && owner.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        const std::vector<std::string> expected{
            "0:ASSOCDIMDEPENDENCYBODY", "5:301", "330:302",
            "102:{ACAD_REACTORS", "330:303", "102:}",
            "100:AcDbAssocDependencyBody", "90:1",
            "100:AcDbImpAssocDimDependencyBodyBase", "90:1",
            "1:BOLTHOLE", "100:AcDbAssocDimDependencyBody", "90:1",
            "0:WIRE_END"};
        t.expect(wrote && ended && tags == expected,
                 "AC1024 dimension dependency-body preserves source fields and remaps its owner/reactor in ASCII and Binary");
    }

    const auto rejectedWithoutOutput = [](DRW::Version version,
                                          DRW_AssociativeObject body) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = version;
        owner.writer = std::make_unique<dxfWriterAscii>(&output);
        return !owner.writeAssociativeDependencyBody(&body)
            && output.str().empty();
    };
    DRW_AssociativeObject incomplete = makeBody();
    incomplete.m_dimensionDependencyBodyParsed = false;
    t.expect(rejectedWithoutOutput(DRW::AC1024, incomplete),
             "incomplete dimension dependency-body parse refuses atomically");
    DRW_AssociativeObject unsupportedVersion = makeBody();
    unsupportedVersion.m_dimBaseVersion = 2u;
    t.expect(rejectedWithoutOutput(DRW::AC1024, unsupportedVersion),
             "unqualified dimension dependency-body version refuses atomically");
    DRW_AssociativeObject partialPrefix = makeBody();
    partialPrefix.m_prefixStatuses.front().m_status =
        DRW_AssociativePrefixStatus::ParseStatus::Partial;
    t.expect(rejectedWithoutOutput(DRW::AC1024, partialPrefix),
             "partial dimension dependency-body prefix refuses atomically");
    DRW_AssociativeObject wrongOutputVersion = makeBody();
    t.expect(rejectedWithoutOutput(DRW::AC1027, wrongOutputVersion),
             "unqualified dimension dependency-body output version refuses atomically");

    DRW_AssociativeObject retry = makeBody();
    const bool invalidEedAdded = retry.addExtData(
        std::make_unique<DRW_Variant>(1004, UTF8STRING("not-binary")));
    std::ostringstream failedOutput;
    dxfRW failedWriter("");
    failedWriter.version = DRW::AC1024;
    failedWriter.writer = std::make_unique<dxfWriterAscii>(&failedOutput);
    const bool lateFailureRolledBack = invalidEedAdded
        && !failedWriter.writeAssociativeDependencyBody(&retry)
        && failedOutput.str().empty() && retry.handle == 0x8A1u
        && failedWriter.m_writingContext.sourceHandleToMintedMap.empty();
    retry.clearExtData();
    std::ostringstream retryOutput;
    dxfRW correctedWriter("");
    correctedWriter.version = DRW::AC1024;
    correctedWriter.writer =
        std::make_unique<dxfWriterAscii>(&retryOutput);
    const bool correctedRetry =
        correctedWriter.writeAssociativeDependencyBody(&retry)
        && correctedWriter.writer->writeString(0, "WIRE_END");
    t.expect(lateFailureRolledBack && correctedRetry
                 && retryOutput.str().find("ASSOCDIMDEPENDENCYBODY")
                     != std::string::npos,
             "late dependency-body EED failure rolls back and permits corrected retry on the same object");
}

DRW_AssociativeObject makeAssociativeConstraintGroupFixture() {
    using Node = DRW_AssociativeConstraintNode;
    const auto makeNode = [](const char* name, Node::DataKind kind,
                             std::int32_t id) {
        Node node;
        node.m_className = name;
        node.m_dataKind = kind;
        node.m_nodeId = id;
        node.m_classDataParsed = true;
        return node;
    };
    DRW_AssociativeObject group("ACDBASSOC2DCONSTRAINTGROUP");
    group.handle = 0x500u;
    group.parentHandle = 0x501u;
    group.reactorHandles = {0x501u};
    group.m_classVersion = 1u;
    group.m_geometryStatus = 0;
    group.m_owningNetworkHandle = 0x502u;
    group.m_actionIndex = 4;
    group.m_maxDependencyIndex = 143;
    group.m_constraintGroupBodyParsed = true;
    group.m_constraintGroupVersion = 0;
    group.m_constraintGroupFlag = true;
    group.m_constraintWorkplane = {{DRW_Coord(1.0, 2.0, 3.0),
                                    DRW_Coord(4.0, 5.0, 6.0),
                                    DRW_Coord(7.0, 8.0, 9.0)}};
    group.m_constraintGroupReference = 0x503u;
    group.m_constraintActionCount = 1;
    group.m_constraintActionsParsed = true;
    group.m_constraintActions = {0x504u};
    group.m_constraintNextNodeIdRead = true;
    group.m_constraintNextNodeId = 12;
    group.m_constraintNodeCount = 11;
    group.m_constraintNodesParsed = true;

    Node geometric = makeNode(
        "AcFixedConstraint", Node::DataKind::Geometrical, 1);
    geometric.m_ownerId = 2;
    geometric.m_isImplied = true;
    geometric.m_connections = {3};
    group.m_constraintNodes.push_back(geometric);

    Node horizontal = makeNode(
        "AcHorizontalConstraint", Node::DataKind::Horizontal, 2);
    horizontal.m_ownerId = 3;
    horizontal.m_hasDatumLineIndex = true;
    horizontal.m_datumLineIndex = 4;
    group.m_constraintNodes.push_back(horizontal);

    Node vertical = makeNode(
        "AcVerticalConstraint", Node::DataKind::Vertical, 3);
    vertical.m_ownerId = 4;
    vertical.m_hasDatumLineIndex = true;
    vertical.m_datumLineIndex = 5;
    group.m_constraintNodes.push_back(vertical);

    Node radius = makeNode(
        "AcRadiusDiameterConstraint", Node::DataKind::RadiusDiameter, 4);
    radius.m_ownerId = 5;
    radius.m_hasValueDependencyHandle = true;
    radius.m_valueDependencyCode = DRW::DwgHardPointer;
    radius.m_valueDependencyHandle = 0x510u;
    radius.m_hasDimensionDependencyHandle = true;
    radius.m_dimensionDependencyCode = DRW::DwgHardPointer;
    radius.m_dimensionDependencyHandle = 0x511u;
    radius.m_radiusDiameterMode = 2u;
    group.m_constraintNodes.push_back(radius);

    Node line = makeNode(
        "AcConstrainedDatumLine", Node::DataKind::Line, 5);
    line.m_hasGeometryDependency = true;
    line.m_geometryDependencyCode = DRW::DwgSoftPointer;
    line.m_hasPoint = true;
    line.m_point = DRW_Coord(1.0, 2.0, 3.0);
    line.m_direction = DRW_Coord(0.0, 1.0, 0.0);
    group.m_constraintNodes.push_back(line);

    Node implicitPoint = makeNode(
        "AcConstrainedImplicitPoint", Node::DataKind::ImplicitPoint, 6);
    implicitPoint.m_hasGeometryDependency = true;
    implicitPoint.m_geometryDependencyCode = DRW::DwgSoftPointer;
    implicitPoint.m_geometryDependencyHandle = 0x512u;
    implicitPoint.m_geometryNodeId = 7;
    implicitPoint.m_hasPoint = true;
    implicitPoint.m_point = DRW_Coord(2.0, 3.0, 4.0);
    implicitPoint.m_pointType = 2u;
    implicitPoint.m_pointIndex = 3;
    implicitPoint.m_curveNodeId = 4;
    group.m_constraintNodes.push_back(implicitPoint);

    Node boundedLine = makeNode(
        "AcConstrainedBoundedLine", Node::DataKind::BoundedLine, 7);
    boundedLine.m_hasGeometryDependency = true;
    boundedLine.m_geometryDependencyCode = DRW::DwgSoftPointer;
    boundedLine.m_geometryDependencyHandle = 0x513u;
    boundedLine.m_geometryNodeId = 8;
    boundedLine.m_hasPoint = true;
    boundedLine.m_point = DRW_Coord(1.0, 1.0, 1.0);
    boundedLine.m_direction = DRW_Coord(0.0, 1.0, 0.0);
    boundedLine.m_isRay = true;
    boundedLine.m_startPoint = DRW_Coord(2.0, 2.0, 2.0);
    boundedLine.m_endPoint = DRW_Coord(3.0, 3.0, 3.0);
    group.m_constraintNodes.push_back(boundedLine);

    Node circle = makeNode(
        "AcConstrainedCircle", Node::DataKind::Circle, 8);
    circle.m_hasGeometryDependency = true;
    circle.m_geometryDependencyCode = DRW::DwgSoftPointer;
    circle.m_geometryDependencyHandle = 0x514u;
    circle.m_geometryNodeId = 9;
    circle.m_center = DRW_Coord(1.0, 2.0, 3.0);
    circle.m_normal = DRW_Coord(0.0, 0.0, 1.0);
    circle.m_direction = DRW_Coord(1.0, 0.0, 0.0);
    circle.m_radius = 4.0;
    circle.m_startParameter = 0.25;
    circle.m_endParameter = 0.75;
    group.m_constraintNodes.push_back(circle);

    Node arc = makeNode("AcConstrainedArc", Node::DataKind::Arc, 9);
    arc.m_hasGeometryDependency = true;
    arc.m_geometryDependencyCode = DRW::DwgSoftPointer;
    arc.m_geometryDependencyHandle = 0x515u;
    arc.m_geometryNodeId = 10;
    arc.m_center = DRW_Coord(1.0, 2.0, 3.0);
    arc.m_normal = DRW_Coord(0.0, 0.0, 1.0);
    arc.m_direction = DRW_Coord(1.0, 0.0, 0.0);
    arc.m_radius = 5.0;
    arc.m_startParameter = 0.5;
    arc.m_endParameter = 1.0;
    arc.m_startPoint = DRW_Coord(2.0, 3.0, 4.0);
    arc.m_endPoint = DRW_Coord(5.0, 6.0, 7.0);
    group.m_constraintNodes.push_back(arc);

    Node distance = makeNode(
        "AcDistanceConstraint", Node::DataKind::Distance, 10);
    distance.m_ownerId = 6;
    distance.m_hasValueDependencyHandle = true;
    distance.m_valueDependencyCode = DRW::DwgHardPointer;
    distance.m_valueDependencyHandle = 0x516u;
    distance.m_hasDimensionDependencyHandle = true;
    distance.m_dimensionDependencyCode = DRW::DwgHardPointer;
    distance.m_dimensionDependencyHandle = 0x517u;
    distance.m_directionType = 1u;
    distance.m_hasDistance = true;
    distance.m_distance = DRW_Coord(6.0, 7.0, 8.0);
    group.m_constraintNodes.push_back(distance);

    Node rigid = makeNode(
        "AcConstrainedRigidSet", Node::DataKind::RigidSet, 11);
    rigid.m_hasGeometryDependency = true;
    rigid.m_geometryDependencyCode = DRW::DwgSoftPointer;
    rigid.m_hasRigidSetReservedFlag = true;
    rigid.m_rigidSetReservedFlag = true;
    rigid.m_hasRigidSetTransform = true;
    rigid.m_rigidSetTransform = {{1.0, 0.0, 0.0, 0.0,
                                  0.0, 1.0, 0.0, 0.0,
                                  0.0, 0.0, 1.0, 0.0,
                                  0.0, 0.0, 0.0, 1.0}};
    rigid.m_rigidSetGeometryIds = {2, 3};
    group.m_constraintNodes.push_back(rigid);

    DRW_AssociativePrefixStatus action;
    action.m_kind = DRW_AssociativePrefixStatus::Kind::AcDbAssocAction;
    action.m_status = DRW_AssociativePrefixStatus::ParseStatus::Complete;
    action.m_classVersion = 1u;
    action.m_decodedHandleCount = 2u;
    DRW_AssociativePrefixStatus groupStatus;
    groupStatus.m_kind =
        DRW_AssociativePrefixStatus::Kind::AcDbAssoc2dConstraintGroup;
    groupStatus.m_status =
        DRW_AssociativePrefixStatus::ParseStatus::Complete;
    groupStatus.m_classVersion = 1u;
    groupStatus.m_decodedHandleCount = 12u;
    groupStatus.m_decodedValueCount = 11u;
    groupStatus.m_decodedCountValue = 11;
    group.m_prefixStatuses = {action, groupStatus};
    return group;
}

void testAssociativeConstraintGroupWriter(TestContext& t) {

    const std::map<std::uint32_t, std::uint32_t> remap{
        {0x500u, 0x3E8u}, {0x501u, 0x3E9u}, {0x502u, 0x3EAu},
        {0x503u, 0x3EBu}, {0x504u, 0x3ECu}, {0x510u, 0x400u},
        {0x511u, 0x401u}, {0x512u, 0x402u}, {0x513u, 0x403u},
        {0x514u, 0x404u}, {0x515u, 0x405u}, {0x516u, 0x406u},
        {0x517u, 0x407u}};

    const auto number = [](int code, const char* value) {
        return std::to_string(code) + ":" + value;
    };
    const auto doubleText = [](double value) {
        std::ostringstream text;
        text << std::hexfloat << value;
        return text.str();
    };
    const auto doubleTag = [&number, &doubleText](int code, double value) {
        const std::string text = doubleText(value);
        return number(code, text.c_str());
    };
    const auto pointTags = [&number](std::vector<std::string>& tags,
                                     int code, double x, double y, double z) {
        const auto text = [](double value) {
            std::ostringstream formatted;
            formatted << std::hexfloat << value;
            return formatted.str();
        };
        const std::string xText = text(x);
        const std::string yText = text(y);
        const std::string zText = text(z);
        tags.push_back(number(code, xText.c_str()));
        tags.push_back(number(code + 10, yText.c_str()));
        tags.push_back(number(code + 20, zText.c_str()));
    };
    std::vector<std::string> expected{
        "0:ACDBASSOC2DCONSTRAINTGROUP", "5:3E8",
        "102:{ACAD_REACTORS", "330:3E9", "102:}", "330:3E9",
        "100:AcDbAssocAction", "90:1", "90:0", "330:3EA", "360:0",
        "90:4", "90:143", "90:0", "90:2", "70:1"};
    pointTags(expected, 10, 1.0, 2.0, 3.0);
    pointTags(expected, 10, 4.0, 5.0, 6.0);
    pointTags(expected, 10, 7.0, 8.0, 9.0);
    expected.insert(expected.end(), {"360:3EB", "90:1", "360:3EC",
                                     "90:12", "90:11"});
    const auto nodePrefix = [&expected, &number](const char* name, int id,
                                                std::initializer_list<int> links) {
        expected.push_back(number(1, name));
        expected.push_back("330:3E8");
        expected.push_back(number(90, std::to_string(id).c_str()));
        expected.push_back(number(90, std::to_string(links.size()).c_str()));
        for (const int link : links)
            expected.push_back(number(90, std::to_string(link).c_str()));
    };
    nodePrefix("AcFixedConstraint", 1, {3});
    expected.insert(expected.end(), {"90:2", "290:1", "290:0"});
    nodePrefix("AcHorizontalConstraint", 2, {});
    expected.insert(expected.end(), {"90:3", "290:0", "290:0", "90:4"});
    nodePrefix("AcVerticalConstraint", 3, {});
    expected.insert(expected.end(), {"90:4", "290:0", "290:0", "90:5"});
    nodePrefix("AcRadiusDiameterConstraint", 4, {});
    expected.insert(expected.end(), {"90:5", "290:0", "290:0", "340:400",
                                     "340:401", "280:2"});
    nodePrefix("AcConstrainedDatumLine", 5, {});
    expected.insert(expected.end(), {"330:0", "90:0"});
    pointTags(expected, 10, 1.0, 2.0, 3.0);
    pointTags(expected, 10, 0.0, 1.0, 0.0);
    nodePrefix("AcConstrainedImplicitPoint", 6, {});
    expected.insert(expected.end(), {"330:402", "90:7"});
    pointTags(expected, 10, 2.0, 3.0, 4.0);
    expected.insert(expected.end(), {"280:2", "90:3", "90:4"});
    nodePrefix("AcConstrainedBoundedLine", 7, {});
    expected.insert(expected.end(), {"330:403", "90:8"});
    pointTags(expected, 10, 1.0, 1.0, 1.0);
    pointTags(expected, 10, 0.0, 1.0, 0.0);
    expected.push_back("290:1");
    pointTags(expected, 10, 2.0, 2.0, 2.0);
    pointTags(expected, 11, 3.0, 3.0, 3.0);
    nodePrefix("AcConstrainedCircle", 8, {});
    expected.insert(expected.end(), {"330:404", "90:9"});
    pointTags(expected, 10, 1.0, 2.0, 3.0);
    pointTags(expected, 10, 0.0, 0.0, 1.0);
    pointTags(expected, 10, 1.0, 0.0, 0.0);
    expected.insert(expected.end(), {doubleTag(40, 4.0),
                                     doubleTag(40, 0.25),
                                     doubleTag(40, 0.75)});
    nodePrefix("AcConstrainedArc", 9, {});
    expected.insert(expected.end(), {"330:405", "90:10"});
    pointTags(expected, 10, 1.0, 2.0, 3.0);
    pointTags(expected, 10, 0.0, 0.0, 1.0);
    pointTags(expected, 10, 1.0, 0.0, 0.0);
    expected.insert(expected.end(), {doubleTag(40, 5.0),
                                     doubleTag(40, 0.5),
                                     doubleTag(40, 1.0)});
    pointTags(expected, 10, 2.0, 3.0, 4.0);
    pointTags(expected, 11, 5.0, 6.0, 7.0);
    nodePrefix("AcDistanceConstraint", 10, {});
    expected.insert(expected.end(), {"90:6", "290:0", "290:0", "340:406",
                                     "340:407", "280:1"});
    pointTags(expected, 10, 6.0, 7.0, 8.0);
    nodePrefix("AcConstrainedRigidSet", 11, {});
    expected.insert(expected.end(), {"330:0", "90:0", "290:1"});
    for (const char* value : {"1", "0", "0", "0", "0", "1", "0", "0",
                              "0", "0", "1", "0", "0", "0", "0", "1"})
        expected.push_back(doubleTag(40, std::strtod(value, nullptr)));
    expected.insert(expected.end(), {"90:2", "90:2", "90:3", "0:WIRE_END"});

    for (const bool binary : {false, true}) {
        DRW_AssociativeObject group = makeAssociativeConstraintGroupFixture();
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW owner("");
        owner.version = DRW::AC1024;
        owner.binFile = binary;
        owner.setHandleRemap(remap);
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);
        const bool wrote = owner.writeAssociativeConstraintGroup(&group)
            && owner.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(output.str(), binary, ended);
        if (!wrote || !ended || tags != expected) {
            const auto mismatch = std::mismatch(tags.begin(), tags.end(),
                                               expected.begin(), expected.end());
            std::cerr << "constraint group diagnostic binary=" << binary
                      << " wrote=" << wrote << " ended=" << ended
                      << " actual=" << tags.size()
                      << " expected=" << expected.size();
            if (mismatch.first != tags.end()
                && mismatch.second != expected.end())
                std::cerr << " first mismatch actual=" << *mismatch.first
                          << " expected=" << *mismatch.second;
            std::cerr << '\n';
        }
        t.expect(wrote && ended && tags == expected,
                 "AC1024 inline constraint-group writer matches every admitted node profile and remaps handles in ASCII and Binary");
    }

    DRW_AssociativeObject optionalAbsent = makeAssociativeConstraintGroupFixture();
    optionalAbsent.m_constraintNodes[5].m_geometryDependencyHandle = 0u;
    optionalAbsent.m_constraintNodes[5].m_hasPoint = false;
    optionalAbsent.m_constraintNodes[9].m_directionType = 0u;
    optionalAbsent.m_constraintNodes[9].m_hasDistance = false;
    std::vector<std::string> expectedAbsent = expected;
    const auto implicitName = std::find(expectedAbsent.begin(),
                                        expectedAbsent.end(),
                                        "1:AcConstrainedImplicitPoint");
    bool optionalIndicesValid = implicitName != expectedAbsent.end();
    if (optionalIndicesValid) {
        const auto offset = static_cast<std::size_t>(
            std::distance(expectedAbsent.begin(), implicitName));
        expectedAbsent[offset + 4u] = "330:0";
        expectedAbsent.erase(expectedAbsent.begin() +
                                 static_cast<std::ptrdiff_t>(offset + 6u),
                             expectedAbsent.begin() +
                                 static_cast<std::ptrdiff_t>(offset + 9u));
    }
    const auto distanceName = std::find(expectedAbsent.begin(),
                                        expectedAbsent.end(),
                                        "1:AcDistanceConstraint");
    optionalIndicesValid = optionalIndicesValid
        && distanceName != expectedAbsent.end();
    if (optionalIndicesValid) {
        const auto offset = static_cast<std::size_t>(
            std::distance(expectedAbsent.begin(), distanceName));
        expectedAbsent[offset + 9u] = "280:0";
        expectedAbsent.erase(expectedAbsent.begin() +
                                 static_cast<std::ptrdiff_t>(offset + 10u),
                             expectedAbsent.begin() +
                                 static_cast<std::ptrdiff_t>(offset + 13u));
    }
    std::ostringstream optionalOutput;
    dxfRW optionalWriter("");
    optionalWriter.version = DRW::AC1024;
    optionalWriter.setHandleRemap(remap);
    optionalWriter.writer = std::make_unique<dxfWriterAscii>(&optionalOutput);
    const bool optionalWritten = optionalIndicesValid
        && optionalWriter.writeAssociativeConstraintGroup(&optionalAbsent)
        && optionalWriter.writer->writeString(0, "WIRE_END");
    bool optionalEnded = false;
    const auto optionalTags = numericWireProjection(
        optionalOutput.str(), false, optionalEnded);
    t.expect(optionalWritten && optionalEnded
                 && optionalTags == expectedAbsent,
             "optional absent implicit-point and distance payloads stay absent in the AC1024 wire profile");

    const auto rejectsBeforeOutput = [](DRW_AssociativeObject group) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1024;
        owner.writer = std::make_unique<dxfWriterAscii>(&output);
        return !owner.writeAssociativeConstraintGroup(&group)
            && output.str().empty();
    };
    DRW_AssociativeObject incomplete = makeAssociativeConstraintGroupFixture();
    incomplete.m_constraintNodes.back().m_classDataParsed = false;
    DRW_AssociativeObject wrongClass = makeAssociativeConstraintGroupFixture();
    wrongClass.m_constraintNodes[0].m_className = "AcUnsupportedConstraint";
    DRW_AssociativeObject wrongRole = makeAssociativeConstraintGroupFixture();
    wrongRole.m_constraintNodes[3].m_valueDependencyCode =
        DRW::DwgSoftPointer;
    DRW_AssociativeObject wrongVersion = makeAssociativeConstraintGroupFixture();
    wrongVersion.m_constraintGroupVersion = 2;
    t.expect(rejectsBeforeOutput(incomplete)
                 && rejectsBeforeOutput(wrongClass)
                 && rejectsBeforeOutput(wrongRole)
                 && rejectsBeforeOutput(wrongVersion),
             "incomplete, mismatched, wrong-role, and unqualified version-2 constraint groups refuse before output");

    DRW_AssociativeObject unresolved = makeAssociativeConstraintGroupFixture();
    std::ostringstream unresolvedOutput;
    dxfRW unresolvedWriter("");
    unresolvedWriter.version = DRW::AC1024;
    unresolvedWriter.setReferenceResolver(
        [](std::uint32_t source) {
            return source == 0x512u ? std::uint32_t{0} : source;
        });
    unresolvedWriter.writer = std::make_unique<dxfWriterAscii>(
        &unresolvedOutput);
    const bool unresolvedRolledBack =
        !unresolvedWriter.writeAssociativeConstraintGroup(&unresolved)
        && unresolvedOutput.str().empty() && unresolved.handle == 0x500u
        && unresolvedWriter.m_writingContext.sourceHandleToMintedMap.empty();
    t.expect(unresolvedRolledBack,
             "unresolved inline-node reference rolls back the whole group record and source identity");

    DRW_AssociativeObject lateFailure = makeAssociativeConstraintGroupFixture();
    const bool invalidEedAdded = lateFailure.addExtData(
        std::make_unique<DRW_Variant>(1004, UTF8STRING("not-binary")));
    std::ostringstream failedOutput;
    dxfRW failedWriter("");
    failedWriter.version = DRW::AC1024;
    failedWriter.writer = std::make_unique<dxfWriterAscii>(&failedOutput);
    const bool rolledBack = invalidEedAdded
        && !failedWriter.writeAssociativeConstraintGroup(&lateFailure)
        && failedOutput.str().empty() && lateFailure.handle == 0x500u
        && failedWriter.m_writingContext.sourceHandleToMintedMap.empty();
    lateFailure.clearExtData();
    std::ostringstream retryOutput;
    dxfRW retryWriter("");
    retryWriter.version = DRW::AC1024;
    retryWriter.writer = std::make_unique<dxfWriterAscii>(&retryOutput);
    const bool retryOk = retryWriter.writeAssociativeConstraintGroup(&lateFailure)
        && retryWriter.writer->writeString(0, "WIRE_END");
    t.expect(rolledBack && retryOk
                 && retryOutput.str().find("AcConstrainedRigidSet")
                     != std::string::npos,
             "late constraint-group EED failure rolls back bytes and identity, then corrected retry succeeds");
}

void expectTypedNumericWire(TestContext& t,
                           const std::function<bool(dxfRW&)>& emit,
                           const std::vector<std::string>& expected,
                           const char* family) {
    std::vector<std::string> asciiProjection;
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1032;
        owner.binFile = binary;
        if (binary)
            owner.writer = std::make_unique<dxfWriterBinary>(&output);
        else
            owner.writer = std::make_unique<dxfWriterAscii>(&output);
        const bool written = emit(owner);
        t.expect(written && owner.writer->writeString(0, "WIRE_END"), family);
        bool ended = false;
        const auto projection = numericWireProjection(output.str(), binary,
                                                       ended);
        t.expect(ended, "typed numeric widths preserve the following record");
        for (const auto& tag : expected)
            t.expect(std::find(projection.begin(), projection.end(), tag)
                         != projection.end(),
                     "typed numeric output retains the literal field value");
        if (!binary)
            asciiProjection = projection;
        else
            t.expect(projection == asciiProjection,
                     "typed ASCII/binary tag order and values agree exactly");
    }
}

void expectTypedNumericRangeRejected(
    TestContext& t, const std::function<bool(dxfRW&)>& emit) {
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
                 "unrepresentable typed I16 fails without publishing a record");
    }
}

void testCommonAppDataBaseScope(TestContext& t) {
    const auto configure = [](auto& entry, bool retainedCommonGroups) {
        entry.appData.push_back({{102, std::string("{SCOPE_TEST")},
                                 {1, std::string("alpha")},
                                 {330, std::string("0")},
                                 {102, std::string("}")}});
        entry.reactorHandles = {0x1234u};
        entry.xDictHandle = 0x2345u;
        if (retainedCommonGroups) {
            entry.appData.push_back({{102, std::string("{ACAD_REACTORS")},
                                     {330, std::string("1234")},
                                     {102, std::string("}")}});
            entry.appData.push_back({{102, std::string("{ACAD_XDICTIONARY")},
                                     {360, std::string("2345")},
                                     {102, std::string("}")}});
        }
    };
    const auto emitTable = [&configure](dxfRW& owner, auto& entry,
                                        bool retainedCommonGroups,
                                        auto write) {
        entry.name = "SCOPE_SENTINEL";
        configure(entry, retainedCommonGroups);
        if (!entry.addExtData(std::make_unique<DRW_Variant>(
                1001, std::string("SCOPE_APP")))
            || !entry.addExtData(std::make_unique<DRW_Variant>(
                1000, std::string("trailing"))))
            return false;
        return (owner.*write)(&entry);
    };
    for (const DRW::Version version : {DRW::AC1014, DRW::AC1015,
                                       DRW::AC1021, DRW::AC1032}) {
        for (const bool binary : {false, true}) {
            for (const bool retained : {false, true}) {
                for (int kind = 0; kind < 10; ++kind) {
                    std::ostringstream output;
                    dxfRW owner("");
                    owner.version = version;
                    owner.binFile = binary;
                    if (binary)
                        owner.writer = std::make_unique<dxfWriterBinary>(&output);
                    else
                        owner.writer = std::make_unique<dxfWriterAscii>(&output);
                    bool written = false;
                    switch (kind) {
                    case 0: { DRW_LType e; written = emitTable(owner, e, retained, &dxfRW::writeLineType); break; }
                    case 1: { DRW_Layer e; written = emitTable(owner, e, retained, &dxfRW::writeLayer); break; }
                    case 2: { DRW_Textstyle e; written = emitTable(owner, e, retained, &dxfRW::writeTextstyle); break; }
                    case 3: { DRW_Vport e; written = emitTable(owner, e, retained, &dxfRW::writeVport); break; }
                    case 4: {
                        DRW_Dimstyle e;
                        e.dimtxsty.clear();
                        written = emitTable(owner, e, retained,
                                            &dxfRW::writeDimstyle);
                        break;
                    }
                    case 5: { DRW_View e; written = emitTable(owner, e, retained, &dxfRW::writeView); break; }
                    case 6: { DRW_UCS e; written = emitTable(owner, e, retained, &dxfRW::writeUCS); break; }
                    case 7: { DRW_AppId e; written = emitTable(owner, e, retained, &dxfRW::writeAppId); break; }
                    case 8: {
                        DRW_Line e;
                        configure(e, retained);
                        e.secPoint = DRW_Coord(4, 6, 8);
                        e.extData.push_back(std::make_shared<DRW_Variant>(
                            1001, std::string("SCOPE_APP")));
                        e.extData.push_back(std::make_shared<DRW_Variant>(
                            1000, std::string("trailing")));
                        written = owner.writeLine(&e);
                        break;
                    }
                    case 9: { DRW_PlotSettings e; written = emitTable(owner, e, retained, &dxfRW::writePlotSettings); break; }
                    }
                    t.expect(written && owner.writer->writeString(0, "WIRE_END"),
                             "common-scope typed sentinel writes");
                    bool ended = false;
                    const auto tags = numericWireProjection(output.str(), binary,
                                                             ended);
                    t.expect(ended, "common-scope framing reaches next record");
                    const auto firstSubclass = std::find_if(tags.begin(), tags.end(),
                        [](const auto& tag) { return tag.rfind("100:", 0) == 0; });
                    const auto xdata = std::find(tags.begin(), tags.end(),
                                                 "1001:SCOPE_APP");
                    t.expect(firstSubclass != tags.end() && xdata != tags.end(),
                             "common-scope record keeps subclasses and XDATA");
                    for (const auto& marker : {"102:{SCOPE_TEST", "102:{ACAD_REACTORS",
                                               "102:{ACAD_XDICTIONARY"}) {
                        const auto group = std::find(tags.begin(), tags.end(), marker);
                        t.expect(group < firstSubclass && group != tags.end(),
                                 "common application group precedes first subclass");
                        t.expect(std::count(tags.begin(), tags.end(), marker) == 1,
                                 "retained and typed common groups emit exactly once");
                    }
                    t.expect(std::find(tags.begin(), tags.end(), "1:alpha") < firstSubclass
                                 && std::find(tags.begin(), tags.end(), "360:2345") < firstSubclass,
                             "common group payload remains in base scope");
                    t.expect(xdata != tags.end() && xdata > firstSubclass
                                 && tags.end() - xdata == 3
                                 && *(xdata + 1) == "1000:trailing",
                             "XDATA remains trailing after subclass body");
                }
            }
        }
    }
}

void testTypedObjectCommonMetadata(TestContext& t) {
    const auto exercise = [&t](const char* family, auto entry, auto emit,
                               bool includeReferenceData = true) {
        for (const bool binary : {false, true}) {
            for (const bool retainedGroups : {false, true}) {
                auto object = entry;
                object.handle = 0x500u;
                object.parentHandle = 0x600u;
                if (includeReferenceData) {
                    object.reactorHandles = {0x1110u, 0x1111u};
                    object.xDictHandle = 0x2110u;
                }
                std::list<DRW_Variant> metadataGroup = {
                    {102, std::string("{OBJECT_META")},
                    {1, std::string("alpha")}, {70, 7}};
                if (includeReferenceData) {
                    metadataGroup.emplace_back(330, std::string("0"));
                    metadataGroup.emplace_back(320, std::string("1110"));
                    metadataGroup.emplace_back(340, std::string("2110"));
                }
                metadataGroup.emplace_back(102, std::string("}"));
                object.appData.push_back(std::move(metadataGroup));
                if (retainedGroups && includeReferenceData) {
                    // Typed DXF parsing stores an opener without its brace.
                    // The retained groups must suppress the typed fallbacks.
                    object.appData.push_back({{102, std::string("ACAD_REACTORS")},
                        {330, std::string("1110")}, {330, std::string("1111")},
                        {102, std::string("}")}});
                    object.appData.push_back({{102, std::string("ACAD_XDICTIONARY")},
                        {360, std::string("2110")}, {102, std::string("}")}});
                }
                t.expect(object.addExtData(std::make_unique<DRW_Variant>(
                             1001, std::string("OBJECT_META_APP")))
                             && object.addExtData(std::make_unique<DRW_Variant>(
                                 1000, std::string("trailing"))),
                         "object carrier accepts trailing XDATA");
                std::ostringstream output;
                dxfRW owner("");
                owner.version = DRW::AC1032;
                owner.binFile = binary;
                owner.setHandleRemap({{0x1110u, 0xA110u}, {0x1111u, 0xA111u},
                                       {0x2110u, 0xB110u}});
                if (binary)
                    owner.writer = std::make_unique<dxfWriterBinary>(&output);
                else
                    owner.writer = std::make_unique<dxfWriterAscii>(&output);
                t.expect(emit(owner, object)
                             && owner.writer->writeString(0, "WIRE_END"), family);
                if (retainedGroups && includeReferenceData) {
                    const auto hasMarker = [](const auto& group,
                                              const char* expected) {
                        return !group.empty()
                            && group.front().content.s != nullptr
                            && *group.front().content.s == expected;
                    };
                    auto reactorGroup = object.appData.begin();
                    if (reactorGroup != object.appData.end())
                        ++reactorGroup;
                    auto xDictionaryGroup = reactorGroup;
                    if (xDictionaryGroup != object.appData.end())
                        ++xDictionaryGroup;
                    t.expect(object.appData.size() == 3u
                                 && reactorGroup != object.appData.end()
                                 && xDictionaryGroup != object.appData.end()
                                 && hasMarker(*reactorGroup, "ACAD_REACTORS")
                                 && hasMarker(*xDictionaryGroup, "ACAD_XDICTIONARY"),
                             "borrowed app-data marker scans leave unbraced caller markers unchanged");
                }
                bool ended = false;
                const auto tags = numericWireProjection(output.str(), binary, ended);
                t.expect(ended, "common object metadata preserves next-record framing");
                const auto subclass = std::find_if(tags.begin(), tags.end(),
                    [](const auto& tag) { return tag.rfind("100:", 0) == 0; });
                const bool objectPtr = std::string(family) == "OBJECT_PTR";
                const auto xdata = std::find(tags.begin(), tags.end(),
                                             "1001:OBJECT_META_APP");
                const auto baseEnd = objectPtr ? xdata : subclass;
                t.expect(objectPtr ? subclass == tags.end() && xdata != tags.end()
                                   : subclass != tags.end(),
                         "common object has the expected subclass framing");
                std::vector<const char*> markers = {"102:{OBJECT_META"};
                if (includeReferenceData) {
                    markers.push_back("102:{ACAD_REACTORS");
                    markers.push_back("102:{ACAD_XDICTIONARY");
                }
                for (const char* marker : markers) {
                    const auto found = std::find(tags.begin(), tags.end(), marker);
                    t.expect(found != tags.end() && found < baseEnd
                                 && std::count(tags.begin(), tags.end(), marker) == 1,
                             "common object group emits once in base scope");
                }
                std::vector<const char*> values = {"1:alpha", "70:7"};
                if (includeReferenceData) {
                    values.insert(values.end(), {"330:0", "320:1110", "340:B110",
                        "330:A110", "330:A111", "360:B110"});
                }
                for (const char* value : values) {
                    const auto found = std::find(tags.begin(), tags.end(), value);
                    t.expect(found != tags.end() && found < baseEnd,
                             "object common references remap while arbitrary handles do not");
                }
                if (includeReferenceData) {
                    for (const char* stale : {"330:1110", "330:1111", "360:2110", "340:2110"})
                        t.expect(std::find(tags.begin(), tags.end(), stale) == tags.end(),
                                 "object common metadata contains no stale reference identity");
                }
                t.expect(xdata != tags.end() && (objectPtr || xdata > subclass)
                             && tags.end() - xdata == 3
                             && *(xdata + 1) == "1000:trailing",
                         "object XDATA remains trailing after body");
                if (std::string(family) == "XRECORD") {
                    const auto body = std::find(tags.begin(), tags.end(), "102:EXTNAMES");
                    t.expect(body != tags.end() && body > subclass && body < xdata
                                 && *(body + 1) == "1:ordered-body",
                             "XRECORD body 102 remains application payload in order");
                }
            }
        }
    };
    DRW_UnderlayDefinition underlayDefinition;
    underlayDefinition.filename = "common-metadata.pdf";
    exercise("UNDERLAYDEFINITION", underlayDefinition,
             [](auto& w, auto& e) {
                 return w.writeUnderlayDefinition(&e);
             });
    exercise("POINTCLOUDDEF", DRW_PointCloudDef{}, [](auto& w, auto& e) { return w.writePointCloudDef(&e); });
    exercise("NAVISWORKSMODELDEF", DRW_NavisworksModelDef{}, [](auto& w, auto& e) { return w.writeNavisworksModelDef(&e); });
    exercise("POINTCLOUDCOLORMAP", DRW_PointCloudColorMap{}, [](auto& w, auto& e) { return w.writePointCloudColorMap(&e); });
    exercise("PLOTSETTINGS", DRW_PlotSettings{}, [](auto& w, auto& e) { return w.writePlotSettings(&e); });
    exercise("LAYOUT", DRW_Layout{}, [](auto& w, auto& e) { return w.writeLayout(&e); });
    exercise("DICTIONARY", DRW_Dictionary{}, [](auto& w, auto& e) { return w.writeDictionary(&e); });
    DRW_XRecord record;
    record.m_dataEntries = {{102, std::string("EXTNAMES")}, {1, std::string("ordered-body")}};
    exercise("XRECORD", record, [](auto& w, auto& e) { return w.writeXRecord(&e); });
    exercise("SUN", DRW_Sun{}, [](auto& w, auto& e) { return w.writeSun(&e); });
    exercise("SCALE", DRW_Scale{}, [](auto& w, auto& e) { return w.writeScale(&e); });
    exercise("DICTIONARYVAR", DRW_DictionaryVar{}, [](auto& w, auto& e) { return w.writeDictionaryVar(&e); });
    exercise("RASTERVARIABLES", DRW_RasterVariables{}, [](auto& w, auto& e) { return w.writeRasterVariables(&e); });
    exercise("GEODATA", DRW_GeoData{}, [](auto& w, auto& e) { return w.writeGeoData(&e); });
    DRW_SpatialFilter spatialFilter;
    spatialFilter.m_boundaryPoints = {
        {1.25, -2.5, 0.0}, {4.75, 6.5, 0.0}};
    for (std::size_t i = 0; i < 12u; ++i) {
        spatialFilter.m_inverseInsertTransform.push_back(100.0 + i);
        spatialFilter.m_insertTransform.push_back(200.0 + i);
    }
    exercise("SPATIAL_FILTER", spatialFilter,
             [](auto& w, auto& e) { return w.writeSpatialFilter(&e); });
    DRW_SortEntsTable sort;
    sort.m_blockOwnerHandle = DRW::DxfModelSpaceBlockRecordHandle;
    exercise("SORTENTSTABLE", sort, [](auto& w, auto& e) { return w.writeSortEntsTable(&e); });
    exercise("FIELD", DRW_Field{}, [](auto& w, auto& e) { return w.writeField(&e); });
    exercise("FIELDLIST", DRW_FieldList{}, [](auto& w, auto& e) { return w.writeFieldList(&e); });
    exercise("MLEADERSTYLE", DRW_MLeaderStyle{}, [](auto& w, auto& e) { return w.writeMLeaderStyle(&e); });
    exercise("MLINESTYLE", DRW_MLineStyle{}, [](auto& w, auto& e) { return w.writeMLineStyle(&e); });
    exercise("WIPEOUTVARIABLES", DRW_WipeoutVariables{}, [](auto& w, auto& e) { return w.writeWipeoutVariables(&e); });
    exercise("MATERIAL", DRW_Material{}, [](auto& w, auto& e) { return w.writeMaterial(&e); });
    // Background's writer independently refuses unrooted reactors,
    // extension dictionaries, and handle-bearing app data. Exercise its
    // common textual metadata here; rooted reference graphs stay in the
    // dedicated Background tests.
    exercise("BACKGROUND", DRW_Background{}, [](auto& w, auto& e) { return w.writeBackground(&e, "SOLIDBACKGROUND"); }, false);
    exercise("SUNSTUDY", DRW_SunStudy{}, [](auto& w, auto& e) { return w.writeSunStudy(&e); });
    exercise("MOTIONPATH", DRW_MotionPath{}, [](auto& w, auto& e) { return w.writeMotionPath(&e); });
    exercise("CURVEPATH", DRW_CurvePath{}, [](auto& w, auto& e) { return w.writeCurvePath(&e); });
    exercise("POINTPATH", DRW_PointPath{}, [](auto& w, auto& e) { return w.writePointPath(&e); });
    exercise("OBJECT_PTR", DRW_ObjectPtr{}, [](auto& w, auto& e) { return w.writeObjectPtr(&e); });
    exercise("PARTIALVIEWINGINDEX", DRW_PartialViewingIndex{}, [](auto& w, auto& e) { return w.writePartialViewingIndex(&e); });
    exercise("RENDERSETTINGS", DRW_RenderSettings{}, [](auto& w, auto& e) { return w.writeRenderSettings(&e, "RENDERSETTINGS"); });
    exercise("SECTION", DRW_Section{}, [](auto& w, auto& e) { return w.writeSection(&e, "SECTIONMANAGER"); });
    exercise("DBCOLOR", DRW_DbColor{}, [](auto& w, auto& e) { return w.writeDbColor(&e, "DBCOLOR"); });
    exercise("DIMASSOC", DRW_DimensionAssociation{}, [](auto& w, auto& e) { return w.writeDimensionAssociation(&e); });
    exercise("EVALUATIONGRAPH", DRW_EvaluationGraph{}, [](auto& w, auto& e) { return w.writeEvaluationGraph(&e, "ACAD_EVALUATION_GRAPH"); });
}
}
