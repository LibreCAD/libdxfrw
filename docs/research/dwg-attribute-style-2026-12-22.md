# DWG attribute style references

The R2000 bounded INSERT writer now accepts a named attribute style only
when its handle matches a registered text STYLE. Unknown names, mismatched
handles and shape styles remain ineligible. The reader resolves the outer
ATTRIB style when staging the compound record and resolves embedded MTEXT
and ATTDEF styles independently.

The [legacy chain regression](../../tests/dwg_legacy_insert_chain_tests.cpp)
checks named references and rejects a mismatched handle. The
[embedded regression](../../tests/dwg_mtext_r2018_extents_tests.cpp)
checks distinct outer and nested styles on ATTRIB and ATTDEF. LibreDWG
0.15 independently read the generated R2000 control and resolved all
three attribute references to ISO3098.

Reproduce the independent R2000 check with the test's retained output.

```sh
build/tests/libdxfrw_dwg_legacy_insert_chain_tests --keep
dwgread -O JSON -o /tmp/attribute-styles.json <output-directory>/named-style-inserts.dwg
python3 tools/research/check_dwg_legacy_attribute_styles.py /tmp/attribute-styles.json
```

The LibreCAD prototype also assigns the outer ATTRIB style handle when
downgrading multiline text to a single-line R2000 attribute. Apply
`librecad-107-attribute-style.patch` after the SHAPE handle-gap patch.
