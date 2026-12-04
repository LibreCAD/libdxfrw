# AC1021 section-map page-extent receipt

**Result:** the generated AC1021 DWG control reaches the production section-map parser with an in-range page and valid checksums. Increasing one page's decoded uncompressed extent by one byte beyond its declared section produces a `SectionMap/PageRange` diagnostic, publishes no section descriptors or public callbacks, and permits corrected full-file retry on the same readers under AddressSanitizer.

ODA v5.4.1 describes the R2007 page-map and section-map roles in [§5.1](https://www.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf#page=36) and the section-map fields, including each page's uncompressed size, in [§5.5](https://www.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf#page=41). The tested bound is the reader's safety invariant that a page's uncompressed extent cannot exceed the declared section size; it is not a claimed format maximum.

The test generates a complete local AC1021 file containing a LINE, changes only the decoded section-map page uncompressed-size field, re-encodes the system page, and reseals checksums. It confirms the exact `PageRange` diagnostic without CRC failures, no descriptor publication, no header/LINE callbacks on malformed input, and corrected retry through both the same page reader and the same public `dwgRW` reader. CTest: `libdxfrw_dwg_r2007_section_map_page_extent`, labeled `security`, `AC1021`, `section-map`, `truncation`, and `retry`; passed 1/1 under AddressSanitizer.

This qualifies only the generated AC1021 section-map extent path. It does not qualify independent-producer input, AC1021 physical data-page compression/truncation, or R2004+ page profiles. The parser implementation and test body were already present at the tested revision; this slice registers the existing control in the security test lane and records its bounded profile.

The exact parser and test source revisions, span digests, commands and limits are recorded in the [JSON receipt](parser-security-ac1021-section-map-page-extent-2026-12-04.json).
