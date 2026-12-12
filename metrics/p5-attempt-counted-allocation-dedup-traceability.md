# P5.4 POINTCLOUD and WIPEOUT allocation-helper traceability

## Scope and retained controls

Commit `dced59aaa` shares the attempt-counted allocation state, arm/disarm functions, scope and global new/delete overloads across the POINTCLOUDDEF, POINTCLOUDCOLORMAP and WIPEOUT version-allocation drivers in `tests/support/attempt_counted_allocation_failure.h`. The old state/scope blocks and operator implementations match the shared helper after whitespace normalization. Replacing each new include with its exact old blocks reconstructs each complete parent source byte-for-byte. At audit head `683cc4c13`, the helper and all three drivers remain unchanged from the consolidation commit; no test registration or case was deleted.

| Retained registered CTest | Profiles and checks |
|---|---|
| `libdxfrw_pointcloud_def_version_allocation` | Four POINTCLOUD definition kinds × AC1014, AC1015, AC1018, AC1021, AC1024, AC1027, AC1032 × ASCII/binary (56 rows). |
| `libdxfrw_pointcloud_colormap_version_allocation` | The same seven versions × ASCII/binary (14 rows). |
| `libdxfrw_wipeout_version_allocation` | The same seven versions × ASCII/binary (14 rows), plus AC1021 clip-mode loss refusal and AC1024 same-writer retry in each encoding. |

Each matrix retains its allocation calibration and injected-offset sweep, destination sentinel and caller-state rollback checks, successful retry byte comparison and typed readback. The shared per-executable tracker counts attempted allocations while armed, throws once at the requested offset, and disarms afterward. The `AllocationScope` and original scope-bound tracking remain; it does not introduce a separate failure flag. The checks concern generated local inputs, not independent producer interoperability.

The original four removed blocks can be reconstructed for all three drivers using:

```python
import subprocess
rev = 'dced59aaa'
paths = ['tests/dxf_pointcloud_def_version_allocation_tests.cpp',
         'tests/dxf_pointcloud_colormap_version_allocation_tests.cpp',
         'tests/dxf_wipeout_version_allocation_tests.cpp']
get = lambda r, p: subprocess.check_output(['git', 'show', r + ':' + p], text=True)
for path in paths:
    old, new = get(rev + '^', path), get(rev, path)
    a = old.index('long allocationsBeforeFailure')
    b = old.index('\n\nDRW_', a)
    c = old.index('void* operator new(')
    d = old.index('\nint main(', c)
    new = new.replace('#include "support/attempt_counted_allocation_failure.h"\n', '', 1)
    new = new.replace('namespace {\n', 'namespace {\n' + old[a:b] + '\n\n', 1)
    i = new.index('int main(')
    new = new[:i] + old[c:d] + '\n' + new[i:]
    assert new == old
```

## Mutation evidence and limits

The surviving historical original, shared-normal, restored and shared ASan/UBSan CTest logs show 3/3 passing (SHA-256 `01a08b552b18b593773df85a8d953f6938f4573b5d736a291850866c816826c0`, `1652c872d240ac1a34f79af9483e56f53c6b76acf1f7ca8e168d6c1d119a99bc`, `42e1d0c2cd0074412dc22a891f65299a42362f885791576835de98d2601ca842` and `54d737a198b609561dfc69f6895be89c4f4ef3636472fb38551be73869f18b3d`). The historical failed-publication mutant log (SHA-256 `cd7be51127c4b9722e92e0c033f1e53fb3c620a17ea11ea8f905f0cd0ecbcb00`) shows 0/3 passing with rollback failures; its WIPEOUT failure is at allocation offset 2. The exact historical mutation diff was not found in the inspected artifacts.

A new fixture-only control used the three unchanged drivers at `dced59aaa`, compiled `-O0 -std=c++17` against an existing isolated normal adapter and core library. The clean controls passed all 84 matrix rows and the additional WIPEOUT clip-mode controls. In scratch copies, after the first injected allocation failure was reached (`offset == 0`, write refused, `reached == offset + 1`), the fixture corrupted the destination file. Each retained rollback assertion failed at that offset. Restoring source, rebuilding and rerunning returned all three suites to passing with baseline-identical logs. The production parser, reader and writer were not changed. This directly exercises the retained destination assertion at the first injected offset; it does not prove every offset or mutate the production publication path.

The scratch mutation diff SHA-256 is `7db5361f0b5e8d00e02176892a7fd5fef818ce614ab5c10d6ced3c854583ed5d`. POINTCLOUDDEF, POINTCLOUDCOLORMAP and WIPEOUT mutant logs respectively hash to `35251ff83368c26b8643b27e77804bd20d9127336dd1c6f68e1c6952a93312b5`, `d8f7c3c7516a58d58fa99dc3555b2607dfe96fe6ebd8d2b480858d1b3b88ad31` and `6296091bd981ca44f55e6cdc2939715653f097bbe8bf5b8cef1fb367319e2b6b`. Scratch artifacts may disappear.
