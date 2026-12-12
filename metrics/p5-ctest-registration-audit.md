# P5 CTest registration baseline

The saved `p5-coverage-ctest-registrations.txt.gz` captures the CMake-generated CTest registrations from the earlier P5 coverage build at `/private/tmp/libdxfrw-pr106-p5-coverage`. Its SHA-256 is `34c20d3a7c60c78a2d3204ff402828d608dc706727ce8bdf152353cdc34db5e6`. The source `CTestTestfile.cmake` files had SHA-256 `0b02572ed76cc203cea2ed20d97fb7c297c94ee2998e57dc58cce0e701e9535d` (root) and `36a5376fe0587ac3f874017dedb5ac24db9ec89a29879596ff5ca95a9242312e` (tests). The original generated files are temporary; the normalized snapshot is tracked.

This is the same earlier coverage build whose 119 failures are preserved in `p5-coverage-baseline-failures.txt`. Its relationship to the later `7906bcb2e` full-run result is the plan's historical comparison, not a recovered `7906bcb2e` registration file. The baseline configuration used Ninja, Apple Clang `/usr/bin/clang++`, Release, `LIBDXFRW_BUILD_TESTS=ON`, `LIBDXFRW_DEDUP_TEST_ADAPTER=ON`, and `-O1 -DNDEBUG -fprofile-instr-generate -fcoverage-mapping` for Release C++ flags. No optional sample directories were populated.

At worktree head `dd1be6c5f`, a fresh build was configured with matching compiler, generator, options and flags. The comparison below matched **1,490 ordered test commands and 1,490 property sets**, including `_CMAKE_TEST_BUILD_DEPENDS`, labels and timeouts. It covers the 17 names for which the earlier baseline JSON omitted a command while the current JSON had one; the original baseline JSON had 446 missing commands in total. Comparison reads generated CTest registration text, so it does not require the test executables to exist. Build and source root paths are normalized; `_BACKTRACE_TRIPLES` is excluded because it records CMake registration provenance rather than runtime test behavior. No other command or property text is ignored.

```sh
cmake -S . -B /private/tmp/pr106-ctest-comparable-dd1 -G Ninja \
  -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=/usr/bin/clang -DCMAKE_CXX_COMPILER=/usr/bin/clang++ \
  '-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG -fprofile-instr-generate -fcoverage-mapping' \
  -DLIBDXFRW_BUILD_TESTS=ON -DLIBDXFRW_DEDUP_TEST_ADAPTER=ON
python3 tools/compare_ctest_registrations.py \
  --build /private/tmp/pr106-ctest-comparable-dd1 \
  --baseline metrics/p5-coverage-ctest-registrations.txt.gz
```

Two independent negative controls altered the saved snapshot in a temporary copy: changing one timeout and changing one command argument each produced exit 1 from the comparator. The unmodified snapshot compared successfully; `python3 -m py_compile` also passed. This is evidence about generated registration text at the specified configuration and head, not evidence that executables built, that tests passed, or that another platform/configuration is equivalent. Repeat the comparison at the proposed final head and run the separate final CTest failure-set comparison.
