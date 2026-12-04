# AC1024 TABLEGEOMETRY cell-count corpus

## Scope

This receipt qualifies the existing `DRW_TableGeometry::parseDwg` cell-count guard for one generated AC1024 (`R2010`) TABLEGEOMETRY object body. The direct parser test exercises the declared count, every corresponding cell body and soft-pointer handle, invalid-input state reset, and corrected retry on the same model instance. Object dispatch is outside this test.

## Wire basis and generated controls

ODA v5.4.1 §20.4.103 describes TABLEGEOMETRY row count, column count, their product as the cell count, each cell's flags/width/height/content count, and a soft-pointer handle for each cell. The section is on printed page 247. ODA does not specify libdxfrw's `kMaxCells == 10000` resource ceiling as a format maximum. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_table_geometry_cell_count_security_tests.cpp` creates a valid 1×1 object and an over-limit object with 73 rows, 137 columns, and exactly 10,001 cells. Row and column counts remain within their individual reader bounds, and 73×137 equals the declared cell count. The generated source contains all 10,001 minimal cell bodies (zero flags, widths, heights and content records) and all 10,001 soft-pointer cell handles. An independent probe decodes each body and handle, checks the count boundary and verifies 40,008 source bytes remain at the count and 10,001 object-body bytes after it. The parser refuses at the maximum-cell check after the bounded body-size proof and before reserving or walking the cell array.

The same `DRW_TableGeometry` first parses the 1×1 control, rejects the 10,001-cell control with invalidated input and cleared prior state, then parses the corrected 1×1 control on that same instance.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_table_geometry_cell_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_(block_record_(owned_count|insert_count|preview_size|reactor_count)|group_handle_count|table_geometry_cell_count)$' --output-on-failure` — 6/6 passed in 18.49 seconds; TABLEGEOMETRY passed in 0.03 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- TABLEGEOMETRY control output: `AC1024 generated TABLEGEOMETRY cell count 10001 exceeds the reader guard 10000 with 40008 bytes and 10001 object bytes available; complete cell and handle runs; reset/retry PASS`.

## Provenance and limits

The source baseline is `4d1c11db82b8d6e1fe9991875d56d14a8547c358`. The paired JSON receipt records baseline Git blobs, the generated test's absence at baseline and tested worktree SHA-256 values. This slice adds a generated direct-parser test, CTest registration, evidence receipts and plan queue records; it does not change parser code or reader limits.

This is a direct parser control for one AC1024 TABLEGEOMETRY cell-count reader ceiling. It does not establish a DWG format maximum or qualify TABLEGEOMETRY dispatch, native producer output, other versions, other count-bearing objects, full-file page handling, callback/output publication or destination preservation. Other DWG count/length owners and the separate page, truncation, graph and release gates remain open.
