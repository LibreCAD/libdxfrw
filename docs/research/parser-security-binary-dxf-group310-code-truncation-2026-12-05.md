# Binary DXF group 310 code-field truncation security receipt

**Result:** a generated Binary DXF group 310 record with little-endian code bytes `36 01`, length 3 and payload `A1 00 7F` parses as code 310 and `A1007F`. Truncating after the first group-code byte leaves the required second byte absent; `readRec()` refuses the record, clears its current value and view, and publishes no observer callback. Restoring the complete record succeeds on the same reader and observer.

This direct `dxfReaderBinary::readRec()` control reaches `dxfReaderBinary::readCode()`'s two-byte group-code read, before the length and payload readers. It separates incomplete group-code framing from the already qualified group 310 length-byte and payload boundaries. Coverage was added to the existing generated truncation CTest; its name and 1,505-test inventory remain unchanged.

Validation used AppleClang 21.0.0.21000334, CMake 4.5.1, Debug and AddressSanitizer. The focused CTest passed 1/1 in 0.08 seconds with no sanitizer report. The clean-snapshot inventory check passed with 1,505 tests, and the qualification workflow contract passed.

This slice covers one generated group 310 record through the direct two-byte group-code reader. It does not qualify R12's separate group-code encoding, whole-file import, an independent CAD producer, or other DXF/DWG truncation owners. No production parser source changed. Exact source blobs and commands are in the [JSON receipt](parser-security-binary-dxf-group310-code-truncation-2026-12-05.json).
