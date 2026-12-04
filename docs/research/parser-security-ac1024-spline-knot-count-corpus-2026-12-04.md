# AC1024 SPLINE knot-count corpus

## Scope

This receipt qualifies the existing AC1024 (R2010) SPLINE scenario-1 knot-count ceiling through `DRW_Spline::parseDwgSplineBody`. It covers the exact first over-limit count, a complete degree-one body with every knot and control point, preservation of seeded parser vectors and cursor position on refusal, and corrected retry on the same parser instance. Full entity framing, dispatch and page parsing are outside this direct-body slice.

## Wire basis and generated controls

ODA v5.4.1 §20.4.40, printed page 142, defines the AC1024 scenario and degree as BL, three separate B flags, BD tolerances, BL knot/control counts, repeated BD knot values, and repeated 3BD control points (with D weights only when enabled). ODA does not define `kMaxSplineItems == 1000000` as a DWG format maximum. The local specification PDF SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

`tests/dwg_ac1024_spline_knot_count_security_tests.cpp` generates a valid four-knot/two-control-point body and a complete oversized body with 1,000,001 strictly increasing knots and the structurally matching 999,999 control points for degree 1. The independent probe reads every repeated item and checks the body end; the oversized vector is 9,000,020 bytes / 72,000,156 bits. The parser refuses at the exact BL knot count before vector publication. The same parser instance preserves the seeded vectors, retains the live input at the count field, and accepts the corrected body on retry.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Debug -DLIBDXFRW_ENABLE_ASAN=ON` — passed.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_ac1024_spline_knot_count_security_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_spline_knot_count$' --output-on-failure` — 1/1 passed in 1.78 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1024 SPLINE knot-count boundary and retry: PASS knotCount=1000001 controlCount=999999 bodyBytes=9000020 bodyBits=72000156`.

## Provenance and limits

The source baseline is `ca12acd3d7140c338782d81377577fc6b75533d8`. The paired JSON receipt records baseline Git blobs, tested worktree hashes, the source profile and acceptance evidence. Parser implementation and reader ceiling are unchanged. This test does not qualify full SPLINE entity framing/reset, dispatch, native producer output, page handling, other versions, or other count/length owners.
