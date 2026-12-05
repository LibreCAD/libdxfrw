# Binary DXF XDATA scalar-double truncation CLI preservation

This slice qualifies incomplete binary double payloads for XDATA groups 1040, 1041 and 1042. The generated AC1027 Binary DXF registers `SECURITY_APP` and layer 0, then places a valid POINT before a LINE with three distinct scalar values.

The corpus cuts each eight-byte double payload at prefixes zero through seven, producing 24 malformed files. File-backed `dxfRW::read` refuses each input after the POINT callback and withholds the LINE callback. The same reader accepts the complete corrected file after each refusal. The actual `dwg2dxf` CLI refuses every malformed input during import and preserves each destination sentinel. The complete control converts and output contains the LINE, all three XDATA codes, and all three values.

Regular and ASan/UBSan focused CTest runs passed 2/2. The clean-clone CTest inventory increased from 1,523 to 1,524 names, adding only `libdxfrw_security_binary_dxf_xdata_scalar_double_cli_output`; `check-inventory`, `check-manifest` and workflow validation passed. Source lines, hashes and inventory digest are recorded in the [JSON receipt](parser-security-binary-dxf-xdata-scalar-double-family-truncation-cli-output-preservation-2026-12-05.json).

These are locally generated controls. Earlier POINT callbacks are not rolled back; the slice does not claim independent producer interoperability, other XDATA numeric codes or platform qualification. No production source changed.
