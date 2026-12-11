# P5.4 LINE and CIRCLE encoder allocation-control traceability

## Scope and retained profiles

The source comparison baseline is `28bb02966`. The 122-line allocation/retry/alias sequences in `testLineDwgEncodeAllocationRollback` and `testCircleDwgEncodeAllocationRollback` were byte-identical after substituting only their probe types, expected DWG type codes and labels. They now call `checkLineCircleDwgEncodeAllocationRollback` with the original codec, fixture and version. Replacing the helper calls with the respective original sequences and removing the helper reconstructs both source fragments byte-for-byte. The split manifest verifier preserves 449 other function bodies.

| Retained test and source fragment | Version profiles | Original and retained fixture distinction | Expected DWG type |
|---|---|---|---:|
| `testLineDwgEncodeAllocationRollback`, `dwg_object_vectors_part_14.inc` | AC1021 and AC1024 | Version-specific `0xAD10`/`0xAD20` handles, start/end points, common owner/reactor/dictionary, extrusion and thickness | 19 |
| `testCircleDwgEncodeAllocationRollback`, `dwg_object_vectors_part_15.inc` | AC1021 and AC1024 | Version-specific `0xAE10`/`0xAE20` handles, 3D center and radius, common owner/reactor/dictionary, extrusion and thickness | 18 |

Each profile retains its codec creation and fixture setup before the helper call. The helper performs the same seeded clean encoding and failure countdown loop (up to 512 offsets). It retains both original assertion sites per version: the first requires a valid clean encode, at least one injected failure, an eventual failure-free offset, and exact rollback/retry checks for body/string/handle bytes, bit counts, handle occurrence count and object type. That assertion is still evaluated **before** the all-stream alias control. The second retains clean alias encoding, injected-failure non-publication and empty state/type checks, and exact alias retry bytes, bits, handle occurrence count and type. Labels, diagnostic output, loop order and cleanup remain unchanged.

The nearby `checkEntityDwgEncodeAllocationRollback` helper is intentionally not used here: it performs the alias control before the first assertion, while these two original controls asserted before entering the alias control. This consolidation preserves the original ordering instead of changing all other helper callers or the LINE/CIRCLE controls.

## Validation and mutation

The isolated pre-change LINE and CIRCLE allocation CTests both passed, and both passed again after the consolidation. In the isolated `/private/tmp/pr106-mline-fixture-dedup` copy, `DRW_Line::encodeDwg` was changed only in its writer body: its `std::bad_alloc` catch swapped the staged body into the caller before returning failure. No `parseDwg` body or DWG reader was modified. The retained LINE rollback assertion failed for both AC1021 and AC1024; the CIRCLE control passed. Restoring the writer byte-for-byte, removing the isolated compiled writer object to force rebuilding, and rerunning both CTests passed. The mutant CTest log SHA-256 is `5159261e947bf71d710d6edeb4a3606ebeb167f7f88e46f61d87406d107dcb26`; the restored log SHA-256 is `95e25d802efc42341dd0fcf996f2cd0165625d6282bde6d5dff4480f52a58957`. These logs are temporary local artifacts and may not persist. This mutation demonstrates the LINE rollback assertion in both versions; it does not independently mutate CIRCLE or prove every alias failure mode.

With unrelated worktree content held constant, the ten-line normalized duplicate-window count across tracked tests changed from 18,654 out of 473,997 normalized lines to 18,583 out of 473,894. These are local comparative figures, not immutable baseline totals.

The registered LINE and CIRCLE CTests passed 2/2 in the worktree's normal and ASan/UBSan builds, run sequentially. The normal cases took 0.13 s and 0.01 s; the ASan/UBSan cases took 0.93 s and 0.05 s respectively.
