# TABLEGEOMETRY AC1021 witness

The optional witness compares typed DWG geometry with the matching separately
saved ASCII DXF in [ACadSharp's pinned sample](https://github.com/DomCR/ACadSharp/tree/3b39e193e708ee3836f6b5f5520a9467dc41fc7b/samples).
The repository declares MIT licensing. The source files are not redistributed
here. The checker rejects files with different SHA-256 hashes:

- DWG: `70b5efec9a3c230a9892e810154a760fe72311b1e730fb582f22950135da770a`
- DXF: `39ebdd9a48fef7a6240a04e3b5ca6d45ba5bb30b560fb9dadf26774e1af83731`

The DWG class trace reports TABLEGEOMETRY / AcDbTableGeometry, ObjectDBX
Classes, proxy capabilities 1152, entity flag 0, DWG version 27 and maintenance
version 1. The class ordinal 525 is local to the source file. The two records
have 4×5 and 7×3 cells; all 41 cells and their content geometry match the DXF
projection within 1e-9. The files use different object and owner handles, so
those identities are not compared across files. LibreDWG 0.15 independently
decodes the same DWG and agrees on both records, all 41 cells and their
content. Its soft-pointer roles and null targets are checked. Cell references
in this sample are null. This establishes a bounded decode comparison, not writer graph
admission or independent DWG output qualification.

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
