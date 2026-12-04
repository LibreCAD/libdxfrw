# AC1021 HATCH boundary-spline control-count control

## Outcome

Qualified the AC1021 HATCH boundary-spline control-count guard and corrected retry in the direct boundary-body helper. ODA v5.4.1 §20.4.75, printed page 196, defines the spline edge control-point count as BL group 96, followed by repeated 2RD control points. The local parser's 10,000-item ceiling is a resource policy, not a DWG format maximum.

The generated body contains one spline edge, three complete BD knots, 10,000 complete 2RD control points and the trailing boundary-handle count. The test independently scans the full body and changes only the same-width control-count field to 10,001 while retaining all 10,000 control points and the trailing count. The helper rejects the count and leaves the previously parsed two-control spline published; reset followed by the corrected body succeeds on the same parser instance.

This is a boundary-body helper control, not a full HATCH entity-envelope test or an independent producer/native CAD qualification. The over-limit count intentionally has no 10,001st physical control point.

## Evidence

- ODA v5.4.1 §20.4.75, printed page 196: BL 96 is the control-point count and repeated control points are 2RD 10. The extracted local reference text SHA-256 is f2b23bb7b0e7191a1a18f9f32c643c5635a90c65ee692e6913988820e032953a.
- Reader path: `src/drw_entities.cpp:25400-25448`, `DRW_Hatch::parseDwgBoundaryData`; it bounds the control count before reserve and before the repeated-control loop. The committed parser blob is f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264.
- The generated body has three exact BD knots, 10,000 2RD controls and zero boundary handles. Its encoded body is 160,020 bytes.
- Valid control succeeds. Count 10,001 is refused with the previously parsed spline preserved. Reset plus same-instance corrected retry succeeds.
- Direct output: `AC1021 HATCH complete boundary-spline control count guard and retry: PASS controls=10000 mutatedCount=10001 bodyBytes=160020`.

## Checks

- `cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests -j2` — passed.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_hatch_boundary_spline_(knot|control)_count$' --output-on-failure` — 2/2 passed under AddressSanitizer.
- Combined count and truncation regressions covering HATCH, SPLINE, GEODATA and IDBUFFER controls — 14/14 passed under AddressSanitizer in 4.02 seconds.

## Scope boundary

The result covers AC1021 HATCH boundary-spline control-point counts in the direct typed body helper. Other boundary-spline counts, R2010+ spline tails, other HATCH counts, full entity framing, graph resolution, independent producer and native CAD profiles remain separate. No parser behavior changed.
