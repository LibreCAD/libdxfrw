# VIEW and VPORT source fields

Four hash-pinned ACadSharp files, AC1021 through AC1032, each contain one
VIEW and one VPORT. The optional `libdxfrw_dwg_view_table_source_witness` test
compares their names, handles, owners, center, target, direction, dimensions,
lens, clipping, twist, view flags and render mode with LibreDWG JSON.
The DWG hashes are pinned in [the shared manifest](../../tests/acadsharp_witness.py).

The comparison converts the stored four-bit view mode to the DXF-facing
flags defined by ODA §§20.4.60 and 20.4.64. Twist is compared in degrees.
The four files share the same view values. This evidence covers selected
decoded fields only. Other fields, graph closure, output and native producer
qualification remain open.

Configure `LIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR` with the pinned DWG/DXF
pairs and make `dwgread` available. Run
`ctest --test-dir build -R '^libdxfrw_dwg_view_table_source_witness$' --output-on-failure`.
