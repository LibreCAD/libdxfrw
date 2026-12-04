# AC1024 HATCH polyline-vertex count security corpus

## Scope

This slice qualifies the 10,000-vertex reader ceiling for an AC1024 HATCH polyline boundary path in `DRW_Hatch::parseDwgBoundaryData`. The generated boundary-body control contains one complete path with 10,001 vertices, independently scans every point through the exact body end, proves bounded refusal without replacing the previously parsed triangle, resets the same parser object and accepts the corrected three-vertex body. The parser implementation and resource ceiling are unchanged.

The test calls the boundary-body helper directly. It does not qualify the full HATCH entity envelope, common entity handles, writer, reader dispatch, producer interoperability or target graph closure.

## Wire basis and generated controls

ODA v5.4.1 §20.4.75, printed pages 195–197, defines the HATCH BL polyline-path segment count followed by repeated 2RD points and optional BD bulges. This control sets the bulge-present bit to false, so each repeated point is exactly one X/Y 2RD pair, followed by a BL boundary-object-handle count. The parser rejects a vertex count above `DRW_Hatch::kMaxDxfItems` (10,000) before reserving the vertex vector. This is a local reader ceiling, not an ODA format maximum.

The positive AC1024 control contains one closed triangle path. The over-limit body contains one closed polyline path with 10,001 complete X/Y point pairs and a zero boundary-object-handle count. An independent scanner checks the count, every coordinate and exact end-of-body bit position. The generated body is 160,024 bytes.

After a valid parse, the same test object refuses the complete over-limit count while retaining its parsed triangle and loop count. The test resets that instance and confirms the corrected three-vertex body parses successfully.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed using the existing Debug AddressSanitizer configuration.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests -j4` — passed.
- Focused test: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_hatch_polyline_vertex_count$' --output-on-failure` — 1/1 passed in 0.38 seconds.
- Regression: HATCH path/vertex, IDBUFFER object-ID, GEODATA point/face, and SPLINE knot/fit/tail controls passed 8/8 in 3.34 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1024 HATCH complete polyline vertex count guard and retry: PASS vertices=10001 bodyBytes=160024`.

## Provenance and limits

The source baseline is `829acd18cb0a641eca1cf239af8146acae2a35a2`. The paired JSON receipt records parser and test-source Git blobs, test and CMake worktree hashes, the ODA document hash, vector dimensions and sanitizer results. The generated points are local test data. The boundary-body helper result does not qualify full-object framing, handles, dispatch, output or producer interoperability.
