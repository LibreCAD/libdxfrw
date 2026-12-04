# AC1024 HATCH boundary-spline fit-point-count control

## Outcome

Qualified the AC1024 HATCH boundary-spline fit-point-count guard and corrected retry in the direct boundary-body helper. ODA v5.4.1 §20.4.75, printed page 196, specifies the R24 fit-point count as BL group 97, followed by repeated 2RD fit points and start/end tangent vectors. In the local parser, the R2010+ branch reads this tail for AC1024 and later. The 10,000-item ceiling is a reader resource policy, not a DWG format maximum.

The generated body contains one spline edge, three complete BD knots, two complete 2RD control points, 10,000 complete 2RD fit points, both tangent vectors and the trailing boundary-handle count. The test independently scans the full body and changes only the same-width fit-count field to 10,001 while retaining all 10,000 fit points and following data. The helper rejects the count and leaves the previously parsed two-fit-point spline published; reset followed by the corrected body succeeds on the same parser instance.

This is a boundary-body helper control, not a full HATCH entity-envelope test or an independent producer/native CAD qualification. The over-limit count intentionally has no 10,001st physical fit point.

## Evidence

- ODA v5.4.1 §20.4.75, printed page 196: the R24 fit-point count is BL 97, fit points are repeated 2RD group 11, and start/end tangents are 2RD groups 12/13. The extracted local reference text SHA-256 is f2b23bb7b0e7191a1a18f9f32c643c5635a90c65ee692e6913988820e032953a.
- Reader path: `src/drw_entities.cpp:25450-25479`, `DRW_Hatch::parseDwgBoundaryData`; the AC1024 R2010+ branch bounds the fit count before reserve and before the repeated-fit loop, then reads both tangents. The committed parser blob is f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264.
- The generated body has three BD knots, two 2RD controls, 10,000 2RD fit points, both tangent vectors and zero boundary handles. Its encoded body is 160,085 bytes.
- Valid control succeeds. Count 10,001 is refused with the previously parsed two-fit-point spline preserved. Reset plus same-instance corrected retry succeeds.
- Direct output: `AC1024 HATCH complete boundary-spline fit-point count guard and retry: PASS fitPoints=10000 mutatedCount=10001 bodyBytes=160085`.

## Checks

- `cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests -j2` — passed.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_hatch_boundary_spline_fit_point_count$' --output-on-failure` — 1/1 passed under AddressSanitizer.
- Combined count and truncation regressions covering HATCH, SPLINE, GEODATA and IDBUFFER controls — 15/15 passed under AddressSanitizer in 4.03 seconds.

## Scope boundary

The result covers AC1024 HATCH boundary-spline fit-point counts in the direct typed body helper. Other HATCH counts, full entity framing, graph resolution, independent producer and native CAD profiles remain separate. No parser behavior changed.
