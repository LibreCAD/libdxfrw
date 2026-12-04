# AC1024 MLEADER leader-line count receipt

**Result:** the generated AC1024 MLEADER parser accepts a root containing 5,000 leader lines, each with two finite points. A one-bit same-width mutation to 5,001 is rejected before root leader-line vector reservation or line traversal. The parser clears previous state and accepts a corrected one-line root on the same instance under AddressSanitizer.

The positive body was emitted by `dwgWriter24::encodeEntity`, extracted with `DwgObjectFrame`, and scanned independently. The scanner confirms the count and walks all 5,000 line records in the current local writer representation. The parser then reads the complete body and publishes all lines and points. The body is 163,008 bytes. ODA §20.4.86 documents a BL number-of-leader-lines field followed by repeated line records; 5,000 is the local reader ceiling, not a DWG format maximum.

This is generated writer/parser consistency evidence, not an independent-producer wire qualification. The ODA description includes per-line break-info and segment-index fields that the current model/writer/parser representation does not encode. The scanner follows that local representation, so it does not establish interoperability for those line records. The test parses the mutated entity body directly without recomputing the frame CRC or exercising the outer file parser. A null MLEADER style handle leaves graph closure and native annotation behavior unqualified.

The focused ASan CTest passed 1/1 in 0.71 seconds; direct output:

```text
AC1024 MLEADER leader-line count and retry: PASS positiveCount=5000 mutatedCount=5001 objectBytes=163008 changedCountBits=1
```

The tested `parseMLeaderRoot` helper span SHA-256 is `ed474d600a5e0c62526a24b4a830447fa6ed42847f0922e5143216f634aaa1a6`; the committed source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. Test source SHA-256: `e6ebccbd0ce79befc1dd1d306779fdfb82c7ecf467c99289b8468d1efed5c81a`. See the [JSON receipt](parser-security-ac1024-mleader-leader-line-count-2026-12-04.json) for exact provenance and limits.
