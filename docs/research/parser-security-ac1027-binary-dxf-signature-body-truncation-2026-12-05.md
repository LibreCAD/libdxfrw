# AC1027 Binary DXF signature truncation with body present security receipt

**Result:** the generated complete AC1027 Binary DXF passes `dxfRW::readBuffer` and publishes whole-source authority. Removing only the signature's final NUL while retaining every original body byte leaves the file body present. Its first body byte is also NUL, so the shortened input still matches the 22-byte signature check; parsing starts one byte into the first group code, fails closed, and publishes no authority. Restoring the complete bytes succeeds on the same reader and sink.

This extends the existing `libdxfrw_whole_source_capture` test with the body-present form of the signature terminator truncation. It covers the sentinel-selection, offset and whole-source publication path; the existing test name and 1,505-test inventory remain unchanged.

Validation used AppleClang 21.0.0.21000334, CMake 4.5.1, Debug and AddressSanitizer. The focused CTest passed 1/1 in 1.22 seconds with no sanitizer report. The clean-snapshot inventory check passed with 1,505 tests, and the qualification workflow contract passed.

The AC1027 document and bytes are generated locally; this is not independent CAD producer evidence. The test exercises `dxfRW::readBuffer`, not file-backed import, and covers only this signature-boundary mutation. No production parser source changed. Exact source blobs and commands are in the [JSON receipt](parser-security-ac1027-binary-dxf-signature-body-truncation-2026-12-05.json).
