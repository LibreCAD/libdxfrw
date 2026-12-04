# P7-H.s01 input and profile inventory recheck, 2026-12-04

Status: **P7-H.s01 complete as an input inventory.** The pinned AC1021 source, converter tools, native FreeCAD runtime, and InventorLoader module identities are recorded and their local binary/source identities are cross-checked against the prior route evidence. `P7-H.s02` remains conditional for independent source provenance and the native DWG open/insert/save/reopen operation; no broader 3D support is claimed.

## Selected source profile

- DWG: `/Users/dli/dev/dwg-writer/tests/fixtures/committed/libredwg/atmos_dc22s_2007.dwg`, 398,400 bytes, `AC1021`, SHA-256 `0e3eccc70ea6e82120c77449bb1d1d27ee280a1ed1c0f2e88e31b1db503ca66f`.
- The upstream LibreDWG copy at `/Users/dli/dev/libredwg/test/test-data/2007/ATMOS-DC22S.dwg` has the same bytes and hash. The dwg-writer fixture commit is `afdd3052281a3e4a450502e61574db920541e3ce`; the upstream file's last content commit is `eb763b3e9ce1995e11e06c63d84dddd93cce10c8`. This pins the repository-copy lineage, not the original creator or save operation.
- The selected object profile is the AC1021 inline SAB in 3DSOLID `0x452`, history `0x453`, evaluation graph `0x454`, with selected torus `0x455`. The independently decoded SAB is 1,059 bytes, SHA-256 `5583ac8fb1f555d34b93c31661b810f291be20e5677200c75df851afa4a86c29`.

## Toolchain and identity checks

| Role | Pinned/current identity | Recheck |
| --- | --- | --- |
| DWG peer decoder | LibreDWG `dwgread` 0.14 | `/opt/homebrew/bin/dwgread`, SHA-256 `536eef295f1dfdc2e63b4f1cd2961905f98c55bbd1fe017ef3574c0f1345f1ff` |
| SAT serializer | libdxfrw source commit `74e3224b3b2fea8eb0f493d7a190705d6bbb4445`; selected 1,057-byte SAT SHA-256 `c3eef02979316c5167775872608e6dff752fc0170a5e66b72ad2da4c6dc8d536` | Commit identity is in the prior route receipt; this commit object is not present in the current libdxfrw object database. The exact source checkout is needed to reproduce the serializer here. |
| Peer DXF converter | ODA File Converter 27.1.0.0 | `/Applications/ODAFileConverter.app/Contents/MacOS/ODAFileConverter`, SHA-256 `21a8f029e7d41af64088f65492404d97ffec0d2f7886703b3b725f5ac4a55783` |
| Native CAD runtime | FreeCAD 1.1.4, reported commit `4fd3bf320d9566a27e60069fc8387448aaa3a094` | `freecadcmd` SHA-256 `67a66f17b663637bcf022330b37559813e65417e2a96f9da1bb3ae34cad08b60`; `Part.so` SHA-256 `fbea9c0a5c847932a43bca51d9aec7804d66623d140966843baaa07b1a51a91c` |
| SAT parser/geometry builder | InventorLoader commit `e94bdf5e29052a0dc7ce6fdf755e956ae507caec` | `Acis.py` SHA-256 `ec84f9528355f0df2e28bd94eecf7d9e4be89c5b9f7a77eef9b9cccbc21366bb`; `importerConstants.py` `f7db288e42fdd1653caccbdc2b4f3e73c13d0dcf41b2a0856dc71f6b1d65807e`; `importerUtils.py` `ce95b3dd5cd1c5a69adf61a03549e196a88e14b254dc3f482d694e3e78404715`. These are pinned to the prior run; the checkout is not present in the current local tree. |

The current FreeCAD executable, Part module, ODA converter, decoder and both source DWG copies were hashed on 2026-12-04. The existing [recovered route receipt](p7-h-recovered-modeler-route-2026-12-03.md) records the corresponding native result: a selected SAT was converted to a Part shape, saved as FCStd and reopened with one solid, one face, two edges and one vertex. Its FCStd SHA-256 is `bd5214dd8be421899141ff1fcee764234823a8bce9e848055299cd262c0f5bad`.

## Boundaries that remain open

The source DWG's repository history and embedded AppInfo/SAB version strings do not independently verify its creator, AutoCAD build or originating save operation. The local recheck did not open the DWG in FreeCAD. The prior SAT-to-FCStd operation demonstrates only the selected decoded SAB path through FreeCAD Part/OpenCASCADE; it does not qualify DWG import, AcDs association, whole-file graph closure, UI save or a different geometry kernel. Keep those source and native-operation gates under `P7-H.s02`.

The prior scratch SAT path is absent, and the pinned InventorLoader and libdxfrw source checkouts are not both present in this workspace. Their commit and hash identities are retained so the inputs can be restored exactly; this is an inventory, not a newly executed modeler test. The [readiness receipt](p0-p4-p6-p7-inventory-readiness-2026-12-02.json) and [recovery evidence archive](p7-h-recovered-modeler-evidence-2026-12-03.tar.gz), SHA-256 `68f24f9b87df0d70ee765e9c7ced656d0fd79cc6d0b24767eebeb9b3b4cb014f`, preserve the previous run's supporting details.
