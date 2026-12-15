# MATERIAL raw-node accounting test correction

## Scope

`dwg2dxf_raw_dxf_object_list_node_accounting` checks the retained-byte count for 15 raw callback profiles. The first three profiles passed, but the former assertion expected one raw-object list-node estimate for MATERIAL. Since `d744e408d` added the immutable MATERIAL source baseline for three-way body reconciliation, the MATERIAL receipt and lifetime allowance conservatively reserve two such estimates plus `8 * sizeof(void*)` for baseline/map overhead. See `dx_data.h`'s immutable-baseline and lifetime-allowance comments and the MATERIAL callback. The allowance is a logical budget, not a measurement of actual heap use.

The test-only correction changes only MATERIAL's expected charge to `2 * single + 8 * sizeof(void*)`; the other 14 expected values and their ordering are unchanged. It retains the exact comparison, and adds no parser or production behavior change. The fixture uses the first import generation, for which this callback attempts to retain an immutable baseline.

## Same-library scratch controls

A scratch program copied `rawDxfObjectListNodeCaptureAccounting` from the retained test body and linked it against the same copied normal adapter object and static libraries. On the local 64-bit build, the former assertion exited 1 at MATERIAL: one estimate is 129 bytes and the callback records 322, equal to `2 * 129 + 8 * 8`. Changing only that expectation made all 15 profiles pass, reaching the 11 profiles that the earlier failure skipped. The clean run was repeated with identical output.

For an isolated negative control, a copied adapter source (not the tracked source) changed only the MATERIAL receipt increment from `2 * estimatedBytes + 8 * sizeof(void*)` to `2 * estimatedBytes + 6 * sizeof(void*)`. The corrected scratch assertion rejected the resulting 306-byte charge instead of the required 322 bytes and exited 1. The copied production source was used only in `/private/tmp/pr106-material-accounting-mutant`; no parser or reader was changed. Running the unmodified adapter again restored the 15-profile pass. An additional expectation-only check that omitted list links also failed on MATERIAL; this is not a substitute for the callback-side negative control.

The original-failure and restored-pass scratch logs have SHA-256 `ff92f4048a7ff8d74922945e63ff48169d1910276760afde3cfa3f3f9267c18c` and `30fad9e6a9f40003efd920da535cc77a0970d797d5bb39afe13b732b40985b39`; the callback-mutant log is `e37aed96d440fafc285309c83d294c739df38b28f204bdb27ac6f249e74caa0f`. These temporary artifacts may disappear. Their values are platform-specific; the checked expression uses `sizeof` rather than hardcoded byte counts.

## Registered test status

The corrected registered `dwg2dxf_raw_dxf_object_list_node_accounting` CTest passes in the local Release build (0.25 s) and Debug ASan/UBSan build (2.15 s). The scratch mutation proves sensitivity to the selected receipt undercount only, not every allocation path or independent interoperability.
