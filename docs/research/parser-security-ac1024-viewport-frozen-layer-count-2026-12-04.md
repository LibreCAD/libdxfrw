# AC1024 VIEWPORT frozen-layer count boundary control

## Outcome

Qualified the local AC1024 VIEWPORT frozen-layer count guard through the full `DRW_Viewport::parseDwg` entry point. The generated control contains 512 encoded frozen-layer references. A same-width mutation changes only the BL count from 512 to 513; the parser rejects it before count-driven handle traversal, clears the previously parsed state, and accepts the corrected frame on the same object.

The 512-entry limit is a reader resource bound, not a DWG format maximum. The test uses the in-tree writer and does not qualify independent producers, native CAD, or broader VIEWPORT interoperability.

## Evidence

- ODA v5.4.1 §20.4.38 is the applicable VIEWPORT entity section.
- Reader guard: `src/drw_entities.cpp:34425-34431`; local limit: `src/drw_entities.cpp:676`; encoder emits the frozen-layer count as BL at `src/drw_entities.cpp:35195-35198`. The committed parser blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. The tested worktree file hash is recorded in the JSON receipt; the security slice did not change parser source.
- The AC1024 generated frame encodes 512 distinct frozen-layer references (0x1000 through 0x11FF), plus the writer-emitted common and VIEWPORT fields. The complete handle stream is 12,432 bits and the frame is 1,677 bytes.
- The independent count scan decodes the entity common prefix, reads the preceding VIEWPORT fields, and verifies the encoded BL value is 512. The test confirms the 512 and 513 BL encodings have the same width and that every bit outside the count field remains identical after mutation.
- The valid full-parser control publishes all 512 expected references. The over-limit parse returns false and invalidates the input buffer; a previously parsed handle and reference list are cleared. Corrected same-object retry succeeds.

## Checks

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1024_viewport_frozen_layer_count_tests -j2` — passed with `-fsanitize=address -fno-omit-frame-pointer -Wall -Wextra -pedantic -Werror`.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_viewport_frozen_layer_count$' --output-on-failure` — 1/1 passed under AddressSanitizer in 0.34 seconds.
- Direct test output: `AC1024 VIEWPORT frozen-layer count guard and retry: PASS layers=512 mutatedCount=513 handleBits=12432 frameBytes=1677`.

## Scope boundary

This result covers only the AC1024 VIEWPORT frozen-layer count resource guard, with a locally generated writer control and same-object retry. It does not establish a DWG semantic maximum, independent producer/native CAD behavior, graph resolution, or general VIEWPORT support. Other count/length owners, page profiles, truncation paths, reference cycles, and release qualification remain open.
