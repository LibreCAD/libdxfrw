# AC1024 FIELDLIST count corpus

## Scope

This receipt qualifies the existing `DRW_FieldList::parseDwg` item-count ceiling for one generated AC1024 (`R2010`) FIELDLIST body. The direct parser test exercises the count, its complete common body and soft-pointer handle stream, input-state reset, and corrected retry on the same FIELDLIST instance. Class dispatch is outside this test.

## Wire basis and generated controls

ODA v5.4.1 §20.4.77 defines a BL number of fields, a B unknown flag, and a repeated H field handle with DXF group 330 soft-pointer role. The section spans printed pages 200–201. ODA does not define libdxfrw's `DRW_Field::kMaxItems == 100000` reader ceiling as a format maximum. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_field_list_count_security_tests.cpp` creates a valid one-field FIELDLIST and an over-limit FIELDLIST with exactly 100,001 fields. The generated body includes the B flag and padding; the handle stream includes the common parent handle and all 100,001 distinct soft-pointer field handles. An independent probe decodes each handle, verifies the exact count boundary and stream/footer lengths, and confirms 354,954 total source bytes remain at the count. Seven object-body bits remain after the count. The parser rejects above the 100,000-item ceiling before the remaining-body proof, handle-budget check, field-handle vector reservation, or handle traversal.

The same `DRW_FieldList` first parses the one-field control, rejects the 100,001-field control with invalidated input and cleared prior state, then parses the corrected one-field control on that same instance.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_field_list_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_(block_record_(owned_count|insert_count|preview_size|reactor_count)|group_handle_count|table_geometry_cell_count|spatial_filter_point_count|dictionary_item_count|field_list_count)$' --output-on-failure` — 9/9 passed in 20.27 seconds; FIELDLIST passed in 0.40 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- FIELDLIST control output: `AC1024 generated FIELDLIST count 100001 exceeds the reader guard 100000 with 354954 source bytes remaining at the count, 7 body tail bits and all 100001 soft-pointer handles present; reset/retry PASS`.

## Provenance and limits

The source baseline is `ae1963b602317ada9d891d75b48a040f6b5b1ea5`. The paired JSON receipt records baseline Git blobs, the generated test's absence at baseline, and tested worktree SHA-256 values. The worktree contained unrelated source edits; the FIELDLIST parser implementation and class declaration were unchanged from the baseline. This slice adds a generated direct-parser test, CTest registration, evidence receipts and plan queue records; it does not change parser code or reader limits.

This is a direct parser control for one AC1024 FIELDLIST count ceiling. It does not qualify FIELDLIST dispatch, native producer output, other versions, graph resolution, full-file page handling, callback/output publication, or other count/length profiles. Other DWG count/length owners and the separate page, truncation, graph-cycle and release gates remain open.
