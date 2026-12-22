#line 26415 "tests/hardening_tests.cpp"
constexpr int kNoHardeningCliCase = -1000;

int hardeningCliCases00Part1(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--dwg-security-object-budget-corpus") {
        TestContext focused;
        testDwgAggregateObjectBudget(focused);
        std::cout << "DWG object-map budget hostile-input corpus: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-security-budget-corpus") {
        TestContext focused;
        testDxfAggregateRecordBudget(focused);
        testDxfTokenByteBudget(focused);
        testDxfInputByteBudget(focused);
        std::cout << "DXF count/length hostile-input corpus: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--acsh-action-body-exact-span") {
        TestContext focused;
        testAcshActionBodyExactSpan(focused);
        std::cout << "ACSH action-body exact-span disposition: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dwg-modeler-history-handle-field") {
        TestContext focused;
        testDwgModelerHistoryHandleField(focused);
        std::cout << "DWG modeler History ID H field: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dxf-operation-admission") {
        TestContext focused;
        testDxfOperationAdmission(focused);
        std::cout << "DXF whole-operation admission: " << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--section-settings-color-code") {
        TestContext focused;
        testSectionSettingsDxfColorCode(focused);
        std::cout << "SECTION_SETTINGS DXF color-code compatibility: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-spline-point-component-order") {
        TestContext focused;
        testDxfSplinePointComponentOrder(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " SPLINE component-order assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF SPLINE component order: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--spatial-filter-dxf-validation") {
        TestContext focused;
        testSpatialFilterDxfValidation(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " SPATIAL_FILTER validation assertion(s) failed\n";
            return 1;
        }
        std::cout << "SPATIAL_FILTER DXF validation: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--hatch-boolean-dxf-domain") {
        TestContext focused;
        testHatchBooleanDxfDomain(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " HATCH Boolean-domain assertion(s) failed\n";
            return 1;
        }
        std::cout << "HATCH Boolean DXF domain: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--hatch-pattern-dxf-domains") {
        TestContext focused;
        testHatchPatternDxfDomains(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " HATCH pattern-domain assertion(s) failed\n";
            return 1;
        }
        std::cout << "HATCH pattern DXF domains: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ltype-alignment-dxf-domain") {
        TestContext focused;
        testLTypeAlignmentDxfDomain(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LTYPE alignment-domain assertion(s) failed\n";
            return 1;
        }
        std::cout << "LTYPE alignment DXF domain: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ltype-shape-number-dxf-width") {
        TestContext focused;
        testLTypeShapeNumberDxfWidth(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LTYPE shape-number width assertion(s) failed\n";
            return 1;
        }
        std::cout << "LTYPE shape-number DXF width: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ltype-standard-flag-dxf-domain") {
        TestContext focused;
        testLTypeStandardFlagDxfDomain(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LTYPE standard-flag assertion(s) failed\n";
            return 1;
        }
        std::cout << "LTYPE standard flag DXF domain: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ltype-element-flag-read-tolerance") {
        TestContext focused;
        testLTypeElementFlagReadTolerance(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LTYPE element-flag assertion(s) failed\n";
            return 1;
        }
        std::cout << "LTYPE element-flag read tolerance: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ltype-group9-encoded-length") {
        TestContext focused;
        testLTypeGroup9EncodedLength(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LTYPE group-9 length assertion(s) failed\n";
            return 1;
        }
        std::cout << "LTYPE group-9 encoded length: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--ltype-scale-header-domain") {
        TestContext focused;
        testDxfLinetypeScaleHeaderDomain(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LTYPE scale HEADER assertion(s) failed\n";
            return 1;
        }
        std::cout << "LTYPE scale HEADER domain: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--linetype-display-scale-domains") {
        TestContext focused;
        testDxfLinetypeDisplayScaleDomains(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " linetype display-scale assertion(s) failed\n";
            return 1;
        }
        std::cout << "Linetype display-scale domains: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-measurement-header-domain") {
        TestContext focused;
        testDxfMeasurementHeaderDomain(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MEASUREMENT HEADER assertion(s) failed\n";
            return 1;
        }
        std::cout << "MEASUREMENT HEADER domain: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-ucs-base-header-fields") {
        TestContext focused;
        testDxfUcsBaseHeaderFields(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " UCS base HEADER assertion(s) failed\n";
            return 1;
        }
        std::cout << "UCS base HEADER fields: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-insunits-header-domain") {
        TestContext focused;
        testDxfInsunitsHeaderDomain(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " INSUNITS HEADER assertion(s) failed\n";
            return 1;
        }
        std::cout << "INSUNITS HEADER domain: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-lineweight-header-domains") {
        TestContext focused;
        testDxfLineweightHeaderDomains(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " lineweight HEADER assertion(s) failed\n";
            return 1;
        }
        std::cout << "Lineweight HEADER domains: PASS\n";
        return 0;
    }
    return kNoHardeningCliCase;
}

int hardeningCliCases00Part2(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-orientation-attribute-header-domains") {
        TestContext focused;
        testDxfOrientationAttributeHeaderDomains(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " orientation/attribute HEADER assertion(s) failed\n";
            return 1;
        }
        std::cout << "Orientation/attribute HEADER domains: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-attribute-prompt-header-domains") {
        TestContext focused;
        testDxfAttributePromptHeaderDomains(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " attribute prompt HEADER assertion(s) failed\n";
            return 1;
        }
        std::cout << "Attribute prompt HEADER domains: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-mesh-crease-value-domains") {
        TestContext focused;
        testDxfMeshCreaseValueDomains(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MESH crease-domain assertion(s) failed\n";
            return 1;
        }
        std::cout << "MESH crease value domains: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-geodata-modern-text-preflight") {
        TestContext focused;
        testDxfGeoDataModernTextPreflightView(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " GEODATA text-preflight assertion(s) failed\n";
            return 1;
        }
        std::cout << "GEODATA text preflight: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-writer-output-property") {
        TestContext focused;
        testDxfWriterOutputProperty(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DXF writer-output assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF writer output property: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-ltype-retained-owner-budget") {
        TestContext focused;
        testDxfLTypeRetainedTextBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LTYPE retained-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "LTYPE retained-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-mline-style-description-owner-budget") {
        TestContext focused;
        testDxfMLineStyleDescriptionOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MLINESTYLE description-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "MLINESTYLE description-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-mline-style-linetype-owner-budget") {
        TestContext focused;
        testDxfMLineStyleLinetypeOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MLINESTYLE linetype-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "MLINESTYLE linetype-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-mleaderstyle-text-owner-budget") {
        TestContext focused;
        testDxfMLeaderStyleTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MLEADERSTYLE text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "MLEADERSTYLE text-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-mleader-entity-text-owner-budget") {
        TestContext focused;
        testDxfMLeaderEntityTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MLEADER entity text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "MLEADER entity text-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-mleader-text-callback-budget") {
        TestContext focused;
        testDxfMLeaderTextCallbackBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MLEADER callback-budget assertion(s) failed\n";
            return 1;
        }
        std::cout << "MLEADER text callback budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-mpolygon-fill-color-callback-budget") {
        TestContext focused;
        testDxfMPolygonFillColorCallbackBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MPOLYGON callback-budget assertion(s) failed\n";
            return 1;
        }
        std::cout << "MPOLYGON fill-color callback budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-visualstyle-description-owner-budget") {
        TestContext focused;
        testDxfVisualStyleDescriptionOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " VISUALSTYLE description-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "VISUALSTYLE description-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-group-description-owner-budget") {
        TestContext focused;
        testDxfGroupDescriptionOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " GROUP description-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "GROUP description-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-textstyle-font-owner-budget") {
        TestContext focused;
        testDxfTextstyleTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " STYLE font-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "STYLE font-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-dimstyle-text-owner-budget") {
        TestContext focused;
        testDxfDimstyleTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DIMSTYLE text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DIMSTYLE text-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-dimension-name-owner-budget") {
        TestContext focused;
        testDxfDimensionBlockNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DIMENSION block-name owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DIMENSION block-name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-dimstyle-typed-variant-budget") {
        TestContext focused;
        testDxfDimstyleVariantNodeBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DIMSTYLE typed-variant budget assertion(s) failed\n";
            return 1;
        }
        std::cout << "DIMSTYLE typed-variant budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-header-typed-variant-budget") {
        TestContext focused;
        testDxfHeaderVariantNodeBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " HEADER typed-variant budget assertion(s) failed\n";
            return 1;
        }
        std::cout << "HEADER typed-variant budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-xrecord-typed-variant-budget") {
        TestContext focused;
        testDxfXRecordVariantNodeBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " XRECORD typed-variant budget assertion(s) failed\n";
            return 1;
        }
        std::cout << "XRECORD typed-variant budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-appdata-retained-owner-budget") {
        TestContext focused;
        testDxfAppDataRetentionBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " application-data retained-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF application-data retained-owner budget: PASS\n";
        return 0;
    }
    return kNoHardeningCliCase;
}

int hardeningCliCases00(int argc, char** argv) {
    const int first = hardeningCliCases00Part1(argc, argv);
    if (first != kNoHardeningCliCase) return first;
    return hardeningCliCases00Part2(argc, argv);
}
int hardeningCliCases01Part1(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--dxf-appdata-handle-token-transfer") {
        TestContext focused;
        testDxfAppDataHandleTokenTransfer(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " appData handle-token transfer assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF appData handle-token transfer: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-application-raw-typed-variant-budget") {
        TestContext focused;
        testDxfApplicationAndRawVariantNodeBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " application/raw typed-variant assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF application/raw typed-variant budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-xdata-string-owner-budget") {
        TestContext focused;
        testDxfXDataStringOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " XDATA string-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF XDATA string ownership: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-captured-appdata-retained-budget") {
        TestContext focused;
        testDxfCapturedAppDataRetentionBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " captured app-data retained-byte assertion(s) failed\n";
            return 1;
        }
        std::cout << "Captured app-data retained-byte budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-typed-object-name-retained-budget") {
        TestContext focused;
        testDxfTypedObjectRecordNameRetainedBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " typed OBJECTS record-name retained-byte assertion(s) failed\n";
            return 1;
        }
        std::cout << "Typed OBJECTS record-name retained-byte budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-table-typed-variant-budget") {
        TestContext focused;
        testDxfTableTypedVariantNodeBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " TABLE typed-variant budget assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF TABLE typed-variant budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-lofted-surface-typed-variant-budget") {
        TestContext focused;
        testDxfLoftedSurfaceVariantNodeBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LOFTEDSURFACE typed-variant budget assertion(s) failed\n";
            return 1;
        }
        std::cout << "LOFTEDSURFACE typed-variant budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-acis-carrier-retained-budget") {
        TestContext focused;
        testDxfAcisCarrierRetainedBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DXF ACIS carrier retained-byte assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF ACIS carrier retained-byte budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-modeler-text-direct-append") {
        TestContext focused;
        testDxfModelerTextDirectAppend(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " modeler text direct-append assertion(s) failed\n";
            return 1;
        }
        std::cout << "Modeler text direct append: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-group-310-direct-decode") {
        TestContext focused;
        testDxfGroup310DirectDecode(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DXF group-310 direct-decode assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF group-310 direct decode: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-modeler-uid-owner-budget") {
        TestContext focused;
        testDxfModelerUidOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " modeler UID owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF modeler UID owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-section-object-name-owner-budget") {
        TestContext focused;
        testDxfSectionObjectNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " SECTIONOBJECT name-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "SECTIONOBJECT name-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--sectionobject-indicator-color-groups") {
        TestContext focused;
        testSectionObjectIndicatorColorDxfGroups(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " SECTIONOBJECT color-group assertion(s) failed\n";
            return 1;
        }
        std::cout << "SECTIONOBJECT indicator-color groups: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-shape-style-name-owner-budget") {
        TestContext focused;
        testDxfShapeStyleNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " SHAPE style-name owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "SHAPE style-name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-geopositionmarker-notes-owner-budget") {
        TestContext focused;
        testDxfGeoPositionMarkerNotesOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " GEOPOSITIONMARKER notes-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "GEOPOSITIONMARKER notes-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-borrowed-subclass-markers") {
        TestContext focused;
        testDxfBorrowedSubclassMarkers(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " borrowed subclass-marker assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF borrowed subclass markers: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-raw-carrier-retention-budget") {
        TestContext focused;
        testDxfRawCarrierRetentionBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " raw-carrier retention assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF raw-carrier retention budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-unknown-table-name-view") {
        TestContext focused;
        testDxfUnknownTableNameView(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " unknown-table-name assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF unknown-table-name view: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-mtext-borrowed-chunk-view") {
        TestContext focused;
        testDxfMTextAssemblyBudget(focused);
        testDxfMTextBorrowedChunkView(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MTEXT borrowed-chunk assertion(s) failed\n";
            return 1;
        }
        std::cout << "MTEXT borrowed chunk view: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-mtext-background-color-name-owner-budget") {
        TestContext focused;
        testDxfMTextBackgroundColorNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MTEXT background color-name owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "MTEXT background color-name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-insert-block-name-owner-budget") {
        TestContext focused;
        testDxfInsertBlockNameOwnerBudget(focused);
        testDxfInsertBlockNameCallbackBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " INSERT block-name owner/callback assertion(s) failed\n";
            return 1;
        }
        std::cout << "INSERT block-name owner/callback budget: PASS\n";
        return 0;
    }
    return kNoHardeningCliCase;
}

int hardeningCliCases01Part2(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--dxf-hatch-text-owner-budget") {
        TestContext focused;
        testDxfHatchTextOwnerBudget(focused);
        testDxfMPolygonFillColorNameOwnerBudget(focused);
        testDxfHatchGradientStopTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " HATCH text owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "HATCH text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-sunstudy-text-owner-budget") {
        TestContext focused;
        testDxfSunStudyTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " SUNSTUDY text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "SUNSTUDY text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-vport-view-ambient-color-name-owner-budget") {
        TestContext focused;
        testDxfVportViewAmbientColorNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " VPORT/VIEW ambient-name owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "VPORT/VIEW ambient color-name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-vport-view-ambient-name-callback-budget") {
        TestContext focused;
        testDxfVportViewAmbientNameCallbackBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " VPORT/VIEW callback-boundary assertion(s) failed\n";
            return 1;
        }
        std::cout << "VPORT/VIEW ambient-name callback budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-ole2frame-client-callback-budget") {
        TestContext focused;
        testDxfOle2FrameClientCallbackBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " OLE2FRAME callback-boundary assertion(s) failed\n";
            return 1;
        }
        std::cout << "OLE2FRAME client callback budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-imagedef-name-owner-budget") {
        TestContext focused;
        testDxfImageDefNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " IMAGEDEF filename-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "IMAGEDEF filename-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-material-text-owner-budget") {
        TestContext focused;
        testDxfMaterialTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MATERIAL text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "MATERIAL text-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-underlay-text-owner-budget") {
        TestContext focused;
        testDxfUnderlayDefinitionTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " UNDERLAYDEFINITION text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "UNDERLAYDEFINITION text-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-scale-name-owner-budget") {
        TestContext focused;
        testDxfScaleNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " SCALE name-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "SCALE name-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-scale-units-domain") {
        TestContext focused;
        testDxfScaleUnitDomain(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " SCALE unit-domain assertion(s) failed\n";
            return 1;
        }
        std::cout << "SCALE units domain: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-scale-flag-output-guard") {
        TestContext focused;
        testDxfScaleFlagOutputGuard(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " SCALE flag-output assertion(s) failed\n";
            return 1;
        }
        std::cout << "SCALE flag output guard: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-pointclouddef-filename-owner-budget") {
        TestContext focused;
        testDxfPointCloudDefFilenameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " POINTCLOUDDEFINITION filename-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "POINTCLOUDDEFINITION filename-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-pointcloudex-name-owner-budget") {
        TestContext focused;
        testDxfPointCloudExNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " POINTCLOUDEX name-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "POINTCLOUDEX name-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-pointcloud-text-owner-budget") {
        TestContext focused;
        testDxfPointCloudTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " POINTCLOUD text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "POINTCLOUD text-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-pointcloud-colormap-scheme-owner-budget") {
        TestContext focused;
        testDxfPointCloudColorMapSchemeOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " POINTCLOUDCOLORMAP scheme-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "POINTCLOUDCOLORMAP scheme-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-layer-text-owner-budget") {
        TestContext focused;
        testDxfLayerTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LAYER text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "LAYER text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-mline-style-name-owner-budget") {
        TestContext focused;
        testDxfMLineStyleNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MLINE style-name owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "MLINE style-name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-tablestyle-name-owner-budget") {
        TestContext focused;
        testDxfTableStyleNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " TABLESTYLE name-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "TABLESTYLE name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-dictionaryvar-value-owner-budget") {
        TestContext focused;
        testDxfDictionaryVarValueOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DICTIONARYVAR value-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DICTIONARYVAR value owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-dictionary-entry-name-owner-budget") {
        TestContext focused;
        testDxfDictionaryEntryNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DICTIONARY entry-name owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DICTIONARY entry-name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-layer-index-entry-name-owner-budget") {
        TestContext focused;
        testDxfLayerIndexEntryNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LAYER_INDEX entry-name owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "LAYER_INDEX entry-name owner budget: PASS\n";
        return 0;
    }
    return kNoHardeningCliCase;
}

int hardeningCliCases01(int argc, char** argv) {
    const int first = hardeningCliCases01Part1(argc, argv);
    if (first != kNoHardeningCliCase) return first;
    return hardeningCliCases01Part2(argc, argv);
}
int hardeningCliCases02Part1(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--dxf-render-settings-text-owner-budget") {
        TestContext focused;
        testDxfRenderSettingsTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " RENDERSETTINGS text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "RENDERSETTINGS text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-viewport-text-owner-budget") {
        TestContext focused;
        testDxfViewportTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " VIEWPORT text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "VIEWPORT text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-layerfilter-name-owner-budget") {
        TestContext focused;
        testDxfLayerFilterNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LAYERFILTER name-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "LAYERFILTER name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-lightlist-name-owner-budget") {
        TestContext focused;
        testDxfLightListNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LIGHTLIST name-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "LIGHTLIST name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-dimassoc-xref-text-owner-budget") {
        TestContext focused;
        testDxfDimensionAssociationXrefTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DIMASSOC XREF text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DIMASSOC XREF text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-datalink-text-owner-budget") {
        TestContext focused;
        testDxfDataLinkTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DATALINK text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DATALINK text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-table-cell-text-owner-budget") {
        TestContext focused;
        testDxfTableCellTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " TABLE cell text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "TABLE cell text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-geodata-text-owner-budget") {
        TestContext focused;
        testDxfGeoDataTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " GEODATA text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "GEODATA text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-class-parser-retained-text-budget") {
        TestContext focused;
        testDxfClassParserRetainedTextBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DXF CLASSES retained-text assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF CLASSES parser retained-text budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-block-record-parser-retained-budget") {
        TestContext focused;
        testDxfBlockRecordParserRetainedBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " BLOCK_RECORD retained-budget assertion(s) failed\n";
            return 1;
        }
        std::cout << "BLOCK_RECORD parser retained-byte budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-section-text-owner-budget") {
        TestContext focused;
        testDxfSectionTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " SECTION_SETTINGS text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "SECTION_SETTINGS text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-xrecord-string-owner-budget") {
        TestContext focused;
        testDxfXRecordStringOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " XRECORD string-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "XRECORD string owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-dbcolor-book-name-owner-budget") {
        TestContext focused;
        testDxfDbColorBookNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DBCOLOR book/name owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DBCOLOR book/name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-color-book-name-token-transfer") {
        TestContext focused;
        testDxfColorBookNameTokenTransfer(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " color-book name token-transfer assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF color-book name token transfer: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-entity-boundary-token-transfer") {
        TestContext focused;
        testDxfEntityBoundaryTokenTransfer(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " entity-boundary token-transfer assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF entity-boundary token transfer: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-dimension-block-name-owner-budget") {
        TestContext focused;
        testDxfDimensionBlockNameOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DIMENSION block-name owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "DIMENSION block-name owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-modeldoc-viewstyle-text-owner-budget") {
        TestContext focused;
        testDxfModelDocViewStyleTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " model-document view-style text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "model-document view-style text owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-viewstyle-subclass-marker-budget") {
        TestContext focused;
        testDxfViewStyleSubclassMarkerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " view-style subclass-marker assertion(s) failed\n";
            return 1;
        }
        std::cout << "view-style subclass-marker state: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-geodata-civil-marker-views") {
        TestContext focused;
        testDxfGeoDataCivilMarkerViews(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " GEODATA Civil-marker assertion(s) failed\n";
            return 1;
        }
        std::cout << "GEODATA Civil-marker views: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-persubentmgr-raw-only") {
        TestContext focused;
        testAssociativePersistentSubentityRawOnly(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " PERSUBENTMGR raw-only assertion(s) failed\n";
            return 1;
        }
        std::cout << "PERSUBENTMGR raw-only disposition: PASS\n";
        return 0;
    }
    return kNoHardeningCliCase;
}

int hardeningCliCases02Part2(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--dxf-navisworks-path-owner-budget") {
        TestContext focused;
        testDxfNavisworksPathOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " NAVISWORKSMODELDEF path-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "NAVISWORKSMODELDEF path-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-plot-settings-text-owner-budget") {
        TestContext focused;
        testDxfPlotSettingsTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " PLOTSETTINGS text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "PLOTSETTINGS text-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-layout-plotsettings-text-owner-budget") {
        TestContext focused;
        testDxfLayoutPlotSettingsTextOwnerBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " LAYOUT plot-prefix text-owner assertion(s) failed\n";
            return 1;
        }
        std::cout << "LAYOUT plot-prefix text-owner budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-modern-compatible-text-writer-pass-through") {
        TestContext focused;
        testDxfModernCompatibleTextWriterPassThrough(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " modern compatible text-writer assertion(s) failed\n";
            return 1;
        }
        std::cout << "Modern compatible text-writer pass-through: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-modern-compatible-mtext-newline-overlay") {
        TestContext focused;
        testDxfModernCompatibleMTextNewlineOverlay(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " modern compatible MTEXT assertion(s) failed\n";
            return 1;
        }
        std::cout << "Modern compatible MTEXT newline overlay: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--dxf-geodata-modern-text-preflight-view") {
        TestContext focused;
        testDxfGeoDataModernTextPreflightView(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " GEODATA text-preflight assertion(s) failed\n";
            return 1;
        }
        std::cout << "GEODATA modern text-preflight view: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-modeler-text-chunk-borrow") {
        TestContext focused;
        testDxfModelerTextChunkBorrow(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " modeler-text chunk-borrow assertion(s) failed\n";
            return 1;
        }
        std::cout << "Modeler-text chunk borrow: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-acds-qualification-hex-view") {
        TestContext focused;
        testDxfAcdsQualificationHexView(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " ACDSDATA qualification hex-view assertion(s) failed\n";
            return 1;
        }
        std::cout << "ACDSDATA qualification hex view: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-binary-chunk-stack-buffer") {
        TestContext focused;
        testDxfBinaryChunkStackBuffer(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DXF binary-chunk assertion(s) failed\n";
            return 1;
        }
        std::cout << "DXF binary chunk stack buffer: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-ole-binary-chunk-stack-buffer") {
        TestContext focused;
        testDxfOleBinaryChunkStackBuffer(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " OLE binary-chunk assertion(s) failed\n";
            return 1;
        }
        std::cout << "OLE binary chunk stack buffer: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-raw-section-writer-common-path") {
        TestContext focused;
        testDxfRawSectionWriterCommonPath(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " raw-section writer assertion(s) failed\n";
            return 1;
        }
        std::cout << "Raw-section writer common path: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-proxy-application-marker") {
        TestContext focused;
        testProxySubclassMarkerIsIgnoredInsideApplicationGroups(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " proxy application-marker assertion(s) failed\n";
            return 1;
        }
        std::cout << "Proxy application-marker capture: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-proxy-subclass-marker-view") {
        TestContext focused;
        testProxySubclassMarkerUsesBorrowedView(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " proxy subclass-marker view assertion(s) failed\n";
            return 1;
        }
        std::cout << "Proxy subclass-marker borrowed view: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-proxy-retained-budget") {
        TestContext focused;
        testProxyEntityPayloadRetainedBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " proxy retained-budget assertion(s) failed\n";
            return 1;
        }
        std::cout << "Proxy retained-byte budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-proxy-object-id-terminator") {
        TestContext focused;
        testProxyObjectIdSectionTerminator(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " proxy object-id assertion(s) failed\n";
            return 1;
        }
        std::cout << "Proxy object-id handle parsing: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-raw-object-name-retained-budget") {
        TestContext focused;
        testRawDxfObjectNameRetainedBudget(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " raw-object-name assertion(s) failed\n";
            return 1;
        }
        std::cout << "Raw-object-name retained-byte budget: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dimassoc-unsupported-detail") {
        TestContext focused;
        testDimensionAssociationUnsupportedDetailGuard(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DIMASSOC unsupported-detail assertion(s) failed\n";
            return 1;
        }
        std::cout << "DIMASSOC unsupported-detail guard: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dimassoc-documented-scalar-fields") {
        TestContext focused;
        testDimensionAssociationDocumentedScalarFields(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " DIMASSOC documented-field assertion(s) failed\n";
            return 1;
        }
        std::cout << "DIMASSOC documented scalar fields: PASS\n";
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--mleader-group172-validation") {
        TestContext focused;
        testMLeaderParserStateCopyIsolation(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MLEADER group-172 assertion(s) failed\n";
            return 1;
        }
        std::cout << "MLEADER group-172 validation: PASS\n";
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--mleader-context-roundtrip") {
        TestContext focused;
        testMLeaderDxfContextRoundTrip(focused);
        if (focused.failures != 0) {
            std::cerr << focused.failures
                      << " MLEADER context round-trip assertion(s) failed\n";
            return 1;
        }
        std::cout << "MLEADER context round-trip: PASS\n";
        return 0;
    }
    if (argc == 2
        && std::string(argv[1]) == "--repeated-dxf-record-robustness") {
        TestContext focused;
        testRepeatedDxfRecordRobustness(focused);
        std::cout << "Repeated DXF record robustness: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    return kNoHardeningCliCase;
}

int hardeningCliCases02(int argc, char** argv) {
    const int first = hardeningCliCases02Part1(argc, argv);
    if (first != kNoHardeningCliCase) return first;
    return hardeningCliCases02Part2(argc, argv);
}
void testDxfTextAlignmentBounds(TestContext& t) {
    const auto check = [&t](auto& entity, int code, int limit, const auto& field) {
        const auto read = [&](int value) {
            return parseDxfRecords(entity, std::to_string(code) + "\n"
                                   + std::to_string(value) + "\n");
        };
        for (int invalid : {-1, limit + 1, 8, 32767}) {
            const bool initialized = read(limit);
            const bool rejected = !read(invalid);
            const bool preserved = static_cast<int>(field) == limit;
            const bool retried = read(1) && static_cast<int>(field) == 1;
            t.expect(initialized && rejected && preserved && retried,
                     "DXF text alignment rejects invalid group " + std::to_string(code));
        }
    };
    ExposedText text;
    ExposedMText mtext;
    ExposedAttrib attrib;
    ExposedAttdef definition;
    check(text, 72, DRW_Text::HFit, text.alignH);
    check(text, 73, DRW_Text::VTop, text.alignV);
    check(mtext, 72, DRW_Text::HFit, mtext.alignH);
    check(attrib, 74, DRW_Text::VTop, attrib.alignV);
    check(definition, 74, DRW_Text::VTop, definition.alignV);
    ExposedMText columns;
    t.expect(parseDxfRecords(columns, "101\nEmbedded Object\n72\n32\n73\n1\n")
                 && columns.m_r2018ColumnCount == 32
                 && columns.m_r2018ColumnAutoHeight,
             "MTEXT column count and auto-height retain their own domains");
    t.expect(parseDxfRecords(attrib, "73\n999\n") && attrib.m_fieldLength == 999
                 && parseDxfRecords(mtext, "73\n65535\n")
                 && mtext.linespacingStyle == 65535,
             "Attribute field length and MTEXT spacing retain their own domains");
}

int main(int argc, char** argv) {
    const int hardeningCliCases00Result = hardeningCliCases00(argc, argv);
    if (hardeningCliCases00Result != kNoHardeningCliCase)
        return hardeningCliCases00Result;
    const int hardeningCliCases01Result = hardeningCliCases01(argc, argv);
    if (hardeningCliCases01Result != kNoHardeningCliCase)
        return hardeningCliCases01Result;
    const int hardeningCliCases02Result = hardeningCliCases02(argc, argv);
    if (hardeningCliCases02Result != kNoHardeningCliCase)
        return hardeningCliCases02Result;
    TestContext context;
    testSectionSettingsDxfColorCode(context);
    testImageAdjustmentCarrierDomains(context);
    testAssociativePersistentSubentityRawOnly(context);
    testSpatialFilterDxfValidation(context);
    testDxfOperationAdmission(context);
    testDxfLinetypeDisplayScaleDomains(context);
    testDxfMeasurementHeaderDomain(context);
    testDxfInsunitsHeaderDomain(context);
    testDxfLineweightHeaderDomains(context);
    testDxfOrientationAttributeHeaderDomains(context);
    testDxfAttributePromptHeaderDomains(context);
    testDxfMeshCreaseValueDomains(context);
    testLeaderAdvisoryCountState(context);
    testPublicOwnershipContracts(context);
    testEmbeddedAttributeTextRouting(context);
    testCheckedArithmetic(context);
    testNullAndOwnershipContracts(context);
    testMalformedInMemoryInputs(context);
    testDxfWriterOutputProperty(context);
    testDxfReadFuzzSmoke(context);
    testDwgReadFuzzSmoke(context);
    testDxfReadAsciiResetsFormatState(context);
    testEntityApplicationGroups(context);
    testDxfReadResetsHeaderState(context);
    testDwgReadResetsVersionState(context);
    testDxfAggregateRecordBudget(context);
    testRepeatedDxfRecordRobustness(context);
    testDxfTokenByteBudget(context);
    testDxfInputByteBudget(context);
    testDxfOwnedSnapshotBudget(context);
    testDxfReaderRecordTextBudget(context);
    testDxfMTextAssemblyBudget(context);
    testDxfAppDataRetentionBudget(context);
    testDxfAppDataHandleTokenTransfer(context);
    testDxfCapturedAppDataRetentionBudget(context);
    testDxfTypedObjectRecordNameRetainedBudget(context);
    testDxfCommonStringOwnerBudget(context);
    testDxfColorBookNameTokenTransfer(context);
    testDxfEntityBoundaryTokenTransfer(context);
    testDxfLTypeRetainedTextBudget(context);
    testDxfMLineStyleDescriptionOwnerBudget(context);
    testDxfMLineStyleLinetypeOwnerBudget(context);
    testDxfXRecordStringOwnerBudget(context);
    testDxfDbColorBookNameOwnerBudget(context);
    testDxfMLeaderStyleTextOwnerBudget(context);
    testDxfMLeaderEntityTextOwnerBudget(context);
    testDxfMLeaderTextCallbackBudget(context);
    testDxfVisualStyleDescriptionOwnerBudget(context);
    testDxfGroupDescriptionOwnerBudget(context);
    testDxfImageDefNameOwnerBudget(context);
    testDxfMaterialTextOwnerBudget(context);
    testDxfUnderlayDefinitionTextOwnerBudget(context);
    testDxfScaleNameOwnerBudget(context);
    testDxfPointCloudDefFilenameOwnerBudget(context);
    testDxfPointCloudExNameOwnerBudget(context);
    testDxfPointCloudTextOwnerBudget(context);
    testDxfPointCloudColorMapSchemeOwnerBudget(context);
    testDxfLayerTextOwnerBudget(context);
    testDxfTableStyleNameOwnerBudget(context);
    testDxfDictionaryVarValueOwnerBudget(context);
    testDxfDictionaryEntryNameOwnerBudget(context);
    testDxfLayerIndexEntryNameOwnerBudget(context);
    testDxfRenderSettingsTextOwnerBudget(context);
    testDxfViewportTextOwnerBudget(context);
    testDxfLayerFilterNameOwnerBudget(context);
    testDxfLightListNameOwnerBudget(context);
    testDxfDimensionAssociationXrefTextOwnerBudget(context);
    testDxfDataLinkTextOwnerBudget(context);
    testDxfTableCellTextOwnerBudget(context);
    testDxfGeoDataTextOwnerBudget(context);
    testDxfClassParserRetainedTextBudget(context);
    testDxfSectionTextOwnerBudget(context);
    testDxfModelDocViewStyleTextOwnerBudget(context);
    testDxfViewStyleSubclassMarkerBudget(context);
    testDxfNavisworksPathOwnerBudget(context);
    testDxfPlotSettingsTextOwnerBudget(context);
    testDxfLayoutPlotSettingsTextOwnerBudget(context);
    testDxfTextStyleOwnerBudget(context);
    testDxfTextValueOwnerBudget(context);
    testDxfDimstyleTextOwnerBudget(context);
    testDxfArcAlignedFontOwnerBudget(context);
    testDxfArcAlignedD2TRetentionBudget(context);
    testDxfAttribTagOwnerBudget(context);
    testDxfAttdefPromptOwnerBudget(context);
    testDxfDimensionStyleOwnerBudget(context);
    testDxfDimensionTextOwnerBudget(context);
    testDxfDimensionBlockNameOwnerBudget(context);
    testDxfToleranceTextOwnerBudget(context);
    testDxfToleranceStyleNameOwnerBudget(context);
    testDxfBlockXrefPathOwnerBudget(context);
    testDxfBlockNameOwnerBudget(context);
    testDxfMLineStyleNameOwnerBudget(context);
    testDxfOle2FrameClientOwnerBudget(context);
    testDxfLeaderStyleOwnerBudget(context);
    testDxfXDataStringOwnerBudget(context);
    testDxfRawCarrierRetentionBudget(context);
    testEmptyRawCarrierNameRetention(context);
    testDxfMTextDecodeWorkBudget(context);
    testDxfXdataVariantNodeBudget(context);
    testDxfApplicationAndRawVariantNodeBudget(context);
    testDxfTableTypedVariantNodeBudget(context);
    testDxfDimstyleVariantNodeBudget(context);
    testDxfHeaderVariantNodeBudget(context);
    testDxfLoftedSurfaceVariantNodeBudget(context);
    testDxfAcisCarrierRetainedBudget(context);
    testDxfModelerUidOwnerBudget(context);
    testDxfGroup310DirectDecode(context);
    testDxfSectionObjectNameOwnerBudget(context);
    testDxfShapeStyleNameOwnerBudget(context);
    testDxfGeoPositionMarkerNotesOwnerBudget(context);
    testDxfMTextBackgroundColorNameOwnerBudget(context);
    testDxfHatchTextOwnerBudget(context);
    testDxfMPolygonFillColorNameOwnerBudget(context);
    testDxfMPolygonFillColorCallbackBudget(context);
    testDxfInsertBlockNameOwnerBudget(context);
    testDxfInsertBlockNameCallbackBudget(context);
    testDxfHatchGradientStopTextOwnerBudget(context);
    testDxfSunStudyTextOwnerBudget(context);
    testDxfVportViewAmbientColorNameOwnerBudget(context);
    testDxfVportViewAmbientNameCallbackBudget(context);
    testDxfOle2FrameClientCallbackBudget(context);
    testDxfModernCompatibleTextWriterPassThrough(context);
    testDxfModernCompatibleMTextNewlineOverlay(context);
    testDxfGeoDataModernTextPreflightView(context);
    testDxfModelerTextChunkBorrow(context);
    testDxfAcdsQualificationHexView(context);
    testDxfBinaryChunkStackBuffer(context);
    testDxfOleBinaryChunkStackBuffer(context);
    testDxfHeaderCommentRetentionBudget(context);
    testDxfTokenFacadeBudget(context);
    testDwgAggregateObjectBudget(context);
    testDwgModelerDataStorageLinking(context);
    testDwgModelerHistoryHandleField(context);
    testMLeaderParserStateCopyIsolation(context);
    testMTextOrientationState(context);
    testDimensionParserStateCopyIsolation(context);
    testDimensionAssociationUnsupportedDetailGuard(context);
    testDimensionAssociationDocumentedScalarFields(context);
    testDxfProxyGraphicsStayOutOfAcis(context);
    testDxfThreeCornerFaceFallback(context);
    testDxfSolidTraceCornerMapping(context);
    testDxfEllipseCoordinatesAreWcs(context);
    testDxfArcCircleRequireExtrusionDirection(context);
    testDxfHatchElevationAndOcsBoundary(context);
    testMLeaderDxfContextRoundTrip(context);
    testLinetypeDashFlagIsFourBits(context);
    testProxyPayloadCodesAreScopedToTheProxySubclass(context);
    testDxfEntitySpaceRawValidation(context);
    testDxfProxyEntityInvalidSpaceRawDelivery(context);
    testProxySubclassMarkerUsesBorrowedView(context);
    testProxySubclassMarkerIsIgnoredInsideApplicationGroups(context);
    testProxyObjectIdSectionTerminator(context);
    testProxyEntityPayloadRetainedBudget(context);
    testRawDxfObjectNameRetainedBudget(context);
    testUnrecognisedAcadVersionIsNotFatal(context);
    testStrayAcadVersionValueCannotDowngrade(context);
    testEmbeddedAttributeDefinitionTextRouting(context);
    testDxfTextAlignmentBounds(context);
    if (context.failures != 0) {
        std::cerr << context.failures << " hardening assertion(s) failed\n";
        return 1;
    }
    std::cout << "Hardening vectors: PASS\n";
    return 0;
}
