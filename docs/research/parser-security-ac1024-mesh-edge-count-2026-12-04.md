# AC1024 MESH edge-count guard receipt

**Result:** the generated AC1024 `DRW_Mesh` profile accepts 100,000 edges. A one-bit same-width mutation to 100,001 is rejected before edge reservation or traversal. The parser clears published state and accepts a corrected one-edge body on the same instance under AddressSanitizer.

The positive body was written by `dwgWriter24::encodeEntity`, extracted as an object frame, and independently scanned. It contains two finite vertices, 100,000 repeated `{0,1}` edge pairs, no faces, and no creases. The body is 150,025 bytes. The mutation changes exactly one bit within the edge-count BL.

This qualifies the local writer/parser resource guard only. ODA v5.4.1 does not specify the modern `AcDbSubDMesh` DWG body. Repeated edge connectivity is a count-boundary fixture, not a native geometry witness. The test parses the mutated entity body directly; it does not recompute the object-frame CRC or run the outer file parser.

The focused ASan CTest passed 1/1 in 0.61 seconds; the direct control reports:

```text
AC1024 MESH edge count and retry: PASS positiveCount=100000 mutatedCount=100001 objectBytes=150025 changedCountBits=1
```

Source method span SHA-256: `{method_hash}` (committed source blob `{source_blob}`). Test source SHA-256: `{test_hash}`. Full provenance, commands, and limitations are recorded in the [JSON receipt](parser-security-ac1024-mesh-edge-count-2026-12-04.json).
