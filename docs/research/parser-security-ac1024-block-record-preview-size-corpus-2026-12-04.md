# AC1024 BLOCK_RECORD preview-size corpus

## Scope

This receipt qualifies the AC1024 (`R2010`) `DRW_Block_Record::parseDwg` preview-byte length guard. It exercises the preview-size field separately from the owned-object count and INSERT-chain count, and does not change parser code or the configured guard.

## Wire basis and generated controls

ODA v5.4.1 §20.4.52 (printed pages 164–165) specifies a `Size of preview data` BL followed by that many preview bytes. It does not define libdxfrw's `0xA00000` reader guard as a DWG semantic maximum. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_block_record_count_security_tests.cpp --security-preview-size` generates a valid AC1024 BLOCK_RECORD with an empty preview and a malformed body whose preview size is exactly `0xA00000 + 1` (10,485,761 bytes). The generated body supplies 10,485,888 preview payload bytes. An independent prefix probe decodes the common record prefix, detached name, base point, XREF path, INSERT-chain terminator, description, and preview size. It confirms 10,485,950 bytes remain and 10,485,890 bytes are available in the object body after the field, so the parser reaches the reader ceiling with enough data to satisfy the claimed length. The reader refuses before allocating the preview vector.

The same `DRW_Block_Record` first parses the empty-preview control, rejects the oversized preview with invalidated input and cleared prior record state, and then parses the corrected control on that same instance.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_block_record_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R 'libdxfrw_security_ac1024_block_record_(owned_count|insert_count|preview_size)$' --output-on-failure` — 3/3 passed in 17.95 seconds; the preview-size case passed in 0.23 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Preview control output: `AC1024 generated BLOCK_RECORD preview size 10485761 exceeds the reader guard 10485760 with 10485950 bytes and 10485890 body bytes available; reset/retry PASS`.

## Provenance and limits

The source baseline is `5c24c5d341ee1f4e13b062dd4179b1de5a025ab5`. The paired JSON receipt records baseline Git blobs and tested worktree SHA-256 values. The test source, its CTest registration, receipts, and security-plan records are the slice deliverables; no parser or safety-limit code changes are included.

This is a generated direct-object parser control for one AC1024 BLOCK_RECORD reader length guard. It does not establish a format maximum, native producer behavior, full-file section/page safety, callback/output publication, or other DWG count/length profiles. Those remain open under the successor count/length queue and the separate page/output gates.
