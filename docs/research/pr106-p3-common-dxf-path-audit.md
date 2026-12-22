# PR #106 P3 common DXF path audit

Date: 2026-12-07  
Decision: **No new common parse/write path is needed.** The shared paths in the
plan already exist in the current branch.

## Existing shared paths

- `DRW_Entity::parseCode` in `src/entities/drw_entities_geometry.cpp` is the
  common DXF entity-field parser. Derived parsers route unhandled group codes
  to that method (43 direct call sites in `src/entities`). It handles common
  identity, layer, linetype, color, visibility, material, XDATA, and retained
  strings.
- `dxfRW::writeEntity` in `src/dxf/libdxfrw_preflight.cpp` is the common entity
  output path (54 call sites in `src/dxf`). It validates and emits shared
  entity state, handle/reference changes, and attached data before each
  entity-specific writer emits its geometry.

Creating second helpers named `parseCommonCode` or `writeCommonEntity` would
duplicate these existing paths. The entity writers retain geometry and
version-specific representability checks, so routing their bodies through a
new generic layer would add indirection without removing common code.

## Remaining type dispatch

`dxfRW::writeLine` is 87 lines and contains exact RTTI routing for the legacy
`DRW_Line` inheritance family (`DRW_3DLine`, rays, xlines, ellipses, traces,
solids, 3DFACE, text-derived types, wipeout, and IMAGE refusal). Those types
reuse base classes and sometimes overlap entity tags. Preserve these checks;
evaluate moving this route into the planned registry in P3.5, with the DXF
route tests and writer goldens guarding behavior.

The remaining LINE/RAY/XLINE/TRACE/SOLID writers have different record
geometry, field order, version omissions, and conversion rules. Their shared
prefix/suffix is already `preflightEntity`, `EntityRecordScope`, `writeEntity`,
and `writeExtData`; no further common body is justified by inspection.

## Reproduction and measurement

From the PR worktree, `tools/metrics.py` reports 247 function-body lines for
`DRW_Entity::parseCode` and 282 for `dxfRW::writeEntity`; the above route and
writer bodies measure 87/36/30/43/33 lines for `writeLine`/`writeRay`/
`writeXline`/`writeTrace`/`writeSolid`. The current 54/43 call-site counts can
be reproduced with:

```sh
rg -n "writeEntity\\(" src/dxf --glob '*.cpp' | wc -l
rg -n "DRW_Entity::parseCode\\(" src/entities --glob '*.cpp' | wc -l
```

No source change was made for P3.4; the remaining RTTI route is assigned to
P3.5 rather than changed in isolation.
