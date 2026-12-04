# AC1024 SPLINE fit-point tail truncation corpus

## Scope

This receipt qualifies one exact AC1024 (R2010) SPLINE scenario-2 truncation boundary through `DRW_Spline::parseDwgSplineBody`: the final bit of the last fit point's Z-coordinate BD component is unavailable. It checks refusal at that field, preservation of the previously published fit-point list, and corrected same-instance retry. Full entity framing and reset behavior are outside this direct-body test.

## Wire basis and generated controls

ODA v5.4.1 §20.4.40, printed page 142, defines the scenario-2 fit tolerance, tangent vectors, BL fit-point count and repeated 3BD fit points. A 3BD point is three BD coordinate components. The complete generated three-point body is 32 bytes / 254 bits. The malformed control presents that buffer but bounds the parser at bit 253, one available bit short of the final Z BD selector; an independent probe records the exact Z-field start. The parser refuses with the live cursor at that field.

The same parser instance first accepts a two-point seed. The truncated three-point attempt leaves that old fit list published; the corrected complete body then replaces it with all three expected points. The low-level body helper may assign scalar fields read before failure, so this receipt makes no whole-entity reset claim.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Debug -DLIBDXFRW_ENABLE_ASAN=ON` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_ac1024_spline_knot_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_spline_fit_point_tail_truncation$' --output-on-failure` — 1/1 passed in 0.28 seconds.
- Regression: knot-count, fit-point-count and final fit-tail truncation controls passed together, 3/3 in 2.89 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1024 SPLINE final fit-point coordinate truncation and retry: PASS fitCount=3 bodyBytes=32 bodyBits=254 truncationBits=1`.

## Provenance and limits

The source baseline is `20441abfbc32e6ef874bec67acff1bd8f42d7448`. The paired JSON receipt records source/test Git blobs, worktree hashes, the ODA wire basis and test results. No parser implementation change is included. Native producer qualification, full-file page parsing, all other truncation points and other DWG versions remain open.
