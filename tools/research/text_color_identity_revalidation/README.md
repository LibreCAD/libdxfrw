# TEXT candidate: FIELD and TABLECONTENT source revalidation

These scripts are exact executed, scratch-bound adaptations of the completed
P5-B.1.s01 and P6-C.1.s01 inventory verifiers. They do not change the codec or
qualify source-to-output identity, native state, a serializer or complete graphs.
Their result files are the exact output of the staged script replay. The receipt
is `docs/research/p5b-p6c-text-color-source-revalidation-2026-12-02.md`.

Reproduction requires the same frozen, uncommitted candidate checkout
`/private/tmp/libdxfrw-text-color-implementation` at cd35 with the two exact
source/test hashes in the receipt, its separately configured shared Release (`-O3 -DNDEBUG`) build at
`/private/tmp/text-color-identity-fixed-build`, the pinned local LibreDWG binary, and the
three external source files listed below. The checks deliberately refuse a
changed HEAD, additional relevant dirty/untracked files, a changed fixed build cache, different manifests,
different source bytes or different build artifacts. Committing or rebasing the
candidate, or changing build/test inputs, requires a new rebind rather than
silently reusing this result. Historical producer attribution and prior native
or physical-span evidence are not rerun.

The scripts currently expect `/private/tmp/text-color-791-manifest.txt` and
`/private/tmp/text-color-270-manifest.txt`. If those paths are absent, restore
exact copies of `791-manifest.txt` and `270-manifest.txt` from this directory at
those paths. If the paths already exist, first compare their hashes and do not
overwrite unrelated data. Expected SHA-256 values respectively are
`773db0e9a2a579fcc5dd363c2a5490eebd095ba7f539d46e67a588651d00b9c1` and
`f99239a433de89d5d5304d1b1c5d0fc5cf0c013417ee35175feacaacd3e965e4`.

Run from a checkout containing this directory, with a scratch output directory:

```
python3 -B tools/research/text_color_identity_revalidation/field_verify.py --codec-repo /private/tmp/libdxfrw-text-color-implementation --source '/Users/dli/doc/dwg/blocks_and_tables_-_metric.dwg' --output /private/tmp/text-color-identity-revalidation/replay-field.json
python3 -B tools/research/text_color_identity_revalidation/table_verify.py --codec-repo /private/tmp/libdxfrw-text-color-implementation --dwg /Users/dli/dev/ACadSharp/samples/sample_AC1032.dwg --dxf /Users/dli/dev/ACadSharp/samples/sample_AC1032_ascii.dxf --output /private/tmp/text-color-identity-revalidation/replay-table.json
python3 -B tools/research/text_color_identity_revalidation/negative-controls.py
python3 -B tools/research/text_color_identity_revalidation/verify-manifest-270.py
```

The positive outputs match packaged `field-result.json` and `table-result.json`
byte-for-byte on the recorded machine. The negative runner creates and removes
scratch copies beneath its script directory; it tests source-hash and Python
optimization guards, not physical parser mutations. The TABLECONTENT and FIELD
peer graph mutations are applied to copied in-memory decoded data only. Both
strict CLI runs refuse at their existing gates and preserve destination bytes.
