# P5.4 GROUP/POLYLINE fixture deduplication traceability

## Scope and mapping

Commit `b031d53cdcd21369bfddd9beb48d03ef30cc0ef3` replaced duplicated GROUP/POLYLINE fixtures in two retained test drivers with `tests/support/dwg_polyline_group_controls.h`. Its parent is `763364d6e2d287f942a061fa3d5197ee4b495643`. The two driver files and shared helper are byte-identical between `b031d53cd` and audit head `563f6bbb4b81158c3f1fa4e03e9e2bdafe274372`; later edits require revalidation. The commit removed no test registration.

| Removed parent fixture | Retained control and checks |
|---|---|
| `DwgCompoundWriteTestAccess` and `Mode` in `tests/dwg_ac1021_polyline_group_targets_tests.cpp` and `tests/dwg_polyline_cross_scope_group_tests.cpp` | Shared header lines 8–17 retain the SEQEND fault hook and all 25 modes. |
| Both `Author` definitions | Shared header lines 18–92 retain the same entity/member handles, reactors, GROUP owner/state, scoped polyline construction, early/late exceptions, nested transaction and rollback behavior, and per-mode positive/negative payloads. The only fixture difference is material policy: the old AC1021 author returned constant `true`, while the shared author returns `material` initialized `true`; the AC1021 driver never changes it. The old cross-scope author initialized `material` to `false`; the shared author initializes it `true`, but the unchanged cross-scope driver assigns it before every write (`false` for AC1018, `true` for AC1024). |
| Both `Reader` definitions | Shared header lines 93–105 retain `groupSeen` only for GROUP handle `0x900` and the exact expected single member, and `vertexSeen` only for POLYLINE `0x451`, two vertices, first vertex `0x501`, parent ownership and reactor `0x900`. |

After substituting only the material-policy differences above, each complete prior fixture block matches the shared block byte-for-byte. Both complete driver `main` bodies match byte-for-byte across the commit. The AC1021 driver retains 2D/3D runs, three positive modes, 22 refusal modes, destination preservation, rollback and exception checks, positive retry after each refusal, and native GROUP/vertex readback. The cross-scope driver retains AC1018/AC1024 × 2D/3D × paper/named child refusal, destination preservation, parent retry and native GROUP/vertex readback. These statements map the retained controls, not independent interoperability qualification.

The comparison can be repeated from a checkout containing both revisions:

```python
import subprocess
get = lambda rev, path: subprocess.check_output(
    ["git", "show", f"{rev}:{path}"], text=True)
paths = ["tests/dwg_ac1021_polyline_group_targets_tests.cpp",
         "tests/dwg_polyline_cross_scope_group_tests.cpp"]
shared = get("b031d53cd", "tests/support/dwg_polyline_group_controls.h")
shared = shared[shared.index("void drwThrowNextAc1021PolylineForTest();"):].rstrip()
for path in paths:
    before = get("b031d53cd^", path)
    after = get("b031d53cd", path)
    begin = before.index("void drwThrowNextAc1021PolylineForTest();")
    end = before.index("\nint main(", begin)
    candidate = shared
    if "ac1021_" in path:
        candidate = candidate.replace(
            "bool wantsDwgDefaultMaterialGraph() const override { return material; }",
            "bool wantsDwgDefaultMaterialGraph() const override { return true; }")
        candidate = candidate.replace("    bool material {true};\n", "")
    else:
        candidate = candidate.replace("    bool material {true};", "    bool material {false};")
    assert before[begin:end].strip() == candidate.strip()
    assert before[before.index("int main("):] == after[after.index("int main("):]
```

## Targeted fixture mutation and limits

In a distinct `/private/tmp/pr106-group-fixture-proof-20261211` scratch directory, the two driver files and shared fixture were copied from head `563f6bbb4b81158c3f1fa4e03e9e2bdafe274372`; their SHA-256 values were `8df296e30d77ac2edd2514000f82f37d9bafab0209f5413a1b1af3891b2b1cf6`, `75ed83d65c235aa6fb24a3e9128efa9fa118610754e4d5fa40cf400780fc3045`, and `73c7c058f19993d4bd69ba6c2479c577fdd2ddf3df23d0f91ac44933bf71d69f`, respectively. The drivers were not modified or reduced to selectors. Clean standalone executables both exited 0, exercising the complete driver matrices.

The only mutant change was in the scratch copy of the shared fixture, after choosing the expected GROUP member and immediately before calling the real writer:

```diff
         if (mode == Mode::GroupExtraMember) group.m_entityHandles.push_back(0x451u);
+        group.m_entityHandles.clear(); // Simulate a missing emitted GROUP member.
         wroteGroup = out.writeGroup(&group); // deliberately ignored by finalizeDwgWrite
```

After rebuilding, both mutant executables exited 1: AC1021 reported `positive GROUP mode=0 3D=0`; cross-scope reported `GROUP scope refusal 14 mode 9`. The latter shows that clearing the child reference caused an expected paper-scope refusal check to fail. After copying the original fixture back byte-for-byte and rebuilding both executables, the unchanged complete driver matrices again exited 0. The mutant drivers stop at their first failure; this one fixture mutation does not individually prove every version, mode or refusal check. It mutates a test input, not the production GROUP writer or DWG parser.

The executables were compiled in the scratch directory with the same command pattern, changing `SOURCE.cpp` and `EXECUTABLE` per driver and per baseline/mutant/restoration:

```sh
/usr/bin/c++ -O3 -DNDEBUG -std=c++17 -Wall -Wextra -pedantic -Werror \
  -I. -I/Users/dli/dev/libdxfrw/.claude/worktrees/pr-106-dwg-dxf-plan-40805e/tests \
  -I/Users/dli/dev/libdxfrw/.claude/worktrees/pr-106-dwg-dxf-plan-40805e/src \
  -I/Users/dli/dev/libdxfrw/.claude/worktrees/pr-106-dwg-dxf-plan-40805e/dwg2dxf \
  SOURCE.cpp -o EXECUTABLE liblibdxfrw_test_support.a libdxfrw.a \
  liblibdxfrw_dwg2dxf_candidate_support.a libdxfrw.a
```

The copied support, core and candidate-support static archives had SHA-256 `ef4a41956f3ca7ceb1a1ebe1b2d0150d80a9612f4069a345218becd82225a551`, `880701d522ce6596d8df62cae68ea73e3eab941d09b267b36c6fab76d128495b`, and `69001e89eca97a4b9766a498998d8c4791e7a1369ffce2327b11ec91f6b83bbe`. They are snapshots of the local normal build, not a fresh full production rebuild at the audit head. `mutation.diff` has SHA-256 `8e740144466141d3f39d0bf7b18d5d6668d56556bfb7faf271d5a400b4839d18`; mutant logs have SHA-256 `6cd471e2b828a94e521d9a601289982545310a307df925782ee91b9883aa5c03` (AC1021) and `ec89c2060e46476d285f581372b15c6d408832771bd25e2481007a6e9796cea5` (cross-scope). Both restored output logs are empty, SHA-256 `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855`; their zero exit statuses were observed in the sequential rerun. Scratch files are not committed and may disappear.

The historical `b031d53cd` plan checkpoint also records an isolated writer GROUP-member mutation. Its surviving mutant and restored CTest logs, SHA-256 `f024fe1cb4605358da7844f6293f5c9118a335c300ba4527543c49549048b7a1` and `c1e5c17b04073a3e0481b5f795aff8bc2c7b3eb249b6aa347689e6f668d0df33`, show two failing and then two passing registered CTests. The exact historical patch was not retained, so its described mechanism relies on that checkpoint. The new fixture-only mutation above has its own retained diff and does not replace broader production or sanitizer qualification.
