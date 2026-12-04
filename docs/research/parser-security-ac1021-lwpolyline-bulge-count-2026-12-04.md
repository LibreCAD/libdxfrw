# AC1021 LWPOLYLINE bulge-count security receipt

## Qualified behavior

The generated AC1021 LWPOLYLINE control has 1,000,000 vertices and 1,000,000 bulge values and parses successfully. The independently scanned `numbulges` BL field was changed from 1,000,000 to 1,000,001 without changing encoded width; the mutation changes one bit and remains inside the original field. Parsing refuses at the `kMaxLWPolylineVertices` guard, clears the previously published entity state and accepts a corrected two-vertex, two-bulge control on the same parser under AddressSanitizer.

The parser has already reserved a bounded pointer-vector capacity for the preceding one-million vertex count when it checks `numbulges`. The over-limit count is rejected before individual vertices are allocated and before coordinate or bulge values are traversed. The one-million ceiling is local reader policy, not a DWG format maximum.

## Source and format evidence

- `DRW_LWPolyline::parseDwg` reads `bulgesnum` at `src/drw_entities.cpp:18330-18335` through `readTableBodyCount` with `kMaxLWPolylineVertices` and a minimum of two bits per item. The source blob at tested `HEAD` is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`; the parser method is unchanged from that committed blob.
- [ODA v5.4.1 §20.4.85](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) defines a conditional `numbulges` BL followed by repeated BD bulge values. It says the count matches the vertex count in the examples observed so far; this is not stated as an absolute format maximum. This generated AC1021 control uses equal one-million counts and mutates only the bulge count beyond local reader policy.

## Control and mutation

- The in-tree AC1021 `dwgWriter21::encodeEntity` emits one million repeated zero-coordinate vertices with bulge value 1.0. The scanner verifies the preceding vertex count is one million, confirms the bulge flag, and then locates the following count field.
- The positive control fully parses and publishes one million coordinates and bulge values. A same-width mutation changes only one bit of the bulge-count BL to 1,000,001; the original coordinate and bulge bytes remain present.
- Parsing reaches the bulge-count guard after reserving the bounded vertex-pointer vector, then refuses before vertex object allocation or coordinate/bulge traversal. The parser resets state and accepts the corrected two-value retry on the same instance.
- Direct output: `AC1021 LWPOLYLINE bulge count and retry: PASS positiveCount=1000000 mutatedCount=1000001 objectBytes=16750026 changedCountBits=1`.

## Validation

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed; the project library is configured in C++17 mode and the test target declares a C++14 minimum.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1021_lwpolyline_vertex_count_tests -j2` — passed with AddressSanitizer and `-Werror`.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_lwpolyline_(vertex|bulge)_count_corpus$' --output-on-failure` — both LWPOLYLINE controls passed under AddressSanitizer (2/2, 13.33 seconds total).

This is a generated entity-parser control only. It does not qualify independent producer behavior, native CAD, other DWG versions, or other count/length owners.
