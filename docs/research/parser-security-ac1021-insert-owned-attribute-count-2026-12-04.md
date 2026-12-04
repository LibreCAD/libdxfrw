# AC1021 INSERT owned-attribute count control

## Outcome

Qualified the AC1021 INSERT owned-attribute count through the full `DRW_Insert::parseDwg` entry point. An in-tree `dwgWriter21` control with exactly 1,000,000 encoded ATTRIB references parses successfully. The test changes only one bit in the same-width BL count to 1,000,001; the parser refuses at the local count guard, clears previously parsed state, and accepts corrected two-reference input on the same parser object.

## Evidence

- [ODA v5.4.1 §20.4.9](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) defines the R2004+ INSERT Owned Object Count as BL and one hard-owner ATTRIB handle per counted object. SEQEND is a separate hard-owner handle when the ATTRIB flag is set.
- `src/drw_entities.cpp:16384-16390` reads the count and applies `dwgSafety::validOwnedObjectCount(objCount, buf->numRemainingBytes())`. This limit is local reader policy, not a DWG format maximum.
- The parser owner span is byte-identical to committed `HEAD`; the committed source blob and tested span hash are recorded in the JSON receipt.
- The generated AC1021 object is 3,000,028 bytes. The positive control contains one million references to a repeated target handle; changing only one same-width count bit produces 1,000,001. This qualifies bounded count parsing, not unique target identities or ownership-graph closure.
- The over-limit parse invalidates its input and resets the prior handle, block-record handle, attribute list and SEQEND handle. A valid two-reference object then parses on the same instance.

## Checks

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1021_insert_owned_attribute_count_tests -j2` — passed with AddressSanitizer and `-Werror`; the test target uses C++14.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_insert_owned_attribute_count_corpus$' --output-on-failure` — passed under AddressSanitizer in 2.09 seconds.
- Direct output: `AC1021 INSERT owned-attribute count and retry: PASS maximumCount=1000000 mutatedCount=1000001 objectBytes=3000028 changedCountBits=1`.

## Scope boundary

The generated test repeats one ATTRIB target handle to keep the one-million-reference control compact. It qualifies the count field and parser work bound, not graph closure, independent-producer behavior, native CAD, MINSERT or other versions/count owners.
