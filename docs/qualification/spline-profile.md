# SPLINE profiles

Three model-space splines cover a cubic planar control-point curve, a
rational planar curve with nonuniform weights, and a 3D fit-point curve with
start and end tangents. The checks include ordered points, knots, weights,
degree, applicable tolerances, normals and display properties on layer 0.

The DXF oracle generates bounded and complete ASCII and binary drawings with
ezdxf. It checks public callbacks and independently reads both projected
encodings. Complete drawings use explicit raw MATERIAL capture. The DWG oracle
checks the generated files with LibreDWG and public callbacks, then repeats the
checks after same-version ODA resaves. Those resaves derive from generated files.

The DWG representation derives the planar flag and normal from geometry and
tangents. The fit and control scenarios use separate fields. Mixed fit/control
lists, arbitrary knot parameterizations, closed and periodic curves, custom
references, EED, reactors, extension dictionaries and arbitrary graphs remain
outside this profile.

```sh
ctest -R 'libdxfrw_(independent_dxf_spline_profile|dwg_spline_profile_oda)$' --output-on-failure
```
