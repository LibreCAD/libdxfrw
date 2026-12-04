# AC1021 VERTEX truncation and retry corpus

## Scope

This receipt qualifies one direct AC1021 2D `DRW_Vertex::parseDwg` body boundary exercised by the focused CTest `libdxfrw_security_ac1021_vertex_truncation_corpus`.

## Generated control

The test uses `dwgWriter21` to encode a 2D VERTEX at runtime and extracts its body from the generated object frame. The full body parses and yields a 45-degree tangent direction. Removing the final byte makes `parseDwg` fail and resets the tangent direction to zero. After resetting the subtype, the same `VertexProbe` instance accepts the corrected body and restores the 45-degree value. No external or proprietary DWG fixture is read.

The existing broad `libdxfrw_dwg_vertex_tangent_units` test fails later with return code 5 at a separate VERTEX 3D encoding assertion. Its direct parser truncation block completes before that return. A focused command-line path now exits after that exact control, and the separate CTest registers only this selected boundary with `security`, `generated`, `truncation`, and `retry` labels.

## Validation

- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_vertex_tangent_units_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_vertex_truncation_corpus$' --output-on-failure` — 1/1 passed in 0.43 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Registration: CTest timeout 30 seconds.

## Provenance and limits

The baseline is commit `189dd8b4639ce5d543c161882721d3fcf1b46148`. At that baseline the test source blob is `afa475e89235303e85174693552687f82214a555`, and the parser source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. The scoped source change adds a focused test selector and CTest registration; parser implementation is unchanged. `src/drw_entities.cpp` has unrelated pending local edits (tested SHA-256 `38fc46efc6134334886cd56c48b4921c3f6eff717ee87d1147fdb17324396e45`); `DRW_Vertex::parseDwg` has no diff from the baseline.

This result does not establish full-file AC1021 reading, callback behavior, output preservation, or other VERTEX profiles. The broader existing CTest failure remains visible and is outside the selected body-parser outcome. Other DXF/DWG truncation profiles remain open in `SEC.4.residual-dxf-dwg-truncation-corpus`.
