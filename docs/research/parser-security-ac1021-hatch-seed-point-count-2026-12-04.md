# AC1021 HATCH seed-point count control

## Outcome

Qualified the AC1021 HATCH seed-point count guard and corrected retry. ODA v5.4.1 §20.4.75, printed page 198, defines numseedpoints as BL group 98 followed by repeated 2RD points. The local parser applies a 10,000-item reader ceiling; that ceiling is a resource policy, not a DWG format maximum.

The generated AC1021 writer frame contains 10,000 complete seed points. The test independently decodes every 2RD pair and changes only the same-width count field to 10,001, leaving all 10,000 pairs in the frame. The typed-object parser rejects the count before reserving or iterating the point array, clears published seed-point state, and accepts the corrected frame on the same parser instance.

The mutated count intentionally has no 10,001st physical point. This exercises the pre-allocation count guard with the maximum permitted payload present; it is a generated writer/parser control, not an independent producer or native CAD qualification.

## Evidence

- ODA v5.4.1 §20.4.75, printed page 198: numseedpoints is BL group 98 and the repeated point is 2RD group 10. The extracted local reference text SHA-256 is f2b23bb7b0e7191a1a18f9f32c643c5635a90c65ee692e6913988820e032953a.
- Reader path: src/drw_entities.cpp:25691-25704, DRW_Hatch::parseDwg; it reads the bounded BL count before DRW::reserve and the repeated 2RD loop. The committed parser blob is f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264.
- The generated AC1021 frame has 10,000 complete points and is 160,062 bytes. The test verifies the exact coordinates and 2RD ordering in both the valid frame and mutated frame.
- Valid maximum control succeeds. The 10,001 count is refused and resets HATCH state. Corrected same-instance retry succeeds and rechecks all points.
- Direct output: AC1021 HATCH complete seed-point count guard and retry: PASS points=10000 mutatedCount=10001 frameBytes=160062.

## Checks

- cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests --parallel 2 — passed.
- ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_hatch_seed_point_count$' --output-on-failure — 1/1 passed under AddressSanitizer.
- Combined count and truncation regressions, including the previous SPLINE, GEODATA, IDBUFFER and HATCH controls — 11/11 passed under AddressSanitizer in 3.59 seconds.

## Scope boundary

The result covers AC1021 HATCH seed-point counts in the direct typed-object parser. Other HATCH definition-line, dash, gradient, boundary, entity-handle, graph-resolution, producer and native CAD profiles remain separate. No parser behavior changed.
