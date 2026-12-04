# AC1021 LINE extrusion truncation receipt

**Result:** the generated AC1021 LINE frame parses with its complete final extrusion field. The test changes only the 32-bit object-data end field, setting the declared boundary to one bit before the extrusion field ends while retaining the complete physical body. The parser refuses, resets LINE state, and accepts the corrected frame on the same instance under AddressSanitizer.

The frame is emitted by the in-tree `dwgWriter21::encodeEntity` and extracted with the test's `DwgBlockRecordXrefWireTestAccess::frame` helper. An independent cursor scan verifies the R2000+ zero-Z bit, start/end x and y, thickness and final extrusion field. The frame body is 49 bytes; the default extrusion field occupies bit 364–365 and the object-data end is 368. The mutation changes that end to 364. Every physical payload bit outside the 32-bit size field remains unchanged.

ODA v5.4.1 §20.4.21 defines LINE’s R2000+ coordinate layout, followed by thickness and extrusion. This generated control exercises one bounded field boundary; it does not qualify independent-producer/native interoperability.

The focused CTest passed 1/1 under AddressSanitizer in 0.43 seconds. Direct output:

```text
AC1021 LINE extrusion field truncation and retry: PASS objectBytes=49 fieldBits=364..365 objectDataEnd=368->364 changedOutsideField=0
```

The `DRW_Line::parseDwg` span SHA-256 is `0263543b548a3c5481c6327ba0a84d079f92094186bd300abc018638e2f10d9e`; the committed parser source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. Test source SHA-256: `20addcedb1d58e31ff993889f3918607e0a2ff6fab8e544f2d0f7092c2bc1d12`. See the [JSON receipt](parser-security-ac1021-line-extrusion-truncation-2026-12-04.json) for commands, exact mutation and limits.
