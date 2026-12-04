# DWG decompressor API size-bound corpus

## Scope

This receipt qualifies the direct R2004 `dwgCompressor::decompress18` and R2007 `dwgCompressor::decompress21` input/output size-window guards. It does not qualify the containing DWG page format.

## Generated controls

`testDecompressor` in `tests/wave1_tests.cpp` builds valid compressed byte streams locally. For each decompressor it supplies an input size greater than `UINT32_MAX`, then an output-window size greater than `UINT32_MAX`. Each invalid call must return false, leave `decompressedBytes()` at zero, and leave every byte in the bounded destination buffer at its `0xCC` sentinel. The valid bounded control is retried on the same compressor object and must produce the expected output. The test also exercises short/malformed tokens and long extension runs, but no page/header mutations.

The existing focused CTest `libdxfrw_dwg_decompressor_size_bounds` uses `--dwg-decompressor-size-bounds`. Its labels now include `security`, `compression`, `generated`, and `retry`; the timeout remains 10 seconds. Only CMake labels changed; decompressor code and test vectors are unchanged.

## Validation

- Build: `cmake --build build-asan-custom --target libdxfrw_wave1_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_dwg_decompressor_size_bounds$' --output-on-failure` — 1/1 passed in 0.63 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Registration: CTest timeout 10 seconds.

## Provenance and limits

The baseline is commit `eca35c8172af36883e431397d884624b61891908`. At that baseline the CTest file blob is `6262772d09e789fb20d58b436906ef69729bc7f1`, the test source blob is `253bb4be83f69f3b40b5755d3280dc7bd1d5aeba`, and the decompressor source blob is `78fac0b29cacbc95bfa9bd73103dcedd649d25b4`. The only change is the CTest label update.

This is an API-level cursor-width and destination-preservation control. It is not a DWG page-map or page-header qualification, and it does not claim full-file retry. Versioned page geometry and producer/source binding remain open in `SEC.4.dwg-page-profile-corpus`.
