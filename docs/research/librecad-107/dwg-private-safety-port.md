# Private DWG safety test migration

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
and model space, in both parent orders. The standalone reader preserves the
INSERT that owns and declares the child in either order. The bundled
shared-ATTRIB test expects both INSERTs to be rejected when the other INSERT
comes first. This difference remains a migration decision. Preserving the
owner avoids losing a valid group when a corrupt sibling references its child.
The conflicting INSERT is rejected and the following LINE is published once.
