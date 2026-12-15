# LayerStates unique-handle lookup traceability

## Scope and preserved roles

Commit `9ca09e90b` replaces two pairs of duplicate local scans in `dwg2dxf/dx_iface/part_14_part_00.inc` with the anonymous-namespace template `uniqueLayerStateOutputRecord`. Each old dictionary/XRECORD scan returned the unique row for a handle, or `nullptr` for zero or multiple matches. Both versions of each old scan match the new helper after substituting the record type and container, replacing the explicit loop variable type with `auto`, and normalizing whitespace. A missing handle or duplicate is still distinct from a unique match; this helper does not itself qualify a record's owner, wire or graph closure.

| Retained caller | Preserved roles |
|---|---|
| `prepareDwgLayerStateOutput` | Resolves the LAYER_CONTROL extension, LayerStates dictionary, optional LayerStates XRECORD, companion dictionaries and nested dictionary/XRECORD before their existing type, owner, source and graph checks. |
| `hasUnchangedDwgLayerStateOutputSource` | Resolves the same extension, LayerStates dictionary and optional record, each companion, and nested dictionary/XRECORD before existing snapshot, frame, ownership and equality checks. |

The helper is instantiated against the existing dictionary and XRECORD containers; their source order and duplicate rejection are retained. Later changes to the fragment require their own verification and are not implied by this comparison.

The four old bodies can be compared to the new helper:

```python
import re, subprocess
path = 'dwg2dxf/dx_iface/part_14_part_00.inc'
get = lambda rev: subprocess.check_output(['git', 'show', rev + ':' + path], text=True)
old, new = get('9ca09e90b^'), get('9ca09e90b')
helper = re.search(r'(?ms)^template<class Records>\nconst typename Records::value_type\* uniqueLayerStateOutputRecord\(.*?^\}', new).group()
body = helper.split('{\n', 1)[1].rsplit('\n}', 1)[0]
norm = lambda text: re.sub(r'\s+', '', text)
for kind in ('Dictionary', 'XRecord'):
    matches = list(re.finditer(r'(?ms)^    const auto unique' + kind + r' = \[this\].*?^    };', old))
    assert len(matches) == 2
    for match in matches:
        old_body = match.group().split('{\n', 1)[1].rsplit('\n    };', 1)[0]
        old_body = (old_body.replace('DRW_' + kind, 'typename Records::value_type')
                    .replace('cData->dictionaries', 'records')
                    .replace('cData->xRecords', 'records')
                    .replace('const typename Records::value_type& row', 'const auto& row'))
        assert norm(old_body) == norm(body)
```

## Validation and limits

The `9ca09e90b` plan checkpoint records normal fallback-classification passes on four local AC1024 visualization drawings and an ASan/UBSan pass on `visualization_-_aerial.dwg`; it explicitly does not count the attempted `title_block-iso.dwg` writer probe as qualified output. A later `9a37a788c` checkpoint records the selected AC1024 LayerStates writer passing ASCII/binary output, readback and 11 refusal/retry controls on the aerial drawing (SHA-256 `edf22e187337e37d2083b26d6d00ce30ed78d2fd31d6bf0e9869902325ad3ab1`). Surviving normal and ASan logs both end with that selected-graph result (each SHA-256 `122685d606f98eb2997f81a626c3562bbdd52440f7a7b083a2b949e7a46f8115`); this is later selected-graph evidence, not whole-DWG output qualification or proof that every individual helper branch was mutated.

A new fixture-only, helper-level control compiled the exact template definition from `9ca09e90b` in a standalone `-O0 -std=c++17` harness using real `DRW_Dictionary` and `DRW_XRecord` vectors and an existing isolated normal core library. Unique and missing-handle cases passed for both record types. Adding a second fixture row with the selected dictionary handle caused the harness's expected-unique assertion to fail; independently duplicating the selected XRECORD handle caused its corresponding assertion to fail. Restoring the original inputs returned the harness to passing with baseline-identical output. The production helper, parser, reader and writer were not modified. These controls verify duplicate detection in the shared lookup, not the full LayerStates source/owner graph, physical wire interoperability or ASan behavior of this standalone harness.

The scratch harness SHA-256 is `97d21ad288752c47d87da9c5c628b46d92c03911269fdd2f58f53c77c06c36fd`; its baseline/restored log is `86d615eb96410f48ac477aa0bb292c63762413d2963e3424bd702fa93f84d2d6`; dictionary and XRECORD duplicate logs are `f4857f1733bd9306d21e224b8e187ed1e5cb1b956b10ea336517ec7c863afee5` and `aaa3c27bd65ed2590654a0719ed1cc7c7f606a7d74b9e7a47d99ee25f8eb7eb8`. Scratch artifacts may disappear.
