# Binary DXF group 310 length-byte truncation security receipt

**Result:** a generated Binary DXF group 310 record with length 3 and payload `A1 00 7F` parses as `A1007F`. Truncating immediately after the two-byte group code leaves the one-byte chunk length absent; `readRec()` refuses the record, clears its current value and view, and publishes no observer callback. Restoring the complete record succeeds on the same reader and observer.

This direct `dxfReaderBinary::readRec()` control reaches the first `readInputBytes()` call in `dxfReaderBinary::readBinary()`, which reads the chunk-length byte before the payload path. It distinguishes an absent framing-length byte from the separately qualified short-payload case. Coverage was added to the existing generated truncation CTest; its name and 1,505-test inventory remain unchanged.

Validation used AppleClang 21.0.0.21000334, CMake 4.5.1, Debug and AddressSanitizer. The focused CTest passed 1/1 in 0.12 seconds with no sanitizer report. The clean-snapshot inventory check passed with 1,505 tests, and the qualification workflow contract passed.

This slice covers only a group 310 record truncated before its length byte through the direct record reader. It does not qualify the whole-file import path, an independent CAD producer, other Binary DXF chunk groups, or other DXF/DWG truncation owners. No production parser source changed. Exact source blobs and commands are in the [JSON receipt](parser-security-binary-dxf-group310-length-byte-truncation-2026-12-05.json).
