# Basic DXF geometry

The ezdxf 1.4.4 oracle writes bounded HEADER and ENTITIES sections for LINE,
POINT, CIRCLE, ARC, ELLIPSE, RAY, XLINE, SOLID and 3DFACE. Each version uses
two asymmetric geometry profiles. The independent reader checks the source
geometry and the libdxfrw typed callbacks are checked field by field.

The projection creates fresh model-space identities and two named layers.
The oracle checks output geometry, entity order, layer references, unique
handles and model-space ownership. The output must pass ezdxf audit without
fixes. Six versions and both input and output encodings give 24 conversions.

This bounded projection does not preserve source identities or establish
arbitrary drawing graph closure. Other entity fields, malformed inputs and
other owner contexts remain open.

Enable `LIBDXFRW_ENABLE_INDEPENDENT_DXF_ORACLE` and select an ezdxf 1.4.4
Python with `LIBDXFRW_EZDXF_PYTHON_EXECUTABLE`. Run
`ctest -R libdxfrw_independent_basic_geometry --output-on-failure`.

## DWG projection

With `LIBDXFRW_ENABLE_ODA_BASIC_GEOMETRY` also enabled, the same source
profiles are projected to DWG for all six versions. LibreDWG and libdxfrw
callbacks check the geometry before and after same-version ODA resave.
The graph checks unique handles, named layers, model-space membership and
legacy neighbor links. Twelve generated DWGs and twelve resaves are checked.
These generated profiles leave other fields and arbitrary graph contexts open.
