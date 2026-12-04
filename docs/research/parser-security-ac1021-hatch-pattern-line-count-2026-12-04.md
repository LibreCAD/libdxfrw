# AC1021 HATCH pattern-definition-line count control

## Outcome

Qualified the AC1021 HATCH pattern-definition-line count guard and corrected retry. ODA v5.4.1 §20.4.75, printed page 197, defines numdeflines as BS group 78. Each repeated record contains five BD values for its angle, origin and offset, followed by a BS dash count and any BD dash values. The local reader ceiling is 10,000 records and is a resource policy, not a DWG format maximum.

The generated AC1021 writer frame contains 10,000 complete pattern-line records, each with its five BD fields and zero dash count. The test independently scans all records, then changes only the same-width count field from 10,000 to 10,001 while retaining all 10,000 records. The typed-object parser refuses before reserving or iterating the pattern-line array, clears published state, and accepts the corrected frame on the same parser instance.

The mutated count intentionally has no 10,001st physical record. This exercises the pre-allocation count guard with the maximum permitted payload present; it is a generated writer/parser control, not an independent producer or native CAD qualification.

## Evidence

- ODA v5.4.1 §20.4.75, printed page 197: numdeflines is BS group 78; pattern line fields are repeated BD values followed by a BS dash count. The extracted local reference text SHA-256 is f2b23bb7b0e7191a1a18f9f32c643c5635a90c65ee692e6913988820e032953a.
- Reader path: src/drw_entities.cpp:25645-25681, DRW_Hatch::parseDwg; it bounds the BS count before reserve and the repeated record loop. The committed parser blob is f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264.
- The generated AC1021 frame has 10,000 fully scanned line records and is 15,041 bytes. The over-limit mutant retains those same records and declares 10,001.
- Valid maximum control succeeds. The over-limit count is refused and resets HATCH state. Corrected same-instance retry succeeds and rechecks all 10,000 pattern lines.
- Direct output: AC1021 HATCH complete pattern-line count guard and retry: PASS lines=10000 mutatedCount=10001 frameBytes=15041.

## Checks

- cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests --parallel 2 — passed.
- ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_hatch_pattern_line_count$' --output-on-failure — 1/1 passed under AddressSanitizer.
- Combined count and truncation regressions, including the previous HATCH, SPLINE, GEODATA and IDBUFFER controls — 12/12 passed under AddressSanitizer in 3.77 seconds.

## Scope boundary

The result covers AC1021 HATCH pattern-definition-line counts in the direct typed-object parser. Other HATCH counts, versions, graph resolution, independent producer and native CAD profiles remain separate. No parser behavior changed.
