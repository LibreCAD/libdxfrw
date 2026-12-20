# VIEW and VPORT source fields

Four hash-pinned ACadSharp files, AC1021 through AC1032, each contain one
VIEW and one VPORT. The optional `libdxfrw_dwg_view_table_source_witness` test
compares their names, handles, owners, center, target, direction, dimensions,
lens, clipping, twist, view flags and render mode with LibreDWG JSON.
The DWG hashes are pinned in [the shared manifest](../../tests/acadsharp_witness.py).

The comparison converts the stored four-bit view mode to the DXF-facing
flags defined by ODA §§20.4.60 and 20.4.64. Twist is compared in degrees.
The four files share the same view values. This evidence covers selected
decoded fields. Other fields and graph closure remain open.

The optional `libdxfrw_dwg_view_native_witness` writes named VIEW and VPORT
records in six versions, then checks their selected fields and identities
against the source and LibreDWG before and after ODA resave. The writer
uses typed null handles for view resources and extension dictionaries.
The test is enabled by `LIBDXFRW_ENABLE_ODA_UCS_WITNESS` and uses its ODA
converter and LibreDWG settings. The witness also checks a caller-supplied `*ACTIVE` viewport, nondefault
UCS geometry and distinct base and named UCS links against the reader and
LibreDWG. Other resource fields and graph closure remain unqualified.

Configure `LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR` with the pinned DWG/DXF
pairs and make `dwgread` available. Run
`ctest --test-dir build -R '^libdxfrw_dwg_view_table_source_witness$' --output-on-failure`.
