# PR #106 P3 descriptor spike: G3 no-go

Date: 2026-12-07  
Branch: `claude/pr-106-compact`  
Decision: **NO-GO** for the proposed field-descriptor engine.

## Measurement

Counts use the repository's `tools/metrics.py` function-body scanner. The
five-type scope includes each type's DXF group-code parser, DXF writer, DWG
decoder, and DWG encoder. `DRW_DimLinear` inherits the shared
`DRW_Dimension::parseCode` and `parseDwg` implementations, so those bodies are
counted once for that planned type.

| Type | DXF parse | DXF write | DWG decode | DWG encode | Total |
|---|---:|---:|---:|---:|---:|
| LINE | 17 | 87 | 76 | 43 | 223 |
| CIRCLE | 11 | 51 | 47 | 31 | 140 |
| LWPOLYLINE | 153 | 62 | 239 | 144 | 598 |
| TEXT | 41 | 100 | 171 | 101 | 413 |
| DIMENSION_LINEAR | 171 | 249 | 174 | 22 | 616 |
| **Total** | **393** | **549** | **707** | **341** | **1,990** |

At the G3 threshold of 70% fewer lines, the five types may retain at most 597
lines. That is already less than LWPOLYLINE's 598 lines, before charging any
lines to the descriptor engine. This is an optimistic upper bound: it assumes
all other type implementations could disappear completely.

## Why the remainder cannot be table-driven under the proposed schema

The proposed table describes member, DXF group codes, DWG wire type, version
range, and flags. LWPOLYLINE's implementation encodes ordered and repeated
records: DXF coordinates may be grouped or interleaved; optional width, bulge,
and identifier fields bind to the most recent vertex; duplicate and out-of-
order fields are rejected; DWG decode and encode traverse a bounded dynamic
vertex list and version-specific flags. Those behaviors require custom
control flow. A custom hook retaining that logic preserves correctness but
does not remove its lines from the five-type measure. Moving the same loop into
a hook would only relocate those lines.

TEXT similarly has separate string streams and version-dependent data flags,
and DIMENSION dispatches versioned subtype fields. Their irregular paths would
also remain custom under the proposed schema. The simple LINE and CIRCLE fields
are insufficient to offset LWPOLYLINE alone exceeding the total line budget.

## Consequence

Close G3 as **NO-GO**. Do not add `src/spec/` or claim the projected −8k
reduction. Keep P3.1 transaction scaffolding and use hand-written per-type
code for P4. Reopen the descriptor proposal only with a different measured
scope and a representative implementation that clears the line threshold
including engine amortization.

This decision does not satisfy G4. The measured `src` reduction through P3.2
is 298 lines, leaving 33,159 lines to the current 215k ceiling. The remaining
P3 items need separate dry-runs before that ceiling can be considered feasible.

## Reproduction

From the PR worktree:

```sh
python3 - <<'PY'
import sys
from pathlib import Path
sys.path.insert(0, 'tools')
import metrics
wanted = ('DRW_Line::', 'DRW_Circle::', 'DRW_LWPolyline::',
          'DRW_Text::', 'DRW_DimLinear::', 'DRW_Dimension::')
for path in sorted(Path('src').rglob('*.cpp')):
    for start, length, header in metrics.functions(
            path.read_text(errors='replace')):
        if any(name in header for name in wanted) and any(
                op in header for op in ('parseCode(', 'parseDwg(', 'encodeDwg(')):
            print(length, path, start, header)
PY
```

DXF writer bodies are `dxfRW::writeLine`, `writeCircle`, `writeLWPolyline`,
`writeText`, and the shared `writeDimension`, found by the same scanner.
