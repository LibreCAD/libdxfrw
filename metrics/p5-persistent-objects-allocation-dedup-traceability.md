# P5.4 persistent OBJECTS allocation-helper traceability

## Scope and retained controls

Commit `77cc3f00d` moves duplicate allocation state, `AllocationFailure` scope and global new/delete overloads from 12 standalone test drivers to `tests/support/objects_allocation_failure.h`. The prior state, scope and operator bodies in all 12 drivers match the shared definitions after whitespace normalization. Eleven complete parent sources reconstruct byte-for-byte after replacing the new include with their original blocks; the associative-dependency source also reconstructs exactly when its intervening `DependencyProfile` enum is left in place. At audit head `683cc4c13`, the 12 drivers and helper remained unchanged from the consolidation commit. No CTest or per-driver assertion was deleted.

Unlike `one_shot_allocation_failure.h`, this tracker **continues to fail** allocations while its counter is zero; the `AllocationFailure` destructor disarms it. Each executable has its own counter and failed-allocation total. The separate retained checks calibrate allocation offsets and verify the source model and/or destination or writing context, followed by a corrected retry and typed/readback checks where applicable.

| Retained registered CTest | Retained generated profiles |
|---|---|
| `libdxfrw_associative_dependency_allocation_retry` | Base, value, integer-value and geometry dependency records; AC1024 ASCII/binary. |
| `libdxfrw_associative_geometry_graph_allocation_retry` | AC1024 associative geometry graph; ASCII/binary. |
| `libdxfrw_datalink_objects_allocation_retry` | AC1021/1024/1027/1032; ASCII/binary. |
| `libdxfrw_dictionary_default_objects_allocation_retry` | AC1014/1015/1018/1021/1024/1027/1032 typed path; raw path additionally at AC1027; ASCII/binary. |
| `libdxfrw_dimassoc_dxf_allocation_rollback_retry` | DIMASSOC direct writer, AC1018/1021/1024/1027/1032; ASCII/binary. |
| `libdxfrw_material_objects_allocation_retry` | AC1015/1018/1021/1024/1027/1032; ASCII/binary, plus AC1014 down-save refusal. |
| `libdxfrw_plotsettings_objects_allocation_retry` | AC1015/1018/1021/1024/1027/1032; ASCII/binary. |
| `libdxfrw_rastervariables_objects_allocation_retry` | AC1018/1021/1024/1027/1032; generated source and ASCII/binary destinations. |
| `libdxfrw_scale_objects_allocation_retry` | AC1014/1015/1018/1021/1024/1027/1032; ASCII/binary. |
| `libdxfrw_sunstudy_objects_allocation_retry` | Generated SUNSTUDY graphs for AC1024/1027/1032; ASCII/binary through the registered harness. |
| `libdxfrw_tablecontent_objects_allocation_retry` | AC1021/1024/1027/1032; ASCII/binary, with a separate direct-encoder control. |
| `libdxfrw_wipeoutvariables_objects_allocation_retry` | AC1018/1021/1024/1027/1032; generated source and ASCII/binary destinations. |

These are local generated controls, not independent producer evidence. A generic failure-mode mutation does not establish every row or downstream object family.

## Validation and mutation limits

The surviving historical shared normal and ASan/UBSan CTest logs show 11/12 passing (SHA-256 `cef91131e6da7f5638b70a8a520838954537f774e323e54f40ff62fe2cc40157` and `f00bede51236004cd2dabf78dd697e6e7c534b747ba20d2f5a362ee82f3fe862`). DICTIONARYWDFLT fails in allocation calibration/readback; both the earlier original-source baseline and refactored-source comparison report that failure (SHA-256 `f8b9146beb574f1e67c83add1981ae40e20dce287a09245936079213321fdb8f` and `b45032a2c70752f6e32eca99244cd4afade71e515f36829a747e9b2fbeaf3390`). This is not a passing profile. The historical failed-publication mutant log (SHA-256 `cebea310f4d0e793092548d31bb3039f704872599918097da4aeae65ba20f42b`) shows SCALE fail at an injected rollback assertion, while MATERIAL fails earlier in its AC1014 down-save refusal guard. Its exact mutation patch and a corresponding post-restoration CTest log were not found in inspected artifacts.

A new fixture-only control used the MATERIAL and SCALE drivers at `77cc3f00d`, compiled `-O0 -std=c++17` against an existing isolated normal adapter and core library. Both clean controls passed their 12 and 14 version/encoding rows. In scratch copies, after offset 0 produced a refused write and the callback reported at least one failed allocation, the fixture corrupted the destination. Both suites then failed their retained allocation rollback assertion; MATERIAL had already passed its earlier AC1014 guard. Restoring and rebuilding both drivers returned them to passing with baseline-identical logs. No production parser, reader or writer changed. This provides direct first-offset evidence for those two suites only, not all 12 users, every offset, or production publication mutation coverage.

The scratch mutation diff has SHA-256 `e2d36c9d9950f1e5d0465fbeb7cb0c76a3a64fd5291f05dd1fbaed3f57c07e6e`; MATERIAL and SCALE mutant logs hash to `f63932c37c4fad6093895d415dc20229ad93238179888e93a7d8c758b016eeab` and `559b9a944f3455a30705f9a53dc5aae7d620c4077b3d45d1fc26eee87962d6b9`. Scratch artifacts may disappear.
