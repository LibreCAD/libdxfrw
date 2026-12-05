# Binary DXF XDATA string-family terminator CLI preservation

This slice qualifies the NUL terminator boundary for XDATA group codes 1000, 1003 and 1005 through file-backed import and `dwg2dxf` output publication.

- The generated AC1027 Binary DXF registers `SECURITY_APP` and layer 0, then places a valid POINT before a LINE carrying all three XDATA string values.
- The malformed corpus truncates separately after each group’s ASCII value bytes, omitting that value’s required NUL terminator.
- The same file-backed `dxfRW` reader rejects each malformed file after the POINT callback and withholds the LINE callback. It accepts the complete corrected file on the same reader after every refusal.
- The actual `dwg2dxf` CLI rejects all three malformed files and preserves each destination sentinel byte-for-byte. The complete file converts over its sentinel.
- The focused regular and ASan/UBSan CTest runs passed 2/2. The clean hosted-profile inventory grew from 1,520 to 1,521 names, adding only `libdxfrw_security_binary_dxf_xdata_string_family_cli_destination`; the inventory, manifest and workflow checks passed.

The input is generated locally and is not an independent CAD-producer witness. Prefix POINT callbacks are not rolled back. Destination preservation covers import failure before export starts, not output-write failures. Other binary strings and XDATA values, DXF/DWG routes and platform qualification remain open. No production parser behavior changed.
