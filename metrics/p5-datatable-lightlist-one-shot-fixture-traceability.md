# P5.4 DATATABLE and LIGHTLIST one-shot fixture traceability

## Scope and preserved controls

A measured 30-normalized-line duplicate-window scan found the standalone allocation state, one-shot failure scope and global new/delete overloads duplicated in DATATABLE and LIGHTLIST test executables. Both now include `tests/support/one_shot_allocation_failure.h`. Their former blocks match that helper after whitespace and namespace-comment normalization; reversing the include and block removal reconstructs each entire prior source exactly. Each test remains a separate executable with its own counters; a selected allocation fails once and the scope disarms it as before. Their callbacks and all profile-specific fixtures, source checks, output assertions, refusal and retry paths remain unchanged.

| Retained CTest | Generated profiles |
|---|---|
| `libdxfrw_dxf_datatable_read` | Typed/raw DATATABLE read controls and allocation rollback/retry across AC1014/1015/1018/1021/1024/1027/1032, ASCII and binary, including remapped ownership/readback. |
| `libdxfrw_dxf_lightlist_resolver_snapshot` | AC1027 ASCII and binary resolver snapshot and allocation rollback/retry, plus distinct owner/reference/refusal controls. |

These generated controls are not independent producer DWG qualification. The prior one-shot consolidation and its limits are mapped in `p5-one-shot-allocation-dedup-traceability.md`.

## Fixture-only negative control

Scratch-copied drivers compiled at `-O0 -std=c++17` with warnings as errors against isolated normal libraries passed clean. In each scratch driver, immediately after an injected write reported `exporter.reached == 1`, a temporary destination was overwritten with different bytes. DATATABLE rejected its AC1014 ASCII offset-0 rollback with `written=0`, `emitted=0`, and `reached=1`; LIGHTLIST rejected its rollback/retry control. Restoring the original scratch drivers byte-for-byte, rebuilding and rerunning passed both with baseline-identical output. This checks an exercised destination rollback assertion, not all offsets or production rollback mutation sensitivity. No production parser, reader or writer was modified.

The combined scratch mutation diff SHA-256 is `7121240639fd0d192ff45b844813df962a7d6018a3c8758fb87bfff012ff2aa3`. DATATABLE and LIGHTLIST mutant logs hash to `f0f9e023b3f738456c087d70e740db74a217f04297ee325b5ec20406f310b8d2` and `625d5b5e52e688ca40866a02f69cd7c159cfba9a0937c6871300f16ccdd37833`. Scratch artifacts may disappear.

Both registered targets rebuilt successfully and their CTests passed 2/2 in Release and 2/2 in ASan.
