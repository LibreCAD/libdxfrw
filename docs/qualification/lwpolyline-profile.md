# LWPOLYLINE profiles

Three model-space polylines cover open and closed paths, linetype generation,
elevation, thickness, constant width, variable vertex widths, positive and
negative bulges, and a nondefault extrusion. Four ordered vertices are checked
per entity. The profile includes ACI, lineweight, linetype scale, visibility and
built-in linetypes. All entities belong to model space and layer 0.

The DXF oracle generates bounded and complete ASCII and binary drawings with
ezdxf, checks public callbacks, and independently reads both projected output
encodings. Complete drawings use explicit raw MATERIAL capture. The DWG oracle
checks generated files with LibreDWG and public callbacks, then repeats the
checks after same-version ODA resaves. The resaves derive from generated files.

Vertex identifiers, custom references, EED, reactors, extension dictionaries,
truecolor and arbitrary graphs remain outside this profile.

```sh
ctest -R 'libdxfrw_(independent_dxf_lwpolyline_profile|dwg_lwpolyline_profile_oda)$' --output-on-failure
```
