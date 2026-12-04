# Cybersecurity and hostile-input resilience plan

## Objective and threat model

Protect DXF and DWG consumers from crafted, truncated, oversized and internally inconsistent files. Keep parsing bounded in memory and time, prevent arithmetic wrap and out-of-range reads/writes, fail closed on invalid framing, preserve caller state and output files on failure, and keep corrected retries usable.

The covered surface is the library's file-backed and in-memory DXF/DWG readers, versioned page decompression, record and graph walks, callback boundaries, and `dwg2dxf` output publication. Dependency supply-chain review, operating-system sandboxing, GUI application policy and formal vulnerability certification remain separate work unless an explicit repository slice is added.

## Current controls

The [surface inventory](docs/research/parser-security-surface-inventory-2026-12-03.md) records parser entry points, existing DXF/DWG count and byte limits, object budgets, deterministic fuzz tests, and build/runtime gaps. Current resource limits are not treated as format semantics. Versioned DWG parsing remains governed by ODA v5.4.1 and producer-bound evidence.

## Closed-slice evidence

Closed slices have been removed from the active queue. Their scoped receipts remain in `docs/research/parser-security-*`; per-commit progress snapshots remain below.

## Remaining execution queue

| Slice | State | Next action and acceptance |
|---|---|---|
| `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-leader-point-count` | Conditional | Select the next exact source/version DWG count or length owner outside completed AC1021 2D/3D/PFACE/MESH POLYLINE and LWPOLYLINE vertex/bulge/width counts, the AC1024+ LWPOLYLINE vertex-ID count, generated AC1024 `AcDbSubDMesh` vertex, face-stream, edge and crease-count guards, the ODA-defined AC1024 IMAGE clip-vertex and MLEADER root-break/line-point/leader-line/root/column-size counts, SPLINE knot/fit/control-point counts and LEADER point counts, INSERT and MINSERT owned-object count controls and prior completed controls. Bind a source-supported positive control, mutate only the candidate field, and prove intended-guard refusal, bounded state/output behavior and corrected retry where supported. |
| `SEC.4.dwg-page-profile-after-ac1021-r2007-data-pages` | Conditional | Select the next exact AC1021 physical page range/arithmetic owner or a source-bound R2004+ system/data-page profile; bind its layout to ODA and the reader owner, then prove bounded refusal, diagnostic/state behavior and corrected page/full-file retry. The AC1021 section-map extent and data-page transform-selection profiles are complete; direct decompressor API size-window checks are separate. |
| `SEC.4.residual-dxf-dwg-truncation-after-ascii-dxf-group10` | Conditional | Select the next exact DXF record or DWG entity/object/file-frame truncation owner and field outside the completed AC1024 VIEWPORT detached string-stream/final-handle-byte, AC1021 POINT X-axis angle, and AC1021 ELLIPSE end-parameter, ARC end-angle, LINE extrusion, and ASCII and Binary DXF group 10 numeric-field truncation controls. Prove bounded refusal, caller/output preservation and corrected retry where supported. |
| `SEC.4.reference-cycle-after-acis-sab21800-face-loop` | Conditional | Select the next exact nested-reference or graph-cycle owner after the generated SAB 21800 face-loop, AC1015 legacy entity-chain, and AC1015 INSERT/ATTRIB staging-cycle controls. Bind its semantics and caller/output state boundary, then prove bounded traversal and its refusal or cycle diagnostic. Require corrected retry only where that owner supports reset after publication. |
| `SEC.5.security-release-gate` | Conditional | Register reproducible sanitizer and fuzz jobs for supported toolchains; bind corpus, build, source and test manifests to the release candidate. Review time and memory budgets and confirm all failures remain diagnostic and fail closed. |

## Acceptance rules

- Prefer public in-memory entry points for fuzzing. Use a fresh reader and callback sink per input unless the test specifically targets retry and state reset.
- Bound input size, decoded output, object counts, nesting, total work and runtime. Check arithmetic before allocation and before pointer or offset calculations.
- Keep generated and proprietary inputs separate. Commit only locally generated fixtures or fixtures with approved repository provenance.
- Record the exact malformed condition and prove the case reaches it. A no-crash run does not establish complete parser security.
- Preserve valid controls, destination sentinels, ordinary callbacks and corrected same-instance retry for paths where those contracts apply.
- Run focused tests for each change. Keep platform, compiler and sanitizer coverage visible; missing runtimes are explicit prerequisites, not implied passes.

## Progress

The workstream is **81/86 (94.2%)** complete. From 80/85 (94.1%), this completed slice earns +1.162791 percentage points at the new denominator; the denominator increase contributes −1.094391 pp, for net +0.068399 pp (+0.1 pp displayed). Five conditional slices remain and none is ready. The percentage is derived from the cybersecurity slice ledger and describes only this queue. Closed-slice evidence is retained in individual receipts; unresolved count/length, page, truncation, graph-cycle and release-gate work remains active.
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
