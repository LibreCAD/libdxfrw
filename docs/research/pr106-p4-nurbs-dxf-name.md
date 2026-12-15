# PR 106: NURBS surface DXF name

Autodesk's [AutoLISP entity name table](https://help.autodesk.com/cloudhelp/2025/DEU/AutoCAD-MAC-AutoLISP-Reference/files/GUID-C7D27797-247E-49B9-937C-0D8C58F4C832.htm)
maps AcDbNurbSurface to NURBSURFACE. LibreDWG's independent
[object name inventory](https://github.com/LibreDWG/libredwg/blob/master/src/objects.in)
also lists NURBSURFACE. These references establish the name, not the full
surface wire layout or geometry interoperability.

Emit NURBSURFACE and its AcDbNurbSurface subclass. Continue accepting the
previously emitted NURBSSURFACE spelling. The generated ASCII and binary
controls exercise both names in model space and a named block, with callback
order, owner, subclass fields and raw companions checked. Writer controls
check the canonical spelling. Native producer surface payload qualification
remains open.

The 2012 Autodesk DXF reference names OBJECT_PTR, while the current object
model uses AcDbObjectPtr. Confirm the class identity and a producer witness
before changing that separate object route.
