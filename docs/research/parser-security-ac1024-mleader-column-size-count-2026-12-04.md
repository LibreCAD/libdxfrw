# AC1024 MLEADER column-size count receipt

**Result:** the generated AC1024 MLEADER parser accepts 5,000 text column sizes. A one-bit same-width mutation to 5,001 is rejected before column-size vector reservation or traversal. The parser clears previous state and accepts a corrected one-column-size body on the same instance under AddressSanitizer.

The positive body was emitted by `dwgWriter24::encodeEntity`, extracted with `DwgObjectFrame`, and independently scanned through the detached string stream and all 5,000 encoded BD values. The parser publishes the text branch and all column sizes. The body is 1,340 bytes. ODA §20.4.86 documents the BL Column sizes count followed by repeated BD Column size values; 5,000 is the local reader ceiling, not a DWG format maximum.

The mutated entity body is parsed directly; the test does not recompute frame CRC or exercise the outer file parser. The local MLEADER-style handle is null, so the control does not qualify style/object graph closure, native annotation behavior or independent-producer interoperability.

The focused ASan CTest passed 1/1 in 0.04 seconds; direct output:

```text
AC1024 MLEADER column-size count and retry: PASS positiveCount=5000 mutatedCount=5001 objectBytes=1340 changedCountBits=1
```

The tested `parseMLeaderAnnotContext` helper span SHA-256 is `dc136dbeda3e5ae297fa2f01a5a90783d6e6a9a67bc443787934e29aa38e8d7d`; the committed source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. Test source SHA-256: `e0b4c773e8fd998985db0bd6c2b6acebc0623ed00eb70ee0dace77275871b04b`. See the [JSON receipt](parser-security-ac1024-mleader-column-size-count-2026-12-04.json) for exact provenance and limits.
