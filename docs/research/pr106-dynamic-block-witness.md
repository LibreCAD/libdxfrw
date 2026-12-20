# AC1032 dynamic-block source witness

The pinned [LibreDWG corpus](pr106-libredwg-2018-polyline-witness.json)
contains four BLOCKLINEARPARAMETER, four BLOCKLINEARGRIP, nine
BLOCKSTRETCHACTION and four BLOCKFLIPACTION instances in
`2018/Dynblocks.dwg`. The SHA-256 is
`95cc558d02a2596d13ce2a8da30e22c734a5fba7e0ba990fcf203955674c7f88`.

The optional test compares typed records by handle with LibreDWG's minJSON
output. It checks the shared expression and element fields, parameter
endpoints, property connections and states, distance and value sets, and
grip locations, flags and orientations, and action dependencies, connections,
stretch references and offsets. The test uses LibreDWG DXF output for action
subclass names and connection groups, which minJSON does not distinguish
reliably. All 21 records must pass the typed decode checks. This establishes source-field evidence for this file only.
Producer provenance, graph closure, DXF output and native output remain open.

Configure with `-DLIBDXFRW_LIBREDWG_DYNAMIC_DIR=/path/to/libredwg/test/test-data`
and run `ctest --test-dir build -R '^libdxfrw_dwg_libredwg_dynamic_reference$'
--output-on-failure`. Python and `dwgread` are required.
