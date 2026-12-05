# DWG/DXF parity implementation plan

## Goal and baseline

This plan and its sub-plans cover DWG/DXF correctness, CAD interoperability, parser cybersecurity and hostile-input resilience, build and release compatibility, and regression checks for those workflows. Checks for incomplete or unsupported drawings verify CAD behavior such as diagnostic accuracy, preservation of later records, or recovery without overwriting an existing drawing. The [cybersecurity sub-plan](CYBERSECURITY_IMPLEMENTATION_PLAN.md) tracks bounded parsing, malformed-input campaigns, sanitizers and security release checks.

Bring standalone libdxfrw to the useful DXF and DWG behavior of the bundled codec and consumer in LibreCAD `master`. Preserve LibreCAD’s 2D import, edit, save and reopen workflows, support LibreCAD_3 and other 3D consumers through the same codec, and qualify FreeCAD’s `dwg2dxf` handoff. Compare operations and data preserved, including defaults and diagnostics, before deciding whether a difference needs a port, a consumer adapter, or an explicit limitation. Use independent implementations to test the result. [LibreCAD bundled codec](https://github.com/LibreCAD/LibreCAD/tree/7fb90e338687619dcde4de33b8d8f5aae96d0eea/libraries/libdxfrw) · [Standalone upstream baseline](https://github.com/LibreCAD/libdxfrw/commit/d68fb1ed937ad2a74a54f6208277ec10a1b031b0)

Prioritize differences that affect what a CAD user can open, see, edit or save. For each change to drawing behavior, identify the affected data and operation and define the expected geometry, appearance or object relationships after reopening. Where the target format cannot represent a drawing or edit, record what the application reports and verify that the existing destination is preserved.

The last full cross-repository review compared LibreCAD `master` at `7fb90e338` with standalone `origin/master` at `d68fb1ed9`; retain that lock for its original evidence. A fresh `git ls-remote` on 2026-11-30 found LibreCAD at `b7bd6b692804bb657b050c6a5652a231d3b566b6`, standalone at `d68fb1ed937ad2a74a54f6208277ec10a1b031b0`, and LibreCAD_3 at `9162c85325fe548df8ceec0b32b1a202c5a78ce5`. Recheck at integration because remote heads can move. The local codec candidate includes `48f181a98` and the LibreCAD candidate includes `4544d679`. Pin the actual consumer and bundled codec revisions again at integration. Retain the original migration lock as the baseline for its existing route inventory and receipts. The current candidate requires C++17, while the repository instructions require C++14; resolving that compatibility gap is an explicit release prerequisite (C0.2). Reopened outputs, generated control cases, compatibility comparisons and release evidence live in research receipts and Git history. [Migration lock](metadata/libdxfrw-target-lock.json) · [Comparison ledger](LIBRECAD_DXFRW_UPGRADE_PLAN.md#feature-completeness-ledger) · [Previous queue and evidence links](https://github.com/dxli/libdxfrw/blob/84f7b9f40d0980463a185fdcb338c18dbaa53109/DWG_DXF_OPEN_SOURCE_PARITY_PLAN.md)

**21 package gates remain open** (P4 3, P5 7, P6 5, P7 4, P8 2). These gates are not an exhaustive feature count or an estimate of remaining effort; the coverage reconciliation below may identify more work. The six P9 dispositions are advisory and excluded from the count. All 15 support claims remain experimental. The staged annotation implementation digest is `727359d364ef14a222aed78347c1788a0d4a516b0ca53486c71526b39dc7c675` (828 inputs), verified in the clean integration candidate. [Claim status](metadata/qualified-format-status-v1.json) · [Support matrix](metadata/support-matrix-v1.json)

## Current progress, readiness and speed

Committed progress is calculated from the ledger at 541b16df966a. The latest commit closes the P5-G source-owner inventory. Constraint serialization and graph ownership are mapped; native solver behavior and parent qualification remain open.

| Workstream | Completed / active | Open | Ready / conditional / blocked |
|---|---:|---:|---:|
| Codec | 93/281 (33.1%) | 188 | 1 / 185 / 2 |
| Consumer / 3D / qualification | 13/101 (12.9%) | 88 | 0 / 88 / 0 |
| Refactoring / API | 8/38 (21.1%) | 30 | 0 / 30 / 0 |
| Cybersecurity / parser resilience | 114/119 (95.8%) | 5 | 0 / 5 / 0 |

Codec remains **93/281 (33.096085%)**; the P5-G closure earned **+0.355872 percentage points**. The current readiness review is **1 ready / 185 conditional / 2 blocked**. The C3.1 ISO reader-candidate outcome is the only ready codec item. P4-C.1 is blocked on an eligible AC1027 producer profile and source/output witnesses. P6-E.1 is blocked pending primary authority or a qualified discriminator and native state for the exact AC1024 HEADER suffix. The local audit did not classify its 739 bytes; strict and partial-output refusal remain in place. Consumer, refactoring and cybersecurity counts are unchanged. Worktree-only ledger edits are excluded from committed progress.

The historical coarse baseline was codec **27/82 (32.9%)**, consumer **2/49 (4.1%)**, and refactoring **6/22 (27.3%)**. Earlier checkpoints remain traceable through the ledger and Git. [Slice ledger](docs/research/subplan-slice-progress-2026-12-01.json) · [Historical baseline](docs/research/subplan-progress-baseline-2026-12-01.json) · [Frame-capture work stages](docs/research/p0-c3-iso-reader-candidate-commit-plan-2026-12-02.md#frames-work-stage) · [Isolated candidate checkpoints](docs/research/p0-c3-pr106-local-checkpoints-2026-12-03.md)
## Coverage and correctness contract

Record a row for each affected **format × operation × version × producer profile × consumer/platform**. A row records typed, normalized, opaque, refused or explicitly partial behavior plus the source and output evidence. Track import fidelity, editable behavior, output fidelity and external qualification separately. Start with the locked route inventory and diff the current bundled source list, reader dispatch, facade and callbacks against its locked snapshot. Compare changed and adjacent routes against the standalone build on equivalent inputs. Both current trees retain the pre-R13 reader dispatch and the `dxfRW::read/write` entry points. The bundle requires `addPlotSettings`, while standalone keeps its default implementation for existing adapters. Check observable payloads and defaults as well as symbol presence. [Bundled interface](https://github.com/LibreCAD/LibreCAD/blob/7fb90e338687619dcde4de33b8d8f5aae96d0eea/libraries/libdxfrw/src/drw_interface.h) · [Bundled DWG dispatch](https://github.com/LibreCAD/LibreCAD/blob/7fb90e338687619dcde4de33b8d8f5aae96d0eea/libraries/libdxfrw/src/libdwgr.cpp) Record a documented exclusion for each uncovered item with the trigger that would reopen it. Dispatch coverage counts a recognized route and is tracked separately from verified read/write support. Claim eligibility follows the published qualification policy. [Support policy](docs/UPGRADE_SUPPORT.md)

| Surface | Requirements and cases to retain or qualify |
|---|---|
| DWG container | Keep existing pre-R13 reader routes in the regression matrix for `AC14`, `AC210`, `AC1003`, `AC1004`, `AC1006` and `AC1009`. Exercise unknown-version and `AC1002` refusal separately. Cover `AC1012/14/15` locator tables, `AC1018` page maps, separate `AC1021` compression and strings, and `AC1024/27/32` version and maintenance changes. Distinguish physical file offsets from logical AcDbObjects offsets. Check section size, checksums, sentinels, page/map bounds, signed object-map location deltas, duplicates and following-record alignment. AcDs begins in the R2013 family. For R2018 retain the R2013 container lineage and verify the documented record, AUXHEADER and HEADER differences. Enumerate admitted DWG write routes separately. [ODA v5.4.1 §§2–10, 20, 23–24](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf) · [Reader dispatch](src/libdwgr.cpp) |
| Parser security | No open security slice is ready. Four conditional slices remain: the next exact DWG count/length owner after generated AC1021 standalone TABLECONTENT controls for column, row and per-row cell counts, cell-content and per-content attribute counts, custom-data collections on columns/rows/cells, and merged-range and field-reference counts; remaining page profiles; residual truncation; and the SEC.5 release gate. The controls mutate one ODA-defined count at a time in encoder-produced objects, refuse at local resource guards before repeat traversal, clear parser state and pass corrected same-instance retry under ASan. ODA §§20.4.97 and 20.4.100 define the field layouts, not local caps. Focused CTest passes 1/1; the clean-snapshot 1,505-test inventory and workflow contract pass. Other count/length, page, truncation and release-gate work remains open. [TABLECONTENT count receipts](docs/research/parser-security-ac1021-tablecontent-column-count-2026-12-05.md), [custom-data receipts](docs/research/parser-security-ac1021-tablecontent-column-custom-item-count-2026-12-05.md) · [merged-range receipt](docs/research/parser-security-ac1021-tablecontent-merged-range-count-2026-12-05.md) · [field-reference receipt](docs/research/parser-security-ac1021-tablecontent-field-reference-count-2026-12-05.md). |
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
| AC1024 ISO LINE/EED reader | Continue the ready `.reader-candidate.frames` work on the pinned drawing. | Complete the physical over-cap and final-parent acceptance in the frame checklist. Keep same-read graph, staged BLOCKS, and output eligibility gated on their own evidence. |
| Consumer qualification | Run the five ready input inventories: `C4.1.s01`, `C5.3.s01`, `P7-H.s01`, `P8-D2.input.s01`, and `P8-D3.input.s01`. | Pin the drawing, build and provider for each eligible route, and record what operation can be verified. C4 output acceptance requires the same-profile C1 source proof and C2/C3 staged checks before independent save/reopen acceptance. |
| Refactoring and API | No ready R6/R5 slice. `R6.1.s02` is complete with the matched affected-target baseline and the two-predicate private boundary. | Next, complete the R6.2 extraction gates; keep R5 implementation conditional on a proven shipped ABI baseline. [R6.1 evidence](docs/research/r61-filter-build-impact-2026-12-04.md). |
| Parser security | No SEC.4 slice is ready; four conditional slices remain: the next exact DWG count/length owner after the AC1021 TABLECONTENT count controls, remaining page profiles, residual truncation and SEC.5 release gate. | Generated AC1021 TABLECONTENT controls cover the column, row and per-row cell counts, cell-content and per-content attribute counts, column/row/cell custom-data counts and merged ranges. They mutate one ODA-defined count in an encoder-produced control, reach the local guard before repeat traversal, reset parser state and pass corrected same-instance retry under ASan. Focused CTest passes 1/1; clean-snapshot inventory (1,505 tests) and workflow contract pass. Other count/length, page, truncation and release-gate work remains open. [TABLECONTENT count receipts](docs/research/parser-security-ac1021-tablecontent-column-count-2026-12-05.md) · [TABLECONTENT custom-data receipts](docs/research/parser-security-ac1021-tablecontent-column-custom-item-count-2026-12-05.md) · [merged-range receipt](docs/research/parser-security-ac1021-tablecontent-merged-range-count-2026-12-05.md) · [field-reference receipt](docs/research/parser-security-ac1021-tablecontent-field-reference-count-2026-12-05.md). |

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

## Post-commit progress — `b654d5225d0e`

Commit `b654d5225d0ed357c7f6b8e103ef0e73eec2f3ab` compared with first parent `6edc2cd5e0879d96b18c72dfdf3d89753a6d86fb`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 83/87 (95.4%; ratio 95.402299%) | 84/88 (95.5%; ratio 95.454545%) | 4 → 4 | +1 | +1 units, +1.136364 pp (shown +1.1 pp) | -1.084117 pp (denominator +1) | +0.000000 pp | +0.052247 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1032-tablestyle-cell-border-count-corpus`.
  - added: `SEC.4.ac1032-tablestyle-cell-border-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1032-tablestyle-border-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-leader-point-count`.

### Implementation speed
First-parent window `e8e3c8495a0c..b654d5225d0e`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 9023 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `fac5cb74e510`

Commit `fac5cb74e5106b9e41c6531c09c85d4fc62f2408` compared with first parent `b654d5225d0ed357c7f6b8e103ef0e73eec2f3ab`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 84/88 (95.5%; ratio 95.454545%) | 85/89 (95.5%; ratio 95.505618%) | 4 → 4 | +1 | +1 units, +1.123596 pp (shown +1.1 pp) | -1.072523 pp (denominator +1) | +0.000000 pp | +0.051073 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-page-map-physical-envelope-corpus`.
  - added: `SEC.4.ac1021-page-map-physical-envelope-corpus`, `SEC.4.dwg-page-profile-after-ac1021-page-map-physical-envelope`.
  - retired: `SEC.4.dwg-page-profile-after-ac1021-r2007-data-pages`.

### Implementation speed
First-parent window `e5fa98ea96bd..fac5cb74e510`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 9522 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `ed09f88dec41`

Commit `ed09f88dec41d73467382211e32f0948a4221f6c` compared with first parent `fac5cb74e5106b9e41c6531c09c85d4fc62f2408`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 85/89 (95.5%; ratio 95.505618%) | 86/90 (95.6%; ratio 95.555556%) | 4 → 4 | +1 | +1 units, +1.111111 pp (shown +1.1 pp) | -1.061174 pp (denominator +1) | +0.000000 pp | +0.049938 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1027-binary-dxf-signature-terminator-truncation-corpus`.
  - added: `SEC.4.ac1027-binary-dxf-signature-terminator-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-signature-terminator`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-string-terminator`.

### Implementation speed
First-parent window `c0330ac8391b..ed09f88dec41`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 9236 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `f30217172d07`

Commit `f30217172d079927b0a59cf4eae71a831ef22fc2` compared with first parent `ed09f88dec41d73467382211e32f0948a4221f6c`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 86/90 (95.6%; ratio 95.555556%) | 87/91 (95.6%; ratio 95.604396%) | 4 → 4 | +1 | +1 units, +1.098901 pp (shown +1.1 pp) | -1.050061 pp (denominator +1) | +0.000000 pp | +0.048840 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.binary-dxf-group310-payload-truncation-corpus`.
  - added: `SEC.4.binary-dxf-group310-payload-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-signature-terminator`.

### Implementation speed
First-parent window `ebc685b3efdc..f30217172d07`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 32608 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `9b0b909f33aa`

Commit `9b0b909f33aa34e6b9bd9076cf53d8f854b05b0b` compared with first parent `f30217172d079927b0a59cf4eae71a831ef22fc2`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 87/91 (95.6%; ratio 95.604396%) | 88/92 (95.7%; ratio 95.652174%) | 4 → 4 | +1 | +1 units, +1.086957 pp (shown +1.1 pp) | -1.039178 pp (denominator +1) | +0.000000 pp | +0.047778 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.binary-dxf-group310-length-byte-truncation-corpus`.
  - added: `SEC.4.binary-dxf-group310-length-byte-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310-length-byte`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310`.

### Implementation speed
First-parent window `fd2ca64b8622..9b0b909f33aa`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 31709 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `8b08c4a261e1`

Commit `8b08c4a261e11e22e1b6fb00e0e8cd16acbca2fd` compared with first parent `9b0b909f33aa34e6b9bd9076cf53d8f854b05b0b`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 88/92 (95.7%; ratio 95.652174%) | 89/93 (95.7%; ratio 95.698925%) | 4 → 4 | +1 | +1 units, +1.075269 pp (shown +1.1 pp) | -1.028518 pp (denominator +1) | +0.000000 pp | +0.046751 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.binary-dxf-group310-code-truncation-corpus`.
  - added: `SEC.4.binary-dxf-group310-code-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310-code`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310-length-byte`.

### Implementation speed
First-parent window `dc888c81bc3b..8b08c4a261e1`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 30930 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `d8c9bdaf6da1`

Commit `d8c9bdaf6da1e58b44a49041992a7bee238676d6` compared with first parent `8b08c4a261e11e22e1b6fb00e0e8cd16acbca2fd`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 89/93 (95.7%; ratio 95.698925%) | 90/94 (95.7%; ratio 95.744681%) | 4 → 4 | +1 | +1 units, +1.063830 pp (shown +1.1 pp) | -1.018074 pp (denominator +1) | +0.000000 pp | +0.045756 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1027-binary-dxf-signature-body-present-truncation-corpus`.
  - added: `SEC.4.ac1027-binary-dxf-signature-body-present-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-signature-body-present`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310-code`.

### Implementation speed
First-parent window `2a27d97bf1ed..d8c9bdaf6da1`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 30636 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `d4a7d2f66c8a`

Commit `d4a7d2f66c8adb5e92e7f09dc2f9b795ed77c81d` compared with first parent `d8c9bdaf6da1e58b44a49041992a7bee238676d6`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 90/94 (95.7%; ratio 95.744681%) | 91/95 (95.8%; ratio 95.789474%) | 4 → 4 | +1 | +1 units, +1.052632 pp (shown +1.1 pp) | -1.007839 pp (denominator +1) | +0.000000 pp | +0.044793 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-column-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-column-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-column-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1032-tablestyle-border-count`.

### Implementation speed
First-parent window `799f08366071..d4a7d2f66c8a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 30267 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `7e91d01cea6a`

Commit `7e91d01cea6a0fb8ce3806ee2f51008d4437ee77` compared with first parent `d4a7d2f66c8adb5e92e7f09dc2f9b795ed77c81d`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 91/95 (95.8%; ratio 95.789474%) | 92/96 (95.8%; ratio 95.833333%) | 4 → 4 | +1 | +1 units, +1.041667 pp (shown +1.0 pp) | -0.997807 pp (denominator +1) | +0.000000 pp | +0.043860 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-row-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-row-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-row-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-column-count`.

### Implementation speed
First-parent window `6edc2cd5e087..7e91d01cea6a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 30375 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `e787a862da36`

Commit `e787a862da36421d7e5f9ead272142a9d366b502` compared with first parent `7e91d01cea6a0fb8ce3806ee2f51008d4437ee77`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 92/96 (95.8%; ratio 95.833333%) | 93/97 (95.9%; ratio 95.876289%) | 4 → 4 | +1 | +1 units, +1.030928 pp (shown +1.0 pp) | -0.987973 pp (denominator +1) | +0.000000 pp | +0.042955 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-cell-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-cell-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-row-count`.

### Implementation speed
First-parent window `b654d5225d0e..e787a862da36`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 29648 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `37e069ddf892`

Commit `37e069ddf892189a814da922996d742261fd7d82` compared with first parent `e787a862da36421d7e5f9ead272142a9d366b502`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 93/97 (95.9%; ratio 95.876289%) | 94/98 (95.9%; ratio 95.918367%) | 4 → 4 | +1 | +1 units, +1.020408 pp (shown +1.0 pp) | -0.978329 pp (denominator +1) | +0.000000 pp | +0.042079 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-cell-content-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-cell-content-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-content-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-count`.

### Implementation speed
First-parent window `fac5cb74e510..37e069ddf892`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 28918 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `7ae2134bbfbf`

Commit `7ae2134bbfbfcb367d1867757d038dd584709cef` compared with first parent `37e069ddf892189a814da922996d742261fd7d82`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 94/98 (95.9%; ratio 95.918367%) | 95/99 (96.0%; ratio 95.959596%) | 4 → 4 | +1 | +1 units, +1.010101 pp (shown +1.0 pp) | -0.968872 pp (denominator +1) | +0.000000 pp | +0.041229 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-cell-attribute-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-cell-attribute-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-attribute-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-content-count`.

### Implementation speed
First-parent window `ed09f88dec41..7ae2134bbfbf`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 28758 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `ce792be84477`

Commit `ce792be84477016498ee8091501fce4e81d9fb23` compared with first parent `7ae2134bbfbfcb367d1867757d038dd584709cef`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 95/99 (96.0%; ratio 95.959596%) | 96/100 (96.0%; ratio 96.000000%) | 4 → 4 | +1 | +1 units, +1.000000 pp (shown +1.0 pp) | -0.959596 pp (denominator +1) | +0.000000 pp | +0.040404 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-cell-custom-item-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-cell-custom-item-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-custom-item-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-attribute-count`.

### Implementation speed
First-parent window `f30217172d07..ce792be84477`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5203 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.
## Post-commit progress — `aa274d690321`

Commit `aa274d690321db5579498a7db0ca5047a032a469` compared with first parent `ce792be84477016498ee8091501fce4e81d9fb23`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 96/100 (96.0%; ratio 96.000000%) | 97/101 (96.0%; ratio 96.039604%) | 4 → 4 | +1 | +1 units, +0.990099 pp (shown +1.0 pp) | -0.950495 pp (denominator +1) | +0.000000 pp | +0.039604 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-column-custom-item-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-column-custom-item-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-column-custom-item-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-custom-item-count`.

### Implementation speed
First-parent window `9b0b909f33aa..aa274d690321`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5121 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.
## Post-commit progress — `6b9050a6c299`

Commit `6b9050a6c299be6e93d2800bd9cb8006e78f485b` compared with first parent `aa274d690321db5579498a7db0ca5047a032a469`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 97/101 (96.0%; ratio 96.039604%) | 98/102 (96.1%; ratio 96.078431%) | 4 → 4 | +1 | +1 units, +0.980392 pp (shown +1.0 pp) | -0.941565 pp (denominator +1) | +0.000000 pp | +0.038827 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-row-custom-item-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-row-custom-item-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-row-custom-item-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-column-custom-item-count`.

### Implementation speed
First-parent window `8b08c4a261e1..6b9050a6c299`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5396 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.
## Post-commit progress — `09096d2889f9`

Commit `09096d2889f9b6fc12d2c3f0b99854e39bc2f365` compared with first parent `6b9050a6c299be6e93d2800bd9cb8006e78f485b`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 98/102 (96.1%; ratio 96.078431%) | 99/103 (96.1%; ratio 96.116505%) | 4 → 4 | +1 | +1 units, +0.970874 pp (shown +1.0 pp) | -0.932800 pp (denominator +1) | +0.000000 pp | +0.038073 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-merged-range-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-merged-range-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-merged-range-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-row-custom-item-count`.

### Implementation speed
First-parent window `d8c9bdaf6da1..09096d2889f9`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5514 seconds elapsed.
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
