# AC1021 standalone TABLECONTENT row-count security receipt

**Result:** the generated AC1021 standalone `TABLECONTENT` parses with complete semantics at one row. The test changes only the BL row count from 1 to 10001, preserves every body bit after that field, and recomputes the enclosing object-data end boundary to account for the longer encoded count. The parser refuses before retaining repeat data, clears its state, and accepts the corrected object on the same parser instance.

The valid object body and handles come from `DRW_TableContentObject::encodeDwg`; the test assembles the AC1021 object envelope and string-stream footer. ODA v5.4.1 §20.4.97 identifies the standalone object in R21 and specifies the row count as BL group code 91. ODA does not define the implementation's 10,000-row resource cap; the cap is a local safety limit. :codex-file-citation{path="/Users/dli/doc/dwg/OpenDesign_Specification_for_.dwg_files (1).pdf" purpose="source"}

The assertion runs inside the existing `libdxfrw_persistent_manager_prefix_dispatch` CTest. AppleClang 21.0.0.21000334, CMake 4.5.1, Debug and AddressSanitizer: the focused CTest passed 1/1 in 1.00 second with no sanitizer report. The clean-snapshot qualification inventory passed with 1,505 tests, and the qualification workflow contract passed. No CTest was added and no production parser source changed.

The object is locally generated from the library encoder, not an independent CAD producer. The test calls `DRW_TableContentObject::parseDwg` directly; it does not qualify whole-file import or another producer's AC1021 profile. Only the standalone row-count guard is covered. Exact source blobs, commands and scope limits are in the [JSON receipt](parser-security-ac1021-tablecontent-row-count-2026-12-05.json).
