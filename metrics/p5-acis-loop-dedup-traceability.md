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
