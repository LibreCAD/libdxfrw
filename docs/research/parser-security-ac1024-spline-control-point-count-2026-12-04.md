# AC1024 SPLINE control-point count receipt

**Result:** the generated AC1024 SPLINE body accepts 999,998 control points, the largest structurally valid degree-one case under the current one-million-item knot bound. Changing only the same-width count to 1,000,001 is rejected before the reader consumes the count, reserves control vectors or traverses points. Prior parsed spline state remains intact, and the corrected body parses again on the same instance under AddressSanitizer.

The body was generated with the in-tree `dwgBufferW` bit writer. It contains one million increasing BD knot values and 999,998 finite zero 3BD control points without weights. An independent cursor scanner verifies both counts and walks every encoded value to the exact body end. The body is 9,000,011 bytes. ODA §20.4.40 documents the BL knot and control-point counts and their repeated fields; the one-million-item limit is local reader policy, not a DWG format maximum.

This test calls `DRW_Spline::parseDwgSplineBody` directly. It does not qualify a complete entity frame, outer file parsing, other degrees, independent-producer interoperability or native CAD behavior.

The focused ASan CTest passed 1/1 in 17.84 seconds; direct output:

```text
AC1024 SPLINE control-point count and retry: PASS positiveCount=999998 mutatedCount=1000001 objectBytes=9000011 changedCountBits=7
```

The tested `parseDwgSplineBody` helper span SHA-256 is `e2f4a27924e851a157a0eeab317c8daa0d548ea068ec6b8164293f9085701b48`; the committed source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. Test source SHA-256: `c52e166a0ff524516dced864bc94d5ea11df9c4e04faa68a56cd528b7ff43732`. See the [JSON receipt](parser-security-ac1024-spline-control-point-count-2026-12-04.json) for exact provenance and limits.
