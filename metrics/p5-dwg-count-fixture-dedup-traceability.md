# P5.4 DWG count-fixture helper traceability

## Scope and retained controls

Commit `ffccf64375c73f0d7957052de330f1fb938051dd` replaced duplicate `reference` and `appendBits` fixture helpers in five AC1024 count-security drivers with `tests/support/dwg_count_fixture_wire.h`; its parent is `5b68fd5dcd9f860eea75b5be37abc1fad9601ec5`. The shared helper and all five driver files remain unchanged at audit head `60d79e03eaa3a4b70c22a9eb34c7d546b7d121ee`. No CTest registration was removed.

The five prior `reference` and `appendBits` bodies match the shared implementations byte-for-byte. In each driver, removing those bodies and adding the shared include reconstructs the committed source exactly apart from one boundary blank line. Thus the per-driver fixtures and assertion order remain intact. `reference` retains null-reference role selection, the 32- and 64-bit values and encoded byte count; `appendBits` preserves source bit order and count.

| Retained registered CTest | Retained generated profile and control |
|---|---|
| `libdxfrw_security_ac1024_table_geometry_cell_count` | Valid 1×1 and complete 73×137 over-limit geometry, handle stream, independent prefix/body check, refusal/reset and same-instance retry. |
| `libdxfrw_security_ac1024_spatial_filter_point_count` | Valid four-point and complete 10,001-point over-limit body, independent prefix check, refusal/reset and retry. A later test-only correction to the Release prefix check is described below. |
| `libdxfrw_security_ac1024_dictionary_item_count` | Valid one-entry and complete 100,001-entry body and handle run, independent prefix check, refusal/reset and retry. |
| `libdxfrw_security_ac1024_field_list_count` | Valid and complete 100,001-entry FIELDLIST body and handle run, refusal/reset and retry. |
| `libdxfrw_security_ac1024_sort_ents_table_count` | Valid and complete 100,001-entry SORTENTSTABLE body and handle run, refusal/reset and retry. |

These locally generated controls are parser/fixture evidence, not independent producer witnesses. Their shared helper does not replace their distinct count offsets or assertions.

The source comparison can be repeated from a checkout containing both revisions:

```python
import re, subprocess
get = lambda rev, p: subprocess.check_output(["git", "show", rev + ":" + p], text=True)
rev = "ffccf6437"
h = get(rev, "tests/support/dwg_count_fixture_wire.h")
shared = h[h.index("dwgHandle reference("):h.index("\n} // namespace")].rstrip()
for stem in ("table_geometry_cell", "spatial_filter_point", "dictionary_item",
             "field_list", "sort_ents_table"):
    path = "tests/dwg_" + stem + "_count_security_tests.cpp"
    before, after = get(rev + "^", path), get(rev, path)
    block = re.search(r"dwgHandle reference\(.*?\n}\n\nvoid appendBits\(.*?\n}\n", before, re.S)
    assert block and block.group().rstrip() == shared
    after = after.replace('#include "support/dwg_count_fixture_wire.h"\n', '', 1)
    without = before[:block.start()] + before[block.end():]
    without_blank = before[:block.start()] + before[block.end()+1:]
    assert after in (without, without_blank)
```

## Validation, mutation and limitations

The recorded Debug ASan/UBSan run passed all five CTests (`/private/tmp/pr106-count-fixture-asan-ctest.log`, SHA-256 `d3544ef2b200d2fd980b94037710dadf56eaf656e57906117808caf20d8a764b`). The Release run passed four of five; SPATIAL_FILTER failed its independent prefix probe before the limit/refusal assertion (normal log SHA-256 `afa3a4742d54fb98c3a68f66450b6244329c51789d14134e9ccddfca8b97ebe0`). The pre-refactor SPATIAL_FILTER test source reproduced the same prefix failure against the same Release core (original-source log SHA-256 `80759f8717e7e01f55a7c10a97cd447cfa6459dac81153cbade9b4dc2da69d80`).

The earlier isolated resource-cap mutations made the four otherwise passing suites fail their refusal/reset checks. The mutant CTest log SHA-256 is `bf37698b8d24d5a84bf3c507dd57e2b41a612bf1fd1db4fc35632c47cc2137eb`; the restored run returned to four passes and the same SPATIAL_FILTER prefix failure (restored log SHA-256 `077896ad696438ce65b549abe843e6f5e4664cd21cc56b2458068623320d98a1`). The fifth mutant failure was the same earlier prefix failure and is not evidence that its count guard was mutation-tested. The exact mutation diffs were not preserved in the inspected logs. Temporary logs are not committed and may disappear.

Those disposable parser-body mutations were made **before** the repository-required ODA specification review, an oversight. The parser files were restored byte-for-byte and forcibly rebuilt; ODA v5.4.1 §§20.4.44, 20.4.77, 20.4.93, 20.4.103 and 20.4.94 were read afterward, as recorded in the plan. This audit did not perform any parser mutation or test. Independent wire qualification and direct count-guard mutation proof for SPATIAL_FILTER remain open.

## Follow-up: Release SPATIAL_FILTER prefix control

The historical Release failure above was traced to re-evaluation of trigonometric fixture coordinates. At point 393, an optimized `-O3` diagnostic observed the generated and independently recomputed y coordinates differ by one ULP, although the count, available-body and prefix-length checks passed. The test now saves each generated coordinate before encoding and compares every decoded coordinate exactly against that saved value. The count, handle, refusal, reset and retry checks remain in place; no production reader or parser was changed.

The registered SPATIAL_FILTER CTest passes in the worktree Release build and the Debug ASan/UBSan build. As a fixture-only negative control, changing the encoded x coordinate at index 393 while retaining the saved expected value caused the independent prefix probe to fail (exit 2). Optimization of the new fixture code also changed 27 bytes in the 160,036-byte generated object compared with the previous `-O3` fixture; they are not claimed to be byte-identical. Both still encode the same generated point sequence to floating-point precision. This control demonstrates detection of a wire-coordinate mismatch, not independent DWG producer qualification or mutation coverage of the parser count guard.

## Follow-up: SPATIAL_FILTER reset and retry assertion controls

Two independent scratch-only controls retained the unmodified generated fixture and the full `inspectPointsAndHandles` probe. Each was compiled separately at `-O0 -std=c++17` with warnings as errors against an isolated normal core. In the reset control, the over-limit parser was first observed to return false and mark the input buffer bad; the test copy then set the parsed object's handle to a nonzero value immediately before the existing cleared-state assertion. That assertion rejected the stale handle with exit 3 and the refusal/reset diagnostic. In the retry control, the same-instance valid retry was first observed to return true; the test copy then changed the parsed handle immediately before the existing retry assertion. That assertion rejected the wrong handle with exit 4 and its retry diagnostic. The clean and byte-for-byte restored scratch sources both passed, with identical output.

These test-object injections establish that the retained reset and retry checks are reached and sensitive to those representative faults after the independent generated-body probe. They do **not** mutate or qualify the production count guard, independently exercise every reset field, or provide an external producer witness. The prior Release coordinate-prefix mutation and historical limitations above remain applicable. No production parser, reader or writer was changed.

The combined scratch mutation diff SHA-256 is `48e0503aa71a2444e3e470e81f76a7ccf5a38fc8be5712e92c63281033f6711e`. The reset and retry mutant logs hash to `ee3fb7cfe14f9f1438620433162a36714d0c9133f7ec15ff691f0ae4161bcbd3` and `dca269bf98797a5ce91197e853126170b64bb3ac03b7d6960556d08f6e63a3c9`. Scratch artifacts may disappear.

The retained registered SPATIAL_FILTER CTest also passed in both Release and ASan builds after the scratch controls.

## Follow-up: other count-fixture reset and retry assertion controls

Eight additional independent scratch-only controls cover the other four retained generated profiles: TABLEGEOMETRY cell count, DICTIONARY item count, FIELDLIST field count and SORTENTSTABLE entry count. Each copied driver retained its original independent oversized-body/handle inspection and was compiled separately at `-O0 -std=c++17` with warnings as errors against an isolated normal core. For each reset control, the oversized parse was first observed to return false with a bad input buffer; the scratch test then set the parsed object's handle nonzero immediately before the existing cleared-state assertion. Each assertion rejected that stale handle with exit 3. For each retry control, a successful same-instance valid parse was observed first; the scratch test then cleared the expected cells, entries, field handles or sort handles immediately before the existing retry assertion. Each assertion rejected the missing state with exit 4 and the intended retry diagnostic.

| Profile | Reset mutant log SHA-256 | Retry mutant log SHA-256 |
|---|---|---|
| TABLEGEOMETRY | `e1937d78aa813f9ecb265914f47cbf416ca118e2a430265febcd96399f6b5b31` | `5b459f764ca546a8864fe6c48dc7505f98f39bc7e811e8da291e7b1a39106a9e` |
| DICTIONARY | `b1d13bd989df3694fe76297ddd4c8accdfabafa67e81d6c04d8f33d859ca8081` | `27ed2290ff3bc6ce8ff3e381ecb59b562a38516a5e35ba604c4774c77c79c60e` |
| FIELDLIST | `760543cfb077c227c68a207889515eb568dec11bf92a73bf5f564453bd24a5ab` | `cfbccdeb63940ddd4a89ec30b68789cac182efc56dd6b1ffd42504ffbb086497` |
| SORTENTSTABLE | `7ccb6787695ad887831c63b05e3da1d0368b3e30efc5a10a845bf5d11b541037` | `95b9663264fe34a6f831717a964382339b3cb8b6800c2647ef113cd7e51e66a8` |

Restoring all four scratch drivers byte-for-byte, rebuilding and rerunning passed every control with baseline-identical logs. The combined scratch mutation diff hashes to `3acf4f6428a5d185c945d65ec9309a002f84a4893f666f62393b2351a465afd8`. These object-state injections establish that representative retained reset/retry assertions are reached and sensitive; they do **not** mutate or qualify the production count guards, independently exercise all reset fields, or provide an external producer witness. No production parser, reader or writer was changed. Scratch artifacts may disappear.

The four retained registered CTests were rebuilt and passed 4/4 in Release and 4/4 in ASan after these scratch controls.
