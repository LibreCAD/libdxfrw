# AC1027 Binary DXF signature-terminator security receipt

**Result:** the complete locally generated AC1027 Binary DXF passes `dxfRW::readBuffer` and publishes authority. Truncating it to the first 21 bytes removes the final NUL from the 22-byte Binary DXF signature; the reader refuses the prefix without publishing authority. The complete bytes then pass on the same reader and sink.

The control runs through the public in-memory read facade. The existing `libdxfrw_whole_source_capture` CTest already provides the AC1027 Binary DXF generator and same-reader retry. This slice adds a header-boundary prefix alongside its existing body-tail truncation control, so the CTest name and 1,505-test inventory stay unchanged.

Validation used Apple clang 21.0.0, CMake 4.5.1, Debug and AddressSanitizer. The focused CTest passed 1/1 in 1.26 seconds with no sanitizer report. Inventory and qualification-workflow checks passed.

The malformed input contains only the 21-byte prefix, not the rest of the otherwise valid file. The test does not establish file-backed import behavior or independent CAD producer interoperability. No production parser source changed. Exact source blobs and commands are in the [JSON receipt](parser-security-ac1027-binary-dxf-signature-terminator-2026-12-04.json).
