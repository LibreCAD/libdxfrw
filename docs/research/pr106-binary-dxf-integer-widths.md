# Binary DXF groups 280–289

The DXF value type table specifies 16-bit integers for groups 280–289. The
previous record-specific byte treatment shifted all subsequent binary tags.
The fix applies the same wire width in the reader, writer and staged observers.
Existing semantic restrictions on dictionary flags and XRECORD values remain.

[Autodesk DXF value types](https://help.autodesk.com/cloudhelp/2026/ENU/AutoCAD-DXF/files/GUID-2553CF98-44F6-4828-82DD-FE3BC7448113.htm)
and [binary DXF representation](https://help.autodesk.com/cloudhelp/2023/ENU/AutoCAD-DXF/files/GUID-FC1C3C69-DBC2-49E4-893A-000D6538C0FE.htm)
describe the wire types. Local binary samples below independently contain
`18 01 01 00` after `AcDbXrecord\0` (group 280, value 1), and
`19 01 01 00` after `AcDbDictionary\0` (group 281, value 1).
The local sample provenance and redistribution rights have not been established;
only hashes and byte observations are recorded here.

| Local sample | SHA-256 |
|---|---|
| `sample_AC1015_binary.dxf` | `a3b3d56311371355b0fc01c50c2fa8ac741ed87429114fe9fcdfb3d2ad15d535` |
| `sample_AC1018_binary.dxf` | `d659b8e7964eb30700660eea34454696bbbfc927726c3417d93df8776e88e225` |
| `sample_AC1021_binary.dxf` | `9650c4f2b44f064e09c8ba10ccf558f9438bf7779bed18e6144887930ddb7cb1` |
| `sample_AC1024_binary.dxf` | `6a99aed5d669235a12f592d5cce426c6fba29b5462bae8d76f98187a2fdda22f` |
| `sample_AC1027_binary.dxf` | `9a8c4dc15828f62b587273f41cfac2a63ce7614841844a15a15248b49cab7e14` |
| `sample_AC1032_binary.dxf` | `e2c59abecc7bc0fd0ace7b9b6f083d2a16d36077b7a7d7ceccd2aa7edfb348e1` |

A literal wire control exercises dictionary and XRECORD records in
`libdxfrw_dxf_idbuffer_reference_order`. Generated IDBUFFER ASCII and binary
files are also read independently with ezdxf 1.4.5 and the optional pinned
ezdxf 1.4.4 CTest. This checks generated records and surrounding file framing,
not native CAD producer qualification.
