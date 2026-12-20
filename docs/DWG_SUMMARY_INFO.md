# DWG SummaryInfo preservation

For AC1018 through AC1032, `dwgR::getRawDwgSummaryInfo` reads the bounded,
unencrypted `AcDb:SummaryInfo` section without requiring object-graph parsing.
It leaves the destination unchanged on failure. An ordinary read delivers the
section through `addRawDwgSection` when it can be read. Damaged optional
metadata is omitted while the remaining drawing continues to be read.

Pass the section to `dwgRW::writeRawDwgSection` during `writeObjects` to replay
it in the same DWG version. The writer checks the known field lengths and
required footer, rejects encrypted or mismatched versions and duplicate
sections, and records the physical summary address. The bytes remain opaque
to the raw API. The optional `drw_summary_info.h` helpers decode and edit
UTF-8 fields, ordered property pairs, time words, footer words and trailing
bytes. Pass the drawing's exact code page for AC1018. Unavailable mappings,
invalid text and unrepresentable edits are refused. A decoded model cannot be
re-encoded under a different DWG version. Raw replay remains the choice when
byte identity is required.

ODA specification 5.4.1 chapter 13 describes eight strings, three 8-byte time
fields, a count of property pairs and two 32-bit footer fields. The test
compares generated files in five versions with LibreDWG and checks four
hash-pinned source files in AC1021, AC1024, AC1027 and AC1032. Optional ODA
conversion to AC1032 checks the title, author, hyperlink base and property
values. Typed edits include non-ASCII text and are compared with LibreDWG
and ODA in all five versions for the short controls. Long, multi-block edits
are checked against LibreDWG in all five versions. AC1021 output keeps the
file-addressed SummaryInfo bytes contiguous and stores parity after them.
The reader checks the section CRC when physical and RS page sizes coincide.
The evidence covers the section, not full drawing graph preservation.

ODA File Converter can discard long SummaryInfo during resave. The same
behavior occurred on an original AC1021 Autodesk-labeled witness with a
265-character metadata payload. Its SHA-256 is
`3eb8c946863ca733a289813589ecee8ea383aa63b4c5fa2a22fe31feacf02f71`.
Long-value native interoperability remains unqualified. The witness is not
redistributed.

Run the focused tests with CTest. To enable the external witness and native
checks, configure with the paths below. The witness directory must contain
`AC1021.dwg`, `AC1024.dwg`, `AC1027.dwg` and `AC1032.dwg` with the hashes
listed in `tests/dwg_summary_reference.py`.

```sh
cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DLIBDXFRW_SUMMARY_WITNESS_DIR=/path/to/witnesses \
  -DLIBDXFRW_SUMMARY_ODA=/path/to/ODAFileConverter
cmake --build build --target libdxfrw_dwg_summary_section_tests
ctest --test-dir build -R '^libdxfrw_dwg_summary_(section|libredwg)$' --output-on-failure
```

The LibreDWG comparison is registered when `dwgread` is available. The native
converter is optional. The synthetic control also checks invalid input,
duplicate writes, a corrupted page, unchanged output on failure and retry.
