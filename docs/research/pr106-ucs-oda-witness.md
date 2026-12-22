# UCS source witness

The optional `libdxfrw_dwg_ucs_oda_witness` test generates two named UCS records in
an ezdxf DXF, converts it with ODA File Converter, then compares the DWG
reader's identity, origin and axes with both the input and LibreDWG. It
also checks a nondefault elevation, orthographic type and two points, and a base
UCS reference. The remaining references are null.
The six output versions are AC1015, AC1018, AC1021, AC1024, AC1027 and
AC1032. The generated inputs are synthetic, and ODA conversion is the
independent producer for this test.

The optional `libdxfrw_dwg_ucs_native_witness` generates three
records through the libdxfrw writer, including distinct base and named UCS
references. It checks the original output and ODA-resaved files against source
fields and LibreDWG in all six versions. The writer emits typed null hard
references and XDic handles for UCS records.

This evidence does not cover all orthographic option types or graph closure. The test adds the documented
DXF fields directly because ezdxf does not model them. ODA v5.4.1 §20.4.62
describes the UCS record.

Configure `LIBDXFRW_ENABLE_ODA_UCS_WITNESS=ON`, set
`LIBDXFRW_EZDXF_PYTHON_EXECUTABLE` to a Python with ezdxf, and provide
`LIBDXFRW_UCS_ODA` and `LIBDXFRW_BASIC_GEOMETRY_DWGREAD` if the tools
are not on PATH. Run `ctest --test-dir build -R '^libdxfrw_dwg_ucs_oda_witness$' --output-on-failure`.
