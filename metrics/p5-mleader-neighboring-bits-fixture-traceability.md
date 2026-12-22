# P5.4 MLEADER neighboring-bit fixture traceability

## Scope and preserved controls

A measured 20-normalized-line duplicate-window scan identified the identical changed-bit loop in all five AC1024 MLEADER count drivers. The loop now resides in `countFieldChangedBits` in `tests/support/dwg_ac1024_mleader_count_test_helpers.h`; its inputs explicitly retain the two compared byte vectors and the same bit interval. It counts the same bits in the same order, emits the same neighboring-field diagnostic and returns control for the existing exit 6. Replacing the call with the prior identical loop reconstructs each complete original driver byte-for-byte. Each profile's independent count scanner, one-changed-bit assertion, failure/reset check and same-instance retry remain local and unchanged.

| Retained CTest | Generated positive / patched count |
|---|---|
| `libdxfrw_security_ac1024_mleader_root_break_count_corpus` | root breaks 5,000 / 5,001 |
| `libdxfrw_security_ac1024_mleader_line_point_count_corpus` | line points 5,000 / 5,001 |
| `libdxfrw_security_ac1024_mleader_leader_line_count_corpus` | leader lines 5,000 / 5,001 |
| `libdxfrw_security_ac1024_mleader_root_count_corpus` | roots 5,000 / 5,001 |
| `libdxfrw_security_ac1024_mleader_column_size_count_corpus` | column sizes 5,000 / 5,001 |

These are local generated controls, not independent producer DWG qualification.

## Fixture-only negative control

The five scratch-copied drivers compiled at `-O0 -std=c++17` with warnings as errors against an isolated normal core; all clean controls passed. In each scratch driver, after its patched-count scanner and before the changed-bit loop, a single last-byte bit was flipped outside the count field. Each suite reached the retained neighboring-field diagnostic and exited 6. Restoring the source files byte-for-byte, rebuilding and rerunning returned all five to passing with baseline-identical output. This checks neighboring-bit detection, not the parser count guard; no parser, reader or writer body changed.

A representative root-break scratch mutation diff hashes to `a40035e7b74cdaec93031c4003a6d9b8b58d1ca2d21ccf1acc9e5363bbcdb071`. All five mutant logs have SHA-256 `d24fbaff4667d660c541ec6d5facfff643425f9a45b6fd302409238b2ad8518e`. Scratch artifacts may disappear.

All five registered targets rebuilt successfully, and their CTests passed 5/5 in Release and 5/5 in ASan.
