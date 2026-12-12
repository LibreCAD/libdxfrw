# P5.4 MLEADER count-security helper traceability

## Scope and retained controls

Commit `fbd8be82a` shares `Frame`, `FrameWriter::copyFrame`, `makeFrame` and `patchBitLong` across the five AC1024 MLEADER count-security drivers. A source comparison of all five parent copies against `tests/support/dwg_ac1024_mleader_count_test_helpers.h` shows the structures and bodies match byte-for-byte; the two free functions gained `inline` linkage. Commit `3b152fbfd` additionally shares the identical `Probe::parse` body across all five and the identical root/line prefix scanner across the line-point and leader-line drivers. Their field-specific scanners and assertions remain in their own suites. The helper and five drivers were unchanged between `3b152fbfd` and audit head `683cc4c13`.

| Retained registered CTest suffix | Count field and retained checks |
|---|---|
| `mleader_root_break_count_corpus` | Root break pairs; reads 5,000 generated pairs and checks the positive parse. |
| `mleader_line_point_count_corpus` | Leader-line points; checks 5,000 points and the final point. |
| `mleader_leader_line_count_corpus` | Leader lines; checks 5,000 lines and retained line-index/color fields. |
| `mleader_root_count_corpus` | MLEADER roots; checks 5,000 roots and the final root value. |
| `mleader_column_size_count_corpus` | Text column sizes; checks 5,000 sizes and the retained text/string-stream prefix. |

Each full name begins `libdxfrw_security_ac1024_`. Each driver independently locates its count, checks the complete 5,000-element body, changes only its own encoded count to 5,001, re-reads that exact count, checks unchanged bits outside the count field, verifies refusal and reset, and retries a corrected object. `ProbeBase::parse` performs the same codec setup and checks parse success plus buffer state as its five predecessors. The two shared prefix users retain their subsequent distinct count locators. These locally generated writer/parser controls do not establish independent producer interoperability.

The shared parse bodies and two prefix slices can be compared across revisions:

```python
import re, subprocess
rev = '3b152fbfd'
get = lambda r, p: subprocess.check_output(['git', 'show', r + ':' + p], text=True)
paths = ['tests/dwg_ac1024_mleader_' + n + '_count_security_tests.cpp'
         for n in ('root_break', 'line_point', 'leader_line', 'root', 'column_size')]
shared = get(rev, 'tests/support/dwg_ac1024_mleader_count_test_helpers.h')
pattern = r'(?ms)^    bool parse\(.*?^    \}'
expected = re.search(pattern, shared).group()
assert all(re.search(pattern, get(rev + '^', p)).group() == expected for p in paths)
start = '        body = dwgBuffer(frame.body.data(), frame.body.size());'
end = '        (void)body.getBitDouble(); // landing distance\n'
def prefix(s):
    i = s.index(start)
    return s[i:s.index(end, i) + len(end)]
assert all(prefix(get(rev + '^', paths[i])) == prefix(shared) for i in (1, 2))
```

## Mutation evidence and limits

The plan checkpoints record normal and ASan/UBSan 5/5 passes for both consolidation commits and a fixture count mutation detected by all five. Surviving historical mutant logs for `fbd8be82a` (SHA-256 `fc1d280877695ee2e78fb575ac11c84818841180b3deb341a360e150cbb1e470`) and `3b152fbfd` (SHA-256 `34a4bd25015bd0883e9102a806c19aaee2e1f9e4df882a9aa12c8ad42bb5962a`) independently show 0/5 passing with the per-field mutated-count scanner diagnostics. The exact historical patches and corresponding restored/ASan CTest output were not found in the inspected artifacts; those details remain attributed to the checkpoints.

A new fixture-only control used the five test sources and shared helper at `3b152fbfd`, compiled at `-O0 -std=c++17` against the existing isolated normal core library under `/private/tmp/pr106-mline-fixture-dedup/build`. All five clean controls passed with 5,000/5,001 counts. In a scratch copy, changing the shared patch encoder from `value` to `value - 1` caused every test to exit 5 with its own mutated-count mismatch; this happens **before** the over-limit parser refusal and reset assertions. Restoring the helper byte-for-byte, rebuilding and rerunning returned all five to passing with logs identical to baseline. No production parser, reader or writer was changed. This demonstrates each retained scanner catches the incorrect generated count; it does not independently mutation-test the parser's count guard.

Scratch artifacts may disappear. The new mutation diff has SHA-256 `1a4d3cc785c43d7ba77f0b3c726d8ba9a7ec37976fe98ed0002bccb9a76c291f`; mutant logs for root break, line point, leader line, root and column size respectively hash to `91d9ab699d59d659b83318b733367ca6c789f5347d3d8986fa1a63b81f1fcdf1`, `720e6935e19415060bc3610121e9b3a909141f5f828bed4ce135995658c2c35d`, `8d68faca5b4fb7457dcb63e7540fc3c902806bdec38a8be734ea4e35c53795f9`, `155659ec2db82d228af16b3e799b1d884f339c016a0c393c959c306eb4add9e2`, and `e2a409d7984a4084c0f857d04428860074273095d2cc59477f0df6229214e3f1`.
