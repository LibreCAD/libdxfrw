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

## DICTIONARYWDFLT calibration follow-up

The historical failure remains part of the record above. Reproducing the unchanged driver against a pre-DetailViewStyle adapter snapshot showed that the AC1014 typed ASCII/binary rows completed, then the first AC1015 calibration returned false before OBJECTS emission. Strict `prepareDxfLayerPlot` requires qualified original, CLASS, body and LAYER evidence for a cross-version plot graph. The fixture generated an AC1027 graph without that evidence and then requested AC1015 output; its expectation of a successful cross-version export therefore did not match the current strict source profile. Existing legacy-plot tests exercise separately qualified cross-version sources and refusal of unqualified sources.

The fixture now separately checks that this particular AC1027-to-AC1015 strict export is refused for both encodings without an OBJECTS callback, destination replacement, or source-model change. It generates and imports a same-version source for each AC1015/1018/1021/1024/1027/1032 target rather than altering an imported source version. The existing AC1014-specific source remains, as do typed and raw path selection, calibration, each allocation-offset failure, sentinel and source checks, same-adapter retry and graph readback. This explicitly narrows the original assumed cross-version success coverage; it does not establish general conversion support. The generated source is an encoder/adapter control, not independent producer evidence.

With the updated tracked driver, the registered `libdxfrw_dictionary_default_objects_allocation_retry` CTest passed in both shared Release and ASan/UBSan builds. An isolated normal `-O0` scratch copy against the earlier adapter snapshot completed all 16 profile/encoding rows: AC1014 typed ASCII/binary each reached 17 offsets; AC1015 through AC1032 typed ASCII/binary reached 12/11 offsets per version; AC1027 raw ASCII/binary reached 25/24 offsets. A fixture-only negative control corrupted the destination after the first observed allocation-refused write; the suite failed its retained `injected failure changed destination or source graph` assertion. The unmodified scratch candidate then passed all 16 rows again. This negative control proves sensitivity at that first reached offset only, not every offset or a mutation of production publication logic. The scratch candidate predates only the final source-version selection/readability cleanup, and the registered tests cover the final tracked driver.

The pre-DetailViewStyle adapter object SHA-256 was `b84560964be583a5573dfd9cedbd0b5631b22ccd5709d224d543f6cd0b747a05`. The fixture mutation diff and its log SHA-256 values were `2a193098d6d189e47609b56227fc30556081a17ff34752d89ae13ac6ab0c1f1c` and `54c030b86d8a3d55e123fce1e55f80c900c628980c6173cc36b12e8c86cd5648`; the passing restored scratch log was `778ed3f2a73c7b9ec6d55482354484530c21596ea78f8dfef5cd2469b5e39594`. Scratch artifacts may disappear.
