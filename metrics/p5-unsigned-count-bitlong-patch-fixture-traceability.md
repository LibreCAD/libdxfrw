# P5.4 unsigned count BitLong patch fixture traceability

## Scope and preserved controls

A measured 25-normalized-line duplicate-window scan identified byte-identical `patchBitLong` functions in the AC1024 LEADER point-count and SPLINE control-point-count tests. Their unsigned `uint32_t` input, explicit conversion to `int32_t`, equal encoded-width check, bit order, bounds checks and return behavior now reside in `tests/support/dwg_unsigned_count_bitlong_patch_fixture.h`. Replacing each alias with the identical prior body and removing the include reconstructs both complete prior test files byte-for-byte. The signed-count and MESH-grid patch variants remain separate and unchanged.

| Retained CTest | Generated profile and controls |
|---|---|
| `libdxfrw_security_ac1024_leader_point_count_corpus` | 5,000 positive and 5,001 patched points; independent point/count/field checks, refusal/reset and same-instance retry. |
| `libdxfrw_security_ac1024_spline_control_point_count_corpus` | 1,000,000 knots, 999,998 valid control points and 1,000,001 patched control count; independent body/count check, refusal/reset and same-instance retry. |

The locally generated fixtures are not independent producer DWG qualification.

## Fixture-only negative control

Both scratch-copied drivers were built at `-O0 -std=c++17` with warnings as errors against an isolated normal core. Clean fixtures passed. A scratch-only change to encode `value + 1u` caused LEADER to reject the patched count and SPLINE to exit 1. A separate scratch diagnostic added a message at the SPLINE patch/scan failure branch and confirmed that this branch was reached; it did not alter production or repository test files. Restoring the original scratch fixture, rebuilding and rerunning yielded two passing controls with baseline-identical output. This demonstrates detection of corrupted fixture counts before parser refusal, not parser guard mutation sensitivity.

The scratch mutation diff SHA-256 is `9d8043a47ae8fb0b0087b319b00a8c8a9b983305c8da2842caba874d0e1b13c7`; the LEADER mutant log hashes to `e3c792ed216c993f68b5dcc537ff10c30d8c3eecc73cbe3d4fff753875ddb483` and the SPLINE diagnostic mutant log to `b3a7b48748e63aeb1a5f43bf81b6b2ba50550616ef47053ce365ed4e00cbe8da`. Scratch artifacts may disappear.

Both registered targets rebuilt successfully; their CTests passed 2/2 in Release and 2/2 in ASan.
