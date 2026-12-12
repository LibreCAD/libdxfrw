# P5.4 APPID and one-shot binary-read fixture traceability

## Scope and preserved controls

An exact-function scan identified the same binary `readBytes` body in APPID, MLINESTYLE and SORTENTSTABLE allocation drivers. They now use `tests/support/binary_read_fixture.h`. Each previous function is byte-identical to the shared reader; reversing each alias and include reconstructs the entire original test source byte-for-byte. Binary open, byte assignment and stream error behavior remain unchanged. APPID's separate version map retains its AC1009 case; the table tracker and one-shot tracker remain distinct and unchanged.

| Retained CTest | Generated profiles |
|---|---|
| `libdxfrw_appid_table_allocation` | AC1014/1015/1018/1021/1024/1027/1032 ASCII/binary allocation sweeps, plus separate AC1009 and metadata refusal/retry controls. |
| `libdxfrw_mline_style_objects_allocation` | AC1014/1015/1018/1021/1024/1027/1032 ASCII/binary sweeps, plus malformed and loss refusal controls. |
| `libdxfrw_sortents_objects_allocation` | Low-level record sweeps across seven versions and both encodings, whole-file destination/refusal/retry, model/paper owner checks. |

The original tracker consolidations and limits are recorded in `p5-original-table-allocation-dedup-traceability.md` and `p5-one-shot-allocation-dedup-traceability.md`. These locally generated fixtures are not independent producer DWG qualification.

## Fixture-only negative control

Three scratch-copied drivers compiled at `-O0 -std=c++17` with warnings as errors against isolated normal libraries passed clean. A scratch-only reader mutation flipped the first returned prior-destination byte. For APPID the change was gated by `allocationFailed`; for MLINESTYLE and SORTENTSTABLE it was gated by their cumulative one-shot failure counter. All three failed. APPID reported AC1014 ASCII offset 0 with `reached=1` and `failed=1`. MLINESTYLE and SORTENTSTABLE are silent at that assertion, so additional scratch-only diagnostics confirmed the changed prior-destination read was reached; their retained preceding short-circuit check also requires the current exporter's `reached == 1`. The one-shot counter itself is cumulative, so its diagnostic alone is not proof of the current injected offset. Restoring the reader byte-for-byte, rebuilding and rerunning passed all three with baseline-identical output. This checks the exercised rollback read, not every offset or production rollback mutation sensitivity. No production parser, reader or writer changed.

The scratch mutation diff SHA-256 is `2e3c11fb38400becde092da8f2fc0487d544fa018a94c23db157a7f92947d738`. APPID, MLINESTYLE and SORTENTSTABLE mutant logs hash respectively to `94de4b2ec11379f9f2311a184ed8d93ea6fbe5a8f834e06c0da84f2b5fb2b55e`, `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`, and `2615d63f6c21d1ef0abba068d6b4f2b398addc8a3c3449765260adcae08a3720`. The MLINESTYLE and SORTENTSTABLE diagnostic logs hash to `1b1a7335c5728e8bfbcde3fbce994c27ca3ba15eaa5089f0cab4110053b32827` and `1f11e8e1ac80491593a5dd7f62bd9d4ae430c9d5dfc2260113f9c3b281f51289`. Scratch artifacts may disappear.

All three registered targets rebuilt successfully and their CTests passed 3/3 in Release and 3/3 in ASan.
