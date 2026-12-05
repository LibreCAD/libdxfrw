# Binary DXF group 310 CLI output preservation

This slice takes the existing direct group 310 length and payload checks through the file-backed reader and `dwg2dxf` output boundary.

- The locally generated AC1027 Binary DXF contains a valid POINT followed by a LINE with a group 310 chunk of declared length three and bytes `A1 00 7F`.
- The malformed corpus removes the group 310 length byte, then separately truncates the declared payload to zero, one and two bytes.
- All four malformed files fail on the same file-backed `dxfRW` reader. Each failure leaves the earlier POINT callback visible and withholds the malformed LINE callback; the same reader then accepts the complete corrected file.
- The actual `dwg2dxf` CLI rejects all four malformed files and preserves each pre-existing destination sentinel byte-for-byte. It converts the complete file over the sentinel.
- The focused regular and ASan/UBSan CTest runs passed 2/2, including the whole-source callback test and the new CLI test. The clean hosted-profile inventory grew from 1,513 to 1,514 names, adding only `libdxfrw_security_binary_dxf_group310_cli_destination`.

This extends the [direct length-byte](parser-security-binary-dxf-group310-length-byte-truncation-2026-12-05.md) and [direct payload](parser-security-binary-dxf-group310-payload-truncation-2026-12-05.md) controls for one group 310 chunk. The source is generated locally, not from an independent CAD producer. Prefix POINT callbacks are not rolled back. Destination preservation covers import failure before export starts, not failures during output writing. Other binary chunk codes and payload-size boundaries remain open.
