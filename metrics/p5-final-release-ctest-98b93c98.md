# Final Release CTest comparison at 98b93c98

The complete serial Release CTest run at `98b93c98e6fc0a96c5f14cc1c0e50301a63b9e53` executed 1,490 tests: 1,383 passed and **107 failed** (CTest exit 8, 1,516.05 seconds). JUnit reports no skipped or disabled tests; the log reports no timeout or not-run result. These 107 failures remain failures, not passing coverage.

A set comparison against `metrics/p5-coverage-baseline-failures.txt` gives exactly 107 unchanged failed names, **zero new failed names**, and 12 formerly failing names that passed. The matching JUnit cases are all present and run. The recovered names are:

- `dwg2dxf_acds_opaque_proxy_codec_readback`
- `dwg2dxf_dynamic_block_visibility_grip`
- `dwg2dxf_generated_selected_associative_networks_output`
- `dwg2dxf_raw_dxf_object_list_node_accounting`
- `dxf_hatch_derived_pixel_size_presence`
- `libdxfrw_dictionary_default_objects_allocation_retry`
- `libdxfrw_dictionary_with_default_writer`
- `libdxfrw_dxf_binary_group_width_guard`
- `libdxfrw_dxf_dictionary_late_hardowner`
- `libdxfrw_dxf_hex_cxx17`
- `libdxfrw_dxf_primitive_subtype_dispatch`
- `libdxfrw_legacy_attdef_scope_join`

The recovery of the proxy codec, selected associative networks and raw MATERIAL accounting was documented in the earlier P5 checkpoints and `metrics/p5-acds-source-name-dedup-traceability.md` / `metrics/p5-material-node-accounting-validation.md`. The other nine are the separately documented fixture/test corrections. The full-run set comparison corroborates those results at this head; it does not establish their interoperability or prove that the remaining failures share the same cause as before.

The preserved baseline names came from the earlier coverage build's `LastTestsFailed.log`; its 119 names matched the failure section of its `CTestCostData.txt` with 1,490 rows. The plan's statement that a later `7906bcb2e` run had the same set relies on the recorded comparison: that later run's original log was not recovered. The earlier baseline used a Ninja Apple Clang Release coverage configuration with `-O1 -DNDEBUG -fprofile-instr-generate -fcoverage-mapping`. This full run used Unix Makefiles, Apple clang 21 `/usr/bin/c++`, Release `-O3 -DNDEBUG`, `LIBDXFRW_BUILD_TESTS=ON` and `LIBDXFRW_DEDUP_TEST_ADAPTER=ON`. The result is therefore a named-failure comparison across differing optimization/instrumentation configurations, not a same-binary equivalence claim.

The shared build was first cleaned and rebuilt completely with:

```sh
cmake --build build --target clean
cmake --build build -j 2
ctest --test-dir build -j 1 --output-on-failure --no-tests=error \
  --output-junit /private/tmp/pr106-final-601a62bfe/ctest-release.junit.xml
```

The clean build started at source commit `601a62bfe7f2ef201651518ae8bd6bdd3e9dfce0`. Before and after CTest, HEAD was `98b93c98e6fc0a96c5f14cc1c0e50301a63b9e53`. The intervening changes were metrics text and source-release inventory / Automake `EXTRA_DIST` entries only, with no compiled source, CMake, or test-registration changes. A fresh separate configuration matching the earlier coverage build ran `tools/compare_ctest_registrations.py` at `98b93c98` and matched all 1,490 commands and property sets. The earlier interrupted mixed-source build was discarded via the clean; it is not the build reported here.

The temporary evidence directory is `/private/tmp/pr106-final-601a62bfe/`; it may disappear. SHA-256 values:

| Artifact | SHA-256 |
|---|---|
| clean build log | `db7c69fa132b91851f0f27d7801c774bb567a2353233b7d68bfa73a6e6d6a0fd` |
| matching-config registration comparison log | `85845a7fcb7fc3ca1c35d1b8b6104881f7098e7e550b0bfaea59ba0ed0f56c9c` |
| full CTest stdout | `8d5e6268290f5a156e192c6454cc39359e03a2c5668a0b91a52cdb199c582267` |
| JUnit | `c835b8e82f392e389cb745a6eea0a62f3b9ad1361eb6d8c60a685db7348ebc8d` |
| full `LastTest.log` | `85662ecee577d0d9dc9f2a3026a1206658054b6700046b90623d5b15e7fbee64` |
| final `LastTestsFailed.log` | `4e7faa2499d48d0b3263ea16de1883f27f81dc8f33adc77045c516a710a92f54` |
| failed-name set comparison | `7eda2c3d38f07e8f6d25f7703e2a3364983ab5167bb1219aa200eebb0a25a637` |
| run metadata with HEAD before/after | `f82af3ab9cb7b2d20dbb43202c15c8a7c5a5684a63f7a901bc929ccd2f4554b8` |

The preserved historical `LastTestsFailed.log` and `CTestCostData.txt` hashes are `4d0c0b5ea3935c459508a464e2f1efb348fe8499c2e5ba63d924f67d321c8779` and `3d4ecd7357aea68d527041ae97e8d75a780a55c3c688ae8d4fad92f3e82c784f` respectively; both are also recorded in `metrics/p5-coverage-baseline-failures.txt`.

## Optimized sanitizer timeout gates

A separate clean local Release build with `-O3 -DNDEBUG`, `-fsanitize=address,undefined -fno-omit-frame-pointer` and sanitizer linker flags used code, CMake and test inputs identical to `98b93c98`; its documentation-only revision overlays are recorded in the work session. Each registered CTest ran sequentially with a dedicated temporary directory and its unchanged timeout. All three passed with no sanitizer error markers in their JUnit captures:

| Registered CTest | Duration | Existing timeout | CTest log SHA-256 |
|---|---:|---:|---|
| `libdxfrw_mline_ltype_appid_xdata` | 23.57 s | 60 s | `cf1bf996b49bd2c0d839670c257529e4c35e072a3414f696078b3cdd2096c636` |
| `libdxfrw_mline_style_body_transactions` | 21.76 s | 60 s | `ff293862543fc0200953927dc159eac764468ee70470224107efaba5d255e09f` |
| `libdxfrw_mline_retarget_removal_projection` | 49.92 s | 90 s | `039e64a3a89d52ceaece7e20d3d64f4926ca83cca29e982c25d3edb310f25ac2` |

Logs and JUnit captures are `/private/tmp/pr106-final-sanitize-<test-name>.log` and `.xml`; the isolated build is `/private/tmp/pr106-final-sanitize-3d`. These temporary artifacts may disappear. This is optimized sanitizer evidence, not a final-head Debug ASan run; earlier registered Debug timeouts remain separately documented.

The isolated sanitizer commands were:

```sh
cmake -S /private/tmp/pr106-final-fast-601-src -B /private/tmp/pr106-final-sanitize-3d -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined' -DLIBDXFRW_BUILD_TESTS=ON -DLIBDXFRW_BUILD_DWG2DXF=ON
cmake --build /private/tmp/pr106-final-sanitize-3d --target libdxfrw_dxf_fixture_tests -j 2
TMPDIR=/private/tmp/pr106-final-sanitize-3d-tmp ctest --test-dir /private/tmp/pr106-final-sanitize-3d -R '^libdxfrw_mline_ltype_appid_xdata$' --output-on-failure --output-junit /private/tmp/pr106-final-sanitize-libdxfrw_mline_ltype_appid_xdata.xml
TMPDIR=/private/tmp/pr106-final-sanitize-3d-tmp ctest --test-dir /private/tmp/pr106-final-sanitize-3d -R '^libdxfrw_mline_style_body_transactions$' --output-on-failure --output-junit /private/tmp/pr106-final-sanitize-libdxfrw_mline_style_body_transactions.xml
TMPDIR=/private/tmp/pr106-final-sanitize-3d-tmp ctest --test-dir /private/tmp/pr106-final-sanitize-3d -R '^libdxfrw_mline_retarget_removal_projection$' --output-on-failure --output-junit /private/tmp/pr106-final-sanitize-libdxfrw_mline_retarget_removal_projection.xml
```

The source archive began at `601a62bfe` and the exact documentation/inventory changes through `98b93c98` were overlaid; the compiled code, CMake and test inputs are identical.
