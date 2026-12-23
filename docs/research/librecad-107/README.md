# LibreCAD provider qualification for PR 107

The isolated LibreCAD checkout was at
`078aac8922874eddd7fa46590b5f306e3aee6423`. The patches here are
qualification prototypes for that checkout. They have not been applied to
LibreCAD upstream.

Apply `librecad-107-owned-metadata.patch` and
`librecad-107-replay-harness.patch` in a clean LibreCAD worktree. Configure with
`-DLIBDXFRW_SOURCE_DIR=<libdxfrw-checkout>` or with
`-DLIBRECAD_USE_INSTALLED_LIBDXFRW=ON -DCMAKE_PREFIX_PATH=<install-prefix>`.
The installed build uses the installed internal headers for the filter's
DWG helpers. Both static and shared macOS builds linked successfully. The
shared run's dyld trace identified the library in the selected prefix.

For each input, produce a LibreDWG 0.15 JSON reference using
`dwgread -O JSON -o <references>/<name>.json <name>.dwg`. Export using
`LibreCAD dwg2dxf -o <stage0>/<name>.dxf <name>.dwg`, then use the
scratch `dxf2dxf` command for stages 1 and 2. With ezdxf 1.4.4 installed, run

    python3 librecad-107-owned-replay-check.py --references <references> <stage0> <stage1> <stage2>

The four input names are listed in the script. Their SHA-256 hashes are
`00b4f1e9757236304c2f7c17b56c12c7ee217f8bc8cb9fdc9b97cda39ac3d136`
(checked-in ordinary fixture),
`ad2656f141675aeda06ede347f8921516700b60a0f5ba17af042419be5397b4d`
(lineweights),
`3eb8c946863ca733a289813589ecee8ea383aa63b4c5fa2a22fe31feacf02f71`
(plot screening), and
`1e105bc884972d3d80cd983965d8dfa17f6f392042ec6c5997d99ae347487a92`
(truetype). The latter three are external inputs.

The source, installed static and installed shared runs produced identical
[replay receipts](librecad-107-owned-replay-receipt.json). All 12 DXFs
audited without errors or fixes. The verifier checks material fields, layer
and linetype metadata, sort links and model-space generation stability.

The separate stock comparison uses `librecad-107-stock-test-bootstrap.patch`
on a bundled-provider checkout. It removes four unavailable enum mappings
and excludes the 64-case metadata test file. The
[case audit](librecad-107-app-fast-audit.tsv) covers 671 common cases with
unchanged assertions. The bundled build passed 671 and the candidate now passes
512. The private DWG safety suite still fails to compile against the
standalone provider. Full application qualification remains open.

The supplemental embedded-height patch preserves the presence and value of group 46 in the attribute MTEXT sidecar. It reads the previous sidecar schema as well. On the 735-case fast target, two previously failing attribute import/export cases recovered with no passing cases lost, raising the result from 556 to 558. The 138-case round-trip target passed 102. The case audit above describes the earlier 556-pass prototype.


Apply `librecad-107-embedded-height.patch` and
`librecad-107-r12-layer-polyline.patch` after the two base patches. The latter
projects newly created layers' constructor-default widths for R12/R14, which
cannot store lineweights, and copies the parent layer and linetype to generated
R12 VERTEX and SEQEND records. Retained source layers and other widths remain
subject to codec validation. A newly created layer explicitly set to its
constructor width is indistinguishable from the default.

The full fast target now passes 564/735 and the round-trip target 105/138.
Compared with the embedded-height prototype, six fast and three round-trip
cases recovered without regressions. The updated 671-case audit has 171
remaining differences. Full application and private DWG qualification remain
open.


The AC1015 compound-link fix raises the fast target to 569/735 and the
common audit to 505/671, with no regressions. The round-trip target remains
105/138. The independent [link check](../dwg-ac1015-compound-link-slots-2026-12-22.md)
covers explicit pointer boundaries and the unchanged implicit-collision
refusal.


Apply `librecad-107-raw-plot-dictionary.patch` after the legacy patch.
Dictionary receipts use the raw identity when the frozen plot-settings
plan selects a preserved carrier. The focused save and reopen test fails
with the previous receipt kind and passes with the patch.

The full fast target passes 573/736 and the round-trip target 106/139,
including the new regression in both targets. Three existing fast cases
recovered without regressions. The common audit now has 508/671 passes
and 163 differences. The private DWG suite remains unqualified.


Apply `librecad-107-r2000-shape-handle-gap.patch` after the raw plot patch.
The R2000 adapter leaves one unused handle after each SHAPE group so later
records cannot occupy its implicit successor. The allocation is checked
for adjacency. No library encoder policy changes are required.

The new named-block and paper-space group test fails without the patch
and passes with it for R2000 and R2013. Fast passes 578/737 and round-trip
106/139, with no regressions. The common audit passes 512/671, leaving
159 differences. The gap is allocated only for R2000 SHAPE groups.

The [embedded MTEXT spacing fix](../dwg-embedded-mtext-spacing-2026-12-22.md)
recovers one additional fast case. Fast passes 579/737, round-trip 106/139
and the common audit 513/671. No previously passing case regressed.

Apply `librecad-107-attribute-style.patch` after the SHAPE handle-gap
patch. It assigns the outer attribute's style handle for DWG output,
including the R2000 single-line downgrade. The [library style
regression](../dwg-attribute-style-2026-12-22.md) verifies registered
references and independent readback. An earlier checkpoint reported
584/737 fast cases. A fresh full source-provider run at `f82ef15c6` measured
580/737 fast cases with four skips and 106/139 round-trip cases. The common
audit has 514 passes, 153 failures and four skips. The
[receipt](librecad-107-current-source-receipt.json) lists the failures and
skips and records the comparison with the previous source-provider run.

Run the isolated `librecad_dxf_fast_tests` and
`librecad_dxf_roundtrip_tests` executables with `--rng-seed 1 --reporter xml
--out <file>` and `QT_QPA_PLATFORM=offscreen`. The receipt records the
source diff hash and patch hashes. The stock-test bootstrap applies only to
the separate bundled-provider comparison.

The source-provider run at `7856f36af` matched every outcome from the preceding run across all 737 fast and 139 round-trip cases. The common audit remains 514 passes, 153 failures and four skips. The shared INSERT rejection change did not alter these application results.

The supplemental `librecad-107-r14-dictionary-boundary.patch` supplies the
R14 synthetic DICTIONARYWDFLT fixture with its actual data/handle boundary.
The previous fixture wrote zero in that required field. With the corrected
fixture, the isolated public-provider probe passes the original 18 assertions.
The full private suite still requires migration to the standalone API.
