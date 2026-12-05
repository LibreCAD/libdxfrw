# Binary DXF group 310 payload-truncation security receipt

**Result:** a generated Binary DXF group 310 record with declared length 3 and payload `A1 00 7F` parses as `A1007F`. Removing the final payload byte while keeping the declared length at 3 makes `readRec()` refuse the record, clear its current value and view, and publish no observer callback. Restoring the complete record succeeds on the same reader and observer.

The direct `dxfReaderBinary::readRec()` control exercises `dxfReaderBinary::readBinary()`'s one-byte chunk-length and short-read path. The embedded NUL in the valid payload confirms that this boundary uses the declared byte count rather than string termination. Coverage was added to the existing generated truncation CTest; its name and 1,505-test inventory remain unchanged.

Validation used AppleClang 21.0.0.21000334, CMake 4.5.1, Debug and AddressSanitizer. The focused CTest passed 1/1 in 0.14 seconds with no sanitizer report. The clean-snapshot inventory check passed with 1,505 tests, and the qualification workflow contract passed.

This slice covers only one generated group 310 record through the direct record reader. It does not qualify groups 311–319 or 1004, whole-file import, an independent CAD producer, or other DXF/DWG truncation owners. No production parser source changed. Exact source blobs and commands are in the [JSON receipt](parser-security-binary-dxf-group310-payload-truncation-2026-12-05.json).
