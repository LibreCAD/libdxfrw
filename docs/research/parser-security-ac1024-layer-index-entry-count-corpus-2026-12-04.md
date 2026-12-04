# AC1024 LAYER_INDEX entry-count corpus

## Scope

This receipt qualifies the existing `DRW_LayerIndex::parseDwg` entry-count ceiling for one generated AC1024 (R2010) direct-parser profile. It covers the exact first over-limit count, every counted body record, name, and hard-pointer entry handle, bounded detached string framing, parser-state reset, and corrected retry on the same LAYER_INDEX instance. Object dispatch, full-file page parsing, and producer qualification remain outside this slice.

## Wire basis and generated controls

ODA v5.4.1 §20.4.83, printed page 209, defines two timestamp BL values, a BL entry count, repeated BL index plus TV layer name records, and the following common and per-entry handle references. The repository encoder emits each entry reference as a hard pointer. ODA does not define `DRW_LayerIndex::kMaxEntries == 100000` as a DWG format maximum. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_ac1024_layer_index_count_security_tests.cpp` generates complete AC1024 controls. The positive control contains one indexed layer name and hard-pointer entry handle. The overflow frame declares exactly 100,001 entries and includes every BL index, distinct TV name, bounded R2007+ string stream, a soft-pointer parent, and all 100,001 hard-pointer entry handles. An independent probe checks the count word, every index and name, string boundaries, every reference role and target, and the complete frame end. The source is 3,327,071 bytes, including 424,239 object bytes after the count, 2,502,808 bounded string-data bytes, and 3,200,056 handle-stream bits.

The parser checks the count against the 100,000 reader ceiling before vector reservation and record or handle traversal; the full repeated tail also satisfies the parser's minimum object-record budget. The same parser instance accepts the one-entry control, refuses and clears state for the overflow frame, and accepts the corrected control again.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Debug -DLIBDXFRW_ENABLE_ASAN=ON` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_ac1024_layer_index_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_layer_index_entry_count$' --output-on-failure` — 1/1 passed in 1.57 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1024 generated LAYER_INDEX count 100001 is refused at the 100000 reader ceiling; 3327071 source bytes contain 424239 object bytes after the count, 2502808 bounded string-data bytes and 3200056 handle bits; all indexed records, names and hard-pointer references are present; state reset and corrected same-object retry PASS`.

## Provenance and limits

The source baseline is `73939e3f7c443680366c8ae90ba7a4ad1afac3fa`. The paired JSON receipt records baseline Git blobs, the new test's absence at baseline, and tested-worktree hashes. Parser implementation and the reader ceiling are unchanged; this slice adds a generated direct-parser test, CTest registration, receipts, and plan records. The test does not qualify LAYER_INDEX dispatch, native producer output, graph closure, callbacks, page handling, other versions, or other count/length owners.
