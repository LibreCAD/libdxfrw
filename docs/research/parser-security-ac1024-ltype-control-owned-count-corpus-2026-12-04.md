# AC1024 LTYPE_CONTROL owned-count corpus

## Scope

This receipt qualifies the AC1024 (`R2010`) `DRW_ObjControl::parseDwg` owned-count resource guard for the LTYPE_CONTROL table object. It isolates the one-million reader ceiling from file/page framing and other count-bearing object profiles.

## Wire basis and generated controls

ODA v5.4.1 §20.4.57 (printed page 170) defines the common LTYPE_CONTROL `Numentries` field as BL and describes the fixed BYBLOCK/BYLAYER references separately. The one-million ceiling is libdxfrw’s resource limit, not a format semantic. The local specification copy SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_ltype_multiversion_count_tests.cpp --security-owned-count` uses `dwgBufferW` to create an ordinary valid AC1024 LTYPE_CONTROL with one counted member, plus a minimal boundary-consistent object-data prefix carrying exactly `MaxOwnedObjectCount + 1` (1,000,001) as BL. The malformed vector needs no million-entry allocation or handle stream. Its matching object-data end and absent-string bit make the count decoder accept the field boundary; refusal leaves the input cursor immediately after that count, before member-handle traversal. The same `DRW_ObjControl` instance is seeded with the valid parsed state, then must clear that state on refusal and accept the corrected one-entry control on retry.

The existing multiversion CTest remains unchanged; a focused security CTest runs only this selected count path with labels `security;dwg;generated;count;limit;retry` and a 30-second timeout.

## Validation

- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_ltype_multiversion_count_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_ltype_control_owned_count$' --output-on-failure` — 1/1 passed in 0.35 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Registration: 30-second CTest timeout.

## Provenance and limits

The source baseline is `4cf8631acf065330c44ce9f69334e68422c0acce`. The paired JSON receipt records baseline Git blobs and tested worktree SHA-256 values for the parser, resource-limit header and test registration. The only changed files in this slice are the generated test source and `tests/CMakeLists.txt`; no parser behavior or limit changes are included.

This does not test full-file section/page arithmetic, reader-level callbacks or output destination preservation, other count/length guards, or native producer behavior. Those remain under `SEC.4.remaining-dwg-versioned-count-length-corpus`.
