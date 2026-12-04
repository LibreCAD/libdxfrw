# P8-D3.input.s01 XDATA scale input inventory, 2026-12-04

Status: **input packet inventory complete; native evidence open.** This closes only the inventory of the prepared AutoCAD XDATA input, application, operation pair and transform matrix. The packet has not been built against Autodesk assemblies or run in AutoCAD. The remote host's AutoCAD/Windows/SDK profile and artifact route remain unknown under C5.3.s02, so no producer run, source/output DWG hash, transformed value or support claim is established.

## Generated source profile

The packet creates a fresh side `Database` for each case; it does not use an existing drawing. In model space it creates one LINE from `(0,0,0)` to `(1,0,0)`, registers APPID `DXFRW_SCALE_WITNESS`, and attaches the ordered values below:

| XDATA code | Input value |
| --- | --- |
| 1001 | `DXFRW_SCALE_WITNESS` |
| 1010 | `(1,2,3)` |
| 1011 | `(4,5,6)` |
| 1012 | `(7,8,9)` |
| 1013 | `(0,1,0)` |
| 1040 | `4.0` |
| 1041 | `+12.0` or `-12.0` |
| 1042 | `+3.0` or `-3.0` |

The operation is explicit and split into separate cases: direct `DBObject.XDataTransformBy(Matrix3d)` versus built-in LINE `Entity.TransformBy(Matrix3d)`. Each is attempted with both scalar signs and these matrices:

| Case | Diagonal `(X,Y,Z)` | Distinguishing purpose |
| --- | --- | --- |
| uniform | `(2,2,2)` | Positive uniform control |
| xy-uniform | `(2,2,1)` | Planar uniform scale |
| nonuniform | `(2,3,1)` | Different XY factors |
| reflection | `(-1,2,1)` | Mixed sign and nonuniform factors |
| negative-uniform | `(-2,-2,-2)` | Negative uniform scale |
| zero | `(0,0,0)` | Singular transform; rejection is acceptable |

This defines 24 intended operation/sign/matrix cases, not 24 successful results. The program logs rejection or incompleteness per case. For a returned transform it records before/after entity and ordered XDATA snapshots, creates AC1032 DWG plus ASCII and Binary DXF files in an exclusive scratch directory, hashes each, then reopens the DWG by handle and compares the reopened snapshot exactly.

## Pinned packet and owners

The exact packet is AutoCAD 2024 Windows x64, matching managed assemblies and .NET Framework 4.8. Its current source identities are recorded in [the machine-readable receipt](p8d3-input-profile-inventory-2026-12-04.json): `p8d_xdata_scale_witness.cs` SHA-256 `2cf3ba76a6df2babd3dc79bc6e9b8bf783726fc2f3090630059155a7cd05b6f6`; project `fdb8bcdb18a600f9e89a49e9ab4c4b51071fdd9a2b73003908b664158f1baae5`; README `f48d5e510cc658c9c1cce57efa6ff9f0fcc96e87a9c0450a4cf66e9d6d7724cf`. These hashes match the earlier [packet readiness receipt](p8d-xdata-scale-producer-witness-readiness-2026-11-29.json). That receipt records only local mock-stub compilation; it does not establish Autodesk compatibility.

## Required native and independent evidence

After the returned host profile matches or a separately reviewed packet targets its actual release, capture the exact AutoCAD build/`ACADVER`, OS, compiler/SDK and plugin hash. Preserve the complete per-case log and scratch files. For every returned transform independently decode the DWG and both DXF encodings, compare the selected LINE and all ordered XDATA values, and record fresh native reopen. Direct XDATA and built-in LINE results remain separate; a rejection supplies no transformation rule. Keep `P8-D3.input.s02` operation ownership/test mapping, implementation, negative/retry controls and native results as separate open outcomes.
