# P5.3 Release runtime comparison

The pre-P5.3 commit `7906bcb2ec35ebd85ab6ae7d4dfe78a902a0572d` was exported into `/private/tmp/pr106-runtime-7906/source` and built separately on the same macOS machine and toolchain as the final Release run. Both configurations used Unix Makefiles, CMake 4.5.1, `/usr/bin/cc` and `/usr/bin/c++` (Apple Clang 21), `Release` with `-O3 -DNDEBUG`, `LIBDXFRW_BUILD_TESTS=ON` and `LIBDXFRW_DEDUP_TEST_ADAPTER=ON`. Baseline configure and build:

```sh
cmake -S /private/tmp/pr106-runtime-7906/source -B /private/tmp/pr106-runtime-7906/build -G 'Unix Makefiles' -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=/usr/bin/cc -DCMAKE_CXX_COMPILER=/usr/bin/c++ -DLIBDXFRW_BUILD_TESTS=ON -DLIBDXFRW_DEDUP_TEST_ADAPTER=ON
cmake --build /private/tmp/pr106-runtime-7906/build -j 2
```

The clean build passed in 1,112.57 seconds. Generated registration comparison against the final Release build normalized source/build roots and passed all **1,490 commands and property sets**. The final run was built from `601a62bfe` and tested at `98b93c98`; its detailed provenance is in `metrics/p5-final-release-ctest-98b93c98.md`. The diff from `98b93c98` to `0598f3c491dbbb9fbf770484cb8d20b0a15302f2` changes only three metrics documents and source-release inventory / Automake `EXTRA_DIST`, not compiled code, CMake, or test inputs.

The baseline was run serially, with a separate temporary directory:

```sh
TMPDIR=/private/tmp/pr106-runtime-7906/tmp ctest --test-dir /private/tmp/pr106-runtime-7906/build -j 1 --output-on-failure --no-tests=error --output-junit /private/tmp/pr106-runtime-7906/ctest.junit.xml
```

All 1,490 names occurred in both JUnit captures. Baseline had 1,370 passes and **120 failures**, final had 1,383 passes and **107 failures**: 1,370 pass-to-pass, 107 fail-to-fail, and 13 fail-to-pass, with no final-only failure. Neither run recorded a timeout, skipped or not-run test. The 12 recovered historical failure names are listed in the final receipt. The thirteenth, `libdxfrw_security_ac1024_spatial_filter_point_count`, fails the independent generated-body prefix probe in this Release baseline and passes at final. This corresponds to the earlier Release one-ULP fixture-coordinate issue corrected by test-only `80f7dc31a`; its scope and negative control are in `metrics/p5-dwg-count-fixture-dedup-traceability.md`. Different outcomes may exercise different amounts of work, so their times are not equivalent workloads. The 107 final failures remain failures.

The full serial times were 1,518.27 s baseline and 1,516.05 s final. The largest pass-to-pass increases in the single full runs were partial-read disposition 31.607→32.180 s (+0.573), extended contract 14.726→15.142 s (+0.416), and CLI contract 8.808→9.102 s (+0.293). No same-outcome case increased by both more than one second and more than 20%; this is an investigative filter, not a threshold supplied by the plan. Among the final run's 1,440 explicit timeouts, the largest elapsed/timeout fraction was CLI contract, 9.102/25 s (36.4%). The Debug sanitizer MLINE registered timeout remains a separately documented issue; this non-sanitized Release run does not qualify it.

To investigate the three largest pass-to-pass increases, each selector was run three more times in both builds with a distinct TMPDIR per execution. Order alternated baseline/final, final/baseline, baseline/final; all 18 registered CTests passed. Numbers below are CTest seconds in pair order:

| Test | Baseline samples | Final samples | Baseline median | Final median |
|---|---|---|---:|---:|
| `dwg2dxf_cli_partial_read_disposition` | 33.1695, 32.1959, 31.7071 | 32.6851, 32.3316, 31.5642 | 32.1959 | 32.3316 |
| `dwg2dxf_cli_extended_contract` | 14.7100, 14.7769, 14.7262 | 14.8360, 14.6773, 14.8361 | 14.7262 | 14.8360 |
| `dwg2dxf_cli_contract` | 8.47026, 8.40626, 8.36716 | 8.36860, 8.33559, 8.31989 | 8.40626 | 8.33559 |

Partial-read and extended-contract paired deltas vary in both directions; CLI contract is faster in all three final samples. No material slowdown is established for these three tests by this small sample. Other tests have only one measurement per revision; machine load, caching, order, different checkout/build/TMPDIR paths and changed fixture behavior can influence results. This evidence does not prove literally zero slowdown for every individual test, nor does it replace sanitizer/platform qualification. The historical coverage run used instrumented `-O1`, so its timing data is not compared quantitatively with this Release run.

Temporary artifacts can disappear. Relevant SHA-256 hashes:

| Artifact | SHA-256 |
|---|---|
| baseline build log | `5c7cd7398c430bc5044206395245fdc9d994663cfe6fff0a63cf4dc91428db9f` |
| baseline CTest log | `ddd8dffe6b8b97b4a179e5b6e3d65b3374b9a81faf70653df10ec9ed560e1b70` |
| baseline JUnit | `ff202754f95e205a3b3ccfb27b7e84b6a935432dd06bb16b6375bbd6947e2382` |
| final JUnit | `c835b8e82f392e389cb745a6eea0a62f3b9ad1361eb6d8c60a685db7348ebc8d` |
| registration comparison log | `85845a7fcb7fc3ca1c35d1b8b6104881f7098e7e550b0bfaea59ba0ed0f56c9c` |
| paired timing log | `bd2fb905166aa02fb732127a738405dcb9204d8c4bfbe5c2a6e87883e59b951c` |
| paired timing driver | `426748d1580687f1d53a5378225e1ba64de03c89028b5ac67ae941af8520687f` |

Logs, paired individual JUnit captures, the driver and source archive are under `/private/tmp/pr106-runtime-7906/`. The paired driver uses `ctest -R '^<test-name>$' -j 1 --output-on-failure --no-tests=error --output-junit <individual-file>` and stops on a nonzero exit, skipped test or unexpected result.
