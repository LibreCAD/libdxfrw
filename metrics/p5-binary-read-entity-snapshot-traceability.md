# P5.4 entity and snapshot binary-read fixture traceability

## Scope and preserved controls

An exact-function scan found the same binary `readBytes` body in the 3D entity revision-matrix, DATATABLE and LIGHTLIST fixture drivers. They now use `tests/support/binary_read_fixture.h`. Each former body is byte-identical to the shared reader after removing LIGHTLIST's local `static` modifier; reversing each include and alias reconstructs each entire original source byte-for-byte. The binary stream open, byte assignment and error return remain unchanged. The 3D driver retains its tracked allocator, while DATATABLE and LIGHTLIST retain their distinct one-shot allocators and all generated, refusal, snapshot and physical-selector code.

| Retained CTest | Generated profiles |
|---|---|
| `libdxfrw_3d_entity_version_allocation` | Per-entity release gates and ASCII/binary allocation/refusal profiles spanning AC1009 through AC1032, including 3DFACE, LINE, SOLID, TRACE, POINT, CIRCLE, ARC, ELLIPSE, text, SHAPE, SECTIONOBJECT and point-cloud families. |
| `libdxfrw_dxf_datatable_read` | Typed/raw DATATABLE controls and allocation rollback/retry across AC1014/1015/1018/1021/1024/1027/1032, ASCII and binary. |
| `libdxfrw_dxf_lightlist_resolver_snapshot` | AC1027 ASCII/binary resolver snapshot and allocation rollback/retry, plus independent owner/reference/refusal controls. |

The prior tracker maps are `p5-tracked1-allocation-dedup-traceability.md` and `p5-datatable-lightlist-one-shot-fixture-traceability.md`. These local generated controls do not establish independent producer DWG qualification.

## Fixture-only negative control

Scratch-copied drivers compiled at `-O0 -std=c++17` with warnings as errors against isolated normal adapter/core libraries passed clean. A scratch-only binary-reader mutation flipped the first returned prior-destination byte. It was gated on `allocationFailed` for the 3D fixture and the one-shot failure counter for DATATABLE/LIGHTLIST. All three rejected their resulting rollback reads: the 3D suite reported the 3DFACE transaction, DATATABLE reported AC1014 ASCII offset 0 with `written=0`, `emitted=0`, `reached=1`, and LIGHTLIST reported its allocation rollback failure. The one-shot counter is cumulative, so it does not by itself prove a current offset; the retained checks require the current exporter to report the injected failure before reading the destination. Restoring the reader byte-for-byte, rebuilding and rerunning passed all three with baseline-identical output. This checks exercised rollback reads, not every allocation offset, physical witness or production rollback mutation sensitivity. No production parser, reader or writer changed.

The scratch mutation diff SHA-256 is `90362aa4b8f36b1501d8d40a4991c7e43fe91a27374b38f451a43f027ae1cc7a`. The 3D, DATATABLE and LIGHTLIST mutant logs hash respectively to `1a5acd6e58e6e478398296d1f479f4c4396c0b0a99dac2fce2a5411691ed5c2b`, `f0f9e023b3f738456c087d70e740db74a217f04297ee325b5ec20406f310b8d2`, and `625d5b5e52e688ca40866a02f69cd7c159cfba9a0937c6871300f16ccdd37833`. Scratch artifacts may disappear.

The three registered targets rebuilt successfully; their CTests passed 3/3 in Release and 3/3 in ASan.
