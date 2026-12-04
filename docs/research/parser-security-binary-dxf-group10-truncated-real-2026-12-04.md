# Binary DXF group 10 truncation receipt

**Result:** a generated Binary DXF record with group code 10 and the complete eight-byte real value `100.0` is accepted and observed. Removing exactly one byte leaves a seven-byte payload; `dxfReaderBinary::readDouble` refuses it, `readRec` invalidates the current record, and the observer receives no malformed record. The corrected value is accepted by the same reader and observer.

The same existing security CTest retains the ASCII `1e+2` positive value, one-byte `1e+` mutation, and corrected same-reader retry. The test and CTest labels now cover both ASCII and Binary DXF without adding a test name to the hosted inventory.

This is a low-level record boundary beginning after the 22-byte Binary DXF signature. It does not establish complete-file `dxfRW` parsing, entity semantics, independent producer behavior, or support for other group codes and value widths.

The focused CTest passed 1/1 under AddressSanitizer in 0.13 seconds. The frozen hosted inventory remains 1,504 CTests, and the inventory and workflow-contract checks passed. [JSON receipt](parser-security-binary-dxf-group10-truncated-real-2026-12-04.json) records source hashes, commands, controls, and limitations.
