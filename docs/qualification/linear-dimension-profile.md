# Dimension DWG qualification

The profiles cover horizontal model-space linear, aligned, radial and diametric
dimensions with planar definition and text points, explicit text, layer 0 and
STANDARD or one named DIMSTYLE. Radial and diametric profiles include a nonzero
leader length. They use a null anonymous-block reference. Existing anonymous blocks,
other dimension types, overrides and general ownership graphs remain outside
these profiles.

LibreDWG checks the physical geometry, model-space membership, style references
and the null hard-pointer role. ODA resaves each drawing, generating an
anonymous block whose identity is checked independently. The oracle also
checks callbacks and replays each generated drawing after inserting a decoy
DIMSTYLE to exercise destination style remapping.

Angular, three-point angular and ordinate controls also check exact generated
and replayed geometry across six versions. ODA regenerates the angular placement
point, three-point dimension point and ordinate leader endpoint on resave.
The oracle checks those points against LibreDWG and checks their stability on
a second ODA resave. Original placement preservation through ODA remains
unqualified for these types. Ordinate controls exercise both axis flags.

## External drawing read comparison

The optional `libdxfrw_dwg_dimension_native_corpus` test compares public
callbacks against LibreDWG on seven versions of the [ACadSharp test sheet](https://github.com/DomCR/ACadSharp/tree/ba961f0b85957d6519b3d192a8b7dbf1655b2c74/samples).
The test pins each file's SHA-256 and checks all 77 dimension records by handle,
including subtype geometry, text, style, and text placement. It also checks
model-space membership, layer references and distinct anonymous block targets.
It covers R14 through R2018. The upstream repository is MIT licensed. The sample files are
provided separately and are not copied into this source release.

Configure `LIBDXFRW_ACADSHARP_DIMENSION_CORPUS` with the `samples` directory
from that revision and make `dwgread` available to CMake. Build
`libdxfrw_linear_dimension_profile_witness`, then run
`ctest -R libdxfrw_dwg_dimension_native_corpus --output-on-failure` in the build
directory. The comparison establishes read agreement for these files. It does
not establish their original producer or general writer interoperability.

The corpus also compares callback layer, dimension-style and picture-block
handle identities and wire roles with LibreDWG. The read-only
`dwgDimensionStyleHandle()` and `dwgDimensionBlockHandle()` accessors retain
the original links independently of resolved names. Dimension copies and
assignments preserve both handles, including their role and width metadata.
The default wire-profile test checks copying and assignment for nine dimension
types. This evidence covers the pinned source graphs and copy behavior.


The same pinned comparison checks seven LEADER and 21 TOLERANCE records.
It verifies public geometry, text, style names, layer links and model-space
membership. The LEADER check also verifies its annotation reference against
an MTEXT record, and TOLERANCE checks the DIMSTYLE handle and role. This
source-only evidence leaves output and general graph qualification open.


The pinned comparison also checks 105 MULTILEADER callbacks across seven
versions. It compares layer and MLEADERSTYLE handle roles, text and context
fields, attachment values, root geometry and leader-line fields against
LibreDWG. This evidence covers the source records and their model-space
membership.

The generated MULTILEADER tail control covers R2010, R2013 and R2018. It
checks zero roots, block-label text and handle roles, text direction,
justification, scale, and distinct context and entity attachment values.
When `dwgread` is available, the control also compares its output with
LibreDWG. The label reference is synthetic and graph closure remains open.

Three additional generated drawings use a named MLEADERSTYLE, its dictionary
owner, the standard text style and a leader line. The callback checks the
style links and geometry. With LibreDWG available, the control checks
model-space membership, dictionary ownership and the target types and roles
of the style and text-style references. The control also reads and writes
each drawing with an explicit caller-supplied style-handle mapping, checking
the resulting graph and geometry again. General graph closure and automatic
remapping remain outside this bounded generated profile.

The pinned seven-version corpus also contains two MLEADERSTYLE objects per
drawing. The comparison checks 14 public callbacks against LibreDWG, including
style fields, three colors, resource links, dictionary membership and owner
identity. The sample has one standard and one annotative dictionary entry.
This source profile does not establish arbitrary style resources or automatic
style remapping.
