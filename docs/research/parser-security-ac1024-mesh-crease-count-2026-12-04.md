# AC1024 MESH crease-count guard receipt

**Result:** the generated AC1024 `DRW_Mesh` profile accepts 100,000 crease values. A one-bit same-width mutation to 100,001 is rejected before crease reservation or value traversal. The parser clears published state and accepts a corrected one-edge, one-crease body on the same instance under AddressSanitizer.

The positive body was written by `dwgWriter24::encodeEntity`, extracted as an object frame, and independently scanned. It contains two finite vertices, 100,000 repeated `{0,1}` edges, and 100,000 crease values of 1.0. The body is 175,029 bytes. The mutation changes exactly one bit within the crease-count BL.

This qualifies the local writer/parser resource guard only. ODA v5.4.1 does not specify the modern `AcDbSubDMesh` DWG body. Repeated edge connectivity is a count-boundary fixture, not a native geometry witness. The test parses the mutated entity body directly; it does not recompute the object-frame CRC or run the outer file parser.

The focused ASan CTest passed 1/1 in 0.93 seconds; the direct control reports:

```text
AC1024 MESH crease count and retry: PASS positiveCount=100000 edges=100000 mutatedCount=100001 objectBytes=175029 changedCountBits=1
```

Source method span SHA-256: `7491c7b6023bc94b719cedf4c180680564ce2f622c13eb84852732ae5d6f69b0` (committed source blob `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`). Test source SHA-256: `a5d78c1cf160128ee1d4479a80897b7023a7503f7261b291556dc50ed97a6bd6`. Full provenance, commands, and limitations are recorded in the [JSON receipt](parser-security-ac1024-mesh-crease-count-2026-12-04.json).
