# P5.4 additional tracked allocation binary-read fixture traceability

## Scope and preserved controls

An exact-function scan identified the same binary `readBytes` body in four more tracked-allocation fixtures. BLOCKREPRESENTATION, MLEADERSTYLE, PROXY_ENTITY object-ID and SUN owner-override drivers now use `tests/support/binary_read_fixture.h`. Their previous bodies are byte-identical to the shared reader; reversing each include and alias reconstructs the complete original driver byte-for-byte. The binary open, iterator assignment and stream error result remain the same. Allocation arming, disarming and every profile-specific source/destination, refusal and retry check remain local and unchanged.

| Retained CTest | Generated version and encoding profiles |
|---|---|
| `libdxfrw_blockrepresentation_objects_allocation` | AC1024 ASCII/binary and unsupported-version refusal. |
| `libdxfrw_mleaderstyle_objects_allocation` | AC1021/1024/1027/1032 ASCII/binary and AC1018 refusal. |
| `libdxfrw_proxy_entity_object_id_allocation` | AC1018/1021/1024/1027/1032 ASCII/binary. |
| `libdxfrw_sun_owner_override_allocation` | AC1021/1024/1027/1032 ASCII/binary. |

The earlier tracked-state consolidation is mapped in `p5-tracked1-allocation-dedup-traceability.md`; earlier shared-reader users are documented in `p5-binary-read-allocation-fixture-traceability.md`. Generated fixtures do not independently qualify a producer's DWG format.

## Fixture-only negative control

Four scratch-copied drivers compiled at `-O0 -std=c++17` with warnings as errors against isolated normal adapter and core libraries passed. A scratch-only shared-reader mutation flipped the first returned destination byte only after the allocation tracker reported a failure. All four rejected the resulting rollback read. MLEADERSTYLE exits silently, so a separate scratch-only diagnostic confirmed its failing run reached a destination read after a failed allocation. Restoring the helper byte-for-byte, rebuilding and rerunning passed all four with baseline-identical output. This checks an exercised rollback read, not every allocation offset or production rollback mutation sensitivity. No production parser, reader or writer was changed.

The scratch mutation diff SHA-256 is `e469e882f7ea3b39a12cc2cb9b6d704c19642f5d5ad6429cfea4144fc3da2982`. BLOCKREPRESENTATION, MLEADERSTYLE, PROXY_ENTITY and SUN mutant logs hash respectively to `76bda8a044ff0cc4a68053325c2da5240a61c937acc265bb65a7fd74620adbbd`, `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`, `5d06ac8f4352bad201f09b4acc346189eb011d9840f3cd5d1eb4b813722df328`, and `181146c3fc3ab358563c052f023993846634d2db38d72737562c1e5571297270`. The MLEADERSTYLE diagnostic mutant log hashes to `6ee48ffb9eb7fa921b187ec650aded40f41c5a4ccd0c1b9f7c622b072cb68e82`. Scratch artifacts may disappear.

All four registered targets rebuilt successfully and their CTests passed 4/4 in Release and 4/4 in ASan.
