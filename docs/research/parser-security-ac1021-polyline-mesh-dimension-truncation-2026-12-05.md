# AC1021 POLYLINE MESH M/N field-boundary security control

**Slice:** `SEC.4.ac1021-polyline-mesh-dimension-count-truncation-corpus`

**Status:** complete for the generated entity-parser boundary control

**Authority:** ODA Open Design Specification v5.4.1, §20.4.34, pp. 134–135

**Receipt:** [`parser-security-ac1021-polyline-mesh-dimension-truncation-2026-12-05.json`](parser-security-ac1021-polyline-mesh-dimension-truncation-2026-12-05.json)

The AC1021 `POLYLINE (MESH)` body places M vertex count (BS, group 71) and N vertex count (BS, group 72) after Flags and Curve type, followed by M/N density fields. The reader already uses body-bounded BS helpers and resets parser state on failure.

The generated positive control is a 2×3 mesh with densities 4/5 and six vertex references. The test then adjusts only the object-size RL boundary so it ends one bit into M, then N. Each malformed parse refuses before reading an incomplete two-bit BS selector, invalidates the input, clears the populated entity state, and accepts the complete control again on the same parser instance. The RL is unaligned after the AC1021 type code, so the test uses bitwise encoding for the boundary patch.

## Verification

- Regular Apple clang / Release CTest pair: passed 2/2; the new dimension-boundary test and existing MESH owned-object-count test both passed.
- Focused AddressSanitizer / Debug CTest pair: passed 2/2.
- The clean hosted-profile frozen inventory increased from 1,507 to 1,508 names with exactly this CTest added and no removals. Inventory, manifest and workflow checks passed.
- No production parser source changed. Exact hashes, commands, and inventory evidence are recorded in the JSON receipt.

## Limits

This is a generated entity-parser control, not independent producer or full-file qualification. It covers AC1021 M/N field-boundary handling only; it does not claim a numerical maximum for mesh dimensions or qualify other versions, callbacks, graph closure, or output publication.
