# P5.4 AC1024 BLOCK_RECORD and GROUP fixture traceability

## Scope and retained controls

At comparison baseline `5868cd0bc`, `dwg_block_record_count_security_tests.cpp` and `dwg_group_handle_count_security_tests.cpp` contained byte-identical `reference` and `appendStringStream` fixture functions. They now include `tests/support/dwg_count_security_fixture.h`, which retains those exact bodies in an anonymous namespace. Removing the include and restoring the original functions reconstructs both source files byte-for-byte. No production reader, parser or writer changed.

The `reference` helper retains null-handle role normalization, the original 32/64-bit reference values and byte-size calculation. `appendStringStream` retains bit-for-bit string copying, padding to the seven-bit boundary, the short size field, the present-stream bit and final byte alignment. The helper move does not extend the fixture to long-string framing or change count guards, handle roles, string names, object offsets, source bytes or error paths.

| Retained registered control | Preserved profile and checks |
|---|---|
| `libdxfrw_security_ac1024_block_record_owned_count` | BLOCK_RECORD valid prefix, count `0xF00000` with sufficient bytes, refusal/reset and same-instance corrected retry. |
| `libdxfrw_security_ac1024_block_record_insert_count` | BLOCK_RECORD INSERT-chain marker bound, independent prefix inspection, refusal/reset and retry. |
| `libdxfrw_security_ac1024_block_record_preview_size` | BLOCK_RECORD preview size above `0xA00000`, independent span check, refusal/reset and retry. |
| `libdxfrw_security_ac1024_block_record_reactor_count` | BLOCK_RECORD reactor count above 1,000,000, independent span check, refusal/reset and retry. |
| `libdxfrw_security_ac1024_group_handle_count` | GROUP valid empty control, count 100,001 with full member run, independent parent/member handle check, refusal/reset and retry. |

## Separate fixture mutations

The isolated `/private/tmp/pr106-mline-fixture-dedup` build passed all five registered controls before and after consolidation. Two fixture-only mutations were tested independently; neither changed production code.

1. The shared `reference` helper was changed to increment nonzero `result.ref` while leaving its companion `ref64` and zero values unchanged. The GROUP CTest failed its independent over-limit parent/member prefix probe. Restoring the helper and rebuilding returned that GROUP test to passing. The mutant and restored log SHA-256 hashes are `e272972e92ac1ad9ef6cabccbf6f799f654a98d0611248fd656133a4819579bf` and `f026ff8a868c4ab7098db4ca57ed4faa6de43fdd2b688a27b07fe7fef298a12d`.
2. The shared short-string helper's present-stream bit was changed from one to zero. Both the GROUP and BLOCK_RECORD owned-count CTests failed their retained controls. Restoring the header byte-for-byte, deleting both isolated test objects to force rebuilding, and rerunning all five CTests passed 5/5. The mutant and restored log hashes are `f2e0d99e5914958782dd5d2dc8f26e848f2e9605ee5cdf6f4180ae9b2ba8b338` and `708746a0fcb945c5cb2bc5de2229566e8eda9fd7cec03041d43cafa84ecb8119`.

These mutation logs are temporary local artifacts and may not persist. The first control demonstrates the retained GROUP handle-prefix check; the second demonstrates valid-string framing detection in both test executables. Neither independently proves every count branch or DWG interoperability with an independent producer.

With unrelated worktree content held constant and the new header included in the after scan, the ten-line normalized duplicate-window count across tests changed from 18,517 out of 473,872 normalized lines to 18,503 out of 473,857. These are local comparative figures, not immutable baseline totals.

The five registered controls passed 5/5 in both normal and ASan/UBSan worktree builds. In ASan/UBSan the full set took 26.46 s; the BLOCK_RECORD INSERT-chain case took 23.64 s against its unchanged 60 s timeout. Tests ran sequentially and use in-memory fixtures.
