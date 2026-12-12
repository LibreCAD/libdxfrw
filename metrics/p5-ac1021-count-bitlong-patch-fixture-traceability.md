# P5.4 AC1021 count BitLong patch fixture traceability

## Scope and preserved controls

A 25-normalized-line duplicate-window scan found byte-identical `patchBitLong` bodies in three AC1021 count-security drivers. The signed-value, bit-position and equal-encoded-width variant originally moved to `tests/support/dwg_ac1021_count_bitlong_patch_fixture.h` and subsequently moved to `tests/support/dwg_count_bitlong_patch_fixture.h` with only its namespace renamed; each driver aliases it. Replacing the alias with the original identical body and removing the new include reconstructs every prior driver byte-for-byte. Each fixture retains its own object construction, count scanner, positive control, independent patched-value and bit-boundary checks, refusal/reset checks and same-instance retry. Other AC1024 patch variants have different signatures or semantics and remain untouched.

| Registered selectors | Preserved generated AC1021 profiles |
|---|---|
| `lwpolyline_{vertex,bulge,width}_count_corpus` | LWPOLYLINE vertex, bulge and width counts: 1,000,000 positive and 1,000,001 patched. |
| `{insert,minsert}_owned_attribute_count_corpus` | INSERT and MINSERT owned attribute counts: 1,000,000 positive and 1,000,001 patched. |
| `polyline{,_3d,_mesh,_pface}_owned_object_count_corpus` | 2D, 3D and mesh POLYLINE use 1,000,000 positive and 1,000,001 patched; PFACE positive 131,070 and patched 1,000,001. |
| `polyline_mesh_dimension_truncation_corpus` | Separate M/N truncation and retry control retained in the same driver; it does not call the extracted patch helper. |

These locally generated controls are not independent producer DWG qualification.

## Fixture-only negative control

Three scratch-copied drivers were built with `-O0 -std=c++17` and warnings as errors against an isolated normal core library. The clean 2D POLYLINE, LWPOLYLINE vertex and INSERT selectors passed. Changing only the shared scratch patch helper to encode `value + 1` caused all three selectors to reject the patched value at the independent field/boundary check (exit 5), before the parser refusal phase. Restoring the helper byte-for-byte and rebuilding returned all three to passing with baseline-identical output. This proves the selected profiles observe a corrupted fixture count; it does not prove parser guard mutation sensitivity or every profile. No parser, reader or writer body was modified.

The scratch mutation diff SHA-256 is `a5eb5ca654168beab1d002b55b84e0db8b13dca040e966283ed094efb776b7e8`. The 2D POLYLINE, LWPOLYLINE vertex and INSERT mutant logs hash respectively to `b92ca90d22c57843a20670758de061b290344744679868482dbb49f1ae3fe0e9`, `519f30296db549bf8b2b9d073c21efd382bdec5d8c0443904c775451e2de4840`, and `6415a3234e5b8d06590e62739465d330453f15a8bfc12d467cd7aecff2f7a203`. Scratch artifacts may disappear.

The three registered targets rebuilt successfully and all ten affected CTests passed in Release and ASan (10/10 each).

## Follow-up: per-profile reset and retry assertion controls

Eighteen independent scratch-only controls cover all nine retained AC1021 count profiles: 2D, 3D, mesh and PFACE POLYLINE owned counts; LWPOLYLINE vertex, bulge and width counts; INSERT and MINSERT owned-attribute counts. Each copied driver retained its original generated frames, scanners and same-width/neighboring-bit checks, and was compiled at `-O0 -std=c++17` with warnings as errors against an isolated normal core. For each reset control, the over-limit parse was observed to return false with a bad input buffer; the scratch test then set the probe handle nonzero before the existing reset assertion. All nine rejected that stale handle with exit 8. For each retry control, the corrected same-instance parse was observed to return true with a good buffer; the scratch test then changed the handle before the retained retry assertion. All nine rejected the wrong handle with exit 9.

| Profile | Reset mutant log SHA-256 | Retry mutant log SHA-256 |
|---|---|---|
| 2D POLYLINE | `eac22f7487c45f2f7c3ed60f77079fd2f0d14832dcff6aa53c61490c4810f1f2` | `9ab6427219ae13cd8d71ffa7a16c8be19066a1fdda1a95f361fd4300560a59e9` |
| 3D POLYLINE | `02c3bcecd624c2b7fdcd71fb0400706fa5da05b3bac5258439756e11994aa844` | `7a41bde3391dd07aad66dafbd3cb83ebdad466ecd6249d60fab348c6e164247b` |
| POLYLINE mesh | `aca1c171d0de0fa9e7c302ec3d7613dcae27dad12855cd1953cae9d0fcf9b055` | `c55747c0c7de05be3a2765ab04a5f002976b050397fad9a6d18c6f053c3aeeed` |
| POLYLINE PFACE | `98d416f3e5bd58d40ac3239f483a9dfaa940b98cd9c9e9909b5711003f657f46` | `71c528833b34613f530a7ecaed2f15f31095b155a90324b7dc1fe03bf29d138b` |
| LWPOLYLINE vertex | `1d9663fbc9442bba06d9624f188308a8c395d82d389a257b52a8340e665e2d14` | `882926c9f184b9a6a82d0cb93285fc0e944c291a0e054c3473a43683d4dc5702` |
| LWPOLYLINE bulge | `509f6fcc4ac9b58959010a08065d1f8bc19c0a7b2c34e9b8325f88eacb948ffb` | `83cf293a651fd9b7c06bfbd9e07d26bd79d9ba5026a171b01fb0dd5f5861f508` |
| LWPOLYLINE width | `9a8a7758ae304ecbd8bca5be6a2e615b862ec6adb20947cca8ceafd4ea7d1f3c` | `755e683f69fc17957c0bfe33b26d97ce06ca272f0c10454d6a1110f0a18fb4b4` |
| INSERT | `304889695b4e2c8bc5d5325450647540cae9a6cc4e26eab45036d879a71b2f50` | `631fa5b48c4db7697dd1b36088ec76475243b939b0e9a2e6d428de78c7c01b9d` |
| MINSERT | `d606ab80e5d8e6584f1a784fbb1d8a4058ad327dd1d958081ea81ed4a5582686` | `5b6d86840a6d6fef3ab0934329bd898ec56b1d354fa7edf12ef87502f62c5362` |

Restoring the three scratch drivers byte-for-byte, rebuilding and rerunning passed all nine profiles with baseline-identical output. The combined mutation diff hashes to `ac483d5dc71ef0584993bd808e35bca677122ee2cc005cea0efdeefd7a364053`. These post-parse object-state faults establish sensitivity of representative retained assertions; they do **not** mutate or qualify production count guards, independently exercise every reset or retry field, or provide an external producer witness. The separate mesh-dimension truncation selector is not mutation-tested by these controls. No production parser, reader or writer changed. Scratch artifacts may disappear.

The three registered targets were rebuilt and all ten related CTests, including the unchanged mesh-dimension truncation selector, passed 10/10 in Release and 10/10 in ASan after these scratch controls.
