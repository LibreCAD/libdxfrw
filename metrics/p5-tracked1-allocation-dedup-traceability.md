# P5.4 tracked allocation-helper traceability

## Scope and retained controls

Commit `d32c0fee9` consolidates allocation state, tracking/arming functions and global new/delete overloads from 11 standalone drivers into `tests/support/tracked_allocation_failure.h`. Their prior state blocks match the shared block after whitespace normalization; operator bodies also match after treating the equivalent `0`/`0u` and `1`/`1u` zero-size-allocation literals alike. Restoring each driver's original state and operator blocks in place of the new include reconstructs each complete parent source byte-for-byte, including the two cases with pre-existing constants before the state block. At audit head `683cc4c13`, the helper and 11 drivers remained unchanged from the commit. Their CTest registrations and distinct case checks remain.

| Retained registered CTest | Retained generated profiles |
|---|---|
| `libdxfrw_associative_network_objects_allocation_retry` | AC1024 associative network, ASCII/binary. |
| `libdxfrw_blockrepresentation_objects_allocation` | AC1024 ASCII/binary and refusal of other unsupported target versions. |
| `libdxfrw_dbcolor_objects_allocation_retry` | AC1021/1024/1027/1032, ASCII/binary. |
| `libdxfrw_3d_entity_version_allocation` | Per-entity release gates and ASCII/binary allocation/refusal profiles spanning AC1009 through AC1032, including 3DFACE, LINE variants, SOLID, TRACE, POINT, CIRCLE, ARC, ELLIPSE, text, SHAPE, SECTIONOBJECT and point-cloud families. |
| `libdxfrw_dxf_cellstylemap_allocation` | AC1021/1024/1027/1032 ASCII/binary; style 101 and style 4 where supported. |
| `libdxfrw_dxf_tablestyle_allocation` | AC1021/1032 basic and AC1024/1027/1032 rich profiles, ASCII/binary. |
| `libdxfrw_mleaderstyle_objects_allocation` | AC1021/1024/1027/1032 ASCII/binary and AC1018 refusal. |
| `libdxfrw_proxy_entity_object_id_allocation` | AC1018/1021/1024/1027/1032 ASCII/binary. |
| `libdxfrw_raw_object_string_override_allocation` | Plain, string-override and string/int32-override XRECORD modes across AC1014/1015/1018/1021/1024/1027/1032, ASCII/binary, with independent override refusal controls. |
| `libdxfrw_sun_owner_override_allocation` | AC1021/1024/1027/1032 ASCII/binary. |
| `libdxfrw_underlay_objects_allocation_retry` | AC1021/1024/1027/1032 ASCII/binary underlay profiles. |

The shared state remains per executable, counts reached allocation attempts while tracking, sets the failure flag and disarms that failure once triggered. Each driver retains calibration and its own injected-offset, source/destination or context rollback, retry and readback checks. These generated local cases are not independent producer evidence.

## Validation and mutation limits

Surviving historical baseline, shared-normal and ASan/UBSan CTest logs show 11/11 passing (SHA-256 `3bd6f5358f9c1333070ce4868d1b24d4535c00e3154688dd5415f3cb54b78b7a`, `c8ca38120b97acaa1a2b7e8706804cb7f7ef42634cdf458e878530da5df84629` and `008fa430ada44da0944b72c744b05c79f20c9f6e54e2ee3816a1348ddee8dcd3`). The historical failed-publication mutant log (SHA-256 `33966c10965bb8567c5fe7aa5bd386b61245c33e07dbc57f9d981087d3171d27`) shows DBCOLOR fail at its injected rollback check and MLEADERSTYLE fail without a diagnostic. The precise historical patch and post-restoration CTest output were not found in inspected artifacts; the recorded restored pass remains attributed to the plan checkpoint. The silent MLEADERSTYLE failure alone does not locate its assertion.

A new fixture-only control used the DBCOLOR and MLEADERSTYLE drivers at `d32c0fee9`, compiled `-O0 -std=c++17` against an existing isolated normal adapter and core library. Both clean controls passed their eight version/encoding rows. In scratch copies, immediately after the first injected failure was confirmed (`offset == 0`, `allocationFailed`, and `reached == offset + 1`), the fixture corrupted the destination. DBCOLOR diagnosed destination rollback; MLEADERSTYLE exited at its retained allocation-sweep check immediately after the injected corruption. Restoring source, rebuilding and rerunning returned both to passing with baseline-identical logs. No production parser, reader or writer changed. The new mutation directly covers those two selected first offsets, not every offset or all 11 suites and not production publication itself.

The scratch mutation diff has SHA-256 `43ecfb67305bd4c1b567bde34540b3eebac948cfd4233acaf487bd41ba4762e0`; DBCOLOR and MLEADERSTYLE mutant logs hash to `d2bb0a56c0e286cb39ed5553bba389ddb6b72e0a288969898e70f589f4b94ead` and `4cd28fd979008dd6997874421605e5cb3737e5155b339016e94aeae878b21460`. Scratch artifacts may disappear.
