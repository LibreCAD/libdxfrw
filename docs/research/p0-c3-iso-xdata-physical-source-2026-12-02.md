# ISO title-block XDATA source observation

This is partial evidence for `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.xdata-target-source`. The slice and the combined ISO output gate remain open. The observation does not establish the producer's intent, a safe repair, complete drawing closure, or native application behavior.

The local, untracked `/Users/dli/doc/dwg/title_block-iso.dwg` is AC1024 and has SHA-256 `b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2`. Its producer is unknown. The source investigation uses integration parent `22171ce24ee641d5cfabdacdf061f8c23aa9ae45`. A scratch checkout adds only the [frame-print diagnostic](p0-c3-iso-xdata-frame-trace-2026-12-02.diff), after `DwgObjectFrame::readAt` returns successfully; this does not change parser decisions or production output. The trace contains library-decompressed bytes, and this observation does not independently verify the library's decompression algorithm.

## Physical source and independent observations

The CRC-checked LWPOLYLINE source frame has handle `0x2103`, logical object offset 29229, 194 body bytes and 32 handle-stream bits. The diagnostic trace SHA-256 is `6462e16af550a1a046a42bbf22788a7158433b61fe2278ca23f3026775c6893b`. A separate LibreDWG 0.14 verbose decode reports CRC `0x6CDB` matching its calculated CRC for the same frame. Its verbose trace SHA-256 is `c264820279f76c29458e295bcee124fc4c66a26acdcb1813d1d93e3b255736fa`; its independently decoded JSON SHA-256 is `450b086f16867b618eaf586ab897138a750d91dfe9dd2b982448bcfb8eed79f0`.

A bit walk of the retained body locates object type 77 at bits 0–9, self handle `0x2103` at 10–33, EED length 17 at 34–43, and application hard-pointer `0x1FB` at 44–67. Bits 68–203 contain `46 01 00 47 58 00 00 00 05 00 00 00 00 00 00 05 4B`: code 70 value 1, code 71 value 88, and code 5 followed by the eight-byte big-endian value `0x54B`. Bits 204–205 terminate the EED list. LibreDWG reports the application as `AcDbBlockRepETag` and independently decodes the same values and target.

The 501 entries printed from the libdxfrw object map are strictly increasing, as are the 501 entries printed by LibreDWG. The two sequences agree, and both skip directly from `0x279` to `0x930`; neither contains `0x54B`. The independent JSON object inventory likewise has 501 unique handles and no `0x54B`. This is evidence that the target is absent in this source, not proof that the source is producer-authentic or that the target was never meaningful in another context.

ODA v5.4.1 §28 describes EED code 5 / DXF group 1005 as an eight-byte entity-handle reference. The reviewed ODA PDF has SHA-256 `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`. Autodesk's [1005 group-code reference](https://help.autodesk.com/cloudhelp/2021/ENU/AutoCAD-DXF/files/GUID-8243079C-B44F-493A-BAF7-1D11A6E6C78C.htm) describes soft-pointer behavior, and its [extended-data reference](https://help.autodesk.com/cloudhelp/2020/ENU/AutoCAD-DXF/files/GUID-A2A628B0-3699-4740-A215-C560E7242F63.htm) describes translation and audit treatment for unmatched drawing handles. Neither source explains this application's producer-specific use or establishes whether an external or historical identity was intended. Do not relabel, replace, drop, or repair the value from this observation alone.

An **uncommitted exploratory** candidate based on `b7715e528` widened unrelated ISO plot/material output checks and produced ASCII and Binary DXF solely for diagnosis. In both, ezdxf 1.4.5 observes LWPOLYLINE `23BF` with `AcDbBlockRepETag` 1071 value 88 and group 1005 `54B`; neither output contains an entity `54B`. ASCII SHA-256 `e181076b6d5029cea6d1daf757f249758411df8db06f1bcf16f4082cd5eeff96`, Binary `b4b94fb70864f6e94c81aa7d9088fd49d55f385dbb72641917f1683c7f3b0545`. These outputs are not qualified artifacts and are not evidence for current production admission. A separate peer observed VIEWPORT source ACI 250 versus output 256 while its truecolor payload matched; appearance semantics remain unverified.

The parent `22171ce24` diagnostic build still refuses this drawing at LAYER output before an XDATA-specific finalizer can be isolated. This establishes neither a dedicated `0x54B` refusal nor a corrected-output retry. Strict full ISO admission remains closed until graph, named-block LINE/EED, XDATA identity and combined output gates are all satisfied.

## Reproduction and controls

From a checkout containing this receipt, preserve the later-added diagnostic and verifier, then create a disposable checkout at `22171ce24` and build without changing compiler warning policy:

```sh
cp docs/research/p0-c3-iso-xdata-frame-trace-2026-12-02.diff /tmp/iso-frame-trace.diff
cp tools/research/verify_iso_xdata_source.py /tmp/verify-iso-xdata-source.py
git clone --no-hardlinks . /tmp/iso-221-source
git -C /tmp/iso-221-source checkout --detach 22171ce24
cd /tmp/iso-221-source
git apply /tmp/iso-frame-trace.diff
cmake -S . -B /tmp/iso-trace-build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DLIBDXFRW_BUILD_TESTS=OFF -DLIBDXFRW_BUILD_DOC=OFF
cmake --build /tmp/iso-trace-build --target dwg2dxf -j 4
/tmp/iso-trace-build/dwg2dxf/dwg2dxf /Users/dli/doc/dwg/title_block-iso.dwg -y -d -v2010 /tmp/iso-should-refuse.dxf > /tmp/iso-trace.log 2>&1
/opt/homebrew/bin/dwgread -O JSON -o /tmp/iso-source.json /Users/dli/doc/dwg/title_block-iso.dwg
/opt/homebrew/bin/dwgread -v4 -O JSON -o /tmp/iso-verbose.json /Users/dli/doc/dwg/title_block-iso.dwg > /tmp/iso-peer.log 2>&1
python3 -B /tmp/verify-iso-xdata-source.py --source /Users/dli/doc/dwg/title_block-iso.dwg --frame-trace /tmp/iso-trace.log --map-trace /tmp/iso-trace.log --peer-json /tmp/iso-source.json --peer-trace /tmp/iso-peer.log --mutation-controls
```

The converter's nonzero status is expected. The verifier checks the source digest, body bounds and bit positions, the two complete ordered maps, application identity and independent typed EED. Optional repeated `--output` arguments use ezdxf to inspect the two pinned exploratory outputs above; that is diagnostic comparison, not production admission.

The verifier’s `--mutation-controls` option changes the captured target bytes, truncates the captured frame, substitutes a source-map handle, and duplicates an independent-map handle. All four malformed traces were rejected, and retry with unchanged traces passed. The verifier also refuses to run under `python -O`, which would otherwise remove its assertions. These are mutations of captured diagnostics, not corrupt DWG fixtures, source parser mutation tests, writer transaction tests, or a producer-specific semantic proof. Future work must determine the intended `AcDbBlockRepETag` role and its missing target using suitable producer evidence, then prove explicit handling, staged reference identity, destination preservation and corrected same-adapter retry. All combined and broader output/native gates remain open.
