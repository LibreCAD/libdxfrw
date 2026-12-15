# Basic geometry source witnesses

The optional check compares libdxfrw's typed DWG callbacks with the separately
saved ASCII DXF from [ACadSharp](https://github.com/DomCR/ACadSharp/tree/3b39e193e708ee3836f6b5f5520a9467dc41fc7b/samples)
and, when available, the independent LibreDWG decode. The MIT licensed sample
files are not redistributed. The SHA-256 pairs are pinned in
[the shared manifest](../../tests/acadsharp_witness.py).

For each of AC1021, AC1024, AC1027 and AC1032, the comparison matches 98 LINE,
40 POINT, 13 CIRCLE, 3 ARC, 1 ELLIPSE, 1 RAY, 1 XLINE, 14 SOLID and
1 3DFACE records as multisets. It checks coordinates,
radius, thickness, extrusion, edge flags and applicable angles within 1e-9. The four
versions share the same geometry. These samples have default thickness and
extrusion; the six-version generated wire controls exercise nondefault values.

The source witness covers geometry fields in BLOCKS and ENTITIES. A separate
generated whole-file check writes default and explicit geometry in six DWG
versions for all nine types, then compares libdxfrw and, when available,
LibreDWG readback to
independent expected values. Neither check compares handles, ownership, layers
or graph closure. Native CAD producer and consumer qualification remain open.

Save the pinned `sample_ACxxxx.dwg` and `sample_ACxxxx_ascii.dxf` as
`ACxxxx.dwg` and `ACxxxx.dxf` in one directory. Configure with
`-DLIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR=/path/to/directory`, build, and run:

```sh
ctest --test-dir build -R '^libdxfrw_dwg_basic_geometry_witness_' --output-on-failure
```

If `dwgread` is on the path, CMake includes its comparison. Set
`LIBDXFRW_BASIC_GEOMETRY_DWGREAD` to select a specific executable.

Run the generated writer control with `ctest --test-dir build -R libdxfrw_dwg_basic_geometry_file_roundtrip --output-on-failure`.

## Text source witnesses

The same pinned pairs also match 29 TEXT and 36 MTEXT records per version
against DXF and, when available, LibreDWG. The check compares text, placement,
extrusion, size, rotation and alignment for TEXT; MTEXT checks the primary
placement, direction, dimensions, attachment, flow, spacing and background
flags. It normalizes DXF caret newlines, paragraph markers and Unicode escapes.
R2018 embedded context fields are excluded from the primary DXF fields.
Style references, rendering, graph closure and native CAD qualification remain
open. Run `ctest --test-dir build -R '^libdxfrw_dwg_text_witness_' --output-on-failure`.
