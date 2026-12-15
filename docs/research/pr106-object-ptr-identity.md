# OBJECT_PTR class and DXF identity

Autodesk's [OBJECT_PTR group codes](https://help.autodesk.com/cloudhelp/2020/ENU/AutoCAD-DXF/files/GUID-6D6885E2-281C-410A-92FB-8F6A7F54C9DF.htm)
specify the record name and persistent reactors. Its [default class values](https://help.autodesk.com/cloudhelp/2025/ENU/AutoCAD-DXF/files/GUID-DBDBE57E-9045-46A5-9FB9-99CADEB81CF0.htm)
identify CAseDLPNTableRecord and flags 1/0/0. No AcDbObjectPtr subclass
is listed. [LibreDWG's pinned class mapping](https://github.com/LibreDWG/libredwg/blob/c7d7e01fd43b8687ebf589c4b0850a453bca6be8/src/classes.inc#L586-L589)
also identifies the C++ class.

A [published AC1015 DXF](https://github.com/flipperdevices/flipperzero-3d-models/blob/343dabb3a7eaacf99a1acdc7e27c5badc30850b9/external-module/pcb-outline/external-module-pcb-outline.dxf)
contains the class with group 3 `"ASE-LPNTableRecord"` (including quotes)
and group 90 value 1. SHA256:
`3ba0a7a5842aed14cdd1c537753f8c52c3e6d71c3258c94f4fad0360d4631a24`.
It contains class metadata only, with zero instances. The local DWG scan
decoded 23 of 28 files using LibreDWG; five failed decoding and none of the
decoded files contained this class or object. A native instance remains
unqualified.

The writer emits OBJECT_PTR, the common application groups, owner and any
XDATA. It retains the old record aliases for reading. The DWG class
registration uses the observed identity; native DWG instance and graph
qualification remain open. Generated ASCII and binary files are read by
libdxfrw and, when enabled, pinned ezdxf 1.4.4 across six versions. The
independent check verifies class metadata, owner, reactors and absence of
the former invented subclass.
