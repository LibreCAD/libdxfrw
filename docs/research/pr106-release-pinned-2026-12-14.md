# PR 106 Release comparison

Candidate: 1a07f407413ae053396b80080a46ac69a2e0c466

Release configure and build:

    cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
      -DLIBDXFRW_BUILD_TESTS=ON -DLIBDXFRW_BUILD_DWG2DXF=ON \
      -DLIBDXFRW_DWG_SOURCE_FIXTURE_DIR=/path/to/pinned/drawings
    cmake --build build -j8
    ctest --test-dir build -j8 --output-on-failure --output-junit release.xml

The directory must contain title_block-iso.dwg (SHA-256
b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2)
and lineweights.dwg (SHA-256
ad2656f141675aeda06ede347f8921516700b60a0f5ba17af042419be5397b4d).
A mismatched file is rejected at configure time.

The run completed 1,494 tests with zero failures, skips or disabled tests
in 280 seconds on macOS. Compared by name with the pinned 1,490-case
baseline, all 107 failed cases passed, no baseline names were missing,
and four new cases passed. The five source-specific tests used the pinned
local drawings. A checkout without these drawings still fails those tests;
their distributable equivalents and a clean archive run remain open.
This receipt does not establish the completeness or structural gates.

## Integrated table and header candidate

At ea61d41de2454514a4055ac494ba51ac357bb636, the same pinned Release
configuration passed 1,494/1,494 tests in 271.46 seconds. All 28 committed
golden cells also matched. This includes the table section split and header
time and dimension projections. The private fixture dependency remains open.

## Distributable source controls

At 0de8383ef, the default source tests generate an AC1024 document with
dictionary, sort table, block preview and layer control evidence. The
original producer tests are separately registered when the pinned
directory is configured. All six generated/setup and five producer
checks passed. The clean default full suite is running.

## Clean default Release result

At 0de8383ef, the default configuration passed 1,495/1,495 in 272.43
seconds without private inputs, skips or disabled tests. The separate
producer lane passed its five checks. The dynamic block refactor at
f28d8aac1 passed its build, 17 focused tests and all 28 committed
golden cells; its integrated run is in progress.
