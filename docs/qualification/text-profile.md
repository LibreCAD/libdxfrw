# TEXT profiles

Three model-space TEXT records check insertion and active alignment points,
normal, height, width factor, rotation, oblique angle, generation flags,
horizontal and vertical alignment, content and the STANDARD style reference.
They also check ACI, lineweight, scale, visibility and built-in linetypes.
Left-baseline TEXT ignores the alignment point. Native resaves may omit it
or copy the insertion point.

The DXF oracle uses ezdxf to generate bounded and complete ASCII and binary
drawings and independently inspect both output encodings. The DWG oracle
checks generated files and same-version ODA resaves with LibreDWG and public
callbacks. Ownership, layer 0 and the STANDARD style handle are checked.
Complete DXF drawings use explicit raw MATERIAL capture.

Custom styles, nondefault extrusion, EED, reactors, extension dictionaries,
arbitrary graphs and attribute subclasses remain outside this profile.

```sh
ctest -R 'libdxfrw_(independent_dxf_text_profile|dwg_text_profile_oda)$' --output-on-failure
```
