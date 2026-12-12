# PR #106 G1 follow-up: `DRW::Space` compatibility

Status: **resolved — Option A selected for this PR (2026-12-08)**. Preserve
the baseline unfixed public enum and validate raw input before conversion.
This closes the enum-contract policy selection; it does not claim
cross-compiler ABI equivalence or close the separate release ABI gate.

## Finding

The reconciled pre-carve 3.0 baseline (`5f21d5ec1`) and P1's installed-header
baseline (`afec0642b`) both declare:

```cpp
enum Space {
    ModelSpace = 0,
    PaperSpace = 1
};
```

P2 commit `faedeeac4` changes this to `enum Space : int`. That is a semantic
public declaration change, not only a token difference: C++ leaves the
underlying type of an unfixed unscoped enum implementation-defined, while a
fixed `int` declaration requires `int`.

An isolated compile probe including the actual P1 and P2 `drw_base.h` files
with Apple Clang 21.0.0 found:

| Header | `std::underlying_type_t<DRW::Space>` | `sizeof` |
|---|---:|---:|
| P1 `afec0642b` | `unsigned int` | 4 |
| P2 `faedeeac4` | `int` | 4 |

The previously recorded Apple Clang layout probes (enum and containing probe,
`DRW_Entity` size/alignment, field offsets) and symbol set are unchanged. That
rules out a measured layout or exported-symbol difference on this target, but
it does not make the declarations or underlying types identical.

The supported build matrix uses Linux GCC 13, Apple Clang, and Windows MSVC.
The repository does not enable `-fshort-enums` or `/Zc:enumTypes`. GCC warns
that `-fshort-enums` is not binary-compatible with default enum code; Microsoft
documents `/Zc:enumTypes` as off by default and potentially source- and
binary-breaking for enums whose size changes. Those options are not evidence
of a current supported-build mismatch, but they show why size and exact
underlying-type checks should be tied to the actual compiler configuration.

## Why the sanitizer evidence is insufficient to waive G1

The only explicit construction of `static_cast<DRW::Space>(2)` found was in
`tests/dwg_object_vectors_tests.cpp`, in the test "AC1018 TABLE encoder
rejects invalid entity space without writing". The original unfixed enum has
only the values 0–1. The project compiles this test as C++17, where an
out-of-range conversion to an unfixed enum is undefined behavior. Under the
C++14 N4140 wording the result would instead be unspecified. The sanitizer
reported an invalid enum load in the writer path. The writer fixture has been
removed and replaced by a raw parser input control.

The typed DXF entity parser checks the raw integer against
`ModelSpace..PaperSpace` before casting (`src/entities/drw_entities_geometry.cpp`).
The DWG path reads a two-bit `entmode`: 0 means an owner handle follows, 1
means paper space, and 2 means model space without an owner handle; the parser
maps 2 to the public model-space value before assignment. The ODA v5.4.1
common-entity table (§20.4.1, printed p. 110) identifies the field as `BB`,
and its R13-R14 entity-mode table (printed p. 106) says `11` is not used. A
follow-up audit found that the parser had no mapping for raw value 3 before
casting it to `DRW::Space`. It now rejects values above 2 before enum
conversion. Generated AC1015 and AC1024 entity-prefix controls pass normally
and under ASan/UBSan; these are in-memory parser controls, not independent
whole-file DWG witnesses.

The audit also found that the DXF proxy convenience path cast group 67 without
checking it. That path now validates the raw integer before conversion and
continues retaining the original group in its raw carrier. Hardening controls
cover rejection by typed parsing and raw preservation on proxy delivery.

## Options and recommendation

**Option A — preserve the baseline declaration.** Keep `enum Space` unfixed,
as in the pre-carve and P1 headers. Treat external group 67 values as integers
until range validation succeeds, then construct `DRW::Space`. The public
writer accepts valid enum values; it does not promise to accept a manufactured
out-of-range enum. The current branch already implements this option.

**Option B — make `int` representable.** Keep `enum Space : int` so callers can
form any `int` value and the writer can reject invalid values. This is an
intentional public type-contract change, even though Apple Clang measured the
same four-byte size and unchanged field offsets/symbols. Qualify old/new
consumer use under Linux GCC 13, Apple Clang, and Windows MSVC before treating
it as ABI-compatible; otherwise version it as a compatibility break.

**Selected policy — Option A (2026-12-08).** To unblock G1, preserve the
baseline unfixed declaration and validate raw inputs before enum conversion.
This keeps the public source declaration aligned with the reconciled 3.0 and
P1 baselines; malformed DXF/DWG values remain available as integers for
validation. The writer accepts valid `DRW::Space` values and does not promise
to accept manually manufactured out-of-range enum values. This selection
closes G1's enum-contract decision only; it does not claim cross-compiler ABI
equivalence or close the separate release ABI qualification.

Option B would intentionally widen the source-visible value/type contract;
it is not selected for this PR. The controls cover typed DXF rejection, proxy
raw preservation, and DWG rejection before conversion.

## Additional standards and compiler evidence

The C++ draft makes an unfixed enum's underlying type implementation-defined
and requires it to represent its enumerators. For an unfixed enum, the set of
enum values is based on the minimal-width integer range for those enumerators;
`static_cast` to an unfixed enum outside that range is undefined behavior in
C++17 and later. This repository sets `CMAKE_CXX_STANDARD` to 17, and the
`libdxfrw_dwg_object_vectors_tests` target is explicitly C++17, so the invalid
`DRW::Space` test cast was undefined in the sanitizer build. C++14's N4140
draft instead specifies an unspecified result for such a cast; do not
generalize the C++17 sanitizer finding to C++14 consumers. For a
fixed-underlying enum, the values are the values of the underlying type. Thus
`enum Space : int` deliberately expands the representable values and changes
the public type contract, even when size and member offsets happen to match on
one compiler. References: [C++17 enum declarations](https://timsong-cpp.github.io/cppwp/n4659/dcl.enum),
[C++17 enum static casts](https://timsong-cpp.github.io/cppwp/n4659/expr.static.cast), and
[C++14 N4140 enum static casts](https://timsong-cpp.github.io/cppwp/n4140/expr.post).

GCC documents that `-fshort-enums` changes the ABI; the repository does not
enable it. Microsoft documents `/Zc:enumTypes` as off by default and warns that
it can change size and binary compatibility for enums whose enumerators exceed
the compiler's previous `int` assumption. That example does not show a size
change for this `0`/`1` enum, so it is not direct evidence of an MSVC mismatch
for `DRW::Space`. Neither compiler note proves the default underlying type for
this enum on GCC 13 or MSVC. The current repository evidence has an exact Apple
Clang 21 probe only; GCC 13 and MSVC old/new consumer probes remain required if
option B is selected. References: [GCC code generation options](https://gcc.gnu.org/onlinedocs/gcc-13.4.0/gcc/Code-Gen-Options.html)
and [Microsoft `/Zc:enumTypes`](https://learn.microsoft.com/en-us/cpp/build/reference/zc-enumtypes?view=msvc-160).

A direct C++17 probe against the actual headers at baseline `afec0642b`, fixed-enum
commit `faedeeac4`, and current `HEAD` with Apple Clang 21 reports `unsigned int`
for the unfixed enum and `int` for `enum Space : int`; both variants have
`sizeof(DRW::Space) == 4`, `alignof(DRW::Space) == 4`, and a one-field sample
struct size/alignment of 4/4. The local `g++` command is an Apple Clang alias, so
these are not independent GCC and Clang results. This probe confirms a
source-visible underlying-type change while observing no size change in that
specific type/sample. It does not establish `DRW_Entity` layout or cross-compiler
ABI equivalence. GCC 13 and MSVC old/new consumer probes remain outstanding if
Option B is selected; hosted compilation alone does not introspect the type.

## References

- C++14 draft N4140 `[expr.post]`: <https://timsong-cpp.github.io/cppwp/n4140/expr.post>
- C++17 draft `[dcl.enum]`: <https://timsong-cpp.github.io/cppwp/n4659/dcl.enum>
- Current C++ draft `[expr.static.cast]`: <https://eel.is/c++draft/expr.static.cast>
- GCC `-fshort-enums` ABI warning:
  <https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html>
- Microsoft `/Zc:enumTypes` behavior and compatibility warning:
  <https://learn.microsoft.com/en-us/cpp/build/reference/zc-enumtypes>
