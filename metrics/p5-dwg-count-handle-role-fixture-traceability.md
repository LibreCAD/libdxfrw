# DWG count-security handle fixture consolidation

Baseline: `f2273f244c2edc8e16bb48018588809913cf2670`. The shared test-only
`dwgCountReferenceFixture::makeReference` replaces the repeated narrow-handle
construction while retaining the existing `reference` wrappers and call sites.
It accepts the zero-value role explicitly because the original fixtures had
different policies. The loop still calculates the number of nonzero bytes and
sets both `ref` and `ref64`; explicit zero initialization of `size` matches
its default member initialization in `dwgHandle`.

| Original fixture | Zero-value role supplied | Retained registered tests |
| --- | --- | --- |
| BLOCK_RECORD and GROUP, `tests/support/dwg_count_security_fixture.h` | `0u` | `libdxfrw_security_ac1024_block_record_owned_count`, `block_record_insert_count`, `block_record_preview_size`, `block_record_reactor_count`, `group_handle_count` (the latter four use the same `libdxfrw_security_ac1024_` prefix) |
| IDBUFFER | `DRW::DwgNullReference` | `libdxfrw_security_ac1024_idbuffer_object_id_count` |
| GEODATA | `DRW::DwgNullReference` | `libdxfrw_security_ac1024_geodata_face_count`, `libdxfrw_security_ac1024_geodata_point_count` |
| FIELD | supplied `role` | `libdxfrw_security_ac1021_field_handle_counts` |
| CELLSTYLEMAP | supplied `role` | `libdxfrw_security_ac1021_cell_style_map_count` |

The existing generated profiles, limit and rejection checks, independent probes,
reset and retry checks and their order remain in place. GROUP and FIELD each
add a direct zero-reference assertion for a non-null requested role: GROUP
requires normalization to null, FIELD requires retention. Both assert zero
size, `ref` and `ref64` as well. No parser or production writer was mutated.

A scoped scan using `tools/metrics.py`'s 10-line normalized duplicate algorithm
covers the five edited fixture sources, the original shared count header, and
the new helper header. It reports 32 duplicated of 1,200 normalized lines at
the baseline and 23 of 1,196 after the change, including the new assertions.
This is a scoped measurement, not a claim about the whole test suite.

## Isolated fixture negative controls

In `/private/tmp/pr106-mline-fixture-dedup`, the ten registered tests passed
before the change. Three separate temporary edits to the new fixture helper
were built with both affected test objects explicitly removed first. Each CTest
run returned failure as expected:

* Replacing `result.ref = value` with `result.ref = value == 0u ? 0u : value + 1u`
  caused GROUP's independent member-run probe and FIELD's valid-reference
  control to fail.
* Replacing the policy with `(void)zeroRole; result.code = role;` made GROUP's
  new normalized-zero assertion fail while FIELD passed.
* Replacing it with `(void)zeroRole; result.code = value == 0u ? 0u : role;`
  made FIELD's new retained-zero assertion fail while GROUP passed.

The helper was restored exactly, the GROUP and FIELD objects were removed and
rebuilt, and both tests passed. The complete ten-test isolated control then
passed. These probes demonstrate sensitivity to the two selected fixture
properties, not independent DWG wire-format proof or exhaustive mutation
coverage. The temporary mutation never touched parser code.

Local logs (SHA-256, useful while the temporary directory exists):

* Baseline ten tests: `5e5beb2422a9229379a9e2dcaa595305763035942a430a64b4ba99c252990f36`.
* Nonzero reference mutation: `931916a5eb30e8510d76c559e01c93921ec71132c9afafe98fd6f0289878502e`.
* Forced role retention: `04c99571c485d90e29d1d012699e01cfc5730f09adf48e00afc2f78e36de3ea0`.
* Forced null normalization: `6312b983367e9ba84427b5c61b77c5c0c3528e6833c490214cd78d5f6b440528`.
* Restored GROUP and FIELD controls: `2c4d434428b0dba4ae180acdae72fd103e2a659f1a8892476db71bc236481661`.
* Restored ten-test control: `7419eb061fda22f626f3c9f8acb2637022ecdf9cb26e661613a8da0564cc3c41`.

The shared worktree build ran the same ten registered tests sequentially after
building the six corresponding executables. Normal passed 10/10 in 2.04 s;
ASAN passed 10/10 in 32.54 s. The respective local log SHA-256 values are
`d8cd75349abacbc2509b0b7de49c4cd068b63056cae91e35f05ffbfddba7b0f2`
and `af281f73de4523041abbe7ff0560354cf2a0095ed18660ecdf148ebd52059f70`.
The tests are generated in-memory controls; they do not qualify real DWG
producer files or all possible handle roles.
