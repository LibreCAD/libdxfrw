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

The separate OBJECT_PTR identity investigation and its producer class
witness are recorded in [the OBJECT_PTR receipt](pr106-object-ptr-identity.md).

## Typed downgrade and field boundaries

R2007 and R2010 writers support only the common NURBS surface body.
Both DWG and DXF reject a nonzero short, hull flag or vector component
before publishing output. R2013 and R2018 retain the six typed fields.
Same-version opaque DWG replay keeps the captured body authoritative.
The allocation controls check rejection and corrected retry across all
five buffer layouts. The local round trip checks the common-only and
populated records separately.

For REVOLVEDSURFACE, the [Autodesk DXF group table](https://help.autodesk.com/cloudhelp/2017/ENU/AutoCAD-DXF/files/GUID-844D8EC8-318D-4721-AFF2-82923DB10678.htm)
assigns the first 90 to the revolve entity identifier and the second to
the byte count for the following 310 data. Keep the DXF mapping to
`id` and `dxfBinaryData.size()`. Interpreting those values as
`classId` and `id` would conflate the DXF count with the distinct
DWG fields. The bundled consumer still needs separate qualification.
