# P5.4 extended DWG string-fixture traceability

## Scope and retained controls

Commit `4a11fa1348dc549defdb43fc44025d887c640901` replaced duplicated fixture-writing code in `tests/dwg_ac1024_layer_index_count_security_tests.cpp` and `tests/dwg_r24_table_style_count_security_tests.cpp` with `tests/support/dwg_extended_string_fixture.h`. Its parent is `1eecab79af49e6c770605a710e196c8453496361`. All three files remain byte-identical to the commit at audit head `9754e56f1205f49468afe5a405a46596ed9ca914`. Neither registered CTest was deleted.

| Removed parent code | Retained code | Preserved behavior |
|---|---|---|
| LAYER_INDEX `:54–72` and TABLESTYLE `:60–78` | Shared header `:10–28` | `appendBits` copies every source bit in order; `reference` preserves role, 32/64-bit value and encoded byte count. Both original functions are byte-identical to the shared functions. |
| LAYER_INDEX `:111–133` | Shared header `:30–55`, called from LAYER_INDEX `:92` | Align and append strings, pad to the original bit boundary, encode low/high size and stream-present bit, align to handles and save the same offsets. The original block equals the helper body after replacing its `return {}` failure with `return false`; the caller translates `false` back to `return {}`. |
| TABLESTYLE `:132–154` and `:233–255` | Same shared helper, called from TABLESTYLE `:113` and `:193` | The same comparison holds for both normal style-count and border-count generators. The helper returns success only after recording the handle boundary. |

Expanding the two shared utility functions and the three framing calls into their original locations reconstructs each entire parent test source byte-for-byte. This confirms that all remaining driver checks, their order, and the generated inputs were unchanged by the commit. The LAYER_INDEX suite independently verifies the generated AC1024 100,001-entry body, names, handle roles and bounded string positions; it then checks the valid one-entry case, rejects the over-limit count with state reset, and retries the valid input on the same object. The AC1032 TABLESTYLE suite verifies its generated 100,001-style bodies, names, string boundaries and owner handles, then checks the valid three-style case, over-limit rejection/reset and same-object retry. Its separate border-count profile verifies that six and seven differ only in the encoded count, accepts six, refuses seven/reset and retries six. These generated controls are not an independent producer-witness qualification.

This reconstruction check can be repeated from a checkout containing the pinned commits:

```python
import re
import subprocess
get = lambda rev, path: subprocess.check_output(
    ["git", "show", f"{rev}:{path}"], text=True)
for path in ("tests/dwg_ac1024_layer_index_count_security_tests.cpp",
             "tests/dwg_r24_table_style_count_security_tests.cpp"):
    before = get("4a11fa134^", path)
    after = get("4a11fa134", path)
    helper_start = before.index("void appendBits(")
    helper_end = before.index("std::string ", helper_start)
    after = after.replace('#include "support/dwg_extended_string_fixture.h"\n', "", 1)
    insertion = after.index("std::string ")
    after = after[:insertion] + before[helper_start:helper_end] + after[insertion:]
    blocks = []
    for match in re.finditer(r"    strings\.alignToByte\(\);", before):
        start = match.start()
        end = before.index("    result.handleStartBit = object.bitCount();\n", start)
        end += len("    result.handleStartBit = object.bitCount();\n")
        blocks.append(before[start:end])
    call = "    if (!appendExtendedStringStream(object, strings, result))\n        return {};\n"
    for block in blocks:
        assert call in after
        after = after.replace(call, block, 1)
    assert after == before
```

## Historical fixture mutation and limits

The plan checkpoint records a disposable fixture-only extended string-size-bit mutation. The surviving `/private/tmp/pr106-extended-fixture-mutant-ctest.log` (SHA-256 `45c7d087b033c1bd55b10439448627a35a2ab42290b119444b93226a9b0d2147`) shows both retained CTests fail with `generated ... count controls are invalid`. Their `main` functions perform `verifyGeneratedOverflow` before constructing the test object or calling its count parser, so these failures demonstrate that the independent generated-frame checks detected the mutated framing. They do **not** show that either over-limit parser guard, reset/retry path, or TABLESTYLE border-count control was reached under the mutation.

The baseline and restored CTest logs show 2/2 passes (SHA-256 `b07bf3220ba0b42760234428c7b2bdc9e2caecae622e1d1a3d3647743f3b54bf` and `9af87d9abb5eb1c944b35852d39dcfe6972457cea0f68b7ca9c3b1d80f178430`). Separate normal and ASan/UBSan CTest logs also show 2/2 passes (SHA-256 `86b66880c9984dae5c94b55122d0d53cb05b51eb3b45f35820a057bc6f7f0b54` and `99bc90ab6eb56e8f2fd8cc9bf5a22a25740550a4b9ed0a2a123e15f0dea012f8`). The surviving mutant build log shows both fixture-driver translation units rebuilt. The archived clean helper, SHA-256 `b931496c762f88a1aa97d0fcad6d9ab24a81c044dc87e19a0f91a3397532d23d`, matches the retained helper byte-for-byte. The exact mutant patch was not found among the inspected artifacts, so the specific flipped size bit is attributed to the historical checkpoint. Local `/private/tmp` logs are not committed and may disappear. No test, mutation or build was run during this traceability audit.

## Follow-up: retained reset and retry assertion controls

Six new independent scratch-only controls use the unmodified generated-frame helper and driver prechecks, then inject a fault into the **test object** immediately before an existing assertion. Each control was built separately at `-O0 -std=c++17` with warnings as errors against an isolated normal core. For LAYER_INDEX, TABLESTYLE style count and TABLESTYLE border count, the reset control first observed that the over-limit parse returned false, then set the parsed object's handle nonzero. Each retained reset assertion rejected the stale state. The corresponding retry control let the same-object valid retry return true, then cleared the relevant entries, styles or borders before its retained retry assertion. Each retained retry assertion rejected the missing state. The TABLESTYLE border controls reached `runBorderCountGuard` after the normal style-count path and the independent six-versus-seven field-difference check.

| Generated profile | Refusal/reset fault | Successful-retry fault |
|---|---|---|
| AC1024 LAYER_INDEX count | `layer-reset` exited 1 at the over-limit refusal/reset diagnostic after logging the observed refusal. | `layer-retry` exited 1 at the corrected same-object retry diagnostic after logging a successful parse. |
| AC1032 TABLESTYLE style count | `style-reset` exited 1 at the over-limit refusal/reset diagnostic after logging the observed refusal. | `style-retry` exited 1 at the corrected same-object retry diagnostic after logging a successful parse. |
| AC1032 TABLESTYLE border count | `border-reset` exited 1 at the seven-border refusal/reset diagnostic after logging the observed refusal. | `border-retry` exited 1 at the corrected border retry diagnostic after logging a successful parse. |

The six controls alter only disposable test-driver copies after the parser call; they do not mutate the parser or the original generated wire fixture. They show that the retained checks detect representative stale or missing object state and that those checks were reached. They do **not** demonstrate that weakening a production count guard would be detected, establish every reset field independently, or provide an independent producer witness. Restoring both scratch sources byte-for-byte, rebuilding and rerunning returned both suites to passing with logs identical to their clean baselines.

The combined scratch mutation diff SHA-256 is `2dfb629e0e31ffcaa89c629a536032abbb513b2d29a0b9c49bba4b4a6f4cc3c5`. In table order, the reset and retry logs hash respectively to `a3aaecc495e56597390c935fba136ceed427c88ef2a2a56eb462185b3777f35f` / `30cfe030c9481fb918494dac71f22350f4d9123e315c5402d0c2ad49787e5b05`, `1d9f76c03593f84b7b9ca28079757c70b754f48e2b23bb1e8e7a6d89fb750fc6` / `b1c1e8015d49b503b976bcd7ee118e311baa70511c637b60fd605d2bcb5f3ac6`, and `df10e05a279c8c4cbbb00d31c4a542286ef67f7466068dd746c4a2eac6b9ddf5` / `ee535c1c0a7218e8333096ebd5f85f35ec422850192a4f8654b923b052c7cc16`. Scratch artifacts may disappear.

Both retained registered targets were rebuilt and their CTests passed 2/2 in Release and 2/2 in ASan after the scratch controls.
