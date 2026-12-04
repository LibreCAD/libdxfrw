# Long parser hardening campaign under ASan/UBSan

Status: **passed for the named deterministic campaign**. The existing opt-in hardening executable was rebuilt from the current worktree with AddressSanitizer and UndefinedBehaviorSanitizer. CTest `libdxfrw_long_fuzz` passed **1/1**; the test output was `Hardening vectors: PASS`, with no sanitizer report, uncaught exception or timeout. The selected run took 1.95 seconds and had a 300-second timeout.

## Reproduction

```sh
cmake -S . -B /private/tmp/libdxfrw-cyber-long-asan-2026-12-04 \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_C_COMPILER=clang \
  -DCMAKE_CXX_COMPILER=clang++ \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined \
  -DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address,undefined \
  -DLIBDXFRW_BUILD_TESTS=ON \
  -DLIBDXFRW_BUILD_LONG_FUZZ=ON \
  -DLIBDXFRW_BUILD_DWG2DXF=OFF \
  -DLIBDXFRW_BUILD_DOC=OFF \
  -DLIBDXFRW_INSTALL_DEV=OFF
cmake --build /private/tmp/libdxfrw-cyber-long-asan-2026-12-04 \
  --target libdxfrw_long_fuzz_tests -j2
ctest --test-dir /private/tmp/libdxfrw-cyber-long-asan-2026-12-04 \
  -R '^libdxfrw_long_fuzz$' --output-on-failure --timeout 300
```

Toolchain: AppleClang 21.0.0.21000334, arm64-apple-darwin27.2.0; CMake 4.5.1; `RelWithDebInfo`; compiler flags `-fsanitize=address,undefined -fno-omit-frame-pointer`; executable linker flags `-fsanitize=address,undefined`. The build configured, the target linked, and the selected CTest returned zero. The build cache, executable, CTest log and exact source Git/worktree hashes are in the [machine-readable receipt](parser-security-long-campaign-asan-ubsan-2026-12-04.json).

The long lane generated 8,192 malformed in-memory vectors (up to 96 bytes), 65,536 ASCII DXF inputs (up to 1,024 bytes), and 16,384 version-prefixed DWG buffers (up to 512 bytes). These are deterministic generated inputs. Binary DXF fuzzing, corpus-guided mutation, physical page/decompression fuzzing and broader platform coverage remain open.
