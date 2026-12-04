# AC1024 LEADER point-count receipt

**Result:** the generated AC1024 LEADER parser accepts 5,000 vertices. A one-bit same-width mutation to 5,001 is rejected before point-vector reservation or traversal. The parser resets its previous state and accepts a corrected one-point entity on the same instance under AddressSanitizer.

The positive entity was emitted by `dwgWriter24::encodeEntity` and extracted with `DwgObjectFrame`. An independent cursor scanner parses common entity data, locates the BL point count and walks every one of the 5,000 encoded 3BD points. The full entity parser publishes all vertices. The body is 83,763 bytes. ODA §20.4.47 documents the BL `numpts` field followed by repeated 3BD points; 5,000 is the local reader ceiling, not a DWG format maximum.

The mutated entity body is parsed directly after frame extraction; the test does not recompute CRC or exercise the outer file parser. The control does not qualify independent-producer/native interoperability, associated annotation behavior or dimension-style graph closure.

The focused ASan CTest passed 1/1 in 0.42 seconds; direct output:

```text
AC1024 LEADER point count and retry: PASS positiveCount=5000 mutatedCount=5001 objectBytes=83763 changedCountBits=1
```

The tested `DRW_Leader::parseDwg` span SHA-256 is `0bf62a59a83d138ccf1f9f7707956d3f8cfc11dd3ab4302d80817a3eeb452215`; the committed source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. Test source SHA-256: `7534c57b5c25ace660ae3d719181e8d3a97b439a814d0d9a0f0718b43d3175bd`. See the [JSON receipt](parser-security-ac1024-leader-point-count-2026-12-04.json) for exact provenance and limits.
