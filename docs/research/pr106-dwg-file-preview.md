# DWG file preview discovery

ODA 5.4.1 §14.2 describes the R13C3 and later file preview sentinel, length, directory and payloads. The header seeker and directory offsets are physical file positions. File previews are separate from `BLOCK_HEADER` previews.

`dwgR::getPreview()` checks for a bounded file preview. The overload taking `std::vector<DRW_DwgPreviewChunk>&` returns directory entries in source order, including code 1 header bytes. Codes 2 and 3 are the documented bitmap and metafile entries. Code 6 carries PNG bytes in the pinned R2013 and R2018 files; all payloads remain opaque. The output stays unchanged on failure. Pre-R13C3 images, unknown-only directories and malformed ranges are not accepted. The existing maximum DWG buffer size bounds the section.

The synthetic control checks missing or malformed sentinels, size, directory, overlap, truncation and retry. Four hash pinned files match LibreDWG 0.15's extracted thumbnail chain byte for byte: AC1021/24 contain 80 header bytes and 25,128 image bytes; AC1027/32 contain 80 header bytes and 1,413 image bytes. Hashes are in the witness script. Run:

```sh
python3 -B tests/dwg_preview_witness.py \
  --reader build/tests/libdxfrw_dwg_preview_tests \
  --dwgread /path/to/dwgread --directory /path/to/witnesses
```

`dwgRW::writeDwgFilePreview` writes R2000 previews during the write callbacks.
It accepts codes 1, 2 and 3, rebuilds physical offsets, and rejects empty or
oversized directories and unsupported codes. Repeated calls are refused.
The test also replays the AC1021/24 bitmap witnesses to AC1015 and compares
the chunks with LibreDWG. Run the command above with `--replay-ac1015` to
repeat that check. R2004 and later output, including PNG, remains open.
