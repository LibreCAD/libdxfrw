# AC1021 XRECORD-owned dictionary cycle receipt

**Slice:** `SEC.4.ac1021-xrecord-owned-dictionary-cycle.output-retry`
**Profile:** generated AC1021 mixed DICTIONARY/XRECORD graph, ASCII and Binary DXF
**Result:** complete for the exact adapter-level cycle profile

## Controls

The registered extension graph adapter test starts from its valid mixed graph, then makes XRECORD `0x202` point back to its owning DICTIONARY `0x201` through `xDictHandle`. With node and edge caps set to 100, export rejects the cycle as `InvalidGraph`; both work counters stay within their caps and an existing destination sentinel remains byte-identical.

The test restores the XRECORD's original extension-dictionary handle and retries through the same adapter. Export succeeds, examines the valid graph's exact eight-edge boundary, and replaces the sentinel. Typed readback preserves dictionary callbacks `0x201`, `0x203`, XRECORD callbacks `0x204`, `0x202`, and their tested dictionary-entry, parent and extension-dictionary handles. The registered CTest runs this adapter control for ASCII and Binary DXF.

The CTest's separate CLI checks still cover the prior dictionary-entry cycle profile. This receipt does not attribute CLI coverage to the XRECORD-owned cycle.

## Verification

- Regular: `cmake --build build-gcc --target libdxfrw_dwg2dxf_adapter_tests -j2`; `build-gcc/tests/libdxfrw_dwg2dxf_adapter_tests --extension-graph-limits`; `ctest --test-dir build-gcc -R '^libdxfrw_extension_graph_limits$' --output-on-failure` — **passed**.
- ASan/UBSan: `cmake --build build-asan-custom --target libdxfrw_dwg2dxf_adapter_tests -j2`; `ctest --test-dir build-asan-custom -R '^libdxfrw_extension_graph_limits$' --output-on-failure` — **passed**.
- The CTest is already registered and covered by the frozen 1,550-test inventory; this slice adds assertions to the existing adapter mode without adding a test name.
- `git diff --check` passed.

## Limits

This qualifies a generated AC1021 XRECORD-owned cycle and the selected adapter export/readback path. It does not establish independent-producer interoperability, CLI behavior for this exact cycle shape, other graph-cycle owners, DWG cycle handling, or native application behavior.
