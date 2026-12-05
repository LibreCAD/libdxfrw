# Binary DXF XDATA group 1002 output preservation

This slice qualifies the output preflight for unbalanced group 1002 XDATA controls. The generated AC1027 Binary DXF registers `SECURITY_APP` and layer 0, then includes a valid POINT and a LINE with balanced group 1002 braces around a nested group 1000 value. The malformed control removes only the closing group 1002 record.

The file-backed `dxfRW` reader accepts the unclosed structure and publishes both entity callbacks. During `dwg2dxf` conversion, the XDATA output preflight rejects it with `xdata-group-structure` before replacing the destination; the sentinel remains byte-for-byte unchanged. The balanced corrected file converts successfully, and output contains both the LINE and nested XDATA value. After accepting the unclosed file, the same reader accepts the balanced corrected file.

Regular and ASan/UBSan focused CTest runs passed 2/2. In a clean clone, the registered CTest inventory increased from 1,521 to 1,522 names, adding only `libdxfrw_security_binary_dxf_xdata_brace_output_destination`; `check-inventory`, `check-manifest` and workflow validation passed. Test and manifest hashes, source lines, and exact inventory digest are recorded in the [JSON receipt](parser-security-binary-dxf-xdata-group1002-structure-cli-output-preservation-2026-12-05.json).

The fixture is locally generated. This qualifies the group 1002 output structure gate, not parser refusal, prefix-callback rollback, output-write failures, native producer interoperability or other DXF/DWG failure owners. No production source changed.
