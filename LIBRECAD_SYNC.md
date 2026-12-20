# LibreCAD synchronization and installed-package integration

This file records the source boundary used by the 3.0.0 upgrade. The
standalone repository is the integration branch; the LibreCAD checkout is a
consumer and is not modified by the package check.

## Pinned revisions

| Input | Revision | Meaning |
| --- | --- | --- |
| LibreCAD target | `2043e5254fbf71729e97bd54e48a184153161ff2` | `origin/master` target recorded in `metadata/libdxfrw-target-lock.json` |
| Bundled libdxfrw snapshot | `89b762bef636c90eb370cb1af3cec80fe759cb32` | Snapshot used to derive the imported source archive |
| Standalone baseline | `e83609dd27473c38272b790a843e54eded036bbc` | Pre-upgrade `LibreCAD/libdxfrw` baseline |

The complete source lock, SHA-256 manifest, and adaptation hashes are checked
in under `metadata/`. Refreshing a pin is a new review boundary; it must not be
done implicitly while implementing a slice.

## Import and adaptation procedure

1. Verify the target and baseline revisions in `metadata/libdxfrw-target-lock.json`.
2. Import only the target-derived source manifest through
   `libdxfrw_sources.cmake`; do not copy sample payloads.
3. Apply only the paths and reasons listed in
   `metadata/adaptation-allowlist.json`.
4. Run `tools/check_import_scope.py`, the fixture-admission guard, the C++17
   `-Werror` build, and the fast focus selector.
5. Install to a fresh prefix and run both CMake and pkg-config consumer checks.
6. Compile the LibreCAD filter in system-package mode and verify that the
   command contains no `libraries/libdxfrw` include path.

The hash-bound standalone-only source review checks require a Git checkout
with the reviewed ancestor commits available (the current DXF transport
entries require `9f39359ac07ea707204d365c77e5743bab8d9bd1`). In a source
archive without that history, `check_import_scope.py` and route regeneration fail explicitly rather
than treating the receipt as authenticated. Ordinary archive configure, build,
and install do not run those provenance checks; they remain available after a
checkout supplies the required history. Optional provenance tests create their
own temporary Git repositories and require the `git` executable.

## Integration evidence

- Standalone C++17/3.0.0 build, install, public-header smoke, and package
  relocation checks pass in fresh temporary prefixes.
- The pinned LibreCAD `rs_filterdxfrw.cpp` source overlay compiles against the
  staged package with `tools/check_librecad_system_package.py`; incomplete IDE
  include databases are repaired with source-directory includes, never with a
  bundled DXFRW include root.
- The seven-target fast lane, local DXF/DWG qualification vectors, six-version
  writer matrix, bounded hardening vectors, long fuzz lane, and focused
  ASan/UBSan run pass. Their reports deliberately keep broad support claims
  experimental where an independent semantic oracle is absent.
- The external 17-input/51-case corpus is advisory only. Its six named
  external-only follow-ups (J256, J260, J268, J284, J293, J295) remain
  `DEFERRED_EXTERNAL` and cannot satisfy a support claim.

## System-package LibreCAD mode

The downstream LibreCAD build should expose a system-libdxfrw option. When it
is enabled, it must skip creation and include propagation of the bundled
`libraries/libdxfrw` target, call `find_package(libdxfrw CONFIG REQUIRED)`, and
link the filter and parser checks to `libdxfrw::libdxfrw`. The standalone
checker is intentionally consumer-side: it validates the installed headers and
filter syntax without editing the dirty LibreCAD checkout.

### Full consumer qualification

The application integration probe at LibreCAD revision
`078aac8922874eddd7fa46590b5f306e3aee6423` found additional migration work.
The bundled application links. The installed package supplies
`intern/drw_textcodec.h` for the SHP and JWW filter compatibility includes.
Its codec is exercised by the relocated package probe. A clean macOS
application build linked against the installed shared library with no
bundled libdxfrw include or source paths. The runtime loaded the staged
3.0.0 library.

The scratch consumer registered source canonical linetype metadata before
DXF export. With that adaptation, the AC1021 ordinary-entity witness with
SHA-256 `00b4f1e9757236304c2f7c17b56c12c7ee217f8bc8cb9fdc9b97cda39ac3d136`
exported three LINEs and two layers. Independent ezdxf audit reported zero
errors and fixes, and LibreCAD imported the DXF for SVG output. Three other local AC1021 samples initially failed application export. A
scratch investigation isolated invalid ByLayer colors on two layer records
and loss of typed MATERIAL fields when the consumer reconstructed records
from raw bytes. Retaining the complete typed MATERIAL at import and restoring
the source color when the layer has no valid explicit color allowed all three
exports. A further scratch correction preserved the known space-block owner
of the dictionary containing SORTENTSTABLE. All three outputs then passed
independent audit without errors or fixes. Entity and graph parity remain
unqualified. The scratch probe used process-local storage solely for
diagnosis. Production storage belongs to the drawing and must preserve edits
and lifetime. Calling `setDwgRawData` on a typed copy clears its complete
semantic-fields receipt, so avoid reapplying it to an already retained copy.
Resolve block owners only against records actually emitted by the writer.

The DWG fast tests also depend on fork private interfaces. The stock DXF fast
suite passes 412 cases. After adapting its private writer override, the
candidate passes 325 and fails 87. These results do not establish consumer
parity.

For DWG to DXF output, the LibreCAD adapter must pass the source fixed
linetype table metadata to `setCanonicalLineTypeMetadata` before writing.
With that setup the AC1021 smoke output contains the expected three lines
and two layers and passes an independent audit. An R12 line round trip also
passes. For MATERIAL, the reader accepts the alternate specular color method
code 73 after a complete diffuse matrix and gloss field. The
[Autodesk MATERIAL reference](https://help.autodesk.com/cloudhelp/2024/ENU/AutoCAD-DXF/files/GUID-E540C5BB-E166-44FA-B36C-5C739878B272.htm)
uses 76, which remains the typed output spelling.

For AC1021, AC1024, AC1027 and AC1032, ezdxf 1.4.4 writes a different
61-group default MATERIAL record without the diffuse matrix. Its second 73
remains opaque. Consumers opting into `DRW_DxfSparseMaterialRawPolicy`
must retain the raw object whenever `requiresRawDxfMaterialReplay()` is
true. The typed record alone cannot be written to DXF or DWG. The strict
adapter replays the unchanged body at the source revision and checks the
dictionary, owner and reactor links. AC1018 and readers without this policy
still reject this shape before MATERIAL callbacks.

With `LIBDXFRW_ENABLE_INDEPENDENT_DXF_ORACLE`, the default material test
uses ezdxf to produce the ACAD_MATERIAL dictionary with ByBlock, ByLayer
and Global. It checks ASCII and binary output in each encoding and verifies
that an AC1018 refusal preserves the destination. This evidence covers
that selected graph. Strict CLI export of whole ezdxf drawings in AC1021
and AC1024 can still fail the separate LAYER plot-style checks.

Empty named-block SORTENTSTABLE output remains opt-in. Generated ASCII and
binary DXF files across AC1015–AC1032 retain the block, extension dictionary,
table and sibling record ownership. ezdxf 1.4.4 audits all 12 files without
errors or fixes. The independent check runs with
`LIBDXFRW_ENABLE_INDEPENDENT_DXF_ORACLE`. Nonempty named-block tables remain
unsupported pending per-entity ownership proof.

## Fixture and licensing boundary

No external DWG/DXF payloads are part of this upgrade. Any protected corpus is
local/CI-only and is summarized by hashes and counts. Committed malformed,
fuzz, and round-trip vectors are generated in memory or from scratch and are
covered by `metadata/fixture-registry.json` plus
`tools/check_fixture_admission.py`. Imported source remains GPL-2.0-or-later;
the adaptation allowlist and existing `AUTHORS`/`NOTICE` provenance are kept
with the release.
