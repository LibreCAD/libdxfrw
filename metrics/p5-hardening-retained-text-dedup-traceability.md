# P5.4 retained-text budget control traceability

## Scope and comparison

The baseline is `aaebad625ed0ebf3525884ea59e634c14bd51dca`. Twenty-eight per-profile `parseRecords` lambdas in the three split hardening fragments below now call `parseRetainedTextBudgetRecords` with the probe and output types listed. This consolidates the test harness; it does not change the production reader. Each lambda retains its original call signature, its captured binary mode, and the caller's tests and iteration order.

The original 28 lambda bodies were compared after normalizing whitespace and substituting only probe type, output type and local record variable; all matched. The three complete original source fragments were also reconstructed byte-for-byte by replacing the new forwarding lambdas with their corresponding original text and removing the helper. The table maps **all** replaced lambdas to the same retained test functions; their `t.expect` expressions and fixtures remain in place. Counts are static `t.expect(` call sites in each original function, not dynamic assertion counts. The 276 listed sites are retained, including diagnostic labels, exact/under-limit checks and retry/value assertions where present. Individual profiles differ; this table does not assert that every function contains every type of check.

`testDxfModelDocViewStyleTextOwnerBudgetCase` is instantiated for detail and section styles. Both ASCII and binary loops in the individual functions are retained where originally present. The default `libdxfrw_hardening` test reaches all listed functions except `testDxfTextstyleTextOwnerBudget`, which is exercised separately by the `--dxf-textstyle-font-owner-budget` selector. The six non-identical nearby lambdas (POINTCLOUDEX, POINTCLOUD, LAYER, DICTIONARY, LAYER_INDEX and RENDERSETTINGS) remain separate so their finalization, completeness or token-transfer behavior is not weakened.

| Original and retained fragment | Original and retained test function | Probe / output types | Retained static assertion sites |
|---|---|---|---:|
| `hardening_part_06.inc` | `testDxfLTypeRetainedTextBudget` | `ExposedLType` / `DRW_LType` | 18 |
| `hardening_part_06.inc` | `testDxfMLineStyleDescriptionOwnerBudget` | `ExposedMLineStyle` / `DRW_MLineStyle` | 8 |
| `hardening_part_06.inc` | `testDxfMLeaderStyleTextOwnerBudget` | `ExposedMLeaderStyle` / `DRW_MLeaderStyle` | 7 |
| `hardening_part_06.inc` | `testDxfVisualStyleDescriptionOwnerBudget` | `ExposedVisualStyle` / `DRW_VisualStyle` | 7 |
| `hardening_part_06.inc` | `testDxfGroupDescriptionOwnerBudget` | `ExposedGroup` / `DRW_Group` | 12 |
| `hardening_part_06.inc` | `testDxfTextstyleTextOwnerBudget` | `ExposedTextstyle` / `DRW_Textstyle` | 12 |
| `hardening_part_06.inc` | `testDxfDimstyleTextOwnerBudget` | `ExposedDimstyle` / `ExposedDimstyle` | 14 |
| `hardening_part_06.inc` | `testDxfImageDefNameOwnerBudget` | `ExposedImageDef` / `DRW_ImageDef` | 12 |
| `hardening_part_06.inc` | `testDxfMaterialTextOwnerBudget` | `ExposedMaterial` / `DRW_Material` | 12 |
| `hardening_part_06.inc` | `testDxfUnderlayDefinitionTextOwnerBudget` | `ExposedUnderlayDefinition` / `DRW_UnderlayDefinition` | 12 |
| `hardening_part_06.inc` | `testDxfScaleNameOwnerBudget` | `ExposedScale` / `DRW_Scale` | 12 |
| `hardening_part_07.inc` | `testDxfPointCloudDefFilenameOwnerBudget` | `ExposedPointCloudDef` / `DRW_PointCloudDef` | 12 |
| `hardening_part_07.inc` | `testDxfPointCloudColorMapSchemeOwnerBudget` | `ExposedPointCloudColorMap` / `DRW_PointCloudColorMap` | 8 |
| `hardening_part_07.inc` | `testDxfTableStyleNameOwnerBudget` | `TableStyleParseProbe` / `DRW_TableStyle` | 8 |
| `hardening_part_07.inc` | `testDxfDictionaryVarValueOwnerBudget` | `DictionaryVarParseProbe` / `DRW_DictionaryVar` | 8 |
| `hardening_part_07.inc` | `testDxfViewportTextOwnerBudget` | `ViewportParseProbe` / `DRW_Viewport` | 8 |
| `hardening_part_07.inc` | `testDxfLayerFilterNameOwnerBudget` | `LayerFilterParseProbe` / `DRW_LayerFilter` | 7 |
| `hardening_part_07.inc` | `testDxfLightListNameOwnerBudget` | `LightListParseProbe` / `DRW_LightList` | 7 |
| `hardening_part_07.inc` | `testDxfDimensionAssociationXrefTextOwnerBudget` | `ExposedDimensionAssociation` / `DRW_DimensionAssociation` | 9 |
| `hardening_part_08.inc` | `testDxfDataLinkTextOwnerBudget` | `ExposedDataLink` / `DRW_DataLink` | 11 |
| `hardening_part_08.inc` | `testDxfTableCellTextOwnerBudget` | `ExposedTable` / `ExposedTable` | 7 |
| `hardening_part_08.inc` | `testDxfModelDocViewStyleTextOwnerBudgetCase` | `Style` / `Style` | 7 |
| `hardening_part_08.inc` | `testDxfMLineStyleLinetypeOwnerBudget` | `ExposedMLineStyle` / `ExposedMLineStyle` | 7 |
| `hardening_part_08.inc` | `testDxfXRecordStringOwnerBudget` | `ExposedXRecord` / `ExposedXRecord` | 7 |
| `hardening_part_08.inc` | `testDxfDbColorBookNameOwnerBudget` | `ExposedDbColor` / `ExposedDbColor` | 12 |
| `hardening_part_08.inc` | `testDxfNavisworksPathOwnerBudget` | `ExposedNavisworksModelDef` / `DRW_NavisworksModelDef` | 12 |
| `hardening_part_08.inc` | `testDxfPlotSettingsTextOwnerBudget` | `ExposedPlotSettings` / `DRW_PlotSettings` | 7 |
| `hardening_part_08.inc` | `testDxfLayoutPlotSettingsTextOwnerBudget` | `ExposedLayout` / `DRW_Layout` | 13 |

## Mutation control

In an isolated `/private/tmp/pr106-mline-fixture-dedup` copy, the generated LTYPE fixture in `tests/split/hardening_part_03.inc` wrote `corrupt linetype description` in place of `current linetype description`, preserving string length. No parser or production DWG reader was modified. The retained `--dxf-ltype-retained-owner-budget` control exited 1 with 16 assertion failures, including the exact logical-byte check, in both ASCII and binary iterations. The fixture was restored byte-for-byte, explicitly touched to avoid a stale same-timestamp build, rebuilt, and the same selector passed. The isolated mutant log SHA-256 is `5c31da50a57e875b1dc23771a449fcab30b6e45a0be65ee530e689d85fe70e72`; the restored-selector log SHA-256 is `9ac966e6cf88d5acf377023ffca7d13019bcf8f5de7375bf7bf676693b988b7e`. These scratch logs are local temporary artifacts and are not guaranteed to persist.

This is one fixture mutation for the shared parsing-loop group, and it checks retained LTYPE value assertions; it does not individually mutation-test every other profile or establish DWG wire interoperability. The isolated full default hardening CTest also passed before mutation. The first restore attempt did not rebuild the same-timestamp fixture and therefore ran the stale mutant binary; touching the restored fixture and rebuilding produced the passing result recorded above.

## Focused validation

The `libdxfrw_hardening_tests` target built in the normal and ASan/UBSan trees. In each tree, the registered `libdxfrw_hardening` CTest passed, followed by a direct `--dxf-textstyle-font-owner-budget` run, which passed. The hardening split manifest verifier preserved 345 other function bodies and explicitly lists the helper and 28 changed test functions.

In the same measured worktree, the 10-line normalized duplicate-window scan across tracked `tests/` paths changed from 19,557 duplicated lines out of 474,734 normalized lines to 19,193 out of 474,279. Other unrelated uncommitted worktree edits were held constant for that before/after comparison; the measurement is not an immutable historical baseline.
