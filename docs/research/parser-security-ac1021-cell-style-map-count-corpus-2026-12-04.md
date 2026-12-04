# AC1021 CELLSTYLEMAP cell-style-count corpus

## Scope

This receipt qualifies the existing `DRW_CellStyleMap::parseDwg` cell-style-count ceiling for one generated AC1021 (R2007) object. The direct parser test exercises a valid one-style object, an exact over-limit count with every declared record and string present, input invalidation and state reset, and corrected retry on the same map instance. Object-type dispatch and full-file page parsing are outside this test.

## Wire basis and generated controls

ODA v5.4.1 §20.4.102, printed page 247, defines the CELLSTYLEMAP BL number of cell styles and the repeated cell-style fields by reference to §20.4.101.4. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`. ODA does not define `kMaxTableStyleItems == 100000` as a DWG format maximum.

`tests/dwg_cell_style_map_count_security_tests.cpp` generates a valid one-style AC1021 CELLSTYLEMAP and an over-limit object with exactly 100,001 styles. Every repeated body record carries its type, absent-data marker, custom style ID and data class. The separate string stream carries all 100,001 names, including the bounded R2007+ extended string-stream length. The object handle stream carries the soft-pointer parent/owner reference. An independent probe decodes the count, every style record and name, the complete stream boundaries and owner reference; it verifies 3,202,357 total source bytes and 699,542 object bytes remain after the count.

The reader validates that the bounded body can contain the declared count, then rejects 100,001 at the 100,000 local ceiling before reserving the cell-style vector or iterating the records. The same `DRW_CellStyleMap` that parsed the valid one-style control rejects the over-limit object with invalidated input and cleared common/style state, then parses the corrected valid control.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Debug -DLIBDXFRW_ENABLE_ASAN=ON` — completed; CMake reported that `LIBDXFRW_ENABLE_ASAN` is unused. The existing build cache and executable carry `-fsanitize=address -fno-omit-frame-pointer`.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_cell_style_map_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_cell_style_map_count$' --output-on-failure` — 1/1 passed in 2.64 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1; no sanitizer findings.
- Control output: `AC1021 generated CELLSTYLEMAP count 100001 exceeds the reader guard 100000 with 3202357 bytes and 699542 object bytes available; complete style and name runs, owner reference, reset/retry PASS`.

## Provenance and limits

The source baseline is `7c24184d688c65a01533e031c38b60d00d987b76`. The paired JSON receipt records baseline Git blobs, the generated test's absence at baseline, and tested worktree SHA-256 values. The parser implementation, class declaration and safety limits match the source baseline. This slice adds a generated direct-parser test, CTest registration, evidence receipts and plan queue records; it does not change parser code or reader limits.

This qualifies one AC1021 direct-parser count ceiling. It does not qualify CELLSTYLEMAP dispatch, native producer output, later versions, table-style semantics, graph closure, full-file page parsing, callback/output publication or any other count/length profile. The 100,000 value is a local reader resource ceiling, not an established DWG semantic maximum.
