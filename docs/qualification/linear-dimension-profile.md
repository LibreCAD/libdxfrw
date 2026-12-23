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
