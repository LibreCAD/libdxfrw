# ISO named-block LINE: bounded physical source evidence

This receipt covers the selected AC1024 source-evidence slice, without changing production admission. It does not establish an immutable production LINE witness or staged DXF identity. The LWPOLYLINE XDATA 1005 target `0x54B`, LINE/EED witness, staged BLOCKS inspection, combined strict-output and native gates remain open. Strict export of the complete drawing still refuses at LAYER.

## Source, frames and peer

The local untracked source `/Users/dli/doc/dwg/title_block-iso.dwg` has SHA-256 `b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2`; its producer is unknown. The implementation tree `src`, `dwg2dxf`, `tests` at `c635d5e540e109c3750942919cd432cb0edbaa46` is identical to integrated candidate `f347e5766bd94f28b6b5a5e5735d448969f8658d`. The diagnostic executable was built from the former with only the adjacent print-only source patch, SHA-256 `333e2ec90f484a2d85b6ebba59794ff7ec75c0ec2262d4a09115df5db1035a04`; its binary SHA-256 is `6aaaa9f3064d72776dd8230c15b24b711388968c5ee25fdb667f001936511b99`. This patch does not enter production.

In one source read it captured the frame bodies **after** `DwgObjectFrame::readAt` accepted their stored CRC, as well as the selected parsed LINE and the previously captured 13 graph frames. The diagnostic trace `/private/tmp/iso-named-line-source-trace2.log` has SHA-256 `917a22813a161d3306e1a396e6359206b790cb7d62dfa5459bfa144cf6c20004`; the strict CLI exited 1 at the LAYER stage. Frame offsets below are logical decompressed object-section offsets, not raw file offsets. Handle bits include padding. `sha256(body)` and these widths are pinned and checked by the verifier.

| Source handle | Record | Map ordinal | Offset | Body bytes | Handle bits | Peer stored/calculated CRC |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| 0x01 | BLOCK_CONTROL | 0 | 4 | 22 | 134 | 70C1 / 70C1 |
| 0x04 | LAYER | 3 | 45041 | 30 | 102 | 8B57 / 8B57 |
| 0x10 | LAYER_CONTROL | 15 | 142 | 12 | 54 | 88FD / 88FD |
| 0x1B | APPID_CONTROL | 24 | 232 | 29 | 190 | FDAC / FDAC |
| 0x127 | BLOCK_HEADER | 110 | 5304 | 2634 | 2912 | F436 / F436 |
| 0x1FB | APPID | 116 | 267 | 45 | 28 | 7362 / 7362 |
| 0x2159 | LINE | 253 | 48130 | 61 | 45 | 0CBF / 0CBF |

The separately decoded LibreDWG 0.14 source JSON `/private/tmp/codec-title-iso.json` SHA-256 `450b086f16867b618eaf586ab897138a750d91dfe9dd2b982448bcfb8eed79f0` and its `-v9` source trace `/private/tmp/iso-line-peer-v9.log` SHA-256 `2cc2c70809b2d100f0859c25d749cfebd636fa892ce0dfd755ffe7b4d354c3d8` are from the same drawing. The verifier requires both library and peer ordered 501-entry maps to agree, validates each selected source ordinal and location, and checks the independent peer's stored/calculated CRC at each selected location. The library frame CRC and independent peer CRC each check their own decompressed source; the verifier does not independently implement DWG page decompression or recompute the CRC from captured envelope bytes.

The local Open Design Specification for .dwg files v5.4.1 SHA-256 `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7` supplies the framing, common entity/object and handle rules, §§20.4.21, 20.4.51–54, 20.4.65–66 and §28. Captured bytes are independently walked by `verify_iso_named_line_source.py`, rather than trusting the typed parser alone.

## Physical and typed observations

* The LINE physical owner token is role 4, length 2, target 0x127; the layer token is role 5, length 1, target 0x04. Its sole EED application token is role 5, length 2, target 0x1FB. The 17 data bytes `4601004701000000050000000000002159` represent 1070=1, 1071=1 and the eight-byte 1005 reference to source self 0x2159. The common fields and planar LINE data are walked and matched against the peer, including ordered start/end, default thickness and extrusion. The same diagnostic read's parsed LINE reports owner 0x127, LAYER handle 0x04/role 5 and resolved `AcDbBlockRepETag` EED with the same values and no pending APPID resolution.
* The physical named BLOCK_HEADER's 117 ordered role-3/length-2 member tokens are exactly 0x2158–0x21CC, including LINE 0x2159 once. Its names, common state, three EED chunks, member count, units and full 2,088 preview bytes are walked; preview bytes match the peer but are not semantically decoded or rendered. Its role-4 owner is BLOCK_CONTROL 0x01, and its role-3 extension pointer is 0x21CD. Its BLOCK/ENDBLK references are 0x128/0x129. The peer graph separately establishes that no other BLOCK_HEADER list contains 0x2159 and that all 117 listed peer entities have owner 0x127. We did **not** physically decode every other BLOCK_HEADER to establish global uniqueness.
* The complete BLOCK_CONTROL physical sequence contains five ordered entries (including two null slots) and model/paper roles 3→0x02/0x0C. The peer agrees. The complete APPID_CONTROL has eight slots, with role 2→0x1FB once; the APPID physical name is `AcDbBlockRepETag` and its owner is 0x1B. The previous same-read graph walk independently handles LAYER 0x04, LAYER_CONTROL 0x10, their extension dictionaries and the LAYER XRECORD. The BLOCK_HEADER's extension pointer is physically decoded, while the dictionary 0x21CD and its three entries are **peer-only observations**; neither their physical bodies nor descendant graphs are qualified here.
* The observed ordinary DWG handle payloads in these selected frames are 0–2 bytes. The verifier does not establish generic wider-handle or alias behavior. The EED 1005 field has its separate fixed eight-byte representation. Source and peer agree on identity for this selected self reference; producer-specific semantics of all `AcDbBlockRepETag` values remain unproved.

## Controls and limitations

The semantic mutation runner changes copied diagnostic text and rebinds the selected frame digest for eleven targeted wrong owner/role/target, APPID, EED and membership mutations, so rejection must reach the semantic walker. It separately rejects truncated or duplicated frame text, changed typed EED, wrong source-map location and changed peer owner, and then accepts the unchanged evidence. With a different local drawing `/Users/dli/doc/dwg/title_block-arch.dwg` (SHA-256 `59876d9e1fa9f4d64304d6e7e35cbfafa127e0b5363b3afbe6ed48ef3d2e867d`), the foreign-source check rejects the mismatched source/trace pair by the pinned source hash. These are not altered physical DWG records, a production runtime session decision, or a repaired-DWG retry.

A separate test-only adapter harness, built from an f347 source snapshot plus the adjacent contextual adapter diff, ties the prior graph-source comparator to typed selected LINE 0x2159, its named block and complete typed member sequence, APPID, and selected EED. Two adapters import the same drawing: cross-adapter substitution fails. Typed LINE owner/EED, block name and APPID mutations reject; restoring the in-memory state accepts it again. A real same-adapter reimport accepts fresh typed data and rejects the old session through the existing graph-source session check. The LINE's immutable physical bytes are **not** retained by a production-issued LINE ticket in this test; comparison to the separate pinned physical trace is research evidence, not an admission capability. The harness runs strict export twice each in ASCII and Binary: all four refuse at LAYER and preserve sentinel destinations. It exits 0; log `/private/tmp/iso-named-line-adapter-controls.log` SHA-256 `e33e888fc3102d3825bfbe9671b44af9aea63d57ae7a5d21791dca9272a13085`; binary SHA-256 `679f288c36ded86de0f914efc9700b50e38f4b55448c16caeba0905416cb2d9d`.

## Reproduce

From a checkout containing these research artifacts and commit `f347e5766bd94f28b6b5a5e5735d448969f8658d`, preserve the scripts and patches before creating disposable snapshots. The pinned DWG and LibreDWG are external local inputs. Do not apply either patch to the production checkout.

```sh
mkdir -p /private/tmp/iso-line-repro/artifacts /private/tmp/iso-line-repro/trace-tree /private/tmp/iso-line-repro/test-tree
cp docs/research/p0-c3-iso-named-line-{frame-trace,adapter-controls}-2026-12-02.diff /private/tmp/iso-line-repro/artifacts/
cp tools/research/verify_iso_{named_line_source,named_line_mutations,graph_source}.py /private/tmp/iso-line-repro/artifacts/
git archive f347e5766bd94f28b6b5a5e5735d448969f8658d | tar -x -C /private/tmp/iso-line-repro/trace-tree
git archive f347e5766bd94f28b6b5a5e5735d448969f8658d | tar -x -C /private/tmp/iso-line-repro/test-tree
cd /private/tmp/iso-line-repro/trace-tree
git apply --check /private/tmp/iso-line-repro/artifacts/p0-c3-iso-named-line-frame-trace-2026-12-02.diff
git apply /private/tmp/iso-line-repro/artifacts/p0-c3-iso-named-line-frame-trace-2026-12-02.diff
cmake -S . -B /private/tmp/iso-line-repro/trace-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DLIBDXFRW_BUILD_TESTS=OFF
cmake --build /private/tmp/iso-line-repro/trace-build --target dwg2dxf -j 4
set +e
/private/tmp/iso-line-repro/trace-build/dwg2dxf/dwg2dxf /Users/dli/doc/dwg/title_block-iso.dwg -y -d -v2010 /private/tmp/iso-line-repro/should-refuse.dxf > /private/tmp/iso-line-repro/trace.log 2>&1
trace_status=$?
set -e
test "$trace_status" -eq 1
/opt/homebrew/bin/dwgread -v9 -O JSON -o /private/tmp/iso-line-repro/peer.json /Users/dli/doc/dwg/title_block-iso.dwg > /private/tmp/iso-line-repro/peer.log 2>&1
python3 -B /private/tmp/iso-line-repro/artifacts/verify_iso_named_line_source.py --source /Users/dli/doc/dwg/title_block-iso.dwg --trace /private/tmp/iso-line-repro/trace.log --peer-json /private/tmp/iso-line-repro/peer.json --peer-trace /private/tmp/iso-line-repro/peer.log
python3 -B /private/tmp/iso-line-repro/artifacts/verify_iso_named_line_mutations.py --source /Users/dli/doc/dwg/title_block-iso.dwg --trace /private/tmp/iso-line-repro/trace.log --peer-json /private/tmp/iso-line-repro/peer.json --peer-trace /private/tmp/iso-line-repro/peer.log --foreign-source /Users/dli/doc/dwg/title_block-arch.dwg
cd /private/tmp/iso-line-repro/test-tree
git apply --unidiff-zero --check /private/tmp/iso-line-repro/artifacts/p0-c3-iso-named-line-adapter-controls-2026-12-02.diff
git apply --unidiff-zero /private/tmp/iso-line-repro/artifacts/p0-c3-iso-named-line-adapter-controls-2026-12-02.diff
cmake -S . -B /private/tmp/iso-line-repro/test-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DLIBDXFRW_BUILD_TESTS=ON -DLIBDXFRW_DEDUP_TEST_ADAPTER=ON
cmake --build /private/tmp/iso-line-repro/test-build --target libdxfrw_dwg2dxf_adapter_tests -j 4
/private/tmp/iso-line-repro/test-build/tests/libdxfrw_dwg2dxf_adapter_tests --ac1024-iso-graph-source-controls /Users/dli/doc/dwg/title_block-iso.dwg /private/tmp/iso-line-repro/trace.log /private/tmp/iso-line-repro/sentinel.dxf
```

The clean-archive reproduction at `/private/tmp/iso-line-repro` completed both fresh builds. The diagnostic CLI exited 1 at LAYER as expected; the regenerated trace has the same SHA-256 as the pinned trace above. The independent peer decode, physical verifier, mutation controls and adapter harness each exited 0; the four strict exports still refused and preserved their sentinels.

Run Python without optimization; the verifiers explicitly reject optimized mode because they use assertions. Verifier SHA-256 `f8fc6020b56e89148936479d14f289f977946b915b92db0b489f3052aca738ed`; mutation runner `1bbb5edcd8144fc3dbf278d40b3842139048517f0701d11edbc4b3d38ffb4f31`; reused graph verifier `caf45aad25f177a962192141ede4ed8d741ff7cb7d3b2ecab4a7a8dc5aa1b985`; adapter patch `c3373e597803a65e5b9598c7e047ac2e7894bc79a0d94022d59992b94027fe30`.
