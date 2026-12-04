# AC1024 SPLINE fit-point count corpus

## Scope

This receipt qualifies the existing AC1024 (R2010) SPLINE scenario-2 fit-point count guard through `DRW_Spline::parseDwgSplineBody`. It covers the exact first over-limit BL count, every fit point in the complete generated body, preservation of the seeded fit list and live input position on refusal, and corrected retry on the same parser instance. Full entity framing, dispatch and file pages remain outside this direct-body slice.

## Wire basis and generated controls

ODA v5.4.1 §20.4.40, printed page 142, defines scenario 2 with BL scenario/degree, BD fit tolerance, beginning and ending 3BD tangent vectors, a BL fit-point count, and repeated 3BD fit points. ODA does not define `kMaxSplineItems == 1000000` as a DWG format maximum. The local specification PDF SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_ac1024_spline_knot_count_security_tests.cpp` generates a valid degree-one fit-only body with two points and an over-limit body with exactly 1,000,001 finite monotonically increasing fit points. An independent probe checks the count field, both tangents, every 3BD point and exact body end; the complete over-limit body is 8,750,010 bytes / 70,000,074 bits. The direct parser refuses at the count before reserving or traversing points. The same parser instance retains its two-point fit list and count cursor on refusal, then accepts the corrected control.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Debug -DLIBDXFRW_ENABLE_ASAN=ON` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_ac1024_spline_knot_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_spline_fit_point_count$' --output-on-failure` — 1/1 passed in 1.39 seconds.
- Regression: both SPLINE count controls passed together, 2/2 in 2.85 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1024 SPLINE fit-count boundary and retry: PASS fitCount=1000001 bodyBytes=8750010 bodyBits=70000074`.

## Provenance and limits

The source baseline is `3ce0a84f8df299302c8944fd376b87ea3f0876d7`. The paired JSON receipt records source/test Git blobs, tested worktree hashes and the exact acceptance result. Parser implementation and count ceiling are unchanged. This test does not qualify full SPLINE entity framing/reset, dispatch, native producer output, page handling, other versions, or other count/length profiles.
