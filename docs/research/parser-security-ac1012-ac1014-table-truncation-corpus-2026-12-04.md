# AC1012/AC1014 TABLE truncation and retry corpus

## Scope

This receipt qualifies two generated AC1012 (R13) and AC1014 (R14) `DRW_Table::parseDwg` body boundaries from `tests/table_legacy_prefix_tests.cpp`. It makes no claim about full-file reads, page framing, or TABLE cell semantics.

## Generated controls

The test locally encodes the common TABLE prefix and handle tail with `dwgBufferW`, then parses it with a `LegacyTableProbe`. For both AC1012 and AC1014 it exercises:

- A complete body with ATTRIB/SEQEND handles; removing four bytes from the tail must refuse and clear `m_hasSemanticContent`, then the same parser accepts the corrected body and exposes the expected SEQEND handle.
- A complete prefix with a BLOCK_HEADER handle; removing the last byte must refuse and clear semantic content, then the same parser accepts the corrected body and matches the expected TABLE state.

All controls are generated in memory by the repository test. No outside or proprietary DWG fixture is used.

The existing CTest `libdxfrw_table_legacy_prefix` is registered with `security`, `generated`, `truncation`, and `retry` labels. The CMake change adds labels only; parser implementation is unchanged.

## Validation

- Build: `cmake --build build-asan-custom --target libdxfrw_table_legacy_prefix_tests -j2` — passed.
- Run: `ctest --test-dir build-asan-custom -R '^libdxfrw_table_legacy_prefix$' --output-on-failure` — 1/1 passed in 0.03 seconds.
- Runtime: AddressSanitizer, Debug, Apple clang 21.0.0 (`/usr/bin/c++`), CMake 4.5.1, `-fsanitize=address -fno-omit-frame-pointer`; no sanitizer findings.
- Registration: CTest timeout 30 seconds.

## Provenance and limits

The baseline is commit `cc136ac78ab65efd39ae9a3af1efe523738ae386`. At that baseline the test source blob is `b2015e7a1de7f3a15dd304a156c6edf6f434b189`, and the parser source blob is `f52a3e6c2b2bb74dd48b7b39107e9a4e4bc82264`. The test source is unchanged in the tested worktree. `src/drw_entities.cpp` has unrelated pending local edits (tested SHA-256 `38fc46efc6134334886cd56c48b4921c3f6eff717ee87d1147fdb17324396e45`); `DRW_Table::parseDwg` has no diff from the baseline. The only scoped code change is the CTest label update.

This direct parser test does not assert application callbacks, output-file preservation, or normalized DXF output. Other DWG and ASCII/Binary DXF truncation profiles remain open in `SEC.4.remaining-dxf-dwg-truncation-corpus`.
