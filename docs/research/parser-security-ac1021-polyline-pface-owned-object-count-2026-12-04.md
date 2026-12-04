# AC1021 POLYLINE PFACE owned-object count security receipt

## Qualified behavior

The generated AC1021 POLYLINE PFACE control uses the largest pair of encoded BS child counts: 65,535 coordinate VERTEX references plus 65,535 face VERTEX references, for 131,070 total. `DRW_Polyline::parseDwg` accepts the count and publishes the PFACE flags and counts. Changing only the same-width owned-object BL field to 1,000,001 changes 16 bits inside that field and makes parsing fail at `dwgSafety::validOwnedObjectCount` before handle traversal. The parser invalidates input and clears prior entity, PFACE counts, handle-list and SEQEND state; a corrected two-reference PFACE parses on the same parser object under AddressSanitizer.

The 131,070 control is the largest sum representable by the two uint16 BS fields. It is below the local one-million reader ceiling, so the over-limit mutation is deliberately malformed and tests the local guard on this separate entity type.

## Source and format evidence

- The parser dispatches `oType 0x1D` as PFACE, reads `Numverts` and `Numfaces` as BS fields, then reads the R2004+ Owned Object Count BL and applies the shared count guard. The guard is in `src/drw_entities.cpp` lines 23514–23518 at the tested `HEAD` blob `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`; the tested `DRW_Polyline::parseDwg` method is byte-identical to that committed blob (SHA-256 `c4823fb7f6d3fcd3a9acdde5ae88e9f66eaa29fc9ec3249bc939b9bba18af1ea`).
- [ODA v5.4.1 §20.4.33](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) defines POLYLINE (PFACE), type 29 / `oType 0x1D`, the two BS child-count fields, the R2004+ Owned Object Count BL, one soft-pointer VERTEX handle per counted object, and a separate hard-owner SEQEND handle.

## Control and mutation

- The in-tree AC1021 `dwgWriter21` encodes a PFACE parent with 65,535 coordinate and 65,535 face references. Repeated references keep the control compact; the entity test does not construct or qualify the referenced child graph or face topology.
- The low-level writer emits hard-owner VERTEX references, while ODA specifies soft pointers. This control qualifies the PFACE count parser path, its local over-limit refusal, state reset and retry; it does not qualify handle-role conformance or graph closure.
- The count scanner confirms the original and mutated BL occupy the same bit range; changing 131,070 to 1,000,001 changes only bits within that range (16 bits). Parsing the mutation fails before handle traversal.
- Direct output: `AC1021 POLYLINE PFACE owned-object count and retry: PASS positiveCount=131070 mutatedCount=1000001 objectBytes=393238 changedCountBits=16`.

## Validation

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1021_polyline_owned_object_count_tests -j2` — passed with AddressSanitizer, C++14 and `-Werror`.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_polyline(_3d|_mesh|_pface)?_owned_object_count_corpus$' --output-on-failure` — all four 2D, 3D, MESH and PFACE controls passed; PFACE completed in 0.33 seconds.

The test uses the entity parser directly. It does not qualify a complete DWG ownership graph, handle-role conformance, independent producers, native CAD or other versions/count owners.
