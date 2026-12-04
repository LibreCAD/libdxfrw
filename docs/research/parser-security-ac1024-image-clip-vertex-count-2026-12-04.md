# AC1024 IMAGE clip-vertex count receipt

**Result:** the generated AC1024 IMAGE parser accepts a polygon clip boundary with 100,000 vertices. A one-bit same-width mutation of the BL 91 count to 100,001 is rejected before clip-path reservation or vertex traversal. The parser clears previous IMAGE state and accepts a corrected three-point polygon on the same instance under AddressSanitizer.

The positive body was emitted by `dwgWriter24::encodeEntity`, extracted with `DwgObjectFrame`, and independently scanned. The scanner confirms clip boundary type 2 and reads all 100,000 finite 2RD points. The extracted body is 1,600,045 bytes. ODA §20.4.80 specifies the polygon count and repeated point layout; 100,000 is the local reader ceiling, not a DWG format maximum.

The mutated entity body is parsed directly; the test does not recompute the object-frame CRC or exercise the outer file parser. IMAGEDEF and image-reactor handles are null in this count fixture, so it does not qualify dependency graph closure, raster data, native rendering or independent-producer interoperability.

The focused ASan CTest passed 1/1 in 1.04 seconds; direct output:

```text
AC1024 IMAGE clip-vertex count and retry: PASS positiveCount=100000 mutatedCount=100001 objectBytes=1600045 changedCountBits=1
```

Parser source span SHA-256: `f881f2c83b14d01829d4bde18331443a76d19b2b9c2ecd42e2444bccf923a4df` (committed blob `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`). Test source SHA-256: `e1a77a1f634ecb3b53c0b0182ddd31bc6f978771de641aa238991e2a0b689880`. See the [JSON receipt](parser-security-ac1024-image-clip-vertex-count-2026-12-04.json) for hashes and exact checks.
