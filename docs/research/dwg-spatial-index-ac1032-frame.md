# AC1032 spatial-index frame

The pinned [ACadSharp sample](https://raw.githubusercontent.com/DomCR/ACadSharp/cde4339bffae054d426d0ed0479acb798572a4cd/samples/aec_objects/AecObjects.dwg)
contains a populated custom SPATIAL_INDEX. Its Git blob is
`cd161c3eedcad87625e69d62e3e2079e886b05c3`. The
[receipt](dwg-spatial-index-ac1032-frame-2026-12-22.json) records the source
and frame hashes, fields and replay scope. The sample's producer provenance
has not been established.

The frame was extracted from the decompressed object section by an independent
LibreDWG build at `d613631303af6599e1c36ef3a45c581c95fcc96c`. The
[instrumentation](../../tools/research/instrument_libredwg_spatial_frame.py)
checks the pristine decoder hash before inserting a bounded frame dump.
Type 775 identifies this sample's class only. It is not a general dispatch
constant. The test reads the frame independently at bit level and compares
the typed decoder and same-version opaque encoder with its contents.
The owner and reactor handles are compared by resolved identity. Truncation,
reset, retry and cross-version refusal are checked by the probe.

To reproduce, use a disposable checkout of the pinned LibreDWG revision and
its submodules, then build its `dwgread` with CMake. The source sample and
extracted frame are intentionally not redistributed.

```sh
python3 tools/research/instrument_libredwg_spatial_frame.py /path/to/libredwg/src/decode.c
mkdir -p /tmp/spatial-frames
LIBREDWG_FRAME_DUMP=/tmp/spatial-frames /path/to/dwgread -O minJSON /path/to/AecObjects.dwg >/dev/null
cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DLIBDXFRW_SPATIAL_INDEX_AC1032_FRAME=/tmp/spatial-frames/689011-775.bin
cmake --build build --target libdxfrw_dwg_spatial_index_frame_probe
ctest --test-dir build -R '^libdxfrw_dwg_spatial_index_ac1032_frame$' --output-on-failure
```

This establishes bounded frame decoding and same-version opaque replay.
It does not establish full AC1032 file support, general tree semantics,
member graph closure or cross-version output. The witness has zero member
handles despite its nonempty tree and binary payload.
