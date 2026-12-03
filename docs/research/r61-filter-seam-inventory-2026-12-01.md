# R6.1 filter-seam inventory, 2026-12-01

This is an inventory and extraction decision, not an implementation, a new consumer build qualification, or a release/support claim. The consumer is the plan-pinned LibreCAD `4544d679e6e027da37da05aabf9e1a34fed95e53`, tree `3855110fd0ebd30f51b9d8d3adc5f30d3d4033a4`. The prior [clean provider receipt](p8d-librecad-pr106-clean-provider-recheck-2026-11-30.json) records the 6,055-file archive comparison; the current check independently hashes the filter as Git blob `7a30419b66fa043bb16f46c3ad1f91c6c8467bca` and records seven SHA-256 file identities. The examined source is `/private/tmp/librecad-pr106-provider.8fVF3w/lc-src`. The separate `/private/tmp/librecad-exact-clean.vz2OoV/lc-src` has a later codepage patch and is **not** substituted for the pinned consumer; three unaffected material/metadata files match, whereas the filter, header and test source differ. Neither the dirty user checkout nor that patched candidate was edited.

## Reproducible provider and fanout observations

The [machine report](r61-filter-provider-inventory-2026-12-01.json) records source hashes, complete selected compile definitions, include search flags, compiler-command hashes, macro definitions and dependent-object lists. Generate it with:

```sh
python3 tools/research/inventory_librecad_filter_r61.py \
  --consumer /private/tmp/librecad-pr106-provider.8fVF3w/lc-src \
  --system-build /private/tmp/librecad-pr106-provider.8fVF3w/lc-system-build \
  --bundled-build /private/tmp/librecad-pr106-provider.8fVF3w/lc-bundled-build \
  --historical-system-include /private/tmp/librecad-pr106-provider.8fVF3w/codec-install/include/libdxfrw \
  --current-system-include /private/tmp/libdxfrw-r61-current-install/include/libdxfrw \
  --syntax-check --output /private/tmp/r61-filter-inventory.json
```

The tool refuses a filter whose Git blob differs and reads existing Ninja compiler/dependency records without changing the consumer or build. The recorded historical build pair uses macOS arm64, AppleClang 21, Qt 6.12, Release `-O0 -DNDEBUG -std=gnu++17`, and `DWGSUPPORT`. System selects `LIBRECAD_USE_SYSTEM_LIBDXFRW=ON`, `LIBRECAD_SYSTEM_LIBDXFRW=1`, installed codec `01af58eb2087d89cdec3d86c2797169d27c2420c`; bundled selects `OFF`, uses `libraries/libdxfrw/src`, and does not define that macro. Actual preprocessing of the pinned filter reports 59 matching capability definitions and `LIBRECAD_HAS_DWG_DEFAULT_MATERIAL_PLAN` for historical system, versus no matching definitions and no plan for bundled. Syntax-only compilation succeeds for both exact historical commands.

A fresh shared libdxfrw install was built from the separate clean standalone `3c69cc7c3bf71c572c40f7c70f6b84124258e1a9`; the installed dylib SHA-256 is `72f621c3452567d5b1b8ca0314b2c9503115c0c1c96bbb7a91cfca1403f84682`. Installed capability, interface and facade headers match the source bytes. Replacing only the historical system include path in its recorded command gives 60 definitions, adding `LIBDXFRW_HAS_DWG_MLINE_STYLE_PREVIEW`, still enables the material plan, and passes syntax-only compilation. This is **not** a newly configured, linked or executed LibreCAD application against the current dylib. It does not prove ABI, runtime compatibility, new callback behavior, or other-platform behavior.

The metadata header has 19 direct source/header includers in the archive. Ninja reports 210 valid dependent object records in the historical system build and 223 in bundled; these are build-graph records, not 210/223 distinct source files or a universal fanout. The plan header has three direct includers. The inventory has not changed either header or measured incremental rebuild time, memory, or a future extraction's effect.

## Predicate and callback map

Line numbers below identify the hashed pinned `librecad/src/lib/filters/rs_filterdxfrw.cpp`; they are not claims about the later patched checkout. The existing `lc_dwg_material_plan.{h,cpp}` is the sole candidate builder/output plan in this profile.

| Source area | Current responsibility and boundary |
| --- | --- |
| `uniqueDwgSourcePublication` 3607; `ac1024LayerMaterialSourceMatches` 3616 | Unique retained publication and selected LAYER/material edge. Physical material target and output closure remain separate. |
| `ac1024PlanarLineSourceMatches` 3643; `ac1024PlanarLineAppearanceMatches` 3685 | Bind selected LINE to live `RS_Graphic`/layer and check live default appearance respectively. These depend on model policy and are not metadata-only utilities. |
| `ac1024LineMaterialDeliveryMatches` 3709 | Count and correlate selected typed, raw and control deliveries; no output or unknown-tail proof follows. |
| `ac1024PlanarFramesMatch` 3838; `ac1024PlanarLineExactMatches` 3882 | Match three retained source frames and reachability to publications and, separately, the selected LINE's exact classified bytes and publication fields. |
| `ac1024BlockSourceNamesMatch` 3912; `ac1024ObservedBlockRecordsMatch` 3955; `ac1024BlockReachabilityMatches` 3986 | Bind the two observed BLOCK_RECORD name profiles, modeled records and reachability; keep unclassified tails and graph/output gates separate. |
| `ac1024LtypeControlMatches` 4010; `ac1024EmptyGroupSourceMatches` 4069 | Correlate LTYPE control/member census and empty ACAD_GROUP receipt. They do not resolve the remaining physical special-slot dispute or general GROUP graph. |
| `ac1024DefaultMaterialSourcesMatch` 4122 | Composite selected source gate across the separate predicates, read evidence, HEADER, dictionaries, raw material and graph checks. Candidate preparation alone does not authorize output. |
| `wants/select/add/endDwgAc1024PlanarSource` 6926–7020 | Admission is opt-in; callback data are copied into metadata-owned frame records. Duplicate/end failure clears the staged records and marks failure. |
| `noteDwgMaterialTypedDelivery` 7652; LAYER/LTYPE/STYLE/APPID/DIMSTYLE/VPORT/BLOCK/BLOCK_RECORD/ENDBLK/LINE callbacks | Record typed identities and block names into `RS_Graphic::dwgAdvancedMetadata()`. Publication, layer/header source, dictionary membership, reachability and coverage callbacks at 15755–15861 record separate evidence. The graphic owns its metadata member (`rs_graphic.h` 406). |
| `prepareDwgMaterialCandidate` in `lc_dwg_material_plan.cpp` 11; export 17097, 18044, 19843 and 25461 | A bounded immutable shared plan is constructed once, retaining the existing material snapshots. It is accepted only after source predicates; `DxfDwgMaterialFinalCheck` stores the shared plan and previous finalizer, plus a borrowed writer and selected source LINE. A scope guard clears the finalizer at operation exit; writer lifetime and finalization remain caller-owned. The existing weak-pointer test hook at 6677–6688 verifies plan retention and release. |

`ac1024BlockSourceNamesMatch` compares `*Model_Space` and `*Paper_Space` with exact case and checks uniqueness. By contrast, `ac1024LtypeControlMatches` ASCII-folds LTYPE names before matching `BYBLOCK`, `BYLAYER`, and `CONTINUOUS`; unrelated import/UI code has its own case-insensitive policies. These are different contracts and must not be replaced by a single generalized comparison. Live `RS_Graphic` checks, UI behavior and callback admission remain at their current owners.

## Smallest proposed extraction

In a subsequent behavior-preserving change, consider moving only the metadata-only `ac1024PlanarFramesMatch` and `ac1024BlockSourceNamesMatch` predicates into a private implementation file with a small forward-declaration header. Preserve their existing capability guards, exact BLOCK spelling, calls to the unique-publication method, boolean failure behavior and existing test hooks; do not move live graphic checks or the plan's `shared_ptr`/finalizer lifetime. Callers continue using the existing single `DxfDwgMaterialPlan`; do not add conditional class fields or duplicate it. The existing system test `dxf_roundtrip_tests.cpp` lines 23454 and 23489–23562 exercises these source predicates and mutations; bundled builds must retain their capability-disabled behavior. Before an actual move, separately baseline the affected targets, include fanout, clean/incremental build time and peak memory, then verify same-provider controls and the exact new source/codec pair. This recommendation does not itself change or qualify the predicate.

## Focused checks and limits

- The read-only inventory command passed for all three header configurations. A copied consumer with one byte added to the filter was rejected before build inspection and did not create the output file. The recorded archive/codepage comparison and header identity checks are separate from the provider compile observations.
- The historical pinned system consumer ran `Capture selected ODA DWG default material snapshots` with `QT_QPA_PLATFORM=offscreen` and the selected ODA-produced `/private/tmp/librecad-underlay-oda-minimal-20261129/dwg/underlay.dwg`, SHA-256 `8614ef78a5d232703197b60fdaa3a80201aae83fb07b90bbf1373c73fb7ba337` (provenance in [prior source receipt](p8d-underlay-oda-reactor-source-2026-11-29.json)); it passed 172 assertions in one case. The historical bundled consumer passed five assertions in `Opaque DWG material summaries refuse DXF output and permit retry`. These are different provider-specific controls, not equivalent material-source qualification.
- A different locally generated DWG did not meet the selected ODA snapshot case and produced 10 failed assertions; it is not the pinned witness and is not evidence of a codec regression. The tests use scratch local artifacts and offscreen execution. No new consumer source is committed, and no current linked-provider, native GUI, output closure or broader version guarantee is inferred.
