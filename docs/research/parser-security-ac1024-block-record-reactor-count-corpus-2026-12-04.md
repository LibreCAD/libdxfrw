# AC1024 BLOCK_RECORD reactor-count corpus

## Scope

This receipt qualifies the common AC1024 (`R2010`) `DRW_TableEntry::parseDwgImpl` reactor-count ceiling through a generated BLOCK_RECORD. It tests the declared count and its complete following reactor-handle run separately from the BLOCK_RECORD-owned entity and INSERT counts.

## Wire basis and generated controls

ODA v5.4.1 §20.4.52 lists the common `Numreactors` field as the number of persistent reactors and the following common handle sequence as including reactor soft pointers. The current `DRW_TableEntry::parseDwgImpl` reads the field through its BL path and applies `dwgSafety::MaxReactorCount == 1,000,000`. ODA does not specify this local resource ceiling as a DWG semantic maximum. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_block_record_count_security_tests.cpp --security-reactor-count` creates a valid zero-reactor BLOCK_RECORD and a generated count of exactly 1,000,001. The malformed control includes the complete matching run of 1,000,001 soft-pointer handles, followed by the XDictionary and four BLOCK_RECORD handle references. An independent prefix/handle-stream probe verifies the object type, record handle, EED terminator, exact count, field boundary and every reactor handle. At the count field 3,000,068 bytes remain in the entire source; the independent scan confirms the corresponding handle run is present. The reader rejects at the count ceiling before it walks or reserves the reactor list.

The same `DRW_Block_Record` first parses the zero-reactor control, rejects the over-limit count with invalidated input and cleared prior state, and then parses the corrected control on that same instance.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_block_record_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R 'libdxfrw_security_ac1024_block_record_(owned_count|insert_count|preview_size|reactor_count)$' --output-on-failure` — 4/4 passed in 18.23 seconds; the reactor-count case passed in 0.63 seconds in the suite.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Reactor-count control output: `AC1024 generated BLOCK_RECORD reactor count 1000001 exceeds the reader guard 1000000 with 3000068 bytes and 59 object bytes available; reset/retry PASS`.

## Provenance and limits

The source baseline is `9cff96057ae6daba9e3fa66f2888351b9997a08c`. The paired JSON receipt records baseline Git blobs and tested worktree SHA-256 values. Only the generated test source, CTest registration, receipts and security-plan records change; no parser or safety-limit code changes are included.

This is a direct parser control for one AC1024 common reactor-count reader ceiling. It does not establish the count field's behavior for every version/object, a format maximum, native producer output, full-file page safety, callback/output publication or other count/length profiles. Those remain open under the successor count/length queue and separate page/output gates.
