# R6.2.s01 LibreCAD integration

The extracted planar source predicates are committed on the isolated local LibreCAD branch `codex/r62-planar-source-integration`. Commit `a01f6762d6e589dcf0b9b5734301cdfb6d2e7232` has first parent `4544d679e6e027da37da05aabf9e1a34fed95e53` and tree `c195e2a24eae938505913ccd05fb899c4fcb2edb`. The five committed files exactly match the previous verified candidate. The scratch branch is clean. The [patch](../patches/librecad-r6-ac1024-planar-source-private-2026-12-01.patch) and [prior verification](r62-planar-source-extraction-replay-2026-12-03.md) retain their original provenance.

The two extracted bodies match the originals after inlining the existing metadata lookup forwarder. With the removed bodies, one include, and two namespace imports accounted for, the remainder of the adapter matches that of the first parent. The filter, material plan, and metadata headers match the first parent byte for byte.

## Build checks

Fresh CMake builds of the three filter objects passed for the bundled codec, the pinned installed system codec, and the final `cb6bb8a7c` system provider. The production library and focused filter targets both include the new unit. Both system CMake manifests define `LIBRECAD_SYSTEM_LIBDXFRW=1` and the two predicate symbols are present. The bundled CMake object omits the system-only predicate definitions. The qmake bundled project generated and built the new object with the same 16 metadata initializer warnings observed in the earlier run.

These checks use macOS arm64, Apple Clang 21.0.0, Qt 6.12.0, CMake 4.5.1 and qmake 3.1. The `cb6bb8a7c` result covers the focused compile.

## Focused runtime checks

Recompiled the changed production filter and the extracted unit directly from the committed checkout, inserted them into private copies of the verified provider archives, and relinked the existing test targets. The historical system runtime loaded the installed codec `01af58eb2087d89cdec3d86c2797169d27c2420c`. The bundled runtime used the committed bundled codec tree `65953d8616e7b08efb7b90c8f608590b2cf9742f`.

| Provider | Focused selector | Assertions | Cases |
| --- | --- | ---: | ---: |
| System | Generated planar companion source, BLOCK_RECORD name and identity mutation and restore | 476 | 1 |
| System | Selected ODA default material snapshot | 172 | 1 |
| System | Opaque material refusal, unchanged destination and corrected retry | 5 | 1 |
| Bundled | Opaque material refusal, unchanged destination and corrected retry | 5 | 1 |
| System | Observed loss, MLINE, OLE/XREF and ellipse elevation | 665 | 6 |
| Bundled | Observed loss, MLINE, OLE/XREF and ellipse elevation | 665 | 6 |

The local Git bundle carries the exact commit and requires the pinned first parent. Runtime evidence uses focused incremental relinks. A clean whole-application link, complete qmake link, broader callback lifetime and ordering, the final cb6 system runtime, and other host platforms retain their own checks. The branch and bundle are local to the isolated integration workspace.

Restore the exact local commit in a LibreCAD repository containing the
pinned first parent. The recorded [Git bundle](librecad-r62-planar-source-integration.bundle)
has SHA-256 `d61d386eb2ea8925f0ef074702aaa979384c762cca57eeaea8dab1459c708be3`.

```sh
git bundle verify "$bundle"
git fetch --no-tags "$bundle" refs/heads/codex/r62-planar-source-integration:refs/heads/codex/r62-planar-source-integration
git show --stat refs/heads/codex/r62-planar-source-integration
```

Verification replayed this import in a fresh bare repository containing
only the pinned shallow parent, checked the three exact Git identities
and verified the five-path diff.
