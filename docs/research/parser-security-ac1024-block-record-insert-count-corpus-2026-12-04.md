# AC1024 BLOCK_RECORD INSERT-count corpus

## Scope

This receipt qualifies the separate AC1024 (`R2010`) `DRW_Block_Record::parseDwg` INSERT-chain count guard. It exercises the repeated RC marker stream independently of the BLOCK_RECORD owned-entity count and the rest of the DWG page/file pipeline.

## Wire basis and generated controls

ODA v5.4.1 §20.4.52 (printed pages 164–165) defines the R2000+ Insert Count as a sequence of zero or more nonzero RC values followed by a terminating zero; the number of markers determines the number of following INSERT handles. ODA does not specify a numeric maximum. The `0xF00000` refusal tested here is libdxfrw’s current reader guard, not a DWG semantic limit. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_block_record_count_security_tests.cpp --security-insert-count` generates a valid AC1024 BLOCK_RECORD with an empty marker stream and a malformed body containing exactly `0xF00000 + 1` nonzero RC markers followed by the required zero terminator. Its independent prefix probe confirms the common header, detached name and XREF-path strings, resolved/flag/count prefix, base point, marker start and all nonzero markers. At the marker start, 15,728,704 bytes remain, enough to reach the next-marker count guard while staying within the object body. The parser refuses on the first marker beyond 15,728,640, before reserving the INSERT handle vector.

The same `DRW_Block_Record` instance first parses the empty-chain control, then must reject the over-limit chain, invalidate its input and clear the prior record state. It must then parse the corrected body on that same instance. The focused CTest has a 60-second timeout to accommodate the full generated marker walk under AddressSanitizer.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_block_record_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_block_record_insert_count$' --output-on-failure` — 1/1 passed in 17.38 seconds.
- Regression: the adjacent `libdxfrw_security_ac1024_block_record_owned_count` CTest also passed 1/1 in 0.33 seconds after extending the shared generator.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Runtime evidence: `AC1024 generated BLOCK_RECORD INSERT chain exceeds 15728640 after 15728704 bytes remain; reset/retry PASS`.

## Provenance and limits

The source baseline is `f582873038bc25a69e66c6607203d0c363862107`. The paired JSON receipt records baseline Git blobs and tested worktree SHA-256 values for the parser, model declarations and CTest registration. The only changed files in this slice are the generated test source and `tests/CMakeLists.txt`; no parser behavior or guard value changes are included.

This is a direct object-parser control for one AC1024 BLOCK_RECORD marker-count guard. It does not establish a format maximum, native producer behavior, full-file section/page arithmetic, callbacks, output publication, or other count/length profiles. Those remain open under `SEC.4.remaining-dwg-versioned-count-length-after-block-record-insert` and the separate page/output gates.
