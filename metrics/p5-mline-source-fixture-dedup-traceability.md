# P5.4 MLINE source-fixture traceability

## Scope and retained controls

Commit `780ae92a3b3b0ec7f383683cebdf1c2774169061` consolidates the duplicate fixture functions from `tests/dxf_mline_source_dependency_tests.cpp` and `tests/split/dxf_whole_source_part_00.inc` into `tests/support/dxf_mline_source_fixture.h`. At the parent commit both copies of `sourceText` (84 lines), `writeFile` (3 lines), and `encodeBinary` (26 lines) are byte-identical to each other and to the newly shared functions. The commit adds one include per driver; the drivers' independent checks are not merged. The shared header and dependency driver remain unchanged from that commit at audit head `683cc4c13`; the whole-source fragments have subsequent changes, so the historical source comparison does not prove those later changes.

| Shared function | Original and retained role |
|---|---|
| `sourceText()` | Generates the same AC1027 fixture with TABLES, BLOCKS, model- and block-owned MLINEs, layer and linetype providers, the root/style dictionaries and two MLINESTYLE rows. Each suite retains its own edits and expectations for that input. |
| `writeFile(path, bytes)` | Opens the selected path as binary, writes the given byte sequence and returns stream success. File names, temporary-directory ownership and assertions remain in each driver. |
| `encodeBinary(text, result)` | Writes the Binary DXF sentinel, chooses the R12 or later writer, converts group values by kind and returns failure on unsupported kinds or writer failure. It preserves the locally emitted 999 comment handling and its native-validity caveat. |

The default registered `libdxfrw_mline_source_dependency` test mutates and reads the generated input in both ASCII and binary. Its retained assertions include source-candidate and refusal profiles, quota boundaries, same-adapter retries, authority/generation checks, and callback corruption controls. In the isolated unmodified historical driver it reports 14 candidates, 48 refusals, four no-authority results, 14 quota controls, 52 retries and four callback controls. The default registered `libdxfrw_whole_source_capture` test uses the same generated source and encoder in its own generated inputs and binary group controls. It retains whole-source observation checks, ASCII/binary framing, truncation and trailing-data refusal, resource-boundary checks, hostile callbacks and retry checks. Its evidence does not establish native binary-999 validity or real-producer interoperability.

A repeatable body comparison against the two revisions uses:

```python
import re, subprocess
rev = '780ae92a3'
paths = ['tests/dxf_mline_source_dependency_tests.cpp',
         'tests/split/dxf_whole_source_part_00.inc']
get = lambda r, p: subprocess.check_output(['git', 'show', r + ':' + p], text=True)
def body(text, name):
    match = re.search(r'(?ms)^static [^\n]*\b' + name + r'\([^\n]*\)\s*\{.*?^\}', text)
    assert match
    return match.group()
shared = get(rev, 'tests/support/dxf_mline_source_fixture.h')
for name in ('sourceText', 'writeFile', 'encodeBinary'):
    assert all(body(get(rev + '^', path), name) == body(shared, name) for path in paths)
```

## Mutation evidence and limits

The historical checkpoint records normal and ASan/UBSan passes for both registered CTests, followed by a disposable mutation that disabled whole-source completion, failures in both tests, restoration and two passes. The surviving mutant log (`/private/tmp/pr106-mline-fixture-mutant-ctest.log`, SHA-256 `492179606d26738ab3b43db6a7d2e69dbe0d2eee85735b0297efc53beebd60fc`) independently shows 0/2 passing; the dependency test reports its first ASCII clean source with no fields or nodes. The whole-source failure has no diagnostic in that log. The exact mutation diff and corresponding passing/ASan CTest output were not found in the inspected artifacts, so those details remain attributed to the historical checkpoint. This early failure does not prove the later individual profile assertions were reached.

A separate fixture-only negative control was run from a scratch copy of the two test drivers and shared helper at `780ae92a3`, compiled at `-O0` against the existing isolated normal adapter object and libraries under `/private/tmp/pr106-mline-fixture-dedup/build`. The unmodified executables both passed. Changing only the fixture encoder's signature from `AutoCAD Binary DXF` to `AutoCAD Binary QXF` made the dependency executable complete its ASCII scenarios then exit 3 on the first binary clean import. The whole-source executable exited 54 in its earlier `binaryGroup90FileCallbackBoundary`; it did not reach its later whole-source profile loop. Restoring the scratch helper byte-for-byte, rebuilding and rerunning returned both to passing, with restored logs matching baseline hashes. No production reader, parser or writer was changed. This checks detection of an encoder framing error by retained controls; it is not proof of every merged fixture field, independent producer validity, or final-head behavior.

Scratch artifacts can disappear. Their SHA-256 values are mutation diff `fae2aa41311b0649ebfbbd547f5a1b1e52388ec905f201758e07cef9fc2f1b8b`, dependency baseline/restored log `a61183af29f1548999f5de7e82f3b844db1f9e9596e84b332df83db918439736`, dependency mutant log `41817d35a3b2dc1954c2a71490ef5f952f506fbea8bc1a5b91245496af820720`, whole-source baseline/restored log `989ea9640c3e0075bd2a34f3f1147fb2bbe929ee8ab0f1f641eb3427cc6acbf6` and empty mutant log `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` (the recorded process exit code was 54).

## Follow-up: later quota, retry and callback assertions

Six targeted fixture-only controls extend the historical evidence beyond its early clean-source failure. A scratch copy of the current MLINE dependency driver and shared fixture was compiled at `-O0 -std=c++17` with warnings as errors against isolated snapshots of the normal adapter, support and core libraries. The clean default driver passed with 14 candidates, 48 refusals, four no-authority results, 14 quota controls, 52 retries and four callback controls.

Four separate controls first let a clean source qualify and its exact measured quota pass, then changed the driver's next test input from one below the observed bound to one above it. The retained assertion expecting `Limit` rejected the changed work, fields, records and retained-peak inputs with exits 6, 7, 8 and 28 respectively. Two further controls left the generated source and production qualification code unchanged. One waited until a refused case's same-adapter clean retry import succeeded, incremented only that scratch test object's import generation, and reached the retained expected-candidate assertion (exit 10). The other completed the preceding profile matrix and first observed a callback-corrupted/omitted capture produce no authority, then incremented the scratch object's generation after the subsequent clean retry import succeeded; the retained callback retry assertion rejected it (exit 33). Scratch diagnostics mark the targeted phase in each run. Restoring the driver byte-for-byte, rebuilding and rerunning produced a clean log identical to baseline.

These are controlled **test-input and test-object mutations**, not changes to the production qualifier, callback implementation, parser or writer. They establish that representative later boundary and same-adapter/callback retry checks are reached and reject those faults. They do **not** prove every profile or boundary, independent producer interoperability, or mutation sensitivity of production qualification logic. The prior binary-signature mutation remains an early framing control with its stated limits.

The combined scratch mutation diff SHA-256 is `1eff2fd5ef3334db8723184ef8e1b73d69aa9333f31928597a24d3d0196cc0d6`. Work, fields, records, retained-peak, same-adapter retry and callback-retry mutant logs hash respectively to `b1663647025f81522604ce8a5477d9fd00b15c603865fbb0036e8b0411eb3c31`, `6e3db2de3618b7939e92ce608b1f15728d66cf80cb3e44f37597fa218d1a171e`, `4e5bb66c57b8f33b49768fdae8574e536fa46732a205431b4a81d366bf423127`, `cb1f92915c2b4a2b3c37a19398176bcf754f2b5c36e64342958e62a51544c339`, `d1058f9ca0d0afb12ce5df32d6020b9b9b3f39290ad69a3bbc35fb31bd81445e`, and `80fe2863d40030737a60e1cef4d187cda942e02419eb83ee1fec943cd7338e31`. The adapter object snapshot hashes to `48fa73c1c5341e4893884459f9859cf8148900405b10d41861c1b16bf8bde136`; the core and support archives are local build snapshots, not an independent implementation. Scratch artifacts may disappear.

The registered MLINE source-dependency target was rebuilt against the then-stable adapter and its CTest passed 1/1 in Release and 1/1 in ASan after these scratch controls. A later in-progress SectionViewStyle candidate is outside those runs.

## Follow-up: whole-source late-phase assertion controls

Nine independent scratch-only controls extend the shared fixture's whole-source capture evidence beyond the early binary-signature failure. A scratch copy of the current whole-source driver, its two split fragments and shared MLINE source fixture was compiled at `-O0 -std=c++17` with warnings as errors against isolated normal adapter and core snapshots. The clean default run completed both ASCII and binary profiles, including the 18 version-header captures, nine hostile-callback modes and all three quota/retry dimensions.

Three controls separately changed the fields, retained-bytes or work limit test input from one below its observed bound to one above it. Each reached the retained no-authority assertion and exited 11. Two more disabled only the scratch adversary's selected Skip or DuplicateFinish mode; each reached the hostile-callback no-authority assertion and exited 6. Four controls separately omitted truncation or trailing bytes in ASCII or binary fixture input. The original truncation and trailing-data assertions rejected the unexpectedly valid input with exits 45 and 47 respectively. The binary cases first completed the ASCII profile. Scratch diagnostics name each selected perturbation; the hostile-mode diagnostics also record the distinct mode values. Restoring the split driver byte-for-byte, rebuilding and rerunning produced output identical to baseline.

These controls mutate only disposable **test limits, adversary modes or input bytes**; they do not change production source capture, parser, callback or writer code. They demonstrate sensitivity of representative later checks, not every hostile mode, quota value, binary framing variant or production mutation. The original signature-bit framing control and its limitations remain separate, and generated DXF fixtures are not independent producer interoperability evidence.

| Scratch control | Expected exit | Mutant log SHA-256 |
|---|---:|---|
| Fields limit | 11 | `c7e10d83e48c2f66d361a80ec03ccedd44068402ff2e9d18adf3c7d0a1350280` |
| Bytes limit | 11 | `d06ccb70ce53443b507abd472cbe60b719663169b089d6531071bce49274ea77` |
| Work limit | 11 | `ab762f58fbe9d856d6d37e9f6780bb775c356f551144eea05011a81ff9344b41` |
| Skip callback disabled | 6 | `9e86bc85cfdbd0a4e067da9e10e7fc4c9f47848b72c56d234c97d087edae69f7` |
| Duplicate-finish callback disabled | 6 | `5c8e8661d4f024e2ccc86b31ec579d3f273f73bc71d5d314d2818dd9d233596c` |
| ASCII truncation omitted | 45 | `c81042ff47d3975b402b405781f76a58a798b5ccf9bf63b178ee21d8431b43ae` |
| Binary truncation omitted | 45 | `38a1449da18f2190461f3e89cd710a588dbb738ae93b97df64aa062965e57a10` |
| ASCII trailing bytes omitted | 47 | `b4db3a4da11f7d23e73ed4eacef29170743625e23e38bca02cf7f9fd5a286c87` |
| Binary trailing bytes omitted | 47 | `e7159dc0377efc900a89943f72f29eed224e943d88caeb56805e15c4bb3c234a` |

The combined scratch diff hashes to `fb906b073dd38ac0fdb742f50e26301ec4c6c4db0f410b48b89abe47e0df519f`. The normal adapter object snapshot hashes to `b84560964be583a5573dfd9cedbd0b5631b22ccd5709d224d543f6cd0b747a05`; the linked core/support archives are local build snapshots, not an independent implementation. Scratch artifacts may disappear.

The registered whole-source capture target was rebuilt against the then-stable adapter and its CTest passed 1/1 in Release and 1/1 in ASan after these scratch controls. A later in-progress DetailViewStyle candidate is outside those runs.
