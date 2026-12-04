# AC1021 HATCH pattern dash-count control

## Outcome

Qualified the AC1021 HATCH pattern dash-count guard and retry. The control uses one non-solid pattern definition line and ODA §20.4.75's `BS` dash count followed by repeated `BD` dash lengths. The reader's `kMaxHatchItems` ceiling is 10,000 and is a resource policy, not a DWG format maximum.

The local AC1021 writer generated a full HATCH frame with 10,000 dash values. The test independently walks the frame and decodes every value. It then changes only the same-width count field from 10,000 to 10,001, preserving all 10,000 encoded dash values, and rechecks the count and complete available run before calling the reader. The reader refuses the over-limit count before reserving or iterating the dash list, clears published HATCH state, and accepts the original valid frame on the same parser instance.

This test qualifies the local count guard with the maximum allowed repeated payload present; it does not provide 10,001 dash values after the deliberately over-limit count. It is a generated writer/parser control, not an independent producer witness or a native CAD qualification.

## Evidence

- ODA v5.4.1 §20.4.75, printed page 197: `numdashes` is `BS` group 79 and each repeated `dashlength` is `BD` group 49. The local extracted reference text SHA-256 is `f2b23bb7b0e7191a1a18f9f32c643c5635a90c65ee692e6913988820e032953a`.
- Reader path: `src/drw_entities.cpp` at `DRW_Hatch::parseDwg`, count guard and bounded repeated dash parser around lines 25662–25673. The committed parser blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. The worktree version differs only in unrelated DWG app-data extraction edits outside this HATCH path.
- The generated over-limit frame has 10,000 complete `BD` values; the test checks the exact values in order and confirms the count field is 10,001 before invoking `parseDwg`.
- Valid maximum control succeeds. The over-limit field is refused with pattern state reset. Corrected same-instance retry succeeds and rechecks all 10,000 values.
- Direct output: `AC1021 HATCH complete pattern dash count guard and retry: PASS dashes=10000 mutatedCount=10001 frameBytes=82535`.

## Checks

- `cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests --parallel 2` — passed.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_hatch_pattern_dash_count$' --output-on-failure` — 1/1 passed under AddressSanitizer.
- Combined count and truncation regressions, including the preceding SPLINE, GEODATA, IDBUFFER and HATCH controls — 10/10 passed under AddressSanitizer in 3.50 seconds.

## Scope boundary

The result covers AC1021 HATCH pattern dash counts in the direct typed-object parser. Other HATCH definition-line, seed-point, gradient, boundary, entity-handle, graph-resolution, producer and native CAD profiles remain outside this slice. No parser behavior changed.
