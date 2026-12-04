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

## Remaining execution queue

| Slice | State | Next action and acceptance |
|---|---|---|
| `SEC.2.long-campaign-asan-ubsan` | Ready | Build `libdxfrw_long_fuzz_tests` with AddressSanitizer and UndefinedBehaviorSanitizer and run `libdxfrw_long_fuzz`. Record exact source hashes, compiler flags, input counts, timeout, CTest result and sanitizer output. |
| `SEC.3.coverage-guided-drivers` | Conditional | Add in-memory DXF ASCII/Binary and version-dispatched DWG fuzz entry points after a supported runtime is available. Enforce an input-size cap; seed from approved local/generated files; run a bounded smoke campaign and preserve minimized regressions. |
| `SEC.4.hostile-record-corpus` | Conditional | Add source-verified mutations for decompression/page arithmetic, count/length ceilings, truncation, nested references and graph cycles. Each vector must reach its intended guard, avoid unbounded work, preserve destinations, and allow a corrected retry where the reader is reusable. |
| `SEC.5.security-release-gate` | Conditional | Register reproducible sanitizer and fuzz jobs for supported toolchains; bind corpus, build, source and test manifests to the release candidate. Review time and memory budgets and confirm all failures remain diagnostic and fail closed. |

## Acceptance rules

- Prefer public in-memory entry points for fuzzing. Use a fresh reader and callback sink per input unless the test specifically targets retry and state reset.
- Bound input size, decoded output, object counts, nesting, total work and runtime. Check arithmetic before allocation and before pointer or offset calculations.
- Keep generated and proprietary inputs separate. Commit only locally generated fixtures or fixtures with approved repository provenance.
- Record the exact malformed condition and prove the case reaches it. A no-crash run does not establish complete parser security.
- Preserve valid controls, destination sentinels, ordinary callbacks and corrected same-instance retry for paths where those contracts apply.
- Run focused tests for each change. Keep platform, compiler and sanitizer coverage visible; missing runtimes are explicit prerequisites, not implied passes.

## Progress

This newly established workstream starts at **1/5 (20.0%)** after the inventory slice. Four outcomes remain open: one ready campaign and three conditional follow-ups. These measures describe the security queue only; they do not add to codec, consumer or project completion.
