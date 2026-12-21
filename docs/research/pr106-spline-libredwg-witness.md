# Versioned fit-point SPLINE source witness

The optional SPLINE tests compare one entity from each of the 2010, 2013
and 2018 LibreDWG test drawings with LibreDWG 0.15 minJSON and the accompanying
AutoCAD VLA property dumps. The source files are pinned at
[LibreDWG d6136313](https://github.com/LibreDWG/libredwg/tree/d613631303af6599e1c36ef3a45c581c95fcc96c/test/test-data).
The test checks the DWG version and SHA-256 of both files before running either
reader. The drawings and dumps are not redistributed.

| Year | DWG SHA-256 | Property dump SHA-256 |
|---|---|---|
| 2010 | `c0367bedcf8d1d4e65ba96faf9961597e5ca72c4964f5583168358e5be119df8` | `4e887a51d29763b550c2f905eacdcf6185aee3f866effa3218a112056827d018` |
| 2013 | `1c5c3c865724b8c37275faa16f9ea0c6064530b5b8c251130cc84019ef495972` | `785c7c293ab5b404bd65f7397fb2a8bbfe925bbd9d4f906041cb7c0beca6e18e` |
| 2018 | `5b26288f75649b9fa6a4ec2346b0d3f0442009ef5bac867dcf460e940a372a15` | `785c7c293ab5b404bd65f7397fb2a8bbfe925bbd9d4f906041cb7c0beca6e18e` |

The readers agree on handle, scenario, degree, counts, ordered fit points,
fit tolerance, and empty knot, weight and control arrays. For 2013 and 2018
they also agree on the versioned flags and knot parameter. The VLA dump
corroborates the handle, degree, fit count and tolerance, geometric flags,
knot parameter, and displayed fit coordinates. Its abbreviated coordinates
are compared at their printed precision. Its evaluated control points are
not the wire control-point array for a fit-point spline.

The 2018 property dump is identical to the 2013 dump. These files do not
establish three independent producer implementations. The witness covers
this fit-point profile only. It does not qualify control-point splines,
native output, whole-drawing graph closure or every SPLINE field.

## Run

```sh
cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DLIBDXFRW_LIBREDWG_SPLINE_DIR=/path/to/libredwg/test/test-data \
  -DLIBDXFRW_DWGREAD_EXECUTABLE=/path/to/dwgread
cmake --build build --target libdxfrw_dwg_spline_witness
ctest --test-dir build -R '^libdxfrw_dwg_libredwg_spline_' --output-on-failure
```
