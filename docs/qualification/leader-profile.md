# Unannotated LEADER qualification

The profile covers model-space LEADERs on layer 0, built-in linetypes, three
vertex counts, straight and spline paths, arrow and hook direction, normal and
offset vectors, and STANDARD and one named DIMSTYLE. It excludes annotation
objects, custom linetypes, EED and arbitrary ownership graphs.

The independent DXF oracle uses ezdxf to generate and inspect sparse and full
ASCII and binary documents, and checks callbacks and re-exports in six versions.
The DWG oracle checks physical fields, model-space membership, layer and
DIMSTYLE targets with LibreDWG, then repeats those checks on ODA resaves. It also
replays each drawing after inserting a decoy DIMSTYLE and tests rejection and
same-writer retry for a missing style. The no-annotation DWG profile uses zero
text-box dimensions because ODA normalizes those dimensions on resave.
Non-null DWG annotation references remain unsupported and are refused.
