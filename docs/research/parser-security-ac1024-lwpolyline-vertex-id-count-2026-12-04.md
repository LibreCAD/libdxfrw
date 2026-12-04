# AC1024 LWPOLYLINE vertex-ID count security receipt

## Qualified behavior

The generated AC1024 (R2010) LWPOLYLINE control contains 1,000,000 vertices and 1,000,000 vertex identifiers and parses successfully. The independently scanned R2010+ `vertexIdCount` BL was changed from 1,000,000 to 1,000,001 without changing encoded width; the mutation changes one bit and remains inside the count field. Parsing refuses at the `kMaxLWPolylineVertices` guard after bounded pointer-vector reservation and before individual vertex allocation or coordinate/identifier traversal. The parser clears prior state and accepts a corrected two-vertex, two-ID control on the same parser under AddressSanitizer.

The one-million ceiling is local reader policy, not a DWG format maximum. ODA notes that the ID count matches the vertex count in all examples observed so far; the test preserves equality in its positive control and deliberately breaks it only to exercise the local guard.

## Source and format evidence

- `DRW_LWPolyline::parseDwg` checks `vertexIdCount` for versions later than AC1021 at `src/drw_entities.cpp:18337-18343`, using `readTableBodyCount` and `kMaxLWPolylineVertices`. The parser method is byte-identical to `HEAD` (`src/drw_entities.cpp` blob `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`; method-span SHA-256 `97f070106ed2400a9c412ac3a1dbb36285261bd7bb773cf3ff30c6818221d1e2`).
- [ODA v5.4.1 §20.4.85](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) defines the R2010+ conditional `vertexIdCount` BL followed by repeated vertex-ID BL values. It says the count is the same as the vertex count in all examples observed so far; this is not an absolute format maximum.

## Control and mutation

- The in-tree AC1024 `dwgWriter24::encodeEntity` writes one million repeated zero-coordinate vertices with identifier 1. The test validates and extracts the emitted object frame with `DwgObjectFrame::readAt`, then independently scans the AC1024 common entity data, optional-field flag, vertex count and following `vertexIdCount` BL.
- The positive control parses and publishes all one million coordinates and identifiers. The over-limit mutation changes only one bit in the same-width ID-count field; the original coordinate and identifier payload remains present.
- Parsing refuses after reserving pointer capacity for the bounded vertex count, then clears prior entity handle and vertex state. A corrected two-ID AC1024 LWPOLYLINE parses on the same parser instance.
- Direct output: `AC1024 LWPOLYLINE vertexIdCount and retry: PASS positiveCount=1000000 mutatedCount=1000001 objectBytes=17750026 handleStreamBits=24 changedCountBits=1`.

## Validation

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed; the project library is configured in C++17 mode and the test target declares a C++14 minimum.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1024_lwpolyline_vertex_id_count_tests -j2` — passed with AddressSanitizer and `-Werror`.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_lwpolyline_vertex_id_count_corpus$' --output-on-failure` — passed 1/1 under AddressSanitizer in 7.55 seconds.

This generated AC1024 entity-frame control does not qualify independent producers, native CAD, graph closure, or other count/length owners.
