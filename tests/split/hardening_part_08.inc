#line 14996 "tests/hardening_tests.cpp"
namespace {
void testDxfDataLinkTextOwnerBudget(TestContext& t) {
    const std::string adapter = "EXCEL";
    const std::string description(64u, 'D');
    const std::string tooltip(72u, 'T');
    const std::string connection(80u, 'C');
    const std::string updateStatus(88u, 'S');
    const std::string firstCustom(96u, '1');
    const std::string finalCustom(128u, '2');
    const std::size_t priorOwnerBytes = adapter.size() + description.size()
        + tooltip.size() + connection.size() + updateStatus.size()
        + firstCustom.size();
    const std::size_t expectedOwnerBytes = priorOwnerBytes + finalCustom.size();

    for (const bool binary : {false, true}) {
        const std::string records = generatedDataLinkTextOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated DATALINK text-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_DataLink* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedDataLink dataLink;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!dataLink.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = dataLink;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedDataLink admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        const bool retained = exact && admittedBudget != nullptr
            && admitted.m_dataAdapter == adapter
            && admitted.m_description == description
            && admitted.m_tooltip == tooltip
            && admitted.m_connectionString == connection
            && admitted.m_updateStatus == updateStatus
            && admitted.m_customData.size() == 2u
            && admitted.m_customData[0].m_targetHandle == 0xA1u
            && admitted.m_customData[0].m_text == firstCustom
            && admitted.m_customData[1].m_targetHandle == 0xA2u
            && admitted.m_customData[1].m_text == finalCustom
            && admittedBudget->used() == expectedOwnerBytes;
        t.expect(retained,
                 "DATALINK charges all published scalar and custom-data text owners exactly once");

        std::string customDataMarkerRecords = records;
        const std::size_t beginPosition =
            customDataMarkerRecords.find("DATAMAP_BEGIN");
        const bool replacedBegin = beginPosition != std::string::npos;
        if (replacedBegin)
            customDataMarkerRecords.replace(beginPosition,
                std::string("DATAMAP_BEGIN").size(), "CUSTOMDATA");
        ExposedDataLink customDataMarkerRoute;
        std::shared_ptr<DxfReadRetainedBudget> customDataMarkerBudget;
        const bool customDataMarkerParsed = replacedBegin && parseRecords(
            customDataMarkerRecords, 1u << 20u, &customDataMarkerRoute,
            &customDataMarkerBudget);
        t.expect(customDataMarkerParsed
                     && customDataMarkerRoute.m_customData.size() == 2u
                     && customDataMarkerRoute.m_updateStatus == updateStatus,
                 std::string(binary ? "Binary" : "ASCII")
                     + " DATALINK accepts the CUSTOMDATA group-1 marker route");

        std::string largeGroup305Value =
            generatedDataLinkTextOwnerBudgetWire(binary, true);
        const std::size_t group305ValuePosition =
            largeGroup305Value.find("CUSTOMDATA");
        const bool replacedGroup305Value =
            group305ValuePosition != std::string::npos;
        if (replacedGroup305Value)
            largeGroup305Value.replace(group305ValuePosition,
                std::string("CUSTOMDATA").size(), std::string(32768u, 'X'));
        ExposedDataLink group305ValueRoute;
        std::shared_ptr<DxfReadRetainedBudget> group305ValueBudget;
        const bool group305ValueParsed = replacedGroup305Value && parseRecords(
            largeGroup305Value, 1u << 20u, &group305ValueRoute,
            &group305ValueBudget);
        t.expect(group305ValueParsed && group305ValueBudget != nullptr
                     && group305ValueRoute.m_customData.size() == 2u
                     && group305ValueRoute.m_customData[0].m_text == firstCustom
                     && group305ValueRoute.m_customData[1].m_text == finalCustom
                     && group305ValueRoute.m_updateStatus == updateStatus
                     && group305ValueBudget->used() == expectedOwnerBytes,
                 std::string(binary ? "Binary" : "ASCII")
                     + " DATALINK group-305 token is discarded without altering custom-data state or retained-byte accounting");

        for (const std::string& marker : {
                 std::string("DATAMAP_BEGIN"),
                 std::string("DATAMAP_END")}) {
            std::string malformed = records;
            const std::size_t position = malformed.find(marker);
            if (position == std::string::npos) {
                t.expect(false, "generated DATALINK DATAMAP marker is present");
                continue;
            }
            malformed.replace(position, marker.size(), std::string(32768u, 'X'));
            ExposedDataLink routed;
            std::shared_ptr<DxfReadRetainedBudget> markerBudget;
            const bool malformedParsed = parseRecords(
                malformed, 1u << 20u,
                &routed, &markerBudget);
            const bool markerNotRecognized = marker == "DATAMAP_BEGIN"
                ? routed.m_customData.empty()
                    && routed.m_updateStatus == updateStatus
                : routed.m_customData.size() == 3u
                    && routed.m_customData.back().m_text == updateStatus
                    && routed.m_updateStatus == updateStatus;
            t.expect(malformedParsed && markerNotRecognized,
                     std::string(binary ? "Binary" : "ASCII")
                         + " DATALINK does not mistake a long unknown token for "
                         + marker + " (parsed="
                         + (malformedParsed ? "true" : "false")
                         + ", custom-count="
                         + std::to_string(routed.m_customData.size())
                         + ", update-status=" + routed.m_updateStatus + ")");
        }

        if (retained) {
            ExposedDataLink copied(admitted);
            ExposedDataLink assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.m_connectionString == connection
                         && assigned.m_customData[1].m_text == finalCustom,
                     "DATALINK retained-text lease survives copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned DATALINK keeps every text-owner charge");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final DATALINK reset releases scalar and custom text owners");
        }

        ExposedDataLink underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        t.expect(underCap && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudget.m_customData.size() == 1u
                     && underBudget.m_customData[0].m_text == firstCustom
                     && underBudget.m_customData[0].m_targetHandle == 0xA1u
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under DATALINK budget refuses the final custom-data string before publication");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected DATALINK parse releases prior text owners on reset");
        }
    }
}

void testDxfTableCellTextOwnerBudget(TestContext& t) {
    const std::string style(96u, 'S');
    const std::string cellText = std::string(512u, 'A')
        + std::string(512u, 'B');
    const std::string attributeText(2048u, 'C');
    const std::size_t priorOwnerBytes = style.size() + 2u * cellText.size();
    const std::size_t expectedOwnerBytes = priorOwnerBytes
        + attributeText.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedTableCellTextOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated TABLE cell text-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            ExposedTable* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedTable table;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!table.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = table;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedTable admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        const bool retained = exact && admittedBudget != nullptr
            && admitted.m_content.m_rows.size() == 1u
            && admitted.m_content.m_rows[0].m_cells.size() == 1u
            && admitted.m_content.m_rows[0].m_cells[0].m_textStyleName == style
            && admitted.m_content.m_rows[0].m_cells[0].m_contents.size() == 1u
            && admitted.m_content.m_rows[0].m_cells[0].m_contents[0].m_text
                == cellText
            && admitted.m_content.m_rows[0].m_cells[0].m_contents[0]
                   .m_value.m_value.type() == DRW_Variant::STRING
            && std::string(admitted.m_content.m_rows[0].m_cells[0]
                               .m_contents[0].m_value.m_value.c_str()) == cellText
            && admitted.m_content.m_rows[0].m_cells[0].m_attributes.size() == 1u
            && admitted.m_content.m_rows[0].m_cells[0].m_attributes[0].m_text
                == attributeText
            && admittedBudget->used() == expectedOwnerBytes;
        t.expect(retained,
                 "TABLE charges style, attribute, and both cell-text owners exactly once");

        if (retained) {
            ExposedTable copied(admitted);
            ExposedTable assigned;
            assigned = admitted;
            admitted.resetDwgState();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.m_content.m_rows[0].m_cells[0]
                                .m_contents[0].m_text == cellText
                         && assigned.m_content.m_rows[0].m_cells[0]
                                .m_attributes[0].m_text == attributeText,
                     "TABLE text lease survives copy/assignment after source reset");
            copied.resetDwgState();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned TABLE keeps all text-owner charges after copy reset");
            assigned.resetDwgState();
            t.expect(admittedBudget->used() == 0u,
                     "final TABLE reset releases style, cell, and attribute text owners");
        }

        ExposedTable underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        const bool preserved = underBudget.m_content.m_rows.size() == 1u
            && underBudget.m_content.m_rows[0].m_cells.size() == 1u
            && underBudget.m_content.m_rows[0].m_cells[0].m_textStyleName == style
            && underBudget.m_content.m_rows[0].m_cells[0].m_contents[0].m_text
                == cellText
            && underBudget.m_content.m_rows[0].m_cells[0].m_attributes.size() == 1u
            && underBudget.m_content.m_rows[0].m_cells[0].m_attributes[0].m_text.empty();
        t.expect(underCap && preserved && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under TABLE budget refuses the attribute string before publication");
        if (underBudgetLedger != nullptr) {
            underBudget.resetDwgState();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected TABLE parse releases prior text owners on reset");
        }
    }
}

void testDxfGeoDataCivilMarkerViews(TestContext& t) {
    const auto parseRecords = [](bool binary, const std::string& records,
                                 ExposedGeoData& output) {
        std::istringstream input(records, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        int code = 0;
        while (reader->readRec(&code)) {
            if (!output.parseCode(code, reader))
                return false;
        }
        return true;
    };

    for (const bool binary : {false, true}) {
        const std::string records = generatedGeoDataCivilMarkerWire(binary);
        t.expect(!records.empty(),
                 "generated legacy GEODATA Civil-marker records are writable");
        if (records.empty())
            continue;

        ExposedGeoData baseline;
        const bool parsed = parseRecords(binary, records, baseline);
        t.expect(parsed && baseline.m_legacy.m_civil.m_present
                     && baseline.m_legacy.m_civil.m_rotationAngle == 1.25,
                 std::string(binary ? "Binary" : "ASCII")
                     + " GEODATA begin/end markers route only the enclosed Civil value");

        for (const std::string& marker : {
                 std::string("CIVIC3D_DATA_BEGIN"),
                 std::string("CIVIC3D_DATA_END")}) {
            std::string malformed = records;
            const std::size_t position = malformed.find(marker);
            if (position == std::string::npos) {
                t.expect(false,
                         "generated legacy GEODATA Civil marker is present");
                continue;
            }
            malformed.replace(position, marker.size(), std::string(32768u, 'X'));
            ExposedGeoData routed;
            const bool malformedParsed = parseRecords(binary, malformed, routed);
            const bool rejectedAsMarker = marker == "CIVIC3D_DATA_BEGIN"
                ? !routed.m_legacy.m_civil.m_present
                    && routed.m_legacy.m_civil.m_rotationAngle == 0.0
                : routed.m_legacy.m_civil.m_present
                    && routed.m_legacy.m_civil.m_rotationAngle == 2.5;
            t.expect(malformedParsed && rejectedAsMarker,
                     std::string(binary ? "Binary" : "ASCII")
                         + " GEODATA does not mistake a long unknown token for "
                         + marker);
        }
    }
}

void testDxfGeoDataTextOwnerBudget(TestContext& t) {
    const std::string firstDefinition(31u, 'A');
    const std::string secondDefinition(47u, 'B');
    const std::string thirdDefinition(53u, 'C');
    const std::string legacyDescription(64u, 'D');
    const std::string legacyDatum(72u, 'E');
    const std::string rssTag(80u, 'R');
    const std::string observationFrom(96u, 'F');
    const std::string observationTo(112u, 'T');
    const std::string coverage(2048u, 'V');

    for (const bool binary : {false, true}) {
        for (const bool legacy : {false, true}) {
            const std::string records =
                generatedGeoDataTextOwnerBudgetWire(binary, legacy);
            t.expect(!records.empty(),
                     "generated GEODATA text-owner records are writable");
            if (records.empty())
                continue;

            const std::string coordinateDefinition = firstDefinition
                + secondDefinition + (legacy ? std::string{} : thirdDefinition);
            const std::size_t legacyTextBytes = legacy
                ? legacyDescription.size() + legacyDatum.size() : 0u;
            const std::size_t priorOwnerBytes = coordinateDefinition.size()
                + legacyTextBytes + rssTag.size() + observationFrom.size()
                + observationTo.size();
            const std::size_t expectedOwnerBytes = priorOwnerBytes
                + coverage.size();

            const auto parseRecords = [binary](
                const std::string& sourceRecords, std::size_t limit,
                ExposedGeoData* output,
                std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
                std::istringstream input(sourceRecords,
                                         std::ios::in | std::ios::binary);
                std::unique_ptr<dxfReader> reader = binary
                    ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                    : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
                auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
                reader->setRetainedByteBudget(budget);
                ExposedGeoData geoData;
                bool parsed = true;
                int code = 0;
                while (reader->readRec(&code)) {
                    if (!geoData.parseCode(code, reader)) {
                        parsed = false;
                        break;
                    }
                }
                parsed = parsed && !budget->exceeded();
                if (output != nullptr)
                    *output = geoData;
                if (outputBudget != nullptr)
                    *outputBudget = budget;
                return parsed;
            };

            std::size_t low = 0u;
            std::size_t high = records.size() * 16u + 4096u;
            while (low < high) {
                const std::size_t middle = low + (high - low) / 2u;
                if (parseRecords(records, middle, nullptr, nullptr))
                    high = middle;
                else
                    low = middle + 1u;
            }
            const std::size_t exactCap = low;

            ExposedGeoData admitted;
            std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
            const bool exact = parseRecords(records, exactCap, &admitted,
                                            &admittedBudget);
            const bool retained = exact && admittedBudget != nullptr
                && admitted.m_coordinateSystemDefinition
                    == coordinateDefinition
                && admitted.m_geoRssTag == rssTag
                && admitted.m_observationFromTag == observationFrom
                && admitted.m_observationToTag == observationTo
                && admitted.m_observationCoverageTag == coverage
                && (!legacy
                    || (admitted.m_legacy.m_coordinateSystemDescription
                            == legacyDescription
                        && admitted.m_legacy.m_coordinateSystemDatum
                            == legacyDatum))
                && admittedBudget->used() == expectedOwnerBytes;
            t.expect(retained,
                     "GEODATA charges modern and archival text destinations exactly once");

            if (retained) {
                ExposedGeoData copied(admitted);
                ExposedGeoData assigned;
                assigned = admitted;
                admitted.reset();
                t.expect(admittedBudget->used() == expectedOwnerBytes
                             && copied.m_coordinateSystemDefinition
                                    == coordinateDefinition
                             && assigned.m_observationCoverageTag == coverage,
                         "GEODATA text lease survives copy/assignment after source reset");
                copied.reset();
                t.expect(admittedBudget->used() == expectedOwnerBytes,
                         "assigned GEODATA keeps text-owner charges after copy reset");
                assigned.reset();
                t.expect(admittedBudget->used() == 0u,
                         "final GEODATA reset releases all retained text owners");
            }

            ExposedGeoData underBudget;
            std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
            const bool underCap = exactCap != 0u
                && !parseRecords(records, exactCap - 1u, &underBudget,
                                 &underBudgetLedger);
            const bool preserved = underBudget.m_coordinateSystemDefinition
                    == coordinateDefinition
                && underBudget.m_geoRssTag == rssTag
                && underBudget.m_observationFromTag == observationFrom
                && underBudget.m_observationToTag == observationTo
                && underBudget.m_observationCoverageTag.empty()
                && (!legacy
                    || (underBudget.m_legacy.m_coordinateSystemDescription
                            == legacyDescription
                        && underBudget.m_legacy.m_coordinateSystemDatum
                            == legacyDatum));
            t.expect(underCap && preserved && underBudgetLedger != nullptr
                         && underBudgetLedger->exceeded()
                         && underBudgetLedger->used() == priorOwnerBytes,
                     "one-byte-under GEODATA budget refuses coverage before publication");
            if (underBudgetLedger != nullptr) {
                underBudget.reset();
                t.expect(underBudgetLedger->used() == 0u,
                         "rejected GEODATA parse releases prior text owners on reset");
            }
        }
    }
}

void testDxfClassParserRetainedTextBudget(TestContext& t) {
    const std::string recNameA = "REC_" + std::string(1024u, 'R');
    const std::string classNameA = "CLASS_" + std::string(2048u, 'C');
    const std::string appNameA = "APP_" + std::string(512u, 'A');
    const std::string recNameB = "REC_" + std::string(256u, 'S');
    const std::string classNameB = "CLASS_" + std::string(256u, 'D');
    const std::string appNameB = "APP_" + std::string(256u, 'B');
    const auto classRecord = [](const std::string& recName,
                                const std::string& className,
                                const std::string& appName) {
        return "0\nCLASS\n1\n" + recName + "\n2\n" + className
            + "\n3\n" + appName
            + "\n90\n498\n280\n0\n281\n0\n91\n1\n";
    };
    const std::string drawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nCLASSES\n"
        + classRecord(recNameA, classNameA, appNameA)
        + classRecord(recNameB, classNameB, appNameB)
        + "0\nENDSEC\n0\nEOF\n";
    const auto expect = [&t](bool condition, const char* detail) {
        const std::string label = std::string("DXF CLASSES retained-text ")
            + detail;
        t.expect(condition, label.c_str());
    };

    const auto readMatches = [&](std::size_t limit,
                                 DxfClassReadCapture& capture,
                                 dxfRW& codec) {
        codec.setDxfReadRetainedByteBudget(limit);
        std::string input = drawing;
        return codec.readAscii(&capture, false, input)
            && capture.classes.size() == 2u
            && capture.classes[0].recName == recNameA
            && capture.classes[0].className == classNameA
            && capture.classes[0].appName == appNameA
            && capture.classes[1].recName == recNameB
            && capture.classes[1].className == classNameB
            && capture.classes[1].appName == appNameB;
    };
    const auto succeeds = [&](std::size_t limit) {
        dxfRW codec(nullptr);
        DxfClassReadCapture capture;
        return readMatches(limit, capture, codec);
    };

    std::size_t low = 0u;
    std::size_t high = drawing.size() * 8u + 4096u;
    expect(succeeds(high), "generated two-row section parses with ample budget");
    if (!succeeds(high))
        return;
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (succeeds(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactBudget = low;
    expect(exactBudget > recNameA.size() + classNameA.size() + appNameA.size()
                           + recNameB.size() + classNameB.size() + appNameB.size(),
           "exact section budget includes parser record overhead");

    dxfRW codec(nullptr);
    DxfClassReadCapture capture;
    const bool refused = exactBudget != 0u
        && !readMatches(exactBudget - 1u, capture, codec);
    const DRW_OperationDiagnostic diagnostic = codec.getLastDiagnostic();
    expect(refused && capture.classes.empty(),
           "one-byte-under limit refuses before publishing any staged class");
    expect(diagnostic.cause == DRW::OperationCause::ResourceLimit
               && diagnostic.code == "dxf-retained-byte-budget",
           "class-text exhaustion reports the retained-byte resource diagnostic");
    expect(readMatches(exactBudget, capture, codec),
           "same-facade exact-budget retry publishes both complete classes");
}

void testDxfBlockRecordParserRetainedBudget(TestContext& t) {
    const std::string nameA = "MODEL_" + std::string(128u, 'M');
    const std::string nameB = "PAPER_" + std::string(96u, 'P');
    const std::string previewHexA(32u * 1024u, 'A');
    const std::string previewHexB(96u, 'B');
    const std::vector<std::uint8_t> previewA(previewHexA.size() / 2u, 0xAAu);
    const std::vector<std::uint8_t> previewB(48u, 0xBBu);
    const std::vector<std::uint32_t> insertsA {0x30u, 0x31u};
    const std::vector<std::uint32_t> insertsB {0x32u};
    const std::string longUnknownApplicationMarker(32u * 1024u, 'U');
    const std::string unknownApplicationGroup =
        "102\n{" + longUnknownApplicationMarker
        + "\n1\nignored-value\n2\nspoofed-name\n5\nFFFF\n330\nDEAD\n"
          "70\n24\n280\n0\n281\n1\n340\nABCD\n310\nFFFF\n102\n}\n";
    const auto previewGroups = [](const std::string& hex) {
        constexpr std::size_t MaxHexChars = 254u;
        std::string groups;
        for (std::size_t offset = 0; offset < hex.size();
             offset += MaxHexChars) {
            const std::size_t chunkSize = std::min(
                MaxHexChars, hex.size() - offset);
            groups.append("310\n");
            groups.append(hex, offset, chunkSize);
            groups.push_back('\n');
        }
        return groups;
    };
    const auto blockRecord = [&previewGroups](
            const std::string& handle, const std::string& name,
            const std::string& previewHex, const std::string& insertGroups) {
        return "0\nBLOCK_RECORD\n5\n" + handle
            + "\n330\n1\n100\nAcDbSymbolTableRecord\n"
              "100\nAcDbBlockTableRecord\n2\n" + name
            + "\n70\n0\n280\n1\n281\n0\n340\n20\n"
            + previewGroups(previewHex) + insertGroups;
    };
    const std::string drawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n0\nENDSEC\n"
        "0\nSECTION\n2\nTABLES\n0\nTABLE\n2\nBLOCK_RECORD\n70\n2\n"
        + blockRecord("10", nameA, previewHexA,
                      "102\n{BLKREFS\n331\n30\n331\n31\n102\n}\n"
                          + unknownApplicationGroup)
        + blockRecord("11", nameB, previewHexB,
                      "102\n{BLKREFS\n331\n32\n102\n}\n")
        + "0\nENDTAB\n0\nENDSEC\n0\nEOF\n";

    struct Attempt {
        bool read {false};
        std::vector<DRW_Block_Record> records;
        std::string contextNameA;
        std::string contextNameB;
        std::vector<std::uint8_t> contextPreviewA;
        std::vector<std::uint8_t> contextPreviewB;
        std::vector<std::uint32_t> contextInsertsA;
        std::vector<std::uint32_t> contextInsertsB;
        std::shared_ptr<DxfReadRetainedBudget> budget;
        DRW_OperationDiagnostic diagnostic;
    };
    const auto run = [&drawing](std::size_t limit) {
        dxfRW codec(nullptr);
        codec.setDxfReadRetainedByteBudget(limit);
        BlockRecordReadCapture capture;
        std::string input = drawing;
        Attempt attempt;
        attempt.read = codec.readAscii(&capture, false, input);
        attempt.records = capture.records;
        attempt.contextNameA =
            codec.getReadingContext()->resolveBlockRecordName(0x10u);
        attempt.contextNameB =
            codec.getReadingContext()->resolveBlockRecordName(0x11u);
        attempt.contextPreviewA =
            codec.getReadingContext()->resolveBlockRecordPreview(0x10u);
        attempt.contextPreviewB =
            codec.getReadingContext()->resolveBlockRecordPreview(0x11u);
        attempt.contextInsertsA =
            codec.getReadingContext()->resolveBlockRecordInsertHandles(0x10u);
        attempt.contextInsertsB =
            codec.getReadingContext()->resolveBlockRecordInsertHandles(0x11u);
        attempt.budget = codec.m_activeDxfReadRetainedBudget;
        attempt.diagnostic = codec.getLastDiagnostic();
        return attempt;
    };

    const Attempt generous = run(drawing.size() * 8u + 4096u);
    t.expect(generous.read && generous.records.size() == 2u,
             "generated two-row BLOCK_RECORD drawing parses with ample retained budget");
    if (!generous.read || generous.records.size() != 2u)
        return;

    std::size_t low = 0u;
    std::size_t high = drawing.size() * 8u + 4096u;
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (run(middle).read)
            high = middle;
        else
            low = middle + 1u;
    }
    const Attempt exact = run(low);
    const std::size_t primaryOwnerBytes = nameA.size() + nameB.size()
        + previewA.size() + previewB.size()
        + (insertsA.size() + insertsB.size()) * sizeof(std::uint32_t);
    t.expect(exact.read && exact.records.size() == 2u
                 && exact.records[0].name == nameA
                 && exact.records[1].name == nameB
                 && exact.records[0].previewData == previewA
                 && exact.records[1].previewData == previewB
                 && exact.records[0].insertHandles == insertsA
                 && exact.records[1].insertHandles == insertsB,
             "staged BLOCK_RECORD callbacks retain both names, previews, and INSERT handles");
    t.expect(exact.contextNameA == nameA && exact.contextNameB == nameB
                 && exact.contextPreviewA == previewA
                 && exact.contextPreviewB == previewB
                 && exact.contextInsertsA == insertsA
                 && exact.contextInsertsB == insertsB,
             "parsing context receives complete BLOCK_RECORD projections");
    t.expect(exact.budget != nullptr
                 && exact.budget->used() == primaryOwnerBytes * 2u,
             "exact retained budget charges public and context-owned BLOCK_RECORD payloads once each");

    dxfRW retryCodec(nullptr);
    BlockRecordReadCapture retryCapture;
    retryCodec.setDxfReadRetainedByteBudget(low == 0u ? 0u : low - 1u);
    std::string underInput = drawing;
    const bool refused = low != 0u
        && !retryCodec.readAscii(&retryCapture, false, underInput);
    const bool noPublication = retryCapture.records.empty()
        && retryCodec.getReadingContext()->blockRecordMap.empty();
    t.expect(refused && noPublication
                 && retryCodec.getLastDiagnostic().cause
                        == DRW::OperationCause::ResourceLimit
                 && retryCodec.getLastDiagnostic().code
                        == "dxf-retained-byte-budget",
             "one-byte-under BLOCK_RECORD budget refuses before callbacks or context publication");
    retryCodec.setDxfReadRetainedByteBudget(low);
    std::string retryInput = drawing;
    const bool retried = retryCodec.readAscii(&retryCapture, false, retryInput);
    t.expect(retried && retryCapture.records.size() == 2u
                 && retryCodec.getReadingContext()
                        ->resolveBlockRecordName(0x10u) == nameA
                 && retryCodec.getReadingContext()
                        ->resolveBlockRecordName(0x11u) == nameB,
             "same-facade exact-budget retry publishes both BLOCK_RECORDs and resolves their handles");
}

void testDxfSectionTextOwnerBudget(TestContext& t) {
    const std::string firstDestination = "SECTION_DESTINATION_OLD";
    const std::string replacementDestination(48u, 'D');
    const std::string secondDestination(56u, 'F');
    const std::string plotStyle(64u, 'P');
    const std::string hatchPattern(72u, 'H');
    const std::string lineType(80u, 'T');
    const std::string layer(2048u, 'L');
    const std::size_t priorOwnerBytes = firstDestination.size()
        + replacementDestination.size() + secondDestination.size()
        + plotStyle.size() + hatchPattern.size() + lineType.size();
    const std::size_t expectedOwnerBytes = priorOwnerBytes + layer.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedSectionTextOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated SECTION_SETTINGS text-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            ExposedSection* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedSection section;
            section.m_kind = DRW_Section::Settings;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!section.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = section;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedSection admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        const bool retained = exact && admittedBudget != nullptr
            && admitted.m_destinationFile == firstDestination
            && admitted.m_types.size() == 2u
            && admitted.m_types[0].m_destinationFile
                == replacementDestination
            && admitted.m_types[1].m_destinationFile == secondDestination
            && admitted.m_types[1].m_geometry.size() == 1u
            && admitted.m_types[1].m_geometry[0].m_plotStyle == plotStyle
            && admitted.m_types[1].m_geometry[0].m_hatchPattern
                == hatchPattern
            && admitted.m_types[1].m_geometry[0].m_lineType == lineType
            && admitted.m_types[1].m_geometry[0].m_layer == layer
            && admittedBudget->used() == expectedOwnerBytes;
        t.expect(retained,
                 "SECTION_SETTINGS charges mirrored/replaced destinations and nested geometry strings exactly");

        if (retained) {
            ExposedSection copied(admitted);
            ExposedSection assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.m_types[1].m_geometry[0].m_layer == layer
                         && assigned.m_destinationFile == firstDestination,
                     "SECTION_SETTINGS text lease survives copy/assignment after source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned SECTION_SETTINGS retains nested text charges after copy reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final SECTION_SETTINGS reset releases all retained text owners");
        }

        ExposedSection underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        const bool preserved = underBudget.m_destinationFile
                == firstDestination
            && underBudget.m_types.size() == 2u
            && underBudget.m_types[0].m_destinationFile
                == replacementDestination
            && underBudget.m_types[1].m_geometry.size() == 1u
            && underBudget.m_types[1].m_geometry[0].m_lineType == lineType
            && underBudget.m_types[1].m_geometry[0].m_layer.empty();
        t.expect(underCap && preserved && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under SECTION_SETTINGS budget refuses the final layer before publication");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected SECTION_SETTINGS parse releases prior text owners on reset");
        }
    }
}

bool modelDocViewStyleHatchMatches(const DRW_DetailViewStyle&,
                                   const std::string&) {
    return true;
}

bool modelDocViewStyleHatchMatches(const DRW_SectionViewStyle& style,
                                   const std::string& expected) {
    return style.m_hatchPattern == expected;
}

bool modelDocViewStyleFinalTextEmpty(const DRW_DetailViewStyle& style) {
    return style.m_viewLabelPattern.empty();
}

bool modelDocViewStyleFinalTextEmpty(const DRW_SectionViewStyle& style) {
    return style.m_hatchPattern.empty();
}

template <typename Style>
void testDxfModelDocViewStyleTextOwnerBudgetCase(TestContext& t,
                                                  bool sectionStyle) {
    const std::string description(72u, 'D');
    const std::string displayName(88u, 'N');
    const std::string excludeCharacters(96u, 'E');
    const std::string labelPattern(104u, 'L');
    const std::string hatchPattern(1024u, 'H');
    const std::size_t priorOwnerBytes = description.size() + displayName.size()
        + excludeCharacters.size()
        + (sectionStyle ? labelPattern.size() : 0u);
    const std::size_t expectedOwnerBytes = priorOwnerBytes
        + (sectionStyle ? hatchPattern.size() : labelPattern.size());

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedModelDocViewStyleTextOwnerBudgetWire(binary, sectionStyle);
        t.expect(!records.empty(),
                 "generated model-document view-style text-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            Style* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            Style style;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!style.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = style;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        Style admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        const bool retained = exact && admittedBudget != nullptr
            && admitted.m_modelDoc.m_description == description
            && admitted.m_modelDoc.m_displayName == displayName
            && admitted.m_identifierExcludeCharacters == excludeCharacters
            && admitted.m_viewLabelPattern == labelPattern
            && modelDocViewStyleHatchMatches(admitted, hatchPattern)
            && admittedBudget->used() == expectedOwnerBytes;
        t.expect(retained,
                 "model-document and view-style text fields retain only live owner bytes");

        if (retained) {
            Style copied(admitted);
            Style assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.m_modelDoc.m_displayName == displayName
                         && assigned.m_identifierExcludeCharacters
                                == excludeCharacters,
                     "view-style text lease survives copy/assignment after source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned view style retains owner charges after copy reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final view-style reset releases every retained text owner");
        }

        Style underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        const bool finalTextEmpty = modelDocViewStyleFinalTextEmpty(underBudget);
        const bool preserved = underBudget.m_modelDoc.m_description
                == description
            && underBudget.m_modelDoc.m_displayName == displayName
            && underBudget.m_identifierExcludeCharacters == excludeCharacters
            && (sectionStyle
                    ? underBudget.m_viewLabelPattern == labelPattern
                    : underBudget.m_viewLabelPattern.empty());
        t.expect(underCap && preserved && finalTextEmpty
                     && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under view-style budget refuses the final pattern before publication");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected view-style parse releases prior text owners on reset");
        }
    }
}

void testDxfModelDocViewStyleTextOwnerBudget(TestContext& t) {
    testDxfModelDocViewStyleTextOwnerBudgetCase<ExposedDetailViewStyle>(
        t, false);
    testDxfModelDocViewStyleTextOwnerBudgetCase<ExposedSectionViewStyle>(
        t, true);
}

template <class Style>
void testDxfViewStyleSubclassMarkerBudgetCase(TestContext& t,
                                              bool sectionStyle) {
    for (const bool binary : {false, true}) {
        const std::string records =
            generatedViewStyleSubclassMarkerWire(binary, sectionStyle);
        t.expect(!records.empty(),
                 "generated view-style subclass-marker records are writable");
        if (records.empty())
            continue;

        std::istringstream input(records, std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        auto budget = std::make_shared<DxfReadRetainedBudget>(1u << 20u);
        reader->setRetainedByteBudget(budget);
        Style style;
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!style.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        const bool routed = style.m_modelDoc.m_modelDocClassVersion == 11u
            && style.m_classVersion == 22u && style.flags == 0x1234;
        t.expect(parsed && !budget->exceeded(),
                 "long view-style subclass markers parse within their transient record-text bound");
        t.expect(budget->used() == 0u,
                 "view-style subclass markers retain no string-owner bytes");
        t.expect(routed,
                 "unknown view-style subclass marker does not disturb known-state routing");
    }
}

void testDxfViewStyleSubclassMarkerBudget(TestContext& t) {
    testDxfViewStyleSubclassMarkerBudgetCase<ExposedDetailViewStyle>(
        t, false);
    testDxfViewStyleSubclassMarkerBudgetCase<ExposedSectionViewStyle>(
        t, true);
}

void testDxfMLineStyleLinetypeOwnerBudget(TestContext& t) {
    const std::string firstLinetype = "CONTINUOUS";
    const std::string finalLinetype(2048u, 'M');
    const std::size_t priorOwnerBytes = firstLinetype.size();
    const std::size_t expectedOwnerBytes =
        priorOwnerBytes + finalLinetype.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedMLineStyleLinetypeOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated MLINESTYLE linetype-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            ExposedMLineStyle* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedMLineStyle style;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!style.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = style;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedMLineStyle admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        const bool retained = exact && admittedBudget != nullptr
            && admitted.validateDxfRecord()
            && admitted.elements.size() == 2u
            && admitted.elements[0].linetype == firstLinetype
            && admitted.elements[1].linetype == finalLinetype
            && admittedBudget->used() == expectedOwnerBytes;
        t.expect(retained,
                 "MLINESTYLE accounts each retained element linetype by its owner");

        if (retained) {
            ExposedMLineStyle copied(admitted);
            ExposedMLineStyle assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.elements[1].linetype == finalLinetype
                         && assigned.elements[0].linetype == firstLinetype,
                     "MLINESTYLE element text lease survives copy/assignment after source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned MLINESTYLE retains element text charges after copy reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final MLINESTYLE reset releases every element linetype charge");
        }

        ExposedMLineStyle underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        const bool preserved = underBudget.elements.size() == 2u
            && underBudget.elements[0].linetype == firstLinetype
            && underBudget.elements[1].linetype.empty()
            && underBudget.elements[1].offset == -0.5
            && underBudget.validateDxfRecord() == false;
        t.expect(underCap && preserved && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under MLINESTYLE budget rejects the final linetype before publication");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected MLINESTYLE parse releases earlier element text owners on reset");
        }
    }
}

void testDxfXRecordStringOwnerBudget(TestContext& t) {
    const std::string firstText(128u, 'X');
    const std::string finalText(2048u, 'R');
    const std::size_t priorOwnerBytes = 2u * firstText.size();
    const std::size_t expectedOwnerBytes = priorOwnerBytes
        + 2u * finalText.size();

    for (const bool binary : {false, true}) for (const int finalCode : {1,103,104,106,107,108,109}) {
        const std::string records = generatedXRecordStringOwnerBudgetWire(binary,finalCode);
        t.expect(!records.empty(),
                 "generated XRECORD string-owner records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            ExposedXRecord* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedXRecord record;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!record.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = record;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedXRecord admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        const bool retained = exact && admittedBudget != nullptr
            && admitted.m_values.size() == 2u
            && admitted.m_dataEntries.size() == 2u
            && admitted.m_values[0].type() == DRW_Variant::STRING
            && admitted.m_values[0].code() == 100
            && std::string(admitted.m_values[0].c_str()) == firstText
            && std::string(admitted.m_dataEntries[0].c_str()) == firstText
            && admitted.m_values[1].code() == finalCode
            && admitted.m_dataEntries[1].code() == finalCode
            && std::string(admitted.m_values[1].c_str()) == finalText
            && std::string(admitted.m_dataEntries[1].c_str()) == finalText
            && admittedBudget->used() == expectedOwnerBytes;
        t.expect(retained,
                 "XRECORD accounts both compatibility and ordered string owners");

        if (retained) {
            ExposedXRecord copied(admitted);
            ExposedXRecord assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && std::string(copied.m_dataEntries[1].c_str())
                                == finalText
                         && std::string(assigned.m_values[0].c_str())
                                == firstText,
                     "XRECORD text lease survives copy/assignment after source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned XRECORD retains mirrored strings after copy reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final XRECORD reset releases all mirrored string charges");
        }

        ExposedXRecord underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        const bool preserved = underBudget.m_values.size() == 1u
            && underBudget.m_dataEntries.size() == 1u
            && std::string(underBudget.m_values[0].c_str()) == firstText
            && std::string(underBudget.m_dataEntries[0].c_str()) == firstText;
        t.expect(underCap && preserved && underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded()
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under XRECORD budget refuses the final mirrored string before publication");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected XRECORD parse releases earlier mirrored string owners on reset");
        }
    }
}

void testDxfDbColorBookNameOwnerBudget(TestContext& t) {
    const std::string previousBook = "Old";
    const std::string previousName = "Prev";
    const std::string finalBook = "ColorBook";
    const std::string finalName = "ColorEntry";
    const std::size_t priorOwnerBytes =
        previousBook.size() + previousName.size();
    const std::size_t expectedOwnerBytes = finalBook.size() + finalName.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedDbColorBookNameOwnerBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated DBCOLOR book/name records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            ExposedDbColor* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedDbColor color;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!color.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = color;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        const std::vector<std::pair<std::string,
                                    std::pair<std::string, std::string>>>
            splitCases = {
                {"PlainName", {"", "PlainName"}},
                {"$OnlyName", {"", "OnlyName"}},
                {"OnlyBook$", {"OnlyBook", ""}},
                {"First$Second$Third", {"First", "Second$Third"}},
                {"$", {"", ""}}};
        for (const auto& splitCase : splitCases) {
            const std::string edgeRecords =
                generatedDbColorBookNameOwnerBudgetWire(
                    binary, splitCase.first);
            const std::size_t expectedBytes = splitCase.second.first.size()
                + splitCase.second.second.size();
            ExposedDbColor edgeColor;
            std::shared_ptr<DxfReadRetainedBudget> edgeBudget;
            const bool edgeParsed = parseRecords(
                edgeRecords, edgeRecords.size() * 16u + 4096u, &edgeColor,
                &edgeBudget);
            t.expect(edgeParsed && edgeColor.bookName == splitCase.second.first
                         && edgeColor.name == splitCase.second.second
                         && edgeColor.hasDxfColorIndex()
                         && edgeBudget != nullptr
                         && edgeBudget->used() == expectedBytes,
                     "DBCOLOR in-place group-430 split preserves separator edge semantics and exact owner bytes");
            edgeColor.reset();
            t.expect(edgeBudget != nullptr && edgeBudget->used() == 0u,
                     "DBCOLOR edge-case split releases its retained-byte lease on reset");
        }

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedDbColor admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        const bool retained = exact && admittedBudget != nullptr
            && admitted.bookName == finalBook
            && admitted.name == finalName
            && admitted.hasDxfColorIndex()
            && admittedBudget->used() == expectedOwnerBytes;
        t.expect(retained,
                 "DBCOLOR accounts both strings split from group 430");

        if (retained) {
            ExposedDbColor copied(admitted);
            ExposedDbColor assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.bookName == finalBook
                         && copied.name == finalName
                         && copied.hasDxfColorIndex()
                         && assigned.bookName == finalBook
                         && assigned.name == finalName
                         && assigned.hasDxfColorIndex()
                         && !admitted.hasDxfColorIndex(),
                     "DBCOLOR split-string lease survives copy/assignment and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned DBCOLOR keeps both split-string owners live");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final DBCOLOR reset releases both split-string charges");
        }

        ExposedDbColor underBudget;
        std::shared_ptr<DxfReadRetainedBudget> underBudgetLedger;
        const bool underCap = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &underBudget,
                             &underBudgetLedger);
        const bool preserved = underBudget.bookName == previousBook
            && underBudget.name == previousName
            && underBudget.hasDxfColorIndex();
        t.expect(underCap,
                 "one-byte-under DBCOLOR budget refuses the replacement");
        t.expect(preserved,
                 "one-byte-under DBCOLOR refusal preserves both prior strings");
        t.expect(underBudgetLedger != nullptr
                     && underBudgetLedger->exceeded(),
                 "one-byte-under DBCOLOR refusal marks the budget exceeded");
        t.expect(underBudgetLedger != nullptr
                     && underBudgetLedger->used() == priorOwnerBytes,
                 "one-byte-under DBCOLOR refusal restores the prior owner charge");
        if (underBudgetLedger != nullptr) {
            underBudget.reset();
            t.expect(underBudgetLedger->used() == 0u,
                     "rejected DBCOLOR replacement releases prior split-string owners on reset");
        }
    }
}

void testDxfNavisworksPathOwnerBudget(TestContext& t) {
    const std::string oldPath = "old-model.nwd";
    const std::string path(256u, 'N');
    const std::string sentinelPath = "SENTINEL_MODEL.nwd";

    for (const bool binary : {false, true}) {
        const std::string records = generatedNavisworksPathBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated NAVISWORKSMODELDEF path records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_NavisworksModelDef* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedNavisworksModelDef definition;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!definition.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = definition;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedNavisworksModelDef admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.m_path == path
                     && admittedBudget->used() == path.size(),
                 "NAVISWORKSMODELDEF path replacement retains only current logical bytes");
        if (exact) {
            ExposedNavisworksModelDef copied(admitted);
            ExposedNavisworksModelDef assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == path.size()
                         && copied.m_path == path
                         && assigned.m_path == path,
                     "NAVISWORKSMODELDEF path lease survives copy/assignment after source reset");
            copied.reset();
            t.expect(admittedBudget->used() == path.size(),
                     "assigned NAVISWORKSMODELDEF keeps its path charge after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final NAVISWORKSMODELDEF reset releases the path charge");
        }

        ExposedNavisworksModelDef rejected;
        std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
        const bool under = exactCap != 0u
            && !parseRecords(records, exactCap - 1u, &rejected,
                             &rejectedBudget);
        t.expect(under && rejectedBudget != nullptr
                     && rejectedBudget->exceeded()
                     && rejected.m_path == oldPath
                     && rejectedBudget->used() == oldPath.size(),
                 "one-byte-under NAVISWORKSMODELDEF path replacement preserves previous value and charge");
        if (rejectedBudget != nullptr) {
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected NAVISWORKSMODELDEF reset releases prior path charge");
        }

        const std::string drawing =
            generatedNavisworksPathBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated NAVISWORKSMODELDEF OBJECTS drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-navisworks-path-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "binary NAVISWORKSMODELDEF source uses temporary storage");
            output.close();
        }
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                if (!path.empty()) {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            }
        } cleanup{binaryPath};

        const auto fullReadSucceeds = [&](std::size_t limit) {
            const std::string source = binaryPath.string();
            dxfRW codec(binary ? source.c_str() : nullptr);
            codec.setDxfReadRetainedByteBudget(limit);
            NavisworksModelDefBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].m_path == path
                && capture.values[1].m_path == sentinelPath;
        };
        low = 0u;
        high = drawing.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (fullReadSucceeds(middle))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t facadeExactCap = low;

        const std::string source = binaryPath.string();
        dxfRW codec(binary ? source.c_str() : nullptr);
        NavisworksModelDefBudgetCapture capture;
        codec.setDxfReadRetainedByteBudget(facadeExactCap - 1u);
        bool refused = false;
        if (binary) {
            refused = !codec.read(&capture, false);
        } else {
            std::string content = drawing;
            refused = !codec.readAscii(&capture, false, content);
        }
        const std::size_t callbacksAfterRefusal = capture.values.size();
        const bool resourceDiagnostic = codec.getLastDiagnostic().cause
                == DRW::OperationCause::ResourceLimit
            && codec.getLastDiagnostic().code == "dxf-retained-byte-budget";

        codec.setDxfReadRetainedByteBudget(facadeExactCap);
        bool retried = false;
        if (binary) {
            retried = codec.read(&capture, false);
        } else {
            std::string content = drawing;
            retried = codec.readAscii(&capture, false, content);
        }
        t.expect(refused && callbacksAfterRefusal == 0u,
                 "under-cap NAVISWORKSMODELDEF input is refused before callbacks");
        t.expect(resourceDiagnostic,
                 "NAVISWORKSMODELDEF retained-byte refusal reports its resource diagnostic");
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].m_path == path
                     && capture.values[1].m_path == sentinelPath,
                 "same-facade exact-budget retry recovers NAVISWORKSMODELDEF and sentinel");
    }
}

void testDxfPlotSettingsTextOwnerBudget(TestContext& t) {
    const std::string pageSetupName = "page setup";
    const std::string printerConfig = "printer configuration";
    const std::string paperSize = "ISO_A4";
    const std::string plotViewName = "model view";
    const std::string currentStyleSheet(256u, 'S');
    const std::size_t expectedOwnerBytes = pageSetupName.size()
        + printerConfig.size() + paperSize.size() + plotViewName.size()
        + currentStyleSheet.size();

    for (const bool binary : {false, true}) {
        const std::string records = generatedPlotSettingsTextBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated PLOTSETTINGS text records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_PlotSettings* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedPlotSettings settings;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!settings.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = settings;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedPlotSettings admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.pageSetupName == pageSetupName
                     && admitted.printerConfig == printerConfig
                     && admitted.paperSize == paperSize
                     && admitted.plotViewName == plotViewName
                     && admitted.currentStyleSheet == currentStyleSheet
                     && admittedBudget->used() == expectedOwnerBytes,
                 "all five PLOTSETTINGS DXF text fields retain only their live logical bytes");

        if (exact) {
            DRW_PlotSettings copied(admitted);
            DRW_PlotSettings assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.currentStyleSheet == currentStyleSheet
                         && assigned.currentStyleSheet == currentStyleSheet,
                     "PLOTSETTINGS text lease survives copy construction, assignment, and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned PLOTSETTINGS keeps the retained text charge after sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final PLOTSETTINGS reset releases its retained text lease");
        }

        if (exactCap != 0u) {
            ExposedPlotSettings rejected;
            std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
            const bool under = parseRecords(records, exactCap - 1u, &rejected,
                                            &rejectedBudget);
            const std::size_t precedingBytes = pageSetupName.size()
                + printerConfig.size() + paperSize.size() + plotViewName.size()
                + std::string("old").size();
            t.expect(!under && rejectedBudget != nullptr
                         && rejectedBudget->exceeded()
                         && rejected.pageSetupName == pageSetupName
                         && rejected.printerConfig == printerConfig
                         && rejected.paperSize == paperSize
                         && rejected.plotViewName == plotViewName
                         && rejected.currentStyleSheet == "old"
                         && rejectedBudget->used() == precedingBytes,
                     "one-byte-under PLOTSETTINGS replacement preserves the prior final field and all five live charges");
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected PLOTSETTINGS text replacement releases its prior lease on reset");
        }
    }
}

void testDxfLayoutPlotSettingsTextOwnerBudget(TestContext& t) {
    const std::string pageSetupName = "page setup";
    const std::string printerConfig = "printer configuration";
    const std::string paperSize = "ISO_A4";
    const std::string plotViewName = "model view";
    const std::string currentStyleSheet(256u, 'L');
    const std::string layoutName(1024u, 'N');
    const std::size_t expectedOwnerBytes = pageSetupName.size()
        + printerConfig.size() + paperSize.size() + plotViewName.size()
        + currentStyleSheet.size() + layoutName.size();

    for (const bool binary : {false, true}) {
        const std::string records =
            generatedLayoutPlotSettingsTextBudgetWire(binary);
        t.expect(!records.empty(),
                 "generated LAYOUT plot-prefix text records are writable");
        if (records.empty())
            continue;

        const auto parseRecords = [binary](
            const std::string& sourceRecords, std::size_t limit,
            DRW_Layout* output,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget) {
            std::istringstream input(sourceRecords,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            ExposedLayout layout;
            bool parsed = true;
            int code = 0;
            while (reader->readRec(&code)) {
                if (!layout.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
            parsed = parsed && !budget->exceeded();
            if (output != nullptr)
                *output = layout;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed;
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecords(records, middle, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;

        ExposedLayout admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        const bool exact = parseRecords(records, exactCap, &admitted,
                                        &admittedBudget);
        t.expect(exact && admittedBudget != nullptr
                     && admitted.pageSetupName == pageSetupName
                     && admitted.printerConfig == printerConfig
                     && admitted.paperSize == paperSize
                     && admitted.plotViewName == plotViewName
                     && admitted.currentStyleSheet == currentStyleSheet
                     && admitted.name == layoutName
                     && admittedBudget->used() == expectedOwnerBytes,
                 "LAYOUT charges five plot-prefix strings and subclassed name at their exact live lengths");

        if (exact) {
            DRW_Layout copied(admitted);
            DRW_Layout assigned;
            assigned = admitted;
            admitted.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes
                         && copied.name == layoutName
                         && assigned.currentStyleSheet == currentStyleSheet,
                     "LAYOUT retained text lease survives copy, assignment, and source reset");
            copied.reset();
            t.expect(admittedBudget->used() == expectedOwnerBytes,
                     "assigned LAYOUT retains charge after copied sibling reset");
            assigned.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final LAYOUT reset releases the embedded plot/name lease");
        }

        if (exactCap != 0u) {
            ExposedLayout rejected;
            std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
            const bool under = parseRecords(records, exactCap - 1u,
                                            &rejected, &rejectedBudget);
            const std::size_t precedingBytes = pageSetupName.size()
                + printerConfig.size() + paperSize.size() + plotViewName.size()
                + currentStyleSheet.size() + std::string("old").size();
            t.expect(!under && rejectedBudget != nullptr
                         && rejectedBudget->exceeded()
                         && rejected.pageSetupName == pageSetupName
                         && rejected.printerConfig == printerConfig
                         && rejected.paperSize == paperSize
                         && rejected.plotViewName == plotViewName
                         && rejected.currentStyleSheet == currentStyleSheet
                         && rejected.name == "old"
                         && rejectedBudget->used() == precedingBytes,
                     "one-byte-under LAYOUT name replacement preserves prior subclass value and all live field charges");
            rejected.reset();
            t.expect(rejectedBudget->used() == 0u,
                     "rejected LAYOUT text replacement releases retained lease on reset");
        }

        const std::string drawing =
            generatedLayoutPlotSettingsTextBudgetWire(binary, true);
        t.expect(!drawing.empty(),
                 "generated full LAYOUT OBJECTS drawing is writable");
        if (drawing.empty())
            continue;

        std::filesystem::path binaryPath;
        if (binary) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-layout-retained-owner-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath, std::ios::binary);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "generated Binary LAYOUT drawing is written to temporary storage");
        }
        struct LayoutScratchCleanup {
            std::filesystem::path path;
            ~LayoutScratchCleanup() {
                if (!path.empty()) {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            }
        } cleanup {binaryPath};
        const std::string filename = binaryPath.string();

        const auto fullReadSucceeds = [&](std::size_t limit) {
            dxfRW codec(binary ? filename.c_str() : nullptr);
            codec.setDxfReadRetainedByteBudget(limit);
            LayoutBudgetCapture capture;
            bool read = false;
            if (binary) {
                read = codec.read(&capture, false);
            } else {
                std::string content = drawing;
                read = codec.readAscii(&capture, false, content);
            }
            return read && capture.values.size() == 2u
                && capture.values[0].pageSetupName == pageSetupName
                && capture.values[0].printerConfig == printerConfig
                && capture.values[0].paperSize == paperSize
                && capture.values[0].plotViewName == plotViewName
                && capture.values[0].currentStyleSheet == currentStyleSheet
                && capture.values[0].name == layoutName
                && capture.values[1].name == "SENTINEL_LAYOUT";
        };
        std::size_t facadeLow = 0u;
        std::size_t facadeHigh = drawing.size() * 16u + 8192u;
        while (facadeLow < facadeHigh) {
            const std::size_t middle = facadeLow
                + (facadeHigh - facadeLow) / 2u;
            if (fullReadSucceeds(middle))
                facadeHigh = middle;
            else
                facadeLow = middle + 1u;
        }
        const std::size_t facadeExactCap = facadeLow;
        t.expect(facadeExactCap != 0u && fullReadSucceeds(facadeExactCap),
                 "full ASCII/Binary LAYOUT read has a measured exact retained-byte cap");
        if (facadeExactCap == 0u)
            continue;

        dxfRW codec(binary ? filename.c_str() : nullptr);
        LayoutBudgetCapture capture;
        codec.setDxfReadRetainedByteBudget(facadeExactCap - 1u);
        bool refused = false;
        if (binary) {
            refused = !codec.read(&capture, false);
        } else {
            std::string content = drawing;
            refused = !codec.readAscii(&capture, false, content);
        }
        const bool resourceDiagnostic = codec.getLastDiagnostic().cause
                == DRW::OperationCause::ResourceLimit
            && codec.getLastDiagnostic().code == "dxf-retained-byte-budget";
        t.expect(refused && capture.values.empty(),
                 "under-budget full LAYOUT read refuses before publishing either layout callback");
        t.expect(resourceDiagnostic,
                 "full LAYOUT retained-byte refusal reports its resource diagnostic");

        codec.setDxfReadRetainedByteBudget(facadeExactCap);
        bool retried = false;
        if (binary) {
            retried = codec.read(&capture, false);
        } else {
            std::string content = drawing;
            retried = codec.readAscii(&capture, false, content);
        }
        t.expect(retried && capture.values.size() == 2u
                     && capture.values[0].name == layoutName
                     && capture.values[0].currentStyleSheet == currentStyleSheet
                     && capture.values[1].name == "SENTINEL_LAYOUT",
                 "same-facade exact-budget retry publishes the LAYOUT and following sentinel");
    }
}

void testDxfTextStyleOwnerBudget(TestContext& t) {
    class TextParseProbe final : public DRW_Text {
    public:
        using DRW_Text::parseCode;
        using DRW_Text::resetDwgState;
    };

    const std::string source = "7\nOLD\n7\nSTYLE\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(38u);
        TextParseProbe text;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!text.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && text.style == "STYLE" && budget->used() == 5u,
                 "TEXT style replacement fits the exact peak and retains only its final derived field value");
        TextParseProbe copy(text);
        text.resetDwgState();
        t.expect(budget->used() == 5u && copy.style == "STYLE",
                 "copied TEXT keeps the derived style lease after the source resets");
        copy.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final copied TEXT reset releases the derived style lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(37u);
        TextParseProbe text;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!text.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded() && text.style == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under TEXT style replacement preserves the prior value and its retained charge");
        text.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected derived style field releases its surviving lease on reset");
    }
    {
        class ArcTextParseProbe final : public DRW_ArcAlignedText {
        public:
            using DRW_ArcAlignedText::parseCode;
            using DRW_ArcAlignedText::resetDwgState;
        };

        auto budget = std::make_shared<DxfReadRetainedBudget>(56u);
        ArcTextParseProbe text;
        bool parsed = true;
        {
            std::istringstream input("7\nARCSTYLE\n");
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!text.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && text.style == "ARCSTYLE" && budget->used() == 8u,
                 "ARCALIGNEDTEXT's direct style-code path uses the inherited retained-string owner");
        text.resetDwgState();
        t.expect(budget->used() == 0u,
                 "ARCALIGNEDTEXT reset releases its inherited style-string lease");
    }
}
}
