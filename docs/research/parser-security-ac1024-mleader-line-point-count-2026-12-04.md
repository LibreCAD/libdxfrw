# AC1024 MLEADER leader-line point-count receipt

**Result:** the generated AC1024 MLEADER parser accepts one leader line with 5,000 points. A one-bit same-width mutation to 5,001 is rejected before point-vector reservation or coordinate traversal. The parser clears previous state and accepts a corrected one-point line on the same instance under AddressSanitizer.

The positive body was emitted by `dwgWriter24::encodeEntity`, extracted with `DwgObjectFrame`, and independently scanned. The scanner confirms one root and one leader line, then reads all 5,000 repeated 3BD points. The body is 43,805 bytes. ODA §20.4.86 specifies a BL number of points followed by repeated 3BD points; 5,000 is the local reader ceiling, not a DWG format maximum.

The mutated entity body is parsed directly; the test does not recompute the frame CRC or exercise the outer file parser. The local MLEADER-style handle is null, so the control does not qualify style/object graph closure, native annotation behavior or independent-producer interoperability.

The focused ASan CTest passed 1/1 in 0.44 seconds; direct output:

```text
AC1024 MLEADER line-point count and retry: PASS positiveCount=5000 mutatedCount=5001 objectBytes=43805 changedCountBits=1
```

The tested `parseMLeaderRoot` helper span SHA-256 is `ed474d600a5e0c62526a24b4a830447fa6ed42847f0922e5143216f634aaa1a6`; the committed source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. Test source SHA-256: `93eb01e5d36dd98c4d192c7f572bbfcd8fb7daa4ffd96b905664ce310dc79f3d`. See the [JSON receipt](parser-security-ac1024-mleader-line-point-count-2026-12-04.json) for exact provenance and limitations.
