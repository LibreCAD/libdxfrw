# C++14 compatibility and ABI experiment

These are research programs, not a supported API. They compare a local older installed provider, a current installed shared library and a narrow, separate C ABI sidecar. The sidecar handles one ASCII AC1015 LINE and ignores other entities. It is not a replacement for `DRW_Interface`, an ABI shim for existing C++ binaries, or a C++14 build of libdxfrw.

The selected macOS experiment needs AppleClang, Rosetta, CMake, Git history containing `d2fd96b9ebe07660a9bfbbd33124eb34aad07ca2`, the exact locally installed old archive and headers, and Python with ezdxf 1.4.5. The script refuses an old archive with a different hash or headers that differ from that source commit. Its output directory must not exist. It records the current shared library's global symbols and hash before and after the sidecar experiment and checks that the sidecar exports only the two selected C functions.

For the recorded run the current source was `2d14932b0b65b068b56008e667ae46296a69f349`, source-equivalent for `src`, `dwg2dxf`, CMake and source manifests to `6b0494ec0727856a047b9dfec884cc22d71c3c44`. Rebuild and install the current C++17 shared library in an isolated directory before running:

```sh
cmake -S . -B /private/tmp/libdxfrw-cxx14-facade-build \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_SHARED_LIBS=ON \
  -DLIBDXFRW_BUILD_TESTS=OFF -DLIBDXFRW_BUILD_DOC=OFF \
  -DLIBDXFRW_BUILD_DWG2DXF=OFF -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/private/tmp/libdxfrw-cxx14-facade-install
cmake --build /private/tmp/libdxfrw-cxx14-facade-build -j 4
cmake --install /private/tmp/libdxfrw-cxx14-facade-build

tools/research/cxx14_abi_probe/run_macos.sh \
  /usr/local /private/tmp/libdxfrw-cxx14-facade-install \
  /private/tmp/libdxfrw-cxx14-abi-new-run \
  /private/tmp/libdxfrw-ezdxf-venv-20261128/bin/python
```

The old `/usr/local` archive's provenance is not established by matching headers or its pkg-config version string. The script compiles an old-header consumer as x86_64 C++14 and runs it under Rosetta, then compiles the same source against current arm64 headers: strict C++14 fails and C++17 succeeds. A newly written C++14 consumer of the sidecar writes and reopens the same LINE through the current C++17 shared library; ezdxf checks all three output drawings. The sidecar must itself use C++17 to include the current public headers. No old C++ binary is loaded against the new library.

The companion GCC experiment is separate and does not use libdxfrw. It requires a GCC toolchain with libstdc++ experimental headers and `nm`/`c++filt`:

```sh
tools/research/cxx14_abi_probe/run_gcc_type_probe.sh \
  /opt/homebrew/bin/g++-16 /private/tmp/libdxfrw-cxx14-abi-gcc-new-run
```

For the recorded GCC 16.2 run, strict C++14 does not expose `std::string_view`; experimental and standard view parameters have different mangled names. `experimental::optional<uint64_t>` and `std::optional<uint64_t>` happen to share size/alignment on this toolchain but differ in type and trivial-copyability. These observations are not portable ABI guarantees.
