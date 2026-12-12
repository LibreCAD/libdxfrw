# ATTDEF scope test decomposition validation

`tests/legacy_attdef_scope_controls.h` originally had a 681-line
`legacyAttdefScopeTests` body. Two ordered extractions yield a 373-line
coordinator, a 211-line BLOCK_RECORD APPID helper, and a 110-line
XDICTIONARY-chain helper. The scripts
`/private/tmp/pr106_legacy_attdef_split.py` and
`/private/tmp/pr106_legacy_chain_split.py` each assert byte-exact reverse
reconstruction before writing; `git diff --check` passes. This standalone
header has no split manifest.

## Registered test baseline and limits

`libdxfrw_legacy_attdef_scope_join` is listed in
`metrics/p5-coverage-baseline-failures.txt`. Before the second extraction,
the registered normal and ASan builds succeeded, but both executions failed
with `DXF file error: format 13 error 12` before the APPID matrices. Therefore
these registered failures do not validate either moved phase. Current rerun
logs are under `/private/tmp/pr106-attdef-chain-selector/` (`normal-build.log`,
`normal-test.log`, `asan-build.log`, and `asan-test.log`).

## Isolated APPID matrices

Scratch-only before/after selectors in `/private/tmp/pr106-attdef-selector/`
bypass preceding phases and execute the original or extracted APPID matrices
in the original ASCII-then-binary order. Both complete the ASCII 9, 4, 16,
and 8 refusal/retry cases and fail on the first binary case with the format
error. A fixture-only mutant leaves the APPID provider present for the first
ASCII refusal case; the extracted selector rejects that mutant. The clean
selector rerun again completes ASCII and fails the first binary case. These
selectors used the copied normal build adapter object and libraries.
Binary-profile completion is not established; see the sanitizer selector below.

## Isolated XDICTIONARY-chain matrices

Scratch-only before/after selectors in
`/private/tmp/pr106-attdef-chain-selector/` bypass preceding phases and print
matrix-entry and completion markers. Both execute all 3, 6, 4, and 2 ASCII
refusal/retry cases, then fail in the first binary case at the existing DXF
format error. The selectors use copied normal-build adapter and libraries,
not shared build trees. A fixture-only mutant retains the D0 dictionary in the
first ASCII missing-dictionary case; diagnostic output records
`imported=1 joined=1 failed=0`, and the refusal assertion rejects the mutant.
The unmodified selector rerun completes all ASCII cases again and fails the
same binary case. The instrumented selector, exact mutation, and logs remain
in that scratch directory. No parser or tracked production source was changed
for these controls.

SHA-256 of the scratch evidence (paths relative to that directory):

- `mutation.diff`: `ca962db0fae3ea3adef765feaec19ed808931346155acca9b96fb8868c50c4e9`
- `original-run.log`: `09093b2c43f29f7f79fcfa2cd4a6589a2033279de0b463c5edf15aeb6e0c1005`
- `extracted-run.log`: `0e7a35a121456fe049fabd69f5c1e0f4a556298961a62c758e5316ac3dbd798f`
- `mutant-run.log`: `fc909128930067f4b57fd4b2dd3caaf98e55db98eace3532f25fd812b0f5ba5b`
- `restored-run.log`: `d0c49059238775a7a28a000c8109659a1d2b5915caa04cfa52cca973a8123ff1`

These negative controls demonstrate the corresponding ASCII refusal checks
react to a changed fixture. They do not prove binary-profile behavior,
binary-profile sanitizer coverage, or production-reader correctness.

## Follow-up: isolated sanitizer selectors

The extracted APPID and XDICTIONARY-chain scratch selectors were separately
compiled with Debug ASan/UBSan and linked against copied instrumented adapter
and library objects. With a distinct temporary directory, the APPID selector
reached the first binary case after its ASCII matrices; the chain selector
reported completion of its 3, 6, 4 and 2 ASCII matrices. Both then failed at
the same binary import error as the normal selectors, without a sanitizer
diagnostic. These are instrumented scratch selectors, not passing registered
CTests; their binary profiles remain blocked. The temporary output logs are
`/private/tmp/pr106-attdef-asan-evidence/appid.log` (SHA-256
`67d073c86eee041dc13a2ebe810f48d4cdc3fb98ebc93a1128048744588b2e73`)
and `chain.log` (SHA-256
`d1350a64b8a7a77e7f75fae31e7bf2def35d4d694d6e2b27c9e8c0e405cdaf88`).
