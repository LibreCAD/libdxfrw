# DWG file preview discovery

ODA 5.4.1 §14.2 describes the R13C3 and later file preview sentinel, length, directory and payloads. The header seeker and directory offsets are physical file positions. File previews are separate from `BLOCK_HEADER` previews.

`dwgR::getPreview()` checks for a bounded file preview. The overload taking `std::vector<DRW_DwgPreviewChunk>&` returns directory entries in source order, including code 1 header bytes. Codes 2 and 3 are the documented bitmap and metafile entries. Code 6 carries PNG bytes in the pinned R2013 and R2018 files; all payloads remain opaque. The output stays unchanged on failure. Pre-R13C3 images, unknown-only directories and malformed ranges are not accepted. The existing maximum DWG buffer size bounds the section.

The synthetic control checks missing or malformed sentinels, size, directory, overlap, truncation and retry. Four hash pinned files match LibreDWG 0.15's extracted thumbnail chain byte for byte: AC1021/24 contain 80 header bytes and 25,128 image bytes; AC1027/32 contain 80 header bytes and 1,413 image bytes. Hashes are in the witness script. Run:

```sh
python3 -B tests/dwg_preview_witness.py \
  --reader build/tests/libdxfrw_dwg_preview_tests \
  --dwgread /path/to/dwgread --directory /path/to/witnesses
```

`dwgRW::writeDwgFilePreview` supplies a file preview during the write callbacks
for AC1015, AC1018, AC1021, AC1024, AC1027 and AC1032. It rebuilds physical
offsets and accepts codes 1, 2 and 3, plus code 6 for AC1027 and later.
Empty, oversized and unsupported directories and repeated calls are refused.
Modern previews are limited to one bounded section page. AC1021 uses a
contiguous raw page with separate RS parity and validates both before output.

Add `--replay-all` to the command above to compare 16 source/target pairs
against LibreDWG. Bitmap witnesses cover all six targets and PNG witnesses
cover AC1027 and AC1032. Synthetic tests cover invalid input, repeated calls,
and corruption of the raw page, parity and CRC.

ODA File Converter 27.1.0.0 opened and resaved the minimal generated file for all
six versions with audit disabled. The resaved preview chunks matched byte for
byte. Before the layer-0 hard-pointer fix, AC1015 and AC1027 failed native
readback even without a preview. This qualifies the minimal default-layer
profile only. Native qualification of other graphs and entities remains open.

To repeat the native check, add
`--oda-converter /path/to/ODAFileConverter` to the witness command above.
The converter is an optional external dependency. The check uses an isolated
temporary directory and fails if any version is rejected or changes its
preview.
