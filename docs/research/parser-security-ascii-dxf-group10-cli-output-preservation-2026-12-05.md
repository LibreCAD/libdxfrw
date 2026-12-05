# ASCII DXF group 10 CLI output-preservation control

This slice qualifies a whole-file ASCII DXF group 10 numeric-value failure and the `dwg2dxf` import/export boundary. The generated AC1027 file contains a valid POINT followed by a LINE whose group 10 X value is `4e+2`.

The generator creates two malformed files: one replaces the value with the incomplete exponent `4e+` while retaining the rest of the file, and one ends the file during that value. The same `dxfRW` file reader rejects both, preserves the earlier POINT callback, withholds the malformed LINE callback, and accepts the complete file after correction. The actual `dwg2dxf` CLI also rejects each malformed file before export and leaves an existing sentinel destination byte-for-byte unchanged. It then converts the complete corrected file over that sentinel.

## Evidence and checks

- Consumer publication boundary: `dwg2dxf/main.cpp:396-400` and `:446`.
- Generated cases and file-reader retry: `tests/dxf_whole_source_tests.cpp:364-405`.
- CLI CTest: `libdxfrw_security_ascii_dxf_group10_cli_destination`.
- The focused file-reader and CLI tests passed in the regular Apple clang build and under AddressSanitizer/UBSan.
- The clean hosted CTest inventory changed from 1,511 to 1,512 names: exactly this CLI test was added, with no removals. `freeze-inventory`, `check-inventory`, `check-manifest` and workflow validation passed.

## Limits

The generated input is not an independent CAD-producer witness. This proves destination preservation when import fails before export starts; it does not cover failure during output writing after export begins. A prior POINT callback remains visible by design. Other DXF record, DWG entity/object/frame, output-write and platform profiles remain open. No production code changed.
