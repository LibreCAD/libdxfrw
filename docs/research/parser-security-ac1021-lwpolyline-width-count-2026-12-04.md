# AC1021 LWPOLYLINE width-count security receipt

## Qualified behavior

The generated AC1021 LWPOLYLINE control has 1,000,000 vertices and 1,000,000 start/end width pairs and parses successfully. The independently scanned `numwidths` BL field was changed from 1,000,000 to 1,000,001 without changing encoded width; the mutation changes one bit and remains inside the original field. Parsing refuses at the `kMaxLWPolylineVertices` guard, clears the previously published entity state and accepts a corrected two-vertex, two-width-pair control on the same parser under AddressSanitizer.

The parser has reserved bounded pointer-vector capacity for the preceding one-million vertex count when it checks `numwidths`. The over-limit count is rejected before individual vertices are allocated and before coordinate or width values are traversed. The one-million ceiling is local reader policy, not a DWG format maximum.

## Source and format evidence

- `DRW_LWPolyline::parseDwg` reads `widthsnum` at `src/drw_entities.cpp:18346-18351` through `readTableBodyCount` with `kMaxLWPolylineVertices` and a minimum of four bits per item. The source blob at tested `HEAD` is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`; the parser method is unchanged from that committed blob.
- [ODA v5.4.1 §20.4.85](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) defines conditional `numwidths` BL followed by repeated 2BD start/end width pairs. The in-tree AC1021 control exercises that field and the reader's local policy.

## Control and mutation

- The in-tree AC1021 `dwgWriter21::encodeEntity` emits one million repeated zero-coordinate vertices with start width 1.0 and end width 2.0. The scanner confirms the preceding vertex count is one million and locates the following `numwidths` field.
- The positive control fully parses and publishes all vertices and width pairs. A same-width mutation changes only one bit of the width-count BL to 1,000,001; the original coordinate and width payload remains present.
- Parsing reaches the width-count guard after reserving the bounded vertex-pointer vector, then refuses before vertex object allocation or coordinate/width traversal. The parser resets state and accepts the corrected two-pair retry on the same instance.
- Direct output: `AC1021 LWPOLYLINE width count and retry: PASS positiveCount=1000000 mutatedCount=1000001 objectBytes=25000026 changedCountBits=1`.

## Validation

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed; the project library is configured in C++17 mode and the test target declares a C++14 minimum.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1021_lwpolyline_vertex_count_tests -j2` — passed with AddressSanitizer and `-Werror`.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_lwpolyline_(vertex|bulge|width)_count_corpus$' --output-on-failure` — all three controls passed under AddressSanitizer (3/3, 24.69 seconds total).

This is a generated entity-parser control only. It does not qualify independent producer behavior, native CAD, other DWG versions, or other count/length owners.
