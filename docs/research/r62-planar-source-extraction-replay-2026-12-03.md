# R6.2.s01 private planar predicate extraction replay

The existing patch replayed against LibreCAD `4544d679e6e027da37da05aabf9e1a34fed95e53`, tree `3855110fd0ebd30f51b9d8d3adc5f30d3d4033a4`, filter blob `7a30419b66fa043bb16f46c3ad1f91c6c8467bca`. The patch is unchanged, SHA-256 `7d9c21810c85df159b32f9fc46d25e314b28280656c408ca96c257b5bcd51e3a`. [Patch](../patches/librecad-r6-ac1024-planar-source-private-2026-12-01.patch) · [Machine receipt](r62-planar-source-extraction-replay-2026-12-03.json)

The private `lc_dwg_planar_source.cpp` joins both `librecad_lib` and the opt-in filter object target for each CMake provider. Fresh builds compiled all three focused filter objects for each provider with the pinned compiler and Qt flags. The extracted predicates appear as defined symbols in the system object and are absent in the bundled object. The system compile definitions include `LIBRECAD_SYSTEM_LIBDXFRW=1` for the new object. The qmake project generated and compiled the bundled private object with 16 previously observed metadata initializer warnings.

Both extracted predicate bodies match the originals after inlining the forwarding call to `metadata.uniqueDwgSourcePublication`. The rest of the filter matches byte for byte after accounting for the new include and two namespace imports. The filter layout, metadata and plan headers also match. The translation unit does not define or include `RS_FilterDXFRW`. Plan ownership, callback implementations, facade and UI code retain their original locations.

For each provider, compiled the two changed production objects with the pinned commands, replaced them in a copy of the existing static archive and relinked the tests. The original and relinked executables reported identical results. The system test traced installed codec `01af58eb2087d89cdec3d86c2797169d27c2420c`.

| Provider | Control | Assertions | Cases |
| --- | --- | ---: | ---: |
| Bundled | Opaque material refusal, destination sentinel and corrected retry | 5 | 1 |
| Bundled | Observed loss, MLINE, OLE/XREF and ellipse elevation | 665 | 6 |
| System | Retained planar frame and BLOCK_RECORD name/identity mutation and restore | 476 | 1 |
| System | Selected ODA material and graph snapshot | 172 | 1 |
| System | Opaque material refusal, destination sentinel and corrected retry | 5 | 1 |
| System | Observed loss, MLINE, OLE/XREF and ellipse elevation | 665 | 6 |

The candidate passes the bounded build and behavior checks in scratch. **R6.2.s01 remains open pending downstream landing** at a chosen LibreCAD revision. R6.2.s02 retains the broader callback lifetime and ordering qualification at that revision. The runtime controls use incremental production test relinks, and qmake verification reaches the bundled object.
