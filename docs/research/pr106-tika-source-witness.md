# PR 106: external DWG source comparisons

The optional `libdxfrw_dwg_tika_source_reference` test compares selected typed
fields against LibreDWG JSON. Inputs are **not redistributed** here. Obtain the
three files from the [pinned Apache Tika tree](https://github.com/apache/tika/tree/3fcf0bcd4224f243ed074fe84948edbb8d431724/tika-parsers/tika-parsers-standard/tika-parsers-standard-modules/tika-parser-cad-module/src/test/resources/test-documents)
and verify the hashes in `tests/dwg_tika_source_reference.py`. The AC1027 and
AC1032 hashes also match attachments to [TIKA-3731](https://issues.apache.org/jira/browse/TIKA-3731),
submitted by Dan Coldrick. The drawing producers and redistribution rights are
unverified; the AC1024 sample's earlier provenance is unknown.

Configure with `-DLIBDXFRW_TIKA_DWG_DIR=/path/to/files` and
`-DLIBDXFRW_DWGREAD_EXECUTABLE=/path/to/dwgread`, build the test targets, then
run `ctest -R libdxfrw_dwg_tika_source_reference --output-on-failure` in the
build directory. Supply the LibreDWG runtime library path if your installation
requires it. The local oracle reported `dwgread 0.13.3.553_6d6a_dirty`; its
source checkout was `4acf33f7598dece15d3d161ddb17e7b5b0a534ea`.

The test pins record counts and compares field values and identities for
LAYOUT, MLINESTYLE, PLOTSETTINGS, DICTIONARY, DICTIONARYVAR, SCALE, SORTENTSTABLE
and XRECORD, plus TEXT and MTEXT primary fields. MLINESTYLE uses the inline
index before R2018 and the linetype handle in R2018, per ODA §20.4.73. A zero
count records absence only. The
AC1027 XRECORD comparison covers 5,169 records and 14,080 values; AC1032 covers
10 records and 607 values. These comparisons do not establish complete drawing
readability, graph closure, output fidelity, native CAD interoperability or
producer provenance. No sample or oracle code is included in the library.

The text comparisons cover 7 MTEXT records in AC1024 and 20 TEXT and 2 MTEXT
records in AC1027. The AC1032 sample contains no TEXT or MTEXT records.
