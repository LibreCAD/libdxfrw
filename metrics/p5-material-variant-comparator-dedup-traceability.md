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

## Retained physical selector mutation at `d5a0e8d7`

The earlier helper-only negative did not show a retained physical test reaching the merged comparator. A separate scratch control archived test source at `d5a0e8d768310e4056e9ce5ed4c8ce8dfd16cd77` and compiled its entire adapter-test translation unit at `-O0` with the target's warning flags. It linked copied Release adapter, support, core and candidate-support artifacts from the completed `c26f124d1` build. A revision comparison found no changes between those heads in `src/`, `dwg2dxf/`, `tests/`, root CMake or library source list; this is not a fresh full production build at `d5a0e8d7`. The AC1024 witness `/Users/dli/doc/dwg/visualization_-_aerial.dwg` has SHA-256 `edf22e187337e37d2083b26d6d00ce30ed78d2fd31d6bf0e9869902325ad3ab1`.

In the archived scratch test fragment only, the complete comparator fault was:

```diff
-    if (left.code() != right.code() || left.type() != right.type())
+    if (left.code() == right.code() || left.type() != right.type()) {
+        std::cerr << "P5 MATERIAL comparator mutation reached\n";
         return false;
+    }
```

This intentionally makes equal group codes fail the shared test comparator; the diagnostic confirms the retained selector reached it. No production adapter, parser, reader or writer was changed. Clean, mutant and restored direct invocations of the existing `--ac1024-complete-material-root-writer` selector returned **0 → 1 → 0**. The mutant logged the comparator marker followed by the retained `complete MATERIAL root ASCII/Binary output or readback failed` result. Clean and restored runs report nine roots, nine extensions and 53 records with ASCII/binary output, readback, refusal and retry; their logs and independently rebuilt test objects are byte-identical. The mutant stops on its first affected readback, so it does not demonstrate a separate failure for each encoding, branch or compared field and is not a production writer mutation.

Reproduction (commands use the isolated source directory; apply the diff above only after the clean build):

```sh
mkdir -p /private/tmp/pr106-material-variant-d5a0e8/source /private/tmp/pr106-material-variant-d5a0e8/tmp
git archive d5a0e8d768310e4056e9ce5ed4c8ce8dfd16cd77 | tar -x -C /private/tmp/pr106-material-variant-d5a0e8/source
cp build/tests/CMakeFiles/libdxfrw_test_adapter.dir/__/dwg2dxf/dx_iface.cpp.o /private/tmp/pr106-material-variant-d5a0e8/adapter.o
cp build/tests/liblibdxfrw_test_support.a /private/tmp/pr106-material-variant-d5a0e8/support.a
cp build/libdxfrw.a /private/tmp/pr106-material-variant-d5a0e8/core.a
cp build/liblibdxfrw_dwg2dxf_candidate_support.a /private/tmp/pr106-material-variant-d5a0e8/candidates.a
cd /private/tmp/pr106-material-variant-d5a0e8/source
cp tests/split/dwg2dxf_adapter_tests_part_31.inc ../part31-original.inc
/usr/bin/c++ -O0 -std=c++17 -Wall -Wextra -pedantic -Werror -Idwg2dxf -Isrc -c tests/dwg2dxf_adapter_tests.cpp -o ../test-clean.o
/usr/bin/c++ -O0 ../test-clean.o ../adapter.o ../support.a ../core.a ../candidates.a ../core.a -o ../clean
TMPDIR=/private/tmp/pr106-material-variant-d5a0e8/tmp ../clean --ac1024-complete-material-root-writer '/Users/dli/doc/dwg/visualization_-_aerial.dwg'
# Apply the diff above to the scratch fragment only.
/usr/bin/c++ -O0 -std=c++17 -Wall -Wextra -pedantic -Werror -Idwg2dxf -Isrc -c tests/dwg2dxf_adapter_tests.cpp -o ../test-mutant.o
/usr/bin/c++ -O0 ../test-mutant.o ../adapter.o ../support.a ../core.a ../candidates.a ../core.a -o ../mutant
TMPDIR=/private/tmp/pr106-material-variant-d5a0e8/tmp ../mutant --ac1024-complete-material-root-writer '/Users/dli/doc/dwg/visualization_-_aerial.dwg'
cp ../part31-original.inc tests/split/dwg2dxf_adapter_tests_part_31.inc
cmp ../part31-original.inc tests/split/dwg2dxf_adapter_tests_part_31.inc
/usr/bin/c++ -O0 -std=c++17 -Wall -Wextra -pedantic -Werror -Idwg2dxf -Isrc -c tests/dwg2dxf_adapter_tests.cpp -o ../test-restored.o
/usr/bin/c++ -O0 ../test-restored.o ../adapter.o ../support.a ../core.a ../candidates.a ../core.a -o ../restored
TMPDIR=/private/tmp/pr106-material-variant-d5a0e8/tmp ../restored --ac1024-complete-material-root-writer '/Users/dli/doc/dwg/visualization_-_aerial.dwg'
```

All original logs, status files, build logs and `mutation.diff` are under `/private/tmp/pr106-material-variant-d5a0e8/` and may expire. SHA-256: mutation diff `21a9dffbd8f1bf4fd538b93157a7b890b98757d7512ee29e49e6b5712cc0bdf9`; mutant log `c9e97b311fe82f69d1293ebe2e7d3e25d40e1e6a034cc9ddccfc7b257c76a64a`; clean and restored logs each `cbea32a72d63cabe1fe3f778cc7bac92412fa33fd13d5267404820328761bbaa`; clean and restored test objects each `b5909bdcfdc201b9c75573060a2e93d401794f14f01578098717db4c60e67ec8`. The adapter object, support, core and candidate-support archives respectively hash to `9127e77e7ceb4200bcd19adf7e542d990a2536eacefebe7646b659aa7d03961c`, `0d16244f3e3efa5bebd59e059adaf3ba29a05b675e9c79155c0f386d01df4267`, `e444a85eb9ad7f5c589cd9de51573e328366e18ff5b1a786dd9cf4a968381104`, and `61e79149788bd4eae60bee6f979f106628d1d222858269ecf0ba5722895cf3d9`.
