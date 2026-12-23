# ELLIPSE, RAY, XLINE, SOLID, 3DFACE and TRACE profiles

Three model-space instances of each type exercise ellipse center, major axis,
normal, ratio and parameters, ray and xline origins and directions, solid
vertices, thickness and normal, face vertices and edge visibility, and trace vertices, thickness and normal. The
common properties cover ACI color, lineweight, linetype scale, visibility and
the three built-in linetype modes. The graph is limited to layer 0 and model
space. Custom references, EED, reactors, extension dictionaries, truecolor and
material remain outside these profiles.

The DXF test uses ezdxf 1.4.4 to generate bounded and complete ASCII and binary
drawings, checks public callbacks, projects each input to both encodings and
checks fields and ownership independently. Complete drawings use the explicit
raw MATERIAL capture policy. The DWG test checks generated files with
LibreDWG and public callbacks, then repeats the checks after same-version ODA
resaves. These resaves derive from generated drawings.

```sh
ctest -R 'libdxfrw_(independent_dxf_additional_geometry_profile|dwg_additional_geometry_profile_oda)$' --output-on-failure
```
