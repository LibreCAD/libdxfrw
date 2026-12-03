# ISO named-block reader candidate: commit plan

## Purpose and current boundary

This plan breaks the ready `C3.1` selected-reader candidate into five ordered, reviewable outcomes. The previous acceptance combined frame retention, block membership, EED parsing, mutation controls, memory measurement and broad integration revalidation, so its completion could not move until nearly every task finished. Each child now has its own observable result, acceptance check and commit. The parent remains a private, bounded, non-admitting observation of one local AC1024 drawing.

Cybersecurity work is outside this scope. The integrity and mutation checks below verify DWG framing, CAD data relationships, failure handling and preservation of the ordinary reader result.

The selected source is `/Users/dli/doc/dwg/title_block-iso.dwg`, AC1024, SHA-256 `b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2`; its producer is unknown. The physical-source and graph-source receipts remain the evidence for selecting this input. A source handle may locate the selected fixture record but never grants production authority.

## Wire-layout basis

Use the ODA Open Design Specification v5.4.1 required by `AGENTS.md`:

- §§20.1–20.2, pp. 104–107: R2010+ stores an unsigned MC handle-stream bit count, followed by handle data and byte-padding; object/entity CRC follows the padded frame. The MC value `0x40` is not a signed value. Keep decoded OBJECTS offsets distinct from file offsets, and retain the source object-map ordinal.
- §§20.4.1–20.4.2, pp. 109–110: common entity body fields precede the handle stream. Entity ownership, reactors, extension dictionaries, layer and optional style/material references have distinct roles and presence rules.
- §28, p. 269: EED follows the entity handle. Its bit-short length excludes its own encoding and the application table handle. Application items have byte codes and bounded payloads; 1003 and 1005 values are fixed-width handle references with different meanings.

The specification defines layout. The pinned source and independent physical-source receipt define the selected profile's actual values. Neither one alone proves complete block enumeration or producer provenance.

## Completion rules

The new ledger group is `C3.1.iso-reader-candidate`. Its five children count as **one scoped implementation outcome each** only when that child's acceptance and durable source-bound evidence are complete in the same commit. The group percentage is `closed children / 5`; a plan-only commit or a partial child changes no child percentage. The normal codec/consumer/refactoring totals continue to use their own active slice denominators. This separates detailed work-stage movement from whole-plan credit and prevents partial work from being reported as a completed parent gate.

Every substantive or scope-changing commit must run:

```sh
python3 -B tools/research/report_subplan_progress.py --revision <commit>
```

Record all three plan ratios and percentage-point changes, completion and denominator deltas, readiness movement, closed/reopened IDs, the five-child group percentage, and the rolling-ten source-touching commit/path/time sample. If a commit closes no slice, its completion delta is zero; report any denominator-driven ratio change separately. The speed sample is observed integration cadence, not an effort estimate or ETA.

## Ordered commit sequence

| Child | Deliverable and exit checks | Readiness before work | Group progress after close | Codec total after close |
|---|---|---|---:|---:|
| `.frames` | Explicitly opted-in, owned copies of CRC-accepted LINE, BLOCK_HEADER, BLOCK_CONTROL, APPID, APPID_CONTROL, LAYER and LAYER_CONTROL bodies. Preserve full handle, decoded offset/space, map ordinal, resolved type and available body/handle bit lengths. Preflight per-frame and aggregate limits. Disabled/null-sink paths allocate no candidate store; optional capture failure cannot change ordinary callbacks or read result. Failed read and retry clear the candidate. | Ready now; selected source, graph receipt and ODA layout are available. | 1/5 (20%) | 93/285 (32.6%); +0.3 net pp, +0.4 pp completion credit |
| `.membership-eed` | From the same finalized read, retain the 2,634-byte block body, 117 ordered member slots including nulls, 2,088-byte opaque preview, selected LINE EED, APPID/LAYER provider identity and ordered control slots/roles. Verify the selected LINE is unique within the chosen block and parsed census; explicitly do not infer exhaustive physical block enumeration. Mark typed-only or unverified BLOCK EED and LAYER scalar state. | Conditional on `.frames`; promote to ready after its acceptance closes. | 2/5 (40%) | 94/285 (33.0%); +0.4 net pp, +0.4 pp completion credit |
| `.readonly-walk` | Add private checked, read-only accessors for all retained frames/controls/providers. Reject invalid indices. Independently rewalk each returned body and verify type, full token width/role/target and following boundary. Compare selected LINE owner, XY/Z, thickness, extrusion and modeled common fields, plus EED/APPID/LAYER values, with independent physical walks and same-read typed records. | Conditional on `.frames` and `.membership-eed`; promote when both close. | 3/5 (60%) | 95/285 (33.3%); +0.3 net pp, +0.4 pp completion credit |
| `.fault-controls` | Exercise bounded wire and pinned-source cases for wrong/missing providers or owners, role/width/target mutations, duplicate/missing/reordered members, truncation and over-cap input. Prove each reaches its intended check. Compare true null-sink, attached-disabled and enabled callback behavior; inject candidate allocation/cap failure and confirm callback/result parity, retry and separate-reader behavior. Measure optional bytes/allocations and rereads against a no-sink baseline. Confirm strict ASCII and Binary ISO output still refuses and preserves sentinels. | Conditional on the preceding three children; promote when they close. | 4/5 (80%) | 96/285 (33.7%); +0.4 net pp, +0.4 pp completion credit |
| `.integration` | Rebase to the exact integration parent; bind the clean build, registered candidate controls, strict-refusal checks and current package/source inventories to exact source/test hashes and commands. Refresh actual FreeCAD and consumer manifest counts; run the historical 270-input and 791-input workflows only if current manifests include changed files. Keep the final observation non-admitting and the original reader behavior unchanged. | Conditional on the preceding children and exact parent; promote when those prerequisites are met. | 5/5 (100%) | 97/285 (34.0%); +0.3 net pp, +0.4 pp completion credit |

Before these children close, the plan-only split changes codec from **92/281 (32.7%)** to **92/285 (32.3%)**: **0 completed slices**, **+4 denominator**, and **−0.4 net pp** from counting the four additional outcomes. Consumer remains **8/101 (7.9%)** and refactoring remains **7/38 (18.4%)**, each with zero unit change. Current readiness is codec **4 ready / 189 conditional**, consumer **5 / 88**, and refactoring **0 / 31**. The reader-candidate group starts at **0/5 (0%)**, with one child ready and four conditional.

At the preceding checkpoint `65a30b5f1`, the rolling-ten sample was 0/10 source-touching commits across 5,655 seconds, with +5 codec, 0 consumer and 0 refactoring closures. Recompute that sample after every new commit; do not project a finish date from it.

**Post-commit plan-scope checkpoint — `572ca7df9` (parent `65a30b5f1`):** codec remains at **92 completed slices** while its denominator moves **281 → 285**, so the displayed ratio changes **92/281 (32.7%) → 92/285 (32.3%)** (**0 slice delta, +4 active slices, −0.4 net pp, +0.0 pp completion credit**). No slice closed or reopened. Codec readiness is **4 ready / 189 conditional**. Consumer remains **8/101 (7.9%)**, with 5 ready / 88 conditional, and refactoring remains **7/38 (18.4%)**, with 0 ready / 31 conditional; both have zero completion and denominator change. The new reader-candidate group is **0/5 (0.0%)**. The rolling-ten first-parent window is `0753a8dfa` through `572ca7df9`: **0/10 source-touching commits**, **0 distinct source paths**, **4,576 seconds**, and window closures codec **+4**, consumer **0**, refactoring **0**. This was a planning/scope commit; no implementation or support claim changed.


## Gates that remain separate

Closing these five children establishes only the selected private reader observation. It does not close `same-read-witness.remaining`, adapter/import generation currentness, stale/foreign-session rejection, extension-descendant identity, complete physical block enumeration, XDATA 0x54B target qualification, staged BLOCKS inspection, writer identity, strict output, independent readback, native CAD behavior or another producer/version. Existing model-space/no-EED/no-extension profiles must retain their own controls. The original C3.1 parent and all downstream gates remain open until their own acceptance is met.

**Post-commit implementation checkpoint — `489d98ed0` (parent `ef1237294`):** the source commit adds a private, explicitly requested AC1024 frame-capture path with CRC-accepted owned frame bodies and 64 KiB per-frame / 256 KiB aggregate preflight caps. The clean candidate configured and built with `cmake -S . -B /private/tmp/libdxfrw-iso-reader-build -DCMAKE_POLICY_VERSION_MINIMUM=3.5` and `cmake --build /private/tmp/libdxfrw-iso-reader-build -j2`. The focused test suite was not run; the new child acceptance is incomplete, so no slice closes. Codec remains **92/285 (32.3%)**, consumer **8/101 (7.9%)**, and refactoring **7/38 (18.4%)** (**0 slices / 0.0 pp and no denominator change in each plan**). The candidate group remains **0/5 (0.0%)**; readiness is codec **4 ready / 189 conditional**, consumer **5 / 88**, refactoring **0 / 31**. The rolling-ten first-parent window is `fa22f1dc6` through `489d98ed0`: **1/10 source-touching commits**, **2 distinct source paths**, **3,573 seconds**, with window closures codec **+3**, consumer **0**, refactoring **0**. The frame capture is a partial implementation only; source-bound retention, callback/failure controls, independent walk and exact-parent acceptance remain open.
