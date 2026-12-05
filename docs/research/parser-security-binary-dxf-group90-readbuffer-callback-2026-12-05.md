# Binary DXF group 90 whole-file callback boundary

**Slice:** `SEC.4.binary-dxf-group90-readbuffer-callback-corpus`

This generated AC1027 Binary DXF control reads a complete POINT followed by an LWPOLYLINE whose group 90 count is one. It then truncates the four-byte Int32 count at zero, one, two and three payload bytes and calls the public whole-file `dxfRW::readBuffer` API.

Every malformed read returns false. The preceding complete POINT callback is delivered; the malformed LWPOLYLINE callback is withheld. After all four failures, the same reader and callback sink accept the complete file and deliver both callbacks.

## Verification

The existing `libdxfrw_whole_source_capture` CTest passed in the regular build and under AddressSanitizer. The test name was already in the frozen qualification inventory, so this change did not add a CTest inventory entry. No production parser source changed. Exact commands and source identity are recorded in the [JSON receipt](parser-security-binary-dxf-group90-readbuffer-callback-2026-12-05.json).

## Limits

A prior valid entity callback remains visible after a later parse error. This does not establish callback rollback, file-backed conversion behavior or destination-file preservation. Those remain active parent work. The generated profile is not an independent producer witness.
