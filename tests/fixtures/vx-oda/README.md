# Legacy ODA VX witnesses

These nine unmodified DWG files come from the [LibreCAD fixture directory](https://github.com/LibreCAD/LibreCAD/tree/947d616173b6f0d674a72ba9c51b9f079083fdfa/librecad/src/lib/filters/tests/testdata/offsetcurve_independent), at the revision recorded in `manifest.json`. LibreCAD attributes the fixtures to independently authored ACadSharp inputs encoded by ODA File Converter 27.1.0.0. The upstream README and `ODA-SHA256SUMS` document the conversion and hashes. The converter is not distributed here. The upstream tool notices are retained in `TOOL-LICENSES.txt`.

The files cover R13, R14 and R2000, each with a LINE control and degree-1 and degree-3 SPLINE inputs. The manifest records the upstream Git blob IDs, SHA-256 hashes and the fixed type-71 fields independently decoded by LibreDWG `dwgread -O minJSON`. Each record contains owner, enabled flag, xref, viewport, previous entry and UTF-8 name bytes in hexadecimal, keyed by decimal handle.

The standard test checks the file hashes, versions and libdxfrw callbacks against the captured values. When LibreDWG is available, a second test repeats the independent decoding. These witnesses cover fixed type-71 reader fields only. They do not establish custom-class, writer, graph closure or other version support.
