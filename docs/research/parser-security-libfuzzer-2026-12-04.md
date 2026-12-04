# Coverage-guided parser fuzz drivers — 2026-12-04

## Result

`SEC.3.coverage-guided-drivers` is complete for the bounded local smoke profile. Three opt-in libFuzzer executables call the public in-memory APIs with a fresh no-op `DRW_Interface` sink for every input:

- ASCII DXF: `dxfRW::readAscii`, 1 MiB input cap;
- Binary DXF: `dxfRW::readBuffer`, with the binary sentinel prepended and at most 1 MiB total;
- DWG: `dwgRW::readBuffer`, including version dispatch, 1 MiB input cap.

The opt-in CMake configuration instruments the full library and harnesses with coverage, AddressSanitizer and UndefinedBehaviorSanitizer. The build succeeded with Homebrew Clang 23.1.6 and its `libclang_rt.fuzzer_osx.a`. `src/drw_header.h` now includes `<ios>` directly because the instrumented libc++ build exposed its use of `std::streampos` without the defining header.

## Seed provenance and bounded smoke

Each fuzzer used one initial seed. ASCII DXF used the locally authored tracked `tests/fixtures/dxf/ac1015_ellipse_freecad_control.dxf`; DWG used the tracked `tests/fixtures/dwg/ordinary_enc_AC1021.dwg`, whose provenance is recorded in `tests/fixtures/README.md`. The binary DXF seed was generated locally by `dxfRW::write` at AC1024 in binary mode; the fuzzer receives its payload and adds the 22-byte binary sentinel itself. Exact source, runtime, corpus, build and log hashes are in the paired JSON receipt.

Each run used `-max_total_time=5 -timeout=3 -rss_limit_mb=4096 -max_len=1048576` with a fixed libFuzzer seed and the matching LLVM `llvm-symbolizer`. All three exited 0, emitted no ASan/UBSan report or warning, and created no crash artifact. The smoke counts were **36,554 ASCII**, **8,436 binary DXF** and **6,835 DWG** inputs; peak RSS was **427 MiB**, **432 MiB** and **449 MiB**, respectively. This is a bounded smoke campaign, not a long-running coverage target or a certification claim.

## Reproduction

Configure with `-DLIBDXFRW_BUILD_LIBFUZZER=ON` and `-DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++`, build targets `libdxfrw_fuzz_dxf_ascii`, `libdxfrw_fuzz_dxf_binary`, `libdxfrw_fuzz_dwg` and `libdxfrw_fuzz_seed_generator`, then run each executable on an approved corpus directory with the bounded options above. Use `libdxfrw_fuzz_seed_generator <output.dxf>` to create a binary DXF seed; strip the 22-byte sentinel before using it with the binary harness. The JSON receipt contains the exact commands and hashes from this run.

`SEC.4.hostile-record-corpus` and `SEC.5.security-release-gate` remain open. The runs do not prove that particular malformed page, decompression, budget or graph-cycle guards were reached.
