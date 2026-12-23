# Named-block ATTDEF profile

A named block contains a LINE and two single-line ATTDEFs. Three model-space
INSERTs reference the block, including one with two attributes and one with a
single attribute. The definitions exercise distinct prompts, defaults, tags,
positions, heights, rotations and flags using STANDARD style.

The independent DXF oracle creates ASCII and binary drawings with ezdxf,
checks block ownership and fields, and checks both projected encodings and
public callbacks. Corrupted definition prompts and attribute values must be
rejected. The DWG oracle checks generated files with LibreDWG and the public
reader, then repeats those checks after same-version ODA resaves. It checks
block membership, child ownership, references, sequence boundaries and
AC1015 chain neighbors.

The ATTDEF harness shares the attributed INSERT witness and oracle, with
definitions enabled for this profile. The ODA resaves derive from generated files. Multiline definitions, custom
styles, annotative data, arbitrary block graphs and independent producer
fixtures remain outside this profile.

```sh
ctest -R 'libdxfrw_(independent_dxf_attdef_profile|dwg_attdef_profile_oda)$' --output-on-failure
```
