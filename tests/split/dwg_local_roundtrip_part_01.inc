namespace {
class Dwg3DFaceFlagWriter final : public dx_iface {
public:
    explicit Dwg3DFaceFlagWriter(dwgRW& writer, int firstFaceFlags)
        : writer_(writer), firstFaceFlags_(firstFaceFlags) {}

    void setFirstFaceFlags(int flags) noexcept { firstFaceFlags_ = flags; }
    bool wroteAll() const noexcept {
        return wroteFirstFace_ && wroteSecondFace_ && wroteFollowingLine_;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        wroteFirstFace_ = false;
        wroteSecondFace_ = false;
        wroteFollowingLine_ = false;

        DRW_3Dface tilted;
        tilted.invisibleflag = firstFaceFlags_;
        tilted.basePoint = {37.0, 38.0, 1.0};
        tilted.secPoint = {39.0, 38.0, 1.0};
        tilted.thirdPoint = {39.0, 40.0, 3.0};
        tilted.fourPoint = {37.0, 40.0, 3.0};
        wroteFirstFace_ = writer_.write3dface(&tilted) && tilted.handle != 0u;
        if (!wroteFirstFace_)
            return;

        DRW_3Dface flat;
        flat.basePoint = {5.0, 6.0, 0.0};
        flat.secPoint = {8.0, 6.0, 0.0};
        flat.thirdPoint = {8.0, 9.0, 0.0};
        flat.fourPoint = {5.0, 9.0, 0.0};
        wroteSecondFace_ = writer_.write3dface(&flat) && flat.handle != 0u;
        if (!wroteSecondFace_)
            return;

        DRW_Line following;
        following.basePoint = {101.0, 102.0, 103.0};
        following.secPoint = {104.0, 105.0, 106.0};
        wroteFollowingLine_ = writer_.writeLine(&following)
            && following.handle != 0u;
    }
    void writeObjects() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return wroteAll(); }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    dwgRW& writer_;
    int firstFaceFlags_;
    bool wroteFirstFace_ {false};
    bool wroteSecondFace_ {false};
    bool wroteFollowingLine_ {false};
};

class Dwg3DFaceFlagReader final : public dx_iface {
public:
    explicit Dwg3DFaceFlagReader(int firstFaceFlags)
        : firstFaceFlags_(firstFaceFlags) {}

    void add3dFace(const DRW_3Dface& face) override {
        const std::array<DRW_Coord, 4> expected = faceCount_ == 0u
            ? std::array<DRW_Coord, 4>{{{37.0, 38.0, 1.0}, {39.0, 38.0, 1.0},
                                        {39.0, 40.0, 3.0}, {37.0, 40.0, 3.0}}}
            : std::array<DRW_Coord, 4>{{{5.0, 6.0, 0.0}, {8.0, 6.0, 0.0},
                                        {8.0, 9.0, 0.0}, {5.0, 9.0, 0.0}}};
        const std::array<DRW_Coord, 4> actual{{face.basePoint, face.secPoint,
                                                face.thirdPoint, face.fourPoint}};
        const int expectedFlags = faceCount_ == 0u
            ? firstFaceFlags_ : DRW_3Dface::NoEdge;
        if (faceCount_ >= 2u || face.invisibleflag != expectedFlags)
            valid_ = false;
        for (std::size_t i = 0; i < actual.size(); ++i) {
            if (actual[i].x != expected[i].x || actual[i].y != expected[i].y
                || actual[i].z != expected[i].z)
                valid_ = false;
        }
        ++faceCount_;
    }
    void addLine(const DRW_Line& line) override {
        sawFollowingLine_ = line.basePoint.x == 101.0
            && line.basePoint.y == 102.0 && line.basePoint.z == 103.0
            && line.secPoint.x == 104.0 && line.secPoint.y == 105.0
            && line.secPoint.z == 106.0;
    }
    bool matches() const noexcept {
        return valid_ && faceCount_ == 2u && sawFollowingLine_;
    }

private:
    int firstFaceFlags_;
    std::size_t faceCount_ {0};
    bool valid_ {true};
    bool sawFollowingLine_ {false};
};

bool runDwg3DFaceFlagDomain(const std::filesystem::path& directory) {
    constexpr std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    constexpr std::array<int, 3> invalidFlags{{-1, 16, 65536}};
    constexpr std::array<int, 3> validFlags{{
        DRW_3Dface::FirstEdge | DRW_3Dface::ThirdEdge,
        DRW_3Dface::AllEdges,
        DRW_3Dface::NoEdge}};
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return std::string{};
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };
    std::error_code ec;
    for (const DRW::Version version : versions) {
        const auto path = directory / ("libdxfrw-3dface-flags-"
            + std::to_string(static_cast<int>(version)) + ".dwg");
        std::ofstream sentinel(path, std::ios::binary | std::ios::trunc);
        sentinel << "existing-dwg-destination";
        sentinel.close();
        dwgRW writer(path.string().c_str());
        Dwg3DFaceFlagWriter source(writer, validFlags[0]);
        for (std::size_t i = 0; i < invalidFlags.size(); ++i) {
            const std::string before = readBytes(path);
            source.setFirstFaceFlags(invalidFlags[i]);
            if (writer.write(&source, version, false)
                || before.empty() || readBytes(path) != before)
                return false;

            source.setFirstFaceFlags(validFlags[i]);
            if (!writer.write(&source, version, false) || !source.wroteAll())
                return false;
            dwgRW reader(path.string().c_str());
            Dwg3DFaceFlagReader capture(validFlags[i]);
            dx_data readData;
            capture.cData = &readData;
            if (!reader.read(&capture, false) || !capture.matches()
                || reader.getEntityParseFailures() != 0u
                || reader.getObjectParseFailures() != 0u)
                return false;
        }
        std::filesystem::remove(path, ec);
    }
    return true;
}

class DwgCircleArcRadiusWriter final : public dx_iface {
public:
    DwgCircleArcRadiusWriter(dwgRW& writer, bool arc, double radius)
        : writer_(writer), arc_(arc), radius_(radius) {}

    DwgCircleArcRadiusWriter(dwgRW& writer, double startAngle,
                             double endAngle)
        : writer_(writer), arc_(true), radius_(2.5),
          startAngle_(startAngle), endAngle_(endAngle) {}

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        wrote_ = false;
        if (arc_) {
            DRW_Arc value;
            value.basePoint = {2.0, 3.0, 4.0};
            value.radious = radius_;
            value.staangle = startAngle_;
            value.endangle = endAngle_;
            wrote_ = writer_.writeArc(&value) && value.handle != 0u;
        } else {
            DRW_Circle value;
            value.basePoint = {2.0, 3.0, 4.0};
            value.radious = radius_;
            wrote_ = writer_.writeCircle(&value) && value.handle != 0u;
        }
    }
    void writeObjects() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return wrote_; }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    dwgRW& writer_;
    bool arc_;
    double radius_;
    double startAngle_{0.25};
    double endAngle_{1.0};
    bool wrote_{false};
};

class DwgCircleArcRadiusReader final : public dx_iface {
public:
    explicit DwgCircleArcRadiusReader(bool arc, double expectedRadius = 2.5,
                                      double expectedStart = 0.25,
                                      double expectedEnd = 1.0)
        : arc_(arc), expectedRadius_(expectedRadius),
          expectedStart_(expectedStart), expectedEnd_(expectedEnd) {}
    void addCircle(const DRW_Circle& value) override {
        if (!arc_) {
            ++count_;
            radius_ = value.radious;
            center_ = value.basePoint;
            thickness_ = value.thickness;
            normal_ = value.extPoint;
        }
    }
    void addArc(const DRW_Arc& value) override {
        if (arc_) {
            ++count_;
            radius_ = value.radious;
            startAngle_ = value.staangle;
            endAngle_ = value.endangle;
            center_ = value.basePoint;
            thickness_ = value.thickness;
            normal_ = value.extPoint;
        }
    }
    bool matches(double radius) const noexcept {
        return count_ == 1u && radius_ == expectedRadius_
            && radius_ == radius
            && center_.x == 2.0 && center_.y == 3.0 && center_.z == 4.0
            && thickness_ == 0.0 && normal_.x == 0.0
            && normal_.y == 0.0 && normal_.z == 1.0
            && (!arc_ || (startAngle_ == expectedStart_
                          && endAngle_ == expectedEnd_));
    }

private:
    bool arc_;
    std::size_t count_{0u};
    double radius_{0.0};
    double expectedRadius_;
    double startAngle_{0.0};
    double endAngle_{0.0};
    double expectedStart_;
    double expectedEnd_;
    DRW_Coord center_;
    DRW_Coord normal_;
    double thickness_{0.0};
};

bool runDwgCircleArcRadiusDomain(const std::filesystem::path& directory) {
    constexpr std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    const std::array<double, 4> invalidRadii{{
        0.0, -2.5, std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity()}};
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return std::string{};
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };

    std::error_code ec;
    for (const DRW::Version version : versions) {
        for (const bool arc : {false, true}) {
            const auto path = directory / (std::string("libdxfrw-")
                + (arc ? "arc" : "circle") + "-radius-"
                + std::to_string(static_cast<int>(version)) + ".dwg");
            for (const double invalidRadius : invalidRadii) {
                {
                    std::ofstream sentinel(path, std::ios::binary
                                                   | std::ios::trunc);
                    sentinel << "existing-dwg-destination";
                }
                dwgRW writer(path.string().c_str());
                DwgCircleArcRadiusWriter source(writer, arc, invalidRadius);
                const std::string before = readBytes(path);
                if (writer.write(&source, version, false)
                    || before.empty() || readBytes(path) != before)
                    return false;

                DwgCircleArcRadiusWriter retry(writer, arc, 2.5);
                if (!writer.write(&retry, version, false))
                    return false;
                dwgRW reader(path.string().c_str());
                DwgCircleArcRadiusReader capture(arc);
                dx_data readData;
                capture.cData = &readData;
                if (!reader.read(&capture, false) || !capture.matches(2.5)
                    || reader.getEntityParseFailures() != 0u
                    || reader.getObjectParseFailures() != 0u)
                    return false;
            }
            std::filesystem::remove(path, ec);
        }
    }
    return true;
}

bool runDwgArcAngleDomain(const std::filesystem::path& directory) {
    constexpr std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    const std::array<std::pair<double, double>, 4> invalidAngles{{
        {nan, 1.0}, {infinity, 1.0}, {0.25, nan}, {0.25, -infinity}}};
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return std::string{};
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };

    std::error_code ec;
    for (const DRW::Version version : versions) {
        const auto path = directory / ("libdxfrw-arc-angle-"
            + std::to_string(static_cast<int>(version)) + ".dwg");
        for (const auto& angles : invalidAngles) {
            {
                std::ofstream sentinel(path, std::ios::binary
                                               | std::ios::trunc);
                sentinel << "existing-dwg-destination";
            }
            dwgRW writer(path.string().c_str());
            DwgCircleArcRadiusWriter source(writer, angles.first,
                                             angles.second);
            const std::string before = readBytes(path);
            if (writer.write(&source, version, false)
                || before.empty() || readBytes(path) != before)
                return false;

            DwgCircleArcRadiusWriter retry(writer, true, 2.5);
            if (!writer.write(&retry, version, false))
                return false;
            dwgRW reader(path.string().c_str());
            DwgCircleArcRadiusReader capture(true, 2.5, 0.25, 1.0);
            dx_data readData;
            capture.cData = &readData;
            if (!reader.read(&capture, false) || !capture.matches(2.5)
                || reader.getEntityParseFailures() != 0u
                || reader.getObjectParseFailures() != 0u)
                return false;
        }
        std::filesystem::remove(path, ec);
    }
    return true;
}

class DwgCircleArcGeometryWriter final : public dx_iface {
public:
    DwgCircleArcGeometryWriter(dwgRW& writer, bool arc,
                               std::function<void(DRW_Circle&)> mutate = {})
        : writer_(writer), arc_(arc), mutate_(std::move(mutate)) {}

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        wrote_ = false;
        if (arc_) {
            DRW_Arc value;
            value.basePoint = {2.0, 3.0, 4.0};
            value.radious = 2.5;
            value.staangle = 0.25;
            value.endangle = 1.0;
            if (mutate_)
                mutate_(value);
            wrote_ = writer_.writeArc(&value) && value.handle != 0u;
        } else {
            DRW_Circle value;
            value.basePoint = {2.0, 3.0, 4.0};
            value.radious = 2.5;
            if (mutate_)
                mutate_(value);
            wrote_ = writer_.writeCircle(&value) && value.handle != 0u;
        }
    }
    void writeObjects() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return wrote_; }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    dwgRW& writer_;
    bool arc_;
    std::function<void(DRW_Circle&)> mutate_;
    bool wrote_{false};
};

bool runDwgCircleArcGeometryDomain(const std::filesystem::path& directory) {
    constexpr std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    const std::vector<std::pair<const char*,
        std::function<void(DRW_Circle&)>>> invalidProfiles{
            {"nan-center", [](DRW_Circle& value) {
                value.basePoint.x = std::numeric_limits<double>::quiet_NaN(); }},
            {"infinite-thickness", [](DRW_Circle& value) {
                value.thickness = std::numeric_limits<double>::infinity(); }},
            {"zero-normal", [](DRW_Circle& value) {
                value.extPoint = {0.0, 0.0, 0.0}; }},
            {"nan-normal", [](DRW_Circle& value) {
                value.extPoint.y = std::numeric_limits<double>::quiet_NaN(); }}
        };
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return std::string{};
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };

    std::error_code ec;
    for (const DRW::Version version : versions) {
        for (const bool arc : {false, true}) {
            const auto path = directory / (std::string("libdxfrw-")
                + (arc ? "arc" : "circle") + "-geometry-"
                + std::to_string(static_cast<int>(version)) + ".dwg");
            for (const auto& invalid : invalidProfiles) {
                {
                    std::ofstream sentinel(path, std::ios::binary
                                                   | std::ios::trunc);
                    sentinel << "existing-dwg-destination";
                }
                dwgRW writer(path.string().c_str());
                DwgCircleArcGeometryWriter source(writer, arc, invalid.second);
                const std::string before = readBytes(path);
                if (writer.write(&source, version, false)
                    || before.empty() || readBytes(path) != before)
                    return false;

                DwgCircleArcGeometryWriter retry(writer, arc);
                if (!writer.write(&retry, version, false))
                    return false;
                dwgRW reader(path.string().c_str());
                DwgCircleArcRadiusReader capture(arc);
                dx_data readData;
                capture.cData = &readData;
                if (!reader.read(&capture, false) || !capture.matches(2.5)
                    || reader.getEntityParseFailures() != 0u
                    || reader.getObjectParseFailures() != 0u)
                    return false;
            }
            std::filesystem::remove(path, ec);
        }
    }
    return true;
}

class DwgEllipseGeometryWriter final : public dx_iface {
public:
    DwgEllipseGeometryWriter(dwgRW& writer,
                             std::function<void(DRW_Ellipse&)> mutate = {})
        : writer_(writer), mutate_(std::move(mutate)) {}

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        wrote_ = false;
        DRW_Ellipse value;
        value.basePoint = {1.0, 2.0, 3.0};
        value.secPoint = {4.0, 0.0, 0.0};
        value.extPoint = {0.0, 0.0, 1.0};
        value.ratio = 0.5;
        value.staparam = 0.25;
        value.endparam = 1.0;
        if (mutate_)
            mutate_(value);
        wrote_ = writer_.writeEllipse(&value) && value.handle != 0u;
    }
    void writeObjects() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return wrote_; }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    dwgRW& writer_;
    std::function<void(DRW_Ellipse&)> mutate_;
    bool wrote_{false};
};

class DwgEllipseGeometryReader final : public dx_iface {
public:
    explicit DwgEllipseGeometryReader(double expectedRatio)
        : expectedRatio_(expectedRatio) {}
    void addEllipse(const DRW_Ellipse& value) override {
        ++count_;
        value_ = value;
    }
    bool matches() const noexcept {
        return count_ == 1u && value_.basePoint.x == 1.0
            && value_.basePoint.y == 2.0 && value_.basePoint.z == 3.0
            && value_.secPoint.x == 4.0 && value_.secPoint.y == 0.0
            && value_.secPoint.z == 0.0 && value_.extPoint.x == 0.0
            && value_.extPoint.y == 0.0 && value_.extPoint.z == 1.0
            && value_.ratio == expectedRatio_ && value_.staparam == 0.25
            && value_.endparam == 1.0;
    }

private:
    std::size_t count_{0u};
    DRW_Ellipse value_;
    double expectedRatio_;
};

bool runDwgEllipseGeometryAdmission(const std::filesystem::path& directory) {
    constexpr std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    constexpr std::array<double, 2> validBoundaryRatios{{1.0e-6, 1.0}};
    const std::vector<std::pair<const char*, std::function<void(DRW_Ellipse&)>>>
        invalidProfiles{
            {"zero-ratio", [](DRW_Ellipse& value) { value.ratio = 0.0; }},
            {"tiny-ratio", [](DRW_Ellipse& value) { value.ratio = 1.0e-7; }},
            {"ratio-over-one", [](DRW_Ellipse& value) { value.ratio = 1.01; }},
            {"nan-ratio", [](DRW_Ellipse& value) {
                value.ratio = std::numeric_limits<double>::quiet_NaN(); }},
            {"infinite-center", [](DRW_Ellipse& value) {
                value.basePoint.x = std::numeric_limits<double>::infinity(); }},
            {"zero-major-axis", [](DRW_Ellipse& value) {
                value.secPoint = {0.0, 0.0, 0.0}; }},
            {"parallel-axis", [](DRW_Ellipse& value) {
                value.secPoint = {0.0, 0.0, 4.0}; }},
            {"tiny-major-axis", [](DRW_Ellipse& value) {
                value.secPoint = {1.0e-7, 0.0, 0.0}; }},
            {"zero-normal", [](DRW_Ellipse& value) {
                value.extPoint = {0.0, 0.0, 0.0}; }},
            {"nan-parameter", [](DRW_Ellipse& value) {
                value.staparam = std::numeric_limits<double>::quiet_NaN(); }}
        };
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return std::string{};
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };

    std::error_code ec;
    for (const DRW::Version version : versions) {
        const auto path = directory / ("libdxfrw-ellipse-geometry-"
            + std::to_string(static_cast<int>(version)) + ".dwg");
        for (const auto& invalid : invalidProfiles) {
            {
                std::ofstream sentinel(path, std::ios::binary
                                               | std::ios::trunc);
                sentinel << "existing-dwg-destination";
            }
            dwgRW writer(path.string().c_str());
            DwgEllipseGeometryWriter source(writer, invalid.second);
            const std::string before = readBytes(path);
            if (writer.write(&source, version, false)
                || before.empty() || readBytes(path) != before)
                return false;

            DwgEllipseGeometryWriter retry(writer);
            if (!writer.write(&retry, version, false))
                return false;
            dwgRW reader(path.string().c_str());
            DwgEllipseGeometryReader capture(0.5);
            dx_data readData;
            capture.cData = &readData;
            if (!reader.read(&capture, false) || !capture.matches()
                || reader.getEntityParseFailures() != 0u
                || reader.getObjectParseFailures() != 0u)
                return false;
        }
        for (const double ratio : validBoundaryRatios) {
            dwgRW writer(path.string().c_str());
            DwgEllipseGeometryWriter source(writer, [ratio](DRW_Ellipse& value) {
                value.ratio = ratio;
            });
            if (!writer.write(&source, version, false))
                return false;
            dwgRW reader(path.string().c_str());
            DwgEllipseGeometryReader capture(ratio);
            dx_data readData;
            capture.cData = &readData;
            if (!reader.read(&capture, false) || !capture.matches()
                || reader.getEntityParseFailures() != 0u
                || reader.getObjectParseFailures() != 0u)
                return false;
        }
        std::filesystem::remove(path, ec);
    }
    return true;
}

class DwgPointLineFiniteWriter final : public dx_iface {
public:
    DwgPointLineFiniteWriter(dwgRW& writer, bool line,
                             std::function<void(DRW_Point&)> mutate = {})
        : writer_(writer), line_(line), mutate_(std::move(mutate)) {}

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        wrote_ = false;
        if (line_) {
            DRW_Line value;
            value.basePoint = {1.0, 2.0, 3.0};
            value.secPoint = {4.0, 5.0, 6.0};
            if (mutate_)
                mutate_(value);
            wrote_ = writer_.writeLine(&value) && value.handle != 0u;
        } else {
            DRW_Point value;
            value.basePoint = {1.0, 2.0, 3.0};
            value.xAxisAngle = 0.5;
            if (mutate_)
                mutate_(value);
            wrote_ = writer_.writePoint(&value) && value.handle != 0u;
        }
    }
    void writeObjects() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return wrote_; }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    dwgRW& writer_;
    bool line_;
    std::function<void(DRW_Point&)> mutate_;
    bool wrote_{false};
};

class DwgPointLineFiniteReader final : public dx_iface {
public:
    explicit DwgPointLineFiniteReader(bool line) : line_(line) {}
    void addPoint(const DRW_Point& value) override {
        if (!line_) {
            ++count_;
            base_ = value.basePoint;
            extrusion_ = value.extPoint;
            thickness_ = value.thickness;
            xAxisAngle_ = value.xAxisAngle;
        }
    }
    void addLine(const DRW_Line& value) override {
        if (line_) {
            ++count_;
            base_ = value.basePoint;
            sec_ = value.secPoint;
            extrusion_ = value.extPoint;
            thickness_ = value.thickness;
        }
    }
    bool matches() const noexcept {
        const bool common = count_ == 1u && base_.x == 1.0
            && base_.y == 2.0 && base_.z == 3.0
            && extrusion_.x == 0.0 && extrusion_.y == 0.0
            && extrusion_.z == 1.0 && thickness_ == 0.0;
        return line_ ? common && sec_.x == 4.0 && sec_.y == 5.0
                                  && sec_.z == 6.0
                      : common && xAxisAngle_ == 0.5;
    }

private:
    bool line_;
    std::size_t count_{0u};
    DRW_Coord base_;
    DRW_Coord sec_;
    DRW_Coord extrusion_;
    double thickness_{0.0};
    double xAxisAngle_{0.0};
};

bool runDwgPointLineFiniteAdmission(const std::filesystem::path& directory) {
    constexpr std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    const std::vector<std::pair<const char*,
        std::function<void(DRW_Point&)>>> pointProfiles{
            {"point-nan-position", [](DRW_Point& value) {
                value.basePoint.x = std::numeric_limits<double>::quiet_NaN(); }},
            {"point-infinite-thickness", [](DRW_Point& value) {
                value.thickness = std::numeric_limits<double>::infinity(); }},
            {"point-nan-extrusion", [](DRW_Point& value) {
                value.extPoint.y = std::numeric_limits<double>::quiet_NaN(); }},
            {"point-infinite-x-angle", [](DRW_Point& value) {
                value.xAxisAngle = std::numeric_limits<double>::infinity(); }}
        };
    const std::vector<std::pair<const char*,
        std::function<void(DRW_Point&)>>> lineProfiles{
            {"line-nan-start", [](DRW_Point& value) {
                value.basePoint.z = std::numeric_limits<double>::quiet_NaN(); }},
            {"line-infinite-end", [](DRW_Point& value) {
                static_cast<DRW_Line&>(value).secPoint.x =
                    std::numeric_limits<double>::infinity(); }},
            {"line-nan-thickness", [](DRW_Point& value) {
                value.thickness = std::numeric_limits<double>::quiet_NaN(); }},
            {"line-infinite-extrusion", [](DRW_Point& value) {
                value.extPoint.z = std::numeric_limits<double>::infinity(); }}
        };
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return std::string{};
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };

    std::error_code ec;
    for (const DRW::Version version : versions) {
        for (const bool line : {false, true}) {
            const auto& profiles = line ? lineProfiles : pointProfiles;
            const auto path = directory / (std::string("libdxfrw-")
                + (line ? "line" : "point") + "-finite-"
                + std::to_string(static_cast<int>(version)) + ".dwg");
            for (const auto& invalid : profiles) {
                {
                    std::ofstream sentinel(path, std::ios::binary
                                                   | std::ios::trunc);
                    sentinel << "existing-dwg-destination";
                }
                dwgRW writer(path.string().c_str());
                DwgPointLineFiniteWriter source(writer, line, invalid.second);
                const std::string before = readBytes(path);
                if (writer.write(&source, version, false)
                    || before.empty() || readBytes(path) != before)
                    return false;

                DwgPointLineFiniteWriter retry(writer, line);
                if (!writer.write(&retry, version, false))
                    return false;
                dwgRW reader(path.string().c_str());
                DwgPointLineFiniteReader capture(line);
                dx_data readData;
                capture.cData = &readData;
                if (!reader.read(&capture, false) || !capture.matches()
                    || reader.getEntityParseFailures() != 0u
                    || reader.getObjectParseFailures() != 0u)
                    return false;
            }
            std::filesystem::remove(path, ec);
        }
    }
    return true;
}

class DwgRayXlineFiniteWriter final : public dx_iface {
public:
    DwgRayXlineFiniteWriter(dwgRW& writer, bool xline,
                            std::function<void(DRW_Ray&)> mutate = {})
        : writer_(writer), xline_(xline), mutate_(std::move(mutate)) {}

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        wrote_ = false;
        if (xline_) {
            DRW_Xline value;
            value.basePoint = {1.0, 2.0, 3.0};
            value.secPoint = {4.0, 5.0, 6.0};
            if (mutate_)
                mutate_(value);
            wrote_ = writer_.writeXline(&value) && value.handle != 0u;
        } else {
            DRW_Ray value;
            value.basePoint = {1.0, 2.0, 3.0};
            value.secPoint = {4.0, 5.0, 6.0};
            if (mutate_)
                mutate_(value);
            wrote_ = writer_.writeRay(&value) && value.handle != 0u;
        }
    }
    void writeObjects() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return wrote_; }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    dwgRW& writer_;
    bool xline_;
    std::function<void(DRW_Ray&)> mutate_;
    bool wrote_{false};
};

class DwgRayXlineFiniteReader final : public dx_iface {
public:
    explicit DwgRayXlineFiniteReader(bool xline) : xline_(xline) {}
    void addRay(const DRW_Ray& value) override {
        if (!xline_)
            capture(value);
    }
    void addXline(const DRW_Xline& value) override {
        if (xline_)
            capture(value);
    }
    bool matches() const noexcept {
        return count_ == 1u && base_.x == 1.0 && base_.y == 2.0
            && base_.z == 3.0 && direction_.x == 4.0
            && direction_.y == 5.0 && direction_.z == 6.0;
    }

private:
    void capture(const DRW_Ray& value) {
        ++count_;
        base_ = value.basePoint;
        direction_ = value.secPoint;
    }

    bool xline_;
    std::size_t count_{0u};
    DRW_Coord base_;
    DRW_Coord direction_;
};

bool runDwgRayXlineFiniteAdmission(const std::filesystem::path& directory) {
    constexpr std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    const std::vector<std::pair<const char*,
        std::function<void(DRW_Ray&)>>> invalidProfiles{
            {"nan-origin", [](DRW_Ray& value) {
                value.basePoint.y = std::numeric_limits<double>::quiet_NaN(); }},
            {"infinite-origin", [](DRW_Ray& value) {
                value.basePoint.z = std::numeric_limits<double>::infinity(); }},
            {"nan-direction", [](DRW_Ray& value) {
                value.secPoint.x = std::numeric_limits<double>::quiet_NaN(); }},
            {"infinite-direction", [](DRW_Ray& value) {
                value.secPoint.z = std::numeric_limits<double>::infinity(); }}
        };
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return std::string{};
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };

    std::error_code ec;
    for (const DRW::Version version : versions) {
        for (const bool xline : {false, true}) {
            const auto path = directory / (std::string("libdxfrw-")
                + (xline ? "xline" : "ray") + "-finite-"
                + std::to_string(static_cast<int>(version)) + ".dwg");
            for (const auto& invalid : invalidProfiles) {
                {
                    std::ofstream sentinel(path, std::ios::binary
                                                   | std::ios::trunc);
                    sentinel << "existing-dwg-destination";
                }
                dwgRW writer(path.string().c_str());
                DwgRayXlineFiniteWriter source(writer, xline, invalid.second);
                const std::string before = readBytes(path);
                if (writer.write(&source, version, false)
                    || before.empty() || readBytes(path) != before)
                    return false;

                DwgRayXlineFiniteWriter retry(writer, xline);
                if (!writer.write(&retry, version, false))
                    return false;
                dwgRW reader(path.string().c_str());
                DwgRayXlineFiniteReader capture(xline);
                dx_data readData;
                capture.cData = &readData;
                if (!reader.read(&capture, false) || !capture.matches()
                    || reader.getEntityParseFailures() != 0u
                    || reader.getObjectParseFailures() != 0u)
                    return false;
            }
            std::filesystem::remove(path, ec);
        }
    }
    return true;
}

class Dwg3DLineFiniteWriter final : public dx_iface {
public:
    Dwg3DLineFiniteWriter(dwgRW& writer,
                          std::function<void(DRW_3DLine&)> mutate = {})
        : writer_(writer), mutate_(std::move(mutate)) {}

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        wrote_ = false;
        DRW_3DLine value;
        value.basePoint = {1.0, 2.0, 3.0};
        value.secPoint = {4.0, 5.0, 6.0};
        value.extPoint = {0.0, 0.0, 1.0};
        if (mutate_)
            mutate_(value);
        wrote_ = writer_.write3DLine(&value) && value.handle != 0u;
    }
    void writeObjects() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return wrote_; }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    dwgRW& writer_;
    std::function<void(DRW_3DLine&)> mutate_;
    bool wrote_{false};
};

class Dwg3DLineFiniteReader final : public dx_iface {
public:
    void add3DLine(const DRW_3DLine& value) override {
        ++count_;
        base_ = value.basePoint;
        end_ = value.secPoint;
        extrusion_ = value.extPoint;
        thickness_ = value.thickness;
    }
    bool matches() const noexcept {
        return count_ == 1u && base_.x == 1.0 && base_.y == 2.0
            && base_.z == 3.0 && end_.x == 4.0 && end_.y == 5.0
            && end_.z == 6.0 && extrusion_.x == 0.0
            && extrusion_.y == 0.0 && extrusion_.z == 1.0
            && thickness_ == 0.0;
    }

private:
    std::size_t count_{0u};
    DRW_Coord base_;
    DRW_Coord end_;
    DRW_Coord extrusion_;
    double thickness_{0.0};
};

bool runDwg3DLineFiniteAdmission(const std::filesystem::path& directory) {
    constexpr std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    const std::vector<std::pair<const char*,
        std::function<void(DRW_3DLine&)>>> invalidProfiles{
            {"nan-start", [](DRW_3DLine& value) {
                value.basePoint.x = std::numeric_limits<double>::quiet_NaN(); }},
            {"infinite-end", [](DRW_3DLine& value) {
                value.secPoint.y = std::numeric_limits<double>::infinity(); }},
            {"nan-extrusion", [](DRW_3DLine& value) {
                value.extPoint.z = std::numeric_limits<double>::quiet_NaN(); }},
            {"infinite-thickness", [](DRW_3DLine& value) {
                value.thickness = std::numeric_limits<double>::infinity(); }}
        };
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return std::string{};
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };

    std::error_code ec;
    for (const DRW::Version version : versions) {
        const auto path = directory / ("libdxfrw-3dline-finite-"
            + std::to_string(static_cast<int>(version)) + ".dwg");
        for (const auto& invalid : invalidProfiles) {
            {
                std::ofstream sentinel(path, std::ios::binary
                                               | std::ios::trunc);
                sentinel << "existing-dwg-destination";
            }
            dwgRW writer(path.string().c_str());
            Dwg3DLineFiniteWriter source(writer, invalid.second);
            const std::string before = readBytes(path);
            if (writer.write(&source, version, false)
                || before.empty() || readBytes(path) != before)
                return false;

            Dwg3DLineFiniteWriter retry(writer);
            if (!writer.write(&retry, version, false))
                return false;
            dwgRW reader(path.string().c_str());
            Dwg3DLineFiniteReader capture;
            dx_data readData;
            capture.cData = &readData;
            if (!reader.read(&capture, false) || !capture.matches()
                || reader.getEntityParseFailures() != 0u
                || reader.getObjectParseFailures() != 0u)
                return false;
        }
        std::filesystem::remove(path, ec);
    }
    return true;
}

class DwgTraceSolidFaceWriter final : public dx_iface {
public:
    DwgTraceSolidFaceWriter(dwgRW& writer, int kind,
                            std::function<void(DRW_Trace&)> mutate = {})
        : writer_(writer), kind_(kind), mutate_(std::move(mutate)) {}

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {
        wrote_ = false;
        if (kind_ == 0) {
            DRW_Trace value;
            setGeometry(value);
            if (mutate_)
                mutate_(value);
            wrote_ = writer_.writeTrace(&value) && value.handle != 0u;
        } else if (kind_ == 1) {
            DRW_Solid value;
            setGeometry(value);
            if (mutate_)
                mutate_(value);
            wrote_ = writer_.writeSolid(&value) && value.handle != 0u;
        } else {
            DRW_3Dface value;
            setGeometry(value);
            if (mutate_)
                mutate_(value);
            wrote_ = writer_.write3dface(&value) && value.handle != 0u;
        }
    }
    void writeObjects() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return wrote_; }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    static void setGeometry(DRW_Trace& value) {
        value.basePoint = {1.0, 2.0, 3.0};
        value.secPoint = {4.0, 5.0, 3.0};
        value.thirdPoint = {6.0, 7.0, 3.0};
        value.fourPoint = {8.0, 9.0, 3.0};
    }

    dwgRW& writer_;
    int kind_;
    std::function<void(DRW_Trace&)> mutate_;
    bool wrote_{false};
};

class DwgTraceSolidFaceReader final : public dx_iface {
public:
    explicit DwgTraceSolidFaceReader(int kind) : kind_(kind) {}
    void addTrace(const DRW_Trace& value) override {
        if (kind_ == 0)
            capture(value);
    }
    void addSolid(const DRW_Solid& value) override {
        if (kind_ == 1)
            capture(value);
    }
    void add3dFace(const DRW_3Dface& value) override {
        if (kind_ == 2) {
            capture(value);
            flags_ = value.invisibleflag;
        }
    }
    bool matches() const noexcept {
        const bool geometry = count_ == 1u && base_.x == 1.0
            && base_.y == 2.0 && base_.z == 3.0
            && sec_.x == 4.0 && sec_.y == 5.0 && sec_.z == 3.0
            && third_.x == 6.0 && third_.y == 7.0 && third_.z == 3.0
            && four_.x == 8.0 && four_.y == 9.0 && four_.z == 3.0;
        return geometry && (kind_ != 2 || flags_ == DRW_3Dface::NoEdge);
    }

private:
    void capture(const DRW_Trace& value) {
        ++count_;
        base_ = value.basePoint;
        sec_ = value.secPoint;
        third_ = value.thirdPoint;
        four_ = value.fourPoint;
    }

    int kind_;
    std::size_t count_{0u};
    int flags_{-1};
    DRW_Coord base_;
    DRW_Coord sec_;
    DRW_Coord third_;
    DRW_Coord four_;
};

bool runDwgTraceSolidFaceGeometryAdmission(
    const std::filesystem::path& directory) {
    constexpr std::array<DRW::Version, 6> versions{{
        DRW::AC1015, DRW::AC1018, DRW::AC1021,
        DRW::AC1024, DRW::AC1027, DRW::AC1032}};
    const std::vector<std::pair<const char*,
        std::function<void(DRW_Trace&)>>> traceProfiles{
            {"nan-first-corner", [](DRW_Trace& value) {
                value.basePoint.x = std::numeric_limits<double>::quiet_NaN(); }},
            {"infinite-last-corner", [](DRW_Trace& value) {
                value.fourPoint.y = std::numeric_limits<double>::infinity(); }},
            {"nan-thickness", [](DRW_Trace& value) {
                value.thickness = std::numeric_limits<double>::quiet_NaN(); }},
            {"infinite-extrusion", [](DRW_Trace& value) {
                value.extPoint.z = std::numeric_limits<double>::infinity(); }}
        };
    const std::vector<std::pair<const char*,
        std::function<void(DRW_Trace&)>>> faceProfiles{
            {"nan-corner", [](DRW_Trace& value) {
                value.thirdPoint.z = std::numeric_limits<double>::quiet_NaN(); }},
            {"infinite-corner", [](DRW_Trace& value) {
                value.secPoint.x = std::numeric_limits<double>::infinity(); }},
            {"unrepresented-thickness", [](DRW_Trace& value) {
                value.thickness = 1.0; }},
            {"unrepresented-extrusion", [](DRW_Trace& value) {
                value.extPoint.x = 0.25; }}
        };
    const auto readBytes = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return std::string{};
        return std::string(std::istreambuf_iterator<char>(input),
                           std::istreambuf_iterator<char>());
    };

    std::error_code ec;
    for (const DRW::Version version : versions) {
        for (int kind = 0; kind < 3; ++kind) {
            const auto& profiles = kind == 2 ? faceProfiles : traceProfiles;
            const auto path = directory / (std::string("libdxfrw-")
                + (kind == 0 ? "trace" : kind == 1 ? "solid" : "3dface")
                + "-geometry-" + std::to_string(static_cast<int>(version))
                + ".dwg");
            for (const auto& invalid : profiles) {
                {
                    std::ofstream sentinel(path, std::ios::binary
                                                   | std::ios::trunc);
                    sentinel << "existing-dwg-destination";
                }
                dwgRW writer(path.string().c_str());
                DwgTraceSolidFaceWriter source(writer, kind, invalid.second);
                const std::string before = readBytes(path);
                if (writer.write(&source, version, false)
                    || before.empty() || readBytes(path) != before)
                    return false;

                DwgTraceSolidFaceWriter retry(writer, kind);
                if (!writer.write(&retry, version, false))
                    return false;
                dwgRW reader(path.string().c_str());
                DwgTraceSolidFaceReader capture(kind);
                dx_data readData;
                capture.cData = &readData;
                if (!reader.read(&capture, false) || !capture.matches()
                    || reader.getEntityParseFailures() != 0u
                    || reader.getObjectParseFailures() != 0u)
                    return false;
            }
            std::filesystem::remove(path, ec);
        }
    }
    return true;
}

class LocalDwgHeaderCmColorInterface final : public dx_iface {
public:
    explicit LocalDwgHeaderCmColorInterface(bool writeColors,
                                            int invalidColorMode = 0)
        : writeColors_(writeColors), invalidColorMode_(invalidColorMode) {
        cData = &data_;
    }

    const DRW_Header& capturedHeader() const noexcept {
        return data_.headerC;
    }

    void writeHeader(DRW_Header& header) override {
        header.vars.clear();
        header.addDouble("TDCREATE", 2451545.5, 40);
        if (!writeColors_)
            return;

        addColor(header, "CECOLOR", 62, 0xC2u, 256, 0x123456,
                 "accent", "sample-book");
        addColor(header, "DIMCLRD", 70, 0xC1u, 0, -1, {}, {});
        addColor(header, "DIMCLRE", 70, 0xC3u, 42, -1, {}, {});
        addColor(header, "DIMCLRT", 70, 0xC2u, 256, 0x654321, {}, {});
        addColor(header, "DIMTFILLCLR", 62, 0xC0u, 256, -1,
                 "by-layer", {});
        addColor(header, "INTERFERECOLOR", 70, 0xC3u, 9, -1, {}, {});
        if (invalidColorMode_ != 0) {
            DRW_DwgCmColor invalid;
            invalid.method = invalidColorMode_ == 1 ? 0xC4u : 0xC1u;
            invalid.index = invalidColorMode_ == 2 ? 1u : 0u;
            invalid.sourceVersion = DRW::AC1024;
            header.vars.at("DIMCLRD")->setDwgCmColor(std::move(invalid));
        }
    }

    void writeDwgClasses() override {}
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {}
    void writeObjects() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return true; }
    bool finalizeDwgWriteStructure() override { return true; }

private:
    static void addColor(DRW_Header& header, const std::string& key, int code,
                         std::uint8_t method, int scalar, std::int32_t rgb24,
                         const std::string& colorName,
                         const std::string& bookName) {
        header.addInt(key, scalar, code);
        DRW_Variant* value = header.vars.at(key);
        DRW_DwgCmColor color;
        color.method = method;
        color.flags = static_cast<std::uint8_t>(
            (colorName.empty() ? 0u : 1u) | (bookName.empty() ? 0u : 2u));
        color.index = 0;
        color.rgb24 = rgb24;
        color.hasRgbColor = rgb24 >= 0;
        color.colorName = colorName;
        color.bookName = bookName;
        color.sourceVersion = DRW::AC1024;
        value->setDwgCmColor(std::move(color));
    }

    bool writeColors_ {false};
    int invalidColorMode_ {0};
    dx_data data_;
};

class TableContentObjectRoundTripInterface final : public dx_iface {
public:
    static constexpr std::uint32_t kRoot = 0xF100u;
    static constexpr std::uint32_t kContent = 0xF110u;
    static constexpr std::uint32_t kStyle = 0xF120u;
    static constexpr std::uint32_t kExtension = 0xF130u;
    static constexpr std::uint32_t kMap = 0xF140u;
    static constexpr std::uint32_t kSentinel = 0xF150u;
    static constexpr std::uint32_t kField = 0xF160u;

    explicit TableContentObjectRoundTripInterface(dwgRW *writer = nullptr)
        : writer_(writer) {
        cData = &data_;
        currentBlock = data_.mBlock;
        content_.handle = kContent;
        content_.parentHandle = kRoot;
        content_.m_semanticContentComplete = true;
        content_.m_content.m_name = "TABLECONTENT \xF0\x9F\x93\x90";
        content_.m_content.m_description = "R\xC3\xA9sum\xC3\xA9 \xE8\xA1\xA8";
        content_.m_content.m_columns.resize(2u);
        content_.m_content.m_columns[0].m_name = "Left";
        content_.m_content.m_columns[0].m_width = 12.5;
        content_.m_content.m_columns[0].m_styleId = 101;
        content_.m_content.m_columns[1].m_name = "Right";
        content_.m_content.m_columns[1].m_width = 7.5;
        content_.m_content.m_rows.resize(2u);
        for (DRW_TableRow& row : content_.m_content.m_rows) {
            row.m_height = 4.25;
            row.m_styleId = 2;
            row.m_cells.resize(2u);
        }
        DRW_TableCell& cell = content_.m_content.m_rows[0].m_cells[0];
        cell.m_styleId = 101;
        cell.m_flags = 0x11;
        cell.m_toolTip = content_.m_content.m_description;
        DRW_TableCellContent text;
        text.m_type = 1;
        text.m_text = content_.m_content.m_description;
        text.m_value.m_dataType = 4;
        text.m_value.m_value.addString(1, text.m_text);
        text.m_value.m_valueString = text.m_text;
        DRW_TableCellContent field;
        field.m_type = 2;
        field.m_handle = kField;
        DRW_TableCellContent objectId;
        objectId.m_type = 1;
        objectId.m_value.m_dataType = 64;
        objectId.m_value.m_handle = DRW::DwgStandardTextStyleHandle;
        cell.m_contents = {text, field, objectId};
        content_.m_content.m_fieldHandles = {kField};
        content_.m_content.m_tableStyleHandle = kStyle;
        DRW_TableMergedRange merged;
        merged.m_topRow = 1;
        merged.m_bottomRow = 1;
        merged.m_rightColumn = 1;
        content_.m_content.m_mergedRanges = {merged};
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {
        if (writer_ == nullptr)
            return;
        registered_ = writer_->registerDwgNamedObjectDictionaryEntry(
            "LOCAL_TABLECONTENT_GRAPH", kRoot);
        if (writer_->getVersion() == DRW::AC1021) {
            DRW_TableStyle style;
            style.handle = kStyle;
            DRW_CellStyleMap map;
            map.handle = kMap;
            DRW_Field field;
            field.handle = kField;
            registered_ = registered_
                && writer_->registerTableContentObjectClass(&content_)
                && writer_->registerTableStyleObjectClass(&style)
                && writer_->registerCellStyleMapObjectClass(&map)
                && writer_->registerFieldObjectClass(&field);
            contentClass_ = writer_->getDwgTypedClassNumber(
                "AcDbTableContent", "TABLECONTENT");
        } else {
            refusedRegistration_ =
                !writer_->registerTableContentObjectClass(&content_);
        }
    }
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return true; }
    bool finalizeDwgWriteStructure() override { return true; }

    void writeObjects() override {
        if (writer_ == nullptr || !registered_)
            return;
        const bool supported = writer_->getVersion() == DRW::AC1021;
        DRW_Dictionary root;
        root.handle = kRoot;
        root.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
        root.hardOwner = 1;
        root.cloning = 1;
        root.m_entries.push_back({"AFTER_TABLECONTENT", kSentinel});
        if (supported) {
            root.m_entries.push_back({"CONTENT", kContent});
            root.m_entries.push_back({"STYLE", kStyle});
        }
        const bool rootWritten = writer_->writeDictionary(&root);
        if (supported) {
            DRW_TableStyle style;
            style.handle = kStyle;
            style.parentHandle = kRoot;
            style.xDictHandle = kExtension;
            style.setDwgCommonObjectState(0, 0, false);
            style.m_name = "LOCAL_CONTENT_STYLE";
            for (int index = 0; index < 3; ++index) {
                DRW_TableStyleRowStyle row;
                row.m_textHeight = 1.0 + index;
                row.m_textAlignment = 5;
                row.m_textStyleHandle = DRW::DwgStandardTextStyleHandle;
                row.m_valueDataType = 1;
                for (int edge = 0; edge < 6; ++edge) {
                    DRW_TableStyleBorder border;
                    border.m_edgeFlags = 1 << edge;
                    row.m_borders.push_back(border);
                }
                style.m_rowStyles.push_back(row);
            }
            DRW_Dictionary extension;
            extension.handle = kExtension;
            extension.parentHandle = kStyle;
            extension.hardOwner = 1;
            extension.cloning = 1;
            extension.m_entries.push_back(
                {"ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP", kMap});
            DRW_CellStyleMap map;
            map.handle = kMap;
            map.parentHandle = kExtension;
            DRW_TableStyleCellStyle custom;
            custom.m_type = 2;
            custom.m_id = 101;
            custom.m_styleClass = 1;
            custom.m_name = "LOCAL_CUSTOM_STYLE";
            map.m_cellStyles.push_back(custom);
            const bool styleWritten = writer_->writeTableStyleCellStyleMapGraph(
                &style, &extension, &map);

            auto invalid = content_;
            invalid.m_semanticContentComplete = false;
            const bool incompleteRefused = !writer_->writeTableContent(&invalid);
            invalid = content_;
            invalid.m_content.m_description.assign(0xFFFFu, 'x');
            const bool lateTextRefused = !writer_->writeTableContent(&invalid);
            const bool contentWritten = writer_->writeTableContent(&content_);
            DRW::DwgObjectFrameReceipt frame;
            frameReceiptSeen_ = contentWritten && writer_->getLastDwgObjectFrame(frame)
                && frame.objectHandle == kContent && frame.classNumber == contentClass_;

            DRW_Field field;
            field.handle = kField;
            field.parentHandle = kContent;
            field.m_evaluatorId = "ACAD";
            field.m_fieldCode = "LOCAL_TABLE_FIELD";
            field.m_value.m_dataType = 1;
            field.m_value.m_value.addInt(90, 42);
            field.m_valueString = "42";
            field.m_valueStringLength = 2;
            const bool fieldWritten = writer_->writeField(&field);
            payloadWritten_ = styleWritten && contentWritten && fieldWritten;
            refusalControls_ = incompleteRefused && lateTextRefused;
        } else {
            refusalControls_ = refusedRegistration_
                && !writer_->writeTableContent(&content_)
                && writer_->getDwgTypedClassNumber("AcDbTableContent", "TABLECONTENT") == 0u;
        }
        DRW_XRecord sentinel;
        sentinel.handle = kSentinel;
        sentinel.parentHandle = kRoot;
        sentinel.m_values.emplace_back(1, UTF8STRING("after-table-content"));
        const bool sentinelWritten = writer_->writeXRecord(&sentinel);
        allWritten_ = rootWritten && sentinelWritten && refusalControls_
            && (!supported || (payloadWritten_ && frameReceiptSeen_));
        classCountsValid_ = writer_->validateDwgClassInstanceCounts();
    }

    void addTableContent(const DRW_TableContentObject& value) override {
        if (value.handle == kContent) {
            content_ = value;
            ++contentCallbacks_;
        }
    }
    void addTableStyle(const DRW_TableStyle& value) override {
        if (value.handle == kStyle)
            styleSeen_ = value.parentHandle == kRoot && value.xDictHandle == kExtension;
    }
    void addCellStyleMap(const DRW_CellStyleMap& value) override {
        if (value.handle == kMap)
            mapSeen_ = value.parentHandle == kExtension && value.m_cellStyles.size() == 1u
                && value.m_cellStyles[0].m_id == 101;
    }
    void addNamedObjectDictionary(const DRW_Dictionary& value) override {
        addDictionary(value);
    }
    void addDictionary(const DRW_Dictionary& value) override {
        if (value.handle == DRW::DwgNamedObjectsDictionaryHandle) {
            nodRootSeen_ = std::count_if(value.m_entries.begin(), value.m_entries.end(),
                [](const DRW_Dictionary::Entry& entry) {
                    return entry.m_name == "LOCAL_TABLECONTENT_GRAPH" && entry.m_handle == kRoot;
                }) == 1;
        }
        if (value.handle == kRoot) {
            rootSeen_ = value.parentHandle == DRW::DwgNamedObjectsDictionaryHandle
                && value.hardOwner == 1;
            rootEntries_ = value.m_entries;
        }
        if (value.handle == kExtension)
            extensionSeen_ = value.parentHandle == kStyle && value.m_entries.size() == 1u
                && value.m_entries[0].m_handle == kMap
                && value.m_entries[0].m_name == "ACAD_ROUNDTRIP_2008_TABLESTYLE_CELLSTYLEMAP";
    }
    void addField(const DRW_Field& value) override {
        if (value.handle == kField)
            fieldSeen_ = value.parentHandle == kContent
                && value.m_fieldCode == "LOCAL_TABLE_FIELD"
                && value.m_value.m_dataType == 1 && value.m_value.m_value.i_val() == 42;
    }
    void addXRecord(const DRW_XRecord& value) override {
        if (value.handle == kSentinel)
            sentinelSeen_ = value.parentHandle == kRoot && value.m_values.size() == 1u
                && value.m_values[0].type() == DRW_Variant::STRING
                && UTF8STRING(value.m_values[0].c_str()) == "after-table-content";
    }
    void addUnsupportedObject(const DRW_UnsupportedObject& value) override {
        if (value.m_handle == kContent && value.m_recordName == "TABLECONTENT") {
            ++rawContentCallbacks_;
            rawClass_ = value;
        }
    }

    bool readMatches(bool supported, std::uint16_t classNumber) const {
        if (!nodRootSeen_ || !rootSeen_ || !sentinelSeen_
            || rootEntries_.size() != (supported ? 3u : 1u)
            || rootEntries_[0].m_name != "AFTER_TABLECONTENT"
            || rootEntries_[0].m_handle != kSentinel)
            return false;
        if (!supported)
            return contentCallbacks_ == 0u && rawContentCallbacks_ == 0u;
        if (contentCallbacks_ != 1u || rawContentCallbacks_ != 1u
            || rootEntries_[1].m_name != "CONTENT" || rootEntries_[1].m_handle != kContent
            || rootEntries_[2].m_name != "STYLE" || rootEntries_[2].m_handle != kStyle
            || !styleSeen_ || !extensionSeen_ || !mapSeen_ || !fieldSeen_
            || !content_.m_parseComplete || !content_.m_semanticContentComplete
            || content_.parentHandle != kRoot
            || content_.m_content.m_name != "TABLECONTENT \xF0\x9F\x93\x90"
            || content_.m_content.m_description != "R\xC3\xA9sum\xC3\xA9 \xE8\xA1\xA8"
            || content_.m_content.m_tableStyleHandle != kStyle
            || content_.m_content.m_columns.size() != 2u
            || content_.m_content.m_rows.size() != 2u
            || content_.m_content.m_columns[0].m_styleId != 101
            || content_.m_content.m_columns[0].m_overrideStyleType != 3
            || content_.m_content.m_rows[0].m_styleId != 2
            || content_.m_content.m_rows[0].m_overrideStyleType != 2
            || content_.m_content.m_overrideStyleType != 4
            || content_.m_content.m_fieldHandles != std::vector<std::uint32_t>{kField}
            || content_.m_content.m_mergedRanges.size() != 1u
            || content_.m_content.m_mergedRanges[0].m_rightColumn != 1)
            return false;
        const auto& cells = content_.m_content.m_rows[0].m_cells;
        if (cells.size() != 2u || cells[0].m_styleId != 101
            || cells[0].m_overrideStyleType != 1
            || cells[0].m_contents.size() != 3u
            || cells[0].m_contents[0].m_type != 1
            || cells[0].m_contents[0].m_value.m_dataType != 4
            || cells[0].m_contents[0].m_text != content_.m_content.m_description
            || cells[0].m_contents[1].m_type != 2
            || cells[0].m_contents[1].m_handle != kField
            || cells[0].m_contents[2].m_type != 1
            || cells[0].m_contents[2].m_value.m_dataType != 64
            || cells[0].m_contents[2].m_value.m_handle != DRW::DwgStandardTextStyleHandle)
            return false;
        return rawClass_.m_hasClassDefinition && rawClass_.m_className == "AcDbTableContent"
            && rawClass_.m_objectType == classNumber && classNumber >= 500u
            && rawClass_.m_classAppName == "ObjectDBX Classes"
            && rawClass_.m_classProxyFlag == 1152u && !rawClass_.m_classWasProxy
            && rawClass_.m_classEntityFlagRaw == 0x1F3
            && rawClass_.m_classDwgVersion == 25 && rawClass_.m_classMaintenanceVersion == 21
            && rawClass_.m_classUnknown1 == 0 && rawClass_.m_classUnknown2 == 0;
    }

    dwgRW *writer_ = nullptr;
    DRW_TableContentObject content_;
    DRW_UnsupportedObject rawClass_;
    std::uint16_t contentClass_ = 0u;
    bool registered_ = false, refusedRegistration_ = false;
    bool payloadWritten_ = false, refusalControls_ = false;
    bool frameReceiptSeen_ = false, allWritten_ = false, classCountsValid_ = false;
    bool nodRootSeen_ = false, rootSeen_ = false, sentinelSeen_ = false, styleSeen_ = false;
    bool extensionSeen_ = false, mapSeen_ = false, fieldSeen_ = false;
    std::size_t contentCallbacks_ = 0u, rawContentCallbacks_ = 0u;
    std::vector<DRW_Dictionary::Entry> rootEntries_;
private:
    dx_data data_;
};

bool runTableContentObjectRoundTrip(const std::filesystem::path& directory) {
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    for (DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                 DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        const auto path = directory / ("libdxfrw-tablecontent-object-"
            + std::to_string(unique) + "-" + std::to_string(static_cast<int>(version)) + ".dwg");
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
        } cleanup{path};
        dwgRW writer(path.string().c_str());
        TableContentObjectRoundTripInterface source(&writer);
        const bool write = writer.write(&source, version, true);
        if (!write || !source.allWritten_ || !source.classCountsValid_) {
            const auto diagnostic = writer.getLastDiagnostic();
            std::cerr << "TABLECONTENT object write failed version=" << static_cast<int>(version)
                      << " complete=" << source.allWritten_ << " counts=" << source.classCountsValid_
                      << " payload=" << source.payloadWritten_ << " refusal=" << source.refusalControls_
                      << " diagnostic=" << diagnostic.code << ": " << diagnostic.message << '\n';
            return false;
        }
        dwgRW reader(path.string().c_str());
        TableContentObjectRoundTripInterface sink;
        if (!reader.read(&sink, false)
            || !sink.readMatches(version == DRW::AC1021, source.contentClass_)) {
            const auto diagnostic = reader.getLastDiagnostic();
            std::cerr << "TABLECONTENT object read failed version=" << static_cast<int>(version)
                      << " callbacks=" << sink.contentCallbacks_ << " raw=" << sink.rawContentCallbacks_
                      << " diagnostic=" << diagnostic.code << ": " << diagnostic.message << '\n';
            return false;
        }
    }
    return true;
}

class LocalDwgSectionCmColorInterface final : public dx_iface {
public:
    LocalDwgSectionCmColorInterface(dwgRW* writer, DRW_Section section,
                                    bool write)
        : writer_(writer), section_(std::move(section)), write_(write) {
        cData = &data_;
    }

    void writeHeader(DRW_Header& header) override { header.vars.clear(); }
    void writeDwgClasses() override {
        if (writer_ == nullptr || !write_)
            return;
        DRW_Section registration;
        registration.handle = section_.handle;
        registration.m_kind = DRW_Section::Settings;
        registered_ = writer_->registerSectionObjectClass(&registration);
    }
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeEntities() override {}
    void writeObjects() override {
        if (writer_ != nullptr && write_ && registered_)
            wrote_ = writer_->writeSection(&section_);
    }
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeDimstyles() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeAppId() override {}
    bool finalizeDwgWrite() override { return true; }
    bool finalizeDwgWriteStructure() override { return true; }

    void addSection(const DRW_Section& section) override {
        if (section.handle == section_.handle
            && section.m_kind == DRW_Section::Settings) {
            captured_ = section;
            seen_ = true;
        }
    }

    bool wrote() const noexcept { return wrote_; }
    bool registered() const noexcept { return registered_; }
    bool seen() const noexcept { return seen_; }
    const DRW_Section& captured() const noexcept { return captured_; }

private:
    dwgRW* writer_ {nullptr};
    DRW_Section section_;
    bool write_ {false};
    bool registered_ {false};
    bool wrote_ {false};
    bool seen_ {false};
    DRW_Section captured_;
    dx_data data_;
};

DRW_Section makeSectionSettingsCmColorCase(int invalidMode = 0) {
    DRW_Section section;
    section.handle = 0xE800u;
    section.parentHandle = DRW::DwgNamedObjectsDictionaryHandle;
    section.m_kind = DRW_Section::Settings;
    section.m_currentType = 1;

    DRW_SectionTypeSettings type;
    type.m_type = 2;
    type.m_generation = 3;

    DRW_SectionGeometrySettings rgbNamed;
    rgbNamed.m_numGeometries = 1;
    rgbNamed.m_color = 256;
    rgbNamed.m_rgbColor = 0x123456;
    rgbNamed.m_hasRgbColor = true;
    rgbNamed.m_colorMethod = dwgColor::RGB;
    rgbNamed.m_colorFlags = 3u;
    rgbNamed.m_colorName = "accent";
    rgbNamed.m_colorBookName = "sample-book";
    type.m_geometry.push_back(rgbNamed);

    DRW_SectionGeometrySettings bookOnly;
    bookOnly.m_numGeometries = 2;
    bookOnly.m_color = 0;
    bookOnly.m_colorMethod = dwgColor::BYBLOCK;
    bookOnly.m_colorFlags = 2u;
    bookOnly.m_colorBookName = "book-only";
    type.m_geometry.push_back(bookOnly);

    DRW_SectionGeometrySettings flaggedEmpty;
    flaggedEmpty.m_numGeometries = 3;
    flaggedEmpty.m_color = 256;
    flaggedEmpty.m_colorMethod = dwgColor::BYLAYER;
    flaggedEmpty.m_colorFlags = 1u;
    type.m_geometry.push_back(flaggedEmpty);

    if (!type.m_geometry.empty()) {
        DRW_SectionGeometrySettings& invalid = type.m_geometry.front();
        switch (invalidMode) {
        case 1: invalid.m_colorMethod = 0xC5u; break;
        case 2: invalid.m_colorRawIndex = 1u; break;
        case 3: invalid.m_colorFlags = 0x80u; break;
        case 4: invalid.m_colorFlags = 1u; break;
        case 5: invalid.m_rgbColor = 0x01000000; break;
        default: break;
        }
    }
    section.m_types.push_back(std::move(type));
    return section;
}

bool sectionSettingsCmColorMatches(const DRW_Section& section) {
    if (section.m_kind != DRW_Section::Settings || section.m_types.size() != 1u
        || section.m_types.front().m_geometry.size() != 3u)
        return false;
    const auto& geometry = section.m_types.front().m_geometry;
    return geometry[0].m_color == 256
        && geometry[0].m_rgbColor == 0x123456
        && geometry[0].m_hasRgbColor
        && geometry[0].m_colorMethod == dwgColor::RGB
        && geometry[0].m_colorFlags == 3u
        && geometry[0].m_colorRawIndex == 0u
        && geometry[0].m_colorName == "accent"
        && geometry[0].m_colorBookName == "sample-book"
        && geometry[1].m_color == 0
        && !geometry[1].m_hasRgbColor
        && geometry[1].m_colorMethod == dwgColor::BYBLOCK
        && geometry[1].m_colorFlags == 2u
        && geometry[1].m_colorRawIndex == 0u
        && geometry[1].m_colorName.empty()
        && geometry[1].m_colorBookName == "book-only"
        && geometry[2].m_color == 256
        && geometry[2].m_colorMethod == dwgColor::BYLAYER
        && geometry[2].m_colorFlags == 1u
        && geometry[2].m_colorRawIndex == 0u
        && geometry[2].m_colorName.empty()
        && geometry[2].m_colorBookName.empty();
}

bool runSectionSettingsCmColorRoundTrip(
        const std::filesystem::path& directory) {
    const std::uint64_t nonce = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const std::filesystem::path output = directory
        / ("libdxfrw-section-settings-cmc-" + std::to_string(nonce)
           + ".dwg");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    } cleanup{output};

    dwgRW writer(output.string().c_str());
    LocalDwgSectionCmColorInterface source(
        &writer, makeSectionSettingsCmColorCase(), true);
    const bool written = writer.write(&source, DRW::AC1024, true)
        && source.registered() && source.wrote();
    if (!written) {
        const DRW_OperationDiagnostic diagnostic = writer.getLastDiagnostic();
        std::cerr << "SECTION_SETTINGS CMC write failed: "
                  << diagnostic.code << ": " << diagnostic.message
                  << " error=" << static_cast<int>(writer.getError()) << '\n';
        return false;
    }

    dwgRW reader(output.string().c_str());
    LocalDwgSectionCmColorInterface sink(
        nullptr, makeSectionSettingsCmColorCase(), false);
    const bool read = reader.read(&sink, false) && sink.seen()
        && sectionSettingsCmColorMatches(sink.captured());
    if (!read) {
        const DRW_OperationDiagnostic diagnostic = reader.getLastDiagnostic();
        std::cerr << "SECTION_SETTINGS CMC read failed: "
                  << diagnostic.code << ": " << diagnostic.message
                  << " error=" << static_cast<int>(reader.getError()) << '\n';
        return false;
    }
    DRW_Section copied(sink.captured());
    DRW_Section assigned;
    assigned = sink.captured();
    if (!sectionSettingsCmColorMatches(copied)
        || !sectionSettingsCmColorMatches(assigned))
        return false;

    for (int invalidMode = 1; invalidMode <= 5; ++invalidMode) {
        const std::string sentinel = "preserve invalid SECTION_SETTINGS\n";
        {
            std::ofstream previous(output,
                                   std::ios::binary | std::ios::trunc);
            previous << sentinel;
            if (!previous)
                return false;
        }
        const auto readOutput = [&output]() {
            std::ifstream input(output, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>{input},
                               std::istreambuf_iterator<char>{});
        };
        dwgRW refusalWriter(output.string().c_str());
        LocalDwgSectionCmColorInterface invalidSource(
            &refusalWriter, makeSectionSettingsCmColorCase(invalidMode), true);
        const bool refused = !refusalWriter.write(
            &invalidSource, DRW::AC1024, true);
        if (!refused || readOutput() != sentinel) {
            std::cerr << "SECTION_SETTINGS CMC invalid mode " << invalidMode
                      << " did not fail atomically\n";
            return false;
        }
    }

    std::cout << "SECTION_SETTINGS CMC retention/refusal: PASS\n";
    return true;
}
}

namespace {
class TableGeometryFileWriter final : public dx_iface {
public:
    TableGeometryFileWriter(dwgRW& writer, bool invalid)
        : writer_(writer) {
        geometry_.handle = 0x700u;
        geometry_.parentHandle = DRW::DwgModelSpaceBlockRecordHandle;
        geometry_.setDwgCommonObjectState(0, 1u, false);
        geometry_.m_rowCount = 1;
        geometry_.m_columnCount = 2;
        geometry_.m_cellCount = invalid ? 3 : 2;
        geometry_.m_cells.resize(2);
        for (std::size_t i = 0; i < geometry_.m_cells.size(); ++i) {
            auto& cell = geometry_.m_cells[i];
            cell.m_flags = static_cast<std::int32_t>(i + 1);
            cell.m_widthWithGap = 2.5 + i;
            cell.m_heightWithGap = 3.5 + i;
            cell.m_unknownHandle = i == 0 ? 0u : 0x701u;
            DRW_TableGeometryContent content;
            content.m_topLeft = {1.0 + i, 2.0, 3.0};
            content.m_center = {4.0, 5.0 + i, 6.0};
            content.m_contentWidth = 7.0;
            content.m_contentHeight = 8.0;
            content.m_width = 9.0;
            content.m_height = 10.0;
            content.m_hasDwgUnknownValue = true;
            content.m_unknown = static_cast<std::int32_t>(17 + i);
            content.m_dwgUnknownValue = static_cast<double>(content.m_unknown);
            cell.m_contents.push_back(content);
        }
    }
    void writeHeader(DRW_Header& h) override { h.vars.clear(); }
    void writeDwgClasses() override {
        registered_ = writer_.registerTableGeometryObjectClass(&geometry_);
    }
    void collectDwgAppIds() override {}
    void writeBlocks() override {}
    void writeBlockRecords() override {}
    void writeLTypes() override {}
    void writeLayers() override {}
    void writeTextstyles() override {}
    void writeVports() override {}
    void writeViews() override {}
    void writeUCSs() override {}
    void writeDimstyles() override {}
    void writeAppId() override {}
    void writeEntities() override {
        DRW_Line line;
        line.handle = 0x701u;
        line.basePoint = {1.0, 2.0, 3.0};
        line.secPoint = {4.0, 5.0, 6.0};
        lineWritten_ = writer_.writeLine(&line);
    }
    void writeObjects() override {
        geometryWritten_ = registered_ && writer_.writeTableGeometry(&geometry_);
    }
    bool finalizeDwgWrite() override { return lineWritten_ && geometryWritten_; }
    bool finalizeDwgWriteStructure() override { return true; }
private:
    dwgRW& writer_;
    DRW_TableGeometry geometry_;
    bool registered_{false}, lineWritten_{false}, geometryWritten_{false};
};

class TableGeometryFileReader final : public dx_iface {
public:
    void addTableGeometry(const DRW_TableGeometry& geometry) override {
        ++count;
        matches = geometry.handle == 0x700u
            && geometry.parentHandle == DRW::DwgModelSpaceBlockRecordHandle
            && geometry.m_rowCount == 1 && geometry.m_columnCount == 2
            && geometry.m_cellCount == 2 && geometry.m_cells.size() == 2;
        if (!matches) return;
        for (std::size_t i = 0; i < geometry.m_cells.size(); ++i) {
            const auto& cell = geometry.m_cells[i];
            matches = matches && cell.m_flags == static_cast<int>(i + 1)
                && cell.m_widthWithGap == 2.5 + i && cell.m_heightWithGap == 3.5 + i
                && cell.m_unknownHandle == (i == 0 ? 0u : 0x701u)
                && cell.m_contents.size() == 1;
            if (!matches) return;
            const auto& content = cell.m_contents[0];
            matches = content.m_topLeft.x == 1.0 + i && content.m_topLeft.y == 2.0
                && content.m_topLeft.z == 3.0 && content.m_center.x == 4.0
                && content.m_center.y == 5.0 + i && content.m_center.z == 6.0
                && content.m_contentWidth == 7.0 && content.m_contentHeight == 8.0
                && content.m_width == 9.0 && content.m_height == 10.0
                && content.m_unknown == static_cast<std::int32_t>(17 + i)
                && content.m_dwgUnknownValue == static_cast<double>(17 + i);
        }
    }
    unsigned count{0};
    bool matches{false};
};

bool runTableGeometryFileWriter(const std::filesystem::path& directory, bool keep) {
    const DRW::Version versions[] = {DRW::AC1021, DRW::AC1024, DRW::AC1027, DRW::AC1032};
    for (auto version : versions) {
        const auto path = directory / ("libdxfrw-tablegeometry-" + std::to_string(version) + ".dwg");
        dwgRW writer(path.string().c_str());
        TableGeometryFileWriter source(writer, false);
        if (!writer.write(&source, version, false)) return false;
        dwgRW reader(path.string().c_str());
        TableGeometryFileReader capture;
        dx_data data;
        capture.cData = &data;
        if (!reader.read(&capture, false) || capture.count != 1u || !capture.matches
            || reader.getObjectParseFailures() != 0u || reader.getEntityParseFailures() != 0u)
            return false;
        if (!keep) {
            std::error_code ec;
            std::filesystem::remove(path, ec);
        }
        const auto invalidPath = directory / "libdxfrw-tablegeometry-invalid.dwg";
        dwgRW invalidWriter(invalidPath.string().c_str());
        TableGeometryFileWriter invalid(invalidWriter, true);
        if (invalidWriter.write(&invalid, version, false)) return false;
        std::error_code ec;
        std::filesystem::remove(invalidPath, ec);
    }
    return true;
}
} // namespace
