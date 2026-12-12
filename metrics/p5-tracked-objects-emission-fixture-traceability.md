# P5.4 tracked OBJECTS emission fixture traceability

## Scope and preserved controls

A measured 30-normalized-line duplicate-window scan identified byte-identical allocation-tracking blocks following three distinct emit lambdas in associative dependency, TABLECONTENT and DATALINK allocation tests. The common block now resides in `tests/support/objects_tracked_emission_fixture.h`. Each original test reconstructs byte-for-byte by reversing the include and helper-call substitutions. The helper passes the unchanged lambda and original failure counter by reference, retains the same disarmed path, persistent allocation scope, normal-return accounting and exception rethrow. Each emitted record sequence, `finalizeDxfWrite`, calibration, offset loop, source/destination preservation and typed readback remains local to its test. The existing allocation-failure state/operators are unchanged.

| Retained CTest | Preserved generated profiles |
|---|---|
| `libdxfrw_associative_dependency_allocation_retry` | Base, value, integer-value and geometry dependencies at AC1024, ASCII and binary. |
| `libdxfrw_tablecontent_objects_allocation_retry` | AC1021/1024/1027/1032, ASCII and binary, plus the separate direct encoder control. |
| `libdxfrw_datalink_objects_allocation_retry` | AC1021/1024/1027/1032, ASCII and binary. |

These locally generated fixtures do not independently qualify a producer's DWG format. Prior persistent-state coverage is recorded in `p5-persistent-objects-allocation-dedup-traceability.md`.

## Fixture-only negative control

Three scratch-copied drivers were compiled at `-O0 -std=c++17` with warnings as errors against isolated copies of the normal adapter and core libraries. All clean controls passed. A scratch-only helper mutation returned zero when an allocation failed, in both normal-return and exception paths while retaining successful calibration. All three drivers rejected their first injected failure. Restoring the helper byte-for-byte, rebuilding and rerunning returned them to passing with baseline-identical logs. This checks detection of incorrect failure reporting at the first exercised offset, not every offset or production rollback mutation sensitivity. No production parser, reader or writer body was changed.

The scratch mutation diff SHA-256 is `f28f0ce38e706a5ae1f94b766ca73e76dcc4e121138b97933ddbc96246c8892f`. Associative dependency, TABLECONTENT and DATALINK mutant logs hash respectively to `eee4a376b8a9817567ed8de09bffcfdb12cc94ee5cd3b207d61246725b828130`, `904d763483c317fb69b6d99c0ebb086fc4a8793a20dd14055f35a68426bd62fe`, and `b91ae39e56a3a01cf11aa8e61c7c5b60501605ebd20b83c4b04b4d027dd9e58d`. Scratch artifacts may disappear.

The three targets rebuilt successfully and their CTests passed 3/3 Release and 3/3 ASan against the stable pre-TABLESTYLE adapter source. The later TABLESTYLE source edit occurred after these binaries were built, so these runs alone do not establish exact-head coverage.

After the TABLESTYLE split, both adapter objects were rebuilt and all three fixture executables relinked; the same registered CTests passed 3/3 in Release and 3/3 in ASan. The TABLESTYLE part was stable during the rerun, SHA-256 `188c92411720f17c7a0f516990e2a0dc8bc00801f2d7318ff42100139455233a`; the normal and ASan adapter objects were both newer than that source edit.
