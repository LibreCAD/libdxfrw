# P5.4 VIEW/VPORT/UCS allocation-helper traceability

## Scope and retained checks

Commit `864b5d2c7b1f4720e2d9e778614bc0eb55ce6045` replaces duplicate allocation-failure instrumentation in `tests/ucs_table_allocation_tests.cpp`, `tests/view_table_allocation_tests.cpp`, and `tests/vport_table_allocation_tests.cpp` with the existing `tests/support/table_allocation_failure.h`. Its parent is `94c86ef9a69b8e0d6a9eebca5487ad0159f452a4`. All four files remain byte-identical to the commit at audit head `5f8c052c9f0cf2f4b346dde58b25d8c8a037fa0e`; later edits require revalidation. No executable or CTest was removed.

| Parent source | Shared helper | Retained behavior |
|---|---|---|
| Each file's state and `armAllocationFailure` / `disarmAllocationFailure`, beginning at parent line 17 | `table_allocation_failure.h:9–19` | One anonymous-namespace counter, attempt count and failure flag per executable; arming resets the counters, disarming disables injection. The three removed blocks match the helper after whitespace normalization. |
| UCS `:317–337`, VIEW `:465–485`, VPORT `:380–400` | Shared header `:21–39` | The removed global new/new[] and delete overloads match the shared definitions after whitespace normalization: the chosen allocation throws once, attempts are counted, zero-size allocations request one byte, and deletes free the pointer. |
| Each driver's remaining source | Its unchanged driver | Replacing the include with its original state and operator blocks reconstructs each complete parent source byte-for-byte. Thus each version matrix, per-case assertion, diagnostic and ordering outside the instrumentation is preserved. |

Each suite's `allocationSweep` retains AC1014, AC1015, AC1018, AC1021, AC1024, AC1027 and AC1032 in both ASCII and binary. For each version/encoding it establishes a clean output and readback, walks the measured allocation offsets, checks the injected failure was reached, verifies failed publication preserves the prior destination and source row, and retries with output bytes and typed readback matching the clean control. The UCS driver first checks its elevation downgrade guard; the VIEW driver first checks its legacy-loss guard and also runs later loss-avoidance controls; the VPORT driver first runs viewport name/retry controls. Those separate guards and their short-circuit order are also unchanged by the commit.

The exact reverse reconstruction can be repeated from a checkout containing both revisions:

```python
import subprocess
files = ["tests/ucs_table_allocation_tests.cpp",
         "tests/view_table_allocation_tests.cpp",
         "tests/vport_table_allocation_tests.cpp"]
for path in files:
    get = lambda rev: subprocess.check_output(
        ["git", "show", f"{rev}:{path}"], text=True)
    old, new = get("864b5d2c7^"), get("864b5d2c7")
    a = old.index("long allocationsBeforeFailure")
    b = old.index("\n\nDRW_", a)
    c = old.index("void* operator new(")
    d = old.index("\nint main()", c)
    new = new.replace('#include "support/table_allocation_failure.h"\n\n', "", 1)
    new = new.replace("namespace {\n", "namespace {\n" + old[a:b] + "\n", 1)
    insertion = new.index("int main()")
    new = new[:insertion] + old[c:d] + "\n" + new[insertion:]
    assert new == old
```

## Historical mutation evidence and limits

The historical plan checkpoint records normal and ASan/UBSan passes for all three tests, followed by a disposable failed-output publication mutation that made all three fail, restoration and a 3/3 passing rerun. The surviving pre-mutation CTest log `/private/tmp/pr106-view-ucs-allocator-ctest.log` (SHA-256 `4684214a1e1e2d251f34a6d05ad7acd47b42531096f1711892e75ae7a772edc0`) independently shows 3/3 passing. The surviving mutant CTest log (SHA-256 `c3b294d7ef6e8e97d5f0d4a8e21ac2e1c657e9b12712048cd9ed9a4f296af1bc`) shows 0/3 passing. UCS reports nonzero elevation lost during legacy downgrade; VIEW reports nondefault state lost during legacy export. Those diagnostics arise in the respective guards **before** `allocationSweep` is called. VPORT emits no diagnostic, and its unchanged `main` also runs `viewportNamesAndRetry` before its sweep; the log alone does not establish which VPORT condition failed or whether its allocation sweep was reached. Therefore this mutation demonstrates retained-driver failure, not direct mutation coverage of the shared allocation sweeps.

The mutant and restored build logs (each SHA-256 `75047afc00a5c91f5fed52e6519766691b498957e6f26ee0ddbdc278136a3057`) show `src/dxf/libdxfrw_read.cpp` rebuilt and the three executables relinked. An original-file copy survives (SHA-256 `87f1d546d2e18db301f55b86343154b788c5cbbf8f2ced8fb3f7c5840a28f14d`), but the exact mutation diff and a post-restoration CTest result were not found among the inspected logs. An ASan build log survives (SHA-256 `a8eab7390f7c28032a23cd37abc22947ad8d7294753b52e99b4e5e8bbc6ad6f4`), but no corresponding ASan CTest output was located; the claimed ASan pass and clean restored run remain attributed to the historical plan checkpoint. Temporary artifacts are not committed and may disappear.

The historical mutant run does not establish direct sweep coverage. The later isolated fixture control below targets the sweep destination check and records its own limitations.


## Targeted sweep-only fixture control (2026-12-11)

The three driver sources and shared helper were copied from worktree head `5f8c052c9f0cf2f4b346dde58b25d8c8a037fa0e` into the separate scratch directory `/private/tmp/pr106-table-sweep-proof-20261211`. The UCS, VIEW and VPORT original-source SHA-256 values were `7e9cbd62a4b2492240b905bb20852934ea318c643687c23af0b0d5e1501e285b`, `3283c77f8307fbd080b2aa9a0110f364ff9f59c74bfcfded46cf25e8d447571f`, and `57290c315ed839daea4665e6b6b0cc39392c9e6af5b948025ca71730e6f3d6a4`; the helper was `e069c927465857d2d3f5ef606b774b9787cb964cd1edf2d114d272274266cffb`. The copied driver mains were modified only to allow an environment-selected path around the preceding guard: each adds `const bool onlySweep = std::getenv("PR106_SWEEP_ONLY") != nullptr;` and changes its first guard to `(onlySweep || guard(directory)) && allocationSweep(directory)`; VIEW's subsequent loss-avoidance control similarly becomes `(onlySweep || lossAvoidanceControls(directory))`. The `allocationSweep` bodies were otherwise unchanged. These scratch selectors are not registered CTests. With `PR106_SWEEP_ONLY=1`, each clean selector passed all 14 version/encoding rows, including every measured allocation offset.

The same scratch fixture-only mutation was inserted in each driver's sweep immediately after the failed `codec.write` and before the retained `readBytes`/prior-destination comparison:

```diff
                 exporter.failAt = -1;
+                if (!written) {
+                    std::ofstream corrupt(path, std::ios::binary | std::ios::trunc);
+                    corrupt << "simulated failed publication";
+                    std::cerr << "mutation offset=" << offset << " reached=" << exporter.reached
+                              << " failed=" << allocationFailed << "\n";
+                }
                 std::string current;
```

Each rebuilt mutant exited 2 at the first AC1014 ASCII case. Scratch diagnostics report `offset=0 reached=1 failed=1`; UCS and VIEW also emit their retained allocation-rollback failure diagnostic. VPORT's original sweep does not print a failure detail. The inserted fixture write simulates changed destination bytes **after** a real injected write failure; it does not mutate the production output transaction or prove that a real publication bug is present. Each mutant stops at its first failure, so it does not individually prove detection at every offset or later version. After restoring each scratch selector byte-for-byte and rebuilding, all three exited 0 with 14 rows each; each restored output log exactly matched its baseline.

The copied tests were compiled in the scratch directory with Apple `/usr/bin/c++ -O3 -DNDEBUG -std=c++17 -Wall -Wextra -pedantic -Werror`, scratch first in the include path followed by the worktree's `tests`, `src`, and `dwg2dxf` directories, then linked with snapshots of `liblibdxfrw_test_support.a`, `libdxfrw.a`, `liblibdxfrw_dwg2dxf_candidate_support.a`, and `libdxfrw.a` again. Their SHA-256 values in order (omitting the duplicate core archive) were `ef4a41956f3ca7ceb1a1ebe1b2d0150d80a9612f4069a345218becd82225a551`, `880701d522ce6596d8df62cae68ea73e3eab941d09b267b36c6fab76d128495b`, and `69001e89eca97a4b9766a498998d8c4791e7a1369ffce2327b11ec91f6b83bbe`. These are snapshots of a local normal build, not a fresh full production build at this audit head. Each baseline, mutant and restored executable was run sequentially with `PR106_SWEEP_ONLY=1`.

Scratch SHA-256 values, ordered UCS / VIEW / VPORT:

| Artifact | UCS | VIEW | VPORT |
|---|---|---|---|
| Selector diff | `1b21a32dff9ea92337a534923c466e077fc43c7cfbbf279a5eb99b76af9d39fe` | `f567a0faff3b87dc47775ae8523f461e3039f985418bcc4883300e97fdbd52a2` | `49d256548b139a6c3acb07697f296ed2d918932dfc9ad56fef858d5fb0f9fb48` |
| Fixture mutation diff | `ae621a75672b9761fd4bc07291d6480349f88dcd46ff57a2758c1600f90d087a` | `574df6e99bcaf3fcf6612e700f9f35dfc4a8eb3c383aa074ce9bf1d6e0feeaca` | `9cb824a213a5ecd04baa133ad26577582e486383493d2d6b1fbb1d246fb3ea8b` |
| Baseline and restored log | `3a57127a730802275f50d6d32d0be88ee573d11971292427c0930a58be3c04ab` | `3051ad15880e54ae0b4763fefc23743bbd3d04b66b106c4a33812d6202d7c22e` | `f62ade17eddcf5afc6cc1f9ab633403d0b1572fcb26661d2d65e058c95725d6a` |
| Mutant log | `4a8c16a222a465f58f96a62f5500aa3b3c9b2b8f1b6acad0927803577a3a640b` | `99ddb85bcb114d7f7e9048fdf518ffee6896797fa61da1948e5ccee7c03cec70` | `518eca6cd696aeca098254be3423c0617ab919615dabda4054faadd9c0a8c136` |

The scratch artifacts are not committed and may disappear. This focused fixture control supplements, but does not establish, final-head registered CTest or ASan qualification.
