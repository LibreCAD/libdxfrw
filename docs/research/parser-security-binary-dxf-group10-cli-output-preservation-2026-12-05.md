# Binary DXF group 10 CLI output preservation

This slice qualifies the Binary DXF group 10 DOUBLE value from the file-backed reader through `dwg2dxf` output publication.

- The generated AC1027 corpus contains a valid POINT followed by a LINE with group 10 value `4e+2` (400.0).
- All eight incomplete physical value lengths (zero through seven DOUBLE bytes after the group code) fail file-backed `dxfRW::read`; each attempt leaves the earlier POINT callback visible and withholds the malformed LINE callback.
- The same reader accepts the complete corrected file after the failures.
- The actual `dwg2dxf` CLI rejects all eight malformed files and preserves a pre-existing destination sentinel byte-for-byte. It converts the complete file over the sentinel.
- The focused regular and ASan/UBSan CTest runs passed 2/2, including the whole-source callback test and the new CLI destination test. The clean hosted-profile inventory grew from 1,512 to 1,513 names, adding only `libdxfrw_security_binary_dxf_group10_cli_destination`.

The source is generated locally and is not an independent CAD-producer witness. Prefix POINT callbacks are observable after failure; this does not prove callback rollback. The destination check covers import failure before export starts, not failures during output writing. Other DXF/DWG fields and format profiles remain open.
