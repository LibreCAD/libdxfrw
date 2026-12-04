# AC1024 VIEWPORT handle-tail truncation control

## Outcome

Qualified truncation of the final byte in a complete AC1024 VIEWPORT handle stream through the full `DRW_Viewport::parseDwg` entry point. The generated control contains one frozen-layer reference and non-null optional VIEWPORT references. Removing exactly the final handle-stream byte causes bounded parser refusal and reset after a valid parse; the intact frame then succeeds on the same object.

## Evidence

- ODA v5.4.1 §20.4.38 is the applicable VIEWPORT entity section.
- The parser reads the bounded handle stream in `src/drw_entities.cpp:34535-34563` and continues with AC1024+ background, visual-style, shade-plot and sun references at `src/drw_entities.cpp:34589-34600`. The encoder emits those final handle fields at `src/drw_entities.cpp:35239-35243`. The committed parser blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`; the tested worktree hash is recorded in the JSON receipt. The security slice changes tests and plan artifacts only.
- The valid in-tree AC1024 writer control parses with a 216-bit handle stream. The test checks the handle-stream start and exact encoded byte span, then removes only the final byte while preserving the original declared handle-bit limit.
- The truncated parse returns false and invalidates the input buffer. It also clears a previously parsed own handle, non-default viewport width, frozen-layer list and optional reference handles. Corrected same-object retry restores the full modeled control.

## Checks

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1024_viewport_frozen_layer_count_tests -j2` — passed with `-fsanitize=address -fno-omit-frame-pointer -Wall -Wextra -pedantic -Werror`.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_viewport_(frozen_layer_count|handle_tail_truncation_corpus)$' --output-on-failure` — 2/2 passed under AddressSanitizer in 0.32 seconds.
- Direct truncation output: `AC1024 VIEWPORT handle-tail truncation and retry: PASS truncatedBytes=1 handleBits=216 frameBytes=147`.

## Scope boundary

This result covers one generated AC1024 VIEWPORT's final handle-stream byte and same-object retry. It does not establish whole-file DWG truncation behavior, independent producer/native CAD behavior, or other object/version truncation boundaries. Other truncation owners and the page, count/length, cycle and release gates remain open.
