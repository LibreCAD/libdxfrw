# Basic geometry source witnesses

The optional check compares libdxfrw's typed DWG callbacks with the separately
saved ASCII DXF from [ACadSharp](https://github.com/DomCR/ACadSharp/tree/3b39e193e708ee3836f6b5f5520a9467dc41fc7b/samples)
and, when available, the independent LibreDWG decode. The MIT licensed sample
files are not redistributed. The SHA-256 pairs are pinned in
[the shared manifest](../../tests/acadsharp_witness.py).

For each of AC1021, AC1024, AC1027 and AC1032, the comparison matches 98 LINE,
40 POINT, 13 CIRCLE, 3 ARC, 1 ELLIPSE, 1 RAY, 1 XLINE, 14 SOLID and
1 3DFACE records as multisets. It checks coordinates,
radius, thickness, extrusion, edge flags and applicable angles within 1e-9. The four
versions share the same geometry. These samples have default thickness and
extrusion; the six-version generated wire controls exercise nondefault values.

With LibreDWG available, the source witness also checks callback identities,
explicit owner handles, layer handles and roles, layer names, and unique
physical block membership. Each of the four pinned versions contains 46
implicit model-space records and 126 explicitly owned block records in this
geometry profile. The oracle rejects altered callback links and missing block
membership. This is a bounded source graph check, and it does not qualify
arbitrary graph closure.

The same check covers 23 LWPOLYLINE records per version, with 21 implicit
model-space and two explicitly owned block records. It checks callback
identity, layer links and unique block membership, including mutation controls.

The pinned source check also compares 14 INSERTs and four owned ATTRIBs per
version. It checks block targets, sequence references, attribute ownership,
layer and style links, and the multiline attribute's embedded text. LibreDWG
truncates anonymous block names in this corpus, so the paired DXF supplies
the full name where the INSERT handle is present. Two INSERT handles per
version have no paired DXF record and use the independent DWG block name.
The optional ODA control `libdxfrw_dwg_mtext_r2018_attribute_style_native`
checks distinct host and embedded styles and text before and after resaving.

The source witness covers geometry fields in BLOCKS and ENTITIES. A separate
generated whole-file check writes default and explicit geometry in six DWG
versions for all nine types, then compares libdxfrw and, when available,
LibreDWG readback to
independent expected values. The generated check does not establish general
graph closure. Native CAD producer and consumer qualification remain open.

Save the pinned `sample_ACxxxx.dwg` and `sample_ACxxxx_ascii.dxf` as
`ACxxxx.dwg` and `ACxxxx.dxf` in one directory. Configure with
`-DLIBDXFRW_BASIC_GEOMETRY_WITNESS_DIR=/path/to/directory`, build, and run:

```sh
ctest --test-dir build -R '^libdxfrw_dwg_basic_geometry_witness_' --output-on-failure
```

If `dwgread` is on the path, CMake includes its comparison. Set
`LIBDXFRW_BASIC_GEOMETRY_DWGREAD` to select a specific executable.

Run the generated writer control with `ctest --test-dir build -R libdxfrw_dwg_basic_geometry_file_roundtrip --output-on-failure`.

## Text source witnesses

The same pinned pairs also match 29 TEXT and 36 MTEXT records per version
against DXF and, when available, LibreDWG. The check compares text, placement,
extrusion, size, rotation and alignment for TEXT; MTEXT checks the primary
placement, direction, dimensions, attachment, flow, spacing and background
flags. It normalizes DXF caret newlines, paragraph markers and Unicode escapes.
R2018 embedded context fields are excluded from the primary DXF fields.
With LibreDWG available, the source witness also checks the 65 text callback
identities, block membership, layer links and text-style handles, roles and
names per version. Negative controls reject altered style links. Rendering,
general graph closure and native CAD qualification remain open. Run
`ctest --test-dir build -R '^libdxfrw_dwg_text_witness_' --output-on-failure`.
# Native generated geometry

The optional `LIBDXFRW_ENABLE_ODA_BASIC_GEOMETRY` CMake control uses
ODA File Converter to open and resave the generated files, then compares
all modeled basic geometry fields with LibreDWG. Set
`LIBDXFRW_BASIC_GEOMETRY_ODA` to the converter executable if it is outside
PATH. `dwgread` must also be available.

The five AC1018–AC1032 files cover all nine basic entity types and both
default and nondefault values. AC1015 uses the explicit legacy chain
provider for the same nine types with nonconsecutive handles. The native
resave preserves all 18 entities and their tested fields.

Unplanned AC1015 output remains unqualified. In a separate native probe,
single-entity files were rejected with a dictionary-to-entity cast error.
The implicit link mode assumes adjacent handles and lacks the explicit
boundary links used by the qualified chain. A pilot that wrote null links
for every entity opened successfully but retained only the first entity.
Do not treat native open alone as proof of graph preservation.

## Generated model-space graph

The generated file check now also uses LibreDWG's JSON object records to
verify the physical graph for the nine basic entity types. It checks unique
object identities, exact entity order and membership, model-space mode,
the layer-0 reference and its table-control ownership. For AC1015 it checks
the block boundaries and either explicit neighbor references or adjacent
implicit identities. The separately planned AC1015 case uses nonconsecutive
handles. The native control checks the same identities and layer before and
after ODA's AC2018 resave, using the destination format's block membership.
Corrupted identity, space, layer, neighbor and membership records are negative
controls for the graph checker.

This graph profile contains only model-space entities on layer 0. It does not
qualify arbitrary owners, reactors, extension dictionaries, named layers,
paper-space membership, producer files or native CAD applications.

## Named layers and block ownership

A second generated profile covers AC1018 through AC1032. It writes all nine
basic types twice in each of model space, paper space and one named block,
using two named layers. LibreDWG checks exclusive block membership, entity
order, space modes, explicit named-block owners, layer references and layer
table ownership. The same identities and geometry are checked after ODA
AC2018 resave. Negative controls corrupt an owner, layer and membership.
ODA may bind previously null plot-style and material references during resave.
The checker validates the target types when those references are present.

This control exposed malformed null handle roles in caller-supplied layers.
ODA rejected the generated drawings at the first named layer. Writer-layer
records now emit the required hard-owner extension-dictionary null and
hard-pointer xref, plot-style and material nulls. Direct `encodeDwg` retains
its existing untyped-null policy. The profile does not cover arbitrary
extension dictionaries, reactors, external references or producer files.

## Planned AC1015 named layers

The AC1015 model-space control now repeats the nine basic types on each of
two named layers, using the explicit legacy chain. LibreDWG checks the layer
table, all 18 identities, block boundaries, explicit neighbor links and
geometry. Corrupted space modes, layer references and boundaries are rejected.
An ODA AC2018 resave preserved the same identities, layer assignments and
geometry. The generated and resaved files had SHA-256 hashes
`84d35bf1bb93bf7985a51adfed288365995501ca4821a2c5cd11f66aff19950c` and
`f6dda236791027d912745e12c8df1599bf99f42c7701e726b6d83ffe517234dc`,
respectively. The modern resave uses block membership in place of legacy
neighbor links. The automated test covers the generated file; ODA resave is an
additional local interoperability check. Paper-space and named-block output
remain outside the AC1015 planned-chain profile.

## Planned AC1015 named block

The explicit block-content provider now accepts the nine basic geometry types
above. The generated control writes each type on two named layers in model
space and in one named block, with an attributed INSERT referencing that block.
LibreDWG checks the exact identities, layer references, block ownership and
legacy neighbor links, plus the INSERT, ATTRIB and SEQEND relationships. The
same graph and geometry survive an ODA AC2018 resave. The generated and resaved
SHA-256 hashes are
`955cc3f579bb5b5634d976ff116b0e6f0a30f83a191f4d3255fc4cda6297dc43` and
`99e53a18a3523dff48bd33afc7667f12044d16f150327619294921248096d30a`.
The automated test also rejects corrupted graph records, an unsupported text
plan and a derived entity supplied in place of the concrete planned type.
This geometry-only control excludes paper-space output, arbitrary block graphs
and text in the named block.

## Planned AC1015 named-block text

The same block-content profile also accepts concrete TEXT and MTEXT. The
generated control assigns different named layers and a registered text style.
LibreDWG checks text values, insertion points, heights, style references,
owners and neighbor links. The ODA AC2018 resave preserves the checked graph
and fields. The generated and resaved SHA-256 hashes are
`821120b8780efacb50573f8abbebae00ddd11d7df274cb55d7759af9a995fff8` and
`1c63fbce847bf6a587cd6b24b5f121af04acb625d0ca2fb5f06578c9c12e8145`.
Derived text entities remain excluded, and the control rejects a corrupted
style reference and text owner. Paper space and arbitrary block graphs remain
outside the planned profile.

## Planned AC1015 paper space

An optional paper-space provider declares concrete basic geometry, TEXT and
MTEXT alongside the model chain. Handles must be unique across all planned
spaces and compound children. Callbacks supply the declared paper entities in
order, with paper-space mode and no explicit parent. Compounds and opaque
replay in paper space remain unsupported.

The generated control writes each of the nine geometry types twice in model
space, a named block and paper space. It also writes TEXT and MTEXT in the
named block and paper space. LibreDWG checks
membership, layers, text styles, legacy links and the attributed INSERT graph.
The ODA AC2018 resave preserves the checked graph and geometry. The generated
and resaved SHA-256 hashes are
`2cc9e3331b97a04596cdc2755f0f67d00128e9160c18932a1ce64ebc889cf037` and
`2830d77400b769aa555a1b0139d10eeaeab482bac6f5cf60cadbf0dc09caf143`.
The resaved file uses explicit block membership in place of legacy links.

Refusal controls cover handle collisions, order and space mismatches, missing
members, unsupported types and a destination changed during staging. Failed
publication clears the last-frame receipt and preserves the destination.
General paper-space graphs and producer-file qualification remain open.
