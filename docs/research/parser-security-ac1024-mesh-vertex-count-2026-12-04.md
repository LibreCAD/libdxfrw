# AC1024 MESH vertex-count security receipt

## Qualified behavior

An in-tree AC1024 `dwgWriter24` control emits a `DRW_Mesh` entity frame with 100,000 base vertices. `DwgObjectFrame::readAt` validates and extracts the original frame, and the entity parser accepts the full vertex list. The same-width `nVert` BL was changed from 100,000 to 100,001 by flipping one bit. The direct entity parser refuses at the local `kMaxMeshItems` check before reserving or traversing the vertices, clears the old handle and geometry, and accepts a corrected two-vertex control on the same parser instance under AddressSanitizer.

This qualifies the generated local writer/parser profile and count-resource guard. The positive control has vertices but no faces, edges or creases; it exercises count handling and parser traversal, not native MESH shape validity or rendering. The mutated body is passed to `DRW_Mesh::parseDwg` directly, so the mutation does not exercise the outer file parser or a recomputed frame CRC.

## Source and format evidence

- `DRW_Mesh::parseDwg` calls `readTableBodyCount` with `DRW_Mesh::kMaxMeshItems` (100,000) for the vertex count, then reserves and reads the vertex vector at `src/drw_entities.cpp:11918-11947`. The parser method span, including reset, matches committed `HEAD` (`src/drw_entities.cpp` blob `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`; SHA-256 `23856e4dc090816e7f0105481adc87c183e1a52cdccdc82133a0e931e7bf66d1`).
- The checked-in [ODA v5.4.1 specification](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) documents legacy `POLYLINE (MESH)` and `VERTEX (MESH)` entries, but its searchable text does not define the modern `AcDbSubDMesh` DWG body. The prior [MESH layout receipt](p6-mesh-dwg-unrepresented-tail-guard-2026-11-02.json) records the same missing authoritative body layout and the absence of a physical modern MESH DWG in the scanned local corpus. No wire-format or native interoperability claim is made here.

## Control and mutation

- The test creates `DRW_Mesh` with 100,000 zero-coordinate vertices and no faces, edges or creases, then calls `dwgWriter24::encodeEntity`. `DwgObjectFrame::readAt` extracts the generated body and supplies the AC1024 handle-stream bit count. The scanner verifies the AC1024 class code, common entity fields and exact `nVert` BL location and width.
- The positive entity parse publishes all 100,000 vertices. The mutation changes only one bit in the same-width `nVert` value; the remaining encoded vertex payload stays present.
- The guard rejects the declared 100,001 count before vertex-list reservation or coordinate traversal. The parser clears the previous 100,000-vertex state. A corrected two-vertex MESH parses on the same `DRW_Mesh` instance.
- Direct output: `AC1024 MESH vertex count and retry: PASS positiveCount=100000 mutatedCount=100001 objectBytes=75022 objectDataBits=600152 handleStreamBits=24 changedCountBits=1`.

## Validation

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1024_mesh_vertex_count_tests -j2` — passed with AddressSanitizer and `-Werror`; the project library is configured in C++17 mode and the test target declares a C++14 minimum.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_mesh_vertex_count_corpus$' --output-on-failure` — passed 1/1 under AddressSanitizer in 0.91 seconds.

The 100,000 ceiling is local reader policy, not a DWG format maximum. Independent producer, native CAD, full-file mutation, graph closure, and unmodeled MESH field qualification remain open.
