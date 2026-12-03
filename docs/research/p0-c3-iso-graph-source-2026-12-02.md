# AC1024 ISO source graph: bounded physical evidence (2026-12-02)

Status: **selected-source evidence complete** for the narrow source-evidence child. This is research and test-only evidence. It does not change production admission or establish a successful strict export. The child is `C3.1.remaining-after-mechanical-header.s03.staged.oda-remaining.remaining.remaining.ac1024-iso-plot-material-extension.graph-source`; its combined ISO output and other prerequisites remain open.

## Inputs and basis

* Source: local `/Users/dli/doc/dwg/title_block-iso.dwg`, AC1024, SHA-256 `b874d82c5ee04f8a4fa6e907408c4ed770ee8208740fe4e1eb0f96fb2f793bc2`; producer and broader representativeness are unknown. The verifier checks this hash. The test harness alone does not hash the input.
* Independent decoded source: LibreDWG 0.14 JSON `/private/tmp/codec-title-iso.json`, SHA-256 `450b086f16867b618eaf586ab897138a750d91dfe9dd2b982448bcfb8eed79f0`; it is a second decoder of the same drawing, not a second drawing or native-application validation.
* Trace `/private/tmp/iso-c635-graph2-trace.log`, SHA-256 `cfedd2642fc40062ff51fc4d1c717aae9b4296991d7ba04264a639ba5f8e9929`, from source revision `c635d5e540e109c3750942919cd432cb0edbaa46` with the adjacent diagnostic-only patch applied. This revision and `feb1744b9c2320804fa56eac5df29527ce8c5a09` have identical `src`, `dwg2dxf`, and `tests` trees. The integrated candidate at `80e3c931fb40820c44ad07d07b1cba3daffc7227` also has the same trees as `feb1744b9c2320804fa56eac5df29527ce8c5a09`. The patch prints CRC-checked decompressed record frames; it also includes the earlier 0x2103 EED diagnostic. The strict CLI conversion producing the trace exited 1 at the LAYER gate.
* The authoritative Open Design Specification for .dwg files v5.4.1, local PDF SHA-256 `1ed2e02722862188120da606e4b6a816fa4014c96de68da2f84a2ecda09461e7`, supplies the common object and handle encoding and relevant dictionary, LAYER, LAYER_CONTROL and XRECORD layouts (§§2.4, 20.1, 20.4.44–45, 20.4.53–54, 20.4.104). It does not publish a MATERIAL body layout; that walk uses the available reader/LibreDWG layout and peer decoded fields, not independent ODA MATERIAL wire specification.

## Observations

The standalone Python walker pins and walks 13 complete observed record frames. Offsets refer to logical decompressed object-section offsets, not direct file byte offsets. It checks common framing, types and self handles, detached names where modeled, selected role/code/length/target tokens, handle-stream tails, selected typed values and the peer graph. The frames are:

| Handle | Role | Offset | Bytes | Handle-stream bits |
| --- | --- | ---: | ---: | ---: |
| 0x10 | LAYER_CONTROL | 142 | 12 | 54 |
| 0x04 | LAYER `0` | 45041 | 30 | 102 |
| 0x05 | default ACDBPLACEHOLDER | 46240 | 8 | 24 |
| 0x06 | plot DICTIONARYWDFLT | 890 | 31 | 58 |
| 0x07 | named object dictionary | 422 | 406 | 204 |
| 0x56 | ACAD_MATERIAL dictionary | 46042 | 65 | 86 |
| 0x81, 0x82, 0x83 | MATERIAL records | 49717, 49619, 49815 | 93, 93, 91 | 38 each |
| 0x102, 0x103 | LAYER extension dictionary and XRECORD | 48943, 50341 | 69, 16 | 42, 36 |
| 0x107, 0x108 | LAYER_CONTROL extension and empty LAYERSTATES dictionary | 44987, 48925 | 49, 13 | 42, 36 |

The plot dictionary's owner token uses role 6 relative to 0x06 and resolves to the root 0x07; its default and named member resolve to 0x05, whose own role-6 owner resolves back to 0x06. The material dictionary has owner/reactor 0x07 and members ByBlock→0x82, ByLayer→0x81, Global→0x83; all three MATERIAL owner and reactor links resolve to 0x56. Layer 0 points to plot default 0x05, material 0x83, linetype 0x08 and extension 0x102; extension XRECORD 0x103 contains group 290 value 1. The LAYER_CONTROL extension resolves through 0x107 to empty layer-state dictionary 0x108. The NOD's twelve observed names and member targets are checked explicitly. These are selected facts from this source, not a generic graph qualification.

The Python walk compares the three physical MATERIAL bodies with LibreDWG decoded fields, including names, descriptions, colors, maps and matrices, opacity, refraction and other walked scalar fields. For LAYER, it independently walks common framing, the name, and selected handle-stream links; **it does not independently bit-walk all LAYER scalar body fields or compare them with LibreDWG**. The test-only comparator checks selected LAYER scalar attributes against the library's import-time typed baseline, which is not independent physical proof. Class identities are checked against same-import class coverage and the independent peer's class rows, not by an independent walk of class-record bytes. All observed handle tokens have lengths 0–2 bytes. The walker permits lengths up to four bytes, but these observations do not qualify general wide handles, full 64-bit aliases, or arbitrary drawings.

## Controls and limits

The separate source test imports the same drawing through two `dx_iface` instances, correlates each selected physical frame and typed state with its own import, and checks that the other adapter's data cannot be substituted. This is a foreign **adapter/session** control using the same drawing, not a foreign-drawing control. A same-adapter reimport into fresh data checks the old data is stale and the fresh import matches. The harness mutates raw captured fields and typed graph state including roles, targets, color, class identity, missing layer, duplicate dictionary and duplicate dictionary member, and requires rejection and an in-memory restored-state match. It also checks truncation and simulated stale generation. The external walker controls separately alter trace copies and a peer JSON copy; in semantic byte controls it updates the expected fixture digest before requiring the walker to reject. In particular the material-dictionary byte mutation changes target 0x82 to the already present 0x83. These are mutations of test memory, diagnostic text, or peer JSON, not repaired physical DWGs and not enabled production admission checks.

The harness tests ASCII and binary strict export twice apiece, requiring each refusal to leave a sentinel destination unchanged. All four are expected LAYER-stage refusals. The reimport and restored comparator acceptance are **not** a successful corrected strict export or physical DWG repair/reimport. There is no source-to-staged-output qualification here. The separately identified dangling XDATA 1005 target 0x54B, named-block LINE/EED source-to-output witness, and VIEWPORT ambient ACI discrepancy remain unresolved; whole-drawing fidelity and closure are not claimed.

## Reproduction

The test harness is supplied as a separate research diff, not an edit to the shared adapter test inventory. From a checkout containing this receipt, scripts and patches, the following commands copy the artifacts aside before creating a disposable source snapshot and applying the test-only harness patch. They use the already captured trace and LibreDWG JSON named above:

```sh
mkdir -p /private/tmp/iso-graph-repro/artifacts /private/tmp/iso-graph-repro/tree
cp docs/research/p0-c3-iso-graph-source-{harness,trace}-2026-12-02.diff /private/tmp/iso-graph-repro/artifacts/
cp tools/research/verify_iso_graph_source*.py /private/tmp/iso-graph-repro/artifacts/
git archive feb1744b9c2320804fa56eac5df29527ce8c5a09 | tar -x -C /private/tmp/iso-graph-repro/tree
cd /private/tmp/iso-graph-repro/tree
git apply --unidiff-zero --check /private/tmp/iso-graph-repro/artifacts/p0-c3-iso-graph-source-harness-2026-12-02.diff
git apply --unidiff-zero /private/tmp/iso-graph-repro/artifacts/p0-c3-iso-graph-source-harness-2026-12-02.diff
python3 -B /private/tmp/iso-graph-repro/artifacts/verify_iso_graph_source.py --source /Users/dli/doc/dwg/title_block-iso.dwg --trace /private/tmp/iso-c635-graph2-trace.log --peer-json /private/tmp/codec-title-iso.json
python3 -B /private/tmp/iso-graph-repro/artifacts/verify_iso_graph_source_mutations.py --source /Users/dli/doc/dwg/title_block-iso.dwg --trace /private/tmp/iso-c635-graph2-trace.log --peer-json /private/tmp/codec-title-iso.json
cmake -S . -B /private/tmp/iso-graph-repro/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DLIBDXFRW_BUILD_TESTS=ON -DLIBDXFRW_DEDUP_TEST_ADAPTER=ON
cmake --build /private/tmp/iso-graph-repro/build --target libdxfrw_dwg2dxf_adapter_tests -j 4
/private/tmp/iso-graph-repro/build/tests/libdxfrw_dwg2dxf_adapter_tests --ac1024-iso-graph-source-controls /Users/dli/doc/dwg/title_block-iso.dwg /private/tmp/iso-c635-graph2-trace.log /private/tmp/iso-graph-repro/output-sentinel.dxf
```

To regenerate the trace, make a separate clean checkout at `c635d5e540e109c3750942919cd432cb0edbaa46`, apply `p0-c3-iso-graph-source-trace-2026-12-02.diff`, configure a Release build with tests off, and run its `dwg2dxf -d -v2010` on the pinned source while capturing stdout and stderr. The strict refusal and nonzero exit are expected. Do not apply the diagnostic patch to the production checkout. The source JSON must be independently regenerated with LibreDWG for full reproduction; both external artifacts and the local DWG are required inputs and are not bundled here.

The disposable source snapshot reproduced the verifier, mutation controls, fresh build and harness with exit 0; the fresh harness log is `/private/tmp/iso-graph-repro/run.log`. The earlier final harness also exited 0; its log `/private/tmp/iso-graph-source-controls-final3.log` has SHA-256 `e33e888fc3102d3825bfbe9671b44af9aea63d57ae7a5d21791dca9272a13085`. Harness patch SHA-256 `ac3d784743088aebda5c9ab8a459d737100bdbacebc4475b9b2cdcc1f46c1d5f`. Verifier SHA-256 `caf45aad25f177a962192141ede4ed8d741ff7cb7d3b2ecab4a7a8dc5aa1b985`; mutation runner SHA-256 `9d0101f360c90ade946e317ae3a35504ff0ee05d8ca20908f4f10dfa8381aeb0`; trace patch SHA-256 `7b05cd09c336a7749661a1a51ea6c4ec33c7e1b620ea59c0e2678e2ad6aa8c69`. Run Python without optimization: the scripts explicitly reject optimized mode because their checks use assertions.
