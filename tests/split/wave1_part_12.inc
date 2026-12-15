#line 24155 "tests/wave1_tests.cpp"
#include <optional>

namespace {
std::optional<int> dispatchWave1Focused1(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--dxf-writer-emitted-handle-inventory") {
        TestContext focused;
        testDxfWriterEmittedHandleInventory(focused);
        std::cout << "DXF writer emitted-handle inventory: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--pointcloud-reference-remapping") {
        TestContext focused;
        testPointCloudReferenceRemapping(focused);
        testPointCloudExRequiredReferenceRefusal(focused);
        std::cout << "POINTCLOUD reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--pointcloud-definition-identity-remapping") {
        TestContext focused;
        testPointCloudDefinitionIdentityRemapping(focused);
        std::cout << "POINTCLOUD definition identity remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--pointcloud-definition-source-spans") {
        TestContext focused;
        testPointCloudDefinitionIdentityRemapping(focused);
        std::cout << "POINTCLOUD definition physical source spans: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--external-definition-identity-remapping") {
        TestContext focused;
        testExternalDefinitionIdentityRemapping(focused);
        std::cout << "External definition identity remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--raster-wipeout-variables-identity-remapping") {
        TestContext focused;
        testRasterAndWipeoutVariablesIdentityRemapping(focused);
        std::cout << "RASTERVARIABLES/WIPEOUTVARIABLES identity remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--ltype-equivalent-length") {
        TestContext focused;
        testLTypeEquivalentLengthPreservation(focused);
        std::cout << "LTYPE equivalent length: " << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--blockrecord-insert-reference-remapping") {
        TestContext focused;
        testBlockRecordInsertReferenceRemapping(focused);
        testBlockRecordAdjacentHandleReservations(focused);
        testBlockRecordAdjacentHandleWholeFileRetry(focused);
        std::cout << "BLOCK_RECORD BLKREFS reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--section-manager-reference-remapping") {
        TestContext focused;
        testSectionManagerReferenceRemapping(focused);
        std::cout << "SECTIONMANAGER reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--section-settings-reference-remapping") {
        TestContext focused;
        testSectionSettingsReferenceRemapping(focused);
        std::cout << "SECTIONSETTINGS reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--lofted-surface-path-reference-dxf-refusal") {
        TestContext focused;
        testLoftedSurfacePathReferenceDxfRefusal(focused);
        std::cout << "LOFTEDSURFACE path reference DXF refusal: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--direct-surface-subtype-admission") {
        TestContext focused;
        testDirectSurfaceSubtypeRuntimeAdmission(focused);
        std::cout << "Direct SURFACE subtype runtime admission: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--navisworks-definition-reference-remapping") {
        TestContext focused;
        testNavisworksDefinitionReferenceRemapping(focused);
        std::cout << "NAVISWORKSMODEL definition reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--underlay-definition-reference-remapping") {
        TestContext focused;
        testUnderlayDefinitionReferenceRemapping(focused);
        std::cout << "UNDERLAY definition reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--wipeout-reference-remapping") {
        TestContext focused;
        testWipeoutReferenceRemapping(focused);
        std::cout << "WIPEOUT reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--scene-object-reference-remapping") {
        TestContext focused;
        testSceneObjectReferenceRemapping(focused);
        std::cout << "Scene-object reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--sunstudy-dxf-hour-count") {
        TestContext focused;
        testSunStudyDxfHourCount(focused);
        std::cout << "SUNSTUDY DXF hour count: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--lightlist-reference-remapping") {
        TestContext focused;
        testLightListReferenceRemapping(focused);
        std::cout << "LIGHTLIST reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--partialviewingindex-reference-closure") {
        TestContext focused;
        testPartialViewingIndexReferenceClosure(focused);
        std::cout << "PARTIALVIEWINGINDEX reference closure: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--leader-annotation-reference-remapping") {
        TestContext focused;
        testLeaderAnnotationReferenceRemapping(focused);
        std::cout << "LEADER annotation reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--entity-reference-remapping") {
        TestContext focused;
        testEntityReferenceRemapping(focused);
        std::cout << "Common entity reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--layer-material-reference-remapping") {
        TestContext focused;
        testLayerMaterialReferenceRemapping(focused);
        std::cout << "LAYER material reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--solid-history-reference-remapping") {
        TestContext focused;
        testSolidHistoryReferenceRemapping(focused);
        std::cout << "3DSOLID history reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    return std::nullopt;
}

std::optional<int> dispatchWave1Focused2(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--table-reference-remapping") {
        TestContext focused;
        testTableReferenceRemapping(focused);
        std::cout << "TABLE reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--object-owner-reference-remapping") {
        TestContext focused;
        testObjectOwnerReferenceRemapping(focused);
        std::cout << "OBJECTS owner reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--block-reference-remapping") {
        TestContext focused;
        testBlockReferenceRemapping(focused);
        std::cout << "BLOCK/ENDBLK reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--viewport-reference-remapping") {
        TestContext focused;
        testViewportReferenceRemapping(focused);
        std::cout << "VIEWPORT reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--vport-reference-remapping") {
        TestContext focused;
        testVportReferenceRemapping(focused);
        std::cout << "VPORT reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--view-reference-remapping") {
        TestContext focused;
        testViewReferenceRemapping(focused);
        std::cout << "VIEW reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1])
            == "--layout-plotsettings-reference-remapping") {
        TestContext focused;
        testLayoutPlotSettingsReferenceRemapping(focused);
        std::cout << "LAYOUT/PLOTSETTINGS reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--background-reference-remapping") {
        TestContext focused;
        testBackgroundReferenceRemapping(focused);
        std::cout << "Background reference remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--wipeoutvariables-display-mode-domain") {
        TestContext focused;
        testImageObjectNumericWireKinds(focused);
        std::cout << "WIPEOUTVARIABLES display-mode domain: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--sectionobject-indicator-color-wire") {
        TestContext focused;
        testSectionObjectIndicatorColorWire(focused);
        std::cout << "SECTIONOBJECT indicator-color wire: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dwg-decompressor-size-bounds") {
        TestContext focused;
        testDecompressor(focused);
        std::cout << "DWG decompressor size bounds: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--acad-field-writer-candidate") {
        TestContext focused;
        testAcadFieldExtensionDictionaryWireCandidate(focused);
        testFieldDxfVersionFloor(focused);
        testFieldCadValueEmissionPreflight(focused);
        std::cout << "ACAD_FIELD extension-dictionary writer candidate: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-dxf-versioned-wire-profiles") {
        TestContext focused;
        testFieldDxfVersionedWireProfiles(focused);
        testFieldCadValueEmissionPreflight(focused);
        std::cout << "FIELD versioned DXF wire profiles: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-reference-output-id-guard") {
        TestContext focused;
        testFieldAndFieldListHandleRemapping(focused);
        std::cout << "FIELD reference output-ID guard: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--solid-nondefault-ocs") {
        TestContext focused;
        testSolidNonDefaultOcsTransform(focused);
        std::cout << "SOLID non-default OCS transform: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--field-cadvalue-emission-preflight") {
        TestContext focused;
        testFieldCadValueEmissionPreflight(focused);
        std::cout << "FIELD CADVALUE emission preflight: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--typed-appdata-wire-kinds") {
        TestContext focused;
        testTypedAppDataNumericWireKinds(focused);
        std::cout << "Typed appData wire kinds: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dxf-code-type-boundaries") {
        TestContext focused;
        testTextAndPreR13(focused);
        testDxfClassifierBoundaryMatrix(focused);
        testDxfBinaryWriterTypeGuard(focused);
        testDxfAsciiWriterTypeGuard(focused);
        testDimensionUnassignedDirectGroups(focused);
        testDimensionDstyleWriterMappings(focused);
        testDimensionPictureBlockStrictNameAdmission(focused);
        testDxfClassifierProfileProbe(focused);
        testDxfProfileMatrix(focused);
        std::cout << "DXF code-type boundaries and writer guards: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dimension-unassigned-direct-groups") {
        TestContext focused;
        testDimensionUnassignedDirectGroups(focused);
        std::cout << "DIMENSION unassigned direct groups: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dynamic-constraint-dimension-dxf-profile") {
        TestContext focused;
        testDynamicConstraintDimensionDxfProfile(focused);
        std::cout << "Dynamic constraint DIMENSION DXF profile: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--common-appdata-base-scope") {
        TestContext focused;
        testCommonAppDataBaseScope(focused);
        testTypedObjectCommonMetadata(focused);
        std::cout << "Common application-data base scope: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--common-reference-output-id-guard") {
        TestContext focused;
        testCommonObjectReferenceOutputIdGuard(focused);
        std::cout << "Common object reference output-ID guard: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--common-reactor-count-bound") {
        TestContext focused;
        testCommonReactorCountBound(focused);
        std::cout << "Common reactor count bound: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    return std::nullopt;
}

std::optional<int> dispatchWave1Focused3(int argc, char** argv) {
    if (argc == 2
        && std::string(argv[1]) == "--image-definition-reactor-count-bound") {
        TestContext focused;
        testImageDefinitionReactorCountBound(focused);
        std::cout << "IMAGEDEF reactor count bound: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--image-definition-count-bound") {
        TestContext focused;
        testImageDefinitionCountBound(focused);
        std::cout << "IMAGEDEF count bound: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--integer-valued-boolean-wire-kinds") {
        TestContext focused;
        testIntegerValuedBooleanWireKinds(focused);
        std::cout << "Integer-valued DXF field wire kinds: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--associative-dependency-writer") {
        TestContext focused;
        testAssociativeDependencyWriter(focused);
        std::cout << "AC1024 associative dependency writer: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--associative-network-writer") {
        TestContext focused;
        testAssociativeNetworkWriter(focused);
        std::cout << "AC1024 associative network writer: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--associative-variable-writer") {
        TestContext focused;
        testAssociativeVariableWriter(focused);
        std::cout << "AC1024 associative variable writer: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--associative-dependency-body-writer") {
        TestContext focused;
        testAssociativeDependencyBodyWriter(focused);
        std::cout << "AC1024 associative dependency-body writer: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--associative-constraint-group-writer") {
        TestContext focused;
        testAssociativeConstraintGroupWriter(focused);
        std::cout << "AC1024 associative constraint-group writer: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dimassoc-graph-closure") {
        TestContext focused;
        testDimensionAssociationGraphClosure(focused);
        std::cout << "DIMASSOC graph closure: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--hatch-gradient-dxf-grammar") {
        TestContext focused;
        testHatchValidationGuardsInactiveGradientStops(focused);
        testHatchGradientDxfGrammar(focused);
        std::cout << "HATCH inactive-gradient refusal and DXF grammar: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--mline-style-dxf-defaults") {
        TestContext focused;testMLineStyleDxfDefaults(focused);return focused.failures==0?0:1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mline-style-validation") {
        TestContext focused;
        testMlineStyleColorAdmission(focused);
        testMlineStyleDxfSchemaAdmission(focused);
        testMLineStyleReferenceHandleRemapping(focused);
        std::cout << "MLINESTYLE validation: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mleader-style-validation") {
        TestContext focused;
        testMLeaderStyleVersionAndHandleRemapping(focused);
        std::cout << "MLEADERSTYLE validation: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--mleader-writer-validation") {
        TestContext focused;
        testMLeaderWriterMinimumVersion(focused);
        testMLeaderDxfCmcColorLossGuard(focused);
        testMLeaderStyleDxfCmcColorLossGuard(focused);
        testMLeaderWriterReferenceHandleRemapping(focused);
        testMLeaderStyleEnumDomains(focused);
        std::cout << "MLEADER writer validation: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--sun-cmc-dxf-projection") {
        TestContext focused;
        testSunDxfCmcProjectionGuard(focused);
        std::cout << "SUN CMC DXF projection guard: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--section-settings-cmc-dxf-projection") {
        TestContext focused;
        testSectionSettingsDxfCmcProjectionGuard(focused);
        std::cout << "SECTION_SETTINGS CMC DXF projection guard: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 3
        && std::string(argv[1]) == "--geodata-physical-v3") {
        TestContext focused;
        testPhysicalGeoDataV3SelectedRecord(focused, argv[2]);
        std::cout << "Physical GEODATA v3 selected record: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--geodata-versioned-writer") {
        TestContext focused;
        testGeoDataVersionedWriter(focused);
        testGeoDataDefinitionControlRoundTrip(focused);
        std::cout << "GEODATA versioned writer: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--geodata-identity-remapping") {
        TestContext focused;
        testGeoDataIdentityRemapping(focused);
        std::cout << "GEODATA identity remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--dbcolor-identity-remapping") {
        TestContext focused;
        testDbColorIdentityRemapping(focused);
        std::cout << "DBCOLOR identity remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--render-settings-identity-remapping") {
        TestContext focused;
        testRenderSettingsIdentityRemapping(focused);
        std::cout << "RENDERSETTINGS identity remapping: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--layout-source-identity") {
        TestContext focused;
        testLayoutStyleNumericWireKinds(focused);
        std::cout << "LAYOUT source identity: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    if (argc == 2
        && std::string(argv[1]) == "--cellstylemap-source-identity") {
        TestContext focused;
        testCellStyleMapIdentityBinding(focused);
        std::cout << "CELLSTYLEMAP source identity: "
                  << (focused.failures == 0 ? "PASS" : "FAIL") << '\n';
        return focused.failures == 0 ? 0 : 1;
    }
    return std::nullopt;
}

} // namespace

int main(int argc, char** argv) {
    if (const auto result = dispatchWave1Focused1(argc, argv)) return *result;
    if (const auto result = dispatchWave1Focused2(argc, argv)) return *result;
    if (const auto result = dispatchWave1Focused3(argc, argv)) return *result;
    TestContext context;
    if (argc == 2 && std::string(argv[1]) == "--dxf-objects-write-inspection") {
        testDxfObjectsWriteInspection(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--standard-object-wire-comparison") {
        testStandardObjectWireComparison(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--dxf-standard-object-identities") {
        testDxfStandardObjectIdentities(context);
        return context.failures == 0 ? 0 : 1;
    }
    if (argc == 2 && std::string(argv[1]) == "--generated-dictionary-source-metadata") {
        testGeneratedDictionarySourceMetadata(context);
        return context.failures == 0 ? 0 : 1;
    }
    testBufferRoundTrip(context);
    testDxfObjectsWriteInspection(context);
    testStandardObjectWireComparison(context);
    testTextAndPreR13(context);
    testDxfClassifierBoundaryMatrix(context);
    testDxfBinaryWriterTypeGuard(context);
    testDxfAsciiWriterTypeGuard(context);
    testDimensionUnassignedDirectGroups(context);
    testDimensionDstyleWriterMappings(context);
    testDimensionPictureBlockStrictNameAdmission(context);
    testDynamicConstraintDimensionDxfProfile(context);
    testDxfClassifierProfileProbe(context);
    testDxfBinaryLegacyProfileReplay(context);
    testDxfFacadeClassifierProfile(context);
    testDxfProfilePromotionPolicy(context);
    testDxfProfileMatrix(context);
    testDxfFacadeProfileReplayAgreement(context);
    testDxfProfileDiagnostics(context);
    testDxfRawBoundaryReplay(context);
    testDxfRawSectionBoundaryReplay(context);
    testDxfRawSectionCaptureReplay(context);
    testDxfAcdsDataOpaqueSectionCaptureReplay(context);
    testDxfBinaryRawBoundaryReplay(context);
    testViewFlagWireKinds(context);
    testIntegerValuedBooleanWireKinds(context);
    testAssociativeDependencyWriter(context);
    testAssociativeNetworkWriter(context);
    testAssociativeVariableWriter(context);
    testDimensionAssociationGraphClosure(context);
    testCustomTextNumericWireKinds(context);
    testLayoutStyleNumericWireKinds(context);
    testEntityNumericWireKinds(context);
    testImageObjectNumericWireKinds(context);
    testCommonAppDataBaseScope(context);
    testTypedObjectCommonMetadata(context);
    testMlineStyleColorAdmission(context);
    testMLineStyleDxfDefaults(context);
    testMlineStyleDxfSchemaAdmission(context);
    testMLineStyleReferenceHandleRemapping(context);
    testMLeaderStyleVersionAndHandleRemapping(context);
    testMLeaderWriterMinimumVersion(context);
    testSunDxfCmcProjectionGuard(context);
    testMLeaderDxfCmcColorLossGuard(context);
    testMLeaderStyleDxfCmcColorLossGuard(context);
    testMLeaderWriterReferenceHandleRemapping(context);
    testFieldAndFieldListHandleRemapping(context);
    testAcadFieldExtensionDictionaryWireCandidate(context);
    testFieldDxfVersionedWireProfiles(context);
    testFieldDxfVersionFloor(context);
    testFieldCadValueEmissionPreflight(context);
    testDxfWriterEmittedHandleInventory(context);
    testLTypeEquivalentLengthPreservation(context);
    testDxfWriterControlCharacterFraming(context);
    testGeoDataVersionedWriter(context);
    testGeneratedDictionaryGroupCommonMetadata(context);
    testDxfBinaryRawSectionCaptureReplay(context);
    testDxfBinaryRawObjectCaptureReplay(context);
    testDxfRawObjectHandleScope(context);
    testDxfRawObjectHandleDiagnostics(context);
    testDxfRawObjectMalformedHandleDiagnostics(context);
    testDxfRawEntityHandleDiagnostics(context);
    testDxfRawEntityWideHandleReplay(context);
    testDxfRawEntityHandleRemap(context);
    testDxfRawEntityApplicationGroupRemap(context);
    testDxfRawEntityApplicationGroupDepth(context);
    testDxfRawEntityApplicationGroupAggregate(context);
    testDxfRawEntityApplicationGroupMarker(context);
    testDxfRawEntityApplicationGroupReferenceMatrix(context);
    testDxfRawEntityApplicationGroupBinaryChunks(context);
    testDxfRawEntityApplicationGroupChunkSize(context);
    testDxfRawEntityApplicationGroupChunkCodeMatrix(context);
    testDxfRawEntityApplicationGroupRawValueCardinality(context);
    testDxfRawEntityApplicationGroupSourceSpelling(context);
    testDxfRawEntityApplicationGroupRemapChain(context);
    testDxfRawSectionApplicationGroupRemap(context);
    testDxfRawSectionApplicationGroupSourceSpelling(context);
    testDxfRawSectionApplicationGroupRawValueCardinality(context);
    testDxfRawSectionApplicationGroupRemapChain(context);
    testDxfRawSectionApplicationGroupBinaryChunks(context);
    testDxfRawSectionApplicationGroupChunkCodeMatrix(context);
    testDxfRawSectionApplicationGroupChunkSize(context);
    testDxfRawSectionHandleDiagnostics(context);
    testDxfRawSectionHandleScope(context);
    testDxfRawSectionWideHandleReplay(context);
    testDxfRawSectionWideHandleRemap(context);
    testDxfRawSectionRemapRollback(context);
    testDxfRawSectionReservedNames(context);
    testDxfRawSectionCustomFraming(context);
    testDxfRawSectionVersionCompatibility(context);
    testDxfRawSectionEmptyPayload(context);
    testDxfRawSectionCommentPreservation(context);
    testDxfRawSectionCommentReadPolicy(context);
    testDxfRawSectionCaseInsensitiveEndsec(context);
    testDxfRawSectionCaseInsensitiveSection(context);
    testDxfRawSectionCaseInsensitiveEof(context);
    testDxfRawSectionFinalEofWithoutNewline(context);
    testDxfRawSectionMissingEof(context);
    testDxfRawSectionMissingEndsec(context);
    testDxfRawSectionEmptyNameRead(context);
    testDxfRawSectionRecordBoundaries(context);
    testDxfRawSectionRecordBoundaryReplay(context);
    testDxfRawSectionEndsecTerminator(context);
    testDxfRawSectionGroupCodeBounds(context);
    testDxfRawSectionAggregateLimit(context);
    testDxfRawSectionDepthLimit(context);
    testDxfRawSectionApplicationGroupValidMarker(context);
    testDxfRawSectionApplicationGroupMarker(context);
    testDxfRawSectionWriterPreflight(context);
    testDxfRawSectionWriterStickyError(context);
    testDxfOperationShortWriteFailure(context);
    testDxfRawSectionAppendFailure(context);
    testDxfRawObjectAppendFailure(context);
    testDxfRawObjectWriterPreflight(context);
    testDxfRawObjectVersionCompatibility(context);
    testDxfRawObjectEmptyPayload(context);
    testDxfRawObjectAggregateLimit(context);
    testDxfRawObjectApplicationGroupDepth(context);
    testDxfRawObjectApplicationGroupMarker(context);
    testDxfRawObjectApplicationGroupReferenceMatrix(context);
    testDxfRawObjectApplicationGroupChunkCodeMatrix(context);
    testDxfRawObjectApplicationGroupChunkSize(context);
    testDxfRawObjectRawValueCardinality(context);
    testDxfRawObjectRemapChain(context);
    testDxfRawObjectWideHandleReplay(context);
    testDxfRawObjectMalformedHandle(context);
    testDxfRawSectionApplicationGroupReferenceMatrix(context);
    testDxfArbitraryHandlePayloads(context);
    testRawCapture(context);
    testHatchValidationGuardsInactiveGradientStops(context);
    testHatchGradientDxfGrammar(context);
    testFixedSpaceBlockClassification(context);
    testR2007StringFooterBounds(context);
    testDecompressor(context);
    testHandlesAndHeader(context);
    testHeaderMaintenanceWidths(context);
    testDynamicDimstyleNumericWireKinds(context);
    testTypedAppDataNumericWireKinds(context);
    if (context.failures != 0) {
        std::cerr << context.failures << " Wave 1 assertion(s) failed\n";
        return 1;
    }
    std::cout << "Wave 1 tests: PASS\n";
    return 0;
}
