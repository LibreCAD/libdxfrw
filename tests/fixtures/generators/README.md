# Variable width LWPOLYLINE witnesses

The two DWGs in the fixture registry were authored from the values in
`lwpolyline_width.cs` using ACadSharp at
`3a52a52047e84670759c1f9ad3916ec3ce85ff56` (.NET 9 build). No input
drawing was used. They contain one closed polyline with three distinct
start/end widths and two nonzero bulges. The fixture hashes identify the
original files; producer timestamps and metadata may differ on regeneration.

To regenerate, build that revision of ACadSharp, create a .NET 9 console
project outside the repository, reference its built `ACadSharp.dll` in the
project with a `Reference` and `HintPath`, and replace `Program.cs` with
`lwpolyline_width.cs`. Run the project with an output path and either
`AC1015` or `AC1018`. LibreDWG at
`4acf33f7598dece15d3d161ddb17e7b5b0a534ea` independently decoded both
files with `dwgread -O JSON file.dwg`; the test can repeat that comparison
when `dwgread` is available at CMake configuration time.

The comparison covers polyline flags, elevation, thickness, normal, vertex
coordinates, widths and bulges. Geometry only projections are written to
six DWG versions and ASCII/binary DXF in the same versions and read back. LibreDWG and,
when enabled, ezdxf independently check the respective outputs. This does not
qualify native CAD output, other object types or graph closure.
