# AC1024 POLYLINE MESH M/N field-boundary security control

**Slice:** `SEC.4.ac1024-polyline-mesh-dimension-count-truncation-corpus`

**Status:** complete for the generated entity-parser boundary control

**Authority:** ODA Open Design Specification v5.4.1, §20.4.34, pp. 134–135

**Receipt:** [`parser-security-ac1024-polyline-mesh-dimension-truncation-2026-12-05.json`](parser-security-ac1024-polyline-mesh-dimension-truncation-2026-12-05.json)

The AC1024 `POLYLINE (MESH)` body uses the same ODA-defined M vertex count (BS, group 71) and N vertex count (BS, group 72), followed by M/N density fields. `DRW_Polyline::parseDwg` computes the object-data window from total frame-body bits minus the handle-stream bit count and bounds each BS read to that window.

The generated positive control uses `dwgWriter24` and `DwgObjectFrame::readAt` to obtain a validated AC1024 body/handle-stream pair. Its 2×3 mesh has densities 4/5, curve type 1 and six vertex references. For each M/N field, the test passes a shortened handle-stream bit count so the parser sees an object-data end one bit into that BS field. Each parse refuses, clears the previously populated mesh state, and the same parser accepts the complete generated frame body again using the original handle-stream size. The test exercises the extracted entity-parser boundary; it does not rewrite a full frame and recalculate its CRC.

## Verification

- Regular Apple clang / Release CTest pair for AC1021 and AC1024 dimension boundaries: passed 2/2.
- Focused AddressSanitizer / Debug CTest pair: passed 2/2.
- Clean hosted-profile frozen inventory: 1,509 names, exactly one new AC1024 CTest and no removals. Inventory, manifest and workflow checks passed.
- No production parser source changed. Exact hashes and commands are recorded in the JSON receipt.

## Limits

This is generated, direct entity-parser evidence. It is not an independent producer witness, a full-file DWG qualification, or a complete raw-frame/CRC mutation test. It covers only AC1024 M/N field-boundary handling and makes no numeric dimension maximum claim.
