# P5.4 binary read allocation fixture traceability

## Scope and preserved controls

An exact-function scan found the same binary `readBytes` helper in the FIELD/FIELDLIST, EVALUATIONGRAPH, TABLEGEOMETRY and ATTRIB allocation drivers as in the previously shared table allocation I/O fixture. The byte reader now resides in `tests/support/binary_read_fixture.h`; `tests/support/table_allocation_io_fixture.h` re-exports it, preserving its existing seven table users. The four added drivers replace byte-identical local bodies with aliases; reversing these and their includes reconstructs each entire original driver byte-for-byte. Opening in binary mode, failure handling, iterator assignment and stream error return remain unchanged. The table version map and all per-test allocation trackers remain separate.

| Retained CTest | Generated profile |
|---|---|
| `libdxfrw_field_objects_allocation` | FIELD/FIELDLIST, AC1018/1021/1024/1027/1032, ASCII and binary. |
| `libdxfrw_evaluation_graph_objects_allocation` | EVALUATIONGRAPH, AC1021/1024/1027/1032, ASCII and binary. |
| `libdxfrw_tablegeometry_objects_allocation` | TABLEGEOMETRY, AC1021/1024/1027/1032, ASCII and binary. |
| `libdxfrw_attrib_version_allocation` | ATTRIB writer revision matrix, allocation rollback and retry plus separate direct-write controls. |

Their calibration, injected offsets, source/destination checks and retry/readback remain local. Seven table users and their profiles are documented in `p5-table-allocation-io-fixture-traceability.md` and `p5-table-allocation-io-extended-traceability.md`; the prior tracked-allocation map is `p5-tracked2-allocation-dedup-traceability.md`. Locally generated fixtures are not independent producer DWG qualification.

## Fixture-only negative control

Four scratch-copied drivers compiled at `-O0 -std=c++17` with warnings as errors against isolated normal adapter and core libraries passed clean. A scratch-only shared-reader mutation flipped the first returned sentinel byte only after the allocation tracker reported failure; all four drivers rejected the resulting rollback read. A separate ATTRIB scratch diagnostic confirmed this occurred after its earlier ownerless direct-refusal guard and after a failed allocation. Restoring the helper byte-for-byte, rebuilding and rerunning passed all four with baseline-identical output. This exercises an observed failure-offset rollback check; it does not prove every offset or production rollback mutation sensitivity.

The scratch mutation diff SHA-256 is `8ac59348da70fe588dc573c1d14f6e0f87c3696c9916bbe9a1b1daa3954125ea`. FIELD, EVALUATIONGRAPH, TABLEGEOMETRY and ATTRIB mutant logs hash respectively to `d90eb26d598457bc5ac497eff617b749c6a1b6c56f29e146a132a5c3d474dc8d`, `d50070fe7ab9234687a4ca389987b4c777244f5c167b5afcd228af2d487e0914`, `a6f5d2bf5e59db0b9e00d7086f5d1d7d4312ed248fe77d8294ae079c28494573`, and `213fcf7c244ed046d3171358420c6150e56645f1956e59185bdfb571341329dc`. The ATTRIB diagnostic mutant log hashes to `3ad121db204f362e4411b9efe8174ff49bf3d124acc83d4c0faea343caa0e426`. Scratch artifacts may disappear.

All eleven registered targets rebuilt successfully; the seven table and four tracked allocation CTests passed 11/11 in Release and 11/11 in ASan.
