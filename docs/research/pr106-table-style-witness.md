# TABLESTYLE source witness

The optional test compares the six hash-pinned `example_2000` through
`example_2018` files in the LibreDWG test-data directory with LibreDWG
minJSON. Hashes are recorded in `tests/dwg_libredwg_table_style_reference.py`.

For AC1015, AC1018 and AC1021 it checks the style header and ordered
data/title/header row fields. For AC1024, AC1027 and AC1032 it checks the
versioned prefix and selected table and cell style fields, including ordered
cell identities, margins, content fields and border counts. Each record's
handle and owner are checked. These comparisons cover the selected fields in
these files only. Complete nested-field, graph and native output qualification
remain open, including AC1018 raw replay.

Configure with `-DLIBDXFRW_LIBREDWG_TABLESTYLE_DIR=/path/to/libredwg/test/test-data`
and run `ctest --test-dir build -R '^libdxfrw_dwg_libredwg_table_style_reference$' --output-on-failure`.
Python and `dwgread` are required.
