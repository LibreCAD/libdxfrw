# AC1024 BLOCK_RECORD owned-count corpus

## Scope

This receipt qualifies the AC1024 (`R2010`) `DRW_Block_Record::parseDwg` owned-object count guard. It isolates the generated BLOCK_RECORD profile from file/page framing and other DWG count owners.

## Wire basis and generated controls

ODA v5.4.1 §20.4.52 (printed pages 164–165) defines `Owned Object Count` as BL and says it counts objects owned by the BLOCK_HEADER. ODA does not specify a numeric maximum. The `0xF00000` refusal tested here is libdxfrw’s current reader guard, not a DWG semantic limit. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_block_record_count_security_tests.cpp --security-owned-count` generates a valid AC1024 BLOCK_RECORD body with zero owned entities and a malformed body whose BL count equals the parser guard (`0xF00000`, 15,728,640). The malformed vector includes enough generated padding that 15,728,832 bytes remain after the count field; the independent prefix probe confirms the common header, detached name stream, flag sequence, exact count and remaining-byte precondition. This isolates the count ceiling from the enclosing-body length check without reserving the declared entity vector.

The same `DRW_Block_Record` instance first parses the valid control, then must reject the over-limit body, invalidate its input and clear the previously published record state. It must then parse the corrected body on that same instance.

The focused CTest is labeled `security;dwg;generated;count;limit;retry` and has a 30-second timeout.

## Validation

- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_block_record_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_block_record_owned_count$' --output-on-failure` — 1/1 passed in 0.64 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Runtime evidence: `AC1024 generated BLOCK_RECORD owned count 15728640 reaches the count guard with 15728832 bytes remaining; reset/retry PASS`.

## Provenance and limits

The source baseline is `7a6cd09c1591f6862851e2499a27d56fa88eecad`. The paired JSON receipt records baseline Git blobs and tested worktree SHA-256 values for the parser, model declarations and CTest registration. The only changed files in this slice are the generated test source and `tests/CMakeLists.txt`; no parser behavior or guard value changes are included.

This is a direct object-parser control for one AC1024 BLOCK_RECORD reader guard. It does not establish a format maximum, native producer behavior, full-file section/page arithmetic, callbacks, output publication, or other count/length profiles. Those remain open under `SEC.4.remaining-dwg-versioned-count-length-after-block-record` and the separate page/output gates.
