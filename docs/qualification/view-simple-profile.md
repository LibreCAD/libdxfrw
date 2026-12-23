# Bounded VIEW and VPORT profiles

The profile covers a named VIEW and an active VPORT with nondefault view
geometry, lens and clipping values, twist, view mode and UCS axes, origin,
elevation and orthographic type. The DXF profile also checks distinct named
and base UCS links. Scene-resource references, lighting overrides and
application data remain outside this profile.

`libdxfrw_dxf_view_profile` checks six versions from AC1015 through AC1032.
It reads independently assembled ASCII records, checks ASCII output tags,
table ownership and remapped UCS links, and reads ASCII and binary output
through public callbacks. A wrong-target control checks the graph comparison.
The test does not qualify arbitrary VIEW/VPORT resources or whole drawings.

```sh
ctest --test-dir build -R '^libdxfrw_dxf_view_profile$' --output-on-failure
```

The DWG profile covers a named VIEW, a named VPORT and the active VPORT.
`libdxfrw_dwg_view_native_witness` checks six versions before and after
same-version ODA resave. LibreDWG and public callbacks must agree on geometry,
UCS fields, resource handles and record identities. The check verifies unique
VIEW, VPORT and UCS control membership, owner and reference roles, and distinct
base and named UCS targets. ODA adds a 2dWireframe visual style on modern
resaves. Its dictionary path and target ownership are checked explicitly.

The optional test requires `LIBDXFRW_ENABLE_ODA_UCS_WITNESS=ON`, ODA File
Converter and LibreDWG. It includes corrupted membership, owner, role and target
controls. Arbitrary scene resources, lighting overrides, external references
and whole-drawing interoperability remain outside the profile.
