# P5.4 group, mapping and mutation ledger — 601a62bfe

Audit scope: all 45 `metrics/*traceability.md` notes and P5 test consolidation commit subjects between `3afea759f` and `601a62bfe`, plus the plan's explicit 5.4 requirement. This does not independently rerun every historical reconstruction or mutation, or claim exhaustive semantic proof of every commit whose subject lacks deduplication keywords. Named notes contain original commits, source/target mappings, retained selectors, and prior mutation artifacts. These are evidence references, not fresh final-head runs.

The plan maps each deleted test assertion to an equivalent retained one and asks to intentionally break one covered behaviour per merged group. It does not explicitly prescribe that every mutation alter production code. A deliberately broken fixture establishes fixture or assertion sensitivity, but cannot establish production parser/writer/guard sensitivity. `F` = fixture/input/test-object or test helper mutation; `P` = production logic mutation; `H` = described historical production mutation with missing patch and/or restored log; `C` = direct helper control on changed input without production mutation. Missing P is a production-behaviour evidence gap, not proof that the plan explicitly requires P for every fixture-only extraction.

## Deleted assertions and retained test controls

| Group and retained mapping | Evidence and unresolved scope |
|---|---|
| ACIS loop projection `795afcff5`: eleven deleted duplicate `t.expect` expressions map one-for-one to previously invoked retained helper checks; [ACIS map](p5-acis-loop-dedup-traceability.md). | P: at archived `3d2c0f66`, isolated production continuity inversion produced clean/mutant/restored exits 0/1/0; four first mapped retained assertions and one additional assertion failed. Exact diff, commands and hashes are in the ACIS map. No claim of individual mutation for the other seven. |
| LINE/CIRCLE rollback `9754e56f1`: sequences shared but both profile invocations retained; [encoder map](p5-line-circle-encoder-dedup-traceability.md). | P: isolated LINE writer `bad_alloc` publication mutation fails both LINE versions; CIRCLE stays green; restore/rebuild passes. CIRCLE mutation not independently proven. |
| HATCH/MPOLYGON `7fe077fbf`: duplicate assertion helper shared; both drivers and six versions retained; [boundary map](p5-hatch-boundary-dedup-traceability.md). | H: recorded writer mutation caught first HATCH AC1015, exact patch missing. F: fixture ratio mismatch reaches HATCH and MPOLYGON each version; no P mutation shown for MPOLYGON or later versions. |
| XRECORD/XDATA malformed-retry `d9902965c`, `1e7f95bfd`: 17+7 blocks become helper calls; profiles and assertions remain; [callback map](p5-xrecord-callback-dedup-traceability.md). | F: complete bytes substituted for malformed prefixes; I64 and vector paths fail, restoration passes. No P callback/parser mutation. |
| Retained-text hardening `72a0d017a`: 28 lambdas consolidated; map records 276 original static assertions, not 276 dynamic runs; [hardening map](p5-hardening-retained-text-dedup-traceability.md). | F: LTYPE fixture description catches selected value checks; no P codec mutation and no individual mutation of other profiles. |
| DWG object allocation stream selectors `492ddc1dd`, `563f6bbb4`: 16 selectors shared; map records 213 static sites including IMAGEDEF spelling; [stream map](p5-dwg-object-allocation-stream-dedup-traceability.md). | P: APPID and PlotSettings writer catch mutations each fail retained rollback CTest and restored build passes. F/C: seven-mode pointer mapping controls; no individual P mutation for all records/modes. |

## Shared test-fixture groups

No claim that a test or assertion was deleted follows merely from sharing a helper. Each note maps original bodies and retained consumers. Absence of a P mutation is flagged when evidence only touches fixture or test state.

| Shared group and mapping note | Mutation evidence and missing production scope |
|---|---|
| [AC1021 BitLong counts](p5-ac1021-count-bitlong-patch-fixture-traceability.md): 2D POLYLINE, LWPOLYLINE and INSERT patch helper; mesh dimension separately retained. | F: +1 count caught before parser refusal; separate test-state reset/retry and M/N boundary faults. No P count-guard mutation. |
| [AC1024 BitLong counts](p5-ac1024-count-bitlong-patch-fixture-traceability.md): eight drivers share signed patch. | F: +1 count caught by independent patched-field check before parser refusal; no P guard mutation. |
| [Unsigned LEADER/SPLINE BitLong](p5-unsigned-count-bitlong-patch-fixture-traceability.md): unsigned-specific count patch retained. | F: +1 rejected before parser refusal; no P guard mutation. |
| [AC1024 count frame](p5-ac1024-count-frame-dedup-traceability.md): IMAGE/LEADER and five MLEADER frame copies. | F: handle-stream size +1 fails positive/body scanners before refusal; no P count guard. |
| [AC1024 entity count follow-up](p5-ac1024-entity-count-reset-retry-traceability.md): IMAGE, LEADER, LWPOLYLINE, MESH retain reset/retry. | F: stale/missing post-parse test-object state rejected; no P guard mutation. |
| [MLEADER count security](p5-mleader-count-security-dedup-traceability.md): five frame/patch/parse and two prefix helpers; distinct scanners retained. | F: wrong generated count rejected before guard; post-parse test-state mutation reaches reset/retry. No P guard mutation. |
| [MLEADER neighboring bits](p5-mleader-neighboring-bits-fixture-traceability.md): five changed-bit helper copies. | F: scratch neighboring-bit perturbation detected; no P parser mutation. |
| [DWG count wire](p5-dwg-count-fixture-dedup-traceability.md): five reference and bit append helpers with preserved profiles. | H: four resource-cap mutants failed after refusal; exact patch missing, SPATIAL_FILTER failed earlier. F: all five reset/retry checks reached with post-parse state faults; no P SPATIAL_FILTER guard proof. |
| [DWG count handle roles](p5-dwg-count-handle-role-fixture-traceability.md): distinct zero-handle policies retained. | F: value/zero-role policy helper mutations detected; no P parser guard mutation. |
| [BLOCK_RECORD/GROUP count](p5-block-group-count-fixture-traceability.md): shared handle and string-stream helpers; five tests retained. | F: fixture handle and stream-marker corruptions detected; no P parser mutation. |
| [AC1021 geometry wire](p5-ac1021-geometry-wire-dedup-traceability.md): LINE/ARC/ELLIPSE fixture helpers. | H: writer mutation failures and restored passes survive but exact diffs absent. F: exact size-field mutation now caught by added readback; no independent producer proof. |
| [Extended string fixture](p5-extended-string-fixture-dedup-traceability.md): LAYER_INDEX/TABLESTYLE string frames; three calls reconstruct. | F: early invalid-frame rejection; later reset/retry object faults reach style and border checks. No P count/border guard mutation. |
| [SOLID/TRACE frame fixture](p5-solid-trace-frame-fixture-traceability.md): shared CRC frame body; two drivers retained. | F: payload flip detected at CRC branch before later parser/footer checks; no P writer mutation. |
| [GROUP/POLYLINE fixture](p5-group-polyline-fixture-dedup-traceability.md): shared fixture and material policy, both drivers retained. | H: GROUP writer mutation failure and restored logs, exact patch absent. F: member-clearing fixture triggers first positive/refusal cases. |
| [POLYLINE membership](p5-polyline-membership-dedup-traceability.md): three drivers share EED/exception helpers, unused classes removed. | H: earlier writer mutant fails before shared adapter loops; F: owner and parent/child EED test-state corruptions reach their retained loops. No direct P mutation of those later loops. |
| [MLINE source fixture](p5-mline-source-fixture-dedup-traceability.md): both dependency and whole-source drivers retain independent assertions. | H: whole-source completion mutation recorded, patch missing. F: bad binary signature plus later quota/adversary/input test faults; not P qualifier/callback/parser mutation. |
| [Generated HEADER fixture](p5-header-output-fixture-dedup-traceability.md): three original fixture output writers merged. | F: broken following LINE sentinel rejected by three selectors; no P writer mutation. |
| [MATERIAL/FBX variant comparator](p5-material-variant-comparator-dedup-traceability.md): three original lambdas mapped, four out of scope. | F: the retained complete-MATERIAL-root physical selector fails when the scratch shared comparator rejects equal codes; clean and restored runs pass. This is a test-comparator mutation, not a P writer mutation or proof of all three selectors. |
| [Attempt-counted allocation](p5-attempt-counted-allocation-dedup-traceability.md): POINTCLOUDDEF/COLORMAP/WIPEOUT trackers. | H: old failed-publication log, exact patch missing. F: destination corruption after first reached allocation failure; no direct P publication mutation. |
| [One-shot OBJECTS allocation](p5-one-shot-allocation-dedup-traceability.md): six drivers share state and failure scope. | H: prior mutant produced five failures and dynamic-block passed; exact patch/restored log absent. F: post-failure destination corruption reaches six checks. |
| [DATATABLE/LIGHTLIST one-shot](p5-datatable-lightlist-one-shot-fixture-traceability.md): independent failure scopes shared. | F: destination corruption at selected failure, no P rollback mutation. |
| [Original five table allocation](p5-original-table-allocation-dedup-traceability.md): APPID/DIMSTYLE/LAYER/LTYPE/TEXTSTYLE tracker. | H: old mutant five failures but three before sweep/silent and exact patch absent. F: first-offset destination corruption reaches all five sweeps; no P publication proof for all. |
| [VIEW/VPORT/UCS allocation](p5-view-vport-ucs-allocation-dedup-traceability.md): tracker sharing preserves seven versions/two encodings. | F: post-failure destination corruption caught at first offset; no P output transaction mutation. |
| [Persistent OBJECTS allocation](p5-persistent-objects-allocation-dedup-traceability.md): 12 drivers share tracker. | H: earlier SCALE rollback failure, MATERIAL failed early, exact patch absent. F: MATERIAL/SCALE and later DICTIONARYWDFLT first-offset checks; no all-12 P mutation. |
| [Tracked allocation group 1](p5-tracked1-allocation-dedup-traceability.md): 11 trackers shared. | H: DBCOLOR detected, MLEADERSTYLE silent; patch missing. F: DBCOLOR/MLEADERSTYLE first-offset destination corruption; no all-11 P mutation. |
| [Tracked allocation group 2](p5-tracked2-allocation-dedup-traceability.md): FIELD/EVALUATIONGRAPH/TABLEGEOMETRY/ATTRIB share tracker. | H: historical ATTRIB stopped before sweep; patch missing. F: all four first-offset destination checks reached; not P publication. |
| [Tracked OBJECTS export](p5-objects-tracked-export-fixture-traceability.md): MATERIAL/PLOTSETTINGS/associative geometry adapter fixture. | F: suppress failed-allocation report; first failure rejected, no P rollback mutation. |
| [VARIABLES tracked export](p5-variables-tracked-export-fixture-traceability.md): WIPEOUT/RASTER variables and SUNSTUDY adapter fixture. | F: suppress failed-allocation report; first failure rejected, no P rollback mutation. |
| [Tracked OBJECTS emission](p5-tracked-objects-emission-fixture-traceability.md): dependency/TABLECONTENT/DATALINK shared callback. | F: suppress failed-allocation count; first failure rejected, no P rollback mutation. |
| [Table allocation I/O](p5-table-allocation-io-fixture-traceability.md): TEXTSTYLE/DIMSTYLE/LAYER version/reader helper. | F: returned destination byte altered after failed allocation, no P rollback mutation. |
| [Extended table I/O](p5-table-allocation-io-extended-traceability.md): LTYPE/VIEW/VPORT/UCS version/reader helper. | F: returned destination byte altered at first failure; VPORT reachability separately diagnosed, no P rollback mutation. |
| [Tracked FIELD byte reads](p5-binary-read-allocation-fixture-traceability.md): FIELD/EVALUATIONGRAPH/TABLEGEOMETRY/ATTRIB byte-reader. | F: returned sentinel byte flipped, ATTRIB sweep diagnosed; no P rollback mutation. |
| [Entity snapshot byte reads](p5-binary-read-entity-snapshot-traceability.md): 3D/DATATABLE/LIGHTLIST byte-reader. | F: returned sentinel byte flipped after failure; cumulative one-shot counter limits current-offset inference; no P rollback mutation. |
| [APPID/style byte reads](p5-binary-read-one-shot-table-traceability.md): APPID/MLINESTYLE/SORTENTSTABLE byte-reader. | F: returned sentinel byte flipped; cumulative tracker/silent-selector limitations recorded; no P rollback mutation. |
| [TABLESTYLE/CELLSTYLEMAP/XRECORD byte reads](p5-binary-read-style-objects-traceability.md): same shared reader. | F: returned sentinel byte flipped; silent CELLSTYLEMAP additionally diagnosed; no P rollback mutation. |
| [Extra tracked byte reads](p5-binary-read-tracked-extra-traceability.md): BLOCKREPRESENTATION/MLEADERSTYLE/PROXY_ENTITY/SUN. | F: returned sentinel byte flipped on failure; silent MLEADERSTYLE additionally diagnosed; no P rollback mutation. |

## Shared production helper groups

| Group and mapping | Mutation evidence and limits |
|---|---|
| [ACDS source-name resolver](p5-acds-source-name-dedup-traceability.md): APPID/LAYER lambdas become shared lookup. | C/F: changed input handle/name refused by exact isolated helper; no P resolver mutation or full callback/output claim. |
| [LayerStates unique lookup](p5-layerstates-unique-handle-dedup-traceability.md): two pairs of dictionary/XRECORD scans shared. | C/F: duplicate fixture handles rejected by extracted helper; no P mutation or full graph claim. |
| [Extension source frame](p5-extension-frame-dedup-traceability.md): DICTIONARY/XRECORD predicate bodies mapped and reconstructed. | P: removing type comparison from copied adapter makes production-linked DICTIONARY and XRECORD wrong-type checks fail, restore/rebuild passes; synthetic direct control, not independent producer output. |

## Prioritized gaps and concrete next actions

1. **ACIS actual duplicate deletion:** representative continuity mutation completed at archived `3d2c0f66` with documented patch, commands and clean/mutant/restored evidence; four of eleven mapped retained assertions failed. It does not individually mutation-test the other seven.
2. **Behavior versus fixture scope:** if qualification requires production failure sensitivity for parser and rollback assertions, choose one meaningful P mutant per relevant merged group rather than reclassifying fixture faults. Highest-value starting points: LAYER_INDEX/TABLESTYLE extended-string counts, MLEADER count-guard group, POLYLINE exception-adapter publication, and a representative shared tracked-OBJECTS transaction. Preserve patch and clean/mutant/restored logs; ensure the intended retained assertion, not an earlier fixture/admission check, fails. Before touching any `parseDwg` or reader code, follow the repository's ODA specification review requirement. This is a stronger evidence bar than the generic text of 5.4 by itself.
3. **Historically described P mutations:** reproduce or recover patches and restored logs for HATCH, AC1021 geometry, GROUP/POLYLINE, MLINE completion and older allocation groups. Distinguish failure at early admission from the actual retained assertion under review; some notes already provide stronger fixture-only late-phase follow-ups.
4. **Scope completeness:** this ledger indexes all 45 durable traceability notes and keyword-matched P5 consolidation commits, not an exhaustive semantic review of every refactor commit or all duplicate windows. Audit remaining test deletions and potential unnamed consolidation commits by diff against the P5 baseline before asserting that every deleted assertion and merged group is mapped. No note here establishes unchanged behavior solely because normalized duplicate-window counts fell.
5. **Evidence durability and head:** mutation diffs and logs are typically `/private/tmp` artifacts, not release files; notes often retain hashes and quoted outcomes but not patches. Preserve exact commands and reusable diffs or sufficient durable evidence for final review; rerun representative tests on the final integrated head where later source changes could invalidate historical evidence.

## Commit coverage method and explicit path crosswalk

The keyword pass was:

```sh
git log --oneline --no-merges 3afea759f..601a62bfe -- tests | \
  rg -i 'shar|dedup|consolidat|reus|duplicate|merge|common'
```

For every match, the hash was searched across the 45 notes. When the hash was absent from note prose, `git show --format='%h %s' --name-only HASH` identified the corresponding added/changed traceability note and touched tests. The crosswalk below records those cases (the first-mentioned item is the row above); paths are `metrics/p5-<stem>-traceability.md`:

| Commit | Note stem(s) |
|---|---|
| `a5509ea80` | `solid-trace-frame-fixture` |
| `7036be856` | `binary-read-entity-snapshot` |
| `c01e5c7ed` | `datatable-lightlist-one-shot-fixture`; also adds HATCH evidence |
| `b0a90918b` | `binary-read-one-shot-table` |
| `dd5601bf5` | `binary-read-style-objects` |
| `cdb2d3e4c` | `binary-read-tracked-extra` |
| `e3e425b3d` | `binary-read-allocation-fixture`; updates both table-I/O notes |
| `2b2061058` | `table-allocation-io-extended`; updates first table-I/O note |
| `a37cf5d96` | `table-allocation-io-fixture` |
| `a3bee5eee` | `mleader-neighboring-bits-fixture` |
| `77eb6b0e5` | `tracked-objects-emission-fixture` |
| `654daf7d8` | `unsigned-count-bitlong-patch-fixture` |
| `d1e8f873e` | `ac1021-count-bitlong-patch-fixture`, `ac1024-count-bitlong-patch-fixture` |
| `6e5e379e1` | `ac1021-count-bitlong-patch-fixture` |
| `870c0747d` | `variables-tracked-export-fixture` |
| `7a05a09f6` | `objects-tracked-export-fixture` |
| `8df2f6d26` | `ac1024-count-frame-dedup` |
| `0d2297318` | `block-group-count-fixture` |
| `1e7f95bfd` | `xrecord-callback-dedup` (existing note updated in later commit) |

The method checked all 45 tracked `*traceability.md` filenames are linked in this ledger; it is a coverage index, not independent verification of every claim inside each note. Subject matching can miss deletions or consolidations named `extract`, `factor`, `refactor` or unrelated wording, and the keyword pass also includes a separate `common` extraction that is not necessarily deduplication. Diff review remains necessary before calling the scope exhaustive. Temp mutation artifacts can expire.

## Baseline-to-head assertion and registration scope audit

A separate read-only lexical audit compared archived `3afea759f647ff3582e177edf9a92d122f1320eb` (the plan's measured baseline, **before** the P1 carve-out) with `c26f124d1ed6c7094d7c697f1fc1c98c727ccae1`. The complete pre-existing P5.4 note index above remains historical; this audit does not establish that every test or behavior is equivalent. The archive and scan commands were:

```sh
mkdir -p /private/tmp/pr106-p54-delete-audit/baseline /private/tmp/pr106-p54-delete-audit/head
git archive 3afea759f647ff3582e177edf9a92d122f1320eb tests | tar -x -C /private/tmp/pr106-p54-delete-audit/baseline
git archive c26f124d1ed6c7094d7c697f1fc1c98c727ccae1 tests | tar -x -C /private/tmp/pr106-p54-delete-audit/head
python3 /private/tmp/pr106-p54-delete-audit/scan.py > /private/tmp/pr106-p54-delete-audit/scan.log
python3 /private/tmp/pr106-p54-delete-audit/macro-scan.py > /private/tmp/pr106-p54-delete-audit/macro-scan.log
python3 /private/tmp/pr106-p54-delete-audit/other-scan.py > /private/tmp/pr106-p54-delete-audit/other-scan.log
git log --format='%h %s' --no-merges -G 't[.]expect[[:space:]]*\(|\b(CHECK|assert|REQUIRE)[[:space:]]*\(' 3afea759f..c26f124d1 -- tests
```

The scans use the balanced-parenthesis Python script below over `.cpp`, `.h`, `.hpp` and `.inc` files. For `t.expect`, the key is the last string literal in each call, so dynamic concatenated labels are only partially identified. For `CHECK`/`REQUIRE`/`assert`, the key is the entire argument expression with whitespace removed. A third scan keys calls named `fail`, `failure`, `check`, `expect` or `expectAtomicPreflightRefusal` by their last literal. This is lexical matching, not a C++ parser or coverage measurement: comments, macro definitions, generated labels, line continuations and strings can confound it; nonliteral or differently named custom checks, moved/changed operands, control-flow reachability and fixtures require independent review. Whitespace normalization also does not preserve semantics inside a string. The `git log -G` search finds 56 commits touching these syntactic forms; it is a candidate list, not 56 individually verified unchanged bodies. Reports and intermediate data are temporary.

* `t.expect` found 8,315 distinct old and 8,325 new literal keys: one absent key and two reduced multiplicities. The absent DICTIONARYWDFLT key was replaced in `40a6acb26` by the custom/generated graph check, including identity and exact per-version cardinality; see [dictionary-default validation](p5-dictionary-default-writer-baseline-validation.md). The two reduced keys are the LINE/CIRCLE rollback and alias checks whose shared helper still runs both profiles; see [LINE/CIRCLE mapping](p5-line-circle-encoder-dedup-traceability.md). ACIS's later duplicate was introduced and removed between the two endpoints and therefore requires its separate 11-assertion mapping and mutation note.
* The `CHECK`/`REQUIRE`/`assert` expression scan found 298 distinct old and new normalized keys, with no missing keys or reduced multiplicities. The third call-name scan found 16,155 old and 16,180 new literal keys: the same DICTIONARYWDFLT label plus two further absent diagnostics, and the same two LINE/CIRCLE multiplicity reductions. The removed invalid TABLE `Space(2)` fixture was an intentional G1 correction in `aeacf5c1b`: forming the invalid unfixed-enum value is not a safe test; raw-input validation controls replaced that strategy. The BLOCKVISIBILITYGRIP group-92 rejection assumption was corrected in `dbbe88540` to verify value 20 roundtrip and test unsupported orientation/refusal/retry instead; see [visibility calibration](p5-dwg-dynamic-projector-split-validation.md). These are behavior/test corrections, not duplicate-test deletions.
* A second lexical comparison found 21 retained `t.expect` label groups whose full normalized expressions differed. Examples include P1's PlotSettings method-to-free-helper change, five renamed resolver-helper calls, a strengthened binary framing check, the DICTIONARYWDFLT correction, two ACIS dynamic-label groups and four MATERIAL extraction/qualification groups. The moved typed-MATERIAL clause was additionally compared after whitespace and `expected.` qualification removal: all 5,852 normalized characters match. Labels alone do not establish equivalence for the other changed expressions.
* A broader literal inventory of strings at least 25 characters found 64 distinct missing strings among 29,652 baseline strings. The great majority are changed include paths; the diagnostic changes above and the P1.6 `DWG_FIELD_PAYLOAD_RECEIPT` semantic-adapter marker are separately accounted for. This is a triage aid, not an assertion inventory.
* The baseline-to-head file diff shows 31 deleted Python test/evidence files, all removed by P1.4/P1.5 (`ef3775e7c`, `44c02989e`), not P5.4 deduplication. P1 classified 61 CTest registrations for removal; that is a separate approved scope decision, not a claim that those evidence checks were retained.

At `c26f124d1`, a fresh isolated matching Ninja/Apple Clang Release configuration compared generated registration commands/properties against `metrics/p5-coverage-ctest-registrations.txt.gz`: **1,490 commands and property sets matched**. Independently the saved reconciled 1,551 pre-carve names minus all 61 names in `/Users/dli/.claude/plans/pr106/data/drop-tests.txt` equaled the 1,490 unique generated names; zero additional missing names, extras or duplicates. This covers registration identity in this configuration, not execution or independent approval of the earlier P1 classifications. Commands and outputs:

```sh
cmake -S . -B /private/tmp/pr106-p54-delete-audit/registration-build -G Ninja -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=/usr/bin/clang -DCMAKE_CXX_COMPILER=/usr/bin/clang++ '-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG -fprofile-instr-generate -fcoverage-mapping' -DLIBDXFRW_BUILD_TESTS=ON -DLIBDXFRW_DEDUP_TEST_ADAPTER=ON
python3 tools/compare_ctest_registrations.py --build /private/tmp/pr106-p54-delete-audit/registration-build --baseline metrics/p5-coverage-ctest-registrations.txt.gz
ctest --test-dir /private/tmp/pr106-p54-delete-audit/registration-build --show-only=json-v1 > /private/tmp/pr106-p54-delete-audit/ctest.json
```

The exact scanner used for the `t.expect` report follows; the two derivative scripts change `pat` as described above and, for the macro scan, key the normalized whole argument rather than the final literal:

```python
from pathlib import Path
from collections import defaultdict,Counter
import re,json
base=Path('/private/tmp/pr106-p54-delete-audit')
pat=re.compile(r'\bt\s*\.\s*expect\s*\(')
strings=re.compile(r'"(?:\\.|[^"\\])*"')
def calls(root):
 out=defaultdict(list)
 for p in root.rglob('*'):
  if not p.is_file() or p.suffix not in {'.cpp','.h','.inc','.hpp'}:continue
  s=p.read_text(errors='replace')
  for m in pat.finditer(s):
   i=m.end(); depth=1; state='code'; start=i
   while i<len(s) and depth:
    c=s[i]; n=s[i+1] if i+1<len(s) else ''
    if state=='code':
     if c=='"':state='string'
     elif c=="'":state='char'
     elif c=='/' and n=='/':state='line';i+=1
     elif c=='/' and n=='*':state='block';i+=1
     elif c=='(':depth+=1
     elif c==')':depth-=1
    elif state in ('string','char'):
     if c=='\\':i+=1
     elif (state=='string' and c=='"') or (state=='char' and c=="'"):state='code'
    elif state=='line' and c=='\n':state='code'
    elif state=='block' and c=='*' and n=='/':state='code';i+=1
    i+=1
   text=s[start:i-1]
   literals=strings.findall(text)
   if literals:
    label=literals[-1]
    out[label].append({'path':str(p.relative_to(root)),'line':s.count('\n',0,m.start())+1,'body':text})
 return out
old=calls(base/'baseline'/'tests'); new=calls(base/'head'/'tests')
removed={k:v for k,v in old.items() if k not in new}
decreased={k:{'old':v,'new':new[k]} for k,v in old.items() if k in new and len(v)>len(new[k])}
(base/'assertion-scan.json').write_text(json.dumps({'removed':removed,'decreased':decreased},indent=2))
print('old labels',len(old),'new labels',len(new),'removed labels',len(removed),'decreased labels',len(decreased))
for k,v in removed.items(): print('ABSENT', k,','.join(f"{x['path']}:{x['line']}" for x in v))

```
## Follow-up: 21 changed assertion-expression groups

The baseline-to-head scan above identified 21 retained diagnostic-label groups with changed assertion text between `3afea759f647ff3582e177edf9a92d122f1320eb` and `c26f124d1ed6c7094d7c697f1fc1c98c727ccae1`. The following audit covers those 21 groups, not every assertion or surrounding fixture. `verify21.py` uses the earlier balanced-call scanner and reports **19 matching expression groups under the explicit substitutions below and two deliberate changes**. Each label/occurrence is printed in `verify21.log`.

| Groups | Baseline → head mapping | Result and scope |
|---|---|---|
| Two ACIS transaction-refusal labels (four rooted-projection occurrences and three surface-node occurrences) | `graph_preservation_tests.cpp` → `graph_preservation_part_06.inc` | Matching expressions after `wireCoordinateNames` → `coordinateNames`; both arrays contain exactly `x`, `y`, `z`. This does not independently prove equivalent helper invocation or full surrounding control flow. |
| Eight AC1015 PlotSettings frame-match/refusal labels | `dwg_object_vectors_tests.cpp:24485–24514` → `dwg_object_vectors_part_12.inc:461–491` | Matching assertion operands after replacing old `object.matchesAc1015RawNoEed(raw)` with `dwgEvidenceTests::matchesAc1015RawNoEed(object, raw)`. The former production member body and retained test helper match after whitespace normalization, `settings.` qualification and substituting `PlotSettingsParser` for the access wrapper. The wrapper exposes the inherited `parseDwg`; this is not independent proof of the complete P1 move. |
| Five optional-reference resolver labels | `dxf_fixture_tests.cpp:32157–32226` → `dxf_fixture_part_15.inc:1711–1784` | Matching expressions after `resolverGroupValues` → `appValues`; original noncapturing lambda body and extracted helper match after whitespace normalization. |
| Four MATERIAL capture/output labels | `dxf_fixture_tests.cpp:55247–56637` → `dxf_fixture_material_input.inc`, `_fields.inc`, `_graph.inc` | Three expressions match after removing `expected.` qualification. The typed/raw MATERIAL expression matches fully after additionally inlining `materialTypedFieldsMatch`; the prior expected-vector setup matches the new constructor after translating declarations to assignments and the diffuse-vector constructor to `assign`. This compares source text and expected data, not runtime results or full scope/lifetime behavior. |
| WDFLT typed/raw placeholder label | `dxf_fixture_tests.cpp:17591` → `dxf_fixture_part_08.inc:1287` | Deliberate test correction in `40a6acb26`: old exact single-pair cardinality/front-record check becomes version-specific one/two pairs, selects custom handle `A00`, retains original payload/entry/default/cloning/placeholder-owner checks, and additionally checks parent. The adjacent adapter receipt assertion was also replaced by explicit custom and generated plot-style graph verification. See `p5-dictionary-default-writer-baseline-validation.md`; no literal-equivalence claim. |
| Binary LWPOLYLINE following-record label | `dxf_fixture_tests.cpp:28283` → `dxf_fixture_part_13.inc:2097` | Deliberate test-observer correction in `0e44ea0b9`: the original `scanned && nextRecordIsLine && reachedEof` conjunction remains, with `dictionaryByteEnd != 0u` added for the later dictionary-width corruption check. No full-parser equivalence claim. |

The two deliberate changes are recognized by label in `verify21.py` and reviewed against source and existing validation records; the script does not itself prove their correctness. Expressions are compared by removing whitespace, including whitespace that might occur in literals; the specific compared literals were unchanged in the inspected groups. The simple body extractor ends at a column-zero `}` and is valid for the inspected PlotSettings helpers, not a general C++ parser. No build or test was run for this read-only comparison, and normalization, unchanged assertion text and earlier mutation evidence do not establish final-head execution or every input profile.

Reproduce after preparing both `tests` archives and `scan.py` exactly as described in the preceding scope audit:

```sh
python3 /private/tmp/pr106-p54-delete-audit/verify21.py > /private/tmp/pr106-p54-delete-audit/verify21.log
```

Scratch source `verify21.py` SHA-256 `9d9510db7fc8518c16521a4a8f281b11763ffaae005f141fb4e89084bac68d0d`; `scan.py` `5e80fa55acc529a081be275dc4e0148487c8ed3ef01e1b414e096f02453ce5d0`; successful log `bd3024d141a29ae575f3a2357a946d442b65da687579ee5c856d144ef5811746`. The script below is reproduced for durability; `scan.py` is included in the preceding scope audit.

Save the following as `/private/tmp/pr106-p54-delete-audit/verify21.py` after restoring `scan.py` and the archives:

```python
from pathlib import Path
import re, subprocess
exec(Path('/private/tmp/pr106-p54-delete-audit/scan.py').read_text().split('old=calls')[0])
old = calls(base/'baseline'/'tests'); new = calls(base/'head'/'tests')
norm=lambda text:re.sub(r'\s+','',text)
count=0
def compare(label, transform=lambda s:s):
 global count
 key='"'+label+'"'
 before=sorted(norm(x['body']) for x in old[key])
 after=sorted(norm(transform(x['body'])) for x in new[key])
 assert before==after, label
 count+=1
 print('MATCH', label, 'occurrences',len(before))

graph=[' refuses rooted projection transactionally',' refuses at its surface node transactionally']
for label in graph:compare(label,lambda s:s.replace('wireCoordinateNames','coordinateNames'))
baseline_graph=(base/'baseline/tests/graph_preservation_tests.cpp').read_text()
head_graph=(base/'head/tests/split/graph_preservation_part_06.inc').read_text()
assert 'const std::array<const char*, 3> coordinateNames {{"x", "y", "z"}};' in baseline_graph
assert 'const std::array<const char*, 3> wireCoordinateNames {{"x", "y", "z"}};' in head_graph

plot=[k for k in old if k.startswith('"AC1015 ') and ('raw match rejects' in k or 'exact source frame matches its typed PlotSettings' in k or 'source mismatch refuses without mutating' in k)]
assert len(plot)==8
for key in plot:
 label=key[1:-1]
 compare(label,lambda s:re.sub(r'dwgEvidenceTests::matchesAc1015RawNoEed\((\w+),\s*(\w+)\)',r'\1.matchesAc1015RawNoEed(\2)',s))
repo='/Users/dli/dev/libdxfrw/.claude/worktrees/pr-106-dwg-dxf-plan-40805e'
legacy=subprocess.check_output(['git','show','3afea759f:src/drw_objects.cpp'],cwd=repo,text=True)
current=subprocess.check_output(['git','show','c26f124d1:tests/support/dwg_source_verifiers.cpp'],cwd=repo,text=True)
def function_body(s,anchor):
 p=s.index(anchor);p=s.index('{',p)+1;q=s.index('\n}',p);return s[p:q]
a=function_body(legacy,'bool DRW_PlotSettings::matchesAc1015RawNoEed(')
b=function_body(current,'bool matchesAc1015RawNoEed(').replace('settings.','').replace('PlotSettingsParser parsed','DRW_PlotSettings parsed')
assert norm(a)==norm(b)
assert 'using DRW_PlotSettings::parseDwg;' in current
print('MATCH PlotSettings member/free helper body after parameter/access-wrapper substitutions')

resolver=['direct optional references map once and omit zero targets','only known 102 reference groups resolve; outputs are terminal','table-record optional references resolve and omit absent targets','table-record known application groups resolve exactly once','without a resolver, ordinary handle remapping still covers known and opaque groups']
for label in resolver:compare(label,lambda s:s.replace('resolverGroupValues','appValues'))
a=(base/'baseline/tests/dxf_fixture_tests.cpp').read_text();b=(base/'head/tests/split/dxf_fixture_part_15.inc').read_text()
x=a.index('        const auto appValues = [](');x=a.index('{\n',x)+2;y=a.index('\n        };',x)
u=b.index('std::vector<std::string> resolverGroupValues(');u=b.index('{\n',u)+2;v=b.index('\n}',u)
assert norm(a[x:y])==norm(b[u:v])
print('MATCH original resolver lambda and extracted helper body')

material=['MATERIAL receipt binds bounded raw capture to one successful import generation','ASCII/binary MATERIAL projection preserves payload, rooted dictionary, and remapped group-347 target','ASCII MATERIAL colors, physical controls, and all map families project to Binary without loss']
for label in material:compare(label,lambda s:s.replace('expected.',''))
label='typed/raw MATERIAL pairing preserves diffuse-map fields separately from repeated normal-map tags, plus colors, matrices, order, and ASCII spellings'
h=(base/'head/tests/split/dxf_fixture_material_fields.inc').read_text();p=h.index('    return material.handle')+len('    return ');q=h.index(';\n}',p)
compare(label,lambda s:s.replace('materialTypedFieldsMatch(material, expected)',h[p:q],1).replace('expected.',''))
oldsetup=a[a.index('    std::vector<int> expectedCodes{',a.index('void testMaterialRawCapture(')):];oldsetup=oldsetup[:oldsetup.index('    for (const bool binary : {false, true})')]
newsetup=(base/'head/tests/split/dxf_fixture_part_27.inc').read_text();newsetup=newsetup[newsetup.index('    MaterialRawCaptureExpectations() {')+len('    MaterialRawCaptureExpectations() {'):];newsetup=newsetup[:newsetup.index('\n    }\n};')]
oldsetup=re.sub(r'(?:const\s+)?std::vector<[^>]+>\s+(expected\w+)\s*\{',r'\1 = {',oldsetup)
oldsetup=re.sub(r'\s*std::vector<[^>]+>\s+(expected\w+)\s*;', '',oldsetup)
oldsetup=re.sub(r'const\s+std::vector<double>\s+expectedDiffuseMapperValues\s*\((.*?)\);',r'expectedDiffuseMapperValues.assign(\1);',oldsetup,flags=re.S)
assert norm(oldsetup)==norm(newsetup)
print('MATCH original MATERIAL expected-vector setup and extracted constructor')
assert count==19,count
for label in ['typed WDFLT and raw placeholder preserve the remapped default edge and owner','Binary-DXF LWPOLYLINE widths preserve following LINE and exact EOF framing']:
 key='"'+label+'"';assert len(old[key])==len(new[key])==1
 print('DOCUMENTED CHANGE',label)
print('PASS: 19 expression groups match under specified substitutions; 2 have documented deliberate changes')

```
