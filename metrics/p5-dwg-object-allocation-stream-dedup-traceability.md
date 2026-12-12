# P5.4 DWG object allocation stream-selector traceability

## Scope and original controls

The comparison baseline is `72a0d017a`. Nine byte-equivalent, seven-mode output-selection lambdas in the two `dimassoc_dwg_encoder_allocation` fragments now call `selectImageDefinitionStreams`. Their containing functions, version selection, fixture values, diagnostic labels, calls to `sweepTransactionalEncoder`, and registration are retained. The two original fragments reconstruct byte-for-byte when the new forwarding lambdas are replaced with their former bodies and the helper is removed; all nine original selector bodies also compare identically after whitespace normalization. The split manifest verifier preserved 93 other function bodies.

Each retained call to `sweepTransactionalEncoder` still creates seeded body/string/handle buffers, checks a clean encoding, calibrates the allocation count, injects failure at every calibrated offset, requires one new allocation failure and unchanged original buffers, then requires retry bytes and stream metadata to equal the clean encoding. Error messages and short-circuit ordering remain in that common harness. This mapping identifies source-level calls, not the number of dynamic allocation offsets exercised.

| Retained selector caller | Retained calls and profiles in the driver |
|---|---|
| `sweepAppId` | 7 stream modes for APPID |
| `sweepUcs` | 7 stream modes for UCS |
| `sweepView` | 7 stream modes for VIEW |
| `sweepTextstyle` | 7 stream modes for TEXTSTYLE |
| `sweepDimstyle` | 7 stream modes for DIMSTYLE |
| `sweepVport` | 7 stream modes for VPORT |
| `sweepLtype` | 7 stream modes for LTYPE |
| `sweepGeoData` | 7 stream modes for GEODATA |
| `sweepIndexObject` | 105 calls across the 18 object profiles listed below; selected versions and per-profile mode subsets are unchanged |

The 105 `sweepIndexObject` calls cover IDBUFFER, LAYER_INDEX, SPATIAL_INDEX, OBJECT_PTR, PARTIAL_VIEWING_INDEX, POINTCLOUD_DEFINITION, POINTCLOUD_DEFINITION_EX, POINTCLOUD_REACTOR, POINTCLOUD_REACTOR_EX, NAVISWORKSMODELDEF, POINTCLOUDCOLORMAP, SUNSTUDY, RENDERSETTINGS, SECTION_MANAGER, SECTION_SETTINGS, MOTIONPATH, CURVEPATH, and POINTPATH. The point-cloud variants and section profiles do not each run all seven modes; their original subsets remain in the driver. These are 161 retained call sites in total (105 plus eight groups of seven), subject to the original driver's short-circuit behavior.

| Mode | String output passed to encoder | Handle output passed to encoder |
|---|---|---|
| R13InlineSeparateArguments, R2004DetachedHandles, Separate | string buffer | handle buffer |
| SharedStringAndHandle | string buffer | same string buffer |
| AllBody | null | null |
| BodyStringDetachedHandles | body buffer | handle buffer |
| SeparateStringBodyHandles | string buffer | body buffer |

The table records selector arguments, not a claim that every encoder/version consumes each argument identically. At that checkpoint, nearby selectors with distinct return types or mode behavior were left unchanged; the later pair-return consolidation is documented below.

## Mutation control

In an isolated `/private/tmp/pr106-mline-fixture-dedup` source and build copy, the `DRW_AppId::encodeDwgForWriter` catch handler was changed to swap the staged body into the caller before returning failure. No `parseDwg` body or DWG reader was modified. The registered `libdxfrw_dwg_object_encoder_allocation_retry` CTest failed with `APPID AC1012-inline: rollback failed at allocation 0 encoded=0`. Restoring the writer byte-for-byte, touching it, rebuilding, and rerunning the same registered test passed. The mutant log SHA-256 is `1be9b90fa8c49f86adc8898b23801715667457a368930d2cea3a44f93165c163`; the restored log SHA-256 is `245ca70fb954bf45e2781e7bcac83284ff6fc5ba81d6fa49862c9c152677b4f8`. The logs are temporary local artifacts and may not persist. This demonstrates that the retained rollback control detects one APPID writer failure mutation; it does not independently mutation-test each other object or alias mode.

The isolated registered allocation CTest passed before the mutation. In a same-worktree comparison with unrelated edits held constant, the ten-line normalized duplicate-window count across tracked tests changed from 19,193 out of 474,291 normalized lines to 18,987 out of 474,151; these are not immutable historical baseline totals.

## Focused validation

The `libdxfrw_dwg_object_encoder_allocation_tests` target built in the worktree's normal and ASan/UBSan trees. The registered `libdxfrw_dwg_object_encoder_allocation_retry` CTest passed in each tree (0.34 s and 1.54 s respectively). The split manifest verifier preserved 93 unchanged function bodies and explicitly lists the shared helper and all nine changed callers.

## Pair-return selector consolidation

After `dd1be6c5f`, seven additional selectors in `dimassoc_dwg_encoder_allocation_part_01.inc` reuse the same `selectImageDefinitionStreams` helper and adapt its two pointer fields to the original `std::pair` interface. The six PlotSettings, Layout, Dictionary, DictionaryWithDefault, DictionaryVar and Group selector bodies were byte-identical; IMAGEDEF spelled R13/2004 and Separate as two identical case blocks. Removing that redundant break makes its switch text identical to the others. The common switch was compared with the already retained helper, and replacing the seven wrappers with their original bodies reconstructs the entire source fragment byte-for-byte. The same seven-mode table above therefore applies.

| Retained caller | Driver call sites and version profiles |
|---|---|
| `sweepImageDefinition` | 7 modes; AC1012, AC1018 and AC1021 selected by mode |
| `sweepPlotSettings` | 7 modes; AC1012, AC1018 and AC1021 selected by mode |
| `sweepLayout` | 7 modes; AC1012, AC1018 and AC1021 selected by mode |
| `sweepDictionary` | 9 calls spanning AC1012, AC1014, AC1015, AC1018 and AC1021 |
| `sweepDictionaryWithDefault` | 8 calls spanning AC1012, AC1015, AC1018 and AC1021 |
| `sweepDictionaryVar` | 7 calls spanning AC1012, AC1018 and AC1021 |
| `sweepGroup` | 7 modes in `indexAndGroupAllocationSweepFailed` |

All 52 original call sites, version/mode choices, fixture data and per-offset clean/calibration/rollback/retry predicates remain in their original order. The functions retain their own harnesses and output diagnostics; this change does not move their failure checks into `sweepTransactionalEncoder`. The original short-circuit order is unchanged.

For an isolated mutation in `/private/tmp/pr106-mline-fixture-dedup`, the `DRW_PlotSettings::encodeDwg` writer catch handler was changed to swap its staged body into the caller before returning failure. No parser or DWG reader was changed. The registered allocation CTest failed immediately after all seven IMAGEDEF modes passed, where its next control is PlotSettings; its own final message is the generic allocation-transaction failure. The writer was restored byte-for-byte, touched and rebuilt, after which the registered test passed. A first immediate restoration attempt retained the mutant object due to timestamp granularity; a later forced rebuild compiled the restored writer before the passing run. The mutant CTest log SHA-256 is `5b759563e65766236f9ed898a2aea4dd157f922528b7ee00024c888cbe52fe71`; the passing restored log SHA-256 is `245ca70fb954bf45e2781e7bcac83284ff6fc5ba81d6fa49862c9c152677b4f8`. The temporary logs may not persist. This is one PlotSettings rollback mutation for the shared selector group, not separate mutation proof for each record, version or stream mode.

With unrelated working-tree content held constant, the ten-line normalized duplicate-window scan across tracked tests changed from 18,987 out of 474,178 normalized lines to 18,844 out of 474,071. These are local comparison figures, not immutable historical baseline totals.

For the pair-return consolidation, `libdxfrw_dwg_object_encoder_allocation_retry` passed in the normal and ASan/UBSan worktree builds (0.56 s and 2.78 s respectively). The split manifest verifier preserved 86 other function bodies and explicitly names the seven changed callers.

## Follow-up: independent seven-mode pointer oracle

An isolated scratch harness copied the current exact `EncoderOutputs`, `ImageDefinitionStreams` and `selectImageDefinitionStreams` definitions and supplied a separately written seven-row pointer-identity oracle matching the retained mode table above. The harness was compiled at `-O0 -std=c++17` with warnings as errors against an isolated normal core. All seven clean rows passed. Five separate scratch-only selector mutations changed one distinct switch arm at a time: the common separate-stream arm, shared string/handle arm, all-body arm, body-string arm and body-handle arm. The oracle detected exactly the affected rows: R13/R2004/Separate for the first mutation and one corresponding row for each other mutation. Restoring the selector byte-for-byte, rebuilding and rerunning returned all seven rows to passing with baseline-identical output.

This directly checks the selector's pointer mapping and alias/null choices, independently of any writer's output. It does **not** show that each encoder consumes those arguments identically, exercise all 213 dynamic call sites or allocation offsets, or mutate a production writer. No production parser, reader or writer changed. The combined scratch mutation diff SHA-256 is `66472a0f63e1dbf309732d41cf3d163a18bf5bd95990c771b90f8f680b3391a6`. The separate, shared, all-body, body-string and body-handle mutant logs hash respectively to `99ce668def4f61e726f5de4c9b08fb2fcb1c7599e200940922a94e467f5d5570`, `acc25fd8267b82bc0973c402dc0aaad2a6347a256b597ba9a2afa53439447323`, `18275dc828b34f40b186b372d0630a92c6cad839d9b99e5cac6f990f1db3492f`, `3e959f3b282143372ffd52db5e77031a5bb4683460ad941f641d38ae217efd53`, and `3cab69d59804c737e4d3f09faeaa4b82bb3a9f3c7aaf2ecea750168586fe62f1`. Scratch artifacts may disappear.

The registered DWG object-encoder allocation CTest was rerun from the existing Release and ASan executables and passed in both. Those executables were not rebuilt for this evidence-only follow-up; the selector fragments and core archives predated the executables at the check.
