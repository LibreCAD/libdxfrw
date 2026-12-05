# Binary DXF XDATA vector-family truncation CLI preservation

This slice qualifies incomplete binary double payloads for the four XDATA 3D point roles. The generated AC1027 file registers `SECURITY_APP` and layer 0, places a valid POINT before a LINE, and stores complete XDATA vectors in groups 1010–1013 with their Y/Z components in 1020–1023 and 1030–1033.

The generated corpus truncates every one of the 12 component values at payload prefixes zero through seven bytes, producing 96 malformed files. File-backed `dxfRW::read` refuses each file after the prior POINT callback and withholds the LINE callback. The same reader accepts the complete corrected file after every refusal. The actual `dwg2dxf` CLI refuses all 96 inputs during import and preserves each destination sentinel. The complete control converts and output contains the LINE, all four vector group codes, and the 12 distinct coordinate values.

Regular and ASan/UBSan focused CTest runs passed 2/2. A clean clone registered 1,523 tests, adding only `libdxfrw_security_binary_dxf_xdata_vector_family_cli_output` over the 1,522-test baseline; `check-inventory`, `check-manifest` and workflow validation passed. Source lines, hashes and inventory digest are recorded in the [JSON receipt](parser-security-binary-dxf-xdata-vector-family-truncation-cli-output-preservation-2026-12-05.json).

These are locally generated controls. Earlier POINT callbacks are not rolled back, and the slice does not claim independent producer interoperability, other numeric XDATA codes or platform qualification. No production source changed.
