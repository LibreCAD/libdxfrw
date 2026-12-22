# AC1015 planned text links and style references

The opt-in model-space chain now admits concrete TEXT and MTEXT alongside
the existing geometry types. The plan fixes previous and next references
before publishing frame receipts. Derived text types such as ATTRIB remain
rejected by the exact-type check.

The shared writer now resolves a named MTEXT style through the registered
STYLE table, as it already does for TEXT. A named shape style is rejected.
The caller's original handle is restored after encoding.

The mixed TEXT, MTEXT and LINE control uses nonmonotonic handles and checks
the frame receipts and library readback. The optional
`dwg_legacy_text_chain_libredwg.py` test independently checks the serialized
links and both references to the named STYLE with GNU LibreDWG. The
text-style resolution test covers named MTEXT and shape-style rejection
across the supported versions.

The optional `dwg_legacy_compound_oda.py` control also checks TEXT, MTEXT
and three planned ATTRIBs before and after ODA conversion to AC1032. It
compares values, positions, heights, named styles and, for attributes, tags,
rotation and owners using LibreDWG. This covers the generated AC1015 profile
only and leaves other fields and general graph closure unqualified.

The coverage ledger routes TEXT DWG decoding to
`src/entities/drw_entities_embedded_text.cpp` and MTEXT DWG encoding to
`src/entities/drw_entities_common_writer.cpp`. These are the files defining
the respective methods. The earlier owner entries referred to files without
those DWG methods. The owner changes require review under the ledger's
comparison rules.

This is an opt-in model-space profile. It does not establish general
LibreCAD R2000 export support. The application still needs a complete
predeclared chain when an exposed compound frame would require later
relinking. Its frozen receipt must remain accurate.
