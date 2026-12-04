# AC1024 MESH face-stream count security receipt

## Qualified behavior

An in-tree AC1024 `dwgWriter24` control emits a `DRW_Mesh` body with 25,000 triangles, or 100,000 face-stream items (`count + three indices` per triangle). `DwgObjectFrame::readAt` validates and extracts the original frame; an independent scanner locates and walks the face-stream count and entries; and the direct entity parser accepts all vertices and faces. The same-width face-stream BL was then changed from 100,000 to 100,001 by flipping one bit. The entity parser refuses at the local `kMaxMeshItems` check before reserving or traversing faces, clears the old handle and geometry, and accepts a corrected one-triangle control on the same parser instance under AddressSanitizer.

This qualifies the generated local writer/parser profile and count-resource guard. The mutation is applied to the extracted object body and passed directly to `DRW_Mesh::parseDwg`; it does not exercise a recomputed frame CRC or the outer file parser.

## Source and format evidence

- `DRW_Mesh::parseDwg` checks the face-stream BL through its `readCount(2, faceItems)` helper at `src/drw_entities.cpp:11961-11962`, then reserves the bounded outer face vector and traverses face lengths and indices. The parser method span, including reset, matches committed `HEAD` (`src/drw_entities.cpp` blob `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`; SHA-256 `23856e4dc090816e7f0105481adc87c183e1a52cdccdc82133a0e931e7bf66d1`).
- The checked-in [ODA v5.4.1 specification](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) does not define the modern `AcDbSubDMesh` DWG body. The prior [MESH layout receipt](p6-mesh-dwg-unrepresented-tail-guard-2026-11-02.json) records that limitation and the absence of a physical modern MESH DWG in the scanned local corpus. No wire-format, independent-producer, or native interoperability claim is made here.

## Control and mutation

- The source mesh has three WCS vertices and 25,000 repeated triangular faces `{0, 1, 2}`. The test scanner parses the common entity fields, verifies the class code and three vertices, locates the face-stream BL, then reads every declared face record and index.
- The positive entity parse publishes all 25,000 faces. The mutation changes only one bit in the same-width face-stream BL; all 100,000 original face-stream items remain in the body.
- The local reader rejects 100,001 before face-vector reservation and face traversal. Prior vertices and faces are cleared. A corrected one-triangle control parses on the same `DRW_Mesh` instance.
- Direct output: `AC1024 MESH face-stream count and retry: PASS positiveCount=100000 triangles=25000 mutatedCount=100001 objectBytes=100026 changedCountBits=1`.

## Validation

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1024_mesh_face_stream_count_tests -j2` — passed with AddressSanitizer and `-Werror`; the project library is configured in C++17 mode and the test target declares a C++14 minimum.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_mesh_face_stream_count_corpus$' --output-on-failure` — passed 1/1 under AddressSanitizer in 0.56 seconds.

The 100,000-item ceiling is local reader policy, not a DWG format maximum. Native geometry validity, independent producers, full-file mutation, graph closure, and other MESH counts remain open.
