# AC1015 legacy entity-chain cycle receipt

**Result:** the generated AC1015 control forms a two-node next-entity cycle: handle `0xC10` links to `0xC11`, then back to `0xC10`. The production `dwgReader::walkBlockRecordEntities` detects the repeated handle, returns a failed block walk, and records one `BlockFinalize` diagnostic for the repeated handle and owning block.

The output boundary is observable and partial: the two reachable line callbacks are published before the repeated handle is encountered. The test checks that exact two-line prefix and confirms the separate following sentinel remains untouched in `ObjectMap`. This qualifies cycle termination and the observed state behavior; it does not establish transactional callback rollback.

ODA v5.4.1 [§20.4.2](https://www.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf#page=110) defines R13–R2000 previous/next entity references as relative soft pointers. [§20.4.52](https://www.opendesign.com/files/guestdownloads/OpenDesign_Specification_for_.dwg_files.pdf#page=165) defines the block header's first and last entity references. The test uses locally generated frames, not an independent producer or complete-file witness.

The internal walker consumes the source frames and publishes their callbacks before cycle detection. It has no reset or rollback seam, so corrected same-reader retry is not claimed for this profile. Other graph-reference owners remain open.

The isolated CTest `libdxfrw_security_ac1015_legacy_entity_chain_cycle` passed 1/1 under AddressSanitizer. The frozen hosted-profile inventory now includes 1,504 CTests; it excludes local untracked sample-only registrations. The inventory and workflow contract checks passed. [JSON receipt](parser-security-ac1015-legacy-entity-chain-cycle-2026-12-04.json) records source spans, hashes, commands and limits.
