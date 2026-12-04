# SAB 21800 face-loop cycle traversal control

## Outcome

Qualified one parser-fed SAB 21800 face-loop next-link cycle through the bounded ACIS parser, model builder and body projector. The generated null-terminated positive control projects as a complete chain. A generated one-link cycle also returns a bounded projection, records the first repeated loop node, marks the chain as cyclic rather than null-terminated, and reports known projection gaps.

The cyclic control is surfaced as graph evidence; it is not refused. This slice covers one profile and one face-loop chain, not all ACIS cycles or other nested-reference graphs.

## Evidence

- The SAB 21800 control builder and parser/model/projector pipeline are in `tests/graph_preservation_tests.cpp:3981-3994`; positive and cyclic controls are at `tests/graph_preservation_tests.cpp:4268-4346`.
- The loop-chain walk detects repeated node indices and stops at `src/drw_acis.cpp:3328-3340`. Each traversal iteration charges extraction work; each unique loop charges output items. `SabParseBudget` enforces these counters at `src/drw_acis.cpp:120-134`. Default limits are 1,000,000 extraction-work units and 500,000 output items (`src/drw_acis.h:125-126`). The committed parser blob is `3c0f62bdc480b36c73612b4e34ae54dbc0829705`.
- The positive fixture is serialized to generated SAB bytes, parsed with `drw_parseSab`, built with default `DRW_SabParseLimits`, and projected with `drw_extractAcisBodyWireframes`. Its face-loop next chain is `{root, second, -1}` and is marked null-terminated.
- The cyclic fixture changes the generated root loop's next reference to `secondLoop`. The full pipeline returns successfully, sets `loopChainCycleDetected`, records `secondLoop` as the first repeated node, and does not mark the chain null-terminated. The graph is reported as `ProjectedSubsetWithKnownGaps`.
- No refusal or same-object parser retry is claimed for this accepted diagnostic path. The existing test mode exercises the full rooted-projection suite containing these controls.

## Checks

- `cmake -S . -B build-asan-custom -DCMAKE_POLICY_VERSION_MINIMUM=3.5` — passed.
- `cmake --build build-asan-custom --target libdxfrw_graph_preservation_tests -j2` — passed with AddressSanitizer enabled in the build.
- `ctest --test-dir build-asan-custom -R '^libdxfrw_security_acis_sab21800_face_loop_cycle$' --output-on-failure` — 1/1 passed under AddressSanitizer in 0.89 seconds.
- Direct test output: `ACIS SAB 21800 face-loop cycle controls: PASS`.

## Scope boundary

This generated control covers only the SAB 21800 face-loop next-link cycle and its bounded diagnostic. It does not establish producer-wide ACIS semantics, refusal of every malformed cycle, behavior for other graph roles or versions, or native CAD interoperability. Other reference-cycle owners and the general security release gate remain open.
