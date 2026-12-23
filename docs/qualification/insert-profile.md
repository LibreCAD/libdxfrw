# INSERT profiles

Three model-space INSERTs reference one named block containing a LINE. The
profiles cover uniform and nonuniform scale, rotation, a nondefault extrusion,
and display properties on layer 0. They contain no attributes or array cells.

The DXF oracle uses ezdxf to generate complete ASCII and binary drawings and
checks public callbacks and both projected encodings. The projection uses the
captured block and line. The DWG oracle checks generated files with LibreDWG
and public callbacks, then repeats the checks after same-version ODA resaves.
It checks block membership, INSERT target handles and model-space order.
AC1015 checks the legacy chain endpoints and interior neighbors.

The resaves derive from generated files. Attributed INSERTs, MINSERT grids,
nested blocks, custom references, EED, reactors, extension dictionaries and
arbitrary graphs remain outside this profile. Separate legacy compound tests
cover a bounded attributed case.

```sh
ctest -R 'libdxfrw_(independent_dxf_insert_profile|dwg_insert_profile_oda)$' --output-on-failure
```
