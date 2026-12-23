# Private DWG safety test migration

## R2007 TABLE controls

Apply `librecad-107-r2007-table-profile.patch` to the pinned LibreCAD
checkout when running the two R2007 ACAD_TABLE cell tests. Their synthetic
frames use the AutoCAD 2007 layout, so the test reader selects that producer
profile. Real files still require normal AppInfo classification. Both controls
pass with the standalone provider. The incomplete-cell control checks that the
INSERT shell, table style, grid and previously decoded cells survive while
semantic completeness is cleared.

The standalone `libdxfrw_dwg_object_vectors` regression also checks an
unreadable optional cell string and a successful same-object retry. These
results qualify the two named controls only. The full private LibreCAD suite
still has inaccessible test interfaces and remains unqualified.

The bundled LibreCAD suite cannot compile unchanged against the standalone
provider. A syntax-only compile with the error limit disabled reports 153
errors. Of these, 95 refer to the old block-walk outcome type, 38 to the
old disowned-child set, and 10 to writer omission accounting. The remaining
errors concern explicit link flags, reader helpers and expressions whose
return types changed. These are diagnostic counts, not counts of lost tests.

The public-facade equivalent of the bundled test named
“DWG writer rollback invalidates its last frame receipt” is
`tests/dwg_facade_rollback_receipt_tests.cpp`. It checks receipt invalidation,
caller-handle restoration, successful retry and a single readback entity for
AC1015 through AC1032. Its sanitizer selection also passes.

The bundled “DWG writer rejects standalone attribute entities” case is
also covered by `tests/dwg_facade_attribute_ownership_tests.cpp`. The
public test checks both ATTRIB and out-of-block ATTDEF across six versions
and verifies that a failed write preserves the existing destination.

The public test in `tests/dwg_facade_rollback_receipt_tests.cpp` also
checks that a staged class instance disappears on transaction rollback.
After CLASSES emission, an existing definition can be reused while new
definitions and instances are refused. The facade callbacks exercise both
policies on all six writer versions. The test reads the emitted class report
to check source metadata, including the extended fields where the version
supports them. A failed raw replay removes its predeclared instance while
retaining the definition. A speculative retry restores the public skip
counter on rollback. These checks cover observable behavior without exposing
the private writer probe. They do not establish equivalence for every
raw-object replay assertion in the bundled suite.

Continue mapping private cases to observable behavior before replacing the
bundled test target. Block-walk and disowned-child tests need equivalent
publication and ownership assertions. The old per-reason `leftOut()` map
is intentionally empty in the standalone facade, so omission tests need
an explicit decision about equivalent public diagnostics and retained data.
The remaining private suite has yet to compile or qualify.


## Missing-layer application data

The public facade test in `tests/dwg_facade_rollback_receipt_tests.cpp`
checks both EED application orders across the six writer versions. The
standalone writer refuses the entity with an unresolved layer and preserves
the destination. The same writer then succeeds with the resolved application.
This differs from the bundled test, which drops the unresolved application
and reports three per-reason omissions. The standalone `leftOut()` map is
intentionally empty. The bundled layer-level omission and per-reason counts
remain unqualified.

## Wide EED layer references

The same public facade test covers the bundled wide-reference case. An
unchanged AC1032 reference retains its eight-byte value and source version
after readback. Changing the target to AC1027 or editing the layer name
refuses the write and preserves the destination. A subsequent AC1032 write
on the same writer succeeds. The bundled behavior of omitting the data and
reporting a per-reason count remains unqualified.

## Journalled compound ownership

`libdxfrw_dwg_journalled_compound_isolation` exercises synthetic AC1018
BLOCK_RECORD scopes through the reader's block and entity passes. The
observable assertions use the public interface callbacks and frame receipts.
For INSERT and POLYLINE, both named blocks and model space are covered with
the two parent orders. Each has a valid control and cases where the first
child, last child or SEQEND names another parent. The valid independent
group and line must publish once, the rejected group must never publish,
and callback order and staged-state cleanup are checked.

The fixture also exercises child-first, owner-first, foreign-child-before-owner
and interleaved BLOCK_RECORD lists. The journal walk defers listed children
until their parents have been processed, preserving the order of top-level
callbacks. The 96 combinations cover both compound types, named blocks and
model space, three foreign-child positions and valid controls. The public
checks verify callback order, independent group publication, rejected-group
nonpublication and frame dispositions.

This remains a bounded synthetic equivalent of the bundled journalled
compound cases. It does not establish that the entire bundled suite compiles
against the standalone provider or that every private assertion is equivalent.

## Shared INSERT children

The shared-child control covers ATTRIB and SEQEND references in named blocks
and model space, with parent-first and child-first walks. When the owner comes
first, it publishes and the conflicting INSERT is rejected. When the conflicting
INSERT comes first, both are rejected, matching the bundled shared-ATTRIB test.
An independent INSERT and the following LINE publish once. A separate control
checks that a malformed child reference cannot consume a LINE in either slot.

## INSERT targeting an erased block

The public `libdxfrw_dwg_erased_insert_target` control covers the bundled
“DWG INSERT that places an erased block record is rejected” case. It checks
block walks and entity sweeps in AC1018, AC1021, AC1024, AC1027 and AC1032.
An erased target produces no INSERT callback, a failed frame receipt and an
error identifying the source offset, INSERT and target. The live control
publishes once with the resolved block name. The full bundled suite remains
uncompiled.

## Staged frame custody

The public `libdxfrw_dwg_staged_frame_custody` control uses an indexed source
frame and the reader's actual lease transitions. It checks restoration to the
source map, rejection of duplicate and receiptless publications, quarantine
on abandonment, and preservation of a prior callback failure. This covers the
frame-custody portions of the bundled cases at lines 21193 and 21263. It does
not establish equivalence of the bundled pending INSERT aggregate containers.

## Undeclared INSERT children

`libdxfrw_dwg_journalled_compound_isolation` now checks an INSERT with one
declared ATTRIB and SEQEND plus an undeclared ATTRIB or SEQEND. Named and
model-space blocks exercise parent-first and child-first block lists. The
extra frame remains outside the block's declared entity list and is handled
by the residual entity sweep. The valid INSERT publishes its declared
attribute once, the following LINE publishes, and the extra frame is
quarantined without publication. The sweep reports failure and leaves no
staged compound state.

This covers the observable publication and quarantine portions of the
bundled cases at lines 24093 and 27690. The ATTRIB case increments the
entity parse-failure counter once. The SEQEND case returns a structural
failure with no increment. The bundled test stages both SEQENDs before the
INSERT and checks a counter increment, so that exact staging transition
and counter equivalence remain unqualified. The unexpected-SEQEND case
at line 24752 also requires a separate pending-group control.
