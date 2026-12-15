# P5.4 AC1024 count BitLong patch fixture traceability

## Scope and preserved controls

A measured 25-normalized-line duplicate-window scan found the same signed-value, equal-width `patchBitLong` body in the AC1024 IMAGE, LWPOLYLINE vertex ID and MESH vertex tests and the five-suite MLEADER count helper. These four bodies are byte-identical after removing the MLEADER helper's `inline` keyword. They also match the previously extracted AC1021 body apart from one blank line. The AC1021 helper has therefore moved from `tests/support/dwg_ac1021_count_bitlong_patch_fixture.h` to the version-neutral `tests/support/dwg_count_bitlong_patch_fixture.h`, with only its namespace changed. Reversing each include and alias replacement exactly reconstructs the four prior AC1024 sources. The three AC1021 users retain their previous body, with only the include path and namespace updated. LEADER/SPLINE and MESH-grid patch variants remain separate and unchanged.

| Retained AC1024 selectors | Generated count positive / patched |
|---|---|
| `image_clip_count_corpus` | IMAGE clip vertices 100,000 / 100,001. |
| `lwpolyline_vertex_id_count_corpus` | LWPOLYLINE vertex IDs 1,000,000 / 1,000,001. |
| `mesh_vertex_count_corpus` | MESH vertices 100,000 / 100,001. |
| `mleader_root_break_count_corpus` | MLEADER root breaks 5,000 / 5,001. |
| `mleader_line_point_count_corpus` | MLEADER line points 5,000 / 5,001. |
| `mleader_leader_line_count_corpus` | MLEADER leader lines 5,000 / 5,001. |
| `mleader_root_count_corpus` | MLEADER roots 5,000 / 5,001. |
| `mleader_column_size_count_corpus` | MLEADER column sizes 5,000 / 5,001. |

The construction, count scanners, independent patched-value/field checks, refusal/reset assertions and same-instance retry remain per driver. The prior AC1021 profiles and validation are mapped in `p5-ac1021-count-bitlong-patch-fixture-traceability.md`. These generated fixtures do not independently qualify a producer's DWG wire format.

## Fixture-only negative control

Scratch copies of all eight AC1024 drivers were compiled with `-O0 -std=c++17` and warnings as errors against an isolated normal core. All eight clean drivers passed. A scratch-only mutation changed the shared patch helper to encode `value + 1`; every selector rejected the changed value in its independent patched-field check (exit 5), before the parser refusal phase. Restoring the helper byte-for-byte, rebuilding and rerunning returned all eight to passing with baseline-identical output. This proves fixture-count corruption is detected in those profiles, not that parser count guards were mutation-tested. No parser, reader or writer body changed.

The scratch mutation diff SHA-256 is `10767ffa037d5a04ba4b85f675292b453d6b9f382181850df0ae7c2d13635061`. In table order the mutant logs hash to `e0cb93efa434d4b614383bd43abf24a7e0a8544a6b37a0efae87dac678dcb180`, `7348fe2163e3f19d19fe74dee760aa304845c900f644126f266ec527e5b70385`, `739719841566f722f48b0765ea4d8e4867b9817012661a04d69ca2e5d792c0b0`, `91d9ab699d59d659b83318b733367ca6c789f5347d3d8986fa1a63b81f1fcdf1`, `720e6935e19415060bc3610121e9b3a909141f5f828bed4ce135995658c2c35d`, `8d68faca5b4fb7457dcb63e7540fc3c902806bdec38a8be734ea4e35c53795f9`, `155659ec2db82d228af16b3e799b1d884f339c016a0c393c959c306eb4add9e2`, and `e2a409d7984a4084c0f857d04428860074273095d2cc59477f0df6229214e3f1`. Scratch artifacts may disappear.

All eleven affected test targets rebuilt successfully. The combined ten AC1021 and eight AC1024 registered selectors passed 18/18 in Release and 18/18 in ASan.
