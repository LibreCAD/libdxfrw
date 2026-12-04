# AC1024 DICTIONARY item-count corpus

## Scope

This receipt qualifies the existing `DRW_Dictionary::parseDwgImpl` item-count ceiling for one generated AC1024 (`R2010`) fixed-type DICTIONARY (42) body. The direct parser test exercises the count plus its complete string and soft-owner handle streams, invalid-input state reset, and corrected retry on the same dictionary instance. Object dispatch is outside this test.

## Wire basis and generated controls

ODA v5.4.1 §20.4.44 describes DICTIONARY as a list of entry-name/object-handle pairs. It defines the item count as `L`, places the `TV` names in the object data stream, and identifies dictionary item references as soft-owner handles in the handle stream. The section/example spans printed pages 152–153. ODA does not define libdxfrw's `kMaxEntries == 100000` reader ceiling as a format maximum. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_dictionary_item_count_security_tests.cpp` creates a valid one-entry dictionary and an over-limit dictionary with exactly 100,001 entries. The generated source contains every distinct TV name (`ENTRY_0` through `ENTRY_100000`), the complete R2007+ string-stream footer including its extended size word, the common parent handle, and all 100,001 soft-owner item handles. An independent probe decodes every name and handle, verifies the exact count field boundary and string/handle frame lengths, and confirms 2,845,476 source bytes remain at the count. The parser refuses at the 100,000-item ceiling before the remaining body fields, name decoding, or entry-vector reservation.

The same `DRW_Dictionary` first parses the one-entry control, rejects the 100,001-entry control with invalidated input and cleared prior state, then parses the corrected one-entry control on that same instance.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_dictionary_item_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_(block_record_(owned_count|insert_count|preview_size|reactor_count)|group_handle_count|table_geometry_cell_count|spatial_filter_point_count|dictionary_item_count)$' --output-on-failure` — 8/8 passed in 19.87 seconds; DICTIONARY passed in 1.45 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- DICTIONARY control output: `AC1024 generated DICTIONARY item count 100001 exceeds the reader guard 100000 with 2845476 bytes and 1 object bytes available; complete name and handle runs; reset/retry PASS`.

## Provenance and limits

The source baseline is `1dfda618ec57eed150d59b49594d6cfa300c2766`. The paired JSON receipt records baseline Git blobs, the generated test's absence at baseline and tested worktree SHA-256 values. This slice adds a generated direct-parser test, CTest registration, evidence receipts and plan queue records; it does not change parser code or reader limits.

This is a direct parser control for one AC1024 DICTIONARY item-count reader ceiling. It does not establish a DWG format maximum or qualify DICTIONARY dispatch, native producer output, other versions, other count-bearing objects, full-file page handling, callback/output publication or destination preservation. Other DWG count/length owners and the separate page, truncation, graph and release gates remain open.
