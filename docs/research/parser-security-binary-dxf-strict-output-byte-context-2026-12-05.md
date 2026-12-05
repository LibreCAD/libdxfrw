# Binary DXF strict-output byte-context receipt

**Slice:** `SEC.4.binary-dxf-strict-output-byte-context-after-dictionary-and-xrecord.byte-context`
**Profile:** generated AC1027 DICTIONARY and XRECORD records, written as ASCII and Binary DXF
**Result:** complete for strict-output framing and typed staged-body proof of DICTIONARY groups 280/281 and XRECORD groups 280–289

## Change

The physical `RecordCursor` now tracks the active record type so its Binary DXF first pass consumes one byte for DICTIONARY 280/281 and XRECORD 280–289. The independent converter-side cursor uses the same record-scoped widths. Body-only typed decoding restores context for DICTIONARY and XRECORD records, whose group-0 record name is outside the body span. This keeps physical framing, shape checks and typed proof aligned with the production reader/writer.

The strict owner-graph fixture now exports and rereads DICTIONARY hard-owner/cloning flags and XRECORD application values 280=165 and 281=90 in both ASCII and Binary DXF. It asserts the typed values after readback.

## Verification

Regular build and CTests:

- `cmake --build build-gcc --target libdxfrw_dwg2dxf_adapter_tests -j2`
- `ctest --test-dir build-gcc -R '^libdxfrw_extension_dictionary_owner_graphs$|^libdxfrw_security_binary_dxf_dictionary_byte_280_281_cli_output$|^libdxfrw_whole_source_capture$' --output-on-failure` — **3/3 passed**.

ASan/UBSan build and CTests:

- `cmake --build build-asan-custom --target libdxfrw_dwg2dxf_adapter_tests -j2`
- `ctest --test-dir build-asan-custom -R '^libdxfrw_extension_dictionary_owner_graphs$|^libdxfrw_security_binary_dxf_dictionary_byte_280_281_cli_output$|^libdxfrw_whole_source_capture$' --output-on-failure` — **3/3 passed**.

`git diff --check` passed.

## Limits

This verifies generated AC1027 DICTIONARY and XRECORD output with the strict staged-output proof, plus typed readback. It does not establish independent producer interoperability, other group-280–289 record grammars, DWG wire behavior, or graph closure for unrelated object families. The strict owner-graph CTest was already in the frozen manifest; no CTest registration changed.
