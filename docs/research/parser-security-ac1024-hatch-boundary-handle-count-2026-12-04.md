# AC1024 HATCH boundary-object-handle count security corpus

## Scope

This slice qualifies the 10,000-reference reader ceiling for an AC1024 HATCH boundary path in `DRW_Hatch::parseDwgBoundaryData`. It generates a complete boundary-body record with a count of 10,001 and the corresponding complete soft-pointer handle run in the separate handle stream. Independent scanners verify the body count, path, triangle points, per-path count, all 10,001 handle roles/references and exact stream ends. The body parser refuses the over-limit count while preserving a previously parsed triangle; the same parser object then accepts the corrected body after reset. Parser implementation and resource limits are unchanged.

The test calls the boundary-body helper directly and scans the accompanying handle stream independently. It does not qualify the full HATCH entity envelope, common entity handles, writer, reader dispatch, producer interoperability or target graph closure.

## Wire basis and generated controls

ODA v5.4.1 §20.4.75, printed pages 195–198, defines the BL count of boundary object handles for each path, then the aggregate handle stream as repeated H type 330 boundary handles with the soft-pointer role. The body parser rejects each per-path count above `DRW_Hatch::kMaxDxfItems` (10,000) before retaining it. The repeated soft-pointer run has 10,001 entries, so the over-limit control retains the full source range associated with the declared count. The limit is a local reader ceiling, not an ODA format maximum.

The positive AC1024 body contains one closed triangle path with zero boundary handles. The malformed boundary body contains the same complete path with a BL boundary-handle count of 10,001; its body is 57 bytes. The separate handle stream contains all 10,001 soft-pointer handles and is 40,004 bytes. An independent scanner verifies each encoded handle role and reference through the exact stream end.

After parsing the positive body, the same test object refuses the complete over-limit body while retaining its triangle and loop count. It resets that instance and confirms the corrected zero-handle control parses successfully.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed using the existing Debug AddressSanitizer configuration.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_hatch_path_count_security_tests -j4` — passed.
- Focused test: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_hatch_boundary_handle_count$' --output-on-failure` — 1/1 passed in 0.37 seconds.
- Regression: HATCH path/vertex/boundary-handle, IDBUFFER object-ID, GEODATA point/face, and SPLINE knot/fit/tail controls passed 9/9 in 3.38 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1024 HATCH complete boundary-handle count guard and retry: PASS refs=10001 bodyBytes=57 handleBytes=40004`.

## Provenance and limits

The source baseline is `309caf64eafc45d9cd945583438f7abf48d20520`. The paired JSON receipt records parser and test-source Git blobs, test and CMake worktree hashes, the ODA document hash, vector dimensions and sanitizer results. The generated references are local test data. The body-helper and separate handle-stream controls do not qualify full-object framing, handle resolution against an actual owner, dispatch or producer interoperability.
