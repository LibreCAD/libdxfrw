# AC1021 SOLID/TRACE truncation and retry corpus

## Scope

This receipt qualifies one narrow parser boundary: the generated AC1021 SOLID and TRACE entity bodies exercised by `DwgBlockRecordXrefWireTestAccess::run()` in `tests/dwg_solid_trace_elevation_tests.cpp`. It does not claim coverage for other entities, DWG objects, file/page framing, or DXF readers.

## Generated controls

The test builds eight runtime-generated controls with `dwgWriter21`: SOLID and TRACE, each with standard or tilted extrusion and zero or nonzero thickness. It extracts each body from the locally generated writer frame after checking the frame CRC. The full body parses successfully. Removing its last byte makes `parseDwg` return false; the corrected body then parses successfully on the same parser object. No external or proprietary DWG sample is used.

The test is registered as `libdxfrw_dwg_solid_trace_elevation` with `security`, `generated`, `truncation`, and `retry` labels. The CMake change adds labels only; the parser implementation is unchanged.

## Validation

- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_solid_trace_elevation_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_dwg_solid_trace_elevation$' --output-on-failure` — 1/1 passed in 0.66 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Registration: CTest timeout 30 seconds.

## Provenance and limits

The baseline is commit `867b01f5e3d635c998f930caebeab18d6dcd65f3`. At that baseline, the test source blob is `70ff9ebfb7548c18d2d5186e832db6421dc3dcba` and the parser source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. The test source was unchanged in the tested worktree. `src/drw_entities.cpp` has unrelated pending local edits (tested SHA-256 `38fc46efc6134334886cd56c48b4921c3f6eff717ee87d1147fdb17324396e45`); inspection confirmed the SOLID/TRACE `parseDwg` implementations and shared reads used by this check have no diff from the baseline. The only scoped code change is the CTest label update.

This direct body test does not assert diagnostics, callbacks, output-file preservation, or file-level publication behavior. Other DWG types and DXF truncation profiles remain open under `SEC.4.remaining-truncation-retry-corpus`.
