# ASCII DXF group 10 truncated-real receipt

**Result:** a complete group code 10 value parses as the double 100.0. Removing only its final numeric byte changes `1e+2` to `1e+`; the ASCII reader rejects that record, clears its current-record state and publishes no observer record. The corrected value then parses on the same reader instance under AddressSanitizer.

The in-memory record is `10\n1e+2\n`; the malformed control is `10\n1e+\n`. The code line and value line separators remain present, and the mutation removes one byte only from the value. Autodesk documents group code 10 as the primary point X value and codes 10–39 as double-precision point components.

This focused control exercises `dxfReaderAscii::readRec` and `readDouble` directly. It does not exercise a full DXF section stream, an entity `parseCode` callback, the public whole-file facade or Binary DXF.

The focused CTest passed 1/1 under AddressSanitizer in 0.19 seconds. Direct output:

```text
ASCII DXF group 10 truncated real field and retry: PASS removedBytes=1 malformedPublished=0 retrySameReader=1
```

The `dxfReader::readRec` span SHA-256 is `10f8403a843b5871f83413ba2041afb4d8e042199689be9396a88fd14e64af00` (lines 314–427); `dxfReaderAscii::readDouble` span SHA-256 is `b17eb0aa295193f764ba3d070cabecfd18e8293865ceaaa30c2b42b9af43fae9` (lines 775–801). The committed parser source blob is `bf547e4b3755e3963b1e81ea1a782933b2b3aa6b`. Test source SHA-256: `3d9ae88846629772ecb27aea9b2d5264550a4d18efcc988626bae4ce485fc8f4`. See the [JSON receipt](parser-security-ascii-dxf-group10-truncated-real-2026-12-04.json) for exact commands and limits.
