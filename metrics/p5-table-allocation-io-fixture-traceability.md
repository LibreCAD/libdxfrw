# P5.4 table allocation I/O fixture traceability

## Scope and retained controls

A measured 20-normalized-line duplicate-window scan identified identical adjacent `versionCode` and binary `readBytes` functions in the TEXTSTYLE, DIMSTYLE and LAYER allocation drivers. Both bodies originally moved into `tests/support/table_allocation_io_fixture.h`; the binary reader was later moved unchanged to `tests/support/binary_read_fixture.h` and re-exported by that header; replacing the two aliases and removing the include reconstructs each prior driver byte-for-byte. The version map retains the exact seven named versions and `unknown` fallback. The binary read retains open failure, iterator assignment and stream error behavior. The separate APPID map includes AC1009 and remains untouched; at this first consolidation other read helpers remained local. Four subsequent table users are documented in `p5-table-allocation-io-extended-traceability.md`.

Each retained registered `libdxfrw_{textstyle,dimstyle,layer}_table_allocation` test sweeps allocation offsets at AC1014/1015/1018/1021/1024/1027/1032, in ASCII and binary, with destination/source preservation, retry and typed readback. Their distinct downgrade, reference, metadata and serialization controls remain in each driver. The wider allocation-helper provenance and limits are recorded in `p5-original-table-allocation-dedup-traceability.md`. Generated fixtures are not independent DWG producer qualification.

## Fixture-only negative control

Scratch-copied drivers compiled at `-O0 -std=c++17` with warnings as errors against isolated normal core and support libraries passed all three suites. A scratch-only change to the shared read helper flipped the first returned byte when the destination began with the prior-output sentinel. Each driver rejected AC1014 ASCII allocation offset 0 and reported `reached=1` and `failed=1`, establishing the injected allocation was exercised. The corruption affects the test's readback copy, not the file or production writer. Restoring the helper byte-for-byte, rebuilding and rerunning passed all three suites with baseline-identical logs. This checks the rollback-byte assertion at the first exercised offset; it does not establish all offsets or production rollback mutation coverage.

The scratch mutation diff SHA-256 is `bd3ddbea1bf39f821412717adccd18c976df06d948b287de49b53753c55106d5`. TEXTSTYLE, DIMSTYLE and LAYER mutant logs hash respectively to `81194349137c90da229fd6d2aeafcf35c09a37f9ce0dae67e910506c9acea4ca`, `5c8a417378ef1aae3b1173f75d1c2bdb8fda47b2936a1ac8564e209065799055`, and `02b58ba396c56e85c9af785f0c56cef1cc68a16adf99991eff9435cdf830a862`. Scratch artifacts may disappear.

The three registered targets rebuilt successfully, and their CTests passed 3/3 in Release and 3/3 in ASan.
