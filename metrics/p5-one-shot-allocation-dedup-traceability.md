# P5.4 one-shot OBJECTS allocation-helper traceability

## Scope and retained controls

Commit `19f978dda` shares the one-shot allocation state, `AllocationFailure` scope and global new/delete overloads across six independent OBJECTS allocation drivers in `tests/support/one_shot_allocation_failure.h`. Restoring each old driver's exact state and operators in place of the shared include reconstructs its entire parent source byte-for-byte. The old blocks match the shared helper after whitespace normalization and equivalent `0`/`0u` and `1`/`1u` literal spelling in the size expression. At audit head `683cc4c13`, the six drivers and helper remain unchanged from the commit. Their different assertion paths and registered tests remain separate.

| Retained registered CTest | Retained scope |
|---|---|
| `libdxfrw_background_objects_allocation_retry` | IMAGEBACKGROUND, AC1021/1024/1027/1032, ASCII/binary (8 rows), source rollback, destination preservation and same-codec retry/readback. |
| `libdxfrw_spatial_filter_objects_allocation_retry` | SPATIAL_FILTER, the same four versions and encodings (8 rows), with independent source and destination checks. |
| `libdxfrw_partial_viewing_index_objects_allocation_retry` | FIELD, FIELDLIST, paths, OBJECTPTR and PARTIAL_VIEWING_INDEX with entity/source checks; AC1018/1021/1024/1027/1032, ASCII/binary (10 rows). |
| `libdxfrw_mline_style_objects_allocation` | MLINESTYLE over AC1014/1015/1018/1021/1024/1027/1032, ASCII/binary (14 rows), plus distinct malformed/loss refusal controls. |
| `libdxfrw_sortents_objects_allocation` | SORTENTSTABLE low-level record allocation sweeps over seven versions and both encodings (14 rows), whole-file destination/refusal/retry controls and model/paper owner checks. |
| `libdxfrw_dynamic_block_objects_allocation` | PurgePreventer across AC1024/1027/1032 and both encodings (6 rows), followed by 12 dynamic-block parameter/action profiles in both encodings (24 rows), source/identity rollback and fresh-writer retry. |

Each driver retains its own calibration, injected offsets, refusal and retry assertions. The shared state counts failed allocations and resets the one-shot failure after throwing; the `AllocationFailure` destructor disarms it. A low-level writer may retain partial stream bytes; its test checks source and identity rollback and a fresh-writer retry rather than claiming whole-file atomic publication. Generated local controls do not establish independent producer interoperability.

Repeatable exact source reconstruction:

```python
import re, subprocess
rev = '19f978dda'
names = ('background', 'dynamic_block', 'mline_style',
         'partial_viewing_index', 'sortents', 'spatial_filter')
get = lambda r, p: subprocess.check_output(['git', 'show', r + ':' + p], text=True)
for name in names:
    path = 'tests/' + name + '_objects_allocation_tests.cpp'
    old, new = get(rev + '^', path), get(rev, path)
    state = re.search(r'(?ms)^long allocationsBeforeFailure.*?^};', old).group()
    a = old.index('void* operator new(')
    b = old.index('\nint main(', a)
    new = new.replace('#include "support/one_shot_allocation_failure.h"\n\n', '', 1)
    new = new.replace('namespace {\n', 'namespace {\n' + state + '\n', 1)
    i = new.index('int main(')
    new = new[:i] + old[a:b] + '\n' + new[i:]
    assert new == old
```

## Mutation evidence and limits

The surviving historical baseline CTest log shows 6/6 passing (SHA-256 `2c105552e14fd7c4d0e18102217873ce6f46a706f6e024886c3b68a5572dbc38`). The checkpoint records 6/6 ASan/UBSan passes and restoration after mutation, but corresponding ASan and restored CTest outputs were not found in inspected artifacts. The historical failed-publication mutant log (SHA-256 `0c7ed3cb31d513e1c957137c7be5becc2dbb1ef5e74cceb53abeb6e745b316cc`) shows five failures while dynamic-block still passes. A separate dynamic mutant log (SHA-256 `52228f6ef9196c272242456a126a009a42616378cb81928a8eeac3cf5015ebca`) fails at its clean PurgePreventer readback/calibration, before the allocation sweep; the historical patches were not found. That diagnostic does not by itself show a dynamic rollback assertion was reached.

A new fixture-only control used the six unchanged drivers at `19f978dda`, compiled `-O0 -std=c++17` against an existing isolated normal adapter and core library. All six clean controls passed all their reported profile rows. In scratch copies, after offset 0 reached an injected failure, the five whole-file suites deliberately corrupted the prior destination; each retained rollback check failed. For the low-level dynamic-block PurgePreventer sweep, the scratch fixture instead inserted a source-handle mapping into the writing context after the confirmed failed allocation; its identity-absence assertion failed at AC1024 ASCII offset 0. The latter deliberately simulates a leaked mapping, not atomic stream rollback. Restoring all sources, rebuilding and rerunning returned six passes with baseline-identical logs. No production parser, reader or writer was changed. These controls demonstrate the selected first offsets and profiles, not every offset or every object family.

The scratch mutation diff SHA-256 is `7f72606304e7496fdfd98501ade86821d87c6500c49dc3ccfdad319f99b340f8`. BACKGROUND, SPATIAL_FILTER, PARTIAL_VIEWING_INDEX, MLINESTYLE, SORTENTSTABLE and dynamic-block mutant logs hash respectively to `9579c9068fd0a89eefac5a0de322c969f4a7b8655cdb5d867aa142eb884a5ba4`, `a5fe6bdd54ea97c65a0a85f1831ab26f78717f7ba2aaf57027804da36c160c90`, `ea6d109b0ebdf7bb63a24043ef6be00aae7b8457c23474444e74f13bcce644b9`, `4cd28fd979008dd6997874421605e5cb3737e5155b339016e94aeae878b21460`, `115c9591223c7ee4cbaab0605dcf5abe7841901719e368b2d8cc755bfb98558c` and `2b172aafc72dd0481d286253b729b360232746619ac3a70a4b9e562a6aaf2584`. Scratch artifacts may disappear.
