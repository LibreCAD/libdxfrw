# Binary DXF XDATA integer truncation CLI preservation

This slice qualifies incomplete binary integer payloads for XDATA groups 1070 and 1071. The generated AC1027 Binary DXF registers `SECURITY_APP` and layer 0, places a valid POINT before a LINE, and stores distinct values in both integer groups.

The corpus truncates group 1070 after zero or one payload bytes and group 1071 after zero through three bytes, producing six malformed files. File-backed `dxfRW::read` refuses each input after the POINT callback and withholds the LINE callback. The same reader accepts the complete corrected file after each refusal. The actual `dwg2dxf` CLI refuses all six during import and preserves each destination sentinel. The complete control converts and output contains the LINE, both XDATA group codes and both values.

Regular and ASan/UBSan focused CTest runs passed 2/2. The clean-clone test inventory increased from 1,524 to 1,525 names, adding only `libdxfrw_security_binary_dxf_xdata_integer_cli_output`; `check-inventory`, `check-manifest` and workflow validation passed. The [JSON receipt](parser-security-binary-dxf-xdata-integer-truncation-cli-output-preservation-2026-12-05.json) records source lines, hashes, and the inventory digest.

These are locally generated controls. Earlier POINT callbacks are not rolled back; this does not claim independent producer interoperability, other integer XDATA codes or platform qualification. No production source changed.
