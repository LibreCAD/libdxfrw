# P5.4 VARIABLES and SUNSTUDY tracked export fixture traceability

## Scope and preserved controls

A measured 25-normalized-line duplicate-window scan identified three identical `writeObjects` allocation-tracking subclasses in WIPEOUTVARIABLES, RASTERVARIABLES and SUNSTUDY tests. Their entire bodies match the shared `tests/support/objects_tracked_export_fixture.h` class after changing only the class name and the local variable `failuresBefore` to `before`. Reversing the include and alias substitutions and these identifier renames reconstructs each entire original test file byte-for-byte. Their distinct author/readback fixtures, calibration, offset loops, source/destination checks and retry assertions remain intact; the shared persistent allocation state and operators also remain unchanged.

| Retained CTest | Generated profiles and controls |
|---|---|
| `libdxfrw_wipeoutvariables_objects_allocation_retry` | AC1018/1021/1024/1027/1032 source profiles, ASCII and binary destinations, offset rollback and retry/readback. |
| `libdxfrw_rastervariables_objects_allocation_retry` | AC1018/1021/1024/1027/1032 source profiles, ASCII and binary destinations, offset rollback and retry/readback. |
| `libdxfrw_sunstudy_objects_allocation_retry` | AC1024/1027/1032 generated DXF source graphs, ASCII and binary outputs, offset rollback and retry/readback. |

These generated tests do not independently qualify producer DWG wire formats. See `p5-persistent-objects-allocation-dedup-traceability.md` and `p5-objects-tracked-export-fixture-traceability.md` for the persistent-state and earlier tracked-export consolidations.

## Fixture-only negative control

Scratch copies were built with `-O0 -std=c++17` and warnings as errors against isolated copies of the normal adapter and libraries. All three clean drivers passed; the SUNSTUDY scratch invocation used its generated AC1024 source. Mutating only the scratch helper to report zero when an allocation failed, in both normal-return and exception paths while preserving calibration, caused all three retained drivers to reject the first injected failure. Restoring the fixture byte-for-byte, rebuilding and rerunning passed all three with baseline-identical output. This checks detection of incorrect failure reporting at the first exercised offset; it does not prove all offsets or production rollback mutation coverage. No production parser, reader or writer was changed.

The scratch mutation diff SHA-256 is `5a1ece4fa53670d55a16bb750cf394b87bd6af0213f07e1ae736118539c908b6`. WIPEOUTVARIABLES, RASTERVARIABLES and SUNSTUDY mutant logs hash to `f38374acaeaee1e1d632537bde2645b1ee798bcc0866c94876ab644c4ad209fd`, `40f2536691e183fcbb67998f926c165478350c399b26b335a597ea35e1a266fb`, and `5b8c2209cf31348ecb150f7130487abc669912abacbcf96fcf13135e642a09de` respectively. Scratch artifacts may disappear.

The three registered targets rebuilt successfully and their CTests passed 3/3 in Release and 3/3 in ASan after the consolidation.
