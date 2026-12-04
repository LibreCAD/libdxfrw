# C4.1.s01 selected AC1024 source and frame inventory

**Status: the one-source input and owner inventory is complete.** The selected file is a locally generated AC1024 drawing. This closes the inventory for that exact input only; it does not qualify an independent CAD producer, complete C2/C3 graph closure, output support or a native CAD workflow.

## Pinned source and reader

- Source: `/private/tmp/pr106-c4-same-source-output/layer-binding-1186777466218583/selected-block-record.dwg`, 180,019 bytes, SHA-256 `5c3449a34995b10dab8d60bb4b16a439f48c3885c9e5c4824583d8470b416f6a` (AC1024). The test writer generated it locally; it is not an independent producer drawing.
- Generator and test owner: repository commit `80bcb0ac8f3e5386da21e0296f9ea8bd3ebe4ec4`, tree `7610b6f3f7d2a547bea618f350841e47f1018f22`; `tests/dwg_ac1024_layer_binding_tests.cpp`, patched-source SHA-256 `c17bd520cfe247e992aa4c5197393855c320d7060ac9ec499501fe8462785af2`. The only worktree change in that scratch checkout is the test file. Its 35-line test-only patch has SHA-256 `da7b5d951c3027d464e1c06d5398a668f3e19083d11bd388014a48bf6dce47fc`.
- Consumer test executable: SHA-256 `4724b3eb73e4f397383abdcb45fecb5f56b06cba8c0ed86b1441f24635275810`. The recorded selected CTests passed 2/2 and the same-source `--keep` invocation passed. This is prior recorded test evidence; it was not rerun here.
- For a fresh trace on 2026-12-04, I built `dwg2dxf` from that pinned production source with CMake Release and `/usr/bin/c++`. The resulting binary SHA-256 is `cb33a276a35c5e0638a4c1f05ac2d0fbc1a89aef193ef842c6fb799a7a2124f3`. It read the exact input, exited 0 and produced a DXF (SHA-256 `a50d1c96147aa446182552fc6796cbe066c9ea60bd3f7637e32308a8bac1e8f4`). The output hash is recorded for identity only; no independent output readback is claimed.
- [Evidence archive](c4-1-ac1024-frame-inventory-evidence-2026-12-04.tar.gz), SHA-256 `b47b9180e83960fc132644f5ea815a31fedea1b32354116d44eacabf29eba828`, contains the complete debug trace, LibreDWG peer JSON/trace, commands and member checksums. It excludes DWG/DXF payloads and compiled binaries.

## Physical section and frame census

The exact `dwg2dxf -d` trace records the AC1024 `AcDb:Header` page at physical file address `0x246e0` and the `AcDb:AcDbObjects` page at `0x240`. The HEADER envelope is 508 bytes: its 470-byte declared data ends at byte 490, the trailer ends at 508, and unclaimed bytes are zero. The parsed HEADER binds `$CLAYER` to `0x12`, `$CMATERIAL` to `0x35`, the named-object dictionary to `0x0c`, and the `ACAD_GROUP` dictionary to `0x0d`.

The handle section page is at physical address `0xea80`. Its 84-byte object map contains 32 entries; the recorded map CRC8 values match (`51558`). Reader trace entries give cumulative logical locations within `AcDb:AcDbObjects`, numeric object type codes and body bit counts. A LibreDWG 0.14 decode independently reports 32 objects. For all 32, the handle set and numeric type code match the trace:

| Handle | Object-map location | Type code | Body bits |
|---|---:|---:|---:|
| `0x1` | 1542 | 48 | 64 |
| `0x2` | 131 | 50 | 72 |
| `0x3` | 183 | 52 | 72 |
| `0x5` | 4 | 56 | 42 |
| `0x6` | 247 | 60 | 64 |
| `0x7` | 262 | 62 | 64 |
| `0x8` | 277 | 64 | 72 |
| `0x9` | 472 | 66 | 72 |
| `0xA` | 517 | 68 | 80 |
| `0xC` | 824 | 42 | 816 |
| `0xD` | 938 | 42 | 52 |
| `0xF` | 23 | 57 | 208 |
| `0x10` | 57 | 57 | 208 |
| `0x11` | 91 | 57 | 256 |
| `0x12` | 149 | 51 | 160 |
| `0x13` | 201 | 53 | 304 |
| `0x14` | 490 | 67 | 152 |
| `0x15` | 536 | 69 | 1120 |
| `0x16` | 295 | 65 | 1312 |
| `0x17` | 1437 | 49 | 298 |
| `0x18` | 1491 | 49 | 290 |
| `0x1B` | 692 | 4 | 304 |
| `0x1C` | 738 | 5 | 96 |
| `0x1D` | 758 | 4 | 304 |
| `0x1E` | 804 | 5 | 96 |
| `0x30` | 1381 | 513 | 208 |
| `0x31` | 1420 | 80 | 64 |
| `0x32` | 1004 | 42 | 480 |
| `0x33` | 1077 | 505 | 744 |
| `0x34` | 1179 | 505 | 744 |
| `0x35` | 1281 | 505 | 728 |
| `0x36` | 952 | 19 | 329 |

## Selected relationships and explicit residuals

- The LAYER control is `0x02` and lists layer `0x12`; it agrees with HEADER `$CLAYER`. LTYPE control `0x05` and all three LTYPE handles are mapped. Keep the special-slot ordering conflict with ODA §20.4.57 open.
- BLOCK_RECORD control `0x01` lists model `0x17` and paper `0x18`. The same-source test observes LINE `0x36` in the model record. The source line is on layer `0x12`, starts at `(1,2,0)` and ends at `(4,5,0)`.
- The model and paper BLOCK_HEADER bodies are 298 and 290 bits. Their six suffix bits remain unclassified; the independent peer also reports missing handle streams for both. Keep the block-tail interpretation open.
- The root dictionary `0x0c` has `ACAD_GROUP` → `0x0d`; dictionary `0x0d` is empty and the source contains no GROUP object. VIEW control `0x06` and UCS control `0x07` are present with no member objects.
- Three class-505 MATERIAL records are mapped at `0x33`, `0x34` and `0x35`; HEADER `$CMATERIAL` targets `0x35`.

These observations provide the named source, generator, reader, selected graph owners and an inventory entry for every object-map handle. The unknown tails, LTYPE disagreement, source provenance, C2/C3 graph closure, strict output, independent output readback and native operations remain separate open gates. See the [original partial census](c4-1-ac1024-generated-source-partial-census-2026-12-03.md) and the [same-source graph evidence archive](c4-1-ac1024-same-source-graph-evidence-2026-12-03.tar.gz) for the selected consumer run.
