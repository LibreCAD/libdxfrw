#line 10077 "tests/dxf_write_allocation_transaction_tests.cpp"
namespace {
bool runSplineVersionSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "SPLINE version transaction: " << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");

    const auto makeSpline = [](bool fitOnly) {
        DRW_Spline value;
        value.normalVec = DRW_Coord(0.0, 0.0, 1.0);
        value.tgStart = DRW_Coord(1.0, 0.0, 0.0);
        value.tgEnd = DRW_Coord(0.0, 1.0, 0.0);
        value.tolknot = 1.0e-6;
        value.tolcontrol = 2.0e-6;
        value.tolfit = 3.0e-6;
        if (fitOnly) {
            value.degree = 3;
            value.fitlist = {
                std::make_shared<DRW_Coord>(DRW_Coord(0.0, 0.0, 0.0)),
                std::make_shared<DRW_Coord>(DRW_Coord(2.0, 3.0, 1.0)),
                std::make_shared<DRW_Coord>(DRW_Coord(4.0, 0.0, 2.0))};
            value.nfit = static_cast<std::int32_t>(value.fitlist.size());
        } else {
            value.degree = 2;
            value.flags = 12; // planar + rational for the non-unit middle weight
            value.knotslist = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
            value.weightlist = {1.0, 1.25, 1.0};
            value.controllist = {
                std::make_shared<DRW_Coord>(DRW_Coord(0.0, 0.0, 0.0)),
                std::make_shared<DRW_Coord>(DRW_Coord(2.0, 3.0, 1.0)),
                std::make_shared<DRW_Coord>(DRW_Coord(4.0, 0.0, 2.0))};
            value.nknots = static_cast<std::int32_t>(value.knotslist.size());
            value.ncontrol = static_cast<std::int32_t>(value.controllist.size());
        }
        return value;
    };
    const auto sameSpline = [](const DRW_Spline& actual,
                               const DRW_Spline& expected) {
        if (actual.handle != expected.handle || actual.degree != expected.degree
            || actual.flags != expected.flags
            || actual.nknots != expected.nknots
            || actual.ncontrol != expected.ncontrol
            || actual.nfit != expected.nfit
            || actual.normalVec.x != expected.normalVec.x
            || actual.normalVec.y != expected.normalVec.y
            || actual.normalVec.z != expected.normalVec.z
            || actual.tgStart.x != expected.tgStart.x
            || actual.tgStart.y != expected.tgStart.y
            || actual.tgStart.z != expected.tgStart.z
            || actual.tgEnd.x != expected.tgEnd.x
            || actual.tgEnd.y != expected.tgEnd.y
            || actual.tgEnd.z != expected.tgEnd.z
            || actual.tolknot != expected.tolknot
            || actual.tolcontrol != expected.tolcontrol
            || actual.tolfit != expected.tolfit
            || actual.knotslist != expected.knotslist
            || actual.weightlist != expected.weightlist
            || actual.controllist.size() != expected.controllist.size()
            || actual.fitlist.size() != expected.fitlist.size())
            return false;
        for (std::size_t i = 0; i < actual.controllist.size(); ++i) {
            if (!actual.controllist[i] || !expected.controllist[i]
                || actual.controllist[i]->x != expected.controllist[i]->x
                || actual.controllist[i]->y != expected.controllist[i]->y
                || actual.controllist[i]->z != expected.controllist[i]->z)
                return false;
        }
        for (std::size_t i = 0; i < actual.fitlist.size(); ++i) {
            if (!actual.fitlist[i] || !expected.fitlist[i]
                || actual.fitlist[i]->x != expected.fitlist[i]->x
                || actual.fitlist[i]->y != expected.fitlist[i]->y
                || actual.fitlist[i]->z != expected.fitlist[i]->z)
                return false;
        }
        return true;
    };
    class SplineExport final : public dx_iface {
    public:
        SplineExport(dxfRW& codec, DRW_Spline source)
            : output(codec), spline(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeEntities() override { emitted = output.writeSpline(&spline); }
        bool finalizeDxfWrite() override { return emitted; }
        dxfRW& output;
        dx_data storage;
        DRW_Spline spline;
        bool emitted = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version expectedVersion,
                                     bool fitOnly) {
        dx_data decoded;
        dx_iface reader;
        if (!reader.fileImport(path.string(), &decoded, false)
            || decoded.sourceVersion != expectedVersion
            || decoded.mBlock == nullptr || decoded.mBlock->ent.size() != 1u)
            return false;
        const auto* actual = dynamic_cast<const DRW_Spline*>(
            decoded.mBlock->ent.front());
        DRW_Spline expected = makeSpline(fitOnly);
        if (actual != nullptr)
            expected.handle = actual->handle;
        const bool matches = actual != nullptr && actual->handle != 0u
            && sameSpline(*actual, expected);
        if (!matches && actual != nullptr) {
            std::cerr << "SPLINE readback mismatch " << path << ": flags "
                      << actual->flags << '/' << expected.flags << ", counts "
                      << actual->knotslist.size() << '/'
                      << expected.knotslist.size() << ' '
                      << actual->controllist.size() << '/'
                      << expected.controllist.size() << ", weights "
                      << actual->weightlist.size() << '/'
                      << expected.weightlist.size() << ", tolerances "
                      << actual->tolknot << '/' << expected.tolknot << ' '
                      << actual->tolcontrol << '/' << expected.tolcontrol << ' '
                      << actual->tolfit << '/' << expected.tolfit << '\n';
        }
        return matches;
    };
    const std::array<std::pair<DRW::Version, const char*>, 7> versions = {{
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}}};
    const std::string sentinel = "previous complete SPLINE destination\n";
    for (const auto& version : versions) {
      for (const bool fitOnly : {false, true}) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("spline-") + version.second
                   + (fitOnly ? "-fit" : "-rational")
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                SplineExport adapter(codec, makeSpline(fitOnly));
                if (!codec.write(&adapter, version.first, binary)
                    || !adapter.emitted)
                    return fail("warm-up write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                SplineExport adapter(codec, makeSpline(fitOnly));
                armAllocationFailure(1000000000L);
                const bool wrote = codec.write(&adapter, version.first, binary);
                allocationCount = static_cast<long>(allocationAttempts);
                disarmAllocationFailure();
                const bool bytesRead = readBytes(output, expectedBytes);
                const bool readback = bytesRead
                    && readbackMatches(output, version.first, fitOnly);
                if (!wrote || !adapter.emitted || allocationFailed
                    || allocationCount <= 0 || !bytesRead || !readback) {
                    std::cerr << "SPLINE calibration " << version.second << ' '
                              << (binary ? "Binary" : "ASCII")
                              << ": write=" << wrote
                              << " emitted=" << adapter.emitted
                              << " allocationFailed=" << allocationFailed
                              << " attempts=" << allocationCount
                              << " bytes=" << bytesRead
                              << " readback=" << readback << '\n';
                    return fail("calibration write/readback failed");
                }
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
                SplineExport adapter(codec, makeSpline(fitOnly));
                const DRW_Spline original(adapter.spline);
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
                    || !sameSpline(adapter.spline, original)
                    || !identitiesRolledBack || hasStagedOutput(output))
                    return fail("injected failure changed caller or destination state");
                const bool retried = codec.write(&adapter, version.first, binary)
                    && adapter.emitted;
                std::string retryBytes;
                if (!retried || !sameSpline(adapter.spline, original)
                    || !readBytes(output, retryBytes)
                    || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first, fitOnly)
                    || hasStagedOutput(output))
                    return fail("same-writer retry or typed readback failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "SPLINE " << version.second << ' '
                      << (fitOnly ? "fit " : "rational ")
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", rollback/retry/readback=PASS\n";
        }
      }
    }
    return true;
}

bool runLightListSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "LIGHTLIST allocation transaction: " << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");

    const std::map<std::uint32_t, std::uint32_t> remap = {
        {0xD00u, 0xAD00u}, {0xA00u, 0xAA00u}, {0xA01u, 0xAA01u},
        {0xA02u, 0xAA02u}, {0xB00u, 0xAB00u}, {0xB01u, 0xAB01u}};
    const auto makeLightList = [] {
        DRW_LightList value;
        value.handle = 0xD00u;
        value.parentHandle = 0xA02u;
        value.m_classVersion = 1u;
        value.m_lightCount = 2u;
        value.m_lights = {{0xB00u, "key-light"}, {0xB01u, "fill-light"}};
        value.reactorHandles = {0xA01u};
        std::list<DRW_Variant> reactors;
        reactors.emplace_back(102, std::string("ACAD_REACTORS"));
        reactors.emplace_back(330, std::string("A00"));
        reactors.emplace_back(330, std::string("A01"));
        reactors.emplace_back(102, std::string("}"));
        value.appData.push_back(std::move(reactors));
        return value;
    };
    class LightListExport final : public dx_iface {
    public:
        LightListExport(dxfRW& codec, DRW_LightList source)
            : output(codec), list(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeObjects() override { written = output.writeLightList(&list); }
        bool finalizeDxfWrite() override { return written; }
        dxfRW& output;
        dx_data storage;
        DRW_LightList list;
        bool written = false;
    };
    class LightListReadback final : public dx_iface {
    public:
        LightListReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addLightList(const DRW_LightList& value) override {
            captured = value;
            found = true;
        }
        dx_data storage;
        DRW_LightList captured;
        bool found = false;
    };
    const auto readbackMatches = [](const std::filesystem::path& path,
                                    const char* expectedVersion,
                                    DRW::Version expectedSourceVersion,
                                    bool binary) {
        std::ifstream input(path, std::ios::binary);
        if (!input)
            return false;
        if (binary)
            input.seekg(22, std::ios::beg);
        std::unique_ptr<dxfReader> rawReader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&input))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&input));
        int code = 0;
        bool versionMatches = false;
        while (rawReader->readRec(&code)) {
            if (code == 9 && rawReader->getStringView() == "$ACADVER") {
                versionMatches = rawReader->readRec(&code) && code == 1
                    && rawReader->getStringView() == expectedVersion;
                break;
            }
        }
        if (!versionMatches)
            return false;

        const std::string pathString = path.string();
        dxfRW reader(pathString.c_str());
        LightListReadback probe;
        return reader.read(&probe, true)
            && reader.getSourceVersion() == expectedSourceVersion
            && probe.found
            && probe.captured.handle == 0xAD00u
            && probe.captured.parentHandle == 0xAA02u
            && probe.captured.m_classVersion == 1u
            && probe.captured.m_lightCount == 2u
            && probe.captured.reactorHandles == std::vector<std::uint32_t>{0xAA01u}
            && probe.captured.m_lights.size() == 2u
            && probe.captured.m_lights[0].m_handle == 0xAB00u
            && probe.captured.m_lights[0].m_name == "key-light"
            && probe.captured.m_lights[1].m_handle == 0xAB01u
            && probe.captured.m_lights[1].m_name == "fill-light";
    };
    const std::string sentinel = "previous complete document\n";
    const std::array<std::pair<DRW::Version, const char*>, 4> versions = {{
        {DRW::AC1021, "AC1021"}, {DRW::AC1024, "AC1024"},
        {DRW::AC1027, "AC1027"}, {DRW::AC1032, "AC1032"}}};
    for (const auto& version : versions) {
        for (const bool binary : {false, true}) {
            const auto output = directory
                / (std::string("light-list-allocation-") + version.second
                   + (binary ? "-binary.dxf" : "-ascii.dxf"));
            if (!clearStagedOutput(output))
                return fail("could not clear stale output staging files in test scratch");
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                codec.setHandleRemap(remap);
                LightListExport adapter(codec, makeLightList());
                if (!codec.write(&adapter, version.first, binary))
                    return fail("warm-up write failed");
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                dxfRW codec(output.string().c_str());
                codec.setHandleRemap(remap);
                LightListExport adapter(codec, makeLightList());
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
                    std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                codec.setHandleRemap(remap);
                LightListExport adapter(codec, makeLightList());
                const DRW_LightList original(adapter.list);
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
                const bool callerSame = adapter.list.handle == original.handle
                    && adapter.list.parentHandle == original.parentHandle
                    && adapter.list.m_lights.size() == original.m_lights.size()
                    && adapter.list.m_lights[0].m_handle == original.m_lights[0].m_handle
                    && adapter.list.m_lights[0].m_name == original.m_lights[0].m_name
                    && adapter.list.m_lights[1].m_handle == original.m_lights[1].m_handle
                    && adapter.list.m_lights[1].m_name == original.m_lights[1].m_name
                    && adapter.list.reactorHandles == original.reactorHandles
                    && adapter.list.m_classVersion == original.m_classVersion
                    && adapter.list.m_lightCount == original.m_lightCount;
                const bool stageRemains = hasStagedOutput(output);
                if (wrote || !injected || !bytesRead || afterFailure != sentinel
                    || !identitiesRolledBack || !callerSame || stageRemains) {
                    std::cerr << "offset=" << offset << " wrote=" << wrote
                              << " injected=" << injected << " bytesRead=" << bytesRead
                              << " destinationPreserved=" << (afterFailure == sentinel)
                              << " identitiesRolledBack=" << identitiesRolledBack
                              << " callerSame=" << callerSame
                              << " stageRemains=" << stageRemains << '\n';
                    return fail("injected allocation failure changed bytes or caller fields");
                }

                const bool retried = codec.write(&adapter, version.first, binary);
                std::string retryBytes;
                const bool retryRead = readBytes(output, retryBytes);
                const bool readback = retryRead
                    && readbackMatches(output, version.second, version.first,
                                       binary);
                const bool stagedAfterRetry = hasStagedOutput(output);
                if (!retried || !retryRead || retryBytes != expectedBytes
                    || !readback || stagedAfterRetry) {
                    std::cerr << "version=" << version.second << " binary="
                              << binary << " retried=" << retried
                              << " retryRead=" << retryRead
                              << " bytesMatch=" << (retryBytes == expectedBytes)
                              << " readback=" << readback
                              << " staged=" << stagedAfterRetry << '\n';
                    return fail("same-codec retry or bounded readback failed");
                }
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            std::cout << "LIGHTLIST " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", caller/destination rollback, retry/readback=PASS\n";
        }
    }
    return true;
}

bool runSunStudySweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "SUNSTUDY allocation transaction: " << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const std::string sentinel = "previous complete document\n";
    const auto makeStudy = [] {
        DRW_SunStudy value;
        value.handle = 0xDA20u;
        value.parentHandle = 0xDA21u;
        value.m_classVersion = 1;
        value.m_setupName = "SUMMER_SOLSTICE";
        value.m_description = "Two dates, three hours";
        value.m_sheetSetName = "SOLAR_SET";
        value.m_sheetSubsetName = "NORTH";
        value.m_outputType = 0;
        value.m_useSubset = true;
        value.m_selectDatesFromCalendar = true;
        value.m_selectRangeOfDates = true;
        value.m_startTime = 100;
        value.m_endTime = 900;
        value.m_interval = 60;
        value.m_dates = {{2450000, 12345000}, {2450001, 86399000}};
        value.m_hours = {true, false, true};
        value.m_shadePlotType = 1;
        value.m_viewportCount = 2;
        value.m_rowCount = 1;
        value.m_columnCount = 2;
        value.m_spacing = 0.5;
        value.m_lockViewports = true;
        value.m_labelViewports = true;
        return value;
    };
    const auto sameStudy = [](const DRW_SunStudy& a, const DRW_SunStudy& b) {
        if (a.handle != b.handle || a.parentHandle != b.parentHandle
            || a.m_classVersion != b.m_classVersion
            || a.m_setupName != b.m_setupName
            || a.m_description != b.m_description
            || a.m_sheetSetName != b.m_sheetSetName
            || a.m_sheetSubsetName != b.m_sheetSubsetName
            || a.m_outputType != b.m_outputType || a.m_useSubset != b.m_useSubset
            || a.m_selectDatesFromCalendar != b.m_selectDatesFromCalendar
            || a.m_selectRangeOfDates != b.m_selectRangeOfDates
            || a.m_startTime != b.m_startTime || a.m_endTime != b.m_endTime
            || a.m_interval != b.m_interval || a.m_dates.size() != b.m_dates.size()
            || a.m_hours != b.m_hours || a.m_shadePlotType != b.m_shadePlotType
            || a.m_viewportCount != b.m_viewportCount || a.m_rowCount != b.m_rowCount
            || a.m_columnCount != b.m_columnCount || a.m_spacing != b.m_spacing
            || a.m_lockViewports != b.m_lockViewports
            || a.m_labelViewports != b.m_labelViewports)
            return false;
        for (std::size_t i = 0u; i < a.m_dates.size(); ++i) {
            if (a.m_dates[i].m_julianDay != b.m_dates[i].m_julianDay
                || a.m_dates[i].m_milliseconds != b.m_dates[i].m_milliseconds)
                return false;
        }
        return true;
    };
    class SunStudyExport final : public dx_iface {
    public:
        SunStudyExport(dxfRW& codec, DRW_SunStudy source)
            : output(codec), study(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeObjects() override { written = output.writeSunStudy(&study); }
        bool finalizeDxfWrite() override { return written; }
        dxfRW& output;
        dx_data storage;
        DRW_SunStudy study;
        bool written = false;
    };
    class SunStudyReadback final : public dx_iface {
    public:
        SunStudyReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addSunStudy(const DRW_SunStudy& value) override {
            study = value;
            found = true;
        }
        dx_data storage;
        DRW_SunStudy study;
        bool found = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     DRW::Version expectedVersion) {
        dxfRW reader(path.string().c_str());
        SunStudyReadback probe;
        if (!reader.read(&probe, true)
            || reader.getSourceVersion() != expectedVersion || !probe.found)
            return false;
        const DRW_SunStudy expected = makeStudy();
        return probe.study.handle != 0u
            && probe.study.parentHandle == expected.parentHandle
            && probe.study.m_classVersion == expected.m_classVersion
            && probe.study.m_setupName == expected.m_setupName
            && probe.study.m_description == expected.m_description
            && probe.study.m_sheetSetName == expected.m_sheetSetName
            && probe.study.m_sheetSubsetName == expected.m_sheetSubsetName
            && probe.study.m_outputType == expected.m_outputType
            && probe.study.m_useSubset == expected.m_useSubset
            && probe.study.m_selectDatesFromCalendar == expected.m_selectDatesFromCalendar
            && probe.study.m_selectRangeOfDates == expected.m_selectRangeOfDates
            && probe.study.m_startTime == expected.m_startTime
            && probe.study.m_endTime == expected.m_endTime
            && probe.study.m_interval == expected.m_interval
            && probe.study.m_dates.size() == expected.m_dates.size()
            && probe.study.m_dates[0].m_julianDay == expected.m_dates[0].m_julianDay
            && probe.study.m_dates[0].m_milliseconds == expected.m_dates[0].m_milliseconds
            && probe.study.m_dates[1].m_julianDay == expected.m_dates[1].m_julianDay
            && probe.study.m_dates[1].m_milliseconds == expected.m_dates[1].m_milliseconds
            && probe.study.m_hours == expected.m_hours
            && probe.study.m_shadePlotType == expected.m_shadePlotType
            && probe.study.m_viewportCount == expected.m_viewportCount
            && probe.study.m_rowCount == expected.m_rowCount
            && probe.study.m_columnCount == expected.m_columnCount
            && probe.study.m_spacing == expected.m_spacing
            && probe.study.m_lockViewports == expected.m_lockViewports
            && probe.study.m_labelViewports == expected.m_labelViewports;
    };

    const std::array<std::pair<DRW::Version, const char*>, 4> versions = {{
        {DRW::AC1021, "AC1021"}, {DRW::AC1024, "AC1024"},
        {DRW::AC1027, "AC1027"}, {DRW::AC1032, "AC1032"}}};
    for (const auto& version : versions) {
        const auto output = directory
            / (std::string("sun-study-allocation-") + version.second
               + ".dxf");
        if (!clearStagedOutput(output))
            return fail("could not clear stale output staging files in test scratch");
        for (const bool binary : {false, true}) {
            {
                dxfRW codec(output.string().c_str());
                SunStudyExport adapter(codec, makeStudy());
                if (!codec.write(&adapter, version.first, binary)) {
                    std::cerr << "warm-up binary=" << binary
                              << " objectWritten=" << adapter.written
                              << " error=" << codec.getError()
                              << " diagnostic=" << codec.getLastDiagnostic().code
                              << " message=" << codec.getLastDiagnostic().message
                              << '\n';
                    return fail("warm-up write failed");
                }
                std::error_code ignored;
                std::filesystem::remove(output, ignored);
            }
            {
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior.good())
                    return fail("could not seed calibration destination");
            }
            long allocationCount = 0;
            std::string expectedBytes;
            {
                dxfRW codec(output.string().c_str());
                SunStudyExport adapter(codec, makeStudy());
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
                    std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                    prior << sentinel;
                    if (!prior.good())
                        return fail("could not seed prior destination");
                }
                dxfRW codec(output.string().c_str());
                SunStudyExport adapter(codec, makeStudy());
                const DRW_SunStudy original(adapter.study);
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
                    || !sameStudy(adapter.study, original) || !identitiesRolledBack
                    || stageRemains) {
                    std::cerr << "offset=" << offset << " wrote=" << wrote
                              << " injected=" << injected
                              << " destinationPreserved=" << (afterFailure == sentinel)
                              << " callerSame=" << sameStudy(adapter.study, original)
                              << " identitiesRolledBack=" << identitiesRolledBack
                              << " stageRemains=" << stageRemains << '\n';
                    return fail("injected allocation failure changed caller or destination state");
                }
                const bool retried = codec.write(&adapter, version.first, binary);
                std::string retryBytes;
                if (!retried || !sameStudy(adapter.study, original)
                    || !readBytes(output, retryBytes) || retryBytes != expectedBytes
                    || !readbackMatches(output, version.first) || hasStagedOutput(output))
                    return fail("same-codec retry or typed readback failed");
            }
            std::cout << "SUNSTUDY " << version.second << ' '
                      << (binary ? "Binary" : "ASCII")
                      << ": allocation offsets=" << allocationCount
                      << ", caller/destination rollback, retry/readback=PASS\n";
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
        }
    }
    return true;
}

bool runSpatialFilterSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "SPATIAL_FILTER allocation transaction: " << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto output = directory / "spatial-filter-allocation-transaction.dxf";
    if (!clearStagedOutput(output))
        return fail("could not clear stale output staging files in test scratch");
    const std::string sentinel = "previous complete document\n";
    const auto makeFilter = [] {
        DRW_SpatialFilter value;
        value.handle = 0xDB00u;
        value.parentHandle = 0xDB01u;
        value.m_boundaryPoints = {{1.25, -2.5, 0.0}, {4.75, 6.5, 0.0},
                                  {8.0, 3.25, 0.0}};
        value.m_normal = {0.0, 0.0, 1.0};
        value.m_origin = {3.0, -4.0, 5.0};
        value.m_displayBoundary = true;
        value.m_clipFrontPlane = true;
        value.m_clipBackPlane = true;
        value.m_frontDistance = 12.5;
        value.m_backDistance = -7.25;
        for (std::size_t i = 0u; i < 12u; ++i) {
            value.m_inverseInsertTransform.push_back(100.0 + i);
            value.m_insertTransform.push_back(200.0 + i);
        }
        return value;
    };
    const auto sameFilter = [](const DRW_SpatialFilter& a,
                               const DRW_SpatialFilter& b) {
        if (a.handle != b.handle || a.parentHandle != b.parentHandle
            || a.m_boundaryPoints.size() != b.m_boundaryPoints.size()
            || a.m_normal.x != b.m_normal.x || a.m_normal.y != b.m_normal.y
            || a.m_normal.z != b.m_normal.z || a.m_origin.x != b.m_origin.x
            || a.m_origin.y != b.m_origin.y || a.m_origin.z != b.m_origin.z
            || a.m_displayBoundary != b.m_displayBoundary
            || a.m_clipFrontPlane != b.m_clipFrontPlane
            || a.m_clipBackPlane != b.m_clipBackPlane
            || a.m_frontDistance != b.m_frontDistance
            || a.m_backDistance != b.m_backDistance
            || a.m_inverseInsertTransform != b.m_inverseInsertTransform
            || a.m_insertTransform != b.m_insertTransform)
            return false;
        for (std::size_t i = 0u; i < a.m_boundaryPoints.size(); ++i) {
            if (a.m_boundaryPoints[i].x != b.m_boundaryPoints[i].x
                || a.m_boundaryPoints[i].y != b.m_boundaryPoints[i].y
                || a.m_boundaryPoints[i].z != b.m_boundaryPoints[i].z)
                return false;
        }
        return true;
    };
    class SpatialFilterExport final : public dx_iface {
    public:
        SpatialFilterExport(dxfRW& codec, DRW_SpatialFilter source)
            : output(codec), filter(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeObjects() override { written = output.writeSpatialFilter(&filter); }
        bool finalizeDxfWrite() override { return written; }
        dxfRW& output;
        dx_data storage;
        DRW_SpatialFilter filter;
        bool written = false;
    };
    class SpatialFilterReadback final : public dx_iface {
    public:
        SpatialFilterReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addSpatialFilter(const DRW_SpatialFilter& value) override {
            filter = value;
            found = true;
        }
        dx_data storage;
        DRW_SpatialFilter filter;
        bool found = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path) {
        dxfRW reader(path.string().c_str());
        SpatialFilterReadback probe;
        return reader.read(&probe, true) && probe.found
            && sameFilter(probe.filter, makeFilter());
    };

    for (const bool binary : {false, true}) {
        {
            dxfRW codec(output.string().c_str());
            SpatialFilterExport adapter(codec, makeFilter());
            if (!codec.write(&adapter, DRW::AC1027, binary))
                return fail("warm-up write failed");
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
        }
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
            if (!prior.good())
                return fail("could not seed calibration destination");
        }
        long allocationCount = 0;
        std::string expectedBytes;
        {
            dxfRW codec(output.string().c_str());
            SpatialFilterExport adapter(codec, makeFilter());
            armAllocationFailure(1000000000L);
            const bool wrote = codec.write(&adapter, DRW::AC1027, binary);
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
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior.good())
                    return fail("could not seed prior destination");
            }
            dxfRW codec(output.string().c_str());
            SpatialFilterExport adapter(codec, makeFilter());
            const DRW_SpatialFilter original(adapter.filter);
            armAllocationFailure(offset);
            const bool wrote = codec.write(&adapter, DRW::AC1027, binary);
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
                || !sameFilter(adapter.filter, original)
                || !identitiesRolledBack || stageRemains) {
                std::cerr << "offset=" << offset << " wrote=" << wrote
                          << " injected=" << injected
                          << " destinationPreserved=" << (afterFailure == sentinel)
                          << " callerSame=" << sameFilter(adapter.filter, original)
                          << " identitiesRolledBack=" << identitiesRolledBack
                          << " stageRemains=" << stageRemains << '\n';
                return fail("injected allocation failure changed caller or destination state");
            }
            const bool retried = codec.write(&adapter, DRW::AC1027, binary);
            std::string retryBytes;
            if (!retried || !sameFilter(adapter.filter, original)
                || !readBytes(output, retryBytes) || retryBytes != expectedBytes
                || !readbackMatches(output) || hasStagedOutput(output))
                return fail("same-codec retry or typed readback failed");
        }
        std::cout << "SPATIAL_FILTER " << (binary ? "Binary" : "ASCII")
                  << ": allocation offsets=" << allocationCount
                  << ", caller/destination rollback, retry/readback=PASS\n";
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    return true;
}

bool runSectionManagerSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "SECTIONMANAGER allocation transaction: " << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto output = directory / "section-manager-allocation-transaction.dxf";
    if (!clearStagedOutput(output))
        return fail("could not clear stale output staging files in test scratch");
    const std::string sentinel = "previous complete document\n";
    const std::map<std::uint32_t, std::uint32_t> remap = {
        {0xDC00u, 0xEDC00u}, {0xDC01u, 0xEDC01u},
        {0xDC02u, 0xEDC02u}, {0xDC03u, 0xEDC03u},
        {0xDC04u, 0xEDC04u}};
    const auto makeManager = [] {
        DRW_Section value;
        value.handle = 0xDC00u;
        value.parentHandle = 0xDC01u;
        value.m_kind = DRW_Section::Manager;
        value.m_isLive = true;
        value.m_sectionCount = 3;
        value.m_sectionHandles = {0xDC02u, 0xDC03u, 0xDC04u};
        return value;
    };
    const auto sameManager = [](const DRW_Section& a, const DRW_Section& b) {
        return a.handle == b.handle && a.parentHandle == b.parentHandle
            && a.m_kind == b.m_kind && a.m_isLive == b.m_isLive
            && a.m_sectionCount == b.m_sectionCount
            && a.m_sectionHandles == b.m_sectionHandles;
    };
    class SectionManagerExport final : public dx_iface {
    public:
        SectionManagerExport(dxfRW& codec, DRW_Section source)
            : output(codec), manager(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeObjects() override {
            written = output.writeSection(&manager, "SECTIONMANAGER");
        }
        bool finalizeDxfWrite() override { return written; }
        dxfRW& output;
        dx_data storage;
        DRW_Section manager;
        bool written = false;
    };
    class SectionManagerReadback final : public dx_iface {
    public:
        SectionManagerReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addSection(const DRW_Section& value) override {
            manager = value;
            found = true;
        }
        dx_data storage;
        DRW_Section manager;
        bool found = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path) {
        dxfRW reader(path.string().c_str());
        SectionManagerReadback probe;
        const DRW_Section expected = makeManager();
        return reader.read(&probe, true) && probe.found
            && probe.manager.handle == 0xEDC00u
            && probe.manager.parentHandle == 0xEDC01u
            && probe.manager.m_kind == DRW_Section::Manager
            && probe.manager.m_isLive == expected.m_isLive
            && probe.manager.m_sectionCount == expected.m_sectionCount
            && probe.manager.m_sectionHandles
                == std::vector<std::uint32_t>{0xEDC02u, 0xEDC03u, 0xEDC04u};
    };

    for (const bool binary : {false, true}) {
        {
            dxfRW codec(output.string().c_str());
            codec.setHandleRemap(remap);
            SectionManagerExport adapter(codec, makeManager());
            if (!codec.write(&adapter, DRW::AC1032, binary))
                return fail("warm-up write failed");
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
        }
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
            if (!prior.good())
                return fail("could not seed calibration destination");
        }
        long allocationCount = 0;
        std::string expectedBytes;
        {
            dxfRW codec(output.string().c_str());
            codec.setHandleRemap(remap);
            SectionManagerExport adapter(codec, makeManager());
            armAllocationFailure(1000000000L);
            const bool wrote = codec.write(&adapter, DRW::AC1032, binary);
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
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior.good())
                    return fail("could not seed prior destination");
            }
            dxfRW codec(output.string().c_str());
            codec.setHandleRemap(remap);
            SectionManagerExport adapter(codec, makeManager());
            const DRW_Section original(adapter.manager);
            armAllocationFailure(offset);
            const bool wrote = codec.write(&adapter, DRW::AC1032, binary);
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
                || !sameManager(adapter.manager, original)
                || !identitiesRolledBack || stageRemains) {
                std::cerr << "offset=" << offset << " wrote=" << wrote
                          << " injected=" << injected
                          << " destinationPreserved=" << (afterFailure == sentinel)
                          << " callerSame=" << sameManager(adapter.manager, original)
                          << " identitiesRolledBack=" << identitiesRolledBack
                          << " stageRemains=" << stageRemains << '\n';
                return fail("injected allocation failure changed caller or destination state");
            }
            const bool retried = codec.write(&adapter, DRW::AC1032, binary);
            std::string retryBytes;
            if (!retried || !sameManager(adapter.manager, original)
                || !readBytes(output, retryBytes) || retryBytes != expectedBytes
                || !readbackMatches(output) || hasStagedOutput(output))
                return fail("same-codec retry or typed readback failed");
        }
        std::cout << "SECTIONMANAGER " << (binary ? "Binary" : "ASCII")
                  << ": allocation offsets=" << allocationCount
                  << ", caller/destination rollback, retry/readback=PASS\n";
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    return true;
}

bool runSectionSettingsSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "SECTIONSETTINGS allocation transaction: " << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto output = directory / "section-settings-allocation-transaction.dxf";
    if (!clearStagedOutput(output))
        return fail("could not clear stale output staging files in test scratch");
    const std::string sentinel = "previous complete document\n";
    const std::map<std::uint32_t, std::uint32_t> remap = {
        {0xDD00u, 0xEDD00u}, {0xDD01u, 0xEDD01u},
        {0xDD02u, 0xEDD02u}, {0xDD03u, 0xEDD03u},
        {0xDD04u, 0xEDD04u}};
    const auto makeSettings = [] {
        DRW_Section value;
        value.handle = 0xDD00u;
        value.parentHandle = 0xDD01u;
        value.m_kind = DRW_Section::Settings;
        value.m_currentType = 1;
        value.m_typeCount = 1;
        DRW_SectionTypeSettings type;
        type.m_type = 2;
        type.m_generation = 3;
        type.m_numSources = 2;
        type.m_sourceHandles = {0xDD02u, 0xDD03u};
        type.m_destinationBlockHandle = 0xDD04u;
        type.m_destinationFile = "section-output.dwg";
        type.m_numGeometrySettings = 2;
        DRW_SectionGeometrySettings first;
        first.m_numGeometries = 4;
        first.m_hexIndex = 5;
        first.m_flags = 1;
        first.m_color = 42;
        first.m_layer = "A-WALL";
        first.m_lineType = "DASHED";
        first.m_lineTypeScale = 1.25;
        first.m_plotStyle = "Normal";
        first.m_lineWeight = 25;
        first.m_faceTransparency = 20;
        first.m_edgeTransparency = 30;
        first.m_hatchType = 1;
        first.m_hatchPattern = "ANSI31";
        first.m_hatchAngle = 0.25;
        first.m_hatchSpacing = 2.0;
        first.m_hatchScale = 0.75;
        DRW_SectionGeometrySettings second;
        second.m_numGeometries = 2;
        second.m_hexIndex = 9;
        second.m_flags = 2;
        second.m_color = 7;
        second.m_layer = "A-GLAZ";
        second.m_lineType = "CONTINUOUS";
        second.m_lineTypeScale = 0.5;
        second.m_plotStyle = "Hidden";
        second.m_lineWeight = 13;
        second.m_faceTransparency = 5;
        second.m_edgeTransparency = 10;
        second.m_hatchType = 2;
        second.m_hatchPattern = "ANSI32";
        second.m_hatchAngle = 0.5;
        second.m_hatchSpacing = 1.5;
        second.m_hatchScale = 1.25;
        type.m_geometry = {first, second};
        value.m_types.push_back(std::move(type));
        return value;
    };
    const auto sameSettings = [](const DRW_Section& a, const DRW_Section& b) {
        if (a.handle != b.handle || a.parentHandle != b.parentHandle
            || a.m_kind != b.m_kind || a.m_currentType != b.m_currentType
            || a.m_typeCount != b.m_typeCount || a.m_types.size() != b.m_types.size())
            return false;
        for (std::size_t i = 0; i < a.m_types.size(); ++i) {
            const DRW_SectionTypeSettings& x = a.m_types[i];
            const DRW_SectionTypeSettings& y = b.m_types[i];
            if (x.m_type != y.m_type || x.m_generation != y.m_generation
                || x.m_numSources != y.m_numSources
                || x.m_sourceHandles != y.m_sourceHandles
                || x.m_destinationBlockHandle != y.m_destinationBlockHandle
                || x.m_destinationFile != y.m_destinationFile
                || x.m_geometry.size() != y.m_geometry.size())
                return false;
            for (std::size_t j = 0; j < x.m_geometry.size(); ++j) {
                const DRW_SectionGeometrySettings& p = x.m_geometry[j];
                const DRW_SectionGeometrySettings& q = y.m_geometry[j];
                if (p.m_numGeometries != q.m_numGeometries
                    || p.m_hexIndex != q.m_hexIndex || p.m_flags != q.m_flags
                    || p.m_color != q.m_color || p.m_layer != q.m_layer
                    || p.m_lineType != q.m_lineType
                    || p.m_lineTypeScale != q.m_lineTypeScale
                    || p.m_plotStyle != q.m_plotStyle
                    || p.m_lineWeight != q.m_lineWeight
                    || p.m_faceTransparency != q.m_faceTransparency
                    || p.m_edgeTransparency != q.m_edgeTransparency
                    || p.m_hatchType != q.m_hatchType
                    || p.m_hatchPattern != q.m_hatchPattern
                    || p.m_hatchAngle != q.m_hatchAngle
                    || p.m_hatchSpacing != q.m_hatchSpacing
                    || p.m_hatchScale != q.m_hatchScale)
                    return false;
            }
        }
        return true;
    };
    class SectionSettingsExport final : public dx_iface {
    public:
        SectionSettingsExport(dxfRW& codec, DRW_Section source)
            : output(codec), settings(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
        }
        void writeObjects() override {
            written = output.writeSection(&settings, "SECTIONSETTINGS");
        }
        bool finalizeDxfWrite() override { return written; }
        dxfRW& output;
        dx_data storage;
        DRW_Section settings;
        bool written = false;
    };
    class SectionSettingsReadback final : public dx_iface {
    public:
        SectionSettingsReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addSection(const DRW_Section& value) override {
            settings = value;
            found = true;
        }
        dx_data storage;
        DRW_Section settings;
        bool found = false;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path) {
        dxfRW reader(path.string().c_str());
        SectionSettingsReadback probe;
        if (!reader.read(&probe, true) || !probe.found)
            return false;
        DRW_Section expected = makeSettings();
        expected.handle = 0xEDD00u;
        expected.parentHandle = 0xEDD01u;
        expected.m_types[0].m_sourceHandles = {0xEDD02u, 0xEDD03u};
        expected.m_types[0].m_destinationBlockHandle = 0xEDD04u;
        return sameSettings(probe.settings, expected);
    };

    for (const bool binary : {false, true}) {
        {
            dxfRW codec(output.string().c_str());
            codec.setHandleRemap(remap);
            SectionSettingsExport adapter(codec, makeSettings());
            if (!codec.write(&adapter, DRW::AC1032, binary))
                return fail("warm-up write failed");
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
        }
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
            if (!prior.good())
                return fail("could not seed calibration destination");
        }
        long allocationCount = 0;
        std::string expectedBytes;
        {
            dxfRW codec(output.string().c_str());
            codec.setHandleRemap(remap);
            SectionSettingsExport adapter(codec, makeSettings());
            armAllocationFailure(1000000000L);
            const bool wrote = codec.write(&adapter, DRW::AC1032, binary);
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
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior.good())
                    return fail("could not seed prior destination");
            }
            dxfRW codec(output.string().c_str());
            codec.setHandleRemap(remap);
            SectionSettingsExport adapter(codec, makeSettings());
            const DRW_Section original(adapter.settings);
            armAllocationFailure(offset);
            const bool wrote = codec.write(&adapter, DRW::AC1032, binary);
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
                || !sameSettings(adapter.settings, original)
                || !identitiesRolledBack || stageRemains) {
                std::cerr << "offset=" << offset << " wrote=" << wrote
                          << " injected=" << injected
                          << " destinationPreserved=" << (afterFailure == sentinel)
                          << " callerSame=" << sameSettings(adapter.settings, original)
                          << " identitiesRolledBack=" << identitiesRolledBack
                          << " stageRemains=" << stageRemains << '\n';
                return fail("injected allocation failure changed caller or destination state");
            }
            const bool retried = codec.write(&adapter, DRW::AC1032, binary);
            std::string retryBytes;
            if (!retried || !sameSettings(adapter.settings, original)
                || !readBytes(output, retryBytes) || retryBytes != expectedBytes
                || !readbackMatches(output) || hasStagedOutput(output))
                return fail("same-codec retry or typed readback failed");
        }
        std::cout << "SECTIONSETTINGS " << (binary ? "Binary" : "ASCII")
                  << ": allocation offsets=" << allocationCount
                  << ", caller/destination rollback, retry/readback=PASS\n";
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    return true;
}

template <typename Adapter>
bool blockRecordCallerMatches(
    const Adapter& adapter, const std::string& blockName,
    const std::vector<std::uint8_t>& preview,
    const std::vector<std::uint32_t>& insertHandles,
    const std::vector<DRW_Insert>& original) {
    if (adapter.blockName != blockName || adapter.overload > 3u
        || adapter.previewData != preview
        || adapter.sourceInsertHandles != insertHandles
        || adapter.xdata.size() != 2u
        || adapter.xdata[0] != &adapter.appId
        || adapter.xdata[1] != &adapter.xdataText
        || adapter.appId.code() != 1001
        || !adapter.appId.stringEquals("LOCAL_BLOCK_RECORD_APP")
        || adapter.xdataText.code() != 1000
        || !adapter.xdataText.stringEquals("block-record metadata")
        || adapter.block.handle != 0xA300u
        || adapter.block.name != blockName
        || adapter.block.basePoint.x != 3.0
        || adapter.block.basePoint.y != 4.0
        || adapter.block.basePoint.z != 5.0
        || adapter.block.description != "generated block envelope"
        || !adapter.block.hasDescription
        || !adapter.blockEnd.getIsEnd()
        || adapter.blockEnd.layer != "LOCAL_BLOCK_FOOTER_LAYER"
        || adapter.blockEnd.lineType != "DASHED"
        || adapter.blockEnd.color != 5 || adapter.blockEnd.visible
        || adapter.blockEnd.ltypeScale != 2.5
        || adapter.blockEnd.lWeight != DRW_LW_Conv::width09
        || adapter.blockEnd.transparency != static_cast<int>(0x03000040u)
        || adapter.inserts.size() != original.size())
        return false;
    for (std::size_t index = 0; index < original.size(); ++index) {
        const DRW_Insert& current = adapter.inserts[index];
        const DRW_Insert& before = original[index];
        if (current.handle != before.handle
            || current.parentHandle != before.parentHandle
            || current.name != before.name
            || current.basePoint.x != before.basePoint.x
            || current.basePoint.y != before.basePoint.y
            || current.basePoint.z != before.basePoint.z)
            return false;
    }
    return true;
}

bool runBlockRecordSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "BLOCK_RECORD allocation transaction: " << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto output = directory / "block-record-allocation-transaction.dxf";
    if (!clearStagedOutput(output))
        return fail("could not clear stale output staging files");
    const std::string sentinel = "previous complete document\n";
    const std::string blockName = "LOCAL_BLOCK_RECORD_PROFILE";
    const std::vector<std::uint8_t> preview = {
        0x89u, 0x50u, 0x4Eu, 0x47u, 0x0Du, 0x0Au, 0x1Au, 0x0Au,
        0x10u, 0x20u, 0x30u, 0x40u};
    const std::vector<std::uint32_t> insertHandles = {0xA100u, 0xA200u};
    class BlockRecordExport final : public dx_iface {
    public:
        BlockRecordExport(dxfRW& codec, const std::string& name,
                          const std::vector<std::uint8_t>& previewBytes,
                          const std::vector<std::uint32_t>& inserts,
                          unsigned writerOverload)
            : output(codec), blockName(name), previewData(previewBytes),
              sourceInsertHandles(inserts), overload(writerOverload),
              appId(1001, std::string("LOCAL_BLOCK_RECORD_APP")),
              xdataText(1000, std::string("block-record metadata")) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
            DRW_AppId appIdRecord;
            appIdRecord.name = "LOCAL_BLOCK_RECORD_APP";
            storage.appIds.push_back(appIdRecord);
            xdata = {&appId, &xdataText};
            for (std::size_t index = 0; index < inserts.size(); ++index) {
                DRW_Insert insert;
                insert.handle = inserts[index];
                insert.parentHandle = DRW::DxfModelSpaceBlockRecordHandle;
                insert.name = blockName;
                insert.basePoint = DRW_Coord{
                    12.0 + static_cast<double>(index) * 10.0,
                    34.0 + static_cast<double>(index) * 20.0, 0.0};
                this->inserts.push_back(std::move(insert));
            }
            block.handle = 0xA300u;
            block.name = blockName;
            block.color = 42;
            block.color24 = 0x123456;
            block.colorName = "BLOCK_COLOR";
            block.ltypeScale = 1.25;
            block.visible = false;
            block.shadow = DRW::ReceiveShadows;
            block.lWeight = DRW_LW_Conv::width09;
            block.transparency = static_cast<int>(0x03000040u);
            block.basePoint = DRW_Coord{3.0, 4.0, 5.0};
            block.description = "generated block envelope";
            block.hasDescription = true;
            blockEnd.setIsEnd(true);
            blockEnd.layer = "LOCAL_BLOCK_FOOTER_LAYER";
            blockEnd.lineType = "DASHED";
            blockEnd.color = 5;
            blockEnd.visible = false;
            blockEnd.ltypeScale = 2.5;
            blockEnd.lWeight = DRW_LW_Conv::width09;
            blockEnd.transparency = static_cast<int>(0x03000040u);
        }
        void writeBlockRecords() override {
            switch (overload) {
            case 0u:
                blockRecordWritten = output.writeBlockRecord(blockName, 4);
                break;
            case 1u:
                blockRecordWritten = output.writeBlockRecord(
                    blockName, 4, previewData);
                break;
            case 2u:
                blockRecordWritten = output.writeBlockRecord(
                    blockName, 4, previewData, sourceInsertHandles);
                break;
            case 3u:
                blockRecordWritten = output.writeBlockRecord(
                    blockName, 4, previewData, sourceInsertHandles, xdata);
                break;
            default:
                blockRecordWritten = false;
                break;
            }
            if (!blockRecordWritten && !allocationTracking)
                std::cerr << "BLOCK_RECORD writer overload " << overload
                          << " rejected staged record\n";
        }
        void writeEntities() override {
            insertWritten = true;
            for (DRW_Insert& insert : inserts)
                insertWritten = output.writeInsert(&insert) && insertWritten;
            if (!insertWritten && !allocationTracking)
                std::cerr << "BLOCK_RECORD profile INSERT write failed\n";
        }
        void writeBlocks() override {
            blockBeginWritten = output.writeBlock(&block);
            blockEndWritten = blockBeginWritten
                && output.writeBlockEnd(&blockEnd);
            if ((!blockBeginWritten || !blockEndWritten)
                && !allocationTracking)
                std::cerr << "BLOCK_RECORD profile BLOCK envelope write failed\n";
        }
        bool finalizeDxfWrite() override {
            return blockRecordWritten && insertWritten
                && blockBeginWritten && blockEndWritten;
        }
        dxfRW& output;
        dx_data storage;
        std::string blockName;
        std::vector<std::uint8_t> previewData;
        std::vector<std::uint32_t> sourceInsertHandles;
        unsigned overload = 0u;
        DRW_Variant appId;
        DRW_Variant xdataText;
        std::vector<DRW_Variant*> xdata;
        std::vector<DRW_Insert> inserts;
        DRW_Block block;
        DRW_Block blockEnd;
        bool blockRecordWritten = false;
        bool insertWritten = false;
        bool blockBeginWritten = false;
        bool blockEndWritten = false;
    };
    class BlockRecordReadback final : public dx_iface {
    public:
        struct Record {
            std::uint32_t handle = DRW::NoHandle;
            std::int32_t insUnits = 0;
            std::string name;
            std::vector<std::uint8_t> previewData;
            std::vector<std::uint32_t> insertHandles;
            std::vector<std::pair<int, std::string>> xdata;
        };
        explicit BlockRecordReadback(std::string target)
            : targetName(std::move(target)) {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addBlockRecord(const DRW_Block_Record& value) override {
            if (value.name != targetName)
                return;
            Record record;
            record.handle = value.handle;
            record.insUnits = value.insUnits;
            record.name = value.name;
            record.previewData = value.previewData;
            record.insertHandles = value.insertHandles;
            for (const DRW_Variant* item : value.extData) {
                if (item == nullptr)
                    continue;
                if (item->type() == DRW_Variant::STRING
                    && item->content.s != nullptr)
                    record.xdata.emplace_back(item->code(), item->c_str());
                else
                    record.xdata.emplace_back(item->code(), std::string());
            }
            records.push_back(std::move(record));
        }
        void addInsert(const DRW_Insert& value) override {
            inserts.push_back(value);
        }
        void addBlock(const DRW_Block& value) override {
            blocks.push_back(value);
        }
        void addBlockEnd(const DRW_Block& value) override {
            blockFooters.push_back(value);
        }
        void endBlock() override { ++blockEnds; }
        dx_data storage;
        std::string targetName;
        std::vector<Record> records;
        std::vector<DRW_Insert> inserts;
        std::vector<DRW_Block> blocks;
        std::vector<DRW_Block> blockFooters;
        unsigned blockEnds = 0u;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path,
                                     unsigned overload,
                                     DRW::Version version) {
        dxfRW reader(path.string().c_str());
        BlockRecordReadback probe(blockName);
        const bool read = reader.read(&probe, true);
        if (!read || probe.records.size() != 1u
            || probe.inserts.size() != insertHandles.size()) {
            std::cerr << "BLOCK_RECORD readback read=" << read
                      << " records=" << probe.records.size()
                      << " inserts=" << probe.inserts.size() << '\n';
            return false;
        }
        const auto block = std::find_if(probe.blocks.begin(), probe.blocks.end(),
            [&](const DRW_Block& value) {
                return value.name == blockName && !value.getIsEnd();
            });
        if (block == probe.blocks.end() || probe.blockEnds == 0u
            || block->handle == 0u || block->handle == DRW::NoHandle
            || block->basePoint.x != 3.0 || block->basePoint.y != 4.0
            || block->basePoint.z != 5.0
            || block->color != 42
            || block->color24 != (version > DRW::AC1015 ? 0x123456 : -1)
            || block->colorName != (version > DRW::AC1015 ? "BLOCK_COLOR" : "")
            || block->ltypeScale != 1.25 || block->visible
            || block->shadow != (version > DRW::AC1018
                ? DRW::ReceiveShadows : DRW::CastAndReceieveShadows)
            || block->lWeight != (version > DRW::AC1014
                ? DRW_LW_Conv::width09 : DRW_LW_Conv::widthByLayer)
            || block->transparency != (version > DRW::AC1015
                ? static_cast<int>(0x03000040u) : DRW::Opaque)
            || block->description != "generated block envelope"
            || !block->hasDescription)
            return false;
        const BlockRecordReadback::Record& record = probe.records.front();
        const auto footerIt = std::find_if(
            probe.blockFooters.begin(), probe.blockFooters.end(),
            [](const DRW_Block& value) {
                return value.layer == "LOCAL_BLOCK_FOOTER_LAYER";
            });
        if (footerIt == probe.blockFooters.end())
            return false;
        const DRW_Block& footer = *footerIt;
        const std::uint32_t expectedFooterOwner =
            version > DRW::AC1014 ? record.handle : DRW::NoHandle;
        if (!footer.getIsEnd() || footer.handle != record.handle + 2u
            || footer.handle == DRW::NoHandle
            || footer.parentHandle != expectedFooterOwner
            || footer.layer != "LOCAL_BLOCK_FOOTER_LAYER"
            || footer.lineType != "DASHED" || footer.color != 5
            || footer.visible || footer.ltypeScale != 2.5
            || footer.lWeight != (version > DRW::AC1014
                ? DRW_LW_Conv::width09 : DRW_LW_Conv::widthByLayer)
            || footer.transparency != (version > DRW::AC1015
                ? static_cast<int>(0x03000040u) : DRW::Opaque))
            return false;
        std::vector<std::uint32_t> emittedInsertHandles;
        emittedInsertHandles.reserve(probe.inserts.size());
        bool insertsMatch = true;
        for (std::size_t index = 0; index < probe.inserts.size(); ++index) {
            const DRW_Insert& inserted = probe.inserts[index];
            emittedInsertHandles.push_back(inserted.handle);
            insertsMatch = insertsMatch
                && inserted.handle != 0u && inserted.handle != DRW::NoHandle
                && inserted.name == blockName
                && inserted.basePoint.x == 12.0 + static_cast<double>(index) * 10.0
                && inserted.basePoint.y == 34.0 + static_cast<double>(index) * 20.0;
        }
        const bool matches = record.handle != 0u && record.handle != DRW::NoHandle
            && record.insUnits == (version > DRW::AC1018 ? 4 : 0)
            && record.name == blockName
            && record.previewData == (overload >= 1u
                ? preview : std::vector<std::uint8_t>{})
            && insertsMatch
            && record.insertHandles == (overload >= 2u
                ? emittedInsertHandles : std::vector<std::uint32_t>{})
            && record.xdata == (overload >= 3u
                ? std::vector<std::pair<int, std::string>>{
                    {1001, "LOCAL_BLOCK_RECORD_APP"},
                    {1000, "block-record metadata"}}
                : std::vector<std::pair<int, std::string>>{});
        if (!matches) {
            std::cerr << "BLOCK_RECORD mismatch handle=" << record.handle
                      << " insUnits=" << record.insUnits
                      << " name=" << record.name
                      << " preview=" << record.previewData.size()
                      << " refs=" << record.insertHandles.size();
            for (std::uint32_t handle : record.insertHandles)
                std::cerr << ' ' << handle;
            std::cerr << " xdata=" << record.xdata.size()
                      << " insert-count=" << probe.inserts.size();
            for (const DRW_Insert& inserted : probe.inserts)
                std::cerr << " [" << inserted.handle << ',' << inserted.name
                          << ',' << inserted.basePoint.x << ','
                          << inserted.basePoint.y << ']';
            std::cerr << '\n';
        }
        return matches;
    };
    const auto sameCaller = [&](const BlockRecordExport& adapter,
                                const std::vector<DRW_Insert>& original) {
        return blockRecordCallerMatches(
            adapter, blockName, preview, insertHandles, original);
    };
    const std::vector<std::pair<DRW::Version, const char *>> versions = {
        {DRW::AC1014, "AC1014"}, {DRW::AC1015, "AC1015"},
        {DRW::AC1018, "AC1018"}, {DRW::AC1021, "AC1021"},
        {DRW::AC1024, "AC1024"}, {DRW::AC1027, "AC1027"},
        {DRW::AC1032, "AC1032"}};
    for (unsigned overload = 0u; overload < 4u; ++overload) {
      for (const auto &target : versions) {
        // Ordered INSERT handle references were introduced after AC1014.
        if (target.first == DRW::AC1014 && overload >= 2u)
          continue;
        for (const bool binary : {false, true}) {
          {
            dxfRW codec(output.string().c_str());
            BlockRecordExport adapter(codec, blockName, preview, insertHandles,
                                      overload);
            if (!codec.write(&adapter, target.first, binary)) {
              const DRW_OperationDiagnostic diagnostic =
                  codec.getLastDiagnostic();
              std::cerr << "BLOCK_RECORD warmup callbacks="
                        << adapter.blockRecordWritten << ','
                        << adapter.insertWritten
                        << " diagnostic=" << diagnostic.code << ": "
                        << diagnostic.message << '\n';
              return fail("warm-up write failed");
            }
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
          }
          {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
            if (!prior.good())
              return fail("could not seed calibration destination");
          }
          long allocationCount = 0;
          std::string expectedBytes;
          {
            dxfRW codec(output.string().c_str());
            BlockRecordExport adapter(codec, blockName, preview, insertHandles,
                                      overload);
            armAllocationFailure(1000000000L);
            const bool wrote = codec.write(&adapter, target.first, binary);
            allocationCount = static_cast<long>(allocationAttempts);
            disarmAllocationFailure();
            if (!wrote || allocationFailed || allocationCount <= 0 ||
                !readBytes(output, expectedBytes))
              return fail("calibration write failed");
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
          }
          for (long offset = 0; offset < allocationCount; ++offset) {
            {
              std::ofstream prior(output, std::ios::binary | std::ios::trunc);
              prior << sentinel;
              if (!prior.good())
                return fail("could not seed prior destination");
            }
            dxfRW codec(output.string().c_str());
            BlockRecordExport adapter(codec, blockName, preview, insertHandles,
                                      overload);
            const std::vector<DRW_Insert> originalInserts = adapter.inserts;
            armAllocationFailure(offset);
            const bool wrote = codec.write(&adapter, target.first, binary);
            const bool injected = allocationFailed;
            disarmAllocationFailure();
            std::string afterFailure;
            const bool bytesRead = readBytes(output, afterFailure);
            const auto &context = *codec.getWritingContext();
            const bool identitiesRolledBack =
                context.sourceHandleToMintedMap.empty() &&
                context.sourceHandleToWrittenObjectMap.empty() &&
                context.writtenSourceEntityHandles.empty() &&
                context.ambiguousSourceHandles.empty();
            const bool stageRemains = hasStagedOutput(output);
            if (wrote || !injected || !bytesRead || afterFailure != sentinel ||
                !sameCaller(adapter, originalInserts) ||
                !identitiesRolledBack || stageRemains)
              return fail("injected failure changed caller/destination state");
            const bool retried = codec.write(&adapter, target.first, binary);
            std::string retryBytes;
            const bool retryRead = readBytes(output, retryBytes);
            const bool sameBytes = retryRead && retryBytes == expectedBytes;
            const bool readback =
                retryRead && readbackMatches(output, overload, target.first);
            const bool stageAfterRetry = hasStagedOutput(output);
            if (!retried || !retryRead || !sameBytes || !readback ||
                stageAfterRetry || !sameCaller(adapter, originalInserts)) {
              std::cerr << "BLOCK_RECORD retry=" << retried
                        << " read=" << retryRead << " sameBytes=" << sameBytes
                        << " readback=" << readback
                        << " stageRemains=" << stageAfterRetry << '\n';
              return fail("same-codec retry or typed readback failed");
            }
          }
          std::cout << "BLOCK_RECORD " << target.second << " overload "
                    << overload << ' ' << (binary ? "Binary" : "ASCII")
                    << ": allocation offsets=" << allocationCount
                    << ", caller/destination rollback, retry/readback=PASS\n";
          std::error_code ignored;
          std::filesystem::remove(output, ignored);
        }
      }
    }
    return true;
}

bool runBackgroundSweep(const std::filesystem::path& directory) {
    const auto fail = [](const char* message) {
        std::cerr << "BACKGROUND allocation transaction: " << message << '\n';
        return false;
    };
    if (!std::filesystem::create_directories(directory)
        && !std::filesystem::is_directory(directory))
        return fail("could not create scratch directory");
    const auto output = directory / "background-allocation-transaction.dxf";
    if (!clearStagedOutput(output))
        return fail("could not clear stale output staging files");
    const std::string sentinel = "previous complete document\n";
    const auto makeBackgrounds = [] {
        std::vector<DRW_Background> result;
        DRW_Background solid;
        solid.parentHandle = 0xCu;
        solid.m_kind = DRW_Background::Solid;
        solid.m_classVersion = 1;
        solid.m_solidColor = 0x010203;
        result.push_back(solid);

        DRW_Background gradient;
        gradient.parentHandle = 0xCu;
        gradient.m_kind = DRW_Background::Gradient;
        gradient.m_classVersion = 1;
        gradient.m_colorTop = 0x101112;
        gradient.m_colorMiddle = 0x202122;
        gradient.m_colorBottom = 0x303132;
        gradient.m_horizon = 0.1;
        gradient.m_height = 0.2;
        gradient.m_rotation = 0.3;
        result.push_back(gradient);

        DRW_Background ground;
        ground.parentHandle = 0xCu;
        ground.m_kind = DRW_Background::GroundPlane;
        ground.m_classVersion = 1;
        ground.m_colorSkyZenith = 0x404142;
        ground.m_colorSkyHorizon = 0x505152;
        ground.m_colorUndergroundHorizon = 0x606162;
        ground.m_colorUndergroundAzimuth = 0x707172;
        ground.m_colorNear = 0x808182;
        ground.m_colorFar = 0x909192;
        result.push_back(ground);

        DRW_Background image;
        image.parentHandle = 0xCu;
        image.handle = 0xE300u;
        image.m_kind = DRW_Background::Image;
        image.m_classVersion = 1;
        image.m_fileName = "LOCAL_BACKGROUND_IMAGE.png";
        image.m_fitToScreen = true;
        image.m_maintainAspect = true;
        image.m_useTiling = false;
        image.m_offset = DRW_Coord{1.0, 2.0, 0.0};
        image.m_scale = DRW_Coord{3.0, 4.0, 0.0};
        result.push_back(image);

        DRW_Background ibl;
        ibl.parentHandle = 0xCu;
        ibl.handle = 0xE400u;
        ibl.m_kind = DRW_Background::Ibl;
        ibl.m_classVersion = 1;
        ibl.m_iblName = "LOCAL_IBL";
        ibl.m_enabled = true;
        ibl.m_displayImage = true;
        ibl.m_rotation = 0.4;
        ibl.m_secondaryBackgroundHandle = image.handle;
        result.push_back(ibl);

        DRW_Background skylight;
        skylight.parentHandle = 0xCu;
        skylight.handle = 0xE500u;
        skylight.m_kind = DRW_Background::Skylight;
        skylight.m_classVersion = 1;
        skylight.m_sunHandle = 0xE600u;
        result.push_back(skylight);
        return result;
    };
    const auto samePayload = [](const DRW_Background& a,
                                const DRW_Background& b) {
        return a.parentHandle == b.parentHandle && a.m_kind == b.m_kind
            && a.m_classVersion == b.m_classVersion
            && a.m_solidColor == b.m_solidColor
            && a.m_colorTop == b.m_colorTop
            && a.m_colorMiddle == b.m_colorMiddle
            && a.m_colorBottom == b.m_colorBottom
            && a.m_horizon == b.m_horizon && a.m_height == b.m_height
            && a.m_rotation == b.m_rotation
            && a.m_colorSkyZenith == b.m_colorSkyZenith
            && a.m_colorSkyHorizon == b.m_colorSkyHorizon
            && a.m_colorUndergroundHorizon == b.m_colorUndergroundHorizon
            && a.m_colorUndergroundAzimuth == b.m_colorUndergroundAzimuth
            && a.m_colorNear == b.m_colorNear && a.m_colorFar == b.m_colorFar
            && a.m_fileName == b.m_fileName
            && a.m_fitToScreen == b.m_fitToScreen
            && a.m_maintainAspect == b.m_maintainAspect
            && a.m_useTiling == b.m_useTiling
            && a.m_offset.x == b.m_offset.x && a.m_offset.y == b.m_offset.y
            && a.m_scale.x == b.m_scale.x && a.m_scale.y == b.m_scale.y
            && a.m_iblName == b.m_iblName && a.m_enabled == b.m_enabled
            && a.m_displayImage == b.m_displayImage
            && a.m_secondaryBackgroundHandle == b.m_secondaryBackgroundHandle
            && a.m_sunHandle == b.m_sunHandle;
    };
    class BackgroundExport final : public dx_iface {
    public:
        BackgroundExport(dxfRW& codec, std::vector<DRW_Background> source)
            : output(codec), backgrounds(std::move(source)) {
            cData = &storage;
            currentBlock = storage.mBlock;
            dxfW = &output;
            output.setResolvedBackgroundHandles({0xE300u});
            output.setResolvedSunHandles({0xE600u});
            sun.handle = 0xE600u;
            sun.parentHandle = 0xCu;
            sun.m_classVersion = 1;
            sun.m_isOn = true;
            sun.m_color = 3u;
            sun.m_intensity = 0.85;
            sun.m_hasShadow = true;
            sun.m_julianDay = 2460600;
            sun.m_milliseconds = 43210000;
            sun.m_shadowType = 2u;
            sun.m_shadowMapSize = 512u;
            sun.m_shadowSoftness = 25u;
        }
        void writeObjects() override {
            written = output.writeSun(&sun);
            for (DRW_Background& value : backgrounds) {
                if (!written)
                    break;
                const char* name = recordName(value.m_kind);
                if (name == nullptr || !output.writeBackground(&value, name)) {
                    written = false;
                    break;
                }
            }
        }
        bool finalizeDxfWrite() override { return written; }
        static const char* recordName(DRW_Background::Kind kind) {
            switch (kind) {
            case DRW_Background::Solid: return "SOLIDBACKGROUND";
            case DRW_Background::Gradient: return "GRADIENTBACKGROUND";
            case DRW_Background::GroundPlane: return "GROUNDPLANEBACKGROUND";
            case DRW_Background::Image: return "IMAGEBACKGROUND";
            case DRW_Background::Ibl: return "IBLBACKGROUND";
            case DRW_Background::Skylight: return "SKYLIGHTBACKGROUND";
            }
            return nullptr;
        }
        dxfRW& output;
        dx_data storage;
        DRW_Sun sun;
        std::vector<DRW_Background> backgrounds;
        bool written = false;
    };
    class BackgroundReadback final : public dx_iface {
    public:
        BackgroundReadback() {
            cData = &storage;
            currentBlock = storage.mBlock;
        }
        void addBackground(const DRW_Background& value) override {
            backgrounds.push_back(value);
        }
        void addSun(const DRW_Sun& value) override { suns.push_back(value); }
        dx_data storage;
        std::vector<DRW_Background> backgrounds;
        std::vector<DRW_Sun> suns;
    };
    const auto readbackMatches = [&](const std::filesystem::path& path) {
        dxfRW reader(path.string().c_str());
        BackgroundReadback probe;
        const std::vector<DRW_Background> expected = makeBackgrounds();
        if (!reader.read(&probe, true)
            || probe.backgrounds.size() != expected.size()
            || probe.suns.size() != 1u)
            return false;
        for (std::size_t i = 0u; i < expected.size(); ++i) {
            if (!samePayload(probe.backgrounds[i], expected[i])
                || probe.backgrounds[i].handle == 0u
                || probe.backgrounds[i].handle == DRW::NoHandle)
                return false;
        }
        const DRW_Sun& actualSun = probe.suns.front();
        if (actualSun.parentHandle != 0xCu
            || actualSun.handle != 0xE600u
            || actualSun.m_classVersion != 1u || !actualSun.m_isOn
            || actualSun.m_color != 3u || actualSun.m_intensity != 0.85
            || !actualSun.m_hasShadow || actualSun.m_julianDay != 2460600
            || actualSun.m_milliseconds != 43210000
            || actualSun.m_shadowType != 2u
            || actualSun.m_shadowMapSize != 512u
            || actualSun.m_shadowSoftness != 25u)
            return false;
        if (probe.backgrounds[3].m_kind != DRW_Background::Image
            || probe.backgrounds[3].handle != 0xE300u
            || probe.backgrounds[4].m_kind != DRW_Background::Ibl
            || probe.backgrounds[4].m_secondaryBackgroundHandle
                != probe.backgrounds[3].handle
            || probe.backgrounds[5].m_kind != DRW_Background::Skylight
            || probe.backgrounds[5].m_sunHandle != actualSun.handle)
            return false;
        return true;
    };
    for (const bool binary : {false, true}) {
        {
            dxfRW codec(output.string().c_str());
            BackgroundExport adapter(codec, makeBackgrounds());
            if (!codec.write(&adapter, DRW::AC1032, binary))
                return fail("warm-up write failed");
            std::error_code ignored;
            std::filesystem::remove(output, ignored);
        }
        {
            std::ofstream prior(output, std::ios::binary | std::ios::trunc);
            prior << sentinel;
            if (!prior.good())
                return fail("could not seed calibration destination");
        }
        long allocationCount = 0;
        std::string expectedBytes;
        {
            dxfRW codec(output.string().c_str());
            BackgroundExport adapter(codec, makeBackgrounds());
            armAllocationFailure(1000000000L);
            const bool wrote = codec.write(&adapter, DRW::AC1032, binary);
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
                std::ofstream prior(output, std::ios::binary | std::ios::trunc);
                prior << sentinel;
                if (!prior.good())
                    return fail("could not seed prior destination");
            }
            dxfRW codec(output.string().c_str());
            BackgroundExport adapter(codec, makeBackgrounds());
            const DRW_Sun originalSun = adapter.sun;
            const std::vector<DRW_Background> original(adapter.backgrounds);
            armAllocationFailure(offset);
            const bool wrote = codec.write(&adapter, DRW::AC1032, binary);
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
            bool callerSame = adapter.backgrounds.size() == original.size();
            for (std::size_t i = 0u; callerSame && i < original.size(); ++i)
                callerSame = samePayload(adapter.backgrounds[i], original[i])
                    && adapter.backgrounds[i].handle == original[i].handle;
            callerSame = callerSame
                && adapter.sun.handle == originalSun.handle
                && adapter.sun.parentHandle == originalSun.parentHandle
                && adapter.sun.m_classVersion == originalSun.m_classVersion
                && adapter.sun.m_isOn == originalSun.m_isOn
                && adapter.sun.m_color == originalSun.m_color
                && adapter.sun.m_intensity == originalSun.m_intensity
                && adapter.sun.m_hasShadow == originalSun.m_hasShadow
                && adapter.sun.m_julianDay == originalSun.m_julianDay
                && adapter.sun.m_milliseconds == originalSun.m_milliseconds
                && adapter.sun.m_shadowType == originalSun.m_shadowType
                && adapter.sun.m_shadowMapSize == originalSun.m_shadowMapSize
                && adapter.sun.m_shadowSoftness == originalSun.m_shadowSoftness;
            if (wrote || !injected || !bytesRead || afterFailure != sentinel
                || !callerSame || !identitiesRolledBack || stageRemains)
                return fail("injected failure changed caller/destination state");
            const bool retried = codec.write(&adapter, DRW::AC1032, binary);
            std::string retryBytes;
            if (!retried || !readBytes(output, retryBytes)
                || retryBytes != expectedBytes || !readbackMatches(output)
                || hasStagedOutput(output))
                return fail("same-codec retry or typed readback failed");
        }
        std::cout << "BACKGROUND variants " << (binary ? "Binary" : "ASCII")
                  << ": allocation offsets=" << allocationCount
                  << ", caller/destination rollback, retry/readback=PASS\n";
        std::error_code ignored;
        std::filesystem::remove(output, ignored);
    }
    return true;
}
}
