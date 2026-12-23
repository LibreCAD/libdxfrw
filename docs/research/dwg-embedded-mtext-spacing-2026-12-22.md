# Embedded MTEXT line spacing

ODA v5.4.1 §20.4.4 specifies the embedded MTEXT entity fields in a
multiline ATTRIB. Section 20.4.46 lists the R2000+ line-spacing style and
factor. The previous writer emitted zero for the style and the reader
discarded the field. Both now preserve the stored value, as the standalone
MTEXT codec does. The application may interpret zero as its default.

The [generated regression](../../tests/dwg_mtext_r2018_extents_tests.cpp)
writes three AC1032 attributes with styles 0, 1 and 2 and factor 1.25.
It verifies readback and a following entity. Before the fix the regression
failed. LibreDWG 0.15 independently read all three values from the generated
file. This is generated interoperability evidence and does not establish
producer provenance for arbitrary files.

The 2018 golden writer control changed from `eeba02e67dff8a5f159e8d9f` to
`c994d20df46fe33ddc05e49e`. Independent LibreDWG JSON comparison found
two embedded style values changing from 0 to 1, with each record gaining
one byte. All other decoded fields matched. The remaining 30 committed
and 29 local input manifests were unchanged.

Reproduce with a new output path and LibreDWG installed.

```sh
build/tests/libdxfrw_dwg_mtext_r2018_extents_tests --output /tmp/spacing-new.dwg
dwgread -O JSON -o /tmp/spacing-new.json /tmp/spacing-new.dwg
python3 tools/research/check_dwg_mtext_spacing.py /tmp/spacing-new.json
```
