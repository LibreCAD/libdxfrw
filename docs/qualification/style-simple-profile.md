# Simple STYLE qualification

The bounded profile covers a default named text style and a second named
style with vertical text, fixed height, width, oblique angle, generation
flags, last height, and primary and big font filenames. It excludes shape
files, font substitution, supplied EED and external references.

`libdxfrw_dwg_style_file_roundtrip` exercises DXF and DWG for AC1015,
AC1018, AC1021, AC1024, AC1027 and AC1032. It checks written DXF tags,
independently assembled DXF input and public callbacks. With LibreDWG
installed it checks the physical STYLE_CONTROL membership, owner and null
xref pointer roles, and the fields including the angle in radians. The
optional native test repeats those checks after same-version ODA resaves.

```sh
python3 -B tests/dwg_style_writer.py \
  --probe build/tests/libdxfrw_dwg_style_writer \
  --dwgread /path/to/dwgread \
  --oda /path/to/ODAFileConverter
```

The resave check rejects ODA STYLE record errors. Other generated records
can still produce diagnostics. Whole-drawing interoperability, arbitrary
styles and external font availability remain unqualified.
