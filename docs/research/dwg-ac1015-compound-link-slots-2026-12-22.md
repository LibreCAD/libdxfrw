# AC1015 compound link slots

ODA v5.4.1 §§20.4.1–20.4.2 define the R2000 Nolinks bit and the
optional previous/next soft pointers. The implicit form assumes adjacent
handles. The writer stages explicit pointer slots for compound parents and
SEQEND records, and can therefore leave the following handle occupied.

The regression creates a POLYLINE at 0x100, VERTEX records at 0x101 and
0x102, SEQEND at 0x103, and an unrelated DICTIONARY at 0x104. The previous
writer rejected the file during deferred block-control emission. A plain
LINE with an occupied immediately following handle still refuses and leaves
the prior destination unchanged.

The [independent check](../../tests/dwg_ac1015_compound_link_reference.py)
uses LibreDWG to verify the parent, vertex and SEQEND ownership, the explicit
null links at the boundaries, the link between vertices, the coordinates,
and the unrelated dictionary identity. Run it with

    python3 -B tests/dwg_ac1015_compound_link_reference.py \
      --probe <build>/tests/libdxfrw_dwg_ac1015_compound_link_slots_tests \
      --dwgread <path>/dwgread

The C++ regression runs without LibreDWG. CMake registers the independent
check when `dwgread` is available. This generated control establishes the
specific link boundary and does not qualify arbitrary compound graphs.
