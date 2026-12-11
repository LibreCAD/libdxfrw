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

The table records selector arguments, not a claim that every encoder/version consumes each argument identically. Other nearby selectors with distinct return types or mode behavior were deliberately left unchanged.

## Mutation control

In an isolated `/private/tmp/pr106-mline-fixture-dedup` source and build copy, the `DRW_AppId::encodeDwgForWriter` catch handler was changed to swap the staged body into the caller before returning failure. No `parseDwg` body or DWG reader was modified. The registered `libdxfrw_dwg_object_encoder_allocation_retry` CTest failed with `APPID AC1012-inline: rollback failed at allocation 0 encoded=0`. Restoring the writer byte-for-byte, touching it, rebuilding, and rerunning the same registered test passed. The mutant log SHA-256 is `1be9b90fa8c49f86adc8898b23801715667457a368930d2cea3a44f93165c163`; the restored log SHA-256 is `245ca70fb954bf45e2781e7bcac83284ff6fc5ba81d6fa49862c9c152677b4f8`. The logs are temporary local artifacts and may not persist. This demonstrates that the retained rollback control detects one APPID writer failure mutation; it does not independently mutation-test each other object or alias mode.

The isolated registered allocation CTest passed before the mutation. In a same-worktree comparison with unrelated edits held constant, the ten-line normalized duplicate-window count across tracked tests changed from 19,193 out of 474,291 normalized lines to 18,987 out of 474,151; these are not immutable historical baseline totals.

## Focused validation

The `libdxfrw_dwg_object_encoder_allocation_tests` target built in the worktree's normal and ASan/UBSan trees. The registered `libdxfrw_dwg_object_encoder_allocation_retry` CTest passed in each tree (0.34 s and 1.54 s respectively). The split manifest verifier preserved 93 unchanged function bodies and explicitly lists the shared helper and all nine changed callers.
