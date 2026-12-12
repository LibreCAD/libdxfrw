# P5.4 FIELD, EVALUATIONGRAPH, TABLEGEOMETRY and ATTRIB allocation-helper traceability

## Scope and retained controls

Commit `76b6ad684` replaces the allocation state, arming/disarming functions and global new/delete overloads in four test drivers with `tests/support/tracked_allocation_failure.h`. The old state blocks match the shared block after whitespace normalization; the operators match after whitespace normalization and treating `0` and `0u` identically in the zero-size allocation expression. Replacing the include in each new driver with its exact old state and operator blocks reconstructs its entire parent source byte-for-byte. The four drivers and shared header were unchanged from `76b6ad684` at audit head `683cc4c13`. No profile, assertion or test registration was deleted.

| Registered CTest | Retained version / encoding profiles and assertions |
|---|---|
| `libdxfrw_field_objects_allocation` | AC1018, AC1021, AC1024, AC1027 and AC1032; ASCII/binary; FIELD and FIELDLIST failure targets (20 rows). Calibrates callback allocation attempts, checks each injected failure is reached, destination and source rollback, exact successful retry bytes and typed readback. |
| `libdxfrw_evaluation_graph_objects_allocation` | AC1021, AC1024, AC1027 and AC1032; ASCII/binary (8 rows). Checks injected callback allocations, prior destination and graph state, successful retry bytes and typed readback. |
| `libdxfrw_tablegeometry_objects_allocation` | AC1021, AC1024, AC1027 and AC1032; ASCII/binary (8 rows). Checks injected callback allocations, destination and source rollback, retry bytes and versioned typed readback. |
| `libdxfrw_attrib_version_allocation` | AC1009, AC1014, AC1015, AC1018, AC1021, AC1024, AC1027 and AC1032; ASCII/binary (16 rows). Retains the separate ownerless-refusal destination guard, injected allocation sweep, source INSERT/ATTRIB rollback, raw and typed readback and retry. |

The shared counter and failure flag remain per executable; arming resets them, the requested allocation fails once, disarming stops tracking, and global new/new[] and sized/unsized delete retain the previous allocation/free behavior. Test assertions and ordering, including ATTRIB's ownerless guard before its sweep, are unchanged.

For exact source reconstruction:

```python
import subprocess
rev = '76b6ad684'
paths = ['tests/field_objects_allocation_tests.cpp',
         'tests/evaluation_graph_objects_allocation_tests.cpp',
         'tests/tablegeometry_objects_allocation_tests.cpp',
         'tests/dxf_attrib_version_allocation_tests.cpp']
get = lambda r, p: subprocess.check_output(['git', 'show', r + ':' + p], text=True)
for path in paths:
    old, new = get(rev + '^', path), get(rev, path)
    a = old.index('long allocationsBeforeFailure')
    b = old.index('\n\nDRW_', a)
    c = old.index('void* operator new(')
    d = old.index('\nint main(', c)
    new = new.replace('#include "support/tracked_allocation_failure.h"\n', '', 1)
    new = new.replace('namespace {\n', 'namespace {\n' + old[a:b] + '\n\n', 1)
    i = new.index('int main(')
    new = new[:i] + old[c:d] + '\n' + new[i:]
    assert new == old
```

## Mutation evidence and limits

The surviving original baseline, normal, restored and ASan/UBSan logs each show 4/4 registered tests passing (SHA-256 `94df71863cc2e56357311e446e7a02e5b5dbe55081ab9db4fe3c11746c10695b`, `0ff9133588e676fd0a540c92c019b2febdf91b63d14e7b92872eb818652a21a1`, `a1491a6aa02df3b7de87728bfe359df8b895727bd218415ac913509e8b1702a5` and `54fb669d09cfc9614422ec0455ba17b9e0c2d2f561581c1105cad3d4a0166fdb`, respectively). The historical failed-publication mutant log (SHA-256 `8aba71c7c8e24d616144693425c53b8486b9aa398cbb152b46a8ce888638e16a`) shows all four fail: FIELD, EVALUATIONGRAPH and TABLEGEOMETRY diagnose injected-failure rollback, while ATTRIB fails earlier in its ownerless-refusal guard. That ATTRIB result alone does not demonstrate its allocation sweep caught the mutation. The exact historical patch was not found in the inspected artifacts.

A new fixture-only control used the four unchanged drivers at `76b6ad684`, compiled `-O0 -std=c++17` against an existing isolated normal adapter and core library. All 52 version/encoding/target rows passed before mutation. In separate scratch copies, immediately after a confirmed injected failure at offset 0 (`allocationFailed` and `reached == offset + 1`), the fixture corrupted the destination file. Each executable reached that mutation and failed its retained injected-allocation destination assertion, including ATTRIB after its earlier ownerless guard. Restoring the source, rebuilding and rerunning returned all four to passing with logs byte-identical to baseline. No production parser, reader or writer was changed. This confirms the retained destination check at the first injected offset only; it is not a mutation of the production publication path and does not prove all offsets or independent producer interoperability.

The scratch mutation diff SHA-256 is `8aa9d380ae4d778d821c5cf072215ab66579e494cf45478f05e9cee0bf62ce4b`. The FIELD, EVALUATIONGRAPH, TABLEGEOMETRY and ATTRIB mutant logs respectively hash to `a0887150aef9125574dd02012b2b7d58af99dfb759615a312c356542ad021fec`, `67aaf73eff4e5643eae7129199a2261cf2a5fbbf83908a9e9cc776c40ea94d63`, `d4986df7fd95d61e10c95e1465c70b906b0a8afb4f378c45d681515ade8c25a3` and `ed21d973d2cef9e413ffe87e0344b6f8c04ab6dd8fff9a9aa478ca3e99613c7b`. Scratch artifacts may disappear.
