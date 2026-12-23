# Orthographic UCS HEADER origins

The six orthographic origins for each of model space and paper space use
3BD in the R2000+ DWG HEADER (ODA Open Design Specification v5.4.1, section
9). The pinned ezdxf 1.4.4 header definitions use group 10 with groups 20 and
30 in DXF. The profiles distinguish each origin and coordinate, and include
the all-zero case.

The DXF oracle writes independent ASCII and binary tags, checks the typed
public read, and inspects both output encodings. The DWG oracle checks 18
generated files and 18 same-version ODA resaves with LibreDWG and public
HEADER callbacks. These scalar coordinate checks do not qualify UCS table
references, viewport behavior or arbitrary drawing graph preservation.

Run the two tests with the independent DXF and DWG header oracles enabled.

```sh
ctest -R 'libdxfrw_(independent_header_orthographic_ucs|dwg_header_orthographic_ucs_native)$' --output-on-failure
```

## Current UCS origin and axes

The same oracle also checks UCSORG, UCSXDIR and UCSYDIR for both model
space and paper space. Two profiles use different orthonormal axis pairs and
nonzero origins. The third uses the world axes and zero origins. All six
variables use the ODA section 9 3BD representation and DXF groups 10/20/30.

The axes tests cover 72 independent ASCII/binary DXF conversions, 18 generated
DWGs and 18 same-version ODA resaves. LibreDWG and public callbacks check all
coordinates. The ODA files derive from generated drawings and do not establish
independent producer provenance. The checks exclude named UCS references.

```sh
ctest -R 'libdxfrw_(independent_header_ucs_axes|dwg_header_ucs_axes_native)$' --output-on-failure
```
