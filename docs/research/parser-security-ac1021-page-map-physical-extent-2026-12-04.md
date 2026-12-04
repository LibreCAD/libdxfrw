# AC1021 page-map physical-envelope security receipt

**Result:** the generated R2007 page-map record whose page ends exactly at file size is accepted. Changing only its Int64 `SIZE` from `0x80` to `0x81` makes the cumulative end one byte exceed file size; `parseSectionPageMap` refuses with `PageMapFailure::PageRange` before publishing the candidate map. The prior map remains intact, and the corrected record parses again.

ODA v5.4.1 §5.2 defines the decoded page map as `Int64 SIZE` / `Int64 ID` pairs and describes cumulative offsets. The R2007 file prefix places the first mapped page at `0x480`; §5.4 specifies `0x20` page-start alignment. The test uses a `0x500` file boundary, so the accepted interval is `[0x480, 0x500)` and the one-byte mutation ends at `0x501`.

The CTest calls the AC1021 `parseSectionPageMap` owner directly with one generated decoded record. It proves the exact field mutation and output-map preservation. It does not exercise system-page decoding, full-file framing or independent producer behavior.

Validation used Apple clang 21.0.0, CMake 4.5.1, Debug and AddressSanitizer (`-fsanitize=address -fno-omit-frame-pointer`). The focused CTest passed 1/1 with no sanitizer report. The frozen CTest inventory check passed with 1,505 tests, and the qualification-workflow contract check passed.

No production parser source changed. The exact source blobs, PDF hash, commands and scope limits are in the [JSON receipt](parser-security-ac1021-page-map-physical-extent-2026-12-04.json).
