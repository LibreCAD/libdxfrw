# Cybersecurity and hostile-input resilience plan

## Objective and threat model

Protect DXF and DWG consumers from crafted, truncated, oversized and internally inconsistent files. Keep parsing bounded in memory and time, prevent arithmetic wrap and out-of-range reads/writes, fail closed on invalid framing, preserve caller state and output files on failure, and keep corrected retries usable.

The covered surface is the library's file-backed and in-memory DXF/DWG readers, versioned page decompression, record and graph walks, callback boundaries, and `dwg2dxf` output publication. Dependency supply-chain review, operating-system sandboxing, GUI application policy and formal vulnerability certification remain separate work unless an explicit repository slice is added.

## Current controls

The [surface inventory](docs/research/parser-security-surface-inventory-2026-12-03.md) records parser entry points, existing DXF/DWG count and byte limits, object budgets, deterministic fuzz tests, and build/runtime gaps. The [hosted sanitizer workflow receipt](docs/research/parser-security-hosted-sanitizer-workflow-2026-12-05.md) records the GCC 13 ASan/UBSan regression lane. The new [hosted libFuzzer workflow receipt](docs/research/parser-security-hosted-libfuzzer-workflow-2026-12-05.md) records Clang 18.1.3, approved seeds, corpus hashing and bounded RSS/time/input limits. Both hosted results and sanitizer-lane per-vector input hashes remain open; the sanitizer job has no per-process RSS cap. Current resource limits are not treated as format semantics. Versioned DWG parsing remains governed by ODA v5.4.1 and producer-bound evidence.

## Closed-slice evidence

The AC1015 legacy POLYLINE/VERTEX cycle profile is closed by the [cycle receipt](docs/research/parser-security-ac1015-polyline-vertex-cycle-2026-12-04.md) and its exact-current-source identity revalidation; other graph-cycle profiles remain open.

The AC1018/R2004 system-page compressed-payload extent slice is closed by the [system-page receipt](docs/research/parser-security-ac1018-system-page-physical-extent-2026-12-05.md). The ODA-shaped control refuses a one-byte-short physical payload before checksum/decompression or caller-output publication, then the same reader accepts the complete page; this qualifies only the direct system-page input bound.

The Binary DXF group 90 CLI destination-preservation slice is closed by the [CLI output receipt](docs/research/parser-security-binary-dxf-group90-cli-output-preservation-2026-12-05.md). The actual `dwg2dxf` executable preserves an existing destination for all four incomplete Int32 lengths and converts the corrected complete file over that sentinel. The adjacent file-reader control confirms that prefix POINT callbacks remain visible while the malformed LWPOLYLINE callback is withheld; callback rollback is not claimed.

The ASCII DXF group 10 CLI destination-preservation slice is closed by the [ASCII group 10 receipt](docs/research/parser-security-ascii-dxf-group10-cli-output-preservation-2026-12-05.md). The generated whole-file tests reject both a truncated exponent and EOF during the value, preserve the output sentinel, and convert the corrected file. The same `dxfRW` reader accepts the repaired file after a prior POINT callback and withheld malformed LINE callback.

The Binary DXF group 10 CLI destination-preservation slice is closed by the [Binary group 10 receipt](docs/research/parser-security-binary-dxf-group10-cli-output-preservation-2026-12-05.md). All eight incomplete DOUBLE payload lengths fail, keep the prior POINT callback visible, withhold the malformed LINE callback, and preserve each CLI destination sentinel; the same reader and CLI accept the corrected complete file.

The Binary DXF group 310 CLI destination-preservation slice is closed by the [Binary group 310 receipt](docs/research/parser-security-binary-dxf-group310-cli-output-preservation-2026-12-05.md). The missing length byte and payload prefixes of zero through two bytes fail, preserve the prior POINT callback and withhold the malformed LINE callback; each CLI destination remains byte-identical, and same-reader/CLI corrected retries succeed.

The Binary DXF group 310 size-limit slice is closed by the [127-byte boundary receipt](docs/research/parser-security-binary-dxf-group310-size-limit-2026-12-05.md). A complete 128-byte chunk is refused after the valid POINT callback, the LINE callback is withheld and the CLI destination is preserved; the same reader and CLI accept the corrected 127-byte chunk.

The Binary DXF groups 311–318 shared-family CLI destination-preservation slice is closed by the [groups 311–318 receipt](docs/research/parser-security-binary-dxf-group311-318-cli-output-preservation-2026-12-05.md). All 32 missing-length or payload-truncation files fail, preserve the prior POINT callback and withhold the malformed LINE callback; every malformed CLI destination remains byte-identical, each same-reader retry succeeds, and all eight complete files convert through the CLI.

The Binary DXF group 1004 XDATA CLI destination-preservation slice is closed by the [group 1004 receipt](docs/research/parser-security-binary-dxf-group1004-cli-output-preservation-2026-12-05.md). With its APPID registered in the generated AC1027 fixture, the missing-length and three incomplete-payload cases fail, preserve the prior POINT callback and destination sentinel, withhold the malformed LINE callback, and pass corrected same-reader/CLI retry.

The Binary DXF group 1004 XDATA size-boundary slice is closed by the [127/128-byte receipt](docs/research/parser-security-binary-dxf-group1004-size-limit-cli-output-preservation-2026-12-05.md). A physically complete 127-byte chunk converts, while the complete 128-byte chunk fails with the prior POINT callback visible, the LINE withheld and the destination preserved; corrected same-reader/CLI retry succeeds.

The Binary DXF group 1001 XDATA terminator slice is closed by the [group 1001 receipt](docs/research/parser-security-binary-dxf-group1001-xdata-terminator-cli-output-preservation-2026-12-05.md). The EOF-before-NUL APPID value fails after the prior POINT callback, withholds the LINE callback and preserves the destination; corrected same-reader/CLI retry succeeds.

The Binary DXF XDATA string-family terminator slice is closed by the [groups 1000/1003/1005 receipt](docs/research/parser-security-binary-dxf-xdata-string-family-terminator-cli-output-preservation-2026-12-05.md). EOF before the NUL fails separately in each value, keeps the prior POINT callback, withholds the LINE callback and preserves each CLI destination; corrected same-reader retries and complete-file conversion succeed.

The Binary DXF XDATA group 1002 structure output-preflight slice is closed by the [group 1002 receipt](docs/research/parser-security-binary-dxf-xdata-group1002-structure-cli-output-preservation-2026-12-05.md). The file reader accepts the unclosed structure, but serialization fails with `xdata-group-structure` before replacing the destination; balanced same-reader and CLI conversion succeeds with the LINE and nested value present.

The Binary DXF XDATA vector-family truncation slice is closed by the [1010–1013 receipt](docs/research/parser-security-binary-dxf-xdata-vector-family-truncation-cli-output-preservation-2026-12-05.md). All 96 incomplete-double component inputs fail before the malformed LINE callback, preserve each CLI destination, and pass corrected same-reader retry; the complete vectors and their values convert.

The Binary DXF XDATA scalar-double slice is closed by the [1040–1042 receipt](docs/research/parser-security-binary-dxf-xdata-scalar-double-family-truncation-cli-output-preservation-2026-12-05.md). All 24 incomplete payload inputs fail before the malformed LINE callback, preserve each CLI destination, and pass corrected same-reader retry; the complete values convert.

The Binary DXF XDATA integer slice is closed by the [1070/1071 receipt](docs/research/parser-security-binary-dxf-xdata-integer-truncation-cli-output-preservation-2026-12-05.md). All six incomplete payload inputs fail before the malformed LINE callback, preserve each CLI destination, and pass corrected same-reader retry; the complete integer values convert.

The Binary DXF XDATA unknown-type slice is closed by the [1006–1009 receipt](docs/research/parser-security-binary-dxf-xdata-unknown-type-cli-output-preservation-2026-12-05.md). All four unknown types fail closed before value decoding, withhold the malformed LINE callback, preserve each CLI destination, and accept corrected input. This covers the current classifier path only; it does not establish a value encoding or external-producer semantics for these codes.

The Binary DXF group-1043 double-reader truncation slice is closed by the [group-1043 receipt](docs/research/parser-security-binary-dxf-xdata-double-1043-cli-output-preservation-2026-12-05.md). All eight incomplete payloads fail before LINE callback publication, preserve their CLI destinations, and pass corrected same-reader retry. Complete-value retention is not qualified: 1043 has no typed entity XDATA case.

The generic Binary DXF double-reader boundary for XDATA-position codes 1044–1059 is closed by the [1044–1059 receipt](docs/research/parser-security-binary-dxf-xdata-doubles-1044-1059-cli-output-preservation-2026-12-05.md). All 128 incomplete payloads fail before LINE callback publication, preserve their CLI destinations, and pass corrected same-reader retry. These codes have no typed entity XDATA cases; complete-value retention and standardized XDATA semantics are not qualified.

The Binary DXF XDATA-position integer truncation boundary for groups 1060–1069 is closed by the [1060–1069 receipt](docs/research/parser-security-binary-dxf-xdata-integers-1060-1069-cli-output-preservation-2026-12-05.md). All 20 zero/one-byte payload prefixes fail before LINE callback publication, preserve each CLI destination, and pass corrected same-reader retry. The current classifier reads these unmodeled codes as generic I16 values; standardized XDATA semantics and complete-value retention are not qualified.

The Binary DXF XRECORD I64 truncation boundary for groups 160–169 is closed by the [160–169 receipt](docs/research/parser-security-binary-dxf-xrecord-i64-groups-160-169-cli-output-preservation-2026-12-05.md). All 80 incomplete payload prefixes fail without publishing the XRECORD callback, preserve each CLI destination, and pass corrected same-reader retry. The complete generated callback retains all ten values as INTEGER64. CLI output retention is not asserted.

The Binary DXF XRECORD I16 truncation boundary for groups 170–179 is closed by the [170–179 receipt](docs/research/parser-security-binary-dxf-xrecord-i16-groups-170-179-cli-output-preservation-2026-12-05.md). All 20 incomplete payload prefixes fail without publishing the XRECORD callback, preserve each CLI destination, and pass corrected same-reader retry. The complete generated callback retains all ten signed values as INTEGER.

The Binary DXF XRECORD I16 truncation boundary for groups 60–79 is closed by the [60–79 receipt](docs/research/parser-security-binary-dxf-xrecord-i16-groups-60-79-cli-output-preservation-2026-12-05.md). All 40 incomplete payload prefixes fail without publishing the XRECORD callback, preserve each CLI destination, and pass corrected same-reader retry. The complete generated callback retains all twenty signed values as INTEGER.

The Binary DXF XRECORD I16 truncation boundary for groups 270–279 is closed by the [270–279 receipt](docs/research/parser-security-binary-dxf-xrecord-i16-groups-270-279-cli-output-preservation-2026-12-05.md). All 20 incomplete payload prefixes fail without publishing the XRECORD callback, preserve each CLI destination, and pass corrected same-reader retry. The complete generated callback retains all ten signed values as INTEGER.

The Binary DXF XRECORD I32 truncation boundary for groups 90–99 is closed by the [90–99 receipt](docs/research/parser-security-binary-dxf-xrecord-i32-groups-90-99-cli-output-preservation-2026-12-05.md). All 40 incomplete payload prefixes fail without publishing the XRECORD callback, preserve each CLI destination, and pass corrected same-reader retry. The complete generated callback retains all ten signed values as INTEGER.

The Binary DXF XRECORD double truncation boundary for groups 140–149 is closed by the [140–149 receipt](docs/research/parser-security-binary-dxf-xrecord-doubles-140-149-cli-output-preservation-2026-12-05.md). All 80 incomplete payload prefixes fail without publishing the XRECORD callback, preserve each CLI destination, and pass corrected same-reader retry. The complete generated callback retains all ten values as DOUBLE.

The Binary DXF XRECORD text truncation boundary for groups 1–4 is closed by the [groups 1–4 receipt](docs/research/parser-security-binary-dxf-xrecord-text-1-4-cli-output-preservation-2026-12-05.md). All 68 incomplete string prefixes without NUL terminators fail without publishing the XRECORD callback, preserve each CLI destination, and pass corrected same-reader retry. The complete generated callback retains all four code/value pairs as STRING.

The Binary DXF XRECORD text truncation boundary for groups 6–9 is closed by the [groups 6–9 receipt](docs/research/parser-security-binary-dxf-xrecord-text-6-9-cli-output-preservation-2026-12-05.md). All 68 incomplete string prefixes without NUL terminators fail without publishing the XRECORD callback, preserve each CLI destination, and pass corrected same-reader retry. The complete generated callback retains all four code/value pairs as STRING.

The Binary DXF XRECORD text truncation boundary for groups 300–309 is closed by the [groups 300–309 receipt](docs/research/parser-security-binary-dxf-xrecord-text-300-309-cli-output-preservation-2026-12-05.md). All 170 incomplete string prefixes without NUL terminators fail without publishing the XRECORD callback, preserve each CLI destination, and pass corrected same-reader retry. The complete generated callback retains all ten code/value pairs as STRING.

The Binary DXF XRECORD point truncation boundary for groups 10–17 is closed by the [points 10–17 receipt](docs/research/parser-security-binary-dxf-xrecord-points-10-17-cli-output-preservation-2026-12-05.md). All 192 incomplete X/Y/Z double payloads fail without publishing the XRECORD callback, preserve each CLI destination, and pass corrected same-reader retry. The complete generated callback retains all eight code-ordered COORD values.
The Binary DXF XRECORD component-double truncation boundary for groups 210–219 is closed by the [groups 210–219 receipt](docs/research/parser-security-binary-dxf-xrecord-points-210-219-cli-output-preservation-2026-12-05.md). All 240 incomplete X/Y/Z component doubles refuse without publishing the XRECORD callback, preserve each CLI destination sentinel, and pass corrected same-reader retry. The complete generated callback retains all ten code-ordered COORD values. Regular and ASan/UBSan focused CTests passed, along with clean 1,540-test inventory, manifest, and workflow checks. The generated controls do not establish independent producer interpretation or XRECORD output retention.
The Binary DXF XRECORD real-value truncation boundary for groups 38–59 is closed by the [groups 38–59 receipt](docs/research/parser-security-binary-dxf-xrecord-real-groups-38-59-cli-output-preservation-2026-12-05.md). All 176 incomplete double payloads fail without publishing the XRECORD callback, preserve every CLI destination sentinel, and pass corrected same-reader retry. The complete generated callback retains all 22 code-ordered DOUBLE values. Regular and ASan/UBSan focused CTests pass 2/2; the clean 1,541-test inventory adds exactly this CTest, with manifest and workflow checks passing. No production parser code changed; independent producer interpretation and XRECORD output retention remain open.
The Binary DXF XRECORD group 102 control-string truncation boundary is closed by the [group 102 receipt](docs/research/parser-security-binary-dxf-xrecord-group102-control-string-cli-output-preservation-2026-12-05.md). All four incomplete opening/closing brace-string prefixes fail without publishing the XRECORD callback, preserve each CLI destination sentinel, and pass corrected same-reader retry. The complete generated callback retains both code-ordered STRING values. Regular and ASan/UBSan focused CTests pass 2/2; the clean 1,542-test inventory adds exactly this CTest, with manifest and workflow checks passing. No production parser code changed; independent producer interpretation, brace-stack semantics beyond this pair, and XRECORD output retention remain open.
The Binary DXF XRECORD binary-chunk truncation boundary for groups 310–319 is closed by the [groups 310–319 receipt](docs/research/parser-security-binary-dxf-xrecord-binary-chunks-310-319-cli-output-preservation-2026-12-05.md). All forty incomplete length/payload variants fail without publishing the XRECORD callback, preserve each CLI destination sentinel, and pass corrected same-reader retry. The complete generated callback retains all ten exact code-ordered BINARY vectors. Regular and ASan/UBSan focused CTests pass 2/2; the clean 1,543-test inventory adds exactly this CTest, with manifest and workflow checks passing. No production parser code changed; independent producer interpretation and XRECORD output retention remain open.
The Binary DXF XRECORD handle truncation boundary for groups 320–329 is closed by the [groups 320–329 receipt](docs/research/parser-security-binary-dxf-xrecord-handles-320-329-cli-output-preservation-2026-12-05.md). All thirty missing-terminator variants fail without publishing the XRECORD callback, preserve each CLI destination sentinel, and pass corrected same-reader retry. The complete generated callback retains all ten code-ordered handle values. Regular and ASan/UBSan focused CTests pass 2/2; the clean 1,544-test inventory adds exactly this CTest, with manifest and workflow checks passing. No production parser code changed; independent producer interpretation, output remapping, and XRECORD output retention remain open.
The Binary DXF XRECORD soft-pointer truncation boundary for groups 330–339 is closed by the [groups 330–339 receipt](docs/research/parser-security-binary-dxf-xrecord-soft-pointers-330-339-cli-output-preservation-2026-12-05.md). All thirty missing-terminator variants fail without publishing the XRECORD callback, preserve each CLI destination sentinel, and pass corrected same-reader retry. The complete generated callback retains all ten code-ordered soft-pointer values. Regular and ASan/UBSan focused CTests pass 2/2; the clean 1,545-test inventory adds exactly this CTest, with manifest and workflow checks passing. No production parser code changed; independent producer interpretation, pointer graph closure/remapping, and XRECORD output retention remain open.
The Binary DXF XRECORD hard-pointer truncation boundary for groups 340–349 is closed by the [groups 340–349 receipt](docs/research/parser-security-binary-dxf-xrecord-hard-pointers-340-349-cli-output-preservation-2026-12-05.md). All thirty missing-terminator variants fail without publishing the XRECORD callback, preserve each CLI destination sentinel, and pass corrected same-reader retry. The complete generated callback retains all ten code-ordered hard-pointer values. Regular and ASan/UBSan focused CTests pass 2/2; the clean 1,546-test inventory adds exactly this CTest, with manifest and workflow checks passing. No production parser code changed; independent producer interpretation, pointer graph closure/remapping, and XRECORD output retention remain open.
The Binary DXF XRECORD soft-owner truncation boundary for groups 350–359 is closed by the [groups 350–359 receipt](docs/research/parser-security-binary-dxf-xrecord-soft-owners-350-359-cli-output-preservation-2026-12-05.md). All thirty missing-terminator variants fail without publishing the XRECORD callback, preserve each CLI destination sentinel, and pass corrected same-reader retry. The complete generated callback retains all ten code-ordered soft-owner values. Regular and ASan/UBSan focused CTests pass 2/2; the clean 1,547-test inventory adds exactly this CTest, with manifest and workflow checks passing. No production parser code changed; independent producer interpretation, ownership graph closure/remapping, and XRECORD output retention remain open.
The Binary DXF XRECORD hard-owner truncation boundary for groups 360–369 is closed by the [groups 360–369 receipt](docs/research/parser-security-binary-dxf-xrecord-hard-owners-360-369-cli-output-preservation-2026-12-05.md). All thirty missing-terminator variants fail without publishing the XRECORD callback, preserve each CLI destination sentinel, and pass corrected same-reader retry. The complete generated callback retains all ten code-ordered hard-owner values. Regular and ASan/UBSan focused CTests pass 2/2; the clean 1,548-test inventory adds exactly this CTest, with manifest and workflow checks passing. No production parser code changed; independent producer interpretation, ownership graph closure/remapping, and XRECORD output retention remain open.

The Binary DXF XRECORD byte-framing boundary for groups 280–289 is closed by the [groups 280–289 receipt](docs/research/parser-security-binary-dxf-xrecord-byte-280-289-framing-cli-output-preservation-2026-12-05.md). The record-context reader and writer now consume and emit one byte for the explicit clone header and application values; ten missing-byte Binary DXF cases and two out-of-range ASCII values refuse before callback publication, preserve each CLI destination sentinel, and pass corrected same-facade retry. The complete callback retains all ten byte values and parses the group-300 alignment sentinel. Regular and ASan/UBSan focused CTests pass 2/2; the clean 1,549-test inventory adds exactly this CTest, with manifest and workflow checks passing. This receipt is generated AC1027 XRECORD evidence only; non-XRECORD record grammars, independent producer interpretation, XRECORD output retention and DWG encoding remain open. The DICTIONARY hard-owner and cloning flags have separate record-specific qualification below.

The Binary DXF DICTIONARY byte-framing boundary for groups 280/281 is closed by the [DICTIONARY receipt](docs/research/parser-security-binary-dxf-dictionary-byte-280-281-framing-cli-output-preservation-2026-12-05.md). In the `DICTIONARY` record context, the reader and writer consume and emit one byte for the hard-owner and cloning flags; two missing-byte Binary DXF cases and three invalid ASCII values refuse before callback publication, preserve each CLI destination sentinel and pass corrected same-facade retry. The complete callback retains `hardOwner=1` and `cloning=5`, with `ENDSEC` aligned after the byte fields. Regular and ASan/UBSan focused CTests pass 2/2; the clean CTest inventory grows from 1,549 to 1,550 by exactly this gate. The closure is generated AC1027 DICTIONARY evidence; other non-XRECORD group-280–289 grammars and independent producers remain open.

The Binary DXF strict-output byte-context slice is closed by the [strict-output receipt](docs/research/parser-security-binary-dxf-strict-output-byte-context-2026-12-05.md). The staged-output raw cursor, independent converter cursor, and body-only typed decoder now use one-byte values for DICTIONARY 280/281 and XRECORD 280–289 in their proper record contexts. Generated AC1027 owner-graph output round-trips dictionary flags and XRECORD application bytes 280/281 in ASCII and Binary DXF. The existing owner-graph, DICTIONARY CLI, and whole-source CTests pass 3/3 in regular and ASan/UBSan builds. This closes only strict-output inspection for those two record families; unrelated code-280–289 contexts and producer interoperability remain open.

The AC1021 extension-dictionary owner-cycle profile is closed by the [cycle receipt](docs/research/parser-security-ac1021-extension-dictionary-owner-cycle-2026-12-05.md). The registered `libdxfrw_extension_graph_limits` CTest verifies bounded graph traversal, an existing destination sentinel on refusal, corrected same-adapter export and exact `0x201`/`0x202` readback for ASCII and Binary DXF. Its CLI portion also confirms cycle diagnostics and destination preservation for generated ASCII and Binary inputs. Regular and ASan/UBSan runs pass; other graph-cycle owners remain open.

The AC1021 XRECORD-owned dictionary cycle profile is closed by the [XRECORD cycle receipt](docs/research/parser-security-ac1021-xrecord-owned-dictionary-cycle-2026-12-05.md). For the generated mixed graph, the registered adapter test rejects the 0x202-to-0x201 cycle within configured node/edge limits, preserves the destination sentinel, retries after restoring the source edge on the same adapter, and reads back the exact dictionary and XRECORD owner graph in ASCII and Binary DXF. The CLI portion of the CTest covers the separate dictionary-entry cycle profile, not this XRECORD-owned shape.

Closed slices have been removed from the active queue. Their scoped receipts remain in `docs/research/parser-security-*`; per-commit progress snapshots remain below. Recent AC1024 TABLE count receipts cover break-data manual positions and row ranges plus inline TABLECONTENT columns, rows, per-row cells, cell contents, column, cell and row custom items, cell attributes, field references and merged ranges. The generated AC1024 MLINE Numverts parser control is closed by [its receipt](docs/research/parser-security-ac1024-mline-vertex-count-2026-12-05.md); it covers count-guard refusal, staged-state reset and corrected same-parser retry under regular and AddressSanitizer runs, without claiming native-producer or full-file/output qualification. The generated AC1021 POLYLINE (MESH) M/N dimension field-boundary control is closed by [its receipt](docs/research/parser-security-ac1021-polyline-mesh-dimension-truncation-2026-12-05.md); both BS fields refuse when the declared object end cuts into the selector, clear staged state and accept corrected same-instance retry under regular and AddressSanitizer runs. The AC1024 counterpart is closed by [its receipt](docs/research/parser-security-ac1024-polyline-mesh-dimension-truncation-2026-12-05.md); it uses the generated R2010 body/handle-stream split and qualifies the same bounded M/N field reads, state reset and corrected same-instance retry. The Binary DXF group 90 direct-record truncation profile is closed by [its receipt](docs/research/parser-security-binary-dxf-group90-int32-truncation-2026-12-05.md); its four incomplete Int32 payload lengths clear record state without observer publication, then corrected same-reader retry succeeds. File-level callback/output behavior remains an active parent gate. The hosted-profile frozen CTest inventory now includes both vectors (1,507 registered names; `check-inventory` and workflow validation passed). The AC1027 whole-file `readBuffer` callback boundary for group 90 is closed by [its receipt](docs/research/parser-security-binary-dxf-group90-readbuffer-callback-2026-12-05.md): preceding valid POINT callbacks can be visible before refusal, while the malformed LWPOLYLINE callback is withheld and corrected retry succeeds. The file-backed `dxfRW::read` route is closed by [its receipt](docs/research/parser-security-binary-dxf-group90-file-reader-callback-2026-12-05.md), which confirms the same prefix-callback behavior and corrected retry under regular and AddressSanitizer tests. Existing cross-platform qualification workflows and a scheduled/manual deterministic fuzz lane predated the SEC.5 review, so its earlier “no project workflow” rationale was stale. The SEC.5 parent release-gate item was retired and split into workflow registration, hosted-run evidence and coverage-guided release-corpus outcomes. The sanitizer workflow-registration slice is closed by [its receipt](docs/research/parser-security-hosted-sanitizer-workflow-2026-12-05.md), and the Clang/libFuzzer workflow-registration slice by [its receipt](docs/research/parser-security-hosted-libfuzzer-workflow-2026-12-05.md). Neither receipt claims a hosted run. TABLE receipts: [manual-position](docs/research/parser-security-ac1024-table-manual-position-count-2026-12-05.md), [row-range](docs/research/parser-security-ac1024-table-row-range-count-2026-12-05.md), [inline column](docs/research/parser-security-ac1024-table-inline-column-count-2026-12-05.md), [inline row](docs/research/parser-security-ac1024-table-inline-row-count-2026-12-05.md), [inline row cell](docs/research/parser-security-ac1024-table-inline-row-cell-count-2026-12-05.md), [inline cell content](docs/research/parser-security-ac1024-table-inline-cell-content-count-2026-12-05.md), [column custom items](docs/research/parser-security-ac1024-table-column-custom-item-count-2026-12-05.md), [cell custom items](docs/research/parser-security-ac1024-table-cell-custom-item-count-2026-12-05.md), [row custom items](docs/research/parser-security-ac1024-table-row-custom-item-count-2026-12-05.md), [cell attributes](docs/research/parser-security-ac1024-table-cell-attribute-count-2026-12-05.md), [field references](docs/research/parser-security-ac1024-table-field-reference-count-2026-12-05.md), and [merged ranges](docs/research/parser-security-ac1024-table-merged-range-count-2026-12-05.md).

## Remaining execution queue

| Slice | State | Next action and acceptance |
|---|---|---|
| `SEC.4.dwg-page-profiles-after-ac1018-system-page-physical-extent.remaining` | Conditional | The AC1018/R2004 system-page compressed-payload extent is closed. Select the next exact AC1021 range/arithmetic or R2004+ page profile and bind its ODA layout, physical refusal boundary, output/state behavior and corrected retry. |
| `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-polyline-mesh-dimension-count-truncation.remaining` | Conditional | Select the next exact DWG count/length source and version outside the now-closed AC1021/AC1024 POLYLINE (MESH) M/N field-boundary profiles; bind its ODA layout, positive control, intended guard, state/output behavior and corrected retry. |
| `SEC.4.remaining-reference-cycle-after-ac1021-xrecord-owned-dictionary-cycle.remaining` | Conditional | The generated AC1021 XRECORD-owned DICTIONARY cycle is closed with bounded traversal, destination preservation, corrected same-adapter retry and typed graph readback. Select a distinct owner/version with an acyclic/cyclic pair, exact traversal contract, refusal/diagnostic, caller/output behavior and corrected retry where supported. |
| `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-strict-output-byte-context.remaining` | Conditional | Binary DXF groups 90, 10, 310, 319, 311–318, 1004, 1001, XDATA groups 1000/1003/1005 terminators, group 1002 structure preflight, vectors 1010–1013, scalar doubles 1040–1042, integer groups 1070/1071, unknown types 1006–1009, double truncation 1043–1059, generic I16 1060–1069, and selected XRECORD I64 160–169, I16 170–179/60–79/270–279, I32 90–99, doubles 38–59/140–149, byte 280–289, binary chunks 310–319, handles 320–329, soft-pointer IDs 330–339, hard-pointer IDs 340–349, soft-owner IDs 350–359, hard-owner IDs 360–369, text 1–4/6–9/300–309, control group 102, and points 10–17/210–219 are covered. Reader, writer and strict-output framing is qualified for generated AC1027 XRECORD 280–289 and DICTIONARY 280/281 contexts. Other non-XRECORD group-280–289 grammars, independent producers, DWG behavior, and other DXF/DWG owners remain unqualified. Select the next exact source-backed input/output owner and test malformed refusal, state/output preservation, and corrected retry where supported. |
| `SEC.5.security-release-gate.remaining` | Conditional | Sanitizer and fuzz workflow registration is complete, but hosted runs on an exact release candidate, crash disposition, corpus hashes and platform coverage have not been recorded.|

## Acceptance rules

- Prefer public in-memory entry points for fuzzing. Use a fresh reader and callback sink per input unless the test specifically targets retry and state reset.
- Bound input size, decoded output, object counts, nesting, total work and runtime. Check arithmetic before allocation and before pointer or offset calculations.
- Keep generated and proprietary inputs separate. Commit only locally generated fixtures or fixtures with approved repository provenance.
- Record the exact malformed condition and prove the case reaches it. A no-crash run does not establish complete parser security.
- Preserve valid controls, destination sentinels, ordinary callbacks and corrected same-instance retry for paths where those contracts apply.
- Run focused tests for each change. Keep platform, compiler and sanitizer coverage visible; missing runtimes are explicit prerequisites, not implied passes.

## Progress

The detailed cybersecurity queue is **129/134 (96.3%; ratio 96.268657%)** complete: five items remain open, all conditional, none ready or blocked. The generated AC1021 XRECORD-owned DICTIONARY cycle slice is now closed with bounded refusal, destination preservation, same-adapter corrected retry and typed ownership readback; this earns +1 completed slice (+0.746269 pp at the after-commit denominator), with denominator growth contributing −0.718213 pp for a net +0.028055 pp. The AC1015 POLYLINE_3D/VERTEX repeated-next-link cycle slice is now closed with a valid control, cycle refusal, quarantine/no-publication checks, and exact current-source identity revalidation. The receipt documents that corrected same-reader retry is unsupported at this detached/rejected-frame boundary; this closure does not generalize to other graph cycles or full-file/native producer behavior. This earns one completed slice (+1.2 percentage points) with no denominator change. The generated AC1024 MLINE Numverts control is closed: the complete over-limit body is refused, staged entity state resets, and corrected input succeeds on the same parser instance under regular and AddressSanitizer focused tests. This earns one completed slice (+1.2 points at the after-commit denominator); scope refinement adds one active residual, so the cumulative ratio rises by about 0.06 points while the displayed percentage remains 95.2%. The generated Binary DXF group 90 direct-record control is also closed: the complete value and all four incomplete payload lengths passed, malformed observer publication was suppressed, and same-reader retry succeeded under regular and AddressSanitizer tests. This earns one slice (+1.2 points at the after-commit denominator) with one active residual added; the ratio rises about 0.06 points to 95.294118% (displayed 95.3%). The AC1027 `readBuffer` callback boundary for group 90 is also closed; this earns one slice (+1.2 points at the after-commit denominator) with one active residual added, moving the cumulative ratio about +0.05 points to 95.348837% (still displayed 95.3%). A prior valid POINT callback remains visible before parse failure, so the file-backed output and callback transaction gate stays open. The file-backed `dxfRW::read` route also passed all four group-90 truncations and corrected retry; this earns one slice (+1.1 points at the after-commit denominator) with one active residual added. The ratio rises +0.053462 points to 95.402299% (displayed 95.4%). Earlier valid POINT callbacks remain visible, so destination-output preservation is still open. The AC1021 POLYLINE (MESH) M/N field-boundary control also closes: both fields fail when the declared object end cuts into the BS selector, clear the previously parsed mesh and accept corrected same-parser retry. This earns one slice (+1.1 points at the after-commit denominator), adds the AC1024 counterpart as ready, and changes scope by one: 84/88, net +0.052247 points to 95.454545% (displayed 95.5%). The AC1024 POLYLINE (MESH) counterpart then passed with the R2010 object-data/handle-stream boundary, reset state on both M/N truncations and corrected same-instance retries. It closes the ready item and adds one conditional next-owner slice: 85/89, earned +1.123596 pp, denominator effect −1.072523 pp, net +0.051073 pp to 95.505618% (displayed 95.5%). The AC1018/R2004 system-page compressed-payload extent then passed its one-byte-short physical bound, output-preservation and corrected same-reader retry controls. It closes the selected page-profile child and adds a conditional residual for the remaining AC1021 and R2004+ page profiles: 86/90, net +0.049938 pp to 95.555556% (displayed 95.6%), with four conditional slices remaining. The Binary DXF group 90 CLI destination gate then passed all four truncated-value cases: each preserved the existing destination, while the complete file converted successfully over the sentinel. The established POINT-prefix callback and withheld LWPOLYLINE callback behavior is recorded without promising callback rollback. This closes the selected consumer-output child and adds a residual for other DXF/DWG truncation owners: 87/91, net +0.048840 pp to 95.604396% (displayed 95.6%), with four conditional slices remaining. The ASCII DXF group 10 CLI gate refused both the truncated exponent and EOF-during-value inputs, preserved the destination, and accepted the corrected file on the same `dxfRW` reader. The Binary DXF group 10 CLI gate refused all eight incomplete DOUBLE payload lengths, preserved each destination sentinel, and accepted the corrected file on the same reader and CLI. The Binary DXF group 310 gate rejected a missing length byte and payload prefixes of zero through two bytes, preserved all four destination sentinels, and accepted the corrected file on the same reader and CLI. The group 310 size-limit gate rejected a physically complete 128-byte chunk, preserved the destination sentinel and accepted a corrected 127-byte chunk. The group 319 gate then rejected its missing length byte and all three incomplete payload prefixes, preserved each destination sentinel and accepted corrected same-reader/CLI input. The shared group 311–318 gate rejected all 32 missing-length and payload-prefix inputs, preserved each destination sentinel, and accepted every complete code file through the CLI. The group 1004 XDATA gate rejected its missing-length and three incomplete payload inputs, preserved every destination sentinel and accepted the corrected file on the same reader and CLI. The group 1004 size-boundary gate accepted the complete 127-byte XDATA chunk and rejected the physically complete 128-byte chunk while preserving the CLI sentinel and corrected retry. The group 1001 XDATA terminator gate rejected EOF without NUL, preserved the prior POINT callback and CLI sentinel, withheld the LINE callback and accepted corrected same-reader/CLI input. The group 1000, 1003 and 1005 XDATA string gate rejected each missing-NUL value, preserved every destination and accepted corrected same-reader/CLI input. The group 1002 structure gate rejects unclosed XDATA at output preflight and preserves the destination. The vector-family gate rejected all 96 incomplete group 1010–1033 component payloads; the scalar-double gate rejected all 24 incomplete group 1040–1042 payloads. The integer gate rejected all six incomplete group 1070/1071 payloads, preserved every destination and accepted corrected same-reader/CLI input. The unknown-type gate rejected all four Binary DXF XDATA types 1006–1009 before value decoding, preserved the prior POINT callback and each CLI destination, and accepted the corrected control. The group-1043 double-reader gate rejected all eight incomplete payloads, preserved each destination, and passed corrected same-reader retry; complete group-1043 value retention is not qualified. The 1044–1059 generic-double gate rejected all 128 incomplete payloads, preserved every destination, and passed corrected same-reader retry; complete values and standardized XDATA semantics are not qualified. The Binary DXF XDATA-position integer gate rejected all 20 incomplete I16 payload prefixes across groups 1060–1069, preserved every CLI destination and passed corrected same-reader retry. Complete-value retention and standardized XDATA semantics remain unqualified. The Binary DXF XRECORD I64 gate rejected all 80 incomplete payload prefixes across groups 160–169, preserved every CLI destination, and passed corrected same-reader retry; complete callbacks retained the ten typed values. The XRECORD I16 gate rejected all 20 incomplete payload prefixes across groups 170–179, preserved each CLI destination, and passed corrected same-reader retry; complete callbacks retained the ten signed values. The XRECORD groups 60–79 gate rejected all 40 incomplete payload prefixes, preserved every CLI destination, and passed corrected same-reader retry; complete callbacks retained the twenty signed values. The XRECORD groups 270–279 gate rejected all 20 incomplete payload prefixes, preserved every CLI destination, and passed corrected same-reader retry; complete callbacks retained the ten signed values. The Binary DXF XRECORD I32 groups 90–99 gate rejected all 40 incomplete payload prefixes, preserved every CLI destination, and passed corrected same-reader retry; complete callbacks retained the ten signed values. The XRECORD double groups 140–149 gate rejected all 80 incomplete payload prefixes, preserved every CLI destination, and passed corrected same-reader retry; complete callbacks retained all ten values. The XRECORD text groups 1–4 gate rejected all 68 prefixes without NUL terminators, preserved every CLI destination, and passed corrected same-reader retry; complete callbacks retained all four STRING values. The XRECORD text groups 6–9 gate rejected all 68 prefixes without NUL terminators, preserved every CLI destination, and passed corrected same-reader retry; complete callbacks retained all four STRING values. The XRECORD text groups 300–309 gate rejected all 170 prefixes without NUL terminators, preserved every CLI destination, and passed corrected same-reader retry; complete callbacks retained all ten STRING values. The XRECORD point groups 10–17 gate rejected all 192 incomplete X/Y/Z double payloads, preserved every CLI destination, and passed corrected same-reader retry; complete callbacks retained all eight COORD values. Progress is **115/120 (95.833333%; displayed 95.8%)**: earned credit +0.833333 pp, denominator effect −0.798319 pp, net +0.035014 pp from 95.798319% (display remains 95.8%). Five conditional items remain; none are ready or blocked. No production parser behavior changed. The group 102 control-string commit moved progress to 118/123 (95.934959%). The current XRECORD binary-chunk groups 310–319 slice adds one completed child and one residual, yielding 119/124 (95.967742%), net +0.032783 pp; five conditional items remain. The XRECORD arbitrary-handle groups 320–329 slice adds one completed child and one residual, yielding 120/125 (96.000000%), net +0.032258 pp: earned +0.800000 pp and denominator effect −0.767742 pp. The XRECORD soft-pointer groups 330–339 slice adds one completed child and one residual, yielding 121/126 (96.031746%), net +0.031746 pp: earned +0.793651 pp and denominator effect −0.761905 pp. The XRECORD hard-pointer groups 340–349 slice adds one completed child and one residual, yielding 122/127 (96.062992%), net +0.031246 pp: earned +0.787402 pp and denominator effect −0.756155 pp. The XRECORD soft-owner groups 350–359 slice adds one completed child and one residual, yielding 123/128 (96.093750%), net +0.030758 pp: earned +0.781250 pp and denominator effect −0.750492 pp. The XRECORD hard-owner groups 360–369 slice adds one completed child and one residual, yielding 124/129 (96.124031%), net +0.030281 pp: earned +0.775194 pp and denominator effect −0.744913 pp. The XRECORD byte groups 280–289 slice adds one completed child and one residual, yielding 125/130 (96.153846%), net +0.029815 pp: earned +0.769231 pp and denominator effect −0.739416 pp. The DICTIONARY byte groups 280/281 slice adds one completed child and one residual, yielding 126/131 (96.183206%), net +0.029360 pp: earned +0.763359 pp and denominator effect −0.733999 pp. Five conditional items remain, with none ready or blocked. The strict-output byte-context slice adds one completed child and one residual, yielding 127/132 (96.212121%), net +0.028915 pp: earned +0.757576 pp and denominator effect −0.728661 pp. Five conditional items remain, with none ready or blocked. The AC1021 extension-dictionary cycle slice adds one completed child and one residual, yielding 128/133 (96.240602%), net +0.028480 pp: earned +0.751880 pp and denominator effect −0.723399 pp. The AC1021 XRECORD-owned DICTIONARY cycle slice adds one completed child and one conditional residual, yielding 129/134 (96.268657%), net +0.028055 pp: earned +0.746269 pp and denominator effect −0.718213 pp. Five conditional items remain, with none ready or blocked. Historical receipts and per-commit reports remain below.
## Post-commit progress — `970866e38f95`

Commit `970866e38f9597d461d5e50e1ddb0499e14e7338` compared with first parent `41ac4c25e71ae93d87c903f5f9273aae90b18f83`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 8/101 (7.9%; ratio 7.920792%) | 8/101 (7.9%; ratio 7.920792%) | 93 → 93 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 7/38 (18.4%; ratio 18.421053%) | 7/38 (18.4%; ratio 18.421053%) | 31 → 31 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 0/0 (n/a; ratio n/a) | 1/5 (20.0%; ratio 20.000000%) | 0 → 4 | +1 | +1 units, +20.000000 pp (shown +20.0 pp) | n/a (denominator +5) | +0.000000 pp | n/a | n/a |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 5 → 5, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `C5.3.s01`, `P7-H.s01`, `P8-D2.input.s01`, `P8-D3.input.s01`.
- **refactoring_api:** ready 0 → 0, conditional 31 → 31, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 1, conditional 0 → 3, blocked 0 → 0; next ready: `SEC.2.long-campaign-asan-ubsan`.
  - closed: `SEC.1.surface-inventory`.
  - added: `SEC.1.surface-inventory`, `SEC.2.long-campaign-asan-ubsan`, `SEC.3.coverage-guided-drivers`, `SEC.4.hostile-record-corpus`, `SEC.5.security-release-gate`.

### Implementation speed
First-parent window `5f3835d3d5bc..970866e38f95`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 115315 seconds elapsed.
- **codec:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +1 net completed units in the window; closures in source-changing commits 0, other commits 1.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `5ba064cab0c1`

Commit `5ba064cab0c14d41fe45bc53cf40ac8ee9fde9af` compared with first parent `970866e38f9597d461d5e50e1ddb0499e14e7338`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 8/101 (7.9%; ratio 7.920792%) | 8/101 (7.9%; ratio 7.920792%) | 93 → 93 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 7/38 (18.4%; ratio 18.421053%) | 7/38 (18.4%; ratio 18.421053%) | 31 → 31 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 1/5 (20.0%; ratio 20.000000%) | 2/5 (40.0%; ratio 40.000000%) | 4 → 3 | +1 | +1 units, +20.000000 pp (shown +20.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +20.000000 pp | +20.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 5 → 5, conditional 88 → 88, blocked 0 → 0; next ready: `C4.1.s01`, `C5.3.s01`, `P7-H.s01`, `P8-D2.input.s01`, `P8-D3.input.s01`.
- **refactoring_api:** ready 0 → 0, conditional 31 → 31, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 1 → 0, conditional 3 → 3, blocked 0 → 0; next ready: —.
  - closed: `SEC.2.long-campaign-asan-ubsan`.

### Implementation speed
First-parent window `d2bfce190f01..5ba064cab0c1`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 115010 seconds elapsed.
- **codec:** +5 net completed units in the window; closures in source-changing commits 0, other commits 5.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +2 net completed units in the window; closures in source-changing commits 0, other commits 2.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `799f08366071`

Commit `799f0836607117bcb688575e10174ff22268af55` compared with first parent `2a27d97bf1ed7ff2bf9167f8fdd4d1de29334a6a`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 81/86 (94.2%; ratio 94.186047%) | 82/86 (95.3%; ratio 95.348837%) | 5 → 4 | +1 | +1 units, +1.162791 pp (shown +1.2 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +1.162791 pp | +1.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 5 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.reference-cycle-after-acis-sab21800-face-loop`.

### Implementation speed
First-parent window `9ebb13c50e31..799f08366071`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 8117 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `6edc2cd5e087`

Commit `6edc2cd5e0879d96b18c72dfdf3d89753a6d86fb` compared with first parent `799f0836607117bcb688575e10174ff22268af55`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 82/86 (95.3%; ratio 95.348837%) | 83/87 (95.4%; ratio 95.402299%) | 4 → 4 | +1 | +1 units, +1.149425 pp (shown +1.1 pp) | -1.095964 pp (denominator +1) | +0.000000 pp | +0.053462 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.binary-dxf-string-terminator-truncation-corpus`.
  - added: `SEC.4.binary-dxf-string-terminator-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-string-terminator`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-ascii-dxf-group10`.

### Implementation speed
First-parent window `37a5d5c6b17e..6edc2cd5e087`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 8330 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `b654d5225d0e`

Commit `b654d5225d0ed357c7f6b8e103ef0e73eec2f3ab` compared with first parent `6edc2cd5e0879d96b18c72dfdf3d89753a6d86fb`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 83/87 (95.4%; ratio 95.402299%) | 84/88 (95.5%; ratio 95.454545%) | 4 → 4 | +1 | +1 units, +1.136364 pp (shown +1.1 pp) | -1.084117 pp (denominator +1) | +0.000000 pp | +0.052247 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1032-tablestyle-cell-border-count-corpus`.
  - added: `SEC.4.ac1032-tablestyle-cell-border-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1032-tablestyle-border-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1024-leader-point-count`.

### Implementation speed
First-parent window `e8e3c8495a0c..b654d5225d0e`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 9023 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `fac5cb74e510`

Commit `fac5cb74e5106b9e41c6531c09c85d4fc62f2408` compared with first parent `b654d5225d0ed357c7f6b8e103ef0e73eec2f3ab`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 84/88 (95.5%; ratio 95.454545%) | 85/89 (95.5%; ratio 95.505618%) | 4 → 4 | +1 | +1 units, +1.123596 pp (shown +1.1 pp) | -1.072523 pp (denominator +1) | +0.000000 pp | +0.051073 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-page-map-physical-envelope-corpus`.
  - added: `SEC.4.ac1021-page-map-physical-envelope-corpus`, `SEC.4.dwg-page-profile-after-ac1021-page-map-physical-envelope`.
  - retired: `SEC.4.dwg-page-profile-after-ac1021-r2007-data-pages`.

### Implementation speed
First-parent window `e5fa98ea96bd..fac5cb74e510`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 9522 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `ed09f88dec41`

Commit `ed09f88dec41d73467382211e32f0948a4221f6c` compared with first parent `fac5cb74e5106b9e41c6531c09c85d4fc62f2408`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 85/89 (95.5%; ratio 95.505618%) | 86/90 (95.6%; ratio 95.555556%) | 4 → 4 | +1 | +1 units, +1.111111 pp (shown +1.1 pp) | -1.061174 pp (denominator +1) | +0.000000 pp | +0.049938 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1027-binary-dxf-signature-terminator-truncation-corpus`.
  - added: `SEC.4.ac1027-binary-dxf-signature-terminator-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-signature-terminator`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-string-terminator`.

### Implementation speed
First-parent window `c0330ac8391b..ed09f88dec41`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 9236 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `f30217172d07`

Commit `f30217172d079927b0a59cf4eae71a831ef22fc2` compared with first parent `ed09f88dec41d73467382211e32f0948a4221f6c`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 86/90 (95.6%; ratio 95.555556%) | 87/91 (95.6%; ratio 95.604396%) | 4 → 4 | +1 | +1 units, +1.098901 pp (shown +1.1 pp) | -1.050061 pp (denominator +1) | +0.000000 pp | +0.048840 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.binary-dxf-group310-payload-truncation-corpus`.
  - added: `SEC.4.binary-dxf-group310-payload-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-signature-terminator`.

### Implementation speed
First-parent window `ebc685b3efdc..f30217172d07`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 32608 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `9b0b909f33aa`

Commit `9b0b909f33aa34e6b9bd9076cf53d8f854b05b0b` compared with first parent `f30217172d079927b0a59cf4eae71a831ef22fc2`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 87/91 (95.6%; ratio 95.604396%) | 88/92 (95.7%; ratio 95.652174%) | 4 → 4 | +1 | +1 units, +1.086957 pp (shown +1.1 pp) | -1.039178 pp (denominator +1) | +0.000000 pp | +0.047778 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.binary-dxf-group310-length-byte-truncation-corpus`.
  - added: `SEC.4.binary-dxf-group310-length-byte-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310-length-byte`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310`.

### Implementation speed
First-parent window `fd2ca64b8622..9b0b909f33aa`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 31709 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `8b08c4a261e1`

Commit `8b08c4a261e11e22e1b6fb00e0e8cd16acbca2fd` compared with first parent `9b0b909f33aa34e6b9bd9076cf53d8f854b05b0b`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 88/92 (95.7%; ratio 95.652174%) | 89/93 (95.7%; ratio 95.698925%) | 4 → 4 | +1 | +1 units, +1.075269 pp (shown +1.1 pp) | -1.028518 pp (denominator +1) | +0.000000 pp | +0.046751 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.binary-dxf-group310-code-truncation-corpus`.
  - added: `SEC.4.binary-dxf-group310-code-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310-code`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310-length-byte`.

### Implementation speed
First-parent window `dc888c81bc3b..8b08c4a261e1`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 30930 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `d8c9bdaf6da1`

Commit `d8c9bdaf6da1e58b44a49041992a7bee238676d6` compared with first parent `8b08c4a261e11e22e1b6fb00e0e8cd16acbca2fd`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 89/93 (95.7%; ratio 95.698925%) | 90/94 (95.7%; ratio 95.744681%) | 4 → 4 | +1 | +1 units, +1.063830 pp (shown +1.1 pp) | -1.018074 pp (denominator +1) | +0.000000 pp | +0.045756 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1027-binary-dxf-signature-body-present-truncation-corpus`.
  - added: `SEC.4.ac1027-binary-dxf-signature-body-present-truncation-corpus`, `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-signature-body-present`.
  - retired: `SEC.4.residual-dxf-dwg-truncation-after-binary-dxf-group310-code`.

### Implementation speed
First-parent window `2a27d97bf1ed..d8c9bdaf6da1`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 30636 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `d4a7d2f66c8a`

Commit `d4a7d2f66c8adb5e92e7f09dc2f9b795ed77c81d` compared with first parent `d8c9bdaf6da1e58b44a49041992a7bee238676d6`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 90/94 (95.7%; ratio 95.744681%) | 91/95 (95.8%; ratio 95.789474%) | 4 → 4 | +1 | +1 units, +1.052632 pp (shown +1.1 pp) | -1.007839 pp (denominator +1) | +0.000000 pp | +0.044793 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-column-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-column-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-column-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1032-tablestyle-border-count`.

### Implementation speed
First-parent window `799f08366071..d4a7d2f66c8a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 30267 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `7e91d01cea6a`

Commit `7e91d01cea6a0fb8ce3806ee2f51008d4437ee77` compared with first parent `d4a7d2f66c8adb5e92e7f09dc2f9b795ed77c81d`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 91/95 (95.8%; ratio 95.789474%) | 92/96 (95.8%; ratio 95.833333%) | 4 → 4 | +1 | +1 units, +1.041667 pp (shown +1.0 pp) | -0.997807 pp (denominator +1) | +0.000000 pp | +0.043860 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-row-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-row-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-row-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-column-count`.

### Implementation speed
First-parent window `6edc2cd5e087..7e91d01cea6a`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 30375 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `e787a862da36`

Commit `e787a862da36421d7e5f9ead272142a9d366b502` compared with first parent `7e91d01cea6a0fb8ce3806ee2f51008d4437ee77`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 92/96 (95.8%; ratio 95.833333%) | 93/97 (95.9%; ratio 95.876289%) | 4 → 4 | +1 | +1 units, +1.030928 pp (shown +1.0 pp) | -0.987973 pp (denominator +1) | +0.000000 pp | +0.042955 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-cell-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-cell-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-row-count`.

### Implementation speed
First-parent window `b654d5225d0e..e787a862da36`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 29648 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `37e069ddf892`

Commit `37e069ddf892189a814da922996d742261fd7d82` compared with first parent `e787a862da36421d7e5f9ead272142a9d366b502`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 93/97 (95.9%; ratio 95.876289%) | 94/98 (95.9%; ratio 95.918367%) | 4 → 4 | +1 | +1 units, +1.020408 pp (shown +1.0 pp) | -0.978329 pp (denominator +1) | +0.000000 pp | +0.042079 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-cell-content-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-cell-content-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-content-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-count`.

### Implementation speed
First-parent window `fac5cb74e510..37e069ddf892`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 28918 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `7ae2134bbfbf`

Commit `7ae2134bbfbfcb367d1867757d038dd584709cef` compared with first parent `37e069ddf892189a814da922996d742261fd7d82`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 94/98 (95.9%; ratio 95.918367%) | 95/99 (96.0%; ratio 95.959596%) | 4 → 4 | +1 | +1 units, +1.010101 pp (shown +1.0 pp) | -0.968872 pp (denominator +1) | +0.000000 pp | +0.041229 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-cell-attribute-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-cell-attribute-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-attribute-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-content-count`.

### Implementation speed
First-parent window `ed09f88dec41..7ae2134bbfbf`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 28758 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `ce792be84477`

Commit `ce792be84477016498ee8091501fce4e81d9fb23` compared with first parent `7ae2134bbfbfcb367d1867757d038dd584709cef`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 95/99 (96.0%; ratio 95.959596%) | 96/100 (96.0%; ratio 96.000000%) | 4 → 4 | +1 | +1 units, +1.000000 pp (shown +1.0 pp) | -0.959596 pp (denominator +1) | +0.000000 pp | +0.040404 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-cell-custom-item-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-cell-custom-item-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-custom-item-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-attribute-count`.

### Implementation speed
First-parent window `f30217172d07..ce792be84477`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5203 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `aa274d690321`

Commit `aa274d690321db5579498a7db0ca5047a032a469` compared with first parent `ce792be84477016498ee8091501fce4e81d9fb23`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 96/100 (96.0%; ratio 96.000000%) | 97/101 (96.0%; ratio 96.039604%) | 4 → 4 | +1 | +1 units, +0.990099 pp (shown +1.0 pp) | -0.950495 pp (denominator +1) | +0.000000 pp | +0.039604 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-column-custom-item-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-column-custom-item-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-column-custom-item-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-cell-custom-item-count`.

### Implementation speed
First-parent window `9b0b909f33aa..aa274d690321`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5121 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `6b9050a6c299`

Commit `6b9050a6c299be6e93d2800bd9cb8006e78f485b` compared with first parent `aa274d690321db5579498a7db0ca5047a032a469`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 97/101 (96.0%; ratio 96.039604%) | 98/102 (96.1%; ratio 96.078431%) | 4 → 4 | +1 | +1 units, +0.980392 pp (shown +1.0 pp) | -0.941565 pp (denominator +1) | +0.000000 pp | +0.038827 pp | +0.1 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-row-custom-item-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-row-custom-item-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-row-custom-item-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-column-custom-item-count`.

### Implementation speed
First-parent window `8b08c4a261e1..6b9050a6c299`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5396 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.

## Post-commit progress — `09096d2889f9`

Commit `09096d2889f9b6fc12d2c3f0b99854e39bc2f365` compared with first parent `6b9050a6c299be6e93d2800bd9cb8006e78f485b`. This commit is **non-source**; source paths: —.

| Plan | Before | After | Open slices | Completed count Δ | Earned credit | Denominator effect | Completed retirements | Net ratio change | Rounded display change |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `codec` | 87/281 (31.0%; ratio 30.960854%) | 87/281 (31.0%; ratio 30.960854%) | 194 → 194 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `consumer_3d_qualification` | 13/101 (12.9%; ratio 12.871287%) | 13/101 (12.9%; ratio 12.871287%) | 88 → 88 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `refactoring_api` | 8/38 (21.1%; ratio 21.052632%) | 8/38 (21.1%; ratio 21.052632%) | 30 → 30 | +0 | +0 units, +0.000000 pp (shown +0.0 pp) | +0.000000 pp (denominator +0) | +0.000000 pp | +0.000000 pp | +0.0 pp |
| `cybersecurity` | 98/102 (96.1%; ratio 96.078431%) | 99/103 (96.1%; ratio 96.116505%) | 4 → 4 | +1 | +1 units, +0.970874 pp (shown +1.0 pp) | -0.932800 pp (denominator +1) | +0.000000 pp | +0.038073 pp | +0.0 pp |

Earned credit uses closures minus reopenings at the after-commit denominator. The denominator effect holds the previous completed count constant. Completed retirements and transfers between groups affect the numerator as scope changes. These effects sum to the ratio-derived net change when both ratios are defined. Rounded display change uses the displayed one-decimal percentages.

### Slice and readiness detail
- **codec:** ready 9 → 9, conditional 185 → 185, blocked 0 → 0; next ready: `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.freecad-converter-boundary`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad-system`, `C0.2.remaining-after-dwg-value-callback.s01.consumer-contract.librecad3-system`, `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.named-block-line-eed.same-read-witness.reader-candidate`, `P4-B.1.s01`, `P4-C.1.s01`, `P5-F.1.s01`, `P5-G.1.s01`, `P6-E.1.s01`.
- **consumer_3d_qualification:** ready 0 → 0, conditional 88 → 88, blocked 0 → 0; next ready: —.
- **refactoring_api:** ready 0 → 0, conditional 30 → 30, blocked 0 → 0; next ready: —.
- **cybersecurity:** ready 0 → 0, conditional 4 → 4, blocked 0 → 0; next ready: —.
  - closed: `SEC.4.ac1021-tablecontent-merged-range-count-corpus`.
  - added: `SEC.4.ac1021-tablecontent-merged-range-count-corpus`, `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-merged-range-count`.
  - retired: `SEC.4.remaining-dwg-versioned-count-length-after-ac1021-tablecontent-row-custom-item-count`.

### Implementation speed
First-parent window `d8c9bdaf6da1..09096d2889f9`: 0/10 commits (0.0%) touched `src/` or `dwg2dxf/`; 0 distinct source paths; 5514 seconds elapsed.
- **codec:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **consumer_3d_qualification:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **refactoring_api:** +0 net completed units in the window; closures in source-changing commits 0, other commits 0.
- **cybersecurity:** +10 net completed units in the window; closures in source-changing commits 0, other commits 10.
Cadence records observed commit activity; it is not an effort estimate or ETA.
