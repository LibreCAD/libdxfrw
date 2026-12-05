# Binary DXF group 1004 XDATA size-limit CLI preservation

This slice qualifies the group 1004 XDATA chunk-size boundary through the file-backed reader and `dwg2dxf` output path.

- The generated AC1027 Binary DXF registers `SECURITY_APP` and places group 1004 XDATA on a LINE after a valid POINT.
- A physically complete 127-byte group 1004 payload is accepted. A physically complete 128-byte payload is refused.
- The same `dxfRW` reader preserves the preceding POINT callback, withholds the LINE callback on the 128-byte refusal, then accepts the corrected 127-byte file.
- The actual `dwg2dxf` CLI preserves the destination sentinel for the 128-byte file and converts the 127-byte control over its sentinel.
- The focused regular and ASan/UBSan CTest runs passed 2/2. The clean hosted-profile inventory grew from 1,518 to 1,519 names, adding only `libdxfrw_security_binary_dxf_group1004_size_limit_cli_destination`; the inventory, manifest and workflow checks passed.

The controls are generated locally and are not independent CAD-producer witnesses. Prefix POINT callbacks are not rolled back. Destination preservation covers import failure before export starts, not output-write failures. Other XDATA values/sizes, DXF/DWG profiles and platform qualification remain open. No production parser behavior changed.
