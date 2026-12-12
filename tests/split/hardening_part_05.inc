#line 9040 "tests/hardening_tests.cpp"
namespace {
void testDxfXdataVariantNodeBudget(TestContext& t) {
    class VariantCapture final : public FuzzInterface {
    public:
        void addLine(const DRW_Line& line) override {
            ++count;
            variantCount = line.extData.size();
        }

        std::size_t count {0u};
        std::size_t variantCount {0u};
    };
    class TableVariantCapture final : public FuzzInterface {
    public:
        void addLayer(const DRW_Layer& layer) override {
            ++count;
            variantCount = layer.extData.size();
        }

        std::size_t count {0u};
        std::size_t variantCount {0u};
    };
    class CombinedVariantCapture final : public FuzzInterface {
    public:
        void addLayer(const DRW_Layer&) override { ++layerCount; }
        void addLine(const DRW_Line&) override { ++lineCount; }

        std::size_t layerCount {0u};
        std::size_t lineCount {0u};
    };
    class ObjectVariantCapture final : public FuzzInterface {
    public:
        void addHeader(const DRW_Header* value) override {
            if (value != nullptr)
                headerVariantCount = value->vars.size()
                    + value->customVars.size();
        }
        void addScale(const DRW_Scale& scale) override {
            ++scaleCount;
            variantCount = scale.extData.size();
        }
        void addRawDxfObject(const DRW_RawDxfObject& value) override {
            rawGroupCount += value.groups.size();
        }

        std::size_t headerVariantCount {0u};
        std::size_t scaleCount {0u};
        std::size_t variantCount {0u};
        std::size_t rawGroupCount {0u};
    };

    const std::string drawing =
        "0\nSECTION\n2\nENTITIES\n0\nLINE\n"
        "10\n0\n20\n0\n30\n0\n11\n1\n21\n1\n31\n1\n"
        "1001\nAPP\n1000\na\n1000\nb\n"
        "1010\n1\n1020\n2\n1030\n3\n1040\n4.5\n1070\n42\n"
        "0\nENDSEC\n0\nEOF\n";
    const std::string tableDrawing =
        "0\nSECTION\n2\nTABLES\n"
        "0\nTABLE\n2\nLAYER\n70\n1\n"
        "0\nLAYER\n2\nXDATA_LAYER\n70\n0\n"
        "1001\nAPP\n1000\na\n1000\nb\n"
        "1010\n1\n1020\n2\n1030\n3\n1040\n4.5\n1070\n42\n"
        "0\nENDTAB\n0\nENDSEC\n0\nEOF\n";
    const std::string objectDrawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1015\n"
        "0\nENDSEC\n0\nSECTION\n2\nOBJECTS\n"
        "0\nSCALE\n5\n1A\n100\nAcDbScale\n"
        "70\n0\n300\n1:1\n140\n1\n141\n1\n290\n1\n"
        "1001\nAPP\n1000\na\n1000\nb\n"
        "0\nENDSEC\n0\nEOF\n";
    dxfRW exact(nullptr);
    t.expect(exact.dxfReadTypedVariantNodeBudget() == 1024u * 1024u,
             "facade publishes the caller-raiseable typed XDATA node-budget default");
    exact.setDxfReadTypedVariantNodeBudget(6u);
    VariantCapture admitted;
    std::string input = drawing;
    t.expect(exact.readAscii(&admitted, false, input)
                 && admitted.count == 1u && admitted.variantCount == 6u,
             "entity XDATA strings, coordinate tuples, doubles, and integers publish at the exact cumulative node cap");

    dxfRW under(nullptr);
    under.setDxfReadTypedVariantNodeBudget(5u);
    VariantCapture rejected;
    input = drawing;
    t.expect(!under.readAscii(&rejected, false, input)
                 && rejected.count == 0u
                 && under.getLastDiagnostic().cause
                        == DRW::OperationCause::ResourceLimit
                 && under.getLastDiagnostic().code
                        == "dxf-typed-variant-node-budget",
             "one-under entity XDATA node cap rejects before callback with a scoped diagnostic");

    under.setDxfReadTypedVariantNodeBudget(6u);
    VariantCapture retry;
    input = drawing;
    t.expect(under.readAscii(&retry, false, input)
                 && retry.count == 1u && retry.variantCount == 6u,
             "raising typed XDATA node admission resets the same-facade read counter");

    dxfRW exactTable(nullptr);
    exactTable.setDxfReadTypedVariantNodeBudget(6u);
    TableVariantCapture admittedTable;
    input = tableDrawing;
    t.expect(exactTable.readAscii(&admittedTable, false, input)
                 && admittedTable.count == 1u
                 && admittedTable.variantCount == 6u,
             "table-entry XDATA strings, coordinate tuple, double, and integer share the exact node cap");

    dxfRW underTable(nullptr);
    underTable.setDxfReadTypedVariantNodeBudget(5u);
    TableVariantCapture rejectedTable;
    input = tableDrawing;
    t.expect(!underTable.readAscii(&rejectedTable, false, input)
                 && rejectedTable.count == 0u
                 && underTable.getLastDiagnostic().cause
                        == DRW::OperationCause::ResourceLimit
                 && underTable.getLastDiagnostic().code
                        == "dxf-typed-variant-node-budget",
             "table-entry XDATA one-under node cap rejects before layer callback with the scoped diagnostic");

    const std::size_t eofOffset = tableDrawing.rfind("0\nEOF\n");
    const std::string combinedDrawing = tableDrawing.substr(0u, eofOffset) + drawing;
    dxfRW combined(nullptr);
    combined.setDxfReadTypedVariantNodeBudget(11u);
    CombinedVariantCapture combinedCapture;
    input = combinedDrawing;
    t.expect(!combined.readAscii(&combinedCapture, false, input)
                 && combinedCapture.layerCount == 1u
                 && combinedCapture.lineCount == 0u
                 && combined.getLastDiagnostic().code
                        == "dxf-typed-variant-node-budget",
             "entity and table-entry XDATA consume one aggregate per-read node allowance");

    dxfRW objectBaselineCodec(nullptr);
    ObjectVariantCapture objectBaseline;
    input = objectDrawing;
    const bool objectBaselineRead =
        objectBaselineCodec.readAscii(&objectBaseline, false, input);
    const std::size_t objectRequiredNodes =
        objectBaseline.headerVariantCount + objectBaseline.variantCount
        + objectBaseline.rawGroupCount;
    t.expect(objectBaselineRead && objectBaseline.scaleCount == 1u
                 && objectBaseline.variantCount == 3u
                 && objectBaseline.rawGroupCount != 0u,
             "modeled SCALE baseline exposes typed XDATA and raw-carrier groups");

    dxfRW exactObject(nullptr);
    exactObject.setDxfReadTypedVariantNodeBudget(objectRequiredNodes);
    ObjectVariantCapture admittedObject;
    input = objectDrawing;
    t.expect(exactObject.readAscii(&admittedObject, false, input)
                 && admittedObject.scaleCount == 1u
                 && admittedObject.variantCount == 3u
                 && admittedObject.rawGroupCount
                        == objectBaseline.rawGroupCount,
             "modeled SCALE typed XDATA and raw-carrier groups obey the exact shared node cap");

    dxfRW underObject(nullptr);
    underObject.setDxfReadTypedVariantNodeBudget(objectRequiredNodes - 1u);
    ObjectVariantCapture rejectedObject;
    input = objectDrawing;
    t.expect(!underObject.readAscii(&rejectedObject, false, input)
                 && rejectedObject.scaleCount == 0u
                 && underObject.getLastDiagnostic().code
                        == "dxf-typed-variant-node-budget",
             "modeled object XDATA one-under node cap rejects before SCALE callback");
}

void testDxfApplicationAndRawVariantNodeBudget(TestContext& t) {
    class VariantCapture final : public FuzzInterface {
    public:
        static std::size_t countAppData(
            const std::list<std::list<DRW_Variant>>& appData) {
            std::size_t count = 0u;
            for (const auto& group : appData)
                count += group.size();
            return count;
        }

        void addLine(const DRW_Line& value) override {
            ++lineCount;
            appDataVariantCount = countAppData(value.appData);
        }
        void addLayer(const DRW_Layer& value) override {
            ++layerCount;
            appDataVariantCount = countAppData(value.appData);
        }
        void addBackground(const DRW_Background& value) override {
            ++backgroundCount;
            appDataVariantCount = countAppData(value.appData);
        }
        void addRawDxfObject(const DRW_RawDxfObject& value) override {
            ++rawObjectCount;
            rawGroupCount = value.groups.size();
        }

        std::size_t lineCount {0u};
        std::size_t layerCount {0u};
        std::size_t backgroundCount {0u};
        std::size_t rawObjectCount {0u};
        std::size_t appDataVariantCount {0u};
        std::size_t rawGroupCount {0u};
    };

    const std::string entityDrawing =
        "0\nSECTION\n2\nENTITIES\n0\nLINE\n"
        "10\n0\n20\n0\n11\n1\n21\n1\n"
        "102\n{APP\n1\npayload\n102\n}\n"
        "0\nENDSEC\n0\nEOF\n";
    const std::string tableDrawing =
        "0\nSECTION\n2\nTABLES\n0\nTABLE\n2\nLAYER\n70\n1\n"
        "0\nLAYER\n2\nAPPDATA_LAYER\n70\n0\n"
        "102\n{APP\n1\npayload\n102\n}\n"
        "0\nENDTAB\n0\nENDSEC\n0\nEOF\n";
    const std::string rawObjectDrawing =
        "0\nSECTION\n2\nOBJECTS\n0\nACMEOBJECT\n"
        "70\n7\n40\n1.5\n1\nopaque\n"
        "0\nENDSEC\n0\nEOF\n";
    const std::string rawBackedAppDataDrawing =
        "0\nSECTION\n2\nOBJECTS\n0\nSOLIDBACKGROUND\n"
        "102\n{APP\n1\npayload\n102\n}\n"
        "0\nENDSEC\n0\nEOF\n";
    const auto readAscii = [](dxfRW& codec, VariantCapture& capture,
                              const std::string& drawing) {
        std::string input = drawing;
        return codec.readAscii(&capture, false, input);
    };
    const auto hasResourceLimit = [](const dxfRW& codec) {
        const DRW_OperationDiagnostic diagnostic = codec.getLastDiagnostic();
        return diagnostic.cause == DRW::OperationCause::ResourceLimit
            && diagnostic.code == "dxf-typed-variant-node-budget";
    };

    dxfRW entityExact(nullptr);
    entityExact.setDxfReadTypedVariantNodeBudget(3u);
    VariantCapture entityAdmitted;
    t.expect(readAscii(entityExact, entityAdmitted, entityDrawing)
                 && entityAdmitted.lineCount == 1u
                 && entityAdmitted.appDataVariantCount == 3u,
             "entity 102 appData variants are admitted at their exact shared node cap");
    dxfRW entityUnder(nullptr);
    entityUnder.setDxfReadTypedVariantNodeBudget(2u);
    VariantCapture entityRejected;
    t.expect(!readAscii(entityUnder, entityRejected, entityDrawing)
                 && entityRejected.lineCount == 0u
                 && hasResourceLimit(entityUnder),
             "one-under entity appData node cap rejects before LINE callback");
    entityUnder.setDxfReadTypedVariantNodeBudget(3u);
    VariantCapture entityRetry;
    t.expect(readAscii(entityUnder, entityRetry, entityDrawing)
                 && entityRetry.lineCount == 1u
                 && entityRetry.appDataVariantCount == 3u,
             "raising entity appData node admission retries on the same facade");

    dxfRW tableExact(nullptr);
    tableExact.setDxfReadTypedVariantNodeBudget(3u);
    VariantCapture tableAdmitted;
    t.expect(readAscii(tableExact, tableAdmitted, tableDrawing)
                 && tableAdmitted.layerCount == 1u
                 && tableAdmitted.appDataVariantCount == 3u,
             "table-entry 102 appData variants are admitted at their exact node cap");
    dxfRW tableUnder(nullptr);
    tableUnder.setDxfReadTypedVariantNodeBudget(2u);
    VariantCapture tableRejected;
    t.expect(!readAscii(tableUnder, tableRejected, tableDrawing)
                 && tableRejected.layerCount == 0u
                 && hasResourceLimit(tableUnder),
             "one-under table-entry appData node cap rejects before LAYER callback");
    tableUnder.setDxfReadTypedVariantNodeBudget(3u);
    VariantCapture tableRetry;
    t.expect(readAscii(tableUnder, tableRetry, tableDrawing)
                 && tableRetry.layerCount == 1u
                 && tableRetry.appDataVariantCount == 3u,
             "raising table-entry appData node admission retries on the same facade");

    dxfRW rawExact(nullptr);
    rawExact.setDxfReadTypedVariantNodeBudget(3u);
    VariantCapture rawAdmitted;
    t.expect(readAscii(rawExact, rawAdmitted, rawObjectDrawing)
                 && rawAdmitted.rawObjectCount == 1u
                 && rawAdmitted.rawGroupCount == 3u,
             "generic raw-object string, integer, and double groups fit the exact node cap");
    dxfRW rawUnder(nullptr);
    rawUnder.setDxfReadTypedVariantNodeBudget(2u);
    VariantCapture rawRejected;
    t.expect(!readAscii(rawUnder, rawRejected, rawObjectDrawing)
                 && rawRejected.rawObjectCount == 0u
                 && hasResourceLimit(rawUnder),
             "one-under raw-object group node cap rejects before callback publication");
    rawUnder.setDxfReadTypedVariantNodeBudget(3u);
    VariantCapture rawRetry;
    t.expect(readAscii(rawUnder, rawRetry, rawObjectDrawing)
                 && rawRetry.rawObjectCount == 1u
                 && rawRetry.rawGroupCount == 3u,
             "raising raw-object group admission retries on the same facade");

    dxfRW copiedExact(nullptr);
    copiedExact.setDxfReadTypedVariantNodeBudget(6u);
    VariantCapture copiedAdmitted;
    t.expect(readAscii(copiedExact, copiedAdmitted,
                       rawBackedAppDataDrawing)
                 && copiedAdmitted.backgroundCount == 1u
                 && copiedAdmitted.rawObjectCount == 1u
                 && copiedAdmitted.rawGroupCount == 3u
                 && copiedAdmitted.appDataVariantCount == 3u,
             "raw-backed appData charges three carrier nodes and three distinct retained appData variants");
    dxfRW copiedUnder(nullptr);
    copiedUnder.setDxfReadTypedVariantNodeBudget(5u);
    VariantCapture copiedRejected;
    t.expect(!readAscii(copiedUnder, copiedRejected,
                        rawBackedAppDataDrawing)
                 && copiedRejected.backgroundCount == 0u
                 && copiedRejected.rawObjectCount == 0u
                 && hasResourceLimit(copiedUnder),
             "one-under raw-backed appData copy cap rejects before either callback");
    copiedUnder.setDxfReadTypedVariantNodeBudget(6u);
    VariantCapture copiedRetry;
    t.expect(readAscii(copiedUnder, copiedRetry, rawBackedAppDataDrawing)
                 && copiedRetry.backgroundCount == 1u
                 && copiedRetry.rawObjectCount == 1u
                 && copiedRetry.appDataVariantCount == 3u,
             "raising raw-backed appData copy admission retries on the same facade");
}

void testDxfTableTypedVariantNodeBudget(TestContext& t) {
    class TableCapture final : public FuzzInterface {
    public:
        void addHeader(const DRW_Header* value) override {
            headerVariantCount = value != nullptr
                ? value->vars.size() + value->customVars.size() : 0u;
        }
        void addTable(const DRW_Table& value) override {
            ++tableCount;
            for (const DRW_TableRow& row : value.m_content.m_rows) {
                for (const DRW_TableCell& cell : row.m_cells) {
                    for (const DRW_TableCellContent& content : cell.m_contents) {
                        if (content.m_value.m_value.type() != DRW_Variant::INVALID)
                            ++tableVariantCount;
                        lastCellText = content.m_text;
                    }
                }
            }
        }

        std::size_t headerVariantCount {0u};
        std::size_t tableCount {0u};
        std::size_t tableVariantCount {0u};
        std::string lastCellText;
    };

    const std::string drawing =
        "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1027\n"
        "0\nENDSEC\n0\nSECTION\n2\nENTITIES\n"
        "0\nACAD_TABLE\n5\n100\n330\n1F\n"
        "100\nAcDbEntity\n8\n0\n100\nAcDbBlockReference\n"
        "2\n*T1\n10\n0\n20\n0\n30\n0\n100\nAcDbTable\n"
        "280\n0\n342\n200\n343\n1F\n11\n1\n21\n0\n31\n0\n"
        "90\n0\n91\n1\n92\n1\n171\n1\n301\nCELL_VALUE\n"
        "302\nbounded text\n304\nACVALUE_END\n"
        "0\nENDSEC\n0\nEOF\n";
    const auto readAscii = [&drawing](dxfRW& codec, TableCapture& capture) {
        std::string input = drawing;
        return codec.readAscii(&capture, false, input);
    };
    const auto hasResourceLimit = [](const dxfRW& codec) {
        const DRW_OperationDiagnostic diagnostic = codec.getLastDiagnostic();
        return diagnostic.cause == DRW::OperationCause::ResourceLimit
            && diagnostic.code == "dxf-typed-variant-node-budget";
    };

    dxfRW baselineCodec(nullptr);
    TableCapture baseline;
    t.expect(readAscii(baselineCodec, baseline)
                 && baseline.headerVariantCount == 1u
                 && baseline.tableCount == 1u
                 && baseline.tableVariantCount == 1u
                 && baseline.lastCellText == "bounded text",
             "generated ACAD_TABLE baseline exposes one HEADER and one typed cell-value variant");
    const std::size_t requiredNodes = baseline.headerVariantCount
        + baseline.tableVariantCount;

    dxfRW exactCodec(nullptr);
    exactCodec.setDxfReadTypedVariantNodeBudget(requiredNodes);
    TableCapture exact;
    t.expect(readAscii(exactCodec, exact)
                 && exact.tableCount == 1u
                 && exact.tableVariantCount == 1u,
             "ACAD_TABLE cell-value variant is admitted at the exact aggregate node cap");

    dxfRW underCodec(nullptr);
    underCodec.setDxfReadTypedVariantNodeBudget(requiredNodes - 1u);
    TableCapture under;
    t.expect(!readAscii(underCodec, under)
                 && under.tableCount == 0u
                 && hasResourceLimit(underCodec),
             "one-under ACAD_TABLE cell-value node cap rejects before table callback");
    underCodec.setDxfReadTypedVariantNodeBudget(requiredNodes);
    TableCapture retry;
    t.expect(readAscii(underCodec, retry)
                 && retry.tableCount == 1u
                 && retry.tableVariantCount == 1u,
             "raising ACAD_TABLE typed-value admission retries on the same facade");
}

void testDxfDimstyleVariantNodeBudget(TestContext& t) {
    for (const bool binary : {false, true}) {
        const std::string drawing =
            generatedDimstyleTextBudgetWire(binary, true);
        std::filesystem::path binaryPath;
        if (binary && !drawing.empty()) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-dimstyle-typed-variant-budget-"
                   + std::to_string(nonce) + ".dxf");
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(drawing.data(),
                         static_cast<std::streamsize>(drawing.size()));
            t.expect(output.good(),
                     "generated binary DIMSTYLE source uses temporary storage");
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
        const auto read = [&](dxfRW& codec, DimstyleBudgetCapture& capture,
                              std::string& content) {
            if (binary)
                return codec.read(&capture, false);
            return codec.readAscii(&capture, false, content);
        };

        DimstyleBudgetCapture baseline;
        const std::string filename = binaryPath.string();
        dxfRW unbounded(binary ? filename.c_str() : nullptr);
        std::string input = drawing;
        const bool baselineRead = !drawing.empty()
            && read(unbounded, baseline, input);
        std::size_t dimstyleNodes = 0u;
        for (const DRW_Dimstyle& style : baseline.values)
            dimstyleNodes += style.vars.size();
        const std::size_t requiredNodes =
            dimstyleNodes + baseline.headerVariantCount;
        t.expect(baselineRead && baseline.values.size() == 2u
                     && baseline.headerVariantCount != 0u
                     && dimstyleNodes != 0u,
                 "generated DIMSTYLE control exposes two synthesized vars maps");
        if (!baselineRead || baseline.values.size() != 2u
            || baseline.headerVariantCount == 0u || dimstyleNodes == 0u)
            continue;

        dxfRW exact(binary ? filename.c_str() : nullptr);
        exact.setDxfReadTypedVariantNodeBudget(requiredNodes);
        DimstyleBudgetCapture admitted;
        input = drawing;
        t.expect(read(exact, admitted, input)
                     && admitted.values.size() == 2u
                     && admitted.values[0].name == "STANDARD"
                     && admitted.values[1].name == "SENTINEL_DIMSTYLE"
                     && admitted.values[0].vars.size()
                            + admitted.values[1].vars.size() == dimstyleNodes
                     && admitted.headerVariantCount
                            == baseline.headerVariantCount,
                 "DIMSTYLE vars map publishes at the exact aggregate typed-variant node cap");

        dxfRW under(binary ? filename.c_str() : nullptr);
        under.setDxfReadTypedVariantNodeBudget(requiredNodes - 1u);
        DimstyleBudgetCapture rejected;
        input = drawing;
        t.expect(!read(under, rejected, input)
                     && rejected.values.empty()
                     && under.getLastDiagnostic().cause
                            == DRW::OperationCause::ResourceLimit
                     && under.getLastDiagnostic().code
                            == "dxf-typed-variant-node-budget",
                 "one-under DIMSTYLE vars cap rejects before any staged callback");

        under.setDxfReadTypedVariantNodeBudget(requiredNodes);
        DimstyleBudgetCapture retry;
        input = drawing;
        t.expect(read(under, retry, input)
                     && retry.values.size() == 2u
                     && retry.values[1].name == "SENTINEL_DIMSTYLE",
                 "exact-cap retry on the same facade resets DIMSTYLE node accounting");
    }
}

void testDxfHeaderVariantNodeBudget(TestContext& t) {
    for (const bool binary : {false, true}) {
        const std::string headerOnly =
            generatedHeaderVariantBudgetWire(binary, false);
        const std::string withXdata =
            generatedHeaderVariantBudgetWire(binary, true);
        std::filesystem::path binaryPath;
        if (binary && !headerOnly.empty() && !withXdata.empty()) {
            const auto nonce = std::chrono::steady_clock::now()
                .time_since_epoch().count();
            binaryPath = std::filesystem::temp_directory_path()
                / ("libdxfrw-header-typed-variant-budget-"
                   + std::to_string(nonce) + ".dxf");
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
        const auto read = [&](dxfRW& codec,
                              HeaderVariantBudgetCapture& capture,
                              const std::string& bytes) {
            if (bytes.empty())
                return false;
            if (!binary) {
                std::string content = bytes;
                return codec.readAscii(&capture, false, content);
            }
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(bytes.data(),
                         static_cast<std::streamsize>(bytes.size()));
            if (!output.good())
                return false;
            output.close();
            return codec.read(&capture, false);
        };

        const std::string filename = binaryPath.string();
        dxfRW baselineCodec(binary ? filename.c_str() : nullptr);
        HeaderVariantBudgetCapture baseline;
        t.expect(read(baselineCodec, baseline, headerOnly)
                     && baseline.headerCount == 1u
                     && baseline.lineCount == 0u
                     && baseline.dimunitAliasState
                            == DRW_Header::DxfDimunitAliasState::Derived,
                 "generated HEADER control reads and exposes its derived DIMLUNIT alias");
        const std::size_t headerNodes = baseline.headerVariantCount;
        if (baseline.headerCount != 1u || headerNodes < 2u)
            continue;

        dxfRW exactHeaderCodec(binary ? filename.c_str() : nullptr);
        exactHeaderCodec.setDxfReadTypedVariantNodeBudget(headerNodes);
        HeaderVariantBudgetCapture exactHeader;
        t.expect(read(exactHeaderCodec, exactHeader, headerOnly)
                     && exactHeader.headerCount == 1u
                     && exactHeader.headerVariantCount == headerNodes
                     && exactHeader.dimunitAliasState
                            == DRW_Header::DxfDimunitAliasState::Derived,
                 "HEADER vars and synthesized DIMUNIT alias publish at the exact node cap");

        dxfRW underHeaderCodec(binary ? filename.c_str() : nullptr);
        underHeaderCodec.setDxfReadTypedVariantNodeBudget(headerNodes - 1u);
        HeaderVariantBudgetCapture rejectedHeader;
        t.expect(!read(underHeaderCodec, rejectedHeader, headerOnly)
                     && rejectedHeader.headerCount == 0u
                     && underHeaderCodec.getLastDiagnostic().cause
                            == DRW::OperationCause::ResourceLimit
                     && underHeaderCodec.getLastDiagnostic().code
                            == "dxf-typed-variant-node-budget",
                 "one-under HEADER cap refuses before callback with the typed-node diagnostic");
        underHeaderCodec.setDxfReadTypedVariantNodeBudget(headerNodes);
        HeaderVariantBudgetCapture headerRetry;
        t.expect(read(underHeaderCodec, headerRetry, headerOnly)
                     && headerRetry.headerCount == 1u
                     && headerRetry.headerVariantCount == headerNodes,
                 "same-facade exact-cap HEADER retry resets node accounting");

        dxfRW aggregateBaselineCodec(binary ? filename.c_str() : nullptr);
        HeaderVariantBudgetCapture aggregateBaseline;
        t.expect(read(aggregateBaselineCodec, aggregateBaseline, withXdata)
                     && aggregateBaseline.headerCount == 1u
                     && aggregateBaseline.lineCount == 1u
                     && aggregateBaseline.lineVariantCount == 6u,
                 "generated LINE XDATA sentinel follows the budgeted HEADER section");
        const std::size_t aggregateNodes =
            aggregateBaseline.headerVariantCount
            + aggregateBaseline.lineVariantCount;
        if (aggregateBaseline.headerCount != 1u
            || aggregateBaseline.lineCount != 1u || aggregateNodes == 0u)
            continue;

        dxfRW exactAggregateCodec(binary ? filename.c_str() : nullptr);
        exactAggregateCodec.setDxfReadTypedVariantNodeBudget(aggregateNodes);
        HeaderVariantBudgetCapture exactAggregate;
        t.expect(read(exactAggregateCodec, exactAggregate, withXdata)
                     && exactAggregate.headerCount == 1u
                     && exactAggregate.lineCount == 1u
                     && exactAggregate.lineVariantCount == 6u,
                 "HEADER vars and entity XDATA share the exact aggregate read cap");

        dxfRW underAggregateCodec(binary ? filename.c_str() : nullptr);
        underAggregateCodec.setDxfReadTypedVariantNodeBudget(
            aggregateNodes - 1u);
        HeaderVariantBudgetCapture rejectedAggregate;
        t.expect(!read(underAggregateCodec, rejectedAggregate, withXdata)
                     && rejectedAggregate.headerCount == 1u
                     && rejectedAggregate.lineCount == 0u
                     && underAggregateCodec.getLastDiagnostic().cause
                            == DRW::OperationCause::ResourceLimit
                     && underAggregateCodec.getLastDiagnostic().code
                            == "dxf-typed-variant-node-budget",
                 "one-under aggregate cap retains prior HEADER callback but rejects LINE before publication");
        underAggregateCodec.setDxfReadTypedVariantNodeBudget(aggregateNodes);
        HeaderVariantBudgetCapture aggregateRetry;
        t.expect(read(underAggregateCodec, aggregateRetry, withXdata)
                     && aggregateRetry.headerCount == 1u
                     && aggregateRetry.lineCount == 1u
                     && aggregateRetry.lineVariantCount == 6u,
                 "same-facade exact-cap retry publishes HEADER and following LINE XDATA");
    }
}

void testDxfXRecordVariantNodeBudget(TestContext& t) {
    for (const bool binary : {false, true}) {
        const std::string drawing = generatedXRecordVariantBudgetWire(binary);
        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const std::filesystem::path binaryPath = binary
            ? std::filesystem::temp_directory_path()
                / ("libdxfrw-xrecord-typed-variant-budget-"
                   + std::to_string(nonce) + ".dxf")
            : std::filesystem::path{};
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                if (!path.empty()) {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            }
        } cleanup{binaryPath};
        const auto read = [&](dxfRW& codec,
                              XRecordVariantBudgetCapture& capture,
                              const std::string& bytes) {
            if (bytes.empty())
                return false;
            if (!binary) {
                std::string content = bytes;
                return codec.readAscii(&capture, false, content);
            }
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(bytes.data(),
                         static_cast<std::streamsize>(bytes.size()));
            if (!output.good())
                return false;
            output.close();
            return codec.read(&capture, false);
        };
        const auto payloadIsExact = [](const DRW_XRecord& record) {
            if (record.m_values.size() != 11u
                || record.m_dataEntries.size() != 12u
                || record.m_handleValues.size() != 1u)
                return false;
            const auto stringIs = [](const DRW_Variant& value,
                                     int code, const char* text) {
                return value.code() == code
                    && value.type() == DRW_Variant::STRING
                    && value.c_str() != nullptr
                    && std::string(value.c_str()) == text;
            };
            const auto pointIs = [](const DRW_Variant& value, double x,
                                    double y, double z) {
                return value.type() == DRW_Variant::COORD
                    && value.coord() != nullptr
                    && value.coord()->x == x && value.coord()->y == y
                    && value.coord()->z == z;
            };
            const std::vector<std::uint8_t>* binaryValue =
                record.m_values[10].binary();
            return stringIs(record.m_values[0], 100, "payload-marker")
                && stringIs(record.m_values[1], 1, "payload-text")
                && pointIs(record.m_values[2], 1.0, 2.0, 3.0)
                && pointIs(record.m_values[3], 4.0, 5.0, 6.0)
                && record.m_values[4].code() == 40
                && record.m_values[4].type() == DRW_Variant::DOUBLE
                && record.m_values[4].d_val() == 4.5
                && record.m_values[5].code() == 70
                && record.m_values[5].i_val() == 42
                && record.m_values[6].code() == 90
                && record.m_values[6].i_val() == 43
                && record.m_values[7].code() == 160
                && record.m_values[7].i64_val() == INT64_C(1234567890123)
                && record.m_values[8].code() == 290
                && record.m_values[8].i_val() == 1
                && record.m_values[9].code() == 280
                && record.m_values[9].i_val() == 255
                && record.m_values[10].code() == 310
                && record.m_values[10].type() == DRW_Variant::BINARY
                && binaryValue != nullptr
                && binaryValue->size() == 2u
                && (*binaryValue)[0] == 0xA1u && (*binaryValue)[1] == 0xB2u
                && stringIs(record.m_dataEntries[0], 100,
                            "payload-marker")
                && record.m_dataEntries[2].code() == 10
                && pointIs(record.m_dataEntries[2], 1.0, 2.0, 3.0)
                && record.m_dataEntries[3].code() == 10
                && pointIs(record.m_dataEntries[3], 4.0, 5.0, 6.0)
                && record.m_dataEntries[10].code() == 310
                && record.m_dataEntries[11].code() == 320
                && record.m_dataEntries[11].i64_val() == 0xDEADu
                && record.m_handleValues[0]
                    == std::make_pair(320, UINT32_C(0xDEAD));
        };

        dxfRW baselineCodec(binary ? binaryPath.string().c_str() : nullptr);
        XRecordVariantBudgetCapture baseline;
        const bool baselineRead = read(baselineCodec, baseline, drawing);
        t.expect(baselineRead
                     && baseline.headerCount == 1u
                     && baseline.headerVariantCount == 1u
                     && baseline.values.size() == 2u
                     && baseline.values[0].m_values.size() == 1u
                     && baseline.values[0].m_dataEntries.size() == 1u
                     && baseline.values[0].m_values[0].c_str() != nullptr
                     && std::string(baseline.values[0].m_values[0].c_str())
                            == "first-record-sentinel"
                     && payloadIsExact(baseline.values[1]),
                 "generated XRECORD drawing exposes typed string, point, numeric, binary, and handle payloads");
        if (!baselineRead || baseline.values.size() != 2u) {
            std::cerr << "XRECORD budget baseline: read=" << baselineRead
                      << " header=" << baseline.headerCount
                      << " headerNodes=" << baseline.headerVariantCount
                      << " records=" << baseline.values.size()
                      << " diagnostic=" << baselineCodec.getLastDiagnostic().code
                      << '\n';
        } else if (!payloadIsExact(baseline.values[1])) {
            std::cerr << "XRECORD budget payload sizes: values="
                      << baseline.values[1].m_values.size()
                      << " ordered=" << baseline.values[1].m_dataEntries.size()
                      << " handles=" << baseline.values[1].m_handleValues.size()
                      << '\n';
            for (const DRW_Variant& value : baseline.values[1].m_dataEntries)
                std::cerr << "  code=" << value.code()
                          << " type=" << value.type() << '\n';
        }
        if (baseline.headerCount != 1u || baseline.values.size() != 2u
            || !payloadIsExact(baseline.values[1]))
            continue;

        std::size_t requiredNodes = baseline.headerVariantCount
            + baseline.rawGroupCount;
        for (const DRW_XRecord& record : baseline.values)
            requiredNodes += record.m_values.size()
                + record.m_dataEntries.size();

        const std::string filename = binary ? binaryPath.string() : std::string{};
        dxfRW exactCodec(binary ? filename.c_str() : nullptr);
        exactCodec.setDxfReadTypedVariantNodeBudget(requiredNodes);
        XRecordVariantBudgetCapture admitted;
        t.expect(read(exactCodec, admitted, drawing)
                     && admitted.headerCount == 1u
                     && admitted.values.size() == 2u
                     && payloadIsExact(admitted.values[1]),
                 "XRECORD variant-node accounting publishes all typed views at the exact aggregate cap");

        dxfRW underCodec(binary ? filename.c_str() : nullptr);
        underCodec.setDxfReadTypedVariantNodeBudget(requiredNodes - 1u);
        XRecordVariantBudgetCapture rejected;
        t.expect(!read(underCodec, rejected, drawing)
                     && rejected.headerCount == 1u
                     && rejected.values.size() == 1u
                     && underCodec.getLastDiagnostic().cause
                            == DRW::OperationCause::ResourceLimit
                     && underCodec.getLastDiagnostic().code
                            == "dxf-typed-variant-node-budget",
                 "one-under XRECORD budget rejects the second record before callback with a resource diagnostic");

        underCodec.setDxfReadTypedVariantNodeBudget(requiredNodes);
        XRecordVariantBudgetCapture retry;
        t.expect(read(underCodec, retry, drawing)
                     && retry.headerCount == 1u
                     && retry.values.size() == 2u
                     && payloadIsExact(retry.values[1]),
                 "exact-cap same-facade retry resets aggregate XRECORD variant accounting");
    }
}

void testDxfLoftedSurfaceVariantNodeBudget(TestContext& t) {
    for (const bool binary : {false, true}) {
        const std::string drawing =
            generatedLoftedSurfaceVariantBudgetWire(binary);
        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const std::filesystem::path binaryPath = binary
            ? std::filesystem::temp_directory_path()
                / ("libdxfrw-lofted-surface-variant-budget-"
                   + std::to_string(nonce) + ".dxf")
            : std::filesystem::path{};
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                if (!path.empty()) {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            }
        } cleanup{binaryPath};
        const auto read = [&](dxfRW& codec,
                              LoftedSurfaceVariantBudgetCapture& capture,
                              const std::string& bytes) {
            if (bytes.empty())
                return false;
            if (!binary) {
                std::string content = bytes;
                return codec.readAscii(&capture, false, content);
            }
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(bytes.data(),
                         static_cast<std::streamsize>(bytes.size()));
            if (!output.good())
                return false;
            output.close();
            return codec.read(&capture, false);
        };
        const auto payloadIsExact = [](const DRW_LoftedSurface& value,
                                       std::int32_t count,
                                       std::uint8_t first,
                                       std::uint8_t second) {
            if (value.dxfReferenceData.size() != 2u
                || value.dxfReferenceData[0].code() != 90
                || value.dxfReferenceData[0].i_val() != count
                || value.dxfReferenceData[1].code() != 310
                || value.dxfReferenceData[1].binary() == nullptr)
                return false;
            const auto& bytes = *value.dxfReferenceData[1].binary();
            return bytes.size() == 2u && bytes[0] == first
                && bytes[1] == second;
        };

        const std::string filename = binary ? binaryPath.string() : std::string{};
        dxfRW baselineCodec(binary ? filename.c_str() : nullptr);
        LoftedSurfaceVariantBudgetCapture baseline;
        const bool baselineRead = read(baselineCodec, baseline, drawing);
        if (!baselineRead || baseline.values.size() != 2u) {
            std::cerr << "LOFTEDSURFACE baseline: read=" << baselineRead
                      << " header=" << baseline.headerCount
                      << " headerNodes=" << baseline.headerVariantCount
                      << " surfaces=" << baseline.values.size()
                      << " diagnostic="
                      << baselineCodec.getLastDiagnostic().code << '\n';
        } else {
            for (std::size_t surfaceIndex = 0;
                 surfaceIndex < baseline.values.size(); ++surfaceIndex) {
                const auto& entries =
                    baseline.values[surfaceIndex].dxfReferenceData;
                if (!payloadIsExact(baseline.values[surfaceIndex],
                                    surfaceIndex == 0u ? 1 : 2,
                                    surfaceIndex == 0u ? 0xAAu : 0xC3u,
                                    surfaceIndex == 0u ? 0xBBu : 0xD4u)) {
                    std::cerr << "LOFTEDSURFACE payload " << surfaceIndex
                              << " entries=" << entries.size();
                    for (const DRW_Variant& entry : entries) {
                        std::cerr << " [code=" << entry.code()
                                  << " type=" << entry.type()
                                  << " int=" << entry.i_val();
                        if (entry.binary() != nullptr) {
                            std::cerr << " bytes=" << entry.binary()->size();
                            for (std::uint8_t byte : *entry.binary())
                                std::cerr << ':' << static_cast<unsigned>(byte);
                        }
                        std::cerr << ']';
                    }
                    std::cerr << '\n';
                }
            }
        }
        t.expect(baselineRead
                     && baseline.headerCount == 1u
                     && baseline.headerVariantCount == 1u
                     && baseline.values.size() == 2u
                     && payloadIsExact(baseline.values[0], 1, 0xAAu, 0xBBu)
                     && payloadIsExact(baseline.values[1], 2, 0xC3u, 0xD4u),
                 "generated ASCII/Binary LOFTEDSURFACE controls expose reference variants and binary chunks");
        if (!baselineRead || baseline.values.size() != 2u)
            continue;

        const std::size_t requiredNodes = baseline.headerVariantCount
            + baseline.values[0].dxfReferenceData.size()
            + baseline.values[1].dxfReferenceData.size();
        dxfRW exactCodec(binary ? filename.c_str() : nullptr);
        exactCodec.setDxfReadTypedVariantNodeBudget(requiredNodes);
        LoftedSurfaceVariantBudgetCapture admitted;
        t.expect(read(exactCodec, admitted, drawing)
                     && admitted.headerCount == 1u
                     && admitted.values.size() == 2u
                     && payloadIsExact(admitted.values[0], 1, 0xAAu, 0xBBu)
                     && payloadIsExact(admitted.values[1], 2, 0xC3u, 0xD4u),
                 "LOFTEDSURFACE variant-node accounting admits both entities at the exact aggregate cap");

        dxfRW underCodec(binary ? filename.c_str() : nullptr);
        underCodec.setDxfReadTypedVariantNodeBudget(requiredNodes - 1u);
        LoftedSurfaceVariantBudgetCapture rejected;
        t.expect(!read(underCodec, rejected, drawing)
                     && rejected.headerCount == 1u
                     && rejected.values.size() == 1u
                     && payloadIsExact(rejected.values[0], 1, 0xAAu, 0xBBu)
                     && underCodec.getLastDiagnostic().cause
                            == DRW::OperationCause::ResourceLimit
                     && underCodec.getLastDiagnostic().code
                            == "dxf-typed-variant-node-budget",
                 "one-under LOFTEDSURFACE budget rejects the second entity before callback");

        underCodec.setDxfReadTypedVariantNodeBudget(requiredNodes);
        LoftedSurfaceVariantBudgetCapture retry;
        t.expect(read(underCodec, retry, drawing)
                     && retry.headerCount == 1u
                     && retry.values.size() == 2u
                     && payloadIsExact(retry.values[1], 2, 0xC3u, 0xD4u),
                 "exact-cap same-facade retry resets LOFTEDSURFACE variant accounting");
    }
}

void testDxfAcisCarrierRetainedBudget(TestContext& t) {
    class SurfaceParseProbe final : public DRW_PlaneSurface {
    public:
        using DRW_Surface::parseCode;
        std::size_t retainedBytes() const noexcept {
            return DxfAcisCarrierTestAccess::retainedBytes(*this);
        }
    };
    class ModelerParseProbe final : public DRW_ModelerGeometry {
    public:
        using DRW_ModelerGeometry::parseCode;
        std::size_t retainedBytes() const noexcept {
            return DxfAcisCarrierTestAccess::retainedBytes(*this);
        }
    };

    const auto parseDirect = [](auto& model, std::size_t limit,
                                std::size_t& peakBytes) {
        std::istringstream input(
            "1\nA\n3\nB\n310\n0011223344556677\n");
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        reader->setRetainedByteBudget(budget);
        int code = 0;
        while (reader->readRec(&code)) {
            const std::size_t appendedBytes = code == 1 || code == 3 ? 1u
                : (code == 310 ? 8u : 0u);
            if (appendedBytes
                > std::numeric_limits<std::size_t>::max() - budget->used())
                return std::pair<bool, std::size_t>{false, budget->used()};
            peakBytes = std::max(peakBytes,
                                 budget->used() + appendedBytes);
            if (!model.parseCode(code, reader))
                return std::pair<bool, std::size_t>{false, budget->used()};
        }
        return std::pair<bool, std::size_t>{
            !budget->exceeded(), budget->used()};
    };

    for (const bool modeler : {false, true}) {
        std::size_t baselinePeak = 0u;
        bool baselineRead = false;
        std::size_t retainedBytes = 0u;
        if (modeler) {
            ModelerParseProbe value;
            const auto result = parseDirect(value, 4096u, baselinePeak);
            baselineRead = result.first;
            retainedBytes = value.retainedBytes();
            t.expect(baselineRead && value.m_rawBytes.size() == 10u
                         && retainedBytes == 10u,
                     "modeler-geometry DXF group 1/3/310 bytes remain charged after parsing");
            std::size_t exactPeak = 0u;
            ModelerParseProbe exact;
            const auto exactResult = parseDirect(exact, baselinePeak, exactPeak);
            t.expect(exactResult.first && exact.m_rawBytes.size() == 10u
                         && exact.retainedBytes() == 10u,
                     "modeler-geometry payload retention succeeds at the measured exact cap");
            std::size_t underPeak = 0u;
            ModelerParseProbe under;
            const auto underResult = parseDirect(under, baselinePeak - 1u,
                                                 underPeak);
            t.expect(!underResult.first && underResult.second < baselinePeak
                         && under.m_rawBytes.size() == 2u
                         && under.m_dxfPayloadChunks.size() == 2u
                         && under.retainedBytes() == 2u,
                     "one-byte-under modeler-geometry admission refuses group 310 without a partial chunk");
        } else {
            SurfaceParseProbe value;
            const auto result = parseDirect(value, 4096u, baselinePeak);
            baselineRead = result.first;
            retainedBytes = value.retainedBytes();
            t.expect(baselineRead && value.rawAcisData.size() == 10u
                         && retainedBytes == 10u,
                     "surface DXF group 1/3/310 bytes remain charged after parsing");
            std::size_t exactPeak = 0u;
            SurfaceParseProbe exact;
            const auto exactResult = parseDirect(exact, baselinePeak,
                                                 exactPeak);
            t.expect(exactResult.first && exact.rawAcisData.size() == 10u
                         && exact.retainedBytes() == 10u,
                     "surface payload retention succeeds at the measured exact cap");
            std::size_t underPeak = 0u;
            SurfaceParseProbe under;
            const auto underResult = parseDirect(under, baselinePeak - 1u,
                                                 underPeak);
            t.expect(!underResult.first && underResult.second < baselinePeak
                         && under.rawAcisData.size() == 2u
                         && under.dxfPayloadChunks.size() == 2u
                         && under.retainedBytes() == 2u,
                     "one-byte-under surface admission refuses group 310 without a partial chunk");
        }
    }

    for (const bool binary : {false, true}) {
        const std::string drawing =
            generatedDxfAcisCarrierRetainedBudgetWire(binary);
        const auto nonce = std::chrono::steady_clock::now()
            .time_since_epoch().count();
        const std::filesystem::path binaryPath = binary
            ? std::filesystem::temp_directory_path()
                / ("libdxfrw-acis-carrier-retained-"
                   + std::to_string(nonce) + ".dxf")
            : std::filesystem::path{};
        struct Cleanup {
            std::filesystem::path path;
            ~Cleanup() {
                if (!path.empty()) {
                    std::error_code ignored;
                    std::filesystem::remove(path, ignored);
                }
            }
        } cleanup{binaryPath};
        const auto read = [&](dxfRW& codec,
                              DxfAcisCarrierBudgetCapture& capture,
                              const std::string& bytes) {
            if (bytes.empty())
                return false;
            if (!binary) {
                std::string content = bytes;
                return codec.readAscii(&capture, false, content);
            }
            std::ofstream output(binaryPath,
                                 std::ios::binary | std::ios::trunc);
            output.write(bytes.data(),
                         static_cast<std::streamsize>(bytes.size()));
            if (!output.good())
                return false;
            output.close();
            return codec.read(&capture, false);
        };
        const auto fullPayloadMatches = [](
                const DxfAcisCarrierBudgetCapture& value) {
            const std::vector<std::uint8_t> surfacePayload{
                'A', '1', 'B', 'C', '2', 0xAAu, 0xBBu};
            const std::vector<std::uint8_t> modelerPayload{
                'X', '1', 'Y', '2', 0xC3u, 0xD4u};
            return value.surfaces.size() == 2u
                && value.modelerGeometry.size() == 2u
                && value.surfaces.back().rawAcisData == surfacePayload
                && value.surfaces.back().dxfPayloadChunks.size() == 3u
                && value.surfaces.back().dxfPayloadChunks[0].m_groupCode == 1
                && value.surfaces.back().dxfPayloadChunks[0].m_offset == 0u
                && value.surfaces.back().dxfPayloadChunks[0].m_length == 3u
                && value.surfaces.back().dxfPayloadChunks[1].m_groupCode == 3
                && value.surfaces.back().dxfPayloadChunks[1].m_offset == 3u
                && value.surfaces.back().dxfPayloadChunks[1].m_length == 2u
                && value.surfaces.back().dxfPayloadChunks[2].m_groupCode == 310
                && value.surfaces.back().dxfPayloadChunks[2].m_offset == 5u
                && value.surfaces.back().dxfPayloadChunks[2].m_length == 2u
                && value.modelerGeometry[0].m_rawBytes
                    == std::vector<std::uint8_t>{'M', '\n'}
                && value.modelerGeometry[1].m_rawBytes == modelerPayload
                && value.modelerGeometry[1].m_dxfPayloadChunks.size() == 3u
                && value.modelerGeometry[1].m_dxfPayloadChunks[0].m_offset == 0u
                && value.modelerGeometry[1].m_dxfPayloadChunks[1].m_offset == 2u
                && value.modelerGeometry[1].m_dxfPayloadChunks[2].m_offset == 4u;
        };

        const std::size_t upperBudget = drawing.size() * 8u + 4096u;
        const std::string filename = binary ? binaryPath.string() : std::string{};
        dxfRW upperCodec(binary ? filename.c_str() : nullptr);
        upperCodec.setDxfReadRetainedByteBudget(upperBudget);
        DxfAcisCarrierBudgetCapture upperCapture;
        const bool upperRead = read(upperCodec, upperCapture, drawing);
        t.expect(upperRead && fullPayloadMatches(upperCapture),
                 "generated ASCII/Binary DXF preserves ordered surface and solid ACIS carrier chunks");
        if (!upperRead || !fullPayloadMatches(upperCapture))
            continue;

        std::size_t low = 0u;
        std::size_t high = upperBudget;
        while (low < high) {
            const std::size_t candidate = low + (high - low) / 2u;
            dxfRW candidateCodec(binary ? filename.c_str() : nullptr);
            candidateCodec.setDxfReadRetainedByteBudget(candidate);
            DxfAcisCarrierBudgetCapture candidateCapture;
            if (read(candidateCodec, candidateCapture, drawing)
                && fullPayloadMatches(candidateCapture))
                high = candidate;
            else
                low = candidate + 1u;
        }
        if (low == 0u) {
            t.expect(false, "ACIS carrier budget search finds a positive exact cap");
            continue;
        }

        dxfRW retryCodec(binary ? filename.c_str() : nullptr);
        retryCodec.setDxfReadRetainedByteBudget(low - 1u);
        DxfAcisCarrierBudgetCapture rejected;
        const bool rejectedRead = read(retryCodec, rejected, drawing);
        const DRW_OperationDiagnostic rejection =
            retryCodec.getLastDiagnostic();
        t.expect(!rejectedRead && rejection.cause
                            == DRW::OperationCause::ResourceLimit
                     && rejection.code == "dxf-retained-byte-budget"
                     && rejected.surfaces.size() == 2u
                     && rejected.modelerGeometry.size() == 1u
                     && rejected.modelerGeometry.front().m_rawBytes
                            == std::vector<std::uint8_t>{'M', '\n'},
                 "one-byte-under aggregate ACIS carrier budget refuses the second solid before callback publication");

        retryCodec.setDxfReadRetainedByteBudget(low);
        DxfAcisCarrierBudgetCapture retry;
        t.expect(read(retryCodec, retry, drawing)
                     && fullPayloadMatches(retry),
                 "same-facade exact retained-byte retry publishes all ASCII/Binary ACIS carrier chunks");
    }
}

void testDxfAppDataRetentionBudget(TestContext& t) {
    class LineParseProbe final : public DRW_Line {
    public:
        using DRW_Line::parseCode;
    };
    class LayerParseProbe final : public DRW_Layer {
    public:
        using DRW_Layer::parseCode;
    };

    const std::string group = "102\n{APP\n1\npayload\n102\n}\n";
    auto parseGroup = [&group](auto& model,
                               const std::shared_ptr<DxfReadRetainedBudget>& budget,
                               bool* terminalTokenConsumed = nullptr) {
        std::istringstream input(group);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        int code = 0;
        const bool parsed = reader->readRec(&code) && code == 102
            && model.parseCode(code, reader);
        if (terminalTokenConsumed != nullptr)
            *terminalTokenConsumed = reader->getStringView().empty();
        return parsed;
    };
    std::ostringstream binaryOutput(std::ios::out | std::ios::binary);
    dxfWriterBinary binaryWriter(&binaryOutput);
    const bool binaryGroupWritten = binaryWriter.writeString(102, "{APP")
        && binaryWriter.writeString(1, "payload")
        && binaryWriter.writeString(102, "}");
    const std::string binaryGroup = binaryOutput.str();
    bool binarySequenceValid = false;
    if (binaryGroupWritten) {
        std::istringstream input(binaryGroup,
                                 std::ios::in | std::ios::binary);
        dxfReaderBinary reader(&input);
        int code = 0;
        binarySequenceValid = reader.readRec(&code) && code == 102
            && reader.getStringView() == "{APP"
            && reader.readRec(&code) && code == 1
            && reader.getStringView() == "payload"
            && reader.readRec(&code) && code == 102
            && reader.getStringView() == "}"
            && !reader.readRec(&code);
    }
    t.expect(binarySequenceValid,
             "generated Binary DXF application-group tags are readable before parser ownership transfer");
    const auto parseBinaryGroup = [&binaryGroup, &binaryGroupWritten](
            auto& model,
            const std::shared_ptr<DxfReadRetainedBudget>& budget,
            bool* terminalTokenConsumed = nullptr) {
        if (!binaryGroupWritten)
            return false;
        std::istringstream input(binaryGroup,
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderBinary>(&input);
        reader->setRetainedByteBudget(budget);
        int code = 0;
        const bool parsed = reader->readRec(&code) && code == 102
            && model.parseCode(code, reader);
        if (terminalTokenConsumed != nullptr)
            *terminalTokenConsumed = reader->getStringView().empty();
        return parsed;
    };
    const auto appGroupMatches = [](const auto& model) {
        if (model.appData.size() != 1u || model.appData.front().size() != 3u)
            return false;
        auto value = model.appData.front().begin();
        const bool opener = value->type() == DRW_Variant::STRING
            && value->content.s != nullptr && *value->content.s == "APP";
        ++value;
        const bool payload = value->type() == DRW_Variant::STRING
            && value->content.s != nullptr && *value->content.s == "payload";
        ++value;
        const bool closer = value->type() == DRW_Variant::STRING
            && value->content.s != nullptr && *value->content.s == "}";
        return opener && payload && closer;
    };
    const auto minimumBudget = [&parseGroup, &appGroupMatches](auto makeModel) {
        std::size_t low = 0u;
        std::size_t high = 512u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            auto model = makeModel();
            auto budget = std::make_shared<DxfReadRetainedBudget>(middle);
            if (parseGroup(model, budget) && appGroupMatches(model)
                && !budget->exceeded())
                high = middle;
            else
                low = middle + 1u;
        }
        return low;
    };
    const std::size_t entityPeak = minimumBudget(
        [] { return LineParseProbe{}; });
    const std::size_t tableEntryPeak = minimumBudget(
        [] { return LayerParseProbe{}; });
    t.expect(entityPeak > 0u && entityPeak == tableEntryPeak,
             "entity and table-entry application groups expose the same measured retained-byte peak");
    const auto minimumBinaryBudget = [&parseBinaryGroup, &appGroupMatches](
            auto makeModel) {
        std::size_t low = 0u;
        std::size_t high = 512u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            auto model = makeModel();
            auto budget = std::make_shared<DxfReadRetainedBudget>(middle);
            if (parseBinaryGroup(model, budget) && appGroupMatches(model)
                && !budget->exceeded())
                high = middle;
            else
                low = middle + 1u;
        }
        return low;
    };
    const std::size_t binaryEntityPeak = minimumBinaryBudget(
        [] { return LineParseProbe{}; });
    const std::size_t binaryTableEntryPeak = minimumBinaryBudget(
        [] { return LayerParseProbe{}; });
    t.expect(binaryEntityPeak > 0u
                 && binaryEntityPeak == binaryTableEntryPeak,
             "Binary entity and table-entry application groups expose the same measured retained-byte peak");

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(entityPeak);
        LineParseProbe line;
        bool tokenConsumed = false;
        const bool parsed = parseGroup(line, budget, &tokenConsumed);
        t.expect(parsed && appGroupMatches(line) && tokenConsumed
                     && budget->used() == 11u,
                 "entity 102 application strings fit the exact generated parse peak and remain charged after reader teardown");
        LineParseProbe copy(line);
        line.reset();
        t.expect(budget->used() == 11u,
                 "a copied entity keeps its parsed application-group lease when the original is reset");
        copy.reset();
        t.expect(budget->used() == 0u,
                 "entity reset releases the final application-group string lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(entityPeak - 1u);
        LineParseProbe line;
        const bool parsed = parseGroup(line, budget);
        t.expect(!parsed && line.appData.empty() && budget->exceeded()
                     && budget->used() == 0u,
                 "entity application-group growth rejects one byte under the exact peak and rolls back partial group charges");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(tableEntryPeak);
        LayerParseProbe layer;
        bool tokenConsumed = false;
        const bool parsed = parseGroup(layer, budget, &tokenConsumed);
        t.expect(parsed && appGroupMatches(layer) && tokenConsumed
                     && budget->used() == 11u,
                 "table-entry 102 application strings share the same exact peak and owner-lifetime accounting");
        LayerParseProbe copy(layer);
        layer.reset();
        t.expect(budget->used() == 11u,
                 "a copied table entry keeps its application-group lease when the source entry is reset");
        copy.reset();
        t.expect(budget->used() == 0u,
                 "table-entry reset releases the final application-group string lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(tableEntryPeak - 1u);
        LayerParseProbe layer;
        const bool parsed = parseGroup(layer, budget);
        t.expect(!parsed && layer.appData.empty() && budget->exceeded()
                     && budget->used() == 0u,
                 "table-entry application-group failure rolls back partial retained strings");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(binaryEntityPeak);
        LineParseProbe line;
        bool tokenConsumed = false;
        const bool parsed = parseBinaryGroup(line, budget, &tokenConsumed);
        t.expect(parsed,
                 "Binary entity application group parses");
        t.expect(appGroupMatches(line),
                 "Binary entity application values survive reader teardown");
        t.expect(tokenConsumed,
                 "Binary entity application terminator token is transferred");
        t.expect(budget->used() == 11u,
                 "Binary entity application strings retain only their exact owner bytes");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(binaryEntityPeak - 1u);
        LineParseProbe line;
        const bool parsed = parseBinaryGroup(line, budget);
        t.expect(!parsed && line.appData.empty() && budget->exceeded()
                     && budget->used() == 0u,
                 "Binary entity application group rejects one byte under its measured peak and rolls back");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(binaryTableEntryPeak);
        LayerParseProbe layer;
        bool tokenConsumed = false;
        const bool parsed = parseBinaryGroup(layer, budget, &tokenConsumed);
        t.expect(parsed,
                 "Binary table-entry application group parses");
        t.expect(appGroupMatches(layer),
                 "Binary table-entry application values survive reader teardown");
        t.expect(tokenConsumed,
                 "Binary table-entry application terminator token is transferred");
        t.expect(budget->used() == 11u,
                 "Binary table-entry application strings retain only their exact owner bytes");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(
            binaryTableEntryPeak - 1u);
        LayerParseProbe layer;
        const bool parsed = parseBinaryGroup(layer, budget);
        t.expect(!parsed && layer.appData.empty() && budget->exceeded()
                     && budget->used() == 0u,
                 "Binary table-entry application group rejects one byte under its measured peak and rolls back");
    }
}

void testDxfAppDataHandleTokenTransfer(TestContext& t) {
    class LineParseProbe final : public DRW_Line {
    public:
        using DRW_Line::parseCode;
    };
    class LayerParseProbe final : public DRW_Layer {
    public:
        using DRW_Layer::parseCode;
    };

    std::ostringstream output(std::ios::out | std::ios::binary);
    dxfWriterBinary writer(&output);
    const bool written = writer.writeString(102, "{ACAD_REACTORS")
        && writer.writeString(330, "80")
        && writer.writeString(330, "81")
        && writer.writeString(102, "}")
        && writer.writeString(102, "{ACAD_XDICTIONARY")
        && writer.writeString(360, "90")
        && writer.writeString(102, "}");
    t.expect(written && !writer.hasWriteError(),
             "generated Binary DXF appData handle groups are writable");
    if (!written || writer.hasWriteError())
        return;
    const std::string records = output.str();
    const std::string asciiRecords =
        "102\n{ACAD_REACTORS\n330\n80\n330\n81\n102\n}\n"
        "102\n{ACAD_XDICTIONARY\n360\n90\n102\n}\n";
    const auto appDataMatches = [](const auto& model) {
        if (model.appData.size() != 2u
            || model.reactorHandles != std::vector<std::uint32_t>{0x80u, 0x81u}
            || model.xDictHandle != 0x90u)
            return false;
        auto group = model.appData.begin();
        const auto& reactors = *group++;
        const auto& xDictionary = *group;
        if (reactors.size() != 4u || xDictionary.size() != 3u)
            return false;
        const auto isString = [](const DRW_Variant& value, int code,
                                 const char* expected) {
            return value.code() == code
                && value.type() == DRW_Variant::STRING
                && value.content.s != nullptr
                && *value.content.s == expected;
        };
        auto reactorValue = reactors.begin();
        const bool reactorValues =
            isString(*reactorValue++, 102, "ACAD_REACTORS")
            && isString(*reactorValue++, 330, "80")
            && isString(*reactorValue++, 330, "81")
            && isString(*reactorValue, 102, "}");
        auto dictionaryValue = xDictionary.begin();
        const bool dictionaryValues =
            isString(*dictionaryValue++, 102, "ACAD_XDICTIONARY")
            && isString(*dictionaryValue++, 360, "90")
            && isString(*dictionaryValue, 102, "}");
        return reactorValues && dictionaryValues;
    };
    const auto parse = [&records, &asciiRecords, &appDataMatches](
            bool binary, auto& model,
            const std::shared_ptr<DxfReadRetainedBudget>& budget,
            bool* allTokensTransferred) {
        const std::string& source = binary ? records : asciiRecords;
        std::istringstream input(source,
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        bool transferred = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (code != 102 || !model.parseCode(code, reader)) {
                parsed = false;
                break;
            }
            transferred = transferred && reader->getStringView().empty();
        }
        if (allTokensTransferred != nullptr)
            *allTokensTransferred = transferred;
        return parsed && !budget->exceeded() && appDataMatches(model);
    };

    for (const bool binary : {false, true}) {
        auto entityBudget = std::make_shared<DxfReadRetainedBudget>(1024u);
        LineParseProbe line;
        bool entityTokensTransferred = false;
        const bool entityParsed = parse(binary, line, entityBudget,
                                        &entityTokensTransferred);
        t.expect(entityParsed && entityTokensTransferred
                     && entityBudget->used() > 0u,
                 "ASCII/Binary entity appData moves raw handle spellings while preserving parsed reactor/xDictionary references");

        auto tableBudget = std::make_shared<DxfReadRetainedBudget>(1024u);
        LayerParseProbe layer;
        bool tableTokensTransferred = false;
        const bool tableParsed = parse(binary, layer, tableBudget,
                                       &tableTokensTransferred);
        t.expect(tableParsed && tableTokensTransferred
                     && tableBudget->used() == entityBudget->used(),
                 "ASCII/Binary table-entry appData preserves the same handle spellings and retained owner bytes");
    }
}

void testDxfCapturedAppDataRetentionBudget(TestContext& t) {
    class AssociativeCapture final : public FuzzInterface {
    public:
        void addAssociativeObject(
                const DRW_AssociativeObject& value) override {
            ++typedCount;
            typed = value;
        }
        void addRawDxfObject(const DRW_RawDxfObject& value) override {
            rawObjects.push_back(value);
        }

        std::size_t typedCount {0u};
        DRW_AssociativeObject typed;
        std::vector<DRW_RawDxfObject> rawObjects;
    };

    const std::string name = "ACDBASSOCNETWORK";
    const std::string payload(32u, 'p');
    const std::string handle = "A1";
    const std::string owner = "20";
    const std::string opener = "{APP";
    const std::string closer = "}";
    const std::string afterGroup = "tail";
    const std::string drawing =
        "0\nSECTION\n2\nOBJECTS\n0\n" + name
        + "\n5\n" + handle + "\n330\n" + owner
        + "\n102\n" + opener + "\n1\n" + payload
        + "\n102\n" + closer + "\n1\n" + afterGroup
        + "\n0\nENDSEC\n0\nEOF\n";

    const auto run = [&drawing](std::size_t limit,
                                AssociativeCapture& sink,
                                dxfRW& codec) {
        codec.setDxfReadRetainedByteBudget(limit);
        std::string input = drawing;
        return codec.readAscii(&sink, false, input);
    };

    std::size_t lower = drawing.size();
    std::size_t upper = drawing.size() + 4096u;
    {
        dxfRW codec(nullptr);
        AssociativeCapture generous;
        t.expect(run(upper, generous, codec)
                     && generous.typedCount == 1u
                     && generous.rawObjects.size() == 1u,
                 "generated OBJECTS associative app-data case reaches typed and raw callbacks");
        if (generous.typedCount != 1u || generous.rawObjects.size() != 1u)
            return;
    }

    while (lower < upper) {
        const std::size_t middle = lower + (upper - lower) / 2u;
        dxfRW codec(nullptr);
        AssociativeCapture probe;
        if (run(middle, probe, codec))
            upper = middle;
        else
            lower = middle + 1u;
    }

    dxfRW exactCodec(nullptr);
    AssociativeCapture exact;
    const bool exactRead = run(lower, exact, exactCodec);
    const auto stringsMatch = [&]() {
        if (exact.typed.appData.size() != 1u
            || exact.typed.appData.front().size() != 3u)
            return false;
        auto value = exact.typed.appData.front().begin();
        const bool hasOpener = value->type() == DRW_Variant::STRING
            && value->content.s != nullptr && *value->content.s == "APP";
        ++value;
        const bool hasPayload = value->type() == DRW_Variant::STRING
            && value->content.s != nullptr && *value->content.s == payload;
        ++value;
        const bool hasCloser = value->type() == DRW_Variant::STRING
            && value->content.s != nullptr && *value->content.s == closer;
        return hasOpener && hasPayload && hasCloser;
    };
    t.expect(exactRead && exact.typedCount == 1u
                 && exact.rawObjects.size() == 1u
                 && exact.typed.m_recordName == name && stringsMatch(),
             "exact retained-byte admission preserves associative record name, typed app data, and following raw group");
    if (!exactRead || exact.rawObjects.size() != 1u)
        return;

    const DRW_RawDxfObject& raw = exact.rawObjects.front();
    const std::size_t rawStringBytes = name.size()
        + 2u * (handle.size() + owner.size() + opener.size()
                + payload.size() + closer.size() + afterGroup.size());
    const std::size_t typedStringBytes = name.size() + 3u
        + payload.size() + closer.size();
    t.expect(raw.name == name && raw.groups.size() == 6u
                 && raw.groups.back().code() == 1
                 && raw.groups.back().content.s != nullptr
                 && *raw.groups.back().content.s == afterGroup
                 && raw.m_retainedTextLease != nullptr
                 && raw.m_retainedTextLease->bytes() == rawStringBytes,
             "raw carrier lease accounts for name and both source/typed raw-group string copies");

    const auto retainedBudget = exactCodec.m_activeDxfReadRetainedBudget;
    t.expect(retainedBudget != nullptr
                 && retainedBudget->used() == rawStringBytes + typedStringBytes,
             "aggregate read lease includes raw carrier plus typed record-name and app-data destinations");

    exact.rawObjects.clear();
    t.expect(retainedBudget != nullptr
                 && retainedBudget->used() == typedStringBytes,
             "typed associative record and app-data lease remains after raw callback storage is released");
    exact.typed = DRW_AssociativeObject{};
    t.expect(retainedBudget != nullptr && retainedBudget->used() == 0u,
             "destroying the typed callback value releases its name and app-data retained-byte charges");

    if (lower > 0u) {
        dxfRW underCodec(nullptr);
        AssociativeCapture under;
        const bool underRead = run(lower - 1u, under, underCodec);
        t.expect(!underRead && under.typedCount == 0u
                     && under.rawObjects.empty()
                     && underCodec.getLastDiagnostic().cause
                            == DRW::OperationCause::ResourceLimit
                     && underCodec.getLastDiagnostic().code
                            == "dxf-retained-byte-budget",
                 "one-byte-under typed-projection admission refuses before either object callback");
    }
}

void testDxfTypedObjectRecordNameRetainedBudget(TestContext& t) {
    class ObjectNameCapture final : public FuzzInterface {
    public:
        void addDynamicBlockObject(
                const DRW_DynamicBlockObject& value) override {
            ++dynamicCount;
            dynamicObject = value;
        }
        void addAcShHistoryObject(
                const DRW_AcShHistoryObject& value) override {
            ++historyCount;
            historyObject = value;
        }
        void addRawDxfObject(const DRW_RawDxfObject& value) override {
            ++rawCount;
            rawObjects.push_back(value);
        }

        std::size_t dynamicCount {0u};
        std::size_t historyCount {0u};
        std::size_t rawCount {0u};
        DRW_DynamicBlockObject dynamicObject;
        DRW_AcShHistoryObject historyObject;
        std::vector<DRW_RawDxfObject> rawObjects;
    };

    const std::array<std::string, 2> names {{
        "BLOCKVISIBILITYPARAMETER", "ACSH_HISTORY_NODE"
    }};
    const std::string handle = "A1";
    const std::string owner = "20";

    for (const std::string& name : names) {
        const bool isDynamic = name == names.front();
        const std::string drawing =
            "0\nSECTION\n2\nOBJECTS\n0\n" + name
            + "\n5\n" + handle + "\n330\n" + owner
            + "\n0\nENDSEC\n0\nEOF\n";

        const auto run = [&drawing](std::size_t limit,
                                    ObjectNameCapture& sink,
                                    dxfRW& codec) {
            codec.setDxfReadRetainedByteBudget(limit);
            std::string input = drawing;
            return codec.readAscii(&sink, false, input);
        };

        std::size_t lower = drawing.size();
        std::size_t upper = drawing.size() + 4096u;
        {
            dxfRW codec(nullptr);
            ObjectNameCapture generous;
            t.expect(run(upper, generous, codec)
                         && generous.dynamicCount == (isDynamic ? 1u : 0u)
                         && generous.historyCount == (isDynamic ? 0u : 1u)
                         && generous.rawCount == 1u,
                     name + ": generated OBJECTS record reaches its typed and raw callbacks");
        }

        while (lower < upper) {
            const std::size_t middle = lower + (upper - lower) / 2u;
            dxfRW codec(nullptr);
            ObjectNameCapture probe;
            if (run(middle, probe, codec))
                upper = middle;
            else
                lower = middle + 1u;
        }

        dxfRW exactCodec(nullptr);
        ObjectNameCapture exact;
        const bool exactRead = run(lower, exact, exactCodec);
        const bool typedNameMatches = isDynamic
            ? exact.dynamicObject.m_recordName == name
            : exact.historyObject.m_recordName == name;
        t.expect(exactRead && typedNameMatches
                     && exact.dynamicCount == (isDynamic ? 1u : 0u)
                     && exact.historyCount == (isDynamic ? 0u : 1u)
                     && exact.rawCount == 1u && exact.rawObjects.size() == 1u,
                 name + ": exact admission preserves the typed record name and raw companion");
        if (!exactRead || exact.rawObjects.size() != 1u)
            continue;

        const std::size_t rawStringBytes = name.size()
            + 2u * (handle.size() + owner.size());
        const std::size_t typedStringBytes = name.size();
        const auto retainedBudget = exactCodec.m_activeDxfReadRetainedBudget;
        t.expect(retainedBudget != nullptr
                     && retainedBudget->used()
                            == rawStringBytes + typedStringBytes,
                 name + ": aggregate lease includes raw carrier and typed name destinations");

        exact.rawObjects.clear();
        t.expect(retainedBudget != nullptr
                     && retainedBudget->used() == typedStringBytes,
                 name + ": typed record-name lease remains after raw callback storage is released");
        if (isDynamic)
            exact.dynamicObject = DRW_DynamicBlockObject{};
        else
            exact.historyObject = DRW_AcShHistoryObject{};
        t.expect(retainedBudget != nullptr && retainedBudget->used() == 0u,
                 name + ": releasing the typed callback value releases its name charge");

        if (lower > 0u) {
            dxfRW underCodec(nullptr);
            ObjectNameCapture under;
            const bool underRead = run(lower - 1u, under, underCodec);
            t.expect(!underRead && under.dynamicCount == 0u
                         && under.historyCount == 0u && under.rawCount == 0u
                         && underCodec.getLastDiagnostic().cause
                                == DRW::OperationCause::ResourceLimit
                         && underCodec.getLastDiagnostic().code
                                == "dxf-retained-byte-budget",
                     name + ": one byte under refuses before typed or raw callback publication");
        }
    }
}

void testDxfCommonStringOwnerBudget(TestContext& t) {
    class LineParseProbe final : public DRW_Line {
    public:
        using DRW_Line::parseCode;
    };
    class LayerParseProbe final : public DRW_Layer {
    public:
        using DRW_Layer::parseCode;
    };

    const std::string entitySource =
        "8\nFIRST\n8\nGEOM\n6\nDASHED\n430\nBOOK$ENTRY\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(80u);
        LineParseProbe line;
        bool parsed = true;
        {
            std::istringstream input(entitySource);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code))
                parsed = parsed && line.parseCode(code, reader);
        }
        t.expect(parsed && line.layer == "GEOM" && line.lineType == "DASHED"
                     && line.colorName == "BOOK$ENTRY" && budget->used() == 20u,
                 "common entity text replacement retains only the live layer/linetype/color-book values at the exact peak");
        LineParseProbe copy(line);
        line.reset();
        t.expect(budget->used() == 20u,
                 "copied entity common strings keep their source-read lease after the source resets");
        copy.reset();
        t.expect(budget->used() == 0u,
                 "entity reset releases common parsed-string ownership");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(79u);
        LineParseProbe line;
        bool parsed = true;
        {
            std::istringstream input(entitySource);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!line.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded() && line.layer == "GEOM"
                     && line.lineType == "DASHED" && line.colorName.empty()
                     && budget->used() == 10u,
                 "one-byte-under common-field replacement rejects the new destination and preserves prior fields/charges");
        line.reset();
        t.expect(budget->used() == 0u,
                 "failed common-field replacement releases its remaining owner lease on reset");
    }

    const std::string tableSource = "2\nOLD\n2\nNAME\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(31u);
        LayerParseProbe layer;
        bool parsed = true;
        {
            std::istringstream input(tableSource);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code))
                parsed = parsed && layer.parseCode(code, reader);
        }
        t.expect(parsed && layer.name == "NAME" && budget->used() == 4u,
                 "table-entry name replacement retains only the live value at the exact peak");
        LayerParseProbe copy(layer);
        layer.reset();
        t.expect(budget->used() == 4u,
                 "copied table entry keeps its parsed name lease after source reset");
        copy.reset();
        t.expect(budget->used() == 0u,
                 "table-entry reset releases common name ownership");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(30u);
        LayerParseProbe layer;
        bool parsed = true;
        {
            std::istringstream input(tableSource);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!layer.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded() && layer.name == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under table-name replacement keeps the previous value intact on quota refusal");
        layer.reset();
        t.expect(budget->used() == 0u,
                 "table-name replacement refusal releases its lease on reset");
    }
}

void testDxfColorBookNameTokenTransfer(TestContext& t) {
    class LineParseProbe final : public DRW_Line {
    public:
        using DRW_Line::parseCode;
    };

    const std::string expected = u8"BOOK$Coloré";
    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        writer->setVersion("AC1032", true);
        writer->setCodePage("ANSI_1252");
        const bool wrote = writer->writeUtf8String(430, expected);
        t.expect(wrote && !writer->hasWriteError(),
                 "generated ASCII/Binary color-book name record is writable");
        if (!wrote || writer->hasWriteError())
            continue;
        const std::string records = output.str();

        const auto parseRecord = [&records, binary](
                std::size_t limit, LineParseProbe* destination,
                std::shared_ptr<DxfReadRetainedBudget>* outputBudget,
                bool* tokenConsumed) {
            std::istringstream input(records,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion("AC1032", true);
            reader->setCodePage("ANSI_1252");
            reader->setSemanticStringMode(true);
            auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            LineParseProbe line;
            const bool parsed = reader->readRec(&code) && code == 430
                && line.parseCode(code, reader);
            if (tokenConsumed != nullptr)
                *tokenConsumed = reader->getStringView().empty();
            if (destination != nullptr)
                *destination = line;
            if (outputBudget != nullptr)
                *outputBudget = budget;
            return parsed && !budget->exceeded();
        };

        std::size_t low = 0u;
        std::size_t high = records.size() * 16u + 4096u;
        while (low < high) {
            const std::size_t middle = low + (high - low) / 2u;
            if (parseRecord(middle, nullptr, nullptr, nullptr))
                high = middle;
            else
                low = middle + 1u;
        }
        const std::size_t exactCap = low;
        LineParseProbe admitted;
        std::shared_ptr<DxfReadRetainedBudget> admittedBudget;
        bool tokenConsumed = false;
        const bool exact = parseRecord(exactCap, &admitted, &admittedBudget,
                                       &tokenConsumed);
        t.expect(exact && tokenConsumed && admitted.colorName == expected
                     && admittedBudget != nullptr
                     && admittedBudget->used() == expected.size(),
                 "ASCII/Binary group 430 transfers a semantic color-book token into its exact retained owner");
        if (exact) {
            LineParseProbe copy(admitted);
            admitted.reset();
            t.expect(admittedBudget->used() == expected.size()
                         && copy.colorName == expected,
                     "copied color-book field keeps the transferred owner lease");
            copy.reset();
            t.expect(admittedBudget->used() == 0u,
                     "final color-book owner reset releases its retained-byte charge");
        }

        if (exactCap != 0u) {
            LineParseProbe rejected;
            std::shared_ptr<DxfReadRetainedBudget> rejectedBudget;
            const bool underCap = parseRecord(exactCap - 1u, &rejected,
                                              &rejectedBudget, nullptr);
            t.expect(!underCap && rejected.colorName.empty()
                         && rejectedBudget != nullptr
                         && rejectedBudget->exceeded()
                         && rejectedBudget->used() == 0u,
                     "one-byte-under semantic color-book admission refuses without retaining a partial value");
        }
    }
}

void testDxfEntityBoundaryTokenTransfer(TestContext& t) {
    for (const bool binary : {false, true}) {
        std::string records;
        if (binary) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfWriterBinary writer(&output);
            const bool wrote = writer.writeString(0, "LINE")
                && writer.writeString(0, "ENDSEC");
            t.expect(wrote && !writer.hasWriteError(),
                     "generated Binary DXF entity-boundary records are writable");
            if (!wrote || writer.hasWriteError())
                continue;
            records = output.str();
        } else {
            records = "0\nLINE\n0\nENDSEC\n";
        }

        std::istringstream input(records,
                                 std::ios::in | std::ios::binary);
        dxfRW codec(nullptr);
        codec.reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        int code = 0;
        const bool firstRead = codec.reader->readRec(&code) && code == 0;
        const dxfRW::DxfEntityBoundary firstBoundary = firstRead
            ? codec.setEntityBoundary(code)
            : dxfRW::DxfEntityBoundary::Error;
        t.expect(firstBoundary == dxfRW::DxfEntityBoundary::NextEntity
                     && codec.nextentity == "LINE"
                     && codec.reader->getStringView().empty(),
                 "ASCII/Binary entity boundary transfers the code-0 token into parser staging");

        const bool secondRead = codec.reader->readRec(&code) && code == 0;
        const dxfRW::DxfEntityBoundary secondBoundary = secondRead
            ? codec.setEntityBoundary(code)
            : dxfRW::DxfEntityBoundary::Error;
        t.expect(secondBoundary == dxfRW::DxfEntityBoundary::EndSection
                     && codec.nextentity == "ENDSEC"
                     && codec.reader->getStringView().empty(),
                 "transferred entity-boundary staging preserves ENDSEC routing and consumes the token");
    }
}
}
