# AC1032 TABLESTYLE border-count security receipt

**Result:** the generated AC1032 TABLESTYLE cell style with six border entries parses. Changing only its declared BL border count from 6 to 7 causes the parser to refuse at the documented count guard, before reserving or walking entries. The parser clears its common and TABLESTYLE cell-style state, then accepts the corrected six-border object on the same instance.

ODA v5.4.1 §20.4.101.4, printed page 245, defines the border count as BL group 94 and gives the range 0–6. The 6→7 mutation has the same BL field width; the test compares every source bit and proves no bit outside that count field changed. Both generated objects retain the same six minimal border records, so the mutation isolates the declared count.

The control runs through `DRW_TableStyle::parseDwg` directly with locally generated AC1032 object bytes. It does not test object-type dispatch or a complete DWG file. The six empty edge-flag entries are a parser-accepted structural vector and do not establish external producer behavior.

The existing CTest `libdxfrw_security_ac1032_table_style_count` also covers the prior 100,001 cell-style count guard. Its name was retained to preserve the 1,504-test inventory; the CMake labels now include `AC1032` and `border-count`.

Validation used Apple clang 21.0.0, CMake 4.5.1, Debug, AddressSanitizer, and `-fsanitize=address -fno-omit-frame-pointer`. The focused CTest passed 1/1 in 1.80 seconds with no sanitizer report. The inventory and workflow-contract checks passed.

No production parser source changed. The exact source blobs, ODA PDF hash, build commands and scope limits are recorded in the [JSON receipt](parser-security-ac1032-tablestyle-border-count-2026-12-04.json).
