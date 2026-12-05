# LibreCAD code-page opening and observed loss advisory

The actual command-history widget in the two clean LibreCAD
`cccfe280` provider builds was checked through the File menu. For ASCII
and Binary ISO8859-4 drawings with observed text loss in ordinary mode,
the system provider displayed exactly one advisory bearing the opened
filename. It reported the expected compatibility text and preserved
the source bytes. The bundled provider uses its established
compatibility decoding and exposes no text-loss observation for these
drawings.

The system exact menu preserves all selected bytes of decoded text.
The bundled exact menu reports the unavailable capability before
showing a chooser or activating a document. The ordinary alias-only
control and the legacy UTF-8 recovery choice retain their expected
text without a loss advisory. An incomplete import leaves the prior
active drawing and file bytes intact after discarding the failed
window. Replacing the file at the same path imports the corrected
content without a stale advisory in the same application process.

Both levels use the clean provider binaries and exact hashes from the
[integration receipt](p0-c05-librecad-exact-dxf-codepage-integration-2026-12-03.md).
The offscreen production window replay is in the
[archive](p0-c05-librecad-codepage-command-history-2026-12-03.tar.gz).
OS-native dialog behavior, expanded code-page profiles and OLE editing
retain their own acceptance checks.
