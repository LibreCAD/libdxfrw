# Attributed INSERT profiles

Three model-space INSERTs reference a named block containing a LINE. Two
INSERTs own two and one single-line ATTRIBs respectively. The third has no
attributes. The profiles check tags, values, insertion points, heights,
rotation, STANDARD style, INSERT transforms and display properties.

The DXF oracle generates complete ASCII and binary drawings with ezdxf,
checks ownership and sequence boundaries, and independently reads both
projected encodings. The DWG oracle checks the generated files with LibreDWG
and public callbacks, then repeats both checks after same-version ODA
resaves. It verifies the named block, model-space membership, unique child
handles, ATTRIB and SEQEND ownership, and AC1015 chain neighbors.

The ODA resaves derive from generated files. Attribute definitions, multiline
attributes, custom styles, array inserts, nested blocks, EED, reactors and
arbitrary graphs remain outside these profiles.

```sh
ctest -R 'libdxfrw_(independent_dxf_attributed_insert_profile|dwg_attributed_insert_profile_oda)$' --output-on-failure
```
