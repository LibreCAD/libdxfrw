# AC1015 legacy INSERT/ATTRIB cycle receipt

**Result:** the existing generated AC1015 staging test exercises both a valid first/middle/last ATTRIB endpoint chain and a self-linking first ATTRIB. The valid chain commits in link order. The self-cycle reaches the legacy first/last endpoint walk; the traversal is bounded by the staged ATTRIB count, then staging returns `Rejected` before publishing a compound INSERT. The test asserts `cyclicSink.inserts.empty()` and `validateState()`.

This is bounded refusal at an in-memory staging boundary, not a cycle-specific diagnostic. The test does not exercise serialized DWG bytes, a corrected same-reader retry, or independent-producer behavior.

ODA v5.4.1 [§20.4.2](https://www.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf#page=110) defines previous/next entity references as relative soft pointers. [§20.4.9](https://www.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf#page=115) defines R13-R2000 INSERT first/last ATTRIB soft-pointer roles and the SEQEND hard-owner role. The local specification PDF SHA-256 is `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`.

The existing CTest `libdxfrw_dwg_insert_staging_index` passed 1/1 under AddressSanitizer. Its CMake labels now identify this as a security, generated AC1015 graph-cycle/no-publication control. No new CTest was added; the frozen hosted inventory remains 1,504 tests, and the inventory/workflow contract checks passed. [JSON receipt](parser-security-ac1015-insert-attrib-cycle-2026-12-04.json) records source spans, hashes, commands and limitations.
