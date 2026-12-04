# ASCII/Binary DXF whole-source truncation corpus

## Scope

This receipt qualifies generated ASCII and Binary DXF inputs through the public in-memory `dxfRW::readBuffer` facade. It checks whole-source completion authority and corrected retry on the same facade and callback sink.

## Generated controls

`tests/dxf_whole_source_tests.cpp` authors a clean ASCII source in `sourceText()` and uses the repository writer to generate its Binary DXF counterpart. For both encodings, the existing `libdxfrw_whole_source_capture` test passes the complete buffer, removes its final four bytes and requires `readBuffer` to reject the truncated source without granting `Bare::hasAuthority()`. It then retries the original source through the same `dxfRW` instance and sink and requires success with authority restored. No external fixture is used.

The focused test is now labeled `security;dxf;fast;generated;ascii;binary;truncation;retry;transaction` and has a 30-second timeout. The only implementation change in this slice is test registration metadata; parser and vector code are unchanged.

## Validation

- Build: `cmake --build build-asan-custom --target libdxfrw_whole_source_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_whole_source_capture$' --output-on-failure` — 1/1 passed in 0.38 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Registration: CTest timeout 30 seconds.

## Provenance and limits

The source baseline is `a57f97b053929841a41eeea0984ab5d7465d7dfa`. Baseline Git blobs and tested worktree SHA-256 digests are recorded in the paired JSON receipt. Only `tests/CMakeLists.txt` changed for this slice.

The test withholds whole-source authority on truncation; it does not assert a particular diagnostic, rollback of callbacks already delivered, destination preservation, file-level output, or DWG behavior. Remaining DXF record and DWG truncation profiles stay open in `SEC.4.other-dxf-dwg-truncation-corpus`.
