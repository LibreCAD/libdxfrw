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
