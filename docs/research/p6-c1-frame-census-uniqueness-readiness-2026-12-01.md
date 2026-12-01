# Selected AC1024 census uniqueness: readiness

Source candidate: `d132f801a`. This is a read-only assessment of C1.2's remaining full-report uniqueness slice; it does not close the slice or qualify output.

The reader builds the object-map ledger in [`dwgreader.cpp`](../../src/intern/dwgreader.cpp): it rejects repeated staged or existing handles, rejects repeated staged offsets, charges its object budget, and assigns each accepted entry an ordinal from the append index. It then copies those identities into the staged frame ledger. The entries in that read use one source offset space. Existing object-budget controls cover the reader's aggregate budget, but this assessment did not add a selected full-report duplicate or allocation-failure/retry test.

The private selected `inspectCensus` checks the selected control/member identities and their collisions, but does not reject all collisions between unrelated caller-supplied rows. Its current staged transaction consumer and the associated live sink are exercised only by tests. A second whole-ledger pass in the reader would repeat source-time invariants without an identified production consumer of a separately copied or mutable report.

Continue when a real internal consumer needs to validate a copied/modified finalized report, or a demonstrated reader path can change ledger identities after object-map validation. Then define bounded allocation/failure behavior and verify duplicate handles, ordinals and same-space offsets, valid reordering, allocation failure and corrected retry. Keep output admission and full graph qualification separate. ODA v5.4.1 §§20 and 23.1–23.2 were consulted for object order and map semantics; this assessment changes no DWG parser.
