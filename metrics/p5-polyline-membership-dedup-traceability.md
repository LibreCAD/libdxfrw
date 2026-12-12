# P5.4 POLYLINE membership helper traceability

## Scope and revisions

`cc36ef03303575a63854deee311145f509a3984f` factors duplicate test support from three POLYLINE membership executables. Its parent is `ad0540edef003d0f1b165f6d2f57cbf19c82c59d`. This audit also checked the three shared headers at `e4d753010d540bb5b6f5958435a7787a79e9f9c3`: their contents remain byte-identical to `cc36ef033`. The suite source files had later changes and their profiles need revalidation after subsequent edits. No CTest was removed by `cc36ef033`.

| Original parent code | Retained control | Equivalence and covered checks |
|---|---|---|
| `dwg_ac1021_polyline_block_membership_tests.cpp:21`, `dwg_polyline_1018_1024_membership_tests.cpp:24`, and `dwg_polyline_cross_scope_tests.cpp:24` | `tests/support/dwg_polyline_eed_test_access.h:4` | All three complete class definitions match the shared class byte-for-byte. `seed` supplies one layer and one APPID reference; `preserved` checks both vector lengths and each reference's index, handle, raw handle, and raw-handle flag. The suites retain their independent transaction and membership conditions. |
| AC1021 file `:298` and cross-scope file `:373` | `tests/support/dwg_polyline_exception_adapter.h:4` | Both complete class definitions match byte-for-byte. Their `restored` expression retains parent/child handles, owner, space, subtype, SEQEND, all three seeded EED states, and absence of a published receipt. Their surrounding caller still checks caught exception, destination preservation, and a successful retry. The separate 1018/1024 suite's different `ExceptionAdapter` remains in that source file; it was not replaced. |
| AC1021 file `:383` and 1018/1024 file `:364` | `tests/support/dwg_polyline_group_reader.h:4` | Both complete reader definitions match byte-for-byte. They retain the GROUP handle `0x900`, dictionary owner, and exact single parent-POLYLINE member `0x451` check. Their callers retain child-member refusal, destination preservation, parent retry and native readback. |
| Cross-scope file `:429` and `:458` | No retained class is required | Its `GroupAdapter` and `GroupReader` had no uses beyond their definitions and the adapter constructor within its definition. Their deletion removes dead test scaffolding, not an executed assertion. |

The former `ExceptionAdapter` publication/retry matrix remains at `tests/dwg_ac1021_polyline_block_membership_tests.cpp:362` for AC1021, both fault timings, 2D/3D and model/paper/named scopes; cross-scope `:385` covers AC1018/AC1024, both timings, 2D/3D and paper/named scopes. The distinct 1018/1024 `ExceptionAdapter` matrix remains at `tests/dwg_polyline_1018_1024_membership_tests.cpp:391`. The `GroupReader` callers remain at AC1021 `:398` and 1018/1024 `:408`, the latter also covering 2D/3D and reciprocal variants. Source line numbers in this paragraph are at the audit head, not stable identifiers.

Reconstruction of each complete `cc36ef033` suite using the corresponding parent class bodies in place of the new includes, plus the two unused cross-scope classes, matches its parent source byte-for-byte. Thus all other source text and assertion order were unchanged by that commit. Later fixture consolidation `b031d53cd` is a separate group and is not established by this comparison.

## Historical mutation evidence and limits

The plan checkpoint for `cc36ef033` records a disposable mutation removing APPID EED rollback restoration, three failing membership CTests, restoration, and a passing clean rerun. The surviving `/private/tmp/pr106-polyline-mutant-ctest.log` (SHA-256 `e4fc1eafb5986aec41964e22e75c26c66c6c61be1498300cc198a25a6391bb46`) independently shows all three registered tests fail. Each failure occurs in the earlier `DwgBlockRecordXrefWireTestAccess::exceptionRollback` path, which also uses the shared EED `preserved` predicate. These failures do **not** prove that the later shared `ExceptionAdapter` publication/retry loops were reached or detected that mutation. The mutant and restored build logs survive, but the exact mutation patch and a restored CTest log were not located; the mutation description and clean rerun are therefore attributed to the historical plan record.

The same checkpoint records a disposable GROUP member-clearing mutation and two failing native readbacks. `/private/tmp/pr106-group-mutant-ctest.log` (SHA-256 `9931fa0ace2b4ec68d79194fcce16b35b976b3e4d2ecb7ea87ad022902dd443c`) independently records `parent GROUP read failed 14` and `GROUP parent native readback failed` from the 1018/1024 and AC1021 suites, respectively. The exact patch and clean restored result for this specific mutation were not recovered in the inspected logs. These `/private/tmp` logs are ephemeral, not repository artifacts.

The earlier mutation log does not reach the shared adapter loops. The targeted scratch control below supplies direct evidence for their child-owner check; it does not imply that every rollback field or production failure mode has been mutated.


## Targeted shared ExceptionAdapter mutation (2026-12-11)

A separate scratch directory `/private/tmp/pr106-exception-target-20261211` contains copies of the two suite sources and the EED/exception helper headers. From worktree head `492ddc1dd9bec5ec358c91b93eb60c85311ca562`, each temporary selector replaces only the original `main` driver with its existing publication/retry matrix, diagnostic output and completed-case counter; the fixture and matrix conditions are otherwise retained. The complete temporary `main` bodies follow. The first runs all 12 AC1021 timing × dimensionality × scope cases; the second runs all 16 AC1018/AC1024 timing × dimensionality × paper/named scope cases. These selectors are not registered CTests or committed test changes.

```cpp
// AC1021 selector
int main() {
    unsigned cases = 0;
    const auto path = std::filesystem::temp_directory_path()
        / ("ac1021-polyline-exception-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()) + ".dwg");
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::error_code error; std::filesystem::remove(path, error); }
    } cleanup{path};
    dwgRW output(path.string().c_str());
    ExceptionAdapter adapter(output);
    for (const bool late : {false, true}) {
        for (const bool threeD : {false, true}) for (int scope = 0; scope != 3; ++scope) {
            { std::ofstream sentinel(path, std::ios::binary | std::ios::trunc); sentinel << "prior destination"; }
            adapter.inject = true; adapter.late = late; adapter.threeD = threeD;
            adapter.paper = scope == 1; adapter.named = scope == 2;
            adapter.caught = adapter.restored = adapter.ok = false;
            if (output.write(&adapter, DRW::AC1021, true) || !adapter.caught || !adapter.restored) {
                std::cerr << "adapter failure: late=" << late << " 3d=" << threeD << " scope=" << scope << " caught=" << adapter.caught << " restored=" << adapter.restored << "\n";
                return 1;
            }
            std::ifstream input(path, std::ios::binary);
            if (std::string(std::istreambuf_iterator<char>(input), {}) != "prior destination") return 1;
            input.close();
            adapter.inject = false;
            if (!output.write(&adapter, DRW::AC1021, true) || !adapter.ok) return 1;
    ++cases;
        }
    }
    std::cout << "completed adapter cases=" << cases << "\n";
    return 0;
}

// cross-scope selector
int main() {
    unsigned cases = 0;
 const auto path = std::filesystem::temp_directory_path() / ("poly-owner-cross-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".dwg");
 struct Cleanup { std::filesystem::path p; ~Cleanup(){std::error_code e;std::filesystem::remove(p,e);} } cleanup{path};
 dwgRW output(path.string().c_str()); ExceptionAdapter adapter(output);
 for (const auto version : {DRW::AC1018,DRW::AC1024}) for (const bool late : {false,true}) for (const bool threeD : {false,true}) for (int scope : {1,2}) {
  {std::ofstream f(path,std::ios::binary|std::ios::trunc); f << "prior destination";}
  adapter.inject=true;adapter.late=late;adapter.threeD=threeD;adapter.paper=scope==1;adapter.named=scope==2;adapter.caught=adapter.restored=adapter.ok=false;
  if (output.write(&adapter,version,true) || !adapter.caught || !adapter.restored) {std::cerr << "atomic " << int(version) << " scope " << scope << " caught=" << adapter.caught << " restored=" << adapter.restored << "\n";return 1;}
  std::ifstream f(path,std::ios::binary);if(std::string(std::istreambuf_iterator<char>(f),{})!="prior destination")return 1;f.close();
  adapter.inject=false;if(!output.write(&adapter,version,true)||!adapter.ok) {std::cerr << "retry " << int(version) << " scope " << scope << "\n";return 1;}
    ++cases;
 }
    std::cout << "completed adapter cases=" << cases << "\n";
    return 0;
}

```

The sole mutation was made to the scratch copy of `support/dwg_polyline_exception_adapter.h`, immediately after the `bad_alloc` catch and before evaluating the existing `restored` expression:

```diff
--- support/dwg_polyline_exception_adapter.h.clean	2026-12-11 17:48:34
+++ support/dwg_polyline_exception_adapter.h	2026-12-11 17:48:35
@@ -34,6 +34,7 @@
         else drwThrowNextAc1021PolylineForTest();
         try { (void)output.writePolyline(&poly); }
         catch (const std::bad_alloc&) { caught = true; }
+        poly.vertlist[0]->parentHandle ^= 1u; // Simulate a missed child-owner rollback.
         DRW::DwgCompoundEntityWriteReceipt receipt;
         restored = poly.handle == 0u && poly.vertlist[0]->handle == 0u
             && poly.vertlist[1]->handle == 0u
```

This fixture-only corruption simulates a missed child-owner rollback **after** the real writer returns; it is not a mutation of production rollback code, DWG parser, or output writer. It tests that the retained publication check recognizes that particular bad state. Both mutant selectors stopped at the first matrix case, so the mutant result does not individually demonstrate every parameter combination. Clean runs exercise the full matrices and their existing destination-preservation/retry checks.

The scratch test sources were built with Apple `/usr/bin/c++ -O3 -DNDEBUG -std=c++17 -Wall -Wextra -pedantic -Werror`, scratch first in the include path, followed by this worktree's `tests`, `src`, and `dwg2dxf` directories. Each selector linked snapshots of `build/tests/liblibdxfrw_test_support.a`, `build/libdxfrw.a`, `build/liblibdxfrw_dwg2dxf_candidate_support.a`, and `build/libdxfrw.a` again. The snapshots' SHA-256 values in that order are `ef4a41956f3ca7ceb1a1ebe1b2d0150d80a9612f4069a345218becd82225a551`, `880701d522ce6596d8df62cae68ea73e3eab941d09b267b36c6fab76d128495b`, and `69001e89eca97a4b9766a498998d8c4791e7a1369ffce2327b11ec91f6b83bbe` (the fourth is the same core library). The exact link command pattern, executed in the scratch directory, was:

```sh
/usr/bin/c++ -O3 -DNDEBUG -std=c++17 -Wall -Wextra -pedantic -Werror \
  -I. -I/Users/dli/dev/libdxfrw/.claude/worktrees/pr-106-dwg-dxf-plan-40805e/tests \
  -I/Users/dli/dev/libdxfrw/.claude/worktrees/pr-106-dwg-dxf-plan-40805e/src \
  -I/Users/dli/dev/libdxfrw/.claude/worktrees/pr-106-dwg-dxf-plan-40805e/dwg2dxf \
  SOURCE.cpp -o EXECUTABLE liblibdxfrw_test_support.a libdxfrw.a \
  liblibdxfrw_dwg2dxf_candidate_support.a libdxfrw.a
```

The commands `./ac1021-selector` and `./cross-selector` exited 0 with 12 and 16 completed cases, respectively. After applying the above diff and rebuilding as `ac1021-mutant`/`cross-mutant`, the same commands exited 1, reporting `caught=1, restored=0` in each. The mutant AC1021 run stopped at early fault, 2D, model scope; the cross-scope run stopped at AC1018, early fault, 2D, paper scope. After restoring the header byte-for-byte and rebuilding as `ac1021-restored`/`cross-restored`, both exited 0 with 12 and 16 completed cases.

Scratch artifact SHA-256: selector diffs `e3d029ddbec6fe5e6f8171130f7e733d11bbb9ca6276e5f5f8231f24a012022f` (AC1021) and `2c9b0fc38f40b24aaf3a64d22518f32d4537c8493aaaed61930b0c3c1667e5fc` (cross); mutation diff `b6705e6b52c03b98dd134288ac7f261fb19245f891422c37d10655dfad98de8f`; mutant logs `34977f3eab7855aec534f5a064e6b2822bfe4d059ec4dee3800308213662df4e` and `d2c47c6f13d32dd81991f2c7045d0d0708381b723433949a21cfb4bc4706ccf3`; baseline and restored logs are respectively `6dc3a6605cffb13bc588517f4c52d6d4d7883d44253930806894c74886945259` and `66d97b4a36236bd24bd66ac13c82e6a76f8b3272c69997a576a617b7466366f3` for AC1021 and cross. These files are local scratch evidence and are not guaranteed to persist.

## Follow-up: parent and child EED preservation controls

Four independent fixture-only controls address a narrower gap in the exception-adapter loops: the earlier historical APPID writer mutation stopped before those loops, and the targeted control above covered child ownership rather than EED. Copies of the same documented 12-case AC1021 and 16-case cross-scope selectors were rebuilt at `-O3 -DNDEBUG -std=c++17` with warnings as errors against the same isolated normal support/core snapshots. Both clean selectors passed all cases. The selector `.orig` sources and the two shared support headers were checked byte-for-byte against the current worktree before the controls.

Each scratch-only mutation adds a friend test-access method that flips one bit of either the layer or APPID `rawHandleRef`, then calls it on either the parent POLYLINE or its first child **after** the adapter observed the actual `bad_alloc` and immediately before the existing preservation predicate. All four parent/child × layer/APPID corruptions caused both selectors to reject the bad state with `caught=1, restored=0`; each stopped at its first matrix case. Restoring both scratch headers byte-for-byte, rebuilding and rerunning again passed the full 12 and 16 clean cases with baseline-identical logs. These controls establish sensitivity of the retained EED checks to those four representative post-failure faults. They do **not** mutate the production writer, independently prove every EED member, late-failure combination or offset, or establish external producer qualification. No production parser, reader or writer was changed.

The combined scratch mutation diff SHA-256 is `6cf08a604df2c9304b11cdc6eefd68e57d300f341c456c94b9d4698773bdfc72`. All four AC1021 mutant logs hash to `34977f3eab7855aec534f5a064e6b2822bfe4d059ec4dee3800308213662df4e`, and all four cross-scope mutant logs hash to `d2c47c6f13d32dd81991f2c7045d0d0708381b723433949a21cfb4bc4706ccf3`. Scratch artifacts may disappear.

Both retained registered membership targets were rebuilt and their CTests passed 2/2 in Release and 2/2 in ASan after these scratch controls.
