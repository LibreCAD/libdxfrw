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
