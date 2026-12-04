# AC1021 ARC end-angle truncation receipt

**Result:** the generated AC1021 ARC frame parses with its complete end angle. The test changes only the 32-bit object-data end field, setting the declared boundary to one bit before the final end-angle field ends while retaining the complete physical body. The parser refuses, resets ARC state, and accepts the corrected frame on the same instance under AddressSanitizer.

The frame is emitted by the in-tree `dwgWriter21::encodeEntity` and extracted with the existing `DwgBlockRecordXrefWireTestAccess::frame` helper. An independent cursor scan parses common entity data and verifies the center, radius, thickness, extrusion, start angle and final end angle. The frame body is 58 bytes; the compressed end angle occupies bits 434–436 and the object-data end is 440. The mutation changes that end to 435. Every physical payload bit outside the 32-bit size field remains unchanged.

ODA v5.4.1 §20.4.18 defines ARC common entity data followed by center, radius, thickness, extrusion, start angle and end angle. This generated control exercises one bounded field boundary; it does not qualify independent-producer/native interoperability.

The focused CTest passed 1/1 under AddressSanitizer in 0.42 seconds. Direct output:

```text
AC1021 ARC end-angle field truncation and retry: PASS objectBytes=58 fieldBits=434..436 objectDataEnd=440->435 changedOutsideField=0
```

The `DRW_Arc::parseDwg` span SHA-256 is `48069d73d241168f038d1df35bac5a9ea6b0ddd4582629304d2f31c066a26d23`; the committed parser source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. Test source SHA-256: `e753ad274bfb6791b65cfe3c0d3513a0d42dec65be5efc1b040b8643e669de43`. See the [JSON receipt](parser-security-ac1021-arc-end-angle-truncation-2026-12-04.json) for commands, exact mutation and limits.
