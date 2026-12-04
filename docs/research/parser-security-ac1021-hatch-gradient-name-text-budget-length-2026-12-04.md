# AC1021 HATCH all-field gradient text budget control

## Outcome

Qualified the final gradient-name contribution to the 16 MiB aggregate HATCH gradient text budget through the full `DRW_Hatch::parseDwg` entry point. This control combines all three accounted fields: stop color names, stop color-book names, and the final gradient name.

The generated AC1021 HATCH frame contains 512 complete gradient records. Stop color names and color-book names contribute 16,716,800 decoded bytes; the final gradient name contributes 60,416 bytes, for exactly 16,777,216 bytes. Every encoded string fits the AC1021 BS length field. An independent scanner checks the full record and UTF-16 string stream. A same-width mutation changes only the final TV length from 60,417 to 60,418 units. The full parser rejects the resulting one-byte excess, clears gradient state, and accepts the corrected frame on the same parser instance.

This uses the in-tree AC1021 writer. Together with the separate color-name and color-book-name controls, it exercises the aggregate limit through every field the reader accounts. It does not qualify independent producer/native CAD interoperability or gradient semantics.

## Evidence

- ODA v5.4.1 §20.4.75 defines the repeated gradient color records, optional text fields, and final TV gradient name.
- Final-name budget guard: `src/drw_entities.cpp:2360-2366`, `readBoundedHatchGradient`; aggregate accounting helper at `src/drw_entities.cpp:2288-2294`. The committed parser blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`.
- The scanner verifies all 512 record values, packed colors, flags, both optional strings per record, the final gradient name and the HATCH name.
- The mutation changes only the final encoded TV length by one UTF-16 unit; its bit width and the complete frame size are unchanged, and every frame bit outside the length field matches.
- Full-parser refusal clears gradient state and text; corrected same-instance retry succeeds.
- Direct output: `AC1021 HATCH all-field aggregate gradient text guard: PASS stopTextBytes=16716800 gradientNameBytes=60416 totalTextBytes=16777216 mutatedUnits=60418 frameBytes=33565895`.

## Checks

- `cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests -j2` — passed.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_hatch_gradient_name_text_budget_length$' --output-on-failure` — 1/1 passed under AddressSanitizer in 18.19 seconds.

## Scope boundary

The result covers the AC1021 HATCH aggregate gradient text limit across stop color names, color-book names, and the final gradient name, using a generated in-tree writer control. The over-budget mutation changes the encoded length by one unit without adding a matching physical character. Other DWG count/length owners, independent producer/native CAD behavior, graph resolution, and release-level fuzz/sanitizer qualification remain open.
