# P5.4 original table allocation-helper traceability

## Scope and retained controls

Commit `0dff72b78` shares the allocation counter, one-shot failure flag, arm/disarm functions and global new/delete overloads across APPID, DIMSTYLE, LAYER, LTYPE and TEXTSTYLE table allocation drivers in `tests/support/table_allocation_failure.h`. All five prior state and operator blocks match the shared helper after whitespace normalization. Removing each new include and reinstating that driver's exact old blocks reconstructs the entire parent source byte-for-byte. At audit head `683cc4c13`, these five drivers and helper remain unchanged from the consolidation commit. The later VIEW/VPORT/UCS reuse is documented separately in `p5-view-vport-ucs-allocation-dedup-traceability.md`.

Each retained registered CTest is named `libdxfrw_<kind>_table_allocation` for `appid`, `dimstyle`, `layer`, `ltype`, and `textstyle`. Each suite's main allocation sweep keeps AC1014, AC1015, AC1018, AC1021, AC1024, AC1027 and AC1032 in both ASCII and binary (14 rows apiece). The tests calibrate callback allocations, inject each measured offset, check that the failure was reached and the prior destination and source record remain unchanged, then retry with output bytes and typed readback matching the clean result. DIMSTYLE additionally retains four AC1021 typed/dynamic text-fill-color sweep rows. Other existing guards remain in the original order, including APPID canonical metadata, LTYPE canonical metadata, TEXTSTYLE legacy font handling, LAYER downgrade/plot-style checks, and DIMSTYLE feature/refusal profiles. These are locally generated controls, not independent producer evidence.

A repeatable reconstruction check:

```python
import subprocess
rev = '0dff72b78'
paths = ['tests/' + n + '_table_allocation_tests.cpp'
         for n in ('appid', 'dimstyle', 'layer', 'ltype', 'textstyle')]
get = lambda r, p: subprocess.check_output(['git', 'show', r + ':' + p], text=True)
for path in paths:
    old, new = get(rev + '^', path), get(rev, path)
    a = old.index('long allocationsBeforeFailure')
    b = old.index('\n\nDRW_', a)
    c = old.index('void* operator new(')
    d = old.index('\nint main(', c)
    new = new.replace('#include "support/table_allocation_failure.h"\n\n', '', 1)
    new = new.replace('namespace {\n', 'namespace {\n' + old[a:b] + '\n\n', 1)
    i = new.index('int main(')
    new = new[:i] + old[c:d] + '\n' + new[i:]
    assert new == old
```

## Mutation evidence and limits

The historical plan checkpoint records normal and ASan/UBSan 5/5 passes, a disposable failed-output publication mutation causing five failures, and restoration returning five passes. The surviving historical mutant log (SHA-256 `bbbb9fe45284e0de21b8ada75b7727f685d2963694758be69b6b43ba0224813a`) confirms 0/5 passing. LAYER and DIMSTYLE diagnose allocation rollback at offset 0; LTYPE reports a canonical metadata guard, TEXTSTYLE reports legacy-font loss before its main sweep, and APPID emits no diagnostic. Thus that log alone does not prove LTYPE, TEXTSTYLE or APPID's allocation sweep caught the mutation. The precise historical patch and normal/restored/ASan CTest outputs were not located in inspected artifacts; those details remain attributed to the checkpoint.

A new fixture-only control used the five unchanged drivers at `0dff72b78`, compiled `-O0 -std=c++17` against an existing isolated normal core library. All five clean controls passed, including the 70 standard sweep rows and four additional DIMSTYLE fill-color rows. In scratch copies, after the main sweep reached its first injected allocation failure (`offset == 0`, `allocationFailed`, and `reached == offset + 1`), the fixture corrupted the prior destination. Every suite reached that point and failed its retained allocation rollback assertion, including LTYPE, TEXTSTYLE and APPID after their earlier guards. Restoring source, rebuilding and rerunning returned all five to passing with baseline-identical logs. No production parser, reader or writer was changed. This demonstrates the retained destination check at the first main-sweep offset, not every offset, DIMSTYLE's separate fill-color sweep, or production publication mutation coverage.

The scratch mutation diff SHA-256 is `777751a1512ae3d4297953490c7f64e8277b1e1183aae51c4e6c9467be901f8f`. APPID, DIMSTYLE, LAYER, LTYPE and TEXTSTYLE mutant logs respectively hash to `11197073eb19a722a74c5886f8b20851c077d3b95a95d128aa290ed7938e4381`, `d0d60f3330593299634026a91db083919703550e63db3da7f4d2ff82be4883da`, `29f4226c14a3d0b25afd543dec695c1199bf966a338d9c64af7b1460158ec870`, `049262ddfe7066bc5015fcfba3fb2d3a6ae3c7046b06b31074947651c97bcb39` and `c927c9d772030b9a6a09d8cac5acc466dad4ae72c09459b02f305d063ecb6671`. Scratch artifacts may disappear.
