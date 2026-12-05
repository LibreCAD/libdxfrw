# AC1018 system-page physical extent control

This receipt qualifies one input-boundary control in `dwgReader18::parseSysPage` for the AC1018/R2004 system-page format. ODA v5.4.1 §4.3 (printed pages 27–28) defines a 20-byte header and says `CompDataSize` bytes follow it as the compressed section payload. The checked extent is therefore the bytes physically available after the header, not a new format-size limit.

The test generates a compressed page-map system page with the documented header fields, compression type 2 and a valid two-stage checksum. The complete page decodes to the expected nine bytes. The refusal control leaves every page byte unchanged and limits the input view to one byte less than the complete encoded page. The parser returns `PageRange` before reading the payload, checksum validation or decompression, and a caller-provided `0x5a` output buffer remains unchanged. The same reader then receives the complete input span and decodes the expected bytes.

## Evidence and checks

- Parser owner and range guard: `src/intern/dwgreader18.cpp:177-180`.
- Test probe and case: `tests/dwg_reader_matrix_tests.cpp:3758-3784` and `:11057-11107`.
- CTest: `libdxfrw_security_r2004_system_page_physical_extent`.
- The focused CTest passed in the regular Apple clang build and under AddressSanitizer/UBSan.
- The clean hosted CTest inventory changed from 1,509 to 1,510 names: exactly this test was added, with no removals. `freeze-inventory`, `check-inventory`, `check-manifest` and workflow validation passed.

## Limits

This is a locally generated direct-parser control, not an independent CAD-producer witness. The test-local encoder uses the library checksum function, so the control does not independently qualify the checksum algorithm. It covers the AC1018 system-page compressed-payload input bound only; it does not cover full-file framing, page maps, data pages, checksum-failure behavior, other R2004+ versions or AC1021 page geometry. No production parser behavior changed.
