#line 4228 "tests/wave1_tests.cpp"
namespace {
void testSectionManagerReferenceRemapping(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1032;
            writer.binFile = binary;
            writer.setHandleRemap({{0x600u, 0xA600u},
                                   {0x700u, 0xA700u},
                                   {0x800u, 0xB800u},
                                   {0x810u, 0xB810u}});
            if (useResolver) {
                writer.setReferenceResolver([](std::uint32_t source) {
                    if (source == 0x600u)
                        return 0xA600u;
                    if (source == 0x800u)
                        return 0xC800u;
                    if (source == 0x810u)
                        return 0xC810u;
                    return source;
                });
            }
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));

            DRW_Section manager;
            manager.handle = 0x700u;
            manager.parentHandle = 0x600u;
            manager.m_kind = DRW_Section::Manager;
            manager.m_sectionCount = 2;
            manager.m_sectionHandles = {0x800u, 0x810u};
            const bool written = writer.writeSection(&manager, "SECTIONMANAGER")
                && writer.writer->writeString(0, "WIRE_END");

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            std::string recordName;
            bool inManagerSubclass = false;
            bool ended = false;
            std::uint32_t managerIdentity = 0u;
            std::uint32_t managerOwner = 0u;
            std::int32_t sectionCount = -1;
            std::vector<std::uint32_t> sectionHandles;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    inManagerSubclass = false;
                    if (recordName == "WIRE_END") {
                        ended = true;
                        break;
                    }
                } else if (recordName == "SECTIONMANAGER" && code == 5) {
                    managerIdentity = reader->getHandleString();
                } else if (recordName == "SECTIONMANAGER"
                           && !inManagerSubclass && code == 330) {
                    managerOwner = reader->getHandleString();
                } else if (recordName == "SECTIONMANAGER" && code == 100) {
                    inManagerSubclass = reader->getString()
                        == "AcDbSectionManager";
                } else if (recordName == "SECTIONMANAGER"
                           && inManagerSubclass && code == 90) {
                    sectionCount = reader->getInt32();
                } else if (recordName == "SECTIONMANAGER"
                           && inManagerSubclass && code == 330) {
                    sectionHandles.push_back(reader->getHandleString());
                }
            }
            const std::vector<std::uint32_t> expected = useResolver
                ? std::vector<std::uint32_t>{0xC800u, 0xC810u}
                : std::vector<std::uint32_t>{0xB800u, 0xB810u};
            t.expect(written && ended && managerIdentity == 0xA700u
                         && managerOwner == 0xA600u && sectionCount == 2
                         && sectionHandles == expected,
                     useResolver
                         ? "SECTIONMANAGER section pointers use final resolver identities"
                         : "SECTIONMANAGER section pointers use source-handle remaps");
        }

        for (const std::uint32_t unresolved : {
                 0u, static_cast<std::uint32_t>(DRW::NoHandle)}) {
            std::ostringstream rejectedOutput;
            dxfRW rejectedWriter("");
            rejectedWriter.version = DRW::AC1032;
            rejectedWriter.binFile = binary;
            rejectedWriter.setReferenceResolver(
                [unresolved](std::uint32_t source) {
                    return source == 0x810u ? unresolved : source;
                });
            rejectedWriter.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&rejectedOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&rejectedOutput));
            rejectedWriter.writer->writeString(1, "PRESERVED_PREFIX");
            const std::string before = rejectedOutput.str();
            DRW_Section invalid;
            invalid.handle = 0x700u;
            invalid.m_kind = DRW_Section::Manager;
            invalid.m_sectionCount = 2;
            invalid.m_sectionHandles = {0x800u, 0x810u};
            t.expect(!rejectedWriter.writeSection(&invalid, "SECTIONMANAGER")
                         && rejectedOutput.str() == before,
                     "SECTIONMANAGER refuses unresolved list targets before publication");
        }

        std::ostringstream malformedOutput;
        dxfRW malformedWriter("");
        malformedWriter.version = DRW::AC1032;
        malformedWriter.binFile = binary;
        malformedWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&malformedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&malformedOutput));
        DRW_Section malformed;
        malformed.m_kind = DRW_Section::Manager;
        malformed.m_sectionCount = 1;
        malformed.m_sectionHandles = {0x800u, 0x810u};
        t.expect(!malformedWriter.writeSection(&malformed, "SECTIONMANAGER")
                     && malformedOutput.str().empty(),
                 "SECTIONMANAGER count mismatch refuses before publication");

        std::ostringstream retryOutput;
        dxfRW retryWriter("");
        retryWriter.version = DRW::AC1032;
        retryWriter.binFile = binary;
        retryWriter.setReferenceResolver([](std::uint32_t source) {
            return source == 0x810u ? 0xC810u
                : source == 0x800u ? 0xC800u : source;
        });
        retryWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        DRW_Section retry = malformed;
        retry.m_sectionCount = 2;
        const bool retried = retryWriter.writeSection(&retry, "SECTIONMANAGER");
        std::istringstream retryInput(retryOutput.str());
        std::unique_ptr<dxfReader> retryReader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&retryInput))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&retryInput));
        std::string retryRecordName;
        std::uint32_t retryIdentity = 0u;
        int retryCode = 0;
        while (retryReader->readRec(&retryCode)) {
            if (retryCode == 0)
                retryRecordName = retryReader->getString();
            else if (retryRecordName == "SECTIONMANAGER" && retryCode == 5)
                retryIdentity = retryReader->getHandleString();
        }
        t.expect(retried && retryIdentity != 0u
                     && retryIdentity != DRW::NoHandle,
                 "SECTIONMANAGER corrected fresh-writer retry succeeds");
    }
}

void testSectionSettingsReferenceRemapping(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW writer("");
            writer.version = DRW::AC1032;
            writer.binFile = binary;
            writer.setHandleRemap({{0x600u, 0xA600u},
                                   {0x800u, 0xB800u},
                                   {0x810u, 0xB810u},
                                   {0x820u, 0xB820u},
                                   {0x900u, 0xA900u}});
            if (useResolver) {
                writer.setReferenceResolver([](std::uint32_t source) {
                    if (source == 0x600u)
                        return 0xA600u;
                    if (source == 0x800u)
                        return 0xC800u;
                    if (source == 0x810u)
                        return 0xC810u;
                    if (source == 0x820u)
                        return 0xC820u;
                    return source;
                });
            }
            writer.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));

            DRW_Section settings;
            settings.handle = 0x900u;
            settings.parentHandle = 0x600u;
            settings.m_kind = DRW_Section::Settings;
            settings.m_currentType = 1;
            settings.m_typeCount = 1;
            DRW_SectionTypeSettings type;
            type.m_type = 2;
            type.m_generation = 3;
            type.m_numSources = 2;
            type.m_sourceHandles = {0x800u, 0x810u};
            type.m_destinationBlockHandle = 0x820u;
            type.m_destinationFile = "section-output.dwg";
            settings.m_types.push_back(type);
            const bool written = writer.writeSection(
                    &settings, "SECTIONSETTINGS")
                && writer.writer->writeString(0, "WIRE_END");

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            std::string recordName;
            bool inSectionType = false;
            bool ended = false;
            std::uint32_t settingsIdentity = 0u;
            std::uint32_t settingsOwner = 0u;
            std::int32_t sourceCount = -1;
            std::vector<std::uint32_t> sourceHandles;
            std::vector<std::uint32_t> destinationHandles;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    inSectionType = false;
                    if (recordName == "WIRE_END") {
                        ended = true;
                        break;
                    }
                } else if (recordName == "SECTIONSETTINGS" && code == 5) {
                    settingsIdentity = reader->getHandleString();
                } else if (recordName == "SECTIONSETTINGS"
                           && !inSectionType && code == 330) {
                    settingsOwner = reader->getHandleString();
                } else if (recordName == "SECTIONSETTINGS" && code == 1) {
                    inSectionType = reader->getString()
                        == "SectionTypeSettings";
                } else if (recordName == "SECTIONSETTINGS"
                           && inSectionType && code == 92) {
                    sourceCount = reader->getInt32();
                } else if (recordName == "SECTIONSETTINGS"
                           && inSectionType && code == 330) {
                    sourceHandles.push_back(reader->getHandleString());
                } else if (recordName == "SECTIONSETTINGS"
                           && inSectionType && code == 331) {
                    destinationHandles.push_back(reader->getHandleString());
                }
            }
            const std::vector<std::uint32_t> expectedSources = useResolver
                ? std::vector<std::uint32_t>{0xC800u, 0xC810u}
                : std::vector<std::uint32_t>{0xB800u, 0xB810u};
            const std::vector<std::uint32_t> expectedDestination = {
                useResolver ? 0xC820u : 0xB820u};
            t.expect(written && ended && settingsIdentity == 0xA900u
                         && settingsOwner == 0xA600u && sourceCount == 2
                         && sourceHandles == expectedSources
                         && destinationHandles == expectedDestination,
                     useResolver
                         ? "SECTIONSETTINGS source and destination links use resolver identities"
                         : "SECTIONSETTINGS source and destination links use source remaps");
        }

        for (const bool useResolver : {false, true}) {
            std::ostringstream flatOutput;
            dxfRW flatWriter("");
            flatWriter.version = DRW::AC1032;
            flatWriter.binFile = binary;
            flatWriter.setHandleRemap({{0x820u, 0xB820u}});
            if (useResolver) {
                flatWriter.setReferenceResolver([](std::uint32_t source) {
                    return source == 0x820u ? 0xC820u : source;
                });
            }
            flatWriter.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&flatOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&flatOutput));
            DRW_Section flatSettings;
            flatSettings.m_kind = DRW_Section::Settings;
            flatSettings.m_destinationBlockHandle = 0x820u;
            const bool flatWritten = flatWriter.writeSection(
                &flatSettings, "SECTIONSETTINGS");
            std::istringstream flatInput(flatOutput.str());
            std::unique_ptr<dxfReader> flatReader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&flatInput))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&flatInput));
            std::string flatRecordName;
            bool inSettingsSubclass = false;
            std::uint32_t flatDestinationHandle = 0u;
            int flatCode = 0;
            while (flatReader->readRec(&flatCode)) {
                if (flatCode == 0) {
                    flatRecordName = flatReader->getString();
                    inSettingsSubclass = false;
                } else if (flatRecordName == "SECTIONSETTINGS"
                           && flatCode == 100) {
                    inSettingsSubclass = flatReader->getString()
                        == "AcDbSectionSettings";
                } else if (flatRecordName == "SECTIONSETTINGS"
                           && inSettingsSubclass && flatCode == 331) {
                    flatDestinationHandle = flatReader->getHandleString();
                }
            }
            t.expect(flatWritten
                         && flatDestinationHandle
                             == (useResolver ? 0xC820u : 0xB820u),
                     useResolver
                         ? "legacy flat SECTIONSETTINGS destination uses resolver identity"
                         : "legacy flat SECTIONSETTINGS destination uses source remap");
        }

        for (const std::uint32_t unresolved : {
                 0u, static_cast<std::uint32_t>(DRW::NoHandle)}) {
            for (const bool failDestination : {false, true}) {
                std::ostringstream rejectedOutput;
                dxfRW rejectedWriter("");
                rejectedWriter.version = DRW::AC1032;
                rejectedWriter.binFile = binary;
                rejectedWriter.setReferenceResolver(
                    [unresolved, failDestination](std::uint32_t source) {
                        return source == (failDestination ? 0x820u : 0x810u)
                            ? unresolved : source;
                    });
                rejectedWriter.writer = binary
                    ? std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterBinary>(&rejectedOutput))
                    : std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterAscii>(&rejectedOutput));
                rejectedWriter.writer->writeString(1, "PRESERVED_PREFIX");
                const std::string before = rejectedOutput.str();
                DRW_Section invalid;
                invalid.m_kind = DRW_Section::Settings;
                invalid.m_currentType = 1;
                DRW_SectionTypeSettings invalidType;
                invalidType.m_sourceHandles = {0x800u, 0x810u};
                invalidType.m_destinationBlockHandle = 0x820u;
                invalid.m_types.push_back(invalidType);
                t.expect(!rejectedWriter.writeSection(
                             &invalid, "SECTIONSETTINGS")
                             && rejectedOutput.str() == before,
                         "SECTIONSETTINGS refuses unresolved source/destination links atomically");
            }
        }

        std::ostringstream oversizedOutput;
        dxfRW oversizedWriter("");
        oversizedWriter.version = DRW::AC1032;
        oversizedWriter.binFile = binary;
        oversizedWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&oversizedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&oversizedOutput));
        DRW_Section oversized;
        oversized.m_kind = DRW_Section::Settings;
        DRW_SectionTypeSettings oversizedType;
        oversizedType.m_sourceHandles.resize(
            static_cast<std::size_t>(DRW_Section::kMaxSectionSourceCount) + 1u,
            0x800u);
        oversized.m_types.push_back(std::move(oversizedType));
        t.expect(!oversizedWriter.writeSection(
                     &oversized, "SECTIONSETTINGS")
                     && oversizedOutput.str().empty(),
                 "SECTIONSETTINGS oversized source list refuses before publication");

        std::ostringstream retryOutput;
        dxfRW retryWriter("");
        retryWriter.version = DRW::AC1032;
        retryWriter.binFile = binary;
        retryWriter.setReferenceResolver([](std::uint32_t source) {
            return source == 0x810u ? 0xC810u
                : source == 0x820u ? 0xC820u : source;
        });
        retryWriter.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        DRW_Section retry;
        retry.m_kind = DRW_Section::Settings;
        retry.m_currentType = 1;
        DRW_SectionTypeSettings retryType;
        retryType.m_sourceHandles = {0x800u, 0x810u};
        retryType.m_destinationBlockHandle = 0x820u;
        retry.m_types.push_back(retryType);
        t.expect(retryWriter.writeSection(&retry, "SECTIONSETTINGS"),
                 "SECTIONSETTINGS corrected fresh-writer retry succeeds");
    }
}

void testLoftedSurfacePathReferenceDxfRefusal(TestContext& t) {
    for (const bool binary : {false, true}) {
        const auto expectRefusal = [&](DRW_LoftedSurface& unsupported,
                                       const char *message) {
            std::ostringstream rejectedOutput;
            dxfRW rejectedWriter("");
            rejectedWriter.version = DRW::AC1032;
            rejectedWriter.binFile = binary;
            rejectedWriter.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&rejectedOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&rejectedOutput));
            rejectedWriter.writer->writeString(1, "PRESERVED_PREFIX");
            const std::string before = rejectedOutput.str();
            t.expect(!rejectedWriter.writeSurface(&unsupported)
                         && rejectedOutput.str() == before,
                     message);
        };

        DRW_LoftedSurface pathReference;
        pathReference.handle = 0x501u;
        pathReference.pathCurveHandle = 0x1234u;
        expectRefusal(pathReference,
                      "LOFTEDSURFACE DWG path handle refuses DXF projection atomically");

        DRW_LoftedSurface crossSectionReferences;
        crossSectionReferences.handle = 0x502u;
        crossSectionReferences.crossSectionHandles = {0x1234u};
        expectRefusal(crossSectionReferences,
                      "LOFTEDSURFACE DWG cross-section handle refuses DXF projection atomically");

        DRW_LoftedSurface guideReferences;
        guideReferences.handle = 0x503u;
        guideReferences.guideCurveHandles = {0x2345u};
        expectRefusal(guideReferences,
                      "LOFTEDSURFACE DWG guide-curve handle refuses DXF projection atomically");

        DRW_LoftedSurface crossSectionCount;
        crossSectionCount.handle = 0x504u;
        crossSectionCount.numCrossSections = 1;
        expectRefusal(crossSectionCount,
                      "LOFTEDSURFACE DWG cross-section count without DXF projection refuses atomically");

        DRW_LoftedSurface guideCount;
        guideCount.handle = 0x505u;
        guideCount.numGuideCurves = 1;
        expectRefusal(guideCount,
                      "LOFTEDSURFACE DWG guide-curve count without DXF projection refuses atomically");

        std::ostringstream output;
        dxfRW writer("");
        writer.version = DRW::AC1032;
        writer.binFile = binary;
        writer.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        DRW_LoftedSurface supported;
        supported.handle = 0x500u;
        supported.dxfReferenceData.emplace_back(90, std::int32_t{2});
        supported.dxfReferenceData.emplace_back(
            310, std::vector<std::uint8_t>{0x12u, 0x34u});
        const bool written = writer.writeSurface(&supported)
            && writer.writer->writeString(0, "WIRE_END");
        bool ended = false;
        const auto tags = numericWireProjection(
            output.str(), binary, ended,
            DxfClassifierProfile::StandaloneSafe);
        t.expect(written && ended,
                 "LOFTEDSURFACE without path reference writes a framed DXF record");
        const auto code5Count = std::count_if(
            tags.begin(), tags.end(), [](const std::string& tag) {
                return tag.rfind("5:", 0) == 0;
            });
        t.expect(code5Count == 1
                     && std::find(tags.begin(), tags.end(), "5:1234") == tags.end(),
                 "LOFTEDSURFACE output contains only its entity-handle group 5");
        t.expect(std::find(tags.begin(), tags.end(), "90:2") != tags.end()
                     && std::find(tags.begin(), tags.end(), "310:1234")
                            != tags.end(),
                 "LOFTEDSURFACE preserves already-captured DXF reference tokens");
    }
}

void testDirectSurfaceSubtypeRuntimeAdmission(TestContext& t) {
    struct DerivedPlaneSurface final : DRW_PlaneSurface {};
    struct DerivedExtrudedSurface final : DRW_ExtrudedSurface {};
    struct DerivedRevolvedSurface final : DRW_RevolvedSurface {};
    struct DerivedSweptSurface final : DRW_SweptSurface {};
    struct DerivedLoftedSurface final : DRW_LoftedSurface {};
    struct DerivedNurbsSurface final : DRW_NurbsSurface {};
    struct SurfaceCase {
        DRW::ETYPE type;
        const char* recordName;
        const char* subtypeMarker;
        std::function<std::unique_ptr<DRW_Surface>()> makeExact;
        std::function<std::unique_ptr<DRW_Surface>()> makeDerived;
    };
    const std::array<SurfaceCase, 6> cases{{
        {DRW::PLANESURFACE, "PLANESURFACE", "AcDbSurface",
         [] { return std::make_unique<DRW_PlaneSurface>(); },
         [] { return std::make_unique<DerivedPlaneSurface>(); }},
        {DRW::EXTRUDEDSURFACE, "EXTRUDEDSURFACE", "AcDbExtrudedSurface",
         [] { return std::make_unique<DRW_ExtrudedSurface>(); },
         [] { return std::make_unique<DerivedExtrudedSurface>(); }},
        {DRW::REVOLVEDSURFACE, "REVOLVEDSURFACE", "AcDbRevolvedSurface",
         [] { return std::make_unique<DRW_RevolvedSurface>(); },
         [] { return std::make_unique<DerivedRevolvedSurface>(); }},
        {DRW::SWEPTSURFACE, "SWEPTSURFACE", "AcDbSweptSurface",
         [] { return std::make_unique<DRW_SweptSurface>(); },
         [] { return std::make_unique<DerivedSweptSurface>(); }},
        {DRW::LOFTEDSURFACE, "LOFTEDSURFACE", "AcDbLoftedSurface",
         [] { return std::make_unique<DRW_LoftedSurface>(); },
         [] { return std::make_unique<DerivedLoftedSurface>(); }},
        {DRW::NURBSURFACE, "NURBSURFACE", "AcDbNurbSurface",
         [] { return std::make_unique<DRW_NurbsSurface>(); },
         [] { return std::make_unique<DerivedNurbsSurface>(); }}}};

    for (std::size_t index = 0; index < cases.size(); ++index) {
        const SurfaceCase& surfaceCase = cases[index];
        for (const bool binary : {false, true}) {
            std::ostringstream rejectedOutput;
            dxfRW rejectedWriter("");
            rejectedWriter.version = DRW::AC1027;
            rejectedWriter.binFile = binary;
            rejectedWriter.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&rejectedOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&rejectedOutput));
            rejectedWriter.writer->writeString(1, "PRESERVED_PREFIX");
            const std::string before = rejectedOutput.str();
            auto derived = surfaceCase.makeDerived();
            derived->eType = surfaceCase.type;
            derived->handle = static_cast<std::uint32_t>(0xAB00u + index);
            const bool refused = !rejectedWriter.writeSurface(derived.get())
                && rejectedOutput.str() == before;
            t.expect(refused,
                     "direct SURFACE writer refuses each derived runtime subtype atomically");

            // A failed low-level dxfRW write is sticky. Retry with the exact
            // built-in runtime class on a fresh writer and inspect its wire
            // record in both encodings.
            std::ostringstream output;
            dxfRW retryWriter("");
            retryWriter.version = DRW::AC1027;
            retryWriter.binFile = binary;
            retryWriter.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            auto exact = surfaceCase.makeExact();
            exact->eType = surfaceCase.type;
            exact->handle = static_cast<std::uint32_t>(0xAB00u + index);
            const bool written = retryWriter.writeSurface(exact.get())
                && retryWriter.writer->writeString(0, "WIRE_END");
            bool ended = false;
            const auto tags = numericWireProjection(
                output.str(), binary, ended,
                DxfClassifierProfile::StandaloneSafe);
            const std::string expectedRecord =
                std::string("0:") + surfaceCase.recordName;
            // A standalone writer mints its first output handle at 0x30;
            // the record scope restores the caller's source handle on exit.
            const std::string expectedHandle = "5:30";
            const std::string expectedSubtype =
                std::string("100:") + surfaceCase.subtypeMarker;
            t.expect(written && ended && exact->handle != 0u
                         && std::find(tags.begin(), tags.end(), expectedRecord)
                                != tags.end()
                         && std::find(tags.begin(), tags.end(), expectedHandle)
                                != tags.end()
                         && std::find(tags.begin(), tags.end(), expectedSubtype)
                                != tags.end(),
                     binary
                         ? "Binary SURFACE exact-class retry writes its subtype record"
                         : "ASCII SURFACE exact-class retry writes its subtype record");
        }
    }
}

void testNavisworksDefinitionReferenceRemapping(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap({{0x401u, 0xA41u}});
            if (useResolver) {
                owner.setReferenceResolver([](std::uint32_t source) {
                    return source == 0x401u ? 0xB41u : source;
                });
            }
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_NavisworksModel model;
            model.definitionHandle = 0x401u;
            const bool wrote = owner.writeNavisworksModel(&model)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote,
                     "NAVISWORKSMODEL definition reference serializes");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::uint32_t definitionHandle = 0u;
            std::string recordName;
            bool inModelBody = false;
            bool ended = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    if (recordName == "WIRE_END") {
                        ended = true;
                        break;
                    }
                    inModelBody = false;
                } else if (code == 100) {
                    inModelBody =
                        reader->getString() == "AcDbNavisworksModel";
                } else if (inModelBody && code == 340) {
                    definitionHandle = reader->getHandleString();
                }
            }
            const std::uint32_t expected = useResolver ? 0xB41u : 0xA41u;
            t.expect(ended && recordName == "WIRE_END"
                         && definitionHandle == expected,
                     useResolver
                         ? "NAVISWORKSMODEL uses final resolver identity"
                         : "NAVISWORKSMODEL uses source-handle remap");
        }
    }
}

void testUnderlayDefinitionReferenceRemapping(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1027;
            owner.binFile = binary;
            owner.setHandleRemap({{0x501u, 0xA51u}});
            if (useResolver) {
                owner.setReferenceResolver([](std::uint32_t source) {
                    return source == 0x501u ? 0xB51u : source;
                });
            }
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_Underlay underlay;
            underlay.kind = DRW_Underlay::PDF;
            underlay.definitionHandle = 0x501u;
            const bool wrote = owner.writeUnderlay(&underlay)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "UNDERLAY definition reference serializes");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::uint32_t definitionHandle = 0u;
            std::string recordName;
            bool inUnderlayBody = false;
            bool ended = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    if (recordName == "WIRE_END") {
                        ended = true;
                        break;
                    }
                    inUnderlayBody = false;
                } else if (code == 100) {
                    inUnderlayBody =
                        reader->getString() == "AcDbUnderlayReference";
                } else if (inUnderlayBody && code == 340) {
                    definitionHandle = reader->getHandleString();
                }
            }
            const std::uint32_t expected = useResolver ? 0xB51u : 0xA51u;
            t.expect(ended && definitionHandle == expected,
                     useResolver
                         ? "UNDERLAY uses final resolver identity"
                         : "UNDERLAY uses source-handle remap");
        }
    }
}

void testWipeoutReferenceRemapping(TestContext& t) {
    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap({{0x601u, 0xA61u}, {0x602u, 0xA62u}});
            if (useResolver) {
                owner.setReferenceResolver([](std::uint32_t source) {
                    switch (source) {
                    case 0x601u: return std::uint32_t{0xB61u};
                    case 0x602u: return std::uint32_t{0xB62u};
                    default: return source;
                    }
                });
            }
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_Wipeout wipeout;
            wipeout.m_clipBoundaryType = 2;
            wipeout.clipPath = {{0.0, 0.0, 0.0}, {2.0, 0.0, 0.0},
                                {0.0, 2.0, 0.0}};
            wipeout.ref = 0x601u;
            wipeout.m_imageDefReactorHandle = 0x602u;
            const bool wrote = owner.writeWipeout(&wipeout)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "WIPEOUT raster references serialize");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::uint32_t definitionHandle = 0u;
            std::uint32_t reactorHandle = 0u;
            std::string recordName;
            bool inWipeoutBody = false;
            bool ended = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    if (recordName == "WIRE_END") {
                        ended = true;
                        break;
                    }
                    inWipeoutBody = false;
                } else if (code == 100) {
                    inWipeoutBody = reader->getString() == "AcDbWipeout";
                } else if (inWipeoutBody && code == 340) {
                    definitionHandle = reader->getHandleString();
                } else if (inWipeoutBody && code == 360) {
                    reactorHandle = reader->getHandleString();
                }
            }
            const std::uint32_t expectedDefinition = useResolver
                ? 0xB61u : 0xA61u;
            const std::uint32_t expectedReactor = useResolver
                ? 0xB62u : 0xA62u;
            t.expect(ended && definitionHandle == expectedDefinition
                         && reactorHandle == expectedReactor,
                     useResolver
                         ? "WIPEOUT uses final resolver identities"
                         : "WIPEOUT uses source-handle remaps");
        }
    }
}

void testSceneObjectReferenceRemapping(TestContext& t) {
    DRW_Class objectPtrClass;
    t.expect(dxfRW::dxfClassForRecordName("OBJECT_PTR", objectPtrClass)
                 && objectPtrClass.className == "CAseDLPNTableRecord"
                 && objectPtrClass.appName == "\"ASE-LPNTableRecord\""
                 && objectPtrClass.proxyFlag == 1
                 && objectPtrClass.entityFlag == 0,
             "OBJECT_PTR uses Autodesk class identity");
    constexpr std::size_t objectPtrRow = dwgTypedClassRowIndex("ObjectPtr");
    t.expect(std::string(kDwgTypedClassRows[objectPtrRow].className)
                     == "CAseDLPNTableRecord"
                 && std::string(kDwgTypedClassRows[objectPtrRow].recordName)
                     == "OBJECT_PTR"
                 && std::string(kDwgTypedClassRows[objectPtrRow].appName)
                     == "\"ASE-LPNTableRecord\"",
             "DWG OBJECT_PTR uses the same class identity");
    const std::map<std::uint32_t, std::uint32_t> sourceToRemapped = {
        {0x700u, 0xA00u}, {0x701u, 0xA01u}, {0x702u, 0xA02u},
        {0x703u, 0xA03u},
        {0x704u, 0xA04u}, {0x705u, 0xA05u}, {0x706u, 0xA06u},
        {0x707u, 0xA07u}, {0x708u, 0xA08u},
        {0x709u, 0xA09u}, {0x70Au, 0xA0Au},
        {0x70Bu, 0xA0Bu}, {0x70Cu, 0xA0Cu}};
    const auto resolverValue = [](std::uint32_t source) {
        switch (source) {
        case 0x701u: return std::uint32_t{0xB01u};
        case 0x702u: return std::uint32_t{0xB02u};
        case 0x703u: return std::uint32_t{0xB03u};
        case 0x704u: return std::uint32_t{0xB04u};
        case 0x705u: return std::uint32_t{0xB05u};
        case 0x706u: return std::uint32_t{0xB06u};
        case 0x707u: return std::uint32_t{0xB07u};
        case 0x708u: return std::uint32_t{0xB08u};
        default: return source;
        }
    };

    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            owner.setHandleRemap(sourceToRemapped);
            if (useResolver)
                owner.setReferenceResolver(resolverValue);
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&output));

            DRW_SunStudy sunStudy;
            sunStudy.handle = 0x700u;
            sunStudy.m_pageSetupWizardHandle = 0x701u;
            sunStudy.m_viewHandle = 0x702u;
            sunStudy.m_visualStyleHandle = 0x703u;
            sunStudy.m_textStyleHandle = 0x704u;
            DRW_SunStudy generatedSunStudy;
            DRW_MotionPath motionPath;
            motionPath.handle = 0x709u;
            motionPath.m_cameraPathHandle = 0x705u;
            motionPath.m_targetPathHandle = 0x706u;
            motionPath.m_viewTableHandle = 0x707u;
            DRW_CurvePath curvePath;
            curvePath.handle = 0x70Au;
            curvePath.m_entityHandle = 0x708u;
            DRW_PointPath pointPath;
            pointPath.handle = 0x70Bu;
            pointPath.m_point = DRW_Coord{1.0, 2.0, 3.0};
            DRW_ObjectPtr objectPtr;
            objectPtr.handle = 0x70Cu;
            objectPtr.parentHandle = 0x700u;
            objectPtr.reactorHandles = {0x701u};

            const bool wrote = owner.writeSunStudy(&sunStudy)
                && owner.writeSunStudy(&generatedSunStudy)
                && owner.writeMotionPath(&motionPath)
                && owner.writeCurvePath(&curvePath)
                && owner.writePointPath(&pointPath)
                && owner.writeObjectPtr(&objectPtr)
                && owner.writer->writeString(0, "WIRE_END");
            t.expect(wrote, "scene-object references serialize");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                    std::make_unique<dxfReaderAscii>(&input));
            std::map<std::string, std::vector<std::pair<int, std::uint32_t>>>
                observed;
            std::vector<std::uint32_t> sunStudyIdentities;
            std::uint32_t motionPathIdentity = 0u;
            std::uint32_t curvePathIdentity = 0u;
            std::uint32_t pointPathIdentity = 0u;
            std::uint32_t objectPtrIdentity = 0u;
            std::vector<int> objectPtrCodes;
            std::vector<std::uint32_t> objectPtrReferences;
            std::string recordName;
            bool ended = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    if (recordName == "WIRE_END") {
                        ended = true;
                        break;
                    }
                } else if (recordName == "SUNSTUDY" && code == 5) {
                    sunStudyIdentities.push_back(reader->getHandleString());
                } else if (recordName == "MOTIONPATH" && code == 5) {
                    motionPathIdentity = reader->getHandleString();
                } else if (recordName == "ACDBCURVEPATH" && code == 5) {
                    curvePathIdentity = reader->getHandleString();
                } else if (recordName == "ACDBPOINTPATH" && code == 5) {
                    pointPathIdentity = reader->getHandleString();
                } else if (recordName == "OBJECT_PTR") {
                    objectPtrCodes.push_back(code);
                    if (code == 5)
                        objectPtrIdentity = reader->getHandleString();
                    else if (code == 330)
                        objectPtrReferences.push_back(reader->getHandleString());
                } else if ((recordName == "SUNSTUDY"
                            && code >= 340 && code <= 343)
                           || (recordName == "MOTIONPATH" && code == 340)
                           || (recordName == "ACDBCURVEPATH" && code == 340)) {
                    observed[recordName].emplace_back(
                        code, reader->getHandleString());
                }
            }

            const auto expected = [&useResolver, &sourceToRemapped,
                                   &resolverValue](std::uint32_t source) {
                if (useResolver)
                    return resolverValue(source);
                const auto found = sourceToRemapped.find(source);
                return found == sourceToRemapped.end() ? source : found->second;
            };
            const std::vector<std::pair<int, std::uint32_t>> sunStudyExpected = {
                {340, expected(0x701u)}, {341, expected(0x702u)},
                {342, expected(0x703u)}, {343, expected(0x704u)}};
            const std::vector<std::pair<int, std::uint32_t>> motionPathExpected = {
                {340, expected(0x705u)}, {340, expected(0x706u)},
                {340, expected(0x707u)}};
            const std::vector<std::pair<int, std::uint32_t>> curvePathExpected = {
                {340, expected(0x708u)}};
            t.expect(ended && sunStudyIdentities.size() == 2u
                         && sunStudyIdentities[0] == 0xA00u
                         && sunStudyIdentities[1] != 0u
                         && motionPathIdentity == 0xA09u
                         && curvePathIdentity == 0xA0Au
                         && pointPathIdentity == 0xA0Bu
                         && objectPtrIdentity == 0xA0Cu
                         && objectPtrCodes == std::vector<int>({5, 102, 330, 102, 330})
                         && objectPtrReferences == std::vector<std::uint32_t>(
                             {expected(0x701u), expected(0x700u)})
                         && observed["SUNSTUDY"] == sunStudyExpected
                         && observed["MOTIONPATH"] == motionPathExpected
                         && observed["ACDBCURVEPATH"] == curvePathExpected,
                     useResolver
                         ? "scene objects emit final resolver identities"
                         : "scene objects emit source-handle remaps");
        }
    }

    for (const bool binary : {false, true}) {
        for (const std::uint32_t unresolved : {
                 0x701u, 0x702u, 0x703u, 0x704u,
                 0x705u, 0x706u, 0x707u, 0x708u}) {
            std::ostringstream failedOutput;
            dxfRW failedOwner("");
            failedOwner.version = DRW::AC1032;
            failedOwner.binFile = binary;
            failedOwner.setHandleRemap(sourceToRemapped);
            failedOwner.setReferenceResolver(
                [unresolved](std::uint32_t source) {
                    return source == unresolved ? 0u : source;
                });
            failedOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&failedOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&failedOutput));
            bool failedAsExpected = false;
            if (unresolved <= 0x704u) {
                DRW_SunStudy sunStudy;
                sunStudy.handle = 0x700u;
                sunStudy.m_pageSetupWizardHandle = 0x701u;
                sunStudy.m_viewHandle = 0x702u;
                sunStudy.m_visualStyleHandle = 0x703u;
                sunStudy.m_textStyleHandle = 0x704u;
                failedAsExpected = !failedOwner.writeSunStudy(&sunStudy);
            } else if (unresolved <= 0x707u) {
                DRW_MotionPath motionPath;
                motionPath.m_cameraPathHandle = 0x705u;
                motionPath.handle = 0x709u;
                motionPath.m_targetPathHandle = 0x706u;
                motionPath.m_viewTableHandle = 0x707u;
                failedAsExpected = !failedOwner.writeMotionPath(&motionPath);
            } else {
                DRW_CurvePath curvePath;
                curvePath.handle = 0x70Au;
                curvePath.m_entityHandle = 0x708u;
                failedAsExpected = !failedOwner.writeCurvePath(&curvePath);
            }
            t.expect(failedAsExpected && failedOutput.str().empty(),
                     "unresolved scene-object reference preserves destination");

            std::ostringstream retryOutput;
            dxfRW retryOwner("");
            retryOwner.version = DRW::AC1032;
            retryOwner.binFile = binary;
            retryOwner.setHandleRemap(sourceToRemapped);
            retryOwner.setReferenceResolver(resolverValue);
            retryOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterBinary>(&retryOutput))
                : std::unique_ptr<dxfWriter>(
                    std::make_unique<dxfWriterAscii>(&retryOutput));
            bool retrySucceeded = false;
            if (unresolved <= 0x704u) {
                DRW_SunStudy sunStudy;
                sunStudy.handle = 0x700u;
                sunStudy.m_pageSetupWizardHandle = 0x701u;
                sunStudy.m_viewHandle = 0x702u;
                sunStudy.m_visualStyleHandle = 0x703u;
                sunStudy.m_textStyleHandle = 0x704u;
                retrySucceeded = retryOwner.writeSunStudy(&sunStudy);
            } else if (unresolved <= 0x707u) {
                DRW_MotionPath motionPath;
                motionPath.handle = 0x709u;
                motionPath.m_cameraPathHandle = 0x705u;
                motionPath.m_targetPathHandle = 0x706u;
                motionPath.m_viewTableHandle = 0x707u;
                retrySucceeded = retryOwner.writeMotionPath(&motionPath);
            } else {
                DRW_CurvePath curvePath;
                curvePath.handle = 0x70Au;
                curvePath.m_entityHandle = 0x708u;
                retrySucceeded = retryOwner.writeCurvePath(&curvePath);
            }
            t.expect(retrySucceeded,
                     "scene object accepts corrected fresh-writer retry");
        }
    }

    for (const bool binary : {false, true}) {
        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1032;
        failedOwner.binFile = binary;
        failedOwner.setHandleRemap(sourceToRemapped);
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&failedOutput));
        failedOwner.writer->writeString(0, "PRESERVE");
        const std::string beforeFailedRecord = failedOutput.str();
        DRW_SunStudy malformed;
        malformed.handle = 0x700u;
        malformed.m_pageSetupWizardHandle = 0x701u;
        malformed.m_viewHandle = 0x702u;
        malformed.m_visualStyleHandle = 0x703u;
        malformed.m_textStyleHandle = 0x704u;
        malformed.extData.push_back(new DRW_Variant(
            1009, std::string("unsupported-xdata-code")));
        const bool malformedRejected = !failedOwner.writeSunStudy(&malformed);
        t.expect(malformedRejected
                     && failedOutput.str() == beforeFailedRecord
                     && failedOwner.m_writingContext
                            .sourceHandleToWrittenObjectMap.count(0x700u) == 0u,
                 "late SUNSTUDY XDATA failure rolls back bytes and identity binding");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap(sourceToRemapped);
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        DRW_SunStudy corrected;
        corrected.handle = 0x700u;
        corrected.m_pageSetupWizardHandle = 0x701u;
        corrected.m_viewHandle = 0x702u;
        corrected.m_visualStyleHandle = 0x703u;
        corrected.m_textStyleHandle = 0x704u;
        const bool correctedWrite = retryOwner.writeSunStudy(&corrected);
        std::uint32_t emittedIdentity = 0u;
        if (correctedWrite) {
            std::istringstream input(retryOutput.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            std::string recordName;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0)
                    recordName = reader->getString();
                else if (recordName == "SUNSTUDY" && code == 5)
                    emittedIdentity = reader->getHandleString();
            }
        }
        const auto identityBinding = retryOwner.m_writingContext
            .sourceHandleToWrittenObjectMap.find(0x700u);
        t.expect(correctedWrite && emittedIdentity == 0xA00u
                     && identityBinding
                            != retryOwner.m_writingContext
                                   .sourceHandleToWrittenObjectMap.end()
                     && identityBinding->second == 0xA00u,
                 "corrected SUNSTUDY retry emits and binds its remapped identity");
    }

    const auto verifyPathCarrierRollback = [&t](
            bool binary, const char* recordName, std::uint32_t sourceHandle,
            std::uint32_t emittedHandle, auto makeEntry, auto writeEntry) {
        using Entry = decltype(makeEntry(false));
        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1032;
        failedOwner.binFile = binary;
        failedOwner.setHandleRemap({{sourceHandle, emittedHandle}});
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&failedOutput));
        failedOwner.writer->writeString(0, "PRESERVE");
        const std::string beforeFailedRecord = failedOutput.str();
        Entry malformed = makeEntry(true);
        const bool rejected = !writeEntry(failedOwner, malformed);
        const std::string lateFailureLabel = std::string("late ") + recordName
            + " XDATA failure rolls back bytes and identity binding";
        t.expect(rejected && failedOutput.str() == beforeFailedRecord
                     && failedOwner.m_writingContext
                            .sourceHandleToWrittenObjectMap.count(sourceHandle)
                            == 0u,
                 lateFailureLabel.c_str());

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap({{sourceHandle, emittedHandle}});
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        Entry corrected = makeEntry(false);
        const bool wrote = writeEntry(retryOwner, corrected);
        std::uint32_t actualIdentity = 0u;
        if (wrote) {
            std::istringstream input(retryOutput.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            std::string activeRecord;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0)
                    activeRecord = reader->getString();
                else if (activeRecord == recordName && code == 5)
                    actualIdentity = reader->getHandleString();
            }
        }
        const auto binding = retryOwner.m_writingContext
            .sourceHandleToWrittenObjectMap.find(sourceHandle);
        const std::string retryLabel = std::string("corrected ") + recordName
            + " retry emits and binds its remapped identity";
        t.expect(wrote && actualIdentity == emittedHandle
                     && binding != retryOwner.m_writingContext
                                        .sourceHandleToWrittenObjectMap.end()
                     && binding->second == emittedHandle,
                 retryLabel.c_str());
    };

    for (const bool binary : {false, true}) {
        verifyPathCarrierRollback(
            binary, "ACDBPOINTPATH", 0x70Bu, 0xA0Bu,
            [](bool invalid) {
                DRW_PointPath entry;
                entry.handle = 0x70Bu;
                entry.parentHandle = 0xCu;
                entry.m_point = DRW_Coord{1.0, 2.0, 3.0};
                if (invalid)
                    entry.extData.push_back(new DRW_Variant(
                        1009, std::string("unsupported-xdata-code")));
                return entry;
            },
            [](dxfRW& owner, DRW_PointPath& entry) {
                return owner.writePointPath(&entry);
            });
        verifyPathCarrierRollback(
            binary, "OBJECT_PTR", 0x70Cu, 0xA0Cu,
            [](bool invalid) {
                DRW_ObjectPtr entry;
                entry.handle = 0x70Cu;
                entry.parentHandle = 0xCu;
                if (invalid)
                    entry.extData.push_back(new DRW_Variant(
                        1009, std::string("unsupported-xdata-code")));
                return entry;
            },
            [](dxfRW& owner, DRW_ObjectPtr& entry) {
                return owner.writeObjectPtr(&entry);
            });
    }
}

void testSunStudyDxfHourCount(TestContext& t) {
    class SunStudyCodecProbe : public DRW_SunStudy {
    public:
        using DRW_SunStudy::encodeDwg;
    };
    // ODA 20.1 places the common owner/reactor/extension handles before
    // object-specific handles. Inspect the encoded stream independently of
    // the SUNSTUDY parser so matching encoder/parser mistakes cannot pass.
    for (const DRW::Version version : {DRW::AC1015, DRW::AC1018, DRW::AC1021,
                                       DRW::AC1024, DRW::AC1027, DRW::AC1032}) {
        SunStudyCodecProbe source;
        source.parentHandle = 0x201u;
        source.reactorHandles = {0x202u};
        source.xDictHandle = 0x203u;
        source.setDwgCommonObjectState(1, 0, false);
        source.m_pageSetupWizardHandle = 0x204u;
        source.m_viewHandle = 0x205u;
        source.m_visualStyleHandle = 0x206u;
        source.m_textStyleHandle = 0x207u;
        dwgBufferW body, strings, handles;
        const bool encoded = source.encodeDwg(version, &body, &strings, &handles);
        auto bytes = handles.data();
        dwgBuffer cursor(bytes.data(), bytes.size());
        bool expected = encoded;
        const std::array<std::pair<std::uint8_t, std::uint32_t>, 7> fields{{
            {DRW::DwgSoftPointer, 0x201u}, {DRW::DwgSoftPointer, 0x202u},
            {DRW::DwgHardOwnership, 0x203u}, {DRW::DwgHardPointer, 0x204u},
            {DRW::DwgHardPointer, 0x205u}, {DRW::DwgHardPointer, 0x206u},
            {DRW::DwgHardPointer, 0x207u}}};
        for (const auto& field : fields) {
            const auto handle = cursor.getHandle();
            expected = expected && cursor.isGood() && handle.code == field.first
                && handle.ref == field.second;
        }
        t.expect(expected && cursor.getPosition() == bytes.size(),
                 "SUNSTUDY DWG common handles precede class-specific handles");
    }
    for (const bool binary : {false, true}) {
        std::ostringstream output;
        if (binary)
            output << "AutoCAD Binary DXF\r\n" << static_cast<char>(26)
                   << '\0';
        dxfRW owner("");
        owner.version = DRW::AC1021;
        owner.binFile = binary;
        owner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        owner.writer->setVersion("AC1021", true);
        const bool opened = owner.writer->writeString(0, "SECTION")
            && owner.writer->writeString(2, "HEADER")
            && owner.writer->writeString(9, "$ACADVER")
            && owner.writer->writeString(1, "AC1021")
            && owner.writer->writeString(0, "ENDSEC")
            && owner.writer->writeString(0, "SECTION")
            && owner.writer->writeString(2, "OBJECTS");

        DRW_SunStudy study;
        study.handle = 0x100u;
        study.parentHandle = 0x200u;
        study.m_classVersion = 1;
        study.m_setupName = "SUMMER_SOLSTICE";
        study.m_description = "Two dates, three hours";
        study.m_outputType = 0;
        study.m_useSubset = true;
        study.m_sheetSetName = "SOLAR_SET";
        study.m_sheetSubsetName = "NORTH";
        study.m_selectDatesFromCalendar = true;
        study.m_dates = {{2450000, 12345000}, {2450001, 86399000}};
        study.m_selectRangeOfDates = true;
        study.m_startTime = 100;
        study.m_endTime = 900;
        study.m_interval = 60;
        study.m_hours = {true, false, true};
        study.m_shadePlotType = 1;
        study.m_viewportCount = 2;
        study.m_rowCount = 1;
        study.m_columnCount = 2;
        study.m_spacing = 0.5;
        study.m_lockViewports = true;
        study.m_labelViewports = true;

        const bool wrote = opened && owner.writeSunStudy(&study)
            && owner.writer->writeString(0, "ENDSEC")
            && owner.writer->writeString(0, "EOF");
        t.expect(wrote, "SUNSTUDY documented field profile writes");
        if (!wrote)
            continue;

        std::istringstream wireInput(output.str());
        if (binary)
            wireInput.seekg(22, std::ios::beg);
        std::unique_ptr<dxfReader> wireReader = binary
            ? std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderBinary>(&wireInput))
            : std::unique_ptr<dxfReader>(
                  std::make_unique<dxfReaderAscii>(&wireInput));
        std::string recordName;
        std::vector<std::int32_t> dateCounts;
        std::vector<std::int32_t> dateValues;
        std::vector<std::int32_t> hourCounts;
        std::vector<std::int32_t> hourFlags;
        int code = 0;
        while (wireReader->readRec(&code)) {
            if (code == 0) {
                recordName = wireReader->getString();
                continue;
            }
            if (recordName != "SUNSTUDY")
                continue;
            if (code == 90)
                dateValues.push_back(wireReader->getInt32());
            else if (code == 91)
                dateCounts.push_back(wireReader->getInt32());
            else if (code == 73)
                hourCounts.push_back(wireReader->getInt32());
            else if (code == 290)
                hourFlags.push_back(wireReader->getInt32());
        }
        t.expect(dateCounts == std::vector<std::int32_t>{2}
                     && dateValues == std::vector<std::int32_t>{
                         1, 2450000, 12345, 2450001, 86399}
                     && hourCounts == std::vector<std::int32_t>{3}
                     && hourFlags == std::vector<std::int32_t>{1, 1, 0, 1},
                 "SUNSTUDY emits date seconds and the documented group 73 count");

        ProfileProbeInterface probe;
        bool readback = false;
        if (binary) {
            const auto path = std::filesystem::temp_directory_path()
                / ("libdxfrw-sunstudy-hour-count-"
                   + std::to_string(std::chrono::steady_clock::now()
                       .time_since_epoch().count())
                   + ".dxf");
            struct TempFile final {
                std::filesystem::path path;
                ~TempFile() {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            } cleanup {path};
            {
                std::ofstream file(path, std::ios::binary);
                const std::string bytes = output.str();
                file.write(bytes.data(),
                           static_cast<std::streamsize>(bytes.size()));
                readback = file.good();
            }
            if (readback) {
                const std::string pathString = path.string();
                dxfRW reader(pathString.c_str());
                readback = reader.read(&probe, true);
            }
        } else {
            std::string ascii = output.str();
            dxfRW reader("generated-sunstudy-hour-count-readback");
            readback = reader.readAscii(&probe, true, ascii);
        }
        t.expect(readback && probe.storage.sunStudies.size() == 1u,
                 "SUNSTUDY generated document typed readback succeeds");
        if (probe.storage.sunStudies.size() == 1u) {
            const DRW_SunStudy& parsed = probe.storage.sunStudies.front();
            const bool datesMatch = parsed.m_dates.size() == study.m_dates.size()
                && parsed.m_dates[0].m_julianDay
                    == study.m_dates[0].m_julianDay
                && parsed.m_dates[0].m_milliseconds
                    == study.m_dates[0].m_milliseconds
                && parsed.m_dates[1].m_julianDay
                    == study.m_dates[1].m_julianDay
                && parsed.m_dates[1].m_milliseconds
                    == study.m_dates[1].m_milliseconds;
            t.expect(datesMatch && parsed.m_hours == study.m_hours
                         && parsed.hasCompleteDxfArrays(),
                     "SUNSTUDY parser restores date and hour arrays");
        }

        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1021;
        failedOwner.binFile = binary;
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&failedOutput));
        DRW_SunStudy invalid = study;
        invalid.handle = 0x300u;
        invalid.m_dates[0].m_milliseconds = 1;
        const bool refusedSubsecond = !failedOwner.writeSunStudy(&invalid);
        const bool preserved = failedOutput.str().empty();

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1021;
        retryOwner.binFile = binary;
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        invalid.m_dates[0].m_milliseconds = 1000;
        const bool retried = retryOwner.writeSunStudy(&invalid);
        t.expect(refusedSubsecond && preserved && retried,
                 "SUNSTUDY refuses lossy subsecond output and retries corrected data");

        // Counted lists are independently truncated without making the
        // enclosing DXF malformed. Missing counts remain a tolerated default.
        for (int profile = 0; profile != 6; ++profile) {
            std::ostringstream source;
            if (binary)
                source << "AutoCAD Binary DXF\r\n" << static_cast<char>(26)
                       << '\0';
            std::unique_ptr<dxfWriter> sourceWriter = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&source))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&source));
            sourceWriter->setVersion("AC1021", true);
            sourceWriter->writeString(0, "SECTION");
            sourceWriter->writeString(2, "HEADER");
            sourceWriter->writeString(9, "$ACADVER");
            sourceWriter->writeString(1, "AC1021");
            sourceWriter->writeString(0, "ENDSEC");
            sourceWriter->writeString(0, "SECTION");
            sourceWriter->writeString(2, "OBJECTS");
            sourceWriter->writeString(0, "SUNSTUDY");
            sourceWriter->writeString(5, "100");
            sourceWriter->writeString(100, "AcDbSunStudy");
            sourceWriter->writeInt32(90, 1);
            if (profile != 0) {
                sourceWriter->writeInt32(91, profile == 1 ? 0
                                                : profile == 2 ? 2 : 1);
                if (profile >= 2) {
                    sourceWriter->writeInt32(90, 2450000);
                    if (profile != 3)
                        sourceWriter->writeInt32(90, 100);
                }
                sourceWriter->writeInt16(73, profile == 4 ? 2
                                               : profile == 5 ? 1 : 0);
                if (profile == 4 || profile == 5)
                    sourceWriter->writeBool(290, true);
            }
            sourceWriter->writeString(0, "ENDSEC");
            sourceWriter->writeString(0, "EOF");
            ProfileProbeInterface incompleteProbe;
            bool parsed = false;
            if (binary) {
                const auto path = std::filesystem::temp_directory_path()
                    / ("libdxfrw-sunstudy-incomplete-"
                       + std::to_string(std::chrono::steady_clock::now()
                           .time_since_epoch().count()) + ".dxf");
                {
                    std::ofstream file(path, std::ios::binary);
                    const std::string bytes = source.str();
                    file.write(bytes.data(),
                               static_cast<std::streamsize>(bytes.size()));
                    parsed = file.good();
                }
                if (parsed) {
                    const std::string pathString = path.string();
                    dxfRW reader(pathString.c_str());
                    parsed = reader.read(&incompleteProbe, true);
                }
                std::error_code ignored;
                std::filesystem::remove(path, ignored);
            } else {
                std::string ascii = source.str();
                dxfRW reader("generated-sunstudy-incomplete");
                parsed = reader.readAscii(&incompleteProbe, true, ascii);
            }
            const bool incomplete = profile >= 2 && profile <= 4;
            t.expect(parsed && incompleteProbe.storage.sunStudies.size() == 1u
                         && incompleteProbe.objects.size() == 1u
                         && incompleteProbe.objects[0].name == "SUNSTUDY",
                     "SUNSTUDY tolerant typed and raw callbacks survive incomplete arrays");
            if (incompleteProbe.objects.size() == 1u) {
                const auto& groups = incompleteProbe.objects[0].groups;
                const auto countCode = [&groups](int codeToCount) {
                    return std::count_if(groups.begin(), groups.end(),
                        [codeToCount](const DRW_Variant& value) {
                            return value.code() == codeToCount;
                        });
                };
                t.expect(countCode(91) == (profile == 0 ? 0 : 1)
                             && countCode(73) == (profile == 0 ? 0 : 1)
                             && countCode(90) == (profile < 2 ? 1
                                                       : profile == 3 ? 2 : 3)
                             && countCode(290) == (profile >= 4 ? 1 : 0),
                         "SUNSTUDY raw callback retains original array groups");
            }
            if (incompleteProbe.storage.sunStudies.size() != 1u)
                continue;
            DRW_SunStudy copied(incompleteProbe.storage.sunStudies.front());
            DRW_SunStudy assigned;
            assigned = copied;
            t.expect(copied.hasCompleteDxfArrays() == !incomplete
                         && assigned.hasCompleteDxfArrays() == !incomplete,
                     "SUNSTUDY array completeness survives copies and assignment");
            SunStudyCodecProbe codecProbe;
            static_cast<DRW_SunStudy&>(codecProbe) = assigned;
            dwgBufferW body;
            dwgBufferW strings;
            dwgBufferW handles;
            const bool dwgEncoded = codecProbe.encodeDwg(
                DRW::AC1021, &body, &strings, &handles);
            t.expect(dwgEncoded == !incomplete
                         && (!incomplete || (body.size() == 0u
                             && strings.size() == 0u && handles.size() == 0u)),
                     "SUNSTUDY DWG codec refuses incomplete arrays before output");
            if (incomplete) {
                DRW_Header dwgHeader;
                dwgWriter15 dwgWriter(nullptr, &dwgHeader);
                const auto initialHighWater = dwgWriter.highWaterHandle();
                const bool dwgRefused = !dwgWriter.writeSunStudy(assigned);
                const bool handlePreserved =
                    dwgWriter.highWaterHandle() == initialHighWater;
                DRW_SunStudy dwgCorrected = assigned;
                dwgCorrected.acceptCorrectedDxfArrays();
                const bool dwgRetried = dwgWriter.writeSunStudy(dwgCorrected);
                t.expect(dwgRefused && handlePreserved && dwgRetried,
                         "SUNSTUDY DWG writer refuses without allocation and retries repair");
            }
            std::ostringstream guardedBytes;
            dxfRW guarded("");
            guarded.version = DRW::AC1021;
            guarded.binFile = binary;
            guarded.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&guardedBytes))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&guardedBytes));
            const bool accepted = guarded.writeSunStudy(&assigned);
            t.expect(accepted == !incomplete
                         && (!incomplete || guardedBytes.str().empty()),
                     "SUNSTUDY incomplete arrays are refused before output");
            if (incomplete) {
                assigned.acceptCorrectedDxfArrays();
                std::ostringstream repairedBytes;
                dxfRW repaired("");
                repaired.version = DRW::AC1021;
                repaired.binFile = binary;
                repaired.writer = binary
                    ? std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterBinary>(&repairedBytes))
                    : std::unique_ptr<dxfWriter>(
                          std::make_unique<dxfWriterAscii>(&repairedBytes));
                t.expect(assigned.hasCompleteDxfArrays()
                             && repaired.writeSunStudy(&assigned),
                         "SUNSTUDY explicit array repair permits retry");
                std::istringstream repairedInput(repairedBytes.str());
                std::unique_ptr<dxfReader> repairedReader = binary
                    ? std::unique_ptr<dxfReader>(
                          std::make_unique<dxfReaderBinary>(&repairedInput))
                    : std::unique_ptr<dxfReader>(
                          std::make_unique<dxfReaderAscii>(&repairedInput));
                int repairedCode = 0;
                int dateCount = -1;
                int hourCount = -1;
                int dateValues = 0;
                int hourValues = 0;
                while (repairedReader->readRec(&repairedCode)) {
                    if (repairedCode == 91)
                        dateCount = repairedReader->getInt32();
                    else if (repairedCode == 73)
                        hourCount = repairedReader->getInt32();
                    else if (repairedCode == 90)
                        ++dateValues;
                    else if (repairedCode == 290)
                        ++hourValues;
                }
                t.expect(dateCount == static_cast<int>(assigned.m_dates.size())
                             && hourCount == static_cast<int>(assigned.m_hours.size())
                             && dateValues == 1 + 2 * dateCount
                             && hourValues == 1 + hourCount,
                         "SUNSTUDY repaired output declares exactly the represented arrays");
            }
        }
    }
}

void testLightListReferenceRemapping(TestContext& t) {
    class LightListProbe final : public dx_iface {
    public:
        void addHeader(const DRW_Header*) override {}
        void addLightList(const DRW_LightList& value) override {
            captured = value;
            found = true;
        }

        DRW_LightList captured;
        bool found {false};
    };

    const auto makeLightList = [](bool invalidExtData = false) {
        DRW_LightList lightList;
        lightList.handle = 0xD00u;
        lightList.parentHandle = 0xA02u;
        lightList.m_classVersion = 1u;
        lightList.m_lightCount = 2u;
        lightList.m_lights = {
            DRW_LightListEntry{0xB00u, "key-light"},
            DRW_LightListEntry{0xB01u, "fill-light"}};
        lightList.reactorHandles = {0xA01u};
        std::list<DRW_Variant> reactors;
        reactors.emplace_back(102, std::string("ACAD_REACTORS"));
        reactors.emplace_back(330, std::string("A00"));
        reactors.emplace_back(330, std::string("A01"));
        reactors.emplace_back(102, std::string("}"));
        lightList.appData.push_back(std::move(reactors));
        if (invalidExtData)
            lightList.extData.push_back(new DRW_Variant(
                1009, std::string("unsupported-xdata-code")));
        return lightList;
    };
    const std::map<std::uint32_t, std::uint32_t> remap = {
        {0xD00u, 0xAD00u}, {0xA00u, 0xAA00u}, {0xA01u, 0xAA01u},
        {0xA02u, 0xAA02u}, {0xB00u, 0xAB00u}, {0xB01u, 0xAB01u}};

    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1021;
            owner.binFile = binary;
            owner.setHandleRemap(remap);
            if (useResolver) {
                owner.setReferenceResolver([](std::uint32_t source) {
                    switch (source) {
                    case 0xA00u: return std::uint32_t{0xBA00u};
                    case 0xA01u: return std::uint32_t{0xBA01u};
                    case 0xA02u: return std::uint32_t{0xBA02u};
                    case 0xB00u: return std::uint32_t{0xBB00u};
                    case 0xB01u: return std::uint32_t{0xBB01u};
                    default: return source;
                    }
                });
            }
            if (binary)
                output << "AutoCAD Binary DXF\r\n" << static_cast<char>(26)
                       << '\0';
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            owner.writer->setVersion("AC1021", true);
            const bool openedDocument = owner.writer->writeString(0, "SECTION")
                && owner.writer->writeString(2, "HEADER")
                && owner.writer->writeString(9, "$ACADVER")
                && owner.writer->writeString(1, "AC1021")
                && owner.writer->writeString(0, "ENDSEC")
                && owner.writer->writeString(0, "SECTION")
                && owner.writer->writeString(2, "OBJECTS");
            DRW_LightList lightList = makeLightList();
            const bool wrote = openedDocument
                && owner.writeLightList(&lightList)
                && owner.writer->writeString(0, "ENDSEC")
                && owner.writer->writeString(0, "EOF");
            t.expect(wrote, "LIGHTLIST writes its required graph references");
            if (!wrote)
                continue;

            std::istringstream input(output.str());
            if (binary)
                input.seekg(22, std::ios::beg);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            std::vector<std::pair<int, std::string>> observed;
            std::string recordName;
            bool ended = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0) {
                    recordName = reader->getString();
                    if (recordName == "LIGHTLIST")
                        observed.emplace_back(code, recordName);
                    if (recordName == "EOF") {
                        ended = true;
                        break;
                    }
                } else if (recordName == "LIGHTLIST") {
                    if (code == 5 || code == 330) {
                        observed.emplace_back(
                            code, std::to_string(reader->getHandleString()));
                    } else if (code == 90) {
                        observed.emplace_back(
                            code, std::to_string(reader->getInt32()));
                    } else {
                        observed.emplace_back(code, reader->getString());
                    }
                }
            }
            const std::uint32_t dictionary = useResolver ? 0xBA00u : 0xAA00u;
            const std::uint32_t reactor = useResolver ? 0xBA01u : 0xAA01u;
            const std::uint32_t parent = useResolver ? 0xBA02u : 0xAA02u;
            const std::uint32_t firstLight = useResolver ? 0xBB00u : 0xAB00u;
            const std::uint32_t secondLight = useResolver ? 0xBB01u : 0xAB01u;
            const std::vector<std::pair<int, std::string>> expected = {
                {0, "LIGHTLIST"}, {5, std::to_string(0xAD00u)},
                {102, "{ACAD_REACTORS"}, {330, std::to_string(dictionary)},
                {330, std::to_string(reactor)}, {102, "}"},
                {330, std::to_string(parent)}, {100, "AcDbLightList"},
                {90, "1"}, {90, "2"}, {5, std::to_string(firstLight)},
                {1, "key-light"}, {5, std::to_string(secondLight)},
                {1, "fill-light"}};
            t.expect(ended && observed == expected,
                     useResolver
                         ? "LIGHTLIST emits exact resolver-mapped field and handle roles"
                         : "LIGHTLIST emits exact remapped field and handle roles");

            LightListProbe probe;
            bool typedReadback = false;
            if (binary) {
                const auto path = std::filesystem::temp_directory_path()
                    / ("libdxfrw-lightlist-readback-"
                       + std::to_string(std::chrono::steady_clock::now()
                           .time_since_epoch().count())
                       + ".dxf");
                struct TempFile final {
                    std::filesystem::path path;
                    ~TempFile() {
                        std::error_code ignored;
                        std::filesystem::remove(path, ignored);
                    }
                } cleanup {path};
                {
                    std::ofstream file(path, std::ios::binary);
                    const std::string bytes = output.str();
                    file.write(bytes.data(),
                               static_cast<std::streamsize>(bytes.size()));
                    typedReadback = file.good();
                }
                if (typedReadback) {
                    const std::string pathString = path.string();
                    dxfRW typedReader(pathString.c_str());
                    typedReadback = typedReader.read(&probe, true);
                }
            } else {
                std::string asciiContent = output.str();
                dxfRW typedReader("generated-lightlist-readback");
                typedReadback = typedReader.readAscii(
                    &probe, true, asciiContent);
            }
            const DRW_LightList* captured = probe.found
                ? &probe.captured : nullptr;
            std::uint32_t readbackDictionary = 0u;
            t.expect(typedReadback,
                     "LIGHTLIST generated document parses after write");
            t.expect(captured != nullptr,
                     "LIGHTLIST typed parser callback is delivered");
            if (captured != nullptr) {
                const bool hasReadbackDictionary =
                    captured->getAcLightDictionaryHandle(readbackDictionary);
                t.expect(captured->handle == 0xAD00u
                             && captured->parentHandle
                                    == (useResolver ? 0xBA02u : 0xAA02u)
                             && hasReadbackDictionary
                             && readbackDictionary == dictionary
                             && captured->reactorHandles.size() == 1u
                             && captured->reactorHandles.front() == reactor
                             && captured->m_lights.size() == 2u
                             && captured->m_lights[0].m_handle == firstLight
                             && captured->m_lights[0].m_name == "key-light"
                             && captured->m_lights[1].m_handle == secondLight
                             && captured->m_lights[1].m_name == "fill-light",
                         "LIGHTLIST typed readback preserves references and names");
            }
        }
    }

    for (const bool binary : {false, true}) {
        for (const std::uint32_t unresolved : {
                 0xA00u, 0xA01u, 0xA02u, 0xB00u, 0xB01u}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1021;
            owner.binFile = binary;
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            owner.writer->writeString(0, "PRESERVE");
            const std::string before = output.str();
            owner.setReferenceResolver([unresolved](std::uint32_t source) {
                return source == unresolved ? 0u : source + 0x10000u;
            });
            DRW_LightList lightList = makeLightList();
            const bool rejected = !owner.writeLightList(&lightList);
            t.expect(rejected && output.str() == before,
                     "unresolved LIGHTLIST graph edge preserves destination");
        }

        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1021;
        failedOwner.binFile = binary;
        failedOwner.setHandleRemap(remap);
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&failedOutput));
        failedOwner.writer->writeString(0, "PRESERVE");
        const std::string beforeFailedRecord = failedOutput.str();
        DRW_LightList malformed = makeLightList(true);
        const bool malformedRejected = !failedOwner.writeLightList(&malformed);
        t.expect(malformedRejected
                     && failedOutput.str() == beforeFailedRecord
                     && failedOwner.m_writingContext
                            .sourceHandleToWrittenObjectMap.count(0xD00u) == 0u,
                 "late LIGHTLIST XDATA failure rolls back bytes and identity binding");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1021;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap(remap);
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        DRW_LightList corrected = makeLightList();
        std::uint32_t emittedIdentity = 0u;
        const bool retrySucceeded = retryOwner.writeLightList(&corrected);
        if (retrySucceeded) {
            std::istringstream input(retryOutput.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            std::string recordName;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0)
                    recordName = reader->getString();
                else if (recordName == "LIGHTLIST" && code == 5
                         && emittedIdentity == 0u)
                    emittedIdentity = reader->getHandleString();
            }
        }
        const auto binding = retryOwner.m_writingContext
            .sourceHandleToWrittenObjectMap.find(0xD00u);
        t.expect(retrySucceeded,
                 "corrected LIGHTLIST retry succeeds");
        t.expect(emittedIdentity == 0xAD00u,
                 "corrected LIGHTLIST retry emits its remapped identity");
        t.expect(binding != retryOwner.m_writingContext
                                .sourceHandleToWrittenObjectMap.end()
                     && binding->second == 0xAD00u,
                 "corrected LIGHTLIST retry binds its remapped identity");
    }
}

void testPartialViewingIndexReferenceClosure(TestContext& t) {
    constexpr std::uint32_t indexedSource = 0x901u;
    constexpr std::uint32_t indexedRemapped = 0xA01u;
    constexpr std::uint32_t indexSource = 0x902u;
    constexpr std::uint32_t indexRemapped = 0xA02u;

    class PartialViewingIndexProbe final : public dx_iface {
    public:
        void addPartialViewingIndex(
                const DRW_PartialViewingIndex& value) override {
            captured = value;
            found = true;
        }

        DRW_PartialViewingIndex captured;
        bool found {false};
    };

    for (const bool binary : {false, true}) {
        for (const bool useResolver : {false, true}) {
            std::ostringstream output;
            dxfRW owner("");
            owner.version = DRW::AC1032;
            owner.binFile = binary;
            std::uint32_t indexedOutput = 0u;
            if (useResolver) {
                owner.setReferenceResolver([&indexedOutput](
                        std::uint32_t source) {
                    return source == indexedSource ? indexedOutput : source;
                });
            }
            owner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&output))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&output));
            owner.writer->setRecordInventoryEnabled(true, 64u);
            owner.setHandleRemap({{indexSource, indexRemapped}});

            DRW_Point indexed;
            indexed.handle = indexedSource;
            indexed.parentHandle = 0xCu;
            indexed.basePoint = DRW_Coord{1.25, 2.5, 3.75};
            const bool indexedWritten = owner.writer->writeString(0, "SECTION")
                && owner.writer->writeString(2, "ENTITIES")
                && owner.writePoint(&indexed);
            const auto indexedBinding = owner.m_writingContext
                .sourceHandleToMintedMap.find(indexedSource);
            indexedOutput =
                indexedBinding == owner.m_writingContext
                                     .sourceHandleToMintedMap.end()
                    ? 0u : indexedBinding->second;
            if (useResolver) {
                // The resolver's output is the target's actual emitted ID;
                // the conflicting fallback remap must not override it.
                owner.setHandleRemap({{indexedSource, 0xA09u},
                                      {indexSource, indexRemapped}});
            }

            DRW_PartialViewingIndex index;
            index.handle = indexSource;
            index.parentHandle = 0xCu;
            DRW_PartialViewingIndexEntry entry;
            entry.extentsMin = DRW_Coord{-1.0, -2.0, -3.0};
            entry.extentsMax = DRW_Coord{4.0, 5.0, 6.0};
            entry.objectHandle = indexedSource;
            index.m_entries.push_back(entry);
            const bool objectSection = indexedWritten
                && owner.writer->writeString(0, "ENDSEC")
                && owner.writer->writeString(0, "SECTION")
                && owner.writer->writeString(2, "OBJECTS");
            const bool indexWritten = objectSection
                && owner.writePartialViewingIndex(&index);
            const bool wrote = indexWritten
                && owner.writer->writeString(0, "ENDSEC");
            t.expect(indexedWritten,
                     "PARTIALVIEWINGINDEX setup emits its typed target");
            t.expect(indexWritten,
                     "PARTIALVIEWINGINDEX closes a typed indexed target");
            if (!wrote)
                continue;

            const auto binding = owner.m_writingContext
                .sourceHandleToWrittenObjectMap.find(indexSource);
            t.expect(owner.writer->recordHandleCount(indexedOutput) == 1u
                         && binding != owner.m_writingContext
                                            .sourceHandleToWrittenObjectMap.end()
                         && binding->second == indexRemapped,
                     "PARTIALVIEWINGINDEX identity and target are bound to output records");

            std::istringstream input(output.str());
            PartialViewingIndexProbe probe;
            dxfRW readOwner("");
            readOwner.binFile = binary;
            readOwner.iface = &probe;
            readOwner.reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            int code = 0;
            bool processed = false;
            while (readOwner.reader->readRec(&code)) {
                if (code != 0)
                    continue;
                readOwner.nextentity = readOwner.reader->getString();
                if (readOwner.nextentity == "PARTIALVIEWINGINDEX") {
                    processed = readOwner.processPartialViewingIndex();
                    break;
                }
            }
            const DRW_PartialViewingIndexEntry& readEntry =
                probe.captured.m_entries.empty()
                    ? DRW_PartialViewingIndexEntry{}
                    : probe.captured.m_entries.front();
            t.expect(processed && probe.found
                         && probe.captured.handle == indexRemapped
                         && probe.captured.m_entries.size() == 1u
                         && readEntry.objectHandle == indexedOutput
                         && readEntry.extentsMin.x == -1.0
                         && readEntry.extentsMin.y == -2.0
                         && readEntry.extentsMin.z == -3.0
                         && readEntry.extentsMax.x == 4.0
                         && readEntry.extentsMax.y == 5.0
                         && readEntry.extentsMax.z == 6.0,
                     "PARTIALVIEWINGINDEX passes fresh typed ASCII/Binary readback");
        }
    }

    for (const bool binary : {false, true}) {
        std::ostringstream failedOutput;
        dxfRW failedOwner("");
        failedOwner.version = DRW::AC1032;
        failedOwner.binFile = binary;
        failedOwner.setHandleRemap({{indexSource, indexRemapped}});
        std::uint32_t targetOutput = 0u;
        failedOwner.setReferenceResolver([&targetOutput](std::uint32_t source) {
            return source == 0x903u ? targetOutput : source;
        });
        failedOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&failedOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&failedOutput));
        failedOwner.writer->setRecordInventoryEnabled(true, 64u);
        const bool entitySection = failedOwner.writer->writeString(0, "SECTION")
            && failedOwner.writer->writeString(2, "ENTITIES");
        DRW_Point indexed;
        indexed.handle = indexedSource;
        indexed.parentHandle = 0xCu;
        const bool targetWritten = entitySection
            && failedOwner.writePoint(&indexed);
        targetOutput = failedOwner.m_writingContext
            .sourceHandleToMintedMap[indexedSource];
        const bool objectSection = targetWritten
            && failedOwner.writer->writeString(0, "ENDSEC")
            && failedOwner.writer->writeString(0, "SECTION")
            && failedOwner.writer->writeString(2, "OBJECTS");
        const std::string beforeInvalidIndex = failedOutput.str();
        DRW_PartialViewingIndex wrongSource;
        wrongSource.handle = indexSource;
        wrongSource.m_entries.push_back(DRW_PartialViewingIndexEntry{
            DRW_Coord{0.0, 0.0, 0.0}, DRW_Coord{1.0, 1.0, 1.0}, 0x903u});
        const bool wrongSourceRejected =
            objectSection && !failedOwner.writePartialViewingIndex(&wrongSource);
        t.expect(targetWritten && objectSection && wrongSourceRejected
                     && failedOutput.str() == beforeInvalidIndex
                     && failedOwner.m_writingContext
                                .sourceHandleToWrittenObjectMap.count(indexSource)
                            == 0u,
                 "PARTIALVIEWINGINDEX rejects a resolver alias without source identity proof");

        std::ostringstream missingOutput;
        dxfRW missingOwner("");
        missingOwner.version = DRW::AC1032;
        missingOwner.binFile = binary;
        missingOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&missingOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&missingOutput));
        missingOwner.writer->setRecordInventoryEnabled(true, 64u);
        const bool missingSection = missingOwner.writer->writeString(
                0, "SECTION")
            && missingOwner.writer->writeString(2, "OBJECTS");
        const std::string beforeMissingTarget = missingOutput.str();
        DRW_PartialViewingIndex missingTarget;
        missingTarget.handle = indexSource;
        missingTarget.m_entries.push_back(DRW_PartialViewingIndexEntry{
            DRW_Coord{0.0, 0.0, 0.0}, DRW_Coord{1.0, 1.0, 1.0},
            0x904u});
        t.expect(missingSection
                     && !missingOwner.writePartialViewingIndex(&missingTarget)
                     && missingOutput.str() == beforeMissingTarget
                     && missingOwner.m_writingContext
                                .sourceHandleToWrittenObjectMap.count(indexSource)
                            == 0u,
                 "PARTIALVIEWINGINDEX refuses an un-emitted nonzero target");

        for (const std::uint32_t invalidTarget : {
                 0u, static_cast<std::uint32_t>(DRW::NoHandle)}) {
            std::ostringstream invalidOutput;
            dxfRW invalidOwner("");
            invalidOwner.version = DRW::AC1032;
            invalidOwner.binFile = binary;
            invalidOwner.writer = binary
                ? std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterBinary>(&invalidOutput))
                : std::unique_ptr<dxfWriter>(
                      std::make_unique<dxfWriterAscii>(&invalidOutput));
            invalidOwner.writer->setRecordInventoryEnabled(true, 64u);
            DRW_PartialViewingIndex invalid;
            invalid.handle = indexSource;
            invalid.m_entries.push_back(DRW_PartialViewingIndexEntry{
                DRW_Coord{0.0, 0.0, 0.0}, DRW_Coord{1.0, 1.0, 1.0},
                invalidTarget});
            t.expect(!invalidOwner.writePartialViewingIndex(&invalid)
                         && invalidOutput.str().empty(),
                     "PARTIALVIEWINGINDEX rejects null and sentinel hard pointers atomically");
        }

        std::ostringstream lateFailureOutput;
        dxfRW lateFailureOwner("");
        lateFailureOwner.version = DRW::AC1032;
        lateFailureOwner.binFile = binary;
        lateFailureOwner.setHandleRemap({{indexSource, indexRemapped}});
        lateFailureOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&lateFailureOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&lateFailureOutput));
        lateFailureOwner.writer->setRecordInventoryEnabled(true, 64u);
        const bool lateEntitySection =
            lateFailureOwner.writer->writeString(0, "SECTION")
            && lateFailureOwner.writer->writeString(2, "ENTITIES");
        indexed.handle = indexedSource;
        const bool retryTargetWritten = lateEntitySection
            && lateFailureOwner.writePoint(&indexed);
        const bool lateObjectSection = retryTargetWritten
            && lateFailureOwner.writer->writeString(0, "ENDSEC")
            && lateFailureOwner.writer->writeString(0, "SECTION")
            && lateFailureOwner.writer->writeString(2, "OBJECTS");
        const std::string beforeLateFailure = lateFailureOutput.str();
        DRW_PartialViewingIndex malformed;
        malformed.handle = indexSource;
        malformed.m_entries.push_back(DRW_PartialViewingIndexEntry{
            DRW_Coord{0.0, 0.0, 0.0}, DRW_Coord{1.0, 1.0, 1.0},
            indexedSource});
        malformed.extData.push_back(new DRW_Variant(
            1009, std::string("unsupported-xdata-code")));
        const bool lateFailure =
            lateObjectSection
            && !lateFailureOwner.writePartialViewingIndex(&malformed);
        t.expect(lateFailure && lateFailureOutput.str() == beforeLateFailure
                     && lateFailureOwner.m_writingContext
                                .sourceHandleToWrittenObjectMap.count(indexSource)
                            == 0u
                     && lateFailureOwner.writer->recordHandleCount(
                            indexRemapped) == 0u,
                 "late PARTIALVIEWINGINDEX XDATA failure rolls back bytes and identity");

        std::ostringstream retryOutput;
        dxfRW retryOwner("");
        retryOwner.version = DRW::AC1032;
        retryOwner.binFile = binary;
        retryOwner.setHandleRemap({{indexSource, indexRemapped}});
        retryOwner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&retryOutput))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&retryOutput));
        retryOwner.writer->setRecordInventoryEnabled(true, 64u);
        const bool retryEntitySection = retryOwner.writer->writeString(0, "SECTION")
            && retryOwner.writer->writeString(2, "ENTITIES");
        indexed.handle = indexedSource;
        const bool retryTarget = retryEntitySection
            && retryOwner.writePoint(&indexed);
        const bool retryObjectSection = retryTarget
            && retryOwner.writer->writeString(0, "ENDSEC")
            && retryOwner.writer->writeString(0, "SECTION")
            && retryOwner.writer->writeString(2, "OBJECTS");
        DRW_PartialViewingIndex corrected;
        corrected.handle = indexSource;
        corrected.m_entries.push_back(DRW_PartialViewingIndexEntry{
            DRW_Coord{0.0, 0.0, 0.0}, DRW_Coord{1.0, 1.0, 1.0},
            indexedSource});
        const bool retryIndex = retryObjectSection
            && retryOwner.writePartialViewingIndex(&corrected);
        const auto retryBinding = retryOwner.m_writingContext
            .sourceHandleToWrittenObjectMap.find(indexSource);
        t.expect(lateFailure && retryIndex
                     && retryBinding != retryOwner.m_writingContext
                                            .sourceHandleToWrittenObjectMap.end()
                     && retryBinding->second == indexRemapped,
                 "corrected PARTIALVIEWINGINDEX retry succeeds on a fresh writer");
    }

    for (const bool binary : {false, true}) {
        std::ostringstream output;
        dxfRW owner("");
        owner.version = DRW::AC1032;
        owner.binFile = binary;
        owner.writer = binary
            ? std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterBinary>(&output))
            : std::unique_ptr<dxfWriter>(
                  std::make_unique<dxfWriterAscii>(&output));
        owner.writer->setRecordInventoryEnabled(true, 64u);
        const bool entitySection = owner.writer->writeString(0, "SECTION")
            && owner.writer->writeString(2, "ENTITIES");
        DRW_Point indexed;
        indexed.handle = indexedSource;
        indexed.parentHandle = 0xCu;
        DRW_PartialViewingIndex generated;
        generated.m_entries.push_back(DRW_PartialViewingIndexEntry{
            DRW_Coord{0.0, 0.0, 0.0}, DRW_Coord{1.0, 1.0, 1.0},
            indexedSource});
        const bool indexedWritten = entitySection && owner.writePoint(&indexed);
        const bool objectSection = indexedWritten
            && owner.writer->writeString(0, "ENDSEC")
            && owner.writer->writeString(0, "SECTION")
            && owner.writer->writeString(2, "OBJECTS");
        const bool wrote = objectSection
            && owner.writePartialViewingIndex(&generated);
        const auto generatedHandle = [&owner, &output, binary, wrote]() {
            if (!wrote)
                return std::uint32_t{0};
            std::istringstream input(output.str());
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderBinary>(&input))
                : std::unique_ptr<dxfReader>(
                      std::make_unique<dxfReaderAscii>(&input));
            std::string record;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 0)
                    record = reader->getString();
                else if (record == "PARTIALVIEWINGINDEX" && code == 5)
                    return reader->getHandleString();
            }
            return std::uint32_t{0};
        }();
        t.expect(indexedWritten,
                 "PARTIALVIEWINGINDEX allocation setup emits its typed target");
        t.expect(wrote && generatedHandle != 0u
                     && generatedHandle != DRW::NoHandle,
                 "PARTIALVIEWINGINDEX allocates a valid identity when absent");
    }
}
}
