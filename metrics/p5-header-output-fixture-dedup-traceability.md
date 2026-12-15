# P5.4 generated DXF HEADER output fixture traceability

## Scope and retained profiles

The comparison baseline is `60d79e03e`. Three generated HEADER output-fixture writers in `dxf_fixture_part_11.inc` and `dxf_fixture_part_12.inc` had byte-identical bodies after substituting their profile-specific version-name lookup. They now call `dxfHeaderGeneratedOutput`, passing the original lookup result. Replacing the forwarding bodies with their originals and removing the helper reconstructs both baseline fragments byte-for-byte. The split manifest verifier preserves 1,130 other function bodies.

The helper preserves the original null-version refusal, ASCII/binary stream and writer construction, version setup, initial SECTION write, `DRW_Header::write` call, writer-error check and ordered HEADER terminator/ENTITIES/LINE/EOF framing. Each original short-circuit remains in the same order. The input fixture writers are separate: their prior error/short-circuit behavior differs and was not changed.

| Retained output wrapper and original lookup | Retained test and profiles | Retained output controls |
|---|---|---|
| `dxfHeaderWideVariableOutput` / `dxfHeaderVersionName` | `testDxfHeaderWideVariableWireValues`: ASCII/binary, AC1015 and AC1032, nonzero/explicit-zero/absent source modes | Ordered HEADER fields and scalar values, readback model, one following LINE with expected coordinates. |
| `dxfHeaderCustomPropertyOutput` / `dxfCustomPropertyVersionName` | `testDxfHeaderCustomPropertyRoundTrip`: ASCII/binary, AC1018 and AC1021 output targets, ordered and duplicate/empty/unicode properties | Exact ordered property events, model values, one following LINE, copy/move and target gates. |
| `dxfHeaderRequiredVersionsOutput` / `dxfRequiredVersionsVersionName` | `testDxfHeaderRequiredVersions`: ASCII/binary, AC1027 and AC1032 source/target combinations, present and absent values including zero, large positive and minimum signed 64-bit | Exact group-160 values and output/readback model, one following LINE where asserted, copy/move and target gates. |

All original fixture input cases, test assertions, labels and ordering remain; the table summarizes their output coverage rather than claiming every assertion exercises the common output helper. The registered CTests are `libdxfrw_header_custom_property_roundtrip` and `libdxfrw_header_required_versions`; `--header-wide-variable-wire-values` is exercised directly because no separate registration was found.

## Mutation and local comparison

Both registered CTests and the wide-variable selector passed in an isolated build before and after consolidation. For a fixture-only mutation in the isolated `/private/tmp/pr106-mline-fixture-dedup` copy, the common output fixture wrote `BROKEN_SENTINEL` instead of the following `LINE` record. No production parser, DWG reader or writer was changed. The wide-variable, custom-property and REQUIREDVERSIONS direct selectors each exited 1 and reported their retained output/readback assertion failures. Restoring the fixture byte-for-byte and rebuilding the isolated control executable returned all three selectors to passing.

The mutation control executable and its unmutated/restored controls were separately compiled at `-O0` with the isolated build's normal libraries; the registered CTest baselines and changed runs use the isolated CMake build configuration. The mutant logs' SHA-256 hashes are `1938d86eaecfca6b101d38dedcf65b25e32278eb05a9f5e923530ec048282b3d` (wide), `68846bb7607935ac9e83c9357dcca9810b988e2c89f925ab88834235f6439f9a` (custom) and `7f3f2143cd3f7d66bedb999e96bc672dca20383a19191bea7ba7e1def94a1107` (required versions). The scratch logs are temporary and may not persist. This single framing mutation demonstrates the retained output/readback controls; it does not establish independent producer interoperability or individually test every HEADER field mutation.

With unrelated worktree content held constant, the ten-line normalized duplicate-window scan across tracked tests changed from 18,583 out of 473,906 normalized lines to 18,517 out of 473,858. These are local comparative figures, not immutable baseline totals.

In the worktree normal and ASan/UBSan builds, the registered custom-property and REQUIREDVERSIONS CTests passed 2/2, and the separate wide-variable selector passed in each build. Tests ran sequentially with separate temporary directories.
