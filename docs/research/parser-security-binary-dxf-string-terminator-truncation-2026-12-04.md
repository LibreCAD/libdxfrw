# Binary DXF group 1 string-terminator truncation receipt

**Result:** a generated Binary DXF group 1 text record with the required NUL terminator is accepted and published as `NAME`. Removing only the terminator makes `dxfReaderBinary::readString` refuse the record. The reader clears the current record state and does not call the record observer. Restoring the complete vector succeeds on the same reader and observer.

The runtime-generated vector contains the 22-byte Binary DXF signature, a two-byte little-endian group code 1, the four text bytes `NAME`, and a trailing NUL. The malformed vector is identical except that its final NUL is absent. The direct record test starts after the signature.

The existing CTest `libdxfrw_security_ascii_dxf_group10_truncated_real` now also runs this separate Binary DXF string case. Its name was retained to preserve the frozen 1,504-test hosted inventory. CMake labels include `string` and `terminator`; no manifest or CTest name changed.

Validation used Apple clang 21.0.0, CMake 4.5.1, AddressSanitizer, `-fsanitize=address -fno-omit-frame-pointer`, and `ASAN_OPTIONS=detect_leaks=0:halt_on_error=1`. The focused CTest passed 1/1 in 0.14 seconds with no sanitizer report. Inventory and workflow-contract checks passed.

This qualifies a low-level record boundary only. It does not establish full-file parsing, entity semantics, independent-producer behavior, or native CAD compatibility. No production parser source changed. The source baseline, blob IDs, commands and limitations are recorded in the [JSON receipt](parser-security-binary-dxf-string-terminator-truncation-2026-12-04.json).
