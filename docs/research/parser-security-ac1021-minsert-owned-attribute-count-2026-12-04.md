# AC1021 MINSERT owned-attribute count control

## Outcome

Qualified the AC1021 MINSERT owned-attribute count through the full `DRW_Insert::parseDwg` entry point. An in-tree `dwgWriter21` control with a two-column grid and exactly 1,000,000 encoded ATTRIB references parses successfully. The test changes only one bit in the same-width BL count to 1,000,001; the parser refuses at the shared local count guard before reading the MINSERT grid or traversing handles, clears the prior entity and grid state, and accepts corrected two-reference MINSERT input on the same parser object.

## Evidence

- [ODA v5.4.1 §20.4.10](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) defines R2004+ MINSERT Owned Object Count as BL, followed by grid counts/spacings, with one soft-pointer ATTRIB handle per counted object and a separate hard-owner SEQEND handle.
- `src/drw_entities.cpp:16384-16390` reads the shared INSERT/MINSERT count and applies `dwgSafety::validOwnedObjectCount(objCount, buf->numRemainingBytes())`. The 1,000,000 ceiling is local reader policy, not a DWG format maximum.
- The parser owner span is byte-identical to committed `HEAD`; its source blob and method hash are recorded in the JSON receipt.
- The generated AC1021 object is 3,000,031 bytes. Its positive control carries one million repeated ATTRIB target values and `oType == 8`; changing only one count bit produces 1,000,001. This qualifies the MINSERT count and grid-field boundary, not unique target identities or ownership-graph closure.
- The over-limit parse invalidates input and resets the prior entity handle, block record, attribute references, SEQEND, column/row counts and spacings. A valid two-reference MINSERT then parses on the same object.

## Checks

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1021_insert_owned_attribute_count_tests -j2` — passed with AddressSanitizer and `-Werror`; the shared target uses C++14.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1021_(insert|minsert)_owned_attribute_count_corpus$' --output-on-failure` — both plain INSERT and MINSERT controls passed under AddressSanitizer; MINSERT case completed in 2.05 seconds.
- Direct output: `AC1021 MINSERT owned-attribute count and retry: PASS maximumCount=1000000 mutatedCount=1000001 objectBytes=3000031 changedCountBits=1`.

## Scope boundary

The generated control repeats one ATTRIB target handle to keep the one-million-reference test compact. It qualifies MINSERT count parsing and grid-field order, not graph closure, independent-producer behavior, native CAD, plain INSERT, or other versions/count owners.
