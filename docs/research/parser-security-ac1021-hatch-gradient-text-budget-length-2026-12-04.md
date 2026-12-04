# AC1021 HATCH aggregate gradient-text budget control

## Outcome

Qualified the HATCH gradient-text byte budget through the full `DRW_Hatch::parseDwg` entry point for optional gradient color names. The reader accumulates decoded UTF-8 bytes from each color name, color-book name, and the final gradient name against the 16 MiB `kMaxTableStringBytes` ceiling in `readBoundedHatchGradient`.

The generated AC1021 HATCH frame contains 512 color names of 32,768 ASCII bytes each, exactly 16,777,216 decoded bytes. The scanner checks all gradient records and UTF-16 string units using the AC1021 text decoder. A same-width mutation changes only the last name's encoded UTF-16 length from 32,769 to 32,770 units; the full parser rejects the resulting over-budget text and resets gradient state. The corrected frame succeeds on the same parser instance.

This control uses the in-tree AC1021 writer. It exercises the aggregate budget through color names; it does not independently qualify color-book-name or non-empty gradient-name contributions, producer/native CAD interoperability, or gradient semantics.

## Evidence

- ODA v5.4.1 §20.4.75 describes the HATCH gradient color records and their optional text fields; the local source enforces a 16 MiB aggregate decoded-text reader budget.
- Reader guard: `src/drw_entities.cpp:2222-2225`, `readBoundedHatchGradient`; the committed parser blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`.
- The valid control has 512 complete color records, each carrying a 32,768-byte color name. All 512 encoded strings decode to exactly 16 MiB in aggregate.
- The final string's encoded length is changed from 32,769 to 32,770 UTF-16 units without changing field width. The frame remains the same size and every bit outside that field is unchanged.
- Full-parser refusal clears gradient state; corrected same-instance retry succeeds.
- Direct output: `AC1021 HATCH aggregate gradient-text length guard and retry: PASS colorNames=512 textBytes=16777216 mutatedUnits=32770 frameBytes=33563709`.

## Checks

- `cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests -j2` — passed.
- Direct `--gradient-string-budget-length` case — passed under AddressSanitizer.
- `ctest --test-dir build-asan-custom -R 'libdxfrw_security_ac102[124]_hatch' --output-on-failure` — 11/11 passed under AddressSanitizer in 19.19 seconds.

## Scope boundary

The result covers AC1021 HATCH aggregate gradient text contributed by color names, using a generated in-tree writer control. The over-budget mutation is a one-code-unit length increase; it does not add a physical 32,769th ASCII character. No parser behavior changed. Color-book names, non-empty gradient names, other count/length owners, independent producer/native CAD behavior, graph resolution, and release-level fuzz/sanitizer qualification remain open.
