# P5-E.1.s01 selected AC1021 TABLESTYLE owner inventory

**Disposition: complete the selected source and code-owner inventory only.** This records a reproducible AC1021 TABLESTYLE/CELLSTYLEMAP source profile, parser/model/adapter/output owner paths and the selected local read operation. It does not establish the original native producer or authored style intent. The producer witness, selected graph identity proof, implementation, independent output and native style reopen remain open under P5-E.1.s02, P5-E.1.s03, P5-E.2, P5-E.3 and P5-E.exit.

The external input is `/Users/dli/doc/dwg/Pool_Detail.dwg`, SHA-256 `9c40870a93a299f9d0ddbc1b35da363e1cf2dbed112d7413423643182eb97142`; its first six bytes identify AC1021. LibreDWG reports AppInfo last-saver metadata as AutoCAD 17.2 build C.56.0. That is file-reported metadata, not authenticated executable, author, or native editing history. The reproducible operation here is a current-source `dx_iface` forwarding import, paired with a separate strict CLI attempt; neither is a native style-creation operation.

The selected source was decoded by LibreDWG 0.14 `dwgread` (`/opt/homebrew/bin/dwgread`, SHA-256 `536eef295f1dfdc2e63b4f1cd2961905f98c55bbd1fe017ef3574c0f1345f1ff`); its retained minJSON peer document SHA-256 is `24a62eabc2f8cf8baf1ef1484b7109e45449bb3e98d8b8226246df0bceafeeaa`. The committed six-object peer projection is SHA-256 `9fe22490310eed28e1b375b2917034c81377a22b553cf6f62e15c40d5651af49` and derives from those selected peer objects. The selected peer and callback projection identify NOD `0xC` → dictionary `0x33DD` (`Standard`) → TABLESTYLE `0x33DE` → extension DICTIONARY `0x77BBF` → CELLSTYLEMAP `0x77BC0`. The three ordered cell rows are `(1, _TITLE, 512, 5, 6, 0xF)`, `(2, _HEADER, 512, 5, 4.5, 0xF)`, and `(3, _DATA, 512, 2, 4.5, 0xF)`. LibreDWG resolves STYLE `0xF` as `STANDARD`, owned by STYLE_CONTROL `0x3`; that particular edge is peer-only. A separate earlier generated AC1018 profile had IDs `[3,1,2]` and data type `4`; the difference is recorded without inferring producer intent.

The reproducible owner inventory contains 32 exact anchors across custom-class dispatch, common dictionary links, TABLESTYLE/CELLSTYLEMAP and nested content-format readers, public models, `DRW_Interface` callbacks, `dx_iface` retention and graph checks, strict-read preflight, staged-output inspection, DXF writers, DWG graph transaction, `dwgWriter15` encoders and class registration. The machine-readable inventory [records the anchor, source line, checked relationships and SHA-256 for each source file](p5e-selected-owner-inventory-2026-12-02.json); its SHA-256 is `382619c185aa19fb008b5064c92ef5be8e04a02d34a17280b0c5a10b2aa12ed4`. It is pinned to source parent `5f3835d3d5bc4550eedf3dd02c508a882b9746cc` and source/test manifests: 270 inputs `83d4e0d6c44484826848c51da80e341221f14935a139bbdbbc116fddf9937bef`; 791 inputs `179d683e33266f7bb1bf97612a6c71ed9b59853411ba7003553a185a3e26a7fb`. Only `src/libdxfrw.cpp` differs from the earlier owner map's pinned file set; its current SHA-256 is `285d31f07f0bcb5fb8ab3280a6c677795ee5f278136ad605305077cc0217c3b5`. The inventory tool rechecks the clean source paths, both complete manifest digests, twelve file hashes and all 32 anchors.

A fresh shared Release build used the same 270/791 inputs. Its `CMakeCache.txt` SHA-256 is `8acb78afc88e54cff7e48bc7cf4dd9f32d673182b2d9b2f2e2a4d77b2a1a9ea6`; installed `libdxfrw.3.0.0.dylib` SHA-256 is `6a448231948917c4cc3f4a6f47625dc1ed6ab0f11e5bbe1b1a9c599eef0c8351`; the installed CLI SHA-256 is `aafbf04ef93a6f53a15eed10642ec5f308737f54b43daa490bb9a85a5184fa20`. A newly compiled callback observer loaded that exact dylib and produced bytes identical to the prior selected callback log. The independent selected-peer verifier accepts the original projection and rejects detached owner, target, order, value, duplicate-identity and callback-missing mutations.

The retained [callback projection](p5e-selected-pool-callback-2026-12-02.txt) and [strict disposition](p5e-selected-pool-strict-disposition-2026-12-02.txt) preserve the observed results. The strict CLI returned 1 at `strict-complete conversion requires successful, complete DWG read disposition` during output preparation. The pre-existing destination remained exactly `P5E_DESTINATION_SENTINEL\n`; this is a refusal disposition and not evidence that the selected TABLESTYLE graph would be emitted correctly. The raw peer object association is decoded evidence, not a physical bit/CRC/role walk. Static code anchors and callback agreement do not prove branch execution for every owner or output closure.

Reproduce the source inventory from the pinned commit with:

```sh
python3 -B tools/research/p5e_selected_owner_inventory.py \
  --repo /path/to/libdxfrw-at-5f3835d3d \
  --output /tmp/p5e-selected-owner-inventory.json
```

Reproduce the selected peer comparison with the external DWG and LibreDWG projection available:

```sh
python3 -B tools/research/verify_p5e_selected_pool.py \
  --source /path/to/Pool_Detail.dwg \
  --peer docs/research/p5e-selected-pool-peer-projection-2026-12-02.json \
  --capture docs/research/p5e-selected-pool-callback-2026-12-02.txt \
  --strict-dxf /path/to/strict-sentinel-output.dxf \
  --strict-exit /path/to/strict-exit.txt \
  --strict-log /path/to/strict-converter.stderr
```

The complete linked graph, source spans and handle roles, verified producer operation, native appearance, emitted style values and full parent exit remain open. Do not generalize this selected local inventory to other producers or versions.
