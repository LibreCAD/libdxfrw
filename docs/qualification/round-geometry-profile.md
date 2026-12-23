# POINT, CIRCLE and ARC profiles

Three model-space instances of each type exercise coordinates, thickness and
extrusion. POINT includes the X-axis angle, CIRCLE and ARC include radius,
and ARC includes start and end angles. The common properties cover ACI color,
lineweight, linetype scale, visibility and the three built-in linetype modes.
The graph is limited to layer 0 and model space. Custom references, EED,
reactors, extension dictionaries, truecolor and material are outside this profile.

The DXF test uses ezdxf 1.4.4 for bounded and complete ASCII and binary
drawings, checks public callbacks, projects each input to both encodings and
checks fields and ownership independently. Complete drawings use the explicit
raw MATERIAL capture policy. The DWG test checks generated files with
LibreDWG and public callbacks, then repeats those checks after same-version ODA
resaves. These resaves derive from generated drawings.

```sh
ctest -R 'libdxfrw_(independent_dxf_round_geometry_profile|dwg_round_geometry_profile_oda)$' --output-on-failure
```
