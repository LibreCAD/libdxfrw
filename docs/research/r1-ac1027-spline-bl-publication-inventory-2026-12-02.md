# AC1027 SPLINE BL caller and HELIX publication inventory

This inventory covers the four leading BL fields in the shared AC1027 SPLINE body and the distinct enclosing SPLINE and HELIX publication paths. It makes no parser or wire-format change. The source candidate is `3b773370ff56091a840c2f30c8cfff8e678ae155`, whose parent is `f0c859e22fa9acf1c0b719d58ad9ac9e3bcb7679`; the scope commit changes only plans. The extended generated test in this change is identified below separately from the committed source. The prior [bounded-field audit](r1-bounded-field-contract-audit-2026-11-30.md) remains the wider helper-level baseline.

## Authority and fields

ODA Open Design Specification v5.4.1, SHA-256 `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`, §§2.2–2.5 and §20.4.40, lists `Scenario`, R2013+ `Spline flags 1`, R2013+ `Knot parameter`, and `Degree` as BL fields in this order. Section 20.4.40 also specifies the pre-R2013 boundary. It is the field-layout reference, not an independently produced sample. BL selector `11` is unused; it is distinct from BS selector `11`.

| Field / origin | AC1027 caller and publication |
|---|---|
| Scenario | `DRW_Spline::parseDwgSplineBody` reads a local BL, then assigns `m_scenario`; a later body failure can leave this assignment in the direct body probe. |
| Flags 1 and knot parameter | Both are read to locals; only after both succeed does the body assign `m_splineFlags1` and `m_knotParam` and calculate the effective scenario. A failure of either does not publish either local in that body call. |
| Degree | Passed directly as the helper output and then validated. Selector `11` makes `getBitLong()` return zero and invalidate the buffer, so the helper assigns zero to `degree` before returning false; an insufficient declared window leaves the prior degree unchanged. |

## Windows, cursor and failure

The enclosing entity common-prefix parser computes `dwgDataEndBit` from the current record buffer and its object size; the selected body passes that bit end to `readBoundedBitLong`. Bit positions are buffer-relative, `getPosition() * 8 + getBitPos()`, not absolute file offsets. `proxyEntityHasBits` performs the range check and an optional TABLE-candidate work charge. For AC1027 with null string cursor as used here, the body end is derived from the object bit size; no independent physical source/page mapping is established by this inventory.

The helper checks availability of two selector bits, reads the selector on an independent probe, then checks the full encoded width before calling `getBitLong()` on the live cursor. BL selectors `00`, `01`, `10` have respectively 32, 8, 0 payload bits. Normally selector `11` has zero preflight payload; the live `getBitLong()` consumes its two bits, invalidates the buffer and returns zero into the helper's output reference before the helper returns false. Scenario, flags 1 and knot parameter use local outputs and return before assigning the failing field. Degree is passed directly and is set to zero before the reserved-selector failure returns. TABLE-candidate tracing has a separate early reserved-selector refusal; do not generalize the normal cursor result to that path.

A short declared body window refuses before advancing the live cursor for that field and leaves the buffer good. The focused test retains the complete physical backing bytes: it tests **bounded-window truncation**, not a physically truncated stream or I/O error. The earlier body fields may remain assigned when a later field fails. Unexpected backing I/O failures and allocation failures are not established by these vectors.

`DRW_Spline::parseDwg` and `DRW_Helix::parseDwg` each reset their owned spline state first, parse the common prefix and body through an independent buffer probe, and on failure invalidate the caller buffer and call their own reset routine. HELIX additionally resets its trailer state and publishes its trailer locals only after the spline body, trailer, and handle parsing succeed. Both replace the caller cursor only on complete success. These statements are source inspection for the selected malformed fields, not an executed full-record corruption test. They do not assert that every common base-class field is reset.

`dwgReader::entryParse` and `finishEntryParse` gate journal admission on successful parsing, good buffer, and relevant identity/owner checks; the SPLINE route then appends `addSpline`, while the HELIX class route appends `addHelix`. The interface's default `addHelix` forwards to `addSpline`. This is a source-level selected-field publication finding: **no selected-field malformed full-record callback-suppression or retry test was run**. The separate optional ODA named-block HELIX test has typed and spline-only callback checks and same-reader retry after a six-byte whole-file truncation and callback exception; that is not a selected BL corruption control. It does not close native editing, output, ABI or full interoperability gates.

## Generated test and exact limits

The existing `dwg_spline_bitlong_boundary` test generates an AC1027 scenario-2 body from bitstream primitives and verifies all four values and a following exact-boundary sentinel. It separately verifies the AC1024 version boundary. The extension sets each of the four selected field selectors to `11`, checks failed parsing, poisoned buffer, cursor advanced by two bits, unchanged failing scenario/flags/knot fields, and direct degree overwritten to zero when its selector is invalid, then reuses the same body object with fresh corrected input. It also moves the declared end to each of the ten positions before a selected field's selector/payload completes, checking refusal, a good buffer, no live-cursor advancement for that field, preserved preseeded degree, preserved earlier scenario where applicable, and a fresh-input same-object corrected retry. These are same-codec-generated controls and do not prove producer wire compatibility. Fresh input is necessary after poisoned-buffer failure; no successful retry on the invalid buffer is claimed.

Configure and run from the isolated checkout:

```sh
cmake -S . -B /private/tmp/libdxfrw-spline-inventory-build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DLIBDXFRW_BUILD_TESTS=ON
cmake --build /private/tmp/libdxfrw-spline-inventory-build --target libdxfrw_dwg_local_roundtrip -j 6
ctest --test-dir /private/tmp/libdxfrw-spline-inventory-build -R '^dwg_spline_bitlong_boundary$' --output-on-failure
```

## Source identity

Git blobs at the source candidate: `src/drw_entities.cpp` `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`; `src/intern/dwgbuffer.cpp` `3dded0479a3bb0ce7f3366704f81e79c75570229`; `src/intern/dwgsafety.h` `052db0825f015bb3539cf544e90c8a5ad146a893`; `src/intern/dwgreader.cpp` `117881a06fa62646455f77f7b6a7afd86a17f76a`; `src/intern/dwgreader.h` `ffbfc26e66fa390ea3790a890625e5c934871ed7`; `tests/dwg_helix_block_callback_tests.cpp` `b9d71d1356ef8f455a1b2b224a684c811b7ca5a5`. The original generated test blob is `bbbaaae6ccd7eb9b1185bf2735ae01ee10277243`; the extended working-tree test is Git blob `9d16846dcca190d2c28ea29269f9e816000e44b7`, SHA-256 `935a3a593f1b963ad09902c9d318cb70508e658a0155b27d13aa774563a54777`. The focused CTest passed 1/1 (0.54 s real) on the AppleClang 21.0.0 build above.

The remaining caller inventory, scalar-sharing decisions, physical AC1027 source-body/span evidence, peer/native interoperability, delivery under selected malformed full records, output and ABI remain open.
