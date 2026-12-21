# INSERT and BLOCK_RECORD ownership

ODA v5.4.1 §20.4.9 specifies that INSERT owns its ATTRIB records and
SEQEND. Section 20.4.52 describes the BLOCK HEADER owned-entity list.
The writer now keeps those child frames out of the block's entity list and
retains the INSERT in its target block's reverse-reference list. R2000 uses
the top-level entity chain, including explicit links when handles are not
adjacent.

The optional LibreDWG checks compare four pinned source drawings and
independently decode generated drawings in six versions. The source pins are
from [LibreDWG d6136313](https://github.com/LibreDWG/libredwg/tree/d613631303af6599e1c36ef3a45c581c95fcc96c/test/test-data).
The source check verifies block membership and each child owner. The generated
check also verifies the reverse INSERT reference, ordered attributes, their
text and tags, and the following LINE. An optional ODA resave checks the same
ownership and attribute content for the generated six-version profile.
This does not qualify arbitrary compound entities or other native CAD workflows.
The generated 2000–2010 drawings also place a three-vertex POLYLINE after
the INSERT and before a LINE to check the surrounding entity links and
vertex ownership. The 2013 and 2018 checks cover INSERT and LINE only.

The six writer-control hashes changed. Independent LibreDWG decoding showed
that the 2004–2018 block lists lost only INSERT-owned ATTRIB and SEQEND
entries. For 2000 the writer also leaves a handle gap after the INSERT.
Comparing records in emission order after mapping the new handles to the
previous handles preserved every decoded field, apart from frame sizes and
indices. The original 30 committed and 29 local input-specific golden results
remained unchanged.

```sh
cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
  -DLIBDXFRW_LIBREDWG_COMPOUND_DIR=/path/to/libredwg/test/test-data \
  -DLIBDXFRW_DWGREAD_EXECUTABLE=/path/to/dwgread
cmake --build build --target libdxfrw_dwg_compound_owner_witness
ctest --test-dir build -R '^libdxfrw_dwg_libredwg_compound_owner_' --output-on-failure
```

Set `LIBDXFRW_COMPOUND_ODA` to the ODA File Converter executable to enable
the native resave test.
