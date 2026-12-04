# P8-D2 generated material graph input inventory

**Disposition: input and consumer-owner inventory complete for one authored AC1024 test profile.** This does not qualify an authentic producer drawing, complete C2/C3 physical graph closure, production graph support, native rendering, or save/reopen in a native CAD application.

## Pinned profile

- **Version and input:** AC1024 (AutoCAD 2010 DXF version), locally authored ASCII DXF at `/private/tmp/pr106-p8d2-candidate/material.AC1024.source.dxf`, SHA-256 `3201cdbba76a5b7294765f9143433c3af01cf7d6d5c90cc02358860ae862e43b`.
- **Fixture author/generator:** LibreCAD test `librecad/src/lib/filters/tests/dxf_roundtrip_tests.cpp`, function `sparseMaterialPointSource`, from commit `4544d679e6e027da37da05aabf9e1a34fed95e53`, tree `3855110fd0ebd30f51b9d8d3adc5f30d3d4033a4`; source hash `fb1683b9754c4a9ea55c813b98528c247c8b731cf412a0e63a1a838271142d98`. The archived source comparison covered 6,055 regular files. The source checkout is not present at the recorded scratch path now; the archived comparison is the source-identity evidence. This is a locally generated test fixture, not an Autodesk or other independent producer file.
- **Consumer operation:** the pinned LibreCAD system codec test imports the fixture, moves its LINE by `(10,20)`, exports, and reimports it. The historical run passed 57 assertions over generated AC1024/AC1027/AC1032 cases. For this receipt, only the selected AC1024 graph is inventoried.
- **Consumer executable:** `/private/tmp/librecad-pr106-provider.8fVF3w/lc-system-build/librecad_system_codec_tests`, SHA-256 `51d59bb7861d842b9285320fa27ff80bd19d5ebe8e6338b8e703faf3df22f431`. It came from the archived consumer/provider environment and was not rebuilt against current headers.
- **Loaded provider:** candidate shared library `/private/tmp/pr106-freecad-2caad/install/lib/libdxfrw.dylib`, SHA-256 `aa8b5d0c499add98789dbb15b4fcada1ca03b7be3fa6c208621fa3d2deae8313`. The archived `DYLD_PRINT_LIBRARIES` trace identifies this library as loaded during the recorded test.
- **Output:** `/private/tmp/pr106-p8d2-candidate/material.AC1024.output.dxf`, SHA-256 `1d0bee3ae21b8ba9f52b5115065d5a453651599f7fad8cdae365bda5ab8c0d6f`. Source and output hashes were rechecked on 2026-12-04; the files remain outside this repository.
- **Durable run evidence:** [generated graph preflight](p8-d2-generated-graph-preflight-2026-12-03.md) and [evidence archive](p8-d2-generated-graph-evidence-2026-12-03.tar.gz), SHA-256 `f636f2e79a718107dfb02d5351df62983f14f2e964841fad2990207a72065e0b`. The archive contains the physical walker, mutation controls, peer JSON, consumer/loader and build logs, source comparison and checksums; it omits generated DXFs, executable and third-party package.

## Selected physical graph observations

The raw group-pair walk of the pinned source reports:

- HEADER `$CMATERIAL` → handle `A1`.
- TABLES LAYER table handle `31`; LAYER `RAWTEST`, handle `30`, owner `31`, material `A1`.
- Root DICTIONARY `C` (owner `0`) contains `ACAD_MATERIAL` → `A0`; DICTIONARY `A0` (owner `C`) contains `PlainMat` → `A1`; MATERIAL `A1` (owner `A0`) is named `PlainMat`.
- POINT `A5` and LINE `A6` use layer `RAWTEST` and material `A1`. The LINE starts at `(1,2,0)` and ends at `(8,9,0)`; after the selected move its output endpoints are `(11,22,0)` and `(18,29,0)`. The POINT remains `(2,3,0)`.
- The authored input LINE and POINT have no group 330 owner. The output LINE has group 330 → `1F`, identified by the output BLOCK_RECORD as `*Model_Space`. Input zero-Z groups are omitted in output while the represented coordinates remain zero.

An independent physical group-pair walker and ezdxf 1.4.5 checked the exact source and output hashes, selected handle links, owners, layer/material links and geometry. ezdxf's audit reported zero errors and zero fixes for each file. Four copied-input mutations (HEADER material target, LAYER owner, named-root target, LINE start point) hit their labelled rejection assertions in the research walker; those mutations do not establish production graph rejection. These are bounded observations for this generated profile, not arbitrary-file or graph-closure proof.

## Remaining gates

C2/C3 source tickets, complete physical census, role/dependency closure, quota boundaries and source-to-staged binding remain prerequisites. The existing codec controls use separate generated inputs and do not close those prerequisites for this selected graph. Native producer attestation, an eligible physical DWG, native pick/render/print/reopen, production output semantics and broader material profiles remain open. The historical consumer binary is not a fresh build against current headers. No parser or consumer support claim is added by this inventory.
