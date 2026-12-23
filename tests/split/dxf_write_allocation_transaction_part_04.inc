#line 8095 "tests/dxf_write_allocation_transaction_tests.cpp"
namespace {
bool runGeoPositionMarkerVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "GEOPOSITIONMARKER version transaction: "
                  << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto makeMarker = [] {
        DRW_GeoPositionMarker value;
        value.handle = 0xDA40u;
        value.m_classVersion = 1u;
        value.m_position = DRW_Coord(123.0, 124.0, 125.0);
        value.m_radius = 8.5;
        value.m_notes = "version matrix embedded frame marker";
        value.m_landingGap = 1.25;
        value.m_mtextVisible = true;
        value.m_textAlignment = 1u;
        value.m_enableFrameText = true;
        value.mtext = std::make_unique<DRW_MText>();
        value.mtext->text = "version matrix embedded frame";
        value.mtext->basePoint = value.m_position;
        value.mtext->height = 1.75;
        value.mtext->widthscale = 5.0;
        value.mtext->style = "STANDARD";
        return value;
    };
    const auto sameMarker = [](const DRW_GeoPositionMarker& actual,
                               const DRW_GeoPositionMarker& expected) {
        return actual.m_classVersion == expected.m_classVersion
            && actual.m_position.x == expected.m_position.x
            && actual.m_position.y == expected.m_position.y
            && actual.m_position.z == expected.m_position.z
            && actual.m_radius == expected.m_radius
            && actual.m_notes == expected.m_notes
            && actual.m_landingGap == expected.m_landingGap
            && actual.m_mtextVisible == expected.m_mtextVisible
            && actual.m_textAlignment == expected.m_textAlignment
            && actual.m_enableFrameText == expected.m_enableFrameText
            && actual.mtext && expected.mtext
            && actual.mtext->text == expected.mtext->text
            && actual.mtext->basePoint.x == expected.mtext->basePoint.x
            && actual.mtext->basePoint.y == expected.mtext->basePoint.y
            && actual.mtext->basePoint.z == expected.mtext->basePoint.z
            && actual.mtext->height == expected.mtext->height
            && actual.mtext->widthscale == expected.mtext->widthscale
            && actual.mtext->style == expected.mtext->style;
    };
    class MarkerExport final : public dx_iface {
    public:
        MarkerExport(dxfRW& codec, DRW_GeoPositionMarker source)
            : output(codec), marker(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeEntities() override {
            written = output.writeGeoPositionMarker(&marker);
        }
        bool finalizeDxfWrite() override { return written; }
        dxfRW& output;
        dx_data storage;
        DRW_GeoPositionMarker marker;
        bool written = false;
    };
    class MarkerReadback final : public dx_iface {
    public:
        MarkerReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addGeoPositionMarker(const DRW_GeoPositionMarker& value) override {
            marker = value;
            ++count;
        }
        dx_data storage;
        DRW_GeoPositionMarker marker;
        unsigned count = 0u;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version expectedVersion) {
        dxfRW reader(path.string().c_str());
        MarkerReadback probe;
        DRW_GeoPositionMarker expected = makeMarker();
        const bool read = reader.read(&probe, true);
        if (probe.count == 1u)
            expected.handle = probe.marker.handle;
        return read && reader.getSourceVersion() == expectedVersion
            && probe.count == 1u && probe.marker.handle != 0u
            && sameMarker(probe.marker, expected);
    };
    const std::array<std::pair<DRW::Version, const char*>, 2> versions = {{
        {DRW::AC1027, "AC1027"}, {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "prior geo marker destination\n";
    for (const bool binary : {false, true}) {
        const auto output = directory
            / (binary ? "geo-marker-refusal-binary.dxf"
                      : "geo-marker-refusal-ascii.dxf");
        const auto expectedPath = directory
            / (binary ? "geo-marker-retry-expected-binary.dxf"
                      : "geo-marker-retry-expected-ascii.dxf");
        if (!clearStagedOutput(output) || !clearStagedOutput(expectedPath))
            return fail("could not clear refusal/retry staging files");
        {
            dxfRW codec(expectedPath.string().c_str());
            MarkerExport adapter(codec, makeMarker());
            if (!codec.write(&adapter, DRW::AC1027, binary)
                || !adapter.written)
                return fail("could not create refusal/retry reference output");
        }
        std::string expectedBytes;
        if (!readBytes(expectedPath, expectedBytes))
            return fail("could not read refusal/retry reference output");
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
            if (!prior.good())
                return fail("could not seed refused destination");
        }
        dxfRW codec(output.string().c_str());
        MarkerExport adapter(codec, makeMarker());
        const DRW_GeoPositionMarker original(adapter.marker);
        if (codec.write(&adapter, DRW::AC1024, binary)
            || adapter.written
            || !sameMarker(adapter.marker, original)
            || adapter.marker.handle != original.handle)
            return fail("unsupported AC1024 route was not refused atomically");
        std::string afterRefusal;
        if (!readBytes(output, afterRefusal) || afterRefusal != sentinel
            || hasStagedOutput(output))
            return fail("AC1024 refusal changed destination state");
        if (!codec.write(&adapter, DRW::AC1027, binary) || !adapter.written
            || !sameMarker(adapter.marker, original)
            || adapter.marker.handle != original.handle)
            return fail("same-writer AC1027 retry failed");
        std::string retryBytes;
        if (!readBytes(output, retryBytes) || retryBytes != expectedBytes
            || !readbackMatches(output, DRW::AC1027)
            || hasStagedOutput(output))
            return fail("AC1027 retry differs from clean output");
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        std::filesystem::remove(expectedPath, ignored);
    }
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("geo-marker-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                MarkerExport adapter(codec, makeMarker());
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.written)
                    return fail("calibration write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                MarkerExport adapter(codec, makeMarker());
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || !adapter.written || allocationFailed
                    || allocationCount <= 0 || !readBytes(output, expectedBytes)
                    || !readbackMatches(output, version.first))
                    return fail("calibration write/readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                MarkerExport adapter(codec, makeMarker());
                const DRW_GeoPositionMarker original(adapter.marker);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version.first, binary);
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                if (wrote || !injected || !readBytes(output, afterFailure)
                    || afterFailure != sentinel
                    || !sameMarker(adapter.marker, original)
                    || adapter.marker.handle != original.handle
                    || hasStagedOutput(output))
                    return fail("injected failure changed caller or destination");
                const bool retried = codec.write(&adapter, version.first, binary)
                    && adapter.written;
                std::string retryBytes;
                if (!retried || !sameMarker(adapter.marker, original)
                    || adapter.marker.handle != original.handle
                    || !readBytes(output, retryBytes)
                    || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first)
                    || hasStagedOutput(output))
                    return fail("same-writer retry or typed readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "GEOPOSITIONMARKER " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
        }
    }
    return true;
}

bool runMeshVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "MESH version allocation transaction: "
                  << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto makeMesh = [] {
        DRW_Mesh value;
        value.handle = 0xDA50u;
        value.version = 2u;
        value.blendCrease = true;
        value.subdivisionLevel = 3;
        value.vertices = {DRW_Coord(0.0, 0.0, 0.0),
                          DRW_Coord(2.0, 0.0, 0.0),
                          DRW_Coord(0.0, 3.0, 0.0),
                          DRW_Coord(0.0, 0.0, 4.0)};
        value.faces = {{0, 1, 2}, {0, 2, 3}};
        value.edges = {{0, 1}, {1, 2}, {2, 0}, {2, 3}};
        value.creases = {0.5, 1.25};
        DRW_MeshPropertyOverride overrideData;
        overrideData.subEntityMarker = 7;
        overrideData.propertyTypes = {0, 2};
        value.propertyOverrides.push_back(overrideData);
        return value;
    };
    const auto sameMesh = [](const DRW_Mesh& actual, const DRW_Mesh& expected) {
        if (actual.version != expected.version
            || actual.blendCrease != expected.blendCrease
            || actual.subdivisionLevel != expected.subdivisionLevel
            || actual.vertices.size() != expected.vertices.size()
            || actual.faces != expected.faces || actual.edges != expected.edges
            || actual.creases != expected.creases
            || actual.propertyOverrides.size() != expected.propertyOverrides.size())
            return false;
        for (std::size_t i = 0u; i < actual.vertices.size(); ++i) {
            if (actual.vertices[i].x != expected.vertices[i].x
                || actual.vertices[i].y != expected.vertices[i].y
                || actual.vertices[i].z != expected.vertices[i].z)
                return false;
        }
        for (std::size_t i = 0u; i < actual.propertyOverrides.size(); ++i) {
            if (actual.propertyOverrides[i].subEntityMarker
                    != expected.propertyOverrides[i].subEntityMarker
                || actual.propertyOverrides[i].propertyTypes
                    != expected.propertyOverrides[i].propertyTypes)
                return false;
        }
        return true;
    };
    class MeshExport final : public dx_iface {
    public:
        MeshExport(dxfRW& codec, DRW_Mesh source) : output(codec), mesh(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeEntities() override { written = output.writeMesh(&mesh); }
        bool finalizeDxfWrite() override { return written; }
        dxfRW& output;
        dx_data storage;
        DRW_Mesh mesh;
        bool written = false;
    };
    class MeshReadback final : public dx_iface {
    public:
        MeshReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addMesh(const DRW_Mesh& value) override {
            mesh = value;
            ++count;
        }
        dx_data storage;
        DRW_Mesh mesh;
        unsigned count = 0u;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version expectedVersion) {
        dxfRW reader(path.string().c_str());
        MeshReadback probe;
        const bool read = reader.read(&probe, true);
        DRW_Mesh expected = makeMesh();
        if (probe.count == 1u)
            expected.handle = probe.mesh.handle;
        return read && reader.getSourceVersion() == expectedVersion
            && probe.count == 1u && probe.mesh.handle != 0u
            && sameMesh(probe.mesh, expected);
    };
    const std::array<std::pair<DRW::Version, const char*>, 7> versions = {{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "prior mesh destination\n";
    for (const bool binary : {false, true}) {
        const auto output = directory
            / (binary ? "mesh-refusal-binary.dxf" : "mesh-refusal-ascii.dxf");
        const auto expectedPath = directory
            / (binary ? "mesh-retry-expected-binary.dxf"
                      : "mesh-retry-expected-ascii.dxf");
        if (!clearStagedOutput(output) || !clearStagedOutput(expectedPath))
            return fail("could not clear refusal/retry staging files");
        {
            dxfRW codec(expectedPath.string().c_str());
            MeshExport adapter(codec, makeMesh());
            if (!codec.write(&adapter, DRW::AC1014, binary) || !adapter.written)
                return fail("could not create refusal/retry reference output");
        }
        std::string expectedBytes;
        if (!readBytes(expectedPath, expectedBytes))
            return fail("could not read refusal/retry reference output");
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
            if (!prior.good())
                return fail("could not seed refused destination");
        }
        dxfRW codec(output.string().c_str());
        MeshExport adapter(codec, makeMesh());
        const DRW_Mesh original(adapter.mesh);
        if (codec.write(&adapter, DRW::AC1009, binary) || adapter.written
            || !sameMesh(adapter.mesh, original)
            || adapter.mesh.handle != original.handle)
            return fail("unsupported AC1009 route was not refused atomically");
        std::string afterRefusal;
        if (!readBytes(output, afterRefusal) || afterRefusal != sentinel
            || hasStagedOutput(output))
            return fail("AC1009 refusal changed destination state");
        if (!codec.write(&adapter, DRW::AC1014, binary) || !adapter.written
            || !sameMesh(adapter.mesh, original)
            || adapter.mesh.handle != original.handle)
            return fail("same-writer AC1014 retry failed");
        std::string retryBytes;
        if (!readBytes(output, retryBytes) || retryBytes != expectedBytes
            || !readbackMatches(output, DRW::AC1014)
            || hasStagedOutput(output))
            return fail("AC1014 retry differs from clean output");
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        std::filesystem::remove(expectedPath, ignored);
    }
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("mesh-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                MeshExport adapter(codec, makeMesh());
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.written)
                    return fail("calibration write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                MeshExport adapter(codec, makeMesh());
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || !adapter.written || allocationFailed
                    || allocationCount <= 0 || !readBytes(output, expectedBytes)
                    || !readbackMatches(output, version.first))
                    return fail("calibration write/readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                MeshExport adapter(codec, makeMesh());
                const DRW_Mesh original(adapter.mesh);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version.first, binary);
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                if (wrote || !injected || !readBytes(output, afterFailure)
                    || afterFailure != sentinel || !sameMesh(adapter.mesh, original)
                    || adapter.mesh.handle != original.handle
                    || hasStagedOutput(output))
                    return fail("injected failure changed caller or destination");
                const bool retried = codec.write(&adapter, version.first, binary)
                    && adapter.written;
                std::string retryBytes;
                if (!retried || !sameMesh(adapter.mesh, original)
                    || adapter.mesh.handle != original.handle
                    || !readBytes(output, retryBytes)
                    || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first)
                    || hasStagedOutput(output))
                    return fail("same-writer retry or typed readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "MESH " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
        }
    }
    return true;
}

DRW_Viewport makeAllocationViewport(DRW::Version targetVersion) {
    DRW_Viewport value;
    value.handle = 0xDA60u;
    value.space = DRW::PaperSpace;
    value.basePoint = DRW_Coord(5.0, 6.0, 7.0);
    value.pswidth = 210.0;
    value.psheight = 148.0;
    value.vpstatus = 1;
    value.vpID = 2;
    value.centerPX = 105.0;
    value.centerPY = 74.0;
    value.snapPX = 1.5;
    value.snapPY = 2.5;
    value.snapSpPX = 3.5;
    value.snapSpPY = 4.5;
    value.gridSpX = 5.5;
    value.gridSpY = 6.5;
    value.viewDir = DRW_Coord(1.0, 2.0, 3.0);
    value.viewTarget = DRW_Coord(10.0, 20.0, 30.0);
    value.viewLength = 55.0;
    value.frontClip = 0.25;
    value.backClip = 500.0;
    value.viewHeight = 90.0;
    value.snapAngle = 30.0;
    value.twistAngle = 45.0;
    value.circleZoom = 137.0;
    value.majorGridLines = targetVersion > DRW::AC1018 ? 5 : 0;
    value.statusFlags = 0xA51;
    value.styleSheet = "viewport-style-sheet";
    value.renderMode = 2;
    value.ucsPerViewport = true;
    value.ucsAtOrigin = true;
    value.ucsOrigin = DRW_Coord(7.0, 8.0, 9.0);
    value.ucsXAxis = DRW_Coord(0.0, 1.0, 0.0);
    value.ucsYAxis = DRW_Coord(-1.0, 0.0, 0.0);
    value.ucsElevation = 11.0;
    value.ucsOrthographicType = 4;
    value.shadePlotMode = targetVersion > DRW::AC1015 ? 3 : 0;
    if (targetVersion > DRW::AC1018) {
        value.useDefaultLighting = false;
        value.defaultLightingType = 0;
        value.brightness = 0.4;
        value.contrast = 0.6;
        value.ambientColor = 42u;
        value.ambientColorRgb = 0x123456;
        value.ambientColorName = "Named Ambient";
    }
    if (targetVersion <= DRW::AC1009) {
        const DRW_Viewport defaults;
        value.snapPX = defaults.snapPX;
        value.snapPY = defaults.snapPY;
        value.snapSpPX = defaults.snapSpPX;
        value.snapSpPY = defaults.snapSpPY;
        value.gridSpX = defaults.gridSpX;
        value.gridSpY = defaults.gridSpY;
        value.viewDir = defaults.viewDir;
        value.viewTarget = defaults.viewTarget;
        value.viewLength = defaults.viewLength;
        value.frontClip = defaults.frontClip;
        value.backClip = defaults.backClip;
        value.viewHeight = defaults.viewHeight;
        value.snapAngle = defaults.snapAngle;
        value.twistAngle = defaults.twistAngle;
        value.circleZoom = defaults.circleZoom;
        value.majorGridLines = defaults.majorGridLines;
        value.statusFlags = defaults.statusFlags;
        value.styleSheet = defaults.styleSheet;
        value.renderMode = defaults.renderMode;
        value.ucsPerViewport = defaults.ucsPerViewport;
        value.ucsAtOrigin = defaults.ucsAtOrigin;
        value.ucsOrigin = defaults.ucsOrigin;
        value.ucsXAxis = defaults.ucsXAxis;
        value.ucsYAxis = defaults.ucsYAxis;
        value.ucsElevation = defaults.ucsElevation;
        value.ucsOrthographicType = defaults.ucsOrthographicType;
        value.shadePlotMode = defaults.shadePlotMode;
        value.useDefaultLighting = defaults.useDefaultLighting;
        value.defaultLightingType = defaults.defaultLightingType;
        value.brightness = defaults.brightness;
        value.contrast = defaults.contrast;
        value.ambientColor = defaults.ambientColor;
        value.ambientColorRgb = defaults.ambientColorRgb;
        value.ambientColorName = defaults.ambientColorName;
    }
    return value;
}

bool runViewportVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "VIEWPORT version allocation transaction: "
                  << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto sameViewport = [](const DRW_Viewport& a,
                                 const DRW_Viewport& b) {
        return a.basePoint.x == b.basePoint.x
            && a.basePoint.y == b.basePoint.y
            && a.basePoint.z == b.basePoint.z
            && a.pswidth == b.pswidth && a.psheight == b.psheight
            && a.vpstatus == b.vpstatus && a.vpID == b.vpID
            && a.centerPX == b.centerPX && a.centerPY == b.centerPY
            && a.snapPX == b.snapPX && a.snapPY == b.snapPY
            && a.snapSpPX == b.snapSpPX && a.snapSpPY == b.snapSpPY
            && a.gridSpX == b.gridSpX && a.gridSpY == b.gridSpY
            && a.viewDir.x == b.viewDir.x && a.viewDir.y == b.viewDir.y
            && a.viewDir.z == b.viewDir.z
            && a.viewTarget.x == b.viewTarget.x
            && a.viewTarget.y == b.viewTarget.y
            && a.viewTarget.z == b.viewTarget.z
            && a.viewLength == b.viewLength && a.frontClip == b.frontClip
            && a.backClip == b.backClip && a.viewHeight == b.viewHeight
            && a.snapAngle == b.snapAngle && a.twistAngle == b.twistAngle
            && a.circleZoom == b.circleZoom
            && a.majorGridLines == b.majorGridLines
            && a.statusFlags == b.statusFlags && a.styleSheet == b.styleSheet
            && a.renderMode == b.renderMode
            && a.ucsPerViewport == b.ucsPerViewport
            && a.ucsAtOrigin == b.ucsAtOrigin
            && a.ucsOrigin.x == b.ucsOrigin.x
            && a.ucsOrigin.y == b.ucsOrigin.y
            && a.ucsOrigin.z == b.ucsOrigin.z
            && a.ucsXAxis.x == b.ucsXAxis.x
            && a.ucsXAxis.y == b.ucsXAxis.y
            && a.ucsXAxis.z == b.ucsXAxis.z
            && a.ucsYAxis.x == b.ucsYAxis.x
            && a.ucsYAxis.y == b.ucsYAxis.y
            && a.ucsYAxis.z == b.ucsYAxis.z
            && a.ucsElevation == b.ucsElevation
            && a.ucsOrthographicType == b.ucsOrthographicType
            && a.shadePlotMode == b.shadePlotMode
            && a.useDefaultLighting == b.useDefaultLighting
            && a.defaultLightingType == b.defaultLightingType
            && a.brightness == b.brightness && a.contrast == b.contrast
            && a.ambientColor == b.ambientColor
            && a.ambientColorRgb == b.ambientColorRgb
            && a.ambientColorName == b.ambientColorName;
    };
    class ViewportExport final : public dx_iface {
    public:
        ViewportExport(dxfRW& codec, DRW_Viewport source)
            : output(codec), viewport(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeEntities() override {
            written = output.writeViewport(&viewport);
        }
        bool finalizeDxfWrite() override { return written; }
        dxfRW& output;
        dx_data storage;
        DRW_Viewport viewport;
        bool written = false;
    };
    class ViewportReadback final : public dx_iface {
    public:
        ViewportReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addViewport(const DRW_Viewport& value) override {
            viewport = value;
            ++count;
        }
        dx_data storage;
        DRW_Viewport viewport;
        unsigned count = 0u;
    };
    const auto readbackMatchesProfile = [&](
        const std::filesystem::path& path, DRW::Version version,
        const DRW_Viewport& source) {
        dxfRW reader(path.string().c_str());
        ViewportReadback probe;
        DRW_Viewport expected(source);
        const bool read = reader.read(&probe, true);
        if (probe.count == 1u)
            expected.handle = probe.viewport.handle;
        return read && reader.getSourceVersion() == version
            && probe.count == 1u && probe.viewport.handle != 0u
            && sameViewport(probe.viewport, expected);
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version version) {
        return readbackMatchesProfile(path, version, makeAllocationViewport(version));
    };
    const std::array<std::pair<DRW::Version, const char*>, 8> versions = {{
        {DRW::AC1009, "AC1009"}, {DRW::AC1014, "AC1014"},
        {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "prior viewport destination\n";
    const auto refusalThenUpgrade = [&](const char* label,
                                        DRW::Version refusedVersion,
                                        DRW::Version supportedVersion,
                                        const auto& mutate) {
        for (const bool binary : {false, true}) {
            const std::string stem = std::string("viewport-loss-") + label
                + (binary ? "-binary" : "-ascii");
            const auto output = directory / (stem + ".dxf");
            const auto expectedPath = directory / (stem + "-expected.dxf");
            if (!clearStagedOutput(output) || !clearStagedOutput(expectedPath))
                return false;
            DRW_Viewport source = makeAllocationViewport(supportedVersion);
            mutate(source);
            {
                dxfRW expectedCodec(expectedPath.string().c_str());
                ViewportExport expectedAdapter(expectedCodec, source);
                if (!expectedCodec.write(&expectedAdapter, supportedVersion, binary)
                    || !expectedAdapter.written)
                    return false;
            }
            std::string expectedBytes;
            if (!readBytes(expectedPath, expectedBytes))
                return false;
            {
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior.good())
                    return false;
            }
            dxfRW codec(output.string().c_str());
            ViewportExport adapter(codec, source);
            const DRW_Viewport original(adapter.viewport);
            if (codec.write(&adapter, refusedVersion, binary)
                || adapter.written || !sameViewport(adapter.viewport, original)
                || adapter.viewport.handle != original.handle)
                return false;
            std::string afterRefusal;
            if (!readBytes(output, afterRefusal) || afterRefusal != sentinel
                || hasStagedOutput(output))
                return false;
            if (!codec.write(&adapter, supportedVersion, binary)
                || !adapter.written || !sameViewport(adapter.viewport, original)
                || adapter.viewport.handle != original.handle)
                return false;
            std::string retryBytes;
            const bool passed = readBytes(output, retryBytes)
                && retryBytes == expectedBytes
                && readbackMatchesProfile(output, supportedVersion, source)
                && !hasStagedOutput(output);
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            std::filesystem::remove(expectedPath, ignored);
            if (!passed)
                return false;
        }
        return true;
    };
    const auto refuseUnrepresentable = [&](const char* label,
                                           DRW::Version target,
                                           const auto& mutate,
                                           const auto& inspect) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("viewport-unrepresentable-") + label
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return false;
            {
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior.good())
                    return false;
            }
            dxfRW codec(output.string().c_str());
            ViewportExport adapter(codec, makeAllocationViewport(target));
            mutate(adapter.viewport);
            const auto originalValue = inspect(adapter.viewport);
            const DRW_Viewport original(adapter.viewport);
            const bool wrote = codec.write(&adapter, target, binary);
            std::string afterRefusal;
            const bool passed = !wrote && !adapter.written
                && inspect(adapter.viewport) == originalValue
                && sameViewport(adapter.viewport, original)
                && adapter.viewport.handle == original.handle
                && readBytes(output, afterRefusal)
                && afterRefusal == sentinel && !hasStagedOutput(output);
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
            if (!passed)
                return false;
        }
        return true;
    };
    if (!refusalThenUpgrade("r12-fields", DRW::AC1009, DRW::AC1014,
            [](DRW_Viewport&) {}))
        return fail("R12 target silently accepted nondefault post-R12 state");
    if (!refusalThenUpgrade("major-grid", DRW::AC1018, DRW::AC1021,
            [](DRW_Viewport& value) { value.majorGridLines = 7; }))
        return fail("older target silently accepted nondefault major-grid count");
    if (!refusalThenUpgrade("shade-plot", DRW::AC1015, DRW::AC1018,
            [](DRW_Viewport& value) { value.shadePlotMode = 2; }))
        return fail("older target silently accepted nondefault shade-plot mode");
    if (!refusalThenUpgrade("lighting", DRW::AC1018, DRW::AC1021,
            [](DRW_Viewport& value) { value.ambientColorName = "Newer book color"; }))
        return fail("older target silently accepted nondefault ambient-light state");
    if (!refuseUnrepresentable("clip-boundary", DRW::AC1014,
            [](DRW_Viewport& value) { value.clipBoundaryHandle = 0xDA71u; },
            [](const DRW_Viewport& value) { return value.clipBoundaryHandle; })
        || !refuseUnrepresentable("named-ucs", DRW::AC1014,
            [](DRW_Viewport& value) { value.namedUcsHandle = 0xDA72u; },
            [](const DRW_Viewport& value) { return value.namedUcsHandle; })
        || !refuseUnrepresentable("base-ucs", DRW::AC1014,
            [](DRW_Viewport& value) { value.baseUcsHandle = 0xDA73u; },
            [](const DRW_Viewport& value) { return value.baseUcsHandle; })
        || !refuseUnrepresentable("visual-style", DRW::AC1018,
            [](DRW_Viewport& value) { value.visualStyleHandle = 0xDA74u; },
            [](const DRW_Viewport& value) { return value.visualStyleHandle; })
        || !refuseUnrepresentable("frozen-layer", DRW::AC1009,
            [](DRW_Viewport& value) {
                value.frozenLayerHandles = {0xDA75u};
            },
            [](const DRW_Viewport& value) {
                return value.frozenLayerHandles;
            }))
        return fail("older target silently accepted an unrepresentable reference");
    for (const bool binary : {false, true}) {
        const auto output = directory
            / (binary ? "viewport-refusal-binary.dxf"
                      : "viewport-refusal-ascii.dxf");
        const auto expectedPath = directory
            / (binary ? "viewport-retry-expected-binary.dxf"
                      : "viewport-retry-expected-ascii.dxf");
        if (!clearStagedOutput(output) || !clearStagedOutput(expectedPath))
            return fail("could not clear refusal/retry staging files");
        {
            dxfRW codec(expectedPath.string().c_str());
            ViewportExport adapter(codec, makeAllocationViewport(DRW::AC1014));
            if (!codec.write(&adapter, DRW::AC1014, binary) || !adapter.written)
                return fail("could not create refusal/retry reference output");
        }
        std::string expectedBytes;
        if (!readBytes(expectedPath, expectedBytes))
            return fail("could not read refusal/retry reference output");
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
            if (!prior.good())
                return fail("could not seed refused destination");
        }
        dxfRW codec(output.string().c_str());
        ViewportExport adapter(codec, makeAllocationViewport(DRW::AC1014));
        const DRW_Viewport original(adapter.viewport);
        if (codec.write(&adapter, DRW::AC1012, binary) || adapter.written
            || !sameViewport(adapter.viewport, original)
            || adapter.viewport.handle != original.handle)
            return fail("unsupported AC1012 route was not refused atomically");
        std::string afterRefusal;
        if (!readBytes(output, afterRefusal) || afterRefusal != sentinel
            || hasStagedOutput(output))
            return fail("AC1012 refusal changed destination state");
        if (!codec.write(&adapter, DRW::AC1014, binary) || !adapter.written
            || !sameViewport(adapter.viewport, original)
            || adapter.viewport.handle != original.handle)
            return fail("same-writer AC1014 retry failed");
        std::string retryBytes;
        if (!readBytes(output, retryBytes) || retryBytes != expectedBytes
            || !readbackMatches(output, DRW::AC1014)
            || hasStagedOutput(output))
            return fail("AC1014 retry differs from clean output");
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
        std::filesystem::remove(expectedPath, ignored);
    }
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("viewport-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                ViewportExport adapter(codec, makeAllocationViewport(version.first));
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.written)
                    return fail("calibration write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                ViewportExport adapter(codec, makeAllocationViewport(version.first));
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || !adapter.written || allocationFailed
                    || allocationCount <= 0 || !readBytes(output, expectedBytes)
                    || !readbackMatches(output, version.first))
                    return fail("calibration write/readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                ViewportExport adapter(codec, makeAllocationViewport(version.first));
                const DRW_Viewport original(adapter.viewport);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version.first, binary);
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                if (wrote || !injected || !readBytes(output, afterFailure)
                    || afterFailure != sentinel
                    || !sameViewport(adapter.viewport, original)
                    || adapter.viewport.handle != original.handle
                    || hasStagedOutput(output))
                    return fail("injected failure changed caller or destination");
                const bool retried = codec.write(&adapter, version.first, binary)
                    && adapter.written;
                std::string retryBytes;
                if (!retried || !sameViewport(adapter.viewport, original)
                    || adapter.viewport.handle != original.handle
                    || !readBytes(output, retryBytes)
                    || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first)
                    || hasStagedOutput(output))
                    return fail("same-writer retry or typed readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "VIEWPORT " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
        }
    }
    return true;
}

bool runCameraSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "CAMERA allocation transaction: " << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const DRW_View sourceView = [] {
        DRW_View value;
        value.handle = 0xDA31u;
        value.name = "CAMERA_VIEW_MATRIX";
        value.size = DRW_Coord(640.0, 480.0, 0.0);
        value.center = DRW_Coord(0.5, 0.5, 0.0);
        value.viewDirectionFromTarget = DRW_Coord(0.0, 0.0, 1.0);
        value.targetPoint = DRW_Coord(10.0, 20.0, 30.0);
        return value;
    }();
    const auto makeCamera = [] {
        DRW_Camera value;
        value.handle = 0xDA30u;
        value.m_viewHandle = 0xDA31u;
        return value;
    };
    const auto sameView = [](const DRW_View& a, const DRW_View& b) {
        return a.handle == b.handle && a.name == b.name
            && a.size.x == b.size.x && a.size.y == b.size.y
            && a.size.z == b.size.z && a.center.x == b.center.x
            && a.center.y == b.center.y
            && a.viewDirectionFromTarget.x == b.viewDirectionFromTarget.x
            && a.viewDirectionFromTarget.y == b.viewDirectionFromTarget.y
            && a.viewDirectionFromTarget.z == b.viewDirectionFromTarget.z
            && a.targetPoint.x == b.targetPoint.x
            && a.targetPoint.y == b.targetPoint.y
            && a.targetPoint.z == b.targetPoint.z;
    };
    class CameraExport final : public dx_iface {
    public:
        CameraExport(dxfRW& codec, DRW_View view, DRW_Camera source)
            : output(codec), camera(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
            storage.views.push_back(std::move(view));
        }
        void writeEntities() override { written = output.writeCamera(&camera); }
        bool finalizeDxfWrite() override { return written; }
        dxfRW& output;
        dx_data storage;
        DRW_Camera camera;
        bool written = false;
    };
    class CameraReadback final : public dx_iface {
    public:
        CameraReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addView(const DRW_View& value) override {
            view = value;
            hasView = true;
        }
        void addCamera(const DRW_Camera& value) override {
            camera = value;
            hasCamera = true;
        }
        dx_data storage;
        DRW_View view;
        DRW_Camera camera;
        bool hasView = false;
        bool hasCamera = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version expectedVersion) {
        dxfRW reader(path.string().c_str());
        CameraReadback probe;
        const bool read = reader.read(&probe, true);
        DRW_View expectedView = sourceView;
        if (probe.hasView)
            expectedView.handle = probe.view.handle;
        return read
            && reader.getSourceVersion() == expectedVersion
            && probe.hasView && probe.hasCamera
            && sameView(probe.view, expectedView)
            && probe.view.handle != 0u && probe.camera.handle != 0u
            && probe.camera.m_viewHandle == probe.view.handle;
    };
    const std::array<std::pair<DRW::Version, const char*>, 6> versions = {{
        {DRW::AC1015, "AC1015"}, {DRW::AC1018, "AC1018"},
        {DRW::AC1021, "AC1021"}, {DRW::AC1024, "AC1024"},
        {DRW::AC1027, "AC1027"}, {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "prior camera document\n";
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("camera-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                CameraExport adapter(codec, sourceView, makeCamera());
                if (!codec.write(&adapter, version.first, binary))
                    return fail("warm-up write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                CameraExport adapter(codec, sourceView, makeCamera());
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || allocationFailed || allocationCount <= 0
                    || !readBytes(output, expectedBytes))
                    return fail("calibration write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                                       std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                CameraExport adapter(codec, sourceView, makeCamera());
                const std::uint32_t sourceCameraHandle = adapter.camera.handle;
                const std::uint32_t sourceViewHandle =
                    adapter.camera.m_viewHandle;
                const DRW_View originalView = adapter.storage.views.front();
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version.first, binary);
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                const bool bytesRead = readBytes(output, afterFailure);
                const auto& context = *codec.getWritingContext();
                const bool identitiesRolledBack =
                    context.sourceHandleToMintedMap.empty()
                    && context.sourceHandleToWrittenObjectMap.empty()
                    && context.writtenSourceEntityHandles.empty()
                    && context.ambiguousSourceHandles.empty();
                const bool callerSame = adapter.camera.handle == sourceCameraHandle
                    && adapter.camera.m_viewHandle == sourceViewHandle
                    && adapter.storage.views.size() == 1u
                    && sameView(adapter.storage.views.front(), originalView);
                const bool stageRemains = hasStagedOutput(output);
                if (wrote || !injected || !bytesRead || afterFailure != sentinel
                    || !identitiesRolledBack || !callerSame || stageRemains)
                    return fail("injected allocation failure changed state");
                const bool retried = codec.write(&adapter, version.first, binary);
                std::string retryBytes;
                if (!retried || adapter.camera.handle != sourceCameraHandle
                    || adapter.camera.m_viewHandle != sourceViewHandle
                    || adapter.storage.views.size() != 1u
                    || !sameView(adapter.storage.views.front(), originalView)
                    || !readBytes(output, retryBytes)
                    || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first)
                    || hasStagedOutput(output))
                    return fail("same-codec retry or graph readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "CAMERA " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", graph rollback/retry/readback=PASS\n";
        }
    }
    return true;
}

bool runLightEntitySweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "LIGHT entity allocation transaction: " << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto makeLight = [] {
        DRW_Light value;
        value.handle = 0xDA30u;
        value.m_classVersion = 1u;
        value.m_name = "ALLOCATION_MATRIX_LIGHT";
        value.m_type = 2u;
        value.m_status = true;
        value.m_color = 3u;
        value.m_plotGlyph = true;
        value.m_intensity = 2.5;
        value.m_position = DRW_Coord(10.0, 11.0, 12.0);
        value.m_target = DRW_Coord(13.0, 14.0, 15.0);
        value.m_attenuationType = 1u;
        value.m_useAttenuationLimits = true;
        value.m_attenuationStartLimit = 0.5;
        value.m_attenuationEndLimit = 12.5;
        value.m_hotspotAngle = 0.25;
        value.m_falloffAngle = 0.75;
        value.m_castShadows = true;
        value.m_shadowType = 1u;
        value.m_shadowMapSize = 512u;
        value.m_shadowMapSoftness = 2u;
        return value;
    };
    const auto sameLight = [](const DRW_Light& a, const DRW_Light& b) {
        return a.handle == b.handle && a.m_classVersion == b.m_classVersion
            && a.m_name == b.m_name && a.m_type == b.m_type
            && a.m_status == b.m_status && a.m_color == b.m_color
            && a.m_colorRgb == b.m_colorRgb
            && a.m_plotGlyph == b.m_plotGlyph
            && a.m_intensity == b.m_intensity
            && a.m_position.x == b.m_position.x
            && a.m_position.y == b.m_position.y
            && a.m_position.z == b.m_position.z
            && a.m_target.x == b.m_target.x
            && a.m_target.y == b.m_target.y
            && a.m_target.z == b.m_target.z
            && a.m_attenuationType == b.m_attenuationType
            && a.m_useAttenuationLimits == b.m_useAttenuationLimits
            && a.m_attenuationStartLimit == b.m_attenuationStartLimit
            && a.m_attenuationEndLimit == b.m_attenuationEndLimit
            && a.m_hotspotAngle == b.m_hotspotAngle
            && a.m_falloffAngle == b.m_falloffAngle
            && a.m_castShadows == b.m_castShadows
            && a.m_shadowType == b.m_shadowType
            && a.m_shadowMapSize == b.m_shadowMapSize
            && a.m_shadowMapSoftness == b.m_shadowMapSoftness;
    };
    class LightExport final : public dx_iface {
    public:
        LightExport(dxfRW& codec, DRW_Light source)
            : output(codec), light(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeEntities() override { written = output.writeLight(&light); }
        bool finalizeDxfWrite() override { return written; }
        dxfRW& output;
        dx_data storage;
        DRW_Light light;
        bool written = false;
    };
    class LightReadback final : public dx_iface {
    public:
        LightReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addLight(const DRW_Light& value) override {
            light = value;
            found = true;
        }
        dx_data storage;
        DRW_Light light;
        bool found = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version expectedVersion) {
        dxfRW reader(path.string().c_str());
        LightReadback probe;
        const bool read = reader.read(&probe, true);
        DRW_Light expected = makeLight();
        if (probe.found)
            expected.handle = probe.light.handle;
        return read && reader.getSourceVersion() == expectedVersion
            && probe.found && probe.light.handle != 0u
            && sameLight(probe.light, expected);
    };
    const std::array<std::pair<DRW::Version, const char*>, 4> versions = {{
        {DRW::AC1021, "AC1021"}, {DRW::AC1024, "AC1024"},
        {DRW::AC1027, "AC1027"}, {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "previous complete document\n";
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("light-entity-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                LightExport adapter(codec, makeLight());
                if (!codec.write(&adapter, version.first, binary))
                    return fail("warm-up write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                LightExport adapter(codec, makeLight());
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || allocationFailed || allocationCount <= 0
                    || !readBytes(output, expectedBytes))
                    return fail("calibration write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                                       std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                LightExport adapter(codec, makeLight());
                const DRW_Light original(adapter.light);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version.first, binary);
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                const bool bytesRead = readBytes(output, afterFailure);
                const auto& context = *codec.getWritingContext();
                const bool identitiesRolledBack =
                    context.sourceHandleToMintedMap.empty()
                    && context.sourceHandleToWrittenObjectMap.empty()
                    && context.writtenSourceEntityHandles.empty()
                    && context.ambiguousSourceHandles.empty();
                const bool stageRemains = hasStagedOutput(output);
                if (wrote || !injected || !bytesRead || afterFailure != sentinel
                    || !sameLight(adapter.light, original)
                    || !identitiesRolledBack || stageRemains)
                    return fail("injected allocation failure changed state");
                const bool retried = codec.write(&adapter, version.first, binary);
                std::string retryBytes;
                const bool retryRead = readBytes(output, retryBytes);
                const bool readback = retryRead
                    && readbackMatches(output, version.first);
                const bool staged = hasStagedOutput(output);
                if (!retried || !sameLight(adapter.light, original)
                    || !retryRead || retryBytes != expectedBytes
                    || !readback || staged) {
                    std::cerr << "version=" << version.second << " binary="
                              << binary << " retried=" << retried
                              << " callerSame=" << sameLight(adapter.light, original)
                              << " retryRead=" << retryRead
                              << " bytesMatch=" << (retryBytes == expectedBytes)
                              << " readback=" << readback << " staged=" << staged
                              << '\n';
                    return fail("same-codec retry or typed readback failed");
                }
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "LIGHT entity " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
        }
    }
    return true;
}

bool runOleFrameVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "OLE frame version allocation transaction: "
                  << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto makePayload = [](std::uint8_t seed) {
        std::vector<std::uint8_t> bytes(130u);
        for (std::size_t i = 0u; i < bytes.size(); ++i)
            bytes[i] = static_cast<std::uint8_t>(seed + i * 17u);
        return bytes;
    };
    const auto makeOle2 = [&] {
        DRW_Ole2Frame value;
        value.m_oleVersion = 2u;
        value.m_oleClient = "LibreCAD-OLE2";
        value.m_pt1 = DRW_Coord(1.0, 2.0, 3.0);
        value.m_pt2 = DRW_Coord(4.0, 5.0, 6.0);
        value.m_flags = 2u;
        value.m_mode = 1u;
        value.m_lockAspect = 1u;
        value.m_payloadBytes = makePayload(0x21u);
        value.m_payloadPresent = true;
        value.m_declaredPayloadLength =
            static_cast<std::uint32_t>(value.m_payloadBytes.size());
        return value;
    };
    const auto makeOle = [&] {
        DRW_OleFrame value;
        value.m_flags = 1u;
        value.m_payloadBytes = makePayload(0x47u);
        value.m_payloadPresent = true;
        value.m_declaredPayloadLength =
            static_cast<std::uint32_t>(value.m_payloadBytes.size());
        return value;
    };
    const auto sameOle2 = [](const DRW_Ole2Frame& actual,
                             const DRW_Ole2Frame& expected) {
        return actual.handle == expected.handle
            && actual.m_oleVersion == expected.m_oleVersion
            && actual.m_oleClient == expected.m_oleClient
            && actual.m_pt1.x == expected.m_pt1.x
            && actual.m_pt1.y == expected.m_pt1.y
            && actual.m_pt1.z == expected.m_pt1.z
            && actual.m_pt2.x == expected.m_pt2.x
            && actual.m_pt2.y == expected.m_pt2.y
            && actual.m_pt2.z == expected.m_pt2.z
            && actual.m_flags == expected.m_flags
            && actual.m_mode == expected.m_mode
            && actual.m_lockAspect == expected.m_lockAspect
            && actual.m_payloadBytes == expected.m_payloadBytes;
    };
    const auto sameOle = [](const DRW_OleFrame& actual,
                            const DRW_OleFrame& expected) {
        return actual.handle == expected.handle
            && actual.m_flags == expected.m_flags
            && actual.m_payloadBytes == expected.m_payloadBytes;
    };
    class OleExport final : public dx_iface {
    public:
        OleExport(dxfRW& codec, DRW_Ole2Frame framed, DRW_OleFrame legacy)
            : output(codec), ole2(std::move(framed)), ole(std::move(legacy)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeEntities() override {
            wroteOle2 = output.writeOle2Frame(&ole2);
            wroteOle = wroteOle2 && output.writeOleFrame(&ole);
        }
        bool finalizeDxfWrite() override { return wroteOle; }
        dxfRW& output;
        dx_data storage;
        DRW_Ole2Frame ole2;
        DRW_OleFrame ole;
        bool wroteOle2 = false;
        bool wroteOle = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version expectedVersion) {
        dx_data decoded;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &decoded, false)
            || decoded.sourceVersion != expectedVersion
            || decoded.mBlock == nullptr || decoded.mBlock->ent.size() != 2u) {
            std::cerr << "  RAY/XLINE inventory/import mismatch\n";
            return false;
        }
        const auto firstEntity = decoded.mBlock->ent.begin();
        const auto* actualOle2 = dynamic_cast<const DRW_Ole2Frame*>(
            *firstEntity);
        const auto* actualOle = dynamic_cast<const DRW_OleFrame*>(
            *std::next(firstEntity));
        DRW_Ole2Frame expectedOle2 = makeOle2();
        DRW_OleFrame expectedOle = makeOle();
        if (actualOle2 != nullptr)
            expectedOle2.handle = actualOle2->handle;
        if (actualOle != nullptr)
            expectedOle.handle = actualOle->handle;
        return actualOle2 != nullptr && actualOle != nullptr
            && actualOle2->handle != 0u && actualOle->handle != 0u
            && sameOle2(*actualOle2, expectedOle2)
            && sameOle(*actualOle, expectedOle)
            && actualOle2->m_payloadPresent && actualOle->m_payloadPresent;
    };
    const std::array<std::pair<DRW::Version, const char*>, 7> versions = {{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "previous complete OLE destination\n";
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("ole-frames-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                OleExport adapter(codec, makeOle2(), makeOle());
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.wroteOle2 || !adapter.wroteOle)
                    return fail("warm-up write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                OleExport adapter(codec, makeOle2(), makeOle());
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || !adapter.wroteOle2 || !adapter.wroteOle
                    || allocationFailed || allocationCount <= 0
                    || !readBytes(output, expectedBytes)
                    || !readbackMatches(output, version.first))
                    return fail("calibration write/readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                OleExport adapter(codec, makeOle2(), makeOle());
                const DRW_Ole2Frame originalOle2(adapter.ole2);
                const DRW_OleFrame originalOle(adapter.ole);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version.first, binary);
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                const bool bytesRead = readBytes(output, afterFailure);
                const bool callerSame = sameOle2(adapter.ole2, originalOle2)
                    && sameOle(adapter.ole, originalOle);
                const auto& context = *codec.getWritingContext();
                const bool identitiesRolledBack =
                    context.sourceHandleToMintedMap.empty()
                    && context.sourceHandleToWrittenObjectMap.empty()
                    && context.writtenSourceEntityHandles.empty()
                    && context.ambiguousSourceHandles.empty();
                if (wrote || !injected || !bytesRead || afterFailure != sentinel
                    || !callerSame || !identitiesRolledBack
                    || hasStagedOutput(output)) {
                    std::cerr << "version=" << version.second << " binary="
                              << binary << " offset=" << offset
                              << " wrote=" << wrote << " injected=" << injected
                              << " destination=" << (afterFailure == sentinel)
                              << " caller=" << callerSame << '\n';
                    return fail("injected failure changed caller or destination state");
                }
                const bool retried = codec.write(&adapter, version.first, binary)
                    && adapter.wroteOle2 && adapter.wroteOle;
                std::string retryBytes;
                const bool retryRead = readBytes(output, retryBytes);
                if (!retried || !sameOle2(adapter.ole2, originalOle2)
                    || !sameOle(adapter.ole, originalOle)
                    || !retryRead || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first)
                    || hasStagedOutput(output))
                    return fail("same-writer retry or typed readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "OLEFRAME/OLE2FRAME " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
        }
    }
    return true;
}

bool runRayXlineVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "RAY/XLINE version allocation transaction: "
                  << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto makeRay = [] {
        DRW_Ray value;
        value.basePoint = DRW_Coord(1.25, -2.5, 3.75);
        value.secPoint = DRW_Coord(0.0, 0.0, 1.0);
        return value;
    };
    const auto makeXline = [] {
        DRW_Xline value;
        value.basePoint = DRW_Coord(-7.0, 8.5, 9.25);
        value.secPoint = DRW_Coord(1.0, 0.0, 0.0);
        return value;
    };
    const auto sameDirection = [](const DRW_Line& actual,
                                  const DRW_Line& expected) {
        return actual.handle == expected.handle
            && actual.basePoint.x == expected.basePoint.x
            && actual.basePoint.y == expected.basePoint.y
            && actual.basePoint.z == expected.basePoint.z
            && actual.secPoint.x == expected.secPoint.x
            && actual.secPoint.y == expected.secPoint.y
            && actual.secPoint.z == expected.secPoint.z;
    };
    class DirectionExport final : public dx_iface {
    public:
        DirectionExport(dxfRW& codec, DRW_Ray sourceRay,
                        DRW_Xline sourceXline)
            : output(codec), ray(std::move(sourceRay)),
              xline(std::move(sourceXline)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeEntities() override {
            wroteRay = output.writeRay(&ray);
            wroteXline = wroteRay && (baseEntry
                ? output.writeRay(&xline) : output.writeXline(&xline));
        }
        bool finalizeDxfWrite() override { return wroteXline; }
        dxfRW& output;
        dx_data storage;
        DRW_Ray ray;
        DRW_Xline xline;
        bool baseEntry = false;
        bool wroteRay = false;
        bool wroteXline = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version expectedVersion) {
        dx_data decoded;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &decoded, false)
            || decoded.sourceVersion != expectedVersion
            || decoded.mBlock == nullptr || decoded.mBlock->ent.size() != 2u)
            return false;
        auto entity = decoded.mBlock->ent.begin();
        const auto* ray = dynamic_cast<const DRW_Ray*>(*entity++);
        const auto* xline = dynamic_cast<const DRW_Xline*>(*entity);
        DRW_Ray expectedRay = makeRay();
        DRW_Xline expectedXline = makeXline();
        if (ray != nullptr)
            expectedRay.handle = ray->handle;
        if (xline != nullptr)
            expectedXline.handle = xline->handle;
        const bool matched = ray != nullptr && xline != nullptr
            && ray->handle != 0u && xline->handle != 0u
            && sameDirection(*ray, expectedRay)
            && sameDirection(*xline, expectedXline);
        if (!matched)
            std::cerr << "  RAY/XLINE fields/type mismatch: ray="
                      << (ray != nullptr) << " xline=" << (xline != nullptr)
                      << " handles=" << (ray == nullptr ? 0u : ray->handle)
                      << ',' << (xline == nullptr ? 0u : xline->handle)
                      << " base=" << (ray == nullptr ? 0.0 : ray->basePoint.x)
                      << ',' << (ray == nullptr ? 0.0 : ray->basePoint.y)
                      << ',' << (ray == nullptr ? 0.0 : ray->basePoint.z)
                      << " direction="
                      << (ray == nullptr ? 0.0 : ray->secPoint.x) << ','
                      << (ray == nullptr ? 0.0 : ray->secPoint.y) << ','
                      << (ray == nullptr ? 0.0 : ray->secPoint.z) << '\n';
        return matched;
    };
    const std::array<std::pair<DRW::Version, const char*>, 7> versions = {{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "previous complete RAY/XLINE destination\n";
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("ray-xline-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                DirectionExport adapter(codec, makeRay(), makeXline());
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.wroteRay || !adapter.wroteXline)
                    return fail("warm-up write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                DirectionExport adapter(codec, makeRay(), makeXline());
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                const bool bytesRead = readBytes(output, expectedBytes);
                const bool readback = bytesRead
                    && readbackMatches(output, version.first);
                if (!wrote || !adapter.wroteRay || !adapter.wroteXline
                    || allocationFailed || allocationCount <= 0
                    || !bytesRead || !readback) {
                    std::cerr << "  calibration: wrote=" << wrote
                              << " ray=" << adapter.wroteRay
                              << " xline=" << adapter.wroteXline
                              << " failed=" << allocationFailed
                              << " allocations=" << allocationCount
                              << " bytes=" << bytesRead
                              << " readback=" << readback << '\n';
                    return fail("calibration write/readback failed");
                }
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                DirectionExport adapter(codec, makeRay(), makeXline());
                adapter.baseEntry = true;
                std::string baseBytes;
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.wroteXline || !readBytes(output, baseBytes)
                    || baseBytes != expectedBytes || !readbackMatches(output, version.first))
                    return fail("base RAY entry did not preserve XLINE");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                DirectionExport adapter(codec, makeRay(), makeXline());
                const DRW_Ray originalRay(adapter.ray);
                const DRW_Xline originalXline(adapter.xline);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version.first, binary);
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                const bool bytesRead = readBytes(output, afterFailure);
                const bool callerSame = sameDirection(adapter.ray, originalRay)
                    && sameDirection(adapter.xline, originalXline);
                const auto& context = *codec.getWritingContext();
                const bool identitiesRolledBack =
                    context.sourceHandleToMintedMap.empty()
                    && context.sourceHandleToWrittenObjectMap.empty()
                    && context.writtenSourceEntityHandles.empty()
                    && context.ambiguousSourceHandles.empty();
                if (wrote || !injected || !bytesRead || afterFailure != sentinel
                    || !callerSame || !identitiesRolledBack
                    || hasStagedOutput(output))
                    return fail("injected failure changed caller or destination state");
                const bool retried = codec.write(&adapter, version.first, binary)
                    && adapter.wroteRay && adapter.wroteXline;
                std::string retryBytes;
                const bool retryRead = readBytes(output, retryBytes);
                if (!retried
                    || !sameDirection(adapter.ray, originalRay)
                    || !sameDirection(adapter.xline, originalXline) || !retryRead
                    || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first)
                    || hasStagedOutput(output))
                    return fail("same-writer retry or typed readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "RAY/XLINE " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
        }
    }
    return true;
}

bool runToleranceVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "TOLERANCE version allocation transaction: "
                  << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto makeTolerance = [] {
        DRW_Tolerance value;
        value.dimStyleName = "STANDARD";
        value.text = "%%v0.25^0.10";
        value.insertionPoint = DRW_Coord(2.5, -3.75, 4.125);
        value.extPoint = DRW_Coord(0.0, 0.0, 1.0);
        value.xAxisDirectionVector = DRW_Coord(0.0, 1.0, 0.0);
        return value;
    };
    const auto sameTolerance = [](const DRW_Tolerance& actual,
                                  const DRW_Tolerance& expected) {
        return actual.handle == expected.handle
            && actual.dimStyleName == expected.dimStyleName
            && actual.text == expected.text
            && actual.insertionPoint.x == expected.insertionPoint.x
            && actual.insertionPoint.y == expected.insertionPoint.y
            && actual.insertionPoint.z == expected.insertionPoint.z
            && actual.extPoint.x == expected.extPoint.x
            && actual.extPoint.y == expected.extPoint.y
            && actual.extPoint.z == expected.extPoint.z
            && actual.xAxisDirectionVector.x
                == expected.xAxisDirectionVector.x
            && actual.xAxisDirectionVector.y
                == expected.xAxisDirectionVector.y
            && actual.xAxisDirectionVector.z
                == expected.xAxisDirectionVector.z;
    };
    class ToleranceExport final : public dx_iface {
    public:
        ToleranceExport(dxfRW& codec, DRW_Tolerance source)
            : output(codec), tolerance(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeEntities() override {
            emitted = output.writeTolerance(&tolerance);
        }
        bool finalizeDxfWrite() override { return emitted; }
        dxfRW& output;
        dx_data storage;
        DRW_Tolerance tolerance;
        bool emitted = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version expectedVersion) {
        dx_data decoded;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &decoded, false)
            || decoded.sourceVersion != expectedVersion
            || decoded.mBlock == nullptr || decoded.mBlock->ent.size() != 1u)
            return false;
        const auto* actual = dynamic_cast<const DRW_Tolerance*>(
            decoded.mBlock->ent.front());
        DRW_Tolerance expected = makeTolerance();
        if (actual != nullptr)
            expected.handle = actual->handle;
        return actual != nullptr && actual->handle != 0u
            && sameTolerance(*actual, expected);
    };
    const std::array<std::pair<DRW::Version, const char*>, 7> versions = {{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "previous complete TOLERANCE destination\n";
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("tolerance-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                ToleranceExport adapter(codec, makeTolerance());
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.emitted)
                    return fail("warm-up write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                ToleranceExport adapter(codec, makeTolerance());
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || !adapter.emitted || allocationFailed
                    || allocationCount <= 0
                    || !readBytes(output, expectedBytes)
                    || !readbackMatches(output, version.first))
                    return fail("calibration write/readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                ToleranceExport adapter(codec, makeTolerance());
                const DRW_Tolerance original(adapter.tolerance);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version.first, binary);
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                const bool bytesRead = readBytes(output, afterFailure);
                const auto& context = *codec.getWritingContext();
                const bool identitiesRolledBack =
                    context.sourceHandleToMintedMap.empty()
                    && context.sourceHandleToWrittenObjectMap.empty()
                    && context.writtenSourceEntityHandles.empty()
                    && context.ambiguousSourceHandles.empty();
                if (wrote || !injected || !bytesRead || afterFailure != sentinel
                    || !sameTolerance(adapter.tolerance, original)
                    || !identitiesRolledBack || hasStagedOutput(output))
                    return fail("injected failure changed caller or destination state");
                const bool retried = codec.write(&adapter, version.first, binary)
                    && adapter.emitted;
                std::string retryBytes;
                if (!retried || !sameTolerance(adapter.tolerance, original)
                    || !readBytes(output, retryBytes)
                    || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first)
                    || hasStagedOutput(output))
                    return fail("same-writer retry or typed readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "TOLERANCE " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
        }
    }
    return true;
}

bool runHelixVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "HELIX version allocation transaction: "
                  << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto makeHelix = [] {
        DRW_Helix value;
        value.m_majorVersion = 1;
        value.m_maintVersion = 2;
        value.degree = 2;
        value.flags = 8;
        value.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
        value.controllist = {
            std::make_shared<DRW_Coord>(1.0, 0.0, 0.0),
            std::make_shared<DRW_Coord>(0.0, 1.0, 2.0),
            std::make_shared<DRW_Coord>(-1.0, 0.0, 4.0)};
        value.axisBasePt = DRW_Coord(2.0, 3.0, 4.0);
        value.startPt = DRW_Coord(3.0, 3.0, 4.0);
        value.axisVector = DRW_Coord(0.0, 0.0, 1.0);
        value.radius = 1.0;
        value.turns = 2.5;
        value.turnHeight = 3.0;
        value.handedness = true;
        value.constraintType = 1;
        return value;
    };
    const auto sameHelix = [](const DRW_Helix& actual,
                              const DRW_Helix& expected) {
        if (actual.handle != expected.handle
            || actual.m_majorVersion != expected.m_majorVersion
            || actual.m_maintVersion != expected.m_maintVersion
            || actual.degree != expected.degree || actual.flags != expected.flags
            || actual.knotslist != expected.knotslist
            || actual.controllist.size() != expected.controllist.size()
            || actual.axisBasePt.x != expected.axisBasePt.x
            || actual.axisBasePt.y != expected.axisBasePt.y
            || actual.axisBasePt.z != expected.axisBasePt.z
            || actual.startPt.x != expected.startPt.x
            || actual.startPt.y != expected.startPt.y
            || actual.startPt.z != expected.startPt.z
            || actual.axisVector.x != expected.axisVector.x
            || actual.axisVector.y != expected.axisVector.y
            || actual.axisVector.z != expected.axisVector.z
            || actual.radius != expected.radius || actual.turns != expected.turns
            || actual.turnHeight != expected.turnHeight
            || actual.handedness != expected.handedness
            || actual.constraintType != expected.constraintType)
            return false;
        for (std::size_t i = 0u; i < actual.controllist.size(); ++i) {
            if (!actual.controllist[i] || !expected.controllist[i]
                || actual.controllist[i]->x != expected.controllist[i]->x
                || actual.controllist[i]->y != expected.controllist[i]->y
                || actual.controllist[i]->z != expected.controllist[i]->z)
                return false;
        }
        return true;
    };
    class HelixExport final : public dx_iface {
    public:
        HelixExport(dxfRW& codec, DRW_Helix source)
            : output(codec), helix(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeEntities() override { emitted = output.writeHelix(&helix); }
        bool finalizeDxfWrite() override { return emitted; }
        dxfRW& output;
        dx_data storage;
        DRW_Helix helix;
        bool emitted = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version expectedVersion) {
        dx_data decoded;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &decoded, false)
            || decoded.sourceVersion != expectedVersion
            || decoded.mBlock == nullptr || decoded.mBlock->ent.size() != 1u)
            return false;
        const auto* actual = dynamic_cast<const DRW_Helix*>(
            decoded.mBlock->ent.front());
        DRW_Helix expected = makeHelix();
        if (actual != nullptr)
            expected.handle = actual->handle;
        return actual != nullptr && actual->handle != 0u
            && sameHelix(*actual, expected);
    };
    const std::array<std::pair<DRW::Version, const char*>, 7> versions = {{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "previous complete HELIX destination\n";
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("helix-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                HelixExport adapter(codec, makeHelix());
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.emitted)
                    return fail("warm-up write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                HelixExport adapter(codec, makeHelix());
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                if (!wrote || !adapter.emitted || allocationFailed
                    || allocationCount <= 0
                    || !readBytes(output, expectedBytes)
                    || !readbackMatches(output, version.first))
                    return fail("calibration write/readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            for (long offset = 0; offset < allocationCount; ++offset) {
                {
                    std::ofstream prior(output,
                        std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                HelixExport adapter(codec, makeHelix());
                const DRW_Helix original(adapter.helix);
                armAllocationFailure(offset);
                const bool wrote = codec.write(&adapter, version.first, binary);
                const bool injected = allocationFailed;
                disarmAllocationFailure();
                std::string afterFailure;
                const bool bytesRead = readBytes(output, afterFailure);
                const auto& context = *codec.getWritingContext();
                const bool identitiesRolledBack =
                    context.sourceHandleToMintedMap.empty()
                    && context.sourceHandleToWrittenObjectMap.empty()
                    && context.writtenSourceEntityHandles.empty()
                    && context.ambiguousSourceHandles.empty();
                if (wrote || !injected || !bytesRead || afterFailure != sentinel
                    || !sameHelix(adapter.helix, original)
                    || !identitiesRolledBack || hasStagedOutput(output))
                    return fail("injected failure changed caller or destination state");
                const bool retried = codec.write(&adapter, version.first, binary)
                    && adapter.emitted;
                std::string retryBytes;
                if (!retried || !sameHelix(adapter.helix, original)
                    || !readBytes(output, retryBytes)
                    || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first)
                    || hasStagedOutput(output))
                    return fail("same-writer retry or typed readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "HELIX " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
        }
    }
    return true;
}
}
