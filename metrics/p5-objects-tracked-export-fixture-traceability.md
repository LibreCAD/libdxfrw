# P5.4 tracked OBJECTS export fixture traceability

## Scope and preserved controls

A 25-normalized-line duplicate-window scan found three identical allocation-tracking `dx_iface::writeObjects` fixture subclasses in the MATERIAL, PLOTSETTINGS and associative geometry graph allocation drivers. Their complete original class bodies are byte-identical after substituting the class name; they now use aliases for `ObjectsTrackedExport` in `tests/support/objects_tracked_export_fixture.h`. Substituting each original class name and reversing the include and alias edits reconstructs each entire prior driver byte-for-byte. The existing persistent allocation state and operators in `objects_allocation_failure.h` remain unchanged. The callback's disarmed path, allocation scope, failed-allocation accounting, normal return and exception rethrow are retained exactly.

| Retained CTest | Generated profiles and checks |
|---|---|
| `libdxfrw_material_objects_allocation_retry` | AC1015/1018/1021/1024/1027/1032, ASCII/binary; AC1014 down-save refusal, calibrated offsets, destination/source preservation and retry/readback. |
| `libdxfrw_plotsettings_objects_allocation_retry` | AC1015/1018/1021/1024/1027/1032, ASCII/binary; calibrated offsets, destination/source graph preservation and retry/readback. |
| `libdxfrw_associative_geometry_graph_allocation_retry` | AC1024 rooted geometry dependency graph, ASCII/binary; calibrated offsets, destination/source graph preservation and retry/readback. |

These are generated controls and do not independently qualify producer DWG wire formats. The earlier persistent-state consolidation and additional coverage limitations are documented in `p5-persistent-objects-allocation-dedup-traceability.md`.

## Fixture-only negative control

All three copied drivers were compiled with `-O0 -std=c++17` and warnings as errors against an isolated copy of the normal adapter and libraries. The unchanged shared fixture passed all three. A scratch-only change replaced the failed-allocation count reported by both the normal-return and exception paths with zero, leaving the successful calibration count untouched. Each suite then rejected the first injected failure as missed or a rollback assertion failure. Restoring the fixture byte-for-byte, rebuilding and rerunning returned all three to passing, with baseline-identical logs. This establishes that the retained suites observe the shared helper's failed-injection reporting at the first exercised offset; it does not establish every offset, every object profile, or production rollback mutation coverage. No production parser, reader or writer was modified.

The scratch patch SHA-256 is `ee0c752ccd41608491d79516135f87c7c8d3f6dff0b1480608001fa8f6a32244`. The MATERIAL, PLOTSETTINGS and associative geometry mutant logs hash respectively to `8a8396f179f64fcebacede9bd9e670fefb0541a0e63e70e6af78f80bf6ca0023`, `43be88f54db44979b6837c2adb1cdc34d5cbf2eec313e0903635aedc29e5b206`, and `f16895a47e6115dcf780798de56eefdafa8a5dfd15835b7d6db5a48c72ea3190`. Scratch artifacts may disappear.

The three registered targets rebuilt successfully, and their CTests passed 3/3 in Release and 3/3 in ASan after extraction.
