# TABLEGEOMETRY version witnesses

The optional witness compares typed DWG geometry with the matching separately
saved ASCII DXF in [ACadSharp's pinned sample](https://github.com/DomCR/ACadSharp/tree/3b39e193e708ee3836f6b5f5520a9467dc41fc7b/samples).
The repository declares MIT licensing. The source files are not redistributed
here. The checker rejects files with different SHA-256 hashes:

- DWG: `70b5efec9a3c230a9892e810154a760fe72311b1e730fb582f22950135da770a`
- DXF: `39ebdd9a48fef7a6240a04e3b5ca6d45ba5bb30b560fb9dadf26774e1af83731`

The AC1021 DWG class trace reports TABLEGEOMETRY / AcDbTableGeometry, ObjectDBX
Classes, proxy capabilities 1152, entity flag 0, DWG version 27 and maintenance
version 1. The class ordinal 525 is local to the source file. The two records
have 4×5 and 7×3 cells; all 41 cells and their content geometry match the DXF
projection within 1e-9. The files use different object and owner handles, so
those identities are not compared across files. LibreDWG 0.15 independently
decodes the same DWG and agrees on both records, all 41 cells and their
content. Its soft-pointer roles and null targets are checked. Cell references
in this sample are null. This establishes a bounded decode comparison, not writer graph
admission or independent DWG output qualification.

The same comparison also passes for AC1024, AC1027 and AC1032: two records
and 41 cells per version, including the independent LibreDWG decode. These
samples share geometry and null cell references; they do not cover nonnull
references or independent writer output. Their pinned SHA-256 pairs are:

| Version | DWG | DXF |
| --- | --- | --- |
| AC1024 | `53ecc28e54ff0bbfb022989c47fd1cb16eb07a98825309b66cdf316d900fe4ce` | `c97e857047ad4cecd84754ea1a8638e47508e339fd489f1e895ee7332127b372` |
| AC1027 | `4c63508dd794d5cdfb56c60aded47928999b02619ea8c2ef435a4b74e60d24d6` | `4f26752008643642c37f7bab410b23cfd8b6dd9ee3aaa19746b612ea956b61e6` |
| AC1032 | `0e8faaca949c9429c92240082d9ea4d3524aca5baf7c7815ec439245c321b528` | `c2934f616ecd7097e773b85e5d6e0548d21ccc635abcc8e7276f7d4a585a7ae2` |

The checker also reads the original TABLEGEOMETRY groups through libdxfrw
in a minimal DXF wrapper. The full AC1024 producer DXF currently returns
`BAD_CODE_PARSED` before these records; whole-file DXF qualification remains
open. The wrapper retains the record groups and isolates their projection.

To reproduce, save the pinned sample files as `AC1021.dwg` and
`AC1021.dxf` in a directory, then configure with
`-DLIBDXFRW_TABLEGEOMETRY_WITNESS_DIR=/path/to/directory`, build and run
`ctest --test-dir build -R '^libdxfrw_dwg_tablegeometry_source_witness$' --output-on-failure`.
The same comparison can be run directly with
`python3 -B tests/dwg_tablegeometry_witness.py --reader build/tests/libdxfrw_dwg_tablegeometry_codec_tests --dwg /path/AC1021.dwg --dxf /path/AC1021.dxf`.

When `dwgread` is available, CMake also registers
`libdxfrw_dwg_tablegeometry_libredwg_witness`. Pass
`--dwgread /path/to/dwgread` to the Python command to run that independent
decode directly.

Place any additional version pairs in the same directory before configuring.
CMake registers each available pair; use `--version AC1024` (or AC1027,
AC1032) for a direct invocation.

## Generated writer controls

ODA §20.4.103 labels group 95 as BD, while the shared cell content geometry
in §20.4.98 specifies BL flags. The pinned
[ACadSharp reader](https://github.com/DomCR/ACadSharp/blob/3b39e193e708ee3836f6b5f5520a9467dc41fc7b/src/ACadSharp/IO/DWG/DwgStreamReaders/DwgObjectReader.Entities.cs#L45-L62)
and LibreDWG read BL. The original witnesses have zero flags, so they cannot
distinguish the encodings. A generated two-cell control with flags 17 and 18
now compares every geometry field and the null and nonnull soft pointers
against LibreDWG for AC1021, AC1024, AC1027 and AC1032.

Run `ctest --test-dir build -R '^libdxfrw_dwg_tablegeometry_(file_writer|writer_libredwg)$' --output-on-failure`.
The second test is registered when `dwgread` is available. Its nonnull
pointer targets a synthetic line to exercise framing; it does not establish
table ownership, graph closure, native application acceptance or adapter
admission.

The independent source checker also compares the two observed ownership chains
per version: TABLE extension dictionary, its ACAD_XREC_ROUNDTRIP entry,
XRECORD group 361 to TABLEGEOMETRY, and the group 360 target. The native
callbacks and LibreDWG agree on these links. This establishes the sampled
source relationships; it does not qualify writing or remapping the graph.
