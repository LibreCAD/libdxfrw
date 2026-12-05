# Binary DXF group 1004 CLI output preservation

This slice qualifies group 1004 binary XDATA through the file-backed reader and `dwg2dxf` output boundary.

- The generated AC1027 Binary DXF defines a matching `SECURITY_APP` APPID and places group 1004 XDATA on a LINE after a valid POINT. The complete chunk declares length three and carries `A1 00 7F`.
- The malformed corpus omits the one-byte length, then truncates the payload to zero, one and two bytes.
- All four malformed files fail on the same file-backed `dxfRW` reader. The earlier POINT callback remains visible, the malformed LINE callback is withheld, and the same reader accepts the complete corrected file.
- The actual `dwg2dxf` CLI rejects all four malformed files and preserves each existing destination sentinel byte-for-byte. The complete XDATA file converts over its sentinel.
- The focused regular and ASan/UBSan CTest runs passed 2/2. The clean hosted-profile inventory grew from 1,517 to 1,518 names, adding only `libdxfrw_security_binary_dxf_group1004_cli_destination`; the inventory, manifest and workflow checks passed.

The control is generated locally and is not an independent CAD-producer witness. Prefix POINT callbacks are not rolled back. Destination preservation covers import failure before export starts, not output-write failures. Other XDATA values and sizes, DXF/DWG profiles and platform qualification remain open. No production parser behavior changed.
