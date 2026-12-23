# POLYLINE profiles

Three model-space entities cover an open 2D path, a closed 2D path with
elevation, thickness, default and per-vertex widths, signed bulges and a
nondefault extrusion, and a closed 3D path with varying Z. Each has four
ordered vertices. The profile checks ACI, lineweight, linetype scale,
visibility and built-in linetypes on layer 0.

The DXF oracle checks distinct vertex and SEQEND handles and their ownership.
It uses ezdxf to generate bounded and complete ASCII and binary
drawings. It checks public callbacks and independently reads both projected
encodings. Complete drawings use explicit raw MATERIAL capture. DXF 2D
vertex callbacks retain their wire Z of zero. DWG callbacks apply the parent
elevation to 2D vertices.

The DWG oracle checks generated files with LibreDWG and public callbacks,
then repeats the checks after same-version ODA resaves. It checks the parent
kind, model-space membership, ordered vertices, child ownership and SEQEND.
For AC1015 it also checks the parent and vertex chain neighbors. Orphan or
shared children are rejected.
The resaves derive from generated files. Meshes, polyfaces, fitted curves,
vertex identifiers, custom references, EED, reactors, extension dictionaries,
truecolor and arbitrary graphs remain outside this profile.

```sh
ctest -R 'libdxfrw_(independent_dxf_polyline_profile|dwg_polyline_profile_oda)$' --output-on-failure
```
