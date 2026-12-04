# AC1032 TABLESTYLE cell-style-count corpus

## Scope

This receipt qualifies the existing `DRW_TableStyle::parseDwg` R24 TABLESTYLE cell-style-count ceiling for one generated AC1032 direct-parser profile. It covers the exact first over-limit count, a complete repeated-style body and detached string stream, common and class-specific owner handles, parser-state reset, and corrected retry on the same TABLESTYLE instance. Object dispatch, full-file page parsing, producer qualification, and broad AC1032 reader support remain outside this slice.

## Wire basis and generated controls

ODA v5.4.1 §20.4.101.2, printed page 243, defines the R24 TABLESTYLE cell-style count as BL followed by repeated cell-style records; the usual count is three. ODA does not define the local `kMaxTableStyleItems == 100000` reader ceiling as a DWG maximum. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_r24_table_style_count_security_tests.cpp` generates complete AC1032 TABLESTYLE controls. The positive control has three styles. The overflow frame has the exact first value over the reader limit, 100,001, and contains all 100,001 repeated body records and names, bounded R2007+ string-stream framing, a soft-pointer common parent, and the hard-ownership TABLESTYLE cell-style owner. An independent probe decodes the count, every repeated body record and name, string bounds, both handle roles, and the frame end. The source is 3,826,975 bytes, including 1,124,081 object bytes after the count, 2,702,868 bounded string-data bytes, and 48 handle-stream bits.

The parser performs its minimum body-budget and string/handle checks, then refuses the count above 100,000 before vector reservation or repeated-record traversal. The same parser instance accepts the three-style control, refuses and clears state for the overflow frame, and accepts the corrected control again.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Debug -DLIBDXFRW_ENABLE_ASAN=ON` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_r24_table_style_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1032_table_style_count$' --output-on-failure` — 1/1 passed in 1.86 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1032 generated TABLESTYLE count 100001 is refused at the 100000 reader ceiling; 3826975 source bytes contain 1124081 object bytes after the count, 2702868 bounded string-data bytes and 48 handle bits; all repeated style bodies and names are present; state reset and corrected same-object retry PASS`.

## Provenance and limits

The source baseline is `4c6b36624334759d1d4bc9887d7b09d610db8c04`. The paired JSON receipt records baseline Git blobs, the new test's absence at baseline, and tested-worktree hashes. Parser implementation and the reader ceiling are unchanged; this slice adds a generated direct-parser test, CTest registration, receipts, and plan records. The test does not establish the local ceiling as a format maximum or qualify TABLESTYLE dispatch, native producer output, graph closure, callback publication, page handling, or other count/length owners.
