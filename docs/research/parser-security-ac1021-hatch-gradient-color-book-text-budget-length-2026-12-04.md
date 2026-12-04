# AC1021 HATCH gradient color-book text budget control

## Outcome

Qualified the HATCH aggregate text-byte guard through the full `DRW_Hatch::parseDwg` entry point for optional gradient color-book names. `readBoundedHatchGradient` counts each decoded color-book name into the same 16 MiB budget used for gradient color names and the final gradient name.

The generated AC1021 HATCH frame contains 512 complete gradient records whose color-book names total exactly 16,777,216 decoded bytes. An independent scanner checks every record, flags byte, and UTF-16 code unit. A same-width mutation changes only the last color-book string length from 32,769 to 32,770 units. The full parser rejects the over-budget text and resets gradient state; corrected same-instance retry succeeds.

This control uses the in-tree AC1021 writer and isolates color-book-name contribution. The prior color-name control is a separate slice. This does not independently qualify non-empty final gradient-name contribution or producer/native CAD interoperability.

## Evidence

- ODA v5.4.1 §20.4.75 describes the repeated HATCH gradient color record and optional text values. The local reader accounts for decoded name bytes in `readBoundedHatchGradient`.
- Color-book guard: `src/drw_entities.cpp:2350-2355`; aggregate byte check: `src/drw_entities.cpp:2288-2294`. The committed parser blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`.
- The valid frame has 512 complete color records, each carrying a 32,768-byte color-book name and no color name. The decoded aggregate is exactly 16 MiB.
- The final encoded string length changes by one UTF-16 code unit without changing field width; the frame size is unchanged and all bits outside the length field match.
- Full-parser refusal clears gradient state; corrected same-instance retry succeeds.
- Direct output: `AC1021 HATCH aggregate gradient color-book text guard: PASS records=512 textBytes=16777216 mutatedUnits=32770 frameBytes=33563709`.

## Checks

- `cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests -j2` — passed.
- Direct `--gradient-book-string-budget-length` case — passed under AddressSanitizer.
- `ctest --test-dir build-asan-custom -R 'libdxfrw_security_ac102[124]_hatch' --output-on-failure` — 12/12 passed under AddressSanitizer in 37.30 seconds.

## Scope boundary

The result covers AC1021 HATCH aggregate budget contribution from color-book names, with a generated in-tree writer control. The over-budget mutation adds one encoded UTF-16 unit without adding a corresponding physical character. No parser behavior changed. Non-empty final gradient-name contribution, other count/length owners, independent producer/native CAD behavior, graph resolution, and release-level fuzz/sanitizer qualification remain open.
