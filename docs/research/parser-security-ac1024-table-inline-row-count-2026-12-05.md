# AC1024 inline TABLE row-count security receipt

**Result:** the generated AC1024 inline TABLECONTENT control with one row parses completely. A paired frame declares 10001 rows while preserving all following body bits, the detached string stream and the handle stream; only the BL row count changes. The parser preserves the validated TABLE entity prefix, leaves the inline-content cursor at its boundary and marks semantic content incomplete at its local 10000-row cap. The same parser instance accepts the corrected one-row frame.

ODA v5.4.1 §20.4.97 (printed page 238) specifies a BL group-91 number-of-rows field, followed by repeated row records. The parser owner is `parseTableContent` in `src/drw_entities.cpp`; it checks the count against `kMaxTableRows` and the aggregate cell budget before reserving rows. ODA defines the field layout but not 10000 as a format maximum.

The focused `libdxfrw_ac1024_table_content_spec_vectors` CTest passed 1/1 in a clean Debug build (AppleClang 21, CMake 4.5.1), without a sanitizer. No CTest registration or production parser source changed. The test uses its local generated AC1024 TABLE frame and calls the TABLE parser directly; it is not an independent CAD producer or full-file import witness. See the [JSON receipt](parser-security-ac1024-table-inline-row-count-2026-12-05.json) for hashes, commands and limits.
