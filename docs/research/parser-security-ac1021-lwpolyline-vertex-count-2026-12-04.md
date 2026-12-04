# AC1021 LWPOLYLINE vertex-count security receipt

## Qualified behavior

The generated AC1021 LWPOLYLINE control contains 1,000,000 encoded 2D vertices and parses successfully. The independently scanned vertex-count BL field was changed from 1,000,000 to 1,000,001 without changing its encoded width; the mutation changes one bit, remains inside the original field, and is refused by the configured parser count guard. Refusal invalidates the input and clears the prior handle, vertex count and vertex list. A corrected two-vertex object parses on the same parser instance under AddressSanitizer.

The one-million value is the local `kMaxLWPolylineVertices` reader bound, not a DWG format maximum. This entity contains coordinate records rather than an owned-handle list; the test qualifies count parsing, bounded rejection, state reset and retry.

## Source and format evidence

- `DRW_LWPolyline::parseDwg` reads the R2007+ vertex-count BL through `readTableBodyCount` with `kMaxLWPolylineVertices` and a minimum per-vertex bit bound at `src/drw_entities.cpp:18305-18307`. The source blob at tested `HEAD` is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`; the tested method span SHA-256 is `97f070106ed2400a9c412ac3a1dbb36285261bd7bb773cf3ff30c6818221d1e2` and is byte-identical to `HEAD` despite unrelated worktree edits elsewhere in that file.
- [ODA v5.4.1 §20.4.85](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) defines LWPOLYLINE's `numpoints` BL and repeated 2D coordinate fields. The in-tree AC1021 writer control exercises this declared field and the reader's local bound; it is not an independent producer witness.

## Control and mutation

- The in-tree AC1021 `dwgWriter21::encodeEntity` emits one million repeated zero-valued 2D vertices. Reusing one shared input vertex keeps test setup compact; the writer encodes the full coordinate record for each vertex.
- An independent scanner parses the common entity header, reads the DWG flags and locates the following count BL. The positive control fully parses and publishes 1,000,000 vertices.
- Re-encoding the count as 1,000,001 preserves the bit range and changes only one bit. The object retains all original coordinate bytes, so the mutation is refused at the count guard before vertex traversal.
- Direct output: `AC1021 LWPOLYLINE vertex count and retry: PASS positiveCount=1000000 mutatedCount=1000001 objectBytes=16500020 changedCountBits=1`.

## Validation

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed; the project configures its library in C++17 mode and the target declares a C++14 minimum.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1021_lwpolyline_vertex_count_tests -j2` — passed with AddressSanitizer and `-Werror`.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_lwpolyline_vertex_count_corpus$' --output-on-failure` — passed 1/1 under AddressSanitizer in 6.15 seconds.

This is a generated entity-parser control only. It does not qualify producer diversity, graph closure, native CAD, other versions, or other DWG count/length owners.
