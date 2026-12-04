# Cybersecurity and hostile-input resilience plan

## Objective and threat model

Protect DXF and DWG consumers from crafted, truncated, oversized and internally inconsistent files. Keep parsing bounded in memory and time, prevent arithmetic wrap and out-of-range reads/writes, fail closed on invalid framing, preserve caller state and output files on failure, and keep corrected retries usable.

The covered surface is the library's file-backed and in-memory DXF/DWG readers, versioned page decompression, record and graph walks, callback boundaries, and `dwg2dxf` output publication. Dependency supply-chain review, operating-system sandboxing, GUI application policy and formal vulnerability certification remain separate work unless an explicit repository slice is added.

## Current controls

The [surface inventory](docs/research/parser-security-surface-inventory-2026-12-03.md) records parser entry points, existing DXF/DWG count and byte limits, object budgets, deterministic fuzz tests, and build/runtime gaps. Current resource limits are not treated as format semantics. Versioned DWG parsing remains governed by ODA v5.4.1 and producer-bound evidence.

## Completed outcomes

| Slice | Result |
|---|---|
| `SEC.1.surface-inventory` | Entry points, existing bounds and test lanes are inventoried with exact source blobs, worktree hashes, toolchain checks and residual gaps. [Receipt](docs/research/parser-security-surface-inventory-2026-12-03.json) |
| `SEC.2.long-campaign-asan-ubsan` | The opt-in deterministic hardening suite passed under ASan/UBSan, including 65,536 ASCII DXF inputs, 16,384 DWG buffers and 8,192 malformed in-memory vectors. [Receipt](docs/research/parser-security-long-campaign-asan-ubsan-2026-12-04.md) |
| `SEC.3.coverage-guided-drivers` | Three bounded libFuzzer targets exercise public in-memory ASCII DXF, binary DXF and version-dispatched DWG readers under ASan/UBSan. All three smoke runs completed without sanitizer findings or crash artifacts. [Receipt](docs/research/parser-security-libfuzzer-2026-12-04.md) |
| `SEC.4.dxf-budget-corpus` | Focused CTest selection for generated DXF record-count, token-length and input-byte boundary vectors, including resource diagnostics and same-facade retry. Passed under AddressSanitizer. [Receipt](docs/research/parser-security-dxf-budget-corpus-2026-12-04.md) |
| `SEC.4.dwg-object-map-budget-corpus` | Generated one-entry DWG handle-map vector reaches the aggregate object-budget guard; zero-budget refusal leaves the published map empty, and the one-object control passes under AddressSanitizer. [Receipt](docs/research/parser-security-dwg-object-budget-corpus-2026-12-04.md) |
| `SEC.4.ac1021-solid-trace-truncation-corpus` | Eight generated AC1021 SOLID/TRACE bodies reject one-byte truncation and accept the corrected body on the same parser under AddressSanitizer. [Receipt](docs/research/parser-security-ac1021-solid-trace-truncation-corpus-2026-12-04.md) |
| `SEC.4.ac1012-ac1014-table-truncation-corpus` | Generated AC1012/AC1014 TABLE bodies reject two handle-tail truncations, reset state, and accept corrected same-parser retry under AddressSanitizer. [Receipt](docs/research/parser-security-ac1012-ac1014-table-truncation-corpus-2026-12-04.md) |
| `SEC.4.ac1021-vertex-truncation-corpus` | Generated AC1021 2D VERTEX body rejects final-byte truncation, resets state, and accepts corrected same-parser retry under AddressSanitizer. [Receipt](docs/research/parser-security-ac1021-vertex-truncation-corpus-2026-12-04.md) |
| `SEC.4.dwg-decompressor-size-bounds-corpus` | R2004/R2007 decompressor APIs reject oversized input/output windows before writes, preserve sentinels, and accept valid retry under AddressSanitizer. [Receipt](docs/research/parser-security-dwg-decompressor-size-bounds-2026-12-04.md) |
| `SEC.4.ascii-binary-dxf-whole-source-truncation-corpus` | Generated ASCII/Binary DXF whole-source buffers reject a final-four-byte truncation without granting authority, then accept corrected input on the same `dxfRW` and sink under AddressSanitizer. [Receipt](docs/research/parser-security-ascii-binary-dxf-whole-source-truncation-corpus-2026-12-04.md) |
| `SEC.4.ac1024-ltype-control-owned-count-corpus` | A minimal generated AC1024 LTYPE_CONTROL body rejects the exact 1,000,001-entry BL count at the resource guard, resets prior state, and accepts corrected same-object retry under AddressSanitizer. [Receipt](docs/research/parser-security-ac1024-ltype-control-owned-count-corpus-2026-12-04.md) |
| `SEC.4.ac1021-circle-arc-truncation-corpus` | Generated AC1021 CIRCLE and ARC bodies reject a one-byte tail truncation, reset geometry state, and accept corrected same-parser retry under AddressSanitizer. [Receipt](docs/research/parser-security-ac1021-circle-arc-truncation-corpus-2026-12-04.md) |
| `SEC.4.ac1024-block-record-owned-count-corpus` | A generated AC1024 BLOCK_RECORD body rejects the exact 0xF00000-entry BL count while more than that many bytes remain, clears prior state, and accepts corrected same-object retry under AddressSanitizer. This is a reader guard, not a DWG semantic maximum. [Receipt](docs/research/parser-security-ac1024-block-record-owned-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-block-record-insert-count-corpus` | A generated AC1024 BLOCK_RECORD body rejects the first nonzero RC marker beyond the 0xF00000 INSERT-chain reader guard, clears prior state, and accepts corrected same-object retry under AddressSanitizer. This is a reader guard, not a DWG semantic maximum. [Receipt](docs/research/parser-security-ac1024-block-record-insert-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-block-record-preview-length-corpus` | A generated AC1024 BLOCK_RECORD body rejects a preview size of 0xA00001 BL with sufficient preview bytes remaining, clears prior state, and accepts corrected same-object retry under AddressSanitizer. This is a reader guard, not a DWG semantic maximum. [Receipt](docs/research/parser-security-ac1024-block-record-preview-size-corpus-2026-12-04.md) |
| `SEC.4.ac1024-block-record-reactor-count-corpus` | A generated AC1024 BLOCK_RECORD body rejects 1,000,001 common reactor handles at the 1,000,000 reader ceiling, clears prior state, and accepts corrected same-object retry under AddressSanitizer. This is a reader resource bound, not a DWG semantic maximum. [Receipt](docs/research/parser-security-ac1024-block-record-reactor-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-group-handle-count-corpus` | A generated AC1024 GROUP body rejects 100,001 member handles at the 100,000 reader ceiling with the complete handle run present, clears prior state, and accepts corrected same-object retry under AddressSanitizer. ODA defines the count and member-handle roles but not this local resource ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1024-group-handle-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-table-geometry-cell-count-corpus` | A generated AC1024 TABLEGEOMETRY body rejects 10,001 cells at the 10,000 reader ceiling with all cell records and soft-pointer handles present, clears prior state, and accepts corrected same-object retry under AddressSanitizer. ODA defines the product count and cell-handle roles, not the local resource ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1024-table-geometry-cell-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-spatial-filter-point-count-corpus` | A generated AC1024 SPATIAL_FILTER body rejects 10,001 points at the 10,000 reader ceiling with the complete point and remaining body data present, clears prior state, and accepts corrected same-object retry under AddressSanitizer. ODA defines the count field and point layout, not the local resource ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1024-spatial-filter-point-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-dictionary-item-count-corpus` | A generated AC1024 DICTIONARY body rejects 100,001 items at the 100,000 reader ceiling with every TV name and soft-owner handle present, clears prior state, and accepts corrected same-object retry under AddressSanitizer. ODA defines the count and field roles, not the local ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1024-dictionary-item-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-field-list-count-corpus` | A generated AC1024 FIELDLIST body rejects 100,001 fields at the 100,000 reader ceiling with the complete soft-pointer handle stream present, clears prior state, and accepts corrected same-object retry under AddressSanitizer. ODA defines the count and handle role, not the local ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1024-field-list-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-sortents-table-entry-count-corpus` | A generated AC1024 SORTENTSTABLE body rejects 100,001 entries at the 100,000 reader ceiling with the complete sort-handle body and entity-reference stream present, clears prior state, and accepts corrected same-object retry under AddressSanitizer. ODA defines the count and handle roles, not the local ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1024-sortents-table-entry-count-corpus-2026-12-04.md) |
| `SEC.4.ac1021-cell-style-map-count-corpus` | A generated AC1021 CELLSTYLEMAP body rejects 100,001 styles at the 100,000 reader ceiling with all style records, names and the owner reference present, clears prior state, and accepts corrected same-object retry under AddressSanitizer. ODA defines the BL count and repeated cell-style fields, not the local ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1021-cell-style-map-count-corpus-2026-12-04.md) |
| `SEC.4.ac1021-field-handle-counts-corpus` | Generated AC1021 FIELD bodies reject 100,001 child-field hard-owner handles and 100,001 field-object soft pointers at the 100,000 reader ceiling, preserve full body/handle runs, clear prior state, and accept corrected same-object retry under AddressSanitizer. ODA defines both BL counts and handle roles, not the local ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1021-field-handle-counts-corpus-2026-12-04.md) |
| `SEC.4.ac1032-table-style-count-corpus` | A generated AC1032 R24 TABLESTYLE body rejects the exact 100,001 count over the 100,000 reader ceiling with every repeated style body, name, bounded string stream and owner handle present; clears prior state and accepts corrected same-object retry under AddressSanitizer. ODA defines the BL count and repeated records, not the reader ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1032-table-style-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-layer-index-entry-count-corpus` | A generated AC1024 LAYER_INDEX body rejects the exact 100,001 entry count over the 100,000 reader ceiling with every indexed body record, name, bounded string stream and hard-pointer entry handle present; clears prior state and accepts corrected same-object retry under AddressSanitizer. ODA defines the BL/BL/TV sequence and handle references, not the reader ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1024-layer-index-entry-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-spline-knot-count-corpus` | A generated AC1024 degree-one SPLINE body rejects the exact 1,000,001 knot count with all 1,000,001 knots and 999,999 matching control points present; seeded parser vectors and the count cursor are preserved, then corrected same-instance retry passes under AddressSanitizer. ODA §20.4.40 defines the repeated knot/control layout, not the local reader ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1024-spline-knot-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-spline-fit-point-count-corpus` | A generated AC1024 degree-one SPLINE scenario-2 body rejects the exact 1,000,001 fit-point count with all 3BD points present; the seeded fit list and count cursor are preserved, then corrected same-instance retry passes under AddressSanitizer. ODA §20.4.40 defines the repeated fit-point layout, not the local reader ceiling as a format maximum. [Receipt](docs/research/parser-security-ac1024-spline-fit-point-count-corpus-2026-12-04.md) |
| `SEC.4.ac1024-spline-fit-point-tail-truncation-corpus` | A generated AC1024 SPLINE scenario-2 body rejects a one-bit truncation at the final fit-point Z BD; the old two-point fit list remains published and corrected same-instance retry accepts the complete three-point body under AddressSanitizer. ODA §20.4.40 defines the repeated 3BD fit-point layout. [Receipt](docs/research/parser-security-ac1024-spline-fit-point-tail-truncation-2026-12-04.md) |
| `SEC.4.ac1024-geodata-face-count-corpus` | A generated AC1024 GEODATA version-2 frame rejects 50,001 mesh faces at the reader ceiling with every triangle record and the complete CIVIL tail present, resets object state, and accepts corrected same-object retry under AddressSanitizer. ODA §20.4.78 defines the BL count and three BL face indices; 50,000 is the reader limit, not a format maximum. [Receipt](docs/research/parser-security-ac1024-geodata-face-count-2026-12-04.md) |
| `SEC.4.ac1024-geodata-point-count-corpus` | A generated AC1024 GEODATA version-2 frame rejects 50,001 mesh points at the reader ceiling with every source/destination 2RD pair and the complete CIVIL tail present, resets object state, and accepts corrected same-object retry under AddressSanitizer. ODA §20.4.78 defines the BL count and repeated point layout; 50,000 is the reader limit, not a format maximum. [Receipt](docs/research/parser-security-ac1024-geodata-point-count-2026-12-04.md) |
| `SEC.4.ac1024-idbuffer-object-id-count-corpus` | A generated AC1024 IDBUFFER frame rejects 100,001 object IDs after encoding every soft-pointer handle, clears published state, and accepts a corrected one-ID same-object retry under AddressSanitizer. ODA §20.4.79 defines the BL count and repeated soft-pointer role; 100,000 is the reader limit, not a format maximum. This direct typed-object test does not prove target graph closure or full-file dispatch. [Receipt](docs/research/parser-security-ac1024-idbuffer-object-id-count-2026-12-04.md) |

## Remaining execution queue

| Slice | State | Next action and acceptance |
|---|---|---|
| `SEC.4.remaining-dwg-versioned-count-length-after-idbuffer-object-id-count` | Conditional | Select the next exact DWG count/length owner and source profile; exercise its over-limit/truncation guard, bounded refusal, state/output preservation and corrected retry where supported. Exclude completed AC1024 LTYPE_CONTROL, BLOCK_RECORD owned/INSERT/preview/reactor counts, GROUP member handles, TABLEGEOMETRY cells, SPATIAL_FILTER points, DICTIONARY items, FIELDLIST items, SORTENTSTABLE entries, AC1021 CELLSTYLEMAP styles, AC1021 FIELD child/object handles, AC1032 TABLESTYLE cell styles, AC1024 LAYER_INDEX entries, AC1024 SPLINE knot/fit-point counts, AC1024 GEODATA point and face counts, and AC1024 IDBUFFER object IDs. |
| `SEC.4.dwg-page-profile-corpus` | Conditional | Bind the next source/profile to authoritative ODA page geometry, then build valid AC1021 or R2004+ page controls and exact page arithmetic/compression mutations that reach the reader guard, refuse within bounds, and allow corrected page/file retry. Direct decompressor API size-window checks are complete separately. |
| `SEC.4.residual-dxf-dwg-truncation-after-spline-fit-point-tail` | Conditional | Select the next exact source/version/owner and bounded field; build complete/truncated controls, prove bounded refusal and caller/output preservation, then corrected same-instance retry where supported. Exclude completed ASCII/Binary DXF whole-source, AC1012/AC1014 TABLE, AC1021 CIRCLE/ARC, SOLID/TRACE and VERTEX, plus AC1024 SPLINE scenario-2 final fit-point Z truncation. |
| `SEC.4.reference-cycle-corpus` | Conditional | Select a concrete nested-reference and object-graph owner; construct valid and cyclic/misnested local controls, prove bounded traversal and refusal/diagnostic, preserve state and test corrected retry where supported. |
| `SEC.5.security-release-gate` | Conditional | Register reproducible sanitizer and fuzz jobs for supported toolchains; bind corpus, build, source and test manifests to the release candidate. Review time and memory budgets and confirm all failures remain diagnostic and fail closed. |

## Acceptance rules

- Prefer public in-memory entry points for fuzzing. Use a fresh reader and callback sink per input unless the test specifically targets retry and state reset.
- Bound input size, decoded output, object counts, nesting, total work and runtime. Check arithmetic before allocation and before pointer or offset calculations.
- Keep generated and proprietary inputs separate. Commit only locally generated fixtures or fixtures with approved repository provenance.
- Record the exact malformed condition and prove the case reaches it. A no-crash run does not establish complete parser security.
- Preserve valid controls, destination sentinels, ordinary callbacks and corrected same-instance retry for paths where those contracts apply.
- Run focused tests for each change. Keep platform, compiler and sanitizer coverage visible; missing runtimes are explicit prerequisites, not implied passes.

## Progress

The workstream is **32/37 (86.5%)** complete after qualifying the generated AC1024 IDBUFFER object-ID count. From 31/36 (86.1%), the closure earns +2.702703 percentage points at the new denominator; the residual split adds -2.327327 pp, for a net +0.375375 pp (displayed +0.4 pp). Four SEC.4 children and SEC.5 remain conditional (five open slices total), with no open slice ready. These measures describe the security queue only; they do not add to codec, consumer or project completion. ODA §20.4.79 defines IDBUFFER's RC class version, BL object-ID count and repeated soft-pointer handles. The generated AC1024 frame includes all 100,001 handles and the common object framing; the parser refuses above its 100,000-ID resource bound, clears published state and accepts a corrected same-object retry under ASan. The reader ceiling is not a DWG format maximum. Target graph closure, producer interoperability, dispatch, and page qualification remain open. [Exact post-commit checkpoint](DWG_DXF_OPEN_SOURCE_PARITY_PLAN.md#post-commit-progress--160e00b67e45) · [IDBUFFER receipt](docs/research/parser-security-ac1024-idbuffer-object-id-count-2026-12-04.md) · [GEODATA point-count receipt](docs/research/parser-security-ac1024-geodata-point-count-2026-12-04.md).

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
