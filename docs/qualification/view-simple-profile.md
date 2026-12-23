# Bounded VIEW and VPORT DXF profile

The profile covers a named VIEW and an active VPORT with nondefault view
geometry, lens and clipping values, twist, view mode and UCS axes, origin,
elevation and orthographic type. It excludes named UCS and scene-resource
references, lighting overrides and application data.

`libdxfrw_dxf_view_profile` checks six versions from AC1015 through AC1032.
It reads independently assembled ASCII records, checks ASCII output tags and
table ownership, and reads ASCII and binary output through public callbacks.
The test does not qualify arbitrary VIEW/VPORT resources or whole drawings.

```sh
ctest --test-dir build -R '^libdxfrw_dxf_view_profile$' --output-on-failure
```
