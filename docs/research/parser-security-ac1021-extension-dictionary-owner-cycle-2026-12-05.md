# AC1021 extension-dictionary owner-cycle receipt

**Slice:** `SEC.4.ac1021-extension-dictionary-owner-cycle.output-retry`
**Profile:** generated AC1021 extension-dictionary owner graph, ASCII and Binary DXF
**Result:** complete for the exact owner-cycle profile and registered adapter/CLI boundary

## Controls

The adapter fixture builds a valid two-dictionary owner chain, then adds a dictionary entry from the second dictionary back to the first. With graph caps set to 100 nodes and edges, the cycle is rejected as `InvalidGraph`; observed node and edge work stays within the caps, and a preexisting destination sentinel remains byte-identical. The same adapter then exports a corrected acyclic two-dictionary chain. The emitted file reimports with dictionary handles `0x201` and `0x202` in the expected order.

The existing `libdxfrw_extension_graph_limits` CTest also invokes the adapter's resource/cycle mode and generates ASCII and Binary cycle files for the real `dwg2dxf` executable. Both CLI conversions fail with the graph diagnostic and preserve their destination sentinels.

## Verification

- Regular: `cmake --build build-gcc --target libdxfrw_dwg2dxf_adapter_tests -j2`; direct `--extension-graph-limits`; `ctest --test-dir build-gcc -R '^libdxfrw_extension_graph_limits$' --output-on-failure` — **passed**.
- ASan/UBSan: `cmake --build build-asan-custom --target libdxfrw_dwg2dxf_adapter_tests -j2`; `ctest --test-dir build-asan-custom -R '^libdxfrw_extension_graph_limits$' --output-on-failure` — **passed**.
- The CTest was already present in the frozen 1,550-test inventory; this slice changes its adapter assertions and does not add a test name.
- `git diff --check` passed.

## Limits

This qualifies a generated AC1021 DXF owner-cycle and its adapter/CLI behavior. It does not establish producer interoperability or close other DXF/DWG reference graphs, cycle roles, callback models, or native application behavior. The earlier SAB 21800 and AC1015 cycle receipts remain separate profiles.
