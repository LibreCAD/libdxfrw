# C5.3.s01 ObjectARX host intake recheck, 2026-12-04

Status: **C5.3.s01 complete as a local host-intake inventory.** The available fact is that a remote ObjectARX host exists. The profile details needed to select and run a native packet remain unknown, so no AutoCAD operation, producer build, source drawing, output drawing or native result is claimed. Keep execution under conditional `C5.3.s02` until the missing host profile and artifact route are supplied.

## Pinned intake

The checked-in [host profile intake](../../tools/research/OBJECTARX_HOST_PROFILE_INTAKE.md), SHA-256 `12caa4a79fe7dc88878335e3c57a7d521307695a7145a6c90901890ba7047628`, records prior user confirmation that a remote host is available and the 2026-12-03 response that the requested profile details are unknown. The local [consumer readiness receipt](p8-consumer-inventory-readiness-2026-12-02.json), SHA-256 `dac79882cce87c98359e0e1d06ecc6e4a706da018b11cb131bbd09d140006ae2`, distinguishes that inventory from a successful connection or a host-capability finding.

| Intake field | Recorded state |
| --- | --- |
| Remote ObjectARX host availability | Confirmed by the user; not independently connected or inspected here |
| AutoCAD product, year, full build and `ACADVER` | Unknown |
| Windows edition, version and build | Unknown |
| Full AutoCAD scratch open/save/close/reopen ability | Unknown |
| ObjectARX SDK release, compiler/toolset, and ability to build/load a plugin | Unknown |
| Artifact-return route for drawings, logs, screenshots and hashes | Unknown |
| Host machine identity and credentials | Intentionally not collected |

## Packet selection and discriminators

| Gate | Local packet state | Required discriminator |
| --- | --- | --- |
| P4-B | Owner inventory exists, but no dedicated native associative-network packet was identified. | Capture an API-known AC1032 nested network, exact saved source and independently decoded wire graph. |
| P4-C | Prepared managed packet; not run. Requires profile-matched AutoCAD 2024. | Create/reopen an AC1027 sweep pair with two distinct ScaleFactor states and compare exact source and wire identities. |
| P4-D | Layout-reopen and aerial SUN observer packets are present; neither has a native result. | Reopen exact candidates and record warnings, layout/view/UCS behavior and selected graph links. |
| P5-D | Prepared packet; not built or run. Requires AutoCAD 2024 Windows x64 and .NET Framework 4.8, or a reviewed alternate profile. | Bind a known TABLE block cell to its ATTDEF default and distinct effective cell value. |
| P6-A | Prepared packet; not built or run. Requires AutoCAD 2024 Windows x64 and .NET Framework 4.8, or a reviewed alternate profile. | Observe IMAGEDEF/IMAGE/reactor create, reopen, remove/erase, clone and WBLOCK operations. |
| AC1012 dictionary | Scratch packet generation is recorded; native semantics remain open. | On a normally opened AC1012 source, inspect physical groups 280/281 and controlled dictionary clone/merge outcomes. |
| P8-D3 XDATA scale | Mock-stub compile only; packet not run in Autodesk. | Compare direct `XDataTransformBy` separately from built-in entity `TransformBy`, with independent role-classified values. |

The [machine-readable intake](c5-3-objectarx-host-intake-recheck-2026-12-04.json) pins the current source, project, readme and readiness-receipt hashes for each available packet. For P5-D, use the current file hashes in that manifest; its earlier packet-readiness receipt records an older source revision. The P8-D3 local mock-stub compilation does not verify Autodesk assembly compatibility or native behavior.

These are packet discriminators, not observed host outcomes. No native DWG/DXF input or output hashes exist for this intake. A returned source and output must be independently hashed and tied to its producer build, OS, exact operation transcript, and expected discriminator before any dependent native slice can close.

## Remaining gate

`C5.3.s02` stays conditional. The next observable prerequisite is a returned host profile covering AutoCAD build/`ACADVER`, Windows build, AutoCAD scratch-file ability, SDK/toolchain and plugin-loading ability, and a usable artifact-return route. Then select only packets compatible with that profile, preserve each packet's source/output identity and operation log, and record unavailable operations without treating host availability as proof. No support claim is promoted by this inventory.
