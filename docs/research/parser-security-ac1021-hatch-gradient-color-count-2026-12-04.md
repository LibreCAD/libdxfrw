# AC1021 HATCH gradient-color count control

## Outcome

Qualified the AC1021 HATCH gradient-color count guard and corrected retry through the full `DRW_Hatch::parseDwg` entry point. ODA v5.4.1 §20.4.75, printed pages 194–195, defines the gradient-color count as BL group 453 followed by repeated gradient-color records. The local 10,000-item ceiling is a reader resource policy, not a DWG format maximum.

The generated AC1021 HATCH object contains 10,000 complete gradient-color records in a 137,559-byte frame. An independent scanner decodes every record. The test changes only the same-width BL count to 10,001 and confirms every other frame bit and the frame length remain unchanged. Parsing rejects the over-limit count and clears gradient state; the corrected frame succeeds on the same parser instance.

This uses the in-tree AC1021 writer to make the control frame. It does not establish independent producer/native CAD support or a semantic gradient interoperability profile. The over-limit count intentionally has no 10,001st physical record.

## Evidence

- ODA v5.4.1 §20.4.75, printed pages 194–195: BL 453 is the gradient-color count, followed by repeated BD 463, BS, BL color and RC fields, then TV 470 gradient name. The extracted local reference text SHA-256 is f2b23bb7b0e7191a1a18f9f32c643c5635a90c65ee692e6913988820e032953a.
- Reader guard: `src/drw_entities.cpp:2214-2219`, `readBoundedHatchGradient`; it checks `kMaxHatchItems` before reserving the gradient-color vector. The committed parser blob is f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264.
- The AC1021 frame contains 10,000 complete gradient-color records with bounded values and colors. The scanner checks each BD value, zero reserved BS, packed RGB BL and zero flags RC.
- Count 10,001 is refused; the frame differs from the valid control only within the BL count field, and no other bytes or bits are changed. The parser clears gradient state on refusal, then accepts corrected same-instance retry.
- Direct output: `AC1021 HATCH complete gradient-color count guard and retry: PASS colors=10000 mutatedCount=10001 frameBytes=137559`.

## Checks

- `cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests -j2` — passed.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_hatch_gradient_color_count$' --output-on-failure` — 1/1 passed under AddressSanitizer.
- Combined HATCH, SPLINE, GEODATA and IDBUFFER count/truncation regressions — 16/16 passed under AddressSanitizer in 4.18 seconds.

## Scope boundary

The result covers the AC1021 gradient-color count guard in the full typed HATCH parser with a generated in-tree writer frame. It does not qualify independent producer/native CAD behavior, gradient semantic interoperability, other HATCH counts, graph resolution or release-level fuzz/sanitizer coverage. No parser behavior changed.
