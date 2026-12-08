# PR #106 P3 G4 compactness feasibility audit

Date: 2026-12-07  
Branch state measured: `ab8fbc46c` (P3.4 audit; no source change)  
Decision: **The current 215k `src` logic ceiling is not reachable under the
remaining behavior-preserving P3 steps.**

## Current gap and measured work

Post-P2 `src` logic is 248,457 lines. After P3.1 family 1 and P3.2, the
current count is 248,159, a measured reduction of 298 lines. Families 2–6 of
the transaction-wrapper pass did not meet the 30% minimum and were skipped.
P3.4 found that `DRW_Entity::parseCode` and `dxfRW::writeEntity` already
provide the planned common paths, so it has no additional source reduction.
The five-type descriptor engine failed G3's mathematical lower bound and
P3.3b was dropped under the plan's rollback rule.

G4 requires at most 215,000 lines, leaving a 33,159-line gap.

## Optimistic upper bound for the remaining P3 steps

Current `metrics.py` reports 16,201 duplicated lines across the larger
`src/` + `dwg2dxf/` area. Removing every line reported as duplicated would
still leave 16,958 lines of the G4 gap. This is an intentionally generous
comparison: the target is `src/` only, while the duplicate count includes the
CLI as well.

P3.5's largest dispatch candidates are complete function bodies of 236 lines
(`dxfRW::processEntities`), 328 (`dxfRW::processObjects`), 1,776
(`dwgReader::readDwgEntityWithOutput`), and 1,981
(`dwgReader::readDwgObject`): 4,321 lines total. Those bodies include frame
validation, bounded parsing, version and class checks, object publication,
callback staging, and post-parse behavior; a registry can replace only the
route selection, not delete those implementations. P3.6's 52
`dwgRW::register*` methods contain 542 lines, including the special staged
routes. Even if every line of those dispatch functions and every registration
method disappeared, adding all 4,321 + 542 lines to the 16,201 exact duplicate
count yields only 21,064 lines. That overcounts overlapping candidates and
still leaves 12,095 lines of the G4 gap. P3.7 extraction and P3.8 file merging
do not reduce total source logic.

The remaining explicit writer-admission/RTTI candidates are another 622 lines:
162 in `dwgRW::encodeEntityForWrite`, 273 in
`dwgWriter15::encodeEntityWithSurface`, and 87 + 100 in the DXF `writeLine`
and `writeText` routes. Adding these entire bodies, even though their
representability checks and transaction behavior must stay, raises the
over-generous upper bound only to 21,686 lines and still leaves 11,473 lines
unaccounted for.

The P3.5 registry spans different contracts: DXF entity/object keywords and
aliases; DWG numeric types plus empirical custom-class metadata; factories and
parser callbacks; and writer admission. Object parsing validates the shared
prologue and class identity before typed publication. Writer admission rejects
inputs the current version cannot preserve based on exact runtime type and
version. These rules are not interchangeable route keys. A registry can
centralize metadata and route selection, but the validation and type-specific
handler bodies remain necessary. The registry remains useful for coverage and
future type additions, but it is not a 12k-line reduction lever.

The remaining plan therefore cannot reach 215k without deleting substantial
unique behavior outside its listed scope. If that target remains mandatory,
the refactor plan needs a new, explicit removal scope.

## Recommendation

Keep all supported behavior and continue only after G4 is reset to measured,
behavior-preserving targets. Candidate criteria are: no source-logic growth
from the 248,159-line state; retain the requested zero-large-function and
2,500-line file caps; require goldens, symbol guard, hardening, object vectors,
and the full fast lane. Record actual line savings as a metric instead of a
hard gate. If the 215k limit is mandatory, the plan needs an explicit feature
removal scope and a named behavior owner; it cannot be reached by the current
refactors.

## Reproduction

The four dispatch body counts use the `tools/metrics.py` function scanner. The
duplicate count comes from:

```sh
python3 tools/metrics.py --compare metrics/baseline.json \
  --base d68fb1ed9 --build-dir /Users/dli/dev/build-libdxfrw-fast
```

The duplicate total is `duplication_src_dwg2dxf.duplicated`; the dispatch and
registration bodies can be listed by scanning `metrics.functions()` in the
four named implementation files.
