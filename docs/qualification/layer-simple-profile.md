# Simple LAYER qualification

The profile covers default and explicit layers, indexed color, flags,
plot visibility, lineweight and a named linetype reference. R2004 and later
also exercise exact RGB. Supplied EED, external references, custom materials,
custom plot styles and arbitrary drawing graphs remain outside the profile.

`libdxfrw_dwg_layer_file_roundtrip` checks six generated DWGs, public
callbacks, independently assembled DXF input and written DXF tags. The DXF
checks verify table ownership and linetype names. DXF RGB retains a palette
fallback alongside the exact truecolor. When LibreDWG is installed, the test
also checks the DWG fields, table membership and linetype targets independently.
Nine pinned AC1024 drawings provide additional source observations.

To check ODA same-version resaves as well, run

```sh
python3 -B tests/dwg_layer_writer.py \
  --writer build/tests/libdxfrw_dwg_layer_writer \
  --reader build/tests/libdxfrw_dwg_class_witness \
  --dwgread /path/to/dwgread \
  --oda /path/to/ODAFileConverter
```

The resave check verifies layer fields and ownership with both readers,
checks the default plot-style and applicable material targets, and rejects
ODA LAYER and LTYPE errors. ODA may normalize the referenced flag and
populate default resource handles. Other generated records can still
produce ODA diagnostics, so this does not qualify the complete drawing.
