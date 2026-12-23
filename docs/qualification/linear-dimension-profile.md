# Linear dimension DWG qualification

The profile covers horizontal model-space linear dimensions with planar
definition and text points, explicit text, layer 0 and STANDARD or one named
DIMSTYLE. It uses a null anonymous-block reference. Existing anonymous blocks,
other dimension types, overrides and general ownership graphs remain outside
this profile.

LibreDWG checks the physical geometry, model-space membership, style references
and the null hard-pointer role. ODA resaves each drawing, generating an
anonymous block whose identity is checked independently. The oracle also
checks callbacks and replays each generated drawing after inserting a decoy
DIMSTYLE to exercise destination style remapping.
