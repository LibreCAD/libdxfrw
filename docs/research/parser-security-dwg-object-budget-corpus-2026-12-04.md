# SEC.4 DWG object-map budget corpus

Status: **passed for the generated aggregate object-map budget control**. A focused CTest runs the existing one-entry HANDLES map vector with a zero-object budget, then with a one-object budget. It proves the refusal reaches the aggregate budget check before publishing a partial `ObjectMap` entry; the valid control admits exactly one object.

## Source and guard binding

- `src/intern/dwgsafety.h` defines `MaxDwgReadObjectCount` as an aggregate reader resource ceiling (lines 154–158).
- `src/intern/dwgreader.h` implements `consumeReadObjectBudget()`: it sets the exceeded flag and refuses before increasing the count when the budget is exhausted (lines 1867–1873).
- `src/intern/dwgreader.cpp::readDwgHandles` reaches that check before adding the entry to its staged map (lines 8785–8797). The function commits the staged map to `ObjectMap` only after the full handle map and its terminators validate (lines 8895–8901).
- `tests/hardening_tests.cpp::makeDwgHandleMapVector` generates one data group and the empty terminator in memory, with both CRCs computed over the bytes the reader receives (lines 19955–19969). `testDwgAggregateObjectBudget` asserts zero-budget refusal leaves `ObjectMap` empty and the consumed-object count at zero, then checks a separate one-budget reader admits exactly one entry (lines 19972–19994).

The resource guard and generated vector are exercised without editing the DWG parser. The control is local test data, not a producer witness or independent proof of DWG format support. The test uses the shared `readDwgHandles` implementation through the existing `dwgReader15` test adapter. It does not assert same-reader retry or destination-file preservation; it keeps those gates open for paths that publish to caller-owned state.

## Build and result

- Baseline commit: `d3841ade83f85a803f9c317f0239fa580a6f4b93`.
- Toolchain: Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, Debug build.
- Instrumentation: `-fsanitize=address -fno-omit-frame-pointer` (`build-asan-custom/CMakeCache.txt`).
- Build: `cmake --build build-asan-custom --target libdxfrw_hardening_tests -j2` — exit 0.
- Test: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_dwg_object_budget_corpus$' --output-on-failure --timeout 10` — **1/1 passed**, 0.59 seconds; process exit 0; no sanitizer report.
- CTest timeout: 10 seconds. Observed runtime: 0.59 seconds.
- Input provenance: one ten-byte vector generated at runtime by `makeDwgHandleMapVector`; no external or proprietary DWG used.

The tested worktree includes other pending source edits in `dwgreader.cpp` and `dwgreader.h`. Their test-time SHA-256 values and the corresponding committed parent blob IDs are recorded in the machine-readable receipt. The `readDwgHandles` budget guard and staged-map publication lines are unchanged from the parent commit. This closes only `SEC.4.dwg-object-map-budget-corpus`; version-specific DWG count/length, page/decompression, truncation/retry, reference-cycle, and SEC.5 release gates remain open.
