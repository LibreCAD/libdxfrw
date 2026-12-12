# Coverage matrix (heuristic, name-scan based)

| ODA | type | dwg_decode | dwg_encode | dxf_read | dxf_write |
|---|---|---|---|---|---|
| 3 | TEXT | x | x | x | x |
| 4 | ATTRIB | x | x | x | x |
| 5 | ATTDEF | x | x | x | x |
| 6 | BLOCK | x | x | x | x |
| 7 | ENDBLK | - | - | x | x |
| 8 | SEQEND | x | x | x | x |
| 9 | INSERT | x | x | x | x |
| 10 | MINSERT | x | x | x | x |
| 11-15 | VERTEX | x | x | x | x |
| 16-17 | POLYLINE | x | x | x | x |
| 18 | ARC | x | x | x | x |
| 19 | ARC_DIMENSION | x | x | x | x |
| 20 | CIRCLE | x | x | x | x |
| 21 | LINE | x | x | x | x |
| 23 | DIMENSION_ORDINATE | x | x | x | x |
| 24 | DIMENSION_LINEAR | x | x | x | x |
| 25 | DIMENSION_ALIGNED | x | x | x | x |
| 26 | DIMENSION_ANGULAR_3PT | x | x | x | x |
| 27 | DIMENSION_ANGULAR_2LINE | x | x | x | x |
| 28 | DIMENSION_RADIUS | x | x | x | x |
| 29 | DIMENSION_DIAMETER | x | x | x | x |
| 30 | LARGE_RADIAL_DIMENSION | x | x | x | x |
| 31 | POINT | x | x | x | x |
| 33-34 | POLYLINE_PFACE_MESH | x | x | x | x |
| 35 | SOLID | x | x | x | x |
| 36 | TRACE | x | x | x | x |
| 37 | SHAPE | x | x | x | x |
| 38 | VIEWPORT | x | x | x | x |
| 39 | ELLIPSE | x | x | x | x |
| 40 | SPLINE | x | x | x | x |
| 41 | REGION/3DSOLID/BODY | x | x | x | x |
| 42 | RAY | x | x | x | x |
| 43 | XLINE | x | x | x | x |
| 44 | DICTIONARY | x | x | x | x |
| 45 | DICTIONARYWDFLT | x | x | x | x |
| 46 | MTEXT | x | x | x | x |
| 47 | LEADER | x | x | x | x |
| 48 | MLEADER | x | x | x | x |
| 49 | TOLERANCE | x | x | x | x |
| 50 | MLINE | x | x | x | x |
| 52 | BLOCK_HEADER | x | x | x | x |
| 54 | LAYER | x | x | x | x |
| 56 | STYLE | x | x | x | x |
| 58 | LTYPE | x | x | x | x |
| 60 | VIEW | x | x | x | x |
| 62 | UCS | x | x | x | x |
| 64 | VPORT | x | x | x | x |
| 66 | APPID | x | x | x | x |
| 68 | DIMSTYLE | x | x | x | x |
| 70 | VIEWPORT_ENTITY_HEADER | x | x | - | - |
| 71 | AcDbAnnotScaleObjectContextData | - | - | x | - |
| 72 | GROUP | x | x | x |   |
| 73 | MLINESTYLE | x | x | x | x |
| 74 | DICTIONARYVAR | x | x | x | x |
| 75 | HATCH | x | x | x | x |
| 76 | FIELD | x | x | x | x |
| 77 | FIELDLIST | x | x | x | x |
| 78 | GEODATA | x | x | x | x |
| 79 | IDBUFFER | x | x | x |   |
| 80 | IMAGE | x | x | x |   |
| 81 | IMAGEDEF | x | x | x |   |
| 82 | IMAGEDEF_REACTOR | x | x | x |   |
| 83 | LAYER_INDEX | x | x | x |   |
| 84 | LAYOUT | x | x | x | x |
| 85 | LWPOLYLINE | x | x | x | x |
| 86 | MLeaderAnnotContext | - | - | x | - |
| 87 | MLEADERSTYLE | x | x | x | x |
| 88 | OLE2FRAME | x | x | x | x |
| 89 | AcDbObjectContextData | - | - |   | - |
| 90 | PROXY | x |   | x | x |
| 91 | RASTERVARIABLES | x | x | x | x |
| 92 | SCALE | x | x | x | x |
| 93 | SORTENTSTABLE | x | x | x | x |
| 94 | SPATIAL_FILTER | x | x | x | x |
| 95 | SPATIAL_INDEX | x | x | x |   |
| 96 | TABLE | x | x | x | x |
| 97 | TABLECONTENT | x | x | x | x |
| 101 | TABLESTYLE | x | x | x | x |
| 102 | CELLSTYLEMAP | x | x | x | x |
| 103 | TABLEGEOMETRY | x |   | x | x |
| 104 | XRECORD | x | x | x | x |

Totals: dwg_decode 77/81, dwg_encode 75/81, dxf_read 79/81, dxf_write 70/81
