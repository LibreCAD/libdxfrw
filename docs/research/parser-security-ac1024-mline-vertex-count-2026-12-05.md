# AC1024 MLINE vertex-count security control

**Slice:** `SEC.4.ac1024-mline-vertex-count-corpus`

**Status:** complete for the generated entity-parser control

**Authority:** ODA Open Design Specification v5.4.1, §20.4.50, p. 161

**Receipt:** [`parser-security-ac1024-mline-vertex-count-2026-12-05.json`](parser-security-ac1024-mline-vertex-count-2026-12-05.json)

The existing `DRW_MLine::parseDwgForReader` guard reads the AC1024 `Numverts` BS field, rejects values above the local 5,000-vertex resource ceiling, checks minimum remaining body bits before allocation, and resets state on refusal. The ceiling is not a DWG format maximum.

The focused generated control parses a valid 3-vertex MLINE, mutates only the count to 5,001 while retaining the existing body and handle payload, then appends 4,998 well-formed vertices. It checks the 18-bit count encoding and enough vertex bits for all 5,001 claims, ruling out accidental rejection from a short body. The over-limit parse invalidates the input and clears staged entity state. The same parser instance then accepts the corrected 3-vertex body.

## Verification

- Regular focused CTest: `libdxfrw_security_ac1024_mline_vertex_count`, passed 1/1.
- Focused AddressSanitizer CTest: same test, passed 1/1.
- Both builds targeted `libdxfrw_dwg_object_vectors_tests`; exact commands and environment are in the JSON receipt.
- Frozen hosted-profile CTest inventory: both newly registered security vectors are present, 1,507 total names (1,505 before); inventory and workflow validation passed. This validates registration, not execution of the full inventory.

## Limits

This is a generated entity-parser test. It does not establish independent producer interoperability, full-file import, object dispatch, callback publication, or output-file behavior. Other count and length owners remain open. No production parser source changed.
