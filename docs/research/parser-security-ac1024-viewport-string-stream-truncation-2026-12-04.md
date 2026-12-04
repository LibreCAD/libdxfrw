# AC1024 VIEWPORT detached string-stream truncation control

## Outcome

Qualified a one-byte truncation inside a non-empty AC1024 VIEWPORT detached string stream through the full `DRW_Viewport::parseDwg` entry point. The generated control contains a style-sheet string and a complete footer/handle tail. Removing only the final string-stream byte while leaving the string footer and declared handle-bit bound unchanged causes refusal and state reset after a successful parse; the intact frame then succeeds on the same object.

## Evidence

- ODA v5.4.1 §20.4.38 is the applicable VIEWPORT entity section; the generated control uses the modeled style-sheet string field.
- AC1024+ body/string boundary validation is in `src/drw_entities.cpp:1250-1267`; VIEWPORT text reads are bounded by the derived string end. The committed parser blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. The tested worktree source hash is recorded in the JSON receipt; the security slice changes test and plan artifacts only.
- The valid in-tree AC1024 writer control has a 26-byte detached string stream and a 172-byte complete frame. The test verifies the exact stream span, erases only its final byte, and preserves the existing footer and handle-bit bound.
- Full parsing of the truncated frame returns false and invalidates the input. The same previously parsed object resets its own handle, non-default width, style sheet, frozen-layer list and optional reference handles. Corrected same-object retry restores the full modeled control.

## Checks

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_security_ac1024_viewport_frozen_layer_count_tests -j2` — passed with `-fsanitize=address -fno-omit-frame-pointer -Wall -Wextra -pedantic -Werror`.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_ac1024_viewport_(frozen_layer_count|handle_tail_truncation_corpus|string_stream_truncation_corpus)$' --output-on-failure` — 3/3 passed under AddressSanitizer in 0.10 seconds.
- Direct truncation output: `AC1024 VIEWPORT string-stream truncation and retry: PASS truncatedBytes=1 stringBytes=26 frameBytes=172`.

## Scope boundary

This result covers one generated AC1024 VIEWPORT detached style-sheet string-stream truncation and same-object retry. It does not establish whole-file DWG truncation, independent producer/native CAD behavior, or other object/version string-stream boundaries. Other count/length and truncation owners, page profiles, graph cycles and release qualification remain open.
