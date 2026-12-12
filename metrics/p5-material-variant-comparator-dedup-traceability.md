# P5.4 MATERIAL / FBXASSET variant-comparator traceability

## Scope and retained controls

Commit `75feb0c34` replaces three duplicate `sameVariant` lambdas in `tests/p4_advmaterial_writer_controls.h` with `sameVariantValue` in `tests/split/dwg2dxf_adapter_tests_part_31.inc`. The three removed comparator bodies at parent lines 680, 1584 and 1992 match the shared function after whitespace/indentation normalization. Four other differently scoped `sameVariant` lambdas existed in the parent file and are outside this consolidation. The two changed files remain unchanged from the commit at audit head `683cc4c13`.

| Retained selector / function | Preserved comparator uses and profile |
|---|---|
| `--ac1024-selected-six-fbxasset-writer` / `physicalAc1024SelectedSixFbxAssetWriter` | Six selected source MATERIAL/extension/FBXASSET graphs; compares each retained MATERIAL extended-data value and XRECORD data entry and value after readback. |
| `--ac1024-complete-material-branch-writer` / `physicalAc1024CompleteMaterialBranchWriter` | One qualified MATERIAL branch and its child XRECORDs, including the 782-field source profile; compares MATERIAL extended data and each child record's entries and values after readback. |
| `--ac1024-complete-material-root-writer` / `physicalAc1024CompleteMaterialRootWriter` | Nine qualified MATERIAL roots and their extensions and 53 child profiles; compares the same three value locations after readback. |

Each driver retains its own physical source qualification, graph/handle checks, ASCII/binary output and refusal/retry paths. The shared comparator still requires matching group code and variant type, then compares integer, 64-bit integer, double, non-null string, non-null binary or non-null three-coordinate values; unsupported types return false. It does not compare metadata outside those visible values. These selected-source checks are not whole-DWG conversion qualification or independent producer proof.

A source comparison can be repeated with:

```python
import re, subprocess
rev = '75feb0c34'
get = lambda r, p: subprocess.check_output(['git', 'show', r + ':' + p], text=True)
old = get(rev + '^', 'tests/p4_advmaterial_writer_controls.h')
new = get(rev, 'tests/split/dwg2dxf_adapter_tests_part_31.inc')
lambdas = list(re.finditer(r'(?ms)^    const auto sameVariant = \[\].*?^    };', old))
shared = re.search(r'(?ms)^bool sameVariantValue\(.*?^\}', new).group()
expected = shared.split('{\n', 1)[1].rsplit('\n}', 1)[0]
selected = [m for m in lambdas if old[:m.start()].count('\n') + 1 in (680, 1584, 1992)]
assert len(selected) == 3
for m in selected:
    body = m.group().split('{\n', 1)[1].rsplit('\n    };', 1)[0]
    assert re.sub(r'\s+', '', body) == re.sub(r'\s+', '', expected)
```

## Validation and limits

The historical plan checkpoint records all three selectors passing normally and under ASan/UBSan on `/Users/dli/doc/dwg/visualization_-_aerial.dwg` (SHA-256 `edf22e187337e37d2083b26d6d00ce30ed78d2fd31d6bf0e9869902325ad3ab1`), and the adapter manifest preserving 706 unchanged bodies. Corresponding per-selector normal and sanitizer logs were not found among the inspected scratch artifacts, so those passes remain attributed to the checkpoint until rerun.

A later normal-build rerun used a copied worktree adapter-test binary (SHA-256 `448c2e7d5be4fe81c29f1bab4849578d9062226dde8ea404e4d4c693498fda6c`) and an isolated temporary directory with that same sample. All three selectors exited 0 and reported ASCII/binary output, readback, refusal and retry: six FBXASSET profiles, the 10-edge MATERIAL branch, and the 9-root/9-extension/53-record MATERIAL root. Their log hashes are `51f017bd6b728e01bda8043639c073650b8f4293c0f256dbda4142b1cea7e93b`, `f7e1c1e565488bd6941af19efb56bb4de01894aba0d7ac03b084551cb5900a92` and `cbea32a72d63cabe1fe3f778cc7bac92412fa33fd13d5267404820328761bbaa`, respectively. The binary was copied from a shared worktree build with concurrent changes, so this is not attributed to an exact commit and is not a final-head or sanitizer run.

A new isolated helper-level control compiled the exact `sameVariantValue` definition from `75feb0c34` at `-O0 -std=c++17` against an existing normal core library. Its matching integer, 64-bit integer, double, string, binary and coordinate fixture values all passed; mismatched code, mismatched type and invalid-type controls were rejected. Changing only the fixture's final coordinate from `(1,2,3)` to `(1,2,4)` made the comparison fail at that field; restoring the unmodified input returned the harness to passing with identical output. The production parser, reader and writer were not modified. This exercises the shared comparison directly, not the three full physical selectors or every variant field. The harness source, baseline and mutant logs have SHA-256 `a9c21733c0f0b9cde67e387b82d9f81ad830ddf98b8ed8f85c8bda27daa0f1f5`, `2e1a66a1f50ead6bd3226742bd0e9ac254965d6a5881ff6dcba4ed772531eddb` and `bf4ec9f683eebeb57b635760792d50b270a4abcca3ad6943d88ead89535b4d93`. Scratch artifacts may disappear.
