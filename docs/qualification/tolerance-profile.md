# TOLERANCE qualification

The profile covers model-space TOLERANCE entities on layer 0, built-in
linetypes, plain text, insertion and direction vectors, and STANDARD and one
named DIMSTYLE. Custom ownership graphs, EED and other resources remain outside
the profile.

The independent DXF oracle uses ezdxf to generate and inspect sparse and full
ASCII and binary documents, and checks callbacks and re-exports in six versions.
The DWG oracle checks physical fields, model-space membership, layer and
DIMSTYLE targets with LibreDWG, then repeats those checks on ODA resaves. It also
replays each drawing after inserting a decoy DIMSTYLE and tests rejection and
same-writer retry for an unknown style.
