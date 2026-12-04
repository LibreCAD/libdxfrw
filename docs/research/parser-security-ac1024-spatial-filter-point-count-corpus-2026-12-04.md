# AC1024 SPATIAL_FILTER point-count corpus

## Scope

This receipt qualifies the existing `DRW_SpatialFilter::parseDwg` boundary-point count ceiling for one generated AC1024 (`R2010`) SPATIAL_FILTER object body. The direct parser test exercises the count, every corresponding raw 2D point and remaining body fields, invalid-input state reset, and corrected retry on the same model instance. Object dispatch is outside this test.

## Wire basis and generated controls

ODA v5.4.1 §20.4.94 defines `Numpts` as a BS followed by that many 2RD points, then the extrusion, clip-bound origin, flags, matrices, and common handle tail. The section is on printed page 223. ODA does not define libdxfrw's `kMaxBoundaryPoints == 10000` reader ceiling as a format maximum. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_spatial_filter_point_count_security_tests.cpp` creates a valid square-boundary control and an over-limit control with exactly 10,001 points. The generated source includes every raw 2D point, all remaining SPATIAL_FILTER body fields, and a complete common handle tail. An independent probe decodes all points and the tail fields, confirms 160,028 source bytes remain at the count and 160,024 object-body bytes follow it. The parser refuses at the 10,000-point reader ceiling before its count-capacity proof or boundary-vector reservation.

The same `DRW_SpatialFilter` first parses the four-point control, rejects the 10,001-point control with invalidated input and cleared prior state, then parses the corrected square control on that same instance.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_spatial_filter_point_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_(block_record_(owned_count|insert_count|preview_size|reactor_count)|group_handle_count|table_geometry_cell_count|spatial_filter_point_count)$' --output-on-failure` — 7/7 passed in 18.40 seconds; SPATIAL_FILTER passed in 0.08 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- SPATIAL_FILTER control output: `AC1024 generated SPATIAL_FILTER point count 10001 exceeds the reader guard 10000 with 160028 bytes and 160024 object bytes available; complete point body; reset/retry PASS`.

## Provenance and limits

The source baseline is `594d69875cfd2fefb8ec7bd0ff92fbd4d9f94732`. The paired JSON receipt records baseline Git blobs, the generated test's absence at baseline and tested worktree SHA-256 values. This slice adds a generated direct-parser test, CTest registration, evidence receipts and plan queue records; it does not change parser code or reader limits.

This is a direct parser control for one AC1024 SPATIAL_FILTER point-count reader ceiling. It does not establish a DWG format maximum or qualify SPATIAL_FILTER dispatch, native producer output, other versions, other count-bearing objects, full-file page handling, callback/output publication or destination preservation. Other DWG count/length owners and the separate page, truncation, graph and release gates remain open.
