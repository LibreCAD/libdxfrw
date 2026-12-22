# P5 function-size inventory snapshot

Committed source: `24b7d8bc311abb2b25a2098537bb800969aea762`.
Tracked `dwg2dxf/` and `tests/` C++ files: 807.

The brace scanner in `tools/metrics.py` reports 78 functions of at least 400 lines: 21 adapter and 57 test functions. This is a snapshot, not a final-head census; the scanner is heuristic and charges nested lambdas to the enclosing function. Audit suspicious or near-threshold cases with AST or manual inspection. The hard cap remains 30.

| File | Body starts | Lines | Scanned signature |
|---|---:|---:|---|
| `dwg2dxf/dx_iface/file_export_part_02.inc` | 1159 | 974 | `bool dx_iface::fileExport(const std::string& file, DRW::Version v, bool binary, dx_data *fData, bool debug, bool require` |
| `dwg2dxf/dx_iface/file_export_part_02.inc` | 259 | 894 | `bool dx_iface::prepareDxfExportOutputAndWrite( DRW::Version v, bool binary, bool debug, bool requireResolvedOwners, cons` |
| `dwg2dxf/dx_iface/part_01_part_00.inc` | 261 | 745 | `bool overlayDetailViewStyleGroups(DRW_RawDxfObject& raw, const DRW_DetailViewStyle& style)` |
| `dwg2dxf/dx_iface/part_01_part_01.inc` | 9 | 848 | `bool finishSectionViewStyleGroups( DRW_RawDxfObject& raw, const DRW_SectionViewStyle& style, std::array<bool, SectionFie` |
| `dwg2dxf/dx_iface/part_08_part_01.inc` | 4 | 833 | `void completeAssociativeDwgImportReceipt(dx_data& data, bool success) noexcept` |
| `dwg2dxf/dx_iface/part_14_part_01.inc` | 490 | 806 | `bool dx_iface::prepareDwgLayouts(DRW::Version version, bool debug) noexcept` |
| `dwg2dxf/dx_iface/part_15.inc` | 852 | 662 | `bool dx_iface::inspectDwgLayouts( const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept` |
| `dwg2dxf/dx_iface/part_18_part_00.inc` | 105 | 643 | `bool dx_iface::inspectDwgAssociativeVariables( const dxfRW::DxfObjectsWriteView& view, bool debug) noexcept` |
| `dwg2dxf/dx_iface/part_19_part_01.inc` | 2 | 755 | `bool dx_iface::inspectStandardDwgOutput(const dxfRW::DxfObjectsWriteView& view) noexcept` |
| `dwg2dxf/dx_iface/part_20_part_00.inc` | 409 | 781 | `bool makeDwgDynamicOutputGroups( const DRW_DynamicBlockObject& source, dxfRW& writer, std::vector<DRW_Variant>& groups, ` |
| `dwg2dxf/dx_iface/part_22_part_01.inc` | 3 | 717 | `bool dx_iface::inspectDwgTableStylesOutput( const dxfRW::DxfObjectsWriteView& view) noexcept` |
| `dwg2dxf/dx_iface/part_23_part_00.inc` | 218 | 781 | `bool dx_iface::collectDxfMLineXdataEntitySources( std::map<std::uint32_t,DxfMLineXdataEntitySource>& result, std::size_t` |
| `dwg2dxf/dx_iface/part_29_part_00.inc` | 104 | 802 | `void dx_iface::addRawDxfObject(const DRW_RawDxfObject& data)` |
| `dwg2dxf/dx_iface/part_29_part_01.inc` | 5 | 955 | `bool dx_iface::validateSortEntsGraph(const dx_data& data, bool debug)` |
| `dwg2dxf/dx_iface/part_30.inc` | 985 | 741 | `bool dx_iface::fileImport(const std::string& fileI, dx_data *fData, bool debug, DRW::DxfCodePagePolicy codePagePolicy)` |
| `dwg2dxf/dx_iface/part_31.inc` | 108 | 822 | `bool validateLayoutGraph(const dx_data& data, DRW::Version targetVersion, const std::vector<std::uint32_t>& resolvedSunH` |
| `dwg2dxf/dx_iface/part_32_part_01.inc` | 4 | 676 | `bool dx_iface::prepareTableFallbackGraph(dx_data& data, DRW::Version targetVersion)` |
| `dwg2dxf/dx_iface/prepare_extension_object_graph_part_01.inc` | 1265 | 678 | `template<typename GraphState, typename Reject, typename ExamineEdge, typename PreflightEdgeCandidateCount, typename Exam` |
| `dwg2dxf/dx_iface/prepare_extension_object_graph_part_01.inc` | 624 | 632 | `template<typename GraphFrame, typename GraphState, typename Reject, typename ExamineEdge, typename QueueTarget, typename` |
| `dwg2dxf/dx_iface/prepare_extension_object_graph_part_01.inc` | 12 | 601 | `template<typename GraphFrame, typename GraphState, typename Reject, typename ExamineEdge, typename PreflightEdgeCandidat` |
| `dwg2dxf/dx_iface/prepare_extension_object_graph_part_03.inc` | 1673 | 772 | `bool dx_iface::prepareExtensionObjectGraph(dx_data* data, bool includeNamedObjectRoot)` |
| `tests/split/dwg2dxf_adapter_tests_part_03.inc` | 771 | 713 | `bool dimensionPictureBlockFullConversion(std::uint64_t nonce)` |
| `tests/split/dwg2dxf_adapter_tests_part_04.inc` | 56 | 956 | `bool rasterDwgSourceProfileEed(bool historyOnly = false, bool rootedOnly = false, bool entryClosureOnly = false, bool co` |
| `tests/split/dwg2dxf_adapter_tests_part_05.inc` | 54 | 822 | `bool xrecordOwnedExtensionClosure(bool faultsOnly = false, bool plotSourceOnly = false, bool legacyOutputOnly = false)` |
| `tests/split/dwg2dxf_adapter_tests_part_06.inc` | 376 | 519 | `bool rootedImageDictionaryUnselectedControls(bool importedCommonOnly = false, bool focusedLegacyPair = false)` |
| `tests/split/dwg2dxf_adapter_tests_part_06.inc` | 1279 | 472 | `bool generatedImageDefinitionExtensions()` |
| `tests/split/dwg2dxf_adapter_tests_part_09.inc` | 1231 | 943 | `bool dynamicBlockSourceGraphCensus(const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_10.inc` | 54 | 734 | `bool dynamicBlockVisibilityComposedGraphOutputProfile()` |
| `tests/split/dwg2dxf_adapter_tests_part_10.inc` | 901 | 600 | `bool dynamicBlockGraphFailureReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_12.inc` | 55 | 652 | `bool ac1024AcdsOpaqueProxyMatchesOda(const std::string& sourcePath, const std::string& odaDxfPath)` |
| `tests/split/dwg2dxf_adapter_tests_part_13.inc` | 54 | 913 | `bool opaqueDwgSourceInventory(const std::string& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_15.inc` | 831 | 921 | `bool pointCloudAndNavisworksAdapterTransport()` |
| `tests/split/dwg2dxf_adapter_tests_part_15.inc` | 170 | 660 | `bool classicPointCloudGraphOutputControls( bool binary, const std::filesystem::path& graphPath)` |
| `tests/split/dwg2dxf_adapter_tests_part_16.inc` | 54 | 779 | `bool dwgProxyEntityOutputGate()` |
| `tests/split/dwg2dxf_adapter_tests_part_18.inc` | 1404 | 862 | `bool verifyModelDocViewStyleRawOutput( const std::filesystem::path& directory, const std::string& drawing, bool binary, ` |
| `tests/split/dwg2dxf_adapter_tests_part_18.inc` | 58 | 723 | `bool runModelDocViewStyleAdmissionControls( const std::filesystem::path& directory, bool binary, const std::string& draw` |
| `tests/split/dwg2dxf_adapter_tests_part_18.inc` | 785 | 607 | `bool buildModelDocViewStyleExpectedRaw( dx_data& data, const std::filesystem::path& path, const std::filesystem::path& o` |
| `tests/split/dwg2dxf_adapter_tests_part_19.inc` | 58 | 852 | `bool runModelDocViewStyleTypedWriterControls( const std::filesystem::path& directory, const std::string& drawing, bool b` |
| `tests/split/dwg2dxf_adapter_tests_part_21.inc` | 72 | 963 | `bool typedDwgR24TableStyleDxfRoundTrip(bool binary, std::uint64_t nonce, bool inheritedCustomMargins = false, std::int32` |
| `tests/split/dwg2dxf_adapter_tests_part_22.inc` | 1149 | 674 | `bool tableWriterRoundTrip(bool binary)` |
| `tests/split/dwg2dxf_adapter_tests_part_23.inc` | 756 | 705 | `bool fieldListMembershipOutput()` |
| `tests/split/dwg2dxf_adapter_tests_part_25.inc` | 1209 | 920 | `bool associativeDxfCallbackContract()` |
| `tests/split/dwg2dxf_adapter_tests_part_25.inc` | 54 | 785 | `bool spatialFilterCallbackCaptureAndLossGate()` |
| `tests/split/dwg2dxf_adapter_tests_part_27.inc` | 1451 | 627 | `bool physicalXRecordOutputReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_28.inc` | 55 | 860 | `bool physicalSortEntsOutputReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_29.inc` | 856 | 979 | `bool physicalViewportOutputReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_29.inc` | 320 | 534 | `bool verifyPhysicalViewportOutputReadback( const dx_data& source, const std::filesystem::path& outputPath, bool binary, ` |
| `tests/split/dwg2dxf_adapter_tests_part_30.inc` | 601 | 978 | `bool physicalLayoutOutputReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_30.inc` | 1581 | 660 | `bool physicalAc1018LayoutOutputReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_30.inc` | 56 | 543 | `bool physicalTitleBlockDynamicGraphReadback( const dx_data& source, const dx_data& output, const std::filesystem::path& ` |
| `tests/split/dwg2dxf_adapter_tests_part_31.inc` | 1041 | 721 | `bool physicalLayerStateXrecordSourceAdmission( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_31.inc` | 55 | 464 | `bool physicalAc1024EmptyLayerStateRootOutputReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_33.inc` | 1496 | 464 | `bool physicalTableStyleOutputReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_34.inc` | 1212 | 433 | `bool physicalAc1018DictionaryVarOutputReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_35.inc` | 902 | 990 | `bool physicalMLeaderStyleOutputReadback( const std::filesystem::path& sourcePath, DRW::Version targetVersion = DRW::AC10` |
| `tests/split/dwg2dxf_adapter_tests_part_35.inc` | 56 | 721 | `bool physicalMaterialOutputReadback( const std::filesystem::path& sourcePath, DRW::Version outputVersion = DRW::AC1024)` |
| `tests/split/dwg2dxf_adapter_tests_part_36.inc` | 595 | 742 | `bool physicalAssociativeDimensionDependencyOutputReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_36.inc` | 55 | 538 | `bool physicalAssociativeVariableOutputReadback( const std::filesystem::path& sourcePath)` |
| `tests/split/dwg2dxf_adapter_tests_part_37.inc` | 1153 | 575 | `bool associativeDwgRootNetworkValueDependencyExport()` |
| `tests/split/dwg2dxf_adapter_tests_part_37.inc` | 629 | 523 | `bool associativeDwgGeometryDependencyGraphExport()` |
| `tests/split/dwg2dxf_adapter_tests_part_39.inc` | 1185 | 913 | `bool rootDictionaryVarWriterClosure(const std::filesystem::path& directory, bool binary)` |
| `tests/split/dwg2dxf_adapter_tests_part_41.inc` | 1524 | 671 | `bool rootMLeaderStyleColorControls( const std::filesystem::path& directory, const std::string& encoding, bool binary)` |
| `tests/split/dwg2dxf_adapter_tests_part_42.inc` | 614 | 691 | `bool rootMLeaderStyleEnumBooleanStringControls( const std::filesystem::path& directory, const std::string& encoding, boo` |
| `tests/split/dwg_local_roundtrip_part_04.inc` | 949 | 735 | `bool runDxfAcdsMultipleDataStorageProjection( bool binary, const std::filesystem::path& directory, bool keepOutput)` |
| `tests/split/dwg_local_roundtrip_part_09.inc` | 4 | 697 | `bool runDxfSurfaceRoundTrip(bool binary, const std::filesystem::path& directory, bool keepOutput)` |
| `tests/split/dwg_local_roundtrip_part_10.inc` | 55 | 650 | `) : kind == 73 ? libdxfrw_test::makeRawProxyObject(sourceVersion, 0x700u) : makeCliSkippedObject(kind, 0, sourceVersion)` |
| `tests/split/dwg_local_roundtrip_part_18.inc` | 4 | 981 | `int generateMalformedObjectSource( char** argv, DRW::Version version, const MalformedObjectSourceOptions& options)` |
| `tests/split/dwg_local_roundtrip_part_23.inc` | 938 | 619 | `bool DwgBlockRecordXrefWireTestAccess::fixedObjectFrameAvoidsFullCheckpoint()` |
| `tests/split/dwg_object_vectors_part_07.inc` | 3 | 702 | `bool testR2007TableCellTypeReaderCellOverrideVectors( TestContext& t, TableDwgCodecProbe& table)` |
| `tests/split/dxf_fixture_part_01.inc` | 857 | 680 | `void collisionAndOutputControls()` |
| `tests/split/dxf_fixture_part_02.inc` | 1107 | 834 | `void testBackgroundSunCallbackRetention(TestContext& t)` |
| `tests/split/dxf_fixture_part_02.inc` | 2 | 619 | `void testDwgViewportProjection(TestContext& t)` |
| `tests/split/dxf_fixture_part_11.inc` | 194 | 889 | `void testBlockXrefPathRoundTrip(TestContext& t)` |
| `tests/split/dxf_fixture_part_18.inc` | 44 | 464 | `bool run(const std::filesystem::path& dir)` |
| `tests/split/dxf_fixture_part_20.inc` | 600 | 977 | `bool singleGeometryEntityProviderProof(const std::filesystem::path& path, bool binary,bool requireRemap, std::string_vie` |
| `tests/split/dxf_fixture_part_30.inc` | 701 | 804 | `void checkDataLinkAdapterPhysicalOutput( TestContext& t, const std::filesystem::path& path, bool binary, bool exported, ` |
| `tests/split/dxf_fixture_part_33.inc` | 2 | 747 | `void testTypedProxyGraphicLossPolicy(TestContext& t)` |
| `tests/split/graph_preservation_part_03.inc` | 369 | 712 | `void testAcisRootedProjectionGraphLinks( TestContext& t, const AcisRootedBodyProjectionBaseState& base, const AcisRooted` |
