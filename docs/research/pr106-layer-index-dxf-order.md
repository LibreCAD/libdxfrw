# LAYER_INDEX DXF field ordering

Autodesk documents the AcDbLayerIndex fields as repeated layer name (8),
hard-owner IDBUFFER reference (360), and IDBUFFER entry count (90):
[Autodesk LAYER_INDEX reference](https://help.autodesk.com/cloudhelp/2024/ENU/AutoCAD-DXF/files/GUID-17560B05-31B9-44A5-BA92-E92C799398C0.htm).

[ODA §20.4.83](https://static.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf#page=209)
places Indexlong and Indexstr in the body, followed by one handle per entry.
[LibreDWG's pinned format definition](https://github.com/LibreDWG/libredwg/blob/c7d7e01fd43b8687ebf589c4b0850a453bca6be8/src/dwg.spec#L5401-L5417)
identifies Indexlong as the IDBUFFER count and maps it to group 90.

The former DXF reader expected 90/8/360. The reader now accepts 8/360/90
and retains the former ordering for compatibility. It rejects incomplete
entries and negative counts before publishing a typed callback.

The generated whole-file control covers two distinct entries, six versions,
ASCII and binary, malformed entries, and same-reader retry. This establishes
the field projection for those controls. Independent producer files with actual
LAYER_INDEX instances and document-wide IDBUFFER ownership closure remain open.

A generated DWG round trip now covers the same six versions. When `dwgread`
and Python are available, the independent control checks the object identity,
soft owner, timestamp, ordered names and counts, and hard-pointer roles.
These generated references do not establish a native producer witness or
resolve the referenced IDBUFFER objects in a complete drawing.

The typed DXF writer emits the canonical 8/360/90 order and validates
all entries and timestamp precision before writing. Generated controls cover
ASCII and binary output, six versions, millisecond boundaries, handle
remapping, invalid input and retry. The caller supplies the CLASS record.
Document graph admission and independent producer qualification remain open.

The optional pinned ezdxf 1.4.4 control independently reads all 12 generated
ASCII and binary outputs and compares the complete ordered tag sequence,
including timestamp and both IDBUFFER references. ezdxf retains LAYER_INDEX
as generic tags; this is wire framing evidence, not native producer or
document graph qualification.
