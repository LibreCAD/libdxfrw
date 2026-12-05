# Binary DXF group 1001 XDATA terminator CLI preservation

This slice qualifies the NUL terminator boundary for a Binary DXF group 1001 XDATA APPID value through file-backed import and `dwg2dxf` output publication.

- The generated AC1027 file registers `SECURITY_APP`, includes a valid POINT followed by a LINE, and gives the LINE group 1001 XDATA value `SECURITY_APP` with its required NUL terminator.
- The malformed control truncates the file immediately after the APPID bytes, leaving the NUL absent.
- The same file-backed `dxfRW` reader rejects the malformed file after publishing the preceding POINT callback and withholds the LINE callback; it accepts the complete corrected file on retry.
- The actual `dwg2dxf` CLI rejects the malformed file and preserves the destination sentinel byte-for-byte. The complete file converts over its sentinel.
- The focused regular and ASan/UBSan CTest runs passed 2/2. The clean hosted-profile inventory grew from 1,519 to 1,520 names, adding only `libdxfrw_security_binary_dxf_group1001_terminator_cli_destination`; the inventory, manifest and workflow checks passed.

The input is generated locally and is not an independent CAD-producer witness. Prefix POINT callbacks are not rolled back. Destination preservation covers import failure before export starts, not output-write failures. Other binary strings and XDATA profiles, DXF/DWG routes and platform qualification remain open. No production parser behavior changed.
