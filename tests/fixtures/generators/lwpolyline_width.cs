// SPDX-License-Identifier: GPL-2.0-or-later
// Generate with ACadSharp 3a52a52047e84670759c1f9ad3916ec3ce85ff56.
// Usage: Producer output.dwg AC1015|AC1018
using ACadSharp;
using ACadSharp.Entities;
using ACadSharp.IO;
using CSMath;

if (args.Length != 2 || (args[1] != "AC1015" && args[1] != "AC1018"))
    throw new System.ArgumentException("Expected output path and AC1015 or AC1018");

var doc = new CadDocument();
doc.Header.Version = System.Enum.Parse<ACadVersion>(args[1]);
var poly = new LwPolyline { IsClosed = true, Elevation = 7, Thickness = 0.5, Normal = new XYZ(0, 0, 1) };
poly.Vertices.Add(new LwPolyline.Vertex(1, 2) { StartWidth = 0.25, EndWidth = 0.5, Bulge = 0.5 });
poly.Vertices.Add(new LwPolyline.Vertex(4, 6) { StartWidth = 0.75, EndWidth = 1, Bulge = -0.25 });
poly.Vertices.Add(new LwPolyline.Vertex(8, 3) { StartWidth = 1.25, EndWidth = 1.5 });
doc.Entities.Add(poly);
using var writer = new DwgWriter(args[0], doc);
writer.Write();
