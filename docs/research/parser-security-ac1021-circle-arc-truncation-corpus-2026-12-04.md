# AC1021 CIRCLE/ARC truncation corpus

## Scope

This receipt qualifies direct AC1021 CIRCLE and ARC entity-body truncation refusal, parser-state reset and corrected same-parser retry. It is separate from the other DWG entity and DXF-record profiles in the residual queue.

## Generated controls

The isolated `--security-truncation` path initializes the repository `dwgWriter21`, encodes a CIRCLE and an ARC at runtime, and extracts each complete object body from its writer frame. The complete bodies parse with their expected centers/radii and, for ARC, start/end angles. The test removes the final byte: both entity parsers reject the truncated body, invalidate the input cursor and clear previous geometry state. The same parser objects then accept the corrected bodies and restore their expected values. It tests suffix lengths from one byte upward and reports the first failing length; both profiles reject at exactly one byte removed. No external DWG fixture is used.

The new focused CTest is labeled `security;dwg;generated;truncation;retry` with a 30-second timeout. The existing positive-radius control and its registration remain intact.

## Validation

- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_circle_arc_positive_radius_reader_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_circle_arc_truncation$' --output-on-failure` — 1/1 passed in 0.40 seconds.
- Direct control: `AC1021 generated CIRCLE removed=1 bytes; ARC removed=1 bytes; refusal/reset/same-parser retry PASS`.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.

## Provenance and limits

The source baseline is `286286bb6abd7b37429be022d243a6b33f8a7df7`. The paired JSON receipt records baseline Git blobs and tested worktree SHA-256 values for both selected parser/writer sources and test registration. Only the generated test source and `tests/CMakeLists.txt` change.

This does not test whole-file section/page parsing, callbacks, destination/output preservation, external producer behavior, native interoperability, or other versions/types. The remaining DXF/DWG truncation work stays open in `SEC.4.residual-dxf-dwg-truncation-after-circle-arc`.
