# Binary DXF groups 311–318 CLI output preservation

This slice qualifies the shared Binary DXF chunk reader path for each group code from 311 through 318, including file-backed callback behavior and `dwg2dxf` destination publication.

- The generated AC1027 files contain a valid POINT followed by a LINE with one selected group code, declared length three and payload `A1 00 7F`.
- For every code, the malformed corpus omits the one-byte length, then truncates the payload to zero, one and two bytes.
- All 32 malformed files fail on the same file-backed `dxfRW` reader. The earlier POINT callback remains visible, the malformed LINE callback is withheld, and that reader accepts the complete corrected file for each code.
- The actual `dwg2dxf` CLI rejects all 32 malformed files and preserves each existing destination sentinel byte-for-byte. All eight complete code files convert successfully over sentinels.
- The focused regular and ASan/UBSan CTest runs passed 2/2. The clean hosted-profile inventory grew from 1,516 to 1,517 names, adding only `libdxfrw_security_binary_dxf_group311_318_cli_destination`.

The controls are generated locally and are not independent CAD-producer witnesses. Prefix POINT callbacks are not rolled back. Destination preservation covers import failure before export starts, not output-write failures. Group 1004, other record and DWG profiles, additional payload sizes and platform qualification remain open. No production parser behavior changed.
