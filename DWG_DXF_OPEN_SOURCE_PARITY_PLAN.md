# DWG/DXF parity implementation plan

## Goal and baseline

This plan and its sub-plans cover DWG/DXF correctness, CAD interoperability, parser cybersecurity and hostile-input resilience, build and release compatibility, and regression checks for those workflows. Checks for incomplete or unsupported drawings verify CAD behavior such as diagnostic accuracy, preservation of later records, or recovery without overwriting an existing drawing. The [cybersecurity sub-plan](CYBERSECURITY_IMPLEMENTATION_PLAN.md) tracks bounded parsing, malformed-input campaigns, sanitizers and security release checks.

Bring standalone libdxfrw to the useful DXF and DWG behavior of the bundled codec and consumer in LibreCAD `master`. Preserve LibreCAD’s 2D import, edit, save and reopen workflows, support LibreCAD_3 and other 3D consumers through the same codec, and qualify FreeCAD’s `dwg2dxf` handoff. Compare operations and data preserved, including defaults and diagnostics, before deciding whether a difference needs a port, a consumer adapter, or an explicit limitation. Use independent implementations to test the result. [LibreCAD bundled codec](https://github.com/LibreCAD/LibreCAD/tree/7fb90e338687619dcde4de33b8d8f5aae96d0eea/libraries/libdxfrw) · [Standalone upstream baseline](https://github.com/LibreCAD/libdxfrw/commit/d68fb1ed937ad2a74a54f6208277ec10a1b031b0)

Prioritize differences that affect what a CAD user can open, see, edit or save. For each change to drawing behavior, identify the affected data and operation and define the expected geometry, appearance or object relationships after reopening. Where the target format cannot represent a drawing or edit, record what the application reports and verify that the existing destination is preserved.

The last full cross-repository review compared LibreCAD `master` at `7fb90e338` with standalone `origin/master` at `d68fb1ed9`; retain that lock for its original evidence. A fresh `git ls-remote` on 2026-11-30 found LibreCAD at `b7bd6b692804bb657b050c6a5652a231d3b566b6`, standalone at `d68fb1ed937ad2a74a54f6208277ec10a1b031b0`, and LibreCAD_3 at `9162c85325fe548df8ceec0b32b1a202c5a78ce5`. Recheck at integration because remote heads can move. The local codec candidate includes `48f181a98` and the LibreCAD candidate includes `4544d679`. Pin the actual consumer and bundled codec revisions again at integration. Retain the original migration lock as the baseline for its existing route inventory and receipts. The current candidate requires C++17, while the repository instructions require C++14; resolving that compatibility gap is an explicit release prerequisite (C0.2). Reopened outputs, generated control cases, compatibility comparisons and release evidence live in research receipts and Git history. [Migration lock](metadata/libdxfrw-target-lock.json) · [Comparison ledger](LIBRECAD_DXFRW_UPGRADE_PLAN.md#feature-completeness-ledger) · [Previous queue and evidence links](https://github.com/dxli/libdxfrw/blob/84f7b9f40d0980463a185fdcb338c18dbaa53109/DWG_DXF_OPEN_SOURCE_PARITY_PLAN.md)

**21 package gates remain open** (P4 3, P5 7, P6 5, P7 4, P8 2). These gates are not an exhaustive feature count or an estimate of remaining effort; the coverage reconciliation below may identify more work. The six P9 dispositions are advisory and excluded from the count. All 15 support claims remain experimental. The staged annotation implementation digest is `727359d364ef14a222aed78347c1788a0d4a516b0ca53486c71526b39dc7c675` (828 inputs), verified in the clean integration candidate. [Claim status](metadata/qualified-format-status-v1.json) · [Support matrix](metadata/support-matrix-v1.json)

## Current progress, readiness and speed

The ledger values below include the plan reconciliation at `b9c81abe` and the following source checkpoint. The AC1024 candidate retains bounded frames and validates the selected LINE owner; the new checked const frame accessor protects observer slot indexing. Neither change alters the public adapter or output admission, and neither earns slice credit. Invalid-index execution, independent frame rewalk and full C3.1 acceptance remain open.

| Workstream | Completed / active | Open | Ready / conditional / blocked |
|---|---:|---:|---:|
| Codec | 93/285 (32.6%) | 192 | 0 / 190 / 2 |
| Consumer / 3D / qualification | 13/101 (12.9%) | 88 | 0 / 88 / 0 |
| Refactoring / API | 8/38 (21.1%) | 30 | 0 / 30 / 0 |
| Cybersecurity / parser resilience | 78/83 (94.0%) | 5 | 0 / 5 / 0 |

The ISO reader-candidate plan has been split from one ready row into five independently reviewable open outcomes, with **0 completed slices / 0.000000 earned percentage points** and a scope-only increase from 281 to 285 active codec items. Current codec progress is **93/285 (32.631579%)** with **0 ready / 190 conditional / 2 blocked**. The first `.frames` child has a clean exact-commit compile, but its historical probe is source-mismatched; exact-owner and aggregate physical cap witnesses and source-matched behavior controls are still missing. P4-C.1 remains blocked on an eligible AC1027 producer profile and originating outputs. P6-E.1 remains blocked pending primary authority or a qualified discriminator and native state for the exact AC1024 HEADER suffix. Consumer is **13/101 (12.871287%)**, refactoring **8/38 (21.052632%)**, and cybersecurity **78/83 (93.975904%)**; their readiness is unchanged. The build evidence is [recorded here](docs/research/p0-c3-iso-reader-candidate-current-commit-build-2026-12-05.json).

The historical coarse baseline was codec **27/82 (32.9%)**, consumer **2/49 (4.1%)**, and refactoring **6/22 (27.3%)**. Earlier checkpoints remain traceable through the ledger and Git. [Slice ledger](docs/research/subplan-slice-progress-2026-12-01.json) · [Historical baseline](docs/research/subplan-progress-baseline-2026-12-01.json) · [Frame-capture work stages](docs/research/p0-c3-iso-reader-candidate-commit-plan-2026-12-02.md#frames-work-stage) · [Isolated candidate checkpoints](docs/research/p0-c3-pr106-local-checkpoints-2026-12-03.md)
## Coverage and correctness contract

Record a row for each affected **format × operation × version × producer profile × consumer/platform**. A row records typed, normalized, opaque, refused or explicitly partial behavior plus the source and output evidence. Track import fidelity, editable behavior, output fidelity and external qualification separately. Start with the locked route inventory and diff the current bundled source list, reader dispatch, facade and callbacks against its locked snapshot. Compare changed and adjacent routes against the standalone build on equivalent inputs. Both current trees retain the pre-R13 reader dispatch and the `dxfRW::read/write` entry points. The bundle requires `addPlotSettings`, while standalone keeps its default implementation for existing adapters. Check observable payloads and defaults as well as symbol presence. [Bundled interface](https://github.com/LibreCAD/LibreCAD/blob/7fb90e338687619dcde4de33b8d8f5aae96d0eea/libraries/libdxfrw/src/drw_interface.h) · [Bundled DWG dispatch](https://github.com/LibreCAD/LibreCAD/blob/7fb90e338687619dcde4de33b8d8f5aae96d0eea/libraries/libdxfrw/src/libdwgr.cpp) Record a documented exclusion for each uncovered item with the trigger that would reopen it. Dispatch coverage counts a recognized route and is tracked separately from verified read/write support. Claim eligibility follows the published qualification policy. [Support policy](docs/UPGRADE_SUPPORT.md)

| Surface | Requirements and cases to retain or qualify |
|---|---|
| DWG container | Keep existing pre-R13 reader routes in the regression matrix for `AC14`, `AC210`, `AC1003`, `AC1004`, `AC1006` and `AC1009`. Exercise unknown-version and `AC1002` refusal separately. Cover `AC1012/14/15` locator tables, `AC1018` page maps, separate `AC1021` compression and strings, and `AC1024/27/32` version and maintenance changes. Distinguish physical file offsets from logical AcDbObjects offsets. Check section size, checksums, sentinels, page/map bounds, signed object-map location deltas, duplicates and following-record alignment. AcDs begins in the R2013 family. For R2018 retain the R2013 container lineage and verify the documented record, AUXHEADER and HEADER differences. Enumerate admitted DWG write routes separately. [ODA v5.4.1 §§2–10, 20, 23–24](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) · [Reader dispatch](src/libdwgr.cpp) |
| Parser security | No open security slice is ready. Five conditional slices remain: the next exact DWG count/length owner after the AC1021/AC1024 POLYLINE (MESH) M/N profiles, remaining AC1021 physical range/arithmetic and R2004+ page profiles after the AC1018 system-page extent and existing AC1021 controls, a nested-reference or object-graph cycle owner outside the closed SAB 21800 and AC1015 profiles, residual security work after Binary DXF XRECORD byte groups 280–289 and DICTIONARY byte groups 280/281 framing/CLI gates, and the SEC.5 release gate. The ASCII DXF group 10 record control removes one numeric byte, rejects the truncated real, clears current-record state, publishes no observer record and passes corrected same-reader retry under ASan; it exercises the record parser directly, not the complete entity or file grammar. The generated AC1021 section-map control rejects a page uncompressed extent one byte beyond its section with valid enclosing checksums, no descriptor or callback publication, and corrected full-file retry under ASan. The direct data-page decoder accepts verbatim/RS pages and compressed+RS data, refuses raw-only compressed extents and ambiguous raw/RS extents without CRC evidence while preserving output, then accepts corrected pages on retry; this does not qualify whole-file parsing or independent producers. The generated AC1015 two-node legacy chain terminates with one repeated-handle diagnostic after publishing exactly two callbacks and leaves its following sentinel in ObjectMap; this one-pass walk does not support corrected same-reader retry. Other AC1021 physical ranges and R2004+ profiles remain conditional. The AC1021 POINT, ELLIPSE, ARC and LINE controls retain their complete payloads while shortening only the declared object-data boundary; all four refuse, reset parser state and pass corrected same-instance retry under ASan. The LINE body is 49 bytes; its default extrusion bit is 364–365 and the declared end changes 368→364. These generated controls do not establish outer-file or independent-producer qualification. Other completed count and cycle checks retain their recorded source/profile limits. [ASCII DXF group 10 receipt](docs/research/parser-security-ascii-dxf-group10-truncated-real-2026-12-04.md) · [AC1021 section-map page-extent receipt](docs/research/parser-security-ac1021-section-map-page-extent-2026-12-04.md) · [AC1021 data-page profile receipt](docs/research/parser-security-ac1021-data-page-profile-2026-12-04.md) · [AC1015 legacy entity-chain cycle receipt](docs/research/parser-security-ac1015-legacy-entity-chain-cycle-2026-12-04.md) · [LINE extrusion receipt](docs/research/parser-security-ac1021-line-extrusion-truncation-2026-12-04.md) · [ARC end-angle receipt](docs/research/parser-security-ac1021-arc-end-angle-truncation-2026-12-04.md) · [ELLIPSE end-parameter receipt](docs/research/parser-security-ac1021-ellipse-end-angle-truncation-2026-12-04.md) · [POINT angle-truncation receipt](docs/research/parser-security-ac1021-point-angle-truncation-2026-12-04.md) · [LEADER point-count receipt](docs/research/parser-security-ac1024-leader-point-count-2026-12-04.md) · [SPLINE control-point receipt](docs/research/parser-security-ac1024-spline-control-point-count-2026-12-04.md) · [MLEADER column-size receipt](docs/research/parser-security-ac1024-mleader-column-size-count-2026-12-04.md) · [MLEADER root-count receipt](docs/research/parser-security-ac1024-mleader-root-count-2026-12-04.md) · [MLEADER leader-line receipt](docs/research/parser-security-ac1024-mleader-leader-line-count-2026-12-04.md) · [MLEADER line-point receipt](docs/research/parser-security-ac1024-mleader-line-point-count-2026-12-04.md) · [POLYLINE count receipt](docs/research/parser-security-ac1021-polyline-owned-object-count-2026-12-04.md) · [VIEWPORT string receipt](docs/research/parser-security-ac1024-viewport-string-stream-truncation-2026-12-04.md) · [Binary DXF group 10 CLI receipt](docs/research/parser-security-binary-dxf-group10-cli-output-preservation-2026-12-05.md) · [Binary DXF group 310 CLI receipt](docs/research/parser-security-binary-dxf-group310-cli-output-preservation-2026-12-05.md) · [Binary DXF group 310 size-limit receipt](docs/research/parser-security-binary-dxf-group310-size-limit-2026-12-05.md) · [Binary DXF group 319 CLI receipt](docs/research/parser-security-binary-dxf-group319-cli-output-preservation-2026-12-05.md) · [Binary DXF groups 311–318 CLI receipt](docs/research/parser-security-binary-dxf-group311-318-cli-output-preservation-2026-12-05.md) · [Binary DXF group 1004 XDATA CLI receipt](docs/research/parser-security-binary-dxf-group1004-cli-output-preservation-2026-12-05.md) · [Binary DXF group 1004 XDATA size-limit CLI receipt](docs/research/parser-security-binary-dxf-group1004-size-limit-cli-output-preservation-2026-12-05.md) · [Binary DXF group 1001 XDATA terminator CLI receipt](docs/research/parser-security-binary-dxf-group1001-xdata-terminator-cli-output-preservation-2026-12-05.md) · [Binary DXF groups 1000/1003/1005 XDATA string terminator CLI receipt](docs/research/parser-security-binary-dxf-xdata-string-family-terminator-cli-output-preservation-2026-12-05.md) · [Binary DXF group 1002 XDATA structure output-preflight receipt](docs/research/parser-security-binary-dxf-xdata-group1002-structure-cli-output-preservation-2026-12-05.md) · [Binary DXF XDATA 1010-1013 vector truncation CLI receipt](docs/research/parser-security-binary-dxf-xdata-vector-family-truncation-cli-output-preservation-2026-12-05.md) · [Binary DXF XDATA scalar groups 1040-1042 truncation CLI receipt](docs/research/parser-security-binary-dxf-xdata-scalar-double-family-truncation-cli-output-preservation-2026-12-05.md) · [Binary DXF XDATA integer groups 1070/1071 truncation CLI receipt](docs/research/parser-security-binary-dxf-xdata-integer-truncation-cli-output-preservation-2026-12-05.md). |
| DWG records and text | Bound data, string and handle windows independently. Check legacy versus modern endbit placement, R2010+ handle bit count and padding, widths, legal selectors, CRC policy, EED APPID/layer binding, class identities and proxies. A reserved `BL` selector `11` invalidates the field. `BS` uses `11` for 256. Preserve raw handle token, resolved identity, role and typed-null/relative encoding where relevant. Bind empirical custom types to CLASS records and a producer trace. For HEADER use section and maintenance framing, distinguish documented byte padding from opaque suffixes, and read DWG `MEASUREMENT` from AcDb:Template. [ODA §§2, 5.9, 8–10, 20, 22–24, 28–29](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) |
| DXF transport | Test ASCII and Binary independently. Cover HEADER, CLASSES, TABLES, BLOCKS, ENTITIES, OBJECTS and applicable optional sections including THUMBNAILIMAGE and ACDSDATA. Preserve section and record boundaries, binary sentinel, pre-R13 group encoding and escape, later two-byte codes, signed integer and Boolean widths, chunk length and code-page/escape handling including UTF-8. Bind the R13/R14 binary boundary to physical controls because editions of the reference differ. Preserve APPID-scoped XDATA order and application-visible 1004 chunk boundaries; Autodesk limits each DXF chunk to 127 bytes. Test 126/127/128-byte boundaries in ASCII and Binary and qualify any splitting or merging; DWG EED carrier bounds are a separate rule. Retain order and repeats where the grammar assigns meaning. Accept legal reordering and extension groups in context. [DXF structure](https://help.autodesk.com/cloudhelp/2019/ENU/AutoCAD-DXF/files/GUID-D939EA11-0CEC-4636-91A8-756640A031D3.htm) · [Binary DXF](https://help.autodesk.com/cloudhelp/2023/ENU/AutoCAD-DXF/files/GUID-FC1C3C69-DBC2-49E4-893A-000D6538C0FE.htm) · [Group types](https://help.autodesk.com/cloudhelp/2024/ENU/AutoCAD-DXF/files/GUID-3F0380A5-1C15-464D-BC66-2C5F094BCFB9.htm) |
| Drawing graph and appearance | Cover symbol tables, named and space blocks, INSERT/MINSERT and ATTRIB/SEQEND, layouts and viewports, dictionaries/extensions/reactors, XRECORD, resource files and definition graphs. Resolve identities by section, subclass and role. Preserve literal 320–329 handles and remap references such as 330–369 and APPID-scoped 1005 by their qualified roles. Check ambiguous IDs, width before narrowing, owner and backlink closure, versioned defaults, color/lineweight precedence, and plot/material/layer inheritance. Keep omitted, explicit, and normalized values distinguishable in the evidence. [Common entity groups](https://help.autodesk.com/cloudhelp/2024/ENU/AutoCAD-DXF/files/GUID-3610039E-27D1-4E23-B6D3-7E60B22BB5BD.htm) · [Dictionary reference](https://help.autodesk.com/cloudhelp/2017/ENU/AutoCAD-DXF/files/GUID-40B92C63-26F0-485B-A9C2-B349099B26D0.htm) |
| Geometry and edits | Bind coordinates per entity and field. LINE, POINT and 3DFACE use WCS coordinates; ELLIPSE center and major-axis vector are WCS. Planar LWPOLYLINE, CIRCLE, ARC, HATCH and INSERT have OCS fields. DIMENSION has mixed fields. IMAGE insertion and its U/V pixel vectors are WCS while clip vertices are in the image coordinate plane. Check extrusion, elevation, thickness, handedness, bulge, hidden edges, mesh indices, spline knots/weights and nested block base points/units. Test positive and negative normals, reflections, zero/singular transforms and finite inputs whose composed results overflow. Keep application XDATA distinct from private sidecar state. Preserve 1010 unchanged; transform 1011 as a position (stretch only inside the selection window), 1012 by scale/rotation/reflection but not move/stretch, and 1013 by rotation/reflection but not move/scale/stretch. Test nonuniform and reflected transforms without assuming the reference mandates normalization. Qualify 1041/1042 scaling beyond the verified positive uniform profile separately. [Object coordinate systems](https://help.autodesk.com/cloudhelp/2024/ENU/AutoCAD-DXF/files/GUID-D99F1509-E4E4-47A3-8691-92EA07DC88F5.htm) · [XDATA reference](https://help.autodesk.com/cloudhelp/2024/ENU/AutoCAD-DXF/files/GUID-A2A628B0-3699-4740-A215-C560E7242F63.htm) · [IMAGE field reference](https://help.autodesk.com/cloudhelp/2024/ENU/AutoCAD-DXF/files/GUID-3A2FF847-BE14-4AC5-9BD4-BD3DCAEF2281.htm) |
| Advanced data and output | Track annotation links, constraints, TABLE/FIELD, rendering, proxy graphics, SAT/SAB, ACDSDATA and DWG AcDs association as distinct coverage. An intact payload, valid target shell and correct topology/geometry each require evidence. For strict output preflight representability, finalize the graph, audit the staged physical file, and publish atomically. Explicit partial DWG conversion is limited to eligible frame losses and retains existing diagnostics and transport/owner gates. Verify destination preservation and same-instance retry. [ODA §§20, 24, 28–29](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) · [CLI contract](dwg2dxf/dwg2dxf.1) · [3D review](DWG_DXF_3D_SUPPORT_PLAN.md#completeness-boundary-and-review-matrix) |

Use the ODA v5.4.1 PDF named in `AGENTS.md` before DWG reader changes and the target-version Autodesk reference before DXF mapping changes. For each discrepancy record the section or page, version, physical trace and decision. Keep a producer-specific physical trace when documentation conflicts with actual framing or peer results. For a new route, require source bytes, field spans and semantic values, reference roles, staged output and fresh independent readback. Use a native producer/consumer when the question concerns cloning, rendering, or CAD operations. Same-codec round trips and generated mutations remain useful regression tests for those narrower contracts.

## Work order and implementation slices

Use the [open-slice queue](docs/research/subplan-implementation-slices-2026-12-01.md) to pick a commit-sized outcome and its owning sub-plan. Every open ledger ID appears once in the queue. Completed outcomes and retired predecessors retain their IDs and evidence in the [ledger](docs/research/subplan-slice-progress-2026-12-01.json). When closing a slice, remove its queue row, record the agreed acceptance evidence in the ledger, and recheck the slices waiting on it.

A ready slice has a confirmed input, owning component, next action, and reproducible acceptance check. A conditional slice names the prerequisite and which workstream can satisfy it. A blocked slice names the unavailable input, the evidence already gathered, and the next observable event that would unblock it. Refresh those fields when source identity, source availability, or test evidence changes. If only an inventory or input check can start, label that specific outcome ready and leave dependent implementation and qualification slices conditional.

Before editing, bind the outcome to a drawing profile, operation, and applicable format versions or consumer builds. Split a slice only when its deliverable cannot fit the next independent acceptance check. Retire the original ID into explicit children, including any remaining profiles or operations, and record the scope delta. Keep the parent gate's original exit test. Before closing a child, verify its result, the relevant existing behavior, applicable failure and retry behavior, and the durability of the evidence. A source inventory can close an inventory slice. Independent reader and native CAD evidence can close only their own qualification slices.

<a id="c0--coverage-reconciliation-and-ready-fixes"></a><a id="c1--ac1024-source-proof"></a><a id="c2--operation-scoped-material-and-plot-output"></a><a id="c3--staged-entity-and-graph-audit"></a><a id="c4--bounded-end-to-end-consumer-route"></a><a id="c5--expand-and-integrate"></a>

| Workstream | Owned scope | Detailed sub-plan |
|---|---|---|
| Codec, graph and versions | C0/C1/C3; P4-B/C/D, P5-B/D/E/F/G/H/I, P6-A/B/C/E/F | [Codec, graph and version plan](DWG_DXF_CODEC_GRAPH_VERSION_PLAN.md) · [ISO reader-candidate commit plan](docs/research/p0-c3-iso-reader-candidate-commit-plan-2026-12-02.md) |
| Consumers, 3D and qualification | C2/C4/C5; P7-C/D/F/H; P8-D/G; P9 external dispositions | [Consumer, 3D and qualification plan](DWG_DXF_CONSUMER_3D_QUALIFICATION_SUBPLAN.md) |
| Refactoring and API | Cross-cutting R1–R6, including C++14/ABI, shared internals and source-file decomposition | [Refactoring implementation plan](REFACTORING_IMPLEMENTATION_PLAN.md) |
| Cybersecurity and parser resilience | SEC.1–SEC.5; untrusted DXF/DWG inputs, bounded work, fuzzing, sanitizers and release controls | [Cybersecurity implementation plan](CYBERSECURITY_IMPLEMENTATION_PLAN.md) |

### Required post-commit checkpoint

After every implementation, evidence, plan, or scope commit, run the reporter against the exact commit. It compares the ledger with the actual first parent. Refresh the latest snapshot above and link to it from each affected sub-plan. Retain older snapshots in Git and record acceptance evidence on the affected slice. A checkpoint-only follow-up records the preceding commit.

```sh
python3 -B tools/research/report_subplan_progress.py --revision <commit> --markdown
```

Use `--json` for the same metrics in machine-readable form. Record the bounded change, source and checks used, and which release or support gates the evidence satisfies.

| Measure | Per-commit report |
|---|---|
| Cumulative completion | Show all four plans, including cybersecurity, with completed / active counts, open counts, and the before/after percentages to one display decimal and six calculation decimals. Compute each ratio from the integer counts. |
| Earned progress | List closures and reopenings. Earned units equal closures minus reopenings. Earned percentage points equal `100 × earned units / after-commit active count`. A plan or scope edit with zero closures and reopenings earns **0 units / 0.0% / +0.0 pp**. |
| Scope movement | List added and retired IDs and the active-count delta. Compute the denominator effect at the previous completed count. If a completed slice is retired, record its numerator effect separately at the new denominator. |
| Net ratio movement | Calculate the difference from the integer ratios and report the difference between the displayed one-decimal percentages as a second value. Earned, denominator, and completed-retirement effects sum to the ratio change when both ratios exist. A scoped group also has a membership effect when complete slices enter or leave it. |
| Readiness and remaining work | Show ready, conditional, and blocked counts before and after. Name ready and blocked IDs and keep their prerequisites in the queue. For each touched `progressGroup`, show completed, open, and active child counts with IDs and effects. |
| Integration cadence | Report the ten first-parent commit endpoints, source-changing commits, distinct `src/` and `dwg2dxf/` paths, elapsed seconds, and closures by plan and commit kind. |

The ledger percentage estimates completed outcomes at the current scope. Slice sizes vary, so report the four plan ratios separately. Use the named child checks for partial work. A missing first-parent ledger makes the commit delta unavailable, and an empty active set makes the ratio unavailable.

### Next implementation pass

| Work | Next executable step | Acceptance or prerequisite |
|---|---|---|
| AC1024 ISO LINE/EED reader | No codec slice is ready. `.reader-candidate.frames` is conditional on a physical exact-owner over-cap frame, a source-bound aggregate over-cap set, and final exact-parent binding. | The 60-payload/164-owner and 65-profile scans found no cap witness; maximum measured aggregates were 8,189 and 8,142 bytes. Preserve same-read graph, staged BLOCKS and output eligibility gates. [Readiness recheck](docs/research/p0-c3-iso-reader-candidate-readiness-recheck-2026-12-04.md). |
| Consumer qualification | No consumer slice is ready. Resume when the named producer/profile or C2/C3 prerequisite for a conditional slice is available. | `C4.1.s01` now inventories all 32 object-map handles for one locally generated source. Its block-header suffix and LTYPE conflict remain under `C4.1.s02`; C2/C3 source-to-staged graph closure, output readback and native operations remain separate gates. P7-H, P8-D3 and P8-D2 input inventories are also complete while their independent source/native results remain open. |
| Refactoring and API | No ready R6/R5 slice. `R6.1.s02` is complete with the matched affected-target baseline and the two-predicate private boundary. | Next, complete the R6.2 extraction gates; keep R5 implementation conditional on a proven shipped ABI baseline. [R6.1 evidence](docs/research/r61-filter-build-impact-2026-12-04.md). |
| Parser security | No open security slice is ready. Five conditional slices remain: the next exact DWG count/length owner after the AC1021/AC1024 POLYLINE (MESH) M/N profiles, remaining AC1021 physical range/arithmetic and R2004+ page profiles after the AC1018 system-page extent and existing AC1021 controls, a nested-reference or object-graph cycle owner outside the closed SAB 21800 and AC1015 profiles, residual security work after Binary DXF XRECORD byte groups 280–289 and DICTIONARY byte groups 280/281 framing/CLI gates, and the SEC.5 release gate. The ASCII DXF group 10 record control removes one numeric byte, rejects the truncated real, clears current-record state, publishes no observer record and passes corrected same-reader retry under ASan; it exercises the record parser directly, not the complete entity or file grammar. The generated AC1021 section-map control rejects a page uncompressed extent one byte beyond its section with valid enclosing checksums, no descriptor or callback publication, and corrected full-file retry under ASan. The direct data-page decoder accepts verbatim/RS pages and compressed+RS data, refuses raw-only compressed extents and ambiguous raw/RS extents without CRC evidence while preserving output, then accepts corrected pages on retry; this does not qualify whole-file parsing or independent producers. The generated AC1015 two-node legacy chain terminates with one repeated-handle diagnostic after publishing exactly two callbacks and leaves its following sentinel in ObjectMap; this one-pass walk does not support corrected same-reader retry. Other AC1021 physical ranges and R2004+ profiles remain conditional. The AC1021 POINT, ELLIPSE, ARC and LINE controls retain their complete payloads while shortening only the declared object-data boundary; all four refuse, reset parser state and pass corrected same-instance retry under ASan. The LINE body is 49 bytes; its default extrusion bit is 364–365 and the declared end changes 368→364. These generated controls do not establish outer-file or independent-producer qualification. Other completed count and cycle checks retain their recorded source/profile limits. [ASCII DXF group 10 receipt](docs/research/parser-security-ascii-dxf-group10-truncated-real-2026-12-04.md) · [AC1021 section-map page-extent receipt](docs/research/parser-security-ac1021-section-map-page-extent-2026-12-04.md) · [AC1021 data-page profile receipt](docs/research/parser-security-ac1021-data-page-profile-2026-12-04.md) · [AC1015 legacy entity-chain cycle receipt](docs/research/parser-security-ac1015-legacy-entity-chain-cycle-2026-12-04.md) · [LINE extrusion receipt](docs/research/parser-security-ac1021-line-extrusion-truncation-2026-12-04.md) · [ARC end-angle receipt](docs/research/parser-security-ac1021-arc-end-angle-truncation-2026-12-04.md) · [ELLIPSE end-parameter receipt](docs/research/parser-security-ac1021-ellipse-end-angle-truncation-2026-12-04.md) · [POINT angle-truncation receipt](docs/research/parser-security-ac1021-point-angle-truncation-2026-12-04.md) · [LEADER point-count receipt](docs/research/parser-security-ac1024-leader-point-count-2026-12-04.md) · [SPLINE control-point receipt](docs/research/parser-security-ac1024-spline-control-point-count-2026-12-04.md) · [MLEADER column-size receipt](docs/research/parser-security-ac1024-mleader-column-size-count-2026-12-04.md) · [MLEADER root-count receipt](docs/research/parser-security-ac1024-mleader-root-count-2026-12-04.md) · [MLEADER leader-line receipt](docs/research/parser-security-ac1024-mleader-leader-line-count-2026-12-04.md) · [MLEADER line-point receipt](docs/research/parser-security-ac1024-mleader-line-point-count-2026-12-04.md) · [POLYLINE count receipt](docs/research/parser-security-ac1021-polyline-owned-object-count-2026-12-04.md) · [VIEWPORT string receipt](docs/research/parser-security-ac1024-viewport-string-stream-truncation-2026-12-04.md) · [Binary DXF group 10 CLI receipt](docs/research/parser-security-binary-dxf-group10-cli-output-preservation-2026-12-05.md) · [Binary DXF group 310 CLI receipt](docs/research/parser-security-binary-dxf-group310-cli-output-preservation-2026-12-05.md) · [Binary DXF group 310 size-limit receipt](docs/research/parser-security-binary-dxf-group310-size-limit-2026-12-05.md) · [Binary DXF group 319 CLI receipt](docs/research/parser-security-binary-dxf-group319-cli-output-preservation-2026-12-05.md) · [Binary DXF groups 311–318 CLI receipt](docs/research/parser-security-binary-dxf-group311-318-cli-output-preservation-2026-12-05.md) · [Binary DXF group 1004 XDATA CLI receipt](docs/research/parser-security-binary-dxf-group1004-cli-output-preservation-2026-12-05.md) · [Binary DXF group 1004 XDATA size-limit CLI receipt](docs/research/parser-security-binary-dxf-group1004-size-limit-cli-output-preservation-2026-12-05.md) · [Binary DXF group 1001 XDATA terminator CLI receipt](docs/research/parser-security-binary-dxf-group1001-xdata-terminator-cli-output-preservation-2026-12-05.md) · [Binary DXF groups 1000/1003/1005 XDATA string terminator CLI receipt](docs/research/parser-security-binary-dxf-xdata-string-family-terminator-cli-output-preservation-2026-12-05.md) · [Binary DXF XDATA unknown-type CLI receipt](docs/research/parser-security-binary-dxf-xdata-unknown-type-cli-output-preservation-2026-12-05.md) · [Binary DXF group-1043 double truncation CLI receipt](docs/research/parser-security-binary-dxf-xdata-double-1043-cli-output-preservation-2026-12-05.md) · [Binary DXF group-1044–1059 double truncation CLI receipt](docs/research/parser-security-binary-dxf-xdata-doubles-1044-1059-cli-output-preservation-2026-12-05.md) · [Binary DXF XDATA integer groups 1060–1069 truncation CLI receipt](docs/research/parser-security-binary-dxf-xdata-integers-1060-1069-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD I64 groups 160–169 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-i64-groups-160-169-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD I16 groups 170–179 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-i16-groups-170-179-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD I16 groups 60–79 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-i16-groups-60-79-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD I16 groups 270–279 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-i16-groups-270-279-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD I32 groups 90–99 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-i32-groups-90-99-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD double groups 140–149 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-doubles-140-149-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD text groups 1–4 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-text-1-4-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD text groups 6–9 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-text-6-9-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD text groups 300–309 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-text-300-309-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD points 10–17 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-points-10-17-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD real groups 38–59 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-real-groups-38-59-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD group 102 control-string truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-group102-control-string-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD binary-chunk groups 310–319 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-binary-chunks-310-319-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD handle groups 320–329 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-handles-320-329-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD soft-pointer groups 330–339 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-soft-pointers-330-339-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD hard-pointer groups 340–349 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-hard-pointers-340-349-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD soft-owner groups 350–359 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-soft-owners-350-359-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD hard-owner groups 360–369 truncation CLI receipt](docs/research/parser-security-binary-dxf-xrecord-hard-owners-360-369-cli-output-preservation-2026-12-05.md) · [Binary DXF XRECORD byte groups 280–289 framing CLI receipt](docs/research/parser-security-binary-dxf-xrecord-byte-280-289-framing-cli-output-preservation-2026-12-05.md). |

Two codec inventories are blocked. The sweep slice `P4-C.1.s01` needs an identified AC1027 producer and the native default/nondefault source and paired output. The HEADER slice `P6-E.1.s01` needs version-specific primary producer authority or a source-distinct independent discriminator with the required native state. The existing partial receipts identify the missing inputs. [Sweep owner inventory](docs/research/p4-c-ac1027-sweep-owner-inventory-2026-12-03.md) · [HEADER discriminator inventory](docs/research/p6-e1-header-suffix-discriminator-availability-2026-12-03.json)

The sub-plans own the complete remaining sequence and exit checks for each package gate. [Codec plan](DWG_DXF_CODEC_GRAPH_VERSION_PLAN.md#next-codec-work) · [Consumer plan](DWG_DXF_CONSUMER_3D_QUALIFICATION_SUBPLAN.md#dependencies-and-first-executable-slices) · [ISO frame acceptance](docs/research/p0-c3-iso-reader-candidate-commit-plan-2026-12-02.md#remaining-frames-acceptance-sequence)

## Refactoring and API sub-plan

[R1–R6 implementation details](REFACTORING_IMPLEMENTATION_PLAN.md) define the exact source, helper, ABI and build checks for each move. Refactoring slices support the package gates and are not additional gates. Preserve source compatibility, verify shipped binary ABI explicitly, and share mechanisms only when their ownership, cursor, error and retry contracts match.

## Remaining package gates

The 21 open gates are P4-B/C/D (3), P5-B/D/E/F/G/H/I (7), P6-A/B/C/E/F (5), P7-C/D/F/H (4), and P8-D/G (2). Each gate has an owner, implementation sequence, evidence and exit condition in its linked sub-plan. A dispatch route, generated control or recognized callback is not a support claim; the 15 current claims remain experimental. Gate closure requires the recorded evidence or an explicit, justified scope revision in the support matrix.

<a id="p4--source-bodies-and-graph-closure-3"></a><a id="p5--field-table-rendering-and-constraints-7"></a><a id="p6--version-profiles-preservation-and-public-routes-5"></a><a id="p7--acisacds-and-3d-semantics-4"></a>
P4–P6 are owned by the [codec, graph and version plan](DWG_DXF_CODEC_GRAPH_VERSION_PLAN.md). P7 is owned by the [consumer, 3D and qualification plan](DWG_DXF_CONSUMER_3D_QUALIFICATION_SUBPLAN.md#p7-modeler-acisacds-and-3d).

## P8 · Consumers, packaging and release (2)

P8-D consumer workflows and P8-G freeze and release are owned by the [consumer, 3D and qualification plan](DWG_DXF_CONSUMER_3D_QUALIFICATION_SUBPLAN.md#p8-d-consumers-and-workflows). Track LibreCAD, LibreCAD_3 and FreeCAD separately by exact source, codec, operation, platform and evidence. The clean system-codec check exposed an XREF unwind crash in `cf12e005`; consumer commit `4544d679` contains the tested correction. Final exact-head, native and platform qualification remains open.

## Validation and progress

- Build the touched targets and use existing fast selectors per slice. For DWG primitives start with `libdxfrw_dwg_ac1014_dictionaryvar`, `libdxfrw_enc_reserved_flags_refusal` and `libdxfrw_writer_primitives` as applicable. Run `libdxfrw_dwg_reader_matrix_tests --header-section-bounds` for HEADER framing and `--header-legacy-witness <dwg>` with the locally authored R13/R14 sources when that profile is affected. For graph changes use `libdxfrw_dxf_compact_material_graph`, `libdxfrw_dxf_sparse_material_raw`, `libdxfrw_staged_underlay_links`, `libdxfrw_dwg_image_compound_transaction` or the exact owning test. Confirm CTest selection with `ctest --test-dir <build> -N -R <pattern>` before relying on it. For FIELD/TABLE use `libdxfrw_ac1021_table_content_reference_roles` or `libdxfrw_ac1024_table_content_spec_vectors`. For modeler shell and handoff changes use `libdxfrw_acds_schema_shell_guards`, `libdxfrw_3d_consumer_probe` and `dwg2dxf_freecad_installed_cli_compat` as applicable. Relink statically linked consumers after codec changes. Add ASan when ownership, allocations, spans or lifetime change. Use the full suites at the frozen integration gate or for a defect that warrants broader testing.
- For each behavioral change prove a relevant old failure or refused input, valid existing behavior, destination/state preservation and corrected retry. Independently check physical values and graph links on staged output. Check unsupported versions/profiles, missing or wrong-kind targets, aggregate limits and compose/late-finalization failure where they affect the change. Verify formatting and references for plan-only changes.
- Maintain the frozen executable/test and source inventories. Recompute the implementation digest from staged, tracked inputs after covered changes in a clean isolated checkout of the exact candidate. Configure the canonical CTest inventory there: this workspace has untracked DWGs that CMake can auto-discover. Run any local corpus separately by explicit path; do not delete or accidentally commit user files. Compare the exact hosted CTest name delta when adding or removing registrations. Use `tools/generate_build_inventory.py --check` for CMake, Automake and source-release inventory changes. Source inventory changes only when tracked inventory inputs change. Keep unrelated user changes out of the staged set. [Fast workflow](.github/workflows/parity-fast.yml) · [Digest checker](tools/check_qualification_digest.py)
- R1–R6 are cross-cutting slices, not additional entries in the 21 package-gate count; P9 is advisory. Keep gate-to-evidence references and support status separate from slice progress. Commit small reviewable slices. After implementing each slice update the remaining queue and evidence receipt in that change and remove the completed action; commit, report the commit, test result and progress, and continue with the next unblocked item. Batch compatible pushes to avoid restarting hosted validation. Record implementation-slice progress only when completed and remaining slices use the same denominator. Preserve separate gate and release status. Close a gate only when its exit evidence is recorded or its scope is explicitly revised and recorded in the support matrix.
- Commit DWG/DXF fixtures only if already in LibreCAD/libdxfrw or locally created from scratch. Keep any downloaded, unclear-provenance and derived external specimens outside the repository. User and session instructions govern authorized network actions, pushes and repins; historical process text does not override them. Resume known waits after their named discriminator changes and continue independent ready work. Record source hash and producer identity so an unchanged sample, interpreter, native app or CI run can be reused for the same profile.

## P9 · External-only dispositions

J256, J260, J268, J284, J293 and J295 remain `DEFERRED_EXTERNAL` and advisory; their evidence cannot promote support claims. The [external evidence registry](metadata/external-evidence-resolution-v1.json) defines their lineage. The [P9 sub-plan](DWG_DXF_CONSUMER_3D_QUALIFICATION_SUBPLAN.md#p9-external-only-dispositions-not-support-claims) specifies the remaining intake and qualification work.


## Post-commit progress — `d43789df1dc0`

Commit `d43789df1dc0a7319223a41eaa16d9eb7e6763fb` compared with first parent `21e0e290f1222e49167ea9fb6a8ac43c2ce28c06`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 86/281 (30.6%; ratio 30.604982%) | 86/281 (30.6%; ratio 30.604982%) | 195 → 195 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 8/101 (7.9%; ratio 7.920792%) | 8/101 (7.9%; ratio 7.920792%) | 93 → 93 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 7/38 (18.4%; ratio 18.421053%) | 7/38 (18.4%; ratio 18.421053%) | 31 → 31 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 10 → 10, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P5-I.1.remaining.s02`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 5 → 5, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `C5.3.s01`, `P7-H.s01`, `P8-D2.input.s01`, `P8-D3.input.s01`.
- **refactoring_api:** ready 0 → 0, conditional 31 → 31, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `00c61b000e3f..d43789df1dc0`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 114547 seconds elapsed.
- **codec:** +5 net completed units in the window; closures in source-changing commits 1, other commits 4.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `7aa9f945c919`

Commit `7aa9f945c919b68bc5d3c46e0ae5ae50afa4c214` compared with first parent `16bbfaaa8cfc1a652700f6fed544400cf08d2652`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 8/101 (7.9%; ratio 7.920792%) | 9/101 (8.9%; ratio 8.910891%) | 93 → 92 | +1 | +1 units, +0.990099 pp (shown +1.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.990099 pp | +1.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 2/5 (40.0%; ratio 40.000000%) | 2/5 (40.0%; ratio 40.000000%) | 3 → 3 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate.frames`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 5 → 4, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `C5.3.s01`, `P8-D2.input.s01`, `P8-D3.input.s01`.
  - closed: `P7-H.s01`.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 3 → 3, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `ce4e1eed24ba..7aa9f945c919`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 117065 seconds elapsed.
- **codec:** +4 net completed units in the window; closures in source-changing commits 0, other commits 4.
- **consumer_3d_qualification:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **refactoring_api:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **cybersecurity:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `d43789df1dc0`

Commit `d43789df1dc0a7319223a41eaa16d9eb7e6763fb` compared with first parent `21e0e290f1222e49167ea9fb6a8ac43c2ce28c06`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 86/281 (30.6%; ratio 30.604982%) | 86/281 (30.6%; ratio 30.604982%) | 195 → 195 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 8/101 (7.9%; ratio 7.920792%) | 8/101 (7.9%; ratio 7.920792%) | 93 → 93 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 7/38 (18.4%; ratio 18.421053%) | 7/38 (18.4%; ratio 18.421053%) | 31 → 31 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 10 → 10, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P5-I.1.remaining.s02`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 5 → 5, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `C5.3.s01`, `P7-H.s01`, `P8-D2.input.s01`, `P8-D3.input.s01`.
- **refactoring_api:** ready 0 → 0, conditional 31 → 31, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `00c61b000e3f..d43789df1dc0`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 114547 seconds elapsed.
- **codec:** +5 net completed units in the window; closures in source-changing commits 1, other commits 4.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `41ac4c25e71a`

Commit `41ac4c25e71ae93d87c903f5f9273aae90b18f83` compared with first parent `d43789df1dc0a7319223a41eaa16d9eb7e6763fb`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 86/281 (30.6%; ratio 30.604982%) | 87/281 (31.0%; ratio 30.960854%) | 195 → 194 | +1 | +1 units, +0.355872 pp (shown +0.4 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.355872 pp | +0.4 pp |
| `consumer_3d_qualification` | 8/101 (7.9%; ratio 7.920792%) | 8/101 (7.9%; ratio 7.920792%) | 93 → 93 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 7/38 (18.4%; ratio 18.421053%) | 7/38 (18.4%; ratio 18.421053%) | 31 → 31 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 10 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
  - closed: `P5-I.1.remaining.s02`.
- **consumer_3d_qualification:** ready 5 → 5, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `C5.3.s01`, `P7-H.s01`, `P8-D2.input.s01`, `P8-D3.input.s01`.
- **refactoring_api:** ready 0 → 0, conditional 31 → 31, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `0fb26e1a0d2b..41ac4c25e71a`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 114437 seconds elapsed.
- **codec:** +6 net completed units in the window; closures in source-changing commits 1, other commits 5.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `970866e38f95`

Commit `970866e38f9597d461d5e50e1ddb0499e14e7338` compared with first parent `41ac4c25e71ae93d87c903f5f9273aae90b18f83`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 8/101 (7.9%; ratio 7.920792%) | 8/101 (7.9%; ratio 7.920792%) | 93 → 93 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 7/38 (18.4%; ratio 18.421053%) | 7/38 (18.4%; ratio 18.421053%) | 31 → 31 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 0/0 (n/a; ratio n/a) | 1/5 (20.0%; ratio 20.000000%) | 0 → 4 | +1 | +1 units, +20.000000 pp (shown +20.0 pp) | n/a (denominator +5) | +0.000000 pp | n/a | n/a |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 5 → 5, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `C5.3.s01`, `P7-H.s01`, `P8-D2.input.s01`, `P8-D3.input.s01`.
- **refactoring_api:** ready 0 → 0, conditional 31 → 31, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 1, conditional 0 → 3, blocked 0 → 0; next ready: `SEC.2.long-campaign-asan-ubsan`.
  - closed: `SEC.1.surface-inventory`.
  - added: `SEC.1.surface-inventory`, `SEC.2.long-campaign-asan-ubsan`, `SEC.3.coverage-guided-drivers`, `SEC.4.hostile-record-corpus`, `SEC.5.security-release-gate`.

### Implementation speed
First-parent window `5f3835d3d5bc..970866e38f95`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 115315 seconds elapsed.
- **codec:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `5ba064cab0c1`

Commit `5ba064cab0c14d41fe45bc53cf40ac8ee9fde9af` compared with first parent `970866e38f9597d461d5e50e1ddb0499e14e7338`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 8/101 (7.9%; ratio 7.920792%) | 8/101 (7.9%; ratio 7.920792%) | 93 → 93 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 7/38 (18.4%; ratio 18.421053%) | 7/38 (18.4%; ratio 18.421053%) | 31 → 31 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 1/5 (20.0%; ratio 20.000000%) | 2/5 (40.0%; ratio 40.000000%) | 4 → 3 | +1 | +1 units, +20.000000 pp (shown +20.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +20.000000 pp | +20.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 5 → 5, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `C5.3.s01`, `P7-H.s01`, `P8-D2.input.s01`, `P8-D3.input.s01`.
- **refactoring_api:** ready 0 → 0, conditional 31 → 31, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 1 → 0, conditional 3 → 3, blocked 0 → 0; next ready: —.
  - closed: `SEC.2.long-campaign-asan-ubsan`.

### Implementation speed
First-parent window `d2bfce190f01..5ba064cab0c1`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 115010 seconds elapsed.
- **codec:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `16bbfaaa8cfc`

Commit `16bbfaaa8cfc1a652700f6fed544400cf08d2652` compared with first parent `5ba064cab0c14d41fe45bc53cf40ac8ee9fde9af`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 8/101 (7.9%; ratio 7.920792%) | 8/101 (7.9%; ratio 7.920792%) | 93 → 93 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 7/38 (18.4%; ratio 18.421053%) | 8/38 (21.1%; ratio 21.052632%) | 31 → 30 | +1 | +1 units, +2.631579 pp (shown +2.6 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +2.631579 pp | +2.7 pp |
| `cybersecurity` | 2/5 (40.0%; ratio 40.000000%) | 2/5 (40.0%; ratio 40.000000%) | 3 → 3 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 5 → 5, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `C5.3.s01`, `P7-H.s01`, `P8-D2.input.s01`, `P8-D3.input.s01`.
- **refactoring_api:** ready 0 → 0, conditional 31 → 30, blocked 0 → 0; next ready: —.
  - closed: `R6.1.s02`.
- **cybersecurity:** ready 0 → 0, conditional 3 → 3, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `e49d4a9f3d31..16bbfaaa8cfc`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 116288 seconds elapsed.
- **codec:** +4 net completed units in the window; closures in source-changing commits 0, other commits 4.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **cybersecurity:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `6802c5b1b26e`

Commit `6802c5b1b26e98328341f424ec81cf7a4e5bf869` compared with first parent `7aa9f945c919b68bc5d3c46e0ae5ae50afa4c214`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 9/101 (8.9%; ratio 8.910891%) | 10/101 (9.9%; ratio 9.900990%) | 92 → 91 | +1 | +1 units, +0.990099 pp (shown +1.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.990099 pp | +1.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 2/5 (40.0%; ratio 40.000000%) | 2/5 (40.0%; ratio 40.000000%) | 3 → 3 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate.frames`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 4 → 3, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `P8-D2.input.s01`, `P8-D3.input.s01`.
  - closed: `C5.3.s01`.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 3 → 3, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `68adb007b65a..6802c5b1b26e`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 116982 seconds elapsed.
- **codec:** +3 net completed units in the window; closures in source-changing commits 0, other commits 3.
- **consumer_3d_qualification:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
- **refactoring_api:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **cybersecurity:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `3730d5954563`

Commit `3730d5954563c4ee073719b5662bd0cbc10cd8f8` compared with first parent `6802c5b1b26e98328341f424ec81cf7a4e5bf869`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 10/101 (9.9%; ratio 9.900990%) | 11/101 (10.9%; ratio 10.891089%) | 91 → 90 | +1 | +1 units, +0.990099 pp (shown +1.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.990099 pp | +1.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 2/5 (40.0%; ratio 40.000000%) | 2/5 (40.0%; ratio 40.000000%) | 3 → 3 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate.frames`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
+- **consumer_3d_qualification:** ready 3 → 2, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `P8-D2.input.s01`.
+  - closed: `P8-D3.input.s01`.
+- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
+- **cybersecurity:** ready 0 → 0, conditional 3 → 3, blocked 0 → 0; next ready: —.
+
+### Implementation speed
+First-parent window `d77b5084e5d5..3730d5954563`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 116712 seconds elapsed.
+- **codec:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
+- **consumer_3d_qualification:** +3 net completed units in the window; closures in source-changing commits 0, other commits 3.
+- **refactoring_api:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
+- **cybersecurity:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
+Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `a716cb0b2c43`

Commit `a716cb0b2c432c73e8339380014f7d30ea5cf624` compared with first parent `3730d5954563c4ee073719b5662bd0cbc10cd8f8`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 11/101 (10.9%; ratio 10.891089%) | 12/101 (11.9%; ratio 11.881188%) | 90 → 89 | +1 | +1 units, +0.990099 pp (shown +1.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.990099 pp | +1.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 2/5 (40.0%; ratio 40.000000%) | 2/5 (40.0%; ratio 40.000000%) | 3 → 3 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 2 → 1, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`.
  - closed: `P8-D2.input.s01`.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 3 → 3, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `21e0e290f122..a716cb0b2c43`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 115839 seconds elapsed.
- **codec:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
- **consumer_3d_qualification:** +4 net completed units in the window; closures in source-changing commits 0, other commits 4.
- **refactoring_api:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **cybersecurity:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `508b39448bca`

Commit `508b39448bca68e867bbe615a85d947b6a31865c` compared with first parent `a716cb0b2c432c73e8339380014f7d30ea5cf624`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 12/101 (11.9%; ratio 11.881188%) | 13/101 (12.9%; ratio 12.871287%) | 89 → 88 | +1 | +1 units, +0.990099 pp (shown +1.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.990099 pp | +1.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 2/5 (40.0%; ratio 40.000000%) | 2/5 (40.0%; ratio 40.000000%) | 3 → 3 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 1 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
  - closed: `C4.1.s01`.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 3 → 3, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `d43789df1dc0..508b39448bca`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 8458 seconds elapsed.
- **codec:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **consumer_3d_qualification:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **refactoring_api:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **cybersecurity:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `998513a65deb`

Commit `998513a65deb5af073eebf2a42664955b5481df8` compared with first parent `508b39448bca68e867bbe615a85d947b6a31865c`. This commit is **source-changing**; source paths: `src/drw_header.h`.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 2/5 (40.0%; ratio 40.000000%) | 3/5 (60.0%; ratio 60.000000%) | 3 → 2 | +1 | +1 units, +20.000000 pp (shown +20.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +20.000000 pp | +20.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 3 → 2, blocked 0 → 0; next ready: —.
  - closed: `SEC.3.coverage-guided-drivers`.

### Implementation speed
First-parent window `41ac4c25e71a..998513a65deb`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 10059 seconds elapsed.
- **codec:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **consumer_3d_qualification:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **refactoring_api:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **cybersecurity:** +3 net completed units in the window; closures in source-changing commits 1, other commits 2.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `d3841ade83f8`

Commit `d3841ade83f85a803f9c317f0239fa580a6f4b93` compared with first parent `998513a65deb5af073eebf2a42664955b5481df8`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 3/5 (60.0%; ratio 60.000000%) | 4/9 (44.4%; ratio 44.444444%) | 2 → 5 | +1 | +1 units, +11.111111 pp (shown +11.1 pp) | -26.666667 pp (denominator +4) | +0.000000 pp | -15.555556 pp | -15.6 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 2 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.dxf-budget-corpus`.
  - added: `SEC.4.dwg-count-length-corpus`, `SEC.4.dwg-page-decompression-corpus`, `SEC.4.dxf-budget-corpus`, `SEC.4.reference-cycle-corpus`, `SEC.4.truncation-retry-corpus`.
  - retired: `SEC.4.hostile-record-corpus`.

### Implementation speed
First-parent window `970866e38f95..d3841ade83f8`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 10137 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **refactoring_api:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **cybersecurity:** +4 net completed units in the window; closures in source-changing commits 1, other commits 3.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `867b01f5e3d6`

Commit `867b01f5e3d635c998f930caebeab18d6dcd65f3` compared with first parent `d3841ade83f85a803f9c317f0239fa580a6f4b93`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 4/9 (44.4%; ratio 44.444444%) | 5/10 (50.0%; ratio 50.000000%) | 5 → 5 | +1 | +1 units, +10.000000 pp (shown +10.0 pp) | -4.444444 pp (denominator +1) | +0.000000 pp | +5.555556 pp | +5.6 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.dwg-object-map-budget-corpus`.
  - added: `SEC.4.dwg-object-map-budget-corpus`, `SEC.4.dwg-versioned-count-length-corpus`.
  - retired: `SEC.4.dwg-count-length-corpus`.

### Implementation speed
First-parent window `5ba064cab0c1..867b01f5e3d6`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 10130 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **refactoring_api:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **cybersecurity:** +4 net completed units in the window; closures in source-changing commits 1, other commits 3.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `cc136ac78ab6`

Commit `cc136ac78ab65efd39ae9a3af1efe523738ae386` compared with first parent `867b01f5e3d635c998f930caebeab18d6dcd65f3`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 5/10 (50.0%; ratio 50.000000%) | 6/11 (54.5%; ratio 54.545455%) | 5 → 5 | +1 | +1 units, +9.090909 pp (shown +9.1 pp) | -4.545455 pp (denominator +1) | +0.000000 pp | +4.545455 pp | +4.5 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-solid-trace-truncation-corpus`.
  - added: `SEC.4.ac1021-solid-trace-truncation-corpus`, `SEC.4.remaining-truncation-retry-corpus`.
  - retired: `SEC.4.truncation-retry-corpus`.

### Implementation speed
First-parent window `16bbfaaa8cfc..cc136ac78ab6`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 8773 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **refactoring_api:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **cybersecurity:** +4 net completed units in the window; closures in source-changing commits 1, other commits 3.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `189dd8b4639c`

Commit `189dd8b4639ce5d543c161882721d3fcf1b46148` compared with first parent `cc136ac78ab65efd39ae9a3af1efe523738ae386`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 6/11 (54.5%; ratio 54.545455%) | 7/12 (58.3%; ratio 58.333333%) | 5 → 5 | +1 | +1 units, +8.333333 pp (shown +8.3 pp) | -4.545455 pp (denominator +1) | +0.000000 pp | +3.787879 pp | +3.8 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1012-ac1014-table-truncation-corpus`.
  - added: `SEC.4.ac1012-ac1014-table-truncation-corpus`, `SEC.4.remaining-dxf-dwg-truncation-corpus`.
  - retired: `SEC.4.remaining-truncation-retry-corpus`.

### Implementation speed
First-parent window `7aa9f945c919..189dd8b4639c`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 7933 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +5 net completed units in the window; closures in source-changing commits 1, other commits 4.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `eca35c8172af`

Commit `eca35c8172af36883e431397d884624b61891908` compared with first parent `189dd8b4639ce5d543c161882721d3fcf1b46148`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 7/12 (58.3%; ratio 58.333333%) | 8/13 (61.5%; ratio 61.538462%) | 5 → 5 | +1 | +1 units, +7.692308 pp (shown +7.7 pp) | -4.487179 pp (denominator +1) | +0.000000 pp | +3.205128 pp | +3.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-vertex-truncation-corpus`.
  - added: `SEC.4.ac1021-vertex-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-corpus`.
  - retired: `SEC.4.remaining-dxf-dwg-truncation-corpus`.

### Implementation speed
First-parent window `6802c5b1b26e..eca35c8172af`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 7543 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +4 net completed units in the window; closures in source-changing commits 0, other commits 4.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +6 net completed units in the window; closures in source-changing commits 1, other commits 5.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `a57f97b05392`

Commit `a57f97b053929841a41eeea0984ab5d7465d7dfa` compared with first parent `eca35c8172af36883e431397d884624b61891908`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 8/13 (61.5%; ratio 61.538462%) | 9/14 (64.3%; ratio 64.285714%) | 5 → 5 | +1 | +1 units, +7.142857 pp (shown +7.1 pp) | -4.395604 pp (denominator +1) | +0.000000 pp | +2.747253 pp | +2.8 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.dwg-decompressor-size-bounds-corpus`.
  - added: `SEC.4.dwg-decompressor-size-bounds-corpus`, `SEC.4.dwg-page-profile-corpus`.
  - retired: `SEC.4.dwg-page-decompression-corpus`.

### Implementation speed
First-parent window `3730d5954563..a57f97b05392`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 7712 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +3 net completed units in the window; closures in source-changing commits 0, other commits 3.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +7 net completed units in the window; closures in source-changing commits 1, other commits 6.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `4cf8631acf06`

Commit `4cf8631acf065330c44ce9f69334e68422c0acce` compared with first parent `a57f97b053929841a41eeea0984ab5d7465d7dfa`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 9/14 (64.3%; ratio 64.285714%) | 10/15 (66.7%; ratio 66.666667%) | 5 → 5 | +1 | +1 units, +6.666667 pp (shown +6.7 pp) | -4.285714 pp (denominator +1) | +0.000000 pp | +2.380952 pp | +2.4 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ascii-binary-dxf-whole-source-truncation-corpus`.
  - added: `SEC.4.ascii-binary-dxf-whole-source-truncation-corpus`, `SEC.4.other-dxf-dwg-truncation-corpus`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-corpus`.

### Implementation speed
First-parent window `a716cb0b2c43..4cf8631acf06`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 7582 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +8 net completed units in the window; closures in source-changing commits 1, other commits 7.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `286286bb6abd`

Commit `286286bb6abd7b37429be022d243a6b33f8a7df7` compared with first parent `4cf8631acf065330c44ce9f69334e68422c0acce`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 10/15 (66.7%; ratio 66.666667%) | 11/16 (68.8%; ratio 68.750000%) | 5 → 5 | +1 | +1 units, +6.250000 pp (shown +6.2 pp) | -4.166667 pp (denominator +1) | +0.000000 pp | +2.083333 pp | +2.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-ltype-control-owned-count-corpus`.
  - added: `SEC.4.ac1024-ltype-control-owned-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-corpus`.
  - retired: `SEC.4.dwg-versioned-count-length-corpus`.

### Implementation speed
First-parent window `508b39448bca..286286bb6abd`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 7105 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +9 net completed units in the window; closures in source-changing commits 1, other commits 8.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `7a6cd09c1591`

Commit `7a6cd09c1591f6862851e2499a27d56fa88eecad` compared with first parent `286286bb6abd7b37429be022d243a6b33f8a7df7`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 11/16 (68.8%; ratio 68.750000%) | 12/17 (70.6%; ratio 70.588235%) | 5 → 5 | +1 | +1 units, +5.882353 pp (shown +5.9 pp) | -4.044118 pp (denominator +1) | +0.000000 pp | +1.838235 pp | +1.8 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-circle-arc-truncation-corpus`.
  - added: `SEC.4.ac1021-circle-arc-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-circle-arc`.
  - retired: `SEC.4.other-dxf-dwg-truncation-corpus`.

### Implementation speed
First-parent window `998513a65deb..7a6cd09c1591`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 1 distinct source path; 5305 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 1, other commits 9.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `f582873038bc`

Commit `f582873038bc25a69e66c6607203d0c363862107` compared with first parent `7a6cd09c1591f6862851e2499a27d56fa88eecad`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 12/17 (70.6%; ratio 70.588235%) | 13/18 (72.2%; ratio 72.222222%) | 5 → 5 | +1 | +1 units, +5.555556 pp (shown +5.6 pp) | -3.921569 pp (denominator +1) | +0.000000 pp | +1.633987 pp | +1.6 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-block-record-owned-count-corpus`.
  - added: `SEC.4.ac1024-block-record-owned-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-block-record`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-corpus`.

### Implementation speed
First-parent window `d3841ade83f8..f582873038bc`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5552 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `5c24c5d341ee`

Commit `5c24c5d341ee1f4e13b062dd4179b1de5a025ab5` compared with first parent `f582873038bc25a69e66c6607203d0c363862107`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 13/18 (72.2%; ratio 72.222222%) | 14/19 (73.7%; ratio 73.684211%) | 5 → 5 | +1 | +1 units, +5.263158 pp (shown +5.3 pp) | -3.801170 pp (denominator +1) | +0.000000 pp | +1.461988 pp | +1.5 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-block-record-insert-count-corpus`.
  - added: `SEC.4.ac1024-block-record-insert-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-block-record-insert`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-block-record`.

### Implementation speed
First-parent window `867b01f5e3d6..5c24c5d341ee`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5674 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `9cff96057ae6`

Commit `9cff96057ae6daba9e3fa66f2888351b9997a08c` compared with first parent `5c24c5d341ee1f4e13b062dd4179b1de5a025ab5`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 14/19 (73.7%; ratio 73.684211%) | 15/20 (75.0%; ratio 75.000000%) | 5 → 5 | +1 | +1 units, +5.000000 pp (shown +5.0 pp) | -3.684211 pp (denominator +1) | +0.000000 pp | +1.315789 pp | +1.3 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-block-record-preview-length-corpus`.
  - added: `SEC.4.ac1024-block-record-preview-length-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-block-record-preview`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-block-record-insert`.

### Implementation speed
First-parent window `cc136ac78ab6..9cff96057ae6`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5767 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `e9725dbcd419`

Commit `e9725dbcd4199c5b49c8936a5919b0d196794a70` compared with first parent `9cff96057ae6daba9e3fa66f2888351b9997a08c`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 15/20 (75.0%; ratio 75.000000%) | 16/21 (76.2%; ratio 76.190476%) | 5 → 5 | +1 | +1 units, +4.761905 pp (shown +4.8 pp) | -3.571429 pp (denominator +1) | +0.000000 pp | +1.190476 pp | +1.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-block-record-reactor-count-corpus`.
  - added: `SEC.4.ac1024-block-record-reactor-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-block-record-reactors`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-block-record-preview`.

### Implementation speed
First-parent window `189dd8b4639c..e9725dbcd419`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6189 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `4d1c11db82b8`

Commit `4d1c11db82b8d6e1fe9991875d56d14a8547c358` compared with first parent `e9725dbcd4199c5b49c8936a5919b0d196794a70`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 16/21 (76.2%; ratio 76.190476%) | 17/22 (77.3%; ratio 77.272727%) | 5 → 5 | +1 | +1 units, +4.545455 pp (shown +4.5 pp) | -3.463203 pp (denominator +1) | +0.000000 pp | +1.082251 pp | +1.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-group-handle-count-corpus`.
  - added: `SEC.4.ac1024-group-handle-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-group-handles`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-block-record-reactors`.

### Implementation speed
First-parent window `eca35c8172af..4d1c11db82b8`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6538 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `594d69875cfd`

Commit `594d69875cfd2fefb8ec7bd0ff92fbd4d9f94732` compared with first parent `4d1c11db82b8d6e1fe9991875d56d14a8547c358`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 17/22 (77.3%; ratio 77.272727%) | 18/23 (78.3%; ratio 78.260870%) | 5 → 5 | +1 | +1 units, +4.347826 pp (shown +4.3 pp) | -3.359684 pp (denominator +1) | +0.000000 pp | +0.988142 pp | +1.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-table-geometry-cell-count-corpus`.
  - added: `SEC.4.ac1024-table-geometry-cell-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-table-geometry`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-group-handles`.

### Implementation speed
First-parent window `a57f97b05392..594d69875cfd`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6767 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `1dfda618ec57`

Commit `1dfda618ec57eed150d59b49594d6cfa300c2766` compared with first parent `594d69875cfd2fefb8ec7bd0ff92fbd4d9f94732`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 18/23 (78.3%; ratio 78.260870%) | 19/24 (79.2%; ratio 79.166667%) | 5 → 5 | +1 | +1 units, +4.166667 pp (shown +4.2 pp) | -3.260870 pp (denominator +1) | +0.000000 pp | +0.905797 pp | +0.9 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-spatial-filter-point-count-corpus`.
  - added: `SEC.4.ac1024-spatial-filter-point-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-spatial-filter`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-table-geometry`.

### Implementation speed
First-parent window `4cf8631acf06..1dfda618ec57`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6620 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `ae1963b60231`

Commit `ae1963b602317ada9d891d75b48a040f6b5b1ea5` compared with first parent `1dfda618ec57eed150d59b49594d6cfa300c2766`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 19/24 (79.2%; ratio 79.166667%) | 20/25 (80.0%; ratio 80.000000%) | 5 → 5 | +1 | +1 units, +4.000000 pp (shown +4.0 pp) | -3.166667 pp (denominator +1) | +0.000000 pp | +0.833333 pp | +0.8 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-dictionary-item-count-corpus`.
  - added: `SEC.4.ac1024-dictionary-item-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-dictionary`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-spatial-filter`.

### Implementation speed
First-parent window `286286bb6abd..ae1963b60231`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6803 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `05fe25281e40`

Commit `05fe25281e40ba132bbcbf66ee044e06ed453f64` compared with first parent `ae1963b602317ada9d891d75b48a040f6b5b1ea5`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 20/25 (80.0%; ratio 80.000000%) | 21/26 (80.8%; ratio 80.769231%) | 5 → 5 | +1 | +1 units, +3.846154 pp (shown +3.8 pp) | -3.076923 pp (denominator +1) | +0.000000 pp | +0.769231 pp | +0.8 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-field-list-count-corpus`.
  - added: `SEC.4.ac1024-field-list-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-field-list`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-dictionary`.

### Implementation speed
First-parent window `7a6cd09c1591..05fe25281e40`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 7190 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `7c24184d688c`

Commit `7c24184d688c65a01533e031c38b60d00d987b76` compared with first parent `05fe25281e40ba132bbcbf66ee044e06ed453f64`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 21/26 (80.8%; ratio 80.769231%) | 22/27 (81.5%; ratio 81.481481%) | 5 → 5 | +1 | +1 units, +3.703704 pp (shown +3.7 pp) | -2.991453 pp (denominator +1) | +0.000000 pp | +0.712251 pp | +0.7 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-sortents-table-entry-count-corpus`.
  - added: `SEC.4.ac1024-sortents-table-entry-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-sortents-table`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-field-list`.

### Implementation speed
First-parent window `f582873038bc..7c24184d688c`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6302 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `27c2592f8f71`

Commit `27c2592f8f719aee942c5b7a0c89bb8de7859685` compared with first parent `7c24184d688c65a01533e031c38b60d00d987b76`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 22/27 (81.5%; ratio 81.481481%) | 23/28 (82.1%; ratio 82.142857%) | 5 → 5 | +1 | +1 units, +3.571429 pp (shown +3.6 pp) | -2.910053 pp (denominator +1) | +0.000000 pp | +0.661376 pp | +0.6 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-cell-style-map-count-corpus`.
  - added: `SEC.4.ac1021-cell-style-map-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-cell-style-map`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-sortents-table`.

### Implementation speed
First-parent window `5c24c5d341ee..27c2592f8f71`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6447 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `4c6b36624334`

Commit `4c6b36624334759d1d4bc9887d7b09d610db8c04` compared with first parent `27c2592f8f719aee942c5b7a0c89bb8de7859685`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 23/28 (82.1%; ratio 82.142857%) | 24/29 (82.8%; ratio 82.758621%) | 5 → 5 | +1 | +1 units, +3.448276 pp (shown +3.4 pp) | -2.832512 pp (denominator +1) | +0.000000 pp | +0.615764 pp | +0.7 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-field-handle-counts-corpus`.
  - added: `SEC.4.ac1021-field-handle-counts-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-field-handle-counts`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-cell-style-map`.

### Implementation speed
First-parent window `9cff96057ae6..4c6b36624334`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6705 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `73939e3f7c44`

Commit `73939e3f7c443680366c8ae90ba7a4ad1afac3fa` compared with first parent `4c6b36624334759d1d4bc9887d7b09d610db8c04`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 24/29 (82.8%; ratio 82.758621%) | 25/30 (83.3%; ratio 83.333333%) | 5 → 5 | +1 | +1 units, +3.333333 pp (shown +3.3 pp) | -2.758621 pp (denominator +1) | +0.000000 pp | +0.574713 pp | +0.5 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1032-table-style-count-corpus`.
  - added: `SEC.4.ac1032-table-style-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-table-style-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-field-handle-counts`.

### Implementation speed
First-parent window `e9725dbcd419..73939e3f7c44`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6935 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `3ce0a84f8df2`

Commit `3ce0a84f8df299302c8944fd376b87ea3f0876d7` compared with first parent `ca12acd3d7140c338782d81377577fc6b75533d8`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 26/31 (83.9%; ratio 83.870968%) | 27/32 (84.4%; ratio 84.375000%) | 5 → 5 | +1 | +1 units, +3.125000 pp (shown +3.1 pp) | -2.620968 pp (denominator +1) | +0.000000 pp | +0.504032 pp | +0.5 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-spline-knot-count-corpus`.
  - added: `SEC.4.ac1024-spline-knot-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-spline-knot-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-layer-index-entry-count`.

### Implementation speed
First-parent window `594d69875cfd..3ce0a84f8df2`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6888 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `20441abfbc32`

Commit `20441abfbc32e6ef874bec67acff1bd8f42d7448` compared with first parent `3ce0a84f8df299302c8944fd376b87ea3f0876d7`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 27/32 (84.4%; ratio 84.375000%) | 28/33 (84.8%; ratio 84.848485%) | 5 → 5 | +1 | +1 units, +3.030303 pp (shown +3.0 pp) | -2.556818 pp (denominator +1) | +0.000000 pp | +0.473485 pp | +0.4 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-spline-fit-point-count-corpus`.
  - added: `SEC.4.ac1024-spline-fit-point-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-spline-fit-point-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-spline-knot-count`.

### Implementation speed
First-parent window `1dfda618ec57..20441abfbc32`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6837 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `a8cbece86ccc`

Commit `a8cbece86ccc16e575d156d1a197a8718f4b422a` compared with first parent `20441abfbc32e6ef874bec67acff1bd8f42d7448`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 28/33 (84.8%; ratio 84.848485%) | 29/34 (85.3%; ratio 85.294118%) | 5 → 5 | +1 | +1 units, +2.941176 pp (shown +2.9 pp) | -2.495544 pp (denominator +1) | +0.000000 pp | +0.445633 pp | +0.5 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-spline-fit-point-tail-truncation-corpus`.
  - added: `SEC.4.ac1024-spline-fit-point-tail-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-spline-fit-point-tail`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-circle-arc`.

### Implementation speed
First-parent window `ae1963b60231..a8cbece86ccc`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6391 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `7c5f9684ecf4`

Commit `7c5f9684ecf49d94ee5214254b2b3a0ca418b9a6` compared with first parent `a8cbece86ccc16e575d156d1a197a8718f4b422a`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 29/34 (85.3%; ratio 85.294118%) | 30/35 (85.7%; ratio 85.714286%) | 5 → 5 | +1 | +1 units, +2.857143 pp (shown +2.9 pp) | -2.436975 pp (denominator +1) | +0.000000 pp | +0.420168 pp | +0.4 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-geodata-face-count-corpus`.
  - added: `SEC.4.ac1024-geodata-face-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-geodata-face-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-spline-fit-point-count`.

### Implementation speed
First-parent window `05fe25281e40..7c5f9684ecf4`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6398 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `160e00b67e45`

Commit `160e00b67e451647ef4faf8bf6c649b14691ee9d` compared with first parent `7c5f9684ecf49d94ee5214254b2b3a0ca418b9a6`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 30/35 (85.7%; ratio 85.714286%) | 31/36 (86.1%; ratio 86.111111%) | 5 → 5 | +1 | +1 units, +2.777778 pp (shown +2.8 pp) | -2.380952 pp (denominator +1) | +0.000000 pp | +0.396825 pp | +0.4 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-geodata-point-count-corpus`.
  - added: `SEC.4.ac1024-geodata-point-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-geodata-point-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-geodata-face-count`.

### Implementation speed
First-parent window `7c24184d688c..160e00b67e45`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6445 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `7350d35b5ae8`

Commit `7350d35b5ae82f93b1c6f3982f45ecf04b30182b` compared with first parent `160e00b67e451647ef4faf8bf6c649b14691ee9d`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 31/36 (86.1%; ratio 86.111111%) | 32/37 (86.5%; ratio 86.486486%) | 5 → 5 | +1 | +1 units, +2.702703 pp (shown +2.7 pp) | -2.327327 pp (denominator +1) | +0.000000 pp | +0.375375 pp | +0.4 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator. These effects sum to the ratio-derived net change. Rounded display change uses one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-idbuffer-object-id-count-corpus`.
  - added: `SEC.4.ac1024-idbuffer-object-id-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-idbuffer-object-id-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-geodata-point-count`.

### Implementation speed
First-parent window `27c2592f8f71..7350d35b5ae8`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6413 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `829acd18cb0a`

Commit `829acd18cb0a641eca1cf239af8146acae2a35a2` compared with first parent `7350d35b5ae82f93b1c6f3982f45ecf04b30182b`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 32/37 (86.5%; ratio 86.486486%) | 33/38 (86.8%; ratio 86.842105%) | 5 → 5 | +1 | +1 units, +2.631579 pp (shown +2.6 pp) | -2.275960 pp (denominator +1) | +0.000000 pp | +0.355619 pp | +0.3 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator. These effects sum to the ratio-derived net change. Rounded display change uses one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-hatch-boundary-path-count-corpus`.
  - added: `SEC.4.ac1024-hatch-boundary-path-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-boundary-path-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-idbuffer-object-id-count`.

### Implementation speed
First-parent window `4c6b36624334..829acd18cb0a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6284 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `309caf64eafc`

Commit `309caf64eafc45d9cd945583438f7abf48d20520` compared with first parent `829acd18cb0a641eca1cf239af8146acae2a35a2`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 33/38 (86.8%; ratio 86.842105%) | 34/39 (87.2%; ratio 87.179487%) | 5 → 5 | +1 | +1 units, +2.564103 pp (shown +2.6 pp) | -2.226721 pp (denominator +1) | +0.000000 pp | +0.337382 pp | +0.4 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator. These effects sum to the ratio-derived net change. Rounded display change uses one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-hatch-polyline-vertex-count-corpus`.
  - added: `SEC.4.ac1024-hatch-polyline-vertex-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-polyline-vertex-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-boundary-path-count`.

### Implementation speed
First-parent window `73939e3f7c44..309caf64eafc`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5638 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `dcab7d853c01`

Commit `dcab7d853c0197602c8d6766aba6f52743746b52` compared with first parent `309caf64eafc45d9cd945583438f7abf48d20520`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 34/39 (87.2%; ratio 87.179487%) | 35/40 (87.5%; ratio 87.500000%) | 5 → 5 | +1 | +1 units, +2.500000 pp (shown +2.5 pp) | -2.179487 pp (denominator +1) | +0.000000 pp | +0.320513 pp | +0.3 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-hatch-boundary-handle-count-corpus`.
  - added: `SEC.4.ac1024-hatch-boundary-handle-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-boundary-handle-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-polyline-vertex-count`.

### Implementation speed
First-parent window `ca12acd3d714..dcab7d853c01`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5460 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `e9fcae07c16a`

Commit `e9fcae07c16aa57012700cf616f2a13a0b50915e` compared with first parent `dcab7d853c0197602c8d6766aba6f52743746b52`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 35/40 (87.5%; ratio 87.500000%) | 36/41 (87.8%; ratio 87.804878%) | 5 → 5 | +1 | +1 units, +2.439024 pp (shown +2.4 pp) | -2.134146 pp (denominator +1) | +0.000000 pp | +0.304878 pp | +0.3 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-hatch-pattern-dash-count-corpus`.
  - added: `SEC.4.ac1021-hatch-pattern-dash-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-pattern-dash-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-boundary-handle-count`.

### Implementation speed
First-parent window `3ce0a84f8df2..e9fcae07c16a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5645 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `f2eb67cf0dc2`

Commit `f2eb67cf0dc2c9b4cfd8c53ca540b9a8025f1655` compared with first parent `e9fcae07c16aa57012700cf616f2a13a0b50915e`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 36/41 (87.8%; ratio 87.804878%) | 37/42 (88.1%; ratio 88.095238%) | 5 → 5 | +1 | +1 units, +2.380952 pp (shown +2.4 pp) | -2.090592 pp (denominator +1) | +0.000000 pp | +0.290360 pp | +0.3 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-hatch-seed-point-count-corpus`.
  - added: `SEC.4.ac1021-hatch-seed-point-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-seed-point-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-pattern-dash-count`.

### Implementation speed
First-parent window `20441abfbc32..f2eb67cf0dc2`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5691 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `db45f6c9127a`

Commit `db45f6c9127ae97fd052e1ca2843236220e7598a` compared with first parent `f2eb67cf0dc2c9b4cfd8c53ca540b9a8025f1655`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 37/42 (88.1%; ratio 88.095238%) | 38/43 (88.4%; ratio 88.372093%) | 5 → 5 | +1 | +1 units, +2.325581 pp (shown +2.3 pp) | -2.048726 pp (denominator +1) | +0.000000 pp | +0.276855 pp | +0.3 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-hatch-pattern-line-count-corpus`.
  - added: `SEC.4.ac1021-hatch-pattern-line-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-pattern-line-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-seed-point-count`.

### Implementation speed
First-parent window `a8cbece86ccc..db45f6c9127a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5564 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `baaab8db0631`

Commit `baaab8db06315f2b304e76428d9d056c24fa454f` compared with first parent `db45f6c9127ae97fd052e1ca2843236220e7598a`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 38/43 (88.4%; ratio 88.372093%) | 39/44 (88.6%; ratio 88.636364%) | 5 → 5 | +1 | +1 units, +2.272727 pp (shown +2.3 pp) | -2.008457 pp (denominator +1) | +0.000000 pp | +0.264271 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-hatch-boundary-spline-knot-count-corpus`.
  - added: `SEC.4.ac1021-hatch-boundary-spline-knot-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-boundary-spline-knot-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-pattern-line-count`.

### Implementation speed
First-parent window `7c5f9684ecf4..baaab8db0631`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5023 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `fba71fe7a2e9`

Commit `fba71fe7a2e9688decb40cc95ef006707995a999` compared with first parent `baaab8db06315f2b304e76428d9d056c24fa454f`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 39/44 (88.6%; ratio 88.636364%) | 40/45 (88.9%; ratio 88.888889%) | 5 → 5 | +1 | +1 units, +2.222222 pp (shown +2.2 pp) | -1.969697 pp (denominator +1) | +0.000000 pp | +0.252525 pp | +0.3 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-hatch-boundary-spline-control-count-corpus`.
  - added: `SEC.4.ac1021-hatch-boundary-spline-control-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-boundary-spline-control-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-boundary-spline-knot-count`.

### Implementation speed
First-parent window `160e00b67e45..fba71fe7a2e9`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5021 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `e5eac5926c91`

Commit `e5eac5926c911f06ff7e58018a9660a1345c556a` compared with first parent `fba71fe7a2e9688decb40cc95ef006707995a999`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 40/45 (88.9%; ratio 88.888889%) | 41/46 (89.1%; ratio 89.130435%) | 5 → 5 | +1 | +1 units, +2.173913 pp (shown +2.2 pp) | -1.932367 pp (denominator +1) | +0.000000 pp | +0.241546 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator at the new denominator. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-hatch-boundary-spline-fit-point-count-corpus`.
  - added: `SEC.4.ac1024-hatch-boundary-spline-fit-point-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-boundary-spline-fit-point-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-boundary-spline-control-count`.

### Implementation speed
First-parent window `7350d35b5ae8..e5eac5926c91`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 4660 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `9bf1c85c315a`

Commit `9bf1c85c315ab580b5595396d9674ed4a1b64da8` compared with first parent `e5eac5926c911f06ff7e58018a9660a1345c556a`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 41/46 (89.1%; ratio 89.130435%) | 42/47 (89.4%; ratio 89.361702%) | 5 → 5 | +1 | +1 units, +2.127660 pp (shown +2.1 pp) | -1.896392 pp (denominator +1) | +0.000000 pp | +0.231267 pp | +0.3 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator at the new denominator. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-hatch-gradient-color-count-corpus`.
  - added: `SEC.4.ac1021-hatch-gradient-color-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-gradient-color-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-boundary-spline-fit-point-count`.

### Implementation speed
First-parent window `829acd18cb0a..9bf1c85c315a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 4618 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `fb3103e1f90a`

Commit `fb3103e1f90add6fdd5c9fd686eb4c94be718eb8` compared with first parent `9bf1c85c315ab580b5595396d9674ed4a1b64da8`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 42/47 (89.4%; ratio 89.361702%) | 43/48 (89.6%; ratio 89.583333%) | 5 → 5 | +1 | +1 units, +2.083333 pp (shown +2.1 pp) | -1.861702 pp (denominator +1) | +0.000000 pp | +0.221631 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator at the new denominator. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-hatch-gradient-text-budget-length-corpus`.
  - added: `SEC.4.ac1021-hatch-gradient-text-budget-length-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-gradient-text-budget`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-gradient-color-count`.

### Implementation speed
First-parent window `309caf64eafc..fb3103e1f90a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5219 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `4303fd5ab78f`

Commit `4303fd5ab78fe5a4345529146ceefc843e5c4782` compared with first parent `fb3103e1f90add6fdd5c9fd686eb4c94be718eb8`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 43/48 (89.6%; ratio 89.583333%) | 44/50 (88.0%; ratio 88.000000%) | 5 → 6 | +1 | +1 units, +2.000000 pp (shown +2.0 pp) | -3.583333 pp (denominator +2) | +0.000000 pp | -1.583333 pp | -1.6 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator at the new denominator. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 1, conditional 5 → 5, blocked 0 → 0; next ready: `SEC.4.ac1021-hatch-gradient-name-text-budget-length-corpus`.
  - closed: `SEC.4.ac1021-hatch-gradient-color-book-text-budget-length-corpus`.
  - added: `SEC.4.ac1021-hatch-gradient-color-book-text-budget-length-corpus`, `SEC.4.ac1021-hatch-gradient-name-text-budget-length-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-hatch-gradient-color-book-budget`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-gradient-text-budget`.

### Implementation speed
First-parent window `dcab7d853c01..4303fd5ab78f`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5555 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `2e27813e8f19`

Commit `2e27813e8f1910bae823b750dc40b9c389d7c785` compared with first parent `4303fd5ab78fe5a4345529146ceefc843e5c4782`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 44/50 (88.0%; ratio 88.000000%) | 45/50 (90.0%; ratio 90.000000%) | 6 → 5 | +1 | +1 units, +2.000000 pp (shown +2.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +2.000000 pp | +2.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator at the new denominator. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 1 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-hatch-gradient-name-text-budget-length-corpus`.
  - added: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-gradient-name-budget`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-gradient-color-book-budget`.

### Implementation speed
First-parent window `e9fcae07c16a..2e27813e8f19`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 4993 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `c8a72530279d`

Commit `c8a72530279dbedc3be73b5eaa5140019a08f8b7` compared with first parent `2e27813e8f1910bae823b750dc40b9c389d7c785`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 45/50 (90.0%; ratio 90.000000%) | 46/51 (90.2%; ratio 90.196078%) | 5 → 5 | +1 | +1 units, +1.960784 pp (shown +2.0 pp) | -1.764706 pp (denominator +1) | +0.000000 pp | +0.196078 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-viewport-frozen-layer-count-corpus`.
  - added: `SEC.4.ac1024-viewport-frozen-layer-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-viewport-frozen-layer-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-hatch-gradient-name-budget`.

### Implementation speed
First-parent window `f2eb67cf0dc2..c8a72530279d`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5591 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `81ad03c12042`

Commit `81ad03c12042987ab007a371c64f61ab6174e10f` compared with first parent `c8a72530279dbedc3be73b5eaa5140019a08f8b7`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 46/51 (90.2%; ratio 90.196078%) | 47/52 (90.4%; ratio 90.384615%) | 5 → 5 | +1 | +1 units, +1.923077 pp (shown +1.9 pp) | -1.734540 pp (denominator +1) | +0.000000 pp | +0.188537 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-viewport-handle-tail-truncation-corpus`.
  - added: `SEC.4.ac1024-viewport-handle-tail-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-viewport-handle-tail`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-spline-fit-point-tail`.

### Implementation speed
First-parent window `db45f6c9127a..81ad03c12042`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5763 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `d279ab166c6c`

Commit `d279ab166c6cdad4a4eae06d9da16e105d89bb05` compared with first parent `81ad03c12042987ab007a371c64f61ab6174e10f`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 47/52 (90.4%; ratio 90.384615%) | 48/53 (90.6%; ratio 90.566038%) | 5 → 5 | +1 | +1 units, +1.886792 pp (shown +1.9 pp) | -1.705370 pp (denominator +1) | +0.000000 pp | +0.181422 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.acis-sab21800-face-loop-cycle-corpus`.
  - added: `SEC.4.acis-sab21800-face-loop-cycle-corpus`, `SEC.4.reference-cycle-after-acis-sab21800-face-loop`.
  - retired: `SEC.4.reference-cycle-corpus`.

### Implementation speed
First-parent window `baaab8db0631..d279ab166c6c`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6001 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `218aad1bfbc4`

Commit `218aad1bfbc471f4c0cad4d5bda37d94bd28ca6f` compared with first parent `d279ab166c6cdad4a4eae06d9da16e105d89bb05`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 48/53 (90.6%; ratio 90.566038%) | 49/54 (90.7%; ratio 90.740741%) | 5 → 5 | +1 | +1 units, +1.851852 pp (shown +1.9 pp) | -1.677149 pp (denominator +1) | +0.000000 pp | +0.174703 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-viewport-string-stream-truncation-corpus`.
  - added: `SEC.4.ac1024-viewport-string-stream-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-viewport-string-stream`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-viewport-handle-tail`.

### Implementation speed
First-parent window `fba71fe7a2e9..218aad1bfbc4`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5951 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `216295b66a8d`

Commit `216295b66a8d78a9fd0ab546bc7185c4f3367226` compared with first parent `218aad1bfbc471f4c0cad4d5bda37d94bd28ca6f`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 49/54 (90.7%; ratio 90.740741%) | 50/55 (90.9%; ratio 90.909091%) | 5 → 5 | +1 | +1 units, +1.818182 pp (shown +1.8 pp) | -1.649832 pp (denominator +1) | +0.000000 pp | +0.168350 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-polyline-owned-object-count-corpus`.
  - added: `SEC.4.ac1021-polyline-owned-object-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-polyline-owned-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-viewport-frozen-layer-count`.

### Implementation speed
First-parent window `e5eac5926c91..216295b66a8d`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6456 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `1b544bc54ccb`

Commit `1b544bc54ccb2127200a5f5a2dad5976c2ab4a0b` compared with first parent `216295b66a8d78a9fd0ab546bc7185c4f3367226`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 50/55 (90.9%; ratio 90.909091%) | 51/56 (91.1%; ratio 91.071429%) | 5 → 5 | +1 | +1 units, +1.785714 pp (shown +1.8 pp) | -1.623377 pp (denominator +1) | +0.000000 pp | +0.162338 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-insert-owned-attribute-count-corpus`.
  - added: `SEC.4.ac1021-insert-owned-attribute-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-insert-owned-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-polyline-owned-count`.

### Implementation speed
First-parent window `9bf1c85c315a..1b544bc54ccb`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6692 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `9472cf338cb4`

Commit `9472cf338cb49d81295fb63d1b0f4223136dc78b` compared with first parent `9af943735d330fc8994fcf579c31ec9975801986`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 52/57 (91.2%; ratio 91.228070%) | 53/58 (91.4%; ratio 91.379310%) | 5 → 5 | +1 | +1 units, +1.724138 pp (shown +1.7 pp) | -1.572898 pp (denominator +1) | +0.000000 pp | +0.151240 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-polyline-3d-owned-object-count-corpus`.
  - added: `SEC.4.ac1021-polyline-3d-owned-object-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-polyline-3d-owned-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-minsert-owned-count`.

### Implementation speed
First-parent window `4303fd5ab78f..9472cf338cb4`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5857 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `8e43330cd1ff`

Commit `8e43330cd1ffd3f06f1e523355eec58ca75bf403` compared with first parent `9472cf338cb49d81295fb63d1b0f4223136dc78b`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 53/58 (91.4%; ratio 91.379310%) | 54/59 (91.5%; ratio 91.525424%) | 5 → 5 | +1 | +1 units, +1.694915 pp (shown +1.7 pp) | -1.548802 pp (denominator +1) | +0.000000 pp | +0.146113 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-polyline-mesh-owned-object-count-corpus`.
  - added: `SEC.4.ac1021-polyline-mesh-owned-object-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-polyline-mesh-owned-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-polyline-3d-owned-count`.

### Implementation speed
First-parent window `2e27813e8f19..8e43330cd1ff`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6469 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `22c2fc818bac`

Commit `22c2fc818bacd3f7996211fd92e783b7b671e11b` compared with first parent `8e43330cd1ffd3f06f1e523355eec58ca75bf403`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 54/59 (91.5%; ratio 91.525424%) | 55/60 (91.7%; ratio 91.666667%) | 5 → 5 | +1 | +1 units, +1.666667 pp (shown +1.7 pp) | -1.525424 pp (denominator +1) | +0.000000 pp | +0.141243 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-polyline-pface-owned-object-count-corpus`.
  - added: `SEC.4.ac1021-polyline-pface-owned-object-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-polyline-pface-owned-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-polyline-mesh-owned-count`.

### Implementation speed
First-parent window `c8a72530279d..22c2fc818bac`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6000 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `a1b7d4e2ce26`

Commit `a1b7d4e2ce26130653598bbe9453b3db8c660f9e` compared with first parent `22c2fc818bacd3f7996211fd92e783b7b671e11b`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 55/60 (91.7%; ratio 91.666667%) | 56/61 (91.8%; ratio 91.803279%) | 5 → 5 | +1 | +1 units, +1.639344 pp (shown +1.6 pp) | -1.502732 pp (denominator +1) | +0.000000 pp | +0.136612 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-lwpolyline-vertex-count-corpus`.
  - added: `SEC.4.ac1021-lwpolyline-vertex-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-lwpolyline-vertex-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-polyline-pface-owned-count`.

### Implementation speed
First-parent window `81ad03c12042..a1b7d4e2ce26`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6494 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `4692f6b96cd2`

Commit `4692f6b96cd2525b10f10a93b5a9fd8bafc48674` compared with first parent `a1b7d4e2ce26130653598bbe9453b3db8c660f9e`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 56/61 (91.8%; ratio 91.803279%) | 57/62 (91.9%; ratio 91.935484%) | 5 → 5 | +1 | +1 units, +1.612903 pp (shown +1.6 pp) | -1.480698 pp (denominator +1) | +0.000000 pp | +0.132205 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-lwpolyline-bulge-count-corpus`.
  - added: `SEC.4.ac1021-lwpolyline-bulge-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-lwpolyline-bulge-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-lwpolyline-vertex-count`.

### Implementation speed
First-parent window `d279ab166c6c..4692f6b96cd2`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6530 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.


## Post-commit progress — `f19652a160ea`

Commit `f19652a160ea35a3f5b8f7870baaef5e14d1948f` compared with first parent `4692f6b96cd2525b10f10a93b5a9fd8bafc48674`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 57/62 (91.9%; ratio 91.935484%) | 58/63 (92.1%; ratio 92.063492%) | 5 → 5 | +1 | +1 units, +1.587302 pp (shown +1.6 pp) | -1.459293 pp (denominator +1) | +0.000000 pp | +0.128008 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-lwpolyline-width-count-corpus`.
  - added: `SEC.4.ac1021-lwpolyline-width-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-lwpolyline-width-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-lwpolyline-bulge-count`.

### Implementation speed
First-parent window `218aad1bfbc4..f19652a160ea`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6490 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `a3508b5523b0`

Commit `a3508b5523b098ea748ee8f5d3c75171eb7d3b1a` compared with first parent `f19652a160ea35a3f5b8f7870baaef5e14d1948f`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 58/63 (92.1%; ratio 92.063492%) | 59/64 (92.2%; ratio 92.187500%) | 5 → 5 | +1 | +1 units, +1.562500 pp (shown +1.6 pp) | -1.438492 pp (denominator +1) | +0.000000 pp | +0.124008 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-lwpolyline-vertex-id-count-corpus`.
  - added: `SEC.4.ac1024-lwpolyline-vertex-id-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-lwpolyline-vertex-id-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-lwpolyline-width-count`.

### Implementation speed
First-parent window `216295b66a8d..a3508b5523b0`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6393 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `e2b304f06d8c`

Commit `e2b304f06d8c159d9cff15fd54a03735ad310c0a` compared with first parent `a3508b5523b098ea748ee8f5d3c75171eb7d3b1a`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 59/64 (92.2%; ratio 92.187500%) | 60/65 (92.3%; ratio 92.307692%) | 5 → 5 | +1 | +1 units, +1.538462 pp (shown +1.5 pp) | -1.418269 pp (denominator +1) | +0.000000 pp | +0.120192 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-mesh-vertex-count-corpus`.
  - added: `SEC.4.ac1024-mesh-vertex-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mesh-vertex-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-lwpolyline-vertex-id-count`.

### Implementation speed
First-parent window `1b544bc54ccb..e2b304f06d8c`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6330 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `44f794d359e0`

Commit `44f794d359e09287a843a7edb0a4af04fcc1d9dd` compared with first parent `e2b304f06d8c159d9cff15fd54a03735ad310c0a`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 60/65 (92.3%; ratio 92.307692%) | 61/66 (92.4%; ratio 92.424242%) | 5 → 5 | +1 | +1 units, +1.515152 pp (shown +1.5 pp) | -1.398601 pp (denominator +1) | +0.000000 pp | +0.116550 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-mesh-face-stream-count-corpus`.
  - added: `SEC.4.ac1024-mesh-face-stream-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mesh-face-stream-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mesh-vertex-count`.

### Implementation speed
First-parent window `9af943735d33..44f794d359e0`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6424 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `d1a95a0be64d`

Commit `d1a95a0be64d813876641871a1aaed4094baaa22` compared with first parent `44f794d359e09287a843a7edb0a4af04fcc1d9dd`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 61/66 (92.4%; ratio 92.424242%) | 62/67 (92.5%; ratio 92.537313%) | 5 → 5 | +1 | +1 units, +1.492537 pp (shown +1.5 pp) | -1.379466 pp (denominator +1) | +0.000000 pp | +0.113071 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-mesh-edge-count-corpus`.
  - added: `SEC.4.ac1024-mesh-edge-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mesh-edge-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mesh-face-stream-count`.

### Implementation speed
First-parent window `9472cf338cb4..d1a95a0be64d`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6472 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `5889790142fb`

Commit `5889790142fb747262619caad59e33b974eccdeb` compared with first parent `d1a95a0be64d813876641871a1aaed4094baaa22`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 62/67 (92.5%; ratio 92.537313%) | 63/68 (92.6%; ratio 92.647059%) | 5 → 5 | +1 | +1 units, +1.470588 pp (shown +1.5 pp) | -1.360843 pp (denominator +1) | +0.000000 pp | +0.109745 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-mesh-crease-count-corpus`.
  - added: `SEC.4.ac1024-mesh-crease-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mesh-crease-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mesh-edge-count`.

### Implementation speed
First-parent window `8e43330cd1ff..5889790142fb`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5702 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `03141510aad2`

Commit `03141510aad2af8df1cbaae2c5fe591a87d664d0` compared with first parent `5889790142fb747262619caad59e33b974eccdeb`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 63/68 (92.6%; ratio 92.647059%) | 64/69 (92.8%; ratio 92.753623%) | 5 → 5 | +1 | +1 units, +1.449275 pp (shown +1.4 pp) | -1.342711 pp (denominator +1) | +0.000000 pp | +0.106564 pp | +0.2 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-image-clip-vertex-count-corpus`.
  - added: `SEC.4.ac1024-image-clip-vertex-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-image-clip-vertex-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mesh-crease-count`.

### Implementation speed
First-parent window `22c2fc818bac..03141510aad2`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5730 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `7f2ba102a9dc`

Commit `7f2ba102a9dc260e8b3379b936b04521f34a1844` compared with first parent `03141510aad2af8df1cbaae2c5fe591a87d664d0`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 64/69 (92.8%; ratio 92.753623%) | 65/70 (92.9%; ratio 92.857143%) | 5 → 5 | +1 | +1 units, +1.428571 pp (shown +1.4 pp) | -1.325052 pp (denominator +1) | +0.000000 pp | +0.103520 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-mleader-root-break-count-corpus`.
  - added: `SEC.4.ac1024-mleader-root-break-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mleader-root-break-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-image-clip-vertex-count`.

### Implementation speed
First-parent window `a1b7d4e2ce26..7f2ba102a9dc`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5183 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `4c1584ac45a0`

Commit `4c1584ac45a0405bd54aee851376f50c3c615332` compared with first parent `7f2ba102a9dc260e8b3379b936b04521f34a1844`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 65/70 (92.9%; ratio 92.857143%) | 66/71 (93.0%; ratio 92.957746%) | 5 → 5 | +1 | +1 units, +1.408451 pp (shown +1.4 pp) | -1.307847 pp (denominator +1) | +0.000000 pp | +0.100604 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-mleader-line-point-count-corpus`.
  - added: `SEC.4.ac1024-mleader-line-point-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mleader-line-point-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mleader-root-break-count`.

### Implementation speed
First-parent window `4692f6b96cd2..4c1584ac45a0`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5227 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `8bcec1e057c3`

Commit `8bcec1e057c3ea33c1f39a513a9be201c67b8ee5` compared with first parent `4c1584ac45a0405bd54aee851376f50c3c615332`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 66/71 (93.0%; ratio 92.957746%) | 67/72 (93.1%; ratio 93.055556%) | 5 → 5 | +1 | +1 units, +1.388889 pp (shown +1.4 pp) | -1.291080 pp (denominator +1) | +0.000000 pp | +0.097809 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-mleader-leader-line-count-corpus`.
  - added: `SEC.4.ac1024-mleader-leader-line-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mleader-leader-line-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mleader-line-point-count`.

### Implementation speed
First-parent window `f19652a160ea..8bcec1e057c3`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5407 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `4f662a9841cb`

Commit `4f662a9841cbbe85e832baa6f0f7fa5d6a022418` compared with first parent `8bcec1e057c3ea33c1f39a513a9be201c67b8ee5`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 67/72 (93.1%; ratio 93.055556%) | 68/73 (93.2%; ratio 93.150685%) | 5 → 5 | +1 | +1 units, +1.369863 pp (shown +1.4 pp) | -1.274734 pp (denominator +1) | +0.000000 pp | +0.095129 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-mleader-root-count-corpus`.
  - added: `SEC.4.ac1024-mleader-root-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mleader-root-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mleader-leader-line-count`.

### Implementation speed
First-parent window `a3508b5523b0..4f662a9841cb`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5087 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `db94adc048f2`

Commit `db94adc048f254ba85af6ffecd3335e53ef5b97d` compared with first parent `4f662a9841cbbe85e832baa6f0f7fa5d6a022418`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 68/73 (93.2%; ratio 93.150685%) | 69/74 (93.2%; ratio 93.243243%) | 5 → 5 | +1 | +1 units, +1.351351 pp (shown +1.4 pp) | -1.258793 pp (denominator +1) | +0.000000 pp | +0.092558 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-mleader-column-size-count-corpus`.
  - added: `SEC.4.ac1024-mleader-column-size-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mleader-column-size-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mleader-root-count`.

### Implementation speed
First-parent window `e2b304f06d8c..db94adc048f2`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 4864 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `d2b88d737227`

Commit `d2b88d73722732f3b83412760fb9089b11c3ccfe` compared with first parent `db94adc048f254ba85af6ffecd3335e53ef5b97d`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 69/74 (93.2%; ratio 93.243243%) | 70/75 (93.3%; ratio 93.333333%) | 5 → 5 | +1 | +1 units, +1.333333 pp (shown +1.3 pp) | -1.243243 pp (denominator +1) | +0.000000 pp | +0.090090 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-spline-control-point-count-corpus`.
  - added: `SEC.4.ac1024-spline-control-point-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-spline-control-point-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-mleader-column-size-count`.

### Implementation speed
First-parent window `44f794d359e0..d2b88d737227`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5020 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `51aa15853f54`

Commit `51aa15853f54e3f365a6fd8387de5e911d074fed` compared with first parent `d2b88d73722732f3b83412760fb9089b11c3ccfe`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 70/75 (93.3%; ratio 93.333333%) | 71/76 (93.4%; ratio 93.421053%) | 5 → 5 | +1 | +1 units, +1.315789 pp (shown +1.3 pp) | -1.228070 pp (denominator +1) | +0.000000 pp | +0.087719 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1024-leader-point-count-corpus`.
  - added: `SEC.4.ac1024-leader-point-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-leader-point-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-spline-control-point-count`.

### Implementation speed
First-parent window `d1a95a0be64d..51aa15853f54`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5232 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `0060a871fde0`

Commit `0060a871fde0c9ea8fe9d09f77b0a5d51ec2e1fc` compared with first parent `51aa15853f54e3f365a6fd8387de5e911d074fed`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 71/76 (93.4%; ratio 93.421053%) | 72/77 (93.5%; ratio 93.506494%) | 5 → 5 | +1 | +1 units, +1.298701 pp (shown +1.3 pp) | -1.213260 pp (denominator +1) | +0.000000 pp | +0.085441 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-point-x-axis-angle-truncation-corpus`.
  - added: `SEC.4.ac1021-point-x-axis-angle-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-ac1021-point-x-axis-angle`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-viewport-string-stream`.

### Implementation speed
First-parent window `5889790142fb..0060a871fde0`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6050 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `9ebb13c50e31`

Commit `9ebb13c50e31f0a6ba1d9277bfb94ff044067fe8` compared with first parent `0060a871fde0c9ea8fe9d09f77b0a5d51ec2e1fc`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 72/77 (93.5%; ratio 93.506494%) | 73/78 (93.6%; ratio 93.589744%) | 5 → 5 | +1 | +1 units, +1.282051 pp (shown +1.3 pp) | -1.198801 pp (denominator +1) | +0.000000 pp | +0.083250 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-ellipse-end-parameter-truncation-corpus`.
  - added: `SEC.4.ac1021-ellipse-end-parameter-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-ac1021-ellipse-end-parameter`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-ac1021-point-x-axis-angle`.

### Implementation speed
First-parent window `03141510aad2..9ebb13c50e31`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6121 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `37a5d5c6b17e`

Commit `37a5d5c6b17e7e68c31e8d53a9d7cbf325aefd78` compared with first parent `9ebb13c50e31f0a6ba1d9277bfb94ff044067fe8`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 73/78 (93.6%; ratio 93.589744%) | 74/79 (93.7%; ratio 93.670886%) | 5 → 5 | +1 | +1 units, +1.265823 pp (shown +1.3 pp) | -1.184680 pp (denominator +1) | +0.000000 pp | +0.081142 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-arc-end-angle-truncation-corpus`.
  - added: `SEC.4.ac1021-arc-end-angle-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-ac1021-arc-end-angle`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-ac1021-ellipse-end-parameter`.

### Implementation speed
First-parent window `7f2ba102a9dc..37a5d5c6b17e`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6327 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `e8e3c8495a0c`

Commit `e8e3c8495a0c00066a97c0eabb0af0b8802a40f2` compared with first parent `37a5d5c6b17e7e68c31e8d53a9d7cbf325aefd78`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 74/79 (93.7%; ratio 93.670886%) | 75/80 (93.8%; ratio 93.750000%) | 5 → 5 | +1 | +1 units, +1.250000 pp (shown +1.2 pp) | -1.170886 pp (denominator +1) | +0.000000 pp | +0.079114 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-line-extrusion-truncation-corpus`.
  - added: `SEC.4.ac1021-line-extrusion-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-ac1021-line-extrusion`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-ac1021-arc-end-angle`.

### Implementation speed
First-parent window `4c1584ac45a0..e8e3c8495a0c`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6098 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `e5fa98ea96bd`

Commit `e5fa98ea96bdedc8cc5f6c49e0de82705f5c8d96` compared with first parent `e8e3c8495a0c00066a97c0eabb0af0b8802a40f2`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 75/80 (93.8%; ratio 93.750000%) | 76/81 (93.8%; ratio 93.827160%) | 5 → 5 | +1 | +1 units, +1.234568 pp (shown +1.2 pp) | -1.157407 pp (denominator +1) | +0.000000 pp | +0.077160 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ascii-dxf-group10-truncated-real-corpus`.
  - added: `SEC.4.ascii-dxf-group10-truncated-real-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-ascii-dxf-group10`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-ac1021-line-extrusion`.

### Implementation speed
First-parent window `8bcec1e057c3..e5fa98ea96bd`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6104 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `c0330ac8391b`

Commit `c0330ac8391b94292410a17ec8c0b78f7d835c6a` compared with first parent `e5fa98ea96bdedc8cc5f6c49e0de82705f5c8d96`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 76/81 (93.8%; ratio 93.827160%) | 77/82 (93.9%; ratio 93.902439%) | 5 → 5 | +1 | +1 units, +1.219512 pp (shown +1.2 pp) | -1.144234 pp (denominator +1) | +0.000000 pp | +0.075279 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-section-map-page-extent-profile`.
  - added: `SEC.4.ac1021-section-map-page-extent-profile`, `SEC.4.dwg-page-profile-after-ac1021-section-map-extent`.
  - retired: `SEC.4.dwg-page-profile-corpus`.

### Implementation speed
First-parent window `4f662a9841cb..c0330ac8391b`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6496 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `ebc685b3efdc`

Commit `ebc685b3efdc48432b165009d6f5275b48c5f7aa` compared with first parent `c0330ac8391b94292410a17ec8c0b78f7d835c6a`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 77/82 (93.9%; ratio 93.902439%) | 78/83 (94.0%; ratio 93.975904%) | 5 → 5 | +1 | +1 units, +1.204819 pp (shown +1.2 pp) | -1.131355 pp (denominator +1) | +0.000000 pp | +0.073465 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-r2007-data-page-profile-corpus`.
  - added: `SEC.4.ac1021-r2007-data-page-profile-corpus`, `SEC.4.dwg-page-profile-after-ac1021-r2007-data-pages`.
  - retired: `SEC.4.dwg-page-profile-after-ac1021-section-map-extent`.

### Implementation speed
First-parent window `db94adc048f2..ebc685b3efdc`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6221 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `fd2ca64b8622`

Commit `fd2ca64b8622a576bca31d25749c64d9460f991c` compared with first parent `ebc685b3efdc48432b165009d6f5275b48c5f7aa`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 78/83 (94.0%; ratio 93.975904%) | 79/84 (94.0%; ratio 94.047619%) | 5 → 5 | +1 | +1 units, +1.190476 pp (shown +1.2 pp) | -1.118761 pp (denominator +1) | +0.000000 pp | +0.071715 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1015-legacy-entity-chain-cycle-corpus`.
  - added: `SEC.4.ac1015-legacy-entity-chain-cycle-corpus`.

### Implementation speed
First-parent window `d2b88d737227..fd2ca64b8622`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6750 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `dc888c81bc3b`

Commit `dc888c81bc3be7c610c819f850595f9f7bc206d7` compared with first parent `fd2ca64b8622a576bca31d25749c64d9460f991c`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 79/84 (94.0%; ratio 94.047619%) | 80/85 (94.1%; ratio 94.117647%) | 5 → 5 | +1 | +1 units, +1.176471 pp (shown +1.2 pp) | -1.106443 pp (denominator +1) | +0.000000 pp | +0.070028 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1015-legacy-insert-attrib-cycle-corpus`.
  - added: `SEC.4.ac1015-legacy-insert-attrib-cycle-corpus`.

### Implementation speed
First-parent window `51aa15853f54..dc888c81bc3b`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 7051 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `2a27d97bf1ed`

Commit `2a27d97bf1ed7ff2bf9167f8fdd4d1de29334a6a` compared with first parent `dc888c81bc3be7c610c819f850595f9f7bc206d7`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 80/85 (94.1%; ratio 94.117647%) | 81/86 (94.2%; ratio 94.186047%) | 5 → 5 | +1 | +1 units, +1.162791 pp (shown +1.2 pp) | -1.094391 pp (denominator +1) | +0.000000 pp | +0.068399 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.binary-dxf-group10-truncated-real-corpus`.
  - added: `SEC.4.binary-dxf-group10-truncated-real-corpus`.

### Implementation speed
First-parent window `0060a871fde0..2a27d97bf1ed`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 6676 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `799f08366071`

Commit `799f0836607117bcb688575e10174ff22268af55` compared with first parent `2a27d97bf1ed7ff2bf9167f8fdd4d1de29334a6a`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 81/86 (94.2%; ratio 94.186047%) | 82/86 (95.3%; ratio 95.348837%) | 5 → 4 | +1 | +1 units, +1.162791 pp (shown +1.2 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +1.162791 pp | +1.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.reference-cycle-after-acis-sab21800-face-loop`.

### Implementation speed
First-parent window `9ebb13c50e31..799f08366071`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 8117 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `6edc2cd5e087`

Commit `6edc2cd5e0879d96b18c72dfdf3d89753a6d86fb` compared with first parent `799f0836607117bcb688575e10174ff22268af55`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 82/86 (95.3%; ratio 95.348837%) | 83/87 (95.4%; ratio 95.402299%) | 4 → 4 | +1 | +1 units, +1.149425 pp (shown +1.1 pp) | -1.095964 pp (denominator +1) | +0.000000 pp | +0.053462 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.binary-dxf-string-terminator-truncation-corpus`.
  - added: `SEC.4.binary-dxf-string-terminator-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-string-terminator`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-ascii-dxf-group10`.

### Implementation speed
First-parent window `37a5d5c6b17e..6edc2cd5e087`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 8330 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `a9b4ec7abf5c`

Commit `a9b4ec7abf5cd9f4da905352094aaa4f507efd53` compared with first parent `986ea7cef9c82d8194e136b7b4a44426d58f61ea`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 88/281 (31.3%; ratio 31.316726%) | 194 → 193 | +1 | +1 units, +0.355872 pp (shown +0.4 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.355872 pp | +0.3 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 114/119 (95.8%; ratio 95.798319%) | 114/119 (95.8%; ratio 95.798319%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 8, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
  - closed: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `78f2ed90cf87..a9b4ec7abf5c`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 4877 seconds elapsed.
- **codec:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +9 net completed units in the window; closures in source-changing commits 0, other commits 9.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `49b2c61b9b34`

Commit `49b2c61b9b34e6cb7d7948c1aa64b1810cc23e11` compared with first parent `a9b4ec7abf5cd9f4da905352094aaa4f507efd53`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 88/281 (31.3%; ratio 31.316726%) | 89/281 (31.7%; ratio 31.672598%) | 193 → 192 | +1 | +1 units, +0.355872 pp (shown +0.4 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.355872 pp | +0.4 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 114/119 (95.8%; ratio 95.798319%) | 114/119 (95.8%; ratio 95.798319%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 8 → 7, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
  - closed: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `058a1d336d17..49b2c61b9b34`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5222 seconds elapsed.
- **codec:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +8 net completed units in the window; closures in source-changing commits 0, other commits 8.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `7d50d109aba8`

Commit `7d50d109aba851102e6e150499c00ffb6e6f3b9b` compared with first parent `49b2c61b9b34e6cb7d7948c1aa64b1810cc23e11`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 89/281 (31.7%; ratio 31.672598%) | 90/281 (32.0%; ratio 32.028470%) | 192 → 191 | +1 | +1 units, +0.355872 pp (shown +0.4 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.355872 pp | +0.3 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 114/119 (95.8%; ratio 95.798319%) | 114/119 (95.8%; ratio 95.798319%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 7 → 6, conditional 185 → 185, blocked 0 → 0; next ready: `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
  - closed: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `87f7e0a31ebc..7d50d109aba8`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5254 seconds elapsed.
- **codec:** +3 net completed units in the window; closures in source-changing commits 0, other commits 3.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +7 net completed units in the window; closures in source-changing commits 0, other commits 7.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `60517c56c34b`

Commit `60517c56c34bc0d9e1b0c9d4c14527e29cda343b` compared with first parent `7d50d109aba851102e6e150499c00ffb6e6f3b9b`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 90/281 (32.0%; ratio 32.028470%) | 91/281 (32.4%; ratio 32.384342%) | 191 → 190 | +1 | +1 units, +0.355872 pp (shown +0.4 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.355872 pp | +0.4 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 114/119 (95.8%; ratio 95.798319%) | 114/119 (95.8%; ratio 95.798319%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 6 → 5, conditional 185 → 185, blocked 0 → 0; next ready: `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
  - closed: `P4-B.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `1d85b3bc8707..60517c56c34b`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5356 seconds elapsed.
- **codec:** +4 net completed units in the window; closures in source-changing commits 0, other commits 4.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +6 net completed units in the window; closures in source-changing commits 0, other commits 6.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `14bf2c8d4b11`

Commit `14bf2c8d4b11ad1282cc700010fd8eee226b8d85` compared with first parent `60517c56c34bc0d9e1b0c9d4c14527e29cda343b`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 91/281 (32.4%; ratio 32.384342%) | 92/281 (32.7%; ratio 32.740214%) | 190 → 189 | +1 | +1 units, +0.355872 pp (shown +0.4 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.355872 pp | +0.3 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 114/119 (95.8%; ratio 95.798319%) | 114/119 (95.8%; ratio 95.798319%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 5 → 3, conditional 185 → 185, blocked 0 → 1; next ready: `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P5-G.1.s01`, `P6-E.1.s01`.
  - Blocked: `P4-C.1.s01`.
  - closed: `P5-F.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `2253dcd40db9..14bf2c8d4b11`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5401 seconds elapsed.
- **codec:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `541b16df966a`

Commit `541b16df966af572cd83cbe42973898adc5444bc` compared with first parent `14bf2c8d4b11ad1282cc700010fd8eee226b8d85`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 92/281 (32.7%; ratio 32.740214%) | 93/281 (33.1%; ratio 33.096085%) | 189 → 188 | +1 | +1 units, +0.355872 pp (shown +0.4 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.355872 pp | +0.4 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 114/119 (95.8%; ratio 95.798319%) | 114/119 (95.8%; ratio 95.798319%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 3 → 2, conditional 185 → 185, blocked 1 → 1; next ready: `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P6-E.1.s01`.
  - Blocked: `P4-C.1.s01`.
  - closed: `P5-G.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `da27495dbb22..541b16df966a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5319 seconds elapsed.
- **codec:** +6 net completed units in the window; closures in source-changing commits 0, other commits 6.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +4 net completed units in the window; closures in source-changing commits 0, other commits 4.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `541b16df966a`

Commit `541b16df966af572cd83cbe42973898adc5444bc` compared with first parent `14bf2c8d4b11ad1282cc700010fd8eee226b8d85`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 92/281 (32.7%; ratio 32.740214%) | 93/281 (33.1%; ratio 33.096085%) | 189 → 188 | +1 | +1 units, +0.355872 pp (shown +0.4 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.355872 pp | +0.4 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 114/119 (95.8%; ratio 95.798319%) | 114/119 (95.8%; ratio 95.798319%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 3 → 2, conditional 185 → 185, blocked 1 → 1; next ready: `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P6-E.1.s01`.
  - Blocked: `P4-C.1.s01`.
  - closed: `P5-G.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `da27495dbb22..541b16df966a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5319 seconds elapsed.
- **codec:** +6 net completed units in the window; closures in source-changing commits 0, other commits 6.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +4 net completed units in the window; closures in source-changing commits 0, other commits 4.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `dcb100c03d9a`

Commit `dcb100c03d9af69263d85ae1da32aaf697000a1f` compared with first parent `541b16df966af572cd83cbe42973898adc5444bc`. This commit is **source-changing**; source paths: `src/intern/dwgreader.cpp`, `src/intern/dwgreader.h`, `src/libdwgr.cpp`.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 93/281 (33.1%; ratio 33.096085%) | 93/281 (33.1%; ratio 33.096085%) | 188 → 188 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 114/119 (95.8%; ratio 95.798319%) | 114/119 (95.8%; ratio 95.798319%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 2 → 1, conditional 185 → 185, blocked 1 → 2; next ready: `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`.
  - Blocked: `P4-C.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Implementation speed
First-parent window `88e655cf160d..dcb100c03d9a`: 1/10 commits (10.0%) touched `src/` or `dwg2dxf/`; 3 distinct source paths; 5728 seconds elapsed.
- **codec:** +6 net completed units in the window; closures in source-changing commits 0, other commits 6.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +3 net completed units in the window; closures in source-changing commits 0, other commits 3.
Cadence records observed commit activity; it is not an effort estimate or ETA.
## Post-commit progress — `faac1de4effe`

Commit `faac1de4effe9b3bbcf145a98e6883e6414f773f` compared with first parent `fd7f3b6d268dd2f9a2a36b85c97ae128bb2fd396`. This commit is **source-changing**; source paths: `src/intern/dwgreader.cpp`, `src/intern/dwgreader.h`.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 93/285 (32.6%; ratio 32.631579%) | 93/285 (32.6%; ratio 32.631579%) | 192 → 192 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 78/83 (94.0%; ratio 93.975904%) | 78/83 (94.0%; ratio 93.975904%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 0 → 0, conditional 190 → 190, blocked 2 → 2; next ready: —.
  - Blocked: `P4-C.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Scoped sub-plan percentages
- **C3.1.iso-reader-candidate:** 0/5 (0.0%; ratio 0.000000%) → 0/5 (0.0%; ratio 0.000000%); +0 units; open 5 → 5; earned +0.000000 pp (shown +0.0 pp); membership effect +0.000000 pp; scope effect +0.000000 pp; completed retirements +0.000000 pp; ratio change +0.000000 pp; display change +0.0 pp; denominator +0; readiness 0/5/0.

### Implementation speed
First-parent window `a9b4ec7abf5c..faac1de4effe`: 3/10 commits (30.0%) touched `src/` or `dwg2dxf/`; 3 distinct source paths; 6060 seconds elapsed.
- **codec:** +6 net completed units in the window; closures in source-changing commits 0, other commits 6.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** -36 net completed units in the window; closures in source-changing commits 0, other commits 0.
Cadence records observed commit activity; it is not an effort estimate or ETA.
## Post-commit progress — `9a1918770add`

Commit `9a1918770add5c169dffc922deea5a726171a418` compared with first parent `44d50e249e69b11fd48660c300bc45b4ad34272d`. This commit is **source-changing**; source paths: `src/intern/dwgreader.cpp`.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 93/285 (32.6%; ratio 32.631579%) | 93/285 (32.6%; ratio 32.631579%) | 192 → 192 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 78/83 (94.0%; ratio 93.975904%) | 78/83 (94.0%; ratio 93.975904%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 0 → 0, conditional 190 → 190, blocked 2 → 2; next ready: —.
  - Blocked: `P4-C.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Scoped sub-plan percentages
- **C3.1.iso-reader-candidate:** 0/5 (0.0%; ratio 0.000000%) → 0/5 (0.0%; ratio 0.000000%); +0 units; open 5 → 5; earned +0.000000 pp (shown +0.0 pp); membership effect +0.000000 pp; scope effect +0.000000 pp; completed retirements +0.000000 pp; ratio change +0.000000 pp; display change +0.0 pp; denominator +0; readiness 0/5/0.

### Implementation speed
First-parent window `7d50d109aba8..9a1918770add`: 4/10 commits (40.0%) touched `src/` or `dwg2dxf/`; 3 distinct source paths; 5962 seconds elapsed.
- **codec:** +4 net completed units in the window; closures in source-changing commits 0, other commits 4.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** -36 net completed units in the window; closures in source-changing commits 0, other commits 0.
Cadence records observed commit activity; it is not an effort estimate or ETA.
## Post-commit progress — `c05e4e416a27`

Commit `c05e4e416a279014c0517a0a412fc6ce64429188` compared with first parent `8d2b416774f7461823c91e124584da9fdf3723ad`. This commit is **source-changing**; source paths: `src/intern/dwgreader.cpp`, `src/intern/dwgreader.h`.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 93/285 (32.6%; ratio 32.631579%) | 93/285 (32.6%; ratio 32.631579%) | 192 → 192 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 78/83 (94.0%; ratio 93.975904%) | 78/83 (94.0%; ratio 93.975904%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 0 → 0, conditional 190 → 190, blocked 2 → 2; next ready: —.
  - Blocked: `P4-C.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Scoped sub-plan percentages
- **C3.1.iso-reader-candidate:** 0/5 (0.0%; ratio 0.000000%) → 0/5 (0.0%; ratio 0.000000%); +0 units; open 5 → 5; earned +0.000000 pp (shown +0.0 pp); membership effect +0.000000 pp; scope effect +0.000000 pp; completed retirements +0.000000 pp; ratio change +0.000000 pp; display change +0.0 pp; denominator +0; readiness 0/5/0.

### Implementation speed
First-parent window `14bf2c8d4b11..c05e4e416a27`: 5/10 commits (50.0%) touched `src/` or `dwg2dxf/`; 3 distinct source paths; 6049 seconds elapsed.
- **codec:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** -36 net completed units in the window; closures in source-changing commits 0, other commits 0.
Cadence records observed commit activity; it is not an effort estimate or ETA.
## Post-commit progress — `be57f50918fc`

Commit `be57f50918fca47d1aa19ce1865631007e9d2794` compared with first parent `dc14f66ad630cdc03afc375e5ae2fbf3ee525d18`. This commit is **source-changing**; source paths: `src/intern/dwgreader.cpp`.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 93/285 (32.6%; ratio 32.631579%) | 93/285 (32.6%; ratio 32.631579%) | 192 → 192 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 78/83 (94.0%; ratio 93.975904%) | 78/83 (94.0%; ratio 93.975904%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 0 → 0, conditional 190 → 190, blocked 2 → 2; next ready: —.
  - Blocked: `P4-C.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Scoped sub-plan percentages
- **C3.1.iso-reader-candidate:** 0/5 (0.0%; ratio 0.000000%) → 0/5 (0.0%; ratio 0.000000%); +0 units; open 5 → 5; earned +0.000000 pp (shown +0.0 pp); membership effect +0.000000 pp; scope effect +0.000000 pp; completed retirements +0.000000 pp; ratio change +0.000000 pp; display change +0.0 pp; denominator +0; readiness 0/5/0.

### Implementation speed
First-parent window `dcb100c03d9a..be57f50918fc`: 6/10 commits (60.0%) touched `src/` or `dwg2dxf/`; 3 distinct source paths; 5580 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** -36 net completed units in the window; closures in source-changing commits 0, other commits 0.
Cadence records observed commit activity; it is not an effort estimate or ETA.
## Post-commit progress — `3a072c0abf0b`

Commit `3a072c0abf0b5d05094808689fdfe3f67de413d3` compared with first parent `5f5b85ea4c23bc1980f56b54c6c351d1258571f6`. This commit is **source-changing**; source paths: `src/intern/dwgreader.cpp`.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 93/285 (32.6%; ratio 32.631579%) | 93/285 (32.6%; ratio 32.631579%) | 192 → 192 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 78/83 (94.0%; ratio 93.975904%) | 78/83 (94.0%; ratio 93.975904%) | 5 → 5 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 0 → 0, conditional 190 → 190, blocked 2 → 2; next ready: —.
  - Blocked: `P4-C.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 5, blocked 0 → 0; next ready: —.

### Scoped sub-plan percentages
- **C3.1.iso-reader-candidate:** 0/5 (0.0%; ratio 0.000000%) → 0/5 (0.0%; ratio 0.000000%); +0 units; open 5 → 5; earned +0.000000 pp (shown +0.0 pp); membership effect +0.000000 pp; scope effect +0.000000 pp; completed retirements +0.000000 pp; ratio change +0.000000 pp; display change +0.0 pp; denominator +0; readiness 0/5/0.

### Implementation speed
First-parent window `fd7f3b6d268d..3a072c0abf0b`: 6/10 commits (60.0%) touched `src/` or `dwg2dxf/`; 2 distinct source paths; 3065 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
Cadence records observed commit activity; it is not an effort estimate or ETA.
