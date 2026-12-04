# AC1021 POLYLINE MESH owned-object count security receipt

## Qualified behavior

The generated AC1021 POLYLINE MESH control has a 1000×1000 M/N grid and 1,000,000 encoded VERTEX references. `DRW_Polyline::parseDwg` accepts it and publishes the grid counts and all references. Changing one bit in the same-width owned-object BL count to 1,000,001 makes parsing fail at `dwgSafety::validOwnedObjectCount` before handle traversal. The parser invalidates the input and clears prior entity, grid, handle-list, and SEQEND state; a corrected two-reference, 1×2 MESH then succeeds on the same parser object under AddressSanitizer.

## Source and format evidence

- The parser dispatches `oType 0x1E` as POLYLINE MESH, reads the six BS fields (flags, curve type, M count, N count, M density, N density), then reads the R2004+ owned-object BL and applies the shared reader ceiling. The count guard is in `src/drw_entities.cpp` lines 23514–23518 at the tested `HEAD` blob `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`; the tested `DRW_Polyline::parseDwg` method is byte-identical to that committed blob (SHA-256 `c4823fb7f6d3fcd3a9acdde5ae88e9f66eaa29fc9ec3249bc939b9bba18af1ea`).
- [ODA v5.4.1 §20.4.34](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) defines POLYLINE (MESH), type 30 / `oType 0x1E`, the six BS prefix fields, the R2004+ Owned Object Count BL, one soft-pointer VERTEX handle per counted object, and a separate hard-owner SEQEND handle. The 1,000,000 ceiling is local reader policy, not a DWG format maximum.

## Control and mutation

- The in-tree AC1021 `dwgWriter21` emits a 1000×1000 MESH with one million repeated VERTEX target references. Repeated targets keep the control compact and do not qualify unique identities or graph closure.
- The low-level writer emits hard-owner VERTEX references, while ODA specifies soft pointers for this object. This control therefore qualifies the MESH count parser path, one-bit refusal, reset and retry behavior; it does not qualify handle-role conformance or graph closure.
- The test locates the BL count independently, verifies the mutated count occupies the same bit range, and confirms exactly one count bit changes. The over-limit parser call fails before handle traversal; the corrected MESH parses on the same object.
- Direct output: `AC1021 POLYLINE MESH owned-object count and retry: PASS maximumCount=1000000 mutatedCount=1000001 objectBytes=3000029 changedCountBits=1`.

## Validation

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1021_polyline_owned_object_count_tests -j2` — passed with AddressSanitizer, C++14 and `-Werror`.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_polyline(_3d|_mesh)?_owned_object_count_corpus$' --output-on-failure` — all three 2D, 3D and MESH controls passed; the MESH case completed in 2.28 seconds.

The test uses the entity parser directly. It does not qualify a complete DWG ownership graph, the MESH handle-role output, independent producers, native CAD, PFACE or other versions/count owners.
