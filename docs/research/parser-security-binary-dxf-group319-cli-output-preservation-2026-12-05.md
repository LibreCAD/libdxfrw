# Binary DXF group 319 CLI output preservation

This slice checks another member of the Binary DXF binary-chunk range through file-backed import and CLI output publication. Group 319 uses the shared binary-chunk classifier and reader path used by group 310.

- The generated AC1027 Binary DXF contains a valid POINT followed by a LINE with a group 319 chunk of declared length three and payload `A1 00 7F`.
- The malformed corpus omits the one-byte length, then truncates the payload to zero, one and two bytes.
- All four malformed files fail on the same file-backed `dxfRW` reader. The earlier POINT callback remains visible, the malformed LINE callback is withheld, and the same reader accepts the complete corrected file.
- The actual `dwg2dxf` CLI rejects all four malformed files and preserves every existing destination sentinel byte-for-byte. It converts the complete file over the sentinel.
- The focused regular and ASan/UBSan CTest runs passed 2/2. The clean hosted-profile inventory grew from 1,515 to 1,516 names, adding only `libdxfrw_security_binary_dxf_group319_cli_destination`.

Group 319 is locally generated and is not an independent CAD-producer witness. Prefix POINT callbacks are not rolled back. Destination preservation covers import failure before export starts, not output-write failures. Other groups in the 310–319 range, group 1004, additional chunk sizes and platform profiles remain open.
