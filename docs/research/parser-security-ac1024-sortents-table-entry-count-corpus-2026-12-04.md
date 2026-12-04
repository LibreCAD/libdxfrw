# AC1024 SORTENTSTABLE entry-count corpus

## Scope

This receipt qualifies the existing `DRW_SortEntsTable::parseDwg` entry-count ceiling for one generated AC1024 (`R2010`) SORTENTSTABLE body. The direct parser test exercises the count, complete main-bitstream sort handles, owner and soft-pointer entity-handle stream, input-state reset, and corrected retry on the same table instance. Object-type dispatch is outside this test.

## Wire basis and generated controls

ODA v5.4.1 §20.4.93 defines Numentries as BL, each sort handle as a CODE 0 H in the main bitstream, and the handle stream's owner and entity references as soft pointers. The section spans printed pages 221–222. ODA does not define libdxfrw's `DRW_SortEntsTable::kMaxEntries == 100000` reader ceiling as a format maximum. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_sort_ents_table_count_security_tests.cpp` creates a valid one-entry SORTENTSTABLE and an over-limit table with exactly 100,001 entries. The generated main-bitstream body contains all 100,001 CODE 0 sort handles. The handle stream contains the common parent, the required owner and all 100,001 soft-pointer entity handles. An independent probe decodes every sort handle and entity handle, verifies the complete object/string/handle frame, and confirms 754,961 total source bytes remain at the count. The parser rejects above the 100,000-entry ceiling before the body budget proof, sort-handle vector reservation, or handle traversal.

The same `DRW_SortEntsTable` first parses the one-entry control, rejects the 100,001-entry control with invalidated input and cleared prior state, then parses the corrected one-entry control on that same instance.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_sort_ents_table_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_(block_record_(owned_count|insert_count|preview_size|reactor_count)|group_handle_count|table_geometry_cell_count|spatial_filter_point_count|dictionary_item_count|field_list_count|sort_ents_table_count)$' --output-on-failure` — 10/10 passed in 20.24 seconds; SORTENTSTABLE passed in 0.24 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- SORTENTSTABLE control output: `AC1024 generated SORTENTSTABLE count 100001 exceeds the reader guard 100000 with 754961 source bytes remaining at the count and all sort handles, owner reference and soft-pointer entity handles present; reset/retry PASS`.

## Provenance and limits

The source baseline is `05fe25281e40ba132bbcbf66ee044e06ed453f64`. The paired JSON receipt records baseline Git blobs, the generated test's absence at baseline and tested worktree SHA-256 values. The worktree contained unrelated source edits; the SORTENTSTABLE parser implementation and class declaration were unchanged from the baseline. This slice adds a generated direct-parser test, CTest registration, evidence receipts and plan queue records; it does not change parser code or reader limits.

This is a direct parser control for one AC1024 SORTENTSTABLE entry-count ceiling. It does not qualify object dispatch, native producer output, other versions, sort semantics, graph closure, full-file page handling, callback/output publication or other count/length profiles. Other DWG count/length owners and separate page, truncation, graph-cycle and release gates remain open.
