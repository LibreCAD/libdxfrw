# AC1021 3D POLYLINE owned-object count control

## Outcome

Qualified the AC1021 3D POLYLINE owned-object count through the full `DRW_Polyline::parseDwg` entry point. An in-tree `dwgWriter21` control with exactly 1,000,000 encoded VERTEX references parses successfully. The test changes only one bit in the same-width BL count to 1,000,001; the parser refuses at the local count guard before handle traversal, clears the prior state, and accepts corrected two-reference 3D POLYLINE input on the same parser object.

## Evidence

- [ODA v5.4.1 §20.4.17](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) defines the 3D POLYLINE prefix as two RC flag bytes, followed by the R2004+ Owned Object Count BL, one hard-owner VERTEX handle per counted object, and a separate hard-owner SEQEND handle.
- `src/drw_entities.cpp:23445-23451` reads the common AC1021 POLYLINE count and applies `dwgSafety::validOwnedObjectCount(ooCount, bodyProbe.numRemainingBytes())`. The source method is byte-identical to committed `HEAD`; its blob and method hash are recorded in the JSON receipt.
- The generated AC1021 object is 3,000,026 bytes. The positive control has `oType == 0x10` and one million repeated VERTEX target values; changing only one same-width count bit produces 1,000,001. This qualifies the 3D prefix, count and traversal bound, not unique target identities or graph closure.
- The over-limit parse invalidates input and resets the prior entity handle, flags, VERTEX handle list and SEQEND. A valid two-reference 3D POLYLINE then parses on the same instance.

## Checks

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1021_polyline_owned_object_count_tests -j2` — passed with AddressSanitizer and `-Werror`; the test target uses C++14.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_polyline(_3d)?_owned_object_count_corpus$' --output-on-failure` — both 2D and 3D POLYLINE controls passed under AddressSanitizer; the 3D case completed in 2.29 seconds.
- Direct output: `AC1021 3D POLYLINE owned-object count and retry: PASS maximumCount=1000000 mutatedCount=1000001 objectBytes=3000026 changedCountBits=1`.

## Scope boundary

The generated control repeats one VERTEX target handle to keep the million-reference test compact. It qualifies the 3D POLYLINE count and prefix, not ownership-graph closure, independent-producer behavior, native CAD, 2D POLYLINE, PFACE/MESH, or other versions/count owners.
