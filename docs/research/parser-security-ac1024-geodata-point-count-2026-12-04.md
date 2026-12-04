# AC1024 GEODATA point-count security corpus

## Scope

This slice qualifies the 50,000-item reader ceiling for the AC1024 GEODATA mesh-point count. It generates a complete R2010 object frame with 50,001 source/destination point pairs, verifies the repeated point run and remaining body independently, proves refusal/reset, and accepts a corrected three-point frame on the same parser object. The reader implementation and limit are unchanged.

## Wire basis and generated controls

ODA v5.4.1 §20.4.78, printed pages 201–203, defines the GEODATA mesh point count as BL and each point as a source 2RD followed by a destination 2RD. The parser in `src/drw_objects.cpp` rejects counts above `DRW_GeoData::kMaxMeshItems` (50,000) and checks the bounded body has at least 256 bits per declared point before reserving or traversing the vector. This constant is a local reader resource ceiling, not an ODA format maximum.

The generated over-limit body contains 50,001 finite source/destination pairs, zero mesh faces, and the full AC1024 CIVIL tail, bounded R2007+ string stream, and owner/host-block handle stream. The point and CIVIL body through byte alignment is 1,600,135 bytes; the complete object frame is 1,600,145 bytes. An independent low-level scan verifies the count, all four raw-double coordinates for every point, the zero face count, and the CIVIL tail through the recorded body end.

The positive control uses the same AC1024 object version, common fields, three mesh points, one triangle, string framing, CIVIL tail and handle roles. It parses with the expected object and host-block handles. The same parser instance then refuses the complete 50,001-point frame and resets its published GEODATA state; a corrected three-point frame parses successfully afterward.

## Validation

- Configure: `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed using the existing Debug ASan configuration.
- Build: `cmake --build build-asan-custom --target libdxfrw_dwg_ac1024_geodata_face_count_security_tests -j4` — passed.
- Focused test: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_geodata_point_count$' --output-on-failure` — 1/1 passed in 0.19 seconds.
- Regression: the GEODATA point and face count controls plus AC1024 SPLINE knot count, fit-point count and final fit-point truncation passed 5/5 in 3.46 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Control output: `AC1024 GEODATA complete point-count guard and retry: PASS points=50001 bodyBytes=1600135 objectBytes=1600145`.

## Provenance and limits

The source baseline is `7c5f9684ecf49d94ee5214254b2b3a0ca418b9a6`. The paired JSON receipt records baseline Git blobs, tested worktree hashes, generated vector dimensions, toolchain and sanitizer result. The vector is generated locally. This direct typed-object parser test does not qualify native-producer interoperability, DWG type dispatch, full-file page parsing, handle-graph closure or other GEODATA versions.
