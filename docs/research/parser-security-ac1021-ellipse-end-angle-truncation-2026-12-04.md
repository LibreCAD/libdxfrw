# AC1021 ELLIPSE end-parameter truncation receipt

**Result:** the generated AC1021 ELLIPSE frame parses with its complete end parameter. The test changes only the 32-bit object-data end field, setting the declared boundary to one bit before the final end-parameter field ends while retaining the complete physical body. The parser refuses, resets ELLIPSE state, and accepts the corrected frame on the same instance under AddressSanitizer.

The frame is emitted by the in-tree `dwgWriter21::encodeEntity` and extracted with the existing `DwgBlockRecordXrefWireTestAccess::frame` test helper. An independent cursor scan parses common entity data and verifies the center, semi-major axis, extrusion, axis ratio, begin parameter and final end parameter. The frame body is 75 bytes; the end parameter occupies bits 508–574 and the object-data end is 576. The mutation changes that end to 573. Every physical payload bit outside the 32-bit size field remains unchanged.

ODA v5.4.1 §20.4.39 defines ELLIPSE common entity data followed by center, semi-major-axis vector, extrusion, axis ratio, beginning parameter and ending parameter. This generated control exercises one bounded field boundary; it does not qualify independent-producer/native interoperability.

The focused CTest passed 1/1 under AddressSanitizer in 0.43 seconds. Direct output:

```text
AC1021 ELLIPSE end-parameter field truncation and retry: PASS objectBytes=75 fieldBits=508..574 objectDataEnd=576->573 changedOutsideField=0
```

The `DRW_Ellipse::parseDwg` span SHA-256 is `5aff9458ec15a51dd7f1d87fde64a97e12a0ae3546d48031b7bec54e01256a3f`; the committed parser source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. Test source SHA-256: `055e63e11c6dc218d10d31cb1895c1fa05eea394705f5fbebfd521a8a204d7fe`. See the [JSON receipt](parser-security-ac1021-ellipse-end-angle-truncation-2026-12-04.json) for commands, exact mutation and limits.
