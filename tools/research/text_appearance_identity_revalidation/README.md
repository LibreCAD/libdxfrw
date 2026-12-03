# Grouped TEXT candidate: FIELD and TABLECONTENT revalidation

These are exact executed scratch-bound adaptations of the completed P5-B.1.s01 and P6-C.1.s01 inventory verifiers. The receipt is `docs/research/p5b-p6c-text-appearance-source-revalidation-2026-12-02.md`. They do not qualify a serializer, source-to-output identity, full graphs or native state.

Replay requires the frozen, uncommitted source `/private/tmp/libdxfrw-text-appearance-implementation` at parent `11b36df6a4dd6d202d3d8a419595811e0e377f39` with the two exact source/test hashes in the receipt, and the separate already-built shared Release tree `/private/tmp/text-appearance-identity-fixed-build`. The checks deliberately pin its exact cache and binary hashes; a different rebuild, cache, parent, relevant dirty input, or external source requires rebind, not an assumption of reproducible binary bytes. The logs and compressed cache preserve the recorded configuration, not the build itself. The verifiers require the pinned `/opt/homebrew/bin/dwgread` peer and external drawing files in the commands below.

The scripts expect exact manifests under `/private/tmp/text-appearance-identity-revalidation/791-manifest.txt` and `/private/tmp/text-appearance-identity-revalidation/270-manifest.txt`. If missing, create that scratch directory and copy the included corresponding manifest files there; if present, check the hashes in the receipt rather than overwriting unrelated files. The negative runner uses the script's directory for disposable controls; it does not modify real drawings or the fixed cache. Run from a checkout containing this directory:

```sh
python3 -B tools/research/text_appearance_identity_revalidation/field_verify.py --codec-repo /private/tmp/libdxfrw-text-appearance-implementation --source '/Users/dli/doc/dwg/blocks_and_tables_-_metric.dwg' --output /private/tmp/text-appearance-identity-revalidation/replay-field.json
python3 -B tools/research/text_appearance_identity_revalidation/table_verify.py --codec-repo /private/tmp/libdxfrw-text-appearance-implementation --dwg /Users/dli/dev/ACadSharp/samples/sample_AC1032.dwg --dxf /Users/dli/dev/ACadSharp/samples/sample_AC1032_ascii.dxf --output /private/tmp/text-appearance-identity-revalidation/replay-table.json
python3 -B tools/research/text_appearance_identity_revalidation/negative-controls.py
python3 -B tools/research/text_appearance_identity_revalidation/verify-manifest-270.py
```

On the recorded machine the positive output bytes match included `field-result.json` and `table-result.json`. The copied package scripts were replayed successfully. Source-input hash and build-cache negatives are guard tests; peer, local graph and DXF mutations operate on detached in-memory observations and do not demonstrate physical parser retry. Both strict CLI runs preserve their destination while refusing at earlier existing gates.
