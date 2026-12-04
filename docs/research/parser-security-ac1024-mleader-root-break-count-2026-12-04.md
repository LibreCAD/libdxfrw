# AC1024 MLEADER root-break count receipt

**Result:** the generated AC1024 MLEADER parser accepts a root with 5,000 break start/end pairs. A one-bit same-width mutation to 5,001 is rejected before break-vector reservation or pair traversal. The parser clears previous state and accepts a corrected one-pair root on the same instance under AddressSanitizer.

The positive body was emitted by `dwgWriter24::encodeEntity`, extracted with `DwgObjectFrame`, and independently scanned. The scanner confirms the root fields and reads all 5,000 repeated point pairs. The body is 87,527 bytes. ODA §20.4.86 defines the BL pair count and repeated 3BD start/end points; 5,000 is the local reader ceiling, not a DWG format maximum.

The mutated entity body is parsed directly; the test does not recompute the frame CRC or exercise the outer file parser. The local MLEADER-style handle is null, so the control does not qualify style/object graph closure, native annotation behavior or independent-producer interoperability.

The focused ASan CTest passed 1/1 in 0.49 seconds; direct output:

```text
AC1024 MLEADER root-break count and retry: PASS positiveCount=5000 mutatedCount=5001 objectBytes=87527 changedCountBits=1
```

`parseMLeaderRoot` source span SHA-256: `5495d542ce846ddc1c700872b042b42791b7a71d03ef0066a161d33ec45cd623`; `DRW_MLeader::parseDwg` span SHA-256: `13d7b52b7a05690381af1a16c640322cf171103bf819856aac330cbeb63b6ae2` (committed source blob `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`). Test source SHA-256: `f73551aae6c2ffb44dc4973d1da51df4ebf463d5ca64d81c23ee7cb1c46b6739`. See the [JSON receipt](parser-security-ac1024-mleader-root-break-count-2026-12-04.json) for exact provenance and limitations.
