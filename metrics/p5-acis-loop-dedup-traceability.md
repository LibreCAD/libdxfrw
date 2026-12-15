# P5.4 ACIS loop-projection deduplication traceability

## Scope and revisions

Commit `795afcff52bd5df017636825f5e5a1be20cf596b` removed a second execution of the ACIS loop-projection controls from `testAcisRootedBodyProjection`. The comparison baseline is its parent `18690e866eb4e0aff52bab8a46bfea279d5999d5`. At that baseline, the retained `testAcisRootedBodyProjectionLoopCases` had already been called immediately before the deleted duplicate. The mapping below was rechecked against `70f23b89a6440460d48af73d8db31306add99074`; later changes require revalidation.

The default graph-preservation test and the `--security-acis-face-loop-cycle` selector invoke `testAcisRootedBodyProjection` in `tests/split/graph_preservation_part_10.inc`; that function invokes the retained helper at `tests/split/graph_preservation_part_07.inc:440`. The removed code was not a separate CTest registration.

## Assertion and profile mapping

The first column is the line of the deleted `t.expect` in `tests/split/graph_preservation_part_07.inc` at `18690e866`; the second is the retained `t.expect` line in `tests/split/graph_preservation_part_04.inc` at both `18690e866` and `70f23b89a`. Each row is one assertion, even where it verifies several properties.

| Deleted line | Retained line | Profile and retained checks |
|---:|---:|---|
| 478 | 650 | SAB 21800 connected closed endpoint chain, including zero discontinuities. |
| 514 | 686 | ACIS 21500 closed loop, coedge, edge and endpoint identities. |
| 538 | 710 | ACIS 21500 both coedges reversed, including oriented endpoint pairs. |
| 576 | 748 | ACIS 21500 mixed coedge senses, oriented endpoints and SAT F/I words. |
| 593 | 765 | ACIS 21500 wrong next-coedge target refuses ring and endpoint closure. |
| 709 | 817 | SAB 21800 coedge source order versus next-link order and complete use index. |
| 743 | 851 | SAB 21800 partner-ring and edge-use index plus face-loop observations. |
| 795 | 903 | SAB 21800 cyclic face-loop chain remains a projected subset with known gaps. |
| 833 | 941 | SAB 21800 wrong-type loop-next stream builds a model. |
| 835 | 943 | The wrong-type loop-next target is refused with empty output and exact failed pointer slot. |
| 871 | 979 | The truncated resolved loop pointer is refused with empty output and exact missing slot. |

For each row, the deleted assertion, the pre-existing helper assertion at the parent revision, and the retained assertion at `70f23b89a` were matched by their exact diagnostic string. Their complete `t.expect(...)` expressions matched after tokenizing quoted string/character literals intact and removing whitespace outside literals. This is an assertion comparison, not a claim that the entire fixture setup is byte-identical.

The removed local `parseAndProject21800` and projected-record lookup lambdas have equivalent shared counterparts in `tests/split/graph_preservation_part_01.inc`. The helper uses those shared functions; the context-owned source-order model, partner fixture and partner model are reset or assigned where the deleted copy declared fresh locals. The fixture links, source versions, assertion operands and profile parameters in the duplicate cases were compared; `complexSabBytes` is populated by the retained helper. No lost assertion or unique input profile was identified by this audit. Removing the duplicate necessarily reduces the execution count of those checks from two to one; it does not establish repeatability or allocation-state equivalence across two invocations.

The expression comparison can be repeated from a checkout containing the listed revisions:

```sh
python3 - <<'PYCODE'
import re
import subprocess
from pathlib import Path

parent = "18690e866eb4e0aff52bab8a46bfea279d5999d5"
main = "tests/split/graph_preservation_part_07.inc"
helper = "tests/split/graph_preservation_part_04.inc"
def at_revision(path):
    return subprocess.check_output(["git", "show", f"{parent}:{path}"], text=True)
def assertions(text):
    result = {}
    for match in re.finditer(r"t\.expect\((.*?)\);", text, re.S):
        expression = match.group(0)
        strings = re.findall(r'"(?:\\.|[^"\\])*"', expression)
        if strings:
            label = strings[-1]
            assert label not in result, label
            result[label] = (text.count("\n", 0, match.start()) + 1, expression)
    return result
def tokens(expression):
    pattern = r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|\s+|.'
    return "".join(token for token in re.findall(pattern, expression, re.S)
                   if not token.isspace())
old = at_revision(main)
start = old.index("    AcisGraphFixture continuousEndpointFixture;",
                  old.index("testAcisRootedBodyProjectionLoopCases(t, complexContext);"))
end = old.index("    testAcisRootedBodyProjectionBodyLumpCases(t, complexContext);", start)
deleted = assertions(old[start:end])
before = assertions(at_revision(helper))
after = assertions(Path(helper).read_text())
assert len(deleted) == 11
for label, (_, expression) in deleted.items():
    assert label in before and label in after, label
    assert tokens(expression) == tokens(before[label][1]) == tokens(after[label][1]), label
    print(f"retained line {after[label][0]}: {label}")
PYCODE
```

## Historical mutation evidence and limits

The historical plan checkpoint for `795afcff5` records an isolated mutation forcing endpoint continuity false, a failing graph-preservation run, source restoration and a passing rerun. The surviving local failure log `/tmp/pr106-graph-dedup-mutant-ctest.log` (SHA-256 `49e6a276159def7b556353e2242ba4423f7ac5dd43b94cc37149745bb8de48b4`) independently shows four failures: the retained connected 21800 assertion and the retained 21500 closed, reversed and mixed-sense assertions. The log identifies the registered `libdxfrw_graph_preservation` CTest and `/tmp/pr106-mline-fixture-dedup/build`; it does not preserve the exact invocation command. The temporary scratch source currently contains the retained helper call and no duplicate assertions.

The surviving mutant build log shows `src/acis/drw_acis_graph.cpp` and the graph-preservation executable rebuilt; the restored build log shows that source and executable rebuilt again. The exact mutation patch and a restored CTest result log were not found in those artifacts, so the particular mutation and clean rerun are reported from the historical plan checkpoint rather than independently reconstructed here. The logs are temporary local artifacts, not committed or guaranteed to persist. The one mutation exercises endpoint continuity; it does not individually prove the remaining seven assertions detect their respective faults. No mutation, build or CTest run was performed as part of this mapping audit.

## Isolated production continuity mutation at `3d2c0f66`

The earlier missing-patch gap was reproduced independently using an archived source copy at `3d2c0f66c2799adbfee0af50a197e6d78e3f0c70`. `git diff --name-status eceb87ed458f9fe20dc5a62ec5c7b545286864f4 3d2c0f66c2799adbfee0af50a197e6d78e3f0c70 -- src` was empty, so the scratch control used the previously built `eceb87ed` Release core archive. The graph test source and graph object were separately compiled from the archived `3d2c0f66` source; the graph object was explicitly linked before that archive. No shared worktree source, shared build, DWG reader or `parseDwg` body was changed.

The **entire** isolated production mutation was this comparison inversion in `src/acis/drw_acis_graph.cpp`, after endpoint observation completes:

```diff
-    observation.continuous = observation.discontinuityCount == 0u;
+    observation.continuous = observation.discontinuityCount != 0u;
```

Commands (the graph test target uses its generated `-O3 -DNDEBUG -std=c++17` flags; the production object uses the library's `-Wall -Wextra -pedantic -Werror` flags):

```sh
mkdir -p /private/tmp/pr106-acis-continuity-3d2c0f66/source /private/tmp/pr106-acis-continuity-3d2c0f66/tmp
git archive 3d2c0f66c2799adbfee0af50a197e6d78e3f0c70 | tar -x -C /private/tmp/pr106-acis-continuity-3d2c0f66/source
cp /private/tmp/pr106-g2-eceb87ed/build/libdxfrw.a /private/tmp/pr106-acis-continuity-3d2c0f66/libdxfrw.a
cd /private/tmp/pr106-acis-continuity-3d2c0f66/source
cp src/acis/drw_acis_graph.cpp ../original-graph.cpp
/usr/bin/c++ -O3 -DNDEBUG -std=c++17 -Isrc -Isrc/intern -c tests/graph_preservation_tests.cpp -o ../test.o
/usr/bin/c++ -O3 -DNDEBUG -std=c++17 -Wall -Wextra -pedantic -Werror -Isrc -Isrc/intern -c src/acis/drw_acis_graph.cpp -o ../graph-clean.o
/usr/bin/c++ -O3 -DNDEBUG ../test.o ../graph-clean.o ../libdxfrw.a -o ../clean
# Apply the one-line diff above to this scratch source only.
/usr/bin/c++ -O3 -DNDEBUG -std=c++17 -Wall -Wextra -pedantic -Werror -Isrc -Isrc/intern -c src/acis/drw_acis_graph.cpp -o ../graph-mutant.o
/usr/bin/c++ -O3 -DNDEBUG ../test.o ../graph-mutant.o ../libdxfrw.a -o ../mutant
cp ../original-graph.cpp src/acis/drw_acis_graph.cpp
cmp ../original-graph.cpp src/acis/drw_acis_graph.cpp
/usr/bin/c++ -O3 -DNDEBUG -std=c++17 -Wall -Wextra -pedantic -Werror -Isrc -Isrc/intern -c src/acis/drw_acis_graph.cpp -o ../graph-restored.o
/usr/bin/c++ -O3 -DNDEBUG ../test.o ../graph-restored.o ../libdxfrw.a -o ../restored
TMPDIR=/private/tmp/pr106-acis-continuity-3d2c0f66/tmp ../clean --security-acis-face-loop-cycle
TMPDIR=/private/tmp/pr106-acis-continuity-3d2c0f66/tmp ../mutant --security-acis-face-loop-cycle
TMPDIR=/private/tmp/pr106-acis-continuity-3d2c0f66/tmp ../restored --security-acis-face-loop-cycle
```

The direct registered selector returned **0 → 1 → 0**. The mutant reported five actual `t.expect` failures: `ACIS face-loop projection reports exact oriented endpoint discontinuities` in `graph_preservation_part_03.inc`, then the four retained assertions in `graph_preservation_part_04.inc` named `SAB 21800 rooted endpoint-chain observation recognizes a connected closed coedge cycle`, `ACIS 21500 source-profile control closes loop, coedge, edge, and endpoint identities`, `ACIS 21500 true coedge booleans reverse both traversal endpoint pairs`, and `ACIS 21500 mixed coedge senses preserve forward/reversed endpoints and F/I SAT words`. Those last four are the first four entries in the deleted-to-retained mapping above; they are not fixture prechecks. The test continues and reports all five failures rather than stopping at the first. The clean/restored logs match byte-for-byte, and independently rebuilt clean/restored production objects match byte-for-byte.

Scratch artifacts under `/private/tmp/pr106-acis-continuity-3d2c0f66/`: `mutation.diff` SHA-256 `6c9cf1c32c61f12466e980e0438087c3629f5b77330ca83fc5fdc202ea75b868`; `mutant.log` `4cd7e94eb76da26f5c95105c30b6fda2d1ce9c0b5f44f8813a7f86141ed267e1`; `clean.log` and `restored.log` each `0296d82a61df521c605acf3655fbd53105871b43f2159052620f36253a747c71`; clean/restored graph object each `2006adb80c98ec1c68b45245f9400ab14085f9f828d27e6031403aef8b293151`; linked core archive `15b126a7d691082f34f73d6790069b3a88080a564aa26c22fa65c8c1bcf4a435`. Test statuses, compile/link logs and exact diff are also there and may expire. An initial scratch test-TU compilation with additional library warning flags failed on pre-existing test warnings; the target's actual flags above compiled successfully. This is one synthetic continuity mutation and direct selector, not mutation coverage for the remaining seven mapped assertions, full-suite or sanitizer evidence, or independent producer interoperability.
