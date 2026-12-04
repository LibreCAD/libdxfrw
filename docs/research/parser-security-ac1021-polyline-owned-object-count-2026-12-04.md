# AC1021 2D POLYLINE owned-object count control

## Outcome

Qualified the AC1021 2D POLYLINE owned-object count through the full `DRW_Polyline::parseDwg` entry point. An in-tree `dwgWriter21` control with exactly 1,000,000 encoded VERTEX references parses successfully. The test changes only one bit in the same-width BL count to 1,000,001; the parser refuses at the local count guard before traversing the handle list, clears the previously parsed state, and accepts a corrected two-reference frame on the same object.

## Evidence

- ODA v5.4.1 §20.4.16 defines the 2D POLYLINE `Owned Object Count` as BL and specifies one VERTEX hard-owner handle per counted object. The 1,000,000 limit is a local reader bound, not a DWG format maximum.
- The guard is in `src/drw_entities.cpp:23446-23452`. The committed parser blob and tested worktree hash are recorded in the JSON receipt; the change modifies only the test, CMake registration and plan artifacts.
- The generated AC1021 object is 3,000,025 bytes. The positive control is fully parsed with one million references. The over-limit mutation changes one count bit and no other object bit.
- The parser refuses and invalidates input before handle traversal, resets its prior handle, flags, one-million-reference handle list and SEQEND state, then succeeds on same-object corrected retry.

## Checks

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1021_polyline_owned_object_count_tests -j2` — passed under AddressSanitizer with `-Werror`.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_polyline_owned_object_count_corpus$' --output-on-failure` — passed under AddressSanitizer in 2.63 seconds.
- Direct output: `AC1021 POLYLINE owned-object count and retry: PASS maximumCount=1000000 mutatedCount=1000001 objectBytes=3000025 changedCountBits=1`.

## Scope boundary

The generated test uses repeated target handles to keep the one-million-reference control compact. It qualifies the count field and parser work bound, not unique target identities, full graph closure, independent producer behavior, native CAD, other POLYLINE subtypes or other versions/count owners.
