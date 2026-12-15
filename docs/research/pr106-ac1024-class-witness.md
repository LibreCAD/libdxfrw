# AC1024 class table witness

The optional `libdxfrw_dwg_ac1024_class_source_witness` test compares nine
local AC1024 files (300 class records) with LibreDWG's JSON decoder. It checks
stream order, class number, DXF/C++/application names, proxy flags, instance
count, zombie flag, raw entity flag and both version fields. The report must
also be complete and every entry published. File hashes and expected counts
are pinned in `tests/dwg_class_witness.py`; the files are not redistributed.

Configure with `-DLIBDXFRW_AC1024_CLASS_WITNESS_DIR=/path/to/corpus` and,
if needed, `-DLIBDXFRW_CLASS_WITNESS_DWGREAD=/path/to/dwgread`. Build and
run CTest with `-R libdxfrw_dwg_ac1024_class_source_witness`. Missing
pins or a missing oracle fail the configured check.

The local files have no independently established producer provenance. This
comparison establishes class table agreement for these files only; it does
not qualify entity decoding, object graph closure or native CAD interoperability.

The companion layer witness compares all 36 LAYER records in the same files
by handle, including name, flags, indexed or RGB color, plot flag, lineweight,
owner, xref, linetype, plot style and material references. It uses
`libdxfrw_dwg_ac1024_layer_source_witness` and the same configuration.

The generated `libdxfrw_dwg_layer_file_roundtrip` control also checks default
and explicit layer flags, indexed color, RGB where supported, plot flag, lineweight and selected
handle roles across all six writer versions. When `dwgread` is available it
compares the complete scoped rows with LibreDWG and checks generated layer control
membership and linetype link closure. This is generated output
evidence, not native producer or document graph qualification.
