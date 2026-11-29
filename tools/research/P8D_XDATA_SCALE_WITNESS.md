# P8-D XDATA scaling producer witness

This packet prepares a discriminating **native producer** experiment for the
unqualified LibreCAD XDATA scale cases. It is source code only: it compiles
against local mock API stubs, and mock controls check the diagonal matrix and
refusal to replace an existing output. It has **not** been built or run against
Autodesk's assemblies; the stubs do not establish Autodesk API compatibility.
No result or support claim follows from the packet itself.

Target full AutoCAD 2024 on Windows x64 with its matching managed assemblies
and .NET Framework 4.8. First record the actual product release/build, Windows
build, SDK/toolchain and a safe artifact-return route using
[the host intake](OBJECTARX_HOST_PROFILE_INTAKE.md); adapt and review for a
different release. Do not copy Autodesk assemblies into this repository.

Autodesk documents [`DBObject.XDataTransformBy`](https://help.autodesk.com/cloudhelp/2026/ENU/OARX-ManagedRefGuide/files/OARX-ManagedRefGuide-Autodesk_AutoCAD_DatabaseServices_DBObject_XDataTransformBy_Matrix3d.html)
for the relevant XDATA groups. Its [`Entity.TransformBy`](https://help.autodesk.com/cloudhelp/2026/ENU/OARX-ManagedRefGuide/files/OARX-ManagedRefGuide-Autodesk_AutoCAD_DatabaseServices_Entity_TransformBy_Matrix3d.html)
documentation states that pre-R13 built-in entity classes including LINE,
CIRCLE and ARC require uniformly scaling orthogonal transformations. Therefore
the packet records the direct XDATA API and the built-in LINE operation as
**separate profiles**. A rejection is a result, not transformed-data evidence.
The diagonal 4×4 matrix follows Autodesk's [matrix layout](https://help.autodesk.com/cloudhelp/2027/ENU/OARX-DevGuide-Managed/files/GUID-D4348E23-7ECB-48F6-90B7-FB7EF42DFA8D.htm).

Copy this README, `p8d_xdata_scale_witness.cs`, and
`p8d_xdata_scale_witness.csproj` to a host scratch directory. Build against the
matching installation, saving the transcript and source/DLL hashes:

```powershell
dotnet --info
dotnet build .\p8d_xdata_scale_witness.csproj -c Release '-p:AutoCADDir=C:\Program Files\Autodesk\AutoCAD 2024'
Get-FileHash .\p8d_xdata_scale_witness.cs -Algorithm SHA256
Get-FileHash .\bin\Release\net48\P8DXDataScaleWitness.dll -Algorithm SHA256
```

In AutoCAD, `NETLOAD` the DLL, run `DXFRW_XDATA_SCALE`, and supply an existing
scratch parent directory. The command creates a unique subdirectory, builds
fresh side databases without editing the active drawing, and attempts the cases
below for both positive and negative 1041/1042 input values. It restores the
previous working database even after an exception. It never overwrites an
existing named output in a reused directory.

| Case | Diagonal (X, Y, Z) | Purpose |
|---|---|---|
| uniform | 2, 2, 2 | ordinary positive uniform control |
| xy-uniform | 2, 2, 1 | LibreCAD's planar uniform profile |
| nonuniform | 2, 3, 1 | distinct XY factors |
| reflection | -1, 2, 1 | mixed signs and nonuniform factors |
| negative-uniform | -2, -2, -2 | negative uniform factor |
| zero | 0, 0, 0 | singular control; rejection is acceptable |

Each attempted database contains one LINE with one registered application and
known XDATA groups 1010–1013, 1040, 1041 and 1042. For each case the log records
the matrix identifier, operation, signed scalar input, line handle and geometry,
ordered XDATA before and after, exact exceptions, saved-file hashes and a fresh
DWG reopen snapshot. It attempts a pre-operation DWG plus ASCII/Binary DXF and,
only after a returned transform, the corresponding post-operation files.
`captureFinished=true` means only that the loop ended: inspect every per-case
`INCOMPLETE`, `REJECTED`, `RETURNED` and `reopenExact` record. A rejected or
incomplete case cannot establish a transformation rule.

Return the log, generated scratch files, build transcript, source and DLL hashes,
exact product/build and OS information, and a note describing any native
warnings. Independently decode each accepted pre/post DWG and both DXF encodings,
check the header version, entity identity and complete XDATA values, and compare
them to the native report. Reopen the files natively as well. Do not commit any
of these generated files to libdxfrw or LibreCAD.

For the 2D consumer decision, compare 1011, 1012, 1013, 1041 and 1042 separately,
and distinguish positive from negative input scalars. Do not transfer a direct
`XDataTransformBy` observation to a built-in LINE transformation that rejected
its matrix, to other entity types, to clipping or nested blocks, or to other
AutoCAD releases. Confirm each claimed profile with its own producer and
consumer evidence; otherwise retain the explicit stale-data limitation or a
safe refusal.
