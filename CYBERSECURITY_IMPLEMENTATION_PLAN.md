# Cybersecurity and hostile-input resilience plan

## Objective and threat model

Protect DXF and DWG consumers from crafted, truncated, oversized and internally inconsistent files. Keep parsing bounded in memory and time, prevent arithmetic wrap and out-of-range reads/writes, fail closed on invalid framing, preserve caller state and output files on failure, and keep corrected retries usable.

The covered surface is the library's file-backed and in-memory DXF/DWG readers, versioned page decompression, record and graph walks, callback boundaries, and `dwg2dxf` output publication. Dependency supply-chain review, operating-system sandboxing, GUI application policy and formal vulnerability certification remain separate work unless an explicit repository slice is added.

## Current controls

The [surface inventory](docs/research/parser-security-surface-inventory-2026-12-03.md) records parser entry points, existing DXF/DWG count and byte limits, object budgets, deterministic fuzz tests, and build/runtime gaps. The [hosted sanitizer workflow receipt](docs/research/parser-security-hosted-sanitizer-workflow-2026-12-05.md) records the GCC 13 ASan/UBSan regression lane. The new [hosted libFuzzer workflow receipt](docs/research/parser-security-hosted-libfuzzer-workflow-2026-12-05.md) records Clang 18.1.3, approved seeds, corpus hashing and bounded RSS/time/input limits. Both hosted results and sanitizer-lane per-vector input hashes remain open; the sanitizer job has no per-process RSS cap. Current resource limits are not treated as format semantics. Versioned DWG parsing remains governed by ODA v5.4.1 and producer-bound evidence.

## Closed-slice evidence

Closed slices have been removed from the active queue. Their scoped receipts remain in `docs/research/parser-security-*`; per-commit progress snapshots remain below. Recent AC1024 TABLE count receipts cover break-data manual positions and row ranges plus inline TABLECONTENT columns, rows, per-row cells, cell contents, column, cell and row custom items, cell attributes, field references and merged ranges. Existing cross-platform qualification workflows and a scheduled/manual deterministic fuzz lane predated the SEC.5 review, so its earlier “no project workflow” rationale was stale. The SEC.5 parent release-gate item was retired and split into workflow registration, hosted-run evidence and coverage-guided release-corpus outcomes. The sanitizer workflow-registration slice is closed by [its receipt](docs/research/parser-security-hosted-sanitizer-workflow-2026-12-05.md), and the Clang/libFuzzer workflow-registration slice by [its receipt](docs/research/parser-security-hosted-libfuzzer-workflow-2026-12-05.md). Neither receipt claims a hosted run. TABLE receipts: [manual-position](docs/research/parser-security-ac1024-table-manual-position-count-2026-12-05.md), [row-range](docs/research/parser-security-ac1024-table-row-range-count-2026-12-05.md), [inline column](docs/research/parser-security-ac1024-table-inline-column-count-2026-12-05.md), [inline row](docs/research/parser-security-ac1024-table-inline-row-count-2026-12-05.md), [inline row cell](docs/research/parser-security-ac1024-table-inline-row-cell-count-2026-12-05.md), [inline cell content](docs/research/parser-security-ac1024-table-inline-cell-content-count-2026-12-05.md), [column custom items](docs/research/parser-security-ac1024-table-column-custom-item-count-2026-12-05.md), [cell custom items](docs/research/parser-security-ac1024-table-cell-custom-item-count-2026-12-05.md), [row custom items](docs/research/parser-security-ac1024-table-row-custom-item-count-2026-12-05.md), [cell attributes](docs/research/parser-security-ac1024-table-cell-attribute-count-2026-12-05.md), [field references](docs/research/parser-security-ac1024-table-field-reference-count-2026-12-05.md), and [merged ranges](docs/research/parser-security-ac1024-table-merged-range-count-2026-12-05.md).

## Remaining execution queue

| Slice | State | Next action and acceptance |
|---|---|---|
| `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-table-merged-range-count` | Conditional | Select the next independent DWG entity, object, section/page or aggregate count/length owner and version after the AC1024 inline TABLECONTENT count families are qualified. Bind its ODA field, parser guard, positive-control provenance, destination/state contract and retry path before implementation. Preserve following bytes/streams where possible and keep resource limits distinct from format maxima. |
| `SEC.4.dwg-page-profile-after-ac1021-page-map-physical-envelope` | Conditional | Select the next exact AC1021 physical page range/arithmetic owner beyond the completed `parseSectionPageMap` cumulative physical page end bound, or a source-bound R2004+ system/data-page profile; bind its layout to ODA and the reader owner, then prove bounded refusal, diagnostic/state behavior and corrected page/full-file retry. The AC1021 section-map extent, page-map physical envelope and data-page transform-selection profiles are complete; direct decompressor API size-window checks are separate. |
| `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-signature-body-present` | Conditional | Select the next exact DXF record or DWG entity/object/file-frame truncation owner and field outside completed ASCII/Binary DXF group 10 numeric fields, Binary DXF group 1 string terminator, Binary DXF 21-byte signature prefix, Binary DXF group 310 two-byte group-code/length-byte/declared-payload boundaries, and AC1027 Binary DXF final-signature-NUL truncation with the original body retained; plus AC1024 VIEWPORT detached string-stream/final-handle-byte, AC1021 POINT X-axis angle, ELLIPSE end-parameter, ARC end-angle, and LINE extrusion controls. Prove bounded refusal, caller/output preservation and corrected retry where supported. |
| `SEC.5.hosted-release-run-evidence-after-sanitizer-workflow` | Conditional | Run `.github/workflows/parser-security.yml` on an exact release candidate, retain its manifest and CTest artifact, record the observed compiler/build/test results, and disposition every failure, sanitizer report or timeout. State the platform/format coverage actually observed; do not infer an RSS cap from the hosted runner label. |
| `SEC.5.coverage-guided-hosted-run-evidence-after-fuzzer-workflow` | Conditional | Run the Clang/libFuzzer job on an exact release candidate, archive its seed/final-corpus hashes, compile commands, fuzz logs, corpus and crash artifacts, then disposition every nonzero result, sanitizer report, timeout or crash. Record realized input counts and memory observations and state uncovered platforms/formats. |
## Acceptance rules

- Prefer public in-memory entry points for fuzzing. Use a fresh reader and callback sink per input unless the test specifically targets retry and state reset.
- Bound input size, decoded output, object counts, nesting, total work and runtime. Check arithmetic before allocation and before pointer or offset calculations.
- Keep generated and proprietary inputs separate. Commit only locally generated fixtures or fixtures with approved repository provenance.
- Record the exact malformed condition and prove the case reaches it. A no-crash run does not establish complete parser security.
- Preserve valid controls, destination sentinels, ordinary callbacks and corrected same-instance retry for paths where those contracts apply.
- Run focused tests for each change. Keep platform, compiler and sanitizer coverage visible; missing runtimes are explicit prerequisites, not implied passes.

## Progress

The workstream is **114/119 (95.8%; ratio 95.798319%)** complete. This commit closes the SEC.5 hosted Clang/libFuzzer workflow-registration slice and replaces the toolchain/seed selection gate with one conditional hosted-run evidence slice. It earns +0.840336 percentage points; the denominator effect is -0.804729 pp, for a net +0.035607 pp (+0.0 pp at one-decimal display). Five conditional slices remain and none is ready. The percentage is derived from the cybersecurity slice ledger and describes only this queue. Closed-slice evidence is retained in individual receipts; other versioned count/length, page, truncation, sanitizer hosted-run and coverage-guided hosted-run evidence remains active.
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
