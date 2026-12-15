# DXF thumbnail section transport

Autodesk documents [THUMBNAILIMAGE group 90 and 310](https://help.autodesk.com/cloudhelp/2017/ENU/AutoCAD-DXF/files/GUID-F0369984-9699-40D5-8F9A-139491A14231.htm) as the byte count and successive image chunks. The existing DXF codec limits each binary chunk to 127 bytes in both encodings.

Raw section input remains available to callers for inspection. Before replay, the writer requires one leading nonnegative count, ordered group 310 chunks, valid hex and an exact byte total. For ASCII raw replay it checks the emitted raw spelling. It refuses malformed sections before replacing the destination. No image format or pixel interpretation is inferred.

The synthetic test exercises ASCII and binary replay, empty and maximum chunks, malformed counts, ordering, lengths and hex, and retry after refusal. An independent ezdxf 1.4.5 tag reader also matched the count and two chunk payloads in both generated encodings. This is DXF transport evidence; DWG preview discovery and output remain separate work.
