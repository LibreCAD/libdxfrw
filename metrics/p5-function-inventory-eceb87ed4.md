# P5 function inventory at `eceb87ed4`

The full `tools/metrics.py` census reports 30 functions at or above 400 physical brace-to-brace lines: one in the adapter and 29 in tests. This scanner includes nested lambdas and comments/blanks, excludes signature lines before the opening brace, and is heuristic rather than an AST count. Zero tracked C++ area files exceed 2,500 lines and zero area functions reach 1,000. Full machine-readable census: `/private/tmp/pr106-eceb-full.json` (local scratch; not guaranteed to persist).

| Lines | Source | Opening line | Scanner header |
|---:|---|---:|---|
| 990 | `tests/split/dwg2dxf_adapter_tests_part_35.inc` | 930 | `bool physicalMLeaderStyleOutputReadback( const std::filesystem::path& sourcePath, DRW::Version targetVersion = DRW::AC10` |
| 981 | `tests/split/dwg_local_roundtrip_part_18.inc` | 4 | `int generateMalformedObjectSource( char** argv, DRW::Version version, const MalformedObjectSourceOptions& options)` |
| 979 | `tests/split/dwg2dxf_adapter_tests_part_29.inc` | 871 | `bool physicalViewportOutputReadback( const std::filesystem::path& sourcePath)` |
| 978 | `tests/split/dwg2dxf_adapter_tests_part_30.inc` | 601 | `bool physicalLayoutOutputReadback( const std::filesystem::path& sourcePath)` |
| 977 | `tests/split/dxf_fixture_part_20.inc` | 600 | `bool singleGeometryEntityProviderProof(const std::filesystem::path& path, bool binary,bool requireRemap, std::string_vie` |
| 963 | `tests/split/dwg2dxf_adapter_tests_part_21.inc` | 72 | `bool typedDwgR24TableStyleDxfRoundTrip(bool binary, std::uint64_t nonce, bool inheritedCustomMargins = false, std::int32` |
| 956 | `tests/split/dwg2dxf_adapter_tests_part_04.inc` | 56 | `bool rasterDwgSourceProfileEed(bool historyOnly = false, bool rootedOnly = false, bool entryClosureOnly = false, bool co` |
| 955 | `dwg2dxf/dx_iface/part_29_part_01.inc` | 5 | `bool dx_iface::validateSortEntsGraph(const dx_data& data, bool debug)` |
| 921 | `tests/split/dwg2dxf_adapter_tests_part_15.inc` | 831 | `bool pointCloudAndNavisworksAdapterTransport()` |
| 862 | `tests/split/dwg2dxf_adapter_tests_part_18.inc` | 1426 | `bool verifyModelDocViewStyleRawOutput( const std::filesystem::path& directory, const std::string& drawing, bool binary, ` |
| 860 | `tests/split/dwg2dxf_adapter_tests_part_28.inc` | 55 | `bool physicalSortEntsOutputReadback( const std::filesystem::path& sourcePath)` |
| 852 | `tests/split/dwg2dxf_adapter_tests_part_19.inc` | 58 | `bool runModelDocViewStyleTypedWriterControls( const std::filesystem::path& directory, const std::string& drawing, bool b` |
| 822 | `tests/split/dwg2dxf_adapter_tests_part_05.inc` | 54 | `bool xrecordOwnedExtensionClosure(bool faultsOnly = false, bool plotSourceOnly = false, bool legacyOutputOnly = false)` |
| 804 | `tests/split/dxf_fixture_part_30.inc` | 701 | `void checkDataLinkAdapterPhysicalOutput( TestContext& t, const std::filesystem::path& path, bool binary, bool exported, ` |
| 785 | `tests/split/dwg2dxf_adapter_tests_part_25.inc` | 54 | `bool spatialFilterCallbackCaptureAndLossGate()` |
| 779 | `tests/split/dwg2dxf_adapter_tests_part_16.inc` | 54 | `bool dwgProxyEntityOutputGate()` |
| 742 | `tests/split/dwg2dxf_adapter_tests_part_36.inc` | 595 | `bool physicalAssociativeDimensionDependencyOutputReadback( const std::filesystem::path& sourcePath)` |
| 734 | `tests/split/dwg2dxf_adapter_tests_part_10.inc` | 54 | `bool dynamicBlockVisibilityComposedGraphOutputProfile()` |
| 721 | `tests/split/dwg2dxf_adapter_tests_part_31.inc` | 1051 | `bool physicalLayerStateXrecordSourceAdmission( const std::filesystem::path& sourcePath)` |
| 705 | `tests/split/dwg2dxf_adapter_tests_part_23.inc` | 756 | `bool fieldListMembershipOutput()` |
| 660 | `tests/split/dwg2dxf_adapter_tests_part_15.inc` | 170 | `bool classicPointCloudGraphOutputControls( bool binary, const std::filesystem::path& graphPath)` |
| 660 | `tests/split/dwg2dxf_adapter_tests_part_30.inc` | 1581 | `bool physicalAc1018LayoutOutputReadback( const std::filesystem::path& sourcePath)` |
| 652 | `tests/split/dwg2dxf_adapter_tests_part_12.inc` | 55 | `bool ac1024AcdsOpaqueProxyMatchesOda(const std::string& sourcePath, const std::string& odaDxfPath)` |
| 650 | `tests/split/dwg_local_roundtrip_part_10.inc` | 55 | `) : kind == 73 ? libdxfrw_test::makeRawProxyObject(sourceVersion, 0x700u) : makeCliSkippedObject(kind, 0, sourceVersion)` |
| 627 | `tests/split/dwg2dxf_adapter_tests_part_27.inc` | 1451 | `bool physicalXRecordOutputReadback( const std::filesystem::path& sourcePath)` |
| 600 | `tests/split/dwg2dxf_adapter_tests_part_10.inc` | 901 | `bool dynamicBlockGraphFailureReadback( const std::filesystem::path& sourcePath)` |
| 543 | `tests/split/dwg2dxf_adapter_tests_part_30.inc` | 56 | `bool physicalTitleBlockDynamicGraphReadback( const dx_data& source, const dx_data& output, const std::filesystem::path& ` |
| 538 | `tests/split/dwg2dxf_adapter_tests_part_36.inc` | 55 | `bool physicalAssociativeVariableOutputReadback( const std::filesystem::path& sourcePath)` |
| 464 | `tests/split/dwg2dxf_adapter_tests_part_33.inc` | 1496 | `bool physicalTableStyleOutputReadback( const std::filesystem::path& sourcePath)` |
| 433 | `tests/split/dwg2dxf_adapter_tests_part_34.inc` | 1212 | `bool physicalAc1018DictionaryVarOutputReadback( const std::filesystem::path& sourcePath)` |
