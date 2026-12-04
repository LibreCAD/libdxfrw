# AC1015 POLYLINE/VERTEX cycle receipt

**Result:** the generated valid AC1015 `POLYLINE_3D` chain publishes one polyline with its two declared vertices in order. A self-linked first `VERTEX` repeats before the distinct declared last vertex; the production entity sweep fails without publishing the parent or frame events, and leaves only quarantined child frames.

ODA v5.4.1 [§20.4.2](https://www.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf#page=110) defines the R13–R2000 previous/next references as relative soft pointers. [§20.4.17](https://www.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf#page=121) defines the 3D POLYLINE first and last VERTEX soft pointers and its SEQEND hard owner. The reader's `visitedHandles` guard in `dwgReader::stageLegacyPolylineChain` rejects a repeated vertex handle and quarantines the discovered child frames.

The control serializes complete entity frames in memory and exercises the production `readDwgEntities` sweep. It is not a complete DWG file or an independent CAD-producer witness. The invalid path leaves the detached parent rejected and child frames quarantined, so this test does not claim a corrected same-reader retry or an explicit cycle diagnostic.

The existing CTest `libdxfrw_dwg_polyline_staging_growth` passed 1/1 under AddressSanitizer in 1.03 seconds. Its labels now identify the generated AC1015 security-cycle coverage; no CTest was added, and the frozen hosted inventory remains 1,504 tests. Inventory and workflow contract checks passed. [JSON receipt](parser-security-ac1015-polyline-vertex-cycle-2026-12-04.json) records source spans, hashes, commands and limits.
