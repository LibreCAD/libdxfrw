# Binary DXF group 310 chunk-size limit

This slice qualifies the file-backed group 310 size guard through the CLI. `dxfReaderBinary::readBinary` rejects a declared chunk length above 127 bytes.

- The generated AC1027 Binary DXF includes a complete group 310 record with length 128 and all 128 payload bytes physically present. A valid POINT precedes it and a LINE contains it.
- The same file-backed `dxfRW` reader rejects the over-limit chunk after the POINT callback and before the LINE callback, then accepts a corrected file whose group 310 chunk is exactly 127 bytes.
- The actual `dwg2dxf` CLI rejects the 128-byte chunk and preserves its existing destination sentinel. It converts the corrected 127-byte file over that sentinel.
- The focused regular and ASan/UBSan CTest runs passed 2/2, including the whole-source callback test and the new CLI test. The clean hosted-profile inventory grew from 1,514 to 1,515 names, adding only `libdxfrw_security_binary_dxf_group310_size_limit_cli_destination`.

This is a generated parser-boundary control. The 127-byte positive case uses the existing source-defined group 310 limit and writer regression coverage; it is not an independent CAD-producer witness. Prefix POINT callbacks are not rolled back. Destination preservation covers import failure before export starts, not output-write failures. Other binary chunk codes and version/platform profiles remain open.
