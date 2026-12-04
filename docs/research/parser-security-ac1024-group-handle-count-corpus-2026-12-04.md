# AC1024 GROUP handle-count corpus

## Scope

This receipt qualifies the existing `DRW_Group::parseDwg` member-handle count guard for one generated AC1024 (`R2010`) GROUP object. The test exercises the count field and its full declared handle run, including invalid-input state reset and corrected retry on the same `DRW_Group` instance.

## Wire basis and generated controls

ODA v5.4.1 §20.4.72 defines GROUP's `Numhandles` as a BL and its group entries as hard-pointer handles. The printed specification pages are 191–192. ODA does not define libdxfrw's `DRW_Group::kMaxEntityHandles == 100000` reader ceiling as a format maximum. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_group_handle_count_security_tests.cpp` builds a zero-member positive control and an over-limit GROUP with exactly 100,001 declared members and a complete matching hard-pointer handle run. An independent probe parses the common prefix and GROUP text/flags, confirms the count boundary, then decodes the parent soft pointer, null XDictionary slot and all 100,001 member hard pointers. It confirms 338,622 source bytes remain at the count field, including the complete handle stream, and 54 object-data bytes follow the count. The parser rejects at the GROUP count ceiling before it seeks to or walks the member-handle stream or reserves the member vector.

The same `DRW_Group` first parses the zero-member control, rejects the oversized control with invalidated input and cleared prior state, then parses the corrected control on that same instance.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_group_handle_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_(block_record_(owned_count|insert_count|preview_size|reactor_count)|group_handle_count)$' --output-on-failure` — 5/5 passed in 18.62 seconds; GROUP count case passed in 0.41 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- GROUP control output: `AC1024 generated GROUP member count 100001 exceeds the reader guard 100000 with 338622 bytes and 54 object bytes available; complete handle run; reset/retry PASS`.

## Provenance and limits

The source baseline is `e9725dbcd4199c5b49c8936a5919b0d196794a70`. The paired JSON receipt records baseline Git blobs, the generated test's absence at baseline and tested worktree SHA-256 values. This slice adds a generated test mode, CTest registration, evidence receipts and plan queue records; it does not change parser code or reader limits.

This is a direct parser control for one AC1024 GROUP member-count reader ceiling. It does not establish a DWG format maximum, qualify other versions or count-bearing objects, demonstrate native producer output, or close page parsing, output publication, graph-cycle or release qualification. Those remain open under the successor count/length queue and separate security gates.
