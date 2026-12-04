# AC1021 HATCH boundary-spline knot-count control

## Outcome

Qualified the AC1021 HATCH boundary-spline knot-count guard and corrected retry at the direct boundary-body helper. ODA v5.4.1 §20.4.75, printed page 196, defines a spline edge's knot count as BL group 95, followed by the control-point count and repeated BD knot values. The local parser's 10,000-item ceiling is a resource policy, not a DWG format maximum.

The generated boundary body contains one spline edge with 10,000 complete BD knots, two complete 2RD control points and the trailing boundary-handle count. The test independently scans the full body and changes only the same-width knot count field to 10,001 while retaining all 10,000 knots and following controls. The helper rejects the count and leaves a previously parsed spline published; a reset followed by the corrected body succeeds on the same parser instance.

This is a boundary-body helper control, not a full HATCH entity-envelope test or an independent producer/native CAD qualification. The over-limit count intentionally has no 10,001st physical knot.

## Evidence

- ODA v5.4.1 §20.4.75, printed page 196: BL 95 is the knot count; repeated knots are BD 40 and control points are 2RD 10. The extracted local reference text SHA-256 is f2b23bb7b0e7191a1a18f9f32c643c5635a90c65ee692e6913988820e032953a.
- Reader path: src/drw_entities.cpp:25400-25421, DRW_Hatch::parseDwgBoundaryData; it bounds knot count before reserve and the repeated knot loop. The committed parser blob is f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264.
- The generated body has 10,000 exact BD knots, two 2RD controls and zero boundary handles. Its encoded body is 82,527 bytes.
- Valid control succeeds. Count 10,001 is refused with the previously parsed spline preserved. Reset plus same-instance corrected retry succeeds.
- Direct output: AC1021 HATCH complete boundary-spline knot count guard and retry: PASS knots=10000 mutatedCount=10001 bodyBytes=82527.

## Checks

- cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests --parallel 2 — passed.
- ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_hatch_boundary_spline_knot_count$' --output-on-failure — 1/1 passed under AddressSanitizer.
- Combined count and truncation regressions, including HATCH pattern, seed, boundary, SPLINE, GEODATA and IDBUFFER controls — 13/13 passed under AddressSanitizer in 3.88 seconds.

## Scope boundary

The result covers AC1021 HATCH boundary-spline knot counts in the direct typed body helper. Other boundary-spline control-point and fit-point counts, R2010+ spline tails, other HATCH counts, full entity framing, graph resolution, independent producer and native CAD profiles remain separate. No parser behavior changed.
