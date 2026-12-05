# AC1024 inline TABLE column-count security receipt

**Result:** the generated AC1024 inline TABLECONTENT control with one column parses completely. Its paired frame declares 1001 columns while preserving every following body bit, the detached string stream and the handle stream; only the BL column count changes. The parser preserves the validated TABLE entity prefix, leaves the inline-content cursor at its boundary and marks semantic content incomplete when the count exceeds the local 1000-column cap. The same parser instance accepts the corrected one-column frame.

ODA v5.4.1 §20.4.97 (printed page 238) specifies a BL group-90 number-of-columns field, followed by repeated column records. The parser owner is `parseTableContent` in `src/drw_entities.cpp`; it checks the count against `kMaxTableColumns` before reserving the column vector. ODA defines the field layout but not 1000 as a format maximum.

The focused `libdxfrw_ac1024_table_content_spec_vectors` CTest passed 1/1 in a clean Debug build (AppleClang 21, CMake 4.5.1), without a sanitizer. No CTest registration or production parser source changed. The test uses its local generated AC1024 TABLE frame and calls the TABLE parser directly; it is not an independent CAD producer or full-file import witness. See the [JSON receipt](parser-security-ac1024-table-inline-column-count-2026-12-05.json) for hashes, commands and limits.
