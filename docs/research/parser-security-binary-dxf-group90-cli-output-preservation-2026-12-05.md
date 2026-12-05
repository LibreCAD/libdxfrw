# Binary DXF group 90 CLI output-preservation control

This slice qualifies the `dwg2dxf` file-import/export boundary for malformed Binary DXF input. `dwg2dxf::convertFile` calls `dx_iface::fileImport` and returns an import error before it reaches `fileExport`, so parse failure should leave an existing destination untouched.

The generated AC1027 Binary DXF has a valid POINT followed by an LWPOLYLINE with a 32-bit group 90 count. The harness creates four malformed inputs with zero through three bytes of that value. For each input, it seeds the output path with a sentinel and runs the actual `dwg2dxf` executable with `-y -v2010`. All four conversions fail during import and preserve the sentinel byte-for-byte. The complete input then converts over the same destination and produces a DXF containing `EOF`.

The companion file-reader control establishes callback behavior for the same corpus: a valid preceding POINT callback remains visible, the malformed LWPOLYLINE callback is withheld, and the same `dxfRW` reader accepts the corrected complete file. Prefix callbacks are not rolled back.

## Evidence and checks

- Consumer publication boundary: `dwg2dxf/main.cpp:396-400` and `:446`.
- Generated input and file-reader callback control: `tests/dxf_whole_source_tests.cpp:294-370`.
- CLI CTest: `libdxfrw_security_binary_dxf_group90_cli_destination`.
- The CLI test and callback control passed in the regular Apple clang build and under AddressSanitizer/UBSan.
- The clean hosted CTest inventory changed from 1,510 to 1,511 names: exactly this CLI test was added, with no removals. `freeze-inventory`, `check-inventory`, `check-manifest` and workflow validation passed.

## Limits

The generated source is not an independent CAD-producer witness. This proves destination preservation when import fails before export starts; it does not cover failure during output writing after export begins. The existing prefix callback remains visible by design. Other DXF record, DWG entity/object, framing, write-failure and platform profiles remain open. No production code changed.
