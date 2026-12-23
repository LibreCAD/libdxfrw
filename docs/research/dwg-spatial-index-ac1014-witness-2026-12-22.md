# AC1014 populated SPATIAL_INDEX witness

The [LibreDWG issue 1615](https://github.com/LibreDWG/libredwg/issues/1615)
attachment contains an AC1014 drawing with a 512-byte spatial tree. The
[receipt](dwg-spatial-index-ac1014-witness-2026-12-22.json) pins the uncompressed
SHA-256. The drawing is external and is not redistributed here.

The independent checker reads the physical frame, verifies its CRC, and
compares its data bits and common handle identities with the candidate's
same-version output. R14 writes the handles inline. The provisional tree walk has 27 nodes and 11 delta-coded entries. Their interpretation follows the
[unmerged LibreDWG investigation](https://github.com/LibreDWG/libredwg/pull/1616)
and remains provisional. ODA §20.4.95 describes the body after the timestamps
as opaque. LibreDWG independently resolves all 11 entries to the drawing’s 11 POINTs. This
check does not establish general tree semantics or cross-version authoring.

Download and decompress the attachment linked in the receipt, then configure
with `-DLIBDXFRW_SPATIAL_INDEX_WITNESS=/path/to/SPATIAL_INDEX.dwg`.
Optionally set `LIBDXFRW_SPATIAL_INDEX_DWGREAD` to the LibreDWG executable to
check entity identities. Build `libdxfrw_dwg_spatial_index_oracle_dump` and run
`ctest -R libdxfrw_dwg_spatial_index_public_witness --output-on-failure`.
The checker also runs directly with `--source` and `--probe` paths.
