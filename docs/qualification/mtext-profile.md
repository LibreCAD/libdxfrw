# MTEXT profiles

Three model-space MTEXT records check insertion, extrusion, reference width,
text height, rotation, attachment, drawing direction, line spacing, content
and the STANDARD style. They also check ACI, lineweight, scale, visibility
and built-in linetypes. The default drawing direction is 1 when DXF omits
group 72.

The DXF oracle uses ezdxf to generate bounded and complete ASCII and binary
drawings and inspect both output encodings. The DWG oracle checks generated
files and same-version ODA resaves with LibreDWG and public callbacks.
Ownership, layer 0 and the STANDARD style handle are checked.

Custom styles, nondefault extrusion, columns, background fills, annotative
contexts, embedded attributes and arbitrary graphs remain outside this profile.

```sh
ctest -R 'libdxfrw_(independent_dxf_mtext_profile|dwg_mtext_profile_oda)$' --output-on-failure
```
