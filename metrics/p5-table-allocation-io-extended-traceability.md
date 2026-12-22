# P5.4 extended table allocation I/O fixture traceability

## Scope and retained controls

A measured 20-normalized-line duplicate-window scan found the same seven-version `versionCode` and binary `readBytes` bodies previously extracted into `tests/support/table_allocation_io_fixture.h` in four more table drivers: LTYPE, VIEW, VPORT and UCS. They now reuse that helper; its byte reader was subsequently moved unchanged to `tests/support/binary_read_fixture.h` and re-exported. LTYPE's earlier read declaration and VIEW's earlier version declaration are replaced at their original positions so callers remain ordered; reversing these and the helper substitutions reconstructs each complete original driver byte-for-byte. The exact version map, binary stream read and error behavior are unchanged. The distinct APPID AC1009 map remains local.

The four retained registered `libdxfrw_{ltype,view,vport,ucs}_table_allocation` tests exercise AC1014/1015/1018/1021/1024/1027/1032 allocation-offset sweeps, ASCII and binary, destination/source preservation, retry and typed readback. Their separate named-record, legacy-loss, reference and version-specific controls remain in each driver. See `p5-table-allocation-io-fixture-traceability.md` for the first three users and `p5-view-vport-ucs-allocation-dedup-traceability.md` for the prior allocation-helper map. Generated fixtures are not independent producer DWG qualification.

## Fixture-only negative control

Four scratch-copied drivers compiled at `-O0 -std=c++17` with warnings as errors against isolated normal libraries passed their clean suites. A scratch-only change to the shared read helper flipped the first byte of the returned prior-destination sentinel only when the allocation tracker reported a failure. All four tests then failed. LTYPE, VIEW and UCS explicitly reported AC1014 ASCII offset 0 with `reached=1` and `failed=1`. VPORT exits silently, so an additional scratch-only diagnostic confirmed its failure path read the sentinel after a failed allocation. Restoring the fixture byte-for-byte, rebuilding and rerunning passed all four with baseline-identical output. This checks the rollback read assertion at the exercised offset, not every offset or production rollback mutation sensitivity.

The scratch mutation diff SHA-256 is `af80348c33254a6cfbcc04578e2af0934ba3880aa0f6351de1af9e2ede52782c`. LTYPE, VIEW, VPORT and UCS mutant logs hash respectively to `8543a77767e1fba8b112609026436ce82436c8af0cdf27e23f3645379096649f`, `d2611542bb77d9638dcbf551cb850bcfec475c763e0de851757acd4edca3e2ae`, `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`, and `98be9c5f27441ae32310d13550270d1702ade842e0c63171e478232ff3964eca`. VPORT's diagnostic mutant log hashes to `5966b55a5921430b319285a8d9e66c95d2c878a412d3e13559cdf7ddffb6028c`. Scratch artifacts may disappear.

All four registered targets rebuilt successfully, and their CTests passed 4/4 in Release and 4/4 in ASan.
