# P5.4 style and raw-object binary-read fixture traceability

## Scope and preserved controls

An exact-function scan found the shared binary `readBytes` body in the TABLESTYLE, CELLSTYLEMAP and raw XRECORD string-override allocation drivers. They now use `tests/support/binary_read_fixture.h`. Each prior body is byte-identical to the shared reader; reversing the include and alias reconstructs the entire original driver exactly. Binary opening, byte assignment and stream error behavior remain unchanged, as do each driver's independent allocation tracker, versioned source/target fixture, refusal, rollback, retry and readback checks.

| Retained CTest | Generated profiles |
|---|---|
| `libdxfrw_dxf_tablestyle_allocation` | AC1021/1032 basic and AC1024/1027/1032 rich profiles, ASCII and binary. |
| `libdxfrw_dxf_cellstylemap_allocation` | AC1021/1024/1027/1032, ASCII and binary; style 101 and style 4 where supported. |
| `libdxfrw_raw_object_string_override_allocation` | Plain, string override and string/int32 override XRECORD modes across AC1014/1015/1018/1021/1024/1027/1032, ASCII and binary, plus independent override refusal controls. |

The earlier allocation-state and shared-reader consolidations are documented in `p5-tracked1-allocation-dedup-traceability.md` and `p5-binary-read-allocation-fixture-traceability.md`. These generated fixtures do not independently qualify a producer's DWG format.

## Fixture-only negative control

Three scratch-copied drivers compiled at `-O0 -std=c++17` with warnings as errors against isolated normal adapter and core libraries passed clean. A scratch-only reader mutation flipped the first returned destination byte only after the allocation tracker reported failure. All three rejected the resulting readback; TABLESTYLE and raw XRECORD reported their rollback failure directly. CELLSTYLEMAP exits silently, so a separate scratch-only diagnostic confirmed its failing run reached a destination read after a failed allocation. Restoring the helper byte-for-byte, rebuilding and rerunning returned all three to passing with baseline-identical output. This checks an exercised rollback read, not every allocation offset or production rollback mutation sensitivity. No production parser, reader or writer was changed.

The scratch mutation diff SHA-256 is `50ae48e5ce8c65534529e89a801adf497b61b659ef1f9720eee9cfb9dc3223e6`. TABLESTYLE, CELLSTYLEMAP and raw XRECORD mutant logs hash respectively to `15ed2173efd2d1168cbe75cd73d471db6d4cf3f844f74bda710cd0a4becfdaad`, `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`, and `2ce6e4e1cdad1920344d2d3e748c52760aab9132b1633f7d957705d0cad5333b`. The CELLSTYLEMAP diagnostic mutant log hashes to `6ee48ffb9eb7fa921b187ec650aded40f41c5a4ccd0c1b9f7c622b072cb68e82`. Scratch artifacts may disappear.

The three registered targets rebuilt successfully; their CTests passed 3/3 in Release and 3/3 in ASan.
