# PR #106 G1 follow-up: `DRW::Space` compatibility

Status: compatibility decision reopened by the user on 2026-12-08. The P2
`enum Space : int` change remains in the branch pending that decision; this
note records the compatibility evidence and a recommendation, not an approval.

## Finding

P1's installed-header baseline is `afec0642b` and declares:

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

The only explicit construction of `static_cast<DRW::Space>(2)` found in
production/tests is in `tests/dwg_object_vectors_tests.cpp`, in the test
"AC1018 TABLE encoder rejects invalid entity space without writing". The
original unfixed enum has only the range 0–1; manufacturing 2 and then loading
it as `DRW::Space` is outside that range and is the sanitizer failure. This
test input therefore cannot by itself justify changing the public enum's
underlying type.

The DXF parser checks the raw integer against `ModelSpace..PaperSpace` before
casting (`src/entities/drw_entities_geometry.cpp`). The DWG path maps the
recognized paper-space marker to model space before assigning `DRW::Space`.
No parser path found here needs an out-of-range enum value to represent bad
input.

## Recommendation and gate

For G1, prefer the exact P1 declaration and treat invalid numeric input as an
integer until it has passed validation. Replace the writer test that fabricates
an invalid enum with a raw-input validation control at the parser/decoder
boundary. Do not claim that the public writer can safely accept an out-of-range
value of the unfixed enum.

If the project instead chooses to make every `int` representable so the public
writer can reject invalid values, record that as an intentional API/ABI
contract change. G1 must then be redefined around that contract and qualified
with old/new consumer tests on Linux GCC, Apple Clang, and Windows MSVC; the
current Apple size/offset and symbol probes alone are not sufficient.

G1 remains open until the user selects the compatibility contract. No code was
changed by this audit.

## References

- C++17 draft `[dcl.enum]`: <https://timsong-cpp.github.io/cppwp/n4659/dcl.enum>
- GCC `-fshort-enums` ABI warning:
  <https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html>
- Microsoft `/Zc:enumTypes` behavior and compatibility warning:
  <https://learn.microsoft.com/en-us/cpp/build/reference/zc-enumtypes>
