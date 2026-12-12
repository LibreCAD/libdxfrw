# P5.3 near-threshold function audit

Committed snapshot: `eceb87ed458f9fe20dc5a62ec5c7b545286864f4`. This is a pinned snapshot, not a claim about a later head. The inventory covers committed C/C++ files in `dwg2dxf/` and `tests/`, using the same extensions and generated-data exclusion as `tools/metrics.py`. It reports **91 function bodies from 380 through 399 lines inclusive: 31 adapter and 60 test bodies**. The list below is complete for that scanner and snapshot. A fresh census is needed at the proposed final head.

The scanner reports the inclusive **physical line span from the opening brace to the closing brace**. It strips comments, string literals and preprocessor directive text for brace matching, but the reported span still includes blank and comment lines. Nested lambda bodies are included in their enclosing function. Lines of a multiline signature preceding the opening brace are excluded, so a complete definition's source extent can be longer than the reported body. The scanner is heuristic; it is not an AST count. It sees code from both sides of conditional compilation, rather than a single configured platform. For example, `tests/writer_primitives_tests.cpp:713` reports 381 lines and includes both the `_WIN32` and `#else` portions; the branches' braces remain balanced in this case.

A mechanical boundary screening checked that each of the 91 reported start lines contains an opening brace and each computed end line contains a closing brace. After stripping comments, literals and directives, each span still has 354–398 nonblank code-bearing lines; this is an indication of substantial code, not a substitute for a semantic or AST audit. These checks do not prove that every scanner match is a function or that all control-flow paths are coherent. No broad AST verification was performed for this inventory.

## Selected manual checks

The five 399-line cases were examined against the committed source and their scanner endpoints. `addDwgFramePublication` (`part_09_part_01.inc:437–835`) has real work for BLOCK/LAYER/LTYPE source receipts and standard-frame accounting; its publication responsibilities could support a future cohesive extraction, with ordering and allocation/accounting controls retained. It is not a scanner undercount. `inspectDwgMLineStyles` (`part_13_part_01.inc:492–890`) builds expected sources and inspects staged output in nested callbacks. `inspectDwgSortEntsOutput` (`part_21_part_01.inc:424–822`) validates expected mappings, inspected output and omitted-table receipts. `fileExportSelectedDwgAssociativeNetworks` (`part_33_part_01.inc:739–1137`) selects the graph, filters excluded roots and exports the selected output. The counted bodies include their nested callbacks; each is a real function, although a future behavior-preserving phase extraction could be worthwhile on its own merits.

`testDwgViewportProjection` (`tests/split/dxf_fixture_part_02.inc:238–636`, 399 lines) includes its local lookup/build lambdas and the ASCII/binary projection controls. The checks form one graph/projection scenario, and no further split is recommended merely to create numerical margin. The counted 398-line `runRenderSettingsSweep` (`dxf_write_allocation_transaction_part_06.inc:3–400`) includes its settings builder, payload comparator and readback lambda. `makeFieldFrame` (`dwg_object_vectors_part_03.inc:1791–2188`, 398) includes frame construction and malformed-wire variants. `testAcisRootedBodyProjectionWireSafetyCases` (`graph_preservation_part_06.inc:1511–1908`, 398) is a sequence of distinct invalid wire-value controls; a future split could group those cases without changing their test order or coverage. `finishSectionViewStyleGroups` (`dwg2dxf/dx_iface/part_01_part_01.inc:538–935`, 398) contains missing-field and group-insertion phases and includes its nested helpers. These checks establish the reported lexical boundaries and the named responsibilities, not an independent proof of each function's correctness.

Five bodies sit at 399: one added physical line inside any of them would reach the current 400-line threshold. Future edits should rerun the census; do not split them mechanically to evade the metric. This note does not establish the final P5.3 overall count, behavior gates or hosted CI status.

## Full 380–399 inventory

The line is the scanner's opening-brace line, and the length is the inclusive brace-to-brace physical span. Signatures are the scanner's abbreviated headers.

| Area | File | Opening line | Body lines | Scanner signature |
|---|---|---:|---:|---|
| Adapter | `dwg2dxf/dx_dependency_audit.h` | 154 | 384 | `void dx_iface::finishDependencies(dx_data& data) noexcept` |
| Adapter | `dwg2dxf/dx_iface/file_export_part_00.inc` | 845 | 380 | `bool dx_iface::prepareDxfExportPreflight( dx_data* cData, DRW::Version v, bool binary, bool debug, bool requireResolvedO` |
| Adapter | `dwg2dxf/dx_iface/file_export_part_00.inc` | 1775 | 391 | `bool dx_iface::prepareDxfExportNamedObjectGraph( dx_data* cData, DRW::Version v, bool binary, bool debug, bool requireRe` |
| Adapter | `dwg2dxf/dx_iface/file_export_part_01.inc` | 690 | 387 | `bool dx_iface::prepareDxfExportHandleRemap( const DRW_Dictionary* sourceImageDictionary, const std::vector<DRW_Associati` |
| Adapter | `dwg2dxf/dx_iface/file_export_part_01.inc` | 1702 | 387 | `bool dx_iface::prepareDxfExportRootDictionaryOutput( DRW::Version v, bool debug, bool requireResolvedOwners, dx_iface::D` |
| Adapter | `dwg2dxf/dx_iface/file_export_part_02.inc` | 1827 | 380 | `bool dx_iface::fileExport(const std::string& file, DRW::Version v, bool binary, dx_data *fData, bool debug, bool require` |
| Adapter | `dwg2dxf/dx_iface/part_01_part_00.inc` | 700 | 384 | `bool overlayDetailViewStyleGroups(DRW_RawDxfObject& raw, const DRW_DetailViewStyle& style)` |
| Adapter | `dwg2dxf/dx_iface/part_01_part_01.inc` | 538 | 398 | `bool finishSectionViewStyleGroups( DRW_RawDxfObject& raw, const DRW_SectionViewStyle& style, std::array<bool, SectionFie` |
| Adapter | `dwg2dxf/dx_iface/part_03.inc` | 714 | 396 | `bool dx_iface::collectAc1024AcdsOpaqueProxyObjects( const dx_data& data, std::vector<DRW_RawDxfObject>& objects, std::ve` |
| Adapter | `dwg2dxf/dx_iface/part_03.inc` | 1224 | 382 | `bool dx_iface::collectAcdsTypedPrimitiveHistoryObjects( const dx_data& data, std::vector<DRW_RawDxfObject>& objects, std` |
| Adapter | `dwg2dxf/dx_iface/part_06_part_01.inc` | 488 | 381 | `bool pointCloudExSourceFieldProfileComplete( const DRW_DxfPhysicalEntitySource& record, const DRW_PointCloudEx& cloud, D` |
| Adapter | `dwg2dxf/dx_iface/part_08_part_00.inc` | 1000 | 385 | `void auditAssociativeDwgDependencyClosure( dx_data& data, dx_associativeDwgImportReceipt& receipt, const DwgAssociativeO` |
| Adapter | `dwg2dxf/dx_iface/part_09_part_00.inc` | 423 | 386 | `void dx_iface::finishRasterDwgSources(bool successfulRead, std::size_t appIdBegin, std::size_t layerBegin) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_09_part_01.inc` | 437 | 399 | `void dx_iface::addDwgFramePublication(const DRW_DwgFramePublication& data)` |
| Adapter | `dwg2dxf/dx_iface/part_13_part_00.inc` | 153 | 395 | `bool dx_iface::inspectDwgMLeaderStyles( const dxfRW::DxfObjectsWriteView& view) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_13_part_01.inc` | 492 | 399 | `bool dx_iface::inspectDwgMLineStyles( const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_14_part_00.inc` | 589 | 396 | `bool dx_iface::prepareDwgLayerStateOutput( DRW::Version targetVersion, bool debug) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_15.inc` | 1168 | 385 | `bool dx_iface::inspectDwgLayouts( const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_15.inc` | 1701 | 396 | `bool dx_iface::prepareDxfMLineStyles(DRW::Version version,bool binary, DRW::DxfTextWritePolicy policy) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_16_part_00.inc` | 153 | 392 | `bool dx_iface::prepareDxfMLineConsumers(DRW::Version version,bool binary) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_18_part_00.inc` | 383 | 391 | `bool dx_iface::inspectDwgAssociativeVariables( const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_21_part_01.inc` | 424 | 399 | `bool dx_iface::inspectDwgSortEntsOutput( const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_22_part_01.inc` | 360 | 391 | `bool dx_iface::inspectDwgTableStylesOutput( const dxfRW::DxfObjectsWriteView& view) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_23_part_01.inc` | 506 | 381 | `bool dx_iface::prepareDxfMLineLinetypes(std::size_t bytes) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_24_part_01.inc` | 267 | 393 | `dx_iface::TableContentBindingReport dx_iface::tableContentBindingReport(const dx_data& data) noexcept` |
| Adapter | `dwg2dxf/dx_iface/part_27_part_01.inc` | 111 | 387 | `dx_iface::LegacyBlockRecordAppIdResult dx_iface::legacyBlockRecordAppIdSource( const dx_data& data,std::uint32_t ownerHa` |
| Adapter | `dwg2dxf/dx_iface/part_33_part_01.inc` | 739 | 399 | `bool dx_iface::fileExportSelectedDwgAssociativeNetworks( const std::string& file, DRW::Version version, bool binary, dx_` |
| Adapter | `dwg2dxf/dx_iface/part_35_part_00.inc` | 382 | 388 | `bool dx_iface::planDwgProxyEntityObjectIds()` |
| Adapter | `dwg2dxf/dx_iface/prepare_extension_object_graph_part_00.inc` | 664 | 396 | `template<typename GraphState, typename Reject, typename ExamineEdge, typename CompletePrefix> bool dx_iface::validateAss` |
| Adapter | `dwg2dxf/dx_iface/prepare_extension_object_graph_part_01.inc` | 250 | 386 | `template<typename GraphFrame, typename GraphState, typename Reject, typename ExamineEdge, typename PreflightEdgeCandidat` |
| Adapter | `dwg2dxf/dx_iface/write_objects.inc` | 1087 | 392 | `bool dx_iface::writeObjectsRemainingRecords(const char*& objectWritePhase)` |
| Tests | `tests/hatch_reference_tests.cpp` | 1184 | 382 | `bool runHatchAdmissionTests(const std::filesystem::path& parent)` |
| Tests | `tests/p4_advmaterial_writer_controls.h` | 1692 | 395 | `bool physicalAc1024CompleteMaterialRootWriter( const std::filesystem::path& sourcePath)` |
| Tests | `tests/p5_ac1018_ltype_pair_candidate_live_probe.cpp` | 284 | 386 | `int main(int argc,char**argv)` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_05.inc` | 1228 | 397 | `bool standardDwgBinaryTransport(StandardDwgProbe probe = StandardDwgProbe::BinaryTransport)` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_24.inc` | 54 | 388 | `bool dwgTypedSunOutputProfile()` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_24.inc` | 814 | 391 | `bool basicTableTypedCaptureLimitsFailClosed()` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_28.inc` | 1245 | 396 | `bool physicalDictionaryDefaultOutputReadback( const std::filesystem::path& sourcePath, bool requireAc1018 = false, bool ` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_31.inc` | 133 | 396 | `bool physicalAc1024EmptyLayerStateRootOutputReadback( const std::filesystem::path& sourcePath)` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_34.inc` | 1688 | 392 | `bool physicalDictionaryVarOutputReadback( const std::filesystem::path& sourcePath)` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_38.inc` | 54 | 386 | `bool generatedSelectedAssociativeNetworksOutput()` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_38.inc` | 950 | 393 | `bool cellStyleMapExtensionGraph()` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_39.inc` | 1734 | 381 | `bool rootDictionaryVarWriterClosure(const std::filesystem::path& directory, bool binary)` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_40.inc` | 663 | 387 | `bool rootMLineStyleWriterClosure(const std::filesystem::path& directory, bool binary)` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_40.inc` | 1080 | 397 | `bool generateRootMLeaderStyleControl(const std::filesystem::path& path, bool binary, bool includeTargets, int wrongRefer` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_41.inc` | 305 | 387 | `bool rootMLeaderStyleGraphAndAdmissionControls( const std::filesystem::path& directory, bool binary)` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_41.inc` | 1141 | 380 | `bool rootMLeaderStyleDoubleAndLineWeightControls( const std::filesystem::path& directory, const std::string& encoding, b` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_42.inc` | 1915 | 387 | `bool mleaderStylePackedColorProjection( const std::filesystem::path& directory, bool binary)` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_43.inc` | 348 | 386 | `bool extensionGraphLimits()` |
| Tests | `tests/split/dwg2dxf_adapter_tests_part_44.inc` | 312 | 390 | `bool underlayDefinitionGraphRoundTrip()` |
| Tests | `tests/split/dwg_local_roundtrip_part_04.inc` | 1325 | 396 | `bool runDxfAcdsMultipleDataStorageProjection( bool binary, const std::filesystem::path& directory, bool keepOutput)` |
| Tests | `tests/split/dwg_local_roundtrip_part_05.inc` | 131 | 380 | `bool runDxfTypedAcdsPrimitiveRoundTrip( bool binary, const std::filesystem::path& directory, bool keepOutput, int cmcMut` |
| Tests | `tests/split/dwg_local_roundtrip_part_06.inc` | 757 | 388 | `bool runDxfAcdsDataStorageProjection( bool binary, const std::filesystem::path& directory, bool keepOutput, bool reverse` |
| Tests | `tests/split/dwg_local_roundtrip_part_09.inc` | 23 | 397 | `template<class SourceEntities> bool verifyDxfSurfaceRoundTripReadback( const std::filesystem::path& output, const std::s` |
| Tests | `tests/split/dwg_local_roundtrip_part_11.inc` | 1313 | 388 | `bool runDxfTopologyRoundTrip(bool binary, const std::filesystem::path& directory, bool keepOutput)` |
| Tests | `tests/split/dwg_local_roundtrip_part_16.inc` | 1570 | 388 | `bool testTableStyleNodWholeFileRoundTrip(const char* retainedOutput = nullptr, bool emitTable = false, bool emitDbColor ` |
| Tests | `tests/split/dwg_local_roundtrip_part_17.inc` | 856 | 396 | `bool previewTest()` |
| Tests | `tests/split/dwg_local_roundtrip_part_18.inc` | 986 | 380 | `int dispatchLocalRoundTripCommandGroup2(int argc, char** argv)` |
| Tests | `tests/split/dwg_local_roundtrip_part_20.inc` | 522 | 391 | `void LocalDwgInterface::writeMaterialAndIndexObjects(DRW_Dictionary& dictionary)` |
| Tests | `tests/split/dwg_object_vectors_part_03.inc` | 1791 | 398 | `bool makeFieldFrame(bool oversizedChildValueCount, bool omitChildValueCount, FieldFrame& frame, bool unknownChildValue =` |
| Tests | `tests/split/dwg_object_vectors_part_04.inc` | 1065 | 384 | `void testFieldCadValueUnqualifiedFormatFlags(TestContext& t)` |
| Tests | `tests/split/dwg_object_vectors_part_06.inc` | 283 | 395 | `void testAc1018TableMergeProfiles(TestContext& t)` |
| Tests | `tests/split/dwg_object_vectors_part_09.inc` | 760 | 381 | `void testR2007TableContentObjectVector(TestContext& t)` |
| Tests | `tests/split/dwg_object_vectors_part_16.inc` | 101 | 390 | `bool inspectMLeaderRootWire(DRW::Version version, const MLeaderRootFrame& frame, const MLeaderCodecProbe& expectedEntity` |
| Tests | `tests/split/dwg_reader_matrix_part_01.inc` | 1168 | 395 | `void testInsertAttributeStagingIndex(TestContext& t)` |
| Tests | `tests/split/dwg_reader_matrix_part_05.inc` | 1544 | 383 | `void testR2007DataPageProfiles(TestContext& t)` |
| Tests | `tests/split/dwg_reader_matrix_part_11.inc` | 802 | 392 | `void testHeaderVersionEnvelopes(TestContext& t)` |
| Tests | `tests/split/dxf_fixture_material_graph.inc` | 251 | 392 | `void runMaterialRawCaptureGraphProfiles( TestContext& t, MaterialRawCaptureState& state, const MaterialRawCaptureExpecta` |
| Tests | `tests/split/dxf_fixture_part_01.inc` | 110 | 393 | `bool readSourceControls()` |
| Tests | `tests/split/dxf_fixture_part_02.inc` | 238 | 399 | `void testDwgViewportProjection(TestContext& t)` |
| Tests | `tests/split/dxf_fixture_part_08.inc` | 741 | 396 | `void testDictionaryKeyAdmission(TestContext& t)` |
| Tests | `tests/split/dxf_fixture_part_08.inc` | 1138 | 384 | `void testDictionaryWithDefaultWriter(TestContext& t)` |
| Tests | `tests/split/dxf_fixture_part_10.inc` | 2 | 390 | `void testSortEntsKeyRoles(TestContext& t)` |
| Tests | `tests/split/dxf_fixture_part_11.inc` | 720 | 393 | `void testBlockXrefPathRoundTrip(TestContext& t)` |
| Tests | `tests/split/dxf_fixture_part_12.inc` | 1420 | 390 | `void testUcsOrthographicOptions(TestContext& t)` |
| Tests | `tests/split/dxf_fixture_part_15.inc` | 1635 | 389 | `void testDxfReferenceResolver(TestContext& t)` |
| Tests | `tests/split/dxf_fixture_part_18.inc` | 138 | 385 | `bool run(const std::filesystem::path& dir)` |
| Tests | `tests/split/dxf_fixture_part_19.inc` | 1500 | 388 | `bool mixedSectionEntityHandleProviderProof( const std::filesystem::path& path,bool binary,bool requireRemap, bool traceM` |
| Tests | `tests/split/dxf_fixture_part_22_geometry.inc` | 508 | 390 | `bool runMlineGeometrySectionControls(const std::filesystem::path& input, const std::filesystem::path& output, std::size_` |
| Tests | `tests/split/dxf_write_allocation_transaction_part_06.inc` | 3 | 398 | `bool runRenderSettingsSweep(const std::filesystem::path& directory)` |
| Tests | `tests/split/gbk_codepage_part_02.inc` | 1153 | 382 | `void testTargetTextTransport(TestContext& t)` |
| Tests | `tests/split/graph_preservation_part_01.inc` | 410 | 385 | `void testAcisWireframeGraph(TestContext& t)` |
| Tests | `tests/split/graph_preservation_part_03.inc` | 707 | 395 | `void testAcisRootedProjectionGraphLinks( TestContext& t, const AcisRootedBodyProjectionBaseState& base, const AcisRooted` |
| Tests | `tests/split/graph_preservation_part_06.inc` | 915 | 397 | `void testAcisRootedBodyProjectionUnsupportedSurfaceBudgetCases(TestContext& t, AcisRootedBodyProjectionContext& context)` |
| Tests | `tests/split/graph_preservation_part_06.inc` | 1511 | 398 | `void testAcisRootedBodyProjectionWireSafetyCases(TestContext& t, const AcisRootedBodyProjectionContext& context)` |
| Tests | `tests/split/hardening_part_10.inc` | 1077 | 381 | `void testDwgModelerDataStorageLinking(TestContext& t)` |
| Tests | `tests/split/hardening_part_13.inc` | 549 | 388 | `void testMLeaderDxfContextRoundTrip(TestContext& t)` |
| Tests | `tests/split/wave1_part_01.inc` | 760 | 382 | `void testRasterAndWipeoutVariablesIdentityRemapping(TestContext& t)` |
| Tests | `tests/split/wave1_part_02.inc` | 796 | 393 | `void testSceneObjectReferenceRemapping(TestContext& t)` |
| Tests | `tests/split/wave1_part_02.inc` | 1190 | 381 | `void testSunStudyDxfHourCount(TestContext& t)` |
| Tests | `tests/writer_primitives_tests.cpp` | 713 | 381 | `void testOutputTransactionPublicationAndRollback(TestContext& t)` |

## Reproduction

From the repository root, the following scans an isolated archive of the pinned commit, avoiding uncommitted source changes:

```sh
mkdir -p /private/tmp/pr106-near-threshold-eceb87ed4
git archive eceb87ed458f9fe20dc5a62ec5c7b545286864f4 dwg2dxf tests tools/metrics.py | tar -x -C /private/tmp/pr106-near-threshold-eceb87ed4
python3 - <<'PYCODE'
import importlib.util
from pathlib import Path

root = Path('/private/tmp/pr106-near-threshold-eceb87ed4')
spec = importlib.util.spec_from_file_location('metrics', root / 'tools/metrics.py')
metrics = importlib.util.module_from_spec(spec)
spec.loader.exec_module(metrics)
rows = []
for area in ('dwg2dxf', 'tests'):
    for path in (root / area).rglob('*'):
        if not path.is_file() or not path.name.endswith(metrics.CXX):
            continue
        if metrics.DATA_RE.search(str(path.relative_to(root))):
            continue
        for line, length, signature in metrics.functions(path.read_text(errors='replace')):
            if 380 <= length <= 399:
                rows.append((str(path.relative_to(root)), line, length, signature))
for path, line, length, signature in sorted(rows):
    print(f'{path}:{line} {length} {signature}')
print(f'Total: {len(rows)}')
PYCODE
```
