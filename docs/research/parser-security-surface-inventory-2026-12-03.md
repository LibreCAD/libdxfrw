# Parser security surface inventory

Status: **complete for the named repository-local inventory**. This records current DXF/DWG parser entry points, resource controls, deterministic fuzz lanes, and gaps. It is not a comprehensive security audit or a support qualification.

## Entry points and boundaries

- `dxfRW::read`, `readAscii`, and `readBuffer` are in `src/libdxfrw.cpp` (lines 6648, 6778 and 6782). The in-memory path can exercise ASCII and Binary DXF without a filesystem. Reader budgets cover input bytes, tokens, decode work, retained bytes, typed variants and record counts.
- `dwgRW::read`, `readBuffer`, and `readInstalledReader` are in `src/libdwgr.cpp` (lines 1207, 1242 and 1273); `processDwg` is at line 5760. The in-memory route checks a non-null buffer and six-byte version header before version dispatch. `processDwg` stops dependent table, block, entity and object phases after a preceding phase fails.
- R2004+ page handling is in `src/intern/dwgreader18.cpp` (page functions at lines 124 and 233); AC1021 has a separate path in `src/intern/dwgreader21.cpp`. Compression routines are in `src/intern/dwgutil.cpp` (`decompress18` at line 298 and `decompress21` at line 804); `dwgbuffer` owns bit-window reads.

## Existing protections and tests

- `src/intern/dxfparserlimits.h` defines bounded counts and byte budgets for application groups, nesting, raw records and sections, binary payloads, typed tables and retained state.
- `src/intern/dwgsafety.h` caps decoded buffers (`0x2f000000` bytes), page capacity (`0x144400` bytes), page count (`2^20`), repeated handles and other record collections. The reader also admits at most 1,000,000 DWG objects by default.
- `tests/hardening_tests.cpp` has bounded deterministic input generators (`testDxfReadFuzzSmoke` at line 7251 and `testDwgReadFuzzSmoke` at line 7304). The default DXF lane exercises 2,048 inputs up to 384 bytes; the default DWG lane exercises 512 version-prefixed inputs up to 256 bytes. `LIBDXFRW_BUILD_LONG_FUZZ=ON` expands those lanes to 65,536 DXF inputs up to 1,024 bytes and 16,384 DWG inputs up to 512 bytes. CMake defines the option at line 19, the target at line 3309 and the CTest at line 3319; it requires tests to be enabled.
- The local AppleClang 21 toolchain linked a small ASan/UBSan smoke program. The local libFuzzer runtime is missing (`libclang_rt.fuzzer_osx.a`), so a coverage-guided driver cannot be run here.

## Security gaps and next work

1. Run the existing opt-in long deterministic parser lane under ASan and UBSan, preserving exact build flags, source hashes, execution counts, and outcome.
2. Add coverage-guided in-memory DXF ASCII/Binary and version-dispatched DWG fuzz entry points on a host with a supported runtime. Seed only from locally authored or approved fixtures; retain crashers as minimized regression cases.
3. Add targeted mutation corpora for page geometry/compression, length/count budgets, truncation and graph depth/cycles. Each case must prove it reaches the intended check and remains bounded.
4. Add reproducible sanitizer and fuzz jobs to the project release workflow. Keep output/destination preservation and retry checks in the malformed-input suite.

The exact source commit, worktree hashes, file status and search results are recorded in the [machine-readable receipt](parser-security-surface-inventory-2026-12-03.json).
