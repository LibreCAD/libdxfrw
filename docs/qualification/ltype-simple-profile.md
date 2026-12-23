# Simple LTYPE qualification

The bounded profile is a named custom linetype with description, alignment A,
one 10-unit dash and one 5-unit gap, and a layer referencing the record.
It excludes complex shapes, embedded text, external references, supplied EED,
reactors and arbitrary drawing graphs.

The six versions AC1015, AC1018, AC1021, AC1024, AC1027 and AC1032 are
exercised by `libdxfrw_dwg_layer_file_roundtrip`. The test checks independently
assembled DXF tags through the public reader, inspects written DXF tags, and
checks DWG callback fields. When LibreDWG's `dwgread` is available, it also
checks the independent decoded fields, control ownership and layer references.

For independent same-version ODA resaves, run the following with the paths to
the built test executables and installed ODA File Converter.

```sh
python3 -B tests/dwg_layer_writer.py \
  --writer build/tests/libdxfrw_dwg_layer_writer \
  --reader build/tests/libdxfrw_dwg_class_witness \
  --dwgread /path/to/dwgread \
  --oda /path/to/ODAFileConverter
```

The resave check verifies the LTYPE fields and links with both readers and
rejects ODA LTYPE record errors. ODA may report errors in other generated
records. This evidence does not qualify the entire drawing or arbitrary graphs.
ODA normalizes the legacy referenced flag and may set simple dash scale to zero.
