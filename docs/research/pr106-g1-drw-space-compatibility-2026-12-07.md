# PR #106 G1 follow-up: `DRW::Space` compatibility

Status: resolved on 2026-12-07 by restoring the exact P1 `enum Space`
declaration. The invalid-enum writer fixture was replaced with raw-input
validation coverage.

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

The only explicit construction of `static_cast<DRW::Space>(2)` found was in
`tests/dwg_object_vectors_tests.cpp`, in the test "AC1018 TABLE encoder
rejects invalid entity space without writing". The original unfixed enum has
only the range 0–1; manufacturing 2 and then loading it as `DRW::Space` is
outside that range and caused the sanitizer failure. The writer fixture has
been removed and replaced by a raw parser input control.

The typed DXF entity parser checks the raw integer against
`ModelSpace..PaperSpace` before casting (`src/entities/drw_entities_geometry.cpp`).
The DWG path maps the recognized paper-space marker to model space before
assigning `DRW::Space`. The audit also found that the DXF proxy convenience
path cast group 67 without checking it. That path now validates the raw
integer before conversion and continues retaining the original group in its
raw carrier. Hardening controls cover rejection by typed parsing and raw
preservation on proxy delivery.

## Recommendation and gate

For G1, restore the exact P1 declaration and treat invalid numeric input as an
integer until it has passed validation. The writer test that fabricated an
invalid enum was replaced with raw-input validation controls at the typed and
proxy parser boundaries. The public writer is not claimed to accept an
out-of-range value of the unfixed enum.

If the project instead chooses to make every `int` representable so the public
writer can reject invalid values, record that as an intentional API/ABI
contract change. G1 must then be redefined around that contract and qualified
with old/new consumer tests on Linux GCC, Apple Clang, and Windows MSVC; the
current Apple size/offset and symbol probes alone are not sufficient.

The compatibility gate is resolved using the recommendation above. Apple
Clang's probe found the restored declaration retains P1's `unsigned int`
underlying type and four-byte size. The focused Release build and the
hardening and DWG object-vector executables pass with the restored declaration.

## References

- C++17 draft `[dcl.enum]`: <https://timsong-cpp.github.io/cppwp/n4659/dcl.enum>
- GCC `-fshort-enums` ABI warning:
  <https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html>
- Microsoft `/Zc:enumTypes` behavior and compatibility warning:
  <https://learn.microsoft.com/en-us/cpp/build/reference/zc-enumtypes>
