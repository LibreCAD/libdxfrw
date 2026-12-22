# P5.4 AC1024 entity count reset and retry assertion controls

The prior AC1024 count-frame and BitLong-patch traceability maps establish generated frame, count-field and neighboring-bit sensitivity, but their mutations stop before representative rejection/reset and retry assertions. Eight independent fixture-only scratch controls extend that evidence for IMAGE clip vertices, LEADER points, LWPOLYLINE vertex IDs and MESH vertices. Each scratch driver retained its original valid frame, oversized count, independent count scanner and same-width/neighboring-bit checks, and was compiled at `-O0 -std=c++17` with warnings as errors against an isolated normal core.

For each reset control, the over-limit parse was first observed to return false with a bad input buffer; the scratch test then set the probe's handle to a nonzero value before the retained cleared-state assertion. All four rejected the stale handle with exit 8. For each retry control, the corrected same-instance parse was first observed to succeed; the scratch test then cleared its expected clip points, leader vertices, polyline vertices or mesh vertices before the retained retry assertion. IMAGE and LEADER rejected the missing data with exit 9; LWPOLYLINE and MESH rejected it with exit 10.

| Retained generated profile | Positive / over-limit count | Reset mutant log SHA-256 | Retry mutant log SHA-256 |
|---|---|---|---|
| IMAGE clip vertices | 100,000 / 100,001 | `289ca17f9eb73385fa4c69a8f86d558e2f4a652e92ad0291801c94d012294eea` | `ae73f6503dd628e44c7778e7a53c951844e8e6a43bbf526fce9cb6ef07f3ce51` |
| LEADER points | 5,000 / 5,001 | `324bbd829e95d03c5245c54db41bfa4372b11a57fb4bd3bc22924ad3de9a9dda` | `b1cf85f55f203e86bffde337dd58a43d3565ef72a25f15690520414af04fe07d` |
| LWPOLYLINE vertex IDs | 1,000,000 / 1,000,001 | `ff0e92e0a7a5b7d138bbd0854f2b3e954a7894ff70cbe0d8dd8550599abb7bfe` | `6e1a49806520047c0e1421d1da45f5516a0ee48ae8d77065b5b33e107b7b9aed` |
| MESH vertices | 100,000 / 100,001 | `0577ab774fbe9bc93f828c71782c38a8c1a4c963470cbda0bde7d2715b080d95` | `31907fff5df1d3154467fa25e4c43947a0df30a8a18646ff16965ecad063eebc` |

Restoring all four scratch drivers byte-for-byte, rebuilding and rerunning passed every profile with baseline-identical output. The combined mutation diff hashes to `ae18af8d70273945129766f7d24f31a58978c0ca9499d992c7712a9ffada1745`. These post-parse object-state injections establish sensitivity of representative retained assertions; they do **not** mutate or qualify production count guards, independently exercise all reset or retry fields, or provide an external producer witness. No production parser, reader or writer changed. Scratch artifacts may disappear. See `p5-ac1024-count-frame-dedup-traceability.md`, `p5-ac1024-count-bitlong-patch-fixture-traceability.md` and `p5-unsigned-count-bitlong-patch-fixture-traceability.md` for the prior helper maps.

All four registered targets rebuilt successfully; their CTests passed 4/4 in Release and 4/4 in ASan after these scratch controls.
