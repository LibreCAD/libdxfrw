# AC1024 HATCH boundary-path count security corpus

## Scope

This slice qualifies the 10,000-path reader ceiling in `DRW_Hatch::parseDwgBoundaryData` for AC1024. The generated control exercises the boundary-body parser directly: it scans a valid one-path triangle, then scans a complete 10,001-path body, proves bounded refusal without replacing the prior parsed loop, resets the same parser object and accepts the corrected one-path body. The HATCH parser implementation and resource ceiling are unchanged.

The test covers the repeated boundary-body range, not the full HATCH entity envelope, entity handles, writer or reader dispatch. It does not claim producer interoperability or HATCH graph closure.

## Wire basis and generated controls

ODA v5.4.1 §20.4.75, printed pages 195–197, defines the HATCH BL boundary-path count and repeated path records. For each closed polyline path, the record contains a BL path flag, bulge and closed bits, a BL vertex count, repeated 2RD points and a BL boundary-object-handle count. The parser rejects the path count above `DRW_Hatch::kMaxDxfItems` (10,000) before reserving the loop vector. This is a local resource ceiling, not an ODA format maximum.

The positive AC1024 control contains one closed triangle. The over-limit boundary body contains 10,001 complete closed triangle path records, each with three points and zero source boundary handles. An independent scanner checks the count, every record field and point, and exact end-of-body alignment. The generated body is 510,056 bytes.

After a valid parse, the same test object refuses the complete over-limit count while retaining its parsed triangle and loop count. The test resets that instance and confirms the corrected one-path body parses successfully.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed using the existing Debug AddressSanitizer configuration.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests -j4` — passed.
- Focused test: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_hatch_path_count$' --output-on-failure` — 1/1 passed in 0.43 seconds.
- Regression: HATCH path, IDBUFFER object-ID, GEODATA point/face, and SPLINE knot/fit/tail controls passed 7/7 in 3.37 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1024 HATCH complete boundary-path count guard and retry: PASS paths=10001 bodyBytes=510056`.

## Provenance and limits

The source baseline is `7350d35b5ae82f93b1c6f3982f45ecf04b30182b`. The paired JSON receipt records source Git blobs, test and CMake worktree hashes, the ODA document hash, vector dimensions and sanitizer results. The generated points are local test data. This body-helper test does not qualify full-object framing, entity handles, producer interoperability, dispatch or page parsing.
