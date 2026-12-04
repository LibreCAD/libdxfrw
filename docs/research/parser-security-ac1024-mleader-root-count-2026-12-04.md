# AC1024 MLEADER root-count receipt

**Result:** the generated AC1024 MLEADER parser accepts 5,000 leader roots. A one-bit same-width mutation to 5,001 is rejected before context-root vector reservation or root traversal. The parser clears previous state and accepts a corrected one-root body on the same instance under AddressSanitizer.

The positive body was emitted by `dwgWriter24::encodeEntity`, extracted with `DwgObjectFrame`, and independently scanned. The scanner confirms the root count and walks all 5,000 repeated root records, each with finite connection/direction coordinates and zero breaks or leader lines. The parser publishes all 5,000 roots. The body is 55,039 bytes. ODA §20.4.86 documents the BL root count and repeated root records; 5,000 is the local reader ceiling, not a DWG format maximum.

The mutated entity body is parsed directly; the test does not recompute the frame CRC or exercise the outer file parser. The local MLEADER-style handle is null, so the control does not qualify style/object graph closure, native annotation behavior or independent-producer interoperability.

The focused ASan CTest passed 1/1 in 0.48 seconds; direct output:

```text
AC1024 MLEADER root count and retry: PASS positiveCount=5000 mutatedCount=5001 objectBytes=55039 changedCountBits=1
```

The tested `parseMLeaderAnnotContext` helper span SHA-256 is `dc136dbeda3e5ae297fa2f01a5a90783d6e6a9a67bc443787934e29aa38e8d7d`; the committed source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. Test source SHA-256: `e681302eca3a06cf4b3b978a1af222715196603a8be19b569d142acee2c7a200`. See the [JSON receipt](parser-security-ac1024-mleader-root-count-2026-12-04.json) for exact provenance and limits.
