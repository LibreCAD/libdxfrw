# Binary DXF group 90 file-backed callback control

**Slice:** `SEC.4.binary-dxf-group90-file-reader-callback-corpus`

The existing whole-source test generates an AC1027 Binary DXF containing a complete POINT followed by an LWPOLYLINE whose group 90 vertex count is one. For both public in-memory `dxfRW::readBuffer` and file-backed `dxfRW::read`, it tests truncations after zero, one, two and three of the four count bytes. Each malformed file is rejected; the preceding POINT callback is visible, while the malformed LWPOLYLINE callback is withheld. After all four failures, corrected complete input succeeds on the same reader and sink.

## Verification

The existing `libdxfrw_whole_source_capture` CTest passed in the regular build and under AddressSanitizer. Its CTest name is already in the frozen 1,507-test inventory. No production parser source changed. Exact source identity and commands are in the [JSON receipt](parser-security-binary-dxf-group90-file-reader-callback-2026-12-05.json).

## Limits

Callbacks from earlier valid entities are not rolled back. This control does not test a converter or destination-file preservation. Those remain open parent work; the generated profile is not an independent CAD producer witness.
