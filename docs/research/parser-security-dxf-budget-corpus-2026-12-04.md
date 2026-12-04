# SEC.4 DXF count and length corpus

Status: **passed for the focused DXF budget corpus**. The generated controls run as CTest `libdxfrw_security_dxf_budget_corpus`, separately from the full hardening executable. They cover aggregate record count, token byte length and aggregate input-byte ceilings across ASCII and Binary DXF acquisition paths.

## Source and guard binding

- `src/intern/dxfparserlimits.h` defines the default record, input-byte and token-byte ceilings as resource limits, not format maxima (lines 32–41 and 57–60).
- `src/intern/dxfreader.cpp` checks cumulative input-byte admission before consuming bytes (lines 152–180), stops token acquisition before consuming the first excess byte (lines 218–275), and rejects further records after a latched limit (lines 335–350).
- `src/libdxfrw.cpp` converts token, input-byte and aggregate-record exhaustion into distinct `ResourceLimit` diagnostics (`dxf-token-byte-budget`, `dxf-input-byte-budget`, and `dxf-record-budget`; lines 44359–44433).
- `tests/hardening_tests.cpp` contains the exact locally generated inputs and boundary assertions: `testDxfAggregateRecordBudget` (lines 7459–7490), `testDxfTokenByteBudget` (lines 7826–8040), and `testDxfInputByteBudget` (lines 8042–8202). The new `--dxf-security-budget-corpus` option invokes only these controls.

## Controls

| Guard | Malformed or boundary vector | Positive control and state check |
|---|---|---|
| Aggregate record count | Locally authored ASCII section exceeds a configured record budget; an ignored comment also consumes the budget. | Increase the budget on the same `dxfRW` facade and parse the corrected input successfully with error and diagnostic state cleared. The failure reports `ResourceLimit` / `dxf-record-budget`. |
| Token byte length | ASCII and binary strings at, below and above the exact cap, including EOF/delimiter boundaries and 4,095/4,096/4,097-byte scratch-boundary values. | Exact-cap strings retain their exact bytes. Over-cap reads stop before consuming or draining the first excess byte. |
| Aggregate input bytes | ASCII, Binary R12 and Binary R13 records with budgets below, at and above the record size; ignored comments and binary chunk framing count toward input. File-backed and in-memory facade paths are included. | Exact/raised limits succeed. A same-facade retry succeeds after the one-byte-under file-backed refusal, with error and diagnostic state cleared; the failure is `ResourceLimit` / `dxf-input-byte-budget`. |

All input is authored at runtime in the test source. The CTest creates and removes its temporary file; no external or proprietary drawing is used. The tests assert exact consumption and diagnostics, bounded completion, and corrected retry. They do not claim destination-file preservation, DWG wire coverage, page/decompression coverage, graph-cycle coverage, or general parser security qualification.

## Build and result

- Baseline source commit: `998513a65deb5af073eebf2a42664955b5481df8`.
- Toolchain: Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, Debug build.
- Instrumentation: `-fsanitize=address -fno-omit-frame-pointer` (`build-asan-custom/CMakeCache.txt`). The separate SEC.2 campaign records ASan/UBSan coverage.
- Build: `cmake --build build-asan-custom --target libdxfrw_hardening_tests -j2` — exit 0.
- Test: `ctest --test-dir build-asan-custom -R '^libdxfrw_security_dxf_budget_corpus$' --output-on-failure --timeout 30` — **1/1 passed**, 0.60 seconds; process exit 0; no sanitizer report.
- CTest timeout: 30 seconds. Observed runtime: 0.60 seconds.

This closes only `SEC.4.dxf-budget-corpus`. The independently owned DWG count/length, page/decompression, truncation/retry and nested-reference/cycle corpora remain open.
