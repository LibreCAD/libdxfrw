# LWPOLYLINE profiles

Three model-space polylines cover open and closed paths, linetype generation,
elevation, thickness, constant width, variable vertex widths, positive and
negative bulges, and a nondefault extrusion. Four ordered vertices are checked
per entity. The profile includes ACI, lineweight, linetype scale, visibility and
built-in linetypes. All entities belong to model space and layer 0.

The DXF oracle generates bounded and complete ASCII and binary drawings with
ezdxf, checks public callbacks, and independently reads both projected output
encodings. Complete drawings use explicit raw MATERIAL capture. The DWG oracle
checks generated files with LibreDWG and public callbacks, then repeats the
checks after same-version ODA resaves. The resaves derive from generated files.

The separate vertex-ID check verifies DWG preservation from AC1024 onward.
Earlier DWG versions refuse nonzero IDs before publishing output and permit a
subsequent write with IDs removed. The check also verifies the low-level
encoder leaves its buffer unchanged on refusal. DXF vertex-ID interoperability,
custom references, EED, reactors, extension dictionaries, truecolor and
arbitrary graphs remain outside this profile.

```sh
ctest -R 'libdxfrw_(independent_dxf_lwpolyline_profile|dwg_lwpolyline_(profile|vertex_ids)_oda)$' --output-on-failure
```

## External read comparison

The optional ACadSharp corpus test compares all 23 LWPOLYLINE records in each
of seven hash-pinned drawings (AC1014 through AC1032) with LibreDWG. It checks
ordered coordinates, widths, bulges, vertex IDs, flags, elevation, thickness,
extrusion, layer identity and membership in model space or named blocks.
Legacy block membership is reconstructed from the entity chain. Modern
membership uses the block's entity list. Explicit owners are checked against
that membership.

The samples are the same pinned corpus used by
`dwg_dimension_native_oracle.py`. Configure
`LIBDXFRW_ACADSHARP_DIMENSION_CORPUS` to enable the test with `dwgread` on
the path. Run `ctest -R libdxfrw_dwg_lwpolyline_native_corpus
--output-on-failure`. This comparison qualifies the observed records and
references only. It does not establish arbitrary graph or output support.

LibreDWG exits successfully on the AC1032 sample but also emits buffer and
unstable-class diagnostics. The comparison checks the selected LWPOLYLINE
records and their resolved references only. It does not qualify the remaining
objects in that drawing.
